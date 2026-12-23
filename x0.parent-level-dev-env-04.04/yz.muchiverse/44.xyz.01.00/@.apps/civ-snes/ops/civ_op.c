/* civ_op: the rules of civ-snes (BOOK 16.game/CIV-SNES-2D-AND-3D-PLAN-2026-11-27.md, decision D157).
 * ONE op, one VERB per rule (D105 shape): new move found build endturn seat, plus the read-only
 * queries status units cities map fog legal ui nextunit verify project audit.
 * The ledger is the ONLY authority. The world is the FOLD of the NEW row's seed over the RULE rows of
 * rules.pdl (their hash is in the NEW row: edit a number after a game began and verify refuses it).
 * Every mutating verb replays the ledger first (verify), applies ONE action through the same function the
 * replay uses, and appends the rows it made in a single write; a refused action writes nothing.
 * Integer only: no float, no clock, no rand(); the die is a seeded hash.
 *
 * Ledger rows (no spaces around the bars):
 *   NEW|seed|w|h|rules_hash16          then the derived UNIT rows and the SEAT rows
 *   UNIT|id|civ|kind|x|y               a start unit (derived by NEW, recomputed on replay)
 *   SEAT|civ|human or agent:basic      who plays a civ (a driver change is a row; the last row wins)
 *   MOVE|unit|x0|y0|x1|y1|cost         one step (dir: n ne e se s sw w nw)
 *   FOUND|unit|city|x|y                the settler becomes a city
 *   BUILD|city|kind                    what the city makes
 *   TURN|n                             the only thing that advances time; then, derived and recomputed on replay:
 *   PROD|city|shields|stock   BORN|unit|civ|kind|x|y   AGENT|civ|verb|arg  (+ the MOVE/FOUND/BUILD the agent made)
 * usage: civ_op <ledger> <verb> [args]      env CIV_RULES / CIV_TEXT override the data paths (a harness copy)
 * exit: 0 ok, 2 usage, 4 refused (nothing written, "refused: <why>" on stdout), 5 io / missing rule, 14 ledger refused.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/civ_op.+x civ_op.c */
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE   /* realpath, strdup on glibc 2.36 (debil) need it as well */
#include <limits.h>
#include <stdint.h>
#include <ctype.h>
#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef CIV_PLANET   /* civ-planet flavour (2026-12-20): the whole planet page is one world, 200 x 200 = 40000 tiles; civ-snes is built WITHOUT this define and is unchanged */
#define MAXT 40000
#else
#define MAXT 4096
#endif
#define MAXU 256
#define MAXC 64
#define MAXCIV 5
#define MAXR 256
#define MAXROWS 4096
#define LINE 256

enum { WATER, GRASS, FOREST, HILLS, MOUNT };
static const char *tname[] = { "water", "grass", "forest", "hills", "mountain" };
static const char tglyph[] = { '~', '.', 'T', '^', 'M' };
static const int DX[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };
static const int DY[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };
static const char *DN[8] = { "n", "ne", "e", "se", "s", "sw", "w", "nw" };

typedef struct { char name[40]; int v; } Rule;
typedef struct { char id[20]; int civ, kind, x, y, mp, alive, vet, fort, job, jt; } Unit;     /* kind 0 settler 1 warrior; vet = veteran (a COMBAT win may promote), fort = fortified (a FORTIFY row; moving or attacking clears it) */
typedef struct { char id[20]; int civ, x, y, size, build, stock, walls, box, bld; } City;      /* walls: 0 until a Walls building exists (D169: data field, never set yet); box = the food box (D173 stage B) */
typedef struct { int turn, w, h, nu, nc, nunits_made, ncities_made, nciv, size, diff, mapk, wrap; int seat_agent[MAXCIV], civid[MAXCIV], gold[MAXCIV], sci[MAXCIV], rlux[MAXCIV], rtax[MAXCIV], rsci[MAXCIV];
                 int apollo, parts[MAXCIV][3], launch[MAXCIV][2], peace, vkind, gov[MAXCIV], anarchy[MAXCIV], newgov[MAXCIV];      /* D176 stage F: government 0 despotism 1 anarchy 2 monarchy 3 republic, the anarchy turns left, the government a revolution leads to */
                       /* D175 stage D: turns since the last battle anywhere (a battle resets it); vkind 0 = conquest, 1 = score at the terminal year */
                 int research[MAXCIV], bulbs[MAXCIV], nknown[MAXCIV]; unsigned char known[MAXCIV][96];      /* D174 stage C: the advance being researched (index+1, 0 none), the accumulated science points, the advances known */
                 int victory, vturn, elim[MAXCIV], hadcity[MAXCIV];       /* D169: victory = the winning civ (0 none), elim = eliminated, hadcity = founded or took a city once */
                 unsigned seed; int ter[MAXT]; Unit u[MAXU]; City c[MAXC]; unsigned char seen[MAXCIV][MAXT]; unsigned char imp[MAXT]; } World;      /* imp: per tile bits 1 road 2 farm 4 mine, set by an IMPROVE row (terrain slice, design 2026-12-22) */

static char rules_path[PATH_MAX + 32];
static Rule rules[MAXR]; static int nrules; static uint64_t rules_hash;
static const char *kindname[] = { "settler", "warrior", "phalanx", "legion", "apollo", "structure", "component", "module", "granary", "aqueduct", "library", "temple", "marketplace", "walls", "harbor", "university", "amphitheater", "smithy" };      /* D177 stage E: kinds 4 to 7 are PROJECTS (the Apollo Program wonder and the three spaceship parts), not units */      /* D174: phalanx and legion are built only after their advance (tech.pdl UNLOCK rows) */
#define NKIND 18
#define NUNITKIND 4
static char msg[160];                      /* the last refusal reason */

/* ---------- data: rules.pdl ---------- */
static int rule(const char *n) {
    for (int i = 0; i < nrules; i++) if (!strcmp(rules[i].name, n)) return rules[i].v;
    fprintf(stderr, "civ_op: missing RULE %s\n", n); exit(5);
}
static int load_rules(const char *self) {
    char p[PATH_MAX + 32], ln[LINE], nm[40]; int v; const char *e = getenv("CIV_RULES");
    if (e && *e) snprintf(p, sizeof p, "%s", e);
    else { char r[PATH_MAX]; if (!realpath(self, r)) return 1;
        for (int i = 0; i < 3; i++) { char *s = strrchr(r, '/'); if (!s) return 1; *s = 0; }
        snprintf(p, sizeof p, "%s/rules.pdl", r); }
    snprintf(rules_path, sizeof rules_path, "%s", p); FILE *f = fopen(p, "r"); if (!f) return 1;
    uint64_t h = 1469598103934665603ULL;
    while (fgets(ln, sizeof ln, f)) if (sscanf(ln, "RULE | %39s | %d", nm, &v) == 2 && nrules < MAXR) {
        snprintf(rules[nrules].name, sizeof rules[0].name, "%s", nm); rules[nrules++].v = v;
        char t[80]; int n = snprintf(t, sizeof t, "%s=%d;", nm, v);
        for (int i = 0; i < n; i++) { h ^= (unsigned char)t[i]; h *= 1099511628211ULL; } }
    fclose(f); rules_hash = h; return nrules ? 0 : 1; }

/* ---------- D174 stage C: the advances are DATA (tech.pdl, next to rules.pdl; optional: without that file no advance exists). Its rows are folded into rules_hash, so an edit after a game began refuses the ledger. ---------- */
#define MAXTECH 96
typedef struct { char id[32]; int p1, p2; } Tech;
static Tech tech[MAXTECH]; static int ntech; static struct { char unit[16]; int tech; } unlock_[16]; static int nunlock;
static int tech_idx(const char *id) { for (int i = 0; i < ntech; i++) if (!strcmp(tech[i].id, id)) return i; return -1; }
static void tech_name(int t, char *o, size_t n) { size_t k = 0; int up = 1; for (const char *p = tech[t].id; *p && k + 1 < n; p++) { o[k++] = *p == '_' ? ' ' : up ? (char)toupper((unsigned char)*p) : *p; up = *p == '_'; } o[k] = 0; }
static void fold(const char *s) { for (; *s; s++) { rules_hash ^= (unsigned char)*s; rules_hash *= 1099511628211ULL; } }
static int tech_cycle(void) {      /* 1 when the prerequisites are cyclic: repeatedly peel the advances whose prerequisites are all peeled */
    int done[MAXTECH] = { 0 }, n = 0, prog = 1;
    while (prog) { prog = 0; for (int i = 0; i < ntech; i++) if (!done[i] && (tech[i].p1 < 0 || done[tech[i].p1]) && (tech[i].p2 < 0 || done[tech[i].p2])) { done[i] = 1; n++; prog = 1; } }
    return n != ntech; }
static int load_tech(void) {      /* 0 ok (or no file), 1 a bad table: a prerequisite that is no advance, a duplicate, a cycle */
    char p[PATH_MAX + 32], ln[LINE], a[40], b[40], c[40]; const char *e = getenv("CIV_TECH"); ntech = nunlock = 0;
    if (e && *e) snprintf(p, sizeof p, "%s", e); else { snprintf(p, sizeof p, "%s", rules_path); char *s = strrchr(p, '/'); if (!s) return 0; snprintf(s, 16, "/tech.pdl"); }
    FILE *f = fopen(p, "r"); if (!f) return 0; static char pre[MAXTECH][2][40], unl_t[16][40]; int bad = 0;
    while (fgets(ln, sizeof ln, f)) {
        if (sscanf(ln, "TECH | %39s | %39s | %39s", a, b, c) == 3) { if (ntech >= MAXTECH || tech_idx(a) >= 0) { bad = 1; continue; }
            snprintf(tech[ntech].id, 32, "%.31s", a); snprintf(pre[ntech][0], 40, "%s", b); snprintf(pre[ntech][1], 40, "%s", c); ntech++; char t[160]; snprintf(t, sizeof t, "tech=%s,%s,%s;", a, b, c); fold(t); }
        else if (sscanf(ln, "UNLOCK | %15s | %39s", a, b) == 2 && nunlock < 16) { snprintf(unlock_[nunlock].unit, 16, "%.15s", a); unlock_[nunlock].tech = -1; snprintf(unl_t[nunlock], 40, "%s", b); char t[160]; snprintf(t, sizeof t, "unlock=%s,%s;", a, b); fold(t); nunlock++; } }
    fclose(f);
    for (int i = 0; i < nunlock; i++) { unlock_[i].tech = tech_idx(unl_t[i]); if (unlock_[i].tech < 0) bad = 1; }
    for (int i = 0; i < ntech; i++) { for (int k = 0; k < 2; k++) { const char *q = pre[i][k]; int t = !strcmp(q, "-") ? -1 : tech_idx(q); if (strcmp(q, "-") && t < 0) bad = 1; if (k) tech[i].p2 = t; else tech[i].p1 = t; } }
    if (!bad && tech_cycle()) bad = 1;
    return bad; }

/* ---------- setup names and presets (every number is a RULE row; D157 setup) ---------- */
#ifdef CIV_PLANET
static const char *sizename[] = { "small", "medium", "large", "huge", "planet" };
#define NSIZE 5
#else
static const char *sizename[] = { "small", "medium", "large", "huge" };
#define NSIZE 4
#endif
static const char *diffname[] = { "easy", "normal", "hard" };
/* D170 map profiles: 0 random, 1 earth = earth_classic (lat 75 to -60, the first Earth map; its name stays "earth" so every old NEW row and grid hash holds), 2 earth_world (lat 90 to -90: the Arctic and Antarctica), 3 random_wrap (the random terrain on a map that wraps east-west). earth_classic is accepted as another name of 1. */
static const char *mapname[] = { "random", "earth", "earth_world", "random_wrap" };
#define NMAP 4
static int prof_lat(int mapk, int north) { return rule(mapk == 2 ? (north ? "earthw_lat_north" : "earthw_lat_south") : (north ? "earth_lat_north" : "earth_lat_south")); }
static int is_earth(int mapk) { return mapk == 1 || mapk == 2; }
static int map_idx(const char *s);
static int name_idx(const char *const *tab, int n, const char *s) { for (int i = 0; i < n; i++) if (!strcmp(tab[i], s)) return i; return -1; }
static int map_idx(const char *s) { for (int i = 0; i < NMAP; i++) if (!strcmp(mapname[i], s)) return i; return !strcmp(s, "earth_classic") ? 1 : -1; }
static int rule_size(int size, const char *what) { char n[80]; snprintf(n, sizeof n, "size_%s_%s", sizename[size], what); return rule(n); }
static int rule_diff(int diff, const char *what) { char n[80]; snprintf(n, sizeof n, "diff_%s_%s", diffname[diff], what); return rule(n); }
static void text_for(const char *key, char *out, size_t n);
/* ---------- the civs are DATA: numbers in RULE rows civ_<k>_{r,g,b,lat,lon,explore_pct} (k = 1..civ_count), words (id, name, leader, colour) in text.pdl ---------- */
static int rule_civ(int k, const char *what) { char n[64]; snprintf(n, sizeof n, "civ_%d_%s", k + 1, what); return rule(n); }
static void civ_word(int k, const char *what, char *o, size_t n) { char key[64]; snprintf(key, sizeof key, "civ_%d_%s", k + 1, what); text_for(key, o, n); }
static int civ_index(const char *id) { char w[48]; for (int k = 0; k < rule("civ_count"); k++) { civ_word(k, "id", w, sizeof w); if (!strcmp(w, id)) return k; } return -1; }

/* ---------- seeded hash and the world ---------- */
static uint32_t mix(uint32_t s, int x, int y, int st) {
    uint32_t h = s * 0x9E3779B9u; h ^= (uint32_t)x * 0x85EBCA6Bu; h ^= (uint32_t)y * 0xC2B2AE35u; h ^= (uint32_t)st * 0x27D4EB2Fu;
    h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; return h; }
static int classify(World *W, int x, int y, int v, int sea, int hill, int mount) {
    int fpct = rule("forest_pct");
    if (v < sea) return WATER;
    if (v >= mount) return MOUNT;
    if (v >= hill) return HILLS;
    return (int)(mix(W->seed, x, y, 2) % 100) >= fpct ? FOREST : GRASS; }
static int gen_terrain(World *W) {
    int w = W->w, h = W->h, S = rule_size(W->size, "noise"), fine = rule("noise_fine"), em = rule_size(W->size, "edge"), ep = rule("edge_pen");
    int sea = rule("sea"), hill = rule("hill"), mount = rule("mount"), land = 0;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        int i = x / S, j = y / S, fx = x % S, fy = y % S;
        int a = (int)(mix(W->seed, i, j, 7) % 100), b = (int)(mix(W->seed, i + 1, j, 7) % 100);
        int c = (int)(mix(W->seed, i, j + 1, 7) % 100), d = (int)(mix(W->seed, i + 1, j + 1, 7) % 100);
        int v = ((a * (S - fx) + b * fx) * (S - fy) + (c * (S - fx) + d * fx) * fy) / (S * S);
        v += (int)(mix(W->seed, x, y, 1) % (uint32_t)fine) - fine / 2;
        int dm = x; if (y < dm) dm = y; if (w - 1 - x < dm) dm = w - 1 - x; if (h - 1 - y < dm) dm = h - 1 - y;
        if (W->wrap) { dm = y; if (h - 1 - y < dm) dm = h - 1 - y; }      /* D170: on a wrapping map the east and west edges are not coasts: only the north and south edges sink */
        if (dm < em) v -= (em - dm) * ep;
        int k = classify(W, x, y, v, sea, hill, mount);
        W->ter[y * w + x] = k; if (k != WATER) land++; }
    return land; }

