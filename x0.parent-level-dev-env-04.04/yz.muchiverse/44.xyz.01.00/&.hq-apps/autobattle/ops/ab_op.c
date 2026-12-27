/* ab_op.c - autobattle verbs, one process per call, state = plain files (no shared headers, house std).
 * usage: ab_op <verb> [args...] <pkg_dir> [house_root]      (renderer appends '<pkg>' '<house>' to xhtpm actions)
 *   new terumon <0-9> | new clone <0|1> | tick | click <cell> | move <a> <b>
 * Files in <pkg>/state: game.txt (key=value), cells.txt (cell|type|atk|def|name), ledger.txt, ui.txt (published view),
 * last_action.txt. Cells: equipment 1..8, inventory 21..41 (same numbers the nav/click/drag use - page 4 of the book).
 * Growth = RPG Maker MV expForLevel. Plan: XO/12.Dec/dec-26/0.autobattles-book-plan-and-roadmap-2026-12-26.md */
#define _GNU_SOURCE
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#define MKDIR(p) mkdir(p, 0755)
#endif
#define PB 1024
#define NC 42
static char PKG[PB];
typedef struct { int type, atk, def; char name[40]; } Item;
static Item cells[NC];
static const char *SLOT[8] = {"weapon","shield","helm","armor","gloves","boots","trinket","trinket"};
static const char *TYPE[7] = {"weapon","shield","helm","armor","gloves","boots","trinket"};
static const char *TG[10] = {"\xF0\x9F\x94\xB4","\xF0\x9F\x9F\xA0","\xF0\x9F\x9F\xA1","\xF0\x9F\x9F\xA2","\xF0\x9F\x94\xB5","\xF0\x9F\x9F\xA3","\xF0\x9F\xA9\xB7","\xE2\x9A\xAB","\xE2\x9A\xAA","\xF0\x9F\x9F\xA4"};
/* game state, every field is a key in game.txt */
static long G[24]; static char msg[96] = "Stage 1-1", last[96] = "";
enum { MODE, HERO, LV, EXP, HP, WORLD, STAGE, KILLS, CHESTS, GOLD, SPAWNED, ECD, HCD, WALK, TICKS, HELD, SEED, SIDEHIDE, SCROLL, SPIN, NK };
static const char *KEY[NK] = {"mode","hero","lv","exp","hp","world","stage","kills","chests","gold","spawned","e_cd","h_cd","walk","ticks","held","seed","sidehide","scroll","spin"};
/* up to 3 enemies on the field at once (a queue walking at the hero). kind: 0 walker, 1 spiky (red, spikes, hits harder), 2 flyer (hovers, wings), 3 boss (2x size, stage 10 of each world) */
typedef struct { int alive, hp, max, atk, pos, kind; } En;
static En E[3];
#define NE 3
#define SPAWN_POS 15
static int front(void) { int b = -1; for (int i = 0; i < NE; i++) if (E[i].alive && (b < 0 || E[i].pos < E[b].pos)) b = i; return b; }
static int nalive(void) { int n = 0; for (int i = 0; i < NE; i++) n += E[i].alive; return n; }
static void P(char *o, const char *f) { snprintf(o, PB + 64, "%s/state/%s", PKG, f); }
static void ledger(const char *row) { char p[PB + 64]; P(p, "ledger.txt"); FILE *f = fopen(p, "a"); if (f) { fprintf(f, "%s\n", row); fclose(f); } }
static int expfor(int l) { return (int)floor(25.0 * pow(l - 1, 0.9 + 30 / 250.0) * l * (l + 1) / (6 + pow(l, 2) / 50.0 / 30) + (l - 1) * 20 + 0.5); }
static int bonus(int atk) { int s = 0; for (int i = 1; i <= 8; i++) if (cells[i].name[0]) s += atk ? cells[i].atk : cells[i].def; return s; }
static int maxhp(void) { return 50 + 14 * (int)G[LV] + 3 * bonus(0); }
static int atkv(void) { return 5 + ((int)G[LV] * 5) / 2 + bonus(1); }
static int idx(void) { return ((int)G[WORLD] - 1) * 10 + (int)G[STAGE] - 1; }
static void load(void) {
    char p[PB + 64], l[256]; FILE *f; memset(E, 0, sizeof E);
    P(p, "game.txt"); if ((f = fopen(p, "r"))) { while (fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n")] = 0; char *e = strchr(l, '='); if (!e) continue; *e++ = 0;
        for (int i = 0; i < NK; i++) if (!strcmp(l, KEY[i])) G[i] = atol(e);
        if (!strcmp(l, "msg")) snprintf(msg, sizeof msg, "%s", e); if (!strcmp(l, "last")) snprintf(last, sizeof last, "%s", e);
        if (l[0] == 'e' && l[1] == 'n' && l[2] >= '0' && l[2] < '0' + NE) { En *q = &E[l[2] - '0']; sscanf(e, "%d,%d,%d,%d,%d,%d", &q->alive, &q->hp, &q->max, &q->atk, &q->pos, &q->kind); } } fclose(f); }
    memset(cells, 0, sizeof cells);
    P(p, "cells.txt"); if ((f = fopen(p, "r"))) { while (fgets(l, sizeof l, f)) { int c, t, a, d; char n[40];
        if (sscanf(l, "%d|%d|%d|%d|%39[^\r\n]", &c, &t, &a, &d, n) == 5 && c > 0 && c < NC) { cells[c].type = t; cells[c].atk = a; cells[c].def = d; snprintf(cells[c].name, 40, "%s", n); } } fclose(f); }
}
static void save(void) {
    char p[PB + 64], t[PB + 80]; FILE *f; MKDIR(PKG); P(p, ""); { char d[PB + 64]; snprintf(d, sizeof d, "%s/state", PKG); MKDIR(d); }
    P(p, "game.txt"); snprintf(t, sizeof t, "%s.tmp", p); f = fopen(t, "w"); if (!f) return;
    for (int i = 0; i < NK; i++) fprintf(f, "%s=%ld\n", KEY[i], G[i]); fprintf(f, "msg=%s\nlast=%s\n", msg, last);
    for (int i = 0; i < NE; i++) fprintf(f, "en%d=%d,%d,%d,%d,%d,%d\n", i, E[i].alive, E[i].hp, E[i].max, E[i].atk, E[i].pos, E[i].kind);
    fclose(f); remove(p); rename(t, p);
    P(p, "cells.txt"); f = fopen(p, "w"); if (f) { for (int c = 1; c < NC; c++) if (cells[c].name[0]) fprintf(f, "%d|%d|%d|%d|%s\n", c, cells[c].type, cells[c].atk, cells[c].def, cells[c].name); fclose(f); }
}
/* compose: the strip as ONE raw RGBA frame (what <canvas sprite="${canvas_raw}"/> blits). 24 cells x 40 px, 120 px tall.
 * World backdrop is a placeholder gradient + hills (real parallax art comes from art_catalog.pdl); sprites are sprites/<name>.csv (32x32). */
