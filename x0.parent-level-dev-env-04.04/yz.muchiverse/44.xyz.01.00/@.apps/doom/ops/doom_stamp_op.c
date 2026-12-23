/* doom_stamp_op - the Doom hangar STAMP tool: pick a stamp, place it on a cell, the level changes. One place op for the left stamp bar,
 * a keyboard driver and an agent (the way Teario works: a bank of stamps, a picked one, a cell, a place).
 *
 *   doom_stamp_op <house> list                  print the bank (id letter height class solid), one per line
 *   doom_stamp_op <house> pick <id>             write the PREFERENCE desk/stamp_pick.txt (refused: id not in stamps.pdl, exit 3), refresh the bar feed
 *   doom_stamp_op <house> place                 place the picked stamp on the XELECTOR cell of the focused editor window that shows the doom book (selector_x/y of its engine session)
 *   doom_stamp_op <house> place <x> <y> [id]    place a stamp (default: the picked one) on cell x,y (y grows SOUTH, same cells as map.txt)

 *   doom_stamp_op <house> here                  same as place with no cell (the bar's PLACE row; extra trailing arguments are ignored, the renderer appends two to every action)

 *   doom_stamp_op <house> icons                 write the 32x32 PNG thumbnail of every stamp (drawn from its rgb and letter); the bar feed names them (stamp_<i>_sprite)
 *   doom_stamp_op <house> project               regenerate map.txt, cells.txt, extrusion.pdl, the bar feed from base + ledger (idempotent)
 *   doom_stamp_op <house> feed [book]           write only the bar feed (the editor page_change hook runs it; a book other than doom writes nothing)
 *   doom_stamp_op <house> verify                replay the ledger against the base map; print `stamps=<n> ok`, exit 4 when it is forged or the base changed
 *
 * One authority per fact (NO GHOST DATA; HQ NO-GHOST-DATA standard):
 *   stamps.pdl   @.apps/doom/stamps.pdl                    CONFIG    STAMP | id | label | class | letter | height | solid | tile ; KEEP | letter | height
 *   map.base.txt <desk>/map.base.txt                       CONFIG    a byte copy of map.txt, taken once, at the FIRST place (never written again)
 *   stamps.txt   <desk>/stamps.txt                         LEDGER    BASE | <hash of map.base.txt> ; PLACE | seq | x | y | id | letter | chain hash  (append only, hash chained)
 *   map.txt      <desk>/map.txt                            PROJECTION once stamps.txt exists: base with every PLACE row applied (doom_hangar_op reads it)
 *   cells.txt, cells.marker, extrusion.pdl                 PROJECTIONS: the 2D cell grid, its reload marker (grows on a change), the glyph heights of the 3D engine
 *   stamp_pick.txt <desk>/stamp_pick.txt                   PREFERENCE the picked id; changes no outcome
 *   stamps_ui.txt <house>/@.apps/rpg-edit-hq/state/feeds/doom/stamps_ui.txt   PROJECTION the left bar's list (read by the editor through feed_sync)
 * TWO DESK COPIES (found 2026-12-23): the game (doom_hangar_op) plays on piececraft-hq/.../e1m1_hangar, but the editor renders the doom book from @.apps/doom/doom-pchq/.../e1m1_hangar
 *   (book_path_op: the app that carries the book wins). The ledger lives beside the game map; project writes map.txt, cells.txt, cells.marker, extrusion.pdl into BOTH.
 *   A place that took its cell from a window (no x y) also appends CONFIRM_SET_DESK:e1m1_hangar to that window's widget_cmds inbox so its 3D chunks are rebuilt.
 * The desk is <house>/@.apps/piececraft-hq/pieces/system/maps/doom/e1m1_hangar (the one doom_hangar_op plays on). Never hand-edit a projection: project rewrites it.
 *
 * The replay re-applies every PLACE row with the SAME validation a live place uses; a hand edit (changed cell, id, letter, order, a deleted row,
 * a changed base map) breaks the chain hash or the rules and is refused (exit 4), nothing is written.
 * A cell may be stamped only while it holds a stamp letter or a KEEP letter (an event marker glyph such as the start, H, E, A, X, K is never overwritten),
 * and never on a cell named by hangar/rules.pdl (MONSTER, DOOR, PICKUP, BARREL, LIFT, SWITCH, SECRET, EXIT) or by START.txt.
 *
 * HONEST SCOPE: a stamp is a LETTER on the map grid; the 3D engine extrudes it to a flat-topped box of `height` (extrusion.pdl). crate, step, loft are boxes.
 * ladder and torch are MARKS only: a letter with a height and a colour. There is NO climb rule, no step that changes the marine's z, no
 * jump onto a loft. `solid` in stamps.pdl is a statement for doom_hangar_op: it blocks the marine only when the letter is in hangar/rules.pdl RULE solid (verify prints a WARN).
 *
 * Exit: 0 ok; 2 usage; 3 refused by a rule (nothing written); 4 ledger / base / stamps.pdl refused; 9 IO. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <glob.h>
#include <png.h>

#define MAXST 32
#define MAXW 400
#define MAXH 400
typedef struct { char id[24], label[40], cls[12], tile[12]; char letter; int height, solid, rgb[3]; } Stamp;
static Stamp ST[MAXST]; static int nst;
static char exl[64]; static int exh[64], nex;   /* the extrusion rows (stamps and KEEP glyphs) in the order of stamps.pdl */
static char BOOK[48] = "doom", BKP[64] = "";   /* the BOOK this call works on (2026-12-23, owner: huum gets the Doom left bar): `doom_stamp_op <house> book <name> <verb> ...` selects another book with the same stamp bank; default doom = the game desk on piececraft-hq, unchanged. BKP = the "book <name> " prefix the bar actions carry (empty for doom) */
static char BMAP[1100], BCELL[1100], BMARK[1100], BEXT[1100];   /* the BOARD copy of the desk: the editor renders the doom book from @.apps/doom/doom-pchq (book_path_op), the game plays on piececraft-hq; project writes both */
static char H[900], DESK[1000], BASEP[1100], LEDP[1100], MAPP[1100], CELLP[1100], MARKP[1100], EXTP[1100], PICKP[1100], STAMPP[1000], RULEP[1000], FEEDD[1000], OPP[1000];
static char G[MAXH][MAXW + 2]; static int gw, gh;

