/* nb_worker_insert_adjacent_parse.c - insertAdjacent position parse/error helpers (mechanical extract, single-TU include) */
enum { NB_IA_BEFORE_BEGIN = 0, NB_IA_AFTER_BEGIN = 1, NB_IA_BEFORE_END = 2, NB_IA_AFTER_END = 3 };
static int nb_ia_parse_pos(JSContext *ctx, JSValueConst v) {
    const char *s = JS_ToCString(ctx, v);   /* stringify like the DOM does */
    if (!s) return -2;                      /* exception already pending */
    int r = -1;
    if (!strcasecmp(s, "beforebegin")) r = NB_IA_BEFORE_BEGIN;
    else if (!strcasecmp(s, "afterbegin")) r = NB_IA_AFTER_BEGIN;
    else if (!strcasecmp(s, "beforeend")) r = NB_IA_BEFORE_END;
    else if (!strcasecmp(s, "afterend")) r = NB_IA_AFTER_END;
    JS_FreeCString(ctx, s);
    return r;
}
static JSValue nb_throw_dom_ex(JSContext *ctx, const char *name, int code, const char *msg);
/* True when this_val is the documentElement of a fake (createDocument /
 * createHTMLDocument) document: its NbNode has no parent, but spec-wise
 * its parent is that Document, so beforebegin/afterend must throw
 * HierarchyRequestError rather than return null (WPT insert-adjacent). */
static int nb_ia_is_fake_doc_root(JSContext *ctx, JSValueConst this_val) {
    JSValue od = JS_GetPropertyStr(ctx, this_val, "ownerDocument");
    int r = 0;
    if (JS_IsObject(od)) {
        JSValue g = JS_GetGlobalObject(ctx);
        JSValue gd = JS_GetPropertyStr(ctx, g, "document");
        if (JS_VALUE_GET_PTR(od) != JS_VALUE_GET_PTR(gd)) {
            JSValue de = JS_GetPropertyStr(ctx, od, "documentElement");
            r = JS_IsObject(de) && JS_VALUE_GET_PTR(de) == JS_VALUE_GET_PTR(this_val);
            JS_FreeValue(ctx, de);
        }
        JS_FreeValue(ctx, gd);
        JS_FreeValue(ctx, g);
    }
    JS_FreeValue(ctx, od);
    return r;
}
static JSValue nb_ia_syntax_error(JSContext *ctx) {
    return nb_throw_dom_ex(ctx, "SyntaxError", 12,
        "The position is not beforebegin, afterbegin, beforeend, or afterend");
}
