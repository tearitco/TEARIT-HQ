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
    uint64_t now = now_ms();
    uint64_t due = timer_min_due();
    int jobs = JS_IsJobPending(JS_GetRuntime(g_live_ctx));
    if ((!due || due > now) && !jobs) return 0;            /* nothing due yet */
    if (due && due <= now) { run_due_timers(g_live_ctx, now); g_last_tick_ms = now_ms(); }
    drain_jobs(g_live_ctx);
    if (g_pending_err) return 0;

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
