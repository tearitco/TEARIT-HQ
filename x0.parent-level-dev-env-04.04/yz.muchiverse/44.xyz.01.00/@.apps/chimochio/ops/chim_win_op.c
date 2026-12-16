/*
 * chim_win_op -- derive the Chimochio winner from the ledger.
 *
 * Usage: chim_win_op <ledger.pdl>
 *
 * Win order (design draft sections 5,6): last seat standing.
 * This op only derives and prints; it appends nothing. The caller
 * appends the RESULT row. GAME CONVENTION inherited from
 * chim_capture_op: units named as a CAPTURE target are removed by
 * derivation (chess-like), never by deleting their SPAWN row.
 *
 * Parsing approach copied from chim_capture_op.c (trim /
 * split_fields on '|' / parse_int / parse_pair / exit-2 errors).
 *
 * Ledger rows (pipe-separated, fields trimmed):
 *   SEAT    | P<n> | <quadrant> | <kind> | <name>
 *   SPAWN   | <unit> | P<n> | <sheet> | <charIndex> | <x> | <y>
 *   TURN    | <n> | P<n>
 *   MOVE    | <unit> | <x0>,<y0> | <x1>,<y1> | cost | <n> | path | <...>
 *   CAPTURE | <unit> | takes | <unit> | <x>,<y>
 *   PASS    | <unit-or-none>
 *   OUT     | P<n> | eliminated|stalemate|resigned
 *   RESULT  | winner | P<n>|draw | turns | <n> | captures | <text>
 * (other rows, e.g. INIT/ELO, are ignored.)
 *
 * Pace patch -- win_kind grammar (2026-12-16, scratch; modes.pdl MODE
 * field 7 is one token, so thresholds ride inside the token):
 *   last_seat_standing   (legacy default, behaviour above, unchanged)
 *   pts_<n>              first seat to reach >= n derived pts wins
 *   captures_<n>         first seat to reach >= n capture credits wins
 *   anything else        UNKNOWN: falls back to last_seat_standing,
 *                        one stderr note, stdout as legacy. This covers
 *                        objective_hold (a modes.pdl value win_op has
 *                        never implemented) and malformed pts_/captures_
 *                        tokens (pts_0, pts_x, ...; n must be a strict
 *                        positive int). No/invalid token => default.
 * Token source, first hit wins: optional argv[2] win_kind > env
 * CHIM_WIN_KIND (empty = unset) > ledger "WIN_KIND | <token>" row >
 * ledger CLOCK row optional 5th field ("CLOCK | <mode> | <bank> |
 * <inc> | <win_kind>"; 4-field CLOCK rows are the legacy form) >
 * ledger MODE row field 7 > last_seat_standing. A duplicate WIN_KIND
 * row is a bad-row exit 2. With a RESULT row under pts_/captures_, the
 * winner is OK iff it names the first crossing seat (or draw when no
 * seat crossed and 0 seats are alive); otherwise RESULT-MISMATCH.
 * With no RESULT row under pts_/captures_: crossing seat => WINNER,
 * else 0 alive => WINNER draw, else ONGOING (1 alive does NOT end a
 * threshold game early). WINNER/RESULT-OK line shapes are unchanged.
 * pts derivation (pts_ only; minimal copy of chim_trade_op holdings):
 * INCOME total field added to its seat; TRADE pts legs move qty
 * (give leg from->to, want leg to->from, unit/item legs move 0 pts);
 * TRADE fee field subtracted from the <from> seat. Leg/INCOME syntax
 * is validated exactly as trade_op (bad row = exit 2) but ONLY in
 * pts_ mode -- other modes ignore INCOME/TRADE rows as before.
 * Crossing is checked in file order after each pts-affecting step
 * (leg order give, want, fee) and the first crossing seat is frozen.
 * Pts are tracked for SEAT-row seats only (events for a non-SEAT seat
 * are validated then ignored for the win). captures_ crossing uses
 * sequential replay: attacker seat = its SPAWN seat seen so far in
 * the file (the printed captures totals keep the legacy whole-ledger
 * last-SPAWN derivation; the two agree unless a unit is re-SPAWNed
 * to another seat after its captures -- documented edge).
 *
 * Derivation (replay, after the whole ledger is read):
 *   dead units      = units named as CAPTURE target in any CAPTURE row
 *   a seat is alive = it has >=1 SPAWN unit (last SPAWN row for a unit
 *                     name wins, as in chim_capture_op) that is not
 *                     dead, AND it has no OUT row
 *   captures/seat   = CAPTURE rows whose attacker unit's SPAWN seat
 *                     is that seat (unknown attackers count nowhere)
 * Seats are considered in SEAT-row order (a duplicate SEAT row for
 * the same seat is malformed).
 *
 * Output (stdout), exit 0 unless noted:
 *   RESULT row present, exactly 1 alive and RESULT winner == it:
 *     RESULT-OK | winner | P<n> | captures | P1=<a>,P2=<b>,...
 *   RESULT row present, 0 alive and RESULT winner == draw:
 *     RESULT-OK | winner | draw | captures | ...
 *   RESULT row present, anything else (incl. a winner naming a
 *   non-SEAT seat):  REFUSE | RESULT-MISMATCH   (exit 3)
 *   No RESULT row, exactly 1 alive:
 *     WINNER | P<n> | captures | ...
 *   No RESULT row, 0 alive:
 *     WINNER | draw | captures | ...
 *   No RESULT row, >1 alive:
 *     ONGOING | alive=P1,P2 | captures | ...
 * The captures list covers every SEAT seat, in file order.
 * Usage / file / malformed-row errors: message to stderr, exit 2.
 */