/* ---------- the real Earth: ETOPO5 (the SAME file @.apps/earth-moth reads; one authority, never copied) ---------- */
#define ETW 4320
#define ETH 2160
static int16_t *etopo; static char etopo_path[PATH_MAX + 64];
static int find_etopo(void) {
    const char *e = getenv("CIV_ETOPO"); if (e && *e) { snprintf(etopo_path, sizeof etopo_path, "%s", e); return access(etopo_path, R_OK); }
    char r[PATH_MAX]; if (!realpath(rules_path, r)) return 1;
    for (;;) { char *s = strrchr(r, '/'); if (!s) return 1; *s = 0;
        snprintf(etopo_path, sizeof etopo_path, "%s/#.NNEST_ASSETS/rta-sources/earth-moth/ETOPO5.DAT", r);
        if (access(etopo_path, R_OK) == 0) return 0;
        snprintf(etopo_path, sizeof etopo_path, "%s/&.hq-apps/plus-phone/deps/etopo5/ETOPO5.DAT", r);      /* D168: the published etopo5 dep (not in git otherwise) */
        if (access(etopo_path, R_OK) == 0) return 0;
        if (!r[0]) return 1; } }
static int load_etopo(void) {            /* big-endian int16, ETW x ETH, row 0 = 90N, col 0 = 0E (earth_moth_op.c load_etopo) */
    if (etopo) return 0;
    if (find_etopo()) return 1;
    FILE *f = fopen(etopo_path, "rb"); if (!f) return 1; size_t n = (size_t)ETW * ETH; etopo = malloc(n * 2); if (!etopo) { fclose(f); return 1; }
    if (fread(etopo, 2, n, f) != n) { free(etopo); etopo = NULL; fclose(f); return 1; } fclose(f);
    for (size_t i = 0; i < n; i++) { unsigned u = (unsigned)(uint16_t)etopo[i]; etopo[i] = (int16_t)((u >> 8) | ((u & 0xff) << 8)); }
    return 0; }
/* elevation at a coordinate in whole degrees x10 (lat10 -899..899, lon10 -1800..3599): the same cell rule as earth_moth_op.c elev_at (12 cells a degree) */
static int elev10(int lat10, int lon10) {
    int east = lon10 < 0 ? lon10 + 3600 : lon10; if (east >= 3600) east = 3599; if (lat10 > 899) lat10 = 899; if (lat10 < -899) lat10 = -899;
    int col = east * 12 / 10, row = (900 - lat10) * 12 / 10; if (col >= ETW) col = ETW - 1; if (row >= ETH) row = ETH - 1; if (row < 0) row = 0;
    return etopo[(size_t)row * ETW + col]; }
/* a tile's elevation: the mean of earth_sub x earth_sub samples over the tile's span (integer) */
static int cur_mapk = 1;      /* the profile the next tile_elev samples (gen_earth sets it) */
static int tile_elev(int w, int h, int x, int y) {
    int mk = cur_mapk, top = prof_lat(mk, 1), bot = prof_lat(mk, 0), sub = rule("earth_sub"); long sum = 0;
    for (int sy = 0; sy < sub; sy++) for (int sx = 0; sx < sub; sx++) {
        int lon10 = -1800 + (int)(((long)x * sub + sx) * 3600 / ((long)w * sub)) + (int)(3600 / ((long)w * sub * 2));
        int lat10 = top * 10 - (int)(((long)y * sub + sy) * (long)(top - bot) * 10 / ((long)h * sub)) - (int)((long)(top - bot) * 10 / ((long)h * sub * 2));
        sum += elev10(lat10, lon10); }
    return (int)(sum / (sub * sub)); }
static int gen_earth(World *W) {
    if (load_etopo()) return -1;
    cur_mapk = W->mapk;
    int sea = rule("earth_sea"), hill = rule("earth_hill"), mount = rule("earth_mount"), land = 0;
    for (int y = 0; y < W->h; y++) for (int x = 0; x < W->w; x++) {
        int k = classify(W, x, y, tile_elev(W->w, W->h, x, y), sea, hill, mount); W->ter[y * W->w + x] = k; if (k != WATER) land++; }
    return land; }
static uint64_t grid_hash(const World *W) { uint64_t h = 1469598103934665603ULL; for (int i = 0; i < W->w * W->h; i++) { h ^= (uint64_t)(W->ter[i] + 1); h *= 1099511628211ULL; } return h; }
static int wnx(const World *W, int x) { if (!W->wrap) return x; x %= W->w; return x < 0 ? x + W->w : x; }      /* D170: east-west wrap: a column outside the map is the column on the other side (only when the map wraps) */
static int in_map(const World *W, int x, int y) { x = wnx(W, x); return x >= 0 && y >= 0 && x < W->w && y < W->h; }
static int wdx(const World *W, int a, int b) { int d = abs(a - b); return W->wrap && W->w - d < d ? W->w - d : d; }      /* the shortest east-west distance (across the seam when wrapping) */
static int tcost(int k) { return k == GRASS ? rule("cost_grass") : k == FOREST ? rule("cost_forest") : k == HILLS ? rule("cost_hills") : rule("cost_mountain"); }

/* ---------- the fold helpers ---------- */
static Unit *unit_at(World *W, int x, int y) { x = wnx(W, x); for (int i = 0; i < W->nu; i++) if (W->u[i].alive && W->u[i].x == x && W->u[i].y == y) return &W->u[i]; return NULL; }
static City *city_at(World *W, int x, int y) { x = wnx(W, x); for (int i = 0; i < W->nc; i++) if (W->c[i].x == x && W->c[i].y == y) return &W->c[i]; return NULL; }
static Unit *unit_id(World *W, const char *id) { for (int i = 0; i < W->nu; i++) if (W->u[i].alive && !strcmp(W->u[i].id, id)) return &W->u[i]; return NULL; }
static City *city_id(World *W, const char *id) { for (int i = 0; i < W->nc; i++) if (!strcmp(W->c[i].id, id)) return &W->c[i]; return NULL; }
static int civ_of(const char *s) { return !strncmp(s, "civ", 3) && s[3] >= '1' && s[3] <= '4' && !s[4] ? s[3] - '0' : 0; }
static void reveal(World *W, int civ, int x, int y) {
    int r = rule("sight");
    for (int dy = -r; dy <= r; dy++) for (int dx = -r; dx <= r; dx++) if (in_map(W, x + dx, y + dy)) W->seen[civ][(y + dy) * W->w + wnx(W, x + dx)] = 1; }
static int mp_of(int kind) { char n[32]; snprintf(n, sizeof n, "mp_%s", kindname[kind]); return rule(n); }
static int cost_of(int kind) { char n[32]; snprintf(n, sizeof n, "cost_%s", kindname[kind]); return rule(n); }
static Unit *add_unit(World *W, int civ, int kind, int x, int y) {
    if (W->nu >= MAXU) return NULL;
    Unit *u = &W->u[W->nu++]; snprintf(u->id, sizeof u->id, "u%d", ++W->nunits_made);
    u->civ = civ; u->kind = kind; u->x = x; u->y = y; u->alive = 1; u->mp = mp_of(kind);
    reveal(W, civ, x, y); return u; }
static void refresh_mp(World *W) { for (int i = 0; i < W->nu; i++) if (W->u[i].alive) W->u[i].mp = mp_of(W->u[i].kind); }
static int refuse(const char *m) { snprintf(msg, sizeof msg, "%s", m); return 4; }
/* the words of D169 live in text.pdl: a refusal or result sentence is a TEXT row, {U} = the unit's name, {C} = the civ's name */
static char say[100];                      /* the result sentence of the last accepted verb (the bar line) */
static void sentence(const char *key, const char *u, const char *c, char *out, size_t n) {
    char t[160], o[160]; size_t k = 0; text_for(key, t, sizeof t);
    for (const char *p = t; *p && k + 1 < sizeof o; ) {
        if (!strncmp(p, "{U}", 3)) { for (const char *q = u ? u : ""; *q && k + 1 < sizeof o; q++) o[k++] = *q; p += 3; }
        else if (!strncmp(p, "{C}", 3)) { for (const char *q = c ? c : ""; *q && k + 1 < sizeof o; q++) o[k++] = *q; p += 3; }
        else o[k++] = *p++; }
    o[k] = 0; snprintf(out, n, "%s", o); }
static int refuse_t(const char *key) { sentence(key, "", "", msg, sizeof msg); return 4; }
static void unit_name(int kind, char *o, size_t n) { char k[24]; snprintf(k, sizeof k, "unit_%d_name", kind); text_for(k, o, n); }
static void civ_name(const World *W, int civ, char *o, size_t n);

