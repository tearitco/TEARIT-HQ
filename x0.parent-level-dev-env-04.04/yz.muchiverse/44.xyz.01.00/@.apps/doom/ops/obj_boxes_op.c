/* DRAFTED 2026-12-22 by the free worker opencode/subq-savant-1.4-free (job obj_boxes, task @.apps/doom/jobs/obj_boxes.task.txt), judged by obj_boxes_judge.txt, READ line by line and accepted by Claude; harness case obj_boxes.
 * Why: owner 2026-12-22: first person shows REAL gun models; the engine draws boxes, so a downloaded OBJ is turned into BOX rows (x0 x1 y0 y1 z0 z1 r g b, hand frame, z = barrel) that bv_draw_hand reads. */
/*
 * obj_boxes_op: turn a Wavefront OBJ model into a list of coloured boxes
 * for a voxel engine.
 *
 * Usage: obj_boxes_op <in.obj> <out.pdl> [--grid N] [--length F]
 *                      [--rgb r,g,b] [--flip]
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

typedef struct {
    double x, y, z;
} Vec3;

typedef struct {
    int a, b, c;
} Tri;

typedef struct {
    int w0, w1, h0, h1, l0, l1;
} Box;

typedef struct {
    Vec3 *verts;
    int nverts, capverts;
    Tri *tris;
    int ntris, captris;
    Vec3 mn, mx;
} Model;

static void die(const char *msg)
{
    fprintf(stderr, "obj_boxes_op: %s\n", msg);
    exit(2);
}

static double coord(const Vec3 *p, int axis)
{
    if (axis == 0) return p->x;
    if (axis == 1) return p->y;
    return p->z;
}

static double dist(const Vec3 *a, const Vec3 *b)
{
    double dx = a->x - b->x;
    double dy = a->y - b->y;
    double dz = a->z - b->z;
    return sqrt(dx * dx + dy * dy + dz * dz);
}

static void add_vertex(Model *m, double x, double y, double z)
{
    if (m->nverts == m->capverts) {
        int nc = m->capverts ? m->capverts * 2 : 64;
        Vec3 *nv = realloc(m->verts, (size_t)nc * sizeof(Vec3));
        if (!nv) die("out of memory");
        m->verts = nv;
        m->capverts = nc;
    }
    Vec3 p;
    p.x = x;
    p.y = y;
    p.z = z;
    m->verts[m->nverts++] = p;
    if (m->nverts == 1) {
        m->mn = p;
        m->mx = p;
    } else {
        if (x < m->mn.x) m->mn.x = x;
        if (y < m->mn.y) m->mn.y = y;
        if (z < m->mn.z) m->mn.z = z;
        if (x > m->mx.x) m->mx.x = x;
        if (y > m->mx.y) m->mx.y = y;
        if (z > m->mx.z) m->mx.z = z;
    }
}

static void add_tri(Model *m, int a, int b, int c)
{
    if (m->ntris == m->captris) {
        int nc = m->captris ? m->captris * 2 : 64;
        Tri *nt = realloc(m->tris, (size_t)nc * sizeof(Tri));
        if (!nt) die("out of memory");
        m->tris = nt;
        m->captris = nc;
    }
    m->tris[m->ntris].a = a;
    m->tris[m->ntris].b = b;
    m->tris[m->ntris].c = c;
    m->ntris++;
}

static int next_double(char **pp, double *out)
{
    char *end;
    double d = strtod(*pp, &end);
    if (end == *pp) return 0;
    *pp = end;
    *out = d;
    return 1;
}

/*
 * Read the OBJ file. Only `v x y z` and `f ...` lines matter.  Face indices
 * are resolved immediately (negative ones count back from the vertices read
 * so far) and fan-triangulated.
 */
static void load_obj(const char *path, Model *m)
{
    FILE *f = fopen(path, "r");
    if (!f) die("cannot read input file");

    char *line = NULL;
    size_t cap = 0;
    ssize_t len;

    while ((len = getline(&line, &cap, f)) != -1) {
        char *p = line;

        while (*p == ' ' || *p == '\t' || *p == '\r') p++;
        if (*p == '\0' || *p == '\n' || *p == '#') continue;

        if (*p == 'v' && (p[1] == ' ' || p[1] == '\t')) {
            double x, y, z;
            p++;
            if (!next_double(&p, &x) || !next_double(&p, &y) ||
                !next_double(&p, &z))
                continue;
            add_vertex(m, x, y, z);
        } else if (*p == 'f' && (p[1] == ' ' || p[1] == '\t')) {
            int first = -1;
            int prev = -1;
            int count = 0;
            p++;
            for (;;) {
                char *end;
                long idx, vi;

                while (*p == ' ' || *p == '\t' || *p == '\r') p++;
                if (*p == '\0' || *p == '\n' || *p == '#') break;

                errno = 0;
                idx = strtol(p, &end, 10);
                if (end == p) {
                    /* not a number: skip the malformed token */
                    while (*p && *p != ' ' && *p != '\t' && *p != '\r' &&
                           *p != '\n')
                        p++;
                    continue;
                }
                p = end;
                /* drop the rest of the token (/t, //n, /t/n, ...) */
                while (*p && *p != ' ' && *p != '\t' && *p != '\r' &&
                       *p != '\n')
                    p++;

                if (errno == ERANGE) die("face index out of range");
                if (idx > 0) vi = idx - 1;
                else if (idx < 0) vi = (long)m->nverts + idx;
                else die("face index out of range");
                if (vi < 0 || vi >= (long)m->nverts)
                    die("face index out of range");

                if (count == 0) first = (int)vi;
                else if (count == 1) prev = (int)vi;
                else {
                    add_tri(m, first, prev, (int)vi);
                    prev = (int)vi;
                }
                count++;
            }
        }
    }

    free(line);
    if (ferror(f)) {
        fclose(f);
        die("read error");
    }
    fclose(f);
}