#define FW 320
#define FH 112
#define SPX 32
#define CELLPX 20
#define FEET (FH - 30)   /* the line the hero and enemies stand on; below it: 10 px of grass drawn in FRONT of their feet, then 20 px of brown 8-bit dirt */
static unsigned char FR[FW * FH * 4];
static const unsigned SKY[2][7][2] = {  /* terumon worlds: top,bottom */
  {{0x6fb7ee,0xcfe9c0},{0xe9c98a,0xf6e7b8},{0x2f5d3a,0x7fae6a},{0xbfd8ee,0xf0f6fb},{0x4a2a24,0xb5532e},{0x5a5a6e,0x9a9aa8},{0x120a2a,0x4a2a7a}},
  {{0xc9724a,0xf0b27a},{0xb85a3a,0xe39a6a},{0xbfc9d4,0xeef2f6},{0x2a2e38,0x555b6a},{0x6a4a58,0xc99a8a},{0x3a4a7a,0x9ab0e0},{0x5a1a2a,0xc0603a}}};
static void px(int x, int y, unsigned c, int a) {
    if (x < 0 || y < 0 || x >= FW || y >= FH) return; unsigned char *p = FR + 4 * (y * FW + x);
    if (!p[3]) { p[0] = (c >> 16) & 255; p[1] = (c >> 8) & 255; p[2] = c & 255; p[3] = (unsigned char)a; return; }
    p[0] = (unsigned char)((p[0] * (255 - a) + ((c >> 16) & 255) * a) / 255); p[1] = (unsigned char)((p[1] * (255 - a) + ((c >> 8) & 255) * a) / 255);
    p[2] = (unsigned char)((p[2] * (255 - a) + (c & 255) * a) / 255); p[3] = 255;
}
/* blitv: a 32x32 sprite with optional variants (owner 2026-12-26: enemies "may have more red or spikes", flying ones, bosses).
 * scale 1|2 (boss = 2), red = push toward red, spikes = a row of red spikes along the sprite's top outline, wings = flapping wings. Bottom-aligned on the ground. */
static void blitv(const char *name, int xpx, int dy, int flip, int scale, int red, int spikes, int wings) {
    char p[PB + 96], l[128]; snprintf(p, sizeof p, "%s/sprites/%s.csv", PKG, name); FILE *f = fopen(p, "r"); if (!f) return;
    static unsigned char S[32 * 32 * 4]; int n = 0, r, g, b, a; while (fgets(l, sizeof l, f) && n < 1024) if (sscanf(l, "%d,%d,%d,%d", &r, &g, &b, &a) == 4) { S[n * 4] = (unsigned char)r; S[n * 4 + 1] = (unsigned char)g; S[n * 4 + 2] = (unsigned char)b; S[n * 4 + 3] = (unsigned char)a; n++; }
    fclose(f); if (n < 1024) return;
    int top[32 * 2], y0 = FEET - SPX * scale + dy; for (int i = 0; i < 32 * 2; i++) top[i] = 9999;
    for (int y = 0; y < SPX; y++) for (int x = 0; x < SPX; x++) { int sx = flip ? SPX - 1 - x : x; unsigned char *s = S + 4 * (y * 32 + sx); if (!s[3]) continue;
        int cr = s[0], cg = s[1], cb = s[2]; if (red) { cr = cr + 90 > 255 ? 255 : cr + 90; cg = cg * 6 / 10; cb = cb * 6 / 10; }
        unsigned col = ((unsigned)cr << 16) | ((unsigned)cg << 8) | (unsigned)cb;
        for (int qy = 0; qy < scale; qy++) for (int qx = 0; qx < scale; qx++) { int X = xpx + x * scale + qx, Y = y0 + y * scale + qy; px(X, Y, col, s[3]); if (X - xpx >= 0 && X - xpx < 64 && Y < top[X - xpx]) top[X - xpx] = Y; } }
    if (spikes) for (int cx = 3; cx < SPX * scale - 3; cx += 6 * scale / 2 + 2) { if (top[cx] == 9999) continue;
        for (int k = 0; k < 4 * scale; k++) { int w = (4 * scale - k) / 2; for (int q = -w; q <= w; q++) px(xpx + cx + q, top[cx] - 1 - k, k > 2 * scale ? 0xff9a9a : 0xd01818, 255); } }
    if (wings) { int fl = (int)(G[TICKS] % 2), cy = y0 + 12; for (int side = 0; side < 2; side++) for (int y = 0; y < 5 + fl * 3; y++) for (int x = 0; x < 9; x++) { if (x * x * 5 + (y - 2) * (y - 2) * 6 > 100) continue;
        px(side ? xpx + SPX + x - 2 : xpx - 7 + (8 - x), cy - y - fl * 3, 0xf4fbff, 200); } }
}
static void blitx(const char *name, int xpx, int dy, int flip) { blitv(name, xpx, dy, flip, 1, 0, 0, 0); }
static void blit(const char *n, int cell, int flip) { blitx(n, cell * CELLPX, 0, flip); }
static void bary(int xpx, int ytop, int w, int v, int m, unsigned col) { int fw = w * (v < 0 ? 0 : v) / (m ? m : 1); for (int y = 0; y < 3; y++) for (int x = 0; x < w; x++) px(xpx + x, ytop + y, x < fw ? col : 0x333333, 255); }
static void barx(int xpx, int v, int m, unsigned col) { bary(xpx + 5, FEET - SPX - 5, 30, v, m, col); }
/* chest counter, top-left of the strip like the references ("5/5"): a small chest + digits (3x5 font, 2x) */
/* animated magic (owner 2026-12-26: "they will fight with animated magic, depending on their element colour").
 * Terumon i casts in its own colour; clone fires cyan plasma; enemies answer with a dark violet bolt. Pure function of the sim phase
 * (h_cd / e_cd / ticks): no state of its own, so replaying the ledger redraws the same fight. */