#define _POSIX_C_SOURCE 200809L /* pace patch: strtok_r in TRADE legs */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>

#define LINE_CAP 8192
#define NAME_CAP 64
#define MAX_FIELDS 16

typedef struct {
    char name[NAME_CAP];   /* seat, e.g. "P1" */
    int out;               /* has an OUT row */
    int alive;
    long captures;
    /* pace patch: pts_ / captures_ threshold derivation */
    long long pts;
    long seq_captures;     /* captures credited in file order (2nd pass) */
} Seat;

typedef struct {
    char name[NAME_CAP];   /* unit id */
    char seat[NAME_CAP];   /* seat from its (last) SPAWN row */
    int has_spawn;
} Unit;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_win_op: %s: %s\n", path, msg);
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

/* "P<n>": 'P' followed by one or more digits, nothing else. */
static int is_seat_name(const char *s)
{
    if (!s || s[0] != 'P' || !s[1])
        return 0;
    for (size_t i = 1; s[i]; i++)
        if (!isdigit((unsigned char)s[i]))
            return 0;
    return 1;
}

static int nonempty_name(const char *s)
{
    return s && *s && strlen(s) < NAME_CAP;
}

static int str_in_list(char (*list)[NAME_CAP], size_t n, const char *s)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(list[i], s) == 0)
            return 1;
    return 0;
}

static void str_list_remove(char (*list)[NAME_CAP], size_t *n, const char *s)
{
    size_t w = 0;
    for (size_t i = 0; i < *n; i++) {
        if (strcmp(list[i], s) == 0)
            continue;
        if (w != i)
            memcpy(list[w], list[i], NAME_CAP);
        w++;
    }
    *n = w;
}

static void str_list_add(char (**list)[NAME_CAP], size_t *n, size_t *cap,
                         const char *s, const char *path)
{
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 16;
        *list = xrealloc(*list, *cap * sizeof **list, path);
    }
    snprintf((*list)[*n], sizeof (*list)[*n], "%s", s);
    (*n)++;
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

static int seat_find(const Seat *arr, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].name, name) == 0)
            return (int)i;
    return -1;
}

static int bad_row(const char *path, long lineno, const char *what)
{
    fprintf(stderr, "%s:%ld: bad %s row\n", path, lineno, what);
    return 2;
}

