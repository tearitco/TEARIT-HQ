/*
 * chim_life_op -- Chimochio basic-needs validator + derivation op
 * (owner 2026-12-15: "treat each piece like a sims. eating restores
 * its health. so does sleeping etc.").
 *
 * Usage: chim_life_op <rules.pdl> <ledger.pdl> <verb> [args]
 *   needs <unit>          (NOUNIT only; dead allowed, like chat)
 *   eat   <unit> <item>
 *   drink <unit>
 *   sleep <unit>
 *   drain <seat>          (pure derivation list for the caller, Task B)
 *
 * VALIDATE / DERIVE ONLY: this op appends NOTHING to any file.
 * On an OK the CALLER (chim_play_op life patch) appends:
 *   eat:   EAT   | <unit> | <item>
 *          EFFECT | <unit> | eat   | <heal> | 0 | none | 0   (heal>0 only)
 *   drink: DRINK | <unit>
 *          EFFECT | <unit> | drink | <heal> | 0 | none | 0   (heal>0 only)
 *   sleep: SLEEP | <unit>
 *          EFFECT | <unit> | sleep | <heal> | 0 | none | 0   (heal>0 only)
 *   drain: EFFECT | <unit> | needs | <delta> | 0 | none | 0  (per line)
 * Basic needs award NO XP (documented: harvest already awards XP;
 * eating/drinking/sleeping at rest must not grind levels).
 *
 * DERIVATION (replay in file order; counters per unit, yield/chat
 * precedent: every spawned unit of a seat, dead included, is
 * incremented -- drain/needs treat dead units as read below).
 *   at SPAWN:     hunger = thirst = fatigue = 0.
 *   TURN row of the unit's own seat:
 *                 hunger++, thirst++, fatigue++ (see daynight note).
 *   EAT row:      that unit's hunger = 0.
 *   DRINK row:    that unit's thirst = 0.
 *   SLEEP row:    that unit's fatigue = 0 (permille accumulator too).
 *
 * [daynight patch (SECRETS-BACKLOG-V2 item 5; C:346-354 1turn=1h,
 *  * 12h=1day and C:452-454 night tired +15%, bed sleep)]
 *  * CLOCK: turn_counter = count of TURN rows in the ledger (all
 *  * seats; the first TURN row makes it 1, so hour 1 = morning --
 *  * no TURN row yet: counter 0, hour 0, day). hour =
 *  * turn_counter % (2*hours_per_day); is_night = hour >=
 *  * hours_per_day. hours_per_day is RULE | hours_per_day | 12|24
 *  * [default 12; any other value, or nf!=3 / non-integer, is a bad
 *  * row => stderr exit 2]. Example (12h): counter 12 -> hour 12,
 *  * night 1; counter 23 -> hour 23 night; counter 24 -> hour 0 day.
 *  * NIGHT FATIGUE: fatigue accumulates in PERMILLE units, not plain
 *  * tenths: each own-seat TURN adds 1000 by day, or
 *  * night_fatigue_permille at night (RULE | night_fatigue_permille |
 *  * <n> [default 1150 = +15%; <0 or nf!=3/non-integer => exit 2]).
 *  * A permille accumulator keeps the 15% exact (10*1150=11500),
 *  * where per-turn tenths (10*1150)/1000 would truncate to 11
 *  * tenths/turn = +10%. Displayed fatigue = fatigue_permille/1000
 *  * (integer division, truncating). SLEEP resets the permille
 *  * accumulator to 0. tired/exhausted thresholds compare the
 *  * permille accumulator: fatigue_permille >= line*1000 (so 6 night
 *  * turns = 6900 permille displays fatigue=6 but is NOT exhausted
 *  * at exhausted_line 7, while 7 night turns = 8050 IS). The sleep
 *  * heal bonus divisor uses DISPLAYED fatigue (integer division)
 *  * exactly as before. NEEDS output gains tokens (order change,
 *  * breaks old exact-string fixtures -- see run.txt):
 *  *   NEEDS | <unit> | hunger=<n> | thirst=<n> | fatigue=<n> |
 *  *         hour=<h> | night=<0|1> | cond=<word> | drain_next=<n>
 *  * hour/night are the clock at end of replay (last TURN row).
 *  * CHAT SPLIT (plain, cosmetic): chim_chat_op fatigue derivation
 *  * stays a plain per-own-TURN counter with NO day/night permille;
 *  * its tired/exhausted speech edges can therefore differ from
 *  * this op at night. Deliberate split, phase-2 unify planned;
 *  * this op is the authority for needs/drain/sleep heal.
 * end daynight patch]
 *   HARVEST row:  +qty of <item> to the harvester's SEAT inventory.
 *   EAT row:      -1 of <item> from the eater's seat inventory.
 *   (yield inventory semantics reused: PETCARE feed also deducts
 *   the fixed item "food" from the carer's seat, and TRADE item
 *   legs move quantities between seats, exactly as chim_yield_op.)
 *   CAPTURE row:  target (field 3) is dead.
 *   EFFECT row:   hp += hp_delta, upper-clamped to hp_max(sheet)
 *                 exactly as chim_skill_op (start hp_max at SPAWN,
 *                 clamp after every EFFECT; a sheet with no hp_max
 *                 row starts hp 0 and is never clamped). MP deltas
 *                 are parsed/validated and otherwise unused here.
 *
 * RULE ROWS (rules.pdl; TO-TEST numbers, owner tunes by playing.
 * First matching row wins for each key; every matching row is still
 * validated -- a malformed row of any key below is stderr exit 2):
 *   RULE | hunger_line           | <n>   [3]   (chat_op lines, below)
 *   RULE | starving_line         | <n>   [5]
 *   RULE | tired_line            | <n>   [4]   fatigue >= this: tired
 *   RULE | exhausted_line        | <n>   [7]   fatigue >=: exhausted
 *   RULE | eat_heal              | <n>   [2]
 *   RULE | drink_heal            | <n>   [0]
 *   RULE | sleep_heal            | <n>   [2]
 *   RULE | sleep_heal_per_fatigue| <divisor> [3, must be >= 1]
 *   RULE | sleep_heal_cap        | <n>   [4]
 *   RULE | hours_per_day         | 12|24 [12; other => exit 2]
 *   RULE | night_fatigue_permille| <n>   [1150, must be >= 0]
 *   RULE | hp_max | <sheet> | <n>              (skill_op form)
 * hunger_line/starving_line are parsed exactly like chim_chat_op
 * (nf != 3 or non-integer => exit 2; no range check) and drive BOTH
 * hunger (hungry/starving) and thirst (thirsty/parched), chat-style.
 * tired/exhausted/heal/cap values must be >= 0, divisor >= 1.
 *
 * BANDS + CONDITION (needs verb):
 *   hunger  >= starving_line: starving (SEVERE)
 *           >= hunger_line:   hungry
 *   thirst  >= starving_line: parched (SEVERE)
 *           >= hunger_line:   thirsty
 *   fatigue >= exhausted_line: exhausted (SEVERE)
 *           >= tired_line:     tired
 *   cond = worst active band, priority order (documented):
 *     starving > parched > exhausted > hungry > thirsty > tired > ok
 *   drain_next = number of SEVERE needs active (starving 1 +
 *   parched 1 + exhausted 1): the hp drain that WOULD apply at the
 *   next own TURN if the needs stay unmet (TO-TEST tuning).
 *
 * HEALS (all capped at hp missing when the sheet has an hp_max row:
 * heal = min(raw heal, hp_max - clamped hp), floored at 0; a sheet
 * with NO hp_max row gets the raw heal uncapped -- documented):
 *   eat:   raw = eat_heal.
 *   drink: raw = drink_heal (no item required in v1, yield precedent).
 *   sleep: bonus = min(sleep_heal_cap, fatigue / sleep_heal_per_fatigue);
 *          raw = min(sleep_heal_cap, sleep_heal + bonus);
 *          then hp-missing cap as above.
 *
 * SUCCESS LINES (exit 0):
 *   needs: NEEDS | <unit> | hunger=<n> | thirst=<n> | fatigue=<n> |
 *          hour=<h> | night=<0|1> | cond=<word> | drain_next=<n>
 *          (daynight patch: hour/night inserted after fatigue;
 *          displayed fatigue = fatigue_permille/1000 -- see above)
 *   eat:   OK | <unit> eats <item> | hunger=0 | heal=<n>
 *   drink: OK | <unit> drinks | thirst=0 | heal=<n>
 *   sleep: OK | <unit> sleeps | fatigue=0 | heal=<n>
 *   drain: DRAIN | <unit> | <negative delta> | <reasons csv>
 *          one line per LIVING spawned unit of <seat> with any severe
 *          need, in SPAWN order; delta = -(severe count); reasons
 *          csv in starving,parched,exhausted order. No such unit =>
 *          no lines, exit 0. (Caller appends the EFFECT rows; the
 *          drain then applies immediately for the incoming seat in
 *          verb_pass -- its counters already include that seat's
 *          new TURN row. needs' drain_next is the same number
 *          derived prospectively for one unit.)
 *
 * [pet patch: pieces are pets/companions, not tamagotchis -- neglect
 *  WEAKENS, never kills. The drain per-unit delta is
 *  -(min(severe_count, max(0, hp-1))): a need can never take a unit
 *  below 1 hp (combat/CAPTURE still kills). A DRAIN line is printed
 *  only when delta < 0 (hp <= 1 prints nothing).
 *  MOOD (needs verb): derived per unit, appended after drain_next as
 *  the extra tokens "| mood=<word>| bond=<n>" (token gain -- breaks
 *  old exact-string fixtures, see run.txt):
 *    sick  if hp <= 1
 *    sad   else if severe_count >= 2
 *    happy else if hunger == 0 && thirst == 0 && fatigue == 0
 *    ok    otherwise
 *  BOND rows in the ledger replay (file order, like EFFECT):
 *    BOND | <unit> | <delta> | <source>
 *  delta is a signed int, source a nonempty token; malformed (nf != 4,
 *  bad int, bad source) => stderr exit 2. The raw sum is floored at 0
 *  and capped at RULE bond_cap when read/printed (bond=<n>). A source
 *  starting with "care-" counts as a care (cares=<n>, used by
 *  chim_pet_op).
 *  RULE | bond_cap | <n>   [100; must be >= 0, first row wins]
 * end pet patch]
 *
 * CHECKS (first failure wins; prints "REFUSE | <CODE>", exit 3):
 *   needs/drain: needs = NOUNIT only (dead allowed); drain = no
 *                unit checks (malformed seat token => exit 2).
 *   eat:   NOUNIT -> DEAD -> NOTURN -> NOITEM (seat inventory < 1)
 *   drink: NOUNIT -> DEAD -> NOTURN
 *   sleep: NOUNIT -> DEAD -> NOTURN
 * NOUNIT and DEAD and NOTURN mean what they mean in chim_skill_op
 * (no SPAWN row; CAPTURE target; seat != last TURN seat).
 * Usage / file / malformed-row errors: stderr, exit 2.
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
    int has_spawn;
    int dead;
    int hunger, thirst, fatigue;
    /* daynight patch */
    int fatigue_permille; /* accumulator; fatigue == fatigue_permille/1000 */
    /* end daynight patch */
    int hp;
    /* pet patch: raw bond sum + care count from BOND rows */
    int bond;
    int cares;
} Unit;

