/* creature_gen_op - draw a deterministic creature from a seed and write a RIGGED biped in the house schema-2 rig format (a PROJECTION, derived from creature_kinds.pdl, no ledger touched).
 *   creature_gen_op <seed> <kind> <out_dir> [kinds_file]    writes <out_dir>/rig_<kind>_s<seed>.pdl and <out_dir>/creature_<kind>_s<seed>.card.txt
 * Input: PDL rows for the kind: KIND, AXIS (name|min|max|int|float|pair), GEOM (name|value), PALETTE (name|skin rgb|dark rgb|horn rgb), EYE (name|rgb), ANIM/STATE/TRACK (copied with the kind field removed and {L} / {L+x} expanded).
 * Output: a # comment, 13 RIG colour rows, SCHEMA | rig | 2, the PART rows of the biped rig, then the ANIM/STATE/TRACK rows; plus a key=value card with the drawn axes, height and bone count.
 * Exit 0 ok | 2 usage/bad input | 6 write failed.  Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o creature_gen_op creature_gen_op.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <math.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <unistd.h>
#include <sys/stat.h>

typedef struct { char **f; int n; } Row;
typedef struct {
    char *name;
    double fmin, fmax;
    long long imin, imax;
    char type[16];
    long long ival;
    double value;
} Axis;
typedef struct { char *name; double value; } Geom;
typedef struct { char *name; int skin[3], dark[3], horn[3]; } Palette;
typedef struct { char *name; int rgb[3]; } Eye;
typedef struct {
    Axis *axes; int naxes, capaxes;
    Geom *geoms; int ngeoms, capgeoms;
    Palette *pals; int npals, cappals;
    Eye *eyes; int neyes, capeyes;
    Row *rows; int nrows, caprows;
    int has_kind;
} KindData;
typedef struct { char *s; size_t len, cap; } Buf;

static const char *REQ_AXES[] = {"body_scale", "bulk", "horn_count", "horn_len", "arm_count", "tail_len", "spike_count"};
static const char *REQ_GEOMS[] = {"horn_w", "horn_spread", "spike_w", "spike_len", "tail_w", "jaw_h", "eye_s"};

static int fail2(const char *msg) {
    fprintf(stderr, "creature_gen_op: %s\n", msg);
    return 2;
}
static void *xrealloc(void *p, size_t n) {
    void *q = realloc(p, n);
    if (!q) { fprintf(stderr, "creature_gen_op: out of memory\n"); exit(2); }
    return q;
}
static char *xstrdup(const char *s) {
    size_t n = strlen(s) + 1;
    char *p = xrealloc(NULL, n);
    memcpy(p, s, n);
    return p;
}
static char *trim(char *s) {
    while (*s && isspace((unsigned char)*s)) s++;
    size_t n = strlen(s);
    while (n && isspace((unsigned char)s[n - 1])) s[--n] = '\0';
    return s;
}
static void buf_init(Buf *b) { b->s = NULL; b->len = 0; b->cap = 0; }
static void buf_addn(Buf *b, const char *s, size_t n) {
    if (b->len + n + 1 > b->cap) {
        size_t cap = b->cap ? b->cap * 2 : 1024;
        while (cap < b->len + n + 1) cap *= 2;
        b->s = xrealloc(b->s, cap);
        b->cap = cap;
    }
    memcpy(b->s + b->len, s, n);
    b->len += n;
    b->s[b->len] = '\0';
}
static void buf_add(Buf *b, const char *s) { buf_addn(b, s, strlen(s)); }
static void buf_printf(Buf *b, const char *fmt, ...) {
    char t[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(t, sizeof t, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if ((size_t)n < sizeof t) buf_addn(b, t, (size_t)n);
    else {
        char *big = xrealloc(NULL, (size_t)n + 1);
        va_start(ap, fmt);
        vsnprintf(big, (size_t)n + 1, fmt, ap);
        va_end(ap);
        buf_addn(b, big, (size_t)n);
        free(big);
    }
}
static void buf_f5(Buf *b, double v) {
    char t[64];
    if (v == 0.0) v = 0.0;
    snprintf(t, sizeof t, "%.5g", v);
    buf_add(b, t);
}
static int parse_double(const char *s, double *out) {
    char *end = NULL;
    double v = strtod(s, &end);
    if (!end || end == s || *end) return 0;
    *out = v;
    return 1;
}
static int parse_ll(const char *s, long long *out) {
    char *end = NULL;
    long long v = strtoll(s, &end, 10);
    if (!end || end == s || *end) return 0;
    *out = v;
    return 1;
}
static int parse_rgb(const char *s, int rgb[3]) {
    char *end = NULL;
    for (int i = 0; i < 3; i++) {
        while (*s && isspace((unsigned char)*s)) s++;
        long v = strtol(s, &end, 10);
        if (end == s) return 0;
        rgb[i] = (int)v;
        s = end;
    }
    while (*s && isspace((unsigned char)*s)) s++;
    return *s == '\0';
}
static int split_fields(char *line, char ***out, int *nout) {
    char **f = NULL;
    int n = 0, cap = 0;
    char *p = line;
    for (;;) {
        char *bar = strchr(p, '|');
        if (bar) *bar = '\0';
        char *field = trim(p);
        if (n == cap) { cap = cap ? cap * 2 : 16; f = xrealloc(f, (size_t)cap * sizeof *f); }
        f[n++] = field;
        if (!bar) break;
        p = bar + 1;
    }
    *out = f;
    *nout = n;
    return 0;
}
static void free_fields(char **f, int n) {
    (void)n;
    free(f);
}
static void free_owned_fields(char **f, int n) {
    for (int i = 0; i < n; i++) free(f[i]);
    free(f);
}
static int fail2_clean(const char *msg, KindData *k) {
    for (int i = 0; i < k->naxes; i++) free(k->axes[i].name);
    for (int i = 0; i < k->ngeoms; i++) free(k->geoms[i].name);
    for (int i = 0; i < k->npals; i++) free(k->pals[i].name);
    for (int i = 0; i < k->neyes; i++) free(k->eyes[i].name);
    for (int i = 0; i < k->nrows; i++) free_owned_fields(k->rows[i].f, k->rows[i].n);
    free(k->axes); free(k->geoms); free(k->pals); free(k->eyes); free(k->rows);
    return fail2(msg);
}
static uint32_t prng_next(uint32_t *st) {
    uint32_t x = *st;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return x;
}
static double prng_u(uint32_t *st) {
    return (double)(prng_next(st) >> 8) / 16777216.0;
}
static int load_kinds(const char *path, const char *kind, KindData *k) {
    FILE *in = fopen(path, "r");
    if (!in) return 2;
    char *line = NULL;
    size_t linecap = 0;
    ssize_t len;
    while ((len = getline(&line, &linecap, in)) != -1) {
        (void)len;
        char *s = trim(line);
        if (!*s || *s == '#') continue;
        char **f = NULL;
        int nf = 0;
        split_fields(s, &f, &nf);
        if (nf < 2 || strcmp(f[1], kind)) { free_fields(f, nf); continue; }
        if (!strcmp(f[0], "KIND")) {
            k->has_kind = 1;
        } else if (!strcmp(f[0], "AXIS")) {
            if (nf < 6) { free_fields(f, nf); fclose(in); free(line); return 2; }
            if (k->naxes == k->capaxes) { k->capaxes = k->capaxes ? k->capaxes * 2 : 16; k->axes = xrealloc(k->axes, (size_t)k->capaxes * sizeof *k->axes); }
            Axis *a = &k->axes[k->naxes++];
            memset(a, 0, sizeof *a);
            a->name = xstrdup(f[2]);
            strncpy(a->type, f[5], sizeof a->type - 1);
            if (!strcmp(f[5], "float")) {
                if (!parse_double(f[3], &a->fmin) || !parse_double(f[4], &a->fmax) || a->fmin > a->fmax) { free_fields(f, nf); fclose(in); free(line); return 2; }
            } else if (!strcmp(f[5], "int") || !strcmp(f[5], "pair")) {
                if (!parse_ll(f[3], &a->imin) || !parse_ll(f[4], &a->imax) || a->imin > a->imax) { free_fields(f, nf); fclose(in); free(line); return 2; }
                a->fmin = (double)a->imin; a->fmax = (double)a->imax;
            } else { free_fields(f, nf); fclose(in); free(line); return 2; }
        } else if (!strcmp(f[0], "GEOM")) {
            double gv;
            if (nf < 4 || !parse_double(f[3], &gv)) { free_fields(f, nf); fclose(in); free(line); return 2; }
            if (k->ngeoms == k->capgeoms) { k->capgeoms = k->capgeoms ? k->capgeoms * 2 : 16; k->geoms = xrealloc(k->geoms, (size_t)k->capgeoms * sizeof *k->geoms); }
            Geom *g = &k->geoms[k->ngeoms++];
            g->name = xstrdup(f[2]);
            g->value = gv;
        } else if (!strcmp(f[0], "PALETTE")) {
            int s[3], d[3], h[3];
            if (nf < 6 || !parse_rgb(f[3], s) || !parse_rgb(f[4], d) || !parse_rgb(f[5], h)) { free_fields(f, nf); fclose(in); free(line); return 2; }
            if (k->npals == k->cappals) { k->cappals = k->cappals ? k->cappals * 2 : 8; k->pals = xrealloc(k->pals, (size_t)k->cappals * sizeof *k->pals); }
            Palette *p = &k->pals[k->npals++];
            p->name = xstrdup(f[2]);
            memcpy(p->skin, s, sizeof s);
            memcpy(p->dark, d, sizeof d);
            memcpy(p->horn, h, sizeof h);
        } else if (!strcmp(f[0], "EYE")) {
            int c[3];
            if (nf < 4 || !parse_rgb(f[3], c)) { free_fields(f, nf); fclose(in); free(line); return 2; }
            if (k->neyes == k->capeyes) { k->capeyes = k->capeyes ? k->capeyes * 2 : 8; k->eyes = xrealloc(k->eyes, (size_t)k->capeyes * sizeof *k->eyes); }
            Eye *e = &k->eyes[k->neyes++];
            e->name = xstrdup(f[2]);
            memcpy(e->rgb, c, sizeof c);
        } else if (!strcmp(f[0], "ANIM") || !strcmp(f[0], "STATE") || !strcmp(f[0], "TRACK")) {
            if (k->nrows == k->caprows) { k->caprows = k->caprows ? k->caprows * 2 : 32; k->rows = xrealloc(k->rows, (size_t)k->caprows * sizeof *k->rows); }
            Row *r = &k->rows[k->nrows++];
            r->n = nf - 1;
            r->f = xrealloc(NULL, (size_t)(r->n > 0 ? r->n : 1) * sizeof *r->f);
            r->f[0] = xstrdup(f[0]);
            for (int i = 2; i < nf; i++) r->f[i - 1] = xstrdup(f[i]);
        }
        free_fields(f, nf);
    }
    free(line);
    if (ferror(in) || fclose(in)) return 2;
    return 0;
}
static double axis_get(const KindData *k, const char *name, int *found) {
    for (int i = 0; i < k->naxes; i++) if (!strcmp(k->axes[i].name, name)) { *found = 1; return k->axes[i].value; }
    *found = 0;
    return 0.0;
}
static long long axis_iget(const KindData *k, const char *name, int *found) {
    for (int i = 0; i < k->naxes; i++) if (!strcmp(k->axes[i].name, name)) { *found = 1; return k->axes[i].ival; }
    *found = 0;
    return 0;
}
static double geom_get(const KindData *k, const char *name, int *found) {
    for (int i = 0; i < k->ngeoms; i++) if (!strcmp(k->geoms[i].name, name)) { *found = 1; return k->geoms[i].value; }
    *found = 0;
    return 0.0;
}
static void add_part(char ***parts, int *n, int *cap, const char *name) {
    if (*n == *cap) { *cap = *cap ? *cap * 2 : 32; *parts = xrealloc(*parts, (size_t)*cap * sizeof **parts); }
    (*parts)[(*n)++] = xstrdup(name);
}
static int has_part(char **parts, int n, const char *name) {
    for (int i = 0; i < n; i++) if (!strcmp(parts[i], name)) return 1;
    return 0;
}
static void emit_part(Buf *b, char ***parts, int *nparts, int *capparts, const char *name, const char *parent, int res,
                      double sx, double sy, double sz, double px, double py, double pz, double x, double y, double z, const char *tag) {
    buf_add(b, "PART | "); buf_add(b, name); buf_add(b, " | "); buf_add(b, parent);
    buf_printf(b, " | voxel | %d | ", res);
    buf_f5(b, sx); buf_add(b, " "); buf_f5(b, sy); buf_add(b, " "); buf_f5(b, sz);
    buf_add(b, " | ");
    buf_f5(b, px); buf_add(b, " "); buf_f5(b, py); buf_add(b, " "); buf_f5(b, pz);
    buf_add(b, " | ");
    buf_f5(b, x); buf_add(b, " "); buf_f5(b, y); buf_add(b, " "); buf_f5(b, z);
    buf_add(b, " | 0 0 0 | 1 1 1 | 255 | "); buf_add(b, tag); buf_add(b, "\n");
    add_part(parts, nparts, capparts, name);
}
static void emit_rig(Buf *b, const char *slot, const int rgb[3]) {
    buf_printf(b, "RIG | %s | %d %d %d\n", slot, rgb[0], rgb[1], rgb[2]);
}
static void expand_field(Buf *b, const char *in, double L) {
    const char *p = in;
    while (*p) {
        const char *q = strchr(p, '{');
        if (!q) { buf_add(b, p); return; }
        if (q > p) buf_addn(b, p, (size_t)(q - p));
        const char *end = strchr(q, '}');
        if (end) {
            if (!strncmp(q, "{L}", 3)) { buf_f5(b, L); p = end + 1; continue; }
            if (q[1] == 'L' && (q[2] == '+' || q[2] == '-') && end > q + 3) {
                char num[64];
                size_t nl = (size_t)(end - (q + 3));
                if (nl < sizeof num) {
                    memcpy(num, q + 3, nl);
                    num[nl] = '\0';
                    char *ep = NULL;
                    double d = strtod(num, &ep);
                    if (ep && *ep == '\0') {
                        buf_f5(b, q[2] == '+' ? L + d : L - d);
                        p = end + 1;
                        continue;
                    }
                }
            }
        }
        buf_add(b, "{");
        p = q + 1;
    }
}
static int write_atomic(const char *path, const char *data, size_t n) {
    size_t plen = strlen(path);
    char *tmp = xrealloc(NULL, plen + 5);
    memcpy(tmp, path, plen);
    memcpy(tmp + plen, ".tmp", 5);
    FILE *o = fopen(tmp, "wb");
    if (!o) { free(tmp); return 6; }
    int bad = (n && fwrite(data, 1, n, o) != n);
    if (fclose(o)) bad = 1;
    if (bad || rename(tmp, path)) { remove(tmp); free(tmp); return 6; }
    free(tmp);
    return 0;
}
static int resolve_kinds_file(const char *out_dir, char **path) {
    char exe[PATH_MAX + 1];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (n <= 0) return 2;
    exe[n] = '\0';
    char *slash = strrchr(exe, '/');
    if (!slash) return 2;
    *slash = '\0';
    const char *suffixes[] = {"/../creature_kinds.pdl", "/../../creature_kinds.pdl"};
    for (int i = 0; i < 2; i++) {
        size_t need = strlen(exe) + strlen(suffixes[i]) + 1;
        char *p = xrealloc(NULL, need);
        snprintf(p, need, "%s%s", exe, suffixes[i]);
        FILE *f = fopen(p, "r");
        if (f) { fclose(f); *path = p; return 0; }
        free(p);
    }
    (void)out_dir;
    return 2;
}
int main(int argc, char **argv) {
    if (argc != 4 && argc != 5) return fail2("usage: creature_gen_op <seed> <kind> <out_dir> [kinds_file]");
    long long seed;
    if (!parse_ll(argv[1], &seed)) return fail2("bad seed");
    const char *kind = argv[2];
    const char *out_dir = argv[3];
    if (!kind || !out_dir || !*kind || !*out_dir) return fail2("bad argument");
    char *kinds_file = NULL;
    if (argc == 5) kinds_file = argv[4];
    else if (resolve_kinds_file(out_dir, &kinds_file)) return fail2("no readable kinds file");

    KindData k;
    memset(&k, 0, sizeof k);
    if (load_kinds(kinds_file, kind, &k)) { if (argc == 4) free(kinds_file); return fail2_clean("unreadable kinds file or bad row", &k); }
    if (argc == 4) free(kinds_file);
    if (!k.has_kind) return fail2_clean("unknown kind", &k);
    for (size_t i = 0; i < sizeof REQ_AXES / sizeof *REQ_AXES; i++) {
        int found = 0;
        axis_get(&k, REQ_AXES[i], &found);
        if (!found) return fail2_clean("missing required AXIS", &k);
    }
    for (size_t i = 0; i < sizeof REQ_GEOMS / sizeof *REQ_GEOMS; i++) {
        int found = 0;
        geom_get(&k, REQ_GEOMS[i], &found);
        if (!found) return fail2_clean("missing required GEOM", &k);
    }
    if (k.npals < 1 || k.neyes < 1) return fail2_clean("missing PALETTE or EYE row", &k);

    uint32_t st = (uint32_t)seed;
    if (!st) st = 1;
    for (int i = 0; i < 8; i++) prng_next(&st);
    for (int i = 0; i < k.naxes; i++) {
        Axis *a = &k.axes[i];
        double u = prng_u(&st);
        if (!strcmp(a->type, "int")) {
            a->ival = a->imin + (long long)floor(u * (double)(a->imax - a->imin + 1));
            a->value = (double)a->ival;
        } else if (!strcmp(a->type, "pair")) {
            long long steps = (long long)floor((a->fmax - a->fmin) / 2.0) + 1;
            a->ival = a->imin + 2 * (long long)floor(u * (double)steps);
            a->value = (double)a->ival;
        } else {
            double v = a->fmin + u * (a->fmax - a->fmin);
            char t[64];
            snprintf(t, sizeof t, "%.2f", v);
            sscanf(t, "%lf", &v);
            a->value = v;
        }
    }
    int pidx = (int)floor(prng_u(&st) * (double)k.npals);
    int eidx = (int)floor(prng_u(&st) * (double)k.neyes);
    if (pidx < 0) pidx = 0;
    if (pidx >= k.npals) pidx = k.npals - 1;
    if (eidx < 0) eidx = 0;
    if (eidx >= k.neyes) eidx = k.neyes - 1;
    Palette *pal = &k.pals[pidx];
    Eye *eye = &k.eyes[eidx];

    int found = 0;
    double s = axis_get(&k, "body_scale", &found);
    double b = axis_get(&k, "bulk", &found);
    long long horn_count = axis_iget(&k, "horn_count", &found);
    double horn_len = axis_get(&k, "horn_len", &found);
    long long arm_count = axis_iget(&k, "arm_count", &found);
    double tail_len = axis_get(&k, "tail_len", &found);
    long long spike_count = axis_iget(&k, "spike_count", &found);
    double horn_w = geom_get(&k, "horn_w", &found);
    double horn_spread = geom_get(&k, "horn_spread", &found);
    double spike_w = geom_get(&k, "spike_w", &found);
    double spike_len = geom_get(&k, "spike_len", &found);
    double tail_w = geom_get(&k, "tail_w", &found);
    double jaw_h = geom_get(&k, "jaw_h", &found);
    double eye_s = geom_get(&k, "eye_s", &found);

    double L = 0.675 * s, hh = 0.45 * s, tx = 0.45 * s * b, tz = 0.225 * s * b, ax = 0.225 * s * b;

    Buf rig, card;
    buf_init(&rig);
    buf_init(&card);
    char **parts = NULL;
    int nparts = 0, capparts = 0;

    buf_printf(&rig, "# generated by creature_gen_op: kind %s seed %lld\n", kind, seed);
    emit_rig(&rig, "head", pal->skin);
    emit_rig(&rig, "hair", pal->dark);
    emit_rig(&rig, "torso", pal->skin);
    emit_rig(&rig, "sleeve", pal->skin);
    emit_rig(&rig, "arm", pal->skin);
    emit_rig(&rig, "leg", pal->dark);
    emit_rig(&rig, "shoe", pal->dark);
    emit_rig(&rig, "face", eye->rgb);
    emit_rig(&rig, "horn", pal->horn);
    emit_rig(&rig, "eye", eye->rgb);
    emit_rig(&rig, "spike", pal->horn);
    emit_rig(&rig, "tail", pal->dark);
    emit_rig(&rig, "jaw", pal->dark);
    buf_add(&rig, "SCHEMA | rig | 2\n");

    emit_part(&rig, &parts, &nparts, &capparts, "torso", "-", 8, tx, L, tz, tx / 2.0, 0, tz / 2.0, 0, L, 0, "skin");
    emit_part(&rig, &parts, &nparts, &capparts, "head", "torso", 8, hh, hh, hh, hh / 2.0, 0, hh / 2.0, 0, L, 0, "skin");
    emit_part(&rig, &parts, &nparts, &capparts, "jaw", "head", 4, 0.8 * hh, jaw_h * s, 0.5 * hh, 0.4 * hh, 0, 0.25 * hh, 0, 0, 0.25 * hh, "jaw");
    double e = eye_s * s;
    emit_part(&rig, &parts, &nparts, &capparts, "eye_r", "head", 4, e, e, e, e / 2.0, e / 2.0, 0, 0.25 * hh, 0.6 * hh, 0.5 * hh, "eye");
    emit_part(&rig, &parts, &nparts, &capparts, "eye_l", "head", 4, e, e, e, e / 2.0, e / 2.0, 0, -0.25 * hh, 0.6 * hh, 0.5 * hh, "eye");
    for (long long i = 1; i <= horn_count; i++) {
        char name[64];
        snprintf(name, sizeof name, "horn_%lld", i);
        double x = (double)(i - 1) - (horn_count - 1) / 2.0;
        emit_part(&rig, &parts, &nparts, &capparts, name, "head", 4, horn_w * s, horn_len * s, horn_w * s, horn_w * s / 2.0, 0, horn_w * s / 2.0, x * horn_spread * hh, 0.9 * hh, 0, "horn");
    }
    double arm_x = tx / 2.0 + ax / 2.0;
    emit_part(&rig, &parts, &nparts, &capparts, "arm_r", "torso", 4, ax, L, ax, ax / 2.0, L, ax / 2.0, arm_x, L, 0, "skin");
    emit_part(&rig, &parts, &nparts, &capparts, "arm_l", "torso", 4, ax, L, ax, ax / 2.0, L, ax / 2.0, -arm_x, L, 0, "skin");
    if (arm_count == 4) {
        emit_part(&rig, &parts, &nparts, &capparts, "arm2_r", "torso", 4, ax, L, ax, ax / 2.0, L, ax / 2.0, arm_x, 0.5 * L, 0, "skin");
        emit_part(&rig, &parts, &nparts, &capparts, "arm2_l", "torso", 4, ax, L, ax, ax / 2.0, L, ax / 2.0, -arm_x, 0.5 * L, 0, "skin");
    }
    emit_part(&rig, &parts, &nparts, &capparts, "leg_r", "torso", 4, ax, L, ax, ax / 2.0, L, ax / 2.0, ax / 2.0, 0, 0, "skin");
    emit_part(&rig, &parts, &nparts, &capparts, "leg_l", "torso", 4, ax, L, ax, ax / 2.0, L, ax / 2.0, -ax / 2.0, 0, 0, "skin");
    for (long long i = 1; i <= spike_count; i++) {
        char name[64];
        snprintf(name, sizeof name, "spike_%lld", i);
        double w = spike_w * s, l = spike_len * s;
        emit_part(&rig, &parts, &nparts, &capparts, name, "torso", 4, w, w, l, w / 2.0, w / 2.0, l, 0, L * (spike_count - (i - 1) - 0.5) / (double)spike_count, -tz / 2.0, "spike");
    }
    if (tail_len > 0) {
        double w = tail_w * s, l = tail_len * s;
        emit_part(&rig, &parts, &nparts, &capparts, "tail", "torso", 4, w, w, l, w / 2.0, w / 2.0, l, 0, 0.15 * L, -tz / 2.0, "tail");
    }

    for (int i = 0; i < k.nrows; i++) {
        Row *r = &k.rows[i];
        if (!strcmp(r->f[0], "TRACK")) {
            if (r->n < 3 || !has_part(parts, nparts, r->f[2])) continue;
        }
        for (int j = 0; j < r->n; j++) {
            if (j) buf_add(&rig, " | ");
            expand_field(&rig, r->f[j], L);
        }
        buf_add(&rig, "\n");
    }

    buf_printf(&card, "seed=%lld\n", seed);
    buf_printf(&card, "kind=%s\n", kind);
    buf_printf(&card, "name=%s_s%lld\n", kind, seed);
    buf_printf(&card, "palette=%s\n", pal->name);
    buf_printf(&card, "eye=%s\n", eye->name);
    for (int i = 0; i < k.naxes; i++) {
        Axis *a = &k.axes[i];
        buf_printf(&card, "%s=", a->name);
        if (!strcmp(a->type, "float")) buf_f5(&card, a->value);
        else buf_printf(&card, "%lld", a->ival);
        buf_add(&card, "\n");
    }
    buf_printf(&card, "height=%.3g\n", 1.8 * s);
    buf_printf(&card, "bones=%d\n", nparts);

    size_t dlen = strlen(out_dir);
    size_t base = dlen + strlen(kind) + 64;
    char *rp = xrealloc(NULL, base);
    char *cp = xrealloc(NULL, base);
    snprintf(rp, base, "%s/rig_%s_s%lld.pdl", out_dir, kind, seed);
    snprintf(cp, base, "%s/creature_%s_s%lld.card.txt", out_dir, kind, seed);

    int rc = 0;
    struct stat sb;
    if (stat(out_dir, &sb) != 0) {
        if (mkdir(out_dir, 0755) && errno != EEXIST) rc = 6;
    } else if (!S_ISDIR(sb.st_mode)) rc = 6;
    if (!rc) rc = write_atomic(rp, rig.s ? rig.s : "", rig.len);
    if (!rc) rc = write_atomic(cp, card.s ? card.s : "", card.len);
    if (rc) fprintf(stderr, "creature_gen_op: write failed\n");

    free(rp); free(cp); free(rig.s); free(card.s);
    for (int i = 0; i < nparts; i++) free(parts[i]);
    free(parts);
    for (int i = 0; i < k.naxes; i++) free(k.axes[i].name);
    for (int i = 0; i < k.ngeoms; i++) free(k.geoms[i].name);
    for (int i = 0; i < k.npals; i++) free(k.pals[i].name);
    for (int i = 0; i < k.neyes; i++) free(k.eyes[i].name);
    for (int i = 0; i < k.nrows; i++) free_owned_fields(k.rows[i].f, k.rows[i].n);
    free(k.axes); free(k.geoms); free(k.pals); free(k.eyes); free(k.rows);
    return rc;
}
