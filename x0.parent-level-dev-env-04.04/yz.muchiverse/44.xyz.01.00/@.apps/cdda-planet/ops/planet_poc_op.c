/* planet_poc_op - the proof-of-concept mechanics of cdda-planet and df-planet (2026-12-21, owner: "just make the game, prove the concept").
 * ONE op, two books. Every rule here is a function of (RULE rows in <book>/rules.pdl, the append-only ledger <book>/state/ledger.txt): no state file, no constant.
 * The game page (globe/cells.txt, map.txt, cells.rgba, cells.marker) is a PROJECTION of the ledger, written by `render` and safe to delete.
 *
 *   planet_poc_op <house> <cdda|df> <verb> [args]      (verbs: status audit tile render | cdda: spawn move <n|e|s|w> | df: dig <x> <y> | dig next)
 *   planet_poc_op <verb>                                (page mode, called by an event page: the house is found by climbing from the cwd to the folder that holds xyzfs;
 *                                                        the book is the verb's: move_* = cdda, dig_next = df; run `render` after the action)
 * Ledger row: n|VERB|a|b|chk   chk = FNV-1a 32 of (previous chk as 8 hex + "n|VERB|a|b"), so a hand-edited row is refused (exit 5).
 * cdda process (named, the real one): WALKING IN COLD AIR = metabolic heat of the step minus convective heat loss to the wind. Body temperature in milli-degrees C:
 *   T += walk_heat - loss, loss = loss_shelter if a tree stands on one of the 4 sides of the cell entered (a windbreak), else loss_open. GAME CONVENTION: one step is a fixed
 *   number of seconds; real wind chill also depends on speed and clothing. A tree or rock cell blocks the step (BUMP row, no heat change).
 * df process (named, the real one): EXCAVATION = removing rock mass by pick work. A dig order on a rock cell removes the rock (column drops from rock_h above the ground to
 *   pit_depth below it, floor becomes soil) and yields stone_per_dig stone (mass conserved: the stone count only grows with a dug cell). GAME CONVENTION: one order = one dwarf-turn.
 * Exit: 0 ok, 2 usage/rules, 3 refused action (no row written), 4 asset error, 5 ledger tampered, 6 stray file in state/. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <unistd.h>
#include <limits.h>
#include <dirent.h>
#include <sys/stat.h>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "../../../&.widgits/_shared-lib/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../../../&.widgits/_shared-lib/stb_image_write.h"

#define MAXP 64
static char HOUSE[PATH_MAX], BOOK[16], B[PATH_MAX], G[PATH_MAX], ASSETS[PATH_MAX];
static char rn[64][32]; static long rv[64]; static int nr;
static char tn[16][16]; static int ts[16]; static int nt; static double th[8];

static int split(char *s, char **f, int max) { int n = 0; char *p = s; while (n < max) { f[n++] = p; char *q = strchr(p, '|'); if (!q) break; *q = 0; p = q + 1; }
    for (int i = 0; i < n; i++) { char *a = f[i]; while (*a == ' ' || *a == '\t') a++; f[i] = a; size_t l = strlen(a); while (l && (a[l-1] == ' ' || a[l-1] == '\t' || a[l-1] == '\n' || a[l-1] == '\r')) a[--l] = 0; } return n; }
static long rule(const char *name) { for (int i = 0; i < nr; i++) if (!strcmp(rn[i], name)) return rv[i]; fprintf(stderr, "planet_poc_op: no RULE row '%s' in %s/rules.pdl\n", name, B); exit(2); }
static void load_rules(void) { char p[PATH_MAX], ln[512]; snprintf(p, sizeof p, "%s/rules.pdl", B); FILE *f = fopen(p, "r"); if (!f) { fprintf(stderr, "planet_poc_op: no %s\n", p); exit(2); }
    while (fgets(ln, sizeof ln, f)) { char *fl[4]; if (ln[0] == '#') continue; int n = split(ln, fl, 4); if (n >= 3 && !strcmp(fl[0], "RULE") && nr < 64) { snprintf(rn[nr], 32, "%s", fl[1]); rv[nr++] = atol(fl[2]); } } fclose(f); }
static uint32_t fnv(uint32_t h, const char *s) { for (; *s; s++) { h ^= (unsigned char)*s; h *= 16777619u; } return h; }

/* ---- terrain: a pure function of the seed (a RULE row) and the cell: 0 open, 1 tree, 2 rock ---- */
static int PW, PH;
static int terr(int x, int y) { if (x < 0 || y < 0 || x >= PW || y >= PH) return 2;
    if (!strcmp(BOOK, "cdda") && x == rule("start_x") && y == rule("start_y")) return 0;
    uint32_t h = (uint32_t)rule("seed") * 73856093u ^ (uint32_t)x * 19349663u ^ (uint32_t)y * 83492791u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    int v = (int)(h % 100); if (v < rule("rock_pct")) return 2; if (v < rule("rock_pct") + rule("tree_pct")) return 1; return 0; }

