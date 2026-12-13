/* nb_worker_children_nodes.c - children/childNodes getters (mechanical extract, single-TU include) */
static NbNode *nb_childnodes_root(JSContext *ctx, JSValueConst v);
static void collect_children_into(JSContext *ctx, NbNode *n, JSValue arr, int *i) {
    if (!n) return;
    for (const NbNode *c = n->first_child; c; c = c->next_sibling) {
        if (!c->tag || !c->tag[0] || c->tag[0] == '#') continue;   /* elements only (no doctype/text/comment) */
        JS_DefinePropertyValueUint32(ctx, arr, (uint32_t)(*i)++, push_node(ctx, (NbNode *)c),
            JS_PROP_HAS_VALUE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        nb_list_add_named(ctx, arr, (NbNode *)c);
    }
}
static JSValue nb_live_refresh_children(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue rv = JS_GetPropertyStr(ctx, this_val, "__nb_live_root");
    NbNode *root = JS_IsObject(rv) ? get_node(ctx, rv) : NULL;
    if (!root && JS_IsObject(rv)) root = nb_childnodes_root(ctx, rv);
    JS_FreeValue(ctx, rv);
    JSValue oldlv = JS_GetPropertyStr(ctx, this_val, "length");
    uint32_t oldlen = 0; JS_ToUint32(ctx, &oldlen, oldlv); JS_FreeValue(ctx, oldlv);
    for (uint32_t k = 0; k < oldlen; k++) { JSAtom ak = JS_NewAtomUInt32(ctx, k); JS_DeleteProperty(ctx, this_val, ak, 0); JS_FreeAtom(ctx, ak); }
    int i = 0;
    if (root) collect_children_into(ctx, root, (JSValue)this_val, &i);
    nb_list_set_length(ctx, (JSValue)this_val, (uint32_t)i);
    nb_hc_add_named_props(ctx, (JSValue)this_val);
    return JS_UNDEFINED;
}
static JSValue nb_make_live_children(JSContext *ctx, JSValue arr, JSValueConst root_val) {
    JS_SetPropertyStr(ctx, arr, "__nb_live_root", JS_DupValue(ctx, root_val));
    JS_SetPropertyStr(ctx, arr, "__nb_live_refresh", JS_NewCFunction(ctx, nb_live_refresh_children, "__nb_live_refresh", 0));
    return nb_live_wrap_proxy(ctx, arr);
}
static JSValue nb_el_children(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) n = nb_childnodes_root(ctx, this_val);   /* ParentNode on Document */
    JSValue arr = JS_NewObject(ctx);
    int i = 0;
    if (n) collect_children_into(ctx, n, arr, &i);
    nb_list_set_length(ctx, arr, (uint32_t)i);
    nb_list_proto(ctx, arr, "HTMLCollection");
    arr = nb_make_live_children(ctx, arr, this_val);
    return arr;
}
/* childNodes collection: ALL children incl. text/comment (unlike
 * children, which skips non-elements). */
