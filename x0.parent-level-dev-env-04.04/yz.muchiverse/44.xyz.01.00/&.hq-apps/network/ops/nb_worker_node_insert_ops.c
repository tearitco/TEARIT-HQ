/* nb_worker_node_insert_ops.c - element insert/remove/replace operations (mechanical extract, single-TU include) */
/* The four variadic inserts. Order is the part that is easy to get wrong, so
 * each is stated and tested explicitly:
 *   append(a,b)  -> ..., a, b
 *   prepend(a,b) -> a, b, ...
 *   before(a,b)  -> a, b, ref
 *   after(a,b)   -> ref, a, b
 * All four walk the arguments FORWARD against an anchor captured before the
 * loop (the pre-existing first child, the receiver, or the receiver's
 * original next sibling). Reversing the walk instead would be the bug. */
static int nbi_is_text_like(const NbNode *n) {
    if (!n || !n->tag) return 0;
    return !strcmp(n->tag, "#text") || !strcmp(n->tag, "#cdata-section");
}
static int nbi_is_doc(const NbNode *n) { return n && n->tag && !strcmp(n->tag, "#document"); }
static int nbi_is_elem(const NbNode *n) {
    return n && n->tag && n->tag[0] && n->tag[0] != '#';
}
static int nbi_has_elem_child(const NbNode *n) {
    if (!n) return 0;
    for (NbNode *c = n->first_child; c; c = c->next_sibling)
        if (nbi_is_elem(c)) return 1;
    return 0;
}
static int nbi_has_doctype_child(const NbNode *n) {
    if (!n) return 0;
    for (NbNode *c = n->first_child; c; c = c->next_sibling)
        if (c->tag && !strcmp(c->tag, "#doctype")) return 1;
    return 0;
}
static int nbi_frag_elem_count(const NbNode *frag) {
    int n = 0;
    if (!frag) return 0;
    for (NbNode *c = frag->first_child; c; c = c->next_sibling)
        if (nbi_is_elem(c)) n++;
    return n;
}
static int nbi_frag_has_text(const NbNode *frag) {
    if (!frag) return 0;
    for (NbNode *c = frag->first_child; c; c = c->next_sibling)
        if (nbi_is_text_like(c)) return 1;
    return 0;
}
static int nbi_validate(JSContext *ctx, NbNode *into, NbNode *n, int mode) {
    if (!into || !n) return 0;
    if (nb_node_is_ancestor(n, into) || n == into) {
        nb_throw_hierarchy(ctx, "HierarchyRequestError");
        return -1;
    }
    /* Parent must be able to have children. */
    if (into->tag && (!strcmp(into->tag, "#comment") || !strcmp(into->tag, "#pi") ||
                      !strcmp(into->tag, "#doctype") || !strcmp(into->tag, "#cdata-section") ||
                      !strcmp(into->tag, "#text"))) {
        nb_throw_hierarchy(ctx, "HierarchyRequestError");
        return -1;
    }
    if (nbi_is_doc(into)) {
        if (nb_is_doc_fragment_node(n)) {
            if (nbi_frag_has_text(n)) { nb_throw_hierarchy(ctx, "HierarchyRequestError"); return -1; }
            int fec = nbi_frag_elem_count(n);
            if (fec > 1) { nb_throw_hierarchy(ctx, "HierarchyRequestError"); return -1; }
            if (fec == 1) {
                if (mode != NBI_REPLACE_CHILDREN && nbi_has_elem_child(into)) {
                    nb_throw_hierarchy(ctx, "HierarchyRequestError"); return -1;
                }
            }
        } else if (nbi_is_elem(n)) {
            if (mode != NBI_REPLACE_CHILDREN && nbi_has_elem_child(into)) {
                nb_throw_hierarchy(ctx, "HierarchyRequestError"); return -1;
            }
        } else if (n->tag && !strcmp(n->tag, "#doctype")) {
            if (mode != NBI_REPLACE_CHILDREN && nbi_has_doctype_child(into)) {
                nb_throw_hierarchy(ctx, "HierarchyRequestError"); return -1;
            }
            if (mode != NBI_REPLACE_CHILDREN && nbi_has_elem_child(into)) {
                nb_throw_hierarchy(ctx, "HierarchyRequestError"); return -1;
            }
        } else if (n->tag && (!strcmp(n->tag, "#comment") || !strcmp(n->tag, "#pi"))) {
            /* ok */
        } else {
            nb_throw_hierarchy(ctx, "HierarchyRequestError");
            return -1;
        }
    } else {
        if (nbi_is_doc(n)) { nb_throw_hierarchy(ctx, "HierarchyRequestError"); return -1; }
        if (n->tag && !strcmp(n->tag, "#doctype")) { nb_throw_hierarchy(ctx, "HierarchyRequestError"); return -1; }
        /* other node types: be permissive to avoid regressions */
    }
    return 0;
}
static int nbi_do(JSContext *ctx, int argc, JSValueConst *argv, NbNode *self, int mode) {
    if (!self) return 0;
    NbNode *anchor = NULL;
    if (mode == NBI_APPEND || mode == NBI_PREPEND || mode == NBI_REPLACE_CHILDREN) {
        anchor = self->first_child;              /* NULL when empty -> append */
    } else {
        if (!self->parent) return 0;               /* detached: nothing to sit beside */
        anchor = (mode == NBI_BEFORE) ? self : self->next_sibling;
    }
    NbNode *into = (mode == NBI_APPEND || mode == NBI_PREPEND || mode == NBI_REPLACE_CHILDREN) ? self : self->parent;
    NbNode **nodes = NULL;
    if (argc > 0) {
        nodes = (NbNode **)calloc((size_t)argc, sizeof(NbNode *));
        if (!nodes) return 0;
    }
    for (int i = 0; i < argc; i++) nodes[i] = nbi_resolve(ctx, argv[i]);
    for (int i = 0; i < argc; i++) {
        NbNode *n = nodes[i];
        if (!n) continue;
        if (nbi_validate(ctx, into, n, mode) < 0) { free(nodes); return -1; }
    }
    for (int i = 0; i < argc; i++) {
        NbNode *n = nodes[i];
        if (!n) continue;
        if (nb_is_doc_fragment_node(n)) {
            nb_insert_fragment_children(NULL, into, n, (mode == NBI_APPEND || mode == NBI_REPLACE_CHILDREN) ? NULL : anchor);
            orphan_add(n);
            continue;
        }
        node_detach(n);
        orphan_remove(n);
        local_insert_before(into, n, (mode == NBI_APPEND || mode == NBI_REPLACE_CHILDREN) ? NULL : anchor);
    }
    free(nodes);
    return 0;
}

