/* nb_worker_classlist.c - DOMTokenList/classList native methods (generalized) */
static const char *nb_cl_attr(JSContext *ctx, JSValueConst this_val) {
    JSValue v = JS_GetPropertyStr(ctx, this_val, "__nb_attr");
    const char *s = JS_IsString(v) ? JS_ToCString(ctx, v) : NULL;
    JS_FreeValue(ctx, v);
    if (s) return s; /* caller must free */
    return NULL;
}
static char *nb_cl_get_value(NbNode *n, const char *attr) {
    if (!n || !attr) return NULL;
    if (!strcasecmp(attr, "class")) return n->cls ? strdup(n->cls) : strdup("");
    const char *v = nb_attr_get(n, attr);
    return v ? strdup(v) : strdup("");
}
static void nb_cl_set_value(JSContext *ctx, NbNode *n, const char *attr, const char *val) {
    if (!n || !attr) return;
    if (!strcasecmp(attr, "class")) {
        const char *old0 = nb_attr_get(n, "class");
        char *oldv = old0 ? strdup(old0) : NULL;
        free(n->cls); n->cls = strdup(val ? val : "");
        size_t na_len=0; char *na = attrs_set(n, "class", n->cls ? n->cls : "", n->cls ? strlen(n->cls) : 0, &na_len);
        free(n->attrs); n->attrs = na; n->attrs_len = na_len;
        nb_mutation_notify_attribute(ctx, n, "class", oldv);
        free(oldv);
        return;
    }
    const char *old0 = nb_attr_get(n, attr);
    char *oldv = old0 ? strdup(old0) : NULL;
    size_t na_len=0; char *na = attrs_set(n, attr, val ? val : "", val ? strlen(val) : 0, &na_len);
    free(n->attrs); n->attrs = na; n->attrs_len = na_len;
    nb_mutation_notify_attribute(ctx, n, attr, oldv);
    free(oldv);
}
static int nb_cl_has_token(const char *val, const char *tok) {
    if (!val || !tok || !*tok) return 0;
    char tcopy[256]; size_t tl = strlen(tok); if (tl > 255) tl = 255;
    memcpy(tcopy, tok, tl); tcopy[tl] = 0;
    char copy[512]; size_t cl = strlen(val); if (cl > 511) cl = 511;
    memcpy(copy, val, cl); copy[cl] = 0;
    char *c = strtok(copy, " \t\r\n\f");
    while (c) { if (!strcmp(c, tcopy)) return 1; c = strtok(NULL, " \t\r\n\f"); }
    return 0;
}
static JSValue nb_cl_add(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    char *tk = NULL; const char *tok = (argc > 0) ? (tk = JS_ToCString(ctx, argv[0])) : NULL;
    if (!n || !tok || !*tok) { JS_FreeCString(ctx, tk); return JS_UNDEFINED; }
    char *attr_owned = (char *)nb_cl_attr(ctx, this_val);
    const char *attr = attr_owned ? attr_owned : "class";
    char *val = nb_cl_get_value(n, attr);
    if (!nb_cl_has_token(val, tok)) {
        SB b = {0,0,0};
        if (val && *val) { sb_put(&b, val); sb_put(&b, " "); }
        sb_put(&b, tok);
        nb_cl_set_value(ctx, n, attr, b.s ? b.s : tok);
        if (b.s) free(b.s);
    }
    free(val); JS_FreeCString(ctx, attr_owned); JS_FreeCString(ctx, tk);
    return JS_UNDEFINED;
}
static JSValue nb_cl_remove(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    char *tk = NULL; const char *tok = (argc > 0) ? (tk = JS_ToCString(ctx, argv[0])) : NULL;
    if (!n || !tok) { JS_FreeCString(ctx, tk); return JS_UNDEFINED; }
    char *attr_owned = (char *)nb_cl_attr(ctx, this_val);
    const char *attr = attr_owned ? attr_owned : "class";
    char *val = nb_cl_get_value(n, attr);
    if (nb_cl_has_token(val, tok)) {
        SB b = {0,0,0};
        char copy[512]; size_t cl = strlen(val); if (cl > 511) cl = 511;
        memcpy(copy, val, cl); copy[cl] = 0;
        char *c = strtok(copy, " \t\r\n\f");
        while (c) {
            if (strcmp(c, tok)) { if (b.len) sb_put(&b, " "); sb_put(&b, c); }
            c = strtok(NULL, " \t\r\n\f");
        }
        nb_cl_set_value(ctx, n, attr, b.s ? b.s : "");
        if (b.s) free(b.s);
    }
    free(val); JS_FreeCString(ctx, attr_owned); JS_FreeCString(ctx, tk);
    return JS_UNDEFINED;
}
static JSValue nb_cl_toggle(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    char *tk = NULL; const char *tok = (argc > 0) ? (tk = JS_ToCString(ctx, argv[0])) : NULL;
    if (!n || !tok || !*tok) { JS_FreeCString(ctx, tk); return JS_NewBool(ctx, 0); }
    char *attr_owned = (char *)nb_cl_attr(ctx, this_val);
    const char *attr = attr_owned ? attr_owned : "class";
    char *val = nb_cl_get_value(n, attr);
    int has = nb_cl_has_token(val, tok);
    free(val); JS_FreeCString(ctx, attr_owned);
    if (has) { nb_cl_remove(ctx, this_val, argc, argv); JS_FreeCString(ctx, tk); return JS_NewBool(ctx, 0); }
    nb_cl_add(ctx, this_val, argc, argv); JS_FreeCString(ctx, tk); return JS_NewBool(ctx, 1);
}
static JSValue nb_cl_contains(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    char *tk = NULL; const char *tok = (argc > 0) ? (tk = JS_ToCString(ctx, argv[0])) : NULL;
    char *attr_owned = (char *)nb_cl_attr(ctx, this_val);
    const char *attr = attr_owned ? attr_owned : "class";
    char *val = nb_cl_get_value(n, attr);
    int r = nb_cl_has_token(val, tok);
    free(val); JS_FreeCString(ctx, attr_owned); JS_FreeCString(ctx, tk);
    return JS_NewBool(ctx, r);
}
static JSValue nb_cl_item(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    int32_t idx = 0; if (argc > 0) JS_ToInt32(ctx, &idx, argv[0]);
    if (!n || idx < 0) return JS_NULL;
    char *attr_owned = (char *)nb_cl_attr(ctx, this_val);
    const char *attr = attr_owned ? attr_owned : "class";
    char *val = nb_cl_get_value(n, attr);
    if (!val) { JS_FreeCString(ctx, attr_owned); return JS_NULL; }
    char copy[512]; size_t cl = strlen(val); if (cl > 511) cl = 511;
    memcpy(copy, val, cl); copy[cl] = 0;
    char *c = strtok(copy, " \t\r\n\f");
    while (c) {
        if (!idx) { JSValue r = JS_NewString(ctx, c); free(val); JS_FreeCString(ctx, attr_owned); return r; }
        idx--; c = strtok(NULL, " \t\r\n\f");
    }
    free(val); JS_FreeCString(ctx, attr_owned);
    return JS_NULL;
}
/* DOMTokenList iteration (values/keys/entries/@@iterator/forEach):
 * live over the token list (length/item re-read per step). Polymer-era
 * code does `for (let w of el.classList)` - without @@iterator that is
 * "value is not iterable" (measured on youtube.com ytAction nodepath). */
