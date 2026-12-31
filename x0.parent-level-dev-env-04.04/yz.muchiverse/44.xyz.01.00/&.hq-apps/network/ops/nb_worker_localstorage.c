/* nb_worker_localstorage.c - localStorage and sessionStorage (single-TU include; rewritten 2026-12-30).
 *
 * localStorage is one file PER ORIGIN, mode 0600, under $NB_STORAGE_DIR (the manager gives <house>/#.desktop/nb_private/storage; alone, ~/.config/nbjs/storage).
 * The folders it makes are 0700 and nb_private holds a .gitignore of "*": after a sign-in these files hold the account's token and must never be committed.
 * $NB_LOCALSTORAGE_FILE without $NB_STORAGE_DIR is the old single jar (tests/worker_storage_test.c). Line format as before: pct(key) TAB pct(value).
 * One origin may keep ST_QUOTA bytes of keys and values; past that setItem throws QuotaExceededError. Nothing is cut short: the old code silently cut a value
 * at 4095 bytes and dropped everything after 256 keys. sessionStorage is the same store with no file, emptied at each LOAD. */
#define ST_QUOTA (5u << 20)

typedef struct { char *k, *v; } StEnt;
typedef struct { StEnt *e; int n, cap; size_t bytes; char path[PATH_MAX]; time_t mt; off_t sz; long ns; } Store;

static Store g_ls, g_ss;

static void st_reset(Store *s) {
    for (int i = 0; i < s->n; i++) { free(s->e[i].k); free(s->e[i].v); }
    s->n = 0;
    s->bytes = 0;
}
static void ss_reset(void) { st_reset(&g_ss); }

static int st_find(const Store *s, const char *key) {
    for (int i = 0; i < s->n; i++) if (strcmp(s->e[i].k, key) == 0) return i;
    return -1;
}

/* 0 = no room (quota or memory) */
static int st_set(Store *s, const char *key, const char *val) {
    int f = st_find(s, key);
    size_t old = f >= 0 ? strlen(s->e[f].k) + strlen(s->e[f].v) : 0, add = strlen(key) + strlen(val);
    if (s->bytes - old + add > ST_QUOTA) return 0;
    char *v = strdup(val);
    if (!v) return 0;
    if (f >= 0) { free(s->e[f].v); s->e[f].v = v; }
    else {
        if (s->n == s->cap) {
            int c = s->cap ? s->cap * 2 : 32;
            StEnt *e = realloc(s->e, (size_t)c * sizeof(*e));
            if (!e) { free(v); return 0; }
            s->e = e; s->cap = c;
        }
        char *k = strdup(key);
        if (!k) { free(v); return 0; }
        s->e[s->n].k = k; s->e[s->n].v = v; s->n++;
    }
    s->bytes = s->bytes - old + add;
    return 1;
}

static void st_del(Store *s, int f) {
    s->bytes -= strlen(s->e[f].k) + strlen(s->e[f].v);
    free(s->e[f].k); free(s->e[f].v);
    memmove(s->e + f, s->e + f + 1, (size_t)(s->n - f - 1) * sizeof(*s->e));
    s->n--;
}

static int pct_is_safe(unsigned char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~';
}
static void pct_put(FILE *f, const char *in) {
    for (const unsigned char *c = (const unsigned char *)in; *c; c++)
        if (pct_is_safe(*c)) fputc(*c, f); else fprintf(f, "%%%02X", *c);
}
static int pct_hex(char h) { return (h >= '0' && h <= '9') ? h - '0' : (h >= 'a' && h <= 'f') ? h - 'a' + 10 : (h >= 'A' && h <= 'F') ? h - 'A' + 10 : -1; }
static void pct_decode(char *s) {
    char *w = s;
    for (const char *r = s; *r;) {
        if (r[0] == '%' && r[1] && r[2]) {
            int hi = pct_hex(r[1]), lo = pct_hex(r[2]);
            if (hi >= 0 && lo >= 0) { *w++ = (char)((hi << 4) | lo); r += 3; continue; }
        }
        *w++ = *r++;
    }
    *w = 0;
}

