/* halo_views.c - HALO_EZ's house views, text-included by halo_ez.c (round 3). ONE scene (g_part + g_route, built once by build_routes) and several projections of it:
 *   Falstad look (flat, on the pretty grid) | card look (round 1's yellow tiles, each part framed as a card) | Chinese characters | 3D (first, third, free, bird).
 *   Emoji (picture style) and hierarchy lines work in every one of them.
 * Keys are the house's: y u i o = 3D points of view, p = 2D <-> 3D, q e turn, w s a d walk, r t tilt, backtick = Chinese, backslash = emoji, / = card, ? (Shift+/) = hierarchy lines.
 * Shared code reused, not copied: board-viewer/ops/bv_cjk_glyph.c (characters), bv_emoji.h (emoji pictures), bv_gpu_desk_render (3D, the house GPU raymarch; it reads the desk folder written here).
 * Looks are data: ../views.pdl. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic ignored "-Wformat-truncation"
#endif
#include "../../../&.widgits/board-viewer/ops/bv_cjk_glyph.c"
#include "../../../&.widgits/board-viewer/ops/bv_emoji.h"
#pragma GCC diagnostic pop

/* the round 1 (tile) palette */
#define T_GRID 0x262b38
#define T_OFF  0x5a6275
#define T_ON   0xffe14d
#define T_BODY 0x232838
#define T_TEXT 0xd6d9e3
#define C_TIE  0xffa040

static const char *const VIEW_NAME[] = { "falstad", "card", "chinese", "3d" };
static const char *const POV_NAME[] = { "2D", "first person", "third person", "free roam", "bird's eye" };
static float g_camx = -100, g_camz = -100, g_yaw, g_tilt;      /* the 3D camera's point on the board (world cells) and where it looks */

/* ---------------- looks (data: ../views.pdl) ---------------- */
typedef struct { char kind[10]; int state; char cjk[24], hex[16]; unsigned rgb; } Look;
static Look g_look[32]; static int g_nlook;
static void load_looks(void) {
    char p[PL + 40]; snprintf(p, sizeof p, "%s/views.pdl", g_pkg);
    FILE *f = fopen(p, "r"); if (!f) { note("cannot read views.pdl"); return; }
    char l[200];
    while (g_nlook < 32 && fgets(l, sizeof l, f)) {
        char *x[6]; if (l[0] == '#' || split(l, x, 6) < 6 || strcmp(x[0], "LOOK")) continue;
        Look *k = &g_look[g_nlook++];
        snprintf(k->kind, sizeof k->kind, "%.9s", x[1]); k->state = atoi(x[2]); snprintf(k->cjk, sizeof k->cjk, "%.23s", x[3]); snprintf(k->hex, sizeof k->hex, "%.15s", x[4]); k->rgb = (unsigned)strtoul(x[5], NULL, 16);
    }
    fclose(f);
}
static const char *kind_of(const Part *p) {
    if (p->kind == P_GATE) return inverter_like(p) ? "inv" : "nand";
    if (p->look) return LOOK_NAME[p->look];
    return p->kind == P_IN ? "in" : "out";
}
static int high_of(const Part *p) { return p->kind == P_IN ? p->v : g_net[p->net].v && !g_net[p->net].unstable; }
static const Look *look_of(const Part *p) {
    static const Look none = { "", 0, "?", "-", 0x808080 };
    const char *k = kind_of(p); int s = high_of(p);
    for (int i = 0; i < g_nlook; i++) if (!strcmp(g_look[i].kind, k) && g_look[i].state == s) return &g_look[i];
    return &none;
}

