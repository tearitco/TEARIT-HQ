/* nb_worker_node_is_connected.c - Node isConnected helper (mechanical extract, single-TU include) */
static JSValue nb_node_isConnected(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    if (!n) {
        JSValue gdoc = nb_global_document(ctx);
        int is_live = JS_IsObject(gdoc) && JS_VALUE_GET_PTR(gdoc) == JS_VALUE_GET_PTR(this_val);
        JS_FreeValue(ctx, gdoc);
        return JS_NewBool(ctx, is_live);
    }
    /* Shadow-including root: climb parents, hopping shadow-root -> host,
     * until the tree top; connected iff that top is the Document. */
    const NbNode *cur = n;
    for (int hops = 0; hops < 64 && cur; hops++) {
        const NbNode *root = nb_top_root(cur);
        if (!root || !root->tag) return JS_NewBool(ctx, 0);
        if (!strcmp(root->tag, "#document")) return JS_NewBool(ctx, 1);
        if (!strcmp(root->tag, "#shadow-root") && root->host) { cur = root->host; continue; }
        return JS_NewBool(ctx, 0);
    }
    return JS_NewBool(ctx, 0);
}
