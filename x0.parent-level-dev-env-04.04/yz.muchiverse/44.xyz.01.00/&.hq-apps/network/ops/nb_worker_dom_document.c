/* nb_worker_dom_document.c - document/DOM factory helpers (mechanical extract, single-TU include) */
static void nb_set_owner_if_doc(JSContext *ctx, JSValue wrapper, JSValueConst creator);
static JSValue nb_dom_createTextNode(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv);
static JSValue nb_dom_createComment(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv);
static JSValue nb_dom_createCDATASection(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv);
static JSValue nb_dom_createDocumentFragment(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv);
static JSValue nb_throw_dom_ex(JSContext *ctx, const char *name, int code, const char *msg);
static JSValue nb_dom_createAttribute(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv);
static JSValue nb_make_implementation(JSContext *ctx, JSValueConst owner_doc);

static char *nb_ascii_lower_dup(const char *s) {
    size_t n = s ? strlen(s) : 0;
    char *d = (char *)malloc(n + 1);
    if (!d) return NULL;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        d[i] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : (char)c;
    }
    d[n] = '\0';
    return d;
}

static void nb_split_qname(const char *qname, const char **prefix, size_t *prefix_len, const char **local) {
    const char *colon = qname ? strchr(qname, ':') : NULL;
    if (colon) {
        *prefix = qname;
        *prefix_len = (size_t)(colon - qname);
        *local = colon + 1;
    } else {
        *prefix = NULL;
        *prefix_len = 0;
        *local = qname ? qname : "";
    }
}

static JSValue nb_doc_importNode(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv);
static JSValue nb_doc_adoptNode(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv);
static JSValue nb_dom_createElement(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    char *owned = NULL;
    const char *name_in = (argc > 0 && JS_IsString(argv[0])) ? (owned = JS_ToCString(ctx, argv[0])) : "";
    /* In HTML documents, createElement lowercases the local name; XML preserves. */
    int html_doc = 1;
    JSValue ctype = JS_GetPropertyStr(ctx, this_val, "contentType");
    if (JS_IsString(ctype)) {
        char *ct = JS_ToCString(ctx, ctype);
        if (ct) { if (strcmp(ct, "text/html") != 0) html_doc = 0; JS_FreeCString(ctx, ct); }
    }
    JS_FreeValue(ctx, ctype);
    char *local = html_doc ? nb_ascii_lower_dup(name_in) : strdup(name_in ? name_in : "");
    NbNode *n = calloc(1, sizeof(*n));
    if (!n || !local) {
        free(local);
        if (n) free(n);
        JS_FreeCString(ctx, owned);
        return JS_NULL;
    }
    n->tag = nb_ascii_lower_dup(local);  /* canonical lowercase for internal matching */
    n->ns = strdup("http://www.w3.org/1999/xhtml");
    n->local_name = strdup(local);
    n->qname = strdup(local);
    orphan_add(n);
    free(local);
    JS_FreeCString(ctx, owned);
    JSValue w = push_node(ctx, n);
    nb_set_owner_if_doc(ctx, w, this_val);
    if (!html_doc) {
        JSValue g = JS_GetGlobalObject(ctx);
        JSValue Ef = JS_GetPropertyStr(ctx, g, "Element");
        JSValue Ep = JS_GetPropertyStr(ctx, Ef, "prototype");
        if (JS_IsObject(Ep)) JS_SetPrototype(ctx, w, Ep);
        JS_FreeValue(ctx, Ep); JS_FreeValue(ctx, Ef); JS_FreeValue(ctx, g);
    }
    return w;
}

