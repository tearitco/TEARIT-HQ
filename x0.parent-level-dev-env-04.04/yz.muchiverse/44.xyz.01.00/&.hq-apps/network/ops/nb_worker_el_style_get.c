/* nb_worker_el_style_get.c - element style getter (mechanical extract, single-TU include) */
static char *attrs_set(const NbNode *n, const char *name, const char *val, size_t vlen, size_t *out_len);

static char *nb_style_build_attr(JSContext *ctx, JSValue obj, size_t *out_len) {
    SB b = {0, 0, 0};
    int first = 1;
    JSPropertyEnum *props = NULL;
    uint32_t plen = 0;
    if (JS_GetOwnPropertyNames(ctx, &props, &plen, obj, JS_GPN_STRING_MASK | JS_GPN_ENUM_ONLY) < 0)
        { if (out_len) *out_len = 0; return strdup(""); }
    for (uint32_t i = 0; i < plen; i++) {
        const char *k = JS_AtomToCString(ctx, props[i].atom);
        if (!k) continue;
        if (strncmp(k, "__nb_", 5) == 0) { JS_FreeCString(ctx, k); continue; }
        JSValue v = JS_GetProperty(ctx, obj, props[i].atom);
        if (JS_IsString(v)) {
            size_t vlen = 0;
            const char *vs = JS_ToCStringLen(ctx, &vlen, v);
            if (vs) {
                if (!first) sb_put(&b, "; ");
                sb_put(&b, k);
                sb_put(&b, ": ");
                sb_put_n(&b, vs, vlen);
                first = 0;
                JS_FreeCString(ctx, vs);
            }
        }
        JS_FreeValue(ctx, v);
        JS_FreeCString(ctx, k);
    }
    for (uint32_t i = 0; i < plen; i++) JS_FreeAtom(ctx, props[i].atom);
    js_free(ctx, props);
    char *r = b.s ? b.s : strdup("");
    if (out_len) *out_len = b.s ? b.len : 0;
    return r;
}

static JSValue nb_style_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 4) return JS_FALSE;
    /* argv: target, prop, value, receiver */
    JSValue target = argv[0];
    JSValue prop = argv[1];
    JSValue val = argv[2];
    /* set on target */
    JSAtom atom = JS_ValueToAtom(ctx, prop);
    if (atom == JS_ATOM_NULL) return JS_FALSE;
    JS_SetProperty(ctx, target, atom, JS_DupValue(ctx, val));
    JS_FreeAtom(ctx, atom);

    /* sync to DOM style attribute */
    JSValue nval = JS_GetPropertyStr(ctx, target, "__nb_node");
    int32_t idx = -1;
    if (JS_IsNumber(nval)) JS_ToInt32(ctx, &idx, nval);
    JS_FreeValue(ctx, nval);
    NbNode *n = (idx >= 0 && idx < g_nodecount) ? g_nodeindex[idx] : NULL;
    if (n) {
        size_t slen = 0;
        char *sattr = nb_style_build_attr(ctx, target, &slen);
        size_t out_len = 0;
        char *na = attrs_set(n, "style", sattr ? sattr : "", slen, &out_len);
        free(n->attrs);
        n->attrs = na;
        n->attrs_len = out_len;
        free(sattr);
    }
    return JS_TRUE;
}

static JSValue nb_style_get_trap(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 2) return JS_UNDEFINED;
    JSValue target = argv[0];
    JSValue prop = argv[1];
    JSAtom atom = JS_ValueToAtom(ctx, prop);
    if (atom == JS_ATOM_NULL) return JS_UNDEFINED;
    JSValue r = JS_GetProperty(ctx, target, atom);
    JS_FreeAtom(ctx, atom);
    return r;
}

static JSValue nb_style_ownKeys(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 1) return JS_NewArray(ctx);
    JSValue target = argv[0];
    JSPropertyEnum *props = NULL;
    uint32_t plen = 0;
    if (JS_GetOwnPropertyNames(ctx, &props, &plen, target, JS_GPN_STRING_MASK | JS_GPN_ENUM_ONLY) < 0)
        return JS_NewArray(ctx);
    JSValue arr = JS_NewArray(ctx);
    uint32_t j = 0;
    for (uint32_t i = 0; i < plen; i++) {
        const char *k = JS_AtomToCString(ctx, props[i].atom);
        if (k && strncmp(k, "__nb_", 5) == 0) { JS_FreeCString(ctx, k); JS_FreeAtom(ctx, props[i].atom); continue; }
        JS_FreeCString(ctx, k);
        JS_SetPropertyUint32(ctx, arr, j++, JS_AtomToString(ctx, props[i].atom));
        JS_FreeAtom(ctx, props[i].atom);
    }
    js_free(ctx, props);
    return arr;
}

