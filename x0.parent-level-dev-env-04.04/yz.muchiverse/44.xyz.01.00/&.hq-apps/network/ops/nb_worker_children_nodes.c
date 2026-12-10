/* nb_worker_children_nodes.c - children/childNodes getters (mechanical extract, single-TU include) */
static void collect_children_into(JSContext *ctx, NbNode *n, JSValue arr, int *i) {
    if (!n) return;
    for (const NbNode *c = n->first_child; c; c = c->next_sibling) {
        if (!c->tag || !c->tag[0]) continue;
        JS_DefinePropertyValueUint32(ctx, arr, (uint32_t)(*i)++, push_node(ctx, (NbNode *)c),
            JS_PROP_HAS_VALUE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        nb_list_add_named(ctx, arr, (NbNode *)c);
    }
}
static JSValue nb_live_refresh_children(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue rv = JS_GetPropertyStr(ctx, this_val, "__nb_live_root");
    NbNode *root = JS_IsObject(rv) ? get_node(ctx, rv) : NULL;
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
    JSValue arr = JS_NewObject(ctx);
    int i = 0;
    if (n) collect_children_into(ctx, n, arr, &i);
    nb_list_set_length(ctx, arr, (uint32_t)i);
    nb_list_proto(ctx, arr, "HTMLCollection");
    arr = nb_make_live_children(ctx, arr, this_val);
    return arr;
}
static JSValue nb_el_childNodes(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    JSValue arr = JS_NewArray(ctx);
    if (n) {
        int i = 0;
        for (const NbNode *c = n->first_child; c; c = c->next_sibling) {
            JS_SetPropertyUint32(ctx, arr, (uint32_t)i++, push_node(ctx, (NbNode *)c));  /* text nodes incl. */
        }
        JS_SetPropertyStr(ctx, arr, "length", JS_NewInt32(ctx, i));
    }
    return arr;
}
