/* halo_ez.c - the HALO_EZ window's backend (step 1 of 08-roadmap/design-docs/HALO-EZ-CIRCUIT-SIM-DESIGN-2026-12-30.md).
 *
 * The shared renderer (khtpm_core_render.+x, no per-project C) shows ../halo-ez.xhtpm. This process is its <module>. It draws the grid, Cursword, the one stamped circuit and the
 * record strip into state/screen.raw, takes keys from the In relay, takes clicks from state/session/pieces/display/canvas_click.txt and takes button verbs from state/cmd.txt.
 * It never computes a signal value itself: every value comes from @.apps/nand-logic/ops/nand_sim (a model proposes, the simulator judges).
 *
 * Usage:  halo_ez <house> <pkg>              the module (what <module src> runs)
 *         halo_ez ctl <pkg> <command>        append one command to <pkg>/state/cmd.txt (every button uses this; so can a harness or an agent)
 *         halo_ez open <house>               open the window (no shell script): renderer on <house>/@.apps/halo-ez, registered in the process registry
 * Commands: IN [on|off] | HAND <chip> | STAMP | FLIP <input> | CLEAR | QUIT
 * Keys while In is ON: arrows walk Cursword; Enter or space flips the input Cursword stands on (on a gate or output it does nothing), on an empty cell stamps the chip in hand there; 1-9 take a chip; Backspace clears; Esc = In OFF.
 *
 * Files (under <pkg>/state/):
 *   ui.txt (vars) | screen.raw + screen.receipt.txt (canvas) | screen.txt (text projection)            projections, rewritten only when changed
 *   ledger.txt   one row per action (STAMP / FLIP / CLEAR with the resulting bits). Over 256 KB, and when a new window opens, it is appended to ledger-archive.txt and emptied.
 *   keys.txt, keyboard/history.txt, cmd.txt   inbound queues, emptied once consumed and over 16 KB
 * Waits in the kernel (kqueue on macOS, inotify on Linux); the only timer is 1 s to notice that the window is gone.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/halo_ez.+x halo_ez.c
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#ifdef __APPLE__
#include <sys/event.h>
#else
#include <poll.h>
#include <sys/inotify.h>
#endif
#include "../../../&.hq-apps/cli-hq/ops/cli_font57.inc"

#define PL 4096
#define GW 12             /* the logical grid: cursor and parts live on it, whatever the window size */
#define GH 7
#define LEDGER_CAP (256 * 1024)
#define STRIP_MAX 4096    /* stated maximum of record columns held in memory (the ledger has them all) */

enum { P_IN, P_GATE, P_OUT };
typedef struct { int kind, x, y, v; char name[32]; int net, a, b; } Part;     /* net: what it drives (IN, GATE) or reads (OUT); a, b: a gate's inputs */
typedef struct { char name[32]; int v, unstable; } Net;
typedef struct { char id[32], label[48], file[96]; } Chip;

static char g_house[PL], g_pkg[PL], g_state[PL + 16];
static Chip *g_chip; static int g_nchip;
static Part *g_part; static int g_npart, g_cpart;
static Net *g_net; static int g_nnet, g_cnet;
static int g_stamped = -1, g_ox, g_oy;          /* the one circuit on screen */
static int g_hand, g_cx = 1, g_cy = 3, g_in_on = 1, g_sel = -1, g_unstable, g_quit;
static char g_note[200] = "Cursword is alone. Pick a chip, walk, press Enter.";
static char *g_strip; static int g_nstrip, g_cstrip, g_sigs;    /* g_sigs chars ('0' '1' '?') per column: inputs then outputs, in part order */
static unsigned char *g_sprite; static int g_sw, g_sh;
static unsigned char *g_img; static int g_iw = 620, g_ih = 440;
static long g_seq;

/* ---------------- small helpers ---------------- */
static void *grow(void *p, int n, int *cap, size_t size) {
    if (n < *cap) return p;
    *cap = *cap ? *cap * 2 : 16;
    void *q = realloc(p, (size_t)*cap * size);
    if (!q) { fprintf(stderr, "halo_ez: out of memory\n"); exit(5); }
    return q;
}
static void note(const char *fmt, ...) { va_list ap; va_start(ap, fmt); vsnprintf(g_note, sizeof g_note, fmt, ap); va_end(ap); }
static char *trim(char *s) {
    while (*s == ' ' || *s == '\t') s++;
    char *e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0;
    return s;
}
static int split(char *l, char **x, int max) {
    int n = 0; char *p = l;
    while (n < max) { x[n++] = p; char *b = strchr(p, '|'); if (!b) break; *b = 0; p = b + 1; }
    for (int i = 0; i < n; i++) x[i] = trim(x[i]);
    return n;
}
static void netlist_path(char *out, size_t cap, const Chip *c) { snprintf(out, cap, "%s/@.apps/nand-logic/%s", g_house, c->file); }

/* ---------------- chips (data: ../chips.pdl) ---------------- */
static void load_chips(void) {
    char p[PL + 40]; snprintf(p, sizeof p, "%s/chips.pdl", g_pkg);
    FILE *f = fopen(p, "r"); if (!f) { note("cannot read chips.pdl"); return; }
    char *l = NULL; size_t cap = 0; int cc = 0;
    while (getline(&l, &cap, f) > 0) {
        char *x[5]; if (l[0] == '#') continue;
        if (split(l, x, 5) < 4 || strcmp(x[0], "CHIP")) continue;
        g_chip = grow(g_chip, g_nchip, &cc, sizeof *g_chip);
        Chip *c = &g_chip[g_nchip++];
        snprintf(c->id, sizeof c->id, "%s", x[1]); snprintf(c->label, sizeof c->label, "%s", x[2]); snprintf(c->file, sizeof c->file, "%s", x[3]);
    }
    free(l); fclose(f);
}
static int chip_by_id(const char *id) { for (int i = 0; i < g_nchip; i++) if (!strcmp(g_chip[i].id, id)) return i; return -1; }

