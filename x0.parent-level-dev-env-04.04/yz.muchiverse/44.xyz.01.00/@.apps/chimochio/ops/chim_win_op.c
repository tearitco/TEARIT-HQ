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

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: chim_win_op <ledger.pdl>\n");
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
        int winner_ok =
            (n_alive == 1 && strcmp(result_winner, alive_seat) == 0) ||
            (n_alive == 0 && strcmp(result_winner, "draw") == 0);
        if (!winner_ok) {
            /* Also covers a RESULT winner naming a non-SEAT seat. */
            printf("REFUSE | RESULT-MISMATCH\n");
            rc = 3;
        } else {
            printf("RESULT-OK | winner | %s | ", result_winner);
            print_captures(seats, nseats);
        }
    } else if (n_alive == 1) {
        printf("WINNER | %s | ", alive_seat);
        print_captures(seats, nseats);
    } else if (n_alive == 0) {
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
