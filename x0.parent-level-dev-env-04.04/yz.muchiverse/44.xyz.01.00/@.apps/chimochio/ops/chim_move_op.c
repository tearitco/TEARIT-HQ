/*
 * chim_move_op -- validate one Chimochio move against board+ledger rules.
 *
 * Usage: chim_move_op <mapdir> <rules.pdl> <ledger.pdl> <unit> <tx> <ty>
 *
 * Board parsing copies the approach of @.apps/chimochio/ops/chim_board_op.c:
 *   cells.txt header lines "width=<w>" / "height=<h>"
 *   map.txt    h rows of w glyphs; 'W' = wall, anything else walkable
 * (events.txt is not needed here; units and positions come from the ledger.)
 *
 * Rules file rows:  RULE | move_points | <sheet> | <n>
 *                   RULE | range_lim   | <unit>  | <n>  (per-unit original
 *                   rangeLim from TSOTSSECRETS names/notes; wins over sheet)
 * PER-UNIT OVERRIDE: RULE | move_points | <unit> | <n> is also accepted
 * (chim_pieces_op apply shadow file). Budget lookup order, first match
 * wins: range_lim keyed by unit, then move_points keyed by unit NAME,
 * then move_points keyed by sheet (legacy). A shadow file placed FIRST
 * therefore overrides the sheet budget. A unit name identical to a
 * sheet name is ambiguous: the name pass wins.
 * TURN BUDGET:      RULE | actions_per_turn | <n>   (first row wins; no row or
 * 0 = no limit). Actions used = MOVE, CAPTURE, SKILL and DEFEND rows by units
 * of the current seat since the last TURN row (the count chim_fsm_op makes).
 * Derived from the ledger each call, never stored. Gates MOVE only.
 * Ledger rows (pipe-separated, fields trimmed):
 *   SEAT  | P<n> | <quadrant> | <kind> | <name>
 *   SPAWN | <unit> | P<n> | <sheet> | <charIndex> | <x> | <y>
 *   TURN  | <n> | P<n>
 *   MOVE  | <unit> | <x0>,<y0> | <x1>,<y1> | cost | <n> | path | <x>,<y>;...
 *   LEVER | <unit> | <x>,<y> | on|off  (fence replay; see fence block below)
 *   PASS  | P<n>
 *
 * Derived position of a unit = target of its last MOVE row, else its SPAWN.
 * Current seat = seat of the last TURN row.
 *
 * Checks, in order (first failure wins; prints "REFUSE | <CODE>", exit 3):
 *   NOUNIT   unit not in ledger
 *   NOTURN   unit's seat != current seat (including: no TURN row at all)
 *   MOVED    this unit already made its moves this turn: RULE | moves_per_unit | <n> (no row or 0 = no limit)
 *   TURNFULL the seat has no action left this turn (see TURN BUDGET)
 *   NORULE   no RULE | move_points | <unit sheet> | <n> row
 *   BOUNDS   target outside board
 *   WALL     target map.txt cell is W
 *   WALLSLOT target cells.txt WALL slot > 0 (a 3D dimension wall tile:
 *            drawn as building/roof in the third dimension, unmovable
 *            in the square 2D board; owner 2026-12-15)
 *   VOID     target cells.txt token is "0,0" (no floor and no wall tile
 *            exists there: painted black void / off the playing floor;
 *            units may not land or pass through such tiles. The mover's
 *            own start tile is exempt so a unit spawned on a floorless
 *            tile can walk off it.)
 *   A tile is enterable iff floor slot > 0 AND wall slot == 0 AND not W.
 *   OCCUPIED target holds any unit (derived positions, incl. the mover)
 *   BLOCKED  no 4-neighbour BFS path over non-W, unoccupied cells
 *   BUDGET   shortest path cost (steps) > move_points
 *
 * Success: prints "OK | <unit> | cost=<steps> | path=<x>,<y>;<x>,<y>;..."
 * with the path including start and target, exit 0.
 * Usage / file errors: message to stderr, exit 2.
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
    int x, y;          /* derived current position */
    int has_spawn;
    int has_move;
} Unit;

typedef struct {
    char sheet[NAME_CAP];
    int move_points;
} Rule;

typedef struct {
    char unit[NAME_CAP];
    int range_lim;
} UnitLim;

/* fence/lever replay (spec 3.5): fence tiles + on/off state (default on);
 * lever tile -> fence id binding. One RULE row per fence id in practice. */
