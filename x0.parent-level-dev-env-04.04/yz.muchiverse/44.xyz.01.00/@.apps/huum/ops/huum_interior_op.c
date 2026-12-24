/* huum_interior_op - builds the huum INTERIOR page (a furnished house) from DATA (2026-12-23, owner: "build the interior page from grok's file").
 *
 *   huum_interior_op <maps dir> check     validate the data, print the counts, write nothing           (<maps dir> = .../huum-pchq/pieces/system/maps/huum)
 *   huum_interior_op <maps dir> ascii     print the map letters (what map.txt will hold), write nothing
 *   huum_interior_op <maps dir> build     check, then write the PROJECTIONS of the desk <maps dir>/interior/: map.txt cells.txt cells.marker extrusion.pdl START.txt spawns.pdl
*                                         plus the rules file <maps dir>/interior.rules.pdl, and fill in what is missing from the template desk e1m1_hangar (atlas, rig files, camera, mesh, bar, parallax; never overwrites a file that exists)
 *
 * INPUTS (CONFIG, read only):  @.apps/huum/interior/huum-interior.pdl   ROOM | id | kind | x | y | w | h | floor     DOOR | a | b | x | y | width | h
 *                                                                       ITEM | id | kind | room | x | y | w | h | height_m | yaw | r | g | b     SPAWN | id | room | x | y
 *                              @.apps/huum/interior/style.pdl           LETTER | letter | wall | door | floor:<material> | item:<kind>   | floor_tile | wall_tile | solid   and  WALL_LEVELS
 * 1 cell = 1 metre (a human is 1.8 tall). A room is its whole rectangle; a room that is not a corridor gets a wall ring on its edge cells, and a DOOR row cuts that ring
 * (width cells from x along y). Everything outside the rooms is wall. An item fills its footprint with the kind's letter; its height (metres) becomes whole levels
 * (round half away from zero, at least 1 level: the engine extrudes whole levels); a negative height (the pool, -1.5) is a SUNK surface (-2).
 * VALIDATION (build refuses, exit 3, and writes nothing, when any fails): every room and item inside the grid, rooms do not overlap, items inside their room, items do not overlap
 * or sit on a door, every kind has a letter, every item of a kind has the same height, every door cell sits on a wall ring cell with the OTHER room on its far side,
 * every spawn is a free cell, and a FLOOD FILL from the first spawn through non-solid cells reaches every room and every spawn.
 * The letters a human may NOT walk on are printed as `solid=<letters>` (the rules file of this page takes them). NO state: every output is a PROJECTION; delete and rebuild gives the same bytes.
 * Exit 0 ok, 2 usage, 3 data refused, 9 write failure. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/stat.h>
#include "../../../&.widgits/_shared-lib/terrain_relief.c"      /* the ROLLING-LAND block (Perlin noise + a mountain under the house): island.pdl RELIEF / WATER / LAND rows, 2026-12-23 */
#include "../../../&.widgits/_shared-lib/decor_place.c"      /* dp_run(): decor placed by rule into geom3d rows (2026-12-24, case decor_place) */
#include "../../../&.widgits/_shared-lib/body_models.c"      /* bm_*: the species bodies as data, shared with the 3D engine (2026-12-24) */

#define MAXR 64
#define MAXI 256
#define MAXD 64
#define MAXS 32
#define MAXL 64
#define GW 256
#define GH 256

typedef struct { char id[24], kind[24]; int x, y, w, h; char mat[16]; } Room;
typedef struct { char id[32], kind[24], room[24]; int x, y, w, h; double height; } Item;
typedef struct { char a[24], b[24]; int x, y, w; } Door;
typedef struct { char id[16], room[24]; int x, y; } Spawn;
typedef struct { char letter; char what[48]; int ft, wt, solid; } Letter;

static Room R[MAXR]; static int nr;
static Item I[MAXI]; static int ni;
static Door D[MAXD]; static int nd;
static Spawn S[MAXS]; static int ns;
static Letter L[MAXL]; static int nl;
static int wall_levels = 3, exit_x = -1, exit_y = -1;
static char house_dir[1100], sol_all[128];
static char grid[GH][GW + 1]; static int gw, gh;
static char maps[1024], apps_dir[1100], deskn[40] = "interior";   /* the desk and data folder name: `interior`, or interior_alpha / interior_beta when HUUM_VARIANT=alpha|beta (2026-12-24: the same house in another style, see @.apps/huum/interior_<v>/) */
static int errors = 0;
/* THE ISLAND (2026-12-23, owner: a small beachy island with a forest, a lake and an islet all round the house, windows in the walls): optional CONFIG files island.pdl and windows.pdl beside style.pdl.
 * TERRAIN | letter | name | level | tile | solid   level = the SURFACE height in metres (the house floor is 1, so the column extrusion is level-1); ROW | y | letters ('#' = the house is stamped here); TREE | kind | x | y
 * (drawn as the house's own tree: token through <desk>/scenery.txt, which hangar_events_op appends to the events); ANIMAL rows are kept as data and NOT drawn (no body a non-rmmc page can place).
 * GAME CONVENTION (stopgap until D278 platforms): only level-1 ground is walkable; water and hills are SOLID, so the player cannot wade or clip into a hill column. */
typedef struct { char letter; char name[24]; int level, tile, solid; } Terr;
typedef struct { char kind[16]; int x, y; } Tree;
static Terr TR[24]; static int ntr; static int scenery_boxes;
static Tree TT[96]; static int ntt;
static Tree AN[24]; static int nani;                       /* ANIMAL rows: kind, x, y (same shape as a tree row) */
static char tkn[8][16]; static int tkv[8][3], ntk;         /* tree kinds: name, trunk, crown_r, crown_h (rmmc biomes.pdl TREE rows) */
static char akn[16][16]; static int akh[16], nak;            /* animal kinds: name, hp (rmmc animals.pdl KIND rows) */
#define ANIMAL_BOX_BUDGET 48                                /* = BV_ANIMAL_BOX_BUDGET in bv_render_3d.c: the engine draws at most this many animal boxes */
#define SCENERY_BOXES 108                                   /* the engine draws 128 boxes a frame (BV_GPU_MAX_BOX); the marine and the cursor need about 20, scenery may use the rest */
static int win_xy[128][2]; static int nwin, window_levels = 1;
static int island_on = 0, ox = 0, oy = 0;
static ReliefCfg RC; static int relief_on, relief_changed, relief_low;      /* relief_on = island.pdl has LAND rows */
static char big[GH][GW + 1]; static int bgw, bgh;

#define BAD(...) do { fprintf(stderr, "refused: " __VA_ARGS__); fputc('\n', stderr); errors++; } while (0)

