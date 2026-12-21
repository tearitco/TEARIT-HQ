/* makehuman_grid_op: a uniform spatial GRID over a triangle mesh, the data the GPU triangle path walks (bv_raymarch.frag mesh_ray, bv_gpu_raymarch.c bv_mesh_upload).
 *   makehuman_grid_op build <obj> <res> <out.bin>     res 1..256 = cells along the longest axis
 *   makehuman_grid_op buildm <res> <out.bin> <body.obj> <garment.obj> [<garment.obj> ..]   up to 8 OBJ files in ONE grid; file number = material 0..7 (file format v2: magic 0x4D475232 and, after the cell list, one material byte per triangle padded to 4)
 *   makehuman_grid_op info <grid.bin>
 *   makehuman_grid_op cell <grid.bin> <x> <y> <z>
 * Spec, file format and hand values: jobs/mh_grid.task.txt (judge jobs/mh_grid_judge.txt, oracle from an independent node script). Written by hand 2026-12-20 after the free workers
 * produced no file in 20 minutes. File (little-endian): u32 magic 0x4D475231, nx, ny, nz, ntris, nlist; f32 bmin x y z, cell size; ntris*9 f32; nx*ny*nz * (u32 offset, u32 count); nlist u32. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void die(const char *m) { fprintf(stderr, "error: %s\n", m); exit(2); }
static void put32(unsigned char *p, uint32_t v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24); }
static uint32_t get32(const unsigned char *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static void putf(unsigned char *p, float f) { uint32_t u; memcpy(&u, &f, 4); put32(p, u); }

static void summary(uint32_t nx, uint32_t ny, uint32_t nz, uint32_t nt, uint32_t nl, const unsigned char *cells) {
    uint64_t chk = 0, nc = (uint64_t)nx * ny * nz;
    for (uint64_t i = 0; i < nc; i++) chk = (chk + (i + 1) * (uint64_t)get32(cells + 8 * i + 4)) % 4294967296ULL;
    printf("grid nx=%u ny=%u nz=%u tris=%u list=%u check=%llu\n", nx, ny, nz, nt, nl, (unsigned long long)chk);
}

static unsigned char *slurp(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb"); if (!f) { fprintf(stderr, "error: cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); if (n < 0) die("cannot read");
    unsigned char *b = malloc((size_t)n + 1); if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) die("cannot read");
    fclose(f); b[n] = 0; *len = (size_t)n; return b;
}

/* a grid file read back and checked; returns the header numbers and points into the buffer */
static unsigned char *open_grid(const char *path, uint32_t *nx, uint32_t *ny, uint32_t *nz, uint32_t *nt, uint32_t *nl, const unsigned char **cells) {
    size_t len; unsigned char *b = slurp(path, &len);
    int v2 = len >= 4 && get32(b) == 0x4D475232u;
    if (len < 40 || (get32(b) != 0x4D475231u && !v2)) die("not a grid file");
    *nx = get32(b + 4); *ny = get32(b + 8); *nz = get32(b + 12); *nt = get32(b + 16); *nl = get32(b + 20);
    uint64_t nc = (uint64_t)*nx * *ny * *nz;
    if (!*nx || !*ny || !*nz || nc > (1ULL << 26) || 40 + 36ULL * *nt + 8 * nc + 4ULL * *nl + (v2 ? ((*nt + 3ULL) & ~3ULL) : 0) != len) die("malformed grid file");
    *cells = b + 40 + 36ULL * *nt; return b;
}

