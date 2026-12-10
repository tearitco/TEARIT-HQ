/* vox_op - the voxel foundation: place, mine, drops, manual turns, daylight and sleep, as ONE append-only ledger (D105).
 * The ledger is the only state; the world is the FOLD of its rows over the seed terrain (terrain.pdl, a CONFIG). Every number is a row in
 * <data>/rules.pdl (RULE, TOOL, DAYLIGHT) or <data>/blocks.pdl (BLOCK): this file has none (a missing row refuses, exit 9).
 * A verb either appends ALL of its rows in one write or refuses with a nonzero exit and writes NOTHING.
 * Usage: vox_op <verb> <data_dir> <ledger> args...        (data_dir holds rules.pdl blocks.pdl terrain.pdl)
 *   give <actor> <item> <n> <why>        GIVE row (scratch seeding with a stated reason; no turn)
 *   move <actor> <x> <y> <z>             MOVE row + TURN (first move = spawn; later at most RULE move_max cells; never into a solid cell)
 *   mine <actor> <tool> <x> <y> <z>      DAMAGE row; when progress >= hardness also MINE + DROP rows (drop goes to the bag); + TURN
 *   place <actor> <item> <x> <y> <z>     PLACE row (removes one item from the bag) + TURN
 *   wait <n>                             TURN row (a manual turn, n turns)         sleep <actor>   SLEEP + SPAWNPOINT + TURN skipping to the wake minute
 *   eat <actor> <item>                   EAT row (removes one food item from the bag, lowers hunger by RULE food_<item>) + TURN; refused: not food/none in bag (16), hunger 0 (23)
 *   recipes <actor>                      READ ONLY (D192): every RECIPE with ok 1|0, what it makes and costs, the station and the reason in words, craftable first; verifies the ledger first (14 when forged)
 *   craft <actor> <recipe>               CRAFT row: RECIPE rows of rules.pdl (name out outn in1 n1 in2 n2 station): inputs leave the bag, the output enters it, a station block (craft_table) must be within RULE craft_reach; refused 10 unknown actor, 16 no such recipe or inputs missing, 20 no station near; needs RULE turns_craft and craft_reach

 *   shoot <actor> <weapon> <aim>         SHOT row + HIT / MINE / IGNITE / EXTING / WATER rows + fire and water ticks + TURN (GUN rows of rules.pdl, D158 D159): aim = n|e|s|w[+-1..9] or x,y,z; refused 16 no such weapon or not in the bag, 25 out of ammo, 13 bad aim, 21 table full

 *   shootveh <actor> <gun> <vehicle>     VHIT row (D217): the gun must be in the bag (16), the vehicle within RULE gun_range_cells (12), damage RULE gun_dmg_<gun>; refused 10 unknown actor, 13 unknown vehicle, 9 no rule
 *   fire                                 read only: fire=x,y,z@start;... flow=x,y,z@start;... (the burning and flowing cells the fold knows, sorted z y x; - = none)
 *   bag <actor>                          read-only: bag=item:n,item:n (counts above 0; - when empty); refused 10 unknown actor
 *   walk <actor> <n|e|s|w>               MOVE one column on, resolving the target height from the terrain (highest solid + 1): refused 11 off the map or over no ground, 18 for a step up above RULE step_up, a fall above fall_max, water deeper than water_max_depth (D137)
 *   face <actor> <n|e|s|w>               FACE row (a turn on the spot; no cell change, no turn counted)      jump <actor>   two MOVE rows (up RULE jump_height, back down) in ONE write; 15 no ground under the feet, 18 no room
 *   seat <actor> <human|harness>         SEAT row: who drives the actor (a row, never a file); `seat <actor>` prints seat=human|harness (no row = harness)
 *   bdoor <actor> open|close <x y z>     BDOOR row: open or close a door of the building layer (D181; DOOR rows of building.gen.pdl; reach RULE bdoor_reach); refused 12 out of reach, 13 no door there or already that state, 18 someone in the doorway
 *   reset <actor>                        RESET row: back to the spawn point (the first MOVE, or the last SPAWNPOINT)      ground <x> <z>  top=<highest solid y> kind=<kind> water=<highest water y or -1>      where <actor>
 *   (data_dir may also hold terrain.heightmap: a second terrain source, see load_heightmap; limits DMAX 216 for the desk projection, HMAX 256 columns for the heightmap)
 *   status | cell <x y z> | inv <actor> | hunger <actor>  read only (hunger: rises hunger_per_turn on every TURN row for a spawned actor, cap hunger_max; at starve_at mine/place refuse 22)
 *   light <x y z>                        read only: light=<L> sky=<S> block=<B> at a cell (S = the `status` light at the current minute, B = the brightest placed light-source level minus Manhattan distance, L = max(S,B); walls do not stop light yet); refused 11 out of bounds
 *   lights                                read only: one line `<x> <y> <z> <level>` per placed light source still in the fold, in changed-cell order (a mined source is air and is skipped); prints nothing when there is none; refused 2 if given an argument
 *   verify                               re-run every intent row into memory and compare bytes (exit 14 = hand-edited or not reproducible)
 *   replay <dst_ledger>                  re-run every intent row of <ledger> into a NEW file (identical bytes expected)
 * Rows: FACE|actor|dir  RESET|actor|spawn  SEAT|actor|who  GIVE|actor|item|n|why  MOVE|actor|x|y|z  DAMAGE|actor|tool|x|y|z|power|progress  MINE|actor|x|y|z|kind  DROP|actor|item|n
 *       PLACE|actor|item|x|y|z  EAT|actor|item|value  TURN|n|verb  DAY|d  SLEEP|actor|bx|by|bz|skipped_turns=N  SPAWNPOINT|actor|x|y|z
 * Every mutating verb runs verify first, so a hand-edited ledger refuses (14) before anything is added.
 * Exit: 0 ok, 2 usage, 9 missing rule/file, 10 unknown actor, 11 out of bounds, 12 out of reach, 13 target invalid, 14 ledger not reproducible,
 *       15 no support, 16 item missing or not placeable, 17 tool power below min_power, 18 move blocked, 19 sleep: not night, 20 sleep: no bed near, 21 bag full,
 *       22 starved (hunger >= starve_at: mine and place refuse; eat, wait, sleep, move still work), 23 eat: not hungry. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <stdarg.h>
#define MAXA 8
#define MAXI 32
#define MAXC 8192   /* changed cells and damaged cells of the fold (was 4096: a crater of a few shots would have filled it; a full table REFUSES a shot, never drops a cell silently) */
#define MAXB 32
#define MAXR 128
#define MAXT 16
#define MAXD 32
#define MAXX 32
#define NM 32
typedef struct { char name[NM]; int x, y, z, has, hunger, ni; char item[MAXI][NM]; int cnt[MAXI]; int sx, sy, sz; char dir; int seat; char rveh[NM], rseat[NM]; int hurt, deaths, ldt; } Actor;   /* sx sy sz = the spawn point (first MOVE, then the last SPAWNPOINT), dir = the last FACE letter (n e s w) or 0 */
typedef struct { int x, y, z; char kind[NM]; } Cell;
typedef struct { int x, y, z, prog; } Dmg;
typedef struct { char kind[NM], tool[NM], drops[NM]; int hard, minp, count, solid, flam, light; } Blk;
typedef struct { char k[NM]; int v; } Rule;
typedef struct { int x1, y1, z1, x2, y2, z2; char kind[NM]; } Box;
#define MAXF 512
typedef struct { int x, y, z, start; } Ent;   /* a burning cell or a flowing-water cell: where it is and the TURN it began */
#define MAXP 64
typedef struct { int x, y, z, n; char item[NM]; } Pile;   /* D222: a pile of dropped belongings on the ground: where, what, how many (FOLDED from the ledger: a death drops it, TAKE rows lower it) */
#define MAXV 4
typedef struct { char id[NM], model[NM]; int x, y, z, cd; char dir; long v, rem; int dst[8]; long fuel; long alt, vr, vt, down; int pitch, fst; long odo, hit; } Veh;   /* D216: hit = the damage of the VHIT rows (a source row); hit points = RULE veh_hp_<model> minus this */   /* D212w: odo = the distance driven (um), a derived VODO row */   /* a vehicle of the fold (D178): cell of the rear-left corner, heading, speed (um/s), the sub-cell remainder (um), the turn cooldown, door states (0 locked, 1 closed, 2 open) */
typedef struct { Actor a[MAXA]; int na; int survival; Veh v[MAXV]; int nv; Cell c[MAXC]; int nc; Dmg d[MAXC]; int nd; int turn; Ent fire[MAXF]; int nf; Ent flow[MAXF]; int nfl; char bdo[64]; Pile pile[MAXP]; int np; } W;   /* bdo = open state of each building DOOR cell (D181), folded from BDOOR rows */

static FILE *OUT; /* stdout, or /dev/null while verify and replay re-run verbs */
static Blk BL[MAXB]; static int nb; static Rule RU[MAXR]; static int nr; static Rule TL[MAXT]; static int nt;
typedef struct { char k[NM], out[NM], i1[NM], i2[NM], st[NM]; int on, n1, n2; } Rcp; static Rcp RC[96]; static int nrc;   /* RECIPE rows of rules.pdl: name out outn in1 n1 in2 n2 station (- = none) */
/* GUN | name | ammo item | effect (dmg, ignite, water) | dmg | range | rounds | blast | falloff | max hardness | turns | deposit kind (- none): the weapons of D158/D159, data only (rules.pdl).
 * BURN | kind | burn_turns | catch_pct | into: what a flammable block (blocks.pdl flammable column) does on fire (D159). */
#define MAXG 24
typedef struct { char name[NM], ammo[NM], eff[NM], dep[NM]; int dmg, range, rounds, blast, fall, maxh, turns; } Gun; static Gun GN[MAXG]; static int ngn;
typedef struct { char kind[NM], into[NM]; int turns, catch_pct; } Bn; static Bn BN[MAXG]; static int nbn;
/* vehicle data rows of rules.pdl (D161, D178): MATERIAL id density | MODEL id l w h | PART model id kind material volume attached | AXLE model part steered driven | ENGINE model part power fmax | SEAT model id part f r door role | DOOR model id side key */
typedef struct { char id[NM]; int dens; } Mat; static Mat MT[16]; static int nmt;
typedef struct { char id[NM]; int l, w, h; } Mdl; static Mdl MD[16]; static int nmd;   /* D215: 16 models (was 4: a fifth was dropped without a word) */
typedef struct { char model[NM], id[NM], kind[NM], mat[NM], att[NM]; int vol; } Part; static Part PT[128]; static int npt;   /* D216: 128 parts (was 48: rows past the cap were dropped silently) */
typedef struct { char model[NM], part[NM]; int steered, driven; } Axl; static Axl AX[8]; static int nax;
typedef struct { char model[NM], part[NM]; int power, fmax; } Eng; static Eng EN[16]; static int nen;   /* D216: 16 engines (was 4: the fifth model had no engine row and refused to exist) */
/* D207: THRUSTER | model | part | force N | isp s  (a rocket engine: the burn is DERIVED, thrust / (isp x g0)) and TANK | model | max units | grams per unit | units per fuel item (a model with no TANK row uses RULE veh_tank_max, massless abstract fuel, RULE veh_fuel_per_item: the car, D202) */
typedef struct { char model[NM], part[NM]; long force_N; int isp; } Thr; static Thr TH[4]; static int nth;
typedef struct { char model[NM]; long max, gpu, per_item; } Tnk; static Tnk TK[4]; static int ntk;
/* ROCKET PHYSICS (D207): the flight of a rocket as ONE integer step, pure (no I/O, no libm), inline in vox_op because it has ONE consumer (house rule); its harness face is the read-only verb `flight`.
 * The model is the platformer integrator on a round planet (Newton, polar coordinates around the centre): velocity += acceleration x dt, position += velocity x dt (semi-implicit Euler: the new velocity moves the body, which keeps an orbit closed), the SAME law a 2D platformer jump uses; gravity is real, g(r) = g0 (R / r)^2.
 * Radial (up) and tangential (along the ground) channels, r = R + alt:   a_r = F_r / m - g(r) + v_t^2 / r      a_t = F_t / m - v_r v_t / r      with the thrust split by the pitch (0 = straight up, 90 = along the ground): F_r = F cos, F_t = F sin.
 * Units, all integers: mass g, force micronewton (g x mm/s2 = uN), acceleration and speed in mm/s2 and mm/s, altitude and ground distance in micrometres, time ms, pitch degrees. (1 mm/s x 1 ms = 1 um.)
 * Status st: 0 on the ground (the pad, or landed), 1 in flight, 2 WRECKED (touched down faster than land_mms in either channel), 3 in ORBIT (bound, and the lowest point of the ellipse stays above the surface by orbit_alt_um: computed with long double, a yes/no only).
 * On the ground the surface pushes back: no sinking and no sliding, so a rocket with less thrust than weight stays put. */
typedef struct { long R_um, g0_mms2, dt_ms, land_mms, orbit_alt_um; } RkP;
typedef struct { long alt_um, vr, vt, down_um; int pitch, st; } RkS;
static const long RK_SIN6[91] = {0,17452,34899,52336,69756,87156,104528,121869,139173,156434,173648,190809,207912,224951,241922,258819,275637,292372,309017,325568,342020,358368,374607,390731,406737,422618,438371,453990,469472,484810,500000,515038,529919,544639,559193,573576,587785,601815,615661,629320,642788,656059,669131,681998,694658,707107,719340,731354,743145,754710,766044,777146,788011,798636,809017,819152,829038,838671,848048,857167,866025,874620,882948,891007,898794,906308,913545,920505,927184,933580,939693,945519,951057,956305,961262,965926,970296,974370,978148,981627,984808,987688,990268,992546,994522,996195,997564,998630,999391,999848,1000000};   /* sin(deg) x 1e6 */
static long rk_div(long a, long b) { return (a >= 0 ? a + b / 2 : a - b / 2) / b; }   /* round to nearest, half away from zero: no drift from truncation */
static long rk_sin6(int d) { if (d < 0) d = 0; if (d > 90) d = 90; return RK_SIN6[d]; }
static long rk_cos6(int d) { if (d < 0) d = 0; if (d > 90) d = 90; return RK_SIN6[90 - d]; }
static long double rk_sqrtl(long double x) { if (x <= 0) return 0; long double g = x > 1 ? x / 2 : 1; for (int i = 0; i < 200; i++) { long double n = (g + x / g) / 2; if (n == g) break; g = n; } return g; }
static int rk_orbit(const RkP *p, const RkS *s) {   /* bound, and periapsis clear of the surface by orbit_alt_um */
    long double R = (long double)p->R_um / 1000.0L, r = ((long double)p->R_um + (long double)s->alt_um) / 1000.0L, mu = (long double)p->g0_mms2 * R * R;
    long double v2 = (long double)s->vr * s->vr + (long double)s->vt * s->vt, eps = v2 / 2 - mu / r, h = r * (long double)s->vt;
    if (eps >= 0 || s->alt_um <= 0) return 0;
    long double disc = mu * mu + 2 * eps * h * h; if (disc < 0) disc = 0;
    long double rp = (-mu + rk_sqrtl(disc)) / (2 * eps);   /* mm: the smaller root */
    return rp * 1000.0L >= (long double)p->R_um + (long double)p->orbit_alt_um;
}
static void rk_step(const RkP *p, RkS *s, long F_uN, long mass_g) {
    long R_mm = p->R_um / 1000, r_mm = (p->R_um + s->alt_um) / 1000;
    long Fr = F_uN * rk_cos6(s->pitch) / 1000000, Ft = F_uN * rk_sin6(s->pitch) / 1000000;
    long g = (long)(((__int128)p->g0_mms2 * R_mm * R_mm + (__int128)r_mm * r_mm / 2) / ((__int128)r_mm * r_mm));   /* g0 (R/r)^2 exactly: no truncation drift */
    long ar = rk_div(Fr, mass_g) - g + rk_div(s->vt * s->vt, r_mm), at = rk_div(Ft, mass_g) - rk_div(s->vr * s->vt, r_mm);
    if (s->alt_um <= 0 && ar <= 0) { s->alt_um = 0; s->vr = 0; s->vt = 0; s->st = s->st == 2 ? 2 : 0; return; }   /* the ground holds it */
    s->vr += rk_div(ar * p->dt_ms, 1000); s->vt += rk_div(at * p->dt_ms, 1000); s->alt_um += s->vr * p->dt_ms; s->down_um += s->vt * p->dt_ms * R_mm / r_mm;
    if (s->alt_um <= 0) { s->alt_um = 0; long avr = s->vr < 0 ? -s->vr : s->vr, avt = s->vt < 0 ? -s->vt : s->vt; s->st = (avr <= p->land_mms && avt <= p->land_mms) ? 0 : 2; s->vr = 0; s->vt = 0; return; }
    s->st = rk_orbit(p, s) ? 3 : 1;
}

static Thr *thr_of(const char *model) { for (int i = 0; i < nth; i++) if (!strcmp(TH[i].model, model)) return &TH[i]; return NULL; }
static Tnk *tnk_of(const char *model) { for (int i = 0; i < ntk; i++) if (!strcmp(TK[i].model, model)) return &TK[i]; return NULL; }
typedef struct { char model[NM], id[NM], part[NM], door[NM], role[NM]; int f, r; } Seatd; static Seatd SD[8]; static int nsd;
typedef struct { char model[NM], id[NM], key[NM]; char side; } Doord; static Doord DR[8]; static int ndr;
#define OBZ (1 << 20)
static char OBUF[OBZ]; static int g_ofl;   /* the one output buffer every verb builds its rows in; a verb that would overflow it refuses (21) and writes nothing */
static Rule DL[MAXD]; static int ndl; static Box BX[MAXX]; static int nx;
/* BUILDING layer (D179/D180, 2026-11-29): the generated boxes of <data>/building.gen.pdl (bld_op gen), later rows win, air carves; checked by kind_at BEFORE the heightmap so a stair under a floor is seen. Empty when the file is absent: every old behaviour is byte-identical. */
#define MAXBB 512
static Box BB[MAXBB]; static int nbb;
static int bb_covers(int x, int z) { for (int i = 0; i < nbb; i++) if (x >= BB[i].x1 && x <= BB[i].x2 && z >= BB[i].z1 && z <= BB[i].z2) return 1; return 0; }
/* BUILDING DOORS (D181): the DOOR|x|y|z cells of building.gen.pdl. Closed = the BUILD box kind (door_closed); OPEN is a LEDGER fact (BDOOR rows) folded into W.bdo and read by kind_at as air. */
#define MAXBD 64
static int BD[MAXBD][3]; static int nbd;
static int bd_find(int x, int y, int z) { for (int i = 0; i < nbd; i++) if (BD[i][0] == x && BD[i][1] == y && BD[i][2] == z) return i; return -1; }
static void bd_set(char *st, int x, int y, int z, int open) { int i = bd_find(x, y, z); if (i < 0) return; st[i] = (char)open;   /* a door is its whole vertical run of DOOR cells */
    for (int yy = y + 1, j; (j = bd_find(x, yy, z)) >= 0; yy++) st[j] = (char)open; for (int yy = y - 1, j; (j = bd_find(x, yy, z)) >= 0; yy--) st[j] = (char)open; }
typedef struct { char kind[NM]; int slot, r, g, b; } Pic; static Pic PC[MAXB]; static int npc; static int PL[3] = { 255, 255, 0 };
static int SH_PIT[3], SH_RAISE[3], has_pit, has_raise;   /* SHADE rows of blocks.pdl (2D depth cue of map.png only); absent row = no cue */

static int split(char *line, char **f, int max) {
    int n = 0; char *s = line;
    while (n < max) { while (*s == ' ') s++; f[n++] = s; char *b = strchr(s, '|'); if (!b) break; *b = 0; s = b + 1; }
    for (int i = 0; i < n; i++) { char *e = f[i] + strlen(f[i]); while (e > f[i] && isspace((unsigned char)e[-1])) *--e = 0; }
    return n;
}
/* HEIGHTMAP terrain source (D137): <data>/terrain.heightmap, rows (runs of equal columns along one board row; vox z = the desk row, vox x = the desk column, vox y = height):
 *   META | width | W      META | height | H      META | shift | S      (S is only for the readers that map desk levels to vox y: ground_y = level - 1 + S)
 *   RUN | z | x0 | n | ground_y | kind_top | kind_below | water_level      columns x0..x0+n-1 of row z: y == ground_y is kind_top, 0 <= y < ground_y is kind_below,
 *                                                                          ground_y < y <= water_level is water (water_level -1 = none); every other y is air
 * A column with no RUN is sky (air all the way). Consulted by kind_at AFTER the changed cells and BEFORE the TERRAIN boxes. The arrays are static and sized by the engine's own board limit
 * (256 x 256 columns, 6 bytes each = 384 KiB of bss): the first island is 216 x 156. A row outside META width/height or past 256, or an unknown kind name more than HK kinds, refuses (exit 9). */
