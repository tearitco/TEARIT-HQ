/* MY TERRA: the office seen from above, one character per thing (text-included by office.c). A VIEW only: the same desks, the same places, the same right-click menu.
 * Rows: <house>/@.apps/org-chart/pets/terra_view.pdl. On/off: the file terra_view.on beside the window's ui file (a preference). */
#include "../../board-viewer/ops/bv_cjk_glyph.c"
#include <math.h>
static char of_terra_flag[PL + 40], of_terra_door[48] = "eden-seed";
static int of_terra_on(void) { return of_terra_flag[0] && !access(of_terra_flag, F_OK); }
/* the state file: "pov x z yaw"; pov 0 = flat RPG Maker picture, 1 first person, 2 third person, 3 free roam, 4 bird's eye, 5 flat Chinese characters. The house keys: y u i o, p = 2D <-> 3D, ` = characters */
typedef struct { int pov; double x, z, yaw, pitch; char who[48]; } OfPose;      /* who = the one you are (possession), "-" = only looking */
static OfPose of_terra_pose(const char *path) {
    OfPose p = { 0, -1, -1, 0, 0, "-" }; FILE *f = fopen(path, "r"); if (f) { if (fscanf(f, "%d %lf %lf %lf %lf %47s", &p.pov, &p.x, &p.z, &p.yaw, &p.pitch, p.who) < 1) p.pov = 0; fclose(f); } return p; }
/* <dir>/terra.txt is a window var: while you are someone, the arrows and Esc are yours and not the menu's */
static void of_terra_vars(const char *path, int arrows) { char v[PL + 48]; snprintf(v, sizeof v, "%s", path); char *q = strrchr(v, '/'); if (!q) return; snprintf(q + 1, 10, "terra.txt"); FILE *f = fopen(v, "w"); if (f) { fprintf(f, "arrows=%d\n", arrows); fclose(f); } }
static void of_terra_put(const char *path, OfPose p) { FILE *f = fopen(path, "w"); if (f) { fprintf(f, "%d %.2f %.2f %.1f %.1f %s\n", p.pov, p.x, p.z, p.yaw, p.pitch, p.who); fclose(f); } of_terra_vars(path, strcmp(p.who, "-") != 0); }
static void of_terra_toggle(const char *dir) {
    char p[PL + 40]; snprintf(p, sizeof p, "%s/terra_view.on", dir);
    if (unlink(p)) { OfPose n = { 5, -1, -1, 0, 0, "-" }; of_terra_put(p, n); } else of_terra_vars(p, 0);
}
/* click the one you want to be (terra_view.pdl: POSSESS | id). From the chart you arrive in third person; in My Terra the view stays */
static void of_terra_possess(const char *dir, const char *id) {
    char path[PL + 40]; snprintf(path, sizeof path, "%s/terra_view.on", dir);
    int on = !access(path, F_OK); OfPose p = of_terra_pose(path); if (!on) p.pov = 2;
    p.x = p.z = -1; p.yaw = p.pitch = 0; snprintf(p.who, sizeof p.who, "%.47s", id); of_terra_put(path, p);      /* it starts where its desk is */
}
static int of_terra_may(const char *id) {
    char p[PL + 80], l[200]; snprintf(p, sizeof p, "%.3000s/@.apps/org-chart/pets/terra_view.pdl", g_house); FILE *f = fopen(p, "r"); int yes = 0;
    while (f && fgets(l, sizeof l, f)) { char v[48]; if (sscanf(l, "POSSESS | %47s", v) == 1 && !strcmp(v, id)) yes = 1; } if (f) fclose(f);
    return yes;
}
/* HIERARCHY LINES (JB 2026-12-30): Shift+/ shows or hides them in EVERY view; hidden until asked for. The flag is the file lines.on beside the window's ui file,
 * so the choice stays when the view changes. A tie joins a person to their head (solid) or is a ledger link (dotted), as in the chart; the pets on the path have none, as in the chart. */