static const unsigned ELEM[10] = {0xe04040,0xf08a2a,0xf2d43a,0x4cc252,0x3f7be0,0x9050d8,0xf27ab8,0x7a6ad0,0xdfe8ff,0xb08050};
static int gx_hero, gx_enemy, g_fight;
static void glow(int cx, int cy, int r, unsigned col) {
    for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) { int d2 = x * x + y * y; if (d2 > r * r) continue;
        int a = 255 * (r * r - d2) / (r * r); px(cx + x, cy + y, d2 * 3 < r * r ? 0xffffff : col, a < 70 ? 70 : a); }
}
static void burst(int cx, int cy, int t, unsigned col) {            /* t 0..3: ring grows, spokes fly out */
    int rr = 4 + t * 4; for (int k = 0; k < 14; k++) { double an = k * 3.14159 * 2 / 14; px(cx + (int)(cos(an) * rr), cy + (int)(sin(an) * rr), col, 255); px(cx + (int)(cos(an) * (rr - 2)), cy + (int)(sin(an) * (rr - 2)), 0xffffff, 200); }
}
static void magic(void) {
    if (!g_fight) return;
    unsigned col = G[MODE] ? 0x40e0ff : ELEM[G[HERO] % 10];
    int cy = FEET - SPX / 2, hx = gx_hero + 4, ex = gx_enemy + SPX - 4;
    int hc = (int)G[HCD];                                              /* 0 = just fired, 1..2 = in flight */
    double t = (hc + 0.5) / 3.0; int ox = (int)(hx + (ex - hx) * t), oy = cy + (int)(3 * sin(G[TICKS] * 1.7));
    for (int i = 3; i >= 1; i--) glow(ox + i * (G[MODE] ? 5 : 4), cy + (int)(3 * sin(G[TICKS] * 1.7 + i)), 4 - i / 2, col);   /* trail behind the orb (toward the hero) */
    glow(ox, oy, G[MODE] ? 4 : 6, col);
    if (hc == 0) burst(ex - 8, cy, 1 + (int)(G[TICKS] % 3), col);      /* impact on the enemy the tick it was hit */
    int ec = (int)G[ECD];                                              /* enemy answers: dark bolt toward the hero */
    if (ec >= 1) { double u = ec / 4.0; glow((int)(ex - 6 - (ex - hx - 12) * u), cy + 4, 3, 0x8a40c8); }
    if (ec == 0) burst(hx + 6, cy, 1 + (int)(G[TICKS] % 2), 0xff6060);
}
static const unsigned short DIG[11] = {0x7B6F,0x2C97,0x73E7,0x73CF,0x5BC9,0x79CF,0x79EF,0x7249,0x7BEF,0x7BCF,0x12A4}; /* 0-9 and '/' ; 15 bits, rows of 3 */
static void dig(int x, int y, int d) { for (int r = 0; r < 5; r++) for (int c = 0; c < 3; c++) if (DIG[d] >> (14 - (r * 3 + c)) & 1) for (int sy = 0; sy < 2; sy++) for (int sx = 0; sx < 2; sx++) px(x + c * 2 + sx, y + r * 2 + sy, 0xffffff, 255); }
static void chestbar(void) {
    int x0 = 8, y0 = 8;
    for (int y = 0; y < 16; y++) for (int x = 0; x < 22; x++) { unsigned c = (y < 6) ? 0x7a4a1e : 0x9a6428; if (y == 0 || y == 15 || x == 0 || x == 21) c = 0x2a160a; if (x == 10 || x == 11) c = 0xf0c040; if (y == 6) c = 0x2a160a; px(x0 + x, y0 + y, c, 255); }
    for (int y = 4; y < 10; y++) for (int x = 9; x < 13; x++) px(x0 + x, y0 + y, 0xf0c040, 255);
    int n = (int)G[CHESTS], m = 5, xx = x0 + 26;
    for (int sh = 0; sh < 2; sh++) { (void)sh; }
    px(0, 0, 0, 0); dig(xx, y0 + 3, n % 10); dig(xx + 8, y0 + 3, 10); dig(xx + 16, y0 + 3, m % 10);
}
/* biomes (owner 2026-12-26: different backgrounds per world). {far hills, near hills, ground}; index [mode][world-1]. Placeholder art until the
 * parallax bands in art_catalog.pdl are drawn: terumon = meadow dunes forest peaks ash ruins void, clone = pad plains lab tunnels highway dome bigtop */
static const unsigned BIO[2][7][3] = {
  {{0x4f8f5a,0x3f7a4a,0x35502f},{0xd9b36a,0xc29a52,0x8a6a30},{0x2f6a3a,0x1f5530,0x17381f},{0xe8f0f8,0xc5d4e6,0x8a9bb0},{0x6a3a30,0x4a2620,0x2a1612},{0x7a7a86,0x5e5e6a,0x3a3a44},{0x4a2a7a,0x36205c,0x1c1038}},
  {{0xc9724a,0xa85a38,0x6a3820},{0xb85a3a,0x984a2e,0x5a2a18},{0xcfd6de,0xa9b4c0,0x6a7480},{0x4a505c,0x353a44,0x20242c},{0x8a6a58,0x6a4e40,0x3a2c26},{0x5a7ab0,0x42609a,0x26385e},{0x8a2a3a,0x6a1e2c,0x401220}}};
/* ---- layered backdrop (owner 2026-12-26: the reference-game trick). Everything is an ILLUSION of the hero walking forward: the hero never moves; the world scrolls toward him.
 *   far  : big hills / peaks / buildings / planets (late worlds are space)   - NEVER moves
 *   mid  : smaller trees / rocks / poles                                    - scrolls at HALF speed
 *   fore : big trees on the standing line, enemies ride with them          - full speed (G[SCROLL], +1 cell per sim step the front enemy advances)
 *   grass: the lowest strip, drawn after the sprites (in front of their feet), full speed */
static unsigned shade(unsigned c, int pct) { unsigned o = 0; for (int s = 16; s >= 0; s -= 8) { int v = (int)((c >> s) & 255) * pct / 100; if (v > 255) v = 255; o |= (unsigned)v << s; } return o; }
static void rectpx(int x0, int y0, int w, int h, unsigned c) { for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) px(x0 + x, y0 + y, c, 255); }
static void disc(int cx, int cy, int r, unsigned c) { for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) if (x * x + y * y <= r * r) px(cx + x, cy + y, c, 255); }
static unsigned hsh(unsigned v) { v ^= v >> 13; v *= 0x5bd1e995u; v ^= v >> 15; v *= 0x27d4eb2du; v ^= v >> 13; return v; }
static void hills(unsigned c, int base, int amp, double fq, double ph) { for (int x = 0; x < FW; x++) { int h = base + (int)(amp * sin(x * fq + ph)); for (int y = FEET - h; y < FEET; y++) px(x, y, c, 255); } }
static void peaks(unsigned c, int wmin, int hmax, unsigned seed, int snow) {
    for (int x0 = -10, i = 0; x0 < FW; i++) { int w = wmin + (int)(hsh(seed + i) % 30), h = hmax / 2 + (int)(hsh(seed * 3 + i) % (hmax / 2 + 1));
        for (int x = 0; x < w; x++) { int hh = (x < w / 2 ? x : w - 1 - x) * 2 * h / w; for (int y = FEET - hh; y < FEET; y++) px(x0 + x, y, (snow && FEET - y > hh - hh / 4 - 2 && hh > 14) ? 0xf4f8ff : c, 255); }
        x0 += w * 2 / 3; } }
