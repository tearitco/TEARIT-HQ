#define _GNU_SOURCE
/* makehuman_cloth_op - fit a MakeHuman garment ("clothes proxy") onto a body and write it as an OBJ (2026-12-20; hand-written: the free workers produced no file in 25 minutes).
 *   makehuman_cloth_op obj <garment.json> <base.json> <delta|-> <out.obj>
 * Garment vertex k = w0*B[i0] + w1*B[i1] + w2*B[i2] + offset, B = base vertex + delta (the proxy rule of makehuman proxy.py getCoords, as in the JS reference src/js/human/proxy.js updatePositions).
 * The FIRST "vertices":[ "faces":[ "ref_vIdxs":[ "weights":[ "offsets":[ of the garment file are used (the copies in "metadata" come later). Faces are 10 ints: 11,a,b,c,d,material,uv x4.
 * Spec and judge: jobs/mh_cloth.task.txt, jobs/mh_cloth_judge.txt (expected files from an independent node oracle). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static void die(const char *m) { fprintf(stderr, "error: %s\n", m); exit(2); }
static char *slurp(const char *p, size_t *n) {
    FILE *f = fopen(p, "rb"); if (!f) die("cannot read input"); fseek(f, 0, SEEK_END); long s = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)s + 1); if (!b || fread(b, 1, (size_t)s, f) != (size_t)s) die("cannot read input"); b[s] = 0; fclose(f); *n = (size_t)s; return b;
}
/* numbers of the array that starts right after key (e.g. "vertices":[ ), flattened across nested brackets, until the bracket that closes the key's own array */
static double *numbers(const char *txt, const char *key, size_t *count) {
    const char *p = strstr(txt, key); if (!p) die("missing array"); p += strlen(key);
    size_t cap = 1024, n = 0; double *a = malloc(cap * sizeof *a); int depth = 1;
    while (*p && depth > 0) {
        if (*p == '[') { depth++; p++; }
        else if (*p == ']') { depth--; p++; }
        else if ((*p >= '0' && *p <= '9') || *p == '-' || *p == '.') { char *e; double v = strtod(p, &e); if (e == p) { p++; continue; } if (n == cap) { cap *= 2; a = realloc(a, cap * sizeof *a); } a[n++] = v; p = e; }
        else p++;
    }
    if (depth) die("unterminated array");
    *count = n; return a;
}

int main(int argc, char **argv) {
    if (argc != 6 || strcmp(argv[1], "obj")) { fprintf(stderr, "usage: makehuman_cloth_op obj <garment.json> <base.json> <delta|-> <out.obj>\n"); return 2; }
    size_t gl, bl; char *g = slurp(argv[2], &gl), *b = slurp(argv[3], &bl);
    size_t nvv, nf, nr, nw, no, nbv; double *gv = numbers(g, "\"vertices\":[", &nvv), *fc = numbers(g, "\"faces\":[", &nf), *rf = numbers(g, "\"ref_vIdxs\":[", &nr);
    double *wt = numbers(g, "\"weights\":[", &nw), *of = numbers(g, "\"offsets\":[", &no), *bv = numbers(b, "\"vertices\":[", &nbv);
    size_t N = nvv / 3, V = nbv / 3; free(gv);
    if (nr != N * 3 || nw != N * 3 || no != N * 3) die("row count");
    if (strcmp(argv[4], "-")) {
        size_t dl; unsigned char *d = (unsigned char *)slurp(argv[4], &dl); if (dl != V * 12) die("bad delta size");
        for (size_t i = 0; i < V * 3; i++) { uint32_t u = (uint32_t)d[4 * i] | ((uint32_t)d[4 * i + 1] << 8) | ((uint32_t)d[4 * i + 2] << 16) | ((uint32_t)d[4 * i + 3] << 24); float f; memcpy(&f, &u, 4); bv[i] += (double)f; }
    }
    if (nf % 10) die("unsupported face type");
    for (size_t i = 0; i < nf; i += 10) { if ((int)fc[i] != 11) die("unsupported face type"); for (int k = 1; k <= 4; k++) if (fc[i + k] < 0 || (size_t)fc[i + k] >= N) die("bad face index"); }
    for (size_t i = 0; i < N * 3; i++) if (rf[i] < 0 || (size_t)rf[i] >= V) die("bad body index");
    FILE *o = fopen(argv[5], "w"); if (!o) die("cannot write output");
    fprintf(o, "# makehuman cloth vertices=%zu faces=%zu\n", N, nf / 10);
    for (size_t k = 0; k < N; k++) {
        double p[3] = { of[k * 3], of[k * 3 + 1], of[k * 3 + 2] };
        for (int j = 0; j < 3; j++) { size_t bi = (size_t)rf[k * 3 + j]; for (int c = 0; c < 3; c++) p[c] += wt[k * 3 + j] * bv[bi * 3 + c]; }
        fprintf(o, "v %.5f %.5f %.5f\n", p[0], p[1], p[2]);
    }
    for (size_t i = 0; i < nf; i += 10) fprintf(o, "f %d %d %d %d\n", (int)fc[i + 1] + 1, (int)fc[i + 2] + 1, (int)fc[i + 3] + 1, (int)fc[i + 4] + 1);
    fclose(o); printf("cloth vertices=%zu faces=%zu\n", N, nf / 10); return 0;
}
