/* sprite_match_op - check the Doom pistol sprite against rmmc SPRITE pistol22 by TEXT, row by row.
 * A future edit that changes one pixel must fail this program.
 *   sprite_match_op <doom_sprite.pdl> <rmmc_sprites.pdl>
 * Input:  SPRITE | name  followed by  ROW | <pixel letters>  lines
 *         (fields split on '|', trimmed; '.' is an empty pixel; '#' lines are comments).
 *         Only SPRITE pistol in the first file and SPRITE pistol22 in the second are
 *         read; each sprite stops at the next SPRITE line.
 * Output: stdout one line on success: rows=16 width=16 match=1
 * Exit:   0 ok
 *         | 2 usage or an unreadable input file (stdout empty)
 *         | 3 a sprite name is missing, the row count is not 16, a row is not 16
 *           letters, or a row text differs (stdout empty, one FAIL line on stderr)
 * Build:  gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o sprite_match_op sprite_match_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ROWS_WANT 16
#define WIDTH_WANT 16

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

typedef struct {
    char **rows;
    size_t n;
    size_t cap;
    int found;
} sprite_t;

static int sprite_add(sprite_t *s, const char *text) {
    char *copy;
    size_t len;
    if (s->n == s->cap) {
        size_t nc = s->cap ? s->cap * 2 : ROWS_WANT;
        char **nr = realloc(s->rows, nc * sizeof *nr);
        if (!nr) return -1;
        s->rows = nr;
        s->cap = nc;
    }
    len = strlen(text);
    copy = malloc(len + 1);
    if (!copy) return -1;
    memcpy(copy, text, len + 1);
    s->rows[s->n++] = copy;
    return 0;
}

static void sprite_free(sprite_t *s) {
    size_t i;
    for (i = 0; i < s->n; i++) free(s->rows[i]);
    free(s->rows);
    s->rows = NULL;
    s->n = 0;
    s->cap = 0;
}

/* 0 ok, -1 unreadable file, -2 out of memory */
static int load_sprite(const char *path, const char *want, sprite_t *out) {
    FILE *in = fopen(path, "r");
    char *line = NULL;
    size_t cap = 0;
    int inside = 0, rc = 0;
    if (!in) {
        fprintf(stderr, "sprite_match_op: cannot read %s\n", path);
        return -1;
    }
    while (getline(&line, &cap, in) >= 0) {
        char *t = trim(line), *rest, *f, *kind = NULL, *val = NULL;
        int i = 0;
        if (*t == '#') continue;
        rest = t;
        while ((f = field(&rest))) {
            if (i == 0) kind = f;
            else if (i == 1) { val = f; break; }
            i++;
        }
        if (!kind) continue;
        if (!strcmp(kind, "SPRITE")) {
            if (inside) break;
            if (val && !strcmp(val, want)) { inside = 1; out->found = 1; }
        } else if (inside && !strcmp(kind, "ROW")) {
            if (val && sprite_add(out, val)) { rc = -2; break; }
        }
    }
    free(line);
    fclose(in);
    return rc;
}

int main(int argc, char **argv) {
    sprite_t doom = {0}, rmmc = {0};
    size_t i;
    int rc, status = 0;
    if (argc != 3) {
        fprintf(stderr, "usage: sprite_match_op <doom_sprite.pdl> <rmmc_sprites.pdl>\n");
        return 2;
    }
    rc = load_sprite(argv[1], "pistol", &doom);
    if (rc == 0) rc = load_sprite(argv[2], "pistol22", &rmmc);
    if (rc) {
        if (rc == -2) fprintf(stderr, "sprite_match_op: out of memory\n");
        sprite_free(&doom);
        sprite_free(&rmmc);
        return 2;
    }
    if (!doom.found || !rmmc.found) {
        fprintf(stderr, "FAIL missing SPRITE %s\n", !doom.found ? "pistol" : "pistol22");
        status = 3;
    } else if (doom.n != (size_t)ROWS_WANT || rmmc.n != (size_t)ROWS_WANT) {
        fprintf(stderr, "FAIL rows pistol=%zu pistol22=%zu want %d\n", doom.n, rmmc.n, ROWS_WANT);
        status = 3;
    } else {
        for (i = 0; i < (size_t)ROWS_WANT; i++) {
            if (strlen(doom.rows[i]) != (size_t)WIDTH_WANT) {
                fprintf(stderr, "FAIL pistol row %zu width=%zu want %d\n",
                        i + 1, strlen(doom.rows[i]), WIDTH_WANT);
                status = 3;
                break;
            }
            if (strlen(rmmc.rows[i]) != (size_t)WIDTH_WANT) {
                fprintf(stderr, "FAIL pistol22 row %zu width=%zu want %d\n",
                        i + 1, strlen(rmmc.rows[i]), WIDTH_WANT);
                status = 3;
                break;
            }
            if (strcmp(doom.rows[i], rmmc.rows[i])) {
                fprintf(stderr, "FAIL row %zu \"%s\" want \"%s\"\n",
                        i + 1, doom.rows[i], rmmc.rows[i]);
                status = 3;
                break;
            }
        }
    }
    if (!status) printf("rows=16 width=16 match=1\n");
    sprite_free(&doom);
    sprite_free(&rmmc);
    return status;
}