static JSValue nb_dom_createElementNS(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    char *ns_owned = NULL;
    char *qn_owned = NULL;
    int ns_is_null = 1;
    const char *ns = NULL;
    if (argc > 0 && !JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0]) && JS_IsString(argv[0])) {
        ns_owned = JS_ToCString(ctx, argv[0]);
        ns = ns_owned;
        ns_is_null = 0;
    }
    if (!ns_is_null && ns && ns[0] == 0) ns_is_null = 1; /* empty string -> null namespace */
    const char *qname_in = (argc > 1 && JS_IsString(argv[1])) ? (qn_owned = JS_ToCString(ctx, argv[1])) : "";

    /* createElementNS preserves qualifiedName case; do not lowercase. */
    char *qname_norm = strdup(qname_in ? qname_in : "");

    const char *prefix = NULL, *local = NULL;
    size_t prefix_len = 0;
    nb_split_qname(qname_norm ? qname_norm : "", &prefix, &prefix_len, &local);

    NbNode *n = calloc(1, sizeof(*n));
    if (!n || !qname_norm) {
        free(qname_norm);
        if (n) free(n);
        JS_FreeCString(ctx, ns_owned);
        JS_FreeCString(ctx, qn_owned);
        return JS_NULL;
    }
    /* Canonical internal tag: lowercase local name for matching heuristics. */
    n->tag = nb_ascii_lower_dup(local);
    n->ns = ns_is_null ? strdup("") : strdup(ns ? ns : "");
    n->local_name = strdup(local ? local : "");
    n->qname = strdup(qname_norm);
    (void)prefix; (void)prefix_len; /* prefix derived from qname when exposed */
    orphan_add(n);
    free(qname_norm);
    JS_FreeCString(ctx, ns_owned);
    JS_FreeCString(ctx, qn_owned);
    JSValue w = push_node(ctx, n);
    nb_set_owner_if_doc(ctx, w, this_val);
    return w;
}
static int nb_xml_name_start(unsigned int c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c == ':' ||
           (c >= 0xC0 && c <= 0xD6) || (c >= 0xD8 && c <= 0xF6) || (c >= 0xF8 && c <= 0x2FF) ||
           (c >= 0x370 && c <= 0x37D) || (c >= 0x37F && c <= 0x1FFF) || (c >= 0x200C && c <= 0x200D) ||
           (c >= 0x2070 && c <= 0x218F) || (c >= 0x2C00 && c <= 0x2FEF) || (c >= 0x3001 && c <= 0xD7FF) ||
           (c >= 0xF900 && c <= 0xFDCF) || (c >= 0xFDF0 && c <= 0xFFFD) || (c >= 0x10000 && c <= 0xEFFFF);
}
static int nb_xml_name_char(unsigned int c) {
    return nb_xml_name_start(c) || c == '-' || c == '.' || (c >= '0' && c <= '9') || c == 0xB7 ||
           (c >= 0x0300 && c <= 0x036F) || (c >= 0x203F && c <= 0x2040);
}
static int nb_valid_xml_name(const char *s) {
    if (!s || !*s) return 0;
    const unsigned char *p = (const unsigned char *)s;
    /* decode first codepoint (UTF-8) */
    unsigned int c = 0; int n = 0;
    if (*p < 0x80) { c = *p++; n = 1; }
    else if ((*p & 0xE0) == 0xC0) { c = (*p & 0x1F) << 6; if ((p[1]&0xC0)!=0x80) return 0; c |= (p[1]&0x3F); p+=2; }
    else if ((*p & 0xF0) == 0xE0) { c = (*p & 0x0F) << 12; if ((p[1]&0xC0)!=0x80||(p[2]&0xC0)!=0x80) return 0; c |= (p[1]&0x3F)<<6; c |= (p[2]&0x3F); p+=3; }
    else if ((*p & 0xF8) == 0xF0) { c = (*p & 0x07) << 18; if ((p[1]&0xC0)!=0x80||(p[2]&0xC0)!=0x80||(p[3]&0xC0)!=0x80) return 0; c |= (p[1]&0x3F)<<12; c |= (p[2]&0x3F)<<6; c |= (p[3]&0x3F); p+=4; }
    else return 0;
    (void)n;
    if (!nb_xml_name_start(c)) return 0;
    while (*p) {
        c = 0;
        if (*p < 0x80) { c = *p++; }
        else if ((*p & 0xE0) == 0xC0) { c = (*p & 0x1F) << 6; if ((p[1]&0xC0)!=0x80) return 0; c |= (p[1]&0x3F); p+=2; }
        else if ((*p & 0xF0) == 0xE0) { c = (*p & 0x0F) << 12; if ((p[1]&0xC0)!=0x80||(p[2]&0xC0)!=0x80) return 0; c |= (p[1]&0x3F)<<6; c |= (p[2]&0x3F); p+=3; }
        else if ((*p & 0xF8) == 0xF0) { c = (*p & 0x07) << 18; if ((p[1]&0xC0)!=0x80||(p[2]&0xC0)!=0x80||(p[3]&0xC0)!=0x80) return 0; c |= (p[1]&0x3F)<<12; c |= (p[2]&0x3F)<<6; c |= (p[3]&0x3F); p+=4; }
        else return 0;
        if (!nb_xml_name_char(c)) return 0;
    }
    return 1;
}
static JSValue nb_dom_createProcessingInstruction(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    char *target_owned = NULL;
    const char *target = (argc > 0) ? (target_owned = JS_ToCString(ctx, argv[0])) : "";
    if (argc > 0 && !target_owned) return JS_EXCEPTION;
    size_t dlen = 0;
    const char *data = "";
    int have_data = 0;
    if (argc > 1) {
        data = JS_ToCStringLen(ctx, &dlen, argv[1]);
        if (!data) { JS_FreeCString(ctx, target_owned); return JS_EXCEPTION; }
        have_data = 1;
    }
    /* DOM: InvalidCharacterError if target is not an XML Name, or equals "xml" (case-insensitive),
     * or if data contains "?>". */
    int bad = 0;
    if (!nb_valid_xml_name(target ? target : "")) bad = 1;
    if (!bad && target) {
        char low[8]; size_t i = 0;
        for (; target[i] && i < 3; i++) { char c = target[i]; low[i] = (c>='A'&&c<='Z') ? (char)(c+32) : c; }
        low[i] = 0;
        if (i == 3 && strcmp(low, "xml") == 0 && target[3] == 0) bad = 1;
    }
    if (!bad && data) {
        for (size_t i = 0; i + 1 < dlen; i++) { if (data[i]=='?' && data[i+1]=='>') { bad = 1; break; } }
    }
    if (bad) {
        JS_FreeCString(ctx, target_owned);
        if (have_data) JS_FreeCString(ctx, data);
        return nb_throw_dom_ex(ctx, "InvalidCharacterError", 5, "InvalidCharacterError");
    }
    NbNode *n = calloc(1, sizeof(*n));
    if (!n) {
        JS_FreeCString(ctx, target_owned);
        if (have_data) JS_FreeCString(ctx, data);
        return JS_ThrowOutOfMemory(ctx);
    }
    n->tag = strdup("#pi");
    n->local_name = strdup(target ? target : "");
    n->text = (char *)malloc(dlen + 1);
    if (n->text) { memcpy(n->text, data ? data : "", dlen); n->text[dlen] = 0; n->text_len = dlen; }
    orphan_add(n);
    JS_FreeCString(ctx, target_owned);
    if (have_data) JS_FreeCString(ctx, data);
    JSValue w = push_node(ctx, n);
    nb_set_owner_if_doc(ctx, w, this_val);
    return w;
}
static JSValue nb_live_doc_textContent_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv);
static JSValue nb_live_doc_textContent_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv);

/* document.implementation (row-31): webcomponents-lite.js does
 * `document.implementation.createHTMLDocument("inert")` at init and uses
 * the result as a scratch document to parse HTML strings via innerHTML
 * (`Sd.createElement(...); d.innerHTML = b`). Our scratch doc reuses the
 * real createElement/createElementNS (orphan nodes) and advertises the
 * HTML namespace so ShadyDOM's namespace branch takes createElement. */