static void collect_childnodes_into(JSContext *ctx, NbNode *n, JSValue arr, int *i) {
    if (!n) return;
    for (const NbNode *c = n->first_child; c; c = c->next_sibling) {
        if (!c->tag && !c->text) continue;
        JS_DefinePropertyValueUint32(ctx, arr, (uint32_t)(*i)++, push_node(ctx, (NbNode *)c),
            JS_PROP_HAS_VALUE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        nb_list_add_named(ctx, arr, (NbNode *)c);
    }
}
/* document.styleSheets (2026-12-12): Google's late-css loader reads
 * b.styleSheets.length before/after inserting a <style> and died on
 * undefined, taking its service registry with it. Fresh snapshot per
 * access (re-reads see appended sheets; held references do not update
 * - accepted v1). Fake documents (own childNodes array) get an empty
 * list rather than the live tree's. */
static void nb_collect_sheets(JSContext *ctx, NbNode *n, JSValue list, int *idx) {
    if (!n) return;
    if (n->tag && n->tag[0] != '#') {
        int is_style = !strcasecmp(n->tag, "style");
        int is_link = 0;
        if (!strcasecmp(n->tag, "link")) {
            const char *rel = nb_attr_get(n, "rel");
            if (rel) {
                char rb[256]; snprintf(rb, sizeof(rb), "%s", rel);
                for (char *q = rb; *q; q++) *q = (char)tolower((unsigned char)*q);
                is_link = strstr(rb, "stylesheet") != NULL;
            }
        }
        if (is_style || is_link) {
            JSValue sh = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, sh, "ownerNode", push_node(ctx, n));
            const char *href = is_link ? nb_attr_get(n, "href") : NULL;
            JS_SetPropertyStr(ctx, sh, "href", href ? JS_NewString(ctx, href) : JS_NULL);
            JS_SetPropertyStr(ctx, sh, "type", JS_NewString(ctx, "text/css"));
            JS_SetPropertyStr(ctx, sh, "disabled", JS_NewBool(ctx, 0));
            const char *media = nb_attr_get(n, "media");
            JS_SetPropertyStr(ctx, sh, "media", JS_NewString(ctx, media ? media : ""));
            const char *title = nb_attr_get(n, "title");
            JS_SetPropertyStr(ctx, sh, "title", JS_NewString(ctx, title ? title : ""));
            JS_SetPropertyStr(ctx, sh, "parentStyleSheet", JS_NULL);
            JSValue rules = JS_NewArray(ctx);
            JS_SetPropertyStr(ctx, rules, "length", JS_NewInt32(ctx, 0));
            JS_SetPropertyStr(ctx, rules, "item", JS_NewCFunction(ctx, nb_comp_item, "item", 1));
            /* JS_SetProperty* consumes the value reference: dup for the
             * second property BEFORE handing over the original. */
            JS_SetPropertyStr(ctx, sh, "rules", JS_DupValue(ctx, rules));
            JS_SetPropertyStr(ctx, sh, "cssRules", rules);
            JS_SetPropertyUint32(ctx, list, (uint32_t)(*idx)++, sh);
        }
    }
    for (NbNode *c = n->first_child; c; c = c->next_sibling)
        nb_collect_sheets(ctx, c, list, idx);
}
static JSValue nb_doc_styleSheets(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue list = JS_NewArray(ctx);
    JSAtom cn = JS_NewAtom(ctx, "childNodes");
    JSPropertyDescriptor desc;
    int has_own = JS_GetOwnProperty(ctx, &desc, this_val, cn) > 0;
    if (has_own) { JS_FreeValue(ctx, desc.value); JS_FreeValue(ctx, desc.getter); JS_FreeValue(ctx, desc.setter); }
    JS_FreeAtom(ctx, cn);
    if (!has_own) {
        NbNode *root = nb_childnodes_root(ctx, this_val);
        int idx = 0;
        if (root) nb_collect_sheets(ctx, root, list, &idx);
        JS_SetPropertyStr(ctx, list, "length", JS_NewInt32(ctx, idx));
    } else {
        JS_SetPropertyStr(ctx, list, "length", JS_NewInt32(ctx, 0));
    }
    JS_SetPropertyStr(ctx, list, "item", JS_NewCFunction(ctx, nb_comp_item, "item", 1));
    return list;
}
/* document.fonts (2026-12-13): was entirely undefined; pages that
 * await document.fonts.ready before rendering stall forever (found
 * on accounts.google.com post-RPC transition). Minimal FontFaceSet:
 * ready = already-resolved Promise, status "loaded", check() true,
 * load() resolves [], empty iterators. No @font-face loading model
 * behind it (faces are not tracked) - shape-correct stub. */