static char of_lines_flag[PL + 40];
static int of_lines_on(void) { return of_lines_flag[0] && !access(of_lines_flag, F_OK); }
static void of_lines_help(const char *slash, int y) {      /* the on-screen help line that says which way the choice stands */
    char t[64]; snprintf(t, sizeof t, "SHIFT + ? LINES %s   / %s", of_lines_on() ? "ON" : "OFF", slash);
    int w = (int)strlen(t) * 6 + 7; of_rect((of_w - w) / 2, y - 2, w, 11, 0x14100c); of_text(t, of_w / 2, y, of_w - 8, 1, 0xffd866);
}
typedef struct { int a, b, dotted; } OfTie;
#define OF_TIES (ORG_MAX + ORG_LINKS)
static int of_ties(const Org *o, const OlRect *box, const OrgStyle *st, OfTie *t) {
    int n = 0;
    for (int i = 0; i < o->nn; i++) { int p = o->n[i].parent; if (p >= 0 && box[i].w > 0 && box[p].w > 0 && st[i].side != 3 && st[p].side != 3) t[n++] = (OfTie){ p, i, 0 }; }
    for (int l = 0; l < o->nl; l++) {
        int a = -1, b = -1; for (int k = 0; k < o->nn; k++) { if (!strcmp(o->n[k].id, o->l[l].from)) a = k; if (!strcmp(o->n[k].id, o->l[l].to)) b = k; }
        if (a >= 0 && b >= 0 && a != b && box[a].w > 0 && box[b].w > 0 && st[a].side != 3 && st[b].side != 3) t[n++] = (OfTie){ a, b, 1 };
    }
    return n;
}
/* the flat pictures: straight from the middle of one to the middle of the other, under the figures; a dark edge so it reads on any floor */
static void of_ties_flat(const Org *o, const OlRect *box, const OrgStyle *st) {
    static OfTie t[OF_TIES]; if (!of_lines_on()) return;
    int n = of_ties(o, box, st, t);
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < n; i++) {
        const OlRect *a = &box[t[i].a], *b = &box[t[i].b]; double x = a->x + a->w / 2, y = a->y + a->h / 2, dx = b->x + b->w / 2 - x, dy = b->y + b->h / 2 - y, len = sqrt(dx * dx + dy * dy);
        for (int s = 0; s <= (int)len; s++) { if (t[i].dotted && (s / 6 & 1)) continue; int px = (int)(x + (len > 0 ? dx * s / len : 0)), py = (int)(y + (len > 0 ? dy * s / len : 0));
            if (pass) of_rect(px - 1, py - 1, 3, 3, OF_LINE); else of_rect(px - 2, py - 2, 5, 5, 0x14100c); }
    }
}
/* one key from the window. / = the chart and back; ? = hierarchy lines; y u i o choose the view, p = 2D <-> 3D, ` = characters.
 * While you are someone: arrows move, q e a d turn, w s r t tilt, Esc lets go. Only looking: q e turn, w s a d walk. */
