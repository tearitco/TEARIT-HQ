/* cli_hq_manager.c - the cli-hq window's backend (layers C and D of CLI-HQ-OUR-OWN-TERMINAL-THEN-AGENT-THEN-TINY-MODEL-PLAN-2026-12-23.md).
 *
 * The shared renderer (khtpm_core_render.+x, NO per-project C) shows cli-hq.xhtpm. This process is the <module> it forks. It
 *   - runs up to 4 TABS, each a real program (your login shell) on a pty through ops/+x/pty_op (layer A), registered in the proc registry;
 *   - parses each tab's bytes into a cell grid with vt_core.c (layer B, text-include, our own code);
 *   - draws the active grid into state/screen.raw (+ screen.receipt.txt) which the xhtpm shows with a <canvas> (layer C), cells 12x18, the 5x7 house font at 2x;
 *   - reads the keys the renderer forwards in Interact mode (state/keys.txt and state/keyboard/history.txt), turns them into terminal bytes for the active tab;
 *   - writes state/screen.txt, the TEXT PROJECTION of the active screen (layer D), whenever the screen changed (atomic rename, one file, always < 8 KB), so the house and any
 *     agent can READ what is on screen, and appends commands to state/cmd.txt (this same binary's `ctl` mode) to SEND text or keys, open or switch tabs.
 *
 * Usage:   cli_hq_manager <house> <pkg> [id]          (what the renderer's <module> tag runs)
 *          cli_hq_manager ctl <pkg> <command...>       append one command to <pkg>/state/cmd.txt (the xhtpm tab buttons use this; so can a harness or an agent)
 * Commands (state/cmd.txt, one per line): TAB <n> | NEW [program args...] | CLOSE | SEND <text, with \r \n \t \e \\ \xHH escapes> | KEY <code> (a renderer key code) | VOICE (start or stop early: the mic button) | VOICE_ENTER (flip send-with-Enter) | QUIT
 * Environment: CLI_HQ_SHELL overrides the program of the first tab (tests), CLI_HQ_COLS / CLI_HQ_ROWS (default 80 x 24).
 * Files (all under <pkg>/state/, every one capped or rewritten, see RUNTIME-FILE-GROWTH-STANDARD row "cli-hq"):
 *   ui.txt (vars, rewritten on change) | screen.raw + screen.receipt.txt (canvas, rewritten at most 30 per second while changing) | screen.txt (text projection, rewritten on change)
 * and, outside state/, <house>/#.desktop/agents_live.<pid>.txt: which tabs run Claude and whether it is busy (see publish_live).
 *   keys.txt, keyboard/history.txt (inbound key relays: truncated to 0 once consumed and over 16 KB) | cmd.txt (inbound commands: truncated once consumed and over 16 KB)
 * Idle cost: poll() on the pty pipes and an inotify watch on state/: no timer wakeups except one per second (parent check).
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/cli_hq_manager.+x cli_hq_manager.c      (see build line in the harness case cli_hq_win)
 */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/file.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "vt_core.c"

#define MAXTAB 4
#define CW 12 /* cell width in pixels */
#define CHH 18 /* cell height */
#define PL 1024

#include "cli_font57.inc"

typedef struct {
    int used, pid, in_fd, out_fd;
    char title[40];
    Vt vt;
    VtCell *pri, *alt;
    int dirty;
    long long busy_until; /* now_ms() deadline of the "Claude is working" mark; 0 = idle */
    int mark;             /* 0 = no mark, 1..4 = the animation frame shown on the tab */
    int agent;            /* the N of "Emma N" while Claude runs in this tab (agents_live), 0 = none */
} Tab;

static Tab g_tab[MAXTAB];
static int g_active = 0, g_cols = 80, g_rows = 24, g_quit = 0;
static char g_house[PL], g_pkg[PL], g_state[PL + 16];
static unsigned char *g_img = NULL; /* RGBA, g_imgw x g_imgh = the canvas box the renderer told us (state: canvas_view.txt next to the package), else cols*CW x rows*CHH */
static int g_imgw = 0, g_imgh = 0;
static long g_seq = 0;
static pid_t g_voice = 0; static int g_voice_enter = 0; /* the voice session child (see "voice" below) and whether its text is sent with Enter */
static int g_ui_dirty = 1, g_screen_dirty = 1, g_proj_dirty = 1;

static void on_term(int s) { (void)s; g_quit = 1; }

static long long now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000; }

/* ---------------- colours ---------------- */
static uint32_t ansi16[16] = { 0x121214, 0xcd3131, 0x0dbc79, 0xe5e510, 0x2472c8, 0xbc3fbc, 0x11a8cd, 0xcccccc,
                               0x666666, 0xf14c4c, 0x23d18b, 0xf5f543, 0x3b8eea, 0xd670d6, 0x29b8db, 0xffffff };
static uint32_t pal256(unsigned n) {
    if (n < 16) return ansi16[n];
    if (n < 232) { n -= 16; unsigned r = n / 36, g = (n / 6) % 6, b = n % 6; unsigned lv[6] = { 0, 95, 135, 175, 215, 255 }; return (lv[r] << 16) | (lv[g] << 8) | lv[b]; }
    unsigned g = 8 + (n - 232) * 10; if (g > 255) g = 255; return (g << 16) | (g << 8) | g;
}
static uint32_t cell_fg(const VtCell *c) {
    if (c->attr & VT_FG24) return c->fg & 0xffffff;
    unsigned i = c->fg; if ((c->attr & VT_BOLD) && i < 8) i += 8;
    return pal256(i);
}
static uint32_t cell_bg(const VtCell *c) { return (c->attr & VT_BG24) ? (c->bg & 0xffffff) : pal256(c->bg); }

/* ---------------- drawing (layer C) ---------------- */
static void put_px(int x, int y, uint32_t rgb) {
    if (x < 0 || y < 0 || x >= g_imgw || y >= g_imgh) return;
    unsigned char *p = g_img + ((size_t)y * (size_t)g_imgw + (size_t)x) * 4;
    p[0] = (unsigned char)(rgb >> 16); p[1] = (unsigned char)(rgb >> 8); p[2] = (unsigned char)rgb; p[3] = 255;
}
static void fill(int x0, int y0, int w, int h, uint32_t rgb) { for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) put_px(x0 + x, y0 + y, rgb); }

