/*
 * chim_learn_op -- Chimochio offline policy improvement from finished
 * match ledgers: DERIVE ONLY.
 *
 * Usage: chim_learn_op <persons.pdl> <out.pdl> <ledger1> [ledger2 ...]
 *
 * Build: gcc -std=c11 -Wall -Wextra -O2 -o chim_learn_op chim_learn_op.c
 *
 * DERIVE ONLY: <persons.pdl> and the ledgers are only read. The op
 * writes exactly one file, <out.pdl> (atomically: "<out>.tmp" then
 * rename in the same directory), and prints a table on stdout.
 *
 * WHAT IT LEARNS (owner model, documented fully):
 *   The ledgers record WHO won (RESULT) and what the seats' units DID
 *   (CAPTURE, SKILL, MOVE, PASS, EFFECT, CHEST, SUMMON, HARVEST, EAT,
 *   DRINK, SLEEP, DEFEND, ...), but they do NOT record which
 *   personality a seat played: there is no seat->personality fact in
 *   the ledger (same finding as chim_ladder_op). So this op learns ONE
 *   shared weight vector over the brain_op features from the aggregate
 *   outcome signal, and appends it as a new personality block named
 *   `learned`:
 *
 *     WEIGHT | learned | <feature> | <weight>   (clamped -50..50)
 *
 *   Reward per match: the RESULT winner's seat gets +1, every other
 *   seat -1, a draw 0 for every seat (the seat is the token in RESULT
 *   field 2, compared with SEAT field 1, as in chim_ladder_op).
 *
 *   Each seat's feature value is a PROXY summed from its ledger rows,
 *   because a ledger has no ACT lines and no per-line feature values
 *   (brain_op scores `feature=value` pairs on legal ACT lines; those
 *   are never written to a ledger). The proxy table (feature -> row
 *   evidence -> value per row):
 *
 *     cap_value      CAPTURE by one of the seat's units          +100
 *     banker_cap     CAPTURE whose target name contains
 *                    "banker" (also counted in cap_value)       +100
 *     king_cap       CAPTURE whose target contains "king" or
 *                    "queen" (also counted in cap_value)        +100
 *     dmg            EFFECT kind=damage on one of the seat's
 *                    units: value is -hp_delta (damage taken
 *                    stands in for fighting; no caster field
 *                    exists so "dealt" is not derivable)       -hp_delta
 *     heal           EFFECT kind=heal on a seat's unit: hp_delta  +hp_delta
 *     dist_improve   MOVE by a seat's unit                         +10
 *     threat         SKILL cast by a seat's unit                   +30
 *     pass_penalty   PASS of a seat                               -50
 *     hunger_relief  EAT row                                     +30
 *     thirst_relief  DRINK row                                   +30
 *     energy_relief  SLEEP row                                   +30
 *     threat_blocked DEFEND row                                  +40
 *     loyalty_drop   EFFECT kind=loyalty on a seat's unit         +10
 *     chest_open     CHEST row                                   +60
 *     summon_value   SUMMON row                                  +80
 *     cap_setup      HARVEST row, value is per*qty (gathered
 *                    resources are the setup for captures; the
 *                    ledger has no "capture setup" row)          +50*qty
 *
 *   Unit rows are attributed to the seat of that unit's LAST SPAWN row
 *   (chim_stats_op / chim_xp_op precedent; rows for a unit with no
 *   SPAWN row count nowhere). PASS names a seat directly. Rows are
 *   folded at the end of the ledger, so file order of SPAWN vs action
 *   rows does not matter.
 *
 *   Aggregation (integer math):
 *     contribution[f] = sum over usable matches m, seats s:
 *                         sign(m, s) * raw[m][s][f]
 *       sign = +1 if s is the RESULT winner, -1 for every other seat,
 *              0 for every seat of a draw (draws add no policy signal
 *              but still count as matches and as row evidence).
 *     weight[f] = clamp( round(contribution[f] * learn_rate_permille
 *                              / 1000), -50, +50 )
 *       round = half away from zero, computed in __int128 so no input
 *       can overflow before the clamp.
 *   This is the task formula with `feature_mean` replaced by the
 *   per-seat proxy SUM: a ledger has no per-ACT-line feature means to
 *   average, and the proxy table already gives per-row values.
 *
 * CONFIG RULES (read from <persons.pdl>, the only config input; other
 * RULE rows are ignored and unvalidated; LAST row wins for each key):
 *   RULE | learn_rate_permille | <n>       default 500; 0..100000
 *   RULE | learn_feature | <feature> | <n>  replaces that feature's
 *                                         per-row proxy value
 *   A malformed row of either kind (wrong field count, non-integer,
 *   rate out of range, unknown feature name) -> stderr + exit 2.
 *
 * INPUT:
 *   persons.pdl: WEIGHT | <pers> | <feature> | <integer>  and RULE rows
 *     above. A malformed WEIGHT row (nf != 4, empty name/feature, a
 *     non-integer weight, or a name too long) -> stderr + exit 2.
 *     Every other line is copied verbatim to <out.pdl>.
 *   ledger.pdl (each): the counted rows are validated exactly like
 *     chim_stats_op.c (SEAT, SPAWN, TURN, PASS, MOVE, CAPTURE, REVIVE,
 *     SKILL, EFFECT, XP, LEVEL, RESULT) plus the proxy rows DEFEND,
 *     HARVEST, EAT, DRINK, SLEEP, CHEST, SUMMON. RESULT is the exact
 *     form `RESULT | winner | P<n>|draw | turns | <int>=0.. |
 *     captures | <text>`. Other rows are ignored, unvalidated.
 *
 * SKIP POLICY (documented): a ledger that cannot be used is skipped
 * with ONE stderr line and the run continues with the rest:
 *   chim_learn_op: SKIP | <ledger> | NOOPEN|NORESULT|BAD
 *     NOOPEN   the file cannot be opened
 *     NORESULT no RESULT row (unfinished match)
 *     BAD      a malformed counted row, duplicate SEAT/RESULT, a
 *              RESULT winner that names no seat, too many seats
 * No ledgers at all, or every ledger skipped -> stderr + exit 2
 * (no output file is created).
 *
 * OUTPUT (<out.pdl>): every persons line verbatim, then:
 *   # learned block (chim_learn_op <YYYY-MM-DD>): from <n> matches, win-rate <x>%
 *   WEIGHT | learned | <feature> | <weight>    (features with rows>0)
 * The date is the run date in UTC; SOURCE_DATE_EPOCH (if set and
 * numeric) pins it, so the projection regenerates byte-for-byte.
 * Refused (exit 2) if the persons WEIGHT rows plus the learned rows
 * would exceed brain_op's 64-row bound.
 *
 * STDOUT (table order = the proxy table order):
 *   LEARNED | <feature> | rows=<n> | weight=<n>
 *   SUMMARY | matches=<n> | winners=<n> | rate=<pct>
 * rows = counted ledger rows of that feature's evidence kind across
 * all usable matches (draws included); winners = decisive matches;
 * rate = winners*100/matches (integer, truncated).
 *
 * Exit codes: 0 ok, 2 usage / io / malformed persons / no usable
 * ledger.
 *
 * Parsing style copied from chim_stats_op.c / chim_ladder_op.c
 * (trim / split_fields on '|' / parse helpers / exit-2 errors).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <time.h>

#define LINE_CAP 8192
#define NAME_CAP 256
#define MAX_FIELDS 32
#define MAX_FEATURES 64
#define MAX_SEATS 16
#define DEFAULT_RATE_PERMILLE 500
#define RATE_MAX 100000
#define WEIGHT_CLAMP 50
#define BRAIN_WEIGHT_BOUND 64

/* One proxy event per feature. */
enum {
    EV_CAPTURE,
    EV_CAPTURE_BANKER,
    EV_CAPTURE_KING,
    EV_EFFECT_DMG,
    EV_EFFECT_HEAL,
    EV_MOVE,
    EV_SKILL,
    EV_PASS,
    EV_EAT,
    EV_DRINK,
    EV_SLEEP,
    EV_DEFEND,
    EV_LOYALTY,
    EV_CHEST,
    EV_SUMMON,
    EV_HARVEST
};

