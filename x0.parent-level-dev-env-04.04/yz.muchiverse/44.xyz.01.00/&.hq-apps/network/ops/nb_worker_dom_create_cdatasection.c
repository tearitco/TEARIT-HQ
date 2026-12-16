/* nb_worker_dom_create_cdatasection.c - document.createCDATASection binding */
static JSValue nb_dom_createCDATASection(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    /* HTML documents throw NotSupportedError */
    JSValue ctype = JS_GetPropertyStr(ctx, this_val, "contentType");
    if (JS_IsString(ctype)) {
        char *ct = JS_ToCString(ctx, ctype);
        if (ct && strcmp(ct, "text/html") == 0) {
            JS_FreeCString(ctx, ct);
            JS_FreeValue(ctx, ctype);
            JSValue glob = JS_GetGlobalObject(ctx);
            JSValue domex = JS_GetPropertyStr(ctx, glob, "DOMException");
            JSValue er;
            if (JS_IsFunction(ctx, domex)) {
                JSValue a[2] = { JS_NewString(ctx, "NotSupportedError"), JS_NewString(ctx, "NotSupportedError") };
                er = JS_CallConstructor(ctx, domex, 2, a);
                JS_FreeValue(ctx, a[0]); JS_FreeValue(ctx, a[1]);
                if (JS_IsException(er)) { JS_FreeValue(ctx, er); er = JS_UNDEFINED; }
            } else er = JS_UNDEFINED;
            JS_FreeValue(ctx, domex); JS_FreeValue(ctx, glob);
            if (JS_IsUndefined(er)) { er = JS_NewError(ctx); JS_SetPropertyStr(ctx, er, "name", JS_NewString(ctx, "NotSupportedError")); }
            return JS_Throw(ctx, er);
        }
        JS_FreeCString(ctx, ct);
    }
    JS_FreeValue(ctx, ctype);
    size_t vlen = 0;
    const char *v = "";
    int have_v = 0;
    if (argc > 0) { v = JS_ToCStringLen(ctx, &vlen, argv[0]); if (!v) return JS_EXCEPTION; have_v = 1; }
    NbNode *n = calloc(1, sizeof(*n));
    if (!n) { if (have_v) JS_FreeCString(ctx, v); return JS_ThrowOutOfMemory(ctx); }
    n->tag = strdup("#cdata-section");
    n->text = (char *)malloc(vlen + 1);
    if (n->text) { memcpy(n->text, v ? v : "", vlen); n->text[vlen] = 0; n->text_len = vlen; }
    orphan_add(n);
    if (have_v) JS_FreeCString(ctx, v);
    JSValue w = push_node(ctx, n);
    nb_set_owner_if_doc(ctx, w, this_val);
    return w;
}
