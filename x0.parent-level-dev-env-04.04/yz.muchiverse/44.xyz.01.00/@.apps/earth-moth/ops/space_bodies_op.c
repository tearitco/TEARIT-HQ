/* space_bodies_op.c - the bodies in the space around the Earth globe, on the SAME page (owner 2026-12-21: planets near Earth on page planet_charlie; a Mothra base copy on each; Venus, a metal sun, the Andromeda planets a1_<hash>).
 *
 *   space_bodies_op <book dir> gen            read <book>/space.pdl and the base model, write <book>/models/space.free.txt
 *   space_bodies_op <book dir> a1 <n> <seed>  append n Andromeda planets a1_<hash> to space.pdl (deterministic from the seed; an id already there is skipped)
 *   space_bodies_op <book dir> list           print `id cx cy` of every body (the cells the jumps use)
 *
 * <book>/space.pdl (data; the ONE place a body lives; the driver turns every BODY row into a jump):
 *   SPACE | centre_height | -92       height of every ball centre (= the globe centre height; piece_project_op copies the result before the first ANCHOR)
 *   SPACE | base_scale | 0.0312       scale of a Mothra base copy (same as the ledger piece on the globe, so all bases are to scale)
 *   SPACE | origin | 96 | 80          the base model source point (models/mothra_base.geom3d.txt ORIGIN)
 *   BODY | id | cx | cy | radius | #rrggbb | base 0 or 1 | label     ball centre cell, radius in cells, a Mothra base copy on its top
 * a1 layout: a grid far from Earth, column = i % 4 at cx = 620 + 260 * column, row = i / 4 at cy = 100 + 260 * row; radius = 30 + hash % 60; colour from the hash; id a1_<6 hex of FNV-1a of "a1:<seed>:<i>">.
 * gen writes: the ball `GEO | SEG | <id> | h | r | c | c | cx,cy | cx,cy | #rrggbb` (equal endpoints = a ball) and, when base = 1, every shape of the base model moved to the top of the ball (cell x,y -> cx + (x - ox) * s, cy + (y - oy) * s; heights -> centre_height + r + z * s; radii and half sizes * s). No rotation.
 * Exit: 0 ok; 2 usage; 3 a row is invalid; 4 space.pdl or the base model missing; 5 write failed. Judge: jobs/space_bodies_judge.txt.
 * Not built: bodies in motion, the Andromeda suns (2 to 6), the planet generator palettes on a1 planets (colour here is from the hash).
 * Build: gcc -std=gnu11 -O2 -Wall -Wextra -o ops/+x/space_bodies_op.+x ops/space_bodies_op.c -lm */
#define _GNU_SOURCE
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAXB 64
#define PB 4400

typedef struct {
    char id[40], color[10], label[80];
    int cx, cy, r, base, frontier;
} Body;

static Body bodies[MAXB];
static int nb;
static double centre_h = -92.0, bscale = 0.0312, ox = 96, oy = 80;
static char g_fmodel[64] = "frontier_lod";   /* SPACE | frontier_model */
static char g_anchor_list[256] = "";   /* SPACE | anchor | moon,mars: bodies whose copies are ANCHOR groups (tilted onto the ball by the engine); the env SB_ANCHOR overrides, an empty one means none */
static int is_anchored(const char *id) { const char *e = getenv("SB_ANCHOR"); const char *l = e ? e : g_anchor_list; return l[0] && strstr(l, id) != NULL; }
static double fscale = 0.0020, fox = 200, foy = 256, fdx = 5, fdy = 0;   /* the frontier copy: SPACE | frontier_scale, frontier_origin, frontier_offset */

