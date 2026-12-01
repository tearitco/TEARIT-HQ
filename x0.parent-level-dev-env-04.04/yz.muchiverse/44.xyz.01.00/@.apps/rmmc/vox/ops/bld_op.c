/* bld_op - the multi-storey building and its ascent to the roof (D179, spec D162). A NEW op beside vox_op (it edits nothing of vox_op).
 * CONFIG <data>/building.pdl (RULE|name|n, WALLKIND|name) --gen(seed)--> PROJECTION <data>/building.gen.pdl (BUILD boxes in order, later rows override, air carves;
 *   DOOR, WINDOW, STREET, ROOF, FLOORS, SEED rows). The walker ledger is the only state: intent rows SPAWN OPEN CLOSE STEP, derived row AT (n,x,y,z) written with every STEP.
 * Usage: bld_op gen <data> <seed> | stats <data> | cell <data> x y z | plan <data> <ledger> <actor>
 *        spawn <data> <ledger> <actor>        at the STREET cell      open|close <data> <ledger> <actor> x y z   (reach: next to the door)
 *        step <data> <ledger> <actor> n|e|s|w   one column (n = z-1, e = x+1, s = z+1, w = x-1); up or down one cell at most, two free cells of body
 *        ascend <data> <ledger> <actor>         BFS route to the ROOF cell, opening the door on the way, every step a STEP+AT row pair
 *        where <data> <ledger> <actor> | verify <data> <ledger> | replay <data> <ledger> <dst>
 * Exit: 0 ok, 2 usage, 3 data refused, 4 move/act refused (words say wall / closed door / reach), 9 missing file, 10 unknown actor, 14 ledger not reproducible.
 * No rand(), no clock: the seed is hashed (splitmix64). A refused verb writes nothing. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define N 64
static unsigned char G[N][N][N];
static char KN[24][24]; static int NK;
static int RULEV[32]; static char RULEN[32][24]; static int NR;
static char WK[8][24]; static int NWK;
static int DX[64], DY[64], DZ[64], ND; static int WX[64], WY[64], WZ[64], NW;
static int SX, SY, SZ, RX, RY, RZ, FLOORS; static long SEEDV;
static int ghost_open; /* planner only: a closed door counts as passable */
static int K_AIR, K_DC, K_DO, K_GROUND;

static int kind(const char *s) { for (int i = 0; i < NK; i++) if (!strcmp(KN[i], s)) return i; if (NK >= 24) exit(3); strcpy(KN[NK], s); return NK++; }
static int rule(const char *n) { for (int i = 0; i < NR; i++) if (!strcmp(RULEN[i], n)) return RULEV[i]; fprintf(stderr, "missing RULE %s\n", n); exit(9); }
static int rule_or(const char *n, int dflt) { for (int i = 0; i < NR; i++) if (!strcmp(RULEN[i], n)) return RULEV[i]; return dflt; }   /* an OPTIONAL rule (oy: lift the whole building onto land, D180); absent = 0 so every old output is byte-identical */
static uint64_t mix(uint64_t z) { z += 0x9E3779B97F4A7C15ULL; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL; z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL; return z ^ (z >> 31); }
static int splitf(char *l, char **f, int max) { int n = 0; char *p = l; f[n++] = p; while (*p && n < max) { if (*p == '|') { *p = 0; f[n++] = p + 1; } p++; } return n; }
static int rd(const char *path, char **buf) { FILE *f = fopen(path, "rb"); if (!f) return -1; fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); *buf = malloc(n + 1); if (fread(*buf, 1, n, f) != (size_t)n) { fclose(f); return -1; } (*buf)[n] = 0; fclose(f); return (int)n; }
static void pathjoin(char *o, const char *d, const char *f) { snprintf(o, 1024, "%s/%s", d, f); }

