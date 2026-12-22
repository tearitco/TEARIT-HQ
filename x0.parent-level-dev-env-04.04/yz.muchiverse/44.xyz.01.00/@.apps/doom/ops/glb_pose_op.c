/* glb_pose_op.c - pose a skinned glTF model at a time t of one animation
 * clip and write the posed mesh as an OBJ with vertex colours.
 *
 *     glb_pose_op <in.glb> <clip|-> <t> <out.obj>
 *
 * Built on glb_core.c (JSON tree, GLB loader, accessor expansion).
 */

#include "glb_core.c"

#include <png.h>
#include <setjmp.h>

/* ------------------------------------------------------------------ */
/* containers and helpers                                             */
/* ------------------------------------------------------------------ */

typedef struct {
    double m[16]; /* column-major, like glTF */
} Mat4;

typedef struct {
    double t[3];
    double q[4];
    double s[3];
    int has_matrix;
    Mat4 matrix;
} NodeX;

typedef struct {
    double *v;
    size_t n;
    size_t cap;
} DArr;

typedef struct {
    int *v;
    size_t n;
    size_t cap;
} IArr;

static void fail(const char *msg) {
    fprintf(stderr, "glb_pose_op: %s\n", msg);
    exit(2);
}

static void *xmalloc(size_t n) {
    void *p = malloc(n ? n : 1);
    if (!p) fail("out of memory");
    return p;
}

static void *xrealloc(void *p, size_t n) {
    void *q = realloc(p, n ? n : 1);
    if (!q) fail("out of memory");
    return q;
}

static void darr_push(DArr *a, const double *vals, size_t k) {
    if (a->n + k > a->cap) {
        size_t ncap = a->cap ? a->cap : 256;
        while (ncap < a->n + k) ncap *= 2;
        a->v = xrealloc(a->v, ncap * sizeof *a->v);
        a->cap = ncap;
    }
    memcpy(a->v + a->n, vals, k * sizeof *vals);
    a->n += k;
}

static void iarr_push(IArr *a, const int *vals, size_t k) {
    if (a->n + k > a->cap) {
        size_t ncap = a->cap ? a->cap : 256;
        while (ncap < a->n + k) ncap *= 2;
        a->v = xrealloc(a->v, ncap * sizeof *a->v);
        a->cap = ncap;
    }
    memcpy(a->v + a->n, vals, k * sizeof *vals);
    a->n += k;
}

/* ------------------------------------------------------------------ */
/* 4x4 matrices (column-major)                                        */
/* ------------------------------------------------------------------ */

static Mat4 mat_identity(void) {
    Mat4 r = {{1.0, 0.0, 0.0, 0.0,
               0.0, 1.0, 0.0, 0.0,
               0.0, 0.0, 1.0, 0.0,
               0.0, 0.0, 0.0, 1.0}};
    return r;
}

static Mat4 mat_mul(Mat4 a, Mat4 b) {
    Mat4 r;
    int c, row, k;
    for (c = 0; c < 4; c++) {
        for (row = 0; row < 4; row++) {
            double sum = 0.0;
            for (k = 0; k < 4; k++)
                sum += a.m[k * 4 + row] * b.m[c * 4 + k];
            r.m[c * 4 + row] = sum;
        }
    }
    return r;
}

/* T * R * S from translation, rotation quaternion (x y z w), scale. */
static Mat4 mat_trs(const double t[3], const double q[4], const double s[3]) {
    double x = q[0], y = q[1], z = q[2], w = q[3];
    Mat4 r;
    int c, row;

    r.m[0] = 1.0 - 2.0 * (y * y + z * z);
    r.m[1] = 2.0 * (x * y + z * w);
    r.m[2] = 2.0 * (x * z - y * w);
    r.m[3] = 0.0;
    r.m[4] = 2.0 * (x * y - z * w);
    r.m[5] = 1.0 - 2.0 * (x * x + z * z);
    r.m[6] = 2.0 * (y * z + x * w);
    r.m[7] = 0.0;
    r.m[8] = 2.0 * (x * z + y * w);
    r.m[9] = 2.0 * (y * z - x * w);
    r.m[10] = 1.0 - 2.0 * (x * x + y * y);
    r.m[11] = 0.0;
    r.m[12] = t[0];
    r.m[13] = t[1];
    r.m[14] = t[2];
    r.m[15] = 1.0;
    for (c = 0; c < 3; c++)
        for (row = 0; row < 3; row++)
            r.m[c * 4 + row] *= s[c];
    return r;
}