/* box-drawing and block elements: lines from the cell centre toward l r u d (bit 1 = left, 2 = right, 4 = up, 8 = down), 2px thick when heavy */
static int box_bits(uint32_t ch, int *heavy) {
    *heavy = 0;
    switch (ch) {
    case 0x2500: return 3; case 0x2501: *heavy = 1; return 3; case 0x2550: *heavy = 1; return 3;
    case 0x2502: return 12; case 0x2503: *heavy = 1; return 12; case 0x2551: *heavy = 1; return 12;
    case 0x250c: case 0x250d: case 0x250e: case 0x250f: case 0x2554: case 0x256d: return 10;
    case 0x2510: case 0x2511: case 0x2512: case 0x2513: case 0x2557: case 0x256e: return 9;
    case 0x2514: case 0x2515: case 0x2516: case 0x2517: case 0x255a: case 0x2570: return 6;
    case 0x2518: case 0x2519: case 0x251a: case 0x251b: case 0x255d: case 0x256f: return 5;
    case 0x251c: case 0x255e: case 0x255f: case 0x2560: return 14;
    case 0x2524: case 0x2561: case 0x2562: case 0x2563: return 13;
    case 0x252c: case 0x2564: case 0x2565: case 0x2566: return 11;
    case 0x2534: case 0x2567: case 0x2568: case 0x2569: return 7;
    case 0x253c: case 0x256c: return 15;
    default: return 0;
    }
}
/* MORE GLYPHS WITHOUT A FONT (2026-12-28, owner: open Claude in cli-hq; its screen showed `?` for block, braille and symbol characters). Block elements (eighths, halves, quadrants) and braille are DRAWN from their definition, a few symbols come from 5x7 column tables (bit 0 = top row, like F57), curly quotes and dashes alias to ASCII. The box-drawing lines, full, half and shade blocks stay in draw_glyph. */
static int quad_bits(uint32_t ch) { /* 1 upper-left, 2 upper-right, 4 lower-left, 8 lower-right */
    switch (ch) { case 0x2596: return 4; case 0x2597: return 8; case 0x2598: return 1; case 0x2599: return 13; case 0x259a: return 9; case 0x259b: return 7; case 0x259c: return 11; case 0x259d: return 2; case 0x259e: return 6; case 0x259f: return 14; default: return 0; }
}
static const unsigned char *sym_cols(uint32_t ch) {
    static const unsigned char mid[5] = { 0, 0, 8, 0, 0 }, bullet[5] = { 0, 0x1C, 0x1C, 0x1C, 0 }, ell[5] = { 0x40, 0, 0x40, 0, 0x40 }, rarr[5] = { 8, 8, 8, 0x2A, 0x1C }, larr[5] = { 0x1C, 0x2A, 8, 8, 8 },
        uarr[5] = { 4, 2, 0x7F, 2, 4 }, darr[5] = { 0x10, 0x20, 0x7F, 0x20, 0x10 }, chk[5] = { 8, 0x10, 0x20, 0x18, 6 }, crs[5] = { 0x41, 0x22, 0x14, 0x22, 0x41 }, dot[5] = { 0x1C, 0x3E, 0x3E, 0x3E, 0x1C },
        ring[5] = { 0x1C, 0x22, 0x22, 0x22, 0x1C }, tri[5] = { 0x7F, 0x3E, 0x1C, 8, 0 }, chev[5] = { 0x41, 0x22, 0x14, 8, 0 }, ltri[5] = { 0, 8, 0x1C, 0x3E, 0x7F }, star[5] = { 0x2A, 0x1C, 0x7F, 0x1C, 0x2A },
        warn[5] = { 0x60, 0x50, 0x7D, 0x50, 0x60 }, mail[5] = { 0x3E, 0x26, 0x2A, 0x26, 0x3E }, corner[5] = { 0x0F, 8, 8, 8, 8 };
    switch (ch) {
    case 0xb7: return mid; case 0x2022: case 0x2023: return bullet; case 0x2026: return ell; case 0x2192: return rarr; case 0x2190: return larr; case 0x2191: return uarr; case 0x2193: return darr;
    case 0x2713: case 0x2714: return chk; case 0x2715: case 0x2717: case 0x2718: return crs; case 0x25cf: case 0x23fa: return dot; case 0x25cb: return ring; case 0x25b6: case 0x23f5: case 0x25b8: return tri;
    case 0x276f: case 0x203a: return chev; case 0x25c0: case 0x25c2: return ltri; case 0x26a0: return warn; case 0x2709: return mail; case 0x23bf: return corner;
    default: return (ch >= 0x2722 && ch <= 0x273f) ? star : NULL; }
}
static uint32_t ascii_alias(uint32_t ch) {
    switch (ch) { case 0x2018: case 0x2019: case 0x2032: return '\''; case 0x201c: case 0x201d: return '"'; case 0x2013: case 0x2014: case 0x2212: return '-'; case 0xa0: return ' '; default: return ch; }
}
static int draw_extra(int px, int py, uint32_t ch, uint32_t fg) {
    if (ch >= 0x2581 && ch <= 0x2587) { int h = (int)(ch - 0x2580) * CHH / 8; fill(px, py + CHH - h, CW, h, fg); return 1; }
    if (ch >= 0x2589 && ch <= 0x258f) { int w = (int)(0x2590 - ch) * CW / 8; fill(px, py, w, CHH, fg); return 1; }
    if (ch == 0x2590) { fill(px + CW / 2, py, CW - CW / 2, CHH, fg); return 1; }
    if (ch == 0x2594) { fill(px, py, CW, CHH / 8 + 1, fg); return 1; }
    if (ch == 0x2595) { fill(px + CW - CW / 8 - 1, py, CW / 8 + 1, CHH, fg); return 1; }
    int q = quad_bits(ch);
    if (q) { int hw = CW / 2, hh = CHH / 2; if (q & 1) fill(px, py, hw, hh, fg); if (q & 2) fill(px + hw, py, CW - hw, hh, fg); if (q & 4) fill(px, py + hh, hw, CHH - hh, fg); if (q & 8) fill(px + hw, py + hh, CW - hw, CHH - hh, fg); return 1; }
    if (ch >= 0x2800 && ch <= 0x28ff) { /* braille: dots 1..8 = bits 0..7, 2 columns by 4 rows */
        static const int bx[8] = { 0, 0, 0, 1, 1, 1, 0, 1 }, by[8] = { 0, 1, 2, 0, 1, 2, 3, 3 };
        for (int i = 0; i < 8; i++) if (ch & (1u << i)) fill(px + CW / 4 - 1 + bx[i] * (CW / 2), py + (by[i] * 2 + 1) * CHH / 8 - 1, 2, 2, fg);
        return 1; }
    const unsigned char *s = sym_cols(ch);
    if (s) { for (int cx = 0; cx < 5; cx++) for (int ry = 0; ry < 7; ry++) if (s[cx] & (1 << ry)) fill(px + 1 + cx * 2, py + 2 + ry * 2, 2, 2, fg); return 1; }
    return 0;
}
static void draw_glyph(int px, int py, uint32_t ch, uint32_t fg, uint32_t bg) {
    fill(px, py, CW, CHH, bg);
    int heavy = 0, bits = box_bits(ch, &heavy);
    if (bits) {
        int cx = px + CW / 2 - 1, cy = py + CHH / 2 - 1, t = heavy ? 2 : 1;
        if (bits & 1) fill(px, cy, CW / 2 + t, t, fg);
        if (bits & 2) fill(cx, cy, CW - CW / 2 + 1, t, fg);
        if (bits & 4) fill(cx, py, t, CHH / 2 + t, fg);
        if (bits & 8) fill(cx, cy, t, CHH - CHH / 2 + 1, fg);
        return;
    }
    if (ch == 0x2588) { fill(px, py, CW, CHH, fg); return; }
    if (ch == 0x2580) { fill(px, py, CW, CHH / 2, fg); return; }
    if (ch == 0x2584) { fill(px, py + CHH / 2, CW, CHH - CHH / 2, fg); return; }
    if (ch == 0x2591 || ch == 0x2592 || ch == 0x2593) {
        int m = ch == 0x2591 ? 4 : ch == 0x2592 ? 2 : 1;
        for (int y = 0; y < CHH; y++) for (int x = 0; x < CW; x++) if (((x + y) % m == 0) || (m == 1 && (x + y) % 4 != 0)) put_px(px + x, py + y, fg);
        return;
    }
    ch = ascii_alias(ch);
    if (ch != ' ' && ch != 0 && draw_extra(px, py, ch, fg)) return;
    if (ch == ' ' || ch == 0) return;
    if (ch < 32 || ch > 126) ch = '?';
    static const unsigned char tilde[5] = { 0x04, 0x02, 0x04, 0x08, 0x04 }; /* the house table has an arrow at 126: draw a real tilde */
    const unsigned char *col = ch == 126 ? tilde : F57[ch - 32];
    for (int cx = 0; cx < 5; cx++) for (int ry = 0; ry < 7; ry++) if (col[cx] & (1 << ry)) fill(px + 1 + cx * 2, py + 2 + ry * 2, 2, 2, fg);
}
static void render_tab(Tab *t) {
    Vt *v = &t->vt;
    fill(0, 0, g_imgw, g_imgh, 0x121214); /* the margin right and below the last whole cell */
    for (int y = 0; y < g_rows; y++) for (int x = 0; x < g_cols; x++) {
        VtCell *c = vt_at(v, x, y);
        uint32_t fg = cell_fg(c), bg = cell_bg(c);
        if (c->attr & VT_REV) { uint32_t s = fg; fg = bg; bg = s; }
        int cursor = v->cur_vis && x == v->cx && y == v->cy;
        if (cursor) { uint32_t s = fg; fg = bg ? bg : 0x121214; bg = s ? s : 0xcccccc; if (fg == bg) fg = 0x121214; }
        draw_glyph(x * CW, y * CHH, c->ch, fg, bg);
        if (c->attr & VT_UNDER) fill(x * CW, y * CHH + CHH - 2, CW, 1, cursor ? fg : cell_fg(c));
    }
}
static void write_canvas(void) {
    Tab *t = &g_tab[g_active];
    if (!t->used) return;
    render_tab(t);
    char raw[PL + 40], tmp[PL + 40], rec[PL + 40];
    snprintf(raw, sizeof raw, "%s/screen.raw", g_state);
    snprintf(tmp, sizeof tmp, "%s/screen.raw.tmp", g_state);
    snprintf(rec, sizeof rec, "%s/screen.receipt.txt", g_state);
    FILE *f = fopen(tmp, "wb");
    if (f) { fwrite(g_img, 1, (size_t)g_imgw * (size_t)g_imgh * 4, f); fclose(f); rename(tmp, raw); }
    FILE *r = fopen(rec, "w");
    if (r) { fprintf(r, "overlay_w=%d\noverlay_h=%d\n", g_imgw, g_imgh); fclose(r); }
}

