/* glb_info_op.c - summarize a GLB file, or print one accessor's stats.
 *
 *   glb_info_op <file.glb>
 *       glb_info: <basename>
 *       nodes=N meshes=M skins=S joints=J animations=A triangles=T
 *       clip <name> duration=<D> channels=<C>      (one per animation)
 *
 *   glb_info_op <file.glb> --acc N
 *       acc N count=<count> comps=<ncomp> sum=<S> min=<m> max=<M>
 *
 * Exits 0 on success and 2 (with one line on stderr, nothing on stdout)
 * for bad arguments, unreadable files, malformed GLB data or a bad
 * accessor index.
 */
#include "glb_core.c"

/* Last path component. */
static const char *op_basename(const char *path) {
    const char *base = path;
    const char *p;
    for (p = path; *p; p++)
        if (*p == '/') base = p + 1;
    return base;
}

/* Accessor index held by the JSON value v, or -1. */
static int op_index(JV *v) {
    int x;
    return glb_int(v, &x) ? x : -1;
}

/* Format like JavaScript's Number.prototype.toFixed(4). */
static void op_fmt4(char *buf, size_t size, double v) {
    if (v == 0.0) v = 0.0; /* print -0 as 0, like JS */
    if (isnan(v)) snprintf(buf, size, "NaN");
    else if (isinf(v)) snprintf(buf, size, v > 0 ? "Infinity" : "-Infinity");
    else snprintf(buf, size, "%.4f", v);
}

static int op_info(const Glb *g, const char *path) {
    JV *root = g->root;
    JV *accessors = jget(root, "accessors");
    JV *meshes = jget(root, "meshes");
    JV *skins = jget(root, "skins");
    JV *animations = jget(root, "animations");
    int nmeshes = jlen(meshes);
    int nskins = jlen(skins);
    int joints = 0;
    double tri = 0.0;
    int i;

    for (i = 0; i < nskins; i++) joints += jlen(jget(jat(skins, i), "joints"));

    for (i = 0; i < nmeshes; i++) {
        JV *prims = jget(jat(meshes, i), "primitives");
        int nprims = jlen(prims);
        int k;
        for (k = 0; k < nprims; k++) {
            JV *pr = jat(prims, k);
            JV *indices;
            JV *cnt;
            if (jnum(jget(pr, "mode"), 4.0) != 4.0) continue;
            indices = jget(pr, "indices");
            if (indices) {
                cnt = jget(jat(accessors, op_index(indices)), "count");
            } else {
                cnt = jget(jat(accessors, op_index(jget(jget(pr, "attributes"), "POSITION"))), "count");
            }
            tri += jnum(cnt, 0.0) / 3.0;
        }
    }

    printf("glb_info: %s\n", op_basename(path));
    printf("nodes=%d meshes=%d skins=%d joints=%d animations=%d triangles=%lld\n",
           jlen(jget(root, "nodes")), nmeshes, nskins, joints, jlen(animations),
           (long long)floor(tri));

    for (i = 0; i < jlen(animations); i++) {
        JV *an = jat(animations, i);
        JV *name = jget(an, "name");
        const char *nm = (name && name->type == JV_STRING && name->str && name->str[0])
                             ? name->str
                             : "-";
        JV *samplers = jget(an, "samplers");
        double dur = 0.0;
        int s;
        for (s = 0; s < jlen(samplers); s++) {
            JV *acc = jat(accessors, op_index(jget(jat(samplers, s), "input")));
            double v = jnum(jat(jget(acc, "max"), 0), 0.0);
            if (v > dur) dur = v;
        }
        printf("clip %s duration=%.3f channels=%d\n", nm, dur, jlen(jget(an, "channels")));
    }
    return 0;
}

static int op_accessor(const Glb *g, int idx) {
    int count = 0;
    int ncomp = 0;
    float *vals = glb_accessor(g, idx, &count, &ncomp);
    double sum = 0.0;
    double mn = INFINITY;
    double mx = -INFINITY;
    size_t total;
    size_t i;
    char ssum[64];
    char smin[64];
    char smax[64];

    if (!vals) {
        fprintf(stderr, "glb_info_op: accessor %d is out of range or unreadable\n", idx);
        return 2;
    }
    total = (size_t)count * (size_t)ncomp;
    for (i = 0; i < total; i++) {
        double v = (double)vals[i];
        sum += v;
        if (v < mn) mn = v;
        if (v > mx) mx = v;
    }
    op_fmt4(ssum, sizeof ssum, sum);
    op_fmt4(smin, sizeof smin, mn);
    op_fmt4(smax, sizeof smax, mx);
    printf("acc %d count=%d comps=%d sum=%s min=%s max=%s\n",
           idx, count, ncomp, ssum, smin, smax);
    free(vals);
    return 0;
}

int main(int argc, char **argv) {
    Glb g;
    int rc;

    if (argc == 2) {
        if (glb_load(argv[1], &g) != 0) {
            fprintf(stderr, "glb_info_op: cannot read GLB file '%s'\n", argv[1]);
            return 2;
        }
        rc = op_info(&g, argv[1]);
        glb_free(&g);
        return rc;
    }

    if (argc == 4 && strcmp(argv[2], "--acc") == 0) {
        char *end = NULL;
        long n;
        errno = 0;
        n = strtol(argv[3], &end, 10);
        if (errno != 0 || end == argv[3] || *end != '\0' || n < INT_MIN || n > INT_MAX) {
            fprintf(stderr, "glb_info_op: bad accessor index '%s'\n", argv[3]);
            return 2;
        }
        if (glb_load(argv[1], &g) != 0) {
            fprintf(stderr, "glb_info_op: cannot read GLB file '%s'\n", argv[1]);
            return 2;
        }
        rc = op_accessor(&g, (int)n);
        glb_free(&g);
        return rc;
    }

    fprintf(stderr, "usage: glb_info_op <file.glb> [--acc N]\n");
    return 2;
}