/* ------------------------------------------------------------------ */
/* JSON helpers                                                       */
/* ------------------------------------------------------------------ */

/* Non-negative integer value of a JSON number (index-like fields). */
static int jindex(JV *v, int *out) {
    double d;
    if (!v || v->type != JV_NUMBER) return 0;
    d = v->num;
    if (!(d >= 0.0) || d > 2147483647.0) return 0;
    *out = (int)d;
    return 1;
}

/* Read n numbers from arr (missing entries take the matching def). */
static void read_vec(JV *arr, double *out, int n, const double *defs) {
    int k;
    for (k = 0; k < n; k++)
        out[k] = jnum(jat(arr, k), defs[k]);
}

static float *need_accessor(const Glb *g, int idx, int *count, int *ncomp) {
    float *p = glb_accessor(g, idx, count, ncomp);
    if (!p) fail("missing accessor");
    return p;
}

/* ------------------------------------------------------------------ */
/* node transforms                                                    */
/* ------------------------------------------------------------------ */

static void build_node_xforms(JV *root, NodeX *nx, int nn) {
    static const double def_t[3] = {0.0, 0.0, 0.0};
    static const double def_q[4] = {0.0, 0.0, 0.0, 1.0};
    static const double def_s[3] = {1.0, 1.0, 1.0};
    JV *nodes = jget(root, "nodes");
    int i, k;

    for (i = 0; i < nn; i++) {
        JV *n = jat(nodes, i);
        JV *m = jget(n, "matrix");
        memcpy(nx[i].t, def_t, sizeof def_t);
        memcpy(nx[i].q, def_q, sizeof def_q);
        memcpy(nx[i].s, def_s, sizeof def_s);
        read_vec(jget(n, "translation"), nx[i].t, 3, def_t);
        read_vec(jget(n, "rotation"), nx[i].q, 4, def_q);
        read_vec(jget(n, "scale"), nx[i].s, 3, def_s);
        if (m) {
            for (k = 0; k < 16; k++)
                nx[i].matrix.m[k] = jnum(jat(m, k), (k % 5 == 0) ? 1.0 : 0.0);
            nx[i].has_matrix = 1;
        }
    }
}

static Mat4 node_global(int i, const NodeX *nx, const int *parent,
                        Mat4 *glob, char *state) {
    Mat4 local;
    if (state[i] == 2) return glob[i];
    if (state[i] == 1) fail("cycle in node hierarchy");
    state[i] = 1;
    local = nx[i].has_matrix
                ? nx[i].matrix
                : mat_trs(nx[i].t, nx[i].q, nx[i].s);
    if (parent[i] < 0)
        glob[i] = local;
    else
        glob[i] = mat_mul(node_global(parent[i], nx, parent, glob, state), local);
    state[i] = 2;
    return glob[i];
}

/* ------------------------------------------------------------------ */
/* animation                                                          */
/* ------------------------------------------------------------------ */

/* Exact name first, then the text after the last '|'; file order. */
static JV *find_clip(JV *root, const char *name) {
    JV *anims = jget(root, "animations");
    int i, n = jlen(anims);

    for (i = 0; i < n; i++) {
        const char *nm = jstr(jget(jat(anims, i), "name"));
        if (nm && strcmp(nm, name) == 0) return jat(anims, i);
    }
    for (i = 0; i < n; i++) {
        JV *a = jat(anims, i);
        const char *nm = jstr(jget(a, "name"));
        const char *bar;
        if (!nm) nm = "";
        bar = strrchr(nm, '|');
        if (strcmp(bar ? bar + 1 : nm, name) == 0) return a;
    }
    return NULL;
}