static int split(char *line, char **f, int max) {
    int n = 0; char *p = line;
    while (n < max) {
        char *bar = strchr(p, '|'); f[n++] = p;
        if (!bar) break;
        *bar = 0; p = bar + 1;
    }
    for (int i = 0; i < n; i++) { while (*f[i] == ' ' || *f[i] == '\t') f[i]++; size_t l = strlen(f[i]); while (l && (f[i][l - 1] == ' ' || f[i][l - 1] == '\t' || f[i][l - 1] == '\r' || f[i][l - 1] == '\n')) f[i][--l] = 0; }
    return n;
}
static int roomix(const char *id) { for (int i = 0; i < nr; i++) if (!strcmp(R[i].id, id)) return i; return -1; }
static const Letter *letter_of(const char *what) { for (int i = 0; i < nl; i++) if (!strcmp(L[i].what, what)) return &L[i]; return NULL; }
static const Letter *letter_char(char c) { for (int i = 0; i < nl; i++) if (L[i].letter == c) return &L[i]; return NULL; }
static int levels_of(double h) { int v = h >= 0 ? (int)floor(h + 0.5) : -(int)floor(-h + 0.5); if (h > 0 && v < 1) v = 1; return v; }
static int in_room(const Room *r, int x, int y) { return x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h; }

static int read_style(void) {
    char p[1200], ln[512]; snprintf(p, sizeof p, "%s/style.pdl", apps_dir); FILE *f = fopen(p, "r"); if (!f) { BAD("cannot read %s", p); return 0; }
    while (fgets(ln, sizeof ln, f)) {
        char *fl[8]; if (ln[0] == '#') continue; int n = split(ln, fl, 8);
        if (!strcmp(fl[0], "WALL_LEVELS") && n >= 2) wall_levels = atoi(fl[1]);
        else if (!strcmp(fl[0], "WINDOW_LEVELS") && n >= 2) window_levels = atoi(fl[1]);
        else if (!strcmp(fl[0], "EXIT") && n >= 3) { exit_x = atoi(fl[1]); exit_y = atoi(fl[2]); }
        else if (!strcmp(fl[0], "LETTER") && n == 6 && nl < MAXL && strlen(fl[1]) == 1) {
            Letter *l = &L[nl++]; l->letter = fl[1][0]; snprintf(l->what, sizeof l->what, "%s", fl[2]); l->ft = atoi(fl[3]); l->wt = atoi(fl[4]); l->solid = !strcmp(fl[5], "yes");
            for (int i = 0; i < nl - 1; i++) if (L[i].letter == l->letter || !strcmp(L[i].what, l->what)) BAD("style: duplicate letter or meaning %s / %c", l->what, l->letter);
        }
    }
    fclose(f); return 1;
}

static int read_data(void) {
    char p[1200], ln[512]; snprintf(p, sizeof p, "%s/huum-interior.pdl", apps_dir); FILE *f = fopen(p, "r"); if (!f) { BAD("cannot read %s", p); return 0; }
    while (fgets(ln, sizeof ln, f)) {
        char *fl[16]; if (ln[0] == '#' || ln[0] == '\n') continue; int n = split(ln, fl, 16);
        if (!strcmp(fl[0], "ROOM") && n == 8 && nr < MAXR) { Room *r = &R[nr++]; snprintf(r->id, sizeof r->id, "%s", fl[1]); snprintf(r->kind, sizeof r->kind, "%s", fl[2]); r->x = atoi(fl[3]); r->y = atoi(fl[4]); r->w = atoi(fl[5]); r->h = atoi(fl[6]); snprintf(r->mat, sizeof r->mat, "%s", fl[7]); }
        else if (!strcmp(fl[0], "DOOR") && n == 7 && nd < MAXD) { Door *d = &D[nd++]; snprintf(d->a, sizeof d->a, "%s", fl[1]); snprintf(d->b, sizeof d->b, "%s", fl[2]); d->x = atoi(fl[3]); d->y = atoi(fl[4]); d->w = atoi(fl[5]); }
        else if (!strcmp(fl[0], "ITEM") && n == 13 && ni < MAXI) { Item *t = &I[ni++]; snprintf(t->id, sizeof t->id, "%s", fl[1]); snprintf(t->kind, sizeof t->kind, "%s", fl[2]); snprintf(t->room, sizeof t->room, "%s", fl[3]); t->x = atoi(fl[4]); t->y = atoi(fl[5]); t->w = atoi(fl[6]); t->h = atoi(fl[7]); t->height = atof(fl[8]); }
        else if (!strcmp(fl[0], "SPAWN") && n == 5 && ns < MAXS) { Spawn *s = &S[ns++]; snprintf(s->id, sizeof s->id, "%s", fl[1]); snprintf(s->room, sizeof s->room, "%s", fl[2]); s->x = atoi(fl[3]); s->y = atoi(fl[4]); }
        else if (strcmp(fl[0], "SECTION") && fl[0][0]) BAD("unreadable row starting %s (fields %d)", fl[0], n);
    }
    fclose(f); return 1;
}