/* backtick: the Chinese characters on and off. On remembers where you were (chart or a view, emoji or not); off puts exactly that back. */
static void of_terra_chars(const char *dir) {
    char path[PL + 40], back[PL + 40], emo[PL + 40]; snprintf(path, sizeof path, "%s/terra_view.on", dir); snprintf(back, sizeof back, "%s/chars_back", dir); snprintf(emo, sizeof emo, "%s/emoji.on", dir);
    int on = !access(path, F_OK), em = !access(emo, F_OK); OfPose p = of_terra_pose(path);
    if (on && p.pov == 5 && !em) {
        int was = 0, pov = 0, wem = 0; FILE *f = fopen(back, "r"); if (f) { if (fscanf(f, "%d %d %d", &was, &pov, &wem) != 3) was = 0; fclose(f); unlink(back); }
        if (wem) { FILE *e = fopen(emo, "w"); if (e) fclose(e); }
        if (was) { p.pov = pov; of_terra_put(path, p); } else { unlink(path); of_terra_vars(path, 0); }
        return;
    }
    FILE *f = fopen(back, "w"); if (f) { fprintf(f, "%d %d %d\n", on, p.pov, em); fclose(f); }
    unlink(emo); if (!on) { OfPose n = { 5, -1, -1, 0, 0, "-" }; of_terra_put(path, n); } else { p.pov = 5; of_terra_put(path, p); }
}
static void of_terra_key(const char *dir, int k) {
    char path[PL + 40]; snprintf(path, sizeof path, "%s/terra_view.on", dir);
    if (k == '/') { of_terra_toggle(dir); return; }      /* JB: / is the chart, no Shift needed */
    if (k == '?') { char l[PL + 40]; snprintf(l, sizeof l, "%s/lines.on", dir); if (unlink(l)) { FILE *f = fopen(l, "w"); if (f) fclose(f); } return; }      /* JB: Shift+/ shows or hides the hierarchy lines; the view is not written */
    if (k == '\\') { char e[PL + 40]; snprintf(e, sizeof e, "%s/emoji.on", dir); if (unlink(e)) { FILE *f = fopen(e, "w"); if (f) fclose(f); } return; }      /* emoji on and off: chart and every view; the view itself is not written */
    if (k == '`') { of_terra_chars(dir); return; }
    if (k >= 'A' && k <= 'Z') k += 32;
    if (access(path, F_OK)) {      /* from the chart too (JB 2026-12-30: "those pov switches should ALWAYS work"): a view key goes straight to its view */
        if (!k || !strchr("yuiop`", k)) return;
        OfPose n = { k == 'y' ? 1 : k == 'u' ? 2 : k == 'i' ? 3 : k == 'o' ? 4 : k == '`' ? 5 : 0, -1, -1, 0, 0, "-" }; of_terra_put(path, n); return; }
    OfPose p = of_terra_pose(path); double a = p.yaw * M_PI / 180, fx = sin(a), fz = cos(a), step = p.pov == 4 ? 2 : 1;
    int me = strcmp(p.who, "-") != 0, flat = p.pov == 0 || p.pov == 5;
    if (me && flat) { fx = 0; fz = 1; }      /* from above, up is up */
    if (k == 'y') p.pov = 1; else if (k == 'u') p.pov = 2; else if (k == 'i') p.pov = 3; else if (k == 'o') p.pov = 4; else if (k == 'p') p.pov = p.pov ? 0 : 2; else if (k == '`') p.pov = 5;
    else if (k == 'q' || (me && k == 'a')) p.yaw -= 15; else if (k == 'e' || (me && k == 'd')) p.yaw += 15;
    else if (me && (k == 'w' || k == 'r')) p.pitch += 6; else if (me && (k == 's' || k == 't')) p.pitch -= 6;
    else if (k == 27) snprintf(p.who, sizeof p.who, "-");
    else if ((!me && k == 'w') || (me && k == 200)) { p.x += fx * step; p.z += fz * step; }
    else if ((!me && k == 's') || (me && k == 201)) { p.x -= fx * step; p.z -= fz * step; }
    else if ((!me && k == 'd') || (me && k == 203)) { p.x += fz * step; p.z -= fx * step; }
    else if ((!me && k == 'a') || (me && k == 202)) { p.x -= fz * step; p.z += fx * step; }
    else return;
    if (p.pitch > 42) p.pitch = 42; if (p.pitch < -54) p.pitch = -54;
    of_terra_put(path, p);
}
static void of_terra_char(unsigned cp, int cx, int cy, int px, unsigned rgb) {
    const unsigned char *a = bv_cjk_coverage(cp, px); if (!a) return;
    for (int j = 0; j < px; j++) for (int i = 0; i < px; i++) {
        int x = cx - px / 2 + i, y = cy - px / 2 + j, k = a[j * px + i]; if (!k || x < 0 || y < 0 || x >= of_w || y >= of_h) continue;
        unsigned char *q = of_px + 4 * ((size_t)y * of_w + x);
        q[0] = (unsigned char)((q[0] * (255 - k) + (int)(rgb >> 16 & 255) * k) / 255); q[1] = (unsigned char)((q[1] * (255 - k) + (int)(rgb >> 8 & 255) * k) / 255); q[2] = (unsigned char)((q[2] * (255 - k) + (int)(rgb & 255) * k) / 255);
    }
}
/* the character and colour of one desk, from the rows */
static void of_terra_look(const char *key, unsigned *cp, unsigned *rgb) {
    char p[PL + 80], l[200]; snprintf(p, sizeof p, "%.3000s/@.apps/org-chart/pets/terra_view.pdl", g_house); FILE *f = fopen(p, "r"); int got_c = 0, got_g = 0; *cp = 0x4EBA; *rgb = 0xe8dcc0; if (!f) return;
    while (fgets(l, sizeof l, f)) {
        char kind[12], pat[48], val[16]; if (sscanf(l, "%11s | %47s | %15s", kind, pat, val) != 3) continue;
        if (strcmp(pat, "*") && !strstr(key, pat)) continue;
        if (!got_g && !strcmp(kind, "GLYPH")) { *cp = bv_cjk_utf8_first(val); got_g = 1; }
        if (!got_c && !strcmp(kind, "COLOR")) { *rgb = (unsigned)strtoul(val, NULL, 16); got_c = 1; }
    }
    fclose(f);
}
static void of_terra_draw(const Org *o, const OlRect *box, const OrgStyle *st) {
    const int C = 28; of_rect(0, 0, of_w, of_h, 0x0c1410);
    for (int y = 0; y < of_h / C; y++) for (int x = 0; x < of_w / C; x++) {
        int wall = !x || !y || x == of_w / C - 1 || y == of_h / C - 1;
        if (wall) of_terra_char(0x5899, x * C + C / 2, y * C + C / 2, C - 6, 0x6a6258);      /* 墙 */
        else of_rect(x * C + C / 2 - 1, y * C + C / 2 - 1, 2, 2, 0x26382c);
    }
    of_text("MY TERRA", of_w / 2, C + 8, of_w - 4 * C, 3, 0x5fe07a);
    of_text("P = 2D PICTURE   Y U I O = 3D", of_w / 2, C + 36, of_w - 4 * C, 1, 0x9fb8a8);
    of_lines_help("THE CHART", C + 48);
    of_ties_flat(o, box, st);
    for (int i = 0; i < o->nn; i++) {
        const OlRect *r = &box[i]; if (r->w <= 0) continue;
        char key[400]; snprintf(key, sizeof key, "%s %s %s", o->n[i].id, o->n[i].style, st[i].art);
        unsigned cp, rgb; of_terra_look(key, &cp, &rgb);
        int cx = r->x + r->w / 2, cy = r->y + r->h / 2;
        of_rect(cx - 17, cy - 17, 34, 34, o->n[i].busy == 2 ? 0x8c1f1a : o->n[i].busy ? 0x4a3c10 : 0x0c1410);      /* lit while busy */
        if (!strcmp(st[i].frame, "swirl")) { of_swirl(cx - 19, cy - 19, 38, 38); of_rect(cx - 15, cy - 15, 30, 30, 0x0c1410); }
        of_terra_char(cp, cx, cy, 30, rgb);
        of_text(o->n[i].label, cx, cy + 20, r->w > 96 ? r->w : 96, 1, o->n[i].busy == 2 ? 0xff6b60 : o->n[i].busy ? 0xffd866 : 0xc9d6c0);
    }
}

