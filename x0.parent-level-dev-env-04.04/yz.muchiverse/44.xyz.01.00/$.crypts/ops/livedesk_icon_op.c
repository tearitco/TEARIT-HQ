/* livedesk_icon_op - draw the LyfeDesk app icon in the user's CURRENT theme colors, with the SAME corner rounding as the bars.
 * The C replacement of livedesk-icon-gen.py (2026-12-06, owner: the desktop icon and the house rounding rules should sync; Python is not
 * allowed in the house, so the generator is an op now).
 *
 *   livedesk_icon_op <house_root> <out.png> [size=256]
 *
 * Reads, all from <house_root>/#.desktop/:
 *   livedesk_theme.pdl     COLOR | bg | #rrggbb, COLOR | fg | #rrggbb, COLOR | opacity | 0.25..1   (missing = charcoal + amber, opaque)
 *   livedesk_taskbar.pdl   SECTION | bar_corner_radius | N   (the bars' corner radius in pixels, 0 to 40)
 *   hq_ui.pdl              bar_skin=<id>   with &.widgits/taskbar-settings/bar_skins.pdl SKIN rows (RPG Maker tile skin; env
 *                          LIVEDESK_ICON_SKIN overrides, for contact sheets)
 * Everything is derived from bg and fg: the base is bg (with the opacity), the strips and loading bar are fg, the cells alternate fg and
 * a 50% blend, the outline is fg.
 *
 * ROUNDING SYNC: every radius of the old icon is multiplied by k = bar_corner_radius / 12 (12 px = the old look: base radius 96 of 512).
 * 0 = every shape square, like square bars; a missing row = 12 (the old icon, unchanged). Capped at k = 2 and at half of each shape.
 *
 * Drawing: 512 px RGBA, hard-edged shapes (the same as the Pillow original), then a premultiplied box filter down to <size>, then a
 * libpng write. The box filter replaces Pillow's LANCZOS: edges are as smooth, very slightly softer.
 * Exit: 0 ok, 2 usage, 3 cannot write the png. Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/livedesk_icon_op.+x livedesk_icon_op.c -lpng -lm */
#define _GNU_SOURCE
#include <math.h>
#include <png.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define S 512
typedef struct { unsigned char r, g, b, a; } Px;
static Px g_im[S * S];

static void put(int x, int y, Px p) { if (x >= 0 && y >= 0 && x < S && y < S) g_im[y * S + x] = p; }

/* inside a rounded rectangle (bbox inclusive like Pillow, corner radius rad) */
static int in_rr(int px, int py, int x0, int y0, int x1, int y1, double rad) {
    if (px < x0 || px > x1 || py < y0 || py > y1) return 0;
    if (rad <= 0.0) return 1;
    double fx = px + 0.5, fy = py + 0.5, cx, cy;
    double lx = x0 + rad, rx = x1 + 1 - rad, ty = y0 + rad, by = y1 + 1 - rad;
    cx = fx < lx ? lx : (fx > rx ? rx : fx);
    cy = fy < ty ? ty : (fy > by ? by : fy);
    double dx = fx - cx, dy = fy - cy;
    return dx * dx + dy * dy <= rad * rad;
}

static double g_k = 1.0;    /* the rounding sync factor */
static double rad_of(double base, int x0, int y0, int x1, int y1) {
    double r = base * g_k, half = ((x1 - x0 + 1) < (y1 - y0 + 1) ? (x1 - x0 + 1) : (y1 - y0 + 1)) / 2.0;
    return r > half ? half : r;
}

/* PIL.rounded_rectangle: fill replaces the pixels (no blend); outline of width w is the band between the box and the box inset by w */
static void rrect(int x0, int y0, int x1, int y1, double base, Px fill, int has_outline, Px outline, int w) {
    double rad = rad_of(base, x0, y0, x1, y1);
    double rin = rad - w; if (rin < 0) rin = 0;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            if (!in_rr(x, y, x0, y0, x1, y1, rad)) continue;
            if (has_outline && !in_rr(x, y, x0 + w, y0 + w, x1 - w, y1 - w, rin)) put(x, y, outline);
            else put(x, y, fill);
        }
}

