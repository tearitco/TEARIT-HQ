/* bv_gpu_raymarch.c - see bv_gpu_raymarch.h + BV-GPU-RENDER-DESIGN.md.
 *
 * Headless EGL (surfaceless) + GLES 3.0. A fullscreen triangle runs a
 * fragment-shader Amanatides-Woo DDA over a GL_R8UI 3D texture of the
 * voxel grid, plus flat-colour AABB slab tests for entities/sky
 * bodies. Renders to an RGBA8 FBO; glReadPixels -> the caller's
 * buffer (rows flipped to top-left origin).
 *
 * One-shot mode (default): build + tear down per call. Persistent mode
 * (bv_gpu_set_persistent(1), used by bv_render_3d --daemon): context,
 * program and textures stay resident; each call is uniform updates +
 * a grid re-upload + draw + readback. */

#define _GNU_SOURCE
#include "bv_gpu_raymarch.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <math.h>

#ifdef _WIN32
#include "bv_gpu_win.h"   /* the same egl and gl calls, answered by the graphics driver through WGL */
#else
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#endif
#include <time.h>

static int g_dbg = 0;
#define DBG(...) do { if (g_dbg) fprintf(stderr, "bv_gpu: " __VA_ARGS__); } while (0)

/* ---- shaders ---- */
static const char *VS_SRC =
"#version 300 es\n"
"void main() {\n"
"  vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));\n"
"  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
"}\n";

/* The fragment shader is its own file, ops/bv_raymarch.frag (owner 2026-10-27: the shader in a file of its own, one source, edited and relaunched without a C rebuild,
 * like arrow_config.txt). It is read when the GL context is created. Where: BV_SHADER_FILE, else the path bv_render_3d gives bv_gpu_set_shader_path (the house copy), else
 * next to the running binary (../bv_raymarch.frag, ./bv_raymarch.frag), else ./bv_raymarch.frag or ./ops/bv_raymarch.frag from the working directory. Not found = this
 * function says so on stderr and the GPU path is off (the caller falls back to the CPU raymarch). */
static char s_fs_path[4096];
/* The highest solid level of grid column (gx, gz), or -1 (column outside the grid or empty). The cutaway uses it as the floor the character stands on: the cells above it are
 * the ones that may be blended, the floor and everything below (a planet under a hovering ship) never. Solid = a legend glyph, as the shader reads it. */
int bv_gpu_column_top(const BvGpuScene *s, int gx, int gz) {
    if (!s || !s->grid || gx < 0 || gz < 0 || gx >= s->board_w || gz >= s->board_h) return -1;
    for (int l = s->z_count - 1; l >= 0; l--) {
        unsigned char b = s->grid[gx + gz * s->board_w + l * s->board_w * s->board_h];
        for (int i = 0; i < s->legend_n && i < BV_GPU_MAX_LEGEND; i++) if (s->legend_glyph[i] == b) return l;
    }
    return -1;
}
int bv_gpu_solid_at(const BvGpuScene *s, double x, double y, double z) {
    if (!s || !s->grid) return 0;
    int gx = (int)floor(x), gl = (int)floor(y), gz = (int)floor(z);
    if (gx < 0 || gz < 0 || gl < 0 || gx >= s->board_w || gz >= s->board_h || gl >= s->z_count) return 0;
    unsigned char b = s->grid[gx + gz * s->board_w + gl * s->board_w * s->board_h];
    for (int i = 0; i < s->legend_n && i < BV_GPU_MAX_LEGEND; i++) if (s->legend_glyph[i] == b) return 1;
    return 0;
}
double bv_gpu_pull_in(const BvGpuScene *s, const double target[3], double eye[3], int steps) {
    if (steps < 1) steps = 1;
    if (!bv_gpu_solid_at(s, eye[0], eye[1], eye[2])) return 1.0;
    for (int k = 1; k <= steps; k++) {
        double t = 1.0 - (double)k / steps, p[3] = { target[0] + (eye[0] - target[0]) * t, target[1] + (eye[1] - target[1]) * t, target[2] + (eye[2] - target[2]) * t };
        if (!bv_gpu_solid_at(s, p[0], p[1], p[2])) {
            double t2 = t - 1.0 / steps; if (t2 < 0) t2 = 0;
            double q[3] = { target[0] + (eye[0] - target[0]) * t2, target[1] + (eye[1] - target[1]) * t2, target[2] + (eye[2] - target[2]) * t2 };
            if (bv_gpu_solid_at(s, q[0], q[1], q[2])) t2 = t, q[0] = p[0], q[1] = p[1], q[2] = p[2];
            eye[0] = q[0]; eye[1] = q[1]; eye[2] = q[2]; return t2;
        }
    }
    return 0.0;
}
void bv_gpu_set_shader_path(const char *path) { snprintf(s_fs_path, sizeof s_fs_path, "%s", path ? path : ""); }
static char *load_fs(void) {
    char cand[6][4200]; int n = 0; const char *env = getenv("BV_SHADER_FILE");
    if (env && env[0]) snprintf(cand[n++], sizeof cand[0], "%s", env);
    if (s_fs_path[0]) snprintf(cand[n++], sizeof cand[0], "%s", s_fs_path);
    { char exe[4096]; ssize_t k = readlink("/proc/self/exe", exe, sizeof exe - 1);
      if (k > 0) { exe[k] = 0; char *sl = strrchr(exe, '/'); if (sl) { *sl = 0; snprintf(cand[n++], sizeof cand[0], "%s/../bv_raymarch.frag", exe); snprintf(cand[n++], sizeof cand[0], "%s/bv_raymarch.frag", exe); } } }
    snprintf(cand[n++], sizeof cand[0], "bv_raymarch.frag"); snprintf(cand[n++], sizeof cand[0], "ops/bv_raymarch.frag");
    for (int i = 0; i < n; i++) {
        FILE *f = fopen(cand[i], "rb"); if (!f) continue;
        fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
        if (sz < 100 || sz > (1 << 20)) { fclose(f); continue; }
        char *t = malloc((size_t)sz + 1); if (!t) { fclose(f); return NULL; }
        size_t got = fread(t, 1, (size_t)sz, f); fclose(f); t[got] = 0; return t;
    }
    fprintf(stderr, "bv_gpu: bv_raymarch.frag not found (BV_SHADER_FILE, bv_gpu_set_shader_path, next to the binary, ./ or ./ops/): GPU path off\n");
    return NULL;
}

