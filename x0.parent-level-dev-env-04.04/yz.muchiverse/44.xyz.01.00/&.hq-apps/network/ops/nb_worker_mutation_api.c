/* nb_worker_mutation_api.c - MutationObserver public API methods (mechanical extract, single-TU include) */
static JSValue nb_mutation_observer_ctor(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    JSValue obj = class_noop(ctx, this_val, 0, argv);
    if (!JS_IsObject(obj)) return obj;
    if (argc > 0 && JS_IsFunction(ctx, argv[0]))
        JS_SetPropertyStr(ctx, obj, "__nb_mut_callback", JS_DupValue(ctx, argv[0]));
    JS_SetPropertyStr(ctx, obj, "__nb_mut_records", JS_NewArray(ctx));
    return obj;
}
static JSValue nb_mutation_observe(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *target = (argc > 0 && JS_IsObject(argv[0])) ? get_node(ctx, argv[0]) : NULL;
    if (!target && argc > 0 && JS_IsObject(argv[0]))
        target = nb_childnodes_root(ctx, argv[0]);   /* observe(document, ...) */
    JSValue cb = JS_GetPropertyStr(ctx, this_val, "__nb_mut_callback");
    if (!target || !JS_IsFunction(ctx, cb)) {
        JS_FreeValue(ctx, cb);
        return JS_ThrowTypeError(ctx, "MutationObserver.observe requires a node and callback");
    }
    JSValue opts = (argc > 1 && JS_IsObject(argv[1])) ? JS_DupValue(ctx, argv[1]) : JS_UNDEFINED;
    int child_list = nb_mut_option_bool(ctx, opts, "childList");
    int subtree = nb_mut_option_bool(ctx, opts, "subtree");
    int attributes = nb_mut_option_bool(ctx, opts, "attributes");
    int character_data = nb_mut_option_bool(ctx, opts, "characterData");
    /* Spec option validation (WPT MutationObserver-sanity): presence of
     * attributeOldValue/attributeFilter defaults attributes on when
     * attributes is omitted (likewise characterDataOldValue), and the
     * explicit-false combinations are TypeErrors. Throws must be real
     * TypeErrors (assert_throws_js checks the prototype). */
    {
        #define MUT_HAS(key) ({ JSValue _v = JS_IsObject(opts) ? JS_GetPropertyStr(ctx, opts, key) : JS_UNDEFINED; int _h = !JS_IsUndefined(_v); JS_FreeValue(ctx, _v); _h; })
        int has_attr_old = MUT_HAS("attributeOldValue");
        int has_filter = MUT_HAS("attributeFilter");
        int has_cd_old = MUT_HAS("characterDataOldValue");
        int attr_present = MUT_HAS("attributes");
        int cd_present = MUT_HAS("characterData");
        int attr_old = nb_mut_option_bool(ctx, opts, "attributeOldValue");
        int cd_old = nb_mut_option_bool(ctx, opts, "characterDataOldValue");
        #undef MUT_HAS
        if (!attr_present && (has_attr_old || has_filter)) attributes = 1;
        if (!cd_present && has_cd_old) character_data = 1;
        const char *bad = NULL;
        if (attr_old && attr_present && !attributes)
            bad = "attributeOldValue is true but attributes is false";
        else if (has_filter && attr_present && !attributes)
            bad = "attributeFilter is present but attributes is false";
        else if (cd_old && cd_present && !character_data)
            bad = "characterDataOldValue is true but characterData is false";
        else if (!child_list && !attributes && !character_data)
            bad = "an observer must observe at least one of childList, attributes, or characterData";
        if (bad) {
            JS_FreeValue(ctx, opts);
            JS_FreeValue(ctx, cb);
            return JS_ThrowTypeError(ctx, "%s", bad);
        }
    }
    int oi = nb_mut_find_observer(ctx, this_val);
    if (oi < 0) {
        int free_i = -1;
        for (int i = 0; i < g_mut_obs_count; i++)
            if (JS_IsUndefined(g_mut_obs[i].self)) { free_i = i; break; }
        if (free_i >= 0) oi = free_i;
        else {
            if (g_mut_obs_count >= NB_MUT_MAX_OBSERVERS) {
                JS_FreeValue(ctx, opts);
                JS_FreeValue(ctx, cb);
                return JS_UNDEFINED;
            }
            oi = g_mut_obs_count++;
        }
        memset(&g_mut_obs[oi], 0, sizeof(g_mut_obs[oi]));
        g_mut_obs[oi].self = JS_DupValue(ctx, this_val);
        g_mut_obs[oi].callback = JS_DupValue(ctx, cb);
    }
    JS_FreeValue(ctx, cb);
    NbMutObserver *o = &g_mut_obs[oi];
    if (o->target_count >= NB_MUT_MAX_TARGETS) { JS_FreeValue(ctx, opts); return JS_UNDEFINED; }
    NbMutTarget *t = &o->targets[o->target_count++];
    memset(t, 0, sizeof(*t));
    t->target = target;
    t->child_list = child_list;
    t->subtree = subtree;
    t->attributes = attributes;
    t->character_data = character_data;
    t->attr_old = nb_mut_option_bool(ctx, opts, "attributeOldValue");
    t->cd_old = nb_mut_option_bool(ctx, opts, "characterDataOldValue");
    if (attributes && JS_IsObject(opts)) {
        JSValue names = JS_GetPropertyStr(ctx, opts, "attributeFilter");
        if (JS_IsArray(ctx, names)) {
            JSValue lenv = JS_GetPropertyStr(ctx, names, "length");
            uint32_t n = 0;
            JS_ToUint32(ctx, &n, lenv);
            JS_FreeValue(ctx, lenv);
            if (n > NB_MUT_MAX_ATTRS) n = NB_MUT_MAX_ATTRS;
            for (uint32_t i = 0; i < n; i++) {
                JSValue v = JS_GetPropertyUint32(ctx, names, i);
                if (JS_IsString(v)) {
                    char *s = JS_ToCString(ctx, v);
                    if (s) { snprintf(t->attrs[t->attr_count], sizeof(t->attrs[0]), "%s", s); t->attr_count++; }
                    JS_FreeCString(ctx, s);
                }
                JS_FreeValue(ctx, v);
            }
        }
        JS_FreeValue(ctx, names);
    }
    JS_FreeValue(ctx, opts);
    return JS_UNDEFINED;
}
static JSValue nb_mutation_disconnect(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    int oi = nb_mut_find_observer(ctx, this_val);
    /* Spec: disconnect empties the pending record queue. */
    JS_SetPropertyStr(ctx, this_val, "__nb_mut_records", JS_NewArray(ctx));
    if (oi < 0) return JS_UNDEFINED;
    JS_FreeValue(ctx, g_mut_obs[oi].self);
    JS_FreeValue(ctx, g_mut_obs[oi].callback);
    g_mut_obs[oi].self = g_mut_obs[oi].callback = JS_UNDEFINED;
    g_mut_obs[oi].target_count = 0;
    g_mut_obs[oi].scheduled = 0;
    return JS_UNDEFINED;
}
static JSValue nb_mutation_take_records(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue old = JS_GetPropertyStr(ctx, this_val, "__nb_mut_records");
    if (!JS_IsArray(ctx, old)) {
        JS_FreeValue(ctx, old);
        old = JS_NewArray(ctx);
    }
    JS_SetPropertyStr(ctx, this_val, "__nb_mut_records", JS_NewArray(ctx));
    return old;
}