static void ellipse(int x0, int y0, int x1, int y1, Px c) {
    double cx = (x0 + x1 + 1) / 2.0, cy = (y0 + y1 + 1) / 2.0, rx = (x1 - x0 + 1) / 2.0, ry = (y1 - y0 + 1) / 2.0;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        double dx = (x + 0.5 - cx) / rx, dy = (y + 0.5 - cy) / ry;
        if (dx * dx + dy * dy <= 1.0) put(x, y, c);
    }
}

static int hexv(const char *s) { return (int)strtol(s, NULL, 16); }
static int parse_color(const char *s, Px *out) {
    if (!s || s[0] != '#' || strlen(s) < 7) return 0;
    char b[3] = {0};
    b[0] = s[1]; b[1] = s[2]; out->r = (unsigned char)hexv(b);
    b[0] = s[3]; b[1] = s[4]; out->g = (unsigned char)hexv(b);
    b[0] = s[5]; b[1] = s[6]; out->b = (unsigned char)hexv(b);
    out->a = 255; return 1;
}

/* split "a | b | c" in place into trimmed fields; returns the field count */
static int fields(char *line, char **f, int max) {
    int n = 0; char *p = line;
    line[strcspn(line, "\r\n")] = 0;
    while (n < max) {
        f[n++] = p;
        char *bar = strchr(p, '|');
        if (!bar) break;
        *bar = 0; p = bar + 1;
    }
    for (int i = 0; i < n; i++) {
        while (*f[i] == ' ' || *f[i] == '\t') f[i]++;
        char *e = f[i] + strlen(f[i]);
        while (e > f[i] && (e[-1] == ' ' || e[-1] == '\t')) *--e = 0;
    }
    return n;
}

typedef struct { int res; Px *px; } Tile;

static int load_tile(const char *folder, Tile *t) {
    char path[4096], line[256];
    snprintf(path, sizeof path, "%s/sprite.csv", folder);
    FILE *f = fopen(path, "r"); if (!f) return 0;
    t->res = 48; t->px = NULL;
    int n = 0;
    while (fgets(line, sizeof line, f)) {
        if (!strncmp(line, "# resolution=", 13)) { t->res = atoi(line + 13); continue; }
        if (line[0] < '0' || line[0] > '9') continue;
        if (!t->px) t->px = calloc((size_t)t->res * (size_t)t->res, sizeof(Px));
        if (!t->px) { fclose(f); return 0; }
        int r, g, b, a;
        if (n < t->res * t->res && sscanf(line, "%d,%d,%d,%d", &r, &g, &b, &a) == 4) {
            t->px[n].r = (unsigned char)r; t->px[n].g = (unsigned char)g; t->px[n].b = (unsigned char)b; t->px[n].a = (unsigned char)a; n++;
        }
    }
    fclose(f);
    if (n < t->res * t->res) { free(t->px); t->px = NULL; return 0; }   /* a short file would be a wrong skin: drop it */
    return 1;
}

/* alpha_composite one tile, nearest-neighbour scaled to h x h, at (ox, oy) */
static void blit_tile(const Tile *t, int ox, int oy, int h) {
    for (int y = 0; y < h; y++) for (int x = 0; x < h; x++) {
        int sx = x * t->res / h, sy = y * t->res / h;
        Px s = t->px[sy * t->res + sx];
        if (!s.a) continue;
        int X = ox + x, Y = oy + y; if (X < 0 || Y < 0 || X >= S || Y >= S) continue;
        Px *d = &g_im[Y * S + X];
        double sa = s.a / 255.0, da = d->a / 255.0, oa = sa + da * (1 - sa);
        if (oa <= 0) continue;
        d->r = (unsigned char)((s.r * sa + d->r * da * (1 - sa)) / oa + 0.5);
        d->g = (unsigned char)((s.g * sa + d->g * da * (1 - sa)) / oa + 0.5);
        d->b = (unsigned char)((s.b * sa + d->b * da * (1 - sa)) / oa + 0.5);
        d->a = (unsigned char)(oa * 255 + 0.5);
    }
}

