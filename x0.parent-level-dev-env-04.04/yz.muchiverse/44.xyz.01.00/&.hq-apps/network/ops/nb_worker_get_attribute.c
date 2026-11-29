/* nb_worker_get_attribute.c - getAttribute helper (mechanical extract, single-TU include) */
static JSValue nb_el_getAttribute(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    char *owned = NULL;
    const char *name = (argc > 0) ? (owned = JS_ToCString(ctx, argv[0])) : NULL;
    if (!n || !name) { JS_FreeCString(ctx, owned); return JS_NULL; }
    if (!attrs_has(n, name)) { JS_FreeCString(ctx, owned); return JS_NULL; }
    size_t vlen = 0;
    const char *v = nb_attr_get_len(n, name, &vlen);
    JS_FreeCString(ctx, owned);
    return JS_NewStringLen(ctx, v ? v : "", vlen);
}
