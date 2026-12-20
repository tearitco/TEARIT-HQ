/*
 * makehuman_dblend_op.c
 *
 * Morph blend over MakeHuman-style target files.
 *
 * Usage: makehuman_dblend_op dblend <dir> <paths> <weights> <out>
 *
 * C99, libc only.
 */

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_ROWS 64

static void fail(const char *msg)
{
    fprintf(stderr, "error: %s\n", msg);
    exit(2);
}

static void usage(void)
{
    fprintf(stderr, "usage: makehuman_dblend_op dblend <dir> <paths> <weights> <out>\n");
    exit(2);
}

static void *xmalloc(size_t n)
{
    void *p = malloc(n ? n : 1);
    if (p == NULL)
        fail("out of memory");
    return p;
}

static void *xrealloc(void *p, size_t n)
{
    void *q = realloc(p, n ? n : 1);
    if (q == NULL)
        fail("out of memory");
    return q;
}

static char *xstrdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *p = xmalloc(n);
    memcpy(p, s, n);
    return p;
}

static char *trim(char *s)
{
    size_t n;

    while (*s != '\0' && isspace((unsigned char)*s))
        s++;
    n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1]))
        s[--n] = '\0';
    return s;
}

/* Read one line of arbitrary length.  Returns NULL at end of file. */
static char *read_line(FILE *f, char **buf, size_t *cap)
{
    size_t len = 0;

    if (*buf == NULL) {
        *cap = 256;
        *buf = xmalloc(*cap);
    }
    for (;;) {
        if (len + 2 > *cap) {
            *cap *= 2;
            *buf = xrealloc(*buf, *cap);
        }
        if (fgets(*buf + len, (int)(*cap - len), f) == NULL)
            break;
        len += strlen(*buf + len);
        if (len > 0 && (*buf)[len - 1] == '\n')
            break;
    }
    if (len == 0)
        return NULL;
    while (len > 0 && ((*buf)[len - 1] == '\n' || (*buf)[len - 1] == '\r'))
        (*buf)[--len] = '\0';
    return *buf;
}

static int parse_long(char **pp, long *out)
{
    char *p = *pp;
    char *end;
    long v;

    errno = 0;
    v = strtol(p, &end, 10);
    if (end == p || errno == ERANGE)
        return 0;
    *pp = end;
    *out = v;
    return 1;
}

/* "TARGET | <j> | <path> | <V>" ; returns 1 on success, 0 on bad line. */
static int parse_target_line(char *line, int *index, int *verts)
{
    char *p = line + 6;
    char *bar;
    long j, v;

    if (*p != ' ' && *p != '\t')
        return 0;
    while (*p == ' ' || *p == '\t')
        p++;
    if (*p != '|')
        return 0;
    p++;
    if (!parse_long(&p, &j))
        return 0;
    while (*p == ' ' || *p == '\t')
        p++;
    if (*p != '|')
        return 0;
    p++;
    bar = strchr(p, '|');
    if (bar == NULL)
        return 0;
    p = bar + 1;
    if (!parse_long(&p, &v))
        return 0;
    while (*p == ' ' || *p == '\t')
        p++;
    if (*p != '\0')
        return 0;
    if (j < INT_MIN || j > INT_MAX || v < 0 || v > INT_MAX)
        return 0;
    *index = (int)j;
    *verts = (int)v;
    return 1;
}

/* "D | <v> | <dx> | <dy> | <dz>" ; returns 1 on success, 0 on bad line. */
static int parse_d_line(char *line, long *v, long *dx, long *dy, long *dz)
{
    char *p = line + 1;
    long vals[4];
    int i;

    if (*p != ' ' && *p != '\t')
        return 0;
    p++;
    if (*p != '|')
        return 0;
    p++;
    for (i = 0; i < 4; i++) {
        if (!parse_long(&p, &vals[i]))
            return 0;
        if (i < 3) {
            while (*p == ' ' || *p == '\t')
                p++;
            if (*p != '|')
                return 0;
            p++;
        }
    }
    while (*p == ' ' || *p == '\t')
        p++;
    if (*p != '\0')
        return 0;
    *v = vals[0];
    *dx = vals[1];
    *dy = vals[2];
    *dz = vals[3];
    return 1;
}

static int g_verts = -1;
static double *g_acc = NULL;

