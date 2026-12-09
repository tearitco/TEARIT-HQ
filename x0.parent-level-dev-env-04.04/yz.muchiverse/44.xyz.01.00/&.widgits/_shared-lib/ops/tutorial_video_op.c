/* tutorial_video_op.c - P0 of the tutorial video pipeline (D219, design: TUTORIAL-HARNESS-... section 18, owner decisions 18.10).
 * A lesson ships a RECIPE, not a film. This op only READS and VALIDATES the recipe data and computes the cache key; it writes NOTHING and starts nothing.
 *
 *   tutorial_video_op <house> check <book>            validate every VIDEO / SERIES row of @.apps/<book>/tutorials.pdl against the lessons and lines files
 *   tutorial_video_op <house> key   <book> <video-id> print the cache key (16 hex digits) = FNV-1a 64 over the lesson file, the lines file and the VIDEO row
 *   tutorial_video_op <house> dest  <book> <video-id> [--out <dir>] [--date YYYY-MM-DD]
 *                                                     print the folder the finished film is COPIED to; the --out argument (a window field or a command line) wins over the VIDEO row; `none` for out = -
 *
 * Data (all in @.apps/<book>/, paths relative to the book folder, no `..`, no leading `/`):
 *   tutorials.pdl:  TUTORIAL | id | page | label | lesson file            (existing rows, read only here)
 *                   VIDEO    | id | lesson id | lines file | face | est_seconds | out     out = `-` (render host cache only), `XO` (the owner's XO folder of the day: $TUTORIAL_XO_ROOT or /home/no/Desktop/github/work/XO, then <20+month>.<Mon>/<mon>-<day>) or ANY absolute folder the user designates (no `..`)
 *                   SERIES   | id | title | lesson ids, comma separated    every lesson id of a series must have a VIDEO row
 *   lines file:     LINE | step number | english | japanese               exactly one LINE per STEP of the lesson, both languages non-empty and different
 *   lesson file:    STEP | n | heading | text | command                     (the lesson grammar of harness_menu_op, verb tutorials)
 *
 * Exit: 0 ok (prints `ok videos=<n> series=<n> steps=<n>`), 2 usage / unsafe word, 3 a needed file is missing, 4 validation problems (each printed as `problem: ...`).
 * The pipeline stages after this (film, narrate, assemble, deliver) are NOT built; this op is the data gate they will call first.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o ops/+x/tutorial_video_op.+x ops/tutorial_video_op.c */
#define _POSIX_C_SOURCE 200809L
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define LN 4096
#define MAXV 64
#define MAXS 16
#define MAXT 64
#define MAXP 64
#define NF 8

static int g_problems;
static void problem(const char *fmt, const char *a, const char *b) {
    printf("problem: "); printf(fmt, a, b); printf("\n"); g_problems++;
}

/* split a line on '|' into at most NF trimmed fields (in place); returns the field count */
static int split(char *s, char **f) {
    int n = 0; size_t l = strlen(s);
    while (l && (s[l - 1] == '\n' || s[l - 1] == '\r')) s[--l] = 0;
    char *p = s;
    while (n < NF) {
        char *q = strchr(p, '|'); if (q) *q = 0;
        while (*p == ' ' || *p == '\t') p++;
        size_t k = strlen(p); while (k && (p[k - 1] == ' ' || p[k - 1] == '\t')) p[--k] = 0;
        f[n++] = p;
        if (!q) break;
        p = q + 1;
    }
    return n;
}
static int word_ok(const char *s) {
    if (!*s) return 0;
    for (; *s; s++) if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == '_' || *s == '-')) return 0;
    return 1;
}
static int rel_ok(const char *s) { return *s && *s != '/' && !strstr(s, "..") && !strchr(s, '\n'); }

/* out: `-`, `XO`, or an absolute folder the user designates (no `..`, no newline) */
static int out_ok(const char *s) { return !strcmp(s, "-") || !strcmp(s, "XO") || (s[0] == '/' && !strstr(s, "..") && !strchr(s, '\n') && strlen(s) < PATH_MAX - 64); }
typedef struct { char id[64], file[PATH_MAX]; } Tut;
/* face: `random` (a new random Monster or Evil face per film, presentations doc 3c) or `Sheet:col:row` (a fixed cell: sheet is a word, col 0-3, row 0-1) */
static int face_ok(const char *s) {
    if (!strcmp(s, "random")) return 1;
    const char *c = strchr(s, ':'); if (!c || c == s) return 0;
    for (const char *p = s; p < c; p++) if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '_' || *p == '-')) return 0;
    return c[1] >= '0' && c[1] <= '3' && c[2] == ':' && c[3] >= '0' && c[3] <= '1' && !c[4];
}
typedef struct { char id[64], lesson[64], lines[PATH_MAX], out[PATH_MAX], face[64], cmdlabel[16], row[LN]; } Vid;
typedef struct { char id[64], ids[LN]; } Ser;

