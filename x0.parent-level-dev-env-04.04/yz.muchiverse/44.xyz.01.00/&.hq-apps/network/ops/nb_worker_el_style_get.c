/* nb_worker_el_style_get.c - element style getter (mechanical extract, single-TU include) */
static char *attrs_set(const NbNode *n, const char *name, const char *val, size_t vlen, size_t *out_len);

/* Style keys are stored kebab-case ("font-size"); JS access is camelCase
 * ("fontSize"). Translate camel->kebab on lookup/write so both spellings
 * hit the same slot (2026-12-10: WPT CSS.supports keyword/min tests set
 * div.style.fontSize then read getPropertyValue("font-size") - before this
 * they were different keys and the read came back ""). Custom properties
 * (--x) pass through unchanged. */
static void nb_style_kebab(const char *in, char *out, size_t cap) {
    size_t o = 0;
    if (!in) { if (cap) out[0] = 0; return; }
    if (in[0] == '-' && in[1] == '-') { snprintf(out, cap, "%s", in); return; }
    for (size_t i = 0; in[i] && o + 2 < cap; i++) {
        unsigned char c = (unsigned char)in[i];
        if (c >= 'A' && c <= 'Z') { out[o++] = '-'; out[o++] = (char)(c - 'A' + 'a'); }
        else out[o++] = (char)c;
    }
    out[o] = 0;
}
static void nb_style_set_attr_from_target(JSContext *ctx, JSValue target);
static JSValue nb_el_style_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv);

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
        /* API surface on the target (methods + cssText accessor added
         * 2026-12-10) is not a declaration: serializing cssText read its
         * own serialized form back in ("cssText: cssText: ...", measured
         * live) and poisoned the whole style attribute. */
        if (!strcmp(k, "cssText") || !strcmp(k, "getPropertyValue") || !strcmp(k, "setProperty") || !strcmp(k, "removeProperty")) { JS_FreeCString(ctx, k); continue; }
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

static void nb_style_set_attr_from_target(JSContext *ctx, JSValue target) {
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
}

static JSValue nb_style_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 4) return JS_FALSE;
    /* argv: target, prop, value, receiver */
    JSValue target = argv[0];
    JSValue prop = argv[1];
    JSValue val = argv[2];
    /* set on target (camelCase JS keys normalize to kebab storage);
       assigning "" REMOVES the declaration (CSSOM) - leaving an empty
       tombstone made computed readers re-apply stale values. */
    char *pk = JS_IsString(prop) ? JS_ToCString(ctx, prop) : NULL;
    char kb[96];
    nb_style_kebab(pk ? pk : "", kb, sizeof(kb));
    {
        char *vv = JS_IsString(val) ? JS_ToCString(ctx, val) : NULL;
        int empty = !vv || !*vv;
        JS_FreeCString(ctx, vv);
        if (empty) {
            JSAtom a = JS_NewAtom(ctx, kb);
            JS_DeleteProperty(ctx, target, a, 0);
            JS_FreeAtom(ctx, a);
        } else {
            JS_SetPropertyStr(ctx, target, kb, JS_DupValue(ctx, val));
        }
    }
    JS_FreeCString(ctx, pk);
    nb_style_set_attr_from_target(ctx, target);
    return JS_TRUE;
}

/* el.style object methods: this is the proxy. Unwrap by reading
 * "__nb_node" through the proxy get trap (target lookup), which returns
 * the node index; the raw target is then re-fetched from the element's
 * cached style proxy target via the node. We keep it simple: the methods
 * operate through the proxy traps themselves (get/set traps already
 * translate camel->kebab and sync the DOM attribute), so no raw-target
 * access is needed - JS_GetPropertyStr on the proxy routes through the
 * get trap, JS_SetPropertyStr through the set trap. */
