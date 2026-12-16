/* nb_worker_match_media.c - matchMedia helpers (mechanical extract, single-TU include) */
static void nb_mq_viewport(double *w, double *h) {
    *w = g_viewport_px > 0.0 ? g_viewport_px : (double)NB_CONTENT_PX;
    *h = g_viewport_h > 0.0 ? g_viewport_h : 600.0;
}
static char *nb_mq_trim(char *s) {
    while (*s && isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = '\0';
    return s;
}
static int nb_mq_word_at(const char *s, const char *word) {
    while (*word) {
        if (!*s || tolower((unsigned char)*s) != tolower((unsigned char)*word)) return 0;
        s++; word++;
    }
    return !*s || isspace((unsigned char)*s) || *s == '(';
}
static int nb_mq_length_px(const char *s, double *out) {
    char *end = NULL;
    double v = strtod(s, &end);
    if (end == s) return 0;
    while (*end && isspace((unsigned char)*end)) end++;
    double vw, vh;
    nb_mq_viewport(&vw, &vh);
    if (!*end || !strcasecmp(end, "px")) *out = v;
    else if (!strcasecmp(end, "em") || !strcasecmp(end, "rem")) *out = v * 16.0;
    else if (!strcasecmp(end, "vw")) *out = v * vw / 100.0;
    else if (!strcasecmp(end, "vh")) *out = v * vh / 100.0;
    else if (!strcasecmp(end, "vmin")) *out = v * (vw < vh ? vw : vh) / 100.0;
    else if (!strcasecmp(end, "vmax")) *out = v * (vw > vh ? vw : vh) / 100.0;
    else return 0;
    return 1;
}
static int nb_mq_resolution_dppx(const char *s, double *out) {
    char *end = NULL;
    double v = strtod(s, &end);
    if (end == s) return 0;
    while (*end && isspace((unsigned char)*end)) end++;
    if (!*end || !strcasecmp(end, "dppx") || !strcasecmp(end, "x")) *out = v;
    else if (!strcasecmp(end, "dpi")) *out = v / 96.0;
    else if (!strcasecmp(end, "dpcm")) *out = v / 37.7952755906;
    else return 0;
    return 1;
}
static int nb_mq_ratio(const char *s, double *out) {
    char *end = NULL;
    double a = strtod(s, &end);
    if (end == s) return 0;
    while (*end && isspace((unsigned char)*end)) end++;
    if (*end == '/') {
        char *e2 = NULL;
        double b = strtod(end + 1, &e2);
        if (e2 == end + 1 || b == 0.0) return 0;
        *out = a / b;
    } else {
        *out = a;
    }
    return 1;
}
static int nb_mq_cmp(double actual, double want, const char *op) {
    if (!strcmp(op, "<")) return actual < want;
    if (!strcmp(op, "<=")) return actual <= want;
    if (!strcmp(op, ">")) return actual > want;
    if (!strcmp(op, ">=")) return actual >= want;
    return actual == want;
}
static int nb_mq_number(const char *s, double *out) {
    char *end = NULL;
    double v = strtod(s, &end);
    if (end == s) return 0;
    *out = v;
    return 1;
}
static int nb_mq_len_match(const char *name, int has_val, const char *val, double actual) {
    if (!has_val) return actual > 0.0;
    double want;
    if (!nb_mq_length_px(val, &want)) return 0;
    if (strstr(name, "min-")) return actual >= want;
    if (strstr(name, "max-")) return actual <= want;
    return actual == want;
}
static int nb_mq_feature(const char *raw, double w, double h) {
    char buf[192];
    size_t rl = strlen(raw);
    if (rl >= sizeof(buf)) return 0;
    memcpy(buf, raw, rl + 1);
    char *s = nb_mq_trim(buf);
    if (!*s) return 0;

    /* Media Queries level 4 range form: (width >= 600px). Only the
     * feature-op-value direction is parsed; the reversed form stays
     * unknown rather than being guessed. */
    if (!strchr(s, ':')) {
        char *ge = strstr(s, ">="), *le = strstr(s, "<=");
        char *gt = ge ? NULL : strchr(s, '>');
        char *lt = le ? NULL : strchr(s, '<');
        char *op = ge ? ge : (le ? le : (gt ? gt : lt));
        if (op) {
            const char *ops = (op == ge) ? ">=" : (op == le) ? "<=" : (op == gt) ? ">" : "<";
            size_t oplen = strlen(ops);
            *op = '\0';
            char *nm = nb_mq_trim(s);
            char *rhs = nb_mq_trim(op + oplen);
            for (char *p = nm; *p; p++) *p = (char)tolower((unsigned char)*p);
            if (!*rhs) return 0;
            if (!strcmp(nm, "width") || !strcmp(nm, "height")) {
                double actual = !strcmp(nm, "height") ? h : w;
                double want;
                if (!nb_mq_length_px(rhs, &want)) return 0;
                return nb_mq_cmp(actual, want, ops);
            }
            return 0;
        }
    }

    char name[64], val[128];
    name[0] = val[0] = '\0';
    char *colon = strchr(s, ':');
    int has_val = colon != NULL;
    if (colon) {
        *colon = '\0';
        snprintf(name, sizeof(name), "%s", nb_mq_trim(s));
        snprintf(val, sizeof(val), "%s", nb_mq_trim(colon + 1));
    } else {
        snprintf(name, sizeof(name), "%s", s);
    }
    for (char *p = name; *p; p++) *p = (char)tolower((unsigned char)*p);
    for (char *p = val; *p; p++) *p = (char)tolower((unsigned char)*p);

    if (!strcmp(name, "width") || !strcmp(name, "min-width") || !strcmp(name, "max-width") ||
        !strcmp(name, "device-width") || !strcmp(name, "min-device-width") || !strcmp(name, "max-device-width"))
        return nb_mq_len_match(name, has_val, val, w);
    if (!strcmp(name, "height") || !strcmp(name, "min-height") || !strcmp(name, "max-height") ||
        !strcmp(name, "device-height") || !strcmp(name, "min-device-height") || !strcmp(name, "max-device-height"))
        return nb_mq_len_match(name, has_val, val, h);
    if (!strcmp(name, "aspect-ratio") || !strcmp(name, "min-aspect-ratio") || !strcmp(name, "max-aspect-ratio") ||
        !strcmp(name, "device-aspect-ratio") || !strcmp(name, "min-device-aspect-ratio") ||
        !strcmp(name, "max-device-aspect-ratio")) {
        double actual = (h > 0.0) ? w / h : 0.0;
        if (!has_val) return actual > 0.0;
        double want;
        if (!nb_mq_ratio(val, &want)) return 0;
        if (strstr(name, "min-")) return actual >= want;
        if (strstr(name, "max-")) return actual <= want;
        return actual == want;
    }
    if (!strcmp(name, "resolution") || !strcmp(name, "min-resolution") || !strcmp(name, "max-resolution") ||
        strstr(name, "device-pixel-ratio")) {
        double actual = 1.0;   /* CSS reference pixel */
        if (!has_val) return actual > 0.0;
        double want;
        if (!nb_mq_resolution_dppx(val, &want)) return 0;
        if (strstr(name, "min-")) return actual >= want;
        if (strstr(name, "max-")) return actual <= want;
        return actual == want;
    }
    if (!strcmp(name, "orientation")) {
        if (!has_val) return 0;
        return !strcmp(val, w >= h ? "landscape" : "portrait");
    }
    if (!strcmp(name, "prefers-color-scheme")) {
        if (!has_val) return 0;
        return !strcmp(val, "light");
    }
    if (!strcmp(name, "prefers-reduced-motion")) {
        if (!has_val) return 1;
        return !strcmp(val, "no-preference");
    }
    if (!strcmp(name, "prefers-contrast")) {
        if (!has_val) return 0;
        return !strcmp(val, "no-preference");
    }
    if (!strcmp(name, "forced-colors")) {
        if (!has_val) return 0;
        return !strcmp(val, "none");
    }
    if (!strcmp(name, "hover") || !strcmp(name, "any-hover")) {
        if (!has_val) return 1;
        return !strcmp(val, "hover");
    }
    if (!strcmp(name, "pointer") || !strcmp(name, "any-pointer")) {
        if (!has_val) return 1;
        return !strcmp(val, "fine");
    }
    if (!strcmp(name, "display-mode")) {
        if (!has_val) return 0;
        return !strcmp(val, "browser");
    }
    if (!strcmp(name, "scripting")) {
        if (!has_val) return 1;
        return !strcmp(val, "enabled");
    }
    if (!strcmp(name, "update")) {
        if (!has_val) return 1;
        return !strcmp(val, "fast");
    }
    if (!strcmp(name, "color-gamut")) {
        if (!has_val) return 0;
        return !strcmp(val, "srgb");
    }
    if (!strcmp(name, "color") || !strcmp(name, "min-color") || !strcmp(name, "max-color") ||
        !strcmp(name, "color-index") || !strcmp(name, "min-color-index") || !strcmp(name, "max-color-index") ||
        !strcmp(name, "monochrome") || !strcmp(name, "min-monochrome") || !strcmp(name, "max-monochrome")) {
        int is_index = strstr(name, "color-index") != NULL;
        int is_mono = strstr(name, "monochrome") != NULL;
        double actual = (is_index || is_mono) ? 0.0 : 8.0;   /* 8-bit sRGB; no indexed/mono grid */
        if (!has_val) return actual > 0.0;
        double want;
        if (!nb_mq_number(val, &want)) return 0;
        if (strstr(name, "min-")) return actual >= want;
        if (strstr(name, "max-")) return actual <= want;
        return actual == want;
    }
    if (!strcmp(name, "grid")) {
        if (!has_val) return 0;
        return !strcmp(val, "0");
    }
    if (!strcmp(name, "scan"))
        return has_val && !strcmp(val, "progressive");
    if (!strcmp(name, "overflow-block") || !strcmp(name, "overflow-inline"))
        return has_val && !strcmp(val, "scroll");
    return 0;   /* an unclaimed feature is never a match */
}
static char *nb_mq_find_and(char *s) {
    for (char *p = s; *p; p++) {
        if ((p == s || isspace((unsigned char)p[-1])) && nb_mq_word_at(p, "and")) {
            char *rest = nb_mq_trim(p + 3);
            if (!*rest) return NULL;
            char *end = p;
            while (end > s && isspace((unsigned char)end[-1])) end--;
            *end = '\0';
            return rest;
        }
    }
    return NULL;
}
static int nb_mq_part(char *s, double w, double h) {
    s = nb_mq_trim(s);
    if (!*s) return 1;
    if (*s == '(') {
        char *e = s + strlen(s) - 1;
        while (e > s && isspace((unsigned char)*e)) e--;
        if (*e != ')') return 0;
        *e = '\0';
        return nb_mq_feature(s + 1, w, h);
    }
    if (!strcasecmp(s, "all") || !strcasecmp(s, "screen")) return 1;
    return 0;   /* print / speech / unknown media type */
}
static int nb_mq_eval_one(char *s, double w, double h) {
    s = nb_mq_trim(s);
    if (!*s) return 1;
    int negate = 0;
    if (nb_mq_word_at(s, "not")) {
        negate = 1;
        s = nb_mq_trim(s + 3);
    } else if (nb_mq_word_at(s, "only")) {
        s = nb_mq_trim(s + 4);
    }
    int result = 1;
    while (s && *s) {
        char *next = nb_mq_find_and(s);
        if (!nb_mq_part(s, w, h)) result = 0;
        s = next;
    }
    return negate ? !result : result;
}
static int nb_mq_eval(const char *query, double w, double h) {
    char buf[512];
    size_t ql = strlen(query);
    if (ql >= sizeof(buf)) return 0;
    memcpy(buf, query, ql + 1);
    int matched = 0;
    char *p = buf;
    for (;;) {
        char *comma = strchr(p, ',');
        if (comma) *comma = '\0';
        if (nb_mq_eval_one(p, w, h)) matched = 1;
        if (!comma) break;
        p = comma + 1;
    }
    return matched;
}
static JSValue nb_mq_get_query(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    /* .media is the serialized form (computed at construction); fall back
     * to the raw query for any object built without it. */
    JSValue ser = JS_GetPropertyStr(ctx, this_val, "__nb_mq_media");
    if (JS_IsString(ser)) return ser;
    JS_FreeValue(ctx, ser);
    return JS_GetPropertyStr(ctx, this_val, "__nb_mq_query");
}
static JSValue nb_mq_get_matches(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue qv = JS_GetPropertyStr(ctx, this_val, "__nb_mq_query");
    const char *q = JS_ToCString(ctx, qv);
    double w, h;
    nb_mq_viewport(&w, &h);
    int matched = q ? nb_mq_eval(q, w, h) : 0;
    JS_FreeCString(ctx, q);
    JS_FreeValue(ctx, qv);
    return JS_NewBool(ctx, matched);
}
static JSValue nb_mq_listeners(JSContext *ctx, JSValueConst this_val) {
    JSValue a = JS_GetPropertyStr(ctx, this_val, "__nb_mq_listeners");
    if (!JS_IsArray(ctx, a)) {
        JS_FreeValue(ctx, a);
        a = JS_NewArray(ctx);
        JS_SetPropertyStr(ctx, this_val, "__nb_mq_listeners", JS_DupValue(ctx, a));
    }
    return a;
}
static void nb_mq_listen_add(JSContext *ctx, JSValueConst this_val, JSValueConst fn) {
    if (!JS_IsFunction(ctx, fn)) return;
    JSValue a = nb_mq_listeners(ctx, this_val);
    JSValue lv = JS_GetPropertyStr(ctx, a, "length");
    uint32_t n = 0;
    JS_ToUint32(ctx, &n, lv);
    JS_FreeValue(ctx, lv);
    for (uint32_t i = 0; i < n; i++) {
        JSValue e = JS_GetPropertyUint32(ctx, a, i);
        int same = JS_StrictEq(ctx, e, fn);
        JS_FreeValue(ctx, e);
        if (same) { JS_FreeValue(ctx, a); return; }
    }
    JS_SetPropertyUint32(ctx, a, n, JS_DupValue(ctx, fn));
    JS_FreeValue(ctx, a);
}
static void nb_mq_listen_remove(JSContext *ctx, JSValueConst this_val, JSValueConst fn) {
    JSValue a = nb_mq_listeners(ctx, this_val);
    JSValue lv = JS_GetPropertyStr(ctx, a, "length");
    uint32_t n = 0;
    JS_ToUint32(ctx, &n, lv);
    JS_FreeValue(ctx, lv);
    JSValue kept = JS_NewArray(ctx);
    uint32_t k = 0;
    for (uint32_t i = 0; i < n; i++) {
        JSValue e = JS_GetPropertyUint32(ctx, a, i);
        int same = JS_StrictEq(ctx, e, fn);
        if (!same) JS_SetPropertyUint32(ctx, kept, k++, e);
        JS_FreeValue(ctx, e);
    }
    JS_FreeValue(ctx, a);
    JS_SetPropertyStr(ctx, this_val, "__nb_mq_listeners", kept);
}
static JSValue nb_mq_dispatch(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc < 1 || !JS_IsObject(argv[0])) return JS_NewBool(ctx, 0);
    JSValue tv = JS_GetPropertyStr(ctx, argv[0], "type");
    const char *type = JS_ToCString(ctx, tv);
    int is_change = type && !strcmp(type, "change");
    JS_FreeCString(ctx, type);
    JS_FreeValue(ctx, tv);
    if (!is_change) return JS_NewBool(ctx, 1);
    JSValue a = nb_mq_listeners(ctx, this_val);
    JSValue lv = JS_GetPropertyStr(ctx, a, "length");
    uint32_t n = 0;
    JS_ToUint32(ctx, &n, lv);
    JS_FreeValue(ctx, lv);
    for (uint32_t i = 0; i < n; i++) {
        JSValue fn = JS_GetPropertyUint32(ctx, a, i);
        if (JS_IsFunction(ctx, fn)) {
            JSValue ev = JS_DupValue(ctx, argv[0]);
            JSValue av[1] = { ev };
            JSValue r = JS_Call(ctx, fn, this_val, 1, av);
            if (JS_IsException(r)) { JSValue e = JS_GetException(ctx); JS_FreeValue(ctx, e); }
            JS_FreeValue(ctx, r);
            JS_FreeValue(ctx, ev);
        }
        JS_FreeValue(ctx, fn);
    }
    JS_FreeValue(ctx, a);
    JSValue on = JS_GetPropertyStr(ctx, this_val, "onchange");
    if (JS_IsFunction(ctx, on)) {
        JSValue ev = JS_DupValue(ctx, argv[0]);
        JSValue av[1] = { ev };
        JSValue r = JS_Call(ctx, on, this_val, 1, av);
        if (JS_IsException(r)) { JSValue e = JS_GetException(ctx); JS_FreeValue(ctx, e); }
        JS_FreeValue(ctx, r);
        JS_FreeValue(ctx, ev);
    }
    JS_FreeValue(ctx, on);
    return JS_NewBool(ctx, 1);
}
static JSValue nb_mq_add_listener(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc > 0) nb_mq_listen_add(ctx, this_val, argv[0]);
    return JS_UNDEFINED;
}
static JSValue nb_mq_remove_listener(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc > 0) nb_mq_listen_remove(ctx, this_val, argv[0]);
    return JS_UNDEFINED;
}
static JSValue nb_mq_add_event_listener(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc < 2 || !JS_IsString(argv[0])) return JS_UNDEFINED;
    const char *type = JS_ToCString(ctx, argv[0]);
    if (type && !strcmp(type, "change")) nb_mq_listen_add(ctx, this_val, argv[1]);
    JS_FreeCString(ctx, type);
    return JS_UNDEFINED;
}
static JSValue nb_mq_remove_event_listener(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc < 2 || !JS_IsString(argv[0])) return JS_UNDEFINED;
    const char *type = JS_ToCString(ctx, argv[0]);
    if (type && !strcmp(type, "change")) nb_mq_listen_remove(ctx, this_val, argv[1]);
    JS_FreeCString(ctx, type);
    return JS_UNDEFINED;
}
/* ---- .media serialization (2026-12-10) ----
 * The spec requires MediaQueryList.media to be the SERIALIZED form of the
 * parsed query, not the raw input: outer whitespace trimmed, list items
 * joined ", ", each item normalized (lowercased keywords/features/units,
 * single spaces, "(feature: value)" with ": " and no inner padding, calc()
 * folded to calc(<number><unit>) with x -> dppx), and any item that does
 * not parse replaced by "not all". Measured baseline (WPT
 * match-media-parsing.html in QuickJS): 9/34, every fail a missing
 * normalization. .matches keeps evaluating the RAW query string (the
 * evaluator below is unchanged); only the stored .media string changes. */
