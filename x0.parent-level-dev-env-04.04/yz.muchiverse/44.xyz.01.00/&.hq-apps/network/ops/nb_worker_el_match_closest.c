/* nb_worker_el_match_closest.c - element localName/matches/closest (mechanical extract, single-TU include) */
/* el.matches(sel) / el.closest(sel). matches() tests the element ITSELF -
 * that is the whole difference from querySelector, which is scoped BELOW its
 * receiver. closest() walks self-then-ancestors, which is what makes it
 * usable on an event target. */
static JSValue nb_el_localName(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    if (n && n->local_name && n->local_name[0]) return JS_NewString(ctx, n->local_name);
    return JS_NewString(ctx, (n && n->tag) ? n->tag : "");
}
static JSValue nb_el_matches(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    char *owned = NULL;
    const char *sel = (argc > 0) ? (owned = JS_ToCString(ctx, argv[0])) : NULL;
    if (sel && nb_sel_invalid(sel)) { JSValue e = nb_sel_throw_syntax(ctx, sel); JS_FreeCString(ctx, owned); return e; }
    NbNode *old_scope = g_sel_scope; g_sel_scope = n;
    int r = (n && sel) ? match_any_selector(n, sel) : 0;
    g_sel_scope = old_scope;
    JS_FreeCString(ctx, owned);
    return JS_NewBool(ctx, r);
}
static JSValue nb_el_closest(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    char *owned = NULL;
    const char *sel = (argc > 0) ? (owned = JS_ToCString(ctx, argv[0])) : NULL;
    if (sel && nb_sel_invalid(sel)) { JSValue e = nb_sel_throw_syntax(ctx, sel); JS_FreeCString(ctx, owned); return e; }
    NbNode *hit = NULL;
    NbNode *old_scope = g_sel_scope; g_sel_scope = n;
    if (n && sel)
        for (NbNode *p = n; p; p = p->parent)
            if (match_any_selector(p, sel)) { hit = p; break; }
    g_sel_scope = old_scope;
    JS_FreeCString(ctx, owned);
    return hit ? push_node(ctx, hit) : JS_NULL;
}
