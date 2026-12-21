/* obj_fit_op - fit a Wavefront OBJ into the page box (2026-12-21; free workers failed this job twice, written by hand against jobs/obj_fit_judge.txt).
 *   obj_fit_op fit <in.obj> <out.obj> <size>
 * The longest side of the bounding box (x, y, z) becomes <size>; x and z are centred, the lowest y goes to 0 (Y is up).
 * Reads `v x y z` and `f` rows (items 3, 3/1, 3/1/2, 3//2; faces with more than 3 items become a fan); everything else is ignored.
 * Writes only `v %.6f %.6f %.6f` and `f a b c`. stdout: fit vertices=V triangles=T scale=S. Errors: stderr, exit 2, no output file. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void die(const char *m) { fprintf(stderr, "error: %s\n", m); exit(2); }

int main(int argc, char **argv) {
    if (argc != 5 || strcmp(argv[1], "fit")) die("usage: obj_fit_op fit <in.obj> <out.obj> <size>");
    char *end;
    double size = strtod(argv[4], &end);
    if (end == argv[4] || *end || !(size > 0)) die("size must be a number > 0");
    FILE *in = fopen(argv[2], "r");
    if (!in) die("cannot read the input");
    double *v = NULL;
    long nv = 0, cap = 0;
    long *tri = NULL, nt = 0, tcap = 0;
    char *ln = NULL;
    size_t lc = 0;
    while (getline(&ln, &lc, in) > 0) {
        if (ln[0] == 'v' && (ln[1] == ' ' || ln[1] == '\t')) {
            double x, y, z;
            if (sscanf(ln + 2, "%lf %lf %lf", &x, &y, &z) != 3) die("bad vertex row");
            if (nv + 1 > cap) {
                cap = cap ? cap * 2 : 1024;
                v = realloc(v, (size_t)cap * 3 * sizeof *v);
                if (!v) die("out of memory");
            }
            v[nv * 3] = x; v[nv * 3 + 1] = y; v[nv * 3 + 2] = z;
            nv++;
        } else if (ln[0] == 'f' && (ln[1] == ' ' || ln[1] == '\t')) {
            long idx[64];
            int n = 0;
            char *p = ln + 2;
            while (*p) {
                while (*p == ' ' || *p == '\t') p++;
                if (*p == '\n' || *p == '\r' || !*p) break;
                char *e;
                long a = strtol(p, &e, 10);
                if (e == p) die("bad face item");
                if (n >= 64) die("face with too many items");
                idx[n++] = a;
                p = e;
                while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') p++;
            }
            if (n < 3) die("a face needs at least 3 items");
            for (int k = 1; k + 1 < n; k++) {
                if (nt + 1 > tcap) {
                    tcap = tcap ? tcap * 2 : 1024;
                    tri = realloc(tri, (size_t)tcap * 3 * sizeof *tri);
                    if (!tri) die("out of memory");
                }
                tri[nt * 3] = idx[0]; tri[nt * 3 + 1] = idx[k]; tri[nt * 3 + 2] = idx[k + 1];
                nt++;
            }
        }
    }
    free(ln);
    fclose(in);
    if (nv < 1) die("no vertices");
    for (long i = 0; i < nt * 3; i++) {
        if (tri[i] < 1 || tri[i] > nv) die("face index out of range (negative indices are not supported)");
    }
    double lo[3], hi[3];
    for (int c = 0; c < 3; c++) {
        lo[c] = hi[c] = v[c];
    }
    for (long i = 1; i < nv; i++) {
        for (int c = 0; c < 3; c++) {
            if (v[i * 3 + c] < lo[c]) lo[c] = v[i * 3 + c];
            if (v[i * 3 + c] > hi[c]) hi[c] = v[i * 3 + c];
        }
    }
    double ext = hi[0] - lo[0];
    if (hi[1] - lo[1] > ext) ext = hi[1] - lo[1];
    if (hi[2] - lo[2] > ext) ext = hi[2] - lo[2];
    if (!(ext > 0)) die("the model has no extent");
    double sc = size / ext, cx = (lo[0] + hi[0]) / 2, cz = (lo[2] + hi[2]) / 2;
    FILE *out = fopen(argv[3], "w");
    if (!out) die("cannot write the output");
    for (long i = 0; i < nv; i++) fprintf(out, "v %.6f %.6f %.6f\n", (v[i * 3] - cx) * sc, (v[i * 3 + 1] - lo[1]) * sc, (v[i * 3 + 2] - cz) * sc);
    for (long i = 0; i < nt; i++) fprintf(out, "f %ld %ld %ld\n", tri[i * 3], tri[i * 3 + 1], tri[i * 3 + 2]);
    if (fclose(out)) die("cannot write the output");
    printf("fit vertices=%ld triangles=%ld scale=%.6f\n", nv, nt, sc);
    return 0;
}
