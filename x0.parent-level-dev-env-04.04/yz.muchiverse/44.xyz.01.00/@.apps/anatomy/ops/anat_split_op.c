#define _GNU_SOURCE
/* anat_split_op - break a big anatomy OBJ (Z-Anatomy, one `g <name>` group per structure) into BUNDLES of decimated, NAMED structures, and put chosen structures back together (2026-12-20).
 * The same idea as the MakeHuman targets (makehuman-targets: 1258 morph files -> 13 bundles): a data package may not exceed 600 files (App Store cap), and a page wants one structure or one
 * system at a time, not 1.1 GB.
 *   anat_split_op split <in.obj> <outdir> <system> <scale> <cx> <miny> <cz> <kdiv> <mincell> <bundle_bytes>
 *       every input vertex becomes ((x-cx)*scale, (y-miny)*scale-8.45, (z-cz)*scale) (the MakeHuman frame: height about 17 units, feet at y=-8.45). EACH structure is decimated by vertex clustering
 *       with its OWN cell = max(mincell, longest side / kdiv): a thin nerve keeps its shape, a big bone gets coarse. Writes <outdir>/<system>_NN.pdl (a new bundle after <bundle_bytes>) and APPENDS rows to
 *       <outdir>/index.pdl. Bundle record:   STRUCT | <name> | <nverts> | <nfaces>   then `v x y z` rows, then `f a b c` rows (1-based, local to the record).
 *       Index row:   S | <name> | <bundle file> | <system> | <nverts> | <nfaces> | minx | miny | minz | maxx | maxy | maxz
 *   anat_split_op load <dir> <system> <out.obj> <cutx|none>
 *       every structure of <system> from the index, merged into ONE OBJ; with a number, only triangles whose centroid has x <= cutx are kept (the midline cut, applied at load time so the data stays whole).
 *   anat_split_op list <dir> [<system>]      one line per index row (name, system, verts, faces)
 * OBJ input: all `v` lines first, then `g name` groups of `f` lines (a, a/b, a//c forms; polygons are fanned; negative indices refused). Prints one summary line. Exit 2 on error.
 * Names must not contain a bar. A structure with no triangle left after clustering is not written. Streams: vertices are kept as floats (1.2 million vertices = 14 MB). */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void die(const char *m) { fprintf(stderr, "error: %s\n", m); exit(2); }
static void *xr(void *p, size_t n) { p = realloc(p, n ? n : 1); if (!p) die("out of memory"); return p; }

/* ---- split ---- */
static float *V; static size_t nv, cv;
static int32_t (*T)[3]; static size_t nt, ct;                  /* the triangles of the group being collected (GLOBAL vertex indices) */
static char gname[256];
static FILE *bf; static int bno; static size_t bbytes, bcap; static char *odir, *sysn; static FILE *idx;
static double SC, CX, MY, CZ, KDIV, MINC; static size_t kept_structs, kept_tris, in_tris;
static char bname[300];

static void open_bundle(void) {
    if (bf) fclose(bf);
    snprintf(bname, sizeof bname, "%s_%02d.pdl", sysn, bno++); char p[1100]; snprintf(p, sizeof p, "%s/%s", odir, bname);
    bf = fopen(p, "w"); if (!bf) die("cannot write bundle"); bbytes = (size_t)fprintf(bf, "# anatomy bundle: decimated named structures (Z-Anatomy / BodyParts3D derived, CC BY-SA); see the package README\n");
}

