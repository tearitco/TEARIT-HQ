#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define MAX_WEIGHT_ROWS 64

static void usage(void)
{
    fprintf(stderr,
            "usage: makehuman_op info <blob> <paths>\n"
            "       makehuman_op sum <blob> <paths> <index>\n"
            "       makehuman_op blend <blob> <paths> <weights> <out>\n");
    exit(2);
}

static void fail(const char *msg)
{
    fprintf(stderr, "error: %s\n", msg);
    exit(2);
}

static int parse_long_strict(const char *s, long *out)
{
    char *end;
    long v = strtol(s, &end, 10);

    if (end == s || *end != 0)
        return 0;
    *out = v;
    return 1;
}

static unsigned char *read_file(const char *name, size_t *len)
{
    FILE *f = fopen(name, "rb");
    long sz;
    unsigned char *buf;
    size_t got;

    if (!f) {
        fprintf(stderr, "error: cannot open %s\n", name);
        exit(2);
    }
    if (fseek(f, 0, SEEK_END) != 0 || (sz = ftell(f)) < 0 ||
        fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        fprintf(stderr, "error: cannot read %s\n", name);
        exit(2);
    }
    buf = malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        fail("out of memory");
    }
    got = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    if (got != (size_t)sz) {
        free(buf);
        fprintf(stderr, "error: cannot read %s\n", name);
        exit(2);
    }
    buf[sz] = 0;
    *len = (size_t)sz;
    return buf;
}

static char **read_paths(const char *name, size_t *out_n)
{
    size_t len, cap = 16, n = 0, start = 0, i;
    unsigned char *buf = read_file(name, &len);
    char **lines = malloc(cap * sizeof *lines);

    if (!lines) {
        free(buf);
        fail("out of memory");
    }
    for (i = 0; i <= len; i++) {
        if (i == len || buf[i] == '\n') {
            size_t end = i;

            while (end > start && buf[end - 1] == '\r')
                end--;
            if (end > start) {
                size_t l = end - start;
                char *s = malloc(l + 1);

                if (!s) {
                    free(buf);
                    fail("out of memory");
                }
                memcpy(s, buf + start, l);
                s[l] = 0;
                if (n == cap) {
                    char **tmp;

                    cap *= 2;
                    tmp = realloc(lines, cap * sizeof *lines);
                    if (!tmp) {
                        free(buf);
                        fail("out of memory");
                    }
                    lines = tmp;
                }
                lines[n++] = s;
            }
            start = i + 1;
        }
    }
    free(buf);
    *out_n = n;
    return lines;
}

static FILE *open_blob(const char *name, long *size)
{
    FILE *f = fopen(name, "rb");
    long sz;

    if (!f) {
        fprintf(stderr, "error: cannot open %s\n", name);
        exit(2);
    }
    if (fseek(f, 0, SEEK_END) != 0 || (sz = ftell(f)) < 0 ||
        fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        fprintf(stderr, "error: cannot read %s\n", name);
        exit(2);
    }
    *size = sz;
    return f;
}

static long compute_vertices(long size, size_t targets)
{
    long long n16;

    if (size < 0 || size % 2 != 0)
        fail("bad size");
    n16 = size / 2;
    if (targets == 0 || n16 % (long long)targets != 0)
        fail("bad size");
    n16 /= (long long)targets;
    if (n16 % 3 != 0)
        fail("bad size");
    return (long)(n16 / 3);
}

static void read_target(FILE *f, size_t index, long n, int32_t *vals)
{
    long off = (long)index * n * 2;
    size_t bytes = (size_t)(n > 0 ? n : 1) * 2;
    unsigned char *raw = malloc(bytes);
    long k;

    if (!raw)
        fail("out of memory");
    if (fseek(f, off, SEEK_SET) != 0) {
        free(raw);
        fail("cannot seek in blob");
    }
    if (fread(raw, 2, (size_t)n, f) != (size_t)n) {
        free(raw);
        fail("cannot read blob");
    }
    for (k = 0; k < n; k++) {
        unsigned u = (unsigned)raw[2 * k] | ((unsigned)raw[2 * k + 1] << 8);

        vals[k] = (int32_t)(u <= 32767u ? (long)u : (long)u - 65536L);
    }
    free(raw);
}

static void read_weights(const char *name, char **path_lines, size_t T,
                         double *weights, unsigned char *used)
{
    size_t len, start = 0, i, rows = 0;
    unsigned char *buf = read_file(name, &len);

    for (i = 0; i <= len; i++) {
        if (i == len || buf[i] == '\n') {
            size_t end = i, p;
            long idx = -1;
            char saved;
            char *we;
            double w;

            while (end > start && buf[end - 1] == '\r')
                end--;
            p = start;
            while (p < end && (buf[p] == ' ' || buf[p] == '\t'))
                p++;
            if (p < end && buf[p] != '#') {
                size_t ts = p, te, tl;
                char *tok;

                while (p < end && buf[p] != ' ' && buf[p] != '\t')
                    p++;
                te = p;
                while (p < end && (buf[p] == ' ' || buf[p] == '\t'))
                    p++;
                if (p >= end) {
                    free(buf);
                    fail("bad weights line");
                }
                tl = te - ts;
                tok = malloc(tl + 1);
                if (!tok) {
                    free(buf);
                    fail("out of memory");
                }
                memcpy(tok, buf + ts, tl);
                tok[tl] = 0;
                if (parse_long_strict(tok, &idx)) {
                    if (idx < 0 || (size_t)idx >= T) {
                        free(tok);
                        free(buf);
                        fail("target not found");
                    }
                } else {
                    size_t j;

                    idx = -1;
                    for (j = 0; j < T; j++) {
                        if (strcmp(path_lines[j], tok) == 0) {
                            idx = (long)j;
                            break;
                        }
                    }
                    if (idx < 0) {
                        free(tok);
                        free(buf);
                        fail("target not found");
                    }
                }
                free(tok);
                saved = (char)buf[end];
                buf[end] = 0;
                w = strtod((char *)buf + p, &we);
                if (we == (char *)buf + p) {
                    free(buf);
                    fail("bad weights line");
                }
                while (*we == ' ' || *we == '\t')
                    we++;
                if (*we != 0) {
                    free(buf);
                    fail("bad weights line");
                }
                buf[end] = (unsigned char)saved;
                rows++;
                if (rows > MAX_WEIGHT_ROWS) {
                    free(buf);
                    fail("too many weights");
                }
                weights[idx] += w;
                used[idx] = 1;
            }
            start = i + 1;
        }
    }
    free(buf);
}