typedef struct { const char *s; size_t pos, len; } MqP;
static int mq_isws(char c) { return c==' '||c=='\t'||c=='\n'||c=='\r'||c=='\f'; }
static void mq_skip(MqP *p) { while (p->pos < p->len && mq_isws(p->s[p->pos])) p->pos++; }
static int mq_peek(MqP *p) { return p->pos < p->len ? (unsigned char)p->s[p->pos] : -1; }
static int mq_word_is(MqP *p, const char *w) {
    size_t wl = strlen(w), save = p->pos;
    mq_skip(p);
    size_t i = 0;
    while (i < wl && p->pos + i < p->len && tolower((unsigned char)p->s[p->pos+i]) == tolower((unsigned char)w[i])) i++;
    int ok = i == wl && (p->pos + wl >= p->len || !(isalnum((unsigned char)p->s[p->pos+wl]) || p->s[p->pos+wl]=='-' || p->s[p->pos+wl]=='_'));
    if (ok) p->pos += wl; else p->pos = save;
    return ok;
}
static int mq_ident_start(int c) { return isalpha(c) || c=='-' || c=='_'; }
static int mq_ident_char(int c) { return isalnum(c) || c=='-' || c=='_'; }
static int mq_parse_ident(MqP *p, char *out, size_t cap) {
    mq_skip(p);
    if (p->pos >= p->len || !mq_ident_start((unsigned char)p->s[p->pos])) return 0;
    size_t n = 0;
    while (p->pos < p->len && mq_ident_char((unsigned char)p->s[p->pos])) {
        if (n + 1 < cap) out[n++] = (char)tolower((unsigned char)p->s[p->pos]);
        p->pos++;
    }
    out[n] = 0;
    return n > 0;
}
static void mq_fmt_num(char *out, size_t cap, double v) {
    if (v == (double)(long long)v && v > -1e15 && v < 1e15) snprintf(out, cap, "%lld", (long long)v);
    else {
        snprintf(out, cap, "%.10g", v);
        /* %.10g is locale-free here (C locale), keep as-is */
    }
}
static int mq_parse_number(MqP *p, double *out) {
    mq_skip(p);
    char *end = NULL;
    double v = strtod(p->s + p->pos, &end);
    if (end == p->s + p->pos) return 0;
    *out = v;
    p->pos = (size_t)(end - p->s);
    return 1;
}
static int mq_parse_unit(MqP *p, char *out, size_t cap) {
    size_t n = 0;
    while (p->pos < p->len && isalpha((unsigned char)p->s[p->pos]) && n + 1 < cap) {
        out[n++] = (char)tolower((unsigned char)p->s[p->pos]); p->pos++;
    }
    out[n] = 0;
    return 1;
}
/* One calc operand: number with optional unit, or nested calc(...). */
static int mq_calc_expr(MqP *p, char *out, size_t cap, const char *want_unit);
static int mq_serialize_value(MqP *p, const char *feat, char *out, size_t cap);
/* calc body: expr (('+'|'-') expr)* -- simplified to a single flat fold:
 * parse term (op term)*, fold numbers when units match, else keep text. */
