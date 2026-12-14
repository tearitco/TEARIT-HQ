/* rmmc_project_op - fold the vox LEDGER over the SEED island and write the PROJECTION the engine reads (plan 6 and 7.3, gate G3, D137).
 *   rmmc_project_op project <seed_dir> <out_dir> <ledger> <pose.pdl> <terrain.heightmap> [--idle] [--no-marker]
 * Seed (CONFIG, never written here): <seed_dir>/{cells.txt, map.txt, events.txt, legend.txt, extrusion.pdl, cells.rgba, skin.txt, rig_*.pdl}.
 * Projection (safe to delete, rewritten byte for byte; NEVER read back as input): <out_dir>/{cells.txt, map.txt, events.txt, voxedit.txt, cells.marker} are regenerated; extrusion.pdl legend.txt cells.rgba skin.txt rig_*.pdl are COPIES of the seed
 * (the engine reads this folder, so they must be here; they are rewritten only when they differ). Order: the support files, then cells.txt, map.txt, events.txt, and cells.marker LAST (the engine must see a whole desk).
 * What it does with the ledger (rows of vox_op: MOVE FACE RESET SPAWNPOINT DAMAGE MINE PLACE; every other row is ignored here):
 *   events.txt   each seed row `x y r g b rig:<actor> 0 dir pattern` whose actor has ledger MOVE rows is rewritten with the actor's position (x, vox z = desk row), direction and pattern; other seed rows are kept.
 *                direction = the last MOVE delta (n 8, e 6, s 2, w 4) or the last FACE row, whichever is later (DIR rows of pose.pdl); pattern from pose.pdl by the LAST pose row of that actor (MOVE_ODD/MOVE_EVEN alternate with the
 *                count of ground MOVEs, MOVE_LEVEL, DAMAGE, MINE, PLACE, FACE, RESET). --idle writes pattern 0 for every actor (IDLE): the expiry belongs to the driver, never to a ledger row.
 *   cells.txt, map.txt  the seed bytes, except a MINE of the top block of a column (level H -> H-1, the floor becomes the wall tile) and a PLACE on top of it (H+1, floor and wall = the placed item's tile): NOT VERIFIED on the island yet
 *                (break and place are priority 3); a MINE or PLACE that is not at the column top goes to voxedit.txt (D148, 2026-11-27: before that it was ignored and a dug wall never changed on screen).
 *   cells.marker grows: new size = (old size mod 4000) + 1 byte of '1', on EVERY run (the engine reloads the desk when the SIZE changes, never on mtime). --no-marker skips it (an events-only refresh if a full reload hitches).
 * `event_lift=1` stays because cells.txt is the seed's header. Axes: desk(x, row) = vox(x, y height, z = row). Prints: projected actors=<n> pattern=<last> marker=<size>.
   D158 D159: HIT = a crack like DAMAGE; SHOT = the swing pose; IGNITE SPREAD BURNOUT EXTING WATER FLOW DRY draw `fire:<L>` `char:<L>` `wet:<L>` event cubes (see paint_kind); a burnt-away cell is a carve.
 * D226: --sky-layers <vox_op> <vox dir> writes one skylayer: event row per cloud LAYER (drawn by the shader, zero boxes); --clouds (the clump boxes) is SUPERSEDED while the GPU box budget is full.
 * D239: --lights <vox_op> <vox dir> <ledger> writes <out>/lights.pdl: a header then one `LIGHT | x | z | y-5 | 8.0 | 1.00 | 0.78 | 0.40 | 1.20` row per line of `vox_op lights` (read only, at most 8, in helper order); header only when there is no source, no file without the option, no `torch:` event rows.
 * D182: an optional building layer (<heightmap folder>/building.gen.pdl + building_tiles.pdl) is projected too, see BUILDING LAYER below.
 * Exit: 0 ok, 2 usage, 3 a seed file is missing, 4 a bad row, 5 cannot write, 6 more voxedit rows than MAXVE (nothing written).
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/rmmc_project_op.+x rmmc_project_op.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#define NM 32
#define MAXD 256
#define MAXA 8
#define MAXP 32
static int split(char *line, char **f, int max) {
    int n = 0; char *s = line;
    while (n < max) { while (*s == ' ') s++; f[n++] = s; char *b = strchr(s, '|'); if (!b) break; *b = 0; s = b + 1; }
    for (int i = 0; i < n; i++) { char *e = f[i] + strlen(f[i]); while (e > f[i] && isspace((unsigned char)e[-1])) *--e = 0; }
    return n;
}
static char *slurp(const char *p, size_t *len) { FILE *f = fopen(p, "rb"); if (!f) return NULL; fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f); char *b = malloc((size_t)n + 1);
    if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(b); return NULL; } b[n] = 0; fclose(f); if (len) *len = (size_t)n; return b; }
static int write_atomic(const char *path, const void *buf, size_t n) {
    char t[1300]; snprintf(t, sizeof t, "%s.tmp", path); FILE *f = fopen(t, "wb"); if (!f) return -1;
    if (fwrite(buf, 1, n, f) != n) { fclose(f); return -1; } if (fclose(f)) return -1; return rename(t, path);
}
static int same_file(const char *a, const char *b) { size_t la, lb; char *x = slurp(a, &la), *y = slurp(b, &lb); int r = x && y && la == lb && !memcmp(x, y, la); free(x); free(y); return r; }
static int copy_if_differs(const char *src, const char *dst) { if (same_file(src, dst)) return 0; size_t n; char *b = slurp(src, &n); if (!b) return 3; int r = write_atomic(dst, b, n) ? 5 : 0; free(b); return r; }

static struct { char key[NM]; int pat; } PO[MAXP]; static int npo; static struct { char l; int code; } DR[4]; static int ndr;
static int pose_of(const char *key) { for (int i = 0; i < npo; i++) if (!strcmp(PO[i].key, key)) return PO[i].pat; return -1; }
static int dir_code(char l) { for (int i = 0; i < ndr; i++) if (DR[i].l == l) return DR[i].code; return -1; }
static int load_pose(const char *p) { FILE *f = fopen(p, "r"); if (!f) return 3; char l[256], *x[6];
    while (fgets(l, sizeof l, f)) { int n = split(l, x, 6);
        if (n >= 3 && !strcmp(x[0], "POSE") && npo < MAXP) { snprintf(PO[npo].key, NM, "%s", x[1]); PO[npo++].pat = atoi(x[2]); }
        else if (n >= 3 && !strcmp(x[0], "DIR") && ndr < 4 && x[1][0]) { DR[ndr].l = x[1][0]; DR[ndr++].code = atoi(x[2]); } }
    fclose(f); return npo && ndr ? 0 : 4; }

typedef struct { char name[NM]; int has, x, y, z, sx, sy, sz, dir, ground, key; char last[16]; char ride[32]; } Act;
static Act A[MAXA]; static int na;
/* 2026-12-01 (elevator, Asa's ride): the cab's position from VSPAWN/VPOS rows. A rider (VENTER sets Act.ride) is drawn AT the cab. */
typedef struct { char id[32]; int x, y, z; } CabPos;
static CabPos CB[8]; static int ncb;
static CabPos *cab_at(const char *id, int create) { for (int i = 0; i < ncb; i++) if (!strcmp(CB[i].id, id)) return &CB[i]; if (!create || ncb >= 8) return NULL; snprintf(CB[ncb].id, sizeof CB[ncb].id, "%s", id); return &CB[ncb++]; }
static CabPos *cab_find(const char *id) { return cab_at(id, 0); }
static Act *act(const char *n) { for (int i = 0; i < na; i++) if (!strcmp(A[i].name, n)) return &A[i]; if (na >= MAXA) return NULL; memset(&A[na], 0, sizeof A[na]); snprintf(A[na].name, NM, "%s", n); A[na].dir = -1; return &A[na++]; }

/* the seed desk */
static int W, Hh, shift; static char tok[MAXD][MAXD][20]; static char glyph[MAXD][MAXD]; static int gh[256], gh_ok[256]; static char h2g[64]; static int h2g_ok[64], slot_of_name_n; static struct { char name[NM]; int slot; } SL[64];
static int slot_by_name(const char *n) { for (int i = 0; i < slot_of_name_n; i++) if (!strcmp(SL[i].name, n)) return SL[i].slot; return 0; }
/* BREAK FEEDBACK (owner 2026-11-25: "i didn't see breakage or empty space or collection of mini block"): the projection draws what the ledger says happened. A DAMAGE row leaves a crack:<1..3> event on that column until a MINE or PLACE
 * at it; the hole is the column one level lower (edit_col, already); the block that fell out is an item:<name> event at the mined cell, in the average colour of its atlas tile, for as long as the MINE is the LAST action; --idle
 * (the driver's expiry, the ledger has no clock) takes it away: it was collected into the bag. */
