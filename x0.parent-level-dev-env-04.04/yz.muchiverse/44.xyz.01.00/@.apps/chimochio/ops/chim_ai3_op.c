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
 * [surv patch] Survival/diplo/chest/summon ACT candidates (build47):
 * [surv patch] needs derivation copies chim_life_op (SPAWN=0; own-seat TURN
 * [surv patch] ++hunger/thirst/fatigue; EAT resets hunger, DRINK thirst,
 * [surv patch] SLEEP fatigue; seat inventory = HARVEST qty - EAT count per
 * [surv patch] seat, insertion order; TRADE/PETCARE legs NOT mirrored,
 * [surv patch] task scope). RULE rows (first wins, malformed = exit 2):
 * [surv patch] hunger_line [3], thirst_line [absent -> hunger_line value;
 * [surv patch] DOCUMENTED analogy], tired_line [4], eat_heal [2] (heal on
 * [surv patch] eat = min(eat_heal, hp_max - clamped hp), raw eat_heal if
 * [surv patch] no hp_max row, life_op heal_capped form). ACT texts:
 * [surv patch]   eat <u> <item>    hunger>=hunger_line, first inventory
 * [surv patch]                     item (insertion order) with qty>0;
 * [surv cap]                       ; hunger_relief=min(hunger,10) ; heal=min(heal,10)
 * [surv patch]   drink <u>         thirst>=thirst_line AND no DRINK row since
 * [surv cap]                       the unit's last own-seat TURN;
 * [surv patch]                     ; thirst_relief=<t>
 * [surv cap]                       thirst_relief=min(thirst,10)
 * [surv patch]   sleep <u>         fatigue>=tired_line AND no SLEEP row since
 * [surv cap]                       the unit's last own-seat TURN;
 * [surv patch]                     ; energy_relief=<f>
 * [surv cap]                       energy_relief=min(fatigue,10)
 * [surv cap] Why: needs are unbounded counters and brain_op scores
 * [surv cap] feature*weight, so an uncapped sleep ACT outscored every
 * [surv cap] capture past fatigue ~40 and the AI spammed sleep. The cap
 * [surv cap] keeps the signal ("need is pressing") without swamping the
 * [surv cap] board; the since-turn gate suppresses a repeat ACT within one
 * [surv cap] turn (pass_penalty is unchanged). Nothing else changes.
 * [surv patch]   defend <u>        not defended AND (adjacent living enemy
 * [surv patch]                     beating it (enemy atk>unit def) OR
 * [surv patch]                     derived clamped HP <= hp_max/2);
 * [surv patch]                     ; threat_blocked=10 if the enemy-beats
 * [surv patch]                     condition holds else 5 (DOCUMENTED)
 * [surv patch]   diplo <u> <x> <y> enemy
 * [surv patch]                     adjacent living enemy, not defended,
 * [surv patch]                     capture_loyalty_max < loyalty <= max+3
 * [surv patch]                     (loyalty-3 <= max: diplo ENABLES loyalty
 * [surv patch]                     capture next turn); loyalty derived as
 * [surv patch]                     capture2 (loyalty_start + loyalty EFFECT
 * [surv patch]                     mp_delta sums); MP/cooldown NOT checked
 * [surv patch]                     here (chim_act_op/play refuse, auto
 * [surv patch]                     retries -- same precedent as capture);
 * [surv patch]                     ; loyalty_drop=3 ; cap_setup=400
 * [surv patch]   chest <u> <x> <y> Manhattan<=1 to an unused RULE chest
 * [surv patch]                     tile; ; chest_open=200
 * [surv patch]   summon <u> <name> <x> <y>
 * [surv patch]                     ONE candidate max: seat has unspent
 * [surv patch]                     summon right (CHEST prize=summon by
 * [surv patch]                     seat, no SUMMON by a unit of that seat;
 * [surv patch]                     summon_op derivation); name = first
 * [surv patch]                     fly-kind RULE summon in file order
 * [surv patch]                     whose name is unused (ground kinds are
 * [surv patch]                     NOT a fallback in v1 -- DOCUMENTED);
 * [surv patch]                     tile = first summon_op-legal tile
 * [surv patch]                     (in bounds, map!=W, no wallslot, fly
 * [surv patch]                     skips VOID, zone==summoner seat,
 * [surv patch]                     unoccupied by any spawned unit incl
 * [surv patch]                     dead) scanning Manhattan rings 0..6
 * [surv patch]                     around the summoner, row-major within
 * [surv patch]                     each ring; no legal tile -> no ACT;
 * [surv patch]                     ; summon_value=300. Units scanned in
 * [surv patch]                     spawn order, summons in RULE order.
 * [surv patch] Generation order: captures, skills, surv (eat, drink,
 * [surv patch] sleep, defend, diplo, chest, summon), moves, pass. The
 * [surv patch] 249 non-pass cap applies over ALL kinds in that order, so
 * [surv patch] surv ACTs are never trimmed by moves (moves trim first).
 * [surv patch] Relay Step 4: eat/drink/sleep/defend = ENTER select actor
 * [surv patch] + ENTER confirm (no cursor move); diplo/chest/summon =
 * [surv patch] ENTER select, cursor to target/landing (BFS cursor path
 * [surv patch] like skill, Manhattan fallback), ENTER confirm. HONESTY:
 * [surv patch] the live-editor applier for eat/drink/sleep/defend/
 * [surv patch] diplo/chest/summon is PHASE-2; headless auto_op (play
 * [surv patch] verbs) is the v1 consumer -- same limitation class as the
 * [surv patch] skill relay note below. Seeded choice unchanged (brain_op).
 * [/surv patch]
 * [evo patch] Evolution / conversion ACT candidates (SECRETS-BACKLOG-V2 item 7):
 * [evo patch] RULE rows `evo | <from> | <to> | <xp> [| chance=<permille>]` and
 * [evo patch] `convert | <from> | <to> | loyalty_below=<n> | chance=<permille>`
 * [evo patch] (legacy evo row without chance = 1000 = always). For each own
 * [evo patch] living unit, roll = sm64(sm64(sm64(seed) ^ turn_count) ^
 * [evo patch] spawn_seq) % 1000 (same code as chim_monster_op/play). Emits
 * [evo patch] `ACT evolve <u> ; evolve_value=200` when xp >= xp threshold and
 * [evo patch] roll < chance, and `ACT convert <u> ; convert_value=200` when
 * [evo patch] derived loyalty < n and roll < chance. Relay: ENTER + ENTER.
 * [evo patch] Generation is after surv ACTs and before moves.
 * [/evo patch]
 * [attn patch] Attention ordering + feature (chim_attention_op model):
 * [attn patch] the deterministic integer attention of a unit toward a target
 * [attn patch] (enemy/dist/hp/loyalty/value/threat terms weighted by
 * [attn patch] RULE | attention | <name> | <int>; defaults enemy 100, dist 10,
 * [attn patch] hp 5, loy 8, value 6, threat 20; range_cap attention_range
 * [attn patch] default 8; exp curve attention_exp default 30 20 30 30) is
 * [attn patch] computed in-process and used two ways:
 * [attn patch] (1) every capture and skill ACT line carries one more feature,
 * [attn patch]     ` ; attention=<n>` = the attacker's attention toward the
 * [attn patch]     target (heal skills: caster -> healed ally). brain_op picks
 * [attn patch]     it up automatically (WEIGHT | <pers> | attention | <n> rows
 * [attn patch]     in personalities.pdl; no brain change needed).
 * [attn patch] (2) within one unit's ACT generation the target units are
 * [attn patch]     visited in attention-DESCENDING order (ties: spawn order)
 * [attn patch]     instead of spawn order -- captures and skills alike.
 * [attn patch] Level in the value term is the xp_op curve over the unit's XP
 * [attn patch] gains (xp_gain_sum), NOT ai3's LEVEL-row level used for skill
 * [attn patch] gates. Attention weights all 0 => every score 0 => ties =>
 * [attn patch] spawn order => the pre-patch target order (negative control).
 * [attn patch] Rows: attention/attention_range/attention_exp malformed = exit 2.
 * [/attn patch]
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
#include <math.h> /* attn patch: pow/llround for the xp_op level curve */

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
    RK_LOYALTY_START, /* evo patch */ RK_EVO, RK_CONVERT, /* attn patch */ RK_CLASS,
    RK_KIND_COUNT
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
    /* surv patch start */ int hunger, thirst, fatigue; /* life_op needs */
    /* [surv cap patch] 1 = a SLEEP/DRINK row landed after this unit's last
     * own-seat TURN, so the ACT would be spam this turn (see header). */
    int slept_since_turn, drank_since_turn; /* surv patch end */
    /* lv patch start */ int level; /* derived level, default 1 */ /* lv patch end */
    /* waitcast ai3 patch start */ long soul_delta_sum; /* SOUL rows */ /* waitcast ai3 patch end */
    /* evo patch start */ long xp_balance; /* XP gains - legacy EVOLVE xp_spent */ /* evo patch end */
    /* attn patch start */ long xp_gain_sum; /* every XP row's amount, for the xp_op level curve */ /* attn patch end */
} Unit;

