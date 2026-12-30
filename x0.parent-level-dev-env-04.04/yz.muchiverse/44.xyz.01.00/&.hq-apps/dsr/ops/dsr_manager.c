/* dsr_manager.c - real, separate manager process for the DSR (Desk
 * Street Raider) toy. Same house convention every other real HQ app
 * uses (db-hq-pal, chat-hai, network-browser): a real, compiled
 * manager owns state, publishes a plain key=value projection
 * (state/ui.txt) the generic khtpm_core_render.c renders through its
 * already-generic tag vocabulary - zero new per-project C in the
 * renderer itself.
 *
 * Direct instruction, 2026-09-14: "u can make the toy, and even try to
 * make the display. theres no difference between its gui and
 * 014.wsr-pal...+2/ cept it should be in x11-hq format... can we do
 * that first?" - this is the DISPLAY-FIRST pass: real field values
 * (Turn/Active corp/Wallet/Balance Sheet/News/World Status) sourced
 * from a real, editable state file (dsr_state.pdl, NOT hardcoded here)
 * matching the original wsr-pal's own wsr_compose_frame.c field shape
 * exactly (see that file's own "Cash.........." etc. line formats),
 * and the real 34-item action menu (order matches the direct frame
 * dump the user pasted, not piece.pdl's own unordered METHOD list -
 * see this file's own header for the sequence). Every action is a
 * real, honest `action="void"` stub for now (same convention castle's
 * own menu_gameplay.chtpm uses) - the ledger-driven economy mechanic
 * itself (TEST-GAMES-ROADMAP.md §6) is separate, staged, later work.
 * The fold/collapse ("[^] Actions" vs "[>] Actions [+]") interaction
 * the original ASCII UI has is NOT reproduced yet either - this pass
 * is a flat, always-visible action list, a real, deliberate
 * simplification recorded here and in
 * xyzfs/.../home/projects/dsr/NOTES.md, not a bug.
 *
 * Usage: dsr_manager.+x <house_root>
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <time.h>
#include "dsr_core.h"

#define PB 4096


/* rename() will not replace an existing file on Windows: without this the window would keep showing the first values forever. */
#ifdef _WIN32
#include <windows.h>
static const char *amt_words(const Dsr *d);
static void replace_file(const char *from, const char *to) { MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING); }
#else
static void replace_file(const char *from, const char *to) { rename(from, to); }
#endif
static void write_small_file(const char *path, const char *content) {
    char tmp[PB];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fputs(content, f);
    fclose(f);
    replace_file(tmp, path);
}

/* "-12.34" from cents. 32 slots, as in every helper like it: with four, a line with five numbers showed the last one twice (Net Worth read as Cash, found 2026-12-29) */
static const char *dsr_pct(int v, int slot) { static char b[2][16]; if (v) snprintf(b[slot], sizeof(b[slot]), "%d%%", v); else snprintf(b[slot], sizeof(b[slot]), "default"); return b[slot]; }
static const char *moneyc(long long v);      /* dsr_look.h: the same with commas */
static const char *money(long long v) {
    static char b[32][32]; static int k; char *s = b[k = (k + 1) % 32]; long long a = v < 0 ? -v : v;
    snprintf(s, 32, "%s%lld.%02lld", v < 0 ? "-" : "", a / 100, a % 100);
    return s;
}

/* The chart: the picked company's price and book value by month, drawn as raw RGBA pixels for the window's <canvas> (frame size in the sibling receipt).
 * Two file names take turns, so the window always sees a new name and never a half-written picture. */
static int chart_w = 973, chart_h = 64;      /* the exact size the window gives it: any other shape is cropped at both ends, which hid the newest months at the small size (found 2026-12-28) */
#define CW chart_w
#define CH chart_h
static void dot(unsigned char *px, int x, int y, int r, int g, int b) {
    if (x < 0 || y < 0 || x >= CW || y >= CH) return;
    unsigned char *p = px + (y * CW + x) * 4; p[0] = (unsigned char)r; p[1] = (unsigned char)g; p[2] = (unsigned char)b; p[3] = 255;
}
static void series(unsigned char *px, const long long *v, int n, long long lo, long long hi, int r, int g, int b) {
    int px0 = 0, py0 = 0;
    for (int i = 0; i < n; i++) {
        int x = 4 + (int)((long long)i * (CW - 9) / (DSR_HIST - 1)), y = CH - 6 - (int)((v[i] - lo) * (CH - 30) / (hi - lo));
        if (i) for (int s = px0; s <= x; s++) { int a = py0 + (y - py0) * (s - px0) / (x > px0 ? x - px0 : 1); dot(px, s, a, r, g, b); dot(px, s, a + 1, r, g, b); }
        for (int dx = -2; dx <= 2; dx++) for (int dy = -2; dy <= 2; dy++) dot(px, x + dx, y + dy, r, g, b);
        px0 = x; py0 = y;
    }
}
static void draw_chart(const char *pkg, const DsrCo *c, char *out, size_t out_sz) {
    static unsigned char px[1386 * 122 * 4]; static int turn;
    char path[PB], rc[PB]; long long lo = c->hp[0], hi = c->hp[0];
    for (int i = 0; i < c->nh; i++) {
        if (c->hp[i] < lo) lo = c->hp[i];
        if (c->hp[i] > hi) hi = c->hp[i];
        if (c->hb[i] < lo) lo = c->hb[i];
        if (c->hb[i] > hi) hi = c->hb[i];
    }
    lo -= lo / 20; hi += hi / 20; if (hi <= lo) hi = lo + 1;
    for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) dot(px, x, y, 8, 16, (y % 20 == 0 || x % 79 == 0) ? 70 : 34);
    series(px, c->hb, c->nh, lo, hi, 240, 220, 60);
    series(px, c->hp, c->nh, lo, hi, 60, 240, 110);
    turn = !turn;
    snprintf(path, sizeof(path), "%s/state/chart%d.raw", pkg, turn);
    snprintf(rc, sizeof(rc), "%s/state/chart%d.receipt.txt", pkg, turn);
    FILE *f = fopen(rc, "w"); if (f) { fprintf(f, "frame_w=%d\nframe_h=%d\n", CW, CH); fclose(f); }
    f = fopen(path, "wb"); if (f) { fwrite(px, 1, (size_t)CW * CH * 4, f); fclose(f); }
    snprintf(out, out_sz, "%s", path);
}

/* THE CHART WINDOW, drawn as the reference game draws it (pictures 80 to 88 in the menu archive): a white field on black, one grey bar a month from its
 * lowest to its highest with a cross mark at the close, the scale in red boxes at the right counting from 0 in six even steps, a long tick at each new
 * year and a short one each quarter, the years below. The other looks draw the same picture in their own colours, and K, M and B after a number are OURS. */
static unsigned char pf[1000 * 600 * 4]; static int pw, ph;
static void pbox(int x, int y, int w, int h, int c) {
    for (int j = y < 0 ? 0 : y; j < y + h && j < ph; j++) for (int i = x < 0 ? 0 : x; i < x + w && i < pw; i++) { unsigned char *p = pf + (j * pw + i) * 4; p[0] = (unsigned char)(c >> 16); p[1] = (unsigned char)(c >> 8); p[2] = (unsigned char)c; p[3] = 255; }
}
static void ptext(int x, int y, const char *t, int c) {      /* 5 by 7, drawn double */
    static const char set[] = "0123456789.,-%KMBYEARCDFGHIJLNOPQSTUVWXZ:&'+/()"; static const unsigned char gl[][7] = {{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{31,2,4,2,1,17,14},{2,6,10,18,31,2,2},{31,16,30,1,1,17,14},{6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,2,12},{0,0,0,0,0,12,12},{0,0,0,0,12,4,8},{0,0,0,31,0,0,0},
        {24,25,2,4,8,19,3},{17,18,20,24,20,18,17},{17,27,21,21,17,17,17},{30,17,17,30,17,17,30},{17,17,10,4,4,4,4},{31,16,16,30,16,16,31},{14,17,17,31,17,17,17},{30,17,17,30,20,18,17},
        {14,17,16,16,16,17,14},{30,17,17,17,17,17,30},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},{7,2,2,2,2,18,12},{16,16,16,16,16,16,31},{17,17,25,21,19,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},{31,1,2,4,8,16,31},{0,12,12,0,12,12,0},{12,18,20,8,21,18,13},{12,4,8,0,0,0,0},{0,4,4,31,4,4,0},{0,1,2,4,8,16,0},{2,4,8,8,8,4,2},{8,4,2,2,2,4,8}};
    for (; *t; t++, x += 12) { const char *q = strchr(set, *t); if (!q) continue; for (int j = 0; j < 7; j++) for (int i = 0; i < 5; i++) if (gl[q - set][j] >> (4 - i) & 1) pbox(x + i * 2, y + j * 2, 2, 2, c); }
}
/* the even step between two lines of the scale, in hundredths: the smallest that puts the highest value inside the first five of six steps */
static long long pstep(long long range) {
    static const long long m[] = {10, 20, 25, 30, 40, 50}; if (range < 5) return 1;
    for (long long p = 1; p < 1000000000000000LL; p *= 10) for (int k = 0; k < 6; k++) { long long s = m[k] * p; if (k == 2 && s > 100 && s % 100) continue; if (s * 5 >= range) return s; }
    return range / 5 + 1;
}
static void plabel(char *o, size_t n, long long v, long long step, const char *u) {      /* v and step in hundredths */
    long long a = llabs(v), k = 1; const char *s = "", *neg = v < 0 ? "-" : "";
    if (step >= 100000000000LL) { k = 100000000000LL; s = "B"; } else if (step >= 100000000LL) { k = 100000000LL; s = "M"; } else if (step >= 10000000LL) { k = 100000LL; s = "K"; } else k = 100;
    if (k == 100 && *u) snprintf(o, n, "%s%lld.%lld%s", neg, a / 100, a % 100 / 10, u); else if (k == 100 && step < 100) snprintf(o, n, "%s%lld.%02lld", neg, a / 100, a % 100); else if (a % k) snprintf(o, n, "%s%lld.%lld%s", neg, a / k, a % k * 10 / k, s); else snprintf(o, n, "%s%lld%s", neg, a / k, s);
}
static void draw_popchart(const char *pkg, const Dsr *d, const long long *hh, const long long *hl, const long long *hp, int nh, const char *u, char *out, size_t cap) {
    static const int pal[4][6] = {      /* around, field, bars, scale box, scale text, years */
        {0x000000, 0xffffff, 0x696969, 0xc80000, 0xffffff, 0xffffff}, {0x1c2128, 0x2e3742, 0xaeb8c4, 0x7a3b3b, 0xf4e8e8, 0xcdd3da}, {0xf1ece0, 0xfbf8f0, 0x6a6458, 0xdcaea6, 0x3a1414, 0x2a2a2a}, {0xd9dbde, 0xeef0f2, 0x5c6066, 0xd0a09a, 0x331313, 0x202224}};
    static int turn; int big = d->set[SET_BIGCHART]; const int *pc = pal[d->look >= 0 && d->look < 4 ? d->look : 0];
    pw = d->mid ? (big ? 733 : 517) : (big ? 983 : 694); ph = d->mid ? (big ? 428 : 294) : (big ? 578 : 398);
    int from = nh > 60 ? nh - 60 : 0; long long lo = hl[from], hi = hh[from]; char lab[7][24]; int lw = 48;
    for (int i = from; i < nh; i++) { if (hl[i] < lo) lo = hl[i]; if (hh[i] > hi) hi = hh[i]; }
    long long step = pstep(hi - (lo < 0 ? lo : 0)), base = 0; if (lo < 0) { base = -((-lo + step - 1) / step) * step; while (base + 6 * step < hi) { step = pstep(step * 5 + 1); base = -((-lo + step - 1) / step) * step; } }
    for (int k = 0; k < 7; k++) { plabel(lab[k], sizeof lab[k], base + k * step, step, u); int w = (int)strlen(lab[k]) * 12 + 8; if (w > lw) lw = w; }
    int L = 10, R = pw - lw - 4, T = 10, B = ph - 26, y0 = B - 14, y6 = T + 12; double span = (double)(6 * step), gap = (double)(R - L - 20) / 60; int bw = pw > 600 ? 4 : 3, half = (int)(gap / 2) + 1;
    pbox(0, 0, pw, ph, pc[0]); pbox(L, T, R - L, B - T, pc[1]);
    for (int k = 0; k < 7; k++) { int y = y0 - (y0 - y6) * k / 6, w = (int)strlen(lab[k]) * 12 - 2; pbox(R - 8, y - 1, 8, 3, pc[2]); pbox(R, y - 9, pw - R - 2, 18, pc[3]); ptext(R + (pw - R - 2 - w) / 2, y - 7, lab[k], pc[4]); }
#define PX(i) (L + 14 + (int)(((i) - from) * gap))
#define PY(v) (y0 - (int)((double)((v) - base) * (y0 - y6) / span))
    int at0 = L + 60; ptext(L, B + 6, "YEAR", pc[5]);
    for (int i = from; i < nh; i++) {
        long long m = d->month - (nh - 1 - i); int x = PX(i), top = PY(hh[i]), bot = PY(hl[i]), yc = PY(hp[i]);
        if (m >= 0 && m % 3 == 0) pbox(x, B - (m % 12 ? 6 : 16), 3, m % 12 ? 6 : 16, pc[2]);
        if (m >= 0 && (m % 12 == 0 || i == from)) { char yr[12]; int left = (int)(12 - m % 12), room = nh - i < left ? nh - i : left, mid = x + (int)(room * gap / 2) - 23; snprintf(yr, sizeof yr, "%lld", 2027 + m / 12); if (mid < at0) mid = at0; if (room >= 3 || i == from) { ptext(mid, B + 6, yr, pc[5]); at0 = mid + 58; } }
        pbox(x - bw / 2, top, bw, bot - top + 2, pc[2]); pbox(x - half, yc - 1, half * 2, 3, pc[2]);
    }
    char p[PB]; turn = !turn;
    snprintf(p, sizeof p, "%s/state/chart%d.receipt.txt", pkg, turn + 2); FILE *f = fopen(p, "w"); if (f) { fprintf(f, "frame_w=%d\nframe_h=%d\n", pw, ph); fclose(f); }
    snprintf(out, cap, "%s/state/chart%d.raw", pkg, turn + 2); f = fopen(out, "wb"); if (f) { fwrite(pf, 1, (size_t)pw * (size_t)ph * 4, f); fclose(f); }
}
/* THE DIAGRAM OF HOLDINGS, drawn as in the reference game (picture 69 in the menu archive): who owns the company in green boxes above, the company in red,
 * what it owns in blue-green boxes below, joined by lines. More rows than one, "+N MORE" and the words for a company that owns nothing are OURS. */
static int dg_w(const char *t) { return (int)strlen(t) * 12 + 14; }
static void dg_box(int x, int y, int w, const char *t, int back, int ink, int edge) { char u[64]; int i = 0; for (; t[i] && i < 63; i++) u[i] = (char)(t[i] >= 'a' && t[i] <= 'z' ? t[i] - 32 : t[i]); u[i] = 0; pbox(x, y, w, 24, edge); pbox(x + 2, y + 2, w - 4, 20, back); ptext(x + (w - i * 12 + 2) / 2, y + 5, u, ink); }
static void draw_diagram(const char *pkg, const Dsr *d, char *out, size_t cap) {
    static const int pal[4][8] = {      /* around, lines, owners, their words, company, its words, holdings, their words */
        {0x000000, 0xffffff, 0x98fb98, 0x000000, 0xff0000, 0xffffff, 0x00ffff, 0x000000}, {0x1c2128, 0xaeb8c4, 0x2f5a41, 0xe6f0e8, 0x7a3b3b, 0xf4e8e8, 0x2a5560, 0xe4f1f4}, {0xf1ece0, 0x6a6458, 0xc9dcc4, 0x1f331d, 0xdcaea6, 0x3a1414, 0xc2dcdf, 0x14323a}, {0xd9dbde, 0x5c6066, 0xb9d3bd, 0x1c331f, 0xd0a09a, 0x331414, 0xb4d2d8, 0x14323a}};
    static int turn; static char lab[2][DSR_MAX + DSR_BOTS + 3][24]; int n[2] = {0, 0}; const int *pc = pal[d->look >= 0 && d->look < 4 ? d->look : 0]; const DsrCo *c = &d->co[d->pick]; long long s = c->shares ? c->shares : 1;
    pw = d->mid ? 733 : 983; ph = d->mid ? 428 : 578;
#define DG(k, who, q, of) snprintf(lab[k][n[k]++], 24, "%s: %lld%%", who, (q) * 100 / (of))
    if (c->held) DG(0, "You", c->held, s);
    for (int b = 0; b < DSR_BOTS; b++) if (c->bot[b]) { char w[16]; if (b < DSR_NPC) snprintf(w, sizeof w, "Bot-%d", b + 1); else snprintf(w, sizeof w, "%.14s", dsr_slotname(d, b)); DG(0, w, c->bot[b], s); }
    for (int i = 0; i < d->n; i++) if (d->co[i].own[d->pick]) DG(0, d->co[i].tick, d->co[i].own[d->pick], s);
    DG(0, "Public", c->shares - c->held - dsr_botheld(c), s);
    for (int j = 0; j < d->n; j++) if (c->own[j] && d->co[j].shares) DG(1, d->co[j].tick, c->own[j], d->co[j].shares);
#undef DG
    int most = d->mid ? 4 : 6, rows[2], bw[2], per[2];
    for (int k = 0; k < 2; k++) { bw[k] = 100; for (int i = 0; i < n[k]; i++) if (dg_w(lab[k][i]) > bw[k]) bw[k] = dg_w(lab[k][i]); per[k] = (pw - 20) / (bw[k] + 10); rows[k] = (n[k] + per[k] - 1) / per[k]; }
    if (rows[0] > most - 1) rows[0] = most - 1; if (rows[1] > most) rows[1] = most;
    for (int k = 0; k < 2; k++) if (n[k] > rows[k] * per[k]) { int fit = rows[k] * per[k]; snprintf(lab[k][fit - 1], 24, "+%d more", n[k] - fit + 1); n[k] = fit; }
    int mid = pw / 2, gap = 14, all = 24 + gap + rows[0] * (24 + gap) + 24 + gap + (rows[1] ? rows[1] : 1) * (24 + gap) + 24, y = (ph - all) / 2; if (y < 4) y = 4;
    pbox(0, 0, pw, ph, pc[0]);
    dg_box(mid - dg_w("Major Shareholders") / 2, y, dg_w("Major Shareholders"), "Major Shareholders", pc[2], pc[3], pc[1]); y += 24 + gap;
    int cy = y + rows[0] * (24 + gap), hy = cy + 24 + gap; pbox(mid - 1, y + 24, 3, cy - y - 24, pc[1]); if (rows[1]) pbox(mid - 1, cy + 24, 3, gap / 2 + (rows[1] - 1) * (24 + gap), pc[1]);
    for (int k = 0; k < 2; k++) for (int r = 0; r < rows[k]; r++) {      /* a line along each row, one short line to each box */
        int in = r < rows[k] - 1 ? per[k] : n[k] - r * per[k], wid = in * (bw[k] + 10) - 10, x = mid - wid / 2, yb = (k ? hy : y) + r * (24 + gap), yl = k ? yb - gap / 2 - 1 : yb + 24 + gap / 2 - 1; const char (*l)[24] = (const char (*)[24])&lab[k][r * per[k]];
        pbox(x + bw[k] / 2, yl, wid - bw[k], 3, pc[1]);
        for (int i = 0; i < in; i++) { int bx = x + i * (bw[k] + 10); pbox(bx + bw[k] / 2 - 1, k ? yl : yb + 24, 3, gap / 2 + 1, pc[1]); dg_box(bx, yb, bw[k], l[i], pc[2 + k * 4], pc[3 + k * 4], pc[1]); }
    }
    int w = dg_w(c->name) + 40; if (w > pw - 20) w = pw - 20; dg_box(mid - w / 2, cy, w, c->name, pc[4], pc[5], pc[1]);
    if (!rows[1]) { const char *t = "It owns no other stock"; dg_box(mid - dg_w(t) / 2, hy, dg_w(t), t, pc[0], pc[1], pc[0]); hy += 24 + gap; } else hy += rows[1] * (24 + gap);
    if (rows[1]) dg_box(mid - dg_w("Stocks Owned") / 2, hy, dg_w("Stocks Owned"), "Stocks Owned", pc[6], pc[7], pc[1]);
    char p[PB]; turn = !turn;
    snprintf(p, sizeof p, "%s/state/chart%d.receipt.txt", pkg, turn + 2); FILE *f = fopen(p, "w"); if (f) { fprintf(f, "frame_w=%d\nframe_h=%d\n", pw, ph); fclose(f); }
    snprintf(out, cap, "%s/state/chart%d.raw", pkg, turn + 2); f = fopen(out, "wb"); if (f) { fwrite(pf, 1, (size_t)pw * (size_t)ph * 4, f); fclose(f); }
}
/* the desk's Controlled By line: whoever holds 20% and more than anyone else (the game help's rule) */
static const char *controller(const Dsr *d, const DsrCo *c) {
    static char w[24]; int j = (int)(c - d->co); long long best = c->held; const char *who = "-"; if (c->shares <= 0) return who;
    if (dsr_control(d, c)) return "You";
    if (dsr_whose(d, c) >= 0) return dsr_pname(d, dsr_whose(d, c));
    for (int i = 0; i < d->n; i++) if (i != j && d->co[i].own[j] >= best && d->co[i].own[j]) { who = d->co[i].own[j] > best ? d->co[i].tick : "-"; best = d->co[i].own[j]; }
    for (int b = 0; b < DSR_BOTS; b++) if (c->bot[b] >= best && c->bot[b]) { if (c->bot[b] > best) { snprintf(w, sizeof w, "%s", dsr_slotname(d, b)); who = w; } else who = "-"; best = c->bot[b]; }
    return best * 100 >= c->shares * 20 ? who : "-";
}
static int clk_on, clk_speed = 50, clk_day; static long long clk_month;

