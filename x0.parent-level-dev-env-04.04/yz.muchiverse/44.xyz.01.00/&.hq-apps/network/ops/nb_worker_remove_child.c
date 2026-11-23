/* nb_worker_remove_child.c - Node.removeChild (mechanical extract, single-TU include) */
/* rung-2 remainder: the tree mutators. A removed node is orphaned, not
 * freed, so a JS wrapper still referencing it stays valid (teardown frees
 * the orphan list). Mirrors DOM errors for the wrong parent/child cases. */
static JSValue nb_el_removeChild(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (argc < 1) return JS_ThrowTypeError(ctx, "removeChild: argument required");
    NbNode *ch = JS_IsObject(argv[0]) ? get_node(ctx, argv[0]) : NULL;
    if (!ch) return JS_ThrowTypeError(ctx, "removeChild: argument is not a Node");
    if (!n) return JS_NULL;
    if (!is_child_of(n, ch))
        return nb_throw_notfound(ctx, "NotFoundError: the node is not a child of this element");
    NbNode *prev = NULL, *next = ch->next_sibling;
    for (NbNode *c = n->first_child; c; c = c->next_sibling) {
        if (c == ch) break;
        prev = c;
    }
    node_detach(ch);
    orphan_add(ch);
    nb_mutation_notify_childlist(ctx, n, NULL, ch, prev, next);
    return push_node(ctx, ch);
}
