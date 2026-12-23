/* doom_hangar_op - the E1M1 hangar play: walk, one pistol, one imp, death, exit.
 *
 *   doom_hangar_op <house> move <N|E|S|W>     a full turn: one cell, then the three monster phases (refused: exit 3, nothing written)
 *   doom_hangar_op <house> shoot <N|E|S|W>    a full turn: one pistol shot along the real map cells, then the three phases
 *   doom_hangar_op <house> fire               a full turn: a shot along the facing (the last move, else RULE start_facing)
 *   doom_hangar_op <house> player move <N|E|S|W> | player shoot <N|E|S|W> | player fire
 *                                             the player's action ALONE (the move and fire pages, D196); no monster phase
 *   doom_hangar_op <house> phase <sight|attack|chase>
 *                                             one monster behaviour for every monster in data order (the mon_* pages, D196)
 *   doom_hangar_op <house> next               the exit led to the NEXT desk (D197): one IN | level row, refused unless status is complete
 *   doom_hangar_op <house> project            replay the play ledger, rebuild play_state.txt
 *   doom_hangar_op <house> status             replay the play ledger, print the state
 *
 * The three phases are the monster behaviours: sight (idle -> chase when the player is in RULE imp_sight with an open line),
 * attack (a chasing monster next to the player hits for its damage), chase (a chasing monster not next to the player steps once).
 * A monster that woke in this action does not attack or step in it. Every phase is one IN | phase row in the ledger (D196).
 *
 * One authority per fact:
 *   start facts  <book>/ledger.txt        START | desk | e1m1_hangar, RESET | hp | n, RESET | ammo | n
 *                                         (written by doom_start_op start; read here, never written here)
 *   spawn        <desk>/START.txt         x=, y= (the spawn event; the player is placed by doom_start's START row)
 *   map          <desk>/map.txt           one char per cell; glyphs in RULE solid block
 *   rules        @.apps/doom/hangar/rules.pdl   RULE | key | value (solid, desk, numbers), MONSTER | id | x | y | hp | state [| damage], EXIT | x | y
 *   play ledger  <desk>/play.txt          LEDGER: IN | move|shoot | dir rows (the inputs) and the rows each input causes
 *   projection   <desk>/play_state.txt    PROJECTION: rebuilt from the play ledger, never read back
 *
 * The replay regenerates the WHOLE play ledger from its IN rows with the same code that plays a turn. The file must equal that text
 * line for line: a hand edit, a forged result, or an illegal input appended by hand is refused (exit 4) and nothing is written.
 * A verb appends only the new suffix. Exit: 0 ok; 2 usage; 3 refused by a rule (nothing written); 4 ledger, rules, map or start
 * refused; 9 IO.
 *
 * Sabotage builds (harness cases run them to show each case can fail): -DDH_MUT_NO_WALL, -DDH_MUT_NO_LOS, -DDH_MUT_NO_AMMO,
 * -DDH_MUT_NO_DEATH, -DDH_MUT_NO_EXIT, -DDH_MUT_NO_SIGHT, -DDH_MUT_NO_REPLAY, -DDH_MUT_STICKY_LAST (a move keeps last_action=fire,
 * so the muzzle flash would stay after a move), -DDH_MUT_NO_HIT_MARK (a hit leaves no last_hit), -DDH_MUT_STICKY_HIT (a move keeps
 * the hit mark), -DDH_MUT_NO_MON_DAMAGE (every monster hits for RULE imp_damage, the row's own damage is ignored). Never defined in a normal build.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <sys/stat.h>

#define PB 4096
#define MAPW 256
#define MAPH 256
#define MAXMON 8
#define MAXLINES 8192
#define LINEW 200

enum { MS_IDLE, MS_CHASE, MS_DEAD };
enum { ST_ALIVE, ST_DEAD, ST_COMPLETE };
static const char *MS_NAME[] = { "idle", "chase", "dead" };
static const char *ST_NAME[] = { "alive", "dead", "complete" };

/* damage: the hit of this monster (MONSTER row field 7); 0 = RULE imp_damage.
 * range: field 8, manhattan reach of a bolt; 0 = melee only (RULE imp_attack_range). */
typedef struct { char id[32]; int x, y, hp, state, damage, range; } Mon;
typedef struct { char id[32]; int x, y; char key[16]; } Door;
typedef struct { char id[32]; int x, y, amount; char kind[16]; } Pick;
typedef struct { char id[32]; int x, y, hp, radius; } Barrel;
typedef struct { char id[16]; int x, y; } Secret;
typedef struct { char id[32]; int x, y; char opens[32]; } Switch;
#define MAXDOOR 8
#define MAXPICK 8
#define MAXBRL 4
#define MAXSEC 4
#define MAXSW 4

/* numbers come only from RULE rows; every one is required */
enum { R_AMMO_PER_SHOT, R_PISTOL_DAMAGE, R_SHOT_RANGE, R_IMP_SIGHT, R_IMP_DAMAGE, R_IMP_ATTACK_RANGE, R_START_FACING, R_MELEE_DAMAGE, R_COUNT };
static const char *RULE_NAME[R_COUNT] = { "ammo_per_shot", "pistol_damage", "shot_range", "imp_sight", "imp_damage", "imp_attack_range", "start_facing", "melee_damage" };

typedef struct {
    int rv[R_COUNT], rset[R_COUNT];
    char solid[64];
    char desk[64];
    int exit_x, exit_y, have_exit;
    int nmon;
    Mon mons0[MAXMON];
    char next[64];            /* 2026-12-01 (D197): NEXT | <desk>, the desk the exit leads to (its rules are hangar/<desk>.pdl); empty = last desk */
    int have_next;
    int ndoor, npick, max_hp, armor_div;   /* D200: optional. max_hp 0 means 100, armor_div 0 means 2. */
    int nbrl, nsec, nsw;
    Door doors[MAXDOOR];
    Pick picks[MAXPICK];
    Barrel barrels[MAXBRL];
    Secret secrets[MAXSEC];
    Switch switches[MAXSW];
} Rules;

/* 2026-12-01 (D197, step 5): one desk's data, kept while the replay runs (the globals R, map, ST are the CURRENT desk). Level 0 is the
 * start desk (hangar/rules.pdl), level 1 the desk the exit leads to. A switch is one memcpy; nothing is read back from a file mid-replay. */
typedef struct { Rules r; char map[256][256]; int map_len[256]; int map_h; int sx, sy; } Level;

typedef struct {
    int desk_ok, hp0, ammo0, have_hp, have_ammo;
    int spawn_x, spawn_y;
} Start;

typedef struct {
    int px, py, hp, ammo, status;
    int nmon;
    Mon mons[MAXMON];
    int turns;
    int shot_dir, shot_len;   /* 2026-12-01: the path of the LAST input only (a shot's tracer; 0 length after a move). Derived by the replay, never stored. */
    int last_action;          /* 2026-12-01 (muzzle flash): 0 none (no input yet), 1 move, 2 fire: the kind of the LAST input. Derived by the replay. */
    int aim;                  /* D284 (2026-12-23, owner: "arm starts down but forward until L2 is pressed"): 1 while the weapon is raised (a held L2, ledger rows `IN | aim | on` and `IN | aim | off`), 0 = lowered. Derived by the replay; a fresh game starts lowered. */
    char last_hit[32];        /* 2026-12-01 (hit flash): the id of the monster the LAST input hit, or empty. Derived by the replay, never stored. */
    /* 2026-12-22 (D259, animation cues): the number of the CURRENT player action (1 for the first input, +1 for each later player input; a phase
     * or a level row does not count) and, per kind, the action in which the cue happened. A cue lives until the next player input clears it,
     * exactly like last_hit. The drawing side restarts a monster's clip when the (kind, number) pair changes. Derived by the replay, never stored.
     * hit_seq: the action whose input hit last_hit (0 = none). walk_seq[i]: the action in which monster i stepped (chase phase). atk_seq[i]: the
     * action in which monster i hit the player (attack phase, melee or bolt). */
    int act, hit_seq;
    int walk_seq[MAXMON], atk_seq[MAXMON], dead_seq[MAXMON];   /* dead_seq[i]: the action that killed monster i, kept for the whole replay of that action only (the fall plays once) */
    unsigned woke;            /* 2026-12-01 (D196): bit i = monster i woke in THIS player action (sight); attack and chase skip it. Reset by each player input. */
    int level;                /* 2026-12-01 (D197): 0 = the start desk, 1 = the desk the exit led to (derived from the IN | level row) */
    int facing;               /* 0 N 1 E 2 S 3 W. Starts at RULE start_facing. A move sets it. A turn rotates it. */
    int armor, has_red;
    int door_open[MAXDOOR], picked[MAXPICK], barrel_hp[MAXBRL], found[MAXSEC];
    unsigned bolted;          /* bit i: monster i fired a bolt this player action, so chase skips it */
} World;

