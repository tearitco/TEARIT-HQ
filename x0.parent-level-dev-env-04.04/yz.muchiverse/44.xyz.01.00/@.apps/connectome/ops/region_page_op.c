/* region_page_op - a region-level connectome running on REAL anatomy meshes inside an rpg-edit page (2026-12-21): each brain structure is shaded by the activity of its region(s).
 *   region_page_op frame <graph> <trace> <map> <anat_dir> <step> <grid_op> <page_dir>
 *   region_page_op play  <graph> <trace> <map> <anat_dir> <steps> <delay_ms> <grid_op> <page_dir> <session_dir>
 * graph / trace: circuit_op formats (N rows name the regions; T | step | region | value).
 * map rows:   M | <region> | <structure name>      a region whose name starts with L is the left side, R the right; several regions may share a structure, several structures one region.
 * anat_dir:   an anat_split_op package (index.pdl + bundle files). Every record whose name is in the map is drawn; its side = x < 0 (left) or x >= 0 (right) of its own bounding box centre (a convention).
 * Geometry:   all mapped records together are centred in x and z, put on y = 0 and scaled to 10 units on the longest axis (the page box), so any anatomy fits the same camera.
 * Output:     <page_dir>/mesh.bin (makehuman_grid_op buildm 128, 8 materials = activity levels) and mesh_ver bumped in <page_dir>/mesh.txt. level = min(7, floor(sqrt(mean activity * gain) * 8)), gain = env CIRCUIT_GAIN (default 1); env CIRCUIT_REL=1 divides each step by that step's largest activity first (a picture of WHERE the wave is, not how strong).
 *   frame prints  frame step=S records=R drawn_triangles=T levels=0:a 1:b ... 7:h   (a..h = records per level). Errors: stderr, exit 2. */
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
static int find(const char *nm) {
    for (int i = 0; i < nn; i++) {
        if (!strcmp(names[i], nm)) return i;
    }
    return -1;
}
static void read_graph(const char *path) {
    FILE *g = fopen(path, "r");
    if (!g) die("cannot read the graph");
    char ln[4096], *f[6];
    while (fgets(ln, sizeof ln, g)) {
        char *s = trim(ln);
        if (!*s || *s == '#') continue;
        if (fields(s, f, 6) >= 2 && !strcmp(f[0], "N")) {
            if (find(f[1]) >= 0) die("duplicate region name");
            names = realloc(names, ((size_t)nn + 1) * sizeof *names);
            if (!names) die("out of memory");
            names[nn++] = strdup(f[1]);
        }
    }
    fclose(g);
    if (nn < 1) die("no regions");
}

static double *VAL; static long TS;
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
            if (j < 0) die("trace names an unknown region");
            double v = atof(f[3]);
            VAL[(size_t)atol(f[1]) * nn + j] = v < 0 ? 0 : v;
        }
    }
    fclose(tf);
}

/* map */
typedef struct { int region; int side; char name[200]; } MapRow;
static MapRow *MAP; static int nmap;
static void read_map(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) die("cannot read the map");
    char ln[1024], *fl[6];
    while (fgets(ln, sizeof ln, f)) {
        char *s = trim(ln);
        if (!*s || *s == '#') continue;
        if (fields(s, fl, 6) != 3 || strcmp(fl[0], "M")) die("malformed map row");
        int r = find(fl[1]);
        if (r < 0) die("map names an unknown region");
        MAP = realloc(MAP, ((size_t)nmap + 1) * sizeof *MAP);
        if (!MAP) die("out of memory");
        MAP[nmap].region = r;
        MAP[nmap].side = fl[1][0] == 'R' ? 1 : 0;
        snprintf(MAP[nmap].name, sizeof MAP[nmap].name, "%s", fl[2]);
        nmap++;
    }
    fclose(f);
    if (nmap < 1) die("empty map");
}
static int mapped(const char *name) {
    for (int i = 0; i < nmap; i++) {
        if (!strcmp(MAP[i].name, name)) return 1;
    }
    return 0;
}

/* records */
typedef struct { char name[200]; int side; int nv, nf; float *v; int *f; int nreg; int reg[16]; } Rec;
static Rec *REC; static int nrec;
static double MINX = 1e30, MAXX = -1e30, MINY = 1e30, MAXY = -1e30, MINZ = 1e30, MAXZ = -1e30;