static JSValue nb_fonts_resolved(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    JSValue funcs[2];
    JSValue p = JS_NewPromiseCapability(ctx, funcs);
    if (JS_IsException(p)) return p;
    JSValue r = JS_Call(ctx, funcs[0], JS_UNDEFINED, 0, NULL);
    JS_FreeValue(ctx, r);
    JS_FreeValue(ctx, funcs[0]);
    JS_FreeValue(ctx, funcs[1]);
    return p;
}
static JSValue nb_fonts_iter_next(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue d = JS_GetPropertyStr(ctx, this_val, "_doneResult");
    if (JS_IsObject(d)) return d;
    JS_FreeValue(ctx, d);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "done", JS_NewBool(ctx, 1));
    JS_SetPropertyStr(ctx, o, "value", JS_UNDEFINED);
    return o;
}
static JSValue nb_fonts_self2(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)ctx; (void)argc; (void)argv;
    return JS_DupValue(ctx, this_val);
}
static JSValue nb_fonts_empty_iter(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    JSValue o = JS_NewObject(ctx);
    JSValue done = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, done, "done", JS_NewBool(ctx, 1));
    JS_SetPropertyStr(ctx, done, "value", JS_UNDEFINED);
    JS_SetPropertyStr(ctx, o, "_doneResult", done);
    JS_SetPropertyStr(ctx, o, "next", JS_NewCFunction(ctx, nb_fonts_iter_next, "next", 0));
    /* [Symbol.iterator]() returns this (recipe from install_dom_tail) */
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue Sym = JS_GetPropertyStr(ctx, g, "Symbol");
    JSValue symIt = JS_GetPropertyStr(ctx, Sym, "iterator");
    if (JS_IsSymbol(symIt)) {
        JSAtom ia = JS_ValueToAtom(ctx, symIt);
        JS_SetProperty(ctx, o, ia, JS_NewCFunction(ctx, nb_fonts_self2, "[Symbol.iterator]", 0));
        JS_FreeAtom(ctx, ia);
    }
    JS_FreeValue(ctx, symIt);
    JS_FreeValue(ctx, Sym);
    JS_FreeValue(ctx, g);
    return o;
}
static JSValue nb_fonts_check(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)ctx; (void)this_val; (void)argc; (void)argv;
    return JS_NewBool(ctx, 1);
}
static JSValue nb_fonts_self(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)ctx; (void)argc; (void)argv;
    return JS_DupValue(ctx, this_val);
}
static JSValue nb_fonts_false(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)ctx; (void)this_val; (void)argc; (void)argv;
    return JS_NewBool(ctx, 0);
}
static JSValue nb_fonts_noop(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)ctx; (void)this_val; (void)argc; (void)argv;
    return JS_UNDEFINED;
}
static JSValue nb_doc_fonts(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue hit = JS_GetPropertyStr(ctx, this_val, "__nb_fonts");
    if (JS_IsObject(hit)) return hit;
    JS_FreeValue(ctx, hit);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "ready", nb_fonts_resolved(ctx, JS_UNDEFINED, 0, NULL));
    JS_SetPropertyStr(ctx, o, "status", JS_NewString(ctx, "loaded"));
    JS_SetPropertyStr(ctx, o, "size", JS_NewInt32(ctx, 0));
    JS_SetPropertyStr(ctx, o, "check", JS_NewCFunction(ctx, nb_fonts_check, "check", 1));
    JS_SetPropertyStr(ctx, o, "load", JS_NewCFunction(ctx, nb_fonts_resolved, "load", 2));
    JS_SetPropertyStr(ctx, o, "add", JS_NewCFunction(ctx, nb_fonts_self, "add", 1));
    JS_SetPropertyStr(ctx, o, "delete", JS_NewCFunction(ctx, nb_fonts_false, "delete", 1));
    JS_SetPropertyStr(ctx, o, "clear", JS_NewCFunction(ctx, nb_fonts_noop, "clear", 0));
    JS_SetPropertyStr(ctx, o, "has", JS_NewCFunction(ctx, nb_fonts_false, "has", 1));
    JS_SetPropertyStr(ctx, o, "forEach", JS_NewCFunction(ctx, nb_fonts_noop, "forEach", 1));
    JS_SetPropertyStr(ctx, o, "entries", JS_NewCFunction(ctx, nb_fonts_empty_iter, "entries", 0));
    JS_SetPropertyStr(ctx, o, "keys", JS_NewCFunction(ctx, nb_fonts_empty_iter, "keys", 0));
    JS_SetPropertyStr(ctx, o, "values", JS_NewCFunction(ctx, nb_fonts_empty_iter, "values", 0));
    {   /* FontFaceSet is itself iterable (empty) */
        JSValue g = JS_GetGlobalObject(ctx);
        JSValue Sym = JS_GetPropertyStr(ctx, g, "Symbol");
        JSValue symIt = JS_GetPropertyStr(ctx, Sym, "iterator");
        if (JS_IsSymbol(symIt)) {
            JSAtom ia = JS_ValueToAtom(ctx, symIt);
            JS_SetProperty(ctx, o, ia, JS_NewCFunction(ctx, nb_fonts_empty_iter, "[Symbol.iterator]", 0));
            JS_FreeAtom(ctx, ia);
        }
        JS_FreeValue(ctx, symIt);
        JS_FreeValue(ctx, Sym);
        JS_FreeValue(ctx, g);
    }
    JS_SetPropertyStr(ctx, this_val, "__nb_fonts", JS_DupValue(ctx, o));
    return o;
}
/* Resolve a childNodes receiver to its NbNode. The live document
 * object is a prelude plain object without NODEKEY: nodeType 9 maps
 * to the parsed tree root. */
