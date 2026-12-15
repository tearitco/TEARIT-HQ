/* hero_place_op - copy the player cell from a hangar projection onto the board hero file.
 * Usage: hero_place_op <play_state.txt> <hero state.txt>
 * Input: the projection and the hero file are key=value text lines; the projection carries
 *        status, pos_x, pos_y. A blank line is skipped by the scan, never a stop.
 * Output: the hero file is rewritten atomically (write <file>.tmp, rename onto <file>): the
 *         pos_x / pos_y lines get new numbers, every other line survives byte for byte, and
 *         missing pos lines are appended at the end. stdout prints exactly placed=<x>,<y>.
 * Exit: 0 ok | 2 usage or unreadable file | 3 not alive or missing pos | 6 write failed.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o hero_place_op hero_place_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

struct projection {
    char status[128];
    char pos_x[64];
    char pos_y[64];
    int has_status;
    int has_x;
    int has_y;
};

static void copy_trimmed(char *dst, size_t cap, const char *begin, const char *end) {
    while (end > begin && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n'))
        end--;
    size_t n = (size_t)(end - begin);
    if (n >= cap) n = cap - 1;
    memcpy(dst, begin, n);
    dst[n] = '\0';
}

static int key_is(const char *key, size_t klen, const char *want) {
    return klen == strlen(want) && memcmp(key, want, klen) == 0;
}

static int load_projection(const char *path, struct projection *p) {
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "hero_place_op: cannot read %s\n", path);
        return 0;
    }
    char *line = NULL;
    size_t cap = 0;
    while (getline(&line, &cap, f) != -1) {
        char *s = line;
        while (*s == ' ' || *s == '\t') s++;
        if (*s == '\0' || *s == '\n' || *s == '\r' || *s == '#') continue;
        char *eq = strchr(s, '=');
        if (!eq) continue;
        char *ke = eq;
        while (ke > s && (ke[-1] == ' ' || ke[-1] == '\t')) ke--;
        size_t klen = (size_t)(ke - s);
        char *vb = eq + 1;
        while (*vb == ' ' || *vb == '\t') vb++;
        char *ve = vb + strlen(vb);
        if (key_is(s, klen, "status")) {
            copy_trimmed(p->status, sizeof p->status, vb, ve);
            p->has_status = 1;
        } else if (key_is(s, klen, "pos_x")) {
            copy_trimmed(p->pos_x, sizeof p->pos_x, vb, ve);
            p->has_x = 1;
        } else if (key_is(s, klen, "pos_y")) {
            copy_trimmed(p->pos_y, sizeof p->pos_y, vb, ve);
            p->has_y = 1;
        }
    }
    free(line);
    fclose(f);
    return 1;
}

static int parse_coord(const char *s, long *out) {
    char *end = NULL;
    long v = strtol(s, &end, 10);
    if (end == s || *end != '\0') return 0;
    *out = v;
    return 1;
}

/* Replace the value token of a pos line, keeping everything around it. */
static void emit_replaced(FILE *out, const char *line, size_t len, long v) {
    const char *end = line + len;
    const char *eq = strchr(line, '=');
    const char *p = eq + 1;
    while (p < end && (*p == ' ' || *p == '\t')) p++;
    const char *tail = p;
    while (tail < end && *tail != '\n' && *tail != '\r' && *tail != ' ' && *tail != '\t') tail++;
    fwrite(line, 1, (size_t)(p - line), out);
    fprintf(out, "%ld", v);
    fwrite(tail, 1, (size_t)(end - tail), out);
}

static int place(const char *hero, long x, long y) {
    FILE *in = fopen(hero, "r");
    if (!in) {
        fprintf(stderr, "hero_place_op: cannot read %s\n", hero);
        return 2;
    }
    size_t n = strlen(hero);
    char *tmp = malloc(n + sizeof ".tmp");
    if (!tmp) {
        fclose(in);
        fprintf(stderr, "hero_place_op: out of memory\n");
        return 6;
    }
    memcpy(tmp, hero, n);
    memcpy(tmp + n, ".tmp", sizeof ".tmp");
    FILE *out = fopen(tmp, "w");
    if (!out) {
        fclose(in);
        fprintf(stderr, "hero_place_op: cannot write %s\n", tmp);
        free(tmp);
        return 6;
    }
    char *line = NULL;
    size_t cap = 0;
    ssize_t len;
    int had_x = 0, had_y = 0, last_nl = 1;
    while ((len = getline(&line, &cap, in)) != -1) {
        char *s = line;
        while (*s == ' ' || *s == '\t') s++;
        char *eq = strchr(s, '=');
        int is_x = 0, is_y = 0;
        if (eq) {
            char *ke = eq;
            while (ke > s && (ke[-1] == ' ' || ke[-1] == '\t')) ke--;
            size_t klen = (size_t)(ke - s);
            is_x = key_is(s, klen, "pos_x");
            is_y = key_is(s, klen, "pos_y");
        }
        if (is_x) {
            emit_replaced(out, line, (size_t)len, x);
            had_x = 1;
        } else if (is_y) {
            emit_replaced(out, line, (size_t)len, y);
            had_y = 1;
        } else {
            fwrite(line, 1, (size_t)len, out);
        }
        last_nl = len > 0 && line[len - 1] == '\n';
    }
    if (!had_x || !had_y) {
        if (!last_nl) fputc('\n', out);
        if (!had_x) fprintf(out, "pos_x=%ld\n", x);
        if (!had_y) fprintf(out, "pos_y=%ld\n", y);
    }
    free(line);
    int bad = fclose(in) != 0;
    bad |= fclose(out) != 0;
    if (bad || rename(tmp, hero) != 0) {
        remove(tmp);
        free(tmp);
        fprintf(stderr, "hero_place_op: cannot write %s\n", hero);
        return 6;
    }
    free(tmp);
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: hero_place_op <play_state.txt> <hero state.txt>\n");
        return 2;
    }
    struct projection p;
    memset(&p, 0, sizeof p);
    if (!load_projection(argv[1], &p)) return 2;
    if (!p.has_status || strcmp(p.status, "alive") != 0) {
        fprintf(stderr, "FAIL status \"%s\" want \"alive\"\n", p.has_status ? p.status : "");
        return 3;
    }
    if (!p.has_x || !p.has_y || p.pos_x[0] == '\0' || p.pos_y[0] == '\0') {
        fprintf(stderr, "FAIL pos missing\n");
        return 3;
    }
    long x, y;
    if (!parse_coord(p.pos_x, &x) || !parse_coord(p.pos_y, &y)) {
        fprintf(stderr, "hero_place_op: bad pos\n");
        return 2;
    }
    int rc = place(argv[2], x, y);
    if (rc != 0) return rc;
    printf("placed=%ld,%ld\n", x, y);
    return 0;
}
