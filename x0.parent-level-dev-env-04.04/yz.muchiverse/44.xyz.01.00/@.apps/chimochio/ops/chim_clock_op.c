/*
 * chim_clock_op -- derive per-seat chess-clock banks from a Chimochio ledger.
 *
 * Usage: chim_clock_op <ledger.pdl> [now_ms]
 *   now_ms: also charge the still-open turn up to that time, so a seat that
 *   sits on its turn flags without first making a move (flag rule, chim_flag_op).
 *
 * Parsing style copied from @.apps/chimochio/ops/chim_move_op.c and
 * chim_capture_op.c (trim / split_fields on '|' / strict integer parse /
 * refuse() / die2 exit-2 errors).
 *
 * Ledger rows (pipe-separated, fields trimmed):
 *   CLOCK | <mode-id> | <bank_s> | <inc_s>            (bank_s=-1: unlimited)
 *   SEAT  | P<n> | <quad> | <kind> | <name>
 *   SPAWN | <unit> | P<n> | <sheet> | <charIndex> | <x> | <y>   (seat lookup)
 *   TURN  | <n> | P<n> | <t_ms>
 *   MOVE  | <unit> | <x0>,<y0> | <x1>,<y1> | cost | <n> | path | <...> | t_ms | <end_ms>
 *   PASS  | P<n> | t_ms | <end_ms>
 * (MOVE/PASS trailing fields exactly as shown; other row kinds ignored.)
 *
 * Derivation (replay in file order):
 *   seats are the SEAT rows, printed in file order, each starting at
 *   bank_s*1000 ms (unlimited when bank_s=-1).
 *   A TURN row opens that seat's turn at t_ms. A later MOVE (of a unit
 *   belonging to that seat, via its SPAWN row; a unit with no SPAWN row
 *   is taken to be the open turn's mover) or PASS for that seat carrying
 *   t_ms closes the turn: spent_ms = end_ms - turn_start_ms,
 *   remaining -= spent_ms, remaining += inc_s*1000 (once per completed
 *   turn). An open (unclosed) turn deducts nothing yet; a new TURN row
 *   supersedes a still-open turn without deducting it.
 *   An end_ms before the turn start charges nothing: t_ms is monotonic and
 *   restarts at boot, while the ledger persists.
 *   FLAGGED sticks once remaining <= 0 after a completed turn (after
 *   that turn's increment); later increments still apply to the printed
 *   remaining but never clear the flag. Unlimited banks never flag.
 *
 * Output per seat:
 *   SEAT | P<n> | remaining_ms=<n>
 *   SEAT | P<n> | unlimited
 *   SEAT | P<n> | FLAGGED | remaining_ms=<n>
 * Exit 0 on success. No CLOCK row: print "REFUSE | NOCLOCK", exit 3.
 * Malformed row / file / usage errors: message to stderr, exit 2.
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
    char name[NAME_CAP];       /* seat id, e.g. "P1" */
    long long remaining_ms;
    int flagged;
} Seat;

typedef struct {
    char name[NAME_CAP];       /* unit name */
    char seat[NAME_CAP];       /* seat from its SPAWN row */
} UnitSeat;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_clock_op: %s: %s\n", path, msg);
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

/* Strict whole-string integer parse. Returns 1 on success. */
static int parse_ll(const char *s, long long *out)
{
    if (!s || !*s)
        return 0;
    char *end = NULL;
    long long v = strtoll(s, &end, 10);
    if (end == s || *end != '\0')
        return 0;
    *out = v;
    return 1;
}

/* Strict whole-string int parse. Returns 1 on success. */
static int parse_int(const char *s, int *out)
{
    long long v;
    if (!parse_ll(s, &v) || v < INT_MIN || v > INT_MAX)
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

/* Seat id form: 'P' followed by a positive number, e.g. "P1". */
static int valid_seat_id(const char *s)
{
    long long v;
    if (!s || s[0] != 'P' || !s[1])
        return 0;
    if (!parse_ll(s + 1, &v) || v < 1)
        return 0;
    return 1;
}

static int seat_find(const Seat *arr, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].name, name) == 0)
            return (int)i;
    return -1;
}

static const char *unit_seat_find(const UnitSeat *arr, size_t n,
                                  const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].name, name) == 0)
            return arr[i].seat;
    return NULL;
}

static int refuse(const char *code)
{
    printf("REFUSE | %s\n", code);
    return 3;
}

