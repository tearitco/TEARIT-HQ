/*
 * chim_pet_op -- Chimochio pet/companion validator + derivation op.
 * Pieces are pets/companions, not tamagotchis: neglect weakens, never
 * kills (needs can never take hp below 1; combat still kills).
 *
 * Usage: chim_pet_op <rules.pdl> <ledger.pdl> <verb> [args]
 *   mood <unit>          NOUNIT only (dead allowed)
 *   bond <unit>          NOUNIT only (dead allowed)
 *   care <unit> <kind>   kind in {feed, clean, train, play}
 *
 * VALIDATE / DERIVE ONLY: this op appends NOTHING to any file.
 * The caller (chim_play_op care patch) appends on OK:
 *   BOND | <unit> | +1 | care-<kind>
 * (the cap is enforced by derivation: at the cap the row is still OK
 * and bond_after=cap -- documented; the raw sum then stays above the
 * cap but every read clamps it).
 *
 * Replay mirrors chim_life_op.c (same needs/daynight/mood derivation;
 * the two ops are kept in sync by hand -- no shared lib in this app).
 * It replays only the rows mood/bond/care need, in file order:
 *   SPAWN, CAPTURE, REVIVE, TURN, EFFECT, EAT, DRINK, SLEEP, BOND.
 * Other rows are ignored.
 *
 * RULE rows read (first match wins; every matching row is validated,
 * malformed => stderr exit 2):
 *   RULE | hunger_line | <n>             [3]
 *   RULE | starving_line | <n>           [5]
 *   RULE | tired_line | <n>              [4]
 *   RULE | exhausted_line | <n>          [7]
 *   RULE | hours_per_day | 12|24         [12; other => exit 2]
 *   RULE | night_fatigue_permille | <n>  [1150, >= 0]
 *   RULE | hp_max | <sheet> | <n>
 *   RULE | bond_cap | <n>                [100, >= 0]
 *
 * LEDGER rows read:
 *   SPAWN | <unit> | <seat> | <sheet> | <char> | <x> | <y>
 *   CAPTURE | ... | <target> | <x>,<y>          (target dead)
 *   REVIVE | <target> | by | <unit>             (un-dead)
 *   TURN | <n> | <seat> | <ms>                  (own-seat units: needs++)
 *   EFFECT | <unit> | <kind> | <hpdelta> | <mp> | <dur> | <turns>
 *   EAT | <unit> | <item> / DRINK | <unit> / SLEEP | <unit>
 *   BOND | <unit> | <delta> | <source>
 *     delta signed int, source nonempty token; malformed => exit 2.
 *     raw sum floored at 0, capped at bond_cap when read. A source
 *     starting with "care-" counts as a care (cares=<n>).
 *
 * MOOD: sick if hp<=1; else sad if severe>=2; else happy if hunger==0
 * && thirst==0 && fatigue==0; else ok.
 *
 * OUTPUT (exit 0):
 *   mood: PET | <unit> | mood=<word> | bond=<n> | hunger=<n> |
 *         thirst=<n> | fatigue=<n>
 *   bond: BOND | <unit> | bond=<n> | cap=<n> | cares=<n>
 *   care: OK | <unit> cared (<kind>) | bond_after=<n>
 *
 * REFUSE (prints "REFUSE | <CODE>", exit 3; first failure wins):
 *   mood/bond: NOUNIT
 *   care: NOUNIT -> DEAD -> NOTURN
 * NOUNIT = no SPAWN row for the unit; DEAD = CAPTURE target; NOTURN =
 * no TURN row yet or unit's seat != last TURN seat.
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
#define MAX_FIELDS 16

typedef struct {
    char name[NAME_CAP];
    char seat[NAME_CAP];
    char sheet[NAME_CAP];
    int has_spawn;
    int dead;
    int hunger, thirst, fatigue;
    int fatigue_permille;
    int hp;
    int bond;
    int cares;
} Unit;

typedef struct {
    char sheet[NAME_CAP];
    int hp_max;
    int has_hp_max;
} SheetHp;

static Unit *units = NULL;
static size_t nunits = 0, unitcap = 0;
static SheetHp *sheets = NULL;
static size_t nsheets = 0, sheetcap = 0;
static char current_seat[NAME_CAP] = "";
static int have_turn = 0;
static long long turn_counter = 0;

static int g_hunger_line = 3, g_starving_line = 5;
static int g_tired_line = 4, g_exhausted_line = 7;
static int g_hours_per_day = 12, g_night_fatigue_permille = 1150;
static int g_have_hunger = 0, g_have_starving = 0;
static int g_have_tired = 0, g_have_exhausted = 0;
static int g_have_hours = 0, g_have_night_fatigue = 0;
static int g_bond_cap = 100, g_have_bond_cap = 0;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_pet_op: %s: %s\n", path, msg);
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

static int refuse(const char *code)
{
    printf("REFUSE | %s\n", code);
    return 3;
}

static void bad_row(const char *path, long lineno, const char *what)
{
    fprintf(stderr, "chim_pet_op: %s:%ld: bad %s row\n", path, lineno, what);
    exit(2);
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

static void severe_flags(const Unit *u, int *starving, int *parched,
                         int *exhausted, int *n)
{
    *starving = u->hunger >= g_starving_line;
    *parched = u->thirst >= g_starving_line;
    *exhausted = (long long)u->fatigue_permille >=
                 (long long)g_exhausted_line * 1000LL;
    *n = (*starving ? 1 : 0) + (*parched ? 1 : 0) +
         (*exhausted ? 1 : 0);
}

static int unit_bond(const Unit *u)
{
    int b = u->bond;
    if (b < 0)
        b = 0;
    if (b > g_bond_cap)
        b = g_bond_cap;
    return b;
}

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

static void usage(void)
{
    fprintf(stderr,
            "usage: chim_pet_op <rules.pdl> <ledger.pdl> "
            "mood <unit> | bond <unit> |\n"
            "       care <unit> <kind>   (kind: feed, clean, train, play)\n");
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        usage();
        return 2;
    }
    const char *rules_path = argv[1];
    const char *ledger_path = argv[2];
    const char *verb = argv[3];

    enum { V_MOOD, V_BOND, V_CARE } vop;
    const char *unit_name = NULL;
    const char *kind = NULL;

    if (strcmp(verb, "mood") == 0 || strcmp(verb, "bond") == 0) {
        if (argc != 5) {
            usage();
            return 2;
        }
        unit_name = argv[4];
        vop = strcmp(verb, "mood") == 0 ? V_MOOD : V_BOND;
    } else if (strcmp(verb, "care") == 0) {
        if (argc != 6) {
            usage();
            return 2;
        }
        unit_name = argv[4];
        kind = argv[5];
        if (strcmp(kind, "feed") != 0 && strcmp(kind, "clean") != 0 &&
            strcmp(kind, "train") != 0 && strcmp(kind, "play") != 0) {
            usage();
            return 2;
        }
        vop = V_CARE;
    } else {
        fprintf(stderr, "chim_pet_op: unknown verb '%s'\n", verb);
        usage();
        return 2;
    }
    if (!valid_token(unit_name)) {
        fprintf(stderr, "chim_pet_op: malformed unit token '%s'\n",
                unit_name ? unit_name : "");
        return 2;
    }

    char line[LINE_CAP];

    /* --- rules.pdl --- */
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
                   strcmp(fields[1], "exhausted_line") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v) || v < 0)
                bad_row(rules_path, lineno, fields[1]);
            if (strcmp(fields[1], "tired_line") == 0) {
                if (!g_have_tired) { g_tired_line = v; g_have_tired = 1; }
            } else {
                if (!g_have_exhausted) {
                    g_exhausted_line = v;
                    g_have_exhausted = 1;
                }
            }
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
                g_night_fatigue_permille = v;
                g_have_night_fatigue = 1;
            }
        } else if (strcmp(fields[1], "hp_max") == 0) {
            int v;
            if (nf != 4 || !parse_int(fields[3], &v))
                bad_row(rules_path, lineno, "hp_max");
            SheetHp *sr = sheet_find_or_add(fields[2]);
            sr->hp_max = v;
            sr->has_hp_max = 1;
        } else if (strcmp(fields[1], "bond_cap") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v) || v < 0)
                bad_row(rules_path, lineno, "bond_cap");
            if (!g_have_bond_cap) {
                g_bond_cap = v;
                g_have_bond_cap = 1;
            }
        }
    }
    fclose(f);

    /* --- ledger.pdl replay (see header) --- */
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
            u->fatigue_permille = 0;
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
        } else if (strcmp(fields[0], "EAT") == 0) {
            if (nf < 3)
                bad_row(ledger_path, lineno, "EAT");
            int idx = unit_find_or_add(fields[1]);
            if (units[idx].has_spawn)
                units[idx].hunger = 0;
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
                units[idx].fatigue_permille = 0;
            }
        } else if (strcmp(fields[0], "BOND") == 0) {
            int delta;
            if (nf != 4 || !parse_int(fields[2], &delta) ||
                !valid_token(fields[3]))
                bad_row(ledger_path, lineno, "BOND");
            int idx = unit_find_or_add(fields[1]);
            units[idx].bond += delta;
            if (strncmp(fields[3], "care-", 5) == 0)
                units[idx].cares++;
        }
    }
    fclose(f);

    int mi = unit_find(unit_name);
    if (mi < 0 || !units[mi].has_spawn)
        return refuse("NOUNIT");
    Unit *me = &units[mi];

    if (vop == V_MOOD) {
        printf("PET | %s | mood=%s | bond=%d | hunger=%d | thirst=%d | "
               "fatigue=%d\n",
               unit_name, mood_of(me), unit_bond(me), me->hunger,
               me->thirst, display_fatigue(me));
        return 0;
    }
    if (vop == V_BOND) {
        printf("BOND | %s | bond=%d | cap=%d | cares=%d\n",
               unit_name, unit_bond(me), g_bond_cap, me->cares);
        return 0;
    }

    /* care: NOUNIT (above) -> DEAD -> NOTURN -> OK */
    if (me->dead)
        return refuse("DEAD");
    if (!have_turn || strcmp(me->seat, current_seat) != 0)
        return refuse("NOTURN");
    int after = unit_bond(me) + 1;
    if (after > g_bond_cap)
        after = g_bond_cap;
    printf("OK | %s cared (%s) | bond_after=%d\n", unit_name, kind, after);
    return 0;
}
