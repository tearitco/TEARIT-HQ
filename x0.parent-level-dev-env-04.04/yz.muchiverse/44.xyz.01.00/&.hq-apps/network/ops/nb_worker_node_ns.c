/* nb_worker_node_ns.c - Node namespace lookup helpers */
static const char *nb_node_ns_uri(const NbNode *n) {
    if (!n) return NULL;
    if (n->ns && n->ns[0]) return n->ns;
    if (n->tag && n->tag[0] && strcmp(n->tag,"#text")!=0 && strcmp(n->tag,"#comment")!=0 && strcmp(n->tag,"#pi")!=0)
        return "http://www.w3.org/1999/xhtml";
    return NULL;
}

static JSValue nb_node_lookupPrefix(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) {
        JSValue nt = JS_GetPropertyStr(ctx, this_val, "nodeType");
        int32_t nodeType = 0; JS_ToInt32(ctx, &nodeType, nt); JS_FreeValue(ctx, nt);
        if (nodeType == 9) n = g_dom_root;
        else return JS_NULL;
    }
    const char *ns = NULL;
    if (argc > 0 && JS_IsString(argv[0])) ns = JS_ToCString(ctx, argv[0]);
    else if (argc > 0 && !JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0])) ns = JS_ToCString(ctx, argv[0]);
    if (argc > 0 && (JS_IsNull(argv[0]) || JS_IsUndefined(argv[0]))) { if (ns) JS_FreeCString(ctx, ns); return JS_NULL; }
    if (!ns || !ns[0]) { if (ns) JS_FreeCString(ctx, ns); return JS_NULL; }
    /* Element: check own ns/prefix, then xmlns attrs, then ancestor */
    if (nb_is_element_node(n)) {
        const char *nns = nb_node_ns_uri(n);
        if (nns && strcmp(nns, ns) == 0 && n->qname) {
            const char *col = strchr(n->qname, ':');
            if (col) {
                size_t plen = (size_t)(col - n->qname);
                char pfx[128]; if (plen >= sizeof(pfx)) plen = sizeof(pfx)-1;
                memcpy(pfx, n->qname, plen); pfx[plen] = 0;
                /* check if this prefix is bound to ns on this element */
                char attr[160]; snprintf(attr, sizeof(attr), "xmlns:%s", pfx);
                const char *av = nb_attr_get(n, attr);
                if (av && strcmp(av, ns) == 0) { JS_FreeCString(ctx, ns); return JS_NewString(ctx, pfx); }
            }
        }
        /* scan xmlns:prefix attributes */
        if (n->attrs) {
            const char *p = n->attrs;
            while (*p) {
                while (*p && isspace((unsigned char)*p)) p++;
                if (!*p) break;
                const char *ks = p;
                while (*p && !isspace((unsigned char)*p) && *p != '=') p++;
                size_t kl = (size_t)(p - ks);
                char kbuf[128]; size_t kc = kl < 127 ? kl : 127; memcpy(kbuf, ks, kc); kbuf[kc] = 0;
                char vbuf[512]; vbuf[0] = 0;
                if (*p == '=') {
                    p++;
                    char qc = 0; if (*p=='"'||*p=='\''){qc=*p;p++;}
                    const char *vs=p;
                    while (*p && !(qc ? (*p==qc) : isspace((unsigned char)*p))) p++;
                    size_t vl=(size_t)(p-vs); size_t vc=vl<511?vl:511; memcpy(vbuf,vs,vc); vbuf[vc]=0;
                    if (qc && *p) p++;
                }
                while (*p && !isspace((unsigned char)*p)) p++;
                if (strncmp(kbuf, "xmlns:", 6) == 0 && strcmp(vbuf, ns) == 0) {
                    const char *pfx = kbuf + 6;
                    /* verify this prefix is not overridden? simple: return it */
                    JS_FreeCString(ctx, ns);
                    return JS_NewString(ctx, pfx);
                }
            }
        }
        JS_FreeCString(ctx, ns);
        if (n->parent) return nb_node_lookupPrefix(ctx, push_node(ctx, n->parent), argc, argv);
        return JS_NULL;
    }
    JS_FreeCString(ctx, ns);
    /* Document */
    if (n->tag && strcmp(n->tag, "#document") == 0) {
        NbNode *de = NULL;
        for (NbNode *c = n->first_child; c; c = c->next_sibling) if (nb_is_element_node(c)) { de=c; break; }
        if (de) {
            JSValue dv = push_node(ctx, de);
            JSValue r = nb_node_lookupPrefix(ctx, dv, argc, argv);
            JS_FreeValue(ctx, dv);
            return r;
        }
        return JS_NULL;
    }
    /* DocumentFragment/DocumentType -> null */
    if (n->tag && (strcmp(n->tag,"#document-fragment")==0 || strcmp(n->tag,"#doctype")==0)) return JS_NULL;
    /* Attr -> ownerElement, but we don't model Attr as NbNode normally; fallback */
    if (n->parent) {
        JSValue pv = push_node(ctx, n->parent);
        JSValue r = nb_node_lookupPrefix(ctx, pv, argc, argv);
        JS_FreeValue(ctx, pv);
        return r;
    }
    return JS_NULL;
}

