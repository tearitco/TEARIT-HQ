/* nb_worker_value_get_set.c - element value get/set and fire_change decl (mechanical extract, single-TU include) */
static JSValue nb_el_value_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_NewString(ctx, "");
    /* a select reports its SELECTED option's value */
    if (node_is_tag(n, "select")) {
        char buf[512];
        option_value(sel_selected(ctx, n), buf, sizeof buf);
        return JS_NewString(ctx, buf);
    }
    JSValue v0 = JS_GetPropertyStr(ctx, this_val, "\xffvalue");
    if (JS_IsString(v0)) return v0;
    JS_FreeValue(ctx, v0);
    /* an option with no value attribute IS its text (HTML) — the generic
     * path below answered "" for those, so a page reading opt.value saw an
     * empty string and a select full of text-only options looked unset. */
    if (node_is_tag(n, "option")) {
        char buf[512];
        option_value(n, buf, sizeof buf);
        return JS_NewString(ctx, buf);
    }
    const char *v = nb_attr_get(n, "value");
    if (v && v[0]) return JS_NewString(ctx, v);
    return JS_NewString(ctx, "");
}
/* Selecting an option is a user interaction, so it fires `change` — the
 * only event dropdown-driven pages listen for. Defined next to
 * nb_el_click(), where the Event constructor and dispatch_event live. */
static void fire_change(JSContext *ctx, NbNode *n);
static JSValue nb_el_value_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_UNDEFINED;
    char *vl = NULL;
    const char *v = (argc > 0 && JS_IsString(argv[0])) ? (vl = JS_ToCString(ctx, argv[0])) : "";
    if (node_is_tag(n, "select")) {
        /* select the FIRST option whose value matches, deselect the rest.
         * An unmatched value leaves the selection alone, as HTML does —
         * silently selecting nothing would look like the dropdown worked. */
        int i = 0, hit = -1;
        char buf[512];
        for (NbNode *c = n->first_child; c && hit < 0; c = c->next_sibling) {
            if (!node_is_tag(c, "option")) continue;
            option_value(c, buf, sizeof buf);
            if (!strcmp(buf, v)) hit = i;
            i++;
        }
        if (hit >= 0) {
            sel_select_index(ctx, n, hit);
            JS_FreeCString(ctx, vl);
            fire_change(ctx, n);
            return JS_UNDEFINED;
        }
        JS_FreeCString(ctx, vl);
        return JS_UNDEFINED;
    }
    JS_SetPropertyStr(ctx, this_val, "\xffvalue", JS_NewString(ctx, v));
    JS_FreeCString(ctx, vl);
    return JS_UNDEFINED;
}

/* ---- ValidityState / constraint validation (2026-12-12) ----
 * Measured on accounts.google.com: input.validity was undefined, so
 * Google's identifier validation reading `.validity.badInput` threw and
 * the sign-in Next never reached its RPC. Flags are computed live from
 * the node + wrapper (value prop / attributes) on every read. */
enum { VF_VALUE_MISSING = 0, VF_TYPE_MISMATCH, VF_PATTERN_MISMATCH, VF_TOO_LONG,
       VF_TOO_SHORT, VF_RANGE_UNDERFLOW, VF_RANGE_OVERFLOW, VF_STEP_MISMATCH,
       VF_BAD_INPUT, VF_CUSTOM_ERROR, VF_VALID, VF_COUNT };