/* the rows a verb made are collected here and written (or compared on replay) as one block */
typedef struct { char r[MAXROWS][LINE]; int n; } Rows;
static void rowf(Rows *R, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void rowf(Rows *R, const char *fmt, ...) { if (R->n >= MAXROWS) return; va_list ap; va_start(ap, fmt); vsnprintf(R->r[R->n++], LINE, fmt, ap); va_end(ap); }

/* ---------- RULE: new (start units) ---------- */
static int land_free(World *W, int x, int y) { return in_map(W, x, y) && W->ter[y * W->w + wnx(W, x)] != WATER && !unit_at(W, x, y) && !city_at(W, x, y); }
typedef struct { unsigned seed; int size, diff, rivals, mapk, pick; } Setup;
static int place_near(World *W, int civ, int kind, int bx, int by, Rows *R) {
    for (int d = 0; d < 8; d++) { int k = (2 + d) & 7;     /* east first, then clockwise */
        if (land_free(W, bx + DX[k], by + DY[k])) {
            Unit *u = add_unit(W, civ, kind, wnx(W, bx + DX[k]), by + DY[k]); rowf(R, "UNIT|%s|civ%d|%s|%d|%d", u->id, civ, kindname[kind], u->x, u->y); return 1; } }
    return 0; }
/* where a civ wants to start: random maps = four fixed spots of the map, earth = a latitude and longitude of the RULE rows */
static void start_target(World *W, int civ, int *tx, int *ty) {
    if (is_earth(W->mapk)) { int lat = rule_civ(W->civid[civ], "lat"), lon = rule_civ(W->civid[civ], "lon"), top = prof_lat(W->mapk, 1), bot = prof_lat(W->mapk, 0);
        *tx = (lon + 180) * W->w / 360; *ty = (top - lat) * W->h / (top - bot); return; }
    *tx = civ == 1 ? W->w / 4 : civ == 2 ? (3 * W->w) / 4 : W->w / 2; *ty = civ <= 2 ? W->h / 2 : civ == 3 ? W->h / 4 : (3 * W->h) / 4; }
static int do_new(World *W, const Setup *S, Rows *R) {
    unsigned seed = S->seed;
    if (S->size < 0 || S->size >= NSIZE) return refuse("size is small medium large or huge");
    if (S->diff < 0 || S->diff > 2) return refuse("difficulty is easy normal or hard");
    if (S->rivals < 1 || S->rivals > 3) return refuse("rivals are 1 to 3");
    if (S->mapk < 0 || S->mapk >= NMAP) return refuse("map is random, earth, earth_world or random_wrap");
    if (S->pick < 0 || S->pick >= rule("civ_count")) return refuse("no such civ to play");
    memset(W, 0, sizeof *W); W->seed = seed; W->size = S->size; W->diff = S->diff; W->mapk = S->mapk; W->nciv = 1 + S->rivals;
    W->wrap = is_earth(S->mapk) ? rule("map_wrap_x") : S->mapk == 3; W->civid[1] = S->pick; { int k = 0; for (int slot = 2; slot <= W->nciv; slot++) { while (k == S->pick) k++; if (k >= rule("civ_count")) return refuse("not enough civs for that many rivals"); W->civid[slot] = k++; } }
    W->w = rule_size(S->size, "w"); W->h = rule_size(S->size, "h");
    if (W->w * W->h > MAXT || W->w < 8 || W->h < 6) return refuse("map size out of range");
    int land = is_earth(W->mapk) ? gen_earth(W) : gen_terrain(W);
    if (land < 0) return refuse("the ETOPO5 earth data is missing");
    if (land < rule_size(S->size, "land")) return refuse("not enough land for this seed");
    { char cid[48]; civ_word(S->pick, "id", cid, sizeof cid); rowf(R, "NEW|%u|%d|%d|%016llx|%s|%s|%d|%s|%016llx|%s", seed, W->w, W->h, (unsigned long long)rules_hash, sizename[S->size], diffname[S->diff], S->rivals, mapname[S->mapk], (unsigned long long)grid_hash(W), cid); }
    for (int civ = 1; civ <= W->nciv; civ++) {
        int tx, ty, best = 1 << 30, bx = -1, by = -1; start_target(W, civ, &tx, &ty);
        for (int y = 0; y < W->h; y++) for (int x = 0; x < W->w; x++) if (W->ter[y * W->w + x] == GRASS && land_free(W, x, y)) {
            int d = abs(x - tx) + abs(y - ty); if (d < best) { best = d; bx = x; by = y; } }
        if (bx < 0) return refuse("no grass start for a civ");
        Unit *s = add_unit(W, civ, 0, bx, by); rowf(R, "UNIT|%s|civ%d|settler|%d|%d", s->id, civ, bx, by);
        if (!place_near(W, civ, 1, bx, by, R)) return refuse("no room for the warrior");
        if (civ == 1) for (int i = 0; i < rule_diff(S->diff, "human_warriors"); i++) { if (!place_near(W, civ, 1, bx, by, R)) return refuse("no room for the extra warrior"); }
        else for (int i = 0; i < rule_diff(S->diff, "rival_settlers"); i++) { if (!place_near(W, civ, 0, bx, by, R)) return refuse("no room for the extra settler"); } }
    for (int civ = 1; civ <= W->nciv; civ++) { W->gold[civ] = rule("start_gold"); W->rlux[civ] = rule("rate_default_lux"); W->rtax[civ] = rule("rate_default_tax"); W->rsci[civ] = rule("rate_default_sci"); W->seat_agent[civ] = civ > 1; rowf(R, "SEAT|civ%d|%s", civ, civ > 1 ? "agent:basic" : "human"); }
    return 0; }

/* ---------- RULE: combat (D169; the real Civilization 1 integer algorithm, BOOK 16.game/CIV1-REAL-RULES-FROM-THE-MANUALS-AND-WHAT-CIV-SNES-MUST-CHANGE-2026-11-28.md section 2) ----------
 * Every number is a RULE row: the x8 scale, the terrain multipliers on the thread's x2 scale (grass 2 = x1, forest 3 = x1.5, hills 4 = x2, mountain 6 = x3), fortified 6 on the x4 scale (x1.5), veteran 3/2, walls 12 on the x4 scale (x3).
 * A battle is ONE roll each: roll_x = hash(seed, turn, attacker id, defender id, side) mod strength_x (strength at least 1), the higher roll wins, a tie goes to the defender. No clock, no rand(). */
static int ncity_of(World *W, int civ);
static int unit_stat(int kind, const char *what) { char n[48]; snprintf(n, sizeof n, "unit_%s_%s", kindname[kind], what); return rule(n); }
static int terr_mult(int k) { return k == FOREST ? rule("def_terr_forest") : k == HILLS ? rule("def_terr_hills") : k == MOUNT ? rule("def_terr_mount") : rule("def_terr_grass"); }
static int att_strength(int nom, int vet) {
    long a = (long)nom * rule("combat_scale"); if (vet) a = a * rule("vet_num") / rule("vet_den"); return a < 1 ? 1 : (int)a; }
static int def_strength(int nom, int vet, int fort, int terr, int walls) {
    long d = (long)nom * rule("combat_scale"); d = d * terr / rule("terr_base");
    if (walls) d = d * rule("wall_mult") / rule("fort_none"); else d = d * (fort ? rule("fort_fortified") : rule("fort_none")) / rule("fort_none");
    if (vet) { d = d * rule("vet_num") / rule("vet_den"); }
    return d < 1 ? 1 : (int)d; }
static int roll_wins(int ra, int rd) { return ra > rd; }       /* the attacker wins only on a strictly higher roll: a tie goes to the defender */
static long wins_count(int a, int d) { long n = 0; for (int ra = 0; ra < a; ra++) for (int rd = 0; rd < d; rd++) if (roll_wins(ra, rd)) n++; return n; }    /* ENUMERATES every roll pair */
static int win_pm(int a, int d) { return a > d ? 1000 * (2 * a - d - 1) / (2 * a) : 1000 * (a - 1) / (2 * d); }       /* the manual's exact formula, per mille, integer */
static int uid_num(const char *id) { return atoi(id + 1); }
static int roll_for(const World *W, const Unit *a, const Unit *d, int side, int mod) { return (int)(mix(W->seed, W->turn, uid_num(a->id) * 4096 + uid_num(d->id), side) % (uint32_t)mod); }
static int walls_at(World *W, int x, int y, int civ) { City *c = city_at(W, x, y); return c && c->civ != civ && c->walls; }
/* the defender of a square: the unit with the highest defence score (terrain, fortified, veteran included), the lowest id on a tie; *dstr = its strength against this attacker */
static Unit *pick_defender(World *W, int x, int y, int att_civ, int att_nom, int *dstr) {
    Unit *best = NULL; int bs = -1, walls = walls_at(W, x, y, att_civ) && att_nom < rule("wall_ignore_att");
    for (int i = 0; i < W->nu; i++) { Unit *d = &W->u[i]; if (!d->alive || d->x != x || d->y != y || d->civ == att_civ) continue;
        int s = def_strength(unit_stat(d->kind, "def"), d->vet, d->fort, terr_mult(W->ter[y * W->w + x]), walls); if (s > bs) { bs = s; best = d; } }
    if (dstr) { *dstr = bs; }
    return best; }
static void civ_name(const World *W, int civ, char *o, size_t n) { civ_word(W->civid[civ], "name", o, n); }
static void kill_unit(World *W, Unit *k, Rows *R) { k->alive = 0; rowf(R, "KILLED|%s|civ%d|%d|%d", k->id, k->civ, k->x, k->y); (void)W; }
/* a civ with no city (and one it once had, or no unit left) is eliminated, its units are removed; when ONE civ is left that is the conquest victory: one derived row */
static void check_end(World *W, int civ, Rows *R) {
    if (W->elim[civ] || W->victory || ncity_of(W, civ) > 0) return;
    int nu = 0; for (int i = 0; i < W->nu; i++) if (W->u[i].alive && W->u[i].civ == civ) nu++;
    if (!W->hadcity[civ] && nu > 0) return;
    W->elim[civ] = 1;
    for (int i = 0; i < W->nu; i++) if (W->u[i].alive && W->u[i].civ == civ) { W->u[i].alive = 0; rowf(R, "REMOVED|%s|civ%d", W->u[i].id, civ); }
    rowf(R, "ELIMINATED|civ%d", civ);
    int left = 0, last = 0; for (int s = 1; s <= W->nciv; s++) if (!W->elim[s]) { left++; last = s; }
    if (left == 1) { W->victory = last; W->vturn = W->turn; rowf(R, "VICTORY|civ%d|conquest|%d", last, W->turn); } }
static void say_over(World *W) { char cn[48]; civ_name(W, W->victory, cn, sizeof cn); sentence("res_over", "", cn, say, sizeof say); }
static int do_attack(World *W, Unit *u, int nx, int ny, Rows *R) {
    int an = unit_stat(u->kind, "att"); if (an <= 0) return refuse_t("ref_cant_attack");
    if (u->mp <= 0) return refuse("no moves left this turn");
    int dstr; Unit *d = pick_defender(W, nx, ny, u->civ, an, &dstr); if (!d) return refuse_t("ref_nothing");
    City *c = city_at(W, nx, ny); int incity = c && c->civ != u->civ, walls = walls_at(W, nx, ny, u->civ) && an < rule("wall_ignore_att");
    W->peace = 0;      /* SNES-MAN: even one battle resets the peace points */
    int a = att_strength(an, u->vet), ra = roll_for(W, u, d, 'a', a), rd = roll_for(W, u, d, 'd', dstr), awin = roll_wins(ra, rd);
    rowf(R, "ATTACK|%s|%d|%d|%d|%d", u->id, u->x, u->y, nx, ny);
    rowf(R, "COMBAT|%s|%s|a=%d|d=%d|ra=%d|rd=%d|winner=%s", u->id, d->id, a, dstr, ra, rd, awin ? "attacker" : "defender");
    u->fort = 0; u->mp -= rule("attack_cost"); if (u->mp < 0) u->mp = 0;
    Unit *win = awin ? u : d; char un[24]; unit_name(u->kind, un, sizeof un);
    int dciv = d->civ, promoted = 0;
    if (awin) {
        if (incity) { kill_unit(W, d, R); if (!walls && c->size > 1) { c->size--; rowf(R, "POP|%s|%d", c->id, c->size); } }       /* in a city the other defenders survive, the city loses a population point unless it has walls */
        else for (int i = 0; i < W->nu; i++) { Unit *k = &W->u[i]; if (k->alive && k->x == nx && k->y == ny && k->civ == dciv) kill_unit(W, k, R); }    /* outside a city ALL units on the square die */ }
    else kill_unit(W, u, R);
    if (!win->vet && roll_for(W, u, d, 'v', 100) < rule("vet_pct")) { win->vet = 1; promoted = 1; rowf(R, "VET|%s", win->id); }
    sentence(awin ? (promoted ? "res_won_vet" : "res_won") : "res_lost", un, "", say, sizeof say);
    check_end(W, dciv, R); check_end(W, u->civ, R);
    if (W->victory) { say_over(W); }
    return 0; }
static int do_fortify(World *W, Unit *u, Rows *R) {
    (void)W; if (unit_stat(u->kind, "att") <= 0 && unit_stat(u->kind, "def") <= 0) return refuse_t("ref_cant_fortify");
    if (u->fort) return refuse_t("ref_already_fort");
    u->fort = 1; rowf(R, "FORTIFY|%s", u->id); char un[24]; unit_name(u->kind, un, sizeof un); sentence("res_fort", un, "", say, sizeof say); return 0; }
static int do_work(World *W, Unit *u, const char *what, Rows *R) {      /* terrain slice: a settler starts a road, farm or mine on its tile; the job finishes on an endturn (IMPROVE row) */
    int bit = !strcmp(what, "road") ? 1 : !strcmp(what, "farm") ? 2 : !strcmp(what, "mine") ? 4 : 0;
    if (!bit) return refuse("unknown improvement (road, farm or mine)");
    if (u->kind != 0) return refuse("only a settler can work the land");
    if (u->mp <= 0) return refuse("no moves left this turn");
    int k = W->ter[u->y * W->w + u->x];
    if (k == WATER) return refuse("water cannot be improved");
    if (bit == 2 && k != GRASS) return refuse("a farm needs grassland");
    if (bit == 4 && k != HILLS && k != MOUNT) return refuse("a mine needs hills or mountains");
    if (W->imp[u->y * W->w + u->x] & bit) return refuse("the tile already has that improvement");
    int turns = rule(bit == 1 ? "road_turns" : bit == 2 ? "farm_turns" : "mine_turns");
    u->job = bit; u->jt = turns; u->mp -= rule("work_mp_cost"); if (u->mp < 0) u->mp = 0; u->fort = 0;
    rowf(R, "WORK|%s|%s|%d", u->id, what, turns); return 0; }
static int own_here(World *W, int x, int y, int civ) { int n = 0; for (int i = 0; i < W->nu; i++) if (W->u[i].alive && W->u[i].x == x && W->u[i].y == y && W->u[i].civ == civ) n++; return n; }
static int stack_room(World *W, Unit *u, int x, int y) { Unit *o = unit_at(W, x, y); if (!o || o->civ != u->civ) return 0; return own_here(W, x, y, u->civ) < (city_at(W, x, y) ? rule("stack_max_city") : rule("stack_max_field")); }

/* ---------- RULE: move ---------- */
static int dir_of(const char *s) { for (int i = 0; i < 8; i++) if (!strcmp(s, DN[i])) return i; return -1; }
static int do_move(World *W, Unit *u, int d, Rows *R) {
    int nx = wnx(W, u->x + DX[d]), ny = u->y + DY[d];
    if (u->mp <= 0) return refuse("no moves left this turn");
    if (!in_map(W, nx, ny)) return refuse("off the map");
    int k = W->ter[ny * W->w + nx];
    if (k == WATER) return refuse("water: land units cannot enter");
    { Unit *o = unit_at(W, nx, ny); if (o && o->civ != u->civ) return do_attack(W, u, nx, ny, R); }      /* D169: a move onto an enemy IS the attack (the manuals' way) */
    if (unit_at(W, nx, ny) && !stack_room(W, u, nx, ny)) return refuse("a unit is already there");
    City *c = city_at(W, nx, ny); int took = c && c->civ != u->civ;
    if (took && unit_stat(u->kind, "att") <= 0) return refuse_t("ref_cant_take");       /* only a soldier walks into an empty enemy city */
    int cost = tcost(k), ox = u->x, oy = u->y; if ((W->imp[ny * W->w + nx] & 1) && cost > rule("road_move_cost")) cost = rule("road_move_cost");      /* a road tile costs at most road_move_cost to enter */
    u->mp -= cost; if (u->mp < 0) u->mp = 0;       /* the last step may overspend, as in the reference game */
    u->x = nx; u->y = ny; u->fort = 0; u->job = 0; reveal(W, u->civ, nx, ny);      /* moving cancels a work job */
    rowf(R, "MOVE|%s|%d|%d|%d|%d|%d", u->id, ox, oy, nx, ny, cost);
    if (took) { int from = c->civ; c->civ = u->civ; W->hadcity[u->civ] = 1; reveal(W, u->civ, nx, ny);
        rowf(R, "CAPTURE|%s|civ%d|civ%d|%d", c->id, from, u->civ, c->size);         /* the city keeps its size (GAP in the sources: stopgap, D169) */
        char cn[48]; civ_name(W, from, cn, sizeof cn); sentence("res_taken", "", cn, say, sizeof say);
        check_end(W, from, R); if (W->elim[from]) sentence("res_taken_last", "", cn, say, sizeof say); if (W->victory) say_over(W); }
    return 0; }

/* ---------- RULE: found ---------- */
static int do_found(World *W, Unit *u, Rows *R) {
    if (u->kind != 0) return refuse("only a settler can found a city");
    if (W->ter[u->y * W->w + u->x] == WATER) return refuse("not on water");
    for (int i = 0; i < W->nc; i++) if (wdx(W, W->c[i].x, u->x) + abs(W->c[i].y - u->y) < rule("citygap")) return refuse("too close to another city");
    if (W->nc >= MAXC) return refuse("too many cities");
    City *c = &W->c[W->nc++]; snprintf(c->id, sizeof c->id, "c%d", ++W->ncities_made);
    c->civ = u->civ; c->x = u->x; c->y = u->y; c->size = rule("city_start_size"); c->build = rule("default_build"); c->stock = 0; c->walls = 0; c->box = 0; c->bld = 0; W->hadcity[u->civ] = 1;
    u->alive = 0; reveal(W, c->civ, c->x, c->y);
    rowf(R, "FOUND|%s|%s|%d|%d", u->id, c->id, c->x, c->y); return 0; }

/* ---------- D174 stage C: research, learning, what an advance unlocks ---------- */
static int tech_cost(const World *W, int civ) { return rule("tech_cost_base") * (W->nknown[civ] + 1); }      /* STOPGAP: the sources give no cost formula; removal: the Civilopedia chart */
static int unit_unlocked(const World *W, int civ, int kind, char *need, size_t n) {
    for (int i = 0; i < nunlock; i++) if (!strcmp(unlock_[i].unit, kindname[kind]) && !W->known[civ][unlock_[i].tech]) { tech_name(unlock_[i].tech, need, n); return 0; }
    return 1; }
static int do_research(World *W, int civ, const char *id, Rows *R) {
    int t = tech_idx(id); if (t < 0) return refuse_t("ref_no_tech");
    if (W->known[civ][t]) return refuse_t("ref_tech_known");
    for (int k = 0; k < 2; k++) { int q = k ? tech[t].p2 : tech[t].p1; if (q >= 0 && !W->known[civ][q]) { char nm[48]; tech_name(q, nm, sizeof nm); sentence("ref_needs", nm, "", msg, sizeof msg); return 4; } }
    W->research[civ] = t + 1; rowf(R, "RESEARCH|civ%d|%s", civ, tech[t].id); return 0; }

/* ---------- RULE: build ---------- */
static int kind_of(const char *s) { for (int k = 0; k < NKIND; k++) if (!strcmp(s, kindname[k])) return k; return -1; }
static int do_build(World *W, City *c, int kind, Rows *R) {
    if (kind < 0) return refuse("unknown unit kind");
    { char need[48]; if (!unit_unlocked(W, c->civ, kind, need, sizeof need)) { sentence("ref_needs", need, "", msg, sizeof msg); return 4; } }
    if (c->build == kind) return refuse("already building that");
    if (kind >= 8 && (c->bld & (1 << (kind - 8)))) return refuse("that building already stands in the city");
    if (kind == 4 && W->apollo) return refuse("the Apollo Program already exists somewhere in the world");
    if (kind >= 5 && kind < 8 && !W->apollo) return refuse("the Apollo Program must exist before spaceship parts can be built");
    if (kind >= 5 && kind < 8 && W->launch[c->civ][0]) return refuse("your spaceship has already been launched");
    c->build = kind; rowf(R, "BUILD|%s|%s", c->id, kindname[kind]); return 0; }

/* ---------- the rival agent (basic): legal moves, weights from rules, a validator that writes the row ---------- */
typedef struct { int score, verb; Unit *u; City *c; int d, kind; } Cand;  /* verb 0 found 1 build 2 move 3 attack (score = the exact win chance per mille, D169) 4 take an empty enemy city */
static int unseen_at(World *W, int civ, int x, int y) {
    int r = rule("sight"), n = 0;
    for (int dy = -r; dy <= r; dy++) for (int dx = -r; dx <= r; dx++) if (in_map(W, x + dx, y + dy) && !W->seen[civ][(y + dy) * W->w + wnx(W, x + dx)]) n++;
    return n; }
static int mp_ok_move(World *W, Unit *u, int d) {
    int nx = wnx(W, u->x + DX[d]), ny = u->y + DY[d];
    if (u->mp <= 0 || !in_map(W, nx, ny) || W->ter[ny * W->w + nx] == WATER || unit_at(W, nx, ny)) return 0;
    City *c = city_at(W, nx, ny); return !c || c->civ == u->civ; }
static int found_ok(World *W, Unit *u) {
    if (u->kind != 0) return 0;
    for (int i = 0; i < W->nc; i++) if (wdx(W, W->c[i].x, u->x) + abs(W->c[i].y - u->y) < rule("citygap")) return 0;
    return W->nc < MAXC; }
static int ncity_of(World *W, int civ) { int n = 0; for (int i = 0; i < W->nc; i++) if (W->c[i].civ == civ) n++; return n; }
/* the candidate list in a FIXED order: units by id (found, then n..nw), then cities by id (build). The first highest score wins. */
static int candidates(World *W, int civ, Cand *out, int max) {
    int n = 0;
    for (int i = 0; i < W->nu && n < max; i++) { Unit *u = &W->u[i]; if (!u->alive || u->civ != civ || u->mp <= 0) continue;
        if (found_ok(W, u)) { out[n++] = (Cand){ rule("aiw_found"), 0, u, NULL, 0, 0 }; }
        for (int d = 0; d < 8 && n < max; d++) {
            int ex = wnx(W, u->x + DX[d]), ey = u->y + DY[d];
            if (in_map(W, ex, ey) && W->ter[ey * W->w + ex] != WATER && u->kind && unit_stat(u->kind, "att") > 0) { Unit *e = unit_at(W, ex, ey); City *ec = city_at(W, ex, ey);
                if (e && e->civ != civ) { int dstr; Unit *df = pick_defender(W, ex, ey, civ, unit_stat(u->kind, "att"), &dstr); int pm = df ? win_pm(att_strength(unit_stat(u->kind, "att"), u->vet), dstr) : 0;
                    if (pm >= rule_diff(W->diff, "attack_min_pm")) { out[n++] = (Cand){ pm, 3, u, NULL, d, 0 }; } continue; }
                if (!e && ec && ec->civ != civ && n < max) { out[n++] = (Cand){ rule("aiw_capture"), 4, u, NULL, d, 0 }; continue; } }
            if (n >= max || !mp_ok_move(W, u, d)) continue;
            int sc = (rule("aiw_explore") * rule_civ(W->civid[civ], "explore_pct") / 100) * unseen_at(W, civ, u->x + DX[d], u->y + DY[d]) + rule("aiw_walk");
            if (u->kind == 0 && ncity_of(W, civ) == 0) sc += rule("aiw_walk");
            out[n++] = (Cand){ sc, 2, u, NULL, d, 0 }; } }
    for (int i = 0; i < W->nc && n < max; i++) { City *c = &W->c[i]; if (c->civ != civ) continue;
        int want = ncity_of(W, civ) < rule("ai_cities") ? 0 : 1;
        if (c->build != want) out[n++] = (Cand){ rule("aiw_build"), 1, NULL, c, 0, want }; }
    return n; }
static int agent_turn(World *W, int civ, Rows *R) {
    int acted = 0, lim = rule_diff(W->diff, "agent_actions");
    for (int a = 0; a < lim; a++) {
        Cand cs[MAXU * 9 + MAXC]; int n = candidates(W, civ, cs, (int)(sizeof cs / sizeof cs[0])), best = -1;
        for (int i = 0; i < n; i++) if (cs[i].score > 0 && (best < 0 || cs[i].score > cs[best].score)) best = i;
        if (best < 0) break;
        Cand *c = &cs[best]; int rc;
        if (c->verb == 3) { rowf(R, "AGENT|civ%d|attack|%s", civ, c->u->id); rc = do_attack(W, c->u, wnx(W, c->u->x + DX[c->d]), c->u->y + DY[c->d], R); }
        else if (c->verb == 4) { rowf(R, "AGENT|civ%d|move|%s", civ, c->u->id); rc = do_move(W, c->u, c->d, R); }
        else if (c->verb == 0) { rowf(R, "AGENT|civ%d|found|%s", civ, c->u->id); rc = do_found(W, c->u, R); }
        else if (c->verb == 1) { rowf(R, "AGENT|civ%d|build|%s", civ, c->c->id); rc = do_build(W, c->c, c->kind, R); }
        else { rowf(R, "AGENT|civ%d|move|%s", civ, c->u->id); rc = do_move(W, c->u, c->d, R); }
        if (rc) { fprintf(stderr, "civ_op: agent chose an illegal action (%s): a bug\n", msg); exit(5); }
        acted++; if (W->victory || W->elim[civ]) break; }
    return acted; }

/* ---------- RULE: yields, growth, production, trade (D173 stage B; BOOK 16.game/CIV1-REAL-RULES-FROM-THE-MANUALS-AND-WHAT-CIV-SNES-MUST-CHANGE-2026-11-28.md sections 3, 5, 6) ----------
 * A city works its centre tile (free) and `size` more tiles of its radius (RULE city_radius_sq: 5 = the 21-square fat cross). WHICH tiles is a GAP in the sources (the manual does not give the governor): STOPGAP, the best score
 * work_w_food*F + work_w_res*R + work_w_trade*T, the first in scan order on a tie, a tile worked once, a centre never worked by another city, cities served in id order. Removal: the Civilopedia/governor rule when found.
 * Terrain yields are RULE rows (PC-MAN terrain chart); under Despotism a square producing despot_cap or more of one thing loses one (PC-MAN). Nothing here is stored: yields are a pure function of the fold. */
static int yl(int k, int what, int gov) { static const char *tn[] = { "water", "grass", "forest", "hills", "mount" }, *wn[] = { "f", "r", "t" }; char n[40]; snprintf(n, sizeof n, "yield_%s_%s", tn[k], wn[what]); int v = rule(n); if (gov <= 1) return v >= rule("despot_cap") ? v - 1 : v;      /* despotism and anarchy: a square of 3 or more loses one (PC-MAN) */
    return (gov == 3 && what == 2 && v >= 1) ? v + rule("republic_trade_bonus") : v; }      /* the republic: +1 trade on a square that already has trade (PC-MAN) */
static int wk[MAXC][32][2], wkn[MAXC];      /* the tiles each city works (the last all_yields): the query `worked` prints them */
static int yraw(int k, int what) { static const char *tn[] = { "water", "grass", "forest", "hills", "mount" }, *wn[] = { "f", "r", "t" }; char n[40]; snprintf(n, sizeof n, "yield_%s_%s", tn[k], wn[what]); return rule(n); }
static void tile_yield(World *W, int civ, int x, int y, int o[3]) { int k = W->ter[y * W->w + wnx(W, x)], im = W->imp[y * W->w + wnx(W, x)], gov = W->gov[civ]; for (int i = 0; i < 3; i++) o[i] = yl(k, i, gov);
    if (im) { int add[3] = { (im & 2) ? rule("farm_food_add") : 0, (im & 4) ? rule("mine_res_add") : 0, (im & 1) ? rule("road_trade_add") : 0 };      /* an improvement adds BEFORE the Despotism cap (design 2026-12-22) */
        for (int i = 0; i < 3; i++) if (add[i]) { int v = yraw(k, i) + add[i]; if (gov <= 1 && v >= rule("despot_cap")) v--; if (gov == 3 && i == 2 && v >= 1) v += rule("republic_trade_bonus"); o[i] = v; } } }
/* the yields of every city (out[ci][0..2] = food resources trade), tiles claimed in city id order */
static void all_yields(World *W, int out[MAXC][3]) {
    static unsigned char claimed[MAXT]; memset(claimed, 0, sizeof claimed);
    for (int i = 0; i < W->nc; i++) claimed[W->c[i].y * W->w + W->c[i].x] = 1;
    int wf = rule("work_w_food"), wr = rule("work_w_res"), wt = rule("work_w_trade"), rsq = rule("city_radius_sq");
    for (int i = 0; i < W->nc; i++) { City *c = &W->c[i]; tile_yield(W, c->civ, c->x, c->y, out[i]); wkn[i] = 0;
        for (int n = 0; n < c->size; n++) { int best = -1, bx = 0, by = 0, bo[3] = { 0, 0, 0 };
            for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) { if ((!dx && !dy) || dx * dx + dy * dy > rsq || !in_map(W, c->x + dx, c->y + dy)) continue;
                int x = wnx(W, c->x + dx), y = c->y + dy; if (claimed[y * W->w + x]) continue; int o[3]; tile_yield(W, c->civ, x, y, o); if ((c->bld & 64) && W->ter[y * W->w + x] == WATER) o[0] += rule("bld_harbor_water_food"); int s = wf * o[0] + wr * o[1] + wt * o[2];
                if (s > best) { best = s; bx = x; by = y; bo[0] = o[0]; bo[1] = o[1]; bo[2] = o[2]; } }
            if (best < 0) break;
            claimed[by * W->w + bx] = 1; for (int k = 0; k < 3; k++) out[i][k] += bo[k];
            if (wkn[i] < 32) { wk[i][wkn[i]][0] = bx; wk[i][wkn[i]++][1] = by; } } } }
