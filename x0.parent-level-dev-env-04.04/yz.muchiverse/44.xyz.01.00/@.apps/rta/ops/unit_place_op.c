/* unit_place_op: place interior UNIT templates (shops, restaurants, apartments) inside the solid building columns of a city desk, as engine voxedit rows.
 * A building cell is a solid column; an interior is CARVED (slot 0 = air), partitions and furniture are FILLED blocks, a door is a carved gap. Prototype, 2026-12-24.
 * Usage: unit_place_op <units.pdl> <templates.pdl> <map.txt> <building glyphs> <out rows>
 * units.pdl:  STYLE | ceiling | <levels carved above the floor block, 3> | slot | <fill slot, 1>
 *             UNIT | <id> | <template prefix, e.g. rs_> | <ax> | <az> | <rot 0..3>
 *   rot 0 = the template street edge (its high y) faces +z; 1 faces +x; 2 faces -z; 3 faces -x (1 and 3 are mirrored, a prototype shortcut).
 * templates.pdl (huum-interior.pdl columns, 1 block = 1 m): ROOM | id | kind | x | y | w | h | floor ; DOOR | a | b | x | y | width | h/v ; ITEM | id | kind | room | x | y | w | h | height | rot | r | g | b.
 *   Only rows whose room/item id starts with the unit's prefix are used. Items of kind window are skipped (facade glass is made by bldg_facade_op).
* The street row of the template (its high y) is GLAZED at levels 1 and 2 (glass shape 6) except the street door cells, so a carved shop is not an open hole in its own facade.
 * Rules: room cells are carved at levels 1..ceiling. A cell next to a cell of ANOTHER room of the unit becomes a partition (filled) when that room comes EARLIER in the file (one block thick). DOOR cells are carved at levels 1..2 and override partitions;
 *   a door whose b is `street` also carves the one cell beyond the template edge (the facade). Items fill levels 1..ceil(height) on the cells of their footprint that are carved and not door cells (furniture height capped at ceiling).
 * Refused (exit 3, nothing written) when fewer than all room cells lie on building cells. Exit 0 ok, 2 usage or bad input, 6 write failed. stdout: `units=<n> rows=<n>`.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o unit_place_op unit_place_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define MAXG 512
#define MAXR 64
#define MAXI 256
static char grid[MAXG][MAXG + 2]; static int gw, gh;
typedef struct { char id[48]; int x, y, w, h; } Room;
typedef struct { char a[48], b[48]; int x, y, w; char dir; } Door;
typedef struct { char room[48]; int x, y, w, h; double ht; char kind[24]; } Item;
static Room rooms[MAXR]; static int nr; static Door doors[MAXR]; static int nd; static Item items[MAXI]; static int ni;
typedef struct { int x, z, l, slot, shape; } Row;
static Row *out; static int nout, outcap;
static void emit5(int x, int z, int l, int slot, int shape);
static void emit(int x, int z, int l, int slot) { emit5(x, z, l, slot, 0); }
static void emit5(int x, int z, int l, int slot, int shape) { if (nout >= outcap) { outcap = outcap ? outcap * 2 : 1024; out = realloc(out, sizeof(Row) * (size_t)outcap); if (!out) exit(6); } out[nout].x = x; out[nout].z = z; out[nout].l = l; out[nout].slot = slot; out[nout].shape = shape; nout++; }
static int room_at(int tx, int ty) { for (int i = 0; i < nr; i++) if (tx >= rooms[i].x && tx < rooms[i].x + rooms[i].w && ty >= rooms[i].y && ty < rooms[i].y + rooms[i].h) return i; return -1; }
int main(int argc, char **argv) {
    if (argc != 6) { fputs("usage: unit_place_op <units.pdl> <templates.pdl> <map.txt> <building glyphs> <out rows>\n", stderr); return 2; }
    const char *B = argv[4]; int ceil_ = 3, fslot = 1; char ln[600];
    FILE *f = fopen(argv[3], "r"); if (!f) return 2;
    while (fgets(ln, sizeof ln, f)) { int n = (int)strcspn(ln, "\r\n"); if (ln[0] == '#') continue; if (n > MAXG || gh >= MAXG) { fclose(f); return 2; } memcpy(grid[gh], ln, (size_t)n); if (!gw) gw = n; gh++; }
    fclose(f); if (gw < 1) return 2;
    FILE *uf = fopen(argv[1], "r"); if (!uf) return 2; char urows[64][600]; int nu = 0;
    while (fgets(ln, sizeof ln, uf)) { if (ln[0] == '#') continue; int c, s; if (sscanf(ln, " STYLE | ceiling | %d | slot | %d", &c, &s) == 2) { ceil_ = c; fslot = s; } else if (!strncmp(ln, "UNIT", 4) && nu < 64) { snprintf(urows[nu++], 600, "%s", ln); } }
    fclose(uf); if (ceil_ < 3 || ceil_ > 6 || fslot < 1) return 2;
    int placed = 0;
    for (int u = 0; u < nu; u++) {
        char id[48], pre[24]; int ax, az, rot; if (sscanf(urows[u], " UNIT | %47[^ |] | %23[^ |] | %d | %d | %d", id, pre, &ax, &az, &rot) != 5 || rot < 0 || rot > 3) return 2;
        nr = nd = ni = 0; size_t pl = strlen(pre); FILE *tf = fopen(argv[2], "r"); if (!tf) return 2;
        while (fgets(ln, sizeof ln, tf)) { if (ln[0] == '#') continue; char k[16], a[48], b[48], c3[48]; int v[5]; double hh; char dch[8];
            if (!strncmp(ln, "ROOM", 4) && sscanf(ln, " ROOM | %47[^ |] | %15[^ |] | %d | %d | %d | %d", a, k, &v[0], &v[1], &v[2], &v[3]) == 6 && !strncmp(a, pre, pl) && nr < MAXR) { snprintf(rooms[nr].id, 48, "%s", a); rooms[nr].x = v[0]; rooms[nr].y = v[1]; rooms[nr].w = v[2]; rooms[nr].h = v[3]; nr++; }
            else if (!strncmp(ln, "DOOR", 4) && sscanf(ln, " DOOR | %47[^ |] | %47[^ |] | %d | %d | %d | %7s", a, b, &v[0], &v[1], &v[2], dch) == 6 && !strncmp(a, pre, pl) && nd < MAXR) { snprintf(doors[nd].a, 48, "%s", a); snprintf(doors[nd].b, 48, "%s", b); doors[nd].x = v[0]; doors[nd].y = v[1]; doors[nd].w = v[2]; doors[nd].dir = dch[0]; nd++; }
            else if (!strncmp(ln, "ITEM", 4) && sscanf(ln, " ITEM | %47[^ |] | %23[^ |] | %47[^ |] | %d | %d | %d | %d | %lf", c3, k, a, &v[0], &v[1], &v[2], &v[3], &hh) == 8 && !strncmp(c3, pre, pl) && ni < MAXI) { snprintf(items[ni].room, 48, "%s", a); snprintf(items[ni].kind, 24, "%s", k); items[ni].x = v[0]; items[ni].y = v[1]; items[ni].w = v[2]; items[ni].h = v[3]; items[ni].ht = hh; ni++; } }
        fclose(tf); if (nr < 1) return 2;
        int W = 0, H = 0; for (int i = 0; i < nr; i++) { if (rooms[i].x + rooms[i].w > W) W = rooms[i].x + rooms[i].w; if (rooms[i].y + rooms[i].h > H) H = rooms[i].y + rooms[i].h; }
        #define MAPX(tx, ty) (rot == 0 ? ax + (tx) : rot == 2 ? ax + (W - 1 - (tx)) : rot == 1 ? ax + (ty) : ax + (H - 1 - (ty)))
        #define MAPZ(tx, ty) (rot == 0 ? az + (ty) : rot == 2 ? az + (H - 1 - (ty)) : rot == 1 ? az + (tx) : az + (tx))
        for (int ty = 0; ty < H; ty++) for (int tx = 0; tx < W; tx++) { if (room_at(tx, ty) < 0) continue; int x = MAPX(tx, ty), z = MAPZ(tx, ty); unsigned char g = (x >= 0 && z >= 0 && x < gw && z < gh) ? (unsigned char)grid[z][x] : 0;
            if (!g || !strchr(B, g)) { fprintf(stderr, "unit_place_op: unit %s room cell (%d,%d) is not on a building\n", id, x, z); free(out); return 3; } }
        int base = nout;
        for (int ty = 0; ty < H; ty++) for (int tx = 0; tx < W; tx++) { int r = room_at(tx, ty); if (r < 0) continue; int x = MAPX(tx, ty), z = MAPZ(tx, ty); int wall = 0;
            static const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
            for (int d = 0; d < 4; d++) { int nr2 = room_at(tx + dx[d], ty + dy[d]); if (nr2 >= 0 && nr2 < r) wall = 1; }
            for (int l = 1; l <= ceil_; l++) emit(x, z, l, wall ? fslot : 0); }
        for (int i = 0; i < ni; i++) { if (!strcmp(items[i].kind, "window")) continue; int lv = (int)ceil(items[i].ht - 1e-9); if (lv < 1) lv = 1; if (lv > ceil_) lv = ceil_;
            for (int ty = items[i].y; ty < items[i].y + items[i].h; ty++) for (int tx = items[i].x; tx < items[i].x + items[i].w; tx++) { int r = room_at(tx, ty); if (r < 0) continue; int x = MAPX(tx, ty), z = MAPZ(tx, ty); for (int l = 1; l <= lv; l++) emit(x, z, l, fslot); } }
        for (int tx = 0; tx < W; tx++) { int ty = H - 1; int r = room_at(tx, ty); if (r < 0) continue; int isdoor = 0;   /* the street row is glazed (shape 6 glass, levels 1 and 2) except the door cells: a shop front, never an open hole */
            for (int i = 0; i < nd; i++) if (!strcmp(doors[i].b, "street") && doors[i].y == ty && tx >= doors[i].x && tx < doors[i].x + doors[i].w) isdoor = 1;
            if (!isdoor) for (int l = 1; l <= 2; l++) emit5(MAPX(tx, ty), MAPZ(tx, ty), l, fslot, 6); }
        for (int i = 0; i < nd; i++) for (int k = 0; k < doors[i].w; k++) { int tx = doors[i].x + (doors[i].dir == 'h' ? k : 0), ty = doors[i].y + (doors[i].dir == 'h' ? 0 : k);
            for (int l = 1; l <= 2; l++) emit(MAPX(tx, ty), MAPZ(tx, ty), l, 0);
            if (!strcmp(doors[i].b, "street")) { int ty2 = ty + 1; for (int l = 1; l <= 2; l++) emit(MAPX(tx, ty2), MAPZ(tx, ty2), l, 0); } }
        (void)base; placed++;
    }
    char tmp[1200]; snprintf(tmp, sizeof tmp, "%s.tmp", argv[5]); FILE *o = fopen(tmp, "w"); if (!o) return 6;
    fputs("# PROJECTION of unit_place_op (never hand-edit): voxedit rows x z level slot (slot 0 = carve), appended AFTER the facade rows\n", o);
    for (int i = 0; i < nout; i++) fprintf(o, "%d %d %d %d %d\n", out[i].x, out[i].z, out[i].l, out[i].slot, out[i].shape);
    if (fclose(o) || rename(tmp, argv[5])) return 6;
    printf("units=%d rows=%d\n", placed, nout); free(out); return 0;
}
