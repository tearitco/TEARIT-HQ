/* halo_ez.c - the HALO_EZ window's backend (08-roadmap/design-docs/HALO-EZ-CIRCUIT-SIM-DESIGN-2026-12-30.md; round 2: looks and behaves like CircuitJS1 for gates).
 *
 * The shared renderer (khtpm_core_render.+x, no per-project C) shows ../halo-ez.xhtpm. This process is its <module>. It draws the circuit, Cursword, the current dots, the info box and the
 * scope strip into state/screen.raw, takes keys from the In relay, takes clicks from state/session/pieces/display/canvas_click.txt and takes button verbs from state/cmd.txt.
 * It never computes a signal value itself: every value comes from @.apps/nand-logic/ops/nand_sim (a model proposes, the simulator judges).
 * Gate outlines are data in ../circuitjs1/gate_shapes.inc (derived from CircuitJS1, GPL).
 *
 * Usage:  halo_ez <house> <pkg>              the module (what <module src> runs)
 *         halo_ez ctl <pkg> <command>        append one command to <pkg>/state/cmd.txt (every button uses this; so can a harness or an agent)
 *         halo_ez open <house>               open the window (no shell script): renderer on <house>/@.apps/halo-ez, registered in the process registry
 *         halo_ez px <screen.raw> <w> <x> <y>   print the colour of one drawn pixel as #rrggbb (for harnesses)
 * Commands: IN [on|off] | HAND <chip> | STAMP | LOAD <chip> | FLIP <input> | PRESS <button> | RELEASE | CAT <category> | BACK | CLEAR | RESET | RECORD | RUN [on|off] | SPEED +|-|<1-9> | OPT dots|iec|names|scope [on|off] | QUIT
 * The left side bar lists CircuitJS1's component categories (data: ../circuitjs1/menu.pdl). A chip is filed by the menu item named in ../chips.pdl.
 * Switch, push button and LED are inputs and outputs with a different look (5th field of a netlist AT row); nand_sim sees plain inputs and outputs. With one in hand, Enter on an
 * input (or output, for the LED) of a circuit on the board changes that one into it. A push button is down while the mouse holds it, else for PULSE_MS.
 * Keys while In is ON: arrows walk Cursword; Enter or space flips the input Cursword stands on (on a gate or output it does nothing), on an empty cell stamps the chip in hand there; 1-9 take a chip; Backspace clears; Esc = In OFF.
 *
 * Files (under <pkg>/state/):
 *   ui.txt (vars) | screen.raw + screen.receipt.txt (canvas) | screen.txt (text projection)            projections, rewritten only when changed (screen.raw also once per animation frame)
 *   options.pdl  the Options / Run / speed choices (a preference)
 *   ledger.txt   one row per action (STAMP / FLIP / CLEAR with the resulting bits). Over 256 KB, and when a new window opens, it is appended to ledger-archive.txt and emptied.
 *   keys.txt, keyboard/history.txt, cmd.txt   inbound queues, emptied once consumed and over 16 KB
 * Waits in the kernel (kqueue on macOS, inotify on Linux). The timer is 1 s (notice that the window is gone), or FRAME_MS while dots move. Dots move only when Run is on, dots are on, a
 * wire is high and the window is not minimized (read from the renderer's own registry row). A window covered by another one is NOT detected.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/halo_ez.+x halo_ez.c -lm
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <math.h>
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
#include "../circuitjs1/gate_shapes.inc"

#define PL 4096
#define GW 12             /* the logical grid: cursor and parts live on it, whatever the window size */
#define GH 7
#define LEDGER_CAP (256 * 1024)
#define STRIP_MAX 4096    /* stated maximum of record columns held in memory (the ledger has them all) */
#define FRAME_MS 100      /* current dots: 10 frames a second */
#define DOT_GAP 16        /* CircuitJS1: dots 16 px apart */

/* the colours are CircuitJS1's on the house's grid: high (+5 V) green, low (0 V) grey, gate bodies light grey, hovered element cyan, current dots yellow */
#define C_BG     0x12141a      /* the house grid (round 1), under the Falstad look too */
#define C_HIGH   0x00ff00
#define C_LOW    0x808080
#define C_BAD    0xff0000
#define C_BODY   0xc0c0c0
#define C_SEL    0x00ffff
#define C_DOT    0xffff00
#define C_POST   0xffffff
#define C_TEXT   0xffffff
#define C_DIM    0x9a9a9a
#define C_PANEL  0x111111
#define C_GRIDLO 0x404040
#define C_GRIDHI 0xa0a0a0

enum { P_IN, P_GATE, P_OUT };
/* net: what it drives (IN, GATE) or reads (OUT); a, b: a gate's inputs; init: the netlist's input value; look: how an input or output is drawn and worked */
typedef struct { int kind, x, y, v, init; char name[32]; int net, a, b, look; } Part;
enum { L_PLAIN, L_SWITCH, L_BUTTON, L_LED };          /* an input is plain (logic input), switch or push button; an output is plain (logic output) or LED */
static const char *const LOOK_NAME[] = { "plain", "switch", "button", "led" };
#define PULSE_MS 600                                  /* a push button worked without a held mouse (Enter, a side row) stays down this long */
typedef struct { char id[48], name[64]; } Cat;
typedef struct { int cat; char name[64]; } Item;
typedef struct { char name[32]; int v, unstable; } Net;
typedef struct { char id[32], label[48], file[96], item[64]; } Chip;    /* item: its row in circuitjs1/menu.pdl */
typedef struct { float x, y; } Pt;
typedef struct { int net, from, to, n; Pt p[8]; } Route;                             /* one driver-to-sink path, in pixels, driver first */
typedef struct { int dots, iec, names, scope, run, speed, view, pov, emoji, lines, back, cjkback, left, right; } Opts;

static char g_house[PL], g_pkg[PL], g_state[PL + 16];
static Chip *g_chip; static int g_nchip;
static Part *g_part; static int g_npart, g_cpart;
static Net *g_net; static int g_nnet, g_cnet;
static Route *g_route; static int g_nroute, g_croute;
static Pt *g_junc; static int *g_junc_net; static int g_njunc, g_cjunc;
static int g_stamped = -1, g_ox, g_oy;          /* the one circuit on screen */
static int g_hand, g_cx = 1, g_cy = 3, g_in_on = 1, g_sel = -1, g_unstable, g_quit;
static Opts g_opt = { 1, 0, 0, 1, 1, 5, 0, 2, 0, 0, 0, 0, 1, 1 };
static char g_note[200] = "Cursword is alone. Pick a part (Draw) or a circuit (Circuits), then Enter.";
static char *g_strip; static int g_nstrip, g_cstrip, g_sigs;    /* g_sigs chars ('0' '1' '?') per column: inputs then outputs, in part order */
static unsigned char *g_sprite; static int g_sw, g_sh;
static unsigned char *g_img, *g_base; static int g_iw = 620, g_ih = 440;
static long g_seq;
static double g_phase;                          /* how far the dots have travelled, pixels */
static Cat *g_catv; static int g_ncatv, g_ccatv;
static Item *g_item; static int g_nitem, g_citem;
static int g_cat = -1;                          /* the category open in the left side bar, -1 = the category list */
static int g_down = -1, g_mouse_down; static long long g_up_at;      /* the push button being held: which part, by the mouse, or until when */
static long long now_ms(void);
static int view_key(int k);
static int pick_3d(int px, int py);
static void ent_sync(void);
static char g_self[PL];
typedef struct { char name[96]; pid_t pid; } Ent;                    /* one holder process per part on the board (halo_entities.c) */
static Ent g_ent[64]; static int g_nent, g_entities_on;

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

/* ---------------- options (state/options.pdl) ---------------- */
#define N_OPT 14
static const char *const OPT_NAME[] = { "dots", "iec", "names", "scope", "run", "speed", "view", "pov", "emoji", "lines", "back", "cjkback", "left", "right" };
static int *opt_slot(int i) { int *s[] = { &g_opt.dots, &g_opt.iec, &g_opt.names, &g_opt.scope, &g_opt.run, &g_opt.speed, &g_opt.view, &g_opt.pov, &g_opt.emoji, &g_opt.lines, &g_opt.back, &g_opt.cjkback, &g_opt.left, &g_opt.right }; return s[i]; }
static void load_options(void) {
    char p[PL + 40]; snprintf(p, sizeof p, "%s/options.pdl", g_state);
    FILE *f = fopen(p, "r"); if (!f) return;
    char l[120];
    while (fgets(l, sizeof l, f)) {
        char *x[3]; if (l[0] == '#' || split(l, x, 3) < 3 || strcmp(x[0], "OPT")) continue;
        for (int i = 0; i < N_OPT; i++) if (!strcmp(x[1], OPT_NAME[i])) { int v = atoi(x[2]), lo = i == 5 || i == 7 ? 1 : 0, hi = i == 5 ? 9 : i == 7 ? 4 : i == 6 || i == 11 ? 3 : 1; *opt_slot(i) = v < lo ? lo : v > hi ? hi : v; }
    }
    fclose(f);
}
static void save_options(void) {
    char p[PL + 40]; snprintf(p, sizeof p, "%s/options.pdl", g_state);
    FILE *f = fopen(p, "w"); if (!f) return;
    fprintf(f, "# HALO_EZ Options, Run/Stop and current speed (a preference: it never changes a result)\n");
    for (int i = 0; i < N_OPT; i++) fprintf(f, "OPT | %s | %d\n", OPT_NAME[i], *opt_slot(i));
    fclose(f);
}

