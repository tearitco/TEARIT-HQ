/* nb_worker_replace_child.c - Node.replaceChild (mechanical extract, single-TU include) */
static JSValue nb_el_replaceChild(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (argc < 2) return JS_ThrowTypeError(ctx, "replaceChild: two arguments required");
    NbNode *nn = JS_IsObject(argv[0]) ? get_node(ctx, argv[0]) : NULL;
    int nn_is_node = nn != NULL;
    if (!nn_is_node && JS_IsObject(argv[0])) { JSValue nt=JS_GetPropertyStr(ctx,argv[0],"nodeType"); int32_t t=0; if(JS_ToInt32(ctx,&t,nt)==0 && t>0) nn_is_node=1; JS_FreeValue(ctx,nt); }
    if (!nn_is_node) return JS_ThrowTypeError(ctx, "replaceChild: new child is not a Node");
    NbNode *on = JS_IsObject(argv[1]) ? get_node(ctx, argv[1]) : NULL;
    int on_is_node = on != NULL;
    if (!on_is_node && JS_IsObject(argv[1])) { JSValue nt=JS_GetPropertyStr(ctx,argv[1],"nodeType"); int32_t t=0; if(JS_ToInt32(ctx,&t,nt)==0 && t>0) on_is_node=1; JS_FreeValue(ctx,nt); }
    if (!on_is_node) return JS_ThrowTypeError(ctx, "replaceChild: old child is not a Node");
    if (!n) {
        JSValue nt = JS_GetPropertyStr(ctx, this_val, "nodeType");
        int32_t t=0; JS_ToInt32(ctx,&t,nt); JS_FreeValue(ctx,nt);
        if (t==9) {
            /* fake Document: validate old child is in childNodes */
            JSValue cn = JS_GetPropertyStr(ctx, this_val, "childNodes");
            uint32_t clen=0; JSValue lv=JS_GetPropertyStr(ctx,cn,"length"); JS_ToUint32(ctx,&clen,lv); JS_FreeValue(ctx,lv);
            int oldi=-1;
            for(uint32_t i=0;i<clen;i++){ JSValue cv=JS_GetPropertyUint32(ctx,cn,i); int eq=JS_StrictEq(ctx,cv,argv[1]); JS_FreeValue(ctx,cv); if(eq){oldi=(int)i;break;} }
            if(oldi<0){ JS_FreeValue(ctx,cn); return nb_throw_notfound(ctx, "NotFoundError: the old child is not a child of this element"); }
            /* simple replace: remove old, insert new at same index */
            NbNode *nn2 = JS_IsObject(argv[0]) ? get_node(ctx, argv[0]) : NULL;
            if (nn2) { node_detach(nn2); orphan_remove(nn2); }
            JSValue oldv = JS_GetPropertyUint32(ctx,cn,(uint32_t)oldi);
            JS_SetPropertyUint32(ctx,cn,(uint32_t)oldi, JS_DupValue(ctx,argv[0]));
            /* update documentElement/doctype */
            JSValue de=JS_NULL, dt=JS_NULL; int hasde=0, hasdt=0;
            for(uint32_t i=0;i<clen;i++){ JSValue cv=JS_GetPropertyUint32(ctx,cn,i); JSValue ntn=JS_GetPropertyStr(ctx,cv,"nodeType"); int32_t tt=0; JS_ToInt32(ctx,&tt,ntn); JS_FreeValue(ctx,ntn); if(tt==1&&!hasde){JS_FreeValue(ctx,de);de=JS_DupValue(ctx,cv);hasde=1;} if(tt==10&&!hasdt){JS_FreeValue(ctx,dt);dt=JS_DupValue(ctx,cv);hasdt=1;} JS_FreeValue(ctx,cv); }
            JS_SetPropertyStr(ctx,this_val,"documentElement",de);
            JS_SetPropertyStr(ctx,this_val,"doctype",dt);
            JS_FreeValue(ctx,cn);
            return oldv;
        }
        if (t==11 || t==1) { /* fake Fragment/Element */ }
        else if (t>0) return nb_throw_hierarchy(ctx, "HierarchyRequestError: parent cannot have children");
        else return JS_NULL;
    }
    if (nn == n) return nb_throw_hierarchy(ctx, "HierarchyRequestError: cannot insert self");
    if (n->tag && (!strcmp(n->tag, "#comment") || !strcmp(n->tag, "#pi") || !strcmp(n->tag, "#doctype") || !strcmp(n->tag, "#cdata-section")))
        return nb_throw_hierarchy(ctx, "HierarchyRequestError: parent cannot have children");
    if (!n->tag || !n->tag[0])
        return nb_throw_hierarchy(ctx, "HierarchyRequestError: parent cannot have children");
    /* spec ordering: ancestor check before checking old child is child of parent */
    if (nn && nn != on && nb_node_is_ancestor(nn, n))
        return nb_throw_hierarchy(ctx, "HierarchyRequestError: node is an ancestor of parent");
    if (!is_child_of(n, on))
        return nb_throw_notfound(ctx, "NotFoundError: the old child is not a child of this element");
    if (nn && nn == on) return push_node(ctx, on); /* no-op */
    /* node type must be insertable */
    {
        int ok_type = 0;
        if (nn) {
            const char *tg = nn->tag ? nn->tag : "";
            ok_type = nb_is_doc_fragment_node(nn) || (nn->tag && nn->tag[0] && nn->tag[0] != '#')
                || !strcmp(tg,"#text") || !strcmp(tg,"#comment") || !strcmp(tg,"#pi")
                || !strcmp(tg,"#doctype") || !strcmp(tg,"#cdata-section");
        } else {
            JSValue ntv = JS_GetPropertyStr(ctx, argv[0], "nodeType");
            int32_t ntype=0; JS_ToInt32(ctx,&ntype,ntv); JS_FreeValue(ctx,ntv);
            ok_type = (ntype==1||ntype==3||ntype==4||ntype==7||ntype==8||ntype==10||ntype==11);
        }
        if (!ok_type) return nb_throw_hierarchy(ctx, "HierarchyRequestError: node type cannot be inserted");
    }
    /* node type valid for parent type */
    {
        int parent_is_doc = (n->tag && !strcmp(n->tag,"#document"));
        int ntype = 0;
        if (nn) {
            const char *tg = nn->tag ? nn->tag : "";
            if (!strcmp(tg,"#text")) ntype=3;
            else if (!strcmp(tg,"#doctype")) ntype=10;
        } else {
            JSValue ntv = JS_GetPropertyStr(ctx, argv[0], "nodeType");
            JS_ToInt32(ctx,&ntype,ntv); JS_FreeValue(ctx,ntv);
        }
        if (ntype==3 && parent_is_doc)
            return nb_throw_hierarchy(ctx, "HierarchyRequestError: Text cannot be child of Document");
        if (ntype==10 && !parent_is_doc)
            return nb_throw_hierarchy(ctx, "HierarchyRequestError: Doctype parent must be Document");
    }
    if (!nn) return nb_throw_hierarchy(ctx, "HierarchyRequestError: unsupported node type");
    if (nb_is_doc_fragment_node(nn)) {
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
