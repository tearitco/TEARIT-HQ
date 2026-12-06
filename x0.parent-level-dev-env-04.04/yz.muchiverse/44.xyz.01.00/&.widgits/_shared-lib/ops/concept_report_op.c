/* concept_report_op.c — concept similarity report from PDL spoke/master files
 *
 * Reads spoke .pdl files ("NODE | name" and
 * "SLOT | i | POINTS_TO=<master> | WEIGHT=<w>") plus master .pdl files
 * ("NODE | name"), builds one vector per spoke over the sorted union of all
 * master names (pointer targets without a master file are DANGLING), and
 * writes the pointer / neighbour / summary report to
 *     <out_dir>/concept_report.txt
 *     <out_dir>/concept_report.md
 * Both files carry the same plain text (the .md may carry markdown).
 *
 * usage: concept_report_op <spokes_dir> <masters_dir> <out_dir>
 *             [extra_spokes_dir]
 *
 * Duplicate POINTS_TO in one spoke: weights are added. Sections are emitted
 * in the order POINTERS, NEIGHBOURS, TOP10 PAIRS, CROSS-BANK (only when an
 * extra spokes directory is given) and SUMMARY. Cosine is dot/(|a||b|) in
 * double; ordering uses values rounded to 4 decimals and %.4f throughout.
 * Everything is sorted by name (strcmp); output is deterministic with no
 * timestamps.
 *
 * Exit 0 ok, 2 usage, 3 unreadable dir.
 */

#define _POSIX_C_SOURCE 200809L
#include <dirent.h>
#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

typedef struct {
    char *buf;
    size_t len;
    size_t cap;
} Buf;

static void *xmalloc(size_t n) {
    if (n == 0) n = 1;
    void *p = malloc(n);
    if (!p) { fprintf(stderr, "concept_report_op: out of memory\n"); exit(1); }
    return p;
}

static void *xcalloc(size_t n, size_t sz) {
    void *p = calloc(n, sz);
    if (!p) { fprintf(stderr, "concept_report_op: out of memory\n"); exit(1); }
    return p;
}

static void *xrealloc(void *p, size_t n) {
    if (n == 0) n = 1;
    void *q = realloc(p, n);
    if (!q) { fprintf(stderr, "concept_report_op: out of memory\n"); exit(1); }
    return q;
}

static char *xstrdup(const char *s) {
    size_t n = strlen(s) + 1;
    char *p = xmalloc(n);
    memcpy(p, s, n);
    return p;
}

static int buf_grow(Buf *b, size_t need) {
    if (b->len + need + 1 > b->cap) {
        size_t ncap = b->cap ? b->cap : 1024;
        while (b->len + need + 1 > ncap) ncap *= 2;
        char *nb = xrealloc(b->buf, ncap);
        b->buf = nb;
        b->cap = ncap;
    }
    return 1;
}

static int buf_puts(Buf *b, const char *s) {
    size_t n = strlen(s);
    if (!buf_grow(b, n)) return 0;
    memcpy(b->buf + b->len, s, n);
    b->len += n;
    return 1;
}

static int buf_catf(Buf *b, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    for (;;) {
        if (b->len == b->cap) { if (!buf_grow(b, 1)) break; }
        size_t avail = b->cap - b->len;
        va_list ap2;
        va_copy(ap2, ap);
        int n = vsnprintf(b->buf + b->len, avail, fmt, ap2);
        va_end(ap2);
        if (n < 0) break;
        if ((size_t)n < avail) { b->len += (size_t)n; va_end(ap); return 1; }
        if (!buf_grow(b, (size_t)n + 1)) break;
    }
    va_end(ap);
    return 0;
}

static char *trim(char *s) {
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    char *e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n'))
        *--e = '\0';
    return s;
}

static char *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    char *buf = NULL;
    size_t cap = 0, len = 0;
    unsigned char tmp[4096];
    size_t n;
    while ((n = fread(tmp, 1, sizeof tmp, f)) > 0) {
        if (len + n > cap) {
            size_t ncap = cap ? cap * 2 : 4096;
            while (len + n > ncap) ncap *= 2;
            char *nb = xrealloc(buf, ncap);
            buf = nb;
            cap = ncap;
        }
        memcpy(buf + len, tmp, n);
        len += n;
    }
    fclose(f);
    char *nb = xrealloc(buf, len + 1);
    buf = nb;
    buf[len] = '\0';
    *out_len = len;
    return buf;
}

static int cmp_cstr(const void *a, const void *b) {
    return strcmp(*(const char * const *)a, *(const char * const *)b);
}

/* List every regular *.pdl file in `dir` as allocated paths sorted by name.
 * Returns -1 if the directory cannot be opened. */