/* ---- resident state (persistent mode) ---- */
static int        s_persist = 0;
static EGLDisplay s_dpy = EGL_NO_DISPLAY;
static EGLContext s_ctx = EGL_NO_CONTEXT;
static GLuint     s_tex_ptex = 0;   /* unit 7: the tile pictures of tile-faced pieces (24x24 x BV_GPU_MAX_PTEX layers) */
static GLuint     s_tex_geo = 0;    /* unit 8: the true-geometry shapes, RGBA32F, 8 texels wide x BV_GPU_MAX_GEO rows (one row per shape; see bv_raymarch.frag u_gtex) */
static GLuint     s_prog = 0, s_vao = 0, s_fbo = 0, s_rbo = 0, s_tex_grid = 0, s_tex_leg = 0, s_tex_terr = 0, s_tex_mdl = 0, s_tex_atlas = 0, s_tex_cells = 0, s_tex_para = 0;
static int        s_maker_id = -1;            /* maker_id currently uploaded to s_tex_atlas / s_tex_cells */
static int        s_para_id = -1, s_para_ver = -1;
static int        s_fw = 0, s_fh = 0;          /* current FBO size */
static int        s_gw = 0, s_gh = 0, s_gd = 0; /* current grid-tex dims */
static int        s_leg_alloc = 0;            /* legend tex storage created */
static int        s_terr_alloc = 0;           /* terrain-array storage created */
static int        s_mdl_alloc = 0;
/* TRIANGLE MESH (2026-12-20): three data textures, 4096 texels wide, rebuilt only when BvGpuScene.mesh_ver changes (units 9, 10, 11; see bv_raymarch.frag mesh_ray) */
static GLuint     s_tex_mtri = 0, s_tex_mcell = 0, s_tex_mlist = 0;
static unsigned   s_mesh_loaded_ver = 0; static int s_mesh_ok = 0, s_mesh_n[3] = { 0, 0, 0 }; static float s_mesh_min[4] = { 0, 0, 0, 1 };
/* cached uniform locations (glGetUniformLocation is a string lookup) */
static struct {
    GLint mesh, mpos, myaw, mmin, mn, mcol, mcol1, mcol2, mcol3, mcolx, mtri, mcell, mlist, ninst, ipos, iyaw, iinfo, icol, mslot;   /* bv_mesh_upload() below builds the textures these name */
    GLint gpal_on, gpal, np, pp, pc, ngeo, gtex, gup, gpv, cl_n, cl_a, cl_b, cloud_on, cloud_clump, cloud_pct, cloud_seed, cloud, globe, space, globe_c, under, nl, amb_on, amb, lpos, lcol, zoff, rock, maker, mk, atlas, cells, para, para_on, para_size, para_loop, eye, fwd, right, up, focal, res, wext, grid, leg, terr, lbbox, light, sky, clear, fog_start, fog_end, nbox, bup, bpv, bmin, bmax, bcol, bmdl, mdl, mdim, wire_edge, wire_thin, cut, cuty, cutp, cutr, cuta, cutt, cutb, ptex, plants, plant_seed;
} s_u;

/* TRIANGLE MESH upload (2026-12-20): parse the makehuman_grid_op blob (format in bv_gpu_raymarch.h) and build the three data textures, 4096 texels wide. Returns 1 when the mesh is usable.
 * Every size is checked against the byte length BEFORE anything is read, and the grid is limited (a texture is at most 4096 x 4096 texels), so a damaged or hostile file cannot read out of range. */
static unsigned bv_rd32(const unsigned char *p) { return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24); }
static float bv_rdf(const unsigned char *p) { unsigned u = bv_rd32(p); float f; memcpy(&f, &u, 4); return f; }
static GLuint bv_mesh_tex(GLenum ifmt, GLenum fmt, GLenum type, size_t texels, const void *data_padded) {
    GLuint t = 0; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
    GLsizei rows = (GLsizei)((texels + 4095) / 4096); if (rows < 1) rows = 1;
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, (GLint)ifmt, 4096, rows, 0, fmt, type, data_padded);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}
/* Three small empty textures of the right TYPES on units 9, 10, 11. GLES refuses a draw (GL_INVALID_OPERATION 0x502) when samplers of different types (sampler2D, usampler2D) point at the SAME
 * texture unit, even if the code path that reads them never runs, and an unset sampler uniform points at unit 0. So the mesh samplers are ALWAYS aimed at 9..11 and these dummies sit there
 * whenever no mesh is loaded (found by bv_gpu_mesh_test "none", 2026-12-20: every board WITHOUT a mesh would have drawn nothing). */
static void bv_mesh_dummy(void) {
    static float tf[4096 * 4]; static unsigned tu[4096 * 2];
    memset(tf, 0, sizeof tf); memset(tu, 0, sizeof tu);
    if (s_tex_mtri) glDeleteTextures(1, &s_tex_mtri);
    if (s_tex_mcell) glDeleteTextures(1, &s_tex_mcell);
    if (s_tex_mlist) glDeleteTextures(1, &s_tex_mlist);
    glActiveTexture(GL_TEXTURE9);  s_tex_mtri = bv_mesh_tex(GL_RGBA32F, GL_RGBA, GL_FLOAT, 1, tf);
    glActiveTexture(GL_TEXTURE10); s_tex_mcell = bv_mesh_tex(GL_RG32UI, GL_RG_INTEGER, GL_UNSIGNED_INT, 1, tu);
    glActiveTexture(GL_TEXTURE11); s_tex_mlist = bv_mesh_tex(GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, 1, tu);
    glActiveTexture(GL_TEXTURE0);
    s_mesh_ok = 0;
}
static int bv_mesh_upload(const unsigned char *b, unsigned long len) {
    if (s_tex_mtri) { glDeleteTextures(1, &s_tex_mtri); s_tex_mtri = 0; }
    if (s_tex_mcell) { glDeleteTextures(1, &s_tex_mcell); s_tex_mcell = 0; }
    if (s_tex_mlist) { glDeleteTextures(1, &s_tex_mlist); s_tex_mlist = 0; }
    unsigned magic = len >= 4 ? bv_rd32(b) : 0; int v2 = magic == 0x4D475232u;   /* v2 = v1 + a trailer: one material byte per triangle (0..7), padded to 4 bytes */
    if (len < 40 || (magic != 0x4D475231u && !v2)) return 0;
    unsigned nx = bv_rd32(b + 4), ny = bv_rd32(b + 8), nz = bv_rd32(b + 12), nt = bv_rd32(b + 16), nl = bv_rd32(b + 20);
    if (!nx || !ny || !nz || nx > 512 || ny > 512 || nz > 512 || !nt) return 0;
    unsigned long ncell = (unsigned long)nx * ny * nz;
    if (ncell > 4096UL * 4096UL || (unsigned long)nt * 3 > 4096UL * 4096UL || nl > 4096UL * 4096UL) return 0;
    unsigned long need = 40 + 36UL * nt + 8UL * ncell + 4UL * nl + (v2 ? ((unsigned long)nt + 3) & ~3UL : 0);
    if (need != len) return 0;
    const unsigned char *tp = b + 40, *cp = tp + 36UL * nt, *lp = cp + 8UL * ncell;
    size_t ttex = (size_t)nt * 3, trows = (ttex + 4095) / 4096, crows = (ncell + 4095) / 4096, lrows = ((size_t)nl + 4095) / 4096; if (!crows) crows = 1; if (!lrows) lrows = 1;
    float *tf = (float *)calloc(trows * 4096 * 4, sizeof(float));
    unsigned *cf = (unsigned *)calloc(crows * 4096 * 2, sizeof(unsigned)), *lf = (unsigned *)calloc(lrows * 4096, sizeof(unsigned));
    if (!tf || !cf || !lf) { free(tf); free(cf); free(lf); return 0; }
    for (unsigned k = 0; k < nt; k++) for (int v = 0; v < 3; v++) for (int c = 0; c < 3; c++) tf[((size_t)k * 3 + v) * 4 + c] = bv_rdf(tp + 36UL * k + 12 * v + 4 * c);   /* w = 0 */
    if (v2) { const unsigned char *mp = lp + 4UL * nl; for (unsigned k = 0; k < nt; k++) tf[(size_t)k * 3 * 4 + 3] = (float)(mp[k] > 7 ? 7 : mp[k]); }   /* the material number rides in the w of texel 3k */
    for (unsigned long i = 0; i < ncell; i++) { unsigned off = bv_rd32(cp + 8 * i), cnt = bv_rd32(cp + 8 * i + 4); if ((unsigned long)off + cnt > nl) { free(tf); free(cf); free(lf); return 0; } cf[i * 2] = off; cf[i * 2 + 1] = cnt; }
    for (unsigned i = 0; i < nl; i++) { unsigned tk = bv_rd32(lp + 4UL * i); if (tk >= nt) { free(tf); free(cf); free(lf); return 0; } lf[i] = tk; }
    glActiveTexture(GL_TEXTURE9);  s_tex_mtri = bv_mesh_tex(GL_RGBA32F, GL_RGBA, GL_FLOAT, ttex, tf);
    glActiveTexture(GL_TEXTURE10); s_tex_mcell = bv_mesh_tex(GL_RG32UI, GL_RG_INTEGER, GL_UNSIGNED_INT, ncell, cf);
    glActiveTexture(GL_TEXTURE11); s_tex_mlist = bv_mesh_tex(GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, nl, lf);
    glActiveTexture(GL_TEXTURE0);
    free(tf); free(cf); free(lf);
    s_mesh_n[0] = (int)nx; s_mesh_n[1] = (int)ny; s_mesh_n[2] = (int)nz;
    s_mesh_min[0] = bv_rdf(b + 24); s_mesh_min[1] = bv_rdf(b + 28); s_mesh_min[2] = bv_rdf(b + 32); s_mesh_min[3] = bv_rdf(b + 36);
    return s_mesh_min[3] > 0.0f;
}