static void quat_slerp(const double a[4], const double b[4], double u,
                       double out[4]) {
    double bb[4];
    double d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    double len;
    int k;

    memcpy(bb, b, sizeof bb);
    if (d < 0.0) {
        for (k = 0; k < 4; k++) bb[k] = -bb[k];
        d = -d;
    }
    if (d > 0.9995) {
        for (k = 0; k < 4; k++) out[k] = a[k] + u * (bb[k] - a[k]);
    } else {
        double th = acos(d);
        double s = sin(th);
        double w0 = sin((1.0 - u) * th) / s;
        double w1 = sin(u * th) / s;
        for (k = 0; k < 4; k++) out[k] = w0 * a[k] + w1 * bb[k];
    }
    len = sqrt(out[0] * out[0] + out[1] * out[1] + out[2] * out[2] +
               out[3] * out[3]);
    if (len > 0.0)
        for (k = 0; k < 4; k++) out[k] /= len;
}

static void sample_channel(const Glb *g, JV *sm, const char *path, double T,
                           NodeX *nx, int node) {
    int ia, oa, tc, tnc, vc, vnc, nkeys, k;
    float *times, *vals;
    const char *interp;
    double val[4] = {0.0, 0.0, 0.0, 0.0};

    if (!jindex(jget(sm, "input"), &ia) || !jindex(jget(sm, "output"), &oa))
        fail("missing accessor");
    times = need_accessor(g, ia, &tc, &tnc);
    vals = need_accessor(g, oa, &vc, &vnc);
    interp = jstr(jget(sm, "interpolation"));
    if (interp && strcmp(interp, "LINEAR") != 0 && strcmp(interp, "STEP") != 0)
        fail("unsupported interpolation");
    if (tnc < 1) fail("bad animation sampler");
    nkeys = tc;
    if (nkeys <= 0 || vnc <= 0 || vc < nkeys)
        fail("bad animation sampler");
    if (strcmp(path, "rotation") == 0) {
        if (vnc < 4) fail("bad rotation sampler");
    } else if (vnc < 3) {
        fail("bad animation sampler");
    }

    if (T <= (double)times[0]) {
        for (k = 0; k < vnc && k < 4; k++) val[k] = vals[k];
    } else if (T >= (double)times[(size_t)(nkeys - 1) * tnc]) {
        size_t base = (size_t)(nkeys - 1) * (size_t)vnc;
        for (k = 0; k < vnc && k < 4; k++) val[k] = vals[base + k];
    } else {
        int i = 0;
        double u;
        const float *A, *B;
        while ((double)times[(size_t)(i + 1) * tnc] < T) i++;
        u = (T - (double)times[(size_t)i * tnc]) /
            ((double)times[(size_t)(i + 1) * tnc] -
             (double)times[(size_t)i * tnc]);
        A = vals + (size_t)i * vnc;
        B = A + vnc;
        if (interp && strcmp(interp, "STEP") == 0) {
            for (k = 0; k < vnc && k < 4; k++) val[k] = A[k];
        } else if (strcmp(path, "rotation") == 0) {
            double a[4], b[4];
            for (k = 0; k < 4; k++) {
                a[k] = A[k];
                b[k] = B[k];
            }
            quat_slerp(a, b, u, val);
        } else {
            for (k = 0; k < vnc && k < 4; k++)
                val[k] = (double)A[k] + u * ((double)B[k] - (double)A[k]);
        }
    }

    if (strcmp(path, "translation") == 0) {
        for (k = 0; k < 3; k++) nx[node].t[k] = val[k];
    } else if (strcmp(path, "rotation") == 0) {
        for (k = 0; k < 4; k++) nx[node].q[k] = val[k];
    } else {
        for (k = 0; k < 3; k++) nx[node].s[k] = val[k];
    }
}