static void print_captures(const Seat *seats, size_t nseats)
{
    printf("captures | ");
    for (size_t i = 0; i < nseats; i++)
        printf("%s%s=%ld", i ? "," : "", seats[i].name, seats[i].captures);
    printf("\n");
}

/* pace patch: win_kind grammar (see header). Returns 1 recognised. */
enum { WK_LAST = 0, WK_PTS = 1, WK_CAPTURES = 2 };

static int parse_win_kind(const char *tok, int *kind, long long *thr)
{
    *thr = 0;
    if (!tok || !*tok)
        return 0;
    if (strcmp(tok, "last_seat_standing") == 0) {
        *kind = WK_LAST;
        return 1;
    }
    const char *pre = NULL;
    size_t plen = 0;
    if (strncmp(tok, "pts_", 4) == 0) {
        pre = "pts_";
        plen = 4;
        *kind = WK_PTS;
    } else if (strncmp(tok, "captures_", 9) == 0) {
        pre = "captures_";
        plen = 9;
        *kind = WK_CAPTURES;
    } else {
        return 0;
    }
    int n;
    if (!parse_int(tok + plen, &n) || n <= 0)
        return 0;
    (void)pre;
    *thr = n;
    return 1;
}

/* pace patch: minimal chim_trade_op leg validation for pts derivation.
 * "<kind>:<id>:<qty>", kind in {unit,item,pts}, no blanks, exactly two
 * ':', qty a positive int, unit qty exactly 1. Sets *is_pts / *qty. */
static int parse_leg_pts(const char *s, int *is_pts, long long *qty)
{
    *is_pts = 0;
    *qty = 0;
    if (!s || !*s || strlen(s) >= 256)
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
    char kind[32];
    if (klen >= sizeof kind)
        return 0;
    memcpy(kind, s, klen);
    kind[klen] = '\0';
    if (strcmp(kind, "unit") != 0 && strcmp(kind, "item") != 0 &&
        strcmp(kind, "pts") != 0)
        return 0;
    int q;
    if (!parse_int(c2 + 1, &q) || q <= 0)
        return 0;
    if (strcmp(kind, "unit") == 0 && q != 1)
        return 0;
    *is_pts = (strcmp(kind, "pts") == 0);
    *qty = q;
    return 1;
}

/* pace patch: record the first threshold crossing (frozen thereafter). */
static void note_cross(char *cross_seat, int *have_cross,
                       const char *seat, long long value, long long thr)
{
    if (!*have_cross && value >= thr) {
        snprintf(cross_seat, NAME_CAP, "%s", seat);
        *have_cross = 1;
    }
}
/* pace patch end (helpers) */