static GLuint compile(GLenum type, const char *src) {
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &src, NULL);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096]; log[0] = '\0';
        glGetShaderInfoLog(sh, sizeof(log), NULL, log);
        fprintf(stderr, "bv_gpu: %s shader compile failed: %s\n",
                type == GL_VERTEX_SHADER ? "vertex" : "fragment", log);
        glDeleteShader(sh);
        return 0;
    }
    return sh;
}

/* create EGL display+context+program+VAO if not already present */
static int gl_ensure_context(void) {
    if (s_ctx != EGL_NO_CONTEXT) return 0;
    if (getenv("BV_GPU_DEBUG")) g_dbg = 1;

    EGLDisplay dpy = EGL_NO_DISPLAY;
    PFNEGLGETPLATFORMDISPLAYEXTPROC getPlatformDisplay =
        (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    if (getPlatformDisplay)
        dpy = getPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL);
    if (dpy == EGL_NO_DISPLAY) dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (dpy == EGL_NO_DISPLAY) { DBG("no EGL display\n"); return 1; }

    EGLint emaj = 0, emin = 0;
    if (!eglInitialize(dpy, &emaj, &emin)) { DBG("eglInitialize 0x%x\n", eglGetError()); return 1; }
    DBG("EGL %d.%d %s\n", emaj, emin, eglQueryString(dpy, EGL_VENDOR));
    if (!eglBindAPI(EGL_OPENGL_ES_API)) { DBG("bindAPI failed\n"); eglTerminate(dpy); return 1; }

    EGLint cfg_attr[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_NONE
    };
    EGLConfig cfg; EGLint ncfg = 0;
    if (!eglChooseConfig(dpy, cfg_attr, &cfg, 1, &ncfg) || ncfg < 1) {
        DBG("chooseConfig failed\n"); eglTerminate(dpy); return 1;
    }
    EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
    EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
    if (ctx == EGL_NO_CONTEXT) { DBG("createContext 0x%x\n", eglGetError()); eglTerminate(dpy); return 1; }
    if (!eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) {
        DBG("makeCurrent 0x%x\n", eglGetError());
        eglDestroyContext(dpy, ctx); eglTerminate(dpy); return 1;
    }

    GLuint vs = compile(GL_VERTEX_SHADER, VS_SRC);
    char *fs_text = load_fs();
    GLuint fs = fs_text ? compile(GL_FRAGMENT_SHADER, fs_text) : 0;
    free(fs_text);
    if (!vs || !fs) { eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
                      eglDestroyContext(dpy, ctx); eglTerminate(dpy); return 1; }
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs); glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs); glDeleteShader(fs);
    GLint ok = 0; glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) { char log[2048]; GLsizei n=0; glGetProgramInfoLog(prog, sizeof(log), &n, log);
               fprintf(stderr, "bv_gpu: link failed:\n%.*s\n", (int)n, log);
               glDeleteProgram(prog);
               eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
               eglDestroyContext(dpy, ctx); eglTerminate(dpy); return 1; }

    GLuint vao = 0;
    glGenVertexArrays(1, &vao);

    /* legend texture (contents re-uploaded per frame) */
    GLuint leg = 0;
    glGenTextures(1, &leg);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, leg);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    /* terrain emoji atlas: 16x16 x up-to-64 layers, one per legend entry */
    GLuint terr = 0;
    glGenTextures(1, &terr);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D_ARRAY, terr);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    GLuint mdl = 0;
    glGenTextures(1, &mdl);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_3D, mdl);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

    /* maker_view atlas + cell map: 1x1 placeholders until a maker frame uploads the real ones (a sampler must never be left on a
     * unit another sampler type uses, or the draw fails with INVALID_OPERATION). */
    GLuint atl = 0, cel = 0;
    glGenTextures(1, &atl);
    glActiveTexture(GL_TEXTURE4);
    glBindTexture(GL_TEXTURE_2D, atl);
    { unsigned char px[4] = {0,0,0,0}; glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, px); }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glGenTextures(1, &cel);
    glActiveTexture(GL_TEXTURE5);
    glBindTexture(GL_TEXTURE_2D, cel);
    { unsigned short px[2] = {0,0}; glTexImage2D(GL_TEXTURE_2D, 0, GL_RG16UI, 1, 1, 0, GL_RG_INTEGER, GL_UNSIGNED_SHORT, px); }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    s_maker_id = -1;
    GLuint ptx = 0;      /* tile pictures for tile-faced pieces: a 2D array on unit 7, allocated once, refreshed when its content changes */
    glGenTextures(1, &ptx);
    glActiveTexture(GL_TEXTURE7);
    glBindTexture(GL_TEXTURE_2D_ARRAY, ptx);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, BV_GPU_PTEX_PX, BV_GPU_PTEX_PX, BV_GPU_MAX_PTEX, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    s_tex_ptex = ptx;
    {   /* TRUE GEOMETRY data texture (unit 8): 8 RGBA32F texels per shape, one row each, allocated once, rows refreshed every frame */
        GLuint gtx = 0; glGenTextures(1, &gtx); glActiveTexture(GL_TEXTURE8); glBindTexture(GL_TEXTURE_2D, gtx);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, 8, BV_GPU_MAX_GEO, 0, GL_RGBA, GL_FLOAT, NULL);
        s_tex_geo = gtx;
    }
    GLuint para = 0;
    glGenTextures(1, &para);
    glActiveTexture(GL_TEXTURE6);
    glBindTexture(GL_TEXTURE_2D, para);
    { unsigned char px[4] = {0,0,0,0}; glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, px); }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    s_para_id = -1; s_para_ver = -1;

    s_dpy = dpy; s_ctx = ctx; s_prog = prog; s_vao = vao; s_tex_leg = leg; s_tex_terr = terr; s_tex_mdl = mdl; s_tex_atlas = atl; s_tex_cells = cel; s_tex_para = para;
    s_leg_alloc = 0; s_terr_alloc = 0; s_mdl_alloc = 0;

    #define UL(n) glGetUniformLocation(prog, n)
    s_u.eye=UL("u_eye"); s_u.fwd=UL("u_fwd"); s_u.right=UL("u_right"); s_u.up=UL("u_up");
    s_u.focal=UL("u_focal"); s_u.res=UL("u_res"); s_u.wext=UL("u_wext");
    s_u.grid=UL("u_grid"); s_u.leg=UL("u_leg"); s_u.terr=UL("u_terr"); s_u.lbbox=UL("u_lbbox");
    s_u.gpal_on=UL("u_gpal_on"); s_u.gpal=UL("u_gpal"); s_u.light=UL("u_light"); s_u.nl=UL("u_nl"); s_u.amb_on=UL("u_amb_on"); s_u.amb=UL("u_amb"); s_u.lpos=UL("u_lpos"); s_u.lcol=UL("u_lcol"); s_u.sky=UL("u_sky"); s_u.cloud_on=UL("u_cloud_on"); s_u.cl_n=UL("u_cl_n"); s_u.cl_a=UL("u_cl_a"); s_u.cl_b=UL("u_cl_b"); s_u.cloud_clump=UL("u_cloud_clump"); s_u.cloud_pct=UL("u_cloud_pct"); s_u.cloud_seed=UL("u_cloud_seed"); s_u.cloud=UL("u_cloud"); s_u.globe=UL("u_globe"); s_u.space=UL("u_space"); s_u.globe_c=UL("u_globe_c"); s_u.clear=UL("u_clear"); s_u.fog_start=UL("u_fog_start"); s_u.fog_end=UL("u_fog_end");
    s_u.maker=UL("u_maker"); s_u.zoff=UL("u_zoff"); s_u.rock=UL("u_rock"); s_u.mk=UL("u_mk"); s_u.atlas=UL("u_atlas"); s_u.cells=UL("u_cells"); s_u.under=UL("u_under");
    s_u.para=UL("u_para"); s_u.para_on=UL("u_para_on"); s_u.para_size=UL("u_para_size"); s_u.para_loop=UL("u_para_loop");
    s_u.wire_edge=UL("u_wire_edge"); s_u.wire_thin=UL("u_wire_thin"); s_u.nbox=UL("u_nbox"); s_u.bmin=UL("u_bmin"); s_u.bmax=UL("u_bmax"); s_u.bcol=UL("u_bcol"); s_u.bup=UL("u_bup"); s_u.bpv=UL("u_bpv");
    s_u.cut=UL("u_cut"); s_u.cuty=UL("u_cuty"); s_u.cutp=UL("u_cutp"); s_u.cutr=UL("u_cutr"); s_u.cuta=UL("u_cuta"); s_u.cutt=UL("u_cutt"); s_u.cutb=UL("u_cutb");
    s_u.np=UL("u_np"); s_u.pp=UL("u_pp"); s_u.pc=UL("u_pc");   /* particles */
    s_u.ngeo=UL("u_ngeo"); s_u.gtex=UL("u_gtex"); s_u.gup=UL("u_gup"); s_u.gpv=UL("u_gpv");   /* true geometry */
    s_u.mesh=UL("u_mesh"); s_u.mpos=UL("u_mpos"); s_u.myaw=UL("u_myaw"); s_u.mmin=UL("u_mmin"); s_u.mn=UL("u_mn"); s_u.mcol=UL("u_mcol"); s_u.mcol1=UL("u_mcol1"); s_u.mcol2=UL("u_mcol2"); s_u.mcol3=UL("u_mcol3"); s_u.mcolx=UL("u_mcolx");   /* triangle mesh */
    s_u.ninst=UL("u_ninst"); s_u.ipos=UL("u_ipos"); s_u.iyaw=UL("u_iyaw"); s_u.iinfo=UL("u_iinfo"); s_u.icol=UL("u_icol"); s_u.mslot=UL("u_mslot");   /* mesh instances (2026-12-23) */
    s_u.mtri=UL("u_mtri"); s_u.mcell=UL("u_mcell"); s_u.mlist=UL("u_mlist");
    s_u.ptex=UL("u_ptex"); s_u.bmdl=UL("u_bmdl"); s_u.mdl=UL("u_mdl"); s_u.mdim=UL("u_mdim"); s_u.plants=UL("u_plants"); s_u.plant_seed=UL("u_plant_seed");
    #undef UL
    return 0;
}

