/* nb_worker_clone.c - cloneNode/nbi_clone helpers (mechanical extract, single-TU include) */
static void ce_upgrade_clone_tree(JSContext *ctx, NbNode *root);
/* Deep/shallow copy. A shallow copy keeps tag/id/class/attrs/text but no
 * children, which is what cloneNode(false) means. The copy is orphan-listed
 * so teardown reclaims it if the page never inserts it. */
static NbNode *nbi_clone(const NbNode *n, int deep) {
    if (!n) return NULL;
    NbNode *c = calloc(1, sizeof(*c));
    if (!c) return NULL;
    if (n->tag)        c->tag        = strdup(n->tag);
    if (n->id)         c->id         = strdup(n->id);
    if (n->cls)        c->cls        = strdup(n->cls);
    if (n->attrs)      { c->attrs = strdup(n->attrs); c->attrs_len = n->attrs_len ? n->attrs_len : strlen(n->attrs); }
    if (n->text) {
        size_t tl = n->text_len ? n->text_len : strlen(n->text);
        c->text = (char *)malloc(tl + 1);
        if (c->text) { memcpy(c->text, n->text, tl); c->text[tl] = 0; c->text_len = tl; }
    }
    if (n->ns)         c->ns         = strdup(n->ns);
    if (n->local_name) c->local_name = strdup(n->local_name);
    if (n->qname)      c->qname      = strdup(n->qname);
    if (n->ns_attrs)   c->ns_attrs   = strdup(n->ns_attrs);
    orphan_add(c);
    if (deep) {
        for (const NbNode *k = n->first_child; k; k = k->next_sibling) {
            NbNode *kc = nbi_clone(k, 1);
            if (!kc) break;
            orphan_remove(kc);        /* it is inside the copy now, not loose */
            local_append(c, kc);
        }
    }
    return c;
}
static JSValue nb_el_cloneNode(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_NULL;
    int deep = (argc > 0) ? JS_ToBool(ctx, argv[0]) : 0;
    NbNode *c = nbi_clone(n, deep);
    if (c) ce_upgrade_clone_tree(ctx, c);   /* clone steps upgrade CEs */
    return c ? push_node(ctx, c) : JS_NULL;
}