static void trim(char *s) { char *e; while (*s == ' ') memmove(s, s + 1, strlen(s)); e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; }
static int split(char *line, char **f, int max) { int n = 0; char *p = line, *b; for (;;) { f[n++] = p; if (n >= max || !(b = strchr(p, '|'))) break; *b = 0; p = b + 1; } for (int i = 0; i < n; i++) trim(f[i]); return n; }
static uint64_t fnv(uint64_t h, const char *s, size_t n) { for (size_t i = 0; i < n; i++) { h ^= (unsigned char)s[i]; h *= 1099511628211ULL; } return h; }
static uint64_t fnv0(void) { return 1469598103934665603ULL; }
static int exists(const char *p) { struct stat sb; return stat(p, &sb) == 0; }
/* ---- stamp thumbnails (stored B,G,R,A: the bar renderer shows a PNG with red and blue swapped, seen in the 2026-12-23 photo): a 32x32 picture of each stamp drawn from its own colour (stamps.pdl `rgb`) and shape (its letter), written as PNG with libpng.
 * Same paradigm as the palette tiles of the editor bar: the feed names a PNG per row (stamp_<i>_sprite=<path>) and the template item has sprite="${stamp.sprite}". */
#define IW 32
static unsigned char IM[IW][IW][4];
static void ipx(int x, int y, int r, int g, int b) { if (x < 0 || y < 0 || x >= IW || y >= IW) return; IM[y][x][2] = (unsigned char)(r < 0 ? 0 : r > 255 ? 255 : r); IM[y][x][1] = (unsigned char)(g < 0 ? 0 : g > 255 ? 255 : g); IM[y][x][0] = (unsigned char)(b < 0 ? 0 : b > 255 ? 255 : b); IM[y][x][3] = 255; }
static void irect(int x0, int y0, int x1, int y1, int r, int g, int b) { for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) ipx(x, y, r, g, b); }
static void idraw(char letter, int r, int g, int b) {
    int dr = r * 6 / 10, dg = g * 6 / 10, db = b * 6 / 10, lr = r + (255 - r) / 3, lg = g + (255 - g) / 3, lb = b + (255 - b) / 3;
    irect(0, 0, IW - 1, IW - 1, 28, 28, 34);
    switch (letter) {
    case 'W': irect(2, 2, 29, 29, dr, dg, db); for (int row = 0; row < 5; row++) { int y = 2 + row * 6; irect(2, y + 5, 29, y + 5, 20, 20, 24); for (int x = 2 + (row & 1) * 5; x < 30; x += 10) { irect(x, y, x, y + 4, 20, 20, 24); irect(x + 1, y, x + 8, y, lr, lg, lb); } } break;
    case 'D': irect(5, 2, 26, 30, dr, dg, db); irect(8, 5, 23, 30, r, g, b); irect(12, 8, 19, 15, lr, lg, lb); irect(20, 18, 21, 20, 240, 200, 60); break;
    case 'f': irect(2, 2, 29, 29, r, g, b); for (int i = 2; i < 30; i += 9) { irect(i, 2, i, 29, dr, dg, db); irect(2, i, 29, i, dr, dg, db); } break;
    case 'c': irect(4, 4, 27, 27, r, g, b); irect(4, 4, 27, 5, lr, lg, lb); irect(4, 26, 27, 27, dr, dg, db); irect(4, 4, 5, 27, dr, dg, db); irect(26, 4, 27, 27, dr, dg, db); for (int i = 6; i < 26; i++) { ipx(i, i, dr, dg, db); ipx(i, 31 - i, dr, dg, db); } break;
    case 's': for (int k = 0; k < 4; k++) { irect(3 + k * 6, 26 - k * 6, 8 + k * 6, 29, k % 2 ? r : lr, k % 2 ? g : lg, k % 2 ? b : lb); irect(3 + k * 6, 26 - k * 6, 8 + k * 6, 26 - k * 6, 255, 255, 255); } break;
    case 'l': irect(2, 6, 29, 12, lr, lg, lb); irect(2, 13, 29, 15, dr, dg, db); irect(4, 16, 8, 29, r, g, b); irect(23, 16, 27, 29, r, g, b); break;
    case 'h': irect(8, 1, 10, 30, r, g, b); irect(21, 1, 23, 30, r, g, b); for (int y = 4; y < 30; y += 5) irect(10, y, 21, y + 1, lr, lg, lb); break;
    case 't': irect(14, 14, 17, 30, 120, 80, 40); irect(11, 12, 20, 14, 90, 90, 90); for (int y = 2; y < 13; y++) { int w = (y < 6) ? (y - 1) : (13 - y); if (w < 1) w = 1; irect(16 - w, y, 15 + w, y, y < 8 ? 255 : r, y < 8 ? 230 : g, y < 8 ? 80 : b); } break;
    default: irect(4, 4, 27, 27, r, g, b); }
}
static int ipng(const char *path) {
    char t[1200]; FILE *fp; png_structp ps; png_infop pi; snprintf(t, sizeof t, "%s.tmp", path);
    fp = fopen(t, "wb"); if (!fp) return 1;
    ps = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL); pi = ps ? png_create_info_struct(ps) : NULL;
    if (!ps || !pi || setjmp(png_jmpbuf(ps))) { fclose(fp); return 1; }
    png_init_io(ps, fp); png_set_IHDR(ps, pi, IW, IW, 8, PNG_COLOR_TYPE_RGBA, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT); png_write_info(ps, pi);
    for (int y = 0; y < IW; y++) png_write_row(ps, (png_const_bytep)IM[y]);
    png_write_end(ps, NULL); png_destroy_write_struct(&ps, &pi); if (fclose(fp)) return 1; return rename(t, path) ? 1 : 0;
}

