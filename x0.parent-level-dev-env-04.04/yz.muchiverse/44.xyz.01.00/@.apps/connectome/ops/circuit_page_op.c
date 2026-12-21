/* circuit_page_op - show a circuit trace INSIDE an rpg-edit page (2026-12-21): neurons are small 3D spheres, the page mesh is rebuilt each step with every sphere in one of 8 colour slots = its activity level.
 *   circuit_page_op layout <graph> <out_layout>
 *       a deterministic 3D force-directed layout of the neurons (names without "BWM"); rows  <name> <x> <y> <z>  in page units (x -6..6, y 0..10, z -3..3); body-wall muscles get a fixed 4-row strip
 *       along x below the cloud (row from the prefix: dBWML, dBWMR, vBWML, vBWMR, segment 1..24) and are NOT written to the file (the frame op recomputes them).
 *   circuit_page_op frame <graph> <trace> <layout> <step> <grid_op> <page_dir>
 *       step 0 = all zero; step s = the state after s updates. Writes <page_dir>/mesh.bin (makehuman_grid_op buildm, 8 materials) and bumps mesh_ver in <page_dir>/mesh.txt (the engine reloads it).
 *       level = min(7, floor(sqrt(activity * gain) * 8)), negatives = 0; gain = env CIRCUIT_GAIN (default 1). Prints  frame step=S spheres=N cubes=M levels=0:a 1:b ... 7:h
 *   circuit_page_op play <graph> <trace> <layout> <steps> <delay_ms> <grid_op> <page_dir> <session_dir>
 *       frame 0..steps with a pause; after each frame appends a byte to <session_dir>/pieces/display/bv_screen_changed.txt so the open window redraws.
 * graph / trace formats: circuit_op (N, E rows; T | step | name | value). Errors: stderr, exit 2. Needs makehuman_grid_op (<grid_op>) at run time. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void die(const char *m) { fprintf(stderr, "error: %s\n", m); exit(2); }

static char *trim(char *s) {
    while (*s == ' ' || *s == '\t') s++;
    char *e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0;
    return s;
}
static int fields(char *line, char **f, int n) {
    int k = 0;
    char *p = line;
    while (k < n) {
        f[k++] = p;
        char *b = strchr(p, '|');
        if (!b) break;
        *b = 0;
        p = b + 1;
    }
    for (int i = 0; i < k; i++) f[i] = trim(f[i]);
    return k;
}

static char **names; static int nn;
static int *ef, *et; static double *ew; static long ne, ce;
static int find(const char *nm) {
    for (int i = 0; i < nn; i++) {
        if (!strcmp(names[i], nm)) return i;
    }
    return -1;
}
static int is_muscle(const char *nm) { return strstr(nm, "BWM") != NULL; }

static void read_graph(const char *path) {
    FILE *g = fopen(path, "r");
    if (!g) die("cannot read the graph");
    char ln[4096], *f[6];
    while (fgets(ln, sizeof ln, g)) {
        char *s = trim(ln);
        if (!*s || *s == '#') continue;
        if (fields(s, f, 6) >= 2 && !strcmp(f[0], "N")) {
            if (find(f[1]) >= 0) die("duplicate neuron name");
            names = realloc(names, ((size_t)nn + 1) * sizeof *names);
            if (!names) die("out of memory");
            names[nn++] = strdup(f[1]);
        }
    }
    rewind(g);
    while (fgets(ln, sizeof ln, g)) {
        char *s = trim(ln);
        if (!*s || *s == '#') continue;
        int k = fields(s, f, 6);
        if (strcmp(f[0], "E")) continue;
        if (k != 4) die("malformed edge row");
        int a = find(f[1]), b = find(f[2]);
        if (a < 0 || b < 0) die("unknown neuron");
        if (ne == ce) {
            ce = ce ? ce * 2 : 1024;
            ef = realloc(ef, (size_t)ce * sizeof *ef); et = realloc(et, (size_t)ce * sizeof *et); ew = realloc(ew, (size_t)ce * sizeof *ew);
            if (!ef || !et || !ew) die("out of memory");
        }
        ef[ne] = a; et[ne] = b; ew[ne] = atof(f[3]); ne++;
    }
    fclose(g);
    if (nn < 1) die("no neurons");
}

static uint64_t rs = 88172645463325252ULL;
static double rnd(void) {
    rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17;
    return (double)(rs >> 11) / 9007199254740992.0;
}

/* ---- layout ---- */
static int cmd_layout(char **a) {
    read_graph(a[0]);
    int *id = malloc((size_t)nn * sizeof *id), m = 0;
    for (int j = 0; j < nn; j++) id[j] = is_muscle(names[j]) ? -1 : m++;
    if (m < 1) die("no neurons (only muscles)");
    double (*p)[3] = malloc((size_t)m * sizeof *p), (*d)[3] = malloc((size_t)m * sizeof *d);
    if (!p || !d) die("out of memory");
    for (int i = 0; i < m; i++) {
        for (int c = 0; c < 3; c++) p[i][c] = rnd();
    }
    double kk = cbrt(1.0 / m), temp = 0.1;
    for (int it = 0; it < 300; it++) {
        memset(d, 0, (size_t)m * sizeof *d);
        for (int i = 0; i < m; i++) {
            for (int j = i + 1; j < m; j++) {
                double v[3], dist = 1e-6;
                for (int c = 0; c < 3; c++) { v[c] = p[i][c] - p[j][c]; dist += v[c] * v[c]; }
                dist = sqrt(dist);
                double fr = kk * kk / dist;
                for (int c = 0; c < 3; c++) { d[i][c] += v[c] / dist * fr; d[j][c] -= v[c] / dist * fr; }
            }
        }
        for (long e = 0; e < ne; e++) {
            int u = id[ef[e]], w = id[et[e]];
            if (u < 0 || w < 0 || u == w) continue;
            double v[3], dist = 1e-6;
            for (int c = 0; c < 3; c++) { v[c] = p[u][c] - p[w][c]; dist += v[c] * v[c]; }
            dist = sqrt(dist);
            double fa = dist * dist / kk * (0.15 + 0.5 * fmin(ew[e], 1.0));
            for (int c = 0; c < 3; c++) { d[u][c] -= v[c] / dist * fa; d[w][c] += v[c] / dist * fa; }
        }
        for (int i = 0; i < m; i++) {
            double len = 1e-9;
            for (int c = 0; c < 3; c++) { d[i][c] -= (p[i][c] - 0.5) * 1.6; len += d[i][c] * d[i][c]; }
            len = sqrt(len);
            double mv = fmin(len, temp);
            for (int c = 0; c < 3; c++) p[i][c] += d[i][c] / len * mv;
        }
        temp *= 0.985;
    }
    /* fit: per axis the 5th..95th percentile, clamped */
    double lo[3], hi[3];
    for (int c = 0; c < 3; c++) {
        double *t = malloc((size_t)m * sizeof *t);
        if (!t) die("out of memory");
        for (int i = 0; i < m; i++) t[i] = p[i][c];
        for (int i = 1; i < m; i++) {
            double v = t[i];
            int j = i - 1;
            while (j >= 0 && t[j] > v) { t[j + 1] = t[j]; j--; }
            t[j + 1] = v;
        }
        lo[c] = t[m / 20]; hi[c] = t[m - 1 - m / 20];
        if (hi[c] <= lo[c]) { lo[c] -= 0.5; hi[c] += 0.5; }
        free(t);
    }
    static const double ax_lo[3] = { -6.0, 0.0, -3.0 }, ax_hi[3] = { 6.0, 10.0, 3.0 };
    FILE *o = fopen(a[1], "w");
    if (!o) die("cannot write the layout");
    for (int j = 0; j < nn; j++) {
        if (id[j] < 0) continue;
        fprintf(o, "%s", names[j]);
        for (int c = 0; c < 3; c++) {
            double u = (p[id[j]][c] - lo[c]) / (hi[c] - lo[c]);
            if (u < 0) u = 0;
            if (u > 1) u = 1;
            fprintf(o, " %.4f", ax_lo[c] + u * (ax_hi[c] - ax_lo[c]));
        }
        fprintf(o, "\n");
    }
    if (fclose(o)) die("cannot write the layout");
    printf("layout neurons=%d\n", m);
    return 0;
}

