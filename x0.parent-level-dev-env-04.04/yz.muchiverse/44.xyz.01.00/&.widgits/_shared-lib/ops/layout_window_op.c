/* layout_window_op - compile a WINDOW declared as DATA in a layouts.pdl-style file into the markup + vars-feed skeleton the SHARED khtpm renderer already draws (2026-11-29).
 * Design: BOOK 16.game/WINDOW-LAYOUTS-AS-DATA-THE-RECURSIVE-SURFACE-DESIGN-2026-11-29.md. Zero renderer C: the output is a .xhtpm (the dialect of &.widgits/canvas-craft/canvas-craft.xhtpm), a geometry .css and a key=value feed
 * skeleton; all three are PROJECTIONS (derived, byte-for-byte regenerable, never hand-edited). The op never runs a source verb and never keeps state: a SOURCE row only NAMES the game's verb whose rows feed the list (the ledger stays the authority).
 *
 * Usage:  layout_window_op parse   <layout.pdl>                      check the whole file, print the outline (one line per row, depth-indented), exit 0 or the refusal code
 *         layout_window_op compile <layout.pdl> <window> <outdir>    write <outdir>/<window>.xhtpm, <window>.css, <window>_ui.txt (temp + rename); on ANY refusal NOTHING is written
 *         layout_window_op verify  <layout.pdl> <window> <outdir>    recompile in memory and compare the three files byte for byte: 0 identical, 9 differs or missing
 *         layout_window_op shape   <file.xhtpm>                      canonical outline of a markup file (tag, id, repeat count/bind, vars, module src; comments, classes, labels ignored): compare a hand-written and a generated window
 * Rows (`|` separated, `#` comments, fields trimmed; `-` = empty):
 *   RULE    | max_depth | N                                                             how deep EMBED may nest (default 3; the root window is depth 0)
 *   SOURCE  | id | command | bind | fields | count_key                                  the data source: the game's verb (a command string, never run here) returns rows; bind = the repeat name, count_key = the feed key holding the row count
 *   WINDOW  | id | title | class | size WxH | vars | module | key | modes                key/modes as in BAR rows (ui_mode_op); vars default <id>_ui.txt
 *   COLUMN  | window | id | width | source | tag | class                               width = 220px or grow=2; tag = sidebar|panel; source (or -) must exist
 *   LIST    | window.column | source | label | action | scroll yes/no | class | empty_id | empty_label | empty_show | empty_class       repeat over the source rows; action - = plain <text>
 *   TEXT    | window.column | id | label | show | class
 *   BUTTON  | window.column | id | label | show | action | class
 *   EMBED   | window.column | other_window                                             the column's content is another window's columns (the recursion)
 * Exit: 0 ok | 2 usage or unreadable file | 3 unknown row or wrong field count | 4 unknown window or column | 5 missing source | 6 cycle | 7 deeper than RULE max_depth | 8 duplicate id or bad width/tag/size | 9 verify differs
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -Wno-misleading-indentation -Wno-format-truncation -O2 -o ops/+x/layout_window_op.+x ops/layout_window_op.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdarg.h>

#define MAXR 512
#define MAXF 12
#define FLEN 400
typedef struct { char v[12]; int nf; char f[MAXF][FLEN]; int line; } Row;
static Row R[MAXR]; static int nr; static const char *FILEBASE = "";
typedef struct { char *p; size_t n, cap; } Buf;
static void bp(Buf *b, const char *fmt, ...) { va_list a; va_start(a, fmt); char t[2048]; int l = vsnprintf(t, sizeof t, fmt, a); va_end(a); if (l < 0) return; if ((size_t)l >= sizeof t) l = sizeof t - 1;
    if (b->n + l + 1 > b->cap) { b->cap = (b->n + l + 1) * 2; b->p = realloc(b->p, b->cap); } memcpy(b->p + b->n, t, l); b->n += l; b->p[b->n] = 0; }
static int die(int code, const char *fmt, ...) { va_list a; va_start(a, fmt); fprintf(stderr, "layout_window_op: "); vfprintf(stderr, fmt, a); fprintf(stderr, "\n"); va_end(a); return code; }
static char *trim(char *s) { while (*s == ' ' || *s == '\t') s++; char *e = s + strlen(s); while (e > s && strchr(" \t\r\n", e[-1])) *--e = 0; return s; }
static int is_none(const char *s) { return !*s || !strcmp(s, "-"); }


/* ---- reading: every row is checked for its verb and field count (exit 3) */
static int load(const char *path) {
    FILE *f = fopen(path, "r"); if (!f) return die(2, "cannot read %s", path);
    static const struct { const char *v; int min, max; } K[] = {{"RULE", 3, 3}, {"SOURCE", 6, 6}, {"WINDOW", 9, 9}, {"COLUMN", 7, 7}, {"LIST", 11, 11}, {"TEXT", 6, 6}, {"BUTTON", 7, 7}, {"EMBED", 3, 3}};
    char ln[2048]; int line = 0;
    while (fgets(ln, sizeof ln, f)) { line++; char *s = trim(ln); if (!*s || *s == '#') continue;
        Row *r = &R[nr]; if (nr >= MAXR) { fclose(f); return die(2, "more than %d rows", MAXR); } memset(r, 0, sizeof *r); r->line = line;
        char *p = s; int n = 0; char *fld[MAXF + 1]; fld[n++] = p; for (; *p; p++) if (*p == '|') { if (n > MAXF) { fclose(f); return die(3, "line %d: more than %d fields", line, MAXF); } *p = 0; fld[n++] = p + 1; }
        for (int i = 0; i < n; i++) { char *t = trim(fld[i]); snprintf(r->f[i], FLEN, "%s", t); } r->nf = n;
        { size_t vl = strlen(r->f[0]); if (vl > 11) vl = 11; memcpy(r->v, r->f[0], vl); r->v[vl] = 0; } int ok = 0;
        for (unsigned k = 0; k < sizeof K / sizeof K[0]; k++) if (!strcmp(K[k].v, r->v)) { ok = 1; if (n < K[k].min || n > K[k].max) { fclose(f); return die(3, "line %d: %s needs %d fields, has %d", line, r->v, K[k].min, n); } }
        if (!ok) { fclose(f); return die(3, "line %d: unknown row verb '%s'", line, r->v); }
        nr++; }
    fclose(f); return 0;
}
static int is_verb(const Row *r, const char *v) { return !strcmp(r->v, v); }
static int find_window(const char *id) { for (int i = 0; i < nr; i++) if (is_verb(&R[i], "WINDOW") && !strcmp(R[i].f[1], id)) return i; return -1; }
static int find_source(const char *id) { for (int i = 0; i < nr; i++) if (is_verb(&R[i], "SOURCE") && !strcmp(R[i].f[1], id)) return i; return -1; }
static int find_column(const char *win, const char *col) { for (int i = 0; i < nr; i++) if (is_verb(&R[i], "COLUMN") && !strcmp(R[i].f[1], win) && !strcmp(R[i].f[2], col)) return i; return -1; }
static int split_ref(const char *ref, char *win, char *col) { const char *d = strchr(ref, '.'); if (!d) return 0; snprintf(win, 64, "%.*s", (int)(d - ref), ref); snprintf(col, 64, "%s", d + 1); return 1; }
static int max_depth_rule(void) { for (int i = 0; i < nr; i++) if (is_verb(&R[i], "RULE") && !strcmp(R[i].f[1], "max_depth")) return atoi(R[i].f[2]); return 3; }
static int width_ok(const char *w) { if (!strncmp(w, "grow=", 5)) { return w[5] >= '1' && w[5] <= '9' && !w[6]; } size_t l = strlen(w); if (l < 3 || strcmp(w + l - 2, "px")) return 0; for (size_t i = 0; i + 2 < l; i++) if (w[i] < '0' || w[i] > '9') return 0; return 1; }

