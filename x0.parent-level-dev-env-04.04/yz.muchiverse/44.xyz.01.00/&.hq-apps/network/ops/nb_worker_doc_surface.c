/* nb_worker_doc_surface.c - document textContent stubs and install helpers (mechanical extract, single-TU include) */
/* The live global `document` is a host-created plain object with no NODEKEY,
 * so the shared Node getter cannot see it (it reported undefined). Spec:
 * Document.textContent is null and assigning it is a no-op. */
static JSValue nb_live_doc_textContent_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)ctx; (void)this_val; (void)argc; (void)argv;
    return JS_NULL;
}
static JSValue nb_live_doc_textContent_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)ctx; (void)this_val; (void)argc; (void)argv;
    return JS_UNDEFINED;
}
/* Shared by the live document and every parsed document wrapper. */

static JSValue nb_doc_importNode(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv);
static JSValue nb_doc_adoptNode(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv);
static JSValue nb_dom_createComment(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv);
static JSValue nb_dom_createCDATASection(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv);

static JSValue nb_dom_createProcessingInstruction(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv);
static JSValue nb_dom_createAttribute(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc < 1) return JS_ThrowTypeError(ctx, "Not enough arguments");
    char *name_owned = JS_ToCString(ctx, argv[0]);
    if (!name_owned) return JS_EXCEPTION;
    if (name_owned[0] == '\0') {
        JS_FreeCString(ctx, name_owned);
        return nb_throw_dom_ex(ctx, "InvalidCharacterError", 5, "InvalidCharacterError");
    }
    /* HTML documents lowercase attribute names; XML documents preserve. */
    int lowercase = 1;
    JSValue ctype = JS_GetPropertyStr(ctx, this_val, "contentType");
    if (JS_IsString(ctype)) {
        char *ct = JS_ToCString(ctx, ctype);
        if (ct) { if (strcmp(ct, "text/html") != 0) lowercase = 0; JS_FreeCString(ctx, ct); }
    }
    JS_FreeValue(ctx, ctype);
    char *name_use = name_owned;
    char *lower_buf = NULL;
    if (lowercase) {
        size_t n = strlen(name_owned);
        lower_buf = (char *)malloc(n + 1);
        if (lower_buf) {
            for (size_t i = 0; i < n; i++) {
                unsigned char c = (unsigned char)name_owned[i];
                lower_buf[i] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : (char)c;
            }
            lower_buf[n] = '\0';
            name_use = lower_buf;
        }
    }
    JSValue a = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, a, "name", JS_NewString(ctx, name_use));
    JS_SetPropertyStr(ctx, a, "nodeName", JS_NewString(ctx, name_use));
    JS_SetPropertyStr(ctx, a, "localName", JS_NewString(ctx, name_use));
    JS_SetPropertyStr(ctx, a, "value", JS_NewString(ctx, ""));
    JS_SetPropertyStr(ctx, a, "nodeValue", JS_NewString(ctx, ""));
    JS_SetPropertyStr(ctx, a, "textContent", JS_NewString(ctx, ""));
    JS_SetPropertyStr(ctx, a, "namespaceURI", JS_NULL);
    JS_SetPropertyStr(ctx, a, "prefix", JS_NULL);
    JS_SetPropertyStr(ctx, a, "ownerElement", JS_NULL);
    JS_SetPropertyStr(ctx, a, "specified", JS_NewBool(ctx, 1));
    JS_SetPropertyStr(ctx, a, "nodeType", JS_NewInt32(ctx, 2));
    {
        JSValue glob = JS_GetGlobalObject(ctx);
        JSValue ctor = JS_GetPropertyStr(ctx, glob, "Attr");
        JSValue proto = JS_GetPropertyStr(ctx, ctor, "prototype");
        if (JS_IsObject(proto)) JS_SetPrototype(ctx, a, proto);
        JS_FreeValue(ctx, proto);
        JS_FreeValue(ctx, ctor);
        JS_FreeValue(ctx, glob);
    }
    free(lower_buf);
    JS_FreeCString(ctx, name_owned);
    return a;
}

