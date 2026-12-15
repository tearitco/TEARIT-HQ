/* nb_worker_push_node.c - DOM node wrapper builder (mechanical extract, single-TU include) */
/* Tags whose interface is plain HTMLElement (WHATWG known generic
 * elements). Anything else without a specialized interface and without
 * a hyphen (custom-element names keep HTMLElement) is
 * HTMLUnknownElement. */
static int nb_is_generic_html_tag(const char *tag) {
    static const char *gen[] = {
        "abbr","acronym","address","article","aside","b","bdi","bdo","bgsound",
        "big","blockquote","center","cite","code","dd","dfn","div","dt","em",
        "hgroup","i","kbd","keygen","listing","main","mark","marquee","nobr",
        "noembed","noframes","noscript","plaintext","rb","rp","rt","ruby","s",
        "samp","search","section","small","span","strike","strong","sub","summary",
        "sup","table","tbody","td","tfoot","th","thead","tr","tt","u","var","wbr","xmp",
        NULL
    };
    /* table-family tags have specialized interfaces in push_node's table;
       listed here only so the unknown fallback never misfires if the
       table lookup is bypassed. */
    for (int i = 0; gen[i]; i++) if (!strcmp(tag, gen[i])) return 1;
    return 0;
}
static int nb_is_html_document(JSContext *ctx, JSValueConst node) {
    JSValue owner = JS_GetPropertyStr(ctx, node, "ownerDocument");
    if (!JS_IsObject(owner)) {
        /* If no ownerDocument, check if this is the live document itself */
        JS_FreeValue(ctx, owner);
        JSValue gdoc = nb_global_document(ctx);
        int is_live = JS_IsObject(gdoc) && JS_VALUE_GET_PTR(gdoc) == JS_VALUE_GET_PTR(node);
        JS_FreeValue(ctx, gdoc);
        if (is_live) return 1;
        /* fallback: treat as HTML */
        return 1;
    }
    JSValue ct = JS_GetPropertyStr(ctx, owner, "contentType");
    const char *cts = JS_IsString(ct) ? JS_ToCString(ctx, ct) : NULL;
    int is_html = (!cts || strcmp(cts, "text/html") == 0);
    if (cts) JS_FreeCString(ctx, cts);
    JS_FreeValue(ctx, ct);
    JS_FreeValue(ctx, owner);
    return is_html;
}
static JSValue nb_node_tagName_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    if (!n || !n->tag) return JS_UNDEFINED;
    if (strcmp(n->tag, "#document") == 0 || strcmp(n->tag, "#document-fragment") == 0 ||
        strcmp(n->tag, "#comment") == 0 || strcmp(n->tag, "#text") == 0) return JS_UNDEFINED;
    const char *qname = n->qname ? n->qname : (n->local_name ? n->local_name : n->tag);
    const char *ns = n->ns;
    if (!ns) {
        /* foreign-content derivation (see push_node identity block):
         * parsed nodes carry no ns on the wire */
        ns = "http://www.w3.org/1999/xhtml";
        for (const NbNode *a = n; a; a = a->parent) {
            if (!a->tag) continue;
            if (!strcmp(a->tag, "svg")) { ns = "http://www.w3.org/2000/svg"; break; }
            if (!strcmp(a->tag, "math")) { ns = "http://www.w3.org/1998/Math/MathML"; break; }
            if (a != n && !strcmp(a->tag, "foreignobject")) break;
        }
    }
    int is_html_ns = (strcmp(ns, "http://www.w3.org/1999/xhtml") == 0);
    if (is_html_ns && nb_is_html_document(ctx, this_val)) {
        char up[256]; size_t i = 0;
        for (; qname[i] && i + 1 < sizeof(up); i++) {
            unsigned char c = (unsigned char)qname[i];
            up[i] = (c >= 'a' && c <= 'z') ? (char)(c - 32) : (char)c;
        }
        up[i] = '\0';
        return JS_NewString(ctx, up);
    }
    return JS_NewString(ctx, qname);
}
static JSValue nb_node_nodeName_element_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    return nb_node_tagName_get(ctx, this_val, argc, argv);
}
static JSValue push_node(JSContext *ctx, NbNode *n) {
    int nidx = node_index(n);
    /* wrapper identity: one JS object per C node, held in the global
     * __nb_idmap object (the context is fresh per page). */
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue map = JS_GetPropertyStr(ctx, g, IDMAPNAME);
    if (!JS_IsObject(map)) {
        JS_FreeValue(ctx, map);
        map = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, g, IDMAPNAME, JS_DupValue(ctx, map));
    }
    JS_FreeValue(ctx, g);
    JSValue ex = JS_GetPropertyUint32(ctx, map, (uint32_t)nidx);
    if (JS_IsObject(ex)) {           /* existing wrapper */
        JS_FreeValue(ctx, map);
        return ex;
    }
    JS_FreeValue(ctx, ex);
    if (nb_is_doc_fragment_node(n)) {
        JS_FreeValue(ctx, map);
        return make_fragment_wrapper(ctx, n, "#document-fragment");
    }
    int is_comment = (n->tag && !strcmp(n->tag, "#comment"));
    int is_pi = (n->tag && !strcmp(n->tag, "#pi"));
    JSValue el = JS_NewObject(ctx);
    /* DOM class prototype (install_dom_classes) so `el instanceof Element`
     * and Element.prototype.* resolve like a browser; falls back to a plain
     * object when the holder is absent (node mode / pre-install). */
    {
        JSValue g2 = JS_GetGlobalObject(ctx);
        JSValue holder = JS_GetPropertyStr(ctx, g2, PROTONAME);
        if (JS_IsObject(holder)) {
            int which = PROTO_TEXT;
            if (n->tag && n->tag[0] && !is_comment && !is_pi &&
                strcmp(n->tag, "#cdata-section") && strcmp(n->tag, "#text")) which = PROTO_EL;
            else if (is_comment) which = PROTO_COMMENT;
            JSValue p = JS_UNDEFINED;
            if (is_pi) {
                JSValue c = JS_GetPropertyStr(ctx, g2, "ProcessingInstruction");
                p = JS_GetPropertyStr(ctx, c, "prototype");
                JS_FreeValue(ctx, c);
                if (!JS_IsObject(p)) { JS_FreeValue(ctx, p); p = JS_UNDEFINED; }
            }
            if (!JS_IsObject(p) && which == PROTO_EL && n->tag && n->tag[0]) {
                const char *ctor = NULL;
                const char *tag = n->tag;
                if (!strcmp(tag,"html")) ctor="HTMLHtmlElement";
                else if (!strcmp(tag,"head")) ctor="HTMLHeadElement";
                else if (!strcmp(tag,"body")) ctor="HTMLBodyElement";
                else if (!strcmp(tag,"title")) ctor="HTMLTitleElement";
                else if (!strcmp(tag,"div")) ctor="HTMLDivElement";
                else if (!strcmp(tag,"span")) ctor="HTMLSpanElement";
                else if (!strcmp(tag,"a")) ctor="HTMLAnchorElement";
                else if (!strcmp(tag,"img")) ctor="HTMLImageElement";
                else if (!strcmp(tag,"input")) ctor="HTMLInputElement";
                else if (!strcmp(tag,"button")) ctor="HTMLButtonElement";
                else if (!strcmp(tag,"form")) ctor="HTMLFormElement";
                else if (!strcmp(tag,"link")) ctor="HTMLLinkElement";
                else if (!strcmp(tag,"meta")) ctor="HTMLMetaElement";
                else if (!strcmp(tag,"canvas")) ctor="HTMLCanvasElement";
                else if (!strcmp(tag,"video")) ctor="HTMLVideoElement";
                else if (!strcmp(tag,"audio")) ctor="HTMLAudioElement";
                else if (!strcmp(tag,"iframe")) ctor="HTMLIFrameElement";
                else if (!strcmp(tag,"select")) ctor="HTMLSelectElement";
                else if (!strcmp(tag,"option")) ctor="HTMLOptionElement";
                else if (!strcmp(tag,"textarea")) ctor="HTMLTextAreaElement";
                else if (!strcmp(tag,"label")) ctor="HTMLLabelElement";
                else if (!strcmp(tag,"ul")) ctor="HTMLUListElement";
                else if (!strcmp(tag,"li")) ctor="HTMLLIElement";
                else if (!strcmp(tag,"table")) ctor="HTMLTableElement";
                else if (!strcmp(tag,"p")) ctor="HTMLParagraphElement";
                else if (!strcmp(tag,"slot")) ctor="HTMLSlotElement";
                else if (!strcmp(tag,"script")) ctor="HTMLScriptElement";
                else if (!strcmp(tag,"style")) ctor="HTMLStyleElement";
                else if (!strcmp(tag,"template")) ctor="HTMLTemplateElement";
                else if (!strcmp(tag,"br")) ctor="HTMLBRElement";
                else if (!strcmp(tag,"hr")) ctor="HTMLHRElement";
                else if (!strcmp(tag,"pre")) ctor="HTMLPreElement";
                else if (!strcmp(tag,"ol")) ctor="HTMLOListElement";
                else if (!strcmp(tag,"dl")) ctor="HTMLDListElement";
                else if (!strcmp(tag,"menu")) ctor="HTMLMenuElement";
                else if (!strcmp(tag,"dialog")) ctor="HTMLDialogElement";
                else if (!strcmp(tag,"picture")) ctor="HTMLPictureElement";
                else if (!strcmp(tag,"source")) ctor="HTMLSourceElement";
                else if (!strcmp(tag,"track")) ctor="HTMLTrackElement";
                else if (!strcmp(tag,"area")) ctor="HTMLAreaElement";
                else if (!strcmp(tag,"base")) ctor="HTMLBaseElement";
                else if (!strcmp(tag,"caption")) ctor="HTMLTableCaptionElement";
                else if (!strcmp(tag,"col")) ctor="HTMLTableColElement";
                else if (!strcmp(tag,"td") || !strcmp(tag,"th")) ctor="HTMLTableCellElement";
                else if (!strcmp(tag,"tr")) ctor="HTMLTableRowElement";
                else if (!strcmp(tag,"tbody") || !strcmp(tag,"thead") || !strcmp(tag,"tfoot")) ctor="HTMLTableSectionElement";
                else if (!strcmp(tag,"data")) ctor="HTMLDataElement";
                else if (!strcmp(tag,"datalist")) ctor="HTMLDataListElement";
                else if (!strcmp(tag,"del") || !strcmp(tag,"ins")) ctor="HTMLModElement";
                else if (!strcmp(tag,"dir")) ctor="HTMLDirectoryElement";
                else if (!strcmp(tag,"embed")) ctor="HTMLEmbedElement";
                else if (!strcmp(tag,"fieldset")) ctor="HTMLFieldSetElement";
                else if (!strcmp(tag,"font")) ctor="HTMLFontElement";
                else if (!strcmp(tag,"frame")) ctor="HTMLFrameElement";
                else if (!strcmp(tag,"frameset")) ctor="HTMLFrameSetElement";
                else if (!strcmp(tag,"legend")) ctor="HTMLLegendElement";
                else if (!strcmp(tag,"map")) ctor="HTMLMapElement";
                else if (!strcmp(tag,"meter")) ctor="HTMLMeterElement";
                else if (!strcmp(tag,"object")) ctor="HTMLObjectElement";
                else if (!strcmp(tag,"optgroup")) ctor="HTMLOptGroupElement";
                else if (!strcmp(tag,"output")) ctor="HTMLOutputElement";
                else if (!strcmp(tag,"param")) ctor="HTMLParamElement";
                else if (!strcmp(tag,"progress")) ctor="HTMLProgressElement";
                else if (!strcmp(tag,"q") || !strcmp(tag,"blockquote")) ctor="HTMLQuoteElement";
                else if (!strcmp(tag,"time")) ctor="HTMLTimeElement";
                else if ((!n->ns || !strcmp(n->ns, "http://www.w3.org/1999/xhtml")) &&
                         !strchr(tag, '-') && !nb_is_generic_html_tag(tag))
                    ctor="HTMLUnknownElement";
                else if (tag[0]=='h' && tag[1]>='1' && tag[1]<='6' && tag[2]==0) ctor="HTMLHeadingElement";
                if (ctor) {
                    JSValue c = JS_GetPropertyStr(ctx, g2, ctor);
                    p = JS_GetPropertyStr(ctx, c, "prototype");
                    JS_FreeValue(ctx, c);
                }
            }
            if (!JS_IsObject(p)) { JS_FreeValue(ctx, p); p = JS_GetPropertyUint32(ctx, holder, (uint32_t)which); }
            if (JS_IsObject(p)) JS_SetPrototype(ctx, el, p);
            JS_FreeValue(ctx, p);
        }
        JS_FreeValue(ctx, holder);
        JS_FreeValue(ctx, g2);
    }
    JS_SetPropertyStr(ctx, el, NODEKEY, JS_NewInt32(ctx, nidx));
    {
        const char *tag = (n->tag && n->tag[0]) ? n->tag : NULL;
        int nt;
        if (!tag) nt = 3;
        else if (!strcmp(tag, "#document")) nt = 9;
        else if (!strcmp(tag, "#document-fragment")) nt = 11;
        else if (!strcmp(tag, "#doctype")) nt = 10;
        else if (!strcmp(tag, "#cdata-section")) nt = 4;
        else if (!strcmp(tag, "#text")) nt = 3;
        else if (is_comment) nt = 8;
        else if (is_pi) nt = 7;
        else nt = 1;
        JS_SetPropertyStr(ctx, el, "nodeType", JS_NewInt32(ctx, nt));

        if (nt == 1) {
            /* Element identity: prefer explicit DOM metadata (runtime-created),
             * else derive HTML-namespace defaults from canonical lowercase tag. */
            int has_meta = (n->qname || n->local_name);
            const char *ns = has_meta ? n->ns : "http://www.w3.org/1999/xhtml";
            if (!has_meta) {
                /* Foreign content (the fetch.dom wire carries no ns):
                 * an <svg>/<math> ancestor puts the subtree in that
                 * namespace; <foreignObject> breaks out to XHTML below it. */
                for (const NbNode *a = n; a; a = a->parent) {
                    if (!a->tag) continue;
                    if (!strcmp(a->tag, "svg")) { ns = "http://www.w3.org/2000/svg"; break; }
                    if (!strcmp(a->tag, "math")) { ns = "http://www.w3.org/1998/Math/MathML"; break; }
                    if (a != n && !strcmp(a->tag, "foreignobject")) break;
                }
            }
            const char *local = n->local_name ? n->local_name : (tag ? tag : "");
            const char *qname = n->qname ? n->qname : local;
            char up[256];
            const char *tag_name = qname;
            int is_html_ns = (ns && strcmp(ns, "http://www.w3.org/1999/xhtml") == 0);
            if (is_html_ns) {
                size_t i = 0;
                for (; qname[i] && i + 1 < sizeof(up); i++) {
                    unsigned char c = (unsigned char)qname[i];
                    up[i] = (c >= 'a' && c <= 'z') ? (char)(c - 32) : (char)c;
                }
                up[i] = '\0';
                tag_name = up;
            }
            {
                JSAtom nm_t = JS_NewAtom(ctx, "tagName");
                JS_DefinePropertyGetSet(ctx, el, nm_t,
                    JS_NewCFunction(ctx, nb_node_tagName_get, "get tagName", 0),
                    JS_UNDEFINED,
                    JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
                JS_FreeAtom(ctx, nm_t);
                JSAtom nm_n = JS_NewAtom(ctx, "nodeName");
                JS_DefinePropertyGetSet(ctx, el, nm_n,
                    JS_NewCFunction(ctx, nb_node_nodeName_element_get, "get nodeName", 0),
                    JS_UNDEFINED,
                    JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
                JS_FreeAtom(ctx, nm_n);
            }
            JS_SetPropertyStr(ctx, el, "localName", JS_NewString(ctx, local));
            if (ns) JS_SetPropertyStr(ctx, el, "namespaceURI", JS_NewString(ctx, ns));
            else JS_SetPropertyStr(ctx, el, "namespaceURI", JS_NULL);
            /* prefix: derive from qname if present */
            {
                const char *colon = strchr(qname, ':');
                if (colon) {
                    char pfx[128];
                    size_t plen = (size_t)(colon - qname);
                    if (plen >= sizeof(pfx)) plen = sizeof(pfx) - 1;
                    memcpy(pfx, qname, plen);
                    pfx[plen] = '\0';
                    JS_SetPropertyStr(ctx, el, "prefix", JS_NewString(ctx, pfx));
                } else {
                    JS_SetPropertyStr(ctx, el, "prefix", JS_NULL);
                }
            }
        } else {
            const char *label = tag ? tag : "#text";
            if (nt == 9) label = "#document";
            else if (nt == 11) label = "#document-fragment";
            else if (nt == 8) label = "#comment";
            else if (nt == 7) label = (n->local_name && n->local_name[0]) ? n->local_name : "";
            else if (nt == 10) label = (n->text && n->text[0]) ? n->text : "#doctype";
            else if (nt == 3) label = "#text";
            JS_SetPropertyStr(ctx, el, "nodeName", JS_NewString(ctx, label));
            if (nt == 9) {
                JS_SetPropertyStr(ctx, el, "namespaceURI", JS_NewString(ctx, "http://www.w3.org/1999/xhtml"));
            }
            if (nt == 7) {
                JS_SetPropertyStr(ctx, el, "target", JS_NewString(ctx, (n->local_name && n->local_name[0]) ? n->local_name : ""));
            }
        }
    }

    JS_SetPropertyStr(ctx, el, "getAttribute", JS_NewCFunction(ctx, nb_el_getAttribute, "getAttribute", 1));
    JS_SetPropertyStr(ctx, el, "setAttribute", JS_NewCFunction(ctx, nb_el_setAttribute, "setAttribute", 2));
    JS_SetPropertyStr(ctx, el, "removeAttribute", JS_NewCFunction(ctx, nb_el_removeAttribute, "removeAttribute", 1));
    JS_SetPropertyStr(ctx, el, "hasAttribute", JS_NewCFunction(ctx, nb_el_hasAttribute, "hasAttribute", 1));
    JS_SetPropertyStr(ctx, el, "getAttributeNS", JS_NewCFunction(ctx, nb_el_getAttributeNS, "getAttributeNS", 2));
    JS_SetPropertyStr(ctx, el, "getAttributeNode", JS_NewCFunction(ctx, nb_el_getAttributeNode, "getAttributeNode", 1));
    JS_SetPropertyStr(ctx, el, "getAttributeNodeNS", JS_NewCFunction(ctx, nb_el_getAttributeNodeNS, "getAttributeNodeNS", 2));
    JS_SetPropertyStr(ctx, el, "setAttributeNS", JS_NewCFunction(ctx, nb_el_setAttributeNS, "setAttributeNS", 3));
    JS_SetPropertyStr(ctx, el, "removeAttributeNS", JS_NewCFunction(ctx, nb_el_removeAttributeNS, "removeAttributeNS", 2));
    JS_SetPropertyStr(ctx, el, "hasAttributeNS", JS_NewCFunction(ctx, nb_el_hasAttributeNS, "hasAttributeNS", 2));
    JS_SetPropertyStr(ctx, el, "hasAttributes", JS_NewCFunction(ctx, nb_el_hasAttributes, "hasAttributes", 0));
    JS_SetPropertyStr(ctx, el, "getAttributeNames", JS_NewCFunction(ctx, nb_el_getAttributeNames, "getAttributeNames", 0));
    JS_SetPropertyStr(ctx, el, "toggleAttribute", JS_NewCFunction(ctx, nb_el_toggleAttribute, "toggleAttribute", 2));
    JS_SetPropertyStr(ctx, el, "appendChild", JS_NewCFunction(ctx, nb_el_appendChild, "appendChild", 1));
    JS_SetPropertyStr(ctx, el, "removeChild", JS_NewCFunction(ctx, nb_el_removeChild, "removeChild", 1));
    JS_SetPropertyStr(ctx, el, "insertBefore", JS_NewCFunction(ctx, nb_el_insertBefore, "insertBefore", 2));
    JS_SetPropertyStr(ctx, el, "replaceChild", JS_NewCFunction(ctx, nb_el_replaceChild, "replaceChild", 2));
    JS_SetPropertyStr(ctx, el, "insertAdjacentHTML", JS_NewCFunction(ctx, nb_el_insertAdjacentHTML, "insertAdjacentHTML", 2));
    JS_SetPropertyStr(ctx, el, "insertAdjacentText", JS_NewCFunction(ctx, nb_el_insertAdjacentText, "insertAdjacentText", 2));
    JS_SetPropertyStr(ctx, el, "insertAdjacentElement", JS_NewCFunction(ctx, nb_el_insertAdjacentElement, "insertAdjacentElement", 2));
    JS_SetPropertyStr(ctx, el, "addEventListener", JS_NewCFunction(ctx, nb_el_addEventListener, "addEventListener", 2));
    JS_SetPropertyStr(ctx, el, "removeEventListener", JS_NewCFunction(ctx, nb_el_removeEventListener, "removeEventListener", 2));
    JS_SetPropertyStr(ctx, el, "dispatchEvent", JS_NewCFunction(ctx, nb_el_dispatchEvent, "dispatchEvent", 1));
    JS_SetPropertyStr(ctx, el, "contains", JS_NewCFunction(ctx, nb_el_contains, "contains", 1));
    JS_SetPropertyStr(ctx, el, "click", JS_NewCFunction(ctx, nb_el_click, "click", 0));
    JS_SetPropertyStr(ctx, el, "focus", JS_NewCFunction(ctx, nb_el_focus, "focus", 0));
    JS_SetPropertyStr(ctx, el, "blur", JS_NewCFunction(ctx, nb_el_blur, "blur", 0));
    /* CharacterData (Text/Comment/PI) ChildNode methods. Element wrappers
     * inherit these from Element.prototype; character-data wrappers need
     * them here because push_node does not install Element.prototype. */
    if (!n->tag || !n->tag[0] || is_comment || is_pi) {
        JS_SetPropertyStr(ctx, el, "remove",      JS_NewCFunction(ctx, nb_el_remove_js, "remove", 0));
        JS_SetPropertyStr(ctx, el, "before",      JS_NewCFunction(ctx, nb_el_before_js, "before", 0));
        JS_SetPropertyStr(ctx, el, "after",       JS_NewCFunction(ctx, nb_el_after_js, "after", 0));
        JS_SetPropertyStr(ctx, el, "replaceWith", JS_NewCFunction(ctx, nb_el_replaceWith_js, "replaceWith", 0));
    }
    /* resource/URL attributes real bundles read directly off the element.
     * Browsers expose src/href as STRINGS even when the attribute is absent
     * (an inline <script>.src is ""), and youtube's global error reporter
     * does `script.src.indexOf("/debug-")` across getElementsByTagName
     * ("script") — undefined there throws. closure's module loader also does
     * `O.src ? O.src : O.getAttribute("href")` on <script id="base-js">. */
    if (n->tag) {
        if (!strcmp(n->tag, "img")) {
            JSAtom nm = JS_NewAtom(ctx, "src");
            JS_DefinePropertyGetSet(ctx, el, nm,
                JS_NewCFunction(ctx, nb_img_src_get, "get src", 0),
                JS_NewCFunction(ctx, nb_img_src_set, "set src", 1),
                JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
            JS_FreeAtom(ctx, nm);
            nm = JS_NewAtom(ctx, "naturalWidth");
            JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_img_naturalWidth_get, "get naturalWidth", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
            JS_FreeAtom(ctx, nm);
            nm = JS_NewAtom(ctx, "naturalHeight");
            JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_img_naturalHeight_get, "get naturalHeight", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
            JS_FreeAtom(ctx, nm);
            nm = JS_NewAtom(ctx, "complete");
            JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_img_complete_get, "get complete", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
            JS_FreeAtom(ctx, nm);
            JS_SetPropertyStr(ctx, el, "decode", JS_NewCFunction(ctx, nb_img_decode, "decode", 0));
        } else {
            if (!strcmp(n->tag, "script")) {
                /* script.src setter: when set, fetch and execute the script (Cloudflare challenge) */
                JSAtom nm = JS_NewAtom(ctx, "src");
                JS_DefinePropertyGetSet(ctx, el, nm,
                    JS_NewCFunction(ctx, nb_script_src_get, "get src", 0),
                    JS_NewCFunction(ctx, nb_script_src_set, "set src", 1),
                    JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
                JS_FreeAtom(ctx, nm);
            } else {
                static const char *src_tags[] = { "iframe","input",
                    "source","track","embed","video","audio","frame", NULL };
                for (int i = 0; src_tags[i]; i++)
                    if (!strcmp(n->tag, src_tags[i])) {
                        JS_SetPropertyStr(ctx, el, "src", JS_NewString(ctx, nb_attr_get(n, "src")));
                        break;
                    }
                if (!strcmp(n->tag, "a") || !strcmp(n->tag, "area")) {
                    JSAtom nm = JS_NewAtom(ctx, "href");
                    JS_DefinePropertyGetSet(ctx, el, nm,
                        JS_NewCFunction(ctx, nb_anchor_href_get, "get href", 0),
                        JS_NewCFunction(ctx, nb_anchor_href_set, "set href", 1),
                        JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
                    JS_FreeAtom(ctx, nm);
                    static const char *urlprops[] = {"protocol","host","hostname","port","pathname","search","hash","origin","username","password"};
                    for (int mi = 0; mi < 10; mi++) {
                        nm = JS_NewAtom(ctx, urlprops[mi]);
                        JS_DefinePropertyGetSet(ctx, el, nm,
                            JS_NewCFunctionMagic(ctx, nb_anchor_urlprop_get, urlprops[mi], 0, JS_CFUNC_generic_magic, mi),
                            JS_UNDEFINED,
                            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
                        JS_FreeAtom(ctx, nm);
                    }
                } else if (!strcmp(n->tag, "base")) {
                    JSAtom nm = JS_NewAtom(ctx, "href");
                    JS_DefinePropertyGetSet(ctx, el, nm,
                        JS_NewCFunction(ctx, nb_anchor_href_get, "get href", 0),
                        JS_NewCFunction(ctx, nb_anchor_href_set, "set href", 1),
                        JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
                    JS_FreeAtom(ctx, nm);
                } else if (!strcmp(n->tag, "link")) {
                    JSAtom nm = JS_NewAtom(ctx, "href");
                    JS_DefinePropertyGetSet(ctx, el, nm,
                        JS_NewCFunction(ctx, nb_anchor_href_get, "get href", 0),
                        JS_NewCFunction(ctx, nb_anchor_href_set, "set href", 1),
                        JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
                    JS_FreeAtom(ctx, nm);
                }
            }
        }
    }
    /* canvas 2D (2026-09-18): real bundles probe <canvas> via
     * createElementNS('...','canvas') and immediately call getContext('2d')
     * through a fillStyle/color parse. Minimal context: geometry/measure
     * stubs that return well-formed objects so parser/feature paths don't
     * throw; rasterization is out of scope (see NB-JS-ENGINE-ROADMAP). */
    if (n->tag && strcmp(n->tag, "canvas") == 0) {
        JS_SetPropertyStr(ctx, el, "getContext", JS_NewCFunction(ctx, nb_el_getContext, "getContext", 1));
        JS_SetPropertyStr(ctx, el, "toDataURL", JS_NewCFunction(ctx, nb_canvas_toDataURL, "toDataURL", 0));
    }
    if (n->tag && strcmp(n->tag, "template") == 0) {
        /* <template>.content = C-backed #document-fragment (2026-09-20).
         * kevlar does template.content.insertBefore(content.cloneNode(true),
         * firstChild) while wiring its css style tags; the old prelude JS
         * docfrag couldn't produce/accept C nodes and the insert threw
         * HierarchyRequestError at bundle line 16063. */
        (void)nb_template_content_frag(ctx, el, n);
    }

    /* el.on<type> = cb accessors; native magic carries the ONPROPS index
     * (QuickJS accessors carry no property name — the magic is the index). */
    for (int i = 0; ONPROPS[i]; i++) {
        char onname[64];
        snprintf(onname, sizeof(onname), "on%s", ONPROPS[i]);
        JSAtom nm = JS_NewAtom(ctx, onname);
        JS_DefinePropertyGetSet(ctx, el, nm,
            JS_NewCFunctionMagic(ctx, nb_el_onprop_get, onname, 0, JS_CFUNC_generic_magic, i),
            JS_NewCFunctionMagic(ctx, nb_el_onprop_set, onname, 1, JS_CFUNC_generic_magic, i),
            JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
    }

    /* read-only accessor properties: children, childNodes, parentNode, firstChild, nextSibling */
    {
        JSAtom nm = JS_NewAtom(ctx, "children");
        JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_children, "children", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "childNodes");
        JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_childNodes, "childNodes", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "attributes");
        JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_attributes, "attributes", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "parentNode");
        JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_parentNode, "parentNode", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "firstChild");
        JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_firstChild, "firstChild", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "nextSibling");
        JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_nextSibling, "nextSibling", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "lastChild");
        JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_lastChild, "lastChild", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "previousSibling");
        JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_previousSibling, "previousSibling", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "parentElement");
        JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_parentElement, "parentElement", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "firstElementChild");
        JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_firstElementChild, "firstElementChild", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "lastElementChild");
        JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_lastElementChild, "lastElementChild", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "nextElementSibling");
        JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_nextElementSibling, "nextElementSibling", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "previousElementSibling");
        JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_previousElementSibling, "previousElementSibling", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "childElementCount");
        JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_childElementCount, "childElementCount", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
    }

    /* accessors: id, className, textContent, innerHTML */
    {
        JSAtom nm = JS_NewAtom(ctx, "id");
        JS_DefinePropertyGetSet(ctx, el, nm,
            JS_NewCFunction(ctx, nb_el_id_get, "get id", 0), JS_NewCFunction(ctx, nb_el_id_set, "set id", 1),
            JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "className");
        JS_DefinePropertyGetSet(ctx, el, nm,
            JS_NewCFunction(ctx, nb_el_className_get, "get className", 0), JS_NewCFunction(ctx, nb_el_className_set, "set className", 1),
            JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "textContent");
        JS_DefinePropertyGetSet(ctx, el, nm,
            JS_NewCFunction(ctx, nb_el_textContent_get, "get textContent", 0), JS_NewCFunction(ctx, nb_el_textContent_set, "set textContent", 1),
            JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "innerHTML");
        JS_DefinePropertyGetSet(ctx, el, nm,
            JS_NewCFunction(ctx, nb_el_innerHTML_get, "get innerHTML", 0), JS_NewCFunction(ctx, nb_el_innerHTML_set, "set innerHTML", 1),
            JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        /* HTMLScriptElement.text reflects the script's text content
         * (loaders set .text then append; was a plain expando). */
        if (n->tag && !strcmp(n->tag, "script")) {
            nm = JS_NewAtom(ctx, "text");
            JS_DefinePropertyGetSet(ctx, el, nm,
                JS_NewCFunction(ctx, nb_el_textContent_get, "get text", 0), JS_NewCFunction(ctx, nb_el_textContent_set, "set text", 1),
                JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
            JS_FreeAtom(ctx, nm);
        }
    }

    /* Minimal table DOM (targeted WPT: tBodies/rows/cells/deleteRow). */
    if (n->tag && n->tag[0]) {
        if (strcmp(n->tag, "table") == 0) {
            JSAtom nm = JS_NewAtom(ctx, "tBodies");
            JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_tBodies, "get tBodies", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
            JS_FreeAtom(ctx, nm);
            nm = JS_NewAtom(ctx, "rows");
            JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_table_rows, "get rows", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
            JS_FreeAtom(ctx, nm);
            JS_SetPropertyStr(ctx, el, "deleteRow", JS_NewCFunction(ctx, nb_el_table_deleteRow, "deleteRow", 1));
        } else if (strcmp(n->tag, "thead") == 0 || strcmp(n->tag, "tbody") == 0 || strcmp(n->tag, "tfoot") == 0) {
            JSAtom nm = JS_NewAtom(ctx, "rows");
            JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_section_rows, "get rows", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
            JS_FreeAtom(ctx, nm);
        } else if (strcmp(n->tag, "meta") == 0) {
            JSAtom nm = JS_NewAtom(ctx, "name");
            JS_DefinePropertyGetSet(ctx, el, nm,
                JS_NewCFunction(ctx, nb_el_meta_name_get, "get name", 0), JS_NewCFunction(ctx, nb_el_meta_name_set, "set name", 1),
                JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
            JS_FreeAtom(ctx, nm);
            nm = JS_NewAtom(ctx, "content");
            JS_DefinePropertyGetSet(ctx, el, nm,
                JS_NewCFunction(ctx, nb_el_meta_content_get, "get content", 0), JS_NewCFunction(ctx, nb_el_meta_content_set, "set content", 1),
                JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
            JS_FreeAtom(ctx, nm);
            nm = JS_NewAtom(ctx, "httpEquiv");
            JS_DefinePropertyGetSet(ctx, el, nm,
                JS_NewCFunction(ctx, nb_el_meta_httpequiv_get, "get httpEquiv", 0), JS_NewCFunction(ctx, nb_el_meta_httpequiv_set, "set httpEquiv", 1),
                JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
            JS_FreeAtom(ctx, nm);
        } else if (strcmp(n->tag, "tr") == 0) {
            JSAtom nm = JS_NewAtom(ctx, "cells");
            JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_tr_cells, "get cells", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
            JS_FreeAtom(ctx, nm);
        }
    }

    /* rung-2 remainder + rung 7: el.style — identity-cached snapshot of
     * the inline style attribute (reads mirror inline decls; JS writes
     * persist on the snapshot; not fed back into layout metrics). */
    {
        JSAtom nm = JS_NewAtom(ctx, "style");
        JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_style_get, "get style", 0), JS_NewCFunction(ctx, nb_el_style_set, "set style", 1),
            JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_ENUMERABLE | JS_PROP_ENUMERABLE);
        JS_FreeAtom(ctx, nm);
    }

    /* rung 7: layout-intent metrics (display:none-aware, CSS px from the
     * cascade, else 0 — see NB-JS-ENGINE-ROADMAP rung 7). */
    {
        JSAtom nm = JS_NewAtom(ctx, "offsetWidth");
        JS_DefinePropertyGetSet(ctx, el, nm,
            JS_NewCFunctionMagic(ctx, nb_el_offdim, "get offsetWidth", 0, JS_CFUNC_generic_magic, 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "offsetHeight");
        JS_DefinePropertyGetSet(ctx, el, nm,
            JS_NewCFunctionMagic(ctx, nb_el_offdim, "get offsetHeight", 0, JS_CFUNC_generic_magic, 1), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "clientWidth");
        JS_DefinePropertyGetSet(ctx, el, nm,
            JS_NewCFunctionMagic(ctx, nb_el_offdim, "get clientWidth", 0, JS_CFUNC_generic_magic, 2), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "clientHeight");
        JS_DefinePropertyGetSet(ctx, el, nm,
            JS_NewCFunctionMagic(ctx, nb_el_offdim, "get clientHeight", 0, JS_CFUNC_generic_magic, 3), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "offsetParent");
        JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_offset_parent, "get offsetParent", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "offsetLeft");
        JS_DefinePropertyGetSet(ctx, el, nm,
            JS_NewCFunctionMagic(ctx, nb_el_offset_pos, "get offsetLeft", 0, JS_CFUNC_generic_magic, 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "offsetTop");
        JS_DefinePropertyGetSet(ctx, el, nm,
            JS_NewCFunctionMagic(ctx, nb_el_offset_pos, "get offsetTop", 0, JS_CFUNC_generic_magic, 1), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "clientLeft");
        JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_client_edge, "get clientLeft", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "clientTop");
        JS_DefinePropertyGetSet(ctx, el, nm, JS_NewCFunction(ctx, nb_el_client_edge, "get clientTop", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "scrollTop");
        JS_DefinePropertyGetSet(ctx, el, nm,
            JS_NewCFunctionMagic(ctx, nb_el_scroll_get, "get scrollTop", 0, JS_CFUNC_generic_magic, 1),
            JS_NewCFunctionMagic(ctx, nb_el_scroll_set, "set scrollTop", 1, JS_CFUNC_generic_magic, 1),
            JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "scrollLeft");
        JS_DefinePropertyGetSet(ctx, el, nm,
            JS_NewCFunctionMagic(ctx, nb_el_scroll_get, "get scrollLeft", 0, JS_CFUNC_generic_magic, 0),
            JS_NewCFunctionMagic(ctx, nb_el_scroll_set, "set scrollLeft", 1, JS_CFUNC_generic_magic, 0),
            JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "scrollHeight");
        JS_DefinePropertyGetSet(ctx, el, nm,
            JS_NewCFunctionMagic(ctx, nb_el_scroll_dim, "get scrollHeight", 0, JS_CFUNC_generic_magic, 1), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "scrollWidth");
        JS_DefinePropertyGetSet(ctx, el, nm,
            JS_NewCFunctionMagic(ctx, nb_el_scroll_dim, "get scrollWidth", 0, JS_CFUNC_generic_magic, 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
    }
    JS_SetPropertyStr(ctx, el, "getBoundingClientRect",
                      JS_NewCFunction(ctx, nb_el_getBoundingClientRect, "getBoundingClientRect", 0));

/* rung-2 remainder: el.value get/set for form fields. */
      if (is_form_field(n->tag)) {
          JSAtom nm = JS_NewAtom(ctx, "value");
          JS_DefinePropertyGetSet(ctx, el, nm,
              JS_NewCFunction(ctx, nb_el_value_get, "get value", 0), JS_NewCFunction(ctx, nb_el_value_set, "set value", 1),
              JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
          JS_FreeAtom(ctx, nm);
      }
      /* Reflected content attributes (2026-12-12): type/name/disabled/...
       * as live IDL accessors over the attribute blob. */
      if (node_is_tag(n, "input")) {
          nb_install_refl(ctx, el, "type", NB_REFL_TYPE, "type");
          nb_install_refl(ctx, el, "name", NB_REFL_NAME, "name");
          nb_install_refl(ctx, el, "placeholder", NB_REFL_PLACEHOLDER, "placeholder");
          nb_install_refl(ctx, el, "autocomplete", NB_REFL_AUTOCOMPLETE, "autocomplete");
          nb_install_refl(ctx, el, "disabled", NB_REFL_DISABLED, "disabled");
          nb_install_refl(ctx, el, "checked", NB_REFL_CHECKED, "checked");
          nb_install_refl(ctx, el, "readOnly", NB_REFL_READONLY, "readOnly");
          nb_install_refl(ctx, el, "required", NB_REFL_REQUIRED, "required");
          nb_install_refl(ctx, el, "multiple", NB_REFL_MULTIPLE, "multiple");
      } else if (node_is_tag(n, "button")) {
          nb_install_refl(ctx, el, "type", NB_REFL_TYPE, "type");
          nb_install_refl(ctx, el, "name", NB_REFL_NAME, "name");
          nb_install_refl(ctx, el, "disabled", NB_REFL_DISABLED, "disabled");
      } else if (node_is_tag(n, "textarea")) {
          nb_install_refl(ctx, el, "name", NB_REFL_NAME, "name");
          nb_install_refl(ctx, el, "placeholder", NB_REFL_PLACEHOLDER, "placeholder");
          nb_install_refl(ctx, el, "disabled", NB_REFL_DISABLED, "disabled");
          nb_install_refl(ctx, el, "readOnly", NB_REFL_READONLY, "readOnly");
          nb_install_refl(ctx, el, "required", NB_REFL_REQUIRED, "required");
      } else if (node_is_tag(n, "select")) {
          nb_install_refl(ctx, el, "name", NB_REFL_NAME, "name");
          nb_install_refl(ctx, el, "disabled", NB_REFL_DISABLED, "disabled");
          nb_install_refl(ctx, el, "required", NB_REFL_REQUIRED, "required");
          nb_install_refl(ctx, el, "multiple", NB_REFL_MULTIPLE, "multiple");
      } else if (node_is_tag(n, "option")) {
          nb_install_refl(ctx, el, "disabled", NB_REFL_DISABLED, "disabled");
      }
      /* ValidityState + constraint-validation methods (2026-12-12). */
      if (node_is_tag(n, "input") || node_is_tag(n, "textarea") || node_is_tag(n, "select")) {
          JSAtom nm = JS_NewAtom(ctx, "validity");
          JS_DefinePropertyGetSet(ctx, el, nm,
              JS_NewCFunction(ctx, nb_el_validity_get, "get validity", 0), JS_UNDEFINED,
              JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
          JS_FreeAtom(ctx, nm);
          nm = JS_NewAtom(ctx, "validationMessage");
          JS_DefinePropertyGetSet(ctx, el, nm,
              JS_NewCFunction(ctx, nb_el_validity_msg_get, "get validationMessage", 0), JS_UNDEFINED,
              JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
          JS_FreeAtom(ctx, nm);
          JS_SetPropertyStr(ctx, el, "setCustomValidity", JS_NewCFunction(ctx, nb_el_set_custom_validity, "setCustomValidity", 1));
          JS_SetPropertyStr(ctx, el, "checkValidity", JS_NewCFunction(ctx, nb_el_check_validity, "checkValidity", 0));
          JS_SetPropertyStr(ctx, el, "reportValidity", JS_NewCFunction(ctx, nb_el_check_validity, "reportValidity", 0));
      } else if (node_is_tag(n, "form")) {
          JS_SetPropertyStr(ctx, el, "checkValidity", JS_NewCFunction(ctx, nb_el_check_validity, "checkValidity", 0));
          JS_SetPropertyStr(ctx, el, "reportValidity", JS_NewCFunction(ctx, nb_el_check_validity, "reportValidity", 0));
          nb_install_refl(ctx, el, "action", NB_REFL_ACTION, "action");
          nb_install_refl(ctx, el, "method", NB_REFL_METHOD, "method");
          nb_install_refl(ctx, el, "enctype", NB_REFL_ENCTYPE, "enctype");
          nb_install_refl(ctx, el, "name", NB_REFL_NAME, "name");
          nb_install_refl(ctx, el, "noValidate", NB_REFL_NOVALIDATE, "noValidate");
      }
      /* select/option state (2026-10-05): selectedIndex on the dropdown,
       * selected on the option. Both are registered per-node by tag so a
       * page's `typeof sel.selectedIndex` feature-detects honestly. */
      if (node_is_tag(n, "select")) {
          JSAtom nm = JS_NewAtom(ctx, "selectedIndex");
          JS_DefinePropertyGetSet(ctx, el, nm,
              JS_NewCFunction(ctx, nb_sel_index_get, "get selectedIndex", 0),
              JS_NewCFunction(ctx, nb_sel_index_set, "set selectedIndex", 1),
              JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
          JS_FreeAtom(ctx, nm);
          /* options/index are VALUE properties, not methods: registering
           * them with JS_SetPropertyStr made sel.options a function, and
           * sel.options.length then answered the function's arity (0). */
          nm = JS_NewAtom(ctx, "options");
          JS_DefinePropertyGetSet(ctx, el, nm,
              JS_NewCFunction(ctx, nb_sel_options, "get options", 0), JS_UNDEFINED,
              JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
          JS_FreeAtom(ctx, nm);
          nm = JS_NewAtom(ctx, "length");
          JS_DefinePropertyGetSet(ctx, el, nm,
              JS_NewCFunction(ctx, nb_sel_length, "get length", 0), JS_UNDEFINED,
              JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
          JS_FreeAtom(ctx, nm);
      } else if (node_is_tag(n, "option")) {
          JSAtom nm = JS_NewAtom(ctx, "selected");
          JS_DefinePropertyGetSet(ctx, el, nm,
              JS_NewCFunction(ctx, nb_opt_selected_get, "get selected", 0),
              JS_NewCFunction(ctx, nb_opt_selected_set, "set selected", 1),
              JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
          JS_FreeAtom(ctx, nm);
          nm = JS_NewAtom(ctx, "index");
          JS_DefinePropertyGetSet(ctx, el, nm,
              JS_NewCFunction(ctx, nb_opt_index, "get index", 0), JS_UNDEFINED,
              JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
          JS_FreeAtom(ctx, nm);
      }

    /* classList */
    {
        JSValue cl = JS_NewObject(ctx);                /* classList */
        JS_SetPropertyStr(ctx, cl, NODEKEY, JS_NewInt32(ctx, nidx));
        JS_SetPropertyStr(ctx, cl, "__nb_attr", JS_NewString(ctx, "class"));
        JS_SetPropertyStr(ctx, cl, "add", JS_NewCFunction(ctx, nb_cl_add, "add", 1));
        JS_SetPropertyStr(ctx, cl, "remove", JS_NewCFunction(ctx, nb_cl_remove, "remove", 1));
        JS_SetPropertyStr(ctx, cl, "toggle", JS_NewCFunction(ctx, nb_cl_toggle, "toggle", 1));
        JS_SetPropertyStr(ctx, cl, "contains", JS_NewCFunction(ctx, nb_cl_contains, "contains", 1));
        JS_SetPropertyStr(ctx, cl, "item", JS_NewCFunction(ctx, nb_cl_item, "item", 1));
        JS_SetPropertyStr(ctx, cl, "values", JS_NewCFunction(ctx, nb_cl_values, "values", 0));
        JS_SetPropertyStr(ctx, cl, "keys", JS_NewCFunction(ctx, nb_cl_keys, "keys", 0));
        JS_SetPropertyStr(ctx, cl, "entries", JS_NewCFunction(ctx, nb_cl_entries, "entries", 0));
        JS_SetPropertyStr(ctx, cl, "forEach", JS_NewCFunction(ctx, nb_cl_forEach, "forEach", 1));
        {
            JSValue g2 = JS_GetGlobalObject(ctx);
            JSValue Sym2 = JS_GetPropertyStr(ctx, g2, "Symbol");
            JSValue symIt2 = JS_GetPropertyStr(ctx, Sym2, "iterator");
            if (JS_IsSymbol(symIt2)) {
                JSAtom ia2 = JS_ValueToAtom(ctx, symIt2);
                JS_SetProperty(ctx, cl, ia2, JS_NewCFunction(ctx, nb_cl_values, "[Symbol.iterator]", 0));
                JS_FreeAtom(ctx, ia2);
            }
            JS_FreeValue(ctx, symIt2); JS_FreeValue(ctx, Sym2); JS_FreeValue(ctx, g2);
        }
        {
            JSValue cls = get_global_attr(ctx, "DOMTokenList");
            JSValue proto = JS_GetPropertyStr(ctx, cls, "prototype");
            if (JS_IsObject(proto)) JS_SetPrototype(ctx, cl, proto);
            JS_FreeValue(ctx, proto);
            JS_FreeValue(ctx, cls);
        }
        JS_SetPropertyStr(ctx, el, "classList", cl);
    }
    /* reflected DOMTokenLists */
    if (n->tag && n->tag[0]) {
        const char *tl_attr = NULL;
        const char *tl_prop = NULL;
        if (strcmp(n->tag, "a") == 0 || strcmp(n->tag, "area") == 0 || strcmp(n->tag, "link") == 0) {
            int ok_ns = (!n->ns || strcmp(n->ns, "http://www.w3.org/1999/xhtml") == 0);
            if (strcmp(n->tag, "a") == 0) {
                ok_ns = ok_ns || (n->ns && (strcmp(n->ns, "http://www.w3.org/2000/svg") == 0 || strcmp(n->ns, "http://www.w3.org/1998/Math/MathML") == 0));
            }
            if (ok_ns) { tl_attr = "rel"; tl_prop = "relList"; }
        }
        if (tl_attr && tl_prop) {
            JSValue tl = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, tl, NODEKEY, JS_NewInt32(ctx, nidx));
            JS_SetPropertyStr(ctx, tl, "__nb_attr", JS_NewString(ctx, tl_attr));
            JS_SetPropertyStr(ctx, tl, "add", JS_NewCFunction(ctx, nb_cl_add, "add", 1));
            JS_SetPropertyStr(ctx, tl, "remove", JS_NewCFunction(ctx, nb_cl_remove, "remove", 1));
            JS_SetPropertyStr(ctx, tl, "toggle", JS_NewCFunction(ctx, nb_cl_toggle, "toggle", 1));
            JS_SetPropertyStr(ctx, tl, "contains", JS_NewCFunction(ctx, nb_cl_contains, "contains", 1));
            JS_SetPropertyStr(ctx, tl, "item", JS_NewCFunction(ctx, nb_cl_item, "item", 1));
            JSValue cls = get_global_attr(ctx, "DOMTokenList");
            JSValue proto = JS_GetPropertyStr(ctx, cls, "prototype");
            if (JS_IsObject(proto)) JS_SetPrototype(ctx, tl, proto);
            JS_FreeValue(ctx, proto); JS_FreeValue(ctx, cls);
            JS_SetPropertyStr(ctx, el, tl_prop, tl);
        }
        if ((!n->ns || strcmp(n->ns, "http://www.w3.org/1999/xhtml") == 0) && strcmp(n->tag, "output") == 0) {
            JSValue tl = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, tl, NODEKEY, JS_NewInt32(ctx, nidx));
            JS_SetPropertyStr(ctx, tl, "__nb_attr", JS_NewString(ctx, "for"));
            JS_SetPropertyStr(ctx, tl, "add", JS_NewCFunction(ctx, nb_cl_add, "add", 1));
            JS_SetPropertyStr(ctx, tl, "remove", JS_NewCFunction(ctx, nb_cl_remove, "remove", 1));
            JS_SetPropertyStr(ctx, tl, "toggle", JS_NewCFunction(ctx, nb_cl_toggle, "toggle", 1));
            JS_SetPropertyStr(ctx, tl, "contains", JS_NewCFunction(ctx, nb_cl_contains, "contains", 1));
            JS_SetPropertyStr(ctx, tl, "item", JS_NewCFunction(ctx, nb_cl_item, "item", 1));
            JSValue cls = get_global_attr(ctx, "DOMTokenList");
            JSValue proto = JS_GetPropertyStr(ctx, cls, "prototype");
            if (JS_IsObject(proto)) JS_SetPrototype(ctx, tl, proto);
            JS_FreeValue(ctx, proto); JS_FreeValue(ctx, cls);
            JS_SetPropertyStr(ctx, el, "htmlFor", tl);
        }
        if ((!n->ns || strcmp(n->ns, "http://www.w3.org/1999/xhtml") == 0) && strcmp(n->tag, "iframe") == 0) {
            JSValue tl = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, tl, NODEKEY, JS_NewInt32(ctx, nidx));
            JS_SetPropertyStr(ctx, tl, "__nb_attr", JS_NewString(ctx, "sandbox"));
            JS_SetPropertyStr(ctx, tl, "add", JS_NewCFunction(ctx, nb_cl_add, "add", 1));
            JS_SetPropertyStr(ctx, tl, "remove", JS_NewCFunction(ctx, nb_cl_remove, "remove", 1));
            JS_SetPropertyStr(ctx, tl, "toggle", JS_NewCFunction(ctx, nb_cl_toggle, "toggle", 1));
            JS_SetPropertyStr(ctx, tl, "contains", JS_NewCFunction(ctx, nb_cl_contains, "contains", 1));
            JS_SetPropertyStr(ctx, tl, "item", JS_NewCFunction(ctx, nb_cl_item, "item", 1));
            JSValue cls = get_global_attr(ctx, "DOMTokenList");
            JSValue proto = JS_GetPropertyStr(ctx, cls, "prototype");
            if (JS_IsObject(proto)) JS_SetPrototype(ctx, tl, proto);
            JS_FreeValue(ctx, proto); JS_FreeValue(ctx, cls);
            JS_SetPropertyStr(ctx, el, "sandbox", tl);
        }
        if ((!n->ns || strcmp(n->ns, "http://www.w3.org/1999/xhtml") == 0) && strcmp(n->tag, "link") == 0) {
            JSValue tl = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, tl, NODEKEY, JS_NewInt32(ctx, nidx));
            JS_SetPropertyStr(ctx, tl, "__nb_attr", JS_NewString(ctx, "sizes"));
            JS_SetPropertyStr(ctx, tl, "add", JS_NewCFunction(ctx, nb_cl_add, "add", 1));
            JS_SetPropertyStr(ctx, tl, "remove", JS_NewCFunction(ctx, nb_cl_remove, "remove", 1));
            JS_SetPropertyStr(ctx, tl, "toggle", JS_NewCFunction(ctx, nb_cl_toggle, "toggle", 1));
            JS_SetPropertyStr(ctx, tl, "contains", JS_NewCFunction(ctx, nb_cl_contains, "contains", 1));
            JS_SetPropertyStr(ctx, tl, "item", JS_NewCFunction(ctx, nb_cl_item, "item", 1));
            JSValue cls = get_global_attr(ctx, "DOMTokenList");
            JSValue proto = JS_GetPropertyStr(ctx, cls, "prototype");
            if (JS_IsObject(proto)) JS_SetPrototype(ctx, tl, proto);
            JS_FreeValue(ctx, proto); JS_FreeValue(ctx, cls);
            JS_SetPropertyStr(ctx, el, "sizes", tl);
        }
    }
    /* dataset (DOMStringMap over data-* attributes) */
    JS_SetPropertyStr(ctx, el, "dataset", nb_ds_make(ctx, n, nidx));

    /* cache wrapper in the identity map so later push_node calls return the
     * same object (map originally FIXED a self-storing bug: the old code
     * stored the wrapper into itself -> identity broke). */
    JS_SetPropertyUint32(ctx, map, (uint32_t)nidx, JS_DupValue(ctx, el));
    JS_FreeValue(ctx, map);
    /* customElements upgrade-on-creation (2026-09-20): elements built at
     * runtime (createElement/appendChild/innerHTML after classes define) get
     * the registered class + lifecycle like a browser; hyphenated tags only. */
    if (n->tag && strchr(n->tag, '-'))
        ce_upgrade_node_if_registered(ctx, el, n);
    return el;
}