/* ---------------- text projection (layer D) ---------------- */
static void put_utf8(FILE *f, uint32_t c) {
    if (c < 0x80) fputc((int)c, f);
    else if (c < 0x800) { fputc((int)(0xc0 | (c >> 6)), f); fputc((int)(0x80 | (c & 0x3f)), f); }
    else if (c < 0x10000) { fputc((int)(0xe0 | (c >> 12)), f); fputc((int)(0x80 | ((c >> 6) & 0x3f)), f); fputc((int)(0x80 | (c & 0x3f)), f); }
    else { fputc((int)(0xf0 | (c >> 18)), f); fputc((int)(0x80 | ((c >> 12) & 0x3f)), f); fputc((int)(0x80 | ((c >> 6) & 0x3f)), f); fputc((int)(0x80 | (c & 0x3f)), f); }
}
static void project_tab(int ti, const char *name) {
    Tab *t = &g_tab[ti];
    if (!t->used) return;
    char dst[PL + 40], tmp[PL + 60];
    snprintf(dst, sizeof dst, "%s/%s", g_state, name);
    snprintf(tmp, sizeof tmp, "%s/%s.tmp", g_state, name);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    Vt *v = &t->vt;
    fprintf(f, "CLIHQ-SCREEN seq=%ld tab=%d/%d cols=%d rows=%d cursor=%d,%d alt=%d title=%s\n", ++g_seq, ti + 1, MAXTAB, g_cols, g_rows, v->cx, v->cy, v->alt, t->title);
    for (int y = 0; y < g_rows; y++) {
        int last = -1;
        for (int x = 0; x < g_cols; x++) if (vt_at(v, x, y)->ch != ' ' && vt_at(v, x, y)->ch != 0) last = x;
        for (int x = 0; x <= last; x++) put_utf8(f, vt_at(v, x, y)->ch ? vt_at(v, x, y)->ch : ' ');
        fputc('\n', f);
    }
    fclose(f);
    rename(tmp, dst);
}

/* screen.txt = the active tab; screen_<n>.txt = every tab keeps its OWN file, rewritten when that tab changed */
static void write_projection(void) {
    for (int i = 0; i < MAXTAB; i++) if (g_tab[i].used && g_tab[i].dirty) { char n[32]; snprintf(n, sizeof n, "screen_%d.txt", i + 1); project_tab(i, n); g_tab[i].dirty = 0; }
    project_tab(g_active, "screen.txt");
}