static const char *nb_locate_ns(NbNode *n, const char *prefix) {
    if (!n) return NULL;
    const char *XML_NS = "http://www.w3.org/XML/1998/namespace";
    const char *XMLNS_NS = "http://www.w3.org/2000/xmlns/";
    if (nb_is_element_node(n)) {
        const char *ns = nb_node_ns_uri(n);
        const char *pfx = NULL;
        char pbuf[128]; pbuf[0]=0;
        if (n->qname) {
            const char *col = strchr(n->qname, ':');
            if (col) { size_t pl=(size_t)(col-n->qname); if(pl>127)pl=127; memcpy(pbuf,n->qname,pl); pbuf[pl]=0; pfx=pbuf; }
        }
        if (ns && ((prefix && pfx && strcmp(prefix,pfx)==0) || (!prefix && !pfx)))
            return ns;
        if (n->attrs) {
            const char *p = n->attrs;
            while (*p) {
                while (*p && isspace((unsigned char)*p)) p++;
                if (!*p) break;
                const char *ks=p;
                while (*p && !isspace((unsigned char)*p) && *p!='=') p++;
                size_t kl=(size_t)(p-ks);
                char kbuf[128]; size_t kc=kl<127?kl:127; memcpy(kbuf,ks,kc); kbuf[kc]=0;
                char vbuf[512]; vbuf[0]=0;
                if (*p=='=') {
                    p++; char qc=0; if(*p=='"'||*p=='\''){qc=*p;p++;}
                    const char *vs=p;
                    while (*p && !(qc?(*p==qc):isspace((unsigned char)*p))) p++;
                    size_t vl=(size_t)(p-vs); size_t vc=vl<511?vl:511; memcpy(vbuf,vs,vc); vbuf[vc]=0;
                    if(qc && *p) p++;
                }
                while (*p && !isspace((unsigned char)*p)) p++;
                if (strncmp(kbuf,"xmlns:",6)==0) {
                    if (prefix && strcmp(kbuf+6,prefix)==0) return vbuf[0]?vbuf:NULL;
                } else if (strcmp(kbuf,"xmlns")==0) {
                    if (!prefix) return vbuf[0]?vbuf:NULL;
                }
            }
        }
        /* Stop at the Document boundary: recursing into #document would
           bounce back to the documentElement and loop forever. */
        if (n->parent && !(n->parent->tag && !strcmp(n->parent->tag, "#document")))
            return nb_locate_ns(n->parent, prefix);
        return NULL;
    }
    if (n->tag && strcmp(n->tag,"#document")==0) {
        for (NbNode *c=n->first_child;c;c=c->next_sibling) if (nb_is_element_node(c)) return nb_locate_ns(c,prefix);
        return NULL;
    }
    if (n->tag && (strcmp(n->tag,"#document-fragment")==0 || strcmp(n->tag,"#doctype")==0)) return NULL;
    if (n->parent && !(n->parent->tag && !strcmp(n->parent->tag, "#document")))
        return nb_locate_ns(n->parent, prefix);
    return NULL;
}