static Tut tut[MAXT]; static int nt;
static Vid vid[MAXV]; static int nv;
static Ser ser[MAXS]; static int ns;

static int load_book(const char *house, const char *book, char *bdir, size_t bn) {
    snprintf(bdir, bn, "%s/@.apps/%s", house, book);
    /* the recipe rows are read from tutorials.pdl (the "?" menu file) AND from videos.pdl, which only this op reads: a book whose "?" menu must not change (rmmc shows the office lessons) keeps its
     * TUTORIAL / VIDEO / SERIES rows in videos.pdl. At least one of the two files must exist. */
    static char ln[LN]; char *f[NF]; int opened = 0;
    for (int pass = 0; pass < 2; pass++) {
    char p[PATH_MAX * 2 + 32]; snprintf(p, sizeof p, "%s/%s", bdir, pass ? "videos.pdl" : "tutorials.pdl");
    FILE *fp = fopen(p, "r"); if (!fp) continue;
    opened++;
    while (fgets(ln, sizeof ln, fp)) {
        if (ln[0] == '#') continue;
        static char raw[LN]; snprintf(raw, sizeof raw, "%s", ln); { size_t l = strlen(raw); while (l && (raw[l - 1] == '\n' || raw[l - 1] == '\r')) raw[--l] = 0; }
        int n = split(ln, f);
        if (!strcmp(f[0], "TUTORIAL") && n >= 5 && nt < MAXT) { snprintf(tut[nt].id, 64, "%s", f[1]); snprintf(tut[nt].file, PATH_MAX, "%s", f[4]); nt++; }
        else if (!strcmp(f[0], "VIDEO") && nv < MAXV) {
            Vid *v = &vid[nv++]; memset(v, 0, sizeof *v);
            if (n < 7) { problem("VIDEO row %s has %s fields (need 7: VIDEO|id|lesson|lines|face|est_seconds|out)", n > 1 ? f[1] : "?", n < 2 ? "too few" : "too few"); snprintf(v->id, 64, "%s", n > 1 ? f[1] : "?"); v->lesson[0] = 0; continue; }
            snprintf(v->id, 64, "%s", f[1]); snprintf(v->lesson, 64, "%s", f[2]); snprintf(v->lines, PATH_MAX, "%s", f[3]); snprintf(v->out, PATH_MAX, "%s", f[6]); snprintf(v->row, LN, "%s", raw);
            snprintf(v->face, sizeof v->face, "%s", f[4]);
            snprintf(v->cmdlabel, sizeof v->cmdlabel, "%.15s", (n >= 8 && f[7][0]) ? f[7] : "$");   /* optional 8th column: what a STEP command is called on a slide (`$` for a shell command, `key:` for a key press) */
            if (!face_ok(f[4])) problem("VIDEO %s: face must be random or Sheet:col:row (col 0-3, row 0-1), got %s", f[1], f[4]);
            int est = atoi(f[5]); if (est <= 0) problem("VIDEO %s: est_seconds is not a positive number (%s)", f[1], f[5]);
            if (!out_ok(f[6])) problem("VIDEO %s: out must be -, XO or an absolute folder without .., got %s", f[1], f[6]);
            if (!word_ok(f[1])) problem("VIDEO id %s is not a plain word%s", f[1], "");
        }
        else if (!strcmp(f[0], "SERIES") && n >= 4 && ns < MAXS) { snprintf(ser[ns].id, 64, "%s", f[1]); snprintf(ser[ns].ids, LN, "%s", f[3]); ns++; }
    }
    fclose(fp);
    }
    if (!opened) { fprintf(stderr, "tutorial_video_op: no tutorials.pdl or videos.pdl in %s\n", bdir); return 3; }
    return 0;
}

static const char *lesson_file(const char *id) { for (int i = 0; i < nt; i++) if (!strcmp(tut[i].id, id)) return tut[i].file; return NULL; }