#define TC 32      /* office pixels per floor cell */
/* before any My Terra picture: the standing spot (your own desk when you become someone, else a free spot), kept inside the walls, and the desk of the one you are moved there */
static void of_terra_settle(const Org *o, const OlRect *box, OlRect *out, int lw, int lh) {
    OfPose p = of_terra_pose(of_terra_flag); int W = lw / TC + 2, H = lh / TC + 2, me = -1; if (W > 60) W = 60; if (H > 60) H = 60; if (W < 8) W = 8; if (H < 8) H = 8;
    for (int i = 0; i < o->nn; i++) { out[i] = box[i]; if (!strcmp(o->n[i].id, p.who)) me = i; }
    if (p.x < 0 && me >= 0 && box[me].w > 0) { p.x = (box[me].x + box[me].w / 2) / TC + 1.5; p.z = H - 1 - ((box[me].y + box[me].h / 2) / TC + 1) + 0.5; }
    if (p.x < 0) { p.z = 9; p.x = W / 2.0;      /* far enough in that the third-person camera stays inside the walls, and not on anyone's spot */
        for (int d = 0; d < W; d++) { int cx = W / 2 + (d & 1 ? -(d + 1) / 2 : d / 2), taken = 0; if (cx < 2 || cx > W - 3) continue;
            for (int i = 0; i < o->nn; i++) { const OlRect *r = &box[i]; if (r->w <= 0) continue; int x = (r->x + r->w / 2) / TC + 1, z = H - 1 - ((r->y + r->h / 2) / TC + 1); if (abs(x - cx) < 2 && abs(z - 9) < 2) taken = 1; }
            if (!taken) { p.x = cx + 0.5; break; } } }
    if (p.x < 1.2) p.x = 1.2; if (p.x > W - 1.2) p.x = W - 1.2; if (p.z < 1.2) p.z = 1.2; if (p.z > H - 1.2) p.z = H - 1.2;
    of_terra_put(of_terra_flag, p);
    if (me >= 0) { out[me].x = ((int)p.x - 1) * TC + TC / 2 - out[me].w / 2; out[me].y = (H - 2 - (int)p.z) * TC + TC / 2 - out[me].h / 2; }
}

