/* rules_lock_op - lock six hangar rule facts by text.
 * A future edit that changes pistol damage, shot range, melee damage, the
 * solid glyph, the red door or the clip amount must fail this program.
 *   rules_lock_op <rules.pdl>
 * Input:  one PDL rules file (lines of KIND | field | field ...; '#' lines are
 *         comments; fields are trimmed). A RULE row has the name in field 2
 *         and the value in field 3. A DOOR row has the id in field 2 and the
 *         key colour in field 5. A PICKUP row has the id in field 2 and the
 *         amount in field 6. Lines of any other KIND are ignored.
 * Output: stdout one line on success:
 *           solid=W damage=10 range=8 melee=2 door=red clip=10
 * Exit:   0 ok
 *         | 2 usage, an unreadable input file, or no RULE rows (stdout empty)
 *         | 3 one of the six texts differs or its named row is missing
 *           (stdout empty, one FAIL line on stderr)
 * Build:  gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o rules_lock_op rules_lock_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOCK_SOLID  "W"
#define LOCK_DAMAGE "10"
#define LOCK_RANGE  "8"
#define LOCK_MELEE  "2"
#define LOCK_DOOR   "red"
#define LOCK_CLIP   "10"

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
        fprintf(stderr, "rules_lock_op: cannot read %s\n", path);
        return -1;
    }
    if (fseek(in, 0, SEEK_END) != 0 || (sz = ftell(in)) < 0 || fseek(in, 0, SEEK_SET) != 0) {
        fclose(in);
        fprintf(stderr, "rules_lock_op: cannot read %s\n", path);
        return -1;
    }
    buf = malloc((size_t)sz + 1);
    if (!buf) {
        fclose(in);
        fprintf(stderr, "rules_lock_op: out of memory\n");
        return -1;
    }
    n = fread(buf, 1, (size_t)sz, in);
    if (ferror(in) || n != (size_t)sz) {
        free(buf);
        fclose(in);
        fprintf(stderr, "rules_lock_op: cannot read %s\n", path);
        return -1;
    }
    fclose(in);
    buf[n] = '\0';
    *out = buf;
    return 0;
}

struct lock {
    const char *solid, *damage, *range, *melee, *door, *clip;
    unsigned long rules;
};

static void keep(const char **slot, const char *value) {
    if (!*slot) *slot = value;
}

/* Fill L from buf (modified in place: lines and fields are split on '\n' and '|'). */
static void scan(char *buf, struct lock *L) {
    char *line = buf;
    memset(L, 0, sizeof *L);
    while (line && *line) {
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
        if (fld[0] && !strcmp(fld[0], "RULE")) {
            L->rules++;
            if (fld[1] && fld[2]) {
                if (!strcmp(fld[1], "solid")) keep(&L->solid, fld[2]);
                else if (!strcmp(fld[1], "pistol_damage")) keep(&L->damage, fld[2]);
                else if (!strcmp(fld[1], "shot_range")) keep(&L->range, fld[2]);
                else if (!strcmp(fld[1], "melee_damage")) keep(&L->melee, fld[2]);
            }
        } else if (fld[0] && !strcmp(fld[0], "DOOR")) {
            if (fld[1] && fld[4] && !strcmp(fld[1], "red1")) keep(&L->door, fld[4]);
        } else if (fld[0] && !strcmp(fld[0], "PICKUP")) {
            if (fld[1] && fld[5] && !strcmp(fld[1], "clip")) keep(&L->clip, fld[5]);
        }
        line = next;
    }
}

/* One FAIL line at most; returns 3 on a bad lock, 0 when all six match. */
static int check(const struct lock *L) {
    if (!L->solid)  { fprintf(stderr, "FAIL RULE solid missing\n"); return 3; }
    if (strcmp(L->solid, LOCK_SOLID)) {
        fprintf(stderr, "FAIL solid \"%s\" want \"%s\"\n", L->solid, LOCK_SOLID);
        return 3;
    }
    if (!L->damage) { fprintf(stderr, "FAIL RULE pistol_damage missing\n"); return 3; }
    if (strcmp(L->damage, LOCK_DAMAGE)) {
        fprintf(stderr, "FAIL pistol_damage \"%s\" want \"%s\"\n", L->damage, LOCK_DAMAGE);
        return 3;
    }
    if (!L->range)  { fprintf(stderr, "FAIL RULE shot_range missing\n"); return 3; }
    if (strcmp(L->range, LOCK_RANGE)) {
        fprintf(stderr, "FAIL shot_range \"%s\" want \"%s\"\n", L->range, LOCK_RANGE);
        return 3;
    }
    if (!L->melee)  { fprintf(stderr, "FAIL RULE melee_damage missing\n"); return 3; }
    if (strcmp(L->melee, LOCK_MELEE)) {
        fprintf(stderr, "FAIL melee_damage \"%s\" want \"%s\"\n", L->melee, LOCK_MELEE);
        return 3;
    }
    if (!L->door)   { fprintf(stderr, "FAIL DOOR red1 missing\n"); return 3; }
    if (strcmp(L->door, LOCK_DOOR)) {
        fprintf(stderr, "FAIL door red1 \"%s\" want \"%s\"\n", L->door, LOCK_DOOR);
        return 3;
    }
    if (!L->clip)   { fprintf(stderr, "FAIL PICKUP clip missing\n"); return 3; }
    if (strcmp(L->clip, LOCK_CLIP)) {
        fprintf(stderr, "FAIL clip \"%s\" want \"%s\"\n", L->clip, LOCK_CLIP);
        return 3;
    }
    return 0;
}

int main(int argc, char **argv) {
    char *buf = NULL;
    struct lock L;
    int status;

    if (argc != 2) {
        fprintf(stderr, "usage: rules_lock_op <rules.pdl>\n");
        return 2;
    }
    if (load_file(argv[1], &buf)) return 2;
    scan(buf, &L);
    if (L.rules == 0) {
        fprintf(stderr, "rules_lock_op: %s has no RULE rows\n", argv[1]);
        free(buf);
        return 2;
    }
    status = check(&L);
    if (status == 0) {
        printf("solid=%s damage=%s range=%s melee=%s door=%s clip=%s\n",
               L.solid, L.damage, L.range, L.melee, L.door, L.clip);
    }
    free(buf);
    return status;
}
