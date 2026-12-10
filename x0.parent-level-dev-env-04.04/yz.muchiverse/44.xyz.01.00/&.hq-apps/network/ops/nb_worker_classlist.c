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
