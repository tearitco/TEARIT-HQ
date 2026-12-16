/*
 * chim_ai3_op -- Chimochio AI player v3: brain_op chooses among legal
 * ACT candidates; this op only derives legality/features and emits relay.
 *
 * Usage: chim_ai3_op <mapdir> <rules.pdl> <personalities.pdl> <personality>
 *                     <ledger.pdl> <relayfile> <brain_op_path> <seed>
 *
 * Extends chim_ai_op.c v1 (same board/ledger derivation and relay protocol;
 * v1's greedy capture-else-move-else-pass strategy is NOT used). The ONE
 * shared chooser is brain_op: `brain_op pick <personalities.pdl> <name>
 * <legal.txt> <seed>` prints only the chosen action text. ACT lines are
 * `ACT <text> ; feature=value ; ...`; ties by splitmix64(seed,line index).
 *
 * Derivation (copies chim_ai_op.c + chim_capture2_op.c + chim_skill_op.c +
 * chim_move_op.c, as noted per section):
 *   board : cells.txt width=/height=; a tile is ENTERABLE iff floor>0 and
 *           wall==0 (chim_move_op VOID/WALLSLOT rule) and map.txt != 'W'.
 *           (v1 chim_ai_op used token!="0,0"; v3 uses the stricter move
 *           legality the task specifies.)
 *   rules : RULE | move_points|attack|defence|hp_max|mp_max|mp_start|
 *           loyalty_start | <sheet> | <n>   (first match wins)
 *           RULE | range_lim | <unit> | <n>  (per-unit budget, wins)
 *           RULE | capture_loyalty_max | <n> (global, first wins)
 *           RULE | mp_regen | <n>            (global, first wins)
 *           RULE | skill | <name> | cost_mp=<n> | cd=<n> | range=<n> |
 *                power=<n> | kind=damage|heal  (exact field order)
 *                [lv patch] optional field 8 (fields[8], nf=9):
 *                | lv=<n> (1..99). Absent (legacy nf=8 rows) means
 *                lv=1 (no gate). Field 8 present but not lv=<int in
 *                1..99>, or any other nf, is a malformed row: stderr,
 *                exit 2 (same "bad skill RULE row" path as before). [lv patch]
 *   ledger: SEAT | P<n> | <quadrant> | <kind> | <name>
 *           SPAWN | <unit> | P<n> | <sheet> | <charIndex> | <x> | <y>
 *           TURN | <n> | P<n> [| ...]     (current seat/turn = last TURN)
 *           MOVE | <unit> | <x0>,<y0> | <x1>,<y1> | ...
 *           CAPTURE | <unit> | takes | <unit> | <x>,<y>  (target dead)
 *           DEFEND | <unit>   (cleared at next TURN of its own seat)
 *           SKILL | <unit> | <skill> | target | <x>,<y> | mp_after | <n> |
 *                   cd_until | <turn>
 *           EFFECT | <unit> | <kind> | <hp_delta> | <mp_delta> | ...
 *           [lv patch] LEVEL | <unit> | <lv>  (lv 1..99; malformed
 *           [lv patch] row: stderr, exit 2) -- derived caster level
 *           [lv patch] is the last LEVEL row for the unit, default 1.
 *           Replay in file order, combining chim_capture2_op.c and
 *           chim_skill_op.c derivations in one pass:
 *             loyalty = loyalty_start(sheet, else `all`) + sum of mp_delta
 *                       over EFFECT rows kind=loyalty (capture2 field reuse)
 *             HP(raw) = hp_max + sum of EFFECT hp_delta, no clamp (capture2,
 *                       used for kill/KO outcomes)
 *             HP(skill)= hp_max at SPAWN, EFFECT hp_delta applied with the
 *                       skill_op upper clamp at hp_max (used only for the
 *                       heal "below hp_max" test)
 *             MP = mp_start (else mp_max) at SPAWN; +mp_regen at own-seat
 *                  TURN openings except the first since SPAWN (skill_op);
 *                  -skill cost on SKILL rows (or mp_after if skill unknown);
 *                  EFFECT mp_delta applied with upper clamp at mp_max.
 *
 * Step 1: if current seat kind != "ai": print `REFUSE | NOTAI`, exit 3,
 *         write NOTHING (no relay, no .legal file).
 * Step 2: candidate ACT lines (cap 249 non-pass + pass = 250 max, under
 *         brain_op's 256 bound), written to <relayfile>.legal (scratch,
 *         overwritten each run):
 *   captures: per own living unit x adjacent (Manhattan 1) living enemy,
 *     spawn order. Loyalty mode (loyalty<=capture_loyalty_max, not
 *     defended): `ACT capture <atk> <tgt> ; cap_value=400 ; banker_cap=<B> ;
 *     king_cap=<K> ; dmg=0 ; heal=0`. Damage mode (attack>defence, not
 *     defended): hp_after = HPraw-(attack-defence); kill (<=0) cap_value=300,
 *     KO (hp_after*10<=hp_max, capture2 inclusive band) cap_value=150, both
 *     with dmg=<attack-defence>; a plain hit (neither) is NOT a candidate in
 *     v1 (documented limitation). B=1000 iff target id (case-insensitive)
 *     contains "banker", K=900 iff it contains "king" or "queen", else 0;
 *     bonuses are full for kill and KO alike. Both modes may emit a line for
 *     the same pair (identical action text, different features).
 *   skills: per own living unit (spawn order) x RULE skill (file order) x
 *     target unit at its tile (spawn order). Legal iff caster sheet has
 *     mp_max+hp_max (skill_op NORULE), derived MP>=cost_mp, not on cooldown
 *     (current_turn >= cd_until), Manhattan<=range; damage skills target a
 *     living enemy, heal skills a living same-seat unit with HP(skill)<
 *     hp_max(target sheet).
 *     [lv patch] Check order: caster sheet NORULE check
 *     [lv patch] (outer loop), then per skill the LEVEL gate --
 *     [lv patch] a skill whose req_level > caster derived level
 *     [lv patch] (last LEVEL row, default 1) is excluded SILENTLY
 *     [lv patch] like other illegal candidates (no ACT line, no
 *     [lv patch] REFUSE; mirrors skill_op's gate right after
 *     [lv patch] NOSKILL). Only then MP/cooldown/range/friendly.
 *     [/lv patch]
 *     Line: `ACT skill <u> <s> <tx> <ty> ; dmg=<power|0>
 *     ; heal=<power|0> ; banker_cap=<1000 iff damage kills a banker-named
 *     target else 0> ; king_cap=<900 iff damage kills a king/queen-named
 *     target else 0>` where kills uses HPraw-power<=0. KO by skill earns no
 *     banker/king bonus (only kills do), per the "keep simple" spec.
 *   moves: per own living unit, BFS (R,L,D,U; enterable tiles; tiles
 *     occupied by living units blocked) within budget (range_lim(unit)
 *     else move_points(sheet); no budget row -> no moves for that unit).
 *     At most 3 ACTs per unit, distinct tiles, in this deterministic order:
 *       (a) best dist_improve tile (max curNearest-newNearest; tie: BFS
 *           discovery order) -- emitted only if dist_improve>0;
 *       (b) best-toward-special tile (min Manhattan to nearest living
 *           banker/king/queen-named enemy; tie: discovery) -- emitted only
 *           if it strictly improves that special distance;
 *       (c) safest tile (max nearest-enemy Manhattan; tie: discovery) --
 *           emitted only if strictly farther from the nearest enemy than
 *           the unit's current tile.
 *     Feature dist_improve = curNearestEnemyDist - destNearestEnemyDist
 *     (may be negative for (b)/(c) tiles); threat=10 iff dest is adjacent
 *     to a living enemy that beats this unit (enemy attack>unit defence)
 *     or that this unit loyalty-captures, else 0. Action text
 *     `move <unit> <tx> <ty>`. If no living enemy exists, no move ACTs.
 *   pass: `ACT pass ; pass_penalty=-50` always last, so brain_op always
 *     has >=1 ACT line.
 * Step 3: run brain_op by fork/exec (no shell):
 *   <brain_op_path> pick <personalities.pdl> <personality> <legal> <seed>
 *   Capture stdout = chosen action text. brain exit != 0 -> print
 *   `REFUSE | BRAIN | <exit>`, exit 3, relay untouched (.legal was written).
 * Step 4: emit the v1 relay protocol for the chosen action (keycodes
 *   enter=13 space=32 up=200 down=201 left=202 right=203, 'p'=112):
 *     cursor starts on the actor tile (v1 adapter assumption);
 *     ENTER selects; arrows along the BFS path to the destination;
 *     SPACE confirms a move; ENTER on the adjacent enemy captures;
 *     ENTER on the target tile casts a skill; 'p' passes.
 *   Skill relay limitation (v1): the relay cannot encode WHICH skill, so a
 *   cast is emitted as select+cursor-to-target+ENTER and the engine-side
 *   applier uses the first legal (damage or heal, as applicable) skill for
 *   that target in RULE order; the ACT text records the intended skill,
 *   but when two legal skills share a target the relayed cast may differ.
 *   Skill cursor path: BFS over enterable tiles ignoring unit occupancy
 *   (the cursor is not a unit move), destination tile allowed as terminal;
 *   falling back to a direct Manhattan arrow sequence if unreachable.
 *   Print `AI3 | <seat> | <personality> | <action text> | acts=<n>`.
 *
 * Exit 0 action emitted; 2 usage/file/parse errors (stderr); 3 REFUSE
 * (NOTAI / BRAIN / BRAINACT for a chosen text this op cannot relay).
 * This op never modifies the ledger, rules, personalities or board.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/wait.h>

#define LINE_CAP 8192
#define NAME_CAP 64
#define MAX_FIELDS 16
#define MAX_ACTS 250          /* 249 non-pass + pass; brain_op bound is 256 */
#define NONPASS_CAP 249
#define ACT_TEXT_CAP 256

