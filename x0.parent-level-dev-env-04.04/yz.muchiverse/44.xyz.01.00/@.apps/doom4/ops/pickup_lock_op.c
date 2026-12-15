/* pickup_lock_op - lock the four hangar pickup facts by text.
 * A future edit that moves a pickup cell or changes its kind must fail this
 * program. It does not give the player an item and it does not write the file.
 *   pickup_lock_op <rules.pdl>
 * Input:  one PDL rules file (lines of KIND | field | field ...; '#' lines are
 *         comments; fields are trimmed). A PICKUP row has the id in field 2,
 *         x in field 3, y in field 4 and the kind in field 5. Lines of any
 *         other KIND are ignored. The first row of each id is kept.
 * Output: stdout one line on success:
 *           key=9,64,key clip=8,64,ammo suit=7,64,armor stim=10,64,hp
 * Exit:   0 ok
 *         | 2 usage, an unreadable input file, or no PICKUP rows (stdout empty)
 *         | 3 one of the four pickups differs or its row is missing
 *           (stdout empty, one FAIL line on stderr)
 * Build:  gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o pickup_lock_op pickup_lock_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct want {
    const char *id, *label, *x, *y, *kind;
};

static const struct want WANT[4] = {
    { "red",  "key",  "9",  "64", "key"   },
    { "clip", "clip", "8",  "64", "ammo"  },
    { "suit", "suit", "7",  "64", "armor" },
    { "stim", "stim", "10", "64", "hp"    }
};

struct pickup {
    const char *x, *y, *kind;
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
        fprintf(stderr, "pickup_lock_op: cannot read %s\n", path);
        return -1;
    }
    if (fseek(in, 0, SEEK_END) != 0 || (sz = ftell(in)) < 0 || fseek(in, 0, SEEK_SET) != 0) {
        fclose(in);
        fprintf(stderr, "pickup_lock_op: cannot read %s\n", path);
        return -1;
    }
    buf = malloc((size_t)sz + 1);
    if (!buf) {
        fclose(in);
        fprintf(stderr, "pickup_lock_op: out of memory\n");
        return -1;
    }
    n = fread(buf, 1, (size_t)sz, in);
    if (ferror(in) || n != (size_t)sz) {
        free(buf);
        fclose(in);
        fprintf(stderr, "pickup_lock_op: cannot read %s\n", path);
        return -1;
    }
    fclose(in);
    buf[n] = '\0';
    *out = buf;
    return 0;
}

/* Scan buf in place ('\n' and '|' become '\0'); return the PICKUP row count. */
static unsigned long scan(char *buf, struct pickup P[4]) {
    char *line = buf;
    unsigned long rows = 0;
    int i;

    for (i = 0; i < 4; i++) { P[i].found = 0; P[i].x = P[i].y = P[i].kind = NULL; }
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
            if (!strcmp(fld[0], "PICKUP")) {
                rows++;
                if (fld[1] && fld[2] && fld[3] && fld[4]) {
                    for (i = 0; i < 4; i++)
                        if (!P[i].found && !strcmp(fld[1], WANT[i].id)) {
                            P[i].found = 1;
                            P[i].x = fld[2];
                            P[i].y = fld[3];
                            P[i].kind = fld[4];
                        }
                }
            }
        }
        line = next;
    }
    return rows;
}

/* One FAIL line at most; returns 3 on a bad lock, 0 when all four match. */
static int check(const struct pickup P[4]) {
    int i;
    for (i = 0; i < 4; i++) {
        if (!P[i].found) {
            fprintf(stderr, "FAIL PICKUP %s missing\n", WANT[i].id);
            return 3;
        }
        if (strcmp(P[i].x, WANT[i].x) || strcmp(P[i].y, WANT[i].y) || strcmp(P[i].kind, WANT[i].kind)) {
            fprintf(stderr, "FAIL %s \"%s,%s,%s\" want \"%s,%s,%s\"\n",
                    WANT[i].id, P[i].x, P[i].y, P[i].kind, WANT[i].x, WANT[i].y, WANT[i].kind);
            return 3;
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    char *buf = NULL;
    struct pickup P[4];
    int status;

    if (argc != 2) {
        fprintf(stderr, "usage: pickup_lock_op <rules.pdl>\n");
        return 2;
    }
    if (load_file(argv[1], &buf)) return 2;
    if (scan(buf, P) == 0) {
        fprintf(stderr, "pickup_lock_op: %s has no PICKUP rows\n", argv[1]);
        free(buf);
        return 2;
    }
    status = check(P);
    if (status == 0) {
        printf("%s=%s,%s,%s %s=%s,%s,%s %s=%s,%s,%s %s=%s,%s,%s\n",
               WANT[0].label, P[0].x, P[0].y, P[0].kind,
               WANT[1].label, P[1].x, P[1].y, P[1].kind,
               WANT[2].label, P[2].x, P[2].y, P[2].kind,
               WANT[3].label, P[3].x, P[3].y, P[3].kind);
    }
    free(buf);
    return status;
}
