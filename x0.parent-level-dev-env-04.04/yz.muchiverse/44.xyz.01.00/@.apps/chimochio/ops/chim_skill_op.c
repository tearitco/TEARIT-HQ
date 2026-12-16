/*
 * chim_skill_op -- validate one Chimochio skill cast against rules+ledger.
 *
 * Usage: chim_skill_op <rules.pdl> <ledger.pdl> <unit> <skill> <tx> <ty>
 *
 * GAME CONVENTION (catalogue section 2, Chim. Mechanics Catalogue
 * 2026-12-15): a named skill verb, LEGAL iff MP/cooldown/turn derived
 * from the ledger. This op only validates; it appends nothing. On
 * success the caller appends the SKILL row (and an EFFECT row via the
 * effect op / event page). HP/MP are DERIVED by replay in file order;
 * there is no state file (no-ghost-data standard).
 *
 * Parsing approach copied from @.apps/chimochio/ops/chim_move_op.c and
 * chim_capture_op.c (trim / split_fields on '|' / parse_int /
 * parse_pair / first-match RULE lookup / refuse() / die2() exit-2).
 *
 * Rules file rows:
 *   RULE | skill   | <name> | cost_mp=<n> | cd=<n> | range=<n> |
 *        power=<n> | kind=<damage|heal>     (fields exactly in this order)
 * xp patch: optional field 8 (fields[8], nf=9): | lv=<n> (1..99). Absent
 *   (legacy nf=8 rows, e.g. live bolt/mend) means lv=1 (no gate). Field 8
 *   present but not lv=<int in 1..99> is a malformed row: stderr, exit 2.
 *   RULE | mp_max  | <sheet> | <n>
 *   RULE | hp_max  | <sheet> | <n>
 *   RULE | mp_start| <sheet> | <n>          (optional; default mp_max)
 *   RULE | mp_regen| <n>                    (global; default 0, first wins)
 *
 * Ledger rows (pipe-separated, fields trimmed):
 *   SEAT    | P<n> | <quadrant> | <kind> | <name>
 *   SPAWN   | <unit> | P<n> | <sheet> | <charIndex> | <x> | <y>
 *   TURN    | <n> | P<n> | <t_ms>
 *   MOVE    | <unit> | <x0>,<y0> | <x1>,<y1> | cost | <n> | path | <...>
 *   CAPTURE | <unit> | takes | <unit> | <x>,<y>   (target is DEAD)
 *   SKILL   | <unit> | <skill> | target | <x>,<y> | mp_after | <n> |
 *           cd_until | <turn>
 *   EFFECT  | <unit> | <kind> | <hp_delta> | <mp_delta> | <buff> |
 *           <turns_left>                            (buff ignored in v1)
 * xp patch: LEVEL | <unit> | <lv>  (lv 1..99; malformed row: exit 2)
 *   PASS    | P<n>
 *
 * Derivation (replay in file order):
 *   unit position = target of last MOVE row, else its SPAWN
 *   dead units    = units named as CAPTURE target (field 3)
 *   current turn/seat = last TURN row
 *   HP at SPAWN = hp_max (sheet RULE); MP at SPAWN = mp_start if the
 *     sheet has one, else mp_max. A unit with no EFFECT rows therefore
 *     starts at hp_max / (mp_start or mp_max).
 *   On a TURN row for seat S, every spawned unit of S gains mp_regen
 *     MP (capped at mp_max) -- EXCEPT at the first TURN row of its seat
 *     seen since its SPAWN: mp_start is defined as the unit's MP at
 *     the opening of its first seat turn, so regen starts at the NEXT
 *     own-turn opening. (Fixture arithmetic: mp_start=5, cast cost 3
 *     on turn 1 -> mp_after=2; turn-3 opening grants +1 -> 3.)
 *   On a SKILL row: deduct the skill RULE cost from the caster's MP
 *     (or take mp_after from the row if the skill has no RULE row)
 *     and set cooldown-until for (unit,skill) from the row's cd_until.
 *   On an EFFECT row: add hp_delta/mp_delta (upper-clamped to maxes).
 *   Target unit = spawned, non-dead unit whose derived position is
 *     exactly (tx,ty). v1 skills (damage/heal) REQUIRE a unit there.
 * xp patch: caster level = last LEVEL row for the unit in file order,
 *   default 1 when no LEVEL row exists.
 *
 * Checks, in order (first failure wins; prints "REFUSE | <CODE>", exit 3):
 *   NOUNIT    caster has no SPAWN row
 *   DEAD      caster is a CAPTURE target
 *   NOTURN    caster seat != last TURN seat (incl. no TURN row at all)
 *   NOSKILL   no RULE | skill | <skill> | ... row
 * xp patch: LEVEL   derived caster level < skill lv= gate; prints
 *   "REFUSE | LEVEL | need=<lv> have=<derived>", exit 3. Placed right
 *   after NOSKILL (before NORULE): the skill exists but has not been
 *   learned yet at this level -- a skill-availability failure, like
 *   NOSKILL, not a sheet/range/mana failure.
 *   NORULE    caster sheet lacks mp_max or hp_max RULE row
 *   NORANGE   Manhattan(caster -> (tx,ty)) > skill range
 *   NOUNITAT  no spawned, living unit at (tx,ty)
 *   FRIENDLY  heal on an enemy seat, or damage on caster's own seat
 *   NOMANA    derived MP < cost_mp
 *   COOLDOWN  current turn number < cd_until for this unit+skill
 *
 * Success: prints "OK | <unit> casts <skill> on <target-unit> |
 * power=<n> | mp_after=<mp-cost>", exit 0.
 * Usage / file / malformed-row errors: message to stderr, exit 2.
 */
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
    int spawn_x, spawn_y;
    int x, y;              /* derived current position */
    int has_spawn;
    int has_move;
    int dead;
    int hp, mp;
    int own_turns_seen;    /* TURN rows of own seat since SPAWN */
    /* xp patch start */ int level; /* derived level, default 1 */ /* xp patch end */
} Unit;

