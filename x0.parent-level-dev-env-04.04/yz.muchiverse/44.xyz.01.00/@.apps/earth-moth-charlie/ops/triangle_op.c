/* triangle_op - distances, bearings, travel times and the "inside the Bermuda Triangle" test over the PLACE rows of places.pdl (2026-12-21, claude; hand-written, free workers failed three jobs that day).
 *   triangle_op dist   <places.pdl> <a> <b>                      -> dist km=<%.2f> bearing=<%.2f>      great circle on a sphere of radius 6371 km; bearing = initial bearing from a to b, degrees from north, 0..360
 *   triangle_op travel <places.pdl> <travel.pdl> <a> <b> <mode>  -> travel minutes=<%.1f>              km / speed * 60; travel.pdl rows `MODE | name | km_per_hour` (GAME CONVENTION, not real vehicle data)
 *   triangle_op inside <places.pdl> <lat> <lon>                  -> inside=1|0                        the triangle bermuda, miami, san_juan (rows of places.pdl), tested on the lat/lon plane (an approximation, fine at these latitudes)
 * places.pdl rows: PLACE | name | lat | lon | note   (other rows and # comments ignored). Errors: stderr, exit 2 (usage, unreadable file, unknown place or mode, bad number, a missing triangle corner). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define R_KM 6371.0
#define MAXP 128

static struct { char name[64]; double lat, lon; } pl[MAXP];
static int np;

static void die(const char *m) { fprintf(stderr, "error: %s\n", m); exit(2); }

static char *trim(char *s) {
    while (*s == ' ' || *s == '\t') s++;
    char *e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0;
    return s;
}
static double num(const char *s) {
    char *e;
    double v = strtod(s, &e);
    if (e == s || *e || !isfinite(v)) die("bad number");
    return v;
}
static void load_places(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) die("cannot read the places file");
    char ln[512];
    while (fgets(ln, sizeof ln, f)) {
        if (strncmp(ln, "PLACE", 5)) continue;
        char *fl[5];
        int k = 0;
        char *p = ln;
        while (k < 5) {
            fl[k++] = p;
            char *b = strchr(p, '|');
            if (!b) break;
            *b = 0;
            p = b + 1;
        }
        if (k < 4 || np >= MAXP) continue;
        snprintf(pl[np].name, sizeof pl[np].name, "%s", trim(fl[1]));
        pl[np].lat = num(trim(fl[2]));
        pl[np].lon = num(trim(fl[3]));
        np++;
    }
    fclose(f);
}
static int find(const char *n) {
    for (int i = 0; i < np; i++) {
        if (!strcmp(pl[i].name, n)) return i;
    }
    die("unknown place");
    return -1;
}
static void gc(int a, int b, double *km, double *brg) {
    double r = M_PI / 180.0, p1 = pl[a].lat * r, p2 = pl[b].lat * r, dl = (pl[b].lon - pl[a].lon) * r, dp = p2 - p1;
    double h = sin(dp / 2) * sin(dp / 2) + cos(p1) * cos(p2) * sin(dl / 2) * sin(dl / 2);
    *km = 2 * R_KM * asin(sqrt(h < 1 ? h : 1));
    double y = sin(dl) * cos(p2), x = cos(p1) * sin(p2) - sin(p1) * cos(p2) * cos(dl);
    double d = atan2(y, x) / r;
    *brg = d < 0 ? d + 360 : d;
}

int main(int argc, char **argv) {
    if (argc < 3) die("usage: triangle_op dist|travel|inside ...");
    load_places(argv[2]);
    if (!strcmp(argv[1], "dist") && argc == 5) {
        double km, b;
        gc(find(argv[3]), find(argv[4]), &km, &b);
        printf("dist km=%.2f bearing=%.2f\n", km, b);
        return 0;
    }
    if (!strcmp(argv[1], "travel") && argc == 7) {
        double km, b, speed = -1;
        gc(find(argv[4]), find(argv[5]), &km, &b);
        FILE *f = fopen(argv[3], "r");
        if (!f) die("cannot read the travel file");
        char ln[256];
        while (fgets(ln, sizeof ln, f)) {
            if (strncmp(ln, "MODE", 4)) continue;
            char *fl[4];
            int k = 0;
            char *p = ln;
            while (k < 4) {
                fl[k++] = p;
                char *bar = strchr(p, '|');
                if (!bar) break;
                *bar = 0;
                p = bar + 1;
            }
            if (k >= 3 && !strcmp(trim(fl[1]), argv[6])) speed = num(trim(fl[2]));
        }
        fclose(f);
        if (!(speed > 0)) die("unknown travel mode");
        printf("travel minutes=%.1f\n", km / speed * 60.0);
        return 0;
    }
    if (!strcmp(argv[1], "inside") && argc == 5) {
        double la = num(argv[3]), lo = num(argv[4]);
        int c[3] = { find("bermuda"), find("miami"), find("san_juan") };
        double x[3], y[3];
        for (int i = 0; i < 3; i++) {
            x[i] = pl[c[i]].lon;
            y[i] = pl[c[i]].lat;
        }
        double den = (y[1] - y[2]) * (x[0] - x[2]) + (x[2] - x[1]) * (y[0] - y[2]);
        if (den == 0) die("the triangle corners are in a line");
        double a = ((y[1] - y[2]) * (lo - x[2]) + (x[2] - x[1]) * (la - y[2])) / den;
        double b = ((y[2] - y[0]) * (lo - x[2]) + (x[0] - x[2]) * (la - y[2])) / den;
        double g = 1 - a - b;
        printf("inside=%d\n", a >= 0 && b >= 0 && g >= 0);
        return 0;
    }
    die("usage: triangle_op dist <places> <a> <b> | travel <places> <travel> <a> <b> <mode> | inside <places> <lat> <lon>");
    return 2;
}
