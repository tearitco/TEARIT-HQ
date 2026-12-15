/* nb_worker_install_list_classes.c - NodeList/HTMLCollection global installs (mechanical extract, single-TU include) */
        /* List classes (2026-11-09): NodeList/HTMLCollection prototypes
           carry item(); query results are arrays with these prototypes set.
           2026-11-13: add forEach and @@iterator (Array-like collection compat).
           2026-12-10: HTMLCollection must NOT carry forEach/values/entries
           (DOM spec; WPT HTMLCollection-iterator asserts absence). NodeList
           keeps forEach per spec. @@iterator stays on both. */
        {
            JSValue Arr = JS_GetPropertyStr(ctx, g, "Array");
            JSValue ArrP = JS_GetPropertyStr(ctx, Arr, "prototype");
            JSValue arrForEach = JS_GetPropertyStr(ctx, ArrP, "forEach");
            JSValue Sym = JS_GetPropertyStr(ctx, g, "Symbol");
            JSValue symIter = JS_GetPropertyStr(ctx, Sym, "iterator");
            JSValue symToStringTag = JS_GetPropertyStr(ctx, Sym, "toStringTag");
            JSValue arrIter = JS_UNDEFINED;
            JSAtom iterAtom = JS_ATOM_NULL;
            JSAtom tstAtom = JS_ATOM_NULL;
            if (JS_IsSymbol(symIter)) {
                iterAtom = JS_ValueToAtom(ctx, symIter);
                arrIter = JS_GetProperty(ctx, ArrP, iterAtom);
            }
            if (JS_IsSymbol(symToStringTag)) tstAtom = JS_ValueToAtom(ctx, symToStringTag);

            f = add_class(ctx, "NodeList", JS_UNDEFINED);
            p = JS_GetPropertyStr(ctx, f, "prototype");
            /* NodeList.prototype extends %Array.prototype% (DOM spec):
               map/filter/join etc. resolve through it, and species
               creation falls back to a real Array for non-array
               constructors. Without this, array methods on a NodeList
               (e.g. testharness format_value calling .map) throw. */
            JS_SetPrototype(ctx, p, ArrP);
            JS_SetPropertyStr(ctx, p, "constructor", JS_DupValue(ctx, f));
            JS_SetPropertyStr(ctx, p, "item", JS_NewCFunction(ctx, nb_list_item, "item", 1));
            {
                JSAtom ln = JS_NewAtom(ctx, "length");
                JS_DefinePropertyGetSet(ctx, p, ln, JS_NewCFunction(ctx, nb_list_length, "get length", 0), JS_UNDEFINED, JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE);
                JS_FreeAtom(ctx, ln);
            }
            if (JS_IsFunction(ctx, arrForEach))
                JS_SetPropertyStr(ctx, p, "forEach", JS_DupValue(ctx, arrForEach));
            /* keys/values/entries: same Array.prototype identity the
               forEach copy above already provides (WPT Node-childNodes
               asserts list.keys === Array.prototype.keys). */
            {
                const char *iter_names[] = {"keys", "values", "entries", NULL};
                for (int i = 0; iter_names[i]; i++) {
                    JSValue fn = JS_GetPropertyStr(ctx, ArrP, iter_names[i]);
                    if (JS_IsFunction(ctx, fn)) JS_SetPropertyStr(ctx, p, iter_names[i], JS_DupValue(ctx, fn));
                    JS_FreeValue(ctx, fn);
                }
            }
            if (iterAtom != JS_ATOM_NULL && JS_IsFunction(ctx, arrIter))
                JS_SetProperty(ctx, p, iterAtom, JS_DupValue(ctx, arrIter));
            if (tstAtom != JS_ATOM_NULL)
                JS_DefinePropertyValue(ctx, p, tstAtom, JS_NewString(ctx, "NodeList"), JS_PROP_HAS_VALUE | JS_PROP_CONFIGURABLE);
            JS_FreeValue(ctx, p);
            JS_SetPropertyStr(ctx, g, "NodeList", f);

            f = add_class(ctx, "HTMLCollection", JS_UNDEFINED);
            p = JS_GetPropertyStr(ctx, f, "prototype");
            JS_SetPropertyStr(ctx, p, "constructor", JS_DupValue(ctx, f));
            JS_SetPropertyStr(ctx, p, "item", JS_NewCFunction(ctx, nb_list_item, "item", 1));
            JS_SetPropertyStr(ctx, p, "namedItem", JS_NewCFunction(ctx, nb_list_namedItem, "namedItem", 1));
            {
                JSAtom ln = JS_NewAtom(ctx, "length");
                JS_DefinePropertyGetSet(ctx, p, ln, JS_NewCFunction(ctx, nb_list_length, "get length", 0), JS_UNDEFINED, JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE);
                JS_FreeAtom(ctx, ln);
            }
            /* NO forEach on HTMLCollection (spec + WPT). */
            if (iterAtom != JS_ATOM_NULL && JS_IsFunction(ctx, arrIter))
                JS_SetProperty(ctx, p, iterAtom, JS_DupValue(ctx, arrIter));
            if (tstAtom != JS_ATOM_NULL)
                JS_DefinePropertyValue(ctx, p, tstAtom, JS_NewString(ctx, "HTMLCollection"), JS_PROP_HAS_VALUE | JS_PROP_CONFIGURABLE);
            JS_FreeValue(ctx, p);
            JS_SetPropertyStr(ctx, g, "HTMLCollection", f);

            if (iterAtom != JS_ATOM_NULL) JS_FreeAtom(ctx, iterAtom);
            if (tstAtom != JS_ATOM_NULL) JS_FreeAtom(ctx, tstAtom);
            JS_FreeValue(ctx, arrIter);
            JS_FreeValue(ctx, symToStringTag);
            JS_FreeValue(ctx, symIter);
            JS_FreeValue(ctx, Sym);
            JS_FreeValue(ctx, arrForEach);
            JS_FreeValue(ctx, ArrP);
            JS_FreeValue(ctx, Arr);
        }