static JSValue nb_fake_doc_firstChild(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv){
    (void)argc;(void)argv; JSValue cn=JS_GetPropertyStr(ctx,this_val,"childNodes");
    uint32_t len=0; JSValue lv=JS_GetPropertyStr(ctx,cn,"length"); JS_ToUint32(ctx,&len,lv); JS_FreeValue(ctx,lv);
    if(!len){JS_FreeValue(ctx,cn); return JS_NULL;} JSValue v=JS_GetPropertyUint32(ctx,cn,0); JS_FreeValue(ctx,cn); return v;
}
static JSValue nb_fake_doc_lastChild(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv){
    (void)argc;(void)argv; JSValue cn=JS_GetPropertyStr(ctx,this_val,"childNodes");
    uint32_t len=0; JSValue lv=JS_GetPropertyStr(ctx,cn,"length"); JS_ToUint32(ctx,&len,lv); JS_FreeValue(ctx,lv);
    if(!len){JS_FreeValue(ctx,cn); return JS_NULL;} JSValue v=JS_GetPropertyUint32(ctx,cn,len-1); JS_FreeValue(ctx,cn); return v;
}
static JSValue nb_fake_doc_null(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv){ (void)ctx;(void)this_val;(void)argc;(void)argv; return JS_NULL; }
static JSValue make_fake_doc(JSContext *ctx) {
    JSValue d = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, d, "namespaceURI", JS_NewString(ctx, "http://www.w3.org/1999/xhtml"));
    JS_SetPropertyStr(ctx, d, "contentType", JS_NewString(ctx, "text/html"));
    JS_SetPropertyStr(ctx, d, "nodeType", JS_NewInt32(ctx, 9));
    JS_SetPropertyStr(ctx, d, "nodeName", JS_NewString(ctx, "#document"));
    {
        JSAtom a;
        a=JS_NewAtom(ctx,"firstChild"); JS_DefinePropertyGetSet(ctx,d,a,JS_NewCFunction(ctx,nb_fake_doc_firstChild,"get firstChild",0),JS_UNDEFINED,JS_PROP_C_W_E); JS_FreeAtom(ctx,a);
        a=JS_NewAtom(ctx,"lastChild");  JS_DefinePropertyGetSet(ctx,d,a,JS_NewCFunction(ctx,nb_fake_doc_lastChild,"get lastChild",0),JS_UNDEFINED,JS_PROP_C_W_E); JS_FreeAtom(ctx,a);
        a=JS_NewAtom(ctx,"parentNode"); JS_DefinePropertyGetSet(ctx,d,a,JS_NewCFunction(ctx,nb_fake_doc_null,"get parentNode",0),JS_UNDEFINED,JS_PROP_C_W_E); JS_FreeAtom(ctx,a);
        a=JS_NewAtom(ctx,"parentElement"); JS_DefinePropertyGetSet(ctx,d,a,JS_NewCFunction(ctx,nb_fake_doc_null,"get parentElement",0),JS_UNDEFINED,JS_PROP_C_W_E); JS_FreeAtom(ctx,a);
        a=JS_NewAtom(ctx,"nextSibling"); JS_DefinePropertyGetSet(ctx,d,a,JS_NewCFunction(ctx,nb_fake_doc_null,"get nextSibling",0),JS_UNDEFINED,JS_PROP_C_W_E); JS_FreeAtom(ctx,a);
        a=JS_NewAtom(ctx,"previousSibling"); JS_DefinePropertyGetSet(ctx,d,a,JS_NewCFunction(ctx,nb_fake_doc_null,"get previousSibling",0),JS_UNDEFINED,JS_PROP_C_W_E); JS_FreeAtom(ctx,a);
    }
    {
        JSAtom nm = JS_NewAtom(ctx, "textContent");
        JS_DefinePropertyGetSet(ctx, d, nm,
            JS_NewCFunction(ctx, nb_live_doc_textContent_get, "get textContent", 0),
            JS_NewCFunction(ctx, nb_live_doc_textContent_set, "set textContent", 1),
            JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
    }
    JS_SetPropertyStr(ctx, d, "ownerDocument", JS_NULL);
    JS_SetPropertyStr(ctx, d, "doctype", JS_NULL);
    JS_SetPropertyStr(ctx, d, "implementation", nb_make_implementation(ctx, d));
    JS_SetPropertyStr(ctx, d, "createElement", JS_NewCFunction(ctx, nb_dom_createElement, "createElement", 1));
    JS_SetPropertyStr(ctx, d, "createElementNS", JS_NewCFunction(ctx, nb_dom_createElementNS, "createElementNS", 2));
    JS_SetPropertyStr(ctx, d, "createTextNode", JS_NewCFunction(ctx, nb_dom_createTextNode, "createTextNode", 1));
    JS_SetPropertyStr(ctx, d, "createComment", JS_NewCFunction(ctx, nb_dom_createComment, "createComment", 1));
    JS_SetPropertyStr(ctx, d, "createCDATASection", JS_NewCFunction(ctx, nb_dom_createCDATASection, "createCDATASection", 1));
    JS_SetPropertyStr(ctx, d, "createDocumentFragment", JS_NewCFunction(ctx, nb_dom_createDocumentFragment, "createDocumentFragment", 0));
    JS_SetPropertyStr(ctx, d, "createProcessingInstruction", JS_NewCFunction(ctx, nb_dom_createProcessingInstruction, "createProcessingInstruction", 2));
    JS_SetPropertyStr(ctx, d, "createAttribute", JS_NewCFunction(ctx, nb_dom_createAttribute, "createAttribute", 1));
    {
        JSValue glob = JS_GetGlobalObject(ctx);
        JSValue doc_ctor = JS_GetPropertyStr(ctx, glob, "Document");
        JSValue dp = JS_GetPropertyStr(ctx, doc_ctor, "prototype");
        if (JS_IsObject(dp)) JS_SetPrototype(ctx, d, dp);
        JS_FreeValue(ctx, dp);
        JS_FreeValue(ctx, doc_ctor);
        JS_FreeValue(ctx, glob);
    }
    return d;
}
static void nb_append_nbnode(NbNode *parent, NbNode *child) {
    if (!parent || !child) return;
    /* Linking into a tree ends loose ownership: created nodes are
       orphan-listed at creation (createElement etc.), and leaving them
       listed double-frees at teardown (orphans freed first, then the
       tree walk reads the freed child - ASan-verified via
       createHTMLDocument's html/head/body/title links). */
    orphan_remove(child);
    child->parent = parent;
    child->next_sibling = NULL;
    if (parent->last_child) {
        parent->last_child->next_sibling = child;
        parent->last_child = child;
    } else {
        parent->first_child = parent->last_child = child;
    }
}
/* Fake docs carry their OWN childNodes array; Document.prototype has a
 * setter-less childNodes getter for the live document, which would
 * silently swallow JS_SetPropertyStr here - define the own prop. */
static void nb_set_own_childnodes(JSContext *ctx, JSValueConst obj, JSValue val) {
    JSAtom a = JS_NewAtom(ctx, "childNodes");
    JS_DefinePropertyValue(ctx, obj, a, val, JS_PROP_HAS_VALUE | JS_PROP_WRITABLE | JS_PROP_CONFIGURABLE | JS_PROP_ENUMERABLE);
    JS_FreeAtom(ctx, a);
}
static JSValue nb_Document_ctor(JSContext *ctx, JSValueConst new_target, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue d = make_fake_doc(ctx);
    JS_SetPropertyStr(ctx, d, "contentType", JS_NewString(ctx, "application/xml"));
    JS_SetPropertyStr(ctx, d, "URL", JS_NewString(ctx, "about:blank"));
    JS_SetPropertyStr(ctx, d, "documentURI", JS_NewString(ctx, "about:blank"));
    JS_SetPropertyStr(ctx, d, "compatMode", JS_NewString(ctx, "CSS1Compat"));
    JS_SetPropertyStr(ctx, d, "characterSet", JS_NewString(ctx, "UTF-8"));
    JS_SetPropertyStr(ctx, d, "charset", JS_NewString(ctx, "UTF-8"));
    JS_SetPropertyStr(ctx, d, "inputEncoding", JS_NewString(ctx, "UTF-8"));
    JS_SetPropertyStr(ctx, d, "location", JS_NULL);
    JS_SetPropertyStr(ctx, d, "doctype", JS_NULL);
    JS_SetPropertyStr(ctx, d, "documentElement", JS_NULL);
    JS_SetPropertyStr(ctx, d, "firstChild", JS_NULL);
    JS_SetPropertyStr(ctx, d, "lastChild", JS_NULL);
    { JSValue cn = JS_NewArray(ctx);
      nb_list_proto(ctx, cn, "NodeList");   /* item() etc. like a real NodeList */
      nb_set_own_childnodes(ctx, d, cn); }
    return d;
}