static int split(char *ln, char **fl, int max) {
    int n = 0;
    for (char *p = ln; n < max;) {
        fl[n++] = p;
        char *q = strchr(p, '|');
        if (!q) {
            break;
        }
        *q = 0;
        p = q + 1;
    }
    for (int i = 0; i < n; i++) {
        while (*fl[i] == ' ') {
            fl[i]++;
        }
        size_t L = strlen(fl[i]);
        while (L && (fl[i][L - 1] == ' ' || fl[i][L - 1] == '\n' || fl[i][L - 1] == '\r')) {
            fl[i][--L] = 0;
        }
    }
    return n;
}
static int num(const char *s, double *v) {
    char *e;
    *v = strtod(s, &e);
    return s[0] && !*e;
}
static int idok(const char *s) {
    size_t n = strlen(s);
    if (!n || n > 30) {
        return 0;
    }
    for (; *s; s++) {
        if (!isalnum((unsigned char)*s) && *s != '_' && *s != '-') {
            return 0;
        }
    }
    return 1;
}
static int colorok(const char *s) {
    if (s[0] != '#' || strlen(s) != 7) {
        return 0;
    }
    for (int i = 1; i < 7; i++) {
        if (!isxdigit((unsigned char)s[i])) {
            return 0;
        }
    }
    return 1;
}
static int has(const char *id) {
    for (int i = 0; i < nb; i++) {
        if (!strcmp(bodies[i].id, id)) {
            return 1;
        }
    }
    return 0;
}

static int load(const char *dir) {
    char path[PB], ln[600];
    snprintf(path, sizeof path, "%s/space.pdl", dir);
    FILE *f = fopen(path, "r");
    if (!f) {
        return 4;
    }
    nb = 0;
    while (fgets(ln, sizeof ln, f)) {
        char *fl[10];
        double v[4];
        if (ln[0] == '#') {
            continue;
        }
        int n = split(ln, fl, 10);
        if (n >= 3 && !strcmp(fl[0], "SPACE")) {
            if (!strcmp(fl[1], "frontier_model")) { snprintf(g_fmodel, sizeof g_fmodel, "%.60s", fl[2]); }
            else if (!strcmp(fl[1], "anchor")) { snprintf(g_anchor_list, sizeof g_anchor_list, "%s", fl[2]); }
            else if (!strcmp(fl[1], "centre_height") && num(fl[2], &v[0])) {
                centre_h = v[0];
            } else if (!strcmp(fl[1], "base_scale") && num(fl[2], &v[0]) && v[0] > 0 && v[0] < 10) {
                bscale = v[0];
            } else if (!strcmp(fl[1], "frontier_scale") && num(fl[2], &v[0]) && v[0] > 0 && v[0] < 10) {
                fscale = v[0];
            } else if (!strcmp(fl[1], "frontier_origin") && n >= 4 && num(fl[2], &v[0]) && num(fl[3], &v[1])) {
                fox = v[0];
                foy = v[1];
            } else if (!strcmp(fl[1], "frontier_offset") && n >= 4 && num(fl[2], &v[0]) && num(fl[3], &v[1])) {
                fdx = v[0];
                fdy = v[1];
            } else if (!strcmp(fl[1], "origin") && n >= 4 && num(fl[2], &v[0]) && num(fl[3], &v[1])) {
                ox = v[0];
                oy = v[1];
            } else {
                fclose(f);
                return 3;
            }
        } else if (n >= 7 && !strcmp(fl[0], "BODY")) {
            if (nb >= MAXB || !idok(fl[1]) || has(fl[1]) || !num(fl[2], &v[0]) || !num(fl[3], &v[1]) || !num(fl[4], &v[2]) || !colorok(fl[5]) || !num(fl[6], &v[3]) || v[0] < 0 || v[0] > 2000 || v[1] < 0 || v[1] > 2000 || v[2] < 1 || v[2] > 500 || (v[3] != 0 && v[3] != 1)) {
                fclose(f);
                return 3;
            }
            Body *b = &bodies[nb++];
            snprintf(b->id, sizeof b->id, "%s", fl[1]);
            snprintf(b->color, sizeof b->color, "%s", fl[5]);
            snprintf(b->label, sizeof b->label, "%s", n >= 8 ? fl[7] : fl[1]);
            b->cx = (int)v[0];
            b->cy = (int)v[1];
            b->r = (int)v[2];
            b->base = (int)v[3];
            b->frontier = (n >= 9 && !strcmp(fl[8], "1")) ? 1 : 0;
        }
    }
    fclose(f);
    return 0;
}

