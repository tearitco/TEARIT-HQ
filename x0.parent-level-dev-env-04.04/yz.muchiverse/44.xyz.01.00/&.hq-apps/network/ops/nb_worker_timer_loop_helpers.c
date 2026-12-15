/* nb_worker_timer_loop_helpers.c - timer due/drain/run helpers (mechanical extract, single-TU include) */
static uint64_t timer_min_due(void) {
    uint64_t m = 0; int have = 0;
    for (int i = 0; i < g_timer_count; i++)
        if (g_timers[i].active) { if (!have || g_timers[i].due < m) { m = g_timers[i].due; have = 1; } }
    return have ? m : 0;
}
/* Drain the native job queue (promise reactions + queueMicrotask callbacks). */
static void drain_jobs(JSContext *ctx) {
    JSRuntime *rt = JS_GetRuntime(ctx);
    JSContext *jctx;
    /* Bounded per call: self-sustaining job generators (Polymer binding
     * flushes that re-enqueue via mutation records) otherwise monopolize
     * the tick forever and starve frame reads (measured on youtube.com:
     * post-boot evals never ran). Remaining jobs resume next tick. */
    int budget = 20000;
    while (JS_IsJobPending(rt)) {
        if (--budget < 0) break;
        if (JS_ExecutePendingJob(rt, &jctx) < 0) {
            /* Isolated per spec: report and keep draining (a Polymer
             * binding-flush throw must not abort the whole LOAD). */
            if (jctx) nb_report_cb_error(jctx, "microtask");
        }
    }
}
static int run_due_timers(JSContext *ctx, uint64_t now) {
    int ran = 0;
    for (int i = 0; i < g_timer_count; i++) {
        if (!g_timers[i].active || g_timers[i].due > now) continue;
        if (g_invocations >= MAX_TIMER_INVOCATIONS) break;
        long iv = g_timers[i].interval;
        int saved_nesting = g_firing_nesting;
        g_firing_nesting = g_timers[i].nesting;
        int invoke_failed = invoke_cb(ctx, g_timers[i].cb, g_timers[i].argc, g_timers[i].argv);
        g_firing_nesting = saved_nesting;
        if (invoke_failed) { g_invocations++; break; }
        g_invocations++; ran = 1;
        if (iv > 0) g_timers[i].due = now + (uint64_t)iv;   /* repeating — re-arm */
        else {
            g_timers[i].active = 0;                          /* oneshot */
            JS_FreeValue(ctx, g_timers[i].cb);
            g_timers[i].cb = JS_UNDEFINED;
            for (int j = 0; j < g_timers[i].argc; j++) { JS_FreeValue(ctx, g_timers[i].argv[j]); g_timers[i].argv[j] = JS_UNDEFINED; }
            g_timers[i].argc = 0;
        }
    }
    return ran;
}