/* where wires leave and reach a part, in pixels from the middle of its cell: each look has its own shapes, the routing is shared */
static float out_off(const Part *p, int cell) {
    if (g_opt.view == 1 || g_opt.emoji) return cell * 0.375f;
    if (g_opt.view == 2) return cell * 0.36f;
    return p->kind == P_IN ? in_lead(p, unit(cell)) : symbol_of(p)->out_edge * unit(cell);
}
static void in_off(const Part *d, int k, int cell, float *edge, float *dy, float *turn) {
    float u = unit(cell), side = k ? 1.0f : -1.0f;
    *dy = 0;
    if (g_opt.view == 1 || g_opt.view == 2 || g_opt.emoji) {
        *edge = -cell * (g_opt.view == 2 && !g_opt.emoji ? 0.36f : 0.375f); *turn = *edge - cell * 0.12f;
        if (d->kind == P_GATE && !inverter_like(d)) *dy = side * cell * 0.15f;
    } else if (d->kind == P_OUT) { *edge = -out_lead(d, u); *turn = *edge - 14 * u; }
    else { const Symbol *m = symbol_of(d); *turn = m->in_post * u; *edge = m->in_edge * u; if (!inverter_like(d)) *dy = side * m->in_dy * u; }
}

/* ---------------- flat projections ---------------- */
static void frame_box(int x, int y, int w, int h, int t, uint32_t c) { fill(x, y, w, t, c); fill(x, y + h - t, w, t, c); fill(x, y, t, h, c); fill(x + w - t, y, t, h, c); }
static void draw_grid(int cell, int x0, int y0) {
    for (int i = 0; i <= GW; i++) fill(x0 + i * cell, y0, 1, cell * GH + 1, T_GRID);
    for (int j = 0; j <= GH; j++) fill(x0, y0 + j * cell, cell * GW, 1, T_GRID);
}
static void cjk_text(float cx, float cy, int px, uint32_t c, const char *s) {
    unsigned cps[4]; int n = 0;
    for (const unsigned char *q = (const unsigned char *)s; *q && n < 4; ) {
        cps[n++] = bv_cjk_utf8_first((const char *)q);
        q += *q < 0x80 ? 1 : (*q & 0xE0) == 0xC0 ? 2 : (*q & 0xF0) == 0xE0 ? 3 : 4;
    }
    for (int k = 0; k < n; k++) {
        const unsigned char *a = bv_cjk_coverage(cps[k], px);
        if (!a) { text_mid(cx, cy, 2.0f, c, "?"); return; }      /* no CJK font on this machine: said so, not hidden */
        int x = (int)(cx - (float)(n * px) / 2) + k * px, y = (int)cy - px / 2;
        for (int j = 0; j < px; j++) for (int i = 0; i < px; i++) if (a[j * px + i]) blend(x + i, y + j, c, a[j * px + i] / 255.0f);
    }
}
/* the emoji picture of a part on its coloured tile */
static void emoji_part(const Part *p, float cx, float cy, int cell) {
    const Look *k = look_of(p); int s = cell * 3 / 4;
    emv_tile(g_img, g_iw, g_ih, (int)cx - s / 2, (int)cy - s / 2, s, (int)(k->rgb >> 16 & 255), (int)(k->rgb >> 8 & 255), (int)(k->rgb & 255), k->hex);
}
static void part_caption(const Part *p, float cx, float y) {
    char t[48];
    if (p->kind == P_GATE) snprintf(t, sizeof t, "%.31s", p->name); else snprintf(t, sizeof t, "%.31s=%c", p->name, sig_char(p));
    fill((int)(cx - text_w(1.0f, t) / 2) - 1, (int)y - 4, (int)text_w(1.0f, t) + 1, 9, C_BG);
    text_mid(cx, y, 1.0f, T_TEXT, t);
}
/* round 1's look: the tile, then the card round it (name at the top, what it is at the bottom) */
static void card_part(const Part *p, float fx, float fy, int cell, int sel) {
    int cx = (int)fx, cy = (int)fy, bw = cell * 3 / 4, bh = cell * 3 / 5, x = cx - bw / 2, y = cy - bh / 2, s = cell >= 64 ? 2 : 1;
    uint32_t col = g_net[p->net].unstable ? C_BAD : g_net[p->net].v ? T_ON : T_OFF;
    if (g_opt.emoji) emoji_part(p, fx, fy, cell);
    else if (p->kind == P_GATE) {
        fill(x, y, bw - 6, bh, T_BODY); frame_box(x, y, bw - 6, bh, 2, col);
        fill(x + bw - 6, cy - 3, 6, 6, col);                                   /* the NOT bubble of a NAND */
        text_mid((float)(x + (bw - 6) / 2), (float)cy, bw >= 54 ? (float)s : 1.0f, T_TEXT, "NAND");
    } else {
        uint32_t face = g_net[p->net].unstable ? C_BAD : high_of(p) ? T_ON : T_BODY;
        fill(x, y, bw, bh, face); frame_box(x, y, bw, bh, p->kind == P_IN ? 2 : 4, p->kind == P_IN ? T_TEXT : col);
        char v[2] = { sig_char(p), 0 };
        text_mid(fx, fy, 2.0f, face == T_BODY ? T_TEXT : C_BG, v);
    }
    int kw = cell * 7 / 8, kh = cell - 4, kx = cx - kw / 2, ky = cy - kh / 2;
    frame_box(kx, ky, kw, kh, sel ? 2 : 1, sel ? C_SEL : col);
    int hh = (kh - bh) / 2;                                                    /* the two bands above and below the tile */
    if (hh >= 8) {
        fill(kx + 1, ky + 1, kw - 2, hh - 1, T_GRID); text_mid(fx, (float)ky + 1 + (float)hh / 2, 1.0f, T_TEXT, p->name);
        const char *k = p->kind == P_GATE ? (inverter_like(p) ? "NOT" : "GATE") : p->look == L_SWITCH ? "SWITCH" : p->look == L_BUTTON ? "BUTTON" : p->look == L_LED ? "LED" : p->kind == P_IN ? "INPUT" : "OUTPUT";
        if (text_w(1.0f, k) <= kw - 2) text_mid(fx, (float)(ky + kh - 1) - (float)hh / 2, 1.0f, T_OFF + 0x303030, k);
    }
}
static void cjk_part(const Part *p, float cx, float cy, int cell, int sel) {
    int px = cell * 9 / 20;
    uint32_t c = g_net[p->net].unstable ? C_BAD : high_of(p) ? T_ON : T_TEXT;
    fill((int)cx - cell * 36 / 100, (int)cy - cell * 36 / 100, cell * 72 / 100, cell * 72 / 100, T_BODY);
    frame_box((int)cx - cell * 36 / 100, (int)cy - cell * 36 / 100, cell * 72 / 100, cell * 72 / 100, sel ? 2 : 1, sel ? C_SEL : net_col(p->net));
    if (g_opt.emoji) emoji_part(p, cx, cy, cell); else cjk_text(cx, cy, strlen(look_of(p)->cjk) > 3 ? cell / 3 : px, c, look_of(p)->cjk);
    part_caption(p, cx, cy + (float)cell * 0.44f);
}