#define HMAX 256
#define HK 32
typedef struct { short top, wl; unsigned char kt, kb; } HCol;
static HCol HM[HMAX][HMAX]; static int hm_on, hm_w, hm_h; static char HKN[HK][NM]; static int nhk;
static int hk(const char *k) { for (int i = 0; i < nhk; i++) if (!strcmp(HKN[i], k)) return i; if (nhk >= HK) return -1; snprintf(HKN[nhk], NM, "%s", k); return nhk++; }
static int load_heightmap(FILE *fp) {
    char l[512], *f[10]; for (int z = 0; z < HMAX; z++) for (int x = 0; x < HMAX; x++) HM[z][x].top = -1, HM[z][x].wl = -1;
    while (fgets(l, sizeof l, fp)) { int n = split(l, f, 10);
        if (n >= 3 && !strcmp(f[0], "META") && !strcmp(f[1], "width")) hm_w = atoi(f[2]);
        else if (n >= 3 && !strcmp(f[0], "META") && !strcmp(f[1], "height")) hm_h = atoi(f[2]);
        else if (n >= 8 && !strcmp(f[0], "RUN")) { int z = atoi(f[1]), x0 = atoi(f[2]), c = atoi(f[3]), gy = atoi(f[4]), wl = atoi(f[7]); int kt = hk(f[5]), kb = hk(f[6]);
            if (kt < 0 || kb < 0 || z < 0 || z >= hm_h || z >= HMAX || x0 < 0 || c < 1 || x0 + c > hm_w || x0 + c > HMAX || gy < 0) return -1;
            for (int x = x0; x < x0 + c; x++) { HM[z][x].top = (short)gy; HM[z][x].wl = (short)wl; HM[z][x].kt = (unsigned char)kt; HM[z][x].kb = (unsigned char)kb; } } }
    if (hm_w < 1 || hm_h < 1 || hm_w > HMAX || hm_h > HMAX) return -1;
    hm_on = 1; return 0;
}
static const char *hm_kind(int x, int y, int z) {   /* NULL = this source has no opinion (not loaded, off the map or sky column) */
    if (!hm_on || x < 0 || z < 0 || x >= hm_w || z >= hm_h || y < 0) return NULL;
    HCol *c = &HM[z][x]; if (c->top < 0) return NULL;
    if (y == c->top) return HKN[c->kt];
    if (y < c->top) return HKN[c->kb];
    if (c->wl >= 0 && y <= c->wl) return "water";
    return "air";
}
/* LAYER | name | kind | y | pct | seed | clump | over   (2026-12-07, D225 SPAWN-LAYER): a CONFIG row, never a ledger row. Every cell of height y whose clump block (clump x clump columns) hashes under pct percent is `kind`, where the column is over land, water or any. The world is still the fold of the ledger over the seed: this is part of the SEED (like terrain.heightmap), so it is deterministic, replay-exact and costs no ledger bytes. A placed or mined cell (the fold) still wins. GAME CONVENTION: the first cloud is a static layer; the concept chain (water vapor, condensation) replaces it. */
typedef struct { char name[NM], kind[NM], over[8]; int y, pct, seed, clump, thick, look; } Layer; static Layer LY[12]; static int nly;
static int layers_off;   /* 1 while the column desk is projected: a column desk cannot hang a block in the sky (it would draw a pillar from the ground), so floating layers are projected another way (D225, like the tree crowns) */
static const char *layer_kind(int x, int y, int z) {
    if (layers_off) return NULL;
    for (int i = 0; i < nly; i++) { Layer *l = &LY[i]; if (y != l->y || !hm_on || x < 0 || z < 0 || x >= hm_w || z >= hm_h) continue;
        int wet = HM[z][x].wl >= 0; if (!strcmp(l->over, "land") && wet) continue; if (!strcmp(l->over, "water") && !wet) continue;
        unsigned cx = (unsigned)(x / (l->clump > 0 ? l->clump : 1)), cz = (unsigned)(z / (l->clump > 0 ? l->clump : 1));
        unsigned h = cx * 73856093u ^ cz * 19349663u ^ (unsigned)l->seed * 83492791u; h ^= h >> 13; h *= 2654435761u; h ^= h >> 16;
        if ((int)(h % 100u) < l->pct) return l->kind; }
    return NULL;
}
static int load_data(const char *dir) {
    char p[1024], l[512], *f[16]; FILE *fp;
    snprintf(p, sizeof p, "%s/rules.pdl", dir);
    if (!(fp = fopen(p, "r"))) return -1;
    while (fgets(l, sizeof l, fp)) { int n = split(l, f, 16);
        if (n >= 3 && !strcmp(f[0], "RULE") && nr < MAXR) { snprintf(RU[nr].k, NM, "%s", f[1]); RU[nr++].v = atoi(f[2]); }
        else if (n >= 3 && !strcmp(f[0], "TOOL") && nt < MAXT) { snprintf(TL[nt].k, NM, "%s", f[1]); TL[nt++].v = atoi(f[2]); }
        else if (n >= 9 && !strcmp(f[0], "RECIPE") && nrc < 96) { Rcp *c = &RC[nrc++]; snprintf(c->k, NM, "%s", f[1]); snprintf(c->out, NM, "%s", f[2]); c->on = atoi(f[3]); snprintf(c->i1, NM, "%s", f[4]); c->n1 = atoi(f[5]); snprintf(c->i2, NM, "%s", f[6]); c->n2 = atoi(f[7]); snprintf(c->st, NM, "%s", f[8]); }
        else if (n >= 12 && !strcmp(f[0], "GUN") && ngn < MAXG) { Gun *g = &GN[ngn++]; snprintf(g->name, NM, "%s", f[1]); snprintf(g->ammo, NM, "%s", f[2]); snprintf(g->eff, NM, "%s", f[3]); g->dmg = atoi(f[4]); g->range = atoi(f[5]); g->rounds = atoi(f[6]); g->blast = atoi(f[7]); g->fall = atoi(f[8]); g->maxh = atoi(f[9]); g->turns = atoi(f[10]); snprintf(g->dep, NM, "%s", f[11]); }
        else if (n >= 5 && !strcmp(f[0], "BURN") && nbn < MAXG) { Bn *b = &BN[nbn++]; snprintf(b->kind, NM, "%s", f[1]); b->turns = atoi(f[2]); b->catch_pct = atoi(f[3]); snprintf(b->into, NM, "%s", f[4]); }
        else if (n >= 3 && !strcmp(f[0], "MATERIAL") && nmt < 16) { snprintf(MT[nmt].id, NM, "%s", f[1]); MT[nmt++].dens = atoi(f[2]); }
        else if (n >= 5 && !strcmp(f[0], "MODEL") && nmd >= 16) { fprintf(stderr, "vox_op: more than 16 MODEL rows, the rest are refused\n"); }
        else if (n >= 5 && !strcmp(f[0], "MODEL")) { Mdl *m = &MD[nmd++]; snprintf(m->id, NM, "%s", f[1]); m->l = atoi(f[2]); m->w = atoi(f[3]); m->h = atoi(f[4]); }
        else if (n >= 7 && !strcmp(f[0], "PART") && npt < 128) { Part *p = &PT[npt++]; snprintf(p->model, NM, "%s", f[1]); snprintf(p->id, NM, "%s", f[2]); snprintf(p->kind, NM, "%s", f[3]); snprintf(p->mat, NM, "%s", f[4]); p->vol = atoi(f[5]); snprintf(p->att, NM, "%s", f[6]); }
        else if (n >= 5 && !strcmp(f[0], "AXLE") && nax < 8) { Axl *x = &AX[nax++]; snprintf(x->model, NM, "%s", f[1]); snprintf(x->part, NM, "%s", f[2]); x->steered = atoi(f[3]); x->driven = atoi(f[4]); }
        else if (n >= 5 && !strcmp(f[0], "ENGINE") && nen < 16) { Eng *e = &EN[nen++]; snprintf(e->model, NM, "%s", f[1]); snprintf(e->part, NM, "%s", f[2]); e->power = atoi(f[3]); e->fmax = atoi(f[4]); }
        else if (n >= 5 && !strcmp(f[0], "THRUSTER") && nth < 4) { Thr *t = &TH[nth++]; snprintf(t->model, NM, "%s", f[1]); snprintf(t->part, NM, "%s", f[2]); t->force_N = atol(f[3]); t->isp = atoi(f[4]); }
        else if (n >= 5 && !strcmp(f[0], "TANK") && ntk < 4) { Tnk *t = &TK[ntk++]; snprintf(t->model, NM, "%s", f[1]); t->max = atol(f[2]); t->gpu = atol(f[3]); t->per_item = atol(f[4]); }
        else if (n >= 8 && !strcmp(f[0], "SEAT") && nsd < 8) { Seatd *s = &SD[nsd++]; snprintf(s->model, NM, "%s", f[1]); snprintf(s->id, NM, "%s", f[2]); snprintf(s->part, NM, "%s", f[3]); s->f = atoi(f[4]); s->r = atoi(f[5]); snprintf(s->door, NM, "%s", f[6]); snprintf(s->role, NM, "%s", f[7]); }
        else if (n >= 5 && !strcmp(f[0], "DOOR") && ndr < 8) { Doord *d = &DR[ndr++]; snprintf(d->model, NM, "%s", f[1]); snprintf(d->id, NM, "%s", f[2]); d->side = f[3][0]; snprintf(d->key, NM, "%s", f[4]); }
        else if (n >= 3 && !strcmp(f[0], "DAYLIGHT") && ndl < MAXD) { snprintf(DL[ndl].k, NM, "%s", f[1]); DL[ndl++].v = atoi(f[2]); } }
    fclose(fp);
    /* 2026-12-10 (D242): the SMELTING recipes are a PROJECTION of @.apps/rmmc/smelting.pdl (smelt_op gen), kept in their own file beside rules.pdl so nobody hand-edits them: read the RECIPE rows of <data>/smelting.gen.pdl when it exists (no file = nothing changes). */
    snprintf(p, sizeof p, "%s/smelting.gen.pdl", dir);
    if ((fp = fopen(p, "r"))) { while (fgets(l, sizeof l, fp)) { int n = split(l, f, 16);
            if (n >= 9 && !strcmp(f[0], "RECIPE") && nrc < 96) { Rcp *c = &RC[nrc++]; snprintf(c->k, NM, "%s", f[1]); snprintf(c->out, NM, "%s", f[2]); c->on = atoi(f[3]); snprintf(c->i1, NM, "%s", f[4]); c->n1 = atoi(f[5]); snprintf(c->i2, NM, "%s", f[6]); c->n2 = atoi(f[7]); snprintf(c->st, NM, "%s", f[8]); } }
        fclose(fp); }
    snprintf(p, sizeof p, "%s/blocks.pdl", dir);
    if (!(fp = fopen(p, "r"))) return -1;
    while (fgets(l, sizeof l, fp)) { int n = split(l, f, 16);
        if (n >= 9 && !strcmp(f[0], "BLOCK") && nb < MAXB) { Blk *b = &BL[nb++]; snprintf(b->kind, NM, "%s", f[1]); b->hard = atoi(f[2]);
            snprintf(b->tool, NM, "%s", f[3]); b->minp = atoi(f[4]); snprintf(b->drops, NM, "%s", f[5]); b->count = atoi(f[6]); b->solid = atoi(f[7]); b->flam = n >= 12 ? atoi(f[11]) : 0; b->light = n > 9 ? atoi(f[9]) : 0; }   /* column 9 of BLOCK = light (8 is opaque, 10 gravity); D239 */
        else if (n >= 6 && !strcmp(f[0], "PICTURE") && npc < MAXB) { Pic *c = &PC[npc++]; snprintf(c->kind, NM, "%s", f[1]); c->slot = atoi(f[2]); c->r = atoi(f[3]); c->g = atoi(f[4]); c->b = atoi(f[5]); }
        else if (n >= 5 && !strcmp(f[0], "SHADE") && !strcmp(f[1], "pit")) { for (int k = 0; k < 3; k++) SH_PIT[k] = atoi(f[2 + k]); has_pit = 1; }
        else if (n >= 5 && !strcmp(f[0], "SHADE") && !strcmp(f[1], "raise")) { for (int k = 0; k < 3; k++) SH_RAISE[k] = atoi(f[2 + k]); has_raise = 1; }
        else if (n >= 8 && !strcmp(f[0], "LAYER") && nly < 12) { Layer *l = &LY[nly++]; snprintf(l->name, NM, "%s", f[1]); snprintf(l->kind, NM, "%s", f[2]); l->y = atoi(f[3]); l->pct = atoi(f[4]); l->seed = atoi(f[5]); l->clump = atoi(f[6]); snprintf(l->over, 8, "%s", f[7]); l->thick = n >= 9 ? atoi(f[8]) : 1; if (l->thick < 1) l->thick = 1; if (l->thick > 8) l->thick = 8; l->look = 0; if (n >= 10) { if (!strcmp(f[9], "flat")) l->look = 1; else if (!strcmp(f[9], "thin")) l->look = 2; else if (!strcmp(f[9], "dark")) l->look = 3; } }   /* D227: optional fields 9 and 10 = thickness in levels and the look word (puffy flat thin dark); a short row is thickness 1, puffy */
        else if (n >= 4 && !strcmp(f[0], "PLAYER")) { PL[0] = atoi(f[1]); PL[1] = atoi(f[2]); PL[2] = atoi(f[3]); } }
    fclose(fp);
    snprintf(p, sizeof p, "%s/terrain.pdl", dir);
    if (!(fp = fopen(p, "r"))) return -1;
    while (fgets(l, sizeof l, fp)) { int n = split(l, f, 16);
        if (n >= 8 && !strcmp(f[0], "TERRAIN") && nx < MAXX) { Box *b = &BX[nx++]; b->x1 = atoi(f[1]); b->y1 = atoi(f[2]); b->z1 = atoi(f[3]);
            b->x2 = atoi(f[4]); b->y2 = atoi(f[5]); b->z2 = atoi(f[6]); snprintf(b->kind, NM, "%s", f[7]); } }
    fclose(fp);
    for (int bf = 0; bf < 3; bf++) {   /* D238: trees.gen.pdl from the same folder: extra BUILD boxes appended after the building boxes; D239: ore.gen.pdl after the trees */
        snprintf(p, sizeof p, "%s/%s", dir, bf == 0 ? "building.gen.pdl" : bf == 1 ? "trees.gen.pdl" : "ore.gen.pdl");   /* OPTIONAL building layer: BUILD|x1|y1|z1|x2|y2|z2|kind rows, a projection of building.pdl and the seed */
        if ((fp = fopen(p, "r"))) { while (fgets(l, sizeof l, fp)) { int n = split(l, f, 16);
            if (n == 4 && !strcmp(f[0], "DOOR") && nbd < MAXBD) { BD[nbd][0] = atoi(f[1]); BD[nbd][1] = atoi(f[2]); BD[nbd][2] = atoi(f[3]); nbd++; }
            if (n >= 8 && !strcmp(f[0], "BUILD") && nbb < MAXBB) { Box *b = &BB[nbb++]; b->x1 = atoi(f[1]); b->y1 = atoi(f[2]); b->z1 = atoi(f[3]); b->x2 = atoi(f[4]); b->y2 = atoi(f[5]); b->z2 = atoi(f[6]); snprintf(b->kind, NM, "%s", f[7]); } }
            fclose(fp); } }
    snprintf(p, sizeof p, "%s/terrain.heightmap", dir);   /* OPTIONAL second terrain source (2026-11-25, D137): a generated CONFIG, columns of a whole island */
    if ((fp = fopen(p, "r"))) { int rc = load_heightmap(fp); fclose(fp); if (rc) return -2; }
    return 0;
}
static int R(const char *k) { for (int i = 0; i < nr; i++) if (!strcmp(RU[i].k, k)) return RU[i].v; fprintf(stderr, "missing rule %s\n", k); exit(9); }
static long tank_pi(const char *model) { Tnk *t = tnk_of(model); return t ? t->per_item : R("veh_fuel_per_item"); }   /* D207: fuel units one FUEL item makes, per model */
static long tank_max(const char *model) { Tnk *t = tnk_of(model); return t ? t->max : R("veh_tank_max"); }
static int R0(const char *k) { for (int i = 0; i < nr; i++) if (!strcmp(RU[i].k, k)) return RU[i].v; return 0; }   /* an OPTIONAL rule: absent = 0 (D203: a rules.pdl written before veh_fuel_on existed keeps its cars driving, fuel off) */
/* SURVIVAL (D232, 2026-12-08, owner: survival is OPT-IN): a SURVIVAL on|off ledger row (folded, nothing stored) switches the survival rules: every rule k is read as survival_<k> when it exists and survival is on, else as k. Off (the default) = the rules as before, byte for byte. */
static int Rs(const W *w, const char *k, int req) { if (w && w->survival) { char b[96]; snprintf(b, sizeof b, "survival_%s", k); for (int i = 0; i < nr; i++) if (!strcmp(RU[i].k, b)) return RU[i].v; } return req ? R(k) : R0(k); }
static Blk *blk(const char *kind) { for (int i = 0; i < nb; i++) if (!strcmp(BL[i].kind, kind)) return &BL[i]; return NULL; }
static Rcp *rcp(const char *k) { for (int i = 0; i < nrc; i++) if (!strcmp(RC[i].k, k)) return &RC[i]; return NULL; }
static int tool_power(const char *t) { for (int i = 0; i < nt; i++) if (!strcmp(TL[i].k, t)) return TL[i].v; fprintf(stderr, "missing tool %s\n", t); exit(9); }

static Actor *actor(W *w, const char *n, int make) {
    for (int i = 0; i < w->na; i++) if (!strcmp(w->a[i].name, n)) return &w->a[i];
    if (!make || w->na >= MAXA) return NULL;
    Actor *a = &w->a[w->na++]; memset(a, 0, sizeof *a); snprintf(a->name, NM, "%s", n); return a;
}
static int *bag(Actor *a, const char *item, int make) {
    for (int i = 0; i < a->ni; i++) if (!strcmp(a->item[i], item)) return &a->cnt[i];
    if (!make || a->ni >= MAXI) return NULL;
    snprintf(a->item[a->ni], NM, "%s", item); a->cnt[a->ni] = 0; return &a->cnt[a->ni++];
}
static const char *kind_at(W *w, int x, int y, int z) {
    for (int i = w->nc - 1; i >= 0; i--) if (w->c[i].x == x && w->c[i].y == y && w->c[i].z == z) return w->c[i].kind;
    if (nbd) { int j = bd_find(x, y, z); if (j >= 0 && w->bdo[j]) return "air"; }   /* an OPEN building door (a BDOOR fact) is air */
    for (int i = nbb - 1; i >= 0; i--) { Box *b = &BB[i]; if (x >= b->x1 && x <= b->x2 && y >= b->y1 && y <= b->y2 && z >= b->z1 && z <= b->z2) return b->kind; }
    { const char *h = hm_kind(x, y, z); if (h && strcmp(h, "air")) return h; const char *ly = layer_kind(x, y, z); if (ly) return ly; if (h) return h; }
    for (int i = nx - 1; i >= 0; i--) { Box *b = &BX[i];
        if (x >= b->x1 && x <= b->x2 && y >= b->y1 && y <= b->y2 && z >= b->z1 && z <= b->z2) return b->kind; }
    return "air";
}
static int solid_at(W *w, int x, int y, int z) { Blk *b = blk(kind_at(w, x, y, z)); return b && b->solid; }
static void set_cell(W *w, int x, int y, int z, const char *kind) {
    for (int i = 0; i < w->nc; i++) if (w->c[i].x == x && w->c[i].y == y && w->c[i].z == z) { snprintf(w->c[i].kind, NM, "%s", kind); return; }
    if (w->nc < MAXC) { Cell *c = &w->c[w->nc++]; c->x = x; c->y = y; c->z = z; snprintf(c->kind, NM, "%s", kind); }
}
static int *dmg_at(W *w, int x, int y, int z, int make) {
    for (int i = 0; i < w->nd; i++) if (w->d[i].x == x && w->d[i].y == y && w->d[i].z == z) return &w->d[i].prog;
    if (!make || w->nd >= MAXC) return NULL;
    Dmg *d = &w->d[w->nd++]; d->x = x; d->y = y; d->z = z; d->prog = 0; return &d->prog;
}

static int ent_find(Ent *e, int n, int x, int y, int z) { for (int i = 0; i < n; i++) if (e[i].x == x && e[i].y == y && e[i].z == z) return i; return -1; }
static void ent_add(Ent *e, int *n, int x, int y, int z, int start) { int i = ent_find(e, *n, x, y, z); if (i >= 0) { e[i].start = start; return; } if (*n < MAXF) { e[*n].x = x; e[*n].y = y; e[*n].z = z; e[*n].start = start; (*n)++; } }
static void ent_rm(Ent *e, int *n, int x, int y, int z) { int i = ent_find(e, *n, x, y, z); if (i >= 0) { e[i] = e[--(*n)]; } }
static void cell_changed(W *w, int x, int y, int z) { ent_rm(w->fire, &w->nf, x, y, z); ent_rm(w->flow, &w->nfl, x, y, z); }   /* a mined or placed cell is no longer burning or flowing */
static Mdl *mdl_find(const char *id); static Veh *veh_find(W *w, const char *id); static Seatd *seat_find(const char *model, const char *id); static int door_idx(const char *model, const char *id); static int door_slot(const char *model, int di);   /* defined with the vehicle verbs */
/* health (D220): hp = RULE hp_max - hurt, both FOLDED from the ledger (nothing is stored). hp_max missing or 0 = health OFF, so every older ledger folds exactly as before.
 * At hp 0 the actor dies: it stands on its spawn point again with hurt 0 and hunger 0, and the death is counted (deaths; ldt = the turn).
 * DROPS (D222): RULE death_drop_pct percent of every stack in the bag stays on the ground WHERE THE BODY FELL (a pile, folded; 0 or missing = keep everything, the H1 behaviour; Minecraft = 100). Real: belongings do not
 * vanish with the body. The pile rests on its cell (GAME CONVENTION: no falling and no despawn yet). A full pile table keeps the items in the bag (never lost). Anyone can take it (pickup verb). */
