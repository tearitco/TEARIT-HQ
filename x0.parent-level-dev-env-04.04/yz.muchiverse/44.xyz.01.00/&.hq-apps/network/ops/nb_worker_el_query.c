/* nb_worker_el_query.c - element query/collection methods (mechanical extract, single-TU include) */
static JSValue nb_el_querySelector(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    char *owned = NULL;
    const char *sel = (argc > 0) ? (owned = JS_ToCString(ctx, argv[0])) : NULL;
    if (sel && nb_sel_invalid(sel)) { JSValue e = nb_sel_throw_syntax(ctx, sel); JS_FreeCString(ctx, owned); return e; }
    NbNode *hit = NULL;
    /* descendants only: query_first() tests the node it is given, so start at
     * the children rather than at n, or an element would match itself. */
    NbNode *old_scope = g_sel_scope; g_sel_scope = n;
    if (n && sel)
        for (NbNode *c = n->first_child; c && !hit; c = c->next_sibling)
            hit = query_first(c, sel);
    g_sel_scope = old_scope;
    JS_FreeCString(ctx, owned);
    return hit ? push_node(ctx, hit) : JS_NULL;
}
static JSValue nb_el_querySelectorAll(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    char *owned = NULL;
    const char *sel = (argc > 0) ? (owned = JS_ToCString(ctx, argv[0])) : NULL;
    if (sel && nb_sel_invalid(sel)) { JSValue e = nb_sel_throw_syntax(ctx, sel); JS_FreeCString(ctx, owned); return e; }
    JSValue arr = JS_NewArray(ctx);
    NbNode *old_scope = g_sel_scope; g_sel_scope = n;
    if (n && sel) {
        int i = 0;
        for (NbNode *c = n->first_child; c; c = c->next_sibling)
            qsa_into(ctx, c, sel, arr, &i);
        JS_SetPropertyStr(ctx, arr, "length", JS_NewInt32(ctx, i));
    }
    g_sel_scope = old_scope;
    JS_FreeCString(ctx, owned);
    nb_list_proto(ctx, arr, "NodeList");
    return arr;
}
static JSValue nb_el_getElementsByTagName(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    char *owned = NULL;
    const char *tag = (argc > 0) ? (owned = JS_ToCString(ctx, argv[0])) : NULL;
    JSValue arr = JS_NewObject(ctx);
    int i = 0;
    if (n) {
        for (NbNode *c = n->first_child; c; c = c->next_sibling)
            collect_tag_into(ctx, c, tag, arr, &i);   /* descendants only, as above */
    }
    nb_list_set_length(ctx, arr, (uint32_t)i);
    nb_list_proto(ctx, arr, "HTMLCollection");
    nb_hc_add_named_props(ctx, arr);
    arr = nb_make_live_tag(ctx, arr, this_val, tag);
    JS_FreeCString(ctx, owned);
    return arr;
}
static JSValue nb_el_getElementsByTagNameNS(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    char *ns_owned = NULL, *local_owned = NULL;
    const char *ns = NULL, *local = NULL;
    if (argc > 0 && !JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0])) ns = ns_owned = JS_ToCString(ctx, argv[0]);
    if (argc > 1 && !JS_IsNull(argv[1]) && !JS_IsUndefined(argv[1])) local = local_owned = JS_ToCString(ctx, argv[1]);
    /* ns "" means null namespace per DOM; keep as "" */
    JSValue arr = JS_NewObject(ctx);
    int i = 0;
    if (n) {
        for (NbNode *c = n->first_child; c; c = c->next_sibling)
            collect_tagns_into(ctx, c, ns, local, arr, &i);
    }
    nb_list_set_length(ctx, arr, (uint32_t)i);
    nb_list_proto(ctx, arr, "HTMLCollection");
    nb_hc_add_named_props(ctx, arr);
    arr = nb_make_live_tagns(ctx, arr, this_val, ns, local);
    JS_FreeCString(ctx, ns_owned);
    JS_FreeCString(ctx, local_owned);
    return arr;
}
static JSValue nb_el_getElementsByClassName(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    char *owned = NULL;
    const char *tok = (argc > 0) ? (owned = JS_ToCString(ctx, argv[0])) : NULL;
    JSValue arr = JS_NewObject(ctx);
    int i = 0;
    if (n && tok && *tok) {
        for (NbNode *c = n->first_child; c; c = c->next_sibling)
            collect_cls_into(ctx, c, tok, arr, &i);
    }
    nb_list_set_length(ctx, arr, (uint32_t)i);
    nb_list_proto(ctx, arr, "HTMLCollection");
    nb_hc_add_named_props(ctx, arr);
    arr = nb_make_live_cls(ctx, arr, this_val, tok);
    JS_FreeCString(ctx, owned);
    return arr;
}
