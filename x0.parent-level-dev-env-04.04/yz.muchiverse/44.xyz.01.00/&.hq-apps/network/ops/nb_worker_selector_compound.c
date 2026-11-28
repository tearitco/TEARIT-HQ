/* nb_worker_selector_compound.c - basic selector compound matching helpers (mechanical extract, single-TU include) */
static NbNode *g_sel_scope = NULL;
static size_t nb_css_unescape(const char *s, char *out, size_t outsz) {
    size_t o = 0;
    for (size_t i = 0; s[i] && o + 4 < outsz; ) {
        unsigned char c = (unsigned char)s[i];
        if (c != '\\') { out[o++] = (char)c; i++; continue; }
        i++;
        if (!s[i]) { /* EOF after backslash: replacement char */ 
            if (o+3 < outsz) { out[o++]=(char)0xEF; out[o++]=(char)0xBF; out[o++]=(char)0xBD; }
            break;
        }
        /* hex escape: 1-6 hex digits, optional trailing whitespace */
        int ishex = (s[i]>='0'&&s[i]<='9')||(s[i]>='a'&&s[i]<='f')||(s[i]>='A'&&s[i]<='F');
        if (ishex) {
            unsigned int cp = 0; int nd = 0;
            while (s[i] && nd < 6) {
                unsigned char h = (unsigned char)s[i];
                int hv = -1;
                if (h>='0'&&h<='9') hv=h-'0';
                else if (h>='a'&&h<='f') hv=10+h-'a';
                else if (h>='A'&&h<='F') hv=10+h-'A';
                else break;
                cp = (cp<<4) | (unsigned)hv; nd++; i++;
            }
            if (s[i]=='\r' && s[i+1]=='\n') i += 2;
            else if (s[i]==' ' || s[i]=='\t' || s[i]=='\n' || s[i]=='\r' || s[i]=='\f') i++;
            if (cp == 0 || cp > 0x10FFFF || (cp>=0xD800 && cp<=0xDFFF)) cp = 0xFFFD;
            /* encode UTF-8 */
            if (cp < 0x80) out[o++] = (char)cp;
            else if (cp < 0x800) { out[o++]=(char)(0xC0|(cp>>6)); out[o++]=(char)(0x80|(cp&0x3F)); }
            else if (cp < 0x10000) { out[o++]=(char)(0xE0|(cp>>12)); out[o++]=(char)(0x80|((cp>>6)&0x3F)); out[o++]=(char)(0x80|(cp&0x3F)); }
            else { out[o++]=(char)(0xF0|(cp>>18)); out[o++]=(char)(0x80|((cp>>12)&0x3F)); out[o++]=(char)(0x80|((cp>>6)&0x3F)); out[o++]=(char)(0x80|(cp&0x3F)); }
            continue;
        }
        if (s[i] == '\n' || s[i] == '\r' || s[i] == '\f') { /* invalid */ i++; continue; }
        /* escaped char */
        out[o++] = s[i++];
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
static int match_compound(const NbNode *n, const char *cmp) {
    char tag[64] = "", id[64] = "", clbuf[512] = "";
    const char *p = cmp;
    const char *ts = p;
    while (*ts) {
        if (*ts == '\\') { ts++; if (*ts) { /* hex escape? */
            int hx=0; while(hx<6 && ((*ts>='0'&&*ts<='9')||(*ts>='a'&&*ts<='f')||(*ts>='A'&&*ts<='F'))) { ts++; hx++; }
            if (hx==0) ts++;
            else if (*ts==' '||*ts=='\t'||*ts=='\n'||*ts=='\r'||*ts=='\f') ts++;
        } continue; }
        if (isalnum((unsigned char)*ts) || *ts == '-' || *ts == '_' || *ts == '*' || (unsigned char)*ts >= 0x80) { ts++; continue; }
        break;
    }
    if (ts > p) {
        char raw[128]; size_t rl = (size_t)(ts-p); if (rl>127) rl=127; memcpy(raw,p,rl); raw[rl]=0;
        nb_css_unescape(raw, tag, sizeof(tag));
        p = ts;
    }
    while (*p == '#' || *p == '.') {
        if (*p == '#') {
            p++; const char *es = p;
            while (*es) {
                if (*es == '\\') { es++; if (*es) { int hx=0; while(hx<6 && ((*es>='0'&&*es<='9')||(*es>='a'&&*es<='f')||(*es>='A'&&*es<='F'))) { es++; hx++; } if(hx==0) es++; else if(*es=='\r'&&es[1]=='\n') es+=2; else if(*es==' '||*es=='\t'||*es=='\n'||*es=='\r'||*es=='\f') es++; } continue; }
                if (*es=='#'||*es=='.'||*es=='['||*es==':'||*es==' '||*es=='\t'||*es=='>'||*es=='+'||*es=='~'||*es==',') break;
                es++;
            }
            char raw[128]; size_t rl=(size_t)(es-p); if(rl>127) rl=127; memcpy(raw,p,rl); raw[rl]=0;
            nb_css_unescape(raw, id, sizeof(id));
            p = es;
        } else {
            p++; const char *es = p;
            while (*es) {
                if (*es == '\\') { es++; if (*es) { int hx=0; while(hx<6 && ((*es>='0'&&*es<='9')||(*es>='a'&&*es<='f')||(*es>='A'&&*es<='F'))) { es++; hx++; } if(hx==0) es++; else if(*es=='\r'&&es[1]=='\n') es+=2; else if(*es==' '||*es=='\t'||*es=='\n'||*es=='\r'||*es=='\f') es++; } continue; }
                if (*es=='#'||*es=='.'||*es=='['||*es==':'||*es==' '||*es=='\t'||*es=='>'||*es=='+'||*es=='~'||*es==',') break;
                es++;
            }
            char raw[256]; size_t rl=(size_t)(es-p); if(rl>255) rl=255; memcpy(raw,p,rl); raw[rl]=0;
            char cls[256]; nb_css_unescape(raw, cls, sizeof(cls));
            if (strlen(clbuf) + strlen(cls) < 510) { if (clbuf[0]) strcat(clbuf, " "); strcat(clbuf, cls); }
            p = es;
        }
    }
    if (tag[0] && (!n->tag || strcasecmp(n->tag, tag))) return 0;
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
               *as != '^' && *as != '$' && *as != '*') as++;
        char attr[64]; size_t ac = (size_t)(as - p); if (ac > 63) ac = 63;
        memcpy(attr, p, ac); attr[ac] = 0;
        for (char *t = attr; *t; t++) *t = (char)tolower((unsigned char)*t);
        p = as;
        int op = 0;
        if (*p == '~' || *p == '^' || *p == '$' || *p == '*') {
            op = (*p == '~') ? 5 : (*p == '^') ? 3 : (*p == '$') ? 4 : 2;
            p++; if (*p == '=') p++;
        } else if (*p == '=') { op = 1; p++; }
        const char *av = nb_attr_get(n, attr);
        if (op == 0) {
            if (!nb_attr_has(n, attr)) return 0;
        } else {
            while (*p == ' ' || *p == '\t') p++;
            char q = 0;
            if (*p == '"' || *p == '\'') { q = *p; p++; }
            const char *vs = p;
            if (q) { while (*p && *p != q) p++; }
            else { while (*p && *p != ']') p++; }
            size_t vn = (size_t)(p - vs); char val[512];
            size_t vc = vn < 511 ? vn : 511; memcpy(val, vs, vc); val[vc] = 0;
            if (q && *p == q) p++;
            int ok = 0;
            switch (op) {
                case 1: ok = (strcmp(av, val) == 0); break;
                case 2: ok = (strstr(av, val) != NULL); break;
                case 3: ok = (strncmp(av, val, strlen(val)) == 0); break;
                case 4: { size_t al = strlen(av), vl = strlen(val);
                          ok = (al >= vl && strcmp(av + al - vl, val) == 0); } break;
                case 5: { const char *s = av; size_t vl = strlen(val);
                          while (*s) { while (*s == ' ' || *s == '\t') s++;
                              const char *ws = s;
                              while (*s && *s != ' ' && *s != '\t') s++;
                              if ((size_t)(s - ws) == vl && strncmp(ws, val, vl) == 0) { ok = 1; break; } } } break;
            }
            if (!ok) return 0;
        }
        while (*p == ' ' || *p == '\t') p++;
        if (*p == ']') p++; else return 0;
        while (*p == ' ' || *p == '\t') p++;
    }
    while (*p == ':') {
        p++;
        if (strncmp(p, "not(", 4) == 0) {
            p += 4;
            const char *is = p; int depth = 1;
            while (*p && depth > 0) { if (*p=='(') depth++; else if (*p==')') depth--; if (depth>0) p++; }
            char inner[256]; size_t il = (size_t)(p - is); if (il>255) il=255; memcpy(inner,is,il); inner[il]=0;
            if (*p == ')') p++;
            if (match_compound(n, inner)) return 0;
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
        } else {
            /* unsupported pseudo -> no false match */
            return 0;
        }
    }
    if (*p) return 0;   /* unsupported selector syntax -> no false match */
    return 1;
}