typedef struct {
    char name[NAME_CAP];
    int cost_mp, cd, range, power;
    int is_heal;           /* 0 = damage, 1 = heal */
    /* xp patch start */ int req_level; /* lv= gate, default 1 */ /* xp patch end */
} Skill;

typedef struct {
    char sheet[NAME_CAP];
    int mp_max, hp_max, mp_start;
    int has_mp_max, has_hp_max, has_mp_start;
} SheetRule;

typedef struct {
    char unit[NAME_CAP];
    char skill[NAME_CAP];
    int until;
} Cooldown;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_skill_op: %s: %s\n", path, msg);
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

/* Trim leading/trailing blanks in place; return pointer to trimmed start. */
static char *trim(char *s)
{
    while (*s && isspace((unsigned char)*s))
        s++;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1]))
        s[--len] = '\0';
    return s;
}

/* Split a line on '|' in place; trim each field. Returns field count. */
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

/* Strict whole-string int parse. Returns 1 on success. */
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

/* Parse "<key><n>" (the cost_mp=<n> / cd=<n> / ... RULE form). */
static int parse_kv_int(const char *field, const char *key, int *out)
{
    size_t klen = strlen(key);
    if (strncmp(field, key, klen) != 0)
        return 0;
    return parse_int(field + klen, out);
}

/* Parse "<x>,<y>" (the <x0>,<y0> / <x1>,<y1> ledger form). */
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
    /* trim the two halves (fields are already trimmed as a whole) */
    return parse_int(trim(left), x) && parse_int(trim((char *)comma + 1), y);
}

/* Find or append a unit by name. Returns index. */
static int unit_find_or_add(Unit **arr, size_t *n, size_t *cap, const char *name)
{
    for (size_t i = 0; i < *n; i++)
        if (strcmp((*arr)[i].name, name) == 0)
            return (int)i;
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 16;
        *arr = xrealloc(*arr, *cap * sizeof **arr, "ledger");
    }
    Unit *u = &(*arr)[*n];
    memset(u, 0, sizeof *u);
    snprintf(u->name, sizeof u->name, "%s", name);
    /* xp patch start */ u->level = 1; /* xp patch end */
    return (int)(*n)++;
}

static int unit_find(const Unit *arr, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].name, name) == 0)
            return (int)i;
    return -1;
}

static SheetRule *sheet_find_or_add(SheetRule **arr, size_t *n, size_t *cap,
                                    const char *sheet)
{
    for (size_t i = 0; i < *n; i++)
        if (strcmp((*arr)[i].sheet, sheet) == 0)
            return &(*arr)[i];
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 16;
        *arr = xrealloc(*arr, *cap * sizeof **arr, "rules");
    }
    SheetRule *r = &(*arr)[*n];
    memset(r, 0, sizeof *r);
    snprintf(r->sheet, sizeof r->sheet, "%s", sheet);
    (*n)++;
    return r;
}