/* ---------------- the circuit ---------------- */
static int net_id(const char *s) {
    for (int i = 0; i < g_nnet; i++) if (!strcmp(g_net[i].name, s)) return i;
    g_net = grow(g_net, g_nnet, &g_cnet, sizeof *g_net);
    memset(&g_net[g_nnet], 0, sizeof *g_net); snprintf(g_net[g_nnet].name, sizeof g_net[0].name, "%s", s);
    return g_nnet++;
}
static Part *add_part(int kind, const char *name) {
    g_part = grow(g_part, g_npart, &g_cpart, sizeof *g_part);
    Part *p = &g_part[g_npart++];
    memset(p, 0, sizeof *p); p->kind = kind; p->x = p->y = -1; p->a = p->b = -1;
    snprintf(p->name, sizeof p->name, "%s", name);
    return p;
}
/* parts and AT positions of a chip. Rows are those nand_sim reads; it has already accepted the file when we get here. */
static int load_circuit(const Chip *c, int *w, int *h) {
    char path[PL + 200]; netlist_path(path, sizeof path, c);
    FILE *f = fopen(path, "r"); if (!f) { note("cannot read %s", c->file); return 0; }
    g_npart = g_nnet = 0;
    typedef struct { char name[32]; int x, y; } At;
    At *at = NULL; int nat = 0, cat = 0;
    char *l = NULL; size_t cap = 0;
    while (getline(&l, &cap, f) > 0) {
        char *x[8]; if (l[0] == '#') continue;
        int n = split(l, x, 8);
        if (n >= 3 && !strcmp(x[0], "INPUT")) { Part *p = add_part(P_IN, x[1]); p->net = net_id(x[1]); p->v = atoi(x[2]) != 0; }
        else if (n >= 5 && !strcmp(x[0], "GATE")) { Part *p = add_part(P_GATE, x[1]); p->a = net_id(x[2]); p->b = net_id(x[3]); p->net = net_id(x[4]); }
        else if (n >= 3 && !strcmp(x[0], "OUTPUT")) { Part *p = add_part(P_OUT, x[1]); p->net = net_id(x[2]); }
        else if (n >= 4 && !strcmp(x[0], "AT")) { at = grow(at, nat, &cat, sizeof *at); snprintf(at[nat].name, sizeof at[0].name, "%s", x[1]); at[nat].x = atoi(x[2]); at[nat++].y = atoi(x[3]); }
        else if (n >= 1 && !strcmp(x[0], "WIRE")) { note("%s: WIRE rows cannot be drawn yet", c->file); g_npart = 0; break; }
    }
    free(l); fclose(f);
    *w = *h = 0;
    int ok = g_npart > 0;
    for (int i = 0; ok && i < g_npart; i++) {
        Part *p = &g_part[i];
        for (int k = 0; k < nat; k++) if (!strcmp(at[k].name, p->name)) { p->x = at[k].x; p->y = at[k].y; }
        if (p->x < 0 || p->y < 0 || p->x >= GW || p->y >= GH) { note("%s: part %s has no AT row on the %dx%d grid", c->file, p->name, GW, GH); ok = 0; }
        if (p->x + 1 > *w) *w = p->x + 1;
        if (p->y + 1 > *h) *h = p->y + 1;
    }
    free(at);
    if (!ok) g_npart = g_nnet = 0;
    return ok;
}

/* run nand_sim on the stamped chip with the inputs as they are and the OUTPUT nets' previous values (a latch remembers). 0 = it refused. */
static int simulate(int keep) {
    if (g_stamped < 0) return 0;
    char sim[PL + 80], net[PL + 200];
    snprintf(sim, sizeof sim, "%s/@.apps/nand-logic/ops/+x/nand_sim.+x", g_house);
    netlist_path(net, sizeof net, &g_chip[g_stamped]);
    char **av = calloc((size_t)g_npart * 2 + 5, sizeof *av); int n = 0;
    av[n++] = sim; av[n++] = net; av[n++] = "--nets";
    for (int i = 0; i < g_npart; i++) {
        Part *p = &g_part[i]; char *s = NULL;
        if (p->kind == P_IN) { if (asprintf(&s, "%s=%d", p->name, p->v) < 0) s = NULL; }
        else if (p->kind == P_OUT && keep) { if (asprintf(&s, "@%s=%d", g_net[p->net].name, g_net[p->net].v) < 0) s = NULL; }
        if (s) av[n++] = s;
    }
    int fd[2], ok = 0;
    if (!pipe(fd)) {
        pid_t pid = fork();
        if (pid == 0) { dup2(fd[1], 1); dup2(fd[1], 2); close(fd[0]); close(fd[1]); execv(sim, av); _exit(127); }
        close(fd[1]);
        FILE *f = fdopen(fd[0], "r");
        char *l = NULL; size_t cap = 0; char err[160] = "";
        int *val = calloc((size_t)g_nnet + 1, sizeof *val), *bad = calloc((size_t)g_nnet + 1, sizeof *bad), moving = 0;
        while (f && getline(&l, &cap, f) > 0) {
            char *save = NULL, *line = trim(l);
            if (!strncmp(line, "net ", 4)) { char *nm = strtok_r(line + 4, " ", &save), *v = strtok_r(NULL, " ", &save); if (nm && v) for (int i = 0; i < g_nnet; i++) if (!strcmp(g_net[i].name, nm)) val[i] = atoi(v) != 0; }
            else if (!strncmp(line, "unstable ", 9)) { moving = 1; for (char *nm = strtok_r(line + 9, " ", &save); nm; nm = strtok_r(NULL, " ", &save)) for (int i = 0; i < g_nnet; i++) if (!strcmp(g_net[i].name, nm)) bad[i] = 1; }
            else if (!strncmp(line, "nand_sim:", 9) || !strncmp(line, "bad row", 7)) snprintf(err, sizeof err, "%s", line);
        }
        free(l); if (f) fclose(f); else close(fd[0]);
        int st = 0; if (pid > 0) waitpid(pid, &st, 0);
        ok = pid > 0 && WIFEXITED(st) && WEXITSTATUS(st) == 0;
        if (ok) {
            g_unstable = moving;
            /* a latch that did not settle keeps the value it had: the next step starts from the last good state */
            for (int i = 0; i < g_nnet; i++) { g_net[i].unstable = bad[i]; if (!bad[i]) g_net[i].v = val[i]; }
        } else note("%s", err[0] ? err : "nand_sim did not run: build @.apps/nand-logic/ops/nand_sim.c");
        free(val); free(bad);
    }
    for (int i = 3; i < n; i++) free(av[i]);
    free(av);
    return ok;
}