static int gl_ensure_targets(int w, int h) {
    if (s_fbo && s_fw == w && s_fh == h) return 0;
    if (s_rbo) { glDeleteRenderbuffers(1, &s_rbo); s_rbo = 0; }
    if (s_fbo) { glDeleteFramebuffers(1, &s_fbo); s_fbo = 0; }
    glGenFramebuffers(1, &s_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, s_fbo);
    glGenRenderbuffers(1, &s_rbo);
    glBindRenderbuffer(GL_RENDERBUFFER, s_rbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, s_rbo);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        fprintf(stderr, "bv_gpu: FBO incomplete %dx%d\n", w, h);
        return 1;
    }
    s_fw = w; s_fh = h;
    return 0;
}

static void gl_ensure_grid_tex(int gw, int gh, int gd) {
    glActiveTexture(GL_TEXTURE0);
    if (!s_tex_grid) {
        glGenTextures(1, &s_tex_grid);
        glBindTexture(GL_TEXTURE_3D, s_tex_grid);
        glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
        s_gw = s_gh = s_gd = 0;
    } else {
        glBindTexture(GL_TEXTURE_3D, s_tex_grid);
    }
    if (s_gw != gw || s_gh != gh || s_gd != gd) {
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage3D(GL_TEXTURE_3D, 0, GL_R8UI, gw, gh, gd, 0,
                     GL_RED_INTEGER, GL_UNSIGNED_BYTE, NULL);
        s_gw = gw; s_gh = gh; s_gd = gd;
    }
}

