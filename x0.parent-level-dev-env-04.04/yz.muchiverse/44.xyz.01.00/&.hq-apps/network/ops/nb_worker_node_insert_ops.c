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
static int nbi_js_is_doc(JSContext *ctx, JSValueConst v) {
    if (!JS_IsObject(v)) return 0;
    JSValue nt = JS_GetPropertyStr(ctx, v, "nodeType");
    int32_t t = 0; JS_ToInt32(ctx, &t, nt); JS_FreeValue(ctx, nt);
    return t == 9;
}
static int nbi_js_has_elem_child(JSContext *ctx, JSValueConst doc) {
    JSValue de = JS_GetPropertyStr(ctx, doc, "documentElement");
    int ok = JS_IsObject(de);
    JS_FreeValue(ctx, de);
    return ok;
}
static int nbi_js_has_doctype_child(JSContext *ctx, JSValueConst doc) {
    JSValue dt = JS_GetPropertyStr(ctx, doc, "doctype");
    int ok = JS_IsObject(dt);
    JS_FreeValue(ctx, dt);
    return ok;
}
static int nbi_validate_fake_doc(JSContext *ctx, JSValueConst doc, NbNode *n, int mode) {
    if (!n) return 0;
    if (nb_is_doc_fragment_node(n)) {
        if (nbi_frag_has_text(n)) { nb_throw_hierarchy(ctx, "HierarchyRequestError"); return -1; }
        int fec = nbi_frag_elem_count(n);
        if (fec > 1) { nb_throw_hierarchy(ctx, "HierarchyRequestError"); return -1; }
        if (fec == 1 && mode != NBI_REPLACE_CHILDREN && nbi_js_has_elem_child(ctx, doc)) { nb_throw_hierarchy(ctx, "HierarchyRequestError"); return -1; }
    } else if (nbi_is_elem(n)) {
        if (mode != NBI_REPLACE_CHILDREN && nbi_js_has_elem_child(ctx, doc)) { nb_throw_hierarchy(ctx, "HierarchyRequestError"); return -1; }
    } else if (n->tag && !strcmp(n->tag, "#doctype")) {
        if (mode != NBI_REPLACE_CHILDREN && nbi_js_has_doctype_child(ctx, doc)) { nb_throw_hierarchy(ctx, "HierarchyRequestError"); return -1; }
        if (mode != NBI_REPLACE_CHILDREN && nbi_js_has_elem_child(ctx, doc)) { nb_throw_hierarchy(ctx, "HierarchyRequestError"); return -1; }
    } else if (n->tag && (!strcmp(n->tag, "#comment") || !strcmp(n->tag, "#pi"))) {
        /* ok */
    } else {
        nb_throw_hierarchy(ctx, "HierarchyRequestError");
        return -1;
    }
    return 0;
}
static int nbi_do(JSContext *ctx, int argc, JSValueConst *argv, NbNode *self, int mode, JSValueConst this_val) {
    if (!self) {
        if (nbi_js_is_doc(ctx, this_val)) {
            NbNode **nodes = NULL;
            if (argc > 0) { nodes = (NbNode **)calloc((size_t)argc, sizeof(NbNode *)); if (!nodes) return 0; }
            for (int i = 0; i < argc; i++) nodes[i] = nbi_resolve(ctx, argv[i]);
            for (int i = 0; i < argc; i++) {
                if (nbi_validate_fake_doc(ctx, this_val, nodes[i], mode) < 0) { free(nodes); return -1; }
            }
            free(nodes);
        }
        return 0;
    }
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
    if (nbi_do(ctx, argc, argv, get_this(ctx, this_val), NBI_APPEND, this_val) < 0) return JS_EXCEPTION;
    return JS_UNDEFINED;
}
static JSValue nb_el_prepend_js(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (nbi_do(ctx, argc, argv, get_this(ctx, this_val), NBI_PREPEND, this_val) < 0) return JS_EXCEPTION;
    return JS_UNDEFINED;
}
static JSValue nb_el_before_js(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (nbi_do(ctx, argc, argv, get_this(ctx, this_val), NBI_BEFORE, this_val) < 0) return JS_EXCEPTION;
    return JS_UNDEFINED;
}
static JSValue nb_el_after_js(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (nbi_do(ctx, argc, argv, get_this(ctx, this_val), NBI_AFTER, this_val) < 0) return JS_EXCEPTION;
    return JS_UNDEFINED;
}
static JSValue nb_el_replaceWith_js(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *self = get_this(ctx, this_val);
    if (nbi_do(ctx, argc, argv, self, NBI_BEFORE, this_val) < 0) return JS_EXCEPTION;   /* before(ref) then unlink ref */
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
    if (!self) {
        if (nbi_js_is_doc(ctx, this_val)) {
            NbNode **nodes = NULL;
            if (argc > 0) { nodes = (NbNode **)calloc((size_t)argc, sizeof(NbNode *)); if (!nodes) return JS_EXCEPTION; }
            for (int i = 0; i < argc; i++) nodes[i] = nbi_resolve(ctx, argv[i]);
            for (int i = 0; i < argc; i++) {
                if (nbi_validate_fake_doc(ctx, this_val, nodes[i], NBI_REPLACE_CHILDREN) < 0) { free(nodes); return JS_EXCEPTION; }
            }
            free(nodes);
        }
        return JS_UNDEFINED;
    }
    /* Validate before mutating. */
    NbNode **nodes = NULL;
    if (argc > 0) { nodes = (NbNode **)calloc((size_t)argc, sizeof(NbNode *)); if (!nodes) return JS_EXCEPTION; }
    for (int i = 0; i < argc; i++) nodes[i] = nbi_resolve(ctx, argv[i]);
    for (int i = 0; i < argc; i++) {
        if (nodes[i] && nbi_validate(ctx, self, nodes[i], NBI_REPLACE_CHILDREN) < 0) { free(nodes); return JS_EXCEPTION; }
    }
    /* Collect removed children for a single batched mutation record. */
    int rcap = 0, rcnt = 0; NbNode **removed = NULL;
    for (NbNode *c = self->first_child; c; c = c->next_sibling) rcap++;
    if (rcap > 0) removed = (NbNode **)calloc((size_t)rcap, sizeof(NbNode *));
    while (self->first_child) {
        NbNode *c = self->first_child;
        node_detach(c);
        orphan_add(c);
        if (removed && rcnt < rcap) removed[rcnt++] = c;
    }
    free(self->text); self->text = NULL;
    /* Insert new children, collecting added nodes; notify moves from old parents. */
    int acap = argc > 0 ? argc : 0, acnt = 0; NbNode **added = NULL;
    if (acap > 0) added = (NbNode **)calloc((size_t)acap, sizeof(NbNode *));
    for (int i = 0; i < argc; i++) {
        NbNode *n = nodes[i];
        if (!n) continue;
        if (nb_is_doc_fragment_node(n)) {
            int fc = 0; for (NbNode *fc2 = n->first_child; fc2; fc2 = fc2->next_sibling) fc++;
            if (acnt + fc > acap) {
                int nac = acnt + fc; NbNode **na = (NbNode **)realloc(added, sizeof(NbNode*)*(size_t)nac);
                if (na) { added = na; acap = nac; }
            }
            NbNode **fchildren = fc > 0 ? (NbNode **)malloc(sizeof(NbNode*)*(size_t)fc) : NULL;
            int fci = 0; for (NbNode *fc2 = n->first_child; fc2; fc2 = fc2->next_sibling) if (fchildren && fci < fc) fchildren[fci++] = fc2;
            nb_insert_fragment_children(NULL, self, n, NULL);
            for (int j = 0; j < fci; j++) if (added && acnt < acap) added[acnt++] = fchildren[j];
            free(fchildren);
            orphan_add(n);
            continue;
        }
        NbNode *oldp = n->parent;
        NbNode *oldprev = NULL, *oldnext = n->next_sibling;
        if (oldp) {
            for (NbNode *cc = oldp->first_child; cc; cc = cc->next_sibling) { if (cc == n) break; oldprev = cc; }
        }
        node_detach(n); orphan_remove(n);
        if (oldp) nb_mutation_notify_childlist(ctx, oldp, NULL, n, oldprev, oldnext);
        local_insert_before(self, n, NULL);
        if (added && acnt < acap) added[acnt++] = n;
    }
    /* Emit one batched childList record on self if anything changed. */
    if (rcnt > 0 || acnt > 0) {
        for (int oi = 0; oi < g_mut_obs_count; oi++) {
            NbMutObserver *o = &g_mut_obs[oi];
            if (JS_IsUndefined(o->self) || !JS_IsFunction(ctx, o->callback)) continue;
            int match = 0;
            for (int ti = 0; ti < o->target_count; ti++) {
                NbMutTarget *t = &o->targets[ti];
                int direct = (t->target == self);
                int nested = (t->subtree && t->child_list && nb_mut_node_is_ancestor(t->target, self));
                if (t->child_list && (direct || nested)) { match = 1; break; }
            }
            if (!match) continue;
            JSValue rec = JS_NewObject(ctx);
            nb_list_proto(ctx, rec, "MutationRecord");
            JS_SetPropertyStr(ctx, rec, "type", JS_NewString(ctx, "childList"));
            JS_SetPropertyStr(ctx, rec, "target", nb_mut_node_value(ctx, self));
            JSValue added_arr = JS_NewArray(ctx);
            for (int i = 0; i < acnt; i++) JS_SetPropertyUint32(ctx, added_arr, (uint32_t)i, nb_mut_node_value(ctx, added[i]));
            JS_SetPropertyStr(ctx, rec, "addedNodes", added_arr);
            JSValue removed_arr = JS_NewArray(ctx);
            for (int i = 0; i < rcnt; i++) JS_SetPropertyUint32(ctx, removed_arr, (uint32_t)i, nb_mut_node_value(ctx, removed[i]));
            JS_SetPropertyStr(ctx, rec, "removedNodes", removed_arr);
            JS_SetPropertyStr(ctx, rec, "previousSibling", JS_NULL);
            JS_SetPropertyStr(ctx, rec, "nextSibling", JS_NULL);
            JS_SetPropertyStr(ctx, rec, "attributeName", JS_NULL);
            JS_SetPropertyStr(ctx, rec, "oldValue", JS_NULL);
            nb_mut_append_record(ctx, o, rec);
        }
        nb_obs_recheck(ctx);
    }
    free(removed); free(added); free(nodes);
    return JS_UNDEFINED;
}
