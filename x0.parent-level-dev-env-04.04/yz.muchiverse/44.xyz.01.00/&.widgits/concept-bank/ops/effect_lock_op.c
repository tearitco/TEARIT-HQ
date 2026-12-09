/* effect_lock_op - lock the four effect rows of the shape bank to ENGINE_ROW.
 * tracer, flash, hurt and pool are event rows written by hangar_events_op.c
 * and drawn by bv_render_3d.c; the bank must keep them as ENGINE_ROW. A
 * future edit that marks one RENDERED, or wipes the bank so one is missing,
 * must fail this program.
 *   effect_lock_op <shapes.pdl>
 * Input:  one PDL file (lines of KIND | field | field ...; '#' lines are
 *         comments; fields are trimmed). A SHAPE row has the id in field 2;
 *         a later field of the form status=<text> carries the status. The
 *         first status= field on a row wins, and a second SHAPE row with the
 *         same id is ignored. Lines of any other KIND are ignored.
 * Output: stdout one line on success:
 *           tracer=ENGINE_ROW flash=ENGINE_ROW hurt=ENGINE_ROW pool=ENGINE_ROW
 * Exit:   0 ok
 *         | 2 usage, an unreadable input file, or no SHAPE rows (stdout empty)
 *         | 3 one of the four statuses differs or its named shape is missing
 *           (stdout empty, one FAIL line on stderr)
 * Build:  gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o effect_lock_op effect_lock_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOCK_ENGINE "ENGINE_ROW"

#define SEEN_TRACER 1u
#define SEEN_FLASH  2u
#define SEEN_HURT   4u
#define SEEN_POOL   8u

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
        fprintf(stderr, "effect_lock_op: cannot read %s\n", path);
        return -1;
    }
    if (fseek(in, 0, SEEK_END) != 0 || (sz = ftell(in)) < 0 || fseek(in, 0, SEEK_SET) != 0) {
        fclose(in);
        fprintf(stderr, "effect_lock_op: cannot read %s\n", path);
        return -1;
    }
    buf = malloc((size_t)sz + 1);
    if (!buf) {
        fclose(in);
        fprintf(stderr, "effect_lock_op: out of memory\n");
        return -1;
    }
    n = fread(buf, 1, (size_t)sz, in);
    if (ferror(in) || n != (size_t)sz) {
        free(buf);
        fclose(in);
        fprintf(stderr, "effect_lock_op: cannot read %s\n", path);
        return -1;
    }
    fclose(in);
    buf[n] = '\0';
    *out = buf;
    return 0;
}

struct lock {
    const char *tracer, *flash, *hurt, *pool;
    unsigned seen;
    unsigned long shapes;
};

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
            unsigned bit = 0;
            const char **slot = NULL;
            L->shapes++;
            for (i = 2; i < nf; i++) {
                if (!strncmp(fld[i], "status=", 7)) {
                    status = fld[i] + 7;
                    while (*status == ' ' || *status == '\t') status++;
                    break;
                }
            }
            if (name && !strcmp(name, "tracer")) { bit = SEEN_TRACER; slot = &L->tracer; }
            else if (name && !strcmp(name, "flash")) { bit = SEEN_FLASH; slot = &L->flash; }
            else if (name && !strcmp(name, "hurt")) { bit = SEEN_HURT; slot = &L->hurt; }
            else if (name && !strcmp(name, "pool")) { bit = SEEN_POOL; slot = &L->pool; }
            if (bit && !(L->seen & bit)) {
                L->seen |= bit;
                if (status) *slot = status;
            }
        }
        line = next;
    }
}

/* One FAIL line at most; returns 3 on a bad lock, 0 when all four match. */
static int check(const struct lock *L) {
    if (!L->tracer) { fprintf(stderr, "FAIL SHAPE tracer missing\n"); return 3; }
    if (strcmp(L->tracer, LOCK_ENGINE)) {
        fprintf(stderr, "FAIL tracer \"%s\" want \"%s\"\n", L->tracer, LOCK_ENGINE);
        return 3;
    }
    if (!L->flash) { fprintf(stderr, "FAIL SHAPE flash missing\n"); return 3; }
    if (strcmp(L->flash, LOCK_ENGINE)) {
        fprintf(stderr, "FAIL flash \"%s\" want \"%s\"\n", L->flash, LOCK_ENGINE);
        return 3;
    }
    if (!L->hurt) { fprintf(stderr, "FAIL SHAPE hurt missing\n"); return 3; }
    if (strcmp(L->hurt, LOCK_ENGINE)) {
        fprintf(stderr, "FAIL hurt \"%s\" want \"%s\"\n", L->hurt, LOCK_ENGINE);
        return 3;
    }
    if (!L->pool) { fprintf(stderr, "FAIL SHAPE pool missing\n"); return 3; }
    if (strcmp(L->pool, LOCK_ENGINE)) {
        fprintf(stderr, "FAIL pool \"%s\" want \"%s\"\n", L->pool, LOCK_ENGINE);
        return 3;
    }
    return 0;
}

int main(int argc, char **argv) {
    char *buf = NULL;
    struct lock L;
    int status;

    if (argc != 2) {
        fprintf(stderr, "usage: effect_lock_op <shapes.pdl>\n");
        return 2;
    }
    if (load_file(argv[1], &buf)) return 2;
    scan(buf, &L);
    if (L.shapes == 0) {
        fprintf(stderr, "effect_lock_op: %s has no SHAPE rows\n", argv[1]);
        free(buf);
        return 2;
    }
    status = check(&L);
    if (status == 0) {
        printf("tracer=%s flash=%s hurt=%s pool=%s\n",
               L.tracer, L.flash, L.hurt, L.pool);
    }
    free(buf);
    return status;
}