static void blocks(unsigned c, int wmin, int hmin, int hvar, unsigned seed, int lit) {
    for (int x0 = 0, i = 0; x0 < FW; i++) { int w = wmin + (int)(hsh(seed + i) % 12), h = hmin + (int)(hsh(seed * 5 + i) % (unsigned)hvar);
        rectpx(x0, FEET - h, w, h, c);
        if (lit) for (int y = FEET - h + 3; y < FEET - 3; y += 4) for (int x = x0 + 2; x < x0 + w - 2; x += 4) if (hsh((unsigned)(x * 31 + y * 17 + i)) & 1) px(x, y, shade(c, 150), 255);
        x0 += w + (int)(hsh(seed * 7 + i) % 4); } }
static void stars(unsigned seed, unsigned c) { for (int i = 0; i < 40; i++) { int x = (int)(hsh(seed + i) % FW), y = (int)(hsh(seed * 9 + i) % (FEET - 20)); px(x, y, c, 255); } }
static void far_layer(int m, int wi) {
    const unsigned *B = BIO[m][wi]; unsigned fc = B[0], nc = B[1]; int k = m * 7 + wi;
    switch (k) {
    case 0: hills(fc, 30, 11, 0.011, 0); hills(nc, 18, 7, 0.03, 1.3); break;                                   /* meadow */
    case 1: hills(fc, 30, 10, 0.008, 0.5); hills(nc, 18, 6, 0.02, 2); break;                                   /* dunes */
    case 2: hills(fc, 34, 9, 0.013, 1); hills(nc, 20, 7, 0.025, 0.2); break;                                   /* forest */
    case 3: peaks(fc, 40, 56, 3, 1); hills(nc, 14, 5, 0.02, 0); break;                                         /* snow peaks */
    case 4: peaks(fc, 50, 60, 5, 0); hills(nc, 12, 5, 0.03, 1); break;                                         /* ash volcano */
    case 5: blocks(fc, 5, 24, 26, 11, 0); hills(nc, 12, 5, 0.02, 0); break;                                    /* ruins: broken columns */
    case 6: stars(7, 0xdfe0ff); disc(70, 28, 20, shade(fc, 160)); disc(76, 24, 20, shade(fc, 120)); disc(250, 24, 11, shade(nc, 170)); hills(nc, 10, 4, 0.02, 0); break;  /* void: planets */
    case 7: blocks(fc, 8, 20, 26, 21, 0); hills(nc, 14, 5, 0.03, 0); break;                                   /* clone: pad gantries */
    case 8: stars(3, 0xffe8d0); disc(250, 28, 15, 0xcfa88a); hills(fc, 26, 9, 0.01, 0); hills(nc, 15, 6, 0.025, 1); break;  /* plains + moon */
    case 9: blocks(fc, 14, 26, 30, 31, 1); hills(nc, 10, 4, 0.03, 0); break;                                   /* lab */
    case 10: peaks(fc, 36, 50, 41, 0); hills(nc, 12, 5, 0.03, 0); break;                                       /* tunnels */
    case 11: blocks(fc, 10, 24, 36, 51, 1); hills(nc, 8, 3, 0.04, 0); break;                                   /* highway skyline */
    case 12: stars(5, 0xcfe0ff); disc(60, 26, 13, 0x6aa0e0); disc(210, FEET, 46, shade(fc, 130)); blocks(nc, 8, 8, 14, 61, 1); break;   /* dome + planet */
    default: peaks(0xc03a4a, 60, 52, 71, 0); hills(nc, 10, 4, 0.03, 0); break;                                  /* bigtop tents */
    } }
static const unsigned TREEC[2][7] = {{0x2f7a3a,0x5a9a3a,0x1f5a2a,0xdfe8f0,0x4a3a36,0x8a8a96,0x9a6af0},{0x8a4a2a,0x7a4a34,0xaab6c4,0x5a606c,0x7a7e8a,0x6a8ad0,0xc03a4a}};
static void tree(int x, int base, int sp, int m, int wi, unsigned c) {                 /* sp = size percent, base = y of the foot */
    int h = 30 * sp / 100, w = 5 * sp / 100 + 1;
    if (m) { if (wi % 2) { rectpx(x, base - h, 2, h, shade(c, 80)); disc(x + 1, base - h, 3 * sp / 100 + 1, 0xffe27a); } else { for (int y = -h / 3; y <= 0; y++) for (int xx = -h / 2; xx <= h / 2; xx++) if (xx * xx * 4 * h * h / (h * h) + y * y * 9 <= h * h / 4 * 4) px(x + xx, base + y, shade(c, 100 - (y < -h / 6 ? 0 : 20)), 255); } return; }
    switch (wi) {
    case 1: rectpx(x, base - h, w, h, c); rectpx(x - w * 2, base - h * 2 / 3, w * 2, w, c); rectpx(x - w * 2, base - h * 2 / 3 - h / 4, w, h / 4, c); rectpx(x + w, base - h / 2, w * 2, w, c); rectpx(x + w * 2, base - h / 2 - h / 4, w, h / 4, c); break;
    case 3: rectpx(x + w / 2, base - 4, w, 4, 0x5a3a1e); for (int r = 0; r < h; r++) { int hw = r * (w + 3) / h + 1; rectpx(x + w / 2 - hw + w / 2, base - 4 - h + r, hw * 2, 1, r > h / 3 ? shade(c, 85) : c); } break;
    case 4: rectpx(x, base - h, w, h, c); rectpx(x - w * 2, base - h + 4, w * 2, 2, c); rectpx(x + w, base - h * 2 / 3, w * 2, 2, c); break;
    case 5: rectpx(x, base - h * 3 / 4, w + 2, h * 3 / 4, c); for (int i = 0; i < w + 2; i++) rectpx(x + i, base - h * 3 / 4 - (i % 3), 1, i % 3 + 1, c); break;
    case 6: for (int y = 0; y < h; y++) { int hw = (y < h / 2 ? y : h - y) * (w + 2) / h + 1; rectpx(x + w / 2 - hw / 2, base - h + y, hw, 1, y < h / 2 ? c : shade(c, 70)); } break;
    default: rectpx(x + w / 2, base - h * 2 / 3, w, h * 2 / 3, 0x5a3a1e); for (int y = -h / 3; y <= h / 3; y++) for (int xx = -h / 3 - 2; xx <= h / 3 + 2; xx++) if (xx * xx * 9 / ((h / 3 + 2) * (h / 3 + 2)) + y * y * 9 / (h * h / 9 + 1) <= 9) px(x + w / 2 + xx, base - h * 2 / 3 - h / 5 + y, (y < 0 ? c : shade(c, 82)), 255); } }
