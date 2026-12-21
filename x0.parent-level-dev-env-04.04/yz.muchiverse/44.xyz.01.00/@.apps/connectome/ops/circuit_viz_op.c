/* circuit_viz_op - draw a circuit trace as a moving picture (2026-12-20): the network lights up, edge by edge, as activity travels through it.
 *   circuit_viz_op <graph> <trace> <out_dir> <W> <H> <frames_per_step> <highlight>
 * graph:  N | name   E | from | to | weight            (circuit_op's format)
 * trace:  T | step | name | value                       (circuit_op trace output; value 0..1, negatives drawn as 0)
 * highlight: a file of rows  H | name | r | g | b  (0..255): those neurons get a ring in that colour and are written to <out_dir>/labels.txt as  name x y  (pixel centre) so a caller can label them (ffmpeg drawtext).
 * Layout (deterministic, no random seed from the clock): neurons (names without "BWM") by a force-directed layout of their edges (Fruchterman-Reingold, 300 rounds) in the upper part of the frame;
 * body-wall muscles (names containing "BWM", e.g. dBWML12 = dorsal, left, segment 12) as a 4-row strip along the bottom: rows dBWML, dBWMR, vBWML, vBWMR, anterior (segment 1) at the left.
 * Frame k shows step s = k / frames_per_step (linear interpolation between steps; step 0 = all zero). Edges whose weight is in the top share are drawn dim, brighter with the activity of their source.
 * Output: <out_dir>/f0000.ppm ... (P6) and labels.txt; stdout one line  viz frames=N neurons=A muscles=B edges_drawn=C. Errors: stderr, exit 2.
 * A frame is a pure function of (graph, trace, args): the same input gives the same bytes. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static uint64_t rs = 88172645463325252ULL;
static double rnd(void) {
    rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17;
    return (double)(rs >> 11) / 9007199254740992.0;
}

static int is_muscle(const char *nm) { return strstr(nm, "BWM") != NULL; }

static unsigned char *img; static int W, H;
static void put(int x, int y, int r, int g, int b) {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    unsigned char *p = img + ((size_t)y * W + x) * 3;
    int v;
    v = p[0] + r; p[0] = (unsigned char)(v > 255 ? 255 : v);
    v = p[1] + g; p[1] = (unsigned char)(v > 255 ? 255 : v);
    v = p[2] + b; p[2] = (unsigned char)(v > 255 ? 255 : v);
}
static void set(int x, int y, int r, int g, int b) {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    unsigned char *p = img + ((size_t)y * W + x) * 3;
    p[0] = (unsigned char)r; p[1] = (unsigned char)g; p[2] = (unsigned char)b;
}
static void line(int x0, int y0, int x1, int y1, int r, int g, int b) {
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (;;) {
        put(x0, y0, r, g, b);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
static void disc(int cx, int cy, int rad, int r, int g, int b) {
    for (int y = -rad; y <= rad; y++) {
        for (int x = -rad; x <= rad; x++) {
            if (x * x + y * y <= rad * rad) set(cx + x, cy + y, r, g, b);
        }
    }
}
static void ring(int cx, int cy, int rad, int r, int g, int b) {
    for (int y = -rad - 1; y <= rad + 1; y++) {
        for (int x = -rad - 1; x <= rad + 1; x++) {
            int d = x * x + y * y;
            if (d <= (rad + 1) * (rad + 1) && d >= (rad - 1) * (rad - 1)) set(cx + x, cy + y, r, g, b);
        }
    }
}
/* activity 0..1 -> colour: dim blue-grey, orange, white-yellow */
static void ramp(double a, int *r, int *g, int *b) {
    if (a < 0) a = 0;
    if (a > 1) a = 1;
    a = sqrt(a);      /* a small activity (0.1) is still clearly visible */
    if (a < 0.5) {
        double t = a / 0.5;
        *r = (int)(40 + t * 200); *g = (int)(55 + t * 90); *b = (int)(90 - t * 60);
    } else {
        double t = (a - 0.5) / 0.5;
        *r = (int)(240 + t * 15); *g = (int)(145 + t * 110); *b = (int)(30 + t * 190);
    }
}

