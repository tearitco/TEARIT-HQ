/* nb_worker_install_dom_exports.c - Document/Animation prototypes and global DOM exports (mechanical extract, single-TU include) */
    JSValue Dp = JS_NewObject(ctx);
    JS_SetPrototype(ctx, Dp, Np);
    /* Live document's childNodes: the prelude document object has no
       push_node accessors, so expose the shared getter on the prototype
       (fake docs keep their own childNodes array, shadowing this). */
    {
        JSAtom cn = JS_NewAtom(ctx, "childNodes");
        JS_DefinePropertyGetSet(ctx, Dp, cn, JS_NewCFunction(ctx, nb_el_childNodes, "get childNodes", 0), JS_UNDEFINED,
                                JS_PROP_HAS_GET | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, cn);
    }
    {   /* ParentNode on Document (WPT ParentNode-properties): the mixin
           getters live on Element.prototype, which Document does not
           inherit; install them here with document-aware receivers. */
        struct { const char *name; JSValue (*fn)(JSContext *, JSValueConst, int, JSValueConst *); } pnav[] = {
            {"children", nb_el_children},
            {"firstElementChild", nb_el_firstElementChild},
            {"lastElementChild", nb_el_lastElementChild},
            {"childElementCount", nb_el_childElementCount},
        };
        for (size_t i = 0; i < sizeof(pnav) / sizeof(pnav[0]); i++) {
            JSAtom an = JS_NewAtom(ctx, pnav[i].name);
            JS_DefinePropertyGetSet(ctx, Dp, an, JS_NewCFunction(ctx, pnav[i].fn, pnav[i].name, 0), JS_UNDEFINED,
                                    JS_PROP_HAS_GET | JS_PROP_CONFIGURABLE);
            JS_FreeAtom(ctx, an);
        }
    }
    {   /* document.styleSheets (see nb_doc_styleSheets) */
        JSAtom sn = JS_NewAtom(ctx, "styleSheets");
        JS_DefinePropertyGetSet(ctx, Dp, sn, JS_NewCFunction(ctx, nb_doc_styleSheets, "get styleSheets", 0), JS_UNDEFINED,
                                JS_PROP_HAS_GET | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, sn);
    }
    {   /* document.fonts (FontFaceSet stub; see nb_doc_fonts) */
        JSAtom fn2 = JS_NewAtom(ctx, "fonts");
        JS_DefinePropertyGetSet(ctx, Dp, fn2, JS_NewCFunction(ctx, nb_doc_fonts, "get fonts", 0), JS_UNDEFINED,
                                JS_PROP_HAS_GET | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, fn2);
    }
    JS_SetPropertyStr(ctx, Dp, "hasFocus", JS_NewCFunction(ctx, nb_doc_hasFocus, "hasFocus", 0));
    JS_SetPropertyStr(ctx, Dp, "getAnimations", JS_NewCFunction(ctx, nb_el_getAnimations, "getAnimations", 0));
    JS_SetPropertyStr(ctx, Dp, "elementsFromPoint", JS_NewCFunction(ctx, nb_doc_elementsFromPoint, "elementsFromPoint", 2));
    JS_SetPropertyStr(ctx, Dp, "elementFromPoint", JS_NewCFunction(ctx, nb_doc_elementFromPoint, "elementFromPoint", 2));
    JS_SetPropertyStr(ctx, Dp, "constructor", JS_DupValue(ctx, Df));
    JS_SetPropertyStr(ctx, Dp, "append", JS_NewCFunction(ctx, nb_el_append_js, "append", 0));
    JS_SetPropertyStr(ctx, Dp, "prepend", JS_NewCFunction(ctx, nb_el_prepend_js, "prepend", 0));
    JS_SetPropertyStr(ctx, Dp, "replaceChildren", JS_NewCFunction(ctx, nb_el_replaceChildren_js, "replaceChildren", 0));
    JS_SetPropertyStr(ctx, Dp, "querySelector", JS_NewCFunction(ctx, nb_dom_querySelector, "querySelector", 1));
    JS_SetPropertyStr(ctx, Dp, "querySelectorAll", JS_NewCFunction(ctx, nb_dom_querySelectorAll, "querySelectorAll", 1));
    JS_SetPropertyStr(ctx, Dp, "getElementById", JS_NewCFunction(ctx, nb_dom_getElementById, "getElementById", 1));
    JS_SetPropertyStr(ctx, Dp, "getElementsByTagName", JS_NewCFunction(ctx, nb_dom_getElementsByTagName, "getElementsByTagName", 1));
    JS_SetPropertyStr(ctx, Dp, "getElementsByTagNameNS", JS_NewCFunction(ctx, nb_dom_getElementsByTagNameNS, "getElementsByTagNameNS", 2));
    JS_SetPropertyStr(ctx, Dp, "getElementsByClassName", JS_NewCFunction(ctx, nb_dom_getElementsByClassName, "getElementsByClassName", 1));
    JS_SetPropertyStr(ctx, Dp, "getElementsByName", JS_NewCFunction(ctx, nb_dom_getElementsByName, "getElementsByName", 1));
    JS_SetPropertyStr(ctx, Df, "prototype", JS_DupValue(ctx, Dp));
    JSValue Ap = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, Ap, "constructor", JS_DupValue(ctx, Af));
    JS_SetPropertyStr(ctx, Af, "prototype", JS_DupValue(ctx, Ap));

    JSValue g = JS_GetGlobalObject(ctx);
    JSValue holder = JS_NewObject(ctx);
    JS_SetPropertyUint32(ctx, holder, PROTO_EL, JS_DupValue(ctx, Hp));
    JS_SetPropertyUint32(ctx, holder, PROTO_TEXT, JS_DupValue(ctx, Tp));
    JS_SetPropertyUint32(ctx, holder, PROTO_DOC, JS_DupValue(ctx, Dp));
    JS_SetPropertyUint32(ctx, holder, PROTO_COMMENT, JS_DupValue(ctx, Cp));
    JS_SetPropertyStr(ctx, g, PROTONAME, holder);

    JS_SetPropertyStr(ctx, g, "EventTarget", ETf);
    JS_SetPropertyStr(ctx, g, "Node", Nf);
    JS_SetPropertyStr(ctx, g, "Element", Ef);
    JS_SetPropertyStr(ctx, g, "HTMLElement", Hf);
    JS_SetPropertyStr(ctx, g, "SVGElement", Sf);
    JS_SetPropertyStr(ctx, g, "CharacterData", CDf);
    JS_SetPropertyStr(ctx, g, "Text", Tf);
    JS_SetPropertyStr(ctx, g, "Comment", Cf);
    JS_SetPropertyStr(ctx, g, "Document", Df);
    {
        JSValue XDf = JS_NewCFunction2(ctx, class_noop, "XMLDocument", 0, JS_CFUNC_constructor, 0);
        JSValue XDp = JS_NewObject(ctx);
        JS_SetPrototype(ctx, XDp, Dp);
        JS_SetPropertyStr(ctx, XDp, "constructor", JS_DupValue(ctx, XDf));
        JS_SetPropertyStr(ctx, XDf, "prototype", JS_DupValue(ctx, XDp));
        JS_FreeValue(ctx, XDp);
        JS_SetPropertyStr(ctx, g, "XMLDocument", XDf);
    }
    JS_SetPropertyStr(ctx, g, "Animation", Af);
    /* WAAPI classes (2026-12-13): working Animation/KeyframeEffect in C
     * (the Af stub above has no finished promise; pages awaiting it
     * hung silently). Installed after Af so these win. */
    JS_SetPropertyStr(ctx, g, "Animation", JS_NewCFunction2(ctx, nb_animation_ctor, "Animation", 1, JS_CFUNC_constructor, 0));
    JS_SetPropertyStr(ctx, g, "KeyframeEffect", JS_NewCFunction2(ctx, nb_keyframe_effect_ctor, "KeyframeEffect", 2, JS_CFUNC_constructor, 0));