/* ---- 3D: the same desks written as a desk folder (a projection, in the private data folder) and drawn by the house's offline renderer ---- */
#define TT 24      /* tile pixels */
static void of_terra_3d(const Org *o, const OlRect *box, const OrgStyle *st, int lw, int lh, unsigned long shape) {
    static unsigned long done_sig; static unsigned char pic[640 * 400 * 4]; static int have;
    OfPose p = of_terra_pose(of_terra_flag);
    int W = lw / TC + 2, H = lh / TC + 2; if (W > 60) W = 60; if (H > 60) H = 60; if (W < 8) W = 8; if (H < 8) H = 8;
    unsigned long sig = of_hash(shape * 31 + (unsigned long)(p.pov * 7 + (long)(p.x * 100) * 131 + (long)(p.z * 100) * 8191 + (long)p.yaw * 65537 + (long)p.pitch * 524287), p.who);
    sig += (unsigned long)of_emoji_on() * 15485863UL + (unsigned long)of_lines_on() * 32452843UL;
    if (sig != done_sig || !have) {
        char base[PL + 40], desk[PL + 56], f[PL + 160]; snprintf(base, sizeof base, "%s/sprites/terra3d", g_data); mkdir(base, 0700);
        snprintf(desk, sizeof desk, "%s/desk", base); mkdir(desk, 0700);
        snprintf(f, sizeof f, "%s/#.NNEST_ASSETS", base); mkdir(f, 0700); snprintf(f, sizeof f, "%s/#.NNEST_ASSETS/tsots-characters", base); mkdir(f, 0700); snprintf(f, sizeof f, "%s/#.NNEST_ASSETS/tsots-characters/frames", base); mkdir(f, 0700);
        FILE *c, *m, *ev, *ex, *at;
        snprintf(f, sizeof f, "%s/cells.txt", desk); if (!(c = fopen(f, "w"))) return;
        snprintf(f, sizeof f, "%s/map.txt", desk); if (!(m = fopen(f, "w"))) { fclose(c); return; }
        int flat_em = of_emoji_on() && p.pov == 4, desks = 0;      /* emoji from straight above: a standing figure is a sliver, so the emoji is the top of its floor tile (atlas rows 2 to 4) */
        fprintf(c, "width=%d\nheight=%d\ntile_px=%d\natlas_cols=16\natlas_tiles=4\nrock_slot=1\nevent_lift=1\ncells\n", W, H, TT);
        static char spot[48][400];
        static unsigned short cell[60 * 60][2];      /* the floor first, written after the lines have been laid on it */
        for (int y = 0; y < H; y++) { for (int x = 0; x < W; x++) { int w = !x || !y || x == W - 1 || y == H - 1; int sw = 0; for (int i = 0; !w && i < o->nn; i++) if (!strcmp(st[i].frame, "swirl") && box[i].w > 0) { int bx = (box[i].x + box[i].w / 2) / TC + 1, bz = H - 1 - ((box[i].y + box[i].h / 2) / TC + 1); if (abs(bx - x) < 2 && abs(bz - y) < 2) sw = 1; } int slot = 0; for (int i = 0; flat_em && !w && i < o->nn && desks < 48; i++) if (box[i].w > 0 && (box[i].x + box[i].w / 2) / TC + 1 == x && H - 1 - ((box[i].y + box[i].h / 2) / TC + 1) == y) { slot = 16 + desks++; char key[400]; snprintf(key, sizeof key, "%s %s %s", o->n[i].id, o->n[i].style, st[i].art); snprintf(spot[slot - 16], sizeof spot[0], "%s", key); break; } cell[y * W + x][0] = (unsigned short)(slot ? slot : w ? 2 : sw ? 3 : 1); cell[y * W + x][1] = (unsigned short)(slot ? 0 : w ? 2 : 0); fputc(w ? '#' : '.', m); } fputc('\n', m); }
        fclose(m);
        snprintf(f, sizeof f, "%s/extrusion.pdl", desk); if ((ex = fopen(f, "w"))) { fputs("EXTRUDE      | #                  | 2\nEXTRUDE      | default            | 0\n", ex); fclose(ex); }
        static unsigned char atlas[TT * 16 * TT * 4 * 54];      /* 54 rows of 16 tiles: all the desk renderer reads; rows 0 to 3 are the floor and the desk tiles, the rest the tiles a line crosses */
        for (int i = 0; i < 16; i++) for (int y = 0; y < TT; y++) for (int x = 0; x < TT; x++) { unsigned char *q = atlas + 4 * ((size_t)y * 16 * TT + i * TT + x); int edge = !x || !y;
            int r = i == 2 ? 110 : 34, g = i == 2 ? 104 : 72, b = i == 2 ? 96 : 52; if (edge) { r = r * 3 / 4; g = g * 3 / 4; b = b * 3 / 4; } q[0] = (unsigned char)r; q[1] = (unsigned char)g; q[2] = (unsigned char)b; q[3] = 255; if (i == 3) { unsigned v = of_swirl_at(x - TT / 2, y - TT / 2); q[0] = (unsigned char)(v >> 16); q[1] = (unsigned char)(v >> 8); q[2] = (unsigned char)v; } }
        if (of_emoji_on()) { emv_load(g_house); emv_tile(atlas, 16 * TT, TT, TT, 0, TT, 108, 178, 58, "-"); emv_tile(atlas, 16 * TT, TT, 2 * TT, 0, TT, 140, 70, 45, "1F9F1"); }
        for (int s = 0; s < desks; s++) { int ax = s % 16 * TT, ay = (1 + s / 16) * TT; emv_tile(atlas, 16 * TT, 4 * TT, ax, ay, TT, 108, 178, 58, "-"); unsigned char *sp = of_px; int sw = of_w, sh = of_h; of_px = atlas; of_w = 16 * TT; of_h = 4 * TT; of_emoji(spot[s], ax, ay, TT); of_px = sp; of_w = sw; of_h = sh; }
        /* the hierarchy lines lie ON the floor, so a figure stands in front of them: every floor cell a line crosses gets its own copy of its tile with the line painted on it */
        int slots = desks ? 16 + desks : 4;
        if (of_lines_on()) {
            static OfTie t[OF_TIES]; static double end[OF_TIES][4]; int n = of_ties(o, box, st, t);
            for (int i = 0; i < n; i++) for (int k = 0; k < 2; k++) { const OlRect *r = &box[k ? t[i].b : t[i].a];
                int x = (r->x + r->w / 2) / TC + 1, z = H - 1 - ((r->y + r->h / 2) / TC + 1); if (x < 1) x = 1; if (x > W - 2) x = W - 2; if (z < 1) z = 1; if (z > H - 2) z = H - 2; end[i][2 * k] = x + 0.5; end[i][2 * k + 1] = z + 0.5; }
            for (int y = 1; y < H - 1 && slots < 54 * 16; y++) for (int x = 1; x < W - 1 && slots < 54 * 16; x++) {
                int from = cell[y * W + x][0], near[OF_TIES], nn = 0; if (from >= 16) continue;      /* emoji from above: that tile IS the person */
                for (int i = 0; i < n; i++) { double ax = end[i][0], az = end[i][1], dx = end[i][2] - ax, dz = end[i][3] - az, l2 = dx * dx + dz * dz, s = l2 > 0 ? ((x + 0.5 - ax) * dx + (y + 0.5 - az) * dz) / l2 : 0; s = s < 0 ? 0 : s > 1 ? 1 : s;
                    double ex_ = ax + dx * s - (x + 0.5), ez_ = az + dz * s - (y + 0.5); if (ex_ * ex_ + ez_ * ez_ < 0.9 * 0.9) near[nn++] = i; }
                if (!nn) continue;
                static unsigned char tile[TT * TT * 4]; int hit = 0;
                for (int ty = 0; ty < TT; ty++) memcpy(tile + (size_t)ty * TT * 4, atlas + 4 * ((size_t)(from / 16 * TT + ty) * 16 * TT + from % 16 * TT), TT * 4);
                for (int ty = 0; ty < TT; ty++) for (int tx = 0; tx < TT; tx++) {
                    double wx = x + (tx + 0.5) / TT, wz = y + (ty + 0.5) / TT; int ink = 0;      /* 2 = the line, 1 = its dark edge */
                    for (int j = 0; j < nn && ink < 2; j++) { int i = near[j]; double ax = end[i][0], az = end[i][1], dx = end[i][2] - ax, dz = end[i][3] - az, l2 = dx * dx + dz * dz, s = l2 > 0 ? ((wx - ax) * dx + (wz - az) * dz) / l2 : 0; s = s < 0 ? 0 : s > 1 ? 1 : s;
                        double ex_ = ax + dx * s - wx, ez_ = az + dz * s - wz, d = sqrt(ex_ * ex_ + ez_ * ez_); if (d > 0.2 || (t[i].dotted && ((int)(s * sqrt(l2) * 2.5) & 1))) continue; ink = d <= 0.11 ? 2 : 1; }
                    if (ink) { unsigned char *q = tile + 4 * (ty * TT + tx); unsigned c = ink == 2 ? OF_LINE : 0x14100c; q[0] = (unsigned char)(c >> 16); q[1] = (unsigned char)(c >> 8); q[2] = (unsigned char)c; q[3] = 255; hit = 1; }
                }
                if (!hit) continue;
                for (int ty = 0; ty < TT; ty++) memcpy(atlas + 4 * ((size_t)(slots / 16 * TT + ty) * 16 * TT + slots % 16 * TT), tile + (size_t)ty * TT * 4, TT * 4);
                cell[y * W + x][0] = (unsigned short)slots++;
            }
        }
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) fprintf(c, "%d,%d%s", cell[y * W + x][0], cell[y * W + x][1], x + 1 < W ? " " : "\n");
        fclose(c);
        int atlas_rows = flat_em ? 4 : 1; if ((slots + 15) / 16 > atlas_rows && of_lines_on()) atlas_rows = (slots + 15) / 16;
        snprintf(f, sizeof f, "%s/cells.rgba", desk); if ((at = fopen(f, "wb"))) { fwrite(atlas, 1, (size_t)TT * 16 * TT * 4 * atlas_rows, at); fclose(at); }
        snprintf(f, sizeof f, "%s/events.txt", desk); if (!(ev = fopen(f, "w"))) return;
        for (int i = 0; i < o->nn; i++) {
            const OlRect *r = &box[i]; if (r->w <= 0) continue;
            int x = (r->x + r->w / 2) / TC + 1, z = H - 1 - ((r->y + r->h / 2) / TC + 1); if (x < 1) x = 1; if (x > W - 2) x = W - 2; if (z < 1) z = 1; if (z > H - 2) z = H - 2;
            static unsigned char fr[32 * 32 * 4]; memset(fr, 0, sizeof fr); size_t fr_len = of_emoji_on() ? sizeof fr : 16 * 24 * 4;
            if (of_emoji_on()) { char key[400]; snprintf(key, sizeof key, "%s %s %s", o->n[i].id, o->n[i].style, st[i].art); unsigned char *sp = of_px; int sw = of_w, sh = of_h; of_px = fr; of_w = 32; of_h = 32; of_emoji(key, 0, 0, 32); of_px = sp; of_w = sw; of_h = sh; } else
            { unsigned char *sp = of_px; int sw = of_w, sh = of_h; of_px = fr; of_w = 16; of_h = 24;      /* the desk's own figure, drawn by the same code as the chart, into a small picture */
              if (st[i].art[0] == '@') of_own(st[i].art + 1, st[i].band, 0, 8, 16); else if (st[i].art[0] && !strcmp(st[i].band, "mono")) of_blit_mono(st[i].art, 0, 8, 16, 16); else if (st[i].art[0]) of_blit(st[i].art, 0, 8, 16, 16);
              of_px = sp; of_w = sw; of_h = sh; }
            unsigned cp, rgb; char key[400]; snprintf(key, sizeof key, "%s %s %s", o->n[i].id, o->n[i].style, st[i].art); of_terra_look(key, &cp, &rgb);
            FILE *pf; snprintf(f, sizeof f, "%s/#.NNEST_ASSETS/tsots-characters/frames/tm_%.40s_0_2_0.rgba", base, o->n[i].id); if ((pf = fopen(f, "wb"))) { fwrite(fr, 1, fr_len, pf); fclose(pf); }
            if (flat_em) continue;      /* already on its floor tile */
            if (!strcmp(o->n[i].id, p.who)) continue;      /* that one is you: drawn below */
            if (p.pov == 4) fprintf(ev, "%d %d %u %u %u\n", x, z, rgb >> 16 & 255, rgb >> 8 & 255, rgb & 255);      /* from straight above a flat figure is a sliver: a block in its colour */
            else fprintf(ev, "%d %d %u %u %u tm_%.36s 0 2 0 0 0 0 0\n", x, z, rgb >> 16 & 255, rgb >> 8 & 255, rgb & 255, o->n[i].id);
        }
        double a = p.yaw * M_PI / 180, fx = sin(a), fz = cos(a), ex_ = p.x, ey = 2.2, ez = p.z, pitch = -5;
        if (!flat_em && p.pov != 1 && (p.pov == 2 || strcmp(p.who, "-"))) fprintf(ev, "%d %d 255 255 255 tm_%.36s 0 2 0 0 0 0 0\n", (int)p.x, (int)p.z, strcmp(p.who, "-") ? p.who : "jb");      /* you */
        if (p.pov == 2) {      /* you */ ex_ -= fx * 6; ez -= fz * 6; ey = 4.6; pitch = -22; }
        else if (p.pov == 3) { ex_ -= fx * 12; ez -= fz * 12; ey = 11; pitch = -32; }
        else if (p.pov == 4) { ex_ = W / 2.0 + (p.x - W / 2.0); ez = H / 2.0 + (p.z - 9); ey = (H > W * 5 / 8 ? H : W * 5 / 8) * 0.66 + 2; pitch = -89; }
        pitch += p.pitch; if (pitch < -89) pitch = -89;
        fclose(ev);
        char bin[PL + 80], sh[PL + 80], raw[PL + 80], eye[160]; snprintf(bin, sizeof bin, "%s/&.widgits/board-viewer/ops/+x/bv_gpu_desk_render.+x", g_house); snprintf(sh, sizeof sh, "%s/&.widgits/board-viewer/ops/bv_raymarch.frag", g_house);
        snprintf(raw, sizeof raw, "%s/view.raw", base); snprintf(eye, sizeof eye, "%.2f %.2f %.2f %.1f %.1f", ex_, ey, ez, p.yaw, pitch); unlink(raw);
        pid_t k = fork(); if (k == 0) { setenv("DESK_EYE", eye, 1); setenv("BV_SHADER_FILE", sh, 1); int n = open("/dev/null", O_WRONLY); if (n >= 0) dup2(n, 1); execl(bin, bin, desk, raw, (char *)NULL); _exit(127); }
        if (k > 0) { int stt; waitpid(k, &stt, 0); }
        FILE *rf = fopen(raw, "rb"); have = rf && fread(pic, 1, sizeof pic, rf) == sizeof pic; if (rf) fclose(rf); done_sig = sig;
    }
    of_rect(0, 0, of_w, of_h, 0x0c1410);
    if (have) { int w = of_w, h = w * 400 / 640; if (h > of_h - 60) { h = of_h - 60; w = h * 640 / 400; }
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { const unsigned char *s = pic + 4 * ((size_t)(y * 400 / h) * 640 + 639 - x * 640 / w);      /* the renderer draws +x to the left: turned back here, so left is left as in 2D */ unsigned char *q = of_px + 4 * ((size_t)(y + 60) * of_w + x + (of_w - w) / 2); q[0] = s[0]; q[1] = s[1]; q[2] = s[2]; q[3] = 255; } }
    else of_text("NO 3D PICTURE - THE RENDERER IS NOT BUILT", of_w / 2, of_h / 2, of_w - 40, 2, 0xff8866);
    static const char *const name[5] = { "2D", "FIRST PERSON", "THIRD PERSON", "FREE ROAM", "BIRD'S EYE" };
    char t[96]; snprintf(t, sizeof t, "MY TERRA  %s", name[p.pov > 0 && p.pov < 5 ? p.pov : 0]); of_text(t, of_w / 2, 8, of_w - 20, 3, 0x5fe07a);
    of_text(strcmp(p.who, "-") ? "YOU ARE CURSWORD: ARROWS MOVE   Q E TURN   W S TILT   Y U I O P VIEWS   ESC LET GO" : "Y U I O VIEWS   P 2D   BACKTICK CHARACTERS   Q E TURN   W S A D WALK", of_w / 2, 40, of_w - 20, 1, 0x9fb8a8);
    of_lines_help("THE CHART", 50);
}