/* "Claude is working" = its footer "esc to interrupt" is in one of the last 4 non-blank rows (higher up it is only quoted text) */
static int tab_busy(Tab *t) {
    int seen = 0;
    for (int y = g_rows - 1; y >= 0 && seen < 4; y--) {
        char s[256]; int n = 0, ink = 0;
        for (int x = 0; x < g_cols && n < 255; x++) {
            uint32_t c = vt_at(&t->vt, x, y)->ch;
            if (c && c != ' ') ink = 1;
            s[n++] = (c >= 32 && c < 127) ? (char)c : ' ';
        }
        s[n] = 0;
        if (!ink) continue;
        if (strstr(s, "esc to interrupt")) return 1;
        seen++;
    }
    return 0;
}

/* the mark stays 1.5 s after the footer was last seen, so a half-drawn frame does not blink it off */
static void update_marks(void) {
    long long now = now_ms();
    for (int i = 0; i < MAXTAB; i++) {
        Tab *t = &g_tab[i];
        if (!t->used) continue;
        if (tab_busy(t)) t->busy_until = now + 1500;
        else if (t->busy_until <= now) t->busy_until = 0;
        int mark = t->busy_until ? 1 + (int)((now / 400) % 4) : 0;
        if (mark != t->mark) { t->mark = mark; g_ui_dirty = 1; } /* only on change: write_ui touches state/, which wakes the inotify watch */
    }
}

/* ---------------- who is working (2026-12-28, owner: the voice window shows the same spinner per desk) ----------------
 * <house>/#.desktop/agents_live.<manager pid>.txt, one row "Emma N|busy or idle|job" (+ "|luna" when the folder name starts with luna) per tab that has Claude running in it; job = the last folder of Claude's working directory.
 * One file per window, so windows never overwrite each other; N is the lowest number no live window is using and stays with the tab while its Claude lives. Written only when a row
 * changes (atomic rename), removed with the last row. A reader ignores a file whose manager is gone; the next manager deletes it. */
#define LIVE_PREFIX "agents_live."
static int live_manager(long pid) {      /* is that pid still a cli-hq manager? */
    char p[64], c[32] = ""; snprintf(p, sizeof p, "/proc/%ld/comm", pid);
    FILE *f = fopen(p, "r"); if (!f) return 0;
    if (!fgets(c, sizeof c, f)) c[0] = 0;
    fclose(f); return !strncmp(c, "cli_hq_manager", 14);
}
/* the process named claude nearest below `pid` (the tab's pty_op -> shell -> ... -> claude), or 0 */
static int find_claude(int pid) {
    int q[64], depth[64], n = 1; q[0] = pid; depth[0] = 0;
    for (int i = 0; i < n; i++) {
        char p[80], c[32] = ""; snprintf(p, sizeof p, "/proc/%d/comm", q[i]);
        FILE *f = fopen(p, "r"); if (!f) continue;
        if (!fgets(c, sizeof c, f)) c[0] = 0;
        fclose(f);
        if (!strcmp(c, "claude\n")) return q[i];
        if (depth[i] >= 6) continue;
        snprintf(p, sizeof p, "/proc/%d/task/%d/children", q[i], q[i]);
        f = fopen(p, "r"); if (!f) continue;
        int kid; while (n < 64 && fscanf(f, "%d", &kid) == 1) { q[n] = kid; depth[n++] = depth[i] + 1; }
        fclose(f);
    }
    return 0;
}
static void claude_job(int pid, char *out, size_t cap) {
    char p[48], d[PL * 4]; snprintf(p, sizeof p, "/proc/%d/cwd", pid);
    ssize_t n = readlink(p, d, sizeof d - 1); out[0] = 0; if (n <= 0) return;
    d[n] = 0; char *gone = strstr(d, " (deleted)"); if (gone && !gone[10]) *gone = 0;
    char *b = strrchr(d, '/'); snprintf(out, cap, "%.*s", (int)cap - 1, b && b[1] ? b + 1 : d);
    for (char *c = out; *c; c++) if (*c == '|' || (unsigned char)*c < 32) *c = ' ';
}
/* the Emma numbers other live windows hold, as bits; files of dead managers are removed */
static unsigned long long live_taken(const char *dir) {
    unsigned long long used = 0; DIR *d = opendir(dir); if (!d) return 0;
    for (struct dirent *e; (e = readdir(d)); ) {
        long pid; int end = 0;
        if (sscanf(e->d_name, LIVE_PREFIX "%ld.txt%n", &pid, &end) != 1 || !end || e->d_name[end] || pid == (long)getpid()) continue;
        char p[PL + 300], l[200]; snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        if (!live_manager(pid)) { unlink(p); continue; }
        FILE *f = fopen(p, "r"); if (!f) continue;
        while (fgets(l, sizeof l, f)) { int k; if (sscanf(l, "Emma %d|", &k) == 1 && k > 0 && k < 64) used |= 1ULL << k; }
        fclose(f);
    }
    closedir(d); return used;
}
static void live_path(char *out, size_t cap, const char *ext) { snprintf(out, cap, "%s/#.desktop/" LIVE_PREFIX "%d.%s", g_house, (int)getpid(), ext); }
/* called every pass; looks at the processes every 2 s, or at once when a tab turns busy or idle */
static void publish_live(void) {
    static long long next; static unsigned last_bits; static char last[1024];
    unsigned bits = 0; for (int i = 0; i < MAXTAB; i++) if (g_tab[i].used && g_tab[i].mark) bits |= 1u << i;
    long long now = now_ms(); if (now < next && bits == last_bits) return;
    next = now + 2000; last_bits = bits;
    char dir[PL + 16], p[PL + 80], tmp[PL + 80], cur[1024] = ""; int len = 0;
    snprintf(dir, sizeof dir, "%s/#.desktop", g_house);
    snprintf(p, sizeof p, "%s/" LIVE_PREFIX "lock", dir);
    int lk = open(p, O_CREAT | O_RDWR | O_CLOEXEC, 0644); if (lk >= 0) flock(lk, LOCK_EX);      /* choosing a number and writing it is one step */
    unsigned long long used = live_taken(dir);
    for (int i = 0; i < MAXTAB; i++) if (g_tab[i].used && g_tab[i].agent) used |= 1ULL << g_tab[i].agent;
    for (int i = 0; i < MAXTAB; i++) {
        Tab *t = &g_tab[i]; if (!t->used) continue;
        int c = find_claude(t->pid); if (!c) { t->agent = 0; continue; }
        if (!t->agent) for (int k = 1; k < 64; k++) if (!(used & (1ULL << k))) { t->agent = k; used |= 1ULL << k; break; }
        char job[80]; claude_job(c, job, sizeof job);
        if (t->agent && len < (int)sizeof cur - 120) len += snprintf(cur + len, sizeof cur - (size_t)len, "Emma %d|%s|%s%s\n", t->agent, t->mark ? "busy" : "idle", job, strncasecmp(job, "luna", 4) ? "" : "|luna");   /* a folder named luna... is one of Luna's */
    }
    live_path(p, sizeof p, "txt");
    if (!len) { unlink(p); last[0] = 0; }
    else if (strcmp(cur, last) || access(p, F_OK)) {
        live_path(tmp, sizeof tmp, "tmp");
        FILE *f = fopen(tmp, "w");
        if (f) { fputs(cur, f); if (!fclose(f) && !rename(tmp, p)) memcpy(last, cur, sizeof last); else unlink(tmp); }
    }
    if (lk >= 0) close(lk);
}

