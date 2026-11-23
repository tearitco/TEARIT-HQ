/* nb_worker_insert_before.c - Node.insertBefore (mechanical extract, single-TU include) */
static JSValue nb_el_insertBefore(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (argc < 1) return JS_ThrowTypeError(ctx, "insertBefore: argument required");
    NbNode *nn = JS_IsObject(argv[0]) ? get_node(ctx, argv[0]) : NULL;
    if (!nn) return JS_ThrowTypeError(ctx, "insertBefore: new node is not a Node");
    NbNode *rn = NULL;
    if (argc > 1 && !JS_IsNull(argv[1]) && !JS_IsUndefined(argv[1])) {
        rn = JS_IsObject(argv[1]) ? get_node(ctx, argv[1]) : NULL;
        if (!rn) return JS_ThrowTypeError(ctx, "insertBefore: ref node is not a Node");
    }
    if (!n) return JS_NULL;
    if (nn == n) return nb_throw_hierarchy(ctx, "HierarchyRequestError: cannot insert self");
    if (n->tag && (!strcmp(n->tag, "#comment") || !strcmp(n->tag, "#pi") || !strcmp(n->tag, "#doctype") || !strcmp(n->tag, "#cdata-section")))
        return nb_throw_hierarchy(ctx, "HierarchyRequestError: parent cannot have children");
    if (!n->tag || !n->tag[0])
        return nb_throw_hierarchy(ctx, "HierarchyRequestError: parent cannot have children");
    if (rn && !is_child_of(n, rn))
        return nb_throw_notfound(ctx, "NotFoundError: the reference node is not a child of this element");
    if (nb_is_doc_fragment_node(nn)) {
        if (nb_node_is_ancestor(nn, n))
            return nb_throw_hierarchy(ctx, "HierarchyRequestError: the fragment contains this node");
        orphan_remove(nn);
        nb_insert_fragment_children(ctx, n, nn, rn);
        orphan_add(nn);
        return JS_DupValue(ctx, argv[0]);   /* spec returns the fragment */
    }
    node_detach(nn);
    orphan_remove(nn);
    local_insert_before(n, nn, rn);
    nb_mutation_notify_childlist(ctx, n, nn, NULL, NULL, rn);
    return push_node(ctx, nn);
}
