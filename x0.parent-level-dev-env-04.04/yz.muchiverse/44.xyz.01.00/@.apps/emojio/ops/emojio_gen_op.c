/* emojio_gen_op - the layout and tile files of an Emojio city page (2026-12-28, plan 16.game/EMOJIO-LIVE-CITY-PLAN-..., D299). Pure and deterministic: the same seed gives the same bytes.
 *   emojio_gen_op <book_dir> <page> <seed>
 * Writes into <book_dir>/emojio-pchq/pieces/system/maps/emojio/<page>/ : layout.txt (THE authority: R road, D door, # grass, a lowercase letter = a building of that kind, see kinds.pdl), and the projections map.txt (same bytes), cells.txt (tile slot per cell), cells.marker, skin.txt, extrusion.pdl, sprites2d.txt. cells.rgba (the tile atlas) is data copied beside it by hand, never written here.
 * The city is 65 by 49 cells: roads on every 8th column and row, 48 blocks of 7 by 7, four buildings per block at (+2,+2) (+6,+2) (+2,+6) (+6,+6) with a door cell between the building and its road. The first KINDS buildings hold one of each kind, then the kinds are drawn by weight from a hash of (seed, spot).
 * Exit 0 ok, 2 usage or a bad kinds.pdl, 6 cannot write. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/emojio_gen_op.+x ops/emojio_gen_op.c */
#define _GNU_SOURCE
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#define W 65
#define H 49
#define PB 1200
#define MK 16
static char L[H][W + 1]; static int slot_of[256], weight_of[256]; static char letters[MK]; static int nk, totw;
static uint64_t mix(uint64_t x) { x += 0x9e3779b97f4a7c15ULL; x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL; x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL; return x ^ (x >> 31); }
static int load_kinds(const char *p) {
    FILE *f = fopen(p, "r"); if (!f) return 0; char ln[256];
    while (fgets(ln, sizeof ln, f)) { if (strncmp(ln, "KIND | ", 7)) continue; char c, nm[40]; int sl, w; if (sscanf(ln, "KIND | %c | %39s | %d | %d", &c, nm, &sl, &w) != 4 || !islower((unsigned char)c) || nk >= MK || w < 1 || sl < 1 || sl > 47) { fclose(f); return 0; } letters[nk++] = c; slot_of[(unsigned char)c] = sl; weight_of[(unsigned char)c] = w; totw += w; }
    fclose(f); return nk > 0;
}
static int mkdirs(const char *p) { char t[PB]; snprintf(t, sizeof t, "%s", p); for (char *s = t + 1; *s; s++) if (*s == '/') { *s = 0; mkdir(t, 0755); *s = '/'; } return mkdir(t, 0755) == 0 || access(t, W_OK) == 0; }
static int put(const char *dir, const char *name, const char *text) { char p[PB + 64]; snprintf(p, sizeof p, "%s/%s", dir, name); FILE *f = fopen(p, "w"); if (!f) return 0; fputs(text, f); return fclose(f) == 0; }
int main(int argc, char **argv) {
    if (argc != 4) { fputs("usage: emojio_gen_op <book_dir> <page> <seed>\n", stderr); return 2; }
    for (const char *c = argv[2]; *c; c++) if (!isalnum((unsigned char)*c) && *c != '_' && *c != '-') { fputs("emojio_gen_op: a page id is letters, digits, _ and - only\n", stderr); return 2; }
    char *e; long seed = strtol(argv[3], &e, 10); if (*e || seed < 0) { fputs("emojio_gen_op: the seed is a non-negative integer\n", stderr); return 2; }
    char kp[PB]; snprintf(kp, sizeof kp, "%s/kinds.pdl", argv[1]); if (!load_kinds(kp)) { fputs("emojio_gen_op: kinds.pdl is missing or has a bad KIND row\n", stderr); return 2; }
    for (int y = 0; y < H; y++) { for (int x = 0; x < W; x++) L[y][x] = (x % 8 == 0 || y % 8 == 0) ? 'R' : '#'; L[y][W] = 0; }
    int spot = 0;
    for (int j = 0; j < 6; j++) for (int i = 0; i < 8; i++) { int bx = i * 8, by = j * 8;
        for (int s = 0; s < 4; s++, spot++) { int dx = (s & 1) ? 6 : 2, dy = (s & 2) ? 6 : 2; char k;
            if (spot < nk) k = letters[(spot * 5 + 3) % nk];
            else { long r = (long)(mix((uint64_t)seed * 1000003ULL + (uint64_t)spot) % (uint64_t)totw); k = letters[0]; for (int q = 0; q < nk; q++) { r -= weight_of[(unsigned char)letters[q]]; if (r < 0) { k = letters[q]; break; } } }
            L[by + dy][bx + dx] = k; L[(s & 2) ? by + dy + 1 : by + dy - 1][bx + dx] = 'D'; } }
    char dir[PB]; snprintf(dir, sizeof dir, "%s/emojio-pchq/pieces/system/maps/emojio/%s", argv[1], argv[2]); if (!mkdirs(dir)) { fputs("emojio_gen_op: cannot create the page folder\n", stderr); return 6; }
    static char lay[H * (W + 1) + 1], cells[H * W * 8 + 256]; size_t n = 0, m = 0; for (int y = 0; y < H; y++) n += (size_t)snprintf(lay + n, sizeof lay - n, "%s\n", L[y]);
    m += (size_t)snprintf(cells + m, sizeof cells - m, "width=%d\nheight=%d\ntile_px=24\natlas_cols=16\natlas_tiles=43\nrock_slot=36\ncells\n", W, H);
    for (int y = 0; y < H; y++) { for (int x = 0; x < W; x++) { char c = L[y][x]; int sl = 1, cl = 1; if (c == 'R') sl = 8; else if (c == 'D') sl = 34; else if (islower((unsigned char)c)) { sl = slot_of[(unsigned char)c]; cl = 2; } m += (size_t)snprintf(cells + m, sizeof cells - m, "%d,0,%d%c", sl, cl, x + 1 < W ? ' ' : '\n'); } }
    char ex[512]; snprintf(ex, sizeof ex, "SECTION      | KEY                | VALUE\n----------------------------------------------------------------------\nMETA         | map_id             | emojio\nMETA         | desk_id            | %s\nMETA         | note               | the Emojio live city, generated by emojio_gen_op (layout.txt is the authority)\n", argv[2]);
    if (!put(dir, "layout.txt", lay) || !put(dir, "map.txt", lay) || !put(dir, "cells.txt", cells) || !put(dir, "cells.marker", "1") || !put(dir, "skin.txt", "rmmv\n") || !put(dir, "extrusion.pdl", ex) || !put(dir, "sprites2d.txt", "marker: draw this desk events.txt rows as sprites in the flat 2D view (bv_render_2d.c p2d_event_sprite). Each row names its own character sheet.\n")) { fputs("emojio_gen_op: cannot write a page file\n", stderr); return 6; }
    printf("PAGE %s %dx%d spots=%d\n", argv[2], W, H, spot); return 0;
}