/* ---------------- ui vars ---------------- */
static void write_ui(void) {
    char dst[PL + 40], tmp[PL + 40];
    snprintf(dst, sizeof dst, "%s/ui.txt", g_state);
    snprintf(tmp, sizeof tmp, "%s/ui.txt.tmp", g_state);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "canvas_raw=%s/screen.raw\n", g_state);
    fprintf(f, "interact_class=interact-active\ninteract_armed=1\ninteract_label=ON\n");
    fprintf(f, "bv_h1=%s/keys.txt\nbv_h2=%s/keyboard/history.txt\n", g_state, g_state);
    int shown = 0;
    static const char *const frame[5] = { "", " .", " ..", " ...", " .." };
    for (int i = 0; i < MAXTAB; i++) {
        fprintf(f, "t%d_label=%s%s\nt%d_cls=%s%s\nt%d_show=%s\n", i + 1, g_tab[i].used ? g_tab[i].title : "", frame[g_tab[i].mark], i + 1, i == g_active ? "active" : "", g_tab[i].mark ? " busy" : "", i + 1, g_tab[i].used ? "1" : "");
        if (g_tab[i].used) shown++;
    }
    fprintf(f, "new_show=%s\n", shown < MAXTAB ? "1" : "");
    fprintf(f, "mic_label=%s\nmic_cls=%s\nent_label=enter %s\n", g_voice > 0 ? "REC" : "mic", g_voice > 0 ? "active" : "", g_voice_enter ? "on" : "off");
    Tab *t = &g_tab[g_active];
    fprintf(f, "status=tab %d of %d   %dx%d%s\n", g_active + 1, shown, g_cols, g_rows, t->used && t->vt.alt ? "   [full-screen program]" : "");
    fclose(f);
    { /* only replace the file when its bytes changed: the renderer re-parses on every change */
        static char last[4096]; char cur[4096]; size_t n = 0; FILE *g = fopen(tmp, "r");
        if (g) { n = fread(cur, 1, sizeof cur, g); fclose(g); }
        static size_t ln = (size_t)-1;
        if (n == ln && n < sizeof cur && memcmp(cur, last, n) == 0) { unlink(tmp); return; }
        memcpy(last, cur, n < sizeof last ? n : sizeof last); ln = n;
    }
    rename(tmp, dst);
}

/* ---------------- tabs and ptys (layer A) ---------------- */
static void reg_child(int pid) {
    char op[PL + 80], me[32], ow[32], pidb[32];
    snprintf(op, sizeof op, "%s/&.widgits/_shared-lib/ops/+x/proc_reg_op.+x", g_house);
    if (access(op, X_OK) != 0) return;
    snprintf(pidb, sizeof pidb, "%d", pid);
    snprintf(ow, sizeof ow, "%d", (int)getpid());
    (void)me;
    pid_t rp = fork();
    if (rp == 0) { execl(op, op, g_house, "register", pidb, "owner", ow, "child", "cli-hq", "pty_op", (char *)NULL); _exit(127); }
    if (rp > 0) { int st; waitpid(rp, &st, 0); }
}

static int tab_open(const char *prog, char *const extra[]) {
    int slot = -1;
    for (int i = 0; i < MAXTAB; i++) if (!g_tab[i].used) { slot = i; break; }
    if (slot < 0) return -1;
    int pin[2], pout[2];
    if (pipe(pin) || pipe(pout)) return -1;
    char opx[PL + 40], size[PL + 40], c[16], r[16];
    snprintf(opx, sizeof opx, "%s/ops/+x/pty_op", g_pkg);
    snprintf(size, sizeof size, "%s/size.txt", g_state);
    snprintf(c, sizeof c, "%d", g_cols); snprintf(r, sizeof r, "%d", g_rows);
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        dup2(pin[0], 0); dup2(pout[1], 1); close(pin[0]); close(pin[1]); close(pout[0]); close(pout[1]);
        setenv("TERM", "xterm-256color", 1); setenv("COLORTERM", "truecolor", 1);
        const char *home = getenv("HOME"), *ho = getenv("HOUSE_OPEN");      /* "Open With" on a folder starts the shell there */
        if (!(ho && ho[0] && !chdir(ho)) && home && chdir(home)) { }
        unsetenv("HOUSE_OPEN");
        char *argv[16]; int n = 0;
        argv[n++] = opx; argv[n++] = "run"; argv[n++] = c; argv[n++] = r; argv[n++] = "--size-file"; argv[n++] = size; argv[n++] = "--";
        if (extra && extra[0]) { for (int i = 0; extra[i] && n < 14; i++) argv[n++] = extra[i]; }
        else { argv[n++] = (char *)prog; if (!strstr(prog, "sh")) { } else argv[n++] = "-i"; }
        argv[n] = NULL;
        execv(opx, argv);
        _exit(127);
    }
    close(pin[0]); close(pout[1]);
    fcntl(pout[0], F_SETFL, O_NONBLOCK);
    fcntl(pin[1], F_SETFD, FD_CLOEXEC); fcntl(pout[0], F_SETFD, FD_CLOEXEC);
    Tab *t = &g_tab[slot];
    memset(t, 0, sizeof *t);
    t->used = 1; t->pid = (int)pid; t->in_fd = pin[1]; t->out_fd = pout[0];
    snprintf(t->title, sizeof t->title, "%s %d", (extra && extra[0]) ? extra[0] : prog, slot + 1);
    { char *b = strrchr(t->title, '/'); if (b) memmove(t->title, b + 1, strlen(b + 1) + 1); }
    t->pri = calloc((size_t)g_cols * (size_t)g_rows, sizeof(VtCell));
    t->alt = calloc((size_t)g_cols * (size_t)g_rows, sizeof(VtCell));
    vt_init(&t->vt, t->pri, t->alt, g_cols, g_rows);
    t->dirty = 1;
    reg_child((int)pid);
    g_active = slot; g_ui_dirty = g_screen_dirty = g_proj_dirty = 1;
    return slot;
}

