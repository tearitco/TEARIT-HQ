/* nb_worker_tick_helpers.c - tick loop frame/wait helpers (mechanical extract, single-TU include) */
static void send_render_rows(const char *rows) {
    size_t rn = rows ? strlen(rows) : 0;
    if (!rn || rn >= RENDER_MAX) return;
    size_t pn = 7 + rn;                        /* "RENDER\n" + rows */
    char *pay = malloc(pn + 1);
    if (!pay) return;
    memcpy(pay, "RENDER\n", 7);
    memcpy(pay + 7, rows, rn);
    pay[pn] = 0;
    send_payload(pay, pn);
    free(pay);
}

/* How long the main loop may block on stdin before a tick is due. -1 when
 * ticking is off (the historical indefinite wait), else the gap to the
 * next scheduled timer, capped so a page cannot park the loop for long. */
static int tick_wait_ms(void) {
    int jobs = (g_live_ctx && JS_IsJobPending(JS_GetRuntime(g_live_ctx))) ? 1 : 0;
    if (g_tick_cap_ms <= 0) return jobs ? 0 : -1;
    uint64_t due = timer_min_due();
    if (!due) return jobs ? 0 : g_tick_cap_ms;            /* nothing scheduled */
    uint64_t now = now_ms();
    if (due <= now) {
        /* Frame-rate floor: even clamped 4ms timer chains would otherwise
         * re-render the whole DOM hundreds of times a second (measured
         * 95% CPU after WPT testharness completion, 2026-12-09). Ticks that
         * fire timers run at most every 16ms, like a compositor frame. */
        if (g_last_tick_ms && now - g_last_tick_ms < 16) return (int)(16 - (now - g_last_tick_ms));
        return 0;                   /* already due: tick now */
    }
    uint64_t gap = due - now;
    if (gap > (uint64_t)g_tick_cap_ms) gap = (uint64_t)g_tick_cap_ms;
    if (jobs && gap > 0) gap = 0;
    return (int)gap;
}

/* One tick: fire whatever is due, drain microtasks, push only if the rows
 * actually changed. Returns 1 if a frame went out. */
static int tick_slice(void) {
    if (!g_live_ctx) return 0;
    /* g_invocations is a per-tick callback budget, not a lifetime cap:
     * as a lifetime counter it silently disabled ALL event dispatch
     * after 5000 callbacks (a Google-sign-in load storm exhausts it in
     * seconds; measured 2026-12-12 - Next button handlers never ran). */
    g_invocations = 0;
    uint64_t now = now_ms();
    uint64_t due = timer_min_due();
    int jobs = JS_IsJobPending(JS_GetRuntime(g_live_ctx));
    if ((!due || due > now) && !jobs && !g_ws_dirty) return 0;   /* nothing due, and no socket message ran */
    g_ws_dirty = 0;
    if (due && due <= now) { run_due_timers(g_live_ctx, now); g_last_tick_ms = now_ms(); }
    drain_jobs(g_live_ctx);
    if (g_pending_err) return 0;
    /* NB_TICK_TRACE=1: log slow ticks (post-click sign-in eval starvation
     * diagnosis, 2026-12-12). Remove once the wedge is understood. */
    {
        static int tick_trace = -1;
        if (tick_trace < 0) { const char *e = getenv("NB_TICK_TRACE"); tick_trace = (e && e[0] == '1') ? 1 : 0; }
        if (tick_trace) {
            uint64_t el = now_ms() - now;
            if (el > 300) fprintf(stderr, "DEBUG: slow tick %llu ms (jobs=%d due=%lld)\n",
                                  (unsigned long long)el, jobs, (long long)due);
        }
    }

    /* NB_WIZ_TRACE dump (debug): persist __wizreads so we can inspect
     * botguard/service init without relying on starved eval channel. */
    {
        static int wiz_trace = -1; static uint64_t last_wiz_dump = 0;
        if (wiz_trace < 0) { const char *e = getenv("NB_WIZ_TRACE"); wiz_trace = (e && e[0] == '1') ? 1 : 0; }
        if (wiz_trace && g_live_ctx) {
            uint64_t tnow = now_ms();
            if (tnow - last_wiz_dump > 2000) {
                last_wiz_dump = tnow;
                const char *sn = "(function(){try{var r=window.__wizreads||[];return JSON.stringify({n:r.length,head:r.slice(0,80),tail:r.slice(-40)});}catch(e){return JSON.stringify({e:String(e)})}})()";
                JSValue rv = JS_Eval(g_live_ctx, sn, strlen(sn), "<wizdump>", JS_EVAL_TYPE_GLOBAL);
                if (!JS_IsException(rv)) {
                    const char *sv = JS_ToCString(g_live_ctx, rv);
                    if (sv) { FILE *wf = fopen("/tmp/opencode/nb_wizreads.log", "a"); if (wf) { fprintf(wf, "--- %llu ---\n%s\n", (unsigned long long)tnow, sv); fclose(wf); } FILE *wf2=fopen("/tmp/opencode/nb_wizreads_full.json","w"); if(wf2){ fputs(sv,wf2); fclose(wf2);} JS_FreeCString(g_live_ctx, sv); }
                } else {
                    JSValue ex = JS_GetException(g_live_ctx); JS_FreeValue(g_live_ctx, ex);
                }
                JS_FreeValue(g_live_ctx, rv);
            }
        }
    }

    /* Skip the full render walk when nothing mutated since the last
     * push (Polymer-class pages keep jobs pending every tick; walking
     * the whole DOM + serializing rows per tick was the storm cost).
     * A 500ms poll fallback bounds staleness for any mutation path that
     * misses the generation bump. */
    {
        static uint64_t last_render_gen = 0;
        static uint64_t last_render_ms = 0;
        uint64_t gen = g_dom_mutation_gen;
        uint64_t tnow = now_ms();
        if (g_last_push && gen == last_render_gen && tnow - last_render_ms < 500)
            return 0;
        last_render_gen = gen;
        last_render_ms = tnow;
    }

    SB r = {0, 0, 0};
    dom_render_rows(&r);
    int pushed = 0;
    if (r.s && r.s[0]) {
        if (!g_last_push || strcmp(g_last_push, r.s) != 0) {
            send_render_rows(r.s);
            free(g_last_push);
            g_last_push = r.s;
            r.s = NULL;                        /* ownership moved */
            pushed = 1;
        }
    }
    free(r.s);
    return pushed;
}