void bv_gpu_shutdown(void) {
    if (s_dpy == EGL_NO_DISPLAY) { s_persist = 0; return; }
    eglMakeCurrent(s_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, s_ctx);
    if (s_vao) glDeleteVertexArrays(1, &s_vao);
    if (s_prog) glDeleteProgram(s_prog);
    if (s_tex_grid) glDeleteTextures(1, &s_tex_grid);
    if (s_tex_leg) glDeleteTextures(1, &s_tex_leg);
    if (s_tex_terr) glDeleteTextures(1, &s_tex_terr);
    if (s_tex_atlas) glDeleteTextures(1, &s_tex_atlas);
    if (s_tex_para) glDeleteTextures(1, &s_tex_para);
    if (s_tex_cells) glDeleteTextures(1, &s_tex_cells);
    if (s_tex_mdl) glDeleteTextures(1, &s_tex_mdl);
    if (s_tex_ptex) glDeleteTextures(1, &s_tex_ptex);
    if (s_tex_geo) glDeleteTextures(1, &s_tex_geo);
    if (s_tex_mtri) glDeleteTextures(1, &s_tex_mtri);
    if (s_tex_mcell) glDeleteTextures(1, &s_tex_mcell);
    if (s_tex_mlist) glDeleteTextures(1, &s_tex_mlist);
    s_tex_mtri = s_tex_mcell = s_tex_mlist = 0; s_mesh_loaded_ver = 0; s_mesh_ok = 0;
    if (s_rbo) glDeleteRenderbuffers(1, &s_rbo);
    if (s_fbo) glDeleteFramebuffers(1, &s_fbo);
    eglMakeCurrent(s_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (s_ctx != EGL_NO_CONTEXT) eglDestroyContext(s_dpy, s_ctx);
    eglTerminate(s_dpy);
    s_dpy = EGL_NO_DISPLAY; s_ctx = EGL_NO_CONTEXT;
    s_prog = s_vao = s_fbo = s_rbo = s_tex_grid = s_tex_leg = s_tex_terr = s_tex_mdl = s_tex_atlas = s_tex_cells = s_tex_para = s_tex_ptex = s_tex_geo = 0;
    s_fw = s_fh = s_gw = s_gh = s_gd = 0;
    s_leg_alloc = 0;
    s_terr_alloc = 0;
    s_mdl_alloc = 0;
    s_persist = 0;
}

void bv_gpu_set_persistent(int on) {
    if (on) { s_persist = 1; return; }
    bv_gpu_shutdown();   /* clears s_persist */
}

/* SSAA (2026-12-24, owner: "ours looks pixelly but hers is smooth"; the window blits the frame 1:1, so the blockiness is aliasing, not upscaling): 1 = off (the default, the picture is byte for byte what it was),
 * 2 or 3 = at rest render n times wider and taller and average each n x n block down (smooth edges; n*n times the GPU work, so opt in per page: TP | render_ssaa | 2 in the page's camera.pdl).
 * While the camera moves (lod_step > 1) the frame is still the cheap reduced one. Env BV_GPU_SSAA overrides, for tests. */
static int s_ss = 1;
void bv_gpu_set_ssaa(int n) { s_ss = n < 1 ? 1 : n > 3 ? 3 : n; }

int bv_gpu_raymarch(const BvGpuScene *s, unsigned char *out) {
    if (getenv("BV_GPU_DEBUG")) g_dbg = 1;
    if (!s || !out || s->w <= 0 || s->h <= 0) return 1;
    if (s->board_w <= 0 || s->board_h <= 0 || s->z_count <= 0 || !s->grid) return 1;

    int step = (s->lod_step > 1) ? s->lod_step : 1;
    if (step > 4) step = 4;
    int rw = s->w / step, rh = s->h / step;
    if (rw < 32) rw = 32;
    if (rh < 32) rh = 32;
    int fbs = s_ss;                                       /* the framebuffer is sized for the SSAA frame at all times, so toggling motion never re-allocates it */
    { const char *e = getenv("BV_GPU_SSAA"); if (e && *e) { int v = atoi(e); if (v >= 1 && v <= 3) fbs = v; } }
    int ss = (step == 1) ? fbs : 1;
    if (ss > 1) { rw = s->w * ss; rh = s->h * ss; }

    if (gl_ensure_context() != 0) { if (!s_persist) bv_gpu_shutdown(); return 1; }
    /* FBO is always the full (SSAA) output size - LOD and SSAA just render a sub-rect of
     * it (glViewport), so toggling LOD never re-allocates the FBO. */
    if (gl_ensure_targets(s->w * fbs, s->h * fbs) != 0) { if (!s_persist) bv_gpu_shutdown(); return 1; }
    gl_ensure_grid_tex(s->board_w, s->board_h, s->z_count);

    int rc = 1;

    glBindFramebuffer(GL_FRAMEBUFFER, s_fbo);
    glBindVertexArray(s_vao);
    glUseProgram(s_prog);

    /* grid upload */
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_3D, s_tex_grid);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage3D(GL_TEXTURE_3D, 0, 0, 0, 0, s->board_w, s->board_h, s->z_count,
                    GL_RED_INTEGER, GL_UNSIGNED_BYTE, s->grid);

    int nlay = s->legend_n; if (nlay > BV_GPU_MAX_LEGEND) nlay = BV_GPU_MAX_LEGEND;
    if (nlay < 1) nlay = 1;

    /* legend LUT: .rgb = flat colour, .a*255 = 0 (air) or layer+1 (solid) */
    {
        unsigned char lut[256 * 4];
        memset(lut, 0, sizeof(lut));
        for (int i = 0; i < nlay; i++) {
            unsigned bb = s->legend_glyph[i];
            lut[bb*4+0] = (unsigned char)(s->legend_rgb[i][0] * 255.0f + 0.5f);
            lut[bb*4+1] = (unsigned char)(s->legend_rgb[i][1] * 255.0f + 0.5f);
            lut[bb*4+2] = (unsigned char)(s->legend_rgb[i][2] * 255.0f + 0.5f);
            lut[bb*4+3] = (unsigned char)(i + 1);
        }
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, s_tex_leg);
        if (!s_leg_alloc) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 256, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, lut);
            s_leg_alloc = 1;
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RGBA, GL_UNSIGNED_BYTE, lut);
        }
    }

    /* terrain emoji atlas + per-layer bbox */
    {
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D_ARRAY, s_tex_terr);
        /* legend_tex[64][1024] is contiguous -> one upload of nlay layers */
        if (!s_terr_alloc) {
            glTexStorage3D(GL_TEXTURE_2D_ARRAY, 1, GL_RGBA8, 16, 16, BV_GPU_MAX_LEGEND);
            s_terr_alloc = 1;
        }
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, 0, 16, 16, nlay,
                        GL_RGBA, GL_UNSIGNED_BYTE, s->legend_tex);
        float lbb[BV_GPU_MAX_LEGEND * 4];
        for (int i = 0; i < nlay; i++) {
            if (s->legend_has_tex[i]) {
                lbb[i*4+0]=s->legend_bbox[i][0]; lbb[i*4+1]=s->legend_bbox[i][1];
                lbb[i*4+2]=s->legend_bbox[i][2]; lbb[i*4+3]=s->legend_bbox[i][3];
            } else { lbb[i*4+0]=0; lbb[i*4+1]=0; lbb[i*4+2]=1; lbb[i*4+3]=1; }
        }
        glUniform4fv(s_u.lbbox, nlay, lbb);
    }

    /* phymoji model 3D texture: 32x32x(8*BV_GPU_MAX_MODEL), model m in
     * z-slices [m*8, m*8+8) */
    if (s->model_n > 0) {
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_3D, s_tex_mdl);
        if (!s_mdl_alloc) {
            glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, BV_GPU_MDL_DIM, BV_GPU_MDL_DIM,
                         BV_GPU_MDL_DEPTH * BV_GPU_MAX_MODEL, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
            s_mdl_alloc = 1;
        }
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        int mn = s->model_n; if (mn > BV_GPU_MAX_MODEL) mn = BV_GPU_MAX_MODEL;
        for (int m = 0; m < mn; m++)
            glTexSubImage3D(GL_TEXTURE_3D, 0, 0, 0, m * BV_GPU_MDL_DEPTH,
                            BV_GPU_MDL_DIM, BV_GPU_MDL_DIM, BV_GPU_MDL_DEPTH,
                            GL_RGBA, GL_UNSIGNED_BYTE, s->model_vox[m]);
        int mdim[BV_GPU_MAX_MODEL * 3];
        for (int m = 0; m < BV_GPU_MAX_MODEL; m++) {
            mdim[m*3+0] = (m < mn && s->model_dim[m][0] > 0) ? s->model_dim[m][0] : 1;
            mdim[m*3+1] = (m < mn && s->model_dim[m][1] > 0) ? s->model_dim[m][1] : 1;
            mdim[m*3+2] = (m < mn && s->model_dim[m][2] > 0) ? s->model_dim[m][2] : 1;
        }
        glUniform3iv(s_u.mdim, BV_GPU_MAX_MODEL, mdim);
    }
    glUniform1i(s_u.mdl, 3);
    glUniform1i(s_u.ptex, 7);
    if (s->ptex_n > 0 && s_tex_ptex) {      /* tile pictures of tile-faced pieces: re-sent only when they changed (a hash of the used layers) */
        static unsigned long long ph; unsigned long long hv = 1469598103934665603ULL; size_t nbytes = (size_t)(s->ptex_n > BV_GPU_MAX_PTEX ? BV_GPU_MAX_PTEX : s->ptex_n) * BV_GPU_PTEX_PX * BV_GPU_PTEX_PX * 4;
        const unsigned char *pp = &s->ptex[0][0]; for (size_t i = 0; i < nbytes; i += 7) hv = (hv ^ pp[i]) * 1099511628211ULL; hv ^= nbytes;
        if (hv != ph) { ph = hv; glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glActiveTexture(GL_TEXTURE7); glBindTexture(GL_TEXTURE_2D_ARRAY, s_tex_ptex);
            glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, 0, BV_GPU_PTEX_PX, BV_GPU_PTEX_PX, s->ptex_n > BV_GPU_MAX_PTEX ? BV_GPU_MAX_PTEX : s->ptex_n, GL_RGBA, GL_UNSIGNED_BYTE, s->ptex); glActiveTexture(GL_TEXTURE0); }
    }

    glUniform3fv(s_u.eye,   1, s->eye);
    glUniform3fv(s_u.fwd,   1, s->fwd);
    glUniform3fv(s_u.right, 1, s->right);
    glUniform3fv(s_u.up,    1, s->up);
    glUniform1f (s_u.focal, s->focal * (float)rh / (float)s->h);   /* same FOV at the reduced res */
    glUniform2f (s_u.res,   (float)rw, (float)rh);
    glUniform3f (s_u.wext,  (float)s->board_w, (float)s->z_count, (float)s->board_h);
    glUniform1i (s_u.grid,  0);
    glUniform1i (s_u.leg,   1);
    glUniform1i (s_u.terr,  2);
    /* maker_view: upload the atlas + cell map only when maker_id changed; samplers always point at their own units */
    int under_on = (s->maker && s->under) ? 1 : 0;
    if (s->maker && s->atlas && s->cells && s->maker_id != s_maker_id) {
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, s_tex_atlas);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, s->atlas_w, s->atlas_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, s->atlas);
        glActiveTexture(GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D, s_tex_cells);
        if (s->under) {      /* the cells, then a second block of rows holding the under-run slots in the red channel */
            size_t n = (size_t)s->cells_w * (size_t)s->cells_h; unsigned short *tmp = (unsigned short *)calloc(n * 4, sizeof(unsigned short));
            if (tmp) { memcpy(tmp, s->cells, n * 2 * sizeof(unsigned short)); for (size_t i = 0; i < n; i++) tmp[n * 2 + i * 2] = s->under[i];
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RG16UI, s->cells_w, s->cells_h * 2, 0, GL_RG_INTEGER, GL_UNSIGNED_SHORT, tmp); free(tmp); }
        } else glTexImage2D(GL_TEXTURE_2D, 0, GL_RG16UI, s->cells_w, s->cells_h, 0, GL_RG_INTEGER, GL_UNSIGNED_SHORT, s->cells);
        s_maker_id = s->maker_id;
    }
    glUniform1i (s_u.atlas, 4);
    glUniform1i (s_u.cells, 5);
    glUniform1i (s_u.under, under_on);
    glUniform1i (s_u.zoff, s->zoff);
    glUniform1i (s_u.rock, s->rock);
    glUniform1i (s_u.maker, (s->maker && s->atlas && s->cells) ? 1 : 0);
    if (s->para && s->para_w > 0 && s->para_h > 0 && (s->maker_id != s_para_id || s->para_ver != s_para_ver)) {
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_2D, s_tex_para);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, s->para_w, s->para_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, s->para);
        s_para_id = s->maker_id; s_para_ver = s->para_ver;
    }
    glUniform1i(s_u.para, 6);
    glUniform1i(s_u.para_on, (s->para && s->para_w > 0) ? 1 : 0);
    glUniform2f(s_u.para_size, (float)(s->para_w > 0 ? s->para_w : 1), (float)(s->para_h > 0 ? s->para_h : 1));
    glUniform2f(s_u.para_loop, s->para_loop_x ? 1.0f : 0.0f, s->para_loop_y ? 1.0f : 0.0f);
    glUniform2i (s_u.mk, s->atlas_cols > 0 ? s->atlas_cols : 1, s->tile_px > 0 ? s->tile_px : 24);
    glActiveTexture(GL_TEXTURE0);
    glUniform1f (s_u.light, s->light_level);
    { int nl = s->light_n < 0 ? 0 : s->light_n > BV_GPU_MAX_LIGHT ? BV_GPU_MAX_LIGHT : s->light_n; glUniform1i(s_u.nl, nl); glUniform1i(s_u.amb_on, s->light_amb_on ? 1 : 0); glUniform1f(s_u.amb, s->light_amb);
      if (nl) { glUniform4fv(s_u.lpos, nl, &s->light_pos[0][0]); glUniform4fv(s_u.lcol, nl, &s->light_col[0][0]); } }
    glUniform3fv(s_u.sky,   1, s->sky);
    glUniform1i(s_u.cl_n, s->cl_n); glUniform4fv(s_u.cl_a, 10, &s->cl_a[0][0]); glUniform4iv(s_u.cl_b, 10, &s->cl_b[0][0]);
    glUniform1i(s_u.cloud_on, s->cloud_on); glUniform1i(s_u.cloud_clump, s->cloud_clump); glUniform1i(s_u.cloud_pct, s->cloud_pct); glUniform1i(s_u.cloud_seed, s->cloud_seed); glUniform4f(s_u.cloud, s->cloud_y, s->cloud_h, s->cloud_w, s->cloud_d);
    glUniform1i(s_u.globe, s->globe); glUniform1i(s_u.space, s->space); glUniform4fv(s_u.globe_c, 1, s->globe_c); glUniform1i(s_u.gpal_on, s->gpal_on); if (s->gpal_on) glUniform4fv(s_u.gpal, 8, &s->gpal[0][0]);
    glUniform1i(s_u.clear, s->see_through ? 1 : 0);
    glUniform1f(s_u.fog_start, s->fog_start);
    glUniform1f(s_u.fog_end,   s->fog_end);
    glUniform1f(s_u.plants, s->plants); glUniform1i(s_u.plant_seed, s->plant_seed);
    glUniform1i(s_u.cut, s->cut_on ? 1 : 0); glUniform1i(s_u.cuty, s->cut_y); glUniform3fv(s_u.cutp, 1, s->cut_pos);
    glUniform1f(s_u.cutr, s->cut_r > 0 ? s->cut_r : 8.0f); glUniform1f(s_u.cuta, s->cut_a > 0 ? s->cut_a : 0.3f); glUniform1f(s_u.cutt, s->cut_depth > 0 ? s->cut_depth : 12.0f); glUniform1f(s_u.cutb, (float)s->cut_base);
    {
        int nb = s->box_n; if (nb > BV_GPU_MAX_BOX) nb = BV_GPU_MAX_BOX; if (nb > 128) nb = 128;
        glUniform1i(s_u.nbox, nb);
        glUniform1f(s_u.wire_edge, s->wire_edge > 0 ? s->wire_edge : 0.10f);
        glUniform1f(s_u.wire_thin, s->wire_thin > 0 ? s->wire_thin : 0.03f);
        if (nb > 0) {
            float bmin[128*3], bmax[128*3], bcol[128*4]; float bup[128*3], bpv[128*3];
            int bmdl[128];
            for (int i = 0; i < nb; i++) {
                bmin[i*3+0]=s->box[i].min_x; bmin[i*3+1]=s->box[i].min_y; bmin[i*3+2]=s->box[i].min_z;
                bmax[i*3+0]=s->box[i].max_x; bmax[i*3+1]=s->box[i].max_y; bmax[i*3+2]=s->box[i].max_z;
                bup[i*3+0]=s->box[i].up_x; bup[i*3+1]=s->box[i].up_y; bup[i*3+2]=s->box[i].up_z; bpv[i*3+0]=s->box[i].pv_x; bpv[i*3+1]=s->box[i].pv_y; bpv[i*3+2]=s->box[i].pv_z;
                bcol[i*4+0]=s->box[i].r; bcol[i*4+1]=s->box[i].g; bcol[i*4+2]=s->box[i].b;
                bcol[i*4+3]=s->box[i].wire == 3 ? 0.7f : s->box[i].wire == 2 ? 0.15f : s->box[i].wire ? 0.25f : (s->box[i].self_lit ? 0.0f : 1.0f);
                {
                    int m = s->box[i].model, sw = 0, ti = 0;
                    if (m >= 256) { ti = 1; m -= 256; }      /* tile-faced piece (BvGpuScene.ptex) */
                    if (m >= 128) { sw = 1; m -= 128; }
                    bmdl[i] = (m >= 0 && m < BV_GPU_MAX_MODEL) ? (m + (sw ? 128 : 0) + (ti ? 256 : 0)) : -1;
                }
            }
            glUniform3fv(s_u.bmin, nb, bmin);
            glUniform3fv(s_u.bmax, nb, bmax);
            glUniform3fv(s_u.bup, nb, bup);
            glUniform3fv(s_u.bpv, nb, bpv);
            glUniform4fv(s_u.bcol, nb, bcol);
            glUniform1iv(s_u.bmdl, nb, bmdl);
        }
    }
    {   /* PARTICLES: two vec4 arrays; part_n 0 draws exactly as before */
        int np = s->part_n; if (np < 0) np = 0; if (np > BV_GPU_MAX_PART) np = BV_GPU_MAX_PART;
        glUniform1i(s_u.np, np);
        if (np > 0) { glUniform4fv(s_u.pp, np, &s->part_p[0][0]); glUniform4fv(s_u.pc, np, &s->part_c[0][0]); }
    }
    {   /* TRUE GEOMETRY (BvGpuGeo): one texture ROW per shape (8 RGBA32F texels, layout in bv_raymarch.frag), the rows 0..ng-1 re-sent every frame (spinning shapes move); geo_n 0 draws exactly as before */
        static float gt[BV_GPU_MAX_GEO * 8 * 4];
        int ng = s->geo_n; if (ng < 0) ng = 0; if (ng > BV_GPU_MAX_GEO) ng = BV_GPU_MAX_GEO;
        glUniform1i(s_u.ngeo, ng);
        glUniform1i(s_u.gtex, 8);
        glUniform3fv(s_u.gup, 48, &s->geo_up[0][0]);      /* GLOBE shape frames (2026-12-21): see BvGpuGeo.frame1 */
        glUniform3fv(s_u.gpv, 48, &s->geo_pv[0][0]);
        if (ng > 0 && s_tex_geo) {
            memset(gt, 0, (size_t)ng * 8 * 4 * sizeof(float));
            for (int i = 0; i < ng; i++) {
                const BvGpuGeo *q = &s->geo[i]; float *r = &gt[(size_t)i * 32];   /* texel k = r[k*4 .. k*4+3] */
                r[0] = (float)q->kind; r[1] = q->y0; r[2] = q->y1; r[3] = q->kind == 0 ? (float)(q->n > 8 ? 8 : q->n) : q->rad;      /* A */
                r[4] = q->rgb[0]; r[5] = q->rgb[1]; r[6] = q->rgb[2]; r[7] = (float)q->frame1;                                                                  /* B */
                if (q->kind == 1) { r[8] = q->a[0]; r[9] = q->a[2]; }                                                                  /* C: cylinder centre */
                else { r[8] = q->a[0]; r[9] = q->a[1]; r[10] = q->a[2]; r[12] = q->b[0]; r[13] = q->b[1]; r[14] = q->b[2]; }          /* C and D: capsule ends */
                for (int k = 0; k < 8 && k < q->n; k++) { r[16 + k * 2] = q->vx[k]; r[16 + k * 2 + 1] = q->vz[k]; }                  /* texels 4..7: corner k = texel 4 + k/2, xy for even k, zw for odd k */
            }
            glActiveTexture(GL_TEXTURE8); glBindTexture(GL_TEXTURE_2D, s_tex_geo); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 8, ng, GL_RGBA, GL_FLOAT, gt);
            glActiveTexture(GL_TEXTURE0);
        }
    }
    {   /* TRIANGLE MESH (2026-12-20): upload when the blob version changed, then set the placement uniforms; no blob = u_mesh 0 = the picture is exactly as before */
        int on = 0;
        if (s->mesh_blob && s->mesh_len >= 40) {
            if (s->mesh_ver != s_mesh_loaded_ver || !s_mesh_ok) { s_mesh_loaded_ver = s->mesh_ver; s_mesh_ok = bv_mesh_upload(s->mesh_blob, s->mesh_len); }
            on = s_mesh_ok;
        }
        if (!on && (!s_tex_mtri || !s_tex_mcell || !s_tex_mlist)) bv_mesh_dummy();   /* no mesh (or a refused one): valid empty textures of the right types, see bv_mesh_dummy */
        glUniform1i(s_u.mesh, on);
        glUniform1i(s_u.mtri, 9); glUniform1i(s_u.mcell, 10); glUniform1i(s_u.mlist, 11);   /* ALWAYS, even with no mesh: an unset sampler points at unit 0 and mixing sampler types on one unit is a GL error */
        if (on) {
            glUniform4f(s_u.mpos, s->mesh_pos[0], s->mesh_pos[1], s->mesh_pos[2], s->mesh_scale > 0 ? s->mesh_scale : 1.0f);
            glUniform2f(s_u.myaw, cosf(s->mesh_yaw), sinf(s->mesh_yaw));
            glUniform4f(s_u.mmin, s_mesh_min[0], s_mesh_min[1], s_mesh_min[2], s_mesh_min[3]);
            glUniform3i(s_u.mn, s_mesh_n[0], s_mesh_n[1], s_mesh_n[2]);
            glUniform3f(s_u.mcol, s->mesh_col[0], s->mesh_col[1], s->mesh_col[2]);
            glUniform3f(s_u.mcol1, s->mesh_col1[0], s->mesh_col1[1], s->mesh_col1[2]); glUniform3f(s_u.mcol2, s->mesh_col2[0], s->mesh_col2[1], s->mesh_col2[2]); glUniform3f(s_u.mcol3, s->mesh_col3[0], s->mesh_col3[1], s->mesh_col3[2]); glUniform3fv(s_u.mcolx, 4, &s->mesh_colx[0][0]);
            {   /* MESH INSTANCES (2026-12-23): the shader always loops u_ninst times; no instances = ONE with the single-mesh placement, slot 0, no skateboard, the single mesh colours: the old picture exactly */
                int ni = s->mesh_ninst; float ip[9][4], iy[9][2], ii[9][4], ic[27][3]; memset(ip, 0, sizeof ip); memset(iy, 0, sizeof iy); memset(ii, 0, sizeof ii); memset(ic, 0, sizeof ic);
                if (ni > 9) ni = 9;
                if (ni < 1) {
                    ni = 1; ip[0][0] = s->mesh_pos[0]; ip[0][1] = s->mesh_pos[1]; ip[0][2] = s->mesh_pos[2]; ip[0][3] = s->mesh_scale > 0 ? s->mesh_scale : 1.0f; iy[0][0] = cosf(s->mesh_yaw); iy[0][1] = sinf(s->mesh_yaw);
                    for (int k = 0; k < 3; k++) { ic[0][k] = s->mesh_col[k]; ic[1][k] = s->mesh_col1[k]; ic[2][k] = s->mesh_col2[k]; }
                } else for (int i = 0; i < ni; i++) {
                    for (int k = 0; k < 4; k++) { ip[i][k] = s->mesh_ipos[i][k]; ii[i][k] = s->mesh_iinfo[i][k]; }
                    if (ip[i][3] <= 0) ip[i][3] = 1.0f;
                    iy[i][0] = cosf(s->mesh_iyaw[i]); iy[i][1] = sinf(s->mesh_iyaw[i]);
                    for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++) ic[i * 3 + c][k] = s->mesh_icol[i][c][k];
                }
                glUniform1i(s_u.ninst, ni); glUniform4fv(s_u.ipos, 9, &ip[0][0]); glUniform2fv(s_u.iyaw, 9, &iy[0][0]); glUniform4fv(s_u.iinfo, 9, &ii[0][0]); glUniform3fv(s_u.icol, 27, &ic[0][0]);
                glUniform3f(s_u.mslot, s->mesh_slot[0], s->mesh_slot[1], s->mesh_slot[2]);
            }
        }
    }

    glViewport(0, 0, rw, rh);
    glDisable(GL_DEPTH_TEST);
    glClearColor(s->sky[0], s->sky[1], s->sky[2], 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    {
        GLenum e = glGetError();
        if (e != GL_NO_ERROR) { fprintf(stderr, "bv_gpu: GL error 0x%x after draw\n", e); goto done; }
    }

    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    if (step == 1 && ss == 1) {
        glReadPixels(0, 0, s->w, s->h, GL_RGBA, GL_UNSIGNED_BYTE, out);   /* shader renders top-down -> no flip */
    } else {
        /* read the reduced frame, then nearest-upscale into the full out.
         * REAL FIX 2026-09-30, direct live report ("drag window bigger,
         * doesn't make camera lens wider, it just shows black") - this
         * used to be a fixed `scratch[1280*960*4]`, sized for whatever
         * window dimensions someone tested against at the time. Any
         * window resize big enough that rw*rh (the LOD-reduced render,
         * still s->w/h / lod_step - a live drag-resize runs through
         * THIS branch every frame, since resizing counts as motion,
         * g_lod_step>1) exceeded that fixed cap hit the guard below and
         * bailed with zero frame written - the exact black screen
         * reported. A resizable window has no real upper bound, so
         * there is no correct fixed constant here; grown on demand
         * instead, persisted across calls (same `static` lifetime the
         * fixed buffer had, just heap-backed and resizable) so a normal
         * fixed-size session pays one allocation, not one per frame. */
        static unsigned char *scratch = NULL;
        static size_t scratch_cap = 0;
        size_t need = (size_t)rw * rh * 4;
        if (need > scratch_cap) {
            unsigned char *grown = realloc(scratch, need);
            if (!grown) { fprintf(stderr, "bv_gpu: LOD scratch realloc failed (%zu bytes)\n", need); goto done; }
            scratch = grown;
            scratch_cap = need;
        }
        glReadPixels(0, 0, rw, rh, GL_RGBA, GL_UNSIGNED_BYTE, scratch);
        if (ss > 1) {   /* SSAA: each output pixel is the mean of an ss x ss block of the bigger render */
            const int nn = ss * ss;
            for (int y = 0; y < s->h; y++) for (int x = 0; x < s->w; x++) {
                int a0 = 0, a1 = 0, a2 = 0;
                for (int j = 0; j < ss; j++) for (int i = 0; i < ss; i++) {
                    const unsigned char *sp = scratch + ((size_t)(y * ss + j) * (size_t)rw + (size_t)(x * ss + i)) * 4;
                    a0 += sp[0]; a1 += sp[1]; a2 += sp[2];
                }
                unsigned char *dp = out + ((size_t)y * (size_t)s->w + (size_t)x) * 4;
                dp[0] = (unsigned char)(a0 / nn); dp[1] = (unsigned char)(a1 / nn); dp[2] = (unsigned char)(a2 / nn); dp[3] = 255;
            }
        } else
        for (int y = 0; y < s->h; y++) {
            int sy = y * rh / s->h; if (sy >= rh) sy = rh - 1;
            const unsigned char *srow = scratch + (size_t)sy * rw * 4;
            unsigned char *drow = out + (size_t)y * s->w * 4;
            for (int x = 0; x < s->w; x++) {
                int sx = x * rw / s->w; if (sx >= rw) sx = rw - 1;
                const unsigned char *sp = srow + (size_t)sx * 4;
                unsigned char *dp = drow + (size_t)x * 4;
                dp[0]=sp[0]; dp[1]=sp[1]; dp[2]=sp[2]; dp[3]=255;
            }
        }
    }
    rc = 0;

done:
    if (!s_persist) bv_gpu_shutdown();
    return rc;
}