static struct { int x, z, prog; } DM[64]; static int ndm; static int lastact, lastx = -1, lastz = -1; static char lastdrop[NM];
static void dm_set(int x, int z, int prog) { for (int i = 0; i < ndm; i++) if (DM[i].x == x && DM[i].z == z) { DM[i].prog = prog; return; } if (ndm < 64) { DM[ndm].x = x; DM[ndm].z = z; DM[ndm++].prog = prog; } }
static void dm_clear(int x, int z) { for (int i = 0; i < ndm; i++) if (DM[i].x == x && DM[i].z == z) { DM[i] = DM[--ndm]; return; } }
static int tile_avg(const char *seed, int slot, int *r, int *g, int *b) {   /* mean colour of atlas tile <slot> (16x16, atlas_cols 16 = 256 px wide RGBA rows) */
    char p[1300]; snprintf(p, sizeof p, "%s/cells.rgba", seed); FILE *f = fopen(p, "rb"); if (!f) return 0; fseek(f, 0, SEEK_END); long sz = ftell(f); rewind(f); unsigned char *d = malloc((size_t)sz); if (!d) { fclose(f); return 0; }
    size_t got = fread(d, 1, (size_t)sz, f); fclose(f); long s = 0, rs = 0, gs = 0, bs = 0; int col = slot % 16, row = slot / 16;
    for (int py = 0; py < 16; py++) for (int px = 0; px < 16; px++) { long o = ((long)(row * 16 + py) * 256 + col * 16 + px) * 4; if ((size_t)(o + 3) >= got) continue; rs += d[o]; gs += d[o + 1]; bs += d[o + 2]; s++; }
    free(d); if (!s) return 0; *r = (int)(rs / s); *g = (int)(gs / s); *b = (int)(bs / s); return 1; }
static int load_heightmap_shift(const char *p) { FILE *f = fopen(p, "r"); if (!f) return 3; char l[512], *x[10]; int ok = 0; while (fgets(l, sizeof l, f)) { int n = split(l, x, 10); if (n >= 3 && !strcmp(x[0], "META") && !strcmp(x[1], "shift")) { shift = atoi(x[2]); ok = 1; break; } } fclose(f); return ok ? 0 : 4; }
static char *cells_head; static size_t cells_head_len; static char *seed_events;
static int load_seed(const char *dir) {
    char p[1300], l[1024], *x[8]; FILE *f; snprintf(p, sizeof p, "%s/legend.txt", dir); if (!(f = fopen(p, "r"))) return 3;
    while (fgets(l, sizeof l, f)) { int n = split(l, x, 8);
        if (n >= 4 && !strcmp(x[0], "GLYPH") && strlen(x[1]) == 1) { int h = atoi(x[2]); gh[(unsigned char)x[1][0]] = h; gh_ok[(unsigned char)x[1][0]] = 1; if (h >= 0 && h < 64) { h2g[h] = x[1][0]; h2g_ok[h] = 1; } }
        else if (n >= 3 && !strcmp(x[0], "SLOT") && isdigit((unsigned char)x[1][0]) && slot_of_name_n < 64) { snprintf(SL[slot_of_name_n].name, NM, "%s", x[2]); SL[slot_of_name_n++].slot = atoi(x[1]); } }
    fclose(f);
    snprintf(p, sizeof p, "%s/cells.txt", dir); size_t cl; char *ct = slurp(p, &cl); if (!ct) return 3; snprintf(p, sizeof p, "%s/map.txt", dir); size_t ml_; char *mp = slurp(p, &ml_); if (!mp) { free(ct); return 3; }
    char *hdr_end = strstr(ct, "\ncells\n"); if (!hdr_end) { free(ct); free(mp); return 4; } hdr_end += 7; cells_head_len = (size_t)(hdr_end - ct); cells_head = malloc(cells_head_len + 1); memcpy(cells_head, ct, cells_head_len); cells_head[cells_head_len] = 0;
    char *wp = strstr(ct, "width="), *hp = strstr(ct, "height="); if (!wp || !hp) { free(ct); free(mp); return 4; } W = atoi(wp + 6); Hh = atoi(hp + 7); if (W < 1 || Hh < 1 || W > MAXD || Hh > MAXD) { free(ct); free(mp); return 4; }
    char *s = hdr_end, *m = mp;
    for (int z = 0; z < Hh; z++) { char *me = strchr(m, '\n'); if (!me || (int)(me - m) < W) { free(ct); free(mp); return 4; } memcpy(glyph[z], m, (size_t)W); m = me + 1;
        for (int xx = 0; xx < W; xx++) { while (*s == ' ') s++; char *e = s; while (*e && *e != ' ' && *e != '\n') e++; if (e == s || e - s >= 20) { free(ct); free(mp); return 4; } memcpy(tok[z][xx], s, (size_t)(e - s)); tok[z][xx][e - s] = 0; s = e; }
        if (*s == '\n') s++; }
    free(ct); free(mp); snprintf(p, sizeof p, "%s/events.txt", dir); seed_events = slurp(p, NULL); return seed_events ? 0 : 3;
}
/* VOXEDIT (D148, 2026-11-27): a column desk cell is ONE solid run, so a MINE in the side of a hill (first person aims at a wall, D147) or a PLACE in the air beside one had no picture. What edit_col
 * cannot say as a column goes to <out>/voxedit.txt, rows `x z level slot` (level = vox y - shift: 0 = the floor block; slot 0 = air, else the placed item's atlas slot, 1 when unknown), last row per cell
 * wins; the engine applies them over the columns (bv_render_3d maker_read_voxedit). Capped at MAXVE rows. */
#define MAXVE 16384   /* D182: was 4096; the building layer alone is 900+ solid cells. bv_render_3d.c BV_VOXEDIT_MAX is the same number: keep them equal. */
static struct { int x, y, z, slot, shape; } VE[MAXVE]; static int nve, ve_over;   /* shape (D195): 0 = a full cube; 1 slab (low half), 2..5 stair with its high side toward +z, +x, -z, -x: the engine draws the cell as that shape (visual only, the cell is still solid for every rule); written as an optional 5th voxedit column ONLY when non-zero */
static int SHP[512][4], nshp;   /* SHAPE|x|y|z|id rows of building.gen.pdl (bld_op gen with RULE stair_shape 1) */   /* ve_over: a row did not fit: the projection REFUSES (exit 6) and writes nothing, it never truncates silently */
static void ve_set(int x, int y, int z, int slot) { for (int i = 0; i < nve; i++) if (VE[i].x == x && VE[i].y == y && VE[i].z == z) { VE[i].slot = slot; VE[i].shape = 0; return; } if (nve < MAXVE) { VE[nve].x = x; VE[nve].y = y; VE[nve].z = z; VE[nve].shape = 0; VE[nve++].slot = slot; } else ve_over = 1; }
static void ve_drop(int x, int y, int z) { for (int i = 0; i < nve; i++) if (VE[i].x == x && VE[i].y == y && VE[i].z == z) { VE[i] = VE[--nve]; return; } }
static int ve_solid(int x, int y, int z) { for (int i = 0; i < nve; i++) if (VE[i].x == x && VE[i].y == y && VE[i].z == z) return VE[i].slot > 0; return 0; }   /* D184: a placed block (tread, slab, roof) under the cell */
static int edit_col_top(int x, int z, int y, int mine, const char *item) {   /* the top block of a column (or one on top of it): the column changes height. 1 = done */
    if (x < 0 || z < 0 || x >= W || z >= Hh || glyph[z][x] == '.' || !gh_ok[(unsigned char)glyph[z][x]]) return 0;
    int H = gh[(unsigned char)glyph[z][x]], top = H - 1 + shift; int fl, wl, dp; if (sscanf(tok[z][x], "%d,%d,%d", &fl, &wl, &dp) < 3) return 0;
    for (int i = 0; i < nve; i++) if (VE[i].x == x && VE[i].z == z && VE[i].y > top - (mine ? 1 : 0)) return 0;      /* a single block already sits at or over the new top: keep it a single block */
    if (mine) { if (y != top || H - 1 < 0 || !h2g_ok[H - 1]) return 0; glyph[z][x] = h2g[H - 1]; snprintf(tok[z][x], 20, "%d,%d,%d", wl ? wl : fl, wl ? wl : fl, dp); return 1; }
    int sl = slot_by_name(item); if (y != top + 1 || !sl || H + 1 >= 64 || !h2g_ok[H + 1]) return 0; glyph[z][x] = h2g[H + 1]; snprintf(tok[z][x], 20, "%d,%d,%d", sl, sl, dp); return 1;
}
static void edit_col(int x, int z, int y, int mine, const char *item) {
    if (edit_col_top(x, z, y, mine, item)) { ve_drop(x, y, z); return; }
    int sl = mine ? 0 : slot_by_name(item); ve_set(x, y, z, mine ? 0 : (sl ? sl : 1));
}
/* D158 D159: what a shot and the fire and water rows do to the PICTURE. The engine draws a voxel edit with its COLUMN's tile (it cannot show another block kind), so a burning, burnt or wet cell is a small EVENT cube instead: `fire:<L>`, `char:<L>`, `wet:<L>`
 * at the column (x, z), L = vox y - shift (0 = the floor block), written after the actors (bv_render_3d.c draws them over the block). A cell that becomes air goes through edit_col (the top block of a column lowers it, any other cell is a voxedit hole).
 * HIT rows leave the same crack as a mining DAMAGE row. Capped at MAXDE cubes (the engine holds 384 events and 128 boxes in all). */