/* the STEP numbers of a lesson file; returns the count or -1 when unreadable */
static int read_steps(const char *bdir, const char *rel, char steps[][16], int max) {
    char p[PATH_MAX * 2]; snprintf(p, sizeof p, "%s/%s", bdir, rel); FILE *fp = fopen(p, "r"); if (!fp) return -1;
    static char ln[LN]; char *f[NF]; int c = 0;
    while (fgets(ln, sizeof ln, fp)) { if (ln[0] == '#') continue; int n = split(ln, f); if (!strcmp(f[0], "STEP") && n >= 2 && c < max) snprintf(steps[c++], 16, "%s", f[1]); }
    fclose(fp); return c;
}

static unsigned long long fnv(unsigned long long h, const char *buf, size_t n) { for (size_t i = 0; i < n; i++) { h ^= (unsigned char)buf[i]; h *= 1099511628211ULL; } return h; }
static int fnv_file(unsigned long long *h, const char *path) {
    FILE *fp = fopen(path, "rb"); if (!fp) return 0; char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, fp)) > 0) *h = fnv(*h, b, n); fclose(fp); return 1;
}

static int do_check(const char *bdir) {
    int steps_total = 0;
    for (int i = 0; i < nv; i++) {
        Vid *v = &vid[i]; if (!v->lesson[0]) continue;
        for (int j = 0; j < i; j++) if (!strcmp(vid[j].id, v->id)) problem("VIDEO id %s is used twice%s", v->id, "");
        const char *lf = lesson_file(v->lesson);
        if (!lf) { problem("VIDEO %s: lesson %s is not a TUTORIAL row", v->id, v->lesson); continue; }
        if (!rel_ok(v->lines)) { problem("VIDEO %s: unsafe lines path %s", v->id, v->lines); continue; }
        char steps[MAXP][16]; int ncs = read_steps(bdir, lf, steps, MAXP);
        if (ncs < 0) { problem("VIDEO %s: lesson file %s is missing", v->id, lf); continue; }
        char lp[PATH_MAX * 2]; snprintf(lp, sizeof lp, "%s/%s", bdir, v->lines); FILE *fp = fopen(lp, "r");
        if (!fp) { problem("VIDEO %s: lines file %s is missing", v->id, v->lines); continue; }
        int seen[MAXP] = {0}; static char ln[LN]; char *f[NF];
        while (fgets(ln, sizeof ln, fp)) {
            if (ln[0] == 35) continue;
            int n = split(ln, f);
            if (strcmp(f[0], "LINE")) continue;
            if (n < 4) { problem("VIDEO %s: a LINE row has too few fields (LINE|step|english|japanese)%s", v->id, ""); continue; }
            int k = -1; for (int s = 0; s < ncs; s++) if (!strcmp(steps[s], f[1])) k = s;
            if (k < 0) { problem("VIDEO %s: LINE for step %s, but the lesson has no such STEP", v->id, f[1]); continue; }
            if (seen[k]++) problem("VIDEO %s: step %s has two LINE rows", v->id, f[1]);
            if (!*f[2] || !*f[3]) problem("VIDEO %s: step %s has an empty language", v->id, f[1]);
            else if (!strcmp(f[2], f[3])) problem("VIDEO %s: step %s has the same text in both languages", v->id, f[1]);
        }
        fclose(fp);
        for (int s = 0; s < ncs; s++) if (!seen[s]) problem("VIDEO %s: step %s has no LINE", v->id, steps[s]);
        steps_total += ncs;
    }
    for (int i = 0; i < ns; i++) {
        char tmp[LN]; snprintf(tmp, sizeof tmp, "%s", ser[i].ids);
        for (char *t = strtok(tmp, ","); t; t = strtok(NULL, ",")) {
            while (*t == 32) t++;
            size_t l = strlen(t);
            while (l && t[l - 1] == 32) t[--l] = 0;
            int has = 0; for (int j = 0; j < nv; j++) if (!strcmp(vid[j].lesson, t)) has = 1;
            if (!has) problem("SERIES %s: lesson %s has no VIDEO row", ser[i].id, t);
        }
    }
    if (g_problems) return 4;
    printf("ok videos=%d series=%d steps=%d\n", nv, ns, steps_total); return 0;
}

/* the folder a film is copied to: out `-` gives "none", an absolute folder is returned as is, `XO` becomes <root>/<20+month>.<Mon>/<mon>-<day> (the owner's naming).
 * date = NULL means today. Returns 0 ok, 2 bad date, 4 bad out. Shared by the `dest` verb and tutorial_film_op (text-included with TV_NO_MAIN). */