typedef struct {
    char sheet[NAME_CAP];
    int kind;
    int value;
    /* evo patch: RK_EVO chance in permille (1000 = legacy row = always) */
    int chance;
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
    /* waitcast ai3 patch start */ int soul_cost, crime_pts, wait_base; /* trailing soul=/crime=/wait= (skill grammar) */ /* waitcast ai3 patch end */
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

/* surv patch start: types for needs/inventory/chest/summon derivation */
typedef struct {
    char seat[NAME_CAP];
    char item[NAME_CAP];
    long long qty;
} SurvInv;

typedef struct {
    int x, y;
    char prize[NAME_CAP];
} SurvChestRule;

typedef struct {
    char name[NAME_CAP];
    char sheet[NAME_CAP];
    int ch;
    int is_fly;
} SurvSummonRule;

typedef struct {
    int x, y;
    char prize[NAME_CAP];
    char seat[NAME_CAP];
} SurvChestRow;

typedef struct {
    char unit[NAME_CAP];
    char name[NAME_CAP];
} SurvSummonRow;
/* surv patch end */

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
/* surv patch start */ static unsigned char *g_wallslot = NULL; /* wall!=0 (summon_op WALLSLOT) */ /* surv patch end */
static char *g_grid = NULL;               /* map.txt, 'W' = wall */
static const Rule *g_rules = NULL;
static size_t g_nrules = 0;
static int g_capture_max = 0, g_have_capture_max = 0;
static Unit **g_order = NULL;
static size_t g_norder = 0;
static char (*g_dead)[NAME_CAP] = NULL;
static size_t g_ndead = 0;
static char g_current_seat[NAME_CAP] = "";
/* surv patch start: life RULE values, first row wins (chim_life_op forms) */
static int g_surv_hunger_line = 3, g_surv_have_hunger = 0;
static int g_surv_thirst_line = 3, g_surv_have_thirst = 0;
static int g_surv_tired_line = 4, g_surv_have_tired = 0;
static int g_surv_eat_heal = 2, g_surv_have_eat_heal = 0;
/* surv patch end */
/* waitcast ai3 patch start: soul_start rows + wait knobs + pending casts
 * (CASTSTART pending until CAST/CASTSCRAP; skill_op semantics). */
typedef struct { char sheet[NAME_CAP]; int value; } WcSoulStart;
typedef struct { char unit[NAME_CAP]; char skill[NAME_CAP]; int start_turn; } WcPending;
static WcSoulStart *g_wc_soul_starts;
static size_t g_nwc_soul_starts, g_wc_soul_cap;
static int g_wc_wait_per_lv, g_wc_have_wpl;
static int g_wc_wait_late, g_wc_have_wlw;
static WcPending *g_wc_pends;
static size_t g_nwc_pends, g_wc_pendcap;
static int wc_soul_start_for(const char *sheet)
{
    for (size_t i = 0; i < g_nwc_soul_starts; i++)
        if (strcmp(g_wc_soul_starts[i].sheet, sheet) == 0)
            return g_wc_soul_starts[i].value;
    for (size_t i = 0; i < g_nwc_soul_starts; i++)
        if (strcmp(g_wc_soul_starts[i].sheet, "all") == 0)
            return g_wc_soul_starts[i].value;
    return 0;
}
static int wc_pending_find(const char *unit, const char *skill)
{
    for (size_t i = 0; i < g_nwc_pends; i++)
        if (strcmp(g_wc_pends[i].unit, unit) == 0 &&
            strcmp(g_wc_pends[i].skill, skill) == 0)
            return (int)i;
    return -1;
}
/* waitcast ai3 patch end */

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

/* attn patch start: deterministic integer attention, the chim_attention_op
 * model copied in-process (see that op's header for the arithmetic). The
 * level is the xp_op curve over xp_gain_sum; every rule lookup is unit name
 * first, then sheet (capture2's override order). */
#define ATTN_N 6
static const char *const g_attn_names[ATTN_N] = {
    "enemy", "dist", "hp", "loy", "value", "threat"
};
static int g_attn_w[ATTN_N] = { 100, 10, 5, 8, 6, 20 };
static int g_attn_have[ATTN_N];
static int g_attn_range = 8, g_attn_have_range;
static int g_attn_exp_basis = 30, g_attn_exp_extra = 20;
static int g_attn_exp_a = 30, g_attn_exp_b = 30, g_attn_have_exp;

static int attn_rule_find(int kind, const char *unit, const char *sheet,
                          int *out)
{
    for (size_t i = 0; i < g_nrules; i++)
        if (g_rules[i].kind == kind && strcmp(g_rules[i].sheet, unit) == 0) {
            if (out) *out = g_rules[i].value;
            return 1;
        }
    for (size_t i = 0; i < g_nrules; i++)
        if (g_rules[i].kind == kind && strcmp(g_rules[i].sheet, sheet) == 0) {
            if (out) *out = g_rules[i].value;
            return 1;
        }
    return 0;
}

static long long attn_exp_for_level(int lv)
{
    if (lv <= 1)
        return 0;
    double x = (double)(lv - 1);
    double v = (double)g_attn_exp_basis
             * pow(x, 0.9 + (double)g_attn_exp_a / 250.0)
             * (double)lv * (double)(lv + 1)
             / (6.0 + (double)lv * (double)lv / 50.0
                      / (double)g_attn_exp_b);
    v += (double)(lv - 1) * (double)g_attn_exp_extra;
    return (long long)llround(v);
}

static int attn_level_from_xp(long long xp)
{
    int best = 1;
    for (int lv = 2; lv <= 99; lv++) {
        if (attn_exp_for_level(lv) <= xp)
            best = lv;
        else
            break;
    }
    return best;
}

static int attn_hp_percent(const Unit *u)
{
    int hpmax;
    if (!attn_rule_find(RK_HP_MAX, u->name, u->sheet, &hpmax) || hpmax <= 0)
        return 100; /* documented: no hp row -> healthy */
    long long raw = (long long)hpmax + (long long)u->hp_delta_sum;
    long long pct = raw * 100 / (long long)hpmax;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    return (int)pct;
}

static int attn_loyalty_max(const Unit *u)
{
    int start;
    if (attn_rule_find(RK_LOYALTY_START, u->name, u->sheet, &start) ||
        attn_rule_find(RK_LOYALTY_START, "all", "all", &start))
        return start;
    return 5; /* documented default */
}

static long long attn_score(const Unit *me, const Unit *other)
{
    int terms[ATTN_N];
    terms[0] = strcmp(other->seat, me->seat) != 0;
    int md = manhattan(me->x, me->y, other->x, other->y);
    terms[1] = g_attn_range - md;
    if (terms[1] < 0) terms[1] = 0;
    terms[2] = (100 - attn_hp_percent(other)) / 10;
    int lmax = attn_loyalty_max(other);
    long loy = (long)lmax + other->loy_delta_sum;
    if (loy < 0) loy = 0;
    if (loy > (long)lmax) loy = lmax;
    terms[3] = lmax - (int)loy;
    terms[4] = attn_level_from_xp((long long)other->xp_gain_sum) +
               (attn_rule_find(RK_CLASS, other->name, other->sheet, NULL)
                    ? 10 : 0);
    int atk, def;
    terms[5] = attn_rule_find(RK_ATTACK, other->name, other->sheet, &atk) &&
               attn_rule_find(RK_DEFENCE, me->name, me->sheet, &def) &&
               atk > def;
    long long score = 0;
    for (int i = 0; i < ATTN_N; i++)
        score += (long long)g_attn_w[i] * (long long)terms[i];
    return score;
}

/* RULE | attention | <name> | <int> | attention_range | <n> |
 * attention_exp | <basis> | <extra> | <acc_a> | <acc_b>; 0 ok, 2 bad. */
static int attn_parse_rule(char *fields[], int nf, const char *path,
                           long lineno)
{
    if (strcmp(fields[1], "attention") == 0) {
        int v, which = -1;
        for (int i = 0; i < ATTN_N; i++)
            if (nf == 4 && strcmp(fields[2], g_attn_names[i]) == 0)
                which = i;
        if (nf != 4 || which < 0 || !parse_int(fields[3], &v)) {
            fprintf(stderr, "%s:%ld: bad attention weight row\n",
                    path, lineno);
            return 2;
        }
        if (!g_attn_have[which]) { /* first match wins */
            g_attn_w[which] = v;
            g_attn_have[which] = 1;
        }
    } else if (strcmp(fields[1], "attention_range") == 0) {
        int v;
        if (nf != 3 || !parse_int(fields[2], &v)) {
            fprintf(stderr, "%s:%ld: bad attention_range value\n",
                    path, lineno);
            return 2;
        }
        if (!g_attn_have_range) {
            g_attn_range = v;
            g_attn_have_range = 1;
        }
    } else {
        int b, e, aa, ab;
        if (nf != 6 || !parse_int(fields[2], &b) ||
            !parse_int(fields[3], &e) || !parse_int(fields[4], &aa) ||
            !parse_int(fields[5], &ab) || b < 0 || e < 0 || aa < 0 || ab <= 0) {
            fprintf(stderr, "%s:%ld: bad attention_exp row\n", path, lineno);
            return 2;
        }
        if (!g_attn_have_exp) {
            g_attn_exp_basis = b;
            g_attn_exp_extra = e;
            g_attn_exp_a = aa;
            g_attn_exp_b = ab;
            g_attn_have_exp = 1;
        }
    }
    return 0;
}

typedef struct { Unit *t; long long score; } AttnTgt;

static int attn_tgt_cmp(const void *a, const void *b)
{
    const AttnTgt *x = a, *y = b;
    if (x->score != y->score)
        return x->score < y->score ? 1 : -1;
    return x->t->spawn_seq - y->t->spawn_seq; /* tie: spawn order */
}

/* The living units other than me, attention descending (ties spawn
 * order); caller frees *out. */
static size_t attn_order_for(const Unit *me, AttnTgt **out)
{
    AttnTgt *arr = NULL;
    size_t n = 0, cap = 0;
    for (size_t i = 0; i < g_norder; i++) {
        Unit *o = g_order[i];
        if (o == me || !living(o))
            continue;
        if (n == cap) {
            cap = cap ? cap * 2 : 16;
            arr = xrealloc(arr, cap * sizeof *arr, "attn");
        }
        arr[n].t = o;
        arr[n].score = attn_score(me, o);
        n++;
    }
    if (n > 1)
        qsort(arr, n, sizeof *arr, attn_tgt_cmp);
    *out = arr;
    return n;
}
/* attn patch end */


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

/* surv patch start: inventory/zone/occupancy helpers + cursor relay.
 * These use only globals/files/flow already present (bfs_run, path_codes,
 * codes_push, units passed in); no existing helper is modified. */
/* [surv cap patch 2026-12-16] Survival feature cap. Needs are raw unbounded
 * counters (fatigue/hunger/thirst grow one per own turn, no ceiling), and
 * brain_op scores feature*weight, so one sleep ACT outscored every capture
 * once fatigue passed ~40. Cap each survival feature at 10: the value still
 * says "this need is pressing" without letting one ACT swamp the board. */
#define SURV_FEATURE_CAP 10
static int surv_feature(int raw)
{
    return raw > SURV_FEATURE_CAP ? SURV_FEATURE_CAP : raw;
}
static void surv_inv_add(SurvInv **arr, size_t *n, size_t *cap,
                         const char *seat, const char *item, long long delta)
{
    if (!seat || !*seat || !item || !*item)
        return;
    for (size_t i = 0; i < *n; i++)
        if (strcmp((*arr)[i].seat, seat) == 0 &&
            strcmp((*arr)[i].item, item) == 0) {
            (*arr)[i].qty += delta;
            return;
        }
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 16;
        *arr = xrealloc(*arr, *cap * sizeof **arr, "ledger");
    }
    memset(&(*arr)[*n], 0, sizeof **arr);
    snprintf((*arr)[*n].seat, sizeof (*arr)[*n].seat, "%s", seat);
    snprintf((*arr)[*n].item, sizeof (*arr)[*n].item, "%s", item);
    (*arr)[*n].qty = delta;
    (*n)++;
}

