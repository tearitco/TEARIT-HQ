#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <ctype.h>

typedef struct {
    size_t start;
    size_t len;
    size_t next;
} Line;

static Line next_line(const unsigned char *buf, size_t len, size_t pos) {
    Line l;
    size_t p = pos;
    l.start = pos;
    while (p < len && buf[p] != '\n' && buf[p] != '\r') p++;
    l.len = p - pos;
    if (p < len) {
        if (buf[p] == '\r' && p + 1 < len && buf[p + 1] == '\n') l.next = p + 2;
        else l.next = p + 1;
    } else {
        l.next = len;
    }
    return l;
}

static int parse_u64(const char *s, unsigned long long *out) {
    unsigned long long v = 0;
    const unsigned char *p = (const unsigned char *)s;
    if (!s || !*s) return 0;
    while (*p) {
        unsigned d;
        if (*p < '0' || *p > '9') return 0;
        d = (unsigned)(*p - '0');
        if (v > (ULLONG_MAX - d) / 10ULL) return 0;
        v = v * 10ULL + d;
        p++;
    }
    *out = v;
    return 1;
}

static int parse_double_strict(const char *s, double *out) {
    char *end = NULL;
    double v;
    if (!s || !*s) return 0;
    if (isspace((unsigned char)s[0])) return 0;
    errno = 0;
    v = strtod(s, &end);
    if (end == s) return 0;
    if (*end != '\0') return 0;
    if (!isfinite(v)) return 0;
    *out = v;
    return 1;
}

static unsigned char *read_all(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    size_t cap = 65536, len = 0;
    unsigned char *buf;
    if (!f) return NULL;
    buf = (unsigned char *)malloc(cap);
    if (!buf) { fclose(f); return NULL; }
    for (;;) {
        size_t n;
        if (len == cap) {
            unsigned char *nb;
            if (cap > SIZE_MAX / 2) { free(buf); fclose(f); return NULL; }
            cap *= 2;
            nb = (unsigned char *)realloc(buf, cap);
            if (!nb) { free(buf); fclose(f); return NULL; }
            buf = nb;
        }
        n = fread(buf + len, 1, cap - len, f);
        len += n;
        if (n == 0) {
            if (ferror(f)) { free(buf); fclose(f); return NULL; }
            break;
        }
    }
    fclose(f);
    *out_len = len;
    return buf;
}

