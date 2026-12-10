/* nb_worker_collections.c - NodeList/HTMLCollection helpers (mechanical extract, single-TU include) */
static void nb_list_maybe_refresh(JSContext *ctx, JSValueConst this_val) {
    JSValue guard = JS_GetPropertyStr(ctx, this_val, "__nb_live_refreshing");
    int refreshing = JS_ToBool(ctx, guard);
    JS_FreeValue(ctx, guard);
    if (refreshing) return;
    /* Generation gate: skip re-collection when the DOM has not mutated
       since this list last refreshed (refresh-per-read was quadratic
       on matrix-style tests walking childNodes repeatedly). */
    {
        JSValue gv = JS_GetPropertyStr(ctx, this_val, "__nb_live_gen");
        double seen = -1;
        if (JS_IsNumber(gv)) JS_ToFloat64(ctx, &seen, gv);
        JS_FreeValue(ctx, gv);
        if (seen >= 0 && seen == (double)g_dom_mutation_gen) return;
    }
    {
        JSValue refresher = JS_GetPropertyStr(ctx, this_val, "__nb_live_refresh");
        if (JS_IsFunction(ctx, refresher)) {
            JS_SetPropertyStr(ctx, (JSValue)this_val, "__nb_live_refreshing", JS_NewBool(ctx, 1));
            JSValue rv = JS_Call(ctx, refresher, this_val, 0, NULL);
            JS_FreeValue(ctx, rv);
            JS_SetPropertyStr(ctx, (JSValue)this_val, "__nb_live_refreshing", JS_NewBool(ctx, 0));
            JS_SetPropertyStr(ctx, (JSValue)this_val, "__nb_live_gen", JS_NewFloat64(ctx, (double)g_dom_mutation_gen));
        }
        JS_FreeValue(ctx, refresher);
    }
}
static JSValue nb_list_item(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    int32_t idx = 0;
    if (argc > 0) JS_ToInt32(ctx, &idx, argv[0]);
    if (idx < 0) return JS_NULL;
    nb_list_maybe_refresh(ctx, this_val);
    JSValue v = JS_GetPropertyUint32(ctx, this_val, (uint32_t)idx);
    if (JS_IsUndefined(v)) { JS_FreeValue(ctx, v); return JS_NULL; }
    return v;
}
static int nb_html_name_supported(const NbNode *n) {
    if (!n || !n->tag) return 0;
    if (n->ns) {
        if (!n->ns[0] || strcmp(n->ns, "http://www.w3.org/1999/xhtml") != 0) return 0;
    }
    return 1;
}
static JSValue nb_list_len_sym(JSContext *ctx) {
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue Sym = JS_GetPropertyStr(ctx, g, "Symbol");
    JSValue symFor = JS_GetPropertyStr(ctx, Sym, "for");
    JSValue name = JS_NewString(ctx, "__nb.list.len");
    JSValue sym = JS_Call(ctx, symFor, Sym, 1, (JSValueConst[]){name});
    JS_FreeValue(ctx, name);
    JS_FreeValue(ctx, symFor);
    JS_FreeValue(ctx, Sym);
    JS_FreeValue(ctx, g);
    return sym; /* caller frees */
}
static JSValue nb_list_length(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    nb_list_maybe_refresh(ctx, this_val);
    JSValue sym = nb_list_len_sym(ctx);
    JSAtom a = JS_ValueToAtom(ctx, sym);
    JSPropertyDescriptor desc;
    int has = JS_GetOwnProperty(ctx, &desc, this_val, a);
    JS_FreeAtom(ctx, a);
    JS_FreeValue(ctx, sym);
    if (has > 0) {
        JSValue v = JS_DupValue(ctx, desc.value);
        JS_FreeValue(ctx, desc.value);
        JS_FreeValue(ctx, desc.getter);
        JS_FreeValue(ctx, desc.setter);
        if (!JS_IsUndefined(v)) return v;
        JS_FreeValue(ctx, v);
    }
    JSAtom la = JS_NewAtom(ctx, "length");
    has = JS_GetOwnProperty(ctx, &desc, this_val, la);
    JS_FreeAtom(ctx, la);
    if (has > 0) {
        JSValue v = JS_DupValue(ctx, desc.value);
        JS_FreeValue(ctx, desc.value);
        JS_FreeValue(ctx, desc.getter);
        JS_FreeValue(ctx, desc.setter);
        if (!JS_IsUndefined(v)) return v;
        JS_FreeValue(ctx, v);
    }
    return JS_ThrowTypeError(ctx, "Illegal invocation");
}
static JSValue nb_list_namedItem(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc < 1) return JS_NULL;
    const char *name = JS_ToCString(ctx, argv[0]);
    if (!name || !name[0]) { if (name) JS_FreeCString(ctx, name); return JS_NULL; }
    JSValue lv = JS_GetPropertyStr(ctx, this_val, "length");
    uint32_t len = 0; JS_ToUint32(ctx, &len, lv); JS_FreeValue(ctx, lv);
    JSValue found = JS_NULL;
    for (uint32_t i = 0; i < len; i++) {
        JSValue v = JS_GetPropertyUint32(ctx, this_val, i);
        NbNode *n = JS_IsObject(v) ? get_node(ctx, v) : NULL;
        if (n && n->id && strcmp(n->id, name) == 0) { found = v; break; }
        JS_FreeValue(ctx, v);
    }
    if (JS_IsNull(found)) {
        for (uint32_t i = 0; i < len; i++) {
            JSValue v = JS_GetPropertyUint32(ctx, this_val, i);
            NbNode *n = JS_IsObject(v) ? get_node(ctx, v) : NULL;
            if (n && nb_html_name_supported(n)) {
                const char *nv = nb_attr_get(n, "name");
                if (nv && nv[0] && strcmp(nv, name) == 0) { found = v; break; }
            }
            JS_FreeValue(ctx, v);
        }
    }
    JS_FreeCString(ctx, name);
    return found;
}
static int nb_is_array_index_cstr(const char *s) {
    if (!s || !*s) return 0;
    char *end = NULL;
    unsigned long long v = strtoull(s, &end, 10);
    if (!(end && *end == 0 && v <= 0xFFFFFFFEULL)) return 0;
    char buf[32]; snprintf(buf, sizeof(buf), "%llu", v);
    return strcmp(buf, s) == 0;
}
static int nb_is_index_prop(JSContext *ctx, JSValueConst prop) {
    if (!JS_IsString(prop)) return 0;
    const char *s = JS_ToCString(ctx, prop);
    int ok = nb_is_array_index_cstr(s);
    JS_FreeCString(ctx, s);
    return ok;
}
static int nb_is_internal_live_prop(JSContext *ctx, JSValueConst prop) {
    if (!JS_IsString(prop)) return 0;
    const char *s = JS_ToCString(ctx, prop);
    int ok = s && strncmp(s, "__nb_live_", 10) == 0;
    JS_FreeCString(ctx, s);
    return ok;
}
static JSValue nb_live_proxy_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc < 3) return JS_UNDEFINED;
    if (JS_IsString(argv[1])) {
        if (!nb_is_internal_live_prop(ctx, argv[1]))
            nb_list_maybe_refresh(ctx, argv[0]);
    } else if (nb_is_index_prop(ctx, argv[1])) {
        nb_list_maybe_refresh(ctx, argv[0]);
    }
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue Reflect = JS_GetPropertyStr(ctx, g, "Reflect");
    JSValue getfn = JS_GetPropertyStr(ctx, Reflect, "get");
    JSValue r = JS_Call(ctx, getfn, Reflect, 3, argv);
    JS_FreeValue(ctx, getfn); JS_FreeValue(ctx, Reflect); JS_FreeValue(ctx, g);
    return r;
}
static JSValue nb_live_proxy_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc >= 2) {
        if (nb_is_index_prop(ctx, argv[1])) return JS_NewBool(ctx, 0); /* HTMLCollection indexed props not settable */
        if (JS_IsString(argv[1]) && !nb_is_internal_live_prop(ctx, argv[1])) {
            JSAtom a = JS_ValueToAtom(ctx, argv[1]);
            int has = JS_HasProperty(ctx, argv[0], a);
            if (has > 0) {
                JSValue pv = JS_GetProperty(ctx, argv[0], a);
                int is_node = JS_IsObject(pv) && !JS_IsFunction(ctx, pv);
                if (is_node) {
                    JSValue k = JS_GetPropertyStr(ctx, pv, NODEKEY);
                    if (JS_IsNumber(k)) { JS_FreeValue(ctx, k); JS_FreeValue(ctx, pv); JS_FreeAtom(ctx, a); return JS_NewBool(ctx, 0); }
                    JS_FreeValue(ctx, k);
                }
                JS_FreeValue(ctx, pv);
            }
            JS_FreeAtom(ctx, a);
        }
    }
    if (argc < 4) return JS_NewBool(ctx, 0);
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue Reflect = JS_GetPropertyStr(ctx, g, "Reflect");
    JSValue fn = JS_GetPropertyStr(ctx, Reflect, "set");
    JSValue r = JS_Call(ctx, fn, Reflect, 4, argv);
    JS_FreeValue(ctx, fn); JS_FreeValue(ctx, Reflect); JS_FreeValue(ctx, g);
    return r;
}
static JSValue nb_live_proxy_defineProperty(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc >= 2) {
        if (nb_is_index_prop(ctx, argv[1])) {
            JSValue guard = JS_GetPropertyStr(ctx, argv[0], "__nb_live_refreshing");
            int refreshing = JS_ToBool(ctx, guard);
            JS_FreeValue(ctx, guard);
            if (!refreshing) return JS_NewBool(ctx, 0);
        } else if (JS_IsString(argv[1]) && !nb_is_internal_live_prop(ctx, argv[1])) {
            JSAtom a = JS_ValueToAtom(ctx, argv[1]);
            int has = JS_HasProperty(ctx, argv[0], a);
            if (has > 0) {
                JSValue v = JS_GetPropertyStr(ctx, argv[0], NODEKEY);
                JS_FreeValue(ctx, v);
                JSValue pv = JS_GetProperty(ctx, argv[0], a);
                int is_node = JS_IsObject(pv) && !JS_IsFunction(ctx, pv);
                if (is_node) {
                    JSValue k = JS_GetPropertyStr(ctx, pv, NODEKEY);
                    if (JS_IsNumber(k)) { JS_FreeValue(ctx, k); JS_FreeValue(ctx, pv); JS_FreeAtom(ctx, a); return JS_NewBool(ctx, 0); }
                    JS_FreeValue(ctx, k);
                }
                JS_FreeValue(ctx, pv);
            }
            JS_FreeAtom(ctx, a);
        }
    }
    if (argc < 3) return JS_NewBool(ctx, 0);
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue Reflect = JS_GetPropertyStr(ctx, g, "Reflect");
    JSValue fn = JS_GetPropertyStr(ctx, Reflect, "defineProperty");
    JSValue r = JS_Call(ctx, fn, Reflect, 3, argv);
    JS_FreeValue(ctx, fn); JS_FreeValue(ctx, Reflect); JS_FreeValue(ctx, g);
    return r;
}
static JSValue nb_live_proxy_getOwnPropertyDescriptor(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc >= 2 && nb_is_internal_live_prop(ctx, argv[1])) return JS_UNDEFINED;
    if (argc < 2) return JS_UNDEFINED;
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue Reflect = JS_GetPropertyStr(ctx, g, "Reflect");
    JSValue fn = JS_GetPropertyStr(ctx, Reflect, "getOwnPropertyDescriptor");
    JSValue r = JS_Call(ctx, fn, Reflect, 2, argv);
    JS_FreeValue(ctx, fn); JS_FreeValue(ctx, Reflect); JS_FreeValue(ctx, g);
    return r;
}
static JSValue nb_live_proxy_has(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc >= 2 && nb_is_internal_live_prop(ctx, argv[1])) return JS_NewBool(ctx, 0);
    if (argc < 2) return JS_NewBool(ctx, 0);
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue Reflect = JS_GetPropertyStr(ctx, g, "Reflect");
    JSValue fn = JS_GetPropertyStr(ctx, Reflect, "has");
    JSValue r = JS_Call(ctx, fn, Reflect, 2, argv);
    JS_FreeValue(ctx, fn); JS_FreeValue(ctx, Reflect); JS_FreeValue(ctx, g);
    return r;
}
static void nb_hc_add_named_props(JSContext *ctx, JSValue arr);
static JSValue nb_live_proxy_deleteProperty(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc >= 2) {
        if (nb_is_index_prop(ctx, argv[1])) {
            /* Supported indexed properties are not deletable; out-of-range index deletes succeed if absent. */
            const char *s = JS_ToCString(ctx, argv[1]);
            unsigned long long idxv = s ? strtoull(s, NULL, 10) : 0;
            JS_FreeCString(ctx, s);
            JSValue lv = JS_GetPropertyStr(ctx, argv[0], "length");
            uint32_t len = 0; JS_ToUint32(ctx, &len, lv); JS_FreeValue(ctx, lv);
            if (idxv < (unsigned long long)len) return JS_NewBool(ctx, 0);
            if (argc < 2) return JS_NewBool(ctx, 0);
            JSValue g = JS_GetGlobalObject(ctx);
            JSValue Reflect = JS_GetPropertyStr(ctx, g, "Reflect");
            JSValue fn = JS_GetPropertyStr(ctx, Reflect, "deleteProperty");
            JSValue r = JS_Call(ctx, fn, Reflect, 2, argv);
            JS_FreeValue(ctx, fn); JS_FreeValue(ctx, Reflect); JS_FreeValue(ctx, g);
            return r;
        }
        /* supported named properties are not deletable */
        if (JS_IsString(argv[1]) && !nb_is_internal_live_prop(ctx, argv[1])) {
            JSAtom a = JS_ValueToAtom(ctx, argv[1]);
            int has = JS_HasProperty(ctx, argv[0], a);
            if (has > 0) {
                JSValue v = JS_GetProperty(ctx, argv[0], a);
                int is_node = JS_IsObject(v) && !JS_IsFunction(ctx, v);
                if (is_node) {
                    JSValue k = JS_GetPropertyStr(ctx, v, NODEKEY);
                    if (JS_IsNumber(k)) { JS_FreeValue(ctx, k); JS_FreeValue(ctx, v); JS_FreeAtom(ctx, a); return JS_NewBool(ctx, 0); }
                    JS_FreeValue(ctx, k);
                }
                JS_FreeValue(ctx, v);
            }
            JS_FreeAtom(ctx, a);
        }
    }
    if (argc < 2) return JS_NewBool(ctx, 0);
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue Reflect = JS_GetPropertyStr(ctx, g, "Reflect");
    JSValue fn = JS_GetPropertyStr(ctx, Reflect, "deleteProperty");
    JSValue r = JS_Call(ctx, fn, Reflect, 2, argv);
    JS_FreeValue(ctx, fn); JS_FreeValue(ctx, Reflect); JS_FreeValue(ctx, g);
    if (JS_IsBool(r) && JS_ToBool(ctx, r) && argc >= 2 && JS_IsString(argv[1]) && !nb_is_internal_live_prop(ctx, argv[1]))
        nb_hc_add_named_props(ctx, (JSValue)argv[0]);
    return r;
}
static JSValue nb_live_proxy_ownKeys(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc < 1) return JS_NewArray(ctx);
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue Reflect = JS_GetPropertyStr(ctx, g, "Reflect");
    JSValue fn = JS_GetPropertyStr(ctx, Reflect, "ownKeys");
    JSValue keys = JS_Call(ctx, fn, Reflect, 1, argv);
    JS_FreeValue(ctx, fn); JS_FreeValue(ctx, Reflect); JS_FreeValue(ctx, g);
    if (JS_IsException(keys)) return keys;
    JSValue arr = JS_NewArray(ctx);
    JSValue lenv = JS_GetPropertyStr(ctx, keys, "length");
    uint32_t len = 0; JS_ToUint32(ctx, &len, lenv); JS_FreeValue(ctx, lenv);
    uint32_t out = 0;
    for (uint32_t i = 0; i < len; i++) {
        JSValue k = JS_GetPropertyUint32(ctx, keys, i);
        if (!nb_is_internal_live_prop(ctx, k))
            JS_SetPropertyUint32(ctx, arr, out++, k);
        else
            JS_FreeValue(ctx, k);
    }
    JS_FreeValue(ctx, keys);
    return arr;
}
static JSValue nb_live_wrap_proxy(JSContext *ctx, JSValue arr) {
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue Proxy = JS_GetPropertyStr(ctx, g, "Proxy");
    if (!JS_IsFunction(ctx, Proxy)) { JS_FreeValue(ctx, Proxy); JS_FreeValue(ctx, g); return arr; }
    JSValue handler = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, handler, "get", JS_NewCFunction(ctx, nb_live_proxy_get, "get", 3));
    JS_SetPropertyStr(ctx, handler, "set", JS_NewCFunction(ctx, nb_live_proxy_set, "set", 4));
    JS_SetPropertyStr(ctx, handler, "defineProperty", JS_NewCFunction(ctx, nb_live_proxy_defineProperty, "defineProperty", 3));
    JS_SetPropertyStr(ctx, handler, "getOwnPropertyDescriptor", JS_NewCFunction(ctx, nb_live_proxy_getOwnPropertyDescriptor, "getOwnPropertyDescriptor", 2));
    JS_SetPropertyStr(ctx, handler, "has", JS_NewCFunction(ctx, nb_live_proxy_has, "has", 2));
    JS_SetPropertyStr(ctx, handler, "ownKeys", JS_NewCFunction(ctx, nb_live_proxy_ownKeys, "ownKeys", 1));
    JS_SetPropertyStr(ctx, handler, "deleteProperty", JS_NewCFunction(ctx, nb_live_proxy_deleteProperty, "deleteProperty", 2));
    JSValue args[2] = { arr, handler };
    JSValue wrapped = JS_CallConstructor(ctx, Proxy, 2, args);
    JS_FreeValue(ctx, handler);
    JS_FreeValue(ctx, Proxy); JS_FreeValue(ctx, g);
    if (JS_IsException(wrapped)) { JS_FreeValue(ctx, wrapped); return arr; }
    JS_FreeValue(ctx, arr);
    return wrapped;
}
static void nb_list_set_length(JSContext *ctx, JSValue arr, uint32_t len) {
    JSValue sym = nb_list_len_sym(ctx);
    JSAtom a = JS_ValueToAtom(ctx, sym);
    JSPropertyDescriptor desc;
    int has = JS_GetOwnProperty(ctx, &desc, arr, a);
    if (has > 0) {
        JS_FreeValue(ctx, desc.value);
        JS_FreeValue(ctx, desc.getter);
        JS_FreeValue(ctx, desc.setter);
        /* update existing writable prop */
        JS_DefinePropertyValue(ctx, arr, a, JS_NewUint32(ctx, len),
            JS_PROP_HAS_VALUE | JS_PROP_WRITABLE);
    } else {
        JS_DefinePropertyValue(ctx, arr, a, JS_NewUint32(ctx, len),
            JS_PROP_HAS_VALUE | JS_PROP_WRITABLE);
    }
    JS_FreeAtom(ctx, a);
    JS_FreeValue(ctx, sym);
    /* Sync the array's OWN length too: it auto-grows when indices are
       defined but never shrinks on delete, and as an own data property
       it shadows the prototype length getter above - after removals the
       list read back the pre-removal length (WPT Node-childNodes live
       test: expected 4, got 5). Define it NON-enumerable like the magic
       array length (a plain set made "length" enumerable own, breaking
       for-in enumeration - WPT Element-children). */
    /* Only true arrays (childNodes targets) get the sync: plain-object
       HTMLCollection targets must NOT gain an own "length" (it would
       appear in Object.getOwnPropertyNames - WPT Element-children);
       their length comes from the prototype getter. */
    if (JS_IsArray(ctx, arr)) {
        JSAtom la = JS_NewAtom(ctx, "length");
        JS_DefinePropertyValue(ctx, arr, la, JS_NewUint32(ctx, len),
                               JS_PROP_HAS_VALUE | JS_PROP_WRITABLE);
        JS_FreeAtom(ctx, la);
    }
}
static void nb_list_add_named(JSContext *ctx, JSValue arr, NbNode *n) {
    if (!n) return;
    if (n->id && n->id[0] && !nb_is_array_index_cstr(n->id)) {
        JSAtom a = JS_NewAtom(ctx, n->id);
        JSValue ex = JS_GetProperty(ctx, arr, a);
        int has = !JS_IsUndefined(ex);
        JS_FreeValue(ctx, ex);
        if (!has) JS_DefinePropertyValue(ctx, arr, a, push_node(ctx, n), JS_PROP_HAS_VALUE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, a);
    }
    if (nb_html_name_supported(n)) {
        const char *nv = nb_attr_get(n, "name");
        if (nv && nv[0] && !nb_is_array_index_cstr(nv)) {
            JSAtom a = JS_NewAtom(ctx, nv);
            JSValue ex = JS_GetProperty(ctx, arr, a);
            int has = !JS_IsUndefined(ex);
            JS_FreeValue(ctx, ex);
            if (!has) JS_DefinePropertyValue(ctx, arr, a, push_node(ctx, n), JS_PROP_HAS_VALUE | JS_PROP_CONFIGURABLE);
            JS_FreeAtom(ctx, a);
        }
    }
}
static void nb_hc_add_named_props(JSContext *ctx, JSValue arr) {
    JSValue lv = JS_GetPropertyStr(ctx, arr, "length");
    uint32_t len = 0; JS_ToUint32(ctx, &len, lv); JS_FreeValue(ctx, lv);
    for (uint32_t i = 0; i < len; i++) {
        JSValue v = JS_GetPropertyUint32(ctx, arr, i);
        NbNode *n = JS_IsObject(v) ? get_node(ctx, v) : NULL;
        JS_FreeValue(ctx, v);
        if (n) nb_list_add_named(ctx, arr, n);
    }
}
static void nb_list_proto(JSContext *ctx, JSValue arr, const char *class_name) {
    JSValue cls = get_global_attr(ctx, class_name);
    JSValue proto = JS_GetPropertyStr(ctx, cls, "prototype");
    if (JS_IsObject(proto)) JS_SetPrototype(ctx, arr, proto);
    JS_FreeValue(ctx, proto);
    JS_FreeValue(ctx, cls);
}