typedef struct {
    char sheet[NAME_CAP];
    int hp_max;
    int has_hp_max;
} SheetHp;

typedef struct {
    char seat[NAME_CAP];
    char item[ITEM_CAP];
    long long qty;
} Inv;

typedef struct {
    char kind[32];
    char id[NAME_CAP];
    int qty;
} Leg;

static Unit *units = NULL;
static size_t nunits = 0, unitcap = 0;
static SheetHp *sheets = NULL;
static size_t nsheets = 0, sheetcap = 0;
static Inv *invs = NULL;
static size_t ninvs = 0, invcap = 0;
static char current_seat[NAME_CAP] = "";
static int have_turn = 0;

/* RULE values (defaults per header; first row wins). */
static int g_hunger_line = 3, g_starving_line = 5;
static int g_tired_line = 4, g_exhausted_line = 7;
static int g_eat_heal = 2, g_drink_heal = 0;
static int g_sleep_heal = 2, g_sleep_per_fatigue = 3, g_sleep_cap = 4;
static int g_have_hunger = 0, g_have_starving = 0;
static int g_have_tired = 0, g_have_exhausted = 0;
static int g_have_eat = 0, g_have_drink = 0;
static int g_have_sleep = 0, g_have_sleep_per = 0, g_have_sleep_cap = 0;
/* daynight patch */
static int g_hours_per_day = 12, g_night_fatigue_permille = 1150;
static int g_have_hours = 0, g_have_night_fatigue = 0;
static long long turn_counter = 0; /* count of TURN rows (all seats) */
/* end daynight patch */
/* pet patch */
static int g_bond_cap = 100, g_have_bond_cap = 0;
/* end pet patch */

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_life_op: %s: %s\n", path, msg);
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