static void apply_animation(const Glb *g, JV *anim, double T, NodeX *nx,
                            int nn) {
    JV *channels = jget(anim, "channels");
    JV *samplers = jget(anim, "samplers");
    int ci;

    for (ci = 0; ci < jlen(channels); ci++) {
        JV *ch = jat(channels, ci);
        JV *target = jget(ch, "target");
        const char *path = jstr(jget(target, "path"));
        int node, si;
        JV *sm;

        if (!jindex(jget(target, "node"), &node)) continue;
        if (node < 0 || node >= nn) continue;
        if (!path) continue;
        if (strcmp(path, "translation") != 0 && strcmp(path, "rotation") != 0 &&
            strcmp(path, "scale") != 0)
            continue;
        if (!jindex(jget(ch, "sampler"), &si)) fail("bad animation sampler");
        sm = jat(samplers, si);
        if (!sm) fail("bad animation sampler");
        sample_channel(g, sm, path, T, nx, node);
    }
}

/* ------------------------------------------------------------------ */
/* texture images (in-memory PNG decode, cached by image index)        */
/* ------------------------------------------------------------------ */

#define TEX_MAX_IMAGES 8

typedef struct {
    int index;          /* image index, or -1 when the slot is unused */
    int ok;             /* 1 when px holds the decoded image */
    int w, h;
    unsigned char *px;  /* w*h*4 RGBA, row 0 is v=0 (top of the PNG) */
} TexImage;

typedef struct {
    TexImage img[TEX_MAX_IMAGES];
    int used;
} TexCache;

typedef struct {
    const unsigned char *data;
    size_t len;
    size_t pos;
} PngSrc;

static void png_src_read(png_structp png, png_bytep out, png_size_t n) {
    PngSrc *s = png_get_io_ptr(png);
    if (n > s->len - s->pos) png_error(png, "png read past bufferView");
    memcpy(out, s->data + s->pos, n);
    s->pos += n;
}

static void tex_cache_init(TexCache *tc) {
    int i;
    memset(tc, 0, sizeof *tc);
    for (i = 0; i < TEX_MAX_IMAGES; i++) tc->img[i].index = -1;
}

static void tex_cache_free(TexCache *tc) {
    int i;
    for (i = 0; i < tc->used; i++) free(tc->img[i].px);
    tc->used = 0;
}

/* Decode a PNG held in memory into a malloc'd w*h*4 RGBA buffer.
 * Returns 0 on success, -1 on any problem (never aborts). */
static int png_decode_mem(const unsigned char *data, size_t len,
                          int *out_w, int *out_h, unsigned char **out_px) {
    png_structp png;
    png_infop info;
    PngSrc src;
    unsigned char *volatile pixels = NULL;
    png_bytep *volatile rows = NULL;
    volatile int ok = 0;

    if (!data || len < 8 || png_sig_cmp((png_const_bytep)data, 0, 8) != 0)
        return -1;

    png = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (!png) return -1;
    info = png_create_info_struct(png);
    if (!info) {
        png_destroy_read_struct(&png, NULL, NULL);
        return -1;
    }
    src.data = data;
    src.len = len;
    src.pos = 0;
    png_set_read_fn(png, &src, png_src_read);

    if (setjmp(png_jmpbuf(png)) != 0) {
        free(rows);
        free(pixels);
        png_destroy_read_struct(&png, &info, NULL);
        return -1;
    }

    png_read_info(png, info);
    {
        png_uint_32 w = png_get_image_width(png, info);
        png_uint_32 h = png_get_image_height(png, info);
        png_size_t rowbytes;
        png_uint_32 y;

        png_set_expand(png);
        png_set_strip_16(png);
        png_set_gray_to_rgb(png);
        png_set_add_alpha(png, 0xff, PNG_FILLER_AFTER);
        (void)png_set_interlace_handling(png);
        png_read_update_info(png, info);

        rowbytes = png_get_rowbytes(png, info);
        if (w == 0 || h == 0 || w > (png_uint_32)INT_MAX ||
            h > (png_uint_32)INT_MAX)
            png_error(png, "png too large");
        if (rowbytes != (png_size_t)w * 4)
            png_error(png, "unexpected png row size");
        if ((size_t)h > SIZE_MAX / ((size_t)w * 4))
            png_error(png, "png too large");

        pixels = malloc((size_t)w * (size_t)h * 4);
        if (!pixels) png_error(png, "out of memory");
        rows = malloc((size_t)h * sizeof *rows);
        if (!rows) png_error(png, "out of memory");
        for (y = 0; y < h; y++)
            rows[y] = pixels + (size_t)y * (size_t)w * 4;
        png_read_image(png, rows);
        png_read_end(png, NULL);

        *out_w = (int)w;
        *out_h = (int)h;
        *out_px = pixels;
        pixels = NULL;
        ok = 1;
    }
    free(rows);
    free(pixels);
    png_destroy_read_struct(&png, &info, NULL);
    return ok ? 0 : -1;
}