static int box_size(int size) { return (size + 1) * rule("food_box_mult"); }
static int do_rates(World *W, int civ, int l, int t, int s, Rows *R) {
    if (l < 0 || t < 0 || s < 0 || l + t + s != rule("rate_sum")) return refuse_t("ref_rates_sum");
    if (W->gov[civ] == 1) return refuse("anarchy: all trade goes to luxury, the rates cannot be set");
    int mx = W->gov[civ] == 3 ? rule("rate_max_republic") : W->gov[civ] == 2 ? rule("rate_max_monarchy") : rule("rate_max");      /* D176: the maximum rate depends on the government (DOC: Civ1 FAQ 60/70/80%, not in the PC manual) */
    if (l > mx || t > mx || s > mx) return refuse_t("ref_rates_max");
    W->rlux[civ] = l; W->rtax[civ] = t; W->rsci[civ] = s; rowf(R, "RATES|civ%d|%d|%d|%d", civ, l, t, s); return 0; }

/* ---------- RULE: endturn (production, births, mp, then the agents) ---------- */
/* ---------- D175 stage D: the score and the terminal year (PC-MAN "Winning", SNES-MAN pp.66-68) ---------- */
/* ---------- D176 stage F: governments and happiness (PC-MAN "Cities": content by difficulty, luxury, martial law, disorder) ---------- */
static const char *govname[] = { "despotism", "anarchy", "monarchy", "republic" };
static int mil_here(World *W, const City *c) { int n = 0; for (int i = 0; i < W->nu; i++) if (W->u[i].alive && W->u[i].civ == c->civ && W->u[i].x == c->x && W->u[i].y == c->y && W->u[i].kind != 0) n++; return n; }
static void eff_rates(const World *W, int civ, int *l, int *t, int *s) { if (W->gov[civ] == 1) { *l = rule("rate_sum"); *t = 0; *s = 0; return; } *l = W->rlux[civ]; *t = W->rtax[civ]; *s = W->rsci[civ]; }      /* STOPGAP: under anarchy all trade is luxury (PC-MAN: no tax, no research; the real split is a GAP) */
/* o = happy, content, unhappy of city i: the first base citizens are content (difficulty), the rest unhappy; every lux_step luxury makes an unhappy content, else a content happy; under monarchy each military unit in the city calms one unhappy (to martial_max) */
static void city_hap(World *W, int Y[MAXC][3], int i, int o[3]) {
    City *c = &W->c[i]; int l, t, s; eff_rates(W, c->civ, &l, &t, &s); int base = rule_diff(W->diff, "content"), con = c->size < base ? c->size : base, unh = c->size - con, hap = 0;
    int lux = Y[i][2] * l / rule("rate_sum");
    for (int k = lux / rule("lux_step"); k > 0; k--) { if (unh > 0) { unh--; con++; } else if (con > 0) { con--; hap++; } }
    if (W->gov[c->civ] == 2) { int m = mil_here(W, c); if (m > rule("martial_max")) m = rule("martial_max"); while (m-- > 0 && unh > 0) { unh--; con++; } }
    if (c->bld & 256) { int k = rule("bld_amph_content"); while (k-- > 0 && unh > 0) { unh--; con++; } }      /* amphitheater (bit 8) */
    if (c->bld & 8) { int k = rule("bld_temple_content"); while (k-- > 0 && unh > 0) { unh--; con++; } }      /* temple (bit 3): content citizens, like martial law */
    o[0] = hap; o[1] = con; o[2] = unh; }
static int disorder(const int h[3]) { return h[2] > h[0]; }      /* disorder when the unhappy outnumber the happy (content ignored) */
static int civ_count(World *W, int civ, int what) { static int Y[MAXC][3]; all_yields(W, Y); int n = 0; for (int i = 0; i < W->nc; i++) if (W->c[i].civ == civ) { int h[3]; city_hap(W, Y, i, h); n += h[what]; } return n; }
static int civ_content(World *W, int civ) { return civ_count(W, civ, 1); }
static int civ_happy(World *W, int civ) { return civ_count(W, civ, 0); }
static int civ_score(World *W, int civ) { return civ_happy(W, civ) * rule("score_happy") + civ_content(W, civ) * rule("score_content") + W->peace * rule("score_peace"); }      /* the Wonder, futuristic-advance and pollution terms of the manual are 0: nothing of them exists yet */
static int do_revolution(World *W, int civ, const char *to, Rows *R) {
    int g = !strcmp(to, "monarchy") ? 2 : !strcmp(to, "republic") ? 3 : !strcmp(to, "despotism") ? 0 : -1; if (g < 0) return refuse("the governments are despotism, monarchy and republic");
    if (W->gov[civ] == 1) return refuse("a revolution is already under way");
    if (W->gov[civ] == g) return refuse("you already have that government");
    const char *need = g == 2 ? "monarchy" : g == 3 ? "the_republic" : NULL;
    if (need) { int t = tech_idx(need); if (t < 0 || !W->known[civ][t]) { snprintf(msg, sizeof msg, "you need the advance %s first", need); return 4; } }
    W->gov[civ] = 1; W->anarchy[civ] = rule("anarchy_turns"); W->newgov[civ] = g; rowf(R, "REVOLUTION|civ%d|%s", civ, to); return 0; }
static int do_launch(World *W, int civ, Rows *R) {
    if (!W->apollo) return refuse("the Apollo Program does not exist yet");
    if (W->launch[civ][0]) return refuse("your spaceship has already been launched");
    if (W->parts[civ][0] < rule("space_min_structure") || W->parts[civ][1] < rule("space_min_component") || W->parts[civ][2] < rule("space_min_module")) return refuse("the ship needs at least one structure, one component and one module");
    W->launch[civ][0] = W->turn; W->launch[civ][1] = rule("space_flight_turns");      /* STOPGAP: a fixed flight time and certain success (PC-MAN gives no formula) */
    rowf(R, "LAUNCH|civ%d|%d|%d|%d|%d", civ, W->parts[civ][0], W->parts[civ][1], W->parts[civ][2], W->turn); return 0; }
