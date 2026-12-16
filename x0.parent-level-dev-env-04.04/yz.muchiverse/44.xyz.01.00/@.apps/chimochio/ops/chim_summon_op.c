/*
 * chim_summon_op -- validate one Chimochio chest / summon / lever action.
 *
 * Usage:
 *   chim_summon_op <mapdir> <rules.pdl> <ledger.pdl> chest  <unit> <x> <y>
 *   chim_summon_op <mapdir> <rules.pdl> <ledger.pdl> summon <unit> <summonname> <x> <y>
 *   chim_summon_op <mapdir> <rules.pdl> <ledger.pdl> lever  <unit> <x> <y>
 *
 * Validate-only (build30 spec 3.1-3.3, summons_chest_lever.md): prints
 * "OK | ..." exit 0, or first-failure "REFUSE | <CODE>" exit 3, or
 * usage / file / malformed-row errors to stderr exit 2. Appends NOTHING;
 * chim_play_op appends the ledger row(s) after OK (spec 3.4, not built here).
 *
 * Board parse copied from chim_move_op.c: cells.txt width=/height= header,
 * cells.txt "<floor>,<wall>" tokens (exists = floor!=0 && wall==0,
 * wallslot = wall!=0), map.txt glyph rows ('W' = wall). Board w/h come
 * from the cells header of THIS mapdir.
 *
 * Rules rows parsed (other RULE kinds ignored, sibling precedent;
 * malformed rows of these kinds = exit 2):
 *   RULE | chest    | <x>,<y> | prize=<p>
 *   RULE | summon   | <name>  | sheet=<s> | char=<n> | kind=<ground|fly> |
 *        home=<x>,<y>
 *   RULE | summon_duration | <n>   v1 choice: only 0 is accepted; any
 *        nonzero duration row is malformed in v1 (exit 2) -- timed
 *        summons are phase-2 (spec 2.1 D1) and must not be half-built.
 *   RULE | fence    | <id>    | tiles=<x>,<y>;<x>,<y>;...   (tiles are
 *        validated here; this op does NOT clear fence tiles -- see below)
 *   RULE | lever    | <x>,<y> | fence=<id>
 *   A lever row whose fence=<id> has no matching fence row is malformed
 *   (exit 2): lever->fence binding must resolve (data integrity).
 *
 * Ledger rows replayed in file order (pipe-separated, fields trimmed):
 *   SEAT    | P<n> | <quadrant> | <kind> | <name>          (ignored)
 *   SPAWN   | <unit> | P<n> | <sheet> | <charIndex> | <x> | <y>
 *   TURN    | <n> | P<n> [| <t_ms>]        current seat/turn = last TURN
 *   MOVE    | <unit> | <x0>,<y0> | <x1>,<y1> | cost | <n> | path | <...>
 *   CAPTURE | <unit> | takes | <unit> | <x>,<y>
 *           dead = CAPTURE target (field index 3), skill_op precedent
 *   CHEST   | <unit> | <x>,<y> | prize | <prize> | seat | <P>
 *   SUMMON  | <unit> | <name> | as | <summon_id> | at | <x>,<y> | turn | <n>
 *   LEVER   | <unit> | <x>,<y> | on|off
 * Derivation: position = last MOVE else SPAWN; dead per CAPTURE;
 * current seat = last TURN; chest spent = a CHEST row at that tile;
 * occupied set = derived positions of all spawned units (incl. dead
 * ones and the actor itself -- chim_move_op OCCUPIED precedent);
 * summoned-unit seats are derived from their SPAWN rows.
 *
 * Summon right (v1, spec 3.3 + build31 clarification): the actor's seat
 * has a CHEST row with prize=summon (row seat field), AND no SUMMON row
 * exists whose summoning unit's seat (derived from its SPAWN) equals
 * that seat. The right is therefore spent PER SEAT by the first SUMMON
 * of that seat, not per chest row and not per summon name.
 *
 * Fence tiles in THIS op are treated purely by their board tokens
 * (a wallslot fence tile landing => WALLSLOT) regardless of LEVER
 * state. Spec S6 expects WALLSLOT with the fence up; landing on a
 * fence tile by summon with the fence off is out of v1 scope (the
 * fence-off effect on movement belongs to chim_move_op, spec 3.5).
 * This op only DERIVES the lever toggle: count prior LEVER rows whose
 * tile binds (via RULE lever) to the same fence; even count =>
 * currently on => new state off, odd count => new state on.
 *
 * NOZONE quadrant: 4-quadrant split from THIS board's w/h as in
 * chim_play_op seat_of geometry: x<w/2,y<h/2=P1; x>=w/2,y<h/2=P2;
 * x<w/2,y>=h/2=P3; x>=w/2,y>=h/2=P4 (spec 3.3 enumeration; this op has
 * no players-count argument, so the 2-player half-board branch of
 * seat_of is not applied).
 *
 * Checks, in order (first failure wins), common prefix per verb:
 *   NOUNIT (no SPAWN for unit) -> DEAD -> NOTURN (incl. no TURN row)
 *   chest:  NOCHEST -> NORANGE (Manhattan > 1; on-tile = 0) -> USED
 *   summon: NOSUMMONRIGHT -> NORULE -> USED (name) -> BOUNDS -> WALL ->
 *           WALLSLOT -> VOID (kind=ground only; kind=fly skips VOID but
 *           WALL/WALLSLOT still refuse) -> NOZONE -> OCCUPIED
 *   lever:  NOLEVER -> NORANGE
 *
 * Success lines (exact, spec 3.3):
 *   OK | <unit> opens chest <x>,<y> | prize=<prize> | seat=<P>
 *   OK | <unit> summons <name> as <name> at <x>,<y> | sheet=<s> | seat=<P>
 *   OK | <unit> flips lever <x>,<y> | fence=<id> | state=<on|off>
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
    int x, y;              /* derived current position */
    int has_spawn;
    int has_move;
    int dead;
} Unit;