static void hp_check(W *w, Actor *a, int turn) {
    int hm = Rs(w, "hp_max", 0); if (hm <= 0 || a->hurt < hm) return;
    int pct = R0("death_drop_pct"); if (pct > 100) pct = 100;
    if (pct > 0 && a->has) for (int i = 0; i < a->ni; i++) {
        int d = a->cnt[i] * pct / 100; if (d <= 0) continue;
        int k = -1; for (int j = 0; j < w->np; j++) if (w->pile[j].x == a->x && w->pile[j].y == a->y && w->pile[j].z == a->z && !strcmp(w->pile[j].item, a->item[i])) k = j;
        if (k < 0 && w->np < MAXP) { k = w->np++; w->pile[k].x = a->x; w->pile[k].y = a->y; w->pile[k].z = a->z; w->pile[k].n = 0; snprintf(w->pile[k].item, NM, "%s", a->item[i]); }
        if (k >= 0) { w->pile[k].n += d; a->cnt[i] -= d; }
    }
    a->deaths++; a->ldt = turn; a->hurt = 0; a->hunger = 0; a->rveh[0] = 0; a->rseat[0] = 0;
    if (a->has) { a->x = a->sx; a->y = a->sy; a->z = a->sz; }
}
/* the fold: ledger rows -> world */
static void fold_rows(W *w, FILE *L) {   /* the row loop alone: folds from L's CURRENT position to the end into the state already in w (D151) */
    char l[512], *f[10];
    while (fgets(l, sizeof l, L)) { int n = split(l, f, 10);
        if (n >= 5 && !strcmp(f[0], "GIVE")) { Actor *a = actor(w, f[1], 1); int *c = a ? bag(a, f[2], 1) : NULL; if (c) *c += atoi(f[3]); }
        else if (n >= 5 && !strcmp(f[0], "MOVE")) { Actor *a = actor(w, f[1], 1); if (a) { if (!a->has) { a->sx = atoi(f[2]); a->sy = atoi(f[3]); a->sz = atoi(f[4]); } a->x = atoi(f[2]); a->y = atoi(f[3]); a->z = atoi(f[4]); a->has = 1; } }
        else if (n >= 5 && !strcmp(f[0], "SPAWNPOINT")) { Actor *a = actor(w, f[1], 1); if (a) { a->sx = atoi(f[2]); a->sy = atoi(f[3]); a->sz = atoi(f[4]); } }
        else if (n >= 3 && !strcmp(f[0], "RESET")) { Actor *a = actor(w, f[1], 1); if (a && a->has) { a->x = a->sx; a->y = a->sy; a->z = a->sz; } }
        else if (n >= 3 && !strcmp(f[0], "FACE")) { Actor *a = actor(w, f[1], 1); if (a) a->dir = f[2][0]; }
        else if (n >= 3 && !strcmp(f[0], "SEAT")) { Actor *a = actor(w, f[1], 1); if (a) a->seat = !strcmp(f[2], "human") ? 1 : 2; }
        else if (n >= 3 && !strcmp(f[0], "SURVIVAL")) w->survival = !strcmp(f[2], "on");   /* D232: survival is a WORLD fact, a ledger row; the rules read survival_<k> while it is on */
        else if (n >= 8 && !strcmp(f[0], "DAMAGE")) { int *p = dmg_at(w, atoi(f[3]), atoi(f[4]), atoi(f[5]), 1); if (p) *p = atoi(f[7]); }
        else if (n >= 8 && !strcmp(f[0], "HIT")) { int *p = dmg_at(w, atoi(f[3]), atoi(f[4]), atoi(f[5]), 1); if (p) *p = atoi(f[7]); }   /* a shot's damage: the same durability table as a mined DAMAGE row (D158) */
        else if (n >= 6 && !strcmp(f[0], "SHOT")) { Actor *a = actor(w, f[1], 1); int *c = a ? bag(a, f[3], 0) : NULL; if (c) *c -= atoi(f[4]); }   /* SHOT | actor | weapon | ammo | n | aim */
        else if (n >= 7 && !strcmp(f[0], "IGNITE")) ent_add(w->fire, &w->nf, atoi(f[3]), atoi(f[4]), atoi(f[5]), atoi(f[6]));
        else if (n >= 5 && !strcmp(f[0], "SPREAD")) ent_add(w->fire, &w->nf, atoi(f[1]), atoi(f[2]), atoi(f[3]), atoi(f[4]));
        else if (n >= 5 && !strcmp(f[0], "BURNOUT")) { int x = atoi(f[1]), y = atoi(f[2]), z = atoi(f[3]); set_cell(w, x, y, z, f[4]); ent_rm(w->fire, &w->nf, x, y, z); int *p = dmg_at(w, x, y, z, 0); if (p) *p = 0; }
        else if (n >= 7 && !strcmp(f[0], "EXTING")) { int x = atoi(f[3]), y = atoi(f[4]), z = atoi(f[5]); ent_rm(w->fire, &w->nf, x, y, z); if (strcmp(f[6], kind_at(w, x, y, z))) set_cell(w, x, y, z, f[6]); }
        else if (n >= 8 && !strcmp(f[0], "WATER")) { int x = atoi(f[3]), y = atoi(f[4]), z = atoi(f[5]); set_cell(w, x, y, z, f[6]); ent_add(w->flow, &w->nfl, x, y, z, atoi(f[7])); }
        else if (n >= 6 && !strcmp(f[0], "FLOW")) { int x = atoi(f[1]), y = atoi(f[2]), z = atoi(f[3]); set_cell(w, x, y, z, f[4]); ent_add(w->flow, &w->nfl, x, y, z, atoi(f[5])); }
        else if (n >= 4 && !strcmp(f[0], "DRY")) { int x = atoi(f[1]), y = atoi(f[2]), z = atoi(f[3]); set_cell(w, x, y, z, "air"); ent_rm(w->flow, &w->nfl, x, y, z); }
        else if (n >= 5 && !strcmp(f[0], "MINE")) { int x = atoi(f[2]), y = atoi(f[3]), z = atoi(f[4]); set_cell(w, x, y, z, "air"); int *p = dmg_at(w, x, y, z, 0); if (p) *p = 0; cell_changed(w, x, y, z); }
        else if (n >= 4 && !strcmp(f[0], "DROP")) { Actor *a = actor(w, f[1], 1); int *c = a ? bag(a, f[2], 1) : NULL; if (c) *c += atoi(f[3]); }
        else if (n >= 6 && !strcmp(f[0], "PLACE")) { Actor *a = actor(w, f[1], 1); int *c = a ? bag(a, f[2], 0) : NULL; if (c) *c -= 1;
            set_cell(w, atoi(f[3]), atoi(f[4]), atoi(f[5]), f[2]); int *p = dmg_at(w, atoi(f[3]), atoi(f[4]), atoi(f[5]), 0); if (p) *p = 0; cell_changed(w, atoi(f[3]), atoi(f[4]), atoi(f[5])); }
        else if (n >= 5 && !strcmp(f[0], "CRAFT")) { Actor *a = actor(w, f[1], 1); Rcp *r = rcp(f[2]); if (a && r) { int *c = bag(a, r->i1, 0); if (c) *c -= r->n1; if (strcmp(r->i2, "-")) { c = bag(a, r->i2, 0); if (c) *c -= r->n2; } c = bag(a, r->out, 1); if (c) *c += r->on; } }
        else if (n >= 4 && !strcmp(f[0], "HURT")) { Actor *a = actor(w, f[1], 1); if (a) { a->hurt += atoi(f[2]); hp_check(w, a, w->turn); } }   /* D220: a damage SOURCE row; hp and death are folded from it */
        else if (n >= 7 && !strcmp(f[0], "TAKE")) {   /* D222: a DERIVED row of the pickup verb: TAKE|actor|item|n|x|y|z lowers that pile and fills the bag */
            Actor *a = actor(w, f[1], 1); int q = atoi(f[3]), px = atoi(f[4]), py = atoi(f[5]), pz = atoi(f[6]);
            for (int j = 0; j < w->np; j++) if (w->pile[j].x == px && w->pile[j].y == py && w->pile[j].z == pz && !strcmp(w->pile[j].item, f[2])) {
                w->pile[j].n -= q; if (w->pile[j].n <= 0) w->pile[j] = w->pile[--w->np]; break; }
            int *c = a ? bag(a, f[2], 1) : NULL; if (c) *c += q; }
        else if (n >= 4 && !strcmp(f[0], "EAT")) { Actor *a = actor(w, f[1], 1); int *c = a ? bag(a, f[2], 0) : NULL; if (c) *c -= 1;
            if (a) { a->hunger -= atoi(f[3]); if (a->hunger < 0) a->hunger = 0; } }
        else if (n >= 7 && !strcmp(f[0], "VSPAWN")) { Mdl *m = mdl_find(f[2]); if (m && w->nv < MAXV) { Veh *v = &w->v[w->nv++]; memset(v, 0, sizeof *v); snprintf(v->id, NM, "%s", f[1]); snprintf(v->model, NM, "%s", f[2]); v->x = atoi(f[3]); v->y = atoi(f[4]); v->z = atoi(f[5]); v->dir = f[6][0];
            for (int i = 0; i < ndr; i++) if (!strcmp(DR[i].model, f[2])) { int k = door_slot(f[2], i); if (k < 8) v->dst[k] = strcmp(DR[i].key, "-") ? 0 : 1; } } }   /* a door with a key row starts locked, one without starts closed */
        else if (n >= 6 && !strcmp(f[0], "BDOOR")) bd_set(w->bdo, atoi(f[2]), atoi(f[3]), atoi(f[4]), !strcmp(f[5], "open"));
        else if (n >= 5 && !strcmp(f[0], "VDOOR")) { Veh *v = veh_find(w, f[2]); int di = v ? door_idx(v->model, f[3]) : -1; if (di >= 0) v->dst[door_slot(v->model, di)] = !strcmp(f[4], "open") ? 2 : 1; }
        else if (n >= 4 && !strcmp(f[0], "VENTER")) { Actor *a = actor(w, f[1], 1); if (a) { snprintf(a->rveh, NM, "%s", f[2]); snprintf(a->rseat, NM, "%s", f[3]); } }
        else if (n >= 3 && !strcmp(f[0], "VEXIT")) { Actor *a = actor(w, f[1], 1); Veh *v = veh_find(w, f[2]); Seatd *s = v && a ? seat_find(v->model, a->rseat) : NULL; int di = s ? door_idx(v->model, s->door) : -1;
            if (di >= 0) { v->dst[door_slot(v->model, di)] = 2; } /* getting out opens the door by itself */
            if (a) { a->rveh[0] = 0; a->rseat[0] = 0; } }
        else if (n >= 3 && !strcmp(f[0], "VODO")) { Veh *v = veh_find(w, f[1]); if (v) v->odo = atol(f[2]); }
        else if (n >= 9 && !strcmp(f[0], "VPOS")) { Veh *v = veh_find(w, f[1]); if (v) { v->x = atoi(f[2]); v->y = atoi(f[3]); v->z = atoi(f[4]); v->dir = f[5][0]; v->v = atol(f[6]); v->rem = atol(f[7]); v->cd = atoi(f[8]); } }
        else if (n >= 3 && !strcmp(f[0], "VHIT")) { Veh *v = veh_find(w, f[1]); if (v) v->hit += atol(f[2]); }   /* D216: a hit is a source row; the fold keeps the sum */
        else if (n >= 4 && !strcmp(f[0], "VFUEL")) { Actor *a = actor(w, f[1], 1); Veh *v = veh_find(w, f[2]); int *c = a ? bag(a, "fuel", 0) : NULL; if (c) *c -= atoi(f[3]); if (v) v->fuel += atol(f[3]) * tank_pi(v->model); }
        else if (n >= 8 && !strcmp(f[0], "VFLY")) { Veh *v = veh_find(w, f[1]); if (v) { v->alt = atol(f[2]); v->vr = atol(f[3]); v->vt = atol(f[4]); v->down = atol(f[5]); v->pitch = atoi(f[6]); v->fst = atoi(f[7]); } }   /* D207: derived, the flight state after a drive row of a rocket */   /* D202: refuelling moves bag items into the tank */
        else if (n >= 3 && !strcmp(f[0], "VBURN")) { Veh *v = veh_find(w, f[1]); if (v) v->fuel = atol(f[2]); }   /* D202: derived, what is left after a drive row */
        else if (n >= 7 && !strcmp(f[0], "RIDE")) { Actor *a = actor(w, f[1], 1); if (a) { a->x = atoi(f[4]); a->y = atoi(f[5]); a->z = atoi(f[6]); a->has = 1; } }
        else if (n >= 5 && !strcmp(f[0], "LAND")) { Actor *a = actor(w, f[1], 1); if (a) { a->x = atoi(f[2]); a->y = atoi(f[3]); a->z = atoi(f[4]); a->has = 1; } }
        else if (n >= 3 && !strcmp(f[0], "TURN")) { int t = atoi(f[1]), hpt = Rs(w, "hunger_per_turn", 1), hmax = Rs(w, "hunger_max", 1);
            if (Rs(w, "hp_max", 0) <= 0) {
                for (int i = 0; i < w->na; i++) if (w->a[i].has) { w->a[i].hunger += (t - w->turn) * hpt; if (w->a[i].hunger > hmax) w->a[i].hunger = hmax; }
            } else {   /* health on (D220): one step per turn passed: hunger, then starvation damage or regeneration, then death */
                int slp_every = !strcmp(f[2], "sleep") ? Rs(w, "sleep_hunger_every", 0) : 0, hm = Rs(w, "hp_max", 0), sd = Rs(w, "starve_dmg", 0), rg = Rs(w, "regen_hunger_max", 0), rt = Rs(w, "regen_turns", 0), fl = Rs(w, "starve_floor", 0);
                for (int k = w->turn + 1; k <= t; k++) for (int i = 0; i < w->na; i++) if (w->a[i].has) { Actor *a = &w->a[i];
                    if (!slp_every || k % slp_every == 0) a->hunger += hpt; if (a->hunger > hmax) a->hunger = hmax;   /* D234: while the turns are a SLEEP a body gets hungry only every survival_sleep_hunger_every-th turn (absent = every turn) */
                    if (a->hunger >= hmax) { if (sd > 0 && hm - a->hurt > fl) { a->hurt += sd; if (hm - a->hurt < fl) a->hurt = hm - fl; } }   /* starvation stops at hp starve_floor (Minecraft: Easy 10, Normal 1, Hard 0) */
                    else if (a->hunger <= rg && a->hurt > 0 && rt > 0 && k % rt == 0) a->hurt--;   /* regeneration: one hp per regen_turns turns while fed */
                    hp_check(w, a, k); } }
            w->turn = t; } }
}
static void fold(W *w, FILE *L) { memset(w, 0, sizeof *w); rewind(L); fold_rows(w, L); }
/* hunger rises only on TURN rows (manual turns; no wall clock): every actor that has spawned gains hunger_per_turn per turn, capped at hunger_max; EAT lowers it */
static int food_value(const W *w, const char *item) {   /* RULE food_<item> (survival_food_<item> when survival is on); -1 = not food */
    if (w && w->survival) { char sk[NM + 24]; snprintf(sk, sizeof sk, "survival_food_%s", item); for (int i = 0; i < nr; i++) if (!strcmp(RU[i].k, sk)) return RU[i].v; }
    char k[NM + 8]; snprintf(k, sizeof k, "food_%s", item);
    for (int i = 0; i < nr; i++) if (!strcmp(RU[i].k, k)) return RU[i].v;
    return -1;
}
static long total_min(int turn) { return (long)R("start_minute") + (long)turn * R("minutes_per_turn"); }
static int minute_of(int turn) { return (int)(total_min(turn) % R("day_minutes")); }
static int light_of(int minute) {
    for (int i = 0; i + 1 < ndl; i++) { int m0 = atoi(DL[i].k), m1 = atoi(DL[i + 1].k);
        if (minute >= m0 && minute <= m1) return m1 == m0 ? DL[i].v : DL[i].v + (DL[i + 1].v - DL[i].v) * (minute - m0) / (m1 - m0); }
    fprintf(stderr, "missing DAYLIGHT row for minute %d\n", minute); exit(9);
}
/* one buffered write: a refusal never reaches here */
static int commit(FILE *L, const char *buf) { if (g_ofl) { fprintf(stderr, "refused: too many rows for one verb\n"); exit(21); } fseek(L, 0, SEEK_END); fputs(buf, L); fflush(L); return 0; }
static int inb(int x, int y, int z) { return x >= 0 && y >= 0 && z >= 0 && x <= R("world_x_max") && y <= R("world_y_max") && z <= R("world_z_max"); }
static int in_reach(Actor *a, int x, int y, int z, int r) { int dx = a->x - x, dy = a->y - y, dz = a->z - z; return dx * dx + dy * dy + dz * dz <= r * r; }
static int word_ok(const char *s) { if (!*s || strlen(s) >= NM) return 0; for (; *s; s++) if (!isalnum((unsigned char)*s) && *s != '_' && *s != '-' && *s != '.') return 0; return 1; }

/* ---- D159 fire and water, D158 guns: the SIM. A verb works on a small copy of the fire and flow lists plus a short overlay of cell and damage changes (S): the fold in w is never touched while a verb runs
 * (the incremental replay folds the same rows later, D151), and everything the verb decides is WRITTEN as rows. tick() is the whole fire and water rule for ONE turn; adv() runs it for every turn a verb advances,
 * BEFORE that verb's TURN row, and stops early once nothing can change any more (so `wait 10000` with nothing burning costs one check). A random chance is a pure hash of (rule seed, turn, cell). ---- */
static W *SW;
static struct { Ent fire[MAXF]; int nf; Ent flow[MAXF]; int nfl; struct { int x, y, z; char kind[NM]; } ov[1024]; int nov; struct { int x, y, z, prog; } dm[1024]; int ndm; } S;
static void sim_begin(W *w) { SW = w; S.nf = w->nf; memcpy(S.fire, w->fire, sizeof(Ent) * (size_t)w->nf); S.nfl = w->nfl; memcpy(S.flow, w->flow, sizeof(Ent) * (size_t)w->nfl); S.nov = S.ndm = 0; g_ofl = 0; }
static const char *sk(int x, int y, int z) { for (int i = S.nov - 1; i >= 0; i--) if (S.ov[i].x == x && S.ov[i].y == y && S.ov[i].z == z) return S.ov[i].kind; return kind_at(SW, x, y, z); }
static void s_set(int x, int y, int z, const char *k) { for (int i = 0; i < S.nov; i++) if (S.ov[i].x == x && S.ov[i].y == y && S.ov[i].z == z) { snprintf(S.ov[i].kind, NM, "%s", k); return; }
    if (S.nov < 1024) { S.ov[S.nov].x = x; S.ov[S.nov].y = y; S.ov[S.nov].z = z; snprintf(S.ov[S.nov++].kind, NM, "%s", k); } else g_ofl = 1; }
static int s_dmg(int x, int y, int z) { for (int i = 0; i < S.ndm; i++) if (S.dm[i].x == x && S.dm[i].y == y && S.dm[i].z == z) return S.dm[i].prog; int *p = dmg_at(SW, x, y, z, 0); return p ? *p : 0; }
static void s_setdmg(int x, int y, int z, int v) { for (int i = 0; i < S.ndm; i++) if (S.dm[i].x == x && S.dm[i].y == y && S.dm[i].z == z) { S.dm[i].prog = v; return; }
    if (S.ndm < 1024) { S.dm[S.ndm].x = x; S.dm[S.ndm].y = y; S.dm[S.ndm].z = z; S.dm[S.ndm++].prog = v; } else g_ofl = 1; }
static void ap(char *o, const char *fmt, ...) { size_t n = strlen(o); va_list v; if (n + 400 >= OBZ) { g_ofl = 1; return; } va_start(v, fmt); vsnprintf(o + n, OBZ - n, fmt, v); va_end(v); }
static Gun *gun(const char *n) { for (int i = 0; i < ngn; i++) if (!strcmp(GN[i].name, n)) return &GN[i]; return NULL; }
static Bn *burn(const char *k) { Blk *b = blk(k); if (!b || !b->flam) return NULL; for (int i = 0; i < nbn; i++) if (!strcmp(BN[i].kind, k)) return &BN[i]; return NULL; }   /* flammable needs BOTH the blocks.pdl flag and a BURN row */
static int roll100(int t, int x, int y, int z) {
    unsigned h = (unsigned)R("fire_seed") * 2654435761u; h ^= (unsigned)t * 0x9E3779B1u; h = (h ^ (h >> 15)) * 0x85EBCA6Bu; h ^= (unsigned)(x + 1) * 0xC2B2AE35u; h = (h ^ (h >> 13)) * 0x27D4EB2Fu;
    h ^= (unsigned)(y + 7) * 0x165667B1u; h = (h ^ (h >> 16)) * 0x7FEB352Du; h ^= (unsigned)(z + 13) * 0x846CA68Bu; h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; return (int)(h % 100u); }