static int parse_long_arg(const char *s, long *out)
{
    char *end;
    long v;

    errno = 0;
    v = strtol(s, &end, 10);
    if (end == s || *end != '\0' || errno == ERANGE) return 0;
    *out = v;
    return 1;
}

static int parse_double_arg(const char *s, double *out)
{
    char *end;
    double v;

    errno = 0;
    v = strtod(s, &end);
    if (end == s || *end != '\0' || errno == ERANGE || !isfinite(v)) return 0;
    *out = v;
    return 1;
}

static int parse_rgb_arg(const char *s, int rgb[3])
{
    const char *p = s;
    int k;

    for (k = 0; k < 3; k++) {
        char *end;
        long v;

        errno = 0;
        v = strtol(p, &end, 10);
        if (end == p || errno == ERANGE || v < 0 || v > 255) return 0;
        rgb[k] = (int)v;
        p = end;
        if (k < 2) {
            if (*p != ',') return 0;
            p++;
        }
    }
    return *p == '\0';
}

static int vox_index(double p, double mn, double v, int n)
{
    double t = floor((p - mn) / v - 1e-6);

    if (t < 0.0) return 0;
    if (t > (double)(n - 1)) return n - 1;
    return (int)t;
}

/* turn -0.0 into +0.0 so printf never emits "-0.000" */
static double clean(double x)
{
    return x == 0.0 ? 0.0 : x;
}

