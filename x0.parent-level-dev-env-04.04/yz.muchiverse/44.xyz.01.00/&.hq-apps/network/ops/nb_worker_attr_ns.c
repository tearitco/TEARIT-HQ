/* nb_worker_attr_ns.c - minimal NS attribute methods + ns_attrs blob */
static int nb_attr_local_match(const char *qname, const char *local) {
    if (!qname || !local) return 0;
    const char *c = strchr(qname, ':');
    const char *ln = c ? c + 1 : qname;
    return strcmp(ln, local) == 0;
}
static void nb_nsattr_set(NbNode *n, const char *ns, const char *qname, const char *value) {
    if (!n || !qname) return;
    /* remove existing same ns+localName */
    char *newb = NULL; size_t cap = 0, len = 0;
    const char *local = strchr(qname, ':'); local = local ? local + 1 : qname;
    const char *p = n->ns_attrs ? n->ns_attrs : "";
    while (*p) {
        const char *e_ns=p; while(*p && *p!='\x1f') p++; size_t ns_l=(size_t)(p-e_ns); if(*p=='\x1f')p++;
        const char *e_qn=p; while(*p && *p!='\x1f') p++; size_t qn_l=(size_t)(p-e_qn); if(*p=='\x1f')p++;
        const char *e_v=p;  while(*p && *p!='\x1e') p++; size_t v_l =(size_t)(p-e_v);  if(*p=='\x1e')p++;
        char qbuf[128]; size_t qc=qn_l<127?qn_l:127; memcpy(qbuf,e_qn,qc); qbuf[qc]=0;
        const char *e_local = strchr(qbuf, ':'); e_local = e_local ? e_local + 1 : qbuf;
        int same_ns = (ns ? (ns_l==strlen(ns) && strncmp(e_ns,ns,ns_l)==0) : ns_l==0);
        if (same_ns && strcmp(e_local, local)==0) continue; /* drop old */
        size_t need = ns_l+1+qn_l+1+v_l+1;
        if (len+need+1 > cap) { cap = (len+need+1)*2; newb = (char*)realloc(newb, cap); }
        if (!newb) return;
        memcpy(newb+len,e_ns,ns_l); len+=ns_l; newb[len++]='\x1f';
        memcpy(newb+len,e_qn,qn_l); len+=qn_l; newb[len++]='\x1f';
        memcpy(newb+len,e_v, v_l); len+=v_l;  newb[len++]='\x1e';
    }
    const char *ns_s = ns ? ns : "";
    size_t ns_l=strlen(ns_s), qn_l=strlen(qname), v_l=strlen(value?value:"");
    size_t need = ns_l+1+qn_l+1+v_l+1;
    if (len+need+1 > cap) { cap = (len+need+1)*2; newb = (char*)realloc(newb, cap); }
    if (newb) {
        memcpy(newb+len,ns_s,ns_l); len+=ns_l; newb[len++]='\x1f';
        memcpy(newb+len,qname,qn_l); len+=qn_l; newb[len++]='\x1f';
        memcpy(newb+len,value?value:"",v_l); len+=v_l; newb[len++]='\x1e';
        newb[len]=0;
    }
    free(n->ns_attrs);
    n->ns_attrs = newb;
}
static const char *nb_nsattr_get_ns(NbNode *n, const char *qname) {
    if (!n || !n->ns_attrs || !qname) return NULL;
    const char *local = strchr(qname, ':'); local = local ? local + 1 : qname;
    const char *p = n->ns_attrs;
    static char nsbuf[256];
    while (*p) {
        const char *e_ns=p; while(*p && *p!='\x1f') p++; size_t ns_l=(size_t)(p-e_ns); if(*p=='\x1f')p++;
        const char *e_qn=p; while(*p && *p!='\x1f') p++; size_t qn_l=(size_t)(p-e_qn); if(*p=='\x1f')p++;
        const char *e_v=p;  while(*p && *p!='\x1e') p++; if(*p=='\x1e')p++;
        char qbuf[128]; size_t qc=qn_l<127?qn_l:127; memcpy(qbuf,e_qn,qc); qbuf[qc]=0;
        const char *e_local = strchr(qbuf, ':'); e_local = e_local ? e_local + 1 : qbuf;
        if (strcmp(e_local, local)==0) {
            size_t nc = ns_l<255?ns_l:255; memcpy(nsbuf,e_ns,nc); nsbuf[nc]=0;
            return nsbuf;
        }
    }
    return NULL;
}
static void nb_nsattr_remove(NbNode *n, const char *ns, const char *local) {
    if (!n || !n->ns_attrs || !local) return;
    char *newb=NULL; size_t cap=0,len=0;
    const char *p=n->ns_attrs;
    while (*p) {
        const char *e_ns=p; while(*p && *p!='\x1f') p++; size_t ns_l=(size_t)(p-e_ns); if(*p=='\x1f')p++;
        const char *e_qn=p; while(*p && *p!='\x1f') p++; size_t qn_l=(size_t)(p-e_qn); if(*p=='\x1f')p++;
        const char *e_v=p;  while(*p && *p!='\x1e') p++; size_t v_l =(size_t)(p-e_v);  if(*p=='\x1e')p++;
        char qbuf[128]; size_t qc=qn_l<127?qn_l:127; memcpy(qbuf,e_qn,qc); qbuf[qc]=0;
        const char *e_local = strchr(qbuf, ':'); e_local = e_local ? e_local + 1 : qbuf;
        int same_ns = (ns ? (ns_l==strlen(ns) && strncmp(e_ns,ns,ns_l)==0) : ns_l==0);
        if (same_ns && strcmp(e_local, local)==0) continue;
        size_t need = ns_l+1+qn_l+1+v_l+1;
        if (len+need+1 > cap) { cap=(len+need+1)*2; newb=(char*)realloc(newb,cap); }
        if(!newb) return;
        memcpy(newb+len,e_ns,ns_l); len+=ns_l; newb[len++]='\x1f';
        memcpy(newb+len,e_qn,qn_l); len+=qn_l; newb[len++]='\x1f';
        memcpy(newb+len,e_v, v_l); len+=v_l;  newb[len++]='\x1e';
    }
    free(n->ns_attrs);
    if (newb) { newb[len]=0; n->ns_attrs=newb; } else n->ns_attrs=NULL;
}
static JSValue nb_el_getAttributeNS(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_NULL;
    char *ns_owned=NULL, *local_owned=NULL;
    const char *ns = (argc>0 && !JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0])) ? (ns_owned=JS_ToCString(ctx,argv[0])) : NULL;
    const char *local = (argc>1 && JS_IsString(argv[1])) ? (local_owned=JS_ToCString(ctx,argv[1])) : NULL;
    if (ns && !ns[0]) { JS_FreeCString(ctx,ns_owned); ns_owned=NULL; ns=NULL; }
    if (!local) { JS_FreeCString(ctx,ns_owned); JS_FreeCString(ctx,local_owned); return JS_NULL; }
    if (ns) {
        /* lookup in ns_attrs */
        const char *p = n->ns_attrs ? n->ns_attrs : "";
        while (*p) {
            const char *e_ns=p; while(*p && *p!='\x1f') p++; size_t ns_l=(size_t)(p-e_ns); if(*p=='\x1f')p++;
            const char *e_qn=p; while(*p && *p!='\x1f') p++; size_t qn_l=(size_t)(p-e_qn); if(*p=='\x1f')p++;
            const char *e_v=p;  while(*p && *p!='\x1e') p++; size_t v_l =(size_t)(p-e_v);  if(*p=='\x1e')p++;
            char qbuf[128]; size_t qc=qn_l<127?qn_l:127; memcpy(qbuf,e_qn,qc); qbuf[qc]=0;
            const char *e_local = strchr(qbuf, ':'); e_local = e_local ? e_local + 1 : qbuf;
            if (ns_l==strlen(ns) && strncmp(e_ns,ns,ns_l)==0 && strcmp(e_local,local)==0) {
                char vbuf[4096]; size_t vc=v_l<4095?v_l:4095; memcpy(vbuf,e_v,vc); vbuf[vc]=0;
                JS_FreeCString(ctx,ns_owned); JS_FreeCString(ctx,local_owned);
                return JS_NewString(ctx, vbuf);
            }
        }
        JS_FreeCString(ctx,ns_owned); JS_FreeCString(ctx,local_owned);
        return JS_NULL;
    }
    /* ns null: match by local name in flat attrs */
    const char *p = n->attrs ? n->attrs : "";
    while (*p) {
        while (*p && isspace((unsigned char)*p)) p++;
        if (!*p) break;
        const char *ks=p; while (*p && !isspace((unsigned char)*p) && *p!='=' && *p!='>') p++;
        size_t kl=(size_t)(p-ks);
        char kbuf[128]; size_t kc=kl<127?kl:127; memcpy(kbuf,ks,kc); kbuf[kc]=0;
        int match = nb_attr_local_match(kbuf, local);
        if (*p=='=') {
            p++; while (*p && isspace((unsigned char)*p)) p++;
            char qc=0; if(*p=='"'||*p=='\''){qc=*p;p++;}
            const char *vs=p; if(qc){while(*p&&*p!=qc)p++;} else {while(*p && !isspace((unsigned char)*p))p++;}
            size_t vl=(size_t)(p-vs);
            if (match) {
                static char dec[1200];
                char vbuf[1200]; size_t vc=vl<1199?vl:1199; memcpy(vbuf,vs,vc); vbuf[vc]=0;
                nb_decode_entities(vbuf, strlen(vbuf), dec, 0);
                JS_FreeCString(ctx,ns_owned); JS_FreeCString(ctx,local_owned);
                return JS_NewString(ctx, dec);
            }
            if(qc && *p) p++;
        } else if (match) {
            JS_FreeCString(ctx,ns_owned); JS_FreeCString(ctx,local_owned);
            return JS_NewString(ctx,"");
        }
    }
    JS_FreeCString(ctx,ns_owned); JS_FreeCString(ctx,local_owned);
    return JS_NULL;
}
static JSValue nb_make_attr_node(JSContext *ctx, const char *ns, const char *qname, const char *value, JSValueConst owner) {
    JSValue a = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, a, "nodeType", JS_NewInt32(ctx, 2));
    JS_SetPropertyStr(ctx, a, "nodeName", JS_NewString(ctx, qname ? qname : ""));
    JS_SetPropertyStr(ctx, a, "name", JS_NewString(ctx, qname ? qname : ""));
    const char *colon = qname ? strchr(qname, ':') : NULL;
    if (colon) {
        char pfx[128]; size_t pl = (size_t)(colon - qname); if (pl > 127) pl = 127; memcpy(pfx, qname, pl); pfx[pl] = 0;
        JS_SetPropertyStr(ctx, a, "prefix", JS_NewString(ctx, pfx));
        JS_SetPropertyStr(ctx, a, "localName", JS_NewString(ctx, colon + 1));
    } else {
        JS_SetPropertyStr(ctx, a, "prefix", JS_NULL);
        JS_SetPropertyStr(ctx, a, "localName", JS_NewString(ctx, qname ? qname : ""));
    }
    if (ns && ns[0]) JS_SetPropertyStr(ctx, a, "namespaceURI", JS_NewString(ctx, ns));
    else JS_SetPropertyStr(ctx, a, "namespaceURI", JS_NULL);
    JS_SetPropertyStr(ctx, a, "value", JS_NewString(ctx, value ? value : ""));
    JS_SetPropertyStr(ctx, a, "nodeValue", JS_NewString(ctx, value ? value : ""));
    JS_SetPropertyStr(ctx, a, "textContent", JS_NewString(ctx, value ? value : ""));
    JS_SetPropertyStr(ctx, a, "specified", JS_NewBool(ctx, 1));
    JS_SetPropertyStr(ctx, a, "ownerElement", JS_IsObject(owner) ? JS_DupValue(ctx, owner) : JS_NULL);
    {   /* chain to Node.prototype so inherited getters (baseURI) resolve */
        JSValue glob = JS_GetGlobalObject(ctx);
        JSValue nctor = JS_GetPropertyStr(ctx, glob, "Node");
        JSValue np = JS_IsObject(nctor) ? JS_GetPropertyStr(ctx, nctor, "prototype") : JS_UNDEFINED;
        if (JS_IsObject(np)) JS_SetPrototype(ctx, a, np);
        JS_FreeValue(ctx, np);
        JS_FreeValue(ctx, nctor);
        JS_FreeValue(ctx, glob);
    }
    return a;
}
/* Well-known prefix -> namespace URI (parser-inserted prefixed attrs in
 * foreign content carry no ns_attrs record; the prefix is the record). */