static JSValue nb_el_append_js(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (nbi_do(ctx, argc, argv, get_this(ctx, this_val), NBI_APPEND) < 0) return JS_EXCEPTION;
    return JS_UNDEFINED;
}
static JSValue nb_el_prepend_js(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (nbi_do(ctx, argc, argv, get_this(ctx, this_val), NBI_PREPEND) < 0) return JS_EXCEPTION;
    return JS_UNDEFINED;
}
static JSValue nb_el_before_js(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (nbi_do(ctx, argc, argv, get_this(ctx, this_val), NBI_BEFORE) < 0) return JS_EXCEPTION;
    return JS_UNDEFINED;
}
static JSValue nb_el_after_js(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (nbi_do(ctx, argc, argv, get_this(ctx, this_val), NBI_AFTER) < 0) return JS_EXCEPTION;
    return JS_UNDEFINED;
}
static JSValue nb_el_replaceWith_js(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *self = get_this(ctx, this_val);
    if (nbi_do(ctx, argc, argv, self, NBI_BEFORE) < 0) return JS_EXCEPTION;   /* before(ref) then unlink ref */
    if (self) { node_detach(self); orphan_add(self); }
    return JS_UNDEFINED;
}
static JSValue nb_el_remove_js(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *self = get_this(ctx, this_val);
    /* orphan_add as well as detach: a detached node is no longer reachable
     * from g_dom_root, so without it teardown would never free it. A later
     * re-insertion takes it back off the list. */
    if (self) { node_detach(self); orphan_add(self); }
    return JS_UNDEFINED;
}
static JSValue nb_el_replaceChildren_js(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *self = get_this(ctx, this_val);
    if (!self) return JS_UNDEFINED;
    clear_children(self);
    /* Replace ALL children, including the folded direct text a LOAD-tree
     * element carries in n->text. */
    free(self->text); self->text = NULL;
    if (nbi_do(ctx, argc, argv, self, NBI_REPLACE_CHILDREN) < 0) return JS_EXCEPTION;
    return JS_UNDEFINED;
}