/* "up 3.2%" or "down 1.0%": what a holding is worth against what was paid for it, fee included. */
static const char *pct(long long value, long long paid) {
    static char b[32][24]; static int k; char *s = b[k = (k + 1) % 32]; long long t = paid > 0 ? (value - paid) * 1000 / paid : 0, a = t < 0 ? -t : t;
    snprintf(s, 24, "%s %lld.%lld%%", t < 0 ? "down" : "up", a / 10, a % 10);
    return s;
}

static int dsr_aboutyou(const char *s) { if (!strcmp(s, "Your turn begins.")) return 0; return strstr(s, "You") || strstr(s, "you") || !strncmp(s, "Margin call", 11) || strstr(s, "tax"); }
static int dsr_abouthold(const Dsr *d, const char *s) {      /* the ticker as a whole word, for stock you hold or control */
    for (int i = 0; i < d->n; i++) {
        const DsrCo *m = &d->co[i]; size_t len = strlen(m->tick); if (!len || (!m->held && !dsr_control(d, m))) continue;
        for (const char *p = strstr(s, m->tick); p; p = strstr(p + 1, m->tick)) {
            int before = p == s || !(p[-1] >= 'A' && p[-1] <= 'Z'), after = !(p[len] >= 'A' && p[len] <= 'Z');
            if (before && after) return 1; }
    }
    return 0;
}

static int g_gameno;      /* the saved-game number in use, for the question asked at the start */
/* The news box shows either the headlines or the report a button asked for (REPORT|kind). At most 8 lines, so it fits the mid size. */
static const char *g_pkg = ".";
/* Select Corp. (2026-12-28): with many companies a list replaces stepping through them one by one. First the industries,
   then the chosen one's companies, nine a page. report "list" is the industries, "list<k>" or "list<k>p<page>" the k-th. */
