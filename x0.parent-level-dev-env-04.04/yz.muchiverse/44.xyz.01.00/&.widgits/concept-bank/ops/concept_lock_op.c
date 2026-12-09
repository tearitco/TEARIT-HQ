/* concept_lock_op - lock the concept shapes of the shape bank by text.
 * demon_big, pistol and shotgun have no photo yet (CONCEPT); hero_asa is
 * RENDERED. A future edit that flips a concept shape to RENDERED, or wipes
 * the bank so hero_asa loses its RENDERED status, must fail this program.
 *   concept_lock_op <shapes.pdl>
 * Input:  one PDL file (lines of KIND | field | field ...; '#' lines are
 *         comments; fields are trimmed). A SHAPE row has the name in field 2;
 *         a later field of the form status=<text> carries the status.
 *         Lines of any other KIND are ignored.
 * Output: stdout one line on success:
 *           demon=CONCEPT pistol=CONCEPT shotgun=CONCEPT hero=RENDERED
 * Exit:   0 ok
 *         | 2 usage, an unreadable input file, or no SHAPE rows (stdout empty)
 *         | 3 one of the four statuses differs or its named shape is missing
 *           (stdout empty, one FAIL line on stderr)
 * Build:  gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o concept_lock_op concept_lock_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOCK_DEMON   "CONCEPT"
#define LOCK_PISTOL  "CONCEPT"
#define LOCK_SHOTGUN "CONCEPT"
#define LOCK_HERO    "RENDERED"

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
        fprintf(stderr, "concept_lock_op: cannot read %s\n", path);
        return -1;
    }
    if (fseek(in, 0, SEEK_END) != 0 || (sz = ftell(in)) < 0 || fseek(in, 0, SEEK_SET) != 0) {
        fclose(in);
        fprintf(stderr, "concept_lock_op: cannot read %s\n", path);
        return -1;
    }
    buf = malloc((size_t)sz + 1);
    if (!buf) {
        fclose(in);
        fprintf(stderr, "concept_lock_op: out of memory\n");
        return -1;
    }
    n = fread(buf, 1, (size_t)sz, in);
    if (ferror(in) || n != (size_t)sz) {
        free(buf);
        fclose(in);
        fprintf(stderr, "concept_lock_op: cannot read %s\n", path);
        return -1;
    }
    fclose(in);
    buf[n] = '\0';
    *out = buf;
    return 0;
}

struct lock {
    const char *demon, *pistol, *shotgun, *hero;
    unsigned long shapes;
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
        char *fld[12];
        char *rest, *f;
        int i = 0, nf;
        if (next) { *next = '\0'; next++; }
        rest = line;
        while (i < 12 && (f = field(&rest)) != NULL) fld[i++] = f;
        nf = i;
        if (nf > 0 && fld[0][0] == '#') {
            line = next;
            continue;
        }
        if (nf > 0 && !strcmp(fld[0], "SHAPE")) {
            const char *name = nf > 1 ? fld[1] : NULL;
            const char *status = NULL;
            L->shapes++;
            for (i = 2; i < nf; i++) {
                if (!strncmp(fld[i], "status=", 7)) {
                    status = fld[i] + 7;
                    while (*status == ' ' || *status == '\t') status++;
                    break;
                }
            }
            if (name && status) {
                if (!strcmp(name, "demon_big")) keep(&L->demon, status);
                else if (!strcmp(name, "pistol")) keep(&L->pistol, status);
                else if (!strcmp(name, "shotgun")) keep(&L->shotgun, status);
                else if (!strcmp(name, "hero_asa")) keep(&L->hero, status);
            }
        }
        line = next;
    }
}

/* One FAIL line at most; returns 3 on a bad lock, 0 when all four match. */
static int check(const struct lock *L) {
    if (!L->demon) { fprintf(stderr, "FAIL SHAPE demon_big missing\n"); return 3; }
    if (strcmp(L->demon, LOCK_DEMON)) {
        fprintf(stderr, "FAIL demon_big \"%s\" want \"%s\"\n", L->demon, LOCK_DEMON);
        return 3;
    }
    if (!L->pistol) { fprintf(stderr, "FAIL SHAPE pistol missing\n"); return 3; }
    if (strcmp(L->pistol, LOCK_PISTOL)) {
        fprintf(stderr, "FAIL pistol \"%s\" want \"%s\"\n", L->pistol, LOCK_PISTOL);
        return 3;
    }
    if (!L->shotgun) { fprintf(stderr, "FAIL SHAPE shotgun missing\n"); return 3; }
    if (strcmp(L->shotgun, LOCK_SHOTGUN)) {
        fprintf(stderr, "FAIL shotgun \"%s\" want \"%s\"\n", L->shotgun, LOCK_SHOTGUN);
        return 3;
    }
    if (!L->hero) { fprintf(stderr, "FAIL SHAPE hero_asa missing\n"); return 3; }
    if (strcmp(L->hero, LOCK_HERO)) {
        fprintf(stderr, "FAIL hero_asa \"%s\" want \"%s\"\n", L->hero, LOCK_HERO);
        return 3;
    }
    return 0;
}

int main(int argc, char **argv) {
    char *buf = NULL;
    struct lock L;
    int status;

    if (argc != 2) {
        fprintf(stderr, "usage: concept_lock_op <shapes.pdl>\n");
        return 2;
    }
    if (load_file(argv[1], &buf)) return 2;
    scan(buf, &L);
    if (L.shapes == 0) {
        fprintf(stderr, "concept_lock_op: %s has no SHAPE rows\n", argv[1]);
        free(buf);
        return 2;
    }
    status = check(&L);
    if (status == 0) {
        printf("demon=%s pistol=%s shotgun=%s hero=%s\n",
               L.demon, L.pistol, L.shotgun, L.hero);
    }
    free(buf);
    return status;
}
