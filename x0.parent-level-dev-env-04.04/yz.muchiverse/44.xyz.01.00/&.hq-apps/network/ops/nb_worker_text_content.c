/* nb_worker_text_content.c - textContent get/set helpers (mechanical extract, single-TU include) */
static JSValue nb_el_textContent_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    /* Node.textContent: for a Document this is null, not the concatenated
     * text of the tree. DocumentFragment (nodeType 11) still concatenates.
     * Comment/PI nodes return their data. */
    if (n && n->tag && (!strcmp(n->tag, "#document") || !strcmp(n->tag, "#doctype"))) return JS_NULL;
    if (n && n->tag && (!strcmp(n->tag, "#comment") || !strcmp(n->tag, "#pi"))) {
        size_t nlen = n->text_len ? n->text_len : (n->text ? strlen(n->text) : 0);
        return JS_NewStringLen(ctx, n->text ? n->text : "", nlen);
    }
    SB b = {0, 0, 0};
    node_text_content(n, &b);
    JSValue r = JS_NewStringLen(ctx, b.s ? b.s : "", b.len);
    free(b.s);
    return r;
}
static JSValue nb_el_textContent_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_UNDEFINED;
    /* Node.textContent: Document and DocumentType are a no-op; a Text node
     * (tag is NULL here) replaces its data; everything else replaces all
     * children with one real Text node, and an empty string adds none.
     * null/undefined become the empty string (nullable DOMString). */
    if (n->tag && (!strcmp(n->tag, "#document") || !strcmp(n->tag, "#doctype"))) return JS_UNDEFINED;
    if (!n->tag || !n->tag[0] || (n->tag && (!strcmp(n->tag, "#comment") || !strcmp(n->tag, "#pi")))) {   /* character-data node replaces its data */
        size_t vlen = 0;
        const char *v = "";
        if (argc > 0 && !JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0])) {
            v = JS_ToCStringLen(ctx, &vlen, argv[0]);
            if (!v) return JS_EXCEPTION;
        }
        /* characterData mutation record (ShadyDOM's flush queue rides on
         * textContent increments of its sentinel text node) */
        char *old_copy = NULL;
        if (n->text) {
            size_t ol = n->text_len ? n->text_len : strlen(n->text);
            old_copy = malloc(ol + 1);
            if (old_copy) { memcpy(old_copy, n->text, ol); old_copy[ol] = 0; }
        }
        free(n->text);
        n->text = (char *)malloc(vlen + 1);
        if (n->text) { memcpy(n->text, v, vlen); n->text[vlen] = 0; n->text_len = vlen; }
        else { n->text_len = 0; }
        if (argc > 0 && !JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0])) JS_FreeCString(ctx, v);
        nb_mutation_notify_characterData(ctx, n, old_copy ? old_copy : "");
        free(old_copy);
        nb_obs_recheck(ctx);
        return JS_UNDEFINED;
    }
    size_t vlen = 0;
    const char *v = "";
    int have_v = 0;
    if (argc > 0 && !JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0])) {
        v = JS_ToCStringLen(ctx, &vlen, argv[0]);
        if (!v) return JS_EXCEPTION;
        have_v = 1;
    }
    /* Removed children survive in the orphan list (clear_children does
     * not free), so the record can report the first removed node; the
     * record model carries a single removed node (WPT textContent MO
     * tests read removedNodes[0] only). */
    NbNode *first_removed = n->first_child;
    clear_children(n);
    free(n->text);
    n->text = NULL;
    n->text_len = 0;
    NbNode *tn = NULL;
    if (vlen > 0) {
        tn = calloc(1, sizeof(*tn));
        if (tn) {
            tn->text = (char *)malloc(vlen + 1);
            if (tn->text) { memcpy(tn->text, v, vlen); tn->text[vlen] = 0; tn->text_len = vlen; }
            /* no orphan_add: local_append does not orphan_remove, so the
             * node would stay orphan-listed while in-tree and teardown
             * would double-free it (worker crash on the NEXT load).
             * push_node registers via node_index on demand. */
            local_append(n, tn);
        }
    }
    if (have_v) JS_FreeCString(ctx, v);
    if (tn || first_removed) nb_mutation_notify_childlist(ctx, n, tn, first_removed, NULL, NULL);
    else nb_obs_recheck(ctx);
    return JS_UNDEFINED;
}