#define NIG 24      /* industry groups a list can show */
static int dsr_inds(const Dsr *d, char out[NIG][20], int num[NIG]) {
    int n = 0;
    for (int i = 0; i < d->n; i++) { const DsrCo *m = &d->co[i]; if (!m->shares) continue; int k = 0;
        while (k < n && strcmp(out[k], m->ind)) k++;
        if (k == n) { if (n == NIG) continue; snprintf(out[n], 20, "%s", m->ind); num[n++] = 0; }
        num[k]++; }
    return n;
}
/* A list longer than the screen comes in pages: report "sell", then "sellp1", "sellp2". The page, or -1 for another report. */
static int dsr_paged(const char *r, const char *base) { size_t n = strlen(base); return strncmp(r, base, n) ? -1 : !r[n] ? 0 : r[n] == 'p' && r[n + 1] >= '0' && r[n + 1] <= '9' ? atoi(r + n + 1) : -1; }
static const char *more_base = ""; static int more_page, more_pages;      /* set by whichever list is longer than the screen */
/* REPORT|hist<k>: which of the desk's figures the chart window shows, or -1 */
static int histno(const Dsr *d) { int k = -1; char x; return sscanf(d->report, "hist%d%c", &k, &x) == 1 && k >= 0 && k < DSR_NE ? k : -1; }
/* the chart windows are named as in the reference game, shortened where the small title bar has no room */
static const char *histname(const Dsr *d, int k) {
    static const char *const nm[] = {"Monthly Global Stock Index Chart", "Monthly Net Worth Chart for you", "Monthly Chart For Prime Interest Rate", "Monthly Chart For Long Bond Yield", "Monthly Chart For Short Bond Yield", "Monthly Chart For Gross Domestic Product (Annual Growth Rate)"}; static char t[96];
    if (d->mid && k == 5) return "Monthly GDP (Annual Growth Rate)";      /* the small title bar has room for about 38 letters */
    if (d->mid && k > 5) { snprintf(t, sizeof t, "%s Spot Price (In U.S. Dollars)", dsr_kind[k - 6].name); return t; }
    if (k < 6) return nm[k]; snprintf(t, sizeof t, "Monthly Spot Price Chart For %s (In U.S. Dollars)", dsr_kind[k - 6].name); return t;
}
static int is_diag(const Dsr *d) { return !strcmp(d->report, "diagram"); }      /* a picture too, always in the big chart window */
static int is_chart(const Dsr *d) { return histno(d) >= 0 || !strcmp(d->report, "chart") || is_diag(d); }
/* whose industry the industry reports are about: the group picked on the desk, else the picked company's own */
static int ind_rep(const Dsr *d) {
    if (d->indg[0]) for (int i = 0; i < d->n; i++) if (d->co[i].shares && !strcmp(d->co[i].ind, d->indg)) return i;
    return d->pick;
}
static long long dsr_goodsat(const char *ind, long long x) { switch (dsr_indgood(ind)) { case 'M': return x + 1000; case 'F': return 1000 - x; case 'O': return 1000 + 2 * x; } return 1000 - 2 * x; }      /* back from an industry's luck to its goods' price, 1000 = usual */
static int report_lines(const Dsr *d, char out[8][128], const char **title) {
    const DsrCo *c = &d->co[!strcmp(d->report, "iproj") || !strcmp(d->report, "isum") ? ind_rep(d) : d->pick]; int n = 0;
#define LINE(...) do { if (n < 8) snprintf(out[n++], 128, __VA_ARGS__); } while (0)
    if (!strcmp(d->report, "bankrupt")) {      /* our own words; the real game shows a news screen like this */
        *title = "BREAKING FINANCIAL NEWS";
        LINE("YOU HAVE GONE BANKRUPT.");
        LINE("Your stocks and assets were sold to pay your debts.");
        LINE("You are out of the game.");
        for (int i = 0; i < d->n_news && i < 4; i++) LINE("%s", d->news[i]);
        LINE("File, then Restart or Open, to play again.");
    } else if (!strcmp(d->report, "research")) {
        *title = "RESEARCH REPORT";
        LINE("%s (%s)", c->name, c->tick);
        LINE("Price %s    Book value %s    Price to book %lld%%", money(c->price), money(c->book), c->book ? c->price * 100 / c->book : 0);
        if (c->price_start > 0) LINE("Price since the game began: %s", money(c->price - c->price_start));
        LINE("You hold %lld shares worth %s", c->held, money(c->held * c->price));
        LINE("%s", dsr_cheap(d, c) ? "At or below book value." : "Above book value.");
        if (c->kind == 3) LINE("A fund. %s is paid %d.%d%% a year to run it.", c->adviser, c->afee / 10, c->afee % 10);
        else LINE("Analyst: %s. Management: %s. (our ratings)", dsr_analystname[dsr_analyst(d, c)], dsr_mgmtname[dsr_mgmt(d, c)]);
    } else if (!strncmp(d->report, "profile", 7) && c->kind == 3) {
        *title = "FINANCIAL PROFILE: FUND";
        LINE("%s (%s), an exchange-traded fund.", c->name, c->tick);
        LINE("Assets under management   %s", money(c->book * c->shares));
        LINE("Asset value a share   %s", money(c->book));
        LINE("Invests in %s companies.", c->follows[0] ? c->follows : "all operating");
        LINE("Adviser %s, fee %d.%d%% a year, a quarter at a time.", c->adviser, c->afee / 10, c->afee % 10);
    } else if (!strncmp(d->report, "profile", 7)) {      /* three pages, in the order of the game this desk is modelled on: assets, what is owed, the stock */
        int page = d->report[7] ? atoi(d->report + 7) : 1;
        long long sh = c->shares > 0 ? c->shares : d->shares, eq = c->book * sh, owed = c->bonds + c->reserve + c->dep, spare = c->kind ? dsr_parked(d, c) : 0;
        *title = page == 2 ? "FINANCIAL PROFILE 2: LIABILITIES" : page == 3 ? "FINANCIAL PROFILE 3: STOCK" : "FINANCIAL PROFILE 1: ASSETS";
        LINE("%s (%s)", c->name, c->tick);
        if (page == 1) {
            if (!c->kind) LINE("Business assets   %s", money(owed + eq));
            else {
                LINE("Free cash   %s   Short-term investments   %s", money(c->cash > 0 ? c->cash : 0), money(spare > 0 ? spare : 0));
                if (c->kind == 1) { LINE("Business loans   %s   Consumer   %s", money(c->loan[0]), money(c->loan[1])); LINE("Mortgage loans   %s", money(c->loan[2])); }
                LINE("Subprime mortgages   %s", money(c->loan[3]));
            }
            LINE("Total assets   %s", money(owed + eq + (c->kind && spare < 0 ? -spare : 0)));
        } else if (page == 2) {
            if (c->bonds) LINE("Bonds issued at %lld.%02lld%%   %s", c->coupon / 100, c->coupon % 100, money(c->bonds)); else LINE("Bonds issued   0.00");
            if (c->kind == 1) LINE("Deposits   %s   Owed to banks   %s", money(c->dep), money(spare < 0 ? -spare : 0));
            if (c->kind == 2) LINE("Insurance policy reserves   %s", money(c->dep));
            LINE("Reserve for contingencies   %s", money(c->reserve));
            LINE("Total liabilities   %s", money(owed + (c->kind && spare < 0 ? -spare : 0)));
            LINE("Equity (net worth)   %s", money(eq));
        } else {
            long long lo = c->hp[0], hi = c->hp[0];
            for (int i = 1; i < c->nh; i++) { if (c->hp[i] < lo) lo = c->hp[i]; if (c->hp[i] > hi) hi = c->hp[i]; }
            LINE("Net worth a share %s (%s at the start)", money(c->book), money(c->book_start));
            LINE("Price %s   Month-end low %s, high %s", money(c->price), money(lo), money(hi));
            LINE("Shares %lld   Total value %s", sh, money(c->price * sh));
            LINE("Dividend a share %s   Debt to equity %s", money(c->div), money(eq ? (owed - c->reserve) * 100 / eq : 0));
        }
    } else if (!strcmp(d->report, "chart")) {      /* the picture is the canvas; the one line beside the buttons is this title */
        static char t[48]; snprintf(t, sizeof t, d->set[SET_BIGCHART] ? "Last price for %s: %s" : "%s: %s", c->tick, money(c->price)); *title = t;
    } else if (histno(d) >= 0) {      /* a figure on the desk was clicked */
        static char t[48]; int k = histno(d); snprintf(t, sizeof t, "Last: %s%s", moneyc(k ? dsr_econ(d, k) : dsr_ixpub(d, dsr_econ(d, 0))), k >= 2 && k <= 5 ? "%" : ""); *title = t;
    } else if (!strcmp(d->report, "swaps")) {
        *title = "INTEREST RATE SWAPS";
        LINE("%s: prime %lld.%02lld%%, long %lld.%02lld%%, short %lld.%02lld%%", c->tick, d->rate / 100, d->rate % 100, dsr_longy(d) / 100, dsr_longy(d) % 100, dsr_shorty(d) / 100, dsr_shorty(d) % 100);
        if (!c->swleft) LINE("Trade a fixed rate for one that moves, or the other way round");
        else { long long w = dsr_swpay(d, c, 1); LINE("%s %lld.%02lld%% on %s, %d months left%s", c->swlong ? "Receives" : "Pays", c->swfix / 100, c->swfix % 100, money(c->swn), c->swleft, d->swwait[d->pick] ? ", not begun" : ""); LINE("At today's rate it %s %s a month", w < 0 ? "pays" : "gets", money(w < 0 ? -w : w)); }
    } else if (!strcmp(d->report, "file")) {
        *title = "FILE";
        LINE("A saved game is kept under a number, 1 to 50.");
    } else if (!strcmp(d->report, "welcome")) {      /* the reference game asks this when it starts */
        *title = "WELCOME BACK";
        LINE("Do you want to continue the last game you were playing?");
        if (g_gameno) LINE("It is game number %d.", g_gameno);
    } else if (!strcmp(d->report, "start")) {
        *title = "RESTART";
        LINE("Start a new game, or open a saved one.");
        LINE("The game on screen is kept under Undo.");
    } else if (!strcmp(d->report, "quit")) {
        *title = "EXIT";
        LINE("Are you sure you want to quit?");
        LINE("This game is kept and can be continued next time.");
    } else if (!strcmp(d->report, "saveas")) {
        *title = "SAVE GAME AS";
        LINE("Pick a number. A number in use asks before it is replaced.");
    } else if (!strcmp(d->report, "opengame")) {
        *title = "OPEN SAVED GAME";
        LINE("The game on screen is kept under Undo.");
    } else if (!strcmp(d->report, "earnings")) {
        *title = "EARNINGS REPORT";
        LINE("%s (%s)", c->name, c->tick);
        if (c->nh < 2) LINE("No month has ended yet.");
        { long long last = 0, next = 0; if (dsr_nextq(d, c, &last, &next)) { char a[24]; snprintf(a, sizeof a, "%s", money(last)); LINE("A share: last quarter %s, next about %s", a, money(next)); } }
        for (int i = c->nh - 1; i > 0 && n < 7; i--) LINE("Month %lld: book value up %s a share", d->month - (c->nh - 1 - i), money(c->hb[i] - c->hb[i - 1]));
    } else if (!strcmp(d->report, "portfolio")) {
        long long value = 0, paid = 0;
        *title = "PORTFOLIO HOLDINGS";
        for (int i = 0; i < d->n; i++) {
            const DsrCo *m = &d->co[i]; if (!m->held) continue;
            value += m->held * m->price; paid += m->paid;
            if (n < 6) LINE("%s  %lld shares at %s = %s  (%s)", m->tick, m->held, money(m->price), money(m->held * m->price), pct(m->held * m->price, m->paid));
        }
        for (int i = 0; i < d->n; i++) if (d->co[i].shorted && n < 7) LINE("%s  SHORT %lld shares, owing %s", d->co[i].tick, d->co[i].shorted, money(d->co[i].shorted * d->co[i].price));
        if (!value) LINE("You hold no shares."); else LINE("Total value %s, paid %s", money(value), money(paid));
    } else if (!strcmp(d->report, "market") || !strcmp(d->report, "recall")) {
        static char gm[64]; const DsrCo *g = &d->co[ind_rep(d)]; snprintf(gm, sizeof gm, "GENERAL RESEARCH MENU: %s", g->ind[0] ? g->ind : "none"); *title = gm;
        LINE("Prime rate %lld.%02lld%%. Pick a research tool.", d->rate / 100, d->rate % 100);
    } else if (!strcmp(d->report, "econ")) {
        *title = "ECONOMIC STATISTICS";
        LINE("Prime %lld.%02lld%%", d->rate / 100, d->rate % 100);
        if (d->gov[0]) {
            LINE("%s: company tax %lld%%, debt %lld%% of GDP", d->gov, d->tax, d->gdebt / 100);
            if (d->wealth_pct || d->shtax_pct || d->carbon_pct || d->hold_pct) LINE("On capital: wealth %lld%%, shares %lld%%, carbon %lld%%, holding %lld%%", d->wealth_pct, d->shtax_pct, d->carbon_pct, d->hold_pct);
            if (d->oil_pct || d->care_pct) LINE("Oil windfall tax %lld%%, health care tax %lld%%", d->oil_pct, d->care_pct);
            LINE("You paid %s in tax. Prepaid this year %s", money(d->paid_tax), money(d->prepaid));
            if (d->cg_add) LINE("Capital gains rates are raised %lld points.", d->cg_add);
        }
        for (int k = 0, shown = 0; k < d->n_ev && shown < 2; k++) if (d->ev_left[k]) { shown++; LINE("World: %.56s", d->ev[k].head); }
    } else if (!strcmp(d->report, "rates")) {
        *title = "INTEREST RATES";
        LINE("Prime rate %lld.%02lld%%", d->rate / 100, d->rate % 100);
        LINE("Long government bond %lld.%02lld%%", dsr_longy(d) / 100, dsr_longy(d) % 100);
        LINE("Short government bond %lld.%02lld%%", dsr_shorty(d) / 100, dsr_shorty(d) % 100);
    } else if (!strcmp(d->report, "highscore")) {
        *title = "HIGH SCORE";
        long long best = 0, mo = 0, w, m; int lv = 0, l; char hs[PB]; snprintf(hs, sizeof(hs), "%s/state/highscores.txt", g_pkg);
        FILE *f = fopen(hs, "r"); if (f) { char ln[128]; while (fgets(ln, sizeof ln, f)) if (sscanf(ln, "END|%lld|%lld|%d", &w, &m, &l) == 3 && (!mo || w > best)) { best = w; mo = m; lv = l; } fclose(f); }      /* END: a game played to its end; older lines were written when any game was left, and do not count */
        if (mo) { LINE("The highest score so far is a net worth of %s,", money(best)); LINE("after %lld months at level %d.", mo, lv); }
        else LINE("No score yet. A game counts when it was given a length and is played to its end.");
    } else if (!strcmp(d->report, "ahead")) {
        *title = "WHO'S AHEAD?";
        LINE("You: net worth %s", money(dsr_worth(d)));
        for (int b = 0; b < d->nbots && b < DSR_NPC; b++) {
            long long w = d->bcash[b]; for (int i = 0; i < d->n; i++) w += d->co[i].bot[b] * d->co[i].price;
            LINE("bot-%d: net worth %s", b + 1, money(w));
        }
    } else if (!strcmp(d->report, "cash") || !strcmp(d->report, "losses")) {
        int lo = d->report[0] == 'l', used[DSR_MAX] = {0};
        *title = lo ? "LARGEST TAX LOSSES" : "MOST CASH";
        for (int k = 0; k < 8; k++) {
            int best = -1;
            for (int i = 0; i < d->n; i++) { long long v = lo ? d->co[i].taxloss : d->co[i].cash; if (!used[i] && d->co[i].shares && v > 0 && (best < 0 || v > (lo ? d->co[best].taxloss : d->co[best].cash))) best = i; }
            if (best < 0) break; used[best] = 1; const DsrCo *m = &d->co[best];
            LINE("%s  %s  %s  cap %s", m->tick, money(lo ? m->taxloss : m->cash), dsr_rating(m), money(m->price * m->shares));
        }
    } else if (!strcmp(d->report, "mshare")) {
        int used[DSR_MAX] = {0};
        *title = "MARKET SHARE (20% and up)";
        for (int k = 0; k < 8; k++) {
            int best = -1;
            for (int i = 0; i < d->n; i++) if (!used[i] && dsr_share(d, i) >= 20 && (best < 0 || dsr_share(d, i) > dsr_share(d, best))) best = i;
            if (best < 0) break; used[best] = 1;
            LINE("%s  %d%%  %s  %s", d->co[best].tick, dsr_share(d, best), d->co[best].ind, dsr_rating(&d->co[best]));
        }
    } else if (!strcmp(d->report, "iproj") && c->kind == 3) {      /* the reference turns this button into Fund Investment Strategy for funds */
        *title = "FUND INVESTMENT STRATEGY";
        for (int i = 0; i < d->n; i++) if (d->co[i].kind == 3 && d->co[i].shares) LINE("%s holds %s companies. %s, fee %d.%d%%", d->co[i].tick, d->co[i].follows[0] ? d->co[i].follows : "all operating", d->co[i].adviser, d->co[i].afee / 10, d->co[i].afee % 10);
    } else if (!strcmp(d->report, "iproj")) {
        static char t[64]; static Dsr later; long long pre3[DSR_MAX], pre6[DSR_MAX]; int used[DSR_MAX] = {0}; snprintf(t, sizeof(t), "INDUSTRY PROJECTION: %s", c->ind[0] ? c->ind : "none"); *title = t;
        dsr_project(d, &later, pre3, pre6);
        long long gx; long long gm[DSR_NFUT]; dsr_pmnow(d, gm);
        long long fill = !c->kind && d->dem_on && dsr_demslot(d, c->ind) >= 0 ? dsr_fill(d, c->ind) : -1;
        int room = (c->kind ? 6 : dsr_indx(c->ind, gm, &gx) ? 4 : 5) - (fill >= 0), all = 0;      /* leaves the lines under the table */
        for (int i = 0; i < d->n; i++) all += d->co[i].shares && !strcmp(d->co[i].ind, c->ind);
        int full = all > room;      /* a big industry: one heading line, every company (up to 7), the goods go into the title */
        if (full) { room = 7; LINE("Ours, 6 months: price/worth, rating, yield, return, share, growth");
            if (!c->kind && dsr_indx(c->ind, gm, &gx)) { long long at = dsr_goodsat(c->ind, gx);
                snprintf(t, sizeof(t), "PROJECTION: %s (goods at %lld.%02lldx usual)", c->ind, at / 1000, at % 1000 / 10); }
            if (fill >= 0) snprintf(t, sizeof(t), "PROJECTION: %s (capacity %lld%% of demand)", c->ind, (fill + 5) / 10); }
        else { LINE("Ours, 6 months on: luck averaged. ! loss next quarter."); LINE("Price/worth, credit, yield, pre-tax ROA, share, growth"); }
        for (int k = 0; k < (all > room ? room - 1 : all); k++) {
            int best = -1;      /* ranked by projected market share, which goes by projected sales */
            for (int i = 0; i < d->n; i++) if (!used[i] && d->co[i].shares && !strcmp(d->co[i].ind, c->ind) && (best < 0 || dsr_share(&later, i) > dsr_share(&later, best) || (dsr_share(&later, i) == dsr_share(&later, best) && later.co[i].sales > later.co[best].sales))) best = i;
            used[best] = 1; const DsrCo *m = &d->co[best];
            long long assets = dsr_assets(m), roa = assets > 0 ? pre6[best] * 2000 / assets : 0, yld = m->price ? m->div * 1000 / m->price : 0;
            char sh[8] = "-"; if (!m->kind) snprintf(sh, sizeof(sh), "%d%%", dsr_share(&later, best));
            LINE("%s%s  %lld%%  %s  %lld.%lld%%  %s%lld.%lld%%  %s  %d%%", pre3[best] < 0 ? "! " : "", m->tick, m->book ? m->price * 100 / m->book : 0, dsr_rating(m), yld / 10, yld % 10, roa < 0 ? "-" : "", llabs(roa) / 10, llabs(roa) % 10, sh, later.co[best].growth > 0 ? later.co[best].growth : 4);
        }
        if (all > room) LINE("%d more not shown.", all - room + 1);
        if (!full && fill >= 0) { long long g = dsr_clamp(1000 - fill, -200, 450); LINE("Capacity %lld%% of demand: returns %s%lld.%lld%% a year.", (fill + 5) / 10, g < 0 ? "-" : "+", llabs(g) / 10, llabs(g) % 10); }
        long long pm[DSR_NFUT], x; dsr_pmnow(d, pm);
        if (full) { } else if (!c->kind && dsr_indx(c->ind, pm, &x)) {
            int ig = dsr_indgood(c->ind); const char *what = ig == 'M' ? "Sells gold and silver" : ig == 'F' ? "Buys wheat and corn" : ig == 'O' ? "Sells crude oil" : "Burns crude oil";
            long long at = dsr_goodsat(c->ind, x), h = dsr_clamp(x, -500, 500) / 10;
            LINE("%s, at %lld.%02lldx the usual price.", what, at / 1000, at % 1000 / 10);
            const char *trend = dsr_improving(d, c) == 1 ? "Better" : "No better";
            if (d->w.on) LINE("%s than 3 months ago. Earnings %s%lld.%02lld%% a month.", trend, h < 0 ? "-" : "+", llabs(h) / 100, llabs(h) % 100);
            else LINE("%s than 3 months ago. Classic: no earnings effect.", trend);
        } else if (!c->kind) LINE("No modelled goods for this industry yet.");
    } else if (!strcmp(d->report, "credit")) {      /* the reference says: rating, the loan rate and lender, then a warning about debt */
        long long r = d->rate + dsr_spread(c);
        *title = "CREDIT INFO";
        LINE("%s has a credit rating of %s.", c->tick, dsr_rating(c));
        if (c->lent > 0 && c->lby >= 0) LINE("Its loan from %s is %s, at %lld.%02lld%%.", d->co[c->lby].tick, money(c->lent), r / 100, r % 100);
        else LINE("A bank loan would cost it %lld.%02lld%% at present.", r / 100, r % 100);
        LINE("Bonds issued %s, cash %s, unused credit %s.", money(c->bonds), money(c->cash), money(dsr_coroom(d, c)));
        if (c->adv) LINE("It owes you %s as an advance.", money(c->adv));
        LINE("(More debt may lower a company's credit rating.)");
        LINE("Your unused line of credit %s, debt %s.", money(dsr_room(d)), money(d->debt));
    } else if (!strcmp(d->report, "diagram")) {
        static char t[64]; snprintf(t, sizeof(t), "DIAGRAM OF HOLDINGS: %s", c->tick); *title = t;
        LINE("Owned by:");
        if (c->held) LINE("  [you %lld%%]", c->held * 100 / c->shares);
        for (int b = 0; b < DSR_BOTS; b++) if (c->bot[b]) LINE("  [%s %lld%%]", dsr_slotname(d, b), c->bot[b] * 100 / c->shares);
        for (int i = 0; i < d->n; i++) if (d->co[i].own[d->pick]) LINE("  [%s %lld%%]", d->co[i].tick, d->co[i].own[d->pick] * 100 / c->shares);
        LINE("  [public %lld%%]", c->shares ? (c->shares - c->held - dsr_botheld(c)) * 100 / c->shares : 0);      /* botheld counts companies too */
        LINE("      === %s ===", c->tick);
        LINE("Holds:");
        for (int j = 0; j < d->n; j++) if (c->own[j] && d->co[j].shares) LINE("  [%s %lld%%]", d->co[j].tick, c->own[j] * 100 / d->co[j].shares);
    } else if (!strcmp(d->report, "growth")) {
        *title = "INDUSTRIAL GROWTH RATES";
        for (int i = 0; i < d->n; i++) {
            const DsrCo *m = &d->co[i]; int seen = 0; if (!m->shares || m->kind) continue;
            for (int k = 0; k < i; k++) if (d->co[k].shares && !d->co[k].kind && !strcmp(d->co[k].ind, m->ind)) seen = 1;
            if (seen) continue;
            long long sales = 0, g = 0, e = 0, book = 0, x;
            for (int k = i; k < d->n; k++) { const DsrCo *o = &d->co[k]; if (!o->shares || o->kind || strcmp(o->ind, m->ind)) continue;
                sales += o->sales; g += o->sales * (o->growth > 0 ? o->growth : 4); if (dsr_eps(o, 0, &x)) { e += x * o->shares; book += o->book * o->shares; } }
            char roe[16] = "-"; if (book) snprintf(roe, sizeof(roe), "%lld%%", e * 100 / book);
            LINE("%s  grows %lld%% a year  return %s", m->ind, sales ? g / sales : 4, roe);
        }
    } else if (!strcmp(d->report, "basis")) {
        int cnt = 0; *title = "TAX BASIS INFO";
        long long value = 0, paid = 0;
        for (int i = 0; i < d->n; i++) { const DsrCo *m = &d->co[i]; if (!m->held) continue; value += m->held * m->price; paid += m->paid;
            if (cnt++ < 6) LINE("%s  %lld%% held  value %s  basis %s", m->tick, m->shares ? m->held * 100 / m->shares : 0, money(m->held * m->price), money(m->paid)); }
        if (!cnt) LINE("You hold no stock."); else LINE("Your total value %s, tax basis %s", money(value), money(paid));
        LINE("%s: tax losses carried %s", c->tick, money(c->taxloss));
    } else if (!strcmp(d->report, "advances")) {
        int cnt = 0; *title = "LIST ADVANCES TO CORPS.";
        for (int i = 0; i < d->n; i++) if (d->co[i].adv && cnt++ < 7) LINE("%s owes you %s", d->co[i].tick, money(d->co[i].adv));
        if (!cnt) LINE("No company owes you an advance.");
    } else if (!strcmp(d->report, "physical")) {
        int cnt = 0; *title = "PHYSICAL COMMODITIES";
        for (int k = 0; k < 5; k++) if (d->ah[k] && cnt++ < 7) LINE("You: %lld units of %s, cost %s", d->ah[k], dsr_kind[k].name, money(d->gcost[k]));
        if (!cnt) LINE("You own no physical commodities.");
    } else if (!strcmp(d->report, "coport") || !strcmp(d->report, "coopt") || !strcmp(d->report, "cofut") || !strcmp(d->report, "cophys")) {
        static char t[64]; int cnt = 0; const char *w = d->report[2] == 'p' && d->report[3] == 'o' ? "PORTFOLIO" : d->report[2] == 'o' ? "OPTIONS" : d->report[2] == 'f' ? "FUTURES CONTRACTS" : "PHYSICAL COMMODITIES";
        snprintf(t, sizeof(t), "%s: %s", c->tick, w); *title = t;
        if (w[1] == 'O') { for (int j = 0; j < d->n; j++) if (c->own[j] && cnt++ < 7) LINE("%s  %lld shares  %s", d->co[j].tick, c->own[j], money(c->own[j] * d->co[j].price)); if (!cnt) LINE("It owns no stock."); }
        else if (w[0] == 'O') { for (int j = 0; j < DSR_NCOPT; j++) if (d->copt[j].on && d->copt[j].by == d->pick && cnt++ < 7) LINE("%s %s %s strike %s, %lld month(s), worth %s", d->copt[j].qty < 0 ? "Holds" : "Sold", d->co[d->copt[j].co].tick, d->copt[j].put ? "put" : "call", money(d->copt[j].strike), d->copt[j].exp - d->month, money(llabs(dsr_coval(d, j)))); if (!cnt) LINE("It has no options."); }
        else if (w[0] == 'F') { for (int k = 0; k < DSR_NFUT; k++) if (d->hg[d->pick][k]) { cnt++; LINE("%s: %s %lld lot(s), now %s", dsr_kind[k].name, d->hg[d->pick][k] > 0 ? "long" : "short", llabs(d->hg[d->pick][k]), money(d->ap[k])); } if (!cnt) LINE("It has no futures contracts."); }
        else { for (int k = 0; k < 5; k++) if (d->cg[d->pick][k] && cnt++ < 7) LINE("%lld units of %s, bought at %s", d->cg[d->pick][k], dsr_kind[k].name, money(d->cgb[d->pick][k])); if (!cnt) LINE("It owns no physical commodities."); }
    } else if (!strcmp(d->report, "isum")) {
        static char t[64]; snprintf(t, sizeof(t), "%s: RANKED BY RETURN ON EQUITY", c->ind[0] ? c->ind : "none"); *title = t;      /* the reference ranks it this way */
        LINE("Price/worth, credit, P/E, return, yield, analyst (ours)");
        int used[DSR_MAX] = {0};
        for (int k = 0; k < d->n; k++) {
            int i = -1; long long top = 0;
            for (int j = 0; j < d->n; j++) {
                const DsrCo *o = &d->co[j]; long long x = 0; if (used[j] || !o->shares || strcmp(o->ind, c->ind)) continue;
                long long r = dsr_eps(o, 0, &x) && o->book > 0 ? x * 10000 / o->book : -1000000;      /* no history yet ranks last */
                if (i < 0 || r > top) { i = j; top = r; }
            }
            if (i < 0) break; used[i] = 1;
            const DsrCo *m = &d->co[i];
            long long e = 0; int have = dsr_eps(m, 0, &e); char pe[16] = "-", roe[16] = "-";
            if (have && e > 0) snprintf(pe, sizeof(pe), "%lld", m->price / e);
            if (have && m->book > 0) snprintf(roe, sizeof(roe), "%lld%%", e * 100 / m->book);
            LINE("%s %lld%%  %s  P/E %s  ROE %s  %lld.%lld%%  %s", m->tick, m->book ? m->price * 100 / m->book : 0, dsr_rating(m), pe, roe, m->price ? m->div * 100 / m->price : 0, m->price ? m->div * 1000 / m->price % 10 : 0, dsr_analystname[dsr_analyst(d, m)]);
        }
    } else if (!strcmp(d->report, "mcap")) {
        int used[DSR_MAX] = {0};
        *title = "LARGEST MARKET CAP";
        for (int k = 0; k < d->n && k < 8; k++) {
            int best = -1;
            for (int i = 0; i < d->n; i++) if (!used[i] && (best < 0 || d->co[i].price * d->co[i].shares > d->co[best].price * d->co[best].shares)) best = i;
            used[best] = 1; LINE("%s  %s", d->co[best].tick, money(d->co[best].price * d->co[best].shares));
        }
    } else if (!strcmp(d->report, "search")) {
        *title = "DATABASE SEARCH";
        int hits = 0; for (int i = 0; i < d->n; i++) hits += dsr_match(d, &d->co[i]);
        if (!dsr_anyflt(d)) LINE("No Database Search Parameters have been entered yet.");      /* one line: the tests need the room */
        else LINE("%d of %d companies pass. A press steps a test.", hits, d->n);
    } else if (dsr_paged(d->report, "results") >= 0) {
        *title = "DATABASE SEARCH RESULTS";
        int hits = 0; for (int i = 0; i < d->n; i++) hits += dsr_match(d, &d->co[i]);
        LINE("%d of %d pass%s. Press one to select it.", hits, d->n, hits > 8 ? ", first 8 shown" : "");
    } else if (!strcmp(d->report, "misc")) {
        *title = "MISC MENU (free, no transaction used)";
        LINE("%s at %s. Splits need control.", c->tick, money(c->price)); LINE("Name Change: type the name, a comma, the symbol.");
        LINE("Tax prepaid this year: %s", money(d->prepaid));
    } else if (!strcmp(d->report, "liquidate")) {
        *title = "TAXABLE LIQUIDATION";
        LINE("This closes %s. Its assets are sold, its debts are paid, and the holders get the rest.", c->tick);
        LINE("About %s a share. You get %s, and owe about %s tax on it.", money(dsr_liqshare(d, d->pick)), money(dsr_liqshare(d, d->pick) * c->held), money(corp_liqtax(d, d->pick)));
        LINE("Are you sure? Choose Yes, or press Financing to go back.");
    
} else if (!strcmp(d->report, "private")) {
        *title = "PRIVATE STOCK OFFERING";
        LINE("Do you want %s to sell new stock to you?", c->name);
        LINE("Or let the brokers find an outside investor.");
    
} else if (!strcmp(d->report, "news")) {      /* two parts, as the reference shows them: about you, then about stock you hold */
        *title = "MY NEWS";
        int used[6] = {0}, cnt = 0;
        for (int i = 0; i < d->n_news && i < 6; i++) if (dsr_aboutyou(d->news[i])) { if (!cnt++) LINE("HEADLINES REGARDING YOU"); LINE("- %s", d->news[i]); used[i] = 1; }
        cnt = 0;
        for (int i = 0; i < d->n_news && i < 6; i++) if (!used[i] && !strncmp(d->news[i], "WORLD NEWS: ", 12)) { if (!cnt++) LINE("WORLD HEADLINES"); LINE("- %s", d->news[i] + 12); used[i] = 1; }
        cnt = 0;
        for (int i = 0; i < d->n_news && i < 6; i++) if (!used[i] && dsr_abouthold(d, d->news[i])) { if (!cnt++) LINE("HEADLINES ON STOCK YOU HOLD"); LINE("- %s", d->news[i]); }
        if (!n) LINE("No news about you or your companies yet.");
    } else if (!strcmp(d->report, "entity")) {      /* the menu fills this box at the small size, so the notes have their own page */
        *title = "ENTITY RESEARCH MENU";
        LINE("%s (%s)", c->name, c->tick);
    } else if (!strcmp(d->report, "enotes")) {      /* the reference's COMPANY AND INDUSTRY NOTES: industry, earnings, price, control */
        *title = "COMPANY AND INDUSTRY NOTES";
        LINE("%s (%s), %s industry.", c->name, c->tick, c->ind[0] ? c->ind : "no");
        if (c->nh >= 7) { long long q = c->hb[c->nh - 1] - c->hb[c->nh - 4] + c->div / 4, p = c->hb[c->nh - 4] - c->hb[c->nh - 7] + c->div / 4;
            LINE("Earnings %s: %s a share last quarter,", q > p ? "rose" : q < p ? "fell" : "held", money(q)); LINE("  from %s the quarter before.", money(p)); }
        else LINE("Earnings: two full quarters have not passed yet.");
        if (c->price_start > 0) LINE("Price %s, %s since the game began.", money(c->price), pct(c->price, c->price_start));
        if (c->nh >= 13 && c->hp[c->nh - 13] > 0) LINE("Over 12 months the price is %s.", pct(c->price, c->hp[c->nh - 13]));
        LINE("Control: %s", c->ceo ? "you are chief executive." : dsr_control(d, c) ? "you control it." : "you do not control it.");
        LINE("Analyst: %s. Management: %s. (our ratings)", dsr_analystname[dsr_analyst(d, c)], dsr_mgmtname[dsr_mgmt(d, c)]);
    } else if (!strcmp(d->report, "player")) {
        *title = "ENTITY RESEARCH MENU (you)";
    } else if (!strcmp(d->report, "pnotes")) {      /* the reference's NOTES ON YOUR FINANCES / TAXES */
        *title = "NOTES ON YOUR FINANCES / TAXES";
        LINE("Net worth %s, cash %s.", money(dsr_worth(d)), money(d->cash));
        LINE("Debt %s, unused line of credit %s.", money(d->debt), money(dsr_room(d)));
        if (d->cash > 0 && d->debt > 0) LINE("Repaying would save interest at %lld.%02lld%%.", d->rate / 100, d->rate % 100);
        if (d->gov[0]) { LINE("Income tax paid %s.", money(d->paid_tax)); LINE("Prepaid this year %s.", money(d->prepaid)); }
    } else if (!strcmp(d->report, "gameopt")) {
        *title = "GAME OPTIONS";
        LINE("Next new game starts with %d companies (Companies menu).", d->next_n);
        LINE("Ticker speed %d (Settings menu).", d->speed);
        LINE("Next economy: %s%s%s.", d->econ_next ? "Custom, " : "Classic", d->econ_next ? d->uni_next : "", d->econ_next ? " universe" : "");
        LINE("Commission %lld.%lld%%  Loan rate %lld.%02lld%%", d->fee / 10, d->fee % 10, d->rate / 100, d->rate % 100);
    
} else if (!strcmp(d->report, "world")) {      /* supply and demand, one line a good: a year's rate, stock, price */
        static char t[64]; *title = "WORLD SUPPLY AND DEMAND";
        if (!d->w.on) { LINE("This game has the classic economy."); LINE("Game Options: set Economy to Custom, then New."); }
        else { const WbWorld *w = &d->w; snprintf(t, sizeof(t), "%s: %lld.%02lld BILLION PEOPLE", w->name, w->people_k / 1000000, w->people_k / 10000 % 100); *title = t;
            LINE("Made / used a year, months of stock, price:");
            for (int k = 0; k < WB_GOODS; k++) { const WbGood *g = &w->g[k]; long long made = g->use0 * g->sup / 1000, used = g->use0 * g->dem / 1000, cov = g->stock * 10 / g->dem;
                LINE("%s %lld / %lld, %lld.%lld mo, %s%s", dsr_kind[k].name, made, used, cov / 10, cov % 10, money(d->ap[k]), g->short_now ? " SHORT" : ""); }
            LINE("Oil m barrels; metals tonnes; grain m tonnes."); }
    } else if (!strcmp(d->report, "about")) {
        *title = "ABOUT";
        LINE("Desk Street Raider, a LyfeDesk toy.");
        LINE("A market game with its own companies and rules.");
        LINE("How to play: Help, Desk Street Raider HELP.");
    } else if (!strcmp(d->report, "settings")) {
        *title = "SETTINGS";
        LINE("Press to change. The look changes colours only.");
    } else if (!strncmp(d->report, "help", 4)) {
        *title = "HELP";      /* the pages come from help.pdl, in publish() */
    } else if (!strcmp(d->report, "setup")) {
        *title = "NEW GAME SETUP";
        LINE("For the next New Game. Type a number, or press a choice to step it."); LINE("It starts with %d of %d companies. 2 to 5 players in all.", d->next_n, d->all);
        if (d->years) LINE("This game: level %d, %d years.", d->level, d->years); else LINE("This game: level %d, no end year.", d->level);
    } else if (!strcmp(d->report, "names")) {      /* the reference asks for each player's name before a game */
        *title = "ENTER PLAYER NAMES"; LINE("5 to 20 characters each. They hold for the next New Game."); for (int k = 0; k < (d->su_hum < 1 ? 1 : d->su_hum); k++) LINE("Player %d: %s", k + 1, d->su_name[k][0] ? d->su_name[k] : "not named yet");
    } else if (!strcmp(d->report, "buy")) {
        static char t[64]; snprintf(t, sizeof(t), "BUY STOCK: %s", c->tick); *title = t;
        LINE("Price %s. You hold %lld of %lld shares.", money(c->price), c->held, c->shares);
        LINE("Cash %s buys at most %lld shares.", money(d->cash), tr_buyqty(d, d->pick, 0));
        LINE("With your credit of %s, at most %lld.", money(dsr_room(d)), tr_most(d, d->pick, 1));
        if (c->shorted) LINE("You are short %lld. Cover that before you buy.", c->shorted);
        if (c->kind == 3) LINE("Fund shares cost the market price and 1%%."); else LINE("Holding over 5%%, your companies' counted, takes a public offer.");
    } else if (!strncmp(d->report, "ask", 3)) {      /* the price impact, before the trade */
        int buy = d->report[3] == 'b', num = d->report[4] == 'n'; long long q, px; char v[40]; snprintf(v, sizeof(v), "%s%s-%lld", buy ? "buy" : "sell", num ? "n" : "", atoll(d->report + 4 + num));
        static char t[64]; snprintf(t, sizeof(t), "%s %s: CONFIRM", buy ? "BUY" : "SELL", c->tick); *title = t;
        if (dsr_quote(d, v, &q, &px) != (buy ? 'b' : 's')) LINE("That quote no longer holds. Choose the amount again.");
        else {
            long long gap = (buy ? px - c->price : c->price - px) * 1000 / c->price, total = buy ? dsr_cost(d, q, px) : dsr_proceeds(d, q, px);
            LINE(buy ? "Public tender offer for %lld shares." : "Selling a block of %lld shares.", q);
            LINE("Market %s.", money(c->price));
            LINE("Your price %s: %lld.%lld%% %s the market.", money(px), gap / 10, gap % 10, buy ? "over" : "under");
            LINE("%s %s with commission.", buy ? "You pay" : "You receive", money(total));
            LINE("The market price moves to %s.", money(buy ? c->price + (px - c->price) / 2 : px));
            LINE("Go ahead?");
        }
    } else if (!strcmp(d->report, "bid")) {
        *title = "TAKEOVER BID";
        if (!d->bid_co) LINE("No bid is waiting for your vote.");
        else {
            const DsrCo *A = &d->co[d->bid_by], *B = &d->co[d->bid_co - 1];
            LINE("%s offers its own stock for %s, %d%% over the market.", A->tick, B->tick, d->bid_prem);
            LINE("Trading in %s is halted. Vote in %lld days.", B->tick, d->bid_due - d->month * 30 - d->day);
            LINE("If it passes you get %s stock at your old cost, no tax now.", A->tick);
            LINE("Yes from all holders: %d%% if you vote yes, %d%% if no.", dsr_bidtally(d, 1), dsr_bidtally(d, 2));
            LINE("Your vote: %s. No vote counts as no.", d->bid_vote == 1 ? "YES" : d->bid_vote == 2 ? "NO" : "not cast");
        }
    } else if (!strcmp(d->report, "borrow")) {
        *title = "BORROW MONEY";
        LINE("You owe %s at %lld.%02lld%% a year.", money(d->debt), d->rate / 100, d->rate % 100);
        LINE("The bank will lend up to %s more.", money(dsr_room(d)));
    } else if (!strcmp(d->report, "repay")) {
        *title = "REPAY LOAN";
        LINE("You owe %s. Cash %s.", money(d->debt), money(d->cash));
    } else if (dsr_paged(d->report, "sell") >= 0) {
        *title = "SELL STOCK: press a company to look at it";
    } else if (!strcmp(d->report, "futures")) {
        *title = "LIST FUTURES CONTRACTS";
        int any = 0;
        for (int f = 0; f < DSR_NFUT * 4; f++) { long long n = tr_pos(d, f / 4, f % 4); if (!n) continue; any = 1; LINE("%s %s: %s %lld contract(s), now %s", dsr_kind[f / 4].name, tr_when(d->month / 3 * 3 + 2 + 3 * (f % 4)), n > 0 ? "long" : "short", llabs(n), money(d->ap[f / 4])); }
        if (!any) LINE("You have no futures contracts.");

        LINE("Buy or Sell: trade one contract; 5%% margin, 1%% fee.");
    } else if (!strcmp(d->report, "hedge")) {
        static char t[64]; snprintf(t, sizeof(t), "HEDGING: %s", c->tick); *title = t;
        int gk[2], way = 0, ng = dsr_hgoods(c, gk, &way);
        if (!dsr_control(d, c)) LINE("You need control of %s to tell it to hedge.", c->tick);
        else if (!ng) LINE("Its business depends on none of oil, gold, silver, wheat or corn.");
        else { LINE("%s", way < 0 ? "It sells these goods: selling futures hedges." : "It uses these goods: buying futures hedges.");
            for (int j = 0; j < ng; j++) { long long q = d->hg[d->pick][gk[j]]; LINE("%s: %s %lld lot(s), %s a lot", dsr_kind[gk[j]].name, q < 0 ? "short" : q ? "long" : "holds", llabs(q), money(dsr_hlot(d, gk[j]))); }
            LINE("Amount: %s. Cash %s. This quarter's result %s.", amt_words(d), money(c->cash), money(d->hpl[d->pick]));
            LINE("Margin 10%% to open, 5%% to keep. Ends with the quarter.");
            if (!d->w.on) LINE("Classic economy: earnings ignore prices, so this is a bet."); }
    } else if (!strcmp(d->report, "write")) {
        *title = "SELL OPTIONS SHORT: you are paid now";
        long long q = c->shares / 100 > 0 ? c->shares / 100 : 1;
        LINE("%s: on %lld shares, strike %s.", c->tick, tr_optq(d, d->pick, 0, 0), money(c->price)); (void)q;
        LINE("Short options now: %s. Limit: %s.", money(dsr_shortopts(d)), money(2 * dsr_adjworth(d)));
    } else if (!strcmp(d->report, "cwrite")) {
        static char t[64]; int a = dsr_actor(d); *title = "SELL OPTIONS FOR A COMPANY";
        if (a < 0) LINE("Select a company you control, then the one to write on.");
        else { snprintf(t, sizeof(t), "%s SELLS OPTIONS ON %s", d->co[a].tick, c->tick); *title = t;
            LINE("On %lld shares, strike %s.", d->amt == 5 ? d->typed : c->shares / 100 > 0 ? c->shares / 100 : 1, money(c->price));
            LINE("Uncovered now: %s. Limit: %s.", money(dsr_cnaked(d, a)), money(d->co[a].book * d->co[a].shares / 4)); }
    } else if (!strcmp(d->report, "options")) {
        *title = "LIST PUT AND CALL OPTIONS";
        int any = 0;
        for (int i = 0, k = 0; i < DSR_NESO && k < 3; i++) if (d->eso[i].on) { k++; any = 1; int wait = (int)(d->eso[i].vest - d->month);
            LINE("%s executive call %lld at %s, %s%d month(s), %s", d->co[d->eso[i].co].tick, d->eso[i].qty, money(d->eso[i].strike), wait > 0 ? "vests in " : "ends in ", wait > 0 ? wait : (int)(d->eso[i].exp - d->month), money(dsr_esoval(d, i))); }
        for (int i = 0; i < DSR_NOPT; i++) if (d->opt[i].on) { any = 1; LINE("%s %s%s strike %s, %lld month(s) left, %s %s", d->co[d->opt[i].co].tick, d->opt[i].qty < 0 ? "SHORT " : "", d->opt[i].put ? "put" : "call", money(d->opt[i].strike), d->opt[i].exp - d->month, d->opt[i].qty < 0 ? "costs to close" : "worth", money(d->opt[i].qty < 0 ? -dsr_optval(d, i) : dsr_optval(d, i))); }
        if (!any) LINE("You have no options.");

        LINE("Buy them under Buy or Sell; exercise under Other Trans.");
    } else if (!strcmp(d->report, "forsale")) {
        *title = "FOR SALE ITEMS (all at a 5% discount)";
        int s = 0; for (int i = 0; i < d->n; i++) s += dsr_control(d, c) && !dsr_sellwhy(d, d->pick, i);
        if (s) LINE("%d compan%s would sell business assets to %s.", s, s == 1 ? "y" : "ies", c->tick);
        else LINE("Nobody sells business assets to %s now. A company you control buys in its own industry.", c->tick);
        for (int i = 0; i < d->n; i++) { if (d->co[i].ofq) LINE("You offer %lld %s, until the quarter ends.", d->co[i].ofq, d->co[i].tick); if (d->co[i].aof) LINE("%s offers assets costing %s.", d->co[i].tick, money(d->co[i].aof)); }

    } else if (!strcmp(d->report, "holders")) {
        *title = "LIST SHAREHOLDERS";
        LINE("%s (%s): %lld shares, cash %s", c->name, c->tick, c->shares, money(c->cash));
        LINE("You: %lld shares (%lld%%)", c->held, c->shares ? c->held * 100 / c->shares : 0);
        if (c->bonds) LINE("Bonds %d.%02d%%, %s issued, priced %lld%% of par, you hold %s", (int)(c->coupon / 100), (int)(c->coupon % 100), money(c->bonds), dsr_bondpx(d, c), money(c->mybonds));
        for (int i = 0; i < d->n; i++) if (d->co[i].own[d->pick]) LINE("%s: %lld shares (%lld%%)", d->co[i].tick, d->co[i].own[d->pick], d->co[i].own[d->pick] * 100 / c->shares);
        for (int b = 0; b < DSR_BOTS; b++) if (c->bot[b]) LINE("%s: %lld shares (%lld%%)", dsr_slotname(d, b), c->bot[b], c->bot[b] * 100 / c->shares);
        LINE("Public: %lld shares (%lld%%)", c->shares - c->held - dsr_botheld(c), c->shares ? (c->shares - c->held - dsr_botheld(c)) * 100 / c->shares : 0);
        LINE("%s", c->ceo ? "You are chief executive." : dsr_control(d, c) ? "You control this company." : "Nobody holds control.");
    } else if (!strcmp(d->report, "corps")) {
        *title = "MY CORPORATIONS";
        for (int i = 0; i < d->n; i++) { const DsrCo *m = &d->co[i]; if (dsr_control(d, m)) LINE("%s  %s  price %s  dividend %d.%02d%s", m->tick, m->name, money(m->price), m->div / 100, m->div % 100, m->ceo ? "  (CEO)" : ""); }
        if (!n) LINE("You control no company yet. Buy 20%% of one.");
        else LINE("Dividends received so far: %s", money(d->paid_out));
    } else if (!strcmp(d->report, "finance") || !strcmp(d->report, "other")) {
        static char t[96]; snprintf(t, sizeof(t), "%s: %s", d->report[0] == 'f' ? "FINANCING TRANSACTIONS" : "OTHER TRANSACTIONS", c->tick); *title = t;
        if (d->who && d->report[0] == 'f') *title = "FINANCING TRANSACTIONS (you)";
        if (!dsr_control(d, c)) LINE("%s is not controlled by you.", c->name);
    } else if (!strcmp(d->report, "manage")) {

        static char t[96]; if (d->who) { *title = "MANAGEMENT (you)"; LINE("Selected company: %s, %s.", c->tick, c->ceo ? "you are its chief executive" : dsr_control(d, c) ? "you control it" : "you do not control it"); return n; }
        snprintf(t, sizeof(t), "MANAGEMENT: %s, you hold %lld%%%s", c->tick, c->shares ? c->held * 100 / c->shares : 0, c->ceo ? ", chief executive" : ""); *title = t;
    } else if (!strcmp(d->report, "loans")) {
        static char t[96]; snprintf(t, sizeof(t), "%s: %s", c->kind == 1 ? "BANK LOANS" : c->kind == 2 ? "INSURER INVESTMENTS" : "LOANS", c->tick); *title = t;
        if (c->kind == 1) {
            LINE("Business %s   Consumer %s", money(c->loan[0]), money(c->loan[1]));
            LINE("Mortgage %s   Subprime %s", money(c->loan[2]), money(c->loan[3]));
            LINE("Deposits %s   Owed to banks %s", money(c->dep), money(dsr_interbank(c)));
        } else if (c->kind == 2) {
            LINE("Policy reserves %s", money(c->dep));
            LINE("Subprime securities %s", money(c->loan[3]));
        } else LINE("%s is not a bank or an insurer.", c->name);
    } else if (dsr_paged(d->report, "lbuy") >= 0 || dsr_paged(d->report, "lsell") >= 0 || dsr_paged(d->report, "lcall") >= 0 || dsr_paged(d->report, "lfreeze") >= 0) {
        static char t[96]; snprintf(t, sizeof(t), "%s: %s", d->report[1] == 'b' ? "LOANS OFFERED FOR SALE" : d->report[1] == 's' ? "SELL A BUSINESS LOAN" : d->report[1] == 'c' ? "CALL IN A LOAN (up to 50%)" : "FREEZE OR UNFREEZE", c->tick); *title = t;
        if (c->kind != 1 || !dsr_control(d, c)) LINE("Only a bank you control can do this. %s is not one.", c->tick);
        else LINE("Loans are listed below. None listed means none qualify.");
    } else if (!strcmp(d->report, "goods")) {
        *title = "TRADE COMMODITIES AND GOVERNMENT BONDS";
    } else if (!strcmp(d->report, "opt")) {
        *title = "OPTIONS: 1 percent of the shares, at today's price";
    } else if (!strcmp(d->report, "fut")) {
        *title = "TRADE FUTURES: one contract a press, 5 percent margin";
    } else if (!strncmp(d->report, "list", 4)) {
        static char t[64]; char ind[NIG][20]; int num[NIG], n_ind = dsr_inds(d, ind, num), k = d->report[4] ? atoi(d->report + 4) : -1;
        *title = "SELECT A CORPORATION";
        if (k >= 0 && k < n_ind) { snprintf(t, sizeof(t), "SELECT: %s (%d)", ind[k], num[k]); *title = t; LINE("Press a company to select it."); }
        else LINE("Pick an industry. %d companies.", d->n);
    } else if (!strcmp(d->report, "trade")) {
        *title = "BUY / SELL TRANSACTIONS";
        LINE("Buying power, cash and credit: %s", money(d->cash + dsr_room(d)));
        if (d->debt > 0) LINE("You owe %s.", money(d->debt));
        LINE("%s: price %s, book value %s.", d->co[d->pick].tick, money(d->co[d->pick].price), money(d->co[d->pick].book));
        if (d->co[d->pick].held) LINE("You hold %lld shares of it.", d->co[d->pick].held);
    } else return -1;
#undef LINE
    return n;
}