static void tab_close(int i) {
    Tab *t = &g_tab[i];
    if (!t->used) return;
    close(t->in_fd); close(t->out_fd); /* pty_op sees stdin EOF and its stdout closed: it hangs the child up (write fails -> break -> SIGHUP) */
    kill(t->pid, SIGTERM);
    int st; waitpid(t->pid, &st, 0);
    free(t->pri); free(t->alt);
    memset(t, 0, sizeof *t);
    if (g_active == i) { for (int k = 0; k < MAXTAB; k++) if (g_tab[k].used) { g_active = k; break; } }
    g_ui_dirty = g_screen_dirty = g_proj_dirty = 1;
}

static void tab_write(Tab *t, const char *b, int n) {
    if (!t->used) return;
    ssize_t w = write(t->in_fd, b, (size_t)n);
    (void)w;
}

/* a renderer key code -> bytes for the program */
static int code_bytes(int code, char *o) {
    switch (code) {
    case 13: o[0] = '\r'; return 1;
    case 27: o[0] = 27; return 1;
    case 8: o[0] = 0x7f; return 1;
    case 9: o[0] = '\t'; return 1;
    case 1002: memcpy(o, "\033[A", 3); return 3;
    case 1003: memcpy(o, "\033[B", 3); return 3;
    case 1001: memcpy(o, "\033[C", 3); return 3;
    case 1000: memcpy(o, "\033[D", 3); return 3;
    case 204: memcpy(o, "\033[5~", 4); return 4;
    case 205: memcpy(o, "\033[6~", 4); return 4;
    case 65535: memcpy(o, "\033[3~", 4); return 4; /* Delete */
    case 65360: memcpy(o, "\033[H", 3); return 3;   /* Home */
    case 65367: memcpy(o, "\033[F", 3); return 3;   /* End */
    case 65379: memcpy(o, "\033[2~", 4); return 4;  /* Insert */
    default: break;
    }
    if (code >= 1 && code <= 26) { o[0] = (char)code; return 1; } /* control keys (needs the renderer's generic ctrl fix, see cli-hq/CTRL-KEYS-PATCH.txt) */
    if (code >= 32 && code <= 126) { o[0] = (char)code; return 1; }
    if (code >= 160 && code < 0x110000) { /* a typed non-ASCII char arrives as its code point */
        uint32_t c = (uint32_t)code;
        if (c < 0x800) { o[0] = (char)(0xc0 | (c >> 6)); o[1] = (char)(0x80 | (c & 0x3f)); return 2; }
        if (c < 0x10000) { o[0] = (char)(0xe0 | (c >> 12)); o[1] = (char)(0x80 | ((c >> 6) & 0x3f)); o[2] = (char)(0x80 | (c & 0x3f)); return 3; }
    }
    return 0;
}

static int unesc(const char *s, char *o, int cap) {
    int n = 0;
    for (; *s && n < cap - 1; s++) {
        if (*s != '\\') { o[n++] = *s; continue; }
        s++;
        if (!*s) break;
        if (*s == 'n') o[n++] = '\n'; else if (*s == 'r') o[n++] = '\r'; else if (*s == 't') o[n++] = '\t'; else if (*s == 'e') o[n++] = 27;
        else if (*s == '\\') o[n++] = '\\';
        else if (*s == 'x' && s[1] && s[2]) { char h[3] = { s[1], s[2], 0 }; o[n++] = (char)strtol(h, NULL, 16); s += 2; }
        else o[n++] = *s;
    }
    return n;
}

/* ---------------- inbound files ---------------- */
static long g_off_keys = 0, g_off_hist = 0, g_off_cmd = 0;

static void send_code(int code) {
    char b[8]; int n = code_bytes(code, b);
    if (n > 0) tab_write(&g_tab[g_active], b, n);
}

/* ---------------- voice (2026-12-28): the mic button ---------------- */
/* "VOICE" = start ONE voice session (voice_to_term, a child of this manager: it records a window of up to 30 s with the mic_on / mic_off sounds, transcribes it and types the text into the ACTIVE tab);
 * "VOICE" again while it runs = stop the window early (SIGUSR1: hold-to-talk without a key grab); "VOICE_ENTER" flips whether the text is sent with Enter (off by default: a misheard command must not run).
 * The renderer appends two numbers to every button action: the tail is ignored. CLI_HQ_VOICE_ARGS (space separated, at most 6 words) adds arguments for tests (--file clip.wav). */
static void voice_toggle(void) {
    if (g_voice > 0) { kill(g_voice, SIGUSR1); return; }
    char op[PL + 80], cue[PL + 40];
    snprintf(op, sizeof op, "%s/&.widgits/listener/ops/+x/voice_to_term.+x", g_house);
    snprintf(cue, sizeof cue, "%s/#.desktop/ui_cue.txt", g_house);
    if (access(op, X_OK) != 0) return;
    static char extra[512]; const char *ev = getenv("CLI_HQ_VOICE_ARGS"); snprintf(extra, sizeof extra, "%s", ev ? ev : "");
    char *args[24]; int n = 0;
    args[n++] = op; args[n++] = g_pkg; args[n++] = "--seconds"; args[n++] = "30"; args[n++] = "--mic-level"; args[n++] = "20"; args[n++] = "--cue"; args[n++] = cue;
    if (g_voice_enter) args[n++] = "--enter";
    for (char *tok = strtok(extra, " "); tok && n < 22; tok = strtok(NULL, " ")) args[n++] = tok;
    args[n] = NULL;
    pid_t p = fork();
    if (p == 0) { execv(op, args); _exit(127); }
    if (p > 0) { g_voice = p; reg_child((int)p); g_ui_dirty = 1; }
}
static void voice_reap(void) {
    if (g_voice <= 0) return;
    int st; pid_t r = waitpid(g_voice, &st, WNOHANG);
    if (r == g_voice || r < 0) { g_voice = 0; g_ui_dirty = 1; }
}