/* ---- replay: the whole game state derived from the ledger ---- */
typedef struct { int spawned, x, y, steps, bumps; long temp; int dug[64 * 64], ndug, nrows; long stone; uint32_t chk; } Sim;
static char LEDGER[PATH_MAX];
static int sheltered(int x, int y) { return terr(x-1,y)==1 || terr(x+1,y)==1 || terr(x,y-1)==1 || terr(x,y+1)==1; }
static int dir_of(const char *d, int *dx, int *dy) { *dx = *dy = 0; if (!strcmp(d,"n")) *dy = -1; else if (!strcmp(d,"s")) *dy = 1; else if (!strcmp(d,"e")) *dx = 1; else if (!strcmp(d,"w")) *dx = -1; else return -1; return 0; }
static int step_ok(int x, int y) { return x >= 0 && y >= 0 && x < PW && y < PH && terr(x, y) == 0; }
static void bad(int n, const char *why) { fprintf(stderr, "LEDGER TAMPERED row %d: %s\n", n, why); exit(5); }
static void replay(Sim *s) { memset(s, 0, sizeof *s); s->chk = 2166136261u; s->temp = !strcmp(BOOK, "cdda") ? rule("temp_start_mC") : 0; FILE *f = fopen(LEDGER, "r"); if (!f) return; char ln[256];
    while (fgets(ln, sizeof ln, f)) { size_t l = strlen(ln); while (l && (ln[l-1] == '\n' || ln[l-1] == '\r')) ln[--l] = 0; if (!l) continue;
        char *bar = strrchr(ln, '|'); if (!bar) bad(s->nrows + 1, "no checksum"); char cs[16]; snprintf(cs, sizeof cs, "%s", bar + 1); *bar = 0;
        char pre[16]; snprintf(pre, sizeof pre, "%08x", s->chk); uint32_t c = fnv(fnv(2166136261u, pre), ln); char want[16]; snprintf(want, sizeof want, "%08x", c);
        s->nrows++; if (strcmp(cs, want)) bad(s->nrows, "checksum differs"); s->chk = c;
        char cp[256]; snprintf(cp, sizeof cp, "%s", ln); char *fl[6]; int n = split(cp, fl, 6); if (n < 2 || atoi(fl[0]) != s->nrows) bad(s->nrows, "sequence");
        if (!strcmp(fl[1], "SPAWN") && n >= 4) { s->spawned = 1; s->x = atoi(fl[2]); s->y = atoi(fl[3]); }
        else if (!strcmp(fl[1], "MOVE") && n >= 3) { int dx, dy; if (dir_of(fl[2], &dx, &dy) || !s->spawned || !step_ok(s->x + dx, s->y + dy)) bad(s->nrows, "illegal move");
            s->x += dx; s->y += dy; s->steps++; s->temp += rule("walk_heat_mC") - (sheltered(s->x, s->y) ? rule("loss_shelter_mC") : rule("loss_open_mC")); }
        else if (!strcmp(fl[1], "BUMP") && n >= 3) { int dx, dy; if (dir_of(fl[2], &dx, &dy) || !s->spawned || step_ok(s->x + dx, s->y + dy)) bad(s->nrows, "illegal bump"); s->bumps++; }
        else if (!strcmp(fl[1], "DIG") && n >= 4) { int x = atoi(fl[2]), y = atoi(fl[3]); if (x < 0 || y < 0 || x >= PW || y >= PH || terr(x, y) != 2 || s->dug[y * 64 + x]) bad(s->nrows, "illegal dig");
            s->dug[y * 64 + x] = 1; s->ndug++; s->stone += rule("stone_per_dig"); }
        else bad(s->nrows, "unknown verb"); }
    fclose(f); }
