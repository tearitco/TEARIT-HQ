/* room_op (2026-12-13): build one small PAGE (a "desk") of a book from rows.
 *   room_op build <rooms.pdl> <page> <desk_dir>
 * DATA rooms.pdl (" | " separated, '#' comments):
 *   ROOM | page | width | depth | floor glyph   (width and depth 1..512 since 2026-12-14; it was 40, then 96, then 256)
 *   CELL | page | x | y | kind | label | verb | arg   (kind: hotspot, spawn, wall)
 * WRITE into <desk_dir> (overwriting): map.txt, cells.txt (header copied from
 *   the template cells.txt, with width= and height= replaced), voxedit.txt,
 *   hotspots.txt.  Other files in <desk_dir> are left untouched.
 * Exit: 0 ok, 2 usage or bad row, 4 file error.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/room_op.+x ops/room_op.c */
#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXC 4096
#define MAXH 128
#define HLINE 512
enum { K_NONE, K_HOTSPOT, K_SPAWN, K_WALL };
static const char *page;
static int width, depth, glyph, have_room;
#define MAXRD 512   /* the room size cap (width and depth); the grid below must match it */
static int grid[MAXRD][MAXRD];
static int spawn_x, spawn_y, have_spawn, nhot;
static struct { int x, y, kind; char label[128], verb[128], arg[128]; } cell[MAXC];
static int ncell;
static char hdr[MAXH][HLINE];
static int nhdr;
static void badrow(const char *m) { fprintf(stderr, "room_op: %s\n", m); exit(2); }
static void fileerr(const char *m) { fprintf(stderr, "room_op: %s\n", m); exit(4); }
static void trim(char *s) {
    size_t n = strlen(s);
    while (n && (s[n-1] == ' ' || s[n-1] == '\t' || s[n-1] == '\n' || s[n-1] == '\r')) s[--n] = 0;
    char *b = s; while (*b == ' ' || *b == '\t') b++;
    if (b != s) memmove(s, b, strlen(b) + 1);
}
static int split(char *ln, char **g, int maxg) {
    int k = 0; char *c = ln;
    while (k < maxg) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; }
    for (int i = 0; i < k; i++) trim(g[i]);
    return k;
}
static int parse_int(const char *s, int *out) {
    char *e = NULL; long v;
    if (!s || !*s) return 0;
    v = strtol(s, &e, 10);
    if (e == s || *e || v < INT_MIN || v > INT_MAX) return 0;
    *out = (int)v; return 1;
}
static void load_rooms(const char *path) {
    FILE *f = fopen(path, "r"); if (!f) fileerr("cannot read rooms.pdl");
    char ln[2048];
    while (fgets(ln, sizeof ln, f)) {
        char *g[8]; int k = split(ln, g, 8);
        if (!g[0][0] || g[0][0] == '#') continue;
        if (!strcmp(g[0], "ROOM")) {
            if (k < 2 || strcmp(g[1], page)) continue;
            if (have_room) badrow("duplicate ROOM row");
            if (k < 5) badrow("bad ROOM row");
            int w, d;
            if (!parse_int(g[2], &w) || !parse_int(g[3], &d)) badrow("bad ROOM row");
            if (w <= 0 || d <= 0 || w > MAXRD || d > MAXRD) badrow("bad room size");
            if (strlen(g[4]) != 1 || !isdigit((unsigned char)g[4][0])) badrow("bad floor glyph");
            width = w; depth = d; glyph = g[4][0] - '0'; have_room = 1;
        } else if (!strcmp(g[0], "CELL")) {
            if (k < 2 || strcmp(g[1], page)) continue;
            if (k < 5) badrow("bad CELL row");
            int x, y, kind;
            if (!parse_int(g[2], &x) || !parse_int(g[3], &y)) badrow("bad CELL row");
            if (!strcmp(g[4], "hotspot")) kind = K_HOTSPOT;
            else if (!strcmp(g[4], "spawn")) kind = K_SPAWN;
            else if (!strcmp(g[4], "wall")) kind = K_WALL;
            else badrow("unknown CELL kind");
            if (ncell >= MAXC) badrow("too many CELL rows");
            cell[ncell].x = x; cell[ncell].y = y; cell[ncell].kind = kind;
            snprintf(cell[ncell].label, sizeof cell[ncell].label, "%s", k > 5 ? g[5] : "-");
            snprintf(cell[ncell].verb, sizeof cell[ncell].verb, "%s", k > 6 ? g[6] : "-");
            snprintf(cell[ncell].arg, sizeof cell[ncell].arg, "%s", k > 7 ? g[7] : "-");
            ncell++;
        }
    }
    if (ferror(f)) fileerr("cannot read rooms.pdl");
    fclose(f);
}
static void validate(void) {
    char msg[128];
    if (!have_room) badrow("no ROOM row for page");
    for (int i = 0; i < ncell; i++) {
        int x = cell[i].x, y = cell[i].y;
        if (x < 0 || x >= width || y < 0 || y >= depth) badrow("CELL outside room");
        if (grid[y][x] != K_NONE) { snprintf(msg, sizeof msg, "duplicate CELL at %d,%d", x, y); badrow(msg); }
        grid[y][x] = cell[i].kind;
        if (cell[i].kind == K_SPAWN && !have_spawn) { spawn_x = x; spawn_y = y; have_spawn = 1; }
        if (cell[i].kind == K_HOTSPOT) nhot++;
        if (cell[i].kind == K_WALL && glyph > 8) badrow("wall cell at max floor glyph");
    }
    if (!have_spawn) badrow("no spawn row");
}
static void path_join(char *out, size_t n, const char *dir, const char *name) {
    if (snprintf(out, n, "%s/%s", dir, name) >= (int)n) fileerr("path too long");
}
static int read_header(const char *path) {
    FILE *f = fopen(path, "r"); if (!f) return 0;
    char ln[HLINE]; int found = 0; nhdr = 0;
    while (fgets(ln, sizeof ln, f)) {
        ln[strcspn(ln, "\r\n")] = 0;
        char t[HLINE]; snprintf(t, sizeof t, "%s", ln); trim(t);
        if (nhdr >= MAXH) fileerr("cells.txt header too long");
        snprintf(hdr[nhdr++], HLINE, "%s", ln);
        if (!strcmp(t, "cells")) { found = 1; break; }
    }
    if (ferror(f)) fileerr("cannot read cells.txt");
    fclose(f);
    if (!found) fileerr("no cells header in cells.txt");
    return 1;
}
static void load_header(const char *desk, const char *rooms) {
    char p[4096];
    path_join(p, sizeof p, desk, "cells.txt");
    if (read_header(p)) return;
    if (read_header("cells.txt")) return;
    const char *slash = strrchr(rooms, '/');
    if (slash && snprintf(p, sizeof p, "%.*s/cells.txt", (int)(slash - rooms), rooms) < (int)sizeof p
            && read_header(p)) return;
    fileerr("cannot read cells.txt");
}
static FILE *open_out(const char *desk, const char *name) {
    char p[4096], msg[600];
    path_join(p, sizeof p, desk, name);
    FILE *f = fopen(p, "w");
    if (!f) { snprintf(msg, sizeof msg, "cannot write %s", name); fileerr(msg); }
    return f;
}
static void close_out(FILE *f, const char *name) {
    int bad = ferror(f);
    if (fclose(f) == EOF) bad = 1;
    if (bad) fileerr(name);
}
static int cell_glyph(int x, int y) { return grid[y][x] == K_WALL ? glyph + 1 : glyph; }
static void write_map(const char *desk) {
    FILE *f = open_out(desk, "map.txt");
    for (int y = 0; y < depth; y++) {
        for (int x = 0; x < width; x++) fputc('0' + cell_glyph(x, y), f);
        fputc('\n', f);
    }
    close_out(f, "cannot write map.txt");
}
static void write_cells(const char *desk) {
    FILE *f = open_out(desk, "cells.txt");
    for (int i = 0; i < nhdr; i++) {
        if (!strncmp(hdr[i], "width=", 6)) fprintf(f, "width=%d\n", width);
        else if (!strncmp(hdr[i], "height=", 7)) fprintf(f, "height=%d\n", depth);
        else fprintf(f, "%s\n", hdr[i]);
    }
    for (int y = 0; y < depth; y++) {
        for (int x = 0; x < width; x++) {
            if (x) fputc(' ', f);
            if (grid[y][x] == K_HOTSPOT) fprintf(f, "19,18,%d", cell_glyph(x, y));
            else fprintf(f, "1,2,%d", cell_glyph(x, y));
        }
        fputc('\n', f);
    }
    close_out(f, "cannot write cells.txt");
}
static void write_voxedit(const char *desk) {
    FILE *f = open_out(desk, "voxedit.txt");
    for (int i = 0; i < ncell; i++) if (cell[i].kind == K_HOTSPOT) {
        fprintf(f, "%d %d %d 18\n", cell[i].x, cell[i].y, glyph);
        fprintf(f, "%d %d %d 18\n", cell[i].x, cell[i].y, glyph + 1);
    }
    close_out(f, "cannot write voxedit.txt");
}
static void write_hotspots(const char *desk) {
    FILE *f = open_out(desk, "hotspots.txt");
    for (int i = 0; i < ncell; i++) if (cell[i].kind == K_HOTSPOT)
        fprintf(f, "%d\t%d\t%s\t%s\t%s\n", cell[i].x, cell[i].y,
                cell[i].label, cell[i].verb, cell[i].arg);
    fprintf(f, "spawn %d %d\n", spawn_x, spawn_y);
    close_out(f, "cannot write hotspots.txt");
}
int main(int argc, char **argv) {
    if (argc != 5 || strcmp(argv[1], "build") || !argv[2][0] || !argv[3][0] || !argv[4][0]) {
        fprintf(stderr, "usage: room_op build <rooms.pdl> <page> <desk_dir>\n");
        return 2;
    }
    page = argv[3];
    load_rooms(argv[2]);
    validate();
    load_header(argv[4], argv[2]);
    write_map(argv[4]);
    write_cells(argv[4]);
    write_voxedit(argv[4]);
    write_hotspots(argv[4]);
    printf("room=%s w=%d d=%d hotspots=%d\n", page, width, depth, nhot);
    return 0;
}