static void do_cmd(char *line) {
    char *nl = strchr(line, '\n'); if (nl) *nl = 0;
    if (!strncmp(line, "TAB ", 4)) { int n = atoi(line + 4) - 1; if (n >= 0 && n < MAXTAB && g_tab[n].used) { g_active = n; g_ui_dirty = g_screen_dirty = g_proj_dirty = 1; g_tab[n].dirty = 1; } }
    else if (!strncmp(line, "NEW", 3)) { /* "NEW" = a login shell tab; "NEWP prog args" = that program (the renderer appends 2 numbers to every button action, so plain NEW must ignore its tail) */
        char *args[8]; int n = 0; char *p = line + 3;
        if (line[3] != 'P') p = line + strlen(line); else p = line + 4;
        for (char *tok = strtok(p, " "); tok && n < 7; tok = strtok(NULL, " ")) args[n++] = tok;
        args[n] = NULL;
        const char *sh = getenv("SHELL"); if (!sh || !*sh) sh = "/bin/bash";
        char *dflt[3] = { (char *)sh, "-i", NULL };
        tab_open(sh, n ? args : dflt);
    }
    else if (!strcmp(line, "CLOSE")) { tab_close(g_active); }
    else if (!strncmp(line, "SEND ", 5)) { char b[512]; int n = unesc(line + 5, b, sizeof b); tab_write(&g_tab[g_active], b, n); }
    else if (!strncmp(line, "KEY ", 4)) send_code(atoi(line + 4));
    else if (!strncmp(line, "VOICE_ENTER", 11)) { g_voice_enter = !g_voice_enter; g_ui_dirty = 1; }
    else if (!strncmp(line, "VOICE", 5)) voice_toggle();
    else if (!strcmp(line, "QUIT")) g_quit = 1;
}

/* read new bytes of a file from *off; returns malloc'd text or NULL */
static char *read_new(const char *path, long *off) {
    struct stat st;
    if (stat(path, &st) != 0) return NULL;
    if (st.st_size < *off) *off = 0;
    if (st.st_size == *off) return NULL;
    FILE *f = fopen(path, "r");
    if (!f) return NULL;
    fseek(f, *off, SEEK_SET);
    long want = st.st_size - *off; if (want > 65536) want = 65536;
    char *b = malloc((size_t)want + 1);
    size_t n = fread(b, 1, (size_t)want, f);
    fclose(f);
    b[n] = 0;
    *off += (long)n;
    return b;
}
static void trim_if_big(const char *path, long *off) {
    struct stat st;
    if (stat(path, &st) == 0 && st.st_size > 16384 && st.st_size == *off) { if (truncate(path, 0) == 0) *off = 0; }
}

static void poll_inbound(void) {
    char p[PL + 60];
    snprintf(p, sizeof p, "%s/cmd.txt", g_state);
    char *b = read_new(p, &g_off_cmd);
    if (b) { for (char *l = strtok(b, "\n"); l; l = strtok(NULL, "\n")) do_cmd(l); free(b); trim_if_big(p, &g_off_cmd); }
    /* keys: ordinary keys come from keys.txt as "<code> <monotonic ms>", Enter and Esc from keyboard/history.txt as "KEY_PRESSED: <code>" (the renderer routes them apart, and only the first
     * carries a time). To keep typing order, the history lines get the time of this wake-up and are merged between the timed keys. */
    long long tw = now_ms();
    long kts[512]; int kc[512], nk = 0, hc[512], nh = 0;
    snprintf(p, sizeof p, "%s/keys.txt", g_state);
    b = read_new(p, &g_off_keys);
    if (b) { for (char *l = strtok(b, "\n"); l && nk < 512; l = strtok(NULL, "\n")) { long long ts = 0; int code = 0; if (sscanf(l, "%d %lld", &code, &ts) >= 1 && code) { kc[nk] = code; kts[nk++] = (long)(ts ? ts : tw); } } free(b); trim_if_big(p, &g_off_keys); }
    snprintf(p, sizeof p, "%s/keyboard/history.txt", g_state);
    b = read_new(p, &g_off_hist);
    if (b) { for (char *l = strtok(b, "\n"); l && nh < 512; l = strtok(NULL, "\n")) { int code = 0; if (sscanf(l, "KEY_PRESSED: %d", &code) == 1 && code) hc[nh++] = code; } free(b); trim_if_big(p, &g_off_hist); }
    int ki = 0;
    while (ki < nk && kts[ki] <= (long)tw - 1) { send_code(kc[ki]); ki++; } /* the timed keys that happened before this wake-up come first */
    for (int i = 0; i < nh; i++) send_code(hc[i]);
    while (ki < nk) { send_code(kc[ki]); ki++; }
}

/* the renderer writes "<w> <h>" to <pkg>/canvas_view.txt when the window class user-resizable gives the canvas the whole window (khtpm_core_render: it renders exactly that pixel size 1:1).
 * Follow it: grid = whole cells that fit, image = exactly the box, every tab is resized and its pty told (size.txt + SIGUSR1). */
static long long g_view_mt = 0;
static void apply_view(void) {
    char p[PL + 40]; struct stat st;
    snprintf(p, sizeof p, "%s/canvas_view.txt", g_pkg);
    if (stat(p, &st) != 0) return;
    long long mt = (long long)st.st_mtim.tv_sec * 1000000000LL + st.st_mtim.tv_nsec;
    if (mt == g_view_mt) return;
    g_view_mt = mt;
    int w = 0, h = 0; FILE *f = fopen(p, "r"); if (!f) return;
    if (fscanf(f, "%d %d", &w, &h) != 2) { fclose(f); return; }
    fclose(f);
    if (w < 20 * CW || h < 5 * CHH || w > 4000 || h > 3000) return;
    int nc = w / CW, nr = h / CHH;
    if (nc > 200) nc = 200;
    if (nr > 80) nr = 80;
    if (w == g_imgw && h == g_imgh) return;
    unsigned char *ni = calloc((size_t)w * (size_t)h, 4);
    if (!ni) return;
    free(g_img); g_img = ni; g_imgw = w; g_imgh = h;
    if (nc != g_cols || nr != g_rows) {
        for (int i = 0; i < MAXTAB; i++) if (g_tab[i].used) {
            Tab *t = &g_tab[i];
            VtCell *np = calloc((size_t)nc * (size_t)nr, sizeof(VtCell)), *na = calloc((size_t)nc * (size_t)nr, sizeof(VtCell));
            if (!np || !na) { free(np); free(na); continue; }
            vt_resize(&t->vt, np, na, nc, nr);
            free(t->pri); free(t->alt); t->pri = np; t->alt = na;
        }
        g_cols = nc; g_rows = nr;
        char sz[PL + 40]; snprintf(sz, sizeof sz, "%s/size.txt", g_state);
        FILE *sf = fopen(sz, "w"); if (sf) { fprintf(sf, "%d %d\n", g_cols, g_rows); fclose(sf); }
        for (int i = 0; i < MAXTAB; i++) if (g_tab[i].used) kill(g_tab[i].pid, SIGUSR1);
    }
    g_ui_dirty = g_screen_dirty = g_proj_dirty = 1;
}

