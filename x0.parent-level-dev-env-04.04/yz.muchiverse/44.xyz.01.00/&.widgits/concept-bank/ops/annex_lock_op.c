/* annex_lock_op - lock five annex facts by text.
 * A future edit that makes the annex look like the hangar (desk name, start
 * facing, bolt hit points, bolt damage or exit cell) must fail this program.
 *   annex_lock_op <annex.pdl>
 * Input:  one PDL file (lines of KIND | field | field ...; '#' lines are
 *         comments; fields are trimmed). A RULE row has the key in field 2
 *         and the value in field 3. A MONSTER row has the id in field 2, the
 *         hit points in field 5 and that monster's own damage in field 7.
 *         An EXIT row has x in field 2 and y in field 3. Lines of any other
 *         KIND are ignored.
 * Output: stdout one line on success:
 *           desk=e1m2_annex face=1 bolt=30 hit=10 exit=13,13
 * Exit:   0 ok
 *         | 2 usage, an unreadable input file, or no RULE rows (stdout empty)
 *         | 3 one of the five texts differs or its named row is missing
 *           (stdout empty, one FAIL line on stderr)
 * Build:  gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o annex_lock_op annex_lock_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOCK_DESK "e1m2_annex"
#define LOCK_FACE "1"
#define LOCK_BOLT "30"
#define LOCK_HIT  "10"
#define LOCK_X    "13"
#define LOCK_Y    "13"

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
        fprintf(stderr, "annex_lock_op: cannot read %s\n", path);
        return -1;
    }
    if (fseek(in, 0, SEEK_END) != 0 || (sz = ftell(in)) < 0 || fseek(in, 0, SEEK_SET) != 0) {
        fclose(in);
        fprintf(stderr, "annex_lock_op: cannot read %s\n", path);
        return -1;
    }
    buf = malloc((size_t)sz + 1);
    if (!buf) {
        fclose(in);
        fprintf(stderr, "annex_lock_op: out of memory\n");
        return -1;
    }
    n = fread(buf, 1, (size_t)sz, in);
    if (ferror(in) || n != (size_t)sz) {
        free(buf);
        fclose(in);
        fprintf(stderr, "annex_lock_op: cannot read %s\n", path);
        return -1;
    }
    fclose(in);
    buf[n] = '\0';
    *out = buf;
    return 0;
}

struct lock {
    const char *desk, *face, *bolt, *hit, *ex, *ey;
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
        char *fld[8] = { NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };
        char *rest, *f;
        int i = 0;
        if (next) { *next = '\0'; next++; }
        rest = line;
        while ((f = field(&rest))) {
            if (i < 8) fld[i] = f;
            i++;
        }
        if (fld[0] && fld[0][0] == '#') {
            line = next;
            continue;
        }
        if (fld[0] && !strcmp(fld[0], "RULE")) {
            L->rules++;
            if (fld[1] && fld[2]) {
                if (!strcmp(fld[1], "desk")) keep(&L->desk, fld[2]);
                else if (!strcmp(fld[1], "start_facing")) keep(&L->face, fld[2]);
            }
        } else if (fld[0] && !strcmp(fld[0], "MONSTER")) {
            if (fld[1] && !strcmp(fld[1], "bolt")) {
                if (fld[4]) keep(&L->bolt, fld[4]);
                if (fld[6]) keep(&L->hit, fld[6]);
            }
        } else if (fld[0] && !strcmp(fld[0], "EXIT")) {
            if (fld[1]) keep(&L->ex, fld[1]);
            if (fld[2]) keep(&L->ey, fld[2]);
        }
        line = next;
    }
}

/* One FAIL line at most; returns 3 on a bad lock, 0 when all five match. */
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
    if (!L->bolt) { fprintf(stderr, "FAIL MONSTER bolt hit points missing\n"); return 3; }
    if (strcmp(L->bolt, LOCK_BOLT)) {
        fprintf(stderr, "FAIL bolt hit points \"%s\" want \"%s\"\n", L->bolt, LOCK_BOLT);
        return 3;
    }
    if (!L->hit) { fprintf(stderr, "FAIL MONSTER bolt damage missing\n"); return 3; }
    if (strcmp(L->hit, LOCK_HIT)) {
        fprintf(stderr, "FAIL bolt damage \"%s\" want \"%s\"\n", L->hit, LOCK_HIT);
        return 3;
    }
    if (!L->ex || !L->ey) { fprintf(stderr, "FAIL EXIT cell missing\n"); return 3; }
    if (strcmp(L->ex, LOCK_X) || strcmp(L->ey, LOCK_Y)) {
        fprintf(stderr, "FAIL exit \"%s,%s\" want \"%s,%s\"\n", L->ex, L->ey, LOCK_X, LOCK_Y);
        return 3;
    }
    return 0;
}

int main(int argc, char **argv) {
    char *buf = NULL;
    struct lock L;
    int status;

    if (argc != 2) {
        fprintf(stderr, "usage: annex_lock_op <annex.pdl>\n");
        return 2;
    }
    if (load_file(argv[1], &buf)) return 2;
    scan(buf, &L);
    if (L.rules == 0) {
        fprintf(stderr, "annex_lock_op: %s has no RULE rows\n", argv[1]);
        free(buf);
        return 2;
    }
    status = check(&L);
    if (status == 0) {
        printf("desk=%s face=%s bolt=%s hit=%s exit=%s,%s\n",
               L.desk, L.face, L.bolt, L.hit, L.ex, L.ey);
    }
    free(buf);
    return status;
}