/* The file this page's localStorage lives in; "" = nowhere (reads null, writes do nothing). */
static void ls_path(char *out, size_t cap) {
    const char *dir = getenv("NB_STORAGE_DIR"), *one = getenv("NB_LOCALSTORAGE_FILE"), *home = getenv("HOME");
    char base[PATH_MAX], origin[512], name[800];
    out[0] = 0;
    if (dir && dir[0]) snprintf(base, sizeof(base), "%s", dir);
    else if (one && one[0]) { snprintf(out, cap, "%s", one); return; }
    else if (home && home[0]) snprintf(base, sizeof(base), "%s/.config/nbjs/storage", home);
    else return;
    const char *s = strstr(g_href, "://");
    if (s && (strncmp(g_href, "http://", 7) == 0 || strncmp(g_href, "https://", 8) == 0)) {
        size_t n = (size_t)(s + 3 - g_href);
        n += strcspn(g_href + n, "/?#");
        snprintf(origin, sizeof(origin), "%.*s", (int)n, g_href);
    } else snprintf(origin, sizeof(origin), "file");
    size_t o = 0;
    for (const char *c = origin; *c && o + 4 < sizeof(name); c++) {
        unsigned char u = (unsigned char)*c;
        if (u >= 'A' && u <= 'Z') u = (unsigned char)(u - 'A' + 'a');
        if (pct_is_safe(u)) name[o++] = (char)u;
        else o += (size_t)snprintf(name + o, 4, "%%%02X", u);
    }
    name[o] = 0;
    if (strlen(base) + o + 8 < cap) snprintf(out, cap, "%s/%s.tsv", base, name);
}

/* Load this origin's file, or keep what is in memory while the file is unchanged. */
static Store *ls_open(void) {
    char path[PATH_MAX];
    struct stat sb;
    ls_path(path, sizeof(path));
    int have = path[0] && stat(path, &sb) == 0;
    if (strcmp(path, g_ls.path) == 0 && have && sb.st_mtime == g_ls.mt && sb.st_mtim.tv_nsec == g_ls.ns && sb.st_size == g_ls.sz) return &g_ls;
    st_reset(&g_ls);
    snprintf(g_ls.path, sizeof(g_ls.path), "%s", path);
    g_ls.mt = have ? sb.st_mtime : 0; g_ls.ns = have ? sb.st_mtim.tv_nsec : 0; g_ls.sz = have ? sb.st_size : 0;
    char *buf = NULL;
    size_t bl = 0;
    if (!have || !read_file(path, &buf, &bl)) return &g_ls;
    for (char *p = buf; p && *p;) {
        char *nl = strchr(p, '\n');
        if (nl) *nl = 0;
        char *tab = strchr(p, '\t');
        if (tab) { *tab = 0; pct_decode(p); pct_decode(tab + 1); st_set(&g_ls, p, tab + 1); }
        p = nl ? nl + 1 : NULL;
    }
    free(buf);
    return &g_ls;
}

static void ls_save(Store *s) {
    if (!s->path[0]) return;
    char dir[PATH_MAX], tmp[PATH_MAX + 8];
    snprintf(dir, sizeof(dir), "%s", s->path);
    char *slash = strrchr(dir, '/');
    mode_t um = umask(077);
    if (slash && slash != dir) {
        *slash = 0;
        mkdir_p(dir);
        char *priv = strstr(dir, "/nb_private/");
        if (priv) {
            char ig[PATH_MAX + 32];
            snprintf(ig, sizeof(ig), "%.*s/nb_private/.gitignore", (int)(priv - dir), dir);
            if (access(ig, F_OK) != 0) { FILE *g = fopen(ig, "w"); if (g) { fputs("*\n", g); fclose(g); } }
        }
    }
    snprintf(tmp, sizeof(tmp), "%s.tmp", s->path);
    FILE *f = fopen(tmp, "wb");
    if (f) {
        for (int i = 0; i < s->n; i++) { pct_put(f, s->e[i].k); fputc('\t', f); pct_put(f, s->e[i].v); fputc('\n', f); }
        int ok = !ferror(f);
        if (fclose(f) == 0 && ok) rename(tmp, s->path);
        else unlink(tmp);
    }
    umask(um);
    struct stat sb;
    if (stat(s->path, &sb) == 0) { s->mt = sb.st_mtime; s->ns = sb.st_mtim.tv_nsec; s->sz = sb.st_size; }
}