static int dest_for(const char *out, const char *date, char *buf, size_t n) {
    if (!out_ok(out)) return 4;
    if (!strcmp(out, "-")) { snprintf(buf, n, "none"); return 0; }
    if (strcmp(out, "XO")) { snprintf(buf, n, "%s", out); return 0; }
    int y = 0, m = 0, d = 0; static const char *mon[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    if (date) {
        if (sscanf(date, "%d-%d-%d", &y, &m, &d) != 3) return 2;
    } else { time_t t = time(NULL); struct tm tmv; localtime_r(&t, &tmv); y = tmv.tm_year + 1900; m = tmv.tm_mon + 1; d = tmv.tm_mday; }
    if (y < 2000 || m < 1 || m > 12 || d < 1 || d > 31) return 2;
    const char *root = getenv("TUTORIAL_XO_ROOT"); if (!root || !*root) root = "/home/no/Desktop/github/work/XO";
    char lo[8]; for (int i = 0; i < 3; i++) lo[i] = (char)(mon[m - 1][i] | 32);
    lo[3] = 0;
    snprintf(buf, n, "%s/%d.%s/%s-%d", root, 20 + m, mon[m - 1], lo, d);   /* the owner's folder naming: 31.Nov/nov-4, 32.Dec/dec-5 */
    return 0;
}

#ifndef TV_NO_MAIN
int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: tutorial_video_op <house> check <book> | key <book> <video-id>\n"); return 2; }
    const char *house = argv[1], *verb = argv[2], *book = argv[3];
    if (!word_ok(book)) { fprintf(stderr, "tutorial_video_op: unsafe book name\n"); return 2; }
    char bdir[PATH_MAX]; int rc = load_book(house, book, bdir, sizeof bdir); if (rc) return rc;
    if (!strcmp(verb, "check") && argc == 4) return do_check(bdir);
    if (!strcmp(verb, "dest") && argc >= 5 && argc % 2 == 1) {
        Vid *v = NULL; for (int i = 0; i < nv; i++) if (!strcmp(vid[i].id, argv[4])) v = &vid[i];
        if (!v || !v->lesson[0]) { fprintf(stderr, "tutorial_video_op: no VIDEO row %s\n", argv[4]); return 4; }
        const char *out = v->out, *date = NULL;
        for (int i = 5; i + 1 < argc; i += 2) {
            if (!strcmp(argv[i], "--out")) out = argv[i + 1];
            else if (!strcmp(argv[i], "--date")) date = argv[i + 1];
            else { fprintf(stderr, "tutorial_video_op: unknown option %s\n", argv[i]); return 2; }
        }
        char dd[PATH_MAX]; int dr = dest_for(out, date, dd, sizeof dd);
        if (dr == 4) { fprintf(stderr, "tutorial_video_op: out must be -, XO or an absolute folder without ..\n"); return 4; }
        if (dr == 2) { fprintf(stderr, "tutorial_video_op: --date wants a real YYYY-MM-DD\n"); return 2; }
        printf("%s\n", dd); return 0;
    }
    if (!strcmp(verb, "key") && argc == 5) {
        Vid *v = NULL; for (int i = 0; i < nv; i++) if (!strcmp(vid[i].id, argv[4])) v = &vid[i];
        if (!v || !v->lesson[0]) { fprintf(stderr, "tutorial_video_op: no VIDEO row %s\n", argv[4]); return 4; }
        const char *lf = lesson_file(v->lesson); if (!lf || !rel_ok(v->lines)) { fprintf(stderr, "tutorial_video_op: bad lesson or lines path\n"); return 4; }
        unsigned long long h = 1469598103934665603ULL; char p[PATH_MAX * 2];
        snprintf(p, sizeof p, "%s/%s", bdir, lf); if (!fnv_file(&h, p)) { fprintf(stderr, "tutorial_video_op: missing %s\n", p); return 3; }
        snprintf(p, sizeof p, "%s/%s", bdir, v->lines); if (!fnv_file(&h, p)) { fprintf(stderr, "tutorial_video_op: missing %s\n", p); return 3; }
        h = fnv(h, v->row, strlen(v->row));
        printf("%016llx\n", h); return 0;
    }
    fprintf(stderr, "usage: tutorial_video_op <house> check <book> | key <book> <video-id>\n"); return 2;
}
#endif /* TV_NO_MAIN */
