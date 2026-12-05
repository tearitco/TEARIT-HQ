/* nb_worker_dom_create_comment.c - document.createComment binding (mechanical extract, single-TU include) */
static JSValue nb_dom_createComment(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    size_t vlen = 0;
    const char *v = "";
    int have_v = 0;
    if (argc > 0) {
        v = JS_ToCStringLen(ctx, &vlen, argv[0]);
        if (!v) return JS_EXCEPTION;
        have_v = 1;
    }
    NbNode *n = calloc(1, sizeof(*n));
    if (!n) { if (have_v) JS_FreeCString(ctx, v); return JS_ThrowOutOfMemory(ctx); }
    n->tag = strdup("#comment");
    n->text = (char *)malloc(vlen + 1);
    if (n->text) { memcpy(n->text, v ? v : "", vlen); n->text[vlen] = 0; n->text_len = vlen; }
    orphan_add(n);
    if (have_v) JS_FreeCString(ctx, v);
    JSValue w = push_node(ctx, n);
    nb_set_owner_if_doc(ctx, w, this_val);
    return w;
}