static JSValue nb_fake_doctype_remove(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue doc = JS_GetPropertyStr(ctx, this_val, "ownerDocument");
    if (JS_IsObject(doc)) {
        JSValue cn = JS_GetPropertyStr(ctx, doc, "childNodes");
        if (JS_IsArray(ctx, cn)) {
            JSValue lenv = JS_GetPropertyStr(ctx, cn, "length");
            uint32_t n = 0; JS_ToUint32(ctx, &n, lenv); JS_FreeValue(ctx, lenv);
            JSValue newArr = JS_NewArray(ctx);
            uint32_t w = 0;
            for (uint32_t i = 0; i < n; i++) {
                JSValue c = JS_GetPropertyUint32(ctx, cn, i);
                if (JS_StrictEq(ctx, c, this_val)) { JS_FreeValue(ctx, c); continue; }
                JS_SetPropertyUint32(ctx, newArr, w++, c);
            }
            nb_set_own_childnodes(ctx, doc, newArr);
            /* update doctype if it was this node */
            JSValue dt = JS_GetPropertyStr(ctx, doc, "doctype");
            if (JS_StrictEq(ctx, dt, this_val)) { JS_FreeValue(ctx, dt); JS_SetPropertyStr(ctx, doc, "doctype", JS_NULL); }
            else JS_FreeValue(ctx, dt);
        }
        JS_FreeValue(ctx, cn);
    }
    JS_FreeValue(ctx, doc);
    JS_SetPropertyStr(ctx, this_val, "parentNode", JS_NULL);
    return JS_UNDEFINED;
}
static JSValue nb_fake_doctype_clone(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue dt = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, dt, "nodeType", JS_NewInt32(ctx, 10));
    JSValue name = JS_GetPropertyStr(ctx, this_val, "name");
    JSValue pub = JS_GetPropertyStr(ctx, this_val, "publicId");
    JSValue sys = JS_GetPropertyStr(ctx, this_val, "systemId");
    JS_SetPropertyStr(ctx, dt, "nodeName", JS_DupValue(ctx, name));
    JS_SetPropertyStr(ctx, dt, "name", name);
    JS_SetPropertyStr(ctx, dt, "publicId", pub);
    JS_SetPropertyStr(ctx, dt, "systemId", sys);
    JS_SetPropertyStr(ctx, dt, "ownerDocument", JS_NULL);
    JS_SetPropertyStr(ctx, dt, "cloneNode", JS_NewCFunction(ctx, nb_fake_doctype_clone, "cloneNode", 1));
    JS_SetPropertyStr(ctx, dt, "remove", JS_NewCFunction(ctx, nb_fake_doctype_remove, "remove", 0));
    return dt;
}
static JSValue nb_impl_createHTMLDocument(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    JSValue d = make_fake_doc(ctx);

    JS_SetPropertyStr(ctx, d, "URL", JS_NewString(ctx, "about:blank"));
    JS_SetPropertyStr(ctx, d, "documentURI", JS_NewString(ctx, "about:blank"));
    JS_SetPropertyStr(ctx, d, "compatMode", JS_NewString(ctx, "CSS1Compat"));
    JS_SetPropertyStr(ctx, d, "characterSet", JS_NewString(ctx, "UTF-8"));
    JS_SetPropertyStr(ctx, d, "charset", JS_NewString(ctx, "UTF-8"));
    JS_SetPropertyStr(ctx, d, "inputEncoding", JS_NewString(ctx, "UTF-8"));
    JS_SetPropertyStr(ctx, d, "contentType", JS_NewString(ctx, "text/html"));
    JS_SetPropertyStr(ctx, d, "location", JS_NULL);

    /* doctype */
    JSValue dt = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, dt, "nodeType", JS_NewInt32(ctx, 10));
    JS_SetPropertyStr(ctx, dt, "nodeName", JS_NewString(ctx, "html"));
    JS_SetPropertyStr(ctx, dt, "name", JS_NewString(ctx, "html"));
    JS_SetPropertyStr(ctx, dt, "publicId", JS_NewString(ctx, ""));
    JS_SetPropertyStr(ctx, dt, "systemId", JS_NewString(ctx, ""));
    JS_SetPropertyStr(ctx, dt, "ownerDocument", JS_DupValue(ctx, d));
    JS_SetPropertyStr(ctx, dt, "parentNode", JS_DupValue(ctx, d));
    JS_SetPropertyStr(ctx, dt, "cloneNode", JS_NewCFunction(ctx, nb_fake_doctype_clone, "cloneNode", 1));
    JS_SetPropertyStr(ctx, dt, "remove", JS_NewCFunction(ctx, nb_fake_doctype_remove, "remove", 0));
    {
        JSValue glob = JS_GetGlobalObject(ctx);
        JSValue dt_ctor = JS_GetPropertyStr(ctx, glob, "DocumentType");
        JSValue dp = JS_GetPropertyStr(ctx, dt_ctor, "prototype");
        if (JS_IsObject(dp)) JS_SetPrototype(ctx, dt, dp);
        else {
            JSValue np_ctor = JS_GetPropertyStr(ctx, glob, "Node");
            JSValue np = JS_GetPropertyStr(ctx, np_ctor, "prototype");
            if (JS_IsObject(np)) JS_SetPrototype(ctx, dt, np);
            JS_FreeValue(ctx, np); JS_FreeValue(ctx, np_ctor);
        }
        JS_FreeValue(ctx, dp); JS_FreeValue(ctx, dt_ctor); JS_FreeValue(ctx, glob);
    }

    /* html/head/body/title structure */
    JSValue html_argv[1] = { JS_NewString(ctx, "html") };
    JSValue html_el = nb_dom_createElement(ctx, d, 1, html_argv);
    JS_FreeValue(ctx, html_argv[0]);
    JSValue head_argv[1] = { JS_NewString(ctx, "head") };
    JSValue head_el = nb_dom_createElement(ctx, d, 1, head_argv);
    JS_FreeValue(ctx, head_argv[0]);
    JSValue body_argv[1] = { JS_NewString(ctx, "body") };
    JSValue body_el = nb_dom_createElement(ctx, d, 1, body_argv);
    JS_FreeValue(ctx, body_argv[0]);

    NbNode *html_n = get_this(ctx, html_el);
    NbNode *head_n = get_this(ctx, head_el);
    NbNode *body_n = get_this(ctx, body_el);
    if (html_n && head_n) nb_append_nbnode(html_n, head_n);
    if (html_n && body_n) nb_append_nbnode(html_n, body_n);

    if (argc > 0 && !JS_IsUndefined(argv[0])) {
        JSValue title_argv[1] = { JS_NewString(ctx, "title") };
        JSValue title_el = nb_dom_createElement(ctx, d, 1, title_argv);
        JS_FreeValue(ctx, title_argv[0]);
        NbNode *title_n = get_this(ctx, title_el);
        if (title_n && head_n) nb_append_nbnode(head_n, title_n);
        /* title text content */
        size_t tlen = 0;
        const char *tstr = JS_ToCStringLen(ctx, &tlen, argv[0]);
        if (tstr) {
            JSValue txt_argv[1] = { JS_NewStringLen(ctx, tstr, tlen) };
            JSValue txt = nb_dom_createTextNode(ctx, d, 1, txt_argv);
            JS_FreeValue(ctx, txt_argv[0]);
            NbNode *txt_n = get_this(ctx, txt);
            if (txt_n && title_n) nb_append_nbnode(title_n, txt_n);
            JS_FreeValue(ctx, txt);
            JS_FreeCString(ctx, tstr);
        }
        JS_FreeValue(ctx, title_el);
    }

    JS_SetPropertyStr(ctx, d, "doctype", JS_DupValue(ctx, dt));
    JS_SetPropertyStr(ctx, d, "documentElement", JS_DupValue(ctx, html_el));
    JS_SetPropertyStr(ctx, d, "head", JS_DupValue(ctx, head_el));
    JS_SetPropertyStr(ctx, d, "body", JS_DupValue(ctx, body_el));

    JSValue childNodes = JS_NewArray(ctx);
    JS_SetPropertyUint32(ctx, childNodes, 0, JS_DupValue(ctx, dt));
    JS_SetPropertyUint32(ctx, childNodes, 1, JS_DupValue(ctx, html_el));
    nb_set_own_childnodes(ctx, d, childNodes);
    JS_SetPropertyStr(ctx, d, "importNode", JS_NewCFunction(ctx, nb_doc_importNode, "importNode", 2));
    JS_SetPropertyStr(ctx, d, "adoptNode", JS_NewCFunction(ctx, nb_doc_adoptNode, "adoptNode", 1));
    JS_SetPropertyStr(ctx, d, "createCDATASection", JS_NewCFunction(ctx, nb_dom_createCDATASection, "createCDATASection", 1));

    JS_FreeValue(ctx, dt);
    JS_FreeValue(ctx, head_el);
    JS_FreeValue(ctx, body_el);
    JS_FreeValue(ctx, html_el);
    return d;
}
static JSValue nb_impl_createDocument(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc < 2) return JS_ThrowTypeError(ctx, "Not enough arguments to createDocument");
    JSValue d = make_fake_doc(ctx);
    JS_SetPropertyStr(ctx, d, "contentType", JS_NewString(ctx, "application/xml"));

    /* Optional document element: createDocument(namespace, qualifiedName, doctype).
     * Minimal support for WPT DOM tests: create element in given namespace. */
    if (argc > 1 && !JS_IsNull(argv[1]) && !JS_IsUndefined(argv[1]) && JS_IsString(argv[1])) {
        char *ns_owned = NULL;
        char *qn_owned = NULL;
        const char *ns = NULL;
        int ns_is_null = 1;
        if (argc > 0 && !JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0]) && JS_IsString(argv[0])) {
            ns_owned = JS_ToCString(ctx, argv[0]);
            ns = ns_owned;
            ns_is_null = 0;
        }
        qn_owned = JS_ToCString(ctx, argv[1]);
        if (qn_owned && qn_owned[0]) {
            const char *qname_norm = qn_owned;
            const char *prefix = NULL, *local = NULL;
            size_t prefix_len = 0;
            nb_split_qname(qname_norm, &prefix, &prefix_len, &local);
            NbNode *n = calloc(1, sizeof(*n));
            if (n) {
                n->tag = nb_ascii_lower_dup(local);
                n->ns = ns_is_null ? strdup("") : strdup(ns ? ns : "");
                n->local_name = strdup(local ? local : "");
                n->qname = strdup(qname_norm);
                (void)prefix; (void)prefix_len;
                orphan_add(n);
                JSValue el = push_node(ctx, n);
                JS_SetPropertyStr(ctx, el, "ownerDocument", JS_DupValue(ctx, d));
                JS_SetPropertyStr(ctx, el, "__nb_owner", JS_DupValue(ctx, d));
                JS_SetPropertyStr(ctx, d, "documentElement", el);
            } else {
                JS_SetPropertyStr(ctx, d, "documentElement", JS_NULL);
            }
        } else {
            JS_SetPropertyStr(ctx, d, "documentElement", JS_NULL);
        }
        JS_FreeCString(ctx, ns_owned);
        JS_FreeCString(ctx, qn_owned);
    } else {
        JS_SetPropertyStr(ctx, d, "documentElement", JS_NULL);
    }
    /* optional doctype (3rd arg) */
    JSValue dt = JS_NULL;
    if (argc > 2 && !JS_IsNull(argv[2]) && !JS_IsUndefined(argv[2]) && JS_IsObject(argv[2])) {
        dt = JS_DupValue(ctx, argv[2]);
        JS_SetPropertyStr(ctx, dt, "ownerDocument", JS_DupValue(ctx, d));
    } else {
        dt = JS_NULL;
    }
    JS_SetPropertyStr(ctx, d, "doctype", JS_DupValue(ctx, dt));
    /* build childNodes */
    {
        JSValue cn = JS_NewArray(ctx);
        uint32_t idx=0;
        if (JS_IsObject(dt)) JS_SetPropertyUint32(ctx, cn, idx++, JS_DupValue(ctx, dt));
        JSValue de = JS_GetPropertyStr(ctx, d, "documentElement");
        if (JS_IsObject(de)) JS_SetPropertyUint32(ctx, cn, idx++, JS_DupValue(ctx, de));
        JS_FreeValue(ctx, de);
        nb_set_own_childnodes(ctx, d, cn);
    }
    JS_FreeValue(ctx, dt);
    JS_SetPropertyStr(ctx, d, "importNode", JS_NewCFunction(ctx, nb_doc_importNode, "importNode", 2));
    JS_SetPropertyStr(ctx, d, "adoptNode", JS_NewCFunction(ctx, nb_doc_adoptNode, "adoptNode", 1));
    JS_SetPropertyStr(ctx, d, "createCDATASection", JS_NewCFunction(ctx, nb_dom_createCDATASection, "createCDATASection", 1));
    return d;
}
static JSValue nb_doctype_appendChild_throw(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 1) return JS_ThrowTypeError(ctx, "appendChild: argument required");
    if (!JS_IsObject(argv[0])) return JS_ThrowTypeError(ctx, "appendChild: argument is not a Node");
    JSValue glob = JS_GetGlobalObject(ctx);
    JSValue domex = JS_GetPropertyStr(ctx, glob, "DOMException");
    JSValue er;
    if (JS_IsFunction(ctx, domex)) {
        JSValue args[2] = { JS_NewString(ctx, "HierarchyRequestError"), JS_NewString(ctx, "HierarchyRequestError") };
        er = JS_CallConstructor(ctx, domex, 2, args);
        JS_FreeValue(ctx, args[0]); JS_FreeValue(ctx, args[1]);
        if (JS_IsException(er)) { JS_FreeValue(ctx, er); er = JS_UNDEFINED; }
    } else er = JS_UNDEFINED;
    JS_FreeValue(ctx, domex); JS_FreeValue(ctx, glob);
    if (JS_IsUndefined(er)) {
        er = JS_NewError(ctx);
        JS_SetPropertyStr(ctx, er, "name", JS_NewString(ctx, "HierarchyRequestError"));
        JS_SetPropertyStr(ctx, er, "code", JS_NewInt32(ctx, 3));
        JS_SetPropertyStr(ctx, er, "message", JS_NewString(ctx, "HierarchyRequestError"));
    }
    return JS_Throw(ctx, er);
}
static JSValue nb_impl_createDocumentType(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    /* DOM spec: InvalidCharacterError iff qualifiedName contains '>' or
       SPACE (the WPT table accepts digits/@/punctuation/empty names). */
    if (argc > 0 && JS_IsString(argv[0])) {
        const char *qn = JS_ToCString(ctx, argv[0]);
        if (qn && (strchr(qn, '>') || strchr(qn, ' '))) {
            JS_FreeCString(ctx, qn);
            JSValue glob = JS_GetGlobalObject(ctx);
            JSValue domex = JS_GetPropertyStr(ctx, glob, "DOMException");
            JSValue er;
            if (JS_IsFunction(ctx, domex)) {
                JSValue args[2] = { JS_NewString(ctx, "InvalidCharacterError"), JS_NewString(ctx, "InvalidCharacterError") };
                er = JS_CallConstructor(ctx, domex, 2, args);
                JS_FreeValue(ctx, args[0]); JS_FreeValue(ctx, args[1]);
                if (JS_IsException(er)) { JS_FreeValue(ctx, er); er = JS_UNDEFINED; }
            } else er = JS_UNDEFINED;
            JS_FreeValue(ctx, domex); JS_FreeValue(ctx, glob);
            if (JS_IsUndefined(er)) {
                er = JS_NewError(ctx);
                JS_SetPropertyStr(ctx, er, "name", JS_NewString(ctx, "InvalidCharacterError"));
                JS_SetPropertyStr(ctx, er, "code", JS_NewInt32(ctx, 5));
                JS_SetPropertyStr(ctx, er, "message", JS_NewString(ctx, "InvalidCharacterError"));
            }
            return JS_Throw(ctx, er);
        }
        if (qn) JS_FreeCString(ctx, qn);
    }
    JSValue t = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, t, "nodeType", JS_NewInt32(ctx, 10));
    JS_SetPropertyStr(ctx, t, "nodeValue", JS_NULL);
    JS_SetPropertyStr(ctx, t, "nodeName", (argc > 0) ? JS_DupValue(ctx, argv[0]) : JS_NewString(ctx, "html"));
    JS_SetPropertyStr(ctx, t, "name", (argc > 0) ? JS_DupValue(ctx, argv[0]) : JS_NewString(ctx, "html"));
    JS_SetPropertyStr(ctx, t, "publicId", (argc > 1) ? JS_DupValue(ctx, argv[1]) : JS_NewString(ctx, ""));
    JS_SetPropertyStr(ctx, t, "systemId", (argc > 2) ? JS_DupValue(ctx, argv[2]) : JS_NewString(ctx, ""));
    {
        JSAtom nm = JS_NewAtom(ctx, "textContent");
        JS_DefinePropertyGetSet(ctx, t, nm,
            JS_NewCFunction(ctx, nb_live_doc_textContent_get, "get textContent", 0),
            JS_NewCFunction(ctx, nb_live_doc_textContent_set, "set textContent", 1),
            JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
    }
    {
        JSValue glob = JS_GetGlobalObject(ctx);
        JSValue dt_ctor = JS_GetPropertyStr(ctx, glob, "DocumentType");
        JSValue dp = JS_GetPropertyStr(ctx, dt_ctor, "prototype");
        if (JS_IsObject(dp)) JS_SetPrototype(ctx, t, dp);
        else {
            JSValue np_ctor = JS_GetPropertyStr(ctx, glob, "Node");
            JSValue np = JS_GetPropertyStr(ctx, np_ctor, "prototype");
            if (JS_IsObject(np)) JS_SetPrototype(ctx, t, np);
            JS_FreeValue(ctx, np);
            JS_FreeValue(ctx, np_ctor);
        }
        JS_FreeValue(ctx, dp);
        JS_FreeValue(ctx, dt_ctor);
        JS_FreeValue(ctx, glob);
    }
    /* DocumentType cannot have children. ownerDocument is the document
       whose implementation created it (WPT createDocumentType asserts
       identity for both the live document and a created document);
       fall back to the live global through the prototype path. */
    JS_SetPropertyStr(ctx, t, "appendChild", JS_NewCFunction(ctx, nb_doctype_appendChild_throw, "appendChild", 1));
    {
        JSValue od = JS_GetPropertyStr(ctx, this_val, "__nb_owner_doc");
        if (!JS_IsObject(od)) {
            JS_FreeValue(ctx, od);
            JSValue glob = JS_GetGlobalObject(ctx);
            od = JS_GetPropertyStr(ctx, glob, "document");
            JS_FreeValue(ctx, glob);
        }
        /* Node.prototype ownerDocument is a setter-less accessor: a plain
           set is silently swallowed - define the own data prop. */
        {
            JSAtom oa = JS_NewAtom(ctx, "ownerDocument");
            JS_DefinePropertyValue(ctx, t, oa, od,
                                   JS_PROP_HAS_VALUE | JS_PROP_WRITABLE | JS_PROP_CONFIGURABLE | JS_PROP_ENUMERABLE);
            JS_FreeAtom(ctx, oa);
        }
    }
    return t;
}
static JSValue nb_impl_hasFeature(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    return JS_NewBool(ctx, 1);
}
static JSValue nb_dom_documentElement(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *el = g_dom_root ? find_tag_first(g_dom_root, "html") : NULL;
    if (el) return push_node(ctx, el);
    return JS_NULL;
}
static JSValue nb_doc_tagged(JSContext *ctx, JSValueConst this_val, const char *tag) {
    NbNode *n = get_this(ctx, this_val);
    if (n) while (n->parent) n = n->parent;
    JSValue arr = JS_NewObject(ctx);
    int i = 0;
    if (n) {
        for (const NbNode *c = n->first_child; c; c = c->next_sibling)
            collect_tag_into(ctx, (NbNode *)c, tag, arr, &i);
    }
    nb_list_set_length(ctx, arr, (uint32_t)i);
    nb_list_proto(ctx, arr, "HTMLCollection");
    nb_hc_add_named_props(ctx, arr);
    return arr;
}
static JSValue nb_doc_scripts(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    return nb_doc_tagged(ctx, this_val, "script");
}
static JSValue nb_doc_images(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    return nb_doc_tagged(ctx, this_val, "img");
}
static JSValue nb_doc_links(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    return nb_doc_tagged(ctx, this_val, "link");
}
static JSValue nb_doc_forms(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    return nb_doc_tagged(ctx, this_val, "form");
}
static JSValue nb_doc_linksA(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    return nb_doc_tagged(ctx, this_val, "a");
}
static JSValue nb_dom_body(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *el = g_dom_root ? find_tag_first(g_dom_root, "body") : NULL;
    if (el) return push_node(ctx, el);
    return JS_NULL;
}
/* rung-2 remainder: document.createTextNode / getElementsByClassName /
 * document.head. The parser skips <head> wholesale, so browsers' implicit
 * empty <head> is created on first access (stays out of the render path). */
