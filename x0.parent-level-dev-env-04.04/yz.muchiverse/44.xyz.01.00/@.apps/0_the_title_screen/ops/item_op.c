/* item_op (2026-12-14): the ITEM CATALOG tool: extract item ids from the house CDDA tile list, sort ids by TYPE, and VALIDATE a worker-drafted store stock list. Pure: reads files, prints to stdout.
 *   item_op ids <cdda-tiles.pdl> <types.pdl>              print "ITEMID | id" for every unique TILE id that does not start with a SKIP prefix (sorted)
 *   item_op sort <types.pdl> <ids.txt>                    ids.txt = lines "ITEMID | id" (or bare ids); prints "ITEM | id | type | cdda": the type of the FIRST KEYWORD row whose substring the id contains, else misc; then "COUNT | type | n" lines
 *   item_op check <types.pdl> <stock.pdl> [ids.txt]       validates "STOCK | dept | id | name | type | price | unit | source" rows: 8 fields, dept in DEPT, type in TYPE, id [a-z0-9_]+ and UNIQUE, name not empty, price an integer 1..999, unit not empty,
 *                                                         source in generic|cdda|df|rpgmaker, and with ids.txt a source of cdda needs the id to be IN that list. Prints "BAD | line | why" (first 20), then "COUNT | dept | n" and "TYPES | type n ...". Exit 0 clean, 1 any BAD, 2 usage, 3 unreadable.
 *   item_op bom <stock.pdl> <blueprints.pdl>              the BILL OF MATERIALS judge (BLUEPRINT and NEED rows, every NEED item must be a STOCK id; exit 0 clean, 1 any BAD)
 * types.pdl (" | " separated, '#' comments): TYPE | id | label  DEPT | id | label  SKIP | prefix  KEYWORD | type | substring.   Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/item_op.+x ops/item_op.c */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXN 200000