/* ---- frame ---- */
static double *LX, *LY, *LZ; static char *has;
static void read_layout(const char *path) {
    LX = calloc((size_t)nn, sizeof *LX); LY = calloc((size_t)nn, sizeof *LY); LZ = calloc((size_t)nn, sizeof *LZ); has = calloc((size_t)nn, 1);
    if (!LX || !LY || !LZ || !has) die("out of memory");
    FILE *f = fopen(path, "r");
    if (!f) die("cannot read the layout");
    char nm[256];
    double x, y, z;
    while (fscanf(f, "%255s %lf %lf %lf", nm, &x, &y, &z) == 4) {
        int j = find(nm);
        if (j >= 0) { LX[j] = x; LY[j] = y; LZ[j] = z; has[j] = 1; }
    }
    fclose(f);
}

/* icosphere (1 subdivision): 42 vertices, 80 triangles */
static double iv[42][3]; static int itri[80][3]; static int niv, nit;
static int mid_cache[42][42];
static int midpoint(int a, int b) {
    if (a > b) { int t = a; a = b; b = t; }
    if (mid_cache[a][b] >= 0) return mid_cache[a][b];
    double v[3], l = 0;
    for (int c = 0; c < 3; c++) { v[c] = (iv[a][c] + iv[b][c]) / 2; l += v[c] * v[c]; }
    l = sqrt(l);
    for (int c = 0; c < 3; c++) iv[niv][c] = v[c] / l;
    mid_cache[a][b] = niv;
    return niv++;
}
static void build_ico(void) {
    double t = (1 + sqrt(5.0)) / 2;
    static const int base[20][3] = { {0,11,5},{0,5,1},{0,1,7},{0,7,10},{0,10,11},{1,5,9},{5,11,4},{11,10,2},{10,7,6},{7,1,8},{3,9,4},{3,4,2},{3,2,6},{3,6,8},{3,8,9},{4,9,5},{2,4,11},{6,2,10},{8,6,7},{9,8,1} };
    double raw[12][3] = { {-1,t,0},{1,t,0},{-1,-t,0},{1,-t,0},{0,-1,t},{0,1,t},{0,-1,-t},{0,1,-t},{t,0,-1},{t,0,1},{-t,0,-1},{-t,0,1} };
    for (int i = 0; i < 12; i++) {
        double l = sqrt(raw[i][0] * raw[i][0] + raw[i][1] * raw[i][1] + raw[i][2] * raw[i][2]);
        for (int c = 0; c < 3; c++) iv[i][c] = raw[i][c] / l;
    }
    niv = 12; nit = 0;
    memset(mid_cache, -1, sizeof mid_cache);
    for (int i = 0; i < 20; i++) {
        int a = base[i][0], b = base[i][1], c = base[i][2];
        int ab = midpoint(a, b), bc = midpoint(b, c), ca = midpoint(c, a);
        int tr[4][3] = { {a,ab,ca}, {b,bc,ab}, {c,ca,bc}, {ab,bc,ca} };
        for (int k = 0; k < 4; k++) {
            itri[nit][0] = tr[k][0]; itri[nit][1] = tr[k][1]; itri[nit][2] = tr[k][2]; nit++;
        }
    }
}