int main(int argc, char **argv) {
    unsigned long long nval, rval, slot;
    double lat, lon;
    int N;
    double R, c, x, y, dist;
    int onball;
    long long ix = 0, iy = 0;
    size_t flen = 0, pos = 0;
    unsigned char *buf;
    int found = 0;
    size_t target_start = 0, target_end = 0;
    unsigned long long old_floor = 0;
    int target_found = 0;
    int r, q;
    FILE *out;
    char numbuf[32];
    int nlen;
    int werr = 0;

    if (argc != 8) return 2;
    if (!parse_u64(argv[3], &nval)) return 2;
    if (!parse_u64(argv[4], &rval)) return 2;
    if (!parse_u64(argv[7], &slot)) return 2;
    if (nval < 1 || nval > (unsigned long long)INT_MAX) return 2;
    if (!parse_double_strict(argv[5], &lat)) return 2;
    if (!parse_double_strict(argv[6], &lon)) return 2;
    if (lat < -90.0 || lat > 90.0) return 2;
    if (lon < -180.0 || lon > 180.0) return 2;

    N = (int)nval;
    R = (double)rval;

    buf = read_all(argv[1], &flen);
    if (!buf) return 2;

    while (pos < flen) {
        Line l = next_line(buf, flen, pos);
        if (l.len == 5 && memcmp(buf + l.start, "cells", 5) == 0) {
            found = 1;
            pos = l.next;
            break;
        }
        {
            size_t i;
            int eq = 0;
            if (l.len == 0) { free(buf); return 2; }
            for (i = 0; i < l.len; i++) {
                if (buf[l.start + i] == '=') {
                    if (i == 0) { free(buf); return 2; }
                    eq = 1;
                    break;
                }
            }
            if (!eq) { free(buf); return 2; }
        }
        pos = l.next;
    }
    if (!found) { free(buf); return 2; }

    c = (double)(N - 1) / 2.0;
    x = c + (lon / 180.0) * R;
    y = c - (lat / 90.0) * R;
    dist = hypot(x - c, y - c);
    onball = (dist <= R);
    if (onball) {
        double fx = floor(x + 0.5);
        double fy = floor(y + 0.5);
        if (fx < 0.0 || fx >= (double)N || fy < 0.0 || fy >= (double)N) {
            onball = 0;
        } else {
            ix = (long long)fx;
            iy = (long long)fy;
        }
    }

    for (r = 0; r < N; r++) {
        Line l;
        size_t i = 0;
        if (pos >= flen) { free(buf); return 2; }
        l = next_line(buf, flen, pos);
        pos = l.next;
        for (q = 0; q < N; q++) {
            size_t ts, te, comma, k;
            unsigned long long fv = 0, wv = 0;
            if (i >= l.len) { free(buf); return 2; }
            ts = i;
            while (i < l.len && buf[l.start + i] != ' ') i++;
            te = i;
            if (te == ts) { free(buf); return 2; }
            comma = ts;
            while (comma < te && buf[l.start + comma] != ',') comma++;
            if (comma == ts || comma >= te || comma == te - 1) { free(buf); return 2; }
            for (k = ts; k < comma; k++) {
                unsigned char ch = buf[l.start + k];
                unsigned d;
                if (ch < '0' || ch > '9') { free(buf); return 2; }
                d = (unsigned)(ch - '0');
                if (fv > (ULLONG_MAX - d) / 10ULL) { free(buf); return 2; }
                fv = fv * 10ULL + d;
            }
            {   /* hand fix 2026-12-20: a LAND cell is "floor,wall,depth" (26612 tokens in planet alpha); the third number is checked and kept as it is */
                size_t c2 = comma + 1;
                while (c2 < te && buf[l.start + c2] != ',') c2++;
                for (k = comma + 1; k < c2; k++) {
                    unsigned char ch = buf[l.start + k];
                    unsigned d;
                    if (ch < '0' || ch > '9') { free(buf); return 2; }
                    d = (unsigned)(ch - '0');
                    if (wv > (ULLONG_MAX - d) / 10ULL) { free(buf); return 2; }
                    wv = wv * 10ULL + d;
                }
                if (c2 < te) {
                    if (c2 + 1 >= te) { free(buf); return 2; }
                    for (k = c2 + 1; k < te; k++)
                        if (buf[l.start + k] < '0' || buf[l.start + k] > '9') { free(buf); return 2; }
                }
            }
            if (onball && r == (int)iy && q == (int)ix) {
                target_start = l.start + ts;
                target_end = l.start + comma;
                old_floor = fv;
                target_found = 1;
            }
            if (q < N - 1) {
                if (i >= l.len || buf[l.start + i] != ' ') { free(buf); return 2; }
                i++;
                if (i >= l.len || buf[l.start + i] == ' ') { free(buf); return 2; }
            }
        }
        if (i != l.len) { free(buf); return 2; }
    }
    if (pos != flen) { free(buf); return 2; }

    if (!onball) { free(buf); return 3; }
    if (!target_found) { free(buf); return 2; }

    out = fopen(argv[2], "wb");
    if (!out) { free(buf); return 2; }
    nlen = snprintf(numbuf, sizeof numbuf, "%llu", slot);
    if (nlen < 0 || (size_t)nlen >= sizeof numbuf) {
        fclose(out);
        free(buf);
        return 2;
    }
    if (fwrite(buf, 1, target_start, out) != target_start) werr = 1;
    if (!werr && fwrite(numbuf, 1, (size_t)nlen, out) != (size_t)nlen) werr = 1;
    if (!werr && fwrite(buf + target_end, 1, flen - target_end, out) != flen - target_end) werr = 1;
    if (ferror(out)) werr = 1;
    if (fclose(out) != 0) werr = 1;
    if (werr) { free(buf); return 2; }

    printf("MARK %lld %lld %llu %llu\n", ix, iy, old_floor, slot);
    free(buf);
    return 0;
}