/* 2026-12-01 (D196, roadmap step 4): one ledger input is a player step, a player shot, or ONE monster behaviour (a phase).
 * A phase has no direction: dir is the phase index (PH_SIGHT, PH_ATTACK, PH_CHASE). Every monster action is an IN | phase row. */
enum { IN_MOVE, IN_SHOOT, IN_MELEE, IN_PHASE, IN_LEVEL, IN_TURN, IN_USE, IN_RESTART, IN_TICK, IN_TELEPORT, IN_AIM };
enum { PH_SIGHT, PH_ATTACK, PH_CHASE, PH_COUNT };
static const char *PH_NAME[PH_COUNT] = { "sight", "attack", "chase" };
typedef struct { int kind; int dir; int face; } Input; /* face is -1, or the look cardinal kept while strafing or stepping back */

/* D281 (2026-12-23, owner: "a button to teleport him to different locations we will mark with portal sprites"): PORTALS are DATA (hangar/portals.pdl: PORTAL | id | label | desk | x | y | facing). A teleport is a ledger row `IN | teleport | <id>`; the rule is here: the portal must be on the CURRENT desk, its cell must not be solid or hold a live monster, and the player must be alive. It sets the position and the facing and nothing else (no pickup is collected, no door opens). */
typedef struct { char id[24], desk[24]; int x, y, face; } Portal;
static Portal PT[16];
static int npt;
static int portal_index(const char *id) { for (int i = 0; i < npt; i++) if (!strcmp(PT[i].id, id)) return i; return -1; }
static Rules R;
static char map[MAPH][MAPW];
static int map_len[MAPH];
static int map_h;
static Start ST;
static Level LV[2];       /* 2026-12-01 (D197): LV[0] start desk, LV[1] the NEXT desk; nlv = how many are loaded */
static int nlv;
static int cur_level;     /* which of LV the globals hold (0 or 1) */

static void save_level(int k) {
    LV[k].r = R;
    memcpy(LV[k].map, map, sizeof map);
    memcpy(LV[k].map_len, map_len, sizeof map_len);
    LV[k].map_h = map_h;
    LV[k].sx = ST.spawn_x; LV[k].sy = ST.spawn_y;
}

static void use_level(int k) {
    R = LV[k].r;
    memcpy(map, LV[k].map, sizeof map);
    memcpy(map_len, LV[k].map_len, sizeof map_len);
    map_h = LV[k].map_h;
    ST.spawn_x = LV[k].sx; ST.spawn_y = LV[k].sy;
    cur_level = k;
}
static char outl[MAXLINES][LINEW];
static int nout;
static const int DX[4] = { 0, 1, 0, -1 };
static const int DY[4] = { -1, 0, 1, 0 };
static const char DIRCH[4] = { 'N', 'E', 'S', 'W' };
static const char *DIRNAME = "NESW";

static void usage(void) {
    fprintf(stderr, "usage: doom_hangar_op <house> move <N|E|S|W> | shoot <N|E|S|W> | fire | turn <L|R> | use | restart | save <1|2|3> | load <1|2|3> | player move <D> | player shoot <D> | player fire | player turn <L|R> | player aim <on|off> | player use | player restart | phase <sight|attack|chase> | next | project | status\n");
    exit(2);
}

static void emit(const char *fmt, ...) {
    va_list ap;
    if (nout >= MAXLINES) { fprintf(stderr, "play ledger full (%d rows): refused\n", MAXLINES); exit(4); }
    va_start(ap, fmt);
    vsnprintf(outl[nout], LINEW, fmt, ap);
    va_end(ap);
    nout++;
}

static char *trim(char *s) {
    char *e;
    while (*s == ' ' || *s == '\t') s++;
    e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) *--e = 0;
    return s;
}

/* split on '|' into at most max fields, each trimmed; returns the count */
static int split(char *line, char *f[], int max) {
    int n = 0;
    char *p = line;
    while (n < max) {
        char *bar = strchr(p, '|');
        if (bar) *bar = 0;
        f[n++] = trim(p);
        if (!bar) break;
        p = bar + 1;
    }
    return n;
}

static int parse_int(const char *s, int *out) {
    char *end;
    long v;
    if (!*s) return 0;
    v = strtol(s, &end, 10);
    if (*end) return 0;
    *out = (int)v;
    return 1;
}

static int read_lines(const char *path, char lines[][LINEW], int max, int *n) {
    FILE *f = fopen(path, "r");
    char buf[LINEW];
    *n = 0;
    if (!f) return 0;
    while (fgets(buf, sizeof buf, f)) {
        size_t L = strlen(buf);
        if (L && buf[L - 1] != '\n' && !feof(f)) { fclose(f); return 4; }
        buf[strcspn(buf, "\r\n")] = 0;
        if (*n >= max) { fclose(f); return 4; }
        snprintf(lines[*n], LINEW, "%s", buf);
        (*n)++;
    }
    fclose(f);
    return 1;
}

/* 2026-12-01 (D197, step 5): the rules of ONE desk from a file. load_rules(house) is the first desk (hangar/rules.pdl). */
static int load_rules_file(const char *path);
static char g_rules_override[PB];   /* 2026-12-23 (huum interior): the first desk's rules from <book>/<name> when DOOM_RULES_FILE=<name> names a file there; empty = Doom's hangar/rules.pdl, unchanged */
static int load_rules(const char *house) {
    char path[PB];
    if (g_rules_override[0]) return load_rules_file(g_rules_override);
    snprintf(path, sizeof path, "%s/@.apps/doom/hangar/rules.pdl", house);
    return load_rules_file(path);
}