static int do_endturn(World *W, Rows *R) {
    W->turn++; W->peace++; rowf(R, "TURN|%d", W->turn);
    for (int i = 0; i < W->nu; i++) { Unit *u = &W->u[i]; if (u->alive && u->job && --u->jt <= 0) { W->imp[u->y * W->w + u->x] |= (unsigned char)u->job; rowf(R, "IMPROVE|%d|%d|%s", u->x, u->y, u->job == 1 ? "road" : u->job == 2 ? "farm" : "mine"); u->job = 0; } }
    static int Y[MAXC][3]; all_yields(W, Y); int lx[MAXCIV] = { 0 }, sc[MAXCIV] = { 0 }, tx[MAXCIV] = { 0 };
    for (int i = 0; i < W->nc; i++) { City *c = &W->c[i];
        int hp[3]; city_hap(W, Y, i, hp); int dis = disorder(hp); if (dis) rowf(R, "DISORDER|%s|%d|%d", c->id, hp[2], hp[0]);      /* D176: no production, tax, luxury or science while in disorder */
        int sh = dis ? 0 : Y[i][1] * (100 + ((c->bld & 512) ? rule("bld_smithy_shield_pct") : 0)) / 100 + (W->seat_agent[c->civ] ? rule_diff(W->diff, "rival_shield_add") : 0); c->stock += sh;
        rowf(R, "PROD|%s|%d|%d", c->id, sh, c->stock);
        if (c->build >= 5 && c->build < 8 && W->launch[c->civ][0]) c->build = rule("default_build");      /* a launched ship cannot be changed: stop building parts */
        int cost = cost_of(c->build);
        if (c->build >= 8) {      /* a building completes in the city: BUILT row, a bit in c->bld (design 2026-12-22, slice 1: granary, aqueduct) */
            if (c->stock >= cost) { int pk = c->build; c->stock -= cost; c->bld |= 1 << (pk - 8); if (pk == 13) c->walls = 1; c->build = rule("default_build"); rowf(R, "BUILT|%s|%s", c->id, kindname[pk]); } }
        else if (c->build >= NUNITKIND) {      /* D177: a project completes in place, nothing is born */
            if (c->stock >= cost && !(c->build >= 5 && !W->apollo)) { c->stock -= cost; int pk = c->build;
                if (pk == 4) { W->apollo = c->civ; c->build = rule("default_build"); } else W->parts[c->civ][pk - 5]++;
                rowf(R, "PROJECT|%s|civ%d|%s", c->id, c->civ, kindname[pk]); } }
        else if (c->stock >= cost) {
            int bx = -1, by = -1;
            if (!unit_at(W, c->x, c->y)) { bx = c->x; by = c->y; }
            for (int d = 0; d < 8 && bx < 0; d++) if (land_free(W, c->x + DX[d], c->y + DY[d])) { bx = wnx(W, c->x + DX[d]); by = c->y + DY[d]; }
            if (bx >= 0) { Unit *u = add_unit(W, c->civ, c->build, bx, by); if (u) { c->stock -= cost; rowf(R, "BORN|%s|civ%d|%s|%d|%d", u->id, c->civ, kindname[c->build], bx, by); } } }
        int sur = Y[i][0] - c->size * rule("food_per_citizen"), grew = 0, starved = 0; c->box += sur;
        if (c->box >= box_size(c->size)) { if (c->size < ((c->bld & 2) ? rule("city_cap_aq") : rule("city_cap_noaq"))) { int keep = (c->bld & 1) ? box_size(c->size) * rule("bld_granary_keep_num") / rule("bld_granary_keep_den") : 0; c->size++; c->box = keep; grew = 1; } else c->box = box_size(c->size); }
        else if (c->box < 0) { if (c->size > 1) { c->size--; starved = 1; } c->box = 0; }
        rowf(R, "YIELD|%s|%d|%d|%d|%d|%d|%d", c->id, Y[i][0], Y[i][1], Y[i][2], sur, c->size, c->box);
        if (grew) rowf(R, "GROW|%s|%d", c->id, c->size);
        if (starved) rowf(R, "STARVE|%s|%d", c->id, c->size);
        int cv = c->civ, el, et, es; eff_rates(W, cv, &el, &et, &es); (void)et; int tr = dis ? 0 : Y[i][2], l = tr * el / rule("rate_sum"), s0 = tr * es / rule("rate_sum"), s = s0 * (100 + ((c->bld & 4) ? rule("bld_library_sci_pct") : 0) + ((c->bld & 128) ? rule("bld_university_sci_pct") : 0)) / 100, t0 = tr - l - s0, tt = t0 * (100 + ((c->bld & 16) ? rule("bld_marketplace_tax_pct") : 0)) / 100; lx[cv] += l; sc[cv] += s; tx[cv] += tt; }      /* library (bit 2) multiplies the science share, marketplace (bit 4) the tax share, both on the base share (design 2026-12-22) */
    for (int civ = 1; civ <= W->nciv; civ++) if (!W->elim[civ]) { W->gold[civ] += tx[civ]; W->sci[civ] += sc[civ]; rowf(R, "ECON|civ%d|%d|%d|%d|%d|%d", civ, tx[civ], lx[civ], sc[civ], W->gold[civ], W->sci[civ]); }
    for (int civ = 1; civ <= W->nciv; civ++) if (!W->elim[civ] && W->gov[civ] == 1 && --W->anarchy[civ] <= 0) { W->gov[civ] = W->newgov[civ]; rowf(R, "GOV|civ%d|%s", civ, govname[W->gov[civ]]); }      /* the revolution ends after anarchy_turns endturns */
    for (int civ = 1; civ <= W->nciv; civ++) if (!W->elim[civ]) { W->bulbs[civ] += sc[civ];
        int t = W->research[civ] - 1;
        if (t >= 0 && W->bulbs[civ] >= tech_cost(W, civ)) { W->bulbs[civ] -= tech_cost(W, civ); W->known[civ][t] = 1; W->nknown[civ]++; W->research[civ] = 0; rowf(R, "LEARN|civ%d|%s|%d|%d", civ, tech[t].id, W->nknown[civ], W->bulbs[civ]); } }
    refresh_mp(W);
    for (int civ = 1; civ <= W->nciv; civ++) if (W->seat_agent[civ] && !W->elim[civ] && !W->victory) agent_turn(W, civ, R);
    for (int civ = 1; civ <= W->nciv && !W->victory; civ++) if (!W->elim[civ] && W->launch[civ][0] && W->turn >= W->launch[civ][0] + W->launch[civ][1]) {      /* the first ship to arrive wins (PC-MAN) */
        W->victory = civ; W->vturn = W->turn; W->vkind = 2; rowf(R, "VICTORY|civ%d|space|%d", civ, W->turn); }
    if (!W->victory && rule("year0") + rule("year_step") * W->turn >= rule_diff(W->diff, "term_year")) {      /* the terminal year: the highest score wins, a tie goes to the lowest civ number */
        int best = -1, win = 0; for (int civ = 1; civ <= W->nciv; civ++) if (!W->elim[civ]) { int s = civ_score(W, civ); rowf(R, "SCORE|civ%d|%d", civ, s); if (s > best) { best = s; win = civ; } }
        W->victory = win; W->vturn = W->turn; W->vkind = 1; rowf(R, "VICTORY|civ%d|score|%d", win, W->turn); }
    { int fought = 0; for (int i = 0; i < R->n; i++) if (!strncmp(R->r[i], "COMBAT|", 7)) fought = 1;
      say[0] = 0; if (fought) sentence("res_rival", "", "", say, sizeof say); if (W->victory) say_over(W); }
    return 0; }

/* ---------- ledger: load, replay (verify), append ---------- */
#define MAXLEDGER 400000   /* rows a ledger may have (about 5000 turns of a 4-civ game): a longer one is REFUSED, never silently cut (it was a fixed 8192 before 2026-11-27) */
static char **g_lines; static int g_n, g_cap;
static void free_lines(void) { for (int i = 0; i < g_n; i++) free(g_lines[i]); free(g_lines); g_lines = NULL; g_n = g_cap = 0; }
static int read_ledger(const char *path) {
    FILE *f = fopen(path, "r"); char ln[LINE * 2]; free_lines(); if (!f) return 5;
    while (fgets(ln, sizeof ln, f)) { ln[strcspn(ln, "\r\n")] = 0; if (!ln[0]) continue;
        if (g_n >= MAXLEDGER) { fclose(f); fprintf(stderr, "civ_op: the ledger has more than %d rows: refused, not cut\n", MAXLEDGER); return 14; }
        if (g_n >= g_cap) { g_cap = g_cap ? g_cap * 2 : 4096; g_lines = realloc(g_lines, (size_t)g_cap * sizeof *g_lines); if (!g_lines) return 5; }
        g_lines[g_n++] = strdup(ln); }
    fclose(f); return 0; }
static int bad(int at, const char *why) { fprintf(stderr, "ledger line %d: %s\n", at + 1, why); return 14; }
/* compare the block just made to the next lines of the ledger (skip the first when it is the row being applied) */
static int match_block(const Rows *R, int from, int at) {
    for (int i = from; i < R->n; i++) { if (at + i - from >= g_n) return bad(g_n, "a derived row is missing"); if (strcmp(g_lines[at + i - from], R->r[i])) { fprintf(stderr, "ledger line %d: expected %s\n", at + i - from + 1, R->r[i]); return bad(at + i - from, "a derived row differs from the rules"); } }
    return 0; }
static int replay(World *W) {
    static Rows R; if (g_n < 1) return bad(0, "empty ledger"); int at = 0; unsigned seed; int w, h, riv; unsigned long long hh, gh; char sz[16], df[16], mp[16], pk[48];
    if (sscanf(g_lines[0], "NEW|%u|%d|%d|%llx|%15[^|]|%15[^|]|%d|%15[^|]|%llx|%47s", &seed, &w, &h, &hh, sz, df, &riv, mp, &gh, pk) != 10) return bad(0, "first row is not NEW (seed, size, difficulty, rivals, map, civ)");
    if (hh != (unsigned long long)rules_hash) return bad(0, "rules.pdl changed after the game began (hash)");
    Setup S = { seed, name_idx(sizename, NSIZE, sz), name_idx(diffname, 3, df), riv, map_idx(mp), civ_index(pk) };
    if (S.size < 0 || S.diff < 0 || S.mapk < 0 || S.pick < 0) return bad(0, "the setup in the NEW row is not a known size, difficulty, map or civ");
    R.n = 0; if (do_new(W, &S, &R)) return bad(0, msg);
    if (w != W->w || h != W->h) return bad(0, "map size differs from the rules");
    if (gh != (unsigned long long)grid_hash(W)) return bad(0, "the map grid differs from the one the game began with (source data changed)");
    int rc = match_block(&R, 0, 0); if (rc) return rc; at = R.n;
    while (at < g_n) { char *l = g_lines[at]; R.n = 0; char a[16], b[16]; int x0, y0, x1, y1, cost, n;
        if (W->victory) return bad(at, "a row after the victory: the game is over");
        if (sscanf(l, "ATTACK|%15[^|]|%d|%d|%d|%d", a, &x0, &y0, &x1, &y1) == 5) {
            Unit *u = unit_id(W, a); if (!u) return bad(at, "ATTACK by a unit that does not exist");
            if (u->x != x0 || u->y != y0 || wdx(W, x1, x0) > 1 || abs(y1 - y0) > 1 || x1 != wnx(W, x1)) return bad(at, "ATTACK does not start where the unit is");
            if (do_attack(W, u, x1, y1, &R)) return bad(at, msg);
            if (strcmp(R.r[0], l)) return bad(at, "ATTACK differs from the rules");
            rc = match_block(&R, 1, at + 1); if (rc) return rc; at += R.n; }
        else if (sscanf(l, "FORTIFY|%15s", a) == 1) {
            Unit *u = unit_id(W, a); if (!u) return bad(at, "FORTIFY of a unit that does not exist");
            if (do_fortify(W, u, &R)) return bad(at, msg);
            at++; }
        else if (sscanf(l, "WORK|%15[^|]|%15[^|]|%d", a, b, &x0) == 3) {
            Unit *u = unit_id(W, a); if (!u) return bad(at, "WORK by a unit that does not exist");
            if (do_work(W, u, b, &R)) return bad(at, msg);
            if (strcmp(R.r[0], l)) return bad(at, "WORK differs from the rules");
            at++; }
        else if (sscanf(l, "MOVE|%15[^|]|%d|%d|%d|%d|%d", a, &x0, &y0, &x1, &y1, &cost) == 6) {
            Unit *u = unit_id(W, a); int d = -1; if (!u) return bad(at, "MOVE of a unit that does not exist");
            for (int i = 0; i < 8; i++) if (wnx(W, x0 + DX[i]) == x1 && DY[i] == y1 - y0) d = i;
            if (d < 0 || u->x != x0 || u->y != y0) return bad(at, "MOVE does not start where the unit is");
            if (do_move(W, u, d, &R)) return bad(at, msg);
            if (strcmp(R.r[0], l)) { return bad(at, "MOVE cost differs from the rules"); }
            rc = match_block(&R, 1, at + 1); if (rc) return rc; at += R.n; }
        else if (sscanf(l, "FOUND|%15[^|]|%15[^|]|%d|%d", a, b, &x0, &y0) == 4) {
            Unit *u = unit_id(W, a); if (!u) return bad(at, "FOUND by a unit that does not exist");
            if (do_found(W, u, &R)) { return bad(at, msg); }
            if (strcmp(R.r[0], l)) { return bad(at, "FOUND differs from the rules"); }
            at++; }
        else if (sscanf(l, "BUILD|%15[^|]|%15s", a, b) == 2) {
            City *c = city_id(W, a); if (!c) return bad(at, "BUILD of a city that does not exist");
            if (do_build(W, c, kind_of(b), &R)) { return bad(at, msg); }
            at++; }
        else if (sscanf(l, "RESEARCH|%15[^|]|%31s", a, b) == 2) {
            int civ = civ_of(a); if (!civ || civ > W->nciv) return bad(at, "bad RESEARCH row");
            if (do_research(W, civ, b, &R)) return bad(at, msg);
            at++; }
        else if (sscanf(l, "LAUNCH|%15[^|]|", a) == 1) {
            int civ = civ_of(a); if (!civ || civ > W->nciv) return bad(at, "bad LAUNCH row");
            if (do_launch(W, civ, &R)) return bad(at, msg);
            if (strcmp(R.r[0], l)) return bad(at, "LAUNCH differs from the rules");
            at++; }
        else if (sscanf(l, "REVOLUTION|%15[^|]|%15s", a, b) == 2) {
            int civ = civ_of(a); if (!civ || civ > W->nciv) return bad(at, "bad REVOLUTION row");
            if (do_revolution(W, civ, b, &R)) return bad(at, msg);
            if (strcmp(R.r[0], l)) return bad(at, "REVOLUTION differs from the rules");
            at++; }
        else if (sscanf(l, "RATES|%15[^|]|%d|%d|%d", a, &x0, &y0, &x1) == 4) {
            int civ = civ_of(a); if (!civ || civ > W->nciv) return bad(at, "bad RATES row");
            if (do_rates(W, civ, x0, y0, x1, &R)) return bad(at, msg);
            if (strcmp(R.r[0], l)) return bad(at, "RATES differs from the rules");
            at++; }
        else if (sscanf(l, "SEAT|%15[^|]|%15s", a, b) == 2) {
            int civ = civ_of(a); if (!civ || civ > W->nciv || (strcmp(b, "human") && strcmp(b, "agent:basic"))) return bad(at, "bad SEAT row"); W->seat_agent[civ] = strcmp(b, "human") != 0; at++; }
        else if (sscanf(l, "TURN|%d", &n) == 1) {
            if (n != W->turn + 1) return bad(at, "TURN out of order");
            do_endturn(W, &R); if (strcmp(R.r[0], l)) return bad(at, "TURN differs"); rc = match_block(&R, 1, at + 1); if (rc) return rc; at += R.n; }
        else return bad(at, "unknown or forged row"); }
    return 0; }
static int append_rows(const char *path, const Rows *R) {
    FILE *f = fopen(path, "a"); if (!f) return 5; static char buf[MAXROWS / 4 * LINE]; size_t n = 0;
    for (int i = 0; i < R->n; i++) { size_t l = strlen(R->r[i]); if (n + l + 2 > sizeof buf) { fclose(f); return 5; } memcpy(buf + n, R->r[i], l); n += l; buf[n++] = '\n'; }
    int rc = fwrite(buf, 1, n, f) == n ? 0 : 5; fclose(f); return rc; }

/* ---------- queries ---------- */
static int vis(World *W, int civ, int x, int y) { return civ == 0 || W->seen[civ][y * W->w + x]; }
static void cmd_map(World *W, int civ) {
    for (int y = 0; y < W->h; y++) { for (int x = 0; x < W->w; x++) { char ch;
        if (!vis(W, civ, x, y)) ch = ' '; else { Unit *u = unit_at(W, x, y); City *c = city_at(W, x, y);
            ch = c ? "ABCD"[c->civ - 1] : u ? (u->kind ? "wxyv"[u->civ - 1] : "szqr"[u->civ - 1]) : tglyph[W->ter[y * W->w + x]]; }
        putchar(ch); } putchar('\n'); } }
static void year_text(int turn, char *o, size_t n) { int y = rule("year0") + rule("year_step") * turn; if (y < 0) snprintf(o, n, "%d BC", -y); else snprintf(o, n, "%d AD", y); }
static void text_for(const char *key, char *out, size_t n) {
    char p[PATH_MAX + 32], ln[LINE], k[40], t[160]; const char *e = getenv("CIV_TEXT"); snprintf(out, n, "%s", key);
    if (e && *e) snprintf(p, sizeof p, "%s", e); else { snprintf(p, sizeof p, "%s", rules_path); char *s = strrchr(p, '/'); if (!s) return; snprintf(s, 16, "/text.pdl"); }
    FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(ln, sizeof ln, f)) if (sscanf(ln, "TEXT | %39s | %159[^\n]", k, t) == 2 && !strcmp(k, key)) { snprintf(out, n, "%s", t); break; }
    fclose(f); }