/* Everything the window shows about money and companies is replayed from state/ledger.txt (dsr_core.h); nothing here is stored. */
/* Classic: the window colour and the colour of the notes for each menu, as seen in the reference game; "" = the plain black box */
static const char *win_colour(const char *r, int is_sh, int is_mn, const char **pane) {
    static const struct { const char *r, *w, *p; } k[] = {{"trade", "mc-red", ""}, {"market", "mc-grey", "pn-cyan"}, {"manage", "mc-navy", "pn-cyan"}, {"finance", "mc-green", "pn-cream"}, {"other", "", "pn-yel"}, {"misc", "mc-pale", "pn-yel"},
        {"entity", "mc-teal", "pn-cream"}, {"player", "mc-teal", "pn-cream"}, {"govb", "mc-green", ""}, {"search", "mc-pale", ""}, {0, 0, 0}};
    *pane = ""; for (int i = 0; k[i].r; i++) if (!strcmp(r, k[i].r)) { *pane = k[i].p; return k[i].w; }
    return is_sh ? "mc-navy" : is_mn ? "mc-pale" : "";
}
static char pop_head[32]; static char pop_report[64]; static int pop_small, pop_big;      /* what the second window should show now ("" = closed) */
/* cents as millions with two decimals, the way the reference desk writes money on its balance sheet */
static const char *mil(long long cents) {
    static char b[32][32]; static int k; char *o = b[k = (k + 1) % 32], whole[24];
    long long h = (llabs(cents) + 500000) / 1000000; snprintf(whole, sizeof whole, "%lld", h / 100);
    int n = (int)strlen(whole), j = 0; if (cents < 0 && h) o[j++] = '-';
    for (int i = 0; i < n; i++) { if (i && (n - i) % 3 == 0) o[j++] = ','; o[j++] = whole[i]; }
    snprintf(o + j, 32 - j, ".%02lld", h % 100); return o;
}
static const char *longdate(long long month, int day) {
    static const char *const m[12] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
    static char b[32][48]; static int k; k = (k + 1) % 32; snprintf(b[k], sizeof b[k], "%s %d, %lld", m[month % 12], day, 2027 + month / 12); return b[k];
}
/* what each menu form says beside its buttons; the wording is ours */
static const char *advice(const char *r) {
    static const char *const t[][2] = {
        {"trade", "Press a button at the right to trade. With a company you control on the desk, it trades with its own cash; press Player to trade for yourself."},
        {"finance", "Ways to raise or return money. Starting a company is yours; offerings, bonds, liquidation and spin-off act on the selected company."},
        {"manage", "Run the selected company: who leads it, what it pays out, what it spends and how fast it grows. Most of these need control."},
        {"other", "Lawsuits, rumours, options, loans, swaps and items for sale."},
        {"misc", "Loans, splits, a new name, offers to sell and tax paid early. These use no transaction."},
        {"market", "Research on the whole market and on the industry picked on the desk. Reading uses no transaction."},
        {"entity", "Research on the selected company. Reading uses no transaction."},
        {"player", "Research on your own holdings. Reading uses no transaction."}};
    for (unsigned i = 0; i < sizeof t / sizeof *t; i++) if (!strcmp(r, t[i][0])) return t[i][1];
    return "";
}
/* the notes beside a research menu: the market commentary for General, the company's or your own notes for Entity Info. Every line is worked out from the game's figures */
static int corp_notes(const Dsr *d, char out[8][128]);
static int form_notes(const Dsr *d, char out[8][128]) {
    if (!strcmp(d->report, "manage")) return corp_notes(d, out);
    static Dsr t; const char *title = ""; int n = 0;
    if (!strcmp(d->report, "entity") || !strcmp(d->report, "player")) { t = *d; snprintf(t.report, sizeof t.report, "%s", d->report[0] == 'e' ? "enotes" : "pnotes"); return report_lines(&t, out, &title); }
    if (strcmp(d->report, "market")) return 0;
    t = *d; dsr_econnote(&t, 0); int a = t.ne - 1, b = a >= 3 ? a - 3 : 0; if (a < 0) return 0;
    static const char *const good[5] = {"Crude", "Gold", "Silver", "Wheat", "Corn"};
#define MOVE(k) (t.eh[k][b] ? (t.eh[k][a] - t.eh[k][b]) * 1000 / llabs(t.eh[k][b]) : 0)
    snprintf(out[n++], 128, "DAILY MARKET COMMENTARY: %s", longdate(d->month, d->day + 1));
    long long i = MOVE(0), r = t.eh[2][a] - t.eh[2][b], g = t.eh[5][a];
    snprintf(out[n++], 128, "Stocks are %s over three months, the index %s%lld.%lld%%.", i > 0 ? "higher" : i < 0 ? "lower" : "unchanged", i < 0 ? "-" : "+", llabs(i) / 10, llabs(i) % 10);
    snprintf(out[n++], 128, "The prime rate has %s and stands at %lld.%02lld%%.", r > 0 ? "risen" : r < 0 ? "fallen" : "not moved", d->rate / 100, d->rate % 100);
    snprintf(out[n++], 128, "The economy is %s.", g > 0 ? "growing" : g < 0 ? "shrinking" : "flat");
    int up = 0, dn = 0; for (int k = 1; k < 5; k++) { if (MOVE(6 + k) > MOVE(6 + up)) up = k; if (MOVE(6 + k) < MOVE(6 + dn)) dn = k; }
    if (up != dn) snprintf(out[n++], 128, "%s did best of the commodities and %s did worst.", good[up], good[dn]);
    const char *ig = d->co[ind_rep(d)].ind; const DsrCo *hi = NULL, *lo = NULL;      /* cheapest and dearest of the chosen industry against book value */
    for (int k = 0; k < d->n; k++) { const DsrCo *c = &d->co[k]; if (!c->shares || c->book <= 0 || strcmp(c->ind, ig)) continue;
        if (!lo || c->price * lo->book < lo->price * c->book) lo = c;
        if (!hi || c->price * hi->book > hi->price * c->book) hi = c; }
    if (lo && hi && lo != hi) snprintf(out[n++], 128, "In %s, %s trades at %lld%% of book value and %s at %lld%%.", ig, lo->tick, lo->price * 100 / lo->book, hi->tick, hi->price * 100 / hi->book);
#undef MOVE
    return n;
}
#include "dsr_sheets.h"
#include "dsr_menus.h"
#include "dsr_look.h"
static void publish(const char *pkg) {
    static Dsr d; static char body[PB * 5]; char path[PB];
    if (!dsr_load(pkg, &d)) return;
    if (d.hold) snprintf(d.report, sizeof d.report, "turnof");      /* the notice of a new turn stands before any window */
    int shpage = 1; { char *pl = strchr(d.report, '+'); if (pl) { shpage = atoi(pl + 1); *pl = 0; if (shpage < 1) shpage = 1; } }      /* page 2 and on of a long sheet */
    if (!d.report[0] && dsr_gameover(&d) && !d.iq_seen) snprintf(d.report, sizeof(d.report), "ahead");      /* the end of a game shows the standings, until the assessment after them was read */
    clk_on = d.on; clk_speed = d.speed; clk_day = d.day; clk_month = d.month;
    const DsrCo *c = &d.co[d.pick];
    size_t off = (size_t)snprintf(body, sizeof(body), "month=%lld\ncash=%s\ndebt=%s\nworth=%s\n", d.month, money(d.cash), money(d.debt), money(dsr_worth(&d)));
    {   long long cr = d.who ? dsr_room(&d) : dsr_coroom(&d, c), so = dsr_shortopts(&d), w = dsr_worth(&d);
        off += (size_t)snprintf(body + off, sizeof(body) - off, "room=%s%s\n", cr > 0 ? in_unit(unit_of(cr), cr) : "Zero", cr > 0 ? unit_mark[unit_of(cr)] : "");
        int u = unit_of(w + d.debt + so > d.debt + so ? w + d.debt + so : d.debt + so); off += (size_t)snprintf(body + off, sizeof(body) - off, "bal_unit=%s\n", unit_word[u]);
        off += (size_t)snprintf(body + off, sizeof(body) - off, "m_cash=%s\nm_other=%s\nm_assets=%s\nm_debt=%s\nm_worth=%s\n", in_unit(u, d.cash), in_unit(u, w + d.debt + so - d.cash), in_unit(u, w + d.debt + so), in_unit(u, -(d.debt + so)), in_unit(u, w)); }
    {
        long long held = 0, sum = 0; int cheap = 0; char tape[400]; make_tape(&d, tape, sizeof tape);
        for (int i = 0; i < d.n; i++) {
            held += d.co[i].held * d.co[i].price; sum += d.co[i].book ? d.co[i].price * 100 / d.co[i].book : 0; cheap += dsr_cheap(&d, &d.co[i]);
        }
        off += (size_t)snprintf(body + off, sizeof(body) - off, "show_so=%d\nshortopts=%s\n", dsr_shortopts(&d) > 0, money(dsr_shortopts(&d)));
        off += (size_t)snprintf(body + off, sizeof(body) - off, "holdings=%s\nassets=%s\navg_ratio=%lld\nn_cheap=%d\nrate=%s\nfee=%lld.%lld\ntape=%s\n", money(dsr_worth(&d) + d.debt + dsr_shortopts(&d) - d.cash), money(dsr_worth(&d) + d.debt + dsr_shortopts(&d)),      /* everything you own: shares, goods, bonds, options, advances */ d.n ? sum / d.n : 0, cheap, money(d.rate), d.fee / 10, d.fee % 10, tape);
    }
    off += (size_t)snprintf(body + off, sizeof(body) - off, "dz=%s\nsz=%s\nzi=%s\nbxn=%lld\ntc=%s\nsize_label=%s\n", d.mid ? "mid" : "big", d.mid || !strcmp(d.report, "trade") ? "mid" : "", d.mid ? "m" : "", d.opens % 1000, d.mid || !strcmp(d.report, "trade") ? "" : "tall-cells",      /* Buy / Sell has 26 rows: at the big size only the smaller words fit */
         d.mid ? "Bigger" : "Smaller");
    { static const int len[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; int mon = (int)(d.month % 12), day = d.day + 1 > len[mon] ? len[mon] : d.day + 1;      /* calendar months, from the ledger */
      off += (size_t)snprintf(body + off, sizeof(body) - off, "gamedate=%lld-%02d-%02d\n", 2027 + d.month / 12, mon + 1, day);
      off += (size_t)snprintf(body + off, sizeof(body) - off, "dt_line=Date: %s", longdate(d.month, day));
      if (d.years > 0) off += (size_t)snprintf(body + off, sizeof(body) - off, " - Ends in %lld", 2027 + (long long)d.years);
      off += (size_t)snprintf(body + off, sizeof(body) - off, "\nearn_line=Next Earnings Release Date: %s\n", dsr_gameover(&d) ? "N/A" : longdate((d.month / 3 + 1) * 3, 1)); }
    off += (size_t)snprintf(body + off, sizeof(body) - off, "moves_left=%lld\n", d.max_moves > 0 && !d.out ? d.max_moves - d.moves : 0);
    off += (size_t)snprintf(body + off, sizeof(body) - off, "me_name=%s\n", d.hum > 1 ? dsr_pname(&d, d.seat) : "you");
    if (d.hum > 1) off += (size_t)snprintf(body + off, sizeof(body) - off, d.out ? "moves_line=%s is out of the game\n" : d.max_moves > 0 ? "moves_line=%s: %lld transactions left\n" : "moves_line=The turn of %s\n", dsr_pname(&d, d.seat), d.max_moves - d.moves); else off += (size_t)snprintf(body + off, sizeof(body) - off, "moves_line=Transactions Remaining:  %lld\n", d.max_moves > 0 && !d.out ? d.max_moves - d.moves : 0);
    off += (size_t)snprintf(body + off, sizeof(body) - off, "show_ay=%d\nay_act=%s%s-%lld\nshow_bv=%d\nshow_bm=%d\n", !strncmp(d.report, "ask", 3), d.report[3] == 'b' ? "buy" : "sell", !strncmp(d.report, "ask", 3) && d.report[4] == 'n' ? "n" : "", !strncmp(d.report, "ask", 3) ? atoll(d.report + 4 + (d.report[4] == 'n')) : 0LL, !strcmp(d.report, "bid") && d.bid_co, !strcmp(d.report, "misc") && d.bid_co);
    off += (size_t)snprintf(body + off, sizeof(body) - off, "show_po=%d\n", !strcmp(d.report, "private"));
    off += (size_t)snprintf(body + off, sizeof(body) - off, "show_lq=%d\n", !strcmp(d.report, "liquidate") && dsr_control(&d, c));
    off += (size_t)snprintf(body + off, sizeof(body) - off, "show_oc=%d\n", !strcmp(d.report, "other") && !d.who && dsr_control(&d, c));
    { int ce = 0; while (ce < d.n && !d.co[ce].ceo) ce++;      /* the button names the company you lead; greenmail needs no second company when the one on screen is yours */
      off += (size_t)snprintf(body + off, sizeof(body) - off, "elect_of=%s%s\nceo_of=%s%s\nshow_t1=%d\nshow_t2=%d\n", d.who ? "" : " of ", d.who ? "" : c->tick, ce < d.n ? " of " : "", ce < d.n ? d.co[ce].tick : "", !strcmp(d.report, "trade") && !d.who && dsr_control(&d, c), !strcmp(d.report, "trade") && (d.who || !dsr_control(&d, c)));      /* a company you control has its own list, as in the reference game */ }
    { int af = 0; if (!strcmp(d.report, "manage") && dsr_control(&d, c) && dsr_advises(&d, c)) for (int i = 0; i < d.n && !af; i++) if (d.co[i].kind == 3 && !strcmp(d.co[i].adviser, c->tick)) af = d.co[i].afee;
      off += (size_t)snprintf(body + off, sizeof(body) - off, "show_af=%d\nafee=%d.%d%%\n", af > 0, af / 10, af % 10); }
    { int z[6] = {1, 2, 5, d.base, DSR_SET2, d.all}, nz = 0;      /* the Companies menu: counts for the next new game, the current one marked */
      for (int i = 0; i < 6; i++) { if (z[i] < 1 || z[i] > d.all || (nz && z[i] <= z[nz - 1])) continue; z[nz] = z[i];
          off += (size_t)snprintf(body + off, sizeof(body) - off, "z_%d_n=%d\nz_%d_label=%s%d for the next game\n", nz, z[nz], nz, z[nz] == d.next_n ? "* " : "", z[nz]); nz++; }
      off += (size_t)snprintf(body + off, sizeof(body) - off, "n_sizes=%d\n", nz); }
    off += (size_t)snprintf(body + off, sizeof(body) - off, "show_fl=%d\nshow_sa=%d\nshow_og=%d\n", !strcmp(d.report, "file"), !strncmp(d.report, "saveas", 6), !strncmp(d.report, "opengame", 8));
    off += (size_t)snprintf(body + off, sizeof(body) - off, "show_wl=%d\nshow_nw=%d\nshow_qt=%d\n", !strcmp(d.report, "welcome"), !strcmp(d.report, "start"), !strcmp(d.report, "quit"));
    int sp0 = !strncmp(d.report, "saveas", 6) ? atoi(d.report + 6) : !strncmp(d.report, "opengame", 8) ? atoi(d.report + 8) : 0; if (sp0 < 0 || sp0 > 6) sp0 = 0;      /* fifty numbers, eight a page */
    off += (size_t)snprintf(body + off, sizeof(body) - off, "sa_next=report-saveas%d\nog_next=report-opengame%d\n", (sp0 + 1) % 7, (sp0 + 1) % 7);
    for (int k = 1; k <= 8; k++) {      /* each number says when it was saved */
        char sp[PB], when[32] = "empty"; struct stat ss; int g = sp0 * 8 + k; snprintf(sp, sizeof(sp), "%s/state/saves/game%d.txt", pkg, g);
        if (!stat(sp, &ss)) { time_t t = ss.st_mtime; strftime(when, sizeof(when), "%m-%d %H:%M", localtime(&t)); }
        off += (size_t)snprintf(body + off, sizeof(body) - off, "slot%d=%s%.0d%s%s\nsn%d=%d\n", k, g > 50 ? "-" : "Game ", g > 50 ? 0 : g, g > 50 ? "" : "  ", g > 50 ? "" : when, k, g);
    }
    off += (size_t)snprintf(body + off, sizeof(body) - off, "show_sw=%d\nshow_fi=%d\nshow_fc=%d\nshow_ot=%d\n", !strcmp(d.report, "swaps"), !strcmp(d.report, "finance"), !strcmp(d.report, "finance") && !d.who && dsr_control(&d, c), !strcmp(d.report, "other"));
    off += (size_t)snprintf(body + off, sizeof(body) - off, "show_wr=%d\nshow_ab=%d\nab_l=%s\n", !strcmp(d.report, "write"), !strcmp(d.report, "write") || (!strcmp(d.report, "cwrite") && dsr_actor(&d) >= 0) || (!strcmp(d.report, "hedge") && dsr_control(&d, c)), !strcmp(d.report, "hedge") ? "How many lots? " : "How many shares? ");
    off += (size_t)snprintf(body + off, sizeof(body) - off, "show_bc=%d\n", !strcmp(d.report, "trade") && !d.who);      /* what only a company can do: hidden while you are the active entity */
    { int gk[2], way = 0, ng = !strcmp(d.report, "hedge") && dsr_control(&d, c) ? dsr_hgoods(c, gk, &way) : 0; int on[DSR_NFUT] = {0}; for (int j = 0; j < ng; j++) on[gk[j]] = 1;
      off += (size_t)snprintf(body + off, sizeof(body) - off, "show_hg=%d\nshow_h0=%d\nshow_h1=%d\nshow_h2=%d\nshow_h3=%d\nshow_h4=%d\n", ng > 0, on[0], on[1], on[2], on[3], on[4]); }
    off += (size_t)snprintf(body + off, sizeof(body) - off, "sh_ok=%s\n", !strcmp(d.report, "bankrupt") || (dsr_gameover(&d) && !strcmp(d.report, "ahead")) ? "iq" : "off");      /* the end of a game is followed by the assessment */
    off += (size_t)snprintf(body + off, sizeof(body) - off, "show_cw=%d\n", !strcmp(d.report, "cwrite") && dsr_actor(&d) >= 0);
    off += (size_t)snprintf(body + off, sizeof(body) - off, "show_bk=%d\nshow_in=%d\nshow_fs=%d\nshow_gd=%d\nshow_op=%d\nshow_fu=%d\nshow_bs=%d\nshow_mg=%d\ndiv=%d.%02d\nprod=%d\ngrowth=%d\n", !strcmp(d.report, "loans") && c->kind == 1 && dsr_control(&d, c), !strcmp(d.report, "loans") && c->kind == 2 && dsr_control(&d, c), !strcmp(d.report, "forsale"), 0, 0, !strcmp(d.report, "fut"), !strcmp(d.report, "trade"), !strcmp(d.report, "manage") && d.who, c->div / 100, c->div % 100, c->prod, c->growth);
    for (int k = 0; k < DSR_NA; k++) off += (size_t)snprintf(body + off, sizeof(body) - off, "a%d_px=%s\na%d_buy=Buy %lld %s\na%d_sell=Sell (%lld held)\n", k, money(d.ap[k]), k, dsr_kind[k].lot, dsr_kind[k].name, k, d.ah[k]);
    {      /* the Sell Stock list: one button per holding, with how far up or down it is */
        {   /* new game setup */
            static const char *const amts[5] = {"1 lot", "10 lots", "a quarter", "half", "all"};
            if (d.amt == 5) off += (size_t)snprintf(body + off, sizeof(body) - off, "amt_name=typed %lld\n", d.typed);
            else off += (size_t)snprintf(body + off, sizeof(body) - off, "amt_name=%s\n", amts[d.amt]);
            off += (size_t)snprintf(body + off, sizeof(body) - off, "show_su=%d\n", !strcmp(d.report, "setup"));
            if (d.su_bots < 0) off += (size_t)snprintf(body + off, sizeof(body) - off, "su_p=default\n"); else off += (size_t)snprintf(body + off, sizeof(body) - off, "su_p=%d\n", d.su_bots);
            {   int h = d.su_hum < 1 ? 1 : d.su_hum, nm = !strcmp(d.report, "names"); off += (size_t)snprintf(body + off, sizeof(body) - off, "su_h=%d\nshow_pn=%d\nn_pn=%d\n", h, nm, nm ? h : 0);
                for (int k = 0; k < h; k++) off += (size_t)snprintf(body + off, sizeof(body) - off, "pn_%d_i=%d\n", k, k + 1); }
            off += (size_t)snprintf(body + off, sizeof(body) - off, "su_c=%s\n", d.su_cash ? money(d.su_cash) : "default");
            if (d.su_years) off += (size_t)snprintf(body + off, sizeof(body) - off, "su_y=%d years\n", d.su_years); else off += (size_t)snprintf(body + off, sizeof(body) - off, "su_y=no end\n");
            off += (size_t)snprintf(body + off, sizeof(body) - off, "su_l=%d\n", d.su_level ? d.su_level : 1);
        }
        {   /* choosing how much: each button says the shares and what they cost */
            static const int pct[6] = {1, 5, 10, 25, 50, 0}; DsrCo *pc = &d.co[d.pick];
            off += (size_t)snprintf(body + off, sizeof(body) - off, "show_by=%d\nshow_bw=%d\nshow_rp=%d\nshow_ts=%d\n", !strcmp(d.report, "buy"), !strcmp(d.report, "borrow"), !strcmp(d.report, "repay"), dsr_paged(d.report, "sell") >= 0);
            for (int k = 0; k < 6; k++) { long long q = tr_buyqty(&d, d.pick, pct[k]), v = q ? dsr_cost(&d, q, tr_buypx(&d, d.pick, q)) : 0; char name[8];
                if (pct[k]) snprintf(name, sizeof(name), "%d%%", pct[k]); else snprintf(name, sizeof(name), "Cash");
                off += (size_t)snprintf(body + off, sizeof(body) - off, "by%d=%s: %lld for %s\n", pct[k], name, q, money(v)); }
            long long room = dsr_room(&d), most = d.debt < d.cash ? d.debt : d.cash;
            for (int k = 25; k <= 100; k = k == 25 ? 50 : k == 50 ? 100 : 101) {
                off += (size_t)snprintf(body + off, sizeof(body) - off, "bw%d=%d%%: %s\n", k, k, money(room * k / 100));
                off += (size_t)snprintf(body + off, sizeof(body) - off, "rp%d=%d%%: %s\n", k, k, money(most * k / 100));
                off += (size_t)snprintf(body + off, sizeof(body) - off, "sl%d=Sell %d%%: %lld\n", k, k, pc->held * k / 100); }
        }
        more_base = ""; more_page = more_pages = 0;
        int sell = dsr_paged(d.report, "sell") >= 0, ns = 0, all = 0, pg = sell ? dsr_paged(d.report, "sell") : 0;
        for (int i = 0; sell && i < d.n; i++) all += d.co[i].held > 0;
        if (sell && all > 4) { pg %= (all + 3) / 4; more_base = "sell"; more_page = pg; more_pages = (all + 3) / 4; } else pg = 0;
        for (int i = 0, at = 0; sell && i < d.n && ns < 4 && off < sizeof(body) - 256; i++) {
            const DsrCo *m = &d.co[i]; if (!m->held || at++ < pg * 4) continue;
            off += (size_t)snprintf(body + off, sizeof(body) - off, "sl_%d_tick=%s\nsl_%d_label=%s%s  %lld shares at %s  %s\n", ns, m->tick, ns, i == d.pick ? "> " : "", m->tick, m->held, money(m->price), pct(m->held * m->price, m->paid));
            ns++;
        }
        off += (size_t)snprintf(body + off, sizeof(body) - off, "n_sl=%d\nshow_sl=%d\n", ns, sell);
    }
        {      /* a bank's named loans: the list to buy from, sell, call in or freeze */
        int mode = 0, pg = 0, n = 0, me = d.pick, all = 0; const char *lbase = NULL;
        for (int k = 0; k < 4; k++) { static const char *const nm[4] = {"lbuy", "lsell", "lcall", "lfreeze"}; if (dsr_paged(d.report, nm[k]) >= 0) { mode = "BSCF"[k]; lbase = nm[k]; pg = dsr_paged(d.report, nm[k]); } }
        int can = mode && c->kind == 1 && dsr_control(&d, c);
        for (int i = 0; can && i < d.n; i++) { const DsrCo *m = &d.co[i]; all += !m->kind && m->shares && (mode == 'B' ? m->lby != me : m->lby == me); }
        int folk = can && (mode == 'C' || mode == 'F'); for (int k = 0; folk && k < d.hum; k++) all += dsr_borrows(&d, me, k);      /* the other players come first */
        if (all > 5) { pg %= (all + 4) / 5; more_base = lbase; more_page = pg; more_pages = (all + 4) / 5; } else pg = 0;
        int at = 0; for (int k = 0; folk && k < d.hum && n < 5; k++) if (dsr_borrows(&d, me, k) && at++ >= pg * 5) { off += (size_t)snprintf(body + off, sizeof(body) - off, "ln_%d_act=pl-%c-%d\nln_%d_label=%s  %s  (player)%s\n", n, mode, k + 1, n, dsr_pname(&d, k), money(d.seats[k].debt), dsr_isiced(&d, me, k) ? "  FROZEN" : ""); n++; }
        for (int i = 0; can && i < d.n && n < 5 && off < sizeof(body) - 256; i++) {
            const DsrCo *m = &d.co[i]; if (m->kind || !m->shares || (mode == 'B' ? m->lby == me : m->lby != me) || at++ < pg * 5) continue;
            long long amt = mode == 'B' ? dsr_offered(m) : m->lent, r = d.rate + dsr_spread(m); char a[32];
            snprintf(a, sizeof(a), "%s", money(amt));
            off += (size_t)snprintf(body + off, sizeof(body) - off, "ln_%d_act=nl-%c-%s\nln_%d_label=%s  %s  %s  %lld.%02lld%%%s%s\n", n, mode, m->tick, n, m->tick, a, dsr_rating(m), r / 100, r % 100, mode == 'B' ? "  offer " : m->frozen ? "  FROZEN" : "", mode == 'B' ? money(amt * dsr_loanpct(m) / 100) : "");
            n++;
        }
        off += (size_t)snprintf(body + off, sizeof(body) - off, "n_ln=%d\nshow_bo=%d\n", n, !strcmp(d.report, "other") && c->kind == 1 && !d.who && dsr_control(&d, c));
    }
    off += (size_t)snprintf(body + off, sizeof(body) - off, "show_more=%d\nmore_act=report-%sp%d\nmore_label=More (page %d of %d)\n", more_pages > 1, more_base, more_pages > 1 ? (more_page + 1) % more_pages : 0, more_page + 1, more_pages);
    {      /* Help: the pages in help.pdl. report "help" is the list of topics, "help<N>" is page N */
        int h = !strncmp(d.report, "help", 4), page = h ? atoi(d.report + 4) : 0, np = 0, nt = 0, nl = 0, shown = 0; char ln[200], path[2200], topic[64] = "", title[96] = "HELP: choose a topic", text[6][128];
        snprintf(path, sizeof(path), "%s/help.pdl", pkg); FILE *f = h ? fopen(path, "r") : NULL;
        while (f && fgets(ln, sizeof(ln), f) && off < sizeof(body) - 512) {
            ln[strcspn(ln, "\r\n")] = 0;
            if (!strncmp(ln, "TOPIC | ", 8)) { snprintf(topic, sizeof(topic), "%s", ln + 8); nt++; np++; off += (size_t)snprintf(body + off, sizeof(body) - off, "h%d=%s\nh%d_act=report-help%d\n", nt, topic, nt, np); }
            else if (!strncmp(ln, "PAGE", 4)) np++;
            else if (!strncmp(ln, "LINE | ", 7) && np == page && nl < 6) snprintf(text[nl++], 128, "%s", ln + 7);
            else continue;
            if (np == page && page && !shown) { shown = 1; snprintf(title, sizeof(title), "HELP: %s", topic); }
        }
        if (f) fclose(f);
        if (h) {
            if (!page) snprintf(text[nl++], 128, "Press a topic's number for instructions.");
            off += (size_t)snprintf(body + off, sizeof(body) - off, "news_title=%s\npop_title=%s\nn_news=%d\n", title, title, nl); snprintf(pop_head, sizeof pop_head, "%.31s", title);
            for (int i = 0; i < nl; i++) off += (size_t)snprintf(body + off, sizeof(body) - off, "news_%d_row=%s\n", i, text[i]);
        }
        off += (size_t)snprintf(body + off, sizeof(body) - off, "show_hm=%d\nshow_hp=%d\nhp_next=report-help%d\n", h && !page, h && page, page < np ? page + 1 : 1);
    }
    static const char *const looks[4] = {"Classic", "Night", "Paper", "Soft grey"}, *const cls[4] = {"classic", "night", "paper", "soft"};
    {      /* the database search: its eight tests and the companies that pass them */
        static const char *const nm[DSR_NFLT] = {"Return on equity", "P/E at most", "Price/book at most", "Yield at least", "Market value", "Earnings up", "Credit at least", "Has bonds", "Value at most", "Management", "Analyst", "Hide not traded", "Next qtr up", "Supply/demand up"};
        int on = !strcmp(d.report, "search"), res = dsr_paged(d.report, "results") >= 0, n = 0;
        if (on) {      /* the reference's screen: a check box, the test in words, and its limit in a box or a Change button */
            static const struct { int k, how; const char *t; } q[12] = {{0, 1, "High Return on Equity (at least x%)"}, {1, 1, "Low P/E Ratio: P/E less than"}, {2, 1, "Stock Price less than x% of Net Worth"}, {3, 1, "Dividend Yield is x% or more"}, {4, 1, "Min/Max Market Value (dollars)"}, {12, 1, "Earnings up Next Quarter by x% or more"}, {5, 2, "Earnings up Last 1, 2, 3 Years"}, {9, 2, "Management Rated at least"}, {6, 2, "Credit Rating is at least"}, {10, 2, "Analyst Rating is"}, {13, 0, "Industry Supply/Demand Improving"}, {11, 0, "Hide Stock Not Publicly Traded"}};
            static const char *const cr[4] = {"", "BBB", "A", "AAA"}; int n1 = 0, all = 0; (void)nm; for (int i = 0; i < d.n; i++) all += dsr_match(&d, &d.co[i]) != 0;
            for (int i = 0; i < 13; i++) { int k = i < 12 ? q[i].k : 7, how = i < 12 ? q[i].how : 0, v = d.flt[k] ? dsr_fv(&d, k) : dsr_flimit(&d, k); char t[40]; snprintf(t, sizeof t, "%d%s", v, k == 1 || k == 4 || k == 8 || k == 5 ? "" : "%");
                if (k == 4) snprintf(t, sizeof t, "%d-%d", v, d.flt[8] ? dsr_fv(&d, 8) : dsr_flimit(&d, 8));      /* one row, typed as least-most */
                if (how == 2 && k != 5) snprintf(t, sizeof t, "%s", k == 6 ? cr[v & 3] : k == 9 ? dsr_mgmtname[v] : dsr_analystname[v]);
                off += (size_t)snprintf(body + off, sizeof(body) - off, "sr_%d_k=%d\nsr_%d_t=[%s] %s\nsr_%d_b=%d\nsr_%d_c=%d\nsr_%d_v=%s\n", i, k, i, dsr_fv(&d, k) ? "x" : " ", i < 12 ? q[i].t : "Has Bonds Issued (for bond research)", i, how == 1, i, how == 2, i, t); n1++; }
            off += (size_t)snprintf(body + off, sizeof(body) - off, "n_sr=%d\nsr_hits=%d\n", n1, all); }
        int pg = res ? dsr_paged(d.report, "results") : 0, all = 0; for (int i = 0; res && i < d.n; i++) all += dsr_match(&d, &d.co[i]) != 0;
        if (all > 8) { pg %= (all + 7) / 8; more_base = "results"; more_page = pg; more_pages = (all + 7) / 8; } else pg = 0;
        for (int i = 0, at = 0; res && i < d.n && n < 8 && off < sizeof(body) - 256; i++) { const DsrCo *m = &d.co[i]; if (!dsr_match(&d, m) || at++ < pg * 8) continue;
            off += (size_t)snprintf(body + off, sizeof(body) - off, "db_%d_tick=%s\ndb_%d_label=%s  %s  %lld%%\n", n, m->tick, n, m->tick, money(m->price), m->book ? m->price * 100 / m->book : 0); n++; }
        for (int k = 0; k < 8; k++) if (k >= n) off += (size_t)snprintf(body + off, sizeof(body) - off, "db_%d_label=-\ndb_%d_tick=%s\n", k, k, d.co[d.pick].tick);
        off += (size_t)snprintf(body + off, sizeof(body) - off, "r0=%d\nr1=%d\nr2=%d\nr3=%d\nshow_rs=%d\nshow_db=%d\nshow_mi=%d\nshow_gn=%d\n", n > 0, n > 2, n > 4, n > 6, res, on, !strcmp(d.report, "misc"), !strcmp(d.report, "market"));
    }
    {      /* the Select Corp. buttons: up to twenty-one cells, three a row */
        char ind[NIG][20]; int num[NIG], n_ind = dsr_inds(&d, ind, num), on = !strncmp(d.report, "list", 4), k = on && d.report[4] ? atoi(d.report + 4) : -1, n = 0, pages = 1, page = 0;
        const char *pp = on ? strchr(d.report + 4, 'p') : NULL;
        if (k >= n_ind) k = -1;
        if (on && k < 0) for (; n < n_ind && n < 21 && off < sizeof(body) - 256; n++) off += (size_t)snprintf(body + off, sizeof(body) - off, "co_%d_label=%s (%d)\nco_%d_act=report-list%d\n", n, ind[n], num[n], n, n);
        if (on && k >= 0) {
            pages = (num[k] + 11) / 12; page = pp ? atoi(pp + 1) % pages : 0;
            for (int i = 0, at = 0; i < d.n && off < sizeof(body) - 256; i++) { const DsrCo *m = &d.co[i]; if (!m->shares || strcmp(m->ind, ind[k])) continue;
                if (at++ < page * 12 || n >= 12) continue;
                off += (size_t)snprintf(body + off, sizeof(body) - off, "co_%d_label=%s%s %s\nco_%d_act=pick-%s\n", n, i == d.pick ? "> " : "", m->tick, money(m->price), n, m->tick); n++; }
        }
        for (int i = n; i < 21; i++) off += (size_t)snprintf(body + off, sizeof(body) - off, "co_%d_label=-\nco_%d_act=report-list\n", i, i);
        off += (size_t)snprintf(body + off, sizeof(body) - off, "cr0=%d\ncr1=%d\ncr2=%d\ncr3=%d\ncr4=%d\ncr5=%d\ncr6=%d\ncnav=%d\n", n > 0, n > 3, n > 6, n > 9, n > 12, n > 15, n > 18, k >= 0);
        if (k >= 0) off += (size_t)snprintf(body + off, sizeof(body) - off, "cnext=report-list%dp%d\ncpage=Page %d of %d\n", k, (page + 1) % pages, page + 1, pages);
    }
    {      /* what the company selected before this one may do with it */
        int a = dsr_actor(&d), show = a >= 0 && !strcmp(d.report, "trade");
        off += (size_t)snprintf(body + off, sizeof(body) - off, "show_bz=%d\nshow_cm=%d\nactor=%s\ntarget=%s\n", !strcmp(d.report, "trade") && (d.who || !dsr_control(&d, c)), show && !d.who && !dsr_control(&d, c), a >= 0 ? d.co[a].tick : "-", c->tick);
    }
    {      /* the reference game's indicator box; the index is our companies' value against the start, as 1000 */
        off += (size_t)snprintf(body + off, sizeof(body) - off, "sindex=%lld\nprime=%lld.%02lld\nlongb=%lld.%02lld\nshortb=%lld.%02lld\ngdpg=%s%lld.%lld\n", dsr_ixpub(&d, dsr_econ(&d, 0)) / 100, d.rate / 100, d.rate % 100, dsr_longy(&d) / 100, dsr_longy(&d) % 100, dsr_shorty(&d) / 100, dsr_shorty(&d) % 100, d.growth < 0 ? "-" : "", llabs(d.growth) / 100, llabs(d.growth) % 100 / 10);
    }
    /* the Active Entity box: the company, or you after Select Player */
    if (d.who) off += (size_t)snprintf(body + off, sizeof(body) - off, "act_0=%s  (Player)\nact_1=Cash   %s\nact_2=Net worth   %s\nact_tick=-\n", dsr_pname(&d, d.seat), money(d.cash), money(dsr_worth(&d)));
    else off += (size_t)snprintf(body + off, sizeof(body) - off, "act_0=%s\nact_1=Stock Price   %s\nact_2=Controlled By   %s\nact_tick=%s\n", d.out ? "... OUT ..." : fit_name(&d, c->name), money(c->price), controller(&d, c), d.out ? "-" : c->tick);
    if (d.who) off += (size_t)snprintf(body + off, sizeof(body) - off, "act_v1=N/A\nact_v2=N/A\n");
    else off += (size_t)snprintf(body + off, sizeof(body) - off, "act_v1=%s\nact_v2=%s\n", money(c->price), controller(&d, c));
    off += (size_t)snprintf(body + off, sizeof(body) - off, "show_en=%d\nshow_pl=%d\n", !strcmp(d.report, "entity"), !strcmp(d.report, "player"));
    {      /* the Settings switches and AutoPilot */
        static const char *const firm[3] = {"Cheap", "Average", "Expensive"};
        for (int k = 0; k < DSR_NSET; k++) off += (size_t)snprintf(body + off, sizeof(body) - off, "s%d=%s\n", k, k == SET_LAW ? firm[d.set[k]] : k == SET_BIGCHART ? (d.set[k] ? "Large" : "Small") : d.set[k] ? (k == SET_EXOPT || k == SET_MAKEDEL || k == SET_TAKEDEL ? "Yes" : "On") : (k == SET_EXOPT || k == SET_MAKEDEL || k == SET_TAKEDEL ? "No" : "Off"));
        off += (size_t)snprintf(body + off, sizeof(body) - off, "pilot=%s\n", !dsr_control(&d, c) ? "Off" : c->ceo ? "Off, you are CEO" : dsr_piloted(&d, c) ? "On" : "Off");
    }
off += (size_t)snprintf(body + off, sizeof(body) - off, "th=%s\nlook_name=%s\nsweep_name=%s\nshow_st=%d\n", cls[d.look], looks[d.look], d.sweep ? "Yes" : "No", !strcmp(d.report, "settings"));
    off += (size_t)snprintf(body + off, sizeof(body) - off, "show_go=%d\necon_name=%s\nshow_cu=%d\nuni_name=%s\npop_name=%s\nres_name=%s\n", !strcmp(d.report, "gameopt"), d.econ_next ? "Custom" : "Classic", !strcmp(d.report, "gameopt") && d.econ_next, d.uni_next[0] ? d.uni_next : "Earth", dsr_pct(d.pop_next, 0), dsr_pct(d.res_next, 1));
    {   int last = d.who ? d.pick : d.hasprev && d.prev >= 0 && d.prev < d.n ? d.prev : -1;      /* the last company selected: while you are active that is the one on the desk before you */
        const DsrCo *a = &d.co[d.pick]; int over = d.out || dsr_gameover(&d), mine = !d.who && dsr_control(&d, a), kind = a->kind, en = !strcmp(d.report, "entity"), mi = !strcmp(d.report, "misc"), rs = en || !strcmp(d.report, "player") || !strcmp(d.report, "market");
        off += (size_t)snprintf(body + off, sizeof(body) - off, "prev_tick=%s\nprev_act=%s%s\nprev_c=%s\n", last < 0 ? "Last" : d.co[last].tick, last < 0 ? "no-last" : "pick-", last < 0 ? "" : d.co[last].tick, last < 0 ? "gone" : "");
        off += (size_t)snprintf(body + off, sizeof(body) - off, "og_c=%s\nsv_c=%s\n", d.played && !over ? "gone" : "", over ? "gone" : "");
        off += (size_t)snprintf(body + off, sizeof(body) - off, "sc_act=report-az%s\nnv_l=%s\nnv_a=report-%s\n", "x", rs ? "Select Corp." : "My Corps.", !rs ? "corps" : d.report[0] == 'm' ? "azm" : "aze");      /* the research menus have Select Corp. below, the others My Corps. */
        off += (size_t)snprintf(body + off, sizeof(body) - off, "show_ep=%d\nshow_ec=%d\nshow_el=%d\n", en && kind != 1 && kind != 2, en && kind != 2, en && kind == 1);
        off += (size_t)snprintf(body + off, sizeof(body) - off, "show_mb=%d\nshow_mt=%d\nshow_ma=%d\nmi_bor=report-%s\nmi_rep=report-%s\n", mi && !(mine && kind == 1), mi && mine, mi && d.who, mine ? "coborrow" : "borrow", mine ? "corepay" : "repay"); }
    off += (size_t)snprintf(body + off, sizeof(body) - off, "show_pf=%d\npf_next=report-profile%s\n", !strncmp(d.report, "profile", 7) && c->kind != 3, !strcmp(d.report, "profile") ? "2" : !strcmp(d.report, "profile2") ? "3" : "");
    char chart[PB]; static char popchart[PB];
    chart_w = d.mid ? 1108 : 1386; chart_h = d.mid ? 97 : 122;
    off += (size_t)snprintf(body + off, sizeof(body) - off, "zc=%s\n", d.set[SET_BIGCHART] || is_diag(&d) ? "L" : "");
    draw_chart(pkg, c, chart, sizeof(chart));
    int hk = histno(&d), is_ch = is_chart(&d), is_dg = is_diag(&d), big_ch = is_dg || d.set[SET_BIGCHART]; popchart[0] = 0;
    if (hk >= 0) {      /* one value a month is kept, so a month's bar runs from the last month's value to its own */
        static long long up[DSR_HIST], dn[DSR_HIST]; dsr_econnote(&d, 0); if (hk == 0 && d.ixf) for (int i = 0; i < d.ne; i++) d.eh[0][i] = dsr_ixpub(&d, d.eh[0][i]);      /* the whole chart in the index as published now */
        const long long *v = d.eh[hk];
        for (int i = 0; i < d.ne; i++) { long long w = i ? v[i - 1] : v[i]; up[i] = v[i] > w ? v[i] : w; dn[i] = v[i] < w ? v[i] : w; }
        draw_popchart(pkg, &d, up, dn, v, d.ne, hk == 5 ? "%" : "", popchart, sizeof popchart);
    } else if (is_dg) draw_diagram(pkg, &d, popchart, sizeof popchart);
    else if (is_ch) draw_popchart(pkg, &d, c->hh, c->hl, c->hp, c->nh, "", popchart, sizeof popchart);
    const char *shtitle = "", *mntitle = ""; int is_mn = !is_ch && (make_menu_c(&d, &mntitle) || make_menu(&d, &mntitle)), is_sh = !is_ch && !is_mn && (make_sheet_c(&d, &shtitle) || make_sheet(&d, &shtitle)); pop_big = is_sh ? 2 : !is_ch ? 0 : big_ch ? 2 : 1;
    if (is_dg && make_sheet(&d, &shtitle)) sheet_file(pkg, shtitle);      /* the same in words, in state/sheet.txt, for whoever cannot see the picture */
    char tr[24]; if (hk == 0) snprintf(tr, sizeof tr, "indexf"); else if (hk >= 6) snprintf(tr, sizeof tr, "good%d", hk - 6); else snprintf(tr, sizeof tr, hk == 3 ? "swl" : hk == 4 ? "sws" : "swp");      /* a rate leads to swaps, as in the reference help */
    off += (size_t)snprintf(body + off, sizeof(body) - off, "cur_name=%s\ntr_act=report-%s\nnbx=%s\nhdx=%s\n", dsr_cur[d.cur_next].name, tr, is_ch ? "lastbox" : "newsbox", is_ch ? "last" : "headline");
    off += (size_t)snprintf(body + off, sizeof(body) - off, "show_dbs=%s\nmono=%s\nshow_ch=%s\nshow_nc=%s\nshow_tr=%d\nzp=%s\n", !strcmp(d.report, "search") ? "1" : "", d.mid ? "monom" : "mono", is_ch ? "1" : "", is_ch || is_sh ? "" : "1", hk == 0 ? d.who || c->kind != 1 : hk >= 6 ? d.who || (c->kind != 1 && c->kind != 2) : hk >= 2 && hk <= 4,      /* a bank may not trade the index; neither a bank nor an insurer trades goods */
         is_sh ? "t" : is_mn ? (nmn > 16 ? "N" : "n") : !strcmp(d.report, "search") ? "s" : !strcmp(d.report, "settings") ? "g" : !is_ch ? (advice(d.report)[0] ? "f" : "") : big_ch ? "cL" : "c");
    off += (size_t)snprintf(body + off, sizeof(body) - off, "show_cb=%d\n", !strcmp(d.report, "chart") && !d.who && !d.out && c->shares > 0 && !dsr_control(&d, c));      /* BUY on a stock's chart, unless you control it already */
    {   const char *pane = "", *mc = d.look == 0 ? win_colour(d.report, is_sh, is_mn, &pane) : ""; int sheet = is_sh && d.look == 0;
        off += (size_t)snprintf(body + off, sizeof(body) - off, "mc=%s\npn=%s\nshp=%s\nshi=%s\nshow_mgc=%d\n", mc, pane, sheet ? "sheet" : "", sheet ? "sheetink" : "", !strcmp(d.report, "manage") && !d.who && dsr_control(&d, c)); }
    {   /* the Industry Group list; the reference game names the picked company's own group until another is chosen */
        char nm[NIG][20]; int num[NIG], k = dsr_inds(&d, nm, num); const char *now = d.co[ind_rep(&d)].ind;
        for (int i = 1; i < k; i++) for (int j = i; j > 0 && strcmp(nm[j - 1], nm[j]) > 0; j--) { char x[20]; memcpy(x, nm[j], 20); memcpy(nm[j], nm[j - 1], 20); memcpy(nm[j - 1], x, 20); }
        off += (size_t)snprintf(body + off, sizeof(body) - off, "indg=%s\nn_ig=%d\nig_0_name=SELECT INDUSTRY\n", now[0] ? now : "none", k + 1);
        for (int i = 0; i < k; i++) off += (size_t)snprintf(body + off, sizeof(body) - off, "ig_%d_name=%s\n", i + 1, nm[i]);
    }
    off += (size_t)snprintf(body + off, sizeof(body) - off, "canvas_raw=%s\n", chart);
        for (int i = d.n; i < 10; i++) off += (size_t)snprintf(body + off, sizeof(body) - off, "mkt_%d_row= \n", i);
    off += (size_t)snprintf(body + off, sizeof(body) - off, "next_n=%d\nday=%d\nspeed=%d\nticker=%s\n", d.next_n, d.day + 1, d.speed, d.on ? "ON" : "OFF");
    off += (size_t)snprintf(body + off, sizeof(body) - off, "lot=%lld\nstep=%s\npick_name=%s\npick_tick=%s\npick_price=%s\npick_book=%s\npick_ratio=%lld\npick_held=%lld\n", d.lot, money(d.step), d.out ? "... OUT ..." : c->name, d.out ? "-" : c->tick, money(c->price), money(c->book), c->book ? c->price * 100 / c->book : 0, c->held);
    off += (size_t)snprintf(body + off, sizeof(body) - off, "pick_paid=%s\npick_gain=%s\nlast=%s\nn_market=%d\n", money(c->paid), money(c->held ? dsr_proceeds(&d, c->held, c->price) - c->paid : 0), d.last, d.n);
    int list[DSR_QMAX], nq = 0;      /* the quote box: the stocks you put on the list, and nothing while it is empty */
    for (int i = 0; i < d.n && nq < DSR_QMAX; i++) if (d.co[i].watched) list[nq++] = i;
    if (d.out) nq = 0;
    if (d.out) off += (size_t)snprintf(body + off, sizeof(body) - off, "n_quotes=1\nquo_0_name=YOU ARE BANKRUPT!\nquo_0_px=\nquo_0_c=down\n");
    else off += (size_t)snprintf(body + off, sizeof(body) - off, "n_quotes=%d\n", nq);
    for (int i = 0; i < nq && off < sizeof(body) - 256; i++) {
        const DsrCo *m = &d.co[list[i]];
        off += (size_t)snprintf(body + off, sizeof(body) - off, "quo_%d_name=%s%.20s\nquo_%d_px=%s\nquo_%d_c=%s\n", i, list[i] == d.pick ? "> " : "", m->name, i, money(m->price), i, m->price > m->last_price ? "up" : m->price < m->last_price ? "down" : "flat");
    }
    for (int i = 0; i < d.n && i < DSR_SET2 && off < sizeof(body) - 256; i++) {      /* no window shows these; kept for whoever reads the file */
        const DsrCo *m = &d.co[i];
        off += (size_t)snprintf(body + off, sizeof(body) - off, "mkt_%d_row=%s%s %s %s", i, i == d.pick ? "> " : "", m->tick, money(m->price), m->price > m->last_price ? "up" : m->price < m->last_price ? "down" : "");
        if (m->held) off += (size_t)snprintf(body + off, sizeof(body) - off, " x%lld", m->held);
        off += (size_t)snprintf(body + off, sizeof(body) - off, "\n");
    }
    {
        { char gp[PB]; snprintf(gp, sizeof(gp), "%s/state/saves/current", pkg); FILE *gf = fopen(gp, "r"); g_gameno = 0; if (gf) { if (fscanf(gf, "%d", &g_gameno) != 1) g_gameno = 0; fclose(gf); } }
        g_pkg = pkg; (void)0;
        char rep[8][128]; const char *title = "FINANCIAL NEWS HEADLINES"; int nr = is_mn ? 0 : d.report[0] ? report_lines(&d, rep, &title) : -1;
        if (dsr_gameover(&d) && !strcmp(d.report, "ahead")) title = "GAME OVER: FINAL STANDINGS";
        snprintf(pop_report, sizeof(pop_report), "%s", d.report); pop_small = d.mid;
        {   /* the desk keeps its headlines; the report goes to the second window */
            int nav = !is_mn && advice(d.report)[0] != 0;      /* a menu form */
            off += (size_t)snprintf(body + off, sizeof(body) - off, "pop_nav=%d\npop_x=%d\n", nav, !nav && !is_mn && strcmp(d.report, "search") && strcmp(d.report, "welcome") && strcmp(d.report, "start") && strcmp(d.report, "quit"));
            const char *msg = desk_msg(&d); int nh = d.n_wire, most = msg[0] ? 5 : 6; static const char *const start[3] = {"To begin a new game, press File, then Restart.", "To go on with an old one, press File, then Open Saved Game.", "To name the money, press Settings, then Currency."};      /* before the first move the reference says here how to start */
            int none = !nh && !d.played && !d.month && !d.day && !d.out; if (none) nh = 3; if (nh > most) nh = most; if (msg[0] && d.n_wire && !strcmp(msg, d.wire[0])) msg = "";
            off += (size_t)snprintf(body + off, sizeof(body) - off, "n_msg=%d\nmsg_0_row=%s\nn_head=%d\n", msg[0] != 0, msg[0] ? msg : " ", nh);
            for (int i = 0; i < nh && off < sizeof(body) - 256; i++) off += (size_t)snprintf(body + off, sizeof(body) - off, "head_%d_row=%s\n", i, none ? start[i] : d.wire[i]);
        }
        if (strncmp(d.report, "help", 4)) {      /* help writes its own lines, above */
        char popt[96]; snprintf(popt, sizeof popt, "%s", title); if (hk >= 0) snprintf(popt, sizeof popt, "%s", histname(&d, hk)); else if (is_dg) { snprintf(popt, sizeof popt, "Stock Holdings/Ownership Diagram for %s", d.mid && strlen(c->name) > 20 ? c->tick : c->name); title = " "; } else if (is_ch) snprintf(popt, sizeof popt, d.set[SET_BIGCHART] ? "FIVE-YEAR MONTHLY STOCK CHART FOR %.40s (%s)" : "%s (%s) Stock Chart", c->name, c->tick);
        int nl = is_dg ? 0 : nr >= 0 ? nr : d.n_news;
        if (d.nwhy > 1) off += (size_t)snprintf(body + off, sizeof(body) - off, "n_why=1\nwhy_0_row=%s (%d times)\n", d.why, d.nwhy);      /* said in the window you pressed in, not only on the desk */
        else off += (size_t)snprintf(body + off, sizeof(body) - off, "n_why=%d\nwhy_0_row=%s\n", d.nwhy ? 1 : 0, d.nwhy ? d.why : " ");
        if (is_mn) {      /* a small window of buttons: its words at the left, its buttons at the right (dsr_menus.h) */
            snprintf(pop_head, sizeof pop_head, "%.31s", mntitle); off += (size_t)snprintf(body + off, sizeof(body) - off, "news_title=%s\npop_title=%s\nn_news=%d\nn_bt=%d\nshow_bx=%d\nbx_l=%s\nbx_a=%s\n", mntitle, mntitle, nmt, nmn, mn_box, mn_bl, mn_ba);
            for (int i = 0; i < nmt; i++) off += (size_t)snprintf(body + off, sizeof(body) - off, "news_%d_row=%s\n", i, mt[i]);
            for (int i = 0; i < nmn; i++) off += (size_t)snprintf(body + off, sizeof(body) - off, "bt_%d_l=%s\nbt_%d_a=%s\n", i, mn[i].l, i, mn[i].a);
        } else if (advice(d.report)[0]) { static char fn[8][128]; int nf = form_notes(&d, fn);      /* a form: the advice pane holds what the report says, then how to use the menu */
            off += (size_t)snprintf(body + off, sizeof(body) - off, "news_title=SUGGESTIONS AND/OR ADVICE:\npop_title=%s\nn_news=%d\nnews_0_row=%s\n", popt, nl + 3 + (nf > 0 ? nf + 1 : 0), title); snprintf(pop_head, sizeof pop_head, "%.31s", title);
            for (int i = 0; i < nl && off < sizeof(body) - 700; i++) off += (size_t)snprintf(body + off, sizeof(body) - off, "news_%d_row=%s\n", i + 1, nr >= 0 ? rep[i] : d.news[i]);
            off += (size_t)snprintf(body + off, sizeof(body) - off, "news_%d_row= \nnews_%d_row=%s\n", nl + 1, nl + 2, advice(d.report));
            if (nf > 0) {
                off += (size_t)snprintf(body + off, sizeof(body) - off, "news_%d_row= \n", nl + 3);
                for (int i = 0; i < nf && off < sizeof(body) - 256; i++) off += (size_t)snprintf(body + off, sizeof(body) - off, "news_%d_row=%s\n", nl + 4 + i, fn[i]); }
        } else if (is_sh) {      /* a sheet: this page's rows, the symbols first so they stand beside their lines */
            if (nhd && nhd < 4) strcpy(shd[nhd++], " ");      /* a blank line under the headings */
            int room = (d.mid ? 22 : 19) - nhd, pages = (nsh + room - 1) / room, at, end, k = 0, ntk = 0; if (pages < 1) pages = 1; if (shpage > pages) shpage = pages; at = (shpage - 1) * room; end = at + room < nsh ? at + room : nsh;
            snprintf(popt, sizeof popt, "%s", shtitle); snprintf(pop_head, sizeof pop_head, "%.31s", shtitle);
            for (int i = at; i < end; i++) ntk += sh[i].tick[0] != 0;
            off += (size_t)snprintf(body + off, sizeof(body) - off, "news_title=%s\npop_title=%s\nn_news=0\nn_hd=0\n", shtitle, popt);
            for (int i = 0; i < nhd + end - at && off < sizeof(body) - 512; i++, k++) {
                const char *t = i < nhd ? shd[i] : sh[at + i - nhd].t, *tk = i < nhd ? "" : sh[at + i - nhd].tick; int sp = 0; while (t[sp] == ' ' && t[sp + 1]) sp++;
                off += (size_t)snprintf(body + off, sizeof(body) - off, "tl_%d_row=", k); for (int j = 0; j < sp; j++) off += (size_t)snprintf(body + off, sizeof(body) - off, "\xc2\xa0");      /* the window drops plain leading spaces */
                off += (size_t)snprintf(body + off, sizeof(body) - off, "%s\ntl_%d_p=%s\ntl_%d_q=%d\ntl_%d_n=%d\n", t + sp, k, tk, k, tk[0] ? 1 : 0, k, tk[0] ? 0 : 1);
                if (tk[0]) off += (size_t)snprintf(body + off, sizeof(body) - off, "tl_%d_a=%s\n", k, sh[at + i - nhd].act); }
            off += (size_t)snprintf(body + off, sizeof(body) - off, "n_tl=%d\nshow_sh=1\nshow_tk=%s\nshow_nt=%s\nshow_shb=%d\nshow_shm=%d\nsh_next=report-%.12s+%d\nsh_page=Page %d of %d\n", k, ntk ? "1" : "", ntk ? "" : "1", sh_buy, pages > 1, d.report, shpage < pages ? shpage + 1 : 1, shpage, pages);
            for (int i = 0; i < nl && off < sizeof(body) - 256; i++) off += (size_t)snprintf(body + off, sizeof(body) - off, "news_%d_row=%s\n", i, nr >= 0 ? rep[i] : d.news[i]);
            sheet_file(pkg, shtitle);      /* the whole report, for PRINT */
        } else {
        off += (size_t)snprintf(body + off, sizeof(body) - off, "news_title=%s\npop_title=%s\nn_news=%d\n", title, popt, nl); snprintf(pop_head, sizeof pop_head, "%.31s", title);
        for (int i = 0; i < nl && off < sizeof(body) - 256; i++) off += (size_t)snprintf(body + off, sizeof(body) - off, "news_%d_row=%s\n", i, nr >= 0 ? rep[i] : d.news[i]);
        for (int i = nl; i < 8; i++) off += (size_t)snprintf(body + off, sizeof(body) - off, "news_%d_row= \n", i);
        }
        }
    }
    snprintf(path, sizeof(path), "%s/state/ui.txt", pkg);
    write_small_file(path, body);
    {      /* the second window reads the same words, but its picture is the chart window's, not the desk's */
        static char two[PB * 6]; char *cr = strstr(body, "\ncanvas_raw="), *end = cr ? strchr(cr + 1, '\n') : NULL;
        if (cr && end) snprintf(two, sizeof two, "%.*s\ncanvas_raw=%s%s", (int)(cr - body), body, popchart, end); else snprintf(two, sizeof two, "%s", body);
        snprintf(path, sizeof(path), "%s/state/pop_ui.txt", pkg); write_small_file(path, two);
    }
}

#include "dsr_clock.h"
static void append_row(const char *ledger, const char *row) {
    FILE *f = fopen(ledger, "a"); if (!f) return;
    fprintf(f, "%s\n", row); fclose(f);
}
/* The reference game asks at its start whether to go on with the last game. Asked only when something was done in it since
   the last new game, and never once you are bankrupt. A file state/no_welcome (used by test copies) turns it off. */
static void welcome(const char *pkg, const char *ledger) {
    static Dsr d; char p[PB], ln[256]; snprintf(p, sizeof(p), "%s/state/no_welcome", pkg);
    FILE *f = fopen(p, "r"); if (f) { fclose(f); return; }
    int played = 0; f = fopen(ledger, "r"); if (!f) return;
    while (fgets(ln, sizeof(ln), f)) { ln[strcspn(ln, "\r\n")] = 0; if (!strncmp(ln, "NEW", 3)) played = 0; else if (ln[0] && (!strncmp(ln, "LOADED|", 7) || !dsr_stays(ln))) played = 1; }
    fclose(f);
    if (!dsr_load(pkg, &d)) return;
    if (d.hold) snprintf(d.report, sizeof d.report, "turnof");      /* the notice of a new turn stands before any window */
    int ours = !strcmp(d.report, "welcome") || !strcmp(d.report, "start") || !strcmp(d.report, "quit");
    if (played && !d.out) { if (strcmp(d.report, "welcome")) append_row(ledger, "REPORT|welcome"); }      /* the same row twice would close it */
    else if (ours) append_row(ledger, "REPORT|off");
}
static long long now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000; }