static void layer_trees(int m, int wi, long sc, int period, const int *offs, int n, const int *sizes, int base, unsigned col) {
    int x0 = (int)(sc % period);
    for (int x = x0 - period; x < FW + 40; x += period) for (int i = 0; i < n; i++) tree(x + offs[i], base, sizes[i], m, wi + (int)((hsh((unsigned)(x + offs[i])) & 0) ), col);
}
static void portal_spin(void) {              /* smaller than the old 32px sprite, always on screen, always turning */
    int cx = 14, cy = FEET - 13, r = 12; double ph = G[SPIN] * 0.55;
    for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) { int d2 = x * x + y * y; if (d2 > r * r) continue; double rr = sqrt((double)d2), a = atan2((double)y, (double)x);
        double v = sin(a * 3 + rr * 0.6 - ph); unsigned c = v > 0.35 ? 0xa8d8ff : v > -0.25 ? 0x3f7be0 : 0x1a2f6a; if (rr < 2.5) c = 0xffffff;
        px(cx + x, cy + y, c, rr > r - 1.5 ? 170 : 255); } }
static void grass_front(int m, int wi, long sc) {                                    /* lowest strip: in front of everyone's feet, full speed */
    const unsigned *B = BIO[m][wi]; unsigned g = B[2];
    for (int y = FEET; y < FEET + 10; y++) for (int x = 0; x < FW; x++) px(x, y, shade(g, 100 + (y - FEET) * 3), 255);
    for (int y = FEET + 10; y < FH; y++) { int r = y - FEET - 10; for (int x = 0; x < FW; x++) {                       /* brown 8-bit dirt: brick rows that slide with the world */
        int wx = x - (int)(sc % 24) + 240, brick = ((wx + (r / 6 % 2) * 12) % 24 == 0) || (r % 6 == 5);
        unsigned c = brick ? 0x5a3a1c : (hsh((unsigned)(wx * 7 + r * 131)) % 11 == 0 ? 0xa06a34 : 0x84552a); if (r == 0) c = 0x3f2a14; px(x, y, c, 255); } }
    for (int x0 = -(int)(sc % 28) - 28; x0 < FW + 28; x0 += 28) { static const int off[3] = {3, 12, 21}, ht[3] = {5, 8, 6};
        for (int i = 0; i < 3; i++) for (int k = 0; k < ht[i]; k++) { int xx = x0 + off[i] + (k > 3 ? 1 : 0); px(xx, FEET + 4 - k, shade(g, 150 + k * 8), 255); px(xx + 1, FEET + 5 - k, shade(g, 125), 255); } }
}
static void compose(void) {
    int wi = (int)((G[WORLD] - 1) % 7); const unsigned *sk = SKY[G[MODE] ? 1 : 0][wi];
    for (int y = 0; y < FH; y++) for (int x = 0; x < FW; x++) { unsigned c0 = sk[0], c1 = sk[1]; int t = y * 255 / FH, ch = 0; unsigned c = 0;
        for (ch = 0; ch < 3; ch++) { int s = 16 - 8 * ch; int a = (c0 >> s) & 255, b = (c1 >> s) & 255; c |= (unsigned)((a * (255 - t) + b * t) / 255) << s; }
        unsigned char *p = FR + 4 * (y * FW + x); p[0] = (c >> 16) & 255; p[1] = (c >> 8) & 255; p[2] = c & 255; p[3] = 255; }
    for (int i = 0; i < FW * FH; i++) FR[4 * i + 3] = 0;   /* sky = transparent: the owner's desktop shows through (window shaped from the canvas alpha) */
    { int m = G[MODE] ? 1 : 0; long sc = G[SCROLL];
      far_layer(m, wi);
      static const int moff[3] = {20, 75, 135}, msz[3] = {55, 40, 50}, foff[3] = {40, 120, 205}, fsz[3] = {120, 90, 140};
      layer_trees(m, wi, sc / 2, 180, moff, 3, msz, FEET - 3, shade(TREEC[m][wi], 70));
      layer_trees(m, wi, sc, 260, foff, 3, fsz, FEET, TREEC[m][wi]); }
    portal_spin();
    char hs[8]; if (G[MODE]) snprintf(hs, sizeof hs, "%s", G[HERO] ? "cf" : "cm"); else snprintf(hs, sizeof hs, "t%ld", G[HERO] % 10);
    /* Layout like the reference games (DPS capture): portal far LEFT, enemies spawn out of it and walk RIGHT, the hero stands on the RIGHT facing left.
     * Sim coordinates are unchanged (hero cell 3, enemy from cell 23); only the picture is mirrored: render cell = 23 - sim cell. Both close the gap and lunge. */
    { int range = G[MODE] ? 8 : 2, fr = front(), fight = fr >= 0 && (E[fr].pos - 3 <= range), lun = G[MODE] ? 5 : 12;
      int hx = 12 * CELLPX - (fr >= 0 ? (fight ? 8 + (G[HCD] == 0 ? lun : 0) : 6) : (int)(G[TICKS] % 6)), hy = fight ? 0 : -(int)(G[TICKS] % 2) * 2;
      gx_hero = hx; g_fight = fight;
      blitx(hs, hx, hy, 1); barx(hx, (int)G[HP], maxhp(), 0x40d060);
      for (int i = NE - 1; i >= 0; i--) { if (!E[i].alive) continue; int k = E[i].kind, sc = k == 3 ? 2 : 1, isf = (i == fr);
        int ex = (15 - E[i].pos) * CELLPX + (isf && fight ? 8 + (G[ECD] == 0 ? 10 : 0) : 4 + (int)((G[TICKS] + i) % 2) * 6) - (sc - 1) * SPX;
        int dy = k == 2 ? -14 - (int)((G[TICKS] + i) % 3) * 2 : 0;
        blitv(G[MODE] ? "clown" : "bug", ex, dy, 0, sc, k == 1 || k == 3, k == 1, k == 2);
        bary(ex + 5 * sc, FEET - SPX * sc - 5 + dy, 30 * sc, E[i].hp, E[i].max, 0xe04040);
        if (isf) gx_enemy = ex + (sc - 1) * SPX; } }
    grass_front(G[MODE] ? 1 : 0, wi, G[SCROLL]);
    magic();
    chestbar();
    char d[PB + 64], p[PB + 96]; snprintf(d, sizeof d, "%s/state/out", PKG); MKDIR(d);
    snprintf(p, sizeof p, "%s/strip.raw", d); FILE *f = fopen(p, "wb"); if (f) { fwrite(FR, 1, sizeof FR, f); fclose(f); }
    snprintf(p, sizeof p, "%s/strip.receipt.txt", d); f = fopen(p, "w"); if (f) { fprintf(f, "frame_w=%d\nframe_h=%d\n", FW, FH); fclose(f); }
}
static void publish(void) {
    static const char *ET[3] = {"\xF0\x9F\x90\x9B","\xF0\x9F\xA6\x82","\xF0\x9F\x90\xBA"}, *EC[3] = {"\xF0\x9F\xA4\xA1","\xF0\x9F\xA4\xA1","\xF0\x9F\x9A\x97"};
    const char *hero = G[MODE] ? (G[HERO] ? "\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x9A\x80" : "\xF0\x9F\xA7\x91\xE2\x80\x8D\xF0\x9F\x9A\x80") : TG[G[HERO] % 10];
    compose(); char strip[512] = ""; size_t n = 0;
    for (int c = 0; c < 16; c++) { const char *s = G[MODE] ? "\xE2\x96\x91" : "\xC2\xB7";
        if (c == 0) s = "\xF0\x9F\x8C\x80"; else if (c == 3) s = hero; else for (int i = 0; i < NE; i++) if (E[i].alive && c == E[i].pos) s = (G[MODE] ? EC : ET)[E[i].kind % 3];
        n += (size_t)snprintf(strip + n, sizeof strip - n, "%s", s); }
    char p[PB + 64], t[PB + 80]; P(p, "ui.txt"); snprintf(t, sizeof t, "%s.tmp", p); FILE *f = fopen(t, "w"); if (!f) return;
    fprintf(f, "strip=%s\nstage=%ld-%ld\nlevel=Lv.%ld\nhp=%ld/%d\nexp=%ld/%d\nkills=%ld/%d\nchests=%ld/5\ngold=%ld\nmsg=%s\nlast=%s\nheld=%ld\n",
            strip, G[WORLD], G[STAGE], G[LV], G[HP], maxhp(), G[EXP], expfor((int)G[LV] + 1), G[KILLS], G[STAGE] == 10 ? 1 : 4, G[CHESTS], G[GOLD], msg, last, G[HELD]);
    fprintf(f, "canvas_raw=%s/state/out/strip.raw\n", PKG);
    fprintf(f, "hp_now=%ld\nxp_now=%ld\nxp_left=%d\n", G[HP], G[EXP], expfor((int)G[LV] + 1) - (int)G[EXP]);
    fprintf(f, "side_cls=%s\nwin_cls=%s\nside_full=%s\nside_btn=%s\nside_line=%s %s Lv%ld HP%ld/%d\n", G[SIDEHIDE] ? "side-min" : "", G[SIDEHIDE] ? "ab-narrow" : "", G[SIDEHIDE] ? "" : "1", G[SIDEHIDE] ? ">" : "<", "", "", G[LV], G[HP], maxhp());
    { static const char *PN[12] = {"red","org","yel","grn","blu","pur","pnk","blk","wht","brn","c-M","c-F"};   /* footer picks (rpg-edit style): 10 Terumon + 2 clones; the footer pager (+/-) scrolls the overflow */
      fprintf(f, "n_pick=12\n");
      for (int i = 0; i < 12; i++) { int clone = i >= 10, idx = clone ? i - 10 : i, on = (G[MODE] != 0) == clone && G[HERO] == idx;
        fprintf(f, "pick_%d_label=%s\npick_%d_sprite=%s/icons/p%d\npick_%d_kind=%s\npick_%d_idx=%d\npick_%d_cls=%s\n", i, PN[i], i, PKG, i, i, clone ? "clone" : "terumon", i, idx, i, on ? "active nav-selected" : ""); } }
    for (int c = 1; c < NC; c++) fprintf(f, "cell_%d=%s\n", c, cells[c].name[0] ? cells[c].name : "-");
    fclose(f); remove(p); rename(t, p);
}
/* entities: hero/enemy/portal are transparent desktop entities (khtpm_entity <pkg>). Moved by writing their
 * desktop_pos.txt (REFERENCE px) and appending to desktop_pos_changed.txt (the entity polls that marker's SIZE). */