static void load_bundle(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) die("a bundle named in the index is missing");
    char *ln = NULL;
    size_t lc = 0;
    ssize_t ll;
    Rec *cur = NULL;
    int vi = 0, fi = 0;
    while ((ll = getline(&ln, &lc, f)) > 0) {
        if (!strncmp(ln, "STRUCT | ", 9)) {
            cur = NULL;
            char *nm = ln + 9, *e = strstr(nm, " | ");
            if (!e) continue;
            *e = 0;
            if (!mapped(nm)) continue;
            int nv = atoi(e + 3), nf = 0;
            char *e2 = strstr(e + 3, " | ");
            if (e2) nf = atoi(e2 + 3);
            if (nv < 1 || nf < 1) continue;
            REC = realloc(REC, ((size_t)nrec + 1) * sizeof *REC);
            if (!REC) die("out of memory");
            cur = &REC[nrec++];
            memset(cur, 0, sizeof *cur);
            snprintf(cur->name, sizeof cur->name, "%s", nm);
            cur->nv = nv; cur->nf = nf;
            cur->v = malloc((size_t)nv * 3 * sizeof *cur->v);
            cur->f = malloc((size_t)nf * 3 * sizeof *cur->f);
            if (!cur->v || !cur->f) die("out of memory");
            vi = 0; fi = 0;
        } else if (cur && ln[0] == 'v' && vi < cur->nv) {
            double x, y, z;
            if (sscanf(ln + 2, "%lf %lf %lf", &x, &y, &z) != 3) continue;
            cur->v[vi * 3] = (float)x; cur->v[vi * 3 + 1] = (float)y; cur->v[vi * 3 + 2] = (float)z;
            vi++;
        } else if (cur && ln[0] == 'f' && fi < cur->nf) {
            int a, b, c;
            if (sscanf(ln + 2, "%d %d %d", &a, &b, &c) != 3 || a < 1 || b < 1 || c < 1 || a > cur->nv || b > cur->nv || c > cur->nv) die("bad face in a bundle");
            cur->f[fi * 3] = a - 1; cur->f[fi * 3 + 1] = b - 1; cur->f[fi * 3 + 2] = c - 1;
            fi++;
        }
    }
    free(ln);
    fclose(f);
}

static void load_records(const char *dir) {
    char path[1100];
    snprintf(path, sizeof path, "%s/index.pdl", dir);
    FILE *f = fopen(path, "r");
    if (!f) die("no index.pdl in the anatomy folder");
    char ln[1024], *fl[12], done[64][300];
    int nd = 0;
    while (fgets(ln, sizeof ln, f)) {
        char *s = trim(ln);
        if (s[0] != 'S') continue;
        int k = fields(s, fl, 12);
        if (k < 6 || !mapped(fl[1])) continue;
        int seen = 0;
        for (int d = 0; d < nd; d++) {
            if (!strcmp(done[d], fl[2])) seen = 1;
        }
        if (seen || nd >= 64) continue;
        snprintf(done[nd++], 300, "%s", fl[2]);
        snprintf(path, sizeof path, "%s/%s", dir, fl[2]);
        load_bundle(path);
    }
    fclose(f);
    if (nrec < 1) die("none of the mapped structures is in the anatomy folder");
    for (int i = 0; i < nrec; i++) {
        Rec *r = &REC[i];
        double lo = 1e30, hi = -1e30;
        for (int j = 0; j < r->nv; j++) {
            double x = r->v[j * 3], y = r->v[j * 3 + 1], z = r->v[j * 3 + 2];
            if (x < lo) lo = x;
            if (x > hi) hi = x;
            if (x < MINX) MINX = x;
            if (x > MAXX) MAXX = x;
            if (y < MINY) MINY = y;
            if (y > MAXY) MAXY = y;
            if (z < MINZ) MINZ = z;
            if (z > MAXZ) MAXZ = z;
        }
        r->side = (lo + hi) / 2 < 0 ? 0 : 1;
        for (int m = 0; m < nmap; m++) {
            if (MAP[m].side == r->side && !strcmp(MAP[m].name, r->name) && r->nreg < 16) r->reg[r->nreg++] = MAP[m].region;
        }
    }
}

static double g_gain = 1.0;
static int g_rel = 0;
static int level_of(double a) {
    a *= g_gain;
    if (a <= 0) return 0;
    int l = (int)floor(sqrt(a > 1 ? 1 : a) * 8);
    return l > 7 ? 7 : l;
}