/* ---------------- hierarchy lines: the circuit on top, every part hanging from it ---------------- */
static void dashed(float ax, float ay, float bx, float by, uint32_t c) {
    float dx = bx - ax, dy = by - ay, len = sqrtf(dx * dx + dy * dy);
    for (float t = 0; t < len; t += 10) { float e = t + 6 > len ? len : t + 6; line(ax + dx * t / len, ay + dy * t / len, ax + dx * e / len, ay + dy * e / len, 2, c); }
}
static void root_tag(float cx, float y) {
    char t[64]; snprintf(t, sizeof t, "circuit %.47s", g_chip[g_stamped].label);
    float w = text_w(1.5f, t) + 10;
    fill((int)(cx - w / 2), (int)y - 9, (int)w, 18, T_BODY); frame_box((int)(cx - w / 2), (int)y - 9, (int)w, 18, 1, C_TIE);
    text_mid(cx, y, 1.5f, C_TIE, t);
}
static void ties_flat(int cell, int x0, int y0) {
    if (!g_opt.lines || g_stamped < 0) return;
    float rx = (float)(x0 + cell * GW / 2), ry = (float)(y0 + 12);
    for (int i = 0; i < g_npart; i++) { float cx, cy; centre(&g_part[i], cell, x0, y0, &cx, &cy); dashed(rx, ry + 9, cx, cy, C_TIE); }
}