/* WINDOWS ONLY (2026-12-27): the helper leaves when its window does. Linux ends it from the process registry; here a
 * closed window left the helper running, and reopening the desk put two of them on one game. */
#ifdef _WIN32
#include <windows.h>
static int window_gone(const char *pkg) {
    static HANDLE w; static int looked;
    if (!looked) { char p[4096]; unsigned long id = 0; snprintf(p, sizeof p, "%s/module_parent.pid", pkg); FILE *f = fopen(p, "r");
        if (f) { if (fscanf(f, "%lu", &id) == 1 && id) w = OpenProcess(SYNCHRONIZE, FALSE, id); fclose(f); } looked = 1; }
    return w && WaitForSingleObject(w, 0) == WAIT_OBJECT_0;
}
#else
static int window_gone(const char *pkg) { (void)pkg; return 0; }
#endif

/* THE SECOND WINDOW (popup.xhtpm). The same renderer, on the same state/ui.txt. Started when a report is up, stopped when it is
 * off. Only the process started here is ever stopped. WINDOWS ONLY half first; the other half is the fork/exec twin. */
static void pop_css(const char *pkg) {      /* the renderer pairs a sheet with a page by name */
    char a[PB], b[PB]; snprintf(a, sizeof(a), "%s/dsr.css", pkg); snprintf(b, sizeof(b), "%s/popup.css", pkg);
    FILE *f = fopen(a, "rb"), *g = f ? fopen(b, "wb") : NULL; char buf[1024]; int skip = 0;      /* the renderer keeps 256 rules a sheet: the desk's own boxes are left out here (found 2026-12-29, when the last rules stopped working) */
    if (g) { while (fgets(buf, sizeof(buf), f)) { if (strstr(buf, "PLACING BEGIN")) skip = 1; if (!skip) fputs(buf, g); if (strstr(buf, "PLACING END")) skip = 0; } fclose(g); }
    if (f) fclose(f);
}
static void pop_mark(const char *pkg, unsigned long desk) {      /* every window of this folder writes its id here; the desk's must stay */
    char p[PB]; snprintf(p, sizeof(p), "%s/module_parent.pid", pkg); FILE *f = desk ? fopen(p, "w") : NULL; if (f) { fprintf(f, "%lu\n", desk); fclose(f); }
}
static unsigned long pop_desk(const char *pkg) {
    char p[PB]; unsigned long id = 0; snprintf(p, sizeof(p), "%s/module_parent.pid", pkg); FILE *f = fopen(p, "r"); if (f) { if (fscanf(f, "%lu", &id) != 1) id = 0; fclose(f); } return id;
}
#ifdef _WIN32
static HANDLE pop_proc;
struct pop_find { DWORD pid; RECT r; int ok; };
static BOOL CALLBACK pop_seek(HWND w, LPARAM l) {
    struct pop_find *f = (struct pop_find *)l; DWORD p = 0; RECT r; GetWindowThreadProcessId(w, &p);
    if (p != f->pid || !IsWindowVisible(w) || !GetWindowRect(w, &r) || r.right - r.left < 300) return TRUE;
    f->r = r; f->ok = 1; return FALSE;
}
/* One renderer is started hidden with the desk and only shown and hidden after that: a renderer needs some seconds to settle its text size,
 * so starting one for each menu would show big letters first. */