/* ui: the left bar of the editor (the rmmc shape: nick_line, stat_line, stat_line2) and the one NEXT line */
static void cmd_ui(World *W, int civ, const char *sel) {
    char yr[24], t[160]; year_text(W->turn, yr, sizeof yr); Unit *u = sel && *sel ? unit_id(W, sel) : NULL; City *sc = sel && *sel ? city_id(W, sel) : NULL;
    int nus = 0; for (int i = 0; i < W->nu; i++) if (W->u[i].alive && W->u[i].civ == civ) nus++;
    printf("turn=%d\nyear=%s\nnick_line=Turn %d  %s\n", W->turn, yr, W->turn, yr);
    if (u) printf("stat_line=%s %s  moves %d%s%s\nstat_line2=%s at %d,%d\n", u->id, kindname[u->kind], u->mp, u->vet ? " vet" : "", u->fort ? " fort" : "", tname[W->ter[u->y * W->w + u->x]], u->x, u->y);
    else if (sc) { static int Y[MAXC][3]; all_yields(W, Y); int ci = (int)(sc - W->c); printf("stat_line=%s size %d  makes %s\nstat_line2=food %+d  shields %d  stock %d/%d\n", sc->id, sc->size, kindname[sc->build], Y[ci][0] - sc->size * rule("food_per_citizen"), Y[ci][1], sc->stock, cost_of(sc->build)); }
    else printf("stat_line=units %d  cities %d\nstat_line2=Gold %d  Tax %d Lux %d Sci %d\n", nus, ncity_of(W, civ), W->gold[civ], W->rtax[civ], W->rlux[civ], W->rsci[civ]);
    int has_settler = 0, moves_left = 0, ncity = ncity_of(W, civ);
    for (int i = 0; i < W->nu; i++) if (W->u[i].alive && W->u[i].civ == civ) { if (W->u[i].kind == 0) has_settler = 1; if (W->u[i].mp > 0) moves_left = 1; }
    const char *key = ncity == 0 && has_settler ? (u && u->kind == 0 ? (found_ok(W, u) ? "next_found" : "next_walk") : "next_pick") : ncity > 0 && W->turn == 0 ? "next_endturn" : moves_left ? "next_move" : "next_end";
    printf("score_line=Score %d  ends %d AD\n", civ_score(W, civ), rule_diff(W->diff, "term_year"));
    if (W->research[civ]) { char nm[48]; tech_name(W->research[civ] - 1, nm, sizeof nm); printf("research_line=Research %s %d/%d\n", nm, W->bulbs[civ], tech_cost(W, civ)); } else printf("research_line=No research chosen\n");
    text_for(key, t, sizeof t); if (W->victory) { say_over(W); snprintf(t, sizeof t, "%s", say); } printf("next=%s\n", t);
    { char nm[48], ld[48], co[24]; civ_word(W->civid[civ], "name", nm, sizeof nm); civ_word(W->civid[civ], "leader", ld, sizeof ld); civ_word(W->civid[civ], "colour", co, sizeof co);
      printf("civ=%s\nleader=%s\ncolour=%s\nrgb=%d,%d,%d\n", nm, ld, co, rule_civ(W->civid[civ], "r"), rule_civ(W->civid[civ], "g"), rule_civ(W->civid[civ], "b"));
      for (int s = 1; s <= W->nciv; s++) { civ_word(W->civid[s], "name", nm, sizeof nm); printf("party_%d_label=%s%s\nparty_%d_id=civ_%d\nparty_%d_cls=%s\n", s - 1, s == civ ? "> " : "", nm, s - 1, s, s - 1, s == civ ? "active" : "idle"); }
      printf("n_party=%d\n", W->nciv); } }
static void cmd_status(World *W) {
    { int nu1 = 0, nu2 = 0; for (int i = 0; i < W->nu; i++) if (W->u[i].alive) { if (W->u[i].civ == 1) nu1++; else nu2++; } printf("turn=%d cities=%d/%d units=%d/%d seats=%s/%s civs=%d size=%s diff=%s map=%s\n", W->turn, ncity_of(W, 1), ncity_of(W, 2), nu1, nu2, W->seat_agent[1] ? "agent:basic" : "human", W->seat_agent[2] ? "agent:basic" : "human", W->nciv, sizename[W->size], diffname[W->diff], mapname[W->mapk]); } }

/* ---------- lesson: the tutorial grade, DERIVED from the ledger rows (never stored) ---------- */
static int step_done(World *W, const char *check, const char *arg, int civ, int *found_at) {
    if (!strcmp(check, "started")) return g_n >= 1;
    int n = 0;
    for (int i = 0; i < g_n; i++) { char a[20], b[20]; const char *l = g_lines[i];
        if (!strcmp(check, "moved") && sscanf(l, "MOVE|%19[^|]|", a) == 1) { Unit *u = unit_id(W, a); if (!u) for (int k = 0; k < W->nu; k++) if (!strcmp(W->u[k].id, a)) u = &W->u[k]; if (u && u->civ == civ) n++; }
        else if (!strcmp(check, "found") && sscanf(l, "FOUND|%19[^|]|", a) == 1) { for (int k = 0; k < W->nu; k++) if (!strcmp(W->u[k].id, a) && W->u[k].civ == civ) n++; }
        else if (!strcmp(check, "build") && sscanf(l, "BUILD|%19[^|]|%19s", a, b) == 2) { City *c = city_id(W, a); if (c && c->civ == civ && !strcmp(b, arg)) n++; }
        else if (!strcmp(check, "turn")) { if (!strncmp(l, "FOUND|", 6) && *found_at < 0 && sscanf(l, "FOUND|%19[^|]|", a) == 1) { for (int k = 0; k < W->nu; k++) if (!strcmp(W->u[k].id, a) && W->u[k].civ == civ) *found_at = i; } if (!strncmp(l, "TURN|", 5) && *found_at >= 0 && i > *found_at) n++; } }
    return n >= (isdigit((unsigned char)arg[0]) ? atoi(arg) : 1); }
static int cmd_lesson(World *W, const char *file, int civ) {
    FILE *f = fopen(file, "r"); char ln[LINE * 2]; if (!f) return 5;
    struct { char id[24], label[64], sentence[160], check[16], arg[24]; } st[16]; int ns = 0, lmax = 20, smax = 60; char title[80] = "";
    while (fgets(ln, sizeof ln, f) && ns < 16) { ln[strcspn(ln, "\r\n")] = 0; char *x[6]; int nf = 0; char *s = ln;
        while (nf < 6) { while (*s == ' ') s++; x[nf++] = s; char *b = strstr(s, " | "); if (!b) break; *b = 0; s = b + 3; }
        for (int i = 0; i < nf; i++) { char *e = x[i] + strlen(x[i]); while (e > x[i] && e[-1] == ' ') *--e = 0; }
        if (nf >= 3 && !strcmp(x[0], "RULE")) { if (!strcmp(x[1], "label_max")) lmax = atoi(x[2]); if (!strcmp(x[1], "sentence_max")) smax = atoi(x[2]); }
        else if (nf >= 3 && !strcmp(x[0], "LESSON")) snprintf(title, sizeof title, "%s", x[2]);
        else if (nf >= 6 && !strcmp(x[0], "STEP")) { snprintf(st[ns].id, 24, "%s", x[1]); snprintf(st[ns].label, 64, "%s", x[2]); snprintf(st[ns].sentence, 160, "%s", x[3]); snprintf(st[ns].check, 16, "%s", x[4]); snprintf(st[ns].arg, 24, "%s", x[5]); ns++; } }
    fclose(f); if (!ns) return 5;
    for (int i = 0; i < ns; i++) if ((int)strlen(st[i].label) > lmax || (int)strlen(st[i].sentence) > smax) { printf("too long: step %s\n", st[i].id); return 4; }
    int found_at = -1, cur = 0; while (cur < ns && step_done(W, st[cur].check, st[cur].arg, civ, &found_at)) { cur++; found_at = -1; }
    printf("title=%s\n", title);
    if (cur >= ns) { printf("step=%d/%d\nlabel=lesson done!\ngoal=Lesson complete. Well done.\ndone=1\n", ns, ns); return 0; }
    printf("step=%d/%d\nlabel=%s\ngoal=%s\ndone=0\n", cur + 1, ns, st[cur].label, st[cur].sentence); return 0; }

/* ---------- the projection: ONE desk read by the 2D and the 3D board ---------- */
/* ---------- the art: every tile is DRAWN by this op from rules and hash-free patterns (a pure function of the civ colours), 16 x 16 px, SNES-Civ-like: textured terrain, and the pieces drawn ON the terrain tile (settler, warrior, city castle in the owner's colour).
 * The flat 2D view blits cells.txt + cells.rgba, the 3D view textures the floor with the same atlas: one picture for both. Atlas: 0 fog, 1..5 terrain (water grass forest hills mountain), 6 + ((civ-1)*3 + kind) * 5 + terrain = piece on terrain (kind 0 settler 1 warrior 2 city). */
/* fog: eight smoke tiles as the tearit-map board draws them (tearit_map_op.c slots 14..21: a cloud texture, one of eight chosen per cell by (x*3+y*5)&7 so the fog is not one stamped square). The sine tables are the same values precomputed (no libm). */
static const double FOG_SU[16] = {0.000000000000, 8.419054176823, 15.556377756908, 20.325372908804, 21.999999999852, 20.325311058979, 15.556263473376, 8.418904858296, -0.000161621025, -8.419203494896, -15.556492039601, -20.325434757533, -21.999999998664, -20.325249208056, -15.556149189004, -8.418755539315};
static const double FOG_SV[16] = {0.000000000000, 11.313729277752, 15.999999999892, 11.313646162455, -0.000117542563, -11.313812392437, -15.999999999029, -11.313563046549, 0.000235085127, 11.313895506512, 15.999999997302, 11.313479930031, -0.000352627690, -11.313978619977, -15.999999994711, -11.313396812903};
#define NFOG 8
#define NTILES 74      /* 0 black, 1..5 terrain, 6..65 pieces on terrain, 66..73 = fog smoke: the flat view paints tile 0 as the sea colour (it means "no tile there"), so unseen cells use their own opaque tiles */
static const char *SPR[3][16] = {
  { "................", ".......oo.......", "......owwo......", "......owwo......", ".......oo.......", ".....ooXXoo.....", "....oXXXXXXo....", "....oXXXXXXoXo..", "....oXXXXXXoXXo.", ".....oXXXXo.oo..", ".....oXooXo.....", ".....oXo.oXo....", ".....oXo.oXo....", ".....ooo.ooo....", "................", "................" },
  { ".............o..", ".............o..", ".......oo....o..", "......ooooo..o..", "......owwwo..o..", ".......oo....o..", "....ooXXXXoo.o..", "...oXXXXXXXXoo..", "...oXXoXXXXoXo..", "...oXXoXXXXoXo..", "...ooXoXXXXoo...", ".....oXooXo.....", ".....oXo.oXo....", ".....oXo.oXo....", ".....ooo.ooo....", "................" },
  { "................", ".o.o..oooo..o.o.", ".oXoooXXXXoooXo.", ".oXXXXXXXXXXXXo.", ".oXwXXXXXXXXwXo.", ".oXXXXXXXXXXXXo.", ".oXXXXXXXXXXXXo.", ".oXXXXXooXXXXXo.", ".oXXXXoooowXXXo.", ".oXXXXooooXXXXo.", ".oXXXXooooXXXXo.", ".oooooooooooooo.", "................", "................", "................", "................" } };
static void terr_px(int k, int x, int y, int *r, int *g, int *b) {
    static const int BASE[5][3] = { {40,90,200}, {96,176,72}, {40,140,60}, {160,136,84}, {172,172,178} };
    int R = BASE[k][0], G = BASE[k][1], B = BASE[k][2], h = (x * 7 + y * 13 + x * y) % 9;
    if (k == 0) { if ((x * 3 + y * 5) % 11 == 0 || ((x + 8) * 3 + (y + 3) * 5) % 13 == 0) { R += 40; G += 50; B += 30; } }
    else if (k == 1) { if (h == 0) { R -= 26; G -= 22; B -= 20; } else if (h == 4 && (x + y) % 3 == 0) { R += 18; G += 14; B += 6; } }
    else if (k == 2) { int tx = x % 8, ty = y % 8; if (ty < 6 && abs(2 * tx - 7) <= ty + 1 && ty >= 1) { R = 18; G = 96; B = 44; if (ty == 1 || (tx == 3 && ty % 2)) { R += 22; G += 40; B += 16; } } else if (ty >= 6 && (tx == 3 || tx == 4)) { R = 96; G = 66; B = 36; } }
    else if (k == 3) { int tx = (x + 4) % 8, ty = y % 8; double dx = (tx - 3.5) / 3.5, dy = (ty - 5.5) / 3.0; if (dx * dx + dy * dy < 1.0 && ty <= 5) { if (tx < 4 && ty < 4) { R += 36; G += 30; B += 20; } } else if ((x + 2 * y) % 5 == 0) { R -= 24; G -= 20; B -= 14; } }
    else { int in = 0, cap = 0; for (int p = 0; p < 2; p++) { int cx = p ? 11 : 4, top = p ? 6 : 2; if (y >= top && abs(x - cx) * 10 <= (y - top) * 7 + 3) { in = 1; if (y < top + 3) cap = 1; } } if (in) { if (cap) { R = 240; G = 240; B = 246; } else { R = 112; G = 112; B = 124; } } else if (h == 2) { R -= 18; G -= 18; B -= 18; } }
    *r = R < 0 ? 0 : R > 255 ? 255 : R; *g = G < 0 ? 0 : G > 255 ? 255 : G; *b = B < 0 ? 0 : B > 255 ? 255 : B; }
static void paint_tile(unsigned char *o, int k, int kind, const unsigned char col[3]) {      /* kind -1 = bare terrain */
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) { int r, g, b; terr_px(k, x, y, &r, &g, &b);
        if (x == 0 || y == 0) { r = r * 88 / 100; g = g * 88 / 100; b = b * 88 / 100; }      /* a faint grid line, like the reference's tile edge */
        if (kind >= 0) { char ch = SPR[kind][y][x]; int dk = kind == 1 ? 78 : 100;
            if (ch == 'X') { r = col[0] * dk / 100; g = col[1] * dk / 100; b = col[2] * dk / 100; } else if (ch == 'o') { r = 18; g = 18; b = 30; } else if (ch == 'w') { r = 250; g = 232; b = 200; } }
        size_t i = ((size_t)y * 16 + (size_t)x) * 4; o[i] = (unsigned char)r; o[i + 1] = (unsigned char)g; o[i + 2] = (unsigned char)b; o[i + 3] = 255; } }
static int piece_tile(int slot, int kind, int k) { return 6 + ((slot - 1) * 3 + kind) * 5 + k; }
/* atlas tiles: 0 fog, 1 water, 2 grass, 3 forest, 4 hills, 5 mountain, 6 city civ1, 7 city civ2 (flat colours, a stopgap: placeholder art) */
static const unsigned char TILE[10][3] = { {0,0,0}, {40,90,200}, {90,170,70}, {40,150,60}, {150,130,80}, {170,170,175}, {80,140,255}, {255,90,80}, {250,220,60}, {200,90,230} };
/* unit colours: civ 1..4, [kind 0 settler, 1 warrior] */
static int write_file(const char *path, const char *data, size_t n) {
    char tmp[PATH_MAX + 8]; snprintf(tmp, sizeof tmp, "%s.tmp", path); FILE *f = fopen(tmp, "w"); if (!f) return 5;
    int ok = fwrite(data, 1, n, f) == n; fclose(f); if (!ok || rename(tmp, path)) return 5; return 0; }