/* ---- the whole-file checks: ids, columns, sources, then cycle (6) and depth (7) */
static int state_[MAXR];   /* DFS colour per row index of a WINDOW: 0 new, 1 on stack, 2 done */
static int depth_[MAXR];
static int walk(int wi, const char *from) {
    state_[wi] = 1; int d = 0;
    for (int i = 0; i < nr; i++) if (is_verb(&R[i], "EMBED")) { char w[64], c[64]; split_ref(R[i].f[1], w, c); if (strcmp(w, R[wi].f[1])) continue;
        int t = find_window(R[i].f[2]); if (state_[t] == 1) return die(6, "cycle: window %s embeds %s which is already open (path through %s)", R[wi].f[1], R[t].f[1], from);
        if (state_[t] == 0) { int rc = walk(t, R[wi].f[1]); if (rc) return rc; } if (depth_[t] + 1 > d) d = depth_[t] + 1; }
    depth_[wi] = d; state_[wi] = 2; return 0;
}
static int check(void) {
    int nwin = 0;
    for (int i = 0; i < nr; i++) { Row *r = &R[i];
        if (is_verb(r, "WINDOW")) { nwin++; if (is_none(r->f[1])) return die(8, "line %d: WINDOW without an id", r->line); for (int j = 0; j < i; j++) if (is_verb(&R[j], "WINDOW") && !strcmp(R[j].f[1], r->f[1])) return die(8, "line %d: duplicate window id %s", r->line, r->f[1]);
            int w, h; char x; if (!is_none(r->f[4]) && sscanf(r->f[4], "%d%c%d", &w, &x, &h) != 3) return die(8, "line %d: size '%s' is not WxH", r->line, r->f[4]); }
        if (is_verb(r, "SOURCE")) for (int j = 0; j < i; j++) if (is_verb(&R[j], "SOURCE") && !strcmp(R[j].f[1], r->f[1])) return die(8, "line %d: duplicate source id %s", r->line, r->f[1]); }
    if (!nwin) return die(4, "no WINDOW row");
    for (int i = 0; i < nr; i++) { Row *r = &R[i]; char w[64], c[64];
        if (is_verb(r, "COLUMN")) { if (find_window(r->f[1]) < 0) return die(4, "line %d: COLUMN of unknown window '%s'", r->line, r->f[1]);
            for (int j = 0; j < i; j++) if (is_verb(&R[j], "COLUMN") && !strcmp(R[j].f[1], r->f[1]) && !strcmp(R[j].f[2], r->f[2])) return die(8, "line %d: duplicate column %s.%s", r->line, r->f[1], r->f[2]);
            if (!width_ok(r->f[3])) return die(8, "line %d: width '%s' is not Npx or grow=N", r->line, r->f[3]);
            if (strcmp(r->f[5], "sidebar") && strcmp(r->f[5], "panel")) return die(8, "line %d: column tag '%s' is not sidebar or panel", r->line, r->f[5]);
            if (!is_none(r->f[4]) && find_source(r->f[4]) < 0) return die(5, "line %d: column %s.%s names source '%s' which no SOURCE row declares", r->line, r->f[1], r->f[2], r->f[4]); }
        if (is_verb(r, "LIST") || is_verb(r, "TEXT") || is_verb(r, "BUTTON") || is_verb(r, "EMBED")) {
            if (!split_ref(r->f[1], w, c) || find_column(w, c) < 0) return die(4, "line %d: %s refers to unknown column '%s' (write window.column)", r->line, r->v, r->f[1]); }
        if (is_verb(r, "LIST") && find_source(r->f[2]) < 0) return die(5, "line %d: LIST in %s names source '%s' which no SOURCE row declares", r->line, r->f[1], r->f[2]);
        if (is_verb(r, "EMBED") && find_window(r->f[2]) < 0) return die(4, "line %d: EMBED of unknown window '%s'", r->line, r->f[2]); }
    memset(state_, 0, sizeof state_); memset(depth_, 0, sizeof depth_);
    for (int i = 0; i < nr; i++) if (is_verb(&R[i], "WINDOW") && state_[i] == 0) { int rc = walk(i, R[i].f[1]); if (rc) return rc; }
    int md = max_depth_rule();
    for (int i = 0; i < nr; i++) if (is_verb(&R[i], "WINDOW") && depth_[i] > md) return die(7, "window %s nests %d levels, RULE max_depth is %d", R[i].f[1], depth_[i], md);
    return 0;
}

