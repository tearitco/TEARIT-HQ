/* vt_core.c - a small VT100/xterm grid (cli-hq layer B, draft). Text-include: #include this file.
 * No globals. Vt is the grid. vt_init points it at two caller buffers (normal and alternate).
 * vt_feed consumes bytes. Cell = codepoint + fg + bg + attrs.
 * Supported: printable and UTF-8, CR LF BS TAB, CSI A B C D H f G d, erase J K,
 * scroll region r, scroll S and T, SGR 0 1 4 7 30-37 40-47 90-97 38;5;n 48;5;n 38;2;r;g;b,
 * alternate screen ?1049, save/restore ESC 7/8 and CSI s/u, insert line L, delete line M.
 * Anything else is consumed when it is a known shape (OSC, other CSI) and otherwise left unapplied.
 * st.c and libvterm were not copied.
 * Reviewed and fixed by the cli-hq builder 2026-12-23. CHANGES vs Grok draft: (1) ESC ( ) * + # % and one more byte were printed as text (ESC ( B in every vim and bash startup): now swallowed;
 *   (2) CSI > ... m (private SGR) and CSI ? ... m applied SGR: now ignored; (3) added CSI P (delete char), @ (insert char), X (erase char), E, F, e, `, and ESC E;
 *   (4) erase uses the current background (BCE, as xterm-256color promises; vim paints with it); (5) ?1049 saves the cursor on entry and restores it on exit;
 *   (6) ?25 cursor visibility; (7) answers CSI 5 n, CSI 6 n and CSI c into v->rep (the caller writes it to the pty) so programs that ask do not hang;
 *   (8) the clamp one-liners that hid misleading indentation. Not supported (stated, not hidden): scrollback, wide characters, combining marks, DEC line drawing
 *   charset (ESC ( 0 is swallowed, the glyphs print as ASCII), colon sub-parameters in SGR, mouse reporting, deferred-wrap exactness at the last column.
 */
#ifndef VT_CORE_C
#define VT_CORE_C
#include <stdint.h>
#include <string.h>

enum { VT_BOLD = 1, VT_UNDER = 2, VT_REV = 4, VT_FG24 = 8, VT_BG24 = 16 };

typedef struct { uint32_t ch, fg, bg; unsigned char attr; } VtCell;
typedef struct {
    int cols, rows, cx, cy, top, bot, sx, sy, alt, cur_vis, ax, ay, nrep;
    char rep[64]; /* bytes the terminal must send back to the program (answers to CSI 5n 6n c); the caller drains it */
    int skip; /* bytes still to swallow after an ESC intermediate */
    unsigned attr;
    uint32_t fg, bg;
    VtCell *pri, *altg;
    int st; /* 0 ground, 1 esc, 2 csi, 3 osc */
    char seq[96];
    int sn, priv;
    uint32_t u; int need, got;
} Vt;

static VtCell *vt_grid(Vt *v) { return v->alt ? v->altg : v->pri; }
static VtCell *vt_at(Vt *v, int x, int y) { return vt_grid(v) + y * v->cols + x; }
static void vt_clear_cell(Vt *v, VtCell *c) { c->ch = ' '; c->fg = 7; c->bg = v->bg; c->attr = (unsigned char)(v->attr & VT_BG24); }
static void vt_clear_region(Vt *v, int x0, int y0, int x1, int y1) {
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++)
        if (x >= 0 && y >= 0 && x < v->cols && y < v->rows) vt_clear_cell(v, vt_at(v, x, y));
}
static void vt_init(Vt *v, VtCell *pri, VtCell *alt, int cols, int rows) {
    memset(v, 0, sizeof *v);
    v->cols = cols; v->rows = rows; v->bot = rows - 1; v->fg = 7; v->cur_vis = 1; v->pri = pri; v->altg = alt;
    vt_clear_region(v, 0, 0, cols - 1, rows - 1);
    v->alt = 1; vt_clear_region(v, 0, 0, cols - 1, rows - 1); v->alt = 0;
}
static void vt_clamp(Vt *v) {
    if (v->cx < 0) v->cx = 0;
    if (v->cy < 0) v->cy = 0;
    if (v->cx >= v->cols) v->cx = v->cols - 1;
    if (v->cy >= v->rows) v->cy = v->rows - 1;
}
static void vt_scroll(Vt *v, int dy) {
    int y0 = v->top, y1 = v->bot; if (y1 < y0) return;
    if (dy > 0) {
        for (int y = y0; y <= y1 - dy; y++) memcpy(vt_at(v, 0, y), vt_at(v, 0, y + dy), (size_t)v->cols * sizeof(VtCell));
        vt_clear_region(v, 0, y1 - dy + 1, v->cols - 1, y1);
    } else if (dy < 0) {
        dy = -dy;
        for (int y = y1; y >= y0 + dy; y--) memcpy(vt_at(v, 0, y), vt_at(v, 0, y - dy), (size_t)v->cols * sizeof(VtCell));
        vt_clear_region(v, 0, y0, v->cols - 1, y0 + dy - 1);
    }
}
static void vt_put(Vt *v, uint32_t ch) {
    if (v->cx >= v->cols) { v->cx = 0; if (v->cy == v->bot) vt_scroll(v, 1); else if (v->cy < v->rows - 1) v->cy++; }
    VtCell *c = vt_at(v, v->cx, v->cy);
    c->ch = ch; c->fg = v->fg; c->bg = v->bg; c->attr = (unsigned char)v->attr;
    v->cx++;
}
static int vt_p(Vt *v, int i, int def) {
    int n = 0, any = 0;
    while (v->seq[i] >= '0' && v->seq[i] <= '9') { any = 1; n = n * 10 + v->seq[i] - '0'; i++; }
    return any ? n : def;
}
static int vt_next(Vt *v, int *i) { while (v->seq[*i] && v->seq[*i] != ';') (*i)++; if (v->seq[*i] == ';') (*i)++; return *i; }