static void flush_group(void) {
    if (!gname[0] || !nt) { nt = 0; return; }
    in_tris += nt;
    /* used vertices and the bounding box in the output frame */
    int32_t *loc = xr(NULL, nv * sizeof *loc); for (size_t i = 0; i < nv; i++) loc[i] = -1;
    double lo[3] = { 1e300, 1e300, 1e300 }, hi[3] = { -1e300, -1e300, -1e300 };
    for (size_t t = 0; t < nt; t++) for (int k = 0; k < 3; k++) {
        int32_t g = T[t][k]; if (loc[g] >= 0) continue; loc[g] = 0;
        double q[3] = { (V[g * 3] - CX) * SC, (V[g * 3 + 1] - MY) * SC - 8.45, (V[g * 3 + 2] - CZ) * SC };
        for (int c = 0; c < 3; c++) { if (q[c] < lo[c]) lo[c] = q[c]; if (q[c] > hi[c]) hi[c] = q[c]; }
    }
    double ext = fmax(hi[0] - lo[0], fmax(hi[1] - lo[1], hi[2] - lo[2])), cell = fmax(MINC, ext / KDIV);
    /* cluster: sort-free open hashing on (ix,iy,iz) */
    size_t hs = 1; while (hs < nt * 3 * 2 + 16) hs <<= 1;
    uint64_t *hk = xr(NULL, hs * sizeof *hk); int32_t *hv = xr(NULL, hs * sizeof *hv); memset(hk, 0, hs * sizeof *hk);
    double *sx = NULL, *sy = NULL, *sz = NULL; uint32_t *sn = NULL; size_t ncl = 0, ccl = 0;
    for (size_t i = 0; i < nv; i++) if (loc[i] == 0) {
        double q[3] = { (V[i * 3] - CX) * SC, (V[i * 3 + 1] - MY) * SC - 8.45, (V[i * 3 + 2] - CZ) * SC };
        int64_t ix = (int64_t)floor((q[0] - lo[0]) / cell), iy = (int64_t)floor((q[1] - lo[1]) / cell), iz = (int64_t)floor((q[2] - lo[2]) / cell);
        uint64_t key = (((uint64_t)ix & 0x1FFFFF) | (((uint64_t)iy & 0x1FFFFF) << 21) | (((uint64_t)iz & 0x1FFFFF) << 42)) + 1;
        size_t h = (size_t)((key * 0x9E3779B97F4A7C15ULL) >> 24) & (hs - 1);
        while (hk[h] && hk[h] != key) h = (h + 1) & (hs - 1);
        if (!hk[h]) { hk[h] = key; hv[h] = (int32_t)ncl; if (ncl == ccl) { ccl = ccl ? ccl * 2 : 256; sx = xr(sx, ccl * sizeof *sx); sy = xr(sy, ccl * sizeof *sy); sz = xr(sz, ccl * sizeof *sz); sn = xr(sn, ccl * sizeof *sn); } sx[ncl] = sy[ncl] = sz[ncl] = 0; sn[ncl] = 0; ncl++; }
        int32_t id = hv[h]; sx[id] += q[0]; sy[id] += q[1]; sz[id] += q[2]; sn[id]++; loc[i] = id + 1;      /* loc: cluster id + 1 */
    }
    int32_t (*R)[3] = xr(NULL, nt * sizeof *R); size_t nr = 0; int32_t *nid = xr(NULL, ncl * sizeof *nid); for (size_t i = 0; i < ncl; i++) nid[i] = -1;
    for (size_t t = 0; t < nt; t++) {
        int32_t a = loc[T[t][0]] - 1, b = loc[T[t][1]] - 1, c = loc[T[t][2]] - 1; if (a == b || b == c || a == c) continue;
        R[nr][0] = a; R[nr][1] = b; R[nr][2] = c; nr++; nid[a] = nid[b] = nid[c] = 0;
    }
    if (nr) {
        size_t nvk = 0; for (size_t i = 0; i < ncl; i++) if (nid[i] == 0) nvk++;
        size_t est = 64 + nvk * 30 + nr * 24;
        if (!bf || bbytes + est > bcap) { if (bf && bbytes > 100) open_bundle(); else if (!bf) open_bundle(); }
        bbytes += (size_t)fprintf(bf, "STRUCT | %s | %zu | %zu\n", gname, nvk, nr);
        size_t w = 0; double mn[3] = { 1e300, 1e300, 1e300 }, mx[3] = { -1e300, -1e300, -1e300 };
        for (size_t i = 0; i < ncl; i++) if (nid[i] == 0) {
            nid[i] = (int32_t)w++; double p[3] = { sx[i] / sn[i], sy[i] / sn[i], sz[i] / sn[i] };
            for (int c = 0; c < 3; c++) { if (p[c] < mn[c]) mn[c] = p[c]; if (p[c] > mx[c]) mx[c] = p[c]; }
            bbytes += (size_t)fprintf(bf, "v %.4f %.4f %.4f\n", p[0], p[1], p[2]);
        }
        for (size_t t = 0; t < nr; t++) bbytes += (size_t)fprintf(bf, "f %d %d %d\n", nid[R[t][0]] + 1, nid[R[t][1]] + 1, nid[R[t][2]] + 1);
        fprintf(idx, "S | %s | %s | %s | %zu | %zu | %.4f | %.4f | %.4f | %.4f | %.4f | %.4f\n", gname, bname, sysn, nvk, nr, mn[0], mn[1], mn[2], mx[0], mx[1], mx[2]);
        kept_structs++; kept_tris += nr;
    }
    free(loc); free(hk); free(hv); free(sx); free(sy); free(sz); free(sn); free(R); free(nid); nt = 0;
}