static int cmp_ent(const void *pa, const void *pb) { const Ent *a = pa, *b = pb; if (a->z != b->z) return a->z - b->z; if (a->y != b->y) return a->y - b->y; return a->x - b->x; }
static int is_air(const char *k) { return !strcmp(k, "air"); }
static int tick(char *o, int t) {   /* one turn of fire then water; returns how many rows it wrote */
    int changed = 0;
    if (S.nf) { Ent snap[MAXF]; int n0 = S.nf, cap = R("fire_cells_per_turn"), done = 0; memcpy(snap, S.fire, sizeof(Ent) * (size_t)n0); qsort(snap, (size_t)n0, sizeof(Ent), cmp_ent);
        static const int dd[6][3] = { {0,1,0}, {1,0,0}, {-1,0,0}, {0,0,1}, {0,0,-1}, {0,-1,0} };
        for (int i = 0; i < n0 && done < cap; i++) { done++; Ent f = snap[i]; if (ent_find(S.fire, S.nf, f.x, f.y, f.z) < 0) continue;
            const char *k = sk(f.x, f.y, f.z); Bn *b = burn(k);
            if (!b) { ap(o, "BURNOUT | %d | %d | %d | %s\n", f.x, f.y, f.z, k); ent_rm(S.fire, &S.nf, f.x, f.y, f.z); changed++; continue; }
            if (t - f.start >= b->turns) { ap(o, "BURNOUT | %d | %d | %d | %s\n", f.x, f.y, f.z, b->into); s_set(f.x, f.y, f.z, b->into); ent_rm(S.fire, &S.nf, f.x, f.y, f.z); changed++; continue; }
            for (int d = 0; d < 6; d++) { int nx = f.x + dd[d][0], ny = f.y + dd[d][1], nz = f.z + dd[d][2]; if (!inb(nx, ny, nz)) continue;
                Bn *nb = burn(sk(nx, ny, nz)); if (!nb || S.nf >= MAXF || ent_find(S.fire, S.nf, nx, ny, nz) >= 0) continue;
                if (roll100(t, nx, ny, nz) < nb->catch_pct) { ap(o, "SPREAD | %d | %d | %d | %d\n", nx, ny, nz, t); ent_add(S.fire, &S.nf, nx, ny, nz, t); changed++; } } } }
    if (S.nfl) { Ent snap[MAXF]; int n0 = S.nfl, cap = R("flow_cells_per_turn"), made = 0, dry = R("water_dry_turns"), spread = R("water_spread"); memcpy(snap, S.flow, sizeof(Ent) * (size_t)n0); qsort(snap, (size_t)n0, sizeof(Ent), cmp_ent);
        static const int hd[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
        for (int i = 0; i < n0; i++) { Ent e = snap[i]; const char *k = sk(e.x, e.y, e.z);
            if (strncmp(k, "water", 5)) { ent_rm(S.flow, &S.nfl, e.x, e.y, e.z); continue; }
            int src = !strcmp(k, "water"), lvl = src ? spread : atoi(k + 7);
            if (!src && dry > 0 && t - e.start >= dry) { ap(o, "DRY | %d | %d | %d\n", e.x, e.y, e.z); s_set(e.x, e.y, e.z, "air"); ent_rm(S.flow, &S.nfl, e.x, e.y, e.z); changed++; continue; }
            if (made >= cap || S.nfl >= MAXF) continue;
            char nm[NM];
            if (e.y > 0 && is_air(sk(e.x, e.y - 1, e.z))) { snprintf(nm, NM, "water_f%d", spread); ap(o, "FLOW | %d | %d | %d | %s | %d\n", e.x, e.y - 1, e.z, nm, t); s_set(e.x, e.y - 1, e.z, nm); ent_add(S.flow, &S.nfl, e.x, e.y - 1, e.z, t); made++; changed++; continue; }
            if (lvl > 1) for (int d = 0; d < 4 && made < cap; d++) { int nx = e.x + hd[d][0], nz = e.z + hd[d][1]; if (!inb(nx, e.y, nz) || !is_air(sk(nx, e.y, nz))) continue;
                snprintf(nm, NM, "water_f%d", lvl - 1); ap(o, "FLOW | %d | %d | %d | %s | %d\n", nx, e.y, nz, nm, t); s_set(nx, e.y, nz, nm); ent_add(S.flow, &S.nfl, nx, e.y, nz, t); made++; changed++; } } }
    return changed;
}
static int tick_pending(void) {   /* can a later turn still change anything? fire always can; flowing water can only by drying */
    if (S.nf) return 1; if (R("water_dry_turns") <= 0) return 0;
    for (int i = 0; i < S.nfl; i++) if (strcmp(sk(S.flow[i].x, S.flow[i].y, S.flow[i].z), "water")) return 1; return 0; }
static void adv(char *o, int turn, int n, const char *verb) {   /* fire and water ticks of every turn passed, then the TURN row + one DAY row per midnight crossed */
    int dm = R("day_minutes"); long d0 = total_min(turn) / dm, d1 = total_min(turn + n) / dm; char t[96];
    if (S.nf || S.nfl) for (int k = 1; k <= n; k++) { int ch = tick(o, turn + k); if (!ch && !tick_pending()) break; }
    snprintf(t, sizeof t, "TURN | %d | %s\n", turn + n, verb); strcat(o, t);
    for (long d = d0 + 1; d <= d1; d++) { snprintf(t, sizeof t, "DAY | %ld\n", d); strcat(o, t); }
}

static int v_give(W *w, FILE *L, const char *an, const char *item, int n, const char *why) {
    int smax = R("stack_max"); if (!word_ok(an) || !word_ok(item) || !word_ok(why) || n < 1 || n > smax) return 2;
    Actor *a = actor(w, an, 1); if (!a) return 2; int *c = bag(a, item, 0);
    if ((c ? *c : 0) + n > smax) { fprintf(stderr, "refused: bag full\n"); return 21; }
    char o[256]; snprintf(o, sizeof o, "GIVE | %s | %s | %d | %s\n", an, item, n, why); commit(L, o); fprintf(OUT, "ok\n"); return 0;
}
/* pickup <actor> (D222): take every pile within RULE pickup_reach cells (Chebyshev) of the actor. ANYONE can take any pile (Minecraft, and the rpg-space take_range design). The ledger gets ONE intent row
 * `PICKUP | actor | reach` and one DERIVED `TAKE | actor | item | n | x | y | z` per pile taken (regenerated on replay, like MINE and DROP). A pile is taken as far as the bag has room (RULE stack_max per item
 * and a free bag slot); what does not fit stays on the ground. No turn passes. Refused: 2 usage, 10 unknown actor, 37 pickup is off (no RULE pickup_reach), 38 nothing within reach, 21 the bag is full. */
static int v_pickup(W *w, FILE *L, const char *an) {
    int reach = R0("pickup_reach"), smax = R("stack_max"); if (!word_ok(an)) return 2;
    if (reach <= 0) { fprintf(stderr, "refused: pickup is off (no RULE pickup_reach)\n"); return 37; }
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    char *o = OBUF; char t[200]; int any = 0, nrows = 0; char ti[16][NM]; int tn[16]; int nt = 0;
    snprintf(o, OBZ, "PICKUP | %s | %d\n", an, reach);
    for (int j = 0; j < w->np; j++) {
        Pile *p = &w->pile[j];
        if (abs(p->x - a->x) > reach || abs(p->y - a->y) > reach || abs(p->z - a->z) > reach) continue;
        any = 1;
        int *c = bag(a, p->item, 0); int have = c ? *c : 0; int slot_ok = c != NULL || a->ni < MAXI;
        int k = -1; for (int u = 0; u < nt; u++) if (!strcmp(ti[u], p->item)) k = u;
        if (k < 0 && nt < 16) { k = nt++; snprintf(ti[k], NM, "%s", p->item); tn[k] = 0; }
        int already = k >= 0 ? tn[k] : 0, room = smax - have - already; int q = !slot_ok ? 0 : (p->n < room ? p->n : room);
        if (q <= 0) continue;
        if (k >= 0) tn[k] += q;
        snprintf(t, sizeof t, "TAKE | %s | %s | %d | %d | %d | %d\n", an, p->item, q, p->x, p->y, p->z); strcat(o, t); nrows++;
    }
    if (!any) { fprintf(stderr, "refused: nothing to pick up within reach\n"); return 38; }
    if (!nrows) { fprintf(stderr, "refused: bag full\n"); return 21; }
    commit(L, o); fprintf(OUT, "took=%d\n", nrows); return 0;
}
/* hurt <actor> <n> <why> (D220): a SOURCE row, damage taken now (no turn passes). hp left and death are folded from it. Refused: 2 usage, 10 unknown actor, 36 health is off (no RULE hp_max).
 * Later damage sources (a mob, a fall, fire, a gun) are more of these rows, so the death rule never changes. */
static int v_hurt(W *w, FILE *L, const char *an, int n, const char *why) {
    if (!word_ok(an) || !word_ok(why) || n < 1 || n > 1000) return 2;
    if (Rs(w, "hp_max", 0) <= 0) { fprintf(stderr, "refused: health is off (no RULE hp_max)\n"); return 36; }
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    char o[256]; snprintf(o, sizeof o, "HURT | %s | %d | %s\n", an, n, why); commit(L, o); fprintf(OUT, "hurt=%d\n", n); return 0;
}
static int v_move(W *w, FILE *L, const char *an, int x, int y, int z) {
    int mm = R("move_max"), tm = R("turns_move"); if (!word_ok(an)) return 2;
    if (!inb(x, y, z)) { fprintf(stderr, "refused: out of bounds\n"); return 11; }
    if (solid_at(w, x, y, z)) { fprintf(stderr, "refused: cell is solid\n"); return 18; }
    Actor *a = actor(w, an, 0); if (a && a->rveh[0]) { fprintf(stderr, "refused: you are in a car, get out first\n"); return 29; }
    if (a && a->has) { int d = abs(a->x - x) + abs(a->y - y) + abs(a->z - z); if (d > mm || d == 0) { fprintf(stderr, "refused: step\n"); return 18; } }
    else if (!actor(w, an, 1)) return 2;
    char *o = OBUF; snprintf(o, OBZ, "MOVE | %s | %d | %d | %d\n", an, x, y, z); adv(o, w->turn, tm, "move"); commit(L, o); fprintf(OUT, "at=%d,%d,%d\n", x, y, z); return 0;
}
/* vpath <actor> <x> <y> <z> (2026-12-01, a reusable walk): breadth-first search over walkable cells (air with solid ground below, one cell up or down per step) inside a box around the actor and the target, then one MOVE row per step through v_move. Refused 19 when no route exists in the box; the search runs before any row is written, so a missing route writes nothing. */
static int v_path(W *w, FILE *L, const char *an, int tx, int ty, int tz) {
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    if (!inb(tx, ty, tz) || solid_at(w, tx, ty, tz)) { fprintf(stderr, "refused: target is solid or out of bounds\n"); return 18; }
    int x0 = (a->x < tx ? a->x : tx) - 6, x1 = (a->x > tx ? a->x : tx) + 6, z0 = (a->z < tz ? a->z : tz) - 6, z1 = (a->z > tz ? a->z : tz) + 6;
    int ymax = (a->y > ty ? a->y : ty) + 3; int W2 = x1 - x0 + 1, D2 = z1 - z0 + 1, HH = ymax + 1;
    long N = (long)W2 * D2 * HH; int *prev = malloc(sizeof(int) * N); int *q = malloc(sizeof(int) * N);
    if (!prev || !q) { free(prev); free(q); return 19; }
    for (long i = 0; i < N; i++) prev[i] = -2;
    long start = ((long)(a->x - x0) * D2 + (a->z - z0)) * HH + a->y, goal = ((long)(tx - x0) * D2 + (tz - z0)) * HH + ty;
    int h = 0, t = 0, found = 0; q[t++] = (int)start; prev[start] = -1;
    static const int dxs[4] = { 1, -1, 0, 0 }, dzs[4] = { 0, 0, 1, -1 };
    while (h < t && !found) { long cur = q[h++]; int y = (int)(cur % HH); long rr = cur / HH; int z = (int)(rr % D2) + z0, x = (int)(rr / D2) + x0;
        for (int k = 0; k < 4 && !found; k++) for (int dy = -1; dy <= 1 && !found; dy++) {
            int nx = x + dxs[k], nz = z + dzs[k], ny = y + dy;
            if (nx < x0 || nx > x1 || nz < z0 || nz > z1 || ny < 0 || ny > ymax) continue;
            if (solid_at(w, nx, ny, nz) || !solid_at(w, nx, ny - 1, nz)) continue;
            long id = ((long)(nx - x0) * D2 + (nz - z0)) * HH + ny; if (prev[id] != -2) continue;
            prev[id] = (int)cur; q[t++] = (int)id; if (id == goal) found = 1; } }
    if (!found) { free(prev); free(q); fprintf(stderr, "refused: no route within the search box\n"); return 19; }
    long chain[4096]; int n = 0; long at = goal; while (at >= 0 && n < 4096) { chain[n++] = at; at = prev[at]; }
    int rc = 0;
    for (int i = n - 2; i >= 0 && rc == 0; i--) { long rr = chain[i]; int y = (int)(rr % HH); rr /= HH; int z = (int)(rr % D2) + z0, x = (int)(rr / D2) + x0; rc = v_move(w, L, an, x, y, z); if (!rc) { w->turn += R("turns_move"); a->x = x; a->y = y; a->z = z; } else fprintf(OUT, "vpath stopped at %d,%d,%d (refused %d)\n", x, y, z, rc); }   /* each step passes its turns, so the TURN rows count up */
    free(prev); free(q); return rc;
}
static int v_mine(W *w, FILE *L, const char *an, const char *tool, int x, int y, int z) {
    int reach = R("reach"), tm = R("turns_mine"), smax = R("stack_max"); if (!word_ok(an) || !word_ok(tool)) return 2;
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    if (a->hunger >= Rs(w, "starve_at", 1)) { fprintf(stderr, "refused: starved (hunger %d)\n", a->hunger); return 22; }
    if (!inb(x, y, z)) { fprintf(stderr, "refused: out of bounds\n"); return 11; }
    if (!in_reach(a, x, y, z, reach)) { fprintf(stderr, "refused: out of reach\n"); return 12; }
    Blk *b = blk(kind_at(w, x, y, z)); if (!b || (!b->solid && b->hard < 1)) {   /* D239: a non-solid block with hardness 0 (water, cloud) cannot be mined; a torch (hardness 1) can be picked up */  fprintf(stderr, "refused: nothing to mine\n"); return 13; }
    if (strcmp(tool, "hand")) { int *c = bag(a, tool, 0); if (!c || *c < 1) { fprintf(stderr, "refused: tool not in bag\n"); return 16; } }
    int power = tool_power(!strcmp(tool, b->tool) ? tool : "hand");
    if (power < b->minp) { fprintf(stderr, "refused: power %d below %d\n", power, b->minp); return 17; }
    int *pp = dmg_at(w, x, y, z, 0); int prog = (pp ? *pp : 0) + power; int done = prog >= b->hard;
    if (done && b->count > 0) { int *c = bag(a, b->drops, 0); if ((c ? *c : 0) + b->count > smax) { fprintf(stderr, "refused: bag full\n"); return 21; } }
    char *o = OBUF, t[160]; snprintf(o, OBZ, "DAMAGE | %s | %s | %d | %d | %d | %d | %d\n", an, tool, x, y, z, power, prog);
    if (done) { snprintf(t, sizeof t, "MINE | %s | %d | %d | %d | %s\n", an, x, y, z, b->kind); strcat(o, t);
        if (b->count > 0) { snprintf(t, sizeof t, "DROP | %s | %s | %d\n", an, b->drops, b->count); strcat(o, t); } }
    adv(o, w->turn, tm, "mine"); commit(L, o);
    fprintf(OUT, "%s stage=%d progress=%d/%d\n", done ? "broken" : "damaged", done ? 3 : 3 * prog / b->hard, prog, b->hard); return 0;
}
static int v_place(W *w, FILE *L, const char *an, const char *item, int x, int y, int z) {
    int reach = R("reach"), tm = R("turns_place"), need = R("place_needs_support"); if (!word_ok(an) || !word_ok(item)) return 2;
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    if (a->hunger >= Rs(w, "starve_at", 1)) { fprintf(stderr, "refused: starved (hunger %d)\n", a->hunger); return 22; }
    if (!inb(x, y, z)) { fprintf(stderr, "refused: out of bounds\n"); return 11; }
    if (!in_reach(a, x, y, z, reach)) { fprintf(stderr, "refused: out of reach\n"); return 12; }
    int *c = bag(a, item, 0); if (!c || *c < 1 || !blk(item)) { fprintf(stderr, "refused: item missing or not placeable\n"); return 16; }
    if (solid_at(w, x, y, z) || (a->x == x && a->y == y && a->z == z)) { fprintf(stderr, "refused: target occupied\n"); return 13; }
    if (need) { static const int dd[6][3] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}}; int sup = 0;
        for (int i = 0; i < 6; i++) if (inb(x + dd[i][0], y + dd[i][1], z + dd[i][2]) && solid_at(w, x + dd[i][0], y + dd[i][1], z + dd[i][2])) sup = 1;
        if (!sup) { fprintf(stderr, "refused: no support\n"); return 15; } }
    char *o = OBUF; snprintf(o, OBZ, "PLACE | %s | %s | %d | %d | %d\n", an, item, x, y, z); adv(o, w->turn, tm, "place"); commit(L, o); fprintf(OUT, "placed\n"); return 0;
}
static int v_eat(W *w, FILE *L, const char *an, const char *item) {
    int tm = R("turns_eat"); if (!word_ok(an) || !word_ok(item)) return 2;
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    int fv = food_value(w, item); if (fv < 1) { fprintf(stderr, "refused: not food\n"); return 16; }
    int *c = bag(a, item, 0); if (!c || *c < 1) { fprintf(stderr, "refused: no food in bag\n"); return 16; }
    if (a->hunger < 1) { fprintf(stderr, "refused: not hungry\n"); return 23; }
    char *o = OBUF; snprintf(o, OBZ, "EAT | %s | %s | %d\n", an, item, fv); adv(o, w->turn, tm, "eat"); commit(L, o);
    int h = a->hunger - fv; if (h < 0) h = 0; h += tm * Rs(w, "hunger_per_turn", 1); if (h > Rs(w, "hunger_max", 1)) h = Rs(w, "hunger_max", 1); fprintf(OUT, "ate=%s hunger=%d\n", item, h); return 0;
}
static int v_wait(W *w, FILE *L, int n) {
    if (n < 1 || n > R("wait_max_turns")) { fprintf(stderr, "refused: wait n\n"); return 2; }
    char *o = OBUF; o[0] = 0; adv(o, w->turn, n, "wait"); commit(L, o); fprintf(OUT, "turn=%d\n", w->turn + n); return 0;
}
static int v_sleep(W *w, FILE *L, const char *an) {
    int mm = minute_of(w->turn), light = light_of(mm), dm = R("day_minutes"), mpt = R("minutes_per_turn"), wake = R("sleep_wake_minute");
    int maxl = R("sleep_max_light"), breach = R("sleep_bed_reach"); if (!word_ok(an)) return 2;
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    if (light > maxl) { fprintf(stderr, "refused: not night (light %d)\n", light); return 19; }
    int bx = -1, by = 0, bz = 0, found = 0;
    for (int dx = -breach; dx <= breach && !found; dx++) for (int dy = -breach; dy <= breach && !found; dy++) for (int dz = -breach; dz <= breach && !found; dz++) {
        int x = a->x + dx, y = a->y + dy, z = a->z + dz; if (inb(x, y, z) && !strcmp(kind_at(w, x, y, z), "bed") && in_reach(a, x, y, z, breach)) { bx = x; by = y; bz = z; found = 1; } }
    if (!found) { fprintf(stderr, "refused: no bed near\n"); return 20; }
    int dt = ((wake - mm) % dm + dm) % dm; int turns = (dt + mpt - 1) / mpt; if (turns < 1) turns = 1;
    char *o = OBUF, t[160]; snprintf(o, OBZ, "SLEEP | %s | %d | %d | %d | skipped_turns=%d\n", an, bx, by, bz, turns);
    snprintf(t, sizeof t, "SPAWNPOINT | %s | %d | %d | %d\n", an, bx, by, bz); strcat(o, t);
    adv(o, w->turn, turns, "sleep"); commit(L, o); fprintf(OUT, "skipped_turns=%d\n", turns); return 0;
}

/* ---- the walking verbs (D137, owner 2026-11-25: Asa walks, turns and jumps on the island). Every number is a RULE row: step_up, fall_max, water_max_depth, jump_height (and move_max must be at least 1 + the larger of step_up and fall_max,
 * because a walk onto another level is ONE MOVE row whose manhattan length is 1 + |dy|). ---- */
static int dir_delta(const char *d, int *dx, int *dz) { if (!d[0] || d[1]) return 0; *dx = *dz = 0;
    switch (d[0]) { case 'n': *dz = -1; break; case 's': *dz = 1; break; case 'e': *dx = 1; break; case 'w': *dx = -1; break; default: return 0; } return 1; }
static int top_solid(W *w, int x, int z) { for (int y = R("world_y_max"); y >= 0; y--) if (solid_at(w, x, y, z)) return y; return -1; }   /* highest solid y of a column, -1 = none */
static int water_top(W *w, int x, int z, int from) { for (int y = R("world_y_max"); y >= from; y--) if (!strncmp(kind_at(w, x, y, z), "water", 5)) return y; return -1; }
static int v_face(W *w, FILE *L, const char *an, const char *d) {
    int dx, dz; if (!word_ok(an) || !dir_delta(d, &dx, &dz)) return 2;
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    char o[160]; snprintf(o, sizeof o, "FACE | %s | %s\n", an, d); commit(L, o); fprintf(OUT, "face=%s\n", d); return 0;
}
static int v_walk(W *w, FILE *L, const char *an, const char *d) {
    int dx, dz; if (!word_ok(an) || !dir_delta(d, &dx, &dz)) return 2;
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    int tx = a->x + dx, tz = a->z + dz; if (tx < 0 || tz < 0 || tx > R("world_x_max") || tz > R("world_z_max")) { fprintf(stderr, "refused: out of bounds\n"); return 11; }
    int top = top_solid(w, tx, tz); if (top < 0) { fprintf(stderr, "refused: no ground there\n"); return 11; }
    int ny = top + 1;
    /* FLOOR SEARCH (D180): in or next to the building a column has many floors, so the level to stand on is the highest cell within step_up above and fall_max below the actor that has ground under it and two free cells of body (a stair is one level per step, exactly the vox climb rule). Open terrain never gets here. */
    if (nbb && (bb_covers(tx, tz) || bb_covers(a->x, a->z))) { int found = -1; for (int y = a->y + R("step_up"); y >= a->y - R("fall_max") && y >= 1; y--) if (solid_at(w, tx, y - 1, tz) && !solid_at(w, tx, y, tz) && !solid_at(w, tx, y + 1, tz)) { found = y; break; }
        if (found < 0) { fprintf(stderr, "refused: no floor there\n"); return 18; } ny = found; }
    int wl = water_top(w, tx, tz, ny), depth = wl >= 0 ? wl - (ny - 1) : 0;
    if (depth > R("water_max_depth")) { fprintf(stderr, "refused: water %d deep\n", depth); return 18; }
    int up = R("step_up"); if (!strncmp(kind_at(w, a->x, a->y, a->z), "water", 5)) up = R("step_up_wade");   /* climbing out of water may step higher (RULE step_up_wade) */
    int dy = ny - a->y; if (dy > up) { fprintf(stderr, "refused: step up %d\n", dy); return 18; }
    if (-dy > R("fall_max")) { fprintf(stderr, "refused: fall %d\n", -dy); return 18; }
    return v_move(w, L, an, tx, ny, tz);
}
static int v_jump(W *w, FILE *L, const char *an) {
    int jh = R("jump_height"), tm = R("turns_move"); if (!word_ok(an) || jh < 1) return 2;
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    if (a->rveh[0]) { fprintf(stderr, "refused: you are in a car, get out first\n"); return 29; }
    if (!solid_at(w, a->x, a->y - 1, a->z)) { fprintf(stderr, "refused: no ground under the feet\n"); return 15; }
    for (int k = 1; k <= jh; k++) if (!inb(a->x, a->y + k, a->z) || solid_at(w, a->x, a->y + k, a->z)) { fprintf(stderr, "refused: no room to jump\n"); return 18; }
    if (jh > R("move_max")) { fprintf(stderr, "refused: jump_height above move_max\n"); return 18; }
    char *o = OBUF; snprintf(o, OBZ, "MOVE | %s | %d | %d | %d\n", an, a->x, a->y + jh, a->z); adv(o, w->turn, tm, "move");
    char t[160]; snprintf(t, sizeof t, "MOVE | %s | %d | %d | %d\n", an, a->x, a->y, a->z); strcat(o, t); adv(o, w->turn + tm, tm, "move");
    commit(L, o); fprintf(OUT, "jumped=%d,%d,%d\n", a->x, a->y, a->z); return 0;   /* BOTH rows or none: one write */
}
static int v_seat(W *w, FILE *L, const char *an, const char *who) {   /* who drives the actor: a ROW (D137, the Teropoly rule: a driver change is a row). The controllers (rmmc_beat_op, rmmc_driver) refuse when it is not them (exit 24); this op only records it */
    if (!word_ok(an) || (strcmp(who, "human") && strcmp(who, "harness"))) return 2; (void)w;
    char o[160]; snprintf(o, sizeof o, "SEAT | %s | %s\n", an, who); commit(L, o); fprintf(OUT, "seat=%s\n", who); return 0;
}
static int v_survival(W *w, FILE *L, const char *st) {   /* survival on|off (D232, owner: opt-in): ONE row of the world, never an edit of the rules. Refused: 2 usage, 38 already in that state (writes nothing) */
    if (strcmp(st, "on") && strcmp(st, "off")) return 2; int want = !strcmp(st, "on"); if (w->survival == want) { fprintf(stderr, "refused: survival is already %s\n", st); return 38; }
    char o[96]; snprintf(o, sizeof o, "SURVIVAL | world | %s\n", st); commit(L, o); fprintf(OUT, "survival=%s\n", st); return 0;
}
static int v_reset(W *w, FILE *L, const char *an) {
    int tm = R("turns_move"); if (!word_ok(an)) return 2;
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    if (a->rveh[0]) { fprintf(stderr, "refused: you are in a car, get out first\n"); return 29; }
    char *o = OBUF; snprintf(o, OBZ, "RESET | %s | spawn\n", an); adv(o, w->turn, tm, "move"); commit(L, o); fprintf(OUT, "at=%d,%d,%d\n", a->sx, a->sy, a->sz); return 0;
}
/* ---- shoot (D158, D159): one verb for every GUN row of rules.pdl. The aim is a facing letter (n e s w, optional pitch +1..+9 / -1..-9: rise per RULE pitch_run cells, fired from RULE muzzle_height above her cell) or a target cell
 * x,y,z (the engine's crosshair, fired from RULE eye_height). The ray is an integer line along the major axis (no floats: every machine replays the same cells), first SOLID cell within the gun's range is the hit; water and air are passed.
 * effect dmg: each round adds `dmg` to the block's durability (a HIT row, the same table a pickaxe's DAMAGE fills) and a block whose durability reaches its hardness is removed (a MINE row, no drop); a block harder than the gun's max hardness
 *   only bounces the round, a block of hardness >= RULE indestructible_hardness never breaks; blast > 0 hits every solid cell within that radius of the first hit with dmg - falloff * distance (the bazooka).
 * effect ignite: the hit cell and every flammable cell within blast of it catch fire (IGNITE rows; D159).  effect water: every burning cell within blast of the hit is put out (EXTING row; a block burnt for at least RULE extinguish_char_pct
 *   percent of its burn time is charred into its BURN `into`, else it stays whole) and the deposit kind (WATER row) is placed in the last free cell before the hit when that is at least 2 cells away.
   EXTING | actor | weapon | x | y | z | the kind the block is afterwards (its own kind when unburnt, its BURN into when charred)
 * Row written first: SHOT | actor | weapon | ammo item | rounds | aim | outcome (the outcome is words for the bar, regenerated and compared on replay). Refusals write nothing: 2 usage, 10 unknown actor, 13 bad aim, 16 no such weapon / not in the bag, 21 table full, 22 starved, 25 out of ammo. ---- */
