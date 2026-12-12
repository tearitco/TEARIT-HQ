/* nb_worker_install_domtokenlist.c - DOMTokenList global install (mechanical extract, single-TU include) */
        f = add_class(ctx, "DOMTokenList", JS_UNDEFINED);
        p = JS_GetPropertyStr(ctx, f, "prototype");
        JS_SetPropertyStr(ctx, p, "constructor", JS_DupValue(ctx, f));
        JS_SetPropertyStr(ctx, p, "item", JS_NewCFunction(ctx, nb_cl_item, "item", 1));
        JS_SetPropertyStr(ctx, p, "toString", JS_NewCFunction(ctx, nb_cl_toString, "toString", 0));
        JS_SetPropertyStr(ctx, p, "values", JS_NewCFunction(ctx, nb_cl_values, "values", 0));
        JS_SetPropertyStr(ctx, p, "keys", JS_NewCFunction(ctx, nb_cl_keys, "keys", 0));
        JS_SetPropertyStr(ctx, p, "entries", JS_NewCFunction(ctx, nb_cl_entries, "entries", 0));
        JS_SetPropertyStr(ctx, p, "forEach", JS_NewCFunction(ctx, nb_cl_forEach, "forEach", 1));
        {
            JSAtom nm = JS_NewAtom(ctx, "length");
            JS_DefinePropertyGetSet(ctx, p, nm,
                JS_NewCFunction(ctx, nb_cl_length, "get length", 0), JS_UNDEFINED,
                JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
            JS_FreeAtom(ctx, nm);
        }
        {
            JSValue g3 = JS_GetGlobalObject(ctx);
            JSValue symCtor3 = JS_GetPropertyStr(ctx, g3, "Symbol");
            JSValue itSym = JS_GetPropertyStr(ctx, symCtor3, "iterator");
            if (JS_IsSymbol(itSym)) {
                JSAtom ia3 = JS_ValueToAtom(ctx, itSym);
                JS_SetProperty(ctx, p, ia3, JS_NewCFunction(ctx, nb_cl_values, "[Symbol.iterator]", 0));
                JS_FreeAtom(ctx, ia3);
            }
            JS_FreeValue(ctx, itSym);
            JS_FreeValue(ctx, symCtor3);
            JS_FreeValue(ctx, g3);
        }
        {
            JSAtom nm = JS_NewAtom(ctx, "value");
            JS_DefinePropertyGetSet(ctx, p, nm,
                JS_NewCFunction(ctx, nb_cl_value_get, "get value", 0),
                JS_NewCFunction(ctx, nb_cl_value_set, "set value", 1),
                JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
            JS_FreeAtom(ctx, nm);
        }
        {
            JSValue g2 = JS_GetGlobalObject(ctx);
            JSValue symCtor = JS_GetPropertyStr(ctx, g2, "Symbol");
            JSValue toStringTag = JS_GetPropertyStr(ctx, symCtor, "toStringTag");
            JSAtom symAtom = JS_ValueToAtom(ctx, toStringTag);
            JS_DefinePropertyValue(ctx, p, symAtom, JS_NewString(ctx, "DOMTokenList"), JS_PROP_CONFIGURABLE);
            JS_FreeAtom(ctx, symAtom);
            JS_FreeValue(ctx, toStringTag);
            JS_FreeValue(ctx, symCtor);
            JS_FreeValue(ctx, g2);
        }
        JS_FreeValue(ctx, p);
        JS_SetPropertyStr(ctx, g, "DOMTokenList", f);
