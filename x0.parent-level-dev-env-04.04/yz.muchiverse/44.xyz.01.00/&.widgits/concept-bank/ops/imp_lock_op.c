/* imp_lock_op - lock four hangar rule facts by text.
 * A future edit that changes imp1 hit points, imp2 hit points, imp2's own
 * damage or the desk the exit leads to must fail this program.
 *   imp_lock_op <rules.pdl>
 * Input:  one PDL rules file (lines of KIND | field | field ...; '#' lines are
 *         comments; fields are trimmed). A MONSTER row has the id in field 2,
 *         the hit points in field 5 and that monster's own damage in field 7
 *         when present. A NEXT row has the desk name in field 2. Lines of any
 *         other KIND are ignored.
 * Output: stdout one line on success:
 *           imp1=30 imp2=40 hit=15 next=e1m2_annex
 * Exit:   0 ok
 *         | 2 usage, an unreadable input file, or no MONSTER rows (stdout empty)
 *         | 3 one of the four texts differs or its named row is missing
 *           (stdout empty, one FAIL line on stderr)
 * Build:  gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o imp_lock_op imp_lock_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOCK_IMP1 "30"
#define LOCK_IMP2 "40"
#define LOCK_HIT  "15"
#define LOCK_NEXT "e1m2_annex"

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
        fprintf(stderr, "imp_lock_op: cannot read %s\n", path);
        return -1;
    }
    if (fseek(in, 0, SEEK_END) != 0 || (sz = ftell(in)) < 0 || fseek(in, 0, SEEK_SET) != 0) {
        fclose(in);
        fprintf(stderr, "imp_lock_op: cannot read %s\n", path);
        return -1;
    }
    buf = malloc((size_t)sz + 1);
    if (!buf) {
        fclose(in);
        fprintf(stderr, "imp_lock_op: out of memory\n");
        return -1;
    }
    n = fread(buf, 1, (size_t)sz, in);
    if (ferror(in) || n != (size_t)sz) {
        free(buf);
        fclose(in);
        fprintf(stderr, "imp_lock_op: cannot read %s\n", path);
        return -1;
    }
    fclose(in);
    buf[n] = '\0';
    *out = buf;
    return 0;
}

struct lock {
    const char *imp1, *imp2, *hit, *next;
    unsigned long monsters;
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
        char *fld[7] = { NULL, NULL, NULL, NULL, NULL, NULL, NULL };
        char *rest, *f;
        int i = 0;
        if (next) { *next = '\0'; next++; }
        rest = line;
        while ((f = field(&rest))) {
            if (i < 7) fld[i] = f;
            i++;
        }
        if (fld[0] && !strcmp(fld[0], "MONSTER")) {
            L->monsters++;
            if (fld[1] && fld[4]) {
                if (!strcmp(fld[1], "imp1")) keep(&L->imp1, fld[4]);
                else if (!strcmp(fld[1], "imp2")) keep(&L->imp2, fld[4]);
            }
            if (fld[1] && fld[6] && !strcmp(fld[1], "imp2")) keep(&L->hit, fld[6]);
        } else if (fld[0] && !strcmp(fld[0], "NEXT")) {
            if (fld[1]) keep(&L->next, fld[1]);
        }
        line = next;
    }
}

/* One FAIL line at most; returns 3 on a bad lock, 0 when all four match. */
static int check(const struct lock *L) {
    if (!L->imp1) { fprintf(stderr, "FAIL MONSTER imp1 missing\n"); return 3; }
    if (strcmp(L->imp1, LOCK_IMP1)) {
        fprintf(stderr, "FAIL imp1 \"%s\" want \"%s\"\n", L->imp1, LOCK_IMP1);
        return 3;
    }
    if (!L->imp2) { fprintf(stderr, "FAIL MONSTER imp2 missing\n"); return 3; }
    if (strcmp(L->imp2, LOCK_IMP2)) {
        fprintf(stderr, "FAIL imp2 \"%s\" want \"%s\"\n", L->imp2, LOCK_IMP2);
        return 3;
    }
    if (!L->hit) { fprintf(stderr, "FAIL MONSTER imp2 damage missing\n"); return 3; }
    if (strcmp(L->hit, LOCK_HIT)) {
        fprintf(stderr, "FAIL imp2 damage \"%s\" want \"%s\"\n", L->hit, LOCK_HIT);
        return 3;
    }
    if (!L->next) { fprintf(stderr, "FAIL NEXT desk missing\n"); return 3; }
    if (strcmp(L->next, LOCK_NEXT)) {
        fprintf(stderr, "FAIL NEXT desk \"%s\" want \"%s\"\n", L->next, LOCK_NEXT);
        return 3;
    }
    return 0;
}

int main(int argc, char **argv) {
    char *buf = NULL;
    struct lock L;
    int status;

    if (argc != 2) {
        fprintf(stderr, "usage: imp_lock_op <rules.pdl>\n");
        return 2;
    }
    if (load_file(argv[1], &buf)) return 2;
    scan(buf, &L);
    if (L.monsters == 0) {
        fprintf(stderr, "imp_lock_op: %s has no MONSTER rows\n", argv[1]);
        free(buf);
        return 2;
    }
    status = check(&L);
    if (status == 0) {
        printf("imp1=%s imp2=%s hit=%s next=%s\n", L.imp1, L.imp2, L.hit, L.next);
    }
    free(buf);
    return status;
}