static int mq_calc_term(MqP *p, char *out, size_t cap, const char *want_unit, double *num, char *unit_out, size_t ucap);
static int mq_calc_factor(MqP *p, char *out, size_t cap, const char *want_unit, double *num, char *unit_out, size_t ucap) {
    mq_skip(p);
    if (p->pos < p->len && p->s[p->pos] == '(') {
        p->pos++;
        int ok = mq_calc_expr(p, out, cap, want_unit);
        mq_skip(p);
        if (p->pos >= p->len || p->s[p->pos] != ')') return 0;
        p->pos++;
        return ok;
    }
    /* nested calc( */
    {
        size_t save = p->pos;
        char id[32];
        if (mq_parse_ident(p, id, sizeof(id)) && !strcmp(id, "calc")) {
            mq_skip(p);
            if (p->pos < p->len && p->s[p->pos] == '(') {
                p->pos++;
                char inner[256];
                int ok = mq_calc_expr(p, inner, sizeof(inner), want_unit);
                mq_skip(p);
                if (p->pos >= p->len || p->s[p->pos] != ')') return 0;
                p->pos++;
                if (!ok) return 0;
                snprintf(out, cap, "calc(%s)", inner);
                *num = 0.0; unit_out[0] = 0;
                return 1;
            }
        }
        p->pos = save;
    }
    double v;
    if (!mq_parse_number(p, &v)) return 0;
    char un[24];
    mq_parse_unit(p, un, sizeof(un));
    const char *uu = un;
    if (want_unit && !strcmp(want_unit, "resolution")) {
        if (!strcmp(un, "x") || !strcmp(un, "dppx")) uu = "dppx";
        else if (!strcmp(un, "dpi")) { v /= 96.0; uu = "dppx"; }
        else if (!strcmp(un, "dpcm")) { v /= 37.7952755906; uu = "dppx"; }
        else if (un[0]) return 0;
    }
    if (want_unit && !strcmp(want_unit, "length")) {
        static const char *lens[] = {"px","em","rem","vw","vh","vmin","vmax","svw","svh","lvw","lvh","dvw","dvh","ch","ex","cap","ic","lh","rlh","cm","mm","in","pt","pc","q","%",NULL};
        int islen = !un[0];
        for (int i = 0; lens[i]; i++) if (!strcmp(un, lens[i])) islen = 1;
        if (!islen) return 0;
    }
    if (want_unit && !strcmp(want_unit, "number")) {
        if (un[0]) return 0;
    }
    char nb[48];
    mq_fmt_num(nb, sizeof(nb), v);
    snprintf(out, cap, "%s%s", nb, uu ? uu : un);
    *num = v;
    snprintf(unit_out, ucap, "%s", uu ? uu : un);
    return 1;
}
static int mq_calc_term(MqP *p, char *out, size_t cap, const char *want_unit, double *num, char *unit_out, size_t ucap) {
    /* term := factor (('*'|'/') factor)* ; '*' needs a unitless side,
     * '/' needs a unitless divisor (calc typing). Fold plain numbers. */
    char acc_text[256];
    double acc = 0; char acc_unit[24] = "";
    if (!mq_calc_factor(p, acc_text, sizeof(acc_text), want_unit, &acc, acc_unit, sizeof(acc_unit))) return 0;
    for (;;) {
        mq_skip(p);
        if (p->pos >= p->len || (p->s[p->pos] != '*' && p->s[p->pos] != '/')) break;
        char op = p->s[p->pos]; p->pos++;
        char rtext[256]; double rv = 0; char ru[24] = "";
        if (!mq_calc_factor(p, rtext, sizeof(rtext), want_unit, &rv, ru, sizeof(ru))) return 0;
        if (op == '*') {
            if (acc_unit[0] && ru[0]) return 0;
            acc *= rv;
            if (!acc_unit[0] && ru[0]) snprintf(acc_unit, sizeof(acc_unit), "%s", ru);
        } else {
            if (ru[0] || rv == 0.0) return 0;
            acc /= rv;
        }
        char nb[48]; mq_fmt_num(nb, sizeof(nb), acc);
        snprintf(acc_text, sizeof(acc_text), "%s%s", nb, acc_unit);
    }
    snprintf(out, cap, "%s", acc_text);
    *num = acc;
    snprintf(unit_out, ucap, "%s", acc_unit);
    return 1;
}
static int mq_calc_expr(MqP *p, char *out, size_t cap, const char *want_unit) {
    char result[256];
    double acc = 0; char acc_unit[24] = "";
    int have = 0;
    if (!mq_calc_term(p, result, sizeof(result), want_unit, &acc, acc_unit, sizeof(acc_unit))) return 0;
    have = 1;
    for (;;) {
        mq_skip(p);
        if (p->pos >= p->len || (p->s[p->pos] != '+' && p->s[p->pos] != '-')) break;
        char op = p->s[p->pos]; p->pos++;
        char rtext[256]; double rv = 0; char ru[24] = "";
        if (!mq_calc_term(p, rtext, sizeof(rtext), want_unit, &rv, ru, sizeof(ru))) return 0;
        (void)op;
        /* fold only same-unit plain numbers; else keep the source shape */
        if (acc_unit[0] && !strcmp(acc_unit, ru)) {
            acc = (op == '+') ? acc + rv : acc - rv;
            char nb[48]; mq_fmt_num(nb, sizeof(nb), acc);
            snprintf(result, sizeof(result), "%s%s", nb, acc_unit);
        } else {
            char nb[48]; mq_fmt_num(nb, sizeof(nb), acc);
            char nb2[48]; mq_fmt_num(nb2, sizeof(nb2), rv);
            snprintf(result, sizeof(result), "%s%s %c %s%s", nb, acc_unit, op, nb2, ru);
            acc = 0; acc_unit[0] = 0; /* no longer foldable */
        }
    }
    (void)have;
    snprintf(out, cap, "%s", result);
    return 1;
}
/* Feature value kind: what unit family a feature takes (for calc folding). */
static const char *mq_feature_kind(const char *name) {
    if (strstr(name, "width") || strstr(name, "height")) return "length";
    if (strstr(name, "resolution") || strstr(name, "device-pixel-ratio") || strstr(name, "-webkit-device-pixel-ratio")) return "resolution";
    if (strstr(name, "-color") || !strcmp(name, "color") || !strcmp(name, "monochrome") || !strcmp(name, "grid") || !strcmp(name, "scan") ||
        strstr(name, "aspect-ratio") || strstr(name, "opacity") || strstr(name, "update")) return "number";
    return NULL;
}
static int mq_is_known_feature(const char *name) {
    static const char *feats[] = {
        "width","height","device-width","device-height","aspect-ratio","device-aspect-ratio",
        "orientation","resolution","color","color-index","monochrome","grid","hover","any-hover",
        "pointer","any-pointer","display-mode","scripting","update","overflow-block","overflow-inline",
        "color-gamut","prefers-color-scheme","prefers-reduced-motion","prefers-reduced-transparency",
        "prefers-contrast","forced-colors","inverted-colors","environment-blending","dynamic-range",
        "video-dynamic-range","horizontal-viewport-segments","vertical-viewport-segments",
        "-webkit-device-pixel-ratio","device-pixel-ratio", NULL };
    const char *n = name;
    if (!strncmp(n, "min-", 4)) n += 4;
    else if (!strncmp(n, "max-", 4)) n += 4;
    for (int i = 0; feats[i]; i++) if (!strcmp(n, feats[i])) return 1;
    return 0;
}
/* Serialize one parenthesized feature body (inside parens, NUL-terminated copy). */
static int mq_serialize_feature(const char *body, char *out, size_t cap) {
    MqP p = { body, 0, strlen(body) };
    char name[96];
    if (!mq_parse_ident(&p, name, sizeof(name))) return 0;
    mq_skip(&p);
    if (p.pos >= p.len) { /* boolean feature: (color) */
        if (!mq_is_known_feature(name)) return 0;
        snprintf(out, cap, "(%s)", name);
        return 1;
    }
    /* range form: (width >= 600px) / (600px <= width) - keep lowercased,
     * single-spaced, numbers normalized by re-emitting the value text. */
    {
        const char *rest = body + p.pos;
        const char *op = NULL; size_t oplen = 0;
        if (!strncmp(rest, ">=", 2)) { op = ">="; oplen = 2; }
        else if (!strncmp(rest, "<=", 2)) { op = "<="; oplen = 2; }
        else if (rest[0] == '>' || rest[0] == '<') { op = rest[0] == '>' ? ">" : "<"; oplen = 1; }
        else if (rest[0] == '=') { op = "="; oplen = 1; }
        if (op) {
            MqP q = { rest + oplen, 0, strlen(rest + oplen) };
            char vbuf[256]; double nv; char un[24];
            mq_skip(&q);
            /* value may be calc(...) - recurse via the value serializer */
            char vser[256];
            MqP qs = { rest + oplen, 0, strlen(rest + oplen) };
            if (!mq_serialize_value(&qs, name, vser, sizeof(vser))) return 0;
            mq_skip(&qs);
            if (qs.pos < qs.len) return 0;
            if (!mq_is_known_feature(name)) return 0;
            snprintf(out, cap, "(%s %s %s)", name, op, vser);
            (void)vbuf; (void)nv; (void)un;
            return 1;
        }
    }
    if (body[p.pos] != ':') return 0;
    p.pos++;
    if (!mq_is_known_feature(name)) return 0;
    char vser[256];
    /* value text: everything to end (already a copy), trimmed */
    {
        MqP q = { body + p.pos, 0, strlen(body + p.pos) };
        if (!mq_serialize_value(&q, name, vser, sizeof(vser))) return 0;
        mq_skip(&q);
        if (q.pos < q.len) return 0;
    }
    snprintf(out, cap, "(%s: %s)", name, vser);
    return 1;
}
/* Serialize a feature value: number+unit, calc(), ratio, or keyword. */
static int mq_serialize_value(MqP *p, const char *feat, char *out, size_t cap) {
    mq_skip(p);
    if (p->pos >= p->len) return 0;
    const char *kind = feat ? mq_feature_kind(feat) : NULL;
    /* calc( */
    {
        size_t save = p->pos; char id[32];
        if (mq_parse_ident(p, id, sizeof(id)) && !strcmp(id, "calc")) {
            mq_skip(p);
            if (p->pos < p->len && p->s[p->pos] == '(') {
                p->pos++;
                char inner[256];
                if (!mq_calc_expr(p, inner, sizeof(inner), kind)) return 0;
                mq_skip(p);
                if (p->pos >= p->len || p->s[p->pos] != ')') return 0;
                p->pos++;
                snprintf(out, cap, "calc(%s)", inner);
                return 1;
            }
        }
        p->pos = save;
    }
    /* percentage / number with unit. Plain (non-calc) values keep their
     * WRITTEN unit lowercased (1x stays 1x, 600dpi stays 600dpi); only
     * calc() results canonicalize to dppx (measured 2026-12-10 against
     * WPT match-media-parsing: canonicalizing plain values failed 5). */
    {
        double v;
        size_t save = p->pos;
        if (mq_parse_number(p, &v)) {
            char un[24];
            mq_parse_unit(p, un, sizeof(un));
            const char *uu = un;
            if (kind && !strcmp(kind, "resolution")) {
                if (!strcmp(un, "x") || !strcmp(un, "dppx") || !strcmp(un, "dpi") || !strcmp(un, "dpcm")) { /* keep written */ }
                else if (un[0]) return 0;
            }
            if (p->pos < p->len && p->s[p->pos] == '%') { p->pos++; uu = "%"; }
            /* ratio a/b (aspect-ratio): number unit "/" number */
            mq_skip(p);
            if (p->pos < p->len && p->s[p->pos] == '/') {
                p->pos++;
                double b;
                if (!mq_parse_number(p, &b)) return 0;
                char nb[48], nb2[48];
                mq_fmt_num(nb, sizeof(nb), v); mq_fmt_num(nb2, sizeof(nb2), b);
                snprintf(out, cap, "%s%s / %s", nb, uu, nb2);
                return 1;
            }
            char nb[48];
            mq_fmt_num(nb, sizeof(nb), v);
            snprintf(out, cap, "%s%s", nb, uu ? uu : un);
            return 1;
        }
        p->pos = save;
    }
    /* keyword / ident value */
    {
        char id[96];
        if (mq_parse_ident(p, id, sizeof(id))) {
            snprintf(out, cap, "%s", id);
            return 1;
        }
    }
    return 0;
}
/* Serialize one comma item; 0 => invalid => "not all". */
static int mq_serialize_item(const char *item, char *out, size_t cap) {
    MqP p = { item, 0, strlen(item) };
    mq_skip(&p);
    if (p.pos >= p.len) return 0;   /* empty item => not all (except whole-query empty, handled by caller) */
    int neg = 0;
    if (mq_word_is(&p, "not")) neg = 1;
    else mq_word_is(&p, "only");   /* only is dropped in serialization */
    char tmp[1024];
    size_t tl = 0;
    tmp[0] = 0;
    /* optional media type ident before any '(' */
    {
        size_t save = p.pos;
        mq_skip(&p);
        if (p.pos < p.len && mq_ident_start((unsigned char)p.s[p.pos])) {
            char id[96];
            MqP q = p;
            if (mq_parse_ident(&q, id, sizeof(id)) && strcmp(id, "and")) {
                /* a bare ident not followed by '(' or "and" is a media type */
                int nt = snprintf(tmp + tl, sizeof(tmp) - tl, "%s%s", tl ? " " : "", id);
                if (nt > 0) tl += (size_t)nt;
                p = q;
                /* "and" joins type to first feature */
                MqP r = p;
                if (mq_word_is(&r, "and")) {
                    int nt2 = snprintf(tmp + tl, sizeof(tmp) - tl, " and");
                    if (nt2 > 0) tl += (size_t)nt2;
                    p = r;
                }
            } else {
                p.pos = save;
            }
        }
    }
    int first_feat = 1;
    for (;;) {
        mq_skip(&p);
        if (p.pos >= p.len) break;
        if (!first_feat) {
            MqP r = p;
            if (!mq_word_is(&r, "and")) return 0;
            p = r;
            mq_skip(&p);
            if (p.pos >= p.len) return 0;   /* trailing "and" */
        }
        if (p.pos >= p.len || p.s[p.pos] != '(') return 0;
        /* find matching ')' (or end = unclosed, which serializes closed) */
        size_t depth = 0, st = p.pos + 1, i = p.pos;
        int closed = 0;
        while (i < p.len) {
            if (p.s[i] == '(') depth++;
            else if (p.s[i] == ')') { depth--; if (depth == 0) { closed = 1; break; } }
            i++;
        }
        char body[512];
        size_t bl = closed ? (i - st) : (p.len - st);
        if (bl >= sizeof(body)) return 0;
        memcpy(body, p.s + st, bl); body[bl] = 0;
        char fser[512];
        if (!mq_serialize_feature(body, fser, sizeof(fser))) return 0;
        int nt = snprintf(tmp + tl, sizeof(tmp) - tl, "%s%s", tl ? " " : "", fser);
        if (nt < 0) return 0;
        tl += (size_t)nt;
        first_feat = 0;
        p.pos = closed ? i + 1 : p.len;
    }
    if (!tmp[0]) return 0;
    if (neg) snprintf(out, cap, "not %s", tmp);
    else snprintf(out, cap, "%s", tmp);
    return 1;
}
static void nb_mq_serialize(const char *q, char *out, size_t cap) {
    out[0] = 0;
    if (!q) return;
    /* whole query empty/whitespace => "" */
    {
        const char *s = q;
        while (*s && isspace((unsigned char)*s)) s++;
        if (!*s) return;
    }
    size_t tl = 0;
    const char *p = q;
    for (;;) {
        /* split on top-level commas (no nesting in MQ lists) */
        const char *comma = strchr(p, ',');
        char item[768];
        size_t il = comma ? (size_t)(comma - p) : strlen(p);
        if (il >= sizeof(item)) il = sizeof(item) - 1;
        memcpy(item, p, il); item[il] = 0;
        char ser[1024];
        const char *use = "not all";
        if (mq_serialize_item(item, ser, sizeof(ser))) use = ser;
        int nt = snprintf(out + tl, cap - tl, "%s%s", tl ? ", " : "", use);
        if (nt < 0) break;
        tl += (size_t)nt;
        if (!comma) break;
        p = comma + 1;
    }
}

