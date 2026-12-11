/* nb_worker_id_class.c - id/className property helpers (mechanical extract, single-TU include) */
static JSValue nb_el_id_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    return JS_NewString(ctx, n && n->id ? n->id : "");
}
static JSValue nb_el_id_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    char *vl = NULL;
    const char *v = (argc > 0 && JS_IsString(argv[0])) ? (vl = JS_ToCString(ctx, argv[0])) : "";
    if (n) {
        char *old_v = n->id ? strdup(n->id) : NULL;
        free(n->id); n->id = strdup(v);
        /* The attribute blob is what innerHTML/outerHTML serialize, so the
         * property must move it too - not just the selector field. */
        size_t na_len=0; char *na = attrs_set(n, "id", v, strlen(v), &na_len);
        free(n->attrs); n->attrs = na; n->attrs_len = na_len;
        nb_mutation_notify_attribute(ctx, n, "id", old_v);
        free(old_v);
    }
    JS_FreeCString(ctx, vl);
    return JS_UNDEFINED;
}
static JSValue nb_el_className_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    return JS_NewString(ctx, n && n->cls ? n->cls : "");
}
static JSValue nb_el_className_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    char *vl = NULL;
    const char *v = (argc > 0 && JS_IsString(argv[0])) ? (vl = JS_ToCString(ctx, argv[0])) : "";
    if (n) {
        char *old_v = n->cls ? strdup(n->cls) : NULL;
        free(n->cls); n->cls = strdup(v);
        size_t na_len=0; char *na = attrs_set(n, "class", v, strlen(v), &na_len);
        free(n->attrs); n->attrs = na; n->attrs_len = na_len;
        nb_mutation_notify_attribute(ctx, n, "class", old_v);
        free(old_v);
    }
    JS_FreeCString(ctx, vl);
    return JS_UNDEFINED;
}

/* HTMLMetaElement reflection (name/content/httpEquiv): testharness reads its
 * timeout setting from <meta name="timeout" content="long"> via .name/.content
 * properties (measured 2026-12-09: both undefined in our DOM, so the long
 * timeout never applied and WPT flex tests harness-timed-out at 10s). */
static JSValue nb_el_meta_attr_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, const char *attr) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    const char *v = n ? nb_attr_get(n, attr) : NULL;
    return JS_NewString(ctx, v ? v : "");
}
static JSValue nb_el_meta_attr_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, const char *attr) {
    NbNode *n = get_this(ctx, this_val);
    char *vl = NULL;
    const char *v = (argc > 0 && JS_IsString(argv[0])) ? (vl = JS_ToCString(ctx, argv[0])) : "";
    if (n) {
        size_t na_len = 0; char *na = attrs_set(n, attr, v, strlen(v), &na_len);
        free(n->attrs); n->attrs = na; n->attrs_len = na_len;
    }
    JS_FreeCString(ctx, vl);
    return JS_UNDEFINED;
}
static JSValue nb_el_meta_name_get(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return nb_el_meta_attr_get(ctx, t, argc, argv, "name"); }
static JSValue nb_el_meta_name_set(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return nb_el_meta_attr_set(ctx, t, argc, argv, "name"); }
static JSValue nb_el_meta_content_get(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return nb_el_meta_attr_get(ctx, t, argc, argv, "content"); }
static JSValue nb_el_meta_content_set(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return nb_el_meta_attr_set(ctx, t, argc, argv, "content"); }
static JSValue nb_el_meta_httpequiv_get(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return nb_el_meta_attr_get(ctx, t, argc, argv, "http-equiv"); }
static JSValue nb_el_meta_httpequiv_set(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return nb_el_meta_attr_set(ctx, t, argc, argv, "http-equiv"); }