static void vt_sgr(Vt *v) {
    int i = 0;
    if (!v->seq[0]) { v->attr &= ~(VT_BOLD | VT_UNDER | VT_REV | VT_FG24 | VT_BG24); v->fg = 7; v->bg = 0; return; }
    while (v->seq[i]) {
        int a = vt_p(v, i, 0); vt_next(v, &i);
        if (a == 0) { v->attr &= ~(VT_BOLD | VT_UNDER | VT_REV | VT_FG24 | VT_BG24); v->fg = 7; v->bg = 0; }
        else if (a == 1) v->attr |= VT_BOLD;
        else if (a == 4) v->attr |= VT_UNDER;
        else if (a == 7) v->attr |= VT_REV;
        else if (a == 22) v->attr &= ~VT_BOLD;
        else if (a == 24) v->attr &= ~VT_UNDER;
        else if (a == 27) v->attr &= ~VT_REV;
        else if (a >= 30 && a <= 37) { v->fg = (uint32_t)(a - 30); v->attr &= ~VT_FG24; }
        else if (a >= 40 && a <= 47) { v->bg = (uint32_t)(a - 40); v->attr &= ~VT_BG24; }
        else if (a >= 90 && a <= 97) { v->fg = (uint32_t)(a - 90 + 8); v->attr &= ~VT_FG24; }
        else if (a >= 100 && a <= 107) { v->bg = (uint32_t)(a - 100 + 8); v->attr &= ~VT_BG24; }
        else if (a == 39) { v->fg = 7; v->attr &= ~VT_FG24; }
        else if (a == 49) { v->bg = 0; v->attr &= ~VT_BG24; }
        else if (a == 38 || a == 48) {
            int mode = vt_p(v, i, 0); vt_next(v, &i);
            if (mode == 5) { int n = vt_p(v, i, 0); vt_next(v, &i); if (a == 38) { v->fg = (uint32_t)n; v->attr &= ~VT_FG24; } else { v->bg = (uint32_t)n; v->attr &= ~VT_BG24; } }
            else if (mode == 2) {
                int r = vt_p(v, i, 0); vt_next(v, &i); int g = vt_p(v, i, 0); vt_next(v, &i); int b = vt_p(v, i, 0); vt_next(v, &i);
                uint32_t rgb = ((uint32_t)(r & 255) << 16) | ((uint32_t)(g & 255) << 8) | (uint32_t)(b & 255);
                if (a == 38) { v->fg = rgb; v->attr |= VT_FG24; } else { v->bg = rgb; v->attr |= VT_BG24; }
            }
        }
    }
}
static void vt_reply(Vt *v, const char *s, int l) {
    if (v->nrep < 0 || l < 0 || v->nrep + l > (int)sizeof v->rep) return;
    memcpy(v->rep + v->nrep, s, (size_t)l);
    v->nrep += l;
}
static void vt_csi(Vt *v, int fin) {
    int n = vt_p(v, 0, 1), i = 0;
    if (fin == 'A') { v->cy -= n; vt_clamp(v); }
    else if (fin == 'B') { v->cy += n; vt_clamp(v); }
    else if (fin == 'C') { v->cx += n; vt_clamp(v); }
    else if (fin == 'D') { v->cx -= n; vt_clamp(v); }
    else if (fin == 'G') { v->cx = vt_p(v, 0, 1) - 1; vt_clamp(v); }
    else if (fin == 'd') { v->cy = vt_p(v, 0, 1) - 1; vt_clamp(v); }
    else if (fin == 'H' || fin == 'f') {
        int row = vt_p(v, 0, 1); vt_next(v, &i); int col = vt_p(v, i, 1);
        v->cy = row - 1; v->cx = col - 1; vt_clamp(v);
    } else if (fin == 'J') {
        int m = vt_p(v, 0, 0);
        if (m == 2 || m == 3) vt_clear_region(v, 0, 0, v->cols - 1, v->rows - 1);
        else if (m == 1) { vt_clear_region(v, 0, 0, v->cols - 1, v->cy - 1); vt_clear_region(v, 0, v->cy, v->cx, v->cy); }
        else { vt_clear_region(v, v->cx, v->cy, v->cols - 1, v->cy); vt_clear_region(v, 0, v->cy + 1, v->cols - 1, v->rows - 1); }
    } else if (fin == 'K') {
        int m = vt_p(v, 0, 0);
        if (m == 2) vt_clear_region(v, 0, v->cy, v->cols - 1, v->cy);
        else if (m == 1) vt_clear_region(v, 0, v->cy, v->cx, v->cy);
        else vt_clear_region(v, v->cx, v->cy, v->cols - 1, v->cy);
    } else if (fin == 'r' && !v->priv) {
        int top = vt_p(v, 0, 1); vt_next(v, &i); int bot = vt_p(v, i, v->rows);
        if (top < 1) top = 1;
        if (bot > v->rows) bot = v->rows;
        if (top < bot) { v->top = top - 1; v->bot = bot - 1; }
        v->cx = 0; v->cy = 0;
    } else if (fin == 'S') vt_scroll(v, n);
    else if (fin == 'T') vt_scroll(v, -n);
    else if (fin == 'L') { int y, k; if (v->cy < v->top || v->cy > v->bot) return; for (k = 0; k < n; k++) { for (y = v->bot; y > v->cy; y--) memcpy(vt_at(v, 0, y), vt_at(v, 0, y - 1), (size_t)v->cols * sizeof(VtCell)); vt_clear_region(v, 0, v->cy, v->cols - 1, v->cy); } }
    else if (fin == 'M') { int y, k; if (v->cy < v->top || v->cy > v->bot) return; for (k = 0; k < n; k++) { for (y = v->cy; y < v->bot; y++) memcpy(vt_at(v, 0, y), vt_at(v, 0, y + 1), (size_t)v->cols * sizeof(VtCell)); vt_clear_region(v, 0, v->bot, v->cols - 1, v->bot); } }
    else if (fin == 'm' && !v->priv) vt_sgr(v);
    else if (fin == 'h' || fin == 'l') {
        /* alternate screen: CSI ? 1049 h / l (also 47 and 1047) */
        int on = fin == 'h';
        if (v->priv && (n == 1049 || n == 47 || n == 1047)) {
            if (on && !v->alt) { v->ax = v->cx; v->ay = v->cy; }
            if (!on && v->alt && n == 1049) { v->cx = v->ax; v->cy = v->ay; vt_clamp(v); }
            v->alt = on ? 1 : 0; if (on) { vt_clear_region(v, 0, 0, v->cols - 1, v->rows - 1); v->cx = v->cy = 0; }
        } else if (v->priv && n == 25) v->cur_vis = on;
    } else if (fin == 'P') {
        int k = n; if (k > v->cols - v->cx) k = v->cols - v->cx;
        for (int x = v->cx; x < v->cols; x++) { if (x + k < v->cols) *vt_at(v, x, v->cy) = *vt_at(v, x + k, v->cy); else vt_clear_cell(v, vt_at(v, x, v->cy)); }
    } else if (fin == '@') {
        int k = n; if (k > v->cols - v->cx) k = v->cols - v->cx;
        for (int x = v->cols - 1; x >= v->cx; x--) { if (x - k >= v->cx) *vt_at(v, x, v->cy) = *vt_at(v, x - k, v->cy); else vt_clear_cell(v, vt_at(v, x, v->cy)); }
    } else if (fin == 'X') vt_clear_region(v, v->cx, v->cy, v->cx + n - 1, v->cy);
    else if (fin == 'E') { v->cy += n; v->cx = 0; vt_clamp(v); }
    else if (fin == 'F') { v->cy -= n; v->cx = 0; vt_clamp(v); }
    else if (fin == 'e') { v->cy += n; vt_clamp(v); }
    else if (fin == '`') { v->cx = n - 1; vt_clamp(v); }
    else if (fin == 'n' && !v->priv) {
        int q = vt_p(v, 0, 0);
        if (q == 5) vt_reply(v, "\033[0n", 4);
        else if (q == 6) { char t[24]; int l = snprintf(t, sizeof t, "\033[%d;%dR", v->cy + 1, v->cx + 1); vt_reply(v, t, l); }
    } else if (fin == 'c' && !v->priv && vt_p(v, 0, 0) == 0) {
        vt_reply(v, "\033[?6c", 5);
    } else if (fin == 's') { v->sx = v->cx; v->sy = v->cy; }
    else if (fin == 'u') { v->cx = v->sx; v->cy = v->sy; vt_clamp(v); }
}
static void vt_byte(Vt *v, unsigned char b) {
    if (v->st == 3) { if (b == 0x07 || b == 0x18 || b == 0x1a) v->st = 0; else if (b == 0x1b) v->st = 1; return; }
    if (v->skip) { v->skip--; return; }
    if (v->st == 1) {
        v->st = 0;
        if (b == '(' || b == ')' || b == '*' || b == '+' || b == '#' || b == '%') { v->skip = 1; return; }
        if (b == 'E') { v->cx = 0; if (v->cy == v->bot) vt_scroll(v, 1); else if (v->cy < v->rows - 1) v->cy++; return; }
        if (b == '[') { v->st = 2; v->sn = 0; v->priv = 0; v->seq[0] = 0; return; }
        if (b == ']') { v->st = 3; return; }
        if (b == '7') { v->sx = v->cx; v->sy = v->cy; return; }
        if (b == '8') { v->cx = v->sx; v->cy = v->sy; vt_clamp(v); return; }
        if (b == 'D') { if (v->cy == v->bot) vt_scroll(v, 1); else v->cy++; return; }
        if (b == 'M') { if (v->cy == v->top) vt_scroll(v, -1); else if (v->cy > 0) v->cy--; return; }
        if (b == 'c') { vt_init(v, v->pri, v->altg, v->cols, v->rows); return; }
        return;
    }
    if (v->st == 2) {
        if (v->sn == 0 && (b == '?' || b == '>')) { v->priv = 1; return; }
        if (b >= 0x20 && b <= 0x3f) { if (v->sn < (int)sizeof v->seq - 1) v->seq[v->sn++] = (char)b; return; }
        v->seq[v->sn] = 0; v->st = 0; vt_csi(v, b); return;
    }
    if (v->need) {
        if ((b & 0xc0) == 0x80) { v->u = (v->u << 6) | (b & 0x3f); if (--v->need == 0) vt_put(v, v->u); return; }
        v->need = 0;
    }
    if (b < 0x20) {
        if (b == '\r') v->cx = 0;
        else if (b == '\n') { if (v->cy == v->bot) vt_scroll(v, 1); else v->cy++; }
        else if (b == '\b') { if (v->cx > 0) v->cx--; }
        else if (b == '\t') { v->cx = (v->cx + 8) & ~7; if (v->cx >= v->cols) v->cx = v->cols - 1; }
        else if (b == 0x1b) v->st = 1;
        return;
    }
    if (b < 0x80) { vt_put(v, b); return; }
    if ((b & 0xe0) == 0xc0) { v->u = b & 0x1f; v->need = 1; }
    else if ((b & 0xf0) == 0xe0) { v->u = b & 0x0f; v->need = 2; }
    else if ((b & 0xf8) == 0xf0) { v->u = b & 0x07; v->need = 3; }
}
static void vt_feed(Vt *v, const unsigned char *p, int n) { for (int i = 0; i < n; i++) vt_byte(v, p[i]); }
/* vt_resize: move the grid into two new caller buffers of cols x rows (builder 2026-12-23, for the resizable window). Cells that still fit are kept; when the
 * cursor row no longer fits the top rows scroll off (like a shell window made shorter); the scroll region resets; the cursor is clamped. The caller frees the old buffers. */