static const SheetRule *sheet_find(const SheetRule *arr, size_t n,
                                   const char *sheet)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].sheet, sheet) == 0)
            return &arr[i];
    return NULL;
}

static const Skill *skill_find(const Skill *arr, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].name, name) == 0)
            return &arr[i];
    return NULL;
}

/* Set (or replace) the cooldown-until for one unit+skill pair. */
static void cooldown_set(Cooldown **arr, size_t *n, size_t *cap,
                         const char *unit, const char *skill, int until)
{
    for (size_t i = 0; i < *n; i++)
        if (strcmp((*arr)[i].unit, unit) == 0 &&
            strcmp((*arr)[i].skill, skill) == 0) {
            (*arr)[i].until = until;
            return;
        }
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 16;
        *arr = xrealloc(*arr, *cap * sizeof **arr, "ledger");
    }
    snprintf((*arr)[*n].unit, sizeof (*arr)[*n].unit, "%s", unit);
    snprintf((*arr)[*n].skill, sizeof (*arr)[*n].skill, "%s", skill);
    (*arr)[*n].until = until;
    (*n)++;
}

static int cooldown_until(const Cooldown *arr, size_t n,
                          const char *unit, const char *skill, int *found)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].unit, unit) == 0 &&
            strcmp(arr[i].skill, skill) == 0) {
            *found = 1;
            return arr[i].until;
        }
    *found = 0;
    return 0;
}

static int refuse(const char *code)
{
    printf("REFUSE | %s\n", code);
    return 3;
}