static int load_stamps(void) {
    FILE *f = fopen(STAMPP, "r"); char l[400], *fl[10]; if (!f) { fprintf(stderr, "stamps.pdl missing: %s\n", STAMPP); return 4; }
    while (fgets(l, sizeof l, f)) {
        int n; if (l[0] == '#') continue; n = split(l, fl, 10);
        if (!strcmp(fl[0], "STAMP") && n == 9 && nst < MAXST) {
            Stamp *s = &ST[nst]; if (strlen(fl[4]) != 1) { fclose(f); return 4; }
            snprintf(s->id, sizeof s->id, "%s", fl[1]); snprintf(s->label, sizeof s->label, "%s", fl[2]); snprintf(s->cls, sizeof s->cls, "%s", fl[3]);
            s->letter = fl[4][0]; s->height = atoi(fl[5]); s->solid = !strcmp(fl[6], "yes"); snprintf(s->tile, sizeof s->tile, "%s", fl[7]); if (sscanf(fl[8], "%d,%d,%d", &s->rgb[0], &s->rgb[1], &s->rgb[2]) != 3) { fclose(f); return 4; }
            for (int i = 0; i < nst; i++) if (!strcmp(ST[i].id, s->id) || ST[i].letter == s->letter) { fclose(f); fprintf(stderr, "stamps.pdl: duplicate id or letter %s\n", s->id); return 4; }
            if (nex < 64) { exl[nex] = s->letter; exh[nex++] = s->height; }
            nst++;
        } else if (!strcmp(fl[0], "KEEP") && n == 3 && strlen(fl[1]) == 1 && nex < 64) { exl[nex] = fl[1][0]; exh[nex++] = atoi(fl[2]); }
    }
    fclose(f); return nst ? 0 : 4;
}
static Stamp *by_id(const char *id) { for (int i = 0; i < nst; i++) if (!strcmp(ST[i].id, id)) return &ST[i]; return NULL; }
static int known_letter(char c) { for (int i = 0; i < nex; i++) if (exl[i] == c) return 1; return 0; }

static int load_grid(const char *p) {
    FILE *f = fopen(p, "r"); char l[MAXW + 8]; if (!f) return 4; gw = gh = 0;
    while (fgets(l, sizeof l, f)) { size_t n = strcspn(l, "\r\n"); if (!n) continue; if (gh >= MAXH || n > MAXW) { fclose(f); return 4; } if (!gw) gw = (int)n; if ((int)n != gw) { fclose(f); return 4; } memcpy(G[gh], l, n); G[gh][n] = 0; gh++; }
    fclose(f); return gh ? 0 : 4;
}
static uint64_t file_hash(const char *p) { FILE *f = fopen(p, "rb"); char b[4096]; size_t n; uint64_t h = fnv0(); if (!f) return 0; while ((n = fread(b, 1, sizeof b, f)) > 0) h = fnv(h, b, n); fclose(f); return h; }