static const char *const nb_validity_names[VF_COUNT] = {
    "valueMissing", "typeMismatch", "patternMismatch", "tooLong", "tooShort",
    "rangeUnderflow", "rangeOverflow", "stepMismatch", "badInput",
    "customError", "valid"
};
static int nb_validity_flag_for(JSContext *ctx, NbNode *n, int flag);
static const char *nb_validity_message(JSContext *ctx, NbNode *n, char *buf, size_t bufsz);
static void nb_validity_compute(JSContext *ctx, NbNode *n, int *flags, char *custmsg, size_t custsz) {
    for (int i = 0; i < VF_COUNT; i++) flags[i] = 0;
    if (custmsg && custsz) custmsg[0] = 0;
    if (!n) { flags[VF_VALID] = 1; return; }
    JSValue w = push_node(ctx, n);
    char val[1024] = "";
    JSValue pv = JS_GetPropertyStr(ctx, w, "\xffvalue");
    if (JS_IsString(pv)) { const char *s = JS_ToCString(ctx, pv); if (s) { snprintf(val, sizeof(val), "%s", s); JS_FreeCString(ctx, (char *)s); } }
    JS_FreeValue(ctx, pv);
    if (!val[0]) { const char *av = nb_attr_get(n, "value"); if (av) snprintf(val, sizeof(val), "%s", av); }
    if (node_is_tag(n, "textarea")) {
        if (!val[0] && n->first_child && n->first_child->text) snprintf(val, sizeof(val), "%s", n->first_child->text);
    }
    JSValue pc = JS_GetPropertyStr(ctx, w, "\xffcustvalid");
    if (JS_IsString(pc)) { const char *s = JS_ToCString(ctx, pc); if (s) { if (custmsg) snprintf(custmsg, custsz, "%s", s); JS_FreeCString(ctx, (char *)s); } }
    JS_FreeValue(ctx, pc);
    JS_FreeValue(ctx, w);
    int required = nb_attr_has(n, "required");
    int is_input = node_is_tag(n, "input");
    char typebuf[32] = "";
    const char *tattr = is_input ? nb_attr_get(n, "type") : NULL;
    if (tattr) { size_t i = 0; for (; tattr[i] && i < sizeof(typebuf) - 1; i++) typebuf[i] = (char)tolower((unsigned char)tattr[i]); typebuf[i] = 0; }
    if (!typebuf[0]) snprintf(typebuf, sizeof(typebuf), "text");
    if (required && !val[0]) flags[VF_VALUE_MISSING] = 1;
    if (val[0] && is_input) {
        if (!strcmp(typebuf, "email")) {
            const char *at = strchr(val, '@');
            int bad = !at || at == val || !at[1] || strchr(val, ' ') || strchr(val, '\t');
            if (bad) flags[VF_TYPE_MISMATCH] = 1;
        } else if (!strcmp(typebuf, "url")) {
            if (!strstr(val, "://") && !strchr(val, ':')) flags[VF_TYPE_MISMATCH] = 1;
        } else if (!strcmp(typebuf, "number") || !strcmp(typebuf, "range")) {
            char *end = NULL; (void)strtod(val, &end);
            if (!end || *end) flags[VF_BAD_INPUT] = 1;
            if (!flags[VF_BAD_INPUT]) {
                double dv = strtod(val, NULL);
                const char *mn = nb_attr_get(n, "min");
                const char *mx = nb_attr_get(n, "max");
                if (mn) { double m = strtod(mn, NULL); if (dv < m) flags[VF_RANGE_UNDERFLOW] = 1; }
                if (mx) { double m = strtod(mx, NULL); if (dv > m) flags[VF_RANGE_OVERFLOW] = 1; }
            }
        } else if (!strcmp(typebuf, "date")) {
            int y, mo, d; char extra;
            if (sscanf(val, "%d-%d-%d%c", &y, &mo, &d, &extra) != 3 || mo < 1 || mo > 12 || d < 1 || d > 31)
                flags[VF_BAD_INPUT] = 1;
        } else if (!strcmp(typebuf, "time")) {
            int h, mi; char extra;
            if (sscanf(val, "%d:%d%c", &h, &mi, &extra) != 2 || h < 0 || h > 23 || mi < 0 || mi > 59)
                flags[VF_BAD_INPUT] = 1;
        }
        const char *pat = nb_attr_get(n, "pattern");
        if (pat && pat[0]) {
            /* JS RegExp anchored test; on any engine error treat as match */
            JSValue g = JS_GetGlobalObject(ctx);
            JSValue ctor = JS_GetPropertyStr(ctx, g, "RegExp");
            if (JS_IsFunction(ctx, ctor)) {
                char anch[1024];
                snprintf(anch, sizeof(anch), "^(?:%s)$", pat);
                JSValue a1 = JS_NewString(ctx, anch);
                JSValue re = JS_CallConstructor(ctx, ctor, 1, &a1);
                JS_FreeValue(ctx, a1);
                if (!JS_IsException(re)) {
                    JSValue test = JS_GetPropertyStr(ctx, re, "test");
                    if (JS_IsFunction(ctx, test)) {
                        JSValue av = JS_NewString(ctx, val);
                        JSValue r = JS_Call(ctx, test, re, 1, &av);
                        JS_FreeValue(ctx, av);
                        if (JS_IsBool(r) && !JS_ToBool(ctx, r)) flags[VF_PATTERN_MISMATCH] = 1;
                        JS_FreeValue(ctx, r);
                    }
                    JS_FreeValue(ctx, test);
                } else { JSValue e = JS_GetException(ctx); JS_FreeValue(ctx, e); }
                JS_FreeValue(ctx, re);
            }
            JS_FreeValue(ctx, ctor);
            JS_FreeValue(ctx, g);
        }
    }
    const char *mxl = nb_attr_get(n, "maxlength");
    const char *mnl = nb_attr_get(n, "minlength");
    size_t vlen = strlen(val);
    if (mxl && vlen > (size_t)strtol(mxl, NULL, 10)) flags[VF_TOO_LONG] = 1;
    if (mnl && val[0] && vlen < (size_t)strtol(mnl, NULL, 10)) flags[VF_TOO_SHORT] = 1;
    if (custmsg && custmsg[0]) flags[VF_CUSTOM_ERROR] = 1;
    flags[VF_VALID] = !(flags[0] || flags[1] || flags[2] || flags[3] || flags[4] ||
                        flags[5] || flags[6] || flags[7] || flags[8] || flags[9]);
}
static int nb_validity_flag_for(JSContext *ctx, NbNode *n, int flag) {
    int flags[VF_COUNT]; char cust[256];
    nb_validity_compute(ctx, n, flags, cust, sizeof(cust));
    return flags[flag];
}
static const char *nb_validity_message(JSContext *ctx, NbNode *n, char *buf, size_t bufsz) {
    int flags[VF_COUNT]; char cust[256];
    nb_validity_compute(ctx, n, flags, cust, sizeof(cust));
    const char *m = "";
    if (flags[VF_CUSTOM_ERROR]) m = cust;
    else if (flags[VF_VALUE_MISSING]) m = "Please fill out this field.";
    else if (flags[VF_TYPE_MISMATCH]) m = "Please match the requested format.";
    else if (flags[VF_BAD_INPUT]) m = "Please enter a valid value.";
    else if (flags[VF_PATTERN_MISMATCH]) m = "Please match the requested format.";
    else if (flags[VF_TOO_LONG]) m = "Please shorten this text.";
    else if (flags[VF_TOO_SHORT]) m = "Please lengthen this text.";
    else if (flags[VF_RANGE_UNDERFLOW]) m = "Value is too small.";
    else if (flags[VF_RANGE_OVERFLOW]) m = "Value is too large.";
    snprintf(buf, bufsz, "%s", m);
    return buf;
}
static JSValue nb_validity_flag_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, int magic) {
    (void)argc; (void)argv;
    NbNode *n = get_node(ctx, this_val);
    if (magic >= 0 && magic < VF_COUNT) return JS_NewBool(ctx, nb_validity_flag_for(ctx, n, magic));
    return JS_UNDEFINED;
}
static JSValue nb_el_validity_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_NewObject(ctx);
    JSValue hit = JS_GetPropertyStr(ctx, this_val, "\xffvalidity");
    if (JS_IsObject(hit)) return hit;
    JS_FreeValue(ctx, hit);
    JSValue vo = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, vo, NODEKEY, JS_NewInt32(ctx, node_index(n)));
    for (int i = 0; i < VF_COUNT; i++) {
        JSAtom nm = JS_NewAtom(ctx, nb_validity_names[i]);
        JS_DefinePropertyGetSet(ctx, vo, nm,
            JS_NewCFunctionMagic(ctx, nb_validity_flag_get, nb_validity_names[i], 0, JS_CFUNC_generic_magic, i),
            JS_UNDEFINED, JS_PROP_HAS_GET | JS_PROP_CONFIGURABLE);
        JS_FreeAtom(ctx, nm);
    }
    JS_SetPropertyStr(ctx, this_val, "\xffvalidity", JS_DupValue(ctx, vo));
    return vo;
}
static JSValue nb_el_validity_msg_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    char buf[300];
    return JS_NewString(ctx, nb_validity_message(ctx, n, buf, sizeof(buf)));
}
static JSValue nb_el_set_custom_validity(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    char *vl = NULL;
    const char *v = (argc > 0 && JS_IsString(argv[0])) ? (vl = JS_ToCString(ctx, argv[0])) : "";
    JS_SetPropertyStr(ctx, this_val, "\xffcustvalid", JS_NewString(ctx, v ? v : ""));
    JS_FreeCString(ctx, vl);
    return JS_UNDEFINED;
}
static int nb_form_all_valid(JSContext *ctx, NbNode *n, int depth) {
    if (!n || depth > 40) return 1;
    if ((node_is_tag(n, "input") || node_is_tag(n, "textarea") || node_is_tag(n, "select")) &&
        !nb_validity_flag_for(ctx, n, VF_VALID))
        return 0;
    if (!nb_form_all_valid(ctx, n->first_child, depth + 1)) return 0;
    return nb_form_all_valid(ctx, n->next_sibling, depth + 1);
}
static JSValue nb_el_check_validity(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_NewBool(ctx, 1);
    if (node_is_tag(n, "form")) return JS_NewBool(ctx, nb_form_all_valid(ctx, n, 0));
    return JS_NewBool(ctx, nb_validity_flag_for(ctx, n, VF_VALID));
}