static int isqrt_i(int v) { int r = 0; while ((r + 1) * (r + 1) <= v) r++; return r; }
static int rnd_div(int num, int den) { return num >= 0 ? (2 * num + den) / (2 * den) : -((-2 * num + den) / (2 * den)); }
typedef struct { int hit, hx, hy, hz, px, py, pz, steps; } Tr;
static Tr trace(int ex, int ey, int ez, int vx, int vy, int vz, int range) {
    Tr r; memset(&r, 0, sizeof r); r.px = ex; r.py = ey; r.pz = ez; int n = abs(vx); if (abs(vy) > n) n = abs(vy); if (abs(vz) > n) n = abs(vz); if (n == 0) return r;
    for (int i = 1; i <= range; i++) { int x = ex + rnd_div(vx * i, n), y = ey + rnd_div(vy * i, n), z = ez + rnd_div(vz * i, n); if (!inb(x, y, z)) return r;
        Blk *b = blk(sk(x, y, z)); if (b && b->solid) { r.hit = 1; r.hx = x; r.hy = y; r.hz = z; r.steps = i; return r; } r.px = x; r.py = y; r.pz = z; }
    return r;
}
typedef struct { int hits, broke, bounce, unbreak, ign, doused, dep, craters; char kind[NM], bkind[NM]; int prog, hard; } Sh;
static void hit_block(char *o, const char *an, const Gun *g, int x, int y, int z, int dmg, Sh *s) {
    const char *kind = sk(x, y, z); Blk *b = blk(kind); if (!b || !b->solid) return;
    if (b->hard >= R("indestructible_hardness")) { s->unbreak++; snprintf(s->bkind, NM, "%s", kind); return; }
    if (b->hard > g->maxh) { s->bounce++; snprintf(s->bkind, NM, "%s", kind); return; }
    int prog = s_dmg(x, y, z) + dmg; ap(o, "HIT | %s | %s | %d | %d | %d | %d | %d\n", an, g->name, x, y, z, dmg, prog); s_setdmg(x, y, z, prog); snprintf(s->kind, NM, "%s", kind); s->prog = prog; s->hard = b->hard;
    if (prog >= b->hard) { ap(o, "MINE | %s | %d | %d | %d | %s\n", an, x, y, z, kind); s_set(x, y, z, "air"); s_setdmg(x, y, z, 0); ent_rm(S.fire, &S.nf, x, y, z); ent_rm(S.flow, &S.nfl, x, y, z); s->broke++; } else s->hits++;
}
static int v_shoot(W *w, FILE *L, const char *an, const char *wn, const char *aim) {
    if (!word_ok(an) || !word_ok(wn) || strlen(aim) > 40) return 2;
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    if (a->hunger >= Rs(w, "starve_at", 1)) { fprintf(stderr, "refused: starved (hunger %d)\n", a->hunger); return 22; }
    Gun *g = gun(wn); if (!g) { fprintf(stderr, "refused: %s is not a weapon\n", wn); return 16; }
    int *wc = bag(a, wn, 0); if (!wc || *wc < 1) { fprintf(stderr, "refused: no %s in the bag\n", wn); return 16; }
    int need = g->rounds, *ac = bag(a, g->ammo, 0); if (need < 1 || g->range < 1) return 9;
    if (!ac || *ac < need) { fprintf(stderr, "refused: out of ammo (need %d %s)\n", need, g->ammo); return 25; }
    int ex, ey, ez, vx, vy, vz, dx, dz;
    if (aim[0] && strchr("nesw", aim[0]) && (!aim[1] || ((aim[1] == '+' || aim[1] == '-') && aim[2] >= '0' && aim[2] <= '9' && !aim[3]))) {
        char d[2] = { aim[0], 0 }; dir_delta(d, &dx, &dz); int p = aim[1] ? (aim[1] == '-' ? -1 : 1) * (aim[2] - '0') : 0, pr = R("pitch_run"); vx = dx * pr; vz = dz * pr; vy = p; ex = a->x; ey = a->y + R("muzzle_height"); ez = a->z; }
    else { int tx, ty, tz; char tail; if (sscanf(aim, "%d,%d,%d%c", &tx, &ty, &tz, &tail) != 3) { fprintf(stderr, "refused: bad aim\n"); return 13; } ex = a->x; ey = a->y + R("eye_height"); ez = a->z; vx = tx - ex; vy = ty - ey; vz = tz - ez; }
    if (!vx && !vy && !vz) { fprintf(stderr, "refused: bad aim\n"); return 13; }
    char *o = OBUF; Sh s; memset(&s, 0, sizeof s); char out[96] = "missed";
    snprintf(o, OBZ, "SHOT | %s | %s | %s | %d | %s | ", an, wn, g->ammo, need, aim); size_t head = strlen(o); ap(o, "@\n"); /* the outcome is patched in below, before the rows that follow it */
    char *body = o + strlen(o);   /* rows after the SHOT line are appended here */
    if (!strcmp(g->eff, "dmg")) {
        for (int r = 0; r < g->rounds; r++) { Tr t = trace(ex, ey, ez, vx, vy, vz, g->range); if (!t.hit) break;
            if (g->blast <= 0) hit_block(body, an, g, t.hx, t.hy, t.hz, g->dmg, &s);
            else { int rb = g->blast; if (rb > 4) rb = 4; s.craters = 1; for (int zz = -rb; zz <= rb; zz++) for (int yy = -rb; yy <= rb; yy++) for (int xx = -rb; xx <= rb; xx++) { int d2 = xx * xx + yy * yy + zz * zz; if (d2 > rb * rb) continue;
                    int cx = t.hx + xx, cy = t.hy + yy, cz = t.hz + zz; if (!inb(cx, cy, cz)) continue; int dm = g->dmg - g->fall * isqrt_i(d2); if (dm <= 0) continue; hit_block(body, an, g, cx, cy, cz, dm, &s); } } }
        if (s.craters) { if (s.broke || s.hits) snprintf(out, sizeof out, "crater %d broken %d hit", s.broke, s.hits); else if (s.unbreak || s.bounce) snprintf(out, sizeof out, "blast: no effect"); }
        else if (s.broke) snprintf(out, sizeof out, "broke %.30s", s.kind);
        else if (s.hits) snprintf(out, sizeof out, "hit %.26s %d/%d", s.kind, s.prog, s.hard);
        else if (s.unbreak) snprintf(out, sizeof out, "%.24s is unbreakable", s.bkind);
        else if (s.bounce) snprintf(out, sizeof out, "too hard: %.30s", s.bkind);
    } else if (!strcmp(g->eff, "ignite")) {
        Tr t = trace(ex, ey, ez, vx, vy, vz, g->range);
        if (t.hit) { int rb = g->blast > 4 ? 4 : g->blast; for (int zz = -rb; zz <= rb; zz++) for (int yy = -rb; yy <= rb; yy++) for (int xx = -rb; xx <= rb; xx++) { if (xx * xx + yy * yy + zz * zz > rb * rb) continue;
                int cx = t.hx + xx, cy = t.hy + yy, cz = t.hz + zz; if (!inb(cx, cy, cz) || !burn(sk(cx, cy, cz)) || ent_find(S.fire, S.nf, cx, cy, cz) >= 0 || S.nf >= MAXF) continue;
                ap(body, "IGNITE | %s | %s | %d | %d | %d | %d\n", an, wn, cx, cy, cz, w->turn); ent_add(S.fire, &S.nf, cx, cy, cz, w->turn); s.ign++; }
            snprintf(out, sizeof out, s.ign ? "set fire: %d blocks" : "nothing to burn", s.ign); }
    } else if (!strcmp(g->eff, "water")) {
        Tr t = trace(ex, ey, ez, vx, vy, vz, g->range);
        if (t.hit) { int rb = g->blast > 4 ? 4 : g->blast; for (int zz = -rb; zz <= rb; zz++) for (int yy = -rb; yy <= rb; yy++) for (int xx = -rb; xx <= rb; xx++) { if (xx * xx + yy * yy + zz * zz > rb * rb) continue;
                int cx = t.hx + xx, cy = t.hy + yy, cz = t.hz + zz, fi = ent_find(S.fire, S.nf, cx, cy, cz); if (!inb(cx, cy, cz) || fi < 0) continue;
                Bn *b = burn(sk(cx, cy, cz)); int age = w->turn - S.fire[fi].start; int charred = b && age * 100 >= b->turns * R("extinguish_char_pct");
                ap(body, "EXTING | %s | %s | %d | %d | %d | %s\n", an, wn, cx, cy, cz, charred ? b->into : sk(cx, cy, cz)); if (charred) s_set(cx, cy, cz, b->into); ent_rm(S.fire, &S.nf, cx, cy, cz); s.doused++; }
            if (strcmp(g->dep, "-") && t.steps >= 2 && is_air(sk(t.px, t.py, t.pz)) && !(t.px == a->x && t.py == a->y && t.pz == a->z) && S.nfl < MAXF) {
                ap(body, "WATER | %s | %s | %d | %d | %d | %s | %d\n", an, wn, t.px, t.py, t.pz, g->dep, w->turn); s_set(t.px, t.py, t.pz, g->dep); ent_add(S.flow, &S.nfl, t.px, t.py, t.pz, w->turn); s.dep = 1; }
            if (s.doused) snprintf(out, sizeof out, "doused %d fire%s", s.doused, s.doused == 1 ? "" : "s"); else if (s.dep) snprintf(out, sizeof out, "splash"); else snprintf(out, sizeof out, "nothing to douse"); }
    } else return 9;
    if (g_ofl || SW->nc + S.nov > MAXC - 8 || SW->nd + S.ndm > MAXC - 8) { fprintf(stderr, "refused: the world table is full\n"); return 21; }
    adv(body, w->turn, g->turns, "shoot");
    { size_t ol = strlen(out); memmove(o + head + ol, o + head + 1, strlen(o + head + 1) + 1); memcpy(o + head, out, ol); }   /* "@" placeholder (one char) replaced by the outcome words */
    commit(L, o); fprintf(OUT, "shot=%s %s\n", wn, out); return 0;
}
/* intent dispatch shared by replay and verify: derived rows (MINE DROP DAY SPAWNPOINT, TURN other than wait) are regenerated, never replayed */
/* craft: one RECIPE of rules.pdl (inputs from the bag, output into the bag, a station block such as craft_table within RULE craft_reach); the row is CRAFT|actor|recipe|out|n, the fold looks the inputs up again */
static int station_near(W *w, Actor *a, const char *st, int reach) {   /* 1 when a block of kind st is within reach of the actor (the one scan both craft and recipes use) */
    for (int dx = -reach; dx <= reach; dx++) for (int dy = -reach; dy <= reach; dy++) for (int dz = -reach; dz <= reach; dz++) {
        int x = a->x + dx, y = a->y + dy, z = a->z + dz; if (inb(x, y, z) && !strcmp(kind_at(w, x, y, z), st) && in_reach(a, x, y, z, reach)) return 1; }
    return 0; }
/* recipes <actor> (read only, D192): every RECIPE row with whether the actor can craft it NOW and why not, in plain words, craftable first (rule order inside each group). Derived from the rules and the folded ledger on every call, nothing stored.
 * Output: first line `recipes=<n> craftable=<k> reach=<craft_reach>`, then one line per recipe `<ok 1|0>|<name>|<out>|<outn>|<in1:n1[,in2:n2]>|<station or ->|<why: - when craftable>` */
static int v_recipes(W *w, const char *an) {
    int reach = R("craft_reach"); if (!word_ok(an)) return 2;
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    char why[nrc > 0 ? nrc : 1][200]; int ok[nrc > 0 ? nrc : 1], nok = 0;
    for (int i = 0; i < nrc; i++) { Rcp *r = &RC[i]; char *p = why[i]; size_t pl = 0; p[0] = 0; int miss = 0;
        for (int k = 0; k < 2; k++) { const char *it = k ? r->i2 : r->i1; int need = k ? r->n2 : r->n1; if (!strcmp(it, "-")) continue;
            int *c = bag(a, it, 0), have = c ? *c : 0; if (have >= need) continue;
            pl += (size_t)snprintf(p + pl, sizeof why[i] - pl, "%s%d %s", miss ? " and " : "missing ", need - have, it); miss++; }
        if (strcmp(r->st, "-") && !station_near(w, a, r->st, reach)) snprintf(p + pl, sizeof why[i] - pl, "%sneeds a %s within %d cells", miss ? "; " : "", r->st, reach), miss++;
        ok[i] = !miss; if (!miss) { snprintf(p, sizeof why[i], "-"); nok++; } }
    fprintf(OUT, "recipes=%d craftable=%d reach=%d\n", nrc, nok, reach);
    for (int pass = 1; pass >= 0; pass--) for (int i = 0; i < nrc; i++) if (ok[i] == pass) { Rcp *r = &RC[i];
        fprintf(OUT, "%d|%s|%s|%d|%s:%d", ok[i], r->k, r->out, r->on, r->i1, r->n1); if (strcmp(r->i2, "-")) fprintf(OUT, ",%s:%d", r->i2, r->n2); fprintf(OUT, "|%s|%s\n", r->st, why[i]); }
    return 0; }
static int v_craft(W *w, FILE *L, const char *an, const char *rc) {
    int tm = R("turns_craft"), reach = R("craft_reach"); if (!word_ok(an) || !word_ok(rc)) return 2;
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    Rcp *r = rcp(rc); if (!r) { fprintf(stderr, "refused: no such recipe\n"); return 16; }
    if (strcmp(r->st, "-")) { if (!station_near(w, a, r->st, reach)) { fprintf(stderr, "refused: no %s near\n", r->st); return 20; } }
    int *c1 = bag(a, r->i1, 0); if (!c1 || *c1 < r->n1) { fprintf(stderr, "refused: need %d %s\n", r->n1, r->i1); return 16; }
    if (strcmp(r->i2, "-")) { int *c2 = bag(a, r->i2, 0); if (!c2 || *c2 < r->n2) { fprintf(stderr, "refused: need %d %s\n", r->n2, r->i2); return 16; } }
    char *o = OBUF; snprintf(o, OBZ, "CRAFT | %s | %s | %s | %d\n", an, rc, r->out, r->on); adv(o, w->turn, tm, "craft"); commit(L, o); fprintf(OUT, "crafted=%s n=%d\n", r->out, r->on); return 0;
}
/* ---- vehicles (D161 choice C, built D178): a car is ROWS of rules.pdl (MATERIAL MODEL PART AXLE ENGINE SEAT DOOR + RULE veh_*). Mass, drive force, traction and top speed are DERIVED on every read (derive, vstate), never stored.
 * Ledger intents: VSPAWN|vid|model|x|y|z|dir  VDOOR|actor|vid|door|open or close  VENTER|actor|vid|seat  VEXIT|actor|vid  VDRIVE|actor|vid|throttle|steer|brake.
 * Derived rows (recomputed on replay: a forged one refuses the ledger, exit 14): VPOS|vid|x|y|z|dir|speed_um|rem_um|cooldown  RIDE|actor|vid|seat|x|y|z  LAND|actor|x|y|z.
 * vehicle_step is the pure integrator, called only by drive. Integer fixed point: speed in micrometres per second, force in micronewtons, mass in grams; forces use the speed in mm/s so every product stays below 2^53 (an awk check can repeat them exactly).
 * The 4 verbs (door enter exit drive) and vspawn, plus read-only derive <model> and vstate <vid>. Refusals: 12 out of reach, 13 bad target, 18 blocked, 26 seat taken, 27 door gate (words: "door is closed" or "door is locked"), 28 too fast to get out,
 * 29 you are in a car (walk, move, jump and reset refuse), 30 not in a car, 31 not the driver. */
static const char *dvec(char d, int *fx, int *fz) { *fx = *fz = 0; switch (d) { case 'n': *fz = -1; break; case 's': *fz = 1; break; case 'e': *fx = 1; break; case 'w': *fx = -1; break; default: return NULL; } return "ok"; }
static void veh_cell(char d, int ox, int oz, int f, int r, int *x, int *z) { int fx, fz; dvec(d, &fx, &fz); *x = ox + f * fx + r * (-fz); *z = oz + f * fz + r * fx; }   /* local (f front, r right) -> world; the origin is the rear-left cell */
static char turn_dir(char d, int right) { static const char o[] = "nesw"; int i = (int)(strchr(o, d) - o); return o[(i + (right ? 1 : 3)) & 3]; }
static Mdl *mdl_find(const char *id) { for (int i = 0; i < nmd; i++) if (!strcmp(MD[i].id, id)) return &MD[i]; return NULL; }
static Veh *veh_find(W *w, const char *id) { for (int i = 0; i < w->nv; i++) if (!strcmp(w->v[i].id, id)) return &w->v[i]; return NULL; }
static Seatd *seat_find(const char *model, const char *id) { for (int i = 0; i < nsd; i++) if (!strcmp(SD[i].model, model) && !strcmp(SD[i].id, id)) return &SD[i]; return NULL; }
static int door_idx(const char *model, const char *id) { for (int i = 0; i < ndr; i++) if (!strcmp(DR[i].model, model) && !strcmp(DR[i].id, id)) return i; return -1; }
static int door_slot(const char *model, int di) { int k = 0; for (int i = 0; i < di; i++) if (!strcmp(DR[i].model, model)) k++; return k; }   /* the position of a DOOR row among its model's doors: the index into Veh.dst */
static int dens_of(const char *mat) { for (int i = 0; i < nmt; i++) if (!strcmp(MT[i].id, mat)) return MT[i].dens; fprintf(stderr, "missing MATERIAL %s\n", mat); exit(9); }
typedef struct { long mass; int wheels, driven, power, fmax; } VM;   /* what the rows say about one model, derived on every call */
static VM veh_model(const char *model) {
    VM m; memset(&m, 0, sizeof m); int any = 0;
    for (int i = 0; i < npt; i++) if (!strcmp(PT[i].model, model)) { any = 1; m.mass += (long)dens_of(PT[i].mat) * PT[i].vol;   /* density kg/m3 x volume dm3 = grams */
        if (!strcmp(PT[i].kind, "wheel")) { m.wheels++; for (int a = 0; a < nax; a++) if (!strcmp(AX[a].model, model) && !strcmp(AX[a].part, PT[i].att) && AX[a].driven) m.driven++; } }
    int e = 0; for (int i = 0; i < nen; i++) if (!strcmp(EN[i].model, model)) { m.power = EN[i].power; m.fmax = EN[i].fmax; e = 1; }
    if (!any || !e) { fprintf(stderr, "missing PART or ENGINE rows for %s\n", model); exit(9); }
    return m;
}
static long veh_weight(const VM *m) { return m->mass * R("veh_g_mms2"); }   /* g x mm/s2 = micronewtons */
static long veh_traction(const VM *m) { return m->wheels ? veh_weight(m) * m->driven * R("veh_mu_pct") / ((long)m->wheels * 100) : 0; }
static long veh_force(const VM *m, long vmm) {   /* the drive force at full throttle and speed vmm (mm/s): min(max force, power / speed), then the grip of the driven wheels */
    long f = (long)m->fmax * 1000000L; if (vmm > 0) { long p = (long)m->power * 1000000000L / vmm; if (p < f) f = p; }
    long t = veh_traction(m); return f < t ? f : t;
}
static long veh_resist(const VM *m, long vmm) { return veh_weight(m) * R("veh_roll_permille") / 1000 + (long)R("veh_drag_milli") * vmm * vmm / 1000; }
static long veh_top_um(const VM *m) {   /* the largest speed (in whole mm/s, then +999 um) where full drive still meets resistance; 0 = the car cannot move */
    long lo = 0, hi = 200000; if (veh_force(m, 0) < veh_resist(m, 0)) return 0;
    while (lo < hi) { long mid = (lo + hi + 1) / 2; if (veh_force(m, mid) >= veh_resist(m, mid)) lo = mid; else hi = mid - 1; }
    return lo * 1000 + 999;
}
/* THE integrator: a pure function of (rows via R and m, speed, remainder, throttle -100..100, brake) -> new speed, new remainder, whole cells to travel (signed, along the heading) */
static void vehicle_step(const VM *m, long v, long rem, int thr, int brake, long *nv, long *nrem, int *cells) {
    long dt = R("veh_dt_ms"), cu = R("veh_cell_um"), av = v < 0 ? -v : v, vmm = av / 1000; int dir = v > 0 ? 1 : (v < 0 ? -1 : 0);
    long fd = veh_force(m, vmm), fx = 0, roll = veh_weight(m) * R("veh_roll_permille") / 1000;
    if (thr > 0) fx += fd * thr / 100; else if (thr < 0) fx -= fd * (-thr) / 100 * R("veh_rev_pct") / 100;
    if (dir == 0) { long a = fx < 0 ? -fx : fx; if (a <= roll) fx = 0; else fx += fx < 0 ? roll : -roll; }
    else fx -= dir * (veh_resist(m, vmm) + (brake ? (long)R("veh_brake_n") * 1000000L : 0));
    long v2 = v + fx * dt / m->mass;
    if (dir != 0 && ((v2 > 0) - (v2 < 0)) == -dir) v2 = 0;   /* a resistance or a brake never reverses the car */
    if (v2 < -(long)R("veh_rev_max_um")) v2 = -(long)R("veh_rev_max_um");
    long total = rem + v2 * dt / 1000; long c = total / cu; if (c > R("veh_max_cells")) c = R("veh_max_cells"); if (c < -R("veh_max_cells")) c = -R("veh_max_cells");
    *nv = v2; *nrem = total - c * cu; *cells = (int)c;
}
static int fp_fits(W *w, Mdl *m, int ox, int y, int oz, char d, int *supported) {   /* every cell of the footprint, at every layer of the height, is free (no solid, no water when veh_water_max_depth is 0, in bounds) */
    int sup = 0;
    for (int f = 0; f < m->l; f++) for (int r = 0; r < m->w; r++) { int x, z; veh_cell(d, ox, oz, f, r, &x, &z); if (!inb(x, y, z) || !inb(x, y + m->h - 1, z)) return 0;
        for (int yy = y; yy < y + m->h; yy++) { const char *k = kind_at(w, x, yy, z); if (solid_at(w, x, yy, z) || (!strncmp(k, "water", 5) && R("veh_water_max_depth") == 0)) return 0; }
        if (y > 0 && solid_at(w, x, y - 1, z)) sup = 1; }
    if (supported) { *supported = sup; }
    return 1;
}
static int fp_place(W *w, Mdl *m, int ox, int y, int oz, char d, int *oy) {   /* same level first, then up to veh_step_up, then down to veh_fall_max: the first level that fits and has ground under at least one cell */
    int sup, su = R("veh_step_up"), fm = R("veh_fall_max");
    for (int k = 0; k <= su + fm; k++) { int dy = k == 0 ? 0 : (k <= su ? k : -(k - su)); if (y + dy < 0) continue; if (fp_fits(w, m, ox, y + dy, oz, d, &sup) && sup) { *oy = y + dy; return 1; } }
    return 0;
}
static const char *dstate_name(int s) { return s == 0 ? "locked" : (s == 1 ? "closed" : "open"); }
static int door_cell(Veh *v, Seatd *s, int *x, int *z) {   /* the cell beside the car at the seat's f: the left door is at r = -1, the right door at r = width */
    int di = door_idx(v->model, s->door); if (di < 0) return -1; Mdl *m = mdl_find(v->model); if (!m) return -1;
    veh_cell(v->dir, v->x, v->z, s->f, DR[di].side == 'l' ? -1 : m->w, x, z); return di;
}
static void seat_xz(Veh *v, Seatd *s, int *x, int *z) { veh_cell(v->dir, v->x, v->z, s->f, s->r, x, z); }
static void ride_rows(W *w, Veh *v, char *o) {   /* the derived RIDE row of every occupant: the actor stands on the seat cell */
    for (int i = 0; i < w->na; i++) if (!strcmp(w->a[i].rveh, v->id)) { Seatd *s = seat_find(v->model, w->a[i].rseat); int x, z; if (!s) continue; seat_xz(v, s, &x, &z);
        char t[200]; snprintf(t, sizeof t, "RIDE | %s | %s | %s | %d | %d | %d\n", w->a[i].name, v->id, w->a[i].rseat, x, v->y, z); ap(o, "%s", t); }
}
static int v_vspawn(W *w, FILE *L, const char *vid, const char *model, int x, int y, int z, const char *d) {
    Mdl *m = mdl_find(model); int fx, fz; if (!word_ok(vid) || !word_ok(model) || !d[0] || d[1] || !dvec(d[0], &fx, &fz)) return 2;
    if (!m || veh_find(w, vid) || w->nv >= MAXV) { fprintf(stderr, "refused: unknown model or vehicle exists\n"); return 13; }
    int sup; if (!fp_fits(w, m, x, y, z, d[0], &sup) || !sup) { fprintf(stderr, "refused: the car does not fit there\n"); return 18; }
    char *o = OBUF; snprintf(o, OBZ, "VSPAWN | %s | %s | %d | %d | %d | %s\n", vid, model, x, y, z, d); commit(L, o); fprintf(OUT, "vehicle=%s at=%d,%d,%d\n", vid, x, y, z); return 0;
}
static int v_vdoor(W *w, FILE *L, const char *an, const char *vid, const char *door, const char *what) {
    if (!word_ok(an) || !word_ok(vid) || !word_ok(door) || (strcmp(what, "open") && strcmp(what, "close"))) return 2;
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    Veh *v = veh_find(w, vid); int di = v ? door_idx(v->model, door) : -1; if (di < 0) { fprintf(stderr, "refused: no such car or door\n"); return 13; }
    Seatd *s = NULL; for (int i = 0; i < nsd; i++) if (!strcmp(SD[i].model, v->model) && !strcmp(SD[i].door, door)) s = &SD[i];
    int dx, dz; if (!s || door_cell(v, s, &dx, &dz) < 0) return 13;
    if (!(a->rveh[0] && !strcmp(a->rveh, vid)) && !in_reach(a, dx, v->y, dz, R("veh_enter_reach"))) { fprintf(stderr, "refused: out of reach of the door\n"); return 12; }
    int slot = door_slot(v->model, di), st = v->dst[slot];
    if (!strcmp(what, "open") && st == 0) { int *c = DR[di].key[0] != '-' ? bag(a, DR[di].key, 0) : NULL; if (!c || *c < 1) { fprintf(stderr, "refused: the door is locked (you need the %s)\n", DR[di].key); return 27; } }
    char o[200]; snprintf(o, sizeof o, "VDOOR | %s | %s | %s | %s\n", an, vid, door, what); commit(L, o); fprintf(OUT, "door=%s %s\n", door, !strcmp(what, "open") ? "open" : "closed"); return 0;
}
/* bdoor <actor> open|close <x y z>: the building door (D181). BDOOR|actor|x|y|z|open or close. Refused: 10 unknown actor, 13 no DOOR row there or already that state, 12 out of reach (RULE bdoor_reach), 18 someone stands in the doorway (close). */
static int v_bdoor(W *w, FILE *L, const char *an, const char *what, int x, int y, int z) {
    if (!word_ok(an) || (strcmp(what, "open") && strcmp(what, "close"))) return 2;
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    int i = bd_find(x, y, z); if (i < 0) { fprintf(stderr, "refused: no door there\n"); return 13; }
    int want = !strcmp(what, "open"); if ((w->bdo[i] != 0) == want) { fprintf(stderr, "refused: the door is already %s\n", want ? "open" : "closed"); return 13; }
    if (!in_reach(a, x, y, z, R("bdoor_reach"))) { fprintf(stderr, "refused: out of reach of the door\n"); return 12; }
    if (!want) for (int k = 0; k < w->na; k++) { Actor *o = &w->a[k]; if (o->has && o->x == x && o->z == z && bd_find(x, o->y, z) >= 0) { fprintf(stderr, "refused: someone is in the doorway\n"); return 18; } }
    char o[200]; snprintf(o, sizeof o, "BDOOR | %s | %d | %d | %d | %s\n", an, x, y, z, what); commit(L, o); fprintf(OUT, "bdoor=%d,%d,%d %s\n", x, y, z, want ? "open" : "closed"); return 0;
}
static int v_venter(W *w, FILE *L, const char *an, const char *vid, const char *seat) {
    if (!word_ok(an) || !word_ok(vid) || !word_ok(seat)) return 2;
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    if (a->rveh[0]) { fprintf(stderr, "refused: you are already in a car\n"); return 29; }
    Veh *v = veh_find(w, vid); Seatd *s = v ? seat_find(v->model, seat) : NULL; if (!s) { fprintf(stderr, "refused: no such car or seat\n"); return 13; }
    int dx, dz, di = door_cell(v, s, &dx, &dz); if (di < 0) return 13;
    if (!in_reach(a, dx, v->y, dz, R("veh_enter_reach"))) { fprintf(stderr, "refused: out of reach of the door\n"); return 12; }
    for (int i = 0; i < w->na; i++) if (!strcmp(w->a[i].rveh, vid) && !strcmp(w->a[i].rseat, seat)) { fprintf(stderr, "refused: the seat is taken\n"); return 26; }
    int st = v->dst[door_slot(v->model, di)]; if (st == 0) { fprintf(stderr, "refused: the door is locked\n"); return 27; } if (st == 1) { fprintf(stderr, "refused: the door is closed\n"); return 27; }
    char *o = OBUF; snprintf(o, OBZ, "VENTER | %s | %s | %s\n", an, vid, seat); int sx, sz; seat_xz(v, s, &sx, &sz); ap(o, "RIDE | %s | %s | %s | %d | %d | %d\n", an, vid, seat, sx, v->y, sz);
    commit(L, o); fprintf(OUT, "seated=%s at=%d,%d,%d\n", seat, sx, v->y, sz); return 0;
}
static int v_vexit(W *w, FILE *L, const char *an, const char *vid);
/* refuel <actor> <n> (D202, C3): put n FUEL items from the bag into the tank of the nearest car whose driver door cell is within RULE veh_enter_reach. The tank is DERIVED from the ledger: +n x RULE veh_fuel_per_item per VFUEL row, set by the derived VBURN row after every drive row that burned (only while RULE veh_fuel_on is 1). Refused: 10 unknown actor, 13 no car in reach, 16 fewer than n fuel in the bag, 33 the tank would pass RULE veh_tank_max. The item name is the RECIPE out `fuel` (rules.pdl), a literal here on purpose. */
static int v_vfuel(W *w, FILE *L, const char *an, const char *vid, int n) {
    if (!word_ok(an) || !word_ok(vid) || n < 1 || n > 100) return 2;
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    Veh *v = veh_find(w, vid); Seatd *s = v ? seat_find(v->model, "driver") : NULL; int dx, dz; if (!s || door_cell(v, s, &dx, &dz) < 0) { fprintf(stderr, "refused: no such car\n"); return 13; }
    if (!in_reach(a, dx, v->y, dz, R("veh_enter_reach")) && !(a->rveh[0] && !strcmp(a->rveh, vid))) { fprintf(stderr, "refused: out of reach of the car\n"); return 12; }
    int *c = bag(a, "fuel", 0); if (!c || *c < n) { fprintf(stderr, "refused: need %d fuel\n", n); return 16; }
    if (v->fuel + (long)n * tank_pi(v->model) > tank_max(v->model)) { fprintf(stderr, "refused: the tank would overflow\n"); return 33; }
    char o[200]; snprintf(o, sizeof o, "VFUEL | %s | %s | %d\n", an, vid, n); commit(L, o); fprintf(OUT, "fuelled=%s tank=%ld\n", vid, v->fuel + (long)n * tank_pi(v->model)); return 0;
}
/* down (D218, 2026-12-01: the dogfight step 3): a vehicle with a veh_hp_<model> rule is DOWN when its hit points left (the rule minus the VHIT sum, derived) are 0 or fewer. A model with no hp rule is never down. */
static int veh_is_down(const Veh *v) { char key[64]; snprintf(key, sizeof key, "veh_hp_%s", v->model); long hp = R0(key); return hp > 0 && hp - v->hit <= 0; }
/* hit <vehicle> <dmg> (D216, 2026-12-01: the dogfight step 1): a HIT row is a SOURCE row (what happened); the hit points left are derived from it, never stored. A down vehicle refuses (35, D218). */
static int v_hit(W *w, FILE *L, const char *vid, long dmg) {
    Veh *v = veh_find(w, vid); if (!v) { fprintf(stderr, "refused: unknown vehicle\n"); return 13; }
    if (dmg <= 0) { fprintf(stderr, "refused: damage must be above 0\n"); return 2; }
    if (veh_is_down(v)) { fprintf(stderr, "refused: the vehicle is down\n"); return 35; }
    char o[200]; snprintf(o, sizeof o, "VHIT | %s | %ld\n", vid, dmg); commit(L, o); fprintf(OUT, "hit=%s dmg=%ld\n", vid, dmg); return 0;
}
/* shootveh <actor> <gun> <vehicle> (D217, 2026-12-01: the dogfight step 2, the minimal honest version): the actor must hold the gun (16) and stand within RULE gun_range_cells of the vehicle (12, Chebyshev distance in cells from the actor to the vehicle's rear-left cell); the damage is RULE gun_dmg_<gun>, written as a VHIT row through v_hit. NOT built: the aim line, ammo use and the SHOT row (the shoot verb does not hit vehicles yet). */
static int v_shootveh(W *w, FILE *L, const char *an, const char *gn, const char *vid) {
    if (!word_ok(an) || !word_ok(gn) || !word_ok(vid)) return 2;
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    int *wc = bag(a, gn, 0); if (!wc || *wc < 1) { fprintf(stderr, "refused: no %s in the bag\n", gn); return 16; }
    Veh *v = veh_find(w, vid); if (!v) { fprintf(stderr, "refused: unknown vehicle\n"); return 13; }
    char key[64]; snprintf(key, sizeof key, "gun_dmg_%s", gn); long dmg = R0(key); if (dmg <= 0) { fprintf(stderr, "refused: no damage rule %s\n", key); return 9; }
    long range = R0("gun_range_cells"); if (range < 1) { fprintf(stderr, "refused: no rule gun_range_cells\n"); return 9; }
    long ddx = labs((long)v->x - a->x), ddy = labs((long)v->y - a->y), ddz = labs((long)v->z - a->z), dist = ddx > ddy ? ddx : ddy; if (ddz > dist) dist = ddz;
    if (dist > range) { fprintf(stderr, "refused: out of range (%ld cells, reach %ld)\n", dist, range); return 12; }
    return v_hit(w, L, vid, dmg);
}
/* vlift <actor> <vehicle> <storey> (D216, 2026-12-01: THE ELEVATOR RIDE in the vox ledger): the actor must be riding the cabin (VENTER), the cabin must stand in the shaft (RULE veh_lift_x, veh_lift_z), the storey must exist (RULE veh_storeys), and the height becomes storey x RULE veh_storey_h. One VPOS row carries the new height; the rider follows (seat cells are derived from the vehicle). Exit codes: 36 not riding this vehicle, 37 no such storey, 38 not in the shaft. */
static int v_vlift(W *w, FILE *L, const char *an, const char *vid, int storey) {
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    if (strcmp(a->rveh, vid)) { fprintf(stderr, "refused: you are not riding this cabin\n"); return 36; }
    Veh *v = veh_find(w, vid); if (!v) { fprintf(stderr, "refused: unknown vehicle\n"); return 13; }
    if (storey < 0 || storey >= R("veh_storeys")) { fprintf(stderr, "refused: no such storey\n"); return 37; }
    if (v->x != R("veh_lift_x") || v->z != R("veh_lift_z")) { fprintf(stderr, "refused: the cabin is not in the shaft\n"); return 38; }
    int ty = storey * R("veh_storey_h"); v->y = ty;
    char o0[256]; snprintf(o0, sizeof o0, "VLIFT | %s | %s | %d\n", an, vid, storey); commit(L, o0);   /* the intent row, like VHIT */
    for (int i = 0; i < w->na; i++) if (!strcmp(w->a[i].rveh, v->id)) { Seatd *s = seat_find(v->model, w->a[i].rseat); int x, z; if (!s) continue; seat_xz(v, s, &x, &z); char rr[200]; snprintf(rr, sizeof rr, "RIDE | %s | %s | %s | %d | %d | %d\n", w->a[i].name, v->id, w->a[i].rseat, x, v->y, z); commit(L, rr); }   /* the riders follow: a RIDE row each, like a drive */
    char o[256]; snprintf(o, sizeof o, "VPOS | %s | %d | %d | %d | %c | %ld | %ld | %d\n", v->id, v->x, v->y, v->z, v->dir, v->v, v->rem, v->cd); commit(L, o); return 0;
}
static int v_refuel(W *w, FILE *L, const char *an, int n) {
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    Veh *best = NULL; int bd = 1 << 30;
    for (int i = 0; i < w->nv; i++) { Veh *v = &w->v[i]; Seatd *s = seat_find(v->model, "driver"); int dx, dz; if (!s || door_cell(v, s, &dx, &dz) < 0) continue; if (!in_reach(a, dx, v->y, dz, R("veh_enter_reach")) && strcmp(a->rveh, v->id)) continue; int d = (a->x - dx) * (a->x - dx) + (a->z - dz) * (a->z - dz); if (d < bd) { bd = d; best = v; } }
    if (!best) { fprintf(stderr, "refused: no car within reach\n"); return 13; }
    return v_vfuel(w, L, an, best->id, n);
}
/* ride <actor> (D201, C1: ONE key for get in and get out; a convenience over door + enter + exit, no new ledger row kind): in a car it is `exit`; on foot it picks the nearest car whose DRIVER door cell is within RULE veh_enter_reach,
 * opens that door when it is not open (a locked door needs the key item exactly as `door` does: refused 27) and sits down as the driver (`enter`). Refused 13 when no car is in reach, plus every refusal of door, enter and exit. */