static void entpos(const char *name, int x, int y) {
    char d[PB + 96], p[PB + 128], old[64] = "", now[64]; snprintf(d, sizeof d, "%s/entities/%s", PKG, name);
    snprintf(p, sizeof p, "%s/desktop_pos.txt", d); snprintf(now, sizeof now, "x=%d\ny=%d\nz=0\n", x, y);
    FILE *f = fopen(p, "r"); if (f) { size_t n = fread(old, 1, sizeof old - 1, f); old[n] = 0; fclose(f); } else { snprintf(p, sizeof p, "%s/meta.pdl", d); f = fopen(p, "r"); if (!f) return; fclose(f); snprintf(p, sizeof p, "%s/desktop_pos.txt", d); }
    if (!strcmp(old, now)) return;
    f = fopen(p, "w"); if (!f) return; fputs(now, f); fclose(f);
    snprintf(p, sizeof p, "%s/desktop_pos_changed.txt", d); f = fopen(p, "a"); if (f) { fputs("1\n", f); fclose(f); }
}
static void setglyph(const char *name, const char *g) {
    char p[PB + 128]; snprintf(p, sizeof p, "%s/entities/%s/glyph.txt", PKG, name); FILE *f = fopen(p, "w"); if (!f) return; fprintf(f, "%s\n", g); fclose(f);
    snprintf(p, sizeof p, "%s/entities/%s/sprite_changed.txt", PKG, name); f = fopen(p, "a"); if (f) { fputs("1\n", f); fclose(f); }
}
#define STRIP_X0 950
#define STRIP_STEP 56
#define STRIP_Y 1500
static void entities(void) {
    entpos("portal", STRIP_X0, STRIP_Y); entpos("hero", STRIP_X0 + 3 * STRIP_STEP, STRIP_Y);
    if (front() >= 0) entpos("enemy", STRIP_X0 + E[front()].pos * STRIP_STEP, STRIP_Y); else entpos("enemy", STRIP_X0 + 23 * STRIP_STEP, STRIP_Y + 400);
}
/* sprites: khtpm_entity draws <pkg>/sprite.csv (emoji_gen_atlas -> emoji_xtract) or, without it, a plain coloured square.
 * We pre-generate the cast into <pkg>/sprites/*.csv and copy the right one in, then bump sprite_changed.txt (live reload). */