/* ---- 2D, the RPG Maker way: a tiled floor with walls, each desk's own figure where its desk is ---- */
static void of_terra_2d(const Org *o, const OlRect *box, const OrgStyle *st) {
    char floor_t[64] = "Inside_a2/001", wall_t[64] = "SF_Inside_a4/040", p[PL + 80], l[200]; snprintf(p, sizeof p, "%.3000s/@.apps/org-chart/pets/terra_view.pdl", g_house);
    FILE *f = fopen(p, "r"); while (f && fgets(l, sizeof l, f)) { char which[12], v[64]; if (sscanf(l, "TILE | %11s | %63s", which, v) == 2) snprintf(!strcmp(which, "wall") ? wall_t : floor_t, 64, "%s", v); } if (f) fclose(f);
    const int C = 48; of_rect(0, 0, of_w, of_h, 0x0c1410);
    int em = of_emoji_on(); if (em) emv_load(g_house);
    for (int y = 0; y * C < of_h; y++) for (int x = 0; x * C < of_w; x++) { int edge = !y || !x || (x + 1) * C >= of_w || (y + 1) * C >= of_h; if (em) emv_tile(of_px, of_w, of_h, x * C, y * C, C, edge ? 140 : 108, edge ? 70 : 178, edge ? 45 : 58, edge ? "1F9F1" : "-"); else of_blit(edge ? wall_t : floor_t, x * C, y * C, C, C); }
    of_ties_flat(o, box, st);
    for (int i = 0; i < o->nn; i++) {
        const OlRect *r = &box[i]; if (r->w <= 0) continue;
        int cx = r->x + r->w / 2, cy = r->y + r->h / 2, x = cx - C / 2, y = cy - C / 2 - 6;
        if (o->n[i].busy) of_rect(x + 6, y + C - 6, C - 12, 8, o->n[i].busy == 2 ? 0xe5453a : 0xffd866);      /* lit floor while busy */
        if (!strcmp(st[i].frame, "swirl")) of_swirl(x + 2, y + 6, C - 4, C - 4);
        if (em) { char key[400]; snprintf(key, sizeof key, "%s %s %s", o->n[i].id, o->n[i].style, st[i].art); of_emoji(key, x, y, C); } else {
        if (st[i].art[0] == '@') of_own(st[i].art + 1, st[i].band, x, y, C); else if (st[i].art[0] && !strcmp(st[i].band, "mono")) of_blit_mono(st[i].art, x, y, C, C); else if (st[i].art[0]) of_blit(st[i].art, x, y, C, C);
        }
        int n = (int)strlen(o->n[i].label) * 6, wn = n < r->w ? n : r->w; of_rect(cx - wn / 2 - 3, cy + C / 2 - 4, wn + 6, 11, 0x14100c);
        of_text(o->n[i].label, cx, cy + C / 2 - 2, r->w > 96 ? r->w : 96, 1, o->n[i].busy == 2 ? 0xff6b60 : o->n[i].busy ? 0xffd866 : 0xffffff);
    }
    of_text("MY TERRA  2D", of_w / 2, C + 8, of_w - 4 * C, 3, 0x5fe07a);
    of_text("P = 3D   Y U I O VIEWS   BACKTICK CHARACTERS", of_w / 2, C + 36, of_w - 4 * C, 1, 0xffffff);
    of_lines_help("THE CHART", C + 48);
}
