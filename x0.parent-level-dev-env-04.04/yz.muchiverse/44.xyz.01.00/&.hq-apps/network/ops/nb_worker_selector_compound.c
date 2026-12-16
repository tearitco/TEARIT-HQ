/* nb_worker_selector_compound.c - basic selector compound matching helpers (mechanical extract, single-TU include) */
static NbNode *g_sel_scope = NULL;
static const char *nb_css_skip_escape(const char *p) {
    if (*p != '\\') return p;
    p++;
    if (!*p) return p;
    int ishex = (*p>='0'&&*p<='9')||(*p>='a'&&*p<='f')||(*p>='A'&&*p<='F');
    if (ishex) {
        int hx = 0;
        while (hx < 6 && ((*p>='0'&&*p<='9')||(*p>='a'&&*p<='f')||(*p>='A'&&*p<='F'))) { p++; hx++; }
        if (*p=='\r' && p[1]=='\n') p += 2;
        else if (*p==' '||*p=='\t'||*p=='\n'||*p=='\r'||*p=='\f') p++;
        return p;
    }
    if (*p == '\n' || *p == '\r' || *p == '\f') return p + 1;
    return p + 1;
}
static size_t nb_css_unescape(const char *s, char *out, size_t outsz) {
    size_t o = 0;
    for (const char *p = s; *p && o + 4 < outsz; ) {
        unsigned char c = (unsigned char)*p;
        if (c != '\\') { out[o++] = (char)c; p++; continue; }
        const char *next = nb_css_skip_escape(p);
        p++;
        if (!*p) { if (o+3 < outsz) { out[o++]=(char)0xEF; out[o++]=(char)0xBF; out[o++]=(char)0xBD; } break; }
        int ishex = (*p>='0'&&*p<='9')||(*p>='a'&&*p<='f')||(*p>='A'&&*p<='F');
        if (ishex) {
            unsigned int cp = 0; int nd = 0;
            while (*p && nd < 6) {
                unsigned char h = (unsigned char)*p;
                int hv = -1;
                if (h>='0'&&h<='9') hv=h-'0';
                else if (h>='a'&&h<='f') hv=10+h-'a';
                else if (h>='A'&&h<='F') hv=10+h-'A';
                else break;
                cp = (cp<<4) | (unsigned)hv; nd++; p++;
            }
            if (*p=='\r' && p[1]=='\n') p += 2;
            else if (*p==' '||*p=='\t'||*p=='\n'||*p=='\r'||*p=='\f') p++;
            if (cp == 0 || cp > 0x10FFFF || (cp>=0xD800 && cp<=0xDFFF)) cp = 0xFFFD;
            if (cp < 0x80) out[o++] = (char)cp;
            else if (cp < 0x800) { out[o++]=(char)(0xC0|(cp>>6)); out[o++]=(char)(0x80|(cp&0x3F)); }
            else if (cp < 0x10000) { out[o++]=(char)(0xE0|(cp>>12)); out[o++]=(char)(0x80|((cp>>6)&0x3F)); out[o++]=(char)(0x80|(cp&0x3F)); }
            else { out[o++]=(char)(0xF0|(cp>>18)); out[o++]=(char)(0x80|((cp>>12)&0x3F)); out[o++]=(char)(0x80|((cp>>6)&0x3F)); out[o++]=(char)(0x80|(cp&0x3F)); }
            continue;
        }
        if (*p == '\n' || *p == '\r' || *p == '\f') { p = next; continue; }
        out[o++] = *p++;
    }
    out[o] = 0;
    return o;
}
static int nb_ascii_ieq(const char *a, const char *b) {
    while (*a && *b) {
        unsigned char ca = (unsigned char)*a, cb = (unsigned char)*b;
        if (ca >= 'A' && ca <= 'Z') ca = (unsigned char)(ca + 32);
        if (cb >= 'A' && cb <= 'Z') cb = (unsigned char)(cb + 32);
        if (ca != cb) return 0;
        a++; b++;
    }
    return *a == 0 && *b == 0;
}
static int has_class(const NbNode *n, const char *tok) {
    if (!n || !n->cls || !tok) return 0;
    char tcopy[256]; size_t tl = strlen(tok); if (tl > 255) tl = 255;
    memcpy(tcopy, tok, tl); tcopy[tl] = 0;
    int any = 0;
    int quirks = nb_dom_quirks;
    char *tsave = NULL;
    char *t = strtok_r(tcopy, " \t\r\n\f", &tsave);
    while (t) {
        any = 1;
        char copy[512]; size_t cl = strlen(n->cls); if (cl > 511) cl = 511;
        memcpy(copy, n->cls, cl); copy[cl] = 0;
        int found = 0;
        char *csave = NULL;
        char *c = strtok_r(copy, " \t\r\n\f", &csave);
        while (c) {
            if (quirks ? nb_ascii_ieq(c, t) : !strcmp(c, t)) { found = 1; break; }
            c = strtok_r(NULL, " \t\r\n\f", &csave);
        }
        if (!found) return 0;
        t = strtok_r(NULL, " \t\r\n\f", &tsave);
    }
    return any;
}
static int match_any_selector(NbNode *n, const char *sel);
/* Foreign-content derivation for selector attr matching: attribute names
 * are case-sensitive on SVG/MathML elements, ASCII-case-insensitive on
 * HTML elements (WPT querySelector-mixed-case). Parsed nodes carry no
 * ns on the wire, so derive from the ancestor chain. */
