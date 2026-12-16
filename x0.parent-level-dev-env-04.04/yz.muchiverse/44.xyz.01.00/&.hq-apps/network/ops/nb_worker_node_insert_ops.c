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
static int nbi_has_other_elem_child(const NbNode *n, const NbNode *skip) {
    if (!n) return 0;
    for (NbNode *c = n->first_child; c; c = c->next_sibling)
        if (c != skip && nbi_is_elem(c)) return 1;
    return 0;
}
static int nbi_has_doctype_child(const NbNode *n) {
    if (!n) return 0;
    for (NbNode *c = n->first_child; c; c = c->next_sibling)
        if (c->tag && !strcmp(c->tag, "#doctype")) return 1;
    return 0;
}
static int nbi_has_other_doctype_child(const NbNode *n, const NbNode *skip) {
    if (!n) return 0;
    for (NbNode *c = n->first_child; c; c = c->next_sibling)
        if (c != skip && c->tag && !strcmp(c->tag, "#doctype")) return 1;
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
            if (mode != NBI_REPLACE_CHILDREN && nbi_has_other_elem_child(into, n)) {
                nb_throw_hierarchy(ctx, "HierarchyRequestError"); return -1;
            }
        } else if (n->tag && !strcmp(n->tag, "#doctype")) {
            if (mode != NBI_REPLACE_CHILDREN && nbi_has_other_doctype_child(into, n)) {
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
            if (mode == NBI_APPEND || mode == NBI_PREPEND) {
                JSValue ch = JS_GetPropertyStr(ctx, this_val, "childNodes");
                if (!JS_IsArray(ctx, ch)) { JS_FreeValue(ctx, ch); ch = JS_NewArray(ctx); JS_SetPropertyStr(ctx, this_val, "childNodes", JS_DupValue(ctx, ch)); }
                uint32_t clen=0; JSValue lv=JS_GetPropertyStr(ctx,ch,"length"); JS_ToUint32(ctx,&clen,lv); JS_FreeValue(ctx,lv);
                uint32_t ins = (mode==NBI_PREPEND)?0:clen;
                /* build insertion list */
                JSValue insArr = JS_NewArray(ctx); uint32_t ic=0;
                for (int i=0;i<argc;i++) {
                    NbNode *n = nodes[i]; JSValue v = JS_DupValue(ctx, argv[i]);
                    if (n && nb_is_doc_fragment_node(n)) {
                        JS_FreeValue(ctx,v);
                        for (NbNode *fc=n->first_child; fc; fc=fc->next_sibling) { JS_SetPropertyUint32(ctx,insArr,ic++,push_node(ctx,fc)); }
                        NbNode *fc=n->first_child; n->first_child=n->last_child=NULL;
                        while(fc){NbNode *nx=fc->next_sibling; fc->parent=NULL; fc->next_sibling=NULL; fc=nx;}
                        orphan_add(n);
                    } else {
                        NbNode *vn = JS_IsObject(v) ? get_node(ctx,v) : NULL;
                        JS_FreeValue(ctx, v);
                        if (vn) { node_detach(vn); orphan_remove(vn); JS_SetPropertyUint32(ctx, insArr, ic++, JS_DupValue(ctx, argv[i])); }
                        else if (n) { JS_SetPropertyUint32(ctx, insArr, ic++, push_node(ctx,n)); }
                    }
                }
                /* shift and insert */
                if (ins < clen) {
                    for (uint32_t j=clen; j>ins; j--) { JSValue mv=JS_GetPropertyUint32(ctx,ch,j-1); JS_SetPropertyUint32(ctx,ch,j-1+ic,mv); }
                }
                for (uint32_t j=0;j<ic;j++){ JSValue iv=JS_GetPropertyUint32(ctx,insArr,j); JS_SetPropertyStr(ctx,iv,"parentNode",JS_DupValue(ctx,this_val)); JS_SetPropertyStr(ctx,iv,"__nb_fake_doc_parent",JS_DupValue(ctx,this_val)); JS_SetPropertyUint32(ctx,ch,ins+j,iv); }
                JS_FreeValue(ctx,insArr);
                /* update documentElement/doctype */
                JSValue de=JS_UNDEFINED, dt=JS_UNDEFINED;
                uint32_t nlen=clen+ic;
                for(uint32_t j=0;j<nlen;j++){ JSValue cv=JS_GetPropertyUint32(ctx,ch,j); JSValue nt=JS_GetPropertyStr(ctx,cv,"nodeType"); int32_t t=0; JS_ToInt32(ctx,&t,nt); JS_FreeValue(ctx,nt); if(t==1){JS_FreeValue(ctx,de); de=JS_DupValue(ctx,cv);} if(t==10){JS_FreeValue(ctx,dt); dt=JS_DupValue(ctx,cv);} JS_FreeValue(ctx,cv); }
                if(!JS_IsUndefined(de)){ JS_SetPropertyStr(ctx,this_val,"documentElement",de);} else {JS_FreeValue(ctx,de);}
                if(!JS_IsUndefined(dt)){ JS_SetPropertyStr(ctx,this_val,"doctype",dt);} else {JS_FreeValue(ctx,dt);}
                JS_FreeValue(ctx,ch);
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
    NbNode *ref = (mode == NBI_APPEND || mode == NBI_REPLACE_CHILDREN) ? NULL : anchor;
    for (int i = 0; i < argc; i++) {
        NbNode *n = nodes[i];
        if (!n) continue;
        if (n == ref) ref = ref->next_sibling;
        if (nb_is_doc_fragment_node(n)) {
            nb_insert_fragment_children(NULL, into, n, (mode == NBI_APPEND || mode == NBI_REPLACE_CHILDREN) ? NULL : ref);
            orphan_add(n);
            continue;
        }
        node_detach(n);
        orphan_remove(n);
        local_insert_before(into, n, (mode == NBI_APPEND || mode == NBI_REPLACE_CHILDREN) ? NULL : ref);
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
    NbNode *orig_parent = self ? self->parent : NULL;
    int self_in_args = 0;
    if (self) for (int i = 0; i < argc; i++) {
        NbNode *a = get_node(ctx, argv[i]);
        if (a == self) { self_in_args = 1; break; }
        /* fragment may contain self: conservative - treat as in args */
        if (a && nb_is_doc_fragment_node(a)) { for (NbNode *fc = a->first_child; fc; fc = fc->next_sibling) if (fc == self) { self_in_args = 1; break; } }
        if (self_in_args) break;
    }
    if (nbi_do(ctx, argc, argv, self, NBI_BEFORE, this_val) < 0) return JS_EXCEPTION;
    /* Spec: replace only if this's parent is still the original parent.
     * If self was in args, conversion moves it into a fragment so parent changes. */
    if (!self_in_args && self && orig_parent && self->parent == orig_parent) { node_detach(self); orphan_add(self); }
    return JS_UNDEFINED;
}
static JSValue nb_el_remove_js(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *self = get_this(ctx, this_val);
    if (self) { node_detach(self); orphan_add(self); }
    /* also remove from fake-doc JS childNodes if present */
    {
        JSValue docs[2];
        docs[0] = JS_GetPropertyStr(ctx, this_val, "__nb_fake_doc_parent");
        docs[1] = JS_GetPropertyStr(ctx, this_val, "ownerDocument");
        for (int di=0; di<2; di++) {
            JSValue doc = docs[di];
            if (!(JS_IsObject(doc) && nbi_js_is_doc(ctx, doc))) continue;
            JSValue cn = JS_GetPropertyStr(ctx, doc, "childNodes");
            if (!JS_IsArray(ctx, cn)) { JS_FreeValue(ctx, cn); continue; }
            uint32_t clen=0; JSValue lv=JS_GetPropertyStr(ctx,cn,"length"); JS_ToUint32(ctx,&clen,lv); JS_FreeValue(ctx,lv);
            int found=-1;
            for(uint32_t i=0;i<clen;i++){ JSValue cv=JS_GetPropertyUint32(ctx,cn,i); int eq=JS_StrictEq(ctx,cv,this_val); JS_FreeValue(ctx,cv); if(eq){found=(int)i;break;} }
            if(found>=0){
                for(uint32_t i=(uint32_t)found+1;i<clen;i++){ JSValue mv=JS_GetPropertyUint32(ctx,cn,i); JS_SetPropertyUint32(ctx,cn,i-1,mv); }
                JS_SetPropertyStr(ctx,cn,"length",JS_NewUint32(ctx,clen-1));
                JSValue nt=JS_GetPropertyStr(ctx,this_val,"nodeType"); int32_t t=0; JS_ToInt32(ctx,&t,nt); JS_FreeValue(ctx,nt);
                if(t==1) JS_SetPropertyStr(ctx,doc,"documentElement",JS_NULL);
                if(t==10) JS_SetPropertyStr(ctx,doc,"doctype",JS_NULL);
                JS_SetPropertyStr(ctx,this_val,"parentNode",JS_NULL);
                JS_SetPropertyStr(ctx,this_val,"__nb_fake_doc_parent",JS_NULL);
                JS_FreeValue(ctx, cn);
                break;
            }
            JS_FreeValue(ctx, cn);
        }
        JS_FreeValue(ctx, docs[0]);
        JS_FreeValue(ctx, docs[1]);
    }
    return JS_UNDEFINED;
}
static JSValue nb_el_replaceChildren_js(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *self = get_this(ctx, this_val);
    if (!self) {
        if (nbi_js_is_doc(ctx, this_val)) {
            NbNode **nodes = NULL;
            if (argc > 0) { nodes = (NbNode **)calloc((size_t)argc, sizeof(NbNode *)); if (!nodes) return JS_EXCEPTION; }
            for (int i = 0; i < argc; i++) nodes[i] = nbi_resolve(ctx, argv[i]);
            int total_elems = 0, total_doctypes = 0;
            for (int i = 0; i < argc; i++) {
                NbNode *n = nodes[i]; if (!n) continue;
                if (nb_is_doc_fragment_node(n)) { total_elems += nbi_frag_elem_count(n); if (nbi_frag_has_text(n)) { free(nodes); nb_throw_hierarchy(ctx, "HierarchyRequestError"); return JS_EXCEPTION; } }
                else if (nbi_is_elem(n)) total_elems++;
                else if (n->tag && !strcmp(n->tag, "#doctype")) total_doctypes++;
                else if (n->tag && (!strcmp(n->tag, "#comment") || !strcmp(n->tag, "#pi"))) {}
                else { free(nodes); nb_throw_hierarchy(ctx, "HierarchyRequestError"); return JS_EXCEPTION; }
            }
            if (total_elems > 1 || total_doctypes > 1) { free(nodes); nb_throw_hierarchy(ctx, "HierarchyRequestError"); return JS_EXCEPTION; }
            for (int i = 0; i < argc; i++) {
                if (nbi_validate_fake_doc(ctx, this_val, nodes[i], NBI_REPLACE_CHILDREN) < 0) { free(nodes); return JS_EXCEPTION; }
            }
            /* Mutate fake-doc: replace all children. */
            JSValue newChildren = JS_NewArray(ctx);
            uint32_t nc = 0;
            JSValue newDt = JS_UNDEFINED, newDe = JS_UNDEFINED;
            for (int i = 0; i < argc; i++) {
                NbNode *n = nodes[i];
                JSValue v = JS_DupValue(ctx, argv[i]);
                if (JS_IsObject(v)) {
                    NbNode *vn = get_node(ctx, v);
                    if (vn && nb_is_doc_fragment_node(vn)) {
                        JS_FreeValue(ctx, v);
                        /* move fragment children */
                        for (NbNode *fc = vn->first_child; fc; fc = fc->next_sibling) {
                            JSValue cv = push_node(ctx, fc);
                            JS_SetPropertyUint32(ctx, newChildren, nc++, cv);
                            if (nbi_is_elem(fc)) { JS_FreeValue(ctx, newDe); JSValue tmp = JS_GetPropertyUint32(ctx, newChildren, nc-1); newDe = JS_DupValue(ctx, tmp); JS_FreeValue(ctx, tmp); }
                        }
                        /* detach fragment children */
                        NbNode *fc = vn->first_child;
                        vn->first_child = vn->last_child = NULL;
                        while (fc) { NbNode *nx = fc->next_sibling; fc->parent = NULL; fc->next_sibling = NULL; fc = nx; }
                        orphan_add(vn);
                        continue;
                    }
                    if (vn) {
                        /* detach from old parent in NbNode tree */
                        NbNode *oldp = vn->parent;
                        NbNode *oldprev = NULL, *oldnext = vn->next_sibling;
                        if (oldp) { for (NbNode *cc = oldp->first_child; cc; cc = cc->next_sibling) { if (cc == vn) break; oldprev = cc; } }
                        node_detach(vn); orphan_remove(vn);
                        if (oldp) nb_mutation_notify_childlist(ctx, oldp, NULL, vn, oldprev, oldnext);
                    }
                } else if (JS_IsString(v)) {
                    /* nbi_resolve created a text NbNode; use it */
                }
                if (!JS_IsObject(v) || !get_node(ctx, v)) {
                    /* string/number/null/undefined converted by nbi_resolve to text NbNode */
                    if (n && !n->tag && n->text) {
                        JS_FreeValue(ctx, v);
                        v = push_node(ctx, n);
                    } else if (!JS_IsObject(JS_DupValue(ctx, argv[i]))) {
                        JS_FreeValue(ctx, v);
                        if (n) v = push_node(ctx, n); else v = JS_NewString(ctx, "");
                    } else {
                        /* maybe plain JS doctype object */
                        JSValue ntv = JS_GetPropertyStr(ctx, v, "nodeType");
                        int32_t nt = 0; JS_ToInt32(ctx, &nt, ntv); JS_FreeValue(ctx, ntv);
                        if (nt == 10) { JS_FreeValue(ctx, newDt); newDt = JS_DupValue(ctx, v); }
                    }
                } else {
                    NbNode *vn2 = get_node(ctx, v);
                    if (vn2 && nbi_is_elem(vn2)) { JS_FreeValue(ctx, newDe); newDe = JS_DupValue(ctx, v); }
                }
                JS_SetPropertyUint32(ctx, newChildren, nc++, v);
            }
            /* clear old childNodes */
            JSValue oldCn = JS_GetPropertyStr(ctx, this_val, "childNodes");
            if (JS_IsArray(ctx, oldCn)) {
                JSValue lenv = JS_GetPropertyStr(ctx, oldCn, "length");
                uint32_t olen = 0; JS_ToUint32(ctx, &olen, lenv); JS_FreeValue(ctx, lenv);
                for (uint32_t i = 0; i < olen; i++) {
                    JSValue cv = JS_GetPropertyUint32(ctx, oldCn, i);
                    NbNode *cn = get_node(ctx, cv);
                    if (cn) { node_detach(cn); orphan_add(cn); }
                    JS_FreeValue(ctx, cv);
                }
            }
            JS_FreeValue(ctx, oldCn);
            JS_SetPropertyStr(ctx, this_val, "childNodes", newChildren);
            JS_SetPropertyStr(ctx, this_val, "doctype", JS_IsUndefined(newDt) ? JS_NULL : JS_DupValue(ctx, newDt));
            JS_SetPropertyStr(ctx, this_val, "documentElement", JS_IsUndefined(newDe) ? JS_NULL : JS_DupValue(ctx, newDe));
            if (JS_IsObject(newDe)) {
                JSValue head = JS_GetPropertyStr(ctx, newDe, "head");
                JSValue body = JS_GetPropertyStr(ctx, newDe, "body");
                /* fake-doc html_el might not have head/body getters; find them */
                if (!JS_IsObject(head)) { JS_FreeValue(ctx, head); head = JS_NULL; }
                if (!JS_IsObject(body)) { JS_FreeValue(ctx, body); body = JS_NULL; }
                JS_SetPropertyStr(ctx, this_val, "head", head);
                JS_SetPropertyStr(ctx, this_val, "body", body);
            } else {
                JS_SetPropertyStr(ctx, this_val, "head", JS_NULL);
                JS_SetPropertyStr(ctx, this_val, "body", JS_NULL);
            }
            JS_FreeValue(ctx, newDt); JS_FreeValue(ctx, newDe);
            free(nodes);
        }
        return JS_UNDEFINED;
    }
    /* Validate before mutating. */
    NbNode **nodes = NULL;
    if (argc > 0) { nodes = (NbNode **)calloc((size_t)argc, sizeof(NbNode *)); if (!nodes) return JS_EXCEPTION; }
    for (int i = 0; i < argc; i++) nodes[i] = nbi_resolve(ctx, argv[i]);
    if (nbi_is_doc(self)) {
        int total_elems = 0, total_doctypes = 0;
        for (int i = 0; i < argc; i++) {
            NbNode *n = nodes[i]; if (!n) continue;
            if (nb_is_doc_fragment_node(n)) { total_elems += nbi_frag_elem_count(n); if (nbi_frag_has_text(n)) { free(nodes); nb_throw_hierarchy(ctx, "HierarchyRequestError"); return JS_EXCEPTION; } }
            else if (nbi_is_elem(n)) total_elems++;
            else if (n->tag && !strcmp(n->tag, "#doctype")) total_doctypes++;
            else if (n->tag && (!strcmp(n->tag, "#comment") || !strcmp(n->tag, "#pi"))) {}
            else { free(nodes); nb_throw_hierarchy(ctx, "HierarchyRequestError"); return JS_EXCEPTION; }
        }
        if (total_elems > 1 || total_doctypes > 1) { free(nodes); nb_throw_hierarchy(ctx, "HierarchyRequestError"); return JS_EXCEPTION; }
    }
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
    free(self->text); self->text = NULL; self->text_len = 0;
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