static void append(Sim *s, const char *payload_rest) { char row[256], pre[16]; snprintf(row, sizeof row, "%d|%s", s->nrows + 1, payload_rest); snprintf(pre, sizeof pre, "%08x", s->chk);
    uint32_t c = fnv(fnv(2166136261u, pre), row); char dir[PATH_MAX]; snprintf(dir, sizeof dir, "%s/state", B); mkdir(dir, 0755);
    FILE *f = fopen(LEDGER, "a"); if (!f) { perror("ledger"); exit(2); } fprintf(f, "%s|%08x\n", row, c); fclose(f); }

/* ---- projection: tile atlas + the patch of the globe page ---- */
static void load_tiles(void) { char p[PATH_MAX], ln[512]; snprintf(p, sizeof p, "%s/tiles.pdl", B); FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(ln, sizeof ln, f)) { char *fl[12]; if (ln[0] == '#') continue; int n = split(ln, fl, 12); if (n >= 11 && !strcmp(fl[0], "TILE") && nt < 16) { snprintf(tn[nt], 16, "%s", fl[2]); ts[nt++] = atoi(fl[1]); int sl = atoi(fl[1]); if (sl >= 0 && sl < 8) th[sl] = atof(fl[10]); } } fclose(f); }
static int slot(const char *name) { for (int i = 0; i < nt; i++) if (!strcmp(tn[i], name)) return ts[i]; fprintf(stderr, "planet_poc_op: no TILE named '%s'\n", name); exit(2); }
#define TP 16
#define ACOLS 8
#define NSLOT 8
static double pure[8][4];
static unsigned char atlas[ACOLS * TP * (NSLOT / ACOLS) * TP * 4];
static void build_atlas(void) { char p[PATH_MAX], ln[512]; memset(atlas, 0, sizeof atlas); memset(pure, 0, sizeof pure); snprintf(p, sizeof p, "%s/tiles.pdl", B); FILE *f = fopen(p, "r"); if (!f) { fprintf(stderr, "no %s\n", p); exit(4); }
    int aw = ACOLS * TP;
    while (fgets(ln, sizeof ln, f)) { char *fl[12]; if (ln[0] == '#') continue; int n = split(ln, fl, 12); if (n < 11 || strcmp(fl[0], "TILE")) continue;
        int sl = atoi(fl[1]); if (sl < 0 || sl >= NSLOT) continue; char path[PATH_MAX]; snprintf(path, sizeof path, "%s/%s", ASSETS, fl[3]); int w, h, c; int dummy = !strcmp(fl[3], "-"); unsigned char *px = dummy ? calloc(4, 1) : stbi_load(path, &w, &h, &c, 4); if (dummy) { w = h = 1; }
        if (!px) { fprintf(stderr, "planet_poc_op: cannot read tile %s\n", path); exit(4); }
        int sx = atoi(fl[4]), sy = atoi(fl[5]), sw = atoi(fl[6]), sh = atoi(fl[7]); if (sw <= 0) { sx = 0; sy = 0; sw = w; sh = h; } if (sx + sw > w || sy + sh > h) { fprintf(stderr, "tile crop outside %s\n", path); exit(4); }
        unsigned tint = 0xffffff; if (strcmp(fl[8], "-")) tint = (unsigned)strtoul(fl[8], 0, 16); int bgs = -1; unsigned bgc = 0; int bgset = 0; if (fl[9][0] == 's') bgs = atoi(fl[9] + 1); else if (strcmp(fl[9], "-")) { bgc = (unsigned)strtoul(fl[9], 0, 16); bgset = 1; }
        int ox = (sl % ACOLS) * TP, oy = (sl / ACOLS) * TP;
        for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) { int x0 = sx + x * sw / TP, x1 = sx + (x + 1) * sw / TP, y0 = sy + y * sh / TP, y1 = sy + (y + 1) * sh / TP; if (x1 <= x0) x1 = x0 + 1; if (y1 <= y0) y1 = y0 + 1;
            double r = 0, g = 0, b = 0, a = 0; int cnt = 0; for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) { unsigned char *q = px + ((size_t)yy * w + xx) * 4; double al = q[3] / 255.0; r += q[0] * al; g += q[1] * al; b += q[2] * al; a += al; cnt++; }
            double al = a / cnt; double R = a > 0 ? r / a : 0, Gc = a > 0 ? g / a : 0, Bc = a > 0 ? b / a : 0; R = R * ((tint >> 16) & 255) / 255; Gc = Gc * ((tint >> 8) & 255) / 255; Bc = Bc * (tint & 255) / 255; if (al > 0.5) { pure[sl][0] += R; pure[sl][1] += Gc; pure[sl][2] += Bc; pure[sl][3] += 1; }
            double br = 0, bg = 0, bb = 0, ba = 0; if (bgset) { br = (bgc >> 16) & 255; bg = (bgc >> 8) & 255; bb = bgc & 255; ba = 1; } else if (bgs >= 0) { unsigned char *q = atlas + (((size_t)((bgs / ACOLS) * TP + y)) * aw + (bgs % ACOLS) * TP + x) * 4; br = q[0]; bg = q[1]; bb = q[2]; ba = q[3] / 255.0; }
            double oa = al + ba * (1 - al); unsigned char *o = atlas + (((size_t)(oy + y)) * aw + ox + x) * 4;
            if (oa > 0) { o[0] = (unsigned char)((R * al + br * ba * (1 - al)) / oa); o[1] = (unsigned char)((Gc * al + bg * ba * (1 - al)) / oa); o[2] = (unsigned char)((Bc * al + bb * ba * (1 - al)) / oa); } o[3] = (unsigned char)(oa * 255); }
        if (dummy && bgset) { pure[sl][0] = (double)((bgc >> 16) & 255) * 1; pure[sl][1] = (double)((bgc >> 8) & 255); pure[sl][2] = (double)(bgc & 255); pure[sl][3] = 1; }
        stbi_image_free(px); } fclose(f); }