int main(int argc, char **argv) {
    if (argc != 8) {
        fprintf(stderr, "usage: circuit_viz_op <graph> <trace> <out_dir> <W> <H> <frames_per_step> <highlight>\n");
        return 2;
    }
    W = atoi(argv[4]); H = atoi(argv[5]);
    int fps_step = atoi(argv[6]);
    if (W < 64 || H < 64 || W > 4096 || H > 4096 || fps_step < 1 || fps_step > 60) die("bad size or frames per step");
    char *f[6], ln[4096];

    FILE *g = fopen(argv[1], "r");
    if (!g) die("cannot read the graph");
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

    /* trace: value[step][node], steps 1..S; step 0 is zero */
    FILE *tf = fopen(argv[2], "r");
    if (!tf) die("cannot read the trace");
    long S = 0;
    while (fgets(ln, sizeof ln, tf)) {
        char *s = trim(ln);
        if (!*s || *s == '#') continue;
        if (fields(s, f, 6) == 4 && !strcmp(f[0], "T")) {
            long t = atol(f[1]);
            if (t > S) S = t;
        }
    }
    if (S < 1) die("empty trace");
    double *val = calloc((size_t)(S + 1) * (size_t)nn, sizeof *val);
    if (!val) die("out of memory");
    rewind(tf);
    while (fgets(ln, sizeof ln, tf)) {
        char *s = trim(ln);
        if (!*s || *s == '#') continue;
        if (fields(s, f, 6) == 4 && !strcmp(f[0], "T")) {
            long t = atol(f[1]);
            int j = find(f[2]);
            if (j < 0) die("trace names an unknown neuron");
            double v = atof(f[3]);
            val[(size_t)t * nn + j] = v < 0 ? 0 : v;
        }
    }
    fclose(tf);

    /* highlight */
    int *hl = calloc((size_t)nn, sizeof *hl);
    int (*hc)[3] = calloc((size_t)nn, sizeof *hc);
    if (!hl || !hc) die("out of memory");
    FILE *hf = fopen(argv[7], "r");
    if (!hf) die("cannot read the highlight file");
    while (fgets(ln, sizeof ln, hf)) {
        char *s = trim(ln);
        if (!*s || *s == '#') continue;
        if (fields(s, f, 6) == 5 && !strcmp(f[0], "H")) {
            int j = find(f[1]);
            if (j >= 0) {
                hl[j] = 1; hc[j][0] = atoi(f[2]); hc[j][1] = atoi(f[3]); hc[j][2] = atoi(f[4]);
            }
        }
    }
    fclose(hf);

    /* layout of the neurons */
    int *nid = malloc((size_t)nn * sizeof *nid), nneu = 0, nmus = 0;
    for (int j = 0; j < nn; j++) {
        if (is_muscle(names[j])) {
            nid[j] = -1;
            nmus++;
        } else {
            nid[j] = nneu++;
        }
    }
    double *px = malloc((size_t)(nneu ? nneu : 1) * sizeof *px), *py = malloc((size_t)(nneu ? nneu : 1) * sizeof *py);
    double *dx = malloc((size_t)(nneu ? nneu : 1) * sizeof *dx), *dy = malloc((size_t)(nneu ? nneu : 1) * sizeof *dy);
    if (!px || !py || !dx || !dy) die("out of memory");
    for (int i = 0; i < nneu; i++) {
        px[i] = rnd(); py[i] = rnd();
    }
    double kk = sqrt(1.0 / (nneu ? nneu : 1)), temp = 0.1;
    for (int it = 0; it < 300; it++) {
        for (int i = 0; i < nneu; i++) {
            dx[i] = 0; dy[i] = 0;
        }
        for (int i = 0; i < nneu; i++) {
            for (int j = i + 1; j < nneu; j++) {
                double ddx = px[i] - px[j], ddy = py[i] - py[j], d = sqrt(ddx * ddx + ddy * ddy) + 1e-6, fr = kk * kk / d;
                dx[i] += ddx / d * fr; dy[i] += ddy / d * fr; dx[j] -= ddx / d * fr; dy[j] -= ddy / d * fr;
            }
        }
        for (long e = 0; e < ne; e++) {
            int a = nid[ef[e]], b = nid[et[e]];
            if (a < 0 || b < 0 || a == b) continue;
            double ddx = px[a] - px[b], ddy = py[a] - py[b], d = sqrt(ddx * ddx + ddy * ddy) + 1e-6, fa = d * d / kk * (0.15 + 0.5 * fmin(ew[e], 1.0));
            dx[a] -= ddx / d * fa; dy[a] -= ddy / d * fa; dx[b] += ddx / d * fa; dy[b] += ddy / d * fa;
        }
        for (int i = 0; i < nneu; i++) {
            dx[i] -= (px[i] - 0.5) * 1.6;      /* gravity: keeps a disconnected group from flying out and squeezing the rest */
            dy[i] -= (py[i] - 0.5) * 1.6;
        }
        for (int i = 0; i < nneu; i++) {
            double d = sqrt(dx[i] * dx[i] + dy[i] * dy[i]) + 1e-9, m = fmin(d, temp);
            px[i] += dx[i] / d * m; py[i] += dy[i] / d * m;
        }
        temp *= 0.985;
    }
    /* the view fits the 5th..95th percentile of the positions; a few far outliers are clamped to the frame edge instead of squeezing everything else */
    double x0 = 0, x1 = 1, y0 = 0, y1 = 1;
    if (nneu >= 20) {
        double *tx = malloc((size_t)nneu * sizeof *tx), *ty = malloc((size_t)nneu * sizeof *ty);
        if (!tx || !ty) die("out of memory");
        memcpy(tx, px, (size_t)nneu * sizeof *tx); memcpy(ty, py, (size_t)nneu * sizeof *ty);
        for (int i = 1; i < nneu; i++) {
            double a1 = tx[i], b1 = ty[i];
            int j = i - 1;
            while (j >= 0 && tx[j] > a1) { tx[j + 1] = tx[j]; j--; }
            tx[j + 1] = a1;
            j = i - 1;
            while (j >= 0 && ty[j] > b1) { ty[j + 1] = ty[j]; j--; }
            ty[j + 1] = b1;
        }
        x0 = tx[nneu / 20]; x1 = tx[nneu - 1 - nneu / 20]; y0 = ty[nneu / 20]; y1 = ty[nneu - 1 - nneu / 20];
        free(tx); free(ty);
    } else if (nneu > 0) {
        x0 = x1 = px[0]; y0 = y1 = py[0];
        for (int i = 1; i < nneu; i++) {
            if (px[i] < x0) x0 = px[i];
            if (px[i] > x1) x1 = px[i];
            if (py[i] < y0) y0 = py[i];
            if (py[i] > y1) y1 = py[i];
        }
    }
    int top = (int)(H * 0.04), area_h = (int)(H * 0.62), left = (int)(W * 0.03), area_w = (int)(W * 0.94);
    double sx = (x1 > x0) ? area_w / (x1 - x0) : 1, sy = (y1 > y0) ? area_h / (y1 - y0) : 1;
    int *sxp = malloc((size_t)(nneu ? nneu : 1) * sizeof *sxp), *syp = malloc((size_t)(nneu ? nneu : 1) * sizeof *syp);
    if (!sxp || !syp) die("out of memory");
    for (int i = 0; i < nneu; i++) {
        double ux = (px[i] - x0) * sx, uy = (py[i] - y0) * sy;
        if (ux < 0) ux = 0;
        if (ux > area_w) ux = area_w;
        if (uy < 0) uy = 0;
        if (uy > area_h) uy = area_h;
        sxp[i] = left + (int)ux;
        syp[i] = top + (int)uy;
    }

    /* edges worth drawing: the strongest third among neuron-neuron edges */
    double *ws = malloc((size_t)(ne ? ne : 1) * sizeof *ws);
    if (!ws) die("out of memory");
    long nw = 0;
    for (long e = 0; e < ne; e++) {
        if (nid[ef[e]] >= 0 && nid[et[e]] >= 0) ws[nw++] = ew[e];
    }
    double thr = 0;
    if (nw > 0) {
        for (long i = 1; i < nw; i++) {
            double v = ws[i]; long j = i - 1;
            while (j >= 0 && ws[j] > v) { ws[j + 1] = ws[j]; j--; }
            ws[j + 1] = v;
        }
        thr = ws[nw * 2 / 3];
    }
    long drawn = 0;
    for (long e = 0; e < ne; e++) {
        if (nid[ef[e]] >= 0 && nid[et[e]] >= 0 && ew[e] >= thr) drawn++;
    }

    /* muscle strip cells: row from the prefix, segment from the number */
    int mrow[4096], mseg[4096];
    for (int j = 0; j < nn; j++) {
        mrow[j] = -1; mseg[j] = 0;
        if (!is_muscle(names[j])) continue;
        const char *p = names[j];
        int row = 0;
        if (p[0] == 'v') row += 2;
        if (strchr(p, 'R') && strchr(p, 'R') < p + 7) row += 1;
        mrow[j] = row; mseg[j] = atoi(p + strcspn(p, "0123456789"));
    }

    char path[4400];
    snprintf(path, sizeof path, "%s/labels.txt", argv[3]);
    FILE *lf = fopen(path, "w");
    if (!lf) die("cannot write labels (does the output folder exist?)");
    for (int j = 0; j < nn; j++) {
        if (hl[j] && nid[j] >= 0) fprintf(lf, "%s %d %d\n", names[j], sxp[nid[j]], syp[nid[j]]);
    }
    if (fclose(lf)) die("cannot write labels");

    img = malloc((size_t)W * H * 3);
    if (!img) die("out of memory");
    long frames = S * fps_step + 1;
    for (long k = 0; k < frames; k++) {
        double st = (double)k / fps_step;
        long s0 = (long)floor(st), s1 = s0 + 1 > S ? S : s0 + 1;
        double fr = st - s0;
        for (int i = 0; i < W * H; i++) {
            img[i * 3] = 12; img[i * 3 + 1] = 14; img[i * 3 + 2] = 24;
        }
        double *a = malloc((size_t)nn * sizeof *a);
        if (!a) die("out of memory");
        for (int j = 0; j < nn; j++) {
            double v0 = s0 == 0 ? 0 : val[(size_t)s0 * nn + j], v1 = s1 == 0 ? 0 : val[(size_t)s1 * nn + j];
            a[j] = v0 + (v1 - v0) * fr;
        }
        for (long e = 0; e < ne; e++) {
            int u = nid[ef[e]], v = nid[et[e]];
            if (u < 0 || v < 0 || ew[e] < thr) continue;
            double act = a[ef[e]];
            int c = (int)(18 + 200 * sqrt(act > 1 ? 1 : act));
            line(sxp[u], syp[u], sxp[v], syp[v], c / 3, c / 2, c);
        }
        for (int j = 0; j < nn; j++) {
            if (nid[j] < 0) continue;
            int r, gg, b;
            ramp(a[j], &r, &gg, &b);
            disc(sxp[nid[j]], syp[nid[j]], a[j] > 0.05 ? 4 : 2, r, gg, b);
            if (hl[j]) ring(sxp[nid[j]], syp[nid[j]], 6, hc[j][0], hc[j][1], hc[j][2]);
        }
        /* muscle strip */
        int sy0 = top + area_h + (int)(H * 0.04), cell_h = (int)(H * 0.04), cell_w = area_w / 25;
        for (int j = 0; j < nn; j++) {
            if (mrow[j] < 0 || mseg[j] < 1 || mseg[j] > 24) continue;
            int r, gg, b;
            ramp(a[j], &r, &gg, &b);
            int cx = left + (mseg[j] - 1) * cell_w, cy = sy0 + mrow[j] * (cell_h + 3);
            for (int y = 0; y < cell_h; y++) {
                for (int x = 0; x < cell_w - 2; x++) set(cx + x, cy + y, r, gg, b);
            }
        }
        snprintf(path, sizeof path, "%s/f%04ld.ppm", argv[3], k);
        FILE *o = fopen(path, "wb");
        if (!o) die("cannot write a frame");
        fprintf(o, "P6\n%d %d\n255\n", W, H);
        if (fwrite(img, 1, (size_t)W * H * 3, o) != (size_t)W * H * 3) die("cannot write a frame");
        if (fclose(o)) die("cannot write a frame");
        free(a);
    }
    printf("viz frames=%ld neurons=%d muscles=%d edges_drawn=%ld\n", frames, nneu, nmus, drawn);
    return 0;
}