typedef struct {
    int x, y;
    char prize[NAME_CAP];
} ChestRule;

typedef struct {
    char name[NAME_CAP];
    char sheet[NAME_CAP];
    int ch;
    int is_fly;            /* 0 = ground, 1 = fly */
    int home_x, home_y;
} SummonRule;

typedef struct {
    char id[NAME_CAP];
} FenceRule;

typedef struct {
    int x, y;
    char fence[NAME_CAP];
} LeverRule;

typedef struct {
    char unit[NAME_CAP];
    int x, y;
    char prize[NAME_CAP];
    char seat[NAME_CAP];
} ChestRow;

typedef struct {
    char unit[NAME_CAP];
    char name[NAME_CAP];
    char id[NAME_CAP];
    int x, y;
} SummonRow;

typedef struct {
    char unit[NAME_CAP];
    int x, y;
    int is_on;             /* 1 = on, 0 = off */
} LeverRow;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_summon_op: %s: %s\n", path, msg);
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
        fprintf(stderr, "chim_summon_op: path too long: %s/%s\n", dir, name);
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

/* Value token after "<key>=": non-empty, fits, no blanks, no '='. */
static int parse_kv_token(const char *field, const char *key,
                          char *out, size_t cap)
{
    size_t klen = strlen(key);
    if (strncmp(field, key, klen) != 0)
        return 0;
    const char *v = field + klen;
    if (!*v || strlen(v) >= cap)
        return 0;
    for (const char *p = v; *p; p++)
        if (isspace((unsigned char)*p) || *p == '=')
            return 0;
    snprintf(out, cap, "%s", v);
    return 1;
}

/* Parse "<key><n>" (the char=<n> RULE form). */
static int parse_kv_int(const char *field, const char *key, int *out)
{
    size_t klen = strlen(key);
    if (strncmp(field, key, klen) != 0)
        return 0;
    return parse_int(field + klen, out);
}

