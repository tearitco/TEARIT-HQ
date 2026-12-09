/* place_lock_op - lock four hangar place facts by text.
 * A future edit that moves the desk, turns the start facing, moves the exit
 * cell or points the next desk elsewhere must fail this program.
 *   place_lock_op <rules.pdl>
 * Input:  one PDL rules file (lines of KIND | field | field ...; '#' lines are
 *         comments; fields are trimmed). A RULE row has the name in field 2
 *         and the value in field 3. An EXIT row has x in field 2 and y in
 *         field 3. A NEXT row has the desk in field 2. Lines of any other
 *         KIND are ignored. The first of each fact is kept.
 * Output: stdout one line on success:
 *           desk=e1m1_hangar face=2 exit=15,66 next=e1m2_annex
 * Exit:   0 ok
 *         | 2 usage, an unreadable input file, or no RULE rows (stdout empty)
 *         | 3 one of the four facts differs or its named row is missing
 *           (stdout empty, one FAIL line on stderr)
 * Build:  gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o place_lock_op place_lock_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOCK_DESK   "e1m1_hangar"
#define LOCK_FACE   "2"
#define LOCK_EXIT_X "15"
#define LOCK_EXIT_Y "66"
#define LOCK_NEXT   "e1m2_annex"

static char *trim(char *s) {
    char *e;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    e = s + strlen(s);
    while (e > s && strchr(" \t\r\n", e[-1])) *--e = '\0';
    return s;
}

static char *field(char **p) {
    char *s = *p, *bar;
    if (!s) return NULL;
    bar = strchr(s, '|');
    if (bar) { *bar = '\0'; *p = bar + 1; } else *p = NULL;
    return trim(s);
}

/* 0 ok, -1 unreadable file or out of memory */
static int load_file(const char *path, char **out) {
    FILE *in = fopen(path, "rb");
    long sz;
    char *buf;
    size_t n;
    if (!in) {
        fprintf(stderr, "place_lock_op: cannot read %s\n", path);
        return -1;
    }
    if (fseek(in, 0, SEEK_END) != 0 || (sz = ftell(in)) < 0 || fseek(in, 0, SEEK_SET) != 0) {
        fclose(in);
        fprintf(stderr, "place_lock_op: cannot read %s\n", path);
        return -1;
    }
    buf = malloc((size_t)sz + 1);
    if (!buf) {
        fclose(in);
        fprintf(stderr, "place_lock_op: out of memory\n");
        return -1;
    }
    n = fread(buf, 1, (size_t)sz, in);
    if (ferror(in) || n != (size_t)sz) {
        free(buf);
        fclose(in);
        fprintf(stderr, "place_lock_op: cannot read %s\n", path);
        return -1;
    }
    fclose(in);
    buf[n] = '\0';
    *out = buf;
    return 0;
}

struct lock {
    const char *desk, *face, *exit_x, *exit_y, *next;
    unsigned long rules;
};

static void keep(const char **slot, const char *value) {
    if (!*slot) *slot = value;
}

/* Fill L from buf (modified in place: lines and fields are split on '\n' and '|'). */
static void scan(char *buf, struct lock *L) {
    char *line = buf;
    memset(L, 0, sizeof *L);
    while (line) {
        char *next = strchr(line, '\n');
        char *fld[6] = { NULL, NULL, NULL, NULL, NULL, NULL };
        char *rest, *f;
        int i = 0;
        if (next) { *next = '\0'; next++; }
        rest = line;
        while ((f = field(&rest))) {
            if (i < 6) fld[i] = f;
            i++;
        }
        if (fld[0] && fld[0][0] != '#') {
            if (!strcmp(fld[0], "RULE")) {
                L->rules++;
                if (fld[1] && fld[2]) {
                    if (!strcmp(fld[1], "desk")) keep(&L->desk, fld[2]);
                    else if (!strcmp(fld[1], "start_facing")) keep(&L->face, fld[2]);
                }
            } else if (!strcmp(fld[0], "EXIT")) {
                if (fld[1] && fld[2] && !L->exit_x) { L->exit_x = fld[1]; L->exit_y = fld[2]; }
            } else if (!strcmp(fld[0], "NEXT")) {
                if (fld[1]) keep(&L->next, fld[1]);
            }
        }
        line = next;
    }
}

/* One FAIL line at most; returns 3 on a bad lock, 0 when all four match. */
static int check(const struct lock *L) {
    if (!L->desk) { fprintf(stderr, "FAIL RULE desk missing\n"); return 3; }
    if (strcmp(L->desk, LOCK_DESK)) {
        fprintf(stderr, "FAIL desk \"%s\" want \"%s\"\n", L->desk, LOCK_DESK);
        return 3;
    }
    if (!L->face) { fprintf(stderr, "FAIL RULE start_facing missing\n"); return 3; }
    if (strcmp(L->face, LOCK_FACE)) {
        fprintf(stderr, "FAIL start_facing \"%s\" want \"%s\"\n", L->face, LOCK_FACE);
        return 3;
    }
    if (!L->exit_x || !L->exit_y) { fprintf(stderr, "FAIL EXIT missing\n"); return 3; }
    if (strcmp(L->exit_x, LOCK_EXIT_X) || strcmp(L->exit_y, LOCK_EXIT_Y)) {
        fprintf(stderr, "FAIL exit \"%s,%s\" want \"%s,%s\"\n", L->exit_x, L->exit_y, LOCK_EXIT_X, LOCK_EXIT_Y);
        return 3;
    }
    if (!L->next) { fprintf(stderr, "FAIL NEXT missing\n"); return 3; }
    if (strcmp(L->next, LOCK_NEXT)) {
        fprintf(stderr, "FAIL next \"%s\" want \"%s\"\n", L->next, LOCK_NEXT);
        return 3;
    }
    return 0;
}

int main(int argc, char **argv) {
    char *buf = NULL;
    struct lock L;
    int status;

    if (argc != 2) {
        fprintf(stderr, "usage: place_lock_op <rules.pdl>\n");
        return 2;
    }
    if (load_file(argv[1], &buf)) return 2;
    scan(buf, &L);
    if (L.rules == 0) {
        fprintf(stderr, "place_lock_op: %s has no RULE rows\n", argv[1]);
        free(buf);
        return 2;
    }
    status = check(&L);
    if (status == 0) {
        printf("desk=%s face=%s exit=%s,%s next=%s\n",
               L.desk, L.face, L.exit_x, L.exit_y, L.next);
    }
    free(buf);
    return status;
}
