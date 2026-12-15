/* nb_worker_timers.c - timer schedule/clear bindings (mechanical extract, single-TU include) */
static int timer_schedule(JSContext *ctx, JSValueConst cb, long interval, int repeat, int argc, JSValueConst *argv) {
    if (!JS_IsFunction(ctx, cb) || g_timer_count >= MAX_TIMERS) return 0;
    /* HTML nested-timer clamp: timers created inside a timer callback get
     * nesting+1; beyond depth 5 the delay is at least 4ms. Without this a
     * setTimeout(0) self-chain (testharness's async runner) fires ~1000x/s
     * and the tick loop re-renders the whole DOM every iteration - measured
     * 2026-12-09: worker pinned at 95% CPU after WPT tests completed. */
    int nesting = g_firing_nesting + 1;
    if (nesting > 32) nesting = 32;
    if (nesting > 5 && interval < 4) interval = 4;
    int slot = g_timer_count++;
    g_timers[slot].id = g_next_id++;
    g_timers[slot].active = 1;
    g_timers[slot].interval = repeat ? (interval > 0 ? interval : 1) : 0;
    g_timers[slot].due = now_ms() + (uint64_t)(interval > 0 ? interval : 1);
    g_timers[slot].slot = slot;
    g_timers[slot].cb = JS_DupValue(ctx, cb);
    g_timers[slot].nesting = nesting;
    g_timers[slot].argc = (argc > MAX_TIMER_ARGS) ? MAX_TIMER_ARGS : (argc < 0 ? 0 : argc);
    for (int i = 0; i < g_timers[slot].argc; i++) g_timers[slot].argv[i] = JS_DupValue(ctx, argv[i]);
    for (int i = g_timers[slot].argc; i < MAX_TIMER_ARGS; i++) g_timers[slot].argv[i] = JS_UNDEFINED;
    return g_timers[slot].id;
}
static JSValue nb_timer_setTimeout(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    double ms = 0;
    if (argc > 1 && JS_IsNumber(argv[1])) (void)JS_ToFloat64(ctx, &ms, argv[1]);
    if (ms < 0) ms = 0;
    int cb_argc = (argc > 2) ? (argc - 2) : 0;
    JSValueConst *cb_argv = (argc > 2) ? (argv + 2) : NULL;
    return JS_NewInt32(ctx, timer_schedule(ctx, argc > 0 ? argv[0] : JS_UNDEFINED, (long)ms, 0, cb_argc, cb_argv));
}
static JSValue nb_timer_setInterval(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    double ms = 0;
    if (argc > 1 && JS_IsNumber(argv[1])) (void)JS_ToFloat64(ctx, &ms, argv[1]);
    if (ms < 1) ms = 1;
    int cb_argc = (argc > 2) ? (argc - 2) : 0;
    JSValueConst *cb_argv = (argc > 2) ? (argv + 2) : NULL;
    return JS_NewInt32(ctx, timer_schedule(ctx, argc > 0 ? argv[0] : JS_UNDEFINED, (long)ms, 1, cb_argc, cb_argv));
}
static void timer_clear(JSContext *ctx, int want_oneshot, JSValueConst idv) {
    if (!JS_IsNumber(idv)) return;
    double d;
    if (JS_ToFloat64(ctx, &d, idv) != 0) return;
    int id = (int)d;
    for (int i = 0; i < g_timer_count; i++)
        if (g_timers[i].active && g_timers[i].id == id &&
            (want_oneshot ? g_timers[i].interval == 0 : g_timers[i].interval > 0)) {
            g_timers[i].active = 0;
            JS_FreeValue(ctx, g_timers[i].cb);
            g_timers[i].cb = JS_UNDEFINED;
            for (int j = 0; j < g_timers[i].argc; j++) { JS_FreeValue(ctx, g_timers[i].argv[j]); g_timers[i].argv[j] = JS_UNDEFINED; }
            g_timers[i].argc = 0;
            break;
        }
}
static JSValue nb_timer_clearTimeout(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    timer_clear(ctx, 1, argc > 0 ? argv[0] : JS_UNDEFINED);
    return JS_UNDEFINED;
}
static JSValue nb_timer_clearInterval(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    timer_clear(ctx, 0, argc > 0 ? argv[0] : JS_UNDEFINED);
    return JS_UNDEFINED;
}