static void setsprite(const char *ent, const char *sp) {
    char a[PB + 128], b[PB + 128], buf[4096]; size_t n; snprintf(a, sizeof a, "%s/sprites/%s.csv", PKG, sp); snprintf(b, sizeof b, "%s/entities/%s/sprite.csv", PKG, ent);
    FILE *in = fopen(a, "rb"); if (!in) return; FILE *out = fopen(b, "wb"); if (!out) { fclose(in); return; }
    while ((n = fread(buf, 1, sizeof buf, in)) > 0) fwrite(buf, 1, n, out); fclose(in); fclose(out);
    snprintf(b, sizeof b, "%s/entities/%s/sprite_changed.txt", PKG, ent); out = fopen(b, "a"); if (out) { fputs("1\n", out); fclose(out); }
}
static void setsprites(int mode) {
    char s[8]; snprintf(s, sizeof s, mode ? (G[HERO] ? "cf" : "cm") : "t%ld", G[HERO] % 10);
    setsprite("hero", s); setsprite("enemy", mode ? "clown" : "bug"); setsprite("portal", "portal");
}
static int fits(int cell, const Item *it) { return cell > 8 || it->type == (cell - 1 >= 6 ? 6 : cell - 1); }
static int valid(int c) { return (c >= 1 && c <= 8) || (c >= 21 && c <= 41); }
static int move(int a, int b, char *w) {
    if (!valid(a) || !valid(b)) { strcpy(w, "REFUSED no such cell"); return 1; }
    Item *A = &cells[a], *B = &cells[b];
    if (a == b) { strcpy(w, "REFUSED same cell"); return 1; }
    if (!A->name[0]) { sprintf(w, "REFUSED cell %d is empty", a); return 1; }
    if (!fits(b, A)) { sprintf(w, "REFUSED slot %s does not take type %s", b <= 8 ? SLOT[b - 1] : "inv", TYPE[A->type]); return 1; }
    if (B->name[0] && !fits(a, B)) { sprintf(w, "REFUSED swap: slot %d does not take %s", a, B->name); return 1; }
    Item t = *A; *A = *B; *B = t; char r[160];
    snprintf(r, sizeof r, "%s | from=%d | to=%d | item=%s", (a > 8 && b <= 8) ? "EQUIP" : (a <= 8 && b > 8) ? "UNEQUIP" : "MOVE", a, b, cells[b].name); ledger(r);
    if (G[HP] > maxhp()) G[HP] = maxhp(); sprintf(w, "ok %s", r); return 0;
}
static void drop(void) {
    for (int c = 21; c <= 41; c++) if (!cells[c].name[0]) { int ty = rand() % 7, p = 1 + idx() / 3 + rand() % 3;
        cells[c].type = ty; cells[c].atk = ty == 0 ? p * 2 : 0; cells[c].def = ty == 0 ? 0 : p; snprintf(cells[c].name, 40, "%s+%d", TYPE[ty], p);
        char r[96]; snprintf(r, sizeof r, "DROP | item=%s | cell=%d", cells[c].name, c); ledger(r);
        snprintf(last, sizeof last, "Obtained %s", cells[c].name); if (G[CHESTS] < 5) G[CHESTS]++; return; }
}
/* stagger (owner 2026-12-26: "multi enemies are for later levels, stagger this out to the rpg maker progress xp curve"): how many enemies share the field and which
 * kinds appear is a function of the HERO LEVEL (itself the MV expForLevel curve): Lv1-2 one walker; Lv3 spiky; Lv5 flyers; Lv6 two at once; Lv12 three at once.
 * Stage 10 of every world is a boss alone (kind 3, 2x size, 3x hp). */