static void make_grid(void) {
    int mx = 0, my = 0;
    for (int i = 0; i < nr; i++) { if (R[i].x + R[i].w > mx) mx = R[i].x + R[i].w; if (R[i].y + R[i].h > my) my = R[i].y + R[i].h; }
    gw = mx + 3; gh = my + 3;
    if (gw > GW || gh > GH) { BAD("grid %d x %d is larger than %d x %d", gw, gh, GW, GH); gw = gh = 1; }
    for (int y = 0; y < gh; y++) { memset(grid[y], 'W', (size_t)gw); grid[y][gw] = 0; }
    for (int a = 0; a < nr; a++) for (int b = a + 1; b < nr; b++) {
        const Room *p = &R[a], *q = &R[b];
        if (p->x < q->x + q->w && q->x < p->x + p->w && p->y < q->y + q->h && q->y < p->y + p->h) BAD("rooms %s and %s overlap", p->id, q->id);
    }
    for (int i = 0; i < nr; i++) {
        char key[40]; snprintf(key, sizeof key, "floor:%s", R[i].mat); const Letter *fl = letter_of(key);
        if (!fl) { BAD("room %s: no letter for %s", R[i].id, key); continue; }
        int corridor = !strcmp(R[i].kind, "corridor");
        for (int y = R[i].y; y < R[i].y + R[i].h; y++) for (int x = R[i].x; x < R[i].x + R[i].w; x++) {
            int edge = x == R[i].x || y == R[i].y || x == R[i].x + R[i].w - 1 || y == R[i].y + R[i].h - 1;
            if (x < 0 || y < 0 || x >= gw || y >= gh) { BAD("room %s outside the grid", R[i].id); continue; }
            grid[y][x] = (edge && !corridor) ? 'W' : fl->letter;
        }
    }
    const Letter *dl = letter_of("door");
    for (int i = 0; i < nd; i++) {
        int a = roomix(D[i].a), b = roomix(D[i].b);
        if (a < 0 || b < 0 || !dl) { BAD("door %s-%s: unknown room or no door letter", D[i].a, D[i].b); continue; }
        for (int k = 0; k < D[i].w; k++) {
            int x = D[i].x + k, y = D[i].y;
            if (x < 0 || y < 1 || x >= gw || y >= gh - 1) { BAD("door %s-%s outside the grid", D[i].a, D[i].b); continue; }
            if (grid[y][x] != 'W') BAD("door %s-%s cell %d,%d is not on a wall ring", D[i].a, D[i].b, x, y);
            int ina = in_room(&R[a], x, y) || in_room(&R[b], x, y);
            int far = (in_room(&R[a], x, y - 1) || in_room(&R[b], x, y - 1) || in_room(&R[a], x, y + 1) || in_room(&R[b], x, y + 1));
            if (!ina || !far) BAD("door %s-%s cell %d,%d does not join the two rooms", D[i].a, D[i].b, x, y);
            grid[y][x] = dl->letter;
        }
    }
    static double kh[256]; static int kseen[256];
    for (int i = 0; i < ni; i++) {
        char key[40]; snprintf(key, sizeof key, "item:%s", I[i].kind); const Letter *il = letter_of(key); int r = roomix(I[i].room);
        if (!il) { BAD("item %s: no letter for %s", I[i].id, key); continue; }
        if (r < 0) { BAD("item %s: unknown room %s", I[i].id, I[i].room); continue; }
        unsigned char c = (unsigned char)il->letter;
        if (kseen[c] && fabs(kh[c] - I[i].height) > 1e-9 && levels_of(kh[c]) != levels_of(I[i].height)) BAD("item %s: kind %s has two heights (%g, %g)", I[i].id, I[i].kind, kh[c], I[i].height);
        if (!kseen[c]) { kseen[c] = 1; kh[c] = I[i].height; }
        for (int y = I[i].y; y < I[i].y + I[i].h; y++) for (int x = I[i].x; x < I[i].x + I[i].w; x++) {
            if (!in_room(&R[r], x, y)) { BAD("item %s: cell %d,%d is outside room %s", I[i].id, x, y, I[i].room); continue; }
            char cur = grid[y][x];
            const Letter *cl = letter_char(cur);
            if (cur == 'W') BAD("item %s: cell %d,%d is a wall", I[i].id, x, y);
            else if (cl && (!strncmp(cl->what, "item:", 5) || !strcmp(cl->what, "door"))) BAD("item %s: cell %d,%d is already taken (%s)", I[i].id, x, y, cl->what);
            else grid[y][x] = il->letter;
        }
    }
}

static int solid_at(int x, int y) { if (x < 0 || y < 0 || x >= gw || y >= gh) return 1; const Letter *l = letter_char(grid[y][x]); return l ? l->solid : 1; }

static void flood_check(void) {
    if (!ns) { BAD("no spawn"); return; }
    static unsigned char seen[GH][GW]; static int qx[GH * GW], qy[GH * GW]; int h = 0, t = 0;
    memset(seen, 0, sizeof seen);
    for (int i = 0; i < ns; i++) if (solid_at(S[i].x, S[i].y)) BAD("spawn %s at %d,%d is not a free cell", S[i].id, S[i].x, S[i].y);
    if (errors) return;
    qx[t] = S[0].x; qy[t++] = S[0].y; seen[S[0].y][S[0].x] = 1;
    while (h < t) {
        int x = qx[h], y = qy[h++]; static const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
        for (int k = 0; k < 4; k++) { int nx = x + dx[k], ny = y + dy[k]; if (!solid_at(nx, ny) && !seen[ny][nx]) { seen[ny][nx] = 1; qx[t] = nx; qy[t++] = ny; } }
    }
    if (exit_x < 0 || solid_at(exit_x, exit_y) || !seen[exit_y][exit_x]) BAD("the exit cell %d,%d is missing, solid or not reachable", exit_x, exit_y);
    for (int i = 0; i < ns; i++) if (!seen[S[i].y][S[i].x]) BAD("spawn %s at %d,%d is not reachable from %s", S[i].id, S[i].x, S[i].y, S[0].id);
    for (int i = 0; i < nr; i++) {
        int got = 0; for (int y = R[i].y; y < R[i].y + R[i].h && !got; y++) for (int x = R[i].x; x < R[i].x + R[i].w; x++) if (seen[y][x]) { got = 1; break; }
        if (!got) BAD("room %s is not reachable from %s", R[i].id, S[0].id);
    }
}

static int solid_string(char *out, size_t cap) {
    size_t n = 0; for (int i = 0; i < nl && n + 2 < cap; i++) if (L[i].solid) out[n++] = L[i].letter; out[n] = 0; return (int)n;
}

static int write_text(const char *dir, const char *name, const char *text) {
    char p[1300], t[1310]; snprintf(p, sizeof p, "%s/%s", dir, name); snprintf(t, sizeof t, "%s.tmp", p);
    FILE *f = fopen(t, "w"); if (!f) return 0; fputs(text, f); if (fclose(f) != 0) return 0; return rename(t, p) == 0;
}
static int copy_missing(const char *from, const char *to) {
    struct stat st; if (stat(to, &st) == 0) return 1;
    FILE *a = fopen(from, "rb"); if (!a) return 0; FILE *b = fopen(to, "wb"); if (!b) { fclose(a); return 0; }
    char buf[8192]; size_t n; while ((n = fread(buf, 1, sizeof buf, a)) > 0) fwrite(buf, 1, n, b);
    fclose(a); return fclose(b) == 0;
}

/* ---- the island (see the comment at the top: island.pdl, windows.pdl) ---- */
static const Terr *terr_of(char c) { for (int i = 0; i < ntr; i++) if (TR[i].letter == c) return &TR[i]; return NULL; }
static void scenery_check(void);

