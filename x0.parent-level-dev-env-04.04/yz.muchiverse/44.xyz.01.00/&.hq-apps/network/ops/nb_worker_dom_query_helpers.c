/* nb_worker_dom_query_helpers.c - document query helpers (mechanical extract, single-TU include) */
static JSValue nb_dom_getElementById(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    char *owned = NULL;
    const char *id = (argc > 0) ? (owned = JS_ToCString(ctx, argv[0])) : NULL;
    if (!id || !*id || !g_dom_root) { JS_FreeCString(ctx, owned); return JS_NULL; }
    for (const NbNode *c = g_dom_root->first_child; c; c = c->next_sibling) {
        NbNode *r = find_by_id(c, id);
        if (r) { JS_FreeCString(ctx, owned); return push_node(ctx, r); }
    }
    JS_FreeCString(ctx, owned);
    return JS_NULL;
}
static int nb_tag_match(NbNode *n, const char *tag) {
    if (!n || !n->tag || !n->tag[0]) return 0;
    if (!tag || !*tag || !strcmp(tag, "*")) return n->tag[0] != '#';
    if (n->tag[0] == '#') return 0;
    const char *nns = n->ns ? (n->ns[0] ? n->ns : NULL) : "http://www.w3.org/1999/xhtml";
    const char *qname = (n->qname && n->qname[0]) ? n->qname : n->tag;
    if (nns && strcmp(nns, "http://www.w3.org/1999/xhtml") == 0) {
        /* HTML document: match if element qualified name is qualifiedName in ASCII lowercase */
        const char *a = qname, *b = tag;
        while (*a && *b) {
            char cb = (*b >= 'A' && *b <= 'Z') ? (*b + 32) : *b;
            if (*a != cb) return 0;
            a++; b++;
        }
        return *a == 0 && *b == 0;
    }
    /* Non-HTML ns: case-sensitive */
    return strcmp(qname, tag) == 0;
}
static void collect_tag_into(JSContext *ctx, NbNode *n, const char *tag, JSValue arr, int *i) {
    if (!n) return;
    if (nb_tag_match(n, tag)) {
        JS_DefinePropertyValueUint32(ctx, arr, (uint32_t)(*i)++, push_node(ctx, n),
            JS_PROP_HAS_VALUE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
    }
    for (const NbNode *c = n->first_child; c; c = c->next_sibling)
        collect_tag_into(ctx, (NbNode *)c, tag, arr, i);
}
static JSValue nb_live_refresh_tag(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue rv = JS_GetPropertyStr(ctx, this_val, "__nb_live_root");
    NbNode *root = NULL;
    if (JS_IsNull(rv) || JS_IsUndefined(rv)) root = g_dom_root;
    else if (JS_IsObject(rv)) root = get_node(ctx, rv);
    JS_FreeValue(ctx, rv);
    JSValue tv = JS_GetPropertyStr(ctx, this_val, "__nb_live_tag");
    const char *tag = JS_IsString(tv) ? JS_ToCString(ctx, tv) : NULL;
    JSValue oldlv = JS_GetPropertyStr(ctx, this_val, "length");
    uint32_t oldlen = 0; JS_ToUint32(ctx, &oldlen, oldlv); JS_FreeValue(ctx, oldlv);
    for (uint32_t k = 0; k < oldlen; k++) { JSAtom ak = JS_NewAtomUInt32(ctx, k); JS_DeleteProperty(ctx, this_val, ak, 0); JS_FreeAtom(ctx, ak); }
    int i = 0;
    if (root) {
        for (NbNode *c = root->first_child; c; c = c->next_sibling)
            collect_tag_into(ctx, c, tag, (JSValue)this_val, &i);
    }
    JS_FreeCString(ctx, tag); JS_FreeValue(ctx, tv);
    nb_list_set_length(ctx, (JSValue)this_val, (uint32_t)i);
    nb_hc_add_named_props(ctx, (JSValue)this_val);
    return JS_UNDEFINED;
}
static JSValue nb_make_live_tag(JSContext *ctx, JSValue arr, JSValue root, const char *tag) {
    JS_SetPropertyStr(ctx, arr, "__nb_live_root", JS_DupValue(ctx, root));
    if (tag) JS_SetPropertyStr(ctx, arr, "__nb_live_tag", JS_NewString(ctx, tag));
    else JS_SetPropertyStr(ctx, arr, "__nb_live_tag", JS_NULL);
    JS_SetPropertyStr(ctx, arr, "__nb_live_refresh", JS_NewCFunction(ctx, nb_live_refresh_tag, "__nb_live_refresh", 0));
    return nb_live_wrap_proxy(ctx, arr);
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
    nb_list_set_length(ctx, arr, (uint32_t)i);
    nb_list_proto(ctx, arr, "HTMLCollection");
    nb_hc_add_named_props(ctx, arr);
    arr = nb_make_live_tag(ctx, arr, JS_NULL, tag);
    JS_FreeCString(ctx, owned);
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

static JSValue nb_live_refresh_tagns(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue rv = JS_GetPropertyStr(ctx, this_val, "__nb_live_root");
    NbNode *root = NULL;
    if (JS_IsNull(rv) || JS_IsUndefined(rv)) root = g_dom_root; /* document */
    else if (JS_IsObject(rv)) root = get_node(ctx, rv);
    JS_FreeValue(ctx, rv);
    JSValue nv = JS_GetPropertyStr(ctx, this_val, "__nb_live_ns");
    JSValue lv = JS_GetPropertyStr(ctx, this_val, "__nb_live_local");
    const char *ns = JS_IsString(nv) ? JS_ToCString(ctx, nv) : NULL;
    const char *local = JS_IsString(lv) ? JS_ToCString(ctx, lv) : NULL;
    /* clear old indexed props */
    JSValue oldlv = JS_GetPropertyStr(ctx, this_val, "length");
    uint32_t oldlen = 0; JS_ToUint32(ctx, &oldlen, oldlv); JS_FreeValue(ctx, oldlv);
    for (uint32_t k = 0; k < oldlen; k++) { JSAtom ak = JS_NewAtomUInt32(ctx, k); JS_DeleteProperty(ctx, this_val, ak, 0); JS_FreeAtom(ctx, ak); }
    int i = 0;
    if (root) {
        for (NbNode *c = root->first_child; c; c = c->next_sibling)
            collect_tagns_into(ctx, c, ns, local, (JSValue)this_val, &i);
    }
    JS_FreeCString(ctx, ns); JS_FreeCString(ctx, local);
    JS_FreeValue(ctx, nv); JS_FreeValue(ctx, lv);
    nb_list_set_length(ctx, (JSValue)this_val, (uint32_t)i);
    nb_hc_add_named_props(ctx, (JSValue)this_val);
    return JS_UNDEFINED;
}
static JSValue nb_make_live_tagns(JSContext *ctx, JSValue arr, JSValue root, const char *ns, const char *local) {
    JS_SetPropertyStr(ctx, arr, "__nb_live_root", JS_DupValue(ctx, root));
    if (ns) JS_SetPropertyStr(ctx, arr, "__nb_live_ns", JS_NewString(ctx, ns));
    else JS_SetPropertyStr(ctx, arr, "__nb_live_ns", JS_NULL);
    if (local) JS_SetPropertyStr(ctx, arr, "__nb_live_local", JS_NewString(ctx, local));
    else JS_SetPropertyStr(ctx, arr, "__nb_live_local", JS_NULL);
    JS_SetPropertyStr(ctx, arr, "__nb_live_refresh", JS_NewCFunction(ctx, nb_live_refresh_tagns, "__nb_live_refresh", 0));
    return nb_live_wrap_proxy(ctx, arr);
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
    nb_list_set_length(ctx, arr, (uint32_t)i);
    nb_list_proto(ctx, arr, "HTMLCollection");
    nb_hc_add_named_props(ctx, arr);
    arr = nb_make_live_tagns(ctx, arr, JS_NULL, ns, local);
    JS_FreeCString(ctx, ns_owned);
    JS_FreeCString(ctx, local_owned);
    return arr;
}
static void qsa_into(JSContext *ctx, NbNode *n, const char *sel, JSValue arr, int *i) {
    if (!n) return;
    if (match_any_selector(n, sel)) {
        JS_DefinePropertyValueUint32(ctx, arr, (uint32_t)(*i)++, push_node(ctx, n),
            JS_PROP_HAS_VALUE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
    }
    for (const NbNode *c = n->first_child; c; c = c->next_sibling)
        qsa_into(ctx, (NbNode *)c, sel, arr, i);
}
static JSValue nb_dom_querySelector(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    char *owned = NULL;
    const char *sel = (argc > 0) ? (owned = JS_ToCString(ctx, argv[0])) : NULL;
    if (sel && nb_sel_invalid(sel)) { JSValue e = nb_sel_throw_syntax(ctx, sel); JS_FreeCString(ctx, owned); return e; }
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
    if (sel && nb_sel_invalid(sel)) { JSValue e = nb_sel_throw_syntax(ctx, sel); JS_FreeCString(ctx, owned); return e; }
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