#define KEY_ENTER 13
#define KEY_SPACE 32
#define KEY_UP 200
#define KEY_DOWN 201
#define KEY_LEFT 202
#define KEY_RIGHT 203
#define KEY_PASS 'p' /* 112 */

enum {
    RK_MOVE_POINTS, RK_ATTACK, RK_DEFENCE, RK_HP_MAX, RK_MP_MAX, RK_MP_START,
    RK_LOYALTY_START, RK_KIND_COUNT
};

typedef struct {
    char name[NAME_CAP];
    char seat[NAME_CAP];
    char sheet[NAME_CAP];
    int spawn_x, spawn_y;
    int x, y;
    int has_spawn;
    int has_move;
    int spawn_seq;
    long hp_delta_sum;        /* capture2 raw-HP sum */
    long loy_delta_sum;       /* capture2 loyalty sum (EFFECT mp_delta) */
    int hp_skill;             /* skill_op clamped HP replay */
    int mp;                   /* skill_op MP replay */
    int own_turns_seen;
    int defended;
    /* lv patch start */ int level; /* derived level, default 1 */ /* lv patch end */
} Unit;

typedef struct {
    char sheet[NAME_CAP];
    int kind;
    int value;
} Rule;

typedef struct {
    char unit[NAME_CAP];
    int value;
} UnitLim;

typedef struct {
    char name[NAME_CAP];
    int cost_mp, cd, range, power;
    int is_heal;
    /* lv patch start */ int req_level; /* lv= gate, default 1 */ /* lv patch end */
} Skill;

typedef struct {
    char unit[NAME_CAP];
    char skill[NAME_CAP];
    int until;
} Cooldown;

typedef struct {
    char seat[NAME_CAP];
    char kind[NAME_CAP];
} Seat;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_ai3_op: %s: %s\n", path, msg);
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

static FILE *open_in(const char *dir, const char *name, char *buf, size_t cap)
{
    size_t dlen = strlen(dir);
    int need_slash = (dlen > 0 && dir[dlen - 1] != '/');
    int n = snprintf(buf, cap, "%s%s%s", dir, need_slash ? "/" : "", name);
    if (n < 0 || (size_t)n >= cap) {
        fprintf(stderr, "chim_ai3_op: path too long: %s/%s\n", dir, name);
        exit(2);
    }
    FILE *f = fopen(buf, "r");
    if (!f)
        die2(buf, "cannot open (missing?)");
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
    return parse_int(trim(left), x) &&
           parse_int(trim((char *)comma + 1), y);
}

static int manhattan(int x0, int y0, int x1, int y1)
{
    int dx = x0 - x1, dy = y0 - y1;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    return dx + dy;
}

/* Case-insensitive substring test (feature contract is on lowercase ids). */
static int contains_ci(const char *hay, const char *needle)
{
    size_t hl = strlen(hay), nl = strlen(needle);
    if (nl == 0)
        return 1;
    if (nl > hl)
        return 0;
    for (size_t i = 0; i + nl <= hl; i++) {
        size_t j = 0;
        while (j < nl &&
               tolower((unsigned char)hay[i + j]) ==
                   tolower((unsigned char)needle[j]))
            j++;
        if (j == nl)
            return 1;
    }
    return 0;
}

static int is_banker(const char *id) { return contains_ci(id, "banker"); }
static int is_kingq(const char *id)
{
    return contains_ci(id, "king") || contains_ci(id, "queen");
}
static int is_special(const char *id) { return is_banker(id) || is_kingq(id); }