static JSValue nb_cl_iter_next(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue cl = JS_GetPropertyStr(ctx, this_val, "__nb_cl");
    JSValue iv = JS_GetPropertyStr(ctx, this_val, "__nb_i");
    JSValue mv = JS_GetPropertyStr(ctx, this_val, "__nb_mode");
    int32_t i = 0, mode = 0;
    JS_ToInt32(ctx, &i, iv); JS_ToInt32(ctx, &mode, mv);
    JS_FreeValue(ctx, iv); JS_FreeValue(ctx, mv);
    JSValue lv = JS_IsObject(cl) ? JS_GetPropertyStr(ctx, cl, "length") : JS_UNDEFINED;
    int32_t len = 0; JS_ToInt32(ctx, &len, lv); JS_FreeValue(ctx, lv);
    JSValue res = JS_NewObject(ctx);
    if (!JS_IsObject(cl) || i < 0 || i >= len) {
        JS_SetPropertyStr(ctx, res, "done", JS_NewBool(ctx, 1));
        JS_SetPropertyStr(ctx, res, "value", JS_UNDEFINED);
        JS_FreeValue(ctx, cl);
        return res;
    }
    JS_SetPropertyStr(ctx, this_val, "__nb_i", JS_NewInt32(ctx, i + 1));
    JSValue val;
    if (mode == 1) {
        val = JS_NewInt32(ctx, i);
    } else {
        JSValue ia[1]; ia[0] = JS_NewInt32(ctx, i);
        val = nb_cl_item(ctx, cl, 1, ia);
        JS_FreeValue(ctx, ia[0]);
        if (!JS_IsString(val)) { JS_FreeValue(ctx, val); val = JS_NewString(ctx, ""); }
    }
    if (mode == 2) {
        JSValue pair = JS_NewArray(ctx);
        JS_SetPropertyUint32(ctx, pair, 0, JS_NewInt32(ctx, i));
        JS_SetPropertyUint32(ctx, pair, 1, val);
        val = pair;
    }
    JS_SetPropertyStr(ctx, res, "done", JS_NewBool(ctx, 0));
    JS_SetPropertyStr(ctx, res, "value", val);
    JS_FreeValue(ctx, cl);
    return res;
}
static JSValue nb_cl_iter_self(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    return JS_DupValue(ctx, this_val);
}
static JSValue nb_cl_iter_make(JSContext *ctx, JSValueConst this_val, int mode) {
    JSValue it = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, it, "__nb_cl", JS_DupValue(ctx, this_val));
    JS_SetPropertyStr(ctx, it, "__nb_i", JS_NewInt32(ctx, 0));
    JS_SetPropertyStr(ctx, it, "__nb_mode", JS_NewInt32(ctx, mode));
    JS_SetPropertyStr(ctx, it, "next", JS_NewCFunction(ctx, nb_cl_iter_next, "next", 0));
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue Sym = JS_GetPropertyStr(ctx, g, "Symbol");
    JSValue symIt = JS_GetPropertyStr(ctx, Sym, "iterator");
    if (JS_IsSymbol(symIt)) {
        JSAtom ia = JS_ValueToAtom(ctx, symIt);
        JS_SetProperty(ctx, it, ia, JS_NewCFunction(ctx, nb_cl_iter_self, "[Symbol.iterator]", 0));
        JS_FreeAtom(ctx, ia);
    }
    JS_FreeValue(ctx, symIt); JS_FreeValue(ctx, Sym); JS_FreeValue(ctx, g);
    return it;
}
static JSValue nb_cl_values(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    return nb_cl_iter_make(ctx, this_val, 0);
}
static JSValue nb_cl_keys(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    return nb_cl_iter_make(ctx, this_val, 1);
}
static JSValue nb_cl_entries(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    return nb_cl_iter_make(ctx, this_val, 2);
}
static JSValue nb_cl_forEach(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc < 1 || !JS_IsFunction(ctx, argv[0])) return JS_UNDEFINED;
    JSValue lv = JS_GetPropertyStr(ctx, this_val, "length");
    int32_t len = 0; JS_ToInt32(ctx, &len, lv); JS_FreeValue(ctx, lv);
    for (int32_t i = 0; i < len; i++) {
        JSValue ia[1]; ia[0] = JS_NewInt32(ctx, i);
        JSValue item = nb_cl_item(ctx, this_val, 1, ia);
        JS_FreeValue(ctx, ia[0]);
        if (JS_IsException(item)) { JSValue ex = JS_GetException(ctx); JS_FreeValue(ctx, ex); continue; }
        JSValue cargs[3]; cargs[0] = item; cargs[1] = JS_NewInt32(ctx, i); cargs[2] = JS_DupValue(ctx, this_val);
        JSValue r = JS_Call(ctx, argv[0], argc > 1 ? argv[1] : JS_UNDEFINED, 3, cargs);
        JS_FreeValue(ctx, cargs[1]); JS_FreeValue(ctx, cargs[2]); JS_FreeValue(ctx, item);
        if (JS_IsException(r)) {
            JSValue ex = JS_GetException(ctx); JS_FreeValue(ctx, ex);
            JS_FreeValue(ctx, r);
            break;
        }
        JS_FreeValue(ctx, r);
    }
    return JS_UNDEFINED;
}
static JSValue nb_cl_length(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_NewInt32(ctx, 0);
    char *attr_owned = (char *)nb_cl_attr(ctx, this_val);
    const char *attr = attr_owned ? attr_owned : "class";
    char *val = nb_cl_get_value(n, attr);
    int cnt = 0;
    if (val) {
        char *save = NULL;
        for (char *tok = strtok_r(val, " \t\r\n\f", &save); tok; tok = strtok_r(NULL, " \t\r\n\f", &save)) cnt++;
        free(val);
    }
    JS_FreeCString(ctx, attr_owned);
    return JS_NewInt32(ctx, cnt);
}
static JSValue nb_cl_toString(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    char *attr_owned = (char *)nb_cl_attr(ctx, this_val);
    const char *attr = attr_owned ? attr_owned : "class";
    char *val = nb_cl_get_value(n, attr);
    JSValue r = JS_NewString(ctx, val ? val : "");
    free(val); JS_FreeCString(ctx, attr_owned);
    return r;
}
static JSValue nb_cl_value_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    return nb_cl_toString(ctx, this_val, argc, argv);
}
static JSValue nb_cl_value_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_UNDEFINED;
    char *owned = NULL; const char *v = (argc > 0) ? (owned = JS_ToCString(ctx, argv[0])) : "";
    if (!v) return JS_EXCEPTION;
    char *attr_owned = (char *)nb_cl_attr(ctx, this_val);
    const char *attr = attr_owned ? attr_owned : "class";
    nb_cl_set_value(ctx, n, attr, v);
    JS_FreeCString(ctx, attr_owned); JS_FreeCString(ctx, owned);
    return JS_UNDEFINED;
}
