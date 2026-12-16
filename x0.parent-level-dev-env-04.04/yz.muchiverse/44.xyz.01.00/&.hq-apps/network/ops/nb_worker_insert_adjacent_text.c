/* nb_worker_insert_adjacent_text.c - Element.insertAdjacentText (mechanical extract, single-TU include) */
static int nbi_validate(JSContext *ctx, NbNode *into, NbNode *n, int mode);
static JSValue nb_el_insertAdjacentText(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    int pos = (argc > 0) ? nb_ia_parse_pos(ctx, argv[0]) : -1;
    if (pos == -2) return JS_EXCEPTION;
    if (pos < 0) return nb_ia_syntax_error(ctx);
    if (!n) return JS_UNDEFINED;
    NbNode *parent = NULL, *ref = NULL;
    if (!nb_ia_place(n, pos, &parent, &ref)) {
        if (nb_ia_is_fake_doc_root(ctx, this_val))
            return nb_throw_dom_ex(ctx, "HierarchyRequestError", 3,
                "insertAdjacentText: cannot insert before/after the document element");
        return JS_UNDEFINED;   /* no parent: spec returns */
    }
    char *text = (argc > 1) ? JS_ToCString(ctx, argv[1]) : NULL;
    if (!text) return JS_EXCEPTION;
    NbNode *t = calloc(1, sizeof(*t));
    if (t) {
        t->text = strdup(text); t->text_len = t->text ? strlen(t->text) : 0;
        orphan_add(t);
        if (nbi_validate(ctx, parent, t, 0 /*NBI_APPEND*/) < 0) {
            orphan_remove(t); free(t->text); free(t);
            JS_FreeCString(ctx, text);
            return JS_EXCEPTION;
        }
        nb_ia_attach(ctx, parent, ref, t);
    }
    JS_FreeCString(ctx, text);
    return JS_UNDEFINED;
}