static HWND pop_win; static int pop_shown; static long long pop_born; static DWORD pop_id;
static BOOL CALLBACK pop_own(HWND w, LPARAM l) { DWORD p = 0; RECT r; GetWindowThreadProcessId(w, &p); if (p != pop_id || !GetWindowRect(w, &r) || r.right - r.left < 200) return TRUE; *(HWND *)l = w; return FALSE; }
static int pop_up(void) { if (pop_proc && WaitForSingleObject(pop_proc, 0) == WAIT_OBJECT_0) { CloseHandle(pop_proc); pop_proc = NULL; pop_win = NULL; } return pop_proc != NULL; }
static void pop_unlist(const char *house) {      /* a hidden window has no cell on the LyfeDesk bar */
    char p[PB]; snprintf(p, sizeof p, "%s/#.desktop/livedesk_hq_windows_%lu.txt", house, (unsigned long)pop_id); if (GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES) DeleteFileA(p);
}
/* Windows ends the second window with this program, however this program ends. Without it, closing the desk could leave a hidden one behind (seen 2026-12-28). */
static HANDLE pop_job(void) {
    static HANDLE j; if (j) return j; JOBOBJECT_EXTENDED_LIMIT_INFORMATION li; memset(&li, 0, sizeof li); li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    j = CreateJobObjectA(NULL, NULL); if (j) SetInformationJobObject(j, JobObjectExtendedLimitInformation, &li, sizeof li); return j;
}
static void pop_start(const char *house, const char *pkg) {
    char cmd[PB * 3]; snprintf(cmd, sizeof cmd, "\"%s/_.monads/_.livedesk-taskbar/ops/+x/khtpm_core_render.exe\" \"%s\" \"%s/popup.xhtpm\"", house, house, pkg);
    STARTUPINFOA si; PROCESS_INFORMATION pi; memset(&si, 0, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, house, &si, &pi)) { if (pop_job()) AssignProcessToJobObject(pop_job(), pi.hProcess); pop_proc = pi.hProcess; pop_id = pi.dwProcessId; CloseHandle(pi.hThread); }
    pop_win = NULL; pop_shown = 0; pop_born = now_ms();
}
/* The window waits hidden with the last text in it. Showing it at once flashed that old text for a moment, so first look in the renderer's
 * own copy of the picture for the new heading; after 1.5 s it is shown anyway. */
