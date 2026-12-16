/* nb_worker_install_node_state.c - Node isConnected/ownerDocument/nodeValue installs (mechanical extract, single-TU include) */
    {
        JSAtom nm = JS_NewAtom(ctx, "isConnected");
        JS_DefinePropertyGetSet(ctx, Np, nm,
            JS_NewCFunction(ctx, nb_node_isConnected, "get isConnected", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
    }
    {
        JSAtom nm = JS_NewAtom(ctx, "ownerDocument");
        JS_DefinePropertyGetSet(ctx, Np, nm,
            JS_NewCFunction(ctx, nb_node_ownerDocument, "get ownerDocument", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
    }
    {
        JSAtom nm = JS_NewAtom(ctx, "nodeValue");
        JS_DefinePropertyGetSet(ctx, Np, nm,
            JS_NewCFunction(ctx, nb_node_value_get, "get nodeValue", 0),
            JS_NewCFunction(ctx, nb_node_value_set, "set nodeValue", 1),
            JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
    }
    {
        JSAtom nm = JS_NewAtom(ctx, "baseURI");
        JS_DefinePropertyGetSet(ctx, Np, nm,
            JS_NewCFunction(ctx, nb_node_baseURI_get, "get baseURI", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
    }
    JS_SetPropertyStr(ctx, Np, "lookupPrefix", JS_NewCFunction(ctx, nb_node_lookupPrefix, "lookupPrefix", 1));
    JS_SetPropertyStr(ctx, Np, "lookupNamespaceURI", JS_NewCFunction(ctx, nb_node_lookupNamespaceURI, "lookupNamespaceURI", 1));
    JS_SetPropertyStr(ctx, Np, "isDefaultNamespace", JS_NewCFunction(ctx, nb_node_isDefaultNamespace, "isDefaultNamespace", 1));