typedef struct { char id[NAME_CAP]; int on; int *xy; size_t n, cap; } Fence;
typedef struct { int x, y; char fence[NAME_CAP]; } LeverBind;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_move_op: %s: %s\n", path, msg);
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

/* chim_board_op.c open_in(): join mapdir + name, exit 2 if it cannot open. */
static FILE *open_in(const char *dir, const char *name, char *buf, size_t cap)
{
    size_t dlen = strlen(dir);
    int need_slash = (dlen > 0 && dir[dlen - 1] != '/');
    int n = snprintf(buf, cap, "%s%s%s", dir, need_slash ? "/" : "", name);
    if (n < 0 || (size_t)n >= cap) {
        fprintf(stderr, "chim_move_op: path too long: %s/%s\n", dir, name);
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
    return (int)(*n)++;
}

static int unit_find(const Unit *arr, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].name, name) == 0)
            return (int)i;
    return -1;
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
                "usage: chim_move_op <mapdir> <rules.pdl> <ledger.pdl> "
                "<unit> <tx> <ty>\n");
        return 2;
    }
    const char *mapdir = argv[1];
    const char *rules_path = argv[2];
    const char *ledger_path = argv[3];
    const char *unit_name = argv[4];
    int tx, ty;
    if (!parse_int(argv[5], &tx) || !parse_int(argv[6], &ty)) {
        fprintf(stderr, "chim_move_op: bad target coordinates: %s %s\n",
                argv[5], argv[6]);
        return 2;
    }

    char path[LINE_CAP];
    char line[LINE_CAP];

    /* --- board: cells.txt width=/height=, map.txt rows (chim_board_op) --- */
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

    /* cells.txt floor slots: "<floor>,<wall>" tokens after the "cells" line.
     * Slot 0 = no floor tile (painted void). Parsed here because movement
     * legality needs floor existence, not just the W walls of map.txt. */
    unsigned char *exists = xrealloc(NULL, (size_t)w * (size_t)h, "cells.txt"); /* 1 = enterable floor (floor>0 && wall==0) */
    unsigned char *wallslot = xrealloc(NULL, (size_t)w * (size_t)h, "cells.txt"); /* 1 = wall slot > 0 */
    unsigned char *floorv = xrealloc(NULL, (size_t)w * (size_t)h, "cells.txt"); /* raw floor>0, for fence-off replay */
    {
        long crow = 0; int in_cells = 0;
        FILE *cf = open_in(mapdir, "cells.txt", path, sizeof path);
        while (fgets(line, sizeof line, cf)) {
            if (!in_cells) {
                if (strncmp(line, "cells", 5) == 0) in_cells = 1;
                continue;
            }
            if (crow >= h) break;
            const char *q = line;
            for (int cx2 = 0; cx2 < w; cx2++) {
                char *e; long fl = strtol(q, &e, 10);
                if (e == q || *e != ',') { fprintf(stderr, "%s: bad cells row %ld\n", path, crow + 1); return 2; }
                long wl = strtol(e + 1, &e, 10);
                exists[(size_t)crow * (size_t)w + (size_t)cx2] = (fl != 0 && wl == 0);
                wallslot[(size_t)crow * (size_t)w + (size_t)cx2] = (wl != 0);
                floorv[(size_t)crow * (size_t)w + (size_t)cx2] = (fl != 0);
                while (*e && *e != ' ' && *e != '\t' && *e != '\n' && *e != '\r') e++;
                q = e;
            }
            crow++;
        }
        fclose(cf);
        if (!in_cells || crow != h) { fprintf(stderr, "%s: cells rows %ld, want %d\n", path, crow, h); return 2; }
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
            fprintf(stderr, "chim_move_op: %s: row %ld has length %zu, want %d\n",
                    path, rows + 1, len, w);
            return 2;
        }
        if (rows >= h) {
            fprintf(stderr, "chim_move_op: %s: more than %d rows\n", path, h);
            return 2;
        }
        memcpy(grid + (size_t)rows * (size_t)w, line, (size_t)w);
        rows++;
    }
    fclose(f);
    if (rows != h) {
        fprintf(stderr, "chim_move_op: %s: %ld rows, want %d\n", path, rows, h);
        return 2;
    }

    /* --- rules.pdl: RULE | move_points | <sheet> | <n> --- */
    Rule *rules = NULL;
    size_t nrules = 0, rulecap = 0;
    UnitLim *lims = NULL;
    size_t nlim = 0, limcap = 0;
    int act_limit = 0, have_act_limit = 0;   /* RULE | actions_per_turn */
    int unit_limit = 0, my_moves = 0;        /* RULE | moves_per_unit ; this unit's MOVE rows since the last TURN */
    Fence *fences = NULL; size_t nfences = 0, fencecap = 0;
    LeverBind *levers = NULL; size_t nlevers = 0, levercap = 0;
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
        if (nf >= 2 && strcmp(fields[1], "moves_per_unit") == 0) {
            if (nf != 3 || !parse_int(fields[2], &unit_limit) || unit_limit < 0) {
                fprintf(stderr, "%s:%ld: bad moves_per_unit row\n", rules_path, lineno);
                return 2;
            }
        } else if (nf >= 2 && strcmp(fields[1], "actions_per_turn") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v) || v < 0) {
                fprintf(stderr, "%s:%ld: bad actions_per_turn row\n",
                        rules_path, lineno);
                return 2;
            }
            if (!have_act_limit) { act_limit = v; have_act_limit = 1; }
        } else if (nf == 4 && strcmp(fields[1], "range_lim") == 0) {
            int v;
            if (!parse_int(fields[3], &v)) {
                fprintf(stderr, "%s:%ld: bad range_lim value '%s'\n",
                        rules_path, lineno, fields[3]);
                return 2;
            }
            if (nlim == limcap) {
                limcap = limcap ? limcap * 2 : 16;
                lims = xrealloc(lims, limcap * sizeof *lims, rules_path);
            }
            snprintf(lims[nlim].unit, sizeof lims[nlim].unit, "%s", fields[2]);
            lims[nlim].range_lim = v;
            nlim++;
        } else if (nf == 4 && strcmp(fields[1], "move_points") == 0) {
            int pts;
            if (!parse_int(fields[3], &pts)) {
                fprintf(stderr, "%s:%ld: bad move_points value '%s'\n",
                        rules_path, lineno, fields[3]);
                return 2;
            }
            if (nrules == rulecap) {
                rulecap = rulecap ? rulecap * 2 : 16;
                rules = xrealloc(rules, rulecap * sizeof *rules, rules_path);
            }
            snprintf(rules[nrules].sheet, sizeof rules[nrules].sheet,
                     "%s", fields[2]);
            rules[nrules].move_points = pts;
            nrules++;
        } else if (nf >= 2 && (strcmp(fields[1], "fence") == 0 ||
                   strcmp(fields[1], "lever") == 0)) {
            /* RULE | fence | <id> | tiles=<x>,<y>;...  /
             * RULE | lever | <x>,<y> | fence=<id>. Malformed = exit 2
             * (same as bad move_points); other RULE kinds ignored. */
            int lx, ly, ok;
            ok = nf == 4 && ((strcmp(fields[1], "fence") == 0 && fields[2][0] &&
                    strncmp(fields[3], "tiles=", 6) == 0) ||
                   (strcmp(fields[1], "lever") == 0 &&
                    parse_pair(fields[2], &lx, &ly) &&
                    lx >= 0 && lx < w && ly >= 0 && ly < h &&
                    strncmp(fields[3], "fence=", 6) == 0 && fields[3][6]));
            if (!ok) {
                fprintf(stderr, "%s:%ld: bad %s row\n",
                        rules_path, lineno, fields[1]);
                return 2;
            }
            if (strcmp(fields[1], "lever") == 0) {
                if (nlevers == levercap) {
                    levercap = levercap ? levercap * 2 : 8;
                    levers = xrealloc(levers, levercap * sizeof *levers, rules_path);
                }
                levers[nlevers].x = lx; levers[nlevers].y = ly;
                snprintf(levers[nlevers].fence, sizeof levers[nlevers].fence,
                         "%s", fields[3] + 6);
                nlevers++;
            } else {
                if (nfences == fencecap) {
                    fencecap = fencecap ? fencecap * 2 : 8;
                    fences = xrealloc(fences, fencecap * sizeof *fences, rules_path);
                }
                Fence *fe = &fences[nfences];
                memset(fe, 0, sizeof *fe); fe->on = 1;
                snprintf(fe->id, sizeof fe->id, "%s", fields[2]);
                nfences++;
                for (char *p = fields[3] + 6; *p; ) {
                    char *semi = strchr(p, ';');
                    if (semi) *semi = '\0';
                    int fx, fy;
                    if (!parse_pair(p, &fx, &fy) ||
                        fx < 0 || fx >= w || fy < 0 || fy >= h) {
                        fprintf(stderr, "%s:%ld: bad fence row\n",
                                rules_path, lineno);
                        return 2;
                    }
                    if (fe->n == fe->cap) {
                        fe->cap = fe->cap ? fe->cap * 2 : 8;
                        fe->xy = xrealloc(fe->xy,
                            fe->cap * 2 * sizeof *fe->xy, rules_path);
                    }
                    fe->xy[2 * fe->n] = fx; fe->xy[2 * fe->n + 1] = fy;
                    fe->n++;
                    if (!semi) break;
                    p = semi + 1;
                    if (!*p) { fprintf(stderr, "%s:%ld: bad fence row\n", rules_path, lineno); return 2; }
                }
                if (fe->n == 0) {
                    fprintf(stderr, "%s:%ld: bad fence row\n",
                            rules_path, lineno);
                    return 2;
                }
            }
        }
    }
    fclose(f);

    /* --- ledger.pdl: SPAWN defines units; last MOVE/TURN wins --- */
    Unit *units = NULL;
    size_t nunits = 0, unitcap = 0;
    char current_seat[NAME_CAP] = "";
    int have_turn = 0;
    int acts_used = 0;   /* by the current seat since the last TURN row */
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
        if (have_turn && nf >= 2 && (strcmp(fields[0], "MOVE") == 0 ||
                strcmp(fields[0], "CAPTURE") == 0 ||
                strcmp(fields[0], "SKILL") == 0 ||
                strcmp(fields[0], "DEFEND") == 0)) {
            int a = unit_find(units, nunits, fields[1]);
            if (a >= 0 && units[a].has_spawn &&
                    strcmp(units[a].seat, current_seat) == 0)
                acts_used++;
        }
        if (strcmp(fields[0], "SPAWN") == 0) {
            int sx, sy;
            if (nf < 7 || !parse_int(fields[5], &sx) || !parse_int(fields[6], &sy)) {
                fprintf(stderr, "%s:%ld: bad SPAWN row\n", ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            Unit *u = &units[idx];
            snprintf(u->seat, sizeof u->seat, "%s", fields[2]);
            snprintf(u->sheet, sizeof u->sheet, "%s", fields[3]);
            u->spawn_x = sx;
            u->spawn_y = sy;
            u->has_spawn = 1;
            if (!u->has_move) {
                u->x = sx;
                u->y = sy;
            }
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
            if (strcmp(fields[1], unit_name) == 0)
                my_moves++;
        } else if (strcmp(fields[0], "TURN") == 0) {
            if (nf < 3) {
                fprintf(stderr, "%s:%ld: bad TURN row\n", ledger_path, lineno);
                return 2;
            }
            snprintf(current_seat, sizeof current_seat, "%s", fields[2]);
            have_turn = 1;
            acts_used = 0;
            my_moves = 0;
        } else if (strcmp(fields[0], "LEVER") == 0) {
            /* LEVER | <unit> | <x>,<y> | on|off; malformed = exit 2.
             * Last row per fence wins; well-formed LEVER at an unbound
             * tile (no RULE | lever row) is ignored by design. */
            int lx, ly;
            if (nf != 4 || !parse_pair(fields[2], &lx, &ly) ||
                (strcmp(fields[3], "on") != 0 && strcmp(fields[3], "off") != 0)) {
                fprintf(stderr, "%s:%ld: bad LEVER row\n", ledger_path, lineno);
                return 2;
            }
            for (size_t i = 0; i < nlevers; i++)
                if (levers[i].x == lx && levers[i].y == ly)
                    for (size_t j = 0; j < nfences; j++)
                        if (strcmp(fences[j].id, levers[i].fence) == 0)
                            fences[j].on = (strcmp(fields[3], "on") == 0);
        }
        /* SEAT and PASS rows carry no position/turn state needed here. */
    }
    fclose(f);

    /* Fence replay apply (spec 3.5c): tiles of fences replayed off become
     * ordinary floor. No fence rows / all on = untouched, byte-identical. */
    for (size_t i = 0; i < nfences; i++)
        if (!fences[i].on)
            for (size_t t = 0; t < fences[i].n; t++) {
                size_t idx = (size_t)fences[i].xy[2 * t + 1] * (size_t)w +
                             (size_t)fences[i].xy[2 * t];
                wallslot[idx] = 0;
                exists[idx] = floorv[idx];
                if (grid[idx] == 'W') grid[idx] = '.';
            }

    /* --- checks, in the specified order; first failure wins --- */
    int mi = unit_find(units, nunits, unit_name);
    if (mi < 0)
        return refuse("NOUNIT");
    Unit *me = &units[mi];
    /* A unit seen only in a MOVE row has no seat/sheet: it cannot be the
     * current seat's unit, so NOTURN below is the honest first failure. */
    if (!have_turn || !me->has_spawn || strcmp(me->seat, current_seat) != 0)
        return refuse("NOTURN");

    if (act_limit > 0 && acts_used >= act_limit)
        return refuse("TURNFULL");
    if (unit_limit > 0 && my_moves >= unit_limit)
        return refuse("MOVED");

    int move_points = 0, have_rule = 0;
    for (size_t i = 0; i < nlim; i++)
        if (strcmp(lims[i].unit, me->name) == 0) {
            move_points = lims[i].range_lim;
            have_rule = 1;
            break;
        }
    for (size_t i = 0; !have_rule && i < nrules; i++)
        if (strcmp(rules[i].sheet, me->name) == 0) {
            move_points = rules[i].move_points;
            have_rule = 1;
            break;
        }
    for (size_t i = 0; !have_rule && i < nrules; i++)
        if (strcmp(rules[i].sheet, me->sheet) == 0) {
            move_points = rules[i].move_points;
            have_rule = 1;
            break;
        }
    if (!have_rule)
        return refuse("NORULE");

    if (tx < 0 || tx >= w || ty < 0 || ty >= h)
        return refuse("BOUNDS");

    if (grid[(size_t)ty * (size_t)w + (size_t)tx] == 'W')
        return refuse("WALL");

    if (wallslot[(size_t)ty * (size_t)w + (size_t)tx])
        return refuse("WALLSLOT");

    if (!exists[(size_t)ty * (size_t)w + (size_t)tx])
        return refuse("VOID");

    for (size_t i = 0; i < nunits; i++)
        if (units[i].x == tx && units[i].y == ty)
            return refuse("OCCUPIED");

    /* BFS, 4-neighbour, over non-W unoccupied cells. The mover's own
     * start cell is allowed (it is occupied by the mover). */
    size_t ncells = (size_t)w * (size_t)h;
    int *dist = xrealloc(NULL, ncells * sizeof *dist, "bfs");
    int *parent = xrealloc(NULL, ncells * sizeof *parent, "bfs");
    int *queue = xrealloc(NULL, ncells * sizeof *queue, "bfs");
    for (size_t i = 0; i < ncells; i++) {
        dist[i] = -1;
        parent[i] = -1;
    }
    /* A derived start outside the board cannot step anywhere; the target
     * checks above have passed, so this surfaces as BLOCKED, not a crash. */
    int start_ok = (me->x >= 0 && me->x < w && me->y >= 0 && me->y < h);
    int target_idx = ty * w + tx;
    if (start_ok) {
        static const int dx[4] = {1, -1, 0, 0};
        static const int dy[4] = {0, 0, 1, -1};
        size_t qh = 0, qt = 0;
        int sidx = me->y * w + me->x;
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
                for (size_t i = 0; i < nunits; i++)
                    if (units[i].x == nx && units[i].y == ny) {
                        occupied = 1;
                        break;
                    }
                if (occupied)
                    continue;
                dist[nidx] = dist[cur] + 1;
                parent[nidx] = cur;
                queue[qt++] = nidx;
            }
        }
    }
    if (!start_ok || dist[target_idx] < 0)
        return refuse("BLOCKED");

    int cost = dist[target_idx];
    if (cost > move_points)
        return refuse("BUDGET");

    /* Reconstruct path start..target via parents, then print reversed. */
    int *rev = xrealloc(NULL, (size_t)(cost + 1) * sizeof *rev, "path");
    int nrev = 0;
    for (int cur = target_idx; cur != -1; cur = parent[cur])
        rev[nrev++] = cur;
    /* nrev should equal cost+1 (start has parent -1). */
    printf("OK | %s | cost=%d | path=", unit_name, cost);
    for (int i = nrev - 1; i >= 0; i--)
        printf("%s%d,%d", (i == nrev - 1) ? "" : ";",
               rev[i] % w, rev[i] / w);
    printf("\n");

    free(rev);
    free(queue);
    free(parent);
    free(dist);
    free(units);
    free(rules);
    free(lims);
    free(grid);
    free(exists);
    free(wallslot);
    free(floorv);
    for (size_t i = 0; i < nfences; i++) free(fences[i].xy);
    free(fences);
    free(levers);
    return 0;
}
