#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int parse_num(const char *s, double *out) {
    char *end = NULL;
    double v = strtod(s, &end);
    if (end == s || *end != '\0' || !isfinite(v)) return 0;
    *out = v;
    return 1;
}

static long long round_half_up(double v) {
    double r = floor(v + 0.5);
    if (r >= 0x1p63) return LLONG_MAX;
    if (r < -0x1p63) return LLONG_MIN;
    return (long long)r;
}

static int usage(const char *msg) {
    if (msg) fprintf(stderr, "latlon_cell_op: %s\n", msg);
    fprintf(stderr,
            "usage: latlon_cell_op <N> <R> to_cell <lat> <lon>\n"
            "       latlon_cell_op <N> <R> to_latlon <x> <y>\n");
    return 2;
}

int main(int argc, char **argv) {
    double n, r, c, a, b;
    double x, y, lat, lon, dx, dy;
    int in;

    if (argc != 6) return usage("expected five arguments");
    if (!parse_num(argv[1], &n)) return usage("bad N");
    if (!parse_num(argv[2], &r)) return usage("bad R");
    if (!(r > 0.0)) return usage("R must be positive");
    if (!parse_num(argv[4], &a)) return usage("bad number");
    if (!parse_num(argv[5], &b)) return usage("bad number");
    c = (n - 1.0) / 2.0;

    if (strcmp(argv[3], "to_cell") == 0) {
        lat = a;
        lon = b;
        if (!(lat >= -90.0 && lat <= 90.0)) return usage("lat outside -90..90");
        if (!(lon >= -180.0 && lon <= 180.0)) return usage("lon outside -180..180");
        x = c + (lon / 180.0) * r;
        y = c - (lat / 90.0) * r;
        dx = x - c;
        dy = c - y;
        in = hypot(dx, dy) <= r;
        printf("CELL %.2f %.2f %lld %lld in=%d\n", x, y, round_half_up(x), round_half_up(y), in);
    } else if (strcmp(argv[3], "to_latlon") == 0) {
        x = a;
        y = b;
        dx = x - c;
        dy = c - y;
        in = hypot(dx, dy) <= r;
        lat = (dy / r) * 90.0;
        lon = (dx / r) * 180.0;
        printf("LATLON %.2f %.2f in=%d\n", lat, lon, in);
    } else {
        return usage("unknown operation");
    }
    return 0;
}
