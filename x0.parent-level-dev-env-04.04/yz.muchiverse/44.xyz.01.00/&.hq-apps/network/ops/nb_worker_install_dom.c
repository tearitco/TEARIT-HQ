/* nb_worker_install_dom.c - DOM installation helper (mechanical extract, single-TU include) */
static void install_dom(JSContext *ctx) {
    install_dom_classes(ctx);
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue doc = JS_GetPropertyStr(ctx, g, "document");
    if (JS_IsObject(doc)) {
        JS_SetPropertyStr(ctx, doc, "getElementById", JS_NewCFunction(ctx, nb_dom_getElementById, "getElementById", 1));
        JS_SetPropertyStr(ctx, doc, "getElementsByTagName", JS_NewCFunction(ctx, nb_dom_getElementsByTagName, "getElementsByTagName", 1));
        JS_SetPropertyStr(ctx, doc, "getElementsByTagNameNS", JS_NewCFunction(ctx, nb_dom_getElementsByTagNameNS, "getElementsByTagNameNS", 2));
        JS_SetPropertyStr(ctx, doc, "querySelector", JS_NewCFunction(ctx, nb_dom_querySelector, "querySelector", 1));
        JS_SetPropertyStr(ctx, doc, "querySelectorAll", JS_NewCFunction(ctx, nb_dom_querySelectorAll, "querySelectorAll", 1));
        JS_SetPropertyStr(ctx, doc, "createTreeWalker", JS_NewCFunction(ctx, nb_doc_createTreeWalker, "createTreeWalker", 1));
        JS_SetPropertyStr(ctx, doc, "createRange", JS_NewCFunction(ctx, nb_dom_createRange, "createRange", 0));
        JS_SetPropertyStr(ctx, doc, "getSelection", JS_NewCFunction(ctx, nb_win_getSelection, "getSelection", 0));
        nb_install_doc_factories(ctx, doc);
        nb_install_doc_metadata(ctx, doc, "text/html", g_href);
        JS_SetPropertyStr(ctx, doc, "ownerDocument", JS_NULL);
        {
            /* Prefer the PARSED doctype node as document.doctype (identity
               with document.childNodes[0] via the push_node cache);
               synthetic object only when the page had no <!DOCTYPE>. */
            JSValue dt;
            NbNode *dtn = NULL;
            if (g_dom_root) {
                for (NbNode *c = g_dom_root->first_child; c; c = c->next_sibling)
                    if (c->tag && !strcmp(c->tag, "#doctype")) { dtn = c; break; }
            }
            if (dtn) {
                /* parser stores name\0publicId\0systemId in text (text_len
                 * spans all segments; C-string reads stop at the name) */
                const char *dt_name = dtn->text ? dtn->text : "html";
                const char *dt_pub = "", *dt_sys = "";
                if (dtn->text && dtn->text_len > strlen(dt_name) + 1) {
                    const char *seg = dtn->text + strlen(dt_name) + 1;
                    dt_pub = seg;
                    size_t remain = dtn->text_len - (size_t)(seg - dtn->text);
                    const char *nul = memchr(seg, 0, remain);
                    if (nul && (size_t)(nul - seg) + 1 < remain)
                        dt_sys = nul + 1;
                }
                dt = push_node(ctx, dtn);
                JS_SetPropertyStr(ctx, dt, "nodeType", JS_NewInt32(ctx, 10));
                JS_SetPropertyStr(ctx, dt, "name", JS_NewString(ctx, dt_name));
                JS_SetPropertyStr(ctx, dt, "nodeName", JS_NewString(ctx, dt_name));
                JS_SetPropertyStr(ctx, dt, "publicId", JS_NewString(ctx, dt_pub));
                JS_SetPropertyStr(ctx, dt, "systemId", JS_NewString(ctx, dt_sys));
            } else {
            dt = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, dt, "nodeType", JS_NewInt32(ctx, 10));
            JS_SetPropertyStr(ctx, dt, "nodeName", JS_NewString(ctx, "html"));
            JS_SetPropertyStr(ctx, dt, "name", JS_NewString(ctx, "html"));
            JS_SetPropertyStr(ctx, dt, "publicId", JS_NewString(ctx, ""));
            JS_SetPropertyStr(ctx, dt, "systemId", JS_NewString(ctx, ""));
            {
                JSAtom nm = JS_NewAtom(ctx, "textContent");
                JS_DefinePropertyGetSet(ctx, dt, nm,
                    JS_NewCFunction(ctx, nb_live_doc_textContent_get, "get textContent", 0),
                    JS_NewCFunction(ctx, nb_live_doc_textContent_set, "set textContent", 1),
                    JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_CONFIGURABLE);
                JS_FreeAtom(ctx, nm);
            }
            }
            {   /* define, not set: Node.prototype ownerDocument is a
                   setter-less accessor that swallows plain assignment */
                JSAtom oa = JS_NewAtom(ctx, "ownerDocument");
                JS_DefinePropertyValue(ctx, dt, oa, JS_DupValue(ctx, doc),
                                       JS_PROP_HAS_VALUE | JS_PROP_WRITABLE | JS_PROP_CONFIGURABLE | JS_PROP_ENUMERABLE);
                JS_FreeAtom(ctx, oa);
            }
            {
                JSValue glob2 = JS_GetGlobalObject(ctx);
                JSValue dt_ctor2 = JS_GetPropertyStr(ctx, glob2, "DocumentType");
                JSValue dp2 = JS_GetPropertyStr(ctx, dt_ctor2, "prototype");
                if (JS_IsObject(dp2)) JS_SetPrototype(ctx, dt, dp2);
                JS_FreeValue(ctx, dp2);
                JS_FreeValue(ctx, dt_ctor2);
                JS_FreeValue(ctx, glob2);
            }
            JS_SetPropertyStr(ctx, dt, "appendChild", JS_NewCFunction(ctx, nb_doctype_appendChild_throw, "appendChild", 1));
            JS_SetPropertyStr(ctx, doc, "doctype", dt);
        }
        {
            /* CFunction2 constructors carry no "prototype" object, so
             * DocumentFragment.prototype read undefined (WPT
             * DocumentFragment-getElementById). Give it one, chained to
             * Node.prototype, with getElementById (instances still carry
             * their own from the fragment wrapper). */
            JSValue df = JS_NewCFunction2(ctx, nb_dom_createDocumentFragment, "DocumentFragment", 0, JS_CFUNC_constructor, 0);
            JSValue dfp = JS_NewObject(ctx);
            JSValue nctor = JS_GetPropertyStr(ctx, g, "Node");
            JSValue npr = JS_IsObject(nctor) ? JS_GetPropertyStr(ctx, nctor, "prototype") : JS_UNDEFINED;
            if (JS_IsObject(npr)) JS_SetPrototype(ctx, dfp, npr);
            JS_FreeValue(ctx, npr);
            JS_FreeValue(ctx, nctor);
            JS_SetPropertyStr(ctx, dfp, "getElementById", JS_NewCFunction(ctx, nb_frag_getElementById, "getElementById", 1));
            JS_SetPropertyStr(ctx, dfp, "constructor", JS_DupValue(ctx, df));
            JS_SetPropertyStr(ctx, df, "prototype", dfp);
            JS_SetPropertyStr(ctx, g, "DocumentFragment", df);
        }
        {
            JSAtom nm = JS_NewAtom(ctx, "textContent");
            JS_DefinePropertyGetSet(ctx, doc, nm,
                JS_NewCFunction(ctx, nb_live_doc_textContent_get, "get textContent", 0),
                JS_NewCFunction(ctx, nb_live_doc_textContent_set, "set textContent", 1),
                JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
            JS_FreeAtom(ctx, nm);
        }
        JS_SetPropertyStr(ctx, doc, "getElementsByClassName", JS_NewCFunction(ctx, nb_dom_getElementsByClassName, "getElementsByClassName", 1));
        JS_SetPropertyStr(ctx, doc, "getElementsByName", JS_NewCFunction(ctx, nb_dom_getElementsByName, "getElementsByName", 1));
        {
            JSAtom nm = JS_NewAtom(ctx, "documentElement");
            JS_DefinePropertyGetSet(ctx, doc, nm, JS_NewCFunction(ctx, nb_dom_documentElement, "get documentElement", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
            JS_FreeAtom(ctx, nm);
            /* Standards-mode scrolling element is the root element. */
            nm = JS_NewAtom(ctx, "scrollingElement");
            JS_DefinePropertyGetSet(ctx, doc, nm, JS_NewCFunction(ctx, nb_dom_documentElement, "get scrollingElement", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
            JS_FreeAtom(ctx, nm);
            nm = JS_NewAtom(ctx, "scripts");
            JS_DefinePropertyGetSet(ctx, doc, nm, JS_NewCFunction(ctx, nb_doc_scripts, "get scripts", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
            JS_FreeAtom(ctx, nm);
            nm = JS_NewAtom(ctx, "images");
            JS_DefinePropertyGetSet(ctx, doc, nm, JS_NewCFunction(ctx, nb_doc_images, "get images", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
            JS_FreeAtom(ctx, nm);
            nm = JS_NewAtom(ctx, "links");
            JS_DefinePropertyGetSet(ctx, doc, nm, JS_NewCFunction(ctx, nb_doc_links, "get links", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
            JS_FreeAtom(ctx, nm);
            nm = JS_NewAtom(ctx, "forms");
            JS_DefinePropertyGetSet(ctx, doc, nm, JS_NewCFunction(ctx, nb_doc_forms, "get forms", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
            JS_FreeAtom(ctx, nm);
            nm = JS_NewAtom(ctx, "anchors");
            JS_DefinePropertyGetSet(ctx, doc, nm, JS_NewCFunction(ctx, nb_doc_linksA, "get anchors", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
            JS_FreeAtom(ctx, nm);
        }
        {
            JSAtom nm = JS_NewAtom(ctx, "body");
            JS_DefinePropertyGetSet(ctx, doc, nm, JS_NewCFunction(ctx, nb_dom_body, "get body", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
            JS_FreeAtom(ctx, nm);
        }
        {
            JSAtom nm = JS_NewAtom(ctx, "head");
            JS_DefinePropertyGetSet(ctx, doc, nm, JS_NewCFunction(ctx, nb_dom_head, "get head", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
            JS_FreeAtom(ctx, nm);
        }
        /* rung-6: document.cookie — file-backed jar. The prelude's empty-jar
         * stub is replaced by real C natives (survive across LOADs because the
         * jar is on disk; each LOAD runs a fresh heap). */
        {
            JSAtom nm = JS_NewAtom(ctx, "cookie");
            JS_DefinePropertyGetSet(ctx, doc, nm,
                JS_NewCFunction(ctx, nb_dom_cookie_get, "get cookie", 0),
                JS_NewCFunction(ctx, nb_dom_cookie_set, "set cookie", 1),
                JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
            JS_FreeAtom(ctx, nm);
        }
        JS_SetPropertyStr(ctx, doc, "referrer", JS_NewString(ctx, ""));
        JS_SetPropertyStr(ctx, doc, "domain", JS_NewString(ctx, ""));
        JS_SetPropertyStr(ctx, doc, "visibilityState", JS_NewString(ctx, "visible"));
        JS_SetPropertyStr(ctx, doc, "hidden", JS_NewBool(ctx, 0));
        JS_SetPropertyStr(ctx, doc, "readyState", JS_NewString(ctx, "complete"));
        {
            JSAtom nm = JS_NewAtom(ctx, "currentScript");
            JS_DefinePropertyGetSet(ctx, doc, nm, JS_NewCFunction(ctx, nb_doc_currentScript, "get currentScript", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
            JS_FreeAtom(ctx, nm);
        }
        JS_SetPropertyStr(ctx, doc, "createEvent",
                          JS_NewCFunction(ctx, nb_dom_createEvent, "createEvent", 1));
        JS_SetPropertyStr(ctx, doc, "addEventListener",
                          JS_NewCFunction(ctx, nb_doc_addEventListener, "addEventListener", 2));
        JS_SetPropertyStr(ctx, doc, "removeEventListener",
                          JS_NewCFunction(ctx, nb_doc_removeEventListener, "removeEventListener", 2));
        JS_SetPropertyStr(ctx, doc, "dispatchEvent",
                          JS_NewCFunction(ctx, nb_doc_dispatchEvent, "dispatchEvent", 1));
    }
    JS_FreeValue(ctx, doc);

    /* rung 6: localStorage/sessionStorage — the prelude's twin no-op stubs
     * become two real objects: localStorage (disk jar, survives LOADs) and
     * sessionStorage (in-memory, cleared per LOAD). Fresh objects are created
     * here and replace the globals (redefining a non-configurable stub prop
     * would throw). Both share the shape getItem/setItem/removeItem/clear/key
     * + a length getter. */
    {
        JSValue obj = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, obj, "getItem", JS_NewCFunction(ctx, nb_ls_getItem, "getItem", 1));
        JS_SetPropertyStr(ctx, obj, "setItem", JS_NewCFunction(ctx, nb_ls_setItem, "setItem", 2));
        JS_SetPropertyStr(ctx, obj, "removeItem", JS_NewCFunction(ctx, nb_ls_removeItem, "removeItem", 1));
        JS_SetPropertyStr(ctx, obj, "clear", JS_NewCFunction(ctx, nb_ls_clear, "clear", 0));
        JS_SetPropertyStr(ctx, obj, "key", JS_NewCFunction(ctx, nb_ls_key, "key", 1));
        {
            JSAtom nm = JS_NewAtom(ctx, "length");
            JS_DefinePropertyGetSet(ctx, obj, nm, JS_NewCFunction(ctx, nb_ls_length, "get length", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_CONFIGURABLE | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
            JS_FreeAtom(ctx, nm);
        }
        JS_SetPropertyStr(ctx, g, "localStorage", obj);
    }
    {
        JSValue obj = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, obj, "getItem", JS_NewCFunction(ctx, nb_ss_getItem, "getItem", 1));
        JS_SetPropertyStr(ctx, obj, "setItem", JS_NewCFunction(ctx, nb_ss_setItem, "setItem", 2));
        JS_SetPropertyStr(ctx, obj, "removeItem", JS_NewCFunction(ctx, nb_ss_removeItem, "removeItem", 1));
        JS_SetPropertyStr(ctx, obj, "clear", JS_NewCFunction(ctx, nb_ss_clear, "clear", 0));
        JS_SetPropertyStr(ctx, obj, "key", JS_NewCFunction(ctx, nb_ss_key, "key", 1));
        {
            JSAtom nm = JS_NewAtom(ctx, "length");
            JS_DefinePropertyGetSet(ctx, obj, nm, JS_NewCFunction(ctx, nb_ss_length, "get length", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_CONFIGURABLE | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
            JS_FreeAtom(ctx, nm);
        }
        JS_SetPropertyStr(ctx, g, "sessionStorage", obj);
    }
    /* HTMLElement pending-element wrapper (2026-12-11): ES6 CE ctors
     * (Polymer 3) must initialize THE element object; our stub ctor
     * returns a fresh twin, losing all state. When ce_upgrade flags
     * __nb_ce_pending, the base ctor returns that wrapper instead, so
     * derived `super()` chains land state on the real element. */
    {
        const char *wrap_js =
        "(function(){var O=window.HTMLElement;if(!O||O.__nbPendingWrap)return;"
        "function HTMLElement(){if(globalThis.__nb_ce_pending){var el=globalThis.__nb_ce_pending;globalThis.__nb_ce_pending=null;return el;}}"
        "HTMLElement.prototype=O.prototype;HTMLElement.__nbPendingWrap=1;window.HTMLElement=HTMLElement;})();";
        JSValue wr = JS_Eval(ctx, wrap_js, strlen(wrap_js), "<ce-pending>", JS_EVAL_TYPE_GLOBAL);
        if (JS_IsException(wr)) { JSValue ex = JS_GetException(ctx); JS_FreeValue(ctx, ex); }
        JS_FreeValue(ctx, wr);
    }
    JS_FreeValue(ctx, g);
}

