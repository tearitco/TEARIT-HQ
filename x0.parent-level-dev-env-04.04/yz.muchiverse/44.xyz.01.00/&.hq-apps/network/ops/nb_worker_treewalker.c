/* nb_worker_treewalker.c - TreeWalker/NodeFilter helpers (mechanical extract, single-TU include) */
/* ---- TreeWalker / NodeFilter (row-31): webcomponents-lite.js builds two
 * walkers at module init (`M=document.createTreeWalker(document,
 * NodeFilter.SHOW_ALL,null,!1)`, `N=...SHOW_ELEMENT...`) and its ShadyDOM
 * layer drives Node.prototype accessors through them (M.currentNode=this;
 * M.parentNode()/firstChild()/...). Implemented against the real C tree. */
#define WALK_CUR  "__nbw_cur"
#define WALK_SHOW "__nbw_show"
#define WALK_FILT "__nbw_filt"

/* returns FILTER_ACCEPT(1), FILTER_REJECT(2), FILTER_SKIP(3), or -1 on JS exception */
static int walker_accept(JSContext *ctx, JSValueConst walker, NbNode *n) {
    if (!n) return 2;
    JSValue sv = JS_GetPropertyStr(ctx, walker, WALK_SHOW);
    uint32_t show = 0xFFFFFFFFu;
    if (JS_IsNumber(sv)) { uint32_t v = 0xFFFFFFFFu; JS_ToUint32(ctx, &v, sv); show = v; }
    JS_FreeValue(ctx, sv);
    int nt = 1;
    if (!n->tag || !n->tag[0]) nt = 3;
    else if (strcmp(n->tag, "#text") == 0) nt = 3;
    else if (strcmp(n->tag, "#comment") == 0) nt = 8;
    else if (strcmp(n->tag, "#document") == 0) nt = 9;
    else if (strcmp(n->tag, "#document-fragment") == 0) nt = 11;
    else if (strcmp(n->tag, "#doctype") == 0) nt = 10;
    else if (n->tag[0] == '?' || strncmp(n->tag, "#processing-instruction", 23) == 0) nt = 7;
    uint32_t bit = 0;
    switch (nt) {
        case 1: bit = 1u; break;        /* SHOW_ELEMENT */
        case 3: bit = 4u; break;        /* SHOW_TEXT */
        case 7: bit = 64u; break;       /* SHOW_PROCESSING_INSTRUCTION */
        case 8: bit = 128u; break;      /* SHOW_COMMENT */
        case 9: bit = 256u; break;      /* SHOW_DOCUMENT */
        case 10: bit = 512u; break;     /* SHOW_DOCUMENT_TYPE */
        case 11: bit = 1024u; break;    /* SHOW_DOCUMENT_FRAGMENT */
    }
    if (!(show & bit)) return 3; /* FILTER_SKIP */
    JSValue f = JS_GetPropertyStr(ctx, walker, WALK_FILT);
    if (JS_IsNull(f) || JS_IsUndefined(f)) { JS_FreeValue(ctx, f); return 1; }
    JSValue node = push_node(ctx, n);
    JSValue r = JS_UNDEFINED;
    if (JS_IsFunction(ctx, f)) {
        r = JS_Call(ctx, f, walker, 1, (JSValueConst *)&node);
    } else if (JS_IsObject(f)) {
        JSValue fn = JS_GetPropertyStr(ctx, f, "acceptNode");
        if (JS_IsException(fn)) {
            JS_FreeValue(ctx, fn);
            JS_FreeValue(ctx, node);
            JS_FreeValue(ctx, f);
            return -1;
        }
        if (!JS_IsFunction(ctx, fn)) {
            JS_FreeValue(ctx, fn);
            JS_FreeValue(ctx, node);
            JS_FreeValue(ctx, f);
            return JS_ThrowTypeError(ctx, "NodeFilter.acceptNode is not a function"), -1;
        }
        r = JS_Call(ctx, fn, f, 1, (JSValueConst *)&node);
        JS_FreeValue(ctx, fn);
    } else {
        JS_FreeValue(ctx, node);
        JS_FreeValue(ctx, f);
        return 1;
    }
    JS_FreeValue(ctx, node);
    JS_FreeValue(ctx, f);
    if (JS_IsException(r)) { JS_FreeValue(ctx, r); return -1; }
    uint32_t rv = 1;
    JS_ToUint32(ctx, &rv, r);
    JS_FreeValue(ctx, r);
    if (rv == 2 || rv == 3) return (int)rv;
    return 1;
}
static NbNode *walker_cur(JSContext *ctx, JSValueConst walker) {
    JSValue c = JS_GetPropertyStr(ctx, walker, WALK_CUR);
    NbNode *n = get_node(ctx, c);
    JS_FreeValue(ctx, c);
    return n;
}
static NbNode *walker_root(JSContext *ctx, JSValueConst walker) {
    JSValue r = JS_GetPropertyStr(ctx, walker, "root");
    NbNode *n = get_node(ctx, r);
    JS_FreeValue(ctx, r);
    return n;
}
static void walker_set_cur(JSContext *ctx, JSValueConst walker, NbNode *n) {
    JSValue w = push_node(ctx, n);
    JS_SetPropertyStr(ctx, walker, WALK_CUR, JS_DupValue(ctx, w));
    JS_SetPropertyStr(ctx, walker, "currentNode", w);
}
static NbNode *prev_sib(NbNode *n) {
    if (!n || !n->parent) return NULL;
    NbNode *p = n->parent->first_child;
    if (p == n) return NULL;
    while (p && p->next_sibling != n) p = p->next_sibling;
    return p;
}
static JSValue nb_walker_next(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *root = walker_root(ctx, this_val);
    NbNode *n = walker_cur(ctx, this_val);
    if (!root || !n) return JS_NULL;
    int result = 1; /* FILTER_ACCEPT */
    for (;;) {
        while (result != 2 && n->first_child) { /* not REJECT */
            n = n->first_child;
            result = walker_accept(ctx, this_val, n);
            if (result < 0) return JS_EXCEPTION;
            if (result == 1) { walker_set_cur(ctx, this_val, n); return push_node(ctx, n); }
        }
        for (;;) {
            if (n == root) return JS_NULL;
            if (n->next_sibling) {
                n = n->next_sibling;
                result = walker_accept(ctx, this_val, n);
                if (result < 0) return JS_EXCEPTION;
                if (result == 1) { walker_set_cur(ctx, this_val, n); return push_node(ctx, n); }
                if (result == 3) break; /* SKIP: try children */
                /* REJECT: try next sibling */
                continue;
            }
            if (!n->parent) return JS_NULL;
            n = n->parent;
            result = 2; /* treat as REJECT for ascending */
        }
    }
}
static JSValue nb_walker_prev(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *root = walker_root(ctx, this_val);
    NbNode *n = walker_cur(ctx, this_val);
    if (!root || !n) return JS_NULL;
    int result = 1;
    for (;;) {
        while (n != root) {
            NbNode *ps = prev_sib(n);
            if (!ps) break;
            n = ps;
            result = walker_accept(ctx, this_val, n);
            if (result < 0) return JS_EXCEPTION;
            while (result != 2 && n->last_child) {
                n = n->last_child;
                result = walker_accept(ctx, this_val, n);
                if (result < 0) return JS_EXCEPTION;
            }
            if (result == 1) { walker_set_cur(ctx, this_val, n); return push_node(ctx, n); }
            /* SKIP or REJECT: continue to previous sibling of n */
        }
        if (n == root) return JS_NULL;
        n = n->parent;
        if (!n) return JS_NULL;
        result = walker_accept(ctx, this_val, n);
        if (result < 0) return JS_EXCEPTION;
        if (result == 1) { walker_set_cur(ctx, this_val, n); return push_node(ctx, n); }
    }
}
static JSValue nb_walker_parent(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *root = walker_root(ctx, this_val);
    NbNode *n = walker_cur(ctx, this_val);
    if (!root || !n) return JS_NULL;
    while (n && n != root) {
        n = n->parent;
        if (!n) return JS_NULL;
        if (n == root) return JS_NULL;
        int r = walker_accept(ctx, this_val, n);
        if (r < 0) return JS_EXCEPTION;
        if (r == 1) { walker_set_cur(ctx, this_val, n); return push_node(ctx, n); }
    }
    return JS_NULL;
}
static JSValue nb_walker_first(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *root = walker_root(ctx, this_val);
    NbNode *cur = walker_cur(ctx, this_val);
    if (!root || !cur) return JS_NULL;
    NbNode *node = cur->first_child;
    while (node) {
        int r = walker_accept(ctx, this_val, node);
        if (r < 0) return JS_EXCEPTION;
        if (r == 1) { walker_set_cur(ctx, this_val, node); return push_node(ctx, node); }
        if (r == 3 && node->first_child) { node = node->first_child; continue; }
        while (node) {
            if (node->next_sibling) { node = node->next_sibling; break; }
            node = node->parent;
            if (!node || node == cur || node == root) return JS_NULL;
        }
    }
    return JS_NULL;
}
static JSValue nb_walker_last(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *root = walker_root(ctx, this_val);
    NbNode *cur = walker_cur(ctx, this_val);
    if (!root || !cur) return JS_NULL;
    NbNode *node = cur->last_child;
    while (node) {
        int r = walker_accept(ctx, this_val, node);
        if (r < 0) return JS_EXCEPTION;
        if (r == 1) { walker_set_cur(ctx, this_val, node); return push_node(ctx, node); }
        if (r == 3 && node->last_child) { node = node->last_child; continue; }
        while (node) {
            NbNode *ps = prev_sib(node);
            if (ps) { node = ps; break; }
            node = node->parent;
            if (!node || node == cur || node == root) return JS_NULL;
        }
    }
    return JS_NULL;
}
static JSValue nb_walker_nextsib(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *root = walker_root(ctx, this_val);
    NbNode *cur = walker_cur(ctx, this_val);
    if (!root || !cur || cur == root) return JS_NULL;
    NbNode *node = cur->next_sibling;
    while (node) {
        int r = walker_accept(ctx, this_val, node);
        if (r < 0) return JS_EXCEPTION;
        if (r == 1) { walker_set_cur(ctx, this_val, node); return push_node(ctx, node); }
        if (r == 3 && node->first_child) { node = node->first_child; continue; }
        while (node) {
            if (node->next_sibling) { node = node->next_sibling; break; }
            node = node->parent;
            if (!node || node == root || node == cur->parent) return JS_NULL;
        }
    }
    return JS_NULL;
}
static JSValue nb_walker_prevsib(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *root = walker_root(ctx, this_val);
    NbNode *cur = walker_cur(ctx, this_val);
    if (!root || !cur || cur == root) return JS_NULL;
    NbNode *node = prev_sib(cur);
    while (node) {
        int r = walker_accept(ctx, this_val, node);
        if (r < 0) return JS_EXCEPTION;
        if (r == 1) { walker_set_cur(ctx, this_val, node); return push_node(ctx, node); }
        if (r == 3 && node->last_child) { node = node->last_child; continue; }
        while (node) {
            NbNode *ps = prev_sib(node);
            if (ps) { node = ps; break; }
            node = node->parent;
            if (!node || node == root || node == cur->parent) return JS_NULL;
        }
    }
    return JS_NULL;
}
static JSValue nb_walker_get_cur(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = walker_cur(ctx, this_val);
    return n ? push_node(ctx, n) : JS_NULL;
}
static JSValue nb_walker_set_cur(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = (argc > 0 && JS_IsObject(argv[0])) ? get_node(ctx, argv[0]) : NULL;
    if (!n) return JS_ThrowTypeError(ctx, "TreeWalker.currentNode: not a Node");
    JS_SetPropertyStr(ctx, this_val, WALK_CUR, JS_DupValue(ctx, argv[0]));
    return JS_UNDEFINED;
}
static JSValue nb_doc_createTreeWalker(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *root = (argc > 0 && JS_IsObject(argv[0])) ? get_node(ctx, argv[0]) : NULL;
    if (!root && argc > 0 && JS_IsObject(argv[0])) {
        /* document root (prelude document has no NODEKEY; nb_childnodes_root
         * is defined later in this TU, so resolve nodeType-9 here) */
        JSValue ntv = JS_GetPropertyStr(ctx, argv[0], "nodeType");
        int32_t ntnum = 0; JS_ToInt32(ctx, &ntnum, ntv); JS_FreeValue(ctx, ntv);
        if (ntnum == 9) root = g_dom_root;
    }
    if (!root) return JS_ThrowTypeError(ctx, "createTreeWalker: root is not a Node");
    uint32_t show = 0xFFFFFFFFu;
    if (argc > 1 && !JS_IsUndefined(argv[1])) JS_ToUint32(ctx, &show, argv[1]);
    JSValue filter = JS_NULL;
    if (argc > 2 && !JS_IsUndefined(argv[2]) && !JS_IsNull(argv[2]))
        filter = JS_DupValue(ctx, argv[2]);
    JSValue w = JS_NewObject(ctx);
    JS_DefinePropertyValueStr(ctx, w, "root", push_node(ctx, root), JS_PROP_CONFIGURABLE | JS_PROP_ENUMERABLE);
    JS_DefinePropertyValueStr(ctx, w, "whatToShow", JS_NewUint32(ctx, show), JS_PROP_CONFIGURABLE | JS_PROP_ENUMERABLE);
    JS_DefinePropertyValueStr(ctx, w, "filter", JS_DupValue(ctx, filter), JS_PROP_CONFIGURABLE | JS_PROP_ENUMERABLE);
    JS_SetPropertyStr(ctx, w, WALK_CUR, push_node(ctx, root));
    JS_SetPropertyStr(ctx, w, WALK_SHOW, JS_NewUint32(ctx, show));
    JS_SetPropertyStr(ctx, w, WALK_FILT, JS_DupValue(ctx, filter));
    JS_SetPropertyStr(ctx, w, "nextNode", JS_NewCFunction(ctx, nb_walker_next, "nextNode", 0));
    JS_SetPropertyStr(ctx, w, "previousNode", JS_NewCFunction(ctx, nb_walker_prev, "previousNode", 0));
    JS_SetPropertyStr(ctx, w, "parentNode", JS_NewCFunction(ctx, nb_walker_parent, "parentNode", 0));
    JS_SetPropertyStr(ctx, w, "firstChild", JS_NewCFunction(ctx, nb_walker_first, "firstChild", 0));
    JS_SetPropertyStr(ctx, w, "lastChild", JS_NewCFunction(ctx, nb_walker_last, "lastChild", 0));
    JS_SetPropertyStr(ctx, w, "nextSibling", JS_NewCFunction(ctx, nb_walker_nextsib, "nextSibling", 0));
    JS_SetPropertyStr(ctx, w, "previousSibling", JS_NewCFunction(ctx, nb_walker_prevsib, "previousSibling", 0));
    JSAtom ck = JS_NewAtom(ctx, "currentNode");
    JS_DefinePropertyGetSet(ctx, w, ck,
        JS_NewCFunction(ctx, nb_walker_get_cur, "get currentNode", 0),
        JS_NewCFunction(ctx, nb_walker_set_cur, "set currentNode", 1), JS_PROP_CONFIGURABLE | JS_PROP_ENUMERABLE);
    JS_FreeAtom(ctx, ck);
    {
        JSValue g2 = JS_GetGlobalObject(ctx);
        JSValue symCtor = JS_GetPropertyStr(ctx, g2, "Symbol");
        JSValue toStringTag = JS_GetPropertyStr(ctx, symCtor, "toStringTag");
        JSAtom symAtom = JS_ValueToAtom(ctx, toStringTag);
        JS_DefinePropertyValue(ctx, w, symAtom, JS_NewString(ctx, "TreeWalker"), JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, symAtom);
        JS_FreeValue(ctx, toStringTag);
        JS_FreeValue(ctx, symCtor);
        JS_FreeValue(ctx, g2);
    }
    JS_FreeValue(ctx, filter);
    return w;
}