static int v_ride(W *w, FILE *L, const char *an) {
    if (!word_ok(an)) return 2;
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    if (a->rveh[0]) return v_vexit(w, L, an, a->rveh);
    Veh *best = NULL; Seatd *bs = NULL; int bd = 1 << 30;
    for (int i = 0; i < w->nv; i++) { Veh *v = &w->v[i]; Seatd *s = seat_find(v->model, "driver"); int dx, dz; if (!s || door_cell(v, s, &dx, &dz) < 0) continue;
        if (!in_reach(a, dx, v->y, dz, R("veh_enter_reach"))) continue; int d = (a->x - dx) * (a->x - dx) + (a->z - dz) * (a->z - dz); if (d < bd) { bd = d; best = v; bs = s; } }
    if (!best) { fprintf(stderr, "refused: no car within reach\n"); return 13; }
    int di = door_idx(best->model, bs->door), slot = di >= 0 ? door_slot(best->model, di) : -1; if (slot < 0) return 13;
    if (best->dst[slot] != 2) { int r = v_vdoor(w, L, an, best->id, bs->door, "open"); if (r) return r; best->dst[slot] = 2; }
    return v_venter(w, L, an, best->id, "driver");
}
static int v_vexit(W *w, FILE *L, const char *an, const char *vid) {
    if (!word_ok(an) || !word_ok(vid)) return 2;
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    Veh *v = veh_find(w, vid); if (!v || strcmp(a->rveh, vid)) { fprintf(stderr, "refused: you are not in that car\n"); return 30; }
    if (v->alt > 0) { fprintf(stderr, "refused: in flight\n"); return 28; }
    long sp = v->v < 0 ? -v->v : v->v; if (sp > R("veh_exit_max_um")) { fprintf(stderr, "refused: too fast to get out\n"); return 28; }
    Seatd *s = seat_find(v->model, a->rseat); int dx, dz; if (!s || door_cell(v, s, &dx, &dz) < 0) return 13;
    int y = v->y, ok = 0; if (inb(dx, y, dz) && !solid_at(w, dx, y, dz) && !solid_at(w, dx, y + 1, dz)) for (int k = 0; k <= R("veh_fall_max") && y - k >= 0; k++) if (solid_at(w, dx, y - k - 1, dz)) { y -= k; ok = 1; break; }
    if (!ok) { fprintf(stderr, "refused: the way out is blocked\n"); return 18; }
    char *o = OBUF; snprintf(o, OBZ, "VEXIT | %s | %s\n", an, vid); ap(o, "LAND | %s | %d | %d | %d\n", an, dx, y, dz); commit(L, o); fprintf(OUT, "landed=%d,%d,%d\n", dx, y, dz); return 0;
}
/* D207: the flight of a rocket (a model with a THRUSTER row). One drive row = `rows` steps of RULE veh_dt_ms (time compression: a row may be up to RULE rocket_rows_max steps, the ledger stays short); thr 0..100 scales the thrust, steer l or r turns the pitch by RULE rocket_pitch_step_deg (0 up .. 90 along the ground) before the steps. The burn is DERIVED: thrust x dt / (isp x g0) grams per step out of the tank, the mass falls with it. An engine that runs dry inside a row stops burning and the rocket coasts for the rest of it; an empty tank at the start of a row refuses a throttle (32); a wrecked rocket refuses everything (34). Rows: VDRIVE (7th field = rows when > 1), VPOS (the cell moves one per whole metre of ground distance along the facing, D207 grid step), VFLY (alt_um vr vt down pitch st), VBURN (what is left). */
static int v_fly(W *w, FILE *L, const char *an, Veh *v0, int thr, const char *steer, int brake, int rows) {
    Thr *th = thr_of(v0->model); if (thr < 0 || rows < 1 || rows > R("rocket_rows_max")) return 2;
    if (v0->fst == 2) { fprintf(stderr, "refused: the rocket is wrecked\n"); return 34; }
    Tnk *tk = tnk_of(v0->model); long gpu = tk ? tk->gpu : 1; long dry = veh_model(v0->model).mass;
    RkP p = { (long)R("planet_radius_m") * 1000000L, R("veh_g_mms2"), R("veh_dt_ms"), R("rocket_land_mms"), (long)R("rocket_orbit_min_alt_m") * 1000000L };
    RkS st = { v0->alt, v0->vr, v0->vt, v0->down, v0->pitch, v0->fst };
    if (steer[0] != '-') { int d = R("rocket_pitch_step_deg"); st.pitch += steer[0] == 'r' ? d : -d; if (st.pitch < 0) st.pitch = 0; if (st.pitch > 90) st.pitch = 90; }
    long Fmax = th->force_N * 1000000L / 100 * thr, burn_g = thr > 0 ? Fmax * p.dt_ms / ((long)th->isp * p.g0_mms2 * 1000) : 0, units = burn_g / gpu; if (units < 1 && burn_g > 0) units = 1;
    if (thr > 0 && units > v0->fuel) { fprintf(stderr, "refused: out of fuel\n"); return 32; }
    long fuel = v0->fuel; for (int k = 0; k < rows; k++) { long F = 0, mass = dry + fuel * gpu; /* the mass at the START of the step */ if (thr > 0 && units <= fuel) { F = Fmax; fuel -= units; } rk_step(&p, &st, F, mass); }
    Veh t = *v0; t.fuel = fuel; t.alt = st.alt_um; t.vr = st.vr; t.vt = st.vt; t.down = st.down_um; t.pitch = st.pitch; t.fst = st.st;
    /* the cell follows the heading: each whole metre of ground distance crossed along the facing is one cell (floor of down_um before and after the rows; no new state) */
    long c1 = t.down >= 0 ? t.down / 1000000L : -((-t.down + 999999L) / 1000000L), c0 = v0->down >= 0 ? v0->down / 1000000L : -((-v0->down + 999999L) / 1000000L); int fx, fz;
    if (c1 != c0 && dvec(t.dir, &fx, &fz)) { t.x += (int)(c1 - c0) * fx; t.z += (int)(c1 - c0) * fz; }
    char *o = OBUF; if (rows > 1) snprintf(o, OBZ, "VDRIVE | %s | %s | %d | %s | %d | %d\n", an, t.id, thr, steer, brake, rows); else snprintf(o, OBZ, "VDRIVE | %s | %s | %d | %s | %d\n", an, t.id, thr, steer, brake);
    ap(o, "VPOS | %s | %d | %d | %d | %c | 0 | 0 | 0\n", t.id, t.x, t.y, t.z, t.dir); ap(o, "VFLY | %s | %ld | %ld | %ld | %ld | %d | %d\n", t.id, t.alt, t.vr, t.vt, t.down, t.pitch, t.fst); if (fuel != v0->fuel) ap(o, "VBURN | %s | %ld\n", t.id, t.fuel);
    Veh keep = *v0; *v0 = t; ride_rows(w, v0, o); *v0 = keep; if (g_ofl) { fprintf(stderr, "refused: too many rows\n"); return 21; }
    commit(L, o); fprintf(OUT, "alt_m=%ld.%03ld vr_mms=%ld vt_mms=%ld down_m=%ld pitch=%d st=%d fuel=%ld rows=%d\n", t.alt / 1000000, (t.alt % 1000000) / 1000, t.vr, t.vt, t.down / 1000000, t.pitch, t.fst, t.fuel, rows); return 0;
}
static int v_vdrive(W *w, FILE *L, const char *an, int thr, const char *steer, int brake, int rows) {
    if (!word_ok(an) || thr < -100 || thr > 100 || (brake != 0 && brake != 1) || (strcmp(steer, "-") && strcmp(steer, "l") && strcmp(steer, "r"))) return 2;
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    Veh *v0 = a->rveh[0] ? veh_find(w, a->rveh) : NULL; if (!v0) { fprintf(stderr, "refused: you are not in a car\n"); return 30; }
    Seatd *s = seat_find(v0->model, a->rseat); if (!s || strcmp(s->role, "driver")) { fprintf(stderr, "refused: this seat cannot drive\n"); return 31; }
    if (veh_is_down(v0)) { fprintf(stderr, "refused: the vehicle is down\n"); return 35; }   /* D218 */
    if (thr_of(v0->model)) return v_fly(w, L, an, v0, thr, steer, brake, rows);
    if (rows != 1) return 2;   /* time compression is for rockets only */
    int fuel_on = R0("veh_fuel_on") != 0, burn = fuel_on && thr != 0 ? R("veh_burn_per_drive") : 0;   /* D202: a drive row with a throttle burns RULE veh_burn_per_drive tank units; an empty tank refuses 32 and writes nothing */
    if (fuel_on && burn > v0->fuel) { fprintf(stderr, "refused: out of fuel\n"); return 32; }
    Veh t = *v0; Mdl *md = mdl_find(t.model); VM m = veh_model(t.model); const char *words = ""; t.fuel -= burn;
    long av = t.v < 0 ? -t.v : t.v;
    if (steer[0] != '-') { if (av < R("veh_steer_min_um")) words = " too slow to turn"; else if (t.cd > 0) words = " wait to turn";
        else { char nd = turn_dir(t.dir, steer[0] == 'r'); int sup; if (fp_fits(w, md, t.x, t.y, t.z, nd, &sup)) { t.dir = nd; t.v = t.v * R("veh_turn_keep_pct") / 100; t.cd = R("veh_steer_cooldown") + 1; words = " turned"; } else words = " no room to turn"; } }
    long nv, nrem; int cells; vehicle_step(&m, t.v, t.rem, thr, brake, &nv, &nrem, &cells); t.v = nv; t.rem = nrem;
    int fx, fz; dvec(t.dir, &fx, &fz); int sgn = cells < 0 ? -1 : 1, moved = 0;
    for (int k = 0; k < (cells < 0 ? -cells : cells); k++) { int nx = t.x + sgn * fx, nz = t.z + sgn * fz, ny;
        if (!fp_place(w, md, nx, t.y, nz, t.dir, &ny)) { t.v = 0; t.rem = 0; words = " blocked"; break; } t.x = nx; t.y = ny; t.z = nz; moved++; }
    t.odo += (long)moved * 1000000;   /* D212w: one cell is one metre */
    if (t.cd > 0) t.cd--;
    char *o = OBUF; snprintf(o, OBZ, "VDRIVE | %s | %s | %d | %s | %d\n", an, t.id, thr, steer, brake);
    ap(o, "VPOS | %s | %d | %d | %d | %c | %ld | %ld | %d\n", t.id, t.x, t.y, t.z, t.dir, t.v, t.rem, t.cd); ap(o, "VODO | %s | %ld\n", t.id, t.odo); if (burn) ap(o, "VBURN | %s | %ld\n", t.id, t.fuel);
    Veh keep = *v0; *v0 = t; ride_rows(w, v0, o); *v0 = keep;   /* the rider rows use the NEW position; the fold in w is put back (the verb never edits the fold) */
    if (g_ofl) { fprintf(stderr, "refused: too many rows\n"); return 21; }
    commit(L, o); fprintf(OUT, "at=%d,%d,%d dir=%c speed_um=%ld moved=%d%s\n", t.x, t.y, t.z, t.dir, t.v, moved, words); return 0;
}
static void v_derive(const char *model) {
    VM m = veh_model(model); long w = veh_weight(&m), roll = w * R("veh_roll_permille") / 1000, f0 = veh_force(&m, 0), dv0 = (f0 - roll) > 0 ? (f0 - roll) * R("veh_dt_ms") / m.mass : 0;
    fprintf(OUT, "model=%s mass_g=%ld wheels=%d driven=%d weight_uN=%ld traction_uN=%ld force0_uN=%ld roll_uN=%ld dv0_um=%ld top_um=%ld\n", model, m.mass, m.wheels, m.driven, w, veh_traction(&m), f0, roll, dv0, veh_top_um(&m));
}
static int v_vstate(W *w, const char *vid) {
    Veh *v = veh_find(w, vid); if (!v) { fprintf(stderr, "unknown vehicle\n"); return 13; } VM m = veh_model(v->model);
    fprintf(OUT, "vehicle=%s model=%s at=%d,%d,%d dir=%c speed_um=%ld rem_um=%ld cd=%d mass_g=%ld top_um=%ld doors=", v->id, v->model, v->x, v->y, v->z, v->dir, v->v, v->rem, v->cd, m.mass, veh_top_um(&m));
    { char key[64]; snprintf(key, sizeof key, "veh_wheel_r_%s", v->model); long r = R0(key); if (r > 0) { long circ = 2L * 314159 * r / 100000;   /* D212w: the wheel turns = odo / (2 pi r), in thousandths */
        fprintf(OUT, "\nwheel_r_um=%ld odo_um=%ld turns_milli=%ld\n", r, v->odo, circ > 0 ? v->odo * 1000 / circ : 0); } }
    { char key[64]; snprintf(key, sizeof key, "veh_hp_%s", v->model); long hp = R0(key); if (hp > 0) fprintf(OUT, "hp=%ld of %ld down=%s\n", hp - v->hit, hp, veh_is_down(v) ? "yes" : "no"); }   /* D216: hit points = the rule minus the derived hits; D218: down when they reach 0 */
    int first = 1; for (int i = 0; i < ndr; i++) if (!strcmp(DR[i].model, v->model)) { fprintf(OUT, "%s%s:%s", first ? "" : ",", DR[i].id, dstate_name(v->dst[door_slot(v->model, i)])); first = 0; }
    fputs(" seats=", OUT); first = 1;
    for (int i = 0; i < nsd; i++) if (!strcmp(SD[i].model, v->model)) { const char *who = "-"; for (int k = 0; k < w->na; k++) if (!strcmp(w->a[k].rveh, v->id) && !strcmp(w->a[k].rseat, SD[i].id)) who = w->a[k].name;
        fprintf(OUT, "%s%s:%s", first ? "" : ",", SD[i].id, who); first = 0; }
    if (R0("veh_fuel_on") || tnk_of(v->model)) fprintf(OUT, " fuel=%ld/%ld", v->fuel, tank_max(v->model));
    if (thr_of(v->model)) fprintf(OUT, " flight=1 alt_m=%ld.%03ld vr_mms=%ld vt_mms=%ld down_m=%ld pitch=%d st=%d", v->alt / 1000000, (v->alt % 1000000) / 1000, v->vr, v->vt, v->down / 1000000, v->pitch, v->fst);   /* D202: the gauge, derived
*/
    fputc('\n', OUT); return 0;
}
static W *g_inc_w; static long g_inc_pos;   /* D151: set while a replay runs: the one running fold and how far into dst it has read (was: a full re-fold of dst for every row, n squared) */
static int intent(FILE *dst, const char *line) {
    char l[512], *f[10]; snprintf(l, sizeof l, "%s", line); int n = split(l, f, 10); W wl, *wp = &wl; if (g_inc_w) { fseek(dst, g_inc_pos, SEEK_SET); fold_rows(g_inc_w, dst); g_inc_pos = ftell(dst); wp = g_inc_w; } else fold(&wl, dst); int r = 0;
    sim_begin(wp);
    if (n >= 6 && !strcmp(f[0], "SHOT")) r = v_shoot(wp, dst, f[1], f[2], f[5]);
    else if (n >= 3 && !strcmp(f[0], "VHIT")) r = v_hit(wp, dst, f[1], atol(f[2]));   /* D216: a vehicle hit is an intent row; the fold keeps the sum */
    else if (n >= 5 && !strcmp(f[0], "GIVE")) r = v_give(wp, dst, f[1], f[2], atoi(f[3]), f[4]);
    else if (n >= 5 && !strcmp(f[0], "MOVE")) r = v_move(wp, dst, f[1], atoi(f[2]), atoi(f[3]), atoi(f[4]));
    else if (n >= 4 && !strcmp(f[0], "HURT")) r = v_hurt(wp, dst, f[1], atoi(f[2]), f[3]);
    else if (n >= 3 && !strcmp(f[0], "PICKUP")) r = v_pickup(wp, dst, f[1]);
    else if (n >= 3 && !strcmp(f[0], "FACE")) r = v_face(wp, dst, f[1], f[2]);
    else if (n >= 3 && !strcmp(f[0], "RESET")) r = v_reset(wp, dst, f[1]);
    else if (n >= 3 && !strcmp(f[0], "SEAT")) r = v_seat(wp, dst, f[1], f[2]);
    else if (n >= 3 && !strcmp(f[0], "SURVIVAL")) r = v_survival(wp, dst, f[2]);
    else if (n >= 8 && !strcmp(f[0], "DAMAGE")) r = v_mine(wp, dst, f[1], f[2], atoi(f[3]), atoi(f[4]), atoi(f[5]));
    else if (n >= 6 && !strcmp(f[0], "PLACE")) r = v_place(wp, dst, f[1], f[2], atoi(f[3]), atoi(f[4]), atoi(f[5]));
    else if (n >= 3 && !strcmp(f[0], "TURN") && !strcmp(f[2], "wait")) { int k = atoi(f[1]) - wp->turn; r = v_wait(wp, dst, k); }
    else if (n >= 6 && !strcmp(f[0], "SLEEP")) r = v_sleep(wp, dst, f[1]);
    else if (n >= 4 && !strcmp(f[0], "EAT")) r = v_eat(wp, dst, f[1], f[2]);
    else if (n >= 5 && !strcmp(f[0], "CRAFT")) r = v_craft(wp, dst, f[1], f[2]);
    else if (n >= 7 && !strcmp(f[0], "VSPAWN")) r = v_vspawn(wp, dst, f[1], f[2], atoi(f[3]), atoi(f[4]), atoi(f[5]), f[6]);
    else if (n >= 6 && !strcmp(f[0], "BDOOR")) r = v_bdoor(wp, dst, f[1], f[5], atoi(f[2]), atoi(f[3]), atoi(f[4]));
    else if (n >= 5 && !strcmp(f[0], "VDOOR")) r = v_vdoor(wp, dst, f[1], f[2], f[3], f[4]);
    else if (n >= 4 && !strcmp(f[0], "VFUEL")) r = v_vfuel(wp, dst, f[1], f[2], atoi(f[3]));
    else if (n >= 4 && !strcmp(f[0], "VENTER")) r = v_venter(wp, dst, f[1], f[2], f[3]);
    else if (n >= 3 && !strcmp(f[0], "VEXIT")) r = v_vexit(wp, dst, f[1], f[2]);
    else if (n >= 4 && !strcmp(f[0], "VLIFT")) r = v_vlift(wp, dst, f[1], f[2], atoi(f[3]));   /* D216: the elevator ride (a cabin in the shaft) */
    else if (n >= 6 && !strcmp(f[0], "VDRIVE")) r = v_vdrive(wp, dst, f[1], atoi(f[3]), f[4], atoi(f[5]), n >= 7 ? atoi(f[6]) : 1);
    return r;
}
static int is_intent(const char *s) {
    char l[512], *f[10]; snprintf(l, sizeof l, "%s", s); int n = split(l, f, 10);
    return n >= 3 && (!strcmp(f[0], "SURVIVAL") || !strcmp(f[0], "PICKUP") || !strcmp(f[0], "HURT") || !strcmp(f[0], "VLIFT") || !strcmp(f[0], "VHIT") || !strcmp(f[0], "SHOT") || !strcmp(f[0], "GIVE") || !strcmp(f[0], "MOVE") || !strcmp(f[0], "FACE") || !strcmp(f[0], "RESET") || !strcmp(f[0], "SEAT") || !strcmp(f[0], "DAMAGE") || !strcmp(f[0], "PLACE") || !strcmp(f[0], "SLEEP") || !strcmp(f[0], "EAT") || !strcmp(f[0], "CRAFT") || !strcmp(f[0], "VSPAWN") || !strcmp(f[0], "VFUEL") || !strcmp(f[0], "VDOOR") || !strcmp(f[0], "BDOOR") || !strcmp(f[0], "VENTER") || !strcmp(f[0], "VEXIT") || !strcmp(f[0], "VDRIVE") || (!strcmp(f[0], "TURN") && !strcmp(f[2], "wait")));
}
static int is_derived(const char *s) {
    char l[512], *f[10]; snprintf(l, sizeof l, "%s", s); int n = split(l, f, 10);
    return n >= 2 && (!strcmp(f[0], "TAKE") || !strcmp(f[0], "HIT") || !strcmp(f[0], "VODO") || !strcmp(f[0], "VBURN") || !strcmp(f[0], "VFLY") || !strcmp(f[0], "IGNITE") || !strcmp(f[0], "SPREAD") || !strcmp(f[0], "BURNOUT") || !strcmp(f[0], "EXTING") || !strcmp(f[0], "WATER") || !strcmp(f[0], "FLOW") || !strcmp(f[0], "DRY") || !strcmp(f[0], "MINE") || !strcmp(f[0], "DROP") || !strcmp(f[0], "DAY") || !strcmp(f[0], "SPAWNPOINT") || !strcmp(f[0], "VPOS") || !strcmp(f[0], "RIDE") || !strcmp(f[0], "LAND") || (!strcmp(f[0], "TURN") && n >= 3));
}
static W g_replay_w;   /* the one running fold of a replay (D151); zero at program start, cleared again here for a second replay */
static int replay_into(FILE *src, FILE *dst) {
    char l[512]; int rr = 0; rewind(src); memset(&g_replay_w, 0, sizeof g_replay_w); g_inc_w = &g_replay_w; g_inc_pos = 0;
    while (fgets(l, sizeof l, src)) {
        if (is_intent(l)) { if (intent(dst, l)) { rr = 14; break; } }
        else if (!is_derived(l)) { rr = 14; break; }          /* a row of no known kind */
    }
    g_inc_w = NULL; return rr;
}
static int same(FILE *a, FILE *b) {
    rewind(a); rewind(b); int x, y;
    do { x = fgetc(a); y = fgetc(b); if (x != y) return 0; } while (x != EOF);
    return 1;
}
static int verify(FILE *L) {
    FILE *keep = OUT; OUT = fopen("/dev/null", "w");
    FILE *t = tmpfile(); if (!t) return 2;
    int r = replay_into(L, t); if (!r && !same(L, t)) r = 14;
    fclose(OUT); OUT = keep; fclose(t); if (r) fprintf(stderr, "ledger is not reproducible (hand-edited?)\n"); return r;
}