/* ---------------- record strip and ledger ---------------- */
static char sig_char(const Part *p) { if (p->kind == P_IN) return p->v ? '1' : '0'; return g_net[p->net].unstable ? '?' : g_net[p->net].v ? '1' : '0'; }
static void strip_add(void) {
    if (!g_sigs) return;
    if (g_nstrip >= STRIP_MAX) { memmove(g_strip, g_strip + g_sigs, (size_t)(g_nstrip - 1) * (size_t)g_sigs); g_nstrip--; }
    if (g_nstrip >= g_cstrip) { g_cstrip = g_cstrip ? g_cstrip * 2 : 32; char *q = realloc(g_strip, (size_t)g_cstrip * (size_t)g_sigs); if (!q) exit(5); g_strip = q; }
    char *col = g_strip + (size_t)g_nstrip++ * (size_t)g_sigs; int k = 0;
    for (int i = 0; i < g_npart; i++) if (g_part[i].kind != P_GATE) col[k++] = sig_char(&g_part[i]);
}
/* never just trim: the live file is appended to the archive before it is emptied */
static void keep_then_empty(const char *live, const char *archive) {
    FILE *in = fopen(live, "r"); if (!in) return;
    FILE *out = fopen(archive, "a"); if (!out) { fclose(in); return; }
    char b[4096]; size_t n; int ok = 1;
    while ((n = fread(b, 1, sizeof b, in)) > 0) if (fwrite(b, 1, n, out) != n) ok = 0;
    fclose(in); if (fclose(out)) ok = 0;
    if (ok && truncate(live, 0)) { /* it stays: nothing lost */ }
}
static void ledger(const char *what) {
    char p[PL + 40], q[PL + 80]; struct stat st;
    snprintf(p, sizeof p, "%s/ledger.txt", g_state);
    snprintf(q, sizeof q, "%s/ledger-archive.txt", g_state);
    if (!stat(p, &st) && st.st_size > LEDGER_CAP) keep_then_empty(p, q);
    FILE *f = fopen(p, "a"); if (!f) return;
    fprintf(f, "%s", what);
    for (int i = 0; i < g_npart; i++) if (g_part[i].kind != P_GATE) fprintf(f, " | %s=%c", g_part[i].name, sig_char(&g_part[i]));
    fputc('\n', f); fclose(f);
}

/* ---------------- verbs ---------------- */
static void do_hand(int c) {
    if (c < 0 || c >= g_nchip) return;
    g_hand = c; note("%s in hand. Walk, then Enter.", g_chip[c].label);
}
static void do_stamp(void) {
    if (g_hand < 0 || g_hand >= g_nchip) return;
    int w, h;
    g_stamped = -1; g_nstrip = g_cstrip = 0; free(g_strip); g_strip = NULL; g_sigs = 0; g_sel = -1; g_unstable = 0;
    if (!load_circuit(&g_chip[g_hand], &w, &h)) return;
    g_stamped = g_hand;
    g_ox = g_cx > GW - w ? GW - w : g_cx; g_oy = g_cy > GH - h ? GH - h : g_cy;
    if (!simulate(1)) { g_stamped = -1; g_npart = g_nnet = 0; return; }   /* every net is 0 here: a latch powers up holding 0 */
    for (int i = 0; i < g_npart; i++) if (g_part[i].kind != P_GATE) g_sigs++;
    strip_add();
    note("%s stamped. Stand on an input and press Enter, or click it.", g_chip[g_stamped].label);
    char row[120]; snprintf(row, sizeof row, "STAMP | %s | %d,%d", g_chip[g_stamped].id, g_ox, g_oy); ledger(row);
}
static void do_flip(int i) {
    if (g_stamped < 0 || i < 0 || i >= g_npart || g_part[i].kind != P_IN) return;
    g_part[i].v = !g_part[i].v;
    if (!simulate(1)) { g_part[i].v = !g_part[i].v; return; }
    strip_add();
    if (g_unstable) note("UNSTABLE: %s = %d and the circuit does not settle.", g_part[i].name, g_part[i].v); else note("%s = %d", g_part[i].name, g_part[i].v);
    char row[80]; snprintf(row, sizeof row, "FLIP | %s", g_part[i].name); ledger(row);
}
static void do_clear(void) {
    if (g_stamped < 0) return;
    g_stamped = -1; g_npart = g_nnet = 0; g_nstrip = g_cstrip = 0; free(g_strip); g_strip = NULL; g_sigs = 0; g_sel = -1; g_unstable = 0;
    note("cleared");
    ledger("CLEAR");
}
static int part_at(int x, int y) { if (g_stamped < 0) return -1; for (int i = 0; i < g_npart; i++) if (g_ox + g_part[i].x == x && g_oy + g_part[i].y == y) return i; return -1; }
static void do_enter(void) {      /* on an input: flip; on another part: nothing (a near miss must not wipe the circuit); on an empty cell: stamp */
    int i = part_at(g_cx, g_cy);
    if (i < 0) do_stamp(); else if (g_part[i].kind == P_IN) do_flip(i); else note("%s is not an input.", g_part[i].name);
}
static void set_in(int on) { g_in_on = on; note(on ? "In ON: arrows walk Cursword (Esc leaves)." : "In OFF: arrows and numbers pick buttons."); }

