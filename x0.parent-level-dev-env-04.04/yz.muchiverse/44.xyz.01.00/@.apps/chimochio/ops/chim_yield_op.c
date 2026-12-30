/*
 * chim_yield_op -- Chimochio farming / building / needs / pet-care
 * validator + derivation op (TSOTSSECRETS design extract section 3,
 * Territory: farm tended cheap, buildings need residents, upkeep
 * drains health/loyalty/hunger, pet care feed/clean/train XP/money;
 * section 1: KO/death, hunger/energy).
 *
 * Usage: chim_yield_op <rules.pdl> <ledger.pdl> <verb> [args]
 *   plant   <unit> <x> <y> <crop>
 *   tend    <unit> <x> <y>
 *   harvest <unit> <x> <y>
 *   build   <unit> <x> <y> <structure>   structure in {wall,ladder,well}
 *   eat     <unit> <item>
 *   drink   <unit>
 *   needs   <unit>
 *   pet     <unit> <petname> <care>      care in {feed,clean,train}
 *
 * VALIDATE ONLY: this op appends NOTHING to any file. On success the
 * CALLER appends the matching ledger row (forms below) through its
 * event page / driver, exactly as the skill/trade ops assume.
 *
 * Parsing/derivation reused from the installed ops (copied style):
 *   chim_move_op.c  trim/split_fields/parse_int/parse_pair, unit
 *                   derivation (SPAWN + last MOVE), tile legality:
 *                   enterable iff floor>0 AND wall==0 AND glyph != W,
 *                   refusal codes VOID/WALLSLOT/WALL.
 *   chim_skill_op.c parse_kv_int, dead = CAPTURE target (field 3),
 *                   current seat = last TURN, first-match RULE lookup,
 *                   malformed-row = stderr exit 2.
 *   chim_trade_op.c INCOME row form, TRADE leg syntax (item legs only
 *                   here), seat-points derivation simplified (below).
 *
 * TILE ROWS (board authority for this op -- choice, documented):
 * This op's usage has no <mapdir> argument, so the cells.txt/map.txt
 * legality tokens of chim_move_op cannot be read from disk here.
 * They are carried as explicit ledger rows instead, seeded by the
 * caller from the real board (a projection of mapdir, never game
 * state):
 *   TILE | <x>,<y> | floor=<n> | wall=<n> | glyph=<c>
 * (glyph field optional; last TILE row for a tile wins.) Tile check,
 * in chim_move_op's order: glyph=='W' -> WALL; wall>0 -> WALLSLOT;
 * floor==0 -> VOID. If the ledger contains TILE rows at all, a tile
 * with no TILE row is VOID (no floor exists there). If the ledger
 * contains NO TILE rows, tile legality is assumed pass (documented
 * v1 limitation: no board authority in this ledger).
 *
 * TURN COUNTING (choice, documented): turn_counter = number of TURN
 * rows replayed so far (first TURN row => 1), regardless of the TURN
 * row's own number field (parsed strictly, then ignored here).
 * plant records turn_counter at plant time in the FARM row's
 * plant_turn field; a crop is ready when
 *   turn_counter >= plant_turn + grow_turns
 * and NOTREADY reports turns_left = plant_turn+grow_turns-counter.
 *
 * NEEDS DERIVATION (per unit, replay in file order):
 *   at SPAWN: hunger=0, thirst=0.
 *   each TURN row of the unit's own seat: hunger++, thirst++.
 *   EAT row for the unit: hunger=0.   DRINK row: thirst=0.
 * `needs` is a read-only derivation (like chim_trade_op holdings):
 * it checks NOUNIT/DEAD only and does NOT require the unit's turn.
 * `drink` requires no item in v1 (no water item row exists; the
 * built well is territory flavour only -- documented limitation).
 *
 * INVENTORY (choice, documented): PER SEAT (not per unit).
 *   Derivation replay, per seat:
 *     HARVEST row:  +qty of <item> to the harvester's seat.
 *     TRADE row:    item legs move qty (give leg from->to, want leg
 *                   to->from), as in chim_trade_op.
 *     EAT row:      -1 of <item> from the eater's seat.
 *     PETCARE feed: -1 of item "food" from the carer's seat
 *                   (feed item name is the fixed literal "food").
 *   eat requires qty>=1 of the named item in the eater's seat
 *   inventory, else NOITEM. Pet feed likewise requires "food".
 *
 * POINTS (simplification, documented): derived pts of a seat = sum
 * of INCOME totals only (INCOME row total field, as chim_trade_op).
 * TRADE pts legs, trade fees and prior BUILD costs are NOT deducted
 * in v1. The build RULE's item= field is reported on the OK line for
 * the caller's event page; no item stock is required for build in v1.
 *
 * PROXIMITY (choice, documented): only `tend` has a range rule --
 * the tender's derived position must be on the tile or Manhattan
 * distance <=1 from it (else NORANGE, skill-op precedent). plant,
 * harvest and build have NO range limit in v1 (the task specifies
 * none); this is a deliberate, documented omission, not a bug.
 *
 * BUILD STACKING (choice, documented; per-tile BUILD rows):
 *   wall:   refused (BUILT) if ANY BUILD row exists at the tile.
 *   well:   refused (BUILT) if ANY BUILD row exists at the tile.
 *   ladder: refused (BUILT) if a ladder or a well is at the tile;
 *           ALLOWED on an empty tile or against a wall (the one
 *           documented stacking exception: ladder against wall).
 *
 * FARM LIFECYCLE: a FARM row activates its tile (replacing any older
 * inactive entry); a HARVEST row for the tile deactivates it, so the
 * tile may be replanted. plant on an active farm tile -> FARMED.
 * tend/harvest on a tile with no active farm -> NOFARM.
 *
 * PETS: registered by caller-appended fixture rows
 *   PET | <name> | <owner-seat> | <species>
 * pet verb: pet must be registered (else NOPET) and its owner seat
 * must equal the carer's seat (else NOTOWN). train prints the RULE
 * `RULE | pet_train_xp | <n>` value (nf=3, first row wins, as in
 * chim_skill_op mp_regen); a missing row for train -> NORULE.
 *
 * RULE ROWS (rules.pdl):
 *   RULE | crop | <name> | grow_turns=<n> | yield_item=<item> | yield_qty=<n>
 *   RULE | build | <structure> | cost_pts=<n> | item=<item>
 *   RULE | pet_train_xp | <n>
 * Malformed crop/build/pet_train_xp rows are exit 2 (skill precedent).
 * Other RULE kinds are ignored.
 *
 * LEDGER ROW FORMS THE CALLER APPENDS after an OK (this op reads all):
 *   FARM    | <unit> | <x>,<y> | <crop> | plant_turn | <n>
 *   TEND    | <unit> | <x>,<y>
 *   HARVEST | <unit> | <x>,<y> | <item> | <qty>
 *   BUILD   | <unit> | <x>,<y> | <structure> | cost | <n>
 *   EAT     | <unit> | <item>
 *   DRINK   | <unit>
 *   PET     | <name> | <seat> | <species>
 *   PETCARE | <unit> | <pet> | <care>
 * plus the existing SEAT/SPAWN/TURN/MOVE/CAPTURE/INCOME/TRADE rows
 * and the TILE rows above. Malformed rows of the kinds this op reads
 * are exit 2.
 *
 * CHECK ORDER (first failure wins; prints "REFUSE | <CODE>", exit 3;
 * common prefix NOUNIT -> DEAD -> NOTURN for every verb except needs):
 *   plant:   ... -> NORULE (no crop RULE) -> WALL -> WALLSLOT ->
 *            VOID -> FARMED
 *   tend:    ... -> NOFARM -> NORANGE
 *   harvest: ... -> NOFARM -> NORULE (farm crop) ->
 *            NOTREADY (prints "REFUSE | NOTREADY | turns_left=<n>")
 *   build:   ... -> NORULE (no build RULE for structure) -> WALL ->
 *            WALLSLOT -> VOID -> BUILT -> NOPTS (derived INCOME pts
 *            of the unit's seat < cost_pts)
 *   eat:     ... -> NOITEM
 *   drink:   ... (always OK once alive + in turn)
 *   needs:   NOUNIT -> DEAD only; prints "NEEDS | <unit> |
 *            hunger=<n> | thirst=<n>"
 *   pet:     ... -> NOPET -> NOTOWN -> feed: NOITEM |
 *            train: NORULE | clean: (nothing further)
 * NOUNIT and DEAD and NOTURN mean what they mean in chim_skill_op
 * (no SPAWN row; CAPTURE target; seat != last TURN seat).
 *
 * SUCCESS LINES (exit 0):
 *   OK | <unit> plants <crop> at <x>,<y> | plant_turn=<counter> |
 *      grow_turns=<n> | yield=<item>x<qty>
 *   OK | <unit> tends <crop> at <x>,<y>
 *   OK | <unit> harvests <item>x<qty> at <x>,<y>
 *   OK | <unit> builds <structure> at <x>,<y> | cost=<n> |
 *      item=<item> | pts=<derived INCOME pts of seat>
 *   OK | <unit> eats <item> | hunger=0
 *   OK | <unit> drinks | thirst=0
 *   OK | <unit> pets <pet> | care=feed | food_after=<n>
 *   OK | <unit> pets <pet> | care=clean
 *   OK | <unit> pets <pet> | care=train | xp=<n>
 * Usage errors (wrong arg count, bad coords, unknown verb, structure
 * outside {wall,ladder,well}, care outside {feed,clean,train}) and
 * file/malformed-row errors: message to stderr, exit 2.
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>

#define LINE_CAP 8192
#define NAME_CAP 64
#define SPEC_CAP 256
#define MAX_FIELDS 16
#define ITEM_CAP 64

typedef struct {
    char name[NAME_CAP];
    char seat[NAME_CAP];
    char sheet[NAME_CAP];
    int x, y;              /* derived current position */
    int has_spawn;
    int has_move;
    int dead;
    int hunger, thirst;    /* needs derivation (see header) */
} Unit;