static int cmd_build(const char **objps, int nobj, const char *resp, const char *outp) {
    char *e; long res = strtol(resp, &e, 10); if (*e || res < 1 || res > 256) die("bad res");
    unsigned char *M = NULL; size_t cm = 0;      /* material byte per triangle = the number of the OBJ file it came from */
    double *V = NULL; size_t nv = 0, cv = 0; float *T = NULL; size_t nt = 0, ct = 0; unsigned char *txt = NULL;
    for (int oi = 0; oi < nobj; oi++) {
    size_t len; free(txt); txt = slurp(objps[oi], &len); size_t vbase = nv;
    for (char *ln = strtok((char *)txt, "\n"); ln; ln = strtok(NULL, "\n")) {
        if (ln[0] == 'v' && ln[1] == ' ') {
            double x, y, z; if (sscanf(ln + 2, "%lf %lf %lf", &x, &y, &z) != 3) continue;
            if (nv == cv) { cv = cv ? cv * 2 : 1024; V = realloc(V, cv * 3 * sizeof *V); if (!V) die("out of memory"); }
            V[nv * 3] = x; V[nv * 3 + 1] = y; V[nv * 3 + 2] = z; nv++;
        } else if (ln[0] == 'f' && ln[1] == ' ') {
            long q[4] = {0, 0, 0, 0}; int n = sscanf(ln + 2, "%ld %ld %ld %ld", &q[0], &q[1], &q[2], &q[3]); if (n < 3) continue;
            for (int i = 0; i < n; i++) if (q[i] < 1 || (size_t)q[i] > nv - vbase) die("bad face index");
            for (int k = 0; k < (n == 4 ? 2 : 1); k++) {
                long id[3] = { q[0] + (long)vbase, q[k ? 2 : 1] + (long)vbase, q[k ? 3 : 2] + (long)vbase };
                if (nt == ct) { ct = ct ? ct * 2 : 1024; T = realloc(T, ct * 9 * sizeof *T); if (!T) die("out of memory"); }
                if (nt == cm) { cm = ct; M = realloc(M, cm); if (!M) die("out of memory"); }
                M[nt] = (unsigned char)oi;
                for (int i = 0; i < 3; i++) for (int c = 0; c < 3; c++) T[nt * 9 + i * 3 + c] = (float)V[(id[i] - 1) * 3 + c];
                nt++;
            }
        }
    }
    }   /* next OBJ file */
    if (!nv || !nt) die("empty mesh");
    double bmin[3] = { 1e300, 1e300, 1e300 }, bmax[3] = { -1e300, -1e300, -1e300 };
    for (size_t i = 0; i < nv; i++) for (int c = 0; c < 3; c++) { if (V[i * 3 + c] < bmin[c]) bmin[c] = V[i * 3 + c]; if (V[i * 3 + c] > bmax[c]) bmax[c] = V[i * 3 + c]; }
    double ext[3], longest = 0; for (int c = 0; c < 3; c++) { ext[c] = bmax[c] - bmin[c]; if (ext[c] > longest) longest = ext[c]; }
    if (longest <= 0) die("empty mesh");
    double cs = longest / (double)res; long n[3];
    for (int c = 0; c < 3; c++) { n[c] = (long)ceil(ext[c] / cs - 1e-9); if (n[c] < 1) n[c] = 1; }
    uint64_t nc = (uint64_t)n[0] * n[1] * n[2]; if (nc > (1ULL << 26)) die("grid too large");
    /* pass 1: counts per cell, pass 2: fill. The triangle box uses the DOUBLE vertex values, like the spec (the stored floats are the same numbers rounded). */
    uint32_t *cnt = calloc(nc, 4), *off = calloc(nc, 4); if (!cnt || !off) die("out of memory");
    long lo[3], hi[3]; uint64_t nl = 0;
    for (int pass = 0; pass < 2; pass++) {
        uint32_t *fill = NULL, *list = NULL;
        if (pass == 1) { uint32_t s = 0; for (uint64_t i = 0; i < nc; i++) { off[i] = s; s += cnt[i]; } fill = calloc(nc, 4); list = calloc(nl ? nl : 1, 4); if (!fill || !list) die("out of memory"); }
        for (size_t k = 0; k < nt; k++) {
            for (int c = 0; c < 3; c++) {
                double a = T[k * 9 + c], b = T[k * 9 + 3 + c], d = T[k * 9 + 6 + c];
                double tmin = fmin(a, fmin(b, d)), tmax = fmax(a, fmax(b, d));
                lo[c] = (long)floor((tmin - bmin[c]) / cs); hi[c] = (long)floor((tmax - bmin[c]) / cs);
                if (lo[c] < 0) lo[c] = 0;
                if (hi[c] < 0) hi[c] = 0;
                if (lo[c] > n[c] - 1) lo[c] = n[c] - 1;
                if (hi[c] > n[c] - 1) hi[c] = n[c] - 1;
            }
            for (long z = lo[2]; z <= hi[2]; z++) for (long y = lo[1]; y <= hi[1]; y++) for (long x = lo[0]; x <= hi[0]; x++) {
                uint64_t ci = (uint64_t)x + (uint64_t)n[0] * ((uint64_t)y + (uint64_t)n[1] * z);
                if (pass == 0) { cnt[ci]++; nl++; } else list[off[ci] + fill[ci]++] = (uint32_t)k;
            }
        }
        if (pass == 1) {
            int v2 = nobj > 1; size_t total = 40 + 36 * nt + 8 * nc + 4 * nl + (v2 ? (nt + 3) & ~(size_t)3 : 0); unsigned char *o = calloc(total, 1); if (!o) die("out of memory");
            put32(o, v2 ? 0x4D475232u : 0x4D475231u); put32(o + 4, (uint32_t)n[0]); put32(o + 8, (uint32_t)n[1]); put32(o + 12, (uint32_t)n[2]); put32(o + 16, (uint32_t)nt); put32(o + 20, (uint32_t)nl);
            putf(o + 24, (float)bmin[0]); putf(o + 28, (float)bmin[1]); putf(o + 32, (float)bmin[2]); putf(o + 36, (float)cs);
            unsigned char *p = o + 40; for (size_t i = 0; i < nt * 9; i++, p += 4) putf(p, T[i]);
            for (uint64_t i = 0; i < nc; i++, p += 8) { put32(p, off[i]); put32(p + 4, cnt[i]); }
            for (uint64_t i = 0; i < nl; i++, p += 4) put32(p, list[i]);
            if (v2) memcpy(p, M, nt);      /* the trailer: one material byte per triangle, the padding stays 0 */
            FILE *f = fopen(outp, "wb"); if (!f || fwrite(o, 1, total, f) != total || fclose(f)) die("cannot write output");
            summary((uint32_t)n[0], (uint32_t)n[1], (uint32_t)n[2], (uint32_t)nt, (uint32_t)nl, o + 40 + 36 * nt);
            free(o); free(fill); free(list);
        }
    }
    free(cnt); free(off); free(V); free(T); free(txt); free(M);
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 5 && !strcmp(argv[1], "build")) return cmd_build((const char **)&argv[2], 1, argv[3], argv[4]);
    if (argc >= 6 && argc <= 12 && !strcmp(argv[1], "buildm")) return cmd_build((const char **)&argv[4], argc - 4, argv[2], argv[3]);   /* buildm <res> <out> <body.obj> <garment.obj> [..]: material = the file number (v2 file) */
    uint32_t nx, ny, nz, nt, nl; const unsigned char *cells;
    if (argc == 3 && !strcmp(argv[1], "info")) { open_grid(argv[2], &nx, &ny, &nz, &nt, &nl, &cells); summary(nx, ny, nz, nt, nl, cells); return 0; }
    if (argc == 6 && !strcmp(argv[1], "cell")) {
        unsigned char *b = open_grid(argv[2], &nx, &ny, &nz, &nt, &nl, &cells); char *e1, *e2, *e3;
        long x = strtol(argv[3], &e1, 10), y = strtol(argv[4], &e2, 10), z = strtol(argv[5], &e3, 10);
        if (*e1 || *e2 || *e3 || x < 0 || y < 0 || z < 0 || x >= (long)nx || y >= (long)ny || z >= (long)nz) die("cell outside the grid");
        uint64_t ci = (uint64_t)x + (uint64_t)nx * ((uint64_t)y + (uint64_t)ny * z); uint32_t off = get32(cells + 8 * ci), cnt = get32(cells + 8 * ci + 4);
        const unsigned char *list = cells + 8 * (uint64_t)nx * ny * nz;
        if ((uint64_t)off + cnt > nl) die("malformed grid file");
        printf("cell %ld %ld %ld:", x, y, z); for (uint32_t i = 0; i < cnt; i++) printf(" %u", get32(list + 4 * (uint64_t)(off + i))); printf("\n");
        free(b); return 0;
    }
    fprintf(stderr, "usage: makehuman_grid_op build <obj> <res> <out.bin> | info <grid.bin> | cell <grid.bin> <x> <y> <z>\n");
    return 2;
}