static long put_sphere(FILE *o, long base, double cx, double cy, double cz, double r) {
    for (int i = 0; i < niv; i++) fprintf(o, "v %.4f %.4f %.4f\n", cx + iv[i][0] * r, cy + iv[i][1] * r, cz + iv[i][2] * r);
    for (int i = 0; i < nit; i++) fprintf(o, "f %ld %ld %ld\n", base + itri[i][0] + 1, base + itri[i][2] + 1, base + itri[i][1] + 1);      /* reversed: outward-facing for the mesh path (the first try was lit from inside and rendered black) */
    return base + niv;
}
static long put_cube(FILE *o, long base, double cx, double cy, double cz, double h) {
    static const int cv[8][3] = { {-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1} };
    static const int cf[12][3] = { {0,2,1},{0,3,2},{4,5,6},{4,6,7},{0,1,5},{0,5,4},{2,3,7},{2,7,6},{1,2,6},{1,6,5},{0,4,7},{0,7,3} };
    for (int i = 0; i < 8; i++) fprintf(o, "v %.4f %.4f %.4f\n", cx + cv[i][0] * h, cy + cv[i][1] * h, cz + cv[i][2] * h);
    for (int i = 0; i < 12; i++) fprintf(o, "f %ld %ld %ld\n", base + cf[i][0] + 1, base + cf[i][1] + 1, base + cf[i][2] + 1);
    return base + 8;
}

