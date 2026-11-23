/* nb_worker_text_data.c - text data get/set helpers (mechanical extract, single-TU include) */
static JSValue nb_text_data_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    if (!n || !n->text) return JS_NewString(ctx, "");
    size_t nlen = n->text_len ? n->text_len : strlen(n->text);
    return JS_NewStringLen(ctx, n->text, nlen);
}
static JSValue nb_text_data_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_UNDEFINED;
    size_t vlen = 0;
    const char *v = "";
    int have_v = 0;
    if (argc > 0 && !JS_IsNull(argv[0])) {
        /* [LegacyNullToEmptyString] DOMString: null -> "", undefined -> "undefined" */
        v = JS_ToCStringLen(ctx, &vlen, argv[0]);
        if (!v) return JS_EXCEPTION;
        have_v = 1;
    }
    size_t old_len = n->text_len ? n->text_len : (n->text ? strlen(n->text) : 0);
    char *old = (char *)malloc(old_len + 1);
    if (old) { if (n->text) memcpy(old, n->text, old_len); old[old_len] = 0; }
    free(n->text);
    n->text = (char *)malloc(vlen + 1);
    if (n->text) { memcpy(n->text, v ? v : "", vlen); n->text[vlen] = 0; n->text_len = vlen; }
    else n->text_len = 0;
    if (have_v) JS_FreeCString(ctx, v);
    nb_mutation_notify_characterData(ctx, n, old ? old : "");
    free(old);
    nb_obs_recheck(ctx);
    return JS_UNDEFINED;
}