/* Validate a fence tiles= list: "<x>,<y>" items joined by ';', each
 * item non-empty and a well-formed pair. Returns 1 on success. */
static int valid_tiles_list(const char *value)
{
    char buf[LINE_CAP];
    if (!*value || strlen(value) >= sizeof buf)
        return 0;
    snprintf(buf, sizeof buf, "%s", value);
    char *seg = buf;
    for (;;) {
        char *semi = strchr(seg, ';');
        if (semi)
            *semi = '\0';
        int x, y;
        char *t = trim(seg);
        if (!parse_pair(t, &x, &y))
            return 0;
        if (!semi)
            break;
        seg = semi + 1;
    }
    return 1;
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

static const ChestRule *chest_rule_find(const ChestRule *arr, size_t n,
                                        int x, int y)
{
    for (size_t i = 0; i < n; i++)
        if (arr[i].x == x && arr[i].y == y)
            return &arr[i];
    return NULL;
}

static const SummonRule *summon_rule_find(const SummonRule *arr, size_t n,
                                          const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].name, name) == 0)
            return &arr[i];
    return NULL;
}

static const LeverRule *lever_rule_find(const LeverRule *arr, size_t n,
                                        int x, int y)
{
    for (size_t i = 0; i < n; i++)
        if (arr[i].x == x && arr[i].y == y)
            return &arr[i];
    return NULL;
}

static int fence_find(const FenceRule *arr, size_t n, const char *id)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].id, id) == 0)
            return 1;
    return 0;
}

static int refuse(const char *code)
{
    printf("REFUSE | %s\n", code);
    return 3;
}

static int manhattan_gt1(int x0, int y0, int x1, int y1)
{
    long dx = (long)x0 - (long)x1;
    long dy = (long)y0 - (long)y1;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    return dx + dy > 1;
}

/* 4-quadrant seat of a tile, split at w/2, h/2 (seat_of geometry). */
static const char *zone_seat(int x, int y, int w, int h)
{
    int east = x >= w / 2;
    int south = y >= h / 2;
    if (!east && !south) return "P1";
    if (east && !south) return "P2";
    if (!east && south) return "P3";
    return "P4";
}

enum Verb { VERB_CHEST, VERB_SUMMON, VERB_LEVER };