static void load_rules(const char *d) {
  char p[1024], *b; pathjoin(p, d, "building.pdl"); if (rd(p, &b) < 0) { fprintf(stderr, "missing building.pdl\n"); exit(9); }
  for (char *l = strtok(b, "\n"); l; l = strtok(NULL, "\n")) { char *f[4]; if (l[0] == '#') continue; int n = splitf(l, f, 4);
    if (n == 3 && !strcmp(f[0], "RULE") && NR < 32) { strncpy(RULEN[NR], f[1], 23); RULEV[NR++] = atoi(f[2]); }
    else if (n == 2 && !strcmp(f[0], "WALLKIND") && NWK < 8) strncpy(WK[NWK++], f[1], 23); }
}
static void box(int x1, int y1, int z1, int x2, int y2, int z2, int k) { for (int x = x1; x <= x2; x++) for (int y = y1; y <= y2; y++) for (int z = z1; z <= z2; z++) if (x >= 0 && x < N && y >= 0 && y < N && z >= 0 && z < N) G[x][y][z] = (unsigned char)k; }

static int cmd_gen(const char *d, long seed) {
  load_rules(d); int S = rule("storeys"), H = rule("storey_h"), W = rule("width"), D = rule("depth"), ox = rule("ox"), oz = rule("oz");
  int mshaped = rule_or("mirror_shape", 0);   /* optional RULE (D198): 1 = one mirror cell on the west wall of storey 0 (glass kind, SHAPE id 7); absent = byte-identical */
  int wshaped = rule_or("window_shape", 0);   /* optional RULE (D197): 1 = the WINDOW cells also get a SHAPE row (id 6, glass); absent = byte-identical */
  int shaped = rule_or("stair_shape", 0);   /* optional RULE (D195): 1 = also write SHAPE rows for the stair treads; absent = the file is byte-identical to before */
  int oy = rule_or("oy", 0), cx = ox + rule("core_dx"), cz = oz + rule("core_dz"), dx = ox + rule("door_dx");
  if (NWK < 1 || S < 1 || H < 3 || W < 6 || D < 6) return 3;
  if (cx + 1 >= ox + W - 1 || cz + H >= oz + D - 1 || S * H + 3 >= N || ox + W + 1 >= N || oz + D + 1 >= N || oz < 2 || dx <= ox || dx >= ox + W - 1) { fprintf(stderr, "refused: the stair core or the door does not fit the footprint\n"); return 3; }
  char p[1024]; pathjoin(p, d, "building.gen.pdl"); FILE *o = fopen(p, "w"); if (!o) return 9;
  { int pm = rule_or("plot_margin", 0);   /* plot_margin (2026-12-01): a grass slab at y 0 around the footprint, so the ground in front of the door can be stood on. Written FIRST: the building boxes below win. Absent or 0 = no slab, byte-identical. */
    if (pm > 0) fprintf(o, "BUILD|%d|%d|%d|%d|%d|%d|grass_top\n", ox - pm, oy, oz - pm, ox + W - 1 + pm, oy, oz + D - 1 + pm); }
  fprintf(o, "# building.gen.pdl: PROJECTION of building.pdl and seed (bld_op gen); safe to delete, regenerated byte for byte\nSEED|%ld\nFLOORS|%d\n", seed, S);
#define B(x1,y1,z1,x2,y2,z2,k) fprintf(o, "BUILD|%d|%d|%d|%d|%d|%d|%s\n", x1, (y1) + oy, z1, x2, (y2) + oy, z2, k)
  for (int s = 0; s < S; s++) { const char *wk = WK[mix((uint64_t)seed * 1315423911ULL + s) % NWK];
    B(ox, s * H, oz, ox + W - 1, s * H + H - 1, oz + D - 1, wk); B(ox + 1, s * H + 1, oz + 1, ox + W - 2, s * H + H - 1, oz + D - 2, "air"); }
  B(ox, S * H, oz, ox + W - 1, S * H, oz + D - 1, "roof");
  for (int s = 0; s < S; s++) { int lane = cx + (s & 1); B(lane, (s + 1) * H, cz + 1, lane, (s + 1) * H, cz + H - 1, "air"); }
  for (int s = 0; s < S; s++) { int lane = cx + (s & 1); for (int k = 1; k <= H - 1; k++) { int z = (s & 1) ? cz + H - k : cz + k; B(lane, 1 + s * H, z, lane, s * H + k, z, "stair"); if (shaped) fprintf(o, "SHAPE|%d|%d|%d|%d\n", lane, s * H + k + oy, z, (s & 1) ? 4 : 2); } }   /* D195: the tread cell (top of the pillar) of a step is drawn as an engine stair shape: 2 = high side toward +z (even storeys climb +z), 4 = toward -z (odd storeys) */
  { int shx = rule_or("shaft_dx", -1), shz = rule_or("shaft_dz", -1);   /* D216 (2026-12-01): the ELEVATOR SHAFT: an air column from the ground to just under the roof at (ox+shaft_dx, oz+shaft_dz), carved after the stairs. Optional rules: absent = byte-identical. Refused (skipped) when it would sit on the outer wall or on the stair core. */
    if (shx >= 0 && shz >= 0) { int sx = ox + shx, sz = oz + shz; int hw = (rule_or("shaft_w", 1) - 1) / 2;   /* shaft_w (2026-12-01): the cabin is 3 x 3 cells, so the shaft can be a w x w box centred on the cell; absent or 1 = the one-cell column, byte-identical */
      int inside = sx - hw > ox && sx + hw < ox + W - 1 && sz - hw > oz && sz + hw < oz + D - 1;
      for (int qx = sx - hw; qx <= sx + hw && inside; qx++) for (int qz = sz - hw; qz <= sz + hw; qz++) if (qx >= cx && qx <= cx + 1 && qz >= cz && qz <= cz + H) inside = 0;
      if (inside) B(sx - hw, 1, sz - hw, sx + hw, S * H - 1, sz + hw, "air"); else fprintf(stderr, "bld_op: shaft skipped (on the outer wall or the stair core)\n");
      /* shaft_glass (2026-12-01, original glass-elevator spec): glass walls around the shaft, the ground door column kept open, and shaft_open_roof opens the roof over it. Absent = byte-identical. */
      if (inside && rule_or("shaft_glass", 0)) { int gx0 = sx - hw - 1, gz0 = sz - hw - 1, gz1 = sz + hw + 1, top = S * H - 1;
        B(gx0, 1, gz0, sx + hw, top, gz0, "glass"); B(gx0, 1, gz1, sx + hw, top, gz1, "glass"); B(gx0, 1, gz0, gx0, top, gz1, "glass");   /* the east side is the stair core (x sx+hw+1): not glassed, the stairs stay */
        B(sx, 1, gz0, sx, 2, gz0, "air");
        if (rule_or("shaft_open_roof", 0)) B(sx - hw, S * H, sz - hw, sx + hw, S * H, sz + hw, "air"); }
      /* shaft_landing (2026-12-01): one floor cell beside the shaft on the TOP storey, so the cabin door has ground to step onto: brick at y (top floor - 1), air above it. Absent = byte-identical. */
      if (inside && rule_or("shaft_landing", 0)) { int lz = sz - hw - 1, ly = (S - 1) * H; B(sx, ly - 1, lz, sx, ly - 1, lz, "brick"); B(sx, ly, lz, sx, ly + 1, lz, "air"); } } }
  if (mshaped) { B(ox, 2, oz + 4, ox, 2, oz + 4, "glass"); fprintf(o, "SHAPE|%d|%d|%d|7\n", ox, 2 + oy, oz + 4); }   /* D198: the mirror cell, x = ox (the west wall), y = 2 above the storey-0 floor, z = oz + 4 */
  B(dx, 1, oz, dx, 2, oz, "door_closed"); fprintf(o, "DOOR|%d|%d|%d\nDOOR|%d|%d|%d\n", dx, 1 + oy, oz, dx, 2 + oy, oz);
  for (int s = 0; s < S; s++) { int z = oz + 2 + (int)(mix((uint64_t)seed * 2654435761ULL + 977 + s) % (uint64_t)(D - 4)); B(ox + W - 1, s * H + 2, z, ox + W - 1, s * H + 2, z, "glass"); fprintf(o, "WINDOW|%d|%d|%d\n", ox + W - 1, s * H + 2 + oy, z); if (wshaped) fprintf(o, "SHAPE|%d|%d|%d|6\n", ox + W - 1, s * H + 2 + oy, z); }   /* D197: shape 6 = a see-through glass cell for the engine */
  int lane = cx + ((S - 1) & 1), rz = ((S - 1) & 1) ? cz : cz + H;
  fprintf(o, "STREET|%d|%d|%d\nROOF|%d|%d|%d\n", dx, 1 + oy, oz - 1, lane, 1 + S * H + oy, rz); fclose(o); return 0;
}
static void load_gen(const char *d) {
  load_rules(d);   /* D216: the walker reads the shaft rules too (LIFT) */
  char p[1024], *b; pathjoin(p, d, "building.gen.pdl"); if (rd(p, &b) < 0) { fprintf(stderr, "missing building.gen.pdl (run gen)\n"); exit(9); }
  NK = 0; K_AIR = kind("air"); K_DC = kind("door_closed"); K_DO = kind("door_open"); K_GROUND = kind("ground"); memset(G, 0, sizeof G);
  for (int x = 0; x < N; x++) for (int z = 0; z < N; z++) G[x][0][z] = (unsigned char)K_GROUND;
  ND = NW = 0;
  for (char *l = strtok(b, "\n"); l; l = strtok(NULL, "\n")) { char *f[9]; if (l[0] == '#') continue; int n = splitf(l, f, 9);
    if (n == 8 && !strcmp(f[0], "BUILD")) box(atoi(f[1]), atoi(f[2]), atoi(f[3]), atoi(f[4]), atoi(f[5]), atoi(f[6]), kind(f[7]));
    else if (n == 4 && !strcmp(f[0], "DOOR") && ND < 64) { DX[ND] = atoi(f[1]); DY[ND] = atoi(f[2]); DZ[ND++] = atoi(f[3]); }
    else if (n == 4 && !strcmp(f[0], "WINDOW") && NW < 64) { WX[NW] = atoi(f[1]); WY[NW] = atoi(f[2]); WZ[NW++] = atoi(f[3]); }
    else if (n == 4 && !strcmp(f[0], "STREET")) { SX = atoi(f[1]); SY = atoi(f[2]); SZ = atoi(f[3]); }
    else if (n == 4 && !strcmp(f[0], "ROOF")) { RX = atoi(f[1]); RY = atoi(f[2]); RZ = atoi(f[3]); }
    else if (n == 2 && !strcmp(f[0], "FLOORS")) FLOORS = atoi(f[1]);
    else if (n == 2 && !strcmp(f[0], "SEED")) SEEDV = atol(f[1]); }
}
static int inb(int x, int y, int z) { return x >= 0 && x < N && y >= 0 && y < N && z >= 0 && z < N; }
static int cellk(int x, int y, int z) { return inb(x, y, z) ? G[x][y][z] : -1; }
static int solid(int x, int y, int z) { int k = cellk(x, y, z); if (k < 0) return 1; if (k == K_AIR || k == K_DO) return 0; if (k == K_DC && ghost_open) return 0; return 1; }
static int stand(int x, int y, int z) { return solid(x, y - 1, z) && !solid(x, y, z) && !solid(x, y + 1, z); }
static const char DIRS[] = "nesw"; static const int DDX[4] = {0, 1, 0, -1}, DDZ[4] = {-1, 0, 1, 0};