static int unit_find_or_add(Unit **arr, size_t *n, size_t *cap,
                            const char *name)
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
    u->spawn_seq = -1;
    /* lv patch start */ u->level = 1; /* lv patch end */
    return (int)(*n)++;
}

static int unit_find(const Unit *arr, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].name, name) == 0)
            return (int)i;
    return -1;
}

static int unit_is_dead(const char (*dead)[NAME_CAP], size_t ndead,
                        const char *name)
{
    for (size_t i = 0; i < ndead; i++)
        if (strcmp(dead[i], name) == 0)
            return 1;
    return 0;
}

static int cmp_unit_ptr(const void *a, const void *b)
{
    const Unit *ua = *(Unit *const *)a;
    const Unit *ub = *(Unit *const *)b;
    return ua->spawn_seq - ub->spawn_seq;
}

static int rule_lookup(const Rule *rules, size_t nrules, int kind,
                       const char *sheet, int *out)
{
    for (size_t i = 0; i < nrules; i++)
        if (rules[i].kind == kind && strcmp(rules[i].sheet, sheet) == 0) {
            *out = rules[i].value;
            return 1;
        }
    return 0;
}

static const Skill *skill_find(const Skill *arr, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].name, name) == 0)
            return &arr[i];
    return NULL;
}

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

static void seat_record(Seat **arr, size_t *n, size_t *cap,
                        const char *seat, const char *kind)
{
    for (size_t i = 0; i < *n; i++)
        if (strcmp((*arr)[i].seat, seat) == 0) {
            snprintf((*arr)[i].kind, sizeof (*arr)[i].kind, "%s", kind);
            return;
        }
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 8;
        *arr = xrealloc(*arr, *cap * sizeof **arr, "ledger");
    }
    snprintf((*arr)[*n].seat, sizeof (*arr)[*n].seat, "%s", seat);
    snprintf((*arr)[*n].kind, sizeof (*arr)[*n].kind, "%s", kind);
    (*n)++;
}

static const char *seat_kind_of(const Seat *seats, size_t nseats,
                                const char *seat)
{
    for (size_t i = 0; i < nseats; i++)
        if (strcmp(seats[i].seat, seat) == 0)
            return seats[i].kind;
    return NULL;
}

/* --- brain_op invocation: fork/exec, capture stdout, stderr to /dev/null --- */
static int run_brain(const char *prog, char *const argv[],
                     char *out, size_t outcap)
{
    int pipefd[2];
    pid_t pid;
    int status;
    size_t len = 0;
    if (outcap > 0)
        out[0] = '\0';
    if (pipe(pipefd) < 0)
        return -1;
    pid = fork();
    if (pid < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        return -1;
    }
    if (pid == 0) {
        int devnull;
        close(pipefd[0]);
        if (dup2(pipefd[1], STDOUT_FILENO) < 0)
            _exit(127);
        if (pipefd[1] != STDOUT_FILENO)
            close(pipefd[1]);
        devnull = open("/dev/null", O_WRONLY);
        if (devnull >= 0) {
            if (dup2(devnull, STDERR_FILENO) < 0) { /* keep inherited */ }
            if (devnull > STDERR_FILENO)
                close(devnull);
        }
        execvp(prog, argv);
        _exit(127);
    }
    close(pipefd[1]);
    for (;;) {
        char scratch[1024];
        char *dst = scratch;
        size_t want = sizeof scratch;
        ssize_t r;
        if (len + 1 < outcap) {
            dst = out + len;
            want = outcap - 1 - len;
        }
        r = read(pipefd[0], dst, want);
        if (r > 0) {
            if (dst != scratch)
                len += (size_t)r;
            continue;
        }
        if (r == 0)
            break;
        if (errno == EINTR)
            continue;
        break;
    }
    close(pipefd[0]);
    if (outcap > 0) {
        if (len >= outcap)
            len = outcap - 1;
        out[len] = '\0';
    }
    while (waitpid(pid, &status, 0) < 0) {
        if (errno == EINTR)
            continue;
        return -1;
    }
    if (WIFEXITED(status))
        return WEXITSTATUS(status);
    return -1;
}

static int arrow_for_step(int dx, int dy)
{
    if (dx == 1 && dy == 0) return KEY_RIGHT;
    if (dx == -1 && dy == 0) return KEY_LEFT;
    if (dx == 0 && dy == 1) return KEY_DOWN;
    if (dx == 0 && dy == -1) return KEY_UP;
    return -1;
}

/* Globals for candidate generation / BFS helpers. */
static const char *g_mapdir_rules_path = NULL;
static int g_w, g_h;
static unsigned char *g_enterable = NULL; /* floor>0 && wall==0 */
static char *g_grid = NULL;               /* map.txt, 'W' = wall */
static const Rule *g_rules = NULL;
static size_t g_nrules = 0;
static int g_capture_max = 0, g_have_capture_max = 0;
static Unit **g_order = NULL;
static size_t g_norder = 0;
static char (*g_dead)[NAME_CAP] = NULL;
static size_t g_ndead = 0;
static char g_current_seat[NAME_CAP] = "";

static int living(const Unit *u)
{
    return u->has_spawn && !unit_is_dead(g_dead, g_ndead, u->name);
}

static int loyalty_of(const Unit *u, long *out)
{
    int start;
    if (rule_lookup(g_rules, g_nrules, RK_LOYALTY_START, u->sheet, &start) ||
        rule_lookup(g_rules, g_nrules, RK_LOYALTY_START, "all", &start)) {
        *out = (long)start + u->loy_delta_sum;
        return 1;
    }
    return 0;
}

static int loyalty_capturable(const Unit *e)
{
    long loy;
    if (e->defended || !g_have_capture_max)
        return 0;
    if (!loyalty_of(e, &loy))
        return 0;
    return loy <= (long)g_capture_max;
}

static int beats(const Unit *a, const Unit *e)
{
    int atk, def;
    if (!rule_lookup(g_rules, g_nrules, RK_ATTACK, a->sheet, &atk))
        return 0;
    if (!rule_lookup(g_rules, g_nrules, RK_DEFENCE, e->sheet, &def))
        return 0;
    return atk > def;
}

/* Nearest living-enemy Manhattan from a tile; INT_MAX if none. */
static int nearest_enemy_dist(int tx, int ty, const char *own_seat)
{
    int best = INT_MAX;
    for (size_t i = 0; i < g_norder; i++) {
        Unit *e = g_order[i];
        if (!living(e) || strcmp(e->seat, own_seat) == 0)
            continue;
        int d = manhattan(tx, ty, e->x, e->y);
        if (d < best)
            best = d;
    }
    return best;
}

