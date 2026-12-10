/* nb_worker_doc_node_helpers.c - document owner/DOM-exception helpers (mechanical extract, single-TU include) */
static void nb_set_owner_prop(JSContext *ctx, JSValue wrapper, JSValueConst owner_doc) {
    if (JS_IsObject(wrapper) && JS_IsObject(owner_doc))
        JS_SetPropertyStr(ctx, wrapper, "__nb_owner", JS_DupValue(ctx, owner_doc));
}
static JSValue nb_doc_throw_dom(JSContext *ctx, const char *name, const char *msg) {
    if (name && strcmp(name, "TypeError") == 0)
        return JS_ThrowTypeError(ctx, "%s", msg ? msg : "TypeError");
    int code = 0;
    if (name) {
        if (!strcmp(name, "NotFoundError")) code = 8;
        else if (!strcmp(name, "NotSupportedError")) code = 9;
        else if (!strcmp(name, "HierarchyRequestError")) code = 3;
        else if (!strcmp(name, "InvalidStateError")) code = 11;
    }
    return nb_throw_dom_ex(ctx, name ? name : "Error", code, msg);
}