/* Decoded image for image index, or NULL (PNG problems are cached as a
 * failure and silently disable texturing for that image). */
static TexImage *tex_image(const Glb *g, TexCache *tc, int image_idx) {
    TexImage *slot;
    JV *img, *bv, *node;
    const char *mime;
    int bvi, i;
    size_t off = 0, blen = 0;
    int w = 0, h = 0;
    unsigned char *px = NULL;

    if (image_idx < 0 || !g->root) return NULL;
    for (i = 0; i < tc->used; i++)
        if (tc->img[i].index == image_idx)
            return tc->img[i].ok ? &tc->img[i] : NULL;
    if (tc->used >= TEX_MAX_IMAGES) return NULL;

    slot = &tc->img[tc->used++];
    slot->index = image_idx;

    img = jat(jget(g->root, "images"), image_idx);
    if (!img) return NULL;
    mime = jstr(jget(img, "mimeType"));
    if (mime && strcmp(mime, "image/png") != 0) return NULL;
    if (!jindex(jget(img, "bufferView"), &bvi)) return NULL;
    bv = jat(jget(g->root, "bufferViews"), bvi);
    if (!bv) return NULL;
    node = jget(bv, "byteOffset");
    if (node && !glb_size(node, &off)) return NULL;
    if (!glb_size(jget(bv, "byteLength"), &blen)) return NULL;
    if (!g->bin || off > g->bin_len || blen > g->bin_len - off) return NULL;
    if (png_decode_mem(g->bin + off, blen, &w, &h, &px) != 0) return NULL;

    slot->ok = 1;
    slot->w = w;
    slot->h = h;
    slot->px = px;
    return slot;
}

/* ------------------------------------------------------------------ */
/* mesh output                                                        */
/* ------------------------------------------------------------------ */