/* ---------------- chips (data: ../chips.pdl) ---------------- */
static void load_chips(void) {
    char p[PL + 40]; snprintf(p, sizeof p, "%s/chips.pdl", g_pkg);
    FILE *f = fopen(p, "r"); if (!f) { note("cannot read chips.pdl"); return; }
    char *l = NULL; size_t cap = 0; int cc = 0;
    while (getline(&l, &cap, f) > 0) {
        char *x[6]; if (l[0] == '#') continue;
        int n = split(l, x, 6);
        if (n < 4 || strcmp(x[0], "CHIP")) continue;
        g_chip = grow(g_chip, g_nchip, &cc, sizeof *g_chip);
        Chip *c = &g_chip[g_nchip++];
        snprintf(c->id, sizeof c->id, "%.31s", x[1]); snprintf(c->label, sizeof c->label, "%.47s", x[2]); snprintf(c->file, sizeof c->file, "%.95s", x[3]);
        snprintf(c->item, sizeof c->item, "%.63s", n > 4 ? x[4] : "");
    }
    free(l); fclose(f);
}
static int chip_by_id(const char *id) { for (int i = 0; i < g_nchip; i++) if (!strcmp(g_chip[i].id, id)) return i; return -1; }
static int chip_by_item(const char *item) { for (int i = 0; i < g_nchip; i++) if (!strcmp(g_chip[i].item, item)) return i; return -1; }
static int cat_by_id(const char *id) { for (int i = 0; i < g_ncatv; i++) if (!strcmp(g_catv[i].id, id)) return i; return -1; }
/* CircuitJS1's component categories and item names (data: ../circuitjs1/menu.pdl) */
static void load_menu(void) {
    char p[PL + 60]; snprintf(p, sizeof p, "%s/circuitjs1/menu.pdl", g_pkg);
    FILE *f = fopen(p, "r"); if (!f) { note("cannot read circuitjs1/menu.pdl"); return; }
    char l[240];
    while (fgets(l, sizeof l, f)) {
        char *x[3]; if (l[0] == '#' || split(l, x, 3) < 3) continue;
        if (!strcmp(x[0], "CAT")) {
            g_catv = grow(g_catv, g_ncatv, &g_ccatv, sizeof *g_catv);
            snprintf(g_catv[g_ncatv].id, sizeof g_catv[0].id, "%.47s", x[1]); snprintf(g_catv[g_ncatv].name, sizeof g_catv[0].name, "%.63s", x[2]); g_ncatv++;
        } else if (!strcmp(x[0], "ITEM")) {
            int c = cat_by_id(x[1]); if (c < 0) continue;
            g_item = grow(g_item, g_nitem, &g_citem, sizeof *g_item);
            g_item[g_nitem].cat = c; snprintf(g_item[g_nitem].name, sizeof g_item[0].name, "%.63s", x[2]); g_nitem++;
        }
    }
    fclose(f);
}
static int cat_has_built(int c) { for (int i = 0; i < g_nitem; i++) if (g_item[i].cat == c && chip_by_item(g_item[i].name) >= 0) return 1; return 0; }
/* what a chip in hand can be fitted as, onto an input or output already on the board */
static int look_of_chip(int c) { if (c < 0 || c >= g_nchip) return L_PLAIN; return !strcmp(g_chip[c].id, "switch") ? L_SWITCH : !strcmp(g_chip[c].id, "button") ? L_BUTTON : !strcmp(g_chip[c].id, "led") ? L_LED : L_PLAIN; }