static int cmd_info(const char *blob, const char *paths)
{
    size_t T;
    long size, V;
    FILE *f;

    (void)read_paths(paths, &T);
    f = open_blob(blob, &size);
    fclose(f);
    V = compute_vertices(size, T);
    printf("targets=%zu vertices=%ld\n", T, V);
    return 0;
}

static int cmd_sum(const char *blob, const char *paths, const char *idx_str)
{
    size_t T, index;
    char **path_lines;
    long size, V, n, k, idx;
    long long total = 0;
    long nonzero = 0;
    int32_t *vals;
    FILE *f;
    char *end;

    path_lines = read_paths(paths, &T);
    idx = strtol(idx_str, &end, 10);
    if (end == idx_str || *end != 0 || idx < 0 || (size_t)idx >= T)
        fail("bad index");
    index = (size_t)idx;
    f = open_blob(blob, &size);
    V = compute_vertices(size, T);
    n = V * 3;
    vals = malloc((size_t)(n > 0 ? n : 1) * sizeof *vals);
    if (!vals)
        fail("out of memory");
    read_target(f, index, n, vals);
    fclose(f);
    for (k = 0; k < n; k++) {
        total += vals[k];
        if (vals[k] != 0)
            nonzero++;
    }
    printf("sum index=%zu total=%lld nonzero=%ld path=%s\n",
           index, total, nonzero, path_lines[index]);
    free(vals);
    return 0;
}

static int cmd_blend(const char *blob, const char *paths, const char *wname,
                     const char *out)
{
    size_t T, j;
    char **path_lines = read_paths(paths, &T);
    long size, V, n, k;
    double *weights, *acc;
    float *d;
    unsigned char *used;
    int32_t *vals;
    FILE *f, *of;
    long nonzero = 0;
    double sum = 0.0;

    f = open_blob(blob, &size);
    V = compute_vertices(size, T);
    n = V * 3;
    weights = calloc(T, sizeof *weights);
    used = calloc(T, 1);
    acc = calloc((size_t)(n > 0 ? n : 1), sizeof *acc);
    d = calloc((size_t)(n > 0 ? n : 1), sizeof *d);
    vals = malloc((size_t)(n > 0 ? n : 1) * sizeof *vals);
    if (!weights || !used || !acc || !d || !vals)
        fail("out of memory");
    read_weights(wname, path_lines, T, weights, used);
    for (j = 0; j < T; j++) {
        if (!used[j])
            continue;
        read_target(f, j, n, vals);
        for (k = 0; k < n; k++)
            acc[k] += weights[j] * (double)vals[k];
    }
    fclose(f);
    for (k = 0; k < n; k++) {
        d[k] = (float)(0.001 * acc[k]);
        if (d[k] == 0.0f)
            d[k] = 0.0f;
        else
            nonzero++;
        sum += (double)d[k];
    }
    of = fopen(out, "wb");
    if (!of) {
        fprintf(stderr, "error: cannot write %s\n", out);
        exit(2);
    }
    for (k = 0; k < n; k++) {
        uint32_t u;
        unsigned char b[4];

        memcpy(&u, &d[k], 4);
        b[0] = (unsigned char)(u & 0xffu);
        b[1] = (unsigned char)((u >> 8) & 0xffu);
        b[2] = (unsigned char)((u >> 16) & 0xffu);
        b[3] = (unsigned char)((u >> 24) & 0xffu);
        if (fwrite(b, 1, 4, of) != (size_t)4) {
            fclose(of);
            fprintf(stderr, "error: cannot write %s\n", out);
            exit(2);
        }
    }
    if (fclose(of) != 0) {
        fprintf(stderr, "error: cannot write %s\n", out);
        exit(2);
    }
    printf("blend floats=%ld nonzero=%ld sum=%.6f\n", n, nonzero, sum);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2)
        usage();
    if (strcmp(argv[1], "info") == 0) {
        if (argc != 4)
            usage();
        return cmd_info(argv[2], argv[3]);
    }
    if (strcmp(argv[1], "sum") == 0) {
        if (argc != 5)
            usage();
        return cmd_sum(argv[2], argv[3], argv[4]);
    }
    if (strcmp(argv[1], "blend") == 0) {
        if (argc != 6)
            usage();
        return cmd_blend(argv[2], argv[3], argv[4], argv[5]);
    }
    usage();
    return 2;
}
