/* nb_worker_insert_before.c - Node.insertBefore (mechanical extract, single-TU include) */
#ifndef NBI_APPEND
#define NBI_APPEND 0
#endif
static int nbi_js_is_doc(JSContext *ctx, JSValueConst v);
static int nbi_do(JSContext *ctx, int argc, JSValueConst *argv, NbNode *self, int mode, JSValueConst this_val);
static JSValue nb_el_insertBefore(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (argc < 1) return JS_ThrowTypeError(ctx, "insertBefore: argument required");
    NbNode *nn = JS_IsObject(argv[0]) ? get_node(ctx, argv[0]) : NULL;
    int nn_is_node = nn != NULL;
    if (!nn_is_node && JS_IsObject(argv[0])) { JSValue nt=JS_GetPropertyStr(ctx,argv[0],"nodeType"); int32_t t=0; if(JS_ToInt32(ctx,&t,nt)==0 && t>0) nn_is_node=1; JS_FreeValue(ctx,nt); }
    if (!nn_is_node) return JS_ThrowTypeError(ctx, "insertBefore: new node is not a Node");
    NbNode *rn = NULL;
    int rn_is_node = 1; /* null/undefined is ok */
    if (argc > 1 && !JS_IsNull(argv[1]) && !JS_IsUndefined(argv[1])) {
        rn = JS_IsObject(argv[1]) ? get_node(ctx, argv[1]) : NULL;
        rn_is_node = rn != NULL;
        if (!rn_is_node && JS_IsObject(argv[1])) { JSValue nt=JS_GetPropertyStr(ctx,argv[1],"nodeType"); int32_t t=0; if(JS_ToInt32(ctx,&t,nt)==0 && t>0) rn_is_node=1; JS_FreeValue(ctx,nt); }
        if (!rn_is_node) return JS_ThrowTypeError(ctx, "insertBefore: ref node is not a Node");
    }
    if (!n) {
        JSValue nt = JS_GetPropertyStr(ctx, this_val, "nodeType");
        int32_t t=0; JS_ToInt32(ctx,&t,nt); JS_FreeValue(ctx,nt);
        if (t>0 && t!=1 && t!=9 && t!=11) return nb_throw_hierarchy(ctx, "HierarchyRequestError: parent cannot have children");
        if (nbi_js_is_doc(ctx, this_val)) {
            /* ref null -> append */
            if (argc < 2 || JS_IsNull(argv[1]) || JS_IsUndefined(argv[1])) {
                if (nbi_do(ctx, 1, argv, NULL, NBI_APPEND, this_val) < 0) return JS_EXCEPTION;
                return JS_DupValue(ctx, argv[0]);
            }
            JSValue cn = JS_GetPropertyStr(ctx, this_val, "childNodes");
            uint32_t clen=0; JSValue lv=JS_GetPropertyStr(ctx,cn,"length"); JS_ToUint32(ctx,&clen,lv); JS_FreeValue(ctx,lv);
            int refi=-1;
            for(uint32_t i=0;i<clen;i++){ JSValue cv=JS_GetPropertyUint32(ctx,cn,i); int eq=JS_StrictEq(ctx,cv,argv[1]); JS_FreeValue(ctx,cv); if(eq){refi=(int)i;break;} }
            if(refi<0){ JS_FreeValue(ctx,cn); return nb_throw_notfound(ctx,"NotFoundError: the reference node is not a child of this element"); }
            /* simple insert: remove from old location in same doc array if present, then insert */
            NbNode *nn2 = JS_IsObject(argv[0]) ? get_node(ctx, argv[0]) : NULL;
            if (JS_IsObject(argv[0]) && nn2) { node_detach(nn2); orphan_remove(nn2); }
            /* shift up */
            for(uint32_t i=clen;i>(uint32_t)refi;i--){ JSValue mv=JS_GetPropertyUint32(ctx,cn,i-1); JS_SetPropertyUint32(ctx,cn,i,mv); }
            JS_SetPropertyUint32(ctx,cn,(uint32_t)refi, JS_DupValue(ctx,argv[0]));
            JS_SetPropertyStr(ctx,cn,"length",JS_NewUint32(ctx,clen+1));
            JS_FreeValue(ctx,cn);
            return JS_DupValue(ctx,argv[0]);
        }
        return JS_NULL;
    }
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
        NbNode *frag_scripts[16];
        int nscr = nb_collect_script_children(nn, frag_scripts, 16);
        nb_insert_fragment_children(ctx, n, nn, rn);
        orphan_add(nn);
        for (int i = 0; i < nscr; i++) nb_script_maybe_exec_inline(ctx, frag_scripts[i]);
        return JS_DupValue(ctx, argv[0]);   /* spec returns the fragment */
    }
    node_detach(nn);
    orphan_remove(nn);
    local_insert_before(n, nn, rn);
    nb_mutation_notify_childlist(ctx, n, nn, NULL, NULL, rn);
    nb_script_maybe_exec_inline(ctx, nn);
    return push_node(ctx, nn);
}