/* ---- the walker (one actor) ---- */
typedef struct { char actor[32]; int on, x, y, z, n; } W_t;
static int ncells_changed; /* door flips */
static int dir_of(const char *s) { if (!s[0] || s[1]) return -1; for (int i = 0; i < 4; i++) if (DIRS[i] == s[0]) return i; return -1; }
static int try_step(int ax, int ay, int az, int d, int *ny) {
  int tx = ax + DDX[d], tz = az + DDZ[d]; static const int ord[3] = {0, 1, -1};
  for (int i = 0; i < 3; i++) { int y2 = ay + ord[i]; if (!stand(tx, y2, tz)) continue; if (ord[i] == 1 && solid(ax, ay + 2, az)) continue; *ny = y2; return 1; }
  return 0;
}
static int do_flip(W_t *w, int x, int y, int z, int open, char *msg) {
  if (abs(x - w->x) + abs(z - w->z) > 1 || abs(y - w->y) > 1) { strcpy(msg, "out of reach: stand next to the door"); return 4; }
  int want = open ? K_DC : K_DO, k = cellk(x, y, z);
  if (k != want) { strcpy(msg, open ? "there is no closed door there" : "there is no open door there"); return 4; }
  for (int i = 0; i < ND; i++) if (DX[i] == x && DZ[i] == z) G[x][DY[i]][z] = (unsigned char)(open ? K_DO : K_DC);
  return 0;
}
/* run ONE intent line into the state; derived rows go to out; returns 0 or an exit code, msg set when refused */
static int run_intent(W_t *w, char *line, FILE *out, char *msg) {
  char tmp[512]; strncpy(tmp, line, 511); tmp[511] = 0; char *f[8]; int n = splitf(tmp, f, 8);
  if (n >= 2 && w->on && strcmp(f[1], w->actor)) { strcpy(msg, "unknown walker"); return 10; }
  if (!strcmp(f[0], "SPAWN") && n == 5) { if (w->on) { strcpy(msg, "already spawned"); return 4; } strncpy(w->actor, f[1], 31); w->on = 1; w->x = atoi(f[2]); w->y = atoi(f[3]); w->z = atoi(f[4]); w->n = 0;
    if (!stand(w->x, w->y, w->z)) { w->on = 0; strcpy(msg, "no ground to stand on there"); return 4; } return 0; }
  if (!w->on) { strcpy(msg, "unknown walker (spawn first)"); return 10; }
  if ((!strcmp(f[0], "OPEN") || !strcmp(f[0], "CLOSE")) && n == 5) return do_flip(w, atoi(f[2]), atoi(f[3]), atoi(f[4]), f[0][1] == 'P', msg);
  if (!strcmp(f[0], "STEP") && n == 3) { int d = dir_of(f[2]); if (d < 0) { strcpy(msg, "direction must be n e s w"); return 2; }
    int ny; if (!try_step(w->x, w->y, w->z, d, &ny)) { int tx = w->x + DDX[d], tz = w->z + DDZ[d];
      if (cellk(tx, w->y, tz) == K_DC || cellk(tx, w->y + 1, tz) == K_DC) strcpy(msg, "the door is closed"); else strcpy(msg, "a solid wall is in the way"); return 4; }
    w->x += DDX[d]; w->z += DDZ[d]; w->y = ny; w->n++; if (out) fprintf(out, "STEP|%s|%c\nAT|%s|%d|%d|%d|%d\n", w->actor, DIRS[d], w->actor, w->n, w->x, w->y, w->z); return 0; }
  if (!strcmp(f[0], "LIFT") && n == 3) {   /* D216 (2026-12-01): the ELEVATOR RIDE: the walker stands in the shaft cell and goes to the standing level of storey s (one row, the shaft is air between). Refused when not in the shaft, when s is not a storey, or when the shaft is blocked. */
    int shx = rule_or("shaft_dx", -1), shz = rule_or("shaft_dz", -1), S = rule_or("storeys", 0), H = rule_or("storey_h", 4), ox = rule_or("ox", 0), oz = rule_or("oz", 0);
    int s = atoi(f[2]); if (shx < 0 || shz < 0) { strcpy(msg, "no shaft in this building"); return 4; }
    if (w->x != ox + shx || w->z != oz + shz) { strcpy(msg, "not in the shaft"); return 4; }
    if (s < 0 || s >= S) { strcpy(msg, "no such storey"); return 2; }
    int ty = s * H + 1; if (ty == w->y) return 0;
    if (ty > w->y) { for (int y = w->y + 1; y <= ty; y++) if (solid(w->x, y, w->z)) { strcpy(msg, "the shaft is blocked"); return 4; } }
    else { for (int y = ty; y < w->y; y++) if (solid(w->x, y, w->z)) { strcpy(msg, "the shaft is blocked"); return 4; } }
    w->y = ty; return 0; }
  strcpy(msg, "unknown row"); return 14;
}
static FILE *MS; static char *MBUF; static size_t MLEN;
static int load_ledger(const char *lp, char **t) { *t = NULL; int n = rd(lp, t); if (n < 0) { *t = strdup(""); return 0; } return n; }
static int verify_text(const char *d, char *txt, W_t *w) {
  char *re = NULL; FILE *m = open_memstream(&re, &MLEN); (void)m; fclose(m); free(re);
  load_gen(d); memset(w, 0, sizeof *w); char *out = NULL; size_t olen = 0; FILE *o = open_memstream(&out, &olen); char msg[128]; int bad = 0;
  char *cp = strdup(txt), *save;
  for (char *l = strtok_r(cp, "\n", &save); l && !bad; l = strtok_r(NULL, "\n", &save)) {
    if (!strncmp(l, "AT|", 3)) continue;
    char row[512]; strncpy(row, l, 511); row[511] = 0;
    if (!strncmp(l, "STEP|", 5)) { if (run_intent(w, row, o, msg)) bad = 1; } else { if (run_intent(w, row, NULL, msg)) bad = 1; else fprintf(o, "%s\n", l); } }
  fclose(o); free(cp); int ok = !bad && strlen(txt) == olen && !memcmp(txt, out, olen); free(out); return ok ? 0 : 14;
}
static int append(const char *lp, const char *s) { FILE *f = fopen(lp, "ab"); if (!f) return 9; fputs(s, f); fclose(f); return 0; }
/* BFS from the walker to the ROOF cell; dirs written to path, returns length or -1 */
static int plan_path(W_t *w, char *path, int max) {
  static int prev[N * N * N], from[N * N * N]; static unsigned char seen[N * N * N]; memset(seen, 0, sizeof seen);
  static int q[N * N * N]; int h = 0, t = 0; ghost_open = 1;
  int s0 = (w->x * N + w->y) * N + w->z; q[t++] = s0; seen[s0] = 1; int goal = (RX * N + RY) * N + RZ, found = s0 == goal;
  while (h < t && !found) { int c = q[h++], cx = c / (N * N), cy = (c / N) % N, cz = c % N;
    for (int d = 0; d < 4 && !found; d++) { int ny; if (!try_step(cx, cy, cz, d, &ny)) continue; int nx = cx + DDX[d], nz = cz + DDZ[d]; if (!inb(nx, ny, nz)) continue;
      int k = (nx * N + ny) * N + nz; if (seen[k]) continue; seen[k] = 1; prev[k] = c; from[k] = d; q[t++] = k; if (k == goal) found = 1; } }
  ghost_open = 0; if (!found) return -1;
  int len = 0, c = goal; while (c != s0 && len < max) { path[len++] = DIRS[from[c]]; c = prev[c]; }
  for (int i = 0; i < len / 2; i++) { char x = path[i]; path[i] = path[len - 1 - i]; path[len - 1 - i] = x; } return len;
}

