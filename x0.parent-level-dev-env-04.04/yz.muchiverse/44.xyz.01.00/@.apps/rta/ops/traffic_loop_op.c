/*
 * traffic_loop_op.c - where scripted cars are on closed axis-aligned road
 * loops at one tick. Pure and deterministic: same input, same output.
 *
 * Usage: traffic_loop_op <traffic.pdl> <tick> <out.tsv>
 *
 * Input rows (pipe separated, fields trimmed, lines starting with '#' and
 * blank lines ignored):
 *   LOOP   | <id> | <x> | <z>                              one per waypoint, in order
 *   CAR    | <id> | <loop id> | <speed> | <offset> | <model> | <driver>
 *   CAMERA | <x> | <z> | <radius>                        optional, at most one
 *
 * Each loop is closed: the last waypoint connects back to the first.
 * Consecutive waypoints must share x or z (axis-aligned, non-zero length).
 *
 * Output (<out>.tmp then renamed to <out>):
 *   # id<TAB>x<TAB>z<TAB>heading<TAB>dist<TAB>in_view<TAB>model<TAB>driver
 *   one TAB line per CAR in file order; x, z, dist with 3 decimals.
 *
 * Exit codes: 0 ok, 2 usage or bad input, 6 write failed.
 * stdout on success: cars=<n> loops=<n>
 */

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LOOPS 8
#define MAX_WP 256
#define MAX_CARS 32
#define MAX_FIELD 128
#define MAX_FIELDS 8

#define EXIT_BAD 2
#define EXIT_WRITE 6

typedef struct {
    double x;
    double z;
} Pt;

typedef struct {
    char id[MAX_FIELD];
    Pt wp[MAX_WP];
    int nwp;
    double seglen[MAX_WP]; /* segment i runs wp[i] -> wp[(i + 1) % nwp] */
    char segdir[MAX_WP];   /* heading letter of segment i: E W S N */
    double total;          /* loop length */
} Loop;

typedef struct {
    char id[MAX_FIELD];
    char loop[MAX_FIELD];
    double speed;
    double offset;
    char model[MAX_FIELD];
    char driver[MAX_FIELD];
} Car;

typedef struct {
    int has;
    double x;
    double z;
    double radius;
} Camera;

typedef struct {
    Loop loops[MAX_LOOPS];
    int nloops;
    Car cars[MAX_CARS];
    int ncars;
    Camera cam;
} World;

static void die(int code, const char *fmt, ...) __attribute__((noreturn));

static void die(int code, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "traffic_loop_op: ");
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
    exit(code);
}

/* Trim ASCII whitespace from both ends, in place. */
static char *trim(char *s) {
    char *e;
    while (*s && isspace((unsigned char)*s))
        s++;
    e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1]))
        *--e = '\0';
    return s;
}

/* Parse a whole string as a finite decimal number. */
static int parse_num(const char *s, double *out) {
    char *end = NULL;
    double v;
    if (s[0] == '\0')
        return 0;
    v = strtod(s, &end);
    if (end == s || *end != '\0' || !isfinite(v))
        return 0;
    *out = v;
    return 1;
}

static double need_num(const char *s, long line, const char *what) {
    double v = 0.0;
    if (!parse_num(s, &v))
        die(EXIT_BAD, "line %ld: %s is not a finite number: '%s'", line, what, s);
    return v;
}

static void set_text(char *dst, const char *src, long line, const char *what) {
    if (strlen(src) >= MAX_FIELD)
        die(EXIT_BAD, "line %ld: %s longer than %d characters", line, what, MAX_FIELD - 1);
    strcpy(dst, src);
}

static int find_loop(const World *w, const char *id) {
    int i;
    for (i = 0; i < w->nloops; i++)
        if (strcmp(w->loops[i].id, id) == 0)
            return i;
    return -1;
}

static void add_loop_row(World *w, const char *id, double x, double z, long line) {
    int li = find_loop(w, id);
    Loop *L;
    if (li < 0) {
        if (w->nloops == MAX_LOOPS)
            die(EXIT_BAD, "line %ld: more than %d loops", line, MAX_LOOPS);
        li = w->nloops++;
        memset(&w->loops[li], 0, sizeof w->loops[li]);
        set_text(w->loops[li].id, id, line, "loop id");
    }
    L = &w->loops[li];
    if (L->nwp == MAX_WP)
        die(EXIT_BAD, "line %ld: loop '%s' has more than %d waypoints", line, id, MAX_WP);
    L->wp[L->nwp].x = x;
    L->wp[L->nwp].z = z;
    L->nwp++;
}