static int read_island(void) {
    char p[1200], ln[1024]; snprintf(p, sizeof p, "%s/island.pdl", apps_dir); FILE *f = fopen(p, "r"); if (!f) return 0;
    bgh = 0; bgw = 0; memset(&RC, 0, sizeof RC); RC.seed = 1; RC.scale = 18; RC.octaves = 3; RC.gain = 0.5; RC.noise = 0.3; RC.peak = 1; RC.base = -4; RC.radius = 30; RC.taper = 6; RC.apron = 3; RC.x1 = -1; RC.y1 = -1;
    while (fgets(ln, sizeof ln, f)) {
        char *fl[8]; if (ln[0] == '#' || ln[0] == '\n') continue; int n = split(ln, fl, 8);
        if (!strcmp(fl[0], "TERRAIN") && n == 6 && ntr < 24 && strlen(fl[1]) == 1) { Terr *t = &TR[ntr++]; t->letter = fl[1][0]; snprintf(t->name, sizeof t->name, "%s", fl[2]); t->level = atoi(fl[3]); t->tile = atoi(fl[4]); t->solid = !strcmp(fl[5], "yes") || t->level != 1; RC.lvl[(unsigned char)t->letter] = t->level; }
        else if (!strcmp(fl[0], "RELIEF") || !strcmp(fl[0], "WATER") || !strcmp(fl[0], "LAND")) { char er[160]; int r = relief_cfg_row(&RC, fl, n, er, sizeof er); if (r < 0) BAD("island: %s", er); else if (r == 0) BAD("island: unreadable %s row", fl[0]); else if (!strcmp(fl[0], "LAND")) relief_on = 1; }
        else if (!strcmp(fl[0], "ROW") && n == 3) { int y = atoi(fl[1]); size_t l = strlen(fl[2]); if (y < 0 || y >= GH || l >= GW) { BAD("island: row %d or its width %zu is out of range", y, l); continue; } memcpy(big[y], fl[2], l); big[y][l] = 0; if (y + 1 > bgh) bgh = y + 1; if ((int)l > bgw) bgw = (int)l; }
        else if (!strcmp(fl[0], "TREE") && n == 4 && ntt < 96) { Tree *t = &TT[ntt++]; snprintf(t->kind, sizeof t->kind, "%s", fl[1]); t->x = atoi(fl[2]); t->y = atoi(fl[3]); }
        else if (!strcmp(fl[0], "ANIMAL") && n == 4 && nani < 24) { Tree *t = &AN[nani++]; snprintf(t->kind, sizeof t->kind, "%s", fl[1]); t->x = atoi(fl[2]); t->y = atoi(fl[3]); }
        else if (strcmp(fl[0], "ALLOW") && strcmp(fl[0], "SECTION") && fl[0][0]) BAD("island: unreadable row starting %s (fields %d)", fl[0], n);
    }
    fclose(f); island_on = 1; return 1;
}
static void read_windows(void) {
    char p[1200], ln[512]; snprintf(p, sizeof p, "%s/windows.pdl", apps_dir); FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(ln, sizeof ln, f)) {
        char *fl[8]; if (ln[0] == '#' || ln[0] == '\n') continue; int n = split(ln, fl, 8);
        if (!strcmp(fl[0], "WINDOW") && n >= 3 && nwin < 128) { win_xy[nwin][0] = atoi(fl[1]); win_xy[nwin][1] = atoi(fl[2]); nwin++; }
        else if (strcmp(fl[0], "SECTION") && fl[0][0]) BAD("windows: unreadable row starting %s", fl[0]);
    }
    fclose(f);
}
static void apply_windows(void) {      /* a window is a wall cell turned into the low letter X (HOUSE coordinates, before the island offset) */
    for (int i = 0; i < nwin; i++) { int x = win_xy[i][0], y = win_xy[i][1];
        if (x < 0 || y < 0 || x >= gw || y >= gh || grid[y][x] != 'W') { BAD("window %d,%d is not a wall cell", x, y); continue; }
        grid[y][x] = 'X'; }
}
/* the house grid is padded with solid wall cells outside the room ring (a margin of 3 and more); on the island they would hide the ring windows inside a wall mass. A W cell with no room-interior cell
 * (not W, X or d) within one cell is OUTSIDE filler: the island's grass takes its place, so the wall ring is the real outer wall. */
static int near_interior(int hx, int hy) {
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { int x = hx + dx, y = hy + dy; if (x < 0 || y < 0 || x >= gw || y >= gh) continue; char c = grid[y][x]; if (c != 'W' && c != 'X' && c != 'd') return 1; }
    return 0;
}
static void apply_island(void) {      /* stamp the house into the island grid, shift every house coordinate by the stamp's offset */
    int minx = 9999, miny = 9999, maxx = -1, maxy = -1, cnt = 0;
    for (int y = 0; y < bgh; y++) {
        if ((int)strlen(big[y]) != bgw) { BAD("island: row %d has width %d, not %d", y, (int)strlen(big[y]), bgw); return; }
        for (int x = 0; x < bgw; x++) if (big[y][x] == '#') { cnt++; if (x < minx) minx = x; if (x > maxx) maxx = x; if (y < miny) miny = y; if (y > maxy) maxy = y; }
    }
    if (cnt != gw * gh || maxx - minx + 1 != gw || maxy - miny + 1 != gh) { BAD("island: the # stamp is %dx%d with %d cells, the house is %dx%d", maxx - minx + 1, maxy - miny + 1, cnt, gw, gh); return; }
    ox = minx; oy = miny; char fill = 0; for (int i = 0; i < ntr; i++) if (!strcmp(TR[i].name, "grass")) fill = TR[i].letter; if (!fill) { BAD("island: a TERRAIN named grass is needed (it replaces the wall padding outside the ring)"); return; }
    if (relief_on && !errors) {      /* ROLLING LAND (owner: "the land is completely flat, it should be wavy", "the house on a mountain top, the rest lower"): Perlin relief, the peak on the house stamp, neighbouring cells one level apart */
        static char *rp[GH]; for (int y = 0; y < bgh; y++) rp[y] = big[y]; RC.x0 = minx; RC.y0 = miny; RC.x1 = maxx; RC.y1 = maxy;
        int rr = relief_apply(&RC, rp, bgw, bgh, &relief_changed, &relief_low); if (rr) { BAD("island: the relief failed (code %d: 4 = no convergence, 5 = a level has no letter in a LAND row)", rr); return; } }
    for (int i = 0; i < ntr; i++) {
        if (TR[i].letter == '#') continue;      /* the stamp marker is not a terrain */
        if (letter_char(TR[i].letter)) { BAD("island: terrain letter %c is already a house letter", TR[i].letter); return; }
        if (nl >= MAXL) { BAD("island: too many letters"); return; }
        Letter *l = &L[nl++]; l->letter = TR[i].letter; snprintf(l->what, sizeof l->what, "terrain:%s", TR[i].name); l->ft = TR[i].tile; l->wt = TR[i].tile; l->solid = TR[i].solid;
    }
    for (int y = 0; y < bgh; y++) for (int x = 0; x < bgw; x++) {
        char c = big[y][x];
        if (c == '#') { char hc = grid[y - oy][x - ox]; if ((hc == 'W' || hc == 'X') && !near_interior(x - ox, y - oy)) hc = fill;      /* padding, and a window with no room behind it, become grass */ big[y][x] = hc; }
        else if (!terr_of(c)) { BAD("island: letter %c at %d,%d is not a TERRAIN letter", c, x, y); return; }
    }
    for (int y = 0; y < bgh; y++) memcpy(grid[y], big[y], (size_t)bgw + 1);
    for (int i = 0; i < ns; i++) { S[i].x += ox; S[i].y += oy; }
    exit_x += ox; exit_y += oy; gw = bgw; gh = bgh;
    scenery_check();      /* trees and animals: kinds known, on land, one per cell, inside the box budget */
}
/* replace every line of a file that starts with <prefix> by <repl> (one line); a missing file is left alone */
static void rewrite_lines(const char *path, const char *prefix, const char *repl) {
    FILE *f = fopen(path, "r"); if (!f) return; char *buf = (char *)malloc(65536); size_t n = fread(buf, 1, 65535, f); buf[n] = 0; fclose(f);
    char *out = (char *)malloc(65536 + 512); size_t o = 0; for (char *s = buf; *s;) { char *e = strchr(s, '\n'); size_t l = e ? (size_t)(e - s) + 1 : strlen(s);
        if (!strncmp(s, prefix, strlen(prefix))) { o += (size_t)snprintf(out + o, 512, "%s\n", repl); } else { memcpy(out + o, s, l); o += l; } s += l; }
    out[o] = 0; char t[1400]; snprintf(t, sizeof t, "%s.tmp", path); FILE *w = fopen(t, "w"); if (w) { fputs(out, w); if (fclose(w) == 0) rename(t, path); } free(buf); free(out);
}
/* scenery: the trees as the house's own tree: tokens and the animals as the house's own animal: tokens (the engine draws both as event rows; numbers = the TREE rows of rmmc biomes.pdl and the KIND rows of rmmc
 * animals.pdl, no copy), one event row each in scenery.txt, which hangar_events_op appends to the events it writes whole. The engine draws 128 boxes a frame: a tree is a trunk + a crown (+ a cap when the crown radius is 2 or more),
 * a chicken 6 boxes, a sheep 8 (engine comment: 6 to 8): the budget is checked here and refused over SCENERY_BOXES, so nothing is dropped by surprise. Body colours of animals are decoration (GAME CONVENTION). */
