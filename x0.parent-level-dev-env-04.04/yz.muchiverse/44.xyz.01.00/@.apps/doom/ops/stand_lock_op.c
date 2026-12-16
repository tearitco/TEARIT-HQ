/* stand_lock_op - lock where the two hangar imps stand and that both start idle.
 * A future edit that moves an imp or wakes it must fail this program. It does
 * not move them and it does not write the file. It does not lock hit points;
 * another checker already does that.
 *   stand_lock_op <rules.pdl>
 * Input:  one PDL rules file (lines of KIND | field | field ...; '#' lines are
 *         comments; fields are trimmed). A MONSTER row has the id in field 2,
 *         x in field 3, y in field 4, hp in field 5 (ignored) and the state in
 *         field 6. Lines of any other KIND are ignored. The first row of each
 *         id is kept.
 * Output: stdout one line on success:
 *           imp1=11,70,idle imp2=13,62,idle
 * Exit:   0 ok
 *         | 2 usage, an unreadable input file, or no MONSTER rows (stdout empty)
 *         | 3 one of the two imps differs or its row is missing
 *           (stdout empty, one FAIL line on stderr)
 * Build:  gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o stand_lock_op stand_lock_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct want {
    const char *id, *x, *y, *state;
};

static const struct want WANT[2] = {
    { "imp1", "11", "70", "idle" },
    { "imp2", "13", "62", "idle" }
};

struct monster {
    const char *x, *y, *state;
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
        fprintf(stderr, "stand_lock_op: cannot read %s\n", path);
        return -1;
    }
    if (fseek(in, 0, SEEK_END) != 0 || (sz = ftell(in)) < 0 || fseek(in, 0, SEEK_SET) != 0) {
        fclose(in);
        fprintf(stderr, "stand_lock_op: cannot read %s\n", path);
        return -1;
    }
    buf = malloc((size_t)sz + 1);
    if (!buf) {
        fclose(in);
        fprintf(stderr, "stand_lock_op: out of memory\n");
        return -1;
    }
    n = fread(buf, 1, (size_t)sz, in);
    if (ferror(in) || n != (size_t)sz) {
        free(buf);
        fclose(in);
        fprintf(stderr, "stand_lock_op: cannot read %s\n", path);
        return -1;
    }
    fclose(in);
    buf[n] = '\0';
    *out = buf;
    return 0;
}

/* Scan buf in place ('\n' and '|' become '\0'); return the MONSTER row count. */
static unsigned long scan(char *buf, struct monster M[2]) {
    char *line = buf;
    unsigned long rows = 0;
    int i;

    for (i = 0; i < 2; i++) { M[i].found = 0; M[i].x = M[i].y = M[i].state = NULL; }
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
            if (!strcmp(fld[0], "MONSTER")) {
                rows++;
                if (fld[1] && fld[2] && fld[3] && fld[4] && fld[5]) {
                    for (i = 0; i < 2; i++)
                        if (!M[i].found && !strcmp(fld[1], WANT[i].id)) {
                            M[i].found = 1;
                            M[i].x = fld[2];
                            M[i].y = fld[3];
                            M[i].state = fld[5];
                        }
                }
            }
        }
        line = next;
    }
    return rows;
}

/* One FAIL line at most; returns 3 on a bad lock, 0 when both match. */
static int check(const struct monster M[2]) {
    int i;
    for (i = 0; i < 2; i++) {
        if (!M[i].found) {
            fprintf(stderr, "FAIL MONSTER %s missing\n", WANT[i].id);
            return 3;
        }
        if (strcmp(M[i].x, WANT[i].x) || strcmp(M[i].y, WANT[i].y) || strcmp(M[i].state, WANT[i].state)) {
            fprintf(stderr, "FAIL %s \"%s,%s,%s\" want \"%s,%s,%s\"\n",
                    WANT[i].id, M[i].x, M[i].y, M[i].state, WANT[i].x, WANT[i].y, WANT[i].state);
            return 3;
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    char *buf = NULL;
    struct monster M[2];
    int status;

    if (argc != 2) {
        fprintf(stderr, "usage: stand_lock_op <rules.pdl>\n");
        return 2;
    }
    if (load_file(argv[1], &buf)) return 2;
    if (scan(buf, M) == 0) {
        fprintf(stderr, "stand_lock_op: %s has no MONSTER rows\n", argv[1]);
        free(buf);
        return 2;
    }
    status = check(M);
    if (status == 0) {
        printf("%s=%s,%s,%s %s=%s,%s,%s\n",
               WANT[0].id, M[0].x, M[0].y, M[0].state,
               WANT[1].id, M[1].x, M[1].y, M[1].state);
    }
    free(buf);
    return status;
}