typedef struct {
    char name[NAME_CAP];
    int grow_turns;
    char yield_item[ITEM_CAP];
    int yield_qty;
} Crop;

typedef struct {
    char structure[NAME_CAP];
    int cost_pts;
    char item[ITEM_CAP];
} BuildRule;

typedef struct {
    int x, y;
    char crop[NAME_CAP];
    int plant_turn;
    int active;
} Farm;

typedef struct {
    int x, y;
    char structure[NAME_CAP];
} BuildRec;

typedef struct {
    char name[NAME_CAP];
    char seat[NAME_CAP];   /* owner seat */
    char species[NAME_CAP];
} Pet;

typedef struct {
    int x, y;
    int floor_v, wall_v;
    char glyph;            /* 0 when the glyph field is absent */
} Tile;

typedef struct {
    char seat[NAME_CAP];
    char item[ITEM_CAP];
    long long qty;
} Inv;

typedef struct {
    char seat[NAME_CAP];
    long long pts;         /* INCOME totals only (see header) */
} SeatPts;

typedef struct {
    char kind[32];         /* "unit" | "item" | "pts" (trade replay) */
    char id[NAME_CAP];
    int qty;
} Leg;

static Unit *units = NULL;
static size_t nunits = 0, unitcap = 0;
static Crop *crops = NULL;
static size_t ncrops = 0, cropcap = 0;
static BuildRule *brules = NULL;
static size_t nbrules = 0, brulecap = 0;
static int pet_train_xp = 0, have_pet_train_xp = 0;
static Farm *farms = NULL;
static size_t nfarms = 0, farmcap = 0;
static BuildRec *builds = NULL;
static size_t nbuilds = 0, buildcap = 0;
static Pet *pets = NULL;
static size_t npets = 0, petcap = 0;
static Tile *tiles = NULL;
static size_t ntiles = 0, tilecap = 0;
static Inv *invs = NULL;
static size_t ninvs = 0, invcap = 0;
static SeatPts *seats = NULL;
static size_t nseats = 0, seatcap = 0;
static char current_seat[NAME_CAP] = "";
static int have_turn = 0;
static int turn_counter = 0;   /* count of TURN rows replayed */

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_yield_op: %s: %s\n", path, msg);
    exit(2);
}