/*
 * Open <dir>/tNNNN.pdl, validate it, learn/check V and return its
 * per-component deltas (V*3 longs).  Accumulation is done by the caller.
 */
static long *load_target(const char *dir, int index)
{
    char *path = xmalloc(strlen(dir) + 32);
    FILE *f;
    char *buf = NULL;
    size_t cap = 0;
    char *line;
    long *delta = NULL;
    int seen_target = 0;
    int file_verts = -1;
    int bundle = 0, skipping = 0;       /* bundle mode (2026-12-20): <dir>/bNN.pdl holds targets 100*NN .. 100*NN+99, concatenated; the App Store caps a package at 600 files */

    sprintf(path, "%s/t%04d.pdl", dir, index);
    f = fopen(path, "r");
    if (f == NULL) {
        sprintf(path, "%s/b%02d.pdl", dir, index / 100);
        f = fopen(path, "r");
        bundle = 1;
    }
    if (f == NULL) {
        fprintf(stderr, "error: cannot open %s (nor the single target file)\n", path);
        exit(2);
    }
    free(path);

    while ((line = read_line(f, &buf, &cap)) != NULL) {
        char *s = trim(line);

        if (*s == '\0' || *s == '#')
            continue;
        if (strncmp(s, "TARGET", 6) == 0 &&
            (s[6] == ' ' || s[6] == '\t' || s[6] == '\0')) {
            int j, v;
            if (seen_target && bundle)
                break;                  /* the next target of the bundle starts: ours is complete */
            if (seen_target)
                fail("duplicate TARGET line");
            if (!parse_target_line(s, &j, &v))
                fail("bad TARGET line");
            if (j != index && bundle) {
                skipping = 1;           /* someone else's target in the bundle: skip its D rows without parsing */
                continue;
            }
            if (j != index)
                fail("target index mismatch");
            skipping = 0;
            if (g_verts < 0) {
                size_t count = (size_t)v * 3;
                g_verts = v;
                g_acc = xmalloc(count * sizeof(double));
                memset(g_acc, 0, count * sizeof(double));
            } else if (v != g_verts) {
                fail("mixed sizes");
            }
            file_verts = v;
            delta = xmalloc(((size_t)v * 3) * sizeof(long));
            memset(delta, 0, ((size_t)v * 3) * sizeof(long));
            seen_target = 1;
        } else if (s[0] == 'D' && (s[1] == ' ' || s[1] == '\t' || s[1] == '\0')) {
            long v, dx, dy, dz;
            if (skipping)
                continue;
            if (!seen_target)
                fail("D line before TARGET");
            if (!parse_d_line(s, &v, &dx, &dy, &dz))
                fail("bad D line");
            if (v < 0 || v >= file_verts)
                fail("vertex index out of range");
            delta[(size_t)v * 3 + 0] += dx;
            delta[(size_t)v * 3 + 1] += dy;
            delta[(size_t)v * 3 + 2] += dz;
        } else {
            fail("unparsable line in target file");
        }
    }
    if (!seen_target)
        fail(bundle ? "target not found in its bundle" : "missing TARGET line");
    free(buf);
    fclose(f);
    return delta;
}

static int resolve_target(const char *token, char **paths, size_t npaths)
{
    char *end;
    long v;
    size_t i;

    errno = 0;
    v = strtol(token, &end, 10);
    if (end != token && *end == '\0' && errno != ERANGE) {
        if (v < 0 || (size_t)v >= npaths)
            fail("target not found");
        return (int)v;
    }
    for (i = 0; i < npaths; i++)
        if (strcmp(paths[i], token) == 0)
            return (int)i;
    fail("target not found");
    return -1;
}