/* ---------------- the circuit ---------------- */
static int net_id(const char *s) {
    for (int i = 0; i < g_nnet; i++) if (!strcmp(g_net[i].name, s)) return i;
    g_net = grow(g_net, g_nnet, &g_cnet, sizeof *g_net);
    memset(&g_net[g_nnet], 0, sizeof *g_net); snprintf(g_net[g_nnet].name, sizeof g_net[0].name, "%.31s", s);
    return g_nnet++;
}
static Part *add_part(int kind, const char *name) {
    g_part = grow(g_part, g_npart, &g_cpart, sizeof *g_part);
    Part *p = &g_part[g_npart++];
    memset(p, 0, sizeof *p); p->kind = kind; p->x = p->y = -1; p->a = p->b = -1;
    snprintf(p->name, sizeof p->name, "%.31s", name);
    return p;
}
/* parts and AT positions of a chip. Rows are those nand_sim reads; it has already accepted the file when we get here. */
static int load_circuit(const Chip *c, int *w, int *h) {
    char path[PL + 200]; netlist_path(path, sizeof path, c);
    FILE *f = fopen(path, "r"); if (!f) { note("cannot read %s", c->file); return 0; }
    g_npart = g_nnet = 0;
    typedef struct { char name[32]; int x, y, look; } At;
    At *at = NULL; int nat = 0, cat = 0;
    char *l = NULL; size_t cap = 0;
    while (getline(&l, &cap, f) > 0) {
        char *x[8]; if (l[0] == '#') continue;
        int n = split(l, x, 8);
        if (n >= 3 && !strcmp(x[0], "INPUT")) { Part *p = add_part(P_IN, x[1]); p->net = net_id(x[1]); p->v = p->init = atoi(x[2]) != 0; }
        else if (n >= 5 && !strcmp(x[0], "GATE")) { Part *p = add_part(P_GATE, x[1]); p->a = net_id(x[2]); p->b = net_id(x[3]); p->net = net_id(x[4]); }
        else if (n >= 3 && !strcmp(x[0], "OUTPUT")) { Part *p = add_part(P_OUT, x[1]); p->net = net_id(x[2]); }
        else if (n >= 4 && !strcmp(x[0], "AT")) {
            at = grow(at, nat, &cat, sizeof *at); snprintf(at[nat].name, sizeof at[0].name, "%.31s", x[1]); at[nat].x = atoi(x[2]); at[nat].y = atoi(x[3]); at[nat].look = L_PLAIN;
            for (int k = L_SWITCH; n > 4 && k <= L_LED; k++) if (!strcmp(x[4], LOOK_NAME[k])) at[nat].look = k;
            nat++;
        }
        else if (n >= 1 && !strcmp(x[0], "WIRE")) { note("%s: WIRE rows cannot be drawn yet", c->file); g_npart = 0; break; }
    }
    free(l); fclose(f);
    *w = *h = 0;
    int ok = g_npart > 0;
    for (int i = 0; ok && i < g_npart; i++) {
        Part *p = &g_part[i];
        for (int k = 0; k < nat; k++) if (!strcmp(at[k].name, p->name)) { p->x = at[k].x; p->y = at[k].y; p->look = at[k].look; }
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
    char **av = calloc((size_t)g_npart * 2 + 5, sizeof *av); if (!av) return 0;
    int n = 0;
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
        while (val && bad && f && getline(&l, &cap, f) > 0) {
            char *save = NULL, *line = trim(l);
            if (!strncmp(line, "net ", 4)) { char *nm = strtok_r(line + 4, " ", &save), *v = strtok_r(NULL, " ", &save); if (nm && v) for (int i = 0; i < g_nnet; i++) if (!strcmp(g_net[i].name, nm)) val[i] = atoi(v) != 0; }
            else if (!strncmp(line, "unstable ", 9)) { moving = 1; for (char *nm = strtok_r(line + 9, " ", &save); nm; nm = strtok_r(NULL, " ", &save)) for (int i = 0; i < g_nnet; i++) if (!strcmp(g_net[i].name, nm)) bad[i] = 1; }
            else if (!strncmp(line, "nand_sim:", 9) || !strncmp(line, "bad row", 7)) snprintf(err, sizeof err, "%.159s", line);
        }
        free(l); if (f) fclose(f); else close(fd[0]);
        int st = 0; if (pid > 0) waitpid(pid, &st, 0);
        ok = val && bad && pid > 0 && WIFEXITED(st) && WEXITSTATUS(st) == 0;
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
static void strip_clear(void) { g_nstrip = g_cstrip = 0; free(g_strip); g_strip = NULL; }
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
static void unstamp(void) { g_stamped = -1; g_npart = g_nnet = 0; strip_clear(); g_sigs = 0; g_sel = -1; g_unstable = 0; g_down = -1; g_mouse_down = 0; }
/* put chip c on the grid: at the cursor, or (centre) in the middle of the board, the way CircuitJS1's Circuits menu loads an example */
static void do_place(int c, int centre) {
    if (c < 0 || c >= g_nchip) return;
    int w, h;
    unstamp();
    if (!load_circuit(&g_chip[c], &w, &h)) return;
    g_stamped = c;
    if (centre) { g_ox = (GW - w) / 2; g_oy = (GH - h) / 2; }
    else { g_ox = g_cx > GW - w ? GW - w : g_cx; g_oy = g_cy > GH - h ? GH - h : g_cy; }
    if (!simulate(1)) { unstamp(); return; }   /* every net is 0 here: a latch powers up holding 0 */
    for (int i = 0; i < g_npart; i++) if (g_part[i].kind != P_GATE) g_sigs++;
    strip_add();
    note("%s on the board. Stand on an input and press Enter, or click it.", g_chip[c].label);
    char row[120]; snprintf(row, sizeof row, "STAMP | %s | %d,%d", g_chip[c].id, g_ox, g_oy); ledger(row);
}
static void do_flip(int i) {
    if (g_stamped < 0 || i < 0 || i >= g_npart || g_part[i].kind != P_IN || g_part[i].look == L_BUTTON) return;
    g_part[i].v = !g_part[i].v;
    if (!simulate(1)) { g_part[i].v = !g_part[i].v; return; }
    strip_add();
    if (g_unstable) note("UNSTABLE: %s = %d and the circuit does not settle.", g_part[i].name, g_part[i].v); else note("%s = %d", g_part[i].name, g_part[i].v);
    char row[80]; snprintf(row, sizeof row, "FLIP | %s", g_part[i].name); ledger(row);
}
/* a push button: down sets its input, up clears it. Held by the mouse until release, else until PULSE_MS passes. */
static void do_release(void) {
    int i = g_down; g_down = -1; g_mouse_down = 0;
    if (g_stamped < 0 || i < 0 || i >= g_npart || !g_part[i].v) return;
    g_part[i].v = 0;
    if (!simulate(1)) return;
    strip_add(); note("%s released", g_part[i].name);
    char row[80]; snprintf(row, sizeof row, "RELEASE | %s", g_part[i].name); ledger(row);
}
static void do_press(int i, int by_mouse) {
    if (g_stamped < 0 || i < 0 || i >= g_npart || g_part[i].look != L_BUTTON) return;
    if (g_down >= 0 && g_down != i) do_release();
    g_down = i; g_mouse_down = by_mouse; g_up_at = now_ms() + PULSE_MS;
    if (g_part[i].v) return;
    g_part[i].v = 1;
    if (!simulate(1)) { g_part[i].v = 0; g_down = -1; return; }
    strip_add(); note("%s pressed", g_part[i].name);
    char row[80]; snprintf(row, sizeof row, "PRESS | %s", g_part[i].name); ledger(row);
}
static void do_work(int i) { if (i < 0 || i >= g_npart) return; if (g_part[i].look == L_BUTTON) do_press(i, 0); else do_flip(i); }
/* the part in hand is a switch, push button or LED and Cursword stands on a fitting input or output: change what that one is. 1 = done */
static int do_fit(int i) {
    int look = look_of_chip(g_hand); Part *p = &g_part[i];
    if (look == L_PLAIN || p->look == look || p->kind != (look == L_LED ? P_OUT : P_IN)) return 0;
    if (i == g_down) do_release();
    p->look = look;
    if (look == L_BUTTON && p->v) { p->v = 0; if (simulate(1)) strip_add(); }
    note("%s is now %s", p->name, look == L_LED ? "an LED" : look == L_SWITCH ? "a switch" : "a push button");
    char row[80]; snprintf(row, sizeof row, "FIT | %s | %s", p->name, LOOK_NAME[look]); ledger(row);
    return 1;
}
static void do_clear(void) {
    if (g_stamped < 0) return;
    unstamp();
    note("cleared");
    ledger("CLEAR");
}
/* CircuitJS1's Reset: the inputs go back to the netlist's values, the latches to 0, the record starts again */
static void do_reset(void) {
    if (g_stamped < 0) return;
    g_down = -1; g_mouse_down = 0;
    for (int i = 0; i < g_npart; i++) if (g_part[i].kind == P_IN) g_part[i].v = g_part[i].init;
    for (int i = 0; i < g_nnet; i++) g_net[i].v = 0;
    if (!simulate(1)) return;
    strip_clear(); strip_add(); g_sel = -1;
    note("reset");
    ledger("RESET");
}
static int part_at(int x, int y) { if (g_stamped < 0) return -1; for (int i = 0; i < g_npart; i++) if (g_ox + g_part[i].x == x && g_oy + g_part[i].y == y) return i; return -1; }
/* on an input: flip or press; a switch, button or LED in hand is first fitted onto it; on another part: nothing (a near miss must not wipe the circuit); on an empty cell: stamp */
static void do_enter(void) {
    int i = part_at(g_cx, g_cy);
    if (i < 0) do_place(g_hand, 0); else if (do_fit(i)) return; else if (g_part[i].kind == P_IN) do_work(i); else note("%s is not an input.", g_part[i].name);
}
static void set_in(int on) { g_in_on = on; note(on ? "In ON: arrows walk Cursword (Esc leaves)." : "In OFF: arrows and numbers pick buttons."); }

static void do_key(int c) {
    if (c > 32 && c < 127 && (c < '1' || c > '9') && view_key(c)) return;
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
static int strip_h(void) { if (!g_opt.scope) return 0; int s = g_ih * 22 / 100; return s < 80 ? 80 : s > 130 ? 130 : s; }
static void geom(int *cell, int *x0, int *y0) {
    int a = g_iw / GW, b = (g_ih - strip_h()) / GH;
    *cell = a < b ? a : b; if (*cell < 16) *cell = 16;
    *x0 = (g_iw - *cell * GW) / 2; *y0 = (g_ih - strip_h() - *cell * GH) / 2; if (*y0 < 0) *y0 = 0;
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
    int x, y, i;
    if (g_opt.view == 3) { i = pick_3d(px, py); if (i < 0) return; x = g_ox + g_part[i].x; y = g_oy + g_part[i].y; }
    else { if (px < x0 || py < y0 || px >= x0 + cell * GW || py >= y0 + cell * GH) return; x = (px - x0) / cell; y = (py - y0) / cell; i = part_at(x, y); }
    g_in_on = 1;
    g_cx = x; g_cy = y;
    if (i >= 0 && g_part[i].kind == P_IN) {
        if (two_step() && g_sel != i) { g_sel = i; note("%s selected. Click it again to %s.", g_part[i].name, g_part[i].look == L_BUTTON ? "press" : "flip"); }
        else { g_sel = i; if (g_part[i].look == L_BUTTON) do_press(i, 1); else do_flip(i); }
    } else g_sel = -1;
}

/* ---------------- wires: routes, junction dots ---------------- */
static int inverter_like(const Part *p) { return p->kind == P_GATE && p->a == p->b; }      /* a NAND with both inputs on one net is drawn as CircuitJS1's inverter */
static const Symbol *symbol_of(const Part *p) { return &SYM[inverter_like(p)][g_opt.iec != 0]; }
/* how far from the middle of its cell a wire leaves an input, or reaches an output */
static float in_lead(const Part *p, float u) { return p->look == L_SWITCH || p->look == L_BUTTON ? 18 * u : 12.0f; }
static float out_lead(const Part *p, float u) { return p->look == L_LED ? 14 * u : 12.0f; }
static float unit(int cell) { return (float)cell / 62.0f; }
static void centre(const Part *p, int cell, int x0, int y0, float *cx, float *cy) { *cx = (float)(x0 + (g_ox + p->x) * cell + cell / 2); *cy = (float)(y0 + (g_oy + p->y) * cell + cell / 2); }
static Route *add_route(int net, int from, int to) {
    g_route = grow(g_route, g_nroute, &g_croute, sizeof *g_route);
    Route *r = &g_route[g_nroute++]; r->net = net; r->from = from; r->to = to; r->n = 0; return r;
}
static void pt(Route *r, float x, float y) {
    x = floorf(x + .5f); y = floorf(y + .5f);
    if (r->n && r->p[r->n - 1].x == x && r->p[r->n - 1].y == y) return;
    if (r->n < 8) { r->p[r->n].x = x; r->p[r->n].y = y; r->n++; }
}
/* vertical runs already taken, so two nets never lie on top of each other */
typedef struct { float x, y0, y1; int net; } Lane;
static Lane *g_lane; static int g_nlane, g_clane;
static float lane(float x, float ya, float yb, int net) {
    float lo = ya < yb ? ya : yb, hi = ya < yb ? yb : ya;
    for (int again = 1, turn = 0; again && turn < 16; turn++) {
        again = 0;
        for (int i = 0; i < g_nlane; i++) if (g_lane[i].net != net && fabsf(g_lane[i].x - x) < 6 && g_lane[i].y0 <= hi && g_lane[i].y1 >= lo) { x -= 7; again = 1; break; }
    }
    g_lane = grow(g_lane, g_nlane, &g_clane, sizeof *g_lane);
    g_lane[g_nlane].x = x; g_lane[g_nlane].y0 = lo; g_lane[g_nlane].y1 = hi; g_lane[g_nlane++].net = net;
    return x;
}
static void add_junction(float x, float y, int net) {
    for (int i = 0; i < g_njunc; i++) if (g_junc[i].x == x && g_junc[i].y == y && g_junc_net[i] == net) return;
    int cap2 = g_cjunc;
    g_junc = grow(g_junc, g_njunc, &g_cjunc, sizeof *g_junc);
    if (g_cjunc != cap2) { int *q = realloc(g_junc_net, (size_t)g_cjunc * sizeof *q); if (!q) exit(5); g_junc_net = q; }
    g_junc[g_njunc].x = x; g_junc[g_njunc].y = y; g_junc_net[g_njunc++] = net;
}
/* a junction dot goes where three or more wire directions of one net meet (CircuitJS1 draws a post where the number of posts is not two) */
static void find_junctions(void) {
    g_njunc = 0;
    for (int r = 0; r < g_nroute; r++) for (int k = 0; k < g_route[r].n; k++) {
        Pt q = g_route[r].p[k]; int net = g_route[r].net;
        float dir[16]; int nd = 0;
        for (int s = 0; s < g_nroute; s++) if (g_route[s].net == net) for (int i = 0; i + 1 < g_route[s].n; i++) {
            Pt a = g_route[s].p[i], b = g_route[s].p[i + 1];
            float cross = (b.x - a.x) * (q.y - a.y) - (b.y - a.y) * (q.x - a.x), dot = (q.x - a.x) * (b.x - a.x) + (q.y - a.y) * (b.y - a.y), len2 = (b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y);
            if (fabsf(cross) > 0.5f * sqrtf(len2) || dot < 0 || dot > len2) continue;      /* q is not on this segment */
            const Pt end[2] = { a, b };
            for (int e = 0; e < 2; e++) {
                if (end[e].x == q.x && end[e].y == q.y) continue;
                float ang = atan2f(end[e].y - q.y, end[e].x - q.x); int seen = 0;
                for (int j = 0; j < nd; j++) if (fabsf(dir[j] - ang) < 0.05f) seen = 1;
                if (!seen && nd < 16) dir[nd++] = ang;
            }
        }
        if (nd >= 3) add_junction(q.x, q.y, net);
    }
}
static float out_off(const Part *p, int cell);
static void in_off(const Part *d, int k, int cell, float *edge, float *dy, float *turn);
static void build_routes(void) {
    g_nroute = g_nlane = g_njunc = 0;
    if (g_stamped < 0) return;
    int cell, x0, y0; geom(&cell, &x0, &y0);
    float u = unit(cell);
    for (int i = 0; i < g_npart; i++) {
        Part *d = &g_part[i];
        if (d->kind == P_IN) continue;
        int ports = d->kind == P_OUT ? 1 : inverter_like(d) ? 1 : 2;
        for (int k = 0; k < ports; k++) {
            int net = d->kind == P_OUT ? d->net : k ? d->b : d->a, j = 0;
            while (j < g_npart && !(g_part[j].kind != P_OUT && g_part[j].net == net)) j++;
            if (j == g_npart) continue;
            Part *s = &g_part[j];
            float sx, sy, dx, dy, turn; centre(s, cell, x0, y0, &sx, &sy); centre(d, cell, x0, y0, &dx, &dy);
            sx += out_off(s, cell);
            float edge, ey, et; in_off(d, k, cell, &edge, &ey, &et); turn = dx + et; dx += edge; dy += ey;
            sx = floorf(sx + .5f); sy = floorf(sy + .5f); dx = floorf(dx + .5f); dy = floorf(dy + .5f);
            Route *r = add_route(net, j, i);
            pt(r, sx, sy);
            if (dx > sx + 6) {
                if (sy != dy) {
                    if (turn < sx + 6) turn = sx + 6;
                    turn = lane(floorf(turn + .5f), sy, dy, net);
                    pt(r, turn, sy); pt(r, turn, dy);
                }
            } else {      /* feedback: out, a short drop, the diagonal across (CircuitJS1's cross coupled latch), in */
                float a = 12 * u, d1 = 36 * u, dir = dy > sy ? 1.0f : -1.0f;
                if (fabsf(dy - sy) < 2 * d1) d1 = fabsf(dy - sy) / 3;
                pt(r, sx + a, sy); pt(r, sx + a, sy + dir * d1); pt(r, dx - a, dy - dir * d1); pt(r, dx - a, dy);
            }
            pt(r, dx, dy);
        }
    }
    find_junctions();
}

/* ---------------- drawing ---------------- */
static void put_px(int x, int y, uint32_t rgb) {
    if (x < 0 || y < 0 || x >= g_iw || y >= g_ih) return;
    unsigned char *p = g_img + ((size_t)y * (size_t)g_iw + (size_t)x) * 4;
    p[0] = (unsigned char)(rgb >> 16); p[1] = (unsigned char)(rgb >> 8); p[2] = (unsigned char)rgb; p[3] = 255;
}
static void blend(int x, int y, uint32_t rgb, float a) {
    if (x < 0 || y < 0 || x >= g_iw || y >= g_ih || a <= 0) return;
    if (a > 1) a = 1;
    unsigned char *p = g_img + ((size_t)y * (size_t)g_iw + (size_t)x) * 4;
    p[0] = (unsigned char)(p[0] + a * ((int)(rgb >> 16 & 255) - p[0])); p[1] = (unsigned char)(p[1] + a * ((int)(rgb >> 8 & 255) - p[1])); p[2] = (unsigned char)(p[2] + a * ((int)(rgb & 255) - p[2])); p[3] = 255;
}
static void fill(int x, int y, int w, int h, uint32_t c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) put_px(x + i, y + j, c); }
/* a smooth line of width w with round caps (CircuitJS1: width 3) */
static void line(float ax, float ay, float bx, float by, float w, uint32_t c) {
    float r = w / 2, dx = bx - ax, dy = by - ay, len2 = dx * dx + dy * dy;
    int lo_x = (int)floorf((ax < bx ? ax : bx) - r - 1), hi_x = (int)ceilf((ax > bx ? ax : bx) + r + 1);
    int lo_y = (int)floorf((ay < by ? ay : by) - r - 1), hi_y = (int)ceilf((ay > by ? ay : by) + r + 1);
    for (int y = lo_y; y <= hi_y; y++) for (int x = lo_x; x <= hi_x; x++) {
        float t = len2 > 0 ? ((x - ax) * dx + (y - ay) * dy) / len2 : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;
        float ex = x - (ax + t * dx), ey = y - (ay + t * dy), d = sqrtf(ex * ex + ey * ey);
        blend(x, y, c, r + 0.5f - d);
    }
}
static void disc(float cx, float cy, float r, uint32_t c) {
    for (int y = (int)floorf(cy - r - 1); y <= (int)ceilf(cy + r + 1); y++) for (int x = (int)floorf(cx - r - 1); x <= (int)ceilf(cx + r + 1); x++) {
        float ex = x - cx, ey = y - cy; blend(x, y, c, r + 0.5f - sqrtf(ex * ex + ey * ey));
    }
}
/* text in the house 5x7 font at any scale (s 1.5 = 9 px a letter); each pixel is sampled 3x3 so fractions stay readable */
static float text_w(float s, const char *str) { return (float)strlen(str) * 6 * s; }
static void text(float x, float y, float s, uint32_t c, const char *str) {
    for (; *str; str++, x += 6 * s) {
        int ch = (unsigned char)*str; if (ch < 32 || ch > 126) ch = '?';
        for (int py = 0; py < (int)ceilf(7 * s); py++) for (int px = 0; px < (int)ceilf(5 * s); px++) {
            int hit = 0;
            for (int i = 0; i < 9; i++) { int gx = (int)((px + (i % 3 + .5f) / 3) / s), gy = (int)((py + (i / 3 + .5f) / 3) / s); if (gx < 5 && gy < 7 && (F57[ch - 32][gx] & (1 << gy))) hit++; }
            blend((int)x + px, (int)y + py, c, hit / 9.0f);
        }
    }
}
static void text_mid(float cx, float cy, float s, uint32_t c, const char *str) { text(cx - (text_w(s, str) - s) / 2, cy - 3.5f * s, s, c, str); }
static void letter(float cx, float cy, float s, uint32_t c, const char *str) { text_mid(cx, cy, s, c, str); text_mid(cx + 1, cy, s, c, str); }      /* bold, CircuitJS1's H and L */
static uint32_t net_col(int n) { return g_net[n].unstable ? C_BAD : g_net[n].v ? C_HIGH : C_LOW; }
static void draw_sprite(int x, int y, int size) {
    if (!g_sprite) return;
    for (int j = 0; j < size; j++) for (int i = 0; i < size; i++) {
        const unsigned char *p = g_sprite + ((size_t)(j * g_sh / size) * (size_t)g_sw + (size_t)(i * g_sw / size)) * 4;
        if (p[3] > 127) put_px(x + i, y + j, (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2]);
    }
}
static float seg_dist(float px, float py, Pt a, Pt b) {
    float dx = b.x - a.x, dy = b.y - a.y, len2 = dx * dx + dy * dy, t = len2 > 0 ? ((px - a.x) * dx + (py - a.y) * dy) / len2 : 0;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    float ex = px - (a.x + t * dx), ey = py - (a.y + t * dy); return sqrtf(ex * ex + ey * ey);
}
/* the net whose wire runs through the middle part of cell (x,y), or -1: that is the wire "under Cursword" */
static int wire_at(int x, int y) {
    if (g_stamped < 0 || part_at(x, y) >= 0) return -1;
    int cell, x0, y0; geom(&cell, &x0, &y0);
    float cx = (float)(x0 + x * cell + cell / 2), cy = (float)(y0 + y * cell + cell / 2), best = cell * 0.42f; int net = -1;
    for (int r = 0; r < g_nroute; r++) for (int i = 0; i + 1 < g_route[r].n; i++) { float d = seg_dist(cx, cy, g_route[r].p[i], g_route[r].p[i + 1]); if (d < best) { best = d; net = g_route[r].net; } }
    return net;
}
/* the lines of the info box for what is under Cursword (CircuitJS1's lower right text) */
static int info_lines(char out[4][64]) {
    int i = part_at(g_cx, g_cy), w = wire_at(g_cx, g_cy), n = 0;
    if (i >= 0) {
        Part *p = &g_part[i];
        const char *v = g_net[p->net].unstable ? "unsettled" : (p->kind == P_IN ? p->v : g_net[p->net].v) ? "high (1)" : "low (0)";
        if (p->look == L_SWITCH || p->look == L_BUTTON) { snprintf(out[n++], 64, "%s %.31s", p->look == L_SWITCH ? "switch (SPST)" : "push switch (SPST)", p->name); snprintf(out[n++], 64, "%s", p->v ? "closed: high (1)" : "open: low (0)"); }
        else if (p->look == L_LED) { snprintf(out[n++], 64, "LED %.31s", p->name); snprintf(out[n++], 64, "%s", g_net[p->net].unstable ? "unsettled" : g_net[p->net].v ? "lit" : "dark"); }
        else if (p->kind == P_IN) { snprintf(out[n++], 64, "logic input %.31s", p->name); snprintf(out[n++], 64, "%s", v); }
        else if (p->kind == P_OUT) { snprintf(out[n++], 64, "logic output %.31s", p->name); snprintf(out[n++], 64, "%s", v); }
        else {
            snprintf(out[n++], 64, "%s %.31s", inverter_like(p) ? "inverter (NAND)" : "NAND gate", p->name);
            snprintf(out[n++], 64, "Vout = %s", v);
            if (inverter_like(p)) snprintf(out[n++], 64, "in: %.20s=%d", g_net[p->a].name, g_net[p->a].v);
            else snprintf(out[n++], 64, "in: %.20s=%d %.20s=%d", g_net[p->a].name, g_net[p->a].v, g_net[p->b].name, g_net[p->b].v);
        }
    } else if (w >= 0) {
        snprintf(out[n++], 64, "wire (net %.31s)", g_net[w].name);
        snprintf(out[n++], 64, "V = %s", g_net[w].unstable ? "unsettled" : g_net[w].v ? "high (1)" : "low (0)");
    } else if (g_stamped >= 0) {
        snprintf(out[n++], 64, "circuit: %.47s", g_chip[g_stamped].label);
        snprintf(out[n++], 64, "changes = %d", g_nstrip - 1);
        snprintf(out[n++], 64, "%s", g_unstable ? "does not settle" : "settled");
    } else {
        snprintf(out[n++], 64, "empty board");
        snprintf(out[n++], 64, "in hand: %.47s", g_nchip ? g_chip[g_hand].label : "-");
    }
    if (!g_opt.run && n < 4) snprintf(out[n++], 64, "stopped");
    return n;
}
static void draw_info(int x, int y, int w, int h) {
    char l[4][64]; int n = info_lines(l);
    float s = 1.5f; for (int i = 0; i < n; i++) if (text_w(s, l[i]) > w - 10) s = 1.0f;
    fill(x, y, w, h, C_PANEL);
    for (int i = 0; i < n; i++) text((float)x + 6, (float)y + 8 + (float)i * 16, s, C_TEXT, l[i]);
}
/* the record as CircuitJS1 scopes: a dark strip, one column per signal, grid, a 1 px step trace (here one step per change) */
static void draw_scope(int top, int h, int infow) {
    fill(0, top, g_iw, h, C_PANEL);
    fill(0, top, g_iw, 1, C_GRIDLO);
    if (g_stamped < 0 || !g_sigs) return;
    int colw = (g_iw - infow) / g_sigs, row = 0;
    for (int i = 0; i < g_npart; i++) {
        if (g_part[i].kind == P_GATE) continue;
        int x = row * colw, w = colw - 10, hi = top + 30, lo = top + h - 14, step = 12;
        for (int gx = 0; gx * step <= w; gx++) fill(x + gx * step, top + 2, 1, h - 4, gx % 10 ? C_GRIDLO : C_GRIDHI);
        fill(x, (hi + lo) / 2, w, 1, C_GRIDLO); fill(x, lo, w, 1, C_GRIDHI);
        int fit = w / step; if (fit < 1) fit = 1;
        int from = g_nstrip > fit ? g_nstrip - fit : 0, prev = -1;
        for (int t = from; t < g_nstrip; t++) {
            char v = g_strip[(size_t)t * (size_t)g_sigs + (size_t)row];
            int px = x + (t - from) * step, py = v == '1' ? hi : v == '0' ? lo : (hi + lo) / 2;
            uint32_t c = v == '?' ? C_BAD : C_HIGH;
            if (prev >= 0 && prev != py) fill(px, prev < py ? prev : py, 2, abs(py - prev) + 2, c);
            fill(px, py, step, 2, c);
            prev = py;
        }
        char lab[48]; snprintf(lab, sizeof lab, "%.20s = %c", g_part[i].name, sig_char(&g_part[i]) == '1' ? 'H' : sig_char(&g_part[i]) == '0' ? 'L' : '?');
        fill(x + 3, top + 6, (int)text_w(1.5f, lab) + 6, 15, C_PANEL);
        text((float)x + 6, (float)top + 8, 1.5f, C_TEXT, lab);
        row++;
    }
}
static void draw_symbol(const Symbol *m, float cx, float cy, float u, uint32_t c) {
    float px = 0, py = 0;
    for (int i = 0; i < m->n; i++) {
        const Step *s = &m->step[i];
        if (s->op == 'M') { px = s->x1; py = s->y1; }
        else if (s->op == 'L') { line(cx + px * u, cy + py * u, cx + s->x1 * u, cy + s->y1 * u, 3, c); px = s->x1; py = s->y1; }
        else if (s->op == 'C') {
            float lx = px, ly = py;
            for (int k = 1; k <= 16; k++) {
                float t = k / 16.0f, q = 1 - t;
                float x = q * q * q * px + 3 * q * q * t * s->x1 + 3 * q * t * t * s->x2 + t * t * t * s->x3, y = q * q * q * py + 3 * q * q * t * s->y1 + 3 * q * t * t * s->y2 + t * t * t * s->y3;
                line(cx + lx * u, cy + ly * u, cx + x * u, cy + y * u, 3, c); lx = x; ly = y;
            }
            px = s->x3; py = s->y3;
        } else if (s->op == 'O') { disc(cx + s->x1 * u, cy + s->y1 * u, s->x2 * u + 1.8f, c); disc(cx + s->x1 * u, cy + s->y1 * u, s->x2 * u - 0.8f, C_BG); }
    }
    if (m->mark) text_mid(cx - 1, cy - 6 * u, 1.5f, C_BODY, m->mark);
}
/* CircuitJS1's SwitchElm between a high rail and the wire: white arm, raised when open. Its push switch looks the same; the plunger is ours, to tell them apart. */
static void draw_switch(const Part *p, float cx, float cy, float u, uint32_t arm) {
    float a = cx - 16 * u, b = cx + 8 * u, lift = p->v ? 0 : 16 * u;
    line(a - 10 * u, cy, a, cy, 3, C_HIGH);
    line(a - 10 * u, cy - 7 * u, a - 10 * u, cy + 7 * u, 3, C_HIGH);
    line(b, cy, cx + 18 * u, cy, 3, net_col(p->net));
    line(a, cy, b, cy - lift, 3, arm);
    if (p->look == L_BUTTON) {
        float mx = (a + b) / 2, top = cy - lift / 2;
        line(mx, top - 2, mx, top - 12 * u, 2, arm); line(mx - 7 * u, top - 12 * u, mx + 7 * u, top - 12 * u, 3, arm);
    }
    disc(a, cy, 3, C_POST); disc(b, cy, 3, C_POST);
    text_mid(cx - 4 * u, cy + 13 * u, 1.0f, C_BODY, p->name);
}
/* CircuitJS1's LEDElm: a grey ring of radius 12, filled by the current (here: full red when high, black when low) */
static void draw_led(const Part *p, float cx, float cy, float u, uint32_t edge) {
    float r = 14 * u;
    disc(cx, cy, r, edge); disc(cx, cy, r - 2.5f, C_BG);
    disc(cx, cy, r - 5, !g_net[p->net].unstable && g_net[p->net].v ? C_BAD : 0x200000);
    text_mid(cx, cy + r + 9 * u, 1.0f, C_BODY, p->name);
}
#include "halo_views.c"
/* everything that does not move. Dots and Cursword are put on a copy of this for each frame. */
static void draw(void) {
    int cell, x0, y0; geom(&cell, &x0, &y0);
    float u = unit(cell);
    fill(0, 0, g_iw, g_ih, C_BG);
    build_routes();
    if (g_opt.view == 3) { draw_3d(cell, x0, y0, g_ih - strip_h()); goto below; }
    draw_grid(cell, x0, y0);
    int at = part_at(g_cx, g_cy), atw = wire_at(g_cx, g_cy);
    if (g_stamped >= 0) {
        for (int pass = 0; pass < 2; pass++) for (int r = 0; r < g_nroute; r++) {      /* low wires first: a live one is never hidden under a dead one */
            Route *w = &g_route[r];
            if ((g_net[w->net].v != 0) != pass) continue;
            uint32_t c = w->net == atw || (at >= 0 && g_part[at].kind == P_IN && g_part[at].net == w->net) ? C_SEL : net_col(w->net);
            for (int i = 0; i + 1 < w->n; i++) line(w->p[i].x, w->p[i].y, w->p[i + 1].x, w->p[i + 1].y, 3, g_opt.view == 1 && c != C_SEL ? (g_net[w->net].unstable ? C_BAD : g_net[w->net].v ? T_ON : T_OFF) : c);
        }
        ties_flat(cell, x0, y0);
        for (int i = 0; i < g_njunc && g_opt.view != 1; i++) disc(g_junc[i].x, g_junc[i].y, 4, C_POST);
        for (int i = 0; i < g_npart; i++) {
            Part *p = &g_part[i];
            float cx, cy; centre(p, cell, x0, y0, &cx, &cy);
            if (g_opt.view == 1) { card_part(p, cx, cy, cell, i == at); continue; }
            if (g_opt.view == 2) { cjk_part(p, cx, cy, cell, i == at); continue; }
            if (g_opt.emoji) { if (i == at) disc(cx, cy, cell * 0.44f, C_SEL); emoji_part(p, cx, cy, cell); part_caption(p, cx, cy + cell * 0.44f); continue; }
            float s = cell >= 52 ? 3.0f : 2.0f;
            if (p->kind == P_GATE) {
                draw_symbol(symbol_of(p), cx, cy, u, i == at ? C_SEL : C_BODY);
                if (g_opt.names) text_mid(cx - 4 * u, cy, 1.0f, C_DIM, p->name);
            } else if (p->look == L_SWITCH || p->look == L_BUTTON) {
                draw_switch(p, cx, cy, u, i == at ? C_SEL : C_TEXT);
            } else if (p->look == L_LED) {
                draw_led(p, cx, cy, u, i == at ? C_SEL : C_LOW);
            } else {
                char v = sig_char(p);
                const char *hl = v == '1' ? "H" : v == '0' ? "L" : "?";
                letter(cx, cy, s, i == at ? C_SEL : v == '?' ? C_BAD : p->kind == P_IN ? C_TEXT : C_BODY, hl);
                float side = p->kind == P_IN ? -1.0f : 1.0f;
                text_mid(cx + side * (12 + text_w(1.5f, p->name) / 2), cy, 1.5f, C_BODY, p->name);
            }
        }
    }
    if (g_opt.lines && g_stamped >= 0) root_tag((float)(x0 + cell * GW / 2), (float)(y0 + 12));
below:
    if (g_unstable) text_mid(g_iw / 2.0f, 30, 2.0f, C_BAD, "UNSTABLE");
    { char tag[48]; snprintf(tag, sizeof tag, "%s%s%s", g_opt.view == 3 ? POV_NAME[g_opt.pov] : VIEW_NAME[g_opt.view], g_opt.emoji ? " emoji" : "", g_opt.lines ? " lines" : ""); text(g_iw - text_w(1.0f, tag) - 6, 6, 1.0f, C_TEXT, tag); }
    text(6, 6, 1.0f, C_DIM, g_note);
    int sh = strip_h();
    if (sh) { int infow = g_iw >= 420 ? 210 : g_iw / 2; draw_scope(g_ih - sh, sh, infow); draw_info(g_iw - infow + 2, g_ih - sh + 2, infow - 2, sh - 2); }
    else draw_info(g_iw - 210, g_ih - 70, 210, 70);
}
static void draw_cursword(void) {
    if (g_opt.view == 3) return;
    int cell, x0, y0; geom(&cell, &x0, &y0);
    int px = x0 + g_cx * cell, py = y0 + g_cy * cell;
    if (part_at(g_cx, g_cy) < 0 && wire_at(g_cx, g_cy) < 0) draw_sprite(px + 4, py + 4, cell - 8);
    else draw_sprite(px + cell - cell / 3, py + cell - cell / 3, cell / 3);
}
/* yellow squares 16 px apart, moving from the driver along every wire that is high */
static int live_wires(void) { for (int r = 0; r < g_nroute; r++) if (g_net[g_route[r].net].v && !g_net[g_route[r].net].unstable) return 1; return 0; }
static void draw_dots(void) {
    for (int r = 0; r < g_nroute; r++) {
        Route *w = &g_route[r];
        if (!g_net[w->net].v || g_net[w->net].unstable) continue;
        float next = (float)fmod(g_phase, DOT_GAP), done = 0;
        for (int i = 0; i + 1 < w->n; i++) {
            float dx = w->p[i + 1].x - w->p[i].x, dy = w->p[i + 1].y - w->p[i].y, len = sqrtf(dx * dx + dy * dy);
            for (; next < done + len; next += DOT_GAP) {
                float t = (next - done) / len;
                fill((int)(w->p[i].x + t * dx + .5f) - 2, (int)(w->p[i].y + t * dy + .5f) - 2, 4, 4, C_DOT);
            }
            done += len;
        }
    }
}

/* ---------------- projections ---------------- */
/* write text to <state>/<name> only when it differs from what is there (the renderer re-parses on every change) */
static void publish_over(const char *name, const void *body, size_t n, int compare) {
    char dst[PL + 60], tmp[PL + 80];
    snprintf(dst, sizeof dst, "%s/%s", g_state, name);
    snprintf(tmp, sizeof tmp, "%s.tmp", dst);
    FILE *f = compare ? fopen(dst, "rb") : NULL;
    if (f) {
        struct stat st; int same = 0;
        if (!fstat(fileno(f), &st) && (size_t)st.st_size == n) { char *old = malloc(n + 1); same = old && fread(old, 1, n, f) == n && !memcmp(old, body, n); free(old); }
        fclose(f);
        if (same) return;
    }
    f = fopen(tmp, "wb"); if (!f) return;
    fwrite(body, 1, n, f); fclose(f);
    if (rename(tmp, dst)) unlink(tmp);
}
static void publish(const char *name, const char *body, size_t n) { publish_over(name, body, n, 1); }
/* one picture: the still scene, the dots at their place now, Cursword on top */
static void frame_out(int compare) {
    size_t n = (size_t)g_iw * (size_t)g_ih * 4;
    memcpy(g_img, g_base, n);
    if (g_stamped >= 0 && g_opt.run && g_opt.dots && g_opt.view == 0) draw_dots();      /* CircuitJS1 draws no current while stopped */
    draw_cursword();
    publish_over("screen.raw", g_img, n, compare);
}
static void write_ui(void) {
    char *b = NULL; size_t n = 0; FILE *f = open_memstream(&b, &n); if (!f) return;
    char verb[PL * 2 + 80];
    snprintf(verb, sizeof verb, "'%s/ops/+x/halo_ez.+x' ctl '%s'", g_pkg, g_pkg);
    fprintf(f, "title=halo-ez\ncanvas_raw=%s/screen.raw\n", g_state);
    fprintf(f, "interact_class=%s\ninteract_armed=%d\ninteract_label=%s\n", g_in_on ? "interact-active" : "", g_in_on, g_in_on ? "ON" : "OFF");
    fprintf(f, "bv_h1=%s/keys.txt\nbv_h2=%s/keyboard/history.txt\nbv_session=%s/session\n", g_state, g_state, g_state);
    fprintf(f, "in_act=%s IN\nclear_act=%s CLEAR\nreset_act=%s RESET\nrecord_act=%s RECORD\nrun_act=%s RUN\nslower_act=%s 'SPEED -'\nfaster_act=%s 'SPEED +'\n", verb, verb, verb, verb, verb, verb, verb);
    fprintf(f, "dots_act=%s 'OPT dots'\niec_act=%s 'OPT iec'\nnames_act=%s 'OPT names'\nscope_act=%s 'OPT scope'\n", verb, verb, verb, verb);
    fprintf(f, "dots_label=current dots: %s\niec_label=gate symbols: %s\nnames_label=gate names: %s\nscope_label=scope strip: %s\n", g_opt.dots ? "on" : "off", g_opt.iec ? "IEC" : "ANSI", g_opt.names ? "on" : "off", g_opt.scope ? "on" : "off");
    fprintf(f, "run_label=%s\nrun_cls=%s\nspeed=%d of 9\n", g_opt.run ? "RUN / Stop" : "Run / STOP", g_opt.run ? "" : "stopped", g_opt.speed);
    fprintf(f, "circuit_label=%s\n", g_stamped >= 0 ? g_chip[g_stamped].label : "(none)");
    fprintf(f, "n_chip=%d\n", g_nchip);
    /* the house book : page standard, the two side bars (each collapses; a bottom bar button brings it back), the view rows, and every part on the board as a numbered row */
    fprintf(f, "book_label=book: halo-ez\npage_label=page: %s\nleft_on=%s\nright_on=%s\nleft_cls=%s\n", g_stamped >= 0 ? g_chip[g_stamped].id : "empty", g_opt.left ? "1" : "", g_opt.right ? "1" : "", g_opt.left ? "rail-on" : "rail-off");
    fprintf(f, "key_act=%s 'KEY %%KEY'\nleft_act=%s 'OPT left'\nright_act=%s 'OPT right'\n", verb, verb, verb);
    fprintf(f, "left_label=%s Draw\nright_label=%s Parts\n", g_opt.left ? "hide" : "show", g_opt.right ? "hide" : "show");
    { static const struct { int key; const char *label; } V[] = { { '/', "/  card look" }, { '`', "`  Chinese" }, { '\\', "\\  emoji" }, { '?', "?  hierarchy lines" }, { 'p', "p  2D / 3D" }, { 'y', "y  3D first person" }, { 'u', "u  3D third person" }, { 'i', "i  3D free roam" }, { 'o', "o  3D bird's eye" }, { 'q', "q  turn left" }, { 'e', "e  turn right" }, { 'w', "w  walk forward" }, { 's', "s  walk back" }, { 'a', "a  walk left" }, { 'd', "d  walk right" } };
      int nv = (int)(sizeof V / sizeof V[0]); fprintf(f, "n_view=%d\n", nv); for (int i = 0; i < nv; i++) fprintf(f, "view_%d_label=%s\nview_%d_act=%s 'KEY %d'\n", i, V[i].label, i, verb, V[i].key); }
    fprintf(f, "n_part=%d\n", g_npart);
    for (int i = 0; i < g_npart; i++) {
        Part *p = &g_part[i]; char lab[120]; const char *act = "SEL"; char v = sig_char(p);
        const char *hl = v == '1' ? "H" : v == '0' ? "L" : "?", *sel = i == g_sel ? "> " : "";
        if (p->kind == P_GATE) snprintf(lab, sizeof lab, "%s%.31s  %s  %s", sel, p->name, inverter_like(p) ? "inverter" : "NAND", hl);
        else if (p->look == L_BUTTON) { snprintf(lab, sizeof lab, "%s%.31s: %s  button (press)", sel, p->name, hl); act = "PRESS"; }
        else if (p->kind == P_IN) { snprintf(lab, sizeof lab, "%s%.31s: %s  %s (flip)", sel, p->name, hl, p->look == L_SWITCH ? "switch" : "input"); act = "FLIP"; }
        else snprintf(lab, sizeof lab, "%s%.31s: %s  %s", sel, p->name, hl, p->look == L_LED ? "LED" : "output");
        fprintf(f, "part_%d_label=%s\npart_%d_act=%s '%s %s'\n", i, lab, i, verb, act, p->name);
    }
    /* the left side bar: the category list, or one category's items behind a back row */
    fprintf(f, "cat_open=%s\nback_act=%s BACK\n", g_cat >= 0 ? "1" : "", verb);
    fprintf(f, "cat_title=%s\n", g_cat >= 0 ? g_catv[g_cat].name : "Draw");
    fprintf(f, "cat_note=%s\n", g_cat >= 0 && !cat_has_built(g_cat) ? "not yet" : "");
    fprintf(f, "n_cat=%d\n", g_cat < 0 ? g_ncatv : 0);
    for (int i = 0; g_cat < 0 && i < g_ncatv; i++) fprintf(f, "cat_%d_label=%s\ncat_%d_act=%s 'CAT %s'\n", i, g_catv[i].name, i, verb, g_catv[i].id);
    int ni = 0;
    for (int i = 0; i < g_nitem; i++) {
        if (g_item[i].cat != g_cat) continue;
        const char *name = g_item[i].name; const char *shown = strncmp(name, "Add ", 4) ? name : name + 4;
        int c = chip_by_item(name);
        if (c >= 0) fprintf(f, "item_%d_label=%s%s\nitem_%d_cls=he-part\nitem_%d_act=%s 'HAND %s'\n", ni, c == g_hand ? "> " : "", strcmp(g_chip[c].id, "dlatch") ? shown : "D latch (Latch/Register)", ni, ni, verb, g_chip[c].id);
        else fprintf(f, "item_%d_label=%s (not yet)\nitem_%d_cls=he-notyet\nitem_%d_act=%s NOTYET\n", ni, shown, ni, ni, verb);
        ni++;
    }
    fprintf(f, "n_item=%d\n", ni);
    for (int i = 0; i < g_nchip; i++)
        fprintf(f, "chip_%d_label=%s%s\nchip_%d_act=%s 'HAND %s'\nchip_%d_load=%s 'LOAD %s'\n", i, i == g_hand ? "> " : "", g_chip[i].label, i, verb, g_chip[i].id, i, verb, g_chip[i].id);
    int k = 0;
    for (int i = 0; i < g_npart; i++) if (g_part[i].kind == P_IN) {
        int push = g_part[i].look == L_BUTTON;
        fprintf(f, "in_%d_label=%s: %s  (%s)\nin_%d_act=%s '%s %s'\n", k, g_part[i].name, g_part[i].v ? "H" : "L", push ? "press" : "flip", k, verb, push ? "PRESS" : "FLIP", g_part[i].name); k++;
    }
    fprintf(f, "n_in=%d\n", k);
    /* File menu: the rows of the netlist on the page (or in hand), read only */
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
    fprintf(f, "options run=%d speed=%d dots=%d iec=%d names=%d scope=%d\n", g_opt.run, g_opt.speed, g_opt.dots, g_opt.iec, g_opt.names, g_opt.scope);
    fprintf(f, "category %s\n", g_cat >= 0 ? g_catv[g_cat].id : "-");
    fprintf(f, "view %s pov=%d emoji=%d lines=%d left=%d right=%d\n", VIEW_NAME[g_opt.view], g_opt.pov, g_opt.emoji, g_opt.lines, g_opt.left, g_opt.right);
    if (g_opt.view == 3) fprintf(f, "camera %.2f %.2f yaw=%.0f tilt=%.0f picture=%d\n", g_camx, g_camz, g_yaw, g_tilt, g_have3d);
    for (int i = 0; i < g_nent; i++) fprintf(f, "entity %s\n", g_ent[i].name);
    for (int i = 0; i < g_npart; i++) {
        Part *p = &g_part[i];
        if (p->kind == P_IN) fprintf(f, "in %s %d at %d,%d%s%s%s\n", p->name, p->v, g_ox + p->x, g_oy + p->y, p->look ? " " : "", p->look ? LOOK_NAME[p->look] : "", i == g_sel ? " selected" : "");
        if (p->kind == P_OUT) fprintf(f, "out %s %c at %d,%d%s%s\n", p->name, sig_char(p), g_ox + p->x, g_oy + p->y, p->look ? " " : "", p->look ? LOOK_NAME[p->look] : "");
        if (p->kind == P_GATE) fprintf(f, "gate %s %s at %d,%d\n", p->name, inverter_like(p) ? "inverter" : "nand", g_ox + p->x, g_oy + p->y);
    }
    for (int i = 0; i < g_nnet; i++) fprintf(f, "net %s %c\n", g_net[i].name, g_net[i].unstable ? '?' : g_net[i].v ? '1' : '0');
    int row = 0;
    for (int i = 0; i < g_npart; i++) if (g_part[i].kind != P_GATE) {
        fprintf(f, "strip %s ", g_part[i].name);
        for (int t = 0; t < g_nstrip; t++) fputc(g_strip[(size_t)t * (size_t)g_sigs + (size_t)row], f);
        fputc('\n', f); row++;
    }
    if (g_stamped >= 0) {
        fprintf(f, "junctions %d\n", g_njunc);
        for (int i = 0; i < g_njunc; i++) fprintf(f, "junction %s %d,%d\n", g_net[g_junc_net[i]].name, (int)g_junc[i].x, (int)g_junc[i].y);
        for (int r = 0; r < g_nroute; r++) { Route *w = &g_route[r]; fprintf(f, "wire %s %s>%s", g_net[w->net].name, g_part[w->from].name, g_part[w->to].name); for (int i = 0; i < w->n; i++) fprintf(f, " %d,%d", (int)w->p[i].x, (int)w->p[i].y); fputc('\n', f); }
    }
    char l[4][64]; int ni = info_lines(l);
    fprintf(f, "info");
    for (int i = 0; i < ni; i++) fprintf(f, "%s %s", i ? " |" : "", l[i]);
    fprintf(f, "\nnote %s\n", g_note);
    fclose(f);
    publish("screen.txt", b, n); free(b);
}
static void show(void) {
    g_seq++;
    draw();
    memcpy(g_base, g_img, (size_t)g_iw * (size_t)g_ih * 4);
    char rec[64]; snprintf(rec, sizeof rec, "overlay_w=%d\noverlay_h=%d\n", g_iw, g_ih);
    frame_out(1);
    publish("screen.receipt.txt", rec, strlen(rec));
    write_text();
    write_ui();
    ent_sync();
}

/* ---------------- is the window on screen? ---------------- */
/* The renderer writes one registry row per window: #.desktop/livedesk_hq_windows_<its pid>.txt with minimized=0|1. Its pid is our parent; else the one `open` recorded. No row (a harness) = visible. */
static int minimized(void) {
    char p[PL + 80]; long pid = (long)getppid();
    snprintf(p, sizeof p, "%s/#.desktop/livedesk_hq_windows_%ld.txt", g_house, pid);
    FILE *f = fopen(p, "r");
    if (!f) {
        snprintf(p, sizeof p, "%s/renderer.pid", g_state);
        FILE *q = fopen(p, "r"); if (!q) return 0;
        int got = fscanf(q, "%ld", &pid); fclose(q);
        if (got != 1) return 0;
        snprintf(p, sizeof p, "%s/#.desktop/livedesk_hq_windows_%ld.txt", g_house, pid);
        f = fopen(p, "r"); if (!f) return 0;
    }
    char l[600]; int m = 0;
    while (fgets(l, sizeof l, f)) if (strstr(l, "title=halo-ez") && strstr(l, "|minimized=1")) m = 1;
    fclose(f); return m;
}
static int animating(void) { return g_stamped >= 0 && g_opt.run && g_opt.dots && g_opt.view == 0 && live_wires() && !minimized(); }

/* ---------------- inbound ---------------- */
static long g_off_keys, g_off_hist, g_off_cmd;
static char *read_new(const char *path, long *off) {
    struct stat st;
    if (stat(path, &st)) return NULL;
    if (st.st_size < *off) *off = 0;
    if (st.st_size == *off) return NULL;
    FILE *f = fopen(path, "r"); if (!f) return NULL;
    if (fseek(f, *off, SEEK_SET)) { fclose(f); return NULL; }
    size_t want = (size_t)(st.st_size - *off);
    char *b = malloc(want + 1); if (!b) { fclose(f); return NULL; }
    size_t n = fread(b, 1, want, f); fclose(f);
    while (n && b[n - 1] != '\n') n--;          /* a half written line waits for the next wake */
    b[n] = 0; *off += (long)n;
    if (*off > 16384 && *off == (long)st.st_size && !truncate(path, 0)) *off = 0;
    return b;
}
static int on_off(const char *arg, int now) { while (*arg == ' ') arg++; return !strcmp(arg, "on") ? 1 : !strcmp(arg, "off") ? 0 : !now; }
static void do_cmd(char *l) {
    l = trim(l);
    if (!strcmp(l, "IN") || !strncmp(l, "IN ", 3)) set_in(on_off(l + 2, g_in_on));
    else if (!strncmp(l, "HAND ", 5)) do_hand(chip_by_id(l + 5));
    else if (!strncmp(l, "LOAD ", 5)) do_place(chip_by_id(l + 5), 1);
    else if (!strcmp(l, "STAMP")) do_place(g_hand, 0);
    else if (!strncmp(l, "CAT ", 4)) { int c = cat_by_id(l + 4); if (c >= 0) { g_cat = c; note("%s%s", g_catv[c].name, cat_has_built(c) ? "" : ": not yet"); } }
    else if (!strcmp(l, "BACK")) g_cat = -1;
    else if (!strcmp(l, "NOTYET")) note("not built yet");
    else if (!strncmp(l, "PRESS ", 6)) { for (int i = 0; i < g_npart; i++) if (g_part[i].kind == P_IN && !strcmp(g_part[i].name, l + 6)) { do_press(i, 0); break; } }
    else if (!strcmp(l, "RELEASE")) do_release();
    else if (!strncmp(l, "FLIP ", 5)) { for (int i = 0; i < g_npart; i++) if (g_part[i].kind == P_IN && !strcmp(g_part[i].name, l + 5)) { do_flip(i); break; } }
    else if (!strcmp(l, "CLEAR")) do_clear();
    else if (!strcmp(l, "RESET")) do_reset();
    else if (!strcmp(l, "RECORD")) { strip_clear(); strip_add(); note("record cleared"); }
    else if (!strcmp(l, "RUN") || !strncmp(l, "RUN ", 4)) { g_opt.run = on_off(l + 3, g_opt.run); note(g_opt.run ? "running" : "stopped: no current is drawn"); save_options(); }
    else if (!strncmp(l, "SPEED ", 6)) { const char *a = l + 6; int v = !strcmp(a, "+") ? g_opt.speed + 1 : !strcmp(a, "-") ? g_opt.speed - 1 : atoi(a); g_opt.speed = v < 1 ? 1 : v > 9 ? 9 : v; save_options(); }
    else if (!strncmp(l, "KEY ", 4)) { int k = atoi(l + 4); if (k > 32 && k < 127) view_key(k); }
    else if (!strncmp(l, "SEL ", 4)) { for (int i = 0; i < g_npart; i++) if (!strcmp(g_part[i].name, l + 4)) { g_cx = g_ox + g_part[i].x; g_cy = g_oy + g_part[i].y; g_sel = i; note("%s selected", g_part[i].name); break; } }
    else if (!strncmp(l, "OPT ", 4)) { for (int i = 0; i < N_OPT; i++) { if (i == 4 || i == 5 || i == 6 || i == 7 || i == 10 || i == 11) continue; size_t len = strlen(OPT_NAME[i]); if (!strncmp(l + 4, OPT_NAME[i], len) && (l[4 + len] == 0 || l[4 + len] == ' ')) { *opt_slot(i) = on_off(l + 4 + len, *opt_slot(i)); save_options(); } } }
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
    /* the renderer writes this when button 1 comes up on a canvas of class "release" */
    snprintf(p, sizeof p, "%s/session/pieces/display/canvas_release.txt", g_state);
    if (!access(p, F_OK)) {
        if (g_mouse_down && did) { show(); usleep(150000); }      /* press and release in one wake: the press is still seen */
        unlink(p); if (g_mouse_down) { do_release(); did = 1; }
    }
    return did;
}
static int set_size(int w, int h) {
    unsigned char *ni = malloc((size_t)w * (size_t)h * 4), *nb = malloc((size_t)w * (size_t)h * 4);
    if (!ni || !nb) { free(ni); free(nb); return 0; }
    free(g_img); free(g_base); g_img = ni; g_base = nb; g_iw = w; g_ih = h;
    return 1;
}
/* the renderer writes "<w> <h>" of the canvas box into our session (the bv_session var): draw exactly that many pixels */
static int apply_view(void) {
    char p[PL + 80]; snprintf(p, sizeof p, "%s/session/pieces/display/board_view.txt", g_state);
    FILE *f = fopen(p, "r"); if (!f) return 0;
    int w = 0, h = 0, got = fscanf(f, "%d %d", &w, &h); fclose(f);
    if (got != 2 || w < 240 || h < 240 || w > 4000 || h > 3000 || (w == g_iw && h == g_ih)) return 0;
    return set_size(w, h);
}
/* Cursword's own sprite (the entity's sprite.csv: "r,g,b,a" rows, a square) */
static void load_sprite(void) {
    char p[PL + 80]; snprintf(p, sizeof p, "%s/_.monads/_.cursword/entities/cursword/sprite.csv", g_house);
    FILE *f = fopen(p, "r"); if (!f) { note("Cursword's sprite is missing"); return; }
    char l[64]; int res = 0, cap = 0, n = 0;
    while (fgets(l, sizeof l, f)) {
        int r, g, b, a;
        if (l[0] == '#') { if (sscanf(l, "# resolution=%d", &res) != 1) { /* another comment */ } continue; }
        if (sscanf(l, "%d,%d,%d,%d", &r, &g, &b, &a) != 4) continue;
        g_sprite = grow(g_sprite, n, &cap, 4);
        unsigned char *q = g_sprite + (size_t)n++ * 4; q[0] = (unsigned char)r; q[1] = (unsigned char)g; q[2] = (unsigned char)b; q[3] = (unsigned char)a;
    }
    fclose(f);
    if (res > 0 && n >= res * res) { g_sw = g_sh = res; } else { free(g_sprite); g_sprite = NULL; }
}

/* ---------------- waiting ---------------- */
static void on_term(int s) { (void)s; g_quit = 1; }
static long long now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000; }
#ifdef __APPLE__
static int g_kq = -1;
static void watch(const char *path) {
    int fd = open(path, O_EVTONLY);
    if (fd < 0) return;
    struct kevent e; EV_SET(&e, fd, EVFILT_VNODE, EV_ADD | EV_CLEAR, NOTE_WRITE | NOTE_EXTEND, 0, 0);
    kevent(g_kq, &e, 1, NULL, 0, NULL);
}
static void wait_setup(const char *const *paths, int n) { g_kq = kqueue(); for (int i = 0; i < n; i++) watch(paths[i]); }
static void wait_change(int ms) { struct kevent e[8]; struct timespec t = { ms / 1000, (long)(ms % 1000) * 1000000L }; kevent(g_kq, NULL, 0, e, 8, &t); }
#else
static int g_ifd = -1;
static void wait_setup(const char *const *paths, int n) { g_ifd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC); for (int i = 0; i < n; i++) inotify_add_watch(g_ifd, paths[i], IN_MODIFY | IN_CLOSE_WRITE | IN_CREATE | IN_MOVED_TO); }
static void wait_change(int ms) { struct pollfd p = { g_ifd, POLLIN, 0 }; if (poll(&p, 1, ms) > 0) { char junk[2048]; while (read(g_ifd, junk, sizeof junk) > 0) { } } }
#endif

