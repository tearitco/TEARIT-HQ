/* fx_op - the house AFTER-EFFECTS tool (2026-12-22, D272; owner: "after effects: a red circle, an arrow, highlighting frame contents; make an in-house studio if none exists").
 *   fx_op <script.pdl> <input> <out.mp4> [--dry]
 * <input> is a video OR a .png picture (shown for `DURATION | ms`, default 2000, at 20 fps). Output: H.264 yuv420p, same size (rounded down to even), frame rate and length, no audio.
 * Script rows (separator |, # comments, blank lines ignored; numbers are integers; a shape shows while t0 <= t < t1 in ms; rows draw in file order):
 *   DURATION | ms                                                     (picture input only, 100..600000)
 *   CIRCLE | cx | cy | r | thick | color | t0 | t1                    a ring
 *   ARROW  | x0 | y0 | x1 | y1 | thick | color | t0 | t1               a line from the tail to a FILLED head whose tip is (x1,y1): head length 6*thick, half-width 3*thick at the base
 *   BOX    | x | y | w | h | thick | color | t0 | t1                  an outline rectangle
 *   LABEL  | text | x | y | size | color | t0 | t1                    text by ffmpeg drawtext (DejaVu Sans Bold) in the encode pass; text may hold only letters, digits, space and . ! ? -
 *   INSET  | png | x | y | w | h | border | t0 | t1                   a picture-in-picture: the png scaled into the w x h rectangle with a white frame of `border` pixels
 *   color: red green blue yellow white black orange, or RRGGBB hex.
 * Pipeline: ffmpeg decodes raw rgb24 -> this program draws -> ffmpeg encodes. --dry validates the script and files and prints `DRY shapes=N labels=N insets=N`.
 * Exit 0 ok (prints `FX <out> frames=N shapes=N labels=N insets=N`), 2 usage / bad script / missing file (nothing on stdout, no output file), 6 ffmpeg or ffprobe failed.
 * Paths must not contain a single quote. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/fx_op.+x ops/fx_op.c -lm */
