/* nb_worker_id_class.c - id/className property helpers (mechanical extract, single-TU include) */
static JSValue nb_el_id_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    return JS_NewString(ctx, n && n->id ? n->id : "");
}
static JSValue nb_el_id_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    char *vl = NULL;
    const char *v = (argc > 0 && JS_IsString(argv[0])) ? (vl = JS_ToCString(ctx, argv[0])) : "";
    if (n) {
        char *old_v = n->id ? strdup(n->id) : NULL;
        free(n->id); n->id = strdup(v);
        /* The attribute blob is what innerHTML/outerHTML serialize, so the
         * property must move it too - not just the selector field. */
        size_t na_len=0; char *na = attrs_set(n, "id", v, strlen(v), &na_len);
        free(n->attrs); n->attrs = na; n->attrs_len = na_len;
        nb_mutation_notify_attribute(ctx, n, "id", old_v);
        free(old_v);
    }
    JS_FreeCString(ctx, vl);
    return JS_UNDEFINED;
}
static JSValue nb_el_className_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    return JS_NewString(ctx, n && n->cls ? n->cls : "");
}
static JSValue nb_el_className_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    char *vl = NULL;
    const char *v = (argc > 0 && JS_IsString(argv[0])) ? (vl = JS_ToCString(ctx, argv[0])) : "";
    if (n) {
        char *old_v = n->cls ? strdup(n->cls) : NULL;
        free(n->cls); n->cls = strdup(v);
        size_t na_len=0; char *na = attrs_set(n, "class", v, strlen(v), &na_len);
        free(n->attrs); n->attrs = na; n->attrs_len = na_len;
        nb_mutation_notify_attribute(ctx, n, "class", old_v);
        free(old_v);
    }
    JS_FreeCString(ctx, vl);
    return JS_UNDEFINED;
}

/* HTMLMetaElement reflection (name/content/httpEquiv): testharness reads its
 * timeout setting from <meta name="timeout" content="long"> via .name/.content
 * properties (measured 2026-12-09: both undefined in our DOM, so the long
 * timeout never applied and WPT flex tests harness-timed-out at 10s). */
static JSValue nb_el_meta_attr_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, const char *attr) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    const char *v = n ? nb_attr_get(n, attr) : NULL;
    return JS_NewString(ctx, v ? v : "");
}
static JSValue nb_el_meta_attr_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, const char *attr) {
    NbNode *n = get_this(ctx, this_val);
    char *vl = NULL;
    const char *v = (argc > 0 && JS_IsString(argv[0])) ? (vl = JS_ToCString(ctx, argv[0])) : "";
    if (n) {
        size_t na_len = 0; char *na = attrs_set(n, attr, v, strlen(v), &na_len);
        free(n->attrs); n->attrs = na; n->attrs_len = na_len;
    }
    JS_FreeCString(ctx, vl);
    return JS_UNDEFINED;
}
static JSValue nb_el_meta_name_get(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return nb_el_meta_attr_get(ctx, t, argc, argv, "name"); }
static JSValue nb_el_meta_name_set(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return nb_el_meta_attr_set(ctx, t, argc, argv, "name"); }
static JSValue nb_el_meta_content_get(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return nb_el_meta_attr_get(ctx, t, argc, argv, "content"); }
static JSValue nb_el_meta_content_set(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return nb_el_meta_attr_set(ctx, t, argc, argv, "content"); }
static JSValue nb_el_meta_httpequiv_get(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return nb_el_meta_attr_get(ctx, t, argc, argv, "http-equiv"); }
static JSValue nb_el_meta_httpequiv_set(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return nb_el_meta_attr_set(ctx, t, argc, argv, "http-equiv"); }

/* Reflected content attributes for form controls (HTML reflects `type`,
 * `name`, `disabled`, ... onto IDL properties). Measured 2026-12-12 on
 * accounts.google.com: a parsed <input type=text name=identifier> answered
 * .type and .name as undefined and a fresh element's setters stored plain
 * JS data properties instead of attributes, stalling Google's sign-in UI.
 * One generic-magic pair; the magic index picks the attribute. */
enum { NB_REFL_TYPE = 0, NB_REFL_NAME, NB_REFL_PLACEHOLDER, NB_REFL_DISABLED,
       NB_REFL_CHECKED, NB_REFL_READONLY, NB_REFL_REQUIRED, NB_REFL_MULTIPLE,
       NB_REFL_AUTOCOMPLETE, NB_REFL_ACTION, NB_REFL_METHOD, NB_REFL_ENCTYPE,
       NB_REFL_NOVALIDATE, NB_REFL_COUNT };
