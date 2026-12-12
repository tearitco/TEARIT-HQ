/* nb_worker_gbcr.c - getBoundingClientRect helper (mechanical extract, single-TU include) */
static JSValue nb_el_getBoundingClientRect(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    /* Deliberately NOT guarded against a null/undefined `this`: a browser
     * throws "cannot read property 'getBoundingClientRect' of null" in
     * exactly that case, that error is what the CALLER wrote (it did not
     * check its own lookup), and swallowing it into a zeroed rect would hide
     * a page bug while looking like a fix. Removing this guard on 2026-11-02:
     * it was added earlier the same day against that error message, which
     * turned out to be correct browser behaviour rather than a gap here. */
    NbNode *n = get_this(ctx, this_val);
    double w = 0, h = 0, x = 0, y = 0;
    if (n && !layout_hidden_anc(n)) {
        NbCssStyle st;
        nb_css_resolve(g_css, n, nb_attr_get(n, "style"), &st);
        w = nb_box_w(n);
        /* Auto-height flex items report their stretched cross size, as
           nb_el_offdim already does (WPT align-content-stretch-rounding:
           rect.bottom must track the grown line, fractional free space
           included). Declared height still wins. */
        h = st.has_height ? st.height : nb_content_h(n);
        if (!st.has_height) { double sh = nb_flex_stretched_h(n); if (sh >= 0) h = sh; }
        layout_xy(n, &x, &y);
        /* Shift the whole tree down by the chrome the renderer puts above the
         * first content row. Uniform, so every relative offset below the
         * origin is untouched - see g_content_inset_top(). */
        y += g_content_inset_top();
        /* Viewport-relative: the page-driven scroll offset moves the rect,
         * so getBoundingClientRect (and the IntersectionObserver root
         * comparison built on it) tracks page scroll. */
        x -= g_scroll_x;
        y -= g_scroll_y;
    }
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "x", JS_NewFloat64(ctx, x));
    JS_SetPropertyStr(ctx, o, "y", JS_NewFloat64(ctx, y));
    JS_SetPropertyStr(ctx, o, "width", JS_NewFloat64(ctx, w));
    JS_SetPropertyStr(ctx, o, "height", JS_NewFloat64(ctx, h));
    JS_SetPropertyStr(ctx, o, "top", JS_NewFloat64(ctx, y));
    JS_SetPropertyStr(ctx, o, "right", JS_NewFloat64(ctx, x + w));
    JS_SetPropertyStr(ctx, o, "bottom", JS_NewFloat64(ctx, y + h));
    JS_SetPropertyStr(ctx, o, "left", JS_NewFloat64(ctx, x));
    JS_SetPropertyStr(ctx, o, "toJSON", JS_NewCFunction(ctx, nb_rect_tojson, "toJSON", 0));
    return o;
}
static double nb_efp_num(JSContext *ctx, JSValueConst v) {
    double d = 0;
    JS_ToFloat64(ctx, &d, v);
    return d;
}
/* document.elementsFromPoint(x, y): elements whose layout box contains the
 * point, topmost first (reverse document/paint order). Polymer/ShadyDOM
 * feature-detects and calls this; it was simply absent (youtube.com boot). */
static void nb_efp_collect(JSContext *ctx, NbNode *n, double px, double py, JSValue arr, int *cnt) {
    if (!n) return;
    for (NbNode *c = n->first_child; c; c = c->next_sibling) {
        if (c->tag && c->tag[0] && c->tag[0] != '#') {
            JSValue w = push_node(ctx, c);
            JSValue r = nb_el_getBoundingClientRect(ctx, w, 0, NULL);
            JSValue vx = JS_GetPropertyStr(ctx, r, "left");
            JSValue vy = JS_GetPropertyStr(ctx, r, "top");
            JSValue vr = JS_GetPropertyStr(ctx, r, "right");
            JSValue vb = JS_GetPropertyStr(ctx, r, "bottom");
            double x0 = nb_efp_num(ctx, vx), y0 = nb_efp_num(ctx, vy);
            double x1 = nb_efp_num(ctx, vr), y1 = nb_efp_num(ctx, vb);
            JS_FreeValue(ctx, vx); JS_FreeValue(ctx, vy);
            JS_FreeValue(ctx, vr); JS_FreeValue(ctx, vb);
            JS_FreeValue(ctx, r);
            if (px >= x0 && px < x1 && py >= y0 && py < y1) {
                JS_SetPropertyUint32(ctx, arr, (uint32_t)(*cnt)++, w);
            } else {
                JS_FreeValue(ctx, w);
            }
        }
        nb_efp_collect(ctx, c, px, py, arr, cnt);
    }
}
static JSValue nb_doc_elementsFromPoint(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val;
    double px = argc > 0 ? nb_efp_num(ctx, argv[0]) : 0;
    double py = argc > 1 ? nb_efp_num(ctx, argv[1]) : 0;
    JSValue arr = JS_NewArray(ctx);
    int cnt = 0;
    if (g_dom_root) nb_efp_collect(ctx, g_dom_root, px, py, arr, &cnt);
    JSValue out = JS_NewArray(ctx);
    for (int i = cnt - 1; i >= 0; i--) {
        JSValue v = JS_GetPropertyUint32(ctx, arr, (uint32_t)i);
        JS_SetPropertyUint32(ctx, out, (uint32_t)(cnt - 1 - i), v);
    }
    JS_FreeValue(ctx, arr);
    return out;
}
static JSValue nb_doc_elementFromPoint(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    JSValue arr = nb_doc_elementsFromPoint(ctx, this_val, argc, argv);
    JSValue first = JS_GetPropertyUint32(ctx, arr, 0);
    JS_FreeValue(ctx, arr);
    return JS_IsUndefined(first) ? JS_NULL : first;
}