typedef struct {
    const char *name;
    int ev;
    long long per;
} Feature;

static const Feature PROXY_TABLE[] = {
    { "cap_value",      EV_CAPTURE,       100 },
    { "banker_cap",     EV_CAPTURE_BANKER, 100 },
    { "king_cap",       EV_CAPTURE_KING,   100 },
    { "dmg",            EV_EFFECT_DMG,      1 },
    { "heal",           EV_EFFECT_HEAL,     1 },
    { "dist_improve",   EV_MOVE,           10 },
    { "threat",         EV_SKILL,          30 },
    { "pass_penalty",   EV_PASS,          -50 },
    { "hunger_relief",  EV_EAT,            30 },
    { "thirst_relief",  EV_DRINK,          30 },
    { "energy_relief",  EV_SLEEP,          30 },
    { "threat_blocked", EV_DEFEND,         40 },
    { "loyalty_drop",   EV_LOYALTY,        10 },
    { "chest_open",     EV_CHEST,          60 },
    { "summon_value",   EV_SUMMON,         80 },
    { "cap_setup",      EV_HARVEST,        50 }
};

#define PROXY_COUNT ((int)(sizeof PROXY_TABLE / sizeof PROXY_TABLE[0]))

static Feature feats[MAX_FEATURES];
static int nfeats;