static void load(const char *path, World *w) {
    FILE *f;
    char *line = NULL;
    size_t cap = 0;
    long lineno = 0;

    f = fopen(path, "r");
    if (!f)
        die(EXIT_BAD, "cannot read '%s': %s", path, strerror(errno));

    while (getline(&line, &cap, f) != -1) {
        char *p;
        char *tok;
        char *fld[MAX_FIELDS];
        int nf = 0;

        lineno++;
        p = trim(line);
        if (*p == '\0' || *p == '#')
            continue;

        tok = p;
        for (;;) {
            char *bar = strchr(tok, '|');
            if (nf == MAX_FIELDS)
                die(EXIT_BAD, "line %ld: more than %d fields", lineno, MAX_FIELDS);
            if (!bar) {
                fld[nf++] = trim(tok);
                break;
            }
            *bar = '\0';
            fld[nf++] = trim(tok);
            tok = bar + 1;
        }

        if (strcmp(fld[0], "LOOP") == 0) {
            double x, z;
            if (nf != 4)
                die(EXIT_BAD, "line %ld: LOOP needs 4 fields (LOOP | id | x | z)", lineno);
            if (fld[1][0] == '\0')
                die(EXIT_BAD, "line %ld: LOOP has an empty id", lineno);
            x = need_num(fld[2], lineno, "LOOP x");
            z = need_num(fld[3], lineno, "LOOP z");
            add_loop_row(w, fld[1], x, z, lineno);
        } else if (strcmp(fld[0], "CAR") == 0) {
            Car *c;
            if (nf != 7)
                die(EXIT_BAD, "line %ld: CAR needs 7 fields (CAR | id | loop | speed | offset | model | driver)", lineno);
            if (fld[1][0] == '\0' || fld[2][0] == '\0')
                die(EXIT_BAD, "line %ld: CAR needs a car id and a loop id", lineno);
            if (w->ncars == MAX_CARS)
                die(EXIT_BAD, "line %ld: more than %d cars", lineno, MAX_CARS);
            c = &w->cars[w->ncars];
            memset(c, 0, sizeof *c);
            set_text(c->id, fld[1], lineno, "car id");
            set_text(c->loop, fld[2], lineno, "car loop id");
            c->speed = need_num(fld[3], lineno, "CAR speed");
            if (c->speed < 0.0)
                die(EXIT_BAD, "line %ld: CAR speed is negative", lineno);
            c->offset = need_num(fld[4], lineno, "CAR offset");
            set_text(c->model, fld[5], lineno, "car model");
            set_text(c->driver, fld[6], lineno, "car driver");
            w->ncars++;
        } else if (strcmp(fld[0], "CAMERA") == 0) {
            if (nf != 4)
                die(EXIT_BAD, "line %ld: CAMERA needs 4 fields (CAMERA | x | z | radius)", lineno);
            if (w->cam.has)
                die(EXIT_BAD, "line %ld: more than one CAMERA row", lineno);
            w->cam.x = need_num(fld[1], lineno, "CAMERA x");
            w->cam.z = need_num(fld[2], lineno, "CAMERA z");
            w->cam.radius = need_num(fld[3], lineno, "CAMERA radius");
            if (w->cam.radius < 0.0)
                die(EXIT_BAD, "line %ld: CAMERA radius is negative", lineno);
            w->cam.has = 1;
        } else {
            die(EXIT_BAD, "line %ld: unknown row type '%s'", lineno, fld[0]);
        }
    }
    if (ferror(f)) {
        free(line);
        fclose(f);
        die(EXIT_BAD, "read error on '%s'", path);
    }
    free(line);
    fclose(f);
}