static JSValue nb_style_unwrap(JSContext *ctx, JSValueConst this_val) {
    return JS_DupValue(ctx, this_val);
}
static JSValue nb_style_method_getprop(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    JSValue me = nb_style_unwrap(ctx, this_val);
    if (!JS_IsObject(me)) return JS_NewString(ctx, "");
    char *pk = (argc > 0 && JS_IsString(argv[0])) ? JS_ToCString(ctx, argv[0]) : NULL;
    char kb[96];
    nb_style_kebab(pk ? pk : "", kb, sizeof(kb));
    JSValue v = JS_GetPropertyStr(ctx, me, kb);
    char *vs = JS_IsString(v) ? JS_ToCString(ctx, v) : NULL;
    JSValue r = JS_NewString(ctx, vs ? vs : "");
    JS_FreeCString(ctx, vs);
    JS_FreeCString(ctx, pk);
    JS_FreeValue(ctx, v);
    return r;
}
static JSValue nb_style_method_setprop(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    JSValue me = nb_style_unwrap(ctx, this_val);
    if (!JS_IsObject(me) || argc < 2) return JS_UNDEFINED;
    char *pk = JS_IsString(argv[0]) ? JS_ToCString(ctx, argv[0]) : NULL;
    char kb[96];
    nb_style_kebab(pk ? pk : "", kb, sizeof(kb));
    JS_SetPropertyStr(ctx, me, kb, JS_DupValue(ctx, argv[1]));
    JS_FreeCString(ctx, pk);
    nb_style_set_attr_from_target(ctx, me);
    return JS_UNDEFINED;
}
static JSValue nb_style_method_removeprop(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    JSValue me = nb_style_unwrap(ctx, this_val);
    if (!JS_IsObject(me) || argc < 1) return JS_NewString(ctx, "");
    char *pk = JS_IsString(argv[0]) ? JS_ToCString(ctx, argv[0]) : NULL;
    char kb[96];
    nb_style_kebab(pk ? pk : "", kb, sizeof(kb));
    JSValue old = JS_GetPropertyStr(ctx, me, kb);
    char *os = JS_IsString(old) ? JS_ToCString(ctx, old) : NULL;
    JSValue r = JS_NewString(ctx, os ? os : "");
    JS_FreeCString(ctx, os);
    JS_FreeValue(ctx, old);
    JSAtom a = JS_NewAtom(ctx, kb);
    JS_DeleteProperty(ctx, me, a, 0);
    JS_FreeAtom(ctx, a);
    JS_FreeCString(ctx, pk);
    nb_style_set_attr_from_target(ctx, me);
    return r;
}
/* el.style = "..." and el.style.cssText: clear + reparse the declaration
 * block into the proxy target, then sync the DOM attribute. */
static void nb_style_assign_text(JSContext *ctx, JSValue target, const char *text) {
    JSPropertyEnum *props = NULL;
    uint32_t plen = 0;
    if (JS_GetOwnPropertyNames(ctx, &props, &plen, target, JS_GPN_STRING_MASK | JS_GPN_ENUM_ONLY) >= 0) {
        for (uint32_t i = 0; i < plen; i++) {
            const char *k = JS_AtomToCString(ctx, props[i].atom);
            if (k && strncmp(k, "__nb_", 5) != 0) JS_DeleteProperty(ctx, target, props[i].atom, 0);
            JS_FreeCString(ctx, k);
            JS_FreeAtom(ctx, props[i].atom);
        }
        js_free(ctx, props);
    }
    if (text && *text) {
        const char *p = text;
        while (*p) {
            while (*p && (*p == ';' || *p == ' ' || *p == '\t' || *p == '\n')) p++;
            if (!*p) break;
            const char *cs = p;
            while (*p && *p != ';') p++;
            const char *colon = memchr(cs, ':', (size_t)(p - cs));
            if (colon && p > cs) {
                size_t kl = (size_t)(colon - cs);
                while (kl && (cs[kl - 1] == ' ' || cs[kl - 1] == '\t')) kl--;
                if (kl > 0 && kl < 96) {
                    char kbuf[96];
                    for (size_t i = 0; i < kl; i++) kbuf[i] = (char)tolower((unsigned char)cs[i]);
                    kbuf[kl] = 0;
                    const char *vs = colon + 1;
                    while (*vs == ' ' || *vs == '\t') vs++;
                    size_t vn = (size_t)(p - vs);
                    while (vn && (vs[vn - 1] == ' ' || vs[vn - 1] == '\t' || vs[vn - 1] == '\n')) vn--;
                    char vbuf[256];
                    size_t vv = vn < sizeof(vbuf) - 1 ? vn : sizeof(vbuf) - 1;
                    memcpy(vbuf, vs, vv); vbuf[vv] = 0;
                    JS_SetPropertyStr(ctx, target, kbuf, JS_NewString(ctx, vbuf));
                }
            }
        }
    }
    nb_style_set_attr_from_target(ctx, target);
}
static JSValue nb_style_cssText_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue me = nb_style_unwrap(ctx, this_val);
    if (!JS_IsObject(me)) return JS_NewString(ctx, "");
    size_t len = 0;
    char *s = nb_style_build_attr(ctx, me, &len);
    JSValue r = JS_NewStringLen(ctx, s ? s : "", s ? (int)strlen(s) : 0);
    free(s);
    return r;
}
static JSValue nb_style_cssText_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    JSValue me = nb_style_unwrap(ctx, this_val);
    if (!JS_IsObject(me)) return JS_UNDEFINED;
    char *vs = (argc > 0 && JS_IsString(argv[0])) ? JS_ToCString(ctx, argv[0]) : NULL;
    nb_style_assign_text(ctx, me, vs ? vs : "");
    JS_FreeCString(ctx, vs);
    return JS_UNDEFINED;
}

