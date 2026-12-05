/* nb_worker_node_equality.c - Node.isEqualNode/isSameNode helpers */
static int nbi_streq(const char *a, const char *b) {
    if (!a) a = "";
    if (!b) b = "";
    return strcmp(a, b) == 0;
}
static int nb_node_type_of(const NbNode *n) {
    if (!n) return 0;
    if (!n->tag) return 3; /* text node */
    if (strcmp(n->tag, "#text") == 0) return 3;
    if (strcmp(n->tag, "#comment") == 0) return 8;
    if (strcmp(n->tag, "#document") == 0) return 9;
    if (strcmp(n->tag, "#document-fragment") == 0) return 11;
    if (strcmp(n->tag, "#doctype") == 0) return 10;
    if (strcmp(n->tag, "#cdata-section") == 0) return 4;
    if (strcmp(n->tag, "#processing-instruction") == 0 || strcmp(n->tag, "#pi") == 0) return 7;
    return 1;
}
static const char *nb_local_name_of(const NbNode *n) {
    if (!n) return "";
    if (n->local_name && n->local_name[0]) return n->local_name;
    return n->tag ? n->tag : "";
}
static int nb_qname_in_nsattrs(const NbNode *n, const char *name) {
    const char *p = n && n->ns_attrs ? n->ns_attrs : "";
    while (*p) {
        const char *e_ns=p; while(*p && *p!='\x1f') p++; if(*p=='\x1f')p++;
        const char *e_qn=p; while(*p && *p!='\x1f') p++; size_t qn_l=(size_t)(p-e_qn); if(*p=='\x1f')p++;
        while(*p && *p!='\x1e') p++; if(*p=='\x1e')p++;
        if (strlen(name)==qn_l && strncmp(e_qn,name,qn_l)==0) return 1;
    }
    return 0;
}
static int nb_attr_count(const NbNode *n) {
    int c = 0;
    const char *p = n && n->attrs ? n->attrs : "";
    while (*p) {
        while (*p==' '||*p=='\n'||*p=='\t'||*p=='\r') p++; if (!*p) break;
        const char *ks=p; while (*p && *p!=' '&&*p!='\n'&&*p!='\t'&&*p!='\r'&&*p!='=') p++;
        size_t kl=(size_t)(p-ks); char k[128]; size_t kc=kl<127?kl:127; memcpy(k,ks,kc); k[kc]=0;
        if (*p=='=') { p++; char q=0; if(*p=='"'||*p=='\''){q=*p++;} if(q){while(*p&&*p!=q)p++; if(*p)p++;} else {while(*p&&*p!=' '&&*p!='\n'&&*p!='\t'&&*p!='\r')p++;} }
        if (!nb_qname_in_nsattrs(n,k)) c++;
    }
    p = n && n->ns_attrs ? n->ns_attrs : "";
    while (*p) { c++; while(*p && *p!='\x1f')p++; if(*p)p++; while(*p && *p!='\x1f')p++; if(*p)p++; while(*p && *p!='\x1e')p++; if(*p)p++; }
    return c;
}
static int nb_attrs_equal(const NbNode *a, const NbNode *b) {
    if (nb_attr_count(a) != nb_attr_count(b)) return 0;
    const char *p = a && a->attrs ? a->attrs : "";
    while (*p) {
        while (*p==' '||*p=='\n'||*p=='\t'||*p=='\r') p++; if (!*p) break;
        const char *ks=p; while (*p && *p!=' '&&*p!='\n'&&*p!='\t'&&*p!='\r'&&*p!='=') p++;
        size_t kl=(size_t)(p-ks); char k[128]; size_t kc=kl<127?kl:127; memcpy(k,ks,kc); k[kc]=0;
        char v[4096]; v[0]=0;
        if (*p=='=') { p++; char q=0; if(*p=='"'||*p=='\''){q=*p++;} const char *vs=p; if(q){while(*p&&*p!=q)p++;} else {while(*p&&*p!=' '&&*p!='\n'&&*p!='\t'&&*p!='\r')p++;} size_t vl=(size_t)(p-vs); size_t vc=vl<4095?vl:4095; memcpy(v,vs,vc); v[vc]=0; if(q&&*p)p++; }
        if (nb_qname_in_nsattrs(a,k)) continue;
        const char *bv = nb_attr_get(b, k);
        if (!bv || strcmp(bv, v) != 0) return 0;
    }
    p = a && a->ns_attrs ? a->ns_attrs : "";
    while (*p) {
        const char *e_ns=p; while(*p && *p!='\x1f') p++; size_t ns_l=(size_t)(p-e_ns); if(*p=='\x1f')p++;
        const char *e_qn=p; while(*p && *p!='\x1f') p++; size_t qn_l=(size_t)(p-e_qn); if(*p=='\x1f')p++;
        const char *e_v=p;  while(*p && *p!='\x1e') p++; size_t v_l=(size_t)(p-e_v);   if(*p=='\x1e')p++;
        char nsb[256], qnb[128], vb[4096];
        size_t nc=ns_l<255?ns_l:255; memcpy(nsb,e_ns,nc); nsb[nc]=0;
        size_t qc=qn_l<127?qn_l:127; memcpy(qnb,e_qn,qc); qnb[qc]=0;
        size_t vc=v_l<4095?v_l:4095; memcpy(vb,e_v,vc); vb[vc]=0;
        const char *local = strchr(qnb,':'); local = local ? local+1 : qnb;
        const char *q2 = b && b->ns_attrs ? b->ns_attrs : "";
        int found = 0;
        while (*q2) {
            const char *f_ns=q2; while(*q2 && *q2!='\x1f') q2++; size_t fns_l=(size_t)(q2-f_ns); if(*q2=='\x1f')q2++;
            const char *f_qn=q2; while(*q2 && *q2!='\x1f') q2++; size_t fqn_l=(size_t)(q2-f_qn); if(*q2=='\x1f')q2++;
            const char *f_v=q2;  while(*q2 && *q2!='\x1e') q2++; size_t fv_l=(size_t)(q2-f_v);   if(*q2=='\x1e')q2++;
            char fnsb[256], fqnb[128], fvb[4096];
            nc=fns_l<255?fns_l:255; memcpy(fnsb,f_ns,nc); fnsb[nc]=0;
            qc=fqn_l<127?fqn_l:127; memcpy(fqnb,f_qn,qc); fqnb[qc]=0;
            vc=fv_l<4095?fv_l:4095; memcpy(fvb,f_v,vc); fvb[vc]=0;
            const char *flocal = strchr(fqnb,':'); flocal = flocal ? flocal+1 : fqnb;
            if (strcmp(nsb,fnsb)==0 && strcasecmp(local,flocal)==0 && strcmp(vb,fvb)==0) { found=1; break; }
        }
        if (!found) return 0;
    }
    return 1;
}
static int nbi_equal(const NbNode *a, const NbNode *b) {
    if (a == b) return 1;
    if (!a || !b) return 0;
    int ta = nb_node_type_of(a), tb = nb_node_type_of(b);
    if (ta != tb) return 0;
    if (ta == 1) { /* Element */
        if (!nbi_streq(a->ns, b->ns)) return 0;
        if (strcasecmp(nb_local_name_of(a), nb_local_name_of(b)) != 0) return 0;
        { const char *ap=a->qname?a->qname:"", *bp=b->qname?b->qname:"";
          const char *ac=strchr(ap,':'), *bc=strchr(bp,':');
          char apfx[128]="", bpfx[128]="";
          if(ac){size_t l=(size_t)(ac-ap); if(l>127)l=127; memcpy(apfx,ap,l); apfx[l]=0;}
          if(bc){size_t l=(size_t)(bc-bp); if(l>127)l=127; memcpy(bpfx,bp,l); bpfx[l]=0;}
          if (strcmp(apfx,bpfx)!=0) return 0; }
        if (!nb_attrs_equal(a,b)) return 0;
    } else if (ta == 3 || ta == 4 || ta == 8) { /* Text, CDATA, Comment */
        if (!nbi_streq(a->text, b->text)) return 0;
    } else if (ta == 7) { /* ProcessingInstruction */
        if (!nbi_streq(a->local_name, b->local_name)) return 0; /* target */
        if (!nbi_streq(a->text, b->text)) return 0; /* data */
    } else if (ta == 10) { /* DocumentType */
        if (!nbi_streq(a->local_name ? a->local_name : a->tag, b->local_name ? b->local_name : b->tag)) return 0;
        /* publicId/systemId may be on JS wrapper; NbNode-only compare is best effort */
    }
    const NbNode *x = a->first_child, *y = b->first_child;
    while (x && y) { if (!nbi_equal(x, y)) return 0; x = x->next_sibling; y = y->next_sibling; }
    return x == y;
}
static int nb_js_equal(JSContext *ctx, JSValueConst av, JSValueConst bv) {
    JSValue at = JS_GetPropertyStr(ctx, av, "nodeType"); JSValue bt = JS_GetPropertyStr(ctx, bv, "nodeType");
    int32_t ta=0,tb=0; JS_ToInt32(ctx,&ta,at); JS_ToInt32(ctx,&tb,bt); JS_FreeValue(ctx,at); JS_FreeValue(ctx,bt);
    if (ta != tb) return 0;
    if (ta == 10) { /* DocumentType */
        const char *props[] = {"name","publicId","systemId"};
        for (int i=0;i<3;i++) { JSValue ap=JS_GetPropertyStr(ctx,av,props[i]); JSValue bp=JS_GetPropertyStr(ctx,bv,props[i]); const char *as=JS_ToCString(ctx,ap); const char *bs=JS_ToCString(ctx,bp); int eq=nbi_streq(as,bs); JS_FreeCString(ctx,as); JS_FreeCString(ctx,bs); JS_FreeValue(ctx,ap); JS_FreeValue(ctx,bp); if(!eq) return 0; }
        return 1;
    }
    if (ta == 7) { /* PI */
        JSValue ap=JS_GetPropertyStr(ctx,av,"target"); JSValue bp=JS_GetPropertyStr(ctx,bv,"target");
        JSValue ad=JS_GetPropertyStr(ctx,av,"data"); JSValue bd=JS_GetPropertyStr(ctx,bv,"data");
        const char *as=JS_ToCString(ctx,ap),*bs=JS_ToCString(ctx,bp),*ads=JS_ToCString(ctx,ad),*bds=JS_ToCString(ctx,bd);
        int eq=nbi_streq(as,bs)&&nbi_streq(ads,bds); JS_FreeCString(ctx,as); JS_FreeCString(ctx,bs); JS_FreeCString(ctx,ads); JS_FreeCString(ctx,bds);
        JS_FreeValue(ctx,ap); JS_FreeValue(ctx,bp); JS_FreeValue(ctx,ad); JS_FreeValue(ctx,bd); return eq;
    }
    if (ta == 2) { /* Attr */
        const char *props[] = {"namespaceURI","localName","value"};
        for (int i=0;i<3;i++) { JSValue ap=JS_GetPropertyStr(ctx,av,props[i]); JSValue bp=JS_GetPropertyStr(ctx,bv,props[i]); int an=JS_IsNull(ap)||JS_IsUndefined(ap); int bn=JS_IsNull(bp)||JS_IsUndefined(bp); const char *as=JS_ToCString(ctx,ap); const char *bs=JS_ToCString(ctx,bp); int eq=(an&&bn)?1:(!an&&!bn&&nbi_streq(as,bs)); JS_FreeCString(ctx,as); JS_FreeCString(ctx,bs); JS_FreeValue(ctx,ap); JS_FreeValue(ctx,bp); if(!eq) return 0; }
        return 1;
    }
    if (ta == 9 || ta == 11) { /* Document, DocumentFragment */
        JSValue ac = JS_GetPropertyStr(ctx, av, "childNodes");
        JSValue bc = JS_GetPropertyStr(ctx, bv, "childNodes");
        JSValue al = JS_GetPropertyStr(ctx, ac, "length");
        JSValue bl = JS_GetPropertyStr(ctx, bc, "length");
        uint32_t an=0,bn=0; JS_ToUint32(ctx,&an,al); JS_ToUint32(ctx,&bn,bl);
        JS_FreeValue(ctx,al); JS_FreeValue(ctx,bl);
        int eq = (an==bn);
        for (uint32_t i=0; eq && i<an; i++) {
            JSValue ai = JS_GetPropertyUint32(ctx, ac, i);
            JSValue bi = JS_GetPropertyUint32(ctx, bc, i);
            JSValue fn = JS_GetPropertyStr(ctx, ai, "isEqualNode");
            JSValue r = JS_Call(ctx, fn, ai, 1, (JSValueConst[]){bi});
            JS_FreeValue(ctx,fn);
            int b=JS_ToBool(ctx,r);
            JS_FreeValue(ctx,r); JS_FreeValue(ctx,ai); JS_FreeValue(ctx,bi);
            if (!b) eq = 0;
        }
        JS_FreeValue(ctx,ac); JS_FreeValue(ctx,bc);
        return eq;
    }
    return 0;
}
static JSValue nb_el_isEqualNode(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc < 1 || !JS_IsObject(argv[0])) return JS_FALSE;
    NbNode *a = get_this(ctx, this_val);
    NbNode *b = get_node(ctx, argv[0]);
    if (a && b) return JS_NewBool(ctx, nbi_equal(a, b));
    if (!a && !b) return JS_NewBool(ctx, nb_js_equal(ctx, this_val, argv[0]));
    /* mixed: one NbNode, one JS-only - try to compare by nodeType */
    if (!a) { JSValue nt=JS_GetPropertyStr(ctx,this_val,"nodeType"); int32_t t=0; JS_ToInt32(ctx,&t,nt); JS_FreeValue(ctx,nt); if (t==10||t==7||t==2) return JS_NewBool(ctx, nb_js_equal(ctx, this_val, argv[0])); }
    if (!b) { JSValue nt=JS_GetPropertyStr(ctx,argv[0],"nodeType"); int32_t t=0; JS_ToInt32(ctx,&t,nt); JS_FreeValue(ctx,nt); if (t==10||t==7||t==2) return JS_NewBool(ctx, nb_js_equal(ctx, this_val, argv[0])); }
    return JS_FALSE;
}
static JSValue nb_el_isSameNode(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc < 1 || !JS_IsObject(argv[0])) return JS_FALSE;
    NbNode *a = get_this(ctx, this_val);
    NbNode *b = get_node(ctx, argv[0]);
    if (a && b) return JS_NewBool(ctx, a == b);
    if (!a && !b) return JS_NewBool(ctx, JS_VALUE_GET_PTR(this_val) == JS_VALUE_GET_PTR(argv[0]));
    return JS_FALSE;
}