int main(int ac, char **av) {
  if (ac < 3) { fprintf(stderr, "usage: bld_op <verb> <data> ...\n"); return 2; }
  const char *v = av[1], *d = av[2];
  if (!strcmp(v, "gen") && ac == 4) return cmd_gen(d, atol(av[3]));
  if (!strcmp(v, "stats") && ac == 3) { load_gen(d); int solidn = 0; for (int x = 0; x < N; x++) for (int y = 1; y < N; y++) for (int z = 0; z < N; z++) if (G[x][y][z] != K_AIR) solidn++;
    printf("floors=%d seed=%ld solid=%d doors=%d windows=%d street=%d,%d,%d roof=%d,%d,%d\n", FLOORS, SEEDV, solidn, ND, NW, SX, SY, SZ, RX, RY, RZ); return 0; }
  if (!strcmp(v, "cell") && ac == 6) { load_gen(d); int k = cellk(atoi(av[3]), atoi(av[4]), atoi(av[5])); printf("%s\n", k < 0 ? "outside" : KN[k]); return 0; }
  if (ac < 4) return 2;
  const char *lp = av[3]; char *txt; load_ledger(lp, &txt); W_t w; int r = verify_text(d, txt, &w);
  if (!strcmp(v, "verify") && ac == 4) { if (r) { fprintf(stderr, "ledger not reproducible\n"); return 14; } printf("verified\n"); return 0; }
  if (r) { fprintf(stderr, "ledger not reproducible\n"); return 14; }
  if (!strcmp(v, "replay") && ac == 5) { char *out = NULL; size_t ol = 0; FILE *o = open_memstream(&out, &ol); char msg[128]; load_gen(d); W_t w2; memset(&w2, 0, sizeof w2); char *cp = strdup(txt), *sv;
    for (char *l = strtok_r(cp, "\n", &sv); l; l = strtok_r(NULL, "\n", &sv)) { if (!strncmp(l, "AT|", 3)) continue; char row[512]; strncpy(row, l, 511); row[511] = 0;
      if (!strncmp(l, "STEP|", 5)) run_intent(&w2, row, o, msg); else if (!run_intent(&w2, row, NULL, msg)) fprintf(o, "%s\n", l); }
    fclose(o); FILE *f = fopen(av[4], "wb"); if (!f) return 9; fwrite(out, 1, ol, f); fclose(f); return 0; }
  if (ac < 5) return 2;
  const char *actor = av[4]; char msg[128] = "", buf[65536]; buf[0] = 0; (void)MS; (void)MBUF; (void)ncells_changed;
  if (!strcmp(v, "where")) { if (!w.on || strcmp(w.actor, actor)) { fprintf(stderr, "unknown walker\n"); return 10; } printf("at=%d,%d,%d steps=%d\n", w.x, w.y, w.z, w.n); return 0; }
  if (!strcmp(v, "plan")) { char path[4096]; if (!w.on) return 10; int n = plan_path(&w, path, 4000); if (n < 0) { fprintf(stderr, "no route to the roof\n"); return 4; } path[n] = 0; printf("steps=%d path=%s\n", n, path); return 0; }
  char row[256]; row[0] = 0;
  if (!strcmp(v, "spawn") && ac == 5) snprintf(row, sizeof row, "SPAWN|%s|%d|%d|%d", actor, SX, SY, SZ);
  else if ((!strcmp(v, "open") || !strcmp(v, "close")) && ac == 8) snprintf(row, sizeof row, "%s|%s|%s|%s|%s", v[0] == 'o' ? "OPEN" : "CLOSE", actor, av[5], av[6], av[7]);
  else if (!strcmp(v, "step") && ac == 6) snprintf(row, sizeof row, "STEP|%s|%s", actor, av[5]);
  else if (!strcmp(v, "lift") && ac == 6) snprintf(row, sizeof row, "LIFT|%s|%s", actor, av[5]);   /* D216: lift <data> <ledger> <actor> <storey> */
  if (row[0]) { char rw[256]; strcpy(rw, row); FILE *o = open_memstream((char **)&MBUF, &MLEN); int rc = run_intent(&w, rw, o, msg); fclose(o);
    if (rc) { fprintf(stderr, "refused: %s\n", msg); return rc; }
    if (strncmp(row, "STEP|", 5)) snprintf(buf, sizeof buf, "%s\n", row); else snprintf(buf, sizeof buf, "%s", MBUF);
    if (append(lp, buf)) return 9;
    printf("%s", buf); return 0; }
  if (!strcmp(v, "ascend") && ac == 5) { if (!w.on || strcmp(w.actor, actor)) { fprintf(stderr, "unknown walker\n"); return 10; }
    char path[4096]; int n = plan_path(&w, path, 4000); if (n < 0) { fprintf(stderr, "refused: no route to the roof\n"); return 4; }
    FILE *o = open_memstream((char **)&MBUF, &MLEN); int steps = 0;
    for (int i = 0; i < n; i++) { int dd = dir_of((char[]){path[i], 0}); int tx = w.x + DDX[dd], tz = w.z + DDZ[dd];
      if (cellk(tx, w.y, tz) == K_DC) { char r2[128]; snprintf(r2, sizeof r2, "OPEN|%s|%d|%d|%d", actor, tx, w.y, tz); char rr[128]; strcpy(rr, r2); int rc = run_intent(&w, rr, NULL, msg); if (rc) { fclose(o); fprintf(stderr, "refused: %s\n", msg); return rc; } fprintf(o, "%s\n", r2); }
      char r2[128], rr[128]; snprintf(r2, sizeof r2, "STEP|%s|%c", actor, path[i]); strcpy(rr, r2); int rc = run_intent(&w, rr, o, msg); if (rc) { fclose(o); fprintf(stderr, "refused: %s\n", msg); return rc; } steps++; }
    fclose(o); FILE *f = fopen(lp, "ab"); if (!f) return 9; fputs(MBUF, f); fclose(f); printf("ascended steps=%d at=%d,%d,%d\n", steps, w.x, w.y, w.z); return 0; }
  fprintf(stderr, "usage\n"); return 2;
}