static int nearest_special_dist(int tx, int ty, const char *own_seat)
{
    int best = INT_MAX;
    for (size_t i = 0; i < g_norder; i++) {
        Unit *e = g_order[i];
        if (!living(e) || strcmp(e->seat, own_seat) == 0)
            continue;
        if (!is_special(e->name))
            continue;
        int d = manhattan(tx, ty, e->x, e->y);
        if (d < best)
            best = d;
    }
    return best;
}

static int tile_occupied_living(int x, int y)
{
    for (size_t i = 0; i < g_norder; i++)
        if (living(g_order[i]) && g_order[i]->x == x && g_order[i]->y == y)
            return 1;
    return 0;
}

static int move_threat(const Unit *u, int tx, int ty)
{
    for (size_t i = 0; i < g_norder; i++) {
        Unit *e = g_order[i];
        if (!living(e) || strcmp(e->seat, g_current_seat) == 0)
            continue;
        if (manhattan(tx, ty, e->x, e->y) != 1)
            continue;
        if (beats(e, u) || loyalty_capturable(e))
            return 10;
    }
    return 0;
}

/*
 * BFS from (sx,sy). Neighbour order R,L,D,U (chim_move_op). A neighbour is
 * entered iff enterable, not 'W', and (unit_mode: not occupied by a living
 * unit) / (cursor_mode: occupancy ignored). The start tile is seeded even
 * if not enterable (move_op exempts the mover's start). Allocates dist,
 * parent, queue (caller frees); *queue_len gets the BFS discovery count.
 */
static void bfs_run(int sx, int sy, int cursor_mode,
                    int **dist_out, int **parent_out, int **queue_out,
                    size_t *queue_len_out)
{
    static const int dx[4] = {1, -1, 0, 0};
    static const int dy[4] = {0, 0, 1, -1};
    size_t ncells = (size_t)g_w * (size_t)g_h;
    int *dist = xrealloc(NULL, ncells * sizeof *dist, "bfs");
    int *parent = xrealloc(NULL, ncells * sizeof *parent, "bfs");
    int *queue = xrealloc(NULL, ncells * sizeof *queue, "bfs");
    size_t qh = 0, qt = 0;
    for (size_t i = 0; i < ncells; i++)
        dist[i] = parent[i] = -1;
    if (sx >= 0 && sx < g_w && sy >= 0 && sy < g_h) {
        int sidx = sy * g_w + sx;
        dist[sidx] = 0;
        queue[qt++] = sidx;
        while (qh < qt) {
            int cur = queue[qh++];
            int cx = cur % g_w, cy = cur / g_w;
            for (int k = 0; k < 4; k++) {
                int nx = cx + dx[k], ny = cy + dy[k];
                if (nx < 0 || nx >= g_w || ny < 0 || ny >= g_h)
                    continue;
                int nidx = ny * g_w + nx;
                if (dist[nidx] >= 0)
                    continue;
                if (!g_enterable[nidx])
                    continue;
                if (g_grid[nidx] == 'W')
                    continue;
                if (!cursor_mode && tile_occupied_living(nx, ny))
                    continue;
                dist[nidx] = dist[cur] + 1;
                parent[nidx] = cur;
                queue[qt++] = nidx;
            }
        }
    }
    *dist_out = dist;
    *parent_out = parent;
    *queue_out = queue;
    *queue_len_out = qt;
}

/* Append arrow codes along parent path start->target into a code list. */
static int path_codes(const int *parent, int tx, int ty,
                      int **codes, size_t *ncodes, size_t *cap)
{
    int tidx = ty * g_w + tx;
    int *rev = NULL;
    size_t nrev = 0, rcap = 0;
    for (int cur = tidx; cur != -1; cur = parent[cur]) {
        if (nrev == rcap) {
            rcap = rcap ? rcap * 2 : 16;
            rev = xrealloc(rev, rcap * sizeof *rev, "path");
        }
        rev[nrev++] = cur;
        if (nrev > (size_t)g_w * (size_t)g_h + 1) {
            free(rev);
            return 0;
        }
    }
    for (size_t i = nrev; i-- > 1;) {
        int from = rev[i], to = rev[i - 1];
        int code = arrow_for_step((to % g_w) - (from % g_w),
                                  (to / g_w) - (from / g_w));
        if (code < 0) {
            free(rev);
            return 0;
        }
        if (*ncodes == *cap) {
            *cap = *cap ? *cap * 2 : 16;
            *codes = xrealloc(*codes, *cap * sizeof **codes, "path");
        }
        (*codes)[(*ncodes)++] = code;
    }
    free(rev);
    return 1;
}

static void codes_push(int **codes, size_t *ncodes, size_t *cap, int code)
{
    if (*ncodes == *cap) {
        *cap = *cap ? *cap * 2 : 16;
        *codes = xrealloc(*codes, *cap * sizeof **codes, "path");
    }
    (*codes)[(*ncodes)++] = code;
}

