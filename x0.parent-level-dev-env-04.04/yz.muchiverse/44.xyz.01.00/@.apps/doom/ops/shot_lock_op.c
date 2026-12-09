/* shot_lock_op - lock the three shot RULE values (ammo_per_shot, imp_sight,
 * imp_attack_range) by text. A future edit that moves one of them must fail
 * this program. It does not fire a shot and it does not write the file.
 *   shot_lock_op <rules.pdl>
 * Input:  one PDL rules file (lines of KIND | field | field ...; '#' lines are
 *         comments; fields are trimmed; blank lines are skipped). The rows it
 *         locks are:
 *           RULE | ammo_per_shot    | value
 *           RULE | imp_sight        | value
 *           RULE | imp_attack_range | value
 *         Lines of any other KIND are ignored. The first row of each key is kept.
 * Output: stdout one line on success:
 *           ammo=1 sight=8 reach=1
 * Exit:   0 ok
 *         | 2 usage, an unreadable input file, or no RULE rows (stdout empty)
 *         | 3 one of the three values differs or its row is missing
 *           (stdout empty, one FAIL line on stderr)
 * Build:  gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o shot_lock_op shot_lock_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct want {
    const char *key;    /* RULE key, e.g. "ammo_per_shot" */
    const char *name;   /* short name used in stdout, e.g. "ammo" */
    const char *value;  /* the locked value */
};

static const struct want WANT[3] = {
    { "ammo_per_shot",    "ammo",  "1" },
    { "imp_sight",        "sight", "8" },
    { "imp_attack_range", "reach", "1" }
};

struct rule {
    const char *value;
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
        fprintf(stderr, "shot_lock_op: cannot read %s\n", path);
        return -1;
    }
    if (fseek(in, 0, SEEK_END) != 0 || (sz = ftell(in)) < 0 || fseek(in, 0, SEEK_SET) != 0) {
        fclose(in);
        fprintf(stderr, "shot_lock_op: cannot read %s\n", path);
        return -1;
    }
    buf = malloc((size_t)sz + 1);
    if (!buf) {
        fclose(in);
        fprintf(stderr, "shot_lock_op: out of memory\n");
        return -1;
    }
    n = fread(buf, 1, (size_t)sz, in);
    if (ferror(in) || n != (size_t)sz) {
        free(buf);
        fclose(in);
        fprintf(stderr, "shot_lock_op: cannot read %s\n", path);
        return -1;
    }
    fclose(in);
    buf[n] = '\0';
    *out = buf;
    return 0;
}

/* Scan buf in place ('\n' and '|' become '\0'); return the RULE row count.
 * A blank line is just an empty first field, so it never stops the scan. */
static unsigned long scan(char *buf, struct rule R[3]) {
    char *line = buf;
    unsigned long rows = 0;
    int i, k;

    for (i = 0; i < 3; i++) { R[i].found = 0; R[i].value = NULL; }
    while (line) {
        char *next = strchr(line, '\n');
        char *fld[4] = { NULL, NULL, NULL, NULL };
        char *rest, *f;
        int n = 0;
        if (next) { *next = '\0'; next++; }
        rest = line;
        while ((f = field(&rest))) {
            if (n < 4) fld[n] = f;
            n++;
        }
        if (fld[0] && fld[0][0] != '#' && strcmp(fld[0], "RULE") == 0) {
            rows++;
            for (k = 0; k < 3; k++) {
                if (R[k].found || !fld[1] || strcmp(fld[1], WANT[k].key)) continue;
                if (fld[2]) { R[k].found = 1; R[k].value = fld[2]; }
            }
        }
        line = next;
    }
    return rows;
}

/* One FAIL line at most; returns 3 on a bad lock, 0 when all three match. */
static int check(const struct rule R[3]) {
    int k;
    for (k = 0; k < 3; k++) {
        if (!R[k].found) {
            fprintf(stderr, "FAIL %s missing\n", WANT[k].key);
            return 3;
        }
        if (strcmp(R[k].value, WANT[k].value)) {
            fprintf(stderr, "FAIL %s \"%s\" want \"%s\"\n",
                    WANT[k].key, R[k].value, WANT[k].value);
            return 3;
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    char *buf = NULL;
    struct rule R[3];
    int status;

    if (argc != 2) {
        fprintf(stderr, "usage: shot_lock_op <rules.pdl>\n");
        return 2;
    }
    if (load_file(argv[1], &buf)) return 2;
    if (scan(buf, R) == 0) {
        fprintf(stderr, "shot_lock_op: %s has no RULE rows\n", argv[1]);
        free(buf);
        return 2;
    }
    status = check(R);
    if (status == 0) {
        printf("%s=%s %s=%s %s=%s\n",
               WANT[0].name, R[0].value,
               WANT[1].name, R[1].value,
               WANT[2].name, R[2].value);
    }
    free(buf);
    return status;
}