static void load_scenery_kinds(void) {
    char bp[1300], ln[512]; FILE *f; ntk = nak = 0;
    snprintf(bp, sizeof bp, "%s/@.apps/rmmc/biomes.pdl", house_dir); f = fopen(bp, "r");
    if (f) { while (fgets(ln, sizeof ln, f) && ntk < 8) { char *fl[8]; if (ln[0] == '#') continue; int n = split(ln, fl, 8); if (n >= 7 && !strcmp(fl[0], "TREE")) { snprintf(tkn[ntk], sizeof tkn[ntk], "%s", fl[1]); tkv[ntk][0] = atoi(fl[4]); tkv[ntk][1] = atoi(fl[5]); tkv[ntk][2] = atoi(fl[6]); ntk++; } } fclose(f); }
    snprintf(bp, sizeof bp, "%s/@.apps/rmmc/animals.pdl", house_dir); f = fopen(bp, "r");
    if (f) { while (fgets(ln, sizeof ln, f) && nak < 16) { char *fl[10]; if (ln[0] == '#') continue; int n = split(ln, fl, 10); if (n >= 3 && !strcmp(fl[0], "KIND")) { snprintf(akn[nak], sizeof akn[nak], "%s", fl[1]); akh[nak] = atoi(fl[2]); nak++; } } fclose(f); }
}
static int tree_kind(const char *k) { for (int i = 0; i < ntk; i++) if (!strcmp(tkn[i], k)) return i; return -1; }
static int animal_kind(const char *k) { for (int i = 0; i < nak; i++) if (!strcmp(akn[i], k)) return i; return -1; }
/* the species the engine draws = the kinds of board-viewer/data/body_models.pdl (the ONE authority, _shared-lib/body_models.c); boxes = the rows of a kind, 0 = not drawn.
 * A FISH lives on a WATER cell, every other species on land. The table is loaded once (on first use) from <house>/&.widgits/board-viewer/data/body_models.pdl. */
static const BmTable *species_table(void) {
    static BmTable tab; static int loaded; static char txt[262144];
    if (!loaded) { char p[1200]; FILE *f; size_t n; loaded = 1; snprintf(p, sizeof p, "%s/&.widgits/board-viewer/data/body_models.pdl", house_dir);
        if ((f = fopen(p, "r"))) { n = fread(txt, 1, sizeof txt - 1, f); txt[n] = 0; fclose(f); if (bm_parse(&tab, txt)) memset(&tab, 0, sizeof tab); } }
    return &tab;
}
static int species_boxes(const char *k) { return bm_count(species_table(), k); }
static void species_coat(const char *k, int *r, int *g, int *b) { bm_coat(species_table(), k, r, g, b); }
static void scenery_check(void) {      /* kinds exist, every row stands on land and on its own cell, and the box budget holds */
    load_scenery_kinds(); int boxes = 0, abox = 0;
    for (int i = 0; i < ntt; i++) {
        int k = tree_kind(TT[i].kind); if (k < 0) { BAD("island: tree kind %s is not a TREE row of rmmc biomes.pdl", TT[i].kind); continue; }
        const Terr *g = (TT[i].x >= 0 && TT[i].y >= 0 && TT[i].x < gw && TT[i].y < gh) ? terr_of(grid[TT[i].y][TT[i].x]) : NULL;
        if (!g || RC.water[(unsigned char)grid[TT[i].y][TT[i].x]] || (!relief_on && g->level < 1)) BAD("island: tree %s at %d,%d is not on land", TT[i].kind, TT[i].x, TT[i].y);
        boxes += tkv[k][1] >= 2 ? 3 : 2;
    }
    for (int i = 0; i < nani; i++) {
        if (animal_kind(AN[i].kind) < 0) { BAD("island: animal kind %s is not a KIND row of rmmc animals.pdl", AN[i].kind); continue; }
        if (!species_boxes(AN[i].kind)) { BAD("island: body_models.pdl has no body for %s", AN[i].kind); continue; }
        const Terr *g = (AN[i].x >= 0 && AN[i].y >= 0 && AN[i].x < gw && AN[i].y < gh) ? terr_of(grid[AN[i].y][AN[i].x]) : NULL;
        { int fish = !strcmp(AN[i].kind, "fish"); int wat = g && (RC.water[(unsigned char)grid[AN[i].y][AN[i].x]] || (!relief_on && g->level < 1)); if (!g || (fish ? !wat : (wat || (!relief_on && g->level < 1)))) BAD("island: %s at %d,%d is not on %s", AN[i].kind, AN[i].x, AN[i].y, fish ? "water" : "land"); }
        for (int j = 0; j < ntt; j++) if (TT[j].x == AN[i].x && TT[j].y == AN[i].y) BAD("island: animal %s at %d,%d stands on a tree", AN[i].kind, AN[i].x, AN[i].y);
        abox += species_boxes(AN[i].kind);
    }
    boxes += abox < ANIMAL_BOX_BUDGET ? abox : ANIMAL_BOX_BUDGET;   /* the engine culls animals to the nearest 48 boxes (box_cull.c), so only that many can ever compete with the trees */
    if (boxes > SCENERY_BOXES) BAD("island: the scenery would use about %d boxes, the engine draws 128 a frame and %d are left for it", boxes, SCENERY_BOXES);
    scenery_boxes = boxes;
}
/* DECOR (2026-12-24, owner: real-shaped rugs, mats, paintings, utensils everywhere, logically): the pure block _shared-lib/decor_place.c puts the items of interior/decor/items.geom3d.txt into the rooms by interior/decor/place_rules.pdl
 * and writes the desk's geom3d.txt (the engine draws up to 12288 such shapes; boxes are capped at 128). No decor folder = no geom3d.txt (a stale one is removed). The house stamp offset (ox, oy) is added when the island is on. A refusal (a rule naming a missing item) is an error. */