static JSValue nb_dom_createTextNode(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    size_t vlen = 0;
    const char *v = "";
    int have_v = 0;
    if (argc > 0) {
        v = JS_ToCStringLen(ctx, &vlen, argv[0]);
        if (!v) return JS_EXCEPTION;
        have_v = 1;
    }
    NbNode *n = calloc(1, sizeof(*n));
    if (!n) { if (have_v) JS_FreeCString(ctx, v); return JS_NULL; }
    n->text = (char *)malloc(vlen + 1);
    if (n->text) { memcpy(n->text, v ? v : "", vlen); n->text[vlen] = 0; n->text_len = vlen; }
    orphan_add(n);
    if (have_v) JS_FreeCString(ctx, v);
    JSValue w = push_node(ctx, n);
    nb_set_owner_if_doc(ctx, w, this_val);
    return w;
}
static void collect_cls_into(JSContext *ctx, NbNode *n, const char *tok, JSValue arr, int *i) {
    if (!n) return;
    if (n->tag && n->tag[0] && has_class(n, tok)) {
        JS_DefinePropertyValueUint32(ctx, arr, (uint32_t)(*i)++, push_node(ctx, n),
            JS_PROP_HAS_VALUE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
    }
    for (const NbNode *c = n->first_child; c; c = c->next_sibling)
        collect_cls_into(ctx, (NbNode *)c, tok, arr, i);
}
static JSValue nb_live_refresh_cls(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue rv = JS_GetPropertyStr(ctx, this_val, "__nb_live_root");
    NbNode *root = NULL;
    if (JS_IsNull(rv) || JS_IsUndefined(rv)) root = g_dom_root;
    else if (JS_IsObject(rv)) root = get_node(ctx, rv);
    JS_FreeValue(ctx, rv);
    JSValue tv = JS_GetPropertyStr(ctx, this_val, "__nb_live_cls");
    const char *tok = JS_IsString(tv) ? JS_ToCString(ctx, tv) : NULL;
    JSValue oldlv = JS_GetPropertyStr(ctx, this_val, "length");
    uint32_t oldlen = 0; JS_ToUint32(ctx, &oldlen, oldlv); JS_FreeValue(ctx, oldlv);
    for (uint32_t k = 0; k < oldlen; k++) { JSAtom ak = JS_NewAtomUInt32(ctx, k); JS_DeleteProperty(ctx, this_val, ak, 0); JS_FreeAtom(ctx, ak); }
    int i = 0;
    if (root && tok && *tok) {
        for (NbNode *c = root->first_child; c; c = c->next_sibling)
            collect_cls_into(ctx, c, tok, (JSValue)this_val, &i);
    }
    JS_FreeCString(ctx, tok); JS_FreeValue(ctx, tv);
    nb_list_set_length(ctx, (JSValue)this_val, (uint32_t)i);
    nb_hc_add_named_props(ctx, (JSValue)this_val);
    return JS_UNDEFINED;
}
static JSValue nb_make_live_cls(JSContext *ctx, JSValue arr, JSValue root, const char *tok) {
    JS_SetPropertyStr(ctx, arr, "__nb_live_root", JS_DupValue(ctx, root));
    if (tok) JS_SetPropertyStr(ctx, arr, "__nb_live_cls", JS_NewString(ctx, tok));
    else JS_SetPropertyStr(ctx, arr, "__nb_live_cls", JS_NULL);
    JS_SetPropertyStr(ctx, arr, "__nb_live_refresh", JS_NewCFunction(ctx, nb_live_refresh_cls, "__nb_live_refresh", 0));
    return nb_live_wrap_proxy(ctx, arr);
}
static JSValue nb_dom_getElementsByClassName(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    char *owned = NULL;
    const char *tok = (argc > 0) ? (owned = JS_ToCString(ctx, argv[0])) : NULL;
    JSValue arr = JS_NewObject(ctx);
    int i = 0;
    if (g_dom_root && tok && *tok) {
        for (const NbNode *c = g_dom_root->first_child; c; c = c->next_sibling)
            collect_cls_into(ctx, (NbNode *)c, tok, arr, &i);
    }
    nb_list_set_length(ctx, arr, (uint32_t)i);
    nb_list_proto(ctx, arr, "HTMLCollection");
    nb_hc_add_named_props(ctx, arr);
    arr = nb_make_live_cls(ctx, arr, JS_NULL, tok);
    JS_FreeCString(ctx, owned);
    return arr;
}
static void collect_name_into(JSContext *ctx, NbNode *n, const char *name, JSValue arr, int *i) {
    if (!n) return;
    if (n->tag && n->tag[0] && n->tag[0] != '#') {
        const char *nv = nb_attr_get(n, "name");
        if (nv && strcmp(nv, name) == 0) {
            JS_DefinePropertyValueUint32(ctx, arr, (uint32_t)(*i)++, push_node(ctx, n),
                JS_PROP_HAS_VALUE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        }
    }
    for (const NbNode *c = n->first_child; c; c = c->next_sibling)
        collect_name_into(ctx, (NbNode *)c, name, arr, i);
}
static JSValue nb_live_refresh_name(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue rv = JS_GetPropertyStr(ctx, this_val, "__nb_live_root");
    NbNode *root = NULL;
    if (JS_IsNull(rv) || JS_IsUndefined(rv)) root = g_dom_root;
    else if (JS_IsObject(rv)) root = get_node(ctx, rv);
    JS_FreeValue(ctx, rv);
    JSValue tv = JS_GetPropertyStr(ctx, this_val, "__nb_live_name");
    const char *name = JS_IsString(tv) ? JS_ToCString(ctx, tv) : NULL;
    JSValue oldlv = JS_GetPropertyStr(ctx, this_val, "length");
    uint32_t oldlen = 0; JS_ToUint32(ctx, &oldlen, oldlv); JS_FreeValue(ctx, oldlv);
    for (uint32_t k = 0; k < oldlen; k++) { JSAtom ak = JS_NewAtomUInt32(ctx, k); JS_DeleteProperty(ctx, this_val, ak, 0); JS_FreeAtom(ctx, ak); }
    int i = 0;
    if (root && name && *name) {
        for (NbNode *c = root->first_child; c; c = c->next_sibling)
            collect_name_into(ctx, c, name, (JSValue)this_val, &i);
    }
    JS_FreeCString(ctx, name); JS_FreeValue(ctx, tv);
    nb_list_set_length(ctx, (JSValue)this_val, (uint32_t)i);
    nb_hc_add_named_props(ctx, (JSValue)this_val);
    return JS_UNDEFINED;
}
static JSValue nb_make_live_name(JSContext *ctx, JSValue arr, JSValue root, const char *name) {
    JS_SetPropertyStr(ctx, arr, "__nb_live_root", JS_DupValue(ctx, root));
    if (name) JS_SetPropertyStr(ctx, arr, "__nb_live_name", JS_NewString(ctx, name));
    else JS_SetPropertyStr(ctx, arr, "__nb_live_name", JS_NULL);
    JS_SetPropertyStr(ctx, arr, "__nb_live_refresh", JS_NewCFunction(ctx, nb_live_refresh_name, "__nb_live_refresh", 0));
    return nb_live_wrap_proxy(ctx, arr);
}
static JSValue nb_dom_getElementsByName(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    char *owned = NULL;
    const char *name = (argc > 0) ? (owned = JS_ToCString(ctx, argv[0])) : NULL;
    JSValue arr = JS_NewObject(ctx);
    int i = 0;
    if (g_dom_root && name && *name) {
        for (const NbNode *c = g_dom_root->first_child; c; c = c->next_sibling)
            collect_name_into(ctx, (NbNode *)c, name, arr, &i);
    }
    nb_list_set_length(ctx, arr, (uint32_t)i);
    nb_list_proto(ctx, arr, "NodeList");
    nb_hc_add_named_props(ctx, arr);
    arr = nb_make_live_name(ctx, arr, JS_NULL, name);
    JS_FreeCString(ctx, owned);
    return arr;
}
static JSValue nb_dom_head(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (!g_dom_root) return JS_NULL;
    NbNode *head = find_tag_first(g_dom_root, "head");
    if (!head) {
        head = calloc(1, sizeof(*head));
        if (!head) return JS_NULL;
        head->tag = strdup("head");
        NbNode *html = find_tag_first(g_dom_root, "html");
        if (html) local_insert_before(html, head, html->first_child);
        else local_insert_before(g_dom_root, head, NULL);
    }
    return push_node(ctx, head);
}

/* document.createEvent — create a synthetic event object */
static JSValue nb_ev_init_event(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc > 0) JS_SetPropertyStr(ctx, this_val, "type", JS_DupValue(ctx, argv[0]));
    JS_SetPropertyStr(ctx, this_val, "bubbles", JS_NewBool(ctx, argc > 1 && JS_ToBool(ctx, argv[1])));
    JS_SetPropertyStr(ctx, this_val, "cancelable", JS_NewBool(ctx, argc > 2 && JS_ToBool(ctx, argv[2])));
    JS_SetPropertyStr(ctx, this_val, "defaultPrevented", JS_NewBool(ctx, 0));
    return JS_DupValue(ctx, this_val);
}
static JSValue nb_ev_init_custom_event(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    JSValue r = nb_ev_init_event(ctx, this_val, argc, argv);
    if (JS_IsException(r)) return r;
    JS_SetPropertyStr(ctx, this_val, "detail", argc > 3 ? JS_DupValue(ctx, argv[3]) : JS_NULL);
    return r;
}
static JSValue nb_dom_createEvent(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 1 || !JS_IsString(argv[0])) return JS_UNDEFINED;
    const char *type = JS_ToCString(ctx, argv[0]);
    if (!type) return JS_UNDEFINED;
    JSValue Event = get_global_attr(ctx, "Event");
    if (!JS_IsFunction(ctx, Event)) { JS_FreeValue(ctx, Event); JS_FreeCString(ctx, type); return JS_UNDEFINED; }
    JSValue ev = JS_CallConstructor(ctx, Event, 1, argv);
    JS_FreeValue(ctx, Event);
    JS_FreeCString(ctx, type);
    /* The prelude JS patches initEvent/initCustomEvent onto events it
     * constructs, but this C path bypasses that wrapper (Closure calls
     * c.initCustomEvent(...) on createEvent results - youtube boot). */
    if (JS_IsObject(ev)) {
        JS_SetPropertyStr(ctx, ev, "initEvent", JS_NewCFunction(ctx, nb_ev_init_event, "initEvent", 3));
        JS_SetPropertyStr(ctx, ev, "initCustomEvent", JS_NewCFunction(ctx, nb_ev_init_custom_event, "initCustomEvent", 4));
    }
    return ev;
}