#define MAXT 64
static char skiptok[MAXT][32]; static int nstk;
static char types[MAXT][32], depts[MAXT][32], skips[MAXT][32], kwt[256][32], kws[256][48]; static int nt, nd, nsk, nkw;
static int split(char *ln, char **f, int max) { int n = 0; for (char *p = ln; n < max;) { f[n++] = p; char *q = strchr(p, 0x7c); if (!q) break; *q = 0; p = q + 1; } for (int i = 0; i < n; i++) { while (*f[i] == ' ') f[i]++; char *e = f[i] + strlen(f[i]); while (e > f[i] && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r' || e[-1] == '\t')) *--e = 0; } return n; }
static int load_types(const char *path) {
    FILE *f = fopen(path, "r"); if (!f) { fprintf(stderr, "item_op: cannot read %s\n", path); return -1; } char ln[1024], *fl[6];
    while (fgets(ln, sizeof ln, f)) { char *h = strchr(ln, '#'); if (h) *h = 0; int n = split(ln, fl, 6); if (n < 2 || !fl[0][0]) continue;
        if (!strcmp(fl[0], "TYPE") && nt < MAXT) snprintf(types[nt++], 32, "%s", fl[1]); else if (!strcmp(fl[0], "DEPT") && nd < MAXT) snprintf(depts[nd++], 32, "%s", fl[1]);
        else if (!strcmp(fl[0], "SKIP") && nsk < MAXT) snprintf(skips[nsk++], 32, "%s", fl[1]);
        else if (!strcmp(fl[0], "SKIPTOKEN") && nstk < MAXT) snprintf(skiptok[nstk++], 32, "%s", fl[1]);
        else if (!strcmp(fl[0], "KEYWORD") && n >= 3 && nkw < 256) { snprintf(kwt[nkw], 32, "%s", fl[1]); snprintf(kws[nkw], 48, "%s", fl[2]); nkw++; } }
    fclose(f); return 0; }
static int in_list(char l[][32], int n, const char *s) { for (int i = 0; i < n; i++) if (!strcmp(l[i], s)) return 1; return 0; }
static int has_token(const char *id, const char *kw) {   /* kw matches when it equals a whole _-separated token of id, or (a kw containing _ or ending in _) when it is a substring */
    if (strchr(kw, 0x5f)) return strstr(id, kw) != NULL;
    size_t kl = strlen(kw); for (const char *p = id; *p;) { const char *q = strchr(p, 0x5f); size_t tl = q ? (size_t)(q - p) : strlen(p); if (tl == kl && !strncmp(p, kw, kl)) return 1; if (!q) break; p = q + 1; }
    return 0; }
static void strip_variant(char *id) { size_t n = strlen(id); if (n > 3 && !strcmp(id + n - 3, "_mf")) id[n - 3] = 0; else if (n > 2 && (!strcmp(id + n - 2, "_m") || !strcmp(id + n - 2, "_f"))) id[n - 2] = 0; }
static int cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
static char *dup(const char *s) { char *p = malloc(strlen(s) + 1); if (p) strcpy(p, s); return p; }
static int read_ids(const char *path, char **out, int max) {   /* "ITEMID | id" lines or bare ids */
    FILE *f = fopen(path, "r"); if (!f) return -1; char ln[512], *fl[4]; int n = 0;
    while (fgets(ln, sizeof ln, f) && n < max) { char *h = strchr(ln, '#'); if (h) *h = 0; int k = split(ln, fl, 4); const char *id = k >= 2 && !strcmp(fl[0], "ITEMID") ? fl[1] : fl[0]; if (!*id) continue; out[n++] = dup(id); }
    fclose(f); return n; }
int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: item_op ids|sort|check|bom ...\n"); return 2; }
    if (!strcmp(argv[1], "ids") && argc == 4) {
        if (load_types(argv[3])) return 3;
        FILE *f = fopen(argv[2], "r"); if (!f) { fprintf(stderr, "item_op: cannot read %s\n", argv[2]); return 3; }
        static char *ids[MAXN]; int n = 0; char ln[1024], *fl[8];
        while (fgets(ln, sizeof ln, f) && n < MAXN) { if (strncmp(ln, "TILE", 4)) continue; if (split(ln, fl, 8) < 2) continue; const char *id = fl[1]; int skip = 0; for (int i = 0; i < nsk; i++) if (!strncmp(id, skips[i], strlen(skips[i]))) { skip = 1; break; }
            for (int i = 0; i < nstk && !skip; i++) if (has_token(id, skiptok[i])) skip = 1;
            if (skip || !*id) continue;
            ids[n] = dup(id); if (!ids[n]) continue; strip_variant(ids[n]); n++; }
        fclose(f); qsort(ids, (size_t)n, sizeof *ids, cmp); int out = 0; for (int i = 0; i < n; i++) if (i == 0 || strcmp(ids[i], ids[i - 1])) { printf("ITEMID | %s\n", ids[i]); out++; } fprintf(stderr, "item_op ids: %d unique item-like ids\n", out); return 0; }
    if (!strcmp(argv[1], "sort") && argc == 4) {
        if (load_types(argv[2])) return 3;
        static char *ids[MAXN]; int n = read_ids(argv[3], ids, MAXN); if (n < 0) { fprintf(stderr, "item_op: cannot read %s\n", argv[3]); return 3; } static int cnt[MAXT];
        for (int i = 0; i < n; i++) { const char *t = "misc"; for (int k = 0; k < nkw; k++) if (has_token(ids[i], kws[k])) { t = kwt[k]; break; } for (int j = 0; j < nt; j++) if (!strcmp(types[j], t)) cnt[j]++; printf("ITEM | %s | %s | cdda\n", ids[i], t); }
        for (int j = 0; j < nt; j++) printf("COUNT | %s | %d\n", types[j], cnt[j]);
        return 0; }
    if (!strcmp(argv[1], "check") && (argc == 4 || argc == 5)) {
        if (load_types(argv[2])) return 3;
        FILE *f = fopen(argv[3], "r"); if (!f) { fprintf(stderr, "item_op: cannot read %s\n", argv[3]); return 3; }
        static char *cd[MAXN]; int ncd = 0; if (argc == 5) { ncd = read_ids(argv[4], cd, MAXN); if (ncd < 0) { fprintf(stderr, "item_op: cannot read %s\n", argv[4]); return 3; } qsort(cd, (size_t)ncd, sizeof *cd, cmp); }
        static char *seen[MAXN]; int ns = 0, bad = 0, lineno = 0, rows = 0; static int dc[MAXT], tc[MAXT]; char ln[1024], *fl[12];
        while (fgets(ln, sizeof ln, f)) { lineno++; char *h = strchr(ln, '#'); if (h) *h = 0; int seps = 0; for (const char *s = ln; (s = strstr(s, " | ")) != NULL; s += 3) seps++;   /* the house format is SPACE-PIPE-SPACE (title_op splits on it): a row that item_op accepts must load there too */
            int n = split(ln, fl, 12); if (!fl[0][0] || strcmp(fl[0], "STOCK")) continue; rows++; char why[200] = "";
            if (n != 8) snprintf(why, sizeof why, "needs 8 fields, has %d", n);
            else if (seps != 7) snprintf(why, sizeof why, "separator must be space-pipe-space (found %d, want 7)", seps);
            else { const char *dept = fl[1], *id = fl[2], *name = fl[3], *type = fl[4], *unit = fl[6], *src = fl[7]; char *e; long price = strtol(fl[5], &e, 10);
                if (!in_list(depts, nd, dept)) snprintf(why, sizeof why, "unknown dept %s", dept); else if (!in_list(types, nt, type)) snprintf(why, sizeof why, "unknown type %s", type);
                else if (!*id) snprintf(why, sizeof why, "empty id"); else { int okid = 1; for (const char *c = id; *c; c++) if (!(islower((unsigned char)*c) || isdigit((unsigned char)*c) || *c == '_')) okid = 0; if (!okid) snprintf(why, sizeof why, "bad id %s", id); }
                if (!why[0] && !*name) snprintf(why, sizeof why, "empty name");
                if (!why[0] && (*e || price < 1 || price > 999)) snprintf(why, sizeof why, "price %s not an integer 1..999", fl[5]);
                if (!why[0] && !*unit) snprintf(why, sizeof why, "empty unit");
                if (!why[0] && strcmp(src, "generic") && strcmp(src, "cdda") && strcmp(src, "df") && strcmp(src, "rpgmaker")) snprintf(why, sizeof why, "unknown source %s", src);
                if (!why[0]) for (int i = 0; i < ns; i++) if (!strcmp(seen[i], id)) { snprintf(why, sizeof why, "duplicate id %s", id); break; }
                if (!why[0] && !strcmp(src, "cdda") && argc == 5 && !bsearch(&id, cd, (size_t)ncd, sizeof *cd, cmp)) snprintf(why, sizeof why, "source cdda but %s is not in the cdda id list", id);
                if (!why[0]) { if (ns < MAXN) seen[ns++] = dup(id); for (int j = 0; j < nd; j++) if (!strcmp(depts[j], dept)) dc[j]++; for (int j = 0; j < nt; j++) if (!strcmp(types[j], type)) tc[j]++; } }
            if (why[0]) { bad++; if (bad <= 20) printf("BAD | line %d | %s\n", lineno, why); } }
        fclose(f); for (int j = 0; j < nd; j++) if (dc[j]) printf("COUNT | %s | %d\n", depts[j], dc[j]); printf("TYPES |"); for (int j = 0; j < nt; j++) if (tc[j]) printf(" %s %d", types[j], tc[j]); printf("\nROWS | %d | bad %d\n", rows, bad); return bad ? 1 : 0; }
    if (!strcmp(argv[1], "bom") && argc == 4) {   /* bom <stock.pdl> <blueprints.pdl>: the BILL OF MATERIALS judge. BLUEPRINT | id | name | category | difficulty(1..5) and NEED | blueprint | item_id | qty(1..500) | note; every NEED item must be a STOCK id, every blueprint needs at least 3 NEED rows, ids unique, the separator exactly space-pipe-space */
        FILE *f = fopen(argv[2], "r"); if (!f) { fprintf(stderr, "item_op: cannot read %s\n", argv[2]); return 3; }
        static char *sid[MAXN]; int nsid = 0; char ln[1024];
        while (fgets(ln, sizeof ln, f) && nsid < MAXN) { if (strncmp(ln, "STOCK", 5)) continue; char *p = strstr(ln, " | "); if (!p) continue; p = strstr(p + 3, " | "); if (!p) continue; p += 3; char *e = strstr(p, " | "); if (!e) continue; *e = 0; while (*p == ' ') p++; char *q = p + strlen(p); while (q > p && q[-1] == ' ') *--q = 0; sid[nsid++] = dup(p); }
        fclose(f); FILE *g = fopen(argv[3], "r"); if (!g) { fprintf(stderr, "item_op: cannot read %s\n", argv[3]); return 3; }
        static char bid[256][40]; static int bneed[256], bkind[256]; int nb = 0, bad = 0, lineno = 0, rows = 0;
        while (fgets(ln, sizeof ln, g)) { lineno++; if (ln[0] == '#' || ln[0] == '\n' || ln[0] == '\r') continue; ln[strcspn(ln, "\r\n")] = 0; char *fl[8]; int k = 0; char *c = ln; while (k < 8) { fl[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; }
            int isb = !strncmp(fl[0], "BLUEPRINT", 9), isn = !strncmp(fl[0], "NEED", 4);   /* a prefix match: a row that starts with the keyword but has a bare pipe must be reported, never silently skipped */ if (!isb && !isn) continue; rows++; char why[160] = "";
            if (k != 5) snprintf(why, sizeof why, "needs 5 fields separated by space-pipe-space, has %d", k);
            else if (isb) { int okid = *fl[1] != 0 && strlen(fl[1]) < 40; for (const char *s = fl[1]; *s; s++) if (!(islower((unsigned char)*s) || isdigit((unsigned char)*s) || *s == '_')) okid = 0; int d = atoi(fl[4]);
                if (!okid) snprintf(why, sizeof why, "bad blueprint id %s", fl[1]); else if (d < 1 || d > 5) snprintf(why, sizeof why, "difficulty %s not 1..5", fl[4]); else if (!*fl[2]) snprintf(why, sizeof why, "empty name");
                else { for (int i = 0; i < nb; i++) if (!strcmp(bid[i], fl[1])) snprintf(why, sizeof why, "duplicate blueprint %s", fl[1]); if (!why[0] && nb < 256) { snprintf(bid[nb], 40, "%s", fl[1]); bneed[nb] = 0; bkind[nb] = 0; nb++; } } }
            else { int bi = -1; for (int i = 0; i < nb; i++) if (!strcmp(bid[i], fl[1])) bi = i; int found = 0; for (int i = 0; i < nsid; i++) if (!strcmp(sid[i], fl[2])) { found = 1; break; } long q = atol(fl[3]);
                if (bi < 0) snprintf(why, sizeof why, "NEED for unknown blueprint %s", fl[1]); else if (!found) snprintf(why, sizeof why, "item %s is not in the stock", fl[2]); else if (q < 1 || q > 500) snprintf(why, sizeof why, "qty %s not 1..500", fl[3]); else bneed[bi]++; }
            if (why[0]) { bad++; if (bad <= 20) printf("BAD | line %d | %s\n", lineno, why); } }
        fclose(g); for (int i = 0; i < nb; i++) { printf("BP | %s | needs %d\n", bid[i], bneed[i]); if (bneed[i] < 3) { bad++; printf("BAD | blueprint %s | fewer than 3 NEED rows\n", bid[i]); } }
        printf("BOMROWS | %d | blueprints %d | bad %d\n", rows, nb, bad); (void)bkind; return bad ? 1 : 0; }
    fprintf(stderr, "usage: item_op ids <cdda-tiles.pdl> <types.pdl> | sort <types.pdl> <ids.txt> | check <types.pdl> <stock.pdl> [ids.txt] | bom <stock.pdl> <blueprints.pdl>\n"); return 2; }