/* the model being placed: scale, source point, offset from the ball centre (cells) and a name tag (the Mothra base at the pole, the frontier beside it) */
static double ecale = 0.0312, eox = 96, eoy = 80, edx = 0, edy = 0;
static const char *etag = "";
/* a base shape's numbers -> the ball's top: x/y points "a,b" -> "cx + (a - eox) * s" */
static void pt(char *out, size_t cap, const char *in, const Body *b) {
    double x, y;
    if (sscanf(in, "%lf,%lf", &x, &y) == 2) {
        snprintf(out, cap, "%.4f,%.4f", b->cx + edx + (x - eox) * ecale, b->cy + edy + (y - eoy) * ecale);
    } else {
        snprintf(out, cap, "0,0");
    }
}

static int emit_base(FILE *o, const char *model, const Body *b) {
    FILE *m = fopen(model, "r");
    char ln[1200];
    if (!m) {
        return 4;
    }
    double top = centre_h + sqrt((double)b->r * b->r - edx * edx - edy * edy);
    /* ANCHORED COPY (2026-12-21, D255 option 6): the copy is an ANCHOR group (model rows verbatim, scaled about the source origin onto the anchor cell); the engine lifts it onto the ball under the anchor and turns it to the ball surface (bv_render_3d.c frame loop, balls since 2026-12-21). */
    if (is_anchored(b->id)) {      /* SB_ANCHOR=moon,mars (a list of body ids): those bodies get ANCHOR groups (tilted onto the ball by the engine); default none = flat baked copies. SB_SKIP=mothra,frontier leaves a copy out (bisecting). Balls are always written first. */
    fprintf(o, "ANCHOR | %.4f | %.4f | %.6f | %.4f | %.4f | 0.0000\n", b->cx + edx - 0.5, b->cy + edy - 0.5, ecale, eox, eoy);
    while (fgets(ln, sizeof ln, m)) {
        char *gf[16]; char copy[1200];
        if (strncmp(ln, "GEO", 3)) continue;
        snprintf(copy, sizeof copy, "%s", ln);
        int gn = split(copy, gf, 16);
        if (gn < 9) continue;
        fprintf(o, "GEO | %s | %s%s_%s", gf[1], b->id, etag, gf[2]);
        for (int q = 3; q < gn; q++) fprintf(o, " | %s", gf[q]);
        fputc(0x0a, o);
    }
    fclose(m);
    return 0;
    }      /* end of the Moon-only anchored path; every other body is baked below */
    while (fgets(ln, sizeof ln, m)) {
        char *fl[16];
        char c1[64], c2[64], name[120];
        if (strncmp(ln, "GEO", 3)) {
            continue;
        }
        int n = split(ln, fl, 16);
        if (n < 9) {
            continue;
        }
        snprintf(name, sizeof name, "%s%s_%s", b->id, etag, fl[2]);
        if (!strcmp(fl[1], "PRISM") && n >= 9) {
            char pts[1000] = "", one[64];
            char *sv = NULL;
            char buf[900];
            snprintf(buf, sizeof buf, "%s", fl[7]);
            for (char *t = strtok_r(buf, " ", &sv); t; t = strtok_r(NULL, " ", &sv)) {
                pt(one, sizeof one, t, b);
                if (pts[0]) {
                    strncat(pts, " ", sizeof pts - strlen(pts) - 1);
                }
                strncat(pts, one, sizeof pts - strlen(pts) - 1);
            }
            fprintf(o, "GEO | PRISM | %s | %.5f | %.5f | %s | %s | %s | %s\n", name, top + atof(fl[3]) * ecale, top + atof(fl[4]) * ecale, fl[5], fl[6], pts, fl[8]);
        } else if (!strcmp(fl[1], "SEG") && n >= 10) {
            pt(c1, sizeof c1, fl[7], b);
            pt(c2, sizeof c2, fl[8], b);
            fprintf(o, "GEO | SEG | %s | %.5f | %.6f | %s | %s | %s | %s | %s\n", name, top + atof(fl[3]) * ecale, atof(fl[4]) * ecale, fl[5], fl[6], c1, c2, fl[9]);
        } else if (!strcmp(fl[1], "CYL") && n >= 11) {
            fprintf(o, "GEO | CYL | %s | %.5f | %.5f | %s | %s | %.4f | %.4f | %.6f | %s\n", name, top + atof(fl[3]) * ecale, top + atof(fl[4]) * ecale, fl[5], fl[6], b->cx + edx + (atof(fl[7]) - eox) * ecale, b->cy + edy + (atof(fl[8]) - eoy) * ecale, atof(fl[9]) * ecale, fl[10]);
        } else if (!strcmp(fl[1], "BOX") && n >= 13) {
            fprintf(o, "GEO | BOX | %s | %.5f | %.5f | %s | %s | %s | %.4f | %.4f | %.6f | %.6f | %s\n", name, top + atof(fl[3]) * ecale, top + atof(fl[4]) * ecale, fl[5], fl[6], fl[7], b->cx + edx + (atof(fl[8]) - eox) * ecale, b->cy + edy + (atof(fl[9]) - eoy) * ecale, atof(fl[10]) * ecale, atof(fl[11]) * ecale, fl[12]);
        }
    }
    fclose(m);
    return 0;
}