/* ---- projection (D112): the ledger world drawn as a pc-hq DESK, the same files Teario's board reads (cells.txt, cells.marker, cells.rgba, map.txt, extrusion.pdl, skin.txt, events.txt, map.png).
 * A PROJECTION: derived from the fold of the ledger over the seed terrain, safe to delete, rewritten byte for byte (no clock, no random). It decides nothing and writes no ledger row.
 * Axes: desk column = x, desk row = z, voxel y = HEIGHT. `desk` (top-down): each column shows its highest block (tile = its PICTURE slot) and the engine extrudes the column to its real height
 * (map.txt glyph + extrusion.pdl EXTRUDE row, the engine's own height path; a height-1 column needs none), so the 3D picture has real height and a mined column is a visible pit.
 * `layer <y>`: ONE y level as a flat floor (the block at that y, or blank), for the 2D slice. cells.txt rows are `F,Wl` pairs (floor slot, wall slot); the optional depth token is NOT written, so a column is exactly its height tall. ---- */
#define TPX 24
#define ACOLS 16
#define ATILES 43
#define ATW (ACOLS * TPX)
#define ATH (((ATILES + ACOLS - 1) / ACOLS) * TPX)
#define DMAX 216   /* was 64: the first island is 216 columns wide (the engine board limit is 256) */
static unsigned char AT[ATW * ATH * 4];
static int pic_slot(const char *kind) { for (int i = 0; i < npc; i++) if (!strcmp(PC[i].kind, kind) && PC[i].slot > 0 && PC[i].slot < ATILES) return PC[i].slot; return 0; }
static void build_atlas(void) {   /* one flat tile per PICTURE row (a darker 1 px edge and a faint 4 px check so a tile reads as a block); slot 0 stays fully transparent */
    memset(AT, 0, sizeof AT);
    for (int i = 0; i < npc; i++) { int s = PC[i].slot; if (s < 1 || s >= ATILES) continue;
        for (int py = 0; py < TPX; py++) for (int px = 0; px < TPX; px++) {
            int edge = !px || !py || px == TPX - 1 || py == TPX - 1, chk = ((px / 4) + (py / 4)) & 1; int c[3] = { PC[i].r, PC[i].g, PC[i].b };
            unsigned char *o = &AT[(((s / ACOLS) * TPX + py) * ATW + (s % ACOLS) * TPX + px) * 4];
            for (int k = 0; k < 3; k++) { int v = edge ? c[k] * 3 / 4 : c[k] + (chk ? 8 : 0); o[k] = (unsigned char)(v > 255 ? 255 : v); } o[3] = 255; } }
}
static int write_atomic(const char *path, const void *buf, size_t n) {
    char t[1100]; snprintf(t, sizeof t, "%s.tmp", path); FILE *f = fopen(t, "wb"); if (!f) return -1;
    if (fwrite(buf, 1, n, f) != n) { fclose(f); return -1; } fclose(f); return rename(t, path);
}
static void marker_bump(const char *dir) {   /* the house marker rule: the engine reloads the desk when this file GROWS (never on mtime); reset only past 4096 bytes, as game_core does */
    char mk[1100]; snprintf(mk, sizeof mk, "%s/cells.marker", dir); struct stat ms; FILE *f = fopen(mk, (!stat(mk, &ms) && ms.st_size >= 4096) ? "w" : "a"); if (f) { fputc('1', f); fclose(f); }
}
static char glyph_of(int h) { static const char g[] = "23456789ABCDEFGH"; return h <= 0 ? '.' : h == 1 ? '1' : g[h - 2]; }
static void top_of(W *w, int x, int z, int ymax, int *top, int *bot) {   /* highest and lowest non-air y of a column, -1 = empty */
    *top = *bot = -1; for (int y = 0; y <= ymax; y++) if (strcmp(kind_at(w, x, y, z), "air")) { if (*bot < 0) *bot = y; *top = y; }
}
static int run_png(const char *png_op, const char *raw, const char *png, int w, int h) {
    char sz[40]; snprintf(sz, sizeof sz, "%dx%d", w, h); fflush(NULL); pid_t p = fork(); if (p < 0) return -1;
    if (!p) { if (!freopen("/dev/null", "w", stdout) || !freopen("/dev/null", "w", stderr)) _exit(126); execl(png_op, png_op, raw, png, "--size", sz, (char *)NULL); _exit(127); }
    int st = 0; waitpid(p, &st, 0); return WIFEXITED(st) && !WEXITSTATUS(st) ? 0 : -1;
}
/* layer < 0: top-down heightmap; otherwise the single y level `layer` */
static int project(W *w, const char *dir, int layer, const char *png_op) {
    int WX = R("world_x_max") + 1, WZ = R("world_z_max") + 1, YM = R("world_y_max"); if (WX > DMAX || WZ > DMAX || layer > YM) return 2;
    static int Fs[DMAX][DMAX], Ws[DMAX][DMAX], Hs[DMAX][DMAX]; int solid = 0, hi = 0; build_atlas();
    for (int z = 0; z < WZ; z++) for (int x = 0; x < WX; x++) { int top, bot, f = 0, wl = 0, h = 0;
        if (layer < 0) { top_of(w, x, z, YM, &top, &bot); if (top >= 0) { h = top + 1; if (h == 1) f = pic_slot(kind_at(w, x, top, z)); else { f = pic_slot(kind_at(w, x, top, z)); wl = pic_slot(kind_at(w, x, top - 1, z)); if (!wl) wl = f; } } }
        else { const char *k = kind_at(w, x, layer, z); if (strcmp(k, "air")) { h = 1; f = pic_slot(k); } }
        Fs[z][x] = f; Ws[z][x] = wl; Hs[z][x] = h; if (h) solid++; if (h > hi) hi = h; }
    size_t cap = (size_t)WX * WZ * 16 + 400; char *cb = malloc(cap), *mb = malloc((size_t)(WX + 1) * WZ + 1), ex[1200]; if (!cb || !mb) return 2; size_t n = 0, m = 0;
    n += snprintf(cb + n, cap - n, "width=%d\nheight=%d\ntile_px=%d\natlas_cols=%d\natlas_tiles=%d\nevent_lift=1\ncells\n", WX, WZ, TPX, ACOLS, ATILES);
    for (int z = 0; z < WZ; z++) { for (int x = 0; x < WX; x++) { n += snprintf(cb + n, cap - n, "%s%d,%d", x ? " " : "", Fs[z][x], Ws[z][x]); mb[m++] = glyph_of(Hs[z][x]); } cb[n++] = '\n'; mb[m++] = '\n'; }
    int en = snprintf(ex, sizeof ex, "SECTION      | KEY                | VALUE\n----------------------------------------------------------------------\nMETA         | note               | vox desk projection (vox_op), derived from the ledger; do not edit\n");
    for (int h = 2; h <= YM + 1 && h <= 16; h++) en += snprintf(ex + en, sizeof ex - en, "EXTRUDE      | %c                  | %d\n", glyph_of(h), h);
    char p[1100]; int bad = 0; mkdir(dir, 0775);
    snprintf(p, sizeof p, "%s/cells.rgba", dir); bad |= write_atomic(p, AT, sizeof AT);
    snprintf(p, sizeof p, "%s/skin.txt", dir); bad |= write_atomic(p, "rmmv\n", 5);
    snprintf(p, sizeof p, "%s/extrusion.pdl", dir); bad |= write_atomic(p, ex, (size_t)en);
    snprintf(p, sizeof p, "%s/map.txt", dir); bad |= write_atomic(p, mb, m);
    snprintf(p, sizeof p, "%s/cells.txt", dir); bad |= write_atomic(p, cb, n);
    { char ev[MAXA * 80 + 8]; size_t en2 = 0; ev[0] = 0; for (int i = 0; i < w->na; i++) if (w->a[i].has) en2 += snprintf(ev + en2, sizeof ev - en2, "%d %d %d %d %d People1 0 2 1\n", w->a[i].x, w->a[i].z, PL[0], PL[1], PL[2]);
      snprintf(p, sizeof p, "%s/events.txt", dir); bad |= write_atomic(p, ev, en2); }
    if (png_op && !bad) {   /* the 2D picture map.png: each cell's visible tile blitted 1:1 (a blank tile over a dark ground), through the house op raw_to_png like game_core desk_picture */
        size_t ow = (size_t)WX * TPX, oh = (size_t)WZ * TPX; unsigned char *o = malloc(ow * oh * 4); if (!o) return 2;
        for (int z = 0; z < WZ; z++) for (int x = 0; x < WX; x++) { int s = Ws[z][x] ? Ws[z][x] : Fs[z][x]; int sh[3] = { 0, 0, 0 };
            if (layer < 0 && Hs[z][x] > 0) {   /* depth cue: pit = lower than EVERY in-bounds neighbour, raise = higher than every one; levels x SHADE delta, added per channel */
                int lo = 1 << 20, hi2 = 1 << 20, hh = Hs[z][x]; static const int DX[4] = { -1, 1, 0, 0 }, DZ[4] = { 0, 0, -1, 1 };
                for (int k = 0; k < 4; k++) { int nx2 = x + DX[k], nz = z + DZ[k]; if (nx2 < 0 || nz < 0 || nx2 >= WX || nz >= WZ) continue; int nh = Hs[nz][nx2]; if (nh - hh < lo) lo = nh - hh; if (hh - nh < hi2) hi2 = hh - nh; }
                if (has_pit && lo > 0 && lo < (1 << 20)) for (int k = 0; k < 3; k++) sh[k] += lo * SH_PIT[k];
                if (has_raise && hi2 > 0 && hi2 < (1 << 20)) for (int k = 0; k < 3; k++) sh[k] += hi2 * SH_RAISE[k]; }
            for (int py = 0; py < TPX; py++) for (int px = 0; px < TPX; px++) { unsigned char *d = &o[(((size_t)z * TPX + py) * ow + (size_t)x * TPX + px) * 4];
                const unsigned char *a = &AT[(((s / ACOLS) * TPX + py) * ATW + (s % ACOLS) * TPX + px) * 4];
                if (s && a[3]) { for (int k = 0; k < 3; k++) { int v = a[k] + sh[k]; d[k] = (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v); } } else { d[0] = 24; d[1] = 24; d[2] = 32; } d[3] = 255; } }
        char raw[1100], pn[1100]; snprintf(raw, sizeof raw, "%s/map.raw", dir); snprintf(pn, sizeof pn, "%s/map.png", dir);
        if (write_atomic(raw, o, ow * oh * 4)) bad = 1; else { if (run_png(png_op, raw, pn, (int)ow, (int)oh)) bad = 1; unlink(raw); } free(o); }
    if (!bad) marker_bump(dir);   /* LAST: the engine must see the whole desk when it reloads */
    free(cb); free(mb); if (bad) { fprintf(stderr, "refused: cannot write the desk %s\n", dir); return 2; }
    fprintf(OUT, "DESK mode=%s %dx%d solid_columns=%d highest=%d\n", layer < 0 ? "top" : "layer", WX, WZ, solid, hi); return 0;
}
/* the game bar feed (state/game_ui.txt shape of game_core: gm_on, gm_title, gmt_i_text, gmb_i_label / _act, counts): a PROJECTION, one text row per fact, one button per verb. A button runs `vox_op act` which appends the verb's rows,
 * then rewrites the desk and this feed. */
/* the popup shows six buttons without scrolling (found by the first live window: Up was off screen, so Up, Place, Up, Place could not be pressed): the building verbs first, then the rest */
static const char *ACTS[][2] = { { "mine", "Mine" }, { "place", "Place" }, { "up", "Up" }, { "down", "Down" }, { "eat", "Eat" }, { "wait", "Wait" }, { "sleep", "Sleep" }, { "x-", "Left" }, { "x+", "Right" }, { "z-", "Back" }, { "z+", "Forward" } };
#define NACT ((int)(sizeof ACTS / sizeof *ACTS))
typedef struct { const char *self, *data, *ledger, *desk, *feed, *png; } Opt;
static int write_feed(W *w, const char *an, const Opt *o) {
    char b[8192]; size_t n = 0; Actor *a = actor(w, an, 0); int mm = minute_of(w->turn);
    n += snprintf(b + n, sizeof b - n, "gm_on=1\ngm_title=Voxel\n");
    n += snprintf(b + n, sizeof b - n, "gmt_0_text=turn %d  day %ld  light %d\n", w->turn, total_min(w->turn) / R("day_minutes"), light_of(mm));
    if (a && a->has) { char bg[600] = ""; for (int i = 0; i < a->ni; i++) if (a->cnt[i]) { char t[80]; snprintf(t, sizeof t, "%s%s %d", bg[0] ? ", " : "", a->item[i], a->cnt[i]); strncat(bg, t, sizeof bg - strlen(bg) - 1); }
        n += snprintf(b + n, sizeof b - n, "gmt_1_text=%s at %d,%d,%d  hunger %d/%d\ngmt_2_text=bag: %s\n", an, a->x, a->y, a->z, a->hunger, Rs(w, "hunger_max", 1), bg[0] ? bg : "empty"); }
    else n += snprintf(b + n, sizeof b - n, "gmt_1_text=no player %s yet (give and move first)\ngmt_2_text=bag: empty\n", an);
    for (int i = 0; i < NACT; i++) n += snprintf(b + n, sizeof b - n, "gmb_%d_label=%s\ngmb_%d_act='%s' act '%s' '%s' '%s' '%s' 'desk=%s' 'feed=%s' 'png=%s'\n", i, ACTS[i][1], i, o->self, o->data, o->ledger, an, ACTS[i][0], o->desk, o->feed, o->png ? o->png : "");
    int nt = 3; { char kp[2100], kl[400]; snprintf(kp, sizeof kp, "%s/keys.pdl", o->data); FILE *kf = fopen(kp, "r"); if (kf) { while (fgets(kl, sizeof kl, kf)) if (!strncmp(kl, "LEGEND | ", 9)) { kl[strcspn(kl, "\r\n")] = 0; n += snprintf(b + n, sizeof b - n, "gmt_%d_text=%s\n", nt++, kl + 9); } fclose(kf); } }   /* D115: the key legend is DATA (keys.pdl LEGEND rows); no keys.pdl, no extra line */
    n += snprintf(b + n, sizeof b - n, "gm_nt=%d\ngm_nb=%d\ngm_ne=0\ngm_nl=0\n", nt, NACT);
    return write_atomic(o->feed, b, n);
}
static int act(W *w, FILE *L, const char *an, const char *what) {
    Actor *a = actor(w, an, 0); if (!a || !a->has) { fprintf(stderr, "refused: unknown actor\n"); return 10; }
    static const struct { const char *k; int d[3]; } mv[] = { { "x+", { 1, 0, 0 } }, { "x-", { -1, 0, 0 } }, { "z+", { 0, 0, 1 } }, { "z-", { 0, 0, -1 } }, { "up", { 0, 1, 0 } }, { "down", { 0, -1, 0 } } };
    for (int i = 0; i < 6; i++) if (!strcmp(what, mv[i].k)) return v_move(w, L, an, a->x + mv[i].d[0], a->y + mv[i].d[1], a->z + mv[i].d[2]);
    if (!strcmp(what, "wait")) return v_wait(w, L, 1);
    if (!strcmp(what, "sleep")) return v_sleep(w, L, an);
    if (!strcmp(what, "eat")) { for (int i = 0; i < a->ni; i++) if (a->cnt[i] > 0 && food_value(w, a->item[i]) > 0) return v_eat(w, L, an, a->item[i]); fprintf(stderr, "refused: no food in bag\n"); return 16; }
    int ty = -1; for (int y = a->y - 1; y >= 0; y--) if (solid_at(w, a->x, y, a->z)) { ty = y; break; }   /* the highest solid block under the player's feet */
    if (!strcmp(what, "mine")) { if (ty < 0) { fprintf(stderr, "refused: nothing to mine\n"); return 13; } Blk *b = blk(kind_at(w, a->x, ty, a->z)); int *c = b ? bag(a, b->tool, 0) : NULL;
        return v_mine(w, L, an, (c && *c > 0) ? b->tool : "hand", a->x, ty, a->z); }
    if (!strcmp(what, "place")) { for (int i = 0; i < a->ni; i++) if (a->cnt[i] > 0 && blk(a->item[i]) && blk(a->item[i])->solid) return v_place(w, L, an, a->item[i], a->x, ty + 1, a->z); fprintf(stderr, "refused: item missing or not placeable\n"); return 16; }
    fprintf(stderr, "refused: unknown action\n"); return 2;
}
/* the window's 3D engine reads cells.txt again when it is sent key 6 (game_core engine_reload does the same for Teario): after a button changed the desk, send it to the session named in <data>/board/state/ui.txt; a data dir without that file (every harness scratch) does nothing */
static void reload3d(const char *data) {
    char p[2048], sess[2048] = "", ln[2100], op[2200]; snprintf(p, sizeof p, "%s/board/state/ui.txt", data); FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, "bv_session=", 11)) { snprintf(sess, sizeof sess, "%s", ln + 11); sess[strcspn(sess, "\r\n")] = 0; } fclose(f);
    snprintf(op, sizeof op, "%s/../../&.widgits/board-viewer/tools/+x/bv_keys.+x", data); if (!sess[0] || access(sess, R_OK) || access(op, X_OK)) return;
    pid_t c = fork(); if (c == 0) { freopen("/dev/null", "w", stdout); freopen("/dev/null", "w", stderr); execl(op, op, sess, "6", (char *)NULL); _exit(1); } if (c > 0) { int st; waitpid(c, &st, 0); }
}
/* the board hook (D114): a window job writes <ledger dir>/vox_board.pdl (rows `BOARD | desk|feed|png|self|actor | value`); with that file beside the ledger, every ACCEPTED verb called by an event page (or a CLI) rewrites the desk and the feed and nudges the engine, exactly as a window button does through act. No file, no picture, so every harness stays as it was; a refused verb never reaches here. */
static void board_hook(W *w, FILE *L, const char *ledger, const char *data, const char *me) {
    char p[2100], ln[2300], desk[2048] = "", feed[2048] = "", png[2048] = "", self[2048] = "", actor[64] = "player"; snprintf(p, sizeof p, "%s", ledger); char *sl = strrchr(p, '/'); if (!sl) return; snprintf(sl, sizeof p - (size_t)(sl - p), "/vox_board.pdl");
    FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(ln, sizeof ln, f)) { ln[strcspn(ln, "\r\n")] = 0; char k[32], v[2048]; if (sscanf(ln, "BOARD | %31[^|] | %2047[^\n]", k, v) != 2) continue; for (char *e = k + strlen(k); e > k && e[-1] == ' '; ) *--e = 0;
        if (!strcmp(k, "desk")) snprintf(desk, sizeof desk, "%s", v); else if (!strcmp(k, "feed")) snprintf(feed, sizeof feed, "%s", v); else if (!strcmp(k, "png")) snprintf(png, sizeof png, "%s", v); else if (!strcmp(k, "self")) snprintf(self, sizeof self, "%s", v); else if (!strcmp(k, "actor")) snprintf(actor, sizeof actor, "%s", v); }
    fclose(f); if (!desk[0]) return;
    Opt o = { self[0] ? self : me, data, ledger, desk, feed, png[0] ? png : NULL };
    fold(w, L); project(w, desk, -1, o.png); if (feed[0]) write_feed(w, actor, &o); reload3d(data);
}
/* light <x> <y> <z> (read only): S = light_of(minute_of(w->turn)), the same sky level `status` prints; B = max over placed light-source blocks of (light - Manhattan distance), floored at 0; L = max(S, B).
 * Walls do not stop light in this first version: distance only. The changed cells of the fold (w->c) are the blocks the player placed or mined. */