#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
enum { CIRCLE, ARROW, BOX, INSET };
typedef struct { int kind; long a[8]; unsigned char rgb[3]; long t0, t1; unsigned char *pix; int pw, ph; } Shape;
typedef struct { char text[96]; long x, y, size; char color[16]; long t0, t1; } Label;
static Shape sh[64]; static int nsh; static Label lb[16]; static int nlb; static long duration = 2000; static int nins;
static int bad(const char *why) { fprintf(stderr, "ERR %s\n", why); return 2; }
static char *trim(char *s) { while (*s && isspace((unsigned char)*s)) s++; char *e = s + strlen(s); while (e > s && isspace((unsigned char)e[-1])) *--e = 0; return s; }
static int num(const char *s, long *v) { char *e; if (!*s) return 0; *v = strtol(s, &e, 10); return !*e; }
static int color(const char *s, unsigned char *c, char *name) {
    static const struct { const char *n; unsigned char r, g, b; } T[] = {{"red",255,0,0},{"green",0,200,0},{"blue",0,0,255},{"yellow",255,255,0},{"white",255,255,255},{"black",0,0,0},{"orange",255,140,0}};
    for (size_t i = 0; i < sizeof T / sizeof *T; i++) if (!strcmp(s, T[i].n)) { c[0] = T[i].r; c[1] = T[i].g; c[2] = T[i].b; if (name) snprintf(name, 16, "%s", s); return 1; }
    if (strlen(s) == 6) { for (int i = 0; i < 6; i++) if (!isxdigit((unsigned char)s[i])) return 0; unsigned v = (unsigned)strtoul(s, NULL, 16); c[0] = (v >> 16) & 255; c[1] = (v >> 8) & 255; c[2] = v & 255; if (name) snprintf(name, 16, "0x%s", s); return 1; }
    return 0;
}
static FILE *pipe_read(const char *cmd) { return popen(cmd, "r"); }
static int load_inset(Shape *s, const char *png) {   /* decode the png to rgb24 at the inner size */
    int iw = (int)(s->a[2] - 2 * s->a[4]), ih = (int)(s->a[3] - 2 * s->a[4]);   /* a = x y w h border */
    if (iw < 1 || ih < 1) return 0;
    char cmd[4400]; snprintf(cmd, sizeof cmd, "nice -n 15 ffmpeg -v error -nostdin -i '%s' -vf scale=%d:%d -frames:v 1 -f rawvideo -pix_fmt rgb24 - 2>/dev/null", png, iw, ih);
    FILE *p = pipe_read(cmd); if (!p) return 0;
    s->pix = malloc((size_t)iw * (size_t)ih * 3); s->pw = iw; s->ph = ih;
    size_t n = fread(s->pix, 1, (size_t)iw * (size_t)ih * 3, p); pclose(p); return n == (size_t)iw * (size_t)ih * 3;
}
static void put(unsigned char *f, int W, int H, long x, long y, const unsigned char *c) { if (x < 0 || y < 0 || x >= W || y >= H) return; unsigned char *q = f + ((size_t)y * (size_t)W + (size_t)x) * 3; q[0] = c[0]; q[1] = c[1]; q[2] = c[2]; }
static void draw(Shape *s, unsigned char *f, int W, int H) {
    long *a = s->a;
    if (s->kind == CIRCLE) { long cx = a[0], cy = a[1], r = a[2], th = a[3]; double lo = r - th / 2.0, hi = r + th / 2.0;
        for (long y = cy - r - th; y <= cy + r + th; y++) for (long x = cx - r - th; x <= cx + r + th; x++) { double d = sqrt((double)((x - cx) * (x - cx) + (y - cy) * (y - cy))); if (d >= lo && d <= hi) put(f, W, H, x, y, s->rgb); } }
    else if (s->kind == BOX) { long x0 = a[0], y0 = a[1], w = a[2], h = a[3], th = a[4];
        for (long y = y0; y < y0 + h; y++) for (long x = x0; x < x0 + w; x++) if (!(x >= x0 + th && x < x0 + w - th && y >= y0 + th && y < y0 + h - th)) put(f, W, H, x, y, s->rgb); }
    else if (s->kind == ARROW) { double tx = (double)a[0], ty = (double)a[1], hx = (double)a[2], hy = (double)a[3], th = (double)a[4], L = sqrt((hx - tx) * (hx - tx) + (hy - ty) * (hy - ty)); if (L < 1) return;
        double ux = (hx - tx) / L, uy = (hy - ty) / L, hl = 6 * th, minx = fmin(tx, hx) - 3 * th - 2, maxx = fmax(tx, hx) + 3 * th + 2, miny = fmin(ty, hy) - 3 * th - 2, maxy = fmax(ty, hy) + 3 * th + 2;
        for (long y = (long)miny; y <= (long)maxy; y++) for (long x = (long)minx; x <= (long)maxx; x++) {
            double dx = (double)x - tx, dy = (double)y - ty, along = dx * ux + dy * uy, perp = fabs(-dx * uy + dy * ux), fromtip = L - along;
            int in = (along >= 0 && fromtip >= hl && perp <= th / 2.0) || (fromtip >= 0 && fromtip <= hl && perp <= fromtip / 2.0);
            if (in) put(f, W, H, x, y, s->rgb); } }
    else { static const unsigned char white[3] = {255, 255, 255}; long x0 = a[0], y0 = a[1], w = a[2], h = a[3], b = a[4];
        for (long y = 0; y < h; y++) for (long x = 0; x < w; x++) { int edge = x < b || y < b || x >= w - b || y >= h - b; if (edge) put(f, W, H, x0 + x, y0 + y, white); else put(f, W, H, x0 + x, y0 + y, s->pix + ((size_t)(y - b) * (size_t)s->pw + (size_t)(x - b)) * 3); } }
}
int main(int argc, char **argv) {
    int dry = argc == 5 && !strcmp(argv[4], "--dry"); if (argc != 4 && !dry) return bad("usage");
    for (int i = 1; i < 4; i++) if (strchr(argv[i], '\'')) return bad("path with a quote");
    FILE *f = fopen(argv[1], "r"); if (!f) return bad("no script"); if (access(argv[2], R_OK)) { fclose(f); return bad("no input"); }
    char line[2048];
    while (fgets(line, sizeof line, f)) {
        char *t = trim(line); if (!*t || *t == '#') continue; char *p[10]; int k = 0; char *c = t;
        for (;;) { char *bar = strchr(c, '|'); if (bar) *bar = 0; if (k < 10) p[k] = trim(c); k++; if (!bar) break; c = bar + 1; }
        long v[8]; unsigned char rgb[3] = {0}; Shape *s;
        if (!strcmp(p[0], "DURATION") && k == 2) { if (!num(p[1], &duration) || duration < 100 || duration > 600000) { fclose(f); return bad("DURATION"); } continue; }
        if (!strcmp(p[0], "LABEL") && k == 8) {
            Label *l = &lb[nlb]; if (nlb >= 16 || strlen(p[1]) >= sizeof l->text || !*p[1]) { fclose(f); return bad("LABEL"); }
            for (char *q = p[1]; *q; q++) if (!(isalnum((unsigned char)*q) || strchr(" .!?-", *q))) { fclose(f); return bad("label text"); }
            if (!num(p[2], &l->x) || !num(p[3], &l->y) || !num(p[4], &l->size) || l->size < 1 || !color(p[5], rgb, l->color) || !num(p[6], &l->t0) || !num(p[7], &l->t1) || l->t0 >= l->t1) { fclose(f); return bad("LABEL numbers"); }
            snprintf(l->text, sizeof l->text, "%s", p[1]); nlb++; continue; }
        int kind = !strcmp(p[0], "CIRCLE") ? CIRCLE : !strcmp(p[0], "ARROW") ? ARROW : !strcmp(p[0], "BOX") ? BOX : !strcmp(p[0], "INSET") ? INSET : -1;
        int want = kind == CIRCLE ? 8 : kind == ARROW ? 9 : kind == BOX ? 9 : kind == INSET ? 9 : 0;
        if (kind < 0 || k != want || nsh >= 64) { fclose(f); return bad("row"); }
        s = &sh[nsh]; memset(s, 0, sizeof *s); s->kind = kind; int nn = kind == CIRCLE ? 4 : kind == ARROW ? 5 : kind == BOX ? 5 : 5;
        int first = kind == INSET ? 2 : 1;   /* INSET | png | x y w h border | t0 | t1 */
        for (int i = 0; i < nn; i++) if (!num(p[first + i], &v[i])) { fclose(f); return bad("number"); }
        memcpy(s->a, v, sizeof v);
        int ci = kind == CIRCLE ? 5 : 6; if (kind != INSET && !color(p[ci], s->rgb, NULL)) { fclose(f); return bad("color"); }
        if (!num(p[want - 2], &s->t0) || !num(p[want - 1], &s->t1) || s->t0 >= s->t1) { fclose(f); return bad("times"); }
        if ((kind == CIRCLE && (v[2] < 1 || v[3] < 1)) || (kind == ARROW && v[4] < 1) || (kind == BOX && (v[2] < 1 || v[3] < 1 || v[4] < 1)) || (kind == INSET && (v[2] < 1 || v[3] < 1 || v[4] < 0))) { fclose(f); return bad("size"); }
        if (kind == INSET) { if (access(p[1], R_OK) || strchr(p[1], '\'')) { fclose(f); return bad("inset png"); } s->a[3] = v[2]; s->a[5] = v[3]; s->a[2] = v[2]; s->a[3] = v[3]; s->a[4] = v[4]; nins++; if (!dry) { s->a[5] = v[3]; if (!load_inset(s, p[1])) { fclose(f); return bad("inset decode"); } } }
        nsh++;
    }
    fclose(f);
    if (dry) { int shapes = 0; for (int i = 0; i < nsh; i++) shapes += sh[i].kind != INSET; printf("DRY shapes=%d labels=%d insets=%d\n", shapes, nlb, nins); return 0; }
    int ispng = strlen(argv[2]) > 4 && !strcasecmp(argv[2] + strlen(argv[2]) - 4, ".png");
    char cmd[8192]; snprintf(cmd, sizeof cmd, "nice -n 15 ffprobe -v error -select_streams v:0 -show_entries stream=width,height,r_frame_rate -of csv=p=0 '%s'", argv[2]);
    FILE *pp = pipe_read(cmd); int W = 0, H = 0, fn = 0, fd = 1; if (!pp || fscanf(pp, "%d,%d,%d/%d", &W, &H, &fn, &fd) != 4) { if (pp) pclose(pp); return 6; } pclose(pp);
    if (ispng) { fn = 20; fd = 1; } if (W < 2 || H < 2 || fn < 1 || fd < 1) return 6;
    W &= ~1; H &= ~1;
    char dec[8192]; if (ispng) snprintf(dec, sizeof dec, "nice -n 15 ffmpeg -v error -nostdin -loop 1 -framerate 20 -t %.3f -i '%s' -vf crop=%d:%d:0:0 -f rawvideo -pix_fmt rgb24 -", duration / 1000.0, argv[2], W, H);
    else snprintf(dec, sizeof dec, "nice -n 15 ffmpeg -v error -nostdin -i '%s' -vf crop=%d:%d:0:0 -f rawvideo -pix_fmt rgb24 -", argv[2], W, H);
    char vf[6000] = ""; size_t vl = 0;
    for (int i = 0; i < nlb; i++) vl += (size_t)snprintf(vf + vl, sizeof vf - vl, "%sdrawtext=fontfile=/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf:text=%s:x=%ld:y=%ld:fontsize=%ld:fontcolor=%s:enable=between(t\\,%.3f\\,%.3f)", i ? "," : "", lb[i].text, lb[i].x, lb[i].y, lb[i].size, lb[i].color, lb[i].t0 / 1000.0, lb[i].t1 / 1000.0);
    char tmp[4400]; snprintf(tmp, sizeof tmp, "%s.part.mp4", argv[3]);
    char enc[12000]; snprintf(enc, sizeof enc, "nice -n 15 ffmpeg -v error -y -nostdin -f rawvideo -pixel_format rgb24 -video_size %dx%d -framerate %d/%d -i - %s%s%s -c:v libx264 -preset veryfast -crf 12 -pix_fmt yuv420p -threads 2 '%s'", W, H, fn, fd, nlb ? "-vf '" : "", vf, nlb ? "'" : "", tmp);
    FILE *in = pipe_read(dec), *out = popen(enc, "w"); if (!in || !out) return 6;
    size_t fs = (size_t)W * (size_t)H * 3; unsigned char *fr = malloc(fs); long n = 0;
    while (fread(fr, 1, fs, in) == fs) { long tms = n * 1000L * fd / fn; for (int i = 0; i < nsh; i++) if (tms >= sh[i].t0 && tms < sh[i].t1) draw(&sh[i], fr, W, H); if (fwrite(fr, 1, fs, out) != fs) break; n++; }
    pclose(in); int rc = pclose(out);
    if (rc != 0 || n < 1) { remove(tmp); fprintf(stderr, "ERR ffmpeg\n"); return 6; }
    if (rename(tmp, argv[3]) != 0) { remove(tmp); return 6; }
    int shapes = 0; for (int i = 0; i < nsh; i++) shapes += sh[i].kind != INSET;
    printf("FX %s frames=%ld shapes=%d labels=%d insets=%d\n", argv[3], n, shapes, nlb, nins); return 0;
}
