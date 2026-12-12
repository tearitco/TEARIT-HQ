/* nb_worker_install_dom_tail.c - install_dom_classes tail and cleanup (mechanical extract, single-TU include) */
        f = add_class(ctx, "NamedNodeMap", JS_UNDEFINED);
        p = JS_GetPropertyStr(ctx, f, "prototype");
        JS_SetPropertyStr(ctx, p, "constructor", JS_DupValue(ctx, f));
        JS_SetPropertyStr(ctx, p, "item", JS_NewCFunction(ctx, nb_list_item, "item", 1));
        JS_SetPropertyStr(ctx, p, "setNamedItem", JS_NewCFunction(ctx, nbnnm_setNamedItem, "setNamedItem", 1));
        JS_SetPropertyStr(ctx, p, "removeNamedItem", JS_NewCFunction(ctx, nbnnm_removeNamedItem, "removeNamedItem", 1));
        JS_SetPropertyStr(ctx, p, "getNamedItem", JS_NewCFunction(ctx, nb_list_namedItem, "getNamedItem", 1));
        {   /* NamedNodeMap is iterable over its Attrs (for..of in Polymer/
               kevlar ctor bodies iterates el.attributes) - borrow
               Array.prototype[Symbol.iterator] like NodeList does. */
            JSValue Arr2 = JS_GetPropertyStr(ctx, g, "Array");
            JSValue ArrP2 = JS_GetPropertyStr(ctx, Arr2, "prototype");
            JSValue Sym2 = JS_GetPropertyStr(ctx, g, "Symbol");
            JSValue symIt2 = JS_GetPropertyStr(ctx, Sym2, "iterator");
            if (JS_IsSymbol(symIt2)) {
                JSAtom ia2 = JS_ValueToAtom(ctx, symIt2);
                JSValue itfn = JS_GetProperty(ctx, ArrP2, ia2);
                if (JS_IsFunction(ctx, itfn)) JS_SetProperty(ctx, p, ia2, itfn);
                else JS_FreeValue(ctx, itfn);
                JS_FreeAtom(ctx, ia2);
            }
            JS_FreeValue(ctx, symIt2);
            JS_FreeValue(ctx, Sym2);
            JS_FreeValue(ctx, ArrP2);
            JS_FreeValue(ctx, Arr2);
        }
        JS_FreeValue(ctx, p);
        JS_SetPropertyStr(ctx, g, "NamedNodeMap", f);
        f = add_class(ctx, "MutationRecord", JS_UNDEFINED);
        p = JS_GetPropertyStr(ctx, f, "prototype");
        JS_SetPropertyStr(ctx, p, "constructor", JS_DupValue(ctx, f));
        JS_FreeValue(ctx, p);
        JS_SetPropertyStr(ctx, g, "MutationRecord", f);
        JS_SetPropertyStr(ctx, g, "Image", JS_NewCFunction2(ctx, nb_image_ctor, "Image", 0, JS_CFUNC_constructor, 0));
    }

    JS_FreeValue(ctx, g);
    /* the constructor function refs were consumed by JS_SetPropertyStr on the
     * global; the prototype objects are still ours (dups chain/holder). */
    JS_FreeValue(ctx, Ap);
    JS_FreeValue(ctx, Dp);
    JS_FreeValue(ctx, Tp);
    JS_FreeValue(ctx, Sp);
    JS_FreeValue(ctx, Hp);
    JS_FreeValue(ctx, Ep);
    JS_FreeValue(ctx, Np);
    JS_FreeValue(ctx, ETp);
}
