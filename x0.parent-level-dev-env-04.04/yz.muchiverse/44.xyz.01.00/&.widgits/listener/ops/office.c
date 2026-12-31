/* office.c - the ORG panel of the voice window: a top-down game-room picture of the team, every agent at a desk with its name, job and busy mark, joined by the reporting lines (solid) and extra links (dotted).
 * Nothing here says WHO is on the team or HOW they look: _shared-lib/org_state.c derives the team (the org_op ledger, agents.txt, cli-hq's live files; styles and row mapping in @.apps/org-chart/org.pdl),
 * _shared-lib/org_layout.c places it (any depth, any width, wrapped to the window), this file draws it. A new hire, a new style or a new manager needs no change here.
 * A desk whose agent runs on another machine (org.pdl MACHINE rows) wears a small badge, picture and short text; the bottom bar, text only, puts the short text after the name.
 * A desk whose style has a role (org.pdl STYLE last column + ROLE rows) wears that role's small picture in the top right corner; the machine badge keeps the top left.
 * Behind the desks: a wall of windows with a sky that follows the clock, and a sign over one desk (office_bg.c, data in @.apps/org-chart/office_bg.pdl).
 * Art: a style is a private PNG (<data>/sprites/<name>.png, never copied into the house) or one of the house's RPG Maker tiles under &.widgits/palettes/sprites/rmmv (sprite.csv of r,g,b,a rows). A missing picture is simply not drawn.
 * Included by voice_ear.c. The picture is <data>/sprites/office.raw (rgba, size of the window's canvas as the renderer reports it) + office.receipt.txt, shown by the <canvas> element; the raw stays
 * out of the house because it holds the private art. It is redrawn only when its signature changes: every dot frame while somebody is busy, never while the office is idle. Every write is temp + rename. */
#include "../../_shared-lib/org_state.c"
#include "../../_shared-lib/org_layout.c"
#include "../../_shared-lib/company_calendar.c"
typedef struct { uint8_t p[64 * 64 * 4]; int n, res; } Tile;
#define OF_ART "&.widgits/palettes/sprites"
static unsigned char *of_px; static int of_w, of_h;
/* The machine badge says where a worker was SEEN running, not what its job title says (JB 2026-12-30: "make that more automated and free"): busy-truth.sh writes
 * <data>/at/<id> (jb or mac) from the process list each minute. A sighting under 10 minutes old wins; a desk typed jb or mac with no sighting wears no badge
 * (both are watched, so it is not running there); other machines (win) cannot be watched this way and keep the typed one. */
/* JB 2026-12-31: the Boss wears "zzz" while OZ (the free-model second boss) is holding the desk */
static int of_asleep(void) { char p[PL + 32]; snprintf(p, sizeof p, "%.3000s/standin/asleep", g_data); return access(p, F_OK) == 0; }
static void of_where(Org *o) {
    time_t now = time(NULL);
    for (int i = 0; i < o->nn; i++) {
        char p[PL + 96], at[16] = ""; struct stat st; snprintf(p, sizeof p, "%.3000s/at/%.60s", g_data, o->n[i].id);
        if (!strchr(o->n[i].id, '/') && !stat(p, &st) && now - st.st_mtime <= 600) { FILE *f = fopen(p, "r"); if (f) { if (fscanf(f, "%15s", at) != 1) at[0] = 0; fclose(f); } }
        if (at[0]) snprintf(o->n[i].machine, sizeof o->n[i].machine, "%.15s", at);
        else if (!strcmp(o->n[i].machine, "jb") || !strcmp(o->n[i].machine, "mac")) o->n[i].machine[0] = 0;
    }
}
/* the team for the bottom bar, in the same order as the ledger and the live rows; a style with "bar no" (the owner) is left out */
typedef struct { char name[48], job[80]; int busy; } Agent;
static int read_team(Agent *ag, int max) {
    static Org o; org_derive(&o, g_house, g_data); of_where(&o); int n = 0, fresh = page_is_fresh();      /* a fresh page (topbar.pdl): no busy marks */
    for (int i = 0; i < o.nn && n < max; i++) {
        OrgStyle s; org_style(g_house, o.n[i].style, &s); if (!s.bar) continue;
        OrgMachine m = { "", "" }; if (o.n[i].machine[0]) org_machine(g_house, o.n[i].machine, &m);
        snprintf(ag[n].name, sizeof ag[n].name, m.text[0] ? "%.29s (%s)" : "%.47s", o.n[i].label, m.text); snprintf(ag[n].job, sizeof ag[n].job, "%s", o.n[i].job); ag[n++].busy = fresh ? 0 : o.n[i].busy;
    }
    return n;
}
/* the cli-hq tab's own dots, on the same clock: " .", " ..", " ...", " .." every 400 ms */
static int of_frame(void) { return 2; }   /* 2026-12-29 (JB: lean CPU): the dots no longer move. Each step rewrote the whole 5 MB picture 2.5 times a second (12 MB/s, most of a core) whenever anyone was busy */
static const char *const of_dots[4] = { ".  ", ".. ", "...", ".. " };       /* padded: nothing shifts as they move */

