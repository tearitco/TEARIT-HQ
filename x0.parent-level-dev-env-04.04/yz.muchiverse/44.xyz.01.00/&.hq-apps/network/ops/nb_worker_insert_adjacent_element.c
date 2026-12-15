/* nb_worker_insert_adjacent_element.c - Element.insertAdjacentElement (mechanical extract, single-TU include) */
static int nbi_validate(JSContext *ctx, NbNode *into, NbNode *n, int mode);
static JSValue nb_el_insertAdjacentElement(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    int pos = (argc > 0) ? nb_ia_parse_pos(ctx, argv[0]) : -1;
    if (pos == -2) return JS_EXCEPTION;
    if (pos < 0) return nb_ia_syntax_error(ctx);
    NbNode *node = (argc > 1 && JS_IsObject(argv[1])) ? get_node(ctx, argv[1]) : NULL;
    if (!n) return JS_NULL;
    /* WebIDL: the element argument must be an Element (WPT insert-adjacent:
     * a DocumentType argument is a TypeError, not a silent null). */
    if (argc < 2 || !JS_IsObject(argv[1]) || !node ||
        !node->tag || !node->tag[0] || node->tag[0] == '#')
        return JS_ThrowTypeError(ctx, "insertAdjacentElement: argument 2 is not an Element");
    /* An element cannot be inserted into its own descendant. */
    for (NbNode *a = n; a; a = a->parent)
        if (a == node) {
            JSValue e = JS_NewError(ctx);
            if (!JS_IsException(e)) JS_SetPropertyStr(ctx, e, "message",
                JS_NewString(ctx, "HierarchyRequestError: the new element is an ancestor of the target"));
            return JS_Throw(ctx, e);
        }
    NbNode *parent = NULL, *ref = NULL;
    if (!nb_ia_place(n, pos, &parent, &ref)) {
        if (nb_ia_is_fake_doc_root(ctx, this_val))
            return nb_throw_dom_ex(ctx, "HierarchyRequestError", 3,
                "insertAdjacentElement: cannot insert before/after the document element");
        return JS_NULL;   /* no parent: spec returns null */
    }
    if (node == n) return JS_NULL;
    if (nbi_validate(ctx, parent, node, 0 /*NBI_APPEND*/) < 0) return JS_EXCEPTION;
    nb_ia_attach(ctx, parent, ref, node);
    return push_node(ctx, node);
}