static int write_file(const char *name, const char *data, size_t n) { char p[PATH_MAX], t[PATH_MAX]; snprintf(p, sizeof p, "%s/%s", G, name); snprintf(t, sizeof t, "%s.tmp", p); FILE *f = fopen(t, "w"); if (!f) return -1; fwrite(data, 1, n, f); fclose(f); return rename(t, p); }
static char *slurp(const char *name, size_t *n) { char p[PATH_MAX]; snprintf(p, sizeof p, "%s/%s", G, name); FILE *f = fopen(p, "r"); if (!f) return NULL; fseek(f, 0, SEEK_END); long l = ftell(f); rewind(f); char *b = malloc((size_t)l + 1); *n = fread(b, 1, (size_t)l, f); b[*n] = 0; fclose(f); return b; }

/* The globe layer draws a BIOME height field: the first cells.txt token of a cell is its tile 0..7; the engine takes colour and height per tile from the header rows gpal_<n>=r,g,b,h
 * (bv_raymarch.frag u_gpal), and 2D takes the picture from the atlas slot n. So a tile here is one atlas slot + one gpal row, both made from the same CDDA / DF picture. */
static int tile_of(int x, int y, Sim *s) {
    if (!strcmp(BOOK, "cdda") && s->spawned && s->x == x && s->y == y) return slot("mover");
    int t = terr(x, y); if (t == 1) return slot("tree"); if (t == 2) return (s->dug[y * 64 + x]) ? slot("pit") : slot("rock"); return slot("open"); }
