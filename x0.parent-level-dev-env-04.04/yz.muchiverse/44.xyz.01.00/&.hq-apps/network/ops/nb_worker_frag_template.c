/* nb_worker_frag_template.c - template content fragment helper (mechanical extract, single-TU include) */
/* <template>.innerHTML / appendChild land in template.content, which is a
 * C-backed #document-fragment wrapper (overrides the prelude's inert JS
 * docfrag so stamping can read firstChild/cloneNode/querySelector). */
static NbNode *nb_template_content_frag(JSContext *ctx, JSValue el, NbNode *n) {
    if (!n || !n->tag || strcmp(n->tag, "template") != 0) return NULL;
    JSValue ex = JS_GetPropertyStr(ctx, el, "content");
    NbNode *frag = JS_IsObject(ex) ? get_node(ctx, ex) : NULL;
    if (!frag) {
        frag = calloc(1, sizeof(*frag));
        if (frag) {
            frag->tag = strdup("#document-fragment");
            orphan_add(frag);
            /* The parser put the template's children under the template
             * element; spec-wise they live in this content fragment and
             * template.childNodes is empty. Move them over on creation
             * (WPT DocumentFragment-getElementById template test). */
            if (n->first_child) {
                for (NbNode *c = n->first_child; c; c = c->next_sibling)
                    c->parent = frag;
                frag->first_child = n->first_child;
                frag->last_child = n->last_child;
                n->first_child = n->last_child = NULL;
            }
            JSValue w = make_fragment_wrapper(ctx, frag, "#document-fragment");
            if (JS_IsObject(w)) JS_SetPropertyStr(ctx, el, "content", w);
        }
    }
    JS_FreeValue(ctx, ex);
    return frag;
}