static void *xrealloc(void *p, size_t n, const char *what)
{
    void *q = realloc(p, n);
    if (!q)
        die2(what, "out of memory");
    return q;
}

static FILE *open_path(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f)
        die2(path, "cannot open (missing?)");
    return f;
}

static char *trim(char *s)
{
    while (*s && isspace((unsigned char)*s))
        s++;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1]))
        s[--len] = '\0';
    return s;
}

static int split_fields(char *line, char *fields[], int maxf)
{
    int n = 0;
    char *p = line;
    for (;;) {
        char *bar = strchr(p, '|');
        if (bar)
            *bar = '\0';
        if (n < maxf)
            fields[n] = trim(p);
        n++;
        if (!bar)
            break;
        p = bar + 1;
    }
    return n;
}

static int parse_int(const char *s, int *out)
{
    if (!s || !*s)
        return 0;
    char *end = NULL;
    long v = strtol(s, &end, 10);
    if (end == s || *end != '\0' || v < INT_MIN || v > INT_MAX)
        return 0;
    *out = (int)v;
    return 1;
}

static int parse_kv_int(const char *field, const char *key, int *out)
{
    size_t klen = strlen(key);
    if (strncmp(field, key, klen) != 0)
        return 0;
    return parse_int(field + klen, out);
}

/* Parse "<key><value>" into buf (the yield_item= / item= RULE form). */
static int parse_kv_str(const char *field, const char *key,
                        char *buf, size_t cap)
{
    size_t klen = strlen(key);
    if (strncmp(field, key, klen) != 0)
        return 0;
    const char *v = field + klen;
    if (!*v || strlen(v) >= cap)
        return 0;
    snprintf(buf, cap, "%s", v);
    return 1;
}

static int parse_pair(const char *s, int *x, int *y)
{
    const char *comma = strchr(s, ',');
    if (!comma)
        return 0;
    char left[32];
    size_t llen = (size_t)(comma - s);
    if (llen == 0 || llen >= sizeof left)
        return 0;
    memcpy(left, s, llen);
    left[llen] = '\0';
    return parse_int(trim(left), x) && parse_int(trim((char *)comma + 1), y);
}

static int refuse(const char *code)
{
    printf("REFUSE | %s\n", code);
    return 3;
}

/* --- derived-state finders (chim_move_op / chim_trade_op style) --- */

static int unit_find_or_add(const char *name)
{
    for (size_t i = 0; i < nunits; i++)
        if (strcmp(units[i].name, name) == 0)
            return (int)i;
    if (nunits == unitcap) {
        unitcap = unitcap ? unitcap * 2 : 16;
        units = xrealloc(units, unitcap * sizeof *units, "ledger");
    }
    memset(&units[nunits], 0, sizeof units[nunits]);
    snprintf(units[nunits].name, sizeof units[nunits].name, "%s", name);
    return (int)(nunits++);
}

static int unit_find(const char *name)
{
    for (size_t i = 0; i < nunits; i++)
        if (strcmp(units[i].name, name) == 0)
            return (int)i;
    return -1;
}

static const Crop *crop_find(const char *name)
{
    for (size_t i = 0; i < ncrops; i++)
        if (strcmp(crops[i].name, name) == 0)
            return &crops[i];
    return NULL;
}

static const BuildRule *brule_find(const char *structure)
{
    for (size_t i = 0; i < nbrules; i++)
        if (strcmp(brules[i].structure, structure) == 0)
            return &brules[i];
    return NULL;
}

static Farm *farm_find_at(int x, int y)
{
    Farm *found = NULL;
    for (size_t i = 0; i < nfarms; i++)
        if (farms[i].x == x && farms[i].y == y)
            found = &farms[i];
    return found;
}