int main(int argc, char **argv)
{
    if (argc != 7) {
        fprintf(stderr,
                "usage: chim_skill_op <rules.pdl> <ledger.pdl> "
                "<unit> <skill> <tx> <ty>\n");
        return 2;
    }
    const char *rules_path = argv[1];
    const char *ledger_path = argv[2];
    const char *unit_name = argv[3];
    const char *skill_name = argv[4];
    int tx, ty;
    if (!parse_int(argv[5], &tx) || !parse_int(argv[6], &ty)) {
        fprintf(stderr, "chim_skill_op: bad target coordinates: %s %s\n",
                argv[5], argv[6]);
        return 2;
    }

    char line[LINE_CAP];

    /* --- rules.pdl: skill / mp_max / hp_max / mp_start / mp_regen --- */
    Skill *skills = NULL;
    size_t nskills = 0, skillcap = 0;
    SheetRule *sheets = NULL;
    size_t nsheets = 0, sheetcap = 0;
    int mp_regen = 0, have_regen = 0;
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
        if (strcmp(fields[1], "skill") == 0) {
            Skill sk;
            memset(&sk, 0, sizeof sk);
            /* xp patch start: optional field 8 lv=<1..99>; absent (nf=8) = lv 1 */
            sk.req_level = 1;
            int lv_ok = (nf == 8) ||
                (nf == 9 && parse_kv_int(fields[8], "lv=", &sk.req_level) &&
                 sk.req_level >= 1 && sk.req_level <= 99);
            /* xp patch end */
            if ((nf != 8 && nf != 9) || !lv_ok ||
                !parse_kv_int(fields[3], "cost_mp=", &sk.cost_mp) ||
                !parse_kv_int(fields[4], "cd=", &sk.cd) ||
                !parse_kv_int(fields[5], "range=", &sk.range) ||
                !parse_kv_int(fields[6], "power=", &sk.power) ||
                (strcmp(fields[7], "kind=damage") != 0 &&
                 strcmp(fields[7], "kind=heal") != 0) ||
                sk.cost_mp < 0 || sk.cd < 0 || sk.range < 0 || sk.power < 0) {
                fprintf(stderr, "%s:%ld: bad skill RULE row\n",
                        rules_path, lineno);
                return 2;
            }
            snprintf(sk.name, sizeof sk.name, "%s", fields[2]);
            sk.is_heal = (strcmp(fields[7], "kind=heal") == 0);
            if (nskills == skillcap) {
                skillcap = skillcap ? skillcap * 2 : 16;
                skills = xrealloc(skills, skillcap * sizeof *skills,
                                  rules_path);
            }
            skills[nskills++] = sk;
        } else if (strcmp(fields[1], "mp_max") == 0 ||
                   strcmp(fields[1], "hp_max") == 0 ||
                   strcmp(fields[1], "mp_start") == 0) {
            int v;
            if (nf != 4 || !parse_int(fields[3], &v)) {
                fprintf(stderr, "%s:%ld: bad %s value '%s'\n",
                        rules_path, lineno, fields[1],
                        nf >= 4 ? fields[3] : "");
                return 2;
            }
            SheetRule *r = sheet_find_or_add(&sheets, &nsheets, &sheetcap,
                                             fields[2]);
            if (strcmp(fields[1], "mp_max") == 0) {
                r->mp_max = v;
                r->has_mp_max = 1;
            } else if (strcmp(fields[1], "hp_max") == 0) {
                r->hp_max = v;
                r->has_hp_max = 1;
            } else {
                r->mp_start = v;
                r->has_mp_start = 1;
            }
        } else if (strcmp(fields[1], "mp_regen") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v)) {
                fprintf(stderr, "%s:%ld: bad mp_regen value '%s'\n",
                        rules_path, lineno, nf >= 3 ? fields[2] : "");
                return 2;
            }
            if (!have_regen) {
                mp_regen = v;
                have_regen = 1;
            }
        }
        /* other RULE kinds (move_points, attack, ...) are ignored here */
    }
    fclose(f);

    /* --- ledger.pdl: replay in file order (see header derivation) --- */
    Unit *units = NULL;
    size_t nunits = 0, unitcap = 0;
    Cooldown *cds = NULL;
    size_t ncds = 0, cdcap = 0;
    char current_seat[NAME_CAP] = "";
    int current_turn = 0, have_turn = 0;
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
                !parse_int(fields[6], &sy)) {
                fprintf(stderr, "%s:%ld: bad SPAWN row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            Unit *u = &units[idx];
            snprintf(u->seat, sizeof u->seat, "%s", fields[2]);
            snprintf(u->sheet, sizeof u->sheet, "%s", fields[3]);
            u->spawn_x = sx;
            u->spawn_y = sy;
            u->has_spawn = 1;
            u->own_turns_seen = 0;
            const SheetRule *sr = sheet_find(sheets, nsheets, u->sheet);
            u->hp = (sr && sr->has_hp_max) ? sr->hp_max : 0;
            u->mp = (sr && sr->has_mp_start) ? sr->mp_start
                    : (sr && sr->has_mp_max) ? sr->mp_max : 0;
            if (!u->has_move) {
                u->x = sx;
                u->y = sy;
            }
        } else if (strcmp(fields[0], "MOVE") == 0) {
            int x1, y1;
            if (nf < 4 || !parse_pair(fields[3], &x1, &y1)) {
                fprintf(stderr, "%s:%ld: bad MOVE row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].x = x1;
            units[idx].y = y1;
            units[idx].has_move = 1;
        } else if (strcmp(fields[0], "CAPTURE") == 0) {
            int cx, cy;
            if (nf < 5 || !parse_pair(fields[4], &cx, &cy)) {
                fprintf(stderr, "%s:%ld: bad CAPTURE row\n",
                        ledger_path, lineno);
                return 2;
            }
            (void)cx; (void)cy;
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[3]);
            units[idx].dead = 1;
        /* xp patch start: LEVEL | <unit> | <lv>, last wins, default 1 */
        } else if (strcmp(fields[0], "LEVEL") == 0) {
            int lv;
            if (nf != 3 || !parse_int(fields[2], &lv) || lv < 1 || lv > 99) {
                fprintf(stderr, "%s:%ld: bad LEVEL row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].level = lv;
        /* xp patch end */
        } else if (strcmp(fields[0], "TURN") == 0) {
            int turn_no;
            if (nf < 3 || !parse_int(fields[1], &turn_no)) {
                fprintf(stderr, "%s:%ld: bad TURN row\n",
                        ledger_path, lineno);
                return 2;
            }
            snprintf(current_seat, sizeof current_seat, "%s", fields[2]);
            current_turn = turn_no;
            have_turn = 1;
            /* MP regen at own-turn opening (not the first own turn
             * since SPAWN; see header). */
            for (size_t i = 0; i < nunits; i++) {
                Unit *u = &units[i];
                if (!u->has_spawn || strcmp(u->seat, fields[2]) != 0)
                    continue;
                u->own_turns_seen++;
                if (u->own_turns_seen >= 2 && mp_regen != 0) {
                    u->mp += mp_regen;
                    const SheetRule *sr = sheet_find(sheets, nsheets,
                                                     u->sheet);
                    if (sr && sr->has_mp_max && u->mp > sr->mp_max)
                        u->mp = sr->mp_max;
                }
            }
        } else if (strcmp(fields[0], "SKILL") == 0) {
            int sx, sy, mp_after, cd_until;
            if (nf < 9 || strcmp(fields[3], "target") != 0 ||
                !parse_pair(fields[4], &sx, &sy) ||
                strcmp(fields[5], "mp_after") != 0 ||
                !parse_int(fields[6], &mp_after) ||
                strcmp(fields[7], "cd_until") != 0 ||
                !parse_int(fields[8], &cd_until)) {
                fprintf(stderr, "%s:%ld: bad SKILL row\n",
                        ledger_path, lineno);
                return 2;
            }
            (void)sx; (void)sy;
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            const Skill *sk = skill_find(skills, nskills, fields[2]);
            if (sk)
                units[idx].mp -= sk->cost_mp;
            else
                units[idx].mp = mp_after;
            cooldown_set(&cds, &ncds, &cdcap, fields[1], fields[2],
                         cd_until);
        } else if (strcmp(fields[0], "EFFECT") == 0) {
            int hp_delta, mp_delta, turns_left;
            if (nf < 7 || !parse_int(fields[3], &hp_delta) ||
                !parse_int(fields[4], &mp_delta) ||
                !parse_int(fields[6], &turns_left)) {
                fprintf(stderr, "%s:%ld: bad EFFECT row\n",
                        ledger_path, lineno);
                return 2;
            }
            (void)turns_left; /* buff duration: no v1 behaviour */
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            Unit *u = &units[idx];
            u->hp += hp_delta;
            u->mp += mp_delta;
            const SheetRule *sr = sheet_find(sheets, nsheets, u->sheet);
            if (sr && sr->has_hp_max && u->hp > sr->hp_max)
                u->hp = sr->hp_max;
            if (sr && sr->has_mp_max && u->mp > sr->mp_max)
                u->mp = sr->mp_max;
        }
        /* SEAT and PASS rows carry no state needed here. */
    }
    fclose(f);

    /* --- checks, in the specified order; first failure wins --- */
    int mi = unit_find(units, nunits, unit_name);
    if (mi < 0 || !units[mi].has_spawn)
        return refuse("NOUNIT");
    Unit *me = &units[mi];

    if (me->dead)
        return refuse("DEAD");

    if (!have_turn || strcmp(me->seat, current_seat) != 0)
        return refuse("NOTURN");

    const Skill *skill = skill_find(skills, nskills, skill_name);
    if (!skill)
        return refuse("NOSKILL");

    /* xp patch start: LEVEL gate right after NOSKILL (see header) */
    if (me->level < skill->req_level) {
        printf("REFUSE | LEVEL | need=%d have=%d\n",
               skill->req_level, me->level);
        return 3;
    }
    /* xp patch end */

    const SheetRule *sr = sheet_find(sheets, nsheets, me->sheet);
    if (!sr || !sr->has_mp_max || !sr->has_hp_max)
        return refuse("NORULE");

    long dx = (long)me->x - (long)tx;
    long dy = (long)me->y - (long)ty;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    if (dx + dy > skill->range)
        return refuse("NORANGE");

    int ti = -1;
    for (size_t i = 0; i < nunits; i++)
        if (units[i].has_spawn && !units[i].dead &&
            units[i].x == tx && units[i].y == ty) {
            ti = (int)i;
            break;
        }
    if (ti < 0)
        return refuse("NOUNITAT");
    Unit *tgt = &units[ti];

    int same_seat = (strcmp(tgt->seat, me->seat) == 0);
    if ((skill->is_heal && !same_seat) || (!skill->is_heal && same_seat))
        return refuse("FRIENDLY");

    if (me->mp < skill->cost_mp)
        return refuse("NOMANA");

    int have_cd = 0;
    int cd_until = cooldown_until(cds, ncds, unit_name, skill_name, &have_cd);
    if (have_cd && current_turn < cd_until)
        return refuse("COOLDOWN");

    printf("OK | %s casts %s on %s | power=%d | mp_after=%d\n",
           unit_name, skill_name, tgt->name, skill->power,
           me->mp - skill->cost_mp);

    free(cds);
    free(units);
    free(sheets);
    free(skills);
    return 0;
}