static void clearfield(void) { memset(E, 0, sizeof E); G[SPAWNED] = 0; G[WALK] = 0; G[ECD] = G[HCD] = 0; }
static void spawn1(int boss) {
    int s = -1; for (int i = 0; i < NE; i++) if (!E[i].alive) { s = i; break; } if (s < 0) return;
    for (int i = 0; i < NE; i++) if (E[i].alive && E[i].pos >= SPAWN_POS - 2) return;          /* portal mouth still occupied */
    int lv = (int)G[LV], r = rand() % 100, k = boss ? 3 : (lv >= 5 && r < 25) ? 2 : (lv >= 3 && r < 50) ? 1 : 0;
    int hp = 14 + idx() * 6 + (int)G[WORLD] * 4, atk = 2 + idx() + (int)G[WORLD];
    if (k == 1) atk = atk * 13 / 10; if (k == 2) { hp = hp * 7 / 10; atk = atk * 9 / 10; } if (k == 3) { hp *= 3; atk = atk * 12 / 10; }
    E[s].alive = 1; E[s].pos = SPAWN_POS; E[s].kind = k; E[s].hp = E[s].max = hp; E[s].atk = atk; G[SPAWNED]++;
    if (nalive() == 1) G[ECD] = G[HCD] = 0;
}
static void tick(void) {
    int range = G[MODE] ? 8 : 2, boss = G[STAGE] == 10, need = boss ? 1 : 4, lv = (int)G[LV], cap = boss ? 1 : 1 + (lv >= 6) + (lv >= 12);
    G[TICKS]++; G[SPIN]++; srand((unsigned)(G[SEED] += 7919 + G[TICKS]));
    if (G[SPAWNED] < need && nalive() < cap) { if (++G[WALK] >= 6) { G[WALK] = 0; spawn1(boss); } } else G[WALK] = 0;
    int fr = front(); if (fr < 0) { G[SCROLL] += CELLPX; return; }                 /* nobody on the field: the hero keeps walking, the world keeps scrolling */
    int fpos0 = E[fr].pos;
    { int lim = 3 + range;                                              /* each enemy walks left until it reaches the one ahead (2 cells) or the hero's range */
      int done[NE] = {0}; for (int n = 0; n < NE; n++) { int b = -1; for (int i = 0; i < NE; i++) if (E[i].alive && !done[i] && (b < 0 || E[i].pos < E[b].pos)) b = i; if (b < 0) break; done[b] = 1;
          if (E[b].pos > lim) E[b].pos--; lim = E[b].pos + 2; } }
    if (E[fr].pos < fpos0) G[SCROLL] += CELLPX;                                   /* the front enemy advanced = the ground slid one cell toward the hero */
    if (E[fr].pos - 3 > range) return;
    if (++G[HCD] >= 3) { G[HCD] = 0; int d = atkv() - (int)G[WORLD]; if (d < 1) d = 1; E[fr].hp -= d + rand() % 3;
        if (E[fr].kind == 1 && E[fr].hp > 0 && !G[MODE]) { G[HP] -= 1 + (int)G[WORLD] / 2; } }   /* spikes bite back at melee range */
    if (E[fr].hp <= 0) { char r[96]; int bk = E[fr].kind == 3; E[fr].alive = 0; G[KILLS]++; G[EXP] += (8 + idx() * 3) * (bk ? 3 : 1); G[GOLD] += (3 + idx()) * (bk ? 3 : 1);
        snprintf(r, sizeof r, "KILL | stage=%ld-%ld | kind=%d", G[WORLD], G[STAGE], bk ? 3 : E[fr].kind); ledger(r);
        while (G[EXP] >= expfor((int)G[LV] + 1) && G[LV] < 99) { G[LV]++; G[HP] = maxhp(); snprintf(r, sizeof r, "LEVEL | lv=%ld", G[LV]); ledger(r); snprintf(last, sizeof last, "Level up! Lv.%ld", G[LV]); }
        if (bk || rand() % 100 < 35) drop();
        if (G[KILLS] >= need) { snprintf(msg, sizeof msg, "Cleared Stage %ld-%ld (%.1fs)", G[WORLD], G[STAGE], G[TICKS] * 0.2); snprintf(r, sizeof r, "CLEAR | %ld-%ld", G[WORLD], G[STAGE]); ledger(r);
            clearfield(); G[KILLS] = 0; G[TICKS] = 0; G[CHESTS] = 0; if (++G[STAGE] > 10) { G[STAGE] = 1; G[WORLD]++; snprintf(last, sizeof last, "World %ld: new background", G[WORLD]); }
            G[HP] += maxhp() / 3; if (G[HP] > maxhp()) G[HP] = maxhp(); }
        return; }
    if (E[fr].pos - 3 <= range && ++G[ECD] >= 4) { G[ECD] = 0; int d = 0; for (int i = 0; i < NE; i++) if (E[i].alive && E[i].pos - 3 <= range) { int q = E[i].atk - bonus(0) / 2; d += q < 1 ? 1 : q; } G[HP] -= d;
        if (G[HP] <= 0) { snprintf(msg, sizeof msg, "%s - back to %ld-%ld", G[MODE] ? "New clone" : "Rested", G[WORLD], G[STAGE]); G[HP] = maxhp(); G[KILLS] = 0; if (boss) { G[STAGE] = G[STAGE] > 3 ? G[STAGE] - 3 : 1; snprintf(msg, sizeof msg, "Boss won - farming %ld-%ld", G[WORLD], G[STAGE]); } clearfield(); G[TICKS] = 0; ledger("DEATH"); } }
}
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: ab_op <verb> [args] <pkg_dir> [house]\n"); return 2; }
    const char *v = argv[1]; int a = argc > 2 ? atoi(argv[2]) : 0, b = argc > 3 ? atoi(argv[3]) : 0;
    /* pkg dir = last arg that is a directory path (renderer appends '<pkg>' '<house>') */
    int pi = -1; for (int i = 2; i < argc; i++) if (strchr(argv[i], 0x2f) || strchr(argv[i], 0x5c)) { pi = i; break; }
    if (pi < 0) { fprintf(stderr, "ab_op: no package dir\n"); return 2; }
    if (!strcmp(v, "tick") && pi > 0 && argv[pi][0] && argc >= 3) { /* fallthrough, pkg is argv[pi] (house may follow: take the earlier of the last two) */ }
    snprintf(PKG, sizeof PKG, "%s", argv[pi]); { size_t n = strlen(PKG); while (n && (PKG[n - 1] == '/' || PKG[n - 1] == '\\')) PKG[--n] = 0; }
    if (argc - pi >= 2 && pi >= 2) { /* "<pkg> <house>" form: pkg is the first of the trailing pair */ }
    char w[200] = "";
    if (!strcmp(v, "new")) { int mode = !strcmp(argv[2], "clone"); memset(G, 0, sizeof G); memset(cells, 0, sizeof cells); memset(E, 0, sizeof E); { char p[PB + 64]; P(p, "ledger.txt"); remove(p); }
        G[MODE] = mode; G[HERO] = atoi(argv[3]); G[LV] = 1; G[WORLD] = 1; G[STAGE] = 1; G[SEED] = (long)time(NULL); G[HP] = maxhp(); snprintf(msg, sizeof msg, "Stage 1-1"); last[0] = 0;
        char r[96]; snprintf(r, sizeof r, "PICK | mode=%s | hero=%ld", mode ? "clone" : "terumon", G[HERO]); ledger(r); snprintf(w, sizeof w, "new %s %ld", mode ? "clone" : "terumon", G[HERO]);
        setsprites(mode); setglyph("hero", mode ? (G[HERO] ? "\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x9A\x80" : "\xF0\x9F\xA7\x91\xE2\x80\x8D\xF0\x9F\x9A\x80") : TG[G[HERO] % 10]); setglyph("enemy", mode ? "\xF0\x9F\xA4\xA1" : "\xF0\x9F\x90\x9B"); }
    else { load(); if (!strcmp(v, "tick")) { tick(); strcpy(w, "tick"); }
        else if (!strcmp(v, "toggle")) { G[SIDEHIDE] = !G[SIDEHIDE]; strcpy(w, G[SIDEHIDE] ? "side minimized" : "side shown"); }
        else if (!strcmp(v, "move")) move(a, b, w);
        else if (!strcmp(v, "click")) { if (!G[HELD]) { if (!valid(a) || !cells[a].name[0]) sprintf(w, "REFUSED cell %d is empty", a); else { G[HELD] = a; sprintf(w, "held %d", a); } }
            else if (G[HELD] == a) { G[HELD] = 0; strcpy(w, "cancel"); } else { int f = (int)G[HELD]; G[HELD] = 0; move(f, a, w); } }
        else { fprintf(stderr, "ab_op: unknown verb %s\n", v); return 2; } }
    save(); publish(); entities();
    if (strcmp(v, "tick")) { char p[PB + 64]; P(p, "last_action.txt"); FILE *f = fopen(p, "w"); if (f) { fprintf(f, "%s\n", w); fclose(f); } printf("%s\n", w); }
    return 0;
}