static double g_gain = 1.0;      /* display gain: env CIRCUIT_GAIN (default 1): activities of a normalised network are small, the gain stretches them over the 8 levels */
static int level_of(double a) {
    a *= g_gain;
    if (a <= 0) return 0;
    int l = (int)floor(sqrt(a > 1 ? 1 : a) * 8);
    return l > 7 ? 7 : l;
}

static double *VAL; static long TS;     /* trace values [step][node] */
static void read_trace(const char *path) {
    FILE *tf = fopen(path, "r");
    if (!tf) die("cannot read the trace");
    char ln[4096], *f[6];
    while (fgets(ln, sizeof ln, tf)) {
        char *s = trim(ln);
        if (!*s || *s == '#') continue;
        if (fields(s, f, 6) == 4 && !strcmp(f[0], "T")) {
            long t = atol(f[1]);
            if (t > TS) TS = t;
        }
    }
    if (TS < 1) die("empty trace");
    VAL = calloc((size_t)(TS + 1) * (size_t)nn, sizeof *VAL);
    if (!VAL) die("out of memory");
    rewind(tf);
    while (fgets(ln, sizeof ln, tf)) {
        char *s = trim(ln);
        if (!*s || *s == '#') continue;
        if (fields(s, f, 6) == 4 && !strcmp(f[0], "T")) {
            int j = find(f[2]);
            if (j < 0) die("trace names an unknown neuron");
            double v = atof(f[3]);
            VAL[(size_t)atol(f[1]) * nn + j] = v < 0 ? 0 : v;
        }
    }
    fclose(tf);
}