static int load_rules_file(const char *path) {
    char buf[LINEW];
    FILE *f;
    int i, nset = 0;
    f = fopen(path, "r");
    if (!f) return 4;
    memset(&R, 0, sizeof R);
    while (fgets(buf, sizeof buf, f)) {
        char line[LINEW], *fl[8];
        int n;
        snprintf(line, sizeof line, "%s", buf);
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0] || line[0] == '#') continue;
        n = split(line, fl, 8);
        if (!strcmp(fl[0], "SECTION")) continue;
        if (!strcmp(fl[0], "RULE") && n == 3) {
            if (!strcmp(fl[1], "solid")) { snprintf(R.solid, sizeof R.solid, "%s", fl[2]); continue; }
            if (!strcmp(fl[1], "desk")) { snprintf(R.desk, sizeof R.desk, "%s", fl[2]); continue; }
            if (!strcmp(fl[1], "max_hp") && parse_int(fl[2], &R.max_hp)) continue;
            if (!strcmp(fl[1], "armor_div") && parse_int(fl[2], &R.armor_div) && R.armor_div > 0) continue;
            for (i = 0; i < R_COUNT; i++) {
                if (!strcmp(fl[1], RULE_NAME[i]) && parse_int(fl[2], &R.rv[i])) { R.rset[i] = 1; nset++; break; }
            }
            if (i == R_COUNT) { fclose(f); return 4; }
            continue;
        }
        if (!strcmp(fl[0], "NEXT") && n == 2 && fl[1][0] && !R.have_next) {   /* 2026-12-01 (D197): the desk the exit leads to */
            snprintf(R.next, sizeof R.next, "%s", fl[1]);
            R.have_next = 1;
            continue;
        }
        if (!strcmp(fl[0], "EXIT") && n == 3 && parse_int(fl[1], &R.exit_x) && parse_int(fl[2], &R.exit_y)) {
            R.have_exit = 1;
            continue;
        }
        if (!strcmp(fl[0], "DOOR") && n == 5 && R.ndoor < MAXDOOR) {
            Door *d = &R.doors[R.ndoor];
            if (!parse_int(fl[2], &d->x) || !parse_int(fl[3], &d->y) || !fl[1][0] || !fl[4][0]) { fclose(f); return 4; }
            snprintf(d->id, sizeof d->id, "%s", fl[1]);
            snprintf(d->key, sizeof d->key, "%s", fl[4]);
            R.ndoor++;
            continue;
        }
        if (!strcmp(fl[0], "PICKUP") && n == 6 && R.npick < MAXPICK) {
            Pick *p = &R.picks[R.npick];
            if (!parse_int(fl[2], &p->x) || !parse_int(fl[3], &p->y) || !parse_int(fl[5], &p->amount) || !fl[1][0]) { fclose(f); return 4; }
            snprintf(p->id, sizeof p->id, "%s", fl[1]);
            snprintf(p->kind, sizeof p->kind, "%s", fl[4]);
            R.npick++;
            continue;
        }
        if (!strcmp(fl[0], "BARREL") && n == 6 && R.nbrl < MAXBRL) {
            Barrel *b = &R.barrels[R.nbrl];
            if (!parse_int(fl[2], &b->x) || !parse_int(fl[3], &b->y) || !parse_int(fl[4], &b->hp) || !parse_int(fl[5], &b->radius) || b->hp <= 0) { fclose(f); return 4; }
            snprintf(b->id, sizeof b->id, "%s", fl[1]);
            R.nbrl++;
            continue;
        }
        if (!strcmp(fl[0], "SECRET") && n == 4 && R.nsec < MAXSEC) {
            if (!parse_int(fl[2], &R.secrets[R.nsec].x) || !parse_int(fl[3], &R.secrets[R.nsec].y)) { fclose(f); return 4; }
            snprintf(R.secrets[R.nsec].id, sizeof R.secrets[R.nsec].id, "%s", fl[1]);
            R.nsec++;
            continue;
        }
        if (!strcmp(fl[0], "SWITCH") && n == 5 && R.nsw < MAXSW) {
            if (!parse_int(fl[2], &R.switches[R.nsw].x) || !parse_int(fl[3], &R.switches[R.nsw].y) || !fl[4][0]) { fclose(f); return 4; }
            snprintf(R.switches[R.nsw].id, sizeof R.switches[R.nsw].id, "%s", fl[1]);
            snprintf(R.switches[R.nsw].opens, sizeof R.switches[R.nsw].opens, "%s", fl[4]);
            R.nsw++;
            continue;
        }
        if (!strcmp(fl[0], "LIFT") && n == 4 && R.ndoor < MAXDOOR) {
            /* a lift is a door with no key: it stays shut until a SWITCH names it */
            if (!parse_int(fl[2], &R.doors[R.ndoor].x) || !parse_int(fl[3], &R.doors[R.ndoor].y)) { fclose(f); return 4; }
            snprintf(R.doors[R.ndoor].id, sizeof R.doors[R.ndoor].id, "%s", fl[1]);
            snprintf(R.doors[R.ndoor].key, sizeof R.doors[R.ndoor].key, "%s", "switch");
            R.ndoor++;
            continue;
        }
        if (!strcmp(fl[0], "MONSTER") && n >= 6 && n <= 8 && R.nmon < MAXMON) {
            Mon *m = &R.mons0[R.nmon];
            int st = -1;
            if (!parse_int(fl[2], &m->x) || !parse_int(fl[3], &m->y) || !parse_int(fl[4], &m->hp)) { fclose(f); return 4; }
            if (!strcmp(fl[5], "idle")) st = MS_IDLE;
            else if (!strcmp(fl[5], "chase")) st = MS_CHASE;
            if (st < 0 || m->hp <= 0 || !fl[1][0]) { fclose(f); return 4; }
            /* optional 7th field: this monster's own hit (absent = RULE imp_damage, applied in phase_attack) */
            m->damage = 0;
            if (n >= 7) {
                if (!parse_int(fl[6], &m->damage) || m->damage <= 0) { fclose(f); return 4; }
            }
            if (n == 8) {
                if (!parse_int(fl[7], &m->range) || m->range <= 0) { fclose(f); return 4; }
            }
            snprintf(m->id, sizeof m->id, "%s", fl[1]);
            m->state = st;
            R.nmon++;
            continue;
        }
        fclose(f);
        return 4;
    }
    fclose(f);
    if (R.rv[R_START_FACING] < 0 || R.rv[R_START_FACING] > 3) return 4;
    if (!R.max_hp) R.max_hp = 100;
    if (!R.armor_div) R.armor_div = 2;
    if (nset != R_COUNT || !R.have_exit || !R.solid[0] || !R.desk[0]) return 4;
    return 1;
}

/* Start facts from the book ledger (doom_start_op's rows). The last START and RESET rows win. Returns 1 when the last START
 * names the hangar desk and both hp and ammo are set; 4 otherwise (doom_start has not run, or it started another desk). */
static int load_start(const char *book, const char *want_desk) {
    char path[PB], raw[LINEW], *fl[4];
    int desk_seen = 0, k;
    char desk[64] = "";
    FILE *f;
    snprintf(path, sizeof path, "%s/ledger.txt", book);
    f = fopen(path, "r");
    if (!f) return 4;
    while (fgets(raw, sizeof raw, f)) {
        raw[strcspn(raw, "\r\n")] = 0;
        if (!raw[0] || raw[0] == '#') continue;
        k = split(raw, fl, 4);
        if (k == 3 && !strcmp(fl[0], "START") && !strcmp(fl[1], "desk")) {
            snprintf(desk, sizeof desk, "%s", fl[2]);
            desk_seen = 1;
        } else if (k == 3 && !strcmp(fl[0], "RESET") && !strcmp(fl[1], "hp")) {
            if (!parse_int(fl[2], &ST.hp0)) { fclose(f); return 4; }
            ST.have_hp = 1;
        } else if (k == 3 && !strcmp(fl[0], "RESET") && !strcmp(fl[1], "ammo")) {
            if (!parse_int(fl[2], &ST.ammo0)) { fclose(f); return 4; }
            ST.have_ammo = 1;
        }
    }
    fclose(f);
    if (!desk_seen || !ST.have_hp || !ST.have_ammo) return 4;
    return strcmp(desk, want_desk) ? 4 : 1;
}

static int load_spawn(const char *desk) {
    char path[PB], lines[64][LINEW];
    int n = 0, i, hx = 0, hy = 0;
    snprintf(path, sizeof path, "%s/START.txt", desk);
    if (read_lines(path, lines, 64, &n) != 1) return 4;
    for (i = 0; i < n; i++) {
        if (!strncmp(lines[i], "x=", 2)) hx = (parse_int(lines[i] + 2, &ST.spawn_x), 1);
        if (!strncmp(lines[i], "y=", 2)) hy = (parse_int(lines[i] + 2, &ST.spawn_y), 1);
    }
    return (hx && hy) ? 1 : 4;
}

static int load_map(const char *desk) {
    char path[PB], lines[MAPH][LINEW];
    int n = 0, y;
    snprintf(path, sizeof path, "%s/map.txt", desk);
    if (read_lines(path, lines, MAPH, &n) != 1 || n == 0) return 4;
    memset(map, '.', sizeof map);
    for (y = 0; y < n; y++) {
        int L = (int)strlen(lines[y]);
        if (L >= MAPW) return 4;
        memcpy(map[y], lines[y], (size_t)L);
        map_len[y] = L;
    }
    map_h = n;
    return 1;
}

static int *g_door_open;
static int door_closed(int x, int y) {
    int i;
    if (!g_door_open) return 0;
    for (i = 0; i < R.ndoor; i++)
        if (R.doors[i].x == x && R.doors[i].y == y && !g_door_open[i]) return 1;
    return 0;
}

static int cell_solid(int x, int y) {
    if (y < 0 || y >= map_h || x < 0 || x >= map_len[y]) return 1;
    if (door_closed(x, y)) return 1;
#ifdef DH_MUT_NO_WALL
    return 0;
#else
    return strchr(R.solid, map[y][x]) != NULL;
#endif
}

static int mon_at(const World *w, int x, int y) {
    for (int i = 0; i < w->nmon; i++)
        if (w->mons[i].state != MS_DEAD && w->mons[i].x == x && w->mons[i].y == y) return i;
    return -1;
}

static int load_portals(const char *house) {
    char path[4200], line[400], raw[400], *fl[8];
    FILE *pf;
    npt = 0;
    snprintf(path, sizeof path, "%s/@.apps/doom/hangar/portals.pdl", house);
    pf = fopen(path, "r");
    if (!pf) return 1;   /* no portals file: no portals (not an error) */
    while (fgets(line, sizeof line, pf)) {
        int k, f;
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0] || line[0] == '#') continue;
        snprintf(raw, sizeof raw, "%s", line);
        k = split(raw, fl, 8);
        if (k != 7 || strcmp(fl[0], "PORTAL") || npt >= 16) continue;
        f = fl[6][0] == 'N' ? 0 : fl[6][0] == 'E' ? 1 : fl[6][0] == 'S' ? 2 : fl[6][0] == 'W' ? 3 : -1;
        if (f < 0) continue;
        snprintf(PT[npt].id, sizeof PT[0].id, "%.23s", fl[1]);
        snprintf(PT[npt].desk, sizeof PT[0].desk, "%.23s", fl[3]);
        PT[npt].x = atoi(fl[4]); PT[npt].y = atoi(fl[5]); PT[npt].face = f;
        npt++;
    }
    fclose(pf);
    return 1;
}

static int cheb(int x0, int y0, int x1, int y1) {
    int dx = abs(x1 - x0), dy = abs(y1 - y0);
    return dx > dy ? dx : dy;
}