/* ---- emission */
typedef struct { char k[128][64]; int n; } Keys;
static void key_add(Keys *K, const char *k) { if (!*k || K->n >= 128) return; for (int i = 0; i < K->n; i++) if (!strcmp(K->k[i], k)) return; snprintf(K->k[K->n++], 64, "%s", k); }
static void scan_keys(Keys *K, const char *s) { for (const char *p = s; (p = strstr(p, "${")); ) { p += 2; const char *e = strchr(p, '}'); if (!e) break; char k[64]; snprintf(k, sizeof k, "%.*s", (int)(e - p), p);
        if (!strchr(k, '.') && !strchr(k, '#') && strcmp(k, "PKG") && strcmp(k, "HOUSE") && strcmp(k, "APP")) key_add(K, k); p = e; } }
static const char *opt(const char *s) { return is_none(s) ? NULL : s; }
static void attr(Buf *b, const char *name, const char *v) { if (opt(v)) bp(b, " %s=\"%s\"", name, v); }
static void ind(Buf *b, int n) { for (int i = 0; i < n; i++) bp(b, "  "); }

static void emit_cols(int wi, const char *pfx, int lvl, Buf *m, Keys *K) {
    const char *win = R[wi].f[1];
    for (int c = 0; c < nr; c++) { Row *col = &R[c]; if (!is_verb(col, "COLUMN") || strcmp(col->f[1], win)) continue;
        ind(m, lvl); bp(m, "<%s id=\"%s%s\" class=\"%s%slw-%s-%s\">\n", col->f[5], pfx, col->f[2], opt(col->f[6]) ? col->f[6] : "", opt(col->f[6]) ? " " : "", win, col->f[2]);
        for (int i = 0; i < nr; i++) { Row *r = &R[i]; char w[64], cn[64]; if (!(is_verb(r, "LIST") || is_verb(r, "TEXT") || is_verb(r, "BUTTON") || is_verb(r, "EMBED"))) continue;
            split_ref(r->f[1], w, cn); if (strcmp(w, win) || strcmp(cn, col->f[2])) continue;
            if (is_verb(r, "TEXT")) { ind(m, lvl + 1); bp(m, "<text id=\"%s%s\"", pfx, r->f[2]); attr(m, "class", r->f[5]); attr(m, "label", r->f[3]); attr(m, "show", r->f[4]); bp(m, "/>\n"); scan_keys(K, r->f[3]); scan_keys(K, r->f[4]); }
            if (is_verb(r, "BUTTON")) { ind(m, lvl + 1); bp(m, "<item id=\"%s%s\"", pfx, r->f[2]); attr(m, "class", r->f[6]); attr(m, "label", r->f[3]); attr(m, "show", r->f[4]); attr(m, "action", r->f[5]); bp(m, "/>\n"); scan_keys(K, r->f[3]); scan_keys(K, r->f[4]); }
            if (is_verb(r, "EMBED")) { int t = find_window(r->f[2]); char np[200]; snprintf(np, sizeof np, "%s%s-", pfx, col->f[2]); ind(m, lvl + 1); bp(m, "<panel id=\"%s%s\" class=\"lw-cols\">\n", pfx, r->f[2]); emit_cols(t, np, lvl + 2, m, K); ind(m, lvl + 1); bp(m, "</panel>\n"); }
            if (is_verb(r, "LIST")) { int s = find_source(r->f[2]); const char *bind = R[s].f[3], *cnt = R[s].f[5]; int scroll = !strcmp(r->f[5], "yes"); int l2 = lvl + 1;
                if (scroll) { ind(m, l2); bp(m, "<scrolllist class=\"from-top\">\n"); l2++; }
                ind(m, l2); bp(m, "<repeat count=\"${%s}\" bind=\"%s\">\n", cnt, bind); key_add(K, cnt);
                ind(m, l2 + 1); if (opt(r->f[4])) { bp(m, "<item id=\"%s${%s.#}\"", bind, bind); attr(m, "class", r->f[6]); attr(m, "label", r->f[3]); attr(m, "action", r->f[4]); bp(m, "/>\n"); }
                else { bp(m, "<text id=\"%s${%s.#}\"", bind, bind); attr(m, "class", r->f[6]); attr(m, "label", r->f[3]); bp(m, "/>\n"); }
                ind(m, l2); bp(m, "</repeat>\n");
                if (opt(r->f[7])) { ind(m, l2); bp(m, "<text id=\"%s\"", r->f[7]); attr(m, "class", r->f[10]); attr(m, "label", r->f[8]); attr(m, "show", r->f[9]); bp(m, "/>\n"); scan_keys(K, r->f[9]); }
                if (scroll) { ind(m, l2 - 1); bp(m, "</scrolllist>\n"); } } }
        ind(m, lvl); bp(m, "</%s>\n", col->f[5]); }
}
static void css_for(int wi, Buf *c, int *seen) {
    if (seen[wi]) return; seen[wi] = 1; const char *win = R[wi].f[1];
    for (int i = 0; i < nr; i++) { Row *r = &R[i];
        if (is_verb(r, "COLUMN") && !strcmp(r->f[1], win)) { if (!strncmp(r->f[3], "grow=", 5)) bp(c, ".lw-%s-%s {\n    flex-grow: %s;\n}\n\n", win, r->f[2], r->f[3] + 5); else bp(c, ".lw-%s-%s {\n    width: %s;\n}\n\n", win, r->f[2], r->f[3]); }
        if (is_verb(r, "EMBED")) { char w[64], cn[64]; split_ref(r->f[1], w, cn); if (!strcmp(w, win)) css_for(find_window(r->f[2]), c, seen); } }
}
static void render(const char *win, Buf *m, Buf *c, Buf *u) {
    int wi = find_window(win); Row *w = &R[wi]; Keys K; K.n = 0; int seen[MAXR]; memset(seen, 0, sizeof seen);
    char vars[160]; if (is_none(w->f[5])) snprintf(vars, sizeof vars, "%s_ui.txt", win); else snprintf(vars, sizeof vars, "%s", w->f[5]);
    bp(m, "<!-- %s.xhtpm - GENERATED by layout_window_op compile from %s (WINDOW %s). A PROJECTION: regenerate with the op, never hand-edit. Design: BOOK 16.game/WINDOW-LAYOUTS-AS-DATA-THE-RECURSIVE-SURFACE-DESIGN-2026-11-29.md -->\n", win, FILEBASE, win);
    bp(m, "<window label=\"%s\" class=\"%s\" vars=\"%s\">\n", w->f[2], opt(w->f[3]) ? w->f[3] : "database-window", vars);
    if (opt(w->f[6])) bp(m, "  <module src=\"%s\"/>\n", w->f[6]);
    bp(m, "  <page name=\"main\" class=\"lw-cols\">\n"); emit_cols(wi, "", 2, m, &K); bp(m, "  </page>\n</window>\n");
    bp(c, "/* %s.css - GENERATED by layout_window_op compile from %s: geometry only (the style classes are the window's own css). A PROJECTION. */\n", win, FILEBASE);
    if (opt(w->f[4])) { int a, b; char x; sscanf(w->f[4], "%d%c%d", &a, &x, &b); bp(c, "window {\n    width: %dpx;\n    height: %dpx;\n}\n\n", a, b); }
    bp(c, ".lw-cols {\n    display: flex;\n    flex-direction: row;\n}\n\n"); css_for(wi, c, seen);
    if (opt(w->f[7])) key_add(&K, w->f[7]);
    for (int i = 0; i < K.n; i++) bp(u, "%s=%s\n", K.k[i], (strlen(K.k[i]) > 0 && !strncmp(K.k[i], "n_", 2)) ? "0" : "");
}
static int slurp(const char *p, Buf *b) { FILE *f = fopen(p, "r"); if (!f) return 0; char t[4096]; size_t n; while ((n = fread(t, 1, sizeof t, f)) > 0) { if (b->n + n + 1 > b->cap) { b->cap = (b->n + n + 1) * 2; b->p = realloc(b->p, b->cap); } memcpy(b->p + b->n, t, n); b->n += n; b->p[b->n] = 0; } fclose(f); return 1; }
static int put(const char *dir, const char *name, Buf *b) { char t[1100], d[1024]; snprintf(d, sizeof d, "%s/%s", dir, name); snprintf(t, sizeof t, "%s.tmp%d", d, (int)getpid()); FILE *f = fopen(t, "w"); if (!f) return 0; fwrite(b->p ? b->p : "", 1, b->n, f); fclose(f); return rename(t, d) == 0; }

