/* nb_worker_attr_ns.c - minimal NS attribute methods (no real ns attr storage) */
static int nb_attr_local_match(const char *qname, const char *local) {
    if (!qname || !local) return 0;
    const char *c = strchr(qname, ':');
    const char *ln = c ? c + 1 : qname;
    return strcasecmp(ln, local) == 0;
}
static JSValue nb_el_getAttributeNS(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_NULL;
    char *ns_owned = NULL, *local_owned = NULL;
    const char *ns = (argc > 0 && !JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0])) ? (ns_owned = JS_ToCString(ctx, argv[0])) : NULL;
    const char *local = (argc > 1 && JS_IsString(argv[1])) ? (local_owned = JS_ToCString(ctx, argv[1])) : NULL;
    if (ns && !ns[0]) { JS_FreeCString(ctx, ns_owned); ns_owned = NULL; ns = NULL; }
    if (!local) { JS_FreeCString(ctx, ns_owned); JS_FreeCString(ctx, local_owned); return JS_NULL; }
    /* minimal: ignore namespace, match by local name */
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
            const char *vs=p;
            if (qc) { while (*p && *p!=qc) p++; } else { while (*p && !isspace((unsigned char)*p)) p++; }
            size_t vl=(size_t)(p-vs);
            if (match) {
                static char dec[1200];
                char vbuf[1200]; size_t vc=vl<1199?vl:1199; memcpy(vbuf,vs,vc); vbuf[vc]=0;
                nb_decode_entities(vbuf, strlen(vbuf), dec);
                JS_FreeCString(ctx, ns_owned); JS_FreeCString(ctx, local_owned);
                return JS_NewString(ctx, dec);
            }
            if (qc && *p) p++;
        } else if (match) {
            JS_FreeCString(ctx, ns_owned); JS_FreeCString(ctx, local_owned);
            return JS_NewString(ctx, "");
        }
    }
    JS_FreeCString(ctx, ns_owned); JS_FreeCString(ctx, local_owned);
    (void)ns;
    return JS_NULL;
}
static JSValue nb_el_hasAttributeNS(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    JSValue v = nb_el_getAttributeNS(ctx, this_val, argc, argv);
    int has = !JS_IsNull(v);
    JS_FreeValue(ctx, v);
    return JS_NewBool(ctx, has);
}
static JSValue nb_el_setAttributeNS(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    /* args: ns, qname, value */
    if (argc < 3) return JS_UNDEFINED;
    JSValue qv[2] = { argv[1], argv[2] };
    return nb_el_setAttribute(ctx, this_val, 2, qv);
}
static JSValue nb_el_removeAttributeNS(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_UNDEFINED;
    char *ns_owned = NULL, *local_owned = NULL;
    const char *ns = (argc > 0 && !JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0])) ? (ns_owned = JS_ToCString(ctx, argv[0])) : NULL;
    const char *local = (argc > 1 && JS_IsString(argv[1])) ? (local_owned = JS_ToCString(ctx, argv[1])) : NULL;
    if (ns && !ns[0]) { JS_FreeCString(ctx, ns_owned); ns_owned = NULL; ns = NULL; }
    if (!local) { JS_FreeCString(ctx, ns_owned); JS_FreeCString(ctx, local_owned); return JS_UNDEFINED; }
    /* find matching attr name by local name */
    char found[128]; found[0]=0;
    const char *p = n->attrs ? n->attrs : "";
    while (*p) {
        while (*p && isspace((unsigned char)*p)) p++;
        if (!*p) break;
        const char *ks=p; while (*p && !isspace((unsigned char)*p) && *p!='=' && *p!='>') p++;
        size_t kl=(size_t)(p-ks);
        char kbuf[128]; size_t kc=kl<127?kl:127; memcpy(kbuf,ks,kc); kbuf[kc]=0;
        if (nb_attr_local_match(kbuf, local)) { strncpy(found, kbuf, sizeof(found)-1); found[sizeof(found)-1]=0; break; }
        if (*p=='=') { p++; char qc=0; if(*p=='"'||*p=='\''){qc=*p;p++;} if(qc){while(*p && *p!=qc)p++; if(*p)p++;} else {while(*p && !isspace((unsigned char)*p))p++;} }
    }
    JS_FreeCString(ctx, ns_owned); JS_FreeCString(ctx, local_owned);
    (void)ns;
    if (found[0]) {
        JSValue a[1] = { JS_NewString(ctx, found) };
        JSValue r = nb_el_removeAttribute(ctx, this_val, 1, a);
        JS_FreeValue(ctx, a[0]);
        JS_FreeValue(ctx, r);
    }
    return JS_UNDEFINED;
}