static void do_key(int c) {
    if (!g_in_on) return;                 /* In OFF: the keys are the window's */
    if (c == 27) set_in(0);
    else if (c == 1000) { if (g_cx > 0) g_cx--; g_sel = -1; }
    else if (c == 1001) { if (g_cx < GW - 1) g_cx++; g_sel = -1; }
    else if (c == 1002) { if (g_cy > 0) g_cy--; g_sel = -1; }
    else if (c == 1003) { if (g_cy < GH - 1) g_cy++; g_sel = -1; }
    else if (c == 13 || c == 32) do_enter();
    else if (c >= '1' && c <= '9') do_hand(c - '1');
    else if (c == 8 || c == 65535) do_clear();
}

/* ---------------- geometry ---------------- */
#define STRIP_H 100
static void geom(int *cell, int *x0, int *y0) {
    int a = g_iw / GW, b = (g_ih - STRIP_H) / GH;
    *cell = a < b ? a : b; if (*cell < 16) *cell = 16;
    *x0 = (g_iw - *cell * GW) / 2; *y0 = 0;
}
static int two_step(void) {
    char p[PL + 60]; snprintf(p, sizeof p, "%s/#.desktop/hq_ui.pdl", g_house);
    FILE *f = fopen(p, "r"); if (!f) return 1;
    char l[1024]; int v = 1;
    while (fgets(l, sizeof l, f)) if (!strncmp(l, "click_two_step=", 15)) v = atoi(l + 15) != 0;
    fclose(f); return v;
}
/* a left click at canvas-local px,py of a box bw x bh. It turns In on (a press on the scene), walks Cursword there, and flips an input: on the second click when the house is 2-step. */
static void do_click(int px, int py, int bw, int bh) {
    if (bw < 1 || bh < 1) return;
    px = (int)((long)px * g_iw / bw); py = (int)((long)py * g_ih / bh);
    int cell, x0, y0; geom(&cell, &x0, &y0);
    if (px < x0 || py < y0 || px >= x0 + cell * GW || py >= y0 + cell * GH) return;
    g_in_on = 1;
    int x = (px - x0) / cell, y = (py - y0) / cell, i = part_at(x, y);
    g_cx = x; g_cy = y;
    if (i >= 0 && g_part[i].kind == P_IN) {
        if (two_step() && g_sel != i) { g_sel = i; note("%s selected. Click it again to flip.", g_part[i].name); }
        else { g_sel = i; do_flip(i); }
    } else g_sel = -1;
}