static JSValue st_get_js(JSContext *ctx, Store *s, int argc, JSValueConst *argv) {
    const char *k = argc > 0 ? JS_ToCString(ctx, argv[0]) : NULL;
    int f = k ? st_find(s, k) : -1;
    if (k) JS_FreeCString(ctx, k);
    return f < 0 ? JS_NULL : JS_NewString(ctx, s->e[f].v);
}
/* 1 = stored; otherwise *err holds the exception to return */
static int st_set_js(JSContext *ctx, Store *s, int argc, JSValueConst *argv, JSValue *err) {
    *err = JS_UNDEFINED;
    if (argc < 2) return 0;
    const char *k = JS_ToCString(ctx, argv[0]), *v = JS_ToCString(ctx, argv[1]);
    int ok = k && v && st_set(s, k, v);
    if (k && v && !ok) {
        JSValue e = JS_NewError(ctx);
        JS_SetPropertyStr(ctx, e, "name", JS_NewString(ctx, "QuotaExceededError"));
        JS_SetPropertyStr(ctx, e, "message", JS_NewString(ctx, "storage quota exceeded"));
        *err = JS_Throw(ctx, e);
    }
    if (k) JS_FreeCString(ctx, k);
    if (v) JS_FreeCString(ctx, v);
    return ok;
}
static int st_remove_js(JSContext *ctx, Store *s, int argc, JSValueConst *argv) {
    const char *k = argc > 0 ? JS_ToCString(ctx, argv[0]) : NULL;
    int f = k ? st_find(s, k) : -1;
    if (k) JS_FreeCString(ctx, k);
    if (f >= 0) st_del(s, f);
    return f >= 0;
}
static JSValue st_key_js(JSContext *ctx, Store *s, int argc, JSValueConst *argv) {
    int i = js_arg_index(ctx, argv, argc, 0);
    return (i < 0 || i >= s->n) ? JS_NULL : JS_NewString(ctx, s->e[i].k);
}

#define ST_ARGS JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv
static JSValue nb_ls_getItem(ST_ARGS) { return st_get_js(ctx, ls_open(), argc, argv); }
static JSValue nb_ls_setItem(ST_ARGS) { JSValue err; Store *s = ls_open(); if (st_set_js(ctx, s, argc, argv, &err)) ls_save(s); return err; }
static JSValue nb_ls_removeItem(ST_ARGS) { Store *s = ls_open(); if (st_remove_js(ctx, s, argc, argv)) ls_save(s); return JS_UNDEFINED; }
static JSValue nb_ls_clear(ST_ARGS) { Store *s = ls_open(); st_reset(s); ls_save(s); return JS_UNDEFINED; }
static JSValue nb_ls_key(ST_ARGS) { return st_key_js(ctx, ls_open(), argc, argv); }
static JSValue nb_ls_length(ST_ARGS) { return JS_NewInt32(ctx, ls_open()->n); }
static JSValue nb_ss_getItem(ST_ARGS) { return st_get_js(ctx, &g_ss, argc, argv); }
static JSValue nb_ss_setItem(ST_ARGS) { JSValue err; st_set_js(ctx, &g_ss, argc, argv, &err); return err; }
static JSValue nb_ss_removeItem(ST_ARGS) { st_remove_js(ctx, &g_ss, argc, argv); return JS_UNDEFINED; }
static JSValue nb_ss_clear(ST_ARGS) { st_reset(&g_ss); return JS_UNDEFINED; }
static JSValue nb_ss_key(ST_ARGS) { return st_key_js(ctx, &g_ss, argc, argv); }
static JSValue nb_ss_length(ST_ARGS) { return JS_NewInt32(ctx, g_ss.n); }
#undef ST_ARGS