/* STANDING THINGS (2026-12-21, owner: fix 3D): the globe layer is a height field, so trees, rocks and the survivor are written as upright BOX shapes in the page's geom3d.txt (a PROJECTION of the ledger, rewritten by `render`, safe to delete). One ANCHOR per GEO_CH x GEO_CH chunk of the patch (the engine lifts a group onto the ball under its anchor and tilts it to the surface: one anchor for the whole 24-cell patch would float its edges, a ball of radius 92 drops about 2.3 cells over 12 cells), scale 1 (rows are plain globe cell coordinates), anchor altitude = the open tile height 1.2 / 2.9 cells. At most 48 anchors per page (bvg_anc). Box = GEO | BOX | name | z0 | z1 | yaw | top | side | cx | cy | hx | hy | #rrggbb (cx,cy a cell, the loader adds 0.5). */
#define GEO_CH 6
static int box_row(char *o, size_t cap, const char *nm, int gx, int gy, double ox, double oy, double z0, double z1, double h, const char *rgb) { return snprintf(o, cap, "GEO | BOX | %s_%d_%d | %.3f | %.3f | 0 | %s | %s | %.3f | %.3f | %.3f | %.3f | %s\n", nm, gx, gy, z0, z1, rgb, rgb, gx + ox, gy + oy, h, h, rgb); }
static void write_geom(Sim *s) {
    int px0 = (int)rule("patch_x"), py0 = (int)rule("patch_y"); size_t cap = 400000; char *o = malloc(cap); size_t n = 0; int nbox = 0, nanc = 0;
    n += (size_t)snprintf(o + n, cap - n, "# planet_poc_op render (generated from the ledger; do not edit): upright trees, rocks and the survivor, one ANCHOR per %dx%d chunk\n", GEO_CH, GEO_CH);
    for (int cy0 = 0; cy0 < PH; cy0 += GEO_CH) for (int cx0 = 0; cx0 < PW; cx0 += GEO_CH) {
        char *buf = malloc(60000); size_t b = 0; int cnt = 0;
        for (int y = cy0; y < cy0 + GEO_CH && y < PH; y++) for (int x = cx0; x < cx0 + GEO_CH && x < PW; x++) {
            int gx = px0 + x, gy = py0 + y, t = terr(x, y);
            if (!strcmp(BOOK, "cdda") && s->spawned && s->x == x && s->y == y) {      /* the survivor: legs, torso, head (a box figure about 1.3 cells tall) */
                b += (size_t)box_row(buf + b, 60000 - b, "man_legs", gx, gy, 0, 0, 0.0, 0.5, 0.10, "#3a3a6a"); b += (size_t)box_row(buf + b, 60000 - b, "man_torso", gx, gy, 0, 0, 0.5, 1.0, 0.17, "#ff7020"); b += (size_t)box_row(buf + b, 60000 - b, "man_head", gx, gy, 0, 0, 1.0, 1.3, 0.11, "#e0b090"); cnt += 3; continue; }
            if (t == 1) { b += (size_t)box_row(buf + b, 60000 - b, "trunk", gx, gy, 0, 0, 0.0, 0.5, 0.08, "#6b4a2b"); b += (size_t)box_row(buf + b, 60000 - b, "crown", gx, gy, 0, 0, 0.5, 1.5, 0.33, "#2f7a2a"); cnt += 2; }
            else if (t == 2 && !s->dug[y * 64 + x]) { b += (size_t)box_row(buf + b, 60000 - b, "rock", gx, gy, 0, 0, 0.0, 1.0, 0.44, "#808488"); cnt++; } }
        if (cnt && nanc < 48) { int ax = px0 + cx0 + GEO_CH / 2, ay = py0 + cy0 + GEO_CH / 2; n += (size_t)snprintf(o + n, cap - n, "ANCHOR | %d | %d | 1.0 | %d.5 | %d.5 | 0.41\n", ax, ay, ax, ay); if (n + b < cap) { memcpy(o + n, buf, b); n += b; } nanc++; nbox += cnt; }
        free(buf); }
    write_file("geom3d.txt", o, n); free(o);
    char p[PATH_MAX]; snprintf(p, sizeof p, "%s/geom3d.marker", G); FILE *mk = fopen(p, "a"); if (mk) { fputc('1', mk); fclose(mk); }
    printf("GEOM anchors=%d boxes=%d\n", nanc, nbox); }