static const Tile *of_tile(const char *rel) {
    static Tile t[128]; static char name[128][80]; static int used; int i;      /* one per style in use; 32 ran out on 2026-12-29 and new desks got the wrong picture */
    for (i = 0; i < used; i++) if (!strcmp(name[i], rel)) return t[i].n > 0 ? &t[i] : NULL;
    if (used == 128) return NULL;
    snprintf(name[used], sizeof name[0], "%s", rel); Tile *e = &t[used++]; e->n = -1;
    char p[PL + 160], l[128]; snprintf(p, sizeof p, "%s/%s/%s/sprite.csv", g_house, OF_ART, rel);
    FILE *f = fopen(p, "r"); if (!f) return NULL;
    int k = 0, r, g, b, a; e->res = 48;
    while (k < 64 * 64 && fgets(l, sizeof l, f)) if (sscanf(l, "# resolution=%d", &r) == 1) e->res = r > 0 && r <= 64 ? r : 48; else if (sscanf(l, "%d,%d,%d,%d", &r, &g, &b, &a) == 4) { unsigned char *q = e->p + 4 * k++; q[0] = (unsigned char)r; q[1] = (unsigned char)g; q[2] = (unsigned char)b; q[3] = (unsigned char)a; }
    fclose(f); if (k == e->res * e->res) e->n = 1;
    return e->n > 0 ? e : NULL;
}
static void of_rect(int x, int y, int w, int h, unsigned rgb) {
    for (int j = y < 0 ? 0 : y; j < y + h && j < of_h; j++) for (int i = x < 0 ? 0 : x; i < x + w && i < of_w; i++) {
        unsigned char *q = of_px + 4 * ((size_t)j * of_w + i); q[0] = (unsigned char)(rgb >> 16); q[1] = (unsigned char)(rgb >> 8); q[2] = (unsigned char)rgb; q[3] = 255; }
}
static void of_sprite(const char *rel, int x, int y, int w, int h) {      /* nearest neighbour into a w x h box; transparent pixels stay */
    const Tile *t = of_tile(rel); if (!t || w < 1 || h < 1) return;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        if (x + i < 0 || y + j < 0 || x + i >= of_w || y + j >= of_h) continue;
        const unsigned char *s = t->p + 4 * ((j * t->res / h) * t->res + i * t->res / w); if (s[3] < 128) continue;
        unsigned char *q = of_px + 4 * ((size_t)(y + j) * of_w + x + i); q[0] = s[0]; q[1] = s[1]; q[2] = s[2]; q[3] = 255; }
}
static void of_blit(const char *rel, int x, int y, int w, int h) {      /* a house RPG Maker tile */
    char p[80]; snprintf(p, sizeof p, "rmmv/%s", rel); of_sprite(p, x, y, w, h);
}
static void of_sprite_mono(const char *rel, int x, int y, int w, int h) {      /* black and white only: the mimes (JB 2026-12-29) */
    const Tile *t = of_tile(rel); if (!t || w < 1 || h < 1) return;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        if (x + i < 0 || y + j < 0 || x + i >= of_w || y + j >= of_h) continue;
        const unsigned char *s = t->p + 4 * ((j * t->res / h) * t->res + i * t->res / w); if (s[3] < 128) continue;
        int v = (s[0] * 3 + s[1] * 6 + s[2]) / 10; v = v > 128 ? 255 : 0;      /* pure black or white, a mime's greasepaint */
        unsigned char *q = of_px + 4 * ((size_t)(y + j) * of_w + x + i); q[0] = q[1] = q[2] = (unsigned char)v; q[3] = 255; }
}
static void of_blit_mono(const char *rel, int x, int y, int w, int h) { char p[80]; snprintf(p, sizeof p, "rmmv/%s", rel); of_sprite_mono(p, x, y, w, h); }
/* 5x7 capitals, one byte per row, bit 4 = left. Lower case is drawn as capitals; anything else unknown as '?'. */
static void of_glyph(int c, int x, int y, int s, unsigned rgb) {
    static const char set[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789*-_.'?()+&/";
    static const unsigned char g[][7] = {
        {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},
        {14,4,4,4,4,4,14},{7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},
        {14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
        {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,30,1,1,17,14},{6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,2,12},
        {0,21,14,31,14,21,0},{0,0,0,31,0,0,0},{0,0,0,0,0,0,31},{0,0,0,0,0,12,12},{4,4,8,0,0,0,0},{14,17,1,2,4,0,4},{2,4,8,8,8,4,2},{8,4,2,2,2,4,8},{0,4,4,31,4,4,0},{12,18,20,8,21,18,13},{1,1,2,4,8,16,16} };
    if (c == ' ') return;
    const char *q = strchr(set, c >= 'a' && c <= 'z' ? c - 32 : c); if (!q || !c) q = strchr(set, '?');
    for (int r = 0; r < 7; r++) for (int b = 0; b < 5; b++) if (g[q - set][r] & (16 >> b)) of_rect(x + b * s, y + r * s, s, s, rgb);
}
static void of_text(const char *t, int cx, int y, int maxw, int s, unsigned rgb) {       /* centred on cx, cut to maxw */
    int n = (int)strlen(t), fit = (maxw + s) / (6 * s); if (n > fit) n = fit;
    for (int i = 0, x = cx - (n * 6 - 1) * s / 2; i < n; i++, x += 6 * s) of_glyph((unsigned char)t[i], x, y, s, rgb);
}
/* A private picture: converted to what is drawn here, a u x u RGBA picture (transparent margins trimmed, shrunk by averaging, standing on the bottom edge), cached beside the PNG as <name>[-tint].<u>.rgba
 * and made again when the PNG is newer. A style's tint (rrggbb) recolours the headband: the only green in the top half of the picture; it keeps its shading. No file = nobody drawn. */
static int of_own_make(const char *png, const char *cache, int u, long tint) {
    unsigned char hd[24]; FILE *f = fopen(png, "rb"); if (!f) return -1;
    size_t got = fread(hd, 1, sizeof hd, f); fclose(f);
    if (got != sizeof hd || memcmp(hd, "\x89PNG", 4)) return -1;
    long w = (long)hd[16] << 24 | hd[17] << 16 | hd[18] << 8 | hd[19], h = (long)hd[20] << 24 | hd[21] << 16 | hd[22] << 8 | hd[23];
    if (w < 1 || h < 1 || w > 4096 || h > 4096) return -1;
    char raw[PL + 64], tmp[PL + 64]; snprintf(raw, sizeof raw, "%s.%d.raw", cache, (int)getpid()); snprintf(tmp, sizeof tmp, "%s.%d.t", cache, (int)getpid());
    char *a[] = { "ffmpeg", "-loglevel", "error", "-y", "-i", (char *)png, "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "rgba", raw, NULL };
    size_t need = (size_t)w * h * 4; unsigned char *in = NULL, *out = NULL; int ok = -1;
    if (run_to(NULL, a) == 0 && (f = fopen(raw, "rb"))) { in = (unsigned char *)malloc(need); if (in && fread(in, 1, need, f) != need) { free(in); in = NULL; } fclose(f); }
    unlink(raw);
    /* the headband, recoloured to the style's tint */
    if (in && tint >= 0) for (long y = 0; y < h * 48 / 100; y++) for (long x = 0; x < w; x++) { unsigned char *s = in + 4 * (y * w + x); if (s[1] > s[0] + 3 && s[1] > s[2] + 10) { int v = 150 + (s[0] * 3 + s[1] * 6 + s[2]) * 3 / 40; if (v > 251) v = 251; s[0] = (unsigned char)(v * (tint >> 16 & 255) / 255); s[1] = (unsigned char)(v * (tint >> 8 & 255) / 255); s[2] = (unsigned char)(v * (tint & 255) / 255); } }
    long x0 = w, y0 = h, x1 = -1, y1 = -1;
    if (in) for (long y = 0; y < h; y++) for (long x = 0; x < w; x++) if (in[4 * (y * w + x) + 3] >= 128) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    if (x1 >= 0 && (out = (unsigned char *)calloc((size_t)u * u, 4))) {
        long cw = x1 - x0 + 1, ch = y1 - y0 + 1; int dh = u * 15 / 16, dw = (int)(cw * dh / ch);        /* about as tall as the house characters in their tile */
        if (dw > u) { dw = u; dh = (int)(ch * dw / cw); }
        if (dw < 1) dw = 1;
        if (dh < 1) dh = 1;
        for (int j = 0; j < dh; j++) for (int i = 0; i < dw; i++) {
            long ax = x0 + i * cw / dw, bx = x0 + (i + 1) * cw / dw, ay = y0 + j * ch / dh, by = y0 + (j + 1) * ch / dh, r = 0, g = 0, b = 0, n = 0, all = 0;
            if (bx <= ax) bx = ax + 1;
            if (by <= ay) by = ay + 1;
            for (long y = ay; y < by; y++) for (long x = ax; x < bx; x++) { const unsigned char *s = in + 4 * (y * w + x); all++; if (s[3] >= 128) { r += s[0]; g += s[1]; b += s[2]; n++; } }
            if (n * 2 < all || !n) continue;
            unsigned char *q = out + 4 * ((size_t)(u - dh + j) * u + (u - dw) / 2 + i); q[0] = (unsigned char)(r / n); q[1] = (unsigned char)(g / n); q[2] = (unsigned char)(b / n); q[3] = 255;
        }
        if ((f = fopen(tmp, "wb"))) { size_t put = fwrite(out, 4, (size_t)u * u, f); if (!fclose(f) && put == (size_t)u * u && !rename(tmp, cache)) ok = 0; else unlink(tmp); }
    }
    free(in); free(out); return ok;
}
static void of_own(const char *who, const char *band, int x, int y, int u) {
    char png[PL + 80], cache[PL + 120]; struct stat ps, cs; unsigned char px[96 * 96 * 4];
    long tint = band[0] ? strtol(band, NULL, 16) : -1;
    snprintf(png, sizeof png, "%s/sprites/%s.png", g_data, who); snprintf(cache, sizeof cache, "%s/sprites/%s%s%s.%d.rgba", g_data, who, tint < 0 ? "" : "-", tint < 0 ? "" : band, u);
    if (u > 96 || stat(png, &ps)) return;
    if ((stat(cache, &cs) || cs.st_mtime < ps.st_mtime || cs.st_size != (off_t)u * u * 4) && of_own_make(png, cache, u, tint)) return;
    FILE *f = fopen(cache, "rb"); if (!f) return;
    size_t got = fread(px, 4, (size_t)u * u, f); fclose(f); if (got != (size_t)u * u) return;
    for (int j = 0; j < u; j++) for (int i = 0; i < u; i++) {
        const unsigned char *s = px + 4 * (j * u + i); if (s[3] < 128 || x + i < 0 || y + j < 0 || x + i >= of_w || y + j >= of_h) continue;
        unsigned char *q = of_px + 4 * ((size_t)(y + j) * of_w + x + i); q[0] = s[0]; q[1] = s[1]; q[2] = s[2]; q[3] = 255; }
}
/* the swirl frame (STYLE frame "swirl", JB 2026-12-30): purple, blue and pink turning around the middle. Still, not animated: it costs nothing to keep */
#include <math.h>
static unsigned of_swirl_at(int dx, int dy) {
    static const unsigned c[3] = { 0xb46bff, 0x4f8dff, 0xff6bd6 };
    double t = (atan2((double)dy, (double)dx) / 6.283185307 + 0.5) * 2 + sqrt((double)dx * dx + (double)dy * dy) / 34.0; t -= floor(t);
    int i = (int)(t * 3), j = (i + 1) % 3; double f = t * 3 - i; unsigned out = 0;
    for (int s = 16; s >= 0; s -= 8) out |= (unsigned)((c[i % 3] >> s & 255) * (1 - f) + (c[j] >> s & 255) * f) << s;
    return out;
}
static void of_swirl(int x, int y, int w, int h) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) of_rect(x + i, y + j, 1, 1, of_swirl_at(i - w / 2, j - h / 2)); }
/* the emoji picture style ('\'; owner 2026-12-30): the flag is the file emoji.on beside the window's ui file; the pictures and the NAME | office:<part> rows are the board's (bv_emoji.h) */
#include "../../board-viewer/ops/bv_emoji.h"
static char of_emoji_flag[PL + 40];
static int of_emoji_on(void) { return of_emoji_flag[0] && !access(of_emoji_flag, F_OK); }
static void of_emoji(const char *key, int x, int y, int size) {      /* the first office: row whose part is in the key, else office:* */
    emv_load(g_house); const char *hex = NULL, *star = NULL;
    for (int i = 0; i < emv_nrows && !hex; i++) { const EmvRow *r = &emv_rows[i]; if (r->kind != 'N' || strncmp(r->key, "office:", 7)) continue; if (!strcmp(r->key + 7, "*")) star = r->hex; else if (strstr(key, r->key + 7)) hex = r->hex; }
    emv_blit(of_px, of_w, of_h, x, y, size, emv_pic(hex ? hex : star));
}

static void of_person(const OlRect *r, int u, int ts, const OrgNode *a, const OrgStyle *st, const OrgRole *rl, const OrgMachine *mc, int top) {
    int x = r->x, y = r->y, bw = r->w, bh = r->h, cx = x + bw / 2, lh = 7 * ts + 4, green = !strcmp(st->frame, "green");
    of_rect(x, y, bw, bh, a->busy == 2 ? 0xe5453a : a->busy ? 0xffd866 : green ? 0x7ee787 : 0x8a6d4b);
    of_rect(x + 3, y + 3, bw - 6, bh - 6, green ? 0x1d4a30 : 0x3b2f22);
    if (!strcmp(st->frame, "swirl")) { of_swirl(x, y, bw, bh); of_rect(x + 6, y + 6, bw - 12, bh - 12, 0x241a38); }
    if (of_emoji_on()) { char key[400]; snprintf(key, sizeof key, "%s %s %s", a->id, a->style, st->art); of_emoji("furniture:chair", cx - u / 2, y + 4 + 16 * u / 48, u); of_emoji(key, cx - u / 2, y + 4 - 4 * u / 48, u); } else {
    of_blit("SF_Inside_c/037", cx - u / 2, y + 4 - 8 * u / 48, u, u);                /* chair: back, then seat */
    of_blit("SF_Inside_c/053", cx - u / 2, y + 4 + 40 * u / 48, u, u / 2);
    if (st->art[0] == '@') of_own(st->art + 1, st->band, cx - u / 2, y + 4 + 2 * u / 48, u);
    else if (st->art[0] && !strcmp(st->band, "mono")) of_blit_mono(st->art, cx - u / 2, y + 4 + 2 * u / 48, u, u);      /* mimes: black and white only, never full colour */
    else if (st->art[0]) of_blit(st->art, cx - u / 2, y + 4 + 2 * u / 48, u, u);
    }
    int dw = u * 3 / 2 < bw ? u * 3 / 2 : bw;
    of_blit("Inside_b/197", cx - dw / 2, y + 4 + 36 * u / 48, dw, u * 3 / 4);     /* the desk hides the legs: sitting */
    if (bw >= u * 3 / 2) of_blit(a->busy == 1 ? "SF_Inside_c/226" : "SF_Inside_c/225", cx + 14 * u / 48, y + 4 + 29 * u / 48, u * 5 / 8, u * 5 / 8);
    if (mc->art[0] || mc->text[0]) {      /* the machine badge, top left corner */
        int s = u / 2 > 32 ? 32 : u / 2 < 12 ? 12 : u / 2, tw = mc->text[0] ? (int)strlen(mc->text) * 6 - 1 : 0, pw = mc->art[0] ? s : 0, ph = pw, gw = tw > pw ? tw : pw;
        of_rect(x + 3, y + 3, gw + 2, ph + (tw ? 9 : 0) + 2, 0xc9d6ea);
        if (mc->art[0]) of_sprite(mc->art, x + 4 + (gw - s) / 2, y + 4, s, s);
        if (tw) of_text(mc->text, x + 4 + gw / 2, y + 5 + ph, gw, 1, 0x101010);
    }
    if (rl->art[0]) {      /* the role badge, top right corner */
        int s = u / 3 > 32 ? 32 : u / 3 < 10 ? 10 : u / 3;
        of_rect(x + bw - 5 - s, y + 3, s + 2, s + 2, 0xc9d6ea);
        of_sprite(rl->art, x + bw - 4 - s, y + 4, s, s);
    }
    char line[12][32]; int n = of_lines(a, (bw - 6 + ts) / (6 * ts), line);
    int band = y + 64 * u / 48; of_rect(x + 3, band, bw - 6, bh - 3 - (band - y), 0x101010);
    for (int i = 0; i < n; i++) { char *m = strchr(line[i], 1); if (m) for (const char *d = of_dots[of_frame()]; *m == 1; m++, d++) *m = *d; }
    for (int i = 0; i < n; i++) of_text(line[i], cx, band + 4 + i * lh, bw - 6, ts, a->busy == 2 ? 0xff6b60 : a->busy ? 0xffd866 : i && !top ? 0xc9d6ea : 0xffffff);
}
#define OF_LINE 0xc9b28a
static unsigned long of_hash(unsigned long h, const char *s) { while (*s) h = h * 33 + (unsigned char)*s++; return h * 33 + '|'; }
#include "office_calendar.c"
#include "office_review.c"
#include "office_bg.c"
#include "office_terra.c"
#include "office_menu.c"
/* RED = slacking (JB 2026-12-30), worked out live from the same facts as the gold: a desk that has a machine and is not "on call", with no sign of work for OF_SLACK_S.
 * The sign is <data>/busy/<id>, touched by busy-truth.sh from the running processes. Desks with no machine (voice helpers that wake when called) are never red. */
#define OF_SLACK_S 600
static void of_slack(Org *o) {
    time_t now = time(NULL);
    for (int i = 0; i < o->nn; i++) {
        if (o->n[i].busy || !o->n[i].machine[0] || strstr(o->n[i].job, "on call") || strstr(o->n[i].job, "On call")) continue;
        char p[PL + 96]; struct stat st; snprintf(p, sizeof p, "%.3000s/busy/%.60s", g_data, o->n[i].id);
        if (stat(p, &st) || now - st.st_mtime > OF_SLACK_S) o->n[i].busy = 2;
    }
}
/* chat faces (JB 2026-12-30, "our sprites tiny next to us in chat + tags kinda like discord"): <data>/chat-face/<id>/{sprite.csv,tag.txt}, written when the chart changes */
static void of_chat_faces(const Org *o, const OrgStyle *st) {
    char d[PL + 96], p[PL + 120]; snprintf(d, sizeof d, "%.3000s/chat-face", g_data); mkdir(d, 0700);
    for (int i = 0; i < o->nn; i++) { const OrgNode *a = &o->n[i]; if (!a->id[0] || strchr(a->id, '/') || a->id[0] == '.') continue;
        snprintf(d, sizeof d, "%.3000s/chat-face/%.60s", g_data, a->id); mkdir(d, 0700); ofm_sprite(&st[i], d);
        const char *tag = !strcmp(a->id, "jb") ? "OWNER" : !strcmp(a->id, "boss") ? (of_asleep() ? "zzz" : "BOSS") : !strcmp(a->id, "oz") ? "" : (strstr(a->job, "PET") || strstr(a->job, "pet")) ? "PET" : !strcmp(a->machine, "mac") ? "MAC" : !strcmp(a->machine, "win") ? "WIN" : !strcmp(a->machine, "jb") ? "JB-PC" : "BOT";
        snprintf(p, sizeof p, "%s/tag.txt", d); FILE *f = fopen(p, "w"); if (f) { fprintf(f, "%s\n", tag); fclose(f); } }
}
static void office(void) {
    static unsigned long sig, shape_sig; static int ow, oh; static Org o; static OrgStyle st[ORG_MAX]; static OrgMachine mc[ORG_MAX]; static OrgRole rl[ORG_MAX]; static OrgLayout L;
    char p[PL + 80], dir[PL + 8]; int i, W = 700, H = 760, working = 0;
    static int band, sign, lay_W, lay_H;      /* the wall of windows and the sign's room above the desks */
    snprintf(dir, sizeof dir, "%s", g_ui); { char *q = strrchr(dir, '/'); if (!q) return; *q = 0; }
    ofm_org = &o; ofm_box = L.box; ofm_st = st;
    snprintf(of_terra_flag, sizeof of_terra_flag, "%s/terra_view.on", dir);
    snprintf(of_emoji_flag, sizeof of_emoji_flag, "%s/emoji.on", dir);
    snprintf(of_lines_flag, sizeof of_lines_flag, "%s/lines.on", dir);
    ofm_requested();
    of_calendar_click(dir);      /* a click on the calendar strip opens its folder */
    snprintf(p, sizeof p, "%s/pieces/display/board_view.txt", dir); FILE *f = fopen(p, "r");
    if (f) { int a, b; if (fscanf(f, "%d %d", &a, &b) == 2 && a >= 64 && b >= 64 && a <= 4096 && b <= 4096) { W = a; H = b; } fclose(f); }
    org_derive(&o, g_house, g_data); of_slack(&o); of_where(&o);
    int fresh = page_is_fresh(); if (fresh) for (i = 0; i < o.nn; i++) o.n[i].busy = 0;      /* a fresh page: no busy and no slacking marks */
    unsigned char side[ORG_MAX] = { 0 }; unsigned long shape = 5381, art = (unsigned long)of_asleep();
    for (i = 0; i < o.nn; i++) {
        const OrgNode *a = &o.n[i]; org_style(g_house, a->style, &st[i]); side[i] = (unsigned char)st[i].side;
        shape = of_hash(of_hash(of_hash(of_hash(shape, a->id), a->label), a->job), a->style);
        shape = of_hash(of_hash(of_hash(shape, st[i].art), st[i].band), st[i].frame);
        memset(&rl[i], 0, sizeof rl[i]); if (st[i].role[0]) org_role(g_house, st[i].role, &rl[i]);
        shape = of_hash(shape, rl[i].art);      /* a flipped role redraws an idle office */
        memset(&mc[i], 0, sizeof mc[i]); if (a->machine[0]) org_machine(g_house, a->machine, &mc[i]);
        shape = of_hash(of_hash(shape, mc[i].art), mc[i].text);
        shape = shape * 33 + (unsigned long)a->busy + 4UL * side[i] + 16UL * (unsigned long)(a->parent + 1); working |= a->busy == 1;
        if (st[i].art[0] == '@') { struct stat s; snprintf(p, sizeof p, "%s/sprites/%s.png", g_data, st[i].art + 1); art = art * 1000003UL + (stat(p, &s) ? 0UL : (unsigned long)s.st_mtime * 31 + (unsigned long)s.st_size + 1); }
    }
    for (i = 0; i < o.nl; i++) shape = of_hash(of_hash(shape, o.l[i].from), o.l[i].to);
    shape = shape * 33 + (unsigned long)fresh;      /* the not-started page redraws the office once */
    { static unsigned long faces; if (faces != shape) { faces = shape; of_chat_faces(&o, st); } }
    of_calendar_sync(); CcStatus cal; char cal_head[64] = ""; int top = 0;      /* the company calendar strip; no calendar = the office as before */
    if (of_calendar_status(&cal)) { if (fresh) { cal.year = 1; cal.quarter = 0; cal.count = 0; cal.full = 0; }      /* a page not started reads Q0: nothing elapsed */ top = OC_H; snprintf(cal_head, sizeof cal_head, "YEAR %d  Q%d  %d/%d%s", cal.year, cal.quarter, cal.count, cal.size, cal.full ? "  FULL" : ""); }
    int rv = of_review_page(); if (rv) working = 0;      /* the reviews page covers the desks */
    unsigned long bg = ofb_sig(); if (rv) bg = 0;      /* sky phase, fade step, ship move; hidden under the reviews page */
    shape = shape * 33 + (unsigned long)ob.mt + (unsigned long)ob.sz;
    int roamers = 0; for (i = 0; i < o.nn; i++) roamers += side[i] == 3;
    unsigned long walk = roamers && ob.roam_s > 0 ? (unsigned long)(time(NULL) / ob.roam_s) : 0;      /* the pets take a step */
    unsigned long h = of_hash(shape, cal_head) * 33 + walk * 40503UL + art + bg * 131071UL + of_review_sig(rv) * 8191UL + (working && !of_terra_on() ? (unsigned long)of_frame() * 7919UL + 1 : 0) + (unsigned long)of_terra_on() * 1000003UL + (unsigned long)of_emoji_on() * 15485863UL + (unsigned long)of_lines_on() * 32452843UL;
    if (of_terra_on()) { OfPose tp = of_terra_pose(of_terra_flag); h = h * 33 + (unsigned long)(tp.pov * 7 + (long)(tp.x * 100) * 131 + (long)(tp.z * 100) * 8191 + (long)tp.yaw * 65537 + (long)tp.pitch * 524287); h = of_hash(h, tp.who); }      /* idle office: the same signature, nothing redrawn */
    { char sd[PL + 16]; snprintf(sd, sizeof sd, "%s/sprites", g_data); mkdir(sd, 0700); }      /* the picture holds the private art: it stays out of the house */
    snprintf(p, sizeof p, "%s/sprites/office.raw", g_data);
    if (h == sig && W == ow && H == oh && access(p, R_OK) == 0) return;
    unsigned char *np = (unsigned char *)realloc(of_px, (size_t)W * H * 4); if (!np) return;
    of_px = np; of_w = W; of_h = H;
    if (shape != shape_sig || lay_W != W || lay_H != H - top) {      /* the wall of windows: the tallest one under which the desks still fit, giving up at most one size */
        const int HL = 13, H2 = H - (roamers ? 176 : HL);      /* the path along the bottom, above the part the footer covers; HL = the help line about the hierarchy lines */
        int jb = 0; for (i = 0; i < o.nn; i++) if (ob.on && !strcmp(o.n[i].style, ob.sign_style)) jb = 1;
        sign = jb ? OFB_SIGN_H : 0; band = 0;
        org_layout(&o, side, W, H2 - top - sign, &L); int u = L.u, fits = L.fits;
        static const int tall[4] = { 0, 80, 64, 48 };      /* 0 = the WINDOW row's height */
        /* the windows are kept (JB 2026-12-29): first as before; then the pets' path gives up its own room (they walk in front of the desks); then the desks may shrink */
        int room = H2;
        for (int pass = 0; pass < 3 && !band && ob.on; pass++) {
            room = pass ? H - (roamers ? 56 : HL) : H2;
            for (i = 0; i < 4; i++) {
                int b = ofb_band(tall[i] && tall[i] < ob.wh ? tall[i] : ob.wh); if (!b) break;
                org_layout(&o, side, W, room - top - sign - b, &L); if (L.fits >= fits && (pass == 2 || L.u * 3 >= u * 2)) { band = b; break; }
            }
        }
        if (!band) org_layout(&o, side, W, H2 - top - sign, &L);
        shape_sig = shape; lay_W = W; lay_H = H - top;
        int down = top + band + sign;      /* laid out under the strip, the wall and the sign, then moved down by them */
        for (i = 0; i < L.ns; i++) L.seg[i].y += down;
        for (i = 0; i < L.nd; i++) L.dot[i].y = (short)(L.dot[i].y + down);
        for (i = 0; i < o.nn; i++) L.box[i].y += down; }      /* the dots frame moves no desk: the layout is kept */
    for (int i2 = 0, seat = 0; i2 < o.nn; i2++) if (side[i2] == 3) {      /* not in the tree: a desk on the bottom row, never off the picture. ROAM seconds 0 = they sit still, side by side (JB 2026-12-29: no overlapping) */
        int bw = L.u * 3 / 2 + 8, bh = 112; for (int k = 0; k < o.nn; k++) if (L.box[k].w > 0 && side[k] != 3) { bw = L.box[k].w; break; }
        int span = W - bw - 8; if (span < 1) span = 1;
        long at = ob.roam_s > 0 ? (long)((walk * (unsigned long)(ob.roam_px > 0 ? ob.roam_px : 24) + (unsigned long)seat * (unsigned long)(bw + 32)) % (unsigned long)(2 * span)) : (long)(W - (roamers * (bw + 32) - 32)) / 2 - 4 + (long)seat * (bw + 32);      /* still: centred (JB), so never near an edge */
        L.box[i2].x = 4 + (int)(at > span ? 2 * span - at : at); L.box[i2].y = H - bh - 52; L.box[i2].w = bw; L.box[i2].h = bh; seat++; }
    if (of_terra_on() && !rv) { memset(&of_cat_box, 0, sizeof of_cat_box); static OlRect at[ORG_MAX]; of_terra_settle(&o, L.box, at, W, H); int pv = of_terra_pose(of_terra_flag).pov; if (!(pv % 5)) ofm_box = at;      /* top-down: clicks hit the figures where they are drawn */
        if (pv == 0 || (pv == 5 && of_emoji_on())) of_terra_2d(&o, at, st); else if (pv == 5) of_terra_draw(&o, at, st); else of_terra_3d(&o, at, st, W, H, shape); }      /* the same desks, from above */
    else {
    for (int y = 0; y < H; y += 48) for (int x = 0; x < W; x += 48) of_rect(x, y, 48, 48, ((x + y) / 48) & 1 ? 0x2a2622 : 0x26221f);     /* floor */
    ofb_wall(top, band);
    for (i = 0; i < L.ns && of_lines_on(); i++) of_rect(L.seg[i].x, L.seg[i].y, L.seg[i].w, L.seg[i].h, OF_LINE);
    for (i = 0; i < L.nd && of_lines_on(); i++) of_rect(L.dot[i].x - 2, L.dot[i].y - 2, 4, 4, OF_LINE);
    for (i = 0; i < o.nn; i++) of_person(&L.box[i], L.u, L.ts, &o.n[i], &st[i], &rl[i], &mc[i], o.n[i].parent < 0);
    if (sign) for (i = 0; i < o.nn; i++) if (!strcmp(o.n[i].style, ob.sign_style)) { ofb_sign(&L.box[i]); break; }
    memset(&of_cat_box, 0, sizeof of_cat_box);
    for (i = 0; i < o.nn && !rv; i++) if (!strcmp(o.n[i].style, "cat")) { of_cat_box = L.box[i]; break; }
    if (rv) of_review_draw(rv, top);
    if (top) of_calendar_draw(&cal, cal_head);
    if (!rv) of_lines_help("MY TERRA", H - 11);
    if (rv) ofm_close();
    }
    char tmp[PL + 96];
    snprintf(tmp, sizeof tmp, "%s/sprites/office.receipt.t", g_data); f = fopen(tmp, "w"); if (!f) return;
    fprintf(f, "frame_w=%d\nframe_h=%d\n", W, H); fclose(f);
    { char rc[PL + 96]; snprintf(rc, sizeof rc, "%s/sprites/office.receipt.txt", g_data); if (rename(tmp, rc)) { unlink(tmp); return; } }
    snprintf(tmp, sizeof tmp, "%s/sprites/office.raw.t", g_data); f = fopen(tmp, "wb"); if (!f) return;
    size_t need = (size_t)W * H * 4, put = fwrite(of_px, 1, need, f);
    if (fclose(f) || put != need || rename(tmp, p)) { unlink(tmp); return; }
    sig = h; ow = W; oh = H;
}