/* cells that carry a rule of hangar/rules.pdl or the spawn: a stamp never goes there */
static int protected_cell(int x, int y) {
    FILE *f; char l[300], *fl[10]; int sx = -1, sy = -1; char sp[1100];
    snprintf(sp, sizeof sp, "%s/START.txt", DESK); f = fopen(sp, "r");
    if (f) { while (fgets(l, sizeof l, f)) { if (!strncmp(l, "x=", 2)) sx = atoi(l + 2); else if (!strncmp(l, "y=", 2)) sy = atoi(l + 2); } fclose(f); }
    if (x == sx && y == sy) return 1;
    f = fopen(RULEP, "r"); if (!f) return 0;
    while (fgets(l, sizeof l, f)) {
        int n; if (l[0] == '#') continue; n = split(l, fl, 10);
        if (!strcmp(fl[0], "EXIT") && n >= 3 && atoi(fl[1]) == x && atoi(fl[2]) == y) { fclose(f); return 1; }
        if ((!strcmp(fl[0], "MONSTER") || !strcmp(fl[0], "DOOR") || !strcmp(fl[0], "PICKUP") || !strcmp(fl[0], "BARREL") || !strcmp(fl[0], "LIFT") || !strcmp(fl[0], "SWITCH") || !strcmp(fl[0], "SECRET")) && n >= 4 && atoi(fl[2]) == x && atoi(fl[3]) == y) { fclose(f); return 1; }
    }
    fclose(f); return 0;
}
/* the one validation, shared by a live place and the replay; returns 0 ok, 3 refused (message on stderr) */
static int check_place(int x, int y) {
    if (x < 0 || y < 0 || x >= gw || y >= gh) { fprintf(stderr, "refused: cell %d,%d is outside the %dx%d map\n", x, y, gw, gh); return 3; }
    if (!known_letter(G[y][x])) { fprintf(stderr, "refused: cell %d,%d holds the event glyph '%c', never overwritten\n", x, y, G[y][x]); return 3; }
    if (protected_cell(x, y)) { fprintf(stderr, "refused: cell %d,%d carries a hangar rule (start, monster, door, pickup, exit...)\n", x, y); return 3; }
    return 0;
}
static void chain(uint64_t prev, int seq, int x, int y, const char *id, char letter, char out[20]) {
    char b[200]; int n = snprintf(b, sizeof b, "%016llx|%d|%d|%d|%s|%c", (unsigned long long)prev, seq, x, y, id, letter); snprintf(out, 20, "%016llx", (unsigned long long)fnv(fnv0(), b, (size_t)n));
}
/* replay the ledger over the base grid in G; *n gets the PLACE row count, *last the last chain hash. 0 ok, 4 refused */
static int replay(int *n, uint64_t *last) {
    FILE *f; char l[400], *fl[10]; int seq = 0, based = 0; uint64_t prev; *n = 0; *last = 0;
    if (load_grid(exists(BASEP) ? BASEP : MAPP)) return 4;
    f = fopen(LEDP, "r"); if (!f) return 0;
    if (!exists(BASEP)) { fclose(f); fprintf(stderr, "ledger without map.base.txt\n"); return 4; }
    prev = file_hash(BASEP);
    while (fgets(l, sizeof l, f)) {
        int nf; if (l[0] == '#') continue; nf = split(l, fl, 10);
        if (!strcmp(fl[0], "BASE") && nf == 2 && !based && seq == 0) { char h[20]; snprintf(h, sizeof h, "%016llx", (unsigned long long)prev); if (strcmp(h, fl[1])) { fprintf(stderr, "ledger refused: the base map changed\n"); fclose(f); return 4; } based = 1; continue; }
        if (!strcmp(fl[0], "PLACE") && nf == 7 && based && strlen(fl[5]) == 1) {
            Stamp *s = by_id(fl[4]); int x = atoi(fl[2]), y = atoi(fl[3]); char h[20]; unsigned long long hv;
            if (atoi(fl[1]) != seq + 1 || !s || s->letter != fl[5][0]) { fprintf(stderr, "ledger refused at row %d\n", seq + 1); fclose(f); return 4; }
            if (check_place(x, y)) { fprintf(stderr, "ledger refused at row %d: not a legal place\n", seq + 1); fclose(f); return 4; }
            chain(prev, seq + 1, x, y, s->id, s->letter, h);
            if (strcmp(h, fl[6])) { fprintf(stderr, "ledger refused at row %d: chain hash\n", seq + 1); fclose(f); return 4; }
            G[y][x] = s->letter; seq++; sscanf(h, "%llx", &hv); prev = hv; continue;
        }
        fprintf(stderr, "ledger refused: unknown row\n"); fclose(f); return 4;
    }
    fclose(f); if (!based) { fprintf(stderr, "ledger refused: no BASE row\n"); return 4; }
    *n = seq; *last = prev; return 0;
}