/* ---------------- drawing ---------------- */
static void put_px(int x, int y, uint32_t rgb) {
    if (x < 0 || y < 0 || x >= g_iw || y >= g_ih) return;
    unsigned char *p = g_img + ((size_t)y * (size_t)g_iw + (size_t)x) * 4;
    p[0] = (unsigned char)(rgb >> 16); p[1] = (unsigned char)(rgb >> 8); p[2] = (unsigned char)rgb; p[3] = 255;
}
static void fill(int x, int y, int w, int h, uint32_t c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) put_px(x + i, y + j, c); }
static void frame(int x, int y, int w, int h, int t, uint32_t c) { fill(x, y, w, t, c); fill(x, y + h - t, w, t, c); fill(x, y, t, h, c); fill(x + w - t, y, t, h, c); }
static void text(int x, int y, int s, uint32_t c, const char *str) {
    for (; *str; str++, x += 6 * s) {
        int ch = (unsigned char)*str; if (ch < 32 || ch > 126) ch = '?';
        for (int cx = 0; cx < 5; cx++) for (int ry = 0; ry < 7; ry++) if (F57[ch - 32][cx] & (1 << ry)) fill(x + cx * s, y + ry * s, s, s, c);
    }
}
static void text_mid(int cx, int y, int s, uint32_t c, const char *str) { text(cx - (int)strlen(str) * 6 * s / 2, y, s, c, str); }
#define C_BG   0x12141a
#define C_GRID 0x262b38
#define C_OFF  0x5a6275
#define C_ON   0xffe14d
#define C_BAD  0xff4d4d
#define C_BODY 0x232838
#define C_TEXT 0xd6d9e3
static uint32_t net_col(int n) { return g_net[n].unstable ? C_BAD : g_net[n].v ? C_ON : C_OFF; }
static void hline(int x0, int x1, int y, uint32_t c) { if (x1 < x0) { int t = x0; x0 = x1; x1 = t; } fill(x0, y - 1, x1 - x0 + 2, 3, c); }
static void vline(int x, int y0, int y1, uint32_t c) { if (y1 < y0) { int t = y0; y0 = y1; y1 = t; } fill(x - 1, y0, 3, y1 - y0 + 1, c); }
/* from a driver's right edge to one input port: across, down, across. A wire that must go back (a latch's feedback) takes a lane between the two rows. */
static void wire(int sx, int sy, int dx, int dy, int net, int cell) {
    uint32_t c = net_col(net);
    int off = (net % 5) * 3 - 6;
    if (dx > sx + 8) {
        int mx = dx - cell / 4 + off; if (mx < sx + 4) mx = sx + 4;
        hline(sx, mx, sy, c); vline(mx, sy, dy, c); hline(mx, dx, dy, c);
    } else {
        int ox = sx + cell / 8 + off, ix = dx - cell / 8 + off, ly = dy > sy ? sy + cell / 2 + off : sy - cell / 2 + off;
        hline(sx, ox, sy, c); vline(ox, sy, ly, c); hline(ox, ix, ly, c); vline(ix, ly, dy, c); hline(ix, dx, dy, c);
    }
}
static void draw_sprite(int x, int y, int size) {
    if (!g_sprite) return;
    for (int j = 0; j < size; j++) for (int i = 0; i < size; i++) {
        const unsigned char *p = g_sprite + ((size_t)(j * g_sh / size) * (size_t)g_sw + (size_t)(i * g_sw / size)) * 4;
        if (p[3] > 127) put_px(x + i, y + j, (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2]);
    }
}
static void draw(void) {
    int cell, x0, y0; geom(&cell, &x0, &y0);
    fill(0, 0, g_iw, g_ih, C_BG);
    for (int i = 0; i <= GW; i++) fill(x0 + i * cell, y0, 1, cell * GH, C_GRID);
    for (int j = 0; j <= GH; j++) fill(x0, y0 + j * cell, cell * GW, 1, C_GRID);
    int bw = cell * 3 / 4, bh = cell * 3 / 5, s = cell >= 64 ? 2 : 1;
#define LEFT(p)  (x0 + (g_ox + (p)->x) * cell + (cell - bw) / 2)
#define TOP(p)   (y0 + (g_oy + (p)->y) * cell + (cell - bh) / 2)
    if (g_stamped >= 0) {
        for (int i = 0; i < g_npart; i++) {                 /* wires first, parts on top */
            Part *d = &g_part[i];
            if (d->kind == P_IN) continue;
            int ports = d->kind == P_GATE ? 2 : 1;
            for (int k = 0; k < ports; k++) {
                int net = d->kind == P_OUT ? d->net : k ? d->b : d->a;
                int dx = LEFT(d), dy = TOP(d) + (ports == 1 ? bh / 2 : bh * (1 + 2 * k) / 4);
                for (int j = 0; j < g_npart; j++) if (g_part[j].kind != P_OUT && g_part[j].net == net) { wire(LEFT(&g_part[j]) + bw, TOP(&g_part[j]) + bh / 2, dx, dy, net, cell); break; }
            }
        }
        for (int i = 0; i < g_npart; i++) {
            Part *p = &g_part[i];
            int x = LEFT(p), y = TOP(p);
            uint32_t col = net_col(p->net);
            char v[2] = { sig_char(p), 0 };
            if (p->kind == P_GATE) {
                fill(x, y, bw - 6, bh, C_BODY); frame(x, y, bw - 6, bh, 2, col);
                fill(x + bw - 6, y + bh / 2 - 3, 6, 6, col);                       /* the NOT bubble of a NAND */
                text_mid(x + (bw - 6) / 2, y + bh / 2 - 7 * s / 2, s, C_TEXT, "NAND");
                text(x + 2, y - 9, 1, C_OFF, p->name);
            } else {
                uint32_t face = g_net[p->net].unstable ? C_BAD : (p->kind == P_IN ? p->v : g_net[p->net].v) ? C_ON : C_BODY;
                fill(x, y, bw, bh, face); frame(x, y, bw, bh, p->kind == P_IN ? 2 : 4, p->kind == P_IN ? C_TEXT : col);
                text_mid(x + bw / 2, y + bh / 2 - 7, 2, face == C_BODY ? C_TEXT : C_BG, v);
                text_mid(x + bw / 2, y - 9, 1, C_TEXT, p->name);
                if (i == g_sel) frame(x - 4, y - 1, bw + 8, bh + 5, 2, 0x4dd2ff);
            }
        }
    }
    /* Cursword: full size on an empty cell, small in the corner when it stands on a part, so the part's value stays readable */
    int px = x0 + g_cx * cell, py = y0 + g_cy * cell;
    frame(px + 1, py + 1, cell - 1, cell - 1, 2, g_in_on ? 0x57d977 : C_OFF);
    if (part_at(g_cx, g_cy) < 0) draw_sprite(px + 2, py + 2, cell - 4);
    else draw_sprite(px + cell - cell * 2 / 5 - 1, py + cell - cell * 2 / 5 - 1, cell * 2 / 5);
    if (g_unstable) text_mid(g_iw / 2, y0 + 6, 2, C_BAD, "UNSTABLE");
    /* the record: one column per change, newest on the right */
    int top = y0 + cell * GH + 8;
    text(x0, top, 1, C_OFF, g_stamped >= 0 ? "record (one column per change)" : "record: empty");
    if (g_stamped >= 0) {
        int fit = (cell * GW - 90) / 14; if (fit < 1) fit = 1;
        int from = g_nstrip > fit ? g_nstrip - fit : 0, row = 0;
        int step = g_sigs ? (g_ih - 20 - (top + 13)) / g_sigs : 17, z = 2;   /* more signals than fit: closer, then smaller rows */
        if (step > 17) step = 17;
        if (step < 15) z = 1;
        if (step < 8) step = 8;
        for (int i = 0; i < g_npart; i++) {
            if (g_part[i].kind == P_GATE) continue;
            int y = top + 13 + row * step;
            text(x0, y, z, C_TEXT, g_part[i].name);
            for (int t = from; t < g_nstrip; t++) {
                char v[2] = { g_strip[(size_t)t * (size_t)g_sigs + (size_t)row], 0 };
                text(x0 + 84 + (t - from) * 14, y, z, v[0] == '1' ? C_ON : v[0] == '?' ? C_BAD : C_OFF, v);
            }
            row++;
        }
    }
    text(x0, g_ih - 18, (int)strlen(g_note) * 12 <= g_iw - x0 ? 2 : 1, 0xf5b642, g_note);
}