static void render(void) { Sim s; replay(&s); build_atlas();
    write_file("cells.rgba", (const char *)atlas, sizeof atlas);
    char p[PATH_MAX]; snprintf(p, sizeof p, "%s/cells.png", G); stbi_write_png(p, ACOLS * TP, TP, 4, atlas, ACOLS * TP * 4);
    size_t n; char *ct = slurp("cells.txt", &n); if (!ct) { fprintf(stderr, "no globe cells.txt\n"); exit(4); }
    char *cells = strstr(ct, "\ncells\n"); if (!cells) { fprintf(stderr, "bad cells.txt\n"); exit(4); } cells += 7;
    int W = 200, H = 200; char *rows[200]; int nrow = 0; for (char *q = cells; *q && nrow < H;) { rows[nrow++] = q; char *e = strchr(q, '\n'); if (!e) break; *e = 0; q = e + 1; }
    size_t cap = n + 200000; char *out = malloc(cap); size_t o = 0;
    o += (size_t)snprintf(out, cap, "width=200\nheight=200\ntile_px=16\natlas_cols=8\natlas_tiles=8\nevent_lift=1\nglobe=1\n");
    for (int t = 0; t < 8; t++) { double r = pure[t][0], g = pure[t][1], b = pure[t][2]; int cnt = pure[t][3] > 0 ? (int)pure[t][3] : 0;
        double gain = rule("gpal_gain_pct") / 100.0; if (cnt) o += (size_t)snprintf(out + o, cap - o, "gpal_%d=%.3f,%.3f,%.3f,%.2f\n", t, fmin(1.0, gain * r / cnt / 255), fmin(1.0, gain * g / cnt / 255), fmin(1.0, gain * b / cnt / 255), th[t]); }
    o += (size_t)snprintf(out + o, cap - o, "cells\n");
    int px0 = (int)rule("patch_x"), py0 = (int)rule("patch_y");
    for (int y = 0; y < nrow; y++) { char *tok[200]; char rowc[4096]; snprintf(rowc, sizeof rowc, "%s", rows[y]); int nt2 = 0; for (char *t = strtok(rowc, " "); t && nt2 < W; t = strtok(NULL, " ")) tok[nt2++] = t;
        for (int x = 0; x < nt2; x++) { if (x) out[o++] = ' '; int lx = x - px0, ly = y - py0; char *rest = strchr(tok[x], ','); if (!rest) rest = ",6,84";
            if (lx >= 0 && ly >= 0 && lx < PW && ly < PH) { int dp = 90; const char *c2 = strchr(rest + 1, ','); if (c2) dp = atoi(c2 + 1); o += (size_t)snprintf(out + o, cap - o, "%d,0,%d", tile_of(lx, ly, &s), dp); }   /* wall slot 0: the 2D slice draws the surface tile, not the rock under it */ else o += (size_t)snprintf(out + o, cap - o, "%s", tok[x]); }
        out[o++] = '\n'; }
    write_file("cells.txt", out, o); free(out); free(ct);
    { size_t mn; char *mt = slurp("map.txt", &mn);   /* the 2D look: map.txt glyphs say how high a cell stands, and 2D draws ONE z-slice (floor_z + 1): the patch is flattened to glyph '.' (extrusion 1) so the slice shows every patch tile, on the CDDA / DF pictures (2026-12-21, owner: fix 2D) */
      if (mt) { char *ln = mt; for (int y = 0; y < H && ln && *ln; y++) { char *e = strchr(ln, '\n'); if (y >= py0 && y < py0 + PH) for (int x = px0; x < px0 + PW && ln + x < (e ? e : ln + strlen(ln)); x++) ln[x] = '.'; ln = e ? e + 1 : NULL; } write_file("map.txt", mt, mn); free(mt); } }
    snprintf(p, sizeof p, "%s/cells.marker", G); FILE *mk = fopen(p, "a"); if (mk) { fputc('1', mk); fclose(mk); }
    write_geom(&s);
    printf("RENDER ok rows=%d dug=%d\n", s.nrows, s.ndug); }

