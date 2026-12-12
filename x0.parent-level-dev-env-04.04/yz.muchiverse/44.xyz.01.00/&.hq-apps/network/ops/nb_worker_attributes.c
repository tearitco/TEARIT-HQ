/* nb_worker_attributes.c - element.attributes getter helper (mechanical extract, single-TU include) */
/* element.attributes (2026-09-21): kevlar's web-component wrapper render
 * starts with `_.C2(this.attributes)` in both setUpProps and render. Without
 * this property el.attributes is undefined, _.l(undefined) fails as
 * "cannot read property of undefined @ <script>:5224:69" and every
 * sxs-materialized component (yt-searchbox etc.) bricks its createElement.
 * Browsers expose a live NamedNodeMap; a fresh array of {name,value}
 * records per access is array-like and iterable, which is what kevlar
 * consumes (setUpProps walks name/value pairs). */
static JSValue nb_el_setAttribute(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv);
/* Live Attr accessors: this = the attributes[] record carrying
 * __nb_el (element wrapper) + __nb_name. */
static JSValue nb_attr_value_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue elv = JS_GetPropertyStr(ctx, this_val, "__nb_el");
    JSValue nmv = JS_GetPropertyStr(ctx, this_val, "__nb_name");
    NbNode *n = get_this(ctx, elv);
    const char *name = JS_ToCString(ctx, nmv);
    JS_FreeValue(ctx, elv); JS_FreeValue(ctx, nmv);
    if (!n || !name) { if (name) JS_FreeCString(ctx, name); return JS_NewString(ctx, ""); }
    size_t vl = 0;
    const char *v = nb_attr_get_len(n, name, &vl);
    JSValue r = JS_NewStringLen(ctx, v ? v : "", v ? vl : 0);
    JS_FreeCString(ctx, name);
    return r;
}
static JSValue nb_attr_value_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    /* Delegate to setAttribute: id/cls fast fields, escaping and
       mutation records all stay in one place. */
    JSValue elv = JS_GetPropertyStr(ctx, this_val, "__nb_el");
    JSValue nmv = JS_GetPropertyStr(ctx, this_val, "__nb_name");
    if (argc < 1 || JS_IsUndefined(elv) || JS_IsUndefined(nmv)) {
        JS_FreeValue(ctx, elv); JS_FreeValue(ctx, nmv);
        return JS_UNDEFINED;
    }
    JSValue args[2];
    args[0] = nmv;
    args[1] = argv[0];
    JSValue r = nb_el_setAttribute(ctx, elv, 2, args);
    JS_FreeValue(ctx, r);
    JS_FreeValue(ctx, elv); JS_FreeValue(ctx, nmv);
    return JS_UNDEFINED;
}
/* NamedNodeMap named access: el.attributes[name] is the Attr record,
 * unless the name collides with a method/length (legacy platform object
 * semantics - the named getter only fires when ordinary lookup fails). */
static void nbnnm_add_named(JSContext *ctx, JSValue arr, const char *name, JSValue val) {
    JSValue ex = JS_GetPropertyStr(ctx, arr, name);
    int blocked = !JS_IsUndefined(ex) && (JS_IsFunction(ctx, ex) || !strcmp(name, "length"));
    JS_FreeValue(ctx, ex);
    if (blocked) return;
    JSAtom a = JS_NewAtom(ctx, name);
    JS_DefinePropertyValue(ctx, arr, a, JS_DupValue(ctx, val),
                           JS_PROP_HAS_VALUE | JS_PROP_CONFIGURABLE);
    JS_FreeAtom(ctx, a);
}
static int nbnnm_find(JSContext *ctx, JSValue arr, const char *name, uint32_t *out_idx) {
    JSValue lv = JS_GetPropertyStr(ctx, arr, "length");
    uint32_t len = 0; JS_ToUint32(ctx, &len, lv); JS_FreeValue(ctx, lv);
    for (uint32_t i = 0; i < len; i++) {
        JSValue rec = JS_GetPropertyUint32(ctx, arr, i);
        JSValue nv = JS_IsObject(rec) ? JS_GetPropertyStr(ctx, rec, "name") : JS_UNDEFINED;
        char *ns2 = JS_IsString(nv) ? JS_ToCString(ctx, nv) : NULL;
        int hit = ns2 && !strcmp(ns2, name);
        if (ns2) JS_FreeCString(ctx, ns2);
        JS_FreeValue(ctx, nv);
        JS_FreeValue(ctx, rec);
        if (hit) { *out_idx = i; return 1; }
    }
    return 0;
}
static JSValue nbnnm_notfound(JSContext *ctx, const char *name) {
    JSValue e = JS_NewError(ctx);
    JS_SetPropertyStr(ctx, e, "name", JS_NewString(ctx, "NotFoundError"));
    char msg[256];
    snprintf(msg, sizeof(msg), "NamedNodeMap: no attribute named '%s'", name ? name : "");
    JS_SetPropertyStr(ctx, e, "message", JS_NewString(ctx, msg));
    JS_SetPropertyStr(ctx, e, "code", JS_NewInt32(ctx, 8));
    JSValue glob = JS_GetGlobalObject(ctx);
    JSValue domex = JS_GetPropertyStr(ctx, glob, "DOMException");
    JSValue dp = JS_GetPropertyStr(ctx, domex, "prototype");
    if (JS_IsObject(dp)) JS_SetPrototype(ctx, e, dp);
    JS_FreeValue(ctx, dp); JS_FreeValue(ctx, domex); JS_FreeValue(ctx, glob);
    return JS_Throw(ctx, e);
}
/* NamedNodeMap.setNamedItem(attr): set on the element, mirror onto this
 * snapshot map (identity: the passed attr object is what named/indexed
 * access returns). Returns the replaced Attr or null. */