static int list_pdl(const char *dir, char ***out) {
    DIR *d = opendir(dir);
    if (!d) return -1;
    char **arr = NULL;
    int n = 0, cap = 0;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        const char *nm = de->d_name;
        size_t l = strlen(nm);
        if (l < 4 || strcmp(nm + l - 4, ".pdl") != 0) continue;
        size_t fl = strlen(dir) + 1 + l + 1;
        char *full = xmalloc(fl);
        snprintf(full, fl, "%s/%s", dir, nm);
        struct stat st;
        if (stat(full, &st) != 0 || !S_ISREG(st.st_mode)) { free(full); continue; }
        if (n == cap) {
            cap = cap ? cap * 2 : 64;
            arr = xrealloc(arr, cap * sizeof *arr);
        }
        arr[n++] = full;
    }
    closedir(d);
    if (n > 1) qsort(arr, n, sizeof *arr, cmp_cstr);
    *out = arr;
    return n;
}
typedef struct {
    char *name;
    char **slot_master;
    double *slot_weight;
    int nslots;
    int scap;
} Pdl;

static void pdl_free(Pdl *p) {
    free(p->name);
    for (int i = 0; i < p->nslots; i++) free(p->slot_master[i]);
    free(p->slot_master);
    free(p->slot_weight);
    memset(p, 0, sizeof *p);
}

/* Parse one .pdl file. NODE | name gives the entry name (fall back to the
 * filename stem). SLOT | i | POINTS_TO=<m> | WEIGHT=<w> records a pointer. */
static Pdl parse_pdl(const char *path) {
    Pdl p;
    memset(&p, 0, sizeof p);
    size_t len = 0;
    char *buf = read_file(path, &len);
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    p.name = xstrdup(base);
    size_t sl = strlen(p.name);
    if (sl > 4 && strcmp(p.name + sl - 4, ".pdl") == 0) p.name[sl - 4] = '\0';
    if (buf != NULL) {
        char *save = NULL;
        for (char *line = strtok_r(buf, "\n", &save); line != NULL;
             line = strtok_r(NULL, "\n", &save)) {
            char *cr = strchr(line, '\r');
            if (cr) *cr = '\0';
            char *fld[16];
            int nf = 0;
            char *q = line;
            fld[nf++] = q;
            while (*q != '\0' && nf < 16) {
                if (*q == '|') {
                    *q = '\0';
                    fld[nf++] = q + 1;
                }
                q++;
            }
            for (int i = 0; i < nf; i++) fld[i] = trim(fld[i]);
            if (nf >= 2 && strcmp(fld[0], "NODE") == 0 && fld[1][0] != '\0') {
                free(p.name);
                p.name = xstrdup(fld[1]);
            } else if (nf >= 2 && strcmp(fld[0], "SLOT") == 0) {
                char *mname = NULL;
                double w = 0.0;
                for (int i = 2; i < nf; i++) {
                    if (strncmp(fld[i], "POINTS_TO", 9) == 0 &&
                        (fld[i][9] == '=' || fld[i][9] == '\0')) {
                        char *eq = strchr(fld[i], '=');
                        mname = eq ? trim(eq + 1) : fld[i] + 9;
                        if (mname[0] == '\0') mname = NULL;
                    } else if (strncmp(fld[i], "WEIGHT=", 7) == 0) {
                        char *eq = strchr(fld[i], '=');
                        const char *ws = eq ? eq + 1 : fld[i] + 7;
                        char *ep = NULL;
                        w = strtod(ws, &ep);
                        if (ep == ws) w = 0.0;
                    }
                }
                if (mname != NULL) {
                    if (p.nslots == p.scap) {
                        p.scap = p.scap ? p.scap * 2 : 4;
                        p.slot_master = xrealloc(p.slot_master,
                                                 p.scap * sizeof *p.slot_master);
                        p.slot_weight = xrealloc(p.slot_weight,
                                                 p.scap * sizeof *p.slot_weight);
                    }
                    p.slot_master[p.nslots] = xstrdup(mname);
                    p.slot_weight[p.nslots] = w;
                    p.nslots++;
                }
            }
        }
        free(buf);
    }
    return p;
}