/* ---- shape: a canonical outline of a markup file */
static int shape(const char *path) {
    Buf in = {0}; if (!slurp(path, &in)) return die(2, "cannot read %s", path); const char *p = in.p; int depth = 0;
    static const char *T[] = {"window", "page", "sidebar", "panel", "scrolllist", "repeat", "item", "text", "module", "tabbar", "row"};
    while (p && (p = strchr(p, '<'))) {
        if (!strncmp(p, "<!--", 4)) { const char *e = strstr(p, "-->"); if (!e) break; p = e + 3; continue; }
        const char *e = p; int q = 0; while (*e && (q || *e != '>')) { if (*e == '"') q = !q; e++; } if (!*e) break;
        char tag[256]; snprintf(tag, sizeof tag, "%.*s", (int)(e - p - 1), p + 1); int closing = tag[0] == '/'; int selfc = e[-1] == '/'; p = e + 1;
        char nm[32]; int k = 0; for (const char *t = tag + closing; *t && !strchr(" \t\n/", *t) && k < 31; t++) nm[k++] = *t; nm[k] = 0;
        if (closing) { if (depth > 0) depth--; continue; }
        int known = 0; for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) if (!strcmp(T[i], nm)) known = 1;
        if (known) { for (int i = 0; i < depth; i++) printf("  "); printf("%s", nm);
            static const char *A[] = {"id", "count", "bind", "vars", "src", "name"};
            for (unsigned a = 0; a < sizeof A / sizeof A[0]; a++) { char key[24]; snprintf(key, sizeof key, " %s=\"", A[a]); const char *h = strstr(tag, key); if (h) { h += strlen(key); const char *q2 = strchr(h, '"'); if (q2) printf(" %s=%.*s", A[a], (int)(q2 - h), h); } }
            printf("\n"); }
        if (!selfc) depth++; }
    free(in.p); return 0;
}

