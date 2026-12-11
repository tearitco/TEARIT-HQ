/* nb_worker_children_nodes.c - children/childNodes getters (mechanical extract, single-TU include) */
static NbNode *nb_childnodes_root(JSContext *ctx, JSValueConst v);
static void collect_children_into(JSContext *ctx, NbNode *n, JSValue arr, int *i) {
    if (!n) return;
    for (const NbNode *c = n->first_child; c; c = c->next_sibling) {
        if (!c->tag || !c->tag[0] || c->tag[0] == '#') continue;   /* elements only (no doctype/text/comment) */
        JS_DefinePropertyValueUint32(ctx, arr, (uint32_t)(*i)++, push_node(ctx, (NbNode *)c),
            JS_PROP_HAS_VALUE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        nb_list_add_named(ctx, arr, (NbNode *)c);
    }
}
static JSValue nb_live_refresh_children(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue rv = JS_GetPropertyStr(ctx, this_val, "__nb_live_root");
    NbNode *root = JS_IsObject(rv) ? get_node(ctx, rv) : NULL;
    if (!root && JS_IsObject(rv)) root = nb_childnodes_root(ctx, rv);
    JS_FreeValue(ctx, rv);
    JSValue oldlv = JS_GetPropertyStr(ctx, this_val, "length");
    uint32_t oldlen = 0; JS_ToUint32(ctx, &oldlen, oldlv); JS_FreeValue(ctx, oldlv);
    for (uint32_t k = 0; k < oldlen; k++) { JSAtom ak = JS_NewAtomUInt32(ctx, k); JS_DeleteProperty(ctx, this_val, ak, 0); JS_FreeAtom(ctx, ak); }
    int i = 0;
    if (root) collect_children_into(ctx, root, (JSValue)this_val, &i);
    nb_list_set_length(ctx, (JSValue)this_val, (uint32_t)i);
    nb_hc_add_named_props(ctx, (JSValue)this_val);
    return JS_UNDEFINED;
}
static JSValue nb_make_live_children(JSContext *ctx, JSValue arr, JSValueConst root_val) {
    JS_SetPropertyStr(ctx, arr, "__nb_live_root", JS_DupValue(ctx, root_val));
    JS_SetPropertyStr(ctx, arr, "__nb_live_refresh", JS_NewCFunction(ctx, nb_live_refresh_children, "__nb_live_refresh", 0));
    return nb_live_wrap_proxy(ctx, arr);
}
static JSValue nb_el_children(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) n = nb_childnodes_root(ctx, this_val);   /* ParentNode on Document */
    JSValue arr = JS_NewObject(ctx);
    int i = 0;
    if (n) collect_children_into(ctx, n, arr, &i);
    nb_list_set_length(ctx, arr, (uint32_t)i);
    nb_list_proto(ctx, arr, "HTMLCollection");
    arr = nb_make_live_children(ctx, arr, this_val);
    return arr;
}
/* childNodes collection: ALL children incl. text/comment (unlike
 * children, which skips non-elements). */
static void collect_childnodes_into(JSContext *ctx, NbNode *n, JSValue arr, int *i) {
    if (!n) return;
    for (const NbNode *c = n->first_child; c; c = c->next_sibling) {
        if (!c->tag && !c->text) continue;
        JS_DefinePropertyValueUint32(ctx, arr, (uint32_t)(*i)++, push_node(ctx, (NbNode *)c),
            JS_PROP_HAS_VALUE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        nb_list_add_named(ctx, arr, (NbNode *)c);
    }
}
/* Resolve a childNodes receiver to its NbNode. The live document
 * object is a prelude plain object without NODEKEY: nodeType 9 maps
 * to the parsed tree root. */
static NbNode *nb_childnodes_root(JSContext *ctx, JSValueConst v) {
    NbNode *n = JS_IsObject(v) ? get_node(ctx, v) : NULL;
    if (!n && JS_IsObject(v)) {
        JSValue nt = JS_GetPropertyStr(ctx, v, "nodeType");
        int32_t t = 0;
        JS_ToInt32(ctx, &t, nt);
        JS_FreeValue(ctx, nt);
        if (t == 9) n = g_dom_root;
    }
    return n;
}
static JSValue nb_live_refresh_childnodes(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue rv = JS_GetPropertyStr(ctx, this_val, "__nb_live_root");
    NbNode *root = JS_IsObject(rv) ? nb_childnodes_root(ctx, rv) : NULL;
    JS_FreeValue(ctx, rv);
    JSValue oldlv = JS_GetPropertyStr(ctx, this_val, "length");
    uint32_t oldlen = 0; JS_ToUint32(ctx, &oldlen, oldlv); JS_FreeValue(ctx, oldlv);
    for (uint32_t k = 0; k < oldlen; k++) { JSAtom ak = JS_NewAtomUInt32(ctx, k); JS_DeleteProperty(ctx, this_val, ak, 0); JS_FreeAtom(ctx, ak); }
    int i = 0;
    if (root) collect_childnodes_into(ctx, root, (JSValue)this_val, &i);
    nb_list_set_length(ctx, (JSValue)this_val, (uint32_t)i);
    nb_hc_add_named_props(ctx, (JSValue)this_val);
    return JS_UNDEFINED;
}
/* Spec: Node.childNodes is a CACHED live NodeList - identity stable
 * (el.childNodes === el.childNodes) and reflecting later mutations.
 * Cache the live proxy on the wrapper (WPT Node-childNodes). */
static JSValue nb_el_childNodes(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue cached = JS_GetPropertyStr(ctx, this_val, "__nb_childNodes_cache");
    if (JS_IsObject(cached)) return cached;
    JS_FreeValue(ctx, cached);
    NbNode *n = nb_childnodes_root(ctx, this_val);
    JSValue arr = JS_NewArray(ctx);
    int i = 0;
    if (n) collect_childnodes_into(ctx, n, arr, &i);
    nb_list_set_length(ctx, arr, (uint32_t)i);
    nb_list_proto(ctx, arr, "NodeList");
    JS_SetPropertyStr(ctx, arr, "__nb_live_root", JS_DupValue(ctx, this_val));
    JS_SetPropertyStr(ctx, arr, "__nb_live_refresh", JS_NewCFunction(ctx, nb_live_refresh_childnodes, "__nb_live_refresh", 0));
    arr = nb_live_wrap_proxy(ctx, arr);
    JS_SetPropertyStr(ctx, this_val, "__nb_childNodes_cache", JS_DupValue(ctx, arr));
    return arr;
}