static int put_if_changed(const char *p, const char *buf, size_t n) {   /* temp + rename, only when the bytes differ; returns 1 when written, 0 same, -1 error */
    FILE *f = fopen(p, "rb"); if (f) { char *o = malloc(n + 2); size_t m = o ? fread(o, 1, n + 1, f) : 0; fclose(f); if (o && m == n && !memcmp(o, buf, n)) { free(o); return 0; } free(o); }
    { char t[1200]; snprintf(t, sizeof t, "%s.tmp", p); f = fopen(t, "wb"); if (!f) return -1; fwrite(buf, 1, n, f); if (fclose(f)) return -1; return rename(t, p) ? -1 : 1; }
}
static int write_icons(int force) {   /* <house>/@.apps/doom/icons/stamps/stamp_<id>.png, one per stamp; PROJECTIONS of stamps.pdl, rewritten byte for byte */
    char d[1100], p[1200]; snprintf(d, sizeof d, "%s/@.apps/doom/icons", H); mkdir(d, 0755); snprintf(d, sizeof d, "%s/@.apps/doom/icons/stamps", H); mkdir(d, 0755);
    for (int i = 0; i < nst; i++) { snprintf(p, sizeof p, "%s/stamp_%s.png", d, ST[i].id); if (!force && exists(p)) continue; idraw(ST[i].letter, ST[i].rgb[0], ST[i].rgb[1], ST[i].rgb[2]); if (ipng(p)) return 9; }
    return 0;
}
static void pick_read(char *out, size_t cap) { FILE *f = fopen(PICKP, "r"); out[0] = 0; if (f) { if (fgets(out, (int)cap, f)) out[strcspn(out, "\r\n")] = 0; fclose(f); } if (!by_id(out)) snprintf(out, cap, "%s", nst ? ST[0].id : ""); }
static void write_feed(void) {
    char p[1200], cur[24], *b = NULL; size_t bl = 0; FILE *f; char rs[1000]; struct stat sb;
    snprintf(rs, sizeof rs, "%s/@.apps/rpg-edit-hq/state", H); if (stat(rs, &sb)) return;
    snprintf(p, sizeof p, "%s/feeds", rs); mkdir(p, 0755); mkdir(FEEDD, 0755);
    snprintf(p, sizeof p, "%s/stamps_ui.txt", FEEDD); pick_read(cur, sizeof cur); write_icons(0);
    f = open_memstream(&b, &bl); if (!f) return;
    fprintf(f, "stamp_on=1\nstamp_search=\nn_stamp=%d\n", nst + 1);
    for (int i = 0; i < nst; i++) {
        int on = !strcmp(ST[i].id, cur);
        fprintf(f, "stamp_%d_sprite=%s/@.apps/doom/icons/stamps/stamp_%s.png\n", i, H, ST[i].id);
        fprintf(f, "stamp_%d_label=%s%s [%c h%d]\nstamp_%d_cls=%s\nstamp_%d_act='%s' '%s' %spick %s\n", i, on ? "> " : "", ST[i].label, ST[i].letter, ST[i].height, i, on ? "stamp-picked" : "", i, OPP, H, BKP, ST[i].id);
    }
    fprintf(f, "stamp_%d_label=PLACE at the xelector\nstamp_%d_cls=\nstamp_%d_act='%s' '%s' %shere\n", nst, nst, nst, OPP, H, BKP);
    fclose(f); put_if_changed(p, b, bl); free(b);
}
static int board_dir_ok(void) { char d[1100]; struct stat sb; snprintf(d, sizeof d, "%s", BMAP); { char *s = strrchr(d, '/'); if (s) *s = 0; } return stat(d, &sb) == 0; }
static int project(void) {
    int n; uint64_t last; char *b = NULL; size_t bl = 0; FILE *f; int r;
    if ((r = replay(&n, &last))) return r;
    f = open_memstream(&b, &bl); if (!f) return 9;
    for (int y = 0; y < gh; y++) fprintf(f, "%s\n", G[y]);
    fclose(f); if (n > 0 && put_if_changed(MAPP, b, bl) < 0) { free(b); return 9; }
    if (n > 0 && board_dir_ok() && put_if_changed(BMAP, b, bl) < 0) { free(b); return 9; }
    free(b); b = NULL; bl = 0;
    f = open_memstream(&b, &bl); if (!f) return 9;
    fprintf(f, "width=%d\nheight=%d\ntile_px=32\natlas_cols=16\natlas_tiles=16\ncells\n", gw, gh);
    for (int y = 0; y < gh; y++) {
        for (int x = 0; x < gw; x++) {
            const char *t = "8,0"; for (int i = 0; i < nst; i++) if (ST[i].letter == G[y][x]) t = ST[i].tile;
            fprintf(f, "%s%s", x ? " " : "", t);
        }
        fputc('\n', f);
    }
    fclose(f); r = put_if_changed(CELLP, b, bl);
    if (r < 0) { free(b); return 9; }
    if (r == 1) { FILE *m = fopen(MARKP, "a"); if (m) { fputc('x', m); fclose(m); } }   /* the reload marker grows by one byte per changed grid */
    if (board_dir_ok()) { int r2 = put_if_changed(BCELL, b, bl); if (r2 == 1) { FILE *m = fopen(BMARK, "a"); if (m) { fputc('x', m); fclose(m); } } }
    free(b); b = NULL; bl = 0;
    f = open_memstream(&b, &bl); if (!f) return 9;
    fprintf(f, "SECTION      | KEY                | VALUE\n");
    for (int i = 0; i < nex; i++) fprintf(f, "EXTRUDE      | %-18c | %d\n", exl[i], exh[i]);
    fclose(f); r = put_if_changed(EXTP, b, bl);
    if (r >= 0 && board_dir_ok() && put_if_changed(BEXT, b, bl) < 0) r = -1;
    free(b);
    if (r < 0) return 9;
    write_feed(); return 0;
}
static int warn_solid(void) {   /* a stamp declared solid whose letter is not in RULE solid does not block the marine; say so */
    FILE *f = fopen(RULEP, "r"); char l[300], *fl[6], sol[64] = ""; int w = 0;
    if (f) { while (fgets(l, sizeof l, f)) { if (l[0] == '#') continue; if (split(l, fl, 6) >= 3 && !strcmp(fl[0], "RULE") && !strcmp(fl[1], "solid")) snprintf(sol, sizeof sol, "%s", fl[2]); } fclose(f); }
    for (int i = 0; i < nst; i++) if (ST[i].solid && !strchr(sol, ST[i].letter)) { printf("WARN %s (%c) is declared solid but hangar/rules.pdl RULE solid is '%s': the marine walks through it\n", ST[i].id, ST[i].letter, sol); w++; }
    return w;
}
static void paths(void) {
    if (!strcmp(BOOK, "doom")) snprintf(DESK, sizeof DESK, "%s/@.apps/piececraft-hq/pieces/system/maps/doom/e1m1_hangar", H);
    else snprintf(DESK, sizeof DESK, "%s/@.apps/%s/%s-pchq/pieces/system/maps/%s/e1m1_hangar", H, BOOK, BOOK, BOOK);   /* another book: its own desk, no separate game copy (the board copy below is the same folder) */
    snprintf(BASEP, sizeof BASEP, "%s/map.base.txt", DESK); snprintf(LEDP, sizeof LEDP, "%s/stamps.txt", DESK); snprintf(MAPP, sizeof MAPP, "%s/map.txt", DESK);
    snprintf(CELLP, sizeof CELLP, "%s/cells.txt", DESK); snprintf(MARKP, sizeof MARKP, "%s/cells.marker", DESK); snprintf(EXTP, sizeof EXTP, "%s/extrusion.pdl", DESK);
    snprintf(PICKP, sizeof PICKP, "%s/stamp_pick.txt", DESK); snprintf(STAMPP, sizeof STAMPP, "%s/@.apps/doom/stamps.pdl", H); snprintf(RULEP, sizeof RULEP, "%s/@.apps/doom/hangar/rules.pdl", H);
    snprintf(FEEDD, sizeof FEEDD, "%s/@.apps/rpg-edit-hq/state/feeds/%s", H, BOOK);
    { char bd[1100]; snprintf(bd, sizeof bd, "%s/@.apps/%s/%s-pchq/pieces/system/maps/%s/e1m1_hangar", H, BOOK, BOOK, BOOK);
      snprintf(BMAP, sizeof BMAP, "%s/map.txt", bd); snprintf(BCELL, sizeof BCELL, "%s/cells.txt", bd); snprintf(BMARK, sizeof BMARK, "%s/cells.marker", bd); snprintf(BEXT, sizeof BEXT, "%s/extrusion.pdl", bd); }
    { ssize_t k = readlink("/proc/self/exe", OPP, sizeof OPP - 1); if (k > 0) OPP[k] = 0; else snprintf(OPP, sizeof OPP, "%s/@.apps/doom/ops/+x/doom_stamp_op.+x", H); }
}
/* the xelector of the editor window that holds the Doom book: a window of the house (#.desktop/livedesk_hq_windows_<pid>.txt, title "rpg-edit-hq board") whose
 * PCHQ_PKG world is map_id=doom; the focused one wins (a click on the bar focuses its window), else the only one. Its engine session (board/state/ui.txt bv_session)
 * holds selector_x / selector_y in pieces/system/bv_state.txt: the cell the board cursor stands on. DOOM_STAMP_SEL names a bv_state file instead (harness, agent). */
