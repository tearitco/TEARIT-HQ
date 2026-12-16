/*
 * chim_ai_op -- Chimochio AI player driving input exactly like a human,
 * through the input relay (never by calling chim_play_op directly).
 *
 * Usage: chim_ai_op <mapdir> <rules.pdl> <ledger.pdl> <relayfile>
 *
 * Owner rule 2026-12-15: the AI player must drive input THE SAME WAY a
 * human does, through the relay -- never by calling chim_play_op.
 *
 * Relay format (house input relay, &.widgits/_shared-lib/ops/relay_drive.c):
 * a human driver appends "KEY_PRESSED: <decimal>" lines to
 * <house>/#.desktop/entity_menu_history/<pid>.txt. Keycodes: enter=13,
 * esc=27, space=32, up=200, down=201, left=202, right=203, and single
 * characters are their ASCII code. This op appends such lines to the
 * <relayfile> path given on the command line (the caller passes the
 * per-pid relay file), creating/appending it, one line per key press.
 *
 * Adapter protocol v1 (the human-equivalent input contract):
 *   - The cursor starts on the acting unit's tile (adapter state; the
 *     same assumption a human makes after possessing/selecting focus on
 *     that unit -- this op does not move the cursor to the unit first).
 *   - ENTER (13)        = select the unit at the cursor.
 *   - Arrow keys 200/201/202/203 (up/down/left/right)
 *                       = move the cursor one tile.
 *   - SPACE (32)        = confirm a MOVE to the cursor tile.
 *   - ENTER again while the cursor is on an adjacent enemy
 *                       = CAPTURE that enemy.
 *   - Key 'p' (112)     = PASS the turn.
 * So a capture is: ENTER, arrow(s) from the attacker tile onto the
 * enemy tile, ENTER. A move is: ENTER, arrows along the path to the
 * destination tile, SPACE. A pass is: 'p' alone.
 *
 * Derivation (same derivations as chim_move_op.c / chim_capture_op.c /
 * chim_board_op.c, whose parsing this copies):
 *   board : cells.txt width=/height= header; a tile EXISTS iff its
 *           cells.txt token != "0,0"; map.txt 'W' = wall, else walkable.
 *   rules : RULE | move_points | <sheet> | <n>
 *           RULE | attack      | <sheet> | <n>
 *           RULE | defence     | <sheet> | <n>   (first matching row wins)
 *   ledger: SEAT | P<n> | <quadrant> | <kind> | <name>
 *           SPAWN | <unit> | P<n> | <sheet> | <charIndex> | <x> | <y>
 *           TURN | <n> | P<n>          (current seat = last TURN row)
 *           MOVE | <unit> | <x0>,<y0> | <x1>,<y1> | ... (position = last
 *           MOVE target, else SPAWN)
 *           CAPTURE | <unit> | takes | <unit> | <x>,<y>
 *           (dead = units named as the CAPTURE target, field 4)
 *   spawn order = the order units first appear in a SPAWN row.
 *
 * Strategy (deterministic, spawn order = ledger SPAWN order):
 *   1. If the current seat's SEAT kind != "ai": print
 *      "REFUSE | NOTAI", exit 3, and write NOTHING to the relay file.
 *   2. Capture: the first own living unit (spawn order) with an adjacent
 *      living enemy it beats (attack > defence per RULE rows) ->
 *      emit ENTER, the arrow step onto the enemy tile, ENTER.
 *      Print "AI | <seat> | capture <attacker> -> <target>".
 *   3. Else move: for each own living unit (spawn order), BFS shortest
 *      path (4-neighbour, non-W, exists, unoccupied by a living unit)
 *      to every reachable tile within move_points; score = Manhattan
 *      distance from the tile to the nearest living enemy; keep the
 *      best (lowest score, tiebreak: earlier unit, then BFS discovery
 *      order). If the best score < that unit's current distance to the
 *      nearest living enemy -> emit ENTER, arrows along the BFS path,
 *      SPACE. Print "AI | <seat> | move <unit> -> <tx>,<ty> cost=<steps>".
 *   4. Else emit 'p' (112 = PASS) and print "AI | <seat> | pass".
 *
 * Every relay line appended is also printed to stdout prefixed
 * "RELAY | ". Exit 0 when an action (capture/move/pass) was emitted;
 * exit 2 on usage/file/parse errors (message to stderr); exit 3 on
 * REFUSE | NOTAI. This op never modifies the ledger, rules or board:
 * the human-equivalent key presses are its only output, and the engine
 * (chim_play_op, driven by the relay) remains the only writer of game
 * state.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>

#define LINE_CAP 8192
#define NAME_CAP 64
#define MAX_FIELDS 16

/* relay keycodes (relay_drive.c keycode table) */
#define KEY_ENTER 13
#define KEY_SPACE 32
#define KEY_UP 200
#define KEY_DOWN 201
#define KEY_LEFT 202
#define KEY_RIGHT 203
#define KEY_PASS 'p' /* 112 */