static JSValue nb_style_get_trap(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 2) return JS_UNDEFINED;
    JSValue target = argv[0];
    JSValue prop = argv[1];
    /* camelCase JS access (div.style.fontSize) reads the kebab slot */
    char *pk = JS_IsString(prop) ? JS_ToCString(ctx, prop) : NULL;
    char kb[96];
    nb_style_kebab(pk ? pk : "", kb, sizeof(kb));
    JS_FreeCString(ctx, pk);
    JSValue r = JS_GetPropertyStr(ctx, target, kb);
    if (JS_IsUndefined(r)) {
        JSAtom a = JS_ValueToAtom(ctx, prop);
        JSValue r2 = JS_GetProperty(ctx, target, a);
        JS_FreeAtom(ctx, a);
        JS_FreeValue(ctx, r);
        return r2;
    }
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

/* el.style = "..." (assignment replaces the whole declaration block;
 * testharness cleanups reset with style = "" and it threw before). */
static JSValue nb_el_style_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc;
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_UNDEFINED;
    char *vs = (argc > 0 && JS_IsString(argv[0])) ? JS_ToCString(ctx, argv[0]) : NULL;
    /* ensure the cached proxy exists, then reassign its target */
    JSValue st = nb_el_style_get(ctx, this_val, 0, NULL);
    JSValue tgt = JS_GetPropertyStr(ctx, st, "__nb_node");
    if (JS_IsObject(st)) {
        /* operate on the raw target behind the proxy */
        JSValue holder = JS_GetPropertyStr(ctx, this_val, STYK);
        if (JS_IsObject(holder)) {
            /* holder IS the proxy cached on the element; its target is
             * reachable through the get trap for "__nb_node" (index) -
             * but reassignment needs the target object itself. Rebuild:
             * clear via cssText path on the proxy. */
            JSValue ct = JS_NewString(ctx, vs ? vs : "");
            JS_SetPropertyStr(ctx, holder, "cssText", ct);
            JS_FreeValue(ctx, ct);
        }
        JS_FreeValue(ctx, holder);
    }
    JS_FreeValue(ctx, tgt);
    JS_FreeValue(ctx, st);
    JS_FreeCString(ctx, vs);
    /* DOM attribute text is synced by the proxy set trap via cssText */
    return JS_UNDEFINED;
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
    /* CSSStyleDeclaration methods + cssText on the target (the proxy get
     * trap surfaces them; this binds `this` to the proxy so the traps
     * round-trip). getPropertyValue/setProperty/removeProperty are the
     * surface testharness + real pages call (2026-12-10). */
    {
        JS_SetPropertyStr(ctx, target, "getPropertyValue", JS_NewCFunction(ctx, nb_style_method_getprop, "getPropertyValue", 1));
        JS_SetPropertyStr(ctx, target, "setProperty", JS_NewCFunction(ctx, nb_style_method_setprop, "setProperty", 2));
        JS_SetPropertyStr(ctx, target, "removeProperty", JS_NewCFunction(ctx, nb_style_method_removeprop, "removeProperty", 1));
        JSAtom nm2 = JS_NewAtom(ctx, "cssText");
        JS_DefinePropertyGetSet(ctx, target, nm2,
            JS_NewCFunction(ctx, nb_style_cssText_get, "get cssText", 0),
            JS_NewCFunction(ctx, nb_style_cssText_set, "set cssText", 1),
            JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_ENUMERABLE);
        JS_FreeAtom(ctx, nm2);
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