static int skin_bar(const Tile sk[3], int x0, int y0, int x1, int y1) {
    int h = y1 - y0, n = (x1 - x0) / h;
    if (n < 1) return 0;
    int ox = x0 + ((x1 - x0) - n * h) / 2;
    for (int i = 0; i < n; i++) {
        const Tile *t = n == 1 ? &sk[1] : (i == 0 ? &sk[0] : (i == n - 1 ? &sk[2] : &sk[1]));
        blit_tile(t, ox + i * h, y0, h);
    }
    return 1;
}

static int read_skin(const char *house, Tile sk[3]) {
    char want[128] = "", path[4096], line[1024];
    const char *e = getenv("LIVEDESK_ICON_SKIN");
    if (e && *e) snprintf(want, sizeof want, "%s", e);
    else {
        snprintf(path, sizeof path, "%s/#.desktop/hq_ui.pdl", house);
        FILE *f = fopen(path, "r");
        if (f) { while (fgets(line, sizeof line, f)) if (!strncmp(line, "bar_skin=", 9)) { snprintf(want, sizeof want, "%s", line + 9); want[strcspn(want, "\r\n ")] = 0; } fclose(f); }
    }
    if (!want[0]) return 0;
    snprintf(path, sizeof path, "%s/&.widgits/taskbar-settings/bar_skins.pdl", house);
    FILE *f = fopen(path, "r"); if (!f) return 0;
    int ok = 0;
    while (fgets(line, sizeof line, f)) {
        char *fl[8]; int n = fields(line, fl, 8);
        if (n >= 6 && !strcmp(fl[0], "SKIN") && !strcmp(fl[1], want)) {
            ok = 1;
            for (int i = 0; i < 3; i++) { char d[4096]; snprintf(d, sizeof d, "%s/%s", house, fl[3 + i]); if (!load_tile(d, &sk[i])) { ok = 0; break; } }
            break;
        }
    }
    fclose(f);
    return ok;
}