static JSValue nb_match_media(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val;
    char *q = (argc > 0 && JS_IsString(argv[0])) ? JS_ToCString(ctx, argv[0]) : NULL;
    JSValue mql = JS_NewObject(ctx);
    char mediaser[2048];
    nb_mq_serialize(q ? q : "", mediaser, sizeof(mediaser));
    JS_SetPropertyStr(ctx, mql, "__nb_mq_query", JS_NewString(ctx, q ? q : ""));
    JS_SetPropertyStr(ctx, mql, "__nb_mq_media", JS_NewString(ctx, mediaser));
    JS_SetPropertyStr(ctx, mql, "__nb_mq_listeners", JS_NewArray(ctx));
    JS_SetPropertyStr(ctx, mql, "addListener", JS_NewCFunction(ctx, nb_mq_add_listener, "addListener", 1));
    JS_SetPropertyStr(ctx, mql, "removeListener", JS_NewCFunction(ctx, nb_mq_remove_listener, "removeListener", 1));
    JS_SetPropertyStr(ctx, mql, "addEventListener", JS_NewCFunction(ctx, nb_mq_add_event_listener, "addEventListener", 2));
    JS_SetPropertyStr(ctx, mql, "removeEventListener", JS_NewCFunction(ctx, nb_mq_remove_event_listener, "removeEventListener", 2));
    JS_SetPropertyStr(ctx, mql, "dispatchEvent", JS_NewCFunction(ctx, nb_mq_dispatch, "dispatchEvent", 1));
    JS_SetPropertyStr(ctx, mql, "onchange", JS_NULL);
    {
        JSAtom nm = JS_NewAtom(ctx, "media");
        JS_DefinePropertyGetSet(ctx, mql, nm, JS_NewCFunction(ctx, nb_mq_get_query, "get media", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "matches");
        JS_DefinePropertyGetSet(ctx, mql, nm, JS_NewCFunction(ctx, nb_mq_get_matches, "get matches", 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
        JS_FreeAtom(ctx, nm);
    }
    JS_FreeCString(ctx, q);
    return mql;
}

