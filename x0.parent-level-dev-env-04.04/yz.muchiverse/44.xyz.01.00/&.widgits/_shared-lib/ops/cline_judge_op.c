/* cline_judge_op.c - the TEACHER of the free worker (design: HQ-IQ-BOOK 17.ai/TEACHING-CLINE-TO-MAKE-THINGS-AND-CONCEPT-BANKS-DESIGN-2026-12-08.md, D228).
 * A judge reads one file the worker wrote and prints ONE line per problem in words the worker can act on, then a verdict. The failure text is the teaching signal fed back in the one repair round of cline_job_op.
 *
 *   cline_judge_op kinds   <file> [--rows N]            cloud KIND rows: `KIND | id | y_offset | thick | clump | pct | look | wind | prior | reason` (10 fields); y_offset -6..14, thick 1..6, clump 2..12, pct 2..40,
 *                                                       look puffy|flat|thin|dark, wind 0..10, prior 0..100, reason at most 140 characters, ids unique, exactly N rows when --rows is given
 *   cline_judge_op concept <file> [--bank <bank file>]  concept-bank rows: `CONCEPT | id | parent | realized by | status`; five fields, status BUILT|PARTIAL|PLAN (a word may follow), id not in the bank and not
 *                                                       repeated, parent `-` or a concept of the bank or of this file, a BUILT or PARTIAL row names its realizer (not `none`). (That the realizer exists in the repo: NOT BUILT.)
 *   cline_judge_op layers  <kinds file> <blocks file>   data consistency (D227): every KIND row has exactly one LAYER row with y = 36 + y_offset, thick, clump, pct, look; no LAYER row without a KIND row
 *   cline_judge_op weights <ledger>                     replay #.desktop/cline_scores.txt: `JOB | epoch | type | attempt | pass|fail | seconds`; one line per type
 *                                                       `type=<t> jobs=<n> first_try=<a> final_pass=<b> repaired=<c> weight=<w>`; weight = (50*2 + 100*final_pass) / (2 + jobs), integer (the house Laplace weight, prior 50)
 * A line printed as `FAIL | <rule> | <where> | <what is wrong and what is allowed>`; the last line `VERDICT|PASS|FAIL|problems=<n>`. Exit 0 pass, 6 fail, 2 usage, 3 missing file.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o ops/+x/cline_judge_op.+x ops/cline_judge_op.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int problems;
static void bad(const char *rule, const char *where, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
#include <stdarg.h>
static void bad(const char *rule, const char *where, const char *fmt, ...) { char m[400]; va_list a; va_start(a, fmt); vsnprintf(m, sizeof m, fmt, a); va_end(a); printf("FAIL | %s | %s | %s\n", rule, where, m); problems++; }
static char *trim(char *s) { while (*s == ' ' || *s == '\t') s++; char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r' || e[-1] == '\t')) *--e = 0; return s; }
static int split(char *s, char **f, int max) { int n = 0; while (n < max) { f[n++] = s; char *p = strstr(s, " | "); if (!p) break; *p = 0; s = p + 3; } for (int i = 0; i < n; i++) f[i] = trim(f[i]); return n; }
static int is_int(const char *s) { if (*s == '-') s++; if (!*s) return 0; for (; *s; s++) if (*s < '0' || *s > '9') return 0; return 1; }
static int u8len(const char *s) { int n = 0; for (; *s; s++) if (((unsigned char)*s & 0xC0) != 0x80) n++; return n; }
static int verdict(void) { printf("VERDICT|%s|problems=%d\n", problems ? "FAIL" : "PASS", problems); return problems ? 6 : 0; }

static int j_kinds(const char *file, int want_rows) {
    FILE *f = fopen(file, "r"); if (!f) { fprintf(stderr, "missing %s\n", file); return 3; }
    static char ids[64][40]; int nid = 0, rows = 0, ln = 0; char b[2048];
    while (fgets(b, sizeof b, f)) { ln++; char *s = trim(b); if (!*s || *s == '#') continue;
        if (strncmp(s, "KIND | ", 7)) { char w[32]; snprintf(w, sizeof w, "line %d", ln); bad("row-shape", w, "a data row must start with `KIND | `; comments start with #; no other text is allowed"); continue; }
        char *fl[12]; int n = split(s, fl, 12); rows++; char w[64]; snprintf(w, sizeof w, "%s", n >= 2 ? fl[1] : "?");
        if (n != 10) { bad("field-count", w, "has %d fields, needs exactly 10: KIND | id | y_offset | thick | clump | pct | look | wind | prior | reason", n); continue; }
        for (int i = 0; i < nid; i++) if (!strcmp(ids[i], fl[1])) bad("duplicate-id", w, "the id `%s` is used twice", fl[1]);
        if (nid < 64) snprintf(ids[nid++], 40, "%s", fl[1]);
        static const struct { int idx; const char *name; int lo, hi; } R[] = { { 2, "y_offset", -6, 14 }, { 3, "thick", 1, 6 }, { 4, "clump", 2, 12 }, { 5, "pct", 2, 40 }, { 7, "wind", 0, 10 }, { 8, "prior", 0, 100 } };
        for (int i = 0; i < 6; i++) { const char *v = fl[R[i].idx]; if (!is_int(v)) { bad("not-integer", w, "%s is `%s`, it must be an integer", R[i].name, v); continue; } int x = atoi(v); if (x < R[i].lo || x > R[i].hi) bad("range", w, "%s is %d, allowed %d to %d", R[i].name, x, R[i].lo, R[i].hi); }
        if (strcmp(fl[6], "puffy") && strcmp(fl[6], "flat") && strcmp(fl[6], "thin") && strcmp(fl[6], "dark")) bad("look-word", w, "look is `%s`, allowed puffy flat thin dark", fl[6]);
        if (u8len(fl[9]) > 140) bad("reason-length", w, "reason has %d characters, at most 140", u8len(fl[9]));
        if (!fl[9][0]) bad("reason-empty", w, "reason is empty; write one true sentence"); }
    fclose(f);
    if (want_rows >= 0 && rows != want_rows) bad("row-count", "file", "has %d KIND rows, the brief asks for exactly %d (do not delete or add rows)", rows, want_rows);
    return verdict();
}

typedef struct { char id[64]; } Id;
static Id bank[512]; static int nbank;
static int in_bank(const char *id) { for (int i = 0; i < nbank; i++) if (!strcmp(bank[i].id, id)) return 1; return 0; }
static void load_ids(const char *file, int add) {
    FILE *f = fopen(file, "r"); if (!f) return; char b[2048];
    while (fgets(b, sizeof b, f)) { char *s = trim(b); if (strncmp(s, "CONCEPT | ", 10)) continue; char *fl[8]; int n = split(s, fl, 8); if (n >= 2 && add && nbank < 512) snprintf(bank[nbank++].id, 64, "%s", fl[1]); }
    fclose(f);
}
static int j_concept(const char *file, const char *bankfile) {
    if (bankfile) load_ids(bankfile, 1);
    int in_bank_n = nbank; FILE *f = fopen(file, "r"); if (!f) { fprintf(stderr, "missing %s\n", file); return 3; }
    static char mine[256][64]; int nm = 0; char b[2048]; int ln = 0;
    /* first pass: the ids this file adds, so a parent may be defined in the same file */
    while (fgets(b, sizeof b, f)) { char *s = trim(b); if (strncmp(s, "CONCEPT | ", 10)) continue; char *fl[8]; int n = split(s, fl, 8); if (n >= 2 && nm < 256) snprintf(mine[nm++], 64, "%s", fl[1]); }
    rewind(f);
    int seen = 0; static char done[256][64]; int nd = 0;
    while (fgets(b, sizeof b, f)) { ln++; char *s = trim(b); if (!*s || *s == '#') continue;
        if (strncmp(s, "CONCEPT | ", 10)) { char w[32]; snprintf(w, sizeof w, "line %d", ln); bad("row-shape", w, "a data row must start with `CONCEPT | `; comments start with #"); continue; }
        char *fl[8]; int n = split(s, fl, 8); seen++; char w[80]; snprintf(w, sizeof w, "%s", n >= 2 ? fl[1] : "?");
        if (n != 5) { bad("field-count", w, "has %d fields, needs exactly 5: CONCEPT | id | parent | realized by | status", n); continue; }
        for (int i = 0; i < in_bank_n; i++) if (!strcmp(bank[i].id, fl[1])) bad("id-in-bank", w, "the id `%s` already exists in the bank; use a new id", fl[1]);
        for (int i = 0; i < nd; i++) if (!strcmp(done[i], fl[1])) bad("duplicate-id", w, "the id `%s` is repeated in this file", fl[1]);
        if (nd < 256) snprintf(done[nd++], 64, "%s", fl[1]);
        if (strcmp(fl[2], "-")) { int ok = in_bank(fl[2]); for (int i = 0; i < nm && !ok; i++) if (!strcmp(mine[i], fl[2])) ok = 1; if (!ok) bad("parent-missing", w, "the parent `%s` is not in the bank or in this file (use `-` for none)", fl[2]); }
        int st = !strncmp(fl[4], "BUILT", 5) || !strncmp(fl[4], "PARTIAL", 7) || !strncmp(fl[4], "PLAN", 4);
        if (!st) bad("status", w, "status is `%.30s`, it must start with BUILT, PARTIAL or PLAN", fl[4]);
        else if ((!strncmp(fl[4], "BUILT", 5) || !strncmp(fl[4], "PARTIAL", 7)) && (!strncmp(fl[3], "none", 4) || !fl[3][0])) bad("no-realizer", w, "a %s row must name what realizes it (a verb, op, case or file), not `none`", !strncmp(fl[4], "BUILT", 5) ? "BUILT" : "PARTIAL"); }
    fclose(f);
    if (!seen) bad("empty", "file", "no CONCEPT rows were written");
    return verdict();
}