/* ---------------- 3D ---------------- */
#define TT 24
#define D3W 640
#define D3H 400
static double g_eye[3], g_fwd[3], g_rt[3], g_up[3];
static int g_3dx, g_3dy, g_3dw, g_3dh;      /* where the 3D picture lies in our image */
static unsigned char g_pic[D3W * D3H * 4]; static int g_have3d; static uint64_t g_done3d;
static void cam_setup(void) {
    double W = GW + 2, H = GH + 2;
    if (g_camx < -50) { g_camx = (float)(W / 2); g_camz = (float)(H / 2); }
    int pov = g_opt.pov;
    double yaw = g_yaw * M_PI / 180, pitch, dist, T[3] = { g_camx, 1.2, g_camz };
    if (pov == 1) { pitch = -24; dist = 0; T[1] = 3.0; T[2] = g_camz - H / 2 - 0.2; }      /* first person: the eye stands at the near edge (w walks in) */
    else if (pov == 3) { pitch = -38; dist = 10.5; }
    else if (pov == 4) { pitch = -89; dist = 7.6; }
    else { pitch = -48; dist = 7.6; }
    pitch += g_tilt; if (pitch < -89) pitch = -89; if (pitch > 20) pitch = 20;
    double b = pitch * M_PI / 180;
    g_fwd[0] = sin(yaw) * cos(b); g_fwd[1] = sin(b); g_fwd[2] = cos(yaw) * cos(b);
    for (int k = 0; k < 3; k++) g_eye[k] = T[k] - g_fwd[k] * dist;
    g_rt[0] = g_fwd[2]; g_rt[1] = 0; g_rt[2] = -g_fwd[0];      /* up x forward */
    double l = sqrt(g_rt[0] * g_rt[0] + g_rt[2] * g_rt[2]); if (l > 0) { g_rt[0] /= l; g_rt[2] /= l; }
    g_up[0] = g_fwd[1] * g_rt[2] - g_fwd[2] * g_rt[1]; g_up[1] = g_fwd[2] * g_rt[0] - g_fwd[0] * g_rt[2]; g_up[2] = g_fwd[0] * g_rt[1] - g_fwd[1] * g_rt[0];
}
/* a world point on our image. 0 = behind the camera. The renderer draws +x to the left, so the picture is turned (as the office's 3D is). */
static int project(double x, double y, double z, float *sx, float *sy) {
    double v[3] = { x - g_eye[0], y - g_eye[1], z - g_eye[2] };
    double d = v[0] * g_fwd[0] + v[1] * g_fwd[1] + v[2] * g_fwd[2]; if (d < 0.2) return 0;
    double f = (D3H / 2.0) / 0.8391, px = D3W / 2.0 + (v[0] * g_rt[0] + v[1] * g_rt[1] + v[2] * g_rt[2]) * f / d, py = D3H / 2.0 - (v[0] * g_up[0] + v[1] * g_up[1] + v[2] * g_up[2]) * f / d;
    *sx = (float)(g_3dx + px * g_3dw / D3W); *sy = (float)(g_3dy + py * g_3dh / D3H);
    return 1;
}
/* board pixels (as the flat views use) to world cells: one margin cell all round, the top row of the board farthest from the camera */
static void to_world(float px, float py, int cell, int x0, int y0, double *x, double *z) { *x = (px - (float)x0) / (float)cell + 1; *z = GH - (py - (float)y0) / (float)cell + 1; }
static void s_box(FILE *f, double x0, double y0, double z0, double x1, double y1, double z1, unsigned c) { fprintf(f, "BOX %.3f %.3f %.3f %.3f %.3f %.3f %u %u %u\n", x0, y0, z0, x1, y1, z1, c >> 16 & 255, c >> 8 & 255, c & 255); }
static void s_rod(FILE *f, double ax, double ay, double az, double bx, double by, double bz, double r, unsigned c) { fprintf(f, "ROD %.3f %.3f %.3f %.3f %.3f %.3f %.3f %u %u %u\n", ax, ay, az, bx, by, bz, r, c >> 16 & 255, c >> 8 & 255, c & 255); }
static void s_cyl(FILE *f, double x, double z, double y0, double y1, double r, unsigned c) { fprintf(f, "CYL %.3f %.3f %.3f %.3f %.3f %u %u %u\n", x, z, y0, y1, r, c >> 16 & 255, c >> 8 & 255, c & 255); }
static void s_prism(FILE *f, double x, double z, double y0, double y1, const float (*v)[2], int n, unsigned c) {
    fprintf(f, "PRISM %.3f %.3f %u %u %u %d", y0, y1, c >> 16 & 255, c >> 8 & 255, c & 255, n);
    for (int i = 0; i < n; i++) fprintf(f, " %.3f %.3f", x + v[i][0], z + v[i][1]);
    fputc('\n', f);
}
static void s_part(FILE *f, const Part *p, double x, double z, int sel) {
    static const float NAND[7][2] = { { -.30f, -.28f }, { .02f, -.28f }, { .18f, -.20f }, { .26f, 0 }, { .18f, .20f }, { .02f, .28f }, { -.30f, .28f } }, TRI[3][2] = { { -.28f, -.26f }, { .22f, 0 }, { -.28f, .26f } };
    unsigned live = g_net[p->net].unstable ? C_BAD : high_of(p) ? C_HIGH : C_LOW, body = sel ? C_SEL : C_BODY;
    if (sel) s_box(f, x - .42, 1.0, z - .42, x + .42, 1.03, z + .42, 0x005a5a);
    if (p->kind == P_GATE) {
        if (inverter_like(p)) s_prism(f, x, z, 1.0, 1.4, TRI, 3, body); else s_prism(f, x, z, 1.0, 1.4, NAND, 7, body);
        s_cyl(f, x + .33, z, 1.0, 1.3, .07, live);
    } else if (p->look == L_SWITCH) {
        s_box(f, x - .32, 1.0, z - .16, x + .32, 1.12, z + .16, 0x505860);
        s_cyl(f, x - .24, z, 1.0, 1.28, .06, C_POST); s_cyl(f, x + .18, z, 1.0, 1.28, .06, C_POST);
        s_rod(f, x - .24, 1.3, z, x + .18, p->v ? 1.3 : 1.75, z, .05, sel ? C_SEL : C_TEXT);
    } else if (p->look == L_BUTTON) {
        s_box(f, x - .28, 1.0, z - .28, x + .28, 1.18, z + .28, 0x505860);
        s_cyl(f, x, z, 1.18, p->v ? 1.26 : 1.52, .17, p->v ? C_HIGH : 0xd04040);
    } else if (p->look == L_LED) {
        s_cyl(f, x, z, 1.0, 1.14, .28, sel ? C_SEL : C_LOW);
        s_cyl(f, x, z, 1.14, 1.6, .2, high_of(p) ? 0xff2020 : 0x501818);
    } else s_box(f, x - .26, 1.0, z - .26, x + .26, p->kind == P_IN ? 1.5 : 1.35, z + .26, sel ? C_SEL : high_of(p) ? C_HIGH : 0x606468);
}
/* write the scene as a desk folder and have the house renderer draw it. Only when something changed. */
static void render_3d(int cell, int x0, int y0) {
    cam_setup();
    char base[PL + 40], desk[PL + 56], f[PL + 160]; snprintf(base, sizeof base, "%s/d3", g_state); mkdir(base, 0777);
    snprintf(desk, sizeof desk, "%s/desk", base); mkdir(desk, 0777);
    int W = GW + 2, H = GH + 2, at = part_at(g_cx, g_cy);
    char *shapes = NULL, *events = NULL; size_t ns = 0, ne = 0;
    FILE *s = open_memstream(&shapes, &ns), *e = open_memstream(&events, &ne); if (!s || !e) return;
    /* the pretty grid, as thin strips on the floor */
    for (int i = 0; i <= GW; i++) s_box(s, i + 1 - .015, 1.0, 1, i + 1 + .015, 1.012, GH + 1, 0x3a4258);
    for (int j = 0; j <= GH; j++) s_box(s, 1, 1.0, j + 1 - .015, GW + 1, 1.012, j + 1 + .015, 0x3a4258);
    for (int r = 0; r < g_nroute; r++) {
        Route *w = &g_route[r]; unsigned c = g_net[w->net].unstable ? C_BAD : g_net[w->net].v ? C_HIGH : C_LOW; double up = g_net[w->net].v ? .012 : 0;
        for (int i = 0; i + 1 < w->n; i++) { double ax, az, bx, bz; to_world(w->p[i].x, w->p[i].y, cell, x0, y0, &ax, &az); to_world(w->p[i + 1].x, w->p[i + 1].y, cell, x0, y0, &bx, &bz); s_rod(s, ax, 1.08 + up, az, bx, 1.08 + up, bz, .045, c); }
    }
    for (int i = 0; i < g_njunc; i++) { double x, z; to_world(g_junc[i].x, g_junc[i].y, cell, x0, y0, &x, &z); s_cyl(s, x, z, 1.0, 1.2, .08, C_POST); }
    for (int i = 0; i < g_npart; i++) {
        Part *p = &g_part[i]; double x = g_ox + p->x + 1.5, z = GH - (g_oy + p->y) + 0.5;
        if (g_opt.emoji) {      /* a standing emoji, the renderer's own picture model, on a pad in the value's colour */
            const Look *k = look_of(p); s_box(s, x - .4, 1.0, z - .4, x + .4, 1.05, z + .4, i == at ? C_SEL : k->rgb);
            fprintf(e, "%d %d %u %u %u em%s 0 2 0 0 0 0 0.05\n", (int)x, (int)z, k->rgb >> 16 & 255, k->rgb >> 8 & 255, k->rgb & 255, k->hex);
        } else s_part(s, p, x, z, i == at);
    }
    if (g_opt.lines && g_stamped >= 0) for (int i = 0; i < g_npart; i++) s_rod(s, W / 2.0, 3.4, H / 2.0, g_ox + g_part[i].x + 1.5, 1.45, GH - (g_oy + g_part[i].y) + 0.5, .022, C_TIE);
    if (g_opt.lines && g_stamped >= 0) s_box(s, W / 2.0 - .3, 3.35, H / 2.0 - .3, W / 2.0 + .3, 3.75, H / 2.0 + .3, C_TIE);
    /* Cursword's cell: four corner blocks */
    for (int k = 0; k < 4; k++) { double x = g_cx + 1 + (k & 1 ? .86 : 0), z = GH - g_cy + (k & 2 ? .86 : 0); s_box(s, x, 1.0, z, x + .14, 1.14, z + .14, 0xff55ff); }
    fclose(s); fclose(e);
    char eye[160]; snprintf(eye, sizeof eye, "%.3f %.3f %.3f %.2f %.2f", g_eye[0], g_eye[1], g_eye[2], (double)g_yaw, asin(g_fwd[1]) * 180 / M_PI);
    uint64_t sig = 1469598103934665603ULL;
    for (size_t i = 0; i < ns; i++) sig = (sig ^ (unsigned char)shapes[i]) * 1099511628211ULL;
    for (size_t i = 0; i < ne; i++) sig = (sig ^ (unsigned char)events[i]) * 1099511628211ULL;
    for (const char *c = eye; *c; c++) sig = (sig ^ (unsigned char)*c) * 1099511628211ULL;
    if (sig == g_done3d && g_have3d) { free(shapes); free(events); return; }
    FILE *o;
    snprintf(f, sizeof f, "%s/cells.txt", desk); if ((o = fopen(f, "w"))) { fprintf(o, "width=%d\nheight=%d\ntile_px=%d\natlas_cols=16\ncells\n", W, H, TT); for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) fprintf(o, "1,0%c", x + 1 < W ? ' ' : '\n'); fclose(o); }
    static unsigned char atlas[TT * 16 * TT * 4];
    for (int y = 0; y < TT; y++) for (int x = 0; x < TT * 16; x++) { unsigned char *q = atlas + 4 * (y * TT * 16 + x); q[0] = 0x16; q[1] = 0x19; q[2] = 0x22; q[3] = 255; }
    snprintf(f, sizeof f, "%s/cells.rgba", desk); if ((o = fopen(f, "wb"))) { fwrite(atlas, 1, sizeof atlas, o); fclose(o); }
    snprintf(f, sizeof f, "%s/shapes.txt", desk); if ((o = fopen(f, "w"))) { fwrite(shapes, 1, ns, o); fclose(o); }
    snprintf(f, sizeof f, "%s/events.txt", desk); if ((o = fopen(f, "w"))) { fwrite(events, 1, ne, o); fclose(o); }
    free(shapes); free(events);
    if (g_opt.emoji) {      /* 32 x 32 pictures where the renderer looks for event frames */
        const char *sub[] = { "/#.NNEST_ASSETS", "/#.NNEST_ASSETS/tsots-characters", "/#.NNEST_ASSETS/tsots-characters/frames" };
        for (int i = 0; i < 3; i++) { snprintf(f, sizeof f, "%s%s", base, sub[i]); mkdir(f, 0777); }
        for (int i = 0; i < g_npart; i++) {
            const Look *k = look_of(&g_part[i]); const unsigned char *pic = emv_pic(k->hex); if (!pic) continue;
            unsigned char small[32 * 32 * 4];
            for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) memcpy(small + (y * 32 + x) * 4, pic + (y * 2 * 64 + x * 2) * 4, 4);
            snprintf(f, sizeof f, "%s/#.NNEST_ASSETS/tsots-characters/frames/em%s_0_2_0.rgba", base, k->hex); if ((o = fopen(f, "wb"))) { fwrite(small, 1, sizeof small, o); fclose(o); }
        }
    }
    char bin[PL + 100], sh[PL + 100], raw[PL + 80];
    snprintf(bin, sizeof bin, "%s/&.widgits/board-viewer/ops/+x/bv_gpu_desk_render.+x", g_house); snprintf(sh, sizeof sh, "%s/&.widgits/board-viewer/ops/bv_raymarch.frag", g_house);
    snprintf(raw, sizeof raw, "%s/view.raw", base); unlink(raw);
    pid_t pid = fork();
    if (pid == 0) { setenv("DESK_EYE", eye, 1); setenv("BV_SHADER_FILE", sh, 1); int n = open("/dev/null", O_WRONLY); if (n >= 0) { dup2(n, 1); dup2(n, 2); } execl(bin, bin, desk, raw, (char *)NULL); _exit(127); }
    if (pid > 0) { int st; while (waitpid(pid, &st, 0) < 0 && errno == EINTR) { } }
    o = fopen(raw, "rb"); g_have3d = o && fread(g_pic, 1, sizeof g_pic, o) == sizeof g_pic; if (o) fclose(o);
    g_done3d = sig;
}
static void draw_3d(int cell, int x0, int y0, int h) {
    g_3dw = g_iw; g_3dh = g_iw * D3H / D3W; if (g_3dh > h) { g_3dh = h; g_3dw = h * D3W / D3H; }
    g_3dx = (g_iw - g_3dw) / 2; g_3dy = (h - g_3dh) / 2;
    render_3d(cell, x0, y0);
    if (!g_have3d) { text_mid(g_iw / 2.0f, h / 2.0f, 2.0f, C_BAD, "NO 3D PICTURE: build bv_gpu_desk_render"); return; }
    for (int y = 0; y < g_3dh; y++) for (int x = 0; x < g_3dw; x++) {
        const unsigned char *q = g_pic + 4 * ((size_t)(y * D3H / g_3dh) * D3W + (size_t)(D3W - 1 - x * D3W / g_3dw));
        put_px(g_3dx + x, g_3dy + y, (uint32_t)q[0] << 16 | (uint32_t)q[1] << 8 | q[2]);
    }
    float sx, sy;
    for (int i = 0; i < g_npart; i++) {      /* names and values float over their parts */
        Part *p = &g_part[i];
        if (project(g_ox + p->x + 1.5, 1.0, GH - (g_oy + p->y) + 0.05, &sx, &sy) && sy < h - 6) part_caption(p, sx, sy);
    }
    if (g_opt.lines && g_stamped >= 0 && project((GW + 2) / 2.0, 4.0, (GH + 2) / 2.0, &sx, &sy) && sy > 10) root_tag(sx, sy);
    if (project(g_cx + 1.5, 1.3, GH - g_cy + 0.5, &sx, &sy)) draw_sprite((int)sx - 14, (int)sy - 22, 28);
}
/* the part a click in the 3D picture lands on: the nearest one drawn within 34 pixels, or -1 */
static int pick_3d(int px, int py) {
    int best = -1; float bd = 34.0f * 34.0f, sx, sy;
    for (int i = 0; i < g_npart; i++) if (project(g_ox + g_part[i].x + 1.5, 1.25, GH - (g_oy + g_part[i].y) + 0.5, &sx, &sy)) {
        float d = (sx - px) * (sx - px) + (sy - py) * (sy - py); if (d < bd) { bd = d; best = i; }
    }
    return best;
}

