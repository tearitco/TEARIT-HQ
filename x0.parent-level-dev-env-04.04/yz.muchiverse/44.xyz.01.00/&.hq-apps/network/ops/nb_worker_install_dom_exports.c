/* nb_worker_install_dom_exports.c - Document/Animation prototypes and global DOM exports (mechanical extract, single-TU include) */
    JSValue Dp = JS_NewObject(ctx);
    JS_SetPrototype(ctx, Dp, Np);
    JS_SetPropertyStr(ctx, Dp, "constructor", JS_DupValue(ctx, Df));
    JS_SetPropertyStr(ctx, Dp, "append", JS_NewCFunction(ctx, nb_el_append_js, "append", 0));
    JS_SetPropertyStr(ctx, Dp, "prepend", JS_NewCFunction(ctx, nb_el_prepend_js, "prepend", 0));
    JS_SetPropertyStr(ctx, Dp, "replaceChildren", JS_NewCFunction(ctx, nb_el_replaceChildren_js, "replaceChildren", 0));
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