int main(int argc, char **argv) {
    if (argc >= 4 && !strcmp(argv[1], "ctl")) { /* cli_hq_manager ctl <pkg> <command...> */
        char path[PL + 40]; snprintf(path, sizeof path, "%s/state/cmd.txt", argv[2]);
        FILE *f = fopen(path, "a"); if (!f) return 1;
        int last = argc;
        if (!strcmp(argv[3], "NEW") || !strcmp(argv[3], "CLOSE") || !strcmp(argv[3], "QUIT")) last = 4; /* the renderer appends 2 numbers to every action: drop them */
        else if (!strcmp(argv[3], "TAB") && argc > 5) last = 5;
        else if (strchr(argv[3], 32) && !strncmp(argv[3], "TAB ", 4)) last = 4;
        for (int i = 3; i < last; i++) fprintf(f, "%s%s", i > 3 ? " " : "", argv[i]);
        fputc('\n', f); fclose(f); return 0;
    }
    if (argc < 3) { fprintf(stderr, "usage: cli_hq_manager <house> <pkg> [id]\n       cli_hq_manager ctl <pkg> <command...>\n"); return 2; }
    snprintf(g_house, sizeof g_house, "%s", argv[1]);
    snprintf(g_pkg, sizeof g_pkg, "%s", argv[2]);
    snprintf(g_state, sizeof g_state, "%s/state", g_pkg);
    if (getenv("CLI_HQ_COLS")) g_cols = atoi(getenv("CLI_HQ_COLS"));
    if (getenv("CLI_HQ_ROWS")) g_rows = atoi(getenv("CLI_HQ_ROWS"));
    if (g_cols < 20 || g_cols > 200) g_cols = 80;
    if (g_rows < 5 || g_rows > 80) g_rows = 24;
    mkdir(g_state, 0777);
    { char d[PL + 40]; snprintf(d, sizeof d, "%s/keyboard", g_state); mkdir(d, 0777); }
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = on_term;
    sigaction(SIGTERM, &sa, NULL); sigaction(SIGHUP, &sa, NULL); sigaction(SIGINT, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);
    g_imgw = g_cols * CW; g_imgh = g_rows * CHH;
    g_img = calloc((size_t)g_imgw * (size_t)g_imgh, 4);
    /* start empty: old relay lines from a previous run are never replayed */
    { char p[PL + 60]; const char *n[3] = { "keys.txt", "keyboard/history.txt", "cmd.txt" };
      for (int i = 0; i < 3; i++) { snprintf(p, sizeof p, "%s/%s", g_state, n[i]); FILE *f = fopen(p, "w"); if (f) fclose(f); } }
    { char sz[PL + 40]; snprintf(sz, sizeof sz, "%s/size.txt", g_state); FILE *f = fopen(sz, "w"); if (f) { fprintf(f, "%d %d\n", g_cols, g_rows); fclose(f); } }
    const char *sh = getenv("CLI_HQ_SHELL"); if (!sh || !*sh) sh = getenv("SHELL"); if (!sh || !*sh) sh = "/bin/bash";
    if (tab_open(sh, NULL) < 0) { fprintf(stderr, "cli-hq: cannot open the first tab\n"); return 1; }
    pid_t owner = getppid();
    int ifd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (ifd >= 0) {
        inotify_add_watch(ifd, g_state, IN_MODIFY | IN_CLOSE_WRITE | IN_CREATE | IN_MOVED_TO);
        char d[PL + 40]; snprintf(d, sizeof d, "%s/keyboard", g_state);
        inotify_add_watch(ifd, d, IN_MODIFY | IN_CLOSE_WRITE | IN_CREATE);
        inotify_add_watch(ifd, g_pkg, IN_CLOSE_WRITE | IN_MOVED_TO | IN_CREATE);
    }
    long long last_draw = 0;
    write_ui();
    while (!g_quit) {
        struct pollfd pf[MAXTAB + 1]; int idx[MAXTAB + 1], n = 0;
        for (int i = 0; i < MAXTAB; i++) if (g_tab[i].used) { pf[n].fd = g_tab[i].out_fd; pf[n].events = POLLIN; pf[n].revents = 0; idx[n++] = i; }
        int ni = -1;
        if (ifd >= 0) { pf[n].fd = ifd; pf[n].events = POLLIN; pf[n].revents = 0; ni = n; idx[n++] = -1; }
        int any_busy = 0; for (int i = 0; i < MAXTAB; i++) if (g_tab[i].used && g_tab[i].mark) any_busy = 1;
        int wait = (g_screen_dirty || g_proj_dirty) ? 15 : any_busy ? 200 : 1000;
        int pr = poll(pf, (nfds_t)n, wait);
        if (pr < 0 && errno != EINTR) break;
        if (pr > 0) for (int k = 0; k < n; k++) {
            if (!pf[k].revents) continue;
            if (k == ni) { char junk[2048]; while (read(ifd, junk, sizeof junk) > 0) { } poll_inbound(); continue; }
            Tab *t = &g_tab[idx[k]];
            unsigned char b[4096];
            ssize_t r = read(t->out_fd, b, sizeof b);
            if (r > 0) {
                vt_feed(&t->vt, b, (int)r);
                if (t->vt.nrep > 0) { tab_write(t, t->vt.rep, t->vt.nrep); t->vt.nrep = 0; }
                t->dirty = 1; g_proj_dirty = 1;
                if (idx[k] == g_active) g_screen_dirty = 1;
            } else if (r == 0 || (r < 0 && errno != EAGAIN && errno != EINTR)) { /* the program ended */
                int was = idx[k];
                tab_close(was);
                int any = 0; for (int i = 0; i < MAXTAB; i++) if (g_tab[i].used) any = 1;
                if (!any) { g_quit = 1; if (owner > 1) kill(owner, SIGTERM); } /* the last program ended: close our own window (its renderer is our owner) */
                break;
            }
        }
        if (getppid() != owner) g_quit = 1; /* the renderer (our owner) is gone: the window closed */
        apply_view();
        voice_reap();
        poll_inbound(); /* also catches a missed inotify event */
        long long t = now_ms();
        if (g_screen_dirty && t - last_draw >= 33) { write_canvas(); g_screen_dirty = 0; last_draw = t; g_ui_dirty = 1; }
        if (g_proj_dirty && t - last_draw >= 0 && !g_screen_dirty) { write_projection(); g_proj_dirty = 0; }
        update_marks();
        publish_live();
        if (g_ui_dirty) { write_ui(); g_ui_dirty = 0; }
    }
    if (g_voice > 0) { kill(g_voice, SIGTERM); int vs; waitpid(g_voice, &vs, 0); }
    for (int i = 0; i < MAXTAB; i++) tab_close(i);
    { char p[PL + 80]; live_path(p, sizeof p, "txt"); unlink(p); }
    return 0;
}