static const char *const nb_refl_attrs[NB_REFL_COUNT] = {
    "type", "name", "placeholder", "disabled", "checked", "readonly",
    "required", "multiple", "autocomplete", "action", "method", "enctype",
    "novalidate"
};
static int nb_refl_is_bool(int magic) {
    return magic == NB_REFL_DISABLED || magic == NB_REFL_CHECKED ||
           magic == NB_REFL_READONLY || magic == NB_REFL_REQUIRED ||
           magic == NB_REFL_MULTIPLE || magic == NB_REFL_NOVALIDATE;
}
static JSValue nb_el_refl_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, int magic) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    if (!n || magic < 0 || magic >= NB_REFL_COUNT) return JS_NewString(ctx, "");
    const char *attr = nb_refl_attrs[magic];
    if (nb_refl_is_bool(magic))
        return JS_NewBool(ctx, nb_attr_has(n, attr));
    const char *v = nb_attr_get(n, attr);
    if (magic == NB_REFL_TYPE) {
        /* enumerated attribute: invalid/missing value -> per-element default */
        char low[64]; size_t i = 0;
        if (v) for (; v[i] && i < sizeof(low) - 1; i++) low[i] = (char)tolower((unsigned char)v[i]);
        low[i] = 0;
        if (n->tag && !strcmp(n->tag, "button")) {
            if (!strcmp(low, "submit") || !strcmp(low, "reset") || !strcmp(low, "button"))
                return JS_NewString(ctx, low);
            return JS_NewString(ctx, "submit");
        }
        static const char *const input_types[] = {
            "hidden","text","search","tel","url","email","password","date",
            "month","week","time","datetime-local","number","range","color",
            "checkbox","radio","file","submit","image","reset","button", NULL };
        for (int k = 0; input_types[k]; k++)
            if (!strcmp(low, input_types[k])) return JS_NewString(ctx, low);
        return JS_NewString(ctx, "text");
    }
    if (magic == NB_REFL_METHOD) {
        char low[32]; size_t i = 0;
        if (v) for (; v[i] && i < sizeof(low) - 1; i++) low[i] = (char)tolower((unsigned char)v[i]);
        low[i] = 0;
        if (!strcmp(low, "post") || !strcmp(low, "dialog")) return JS_NewString(ctx, low);
        return JS_NewString(ctx, "get");
    }
    return JS_NewString(ctx, v ? v : "");
}
static JSValue nb_el_refl_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, int magic) {
    NbNode *n = get_this(ctx, this_val);
    if (!n || magic < 0 || magic >= NB_REFL_COUNT) return JS_UNDEFINED;
    const char *attr = nb_refl_attrs[magic];
    const char *old_v = nb_attr_get(n, attr);
    char *old_copy = old_v ? strdup(old_v) : NULL;
    size_t na_len = 0; char *na;
    if (nb_refl_is_bool(magic)) {
        int on = (argc > 0) ? JS_ToBool(ctx, argv[0]) : 0;
        na = on ? attrs_set(n, attr, "", 0, &na_len) : attrs_remove(n, attr, &na_len);
    } else {
        char *vl = NULL;
        const char *v = (argc > 0) ? (vl = JS_ToCString(ctx, argv[0])) : "";
        na = attrs_set(n, attr, v ? v : "", v ? strlen(v) : 0, &na_len);
        JS_FreeCString(ctx, vl);
    }
    free(n->attrs); n->attrs = na; n->attrs_len = na_len;
    nb_mutation_notify_attribute(ctx, n, attr, old_copy);
    free(old_copy);
    return JS_UNDEFINED;
}
static void nb_install_refl(JSContext *ctx, JSValue el, const char *prop, int magic, const char *fname) {
    JSAtom nm = JS_NewAtom(ctx, prop);
    char gname[96], sname[96];
    snprintf(gname, sizeof(gname), "get %s", fname);
    snprintf(sname, sizeof(sname), "set %s", fname);
    JS_DefinePropertyGetSet(ctx, el, nm,
        JS_NewCFunctionMagic(ctx, nb_el_refl_get, gname, 0, JS_CFUNC_generic_magic, magic),
        JS_NewCFunctionMagic(ctx, nb_el_refl_set, sname, 1, JS_CFUNC_generic_magic, magic),
        JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
    JS_FreeAtom(ctx, nm);
}