static char *slurp_all(const char *p) { FILE *f = fopen(p, "r"); long n; char *b; if (!f) return NULL; fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET); b = (char *)malloc((size_t)n + 1); if (!b) { fclose(f); return NULL; } n = (long)fread(b, 1, (size_t)n, f); b[n] = 0; fclose(f); return b; }
/* GLASS AND MIRRORS as real engine CELL SHAPES (2026-12-24; the first try was geom3d panes, which the owner saw FLOATING and opaque): the GPU shader already draws a voxedit cell of shape 6 as a see-through GLASS block (about 35 percent glass over what lies behind) and shape 7 as a MIRROR block that reflects once
 * (bv_raymarch.frag). The desk's voxedit.txt rows are `x z level slot shape` (level 0 = the floor block). A window is a low wall cell (letter X, sill 1 high, nothing above it up to the wall top): GLASS fills the open levels above the sill (GLASS_LO..GLASS_HI), so it sits on the sill and meets the wall top by construction, with real alpha.
 * Every bathroom gets one MIRROR block in the middle of its west wall ring at head height (levels 1 and 2). The island offset is added when the island is on. */
#define GLASS_LO 1
#define GLASS_HI 2
static int write_voxedit(const char *dir) {
    char *o = (char *)malloc(262144); size_t k = 0;
    if (!o) return 0;
    k += (size_t)snprintf(o + k, 262144 - k, "# PROJECTION of huum_interior_op build (never hand-edit): voxedit rows x z level slot shape. shape 6 = GLASS window block, 7 = MIRROR block (engine cell shapes).\n");
    for (int y = 0; y < gh; y++) for (int x = 0; x < gw; x++) if (grid[y][x] == 'X') { for (int l = GLASS_LO; l <= GLASS_HI; l++) k += (size_t)snprintf(o + k, 262144 - k, "%d %d %d 1 6\n", x + (island_on ? ox : 0), y + (island_on ? oy : 0), l); }
    for (int i = 0; i < nr; i++) if (!strcmp(R[i].kind, "bathroom")) { for (int l = 1; l <= 2; l++) k += (size_t)snprintf(o + k, 262144 - k, "%d %d %d 1 7\n", R[i].x + (island_on ? ox : 0), R[i].y + R[i].h / 2 + (island_on ? oy : 0), l); }
    { int ok = write_text(dir, "voxedit.txt", o); free(o); return ok; }
}
static int write_decor(const char *dir) {
    char p[1300], *in[4] = { NULL, NULL, NULL, NULL }; static char out[4 * 1024 * 1024], err[300]; int placed = 0, ok = 1; long n;
    const char *nm[4] = { "huum-interior.pdl", "decor/items.geom3d.txt", "decor/items.index.pdl", "decor/place_rules.pdl" };
    for (int i = 0; i < 4; i++) { snprintf(p, sizeof p, "%s/%s", apps_dir, nm[i]); in[i] = slurp_all(p); if (!in[i]) ok = 0; }
    snprintf(p, sizeof p, "%s/geom3d.txt", dir);
    if (!ok) { remove(p); for (int i = 0; i < 4; i++) free(in[i]); return 1; }
    { const char *ex[2] = { "decor/items_grok.geom3d.txt", "decor/items_grok.index.pdl" }; for (int k = 0; k < 2; k++) { char q2[1300]; snprintf(q2, sizeof q2, "%s/%s", apps_dir, ex[k]); char *more = slurp_all(q2); if (more) { char *a = in[k + 1]; char *m = (char *)malloc(strlen(a) + strlen(more) + 3); if (m) { sprintf(m, "%s\n%s", a, more); free(a); in[k + 1] = m; } free(more); } } }   /* more libraries: Grok's items_grok.* are appended (a name that exists twice keeps the first) */
    n = dp_run(in[0], in[1], in[2], in[3], out, sizeof out, &placed, err, sizeof err, island_on ? (double)ox : 0.0, island_on ? (double)oy : 0.0);
    for (int i = 0; i < 4; i++) free(in[i]);
    if (n < 0) { BAD("decor: %s", err); return 0; }
    out[n] = 0; return write_text(dir, "geom3d.txt", out);
}
static int write_scenery(const char *dir) {
    char *out = (char *)malloc(16384); size_t o = (size_t)snprintf(out, 16384, "# PROJECTION of island.pdl TREE and ANIMAL rows (huum_interior_op build, never hand-edit): static scenery event rows, appended to the events by hangar_events_op. x y r g b name stamp dir pose\n");
    for (int i = 0; i < ntt; i++) { int k = tree_kind(TT[i].kind); if (k < 0) { free(out); return 0; }
        o += (size_t)snprintf(out + o, 16384 - o, "%d %d 40 160 40 tree:%d:%d:%d 0 0 0\n", TT[i].x, TT[i].y, tkv[k][0], tkv[k][1], tkv[k][2]); }
    for (int i = 0; i < nani; i++) { int k = animal_kind(AN[i].kind); if (k < 0) { free(out); return 0; } int cr, cg, cb; species_coat(AN[i].kind, &cr, &cg, &cb); int dir = (AN[i].x * 7 + AN[i].y * 13) & 3;
        o += (size_t)snprintf(out + o, 16384 - o, "%d %d %d %d %d animal:%s:%d:%d 0 0 0\n", AN[i].x, AN[i].y, cr, cg, cb, AN[i].kind, akh[k], dir); }
    int ok = write_text(dir, "scenery.txt", out); free(out); return ok;
}