/* layers: the data-consistency judge of D227. Every KIND row of the kinds file must have a LAYER row of the same name in the blocks file that says y = 36 + y_offset, thick, clump, pct and look (a LAYER row: `LAYER | name | kind | y | pct | seed | clump | over | thick | look`), and no LAYER row may be without a KIND row. */
static int j_layers(const char *kinds, const char *blocks) {
    FILE *f = fopen(kinds, "r"), *g = fopen(blocks, "r"); if (!f || !g) { fprintf(stderr, "missing %s\n", f ? blocks : kinds); if (f) fclose(f); if (g) fclose(g); return 3; }
    typedef struct { char id[40]; int y, thick, clump, pct, prior; char look[16]; int seen; } K; static K ks[64]; int nk = 0; char b[2048];
    while (fgets(b, sizeof b, f)) { char *s = trim(b); if (strncmp(s, "KIND | ", 7)) continue; char *fl[12]; int n = split(s, fl, 12); if (n != 10 || nk >= 64) continue;
        K *k = &ks[nk++]; snprintf(k->id, 40, "%s", fl[1]); k->y = 36 + atoi(fl[2]); k->thick = atoi(fl[3]); k->clump = atoi(fl[4]); k->pct = atoi(fl[5]); k->prior = atoi(fl[8]); snprintf(k->look, 16, "%s", fl[6]); k->seen = 0; }
    fclose(f);
    while (fgets(b, sizeof b, g)) { char *s = trim(b); if (strncmp(s, "LAYER | ", 8)) continue; char *fl[12]; int n = split(s, fl, 12); if (n < 8) continue; int hit = -1;
        for (int i = 0; i < nk; i++) if (!strcmp(ks[i].id, fl[1])) hit = i;
        if (hit < 0) { bad("layer-without-kind", fl[1], "the LAYER row has no KIND row in the kinds file"); continue; }
        K *k = &ks[hit]; k->seen++; int y = atoi(fl[3]), pct = atoi(fl[4]), clump = atoi(fl[6]), th = n >= 9 ? atoi(fl[8]) : 1; const char *lk = n >= 10 ? fl[9] : "puffy";
        if (y != k->y) bad("layer-drift", fl[1], "y is %d, the kinds file says %d (36 + y_offset)", y, k->y);
        { int want = (k->pct * k->prior + 50) / 100; if (want < 2) want = 2; if (pct != want) bad("layer-drift", fl[1], "pct is %d, the kinds file says %d (pct %d x prior %d / 100, at least 2: the prior weight is how common the kind is)", pct, want, k->pct, k->prior); }
        if (clump != k->clump) bad("layer-drift", fl[1], "clump is %d, the kinds file says %d", clump, k->clump);
        if (th != k->thick) bad("layer-drift", fl[1], "thick is %d, the kinds file says %d", th, k->thick);
        if (strcmp(lk, k->look)) bad("layer-drift", fl[1], "look is %s, the kinds file says %s", lk, k->look); }
    fclose(g);
    for (int i = 0; i < nk; i++) { if (ks[i].seen == 0) bad("kind-without-layer", ks[i].id, "the KIND row has no LAYER row in the blocks file"); else if (ks[i].seen > 1) bad("duplicate-layer", ks[i].id, "%d LAYER rows carry this name", ks[i].seen); }
    return verdict();
}

