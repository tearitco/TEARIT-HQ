/* nb_worker_fragment_utils.c - DocumentFragment insertion/validation helpers (mechanical extract, single-TU include) */
/* ---- DocumentFragment insertion (2026-11-11) ----
 * A fragment is not a node a tree can hold: inserting one MOVES its children
 * into the target, in order, and leaves the fragment empty (DOM insertion
 * steps). `ctx` NULL keeps the call record-free for the ParentNode helpers
 * (append/prepend/before/after/replaceChildren), which have never emitted
 * childList records; appendChild/insertBefore/replaceChild pass ctx and get
 * one record per moved child. The emptied fragment stays on the orphan list
 * so a wrapper still pointing at it remains valid and teardown frees it. */
static int nb_is_doc_fragment_node(const NbNode *n) {
    return n && n->tag && !strcmp(n->tag, "#document-fragment");
}
static int nb_node_is_ancestor(const NbNode *anc, const NbNode *n) {
    for (const NbNode *p = n; p; p = p->parent)
        if (p == anc) return 1;
    return 0;
}
static void nb_insert_fragment_children(JSContext *ctx, NbNode *parent, NbNode *frag, NbNode *ref) {
    NbNode *c = frag->first_child;
    frag->first_child = NULL;
    frag->last_child = NULL;
    while (c) {
        NbNode *nx = c->next_sibling;
        c->parent = NULL;
        c->next_sibling = NULL;
        local_insert_before(parent, c, ref);
        if (ctx) nb_mutation_notify_childlist(ctx, parent, c, NULL, NULL, ref);
        c = nx;
    }
}
static JSValue nb_throw_dom_ex(JSContext *ctx, const char *name, int code, const char *msg) {
    JSValue glob = JS_GetGlobalObject(ctx);
    JSValue domex = JS_GetPropertyStr(ctx, glob, "DOMException");
    JSValue er;
    if (JS_IsFunction(ctx, domex)) {
        JSValue args[2] = { JS_NewString(ctx, msg ? msg : ""), JS_NewString(ctx, name ? name : "Error") };
        er = JS_CallConstructor(ctx, domex, 2, args);
        JS_FreeValue(ctx, args[0]);
        JS_FreeValue(ctx, args[1]);
        if (JS_IsException(er)) { JS_FreeValue(ctx, er); er = JS_UNDEFINED; }
    } else er = JS_UNDEFINED;
    JS_FreeValue(ctx, domex);
    JS_FreeValue(ctx, glob);
    if (JS_IsUndefined(er)) {
        er = JS_NewError(ctx);
        JS_SetPropertyStr(ctx, er, "name", JS_NewString(ctx, name ? name : "Error"));
        JS_SetPropertyStr(ctx, er, "code", JS_NewInt32(ctx, code));
        JS_SetPropertyStr(ctx, er, "message", JS_NewString(ctx, msg ? msg : ""));
    }
    return JS_Throw(ctx, er);
}
static JSValue nb_throw_hierarchy(JSContext *ctx, const char *msg) {
    return nb_throw_dom_ex(ctx, "HierarchyRequestError", 3, msg);
}
static JSValue nb_throw_notfound(JSContext *ctx, const char *msg) {
    return nb_throw_dom_ex(ctx, "NotFoundError", 8, msg);
}