typedef struct {
    char name[NAME_CAP];
    char seat[NAME_CAP];
    long long feat[MAX_FEATURES];
} Unit;

typedef struct {
    char seat[MAX_SEATS][NAME_CAP];
    int nseats;
    Unit *units;
    size_t nunits, unitcap;
    char winner[NAME_CAP];
    int is_draw;
    int has_result;
    long long raw[MAX_SEATS][MAX_FEATURES];
    long long rows[MAX_FEATURES];
    long long pass[MAX_SEATS];
} Match;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_learn_op: %s: %s\n", path, msg);
    exit(2);
}

static void *xrealloc(void *p, size_t n, const char *what)
{
    void *q = realloc(p, n);
    if (!q)
        die2(what, "out of memory");
    return q;
}

static char *xstrdup(const char *s, const char *what)
{
    size_t len = strlen(s) + 1;
    char *p = xrealloc(NULL, len, what);
    memcpy(p, s, len);
    return p;
}

static char *trim(char *s)
{
    size_t len;
    while (*s && isspace((unsigned char)*s))
        s++;
    len = strlen(s);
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

static int parse_ll(const char *s, long long *out)
{
    char *end = NULL;
    long long v;
    if (!s || !*s)
        return 0;
    v = strtoll(s, &end, 10);
    if (end == s || *end != '\0')
        return 0;
    *out = v;
    return 1;
}

static int parse_int(const char *s, int *out)
{
    long long v;
    if (!parse_ll(s, &v) || v < INT_MIN || v > INT_MAX)
        return 0;
    *out = (int)v;
    return 1;
}

static int parse_pair(const char *s, int *x, int *y)
{
    const char *comma = strchr(s, ',');
    char left[32];
    size_t llen;
    if (!comma)
        return 0;
    llen = (size_t)(comma - s);
    if (llen == 0 || llen >= sizeof left)
        return 0;
    memcpy(left, s, llen);
    left[llen] = '\0';
    return parse_int(trim(left), x) && parse_int(trim((char *)comma + 1), y);
}

static int good_name(const char *s)
{
    return s && *s && strlen(s) < NAME_CAP;
}

/* "P<n>": 'P' followed by one or more digits, nothing else (win_op). */
static int is_seat_name(const char *s)
{
    size_t i;
    if (!s || s[0] != 'P' || !s[1])
        return 0;
    for (i = 1; s[i]; i++)
        if (!isdigit((unsigned char)s[i]))
            return 0;
    return 1;
}

static int fi_by_event(int ev)
{
    int i;
    for (i = 0; i < nfeats; i++)
        if (feats[i].ev == ev)
            return i;
    return -1;
}

static int fi_by_name(const char *name)
{
    int i;
    for (i = 0; i < nfeats; i++)
        if (strcmp(feats[i].name, name) == 0)
            return i;
    return -1;
}

static int seat_find(const Match *m, const char *name)
{
    int i;
    for (i = 0; i < m->nseats; i++)
        if (strcmp(m->seat[i], name) == 0)
            return i;
    return -1;
}

static int seat_add(Match *m, const char *name)
{
    int i = seat_find(m, name);
    if (i >= 0)
        return i;
    if (m->nseats >= MAX_SEATS)
        return -1;
    snprintf(m->seat[m->nseats], NAME_CAP, "%s", name);
    return m->nseats++;
}

static Unit *unit_find_or_add(Match *m, const char *name)
{
    size_t i;
    Unit *u;
    for (i = 0; i < m->nunits; i++)
        if (strcmp(m->units[i].name, name) == 0)
            return &m->units[i];
    if (m->nunits == m->unitcap) {
        m->unitcap = m->unitcap ? m->unitcap * 2 : 16;
        m->units = xrealloc(m->units, m->unitcap * sizeof *m->units,
                            "ledger");
    }
    u = &m->units[m->nunits++];
    memset(u, 0, sizeof *u);
    snprintf(u->name, NAME_CAP, "%s", name);
    return u;
}

/* Add one piece of row evidence to a unit's proxy value. */
static void unit_add(Match *m, Unit *u, int ev, long long mult)
{
    int fi = fi_by_event(ev);
    if (fi < 0)
        return;
    u->feat[fi] += feats[fi].per * mult;
    m->rows[fi]++;
}

/* Parse one ledger. Returns NULL when usable (folded into *m), or a
 * skip code: "NOOPEN", "NORESULT", "BAD". */
static const char *parse_ledger(const char *path, Match *m)
{
    FILE *f;
    char line[LINE_CAP];
    int bad = 0;
    int lineno = 0;
    memset(m, 0, sizeof *m);
    f = fopen(path, "r");
    if (!f)
        return "NOOPEN";
    while (!bad && fgets(line, sizeof line, f)) {
        size_t len = strlen(line);
        char *fields[MAX_FIELDS];
        int nf;
        char *t;
        lineno++;
        (void)lineno;
        if (len == sizeof line - 1 && line[len - 1] != '\n' && !feof(f)) {
            bad = 1;
            break;
        }
        t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1 || nf > MAX_FIELDS) {
            bad = 1;
            break;
        }
        if (strcmp(fields[0], "SEAT") == 0) {
            if (nf < 2 || !good_name(fields[1]) ||
                seat_find(m, fields[1]) >= 0 || seat_add(m, fields[1]) < 0) {
                bad = 1;
                break;
            }
        } else if (strcmp(fields[0], "SPAWN") == 0) {
            int ci, sx, sy;
            Unit *u;
            if (nf < 7 || !good_name(fields[1]) || !good_name(fields[2]) ||
                !good_name(fields[3]) || !parse_int(fields[4], &ci) ||
                !parse_int(fields[5], &sx) || !parse_int(fields[6], &sy) ||
                seat_add(m, fields[2]) < 0) {
                bad = 1;
                break;
            }
            (void)ci;
            (void)sx;
            (void)sy;
            u = unit_find_or_add(m, fields[1]);
            snprintf(u->seat, NAME_CAP, "%s", fields[2]); /* last wins */
        } else if (strcmp(fields[0], "TURN") == 0) {
            long long n;
            if (nf < 2 || !parse_ll(fields[1], &n) || n < 0) {
                bad = 1;
                break;
            }
        } else if (strcmp(fields[0], "PASS") == 0) {
            int fi, si;
            if (nf < 2 || !good_name(fields[1]) ||
                (si = seat_add(m, fields[1])) < 0) {
                bad = 1;
                break;
            }
            m->pass[si]++;
            fi = fi_by_event(EV_PASS);
            if (fi >= 0)
                m->rows[fi]++;
        } else if (strcmp(fields[0], "MOVE") == 0) {
            int x0, y0, x1, y1;
            if (nf < 4 || !good_name(fields[1]) ||
                !parse_pair(fields[2], &x0, &y0) ||
                !parse_pair(fields[3], &x1, &y1)) {
                bad = 1;
                break;
            }
            (void)x0;
            (void)y0;
            (void)x1;
            (void)y1;
            unit_add(m, unit_find_or_add(m, fields[1]), EV_MOVE, 1);
        } else if (strcmp(fields[0], "CAPTURE") == 0) {
            int cx, cy;
            Unit *a;
            if (nf < 5 || !good_name(fields[1]) || !good_name(fields[3]) ||
                !parse_pair(fields[4], &cx, &cy)) {
                bad = 1;
                break;
            }
            (void)cx;
            (void)cy;
            a = unit_find_or_add(m, fields[1]);
            unit_add(m, a, EV_CAPTURE, 1);
            if (strstr(fields[3], "banker"))
                unit_add(m, a, EV_CAPTURE_BANKER, 1);
            if (strstr(fields[3], "king") || strstr(fields[3], "queen"))
                unit_add(m, a, EV_CAPTURE_KING, 1);
        } else if (strcmp(fields[0], "REVIVE") == 0) {
            if (nf != 4 || strcmp(fields[2], "by") != 0 ||
                !good_name(fields[1]) || !good_name(fields[3])) {
                bad = 1;
                break;
            }
        } else if (strcmp(fields[0], "SKILL") == 0) {
            if (nf < 3 || !good_name(fields[1]) || !good_name(fields[2])) {
                bad = 1;
                break;
            }
            unit_add(m, unit_find_or_add(m, fields[1]), EV_SKILL, 1);
        } else if (strcmp(fields[0], "EFFECT") == 0) {
            long long hp;
            Unit *u;
            if (nf < 4 || !good_name(fields[1]) || !*fields[2] ||
                !parse_ll(fields[3], &hp)) {
                bad = 1;
                break;
            }
            u = unit_find_or_add(m, fields[1]);
            if (strcmp(fields[2], "damage") == 0)
                unit_add(m, u, EV_EFFECT_DMG, -hp);
            else if (strcmp(fields[2], "heal") == 0)
                unit_add(m, u, EV_EFFECT_HEAL, hp);
            else if (strcmp(fields[2], "loyalty") == 0)
                unit_add(m, u, EV_LOYALTY, 1);
        } else if (strcmp(fields[0], "XP") == 0) {
            long long amt;
            if (nf != 4 || !parse_ll(fields[2], &amt) || amt < 0 ||
                !*fields[3]) {
                bad = 1;
                break;
            }
        } else if (strcmp(fields[0], "LEVEL") == 0) {
            int lv;
            if (nf != 3 || !parse_int(fields[2], &lv) ||
                lv < 1 || lv > 99) {
                bad = 1;
                break;
            }
        } else if (strcmp(fields[0], "DEFEND") == 0) {
            if (nf < 2 || !good_name(fields[1])) {
                bad = 1;
                break;
            }
            unit_add(m, unit_find_or_add(m, fields[1]), EV_DEFEND, 1);
        } else if (strcmp(fields[0], "HARVEST") == 0) {
            long long qty;
            if (nf < 5 || !good_name(fields[1]) ||
                !parse_ll(fields[4], &qty) || qty < 0) {
                bad = 1;
                break;
            }
            unit_add(m, unit_find_or_add(m, fields[1]), EV_HARVEST, qty);
        } else if (strcmp(fields[0], "EAT") == 0) {
            if (nf < 3 || !good_name(fields[1])) {
                bad = 1;
                break;
            }
            unit_add(m, unit_find_or_add(m, fields[1]), EV_EAT, 1);
        } else if (strcmp(fields[0], "DRINK") == 0) {
            if (nf < 2 || !good_name(fields[1])) {
                bad = 1;
                break;
            }
            unit_add(m, unit_find_or_add(m, fields[1]), EV_DRINK, 1);
        } else if (strcmp(fields[0], "SLEEP") == 0) {
            if (nf < 2 || !good_name(fields[1])) {
                bad = 1;
                break;
            }
            unit_add(m, unit_find_or_add(m, fields[1]), EV_SLEEP, 1);
        } else if (strcmp(fields[0], "CHEST") == 0) {
            if (nf < 2 || !good_name(fields[1])) {
                bad = 1;
                break;
            }
            unit_add(m, unit_find_or_add(m, fields[1]), EV_CHEST, 1);
        } else if (strcmp(fields[0], "SUMMON") == 0) {
            if (nf < 2 || !good_name(fields[1])) {
                bad = 1;
                break;
            }
            unit_add(m, unit_find_or_add(m, fields[1]), EV_SUMMON, 1);
        } else if (strcmp(fields[0], "RESULT") == 0) {
            int turns;
            if (m->has_result || nf != 7 ||
                strcmp(fields[1], "winner") != 0 ||
                !good_name(fields[2]) ||
                (strcmp(fields[2], "draw") != 0 &&
                 !is_seat_name(fields[2])) ||
                strcmp(fields[3], "turns") != 0 ||
                !parse_int(fields[4], &turns) || turns < 0 ||
                strcmp(fields[5], "captures") != 0 || !*fields[6]) {
                bad = 1;
                break;
            }
            m->has_result = 1;
            m->is_draw = (strcmp(fields[2], "draw") == 0);
            snprintf(m->winner, NAME_CAP, "%s", fields[2]);
        }
        /* all other rows ignored, unvalidated */
    }
    if (ferror(f))
        bad = 1;
    fclose(f);
    if (bad)
        return "BAD";
    if (!m->has_result)
        return "NORESULT";
    if (!m->is_draw && seat_find(m, m->winner) < 0)
        return "BAD";
    /* Fold unit evidence into its (last SPAWN) seat. */
    {
        size_t k;
        int f2;
        for (k = 0; k < m->nunits; k++) {
            Unit *u = &m->units[k];
            int si = seat_find(m, u->seat);
            if (si < 0)
                continue;
            for (f2 = 0; f2 < nfeats; f2++)
                m->raw[si][f2] += u->feat[f2];
        }
    }
    /* Fold PASS evidence (a PASS names a seat directly). */
    {
        int fi = fi_by_event(EV_PASS);
        int i;
        if (fi >= 0)
            for (i = 0; i < m->nseats; i++)
                m->raw[i][fi] += m->pass[i] * feats[fi].per;
    }
    return NULL;
}