static int cmd_project(World *W, int civ, const char *dir, const char *sel) {
    static char cells[MAXT * 8 + 256], mapt[MAXT + 128], ev[MAXT * 80], atl[16 * 16 * NTILES * 4]; size_t nc = 0, nm = 0, ne = 0; char p[PATH_MAX + 32];
    mkdir(dir, 0755);
    nc += (size_t)snprintf(cells + nc, sizeof cells - nc, "width=%d\nheight=%d\ntile_px=16\natlas_cols=1\natlas_tiles=%d\ncells\n", W->w, W->h, NTILES);
    for (int y = 0; y < W->h; y++) { for (int x = 0; x < W->w; x++) { int t, g; City *c = city_at(W, x, y);
            if (!vis(W, civ, x, y)) { t = NTILES - NFOG + ((x * 3 + y * 5) & 7); g = '#'; } else if (c) { t = piece_tile(c->civ, 2, W->ter[y * W->w + x]); g = "ABCD"[c->civ - 1]; } else { int k = W->ter[y * W->w + x]; Unit *pu = unit_at(W, x, y); t = pu ? piece_tile(pu->civ, pu->kind ? 1 : 0, k) : k + 1; g = tglyph[k]; }
            nc += (size_t)snprintf(cells + nc, sizeof cells - nc, "%s%d,0", x ? " " : "", t); mapt[nm++] = (char)g; }
        cells[nc++] = '\n'; mapt[nm++] = '\n'; }
    for (int i = 0; i < W->nu; i++) { Unit *u = &W->u[i]; if (!u->alive || !vis(W, civ, u->x, u->y)) continue;
        int cr = rule_civ(W->civid[u->civ], "r"), cg = rule_civ(W->civid[u->civ], "g"), cb = rule_civ(W->civid[u->civ], "b"), lt = u->kind ? 0 : 90;      /* the piece wears its civ colour: the warrior as is, the settler lighter */
        int r = cr + (255 - cr) * lt / 255, g = cg + (255 - cg) * lt / 255, b = cb + (255 - cb) * lt / 255;
        if (sel && !strcmp(u->id, sel)) ne += (size_t)snprintf(ev + ne, sizeof ev - ne, "%d %d %d %d %d rig:civ 0 2 0\n", u->x, u->y, r, g, b);      /* the selected unit is the TOKEN the player possesses (the engine forwards the game keys only while a rig: token is possessed) */
        else if (u->kind == 0) ne += (size_t)snprintf(ev + ne, sizeof ev - ne, "%d %d %d %d %d item:settler 0 0 0\n", u->x, u->y, r, g, b);      /* a settler hovers as a small cube */
        else ne += (size_t)snprintf(ev + ne, sizeof ev - ne, "%d %d %d %d %d block 0 2 1\n", u->x, u->y, r, g, b); }      /* a warrior stands as a pillar */
    unsigned char tile[10][3]; memcpy(tile, TILE, sizeof tile);
    for (int s = 1; s <= 4 && s <= W->nciv; s++) { tile[5 + s][0] = (unsigned char)rule_civ(W->civid[s], "r"); tile[5 + s][1] = (unsigned char)rule_civ(W->civid[s], "g"); tile[5 + s][2] = (unsigned char)rule_civ(W->civid[s], "b"); }      /* a city tile is its owner civ colour */
    memset(atl, 0, sizeof atl); for (int i = 0; i < 256; i++) atl[i * 4 + 3] = (char)255;      /* tile 0: unseen = black */
    for (int f = 0; f < NFOG; f++) for (int i = 0; i < 256; i++) { char *p = atl + (NTILES - NFOG + f) * 1024 + i * 4; int px = i % 16, py = i / 16, u = (px + f * 3) & 15, v = (py + f * 5) & 15;      /* the smoke tile as tearit_map_op.c draws it: a sine ripple plus two wisps, grey-blue, opaque so the flat view does not paint sea */
        int n = (int)(FOG_SU[u] + FOG_SV[v]), d2 = (u - 7) * (u - 7) + (v - 4) * (v - 4), wisp = d2 < 10 ? 55 : d2 < 26 ? 28 : 0, d3 = (u - 12) * (u - 12) + (v - 11) * (v - 11), base;
        wisp += d3 < 8 ? 36 : 0; base = 176 + n + wisp; if (base < 150) base = 150; if (base > 242) base = 242;
        p[0] = (char)base; p[1] = (char)(base + 2 > 255 ? 255 : base + 2); p[2] = (char)(base + 12 > 255 ? 255 : base + 12); p[3] = (char)255; }
    for (int k = 0; k < 5; k++) paint_tile((unsigned char *)atl + (size_t)(k + 1) * 1024, k, -1, tile[0]);
    for (int s = 1; s <= 4; s++) { unsigned char col[3] = { tile[5 + s][0], tile[5 + s][1], tile[5 + s][2] }; for (int kind = 0; kind < 3; kind++) for (int k = 0; k < 5; k++) paint_tile((unsigned char *)atl + (size_t)piece_tile(s, kind, k) * 1024, k, kind, col); }
    for (int i = 0; i < W->nc; i++) { City *c = &W->c[i]; if (!vis(W, civ, c->x, c->y)) continue;      /* a city is a tower in 3D: a brown trunk with a flag block of the owner's colour */
        int cr = rule_civ(W->civid[c->civ], "r"), cg = rule_civ(W->civid[c->civ], "g"), cb = rule_civ(W->civid[c->civ], "b");
        ne += (size_t)snprintf(ev + ne, sizeof ev - ne, "%d %d %d %d %d tree:2:0:1 0 0 0\n", c->x, c->y, cr, cg, cb); }
    static const char *ext = "EXTRUDE | ~ | 1\nEXTRUDE | . | 1\nEXTRUDE | T | 1\nEXTRUDE | ^ | 3\nEXTRUDE | M | 5\nEXTRUDE | A | 2\nEXTRUDE | B | 2\nEXTRUDE | C | 2\nEXTRUDE | D | 2\nEXTRUDE | # | 1\n";
    int rc = 0;
    snprintf(p, sizeof p, "%s/cells.txt", dir); rc |= write_file(p, cells, nc);
    snprintf(p, sizeof p, "%s/map.txt", dir); rc |= write_file(p, mapt, nm);
    snprintf(p, sizeof p, "%s/events.txt", dir); rc |= write_file(p, ev, ne);
    snprintf(p, sizeof p, "%s/extrusion.pdl", dir); rc |= write_file(p, ext, strlen(ext));
    snprintf(p, sizeof p, "%s/cells.rgba", dir); rc |= write_file(p, atl, sizeof atl);
    {   /* the FLAT view (bv_render_2d) draws this desk's map.txt in these colours when ascii_legend.txt exists: glyph|height|r|g|b|asset|name|char, the SAME colours as the atlas tiles above (one palette, one derivation) */
        char lg[2400]; size_t nl = 0; static const char *gname[] = { "water", "grass", "forest", "hills", "mountain" };
        for (int k = 0; k < 5; k++) nl += (size_t)snprintf(lg + nl, sizeof lg - nl, "%c|%d|%d|%d|%d|-|%s|%c\n", tglyph[k], k == 3 ? 3 : k == 4 ? 5 : 1, tile[k + 1][0], tile[k + 1][1], tile[k + 1][2], gname[k], tglyph[k]);
        for (int s = 1; s <= 4; s++) nl += (size_t)snprintf(lg + nl, sizeof lg - nl, "%c|2|%d|%d|%d|-|city|%c\n", "ABCD"[s - 1], tile[5 + s][0], tile[5 + s][1], tile[5 + s][2], "ABCD"[s - 1]);
        nl += (size_t)snprintf(lg + nl, sizeof lg - nl, "#|1|0|0|0|-|unseen|#\n");
        snprintf(p, sizeof p, "%s/ascii_legend.txt", dir); rc |= write_file(p, lg, nl); }
    /* the engine reloads when cells.marker GROWS (house marker rule): append one byte, restart at 4096 */
    snprintf(p, sizeof p, "%s/cells.marker", dir); struct stat st; int restart = stat(p, &st) == 0 && st.st_size >= 4096;
    FILE *m = fopen(p, restart ? "w" : "a"); if (m) { fputc('1', m); fclose(m); } else rc |= 5;
    return rc ? 5 : 0; }

/* ---------- setup: the choices before the NEW row. The draft file is a PREFERENCE (a cursor, changes no outcome); `start` commits it as ONE ledger row (NEW carries size, difficulty, rivals, map, seed, grid hash) ---------- */
static const char *optname[] = { "Size", "Map", "Difficulty", "Rivals", "Civ", "Seed" };
#define NOPT 6
typedef struct { Setup s; int opt; } Draft;
static void draft_default(Draft *d) { d->s.seed = (unsigned)rule("default_seed"); d->s.size = rule("default_size"); d->s.diff = rule("default_diff"); d->s.rivals = rule("default_rivals"); d->s.mapk = rule("default_map"); d->s.pick = rule("default_civ"); d->opt = 0; }
static void draft_load(const char *path, Draft *d) {
    char ln[LINE]; unsigned long v; draft_default(d); FILE *f = fopen(path, "r"); if (!f) return;
    while (fgets(ln, sizeof ln, f)) { char k[24]; if (sscanf(ln, "%23[^=]=%lu", k, &v) == 2) {
        if (!strcmp(k, "size") && v < NSIZE) d->s.size = (int)v; else if (!strcmp(k, "diff") && v <= 2) d->s.diff = (int)v;
        else if (!strcmp(k, "rivals") && v >= 1 && v <= 3) d->s.rivals = (int)v; else if (!strcmp(k, "map") && v < NMAP) d->s.mapk = (int)v;
        else if (!strcmp(k, "seed") && v <= (unsigned long)rule("seed_max")) d->s.seed = (unsigned)v; else if (!strcmp(k, "pick") && v < (unsigned long)rule("civ_count")) d->s.pick = (int)v; else if (!strcmp(k, "opt") && v < NOPT) d->opt = (int)v; } }
    fclose(f); }
static int draft_save(const char *path, const Draft *d) {
    char b[160]; int n = snprintf(b, sizeof b, "size=%d\ndiff=%d\nrivals=%d\nmap=%d\nseed=%u\npick=%d\nopt=%d\n", d->s.size, d->s.diff, d->s.rivals, d->s.mapk, d->s.seed, d->s.pick, d->opt);
    return write_file(path, b, (size_t)n); }
static void draft_value(const Draft *d, int opt, char *o, size_t n) {
    switch (opt) {
    case 0: snprintf(o, n, "%s %dx%d", sizename[d->s.size], rule_size(d->s.size, "w"), rule_size(d->s.size, "h")); break;
    case 1: snprintf(o, n, "%s", mapname[d->s.mapk]); break;
    case 2: snprintf(o, n, "%s", diffname[d->s.diff]); break;
    case 3: snprintf(o, n, "%d", d->s.rivals); break;
    case 4: civ_word(d->s.pick, "name", o, n); break;
    default: snprintf(o, n, "%u", d->s.seed); } }
static void draft_show(const Draft *d) {
    char v[64], t[160]; draft_value(d, d->opt, v, sizeof v);
    { char cn[48]; civ_word(d->s.pick, "name", cn, sizeof cn); printf("nick_line=Setup: you are %s\nstat_line=%s: %s\n", cn, optname[d->opt], v); }
    char a[48], b[48]; draft_value(d, 0, a, sizeof a); draft_value(d, 1, b, sizeof b); printf("stat_line2=%s, %s\n", a, b);
    text_for("setup_next", t, sizeof t); printf("next=%s\n", t);
    for (int i = 0; i < NOPT; i++) { draft_value(d, i, v, sizeof v); printf("option%d=%s%s: %s\n", i + 1, i == d->opt ? "> " : "  ", optname[i], v); }
    for (int k = 0; k < rule("civ_count"); k++) { char nm[48], ld[48], co[24]; civ_word(k, "name", nm, sizeof nm); civ_word(k, "leader", ld, sizeof ld); civ_word(k, "colour", co, sizeof co);
        printf("party_%d_label=%s%s\nparty_%d_id=civ_%d\nparty_%d_cls=%s\ncivline%d=%s%s: %s, %s\n", k, k == d->s.pick ? "> " : "", nm, k, k + 1, k, k == d->s.pick ? "active" : "idle", k + 1, k == d->s.pick ? "> " : "  ", nm, ld, co); }
    printf("n_party=%d\n", rule("civ_count"));
    printf("opt=%d\n", d->opt); }
static int draft_act(Draft *d, const char *act, const char *arg) {
    int smax = rule("seed_max");
    if (!strcmp(act, "show")) return 0;
    if (!strcmp(act, "reset")) { draft_default(d); return 0; }
    if (!strcmp(act, "next")) { d->opt = (d->opt + 1) % NOPT; return 0; }
    if (!strcmp(act, "prev")) { d->opt = (d->opt + NOPT - 1) % NOPT; return 0; }
    if (!strcmp(act, "inc") || !strcmp(act, "dec")) { int up = act[0] == 'i';
        switch (d->opt) {
        case 0: d->s.size = (d->s.size + (up ? 1 : NSIZE - 1)) % NSIZE; break;
        case 1: d->s.mapk = (d->s.mapk + (up ? 1 : NMAP - 1)) % NMAP; break;
        case 2: d->s.diff = (d->s.diff + (up ? 1 : 2)) % 3; break;
        case 4: d->s.pick = (d->s.pick + (up ? 1 : rule("civ_count") - 1)) % rule("civ_count"); break;
        case 3: d->s.rivals = d->s.rivals + (up ? 1 : -1); if (d->s.rivals > 3) d->s.rivals = 1; if (d->s.rivals < 1) d->s.rivals = 3; break;
        default: if (up) d->s.seed = d->s.seed >= (unsigned)smax ? 0 : d->s.seed + 1; else d->s.seed = d->s.seed ? d->s.seed - 1 : (unsigned)smax; }
        return 0; }
    if (!strcmp(act, "digit")) { if (d->opt != 5 || !arg || arg[0] < '0' || arg[0] > '9' || arg[1]) return refuse("digits type the seed: pick the Seed option first");
        unsigned long v = (unsigned long)d->s.seed * 10 + (unsigned long)(arg[0] - '0'); if (v > (unsigned long)smax) return refuse("that seed is too long"); d->s.seed = (unsigned)v; return 0; }
    if (!strcmp(act, "back")) { d->s.seed /= 10; return 0; }
    if (!strcmp(act, "random")) { if (!arg || !*arg) return refuse("random needs a number"); d->s.seed = (unsigned)(strtoul(arg, NULL, 10) % ((unsigned long)smax + 1)); return 0; }
    return refuse("unknown setup action"); }

/* ---------- audit: every file in the state folder must be declared in state.pdl (FILE | name | ...) ---------- */
static int cmd_audit(const char *dir, const char *statepdl) {
    char names[64][64], ln[LINE], k[64]; int nn = 0, bad_n = 0; FILE *f = fopen(statepdl, "r"); if (!f) return 5;
    while (fgets(ln, sizeof ln, f)) if (sscanf(ln, "FILE | %63s", k) == 1 && nn < 64) snprintf(names[nn++], 64, "%s", k);
    fclose(f);
    DIR *d = opendir(dir); struct dirent *e; if (!d) return 5;
    while ((e = readdir(d))) { if (e->d_name[0] == '.') continue; int ok = 0; for (int i = 0; i < nn; i++) if (!strcmp(names[i], e->d_name)) ok = 1;
        if (!ok) { printf("undeclared: %s\n", e->d_name); bad_n++; } }
    closedir(d); printf("audit: %d undeclared\n", bad_n); return bad_n ? 4 : 0; }