int main(int argc, char **argv)
{
    const char *in = NULL;
    const char *out = NULL;
    int grid = 24;
    double length = 0.9;
    int rgb[3] = {60, 62, 70};
    int flip = 0;
    Model m;
    double ext[3];
    int order[3] = {0, 1, 2};
    int axL, axH, axW;
    double extL, extH, extW, v, s;
    int dims[3], nL, nH, nW;
    size_t total;
    unsigned char *solid, *used;
    Box *boxes;
    int nboxes = 0;
    int i;
    FILE *of;

    for (i = 1; i < argc; i++) {
        const char *a = argv[i];

        if (strcmp(a, "--grid") == 0) {
            long n;
            if (++i >= argc || !parse_long_arg(argv[i], &n) || n < 4 || n > 64)
                die("bad --grid value (allowed 4..64)");
            grid = (int)n;
        } else if (strcmp(a, "--length") == 0) {
            double f;
            if (++i >= argc || !parse_double_arg(argv[i], &f) || f <= 0.0)
                die("bad --length value");
            length = f;
        } else if (strcmp(a, "--rgb") == 0) {
            if (++i >= argc || !parse_rgb_arg(argv[i], rgb))
                die("bad --rgb value");
        } else if (strcmp(a, "--flip") == 0) {
            flip = 1;
        } else if (a[0] == '-' && a[1] != '\0') {
            die("unknown option");
        } else if (in == NULL) {
            in = a;
        } else if (out == NULL) {
            out = a;
        } else {
            die("too many arguments");
        }
    }
    if (in == NULL || out == NULL)
        die("usage: obj_boxes_op <in.obj> <out.pdl> [--grid N] [--length F] "
            "[--rgb r,g,b] [--flip]");

    memset(&m, 0, sizeof m);
    load_obj(in, &m);
    if (m.nverts == 0) die("no vertices");
    if (m.ntris == 0) die("no faces");

    ext[0] = m.mx.x - m.mn.x;
    ext[1] = m.mx.y - m.mn.y;
    ext[2] = m.mx.z - m.mn.z;

    /* longest extent first; on ties the lower original axis wins */
    for (i = 1; i < 3; i++) {
        int key = order[i];
        int j = i - 1;
        while (j >= 0) {
            int cur = order[j];
            int key_first;
            if (ext[key] != ext[cur]) key_first = ext[key] > ext[cur];
            else key_first = key < cur;
            if (!key_first) break;
            order[j + 1] = order[j];
            j--;
        }
        order[j + 1] = key;
    }

    axL = order[0]; /* barrel, becomes OUT-Z */
    axH = order[1]; /* height, becomes OUT-Y */
    axW = order[2]; /* width, becomes OUT-X */
    extL = ext[axL];
    extH = ext[axH];
    extW = ext[axW];
    if (!(extL > 0.0)) die("degenerate model (zero extent)");

    v = extL / (double)grid;
    s = length / extL;

    dims[axL] = grid;
    dims[axH] = (int)ceil(extH / v - 1e-9);
    if (dims[axH] < 1) dims[axH] = 1;
    dims[axW] = (int)ceil(extW / v - 1e-9);
    if (dims[axW] < 1) dims[axW] = 1;

    nL = dims[axL];
    nH = dims[axH];
    nW = dims[axW];
    total = (size_t)nL * (size_t)nH * (size_t)nW;

    solid = calloc(total, 1);
    used = calloc(total, 1);
    if (!solid || !used) die("out of memory");

    /* mark surface voxels by sampling every triangle */
    for (i = 0; i < m.ntris; i++) {
        Vec3 a = m.verts[m.tris[i].a];
        Vec3 b = m.verts[m.tris[i].b];
        Vec3 c = m.verts[m.tris[i].c];
        double e = dist(&a, &b);
        double e2 = dist(&b, &c);
        int steps, si, sj;

        if (e2 > e) e = e2;
        e2 = dist(&c, &a);
        if (e2 > e) e = e2;

        steps = (int)ceil(e / (v / 2.0));
        if (steps < 1) steps = 1;

        for (si = 0; si <= steps; si++) {
            double u = (double)si / (double)steps;
            for (sj = 0; sj <= steps - si; sj++) {
                double t = (double)sj / (double)steps;
                double t0 = 1.0 - u - t;
                Vec3 p;
                int l, h, w;

                p.x = t0 * a.x + u * b.x + t * c.x;
                p.y = t0 * a.y + u * b.y + t * c.y;
                p.z = t0 * a.z + u * b.z + t * c.z;

                l = vox_index(coord(&p, axL), coord(&m.mn, axL), v, nL);
                h = vox_index(coord(&p, axH), coord(&m.mn, axH), v, nH);
                w = vox_index(coord(&p, axW), coord(&m.mn, axW), v, nW);
                if (flip) l = nL - 1 - l;
                solid[((size_t)w * nH + h) * nL + l] = 1;
            }
        }
    }

    /* greedy merge, scanning w, then h, then l fastest */
    boxes = malloc(total * sizeof(Box));
    if (!boxes) die("out of memory");

    for (int w = 0; w < nW; w++) {
        for (int h = 0; h < nH; h++) {
            for (int l = 0; l < nL; l++) {
                size_t id0 = ((size_t)w * nH + h) * nL + l;
                int l1, h1, w1;

                if (!solid[id0] || used[id0]) continue;

                l1 = l;
                while (l1 < nL) {
                    size_t id = ((size_t)w * nH + h) * nL + l1;
                    if (!solid[id] || used[id]) break;
                    l1++;
                }

                h1 = h + 1;
                while (h1 < nH) {
                    int ok = 1;
                    for (int ll = l; ll < l1; ll++) {
                        size_t id = ((size_t)w * nH + h1) * nL + ll;
                        if (!solid[id] || used[id]) {
                            ok = 0;
                            break;
                        }
                    }
                    if (!ok) break;
                    h1++;
                }

                w1 = w + 1;
                while (w1 < nW) {
                    int ok = 1;
                    for (int hh = h; hh < h1 && ok; hh++) {
                        for (int ll = l; ll < l1; ll++) {
                            size_t id = ((size_t)w1 * nH + hh) * nL + ll;
                            if (!solid[id] || used[id]) {
                                ok = 0;
                                break;
                            }
                        }
                    }
                    if (!ok) break;
                    w1++;
                }

                for (int ww = w; ww < w1; ww++)
                    for (int hh = h; hh < h1; hh++)
                        for (int ll = l; ll < l1; ll++)
                            used[((size_t)ww * nH + hh) * nL + ll] = 1;

                boxes[nboxes].w0 = w;
                boxes[nboxes].w1 = w1;
                boxes[nboxes].h0 = h;
                boxes[nboxes].h1 = h1;
                boxes[nboxes].l0 = l;
                boxes[nboxes].l1 = l1;
                nboxes++;
            }
        }
    }

    of = fopen(out, "w");
    if (!of) die("cannot write output file");
    {
        const char *base = strrchr(in, '/');
        base = base ? base + 1 : in;
        fprintf(of, "# obj_boxes_op %s grid=%d length=%.3f boxes=%d\n", base,
                grid, length, nboxes);
    }
    for (i = 0; i < nboxes; i++) {
        const Box *bx = &boxes[i];
        double x0 = clean(((double)bx->w0 * v - extW / 2.0) * s);
        double x1 = clean(((double)bx->w1 * v - extW / 2.0) * s);
        double y0 = clean((double)bx->h0 * v * s);
        double y1 = clean((double)bx->h1 * v * s);
        double z0 = clean((double)bx->l0 * v * s);
        double z1 = clean((double)bx->l1 * v * s);

        fprintf(of,
                "BOX | %.3f | %.3f | %.3f | %.3f | %.3f | %.3f | %d | %d | %d\n",
                x0, x1, y0, y1, z0, z1, rgb[0], rgb[1], rgb[2]);
    }
    if (fclose(of) != 0) die("write error");

    printf("obj_boxes_op: %s grid=%d boxes=%d\n", in, grid, nboxes);
    return 0;
}