/* ---- report (hand-written continuation after the free worker timed out) ---- */
typedef struct { Pdl *s; int n; } Bank;
static int cmp_pdl(const void *a, const void *b) {
    return strcmp(((const Pdl *)a)->name, ((const Pdl *)b)->name);
}
static int load_bank(const char *dir, Bank *b) {
    char **f = NULL;
    int n = list_pdl(dir, &f);
    if (n < 0) return -1;
    b->s = xcalloc(n ? n : 1, sizeof(Pdl));
    b->n = n;
    for (int i = 0; i < n; i++) { b->s[i] = parse_pdl(f[i]); free(f[i]); }
    free(f);
    qsort(b->s, n, sizeof(Pdl), cmp_pdl);
    return n;
}
static char **g_mn; static int g_nm;
static int cmp_mn(const void *a, const void *b) {
    return strcmp(*(char *const *)a, *(char *const *)b);
}
static int mindex(const char *m) {
    char **r = bsearch(&m, g_mn, g_nm, sizeof *g_mn, cmp_mn);
    return r ? (int)(r - g_mn) : -1;
}
static double *vec_of(const Pdl *p) {
    double *v = xcalloc(g_nm, sizeof *v);
    for (int i = 0; i < p->nslots; i++) v[mindex(p->slot_master[i])] += p->slot_weight[i];
    return v;
}
static double cosv(const double *a, const double *b, int *zero) {
    double d = 0, na = 0, nb = 0;
    for (int i = 0; i < g_nm; i++) { d += a[i] * b[i]; na += a[i] * a[i]; nb += b[i] * b[i]; }
    if (na == 0 || nb == 0) { *zero = 1; return 0; }
    return d / (sqrt(na) * sqrt(nb));
}
typedef struct { int idx; int c; } Nb;
static const Bank *g_nbbank;
static int cmp_nb(const void *a, const void *b) {
    const Nb *x = a, *y = b;
    if (x->c != y->c) return y->c - x->c;
    return strcmp(g_nbbank->s[x->idx].name, g_nbbank->s[y->idx].name);
}
static int rnd4(double c) { return (int)(c * 10000.0 + 0.5); }
/* 3 nearest main-bank spokes of vector v (skip index `self` or -1). */
static void nearest(const Bank *main, double **mv, const double *v, int self, Buf *o, int *zero) {
    Nb *nb = xcalloc(main->n ? main->n : 1, sizeof *nb);
    int k = 0;
    for (int j = 0; j < main->n; j++) {
        if (j == self) continue;
        int z = 0;
        double c = cosv(v, mv[j], &z);
        if (z) *zero = 1;
        nb[k].idx = j; nb[k].c = rnd4(c); k++;
    }
    g_nbbank = main;
    qsort(nb, k, sizeof *nb, cmp_nb);
    for (int i = 0; i < k && i < 3; i++)
        buf_catf(o, " | %s %.4f", main->s[nb[i].idx].name, nb[i].c / 10000.0);
    free(nb);
}
static int is_master(char **mfile, int nmf, const char *m) {
    char **r = bsearch(&m, mfile, nmf, sizeof *mfile, cmp_cstr);
    return r != NULL;
}
static void ptr_lines(const Bank *b, const char *tag, char **mfile, int nmf, Buf *o, int only) {
    for (int i = 0; i < b->n; i++) {
        if (only >= 0 && i != only) continue;
        const Pdl *p = &b->s[i];
        /* sorted by master name within a spoke */
        int *ord = xcalloc(p->nslots ? p->nslots : 1, sizeof *ord);
        for (int j = 0; j < p->nslots; j++) ord[j] = j;
        for (int a = 1; a < p->nslots; a++)
            for (int c = a; c > 0 && strcmp(p->slot_master[ord[c-1]], p->slot_master[ord[c]]) > 0; c--) {
                int t = ord[c]; ord[c] = ord[c-1]; ord[c-1] = t;
            }
        for (int j = 0; j < p->nslots; j++) {
            int s = ord[j];
            buf_catf(o, "%s | %s | %s | %.4f", tag, p->name, p->slot_master[s], p->slot_weight[s]);
            if (!is_master(mfile, nmf, p->slot_master[s])) buf_puts(o, " | DANGLING");
            if (p->slot_weight[s] < 0 || p->slot_weight[s] > 1) buf_puts(o, " | BADWEIGHT");
            buf_puts(o, "\n");
        }
        free(ord);
    }
}
typedef struct { int a, b, c; } Pair;
static const Bank *g_pb;
static int cmp_pair(const void *x, const void *y) {
    const Pair *p = x, *q = y;
    if (p->c != q->c) return q->c - p->c;
    int r = strcmp(g_pb->s[p->a].name, g_pb->s[q->a].name);
    return r ? r : strcmp(g_pb->s[p->b].name, g_pb->s[q->b].name);
}
static int wr(const char *dir, const char *name, const char *md, const Buf *o) {
    char path[4096];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "w");
    if (!f) return -1;
    if (md) fputs("# concept report\n\n```\n", f);
    fwrite(o->buf, 1, o->len, f);
    if (md) fputs("```\n", f);
    return fclose(f);
}
int main(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        fprintf(stderr, "usage: %s <spokes_dir> <masters_dir> <out_dir> [extra_spokes_dir]\n", argv[0]);
        return 2;
    }
    Bank mb, xb = {NULL, 0};
    char **mf = NULL;
    int nmf = list_pdl(argv[2], &mf);
    if (nmf < 0 || load_bank(argv[1], &mb) < 0) return 3;
    if (argc == 5 && load_bank(argv[4], &xb) < 0) return 3;
    mkdir(argv[3], 0775);
    char **mfile = xcalloc(nmf ? nmf : 1, sizeof *mfile);
    for (int i = 0; i < nmf; i++) { Pdl p = parse_pdl(mf[i]); mfile[i] = xstrdup(p.name); pdl_free(&p); free(mf[i]); }
    qsort(mfile, nmf, sizeof *mfile, cmp_cstr);
    /* union of master names */
    int cap = nmf + 64;
    g_mn = xcalloc(cap, sizeof *g_mn);
    for (int i = 0; i < nmf; i++) g_mn[g_nm++] = mfile[i];
    const Bank *banks[2] = {&mb, &xb};
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < banks[k]->n; i++)
            for (int j = 0; j < banks[k]->s[i].nslots; j++) {
                char *m = banks[k]->s[i].slot_master[j];
                int dup = 0;
                for (int t = 0; t < g_nm; t++) if (!strcmp(g_mn[t], m)) { dup = 1; break; }
                if (!dup) {
                    if (g_nm == cap) { cap *= 2; g_mn = xrealloc(g_mn, cap * sizeof *g_mn); }
                    g_mn[g_nm++] = m;
                }
            }
    qsort(g_mn, g_nm, sizeof *g_mn, cmp_mn);
    double **mv = xcalloc(mb.n ? mb.n : 1, sizeof *mv);
    for (int i = 0; i < mb.n; i++) mv[i] = vec_of(&mb.s[i]);
    Buf o = {0};
    buf_puts(&o, "== POINTERS ==\n");
    ptr_lines(&mb, "PTR", mfile, nmf, &o, -1);
    buf_puts(&o, "== NEIGHBOURS ==\n");
    int zerovec = 0;
    for (int i = 0; i < mb.n; i++) {
        int z = 0, allz = 1;
        for (int t = 0; t < g_nm; t++) if (mv[i][t] != 0) allz = 0;
        buf_catf(&o, "NN | %s", mb.s[i].name);
        nearest(&mb, mv, mv[i], i, &o, &z);
        if (allz) { buf_puts(&o, " | ZEROVEC"); zerovec++; }
        buf_puts(&o, "\n");
    }
    buf_puts(&o, "== TOP10 PAIRS ==\n");
    int np = 0;
    Pair *pr = xcalloc((size_t)mb.n * (mb.n > 0 ? mb.n : 1) / 2 + 1, sizeof *pr);
    for (int i = 0; i < mb.n; i++)
        for (int j = i + 1; j < mb.n; j++) {
            int z = 0;
            pr[np].a = i; pr[np].b = j; pr[np].c = rnd4(cosv(mv[i], mv[j], &z)); np++;
        }
    g_pb = &mb;
    qsort(pr, np, sizeof *pr, cmp_pair);
    for (int i = 0; i < np && i < 10; i++)
        buf_catf(&o, "PAIR | %s | %s | %.4f\n", mb.s[pr[i].a].name, mb.s[pr[i].b].name, pr[i].c / 10000.0);
    if (argc == 5) {
        buf_puts(&o, "== CROSS-BANK ==\n");
        for (int i = 0; i < xb.n; i++) {
            double *v = vec_of(&xb.s[i]);
            int z = 0;
            buf_catf(&o, "XN | %s", xb.s[i].name);
            nearest(&mb, mv, v, -1, &o, &z);
            buf_puts(&o, "\n");
            ptr_lines(&xb, "XPTR", mfile, nmf, &o, i);
            free(v);
        }
    }
    int dangling = 0;
    for (int t = 0; t < g_nm; t++) if (!is_master(mfile, nmf, g_mn[t])) dangling++;
    buf_puts(&o, "== SUMMARY ==\n");
    buf_catf(&o, "spokes=%d\nmasters=%d\ndangling=%d\nzerovec=%d\n", mb.n, nmf, dangling, zerovec);
    if (argc == 5) buf_catf(&o, "extra_spokes=%d\n", xb.n);
    if (wr(argv[3], "concept_report.txt", NULL, &o) != 0 || wr(argv[3], "concept_report.md", "md", &o) != 0) return 3;
    return 0;
}