static void emit_node(const Glb *g, JV *root, const Mat4 *glob, int nn,
                      int ni, JV *node, DArr *verts, IArr *faces, int *vbase,
                      TexCache *tc) {
    JV *meshes = jget(root, "meshes");
    JV *materials = jget(root, "materials");
    JV *skins = jget(root, "skins");
    JV *mesh, *prims;
    int mi, pi;
    int skinidx;
    int skinned_node = 0;
    Mat4 *jmats = NULL;
    int njoints = 0;

    if (!jindex(jget(node, "mesh"), &mi)) return;
    mesh = jat(meshes, mi);
    if (!mesh) fail("missing mesh");
    prims = jget(mesh, "primitives");

    if (jindex(jget(node, "skin"), &skinidx)) {
        JV *sk = jat(skins, skinidx);
        if (sk) {
            JV *joints = jget(sk, "joints");
            float *ib = NULL;
            int ibc = 0, ibn = 0, ibidx, k;

            njoints = jlen(joints);
            jmats = xmalloc((size_t)(njoints ? njoints : 1) * sizeof *jmats);
            if (jindex(jget(sk, "inverseBindMatrices"), &ibidx))
                ib = need_accessor(g, ibidx, &ibc, &ibn);
            for (k = 0; k < njoints; k++) {
                int jn;
                Mat4 jg, ibm;

                if (!jindex(jat(joints, k), &jn) || jn < 0 || jn >= nn)
                    fail("bad skin joint");
                jg = glob[jn];
                if (ib && k < ibc && ibn >= 16) {
                    int r;
                    for (r = 0; r < 16; r++)
                        ibm.m[r] = ib[(size_t)k * (size_t)ibn + r];
                } else {
                    ibm = mat_identity();
                }
                jmats[k] = mat_mul(jg, ibm);
            }
            free(ib);
            skinned_node = 1;
        }
    }

    for (pi = 0; pi < jlen(prims); pi++) {
        JV *pr = jat(prims, pi);
        JV *attrs = jget(pr, "attributes");
        JV *mv = jget(pr, "mode");
        int pa, ja = -1, wa = -1, ia;
        int pc, pnc;
        float *P;
        double cr = 1.0, cg = 1.0, cb = 1.0;
        int mati;
        float *J = NULL, *W = NULL;
        int jc = 0, jnc = 0, wc = 0, wnc = 0;
        int skinned;
        int vi, k;
        TexImage *tex = NULL;
        float *UV = NULL;
        int uvc = 0, uvn = 0;

        if (mv && !(mv->type == JV_NUMBER && mv->num == 4.0)) continue;
        if (!jindex(jget(attrs, "POSITION"), &pa))
            fail("missing POSITION accessor");
        P = need_accessor(g, pa, &pc, &pnc);
        if (pnc < 3) fail("bad POSITION accessor");

        if (jindex(jget(pr, "material"), &mati)) {
            JV *mat = jat(materials, mati);
            JV *pbr = jget(mat, "pbrMetallicRoughness");
            JV *bcf = jget(pbr, "baseColorFactor");
            JV *bct = jget(pbr, "baseColorTexture");
            if (bcf) {
                cr = jnum(jat(bcf, 0), 1.0);
                cg = jnum(jat(bcf, 1), 1.0);
                cb = jnum(jat(bcf, 2), 1.0);
            }
            if (bct) {
                int txi, imgi;
                if (jindex(jget(bct, "index"), &txi)) {
                    JV *tx = jat(jget(root, "textures"), txi);
                    if (jindex(jget(tx, "source"), &imgi)) {
                        int tcoord = (int)jnum(jget(bct, "texCoord"), 0.0);
                        char attr[32];
                        int ua;
                        snprintf(attr, sizeof attr, "TEXCOORD_%d", tcoord);
                        if (jindex(jget(attrs, attr), &ua)) {
                            /* glb_accessor does not normalise integers, so a
                             * normalized-integer UV accessor is ignored. */
                            JV *nrm = jget(jat(jget(g->root, "accessors"), ua),
                                           "normalized");
                            if (!(nrm && nrm->type == JV_BOOL &&
                                  nrm->num != 0.0)) {
                                UV = glb_accessor(g, ua, &uvc, &uvn);
                                if (UV && uvn < 2) {
                                    free(UV);
                                    UV = NULL;
                                }
                            }
                        }
                        tex = tex_image(g, tc, imgi);
                    }
                }
            }
        }

        skinned = skinned_node &&
                  jindex(jget(attrs, "JOINTS_0"), &ja) &&
                  jindex(jget(attrs, "WEIGHTS_0"), &wa);
        if (skinned) {
            J = need_accessor(g, ja, &jc, &jnc);
            W = need_accessor(g, wa, &wc, &wnc);
            if (jnc < 4 || wnc < 4 || jc < pc || wc < pc)
                fail("bad skinning accessor");
        }

        for (vi = 0; vi < pc; vi++) {
            double x = P[(size_t)vi * (size_t)pnc + 0];
            double y = P[(size_t)vi * (size_t)pnc + 1];
            double z = P[(size_t)vi * (size_t)pnc + 2];
            double out[6];

            if (skinned) {
                double ox = 0.0, oy = 0.0, oz = 0.0;
                for (k = 0; k < 4; k++) {
                    double w = W[(size_t)vi * (size_t)wnc + k];
                    int ji;
                    const Mat4 *m;

                    if (w == 0.0) continue;
                    ji = (int)J[(size_t)vi * (size_t)jnc + k];
                    if (ji < 0 || ji >= njoints) continue;
                    m = &jmats[ji];
                    ox += w * (m->m[0] * x + m->m[4] * y + m->m[8] * z +
                               m->m[12]);
                    oy += w * (m->m[1] * x + m->m[5] * y + m->m[9] * z +
                               m->m[13]);
                    oz += w * (m->m[2] * x + m->m[6] * y + m->m[10] * z +
                               m->m[14]);
                }
                out[0] = ox;
                out[1] = oy;
                out[2] = oz;
            } else {
                const Mat4 *G = &glob[ni];
                out[0] = G->m[0] * x + G->m[4] * y + G->m[8] * z + G->m[12];
                out[1] = G->m[1] * x + G->m[5] * y + G->m[9] * z + G->m[13];
                out[2] = G->m[2] * x + G->m[6] * y + G->m[10] * z + G->m[14];
            }
            out[3] = cr;
            out[4] = cg;
            out[5] = cb;
            if (tex && UV && vi < uvc) {
                double u = UV[(size_t)vi * (size_t)uvn + 0];
                double v = UV[(size_t)vi * (size_t)uvn + 1];
                const unsigned char *p;
                int tx, ty;

                u -= floor(u);
                v -= floor(v);
                if (!(u >= 0.0 && u < 1.0)) u = 0.0;
                if (!(v >= 0.0 && v < 1.0)) v = 0.0;
                tx = (int)floor(u * (double)tex->w);
                ty = (int)floor(v * (double)tex->h);
                if (tx > tex->w - 1) tx = tex->w - 1;
                if (ty > tex->h - 1) ty = tex->h - 1;
                if (tx < 0) tx = 0;
                if (ty < 0) ty = 0;
                p = tex->px +
                    ((size_t)ty * (size_t)tex->w + (size_t)tx) * 4;
                out[3] = cr * ((double)p[0] / 255.0);
                out[4] = cg * ((double)p[1] / 255.0);
                out[5] = cb * ((double)p[2] / 255.0);
            }
            darr_push(verts, out, 6);
        }
        free(UV);

        if (jindex(jget(pr, "indices"), &ia)) {
            int ic, inc;
            float *I = need_accessor(g, ia, &ic, &inc);
            if (inc < 1) fail("bad indices accessor");
            for (k = 0; k + 2 < ic; k += 3) {
                int f[3];
                f[0] = (int)I[(size_t)k * (size_t)inc] + 1 + *vbase;
                f[1] = (int)I[(size_t)(k + 1) * (size_t)inc] + 1 + *vbase;
                f[2] = (int)I[(size_t)(k + 2) * (size_t)inc] + 1 + *vbase;
                iarr_push(faces, f, 3);
            }
        } else {
            for (k = 0; k + 2 < pc; k += 3) {
                int f[3];
                f[0] = k + 1 + *vbase;
                f[1] = k + 2 + *vbase;
                f[2] = k + 3 + *vbase;
                iarr_push(faces, f, 3);
            }
        }
        *vbase += pc;
    }
    free(jmats);
}

