/* nb_worker_cookie_load_file.c - cookie file load helper (mechanical extract, single-TU include) */
static int cookie_load_file(CookieEnt *ents, int maxn) {
    char *buf = NULL;
    size_t bl = 0;
    if (!read_file(g_cookie_path, &buf, &bl)) return 0;
    int n = 0;
    char *p = buf;
    while (p && *p && n < maxn) {
        char *nl = strchr(p, '\n');
        if (nl) { *nl = 0; }
        if (cookie_parse_line(p, &ents[n])) n++;
        p = nl ? nl + 1 : NULL;
    }
    free(buf);
    return n;
}
/* Netscape-format cookie line (the manager's curl jar): fields are
 * domain, subdomainsFlag, path, secure, expires, name, value - with an
 * optional "#HttpOnly_" prefix on the domain. Detected by tab count
 * (>=6) or the HttpOnly prefix; worker-format lines fall through. */
static int cookie_parse_line_any(char *line, CookieEnt *e) {
    char *p = line;
    int httponly_prefix = 0;
    if (!strncmp(p, "#HttpOnly_", 10)) { p += 10; httponly_prefix = 1; }
    else if (p[0] == '#') return 0;
    int tabs = 0;
    for (char *q = p; *q; q++) if (*q == '\t') tabs++;
    if (!httponly_prefix && tabs < 6) return cookie_parse_line(line, e);
    memset(e, 0, sizeof(*e));
    char *f[7]; int nf = 0; char *q = p;
    while (nf < 7 && *q) {
        f[nf] = q;
        char *t = strchr(q, '\t');
        if (t) { *t = 0; q = t + 1; } else q += strlen(q);
        nf++;
    }
    if (nf < 7) return 0;
    snprintf(e->host, sizeof(e->host), "%s", f[0]);
    snprintf(e->path, sizeof(e->path), "%s", f[2]);
    snprintf(e->name, sizeof(e->name), "%s", f[5]);
    snprintf(e->value, sizeof(e->value), "%s", f[6]);
    e->expires = (time_t)atol(f[4]);
    e->secure = (f[3][0] == 'T' || f[3][0] == 't') ? 1 : 0;
    return 1;
}
static void cookie_load_path_into(const char *path, CookieEnt *ents, int *pn, int maxn, int dedupe) {
    if (!path || !path[0]) return;
    char *buf = NULL;
    size_t bl = 0;
    if (!read_file(path, &buf, &bl)) return;
    char *p = buf;
    while (p && *p && *pn < maxn) {
        char *nl = strchr(p, '\n');
        if (nl) { *nl = 0; }
        CookieEnt tmp;
        if (cookie_parse_line_any(p, &tmp)) {
            int dup = 0;
            if (dedupe) {
                for (int i = 0; i < *pn; i++)
                    if (!strcmp(ents[i].host, tmp.host) && !strcmp(ents[i].path, tmp.path) &&
                        !strcmp(ents[i].name, tmp.name)) { dup = 1; break; }
            }
            if (!dup) ents[(*pn)++] = tmp;
        }
        p = nl ? nl + 1 : NULL;
    }
    free(buf);
}
/* Merged load for network sends: the worker jar first (wins on
 * conflict), then the manager's curl jar ($NB_CURL_COOKIES_FILE) -
 * page-fetch cookies land there and in-flight RPCs need them
 * (measured: accounts.google.com batchexecute 400s without the
 * manager jar's __Host-GAPS session cookie, 2026-12-13). Read-only
 * merge: saving still writes only the worker jar. */
static int cookie_load_merged(CookieEnt *ents, int maxn) {
    int n = 0;
    cookie_load_path_into(g_cookie_path, ents, &n, maxn, 0);
    const char *mj = getenv("NB_CURL_COOKIES_FILE");
    if (mj && mj[0] && strcmp(mj, g_cookie_path) != 0)
        cookie_load_path_into(mj, ents, &n, maxn, 1);
    return n;
}
