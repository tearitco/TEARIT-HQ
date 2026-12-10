/* nb_worker_doc_import_adopt.c - document.importNode/adoptNode bindings (mechanical extract, single-TU include) */
static JSValue nb_doc_importNode(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc < 1 || !JS_IsObject(argv[0]))
        return nb_doc_throw_dom(ctx, "TypeError", "importNode requires a node");
    NbNode *n = get_node(ctx, argv[0]);
    if (!n) {
        JSValue nt = JS_GetPropertyStr(ctx, argv[0], "nodeType");
        int32_t nodeType = 0; JS_ToInt32(ctx, &nodeType, nt); JS_FreeValue(ctx, nt);
        if (nodeType == 9)
            return nb_doc_throw_dom(ctx, "NotSupportedError", "importNode: cannot import a document");
        if (nodeType == 2) {
            JSValue a = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, a, "nodeType", JS_NewInt32(ctx, 2));
            JSValue v;
            v = JS_GetPropertyStr(ctx, argv[0], "name"); JS_SetPropertyStr(ctx, a, "name", JS_DupValue(ctx, v)); JS_SetPropertyStr(ctx, a, "nodeName", JS_DupValue(ctx, v)); JS_FreeValue(ctx, v);
            v = JS_GetPropertyStr(ctx, argv[0], "localName"); JS_SetPropertyStr(ctx, a, "localName", v);
            v = JS_GetPropertyStr(ctx, argv[0], "prefix"); JS_SetPropertyStr(ctx, a, "prefix", v);
            v = JS_GetPropertyStr(ctx, argv[0], "namespaceURI"); JS_SetPropertyStr(ctx, a, "namespaceURI", v);
            v = JS_GetPropertyStr(ctx, argv[0], "value"); JS_SetPropertyStr(ctx, a, "value", v);
            JS_SetPropertyStr(ctx, a, "specified", JS_NewBool(ctx, 1));
            JS_SetPropertyStr(ctx, a, "ownerElement", JS_NULL);
            nb_set_owner_prop(ctx, a, this_val);
            return a;
        }
        return nb_doc_throw_dom(ctx, "NotFoundError", "importNode: unknown node");
    }
    if (n->tag && !strcmp(n->tag, "#document"))
        return nb_doc_throw_dom(ctx, "NotSupportedError", "importNode: cannot import a document");
    int deep = 0;
    if (argc > 1) deep = JS_ToBool(ctx, argv[1]);
    NbNode *c = nbi_clone(n, deep);
    if (!c) return JS_ThrowOutOfMemory(ctx);
    JSValue w;
    if (nb_is_doc_fragment_node(c))
        w = make_fragment_wrapper(ctx, c, "#document-fragment");
    else
        w = push_node(ctx, c);
    nb_set_owner_prop(ctx, w, this_val);
    return w;
}
static JSValue nb_doc_adoptNode(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc < 1 || !JS_IsObject(argv[0]))
        return nb_doc_throw_dom(ctx, "TypeError", "adoptNode requires a node");
    NbNode *n = get_node(ctx, argv[0]);
    if (!n) {
        JSValue nt = JS_GetPropertyStr(ctx, argv[0], "nodeType");
        int32_t nodeType = 0; JS_ToInt32(ctx, &nodeType, nt); JS_FreeValue(ctx, nt);
        if (nodeType == 9)
            return nb_doc_throw_dom(ctx, "NotSupportedError", "adoptNode: cannot adopt a document");
        return nb_doc_throw_dom(ctx, "NotFoundError", "adoptNode: unknown node");
    }
    if (n->tag && !strcmp(n->tag, "#document"))
        return nb_doc_throw_dom(ctx, "NotSupportedError", "adoptNode: cannot adopt a document");
    if (n->parent) node_detach(n);
    nb_set_owner_prop(ctx, argv[0], this_val);
    return JS_DupValue(ctx, argv[0]);
}