typedef struct {
    char name[NAME_CAP];
    char seat[NAME_CAP];   /* owning seat, from SPAWN */
    char sheet[NAME_CAP];  /* RULE lookup key, from SPAWN */
    int spawn_x, spawn_y;
    int x, y;              /* derived current position */
    int has_spawn;
    int has_move;
    int spawn_seq;         /* SPAWN order (0-based); -1 until first SPAWN */
} Unit;

typedef struct {
    char sheet[NAME_CAP];
    int kind;              /* 0 = move_points, 1 = attack, 2 = defence */
    int value;
} Rule;

typedef struct {
    char seat[NAME_CAP];
    char kind[NAME_CAP];   /* SEAT kind field, e.g. "ai" / "human" */
} Seat;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_ai_op: %s: %s\n", path, msg);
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

/* chim_board_op.c/chim_move_op.c open_in(): join mapdir + name. */
static FILE *open_in(const char *dir, const char *name, char *buf, size_t cap)
{
    size_t dlen = strlen(dir);
    int need_slash = (dlen > 0 && dir[dlen - 1] != '/');
    int n = snprintf(buf, cap, "%s%s%s", dir, need_slash ? "/" : "", name);
    if (n < 0 || (size_t)n >= cap) {
        fprintf(stderr, "chim_ai_op: path too long: %s/%s\n", dir, name);
        exit(2);
    }
    FILE *f = fopen(buf, "r");
    if (!f)
        die2(buf, "cannot open (missing?)");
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

/* --- units --- */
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
    return (int)(*n)++;
}

/* Un-dead: drop every list entry named <name> (REVIVE row). A later
 * CAPTURE appends it again, so file order still decides. */
static void dead_clear(char (*dead)[NAME_CAP], size_t *ndead, const char *name)
{
    size_t w = 0;
    for (size_t i = 0; i < *ndead; i++) {
        if (strcmp(dead[i], name) == 0)
            continue;
        if (w != i)
            memcpy(dead[w], dead[i], NAME_CAP);
        w++;
    }
    *ndead = w;
}

static int unit_is_dead(const char dead[][NAME_CAP], size_t ndead,
                        const char *name)
{
    for (size_t i = 0; i < ndead; i++)
        if (strcmp(dead[i], name) == 0)
            return 1;
    return 0;
}

/* Spawn-order view: spawned units sorted by spawn_seq. */
static int cmp_unit_ptr(const void *a, const void *b)
{
    const Unit *ua = *(Unit *const *)a;
    const Unit *ub = *(Unit *const *)b;
    return ua->spawn_seq - ub->spawn_seq;
}

/* --- rules: first matching row wins (chim_move_op/chim_capture_op) --- */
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

/* --- seats: keyed by seat name, a later SEAT row replaces the kind --- */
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

/* --- relay emission --- */
static FILE *g_relay = NULL;

static void emit_key(int code)
{
    fprintf(g_relay, "KEY_PRESSED: %d\n", code);
    printf("RELAY | KEY_PRESSED: %d\n", code);
}

/* Arrow keycode for one 4-neighbour step (dx,dy) is a unit step. */
static int arrow_for_step(int dx, int dy)
{
    if (dx == 1 && dy == 0) return KEY_RIGHT;
    if (dx == -1 && dy == 0) return KEY_LEFT;
    if (dx == 0 && dy == 1) return KEY_DOWN;
    if (dx == 0 && dy == -1) return KEY_UP;
    return -1;
}