static JSValue nb_node_lookupNamespaceURI(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) {
        /* Only the LIVE document maps to g_dom_root; fake documents
           (new Document()) have no element scope here. */
        JSValue gdoc = nb_global_document(ctx);
        int is_live = JS_IsObject(gdoc) && JS_StrictEq(ctx, this_val, gdoc);
        JS_FreeValue(ctx, gdoc);
        if (is_live) n = g_dom_root; else return JS_NULL;
    }
    const char *prefix = NULL;
    if (argc > 0 && !JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0])) prefix = JS_ToCString(ctx, argv[0]);
    if (prefix && !prefix[0]) { JS_FreeCString(ctx,prefix); prefix=NULL; }
    /* DocumentFragment/DocumentType always null; Document without a
       documentElement likewise (the xml/xmlns shortcuts are element-scope). */
    if (n->tag && strcmp(n->tag,"#document-fragment")==0) { if (prefix) JS_FreeCString(ctx,prefix); return JS_NULL; }
    if (n->tag && strcmp(n->tag,"#doctype")==0) { if (prefix) JS_FreeCString(ctx,prefix); return JS_NULL; }
    if (n->tag && strcmp(n->tag,"#document")==0) {
        int has_el = 0;
        for (NbNode *c = n->first_child; c; c = c->next_sibling) if (nb_is_element_node(c)) { has_el = 1; break; }
        if (!has_el) { if (prefix) JS_FreeCString(ctx,prefix); return JS_NULL; }
    }
    if (prefix && strcmp(prefix,"xml")==0) { JS_FreeCString(ctx,prefix); return JS_NewString(ctx,"http://www.w3.org/XML/1998/namespace"); }
    if (prefix && strcmp(prefix,"xmlns")==0) { JS_FreeCString(ctx,prefix); return JS_NewString(ctx,"http://www.w3.org/2000/xmlns/"); }
    const char *ns = nb_locate_ns(n, prefix);
    if (prefix) JS_FreeCString(ctx,prefix);
    return ns ? JS_NewString(ctx, ns) : JS_NULL;
}
static JSValue nb_node_isDefaultNamespace(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) {
        JSValue gdoc = nb_global_document(ctx);
        int is_live = JS_IsObject(gdoc) && JS_StrictEq(ctx, this_val, gdoc);
        JS_FreeValue(ctx, gdoc);
        if (is_live) n = g_dom_root; else return JS_NewBool(ctx, 0);
    }
    const char *ns = NULL;
    if (argc > 0 && !JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0])) ns = JS_ToCString(ctx, argv[0]);
    if (ns && !ns[0]) { JS_FreeCString(ctx,ns); ns=NULL; }
    const char *def = nb_locate_ns(n, NULL);
    int eq = (!def && !ns) || (def && ns && strcmp(def,ns)==0);
    if (ns) JS_FreeCString(ctx,ns);
    return JS_NewBool(ctx, eq);
}

static JSValue nb_node_baseURI_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue doc = JS_GetPropertyStr(ctx, g, "document");
    JSValue base = JS_GetPropertyStr(ctx, doc, "baseURI");
    if (!JS_IsString(base)) {
        JS_FreeValue(ctx, base);
        base = JS_GetPropertyStr(ctx, doc, "URL");
    }
    if (!JS_IsString(base)) {
        JS_FreeValue(ctx, base);
        base = JS_NewString(ctx, "about:blank");
    }
    JS_FreeValue(ctx, doc);
    JS_FreeValue(ctx, g);
    return base;
}