static int j_weights(const char *ledger) {
    FILE *f = fopen(ledger, "r"); if (!f) { fprintf(stderr, "missing %s\n", ledger); return 3; }
    typedef struct { char type[40]; long epoch; int ok; int first; int multi; } J; static J js[2048]; int nj = 0; char b[512];
    while (fgets(b, sizeof b, f)) { char *s = trim(b); if (strncmp(s, "JOB | ", 6)) continue; char *fl[8]; int n = split(s, fl, 8); if (n < 6) continue;
        long ep = atol(fl[1]); int at = atoi(fl[3]); int pass = !strcmp(fl[4], "pass"); int k = -1;
        for (int i = 0; i < nj; i++) if (js[i].epoch == ep && !strcmp(js[i].type, fl[2])) { k = i; break; }
        if (k < 0) { if (nj >= 2048) continue; k = nj++; snprintf(js[k].type, 40, "%s", fl[2]); js[k].epoch = ep; js[k].ok = js[k].first = js[k].multi = 0; }
        if (at == 1 && pass) js[k].first = 1; if (at > 1) js[k].multi = 1; if (pass) js[k].ok = 1; }
    fclose(f);
    static char types[64][40]; int nt = 0; for (int i = 0; i < nj; i++) { int seen = 0; for (int t = 0; t < nt; t++) if (!strcmp(types[t], js[i].type)) seen = 1; if (!seen && nt < 64) snprintf(types[nt++], 40, "%s", js[i].type); }
    for (int t = 0; t < nt; t++) { int jobs = 0, first = 0, fin = 0, rep = 0; for (int i = 0; i < nj; i++) if (!strcmp(js[i].type, types[t])) { jobs++; first += js[i].first; fin += js[i].ok; if (js[i].ok && !js[i].first && js[i].multi) rep++; }
        printf("type=%s jobs=%d first_try=%d final_pass=%d repaired=%d weight=%d\n", types[t], jobs, first, fin, rep, (100 + 100 * fin) / (2 + jobs)); }
    if (!nt) puts("no jobs");
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 3) { fputs("usage: cline_judge_op kinds <file> [--rows N] | concept <file> [--bank F] | weights <ledger>\n", stderr); return 2; }
    if (!strcmp(argv[1], "kinds")) { int rows = -1; for (int i = 3; i + 1 < argc; i += 2) if (!strcmp(argv[i], "--rows")) rows = atoi(argv[i + 1]); return j_kinds(argv[2], rows); }
    if (!strcmp(argv[1], "concept")) { const char *bk = NULL; for (int i = 3; i + 1 < argc; i += 2) if (!strcmp(argv[i], "--bank")) bk = argv[i + 1]; return j_concept(argv[2], bk); }
    if (!strcmp(argv[1], "layers") && argc >= 4) return j_layers(argv[2], argv[3]);
    if (!strcmp(argv[1], "weights")) return j_weights(argv[2]);
    fputs("unknown judge\n", stderr); return 2;
}