static int do_frame(long step, const char *grid_op, const char *page, int quiet) {
    if (step < 0 || step > TS) die("step out of range");
    char dir[1024], path[1200];
    snprintf(dir, sizeof dir, "%s/.frame", page);
    snprintf(path, sizeof path, "mkdir -p '%s'", dir);
    if (system(path) != 0) die("cannot make the frame folder");
    FILE *of[8];
    long base[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    long cnt[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    for (int l = 0; l < 8; l++) {
        snprintf(path, sizeof path, "%s/l%d.obj", dir, l);
        of[l] = fopen(path, "w");
        if (!of[l]) die("cannot write a level file (does the page folder exist?)");
    }
    long spheres = 0, cubes = 0;
    for (int j = 0; j < nn; j++) {
        double a = step == 0 ? 0 : VAL[(size_t)step * nn + j];
        int l = level_of(a);
        if (!is_muscle(names[j])) {
            if (!has[j]) continue;
            base[l] = put_sphere(of[l], base[l], LX[j], LY[j], LZ[j], 0.16 + 0.012 * l);
            spheres++;
        } else {
            const char *p = names[j];
            int row = (p[0] == 'v' ? 2 : 0) + ((strchr(p, 'R') && strchr(p, 'R') < p + 7) ? 1 : 0);
            int seg = atoi(p + strcspn(p, "0123456789"));
            if (seg < 1 || seg > 24) continue;
            base[l] = put_cube(of[l], base[l], -5.5 + (seg - 1) * 0.48, -1.2 - row * 0.4, 0.0, 0.15);
            cubes++;
        }
        cnt[l]++;
    }
    for (int l = 0; l < 8; l++) {
        if (cnt[l] == 0) {      /* the grid op wants triangles in every file: one tiny far-away triangle */
            fprintf(of[l], "v 40 -5 0\nv 40.01 -5 0\nv 40 -5 0.01\nf 1 2 3\n");
        }
        if (fclose(of[l])) die("cannot write a level file");
    }
    char cmd[16000], out[1024];
    snprintf(out, sizeof out, "%s/mesh.bin", page);
    snprintf(cmd, sizeof cmd, "'%s' buildm 96 '%s.new' '%s/l0.obj' '%s/l1.obj' '%s/l2.obj' '%s/l3.obj' '%s/l4.obj' '%s/l5.obj' '%s/l6.obj' '%s/l7.obj' > /dev/null && mv '%s.new' '%s'",
             grid_op, out, dir, dir, dir, dir, dir, dir, dir, dir, out, out);
    if (system(cmd) != 0) die("the grid op failed");
    /* mesh.txt: keep every key, bump mesh_ver */
    char mt[1024], keep[8192] = "", ln[512];
    long ver = 0;
    snprintf(mt, sizeof mt, "%s/mesh.txt", page);
    FILE *f = fopen(mt, "r");
    if (!f) die("the page has no mesh.txt");
    while (fgets(ln, sizeof ln, f)) {
        if (!strncmp(ln, "mesh_ver=", 9)) { ver = atol(ln + 9); continue; }
        if (strlen(keep) + strlen(ln) < sizeof keep - 64) strcat(keep, ln);
    }
    fclose(f);
    f = fopen(mt, "w");
    if (!f) die("cannot write mesh.txt");
    fprintf(f, "%smesh_ver=%ld\n", keep, ver + 1);
    if (fclose(f)) die("cannot write mesh.txt");
    if (!quiet) {
        printf("frame step=%ld spheres=%ld cubes=%ld levels=0:%ld 1:%ld 2:%ld 3:%ld 4:%ld 5:%ld 6:%ld 7:%ld\n", step, spheres, cubes, cnt[0], cnt[1], cnt[2], cnt[3], cnt[4], cnt[5], cnt[6], cnt[7]);
    }
    return 0;
}

int main(int argc, char **argv) {
    const char *gv = getenv("CIRCUIT_GAIN");
    if (gv && atof(gv) > 0) g_gain = atof(gv);
    if (argc == 4 && !strcmp(argv[1], "layout")) return cmd_layout(argv + 2);
    if ((argc == 8 && !strcmp(argv[1], "frame")) || (argc == 10 && !strcmp(argv[1], "play"))) {
        read_graph(argv[2]);
        read_trace(argv[3]);
        read_layout(argv[4]);
        build_ico();
        if (!strcmp(argv[1], "frame")) return do_frame(atol(argv[5]), argv[6], argv[7], 0);
        long steps = atol(argv[5]), delay = atol(argv[6]);
        if (steps < 1 || steps > TS) die("steps out of range");
        for (long s = 0; s <= steps; s++) {
            do_frame(s, argv[7], argv[8], 1);
            char p[1100];
            snprintf(p, sizeof p, "%s/pieces/display/bv_screen_changed.txt", argv[9]);
            FILE *b = fopen(p, "a");
            if (b) { fputs("x\n", b); fclose(b); }
            printf("play step=%ld\n", s);
            fflush(stdout);
            usleep((useconds_t)delay * 1000);
        }
        return 0;
    }
    fprintf(stderr, "usage: circuit_page_op layout <graph> <out> | frame <graph> <trace> <layout> <step> <grid_op> <page_dir> | play <graph> <trace> <layout> <steps> <delay_ms> <grid_op> <page_dir> <session_dir>\n");
    return 2;
}