static const char *surv_zone_seat(int x, int y)
{
    int east = x >= g_w / 2;
    int south = y >= g_h / 2;
    if (!east && !south) return "P1";
    if (east && !south) return "P2";
    if (!east && south) return "P3";
    return "P4";
}

/* Occupied by ANY spawned unit (dead included) -- summon_op OCCUPIED. */
static int surv_occupied_spawned(const Unit *units, size_t nunits,
                                 int x, int y)
{
    for (size_t i = 0; i < nunits; i++)
        if (units[i].has_spawn && units[i].x == x && units[i].y == y)
            return 1;
    return 0;
}

/* Relay: ENTER select actor, cursor (BFS cursor-mode, Manhattan fallback
 * like skill) to (tx,ty), ENTER confirm. Returns 1 ok. */
static int surv_cursor_codes(const Unit *units, size_t nunits,
                             const char *uname, int tx, int ty,
                             int **codes, size_t *ncodes, size_t *cap)
{
    int ui = unit_find(units, nunits, uname);
    if (ui < 0 || !units[ui].has_spawn)
        return 0;
    if (tx < 0 || tx >= g_w || ty < 0 || ty >= g_h)
        return 0;
    int *dist, *parent, *queue;
    size_t qlen;
    bfs_run(units[ui].x, units[ui].y, 1, &dist, &parent, &queue, &qlen);
    codes_push(codes, ncodes, cap, KEY_ENTER);
    int tidx = ty * g_w + tx;
    int ok;
    if (dist[tidx] >= 0) {
        ok = path_codes(parent, tx, ty, codes, ncodes, cap);
    } else {
        int cx = units[ui].x, cy = units[ui].y;
        ok = 1;
        while (cx < tx) { codes_push(codes, ncodes, cap, KEY_RIGHT); cx++; }
        while (cx > tx) { codes_push(codes, ncodes, cap, KEY_LEFT); cx--; }
        while (cy < ty) { codes_push(codes, ncodes, cap, KEY_DOWN); cy++; }
        while (cy > ty) { codes_push(codes, ncodes, cap, KEY_UP); cy--; }
    }
    free(dist);
    free(parent);
    free(queue);
    if (ok)
        codes_push(codes, ncodes, cap, KEY_ENTER);
    return ok;
}
/* surv patch end */

