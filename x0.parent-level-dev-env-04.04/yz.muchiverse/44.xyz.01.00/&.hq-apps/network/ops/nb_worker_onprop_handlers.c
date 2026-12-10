/* nb_worker_onprop_handlers.c - on-* property handler helpers and bindings (mechanical extract, single-TU include) */
/* ---- on-* handlers: el.onclick = fn (C-side registry, per kind+node+type).
 * The wrapper objects carry a generic accessor per key; magic identifies the
 * ONPROPS key (native signature gains `int magic`). */
static int onprop_find(int kind, NbNode *n, const char *type) {
    for (int i = 0; i < g_onprop_count; i++) {
        if (!g_onprop[i].active) continue;
        if (g_onprop[i].kind != kind || g_onprop[i].node != n) continue;
        if (strcmp(g_onprop[i].type, type)) continue;
        return i;
    }
    return -1;
}
static const char *onprop_type_from_magic(int magic) {
    if (magic < 0 || !ONPROPS[magic]) return NULL;
    return ONPROPS[magic];
}
static int onprop_set_core(JSContext *ctx, int kind, NbNode *n, int magic, JSValueConst cb) {
    const char *type = onprop_type_from_magic(magic);
    if (!type || !JS_IsFunction(ctx, cb)) return 0;
    int i = onprop_find(kind, n, type);
    if (i < 0) {
        if (g_onprop_count >= MAX_ONPROPS) return 0;
        i = g_onprop_count++;
        g_onprop[i].kind = kind; g_onprop[i].node = n;
        snprintf(g_onprop[i].type, sizeof(g_onprop[i].type), "%s", type);
        g_onprop[i].cb = JS_DupValue(ctx, cb);
    } else {
        JS_FreeValue(ctx, g_onprop[i].cb);
        g_onprop[i].cb = JS_DupValue(ctx, cb);
    }
    g_onprop[i].active = 1;
    g_onprop[i].slot = i;
    return 0;
}
static JSValue nb_el_onprop_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, int magic) {
    onprop_set_core(ctx, EVT_NODE, get_this(ctx, this_val), magic, argc > 0 ? argv[0] : JS_UNDEFINED);
    return JS_UNDEFINED;
}
static JSValue nb_doc_onprop_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, int magic) {
    onprop_set_core(ctx, EVT_DOC, NULL, magic, argc > 0 ? argv[0] : JS_UNDEFINED);
    return JS_UNDEFINED;
}
static JSValue nb_win_onprop_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, int magic) {
    onprop_set_core(ctx, EVT_WIN, NULL, magic, argc > 0 ? argv[0] : JS_UNDEFINED);
    return JS_UNDEFINED;
}
static JSValue nb_onprop_get_core(JSContext *ctx, int kind, NbNode *n, int magic) {
    const char *type = onprop_type_from_magic(magic);
    if (!type) return JS_UNDEFINED;
    int i = onprop_find(kind, n, type);
    if (i < 0 || !g_onprop[i].active) return JS_UNDEFINED;
    return JS_DupValue(ctx, g_onprop[i].cb);
}
static JSValue nb_el_onprop_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, int magic) {
    return nb_onprop_get_core(ctx, EVT_NODE, get_this(ctx, this_val), magic);
}
static JSValue nb_doc_onprop_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, int magic) {
    return nb_onprop_get_core(ctx, EVT_DOC, NULL, magic);
}
static JSValue nb_win_onprop_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, int magic) {
    return nb_onprop_get_core(ctx, EVT_WIN, NULL, magic);
}
/* ---- inline on* attributes (2026-12-09): <body onload="...">, onclick="..."
 * were stored as plain attributes and never compiled, so e.g. WPT flex tests
 * (body onload="checkLayout(...)") registered zero tests and harness-timed-out.
 * Lazily compile an element's on<type> attribute into the onprop registry on
 * first dispatch to it (idempotent via onprop_find). Body onload/onunload
 * forward to window, per HTML. Scope is deliberately plain function(event):
 * no `with(element)` scope chain (documented limitation). */
static void nb_inline_on_register(JSContext *ctx, NbNode *n) {
    if (!n || !n->tag) return;
    for (int i = 0; ONPROPS[i]; i++) {
        const char *type = ONPROPS[i];
        int kind = EVT_NODE; NbNode *target = n;
        if (!strcasecmp(n->tag, "body") && (!strcmp(type, "load") || !strcmp(type, "unload"))) {
            kind = EVT_WIN; target = NULL;
        }
        if (onprop_find(kind, target, type) >= 0) continue;
        char aname[64];
        snprintf(aname, sizeof(aname), "on%s", type);
        size_t vlen = 0;
        const char *v = nb_attr_get_len(n, aname, &vlen);
        if (!v || !vlen) continue;
        const char *pre = "(function(event){";
        const char *post = "\n})";
        size_t prelen = strlen(pre), postlen = strlen(post);
        char *src = malloc(prelen + vlen + postlen + 1);
        if (!src) continue;
        memcpy(src, pre, prelen);
        memcpy(src + prelen, v, vlen);
        memcpy(src + prelen + vlen, post, postlen + 1);
        JSValue fn = JS_Eval(ctx, src, prelen + vlen + postlen, aname, JS_EVAL_TYPE_GLOBAL);
        free(src);
        if (JS_IsException(fn)) { JS_FreeValue(ctx, JS_GetException(ctx)); continue; }
        onprop_set_core(ctx, kind, target, i, fn);
        JS_FreeValue(ctx, fn);
    }
}
static void nb_inline_on_register_body(JSContext *ctx) {
    NbNode *b = g_dom_root ? find_tag_first(g_dom_root, "body") : NULL;
    if (b) nb_inline_on_register(ctx, b);
}