/* Bresenham: every cell strictly between the two ends must be open */
static int los(int x0, int y0, int x1, int y1) {
    int dx = abs(x1 - x0), dy = -abs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, x = x0, y = y0;
    for (;;) {
        int e2;
        if (x == x1 && y == y1) return 1;
#ifndef DH_MUT_NO_LOS
        if (!(x == x0 && y == y0) && cell_solid(x, y)) return 0;
#endif
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x += sx; }
        if (e2 <= dx) { err += dx; y += sy; }
    }
}

static void world_init(World *w) {
    memset(w, 0, sizeof *w);
    w->px = ST.spawn_x; w->py = ST.spawn_y;
    w->hp = ST.hp0; w->ammo = ST.ammo0; w->status = ST_ALIVE;
    w->nmon = R.nmon;
    memcpy(w->mons, R.mons0, sizeof(Mon) * (size_t)R.nmon);
    w->facing = R.rv[R_START_FACING];
    w->shot_dir = -1;
    for (int i = 0; i < R.nbrl; i++) w->barrel_hp[i] = R.barrels[i].hp;
}

/* 2026-12-01 (D196, roadmap step 4): the monster behaviours are three PHASES, each one ledger input (IN | phase | <name>) and one
 * event page (mon_sight, mon_attack, mon_chase). Each phase runs over the monsters in data order. The old single loop is the same
 * decisions: a monster's sight and its adjacency depend only on its own cell and the player's cell, and the moves of others only
 * block cells, so the order of the three phases gives the same rows, except for one case the split changes on purpose: a monster
 * that WOKE this action does not attack or step in it (w->woke), as before.
 * Every phase is a no-op once the player is dead (no rows, no refusal). */
static void phase_sight(World *w) {
    if (w->status != ST_ALIVE) return;
    for (int i = 0; i < w->nmon; i++) {
        Mon *m = &w->mons[i];
        int seen;
        if (m->state != MS_IDLE) continue;
        seen = cheb(m->x, m->y, w->px, w->py) <= R.rv[R_IMP_SIGHT] && los(m->x, m->y, w->px, w->py);
#ifdef DH_MUT_NO_SIGHT
        seen = 1;
#endif
        if (seen) { m->state = MS_CHASE; w->woke |= 1u << i; emit("MON | %s | chase | %d | %d", m->id, m->x, m->y); }
    }
}

static void phase_attack(World *w) {
    if (w->status != ST_ALIVE) return;
    for (int i = 0; i < w->nmon; i++) {
        Mon *m = &w->mons[i];
        int before;
        if (m->state != MS_CHASE || (w->woke >> i & 1u)) continue;
        {
            int melee = R.rv[R_IMP_ATTACK_RANGE];
            int reach = m->range > 0 ? m->range : melee;
            int dist = abs(w->px - m->x) + abs(w->py - m->y);
            if (dist > reach) continue;
            if (dist > melee) {
                if (!los(m->x, m->y, w->px, w->py)) continue;
                w->bolted |= 1u << i;
                emit("BOLT | %s | %d | %d", m->id, m->x, m->y);
            }
        }
        /* a monster's own damage (MONSTER row field 7); the RULE is the default for a row without it */
        before = w->hp;
        {
            int dmg, absorb = 0;
#ifdef DH_MUT_NO_MON_DAMAGE
            dmg = R.rv[R_IMP_DAMAGE];
#else
            dmg = m->damage ? m->damage : R.rv[R_IMP_DAMAGE];
#endif
            if (w->armor > 0) {
                absorb = dmg / R.armor_div;
                if (absorb > w->armor) absorb = w->armor;
                if (absorb > dmg) absorb = dmg;
                w->armor -= absorb;
            }
            w->hp -= dmg - absorb;
        }
        if (w->hp < 0) w->hp = 0;
        emit("HURT | player | %d | %d | %s", before, w->hp, m->id);
#ifndef DH_MUT_NO_ANIM_CUE   /* sabotage build (harness doom_anim_cue): the attack leaves no cue */
        w->atk_seq[i] = w->act;                  /* D259: this monster attacked in the current player action (melee or bolt) */
#endif
#ifndef DH_MUT_NO_DEATH
        if (w->hp == 0) { w->status = ST_DEAD; emit("DEAD | player | %s", m->id); return; }
#endif
    }
}

static void phase_chase(World *w) {
    if (w->status != ST_ALIVE) return;
    for (int i = 0; i < w->nmon; i++) {
        Mon *m = &w->mons[i];
        int dx, dy, sx, sy, moved = 0;
        if (m->state != MS_CHASE || (w->woke >> i & 1u) || (w->bolted >> i & 1u)) continue;
        if (abs(w->px - m->x) + abs(w->py - m->y) <= R.rv[R_IMP_ATTACK_RANGE]) continue;   /* adjacent: attack phase owns it */
        dx = w->px - m->x; dy = w->py - m->y;
        sx = dx > 0 ? 1 : (dx < 0 ? -1 : 0);
        sy = dy > 0 ? 1 : (dy < 0 ? -1 : 0);
        for (int pass = 0; pass < 2 && !moved; pass++) {
            int stepx = pass == 0 ? sx : 0, stepy = pass == 0 ? 0 : sy;
            int tx, ty;
            if (abs(dx) < abs(dy)) { stepx = pass == 0 ? 0 : sx; stepy = pass == 0 ? sy : 0; }
            tx = m->x + stepx; ty = m->y + stepy;
            if ((stepx || stepy) && !cell_solid(tx, ty) && !(tx == w->px && ty == w->py) && mon_at(w, tx, ty) < 0) {
                m->x = tx; m->y = ty; moved = 1;
            }
        }
        if (moved) {
#ifndef DH_MUT_NO_ANIM_CUE   /* sabotage build (harness doom_anim_cue): the step leaves no cue */
            w->walk_seq[i] = w->act;             /* D259: this monster stepped in the current player action */
#endif
            emit("MON | %s | chase | %d | %d", m->id, m->x, m->y);
        }
    }
}

/* Run one phase by its index (PH_SIGHT, PH_ATTACK, PH_CHASE). */
static void run_phase(World *w, int ph) {
    if (ph == PH_SIGHT) phase_sight(w);
    else if (ph == PH_ATTACK) phase_attack(w);
    else phase_chase(w);
}

/* 2026-12-01 (D197, step 5): the exit led to the NEXT desk. The player starts at that desk's START, its monsters are that desk's
 * MONSTER rows, the hp and the ammo are carried over, the last-action marks are cleared. Nothing is written but the LEVEL row. */
static void enter_level(World *w, int k) {
    use_level(k);
#ifndef DH_MUT_NO_LEVEL_RESET   /* sabotage build (harness doom_hangar_level2): the player and the monsters stay where the first desk left them */
    w->px = ST.spawn_x; w->py = ST.spawn_y;
    w->nmon = R.nmon;
    memcpy(w->mons, R.mons0, sizeof(Mon) * (size_t)R.nmon);
    w->status = ST_ALIVE;
    w->woke = 0;
    w->shot_dir = -1; w->shot_len = 0;
    w->last_action = 0;
    w->aim = 0;
    w->last_hit[0] = 0;
    w->hit_seq = 0; memset(w->walk_seq, 0, sizeof w->walk_seq); memset(w->atk_seq, 0, sizeof w->atk_seq); memset(w->dead_seq, 0, sizeof w->dead_seq);   /* D259: the cues of the old desk end with it */
#endif
    w->level = k;
    memset(w->door_open, 0, sizeof w->door_open);
    memset(w->picked, 0, sizeof w->picked);
    memset(w->found, 0, sizeof w->found);
    for (int i = 0; i < R.nbrl; i++) w->barrel_hp[i] = R.barrels[i].hp;
    w->facing = R.rv[R_START_FACING];
    emit("LEVEL | %s | %d | %d", R.desk, w->px, w->py);
}

static void take_pick(World *w) {
    int i;
    for (i = 0; i < R.npick; i++) {
        Pick *p = &R.picks[i];
        if (w->picked[i] || p->x != w->px || p->y != w->py) continue;
        w->picked[i] = 1;
        if (!strcmp(p->kind, "key") && !strcmp(p->id, "red")) w->has_red = 1;
        else if (!strcmp(p->kind, "ammo")) w->ammo += p->amount;
        else if (!strcmp(p->kind, "hp")) { w->hp += p->amount; if (w->hp > R.max_hp) w->hp = R.max_hp; }
        else if (!strcmp(p->kind, "armor")) w->armor += p->amount;
        else { w->picked[i] = 0; continue; }
        emit("GOT | %s | %s | %d", p->kind, p->id, p->amount);
    }
    for (i = 0; i < R.nsec; i++) {
        if (w->found[i] || R.secrets[i].x != w->px || R.secrets[i].y != w->py) continue;
        w->found[i] = 1;
        emit("FOUND | %s", R.secrets[i].id);
    }
}