/* Check every loop is closed and axis-aligned; precompute segment data. */
static void validate(World *w) {
    int li;
    int i;
    int c;

    for (li = 0; li < w->nloops; li++) {
        Loop *L = &w->loops[li];
        if (L->nwp < 2)
            die(EXIT_BAD, "loop '%s' has %d waypoint(s), needs at least 2", L->id, L->nwp);
        L->total = 0.0;
        for (i = 0; i < L->nwp; i++) {
            Pt a = L->wp[i];
            Pt b = L->wp[(i + 1) % L->nwp];
            double dx = b.x - a.x;
            double dz = b.z - a.z;
            if (dx != 0.0 && dz != 0.0)
                die(EXIT_BAD, "loop '%s' segment %d is not axis-aligned", L->id, i);
            if (dx == 0.0 && dz == 0.0)
                die(EXIT_BAD, "loop '%s' segment %d has zero length", L->id, i);
            L->segdir[i] = dx > 0.0 ? 'E' : dx < 0.0 ? 'W' : dz > 0.0 ? 'S' : 'N';
            L->seglen[i] = fabs(dx) + fabs(dz);
            L->total += L->seglen[i];
        }
    }
    for (c = 0; c < w->ncars; c++)
        if (find_loop(w, w->cars[c].loop) < 0)
            die(EXIT_BAD, "car '%s' names unknown loop '%s'", w->cars[c].id, w->cars[c].loop);
}

/* Position and heading at arc length s (0 <= s < loop length). */
static void locate(const Loop *L, double s, double *x, double *z, char *heading) {
    double start = 0.0;
    double local;
    Pt a;
    int i;

    for (i = 0; i < L->nwp; i++) {
        /* a point exactly on a corner belongs to the segment that starts there */
        if (s < start + L->seglen[i] || i == L->nwp - 1)
            break;
        start += L->seglen[i];
    }
    local = s - start;
    if (local < 0.0)
        local = 0.0;
    if (local > L->seglen[i])
        local = L->seglen[i];

    a = L->wp[i];
    *x = a.x;
    *z = a.z;
    switch (L->segdir[i]) {
    case 'E': *x += local; break;
    case 'W': *x -= local; break;
    case 'S': *z += local; break;
    default:  *z -= local; break;
    }
    *heading = L->segdir[i];
}

/* Stop -0.000 printing for values that round to zero. */
static double clean(double v) {
    return fabs(v) < 0.0005 ? 0.0 : v;
}

int main(int argc, char **argv) {
    static World w;
    double tick = 0.0;
    char *tmp;
    FILE *out;
    int i;

    if (argc != 4)
        die(EXIT_BAD, "usage: traffic_loop_op <traffic.pdl> <tick> <out.tsv>");
    if (!parse_num(argv[2], &tick) || tick < 0.0)
        die(EXIT_BAD, "tick must be a non-negative decimal, got '%s'", argv[2]);

    load(argv[1], &w);
    validate(&w);

    /* Everything is validated before any output file is touched. */
    tmp = malloc(strlen(argv[3]) + 5);
    if (!tmp)
        die(EXIT_WRITE, "out of memory");
    strcpy(tmp, argv[3]);
    strcat(tmp, ".tmp");

    out = fopen(tmp, "w");
    if (!out)
        die(EXIT_WRITE, "cannot write '%s': %s", tmp, strerror(errno));

    fprintf(out, "# id\tx\tz\theading\tdist\tin_view\tmodel\tdriver\n");
    for (i = 0; i < w.ncars; i++) {
        const Car *c = &w.cars[i];
        const Loop *L = &w.loops[find_loop(&w, c->loop)];
        double s = fmod(c->offset + c->speed * tick, L->total);
        double x = 0.0;
        double z = 0.0;
        double dist = 0.0;
        int in_view = 0;
        char heading = 'E';

        if (s < 0.0)
            s += L->total;
        if (s >= L->total)
            s = 0.0;
        locate(L, s, &x, &z, &heading);

        if (w.cam.has) {
            double dx = x - w.cam.x;
            double dz = z - w.cam.z;
            dist = sqrt(dx * dx + dz * dz);
            in_view = (dist <= w.cam.radius) ? 1 : 0;
        }

        fprintf(out, "%s\t%.3f\t%.3f\t%c\t%.3f\t%d\t%s\t%s\n",
                c->id, clean(x), clean(z), heading, clean(dist), in_view,
                c->model, c->driver);
    }

    if (ferror(out) || fclose(out) != 0) {
        remove(tmp);
        die(EXIT_WRITE, "write failed for '%s'", tmp);
    }
    if (rename(tmp, argv[3]) != 0) {
        remove(tmp);
        die(EXIT_WRITE, "cannot rename '%s' to '%s': %s", tmp, argv[3], strerror(errno));
    }
    free(tmp);

    printf("cars=%d loops=%d\n", w.ncars, w.nloops);
    return 0;
}
