/* DRAFTED 2026-12-22 by the free worker opencode/big-pickle (job vox_bake on the Mac, task @.apps/doom/jobs/vox_bake.task.txt), judged by vox_bake_judge.txt, READ line by line and accepted by Claude; harness case vox_bake. Step S3 of D258 (animated enemies by baked voxel animation). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <limits.h>
#include <errno.h>

#define MAX_DIM 64
#define MAX_SAMPLES 2048
#define DEFAULT_GREY (180.0 / 255.0)

typedef struct {
    double x, y, z;
    double r, g, b;
} Vertex;

typedef struct {
    int a, b, c;
} Triangle;

typedef struct {
    Vertex *v;
    size_t nv, cv;
    Triangle *t;
    size_t nt, ct;
} Mesh;

typedef struct {
    double count, sr, sg, sb;
} Cell;

static int fail(const char *msg)
{
    fprintf(stderr, "vox_bake_op: %s\n", msg);
    return 2;
}

static int is_space(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\v' || c == '\f';
}

static char *next_token(char **p)
{
    char *s = *p;
    char *e;
    while (*s && is_space(*s)) s++;
    if (!*s) {
        *p = s;
        return NULL;
    }
    e = s;
    while (*e && !is_space(*e)) e++;
    if (*e) *e++ = '\0';
    *p = e;
    return s;
}

static int read_line(FILE *f, char **buf, size_t *cap)
{
    size_t n = 0;
    int c;
    while ((c = fgetc(f)) != EOF) {
        if (n + 2 > *cap) {
            size_t nc = (*cap) * 2;
            char *nb = realloc(*buf, nc);
            if (!nb) return -1;
            *buf = nb;
            *cap = nc;
        }
        if (c == '\n') {
            (*buf)[n] = '\0';
            return 1;
        }
        (*buf)[n++] = (char)c;
    }
    if (ferror(f)) return -1;
    if (n == 0) return 0;
    (*buf)[n] = '\0';
    return 1;
}

static int parse_double(const char *tok, double *out)
{
    char *end;
    double val;
    if (!tok) return 0;
    val = strtod(tok, &end);
    if (end == tok || *end != '\0' || !isfinite(val)) return 0;
    *out = val;
    return 1;
}

static int parse_int(const char *tok, int *out)
{
    char *end;
    long val;
    if (!tok) return 0;
    errno = 0;
    val = strtol(tok, &end, 10);
    if (end == tok || *end != '\0' || errno == ERANGE ||
        val < INT_MIN || val > INT_MAX) return 0;
    *out = (int)val;
    return 1;
}

static int parse_face_index(const char *tok, size_t nv)
{
    char *end;
    long v;
    if (!tok || nv > (size_t)INT_MAX) return -1;
    v = strtol(tok, &end, 10);
    if (end == tok || (*end != '\0' && *end != '/') || v == LONG_MIN) return -1;
    if (v < 0) {
        if (-v > (long)nv) return -1;
        v = (long)nv + v + 1;
    }
    if (v < 1 || (size_t)v > nv) return -1;
    return (int)(v - 1);
}

static void mesh_free(Mesh *m)
{
    free(m->v);
    free(m->t);
    m->v = NULL;
    m->t = NULL;
    m->nv = m->cv = m->nt = m->ct = 0;
}

static int mesh_add_vertex(Mesh *m, const Vertex *v)
{
    if (m->nv == m->cv) {
        size_t nc = m->cv ? m->cv * 2 : 256;
        Vertex *nv = realloc(m->v, nc * sizeof(*nv));
        if (!nv) return 0;
        m->v = nv;
        m->cv = nc;
    }
    m->v[m->nv++] = *v;
    return 1;
}

static int mesh_add_triangle(Mesh *m, int a, int b, int c)
{
    Triangle t;
    t.a = a;
    t.b = b;
    t.c = c;
    if (m->nt == m->ct) {
        size_t nc = m->ct ? m->ct * 2 : 512;
        Triangle *nt = realloc(m->t, nc * sizeof(*nt));
        if (!nt) return 0;
        m->t = nt;
        m->ct = nc;
    }
    m->t[m->nt++] = t;
    return 1;
}

static int load_obj(const char *path, Mesh *m)
{
    FILE *f = fopen(path, "r");
    char *line;
    size_t cap = 256;
    int status;
    int ok = 1;
    if (!f) return 0;
    line = malloc(cap);
    if (!line) {
        fclose(f);
        return 0;
    }
    while ((status = read_line(f, &line, &cap)) == 1) {
        char *p = line;
        char *tag = next_token(&p);
        if (!tag) continue;
        if (strcmp(tag, "v") == 0) {
            char *tx = next_token(&p);
            char *ty = next_token(&p);
            char *tz = next_token(&p);
            char *tr, *tg, *tb;
            double x, y, z, r, g, b;
            Vertex v;
            if (!parse_double(tx, &x) || !parse_double(ty, &y) ||
                !parse_double(tz, &z)) continue;
            r = g = b = DEFAULT_GREY;
            tr = next_token(&p);
            tg = next_token(&p);
            tb = next_token(&p);
            if (tr && tg && tb && parse_double(tr, &r) &&
                parse_double(tg, &g) && parse_double(tb, &b)) {
                if (r < 0.0) r = 0.0;
                if (r > 1.0) r = 1.0;
                if (g < 0.0) g = 0.0;
                if (g > 1.0) g = 1.0;
                if (b < 0.0) b = 0.0;
                if (b > 1.0) b = 1.0;
            }
            v.x = x; v.y = y; v.z = z;
            v.r = r; v.g = g; v.b = b;
            if (!mesh_add_vertex(m, &v)) {
                ok = 0;
                break;
            }
        } else if (strcmp(tag, "f") == 0) {
            int *ids = NULL;
            size_t n = 0, icap = 0;
            char *tok;
            int bad = 0;
            while ((tok = next_token(&p)) != NULL) {
                int id = parse_face_index(tok, m->nv);
                if (id < 0) {
                    bad = 1;
                    break;
                }
                if (n == icap) {
                    size_t nc = icap ? icap * 2 : 16;
                    int *ni = realloc(ids, nc * sizeof(*ni));
                    if (!ni) {
                        bad = 1;
                        break;
                    }
                    ids = ni;
                    icap = nc;
                }
                ids[n++] = id;
            }
            if (!bad && n >= 3) {
                for (size_t i = 1; i + 1 < n; i++) {
                    if (!mesh_add_triangle(m, ids[0], ids[i], ids[i + 1])) {
                        bad = 1;
                        break;
                    }
                }
            }
            free(ids);
            if (bad) {
                ok = 0;
                break;
            }
        }
    }
    free(line);
    fclose(f);
    if (status < 0) ok = 0;
    if (!ok || m->nv == 0 || m->nt == 0) {
        mesh_free(m);
        return 0;
    }
    return 1;
}

static int parse_dims(char **argv, int *pos, int dim[3])
{
    for (int k = 0; k < 3; k++) {
        int d;
        if (!parse_int(argv[*pos + k], &d) || d < 1 || d > MAX_DIM) return 0;
        dim[k] = d;
    }
    *pos += 3;
    return 1;
}

static double clamp_channel(double v)
{
    if (v < 0.0) v = 0.0;
    if (v > 255.0) v = 255.0;
    return floor(v + 0.5);
}

static int clamp_index(double val, int d)
{
    if (!(val > 0.0)) return 0;
    if (val >= (double)d) return d - 1;
    return (int)val;
}

static int run_fit(int argc, char **argv)
{
    int dim[3] = {0, 0, 0};
    int have_dim = 0;
    const char **files = NULL;
    int nfiles = 0, cfiles = 0;
    double mn[3] = {0, 0, 0}, mx[3] = {0, 0, 0};
    double ext[3], scale = -1.0, ox, oy, oz;
    int i;

    for (i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--dim") == 0) {
            if (have_dim || i + 3 >= argc) {
                free(files);
                return fail("invalid --dim argument");
            }
            int p = i + 1;
            if (!parse_dims(argv, &p, dim)) {
                free(files);
                return fail("invalid dimension");
            }
            i = p - 1;
            have_dim = 1;
        } else {
            if (nfiles == cfiles) {
                int nc = cfiles ? cfiles * 2 : 8;
                const char **nf = realloc(files, (size_t)nc * sizeof(*nf));
                if (!nf) {
                    free(files);
                    return fail("out of memory");
                }
                files = nf;
                cfiles = nc;
            }
            files[nfiles++] = argv[i];
        }
    }
    if (!have_dim || nfiles == 0) {
        free(files);
        return fail("fit requires input files and --dim X Y Z");
    }
    for (i = 0; i < nfiles; i++) {
        Mesh m = {0};
        if (!load_obj(files[i], &m)) {
            free(files);
            mesh_free(&m);
            return fail("unreadable or invalid OBJ input");
        }
        if (i == 0) {
            mn[0] = mx[0] = m.v[0].x;
            mn[1] = mx[1] = m.v[0].y;
            mn[2] = mx[2] = m.v[0].z;
        }
        for (size_t k = 0; k < m.nv; k++) {
            Vertex *v = &m.v[k];
            if (v->x < mn[0]) mn[0] = v->x;
            if (v->x > mx[0]) mx[0] = v->x;
            if (v->y < mn[1]) mn[1] = v->y;
            if (v->y > mx[1]) mx[1] = v->y;
            if (v->z < mn[2]) mn[2] = v->z;
            if (v->z > mx[2]) mx[2] = v->z;
        }
        mesh_free(&m);
    }
    free(files);
    for (int k = 0; k < 3; k++) {
        ext[k] = mx[k] - mn[k];
        if (ext[k] > 0.0) {
            double s = (double)dim[k] / ext[k];
            if (scale < 0.0 || s < scale) scale = s;
        }
    }
    if (scale < 0.0 || !isfinite(scale)) return fail("degenerate bounding box");
    scale *= 0.999;
    ox = (mn[0] + mx[0]) * 0.5 - (double)dim[0] / (2.0 * scale);
    oy = mn[1];
    oz = (mn[2] + mx[2]) * 0.5 - (double)dim[2] / (2.0 * scale);
    printf("FIT scale=%.6f origin=%.6f %.6f %.6f\n", scale, ox, oy, oz);
    return 0;
}

static double edge_len(const Vertex *a, const Vertex *b)
{
    double dx = b->x - a->x, dy = b->y - a->y, dz = b->z - a->z;
    return sqrt(dx * dx + dy * dy + dz * dz);
}

static int run_bake(int argc, char **argv)
{
    const char *pos[2] = {NULL, NULL};
    int npos = 0;
    int dim[3] = {0, 0, 0};
    int have_dim = 0, have_scale = 0, have_origin = 0;
    double scale = 0.0, origin[3] = {0, 0, 0};
    Mesh m = {0};
    Cell *cells = NULL;
    size_t total;
    FILE *out = NULL;
    int nmarked = 0;
    int i;

    for (i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--dim") == 0) {
            if (have_dim || i + 3 >= argc) return fail("invalid --dim argument");
            int p = i + 1;
            if (!parse_dims(argv, &p, dim)) return fail("invalid dimension");
            i = p - 1;
            have_dim = 1;
        } else if (strcmp(argv[i], "--scale") == 0) {
            double s;
            if (have_scale || i + 1 >= argc) return fail("invalid --scale argument");
            if (!parse_double(argv[++i], &s) || !(s > 0.0)) {
                return fail("invalid scale");
            }
            scale = s;
            have_scale = 1;
        } else if (strcmp(argv[i], "--origin") == 0) {
            if (have_origin || i + 3 >= argc) return fail("invalid --origin argument");
            for (int k = 0; k < 3; k++) {
                if (!parse_double(argv[i + 1 + k], &origin[k])) {
                    return fail("invalid origin");
                }
            }
            i += 3;
            have_origin = 1;
        } else {
            if (npos >= 2) return fail("too many arguments");
            pos[npos++] = argv[i];
        }
    }
    if (npos != 2 || !have_dim || !have_scale || !have_origin) {
        return fail("bake requires <in.obj> <out.vframe> --dim --scale --origin");
    }
    if (!load_obj(pos[0], &m)) {
        mesh_free(&m);
        return fail("unreadable or invalid OBJ input");
    }
    total = (size_t)dim[0] * (size_t)dim[1] * (size_t)dim[2];
    cells = calloc(total, sizeof(*cells));
    if (!cells) {
        mesh_free(&m);
        return fail("out of memory");
    }

    for (size_t t = 0; t < m.nt; t++) {
        const Vertex *A = &m.v[m.t[t].a];
        const Vertex *B = &m.v[m.t[t].b];
        const Vertex *C = &m.v[m.t[t].c];
        double longest = edge_len(A, B);
        double e = edge_len(A, C);
        double nf;
        int N;
        if (e > longest) longest = e;
        e = edge_len(B, C);
        if (e > longest) longest = e;
        nf = ceil(2.0 * scale * longest);
        if (!isfinite(nf) || nf < 1.0) nf = 1.0;
        if (nf > (double)MAX_SAMPLES) nf = (double)MAX_SAMPLES;
        N = (int)nf;
        for (int uu = 0; uu <= N; uu++) {
            double u = (double)uu / (double)N;
            for (int vv = 0; uu + vv <= N; vv++) {
                double v = (double)vv / (double)N;
                double w = 1.0 - u - v;
                double px = w * A->x + u * B->x + v * C->x;
                double py = w * A->y + u * B->y + v * C->y;
                double pz = w * A->z + u * B->z + v * C->z;
                double pr = w * A->r + u * B->r + v * C->r;
                double pg = w * A->g + u * B->g + v * C->g;
                double pb = w * A->b + u * B->b + v * C->b;
                int ix = clamp_index(floor((px - origin[0]) * scale), dim[0]);
                int iy = clamp_index(floor((py - origin[1]) * scale), dim[1]);
                int iz = clamp_index(floor((pz - origin[2]) * scale), dim[2]);
                Cell *cell = &cells[(size_t)ix + (size_t)dim[0] *
                                    ((size_t)iy + (size_t)dim[1] * (size_t)iz)];
                cell->count += 1.0;
                cell->sr += pr;
                cell->sg += pg;
                cell->sb += pb;
            }
        }
    }

    out = fopen(pos[1], "w");
    if (!out) {
        free(cells);
        mesh_free(&m);
        return fail("cannot open output file");
    }
    for (size_t k = 0; k < total; k++) {
        if (cells[k].count > 0.0) nmarked++;
    }
    fprintf(out, "# vframe dim=%d,%d,%d voxels=%d\n",
            dim[0], dim[1], dim[2], nmarked);
    for (int z = 0; z < dim[2]; z++) {
        for (int y = 0; y < dim[1]; y++) {
            for (int x = 0; x < dim[0]; x++) {
                size_t k = (size_t)x + (size_t)dim[0] *
                           ((size_t)y + (size_t)dim[1] * (size_t)z);
                Cell *c = &cells[k];
                if (c->count > 0.0) {
                    int r = (int)clamp_channel(c->sr / c->count * 255.0);
                    int g = (int)clamp_channel(c->sg / c->count * 255.0);
                    int b = (int)clamp_channel(c->sb / c->count * 255.0);
                    fprintf(out, "V %d %d %d %d %d %d\n", x, y, z, r, g, b);
                }
            }
        }
    }
    if (ferror(out) || fclose(out) != 0) {
        free(cells);
        mesh_free(&m);
        return fail("cannot write output file");
    }
    free(cells);
    mesh_free(&m);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) return fail("missing verb");
    if (strcmp(argv[1], "fit") == 0) return run_fit(argc, argv);
    if (strcmp(argv[1], "bake") == 0) return run_bake(argc, argv);
    return fail("unknown verb");
}