/* ---------------- projections ---------------- */
/* write text to <state>/<name> only when it differs from what is there (the renderer re-parses on every change) */
static void publish(const char *name, const char *body, size_t n) {
    char dst[PL + 60], tmp[PL + 80];
    snprintf(dst, sizeof dst, "%s/%s", g_state, name);
    snprintf(tmp, sizeof tmp, "%s.tmp", dst);
    FILE *f = fopen(dst, "rb");
    if (f) {
        struct stat st; int same = 0;
        if (!fstat(fileno(f), &st) && (size_t)st.st_size == n) { char *old = malloc(n + 1); same = old && fread(old, 1, n, f) == n && !memcmp(old, body, n); free(old); }
        fclose(f);
        if (same) return;
    }
    f = fopen(tmp, "wb"); if (!f) return;
    fwrite(body, 1, n, f); fclose(f); rename(tmp, dst);
}
static void write_ui(void) {
    char *b = NULL; size_t n = 0; FILE *f = open_memstream(&b, &n); if (!f) return;
    char verb[PL * 2 + 80];
    snprintf(verb, sizeof verb, "'%s/ops/+x/halo_ez.+x' ctl '%s'", g_pkg, g_pkg);
    fprintf(f, "title=halo-ez\ncanvas_raw=%s/screen.raw\n", g_state);
    fprintf(f, "interact_class=%s\ninteract_armed=%d\ninteract_label=%s\n", g_in_on ? "interact-active" : "", g_in_on, g_in_on ? "ON" : "OFF");
    fprintf(f, "bv_h1=%s/keys.txt\nbv_h2=%s/keyboard/history.txt\nbv_session=%s/session\n", g_state, g_state, g_state);
    fprintf(f, "in_act=%s IN\nclear_act=%s CLEAR\n", verb, verb);
    fprintf(f, "page_label=%s\n", g_stamped >= 0 ? g_chip[g_stamped].id : "empty");
    fprintf(f, "n_chip=%d\n", g_nchip);
    for (int i = 0; i < g_nchip; i++)
        fprintf(f, "chip_%d_label=%s%s\nchip_%d_cls=%s\nchip_%d_act=%s 'HAND %s'\n", i, i == g_hand ? "> " : "", g_chip[i].label, i, i == g_hand ? "active" : "", i, verb, g_chip[i].id);
    int k = 0;
    for (int i = 0; i < g_npart; i++) if (g_part[i].kind == P_IN) { fprintf(f, "in_%d_label=flip %s (now %d)\nin_%d_act=%s 'FLIP %s'\n", k, g_part[i].name, g_part[i].v, k, verb, g_part[i].name); k++; }
    fprintf(f, "n_in=%d\n", k);
    /* db: the rows of the netlist on the page (or in hand), read only */
    int rows = 0; char path[PL + 200];
    if (g_nchip) {
        netlist_path(path, sizeof path, &g_chip[g_stamped >= 0 ? g_stamped : g_hand]);
        FILE *nf = fopen(path, "r"); char *l = NULL; size_t cap = 0;
        while (nf && getline(&l, &cap, nf) > 0) { char *t = trim(l); if (!*t || *t == '#' || !strncmp(t, "AT ", 3)) continue; for (char *c = t; *c; c++) if (*c == '|') *c = ' '; fprintf(f, "db_%d_label=%s\n", rows++, t); }
        free(l); if (nf) fclose(nf);
    }
    fprintf(f, "n_db=%d\n", rows);
    fprintf(f, "status=%s\n", g_note);
    fclose(f);
    publish("ui.txt", b, n); free(b);
}
static void write_text(void) {
    char *b = NULL; size_t n = 0; FILE *f = open_memstream(&b, &n); if (!f) return;
    int cell, x0, y0; geom(&cell, &x0, &y0);
    fprintf(f, "HALOEZ seq=%ld in=%s hand=%s chip=%s cursor=%d,%d unstable=%d\n", g_seq, g_in_on ? "ON" : "OFF", g_nchip ? g_chip[g_hand].id : "-", g_stamped >= 0 ? g_chip[g_stamped].id : "empty", g_cx, g_cy, g_unstable);
    fprintf(f, "geom cell=%d x0=%d y0=%d image=%dx%d\n", cell, x0, y0, g_iw, g_ih);
    for (int i = 0; i < g_npart; i++) {
        Part *p = &g_part[i];
        if (p->kind == P_IN) fprintf(f, "in %s %d at %d,%d%s\n", p->name, p->v, g_ox + p->x, g_oy + p->y, i == g_sel ? " selected" : "");
        if (p->kind == P_OUT) fprintf(f, "out %s %c at %d,%d\n", p->name, sig_char(p), g_ox + p->x, g_oy + p->y);
    }
    for (int i = 0; i < g_nnet; i++) fprintf(f, "net %s %c\n", g_net[i].name, g_net[i].unstable ? '?' : g_net[i].v ? '1' : '0');
    int row = 0;
    for (int i = 0; i < g_npart; i++) if (g_part[i].kind != P_GATE) {
        fprintf(f, "strip %s ", g_part[i].name);
        for (int t = 0; t < g_nstrip; t++) fputc(g_strip[(size_t)t * (size_t)g_sigs + (size_t)row], f);
        fputc('\n', f); row++;
    }
    fprintf(f, "note %s\n", g_note);
    fclose(f);
    publish("screen.txt", b, n); free(b);
}
static void show(void) {
    g_seq++;
    draw();
    char rec[64]; snprintf(rec, sizeof rec, "overlay_w=%d\noverlay_h=%d\n", g_iw, g_ih);
    publish("screen.raw", (char *)g_img, (size_t)g_iw * (size_t)g_ih * 4);
    publish("screen.receipt.txt", rec, strlen(rec));
    write_text();
    write_ui();
}