/* ---------------- view keys ---------------- */
static void save_options(void);
static void say_view(void) {
    if (g_opt.view == 3) note("3D %s. q e turn, w s a d walk, r t tilt, p back to 2D.", POV_NAME[g_opt.pov]);
    else note("%s view%s", g_opt.view == 0 ? "Falstad" : g_opt.view == 1 ? "card" : "Chinese", g_opt.emoji ? ", emoji" : "");
}
static int flat_back(int v) { return v == 1 ? 1 : 0; }
/* 1 = it was a view key (they work with In on or off) */
static int view_key(int k) {
    if (k >= 'A' && k <= 'Z') k += 32;
    double a = g_yaw * M_PI / 180, fx = sin(a), fz = cos(a);
    int d3 = g_opt.view == 3;
    if (k == 'y' || k == 'u' || k == 'i' || k == 'o') { g_opt.pov = k == 'y' ? 1 : k == 'u' ? 2 : k == 'i' ? 3 : 4; if (!d3) { if (g_opt.view != 2) g_opt.back = g_opt.view; g_opt.view = 3; } }
    else if (k == 'p') { if (d3) g_opt.view = flat_back(g_opt.back); else { if (g_opt.view != 2) g_opt.back = g_opt.view; g_opt.view = 3; if (g_opt.pov < 1) g_opt.pov = 2; } }
    else if (k == '`') { if (g_opt.view == 2) g_opt.view = g_opt.cjkback; else { g_opt.cjkback = g_opt.view; g_opt.view = 2; } }
    else if (k == '/') { if (g_opt.view == 1) { g_opt.view = 0; g_opt.back = 0; } else { g_opt.view = 1; g_opt.back = 1; } }
    else if (k == '\\') g_opt.emoji = !g_opt.emoji;
    else if (k == '?') { g_opt.lines = !g_opt.lines; note("hierarchy lines %s", g_opt.lines ? "shown" : "hidden"); save_options(); return 1; }
    else if (strchr("qewsadrt", k) && k) {
        if (!d3) { note("q e w s a d r t move the 3D camera: press y u i o or p first."); return 1; }
        if (k == 'q') g_yaw -= 15; else if (k == 'e') g_yaw += 15; else if (k == 'r') g_tilt += 6; else if (k == 't') g_tilt -= 6;
        else {
            float dx = (float)(k == 'w' ? fx : k == 's' ? -fx : k == 'd' ? fz : -fz), dz = (float)(k == 'w' ? fz : k == 's' ? -fz : k == 'd' ? -fx : fx);
            cam_setup(); g_camx += dx; g_camz += dz;
            g_camx = g_camx < 0 ? 0 : g_camx > GW + 2 ? GW + 2 : g_camx;
            g_camz = g_camz < -3 ? -3 : g_camz > GH + 5 ? GH + 5 : g_camz;
        }
        g_opt.view = 3;
    } else return 0;
    say_view(); save_options(); return 1;
}
