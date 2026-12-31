/* nb_worker_teardown.c - DOM/runtime teardown helpers (mechanical extract, single-TU include) */
static void dom_teardown(void) {
    /* the focus tracker points into the tree being freed; a stale value
     * made the next page's first element.focus() dispatch blur on freed
     * memory (ASan heap-use-after-free in push_node via dispatch_event,
     * measured on accounts.google.com 2026-12-12). */
    g_active_node = NULL;
    /* free detached createElement() nodes, then the main tree */
    while (g_orphans) {
        NbNode *o = g_orphans;
        g_orphans = o->orphan_next;
        o->next_sibling = NULL;
        nb_node_free(o);
    }
    nb_node_free(g_dom_root);
    g_dom_root = NULL;
    nb_css_free(g_css);
    g_css = NULL;
}

/* devtools console EVAL: tear down everything a previous LOAD left live
 * (resident QuickJS runtime + its DOM tree). run_page() keeps those alive on
 * the success path so an eval:<js> snippet can run against the page; this
 * helper is the disciplined cleanup for the next LOAD, errors and QUIT. */
static void live_teardown(void) {
    ws_reset();   /* sockets die with the page */
    nb_canvas_reset();   /* page-local raster buffers die with the page */
#ifdef NB_HAVE_GLES
    nb_gl_end_all();     /* EGL surfaces cannot outlive the page */
#endif
    if (g_live_ctx) {
        free_held_callbacks(g_live_ctx);   /* release refs before the heap dies */
        JS_FreeContext(g_live_ctx);
        g_live_ctx = NULL;
    }
    /* listener/timer tables key NbNode* from the dying tree; reset them
     * with the heap so no stale key can match the next page's nodes. */
    g_timer_count = 0;
    g_evl_count = 0;
    g_onprop_count = 0;
    g_invocations = 0;
    g_raf_fires = 0;
    if (g_live_rt) {
        JS_FreeRuntime(g_live_rt);
        g_live_rt = NULL;
    }
    dom_teardown();
}