#ifdef BV_GPU_STANDALONE_TEST
int main(void) {
    g_dbg = 1;
    int W = 400, H = 300;
    BvGpuScene s; memset(&s, 0, sizeof(s));
    s.w = W; s.h = H;
    s.focal = (H / 2.0f) / 0.8391f;
    s.board_w = 8; s.board_h = 8; s.z_count = 4;
    static unsigned char grid[8*8*4];
    for (int lvl = 0; lvl < 2; lvl++)
      for (int row = 0; row < 8; row++)
        for (int col = 0; col < 8; col++)
          grid[col + row*8 + lvl*64] = 's';
    s.grid = grid;
    s.legend_n = 1; s.legend_glyph[0] = 's';
    s.legend_rgb[0][0]=0.47f; s.legend_rgb[0][1]=0.47f; s.legend_rgb[0][2]=0.47f;
    s.light_level = 1.0f;
    s.sky[0]=0.53f; s.sky[1]=0.81f; s.sky[2]=0.92f;
    s.eye[0]=4; s.eye[1]=8; s.eye[2]=-6;
    float fl = 1.0f/1.118f;
    s.fwd[0]=0; s.fwd[1]=-0.5f*fl; s.fwd[2]=1.0f*fl;
    s.right[0]=1; s.right[1]=0; s.right[2]=0;
    s.up[0]=s.right[1]*s.fwd[2]-s.right[2]*s.fwd[1];
    s.up[1]=s.right[2]*s.fwd[0]-s.right[0]*s.fwd[2];
    s.up[2]=s.right[0]*s.fwd[1]-s.right[1]*s.fwd[0];
    unsigned char *out = malloc((size_t)W*H*4);
    /* exercise persistent mode: two renders, one context */
    bv_gpu_set_persistent(1);
    int rc = bv_gpu_raymarch(&s, out);
    rc |= bv_gpu_raymarch(&s, out);
    bv_gpu_shutdown();
    fprintf(stderr, "rc=%d\n", rc);
    if (rc == 0) {
        FILE *f = fopen("/tmp/bv_gpu_test.ppm", "wb");
        fprintf(f, "P6\n%d %d\n255\n", W, H);
        for (int i = 0; i < W*H; i++) fwrite(out + i*4, 1, 3, f);
        fclose(f);
        fprintf(stderr, "wrote /tmp/bv_gpu_test.ppm\n");
    }
    free(out);
    return rc;
}
#endif