int main(int argc, char **argv)
{
    /* pace patch: optional argv[2] win_kind (see header precedence). */
    if (argc != 2 && argc != 3) {
        fprintf(stderr, "usage: chim_win_op <ledger.pdl> [win_kind]\n");
        return 2;
    }
    if (argc == 3 && !*argv[2]) {
        fprintf(stderr, "chim_win_op: empty win_kind argument\n");
        return 2;
    }
    const char *ledger_path = argv[1];

    Seat *seats = NULL;
    size_t nseats = 0, seatcap = 0;
    Unit *units = NULL;
    size_t nunits = 0, unitcap = 0;
    char (*dead)[NAME_CAP] = NULL;
    size_t ndead = 0, deadcap = 0;
    char (*attackers)[NAME_CAP] = NULL;
    size_t nattackers = 0, attackercap = 0;
    char (*out_seats)[NAME_CAP] = NULL;
    size_t nout = 0, outcap = 0;
    char result_winner[NAME_CAP] = "";
    int have_result = 0;
    /* pace patch: win_kind token candidates from the ledger */
    char led_win[NAME_CAP] = "", clock_win[NAME_CAP] = "";
    char mode_win[NAME_CAP] = "";
    int have_led_win = 0, have_clock_win = 0, have_mode_win = 0;

    char line[LINE_CAP];
    FILE *f = open_path(ledger_path);
    long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        size_t len = strlen(line);
        if (len == sizeof line - 1 && line[len - 1] != '\n' && !feof(f)) {
            fprintf(stderr, "%s:%ld: line too long\n", ledger_path, lineno);
            fclose(f);
            return 2;
        }
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1 || nf > MAX_FIELDS)
            return bad_row(ledger_path, lineno, "ledger");

        if (strcmp(fields[0], "SEAT") == 0) {
            if (nf < 5 || !is_seat_name(fields[1]) ||
                !*fields[2] || !*fields[3] || !*fields[4] ||
                !nonempty_name(fields[1]))
                return bad_row(ledger_path, lineno, "SEAT");
            if (seat_find(seats, nseats, fields[1]) >= 0)
                return bad_row(ledger_path, lineno, "SEAT (duplicate seat)");
            if (nseats == seatcap) {
                seatcap = seatcap ? seatcap * 2 : 8;
                seats = xrealloc(seats, seatcap * sizeof *seats,
                                 ledger_path);
            }
            memset(&seats[nseats], 0, sizeof seats[nseats]);
            snprintf(seats[nseats].name, sizeof seats[nseats].name,
                     "%s", fields[1]);
            nseats++;
        } else if (strcmp(fields[0], "SPAWN") == 0) {
            int ci, sx, sy;
            if (nf < 7 || !nonempty_name(fields[1]) ||
                !is_seat_name(fields[2]) || !nonempty_name(fields[2]) ||
                !*fields[3] || !parse_int(fields[4], &ci) ||
                !parse_int(fields[5], &sx) || !parse_int(fields[6], &sy)) {
                (void)ci; (void)sx; (void)sy;
                return bad_row(ledger_path, lineno, "SPAWN");
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap,
                                       fields[1]);
            snprintf(units[idx].seat, sizeof units[idx].seat,
                     "%s", fields[2]);
            units[idx].has_spawn = 1;
        } else if (strcmp(fields[0], "TURN") == 0) {
            int n;
            if (nf < 3 || !parse_int(fields[1], &n) ||
                !is_seat_name(fields[2])) {
                (void)n;
                return bad_row(ledger_path, lineno, "TURN");
            }
        } else if (strcmp(fields[0], "MOVE") == 0) {
            int x0, y0, x1, y1;
            if (nf < 4 || !nonempty_name(fields[1]) ||
                !parse_pair(fields[2], &x0, &y0) ||
                !parse_pair(fields[3], &x1, &y1)) {
                (void)x0; (void)y0; (void)x1; (void)y1;
                return bad_row(ledger_path, lineno, "MOVE");
            }
        } else if (strcmp(fields[0], "CAPTURE") == 0) {
            int cx, cy;
            if (nf < 5 || !nonempty_name(fields[1]) ||
                strcmp(fields[2], "takes") != 0 ||
                !nonempty_name(fields[3]) ||
                !parse_pair(fields[4], &cx, &cy)) {
                (void)cx; (void)cy;
                return bad_row(ledger_path, lineno, "CAPTURE");
            }
            str_list_add(&dead, &ndead, &deadcap, fields[3],
                         ledger_path);
            str_list_add(&attackers, &nattackers, &attackercap,
                         fields[1], ledger_path);
        } else if (strcmp(fields[0], "REVIVE") == 0) {
            /* REVIVE | <target> | by | <unit>: un-dead the target (CAPTURE
             * after REVIVE makes it dead again, file order). */
            if (nf != 4 || strcmp(fields[2], "by") != 0 ||
                !nonempty_name(fields[1]) || !nonempty_name(fields[3]))
                return bad_row(ledger_path, lineno, "REVIVE");
            str_list_remove(dead, &ndead, fields[1]);
        } else if (strcmp(fields[0], "PASS") == 0) {
            if (nf < 2 || !*fields[1])
                return bad_row(ledger_path, lineno, "PASS");
        } else if (strcmp(fields[0], "OUT") == 0) {
            if (nf < 3 || !is_seat_name(fields[1]) ||
                (strcmp(fields[2], "eliminated") != 0 &&
                 strcmp(fields[2], "stalemate") != 0 &&
                 strcmp(fields[2], "resigned") != 0))
                return bad_row(ledger_path, lineno, "OUT");
            str_list_add(&out_seats, &nout, &outcap, fields[1],
                         ledger_path);
        } else if (strcmp(fields[0], "WIN_KIND") == 0) {
            /* pace patch: explicit ledger token, duplicate = bad row */
            if (nf < 2 || !*fields[1] || !nonempty_name(fields[1]) ||
                have_led_win)
                return bad_row(ledger_path, lineno,
                               have_led_win ? "WIN_KIND (duplicate)" :
                                              "WIN_KIND");
            snprintf(led_win, sizeof led_win, "%s", fields[1]);
            have_led_win = 1;
        } else if (strcmp(fields[0], "CLOCK") == 0) {
            /* pace patch: optional 5th field carries win_kind */
            if (nf >= 5 && *fields[4] && !have_clock_win &&
                nonempty_name(fields[4])) {
                snprintf(clock_win, sizeof clock_win, "%s", fields[4]);
                have_clock_win = 1;
            }
        } else if (strcmp(fields[0], "MODE") == 0) {
            /* pace patch: MODE row field 7 is win_kind (modes.pdl form) */
            if (nf >= 7 && *fields[6] && !have_mode_win &&
                nonempty_name(fields[6])) {
                snprintf(mode_win, sizeof mode_win, "%s", fields[6]);
                have_mode_win = 1;
            }
        } else if (strcmp(fields[0], "RESULT") == 0) {
            int turns;
            if (have_result)
                return bad_row(ledger_path, lineno,
                               "RESULT (duplicate RESULT row)");
            if (nf != 7 || strcmp(fields[1], "winner") != 0 ||
                !nonempty_name(fields[2]) ||
                (strcmp(fields[2], "draw") != 0 &&
                 !is_seat_name(fields[2])) ||
                strcmp(fields[3], "turns") != 0 ||
                !parse_int(fields[4], &turns) ||
                strcmp(fields[5], "captures") != 0 ||
                !*fields[6]) {
                (void)turns;
                return bad_row(ledger_path, lineno, "RESULT");
            }
            snprintf(result_winner, sizeof result_winner,
                     "%s", fields[2]);
            have_result = 1;
        }
        /* Other rows (INIT, ELO, ...) carry no win state: ignored. */
    }
    fclose(f);

    if (nseats == 0) {
        fprintf(stderr, "%s: malformed ledger: no SEAT rows\n",
                ledger_path);
        return 2;
    }

    /* --- pace patch: resolve win_kind, replay pts/captures crossings --- */
    char win_token[NAME_CAP] = "last_seat_standing";
    {
        const char *env_win = getenv("CHIM_WIN_KIND");
        const char *src = NULL;
        if (argc == 3)
            src = argv[2];
        else if (env_win && *env_win)
            src = env_win;
        else if (have_led_win)
            src = led_win;
        else if (have_clock_win)
            src = clock_win;
        else if (have_mode_win)
            src = mode_win;
        if (src) {
            if (!nonempty_name(src)) {
                fprintf(stderr,
                        "chim_win_op: win_kind token too long, "
                        "using last_seat_standing\n");
            } else {
                snprintf(win_token, sizeof win_token, "%s", src);
            }
        }
    }
    int win_kind = WK_LAST;
    long long win_thr = 0;
    if (!parse_win_kind(win_token, &win_kind, &win_thr)) {
        fprintf(stderr,
                "chim_win_op: unknown win_kind '%s', "
                "using last_seat_standing\n", win_token);
        win_kind = WK_LAST;
        win_thr = 0;
    }
    char cross_seat[NAME_CAP] = "";
    int have_cross = 0;
    if (win_kind != WK_LAST) {
        /* Second pass in file order (token may sit anywhere in the
         * ledger). pts_ validates INCOME/TRADE exactly as trade_op;
         * captures_ credits attackers by SPAWN seat seen so far. */
        Unit *seq_units = NULL;
        size_t nseq = 0, seqcap = 0;
        if (win_kind == WK_CAPTURES && nunits > 0) {
            seq_units = xrealloc(NULL, nunits * sizeof *seq_units,
                                 ledger_path);
            memset(seq_units, 0, nunits * sizeof *seq_units);
            seqcap = nunits;
        }
        FILE *f2 = open_path(ledger_path);
        char line2[LINE_CAP];
        long lineno2 = 0;
        int bad2 = 0;
        while (!bad2 && fgets(line2, sizeof line2, f2)) {
            lineno2++;
            char *t2 = trim(line2);
            if (*t2 == '\0' || *t2 == '#')
                continue;
            char *fld[MAX_FIELDS];
            int nf2 = split_fields(t2, fld, MAX_FIELDS);
            if (nf2 < 1 || nf2 > MAX_FIELDS)
                continue;
            if (win_kind == WK_PTS &&
                strcmp(fld[0], "INCOME") == 0) {
                int basev, terrv, totalv;
                if (nf2 < 9 || strcmp(fld[3], "base") != 0 ||
                    strcmp(fld[5], "territory") != 0 ||
                    strcmp(fld[7], "total") != 0 ||
                    !parse_int(fld[4], &basev) ||
                    !parse_int(fld[6], &terrv) ||
                    !parse_int(fld[8], &totalv)) {
                    (void)basev; (void)terrv;
                    bad2 = bad_row(ledger_path, lineno2, "INCOME");
                    break;
                }
                int si = seat_find(seats, nseats, fld[1]);
                if (si >= 0) {
                    seats[si].pts += totalv;
                    note_cross(cross_seat, &have_cross, seats[si].name,
                               seats[si].pts, win_thr);
                }
            } else if (win_kind == WK_PTS &&
                       strcmp(fld[0], "TRADE") == 0) {
                int feev;
                if (nf2 < 7 || strcmp(fld[5], "fee") != 0 ||
                    !parse_int(fld[6], &feev) || feev < 0) {
                    bad2 = bad_row(ledger_path, lineno2, "TRADE");
                    break;
                }
                char legs_copy[LINE_CAP];
                snprintf(legs_copy, sizeof legs_copy, "%s", fld[4]);
                char *toks[4];
                int ntok = 0;
                char *save = NULL;
                char *tok = strtok_r(legs_copy, " \t", &save);
                while (tok && ntok < 4) {
                    toks[ntok++] = tok;
                    tok = strtok_r(NULL, " \t", &save);
                }
                int give_pts, want_pts;
                long long give_qty, want_qty;
                if (ntok != 4 || strcmp(toks[0], "gave") != 0 ||
                    strcmp(toks[2], "got") != 0 ||
                    !parse_leg_pts(toks[1], &give_pts, &give_qty) ||
                    !parse_leg_pts(toks[3], &want_pts, &want_qty)) {
                    bad2 = bad_row(ledger_path, lineno2, "TRADE legs");
                    break;
                }
                int from_i = seat_find(seats, nseats, fld[2]);
                int to_i = seat_find(seats, nseats, fld[3]);
                /* leg order exactly as trade_op: give, want, fee */
                if (give_pts) {
                    if (from_i >= 0)
                        seats[from_i].pts -= give_qty;
                    if (to_i >= 0) {
                        seats[to_i].pts += give_qty;
                        note_cross(cross_seat, &have_cross,
                                   seats[to_i].name, seats[to_i].pts,
                                   win_thr);
                    }
                }
                if (want_pts) {
                    if (to_i >= 0)
                        seats[to_i].pts -= want_qty;
                    if (from_i >= 0) {
                        seats[from_i].pts += want_qty;
                        note_cross(cross_seat, &have_cross,
                                   seats[from_i].name, seats[from_i].pts,
                                   win_thr);
                    }
                }
                if (from_i >= 0)
                    seats[from_i].pts -= feev;
            } else if (win_kind == WK_CAPTURES &&
                       strcmp(fld[0], "SPAWN") == 0) {
                if (nf2 >= 7) {
                    int idx = unit_find_or_add(&seq_units, &nseq,
                                               &seqcap, fld[1]);
                    snprintf(seq_units[idx].seat,
                             sizeof seq_units[idx].seat, "%s", fld[2]);
                    seq_units[idx].has_spawn = 1;
                }
            } else if (win_kind == WK_CAPTURES &&
                       strcmp(fld[0], "CAPTURE") == 0) {
                if (nf2 >= 5) {
                    int u = unit_find(seq_units, nseq, fld[1]);
                    if (u >= 0 && seq_units[u].has_spawn) {
                        int si = seat_find(seats, nseats,
                                           seq_units[u].seat);
                        if (si >= 0) {
                            seats[si].seq_captures++;
                            note_cross(cross_seat, &have_cross,
                                       seats[si].name,
                                       seats[si].seq_captures, win_thr);
                        }
                    }
                }
            }
        }
        fclose(f2);
        free(seq_units);
        if (bad2)
            return bad2;
    }
    /* pace patch end (resolve + second pass) */

    /* --- derivation --- */
    for (size_t i = 0; i < nseats; i++) {
        Seat *s = &seats[i];
        s->out = str_in_list(out_seats, nout, s->name);
        s->alive = 0;
        if (!s->out) {
            for (size_t u = 0; u < nunits; u++)
                if (units[u].has_spawn &&
                    strcmp(units[u].seat, s->name) == 0 &&
                    !str_in_list(dead, ndead, units[u].name)) {
                    s->alive = 1;
                    break;
                }
        }
    }
    for (size_t i = 0; i < nattackers; i++) {
        int u = unit_find(units, nunits, attackers[i]);
        if (u < 0 || !units[u].has_spawn)
            continue;
        int s = seat_find(seats, nseats, units[u].seat);
        if (s >= 0)
            seats[s].captures++;
    }

    size_t n_alive = 0;
    const char *alive_seat = NULL;
    for (size_t i = 0; i < nseats; i++)
        if (seats[i].alive) {
            n_alive++;
            alive_seat = seats[i].name;
        }

    int rc = 0;
    if (have_result) {
        /* pace patch: threshold modes check the crossing seat */
        int winner_ok;
        if (win_kind == WK_LAST) {
            winner_ok =
                (n_alive == 1 && strcmp(result_winner, alive_seat) == 0) ||
                (n_alive == 0 && strcmp(result_winner, "draw") == 0);
        } else {
            winner_ok =
                (have_cross && strcmp(result_winner, cross_seat) == 0) ||
                (!have_cross && n_alive == 0 &&
                 strcmp(result_winner, "draw") == 0);
        }
        if (!winner_ok) {
            /* Also covers a RESULT winner naming a non-SEAT seat. */
            printf("REFUSE | RESULT-MISMATCH\n");
            rc = 3;
        } else {
            printf("RESULT-OK | winner | %s | ", result_winner);
            print_captures(seats, nseats);
        }
    } else if (win_kind != WK_LAST && have_cross) {
        /* pace patch: first threshold crosser wins (shape unchanged) */
        printf("WINNER | %s | ", cross_seat);
        print_captures(seats, nseats);
    } else if (win_kind != WK_LAST && n_alive == 0) {
        printf("WINNER | draw | ");
        print_captures(seats, nseats);
    } else if (win_kind == WK_LAST && n_alive == 1) {
        printf("WINNER | %s | ", alive_seat);
        print_captures(seats, nseats);
    } else if (win_kind == WK_LAST && n_alive == 0) {
        printf("WINNER | draw | ");
        print_captures(seats, nseats);
    } else {
        printf("ONGOING | alive=");
        int first = 1;
        for (size_t i = 0; i < nseats; i++)
            if (seats[i].alive) {
                printf("%s%s", first ? "" : ",", seats[i].name);
                first = 0;
            }
        printf(" | ");
        print_captures(seats, nseats);
    }

    free(seats);
    free(units);
    free(dead);
    free(attackers);
    free(out_seats);
    return rc;
}