static const char *nb_ns_for_prefix(const char *pfx, size_t pl) {
    if (pl == 3 && !strncmp(pfx, "xml", 3)) return "http://www.w3.org/XML/1998/namespace";
    if (pl == 5 && !strncmp(pfx, "xlink", 5)) return "http://www.w3.org/1999/xlink";
    if (pl == 5 && !strncmp(pfx, "xmlns", 5)) return "http://www.w3.org/2000/xmlns/";
    return NULL;
}
/* getAttributeNode(qualifiedName): was never installed on elements (only
 * the NS variant), so typeof el.getAttributeNode was "undefined" (WPT
 * Node-baseURI creators). First attr whose qualified name matches: flat
 * attrs first, then ns_attrs records by full qname. */
static JSValue nb_el_getAttributeNode(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n || argc < 1 || !JS_IsString(argv[0])) return JS_NULL;
    char *owned = JS_ToCString(ctx, argv[0]);
    const char *name = owned;
    JSValue r = JS_NULL;
    const char *p = n->attrs ? n->attrs : "";
    while (*p && JS_IsNull(r)) {
        while (*p && isspace((unsigned char)*p)) p++;
        if (!*p) break;
        const char *ks = p;
        while (*p && !isspace((unsigned char)*p) && *p != '=' && *p != '>') p++;
        size_t kl = (size_t)(p - ks);
        char kbuf[128]; size_t kc = kl < 127 ? kl : 127; memcpy(kbuf, ks, kc); kbuf[kc] = 0;
        int match = !strcmp(kbuf, name);
        static char dec[1200];
        const char *v = "";
        if (*p == '=') {
            p++; while (*p && isspace((unsigned char)*p)) p++;
            char qc = 0; if (*p == '"' || *p == '\'') { qc = *p; p++; }
            const char *vs = p;
            if (qc) { while (*p && *p != qc) p++; } else { while (*p && !isspace((unsigned char)*p)) p++; }
            size_t vl = (size_t)(p - vs);
            if (match) {
                char vbuf[1200]; size_t vc = vl < 1199 ? vl : 1199; memcpy(vbuf, vs, vc); vbuf[vc] = 0;
                nb_decode_entities(vbuf, strlen(vbuf), dec, 0);
                v = dec;
            }
            if (qc && *p) p++;
        }
        if (match) {
            r = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, r, "nodeType", JS_NewInt32(ctx, 2));
            JS_SetPropertyStr(ctx, r, "nodeName", JS_NewString(ctx, kbuf));
            JS_SetPropertyStr(ctx, r, "name", JS_NewString(ctx, kbuf));
            const char *colon = strchr(kbuf, ':');
            if (colon) {
                char pbuf[128]; size_t pl = (size_t)(colon - kbuf); if (pl > 127) pl = 127; memcpy(pbuf, kbuf, pl); pbuf[pl] = 0;
                JS_SetPropertyStr(ctx, r, "prefix", JS_NewString(ctx, pbuf));
                JS_SetPropertyStr(ctx, r, "localName", JS_NewString(ctx, colon + 1));
            } else {
                JS_SetPropertyStr(ctx, r, "prefix", JS_NULL);
                JS_SetPropertyStr(ctx, r, "localName", JS_NewString(ctx, kbuf));
            }
            JS_SetPropertyStr(ctx, r, "namespaceURI", JS_NULL);
            JS_SetPropertyStr(ctx, r, "value", JS_NewString(ctx, v));
            JS_SetPropertyStr(ctx, r, "nodeValue", JS_NewString(ctx, v));
            JS_SetPropertyStr(ctx, r, "textContent", JS_NewString(ctx, v));
            JS_SetPropertyStr(ctx, r, "specified", JS_NewBool(ctx, 1));
            JS_SetPropertyStr(ctx, r, "ownerElement", JS_DupValue(ctx, this_val));
            {   /* chain to Node.prototype (baseURI et al.), as nb_make_attr_node */
                JSValue glob = JS_GetGlobalObject(ctx);
                JSValue nctor = JS_GetPropertyStr(ctx, glob, "Node");
                JSValue np = JS_IsObject(nctor) ? JS_GetPropertyStr(ctx, nctor, "prototype") : JS_UNDEFINED;
                if (JS_IsObject(np)) JS_SetPrototype(ctx, r, np);
                JS_FreeValue(ctx, np);
                JS_FreeValue(ctx, nctor);
                JS_FreeValue(ctx, glob);
            }
        }
    }
    if (JS_IsNull(r)) {
        const char *q = n->ns_attrs ? n->ns_attrs : "";
        while (*q) {
            const char *e_ns = q; while (*q && *q != '\x1f') q++; size_t ns_l = (size_t)(q - e_ns); if (*q == '\x1f') q++;
            const char *e_qn = q; while (*q && *q != '\x1f') q++; size_t qn_l = (size_t)(q - e_qn); if (*q == '\x1f') q++;
            const char *e_v = q; while (*q && *q != '\x1e') q++; size_t v_l = (size_t)(q - e_v); if (*q == '\x1e') q++;
            if (qn_l == strlen(name) && strncmp(e_qn, name, qn_l) == 0) {
                char nsbuf[512]; size_t nc = ns_l < 511 ? ns_l : 511; memcpy(nsbuf, e_ns, nc); nsbuf[nc] = 0;
                char vbuf[4096]; size_t vc = v_l < 4095 ? v_l : 4095; memcpy(vbuf, e_v, vc); vbuf[vc] = 0;
                r = nb_make_attr_node(ctx, nsbuf, name, vbuf, this_val);
                break;
            }
        }
    }
    JS_FreeCString(ctx, owned);
    return r;
}
static JSValue nb_el_getAttributeNodeNS(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_NULL;
    char *ns_owned=NULL, *local_owned=NULL;
    const char *ns = (argc>0 && !JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0])) ? (ns_owned=JS_ToCString(ctx,argv[0])) : NULL;
    const char *local = (argc>1 && JS_IsString(argv[1])) ? (local_owned=JS_ToCString(ctx,argv[1])) : NULL;
    if (ns && !ns[0]) { JS_FreeCString(ctx,ns_owned); ns_owned=NULL; ns=NULL; }
    if (!local) { JS_FreeCString(ctx,ns_owned); JS_FreeCString(ctx,local_owned); return JS_NULL; }
    if (!ns) {
        /* Null namespace: flat attrs by full qname (HTML parsing keeps
           "xml:lang" as one null-namespace attribute) or local part. */
        const char *p = n->attrs ? n->attrs : "";
        while (*p) {
            while (*p && isspace((unsigned char)*p)) p++;
            if (!*p) break;
            const char *ks=p; while (*p && !isspace((unsigned char)*p) && *p!='=' && *p!='>') p++;
            size_t kl=(size_t)(p-ks);
            char kbuf[128]; size_t kc=kl<127?kl:127; memcpy(kbuf,ks,kc); kbuf[kc]=0;
            int match = (!strcmp(kbuf, local) || nb_attr_local_match(kbuf, local));
            const char *v = "";
            static char dec[1200];
            if (*p=='=') {
                p++; while (*p && isspace((unsigned char)*p)) p++;
                char qc=0; if(*p=='"'||*p=='\''){qc=*p;p++;}
                const char *vs=p; if(qc){while(*p&&*p!=qc)p++;} else {while(*p && !isspace((unsigned char)*p))p++;}
                size_t vl=(size_t)(p-vs);
                if (match) {
                    char vbuf[1200]; size_t vc=vl<1199?vl:1199; memcpy(vbuf,vs,vc); vbuf[vc]=0;
                    nb_decode_entities(vbuf, strlen(vbuf), dec, 0);
                    v = dec;
                }
                if (qc && *p) p++;
            } else if (match) {
                v = "";
            }
            if (match) {
                JSValue a = JS_NewObject(ctx);
                JS_SetPropertyStr(ctx, a, "nodeType", JS_NewInt32(ctx, 2));
                JS_SetPropertyStr(ctx, a, "nodeName", JS_NewString(ctx, kbuf));
                JS_SetPropertyStr(ctx, a, "name", JS_NewString(ctx, kbuf));
                JS_SetPropertyStr(ctx, a, "prefix", JS_NULL);
                JS_SetPropertyStr(ctx, a, "localName", JS_NewString(ctx, kbuf));
                JS_SetPropertyStr(ctx, a, "namespaceURI", JS_NULL);
                JS_SetPropertyStr(ctx, a, "value", JS_NewString(ctx, v));
                JS_SetPropertyStr(ctx, a, "nodeValue", JS_NewString(ctx, v));
                JS_SetPropertyStr(ctx, a, "textContent", JS_NewString(ctx, v));
                JS_SetPropertyStr(ctx, a, "specified", JS_NewBool(ctx, 1));
                JS_SetPropertyStr(ctx, a, "ownerElement", JS_DupValue(ctx, this_val));
                JS_FreeCString(ctx,ns_owned); JS_FreeCString(ctx,local_owned);
                return a;
            }
        }
        JS_FreeCString(ctx,ns_owned); JS_FreeCString(ctx,local_owned);
        return JS_NULL;
    }
    if (ns) {
        const char *p = n->ns_attrs ? n->ns_attrs : "";
        while (*p) {
            const char *e_ns=p; while(*p && *p!='\x1f') p++; size_t ns_l=(size_t)(p-e_ns); if(*p=='\x1f')p++;
            const char *e_qn=p; while(*p && *p!='\x1f') p++; size_t qn_l=(size_t)(p-e_qn); if(*p=='\x1f')p++;
            const char *e_v=p;  while(*p && *p!='\x1e') p++; size_t v_l =(size_t)(p-e_v);  if(*p=='\x1e')p++;
            char qbuf[128]; size_t qc=qn_l<127?qn_l:127; memcpy(qbuf,e_qn,qc); qbuf[qc]=0;
            const char *e_local = strchr(qbuf, ':'); e_local = e_local ? e_local + 1 : qbuf;
            if (ns_l==strlen(ns) && strncmp(e_ns,ns,ns_l)==0 && strcmp(e_local,local)==0) {
                char vbuf[4096]; size_t vc=v_l<4095?v_l:4095; memcpy(vbuf,e_v,vc); vbuf[vc]=0;
                JSValue a = nb_make_attr_node(ctx, ns, qbuf, vbuf, this_val);
                JS_FreeCString(ctx,ns_owned); JS_FreeCString(ctx,local_owned);
                return a;
            }
        }
        /* Parser-inserted prefixed attrs carry no ns_attrs record: match
           by well-known prefix namespace (xml/xlink/xmlns). */
        {
            const char *p = n->attrs ? n->attrs : "";
            while (*p) {
                while (*p && isspace((unsigned char)*p)) p++;
                if (!*p) break;
                const char *ks=p; while (*p && !isspace((unsigned char)*p) && *p!='=' && *p!='>') p++;
                size_t kl=(size_t)(p-ks);
                char kbuf[128]; size_t kc=kl<127?kl:127; memcpy(kbuf,ks,kc); kbuf[kc]=0;
                const char *colon = strchr(kbuf, ':');
                int match = 0;
                if (colon) {
                    const char *uri = nb_ns_for_prefix(kbuf, (size_t)(colon - kbuf));
                    if (uri && !strcmp(uri, ns) && !strcmp(colon + 1, local)) match = 1;
                }
                static char dec2[1200];
                const char *v = "";
                if (*p=='=') {
                    p++; while (*p && isspace((unsigned char)*p)) p++;
                    char qc=0; if(*p=='"'||*p=='\''){qc=*p;p++;}
                    const char *vs=p; if(qc){while(*p&&*p!=qc)p++;} else {while(*p && !isspace((unsigned char)*p))p++;}
                    size_t vl=(size_t)(p-vs);
                    if (match) {
                        char vbuf[1200]; size_t vc=vl<1199?vl:1199; memcpy(vbuf,vs,vc); vbuf[vc]=0;
                        nb_decode_entities(vbuf, strlen(vbuf), dec2, 0);
                        v = dec2;
                    }
                    if (qc && *p) p++;
                }
                if (match) {
                    JSValue a = nb_make_attr_node(ctx, ns, kbuf, v, this_val);
                    JS_FreeCString(ctx,ns_owned); JS_FreeCString(ctx,local_owned);
                    return a;
                }
            }
        }
    }
    JS_FreeCString(ctx,ns_owned); JS_FreeCString(ctx,local_owned);
    return JS_NULL;
}
static JSValue nb_el_hasAttributeNS(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    JSValue v = nb_el_getAttributeNS(ctx, this_val, argc, argv);
    int has = !JS_IsNull(v);
    JS_FreeValue(ctx, v);
    return JS_NewBool(ctx, has);
}
static JSValue nb_throw_dom_ex(JSContext *ctx, const char *name, int code, const char *msg);
static JSValue nb_el_setAttributeNS(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc < 3) return JS_UNDEFINED;
    NbNode *n = get_this(ctx, this_val);
    char *ns_owned=NULL, *qn_owned=NULL, *vl=NULL; size_t vlen=0;
    const char *ns = (argc>0 && !JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0])) ? (ns_owned=JS_ToCString(ctx,argv[0])) : NULL;
    const char *qname = (argc>1 && JS_IsString(argv[1])) ? (qn_owned=JS_ToCString(ctx,argv[1])) : NULL;
    const char *val = ""; if (argc>2) { vl=(char*)JS_ToCStringLen(ctx,&vlen,argv[2]); val = vl?vl:""; }
    if (ns && !ns[0]) { JS_FreeCString(ctx,ns_owned); ns_owned=NULL; ns=NULL; }
    if (qname) {
        if (!qname[0]) { JS_FreeCString(ctx,ns_owned); JS_FreeCString(ctx,qn_owned); JS_FreeCString(ctx,vl); return nb_throw_dom_ex(ctx, "InvalidCharacterError", 5, "InvalidCharacterError"); }
        for (const char *p = qname; *p; p++) {
            unsigned char c = (unsigned char)*p;
            if (c <= 0x20 || c == '"' || c == '\'' || c == '>' || c == '/' || c == '=') {
                JS_FreeCString(ctx,ns_owned); JS_FreeCString(ctx,qn_owned); JS_FreeCString(ctx,vl);
                return nb_throw_dom_ex(ctx, "InvalidCharacterError", 5, "InvalidCharacterError");
            }
        }
    }
    if (n && qname) {
        /* store in flat attrs for compatibility */
        char vbuf[4096]; const char *vstore=val;
        if (memchr(val,0,vlen)) {
            size_t j=0; for(size_t i=0;i<vlen&&j+3<sizeof(vbuf);i++){ unsigned char c=(unsigned char)val[i]; if(c==0){vbuf[j++]='%';vbuf[j++]='0';vbuf[j++]='0';} else vbuf[j++]=(char)c; } vbuf[j]=0; vstore=vbuf;
        }
        const char *old0 = nb_attr_get(n, qname);
        char *old_value = old0 ? strdup(old0) : NULL;
        if (!strcasecmp(qname, "id")) { free(n->id); n->id=strdup(vstore); }
        else if (!strcasecmp(qname, "class")) { free(n->cls); n->cls=strdup(vstore); }
        size_t na_len=0; char *na = attrs_set(n, qname, vstore, vstore?strlen(vstore):0, &na_len);
        free(n->attrs); n->attrs=na; n->attrs_len=na_len;
        if (ns) nb_nsattr_set(n, ns, qname, vstore);
        nb_mutation_notify_attribute(ctx, n, qname, old_value);
        free(old_value);
    }
    JS_FreeCString(ctx,ns_owned); JS_FreeCString(ctx,qn_owned); JS_FreeCString(ctx,vl);
    return JS_UNDEFINED;
}
static JSValue nb_el_removeAttributeNS(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_UNDEFINED;
    char *ns_owned=NULL, *local_owned=NULL;
    const char *ns = (argc>0 && !JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0])) ? (ns_owned=JS_ToCString(ctx,argv[0])) : NULL;
    const char *local = (argc>1 && JS_IsString(argv[1])) ? (local_owned=JS_ToCString(ctx,argv[1])) : NULL;
    if (ns && !ns[0]) { JS_FreeCString(ctx,ns_owned); ns_owned=NULL; ns=NULL; }
    if (!local) { JS_FreeCString(ctx,ns_owned); JS_FreeCString(ctx,local_owned); return JS_UNDEFINED; }
    char found[128]; found[0]=0;
    const char *p = n->attrs ? n->attrs : "";
    while (*p) {
        while (*p && isspace((unsigned char)*p)) p++;
        if (!*p) break;
        const char *ks=p; while (*p && !isspace((unsigned char)*p) && *p!='=' && *p!='>') p++;
        size_t kl=(size_t)(p-ks);
        char kbuf[128]; size_t kc=kl<127?kl:127; memcpy(kbuf,ks,kc); kbuf[kc]=0;
        if (nb_attr_local_match(kbuf, local)) { strncpy(found,kbuf,sizeof(found)-1); found[sizeof(found)-1]=0; break; }
        if (*p=='=') { p++; char qc=0; if(*p=='"'||*p=='\''){qc=*p;p++;} if(qc){while(*p && *p!=qc)p++; if(*p)p++;} else {while(*p && !isspace((unsigned char)*p))p++;} }
    }
    if (ns) nb_nsattr_remove(n, ns, local);
    JS_FreeCString(ctx,ns_owned); JS_FreeCString(ctx,local_owned);
    if (found[0]) {
        JSValue a[1] = { JS_NewString(ctx, found) };
        JSValue r = nb_el_removeAttribute(ctx, this_val, 1, a);
        JS_FreeValue(ctx, a[0]); JS_FreeValue(ctx, r);
    }
    return JS_UNDEFINED;
}