static int v_light(W *w, int x, int y, int z) {
    if (!inb(x, y, z)) { fprintf(stderr, "out of bounds\n"); return 11; }
    int s = light_of(minute_of(w->turn)), b = 0;
    for (int i = 0; i < w->nc; i++) { Blk *bl = blk(w->c[i].kind);
        if (!bl || bl->light <= 0) continue;   /* only BLOCK rows with light > 0 are sources */
        int d = abs(w->c[i].x - x) + abs(w->c[i].y - y) + abs(w->c[i].z - z), c = bl->light - d;
        if (c > b) b = c; }
    fprintf(OUT, "light=%d sky=%d block=%d\n", s > b ? s : b, s, b); return 0; }
/* lights (read only): one line `<x> <y> <z> <level>` per placed block whose BLOCK row has light > 0 and that is still in the fold, in changed-cell (w->c) order; the same blk(w->c[i].kind) reading as light skips mined sources (air); writes nothing. */
static int v_lights(W *w) {
    for (int i = 0; i < w->nc; i++) { Blk *bl = blk(w->c[i].kind);
        if (!bl || bl->light <= 0) continue;   /* only BLOCK rows with light > 0 are sources */
        fprintf(OUT, "%d %d %d %d\n", w->c[i].x, w->c[i].y, w->c[i].z, bl->light); }
    return 0; }
int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--describe")) {
        puts("rule vox inputs data_dir(rules,blocks,terrain),ledger outputs GIVE MOVE DAMAGE MINE DROP PLACE TURN DAY SLEEP SPAWNPOINT HURT PICKUP TAKE rows numbers from RULE TOOL DAYLIGHT BLOCK rows refusal writes nothing");
        return 0;
    }
    if (argc < 4) { fprintf(stderr, "usage: vox_op <verb> <data_dir> <ledger> args (or --describe)\n"); return 2; }
    const char *v = argv[1]; int ac = argc - 4; char **av = argv + 4;
    if (load_data(argv[2])) { fprintf(stderr, "missing data file in %s\n", argv[2]); return 9; }
    FILE *L = fopen(argv[3], "a+"); if (!L) return 2;
    int r = 2; W w; OUT = stdout; Opt op = { argv[0], argv[2], argv[3], "", "", NULL };
    /* a window button runs the feed's act string and the renderer appends 3 args (instance dir, house root, field value; found by the first live window 2026-11-22): for act, take the key=value options from anywhere and only the first two plain words (actor, action) */
    if (!strcmp(v, "act")) { int k = 0; for (int i = 0; i < ac; i++) { char *o = av[i];
            if (!strncmp(o, "desk=", 5)) op.desk = o + 5; else if (!strncmp(o, "feed=", 5)) op.feed = o + 5; else if (!strncmp(o, "png=", 4)) op.png = o[4] ? o + 4 : NULL; else if (!strncmp(o, "self=", 5)) op.self = o + 5; else av[k++] = o; }
        ac = k > 2 ? 2 : k; }
    else while (ac > 0 && strchr(av[ac - 1], (int)'=')) { char *o = av[ac - 1]; if (!strncmp(o, "desk=", 5)) op.desk = o + 5; else if (!strncmp(o, "feed=", 5)) op.feed = o + 5; else if (!strncmp(o, "png=", 4)) op.png = o[4] ? o + 4 : NULL; else if (!strncmp(o, "self=", 5)) op.self = o + 5; else break; ac--; }
    int mut = !strcmp(v, "survival") || !strcmp(v, "pickup") || !strcmp(v, "hurt") || !strcmp(v, "hit") || !strcmp(v, "shootveh") || !strcmp(v, "give") || !strcmp(v, "move") || !strcmp(v, "mine") || !strcmp(v, "place") || !strcmp(v, "wait") || !strcmp(v, "sleep") || !strcmp(v, "craft") || !strcmp(v, "recipes") || !strcmp(v, "eat") || !strcmp(v, "act") || !strcmp(v, "walk") || !strcmp(v, "face") || !strcmp(v, "jump") || !strcmp(v, "reset") || !strcmp(v, "shoot") || !strcmp(v, "vspawn") || !strcmp(v, "door") || !strcmp(v, "bdoor") || !strcmp(v, "enter") || !strcmp(v, "exit") || !strcmp(v, "drive") || !strcmp(v, "ride") || !strcmp(v, "refuel") || (!strcmp(v, "seat") && argc == 6);
    if (mut && (r = verify(L))) { fclose(L); return r; }
    char cx[3][32]; char *av5[5];   /* a page passes the cell as one word x,y,z (the registry allows 4 params) */
    if ((!strcmp(v, "mine") || !strcmp(v, "place")) && ac == 3 && sscanf(av[2], "%31[-0-9],%31[-0-9],%31[-0-9]", cx[0], cx[1], cx[2]) == 3) {
        av5[0] = av[0]; av5[1] = av[1]; av5[2] = cx[0]; av5[3] = cx[1]; av5[4] = cx[2]; av = av5; ac = 5; }
    char *avm[4]; if (!strcmp(v, "move") && ac == 2 && sscanf(av[1], "%31[-0-9],%31[-0-9],%31[-0-9]", cx[0], cx[1], cx[2]) == 3) { avm[0] = av[0]; avm[1] = cx[0]; avm[2] = cx[1]; avm[3] = cx[2]; av = avm; ac = 4; }   /* a page passes the target as one word x,y,z */
    fold(&w, L); sim_begin(&w); r = 2;
    if (!strcmp(v, "give") && ac == 4) r = v_give(&w, L, av[0], av[1], atoi(av[2]), av[3]);
    else if (!strcmp(v, "hurt") && ac == 3) r = v_hurt(&w, L, av[0], atoi(av[1]), av[2]);
    else if (!strcmp(v, "pickup") && ac == 1) r = v_pickup(&w, L, av[0]);
    else if (!strcmp(v, "piles") && ac == 0) { fprintf(OUT, "piles=%d\n", w.np); for (int j = 0; j < w.np; j++) fprintf(OUT, "%d,%d,%d %s %d\n", w.pile[j].x, w.pile[j].y, w.pile[j].z, w.pile[j].item, w.pile[j].n); r = 0; }
    else if (!strcmp(v, "move") && ac == 4) r = v_move(&w, L, av[0], atoi(av[1]), atoi(av[2]), atoi(av[3]));
    else if (!strcmp(v, "mine") && ac == 5) r = v_mine(&w, L, av[0], av[1], atoi(av[2]), atoi(av[3]), atoi(av[4]));
    else if (!strcmp(v, "place") && ac == 5) r = v_place(&w, L, av[0], av[1], atoi(av[2]), atoi(av[3]), atoi(av[4]));
    else if (!strcmp(v, "wait") && ac == 1) r = v_wait(&w, L, atoi(av[0]));
    else if (!strcmp(v, "sleep") && ac == 1) r = v_sleep(&w, L, av[0]);
    else if (!strcmp(v, "eat") && ac == 2) r = v_eat(&w, L, av[0], av[1]);
    else if (!strcmp(v, "craft") && ac == 2) r = v_craft(&w, L, av[0], av[1]);
    else if (!strcmp(v, "recipes") && ac == 1) r = v_recipes(&w, av[0]);
    else if (!strcmp(v, "walk") && ac == 2) r = v_walk(&w, L, av[0], av[1]);
    else if (!strcmp(v, "shoot") && ac == 3) r = v_shoot(&w, L, av[0], av[1], av[2]);
    else if (!strcmp(v, "face") && ac == 2) r = v_face(&w, L, av[0], av[1]);
    else if (!strcmp(v, "jump") && ac == 1) r = v_jump(&w, L, av[0]);
    else if (!strcmp(v, "reset") && ac == 1) r = v_reset(&w, L, av[0]);
    else if (!strcmp(v, "seat") && ac == 2) r = v_seat(&w, L, av[0], av[1]);
    else if (!strcmp(v, "survival") && ac == 1) r = v_survival(&w, L, av[0]);
    else if (!strcmp(v, "survival") && ac == 0) { fprintf(OUT, "survival=%s\n", w.survival ? "on" : "off"); r = 0; }   /* read only: the folded world state */
    else if (!strcmp(v, "vspawn") && ac == 6) r = v_vspawn(&w, L, av[0], av[1], atoi(av[2]), atoi(av[3]), atoi(av[4]), av[5]);
    else if (!strcmp(v, "door") && ac == 4) r = v_vdoor(&w, L, av[0], av[1], av[2], av[3]);
    else if (!strcmp(v, "bdoor") && ac == 5) r = v_bdoor(&w, L, av[0], av[1], atoi(av[2]), atoi(av[3]), atoi(av[4]));
    else if (!strcmp(v, "enter") && ac == 3) r = v_venter(&w, L, av[0], av[1], av[2]);
    else if (!strcmp(v, "ride") && ac == 1) r = v_ride(&w, L, av[0]);
    else if (!strcmp(v, "hit") && ac == 2) r = v_hit(&w, L, av[0], atol(av[1]));
    else if (!strcmp(v, "vlift") && ac == 3) r = v_vlift(&w, L, av[0], av[1], atoi(av[2]));
    else if (!strcmp(v, "vpath") && ac == 4) r = v_path(&w, L, av[0], atoi(av[1]), atoi(av[2]), atoi(av[3]));   /* vpath: walk to a cell by a route */
    else if (!strcmp(v, "shootveh") && ac == 3) r = v_shootveh(&w, L, av[0], av[1], av[2]);
    else if (!strcmp(v, "refuel") && ac == 2) r = v_refuel(&w, L, av[0], atoi(av[1]));
    else if (!strcmp(v, "exit") && ac == 1) { Actor *a = actor(&w, av[0], 0); if (!a || !a->rveh[0]) { fprintf(stderr, "refused: you are not in a car\n"); r = 30; } else r = v_vexit(&w, L, av[0], a->rveh); }
    else if (!strcmp(v, "drive") && (ac == 4 || ac == 5)) r = v_vdrive(&w, L, av[0], atoi(av[1]), av[2], atoi(av[3]), ac == 5 ? atoi(av[4]) : 1);
    else if (!strcmp(v, "derive") && ac == 1) { if (!mdl_find(av[0])) { fprintf(stderr, "unknown model\n"); r = 13; } else { v_derive(av[0]); r = 0; } }
    else if (!strcmp(v, "vstate") && ac == 1) r = v_vstate(&w, av[0]);
    else if (!strcmp(v, "seat") && ac == 1) { Actor *a = actor(&w, av[0], 0); fprintf(OUT, "seat=%s\n", a && a->seat == 1 ? "human" : "harness"); r = 0; }   /* no SEAT row = harness */
    else if (!strcmp(v, "layer") && ac == 0) { /* read only (D225): per LAYER row `name=<n> y=<y> cells=<all> wet=<over water> dry=<over land>`, counted over every column of the heightmap; `layers=0` when there is none */
        if (!nly) printf("layers=0\n"); for (int i = 0; i < nly; i++) { int all = 0, wet = 0; for (int zz = 0; zz < hm_h; zz++) for (int xx = 0; xx < hm_w; xx++) if (layer_kind(xx, LY[i].y, zz)) { all++; if (HM[zz][xx].wl >= 0) wet++; } printf("name=%s y=%d cells=%d wet=%d dry=%d\n", LY[i].name, LY[i].y, all, wet, all - wet); } }
    else if (!strcmp(v, "skyrows") && ac == 0) { /* read only (D226): one `SKY <level-as-vox-y> <name> <kind> <pct> <seed> <clump> <over> <w> <d>` per LAYER row, the parameters the engine's sky layer needs; rmmc_project_op turns them into one skylayer: event row each */
        for (int i = 0; i < nly; i++) printf("SKY %d %s %s %d %d %d %s %d %d %d %d\n", LY[i].y, LY[i].name, LY[i].kind, LY[i].pct, LY[i].seed, LY[i].clump, LY[i].over, hm_w, hm_h, LY[i].thick, LY[i].look); r = 0; }
    else if (!strcmp(v, "clouds") && ac == 3) { /* read only (D225): the n clumps of every LAYER nearest to column (cx, cz), nearest first, one row each `CLOUD <layer> <y> <x0> <z0> <w> <d> <dist2>`; the engine draws one clump as ONE box (the GPU scene holds 128 boxes), never one row per cell */
        int cx = atoi(av[0]), cz = atoi(av[1]), n = atoi(av[2]); static int rx[8192], rz[8192], rl[8192], rd[8192]; int m = 0;
        for (int i = 0; i < nly; i++) { int c = LY[i].clump > 0 ? LY[i].clump : 1;
            for (int z0 = 0; z0 < hm_h; z0 += c) for (int x0 = 0; x0 < hm_w; x0 += c) { int hit = 0; for (int zz = z0; zz < z0 + c && zz < hm_h && !hit; zz++) for (int xx = x0; xx < x0 + c && xx < hm_w; xx++) if (layer_kind(xx, LY[i].y, zz)) { hit = 1; break; }
                if (hit && m < 8192) { int mx = x0 + c / 2 - cx, mz = z0 + c / 2 - cz; rx[m] = x0; rz[m] = z0; rl[m] = i; rd[m] = mx * mx + mz * mz; m++; } } }
        for (int k = 0; k < n && k < m; k++) { int b = k; for (int j = k + 1; j < m; j++) if (rd[j] < rd[b] || (rd[j] == rd[b] && (rz[j] < rz[b] || (rz[j] == rz[b] && rx[j] < rx[b])))) b = j;
            int t; t = rx[k]; rx[k] = rx[b]; rx[b] = t; t = rz[k]; rz[k] = rz[b]; rz[b] = t; t = rl[k]; rl[k] = rl[b]; rl[b] = t; t = rd[k]; rd[k] = rd[b]; rd[b] = t;
            int c = LY[rl[k]].clump > 0 ? LY[rl[k]].clump : 1; printf("CLOUD %s %d %d %d %d %d %d\n", LY[rl[k]].name, LY[rl[k]].y, rx[k], rz[k], c, c, rd[k]); }
        r = 0; }
    else if (!strcmp(v, "ground") && ac == 2) { int x = atoi(av[0]), z = atoi(av[1]); if (!inb(x, 0, z)) { fprintf(stderr, "out of bounds\n"); r = 11; } else { int t = top_solid(&w, x, z), wl = t >= 0 ? water_top(&w, x, z, t + 1) : -1;
        fprintf(OUT, "top=%d kind=%s water=%d\n", t, t >= 0 ? kind_at(&w, x, t, z) : "none", wl); r = 0; } }
    else if (!strcmp(v, "flight") && ac == 12) {   /* D207, read-only harness face of the rocket physics: flight <R_m> <g0_mms2> <dt_ms> <land_mms> <orbit_alt_m> <alt_um> <vr> <vt> <pitch> <thrust_uN> <mass_g> <steps>: n steps at a CONSTANT thrust and mass, one line  alt_um=.. vr=.. vt=.. down_um=.. st=..  (0 ground, 1 flight, 2 wrecked, 3 orbit) */
        RkP p = { atol(av[0]) * 1000000L, atol(av[1]), atol(av[2]), atol(av[3]), atol(av[4]) * 1000000L }; RkS st = { atol(av[5]), atol(av[6]), atol(av[7]), 0, atoi(av[8]), 0 }; long F = atol(av[9]), m = atol(av[10]), n = atol(av[11]);
        if (m < 1 || n < 0 || p.R_um < 1 || p.dt_ms < 1) r = 2; else { for (long i = 0; i < n; i++) rk_step(&p, &st, F, m); fprintf(OUT, "alt_um=%ld vr=%ld vt=%ld down_um=%ld st=%d\n", st.alt_um, st.vr, st.vt, st.down_um, st.st); r = 0; } }
    else if (!strcmp(v, "vnear") && ac == 1) {   /* D208, read-only: the vehicle a `ride` would take (nearest driver door cell within RULE veh_enter_reach): near=<id> model=<model>, or exit 13 with no car in reach; no row, so the helm popup can ask before anything is written */
        Actor *a = actor(&w, av[0], 0); if (!a || !a->has) { fprintf(stderr, "unknown actor\n"); r = 10; } else { Veh *best = NULL; int bd = 1 << 30;
            for (int i = 0; i < w.nv; i++) { Veh *vv = &w.v[i]; Seatd *s = seat_find(vv->model, "driver"); int dx, dz; if (!s || door_cell(vv, s, &dx, &dz) < 0) continue; if (!in_reach(a, dx, vv->y, dz, R("veh_enter_reach"))) continue; int d = (a->x - dx) * (a->x - dx) + (a->z - dz) * (a->z - dz); if (d < bd) { bd = d; best = vv; } }
            if (!best) { fprintf(stderr, "refused: no car within reach\n"); r = 13; } else { fprintf(OUT, "near=%s model=%s\n", best->id, best->model); r = 0; } } }
    else if (!strcmp(v, "where") && ac == 1) { Actor *a = actor(&w, av[0], 0); if (!a || !a->has) { fprintf(stderr, "unknown actor\n"); r = 10; } else { fprintf(OUT, "at=%d,%d,%d spawn=%d,%d,%d face=%c%s%s\n", a->x, a->y, a->z, a->sx, a->sy, a->sz, a->dir ? a->dir : '-', a->rveh[0] ? " car=" : "", a->rveh); r = 0; } }
    else if (!strcmp(v, "bag") && ac == 1) { Actor *a = actor(&w, av[0], 0); if (!a || !a->has) { fprintf(stderr, "unknown actor\n"); r = 10; } else { fputs("bag=", OUT); int first = 1; for (int i = 0; i < a->ni; i++) if (a->cnt[i] > 0) { fprintf(OUT, "%s%s:%d", first ? "" : ",", a->item[i], a->cnt[i]); first = 0; } if (first) fputc('-', OUT); fputc('\n', OUT); r = 0; } }
    else if (!strcmp(v, "hunger") && ac == 1) { Actor *a = actor(&w, av[0], 0);
        if (!a) { fprintf(stderr, "unknown actor\n"); r = 10; } else { fprintf(OUT, "hunger=%d max=%d starved=%d", a->hunger, Rs(&w, "hunger_max", 1), a->hunger >= Rs(&w, "starve_at", 1)); if (Rs(&w, "hp_max", 0) > 0) fprintf(OUT, " hp=%d of %d deaths=%d last_death_turn=%d", Rs(&w, "hp_max", 0) - a->hurt, Rs(&w, "hp_max", 0), a->deaths, a->ldt); fputc(10, OUT); r = 0; } }
    else if (!strcmp(v, "status") && ac == 0) {
        int mm = minute_of(w.turn); fprintf(OUT, "turn=%d minute=%d day=%ld light=%d\n", w.turn, mm, total_min(w.turn) / R("day_minutes"), light_of(mm)); r = 0; }
    else if (!strcmp(v, "fire") && ac == 0) { Ent f[MAXF], l[MAXF]; memcpy(f, w.fire, sizeof(Ent) * (size_t)w.nf); memcpy(l, w.flow, sizeof(Ent) * (size_t)w.nfl); qsort(f, (size_t)w.nf, sizeof(Ent), cmp_ent); qsort(l, (size_t)w.nfl, sizeof(Ent), cmp_ent);   /* read only: the burning and flowing cells the fold knows, sorted z y x: fire=x,y,z@start;... flow=... ('-' = none) */
        fputs("fire=", OUT); for (int i = 0; i < w.nf; i++) fprintf(OUT, "%s%d,%d,%d@%d", i ? ";" : "", f[i].x, f[i].y, f[i].z, f[i].start); if (!w.nf) fputc('-', OUT);
        fputs(" flow=", OUT); for (int i = 0; i < w.nfl; i++) fprintf(OUT, "%s%d,%d,%d@%d", i ? ";" : "", l[i].x, l[i].y, l[i].z, l[i].start); if (!w.nfl) fputc('-', OUT); fputc('\n', OUT); r = 0; }
    else if (!strcmp(v, "light")) { if (ac != 3) { fprintf(stderr, "usage: vox_op light <data_dir> <ledger> <x y z>\n"); r = 2; } else r = v_light(&w, atoi(av[0]), atoi(av[1]), atoi(av[2])); }
    else if (!strcmp(v, "lights")) { if (ac != 0) { fprintf(stderr, "usage: vox_op lights <data_dir> <ledger>\n"); r = 2; } else r = v_lights(&w); }
    else if (!strcmp(v, "cell") && ac == 3) { fprintf(OUT, "%s\n", kind_at(&w, atoi(av[0]), atoi(av[1]), atoi(av[2]))); r = 0; }
    else if (!strcmp(v, "inv") && ac == 1) { Actor *a = actor(&w, av[0], 0);
        if (!a) { fprintf(stderr, "unknown actor\n"); r = 10; } else { for (int i = 0; i < a->ni; i++) if (a->cnt[i]) fprintf(OUT, "%s=%d\n", a->item[i], a->cnt[i]); r = 0; } }
    else if (!strcmp(v, "desk") && ac == 1) { layers_off = 1; r = project(&w, av[0], -1, op.png); layers_off = 0; }
    else if (!strcmp(v, "layer") && ac == 2) r = project(&w, av[0], atoi(av[1]), op.png);
    else if (!strcmp(v, "feed") && ac == 1 && op.feed[0]) { r = write_feed(&w, av[0], &op) ? 2 : 0; if (!r) fprintf(OUT, "FEED written\n"); }
    else if (!strcmp(v, "act") && ac == 2) { r = act(&w, L, av[0], av[1]);
        if (!r) { fold(&w, L); if (op.desk[0]) r = project(&w, op.desk, -1, op.png); if (!r && op.feed[0]) r = write_feed(&w, av[0], &op) ? 2 : 0; if (!r && op.desk[0]) reload3d(op.data); } }
    else if (!strcmp(v, "verify") && ac == 0) { r = verify(L); if (!r) fprintf(OUT, "verified\n"); }
    else if (!strcmp(v, "replay") && ac == 1) {
        FILE *d = fopen(av[0], "w+x"); if (!d) { fprintf(stderr, "refused: destination exists or cannot be created\n"); r = 2; } else { FILE *keep = OUT; OUT = fopen("/dev/null", "w"); r = replay_into(L, d); fclose(OUT); OUT = keep; if (!r && !same(L, d)) r = 14; fclose(d); if (!r) fprintf(OUT, "replayed identical\n"); } }
    if (!r && (!strcmp(v, "mine") || !strcmp(v, "place") || !strcmp(v, "craft") || !strcmp(v, "eat") || !strcmp(v, "wait") || !strcmp(v, "sleep") || !strcmp(v, "move") || !strcmp(v, "give") || !strcmp(v, "walk") || !strcmp(v, "jump") || !strcmp(v, "reset") || !strcmp(v, "face") || !strcmp(v, "shoot"))) board_hook(&w, L, argv[3], argv[2], argv[0]);
    fclose(L); return r;
}