#include "halo_entities.c"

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
    if (argc >= 5 && !strcmp(argv[1], "entity")) { signal(SIGTERM, on_term); return entity_main(argv[2], argv[3], argv[4]); }
    if (argc >= 3 && !strcmp(argv[1], "open")) return open_window(argv[2]);
    if (argc >= 6 && !strcmp(argv[1], "px")) {
        FILE *f = fopen(argv[2], "rb"); if (!f) return 1;
        unsigned char c[4]; long off = (atol(argv[5]) * atol(argv[3]) + atol(argv[4])) * 4;
        if (fseek(f, off, SEEK_SET) || fread(c, 1, 4, f) != 4) { fclose(f); return 1; }
        fclose(f); printf("#%02x%02x%02x\n", c[0], c[1], c[2]); return 0;
    }
    if (argc < 3) { fprintf(stderr, "usage: halo_ez <house> <pkg>\n       halo_ez ctl <pkg> <command>\n       halo_ez open <house>\n       halo_ez px <screen.raw> <w> <x> <y>\n"); return 2; }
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
    snprintf(p, sizeof p, "%s/session/pieces/display/canvas_release.txt", g_state); unlink(p);
    snprintf(p, sizeof p, "%s/ledger.txt", g_state);              /* a new window starts with Cursword alone; the last record is kept */
    snprintf(q, sizeof q, "%s/ledger-archive.txt", g_state);
    keep_then_empty(p, q);
    load_options();
    load_chips();
    load_menu();
    load_sprite();
    load_looks();
    emv_load(g_house);
    { char d[PL + 40]; snprintf(d, sizeof d, "%s/#.desktop", g_house); g_entities_on = argv[0][0] == '/' && !access(d, W_OK); snprintf(g_self, sizeof g_self, "%s", argv[0]); }      /* a house without a desktop folder has no taskbar */
    if (!set_size(g_iw, g_ih)) return 5;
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
    long long last = now_ms();
    while (!g_quit) {
        int changed = apply_view();
        changed |= poll_inbound();
        if (changed) { show(); continue; }
        int move = animating();
        int ms = move ? FRAME_MS : 1000;
        if (g_down >= 0 && !g_mouse_down) { long long left = g_up_at - now_ms(); if (left < ms) ms = left > 1 ? (int)left : 1; }
        wait_change(ms);
        if (getppid() != owner) break;          /* the window closed */
        long long t = now_ms();
        if (g_down >= 0 && !g_mouse_down && t >= g_up_at) { do_release(); show(); }
        if (!move) last = t;
        else if (t - last >= FRAME_MS) {
            long long dt = t - last > 3 * FRAME_MS ? 3 * FRAME_MS : t - last;
            last = t;
            g_phase += (double)dt * g_opt.speed * 7 / 1000.0;      /* speed 5 = 35 px a second */
            frame_out(0);
        }
    }
    ent_end();
    return 0;
}
