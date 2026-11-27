/* nb_worker_replace_child.c - Node.replaceChild (mechanical extract, single-TU include) */
static int nb_node_type_of(const NbNode *n);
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
            JSValue nnt = JS_GetPropertyStr(ctx, argv[0], "nodeType");
            int32_t nntype=0; JS_ToInt32(ctx,&nntype,nnt); JS_FreeValue(ctx,nnt);
            if (nntype==9 || nntype==3 || nntype==4) { JS_FreeValue(ctx,cn); return nb_throw_hierarchy(ctx, "HierarchyRequestError"); }
            if (nntype==11) {
                /* fragment: reject if contains text or >1 element or element when doc has element other than old */
                int frag_elems=0, frag_text=0;
                NbNode *nnf = JS_IsObject(argv[0]) ? get_node(ctx, argv[0]) : NULL;
                if (nnf) { for(NbNode *fc=nnf->first_child;fc;fc=fc->next_sibling){ int ft=nb_node_type_of(fc); if(ft==1)frag_elems++; if(ft==3||ft==4)frag_text++; } }
                else {
                    JSValue fcn=JS_GetPropertyStr(ctx,argv[0],"childNodes"); JSValue flv=JS_GetPropertyStr(ctx,fcn,"length"); uint32_t fl=0; JS_ToUint32(ctx,&fl,flv); JS_FreeValue(ctx,flv);
                    for(uint32_t fi=0;fi<fl;fi++){ JSValue fcv=JS_GetPropertyUint32(ctx,fcn,fi); JSValue fnt=JS_GetPropertyStr(ctx,fcv,"nodeType"); int32_t ftn=0; JS_ToInt32(ctx,&ftn,fnt); JS_FreeValue(ctx,fnt); JS_FreeValue(ctx,fcv); if(ftn==1)frag_elems++; if(ftn==3||ftn==4)frag_text++; }
                    JS_FreeValue(ctx,fcn);
                }
                if (frag_text>0 || frag_elems>1) { JS_FreeValue(ctx,cn); return nb_throw_hierarchy(ctx, "HierarchyRequestError"); }
                if (frag_elems==1) {
                    for(uint32_t i=0;i<clen;i++){ if((int)i==oldi) continue; JSValue cv=JS_GetPropertyUint32(ctx,cn,i); JSValue ctn=JS_GetPropertyStr(ctx,cv,"nodeType"); int32_t ct=0; JS_ToInt32(ctx,&ct,ctn); JS_FreeValue(ctx,ctn); JS_FreeValue(ctx,cv); if(ct==1){ JS_FreeValue(ctx,cn); return nb_throw_hierarchy(ctx, "HierarchyRequestError"); } if(ct==10 && (int)i>oldi){ JS_FreeValue(ctx,cn); return nb_throw_hierarchy(ctx, "HierarchyRequestError"); } }
                }
            }
            if (nntype==1) {
                for(uint32_t i=0;i<clen;i++){ if((int)i==oldi) continue; JSValue cv=JS_GetPropertyUint32(ctx,cn,i); JSValue ctn=JS_GetPropertyStr(ctx,cv,"nodeType"); int32_t ct=0; JS_ToInt32(ctx,&ct,ctn); JS_FreeValue(ctx,ctn); JS_FreeValue(ctx,cv);
                    if(ct==1){ JS_FreeValue(ctx,cn); return nb_throw_hierarchy(ctx, "HierarchyRequestError"); }
                    if(ct==10 && (int)i>oldi){ JS_FreeValue(ctx,cn); return nb_throw_hierarchy(ctx, "HierarchyRequestError"); }
                }
            }
            if (nntype==10) {
                for(uint32_t i=0;i<clen;i++){ if((int)i==oldi) continue; JSValue cv=JS_GetPropertyUint32(ctx,cn,i); JSValue ctn=JS_GetPropertyStr(ctx,cv,"nodeType"); int32_t ct=0; JS_ToInt32(ctx,&ct,ctn); JS_FreeValue(ctx,ctn); JS_FreeValue(ctx,cv);
                    if(ct==10){ JS_FreeValue(ctx,cn); return nb_throw_hierarchy(ctx, "HierarchyRequestError"); }
                    if(ct==1 && (int)i<oldi){ JS_FreeValue(ctx,cn); return nb_throw_hierarchy(ctx, "HierarchyRequestError"); }
                }
            }
            /* remove new node from old fake-doc parent if JS-only */
            /* build insertion list (expand fragments) */
            JSValue ins = JS_NewArray(ctx); uint32_t insc=0;
            NbNode *nn2 = JS_IsObject(argv[0]) ? get_node(ctx, argv[0]) : NULL;
            if (nn2 && nb_is_doc_fragment_node(nn2)) {
                for (NbNode *fc=nn2->first_child; fc; fc=fc->next_sibling) {
                    JSValue fv = push_node(ctx, fc);
                    JS_SetPropertyStr(ctx, fv, "ownerDocument", JS_DupValue(ctx, this_val));
                    JS_SetPropertyStr(ctx, fv, "parentNode", JS_DupValue(ctx, this_val));
                    JS_SetPropertyUint32(ctx, ins, insc++, fv);
                }
                NbNode *fc2=nn2->first_child; nn2->first_child=nn2->last_child=NULL;
                while(fc2){NbNode *nx=fc2->next_sibling; fc2->parent=NULL; fc2->next_sibling=NULL; fc2=nx;}
                orphan_add(nn2);
            } else if (nntype==11) {
                JSValue fcn=JS_GetPropertyStr(ctx,argv[0],"childNodes");
                if (JS_IsArray(ctx,fcn)) {
                    uint32_t fl=0; JSValue flv=JS_GetPropertyStr(ctx,fcn,"length"); JS_ToUint32(ctx,&fl,flv); JS_FreeValue(ctx,flv);
                    for(uint32_t fi=0;fi<fl;fi++){ JSValue fcv=JS_GetPropertyUint32(ctx,fcn,fi); JS_SetPropertyStr(ctx,fcv,"ownerDocument",JS_DupValue(ctx,this_val)); JS_SetPropertyStr(ctx,fcv,"parentNode",JS_DupValue(ctx,this_val)); JS_SetPropertyUint32(ctx,ins,insc++,fcv); }
                    JS_SetPropertyStr(ctx,fcn,"length",JS_NewUint32(ctx,0));
                }
                JS_FreeValue(ctx,fcn);
            } else {
                if (nn2) { node_detach(nn2); orphan_remove(nn2); }
                else if (JS_IsObject(argv[0])) {
                    JSValue od = JS_GetPropertyStr(ctx, argv[0], "ownerDocument");
                    if (JS_IsObject(od) && JS_VALUE_GET_PTR(od) != JS_VALUE_GET_PTR(this_val)) {
                        JSValue ocn = JS_GetPropertyStr(ctx, od, "childNodes");
                        if (JS_IsArray(ctx, ocn)) {
                            uint32_t olen=0; JSValue olv=JS_GetPropertyStr(ctx,ocn,"length"); JS_ToUint32(ctx,&olen,olv); JS_FreeValue(ctx,olv);
                            int ofound=-1;
                            for(uint32_t oi=0;oi<olen;oi++){ JSValue ocv=JS_GetPropertyUint32(ctx,ocn,oi); int eq=JS_StrictEq(ctx,ocv,argv[0]); JS_FreeValue(ctx,ocv); if(eq){ofound=(int)oi;break;} }
                            if(ofound>=0){ for(uint32_t oi=(uint32_t)ofound+1;oi<olen;oi++){ JSValue mv=JS_GetPropertyUint32(ctx,ocn,oi); JS_SetPropertyUint32(ctx,ocn,oi-1,mv);} JS_SetPropertyStr(ctx,ocn,"length",JS_NewUint32(ctx,olen-1));
                                JSValue ont=JS_GetPropertyStr(ctx,argv[0],"nodeType"); int32_t ot=0; JS_ToInt32(ctx,&ot,ont); JS_FreeValue(ctx,ont);
                                if(ot==1) JS_SetPropertyStr(ctx,od,"documentElement",JS_NULL);
                                if(ot==10) JS_SetPropertyStr(ctx,od,"doctype",JS_NULL);
                            }
                        }
                        JS_FreeValue(ctx,ocn);
                    }
                    JS_FreeValue(ctx,od);
                    JS_SetPropertyStr(ctx, argv[0], "ownerDocument", JS_DupValue(ctx, this_val));
                }
                JSValue nv = JS_DupValue(ctx, argv[0]); JS_SetPropertyStr(ctx, nv, "parentNode", JS_DupValue(ctx, this_val)); JS_SetPropertyUint32(ctx, ins, insc++, nv);
            }
            JSValue oldv = JS_GetPropertyUint32(ctx,cn,(uint32_t)oldi);
            if (JS_IsObject(oldv)) { JS_SetPropertyStr(ctx, oldv, "parentNode", JS_NULL); JS_SetPropertyStr(ctx, oldv, "previousSibling", JS_NULL); JS_SetPropertyStr(ctx, oldv, "nextSibling", JS_NULL); }
            if (insc == 0) {
                for(uint32_t i=(uint32_t)oldi+1;i<clen;i++){ JSValue mv=JS_GetPropertyUint32(ctx,cn,i); JS_SetPropertyUint32(ctx,cn,i-1,mv);} JS_SetPropertyStr(ctx,cn,"length",JS_NewUint32(ctx,clen-1));
            } else {
                JSValue first = JS_GetPropertyUint32(ctx,ins,0);
                JS_SetPropertyUint32(ctx,cn,(uint32_t)oldi, first);
                if (insc > 1) {
                    uint32_t newlen = clen + insc - 1;
                    for(uint32_t i=clen; i>(uint32_t)oldi+1; i--){ JSValue mv=JS_GetPropertyUint32(ctx,cn,i-1); JS_SetPropertyUint32(ctx,cn,i-1+insc-1,mv); }
                    for(uint32_t i=1;i<insc;i++){ JSValue iv=JS_GetPropertyUint32(ctx,ins,i); JS_SetPropertyUint32(ctx,cn,(uint32_t)oldi+i,iv); }
                    JS_SetPropertyStr(ctx,cn,"length",JS_NewUint32(ctx,newlen));
                    clen = newlen;
                }
            }
            JS_FreeValue(ctx,ins);
            /* update documentElement/doctype */
            uint32_t nlen=0; { JSValue lv2=JS_GetPropertyStr(ctx,cn,"length"); JS_ToUint32(ctx,&nlen,lv2); JS_FreeValue(ctx,lv2); }
            JSValue de=JS_NULL, dt=JS_NULL; int hasde=0, hasdt=0;
            for(uint32_t i=0;i<nlen;i++){ JSValue cv=JS_GetPropertyUint32(ctx,cn,i); JSValue ntn2=JS_GetPropertyStr(ctx,cv,"nodeType"); int32_t tt=0; JS_ToInt32(ctx,&tt,ntn2); JS_FreeValue(ctx,ntn2); if(tt==1&&!hasde){JS_FreeValue(ctx,de);de=JS_DupValue(ctx,cv);hasde=1;} if(tt==10&&!hasdt){JS_FreeValue(ctx,dt);dt=JS_DupValue(ctx,cv);hasdt=1;} JS_FreeValue(ctx,cv); }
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