/* ------------------------------------------------------------------ */
/* OBJ writer                                                         */
/* ------------------------------------------------------------------ */

static void put_num(FILE *f, double v) {
    char buf[400];
    snprintf(buf, sizeof buf, "%.4f", v);
    if (strcmp(buf, "-0.0000") == 0) memcpy(buf, "0.0000", 7);
    fputs(buf, f);
}

static const char *base_name(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

static void write_obj(const char *path, const char *inbase, const char *cliparg,
                      double T, const DArr *verts, const IArr *faces) {
    FILE *f = fopen(path, "w");
    size_t i;

    if (!f) fail("cannot write output file");
    fprintf(f, "# glb_pose_op %s clip=%s t=%.4f\n", inbase, cliparg, T);
    for (i = 0; i + 5 < verts->n; i += 6) {
        fputs("v ", f);
        put_num(f, verts->v[i]);
        fputc(' ', f);
        put_num(f, verts->v[i + 1]);
        fputc(' ', f);
        put_num(f, verts->v[i + 2]);
        fputc(' ', f);
        put_num(f, verts->v[i + 3]);
        fputc(' ', f);
        put_num(f, verts->v[i + 4]);
        fputc(' ', f);
        put_num(f, verts->v[i + 5]);
        fputc('\n', f);
    }
    for (i = 0; i + 2 < faces->n; i += 3)
        fprintf(f, "f %d %d %d\n", faces->v[i], faces->v[i + 1],
                faces->v[i + 2]);
    fclose(f);
}

/* ------------------------------------------------------------------ */
/* main                                                               */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv) {
    const char *inpath, *cliparg, *tstr, *outpath;
    double T;
    char *end;
    Glb g;
    JV *root;
    int nnodes, i, k;
    NodeX *nx;
    int *parent;
    Mat4 *glob;
    char *state;
    DArr verts = {0, 0, 0};
    IArr faces = {0, 0, 0};
    int vbase = 0;
    TexCache tc;

    if (argc != 5)
        fail("usage: glb_pose_op <in.glb> <clip|-> <t> <out.obj>");
    inpath = argv[1];
    cliparg = argv[2];
    tstr = argv[3];
    outpath = argv[4];
    T = strtod(tstr, &end);
    if (end == tstr || *end != '\0') fail("bad time argument");

    if (glb_load(inpath, &g) != 0) fail("cannot read glb file");
    root = g.root;

    nnodes = jlen(jget(root, "nodes"));
    nx = xmalloc((size_t)nnodes * sizeof *nx);
    memset(nx, 0, (size_t)nnodes * sizeof *nx);
    build_node_xforms(root, nx, nnodes);

    if (strcmp(cliparg, "-") != 0) {
        JV *anim = find_clip(root, cliparg);
        if (!anim) fail("unknown clip");
        apply_animation(&g, anim, T, nx, nnodes);
    }

    parent = xmalloc((size_t)nnodes * sizeof *parent);
    for (i = 0; i < nnodes; i++) parent[i] = -1;
    for (i = 0; i < nnodes; i++) {
        JV *children = jget(jat(jget(root, "nodes"), i), "children");
        for (k = 0; k < jlen(children); k++) {
            int c;
            if (jindex(jat(children, k), &c) && c >= 0 && c < nnodes)
                parent[c] = i;
        }
    }

    glob = xmalloc((size_t)nnodes * sizeof *glob);
    state = xmalloc((size_t)nnodes);
    memset(state, 0, (size_t)nnodes);
    for (i = 0; i < nnodes; i++) node_global(i, nx, parent, glob, state);

    tex_cache_init(&tc);
    for (i = 0; i < nnodes; i++)
        emit_node(&g, root, glob, nnodes, i, jat(jget(root, "nodes"), i),
                  &verts, &faces, &vbase, &tc);

    write_obj(outpath, base_name(inpath), cliparg, T, &verts, &faces);

    tex_cache_free(&tc);
    free(verts.v);
    free(faces.v);
    free(nx);
    free(parent);
    free(glob);
    free(state);
    glb_free(&g);
    return 0;
}
