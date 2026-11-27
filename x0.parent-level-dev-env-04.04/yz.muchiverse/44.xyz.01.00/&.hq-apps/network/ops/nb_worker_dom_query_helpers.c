/* nb_worker_dom_query_helpers.c - document query helpers (mechanical extract, single-TU include) */
static JSValue nb_dom_getElementById(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    char *owned = NULL;
    const char *id = (argc > 0) ? (owned = JS_ToCString(ctx, argv[0])) : NULL;
    if (!id || !g_dom_root) { JS_FreeCString(ctx, owned); return JS_NULL; }
    for (const NbNode *c = g_dom_root->first_child; c; c = c->next_sibling) {
        NbNode *r = find_by_id(c, id);
        if (r) { JS_FreeCString(ctx, owned); return push_node(ctx, r); }
    }
    JS_FreeCString(ctx, owned);
    return JS_NULL;
}
static void collect_tag_into(JSContext *ctx, NbNode *n, const char *tag, JSValue arr, int *i) {
    if (!n) return;
    if (!tag || !*tag || !strcmp(tag, "*") || (n->tag && !strcasecmp(n->tag, tag))) {
        JS_DefinePropertyValueUint32(ctx, arr, (uint32_t)(*i)++, push_node(ctx, n),
            JS_PROP_HAS_VALUE | JS_PROP_ENUMERABLE);
    }
    for (const NbNode *c = n->first_child; c; c = c->next_sibling)
        collect_tag_into(ctx, (NbNode *)c, tag, arr, i);
}
static JSValue nb_dom_getElementsByTagName(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    char *owned = NULL;
    const char *tag = (argc > 0) ? (owned = JS_ToCString(ctx, argv[0])) : NULL;
    JSValue arr = JS_NewObject(ctx);
    int i = 0;
    if (g_dom_root) {
        for (const NbNode *c = g_dom_root->first_child; c; c = c->next_sibling)
            collect_tag_into(ctx, (NbNode *)c, tag, arr, &i);
    }
    JS_FreeCString(ctx, owned);
    nb_list_set_length(ctx, arr, (uint32_t)i);
    nb_list_proto(ctx, arr, "HTMLCollection");
    nb_hc_add_named_props(ctx, arr);
    return arr;
}
static void collect_tagns_into(JSContext *ctx, NbNode *n, const char *ns, const char *local, JSValue arr, int *i) {
    if (!n) return;
    if (n->tag && n->tag[0] && n->tag[0] != '#') {
        /* n->ns: NULL = default HTML ns; "" = explicit null ns; otherwise URI */
        const char *nns = n->ns ? (n->ns[0] ? n->ns : NULL) : "http://www.w3.org/1999/xhtml";
        const char *nlocal = (n->local_name && n->local_name[0]) ? n->local_name : n->tag;
        int ns_is_wild = ns && ns[0]=='*' && ns[1]==0;
        int ns_is_null = !ns || ns[0]==0; /* null or empty string = null namespace */
        int ns_ok = ns_is_wild ? 1 : (ns_is_null ? (nns == NULL) : (nns && strcmp(nns, ns) == 0));
        int local_ok = !local || (local[0]=='*' && local[1]==0) || (strcmp(nlocal, local) == 0);
        if (ns_ok && local_ok)
            JS_DefinePropertyValueUint32(ctx, arr, (uint32_t)(*i)++, push_node(ctx, n),
                JS_PROP_HAS_VALUE | JS_PROP_ENUMERABLE);
    }
    for (const NbNode *c = n->first_child; c; c = c->next_sibling)
        collect_tagns_into(ctx, (NbNode *)c, ns, local, arr, i);
}
static JSValue nb_dom_getElementsByTagNameNS(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    char *ns_owned = NULL, *local_owned = NULL;
    const char *ns = NULL, *local = NULL;
    if (argc > 0 && !JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0])) ns = ns_owned = JS_ToCString(ctx, argv[0]);
    if (argc > 1 && !JS_IsNull(argv[1]) && !JS_IsUndefined(argv[1])) local = local_owned = JS_ToCString(ctx, argv[1]);
    /* ns "" means null namespace per DOM; keep as "" */
    JSValue arr = JS_NewObject(ctx);
    int i = 0;
    if (g_dom_root) {
        for (const NbNode *c = g_dom_root->first_child; c; c = c->next_sibling)
            collect_tagns_into(ctx, (NbNode *)c, ns, local, arr, &i);
    }
    JS_FreeCString(ctx, ns_owned);
    JS_FreeCString(ctx, local_owned);
    nb_list_set_length(ctx, arr, (uint32_t)i);
    nb_list_proto(ctx, arr, "HTMLCollection");
    nb_hc_add_named_props(ctx, arr);
    return arr;
}
static void qsa_into(JSContext *ctx, NbNode *n, const char *sel, JSValue arr, int *i) {
    if (!n) return;
    if (match_any_selector(n, sel)) {
        JS_DefinePropertyValueUint32(ctx, arr, (uint32_t)(*i)++, push_node(ctx, n),
            JS_PROP_HAS_VALUE | JS_PROP_ENUMERABLE);
    }
    for (const NbNode *c = n->first_child; c; c = c->next_sibling)
        qsa_into(ctx, (NbNode *)c, sel, arr, i);
}
static JSValue nb_dom_querySelector(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    char *owned = NULL;
    const char *sel = (argc > 0) ? (owned = JS_ToCString(ctx, argv[0])) : NULL;
    if (!sel || !g_dom_root) { JS_FreeCString(ctx, owned); return JS_NULL; }
    NbNode *old_scope=g_sel_scope; g_sel_scope=g_dom_root;
    NbNode *hit = NULL;
    for (const NbNode *c = g_dom_root->first_child; c && !hit; c = c->next_sibling)
        hit = query_first((NbNode *)c, sel);
    g_sel_scope = old_scope;
    if (hit) { JS_FreeCString(ctx, owned); return push_node(ctx, hit); }
    JS_FreeCString(ctx, owned);
    return JS_NULL;
}
static JSValue nb_dom_querySelectorAll(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    char *owned = NULL;
    const char *sel = (argc > 0) ? (owned = JS_ToCString(ctx, argv[0])) : NULL;
    JSValue arr = JS_NewArray(ctx);
    NbNode *old_scope=g_sel_scope; g_sel_scope=g_dom_root;
    if (g_dom_root && sel) {
        int i = 0;
        for (const NbNode *c = g_dom_root->first_child; c; c = c->next_sibling)
            qsa_into(ctx, (NbNode *)c, sel, arr, &i);
        JS_SetPropertyStr(ctx, arr, "length", JS_NewInt32(ctx, i));
    }
    g_sel_scope = old_scope;
    JS_FreeCString(ctx, owned);
    nb_list_proto(ctx, arr, "NodeList");
    return arr;
}