static void farm_set(int x, int y, const char *crop, int plant_turn)
{
    Farm *f = farm_find_at(x, y);
    if (!f) {
        if (nfarms == farmcap) {
            farmcap = farmcap ? farmcap * 2 : 16;
            farms = xrealloc(farms, farmcap * sizeof *farms, "ledger");
        }
        f = &farms[nfarms++];
        memset(f, 0, sizeof *f);
        f->x = x;
        f->y = y;
    }
    snprintf(f->crop, sizeof f->crop, "%s", crop);
    f->plant_turn = plant_turn;
    f->active = 1;
}

static int build_at(int x, int y, const char *structure)
{
    for (size_t i = 0; i < nbuilds; i++)
        if (builds[i].x == x && builds[i].y == y &&
            strcmp(builds[i].structure, structure) == 0)
            return 1;
    return 0;
}

static int build_any_at(int x, int y)
{
    for (size_t i = 0; i < nbuilds; i++)
        if (builds[i].x == x && builds[i].y == y)
            return 1;
    return 0;
}

static const Pet *pet_find(const char *name)
{
    for (size_t i = 0; i < npets; i++)
        if (strcmp(pets[i].name, name) == 0)
            return &pets[i];
    return NULL;
}

static void pet_set(const char *name, const char *seat, const char *species)
{
    for (size_t i = 0; i < npets; i++)
        if (strcmp(pets[i].name, name) == 0) {
            snprintf(pets[i].seat, sizeof pets[i].seat, "%s", seat);
            snprintf(pets[i].species, sizeof pets[i].species, "%s", species);
            return;
        }
    if (npets == petcap) {
        petcap = petcap ? petcap * 2 : 16;
        pets = xrealloc(pets, petcap * sizeof *pets, "ledger");
    }
    memset(&pets[npets], 0, sizeof pets[npets]);
    snprintf(pets[npets].name, sizeof pets[npets].name, "%s", name);
    snprintf(pets[npets].seat, sizeof pets[npets].seat, "%s", seat);
    snprintf(pets[npets].species, sizeof pets[npets].species, "%s", species);
    npets++;
}

static void tile_set(int x, int y, int floor_v, int wall_v, char glyph)
{
    for (size_t i = 0; i < ntiles; i++)
        if (tiles[i].x == x && tiles[i].y == y) {
            tiles[i].floor_v = floor_v;
            tiles[i].wall_v = wall_v;
            tiles[i].glyph = glyph;
            return;
        }
    if (ntiles == tilecap) {
        tilecap = tilecap ? tilecap * 2 : 16;
        tiles = xrealloc(tiles, tilecap * sizeof *tiles, "ledger");
    }
    tiles[ntiles].x = x;
    tiles[ntiles].y = y;
    tiles[ntiles].floor_v = floor_v;
    tiles[ntiles].wall_v = wall_v;
    tiles[ntiles].glyph = glyph;
    ntiles++;
}

/* Tile refusal code, or NULL if enterable (see header TILE ROWS). */
static const char *tile_refusal(int x, int y)
{
    if (ntiles == 0)
        return NULL;             /* no board authority in this ledger */
    for (size_t i = 0; i < ntiles; i++)
        if (tiles[i].x == x && tiles[i].y == y) {
            if (tiles[i].glyph == 'W')
                return "WALL";
            if (tiles[i].wall_v != 0)
                return "WALLSLOT";
            if (tiles[i].floor_v == 0)
                return "VOID";
            return NULL;
        }
    return "VOID";               /* TILE rows exist, this tile is not one */
}

static long long inv_get(const char *seat, const char *item)
{
    for (size_t i = 0; i < ninvs; i++)
        if (strcmp(invs[i].seat, seat) == 0 &&
            strcmp(invs[i].item, item) == 0)
            return invs[i].qty;
    return 0;
}

static void inv_add(const char *seat, const char *item, long long delta)
{
    if (!seat || !*seat)
        return;
    for (size_t i = 0; i < ninvs; i++)
        if (strcmp(invs[i].seat, seat) == 0 &&
            strcmp(invs[i].item, item) == 0) {
            invs[i].qty += delta;
            return;
        }
    if (ninvs == invcap) {
        invcap = invcap ? invcap * 2 : 16;
        invs = xrealloc(invs, invcap * sizeof *invs, "ledger");
    }
    memset(&invs[ninvs], 0, sizeof invs[ninvs]);
    snprintf(invs[ninvs].seat, sizeof invs[ninvs].seat, "%s", seat);
    snprintf(invs[ninvs].item, sizeof invs[ninvs].item, "%s", item);
    invs[ninvs].qty = delta;
    ninvs++;
}

static long long seat_pts(const char *seat)
{
    for (size_t i = 0; i < nseats; i++)
        if (strcmp(seats[i].seat, seat) == 0)
            return seats[i].pts;
    return 0;
}

static void seat_add_pts(const char *seat, long long delta)
{
    for (size_t i = 0; i < nseats; i++)
        if (strcmp(seats[i].seat, seat) == 0) {
            seats[i].pts += delta;
            return;
        }
    if (nseats == seatcap) {
        seatcap = seatcap ? seatcap * 2 : 16;
        seats = xrealloc(seats, seatcap * sizeof *seats, "ledger");
    }
    memset(&seats[nseats], 0, sizeof seats[nseats]);
    snprintf(seats[nseats].seat, sizeof seats[nseats].seat, "%s", seat);
    seats[nseats].pts = delta;
    nseats++;
}