static JSValue nbnnm_setNamedItem(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    JSValue elv = JS_GetPropertyStr(ctx, this_val, "__nb_el");
    if (!JS_IsObject(elv) || argc < 1 || !JS_IsObject(argv[0])) {
        JS_FreeValue(ctx, elv);
        return JS_ThrowTypeError(ctx, "NamedNodeMap.setNamedItem: argument is not an Attr");
    }
    JSValue nameV = JS_GetPropertyStr(ctx, argv[0], "name");
    JSValue valV = JS_GetPropertyStr(ctx, argv[0], "value");
    char *name = JS_IsString(nameV) ? JS_ToCString(ctx, nameV) : NULL;
    uint32_t idx = 0;
    int had = name && nbnnm_find(ctx, this_val, name, &idx);
    JSValue old = JS_NULL;
    if (had) { JSValue tmp = JS_GetPropertyUint32(ctx, this_val, idx); old = JS_DupValue(ctx, tmp); JS_FreeValue(ctx, tmp); }
    JSValue sargs[2] = { nameV, valV };
    JSValue sr = nb_el_setAttribute(ctx, elv, 2, sargs);
    int sexc = JS_IsException(sr);
    JS_FreeValue(ctx, sr);
    if (sexc) {
        JS_FreeValue(ctx, old); JS_FreeValue(ctx, nameV); JS_FreeValue(ctx, valV);
        JS_FreeValue(ctx, elv);
        if (name) JS_FreeCString(ctx, name);
        return JS_EXCEPTION;
    }
    if (had) {
        JS_SetPropertyUint32(ctx, this_val, idx, JS_DupValue(ctx, argv[0]));
    } else {
        JSValue lv = JS_GetPropertyStr(ctx, this_val, "length");
        uint32_t len = 0; JS_ToUint32(ctx, &len, lv); JS_FreeValue(ctx, lv);
        JS_SetPropertyUint32(ctx, this_val, len, JS_DupValue(ctx, argv[0]));
    }
    if (name) nbnnm_add_named(ctx, this_val, name, argv[0]);
    JS_FreeValue(ctx, nameV); JS_FreeValue(ctx, valV); JS_FreeValue(ctx, elv);
    if (name) JS_FreeCString(ctx, name);
    return old;
}
static JSValue nbnnm_removeNamedItem(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    JSValue elv = JS_GetPropertyStr(ctx, this_val, "__nb_el");
    char *name = (argc > 0 && JS_IsString(argv[0])) ? JS_ToCString(ctx, argv[0]) : NULL;
    uint32_t idx = 0;
    if (!JS_IsObject(elv) || !name || !nbnnm_find(ctx, this_val, name, &idx)) {
        JSValue r = nbnnm_notfound(ctx, name);
        JS_FreeValue(ctx, elv);
        if (name) JS_FreeCString(ctx, name);
        return r;
    }
    JSValue removed;
    { JSValue tmp = JS_GetPropertyUint32(ctx, this_val, idx); removed = JS_DupValue(ctx, tmp); JS_FreeValue(ctx, tmp); }
    JSValue rargs[1] = { argv[0] };
    /* removeAttribute is declared in the el-methods install TU segment;
     * call through the element wrapper's own method property instead. */
    JSValue rm = JS_GetPropertyStr(ctx, elv, "removeAttribute");
    JSValue rr = JS_Call(ctx, rm, elv, 1, rargs);
    JS_FreeValue(ctx, rr); JS_FreeValue(ctx, rm);
    JSValue lv = JS_GetPropertyStr(ctx, this_val, "length");
    uint32_t len = 0; JS_ToUint32(ctx, &len, lv); JS_FreeValue(ctx, lv);
    for (uint32_t j = idx; j + 1 < len; j++) {
        JSValue nxt = JS_GetPropertyUint32(ctx, this_val, j + 1);
        JS_SetPropertyUint32(ctx, this_val, j, nxt);
    }
    /* delete alone leaves length unchanged (holes); truncate explicitly */
    JS_SetPropertyStr(ctx, this_val, "length", JS_NewInt32(ctx, (int32_t)(len - 1)));
    JSAtom na = JS_NewAtom(ctx, name);
    JS_DeleteProperty(ctx, this_val, na, 0);
    JS_FreeAtom(ctx, na);
    JS_FreeValue(ctx, elv);
    JS_FreeCString(ctx, name);
    return removed;
}
static JSValue nb_el_attributes(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    JSValue arr = JS_NewArray(ctx);
    /* Empty-attribute elements still get a full NamedNodeMap (prototype +
     * back-reference): setNamedItem on an empty map must work. */
    if (!n || !n->attrs) {
        JS_DefinePropertyValue(ctx, arr, JS_NewAtom(ctx, "__nb_el"), JS_DupValue(ctx, this_val),
                               JS_PROP_HAS_VALUE | JS_PROP_CONFIGURABLE);
        nb_list_proto(ctx, arr, "NamedNodeMap");
        return arr;
    }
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
                else if (col) {
                    /* Parser-inserted prefixed attrs carry no ns_attrs
                     * record (same fallback as getAttributeNodeNS):
                     * well-known prefixes resolve to their namespaces. */
                    const char *uri = NULL;
                    size_t pl = (size_t)(col - kbuf);
                    if (pl == 3 && !strncmp(kbuf, "xml", 3)) uri = "http://www.w3.org/XML/1998/namespace";
                    else if (pl == 5 && !strncmp(kbuf, "xlink", 5)) uri = "http://www.w3.org/1999/xlink";
                    else if (pl == 5 && !strncmp(kbuf, "xmlns", 5)) uri = "http://www.w3.org/2000/xmlns/";
                    if (uri) JS_SetPropertyStr(ctx, o, "namespaceURI", JS_NewString(ctx, uri));
                    else JS_SetPropertyStr(ctx, o, "namespaceURI", JS_NULL);
                }
                else JS_SetPropertyStr(ctx, o, "namespaceURI", JS_NULL);
            }
            /* Live Attr (2026-12-10): value/nodeValue/textContent are
               accessors onto the element's attribute, not snapshots -
               `el.attributes[0].value = x` must change the attribute
               (WPT Document-getElementById). Back-references ride on
               the record as non-enumerable props. */
            JS_DefinePropertyValue(ctx, o, JS_NewAtom(ctx, "__nb_el"), JS_DupValue(ctx, this_val),
                                   JS_PROP_HAS_VALUE | JS_PROP_CONFIGURABLE);
            JS_DefinePropertyValue(ctx, o, JS_NewAtom(ctx, "__nb_name"), JS_NewString(ctx, kbuf),
                                   JS_PROP_HAS_VALUE | JS_PROP_CONFIGURABLE);
            {
                JSAtom av = JS_NewAtom(ctx, "value");
                JS_DefinePropertyGetSet(ctx, o, av,
                    JS_NewCFunction(ctx, nb_attr_value_get, "get", 0),
                    JS_NewCFunction(ctx, nb_attr_value_set, "set", 1),
                    JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
                JS_FreeAtom(ctx, av);
                JSAtom nv = JS_NewAtom(ctx, "nodeValue");
                JS_DefinePropertyGetSet(ctx, o, nv,
                    JS_NewCFunction(ctx, nb_attr_value_get, "get", 0),
                    JS_NewCFunction(ctx, nb_attr_value_set, "set", 1),
                    JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
                JS_FreeAtom(ctx, nv);
                JSAtom tv = JS_NewAtom(ctx, "textContent");
                JS_DefinePropertyGetSet(ctx, o, tv,
                    JS_NewCFunction(ctx, nb_attr_value_get, "get", 0),
                    JS_NewCFunction(ctx, nb_attr_value_set, "set", 1),
                    JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
                JS_FreeAtom(ctx, tv);
            }
            JS_SetPropertyStr(ctx, o, "specified", JS_NewBool(ctx, 1));
            JS_SetPropertyUint32(ctx, arr, (uint32_t)idx, o);
            nbnnm_add_named(ctx, arr, kbuf, o);
            idx++;
        }
        while (*p && !isspace((unsigned char)*p)) p++;
    }
    JS_DefinePropertyValue(ctx, arr, JS_NewAtom(ctx, "__nb_el"), JS_DupValue(ctx, this_val),
                           JS_PROP_HAS_VALUE | JS_PROP_CONFIGURABLE);
    nb_list_proto(ctx, arr, "NamedNodeMap");
    return arr;
}
