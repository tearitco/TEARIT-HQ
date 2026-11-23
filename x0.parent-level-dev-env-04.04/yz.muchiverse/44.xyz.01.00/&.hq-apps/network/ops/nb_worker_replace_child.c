/* nb_worker_replace_child.c - Node.replaceChild (mechanical extract, single-TU include) */
static JSValue nb_el_replaceChild(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (argc < 2) return JS_ThrowTypeError(ctx, "replaceChild: two arguments required");
    NbNode *nn = JS_IsObject(argv[0]) ? get_node(ctx, argv[0]) : NULL;
    if (!nn) return JS_ThrowTypeError(ctx, "replaceChild: new child is not a Node");
    NbNode *on = JS_IsObject(argv[1]) ? get_node(ctx, argv[1]) : NULL;
    if (!on) return JS_ThrowTypeError(ctx, "replaceChild: old child is not a Node");
    if (!n) return JS_NULL;
    if (nn == n) return nb_throw_hierarchy(ctx, "HierarchyRequestError: cannot insert self");
    if (n->tag && (!strcmp(n->tag, "#comment") || !strcmp(n->tag, "#pi") || !strcmp(n->tag, "#doctype") || !strcmp(n->tag, "#cdata-section")))
        return nb_throw_hierarchy(ctx, "HierarchyRequestError: parent cannot have children");
    if (!n->tag || !n->tag[0])
        return nb_throw_hierarchy(ctx, "HierarchyRequestError: parent cannot have children");
    if (!is_child_of(n, on))
        return nb_throw_notfound(ctx, "NotFoundError: the old child is not a child of this element");
    if (nb_is_doc_fragment_node(nn)) {
        if (nb_node_is_ancestor(nn, n))
            return nb_throw_hierarchy(ctx, "HierarchyRequestError: the fragment contains this node");
        NbNode *on_prev = NULL, *on_next = on->next_sibling;
        for (NbNode *c = n->first_child; c && c != on; c = c->next_sibling)
            on_prev = c;
        orphan_remove(nn);
        nb_insert_fragment_children(ctx, n, nn, on);
        orphan_add(nn);
        node_detach(on);
        orphan_add(on);
        nb_mutation_notify_childlist(ctx, n, NULL, on, on_prev, on_next);
        return push_node(ctx, on);
    }
    NbNode *old_prev = NULL, *old_next = on->next_sibling;
    for (NbNode *c = n->first_child; c; c = c->next_sibling) {
        if (c == on) break;
        old_prev = c;
    }
    node_detach(nn);                    /* newChild may live in this same list */
    orphan_remove(nn);
    NbNode *after = on->next_sibling;   /* correct after nn's detach relinks */
    node_detach(on);
    orphan_add(on);
    local_insert_before(n, nn, after);
    nb_mutation_notify_childlist(ctx, n, nn, on, old_prev, old_next);
    return push_node(ctx, on);          /* DOM returns the replaced child */
}