int main(int argc, char **argv)
{
    long long now_arg = -1;
    if (argc != 2 && !(argc == 3 && parse_ll(argv[2], &now_arg) && now_arg >= 0)) {
        fprintf(stderr, "usage: chim_clock_op <ledger.pdl> [now_ms]\n");
        return 2;
    }
    const char *ledger_path = argv[1];
    char line[LINE_CAP];

    /* --- pass 1: the CLOCK row (mode | bank_s | inc_s) --- */
    int have_clock = 0;
    long long bank_s = 0, inc_s = 0;
    FILE *f = open_path(ledger_path);
    long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        /* A line that does not fit the buffer is malformed input. */
        size_t len = strlen(line);
        if (len > 0 && line[len - 1] != '\n' && !feof(f)) {
            fprintf(stderr, "%s:%ld: line too long\n", ledger_path, lineno);
            return 2;
        }
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1 || strcmp(fields[0], "CLOCK") != 0)
            continue;
        if (have_clock) {
            fprintf(stderr, "%s:%ld: duplicate CLOCK row\n",
                    ledger_path, lineno);
            return 2;
        }
        if (nf != 4 || fields[1][0] == '\0' ||
            !parse_ll(fields[2], &bank_s) || !parse_ll(fields[3], &inc_s) ||
            bank_s < -1 || inc_s < 0) {
            fprintf(stderr, "%s:%ld: bad CLOCK row\n", ledger_path, lineno);
            return 2;
        }
        have_clock = 1;
    }
    fclose(f);
    if (!have_clock)
        return refuse("NOCLOCK");

    const int unlimited = (bank_s == -1);
    const long long bank_ms = unlimited ? 0 : bank_s * 1000LL;
    const long long inc_ms = inc_s * 1000LL;

    /* --- pass 2: seats in file order; TURN opens, MOVE/PASS closes --- */
    Seat *seats = NULL;
    size_t nseats = 0, seatcap = 0;
    UnitSeat *units = NULL;
    size_t nunits = 0, unitcap = 0;

    char open_seat[NAME_CAP] = "";
    long long open_start_ms = 0;
    int have_open = 0;

    f = open_path(ledger_path);
    lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        size_t len0 = strlen(line);
        if (len0 > 0 && line[len0 - 1] != '\n' && !feof(f)) {
            fprintf(stderr, "%s:%ld: line too long\n", ledger_path, lineno);
            return 2;
        }
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1 || nf > MAX_FIELDS) {
            fprintf(stderr, "%s:%ld: too many fields\n",
                    ledger_path, lineno);
            return 2;
        }

        if (strcmp(fields[0], "SEAT") == 0) {
            if (nf != 5 || !valid_seat_id(fields[1]) ||
                fields[2][0] == '\0' || fields[3][0] == '\0' ||
                fields[4][0] == '\0' || strlen(fields[1]) >= NAME_CAP) {
                fprintf(stderr, "%s:%ld: bad SEAT row\n",
                        ledger_path, lineno);
                return 2;
            }
            if (seat_find(seats, nseats, fields[1]) >= 0) {
                fprintf(stderr, "%s:%ld: duplicate SEAT row for %s\n",
                        ledger_path, lineno, fields[1]);
                return 2;
            }
            if (nseats == seatcap) {
                seatcap = seatcap ? seatcap * 2 : 16;
                seats = xrealloc(seats, seatcap * sizeof *seats,
                                 ledger_path);
            }
            memset(&seats[nseats], 0, sizeof seats[nseats]);
            snprintf(seats[nseats].name, sizeof seats[nseats].name,
                     "%s", fields[1]);
            seats[nseats].remaining_ms = bank_ms;
            nseats++;

        } else if (strcmp(fields[0], "SPAWN") == 0) {
            int sx, sy;
            long long ci;
            if (nf < 7 || fields[1][0] == '\0' ||
                !valid_seat_id(fields[2]) ||
                !parse_ll(fields[4], &ci) ||
                !parse_int(fields[5], &sx) || !parse_int(fields[6], &sy)) {
                fprintf(stderr, "%s:%ld: bad SPAWN row\n",
                        ledger_path, lineno);
                return 2;
            }
            const char *known = unit_seat_find(units, nunits, fields[1]);
            if (!known) {
                if (nunits == unitcap) {
                    unitcap = unitcap ? unitcap * 2 : 16;
                    units = xrealloc(units, unitcap * sizeof *units,
                                     ledger_path);
                }
                memset(&units[nunits], 0, sizeof units[nunits]);
                snprintf(units[nunits].name, sizeof units[nunits].name,
                         "%s", fields[1]);
                snprintf(units[nunits].seat, sizeof units[nunits].seat,
                         "%s", fields[2]);
                nunits++;
            }

        } else if (strcmp(fields[0], "TURN") == 0) {
            long long turn_n, t_ms;
            if (nf != 4 || !parse_ll(fields[1], &turn_n) || turn_n < 0 ||
                !valid_seat_id(fields[2]) ||
                !parse_ll(fields[3], &t_ms) || t_ms < 0) {
                fprintf(stderr, "%s:%ld: bad TURN row\n",
                        ledger_path, lineno);
                return 2;
            }
            /* A still-open previous turn deducts nothing. */
            snprintf(open_seat, sizeof open_seat, "%s", fields[2]);
            open_start_ms = t_ms;
            have_open = 1;

        } else if (strcmp(fields[0], "MOVE") == 0) {
            int x0, y0, x1, y1;
            long long cost, end_ms;
            if (nf != 10 || fields[1][0] == '\0' ||
                !parse_pair(fields[2], &x0, &y0) ||
                !parse_pair(fields[3], &x1, &y1) ||
                strcmp(fields[4], "cost") != 0 ||
                !parse_ll(fields[5], &cost) || cost < 0 ||
                strcmp(fields[6], "path") != 0 || fields[7][0] == '\0' ||
                strcmp(fields[8], "t_ms") != 0 ||
                !parse_ll(fields[9], &end_ms) || end_ms < 0) {
                fprintf(stderr, "%s:%ld: bad MOVE row\n",
                        ledger_path, lineno);
                return 2;
            }
            if (!have_open)
                continue;   /* no open turn for this MOVE to close */
            const char *useat = unit_seat_find(units, nunits, fields[1]);
            if (useat && strcmp(useat, open_seat) != 0)
                continue;   /* another seat's move: does not close */
            int si = seat_find(seats, nseats, open_seat);
            if (si < 0) {
                fprintf(stderr, "%s:%ld: MOVE closes unknown seat %s\n",
                        ledger_path, lineno, open_seat);
                return 2;
            }
            long long spent_ms = end_ms - open_start_ms;
            if (spent_ms < 0)
                spent_ms = 0;   /* the monotonic clock restarted (reboot) */
            if (!unlimited) {
                seats[si].remaining_ms -= spent_ms;
                seats[si].remaining_ms += inc_ms;
                if (seats[si].remaining_ms <= 0)
                    seats[si].flagged = 1;   /* sticks */
            }
            have_open = 0;

        } else if (strcmp(fields[0], "PASS") == 0) {
            long long end_ms;
            if (nf != 4 || !valid_seat_id(fields[1]) ||
                strcmp(fields[2], "t_ms") != 0 ||
                !parse_ll(fields[3], &end_ms) || end_ms < 0) {
                fprintf(stderr, "%s:%ld: bad PASS row\n",
                        ledger_path, lineno);
                return 2;
            }
            if (!have_open || strcmp(fields[1], open_seat) != 0)
                continue;   /* not the open turn's seat: does not close */
            int si = seat_find(seats, nseats, open_seat);
            if (si < 0) {
                fprintf(stderr, "%s:%ld: PASS closes unknown seat %s\n",
                        ledger_path, lineno, open_seat);
                return 2;
            }
            long long spent_ms = end_ms - open_start_ms;
            if (spent_ms < 0)
                spent_ms = 0;   /* the monotonic clock restarted (reboot) */
            if (!unlimited) {
                seats[si].remaining_ms -= spent_ms;
                seats[si].remaining_ms += inc_ms;
                if (seats[si].remaining_ms <= 0)
                    seats[si].flagged = 1;   /* sticks */
            }
            have_open = 0;
        }
        /* CLOCK (pass 1) and all other row kinds carry no clock state. */
    }
    fclose(f);

    if (now_arg >= 0 && have_open && !unlimited && now_arg > open_start_ms) {
        int si = seat_find(seats, nseats, open_seat);
        if (si >= 0) {
            seats[si].remaining_ms -= now_arg - open_start_ms;
            if (seats[si].remaining_ms <= 0)
                seats[si].flagged = 1;
        }
    }

    for (size_t i = 0; i < nseats; i++) {
        if (unlimited)
            printf("SEAT | %s | unlimited\n", seats[i].name);
        else if (seats[i].flagged)
            printf("SEAT | %s | FLAGGED | remaining_ms=%lld\n",
                   seats[i].name, seats[i].remaining_ms);
        else
            printf("SEAT | %s | remaining_ms=%lld\n",
                   seats[i].name, seats[i].remaining_ms);
    }

    free(seats);
    free(units);
    return 0;
}