static void boom(World *w, int bi) {
    Barrel *b = &R.barrels[bi];
    int i;
    w->barrel_hp[bi] = 0;
    emit("BOOM | %s | %d | %d", b->id, b->x, b->y);
    if (abs(w->px - b->x) + abs(w->py - b->y) <= b->radius && w->hp > 0) {
        int before = w->hp;
        w->hp -= R.rv[R_PISTOL_DAMAGE];
        if (w->hp < 0) w->hp = 0;
        emit("HURT | player | %d | %d | %s", before, w->hp, b->id);
        if (w->hp == 0) { w->status = ST_DEAD; emit("DEAD | player | %s", b->id); }
    }
    for (i = 0; i < w->nmon; i++) {
        Mon *m = &w->mons[i];
        if (m->state == MS_DEAD) continue;
        if (abs(m->x - b->x) + abs(m->y - b->y) > b->radius) continue;
        m->hp -= R.rv[R_PISTOL_DAMAGE];
        if (m->hp < 0) m->hp = 0;
        if (m->hp == 0) { m->state = MS_DEAD; w->dead_seq[m - w->mons] = w->act; emit("DEAD | %s", m->id); }   /* D259: the action that killed it */
    }
}

/* Apply one input; 0 ok (rows emitted), 3 refused by a rule (rows of this input are discarded by the caller).
 * A phase input (D196) is never refused: it runs one monster behaviour and leaves the player's last-action fields alone. */