static int find_house(void) { char d[PATH_MAX]; if (!getcwd(d, sizeof d)) return -1; for (;;) { char t[PATH_MAX]; snprintf(t, sizeof t, "%s/xyzfs", d); struct stat st; if (!stat(t, &st)) { snprintf(HOUSE, sizeof HOUSE, "%s", d); return 0; } char *sl = strrchr(d, '/'); if (!sl || sl == d) return -1; *sl = 0; } }
static void paths(void) { snprintf(B, sizeof B, "%s/@.apps/%s-planet", HOUSE, BOOK); snprintf(G, sizeof G, "%s/%s-planet-pchq/pieces/system/maps/%s-planet/globe", B, BOOK, BOOK); snprintf(LEDGER, sizeof LEDGER, "%s/state/ledger.txt", B);
    const char *a = getenv("PLANET_ASSETS"); if (a) snprintf(ASSETS, sizeof ASSETS, "%s", a); else snprintf(ASSETS, sizeof ASSETS, "%s/../../../#.NNEST_ASSETS", HOUSE);
    load_rules(); PW = (int)rule("patch_w"); PH = (int)rule("patch_h"); if (PW > 64 || PH > 64) { fprintf(stderr, "patch too big\n"); exit(2); } load_tiles(); }
static int do_verb(const char *v, const char *a1, const char *a2) { Sim s; replay(&s);
    if (!strcmp(v, "status")) { if (!strcmp(BOOK, "cdda")) printf("STATE pos=%d,%d temp_mC=%ld steps=%d bumps=%d hypothermia=%d rows=%d\n", s.x, s.y, s.temp, s.steps, s.bumps, s.temp < rule("hypothermia_mC"), s.nrows);
        else printf("STATE dug=%d stone=%ld rows=%d\n", s.ndug, s.stone, s.nrows); return 0; }
    /* hud (2026-12-23, owner: hp and food style numbers on screen while possessing; cdda maybe): the survivor's numbers as key=value lines in <book>/play/hud_stats.txt, a PROJECTION derived from the ledger by the replay (safe to delete, rewritten each time). `hud_op page` reads it (SOURCE row of hud.pdl). cdda only: df has no HUD (it gets its own sidebar controls). body_c is the body temperature in whole degrees C (rounded from milli-degrees), hypothermia 1 below the RULE hypothermia_mC. */
    if (!strcmp(v, "hud")) { if (strcmp(BOOK, "cdda")) { fprintf(stderr, "planet_poc_op: hud is cdda only\n"); return 2; } char d[PATH_MAX], p[PATH_MAX], t[PATH_MAX + 8]; snprintf(d, sizeof d, "%s/play", B); mkdir(d, 0755); snprintf(p, sizeof p, "%s/hud_stats.txt", d); snprintf(t, sizeof t, "%s.tmp", p); FILE *hf = fopen(t, "w"); if (!hf) return 4;
        fprintf(hf, "body_c=%ld\nhypothermia=%d\nsteps=%d\n", (s.temp + 500) / 1000, s.temp < rule("hypothermia_mC") ? 1 : 0, s.steps); fclose(hf); rename(t, p); return 0; }
    if (!strcmp(v, "tile")) { int x = atoi(a1 ? a1 : "0"), y = atoi(a2 ? a2 : "0"); int t = terr(x, y); printf("TILE %d,%d %s%s\n", x, y, t == 0 ? "open" : t == 1 ? "tree" : "rock", (t == 2 && s.dug[y * 64 + x]) ? " dug" : ""); return 0; }
    if (!strcmp(v, "audit")) { char d[PATH_MAX]; snprintf(d, sizeof d, "%s/state", B); DIR *dr = opendir(d); int bad_n = 0; if (dr) { struct dirent *e; while ((e = readdir(dr))) { if (e->d_name[0] == '.' || !strcmp(e->d_name, "ledger.txt")) continue; printf("STRAY state/%s\n", e->d_name); bad_n++; } closedir(dr); }
        printf("AUDIT strays=%d rows=%d\n", bad_n, s.nrows); return bad_n ? 6 : 0; }
    if (!strcmp(v, "render")) { render(); return 0; }
    if (!strcmp(BOOK, "cdda") && !strcmp(v, "spawn")) { if (s.spawned) { printf("REFUSED already spawned\n"); return 3; } char r[64]; snprintf(r, sizeof r, "SPAWN|%ld|%ld", rule("start_x"), rule("start_y")); append(&s, r); printf("SPAWN ok\n"); return 0; }
    if (!strcmp(BOOK, "cdda") && !strcmp(v, "move")) { int dx, dy; if (!a1 || dir_of(a1, &dx, &dy)) { printf("REFUSED direction\n"); return 3; } if (!s.spawned) { printf("REFUSED not spawned\n"); return 3; } char r[64];
        if (step_ok(s.x + dx, s.y + dy)) { snprintf(r, sizeof r, "MOVE|%s", a1); append(&s, r); replay(&s); printf("MOVE ok pos=%d,%d temp_mC=%ld\n", s.x, s.y, s.temp); } else { snprintf(r, sizeof r, "BUMP|%s", a1); append(&s, r); printf("BUMP %s blocked\n", a1); } return 0; }
    if (!strcmp(BOOK, "df") && !strcmp(v, "dig")) { int x, y; if (a1 && !strcmp(a1, "next")) { int found = 0; x = y = 0; for (int yy = (int)rule("desig_y"); yy < (int)rule("desig_y") + (int)rule("desig_h") && !found; yy++) for (int xx = (int)rule("desig_x"); xx < (int)rule("desig_x") + (int)rule("desig_w"); xx++) if (terr(xx, yy) == 2 && !s.dug[yy * 64 + xx]) { x = xx; y = yy; found = 1; break; }
            if (!found) { printf("REFUSED no undug rock in the dig designation\n"); return 3; } } else { x = atoi(a1 ? a1 : "-1"); y = atoi(a2 ? a2 : "-1"); }
        if (x < 0 || y < 0 || x >= PW || y >= PH || terr(x, y) != 2 || s.dug[y * 64 + x]) { printf("REFUSED not a rock cell (or already dug) at %d,%d\n", x, y); return 3; }
        char r[64]; snprintf(r, sizeof r, "DIG|%d|%d|-%ld", x, y, rule("pit_depth")); append(&s, r); replay(&s); printf("DIG ok %d,%d dug=%d stone=%ld\n", x, y, s.ndug, s.stone); return 0; }
    fprintf(stderr, "planet_poc_op: unknown verb '%s' for book %s\n", v, BOOK); return 2; }