int main(int argc, char **argv)
{
    if (argc != 9) {
        fprintf(stderr,
                "usage: chim_ai3_op <mapdir> <rules.pdl> "
                "<personalities.pdl> <personality> <ledger.pdl> "
                "<relayfile> <brain_op_path> <seed>\n");
        return 2;
    }
    const char *mapdir = argv[1];
    const char *rules_path = argv[2];
    const char *personalities_path = argv[3];
    const char *personality = argv[4];
    const char *ledger_path = argv[5];
    const char *relay_path = argv[6];
    const char *brain_path = argv[7];
    const char *seed_arg = argv[8];
    g_mapdir_rules_path = rules_path;

    char path[LINE_CAP];
    char line[LINE_CAP];

    /* --- board (chim_move_op enterable rule) --- */
    int w = -1, h = -1;
    FILE *f = open_in(mapdir, "cells.txt", path, sizeof path);
    while (fgets(line, sizeof line, f)) {
        if (w < 0 && strncmp(line, "width=", 6) == 0)
            w = atoi(line + 6);
        else if (h < 0 && strncmp(line, "height=", 7) == 0)
            h = atoi(line + 7);
        if (w > 0 && h > 0)
            break;
    }
    fclose(f);
    if (w <= 0 || h <= 0)
        die2(path, "cells.txt: missing/bad width=/height= header");
    g_w = w;
    g_h = h;

    unsigned char *enterable = xrealloc(NULL, (size_t)w * (size_t)h, "cells.txt");
    {
        long crow = 0;
        int in_cells = 0;
        FILE *cf = open_in(mapdir, "cells.txt", path, sizeof path);
        while (fgets(line, sizeof line, cf)) {
            if (!in_cells) {
                if (strncmp(line, "cells", 5) == 0) in_cells = 1;
                continue;
            }
            if (crow >= h) break;
            const char *q = line;
            for (int cx2 = 0; cx2 < w; cx2++) {
                char *e;
                long fl = strtol(q, &e, 10);
                if (e == q || *e != ',') {
                    fprintf(stderr, "%s: bad cells row %ld\n", path, crow + 1);
                    return 2;
                }
                long wl = strtol(e + 1, &e, 10);
                enterable[(size_t)crow * (size_t)w + (size_t)cx2] =
                    (fl > 0 && wl == 0);
                while (*e && *e != ' ' && *e != '\t' && *e != '\n' &&
                       *e != '\r')
                    e++;
                q = e;
            }
            crow++;
        }
        fclose(cf);
        if (!in_cells || crow != h) {
            fprintf(stderr, "%s: cells rows %ld, want %d\n", path, crow, h);
            return 2;
        }
    }
    g_enterable = enterable;

    char *grid = xrealloc(NULL, (size_t)w * (size_t)h, "map.txt");
    long rows = 0;
    f = open_in(mapdir, "map.txt", path, sizeof path);
    while (fgets(line, sizeof line, f)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
            line[--len] = '\0';
        if (len == 0)
            continue;
        if ((long)len != w) {
            fprintf(stderr, "chim_ai3_op: %s: row %ld has length %zu, want %d\n",
                    path, rows + 1, len, w);
            return 2;
        }
        if (rows >= h) {
            fprintf(stderr, "chim_ai3_op: %s: more than %d rows\n", path, h);
            return 2;
        }
        memcpy(grid + (size_t)rows * (size_t)w, line, (size_t)w);
        rows++;
    }
    fclose(f);
    if (rows != h) {
        fprintf(stderr, "chim_ai3_op: %s: %ld rows, want %d\n", path, rows, h);
        return 2;
    }
    g_grid = grid;

    /* --- rules.pdl --- */
    Rule *rules = NULL;
    size_t nrules = 0, rulecap = 0;
    UnitLim *lims = NULL;
    size_t nlim = 0, limcap = 0;
    Skill *skills = NULL;
    size_t nskills = 0, skillcap = 0;
    int mp_regen = 0, have_regen = 0;
    f = open_path(rules_path);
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
            /* lv patch start: optional field 8 lv=<1..99>; absent (nf=8) = lv 1 */
            sk.req_level = 1;
            int lv_ok = (nf == 8) ||
                (nf == 9 && parse_kv_int(fields[8], "lv=", &sk.req_level) &&
                 sk.req_level >= 1 && sk.req_level <= 99);
            /* lv patch end */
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
        } else if (strcmp(fields[1], "capture_loyalty_max") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v)) {
                fprintf(stderr, "%s:%ld: bad capture_loyalty_max value '%s'\n",
                        rules_path, lineno, nf >= 3 ? fields[2] : "");
                return 2;
            }
            if (!g_have_capture_max) {
                g_capture_max = v;
                g_have_capture_max = 1;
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
        } else if (strcmp(fields[1], "range_lim") == 0) {
            int v;
            if (nf != 4 || !parse_int(fields[3], &v)) {
                fprintf(stderr, "%s:%ld: bad range_lim value '%s'\n",
                        rules_path, lineno, nf >= 4 ? fields[3] : "");
                return 2;
            }
            if (nlim == limcap) {
                limcap = limcap ? limcap * 2 : 16;
                lims = xrealloc(lims, limcap * sizeof *lims, rules_path);
            }
            snprintf(lims[nlim].unit, sizeof lims[nlim].unit, "%s", fields[2]);
            lims[nlim].value = v;
            nlim++;
        } else {
            int kind;
            if (nf == 4 && strcmp(fields[1], "move_points") == 0)
                kind = RK_MOVE_POINTS;
            else if (nf == 4 && strcmp(fields[1], "attack") == 0)
                kind = RK_ATTACK;
            else if (nf == 4 && strcmp(fields[1], "defence") == 0)
                kind = RK_DEFENCE;
            else if (nf == 4 && strcmp(fields[1], "hp_max") == 0)
                kind = RK_HP_MAX;
            else if (nf == 4 && strcmp(fields[1], "mp_max") == 0)
                kind = RK_MP_MAX;
            else if (nf == 4 && strcmp(fields[1], "mp_start") == 0)
                kind = RK_MP_START;
            else if (nf == 4 && strcmp(fields[1], "loyalty_start") == 0)
                kind = RK_LOYALTY_START;
            else
                continue;
            int v;
            if (!parse_int(fields[3], &v)) {
                fprintf(stderr, "%s:%ld: bad %s value '%s'\n",
                        rules_path, lineno, fields[1], fields[3]);
                return 2;
            }
            if (nrules == rulecap) {
                rulecap = rulecap ? rulecap * 2 : 16;
                rules = xrealloc(rules, rulecap * sizeof *rules, rules_path);
            }
            snprintf(rules[nrules].sheet, sizeof rules[nrules].sheet,
                     "%s", fields[2]);
            rules[nrules].kind = kind;
            rules[nrules].value = v;
            nrules++;
        }
    }
    fclose(f);
    g_rules = rules;
    g_nrules = nrules;

    /* --- ledger.pdl: combined replay (see header) --- */
    Unit *units = NULL;
    size_t nunits = 0, unitcap = 0;
    Seat *seats = NULL;
    size_t nseats = 0, seatcap = 0;
    char (*dead)[NAME_CAP] = NULL;
    size_t ndead = 0, deadcap = 0;
    Cooldown *cds = NULL;
    size_t ncds = 0, cdcap = 0;
    char current_seat[NAME_CAP] = "";
    int current_turn = 0, have_turn = 0;
    int next_spawn_seq = 0;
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
        if (strcmp(fields[0], "SEAT") == 0) {
            if (nf < 4) {
                fprintf(stderr, "%s:%ld: bad SEAT row\n", ledger_path, lineno);
                return 2;
            }
            seat_record(&seats, &nseats, &seatcap, fields[1], fields[3]);
        } else if (strcmp(fields[0], "SPAWN") == 0) {
            int sx, sy;
            if (nf < 7 || !parse_int(fields[5], &sx) ||
                !parse_int(fields[6], &sy)) {
                fprintf(stderr, "%s:%ld: bad SPAWN row\n", ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            Unit *u = &units[idx];
            snprintf(u->seat, sizeof u->seat, "%s", fields[2]);
            snprintf(u->sheet, sizeof u->sheet, "%s", fields[3]);
            u->spawn_x = sx;
            u->spawn_y = sy;
            u->own_turns_seen = 0;
            int hpmax, mpmax, mpstart;
            u->hp_skill = rule_lookup(rules, nrules, RK_HP_MAX, u->sheet,
                                      &hpmax) ? hpmax : 0;
            if (rule_lookup(rules, nrules, RK_MP_START, u->sheet, &mpstart))
                u->mp = mpstart;
            else if (rule_lookup(rules, nrules, RK_MP_MAX, u->sheet, &mpmax))
                u->mp = mpmax;
            else
                u->mp = 0;
            if (!u->has_move) {
                u->x = sx;
                u->y = sy;
            }
            if (!u->has_spawn)
                u->spawn_seq = next_spawn_seq++;
            u->has_spawn = 1;
        } else if (strcmp(fields[0], "MOVE") == 0) {
            int x1, y1;
            if (nf < 4 || !parse_pair(fields[3], &x1, &y1)) {
                fprintf(stderr, "%s:%ld: bad MOVE row\n", ledger_path, lineno);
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
            if (ndead == deadcap) {
                deadcap = deadcap ? deadcap * 2 : 16;
                dead = xrealloc(dead, deadcap * sizeof *dead, ledger_path);
            }
            snprintf(dead[ndead], sizeof dead[ndead], "%s", fields[3]);
            ndead++;
        /* lv patch start: LEVEL | <unit> | <lv>, last wins, default 1 */
        } else if (strcmp(fields[0], "LEVEL") == 0) {
            int lv;
            if (nf != 3 || !parse_int(fields[2], &lv) || lv < 1 || lv > 99) {
                fprintf(stderr, "%s:%ld: bad LEVEL row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].level = lv;
        /* lv patch end */
        } else if (strcmp(fields[0], "TURN") == 0) {
            int turn_no;
            if (nf < 3 || !parse_int(fields[1], &turn_no)) {
                fprintf(stderr, "%s:%ld: bad TURN row\n", ledger_path, lineno);
                return 2;
            }
            snprintf(current_seat, sizeof current_seat, "%s", fields[2]);
            current_turn = turn_no;
            have_turn = 1;
            for (size_t i = 0; i < nunits; i++) {
                Unit *u = &units[i];
                if (!u->has_spawn || strcmp(u->seat, fields[2]) != 0)
                    continue;
                u->defended = 0; /* capture2 */
                u->own_turns_seen++;
                if (u->own_turns_seen >= 2 && mp_regen != 0) {
                    u->mp += mp_regen;
                    int mpmax;
                    if (rule_lookup(rules, nrules, RK_MP_MAX, u->sheet,
                                    &mpmax) && u->mp > mpmax)
                        u->mp = mpmax;
                }
            }
        } else if (strcmp(fields[0], "DEFEND") == 0) {
            if (nf < 2) {
                fprintf(stderr, "%s:%ld: bad DEFEND row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].defended = 1;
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
            cooldown_set(&cds, &ncds, &cdcap, fields[1], fields[2], cd_until);
        } else if (strcmp(fields[0], "EFFECT") == 0) {
            int hp_delta, mp_delta;
            if (nf < 5 || !parse_int(fields[3], &hp_delta) ||
                !parse_int(fields[4], &mp_delta)) {
                fprintf(stderr, "%s:%ld: bad EFFECT row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            Unit *u = &units[idx];
            u->hp_delta_sum += hp_delta;
            if (strcmp(fields[2], "loyalty") == 0)
                u->loy_delta_sum += mp_delta;
            u->hp_skill += hp_delta;
            u->mp += mp_delta;
            int lim;
            if (rule_lookup(rules, nrules, RK_HP_MAX, u->sheet, &lim) &&
                u->hp_skill > lim)
                u->hp_skill = lim;
            if (rule_lookup(rules, nrules, RK_MP_MAX, u->sheet, &lim) &&
                u->mp > lim)
                u->mp = lim;
        }
        /* PASS rows carry no state needed here. */
    }
    fclose(f);
    (void)g_mapdir_rules_path;

    /* --- step 1: current seat must be ai; write nothing otherwise --- */
    const char *skind = have_turn ? seat_kind_of(seats, nseats, current_seat)
                                  : NULL;
    if (!skind || strcmp(skind, "ai") != 0) {
        printf("REFUSE | NOTAI\n");
        return 3;
    }
    snprintf(g_current_seat, sizeof g_current_seat, "%s", current_seat);
    g_dead = dead;
    g_ndead = ndead;

    /* Spawn-ordered view. */
    Unit **order = NULL;
    size_t norder = 0;
    if (nunits > 0) {
        order = xrealloc(NULL, nunits * sizeof *order, "ledger");
        for (size_t i = 0; i < nunits; i++)
            if (units[i].has_spawn)
                order[norder++] = &units[i];
        if (norder > 1)
            qsort(order, norder, sizeof *order, cmp_unit_ptr);
    }
    g_order = order;
    g_norder = norder;

    /* --- step 2: legal ACT lines to <relayfile>.legal --- */
    char legal_path[LINE_CAP];
    {
        int n = snprintf(legal_path, sizeof legal_path, "%s.legal", relay_path);
        if (n < 0 || (size_t)n >= sizeof legal_path)
            die2(relay_path, "relay path too long for .legal");
    }
    FILE *legal = fopen(legal_path, "w");
    if (!legal)
        die2(legal_path, "cannot open legal file for write");
    int nacts = 0;

    /* captures */
    for (size_t oi = 0; oi < norder; oi++) {
        Unit *u = order[oi];
        if (!living(u) || strcmp(u->seat, current_seat) != 0)
            continue;
        for (size_t oj = 0; oj < norder; oj++) {
            Unit *e = order[oj];
            if (!living(e) || strcmp(e->seat, current_seat) == 0)
                continue;
            if (manhattan(u->x, u->y, e->x, e->y) != 1)
                continue;
            int banker = is_banker(e->name) ? 1000 : 0;
            int king = is_kingq(e->name) ? 900 : 0;
            long loy;
            if (!e->defended && g_have_capture_max && loyalty_of(e, &loy) &&
                loy <= (long)g_capture_max && nacts < NONPASS_CAP) {
                fprintf(legal,
                        "ACT capture %s %s ; cap_value=400 ; banker_cap=%d ; "
                        "king_cap=%d ; dmg=0 ; heal=0\n",
                        u->name, e->name, banker, king);
                nacts++;
            }
            int atk, def, hpmax;
            if (!e->defended &&
                rule_lookup(rules, nrules, RK_ATTACK, u->sheet, &atk) &&
                rule_lookup(rules, nrules, RK_DEFENCE, e->sheet, &def) &&
                rule_lookup(rules, nrules, RK_HP_MAX, e->sheet, &hpmax) &&
                atk > def && nacts < NONPASS_CAP) {
                long hp_raw = (long)hpmax + e->hp_delta_sum;
                long hp_after = hp_raw - (long)(atk - def);
                int cap = 0;
                if (hp_after <= 0)
                    cap = 300;
                else if (hp_after * 10 <= (long)hpmax)
                    cap = 150;
                if (cap) {
                    fprintf(legal,
                            "ACT capture %s %s ; cap_value=%d ; banker_cap=%d ; "
                            "king_cap=%d ; dmg=%d ; heal=0\n",
                            u->name, e->name, cap, banker, king, atk - def);
                    nacts++;
                }
            }
        }
    }

    /* skills */
    for (size_t oi = 0; oi < norder; oi++) {
        Unit *u = order[oi];
        if (!living(u) || strcmp(u->seat, current_seat) != 0)
            continue;
        int mpmax_r, hpmax_r;
        if (!rule_lookup(rules, nrules, RK_MP_MAX, u->sheet, &mpmax_r) ||
            !rule_lookup(rules, nrules, RK_HP_MAX, u->sheet, &hpmax_r))
            continue;
        (void)mpmax_r; (void)hpmax_r;
        for (size_t si = 0; si < nskills; si++) {
            const Skill *sk = &skills[si];
            /* lv patch start: LEVEL gate (right after NOSKILL in
             * skill_op); excluded silently like other illegal
             * candidates -- no ACT line. */
            if (u->level < sk->req_level)
                continue;
            /* lv patch end */
            if (u->mp < sk->cost_mp)
                continue;
            int found_cd = 0;
            int cd_until = cooldown_until(cds, ncds, u->name, sk->name,
                                          &found_cd);
            if (found_cd && current_turn < cd_until)
                continue;
            for (size_t oj = 0; oj < norder; oj++) {
                Unit *tgt = order[oj];
                if (!living(tgt))
                    continue;
                if (manhattan(u->x, u->y, tgt->x, tgt->y) > sk->range)
                    continue;
                int same_seat = (strcmp(tgt->seat, current_seat) == 0);
                if (sk->is_heal) {
                    if (!same_seat)
                        continue;
                    int thpmax;
                    if (!rule_lookup(rules, nrules, RK_HP_MAX, tgt->sheet,
                                     &thpmax))
                        continue;
                    if (!(tgt->hp_skill < thpmax))
                        continue;
                    if (nacts >= NONPASS_CAP)
                        continue;
                    fprintf(legal,
                            "ACT skill %s %s %d %d ; dmg=0 ; heal=%d ; "
                            "banker_cap=0 ; king_cap=0\n",
                            u->name, sk->name, tgt->x, tgt->y, sk->power);
                    nacts++;
                } else {
                    if (same_seat)
                        continue;
                    int banker = 0, king = 0;
                    int thpmax;
                    if (rule_lookup(rules, nrules, RK_HP_MAX, tgt->sheet,
                                    &thpmax)) {
                        long hp_after = (long)thpmax + tgt->hp_delta_sum -
                                        (long)sk->power;
                        if (hp_after <= 0) {
                            if (is_banker(tgt->name))
                                banker = 1000;
                            if (is_kingq(tgt->name))
                                king = 900;
                        }
                    }
                    if (nacts >= NONPASS_CAP)
                        continue;
                    fprintf(legal,
                            "ACT skill %s %s %d %d ; dmg=%d ; heal=0 ; "
                            "banker_cap=%d ; king_cap=%d\n",
                            u->name, sk->name, tgt->x, tgt->y, sk->power,
                            banker, king);
                    nacts++;
                }
            }
        }
    }

    /* moves */
    int have_enemy = 0;
    for (size_t oi = 0; oi < norder; oi++)
        if (living(order[oi]) &&
            strcmp(order[oi]->seat, current_seat) != 0)
            have_enemy = 1;
    if (have_enemy) {
        for (size_t oi = 0; oi < norder; oi++) {
            Unit *u = order[oi];
            if (!living(u) || strcmp(u->seat, current_seat) != 0)
                continue;
            int budget = 0, have_budget = 0;
            for (size_t i = 0; i < nlim; i++)
                if (strcmp(lims[i].unit, u->name) == 0) {
                    budget = lims[i].value;
                    have_budget = 1;
                    break;
                }
            if (!have_budget &&
                !rule_lookup(rules, nrules, RK_MOVE_POINTS, u->sheet, &budget))
                continue;
            if (budget < 0)
                continue;
            if (u->x < 0 || u->x >= w || u->y < 0 || u->y >= h)
                continue;
            int cur_near = nearest_enemy_dist(u->x, u->y, current_seat);
            int cur_spec = nearest_special_dist(u->x, u->y, current_seat);
            int *dist, *parent, *queue;
            size_t qlen;
            bfs_run(u->x, u->y, 0, &dist, &parent, &queue, &qlen);
            int best_imp_idx = -1, best_imp_val = INT_MIN;
            int best_spec_idx = -1, best_spec_val = INT_MAX;
            int best_safe_idx = -1, best_safe_val = INT_MIN;
            for (size_t qi = 0; qi < qlen; qi++) {
                int idx = queue[qi];
                if (dist[idx] < 1 || dist[idx] > budget)
                    continue;
                int tx = idx % w, ty = idx / w;
                int nd = nearest_enemy_dist(tx, ty, current_seat);
                int imp = (cur_near == INT_MAX || nd == INT_MAX)
                              ? 0 : cur_near - nd;
                if (imp > best_imp_val) {
                    best_imp_val = imp;
                    best_imp_idx = idx;
                }
                int sd = nearest_special_dist(tx, ty, current_seat);
                if (sd < best_spec_val) {
                    best_spec_val = sd;
                    best_spec_idx = idx;
                }
                if (nd > best_safe_val) {
                    best_safe_val = nd;
                    best_safe_idx = idx;
                }
            }
            int chosen_idx[3];
            int nchosen = 0;
            if (best_imp_idx >= 0 && best_imp_val > 0)
                chosen_idx[nchosen++] = best_imp_idx;
            if (best_spec_idx >= 0 && cur_spec != INT_MAX &&
                best_spec_val != INT_MAX && cur_spec - best_spec_val > 0) {
                int dup = 0;
                for (int i = 0; i < nchosen; i++)
                    if (chosen_idx[i] == best_spec_idx) dup = 1;
                if (!dup)
                    chosen_idx[nchosen++] = best_spec_idx;
            }
            if (best_safe_idx >= 0 && cur_near != INT_MAX &&
                best_safe_val > cur_near) {
                int dup = 0;
                for (int i = 0; i < nchosen; i++)
                    if (chosen_idx[i] == best_safe_idx) dup = 1;
                if (!dup)
                    chosen_idx[nchosen++] = best_safe_idx;
            }
            for (int ci = 0; ci < nchosen; ci++) {
                if (nacts >= NONPASS_CAP)
                    break;
                int idx = chosen_idx[ci];
                int tx = idx % w, ty = idx / w;
                int nd = nearest_enemy_dist(tx, ty, current_seat);
                int imp = (cur_near == INT_MAX || nd == INT_MAX)
                              ? 0 : cur_near - nd;
                fprintf(legal,
                        "ACT move %s %d %d ; dist_improve=%d ; threat=%d\n",
                        u->name, tx, ty, imp,
                        move_threat(u, tx, ty));
                nacts++;
            }
            free(dist);
            free(parent);
            free(queue);
        }
    }

    /* pass (always) */
    fprintf(legal, "ACT pass ; pass_penalty=-50\n");
    nacts++;
    fclose(legal);

    /* --- step 3: brain_op via fork/exec --- */
    char *brain_argv[7];
    brain_argv[0] = (char *)brain_path;
    brain_argv[1] = (char *)"pick";
    brain_argv[2] = (char *)personalities_path;
    brain_argv[3] = (char *)personality;
    brain_argv[4] = legal_path;
    brain_argv[5] = (char *)seed_arg;
    brain_argv[6] = NULL;
    char brain_out[1024];
    int brain_exit = run_brain(brain_path, brain_argv, brain_out,
                               sizeof brain_out);
    if (brain_exit != 0) {
        printf("REFUSE | BRAIN | %d\n", brain_exit);
        return 3;
    }
    char action[ACT_TEXT_CAP];
    {
        char *t = trim(brain_out);
        /* brain_op prints one line; take the first line only. */
        char *nl = strchr(t, '\n');
        if (nl)
            *nl = '\0';
        snprintf(action, sizeof action, "%s", trim(t));
    }

    /* --- step 4: build the relay code sequence for the chosen action --- */
    int *codes = NULL;
    size_t ncodes = 0, codecap = 0;
    int relay_ok = 0;
    char words_buf[ACT_TEXT_CAP];
    snprintf(words_buf, sizeof words_buf, "%s", action);
    char *words[8];
    int nwords = 0;
    {
        char *p = words_buf;
        while (*p && nwords < 8) {
            while (*p == ' ' || *p == '\t')
                p++;
            if (!*p)
                break;
            words[nwords++] = p;
            while (*p && *p != ' ' && *p != '\t')
                p++;
            if (*p)
                *p++ = '\0';
        }
    }
    if (nwords >= 1 && strcmp(words[0], "pass") == 0 && nwords == 1) {
        codes_push(&codes, &ncodes, &codecap, KEY_PASS);
        relay_ok = 1;
    } else if (nwords == 3 && strcmp(words[0], "capture") == 0) {
        int ai = unit_find(units, nunits, words[1]);
        int ti = unit_find(units, nunits, words[2]);
        if (ai >= 0 && ti >= 0 && units[ai].has_spawn && units[ti].has_spawn &&
            manhattan(units[ai].x, units[ai].y, units[ti].x, units[ti].y) == 1) {
            int code = arrow_for_step(units[ti].x - units[ai].x,
                                      units[ti].y - units[ai].y);
            if (code >= 0) {
                codes_push(&codes, &ncodes, &codecap, KEY_ENTER);
                codes_push(&codes, &ncodes, &codecap, code);
                codes_push(&codes, &ncodes, &codecap, KEY_ENTER);
                relay_ok = 1;
            }
        }
    } else if (nwords == 4 && strcmp(words[0], "move") == 0) {
        int ui = unit_find(units, nunits, words[1]);
        int tx, ty;
        if (ui >= 0 && units[ui].has_spawn && parse_int(words[2], &tx) &&
            parse_int(words[3], &ty) &&
            tx >= 0 && tx < w && ty >= 0 && ty < h) {
            int budget = 0, have_budget = 0;
            for (size_t i = 0; i < nlim; i++)
                if (strcmp(lims[i].unit, words[1]) == 0) {
                    budget = lims[i].value;
                    have_budget = 1;
                    break;
                }
            if (!have_budget)
                have_budget = rule_lookup(rules, nrules, RK_MOVE_POINTS,
                                          units[ui].sheet, &budget);
            int *dist, *parent, *queue;
            size_t qlen;
            bfs_run(units[ui].x, units[ui].y, 0, &dist, &parent, &queue,
                    &qlen);
            int tidx = ty * w + tx;
            if (have_budget && dist[tidx] >= 1 && dist[tidx] <= budget) {
                codes_push(&codes, &ncodes, &codecap, KEY_ENTER);
                relay_ok = path_codes(parent, tx, ty, &codes, &ncodes,
                                      &codecap);
                if (relay_ok)
                    codes_push(&codes, &ncodes, &codecap, KEY_SPACE);
            }
            free(dist);
            free(parent);
            free(queue);
        }
    } else if (nwords == 5 && strcmp(words[0], "skill") == 0) {
        int ui = unit_find(units, nunits, words[1]);
        int tx, ty;
        if (ui >= 0 && units[ui].has_spawn && parse_int(words[3], &tx) &&
            parse_int(words[4], &ty) &&
            tx >= 0 && tx < w && ty >= 0 && ty < h) {
            int *dist, *parent, *queue;
            size_t qlen;
            bfs_run(units[ui].x, units[ui].y, 1, &dist, &parent, &queue,
                    &qlen);
            codes_push(&codes, &ncodes, &codecap, KEY_ENTER);
            int tidx = ty * w + tx;
            if (dist[tidx] >= 0) {
                relay_ok = path_codes(parent, tx, ty, &codes, &ncodes,
                                      &codecap);
            } else {
                /* Fallback (documented): direct Manhattan arrow sequence. */
                int cx = units[ui].x, cy = units[ui].y;
                relay_ok = 1;
                while (cx < tx) { codes_push(&codes, &ncodes, &codecap, KEY_RIGHT); cx++; }
                while (cx > tx) { codes_push(&codes, &ncodes, &codecap, KEY_LEFT); cx--; }
                while (cy < ty) { codes_push(&codes, &ncodes, &codecap, KEY_DOWN); cy++; }
                while (cy > ty) { codes_push(&codes, &ncodes, &codecap, KEY_UP); cy--; }
            }
            free(dist);
            free(parent);
            free(queue);
            if (relay_ok)
                codes_push(&codes, &ncodes, &codecap, KEY_ENTER);
        }
    }
    if (!relay_ok) {
        printf("REFUSE | BRAINACT | %s\n", action);
        free(codes);
        return 3;
    }

    FILE *relay = fopen(relay_path, "a");
    if (!relay)
        die2(relay_path, "cannot open relay file for append");
    for (size_t i = 0; i < ncodes; i++) {
        fprintf(relay, "KEY_PRESSED: %d\n", codes[i]);
        printf("RELAY | KEY_PRESSED: %d\n", codes[i]);
    }
    fclose(relay);
    printf("AI3 | %s | %s | %s | acts=%d\n",
           current_seat, personality, action, nacts);
    free(codes);
    (void)words;
    return 0;
}