static Px mix(Px a, Px b, double t) {
    Px o = { (unsigned char)(a.r * (1 - t) + b.r * t + 0.5), (unsigned char)(a.g * (1 - t) + b.g * t + 0.5), (unsigned char)(a.b * (1 - t) + b.b * t + 0.5), 255 };
    return o;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: livedesk_icon_op <house_root> <out.png> [size=256]\n"); return 2; }
    const char *house = argv[1], *out = argv[2];
    int size = argc > 3 ? atoi(argv[3]) : 256;
    if (size < 16 || size > S) { fprintf(stderr, "livedesk_icon_op: size 16..512\n"); return 2; }

    Px bg = { 0x1a, 0x1a, 0x1a, 255 }, fg = { 0xea, 0xb3, 0x08, 255 };
    double opacity = 1.0; int radius = 12;
    char path[4096], line[1024];
    snprintf(path, sizeof path, "%s/#.desktop/livedesk_theme.pdl", house);
    FILE *f = fopen(path, "r");
    if (f) {
        while (fgets(line, sizeof line, f)) {
            char *fl[4]; int n = fields(line, fl, 4);
            if (n < 3 || strcmp(fl[0], "COLOR")) continue;
            if (!strcmp(fl[1], "bg")) parse_color(fl[2], &bg);
            else if (!strcmp(fl[1], "fg")) parse_color(fl[2], &fg);
            else if (!strcmp(fl[1], "opacity")) opacity = atof(fl[2]);
        }
        fclose(f);
    }
    if (opacity < 0.25) { opacity = 0.25; }
    if (opacity > 1.0) { opacity = 1.0; }   /* floor 0.25: a fully transparent icon would vanish */
    snprintf(path, sizeof path, "%s/#.desktop/livedesk_taskbar.pdl", house);
    f = fopen(path, "r");
    if (f) {
        while (fgets(line, sizeof line, f)) {
            char *fl[4]; int n = fields(line, fl, 4);
            if (n >= 3 && !strcmp(fl[0], "SECTION") && !strcmp(fl[1], "bar_corner_radius")) radius = atoi(fl[2]);
        }
        fclose(f);
    }
    if (radius < 0) { radius = 0; }
    if (radius > 40) { radius = 40; }
    g_k = radius / 12.0; if (g_k > 2.0) g_k = 2.0;

    Px dim = mix(bg, fg, 0.5), edge = mix(bg, (Px){ 0, 0, 0, 255 }, 0.5), trough = mix(bg, fg, 0.18);
    Px base = bg; base.a = (unsigned char)(255 * opacity + 0.5);

    memset(g_im, 0, sizeof g_im);
    rrect(16, 16, S - 16, S - 16, 96, base, 1, fg, 10);                       /* the base (a box of the 512 canvas, outline like Pillow) */
    Tile sk[3] = {{0, NULL}, {0, NULL}, {0, NULL}};
    int skin = read_skin(house, sk);
    if (!(skin && skin_bar(sk, 56, 64, S - 56, 64 + 96))) {
        rrect(60, 70, S - 60, 120, 14, fg, 0, fg, 0);                        /* header strip */
        for (int i = 0; i < 5; i++) ellipse(80 + i * 40, 86, 100 + i * 40, 106, bg);
    }
    rrect(100, 230, S - 100, 262, 16, trough, 1, edge, 2);
    if (!(skin && skin_bar(sk, 100, 214, 340, 214 + 64))) rrect(100, 230, 330, 262, 16, fg, 0, fg, 0);   /* loading bar */
    rrect(60, S - 170, S - 60, S - 70, 18, trough, 0, fg, 0);                 /* bottom bar */
    if (skin) skin_bar(sk, 60, S - 170, S - 60, S - 70);
    for (int i = 0; i < 6; i++) { int x = 84 + i * 62; rrect(x, S - 150, x + 44, S - 90, 10, i % 2 == 0 ? fg : dim, 0, fg, 0); }   /* entity cells */

    /* premultiplied box filter S -> size */
    unsigned char *o = malloc((size_t)size * size * 4);
    png_bytep *rows = malloc(sizeof(png_bytep) * (size_t)size);
    if (!o || !rows) return 3;
    for (int y = 0; y < size; y++) for (int x = 0; x < size; x++) {
        int sx0 = x * S / size, sx1 = (x + 1) * S / size, sy0 = y * S / size, sy1 = (y + 1) * S / size;
        double ar = 0, ag = 0, ab = 0, aa = 0; int cnt = 0;
        for (int yy = sy0; yy < sy1; yy++) for (int xx = sx0; xx < sx1; xx++) {
            Px p = g_im[yy * S + xx]; double a = p.a / 255.0;
            ar += p.r * a; ag += p.g * a; ab += p.b * a; aa += a; cnt++;
        }
        unsigned char *d = o + ((size_t)y * size + x) * 4;
        if (aa > 0) { d[0] = (unsigned char)(ar / aa + 0.5); d[1] = (unsigned char)(ag / aa + 0.5); d[2] = (unsigned char)(ab / aa + 0.5); }
        else d[0] = d[1] = d[2] = 0;
        d[3] = (unsigned char)(cnt ? aa / cnt * 255 + 0.5 : 0);
    }
    for (int y = 0; y < size; y++) rows[y] = o + (size_t)y * size * 4;
    FILE *fo = fopen(out, "wb");
    if (!fo) { fprintf(stderr, "livedesk_icon_op: cannot write %s\n", out); return 3; }
    png_structp ps = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop pi = png_create_info_struct(ps);
    if (setjmp(png_jmpbuf(ps))) { fclose(fo); return 3; }
    png_init_io(ps, fo);
    png_set_IHDR(ps, pi, (png_uint_32)size, (png_uint_32)size, 8, PNG_COLOR_TYPE_RGBA, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(ps, pi); png_write_image(ps, rows); png_write_end(ps, NULL);
    png_destroy_write_struct(&ps, &pi); fclose(fo);
    printf("icon %dpx bg=#%02x%02x%02x fg=#%02x%02x%02x opacity=%.2f radius=%d skin=%d -> %s\n", size, bg.r, bg.g, bg.b, fg.r, fg.g, fg.b, opacity, radius, skin, out);
    return 0;
}