int main(int argc, char **argv) {
    if (argc == 2) {      /* page mode: the verb names the book */
        const char *v = argv[1]; if (find_house()) { fprintf(stderr, "no house (xyzfs) above the cwd\n"); return 2; }
        const char *dv; if (!strcmp(v, "move_n")) { snprintf(BOOK, 16, "cdda"); dv = "n"; } else if (!strcmp(v, "move_e")) { snprintf(BOOK, 16, "cdda"); dv = "e"; } else if (!strcmp(v, "move_s")) { snprintf(BOOK, 16, "cdda"); dv = "s"; } else if (!strcmp(v, "move_w")) { snprintf(BOOK, 16, "cdda"); dv = "w"; }
        else if (!strcmp(v, "dig_next")) { snprintf(BOOK, 16, "df"); dv = "next"; } else if (!strcmp(v, "spawn")) { snprintf(BOOK, 16, "cdda"); dv = NULL; } else { fprintf(stderr, "unknown page verb\n"); return 2; }
        paths(); int rc = do_verb(dv ? (BOOK[0] == 'c' ? "move" : "dig") : "spawn", dv, NULL); if (rc == 0) do_verb("render", NULL, NULL); return rc; }
    if (argc < 4 || (strcmp(argv[2], "cdda") && strcmp(argv[2], "df"))) { fprintf(stderr, "usage: planet_poc_op <house> <cdda|df> <verb> [args]  |  planet_poc_op <page verb>\n"); return 2; }
    snprintf(HOUSE, sizeof HOUSE, "%s", argv[1]); snprintf(BOOK, sizeof BOOK, "%s", argv[2]); paths(); return do_verb(argv[3], argc > 4 ? argv[4] : NULL, argc > 5 ? argv[5] : NULL); }