/* evo patch start -------------------------------------------------------------------
 * Shared roll definition (SECRETS-BACKLOG-V2 item 7). This exact code lives in
 * chim_monster_op.c, chim_play_op.c and chim_ai3_op.c (no shared lib in this app):
 *   roll_permille = sm64(sm64(sm64(seed) ^ turn_counter) ^ unit_index) % 1000
 * where sm64 is the splitmix64 finaliser, seed is the trailing int of the INIT
 * row's seed field (else 1), turn_counter counts TURN rows and unit_index is the
 * 0-based SPAWN order index. The roll is never stored: every op derives it.
 */
static unsigned long long sm64(unsigned long long x)
{
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

static int roll_permille(unsigned long long seed, long long turns, int unit_index)
{
    unsigned long long h = sm64(seed);
    h = sm64(h ^ (unsigned long long)turns);
    h = sm64(h ^ (unsigned long long)unit_index);
    return (int)(h % 1000ULL);
}
/* evo patch end --------------------------------------------------------------------- */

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
    /* surv patch start */ g_wallslot = xrealloc(NULL, (size_t)w * (size_t)h, "cells.txt"); /* surv patch end */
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
                /* surv patch start */ g_wallslot[(size_t)crow * (size_t)w + (size_t)cx2] = (wl != 0); /* surv patch end */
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
    /* surv patch start: chest/summon RULE storage (main-local) */
    SurvChestRule *surv_chests = NULL;
    size_t n_surv_chests = 0, surv_chestcap = 0;
    SurvSummonRule *surv_summons = NULL;
    size_t n_surv_summons = 0, surv_summoncap = 0;
    /* surv patch end */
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
            /* waitcast ai3 patch start: trailing soul=/crime=/wait= after
             * optional lv=, in order, any subset (skill_op grammar). */
            sk.soul_cost = 0; sk.crime_pts = 0; sk.wait_base = 0;
            int lv_ok = 0;
            if (nf >= 8) {
                int idx = 8, stage = 0;
                lv_ok = 1;
                if (idx < nf && strncmp(fields[idx], "lv=", 3) == 0) {
                    if (!parse_kv_int(fields[idx], "lv=", &sk.req_level) ||
                        sk.req_level < 1 || sk.req_level > 99)
                        lv_ok = 0;
                    idx++;
                }
                while (lv_ok && idx < nf) {
                    if (stage == 0 && strncmp(fields[idx], "soul=", 5) == 0) {
                        if (!parse_kv_int(fields[idx], "soul=", &sk.soul_cost) || sk.soul_cost < 0) lv_ok = 0;
                        stage = 1;
                    } else if (stage <= 1 && strncmp(fields[idx], "crime=", 6) == 0) {
                        if (!parse_kv_int(fields[idx], "crime=", &sk.crime_pts) || sk.crime_pts < 0) lv_ok = 0;
                        stage = 2;
                    } else if (stage <= 2 && strncmp(fields[idx], "wait=", 5) == 0) {
                        if (!parse_kv_int(fields[idx], "wait=", &sk.wait_base) || sk.wait_base < 0) lv_ok = 0;
                        stage = 3;
                    } else lv_ok = 0;
                    idx++;
                }
            }
            /* waitcast ai3 patch end */
            /* lv patch end */
            if (!lv_ok ||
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
        /* waitcast ai3 patch start: soul_start / wait knobs */
        } else if (strcmp(fields[1], "soul_start") == 0) {
            int v;
            if (nf != 4 || !*fields[2] || !parse_int(fields[3], &v) || v < 0) {
                fprintf(stderr, "%s:%ld: bad soul_start value '%s'\n",
                        rules_path, lineno, nf >= 4 ? fields[3] : "");
                return 2;
            }
            if (g_nwc_soul_starts == g_wc_soul_cap) {
                g_wc_soul_cap = g_wc_soul_cap ? g_wc_soul_cap * 2 : 16;
                g_wc_soul_starts = xrealloc(g_wc_soul_starts,
                                            g_wc_soul_cap * sizeof *g_wc_soul_starts,
                                            rules_path);
            }
            snprintf(g_wc_soul_starts[g_nwc_soul_starts].sheet,
                     sizeof g_wc_soul_starts[g_nwc_soul_starts].sheet, "%s", fields[2]);
            g_wc_soul_starts[g_nwc_soul_starts].value = v;
            g_nwc_soul_starts++;
        } else if (strcmp(fields[1], "wait_per_lv") == 0 ||
                   strcmp(fields[1], "wait_late_window") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v) || v < 0) {
                fprintf(stderr, "%s:%ld: bad %s value '%s'\n",
                        rules_path, lineno, fields[1],
                        nf >= 3 ? fields[2] : "");
                return 2;
            }
            if (strcmp(fields[1], "wait_per_lv") == 0) {
                if (!g_wc_have_wpl) { g_wc_wait_per_lv = v; g_wc_have_wpl = 1; }
            } else {
                if (!g_wc_have_wlw) { g_wc_wait_late = v; g_wc_have_wlw = 1; }
            }
        /* waitcast ai3 patch end */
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
        /* surv patch start: life/chest/summon RULE rows (life_op and
         * summon_op forms; first wins for scalar rows, malformed=exit2) */
        } else if (strcmp(fields[1], "hunger_line") == 0 ||
                   strcmp(fields[1], "thirst_line") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v)) {
                fprintf(stderr, "%s:%ld: bad %s value '%s'\n",
                        rules_path, lineno, fields[1],
                        nf >= 3 ? fields[2] : "");
                return 2;
            }
            if (strcmp(fields[1], "hunger_line") == 0) {
                if (!g_surv_have_hunger) {
                    g_surv_hunger_line = v;
                    g_surv_have_hunger = 1;
                }
            } else if (!g_surv_have_thirst) {
                g_surv_thirst_line = v;
                g_surv_have_thirst = 1;
            }
        } else if (strcmp(fields[1], "tired_line") == 0 ||
                   strcmp(fields[1], "eat_heal") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v) || v < 0) {
                fprintf(stderr, "%s:%ld: bad %s value '%s'\n",
                        rules_path, lineno, fields[1],
                        nf >= 3 ? fields[2] : "");
                return 2;
            }
            if (strcmp(fields[1], "tired_line") == 0) {
                if (!g_surv_have_tired) {
                    g_surv_tired_line = v;
                    g_surv_have_tired = 1;
                }
            } else if (!g_surv_have_eat_heal) {
                g_surv_eat_heal = v;
                g_surv_have_eat_heal = 1;
            }
        } else if (strcmp(fields[1], "chest") == 0) {
            SurvChestRule cr;
            memset(&cr, 0, sizeof cr);
            const char *pv = nf == 4 ? fields[3] + 6 : "";
            int tok_ok = nf == 4 && strncmp(fields[3], "prize=", 6) == 0 &&
                         *pv && strlen(pv) < sizeof cr.prize;
            if (tok_ok)
                for (const char *p = pv; *p; p++)
                    if (isspace((unsigned char)*p) || *p == '=')
                        tok_ok = 0;
            if (nf != 4 || !parse_pair(fields[2], &cr.x, &cr.y) || !tok_ok) {
                fprintf(stderr, "%s:%ld: bad chest RULE row\n", rules_path, lineno);
                return 2;
            }
            snprintf(cr.prize, sizeof cr.prize, "%s", pv);
            if (n_surv_chests == surv_chestcap) {
                surv_chestcap = surv_chestcap ? surv_chestcap * 2 : 16;
                surv_chests = xrealloc(surv_chests,
                                       surv_chestcap * sizeof *surv_chests,
                                       rules_path);
            }
            surv_chests[n_surv_chests++] = cr;
        } else if (strcmp(fields[1], "summon") == 0) {
            SurvSummonRule sr;
            memset(&sr, 0, sizeof sr);
            int ch, hx, hy;
            if (nf != 7 || !*fields[2] ||
                strncmp(fields[3], "sheet=", 6) != 0 || !fields[3][6] ||
                strlen(fields[3] + 6) >= sizeof sr.sheet ||
                !parse_kv_int(fields[4], "char=", &ch) || ch < 0 ||
                (strcmp(fields[5], "kind=ground") != 0 &&
                 strcmp(fields[5], "kind=fly") != 0) ||
                strncmp(fields[6], "home=", 5) != 0 ||
                !parse_pair(fields[6] + 5, &hx, &hy)) {
                fprintf(stderr, "%s:%ld: bad summon RULE row\n",
                        rules_path, lineno);
                return 2;
            }
            (void)hx; (void)hy;
            snprintf(sr.name, sizeof sr.name, "%s", fields[2]);
            snprintf(sr.sheet, sizeof sr.sheet, "%s", fields[3] + 6);
            sr.ch = ch;
            sr.is_fly = (strcmp(fields[5], "kind=fly") == 0);
            if (n_surv_summons == surv_summoncap) {
                surv_summoncap = surv_summoncap ? surv_summoncap * 2 : 16;
                surv_summons = xrealloc(surv_summons,
                                        surv_summoncap * sizeof *surv_summons,
                                        rules_path);
            }
            surv_summons[n_surv_summons++] = sr;
        /* surv patch end */
        /* evo patch start: RULE | evo | <from> | <to> | <xp> [| chance=<p>] */
        } else if (strcmp(fields[1], "evo") == 0) {
            int th, ch = 1000;
            if ((nf != 5 && nf != 6) || !parse_int(fields[4], &th) || th < 0 ||
                (nf == 6 &&
                 (strncmp(fields[5], "chance=", 7) != 0 ||
                  !parse_int(fields[5] + 7, &ch) || ch < 0 || ch > 1000))) {
                fprintf(stderr, "%s:%ld: bad evo RULE row\n",
                        rules_path, lineno);
                return 2;
            }
            if (nrules == rulecap) {
                rulecap = rulecap ? rulecap * 2 : 16;
                rules = xrealloc(rules, rulecap * sizeof *rules, rules_path);
            }
            snprintf(rules[nrules].sheet, sizeof rules[nrules].sheet,
                     "%s", fields[2]);
            rules[nrules].kind = RK_EVO;
            rules[nrules].value = th;
            rules[nrules].chance = ch;
            nrules++;
        /* evo patch: RULE | convert | <from> | <to> | loyalty_below=<n> | chance=<p> */
        } else if (strcmp(fields[1], "convert") == 0) {
            int ch;
            if (nf != 6 || !*fields[3] ||
                strncmp(fields[4], "loyalty_below=", 14) != 0 ||
                strncmp(fields[5], "chance=", 7) != 0 ||
                !parse_int(fields[5] + 7, &ch) || ch < 0 || ch > 1000) {
                fprintf(stderr, "%s:%ld: bad convert RULE row\n",
                        rules_path, lineno);
                return 2;
            }
            int below;
            if (!parse_int(fields[4] + 14, &below) || below < 0) {
                fprintf(stderr, "%s:%ld: bad convert loyalty_below\n",
                        rules_path, lineno);
                return 2;
            }
            if (nrules == rulecap) {
                rulecap = rulecap ? rulecap * 2 : 16;
                rules = xrealloc(rules, rulecap * sizeof *rules, rules_path);
            }
            snprintf(rules[nrules].sheet, sizeof rules[nrules].sheet,
                     "%s", fields[2]);
            rules[nrules].kind = RK_CONVERT;
            rules[nrules].value = below;
            rules[nrules].chance = ch;
            nrules++;
        /* evo patch end */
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
        /* attn patch start: attention model RULE rows + class rows */
        } else if (strcmp(fields[1], "attention") == 0 ||
                   strcmp(fields[1], "attention_range") == 0 ||
                   strcmp(fields[1], "attention_exp") == 0) {
            if (attn_parse_rule(fields, nf, rules_path, lineno) != 0)
                return 2;
        } else if (nf == 4 && strcmp(fields[1], "class") == 0) {
            if (nrules == rulecap) {
                rulecap = rulecap ? rulecap * 2 : 16;
                rules = xrealloc(rules, rulecap * sizeof *rules,
                                 rules_path);
            }
            snprintf(rules[nrules].sheet, sizeof rules[nrules].sheet,
                     "%s", fields[2]);
            rules[nrules].kind = RK_CLASS;
            rules[nrules].value = 0;
            nrules++;
        /* attn patch end */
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
    /* surv patch start: inventory + CHEST/SUMMON row storage */
    SurvInv *surv_invs = NULL;
    size_t n_surv_invs = 0, surv_invcap = 0;
    SurvChestRow *surv_chestrows = NULL;
    size_t n_surv_chestrows = 0, surv_chestrowcap = 0;
    SurvSummonRow *surv_summonrows = NULL;
    size_t n_surv_summonrows = 0, surv_summonrowcap = 0;
    /* surv patch end */
    char current_seat[NAME_CAP] = "";
    int current_turn = 0, have_turn = 0;
    int next_spawn_seq = 0;
    /* evo patch start: roll inputs (never stored; derived on replay) */
    unsigned long long roll_seed = 1;
    long long turn_count = 0;
    /* evo patch end */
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
        /* evo patch start: INIT seed (trailing int of its seed field, else 1) */
        if (strcmp(fields[0], "INIT") == 0) {
            for (int fi = 1; fi + 1 < nf; fi++) {
                int sv;
                if (strcmp(fields[fi], "seed") == 0 &&
                    parse_int(fields[fi + 1], &sv)) {
                    roll_seed = (unsigned long long)(long long)sv;
                    break;
                }
            }
        /* evo patch end */
        } else if (strcmp(fields[0], "SEAT") == 0) {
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
            /* [surv cap patch] a new own turn re-arms sleep/drink ACTs */
            u->slept_since_turn = u->drank_since_turn = 0;
            /* surv patch start */ u->hunger = u->thirst = u->fatigue = 0; /* surv patch end */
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
        /* evo patch start: XP gains and EVOLVE sheet changes */
        } else if (strcmp(fields[0], "XP") == 0) {
            int gain;
            if (nf >= 4 && parse_int(fields[3], &gain)) {
                /* legacy monster form: XP | u | src | +<n> | ... */
            } else if (nf >= 3 && parse_int(fields[2], &gain)) {
                /* chim_play_op form: XP | u | <amt> | <source> */
            } else {
                fprintf(stderr, "%s:%ld: bad XP row\n", ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].xp_balance += gain;
            /* attn patch start: the xp_op level curve's input */
            units[idx].xp_gain_sum += gain;
            /* attn patch end */
        } else if (strcmp(fields[0], "EVOLVE") == 0) {
            if (nf >= 4) {
                int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
                snprintf(units[idx].sheet, sizeof units[idx].sheet,
                         "%s", fields[3]);
                int spent;
                if (nf >= 6 && strcmp(fields[4], "xp_spent") == 0 &&
                    parse_int(fields[5], &spent))
                    units[idx].xp_balance -= spent;
            }
        /* evo patch end */
        } else if (strcmp(fields[0], "TURN") == 0) {
            int turn_no;
            if (nf < 3 || !parse_int(fields[1], &turn_no)) {
                fprintf(stderr, "%s:%ld: bad TURN row\n", ledger_path, lineno);
                return 2;
            }
            snprintf(current_seat, sizeof current_seat, "%s", fields[2]);
            current_turn = turn_no;
            have_turn = 1;
            /* evo patch: turn_counter = count of TURN rows */
            turn_count++;
            for (size_t i = 0; i < nunits; i++) {
                Unit *u = &units[i];
                if (!u->has_spawn || strcmp(u->seat, fields[2]) != 0)
                    continue;
                u->defended = 0; /* capture2 */
                /* surv patch start */ u->hunger++; u->thirst++; u->fatigue++; /* life_op own-seat TURN */ /* surv patch end */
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
        /* surv patch start: needs/inventory/chest/summon replay
         * (life_op forms for HARVEST/EAT/DRINK/SLEEP, summon_op forms
         * for CHEST/SUMMON; malformed relevant rows exit 2) */
        else if (strcmp(fields[0], "HARVEST") == 0) {
            int fx, fy, qty;
            if (nf < 5 || !parse_pair(fields[2], &fx, &fy) ||
                !parse_int(fields[4], &qty)) {
                fprintf(stderr, "%s:%ld: bad HARVEST row\n",
                        ledger_path, lineno);
                return 2;
            }
            (void)fx; (void)fy;
            int idx = unit_find(units, nunits, fields[1]);
            if (idx >= 0 && units[idx].has_spawn)
                surv_inv_add(&surv_invs, &n_surv_invs, &surv_invcap,
                             units[idx].seat, fields[3], qty);
        } else if (strcmp(fields[0], "EAT") == 0) {
            if (nf < 3) {
                fprintf(stderr, "%s:%ld: bad EAT row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            if (units[idx].has_spawn) {
                units[idx].hunger = 0;
                surv_inv_add(&surv_invs, &n_surv_invs, &surv_invcap,
                             units[idx].seat, fields[2], -1);
            }
        } else if (strcmp(fields[0], "DRINK") == 0) {
            if (nf < 2) {
                fprintf(stderr, "%s:%ld: bad DRINK row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            if (units[idx].has_spawn) {
                units[idx].thirst = 0;
                units[idx].drank_since_turn = 1; /* [surv cap patch] */
            }
        } else if (strcmp(fields[0], "SLEEP") == 0) {
            if (nf < 2) {
                fprintf(stderr, "%s:%ld: bad SLEEP row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            if (units[idx].has_spawn) {
                units[idx].fatigue = 0;
                units[idx].slept_since_turn = 1; /* [surv cap patch] */
            }
        } else if (strcmp(fields[0], "CHEST") == 0) {
            SurvChestRow cr;
            int cx2, cy2;
            memset(&cr, 0, sizeof cr);
            if (nf != 7 || !*fields[1] ||
                !parse_pair(fields[2], &cx2, &cy2) ||
                strcmp(fields[3], "prize") != 0 || !*fields[4] ||
                strcmp(fields[5], "seat") != 0 || !*fields[6]) {
                fprintf(stderr, "%s:%ld: bad CHEST row\n",
                        ledger_path, lineno);
                return 2;
            }
            cr.x = cx2; cr.y = cy2;
            snprintf(cr.prize, sizeof cr.prize, "%s", fields[4]);
            snprintf(cr.seat, sizeof cr.seat, "%s", fields[6]);
            if (n_surv_chestrows == surv_chestrowcap) {
                surv_chestrowcap = surv_chestrowcap ? surv_chestrowcap * 2 : 16;
                surv_chestrows = xrealloc(surv_chestrows,
                                          surv_chestrowcap * sizeof *surv_chestrows,
                                          ledger_path);
            }
            surv_chestrows[n_surv_chestrows++] = cr;
        } else if (strcmp(fields[0], "SUMMON") == 0) {
            SurvSummonRow sr;
            int sx2, sy2, turn_no2;
            memset(&sr, 0, sizeof sr);
            if (nf != 9 || !*fields[1] || !*fields[2] ||
                strcmp(fields[3], "as") != 0 || !*fields[4] ||
                strcmp(fields[5], "at") != 0 ||
                !parse_pair(fields[6], &sx2, &sy2) ||
                strcmp(fields[7], "turn") != 0 ||
                !parse_int(fields[8], &turn_no2)) {
                fprintf(stderr, "%s:%ld: bad SUMMON row\n",
                        ledger_path, lineno);
                return 2;
            }
            (void)sx2; (void)sy2; (void)turn_no2;
            snprintf(sr.unit, sizeof sr.unit, "%s", fields[1]);
            snprintf(sr.name, sizeof sr.name, "%s", fields[2]);
            if (n_surv_summonrows == surv_summonrowcap) {
                surv_summonrowcap = surv_summonrowcap ? surv_summonrowcap * 2 : 16;
                surv_summonrows = xrealloc(surv_summonrows,
                                           surv_summonrowcap * sizeof *surv_summonrows,
                                           ledger_path);
            }
            surv_summonrows[n_surv_summonrows++] = sr;
        }
        /* surv patch end */
        /* waitcast ai3 patch start: SOUL / CASTSTART / CAST / CASTSCRAP
         * replay (skill_op waitcast semantics; malformed exit 2). */
        else if (strcmp(fields[0], "SOUL") == 0) {
            int delta;
            if (nf != 4 || !*fields[1] || !parse_int(fields[2], &delta) || !*fields[3]) {
                fprintf(stderr, "%s:%ld: bad SOUL row\n", ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].soul_delta_sum += delta;
        } else if (strcmp(fields[0], "CASTSTART") == 0 ||
                   strcmp(fields[0], "CAST") == 0 ||
                   strcmp(fields[0], "CASTSCRAP") == 0) {
            int is_start = strcmp(fields[0], "CASTSTART") == 0;
            int is_cast = strcmp(fields[0], "CAST") == 0;
            int turn_no = 0, tok_ok = 1;
            if (is_start || is_cast) {
                if (nf != 4 || !*fields[1] || !*fields[2]) tok_ok = 0;
                else if (strncmp(fields[3], "turn=", 5) == 0)
                    tok_ok = parse_kv_int(fields[3], "turn=", &turn_no);
                else tok_ok = parse_int(fields[3], &turn_no);
            } else {
                if (nf < 3 || nf > 4 || !*fields[1] || !*fields[2]) tok_ok = 0;
                else if (nf == 4) {
                    if (strncmp(fields[3], "turn=", 5) == 0)
                        tok_ok = parse_kv_int(fields[3], "turn=", &turn_no);
                    else tok_ok = parse_int(fields[3], &turn_no);
                }
            }
            if (!tok_ok) {
                fprintf(stderr, "%s:%ld: bad %s row\n", ledger_path, lineno, fields[0]);
                return 2;
            }
            int pi = wc_pending_find(fields[1], fields[2]);
            if (is_start) {
                if (pi >= 0) {
                    g_wc_pends[pi].start_turn = turn_no;
                } else {
                    if (g_nwc_pends == g_wc_pendcap) {
                        g_wc_pendcap = g_wc_pendcap ? g_wc_pendcap * 2 : 16;
                        g_wc_pends = xrealloc(g_wc_pends,
                                              g_wc_pendcap * sizeof *g_wc_pends,
                                              ledger_path);
                    }
                    snprintf(g_wc_pends[g_nwc_pends].unit, sizeof g_wc_pends[g_nwc_pends].unit, "%s", fields[1]);
                    snprintf(g_wc_pends[g_nwc_pends].skill, sizeof g_wc_pends[g_nwc_pends].skill, "%s", fields[2]);
                    g_wc_pends[g_nwc_pends].start_turn = turn_no;
                    g_nwc_pends++;
                }
            } else if (pi >= 0) {
                g_wc_pends[pi].unit[0] = '\0'; /* CAST/CASTSCRAP clears */
            }
        }
        /* waitcast ai3 patch end */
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
        /* attn patch start: target units by attention desc (ties spawn) */
        AttnTgt *tg = NULL;
        size_t ntg = attn_order_for(u, &tg);
        for (size_t oj = 0; oj < ntg; oj++) {
            Unit *e = tg[oj].t;
            long long attn = tg[oj].score;
        /* attn patch end */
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
                        "king_cap=%d ; dmg=0 ; heal=0 ; attention=%lld\n",
                        u->name, e->name, banker, king, attn);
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
                            "king_cap=%d ; dmg=%d ; heal=0 ; attention=%lld\n",
                            u->name, e->name, cap, banker, king, atk - def,
                            attn);
                    nacts++;
                }
            }
        }
        /* attn patch start */
        free(tg);
        /* attn patch end */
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
        /* attn patch start: target units by attention desc (ties spawn) */
        AttnTgt *tg = NULL;
        size_t ntg = attn_order_for(u, &tg);
        /* attn patch end */
        for (size_t si = 0; si < nskills; si++) {
            const Skill *sk = &skills[si];
            /* lv patch start: LEVEL gate (right after NOSKILL in
             * skill_op); excluded silently like other illegal
             * candidates -- no ACT line. */
            /* waitcast ai3 patch: LEVEL waived for wait>0 skills (gap
             * priced as wait, skill_op semantics); soul gate next. */
            if (sk->wait_base == 0 && u->level < sk->req_level)
                continue;
            if (sk->soul_cost > 0) {
                long bal = (long)wc_soul_start_for(u->sheet) + u->soul_delta_sum;
                if (bal < sk->soul_cost)
                    continue;
            }
            if (sk->wait_base > 0) {
                long gap = (long)sk->req_level - (long)u->level;
                long eff = (long)sk->wait_base +
                           (gap > 0 ? gap * (long)g_wc_wait_per_lv : 0);
                int pi = wc_pending_find(u->name, sk->name);
                if (pi >= 0) {
                    long ready = (long)g_wc_pends[pi].start_turn + eff;
                    if ((long)current_turn < ready ||
                        (long)current_turn > ready + (long)g_wc_wait_late)
                        continue; /* NOTREADY/STALE: no candidate */
                }
            }
            /* lv patch end */
            if (u->mp < sk->cost_mp)
                continue;
            int found_cd = 0;
            int cd_until = cooldown_until(cds, ncds, u->name, sk->name,
                                          &found_cd);
            if (found_cd && current_turn < cd_until)
                continue;
            for (size_t oj = 0; oj < ntg; oj++) {
                Unit *tgt = tg[oj].t;
                long long attn = tg[oj].score;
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
                            "banker_cap=0 ; king_cap=0 ; attention=%lld\n",
                            u->name, sk->name, tgt->x, tgt->y, sk->power,
                            attn);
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
                            "banker_cap=%d ; king_cap=%d ; attention=%lld\n",
                            u->name, sk->name, tgt->x, tgt->y, sk->power,
                            banker, king, attn);
                    nacts++;
                }
            }
        }
        /* attn patch start */
        free(tg);
        /* attn patch end */
    }

    /* surv patch start: survival/diplo/chest/summon candidates.
     * Generated AFTER captures/skills and BEFORE moves; every emit is
     * gated by nacts < NONPASS_CAP, so the 249 cap applies over all
     * kinds and moves (generated last) trim first. See header. */
    {
        int thirst_line = g_surv_have_thirst ? g_surv_thirst_line
                                             : g_surv_hunger_line;
        /* eat: hunger>=hunger_line, first inventory item (insertion
         * order) of the unit's seat with qty>0. */
        for (size_t oi = 0; oi < norder; oi++) {
            Unit *u = order[oi];
            if (!living(u) || strcmp(u->seat, current_seat) != 0)
                continue;
            if (u->hunger < g_surv_hunger_line)
                continue;
            const char *item = NULL;
            for (size_t ii = 0; ii < n_surv_invs; ii++)
                if (strcmp(surv_invs[ii].seat, current_seat) == 0 &&
                    surv_invs[ii].qty > 0) {
                    item = surv_invs[ii].item;
                    break;
                }
            if (!item || nacts >= NONPASS_CAP)
                continue;
            int heal = g_surv_eat_heal;
            int hpmax_r;
            if (rule_lookup(rules, nrules, RK_HP_MAX, u->sheet, &hpmax_r)) {
                int missing = hpmax_r - u->hp_skill;
                if (missing < 0)
                    missing = 0;
                if (heal > missing)
                    heal = missing;
            }
            fprintf(legal, "ACT eat %s %s ; hunger_relief=%d ; heal=%d\n",
                    u->name, item, surv_feature(u->hunger),
                    surv_feature(heal));
            nacts++;
        }
        /* drink: thirst>=thirst_line (hunger_line value if no
         * thirst_line row -- documented analogy) AND no DRINK since this
         * unit's last own turn ([surv cap patch]: no spam). */
        for (size_t oi = 0; oi < norder; oi++) {
            Unit *u = order[oi];
            if (!living(u) || strcmp(u->seat, current_seat) != 0)
                continue;
            if (u->thirst < thirst_line || u->drank_since_turn ||
                nacts >= NONPASS_CAP)
                continue;
            fprintf(legal, "ACT drink %s ; thirst_relief=%d\n",
                    u->name, surv_feature(u->thirst));
            nacts++;
        }
        /* sleep: fatigue>=tired_line AND no SLEEP since this unit's last
         * own turn ([surv cap patch]: no spam). */
        for (size_t oi = 0; oi < norder; oi++) {
            Unit *u = order[oi];
            if (!living(u) || strcmp(u->seat, current_seat) != 0)
                continue;
            if (u->fatigue < g_surv_tired_line || u->slept_since_turn ||
                nacts >= NONPASS_CAP)
                continue;
            fprintf(legal, "ACT sleep %s ; energy_relief=%d\n",
                    u->name, surv_feature(u->fatigue));
            nacts++;
        }
        /* defend: not defended AND (adjacent living enemy beating it
         * OR clamped HP <= hp_max/2). threat_blocked 10/5 documented. */
        for (size_t oi = 0; oi < norder; oi++) {
            Unit *u = order[oi];
            if (!living(u) || strcmp(u->seat, current_seat) != 0)
                continue;
            if (u->defended || nacts >= NONPASS_CAP)
                continue;
            int enemy_beats = 0;
            for (size_t oj = 0; oj < norder; oj++) {
                Unit *e = order[oj];
                if (!living(e) || strcmp(e->seat, current_seat) == 0)
                    continue;
                if (manhattan(u->x, u->y, e->x, e->y) != 1)
                    continue;
                if (beats(e, u)) {
                    enemy_beats = 1;
                    break;
                }
            }
            int hpmax_r;
            int low_hp = rule_lookup(rules, nrules, RK_HP_MAX, u->sheet,
                                     &hpmax_r) &&
                         u->hp_skill <= hpmax_r / 2;
            if (!enemy_beats && !low_hp)
                continue;
            fprintf(legal, "ACT defend %s ; threat_blocked=%d\n",
                    u->name, enemy_beats ? 10 : 5);
            nacts++;
        }
        /* diplo: adjacent living enemy, not defended, loyalty in
         * (capture_loyalty_max, capture_loyalty_max+3]. */
        for (size_t oi = 0; oi < norder; oi++) {
            Unit *u = order[oi];
            if (!living(u) || strcmp(u->seat, current_seat) != 0)
                continue;
            for (size_t oj = 0; oj < norder; oj++) {
                Unit *e = order[oj];
                if (!living(e) || strcmp(e->seat, current_seat) == 0)
                    continue;
                if (e->defended || !g_have_capture_max)
                    continue;
                if (manhattan(u->x, u->y, e->x, e->y) != 1)
                    continue;
                long loy;
                if (!loyalty_of(e, &loy))
                    continue;
                if (!(loy > (long)g_capture_max &&
                      loy - 3 <= (long)g_capture_max))
                    continue;
                if (nacts >= NONPASS_CAP)
                    continue;
                fprintf(legal,
                        "ACT diplo %s %d %d enemy ; loyalty_drop=3 ; cap_setup=400\n",
                        u->name, e->x, e->y);
                nacts++;
            }
        }
        /* chest: Manhattan<=1 to a RULE chest tile not yet USED. */
        for (size_t oi = 0; oi < norder; oi++) {
            Unit *u = order[oi];
            if (!living(u) || strcmp(u->seat, current_seat) != 0)
                continue;
            for (size_t ci = 0; ci < n_surv_chests; ci++) {
                int cx = surv_chests[ci].x, cy = surv_chests[ci].y;
                if (manhattan(u->x, u->y, cx, cy) > 1)
                    continue;
                int used = 0;
                for (size_t ri = 0; ri < n_surv_chestrows; ri++)
                    if (surv_chestrows[ri].x == cx &&
                        surv_chestrows[ri].y == cy)
                        used = 1;
                if (used || nacts >= NONPASS_CAP)
                    continue;
                fprintf(legal, "ACT chest %s %d %d ; chest_open=200\n",
                        u->name, cx, cy);
                nacts++;
            }
        }
        /* summon: ONE candidate max (see header). */
        {
            int have_right = 0;
            for (size_t ri = 0; ri < n_surv_chestrows; ri++)
                if (strcmp(surv_chestrows[ri].prize, "summon") == 0 &&
                    strcmp(surv_chestrows[ri].seat, current_seat) == 0)
                    have_right = 1;
            if (have_right)
                for (size_t ri = 0; ri < n_surv_summonrows; ri++) {
                    int si = unit_find(units, nunits,
                                       surv_summonrows[ri].unit);
                    if (si >= 0 && units[si].has_spawn &&
                        strcmp(units[si].seat, current_seat) == 0) {
                        have_right = 0;
                        break;
                    }
                }
            int emitted = 0;
            for (size_t oi = 0; oi < norder && have_right && !emitted &&
                 nacts < NONPASS_CAP; oi++) {
                Unit *u = order[oi];
                if (!living(u) || strcmp(u->seat, current_seat) != 0)
                    continue;
                for (size_t si = 0; si < n_surv_summons && !emitted; si++) {
                    const SurvSummonRule *sr = &surv_summons[si];
                    if (!sr->is_fly)
                        continue;
                    int name_used = 0;
                    for (size_t ri = 0; ri < n_surv_summonrows; ri++)
                        if (strcmp(surv_summonrows[ri].name, sr->name) == 0)
                            name_used = 1;
                    if (name_used)
                        continue;
                    int lx = -1, ly = -1;
                    for (int ring = 0; ring <= 6 && lx < 0; ring++)
                        for (int ty2 = u->y - ring; ty2 <= u->y + ring &&
                             lx < 0; ty2++)
                            for (int tx2 = u->x - ring; tx2 <= u->x + ring;
                                 tx2++) {
                                if (manhattan(u->x, u->y, tx2, ty2) != ring)
                                    continue;
                                if (tx2 < 0 || tx2 >= w || ty2 < 0 || ty2 >= h)
                                    continue;
                                size_t tidx2 = (size_t)ty2 * (size_t)w + (size_t)tx2;
                                if (g_grid[tidx2] == 'W')
                                    continue;
                                if (g_wallslot[tidx2])
                                    continue;
                                /* fly: VOID skipped (summon_op) */
                                if (strcmp(surv_zone_seat(tx2, ty2),
                                           current_seat) != 0)
                                    continue;
                                if (surv_occupied_spawned(units, nunits,
                                                          tx2, ty2))
                                    continue;
                                lx = tx2;
                                ly = ty2;
                                break;
                            }
                    if (lx < 0)
                        continue;
                    fprintf(legal,
                            "ACT summon %s %s %d %d ; summon_value=300\n",
                            u->name, sr->name, lx, ly);
                    nacts++;
                    emitted = 1;
                }
            }
        }
    }
    /* surv patch end */

    /* evo patch start: evolution / loyalty-conversion candidates. The roll is
     * the shared derivation above (seed, TURN count, 0-based SPAWN index), so
     * play's evolve/convert see the same number. */
    for (size_t oi = 0; oi < norder; oi++) {
        Unit *u = order[oi];
        if (!living(u) || strcmp(u->seat, current_seat) != 0)
            continue;
        int roll = roll_permille(roll_seed, turn_count, u->spawn_seq);
        for (size_t ri = 0; ri < nrules; ri++) {
            if (rules[ri].kind != RK_EVO ||
                strcmp(rules[ri].sheet, u->sheet) != 0)
                continue;
            if (nacts < NONPASS_CAP &&
                u->xp_balance >= rules[ri].value &&
                roll < rules[ri].chance) {
                fprintf(legal, "ACT evolve %s ; evolve_value=200\n", u->name);
                nacts++;
            }
            break;
        }
        long loy;
        for (size_t ri = 0; ri < nrules; ri++) {
            if (rules[ri].kind != RK_CONVERT ||
                strcmp(rules[ri].sheet, u->sheet) != 0)
                continue;
            if (nacts < NONPASS_CAP && loyalty_of(u, &loy) &&
                loy < rules[ri].value && roll < rules[ri].chance) {
                fprintf(legal, "ACT convert %s ; convert_value=200\n",
                        u->name);
                nacts++;
            }
            break;
        }
    }
    /* evo patch end */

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
    /* surv patch start: relay for survival/diplo/chest/summon ACTs.
     * eat/drink/sleep/defend: ENTER select + ENTER confirm on the
     * actor tile (cursor starts there, v1 adapter assumption).
     * diplo/chest/summon: ENTER select, cursor to tile, ENTER confirm
     * (skill-shaped; live-editor applier is phase-2, see header). */
    else if (!relay_ok && nwords == 3 && strcmp(words[0], "eat") == 0) {
        int ui = unit_find(units, nunits, words[1]);
        if (ui >= 0 && units[ui].has_spawn) {
            codes_push(&codes, &ncodes, &codecap, KEY_ENTER);
            codes_push(&codes, &ncodes, &codecap, KEY_ENTER);
            relay_ok = 1;
        }
    } else if (!relay_ok && nwords == 2 &&
               (strcmp(words[0], "drink") == 0 ||
                strcmp(words[0], "sleep") == 0 ||
                strcmp(words[0], "defend") == 0 ||
                /* evo patch: unit-target transforms relay as select+confirm */
                strcmp(words[0], "evolve") == 0 ||
                strcmp(words[0], "convert") == 0)) {
        int ui = unit_find(units, nunits, words[1]);
        if (ui >= 0 && units[ui].has_spawn) {
            codes_push(&codes, &ncodes, &codecap, KEY_ENTER);
            codes_push(&codes, &ncodes, &codecap, KEY_ENTER);
            relay_ok = 1;
        }
    } else if (!relay_ok && nwords == 5 && strcmp(words[0], "diplo") == 0 &&
               strcmp(words[4], "enemy") == 0) {
        int tx, ty;
        if (parse_int(words[2], &tx) && parse_int(words[3], &ty))
            relay_ok = surv_cursor_codes(units, nunits, words[1], tx, ty,
                                         &codes, &ncodes, &codecap);
    } else if (!relay_ok && nwords == 4 && strcmp(words[0], "chest") == 0) {
        int tx, ty;
        if (parse_int(words[2], &tx) && parse_int(words[3], &ty))
            relay_ok = surv_cursor_codes(units, nunits, words[1], tx, ty,
                                         &codes, &ncodes, &codecap);
    } else if (!relay_ok && nwords == 5 && strcmp(words[0], "summon") == 0) {
        int tx, ty;
        if (parse_int(words[3], &tx) && parse_int(words[4], &ty))
            relay_ok = surv_cursor_codes(units, nunits, words[1], tx, ty,
                                         &codes, &ncodes, &codecap);
    }
    /* surv patch end */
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