static int build(void) {
    char dir[1100], tmpl[1100], p[1300], q[1300]; snprintf(dir, sizeof dir, "%s/%s", maps, deskn); snprintf(tmpl, sizeof tmpl, "%s/%s", maps, strcmp(deskn, "interior") ? "interior" : "e1m1_hangar");   /* a variant copy (alpha, beta) is filled from the house desk `interior` (its rig WITH the first-person arm pose, camera, body, bar), the house itself from the hangar template: 2026-12-24 the variants got the hangar rig and had no fp_hold state */
    mkdir(dir, 0755);
    size_t cap = (size_t)(gw + 2) * (size_t)gh * 6 + 4096; char *buf = (char *)malloc(cap); if (!buf) return 9; size_t n = 0;
    for (int y = 0; y < gh; y++) { memcpy(buf + n, grid[y], (size_t)gw); n += (size_t)gw; buf[n++] = '\n'; } buf[n] = 0;
    if (!write_text(dir, "map.txt", buf)) { free(buf); return 9; }
    char apx[1300], apl[96] = ""; snprintf(apx, sizeof apx, "%s/auto_possess.txt", apps_dir); { FILE *af = fopen(apx, "r"); char tk[64] = ""; if (af) { if (fgets(tk, sizeof tk, af)) { tk[strcspn(tk, "\r\n")] = 0; if (tk[0] && tk[0] != 0x23) snprintf(apl, sizeof apl, "auto_possess=%s\n", tk); } fclose(af); } }   /* data: one token, the body a window opens controlling (engine: cells.txt auto_possess=); absent = nobody */
    n = (size_t)snprintf(buf, cap, "width=%d\nheight=%d\ntile_px=32\natlas_cols=16\natlas_tiles=16\n%s%scells\n", gw, gh, island_on ? "event_lift=2\n" : "", apl);
    for (int y = 0; y < gh; y++) { for (int x = 0; x < gw; x++) { const Letter *l = letter_char(grid[y][x]); n += (size_t)snprintf(buf + n, cap - n, "%d,%d ", l ? l->ft : 1, l ? l->wt : 0); } buf[n++] = '\n'; } buf[n] = 0;
    if (!write_text(dir, "cells.txt", buf)) { free(buf); return 9; }
    free(buf);
    {   /* extrusion: wall levels, then every used letter once */
        char ex[8192]; size_t m = (size_t)snprintf(ex, sizeof ex, "SECTION      | KEY                | VALUE\nEXTRUDE      | W                  | %d\n", wall_levels);
        static int done[256]; done['W'] = 1;
        for (int i = 0; i < nl && m + 64 < sizeof ex; i++) {
            unsigned char c = (unsigned char)L[i].letter; if (done[c]) continue; done[c] = 1;
            int lv = 0;
            if (!strncmp(L[i].what, "item:", 5)) { for (int k = 0; k < ni; k++) if (!strcmp(I[k].kind, L[i].what + 5)) { lv = levels_of(I[k].height); break; } }
            else if (!strncmp(L[i].what, "terrain:", 8)) { const Terr *t = terr_of(L[i].letter); lv = t ? t->level - 1 : 0; }      /* surface height = level, the base surface is 1: extrusion = level - 1 (water: sunk) */
            else if (!strcmp(L[i].what, "window")) lv = window_levels;
            m += (size_t)snprintf(ex + m, sizeof ex - m, "EXTRUDE      | %c                  | %d\n", L[i].letter, lv);
        }
        m += (size_t)snprintf(ex + m, sizeof ex - m, "EXTRUDE      | ~                  | 0\n");
        if (!write_text(dir, "extrusion.pdl", ex)) return 9;
    }
    {   char t[64]; snprintf(t, sizeof t, "x=%d\ny=%d\n", S[0].x, S[0].y); if (!write_text(dir, "START.txt", t)) return 9; }
    {   char sp[2048]; size_t m = (size_t)snprintf(sp, sizeof sp, "# PROJECTION of the SPAWN rows of huum-interior.pdl (huum_interior_op build). id | room | x | y. h1 is where the player starts.\nSECTION | KEY | VALUE\n");
        for (int i = 0; i < ns; i++) m += (size_t)snprintf(sp + m, sizeof sp - m, "SPAWN | %s | %s | %d | %d\n", S[i].id, S[i].room, S[i].x, S[i].y);
        if (!write_text(dir, "spawns.pdl", sp)) return 9; }
    {   /* the RULES of this page (read by doom_hangar_op when DOOM_RULES_FILE=interior.rules.pdl): Doom's numeric RULE rows (one rule implementation, no copy of a number), the solid letters of THIS page,
         * this desk, one EXIT, and NO monsters, doors, pickups or NEXT: a friendly house. Written beside the maps folder so the huum book can carry several. */
        char rp[1300], ln[512]; snprintf(rp, sizeof rp, "%s/@.apps/doom/hangar/rules.pdl", house_dir); FILE *tf = fopen(rp, "r");
        if (!tf) { fprintf(stderr, "cannot read %s\n", rp); return 9; }
        char *rb = (char *)malloc(8192); if (!rb) { fclose(tf); return 9; } size_t m = (size_t)snprintf(rb, 8192, "# PROJECTION of huum_interior_op build (never hand-edit): the rules of the huum INTERIOR desk. Numbers copied from @.apps/doom/hangar/rules.pdl, solid letters from style.pdl.\nSECTION      | KEY                | VALUE\nRULE         | solid              | %s\nRULE         | desk               | %s\n", sol_all, deskn);
        while (fgets(ln, sizeof ln, tf)) { if (!strncmp(ln, "RULE", 4) && !strstr(ln, "| solid ") && !strstr(ln, "| desk ") && m + strlen(ln) + 128 < 8192) { memcpy(rb + m, ln, strlen(ln)); m += strlen(ln); } }
        fclose(tf); m += (size_t)snprintf(rb + m, 8192 - m, "EXIT         | %d                 | %d\n", exit_x, exit_y); rb[m] = 0;
        char rq[1300]; snprintf(rq, sizeof rq, "%s", maps); char rfn[80]; snprintf(rfn, sizeof rfn, "%s.rules.pdl", deskn); int okr = write_text(rq, rfn, rb); free(rb); if (!okr) return 9; }
    {   char mk[1300]; snprintf(mk, sizeof mk, "%s/cells.marker", dir); struct stat st; long sz = stat(mk, &st) == 0 ? (long)st.st_size : 0;
        char *m2 = (char *)malloc((size_t)sz + 5); if (!m2) return 9; memset(m2, 'x', (size_t)sz + 4); m2[sz + 4] = 0; int ok = write_text(dir, "cells.marker", m2); free(m2); if (!ok) return 9; }   /* grows on every build: the engine reloads by size */
    static const char *tfiles[] = { "ATLAS.txt", "cells.rgba", "bar.txt", "body.pdl", "events.pdl", "parallax.pdl", "parallax.rgba", "mesh.bin", "mesh_map.pdl",
        "rig_asa.pdl", "rig_asa.skin.csv", "rig_asa~bone.pdl", "rig_asa~bone.skin.csv", "rig_asa~muscle.pdl", "rig_asa~muscle.skin.csv", "rig_asa~organs.pdl", "rig_asa~organs.skin.csv", NULL };
    for (int i = 0; tfiles[i]; i++) { snprintf(p, sizeof p, "%s/%s", tmpl, tfiles[i]); snprintf(q, sizeof q, "%s/%s", dir, tfiles[i]); if (!copy_missing(p, q)) { fprintf(stderr, "cannot copy %s\n", tfiles[i]); return 9; } }
    {   /* a variant may carry its own SKY: <apps>/<variant>/parallax.rgba + parallax.pdl replace the desk's (2026-12-24, owner: "the sunny beach parallax sky for beta"). Always overwritten, they are CONFIG inputs. */
        static const char *sf[] = { "parallax.rgba", "parallax.pdl", NULL };
        for (int i = 0; sf[i]; i++) { snprintf(p, sizeof p, "%s/%s", apps_dir, sf[i]); FILE *a = fopen(p, "rb"); if (!a) continue; snprintf(q, sizeof q, "%s/%s", dir, sf[i]); FILE *b = fopen(q, "wb"); char cb[65536]; size_t r;
            if (b) { while ((r = fread(cb, 1, sizeof cb, a)) > 0) fwrite(cb, 1, r, b); fclose(b); } fclose(a); } }
    {   /* camera.pdl: the template's, with the SHOT row aimed at the start cell; mesh.txt: the template's, with the body at the start cell. Written only when missing. */
        snprintf(q, sizeof q, "%s/camera.pdl", dir); struct stat st;
        if (stat(q, &st) != 0) {
            snprintf(p, sizeof p, "%s/camera.pdl", tmpl); FILE *a = fopen(p, "r"), *b = fopen(q, "w"); char ln[1024];
            if (a && b) { while (fgets(ln, sizeof ln, a)) { if (!strncmp(ln, "SHOT |", 6)) fprintf(b, "SHOT | %d | %d | 180 | -30 | 0 | 0 | 8 | 3\n", S[0].x, S[0].y); else fputs(ln, b); } }
            if (a) { fclose(a); }
            if (b) { fclose(b); }
        }
        snprintf(q, sizeof q, "%s/mesh.txt", dir);
        if (stat(q, &st) != 0) {
            snprintf(p, sizeof p, "%s/mesh.txt", tmpl); FILE *a = fopen(p, "r"), *b = fopen(q, "w"); char ln[1024];
            if (a && b) { while (fgets(ln, sizeof ln, a)) { if (!strncmp(ln, "pos_x=", 6)) fprintf(b, "pos_x=%d.50\n", S[0].x); else if (!strncmp(ln, "pos_y=", 6)) fprintf(b, "pos_y=%d.50\n", S[0].y); else fputs(ln, b); } }
            if (a) { fclose(a); }
            if (b) { fclose(b); }
        }
        snprintf(q, sizeof q, "%s/events.txt", dir);
        if (stat(q, &st) != 0) { char ev[256]; snprintf(ev, sizeof ev, "SECTION | KEY | VALUE\n%d %d 200 40 40 rig:asa 0 2 7\n", S[0].x, S[0].y); write_text(dir, "events.txt", ev); }
        if (island_on) {      /* the start moved by the island offset: re-aim what depends on it (camera SHOT, the body, the marine row: all projections) and write the scenery */
            char r1[200]; snprintf(q, sizeof q, "%s/camera.pdl", dir); snprintf(r1, sizeof r1, "SHOT | %d | %d | 180 | -30 | 0 | 0 | 8 | 3", S[0].x, S[0].y); rewrite_lines(q, "SHOT |", r1);
            snprintf(q, sizeof q, "%s/mesh.txt", dir); snprintf(r1, sizeof r1, "pos_x=%d.50", S[0].x); rewrite_lines(q, "pos_x=", r1); snprintf(r1, sizeof r1, "pos_y=%d.50", S[0].y); rewrite_lines(q, "pos_y=", r1);
            char ev[256]; snprintf(ev, sizeof ev, "SECTION | KEY | VALUE\n%d %d 200 40 40 rig:asa 0 2 7\n", S[0].x, S[0].y); write_text(dir, "events.txt", ev);
            if (!write_scenery(dir)) return 9;
        } else { snprintf(q, sizeof q, "%s/scenery.txt", dir); remove(q); }
        if (!write_decor(dir)) return 9;
        if (!write_voxedit(dir)) return 9;
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "usage: huum_interior_op <maps dir> check|ascii|build\n"); return 2; }
    snprintf(maps, sizeof maps, "%s", argv[1]);
    { const char *hv = getenv("HUUM_VARIANT"); if (hv && (!strcmp(hv, "alpha") || !strcmp(hv, "beta"))) snprintf(deskn, sizeof deskn, "interior_%s", hv); }
    { char *a = strstr(maps, "/pieces/system/maps/huum"); if (!a) { fprintf(stderr, "usage: <maps dir> must end in .../huum-pchq/pieces/system/maps/huum\n"); return 2; }
      char base[1024]; snprintf(base, sizeof base, "%s", maps); char *pc = strstr(base, "/@.apps/huum/"); if (!pc) { fprintf(stderr, "usage: <maps dir> is not under @.apps/huum\n"); return 2; } pc[strlen("/@.apps/huum")] = 0;
      snprintf(apps_dir, sizeof apps_dir, "%s/%s", base, deskn); snprintf(house_dir, sizeof house_dir, "%s", base); house_dir[pc - base] = 0; }
    if (read_style() && read_data()) {
        make_grid(); if (!errors) flood_check();
        if (!errors) { read_windows(); if (nwin) { if (!letter_char('X')) BAD("windows.pdl needs LETTER X (window) in style.pdl"); else apply_windows(); } }
        if (!errors && read_island()) apply_island();
    }
    if (errors) { fprintf(stderr, "%d problem(s): nothing written\n", errors); return 3; }
    if (!strcmp(argv[2], "ascii")) { for (int y = 0; y < gh; y++) puts(grid[y]); return 0; }
    char solid[128]; solid_string(solid, sizeof solid); snprintf(sol_all, sizeof sol_all, "%s", solid);
    int items = 0; for (int i = 0; i < ni; i++) items++;
    int wins = 0; for (int y = 0; y < gh; y++) for (int x = 0; x < gw; x++) if (grid[y][x] == 'X') wins++;
    printf("grid=%dx%d rooms=%d doors=%d items=%d spawns=%d wall_levels=%d windows=%d of %d trees=%d animals=%d boxes=%d relief=%d lowest=%d solid=%s\n", gw, gh, nr, nd, items, ns, wall_levels, wins, nwin, ntt, nani, scenery_boxes, relief_changed, relief_low, solid);
    if (!strcmp(argv[2], "check")) return 0;
    if (!strcmp(argv[2], "build")) { int rc = build(); if (rc) { fprintf(stderr, "write failure\n"); return 9; } printf("built %s/%s\n", maps, deskn); return 0; }
    fprintf(stderr, "usage: huum_interior_op <maps dir> check|ascii|build\n"); return 2;
}
