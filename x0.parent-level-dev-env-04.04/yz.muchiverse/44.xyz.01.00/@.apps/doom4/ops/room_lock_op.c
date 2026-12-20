/* room_lock_op - lock the four hangar fixture rows (SECRET, BARREL, LIFT,
 * SWITCH) by text. A future edit that moves one of them must fail this
 * program. It does not move anything and it does not write the file.
 *   room_lock_op <rules.pdl>
 * Input:  one PDL rules file (lines of KIND | field | field ...; '#' lines are
 *         comments; fields are trimmed; blank lines are skipped). The rows it
 *         locks are:
 *           SECRET | id | x | y
 *           BARREL | id | x | y | amount   (the column after y; the next
 *                                          column is ignored)
 *           LIFT   | id | x | y
 *           SWITCH | id | x | y | target
 *         Lines of any other KIND are ignored. The first row of each id is kept.
 * Output: stdout one line on success:
 *           secret=4,65 barrel=4,64,10 lift=3,65 switch=4,65,lift1
 * Exit:   0 ok
 *         | 2 usage, an unreadable input file, or no fixture rows (stdout empty)
 *         | 3 one of the four fixtures differs or its row is missing
 *           (stdout empty, one FAIL line on stderr)
 * Build:  gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o room_lock_op room_lock_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct want {
    const char *kind;   /* PDL KIND, e.g. "SECRET" */
    const char *name;   /* lowercase name used in stdout and FAIL lines */
    const char *id;     /* the id this lock expects in column 2 */
    const char *a, *b, *c; /* expected x, y and (if non-NULL) amount/target */
};

static const struct want WANT[4] = {
    { "SECRET", "secret", "alcove", "4", "65", NULL   },
    { "BARREL", "barrel", "drum",   "4", "64", "10"   },
    { "LIFT",   "lift",   "lift1",  "3", "65", NULL   },
    { "SWITCH", "switch", "sw1",    "4", "65", "lift1" }
};

struct fixture {
    const char *a, *b, *c;
    int found;
};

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
        fprintf(stderr, "room_lock_op: cannot read %s\n", path);
        return -1;
    }
    if (fseek(in, 0, SEEK_END) != 0 || (sz = ftell(in)) < 0 || fseek(in, 0, SEEK_SET) != 0) {
        fclose(in);
        fprintf(stderr, "room_lock_op: cannot read %s\n", path);
        return -1;
    }
    buf = malloc((size_t)sz + 1);
    if (!buf) {
        fclose(in);
        fprintf(stderr, "room_lock_op: out of memory\n");
        return -1;
    }
    n = fread(buf, 1, (size_t)sz, in);
    if (ferror(in) || n != (size_t)sz) {
        free(buf);
        fclose(in);
        fprintf(stderr, "room_lock_op: cannot read %s\n", path);
        return -1;
    }
    fclose(in);
    buf[n] = '\0';
    *out = buf;
    return 0;
}

/* Scan buf in place ('\n' and '|' become '\0'); return the fixture row count.
 * A blank line is just an empty first field, so it never stops the scan. */
static unsigned long scan(char *buf, struct fixture F[4]) {
    char *line = buf;
    unsigned long rows = 0;
    int i, k;

    for (i = 0; i < 4; i++) { F[i].found = 0; F[i].a = F[i].b = F[i].c = NULL; }
    while (line) {
        char *next = strchr(line, '\n');
        char *fld[8] = { NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };
        char *rest, *f;
        int n = 0;
        if (next) { *next = '\0'; next++; }
        rest = line;
        while ((f = field(&rest))) {
            if (n < 8) fld[n] = f;
            n++;
        }
        if (fld[0] && fld[0][0] != '#') {
            for (k = 0; k < 4; k++) {
                if (strcmp(fld[0], WANT[k].kind)) continue;
                rows++;
                if (F[k].found || !fld[1] || strcmp(fld[1], WANT[k].id)) continue;
                if (WANT[k].c) {
                    if (fld[2] && fld[3] && fld[4]) {
                        F[k].found = 1;
                        F[k].a = fld[2]; F[k].b = fld[3]; F[k].c = fld[4];
                    }
                } else if (fld[2] && fld[3]) {
                    F[k].found = 1;
                    F[k].a = fld[2]; F[k].b = fld[3];
                }
            }
        }
        line = next;
    }
    return rows;
}

/* One FAIL line at most; returns 3 on a bad lock, 0 when all four match. */
static int check(const struct fixture F[4]) {
    int k;
    for (k = 0; k < 4; k++) {
        if (!F[k].found) {
            fprintf(stderr, "FAIL %s %s missing\n", WANT[k].kind, WANT[k].id);
            return 3;
        }
        if (WANT[k].c) {
            if (strcmp(F[k].a, WANT[k].a) || strcmp(F[k].b, WANT[k].b) || strcmp(F[k].c, WANT[k].c)) {
                fprintf(stderr, "FAIL %s \"%s,%s,%s\" want \"%s,%s,%s\"\n",
                        WANT[k].name, F[k].a, F[k].b, F[k].c,
                        WANT[k].a, WANT[k].b, WANT[k].c);
                return 3;
            }
        } else if (strcmp(F[k].a, WANT[k].a) || strcmp(F[k].b, WANT[k].b)) {
            fprintf(stderr, "FAIL %s \"%s,%s\" want \"%s,%s\"\n",
                    WANT[k].name, F[k].a, F[k].b, WANT[k].a, WANT[k].b);
            return 3;
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    char *buf = NULL;
    struct fixture F[4];
    int status;

    if (argc != 2) {
        fprintf(stderr, "usage: room_lock_op <rules.pdl>\n");
        return 2;
    }
    if (load_file(argv[1], &buf)) return 2;
    if (scan(buf, F) == 0) {
        fprintf(stderr, "room_lock_op: %s has no fixture rows\n", argv[1]);
        free(buf);
        return 2;
    }
    status = check(F);
    if (status == 0) {
        printf("%s=%s,%s %s=%s,%s,%s %s=%s,%s %s=%s,%s,%s\n",
               WANT[0].name, F[0].a, F[0].b,
               WANT[1].name, F[1].a, F[1].b, F[1].c,
               WANT[2].name, F[2].a, F[2].b,
               WANT[3].name, F[3].a, F[3].b, F[3].c);
    }
    free(buf);
    return status;
}