static int nb_sel_is_foreign(const NbNode *n) {
    if (n->ns) return strcmp(n->ns, "http://www.w3.org/1999/xhtml") != 0;
    for (const NbNode *a = n; a; a = a->parent) {
        if (!a->tag) continue;
        if (!strcmp(a->tag, "svg") || !strcmp(a->tag, "math")) return 1;
        if (a != n && !strcmp(a->tag, "foreignobject")) return 0;
    }
    return 0;
}
/* Exact-case attribute lookup in the flat blob (foreign elements).
 * Returns 1 if present; decoded value (or "") into out. */
static int nb_sel_attr_exact(const NbNode *n, const char *name, char *out, size_t outsz) {
    if (outsz) out[0] = 0;
    if (!n->attrs) return 0;
    size_t nlen = strlen(name);
    const char *p = n->attrs;
    const char *end = n->attrs + (n->attrs_len ? n->attrs_len : strlen(n->attrs));
    while (p < end && *p) {
        while (p < end && *p && isspace((unsigned char)*p)) p++;
        if (p >= end) break;
        const char *ks = p;
        while (p < end && *p && !isspace((unsigned char)*p) && *p != '=' && *p != '>') p++;
        size_t kl = (size_t)(p - ks);
        int found = (kl == nlen && !strncmp(ks, name, nlen));
        if (p < end && *p == '=') {
            p++;
            while (p < end && *p && isspace((unsigned char)*p)) p++;
            char qc = 0;
            if (p < end && (*p == '"' || *p == '\'')) { qc = *p; p++; }
            const char *vs = p;
            if (qc) { while (p < end && *p != qc) p++; }
            else { while (p < end && *p && !isspace((unsigned char)*p)) p++; }
            size_t vl = (size_t)(p - vs);
            if (found) {
                char vbuf[1024]; size_t vc = vl < sizeof(vbuf) - 1 ? vl : sizeof(vbuf) - 1;
                memcpy(vbuf, vs, vc); vbuf[vc] = 0;
                (void)outsz;
                nb_decode_entities(vbuf, vc, out, 1);
                return 1;
            }
            if (qc && p < end && *p) p++;
        } else if (found) {
            return 1;
        }
    }
    return 0;
}
/* Invalid-selector check for the public query entry points: an identifier
 * starting with a digit, or "-" followed by a digit, after # or . is a
 * SyntaxError per CSS syntax (WPT ParentNode-querySelector-hyphen-prefix).
 * Scans outside quotes and attribute brackets; backslash escapes skipped. */
static int nb_sel_invalid(const char *sel) {
    int depth = 0; char qch = 0;
    for (const char *p = sel; *p; p++) {
        if (*p == '\\') { if (p[1]) p++; continue; }
        if (qch) { if (*p == qch) qch = 0; continue; }
        if (*p == '"' || *p == '\'') { qch = *p; continue; }
        if (*p == '[') { depth++; continue; }
        if (*p == ']' && depth > 0) { depth--; continue; }
        /* comment-like junk ("//MAIN MENU ...", "<!-- ..."): '/' and '<'
         * never start a compound (WPT invalid-comment-like) */
        if (depth == 0 && (*p == '/' || *p == '<')) return 1;
        if (depth == 0 && (*p == '#' || *p == '.')) {
            unsigned char c1 = (unsigned char)p[1];
            if (isdigit(c1)) return 1;
            if (c1 == '-' && isdigit((unsigned char)p[2])) return 1;
        }
    }
    return 0;
}
static JSValue nb_sel_throw_syntax(JSContext *ctx, const char *sel) {
    JSValue e = JS_NewError(ctx);
    JS_SetPropertyStr(ctx, e, "name", JS_NewString(ctx, "SyntaxError"));
    char msg[320];
    snprintf(msg, sizeof(msg), "'%s' is not a valid selector", sel ? sel : "");
    JS_SetPropertyStr(ctx, e, "message", JS_NewString(ctx, msg));
    JS_SetPropertyStr(ctx, e, "code", JS_NewInt32(ctx, 12));
    JSValue glob = JS_GetGlobalObject(ctx);
    JSValue domex = JS_GetPropertyStr(ctx, glob, "DOMException");
    JSValue dp = JS_GetPropertyStr(ctx, domex, "prototype");
    if (JS_IsObject(dp)) JS_SetPrototype(ctx, e, dp);
    JS_FreeValue(ctx, dp);
    JS_FreeValue(ctx, domex);
    JS_FreeValue(ctx, glob);
    return JS_Throw(ctx, e);
}
/* Namespace attribute selector ([*|href], [|href], [pre|href]): match by
 * local name / qualified name against flat-blob tokens and ns_attrs
 * records. Returns 1 if present; decoded value into out (>=1024 buf). */