int main(int argc, char **argv)
{
    const char *dir;
    const char *paths_file;
    const char *weights_file;
    const char *out_file;
    char **paths = NULL;
    size_t npaths = 0, cap_paths = 0;
    struct { int index; double weight; } rows[MAX_ROWS];
    int nrows = 0;
    struct { int index; long *delta; } loaded[MAX_ROWS];
    int nloaded = 0;
    size_t count;
    FILE *f;
    char *buf;
    size_t cap;
    char *line;
    int r;
    long nonzero = 0;
    double sum = 0.0;
    FILE *out;

    if (argc != 6 || strcmp(argv[1], "dblend") != 0)
        usage();
    dir = argv[2];
    paths_file = argv[3];
    weights_file = argv[4];
    out_file = argv[5];

    /* Paths file: one target path per line, index = line order. */
    f = fopen(paths_file, "r");
    if (f == NULL)
        fail("cannot open paths file");
    buf = NULL;
    cap = 0;
    while ((line = read_line(f, &buf, &cap)) != NULL) {
        char *s = trim(line);
        if (*s == '\0')
            continue;
        if (npaths == cap_paths) {
            cap_paths = cap_paths ? cap_paths * 2 : 16;
            paths = xrealloc(paths, cap_paths * sizeof(char *));
        }
        paths[npaths++] = xstrdup(s);
    }
    free(buf);
    fclose(f);

    /* Weights file: "<target> <weight>" per line. */
    f = fopen(weights_file, "r");
    if (f == NULL)
        fail("cannot open weights file");
    buf = NULL;
    cap = 0;
    while ((line = read_line(f, &buf, &cap)) != NULL) {
        char *s = trim(line);
        char *end;
        char *wstart;
        char *tend;
        char saved;
        char *wpend;
        double w;

        if (*s == '\0' || *s == '#')
            continue;
        end = s + strlen(s);
        wstart = end;
        while (wstart > s && !isspace((unsigned char)wstart[-1]))
            wstart--;
        if (wstart == s || wstart == end)
            fail("bad weights line");
        tend = wstart;
        while (tend > s && isspace((unsigned char)tend[-1]))
            tend--;
        saved = *tend;
        *tend = '\0';

        errno = 0;
        w = strtod(wstart, &wpend);
        if (wpend == wstart || errno == ERANGE)
            fail("bad weight");
        while (*wpend == ' ' || *wpend == '\t')
            wpend++;
        if (*wpend != '\0')
            fail("bad weight");

        if (nrows >= MAX_ROWS)
            fail("too many weight rows");
        rows[nrows].index = resolve_target(s, paths, npaths);
        rows[nrows].weight = w;
        nrows++;
        *tend = saved;
    }
    free(buf);
    fclose(f);

    /* Load every distinct named target exactly once. */
    for (r = 0; r < nrows; r++) {
        int found = 0;
        int l;
        for (l = 0; l < nloaded; l++) {
            if (loaded[l].index == rows[r].index) {
                found = 1;
                break;
            }
        }
        if (!found) {
            loaded[nloaded].index = rows[r].index;
            loaded[nloaded].delta = load_target(dir, rows[r].index);
            nloaded++;
        }
    }
    if (nrows == 0) {
        long *d = load_target(dir, 0);
        free(d);
    }

    count = (size_t)g_verts * 3;
    for (r = 0; r < nrows; r++) {
        long *delta = NULL;
        double w = rows[r].weight;
        size_t k;
        int l;

        for (l = 0; l < nloaded; l++) {
            if (loaded[l].index == rows[r].index) {
                delta = loaded[l].delta;
                break;
            }
        }
        for (k = 0; k < count; k++)
            g_acc[k] += w * (double)delta[k];
    }

    out = fopen(out_file, "wb");
    if (out == NULL)
        fail("cannot open output file");
    {
        size_t k;
        for (k = 0; k < count; k++) {
            float d = (float)(0.001 * g_acc[k]);
            uint32_t u;
            unsigned char b[4];

            if (d != 0.0f)
                nonzero++;
            sum += (double)d;
            memcpy(&u, &d, 4);
            b[0] = (unsigned char)(u & 0xff);
            b[1] = (unsigned char)((u >> 8) & 0xff);
            b[2] = (unsigned char)((u >> 16) & 0xff);
            b[3] = (unsigned char)((u >> 24) & 0xff);
            if (fwrite(b, 1, 4, out) != 4)
                fail("write failed");
        }
    }
    if (fclose(out) != 0)
        fail("write failed");

    printf("blend floats=%ld nonzero=%ld sum=%.6f\n",
           (long)count, nonzero, sum);

    for (r = 0; r < nloaded; r++)
        free(loaded[r].delta);
    free(g_acc);
    for (r = 0; r < (int)npaths; r++)
        free(paths[r]);
    free(paths);
    return 0;
}