/* ---------------- inbound ---------------- */
static long g_off_keys, g_off_hist, g_off_cmd;
static char *read_new(const char *path, long *off) {
    struct stat st;
    if (stat(path, &st)) return NULL;
    if (st.st_size < *off) *off = 0;
    if (st.st_size == *off) return NULL;
    FILE *f = fopen(path, "r"); if (!f) return NULL;
    fseek(f, *off, SEEK_SET);
    size_t want = (size_t)(st.st_size - *off);
    char *b = malloc(want + 1); if (!b) { fclose(f); return NULL; }
    size_t n = fread(b, 1, want, f); fclose(f);
    while (n && b[n - 1] != '\n') n--;          /* a half written line waits for the next wake */
    b[n] = 0; *off += (long)n;
    if (*off > 16384 && *off == (long)st.st_size && !truncate(path, 0)) *off = 0;
    return b;
}
static void do_cmd(char *l) {
    l = trim(l);
    if (!strcmp(l, "IN")) set_in(!g_in_on);
    else if (!strcmp(l, "IN on")) set_in(1);
    else if (!strcmp(l, "IN off")) set_in(0);
    else if (!strncmp(l, "HAND ", 5)) do_hand(chip_by_id(l + 5));
    else if (!strcmp(l, "STAMP")) do_stamp();
    else if (!strncmp(l, "FLIP ", 5)) { for (int i = 0; i < g_npart; i++) if (g_part[i].kind == P_IN && !strcmp(g_part[i].name, l + 5)) { do_flip(i); break; } }
    else if (!strcmp(l, "CLEAR")) do_clear();
    else if (!strcmp(l, "QUIT")) g_quit = 1;
}
static int poll_inbound(void) {
    char p[PL + 80], *b, *save; int did = 0;
    snprintf(p, sizeof p, "%s/cmd.txt", g_state);
    if ((b = read_new(p, &g_off_cmd))) { for (char *l = strtok_r(b, "\n", &save); l; l = strtok_r(NULL, "\n", &save)) { do_cmd(l); did = 1; } free(b); }
    /* keys.txt carries ordinary keys as "<code> <ms>", keyboard/history.txt carries Enter and Esc: ordinary keys first, so "walk, walk, Enter" keeps its order */
    snprintf(p, sizeof p, "%s/keys.txt", g_state);
    char *k = read_new(p, &g_off_keys);
    snprintf(p, sizeof p, "%s/keyboard/history.txt", g_state);
    char *h = read_new(p, &g_off_hist);
    if (k) { for (char *l = strtok_r(k, "\n", &save); l; l = strtok_r(NULL, "\n", &save)) { do_key(atoi(l)); did = 1; } free(k); }
    if (h) { for (char *l = strtok_r(h, "\n", &save); l; l = strtok_r(NULL, "\n", &save)) { int c = 0; if (sscanf(l, "KEY_PRESSED: %d", &c) == 1) { do_key(c); did = 1; } } free(h); }
    snprintf(p, sizeof p, "%s/session/pieces/display/canvas_click.txt", g_state);
    FILE *f = fopen(p, "r");
    if (f) {
        int cx, cy, w, ht, btn = 1;
        int got = fscanf(f, "%d %d %d %d %d", &cx, &cy, &w, &ht, &btn);
        fclose(f);
        if (got >= 4) { unlink(p); if (btn == 1) do_click(cx, cy, w, ht); did = 1; }     /* consumed: the next click makes a new file */
    }
    return did;
}
/* the renderer writes "<w> <h>" of the canvas box into our session (the bv_session var): draw exactly that many pixels */
static int apply_view(void) {
    char p[PL + 80]; snprintf(p, sizeof p, "%s/session/pieces/display/board_view.txt", g_state);
    FILE *f = fopen(p, "r"); if (!f) return 0;
    int w = 0, h = 0, got = fscanf(f, "%d %d", &w, &h); fclose(f);
    if (got != 2 || w < 240 || h < 240 || w > 4000 || h > 3000 || (w == g_iw && h == g_ih)) return 0;
    unsigned char *ni = malloc((size_t)w * (size_t)h * 4); if (!ni) return 0;
    free(g_img); g_img = ni; g_iw = w; g_ih = h;
    return 1;
}
/* Cursword's own sprite (the entity's sprite.csv: "r,g,b,a" rows, a square) */
static void load_sprite(void) {
    char p[PL + 80]; snprintf(p, sizeof p, "%s/_.monads/_.cursword/entities/cursword/sprite.csv", g_house);
    FILE *f = fopen(p, "r"); if (!f) { note("Cursword's sprite is missing"); return; }
    char l[64]; int res = 0, cap = 0, n = 0;
    while (fgets(l, sizeof l, f)) {
        int r, g, b, a;
        if (l[0] == '#') { sscanf(l, "# resolution=%d", &res); continue; }
        if (sscanf(l, "%d,%d,%d,%d", &r, &g, &b, &a) != 4) continue;
        g_sprite = grow(g_sprite, n, &cap, 4);
        unsigned char *q = g_sprite + (size_t)n++ * 4; q[0] = (unsigned char)r; q[1] = (unsigned char)g; q[2] = (unsigned char)b; q[3] = (unsigned char)a;
    }
    fclose(f);
    if (res > 0 && n >= res * res) { g_sw = g_sh = res; } else { free(g_sprite); g_sprite = NULL; }
}

/* ---------------- waiting ---------------- */
static void on_term(int s) { (void)s; g_quit = 1; }
#ifdef __APPLE__
static int g_kq = -1;
static void watch(const char *path) {
    int fd = open(path, O_EVTONLY);
    if (fd < 0) return;
    struct kevent e; EV_SET(&e, fd, EVFILT_VNODE, EV_ADD | EV_CLEAR, NOTE_WRITE | NOTE_EXTEND, 0, 0);
    kevent(g_kq, &e, 1, NULL, 0, NULL);
}
static void wait_setup(const char *const *paths, int n) { g_kq = kqueue(); for (int i = 0; i < n; i++) watch(paths[i]); }
static void wait_change(void) { struct kevent e[8]; struct timespec t = { 1, 0 }; kevent(g_kq, NULL, 0, e, 8, &t); }
#else
static int g_ifd = -1;
static void wait_setup(const char *const *paths, int n) { g_ifd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC); for (int i = 0; i < n; i++) inotify_add_watch(g_ifd, paths[i], IN_MODIFY | IN_CLOSE_WRITE | IN_CREATE | IN_MOVED_TO); }
static void wait_change(void) { struct pollfd p = { g_ifd, POLLIN, 0 }; if (poll(&p, 1, 1000) > 0) { char junk[2048]; while (read(g_ifd, junk, sizeof junk) > 0) { } } }
#endif