static int read_sel(const char *p, int *x, int *y) {
    char l[100]; FILE *f = fopen(p, "r"); int gx = -1, gy = -1; if (!f) return 3;
    while (fgets(l, sizeof l, f)) { if (!strncmp(l, "selector_x=", 11)) gx = atoi(l + 11); else if (!strncmp(l, "selector_y=", 11)) gy = atoi(l + 11); }
    fclose(f); if (gx < 0 || gy < 0) return 3; *x = gx; *y = gy; return 0;
}
static char SELPKG[1100];   /* the PCHQ_PKG of the window the xelector was read from (its widget_cmds inbox gets the desk reload) */
static int window_sel(int *x, int *y, char *why, size_t wn) {
    glob_t g; char pat[1100], best[1200] = "", bestpkg[1100] = ""; int nfocus = 0, ncand = 0; size_t i;
    snprintf(pat, sizeof pat, "%s/#.desktop/livedesk_hq_windows_*.txt", H);
    if (glob(pat, 0, NULL, &g)) { snprintf(why, wn, "no editor window is listed in %s/#.desktop", H); return 3; }
    for (i = 0; i < g.gl_pathc; i++) {
        FILE *f = fopen(g.gl_pathv[i], "r"); char l[600];
        while (f && fgets(l, sizeof l, f)) {
            char *p = strstr(l, "|pid="), env[8192] = "", pkg[1100] = "", board[1200], ui[1300], bs[1500], sess[1100] = "", w[1300], wl[200]; int pid, focused = strstr(l, "|focused=1") != NULL; FILE *e, *u, *wf;
            if (!strstr(l, "title=rpg-edit-hq board") || !p) continue;
            pid = atoi(p + 5);
            if (pid <= 0) continue;
            snprintf(w, sizeof w, "/proc/%d/environ", pid);
            e = fopen(w, "r");
            if (!e) continue;
            { size_t n = fread(env, 1, sizeof env - 2, e); fclose(e); env[n] = 0; env[n + 1] = 0; }
            for (char *q = env; *q; q += strlen(q) + 1) if (!strncmp(q, "PCHQ_PKG=", 9)) snprintf(pkg, sizeof pkg, "%s", q + 9);
            if (!pkg[0]) continue;
            snprintf(w, sizeof w, "%s/pieces/world_01/state.txt", pkg); wf = fopen(w, "r"); if (!wf) continue; { int doom = 0; while (fgets(wl, sizeof wl, wf)) if (!strncmp(wl, "map_id=", 7) && !strncmp(wl + 7, BOOK, strlen(BOOK)) && (wl[7 + strlen(BOOK)] == '\n' || !wl[7 + strlen(BOOK)])) doom = 1; fclose(wf); if (!doom) continue; }
            { char own[1100]; snprintf(own, sizeof own, "%s/@.apps/rpg-edit-hq/rpg-edit-hq-pchq", H); if (!strcmp(pkg, own)) snprintf(board, sizeof board, "%s/@.apps/rpg-edit-hq/board", H); else snprintf(board, sizeof board, "%s/board", pkg); }
            snprintf(ui, sizeof ui, "%s/state/ui.txt", board); u = fopen(ui, "r"); if (!u) continue;
            while (fgets(wl, sizeof wl, u)) {
                if (!strncmp(wl, "bv_session=", 11)) { snprintf(sess, sizeof sess, "%s", wl + 11); sess[strcspn(sess, "\r\n")] = 0; }
            }
            fclose(u);
            if (!sess[0]) continue;
            snprintf(bs, sizeof bs, "%s/pieces/system/bv_state.txt", sess);
            ncand++;
            if (focused) { nfocus++; snprintf(best, sizeof best, "%s", bs); snprintf(bestpkg, sizeof bestpkg, "%s", pkg); } else if (!nfocus) { snprintf(best, sizeof best, "%s", bs); snprintf(bestpkg, sizeof bestpkg, "%s", pkg); }
        }
        if (f) fclose(f);
    }
    globfree(&g);
    if (ncand == 0) { snprintf(why, wn, "no editor window shows the doom book"); return 3; }
    if (ncand > 1 && nfocus != 1) { snprintf(why, wn, "%d editor windows show doom and none is the focused one: click in the window you mean, or pass x y", ncand); return 3; }
    if (read_sel(best, x, y)) { snprintf(why, wn, "no selector_x/selector_y in %s", best); return 3; }
    snprintf(SELPKG, sizeof SELPKG, "%s", bestpkg);
    return 0;
}
static int xelector(int *x, int *y) {
    const char *e = getenv("DOOM_STAMP_SEL"); char why[400] = "";
    if (e && *e) { if (read_sel(e, x, y)) { fprintf(stderr, "no selector_x/selector_y in %s\n", e); return 3; } return 0; }
    if (window_sel(x, y, why, sizeof why)) { fprintf(stderr, "%s\n", why); return 3; }
    return 0;
}
#define USAGE "usage: doom_stamp_op <house> [book <name>] list|pick <id>|place [x y [id]]|here|icons|project|feed [book]|verify\n"
int main(int argc, char **argv) {
    int r, n; uint64_t last;
    if (argc < 3) { fputs(USAGE, stderr); return 2; }
    snprintf(H, sizeof H, "%s", argv[1]); if (argc >= 5 && !strcmp(argv[2], "book")) {   /* `book <name> <verb> ...`: the name is a folder name only (no path), then the verb and its arguments shift down by two */
        const char *b = argv[3]; size_t bn = strlen(b); if (bn == 0 || bn >= sizeof BOOK) return 2; for (size_t i = 0; i < bn; i++) if (!((b[i] >= 'a' && b[i] <= 'z') || (b[i] >= 'A' && b[i] <= 'Z') || (b[i] >= '0' && b[i] <= '9') || b[i] == '_' || b[i] == '-')) return 2;
        snprintf(BOOK, sizeof BOOK, "%s", b); if (strcmp(BOOK, "doom")) snprintf(BKP, sizeof BKP, "book %s ", BOOK);
        for (int i = 2; i + 2 < argc; i++) argv[i] = argv[i + 2];
        argc -= 2;
    }
    paths();
    if ((r = load_stamps())) return r;
    if (!strcmp(argv[2], "list") && argc == 3) { for (int i = 0; i < nst; i++) printf("%s %c %d %s %s\n", ST[i].id, ST[i].letter, ST[i].height, ST[i].cls, ST[i].solid ? "solid" : "-"); return 0; }
    if (!strcmp(argv[2], "icons") && argc == 3) { r = write_icons(1); if (!r) printf("icons %d\n", nst); return r; }
    if (!strcmp(argv[2], "feed") && (argc == 3 || argc == 4)) { if (argc == 4 && strcmp(argv[3], BOOK)) return 0; write_feed(); return 0; }
    if (!strcmp(argv[2], "pick") && argc >= 4) {   /* argc >= 4: the khtpm renderer appends two arguments (package dir, house) to every bar action */
        FILE *f; if (!by_id(argv[3])) { fprintf(stderr, "refused: '%s' is not in stamps.pdl\n", argv[3]); return 3; }
        f = fopen(PICKP, "w"); if (!f) return 9; fprintf(f, "%s\n", argv[3]); fclose(f); write_feed(); printf("picked %s\n", argv[3]); return 0;
    }
    if (!strcmp(argv[2], "verify") && argc == 3) { if ((r = replay(&n, &last))) return r; printf("stamps=%d ok\n", n); warn_solid(); return 0; }
    if (!strcmp(argv[2], "project") && argc == 3) { if ((r = project())) return r; printf("projected\n"); return 0; }
    if ((!strcmp(argv[2], "here") || !strcmp(argv[2], "place")) && (argc == 3 || (argc == 5 && strcmp(argv[2], "here")) || (argc == 6 && strcmp(argv[2], "here")) || !strcmp(argv[2], "here"))) {
        int x, y; char id[24]; Stamp *s; FILE *f; char h[20]; uint64_t prev; char row[300];
        if (!strcmp(argv[2], "here") || argc == 3) { if ((r = xelector(&x, &y))) return r; } else { x = atoi(argv[3]); y = atoi(argv[4]); }
        if (argc == 6 && strcmp(argv[2], "here")) snprintf(id, sizeof id, "%s", argv[5]); else pick_read(id, sizeof id);
        if (!(s = by_id(id))) { fprintf(stderr, "refused: '%s' is not in stamps.pdl\n", id); return 3; }
        if (!exists(LEDP) && !exists(BASEP)) {   /* the first place: keep the hand-made map as the base, once (only after the cell passed) */
            if (load_grid(MAPP)) return 4;
            if ((r = check_place(x, y))) return r;
            { FILE *a = fopen(MAPP, "rb"), *b; char buf[4096]; size_t k; if (!a) return 4;
              b = fopen(BASEP, "wb"); if (!b) { fclose(a); return 9; } while ((k = fread(buf, 1, sizeof buf, a)) > 0) fwrite(buf, 1, k, b); fclose(a); if (fclose(b)) return 9; }
        }
        if ((r = replay(&n, &last))) return r;
        if ((r = check_place(x, y))) return r;
        if (!exists(LEDP)) { f = fopen(LEDP, "w"); if (!f) return 9; fprintf(f, "BASE | %016llx\n", (unsigned long long)file_hash(BASEP)); fclose(f); prev = file_hash(BASEP); }
        else prev = n ? last : file_hash(BASEP);
        chain(prev, n + 1, x, y, s->id, s->letter, h);
        snprintf(row, sizeof row, "PLACE | %d | %d | %d | %s | %c | %s\n", n + 1, x, y, s->id, s->letter, h);
        f = fopen(LEDP, "a"); if (!f) return 9; fputs(row, f); if (fclose(f)) return 9;
        if ((r = project())) return r;
        if (SELPKG[0]) {   /* the window the cell came from re-reads the desk (the same CONFIRM_SET_DESK line a page change writes), or its 3D chunks keep the old boxes */
            char ib[1300]; FILE *ibf; snprintf(ib, sizeof ib, "%s/pieces/system/widget_cmds/inbox.txt", SELPKG);
            ibf = fopen(ib, "a"); if (ibf) { fputs("CONFIRM_SET_DESK:e1m1_hangar\n", ibf); fclose(ibf); }
            /* the desk rebuild resets possessed_id to none and the cursor level to 0 (pc_generate_chunk, measured on debil 2026-12-23): re-take the page's POSSESS token and stand on the floor through the SAME hook code the page change uses (owner: the camera must stay on the ledger marine). Only for a real window (its xelector piece exists); the hook forks and returns at once. */
            { char xs[1300]; snprintf(xs, sizeof xs, "%s/pieces/xelector_01/state.txt", SELPKG);
              if (access(xs, F_OK) == 0) { char hk[1100]; snprintf(hk, sizeof hk, "%s/@.apps/earth-moth/ops/+x/page_camera_hook_op.+x", H);
                if (access(hk, X_OK) == 0) { pid_t hp = fork(); if (hp == 0) { setenv("PCHQ_PKG", SELPKG, 1); execl(hk, hk, H, BOOK, "e1m1_hangar", "--possess-only", "--wait", "10", (char *)NULL); _exit(127); } if (hp > 0) { int hs = 0; waitpid(hp, &hs, 0); } } } }
        }
        printf("placed %s '%c' at %d,%d (row %d)\n", s->id, s->letter, x, y, n + 1); return 0;
    }
    fputs(USAGE, stderr); return 2;
}
