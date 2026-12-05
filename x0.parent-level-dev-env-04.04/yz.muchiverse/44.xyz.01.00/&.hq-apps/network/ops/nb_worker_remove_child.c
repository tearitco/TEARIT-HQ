/* nb_worker_remove_child.c - Node.removeChild (mechanical extract, single-TU include) */
/* rung-2 remainder: the tree mutators. A removed node is orphaned, not
 * freed, so a JS wrapper still referencing it stays valid (teardown frees
 * the orphan list). Mirrors DOM errors for the wrong parent/child cases. */
static int nbi_js_is_doc(JSContext *ctx, JSValueConst v);
static JSValue nb_el_removeChild(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (argc < 1) return JS_ThrowTypeError(ctx, "removeChild: argument required");
    NbNode *ch = JS_IsObject(argv[0]) ? get_node(ctx, argv[0]) : NULL;
    int ch_is_node = ch != NULL;
    if (!ch_is_node && JS_IsObject(argv[0])) { JSValue nt=JS_GetPropertyStr(ctx,argv[0],"nodeType"); int32_t t=0; if(JS_ToInt32(ctx,&t,nt)==0 && t>0) ch_is_node=1; JS_FreeValue(ctx,nt); }
    if (!ch_is_node) return JS_ThrowTypeError(ctx, "removeChild: argument is not a Node");
    if (!n) {
        JSValue nt = JS_GetPropertyStr(ctx, this_val, "nodeType");
        int32_t t=0; JS_ToInt32(ctx,&t,nt); JS_FreeValue(ctx,nt);
        if (t>0 && t!=1 && t!=9 && t!=11) return nb_throw_hierarchy(ctx, "HierarchyRequestError: parent cannot have children");
        if (nbi_js_is_doc(ctx, this_val)) {
            JSValue cn = JS_GetPropertyStr(ctx, this_val, "childNodes");
            uint32_t clen=0; JSValue lv=JS_GetPropertyStr(ctx,cn,"length"); JS_ToUint32(ctx,&clen,lv); JS_FreeValue(ctx,lv);
            int found=-1;
            for(uint32_t i=0;i<clen;i++){ JSValue cv=JS_GetPropertyUint32(ctx,cn,i); int eq=JS_StrictEq(ctx,cv,argv[0]); JS_FreeValue(ctx,cv); if(eq){found=(int)i; break;} }
            if (found < 0) { JS_FreeValue(ctx,cn); return nb_throw_notfound(ctx,"NotFoundError: the node is not a child of this element"); }
            /* remove */
            JSValue rv=JS_GetPropertyUint32(ctx,cn,(uint32_t)found);
            for(uint32_t i=(uint32_t)found+1;i<clen;i++){ JSValue mv=JS_GetPropertyUint32(ctx,cn,i); JS_SetPropertyUint32(ctx,cn,i-1,mv); }
            JS_SetPropertyStr(ctx,cn,"length",JS_NewUint32(ctx,clen-1));
            /* update documentElement/doctype */
            JSValue nt=JS_GetPropertyStr(ctx,rv,"nodeType"); int32_t t=0; JS_ToInt32(ctx,&t,nt); JS_FreeValue(ctx,nt);
            if(t==1) JS_SetPropertyStr(ctx,this_val,"documentElement",JS_NULL);
            if(t==10) JS_SetPropertyStr(ctx,this_val,"doctype",JS_NULL);
            JS_FreeValue(ctx,cn);
            return rv;
        }
        return JS_NULL;
    }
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