/* chim_trade_op parse_leg, trimmed to what replay needs. */
static int parse_leg(const char *s, Leg *out)
{
    memset(out, 0, sizeof *out);
    if (!s || !*s || strlen(s) >= SPEC_CAP)
        return 0;
    for (const char *p = s; *p; p++)
        if (isspace((unsigned char)*p))
            return 0;
    const char *c1 = strchr(s, ':');
    if (!c1 || c1 == s)
        return 0;
    const char *c2 = strchr(c1 + 1, ':');
    if (!c2 || c2 == c1 + 1 || strchr(c2 + 1, ':') != NULL)
        return 0;
    size_t klen = (size_t)(c1 - s);
    size_t ilen = (size_t)(c2 - (c1 + 1));
    if (klen >= sizeof out->kind || ilen == 0 || ilen >= sizeof out->id)
        return 0;
    memcpy(out->kind, s, klen);
    out->kind[klen] = '\0';
    memcpy(out->id, c1 + 1, ilen);
    out->id[ilen] = '\0';
    if (strcmp(out->kind, "unit") != 0 && strcmp(out->kind, "item") != 0 &&
        strcmp(out->kind, "pts") != 0)
        return 0;
    int qty;
    if (!parse_int(c2 + 1, &qty) || qty <= 0)
        return 0;
    if (strcmp(out->kind, "unit") == 0 && qty != 1)
        return 0;
    out->qty = qty;
    return 1;
}