static int do_frame(long step, const char *grid_op, const char *page, int quiet) {
    if (step < 0 || step > TS) die("step out of range");
    char dir[1024], path[1200];
    snprintf(dir, sizeof dir, "%s/.frame", page);
    snprintf(path, sizeof path, "mkdir -p '%s'", dir);
    if (system(path) != 0) die("cannot make the frame folder");
    FILE *of[8];
    long base[8] = { 0, 0, 0, 0, 0, 0, 0, 0 }, cnt[8] = { 0, 0, 0, 0, 0, 0, 0, 0 }, tris = 0;
    for (int l = 0; l < 8; l++) {
        snprintf(path, sizeof path, "%s/l%d.obj", dir, l);
        of[l] = fopen(path, "w");
        if (!of[l]) die("cannot write a level file (does the page folder exist?)");
    }
    double ext = fmax(MAXX - MINX, fmax(MAXY - MINY, MAXZ - MINZ)), sc = ext > 0 ? 10.0 / ext : 1, cx = (MINX + MAXX) / 2, cz = (MINZ + MAXZ) / 2;
    double amax = 0;
    if (g_rel) {
        for (int i = 0; i < nrec; i++) {
            double m = 0;
            for (int k = 0; step > 0 && k < REC[i].nreg; k++) m += VAL[(size_t)step * nn + REC[i].reg[k]];
            if (REC[i].nreg > 0) m /= REC[i].nreg;
            if (m > amax) amax = m;
        }
    }
    for (int i = 0; i < nrec; i++) {
        Rec *r = &REC[i];
        double a = 0;
        if (step > 0 && r->nreg > 0) {
            for (int k = 0; k < r->nreg; k++) a += VAL[(size_t)step * nn + r->reg[k]];
            a /= r->nreg;
        }
        if (g_rel) a = amax > 0 ? a / amax : 0;
        int l = level_of(a);
        if (getenv("REGION_DEBUG")) fprintf(stderr, "rec %s side=%d nreg=%d act=%.4f level=%d\n", r->name, r->side, r->nreg, a, l);
        for (int j = 0; j < r->nv; j++) fprintf(of[l], "v %.4f %.4f %.4f\n", (r->v[j * 3] - cx) * sc, (r->v[j * 3 + 1] - MINY) * sc, (r->v[j * 3 + 2] - cz) * sc);
        for (int j = 0; j < r->nf; j++) fprintf(of[l], "f %ld %ld %ld\n", base[l] + r->f[j * 3] + 1, base[l] + r->f[j * 3 + 1] + 1, base[l] + r->f[j * 3 + 2] + 1);
        base[l] += r->nv;
        tris += r->nf;
        cnt[l]++;
    }
    for (int l = 0; l < 8; l++) {
        if (cnt[l] == 0) fprintf(of[l], "v 40 -5 0\nv 40.01 -5 0\nv 40 -5 0.01\nf 1 2 3\n");
        if (fclose(of[l])) die("cannot write a level file");
    }
    char cmd[16000], out[1024];
    snprintf(out, sizeof out, "%s/mesh.bin", page);
    snprintf(cmd, sizeof cmd, "'%s' buildm 128 '%s.new' '%s/l0.obj' '%s/l1.obj' '%s/l2.obj' '%s/l3.obj' '%s/l4.obj' '%s/l5.obj' '%s/l6.obj' '%s/l7.obj' > /dev/null && mv '%s.new' '%s'",
             grid_op, out, dir, dir, dir, dir, dir, dir, dir, dir, out, out);
    if (system(cmd) != 0) die("the grid op failed");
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
        printf("frame step=%ld records=%d drawn_triangles=%ld levels=0:%ld 1:%ld 2:%ld 3:%ld 4:%ld 5:%ld 6:%ld 7:%ld\n", step, nrec, tris, cnt[0], cnt[1], cnt[2], cnt[3], cnt[4], cnt[5], cnt[6], cnt[7]);
    }
    return 0;
}

int main(int argc, char **argv) {
    const char *gv = getenv("CIRCUIT_GAIN");
    if (gv && atof(gv) > 0) g_gain = atof(gv);
    if (getenv("CIRCUIT_REL")) g_rel = 1;
    int is_frame = argc == 9 && !strcmp(argv[1], "frame"), is_play = argc == 11 && !strcmp(argv[1], "play");
    if (!is_frame && !is_play) {
        fprintf(stderr, "usage: region_page_op frame <graph> <trace> <map> <anat_dir> <step> <grid_op> <page_dir> | play <graph> <trace> <map> <anat_dir> <steps> <delay_ms> <grid_op> <page_dir> <session_dir>\n");
        return 2;
    }
    read_graph(argv[2]);
    read_trace(argv[3]);
    read_map(argv[4]);
    load_records(argv[5]);
    if (is_frame) return do_frame(atol(argv[6]), argv[7], argv[8], 0);
    long steps = atol(argv[6]), delay = atol(argv[7]);
    if (steps < 1 || steps > TS) die("steps out of range");
    for (long s = 0; s <= steps; s++) {
        do_frame(s, argv[8], argv[9], 1);
        char p[1100];
        snprintf(p, sizeof p, "%s/pieces/display/bv_screen_changed.txt", argv[10]);
        FILE *b = fopen(p, "a");
        if (b) { fputs("x\n", b); fclose(b); }
        printf("play step=%ld\n", s);
        fflush(stdout);
        usleep((useconds_t)delay * 1000);
    }
    return 0;
}