static void nb_install_doc_factories(JSContext *ctx, JSValue doc) {
    JS_SetPropertyStr(ctx, doc, "createElement", JS_NewCFunction(ctx, nb_dom_createElement, "createElement", 1));
    JS_SetPropertyStr(ctx, doc, "createElementNS", JS_NewCFunction(ctx, nb_dom_createElementNS, "createElementNS", 2));
    JS_SetPropertyStr(ctx, doc, "createTextNode", JS_NewCFunction(ctx, nb_dom_createTextNode, "createTextNode", 1));
    JS_SetPropertyStr(ctx, doc, "createComment", JS_NewCFunction(ctx, nb_dom_createComment, "createComment", 1));
    JS_SetPropertyStr(ctx, doc, "createCDATASection", JS_NewCFunction(ctx, nb_dom_createCDATASection, "createCDATASection", 1));
    JS_SetPropertyStr(ctx, doc, "createProcessingInstruction", JS_NewCFunction(ctx, nb_dom_createProcessingInstruction, "createProcessingInstruction", 2));
    JS_SetPropertyStr(ctx, doc, "createDocumentFragment", JS_NewCFunction(ctx, nb_dom_createDocumentFragment, "createDocumentFragment", 0));
    JS_SetPropertyStr(ctx, doc, "importNode", JS_NewCFunction(ctx, nb_doc_importNode, "importNode", 2));
    JS_SetPropertyStr(ctx, doc, "adoptNode", JS_NewCFunction(ctx, nb_doc_adoptNode, "adoptNode", 1));
    JS_SetPropertyStr(ctx, doc, "createAttribute", JS_NewCFunction(ctx, nb_dom_createAttribute, "createAttribute", 1));
}
static JSValue nb_impl_ctor(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val;(void)argc;(void)argv;
    return JS_ThrowTypeError(ctx, "Illegal constructor");
}
static JSValue nb_make_implementation(JSContext *ctx, JSValueConst owner_doc) {
    JSValue glob = JS_GetGlobalObject(ctx);
    JSValue ctor = JS_GetPropertyStr(ctx, glob, "DOMImplementation");
    if (!JS_IsFunction(ctx, ctor)) {
        JS_FreeValue(ctx, ctor);
        ctor = JS_NewCFunction2(ctx, nb_impl_ctor, "DOMImplementation", 0, JS_CFUNC_constructor, 0);
        JSValue proto = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, proto, "createHTMLDocument", JS_NewCFunction(ctx, nb_impl_createHTMLDocument, "createHTMLDocument", 1));
        JS_SetPropertyStr(ctx, proto, "createDocument", JS_NewCFunction(ctx, nb_impl_createDocument, "createDocument", 3));
        JS_SetPropertyStr(ctx, proto, "createDocumentType", JS_NewCFunction(ctx, nb_impl_createDocumentType, "createDocumentType", 3));
        JS_SetPropertyStr(ctx, proto, "hasFeature", JS_NewCFunction(ctx, nb_impl_hasFeature, "hasFeature", 2));
        JS_SetPropertyStr(ctx, ctor, "prototype", JS_DupValue(ctx, proto));
        JS_SetPropertyStr(ctx, proto, "constructor", JS_DupValue(ctx, ctor));
        JS_SetPropertyStr(ctx, glob, "DOMImplementation", JS_DupValue(ctx, ctor));
        JS_FreeValue(ctx, proto);
    }
    JSValue proto = JS_GetPropertyStr(ctx, ctor, "prototype");
    JSValue impl = JS_NewObject(ctx);
    if (JS_IsObject(proto)) JS_SetPrototype(ctx, impl, proto);
    JS_FreeValue(ctx, proto);
    JS_SetPropertyStr(ctx, impl, "createHTMLDocument", JS_NewCFunction(ctx, nb_impl_createHTMLDocument, "createHTMLDocument", 1));
    JS_SetPropertyStr(ctx, impl, "createDocument", JS_NewCFunction(ctx, nb_impl_createDocument, "createDocument", 3));
    JS_SetPropertyStr(ctx, impl, "createDocumentType", JS_NewCFunction(ctx, nb_impl_createDocumentType, "createDocumentType", 3));
    JS_SetPropertyStr(ctx, impl, "hasFeature", JS_NewCFunction(ctx, nb_impl_hasFeature, "hasFeature", 2));
    if (JS_IsObject(owner_doc))
        JS_SetPropertyStr(ctx, impl, "__nb_owner_doc", JS_DupValue(ctx, owner_doc));
    JS_FreeValue(ctx, ctor);
    JS_FreeValue(ctx, glob);
    return impl;
}
static void nb_install_doc_metadata(JSContext *ctx, JSValue doc, const char *contentType, const char *url) {
    const char *ct = contentType ? contentType : "text/html";
    const char *u = (url && url[0]) ? url : "about:blank";
    JS_SetPropertyStr(ctx, doc, "contentType", JS_NewString(ctx, ct));
    JS_SetPropertyStr(ctx, doc, "URL", JS_NewString(ctx, u));
    JS_SetPropertyStr(ctx, doc, "documentURI", JS_NewString(ctx, u));
    JS_SetPropertyStr(ctx, doc, "baseURI", JS_NewString(ctx, u));
    JS_SetPropertyStr(ctx, doc, "compatMode", JS_NewString(ctx, nb_dom_quirks ? "BackCompat" : "CSS1Compat"));
    JS_SetPropertyStr(ctx, doc, "characterSet", JS_NewString(ctx, "UTF-8"));
    JS_SetPropertyStr(ctx, doc, "charset", JS_NewString(ctx, "UTF-8"));
    JS_SetPropertyStr(ctx, doc, "inputEncoding", JS_NewString(ctx, "UTF-8"));
    JS_SetPropertyStr(ctx, doc, "doctype", JS_NULL);
    JS_SetPropertyStr(ctx, doc, "implementation", nb_make_implementation(ctx, doc));
}