static void vt_resize(Vt *v, VtCell *npri, VtCell *nalt, int cols, int rows) {
    VtCell *op = v->pri, *oa = v->altg;
    int oc = v->cols, orow = v->rows, mc = cols < oc ? cols : oc;
    int shift = v->cy - (rows - 1); if (shift < 0) shift = 0;
    v->cols = cols; v->rows = rows; v->pri = npri; v->altg = nalt;
    for (int pass = 0; pass < 2; pass++) {
        VtCell *dst = pass ? nalt : npri, *src = pass ? oa : op;
        for (int i = 0; i < cols * rows; i++) vt_clear_cell(v, dst + i);
        for (int y = 0; y < rows; y++) {
            int sy = y + shift;
            if (sy >= orow) break;
            memcpy(dst + y * cols, src + sy * oc, (size_t)mc * sizeof(VtCell));
        }
    }
    v->cy -= shift; v->sy -= shift; v->ay -= shift;
    v->top = 0; v->bot = rows - 1;
    vt_clamp(v);
    if (v->sx >= cols) v->sx = cols - 1;
    if (v->sy < 0) v->sy = 0;
    if (v->sy >= rows) v->sy = rows - 1;
    if (v->ax >= cols) v->ax = cols - 1;
    if (v->ay < 0) v->ay = 0;
    if (v->ay >= rows) v->ay = rows - 1;
}
#endif