static int nb_sel_attr_ns(const NbNode *n, const char *pre, const char *local, int foreign, char *out) {
    out[0] = 0;
    size_t llen = strlen(local);
    const char *p = n->attrs ? n->attrs : "";
    const char *end = p + (n->attrs_len ? n->attrs_len : strlen(p));
    while (p < end && *p) {
        while (p < end && *p && isspace((unsigned char)*p)) p++;
        if (p >= end) break;
        const char *ks = p;
        while (p < end && *p && !isspace((unsigned char)*p) && *p != '=' && *p != '>') p++;
        size_t kl = (size_t)(p - ks);
        char qbuf[128]; size_t kc = kl < 127 ? kl : 127; memcpy(qbuf, ks, kc); qbuf[kc] = 0;
        const char *colon = strrchr(qbuf, ':');
        const char *lp = colon ? colon + 1 : qbuf;
        int lmatch = foreign ? (!strcmp(lp, local)) : (!strcasecmp(lp, local));
        int match = 0;
        if (pre[0] == '*' && !pre[1]) match = lmatch;
        else if (!pre[0]) match = lmatch && !colon && strlen(lp) == llen;
        else {
            size_t pl2 = strlen(pre);
            match = colon && (size_t)(colon - qbuf) == pl2 && !strncmp(qbuf, pre, pl2) && lmatch;
        }
        char qc = 0; const char *vs = NULL; size_t vl = 0;
        if (p < end && *p == '=') {
            p++;
            while (p < end && *p && isspace((unsigned char)*p)) p++;
            if (p < end && (*p == '"' || *p == '\'')) { qc = *p; p++; }
            vs = p;
            if (qc) { while (p < end && *p != qc) p++; }
            else { while (p < end && *p && !isspace((unsigned char)*p)) p++; }
            vl = (size_t)(p - vs);
            if (qc && p < end && *p) p++;
        }
        if (match) {
            if (vs) {
                char vbuf[1024]; size_t vc = vl < sizeof(vbuf) - 1 ? vl : sizeof(vbuf) - 1;
                memcpy(vbuf, vs, vc); vbuf[vc] = 0;
                nb_decode_entities(vbuf, vc, out, 1);
            }
            return 1;
        }
    }
    const char *q = n->ns_attrs ? n->ns_attrs : "";
    while (*q) {
        while (*q && *q != '\x1f') q++; if (*q == '\x1f') q++;
        const char *e_qn = q; while (*q && *q != '\x1f') q++; size_t qn_l = (size_t)(q - e_qn); if (*q == '\x1f') q++;
        const char *e_v = q; while (*q && *q != '\x1e') q++; size_t v_l = (size_t)(q - e_v); if (*q == '\x1e') q++;
        char qbuf[128]; size_t qc2 = qn_l < 127 ? qn_l : 127; memcpy(qbuf, e_qn, qc2); qbuf[qc2] = 0;
        const char *colon = strrchr(qbuf, ':');
        const char *lp = colon ? colon + 1 : qbuf;
        int lmatch = foreign ? (!strcmp(lp, local)) : (!strcasecmp(lp, local));
        int match = 0;
        if (pre[0] == '*' && !pre[1]) match = lmatch;
        else if (!pre[0]) match = lmatch && !colon;
        else match = colon && (size_t)(colon - qbuf) == strlen(pre) && !strncmp(qbuf, pre, strlen(pre)) && lmatch;
        if (match) {
            size_t vc = v_l < 1023 ? v_l : 1023;
            memcpy(out, e_v, vc); out[vc] = 0;
            return 1;
        }
    }
    return 0;
}
static int nb_node_is_form_control(const NbNode *n) {
    if (!n || !n->tag) return 0;
    return !strcmp(n->tag,"input") || !strcmp(n->tag,"select") || !strcmp(n->tag,"textarea") || !strcmp(n->tag,"button");
}
static int nb_node_can_be_disabled(const NbNode *n) {
    if (!n || !n->tag) return 0;
    return !strcmp(n->tag,"button") || !strcmp(n->tag,"input") || !strcmp(n->tag,"select") ||
           !strcmp(n->tag,"textarea") || !strcmp(n->tag,"fieldset") || !strcmp(n->tag,"option") ||
           !strcmp(n->tag,"optgroup");
}
static int nb_node_in_disabled_fieldset_legend(const NbNode *n) {
    for (const NbNode *p = n ? n->parent : NULL; p; p = p->parent) {
        if (p->tag && !strcmp(p->tag, "legend")) {
            /* is this legend the first legend element child of its fieldset parent? */
            const NbNode *fs = p->parent;
            if (fs && fs->tag && !strcmp(fs->tag, "fieldset")) {
                for (const NbNode *c = fs->first_child; c; c = c->next_sibling) {
                    if (c->tag && !strcmp(c->tag, "legend")) return c == p;
                    if (c->tag && c->tag[0] && c->tag[0] != '#') { /* first element child not legend? still check */ }
                }
            }
            return 0;
        }
    }
    return 0;
}
static int nb_node_is_disabled(const NbNode *n) {
    if (!n || !n->tag || !nb_node_can_be_disabled(n)) return 0;
    if (nb_attr_has(n, "disabled")) return 1;
    if (!strcmp(n->tag, "option")) {
        for (const NbNode *p = n->parent; p; p = p->parent) {
            if (p->tag && !strcmp(p->tag, "optgroup") && nb_attr_has(p, "disabled")) return 1;
            if (p->tag && !strcmp(p->tag, "select")) break;
        }
    }
    /* disabled fieldset ancestor: disables descendants except first-legend descendants */
    if (!strcmp(n->tag, "fieldset")) return 0; /* own attr checked above */
    for (const NbNode *p = n->parent; p; p = p->parent) {
        if (p->tag && !strcmp(p->tag, "fieldset") && nb_attr_has(p, "disabled")) {
            if (nb_node_in_disabled_fieldset_legend(n)) continue;
            return 1;
        }
    }
    return 0;
}
static int nb_option_value_missing(const NbNode *opt) {
    if (!opt) return 1;
    if (nb_attr_has(opt, "value")) {
        const char *v = nb_attr_get(opt, "value");
        return !(v && *v); /* value="" is missing */
    }
    /* no value attr: value is text content */
    if (opt->text && opt->text[0]) return 0;
    for (const NbNode *c = opt->first_child; c; c = c->next_sibling) {
        if (c->text && c->text[0]) return 0;
        if (c->text_len > 0) return 0;
    }
    return 1;
}
static int nb_select_value_missing(const NbNode *n) {
    /* find selected option; if none, first option is placeholder in some cases - be conservative */
    const NbNode *sel_opt = NULL;
    const NbNode *first_opt = NULL;
    for (const NbNode *c = n->first_child; c; c = c->next_sibling) {
        if (c->tag && !strcmp(c->tag, "option")) {
            if (!first_opt) first_opt = c;
            if (nb_attr_has(c, "selected")) { sel_opt = c; break; }
        } else if (c->tag && !strcmp(c->tag, "optgroup")) {
            for (const NbNode *gc = c->first_child; gc; gc = gc->next_sibling) {
                if (gc->tag && !strcmp(gc->tag, "option")) {
                    if (!first_opt) first_opt = gc;
                    if (nb_attr_has(gc, "selected")) { sel_opt = gc; break; }
                }
            }
            if (sel_opt) break;
        }
    }
    if (!sel_opt) sel_opt = first_opt;
    return nb_option_value_missing(sel_opt);
}
static int nb_control_value_missing(const NbNode *n) {
    if (!n || !n->tag) return 0;
    if (!strcmp(n->tag, "select")) return nb_select_value_missing(n);
    if (!strcmp(n->tag, "textarea")) {
        if (n->text && n->text_len > 0) return 0;
        for (const NbNode *c = n->first_child; c; c = c->next_sibling) if (c->text && c->text_len > 0) return 0;
        return 1;
    }
    if (!strcmp(n->tag, "input")) {
        const char *type = nb_attr_get(n, "type");
        if (type && *type) {
            /* checkbox/radio: required means checked; others: value missing */
            if (!strcasecmp(type, "checkbox") || !strcasecmp(type, "radio")) return !nb_attr_has(n, "checked");
        }
        const char *v = nb_attr_get(n, "value");
        return !(v && *v);
    }
    return 0;
}
static int nb_node_is_invalid(const NbNode *n) {
    if (!n || !n->tag || n->tag[0] == '#') return 0;
    if (!strcmp(n->tag, "fieldset")) {
        for (const NbNode *c = n->first_child; c; c = c->next_sibling) {
            if (nb_node_is_invalid(c)) return 1;
        }
        return 0;
    }
    if (!strcmp(n->tag, "form")) {
        /* minimal: check descendant controls */
        /* simple recursive walk */
        /* avoid deep recursion issues? tree depth small in tests */
    }
    if (nb_node_is_form_control(n)) {
        if (nb_attr_has(n, "disabled")) return 0;
        if (!nb_attr_has(n, "required")) return 0;
        return nb_control_value_missing(n);
    }
    /* form/object elements can be invalid via descendants - handle form */
    if (!strcmp(n->tag, "form")) {
        const NbNode *stack[512]; int sp=0;
        for (const NbNode *c=n->first_child;c;c=c->next_sibling) if(sp<512) stack[sp++]=c;
        while(sp>0){ const NbNode *cur=stack[--sp]; if(!cur||!cur->tag) continue;
            if(nb_node_is_form_control(cur)){ if(nb_node_is_invalid(cur)) return 1; }
            else if(!strcmp(cur->tag,"fieldset")){ if(nb_node_is_invalid(cur)) return 1; }
            else { for(const NbNode *ch=cur->first_child;ch;ch=ch->next_sibling) if(sp<512) stack[sp++]=ch; }
        }
        return 0;
    }
    return 0;
}
static int match_compound(const NbNode *n, const char *cmp) {
    char tag[64] = "", id[64] = "", clbuf[512] = "";
    const char *p = cmp;
    const char *ts = p;
    while (*ts) {
        if (*ts == '\\') { ts = nb_css_skip_escape(ts); continue; }
        if (isalnum((unsigned char)*ts) || *ts == '-' || *ts == '_' || *ts == '*' || *ts == '|' || (unsigned char)*ts >= 0x80) { ts++; continue; }
        break;
    }
    if (ts > p) {
        char raw[128]; size_t rl = (size_t)(ts-p); if (rl>127) rl=127; memcpy(raw,p,rl); raw[rl]=0;
        nb_css_unescape(raw, tag, sizeof(tag));
        p = ts;
    }
again_parts:
    while (*p == '#' || *p == '.') {
        if (*p == '#') {
            p++; const char *es = p;
            while (*es) {
                if (*es == '\\') { es = nb_css_skip_escape(es); continue; }
                if (*es=='#'||*es=='.'||*es=='['||*es==':'||*es==' '||*es=='\t'||*es=='>'||*es=='+'||*es=='~'||*es==',') break;
                es++;
            }
            char raw[128]; size_t rl=(size_t)(es-p); if(rl>127) rl=127; memcpy(raw,p,rl); raw[rl]=0;
            nb_css_unescape(raw, id, sizeof(id));
            p = es;
        } else {
            p++; const char *es = p;
            while (*es) {
                if (*es == '\\') { es = nb_css_skip_escape(es); continue; }
                if (*es=='#'||*es=='.'||*es=='['||*es==':'||*es==' '||*es=='\t'||*es=='>'||*es=='+'||*es=='~'||*es==',') break;
                es++;
            }
            char raw[256]; size_t rl=(size_t)(es-p); if(rl>255) rl=255; memcpy(raw,p,rl); raw[rl]=0;
            char cls[256]; nb_css_unescape(raw, cls, sizeof(cls));
            if (strlen(clbuf) + strlen(cls) < 510) { if (clbuf[0]) strcat(clbuf, " "); strcat(clbuf, cls); }
            p = es;
        }
    }
    if (tag[0]) {
        if (!n->tag || !n->tag[0] || n->tag[0] == '#') return 0;
        const char *pipe = strchr(tag, '|');
        if (pipe) {
            char ns_sel[64] = "", local_sel[64] = "";
            size_t nl = (size_t)(pipe - tag); if (nl > 63) nl = 63; memcpy(ns_sel, tag, nl); ns_sel[nl] = 0;
            strncpy(local_sel, pipe + 1, 63); local_sel[63] = 0;
            const char *nns = n->ns ? (n->ns[0] ? n->ns : NULL) : "http://www.w3.org/1999/xhtml";
            const char *nlocal = (n->local_name && n->local_name[0]) ? n->local_name : n->tag;
            if (!(local_sel[0] == '*' && local_sel[1] == 0)) {
                if (nns && strcmp(nns, "http://www.w3.org/1999/xhtml") == 0) {
                    if (!nb_ascii_ieq(nlocal, local_sel)) return 0;
                } else {
                    if (strcmp(nlocal, local_sel) != 0) return 0;
                }
            }
            if (ns_sel[0] == '*' && ns_sel[1] == 0) { /* any namespace */ }
            else if (ns_sel[0] == 0) { if (nns != NULL) return 0; }
            else { if (!nns || strcmp(nns, ns_sel) != 0) return 0; }
        } else if (tag[0] == '*' && tag[1] == 0) {
            /* universal selector */
        } else {
            const char *nns = n->ns ? (n->ns[0] ? n->ns : NULL) : "http://www.w3.org/1999/xhtml";
            const char *nlocal = (n->local_name && n->local_name[0]) ? n->local_name : n->tag;
            if (nns && strcmp(nns, "http://www.w3.org/1999/xhtml") == 0) {
                if (!nb_ascii_ieq(nlocal, tag)) return 0;
            } else {
                if (strcmp(nlocal, tag) != 0) return 0;
            }
        }
    }
    if (id[0] && (!n->id || strcmp(n->id, id))) return 0;
    char *tok = strtok(clbuf, " ");
    while (tok) { if (!has_class(n, tok)) return 0; tok = strtok(NULL, " "); }
    /* attribute selectors: [attr], [attr=v], [attr*=v], [attr^=v],
     * [attr$=v], [attr~=v]. Real bundles depend on exact matching
     * (webcomponents-lite.js: script[src*="webcomponents-lite.js"]), and
     * unsupported trailing syntax must FAIL rather than match by tag —
     * otherwise querySelector returns a wrong (truthy) element and the
     * caller dereferences it. */
    while (*p == '[') {
        p++;
        const char *as = p;
        while (*as && *as != '=' && *as != ']' && *as != '~' &&
               *as != '^' && *as != '$') {
            if (*as == '*' && as[1] == '=') break;   /* *= operator, not [*|..] */
            as++;
        }
        char attr[64]; size_t ac = (size_t)(as - p); if (ac > 63) ac = 63;
        memcpy(attr, p, ac); attr[ac] = 0;
        char attr_orig[64]; memcpy(attr_orig, attr, ac + 1);
        for (char *t = attr; *t; t++) *t = (char)tolower((unsigned char)*t);
        p = as;
        int op = 0;
        if (*p == '~' || *p == '^' || *p == '$' || *p == '*') {
            op = (*p == '~') ? 5 : (*p == '^') ? 3 : (*p == '$') ? 4 : 2;
            p++; if (*p == '=') p++;
        } else if (*p == '=') { op = 1; p++; }
        /* Foreign elements: attr names case-sensitive (exact token);
         * HTML elements: ASCII-case-insensitive (lowercased lookup). */
        char exact_val[1024];
        int attr_has;
        const char *av;
        char *bar = strchr(attr_orig, '|');
        if (bar) {
            /* namespace attribute selector: [pre|local], [*|local], [|local] */
            char pre[64]; size_t pl3 = (size_t)(bar - attr_orig); if (pl3 > 63) pl3 = 63;
            memcpy(pre, attr_orig, pl3); pre[pl3] = 0;
            attr_has = nb_sel_attr_ns(n, pre, bar + 1, nb_sel_is_foreign(n), exact_val);
            av = exact_val;
        } else if (nb_sel_is_foreign(n)) {
            attr_has = nb_sel_attr_exact(n, attr_orig, exact_val, sizeof(exact_val));
            av = exact_val;
        } else {
            attr_has = nb_attr_has(n, attr);
            av = nb_attr_get(n, attr);
        }
        if (op == 0) {
            if (!attr_has) return 0;
        } else {
            while (*p == ' ' || *p == '\t') p++;
            char q = 0;
            if (*p == '"' || *p == '\'') { q = *p; p++; }
            const char *vs = p;
            if (q) { while (*p && *p != q) p++; }
            else { while (*p && *p != ']' && *p != ' ' && *p != '\t') p++; }
            size_t vn = (size_t)(p - vs); char val[512];
            size_t vc = vn < 511 ? vn : 511; memcpy(val, vs, vc); val[vc] = 0;
            if (q && *p == q) p++;
            while (*p == ' ' || *p == '\t') p++;
            int ci = 0;
            if (*p == 'i' || *p == 'I') { ci = 1; p++; }
            else if (*p == 's' || *p == 'S') { ci = 0; p++; }
            while (*p == ' ' || *p == '\t') p++;
            /* An absent attribute matches NO value operation, not even
             * equality with "" (nb_attr_get reads absent as ""). */
            if (!attr_has) return 0;
            int ok = 0;
            if (!av) av = "";
            if (ci) {
                switch (op) {
                    case 1: ok = (strcasecmp(av, val) == 0); break;
                    case 2: {
                        size_t al = strlen(av), vl = strlen(val);
                        ok = 0;
                        if (vl <= al) for (size_t i = 0; i + vl <= al; i++) { if (strncasecmp(av+i, val, vl)==0) { ok=1; break; } }
                    } break;
                    case 3: ok = (strncasecmp(av, val, strlen(val)) == 0); break;
                    case 4: { size_t al = strlen(av), vl = strlen(val); ok = (al >= vl && strncasecmp(av + al - vl, val, vl) == 0); } break;
                    case 5: { const char *ss = av; size_t vl = strlen(val);
                              while (*ss) { while (*ss == ' ' || *ss == '\t') ss++;
                                  const char *ws = ss;
                                  while (*ss && *ss != ' ' && *ss != '\t') ss++;
                                  if ((size_t)(ss - ws) == vl && strncasecmp(ws, val, vl) == 0) { ok = 1; break; } } } break;
                }
            } else {
                switch (op) {
                    case 1: ok = (strcmp(av, val) == 0); break;
                    case 2: ok = (strstr(av, val) != NULL); break;
                    case 3: ok = (strncmp(av, val, strlen(val)) == 0); break;
                    case 4: { size_t al = strlen(av), vl = strlen(val);
                              ok = (al >= vl && strcmp(av + al - vl, val) == 0); } break;
                    case 5: { const char *ss = av; size_t vl = strlen(val);
                              while (*ss) { while (*ss == ' ' || *ss == '\t') ss++;
                                  const char *ws = ss;
                                  while (*ss && *ss != ' ' && *ss != '\t') ss++;
                                  if ((size_t)(ss - ws) == vl && strncmp(ws, val, vl) == 0) { ok = 1; break; } } } break;
                }
            }
            if (!ok) return 0;
        }
        while (*p == ' ' || *p == '\t') p++;
        if (*p == ']') p++; else return 0;
        while (*p == ' ' || *p == '\t') p++;
    }
    while (*p == ':') {
        p++;
        if (strncmp(p, "is(", 3) == 0 || strncmp(p, "where(", 6) == 0) {
            /* :is()/:where() - forgiving any-of inner selector list
             * (WPT ParentNode-querySelector-is-nested-pseudo-class). */
            p += (p[0] == 'i') ? 3 : 6;
            const char *is = p; int depth = 1;
            while (*p && depth > 0) { if (*p=='(') depth++; else if (*p==')') depth--; if (depth>0) p++; }
            char inner[512]; size_t il = (size_t)(p - is); if (il>511) il=511; memcpy(inner,is,il); inner[il]=0;
            if (*p == ')') p++;
            if (!match_any_selector((NbNode*)n, inner)) return 0;
        } else if (strncmp(p, "not(", 4) == 0) {
            p += 4;
            const char *is = p; int depth = 1;
            while (*p && depth > 0) { if (*p=='(') depth++; else if (*p==')') depth--; if (depth>0) p++; }
            char inner[256]; size_t il = (size_t)(p - is); if (il>255) il=255; memcpy(inner,is,il); inner[il]=0;
            if (*p == ')') p++;
            if (match_any_selector((NbNode*)n, inner)) return 0;
        } else if (strncmp(p, "has(", 4) == 0) {
            /* :has relative selector anchored at n (2026-12-10): '>' =
               children, '+'/'~' = following siblings, bare = descendants.
               :scope inside refers to g_sel_scope (matches/closest/query
               receiver), untouched here. WPT Element-closest :has(> :scope). */
            p += 4;
            const char *is = p; int depth = 1;
            while (*p && depth > 0) { if (*p=='(') depth++; else if (*p==')') depth--; if (depth>0) p++; }
            char inner[512]; size_t il = (size_t)(p - is); if (il > 511) il = 511; memcpy(inner, is, il); inner[il] = 0;
            if (*p == ')') p++;
            const char *q = inner;
            while (*q == ' ' || *q == '\t') q++;
            int ok = 0;
            if (*q == '>') {
                q++;
                for (NbNode *c = n->first_child; c && !ok; c = c->next_sibling)
                    if (c->tag && match_any_selector(c, q)) ok = 1;
            } else if (*q == '+') {
                q++;
                NbNode *nx = NULL; int seen = 0;
                for (NbNode *s = n->parent ? n->parent->first_child : NULL; s; s = s->next_sibling) {
                    if (seen) { if (s->tag) { nx = s; break; } }
                    if (s == n) seen = 1;
                }
                if (nx && match_any_selector(nx, q)) ok = 1;
            } else if (*q == '~') {
                q++;
                int seen = 0;
                for (NbNode *s = n->parent ? n->parent->first_child : NULL; s && !ok; s = s->next_sibling) {
                    if (s == n) { seen = 1; continue; }
                    if (seen && s->tag && match_any_selector(s, q)) ok = 1;
                }
            } else {
                NbNode *stack[256]; int sp = 0;
                for (NbNode *c = n->first_child; c && sp < 256; c = c->next_sibling) stack[sp++] = c;
                while (sp > 0 && !ok) {
                    NbNode *c = stack[--sp];
                    if (c->tag && match_any_selector(c, inner)) ok = 1;
                    for (NbNode *g = c->first_child; g && sp < 256; g = g->next_sibling) stack[sp++] = g;
                }
            }
            if (!ok) return 0;
        } else if (strncmp(p, "first-child", 11) == 0 && (p[11]==0||p[11]==':'||p[11]==' '||p[11]==']'||p[11]==',')) {
            p += 11;
            NbNode *par=n->parent; int ok=0; if(par){ for(NbNode *s=par->first_child;s;s=s->next_sibling){ if(s->tag&&s->tag[0]&&s->tag[0]!='#'){ ok=(s==n); break; } } }
            if(!ok) return 0;
        } else if (strncmp(p, "last-child", 10) == 0 && (p[10]==0||p[10]==':'||p[10]==' '||p[10]==']'||p[10]==',')) {
            p += 10;
            NbNode *par=n->parent; int ok=0; if(par){ NbNode *last=NULL; for(NbNode *s=par->first_child;s;s=s->next_sibling){ if(s->tag&&s->tag[0]&&s->tag[0]!='#') last=s; } ok=(last==n); }
            if(!ok) return 0;
        } else if (strncmp(p, "only-child", 10) == 0 && (p[10]==0||p[10]==':'||p[10]==' '||p[10]==']'||p[10]==',')) {
            p += 10;
            NbNode *par=n->parent; int cnt=0; if(par){ for(NbNode *s=par->first_child;s;s=s->next_sibling){ if(s->tag&&s->tag[0]&&s->tag[0]!='#') cnt++; } }
            if(cnt!=1) return 0;
        } else if (strncmp(p, "empty", 5) == 0 && (p[5]==0||p[5]==':'||p[5]==' '||p[5]==']'||p[5]==',')) {
            p += 5;
            int has=0; for(NbNode *c=n->first_child;c;c=c->next_sibling){ if(c->tag){ if(strcmp(c->tag,"#comment")==0||strcmp(c->tag,"#pi")==0) continue; has=1; break; } else { has=1; break; } }
            if(has) return 0;
        } else if (strncmp(p, "scope", 5) == 0 && (p[5]==0||p[5]==':'||p[5]==' '||p[5]==']'||p[5]==',')) {
            p += 5;
            if (n != g_sel_scope) return 0;
        } else if (strncmp(p, "invalid", 7) == 0 && (p[7]==0||p[7]==':'||p[7]==' '||p[7]==']'||p[7]==',')) {
            p += 7;
            if (!nb_node_is_invalid(n)) return 0;
        } else if (strncmp(p, "valid", 5) == 0 && (p[5]==0||p[5]==':'||p[5]==' '||p[5]==']'||p[5]==',')) {
            p += 5;
            /* minimal: valid if candidate for constraint validation and not invalid */
            int candidate = nb_node_is_form_control(n) || !strcmp(n->tag?n->tag:"","fieldset") || !strcmp(n->tag?n->tag:"","form");
            if (!candidate || nb_node_is_invalid(n)) return 0;
        } else if (strncmp(p, "disabled", 8) == 0 && (p[8]==0||p[8]==':'||p[8]==' '||p[8]==']'||p[8]==',')) {
            p += 8;
            if (!nb_node_is_disabled(n)) return 0;
        } else if (strncmp(p, "enabled", 7) == 0 && (p[7]==0||p[7]==':'||p[7]==' '||p[7]==']'||p[7]==',')) {
            p += 7;
            if (!nb_node_can_be_disabled(n) || nb_node_is_disabled(n)) return 0;
        } else if (strncmp(p, "host", 4) == 0 && (p[4]==0||p[4]==':'||p[4]==' '||p[4]==']'||p[4]==',')) {
            p += 4;
            /* :host matches the host element when the query scope is its
             * shadow root (WPT ParentNode-querySelector-host-pseudo-class). */
            if (!g_sel_scope || !g_sel_scope->tag || strcmp(g_sel_scope->tag, "#shadow-root") ||
                g_sel_scope->host != n) return 0;
        } else if (strncmp(p, "first-of-type", 13) == 0 && (p[13]==0||p[13]==':'||p[13]==' '||p[13]==']'||p[13]==',')) {
            p += 13;
            NbNode *par=n->parent; int ok=0; if(par&&n->tag){ for(NbNode *s=par->first_child;s;s=s->next_sibling){ if(s->tag&&s==n){ ok=1; break; } if(s->tag&&!strcmp(s->tag,n->tag)) break; } }
            if(!ok) return 0;
        } else if (strncmp(p, "last-of-type", 12) == 0 && (p[12]==0||p[12]==':'||p[12]==' '||p[12]==']'||p[12]==',')) {
            p += 12;
            NbNode *par=n->parent; int ok=0; if(par&&n->tag){ NbNode *found=NULL; for(NbNode *s=par->first_child;s;s=s->next_sibling){ if(s->tag&&!strcmp(s->tag,n->tag)) found=s; } ok=(found==n); }
            if(!ok) return 0;
        } else if (strncmp(p, "only-of-type", 12) == 0 && (p[12]==0||p[12]==':'||p[12]==' '||p[12]==']'||p[12]==',')) {
            p += 12;
            NbNode *par=n->parent; int cnt=0; if(par&&n->tag){ for(NbNode *s=par->first_child;s;s=s->next_sibling){ if(s->tag&&!strcmp(s->tag,n->tag)) cnt++; } }
            if(cnt!=1) return 0;
        } else if (!strncmp(p, "nth-last-child(", 15) || !strncmp(p, "nth-last-of-type(", 18) ||
                   !strncmp(p, "nth-child(", 10) || !strncmp(p, "nth-of-type(", 12)) {
            /* :nth-*(An+B [of S]?) — was unimplemented: every nth-*
             * selector silently matched nothing (WPT
             * querySelector-id-nth-child). */
            int from_end = !strncmp(p, "nth-last", 8);
            int of_type = strstr(p, "of-type(") != NULL;
            const char *open = strchr(p, '(');
            if (!open) return 0;
            const char *q2 = open + 1; int depth2 = 1;
            while (*q2 && depth2 > 0) { if (*q2=='(') depth2++; else if (*q2==')') depth2--; if (depth2>0) q2++; }
            if (*q2 != ')') return 0;
            char arg[256]; size_t al = (size_t)(q2 - (open + 1)); if (al > 255) al = 255;
            memcpy(arg, open + 1, al); arg[al] = 0;
            p = q2 + 1;
            /* split optional "of <selector>" at paren depth 0 */
            char ofsel[256] = "";
            {
                int d2 = 0;
                for (size_t i = 0; arg[i]; i++) {
                    if (arg[i]=='(') d2++; else if (arg[i]==')') d2--;
                    if (!d2 && arg[i]==' ' && !strncmp(arg+i+1, "of ", 3)) {
                        snprintf(ofsel, sizeof(ofsel), "%s", arg + i + 4);
                        arg[i] = 0;
                        break;
                    }
                }
            }
            /* compact: strip spaces */
            char cs[256]; size_t ci2 = 0;
            for (size_t i = 0; arg[i] && ci2 < 255; i++) if (arg[i]!=' '&&arg[i]!='\t') cs[ci2++] = arg[i];
            cs[ci2] = 0;
            long A = 0, B = 0;
            if (!strcmp(cs, "odd")) { A = 2; B = 1; }
            else if (!strcmp(cs, "even")) { A = 2; B = 0; }
            else {
                char *np2 = strchr(cs, 'n');
                if (np2) {
                    *np2 = 0;
                    if (!cs[0] || !strcmp(cs, "+")) A = 1;
                    else if (!strcmp(cs, "-")) A = -1;
                    else A = strtol(cs, NULL, 10);
                    B = np2[1] ? strtol(np2 + 1, NULL, 10) : 0;
                } else A = 0, B = strtol(cs, NULL, 10);
            }
            NbNode *par = n->parent;
            if (!par) return 0;
            long pos_start = -1, pos_end = -1, idx2 = 0;
            for (NbNode *s = par->first_child; s; s = s->next_sibling) {
                if (!s->tag || !s->tag[0] || s->tag[0]=='#') continue;
                if (of_type && strcmp(s->tag, n->tag ? n->tag : "")) continue;
                if (ofsel[0] && !match_any_selector(s, ofsel)) continue;
                idx2++;
                if (s == n) pos_start = idx2;
            }
            if (pos_start < 0) return 0;
            pos_end = idx2 - pos_start + 1;
            long ix = from_end ? pos_end : pos_start;
            int ok;
            if (A == 0) ok = (ix == B);
            else if (A > 0) ok = (ix >= B && (ix - B) % A == 0);
            else ok = (ix <= B && (B - ix) % (-A) == 0);
            if (!ok) return 0;
        } else {
            /* unsupported pseudo -> no false match */
            return 0;
        }
    }
    /* Compound parts may follow a pseudo in any order (e.g.
     * :is(button)[type=submit]): loop back for more #/. /[attr]/:pseudo. */
    if (*p == '#' || *p == '.' || *p == '[' || *p == ':') goto again_parts;
    if (*p) return 0;   /* unsupported selector syntax -> no false match */
    return 1;
}