static int cmd_split(char **a) {
    FILE *f = fopen(a[0], "r"); if (!f) die("cannot read input"); odir = a[1]; sysn = a[2];
    SC = atof(a[3]); CX = atof(a[4]); MY = atof(a[5]); CZ = atof(a[6]); KDIV = atof(a[7]); MINC = atof(a[8]); bcap = (size_t)atof(a[9]);
    if (SC <= 0 || KDIV < 1 || MINC < 0 || bcap < 1000) die("bad number");
    char p[1100]; snprintf(p, sizeof p, "%s/index.pdl", odir); idx = fopen(p, "a"); if (!idx) die("cannot write index (does the output folder exist?)");
    char *ln = NULL; size_t lc = 0; ssize_t ll;
    while ((ll = getline(&ln, &lc, f)) > 0) {
        if (ln[0] == 'v' && ln[1] == ' ') {
            double x, y, z; if (sscanf(ln + 2, "%lf %lf %lf", &x, &y, &z) != 3) continue;
            if (nv == cv) { cv = cv ? cv * 2 : 4096; V = xr(V, cv * 3 * sizeof *V); }
            V[nv * 3] = (float)x; V[nv * 3 + 1] = (float)y; V[nv * 3 + 2] = (float)z; nv++;
        } else if (ln[0] == 'g' && ln[1] == ' ') {
            flush_group(); ln[strcspn(ln, "\r\n")] = 0; snprintf(gname, sizeof gname, "%s", ln + 2); for (char *c = gname; *c; c++) if (*c == '|') *c = '/';
        } else if (ln[0] == 'f' && ln[1] == ' ') {
            long idxs[64]; int n = 0; char *q = ln + 2;
            while (*q && n < 64) {
                while (*q == 32 || *q == 9) q++;
                if (*q == 10 || *q == 13 || !*q) break;
                char *e; long v = strtol(q, &e, 10); if (e == q) break;
                if (v < 1 || (size_t)v > nv) die("bad face index (negative or out of range)");
                idxs[n++] = v - 1; q = e; while (*q && *q != 32 && *q != 9 && *q != 10 && *q != 13) q++;
            }
            for (int k = 1; k + 1 < n; k++) { if (nt == ct) { ct = ct ? ct * 2 : 4096; T = xr(T, ct * sizeof *T); } T[nt][0] = (int32_t)idxs[0]; T[nt][1] = (int32_t)idxs[k]; T[nt][2] = (int32_t)idxs[k + 1]; nt++; }
        }
    }
    flush_group(); free(ln); fclose(f); if (bf) fclose(bf); if (fclose(idx)) die("cannot write index");
    if (!nv) die("no vertices");
    printf("split structures=%zu faces=%zu from=%zu bundles=%d\n", kept_structs, kept_tris, in_tris, bno); return 0;
}