/* Half away from zero, then clamp; computed in __int128. */
static long long learn_weight(long long contribution, long long rate)
{
    __int128 num = (__int128)contribution * (__int128)rate;
    __int128 r;
    if (num >= 0)
        r = (num + 500) / 1000;
    else
        r = -((-num + 500) / 1000);
    if (r > WEIGHT_CLAMP)
        r = WEIGHT_CLAMP;
    if (r < -WEIGHT_CLAMP)
        r = -WEIGHT_CLAMP;
    return (long long)r;
}

int main(int argc, char **argv)
{
    const char *persons_path, *out_path;
    char line[LINE_CAP];
    char **plines = NULL;
    size_t nplines = 0, plcap = 0;
    long long rate = DEFAULT_RATE_PERMILLE;
    long long nweight_rows = 0;
    long long contribution[MAX_FEATURES];
    long long rows_total[MAX_FEATURES];
    long long weight[MAX_FEATURES];
    long long matches = 0, winners = 0;
    int i, f;
    int nledgers, nskipped = 0;
    FILE *in;

    if (argc < 4) {
        fprintf(stderr, "usage: chim_learn_op <persons.pdl> <out.pdl> "
                        "<ledger1> [ledger2 ...]\n");
        return 2;
    }
    persons_path = argv[1];
    out_path = argv[2];
    nledgers = argc - 3;

    nfeats = PROXY_COUNT;
    for (i = 0; i < nfeats; i++)
        feats[i] = PROXY_TABLE[i];

    /* --- persons.pdl: validate WEIGHT rows, read RULE rows, keep lines --- */
    in = fopen(persons_path, "r");
    if (!in)
        die2(persons_path, "cannot open (missing?)");
    while (fgets(line, sizeof line, in)) {
        size_t len = strlen(line);
        char buf[LINE_CAP];
        char *t;
        char *fields[MAX_FIELDS];
        int nf;
        if (len == sizeof line - 1 && line[len - 1] != '\n' && !feof(in))
            die2(persons_path, "line too long");
        {
            size_t sl = len;
            while (sl > 0 && (line[sl - 1] == '\n' || line[sl - 1] == '\r'))
                line[--sl] = '\0';
            if (nplines == plcap) {
                plcap = plcap ? plcap * 2 : 64;
                plines = xrealloc(plines, plcap * sizeof *plines,
                                  persons_path);
            }
            plines[nplines++] = xstrdup(line, persons_path);
        }
        snprintf(buf, sizeof buf, "%s", line);
        t = trim(buf);
        if (*t == '\0' || *t == '#')
            continue;
        nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1 || nf > MAX_FIELDS)
            die2(persons_path, "bad row");
        if (strcmp(fields[0], "WEIGHT") == 0) {
            long long w;
            if (nf != 4 || !fields[1][0] || !fields[2][0] ||
                strlen(fields[1]) >= NAME_CAP ||
                strlen(fields[2]) >= NAME_CAP ||
                !parse_ll(fields[3], &w))
                die2(persons_path, "bad WEIGHT row");
            nweight_rows++;
        } else if (strcmp(fields[0], "RULE") == 0) {
            if (nf >= 2 && strcmp(fields[1], "learn_rate_permille") == 0) {
                long long v;
                if (nf != 3 || !parse_ll(fields[2], &v) ||
                    v < 0 || v > RATE_MAX)
                    die2(persons_path, "bad RULE learn_rate_permille row");
                rate = v;
            } else if (nf >= 2 && strcmp(fields[1], "learn_feature") == 0) {
                long long v;
                int fi;
                if (nf != 4 || !good_name(fields[2]) ||
                    !parse_ll(fields[3], &v) ||
                    (fi = fi_by_name(fields[2])) < 0)
                    die2(persons_path, "bad RULE learn_feature row");
                feats[fi].per = v;
            }
        }
    }
    if (ferror(in))
        die2(persons_path, "cannot read");
    fclose(in);

    for (f = 0; f < nfeats; f++) {
        contribution[f] = 0;
        rows_total[f] = 0;
    }

    /* --- ledgers --- */
    for (i = 0; i < nledgers; i++) {
        Match m;
        const char *skip = parse_ledger(argv[3 + i], &m);
        if (skip) {
            fprintf(stderr, "chim_learn_op: SKIP | %s | %s\n",
                    argv[3 + i], skip);
            nskipped++;
            free(m.units);
            continue;
        }
        matches++;
        if (!m.is_draw)
            winners++;
        for (f = 0; f < nfeats; f++)
            rows_total[f] += m.rows[f];
        {
            int s;
            for (s = 0; s < m.nseats; s++) {
                int sign;
                if (m.is_draw)
                    sign = 0;
                else if (strcmp(m.seat[s], m.winner) == 0)
                    sign = 1;
                else
                    sign = -1;
                if (sign == 0)
                    continue;
                for (f = 0; f < nfeats; f++)
                    contribution[f] += (long long)sign * m.raw[s][f];
            }
        }
        free(m.units);
    }
    if (matches == 0) {
        fprintf(stderr, "chim_learn_op: no usable ledger "
                        "(%d given, %d skipped)\n", nledgers, nskipped);
        return 2;
    }

    for (f = 0; f < nfeats; f++)
        weight[f] = learn_weight(contribution[f], rate);

    {
        long long nlearned = 0;
        for (f = 0; f < nfeats; f++)
            if (rows_total[f] > 0)
                nlearned++;
        if (nweight_rows + nlearned > BRAIN_WEIGHT_BOUND)
            die2(persons_path, "WEIGHT rows plus learned rows exceed "
                               "brain_op's 64-row bound");
    }

    /* --- write <out.pdl> atomically --- */
    {
        size_t olen = strlen(out_path);
        char *tmp = xrealloc(NULL, olen + 5, out_path);
        FILE *o;
        char date[32];
        const char *sde = getenv("SOURCE_DATE_EPOCH");
        time_t now;
        struct tm tmv;
        struct tm *tp;
        long long rate_pct = matches ? winners * 100 / matches : 0;
        size_t k;
        sprintf(tmp, "%s.tmp", out_path);
        o = fopen(tmp, "w");
        if (!o) {
            fprintf(stderr, "chim_learn_op: %s: cannot open for write\n",
                    tmp);
            free(tmp);
            return 2;
        }
        now = (sde && *sde) ? (time_t)strtoll(sde, NULL, 10) : time(NULL);
        tp = gmtime(&now);
        if (tp)
            tmv = *tp;
        else
            memset(&tmv, 0, sizeof tmv);
        strftime(date, sizeof date, "%Y-%m-%d", &tmv);
        for (k = 0; k < nplines; k++)
            fprintf(o, "%s\n", plines[k]);
        fprintf(o, "# learned block (chim_learn_op %s): from %lld matches, "
                   "win-rate %lld%%\n", date, matches, rate_pct);
        for (f = 0; f < nfeats; f++)
            if (rows_total[f] > 0)
                fprintf(o, "WEIGHT | learned | %s | %lld\n",
                        feats[f].name, weight[f]);
        if (fclose(o) != 0 || rename(tmp, out_path) != 0) {
            fprintf(stderr, "chim_learn_op: %s: cannot write "
                            "(fclose/rename failed)\n", out_path);
            remove(tmp);
            free(tmp);
            return 2;
        }
        free(tmp);
    }

    /* --- stdout table --- */
    for (f = 0; f < nfeats; f++)
        if (rows_total[f] > 0)
            printf("LEARNED | %s | rows=%lld | weight=%lld\n",
                   feats[f].name, rows_total[f], weight[f]);
    printf("SUMMARY | matches=%lld | winners=%lld | rate=%lld\n",
           matches, winners, matches ? winners * 100 / matches : 0);

    for (i = 0; i < (int)nplines; i++)
        free(plines[i]);
    free(plines);
    return 0;
}