static long long pop_since;
static int pop_ready(const char *house) {
    if (!pop_since) pop_since = now_ms();
    if (!pop_head[0] || now_ms() - pop_since > 1500) return 1;
    static char t[65536]; char p[PB]; snprintf(p, sizeof p, "%s/#.desktop/ascii_frames/%lu.frame.txt", house, (unsigned long)pop_id);
    FILE *f = fopen(p, "rb"); if (!f) return 0; size_t n = fread(t, 1, sizeof t - 1, f); fclose(f); t[n] = 0;
    return strstr(t, pop_head) != NULL;
}
static void pop_show(const char *house, const char *pkg, unsigned long desk) {
    (void)pkg; if (!pop_win) EnumWindows(pop_own, (LPARAM)&pop_win);
    static int sz; int key = pop_small * 4 + pop_big;      /* a window that grew where it stands could hang off the screen: place it again */
    if ((pop_shown && sz == key) || !pop_win || now_ms() - pop_born < 1500 || !pop_ready(house)) return;
    int w = pop_small ? (pop_big == 2 ? 765 : 549) : pop_big == 2 ? 1019 : 730, h = pop_small ? (pop_big == 2 ? 515 : pop_big ? 385 : 520) : pop_big == 2 ? 675 : pop_big ? 495 : 700, x = 120, y = 140; struct pop_find f; memset(&f, 0, sizeof f); f.pid = desk;
    EnumWindows(pop_seek, (LPARAM)&f);
    if (f.ok) {      /* beside the desk when the screen has room, so the headlines stay in sight; else over its lower left, as the reference game does */
        MONITORINFO mi; mi.cbSize = sizeof mi; RECT s = {0, 0, 1920, 1080}; if (GetMonitorInfoA(MonitorFromRect(&f.r, MONITOR_DEFAULTTONEAREST), &mi)) s = mi.rcWork;
        y = f.r.top + 40; x = f.r.right + 4 + w <= s.right ? f.r.right + 4 : f.r.left - 4 - w >= s.left ? f.r.left - 4 - w : f.r.left + 8;
        if (y + h > s.bottom) y = s.bottom - h;
        if (y < s.top) y = s.top;
    }
    SetWindowPos(pop_win, HWND_TOP, x, y, 0, 0, SWP_NOSIZE | SWP_SHOWWINDOW); SetForegroundWindow(pop_win); pop_shown = 1; pop_since = 0; sz = key;
}
static void pop_hide(const char *house) {
    if (!pop_win) EnumWindows(pop_own, (LPARAM)&pop_win);
    if (pop_win && IsWindowVisible(pop_win)) ShowWindow(pop_win, SW_HIDE);
    pop_shown = 0; pop_since = 0; pop_unlist(house);
}
static void pop_shut(const char *house) { if (pop_up()) { TerminateProcess(pop_proc, 0); CloseHandle(pop_proc); pop_proc = NULL; pop_unlist(house); } }
#else
#include <signal.h>
#include <sys/wait.h>
static pid_t pop_proc;
static void pop_term(int s) { (void)s; if (pop_proc > 0) kill(pop_proc, SIGTERM); _exit(0); }
static int pop_shown;
static int pop_up(void) { if (pop_proc > 0 && waitpid(pop_proc, NULL, WNOHANG) == pop_proc) pop_proc = 0; return pop_proc > 0; }
static void pop_shut(const char *house) { (void)house; if (pop_up()) { kill(pop_proc, SIGTERM); waitpid(pop_proc, NULL, 0); pop_proc = 0; } pop_shown = 0; }
static void pop_start(const char *house, const char *pkg) { (void)house; (void)pkg; pop_shown = 0; }      /* here one renderer is started for each menu */
static void pop_hide(const char *house) { pop_shut(house); }
static void pop_show(const char *house, const char *pkg, unsigned long desk) {
    char bin[PB], page[PB]; (void)desk; if (pop_shown) return;
    snprintf(bin, sizeof(bin), "%s/_.monads/_.livedesk-taskbar/ops/+x/khtpm_core_render.+x", house); snprintf(page, sizeof(page), "%s/popup.xhtpm", pkg);
    signal(SIGTERM, pop_term); pop_proc = fork(); pop_shown = 1;
    if (pop_proc == 0) { signal(SIGTERM, SIG_DFL); execl(bin, bin, house, page, "120", "140", (char *)0); _exit(127); }
}
#endif
static void pop_tick(const char *house, const char *pkg, const char *ledger, unsigned long desk) {
    static long long born; static int marked, live; static char closed[64]; int up = pop_up();
    if (!up && live && pop_shown) {      /* its x was pressed. The final standings stay up by themselves, so closed once is closed */
        snprintf(closed, sizeof(closed), "%s", pop_report); if (pop_report[0]) append_row(ledger, "REPORT|off");
    }
    if (strcmp(closed, pop_report)) closed[0] = 0;
    if (!up) { pop_start(house, pkg); born = now_ms(); marked = 0; live = pop_up(); }
    if (!marked && now_ms() - born > 1500) { pop_mark(pkg, desk); marked = 1; }
    if (pop_report[0] && strcmp(closed, pop_report)) { pop_show(house, pkg, desk); live = 1; } else pop_hide(house);
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "Usage: dsr_manager.+x <house_root>\n"); return 1; }
    char pkg[PB], ledger[PB];
    if (argc > 2 && argv[2][0]) snprintf(pkg, sizeof(pkg), "%s", argv[2]);      /* the window's own folder: a second window has its own game */
    else snprintf(pkg, sizeof(pkg), "%s/&.hq-apps/dsr", argv[1]);
    snprintf(ledger, sizeof(ledger), "%s/state/ledger.txt", pkg);
    struct stat st; long long seen = -1, last_day = now_ms();
    if (argc > 3 && !strcmp(argv[3], "once")) { publish(pkg); return 0; }      /* for dsr_sweep_op: draw the screen text and leave */
    unsigned long desk = pop_desk(pkg);
    publish(pkg); pop_css(pkg);
    if (clk_on) append_row(ledger, "CLOCK|off");      /* a window never opens with time already running */
    welcome(pkg, ledger);
    for (;;) {      /* the ledger only grows, so its size says whether there is anything new */
        if (window_gone(pkg)) { pop_shut(argv[1]); return 0; }
        long long size = stat(ledger, &st) == 0 ? (long long)st.st_size : 0;
        if (size != seen) { seen = size; publish(pkg); }
        pop_tick(argv[1], pkg, ledger, desk);
        if (!clk_on) last_day = now_ms();
        else if (now_ms() - last_day >= 500) {      /* the house clock moves the days; see dsr_clock.h */
            char op[PB], ms[32]; snprintf(op, sizeof(op), "%s/ops/+x/dsr_op.+x", pkg); snprintf(ms, sizeof(ms), "%lld", now_ms() - last_day);
            last_day = now_ms(); const char *run[] = {"clock", pkg, ms, 0}; dsr_run(op, run, 0, 0);
        }
        struct timespec ts = {0, 100 * 1000 * 1000L};
        nanosleep(&ts, NULL);
    }
    return 0;
}