/* ---- load / list ---- */
typedef struct { char name[256], bundle[300], sys[64]; size_t nv, nf; } Row;
static Row *R; static size_t nrow;
static void read_index(const char *dir) {
    char p[1100]; snprintf(p, sizeof p, "%s/index.pdl", dir); FILE *f = fopen(p, "r"); if (!f) die("no index.pdl in that folder");
    char ln[1024]; size_t cr = 0;
    while (fgets(ln, sizeof ln, f)) {
        if (ln[0] != 'S') continue;
        char *fld[12]; int k = 0; char *c = ln;
        while (k < 12) { fld[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; }
        if (k < 6) continue;
        if (nrow == cr) { cr = cr ? cr * 2 : 256; R = xr(R, cr * sizeof *R); }
        Row *o = &R[nrow++]; snprintf(o->name, sizeof o->name, "%s", fld[1]); snprintf(o->bundle, sizeof o->bundle, "%s", fld[2]); snprintf(o->sys, sizeof o->sys, "%s", fld[3]); o->nv = (size_t)atol(fld[4]); o->nf = (size_t)atol(fld[5]);
    }
    fclose(f);
}
static int cmd_list(char **a, int n) { read_index(a[0]); size_t m = 0; for (size_t i = 0; i < nrow; i++) if (n < 2 || !strcmp(R[i].sys, a[1])) { printf("%s | %s | %zu | %zu\n", R[i].name, R[i].sys, R[i].nv, R[i].nf); m++; } fprintf(stderr, "rows=%zu\n", m); return 0; }

/* <list> is one system or several joined by commas (load visceral,cardiovascular: organs and vessels into one OBJ, one colour slot) */
static int sysin(const char *list, const char *s) {
    size_t n = strlen(s);
    for (const char *p = list; *p;) {
        const char *e = strchr(p, 44);
        size_t l = e ? (size_t)(e - p) : strlen(p);
        if (l == n && !strncmp(p, s, n)) return 1;
        p += l + (e ? 1 : 0);
    }
    return 0;
}

static int cmd_load(char **a) {
    const char *dir = a[0], *sys = a[1]; int cut = strcmp(a[3], "none") != 0; double cutx = cut ? atof(a[3]) : 0;
    int zc = a[4] && strcmp(a[4], "none") != 0; double maxz = zc ? atof(a[4]) : 0;      /* optional: also drop the triangles whose centroid z is above maxz (the FRONT layer of a system: a dissection seen from the front) */ read_index(dir);
    FILE *o = fopen(a[2], "w"); if (!o) die("cannot write output");
    size_t outv = 0, outf = 0, base = 0, dropped = 0; size_t nstruct = 0;
    /* bundles in index order, each read once; structures of the system are taken when their STRUCT line matches an index row of that system */
    char done[64][300]; int nd = 0;
    for (size_t i = 0; i < nrow; i++) {
        if (!sysin(sys, R[i].sys)) continue;
        int seen = 0;
        for (int d = 0; d < nd; d++) if (!strcmp(done[d], R[i].bundle)) seen = 1;
        if (seen) continue;
        if (nd < 64) snprintf(done[nd++], 300, "%s", R[i].bundle);
        char p[1100]; snprintf(p, sizeof p, "%s/%s", dir, R[i].bundle); FILE *b = fopen(p, "r"); if (!b) die("a bundle named in the index is missing");
        char ln[256]; double (*pv)[3] = NULL; size_t cpv = 0, npv = 0; int in = 0;
        while (fgets(ln, sizeof ln, b)) {
            if (!strncmp(ln, "STRUCT | ", 9)) {
                char *nm = ln + 9, *e = strstr(nm, " | "); if (!e) continue; *e = 0; in = 0; npv = 0;
                for (size_t j = 0; j < nrow; j++) if (sysin(sys, R[j].sys) && !strcmp(R[j].name, nm) && !strcmp(R[j].bundle, R[i].bundle)) { in = 1; break; }
                if (in) {
                    nstruct++; base = outv;      /* face numbers in a record are local: the structure starts after the vertices already written */
                    fprintf(o, "g %s\n", nm);
                }
            } else if (in && ln[0] == 'v') {
                double x, y, z; if (sscanf(ln + 2, "%lf %lf %lf", &x, &y, &z) != 3) continue;
                if (npv == cpv) { cpv = cpv ? cpv * 2 : 256; pv = xr(pv, cpv * sizeof *pv); } pv[npv][0] = x; pv[npv][1] = y; pv[npv][2] = z; npv++;
                fprintf(o, "v %.4f %.4f %.4f\n", x, y, z); outv++;
            } else if (in && ln[0] == 'f') {
                long a1, b1, c1; if (sscanf(ln + 2, "%ld %ld %ld", &a1, &b1, &c1) != 3 || a1 < 1 || b1 < 1 || c1 < 1 || (size_t)a1 > npv || (size_t)b1 > npv || (size_t)c1 > npv) die("bad face in a bundle");
                if (cut) { double mx = (pv[a1 - 1][0] + pv[b1 - 1][0] + pv[c1 - 1][0]) / 3.0; if (mx > cutx) { dropped++; continue; } }
                if (zc) { double mz = (pv[a1 - 1][2] + pv[b1 - 1][2] + pv[c1 - 1][2]) / 3.0; if (mz > maxz) { dropped++; continue; } }
                fprintf(o, "f %zu %zu %zu\n", base + (size_t)a1, base + (size_t)b1, base + (size_t)c1); outf++;
            }
        }
        free(pv); fclose(b);
    }
    if (fclose(o)) die("cannot write output");
    printf("load structures=%zu vertices=%zu faces=%zu cut_dropped=%zu\n", nstruct, outv, outf, dropped); return 0;
}

/* keepx <in.obj> <out.obj> <minx>: the other half of a showpiece. Keeps the triangles (any polygon is fanned) whose centroid x is >= minx, compacts the vertices, drops normals and uvs. Prints  keepx vertices=<n> faces=<m> dropped=<d>. */
static int cmd_keepx(char **a) {
    FILE *f = fopen(a[0], "r");
    if (!f) die("cannot read input");
    double minx = atof(a[2]);
    float *v = NULL; size_t nv2 = 0, cv2 = 0;
    int32_t (*t)[3] = NULL; size_t nt2 = 0, ct2 = 0, dropped2 = 0;
    char *ln = NULL; size_t lc = 0; ssize_t ll;
    while ((ll = getline(&ln, &lc, f)) > 0) {
        if (ln[0] == 118 && ln[1] == 32) {
            double x, y, z;
            if (sscanf(ln + 2, "%lf %lf %lf", &x, &y, &z) != 3) continue;
            if (nv2 == cv2) { cv2 = cv2 ? cv2 * 2 : 4096; v = xr(v, cv2 * 3 * sizeof *v); }
            v[nv2 * 3] = (float)x; v[nv2 * 3 + 1] = (float)y; v[nv2 * 3 + 2] = (float)z; nv2++;
        } else if (ln[0] == 102 && ln[1] == 32) {
            long ix[64]; int n = 0; char *q = ln + 2;
            while (*q && n < 64) {
                while (*q == 32 || *q == 9) q++;
                if (*q == 10 || *q == 13 || !*q) break;
                char *e; long id = strtol(q, &e, 10);
                if (e == q) break;
                if (id < 1 || (size_t)id > nv2) die("bad face index (negative or out of range)");
                ix[n++] = id - 1; q = e;
                while (*q && *q != 32 && *q != 9 && *q != 10 && *q != 13) q++;
            }
            for (int k = 1; k + 1 < n; k++) {
                double cx = (v[ix[0] * 3] + v[ix[k] * 3] + v[ix[k + 1] * 3]) / 3.0;
                if (cx < minx) { dropped2++; continue; }
                if (nt2 == ct2) { ct2 = ct2 ? ct2 * 2 : 4096; t = xr(t, ct2 * sizeof *t); }
                t[nt2][0] = (int32_t)ix[0]; t[nt2][1] = (int32_t)ix[k]; t[nt2][2] = (int32_t)ix[k + 1]; nt2++;
            }
        }
    }
    free(ln); fclose(f);
    int32_t *map = xr(NULL, (nv2 ? nv2 : 1) * sizeof *map);
    for (size_t i = 0; i < nv2; i++) map[i] = -1;
    for (size_t i = 0; i < nt2; i++) for (int k = 0; k < 3; k++) map[t[i][k]] = 0;
    FILE *o = fopen(a[1], "w");
    if (!o) die("cannot write output");
    size_t w = 0;
    for (size_t i = 0; i < nv2; i++) if (map[i] == 0) { map[i] = (int32_t)w++; fprintf(o, "v %.4f %.4f %.4f\n", v[i * 3], v[i * 3 + 1], v[i * 3 + 2]); }
    for (size_t i = 0; i < nt2; i++) fprintf(o, "f %d %d %d\n", map[t[i][0]] + 1, map[t[i][1]] + 1, map[t[i][2]] + 1);
    if (fclose(o)) die("cannot write output");
    printf("keepx vertices=%zu faces=%zu dropped=%zu\n", w, nt2, dropped2);
    free(v); free(t); free(map);
    return 0;
}

int main(int argc, char **argv) {
    if (argc >= 12 && !strcmp(argv[1], "split")) return cmd_split(argv + 2);
    if ((argc == 6 || argc == 7) && !strcmp(argv[1], "load")) { char *q[5] = { argv[2], argv[3], argv[4], argv[5], argc == 7 ? argv[6] : NULL }; return cmd_load(q); }
    if (argc == 5 && !strcmp(argv[1], "keepx")) return cmd_keepx(argv + 2);
    if ((argc == 3 || argc == 4) && !strcmp(argv[1], "list")) return cmd_list(argv + 2, argc - 2);
    fprintf(stderr, "usage: anat_split_op split <in.obj> <outdir> <system> <scale> <cx> <miny> <cz> <kdiv> <mincell> <bundle_bytes> | load <dir> <system> <out.obj> <cutx|none> [<maxz|none>] | list <dir> [<system>] | keepx <in.obj> <out.obj> <minx>\n"); return 2;
}