int main(int argc, char **argv)
{
    if (argc < 5) {
        fprintf(stderr,
                "usage: chim_summon_op <mapdir> <rules.pdl> <ledger.pdl> "
                "chest <unit> <x> <y>\n"
                "       chim_summon_op <mapdir> <rules.pdl> <ledger.pdl> "
                "summon <unit> <summonname> <x> <y>\n"
                "       chim_summon_op <mapdir> <rules.pdl> <ledger.pdl> "
                "lever <unit> <x> <y>\n");
        return 2;
    }
    const char *mapdir = argv[1];
    const char *rules_path = argv[2];
    const char *ledger_path = argv[3];
    const char *verb = argv[4];
    const char *unit_name = NULL;
    const char *summon_name = NULL;
    int tx, ty;
    enum Verb v;
    if (strcmp(verb, "chest") == 0 || strcmp(verb, "lever") == 0) {
        v = (strcmp(verb, "chest") == 0) ? VERB_CHEST : VERB_LEVER;
        if (argc != 8) {
            fprintf(stderr,
                    "usage: chim_summon_op <mapdir> <rules.pdl> <ledger.pdl> "
                    "%s <unit> <x> <y>\n", verb);
            return 2;
        }
        unit_name = argv[5];
        if (!parse_int(argv[6], &tx) || !parse_int(argv[7], &ty)) {
            fprintf(stderr, "chim_summon_op: bad target coordinates: %s %s\n",
                    argv[6], argv[7]);
            return 2;
        }
    } else if (strcmp(verb, "summon") == 0) {
        v = VERB_SUMMON;
        if (argc != 9) {
            fprintf(stderr,
                    "usage: chim_summon_op <mapdir> <rules.pdl> <ledger.pdl> "
                    "summon <unit> <summonname> <x> <y>\n");
            return 2;
        }
        unit_name = argv[5];
        summon_name = argv[6];
        if (!parse_int(argv[7], &tx) || !parse_int(argv[8], &ty)) {
            fprintf(stderr, "chim_summon_op: bad target coordinates: %s %s\n",
                    argv[7], argv[8]);
            return 2;
        }
    } else {
        fprintf(stderr, "chim_summon_op: unknown verb '%s'\n", verb);
        return 2;
    }

    char path[LINE_CAP];
    char line[LINE_CAP];

    /* --- board: cells.txt width=/height= + tokens, map.txt (move_op) --- */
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
     * Slot 0 = no floor tile (painted void). Copied from chim_move_op.c. */
    unsigned char *exists = xrealloc(NULL, (size_t)w * (size_t)h, "cells.txt"); /* 1 = enterable floor (floor>0 && wall==0) */
    unsigned char *wallslot = xrealloc(NULL, (size_t)w * (size_t)h, "cells.txt"); /* 1 = wall slot > 0 */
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
            fprintf(stderr, "chim_summon_op: %s: row %ld has length %zu, want %d\n",
                    path, rows + 1, len, w);
            return 2;
        }
        if (rows >= h) {
            fprintf(stderr, "chim_summon_op: %s: more than %d rows\n", path, h);
            return 2;
        }
        memcpy(grid + (size_t)rows * (size_t)w, line, (size_t)w);
        rows++;
    }
    fclose(f);
    if (rows != h) {
        fprintf(stderr, "chim_summon_op: %s: %ld rows, want %d\n", path, rows, h);
        return 2;
    }

    /* --- rules.pdl: chest / summon / summon_duration / fence / lever --- */
    ChestRule *chests = NULL;
    size_t nchests = 0, chestcap = 0;
    SummonRule *summons = NULL;
    size_t nsummons = 0, summoncap = 0;
    FenceRule *fences = NULL;
    size_t nfences = 0, fencecap = 0;
    LeverRule *levers = NULL;
    size_t nlevers = 0, levercap = 0;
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
        if (strcmp(fields[1], "chest") == 0) {
            ChestRule cr;
            memset(&cr, 0, sizeof cr);
            if (nf != 4 || !parse_pair(fields[2], &cr.x, &cr.y) ||
                !parse_kv_token(fields[3], "prize=", cr.prize,
                                sizeof cr.prize)) {
                fprintf(stderr, "%s:%ld: bad chest RULE row\n",
                        rules_path, lineno);
                return 2;
            }
            if (nchests == chestcap) {
                chestcap = chestcap ? chestcap * 2 : 16;
                chests = xrealloc(chests, chestcap * sizeof *chests,
                                  rules_path);
            }
            chests[nchests++] = cr;
        } else if (strcmp(fields[1], "summon") == 0) {
            SummonRule sr;
            memset(&sr, 0, sizeof sr);
            if (nf != 7 || !*fields[2] ||
                !parse_kv_token(fields[3], "sheet=", sr.sheet,
                                sizeof sr.sheet) ||
                !parse_kv_int(fields[4], "char=", &sr.ch) || sr.ch < 0 ||
                (strcmp(fields[5], "kind=ground") != 0 &&
                 strcmp(fields[5], "kind=fly") != 0) ||
                strncmp(fields[6], "home=", 5) != 0 ||
                !parse_pair(fields[6] + 5, &sr.home_x, &sr.home_y)) {
                fprintf(stderr, "%s:%ld: bad summon RULE row\n",
                        rules_path, lineno);
                return 2;
            }
            snprintf(sr.name, sizeof sr.name, "%s", fields[2]);
            sr.is_fly = (strcmp(fields[5], "kind=fly") == 0);
            if (nsummons == summoncap) {
                summoncap = summoncap ? summoncap * 2 : 16;
                summons = xrealloc(summons, summoncap * sizeof *summons,
                                   rules_path);
            }
            summons[nsummons++] = sr;
        } else if (strcmp(fields[1], "summon_duration") == 0) {
            int dur;
            /* v1 choice (documented in header): only 0 is accepted;
             * a nonzero row is malformed in v1, hence exit 2. */
            if (nf != 3 || !parse_int(fields[2], &dur) || dur != 0) {
                fprintf(stderr, "%s:%ld: bad summon_duration value '%s' "
                        "(v1 accepts only 0)\n",
                        rules_path, lineno, nf >= 3 ? fields[2] : "");
                return 2;
            }
        } else if (strcmp(fields[1], "fence") == 0) {
            FenceRule fr;
            memset(&fr, 0, sizeof fr);
            if (nf != 4 || !*fields[2] ||
                strncmp(fields[3], "tiles=", 6) != 0 ||
                !valid_tiles_list(fields[3] + 6)) {
                fprintf(stderr, "%s:%ld: bad fence RULE row\n",
                        rules_path, lineno);
                return 2;
            }
            snprintf(fr.id, sizeof fr.id, "%s", fields[2]);
            if (nfences == fencecap) {
                fencecap = fencecap ? fencecap * 2 : 16;
                fences = xrealloc(fences, fencecap * sizeof *fences,
                                  rules_path);
            }
            fences[nfences++] = fr;
        } else if (strcmp(fields[1], "lever") == 0) {
            LeverRule lr;
            memset(&lr, 0, sizeof lr);
            if (nf != 4 || !parse_pair(fields[2], &lr.x, &lr.y) ||
                !parse_kv_token(fields[3], "fence=", lr.fence,
                                sizeof lr.fence)) {
                fprintf(stderr, "%s:%ld: bad lever RULE row\n",
                        rules_path, lineno);
                return 2;
            }
            if (nlevers == levercap) {
                levercap = levercap ? levercap * 2 : 16;
                levers = xrealloc(levers, levercap * sizeof *levers,
                                  rules_path);
            }
            levers[nlevers++] = lr;
        }
        /* other RULE kinds (move_points, skill, ...) are ignored here */
    }
    fclose(f);
    /* Every lever must bind to a declared fence (see header). */
    for (size_t i = 0; i < nlevers; i++)
        if (!fence_find(fences, nfences, levers[i].fence)) {
            fprintf(stderr, "%s: lever at %d,%d references unknown fence '%s'\n",
                    rules_path, levers[i].x, levers[i].y, levers[i].fence);
            return 2;
        }

    /* --- ledger.pdl: replay in file order (see header derivation) --- */
    Unit *units = NULL;
    size_t nunits = 0, unitcap = 0;
    ChestRow *chestrows = NULL;
    size_t nchestrows = 0, chestrowcap = 0;
    SummonRow *summonrows = NULL;
    size_t nsummonrows = 0, summonrowcap = 0;
    LeverRow *leverrows = NULL;
    size_t nleverrows = 0, leverrowcap = 0;
    char current_seat[NAME_CAP] = "";
    int have_turn = 0;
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
            u->has_spawn = 1;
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
        } else if (strcmp(fields[0], "REVIVE") == 0) {
            /* REVIVE | <target> | by | <unit>: un-dead the target (CAPTURE
             * after REVIVE makes it dead again, file order). */
            if (nf != 4 || strcmp(fields[2], "by") != 0 ||
                !*fields[1] || !*fields[3]) {
                fprintf(stderr, "%s:%ld: bad REVIVE row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].dead = 0;
        } else if (strcmp(fields[0], "TURN") == 0) {
            int turn_no;
            if (nf < 3 || !parse_int(fields[1], &turn_no)) {
                fprintf(stderr, "%s:%ld: bad TURN row\n",
                        ledger_path, lineno);
                return 2;
            }
            (void)turn_no;
            snprintf(current_seat, sizeof current_seat, "%s", fields[2]);
            have_turn = 1;
        } else if (strcmp(fields[0], "CHEST") == 0) {
            ChestRow cr;
            memset(&cr, 0, sizeof cr);
            if (nf != 7 || !*fields[1] ||
                !parse_pair(fields[2], &cr.x, &cr.y) ||
                strcmp(fields[3], "prize") != 0 || !*fields[4] ||
                strcmp(fields[5], "seat") != 0 || !*fields[6]) {
                fprintf(stderr, "%s:%ld: bad CHEST row\n",
                        ledger_path, lineno);
                return 2;
            }
            snprintf(cr.unit, sizeof cr.unit, "%s", fields[1]);
            snprintf(cr.prize, sizeof cr.prize, "%s", fields[4]);
            snprintf(cr.seat, sizeof cr.seat, "%s", fields[6]);
            if (nchestrows == chestrowcap) {
                chestrowcap = chestrowcap ? chestrowcap * 2 : 16;
                chestrows = xrealloc(chestrows,
                                     chestrowcap * sizeof *chestrows,
                                     ledger_path);
            }
            chestrows[nchestrows++] = cr;
        } else if (strcmp(fields[0], "SUMMON") == 0) {
            SummonRow sr;
            int turn_no;
            memset(&sr, 0, sizeof sr);
            if (nf != 9 || !*fields[1] || !*fields[2] ||
                strcmp(fields[3], "as") != 0 || !*fields[4] ||
                strcmp(fields[5], "at") != 0 ||
                !parse_pair(fields[6], &sr.x, &sr.y) ||
                strcmp(fields[7], "turn") != 0 ||
                !parse_int(fields[8], &turn_no)) {
                fprintf(stderr, "%s:%ld: bad SUMMON row\n",
                        ledger_path, lineno);
                return 2;
            }
            (void)turn_no;
            snprintf(sr.unit, sizeof sr.unit, "%s", fields[1]);
            snprintf(sr.name, sizeof sr.name, "%s", fields[2]);
            snprintf(sr.id, sizeof sr.id, "%s", fields[4]);
            if (nsummonrows == summonrowcap) {
                summonrowcap = summonrowcap ? summonrowcap * 2 : 16;
                summonrows = xrealloc(summonrows,
                                      summonrowcap * sizeof *summonrows,
                                      ledger_path);
            }
            summonrows[nsummonrows++] = sr;
        } else if (strcmp(fields[0], "LEVER") == 0) {
            LeverRow lr;
            memset(&lr, 0, sizeof lr);
            if (nf != 4 || !*fields[1] ||
                !parse_pair(fields[2], &lr.x, &lr.y) ||
                (strcmp(fields[3], "on") != 0 &&
                 strcmp(fields[3], "off") != 0)) {
                fprintf(stderr, "%s:%ld: bad LEVER row\n",
                        ledger_path, lineno);
                return 2;
            }
            snprintf(lr.unit, sizeof lr.unit, "%s", fields[1]);
            lr.is_on = (strcmp(fields[3], "on") == 0);
            if (nleverrows == leverrowcap) {
                leverrowcap = leverrowcap ? leverrowcap * 2 : 16;
                leverrows = xrealloc(leverrows,
                                     leverrowcap * sizeof *leverrows,
                                     ledger_path);
            }
            leverrows[nleverrows++] = lr;
        }
        /* SEAT and PASS rows carry no state needed here. */
    }
    fclose(f);

    /* --- common prefix: NOUNIT -> DEAD -> NOTURN --- */
    int mi = unit_find(units, nunits, unit_name);
    if (mi < 0 || !units[mi].has_spawn)
        return refuse("NOUNIT");
    Unit *me = &units[mi];

    if (me->dead)
        return refuse("DEAD");

    if (!have_turn || strcmp(me->seat, current_seat) != 0)
        return refuse("NOTURN");

    if (v == VERB_CHEST) {
        const ChestRule *cr = chest_rule_find(chests, nchests, tx, ty);
        if (!cr)
            return refuse("NOCHEST");
        if (manhattan_gt1(me->x, me->y, tx, ty))
            return refuse("NORANGE");
        for (size_t i = 0; i < nchestrows; i++)
            if (chestrows[i].x == tx && chestrows[i].y == ty)
                return refuse("USED");
        printf("OK | %s opens chest %d,%d | prize=%s | seat=%s\n",
               unit_name, tx, ty, cr->prize, me->seat);
        return 0;
    }

    if (v == VERB_SUMMON) {
        /* Summon right: an unspent prize=summon CHEST for this seat.
         * Spent = any SUMMON row whose summoning unit's derived seat
         * (from its SPAWN) is this seat (per-seat spend, see header). */
        int have_right = 0;
        for (size_t i = 0; i < nchestrows; i++)
            if (strcmp(chestrows[i].prize, "summon") == 0 &&
                strcmp(chestrows[i].seat, me->seat) == 0) {
                have_right = 1;
                break;
            }
        if (have_right)
            for (size_t i = 0; i < nsummonrows; i++) {
                int si = unit_find(units, nunits, summonrows[i].unit);
                if (si >= 0 && units[si].has_spawn &&
                    strcmp(units[si].seat, me->seat) == 0) {
                    have_right = 0;
                    break;
                }
            }
        if (!have_right)
            return refuse("NOSUMMONRIGHT");

        const SummonRule *sr = summon_rule_find(summons, nsummons,
                                                summon_name);
        if (!sr)
            return refuse("NORULE");

        for (size_t i = 0; i < nsummonrows; i++)
            if (strcmp(summonrows[i].name, summon_name) == 0)
                return refuse("USED");

        if (tx < 0 || tx >= w || ty < 0 || ty >= h)
            return refuse("BOUNDS");

        if (grid[(size_t)ty * (size_t)w + (size_t)tx] == 'W')
            return refuse("WALL");

        /* Fence tiles land here by their board tokens regardless of
         * LEVER state (see header: fence-off landing is out of v1). */
        if (wallslot[(size_t)ty * (size_t)w + (size_t)tx])
            return refuse("WALLSLOT");

        /* kind=fly skips VOID; kind=ground may not land on void. */
        if (!sr->is_fly && !exists[(size_t)ty * (size_t)w + (size_t)tx])
            return refuse("VOID");

        if (strcmp(zone_seat(tx, ty, w, h), me->seat) != 0)
            return refuse("NOZONE");

        for (size_t i = 0; i < nunits; i++)
            if (units[i].has_spawn && units[i].x == tx && units[i].y == ty)
                return refuse("OCCUPIED");

        /* summon_id = catalogue slug = the summon name itself (spec 3.3). */
        printf("OK | %s summons %s as %s at %d,%d | sheet=%s | seat=%s\n",
               unit_name, summon_name, summon_name, tx, ty,
               sr->sheet, me->seat);
        return 0;
    }

    /* VERB_LEVER */
    {
        const LeverRule *lr = lever_rule_find(levers, nlevers, tx, ty);
        if (!lr)
            return refuse("NOLEVER");
        if (manhattan_gt1(me->x, me->y, tx, ty))
            return refuse("NORANGE");
        /* Count prior LEVER rows bound to this fence (via their tile's
         * lever rule); even => currently on => new state off. */
        long prior = 0;
        for (size_t i = 0; i < nleverrows; i++) {
            const LeverRule *plr = lever_rule_find(levers, nlevers,
                                                   leverrows[i].x,
                                                   leverrows[i].y);
            if (plr && strcmp(plr->fence, lr->fence) == 0)
                prior++;
        }
        printf("OK | %s flips lever %d,%d | fence=%s | state=%s\n",
               unit_name, tx, ty, lr->fence,
               (prior % 2 == 0) ? "off" : "on");
        return 0;
    }
}
