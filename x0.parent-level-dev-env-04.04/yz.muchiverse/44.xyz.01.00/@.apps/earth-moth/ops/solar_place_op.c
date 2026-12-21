/* solar_place_op.c - puts the Sun and the planets on the `solar` page, next to Earth (owner 2026-12-21: "planets should stay on same page as earth", "add sun in the right place, the other planets (dont worry about lore)", "a black ball for the black hole", "metal sun near Venus").
 *
 *   solar_place_op <book dir> place          write <book>/<book>-pchq/pieces/system/maps/<book>/solar/events.txt from <book>/system.pdl
 *   solar_place_op <book dir> list           print `id x y` for every body (the cells the jumps use)
 *
 * <book>/system.pdl:
 *   SYSTEM | page | <page id> | <width>            the flat page (solar, 256 x 256 cells)
 *   SYSTEM | sun | <x> | <y>                       the Sun's cell (the centre)
 *   SYSTEM | scale | <cells per AU-unit> | <exponent>    distance on the page r = scale * au^exponent (compressed, NOT to scale: a straight scale puts Neptune 30 AU out)
 *   BODY | id | au | angle degrees | r | g | b | size | label       a body at radius r(au) from the Sun, angle counter-clockwise from +x (screen up is +angle), a size x size cluster of blocks of colour r g b
 *   FIXED | id | x | y | r | g | b | size | label                  a body at a fixed cell (the black ball: its real distance is 2.5e20 m, far off any page)
 *   NEAR | id | of | dx | dy | r | g | b | size | label            a body beside another body (the metal sun beside Venus)
 * Block rows are `x y r g b block 0 2 1` (the same row the page already used for Earth). Cluster = size x size cells whose top-left cell is (x - size/2, y - size/2).
 * Earth at au 1 and angle 225 lands on the existing cell 94,94 (sun 128,128, scale 48): the page stays what it was plus its neighbours.
 * Exit: 0 ok; 2 usage; 3 a row is invalid or a body falls off the page; 4 system.pdl or the page folder missing; 5 write failed.
 * Judge: jobs/solar_place_judge.txt. Not built: real orbits over time, sizes in proportion, moons, the Mothra base on each body.
 * Build: gcc -std=gnu11 -O2 -Wall -Wextra -o ops/+x/solar_place_op.+x ops/solar_place_op.c -lm */
#define _GNU_SOURCE
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXB 64
#define PB 4400

typedef struct {
    char id[40], of[40], label[80];
    int x, y, r, g, b, size;
} Body;

static Body bodies[MAXB];
static int nb;
static int sunx = 128, suny = 128, width = 256;
static double scale = 48.0, expo = 0.3;
static char page[64] = "solar";

static int field(char **p, char *out, size_t cap) {
    char *s = *p;
    while (*s == ' ') {
        s++;
    }
    char *e = strchr(s, '|');
    size_t n = e ? (size_t)(e - s) : strlen(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\n' || s[n - 1] == '\r')) {
        n--;
    }
    if (n >= cap) {
        return 0;
    }
    memcpy(out, s, n);
    out[n] = 0;
    *p = e ? e + 1 : s + strlen(s);
    return 1;
}
static int num(const char *s, double *v) {
    char *e;
    *v = strtod(s, &e);
    return s[0] && !*e;
}
static int idok(const char *s) {
    size_t n = strlen(s);
    if (!n || n > 30) {
        return 0;
    }
    for (; *s; s++) {
        if (!isalnum((unsigned char)*s) && *s != '_' && *s != '-') {
            return 0;
        }
    }
    return 1;
}
static Body *find(const char *id) {
    for (int i = 0; i < nb; i++) {
        if (!strcmp(bodies[i].id, id)) {
            return &bodies[i];
        }
    }
    return NULL;
}