/* ---------------- open ---------------- */
static int open_window(const char *house_arg) {
    char house[PL];
    if (!realpath(house_arg, house)) { fprintf(stderr, "halo_ez: no such house %s\n", house_arg); return 2; }
    char pkg[PL + 40], bin[PL + 80], tpl[PL + 80], pidf[PL + 80], log[PL + 80], reg[PL + 80];
    snprintf(pkg, sizeof pkg, "%s/@.apps/halo-ez", house);
    snprintf(bin, sizeof bin, "%s/_.monads/_.livedesk-taskbar/ops/+x/khtpm_core_render.+x", house);
    snprintf(tpl, sizeof tpl, "%s/halo-ez.xhtpm", pkg);
    snprintf(pidf, sizeof pidf, "%s/state", pkg); mkdir(pidf, 0777);
    snprintf(pidf, sizeof pidf, "%s/state/renderer.pid", pkg);
    snprintf(log, sizeof log, "%s/state/launch.log", pkg);
    snprintf(reg, sizeof reg, "%s/&.widgits/_shared-lib/ops/+x/proc_reg_op.+x", house);
    if (access(bin, X_OK) || access(tpl, R_OK)) { fprintf(stderr, "halo_ez: missing %s (build the renderer first)\n", access(bin, X_OK) ? bin : tpl); return 2; }
    FILE *f = fopen(pidf, "r"); long old = 0;
    if (f) { if (fscanf(f, "%ld", &old) != 1) old = 0; fclose(f); }
    if (old > 1 && !kill((pid_t)old, 0)) { fprintf(stderr, "halo_ez: a halo-ez window is already open (renderer pid %ld)\n", old); return 1; }
    pid_t pid = fork();
    if (pid < 0) return 1;
    if (pid == 0) {
        setsid();
        int out = open(log, O_WRONLY | O_CREAT | O_TRUNC, 0644), in = open("/dev/null", O_RDONLY);
        dup2(in, 0); dup2(out, 1); dup2(out, 2);
        if (nice(10) == -1) { /* keep going at normal priority */ }
        execl(bin, bin, house, tpl, pkg, (char *)NULL);
        _exit(127);
    }
    f = fopen(pidf, "w"); if (f) { fprintf(f, "%d\n", (int)pid); fclose(f); }
    if (!access(reg, X_OK)) {
        char ps[32]; snprintf(ps, sizeof ps, "%d", (int)pid);
        pid_t r = fork();
        if (r == 0) { execl(reg, reg, house, "register", ps, "owner", ps, "window", "halo-ez", "halo-ez-renderer", (char *)NULL); _exit(127); }
        if (r > 0) waitpid(r, NULL, 0);
    }
    printf("halo-ez window: renderer pid %d\n", (int)pid);
    return 0;
}

int main(int argc, char **argv) {
    if (argc >= 4 && !strcmp(argv[1], "ctl")) {          /* one quoted command word; the renderer appends the house and the package after it: ignored */
        char p[PL + 40]; snprintf(p, sizeof p, "%s/state/cmd.txt", argv[2]);
        FILE *f = fopen(p, "a"); if (!f) return 1;
        fprintf(f, "%s\n", argv[3]); fclose(f); return 0;
    }
    if (argc >= 3 && !strcmp(argv[1], "open")) return open_window(argv[2]);
    if (argc < 3) { fprintf(stderr, "usage: halo_ez <house> <pkg>\n       halo_ez ctl <pkg> <command>\n       halo_ez open <house>\n"); return 2; }
    snprintf(g_house, sizeof g_house, "%s", argv[1]);
    snprintf(g_pkg, sizeof g_pkg, "%s", argv[2]);
    snprintf(g_state, sizeof g_state, "%s/state", g_pkg);
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = on_term;
    sigaction(SIGTERM, &sa, NULL); sigaction(SIGHUP, &sa, NULL); sigaction(SIGINT, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);
    char p[PL + 80], q[PL + 80];
    const char *dirs[] = { "", "/keyboard", "/session", "/session/pieces", "/session/pieces/display" };
    for (int i = 0; i < 5; i++) { snprintf(p, sizeof p, "%s%s", g_state, dirs[i]); mkdir(p, 0777); }
    const char *queues[] = { "keys.txt", "keyboard/history.txt", "cmd.txt" };        /* old lines are never replayed */
    for (int i = 0; i < 3; i++) { snprintf(p, sizeof p, "%s/%s", g_state, queues[i]); FILE *f = fopen(p, "w"); if (f) fclose(f); }
    snprintf(p, sizeof p, "%s/session/pieces/display/canvas_click.txt", g_state); unlink(p);
    snprintf(p, sizeof p, "%s/ledger.txt", g_state);              /* a new window starts with Cursword alone; the last record is kept */
    snprintf(q, sizeof q, "%s/ledger-archive.txt", g_state);
    keep_then_empty(p, q);
    load_chips();
    load_sprite();
    g_img = malloc((size_t)g_iw * (size_t)g_ih * 4); if (!g_img) return 5;
    apply_view();

    char w1[PL + 80], w2[PL + 80], w3[PL + 80], w4[PL + 80];
    snprintf(w1, sizeof w1, "%s/keys.txt", g_state);
    snprintf(w2, sizeof w2, "%s/keyboard/history.txt", g_state);
    snprintf(w3, sizeof w3, "%s/cmd.txt", g_state);
    snprintf(w4, sizeof w4, "%s/session/pieces/display", g_state);
    const char *watched[] = { w1, w2, w3, w4 };
    wait_setup(watched, 4);        /* not the state folder itself: our own writes would wake us */
    pid_t owner = getppid();
    show();
    while (!g_quit) {
        int changed = apply_view();
        changed |= poll_inbound();
        if (changed) { show(); continue; }
        wait_change();
        if (getppid() != owner) break;          /* the window closed */
    }
    return 0;
}