/* ---------- main ---------- */
static int load_world(const char *ledger, World *W) { int rc = read_ledger(ledger); if (rc) return rc; return replay(W); }
int main(int argc, char **argv) {
    static World W; static Rows R; R.n = 0;
    if (argc < 3) { fprintf(stderr, "usage: civ_op <ledger> <verb> [args] (new move found build endturn seat | status units cities map fog legal ui nextunit verify project audit)\n"); return 2; }
    const char *ledger = argv[1], *verb = argv[2];
    if (load_rules(argv[0])) { fprintf(stderr, "civ_op: no rules.pdl\n"); return 5; }
    if (load_tech()) { fprintf(stderr, "civ_op: tech.pdl is not a sound table (a prerequisite that is no advance, a duplicate or a cycle)\n"); return 5; }
    if (!strcmp(verb, "audit")) { if (argc < 5) return 2; return cmd_audit(argv[3], argv[4]); }
    if (!strcmp(verb, "world")) { if (argc < 4) { return 2; }       /* world <seed> [size] [map]: the terrain a setup would give, no ledger */
        Setup S = { (unsigned)strtoul(argv[3], NULL, 10), argc > 4 ? name_idx(sizename, NSIZE, argv[4]) : rule("default_size"), 1, 1, argc > 5 ? map_idx(argv[5]) : 0, 0 };
        if (S.size < 0 || S.mapk < 0) return 2;
        memset(&W, 0, sizeof W); W.seed = S.seed; W.size = S.size; W.mapk = S.mapk; W.wrap = is_earth(S.mapk) ? rule("map_wrap_x") : S.mapk == 3; W.w = rule_size(S.size, "w"); W.h = rule_size(S.size, "h"); int land = is_earth(S.mapk) ? gen_earth(&W) : gen_terrain(&W);
        if (land < 0) { printf("refused: the ETOPO5 earth data is missing\n"); return 5; }
        for (int y = 0; y < W.h; y++) { for (int x = 0; x < W.w; x++) { putchar(tglyph[W.ter[y * W.w + x]]); } putchar(10); }
        printf("land=%d of %d\n", land, W.w * W.h); return 0; }
    if (!strcmp(verb, "earthprobe")) { if (argc < 5) return 2;      /* earthprobe <lat x10> <lon x10>: the raw ETOPO5 elevation of a point and its class */
        if (load_etopo()) { printf("refused: the ETOPO5 earth data is missing\n"); return 5; }
        int e = elev10(atoi(argv[3]), atoi(argv[4])); int k = e < rule("earth_sea") ? WATER : e >= rule("earth_mount") ? MOUNT : e >= rule("earth_hill") ? HILLS : GRASS;
        printf("elev=%d class=%s\n", e, k == WATER ? "water" : k == MOUNT ? "mountain" : k == HILLS ? "hills" : "land"); return 0; }
    if (!strcmp(verb, "earthtile")) { if (argc < 6) return 2;      /* earthtile <size> <lat> <lon>: the tile of the earth world of that preset that holds a coordinate, its class and the grid hash */
        int sz = name_idx(sizename, NSIZE, argv[3]); if (sz < 0) return 2; memset(&W, 0, sizeof W); W.size = sz; W.mapk = argc > 6 ? map_idx(argv[6]) : 1; if (!is_earth(W.mapk)) return 2; W.wrap = rule("map_wrap_x"); W.w = rule_size(sz, "w"); W.h = rule_size(sz, "h");
        if (gen_earth(&W) < 0) { printf("refused: the ETOPO5 earth data is missing\n"); return 5; }
        int lat = atoi(argv[4]), lon = atoi(argv[5]), top = prof_lat(W.mapk, 1), bot = prof_lat(W.mapk, 0), x = (lon + 180) * W.w / 360, y = (top - lat) * W.h / (top - bot);
        printf("tile=%d,%d water=%d class=%s hash=%016llx\n", x, y, W.ter[y * W.w + x] == WATER, tname[W.ter[y * W.w + x]], (unsigned long long)grid_hash(&W)); return 0; }
    if (!strcmp(verb, "setup")) { if (argc < 5) return 2; Draft d; draft_load(argv[3], &d); int rc0 = draft_act(&d, argv[4], argc > 5 ? argv[5] : NULL);
        if (rc0) { printf("refused: %s\n", msg); return rc0; }
        if (strcmp(argv[4], "show") && draft_save(argv[3], &d)) return 5;
        draft_show(&d); return 0; }
    if (!strcmp(verb, "preview")) { if (argc < 5) return 2; Draft d; draft_load(argv[3], &d); int rc0 = do_new(&W, &d.s, &R);
        if (rc0) { printf("refused: %s\n", msg); return rc0; } return cmd_project(&W, 0, argv[4], "u1"); }
    if (!strcmp(verb, "new") || !strcmp(verb, "start")) {
        Setup S; if (!strcmp(verb, "start")) { if (argc < 4) return 2; Draft d; draft_load(argv[3], &d); S = d.s; }
        else { if (argc < 4) return 2; S.seed = (unsigned)strtoul(argv[3], NULL, 10); S.size = argc > 4 ? name_idx(sizename, NSIZE, argv[4]) : rule("default_size"); S.diff = argc > 5 ? name_idx(diffname, 3, argv[5]) : rule("default_diff");
            S.rivals = argc > 6 ? atoi(argv[6]) : rule("default_rivals"); S.mapk = argc > 7 ? map_idx(argv[7]) : rule("default_map"); S.pick = argc > 8 ? civ_index(argv[8]) : rule("default_civ"); }
        struct stat st; if (stat(ledger, &st) == 0 && st.st_size > 0) { printf("refused: a ledger already exists\n"); return 4; }
        int rc = do_new(&W, &S, &R); if (rc) { printf("refused: %s\n", msg); return rc; }
        if (append_rows(ledger, &R)) { return 5; }
        printf("ok: new game seed %u, %s, %s, %d rival(s), %s map, %d rows\n", S.seed, sizename[S.size], diffname[S.diff], S.rivals, mapname[S.mapk], R.n); return 0; }
    if (!strcmp(verb, "lesson")) { struct stat st; if (argc >= 4 && (stat(ledger, &st) != 0 || st.st_size == 0)) { memset(&W, 0, sizeof W); g_n = 0; return cmd_lesson(&W, argv[3], argc > 4 ? civ_of(argv[4]) : 1); } }
    if (!strcmp(verb, "odds")) { if (argc < 10) return 2;      /* odds <att nominal> <att vet 0|1> <def nominal> <def vet> <fortified 0|1> <grass|forest|hills|mountain> <walls 0|1>: the strengths and the EXACT count of winning roll pairs over 0..a-1 x 0..d-1 (the SAME roll_wins the battle uses) */
        int an = atoi(argv[3]), av = atoi(argv[4]), dn = atoi(argv[5]), dv = atoi(argv[6]), df = atoi(argv[7]), wl = atoi(argv[9]);
        int tk = !strcmp(argv[8], "forest") ? FOREST : !strcmp(argv[8], "hills") ? HILLS : !strcmp(argv[8], "mountain") ? MOUNT : GRASS;
        if (wl && an >= rule("wall_ignore_att")) wl = 0;
        int a = att_strength(an, av), d = def_strength(dn, dv, df, terr_mult(tk), wl); long w = wins_count(a, d);
        printf("a=%d d=%d wins=%ld total=%ld defender=%ld pm=%d\n", a, d, w, (long)a * d, (long)a * d - w, win_pm(a, d)); return 0; }
    int rc = load_world(ledger, &W); if (rc) { printf("ledger refused\n"); free_lines(); return rc; }
    if (!strcmp(verb, "verify")) { printf("ok: %d rows replay\n", g_n); return 0; }
    if (!strcmp(verb, "status")) { cmd_status(&W); return 0; }
    if (!strcmp(verb, "victory")) { if (W.victory) printf("winner=civ%d kind=%s turn=%d\n", W.victory, W.vkind == 2 ? "space" : W.vkind ? "score" : "conquest", W.vturn); else printf("winner=none\n"); return 0; }
    if (W.victory && (!strcmp(verb, "move") || !strcmp(verb, "found") || !strcmp(verb, "build") || !strcmp(verb, "endturn") || !strcmp(verb, "seat") || !strcmp(verb, "attack") || !strcmp(verb, "fortify") || !strcmp(verb, "rates") || !strcmp(verb, "research")))
        { say_over(&W); printf("refused: %s\n", say); return 4; }          /* D169: after the conquest victory every mutating verb is refused in plain words and writes nothing */
    if (!strcmp(verb, "units")) { for (int i = 0; i < W.nu; i++) if (W.u[i].alive) printf("unit %s civ%d %s %d %d mp=%d vet=%d fort=%d\n", W.u[i].id, W.u[i].civ, kindname[W.u[i].kind], W.u[i].x, W.u[i].y, W.u[i].mp, W.u[i].vet, W.u[i].fort); return 0; }
    if (!strcmp(verb, "cities")) { for (int i = 0; i < W.nc; i++) printf("city %s civ%d %d %d size=%d build=%s stock=%d box=%d\n", W.c[i].id, W.c[i].civ, W.c[i].x, W.c[i].y, W.c[i].size, kindname[W.c[i].build], W.c[i].stock, W.c[i].box); return 0; }
    if (!strcmp(verb, "score")) { int civ = argc > 3 ? civ_of(argv[3]) : 1; if (!civ || civ > W.nciv) return 2;      /* score [civ]: the PC-MAN score as far as it is modelled */
        printf("score civ%d content=%d peace=%d total=%d happy=%d\n", civ, civ_content(&W, civ), W.peace, civ_score(&W, civ), civ_happy(&W, civ)); return 0; }
    if (!strcmp(verb, "space")) { int civ = argc > 3 ? civ_of(argv[3]) : 1; if (!civ || civ > W.nciv) return 2; printf("space civ%d apollo=%d structure=%d component=%d module=%d launched=%d arrives=%d\n", civ, W.apollo, W.parts[civ][0], W.parts[civ][1], W.parts[civ][2], W.launch[civ][0], W.launch[civ][0] ? W.launch[civ][0] + W.launch[civ][1] : 0); return 0; }
    if (!strcmp(verb, "gov")) { int civ = argc > 3 ? civ_of(argv[3]) : 1; if (!civ || civ > W.nciv) return 2; printf("gov civ%d %s anarchy_left=%d\n", civ, govname[W.gov[civ]], W.gov[civ] == 1 ? W.anarchy[civ] : 0); return 0; }
    if (!strcmp(verb, "happy")) { static int Yh[MAXC][3]; all_yields(&W, Yh); for (int i = 0; i < W.nc; i++) { int h[3]; city_hap(&W, Yh, i, h); printf("%s civ%d size=%d happy=%d content=%d unhappy=%d %s\n", W.c[i].id, W.c[i].civ, W.c[i].size, h[0], h[1], h[2], disorder(h) ? "DISORDER" : "ok"); } return 0; }
    if (!strcmp(verb, "terminal")) { int ty = rule_diff(W.diff, "term_year"), st = rule("year_step"); int tt = (ty - rule("year0") + st - 1) / st; printf("term_year=%d term_turn=%d turn=%d\n", ty, tt < 1 ? 1 : tt, W.turn); return 0; }
    if (!strcmp(verb, "tech")) { int civ = argc > 3 ? civ_of(argv[3]) : 1; if (!civ || civ > W.nciv) return 2;      /* tech [civ]: the advances known, the one being researched, the points and the cost of the next */
        printf("known=%d:", W.nknown[civ]); for (int t = 0; t < ntech; t++) if (W.known[civ][t]) printf(" %s", tech[t].id);
        printf("\nresearch=%s bulbs=%d cost=%d\n", W.research[civ] ? tech[W.research[civ] - 1].id : "none", W.bulbs[civ], tech_cost(&W, civ)); return 0; }
    if (!strcmp(verb, "worked")) { if (argc < 4) return 2; static int Y[MAXC][3]; all_yields(&W, Y); City *c = city_id(&W, argv[3]); if (!c) { printf("refused: no such city\n"); return 4; }       /* worked <city>: the centre, then the worked tiles in the order they were chosen */
        int ci = (int)(c - W.c); printf("city %s centre %d,%d", c->id, c->x, c->y); for (int k = 0; k < wkn[ci]; k++) printf(" tile %d,%d", wk[ci][k][0], wk[ci][k][1]); printf("\n"); return 0; }
    if (!strcmp(verb, "yield")) { static int Y[MAXC][3]; all_yields(&W, Y);       /* yield: one line per city (food resources trade, surplus, size, box and its size), then one line per civ (gold, science, rates) */
        for (int i = 0; i < W.nc; i++) printf("city %s civ%d food=%d res=%d trade=%d surplus=%d size=%d box=%d/%d\n", W.c[i].id, W.c[i].civ, Y[i][0], Y[i][1], Y[i][2], Y[i][0] - W.c[i].size * rule("food_per_citizen"), W.c[i].size, W.c[i].box, box_size(W.c[i].size));
        for (int civ = 1; civ <= W.nciv; civ++) printf("civ%d gold=%d science=%d lux=%d tax=%d sci=%d\n", civ, W.gold[civ], W.sci[civ], W.rlux[civ], W.rtax[civ], W.rsci[civ]);
        return 0; }
    if (!strcmp(verb, "map")) { cmd_map(&W, argc > 3 ? civ_of(argv[3]) : 0); return 0; }
    if (!strcmp(verb, "fog")) { int civ = argc > 3 ? civ_of(argv[3]) : 1, n = 0; for (int i = 0; i < W.w * W.h; i++) n += W.seen[civ][i]; printf("seen=%d of %d\n", n, W.w * W.h); return 0; }
    if (!strcmp(verb, "legal")) { int civ = argc > 3 ? civ_of(argv[3]) : 2; static Cand cs[MAXU * 9 + MAXC]; int n = candidates(&W, civ, cs, MAXU * 9 + MAXC);
        for (int i = 0; i < n; i++) { printf("%s %s score=%d\n", cs[i].verb == 0 ? "found" : cs[i].verb == 1 ? "build" : cs[i].verb == 3 ? "attack" : "move", cs[i].u ? cs[i].u->id : cs[i].c->id, cs[i].score); }
        return 0; }
    if (!strcmp(verb, "ui")) { cmd_ui(&W, argc > 3 ? civ_of(argv[3]) : 1, argc > 4 ? argv[4] : ""); return 0; }
    if (!strcmp(verb, "nextunit")) { int civ = argc > 3 ? civ_of(argv[3]) : 1, after = -1; if (argc > 4) for (int i = 0; i < W.nu; i++) if (!strcmp(W.u[i].id, argv[4])) after = i;
        for (int k = 1; k <= W.nu; k++) { Unit *u = &W.u[(after + k + W.nu) % W.nu]; if (u->alive && u->civ == civ && u->mp > 0) { printf("%s\n", u->id); return 0; } } printf("none\n"); return 4; }
    if (!strcmp(verb, "lesson")) { if (argc < 4) { return 2; } return cmd_lesson(&W, argv[3], argc > 4 ? civ_of(argv[4]) : 1); }
    if (!strcmp(verb, "project")) { if (argc < 5) return 2; return cmd_project(&W, civ_of(argv[3]), argv[4], argc > 5 ? argv[5] : ""); }
    if (!strcmp(verb, "move")) { if (argc < 5) return 2; Unit *u = unit_id(&W, argv[3]); int d = dir_of(argv[4]);
        if (!u) rc = refuse("no such unit"); else if (d < 0) rc = refuse("direction is n ne e se s sw w nw"); else rc = do_move(&W, u, d, &R); }
    else if (!strcmp(verb, "attack")) { if (argc < 5) return 2; Unit *u = unit_id(&W, argv[3]); int d = dir_of(argv[4]);
        if (!u) rc = refuse("no such unit"); else if (d < 0) rc = refuse("direction is n ne e se s sw w nw"); else { int nx = wnx(&W, u->x + DX[d]), ny = u->y + DY[d];
            if (!in_map(&W, nx, ny)) rc = refuse("off the map"); else if (!unit_at(&W, nx, ny) || unit_at(&W, nx, ny)->civ == u->civ) rc = refuse_t("ref_nothing"); else rc = do_attack(&W, u, nx, ny, &R); } }
    else if (!strcmp(verb, "research")) { if (argc < 5) return 2; int civ = civ_of(argv[3]); rc = !civ || civ > W.nciv ? refuse("no such civ in this game") : do_research(&W, civ, argv[4], &R); }
    else if (!strcmp(verb, "rates")) { if (argc < 7) return 2; int civ = civ_of(argv[3]); rc = !civ || civ > W.nciv ? refuse("no such civ in this game") : do_rates(&W, civ, atoi(argv[4]), atoi(argv[5]), atoi(argv[6]), &R); }
    else if (!strcmp(verb, "launch")) { if (argc < 4) return 2; int civ = civ_of(argv[3]); rc = !civ || civ > W.nciv ? refuse("no such civ in this game") : do_launch(&W, civ, &R); }
    else if (!strcmp(verb, "revolution")) { if (argc < 5) return 2; int civ = civ_of(argv[3]); rc = !civ || civ > W.nciv ? refuse("no such civ in this game") : do_revolution(&W, civ, argv[4], &R); }
    else if (!strcmp(verb, "fortify")) { if (argc < 4) return 2; Unit *u = unit_id(&W, argv[3]); rc = u ? do_fortify(&W, u, &R) : refuse("no such unit"); }
    else if (!strcmp(verb, "work")) { if (argc < 5) return 2; Unit *u = unit_id(&W, argv[3]); rc = u ? do_work(&W, u, argv[4], &R) : refuse("no such unit"); }
    else if (!strcmp(verb, "found")) { if (argc < 4) return 2; Unit *u = unit_id(&W, argv[3]); rc = u ? do_found(&W, u, &R) : refuse("no such unit"); }
    else if (!strcmp(verb, "build")) { if (argc < 5) return 2; City *c = city_id(&W, argv[3]); rc = c ? do_build(&W, c, kind_of(argv[4]), &R) : refuse("no such city"); }
    else if (!strcmp(verb, "endturn")) rc = do_endturn(&W, &R);
    else if (!strcmp(verb, "seat")) { if (argc < 5) return 2; int civ = civ_of(argv[3]);
        if (!civ || civ > W.nciv) rc = refuse("no such civ in this game"); else if (strcmp(argv[4], "human") && strcmp(argv[4], "agent:basic")) rc = refuse("who is human or agent:basic"); else rowf(&R, "SEAT|%s|%s", argv[3], argv[4]); }
    else { fprintf(stderr, "civ_op: unknown verb %s\n", verb); return 2; }
    if (rc) { printf("refused: %s\n", msg); return rc; }
    if (append_rows(ledger, &R)) return 5;
    printf("ok:");
    for (int i = 0; i < R.n; i++) { printf(" %s%s", R.r[i], i + 1 < R.n ? " ;" : ""); }
    printf("\n");
    if (say[0]) { printf("say=%s\n", say); }
    return 0; }
