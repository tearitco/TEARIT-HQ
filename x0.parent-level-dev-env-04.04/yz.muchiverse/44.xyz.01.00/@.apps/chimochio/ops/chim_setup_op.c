/*
 * chim_setup_op.c - Chimochio playability setup check (design draft s.8 step 1)
 *
 * Usage: chim_setup_op <rules.pdl> <modes.pdl>
 *
 * Verifies .pdl data only; writes no state.
 *  (1) For each of the 12 unit sheets, RULE rows move_points, attack and
 *      defence are present with an integer value >= 0 (move_points >= 1):
 *          MISSING | <sheet> | <kind>
 *      one line per absent/bad row, sorted by sheet (strcmp), then by
 *      kind in move_points, attack, defence order. A sheet/kind is
 *      satisfied when at least one well-formed valid row exists
 *      (the live rules.pdl carries duplicate People1/Monster rows).
 *  (2) Each MODE row: bank_s is an integer and != 0 unless id == custom,
 *      increment_s is an integer >= 0, players is 2 or 4:
 *          BADMODE | <id> | <reason>
 *      one line per bad row (first failing check), in file order.
 *
 * Any findings:  MISSING/BADMODE lines, then "FAIL | <n> findings", exit 3.
 * Else:          "OK | rules=<n> modes=<n>", exit 0, where rules counts
 *                every RULE row of the three kinds (duplicates included)
 *                and modes counts every MODE row.
 * Usage/file errors: message on stderr, exit 2.
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NSHEETS 12
#define NKINDS 3
#define MAXFIELDS 16

static const char *const SHEETS[NSHEETS] = {
    "$BigMonster1", "$BigMonster2", "Actor1", "Actor2", "Actor3",
    "Evil", "Monster", "People1", "People2", "People3", "People4",
    "Vehicle"
};
/* Report order within a sheet: move_points, attack, defence. */
static const char *const KINDS[NKINDS] = { "move_points", "attack", "defence" };

static int valid[NSHEETS][NKINDS];

/* Strict integer: whole field consumed by strtol, no empty/junk/overflow. */
static int parse_int(const char *s, long *out)
{
    char *end = NULL;
    long v;

    if (s == NULL || *s == '\0')
        return 0;
    errno = 0;
    v = strtol(s, &end, 10);
    if (errno == ERANGE || end == s || *end != '\0')
        return 0;
    *out = v;
    return 1;
}

static char *trim(char *s)
{
    char *end;

    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')
        s++;
    end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t' ||
                       end[-1] == '\r' || end[-1] == '\n'))
        *--end = '\0';
    return s;
}

/*
 * Split line in place on '|', trimming each field.
 * Returns field count (capped at MAXFIELDS; overflow sets *overflow),
 * or -1 for a blank/comment line to skip.
 */
static int split_line(char *line, char *fields[], int *overflow)
{
    char *p = trim(line);
    int n = 0;

    *overflow = 0;
    if (*p == '\0' || *p == '#')
        return -1;
    for (;;) {
        char *bar = strchr(p, '|');

        if (bar != NULL)
            *bar = '\0';
        if (n < MAXFIELDS)
            fields[n++] = trim(p);
        else
            *overflow = 1;
        if (bar == NULL)
            break;
        p = bar + 1;
    }
    return n;
}

static int sheet_index(const char *name)
{
    int i;

    for (i = 0; i < NSHEETS; i++)
        if (strcmp(name, SHEETS[i]) == 0)
            return i;
    return -1;
}

static int kind_index(const char *name)
{
    int i;

    for (i = 0; i < NKINDS; i++)
        if (strcmp(name, KINDS[i]) == 0)
            return i;
    return -1;
}

int main(int argc, char **argv)
{
    FILE *fp;
    char *line = NULL;
    size_t cap = 0;
    long nrules = 0;
    long nmodes = 0;
    long findings = 0;
    int i, k;

    if (argc != 3) {
        fprintf(stderr, "usage: %s <rules.pdl> <modes.pdl>\n",
                argc > 0 ? argv[0] : "chim_setup_op");
        return 2;
    }

    /* ---- rules.pdl ---- */
    fp = fopen(argv[1], "r");
    if (fp == NULL) {
        fprintf(stderr, "chim_setup_op: cannot open %s: %s\n",
                argv[1], strerror(errno));
        return 2;
    }
    while (getline(&line, &cap, fp) >= 0) {
        char *fields[MAXFIELDS];
        int overflow = 0;
        int n = split_line(line, fields, &overflow);
        int si, ki;

        if (n < 0)
            continue;
        if (n < 2 || strcmp(fields[0], "RULE") != 0)
            continue;
        ki = kind_index(fields[1]);
        if (ki < 0)
            continue; /* other RULE kinds (flag_fall, turn_limit, ...) */
        nrules++;
        if (overflow || n != 4)
            continue; /* malformed: does not satisfy any sheet/kind */
        si = sheet_index(fields[2]);
        if (si < 0)
            continue;
        {
            long v;

            if (parse_int(fields[3], &v) && v >= 0 &&
                !(ki == 0 && v < 1))
                valid[si][ki] = 1;
        }
    }
    if (ferror(fp)) {
        fprintf(stderr, "chim_setup_op: error reading %s\n", argv[1]);
        fclose(fp);
        free(line);
        return 2;
    }
    fclose(fp);

    /* MISSING lines: sheets already in strcmp order, kinds in report order. */
    for (i = 0; i < NSHEETS; i++)
        for (k = 0; k < NKINDS; k++)
            if (!valid[i][k]) {
                printf("MISSING | %s | %s\n", SHEETS[i], KINDS[k]);
                findings++;
            }

    /* ---- modes.pdl ---- */
    fp = fopen(argv[2], "r");
    if (fp == NULL) {
        fprintf(stderr, "chim_setup_op: cannot open %s: %s\n",
                argv[2], strerror(errno));
        free(line);
        return 2;
    }
    while (getline(&line, &cap, fp) >= 0) {
        char *fields[MAXFIELDS];
        int overflow = 0;
        int n = split_line(line, fields, &overflow);
        const char *id;
        const char *reason = NULL;
        long bank, inc, players;

        if (n < 0)
            continue;
        if (n < 1 || strcmp(fields[0], "MODE") != 0)
            continue;
        nmodes++;
        id = (n >= 2 && fields[1][0] != '\0') ? fields[1] : "?";
        if (overflow || n != 7)
            reason = "malformed MODE row";
        else if (!parse_int(fields[3], &bank))
            reason = "bank_s not integer";
        else if (bank == 0 && strcmp(id, "custom") != 0)
            reason = "bank_s=0 only for custom";
        else if (!parse_int(fields[4], &inc))
            reason = "increment_s not integer";
        else if (inc < 0)
            reason = "increment_s < 0";
        else if (!parse_int(fields[5], &players))
            reason = "players not integer";
        else if (players != 2 && players != 4)
            reason = "players not 2 or 4";
        if (reason != NULL) {
            printf("BADMODE | %s | %s\n", id, reason);
            findings++;
        }
    }
    if (ferror(fp)) {
        fprintf(stderr, "chim_setup_op: error reading %s\n", argv[2]);
        fclose(fp);
        free(line);
        return 2;
    }
    fclose(fp);
    free(line);

    if (findings > 0) {
        printf("FAIL | %ld findings\n", findings);
        return 3;
    }
    printf("OK | rules=%ld modes=%ld\n", nrules, nmodes);
    return 0;
}