#define MAXDE 96
static struct { int x, y, z, lvl; char name[8]; } DE[MAXDE]; static int nde;
static void de_rm(int x, int y, int z) { for (int i = 0; i < nde; i++) if (DE[i].x == x && DE[i].y == y && DE[i].z == z) { DE[i] = DE[--nde]; return; } }
static void de_set(int x, int y, int z, const char *nm, int lvl) { de_rm(x, y, z); if (nde < MAXDE) { DE[nde].x = x; DE[nde].y = y; DE[nde].z = z; DE[nde].lvl = lvl; snprintf(DE[nde++].name, 8, "%s", nm); } }   /* lvl = the water level 1..3 (0 = a full block), written as the event pattern: the engine draws a flow level as a shallow layer */
static void paint_kind(int x, int y, int z, const char *kind) {   /* the kind the cell holds from now on */
    de_rm(x, y, z);
    if (!strcmp(kind, "fire")) de_set(x, y, z, "fire", 0); else if (!strcmp(kind, "charcoal")) de_set(x, y, z, "char", 0); else if (!strncmp(kind, "water", 5)) de_set(x, y, z, "wet", strlen(kind) > 7 ? atoi(kind + 7) : 0);
    else if (!strcmp(kind, "air")) edit_col(x, z, y, 1, "");   /* a block burnt away */
    /* any other kind (the planks a douse saved): the grid already draws it */
}
/* BUILDING LAYER (D182, 2026-11-29): the multi-storey building (D179/D180) on the board. vox_op reads <voxdir>/building.gen.pdl (BUILD|x1|y1|z1|x2|y2|z2|kind boxes, later rows win, `air` carves) and is the rules authority; this is its PICTURE.
 * <voxdir> = the folder of the heightmap argument. No building.gen.pdl = nothing here runs and every output is byte-identical to before. <voxdir>/building_tiles.pdl (CONFIG) = rows `TILE|kind|slot|r|g|b|a`: a flat-colour atlas tile for a kind
 * the island atlas does not have (slot must be inside the atlas rows the seed already has). Written, all PROJECTIONS (never read back): voxedit.txt rows for the solid cells above the ground (the cell's tile slot), a slot-0 row for an air cell
 * that cuts into the ground, the tiles in <out>/cells.rgba, SLOT rows in <out>/legend.txt, atlas_tiles in <out>/cells.txt. The ENGINE draws a voxedit cell with its COLUMN's tiles (D158 note), so the column token `floor,wall,depth` of every column
 * the building stands in is set: floor = the slot of its TOP building cell (roof, stair), wall = its most frequent slot (ties: the lower slot). A per-cell tile (a glass pane in a brick wall) needs an engine change: NOT done. */
#define MAXBB 512
#define MAXBT 16
static struct { char kind[NM]; int slot, r, g, b, a; char file[NM]; } BT[MAXBT]; static int nbt;   /* file = TILE|kind|slot|file:name.rgba: a raw tile_px x tile_px RGBA texture beside building_tiles.pdl is copied into the slot instead of a flat colour (D193) */
static unsigned char *atlas_out; static size_t atlas_out_n; static char *legend_out; static size_t legend_out_n;
/* COLUMN WALL RULE (D183): the engine draws a whole column with ONE wall tile, so the "most frequent slot of the column" rule made the door column (more brick than its neighbours) a red strip up the whole tower. building_tiles.pdl rows `WALLTILE|kind` (the kinds that are wall material) and `COLUMN_WALL|dominant` switch a second rule on: a footprint column that holds any WALLTILE cell gets the building-wide most frequent WALLTILE slot as its wall tile (ties: the lower slot), so a wall reads as one material. Absent rows = the old rule, byte for byte. */
static char WT[8][NM]; static int nwt, colwall_dom;
static int bld_active, bld_rows, bld_carves, bld_solid, bld_cols;
/* OPEN DOORS (2026-11-29, D183): the BDOOR rows of the ledger (BDOOR|actor|x|y|z|open or close, as vox_op folds them: later rows win, a door is its whole vertical run of DOOR cells). A BDOOR row whose cell is not a DOOR cell of building.gen.pdl is ignored (a forged row projects nothing). An OPEN door cell is left out of the picture (air); a closed one is the building box kind (door_closed). */
#define MAXBDR 512
static int BDR[MAXBDR][4]; static int nbdr;   /* ledger BDOOR rows in order: x y z open */
static int DC[64][3]; static char DCO[64]; static int ndc;   /* the DOOR cells of building.gen.pdl and their folded open state */
static int dc_find(int x, int y, int z) { for (int i = 0; i < ndc; i++) if (DC[i][0] == x && DC[i][1] == y && DC[i][2] == z) return i; return -1; }
/* VEHICLES (D203, roadmap Track C step C2): a car of the ledger (VSPAWN|vid|model|x|y|z|dir, then the derived VPOS|vid|x|y|z|dir|... rows, later rows win) is drawn as the cells of its footprint, from the MODEL row of <voxdir>/rules.pdl (length f along the heading, width r to the right, height h), each one a voxedit cell of the wooden planks tile. Local (f,r) to world as vox_op does: origin = the rear-left cell, x = ox + f*fx - r*fz, z = oz + f*fz + r*fx. Plain boxes: a STOPGAP look, no wheels or windows. A ledger with no car draws nothing and changes no byte. */
static int bt_slot(const char *kind);
/* D214: glass is a per-model rule (RULE | veh_glass_<model> | 1), read like the wheel radius; a model without the row has no glass (a bike and a plane have none) */
static char GL_NAME[8][32]; static int GL_ON[8], nGL;
/* D215: a PANEL row puts one numbered button on a model: PANEL | model | f | r | h | floor (local cell, as in MODEL) */
static char PN_M[32][32]; static int PN_F[32], PN_R[32], PN_H[32], PN_FL[32], nPN;
static int panel_at(const char *model, int f, int r, int h) { for (int q = 0; q < nPN; q++) if (PN_F[q] == f && PN_R[q] == r && PN_H[q] == h && !strcmp(PN_M[q], model)) return 1; return 0; }
static int glass_flag(const char *model) { for (int q = 0; q < nGL; q++) if (!strcmp(GL_NAME[q], model)) return GL_ON[q]; return 0; }
static void draw_vehicles(const char *led, const char *hm) {
    char vd[1300], rp[1400], l[512], *x[10]; snprintf(vd, sizeof vd, "%s", hm); char *sl = strrchr(vd, '/'); if (sl) *sl = 0; else snprintf(vd, sizeof vd, ".");
    struct { char id[32], model[32], dir; int x, y, z; long odo; } V[8]; int nv = 0; FILE *f = fopen(led, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) { int n = split(l, x, 10);
        if (n >= 7 && !strcmp(x[0], "VSPAWN") && nv < 8) { snprintf(V[nv].id, 32, "%s", x[1]); snprintf(V[nv].model, 32, "%s", x[2]); V[nv].x = atoi(x[3]); V[nv].y = atoi(x[4]); V[nv].z = atoi(x[5]); V[nv].dir = x[6][0]; V[nv].odo = 0; nv++; }   /* D213: a car starts with no distance (its slot was not zeroed before) */
        else if (n >= 6 && !strcmp(x[0], "VPOS")) { for (int i = 0; i < nv; i++) if (!strcmp(V[i].id, x[1])) { V[i].x = atoi(x[2]); V[i].y = atoi(x[3]); V[i].z = atoi(x[4]); V[i].dir = x[5][0]; } }   /* braces: an else must not bind to the loop body (D213) */
        else if (n >= 3 && !strcmp(x[0], "VODO")) for (int i = 0; i < nv; i++) if (!strcmp(V[i].id, x[1])) V[i].odo = atol(x[2]); }   /* D213: the distance driven, for the tread */
    fclose(f); if (!nv) return;
    snprintf(rp, sizeof rp, "%s/rules.pdl", vd); f = fopen(rp, "r"); if (!f) return;
    nGL = 0; while (fgets(l, sizeof l, f)) { int n = split(l, x, 10); if (n >= 3 && !strcmp(x[0], "RULE") && !strncmp(x[1], "veh_glass_", 10) && nGL < 8) { snprintf(GL_NAME[nGL], 32, "%s", x[1] + 10); GL_ON[nGL++] = atoi(x[2]); } }
    rewind(f);   /* the glass loop above read to the end (D215) */
    nPN = 0; while (fgets(l, sizeof l, f)) { int n = split(l, x, 10); if (n >= 5 && !strcmp(x[0], "PANEL") && nPN < 32) { snprintf(PN_M[nPN], 32, "%s", x[1]); PN_F[nPN] = atoi(x[2]); PN_R[nPN] = atoi(x[3]); PN_H[nPN] = atoi(x[4]); PN_FL[nPN] = n >= 6 ? atoi(x[5]) : nPN; nPN++; } }
    rewind(f);
    int sn = bt_slot("car_body"), st = bt_slot("car_top"), sg = bt_slot("car_glass"), sp = bt_slot("car_panel"); if (!sn) sn = slot_by_name("planks"); if (!sn) sn = 1; if (!st) st = sn;   /* D204: the textured tiles of building_tiles.pdl (red body, dark roof); planks when a rules folder has none */
    while (fgets(l, sizeof l, f)) { int n = split(l, x, 10); if (n < 5 || strcmp(x[0], "MODEL")) continue; int L = atoi(x[2]), W = atoi(x[3]), H = atoi(x[4]);
        for (int i = 0; i < nv; i++) if (!strcmp(V[i].model, x[1])) { int fx = V[i].dir == 'e' ? 1 : V[i].dir == 'w' ? -1 : 0, fz = V[i].dir == 's' ? 1 : V[i].dir == 'n' ? -1 : 0;
            for (int ff = 0; ff < L; ff++) for (int rr = 0; rr < W; rr++) for (int hh = 0; hh < H; hh++) { int cx = V[i].x + ff * fx - rr * fz, cz = V[i].z + ff * fz + rr * fx; ve_set(cx, V[i].y + hh, cz, (panel_at(V[i].model, ff, rr, hh) ? (sp ? sp : sn) : ((sg && glass_flag(V[i].model) && hh == H - 1 && (ff == 0 || ff == L - 2 || ((rr == 0 || rr == W - 1) && ff == 1)))) ? sg : sn));   /* D206 (2026-12-01): the back window (ff 0), the windshield (ff L-2) and the side windows (the outer columns at ff 1) of the cab are car_glass; the roof (the middle column at ff 1) and the nose stay body (D207: the car is 3 wide) */
                if (H >= 2 && hh == H - 1 && ff == L - 1) for (int q = 0; q < nve; q++) if (VE[q].x == cx && VE[q].y == V[i].y + hh && VE[q].z == cz) VE[q].shape = 1;   /* the HOOD: the top cell of the nose is a slab (shape 1, D195), so the car has a lower bonnet than cabin: relative sizing through the existing shape hook */
                if (hh == 0 && cx >= 0 && cz >= 0 && cx < MAXD && cz < MAXD) { int fl, wl, dp; if (sscanf(tok[cz][cx], "%d,%d,%d", &fl, &wl, &dp) < 3) dp = 0; snprintf(tok[cz][cx], 20, "%d,%d,%d", st, sn, dp); } } } }   /* the engine draws a placed cell with its COLUMN tiles (floor = top face, wall = sides), so the car's columns get the roof and body tiles, as the building does (D182) */
    /* D205/D209 (2026-12-01): the WHEELS. The VBODY rows named wheel_* of ANY model are drawn as cells at ground level (every cell the box covers) (sixteenths of a cell, floor division), at ground height, with tile A or B by the car (x+z) parity: a quarter turn per move. No car_wheel_a/b tile = no wheel cells (the old output). */
    int sa = bt_slot("car_wheel_a"), sb = bt_slot("car_wheel_b");
    if (sa && sb) { char mn[8][32]; int mL[8], mW[8], nmd = 0;
        char wn[8][32]; long wr[8]; int nwr = 0;   /* D213: the wheel radius of each model (RULE veh_wheel_r_<model>), read first so a VBODY row may come before it */
        rewind(f); while (fgets(l, sizeof l, f)) { int n = split(l, x, 10); if (n >= 3 && !strcmp(x[0], "RULE") && !strncmp(x[1], "veh_wheel_r_", 12) && nwr < 8) { snprintf(wn[nwr], 32, "%s", x[1] + 12); wr[nwr++] = atol(x[2]); } }
        rewind(f);
        while (fgets(l, sizeof l, f)) { int n = split(l, x, 10);
            if (n >= 5 && !strcmp(x[0], "MODEL") && nmd < 8) { snprintf(mn[nmd], 32, "%s", x[1]); mL[nmd] = atoi(x[2]); mW[nmd] = atoi(x[3]); nmd++; continue; }
            if (n < 9 || strcmp(x[0], "VBODY") || strncmp(x[2], "wheel_", 6)) continue;
            int L = 0, W = 0; for (int m = 0; m < nmd; m++) if (!strcmp(mn[m], x[1])) { L = mL[m]; W = mW[m]; }
            if (!L) continue;
            int f0 = atoi(x[3]), r0 = atoi(x[4]), f1 = atoi(x[6]), r1 = atoi(x[7]);
            #define FDIV16(v) ((v) >= 0 ? (v) / 16 : ((v) - 15) / 16)
            int fa = FDIV16(f0), fb = FDIV16(f1 - 1), ra = FDIV16(r0), rb = FDIV16(r1 - 1);
            for (int i = 0; i < nv; i++) { if (strcmp(V[i].model, x[1])) continue;
                int fx = V[i].dir == 'e' ? 1 : V[i].dir == 'w' ? -1 : 0, fz = V[i].dir == 's' ? 1 : V[i].dir == 'n' ? -1 : 0;
                int slot = ((V[i].x + V[i].z) & 1) ? sb : sa;   /* no drive yet: the parity pattern (the old view) */
                long rr_um = 0; for (int q = 0; q < nwr; q++) if (!strcmp(wn[q], V[i].model)) rr_um = wr[q];
                long circ = 2L * 314159 * rr_um / 100000;   /* D213: a drive with a known radius turns the tread each QUARTER turn (odo / (circumference / 4)) */
                if (V[i].odo > 0 && circ > 0) slot = ((V[i].odo * 4 / circ) & 1) ? sb : sa;
                for (int ff = fa; ff <= fb; ff++) for (int rr = ra; rr <= rb; rr++) { /* D209: a wheel is any wheel_* box of any model: drawn wherever it sits (outside the body for a car, under the body for a bike or a plane gear) */
                    ve_set(V[i].x + ff * fx - rr * fz, V[i].y, V[i].z + ff * fz + rr * fx, slot); } } } }
    fclose(f);
}
static void scan_bdoors(const char *p) { FILE *f = fopen(p, "r"); char l[512], *x[10]; if (!f) return; while (fgets(l, sizeof l, f)) { int n = split(l, x, 10); if (n >= 6 && !strcmp(x[0], "BDOOR") && nbdr < MAXBDR) { BDR[nbdr][0] = atoi(x[2]); BDR[nbdr][1] = atoi(x[3]); BDR[nbdr][2] = atoi(x[4]); BDR[nbdr][3] = !strcmp(x[5], "open"); nbdr++; } } fclose(f); }
static void fold_bdoors(void) { for (int r = 0; r < nbdr; r++) { int i = dc_find(BDR[r][0], BDR[r][1], BDR[r][2]); if (i < 0) continue; int o = BDR[r][3]; DCO[i] = (char)o;
    for (int yy = BDR[r][1] + 1, j; (j = dc_find(BDR[r][0], yy, BDR[r][2])) >= 0; yy++) DCO[j] = (char)o; for (int yy = BDR[r][1] - 1, j; (j = dc_find(BDR[r][0], yy, BDR[r][2])) >= 0; yy--) DCO[j] = (char)o; } }
