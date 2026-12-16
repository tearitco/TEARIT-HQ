/* nb_worker_invoke_cb0.c - callback invocation helper (mechanical extract, single-TU include) */
static int invoke_cb(JSContext *ctx, JSValue cb, int argc, JSValue *argv) {
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue r = JS_Call(ctx, cb, g, argc, argv);
    JS_FreeValue(ctx, g);
    if (JS_IsException(r)) {
        /* Isolated per spec (timer callbacks): report, keep going. The
         * WERR line always carries the message (+stack under NB_STACK);
         * TRACE_CB kept as an alias prefix for existing log greps. */
        nb_report_cb_error(ctx, "timer");
        JS_FreeValue(ctx, r);
        return 0;
    }
    JS_FreeValue(ctx, r);
    return 0;
}
static int invoke_cb0(JSContext *ctx, JSValue cb) { return invoke_cb(ctx, cb, 0, NULL); }