static unsigned fnv(const char *s) {
    unsigned h = 2166136261u;
    for (; *s; s++) {
        h = (h ^ (unsigned char)*s) * 16777619u;
    }
    h ^= h >> 16;   /* final mix (murmur3 style): keys that differ in one character must not give neighbouring ids */
    h *= 0x85ebca6bu;
    h ^= h >> 13;
    h *= 0xc2b2ae35u;
    h ^= h >> 16;
    return h;
}

static int a1_op(const char *dir, int n, const char *seed) {
    char path[PB], key[80], id[40];
    FILE *f;
    if (n < 1 || n > 40 || strlen(seed) > 30 || !idok(seed)) {
        return 2;
    }
    snprintf(path, sizeof path, "%s/space.pdl", dir);
    int rc = load(dir);
    if (rc) {
        return rc;
    }
    f = fopen(path, "a");
    if (!f) {
        return 5;
    }
    int added = 0;
    for (int i = 0; i < n; i++) {
        snprintf(key, sizeof key, "a1:%s:%d", seed, i);
        unsigned h = fnv(key);
        snprintf(id, sizeof id, "a1_%06x", h & 0xffffff);
        if (has(id)) {
            continue;
        }
        int r = 30 + (int)((h >> 8) % 60);
        unsigned c = (h >> 4) & 0xffffff;
        int cr = 70 + (int)(c & 0x7f), cg = 70 + (int)((c >> 7) & 0x7f), cb = 70 + (int)((c >> 14) & 0x7f);
        fprintf(f, "BODY | %s | %d | %d | %d | #%02x%02x%02x | 1 | Andromeda %s\n", id, 620 + 260 * (i % 4), 100 + 260 * (i / 4), r, cr, cg, cb, id);
        added++;
    }
    if (fclose(f) != 0) {
        return 5;
    }
    printf("added %d\n", added);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 3 || (strcmp(argv[2], "gen") && strcmp(argv[2], "list") && strcmp(argv[2], "a1")) || (!strcmp(argv[2], "a1") && argc != 5) || (strcmp(argv[2], "a1") && argc != 3)) {
        fprintf(stderr, "usage: space_bodies_op <book dir> gen|list | a1 <n> <seed>\n");
        return 2;
    }
    if (!strcmp(argv[2], "a1")) {
        char *e;
        long n = strtol(argv[3], &e, 10);
        if (!argv[3][0] || *e) {
            return 2;
        }
        return a1_op(argv[1], (int)n, argv[4]);
    }
    int rc = load(argv[1]);
    if (rc) {
        fprintf(stderr, "space_bodies_op: space.pdl %s\n", rc == 4 ? "missing" : "invalid");
        return rc;
    }
    if (!strcmp(argv[2], "list")) {
        for (int i = 0; i < nb; i++) {
            printf("%s %d %d\n", bodies[i].id, bodies[i].cx, bodies[i].cy);
        }
        return 0;
    }
    char model[PB], out[PB], tmp[PB];
    snprintf(model, sizeof model, "%s/models/mothra_base.geom3d.txt", argv[1]);
    snprintf(out, sizeof out, "%s/models/space.free.txt", argv[1]);
    snprintf(tmp, sizeof tmp, "%s.tmp", out);
    FILE *o = fopen(tmp, "w");
    if (!o) {
        return 5;
    }
    fprintf(o, "# space_bodies_op (generated from space.pdl; do not edit): balls and Mothra base copies in page cell space, copied by piece_project_op before the first ANCHOR\n");
    /* BALLS FIRST (2026-12-21, found by a research agent with numbers): a ball written after an ANCHOR row is read by the loader as part of that group and takes its scale and offset (Mars loaded as a 0.098-cell ball inside the Moon frontier). Every ball goes before the first ANCHOR. */
    for (int i = 0; i < nb; i++) {
        Body *b = &bodies[i];
        fprintf(o, "GEO | SEG | %s | %.5f | %d | %s | %s | %d,%d | %d,%d | %s\n", b->id, centre_h, b->r, "ball", "ball", b->cx, b->cy, b->cx, b->cy, b->color);
    }
    int nbase = 0, nfr = 0;
    /* ORDER (2026-12-21, found by the engine group diagnostic: the anchored Moon frontier group held 1670 shapes, every flat body that followed it): an ANCHOR group runs until the NEXT ANCHOR row, so pass 0 writes every FLAT (baked) body and pass 1 the ANCHORED ones (SB_ANCHOR), last. */
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < nb; i++) {
        Body *b = &bodies[i]; { int anc = is_anchored(b->id) ? 1 : 0; if (anc != pass) continue; }
        if (b->base && !(getenv("SB_SKIP") && strstr(getenv("SB_SKIP"), "mothra"))) {
            ecale = bscale; eox = ox; eoy = oy; edx = 0; edy = 0; etag = "";
            int r2 = emit_base(o, model, b);
            if (r2) {
                fclose(o);
                remove(tmp);
                fprintf(stderr, "space_bodies_op: base model missing\n");
                return r2;
            }
            nbase++;
        }
        if (b->frontier && !(getenv("SB_SKIP") && strstr(getenv("SB_SKIP"), "frontier"))) {
            char fm[PB];
            snprintf(fm, sizeof fm, "%s/models/%s.geom3d.txt", argv[1], g_fmodel);   /* SPACE | frontier_model | <name>: the frontier model of EVERY body (default frontier_lod, the coarse 59 rows with roofs and floors only) */
            if (access(fm, R_OK) != 0) snprintf(fm, sizeof fm, "%s/models/frontier_lod.geom3d.txt", argv[1]);
            if (getenv("SB_MODEL")) snprintf(fm, sizeof fm, "%s", getenv("SB_MODEL"));   /* test override: a model file path for every body */
            ecale = fscale; eox = fox; eoy = foy; edx = fdx; edy = fdy; etag = "_f";
            int r3 = emit_base(o, fm, b);
            if (r3) {
                fclose(o);
                remove(tmp);
                fprintf(stderr, "space_bodies_op: frontier model missing\n");
                return r3;
            }
            nfr++;
        }
    }
    if (fclose(o) != 0 || rename(tmp, out) != 0) {
        remove(tmp);
        return 5;
    }
    printf("gen %d bodies, %d bases, %d frontiers\n", nb, nbase, nfr);
    return 0;
}