static int load(const char *dir) {
    char path[PB], ln[600];
    snprintf(path, sizeof path, "%s/system.pdl", dir);
    FILE *f = fopen(path, "r");
    if (!f) {
        return 4;
    }
    while (fgets(ln, sizeof ln, f)) {
        char *p = ln, tag[16], a[80], b[80], c[80], d[80], e[80], g[80], h[80], i[80], j[80];
        double v[8];
        if (ln[0] == '#' || !field(&p, tag, sizeof tag)) {
            continue;
        }
        if (!strcmp(tag, "SYSTEM")) {
            if (!field(&p, a, sizeof a) || !field(&p, b, sizeof b)) {
                fclose(f);
                return 3;
            }
            if (!strcmp(a, "page")) {
                if (!idok(b) || !field(&p, c, sizeof c) || !num(c, &v[0]) || v[0] < 16 || v[0] > 4096) {
                    fclose(f);
                    return 3;
                }
                snprintf(page, sizeof page, "%s", b);
                width = (int)v[0];
            } else if (!strcmp(a, "sun")) {
                if (!field(&p, c, sizeof c) || !num(b, &v[0]) || !num(c, &v[1])) {
                    fclose(f);
                    return 3;
                }
                sunx = (int)v[0];
                suny = (int)v[1];
            } else if (!strcmp(a, "scale")) {
                if (!field(&p, c, sizeof c) || !num(b, &v[0]) || !num(c, &v[1]) || v[0] <= 0 || v[1] <= 0 || v[1] > 2) {
                    fclose(f);
                    return 3;
                }
                scale = v[0];
                expo = v[1];
            } else {
                fclose(f);
                return 3;
            }
            continue;
        }
        int kind = !strcmp(tag, "BODY") ? 1 : !strcmp(tag, "FIXED") ? 2 : !strcmp(tag, "NEAR") ? 3 : 0;
        if (!kind) {
            continue;
        }
        if (nb >= MAXB) {
            fclose(f);
            return 3;
        }
        Body *bd = &bodies[nb];
        memset(bd, 0, sizeof *bd);
        if (!field(&p, a, sizeof a) || !idok(a) || find(a)) {
            fclose(f);
            return 3;
        }
        snprintf(bd->id, sizeof bd->id, "%s", a);
        double x = 0, y = 0;
        if (kind == 1) {
            double au, ang;
            if (!field(&p, b, sizeof b) || !field(&p, c, sizeof c) || !num(b, &au) || !num(c, &ang) || au <= 0 || au > 1e5) {
                fclose(f);
                return 3;
            }
            double r = scale * pow(au, expo);
            x = sunx + r * cos(ang * M_PI / 180.0);
            y = suny - r * sin(ang * M_PI / 180.0);
        } else if (kind == 2) {
            if (!field(&p, b, sizeof b) || !field(&p, c, sizeof c) || !num(b, &x) || !num(c, &y)) {
                fclose(f);
                return 3;
            }
        } else {
            double dx, dy;
            if (!field(&p, b, sizeof b) || !field(&p, c, sizeof c) || !field(&p, d, sizeof d) || !num(c, &dx) || !num(d, &dy)) {
                fclose(f);
                return 3;
            }
            Body *of = find(b);
            if (!of) {
                fclose(f);
                return 3;
            }
            snprintf(bd->of, sizeof bd->of, "%s", b);
            x = of->x + dx;
            y = of->y + dy;
        }
        if (!field(&p, e, sizeof e) || !field(&p, g, sizeof g) || !field(&p, h, sizeof h) || !field(&p, i, sizeof i) || !num(e, &v[0]) || !num(g, &v[1]) || !num(h, &v[2]) || !num(i, &v[3]) || v[0] < 0 || v[0] > 255 || v[1] < 0 || v[1] > 255 || v[2] < 0 || v[2] > 255 || v[3] < 1 || v[3] > 9) {
            fclose(f);
            return 3;
        }
        j[0] = 0;
        field(&p, j, sizeof j);
        bd->x = (int)floor(x + 0.5);
        bd->y = (int)floor(y + 0.5);
        bd->r = (int)v[0];
        bd->g = (int)v[1];
        bd->b = (int)v[2];
        bd->size = (int)v[3];
        snprintf(bd->label, sizeof bd->label, "%s", j);
        int half = bd->size / 2;
        if (bd->x - half < 0 || bd->y - half < 0 || bd->x - half + bd->size > width || bd->y - half + bd->size > width) {
            fprintf(stderr, "solar_place_op: %s falls off the page (cell %d,%d)\n", bd->id, bd->x, bd->y);
            fclose(f);
            return 3;
        }
        nb++;
    }
    fclose(f);
    return nb ? 0 : 3;
}

int main(int argc, char **argv) {
    if (argc != 3 || (strcmp(argv[2], "place") && strcmp(argv[2], "list"))) {
        fprintf(stderr, "usage: solar_place_op <book dir> place|list\n");
        return 2;
    }
    int rc = load(argv[1]);
    if (rc) {
        fprintf(stderr, "solar_place_op: system.pdl %s\n", rc == 4 ? "missing" : "invalid");
        return rc;
    }
    if (!strcmp(argv[2], "list")) {
        for (int i = 0; i < nb; i++) {
            printf("%s %d %d\n", bodies[i].id, bodies[i].x, bodies[i].y);
        }
        return 0;
    }
    const char *book = strrchr(argv[1], '/') ? strrchr(argv[1], '/') + 1 : argv[1];
    char dir[PB], path[PB], tmp[PB];
    snprintf(dir, sizeof dir, "%s/%s-pchq/pieces/system/maps/%s/%s", argv[1], book, book, page);
    snprintf(path, sizeof path, "%s/events.txt", dir);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) {
        fprintf(stderr, "solar_place_op: page folder missing\n");
        return 4;
    }
    int n = 0;
    for (int i = 0; i < nb; i++) {
        Body *b = &bodies[i];
        int half = b->size / 2;
        for (int dy = 0; dy < b->size; dy++) {
            for (int dx = 0; dx < b->size; dx++) {
                fprintf(f, "%d %d %d %d %d block 0 2 1\n", b->x - half + dx, b->y - half + dy, b->r, b->g, b->b);
                n++;
            }
        }
    }
    if (fclose(f) != 0 || rename(tmp, path) != 0) {
        remove(tmp);
        return 5;
    }
    printf("placed %d bodies, %d blocks on %s\n", nb, n, page);
    return 0;
}