int main(int argc, char **argv)
{
    if (argc != 5) {
        fprintf(stderr,
                "usage: chim_ai_op <mapdir> <rules.pdl> <ledger.pdl> "
                "<relayfile>\n");
        return 2;
    }
    const char *mapdir = argv[1];
    const char *rules_path = argv[2];
    const char *ledger_path = argv[3];
    const char *relay_path = argv[4];

    char path[LINE_CAP];
    char line[LINE_CAP];

    /* --- board: cells.txt width=/height= + existence, map.txt walls
     *     (chim_board_op.c / chim_move_op.c) --- */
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

    /* cells.txt floor slots: "<floor>,<wall>" tokens after "cells";
     * a tile exists iff its token != "0,0". */
    unsigned char *exists =
        xrealloc(NULL, (size_t)w * (size_t)h, "cells.txt");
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
                    fprintf(stderr, "%s: bad cells row %ld\n",
                            path, crow + 1);
                    return 2;
                }
                long wl = strtol(e + 1, &e, 10);
                exists[(size_t)crow * (size_t)w + (size_t)cx2] =
                    (fl != 0 || wl != 0);
                while (*e && *e != ' ' && *e != '\t' && *e != '\n' &&
                       *e != '\r')
                    e++;
                q = e;
            }
            crow++;
        }
        fclose(cf);
        if (!in_cells || crow != h) {
            fprintf(stderr, "%s: cells rows %ld, want %d\n",
                    path, crow, h);
            return 2;
        }
    }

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
            fprintf(stderr,
                    "chim_ai_op: %s: row %ld has length %zu, want %d\n",
                    path, rows + 1, len, w);
            return 2;
        }
        if (rows >= h) {
            fprintf(stderr, "chim_ai_op: %s: more than %d rows\n",
                    path, h);
            return 2;
        }
        memcpy(grid + (size_t)rows * (size_t)w, line, (size_t)w);
        rows++;
    }
    fclose(f);
    if (rows != h) {
        fprintf(stderr, "chim_ai_op: %s: %ld rows, want %d\n",
                path, rows, h);
        return 2;
    }

    /* --- rules.pdl: move_points / attack / defence --- */
    Rule *rules = NULL;
    size_t nrules = 0, rulecap = 0;
    f = open_path(rules_path);
    long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1 || strcmp(fields[0], "RULE") != 0)
            continue;
        int kind;
        if (nf == 4 && strcmp(fields[1], "move_points") == 0)
            kind = 0;
        else if (nf == 4 && strcmp(fields[1], "attack") == 0)
            kind = 1;
        else if (nf == 4 && strcmp(fields[1], "defence") == 0)
            kind = 2;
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
    fclose(f);

    /* --- ledger.pdl: seats, units, dead, current seat --- */
    Unit *units = NULL;
    size_t nunits = 0, unitcap = 0;
    Seat *seats = NULL;
    size_t nseats = 0, seatcap = 0;
    char (*dead)[NAME_CAP] = NULL;
    size_t ndead = 0, deadcap = 0;
    char current_seat[NAME_CAP] = "";
    int have_turn = 0;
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
                fprintf(stderr, "%s:%ld: bad SEAT row\n",
                        ledger_path, lineno);
                return 2;
            }
            seat_record(&seats, &nseats, &seatcap, fields[1], fields[3]);
        } else if (strcmp(fields[0], "SPAWN") == 0) {
            int sx, sy;
            if (nf < 7 || !parse_int(fields[5], &sx) ||
                !parse_int(fields[6], &sy)) {
                fprintf(stderr, "%s:%ld: bad SPAWN row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap,
                                       fields[1]);
            Unit *u = &units[idx];
            snprintf(u->seat, sizeof u->seat, "%s", fields[2]);
            snprintf(u->sheet, sizeof u->sheet, "%s", fields[3]);
            u->spawn_x = sx;
            u->spawn_y = sy;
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
                fprintf(stderr, "%s:%ld: bad MOVE row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap,
                                       fields[1]);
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
                dead = xrealloc(dead, deadcap * sizeof *dead,
                                ledger_path);
            }
            snprintf(dead[ndead], sizeof dead[ndead], "%s", fields[3]);
            ndead++;
        } else if (strcmp(fields[0], "REVIVE") == 0) {
            /* REVIVE | <target> | by | <unit>: un-dead the target (CAPTURE
             * after REVIVE makes it dead again, file order). */
            if (nf != 4 || strcmp(fields[2], "by") != 0 ||
                !*fields[1] || !*fields[3]) {
                fprintf(stderr, "%s:%ld: bad REVIVE row\n",
                        ledger_path, lineno);
                return 2;
            }
            dead_clear(dead, &ndead, fields[1]);
        } else if (strcmp(fields[0], "TURN") == 0) {
            if (nf < 3) {
                fprintf(stderr, "%s:%ld: bad TURN row\n",
                        ledger_path, lineno);
                return 2;
            }
            snprintf(current_seat, sizeof current_seat, "%s", fields[2]);
            have_turn = 1;
        }
        /* PASS rows carry no state needed here. */
    }
    fclose(f);

    /* --- strategy step 1: the current seat must be an ai seat.
     * Checked before the relay file is touched: NOTAI writes nothing. */
    const char *kind = have_turn ? seat_kind_of(seats, nseats,
                                                current_seat)
                                 : NULL;
    if (!kind || strcmp(kind, "ai") != 0) {
        printf("REFUSE | NOTAI\n");
        free(dead);
        free(seats);
        free(units);
        free(rules);
        free(grid);
        free(exists);
        return 3;
    }

    /* Spawn-ordered view of the spawned units. */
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

    /* From here an action will be emitted: open the relay (append). */
    g_relay = fopen(relay_path, "a");
    if (!g_relay)
        die2(relay_path, "cannot open relay file for append");

    int rc = 0;

    /* --- strategy step 2: capture --- */
    Unit *cap_atk = NULL, *cap_tgt = NULL;
    for (size_t oi = 0; oi < norder && !cap_atk; oi++) {
        Unit *u = order[oi];
        if (strcmp(u->seat, current_seat) != 0)
            continue;
        if (unit_is_dead(dead, ndead, u->name))
            continue;
        int attack;
        if (!rule_lookup(rules, nrules, 1, u->sheet, &attack))
            continue;
        /* adjacent living enemies, in spawn order */
        for (size_t oj = 0; oj < norder; oj++) {
            Unit *e = order[oj];
            if (strcmp(e->seat, current_seat) == 0)
                continue;
            if (unit_is_dead(dead, ndead, e->name))
                continue;
            if (manhattan(u->x, u->y, e->x, e->y) != 1)
                continue;
            int defence;
            if (!rule_lookup(rules, nrules, 2, e->sheet, &defence))
                continue;
            if (attack > defence) {
                cap_atk = u;
                cap_tgt = e;
                break;
            }
        }
    }
    if (cap_atk) {
        emit_key(KEY_ENTER);
        emit_key(arrow_for_step(cap_tgt->x - cap_atk->x,
                                cap_tgt->y - cap_atk->y));
        emit_key(KEY_ENTER);
        printf("AI | %s | capture %s -> %s\n",
               current_seat, cap_atk->name, cap_tgt->name);
        fclose(g_relay);
        rc = 0;
        goto done;
    }

    /* --- strategy step 3: move toward the nearest living enemy --- */
    {
        /* Living enemies: any spawned unit of another seat, not dead. */
        int have_enemy = 0;
        for (size_t oi = 0; oi < norder; oi++) {
            Unit *e = order[oi];
            if (strcmp(e->seat, current_seat) != 0 &&
                !unit_is_dead(dead, ndead, e->name))
                have_enemy = 1;
        }

        Unit *best_unit = NULL;
        int best_score = INT_MAX, best_tx = 0, best_ty = 0, best_cost = 0;
        int *best_parent = NULL; /* BFS parents for best_unit's search */

        if (have_enemy) {
            size_t ncells = (size_t)w * (size_t)h;
            int *dist = xrealloc(NULL, ncells * sizeof *dist, "bfs");
            int *parent = xrealloc(NULL, ncells * sizeof *parent, "bfs");
            int *queue = xrealloc(NULL, ncells * sizeof *queue, "bfs");
            /* neighbour order copies chim_move_op BFS: R, L, D, U */
            static const int dx[4] = {1, -1, 0, 0};
            static const int dy[4] = {0, 0, 1, -1};

            for (size_t oi = 0; oi < norder; oi++) {
                Unit *u = order[oi];
                if (strcmp(u->seat, current_seat) != 0)
                    continue;
                if (unit_is_dead(dead, ndead, u->name))
                    continue;
                int mp;
                if (!rule_lookup(rules, nrules, 0, u->sheet, &mp))
                    continue;
                if (u->x < 0 || u->x >= w || u->y < 0 || u->y >= h)
                    continue;
                for (size_t i = 0; i < ncells; i++) {
                    dist[i] = -1;
                    parent[i] = -1;
                }
                size_t qh = 0, qt = 0;
                int sidx = u->y * w + u->x;
                dist[sidx] = 0;
                queue[qt++] = sidx;
                while (qh < qt) {
                    int cur = queue[qh++];
                    int cx = cur % w, cy = cur / w;
                    for (int k = 0; k < 4; k++) {
                        int nx = cx + dx[k], ny = cy + dy[k];
                        if (nx < 0 || nx >= w || ny < 0 || ny >= h)
                            continue;
                        int nidx = ny * w + nx;
                        if (dist[nidx] >= 0)
                            continue;
                        if (grid[nidx] == 'W')
                            continue;
                        if (!exists[nidx])
                            continue;
                        int occupied = 0;
                        for (size_t m = 0; m < norder; m++) {
                            Unit *o = order[m];
                            if (!unit_is_dead(dead, ndead, o->name) &&
                                o->x == nx && o->y == ny) {
                                occupied = 1;
                                break;
                            }
                        }
                        if (occupied)
                            continue;
                        dist[nidx] = dist[cur] + 1;
                        parent[nidx] = cur;
                        queue[qt++] = nidx;
                    }
                }
                /* queue[] is BFS discovery order. Strict "<" keeps the
                 * earlier unit / earlier discovery on ties. */
                for (size_t qi = 0; qi < qt; qi++) {
                    int idx = queue[qi];
                    if (dist[idx] > mp)
                        continue;
                    int tx = idx % w, ty = idx / w;
                    int score = INT_MAX;
                    for (size_t m = 0; m < norder; m++) {
                        Unit *e = order[m];
                        if (strcmp(e->seat, current_seat) == 0 ||
                            unit_is_dead(dead, ndead, e->name))
                            continue;
                        int d = manhattan(tx, ty, e->x, e->y);
                        if (d < score)
                            score = d;
                    }
                    if (score < best_score) {
                        best_score = score;
                        best_unit = u;
                        best_tx = tx;
                        best_ty = ty;
                        best_cost = dist[idx];
                        free(best_parent);
                        best_parent = xrealloc(NULL,
                                               ncells * sizeof *best_parent,
                                               "bfs");
                        memcpy(best_parent, parent,
                               ncells * sizeof *best_parent);
                    }
                }
            }
            free(queue);
            free(parent);
            free(dist);
        }

        int do_move = 0;
        if (best_unit) {
            int cur_dist = INT_MAX;
            for (size_t m = 0; m < norder; m++) {
                Unit *e = order[m];
                if (strcmp(e->seat, current_seat) == 0 ||
                    unit_is_dead(dead, ndead, e->name))
                    continue;
                int d = manhattan(best_unit->x, best_unit->y,
                                  e->x, e->y);
                if (d < cur_dist)
                    cur_dist = d;
            }
            if (best_score < cur_dist)
                do_move = 1;
        }

        if (do_move) {
            /* Reconstruct path start..target via best_parent, then emit
             * ENTER, one arrow per step along it, SPACE. */
            int *rev = xrealloc(NULL,
                                 (size_t)(best_cost + 1) * sizeof *rev,
                                 "path");
            int nrev = 0;
            int tidx = best_ty * w + best_tx;
            for (int cur = tidx; cur != -1; cur = best_parent[cur])
                rev[nrev++] = cur;
            emit_key(KEY_ENTER);
            for (int i = nrev - 1; i > 0; i--) {
                int from = rev[i], to = rev[i - 1];
                emit_key(arrow_for_step((to % w) - (from % w),
                                        (to / w) - (from / w)));
            }
            emit_key(KEY_SPACE);
            printf("AI | %s | move %s -> %d,%d cost=%d\n",
                   current_seat, best_unit->name, best_tx, best_ty,
                   best_cost);
            free(rev);
            fclose(g_relay);
            rc = 0;
        } else {
            /* --- strategy step 4: pass --- */
            emit_key(KEY_PASS);
            printf("AI | %s | pass\n", current_seat);
            fclose(g_relay);
            rc = 0;
        }
        free(best_parent);
    }

done:
    free(order);
    free(dead);
    free(seats);
    free(units);
    free(rules);
    free(grid);
    free(exists);
    return rc;
}
