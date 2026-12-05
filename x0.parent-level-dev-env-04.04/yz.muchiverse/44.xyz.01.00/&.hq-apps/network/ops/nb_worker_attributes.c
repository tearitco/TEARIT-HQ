/* nb_worker_attributes.c - element.attributes getter helper (mechanical extract, single-TU include) */
/* element.attributes (2026-09-21): kevlar's web-component wrapper render
 * starts with `_.C2(this.attributes)` in both setUpProps and render. Without
 * this property el.attributes is undefined, _.l(undefined) fails as
 * "cannot read property of undefined @ <script>:5224:69" and every
 * sxs-materialized component (yt-searchbox etc.) bricks its createElement.
 * Browsers expose a live NamedNodeMap; a fresh array of {name,value}
 * records per access is array-like and iterable, which is what kevlar
 * consumes (setUpProps walks name/value pairs). */
static JSValue nb_el_attributes(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    JSValue arr = JS_NewArray(ctx);
    if (!n || !n->attrs) return arr;
    const char *p = n->attrs;
    int idx = 0;
    while (*p) {
        while (*p && isspace((unsigned char)*p)) p++;
        if (!*p) break;
        const char *ks = p;
        while (*p && !isspace((unsigned char)*p) && *p != '=' && *p != '>') p++;
        size_t kl = (size_t)(p - ks);
        int had_eq = (*p == '=');
        if (*p == '=') {
            p++;
            while (*p && isspace((unsigned char)*p)) p++;
            char qc = 0;
            if (*p == '"' || *p == '\'') { qc = *p; p++; }
            while (*p && !(qc ? (*p == qc) : (isspace((unsigned char)*p) || *p == '>'))) p++;
            if (qc && *p) p++;
        }
        /* the parsed raw blob leads with the tag name token (no '='); drop it */
        if (kl > 0 && (had_eq || idx > 0)) {
            char kbuf[64]; size_t kc = kl < 63 ? kl : 63; memcpy(kbuf, ks, kc); kbuf[kc] = 0;
            for (size_t i = 0; i < kc; i++) kbuf[i] = (char)tolower((unsigned char)kbuf[i]);
            size_t vlen = 0;
            const char *v = nb_attr_get_len(n, kbuf, &vlen);
            char *col = strchr(kbuf, ':');
            const char *lname = col ? col + 1 : kbuf;
            JSValue o = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, o, "name", JS_NewString(ctx, kbuf));
            JS_SetPropertyStr(ctx, o, "nodeName", JS_NewString(ctx, kbuf));
            JS_SetPropertyStr(ctx, o, "localName", JS_NewString(ctx, lname));
            if (col) {
                char pfx[64]; size_t pl = (size_t)(col - kbuf); if (pl > 63) pl = 63; memcpy(pfx, kbuf, pl); pfx[pl] = 0;
                JS_SetPropertyStr(ctx, o, "prefix", JS_NewString(ctx, pfx));
            } else JS_SetPropertyStr(ctx, o, "prefix", JS_NULL);
            /* namespaceURI from ns_attrs blob if present */
            {
                const char *nsu = NULL;
                const char *np = n->ns_attrs ? n->ns_attrs : "";
                while (*np) {
                    const char *e_ns=np; while(*np && *np!='\x1f') np++; size_t ns_l=(size_t)(np-e_ns); if(*np=='\x1f')np++;
                    const char *e_qn=np; while(*np && *np!='\x1f') np++; size_t qn_l=(size_t)(np-e_qn); if(*np=='\x1f')np++;
                    while(*np && *np!='\x1e') np++; if(*np=='\x1e')np++;
                    char qbuf2[128]; size_t qc2=qn_l<127?qn_l:127; memcpy(qbuf2,e_qn,qc2); qbuf2[qc2]=0;
                    const char *e_local2=strchr(qbuf2,':'); e_local2=e_local2?e_local2+1:qbuf2;
                    if (strcasecmp(e_local2, lname)==0) { static char nsbuf2[256]; size_t nc2=ns_l<255?ns_l:255; memcpy(nsbuf2,e_ns,nc2); nsbuf2[nc2]=0; nsu=nsbuf2; break; }
                }
                if (nsu && nsu[0]) JS_SetPropertyStr(ctx, o, "namespaceURI", JS_NewString(ctx, nsu));
                else JS_SetPropertyStr(ctx, o, "namespaceURI", JS_NULL);
            }
            JS_SetPropertyStr(ctx, o, "value", JS_NewStringLen(ctx, v ? v : "", vlen));
            JS_SetPropertyStr(ctx, o, "nodeValue", JS_NewStringLen(ctx, v ? v : "", vlen));
            JS_SetPropertyStr(ctx, o, "textContent", JS_NewStringLen(ctx, v ? v : "", vlen));
            JS_SetPropertyStr(ctx, o, "specified", JS_NewBool(ctx, 1));
            JS_SetPropertyUint32(ctx, arr, (uint32_t)idx, o);
            idx++;
        }
        while (*p && !isspace((unsigned char)*p)) p++;
    }
    nb_list_proto(ctx, arr, "NamedNodeMap");
    return arr;
}