static NbNode *nb_childnodes_root(JSContext *ctx, JSValueConst v) {
    NbNode *n = JS_IsObject(v) ? get_node(ctx, v) : NULL;
    if (!n && JS_IsObject(v)) {
        JSValue nt = JS_GetPropertyStr(ctx, v, "nodeType");
        int32_t t = 0;
        JS_ToInt32(ctx, &t, nt);
        JS_FreeValue(ctx, nt);
        if (t == 9) n = g_dom_root;
    }
    return n;
}
static JSValue nb_live_refresh_childnodes(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue rv = JS_GetPropertyStr(ctx, this_val, "__nb_live_root");
    NbNode *root = JS_IsObject(rv) ? nb_childnodes_root(ctx, rv) : NULL;
    JS_FreeValue(ctx, rv);
    JSValue oldlv = JS_GetPropertyStr(ctx, this_val, "length");
    uint32_t oldlen = 0; JS_ToUint32(ctx, &oldlen, oldlv); JS_FreeValue(ctx, oldlv);
    for (uint32_t k = 0; k < oldlen; k++) { JSAtom ak = JS_NewAtomUInt32(ctx, k); JS_DeleteProperty(ctx, this_val, ak, 0); JS_FreeAtom(ctx, ak); }
    int i = 0;
    if (root) collect_childnodes_into(ctx, root, (JSValue)this_val, &i);
    nb_list_set_length(ctx, (JSValue)this_val, (uint32_t)i);
    nb_hc_add_named_props(ctx, (JSValue)this_val);
    return JS_UNDEFINED;
}
/* Spec: Node.childNodes is a CACHED live NodeList - identity stable
 * (el.childNodes === el.childNodes) and reflecting later mutations.
 * Cache the live proxy on the wrapper (WPT Node-childNodes). */
static JSValue nb_el_childNodes(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue cached = JS_GetPropertyStr(ctx, this_val, "__nb_childNodes_cache");
    if (JS_IsObject(cached)) return cached;
    JS_FreeValue(ctx, cached);
    NbNode *n = nb_childnodes_root(ctx, this_val);
    JSValue arr = JS_NewArray(ctx);
    int i = 0;
    if (n) collect_childnodes_into(ctx, n, arr, &i);
    nb_list_set_length(ctx, arr, (uint32_t)i);
    nb_list_proto(ctx, arr, "NodeList");
    JS_SetPropertyStr(ctx, arr, "__nb_live_root", JS_DupValue(ctx, this_val));
    JS_SetPropertyStr(ctx, arr, "__nb_live_refresh", JS_NewCFunction(ctx, nb_live_refresh_childnodes, "__nb_live_refresh", 0));
    arr = nb_live_wrap_proxy(ctx, arr);
    JS_SetPropertyStr(ctx, this_val, "__nb_childNodes_cache", JS_DupValue(ctx, arr));
    return arr;
}
