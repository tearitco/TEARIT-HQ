/* nb_worker_selector_query.c - selector chain and query helpers (mechanical extract, single-TU include) */
/* Selector parent: a shadow-root parent hops to its host, so
 * ":host > article" matches shadow children (their tree parent is the
 * shadow root, whose host is their selector parent). */
static NbNode *nb_sel_parent(NbNode *n) {
    NbNode *p = n ? n->parent : NULL;
    if (p && p->tag && !strcmp(p->tag, "#shadow-root") && p->host) return p->host;
    return p;
}
static int match_chain(NbNode *n, char **parts, int idx) {
    if (!n) return 0;
    if (!match_compound(n, parts[idx])) return 0;
    if (idx == 0) return 1;
    const char *comb = parts[idx-1];
    if (idx >= 2 && strcmp(comb, ">") == 0) {
        NbNode *par = nb_sel_parent(n);
        if (!par) return 0;
        return match_chain(par, parts, idx - 2);
    }
    if (idx >= 2 && (strcmp(comb, "+") == 0 || strcmp(comb, "~") == 0)) {
        NbNode *par = n->parent; if (!par) return 0;
        /* find previous element siblings */
        for (NbNode *s = par->first_child; s && s != n; s = s->next_sibling) {
            if (!s->tag || s->tag[0]=='#') continue;
            /* s is a previous element sibling; check if it matches for + (immediate) or ~ (any) */
        }
        /* walk again to get in order; for + need immediate previous element sibling */
        NbNode *prev_el = NULL;
        for (NbNode *s = par->first_child; s && s != n; s = s->next_sibling) {
            if (s->tag && s->tag[0] && s->tag[0] != '#') prev_el = s;
        }
        if (strcmp(comb, "+") == 0) {
            if (prev_el && match_chain(prev_el, parts, idx - 2)) return 1;
            return 0;
        }
        /* ~ : any preceding sibling */
        for (NbNode *s = par->first_child; s && s != n; s = s->next_sibling) {
            if (!s->tag || !s->tag[0] || s->tag[0]=='#') continue;
            if (match_chain(s, parts, idx - 2)) return 1;
        }
        return 0;
    }
    /* descendant combinator: try any ancestor */
    if (strcmp(comb, ">") == 0 || strcmp(comb, "+") == 0 || strcmp(comb, "~") == 0) return 0;
    for (NbNode *p = nb_sel_parent(n); p; p = nb_sel_parent(p)) {
        if (match_chain(p, parts, idx - 1)) return 1;
    }
    return 0;
}
static int match_one_selector(NbNode *n, const char *sel) {
    char copy[512]; size_t sl = strlen(sel); if (sl > 511) sl = 511;
    memcpy(copy, sel, sl); copy[sl] = 0;
    char *parts[16]; int np = 0;
    char *p = copy;
    while (*p && np < 16) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        if (*p == '>' || *p == '+' || *p == '~') { parts[np++] = (*p=='>')?">":(*p=='+')?"+":"~"; p++; continue; }
        char *start = p;
        int bdepth = 0, pdepth = 0; char qch = 0;
        while (*p) {
            if (*p == '\\') {
                p++;
                if (*p) {
                    int ishex = (*p>='0'&&*p<='9')||(*p>='a'&&*p<='f')||(*p>='A'&&*p<='F');
                    if (ishex) {
                        int hx=0;
                        while(hx<6 && ((*p>='0'&&*p<='9')||(*p>='a'&&*p<='f')||(*p>='A'&&*p<='F'))) { p++; hx++; }
                        if (*p==' '||*p=='\t'||*p=='\n'||*p=='\r'||*p=='\f') { if (*p=='\r' && p[1]=='\n') p+=2; else p++; }
                    } else {
                        p++;
                    }
                }
                continue;
            }
            if (qch) { if (*p == qch) qch = 0; p++; continue; }
            if (*p == '"' || *p == '\'') { qch = *p; p++; continue; }
            if (*p == '[') { bdepth++; p++; continue; }
            if (*p == ']' && bdepth > 0) { bdepth--; p++; continue; }
            if (*p == '(') { pdepth++; p++; continue; }
            if (*p == ')' && pdepth > 0) { pdepth--; p++; continue; }
            if (bdepth == 0 && pdepth == 0 && (*p == ' ' || *p == '\t')) break;
            if (bdepth == 0 && pdepth == 0 && (*p == '>' || *p == '+' || *p == '~')) break;
            p++;
        }
        if (*p && (*p == ' ' || *p == '\t')) { *p++ = 0; parts[np++] = start; }
        else if (*p && (*p == '>' || *p == '+' || *p == '~')) { char comb = *p; *p++ = 0; parts[np++] = start; if (np < 16) parts[np++] = (comb=='>')?">":(comb=='+')?"+":"~"; }
        else { if (*p) { *p++ = 0; } parts[np++] = start; }
    }
    if (np == 0) return 0;
    return match_chain(n, parts, np - 1);
}
static int match_any_selector(NbNode *n, const char *sel) {
    if (!n || !sel) return 0;
    const char *p = sel;
    while (*p) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        char part[512]; size_t pi = 0; int depth = 0;
        while (*p && ( *p != ',' || depth > 0) && pi < 511) {
            if (*p == '\\') {
                const char *esc_end = nb_css_skip_escape(p);
                while (p < esc_end && pi < 511) part[pi++] = *p++;
                continue;
            }
            if (*p == '(') depth++;
            else if (*p == ')' && depth > 0) depth--;
            part[pi++] = *p++;
        }
        part[pi] = 0;
        if (*p == ',') p++;
        /* trim end */
        while (pi > 0 && (part[pi-1]==' '||part[pi-1]=='\t')) part[--pi]=0;
        if (pi > 0 && match_one_selector(n, part)) return 1;
    }
    return 0;
}
static NbNode *query_first(NbNode *n, const char *sel) {
    if (!n) return NULL;
    if (match_any_selector(n, sel)) return n;
    for (const NbNode *c = n->first_child; c; c = c->next_sibling) {
        NbNode *r = query_first((NbNode *)c, sel);
        if (r) return r;
    }
    return NULL;
}