static void bad_row(const char *path, long lineno, const char *what)
{
    fprintf(stderr, "chim_yield_op: %s:%ld: bad %s row\n", path, lineno, what);
    exit(2);
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        fprintf(stderr,
                "usage: chim_yield_op <rules.pdl> <ledger.pdl> <verb> [args]\n"
                "  plant   <unit> <x> <y> <crop>\n"
                "  tend    <unit> <x> <y>\n"
                "  harvest <unit> <x> <y>\n"
                "  build   <unit> <x> <y> <structure>\n"
                "  eat     <unit> <item>\n"
                "  drink   <unit>\n"
                "  needs   <unit>\n"
                "  pet     <unit> <petname> <care>\n");
        return 2;
    }
    const char *rules_path = argv[1];
    const char *ledger_path = argv[2];
    const char *verb = argv[3];

    enum { V_PLANT, V_TEND, V_HARVEST, V_BUILD, V_EAT, V_DRINK,
           V_NEEDS, V_PET } vop;
    const char *unit_name = NULL;
    const char *word1 = NULL;   /* crop / structure / item / pet care arg */
    const char *word2 = NULL;   /* pet name (pet verb only) */
    int tx = 0, ty = 0;

    if (strcmp(verb, "plant") == 0 || strcmp(verb, "build") == 0) {
        int is_plant = (strcmp(verb, "plant") == 0);
        if (argc != 8) {
            fprintf(stderr, "usage: chim_yield_op %s %s %s <unit> <x> <y> <%s>\n",
                    rules_path, ledger_path, verb,
                    is_plant ? "crop" : "wall|ladder|well");
            return 2;
        }
        if (!parse_int(argv[5], &tx) || !parse_int(argv[6], &ty)) {
            fprintf(stderr, "chim_yield_op: bad coordinates: %s %s\n",
                    argv[5], argv[6]);
            return 2;
        }
        unit_name = argv[4];
        word1 = argv[7];
        if (!is_plant && strcmp(word1, "wall") != 0 &&
            strcmp(word1, "ladder") != 0 && strcmp(word1, "well") != 0) {
            fprintf(stderr, "chim_yield_op: unknown structure '%s'\n", word1);
            return 2;
        }
        vop = is_plant ? V_PLANT : V_BUILD;
    } else if (strcmp(verb, "tend") == 0 || strcmp(verb, "harvest") == 0) {
        if (argc != 7) {
            fprintf(stderr, "usage: chim_yield_op %s %s %s <unit> <x> <y>\n",
                    rules_path, ledger_path, verb);
            return 2;
        }
        if (!parse_int(argv[5], &tx) || !parse_int(argv[6], &ty)) {
            fprintf(stderr, "chim_yield_op: bad coordinates: %s %s\n",
                    argv[5], argv[6]);
            return 2;
        }
        unit_name = argv[4];
        vop = (strcmp(verb, "tend") == 0) ? V_TEND : V_HARVEST;
    } else if (strcmp(verb, "eat") == 0) {
        if (argc != 6) {
            fprintf(stderr, "usage: chim_yield_op %s %s eat <unit> <item>\n",
                    rules_path, ledger_path);
            return 2;
        }
        unit_name = argv[4];
        word1 = argv[5];
        vop = V_EAT;
    } else if (strcmp(verb, "drink") == 0 || strcmp(verb, "needs") == 0) {
        if (argc != 5) {
            fprintf(stderr, "usage: chim_yield_op %s %s %s <unit>\n",
                    rules_path, ledger_path, verb);
            return 2;
        }
        unit_name = argv[4];
        vop = (strcmp(verb, "drink") == 0) ? V_DRINK : V_NEEDS;
    } else if (strcmp(verb, "pet") == 0) {
        if (argc != 7) {
            fprintf(stderr,
                    "usage: chim_yield_op %s %s pet <unit> <petname> <feed|clean|train>\n",
                    rules_path, ledger_path);
            return 2;
        }
        if (strcmp(argv[6], "feed") != 0 && strcmp(argv[6], "clean") != 0 &&
            strcmp(argv[6], "train") != 0) {
            fprintf(stderr, "chim_yield_op: unknown care '%s'\n", argv[6]);
            return 2;
        }
        unit_name = argv[4];
        word2 = argv[5];        /* pet name */
        word1 = argv[6];        /* care */
        vop = V_PET;
    } else {
        fprintf(stderr, "chim_yield_op: unknown verb '%s'\n", verb);
        return 2;
    }

    char line[LINE_CAP];

    /* --- rules.pdl: crop / build / pet_train_xp rows --- */
    FILE *f = open_path(rules_path);
    long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 2 || strcmp(fields[0], "RULE") != 0)
            continue;
        if (strcmp(fields[1], "crop") == 0) {
            Crop cr;
            memset(&cr, 0, sizeof cr);
            if (nf != 6 ||
                !parse_kv_int(fields[3], "grow_turns=", &cr.grow_turns) ||
                !parse_kv_str(fields[4], "yield_item=", cr.yield_item,
                              sizeof cr.yield_item) ||
                !parse_kv_int(fields[5], "yield_qty=", &cr.yield_qty) ||
                cr.grow_turns < 0 || cr.yield_qty <= 0)
                bad_row(rules_path, lineno, "crop RULE");
            snprintf(cr.name, sizeof cr.name, "%s", fields[2]);
            if (ncrops == cropcap) {
                cropcap = cropcap ? cropcap * 2 : 16;
                crops = xrealloc(crops, cropcap * sizeof *crops, rules_path);
            }
            crops[ncrops++] = cr;
        } else if (strcmp(fields[1], "build") == 0) {
            BuildRule br;
            memset(&br, 0, sizeof br);
            if (nf != 5 ||
                !parse_kv_int(fields[3], "cost_pts=", &br.cost_pts) ||
                !parse_kv_str(fields[4], "item=", br.item, sizeof br.item) ||
                br.cost_pts < 0)
                bad_row(rules_path, lineno, "build RULE");
            snprintf(br.structure, sizeof br.structure, "%s", fields[2]);
            if (nbrules == brulecap) {
                brulecap = brulecap ? brulecap * 2 : 16;
                brules = xrealloc(brules, brulecap * sizeof *brules,
                                  rules_path);
            }
            brules[nbrules++] = br;
        } else if (strcmp(fields[1], "pet_train_xp") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v) || v < 0)
                bad_row(rules_path, lineno, "pet_train_xp RULE");
            if (!have_pet_train_xp) {
                pet_train_xp = v;
                have_pet_train_xp = 1;
            }
        }
        /* other RULE kinds (move_points, skill, ...) are ignored here */
    }
    fclose(f);

    /* --- ledger.pdl: replay in file order (see header derivation) --- */
    f = open_path(ledger_path);
    lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1)
            continue;
        if (strcmp(fields[0], "SPAWN") == 0) {
            int sx, sy;
            if (nf < 7 || !parse_int(fields[5], &sx) ||
                !parse_int(fields[6], &sy))
                bad_row(ledger_path, lineno, "SPAWN");
            int idx = unit_find_or_add(fields[1]);
            Unit *u = &units[idx];
            snprintf(u->seat, sizeof u->seat, "%s", fields[2]);
            snprintf(u->sheet, sizeof u->sheet, "%s", fields[3]);
            u->has_spawn = 1;
            u->hunger = 0;
            u->thirst = 0;
            if (!u->has_move) {
                u->x = sx;
                u->y = sy;
            }
        } else if (strcmp(fields[0], "MOVE") == 0) {
            int x1, y1;
            if (nf < 4 || !parse_pair(fields[3], &x1, &y1))
                bad_row(ledger_path, lineno, "MOVE");
            int idx = unit_find_or_add(fields[1]);
            units[idx].x = x1;
            units[idx].y = y1;
            units[idx].has_move = 1;
        } else if (strcmp(fields[0], "CAPTURE") == 0) {
            int cx, cy;
            if (nf < 5 || !parse_pair(fields[4], &cx, &cy))
                bad_row(ledger_path, lineno, "CAPTURE");
            (void)cx; (void)cy;
            int idx = unit_find_or_add(fields[3]);
            units[idx].dead = 1;
        } else if (strcmp(fields[0], "REVIVE") == 0) {
            /* REVIVE | <target> | by | <unit>: un-dead the target (CAPTURE
             * after REVIVE makes it dead again, file order). */
            if (nf != 4 || strcmp(fields[2], "by") != 0 ||
                !*fields[1] || !*fields[3])
                bad_row(ledger_path, lineno, "REVIVE");
            int idx = unit_find_or_add(fields[1]);
            units[idx].dead = 0;
        } else if (strcmp(fields[0], "TURN") == 0) {
            int turn_no;
            if (nf < 3 || !parse_int(fields[1], &turn_no))
                bad_row(ledger_path, lineno, "TURN");
            (void)turn_no;      /* counter counts rows (see header) */
            turn_counter++;
            have_turn = 1;
            snprintf(current_seat, sizeof current_seat, "%s", fields[2]);
            for (size_t i = 0; i < nunits; i++) {
                Unit *u = &units[i];
                if (u->has_spawn && strcmp(u->seat, fields[2]) == 0) {
                    u->hunger++;
                    u->thirst++;
                }
            }
        } else if (strcmp(fields[0], "INCOME") == 0) {
            int base, terr, total;
            if (nf < 9 || strcmp(fields[3], "base") != 0 ||
                strcmp(fields[5], "territory") != 0 ||
                strcmp(fields[7], "total") != 0 ||
                !parse_int(fields[4], &base) || !parse_int(fields[6], &terr) ||
                !parse_int(fields[8], &total))
                bad_row(ledger_path, lineno, "INCOME");
            (void)base; (void)terr;
            seat_add_pts(fields[1], total);
        } else if (strcmp(fields[0], "TRADE") == 0) {
            int fee_int;
            if (nf < 7 || strcmp(fields[5], "fee") != 0 ||
                !parse_int(fields[6], &fee_int) || fee_int < 0)
                bad_row(ledger_path, lineno, "TRADE");
            char legs_copy[LINE_CAP];
            snprintf(legs_copy, sizeof legs_copy, "%s", fields[4]);
            char *toks[4];
            int ntok = 0;
            char *save = NULL;
            char *tok = strtok_r(legs_copy, " \t", &save);
            while (tok && ntok < 4) {
                toks[ntok++] = tok;
                tok = strtok_r(NULL, " \t", &save);
            }
            Leg give, want;
            if (ntok != 4 || strcmp(toks[0], "gave") != 0 ||
                strcmp(toks[2], "got") != 0 ||
                !parse_leg(toks[1], &give) || !parse_leg(toks[3], &want))
                bad_row(ledger_path, lineno, "TRADE legs");
            /* item legs only here; pts legs/fees are not deducted
             * from derived points in v1 (see header POINTS). */
            if (strcmp(give.kind, "item") == 0) {
                inv_add(fields[2], give.id, -give.qty);
                inv_add(fields[3], give.id, give.qty);
            }
            if (strcmp(want.kind, "item") == 0) {
                inv_add(fields[3], want.id, -want.qty);
                inv_add(fields[2], want.id, want.qty);
            }
        } else if (strcmp(fields[0], "TILE") == 0) {
            int fx, fy, floor_v, wall_v;
            char glyph = 0;
            if (nf < 4 || !parse_pair(fields[1], &fx, &fy) ||
                !parse_kv_int(fields[2], "floor=", &floor_v) ||
                !parse_kv_int(fields[3], "wall=", &wall_v) ||
                (nf >= 5 && (strncmp(fields[4], "glyph=", 6) != 0 ||
                             fields[4][6] == '\0')))
                bad_row(ledger_path, lineno, "TILE");
            if (nf >= 5)
                glyph = fields[4][6];
            tile_set(fx, fy, floor_v, wall_v, glyph);
        } else if (strcmp(fields[0], "FARM") == 0) {
            int fx, fy, plant_turn;
            if (nf < 6 || !parse_pair(fields[2], &fx, &fy) ||
                strcmp(fields[4], "plant_turn") != 0 ||
                !parse_int(fields[5], &plant_turn))
                bad_row(ledger_path, lineno, "FARM");
            farm_set(fx, fy, fields[3], plant_turn);
        } else if (strcmp(fields[0], "TEND") == 0) {
            int fx, fy;
            if (nf < 3 || !parse_pair(fields[2], &fx, &fy))
                bad_row(ledger_path, lineno, "TEND");
            (void)fx; (void)fy;   /* tends carry no derived state in v1 */
        } else if (strcmp(fields[0], "HARVEST") == 0) {
            int fx, fy, qty;
            if (nf < 5 || !parse_pair(fields[2], &fx, &fy) ||
                !parse_int(fields[4], &qty))
                bad_row(ledger_path, lineno, "HARVEST");
            Farm *fm = farm_find_at(fx, fy);
            if (fm)
                fm->active = 0;
            int idx = unit_find(fields[1]);
            if (idx >= 0 && units[idx].has_spawn)
                inv_add(units[idx].seat, fields[3], qty);
        } else if (strcmp(fields[0], "BUILD") == 0) {
            int fx, fy, cost;
            if (nf < 6 || !parse_pair(fields[2], &fx, &fy) ||
                strcmp(fields[4], "cost") != 0 ||
                !parse_int(fields[5], &cost))
                bad_row(ledger_path, lineno, "BUILD");
            (void)cost;
            if (nbuilds == buildcap) {
                buildcap = buildcap ? buildcap * 2 : 16;
                builds = xrealloc(builds, buildcap * sizeof *builds,
                                   ledger_path);
            }
            builds[nbuilds].x = fx;
            builds[nbuilds].y = fy;
            snprintf(builds[nbuilds].structure,
                     sizeof builds[nbuilds].structure, "%s", fields[3]);
            nbuilds++;
        } else if (strcmp(fields[0], "EAT") == 0) {
            if (nf < 3)
                bad_row(ledger_path, lineno, "EAT");
            int idx = unit_find_or_add(fields[1]);
            if (units[idx].has_spawn) {
                units[idx].hunger = 0;
                inv_add(units[idx].seat, fields[2], -1);
            }
        } else if (strcmp(fields[0], "DRINK") == 0) {
            if (nf < 2)
                bad_row(ledger_path, lineno, "DRINK");
            int idx = unit_find_or_add(fields[1]);
            if (units[idx].has_spawn)
                units[idx].thirst = 0;
        } else if (strcmp(fields[0], "PET") == 0) {
            if (nf < 4)
                bad_row(ledger_path, lineno, "PET");
            pet_set(fields[1], fields[2], fields[3]);
        } else if (strcmp(fields[0], "PETCARE") == 0) {
            if (nf < 4)
                bad_row(ledger_path, lineno, "PETCARE");
            if (strcmp(fields[3], "feed") == 0) {
                int idx = unit_find(fields[1]);
                if (idx >= 0 && units[idx].has_spawn)
                    inv_add(units[idx].seat, "food", -1);
            }
        }
        /* SEAT, PASS and other rows carry no yield state here. */
    }
    fclose(f);

    /* --- common prefix: NOUNIT -> DEAD -> NOTURN (needs exempt) --- */
    int mi = unit_find(unit_name);
    if (mi < 0 || !units[mi].has_spawn)
        return refuse("NOUNIT");
    Unit *me = &units[mi];

    if (me->dead)
        return refuse("DEAD");

    if (vop == V_NEEDS) {
        printf("NEEDS | %s | hunger=%d | thirst=%d\n",
               unit_name, me->hunger, me->thirst);
        return 0;
    }

    if (!have_turn || strcmp(me->seat, current_seat) != 0)
        return refuse("NOTURN");

    /* --- verbs --- */
    if (vop == V_PLANT) {
        const Crop *cr = crop_find(word1);
        if (!cr)
            return refuse("NORULE");
        const char *tc = tile_refusal(tx, ty);
        if (tc)
            return refuse(tc);
        Farm *fm = farm_find_at(tx, ty);
        if (fm && fm->active)
            return refuse("FARMED");
        printf("OK | %s plants %s at %d,%d | plant_turn=%d | "
               "grow_turns=%d | yield=%sx%d\n",
               unit_name, word1, tx, ty, turn_counter,
               cr->grow_turns, cr->yield_item, cr->yield_qty);
        return 0;
    }

    if (vop == V_TEND) {
        Farm *fm = farm_find_at(tx, ty);
        if (!fm || !fm->active)
            return refuse("NOFARM");
        long dx = (long)me->x - (long)tx;
        long dy = (long)me->y - (long)ty;
        if (dx < 0) dx = -dx;
        if (dy < 0) dy = -dy;
        if (dx + dy > 1)         /* on the tile or Manhattan <= 1 */
            return refuse("NORANGE");
        printf("OK | %s tends %s at %d,%d\n", unit_name, fm->crop, tx, ty);
        return 0;
    }

    if (vop == V_HARVEST) {
        Farm *fm = farm_find_at(tx, ty);
        if (!fm || !fm->active)
            return refuse("NOFARM");
        const Crop *cr = crop_find(fm->crop);
        if (!cr)
            return refuse("NORULE");
        int ready_at = fm->plant_turn + cr->grow_turns;
        if (turn_counter < ready_at) {
            printf("REFUSE | NOTREADY | turns_left=%d\n",
                   ready_at - turn_counter);
            return 3;
        }
        printf("OK | %s harvests %sx%d at %d,%d\n",
               unit_name, cr->yield_item, cr->yield_qty, tx, ty);
        return 0;
    }

    if (vop == V_BUILD) {
        const BuildRule *br = brule_find(word1);
        if (!br)
            return refuse("NORULE");
        const char *tc = tile_refusal(tx, ty);
        if (tc)
            return refuse(tc);
        int blocked;
        if (strcmp(word1, "ladder") == 0)
            /* ladder: on empty tile or against a wall only */
            blocked = build_at(tx, ty, "ladder") || build_at(tx, ty, "well");
        else
            /* wall / well: any existing BUILD at the tile blocks */
            blocked = build_any_at(tx, ty);
        if (blocked)
            return refuse("BUILT");
        long long pts = seat_pts(me->seat);
        if (pts < (long long)br->cost_pts)
            return refuse("NOPTS");
        printf("OK | %s builds %s at %d,%d | cost=%d | item=%s | pts=%lld\n",
               unit_name, word1, tx, ty, br->cost_pts, br->item, pts);
        return 0;
    }

    if (vop == V_EAT) {
        if (inv_get(me->seat, word1) < 1)
            return refuse("NOITEM");
        printf("OK | %s eats %s | hunger=0\n", unit_name, word1);
        return 0;
    }

    if (vop == V_DRINK) {
        printf("OK | %s drinks | thirst=0\n", unit_name);
        return 0;
    }

    /* V_PET */
    {
        const Pet *pet = pet_find(word2);
        if (!pet)
            return refuse("NOPET");
        if (strcmp(pet->seat, me->seat) != 0)
            return refuse("NOTOWN");
        if (strcmp(word1, "feed") == 0) {
            long long food = inv_get(me->seat, "food");
            if (food < 1)
                return refuse("NOITEM");
            printf("OK | %s pets %s | care=feed | food_after=%lld\n",
                   unit_name, word2, food - 1);
            return 0;
        }
        if (strcmp(word1, "train") == 0) {
            if (!have_pet_train_xp)
                return refuse("NORULE");
            printf("OK | %s pets %s | care=train | xp=%d\n",
                   unit_name, word2, pet_train_xp);
            return 0;
        }
        printf("OK | %s pets %s | care=clean\n", unit_name, word2);
        return 0;
    }
}