static int apply_input(World *w, Input in) {
    if (in.kind == IN_PHASE) { run_phase(w, in.dir); return 0; }
    if (in.kind == IN_RESTART) {
        if (w->status != ST_DEAD) return 3;
        world_init(w);
        emit("RESTART | player | %d | %d", w->px, w->py);
        return 0;
    }
    if (in.kind == IN_LEVEL) {
        /* D197: only from the exit (status complete), only once, and only when a NEXT desk is loaded; otherwise refused (exit 3) */
        if (w->status != ST_COMPLETE || w->level != 0 || nlv < 2) return 3;
        enter_level(w, 1);
        return 0;
    }
    if (in.kind == IN_AIM) {   /* D284: raise or lower the weapon: a STANCE, handled before the preamble below so it clears no cue (muzzle flash, hit mark, walk) and counts as no action; a free action (no monster phase); refused when dead or when it would change nothing, so a held button never floods the ledger */
        if (w->status != ST_ALIVE || w->aim == (in.dir ? 1 : 0)) return 3;
        w->aim = in.dir ? 1 : 0;
        emit("AIM | player | %s", in.dir ? "on" : "off");
        return 0;
    }
    if (w->status != ST_ALIVE) return 3;
    w->woke = 0;                         /* a new player action: nobody has woken in it yet (D196) */
    w->bolted = 0;
    w->shot_dir = -1; w->shot_len = 0;   /* 2026-12-01: only a shot sets a tracer; a move clears it */
#ifdef DH_MUT_STICKY_LAST
    if (in.kind == IN_SHOOT || in.kind == IN_MELEE) w->last_action = 2;   /* sabotage: a move does not clear the flash */
#else
    w->last_action = (in.kind == IN_SHOOT || in.kind == IN_MELEE) ? 2 : 1;
#endif
#ifdef DH_MUT_STICKY_HIT
    if (in.kind == IN_SHOOT) w->last_hit[0] = 0;   /* sabotage: a move does not clear the hit mark */
#else
    w->last_hit[0] = 0;                  /* 2026-12-01: a hit lasts one action */
#endif
    /* D259: the number of this player action. Every cue is cleared by it and set again only by what happens now (hit by the input, step and attack by the phases). */
    w->act++;
#ifndef DH_MUT_STICKY_CUE   /* sabotage build (harness doom_anim_cue): the cues of the last action stay after the next player input */
#ifndef DH_MUT_STICKY_HIT   /* the sticky-hit sabotage keeps the hit mark, so it keeps its action number too */
    w->hit_seq = 0;
#endif
    memset(w->walk_seq, 0, sizeof w->walk_seq); memset(w->atk_seq, 0, sizeof w->atk_seq); memset(w->dead_seq, 0, sizeof w->dead_seq);
#endif
    if (in.kind == IN_TELEPORT) {   /* D281: refused (exit 3) unless alive, the portal is on THIS desk, and its cell is free */
        const Portal *pt;
        if (in.dir < 0 || in.dir >= npt || w->status != ST_ALIVE) return 3;
        pt = &PT[in.dir];
        if (strcmp(pt->desk, R.desk) || cell_solid(pt->x, pt->y) || mon_at(w, pt->x, pt->y) >= 0) return 3;
        w->px = pt->x; w->py = pt->y; w->facing = pt->face;
        emit("TELEPORT | player | %s | %d | %d", pt->id, pt->x, pt->y);
        return 0;
    }
    if (in.kind == IN_TURN) {
        w->facing = in.dir ? (w->facing + 1) & 3 : (w->facing + 3) & 3;
        emit("TURN | player | %c", in.dir ? 'R' : 'L');
        return 0;
    }
    if (in.kind == IN_USE) {
        int fx = w->px + DX[w->facing], fy = w->py + DY[w->facing], i, di = -1, s;
        for (i = 0; i < R.ndoor; i++) if (R.doors[i].x == fx && R.doors[i].y == fy) di = i;
        if (di >= 0) {
            if (w->door_open[di]) return 3;
            if (!strcmp(R.doors[di].key, "none") || (!strcmp(R.doors[di].key, "red") && w->has_red)) {
                w->door_open[di] = 1;
                emit("OPEN | %s", R.doors[di].id);
                return 0;
            }
            return 3;
        }
        for (s = 0; s < R.nsw; s++) if (R.switches[s].x == fx && R.switches[s].y == fy) {
            for (i = 0; i < R.ndoor; i++) if (!strcmp(R.doors[i].id, R.switches[s].opens) && !w->door_open[i]) {
                w->door_open[i] = 1;
                emit("OPEN | %s", R.doors[i].id);
                return 0;
            }
        }
        return 3;
    }
    if (in.kind == IN_TICK) {
        emit("TICK | player");
        return 0;
    }
    if (in.kind == IN_MELEE) {
        /* Bare hands: the next cell only, no ammo. Damage is RULE melee_damage. A wall or an empty cell takes none. */
        int cx = w->px + DX[in.dir], cy = w->py + DY[in.dir], dmg = R.rv[R_MELEE_DAMAGE], mi, bi;
        const char *res = "none";
        w->shot_dir = in.dir; w->shot_len = 1;
        if (cell_solid(cx, cy)) { w->shot_len = 0; emit("MELEE | player | %c | wall | 0", DIRCH[in.dir]); return 0; }
        for (bi = 0; bi < R.nbrl; bi++) {
            if (R.barrels[bi].x == cx && R.barrels[bi].y == cy && w->barrel_hp[bi] > 0) {
                emit("MELEE | player | %c | %s | %d", DIRCH[in.dir], R.barrels[bi].id, dmg);
                w->barrel_hp[bi] -= dmg;
                if (w->barrel_hp[bi] <= 0) boom(w, bi);
                return 0;
            }
        }
        mi = mon_at(w, cx, cy);
        if (mi >= 0) {
            Mon *m = &w->mons[mi];
            int before = m->hp;
            m->hp -= dmg;
            if (m->hp < 0) m->hp = 0;
            res = m->id;
#ifndef DH_MUT_NO_HIT_MARK
            snprintf(w->last_hit, sizeof w->last_hit, "%s", m->id);
            w->hit_seq = w->act;      /* D259: the action that made the hit */
#endif
            emit("MELEE | player | %c | %s | %d", DIRCH[in.dir], res, dmg);
            emit("HIT | %s | %d | %d", m->id, before, m->hp);
            if (m->hp == 0) { m->state = MS_DEAD; w->dead_seq[m - w->mons] = w->act; emit("DEAD | %s", m->id); }   /* D259: the action that killed it */
            return 0;
        }
        w->shot_len = 0;
        emit("MELEE | player | %c | none | 0", DIRCH[in.dir]);
        return 0;
    }
    if (in.kind == IN_MOVE) {
        int nx = w->px + DX[in.dir], ny = w->py + DY[in.dir];
        /* A step back or a strafe keeps the look. An old 3-field row has face -1 and still faces the step. */
        w->facing = (in.face >= 0 && in.face < 4) ? in.face : in.dir;
        if (cell_solid(nx, ny) || mon_at(w, nx, ny) >= 0) return 3;
        w->px = nx; w->py = ny;
        emit("MOVE | player | %d | %d", nx, ny);
        take_pick(w);
        if (nx == R.exit_x && ny == R.exit_y) {
#ifndef DH_MUT_NO_EXIT
            w->status = ST_COMPLETE;
            emit("COMPLETE | player | %d | %d", nx, ny);
            return 0;
#endif
        }
    } else {
        int cost = R.rv[R_AMMO_PER_SHOT], s;
        const char *res = "none";
        char rid[32];
#ifdef DH_MUT_NO_AMMO
        if (0) {
#else
        if (w->ammo < cost) {
#endif
            return 3;
        }
        w->ammo -= cost;
        w->shot_dir = in.dir; w->shot_len = R.rv[R_SHOT_RANGE];   /* a miss flies the full range */
        for (s = 1; s <= R.rv[R_SHOT_RANGE]; s++) {
            int cx = w->px + DX[in.dir] * s, cy = w->py + DY[in.dir] * s, mi;
            if (cell_solid(cx, cy)) { res = "wall"; w->shot_len = s - 1; break; }
            {
                int bi;
                for (bi = 0; bi < R.nbrl; bi++) {
                    if (R.barrels[bi].x == cx && R.barrels[bi].y == cy && w->barrel_hp[bi] > 0) {
                        w->shot_len = s;
                        emit("SHOT | player | %c | %d | %s | %d", DIRCH[in.dir], w->ammo, R.barrels[bi].id, R.rv[R_PISTOL_DAMAGE]);
                        w->barrel_hp[bi] -= R.rv[R_PISTOL_DAMAGE];
                        if (w->barrel_hp[bi] <= 0) boom(w, bi);
                        return 0;
                    }
                }
            }
            mi = mon_at(w, cx, cy);
            if (mi >= 0) {
                Mon *m = &w->mons[mi];
                int before = m->hp;
                m->hp -= R.rv[R_PISTOL_DAMAGE];
                if (m->hp < 0) m->hp = 0;
                snprintf(rid, sizeof rid, "%s", m->id);
                res = rid;
#ifndef DH_MUT_NO_HIT_MARK
                snprintf(w->last_hit, sizeof w->last_hit, "%s", m->id);   /* 2026-12-01 (hit flash): this input hit m */
                w->hit_seq = w->act;      /* D259: the action that made the hit */
#endif
                w->shot_len = s;   /* the tracer reaches the target cell */
                emit("SHOT | player | %c | %d | %s | %d", DIRCH[in.dir], w->ammo, res, R.rv[R_PISTOL_DAMAGE]);
                emit("HIT | %s | %d | %d", m->id, before, m->hp);
                if (m->hp == 0) { m->state = MS_DEAD; w->dead_seq[m - w->mons] = w->act; emit("DEAD | %s", m->id); }   /* D259: the action that killed it */
                return 0;
            }
        }
        emit("SHOT | player | %c | %d | %s | 0", DIRCH[in.dir], w->ammo, res);
    }
    return 0;
}

/* Replay the inputs from the start. Returns 0 ok, or 1 + index of the input that a rule refused. */
static int generate(const Input *ins, int n, World *w) {
    nout = 0;
    use_level(0);            /* every replay starts at the start desk (D197) */
    world_init(w);
    g_door_open = w->door_open;
    for (int i = 0; i < n; i++) {
        int rc;
        if (ins[i].kind == IN_PHASE) {
#ifndef DH_MUT_NO_PHASE_ROW
            emit("IN | phase | %s", PH_NAME[ins[i].dir]);   /* sabotage build (harness doom_hangar_phase): the phase row is not written */
#endif
        } else if (ins[i].kind == IN_LEVEL) {
            emit("IN | level | %s", LV[1].r.desk);          /* the NEXT desk's name (D197); a refused row is not kept */
        } else if (ins[i].kind == IN_TELEPORT) {
            emit("IN | teleport | %s", ins[i].dir >= 0 && ins[i].dir < npt ? PT[ins[i].dir].id : "?");   /* D281; a refused row is not kept */
        } else if (ins[i].kind == IN_AIM) {
            emit("IN | aim | %s", ins[i].dir ? "on" : "off");
        } else if (ins[i].kind == IN_TURN) {
            emit("IN | turn | %c", ins[i].dir ? 'R' : 'L');
        } else if (ins[i].kind == IN_USE) {
            emit("IN | use | F");
        } else if (ins[i].kind == IN_RESTART) {
            emit("IN | restart | 0");
        } else if (ins[i].kind == IN_TICK) {
            emit("IN | tick | 0");
        } else {
            if (ins[i].kind == IN_MOVE && ins[i].face >= 0 && ins[i].face < 4 && ins[i].face != ins[i].dir)
                emit("IN | move | %c | %c", DIRCH[ins[i].dir], DIRCH[ins[i].face]);
            else
                emit("IN | %s | %c", ins[i].kind == IN_MELEE ? "melee" : ins[i].kind == IN_SHOOT ? "shoot" : "move", DIRCH[ins[i].dir]);
        }
        rc = apply_input(w, ins[i]);
        if (rc) return 1 + i;
        if (ins[i].kind != IN_PHASE && ins[i].kind != IN_LEVEL) w->turns++;   /* a turn is a player input; a phase or a level row is not (D196, D197) */
    }
    return 0;
}

static void write_projection(const char *path, const World *w) {
    FILE *f = fopen(path, "w");
    if (!f) { fprintf(stderr, "cannot write %s\n", path); exit(9); }
    fprintf(f, "status=%s\npos_x=%d\npos_y=%d\nhp=%d\nammo=%d\nturns=%d\n", ST_NAME[w->status], w->px, w->py, w->hp, w->ammo, w->turns);
    fprintf(f, "desk=%s\nlevel=%d\n", R.desk, w->level);
    fprintf(f, "facing=%c\narmor=%d\nkey_red=%d\n", DIRCH[w->facing], w->armor, w->has_red);
    {
        char sd[8] = "none";   /* the direction letter of the last shot, or none after a move */
        if (w->shot_dir >= 0) { sd[0] = DIRCH[w->shot_dir]; sd[1] = 0; }
        fprintf(f, "shot_dir=%s\nshot_len=%d\n", sd, w->shot_len);
        fprintf(f, "aim=%d\n", w->aim);
        fprintf(f, "last_action=%s\n", w->last_action == 2 ? "fire" : w->last_action == 1 ? "move" : "none");
        fprintf(f, "last_hit=%s\n", w->last_hit[0] ? w->last_hit : "none");
        fprintf(f, "last_hit_seq=%d\n", w->hit_seq);   /* D259: the player action that made the hit (0 = none); the drawing side restarts the hit clip when it changes */
    }
    for (int i = 0; i < w->nmon; i++) {
        fprintf(f, "mon.%s.state=%s\nmon.%s.x=%d\nmon.%s.y=%d\nmon.%s.hp=%d\nmon.%s.maxhp=%d\n",
                w->mons[i].id, MS_NAME[w->mons[i].state], w->mons[i].id, w->mons[i].x,
                w->mons[i].id, w->mons[i].y, w->mons[i].id, w->mons[i].hp, w->mons[i].id, R.mons0[i].hp);
        fprintf(f, "mon.%s.walk=%d\nmon.%s.atk=%d\nmon.%s.died=%d\n", w->mons[i].id, w->walk_seq[i], w->mons[i].id, w->atk_seq[i], w->mons[i].id, w->dead_seq[i]);   /* D259: the player action in which it stepped / attacked (0 = not in the current action) */   /* 2026-12-09: maxhp is the rules row's starting hp, so the drawing op never hard-codes it */
    }
    fclose(f);
}

int main(int argc, char **argv) {
    const char *tp_id = NULL;   /* D281: the portal id of `player teleport <id>` */
    char house[PB], book[PB], desk[PB], play[PB], proj[PB], rawl[MAXLINES][LINEW];
    int nraw = 0, rc, i, nin = 0, new_dir = -1, new_kind = -1, new_face = -1;
    int full = 0;             /* 1 = a full turn: the player input, then the three monster phases (the raw verbs move, shoot, fire) */
    int want_fire = 0;        /* the direction is the facing, derived after the replay (fire, player fire) */
    const char *pl_verb = "";  /* the player's verb, for the ok and refused lines */
    Input ins[MAXLINES];
    World w;
    const char *verb;
    if (argc < 3) usage();
    snprintf(house, sizeof house, "%s", argv[1]);
    verb = argv[2];
    if (!strcmp(verb, "move") || !strcmp(verb, "shoot")) {
        if (argc != 4 && !(argc == 5 && !strcmp(verb, "move"))) usage();
        for (i = 0; i < 4; i++) if (argv[3][0] == DIRNAME[i] && !argv[3][1]) new_dir = i;
        if (argc == 5) {
            new_face = -1;
            for (i = 0; i < 4; i++) if (argv[4][0] == DIRNAME[i] && !argv[4][1]) new_face = i;
            if (new_face < 0) usage();
        }
        if (new_dir < 0) usage();
        new_kind = verb[0] == 'm' ? IN_MOVE : IN_SHOOT;
        pl_verb = verb; full = 1;
    } else if (!strcmp(verb, "fire")) {
        if (argc != 3) usage();
        new_kind = IN_SHOOT; want_fire = 1; full = 1; pl_verb = "fire";
    } else if (!strcmp(verb, "melee")) {
        if (argc != 3) usage();
        new_kind = IN_MELEE; want_fire = 1; full = 1; pl_verb = "melee";
    } else if (!strcmp(verb, "player")) {
        /* 2026-12-01 (D196, the page path): the player's action ALONE, no monster phase (the phase pages run next) */
        if (argc < 4) usage();
        if (!strcmp(argv[3], "move") || !strcmp(argv[3], "shoot")) {
            if (argc != 5 && !(argc == 6 && !strcmp(argv[3], "move"))) usage();
            for (i = 0; i < 4; i++) if (argv[4][0] == DIRNAME[i] && !argv[4][1]) new_dir = i;
            if (argc == 6) {
                new_face = -1;
                for (i = 0; i < 4; i++) if (argv[5][0] == DIRNAME[i] && !argv[5][1]) new_face = i;
                if (new_face < 0) usage();
            }
            if (new_dir < 0) usage();
            new_kind = argv[3][0] == 'm' ? IN_MOVE : IN_SHOOT;
            pl_verb = argv[3];
        } else if (!strcmp(argv[3], "fire")) {
            if (argc != 4) usage();
            new_kind = IN_SHOOT; want_fire = 1; pl_verb = "fire";
        } else if (!strcmp(argv[3], "melee")) {
            if (argc != 4) usage();
            new_kind = IN_MELEE; want_fire = 1; pl_verb = "melee";
        } else if (!strcmp(argv[3], "turn")) {
            if (argc != 5) usage();
            if (argv[4][0] == 'L' && !argv[4][1]) new_dir = 0;
            else if (argv[4][0] == 'R' && !argv[4][1]) new_dir = 1;
            else usage();
            new_kind = IN_TURN; pl_verb = "turn";
        } else if (!strcmp(argv[3], "aim")) {   /* D284: player aim on|off */
            if (argc != 5 || (strcmp(argv[4], "on") && strcmp(argv[4], "off"))) usage();
            new_dir = !strcmp(argv[4], "on");
            new_kind = IN_AIM; pl_verb = "aim";
        } else if (!strcmp(argv[3], "teleport")) {   /* D281: player teleport <portal id> */
            if (argc != 5) usage();
            tp_id = argv[4];   /* resolved after the portals are loaded (below) */
            new_kind = IN_TELEPORT; pl_verb = "teleport";
        } else if (!strcmp(argv[3], "use")) {
            if (argc != 4) usage();
            new_kind = IN_USE; pl_verb = "use";
        } else if (!strcmp(argv[3], "restart")) {
            if (argc != 4) usage();
            new_kind = IN_RESTART; pl_verb = "restart";
        } else {
            usage();
        }
    } else if (!strcmp(verb, "turn")) {
        if (argc != 4) usage();
        if (argv[3][0] == 'L' && !argv[3][1]) new_dir = 0;
        else if (argv[3][0] == 'R' && !argv[3][1]) new_dir = 1;
        else usage();
        new_kind = IN_TURN; full = 1; pl_verb = "turn";
    } else if (!strcmp(verb, "use")) {
        if (argc != 3) usage();
        new_kind = IN_USE; full = 1; pl_verb = "use";
    } else if (!strcmp(verb, "restart")) {
        if (argc != 3) usage();
        new_kind = IN_RESTART; pl_verb = "restart";
    } else if (!strcmp(verb, "tick")) {
        if (argc != 3) usage();
        new_kind = IN_TICK; full = 1; pl_verb = "tick";
    } else if (!strcmp(verb, "save") || !strcmp(verb, "load")) {
        if (argc != 4 || argv[3][0] < '1' || argv[3][0] > '3' || argv[3][1]) usage();
    } else if (!strcmp(verb, "next")) {
        /* 2026-12-01 (D197): the exit led to the NEXT desk: one IN | level row, refused unless the exit was reached (status complete) */
        if (argc != 3) usage();
        new_kind = IN_LEVEL; pl_verb = "next";
    } else if (!strcmp(verb, "phase")) {
        /* 2026-12-01 (D196): one monster behaviour (sight, attack, chase) for every monster, in data order; one IN | phase row */
        if (argc != 4) usage();
        for (i = 0; i < PH_COUNT; i++) if (!strcmp(argv[3], PH_NAME[i])) new_dir = i;
        if (new_dir < 0) usage();
        new_kind = IN_PHASE;
    } else if (strcmp(verb, "project") && strcmp(verb, "status")) {
        usage();
    }
    snprintf(book, sizeof book, "%s/@.apps/piececraft-hq/pieces/system/maps/doom", house);
    {   /* 2026-12-23 (owner: the huum clone of the Doom controls): DOOM_BOOK=<name> runs the SAME rules on another book's own folder (maps/<name> under <name>-pchq); default doom = unchanged. A folder name only. */
        const char *bk = getenv("DOOM_BOOK"); int okb = bk && bk[0] && strcmp(bk, "doom") && strlen(bk) < 40;
        for (const char *q = bk; okb && *q; q++) if (!((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z') || (*q >= '0' && *q <= '9') || *q == '_' || *q == '-')) okb = 0;
        if (okb) snprintf(book, sizeof book, "%s/@.apps/%s/%s-pchq/pieces/system/maps/%s", house, bk, bk, bk);
        {   /* 2026-12-23: DOOM_RULES_FILE=<name> (a plain file name, only for a book other than doom) = the first desk's rules from <book>/<name> when that file exists (the huum interior: its own solid letters, desk and exit; Doom unchanged) */
            const char *rf = getenv("DOOM_RULES_FILE"); int okr = okb && rf && rf[0] && strlen(rf) < 60;
            for (const char *q = rf; okr && *q; q++) if (!((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z') || (*q >= '0' && *q <= '9') || *q == '_' || *q == '-' || *q == '.')) okr = 0;
            if (okr && rf[0] != '.') { char cand[PB]; snprintf(cand, sizeof cand, "%s/%s", book, rf); FILE *tf = fopen(cand, "r"); if (tf) { fclose(tf); snprintf(g_rules_override, sizeof g_rules_override, "%s", cand); } }
        }
    }
    if (load_rules(house) != 1) { fprintf(stderr, "rules refused\n"); return 4; }
    load_portals(house);   /* D281: data; no file = no portals */
    if (tp_id && (new_dir = portal_index(tp_id)) < 0) { fprintf(stderr, "unknown portal: %s\n", tp_id); return 2; }
    snprintf(desk, sizeof desk, "%s/%s", book, R.desk);
    snprintf(play, sizeof play, "%s/play.txt", desk);
    snprintf(proj, sizeof proj, "%s/play_state.txt", desk);
    if (load_start(book, R.desk) != 1) { fprintf(stderr, "start refused: run doom_start_op start %s first\n", R.desk); return 4; }
    if (load_spawn(desk) != 1) { fprintf(stderr, "spawn refused (START.txt)\n"); return 4; }
    if (load_map(desk) != 1) { fprintf(stderr, "map refused\n"); return 4; }
    if (cell_solid(ST.spawn_x, ST.spawn_y)) { fprintf(stderr, "spawn is a solid cell\n"); return 4; }
    /* 2026-12-01 (D197, step 5): the NEXT desk, loaded once from its own rules, START and map. The globals stay on the start desk. */
    save_level(0);
    nlv = 1;
    if (LV[0].r.have_next) {
        char p2[PB], d2[PB];
        snprintf(p2, sizeof p2, "%s/@.apps/doom/hangar/%s.pdl", house, LV[0].r.next);
        snprintf(d2, sizeof d2, "%s/%s", book, LV[0].r.next);
        if (load_rules_file(p2) != 1) { fprintf(stderr, "next desk rules refused (%s)\n", p2); return 4; }
        if (strcmp(R.desk, LV[0].r.next) || R.have_next) { fprintf(stderr, "next desk refused: its RULE desk is not the NEXT name, or it names a further desk\n"); return 4; }
        if (load_spawn(d2) != 1 || load_map(d2) != 1) { fprintf(stderr, "next desk refused: START or map\n"); return 4; }
        if (cell_solid(ST.spawn_x, ST.spawn_y)) { fprintf(stderr, "next desk: spawn is a solid cell\n"); return 4; }
        save_level(1);
        nlv = 2;
        use_level(0);
    }
    if (read_lines(play, rawl, MAXLINES, &nraw) == 4) { fprintf(stderr, "play ledger refused: too long\n"); return 4; }
    for (i = 0; i < nraw; i++) {
        char raw[LINEW], *fl[4];
        int k;
        if (!rawl[i][0] || rawl[i][0] == '#') continue;
        snprintf(raw, sizeof raw, "%s", rawl[i]);
        k = split(raw, fl, 4);
        /* a malformed IN row is not parsed here: the whole-file replay below refuses it (it cannot match what the replay makes) */
        if ((k != 3 && k != 4) || strcmp(fl[0], "IN")) continue;
        if (!strcmp(fl[1], "phase")) {
            int ph;
            for (ph = 0; ph < PH_COUNT; ph++) if (!strcmp(fl[2], PH_NAME[ph])) break;
            if (ph == PH_COUNT) continue;
            ins[nin].kind = IN_PHASE; ins[nin].dir = ph;
            nin++;
            continue;
        }
        if (!strcmp(fl[1], "level")) {   /* D197: the desk name is checked by the byte compare with the replay */
            ins[nin].kind = IN_LEVEL; ins[nin].dir = 0;
            nin++;
            continue;
        }
        if (!strcmp(fl[1], "turn") && (fl[2][0] == 'L' || fl[2][0] == 'R') && !fl[2][1]) {
            ins[nin].kind = IN_TURN; ins[nin].dir = fl[2][0] == 'R';
            nin++;
            continue;
        }
        if (!strcmp(fl[1], "use") && !strcmp(fl[2], "F")) {
            ins[nin].kind = IN_USE; ins[nin].dir = 0;
            nin++;
            continue;
        }
        if (!strcmp(fl[1], "restart")) {
            ins[nin].kind = IN_RESTART; ins[nin].dir = 0;
            nin++;
            continue;
        }
        if (!strcmp(fl[1], "aim") && (!strcmp(fl[2], "on") || !strcmp(fl[2], "off"))) {   /* D284 */
            ins[nin].kind = IN_AIM; ins[nin].dir = !strcmp(fl[2], "on");
            nin++;
            continue;
        }
        if (!strcmp(fl[1], "teleport")) {   /* D281: an unknown portal id is not parsed here: the whole-file replay refuses the ledger */
            int pi = portal_index(fl[2]);
            if (pi < 0) continue;
            ins[nin].kind = IN_TELEPORT; ins[nin].dir = pi;
            nin++;
            continue;
        }
        if (!strcmp(fl[1], "tick")) {
            ins[nin].kind = IN_TICK; ins[nin].dir = 0;
            nin++;
            continue;
        }
        if (!strcmp(fl[1], "melee") && fl[2][0] && !fl[2][1] && strchr(DIRNAME, fl[2][0])) {
            ins[nin].kind = IN_MELEE;
            ins[nin].dir = (int)(strchr(DIRNAME, fl[2][0]) - DIRNAME);
            nin++;
            continue;
        }
        if ((strcmp(fl[1], "move") && strcmp(fl[1], "shoot")) || !fl[2][0] || fl[2][1]) continue;
        if (!strchr(DIRNAME, fl[2][0])) continue;
        ins[nin].kind = strcmp(fl[1], "move") ? IN_SHOOT : IN_MOVE;
        ins[nin].dir = (int)(strchr(DIRNAME, fl[2][0]) - DIRNAME);
        ins[nin].face = -1;
        if (ins[nin].kind == IN_MOVE && k == 4 && fl[3][0] && !fl[3][1] && strchr(DIRNAME, fl[3][0]))
            ins[nin].face = (int)(strchr(DIRNAME, fl[3][0]) - DIRNAME);
        nin++;
    }
    /* 1. replay the ledger as it is and demand the file match the replay line for line */
    rc = generate(ins, nin, &w);
    if (rc) { fprintf(stderr, "play ledger refused: input %d is illegal in the replay\n", rc); return 4; }
#ifndef DH_MUT_NO_REPLAY
    if (nraw != nout) { fprintf(stderr, "play ledger refused: %d rows, replay makes %d\n", nraw, nout); return 4; }
    for (i = 0; i < nout; i++) {
        if (strcmp(rawl[i], outl[i])) { fprintf(stderr, "play ledger refused at line %d (not what the replay makes)\n", i + 1); return 4; }
    }
#endif
    if (!strcmp(verb, "status")) {
        printf("status=%s pos_x=%d pos_y=%d hp=%d ammo=%d turns=%d\n", ST_NAME[w.status], w.px, w.py, w.hp, w.ammo, w.turns);
        return 0;
    }
    if (!strcmp(verb, "project")) { write_projection(proj, &w); return 0; }
    if (!strcmp(verb, "save") || !strcmp(verb, "load")) {
        char dirp[PB], slot[PB];
        FILE *in, *out;
        int c;
        snprintf(dirp, sizeof dirp, "%s/saves", desk);
        snprintf(slot, sizeof slot, "%s/slot%c.txt", dirp, argv[3][0]);
        if (!strcmp(verb, "save")) {
            mkdir(dirp, 0755);
            in = fopen(play, "r");
            if (!in) { out = fopen(play, "w"); if (out) fclose(out); in = fopen(play, "r"); }
            out = fopen(slot, "w");
            if (!in || !out) return 9;
            while ((c = fgetc(in)) != EOF) fputc(c, out);
            fclose(in); fclose(out);
            printf("ok save %c\n", argv[3][0]);
            return 0;
        }
        in = fopen(slot, "r");
        out = fopen(play, "w");
        if (!in || !out) { if (in) fclose(in); if (out) fclose(out); return 4; }
        while ((c = fgetc(in)) != EOF) fputc(c, out);
        fclose(in); fclose(out);
        printf("ok load %c\n", argv[3][0]);
        return 0;
    }
    if (want_fire) new_dir = w.facing;
    /* 2. a player verb (or a phase): the new input is refused by a rule (exit 3, nothing written) or appended. A full turn
     * (move, shoot, fire) appends the player input and then the three monster phases in the same order the pages run them (D196). */
    ins[nin].kind = new_kind;
    ins[nin].dir = new_dir;
    ins[nin].face = new_face;
    {
        int nold = nout, ncount = nin + 1;
        if (full) {
            for (i = 0; i < PH_COUNT; i++) { ins[ncount].kind = IN_PHASE; ins[ncount].dir = i; ncount++; }
        }
        rc = generate(ins, ncount, &w);
        if (rc) {
            if (new_kind == IN_TURN) fprintf(stderr, "refused by a rule: turn %c\n", new_dir ? 'R' : 'L');
            else if (new_kind == IN_LEVEL || new_kind == IN_PHASE || new_kind == IN_USE || new_kind == IN_RESTART || new_kind == IN_TICK || new_kind == IN_TELEPORT || new_kind == IN_AIM)
                fprintf(stderr, "refused by a rule: %s\n", pl_verb[0] ? pl_verb : verb);
            else fprintf(stderr, "refused by a rule: %s %c\n", pl_verb[0] ? pl_verb : verb, DIRCH[new_dir]);
            return 3;
        }
        {
            FILE *f = fopen(play, "a");
            if (!f) return 9;
            for (i = nold; i < nout; i++) fprintf(f, "%s\n", outl[i]);
            fclose(f);
        }
    }
    write_projection(proj, &w);
    if (new_kind == IN_LEVEL)
        printf("ok next level=%s status=%s pos_x=%d pos_y=%d hp=%d ammo=%d\n", R.desk, ST_NAME[w.status], w.px, w.py, w.hp, w.ammo);
    else if (new_kind == IN_PHASE)
        printf("ok phase %s status=%s pos_x=%d pos_y=%d hp=%d ammo=%d\n", PH_NAME[new_dir], ST_NAME[w.status], w.px, w.py, w.hp, w.ammo);
    else if (new_kind == IN_TURN)
        printf("ok turn %c status=%s pos_x=%d pos_y=%d hp=%d ammo=%d\n", new_dir ? 'R' : 'L', ST_NAME[w.status], w.px, w.py, w.hp, w.ammo);
    else if (new_kind == IN_USE || new_kind == IN_RESTART || new_kind == IN_TICK || new_kind == IN_TELEPORT || new_kind == IN_AIM)
        printf("ok %s status=%s pos_x=%d pos_y=%d hp=%d ammo=%d\n", pl_verb, ST_NAME[w.status], w.px, w.py, w.hp, w.ammo);
    else
        printf("ok %s %c status=%s pos_x=%d pos_y=%d hp=%d ammo=%d\n", pl_verb, DIRCH[new_dir], ST_NAME[w.status], w.px, w.py, w.hp, w.ammo);
    return 0;
}