static int door_open_at(int x, int y, int z) { int i = ndc ? dc_find(x, y, z) : -1; return i >= 0 && DCO[i]; }
static struct { char kind[NM], name[NM]; } AL[MAXBT]; static int nal;   /* ALIAS|kind|tilename rows of building_tiles.pdl: a building kind drawn with one of the island's own textured tiles (no painting) */
static int bt_slot(const char *kind) { for (int i = 0; i < nbt; i++) if (!strcmp(BT[i].kind, kind)) return BT[i].slot; for (int i = 0; i < nal; i++) if (!strcmp(AL[i].kind, kind)) return slot_by_name(AL[i].name); return slot_by_name(kind); }
static int apply_building(const char *vdir, const char *seed) {
    char p[1300], l[512], *x[10]; FILE *f; snprintf(p, sizeof p, "%s/building.gen.pdl", vdir); int have_bg = (f = fopen(p, "r")) != NULL;   /* D205: no building.gen.pdl no longer returns early: the car tiles (vehicle_tiles.pdl) still load, so a map with cars and no building draws the car in its own tiles, not planks */
    static struct { int x1, y1, z1, x2, y2, z2; char kind[NM]; } B[MAXBB]; int nb = 0;
    int have_tr = 0;   /* D238: trees.gen.pdl from the same folder: extra BUILD boxes appended after the building boxes; D239: ore.gen.pdl after the trees; either file activates the layer */
    for (int bi = 0; bi < 3; bi++) {
        if (bi) { snprintf(p, sizeof p, "%s/%s", vdir, bi == 1 ? "trees.gen.pdl" : "ore.gen.pdl"); f = fopen(p, "r"); have_tr |= (f != NULL); }
        if (f) while (fgets(l, sizeof l, f)) { int n = split(l, x, 10);
            if (n == 5 && !strcmp(x[0], "SHAPE") && nshp < 512) { SHP[nshp][0] = atoi(x[1]); SHP[nshp][1] = atoi(x[2]); SHP[nshp][2] = atoi(x[3]); SHP[nshp++][3] = atoi(x[4]); }
            if (n == 4 && !strcmp(x[0], "DOOR") && ndc < 64) { DC[ndc][0] = atoi(x[1]); DC[ndc][1] = atoi(x[2]); DC[ndc][2] = atoi(x[3]); DCO[ndc++] = 0; }
            if (n >= 8 && !strcmp(x[0], "BUILD")) { if (nb >= MAXBB) { fclose(f); fprintf(stderr, "building: more than %d BUILD rows\n", MAXBB); return 4; }
                int a[6]; for (int k = 0; k < 6; k++) a[k] = atoi(x[1 + k]); B[nb].x1 = a[0] < a[3] ? a[0] : a[3]; B[nb].x2 = a[0] < a[3] ? a[3] : a[0]; B[nb].y1 = a[1] < a[4] ? a[1] : a[4]; B[nb].y2 = a[1] < a[4] ? a[4] : a[1];
                B[nb].z1 = a[2] < a[5] ? a[2] : a[5]; B[nb].z2 = a[2] < a[5] ? a[5] : a[2]; snprintf(B[nb++].kind, NM, "%s", x[7]); } }
        if (f) fclose(f);
    }
    bld_active = have_bg || have_tr; fold_bdoors();
    for (int tp = 0; tp < 2; tp++) {   /* D204: the SAME TILE/ALIAS grammar from a second optional file, vehicle_tiles.pdl (the car's body and roof); a house without it behaves byte for byte as before */
    snprintf(p, sizeof p, "%s/%s", vdir, tp ? "vehicle_tiles.pdl" : "building_tiles.pdl");
    if ((f = fopen(p, "r"))) { while (fgets(l, sizeof l, f)) { int n = split(l, x, 10);
        if (n >= 2 && !strcmp(x[0], "WALLTILE") && nwt < 8) snprintf(WT[nwt++], NM, "%s", x[1]); else if (n >= 2 && !strcmp(x[0], "COLUMN_WALL") && !strcmp(x[1], "dominant")) colwall_dom = 1;
        if (n >= 3 && !strcmp(x[0], "ALIAS") && nal < MAXBT) { snprintf(AL[nal].kind, NM, "%s", x[1]); snprintf(AL[nal++].name, NM, "%s", x[2]); }
        if (n == 4 && !strcmp(x[0], "TILE") && !strncmp(x[3], "file:", 5) && nbt < MAXBT) { snprintf(BT[nbt].kind, NM, "%s", x[1]); BT[nbt].slot = atoi(x[2]); snprintf(BT[nbt].file, NM, "%s", x[3] + 5); BT[nbt].r = BT[nbt].g = BT[nbt].b = BT[nbt].a = -1; nbt++; }
        if (n >= 6 && !strcmp(x[0], "TILE") && nbt < MAXBT) { snprintf(BT[nbt].kind, NM, "%s", x[1]); BT[nbt].slot = atoi(x[2]); BT[nbt].r = atoi(x[3]); BT[nbt].g = atoi(x[4]); BT[nbt].b = atoi(x[5]); BT[nbt].a = n >= 7 ? atoi(x[6]) : 255; nbt++; } } fclose(f); } }
    /* the atlas: the seed's bytes plus the flat tiles (the engine reads <out>/cells.rgba); the legend gets SLOT rows; the header says how many tiles there are now */
    int tpx = 16, cols = 16, tiles = 0; { char *s;
        if ((s = strstr(cells_head, "tile_px="))) tpx = atoi(s + 8); if ((s = strstr(cells_head, "atlas_cols="))) cols = atoi(s + 11); if ((s = strstr(cells_head, "atlas_tiles="))) tiles = atoi(s + 12); }
    snprintf(p, sizeof p, "%s/cells.rgba", seed); atlas_out = (unsigned char *)slurp(p, &atlas_out_n); if (!atlas_out || tpx < 1 || cols < 1) return 3;
    int arows = (int)(atlas_out_n / ((size_t)cols * (size_t)tpx * 4)) / tpx, maxslot = tiles - 1;
    snprintf(p, sizeof p, "%s/legend.txt", seed); size_t ll; char *lg = slurp(p, &ll); if (!lg) return 3; legend_out = malloc(ll + 200 * MAXBT + 1); memcpy(legend_out, lg, ll); legend_out_n = ll; free(lg);
    if (legend_out_n && legend_out[legend_out_n - 1] != '\n') legend_out[legend_out_n++] = '\n';
    for (int i = 0; i < nbt; i++) { int sl = BT[i].slot; if (sl < 1 || sl >= arows * cols) { fprintf(stderr, "building: tile %s slot %d is outside the atlas (%d tiles)\n", BT[i].kind, sl, arows * cols); return 4; }
        unsigned char *tex = NULL; if (BT[i].file[0]) { size_t tn; snprintf(p, sizeof p, "%s/%s", vdir, BT[i].file); tex = (unsigned char *)slurp(p, &tn); if (!tex || tn != (size_t)tpx * (size_t)tpx * 4) { fprintf(stderr, "building: tile %s texture %s is missing or not %dx%d RGBA (%d bytes)\n", BT[i].kind, BT[i].file, tpx, tpx, tpx * tpx * 4); free(tex); return 4; } }
        for (int py = 0; py < tpx; py++) for (int px = 0; px < tpx; px++) { size_t o = ((size_t)((sl / cols) * tpx + py) * (size_t)cols * (size_t)tpx + (size_t)(sl % cols) * (size_t)tpx + (size_t)px) * 4;
            if (tex) memcpy(atlas_out + o, tex + ((size_t)py * (size_t)tpx + (size_t)px) * 4, 4); else { atlas_out[o] = (unsigned char)BT[i].r; atlas_out[o + 1] = (unsigned char)BT[i].g; atlas_out[o + 2] = (unsigned char)BT[i].b; atlas_out[o + 3] = (unsigned char)BT[i].a; } }
        free(tex);
        if (!slot_by_name(BT[i].kind) && slot_of_name_n < 64) { snprintf(SL[slot_of_name_n].name, NM, "%s", BT[i].kind); SL[slot_of_name_n++].slot = sl;
            if (BT[i].file[0]) legend_out_n += (size_t)snprintf(legend_out + legend_out_n, 200, "SLOT | %d | %s | texture %s (building_tiles.pdl, D193)\n", sl, BT[i].kind, BT[i].file); else legend_out_n += (size_t)snprintf(legend_out + legend_out_n, 200, "SLOT | %d | %s | flat colour %d %d %d %d (building_tiles.pdl, D182)\n", sl, BT[i].kind, BT[i].r, BT[i].g, BT[i].b, BT[i].a); }
        if (sl > maxslot) maxslot = sl; }
    if (maxslot + 1 > tiles) { char *s = strstr(cells_head, "atlas_tiles="), *e = s ? strchr(s, '\n') : NULL; if (!s || !e) return 4; char *nh = malloc(cells_head_len + 16); size_t pre = (size_t)(s - cells_head);
        memcpy(nh, cells_head, pre); size_t k = pre + (size_t)sprintf(nh + pre, "atlas_tiles=%d", maxslot + 1); strcpy(nh + k, e); free(cells_head); cells_head = nh; cells_head_len = strlen(nh); }
    if (!nb) return 0;
    int x0 = 1 << 30, y0 = x0, z0 = x0, x1 = -x0, y1 = x1, z1 = x1;
    for (int i = 0; i < nb; i++) { if (B[i].x1 < x0) x0 = B[i].x1; if (B[i].y1 < y0) y0 = B[i].y1; if (B[i].z1 < z0) z0 = B[i].z1; if (B[i].x2 > x1) x1 = B[i].x2; if (B[i].y2 > y1) y1 = B[i].y2; if (B[i].z2 > z1) z1 = B[i].z2; }
    long dx = x1 - x0 + 1L, dy = y1 - y0 + 1L, dz = z1 - z0 + 1L; if (dx > 256 || dy > 256 || dz > 256 || dx * dy * dz > (1L << 21)) { fprintf(stderr, "building: bounding box %ldx%ldx%ld is too large\n", dx, dy, dz); return 4; }
    if (x0 < 0 || z0 < 0 || x1 >= W || z1 >= Hh) { fprintf(stderr, "building: the footprint (%d..%d, %d..%d) is outside the %dx%d desk\n", x0, x1, z0, z1, W, Hh); return 4; }
    unsigned char *g = malloc((size_t)(dx * dy * dz)); char kn[32][NM]; int nk = 1; snprintf(kn[0], NM, "air"); if (!g) return 5; memset(g, 0xFF, (size_t)(dx * dy * dz));   /* 255 = no box touched the cell: it is left alone (only an explicit `air` box carves) */
    for (int i = 0; i < nb; i++) { int k = -1; for (int j = 0; j < nk; j++) if (!strcmp(kn[j], B[i].kind)) k = j; if (k < 0) { if (nk >= 32) { free(g); return 4; } snprintf(kn[nk], NM, "%s", B[i].kind); k = nk++; }
        for (int xx = B[i].x1; xx <= B[i].x2; xx++) for (int yy = B[i].y1; yy <= B[i].y2; yy++) for (int zz = B[i].z1; zz <= B[i].z2; zz++) g[((long)(xx - x0) * dy + (yy - y0)) * dz + (zz - z0)] = (unsigned char)k; }
    for (int k = 1; k < nk; k++) if (!bt_slot(kn[k])) { fprintf(stderr, "building: kind %s has no atlas tile (no SLOT in the legend, no TILE row)\n", kn[k]); free(g); return 4; }
    int gcnt[64] = {0}, gwall = 0;   /* the building-wide wall material count (COLUMN_WALL|dominant) */
    if (colwall_dom) { for (long q = 0; q < dx * dy * dz; q++) { int k = g[q]; if (k == 0 || k == 255) continue; int w = 0; for (int j = 0; j < nwt; j++) if (!strcmp(WT[j], kn[k])) w = 1; int sl = bt_slot(kn[k]); if (w && sl > 0 && sl < 64) gcnt[sl]++; }
        int best = 0; for (int s = 1; s < 64; s++) if (gcnt[s] > best) { best = gcnt[s]; gwall = s; } }
    for (int xx = x0; xx <= x1; xx++) for (int zz = z0; zz <= z1; zz++) {
        int top = (glyph[zz][xx] != '.' && gh_ok[(unsigned char)glyph[zz][xx]]) ? gh[(unsigned char)glyph[zz][xx]] - 1 + shift : -(1 << 20); int cnt[64] = {0}, topslot = 0;
        for (int yy = y0; yy <= y1; yy++) { int k = g[((long)(xx - x0) * dy + (yy - y0)) * dz + (zz - z0)]; if (k == 255 || door_open_at(xx, yy, zz)) continue;
            if (!k) { if (yy <= top) { ve_set(xx, yy, zz, 0); bld_carves++; } continue; }
            int sl = bt_slot(kn[k]); bld_solid++; topslot = sl; if (sl >= 0 && sl < 64) cnt[sl]++; if (yy > top) { ve_set(xx, yy, zz, sl); bld_rows++; for (int q = 0; q < nshp; q++) if (SHP[q][0] == xx && SHP[q][1] == yy && SHP[q][2] == zz) for (int v = 0; v < nve; v++) if (VE[v].x == xx && VE[v].y == yy && VE[v].z == zz) VE[v].shape = SHP[q][3]; } }
        if (topslot) { int wall = topslot, best = 0, fl, wl, dp; for (int s = 1; s < 64; s++) if (cnt[s] > best) { best = cnt[s]; wall = s; } if (colwall_dom && gwall) { int isw = 0; for (int j = 0; j < nwt; j++) if (bt_slot(WT[j]) == wall) isw = 1; if (isw) wall = gwall; }   /* only a column whose own winner is wall material (a stair column stays stair) */
            if (sscanf(tok[zz][xx], "%d,%d,%d", &fl, &wl, &dp) < 3) dp = 0; snprintf(tok[zz][xx], 20, "%d,%d,%d", topslot, wall, dp); bld_cols++; } }
    free(g); return 0;
}
static int fold_ledger(const char *p) {
    FILE *f = fopen(p, "r"); if (!f) return 3; char l[512], *x[10];
    while (fgets(l, sizeof l, f)) { int n = split(l, x, 10);
        if (n >= 4 && !strcmp(x[0], "DROP") && lastact == 1 && !lastdrop[0]) snprintf(lastdrop, sizeof lastdrop, "%s", x[2]);
        if (n >= 5 && !strcmp(x[0], "MOVE")) { Act *a = act(x[1]); if (!a) continue; lastact = 0; int nx = atoi(x[2]), ny = atoi(x[3]), nz = atoi(x[4]);
            if (!a->has) { a->sx = nx; a->sy = ny; a->sz = nz; } else { int dx = nx - a->x, dz = nz - a->z;
                if (dx || dz) { char d = abs(dx) >= abs(dz) ? (dx > 0 ? 'e' : 'w') : (dz > 0 ? 's' : 'n'); int c = dir_code(d); if (c >= 0) a->dir = c; }
                if (ny != a->y) snprintf(a->last, sizeof a->last, "MOVE_LEVEL"); else { a->ground++; snprintf(a->last, sizeof a->last, (a->ground & 1) ? "MOVE_ODD" : "MOVE_EVEN"); } }
            a->x = nx; a->y = ny; a->z = nz; a->has = 1; }
        else if (n >= 3 && !strcmp(x[0], "FACE")) { Act *a = act(x[1]); lastact = 0; if (a) { int c = dir_code(x[2][0]); if (c >= 0) a->dir = c; snprintf(a->last, sizeof a->last, "FACE"); } }
        else if (n >= 5 && !strcmp(x[0], "SPAWNPOINT")) { Act *a = act(x[1]); if (a) { a->sx = atoi(x[2]); a->sy = atoi(x[3]); a->sz = atoi(x[4]); } }
        else if (n >= 3 && !strcmp(x[0], "RESET")) { Act *a = act(x[1]); lastact = 0; if (a && a->has) { a->x = a->sx; a->y = a->sy; a->z = a->sz; snprintf(a->last, sizeof a->last, "RESET"); } }
        /* 2026-12-01 (elevator ride): VENTER puts the actor in a cab (the rig follows the cab), VEXIT takes it out, LAND puts it on a
         * cell (the exit's landing row). VSPAWN and VPOS keep the cab's own position. Before this, the ride left Asa at the door. */
        else if (n >= 4 && !strcmp(x[0], "VENTER")) { Act *a = act(x[1]); if (a) snprintf(a->ride, sizeof a->ride, "%s", x[2]); lastact = 0; }
        else if (n >= 3 && !strcmp(x[0], "VEXIT")) { Act *a = act(x[1]); if (a) a->ride[0] = 0; lastact = 0; }
        else if (n >= 5 && !strcmp(x[0], "LAND")) { Act *a = act(x[1]); if (a) { a->x = atoi(x[2]); a->y = atoi(x[3]); a->z = atoi(x[4]); a->has = 1; a->ride[0] = 0; a->last[0] = 0; } lastact = 0; }
        else if (n >= 6 && (!strcmp(x[0], "VSPAWN") || !strcmp(x[0], "VPOS"))) { CabPos *c = cab_at(x[1], 1); if (c && !strcmp(x[0], "VSPAWN") && n >= 7) { c->x = atoi(x[3]); c->y = atoi(x[4]); c->z = atoi(x[5]); } else if (c) { c->x = atoi(x[2]); c->y = atoi(x[3]); c->z = atoi(x[4]); } }
        else if (n >= 8 && !strcmp(x[0], "DAMAGE")) { Act *a = act(x[1]); if (a) snprintf(a->last, sizeof a->last, "DAMAGE"); dm_set(atoi(x[3]), atoi(x[5]), atoi(x[7])); lastact = 0; }
        else if (n >= 8 && !strcmp(x[0], "HIT")) { dm_set(atoi(x[3]), atoi(x[5]), atoi(x[7])); lastact = 0; }
        else if (n >= 6 && !strcmp(x[0], "SHOT")) { Act *a = act(x[1]); if (a && pose_of("DAMAGE") >= 0) snprintf(a->last, sizeof a->last, "DAMAGE"); lastact = 0; }
        else if (n >= 7 && !strcmp(x[0], "IGNITE")) paint_kind(atoi(x[3]), atoi(x[4]), atoi(x[5]), "fire");
        else if (n >= 5 && !strcmp(x[0], "SPREAD")) paint_kind(atoi(x[1]), atoi(x[2]), atoi(x[3]), "fire");
        else if (n >= 5 && !strcmp(x[0], "BURNOUT")) { dm_clear(atoi(x[1]), atoi(x[3])); paint_kind(atoi(x[1]), atoi(x[2]), atoi(x[3]), x[4]); }
        else if (n >= 7 && !strcmp(x[0], "EXTING")) paint_kind(atoi(x[3]), atoi(x[4]), atoi(x[5]), x[6]);
        else if (n >= 8 && !strcmp(x[0], "WATER")) paint_kind(atoi(x[3]), atoi(x[4]), atoi(x[5]), x[6]);
        else if (n >= 6 && !strcmp(x[0], "FLOW")) paint_kind(atoi(x[1]), atoi(x[2]), atoi(x[3]), x[4]);
        else if (n >= 4 && !strcmp(x[0], "DRY")) de_rm(atoi(x[1]), atoi(x[2]), atoi(x[3]));
        else if (n >= 6 && !strcmp(x[0], "MINE")) { Act *a = act(x[1]); if (a) snprintf(a->last, sizeof a->last, "MINE"); dm_clear(atoi(x[2]), atoi(x[4])); de_rm(atoi(x[2]), atoi(x[3]), atoi(x[4])); lastact = 1; lastx = atoi(x[2]); lastz = atoi(x[4]); lastdrop[0] = 0; if (strcmp(x[5], "torch")) edit_col(atoi(x[2]), atoi(x[4]), atoi(x[3]), 1, ""); }   /* D239: a torch is a thin event (torch:<level>), never a column block */
        else if (n >= 6 && !strcmp(x[0], "PLACE")) { Act *a = act(x[1]); if (a) snprintf(a->last, sizeof a->last, "PLACE"); dm_clear(atoi(x[3]), atoi(x[5])); de_rm(atoi(x[3]), atoi(x[4]), atoi(x[5])); lastact = 0; if (strcmp(x[2], "torch")) edit_col(atoi(x[3]), atoi(x[5]), atoi(x[4]), 0, x[2]); } }
    fclose(f); return 0;
}
int main(int argc, char **argv) {
    int idle = 0, nomarker = 0, np = 0, ncloud = 0, skyl = 0; const char *pa[8], *cl_op = NULL, *cl_dir = NULL, *gy_op = NULL, *gy_rules = NULL, *gy_led = NULL, *an_op = NULL, *an_pdl = NULL, *an_led = NULL, *li_op = NULL, *li_dir = NULL, *li_led = NULL;
    for (int i = 1; i < argc; i++) { if (!strcmp(argv[i], "--idle")) idle = 1; else if (!strcmp(argv[i], "--no-marker")) nomarker = 1; else if (!strcmp(argv[i], "--animals") && i + 3 < argc) { an_op = argv[i + 1]; an_pdl = argv[i + 2]; an_led = argv[i + 3]; i += 3; } else if (!strcmp(argv[i], "--lights") && i + 3 < argc) { li_op = argv[i + 1]; li_dir = argv[i + 2]; li_led = argv[i + 3]; i += 3; } else if (!strcmp(argv[i], "--gym") && i + 3 < argc) { gy_op = argv[i + 1]; gy_rules = argv[i + 2]; gy_led = argv[i + 3]; i += 3; } else if (!strcmp(argv[i], "--sky-layers") && i + 2 < argc) { cl_op = argv[i + 1]; cl_dir = argv[i + 2]; skyl = 1; i += 2; } else if (!strcmp(argv[i], "--clouds") && i + 3 < argc) { cl_op = argv[i + 1]; cl_dir = argv[i + 2]; ncloud = atoi(argv[i + 3]); i += 3; } else if (np < 8) pa[np++] = argv[i]; }
    if (np != 6 || strcmp(pa[0], "project")) { fprintf(stderr, "usage: rmmc_project_op project <seed_dir> <out_dir> <ledger> <pose.pdl> <terrain.heightmap> [--idle] [--no-marker]\n"); return 2; }
    const char *seed = pa[1], *out = pa[2]; int r;
    if ((r = load_pose(pa[4]))) { fprintf(stderr, "bad pose file\n"); return r; } if ((r = load_heightmap_shift(pa[5]))) { fprintf(stderr, "bad heightmap (no META shift)\n"); return r; }
    if ((r = load_seed(seed))) { fprintf(stderr, "bad seed desk %s\n", seed); return r; }
    scan_bdoors(pa[3]);   /* D183: the open doors, before the building is drawn */
    { char vd[1300]; snprintf(vd, sizeof vd, "%s", pa[5]); char *sl = strrchr(vd, '/'); if (sl) *sl = 0; else snprintf(vd, sizeof vd, ".");   /* the vox data folder = the heightmap's folder (building.gen.pdl lives there, D182) */
      if ((r = apply_building(vd, seed))) { fprintf(stderr, "building layer refused (%d)\n", r); return r; } }
    if ((r = fold_ledger(pa[3]))) { fprintf(stderr, "cannot read ledger\n"); return r; }
    draw_vehicles(pa[3], pa[5]);   /* D203: cars of the ledger as footprint cells */
    if (ve_over) { fprintf(stderr, "refused: more than %d voxedit rows; nothing written (raise MAXVE here and BV_VOXEDIT_MAX in bv_render_3d.c together)\n", MAXVE); return 6; }
    char p[1300], q[1300]; mkdir(out, 0775);
    { const char *sup[] = { "extrusion.pdl", "legend.txt", "cells.rgba", "skin.txt" }; for (int i = 0; i < 4; i++) { snprintf(p, sizeof p, "%s/%s", seed, sup[i]); snprintf(q, sizeof q, "%s/%s", out, sup[i]); if ((r = copy_if_differs(p, q))) return r; } }
    { DIR *d = opendir(seed); struct dirent *e; if (d) { while ((e = readdir(d))) if (!strncmp(e->d_name, "rig_", 4) || !strncmp(e->d_name, "sprite_", 7)) { snprintf(p, sizeof p, "%s/%s", seed, e->d_name); snprintf(q, sizeof q, "%s/%s", out, e->d_name); if ((r = copy_if_differs(p, q))) { closedir(d); return r; } } closedir(d); } }
    if (bld_active) { snprintf(p, sizeof p, "%s/cells.rgba", out); size_t on; char *od = slurp(p, &on); if (!od || on != atlas_out_n || memcmp(od, atlas_out, on)) { if (write_atomic(p, atlas_out, atlas_out_n)) return 5; } free(od);
        snprintf(p, sizeof p, "%s/legend.txt", out); od = slurp(p, &on); if (!od || on != legend_out_n || memcmp(od, legend_out, on)) { if (write_atomic(p, legend_out, legend_out_n)) return 5; } free(od);
        printf("building rows=%d carves=%d solid=%d columns=%d tiles=%d\n", bld_rows, bld_carves, bld_solid, bld_cols, nbt); }
    size_t cap = (size_t)W * Hh * 20 + cells_head_len + 64; char *cb = malloc(cap), *mb = malloc((size_t)(W + 1) * Hh + 1); if (!cb || !mb) return 5; size_t cn = 0, mn = 0;
    memcpy(cb, cells_head, cells_head_len); cn = cells_head_len;
    for (int z = 0; z < Hh; z++) { for (int xx = 0; xx < W; xx++) { if (xx) cb[cn++] = ' '; size_t k = strlen(tok[z][xx]); memcpy(cb + cn, tok[z][xx], k); cn += k; mb[mn++] = glyph[z][xx]; } cb[cn++] = '\n'; mb[mn++] = '\n'; }
    char *ev = malloc(strlen(seed_events) + 64 * MAXA + 100 * (66 + MAXDE) + 100 * (size_t)(ncloud > 0 ? ncloud : 0) + 800 + 64 + 64 * 140 + 16 * 80);   /* + room for 64 animal rows (animal_op keeps at most 64) and 8 light rows (lights keeps at most 8) */ size_t en = 0; int projected = 0, lastpat = -1;
    for (char *s = seed_events; *s; ) { char *e = strchr(s, '\n'); size_t len = e ? (size_t)(e - s) : strlen(s); char ln[512]; if (len >= sizeof ln) len = sizeof ln - 1; memcpy(ln, s, len); ln[len] = 0; s += len + (e ? 1 : 0); if (!ln[0]) continue;
        int ex, ey, cr, cg, cb2, fl, dir, pat; char nm[NM] = "";
        if (sscanf(ln, "%d %d %d %d %d %31s %d %d %d", &ex, &ey, &cr, &cg, &cb2, nm, &fl, &dir, &pat) == 9 && !strncmp(nm, "rig:", 4)) {
            Act *a = NULL; for (int i = 0; i < na; i++) if (!strcmp(A[i].name, nm + 4)) a = &A[i];
            if (a && a->has) { const CabPos *cp = a->ride[0] ? cab_find(a->ride) : NULL;
                if (cp) { ex = cp->x; ey = cp->z; fl = cp->y - shift; }   /* 2026-12-01: a rider is drawn at the cab's cell and level (a cab floor is not a ground cell, so no solid test) */
                else { ex = a->x; ey = a->z; { int Hc = gh[(unsigned char)glyph[a->z][a->x]]; fl = (a->y > Hc + shift && ve_solid(a->x, a->y - 1, a->z)) ? a->y - shift : 0; } }   /* D184: field 7 = the standing LEVEL (vox y - shift) when the actor stands above its ground column ON a placed block (a tread, a slab, the roof); 0 = on the ground or over air (a mined column), the old row byte for byte. The engine (bv_render_3d.c, rig events) lifts the figure to that level */
            if (a->dir >= 0) dir = a->dir; int pt = pose_of(idle ? "IDLE" : (a->last[0] ? a->last : "FACE")); if (pt < 0) { fprintf(stderr, "pose.pdl has no row for %s\n", a->last); return 4; } pat = pt; projected++; lastpat = pat; }
            else if (idle) { int pt = pose_of("IDLE"); if (pt >= 0) pat = pt; }
            en += (size_t)snprintf(ev + en, 200, "%d %d %d %d %d %s %d %d %d\n", ex, ey, cr, cg, cb2, nm, fl, dir, pat); }
        else en += (size_t)snprintf(ev + en, 600, "%s\n", ln); }
    for (int i = 0; i < ndm; i++) { int st = DM[i].prog < 1 ? 1 : DM[i].prog > 3 ? 3 : DM[i].prog; en += (size_t)snprintf(ev + en, 100, "%d %d 34 26 22 crack:%d 0 2 0\n", DM[i].x, DM[i].z, st); }
    for (int i = 0; i < nde; i++) { int fr = DE[i].name[0] == 'f', fc = DE[i].name[0] == 'c'; en += (size_t)snprintf(ev + en, 100, "%d %d %d %d %d %s:%d 0 2 %d\n", DE[i].x, DE[i].z, fr ? 240 : fc ? 30 : 60, fr ? 128 : fc ? 30 : 110, fr ? 28 : fc ? 34 : 214, DE[i].name, DE[i].y - shift, DE[i].lvl); }
    if (!idle && lastact == 1 && lastdrop[0] && lastx >= 0) { int sl = slot_by_name(lastdrop), cr = 130, cg = 100, cbb = 70; if (sl) tile_avg(seed, sl, &cr, &cg, &cbb); en += (size_t)snprintf(ev + en, 100, "%d %d %d %d %d item:%s 0 2 0\n", lastx, lastz, cr, cg, cbb, lastdrop); en += (size_t)snprintf(ev + en, 100, "%d %d %d %d %d chip:6 0 2 0\n", lastx, lastz, cr, cg, cbb); }
    if (cl_op && cl_dir && ncloud > 0) {   /* D225: the n clumps of the floating cloud layer nearest the first actor (the camera follows it), one `cloud:<w>:<d>:<h>` event each, white; vox_op clouds is read only and writes no ledger row. The engine holds 128 boxes, so n stays small */
        int ccx = 108, ccz = 78; for (int i = 0; i < na; i++) if (A[i].has) { ccx = A[i].x; ccz = A[i].z; break; }
        char cmd[3000]; snprintf(cmd, sizeof cmd, "'%s' clouds '%s' '%s' %d %d %d", cl_op, cl_dir, pa[3], ccx, ccz, ncloud > 64 ? 64 : ncloud); FILE *cp = popen(cmd, "r");
        if (cp) { char cl[256]; while (fgets(cl, sizeof cl, cp)) { char nmx[NM]; int cy, cx0, cz0, cw, cd, dd; if (sscanf(cl, "CLOUD %31s %d %d %d %d %d %d", nmx, &cy, &cx0, &cz0, &cw, &cd, &dd) == 7) en += (size_t)snprintf(ev + en, 100, "%d %d 255 255 255 cloud:%d:%d:1:%d 0 0 0\n", cx0, cz0, cw, cd, cy - shift); } pclose(cp); } }
    if (skyl && cl_op && cl_dir) {   /* D226: ONE `skylayer:<level>:<thickness>:<clump>:<pct>:<seed>:<w>:<d>` event row per LAYER row of kind cloud over any column (vox_op skyrows, read only, no ledger row). The engine draws the slab in its fragment shader: no box, no model, so the 128-box budget is untouched. A layer over land or water only is NOT drawn by the shader (it has no height map): it is skipped here and said on stderr. */
        char cmd[3000]; snprintf(cmd, sizeof cmd, "'%s' skyrows '%s' '%s'", cl_op, cl_dir, pa[3]); FILE *cp = popen(cmd, "r");
        if (cp) { char cl[300]; while (fgets(cl, sizeof cl, cp)) { char nmx[NM], kd[NM], ov[16]; int y, pct, seed, cw, mw, md, th = 1, lk = 0; int ns = sscanf(cl, "SKY %d %31s %31s %d %d %d %15s %d %d %d %d", &y, nmx, kd, &pct, &seed, &cw, ov, &mw, &md, &th, &lk); if (ns < 9 || strcmp(kd, "cloud")) continue;   /* 9 fields = an old row (thickness 1, puffy); 11 = D227 kinds */
                if (strcmp(ov, "any")) { fprintf(stderr, "sky layer %s skipped: over=%s (the shader draws over=any only)\n", nmx, ov); continue; }
                en += (size_t)snprintf(ev + en, 140, "0 0 255 255 255 skylayer:%d:%d:%d:%d:%d:%d:%d:%d 0 0 0\n", y - shift, th, cw, pct, seed, mw, md, lk); } pclose(cp); } }
    if (gy_op && gy_rules && gy_led) {   /* D229: the gym machine. gym_op scene (read only) prints the events rows of the lever built in the gym ledger; only the machine: row is taken here (the actor is the ordinary Asa row, who must WALK onto the plate: board checks it). No ledger row is written. */
        char cmd[3000]; snprintf(cmd, sizeof cmd, "'%s' '%s' '%s' scene 2>/dev/null", gy_op, gy_rules, gy_led); FILE *gp = popen(cmd, "r");
        if (gp) { char gl[200]; while (fgets(gl, sizeof gl, gp)) if (strstr(gl, " machine:")) { size_t gn = strlen(gl); if (gn < 190) en += (size_t)snprintf(ev + en, 200, "%s", gl); } pclose(gp); } }
    if (an_op && an_pdl && an_led) {   /* D233: the passive animals. animal_op state <turn> (read only) lists each animal with its DERIVED cell; the turn is the game ledger's (vox_op status). Only ALIVE animals become an `animal:<kind>:<hp>:0:0` event row; the engine draws the boxes. No ledger row is written. */
        int turn = 0; if (cl_op && cl_dir) { char tc[3000]; snprintf(tc, sizeof tc, "'%s' status '%s' '%s' 2>/dev/null", cl_op, cl_dir, pa[3]); FILE *tp = popen(tc, "r"); if (tp) { char tl[200]; if (fgets(tl, sizeof tl, tp)) { char *q = strstr(tl, "turn="); if (q) turn = atoi(q + 5); } pclose(tp); } }
        char cmd[3000]; snprintf(cmd, sizeof cmd, "'%s' '%s' '%s' state %d 2>/dev/null", an_op, an_pdl, an_led, turn); FILE *ap = popen(cmd, "r");
        if (ap) { char al[200]; int nan = 0; while (fgets(al, sizeof al, ap)) { char id[32], kd[24]; int ax, az, hp, dr = 0; if (sscanf(al, "%31s %23s %d %d alive=1 hp=%d dir=%d", id, kd, &ax, &az, &hp, &dr) >= 5 && nan++ < 64) { int ccol = !strcmp(kd, "chicken") ? 245 : 232; en += (size_t)snprintf(ev + en, 140, "%d %d %d %d %d animal:%s:%d:%d:0 0 0 0\n", ax, az, ccol, ccol, ccol - 8, kd, hp, dr & 3); } } pclose(ap); }
        { char sc[3000]; snprintf(sc, sizeof sc, "'%s' '%s' '%s' spawner list 0 2>/dev/null", an_op, an_pdl, an_led); FILE *sp = popen(sc, "r");   /* 2026-12-09: one `spawner` row per STANDING spawner block (animal_op spawner list); the engine draws the cage */
            if (sp) { char sl[120]; int nsp = 0; while (fgets(sl, sizeof sl, sp)) { int sx, sz; if (sscanf(sl, "spawner %d %d", &sx, &sz) == 2 && nsp++ < 8) en += (size_t)snprintf(ev + en, 80, "%d %d 70 70 84 spawner 0 0 0\n", sx, sz); } pclose(sp); } } }
/* D239, tuned by photo 2026-12-09: height y-4, radius 12 (a Minecraft torch reaches about 14) */
    if (an_pdl) {   /* 2026-12-09 PLANTS: one `plants:<per mille>:<seed>` event row from decor.pdl `PLANTS | <per mille> | <seed>` (beside animals.pdl); the shader draws the crossed grass and flower sprites (u_plants). No row = no plants, the picture is unchanged. */
        char dpp[1500]; snprintf(dpp, sizeof dpp, "%s", an_pdl); char *dsl = strrchr(dpp, '/'); if (dsl) { snprintf(dsl + 1, sizeof dpp - (size_t)(dsl + 1 - dpp), "decor.pdl"); FILE *df = fopen(dpp, "r");
            if (df) { char dl[300]; int pm, ps; while (fgets(dl, sizeof dl, df)) { if (sscanf(dl, "PLANTS | %d | %d", &pm, &ps) == 2) { en += (size_t)snprintf(ev + en, 80, "0 0 90 150 60 plants:%d:%d 0 0 0\n", pm, ps); break; } } fclose(df); } } }
#define LI_MAX 8
#define LI_FLOOR_Y 4
#define LI_RADIUS "12.0"
#define LI_RED "1.00"
#define LI_GREEN "0.78"
#define LI_BLUE "0.40"
#define LI_INTENSITY "1.20"
#define LI_HEADER "# lights.pdl: PROJECTION of the placed light sources (rmmc_project_op --lights, vox_op lights); safe to delete, regenerated every projection\n"
    if (li_op && li_dir && li_led) {   /* D239: the placed light sources. vox_op lights <vox dir> <ledger> (read only) prints one `<x> <y> <z> <level>` line per source still in the fold in changed-cell order; at most 8 lights, in helper order, become LIGHT rows in <out>/lights.pdl (x = board column, z = board row, height = y - 5). The 3D engine ignores event rows, so no `torch:` row is written. The file is always written when --lights is given, even with no sources (header only), so the engine clears stale lights as it reads it every frame. A helper failure or an empty list never fails the projection. No ledger row is written. */
        char cmd[3000]; snprintf(cmd, sizeof cmd, "'%s' lights '%s' '%s' 2>/dev/null", li_op, li_dir, li_led); FILE *lp = popen(cmd, "r");
        char lb[2048]; size_t lbn = (size_t)snprintf(lb, sizeof lb, "%s", LI_HEADER);
        if (lp) { char ll[200]; int nl = 0; while (fgets(ll, sizeof ll, lp)) { int lx, ly, lz, lv; if (sscanf(ll, "%d %d %d %d", &lx, &ly, &lz, &lv) == 4 && nl++ < LI_MAX) lbn += (size_t)snprintf(lb + lbn, sizeof lb - lbn, "LIGHT | %d | %d | %d | " LI_RADIUS " | " LI_RED " | " LI_GREEN " | " LI_BLUE " | " LI_INTENSITY "\n", lx, lz, ly - LI_FLOOR_Y), en += (size_t)snprintf(ev + en, 80, "%d %d 255 200 100 torch:%d 0 0 0\n", lx, lz, ly - shift); } pclose(lp); }
        snprintf(p, sizeof p, "%s/lights.pdl", out); if (write_atomic(p, lb, lbn)) return 5; }
    snprintf(p, sizeof p, "%s/cells.txt", out); if (write_atomic(p, cb, cn)) return 5;
    snprintf(p, sizeof p, "%s/map.txt", out); if (write_atomic(p, mb, mn)) return 5;
    snprintf(p, sizeof p, "%s/events.txt", out); if (write_atomic(p, ev, en)) return 5;
    { char *vb = malloc((size_t)nve * 48 + 1); if (!vb) return 5; size_t vn = 0; for (int i = 0; i < nve; i++) vn += (size_t)(VE[i].shape ? snprintf(vb + vn, 48, "%d %d %d %d %d\n", VE[i].x, VE[i].z, VE[i].y - shift, VE[i].slot, VE[i].shape) : snprintf(vb + vn, 48, "%d %d %d %d\n", VE[i].x, VE[i].z, VE[i].y - shift, VE[i].slot));
      snprintf(p, sizeof p, "%s/voxedit.txt", out); if (write_atomic(p, vb, vn)) { free(vb); return 5; } free(vb); }      /* D148: always written (empty = none), before the marker */
    long msz = -1;
    if (!nomarker) { snprintf(p, sizeof p, "%s/cells.marker", out); struct stat st; long old = stat(p, &st) == 0 ? (long)st.st_size : 0; msz = old % 4000 + 1; char *mk = malloc((size_t)msz); memset(mk, '1', (size_t)msz); if (write_atomic(p, mk, (size_t)msz)) return 5; free(mk); }
    printf("projected actors=%d pattern=%d marker=%ld\n", projected, lastpat, msz); free(cb); free(mb); free(ev); return 0;
}
