/* nb_worker_el_offset_helpers.c - element offset/dimension helpers (mechanical extract, single-TU include) */
static double nb_content_h(NbNode *n);
static int nb_flex_is_column(NbCssStyle *st); /* def in layout_metrics_state (included later) */
static double nb_box_w(NbNode *n);
static double nb_flex_stretched_h(NbNode *n);
static JSValue nb_el_offdim(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, int magic) {
    NbNode *n = get_this(ctx, this_val);
    if (magic >= 2) {
        double v = nb_client_dim(n, magic & 1);
        if (v == 0 && n && !css_hidden(n)) {
            NbCssStyle st;
            nb_css_resolve(g_css, n, nb_attr_get(n, "style"), &st);
            if (magic & 1) { if (!st.has_height) { double sh = nb_flex_stretched_h(n); v = sh >= 0 ? sh : nb_content_h(n); } }
            /* width fallback deliberately NOT applied to clientWidth:
               the house model reports declared sizes only (pinned by
               nb_scroll_metrics inner-width-is-client). */
        }
        return JS_NewFloat64(ctx, v);
    }
    int which = magic;
    double v = 0;
    if (n && !css_hidden(n)) {
        NbCssStyle st;
        nb_css_resolve(g_css, n, nb_attr_get(n, "style"), &st);
        if (which) { if (st.has_height) v = st.height; else { double sh = nb_flex_stretched_h(n); v = sh >= 0 ? sh : nb_content_h(n); } }
        else if (st.has_width) v = st.width;
        else {
            /* offsetWidth of an auto-width flex COLUMN item is its
               stretched column-line width (nb_box_w), not 0. Row items
               keep the declared-only rule above (pinned by nb_flex). */
            v = 0;
            if (n->parent && n->parent->tag) {
                NbCssStyle pst;
                nb_css_resolve(g_css, n->parent, nb_attr_get(n->parent, "style"), &pst);
                if (nb_flex_is_column(&pst))
                    v = nb_box_w(n);
            }
        }
    }
    return JS_NewFloat64(ctx, v);
}

static NbNode *nb_offset_parent_node(NbNode *n);

/* offsetLeft/offsetTop (2026-12-10): position relative to offsetParent
 * (nearest ancestor element, per nb_el_offset_parent above - body in the
 * common case), from the same layout_xy model getBoundingClientRect uses,
 * MINUS the renderer's content inset (offset* coordinates are
 * document-relative, inset-free). This is what WPT check-layout-th reads;
 * before this it returned undefined for every element. */
static JSValue nb_el_offset_pos(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, int magic) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    if (!n || css_hidden(n)) return JS_NewFloat64(ctx, 0);
    double x, y;
    layout_xy(n, &x, &y);
    NbNode *p = nb_offset_parent_node(n);
    if (p && p != n && !(p->tag && !strcasecmp(p->tag, "body"))) {
        double px, py;
        layout_xy(p, &px, &py);
        x -= px; y -= py;
    }
    if (n->tag && !strcasecmp(n->tag, "body")) { x = 0; y = 0; }
    /* offsetParent is body's content box origin in this model; layout_xy
       already includes ancestor padding/margins, so no inset adjustment
       here (inset is a renderer-chrome shift applied only in gbcr). */
    return JS_NewFloat64(ctx, magic ? y : x);
}

/* clientLeft/clientTop: border widths. Our box model has no borders,
 * so these are 0 (check-layout-th sums clientLeft+offsetLeft). */
static JSValue nb_el_client_edge(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    return JS_NewFloat64(ctx, 0);
}

/* The offsetParent element: nearest ancestor with a positioning context
 * (position != static), else body, else null. (Was: immediate parent -
 * which made offsetLeft parent-relative where the spec - and every
 * layout test - expects offsetParent-relative, i.e. body-relative for
 * unpositioned trees. 2026-12-10, WPT flex geometry.) */
static NbNode *nb_offset_parent_node(NbNode *n) {
    if (!n) return NULL;
    NbNode *body = NULL;
    for (NbNode *p = n->parent; p; p = p->parent) {
        if (!p->tag) continue;
        if (!strcasecmp(p->tag, "body")) { body = p; break; }
    }
    for (NbNode *p = n->parent; p; p = p->parent) {
        if (!p->tag) continue;
        NbCssStyle st;
        nb_css_resolve(g_css, p, nb_attr_get(p, "style"), &st);
        if (st.has_position) return p;   /* relative/absolute/fixed ancestor */
        if (!strcasecmp(p->tag, "body")) return p;
    }
    return body;
}
static JSValue nb_el_offset_parent(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    if (!n || css_hidden(n)) return JS_NULL;
    NbNode *p = nb_offset_parent_node(n);
    if (!p) return JS_NULL;
    return push_node(ctx, p);
}