static JSValue nb_style_getOwnPropertyDescriptor(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 2) return JS_UNDEFINED;
    JSValue target = argv[0];
    JSAtom atom = JS_ValueToAtom(ctx, argv[1]);
    if (atom == JS_ATOM_NULL) return JS_UNDEFINED;
    JSPropertyDescriptor desc;
    int r = JS_GetOwnProperty(ctx, &desc, target, atom);
    JS_FreeAtom(ctx, atom);
    if (r <= 0) return JS_UNDEFINED;
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "value", desc.value);
    JS_SetPropertyStr(ctx, o, "writable", JS_NewBool(ctx, (desc.flags & JS_PROP_WRITABLE) != 0));
    JS_SetPropertyStr(ctx, o, "enumerable", JS_NewBool(ctx, (desc.flags & JS_PROP_ENUMERABLE) != 0));
    JS_SetPropertyStr(ctx, o, "configurable", JS_NewBool(ctx, (desc.flags & JS_PROP_CONFIGURABLE) != 0));
    JS_FreeValue(ctx, desc.getter);
    JS_FreeValue(ctx, desc.setter);
    return o;
}

static JSValue nb_el_style_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue cached = JS_GetPropertyStr(ctx, this_val, STYK);
    if (JS_IsObject(cached)) return cached;         /* identity-cached proxy */
    JS_FreeValue(ctx, cached);
    JSValue target = JS_NewObject(ctx);
    NbNode *n = get_this(ctx, this_val);
    if (n) {
        JS_SetPropertyStr(ctx, target, "__nb_node", JS_NewInt32(ctx, node_index(n)));
        const char *attr = nb_attr_get(n, "style");
        if (attr && *attr) {
            const char *p = attr;
            while (*p) {
                while (*p && (*p == ';' || *p == ' ' || *p == '\t' || *p == '\n')) p++;
                if (!*p) break;
                const char *cs = p;
                while (*p && *p != ';') p++;
                const char *colon = memchr(cs, ':', (size_t)(p - cs));
                if (colon && p > cs) {
                    size_t kl = (size_t)(colon - cs);
                    while (kl && (cs[kl - 1] == ' ' || cs[kl - 1] == '\t')) kl--;
                    if (kl > 0 && kl < 48) {
                        char kbuf[48];
                        for (size_t i = 0; i < kl; i++)
                            kbuf[i] = (char)tolower((unsigned char)cs[i]);
                        kbuf[kl] = 0;
                        const char *vs = colon + 1;
                        while (*vs == ' ' || *vs == '\t') vs++;
                        size_t vn = (size_t)(p - vs);
                        while (vn && (vs[vn - 1] == ' ' || vs[vn - 1] == '\t' ||
                                      vs[vn - 1] == '\n')) vn--;
                        char vbuf[96];
                        size_t vv = vn < sizeof(vbuf) - 1 ? vn : sizeof(vbuf) - 1;
                        memcpy(vbuf, vs, vv);
                        vbuf[vv] = 0;
                        JS_SetPropertyStr(ctx, target, kbuf, JS_NewString(ctx, vbuf));
                    }
                }
            }
        }
    }
    /* Proxy to sync style writes back to the DOM style attribute */
    JSValue handler = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, handler, "set", JS_NewCFunction(ctx, nb_style_set, "set", 4));
    JS_SetPropertyStr(ctx, handler, "get", JS_NewCFunction(ctx, nb_style_get_trap, "get", 3));
    JS_SetPropertyStr(ctx, handler, "ownKeys", JS_NewCFunction(ctx, nb_style_ownKeys, "ownKeys", 1));
    JS_SetPropertyStr(ctx, handler, "getOwnPropertyDescriptor", JS_NewCFunction(ctx, nb_style_getOwnPropertyDescriptor, "getOwnPropertyDescriptor", 2));
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue Proxy = JS_GetPropertyStr(ctx, g, "Proxy");
    JSValue args[2] = { target, handler };
    JSValue proxy = JS_CallConstructor(ctx, Proxy, 2, args);
    JS_FreeValue(ctx, Proxy);
    JS_FreeValue(ctx, g);
    JS_FreeValue(ctx, handler);
    JS_FreeValue(ctx, target);
    if (JS_IsException(proxy)) {
        JS_FreeValue(ctx, JS_GetException(ctx));
        /* fallback: return plain target */
        JSValue t2 = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, this_val, STYK, JS_DupValue(ctx, t2));
        return t2;
    }
    JS_SetPropertyStr(ctx, this_val, STYK, JS_DupValue(ctx, proxy));
    return proxy;
}