/* chim_trade_op / chim_yield_op leg form, trimmed to replay needs. */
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

static int refuse(const char *code)
{
    printf("REFUSE | %s\n", code);
    return 3;
}

static void bad_row(const char *path, long lineno, const char *what)
{
    fprintf(stderr, "chim_life_op: %s:%ld: bad %s row\n", path, lineno, what);
    exit(2);
}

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

static SheetHp *sheet_find_or_add(const char *sheet)
{
    for (size_t i = 0; i < nsheets; i++)
        if (strcmp(sheets[i].sheet, sheet) == 0)
            return &sheets[i];
    if (nsheets == sheetcap) {
        sheetcap = sheetcap ? sheetcap * 2 : 16;
        sheets = xrealloc(sheets, sheetcap * sizeof *sheets, "rules");
    }
    memset(&sheets[nsheets], 0, sizeof sheets[nsheets]);
    snprintf(sheets[nsheets].sheet, sizeof sheets[nsheets].sheet, "%s", sheet);
    return &sheets[nsheets++];
}

static const SheetHp *sheet_find(const char *sheet)
{
    for (size_t i = 0; i < nsheets; i++)
        if (strcmp(sheets[i].sheet, sheet) == 0)
            return &sheets[i];
    return NULL;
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

/* Raw heal capped at hp missing (no hp_max row: raw heal as-is). */
static int heal_capped(const Unit *u, int raw)
{
    const SheetHp *sr = sheet_find(u->sheet);
    if (!sr || !sr->has_hp_max)
        return raw;
    int missing = sr->hp_max - u->hp;
    if (missing < 0)
        missing = 0;
    return raw < missing ? raw : missing;
}

enum { B_STARVING, B_PARCHED, B_EXHAUSTED, B_HUNGRY, B_THIRSTY, B_TIRED,
       B_OK, B_COUNT };

static const char *band_name(int b)
{
    static const char *const names[B_COUNT] = {
        "starving", "parched", "exhausted", "hungry", "thirsty", "tired",
        "ok"
    };
    return names[b];
}

/* daynight patch: clock derived from turn_counter (count of TURN
 * rows; 0 before any TURN => hour 0 day). First TURN => counter 1
 * => hour 1 (morning). */
static int clock_hour_at(long long counter)
{
    return (int)(counter % (2LL * g_hours_per_day));
}
static int clock_is_night_at(long long counter)
{
    return clock_hour_at(counter) >= g_hours_per_day;
}
static int display_fatigue(const Unit *u)
{
    return u->fatigue_permille / 1000;
}
/* end daynight patch */

/* Severe flags for one unit: *n = count of severe needs active. */
static void severe_flags(const Unit *u, int *starving, int *parched,
                         int *exhausted, int *n)
{
    *starving = u->hunger >= g_starving_line;
    *parched = u->thirst >= g_starving_line;
    /* daynight patch: exhausted compares the permille accumulator */
    *exhausted = (long long)u->fatigue_permille >=
                 (long long)g_exhausted_line * 1000LL;
    /* end daynight patch */
    *n = (*starving ? 1 : 0) + (*parched ? 1 : 0) +
         (*exhausted ? 1 : 0);
}

static const char *cond_of(const Unit *u)
{
    int s, p, e, n;
    severe_flags(u, &s, &p, &e, &n);
    /* priority: starving > parched > exhausted > hungry > thirsty >
     * tired > ok (documented in header). */
    if (s)
        return band_name(B_STARVING);
    if (p)
        return band_name(B_PARCHED);
    if (e)
        return band_name(B_EXHAUSTED);
    if (u->hunger >= g_hunger_line)
        return band_name(B_HUNGRY);
    if (u->thirst >= g_hunger_line)
        return band_name(B_THIRSTY);
    /* daynight patch: tired compares the permille accumulator */
    if ((long long)u->fatigue_permille >=
        (long long)g_tired_line * 1000LL)
        return band_name(B_TIRED);
    /* end daynight patch */
    return band_name(B_OK);
}

/* pet patch: bond is the raw BOND sum, floored at 0 and capped. */
static int unit_bond(const Unit *u)
{
    int b = u->bond;
    if (b < 0)
        b = 0;
    if (b > g_bond_cap)
        b = g_bond_cap;
    return b;
}

/* pet patch: sick beats sad beats happy beats ok (see header). */
static const char *mood_of(const Unit *u)
{
    int s, p, e, n;
    severe_flags(u, &s, &p, &e, &n);
    (void)s; (void)p; (void)e;
    if (u->hp <= 1)
        return "sick";
    if (n >= 2)
        return "sad";
    if (u->hunger == 0 && u->thirst == 0 && display_fatigue(u) == 0)
        return "happy";
    return "ok";
}

static int valid_token(const char *s)
{
    if (!s || !*s || strlen(s) >= NAME_CAP)
        return 0;
    for (const char *p = s; *p; p++)
        if (isspace((unsigned char)*p) || *p == '|')
            return 0;
    return 1;
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        fprintf(stderr,
                "usage: chim_life_op <rules.pdl> <ledger.pdl> <verb> [args]\n"
                "  needs <unit> | eat <unit> <item> | drink <unit> |\n"
                "  sleep <unit> | drain <seat>\n");
        return 2;
    }
    const char *rules_path = argv[1];
    const char *ledger_path = argv[2];
    const char *verb = argv[3];

    enum { V_NEEDS, V_EAT, V_DRINK, V_SLEEP, V_DRAIN } vop;
    const char *unit_name = NULL;
    const char *word1 = NULL;   /* item (eat) or seat (drain) */

    if (strcmp(verb, "needs") == 0 || strcmp(verb, "drink") == 0 ||
        strcmp(verb, "sleep") == 0) {
        if (argc != 5) {
            fprintf(stderr, "usage: chim_life_op %s %s %s <unit>\n",
                    rules_path, ledger_path, verb);
            return 2;
        }
        unit_name = argv[4];
        vop = strcmp(verb, "needs") == 0 ? V_NEEDS
            : strcmp(verb, "drink") == 0 ? V_DRINK : V_SLEEP;
    } else if (strcmp(verb, "eat") == 0) {
        if (argc != 6) {
            fprintf(stderr, "usage: chim_life_op %s %s eat <unit> <item>\n",
                    rules_path, ledger_path);
            return 2;
        }
        unit_name = argv[4];
        word1 = argv[5];
        vop = V_EAT;
    } else if (strcmp(verb, "drain") == 0) {
        if (argc != 5) {
            fprintf(stderr, "usage: chim_life_op %s %s drain <seat>\n",
                    rules_path, ledger_path);
            return 2;
        }
        if (!valid_token(argv[4])) {
            fprintf(stderr, "chim_life_op: malformed seat token '%s'\n",
                    argv[4]);
            return 2;
        }
        word1 = argv[4];
        vop = V_DRAIN;
    } else {
        fprintf(stderr, "chim_life_op: unknown verb '%s'\n", verb);
        return 2;
    }

    char line[LINE_CAP];

    /* --- rules.pdl: life lines/heals + hp_max (see header) --- */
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
        if (strcmp(fields[1], "hunger_line") == 0) {
            /* chat_op parse: nf/parse only, no range check */
            int v;
            if (nf != 3 || !parse_int(fields[2], &v))
                bad_row(rules_path, lineno, "hunger_line");
            if (!g_have_hunger) {
                g_hunger_line = v;
                g_have_hunger = 1;
            }
        } else if (strcmp(fields[1], "starving_line") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v))
                bad_row(rules_path, lineno, "starving_line");
            if (!g_have_starving) {
                g_starving_line = v;
                g_have_starving = 1;
            }
        } else if (strcmp(fields[1], "tired_line") == 0 ||
                   strcmp(fields[1], "exhausted_line") == 0 ||
                   strcmp(fields[1], "eat_heal") == 0 ||
                   strcmp(fields[1], "drink_heal") == 0 ||
                   strcmp(fields[1], "sleep_heal") == 0 ||
                   strcmp(fields[1], "sleep_heal_per_fatigue") == 0 ||
                   strcmp(fields[1], "sleep_heal_cap") == 0) {
            int v;
            int min_v = strcmp(fields[1], "sleep_heal_per_fatigue") == 0
                        ? 1 : 0;
            if (nf != 3 || !parse_int(fields[2], &v) || v < min_v)
                bad_row(rules_path, lineno, fields[1]);
            if (strcmp(fields[1], "tired_line") == 0) {
                if (!g_have_tired) { g_tired_line = v; g_have_tired = 1; }
            } else if (strcmp(fields[1], "exhausted_line") == 0) {
                if (!g_have_exhausted) {
                    g_exhausted_line = v; g_have_exhausted = 1;
                }
            } else if (strcmp(fields[1], "eat_heal") == 0) {
                if (!g_have_eat) { g_eat_heal = v; g_have_eat = 1; }
            } else if (strcmp(fields[1], "drink_heal") == 0) {
                if (!g_have_drink) { g_drink_heal = v; g_have_drink = 1; }
            } else if (strcmp(fields[1], "sleep_heal") == 0) {
                if (!g_have_sleep) { g_sleep_heal = v; g_have_sleep = 1; }
            } else if (strcmp(fields[1], "sleep_heal_per_fatigue") == 0) {
                if (!g_have_sleep_per) {
                    g_sleep_per_fatigue = v; g_have_sleep_per = 1;
                }
            } else {
                if (!g_have_sleep_cap) {
                    g_sleep_cap = v; g_have_sleep_cap = 1;
                }
            }
        /* daynight patch */
        } else if (strcmp(fields[1], "hours_per_day") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v) ||
                (v != 12 && v != 24))
                bad_row(rules_path, lineno, "hours_per_day");
            if (!g_have_hours) { g_hours_per_day = v; g_have_hours = 1; }
        } else if (strcmp(fields[1], "night_fatigue_permille") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v) || v < 0)
                bad_row(rules_path, lineno, "night_fatigue_permille");
            if (!g_have_night_fatigue) {
                g_night_fatigue_permille = v; g_have_night_fatigue = 1;
            }
        /* end daynight patch */
        } else if (strcmp(fields[1], "hp_max") == 0) {
            int v;
            if (nf != 4 || !parse_int(fields[3], &v))
                bad_row(rules_path, lineno, "hp_max");
            SheetHp *sr = sheet_find_or_add(fields[2]);
            sr->hp_max = v;
            sr->has_hp_max = 1;
        /* pet patch */
        } else if (strcmp(fields[1], "bond_cap") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v) || v < 0)
                bad_row(rules_path, lineno, "bond_cap");
            if (!g_have_bond_cap) {
                g_bond_cap = v;
                g_have_bond_cap = 1;
            }
        /* end pet patch */
        }
        /* other RULE kinds are ignored here */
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
            (void)sx; (void)sy;
            int idx = unit_find_or_add(fields[1]);
            Unit *u = &units[idx];
            snprintf(u->seat, sizeof u->seat, "%s", fields[2]);
            snprintf(u->sheet, sizeof u->sheet, "%s", fields[3]);
            u->has_spawn = 1;
            u->hunger = 0;
            u->thirst = 0;
            u->fatigue = 0;
            /* daynight patch */
            u->fatigue_permille = 0;
            /* end daynight patch */
            const SheetHp *sr = sheet_find(u->sheet);
            u->hp = (sr && sr->has_hp_max) ? sr->hp_max : 0;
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
            (void)turn_no;
            have_turn = 1;
            snprintf(current_seat, sizeof current_seat, "%s", fields[2]);
            /* daynight patch: this TURN is counted first, so the
             * first TURN row is counter 1 / hour 1 (morning); night
             * status for fatigue is the clock at this counter. */
            turn_counter++;
            {
                int night_now = clock_is_night_at(turn_counter);
                for (size_t i = 0; i < nunits; i++) {
                    Unit *u = &units[i];
                    if (u->has_spawn &&
                        strcmp(u->seat, fields[2]) == 0) {
                        u->hunger++;
                        u->thirst++;
                        u->fatigue_permille += night_now
                            ? g_night_fatigue_permille : 1000;
                        u->fatigue = display_fatigue(u);
                    }
                }
            }
            /* end daynight patch */
        } else if (strcmp(fields[0], "EFFECT") == 0) {
            int hp_delta, mp_delta, turns_left;
            if (nf < 7 || !parse_int(fields[3], &hp_delta) ||
                !parse_int(fields[4], &mp_delta) ||
                !parse_int(fields[6], &turns_left))
                bad_row(ledger_path, lineno, "EFFECT");
            (void)mp_delta; (void)turns_left;
            int idx = unit_find_or_add(fields[1]);
            Unit *u = &units[idx];
            u->hp += hp_delta;
            const SheetHp *sr = sheet_find(u->sheet);
            if (sr && sr->has_hp_max && u->hp > sr->hp_max)
                u->hp = sr->hp_max;
        } else if (strcmp(fields[0], "HARVEST") == 0) {
            int fx, fy, qty;
            if (nf < 5 || !parse_pair(fields[2], &fx, &fy) ||
                !parse_int(fields[4], &qty))
                bad_row(ledger_path, lineno, "HARVEST");
            (void)fx; (void)fy;
            int idx = unit_find(fields[1]);
            if (idx >= 0 && units[idx].has_spawn)
                inv_add(units[idx].seat, fields[3], qty);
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
        } else if (strcmp(fields[0], "SLEEP") == 0) {
            if (nf < 2)
                bad_row(ledger_path, lineno, "SLEEP");
            int idx = unit_find_or_add(fields[1]);
            if (units[idx].has_spawn) {
                units[idx].fatigue = 0;
                /* daynight patch: reset the permille accumulator */
                units[idx].fatigue_permille = 0;
                /* end daynight patch */
            }
        } else if (strcmp(fields[0], "PETCARE") == 0) {
            if (nf < 4)
                bad_row(ledger_path, lineno, "PETCARE");
            if (strcmp(fields[3], "feed") == 0) {
                int idx = unit_find(fields[1]);
                if (idx >= 0 && units[idx].has_spawn)
                    inv_add(units[idx].seat, "food", -1);
            }
        } else if (strcmp(fields[0], "BOND") == 0) {
            /* pet patch: BOND | <unit> | <delta> | <source> */
            int delta;
            if (nf != 4 || !parse_int(fields[2], &delta) ||
                !valid_token(fields[3]))
                bad_row(ledger_path, lineno, "BOND");
            int idx = unit_find_or_add(fields[1]);
            units[idx].bond += delta;
            if (strncmp(fields[3], "care-", 5) == 0)
                units[idx].cares++;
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
            if (strcmp(give.kind, "item") == 0) {
                inv_add(fields[2], give.id, -give.qty);
                inv_add(fields[3], give.id, give.qty);
            }
            if (strcmp(want.kind, "item") == 0) {
                inv_add(fields[3], want.id, -want.qty);
                inv_add(fields[2], want.id, want.qty);
            }
        }
        /* SEAT, PASS, MOVE and other rows carry no life state here. */
    }
    fclose(f);

    /* --- drain: pure derivation list, no unit checks --- */
    if (vop == V_DRAIN) {
        for (size_t i = 0; i < nunits; i++) {
            Unit *u = &units[i];
            if (!u->has_spawn || u->dead ||
                strcmp(u->seat, word1) != 0)
                continue;
            int s, p, e, n;
            severe_flags(u, &s, &p, &e, &n);
            if (n == 0)
                continue;
            /* pet patch: neglect weakens, never kills -- a need can
             * never take hp below 1 (combat still kills). */
            int room = u->hp - 1;
            if (room < 0)
                room = 0;
            int delta = -(n < room ? n : room);
            if (delta == 0)
                continue;
            /* end pet patch */
            char reasons[64];
            reasons[0] = '\0';
            if (s)
                snprintf(reasons + strlen(reasons),
                         sizeof reasons - strlen(reasons), "%sstarving",
                         reasons[0] ? "," : "");
            if (p)
                snprintf(reasons + strlen(reasons),
                         sizeof reasons - strlen(reasons), "%sparched",
                         reasons[0] ? "," : "");
            if (e)
                snprintf(reasons + strlen(reasons),
                         sizeof reasons - strlen(reasons), "%sexhausted",
                         reasons[0] ? "," : "");
            printf("DRAIN | %s | %d | %s\n", u->name, delta, reasons);
        }
        return 0;
    }

    /* --- needs: NOUNIT only (dead allowed) --- */
    int mi = unit_find(unit_name);
    if (mi < 0 || !units[mi].has_spawn)
        return refuse("NOUNIT");
    Unit *me = &units[mi];

    if (vop == V_NEEDS) {
        int s, p, e, n;
        severe_flags(me, &s, &p, &e, &n);
        (void)s; (void)p; (void)e;
        /* daynight patch: hour/night tokens after fatigue;
         * displayed fatigue = fatigue_permille/1000. */
        printf("NEEDS | %s | hunger=%d | thirst=%d | fatigue=%d | "
               "hour=%d | night=%d | cond=%s | drain_next=%d | "
               "mood=%s| bond=%d\n",
               unit_name, me->hunger, me->thirst,
               display_fatigue(me),
               clock_hour_at(turn_counter),
               clock_is_night_at(turn_counter),
               cond_of(me), n, mood_of(me), unit_bond(me));
        /* end daynight patch */
        return 0;
    }

    /* --- common prefix for eat/drink/sleep: DEAD -> NOTURN --- */
    if (me->dead)
        return refuse("DEAD");
    if (!have_turn || strcmp(me->seat, current_seat) != 0)
        return refuse("NOTURN");

    if (vop == V_EAT) {
        if (inv_get(me->seat, word1) < 1)
            return refuse("NOITEM");
        printf("OK | %s eats %s | hunger=0 | heal=%d\n",
               unit_name, word1, heal_capped(me, g_eat_heal));
        return 0;
    }
    if (vop == V_DRINK) {
        printf("OK | %s drinks | thirst=0 | heal=%d\n",
               unit_name, heal_capped(me, g_drink_heal));
        return 0;
    }
    /* sleep: bonus = min(cap, fatigue/divisor);
     * raw = min(cap, sleep_heal + bonus); then hp-missing cap. */
    {
        /* daynight patch: divisor uses DISPLAYED fatigue
         * (fatigue_permille/1000, integer division) as before. */
        int bonus = g_sleep_per_fatigue > 0
                    ? display_fatigue(me) / g_sleep_per_fatigue : 0;
        /* end daynight patch */
        if (bonus > g_sleep_cap)
            bonus = g_sleep_cap;
        int raw = g_sleep_heal + bonus;
        if (raw > g_sleep_cap)
            raw = g_sleep_cap;
        printf("OK | %s sleeps | fatigue=0 | heal=%d\n",
               unit_name, heal_capped(me, raw));
        return 0;
    }
}