int main(int argc, char **argv) {
    if (argc >= 3 && !strcmp(argv[1], "shape")) return shape(argv[2]);
    int verb = argc >= 3 ? (!strcmp(argv[1], "parse") ? 1 : !strcmp(argv[1], "compile") ? 2 : !strcmp(argv[1], "verify") ? 3 : 0) : 0;
    if (!verb || (verb == 1 && argc != 3) || (verb > 1 && argc != 5)) return die(2, "usage: layout_window_op parse <layout> | compile|verify <layout> <window> <outdir> | shape <xhtpm>");
    int rc = load(argv[2]); if (rc) return rc;
    const char *b = strrchr(argv[2], '/'); FILEBASE = b ? b + 1 : argv[2];
    rc = check(); if (rc) return rc;
    if (verb == 1) { for (int i = 0; i < nr; i++) { Row *r = &R[i]; if (is_verb(r, "WINDOW")) printf("WINDOW %s depth=%d\n", r->f[1], depth_[i]); else if (is_verb(r, "COLUMN")) printf("  COLUMN %s.%s %s %s\n", r->f[1], r->f[2], r->f[3], r->f[5]);
            else if (is_verb(r, "LIST")) printf("    LIST %s <- %s\n", r->f[1], r->f[2]); else if (is_verb(r, "TEXT") || is_verb(r, "BUTTON")) printf("    %s %s %s\n", r->v, r->f[1], r->f[2]); else if (is_verb(r, "EMBED")) printf("    EMBED %s -> %s\n", r->f[1], r->f[2]); } return 0; }
    if (find_window(argv[3]) < 0) return die(4, "no WINDOW '%s' in %s", argv[3], argv[2]);
    Buf m = {0}, c = {0}, u = {0}; render(argv[3], &m, &c, &u); char n1[200], n2[200], n3[200];
    snprintf(n1, sizeof n1, "%s.xhtpm", argv[3]); snprintf(n2, sizeof n2, "%s.css", argv[3]); snprintf(n3, sizeof n3, "%s_ui.txt", argv[3]);
    if (verb == 2) { if (!put(argv[4], n1, &m) || !put(argv[4], n2, &c) || !put(argv[4], n3, &u)) return die(2, "cannot write into %s", argv[4]); printf("compiled %s: %zu + %zu + %zu bytes\n", argv[3], m.n, c.n, u.n); return 0; }
    Buf *O[3] = {&m, &c, &u}; const char *N[3] = {n1, n2, n3}; int bad = 0;
    for (int i = 0; i < 3; i++) { char pth[1024]; snprintf(pth, sizeof pth, "%s/%s", argv[4], N[i]); Buf g = {0}; if (!slurp(pth, &g) || g.n != O[i]->n || memcmp(g.p, O[i]->p, g.n)) { printf("DIFFERS %s\n", N[i]); bad = 1; } free(g.p); }
    if (bad) return 9; printf("identical\n"); return 0;
}
