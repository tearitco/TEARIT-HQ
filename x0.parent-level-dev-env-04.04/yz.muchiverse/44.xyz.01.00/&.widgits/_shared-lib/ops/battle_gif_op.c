/* battle_gif_op - one walking-sheet character attacks another, on a TRANSPARENT background, saved as a looping gif.
 *   battle_gif_op <sheetA> <indexA> <sheetB> <indexB> <effect strip> <out.gif> [scale 1..8, default 4]
 * sheets: RPG Maker layout, 8 characters as 4x2 blocks of 3 columns x 4 rows (down, left, right, up). A stands left, B right.
 * effect strip: square frames side by side (height = frame size). PNG decoding and gif writing are ffmpeg's (execvp, no shell).
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/battle_gif_op.+x battle_gif_op.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

#define LW 176          /* logical canvas, before scaling */
#define LH 96
#define MAXSIDE 4096
typedef struct { int w, h; unsigned char *px; } Img;

static int spawn(char *const av[], int *in, int *out) {
    int p[2]; if (pipe(p)) return -1;
    pid_t c = fork(); if (c < 0) return -1;
    if (!c) { if (out) dup2(p[1], 1); else dup2(p[0], 0); close(p[0]); close(p[1]); execvp(av[0], av); _exit(127); }
    if (out) { close(p[1]); *out = p[0]; } else { close(p[0]); *in = p[1]; }
    return c;
}
static int done(pid_t c) { int st; return waitpid(c, &st, 0) == c && WIFEXITED(st) && !WEXITSTATUS(st) ? 0 : -1; }

/* width and height come from the PNG header (IHDR), pixels from ffmpeg */
static Img load(const char *path) {
    unsigned char h[24]; FILE *f = fopen(path, "rb"); Img im = {0, 0, NULL};
    if (!f || fread(h, 1, 24, f) != 24 || memcmp(h, "\x89PNG", 4)) { fprintf(stderr, "battle_gif_op: not a PNG: %s\n", path); exit(2); }
    fclose(f);
    im.w = h[16] << 24 | h[17] << 16 | h[18] << 8 | h[19]; im.h = h[20] << 24 | h[21] << 16 | h[22] << 8 | h[23];
    if (im.w < 1 || im.h < 1 || im.w > MAXSIDE || im.h > MAXSIDE) { fprintf(stderr, "battle_gif_op: bad size: %s\n", path); exit(2); }
    size_t n = (size_t)im.w * im.h * 4, got = 0; im.px = malloc(n); if (!im.px) exit(1);
    char *av[] = { "ffmpeg", "-nostdin", "-v", "error", "-i", (char *)path, "-f", "rawvideo", "-pix_fmt", "rgba", "-", NULL };
    int fd; pid_t c = spawn(av, NULL, &fd); ssize_t r;
    while (c > 0 && got < n && (r = read(fd, im.px + got, n - got)) > 0) got += (size_t)r;
    if (c < 0 || got != n || done(c)) { fprintf(stderr, "battle_gif_op: cannot decode %s\n", path); exit(2); }
    close(fd); return im;
}
/* draw the source square region (sx,sy,sw x sh) into a dw x dh box at (dx,dy); white: 1 = paint the shape white (hit flash) */
static void blit(unsigned char *cv, const Img *s, int sx, int sy, int sw, int sh, int dx, int dy, int dw, int dh, int white) {
    for (int y = 0; y < dh; y++) for (int x = 0; x < dw; x++) {
        int X = dx + x, Y = dy + y, u = sx + x * sw / dw, v = sy + y * sh / dh;
        if (X < 0 || Y < 0 || X >= LW || Y >= LH || u >= s->w || v >= s->h) continue;
        const unsigned char *p = s->px + 4 * ((size_t)v * s->w + u); unsigned char *q = cv + 4 * (Y * LW + X);
        int a = p[3]; if (!a) continue;
        for (int k = 0; k < 3; k++) q[k] = (unsigned char)(((white ? 255 : p[k]) * a + q[k] * (255 - a)) / 255);
        q[3] = (unsigned char)(a + q[3] * (255 - a) / 255);
    }
}
static void actor(unsigned char *cv, const Img *s, int idx, int row, int step, int x, int y, int white) {
    int cw = s->w / 12, ch = s->h / 8;
    blit(cv, s, (idx % 4) * 3 * cw + step * cw, (idx / 4) * 4 * ch + row * ch, cw, ch, x, y, 48, 48, white);
}
int main(int argc, char **argv) {
    if (argc < 7 || argc > 8) { fprintf(stderr, "usage: battle_gif_op sheetA indexA sheetB indexB effect.png out.gif [scale]\n"); return 2; }
    int ia = atoi(argv[2]), ib = atoi(argv[4]), k = argc > 7 ? atoi(argv[7]) : 4;
    if (ia < 0 || ia > 7 || ib < 0 || ib > 7 || k < 1 || k > 8) { fprintf(stderr, "battle_gif_op: index 0..7, scale 1..8\n"); return 2; }
    Img a = load(argv[1]), b = load(argv[3]), fx = load(argv[5]);
    int nfx = fx.w / fx.h; if (nfx < 1) { fprintf(stderr, "battle_gif_op: effect strip has no square frame\n"); return 2; }
    char size[32], filt[512]; snprintf(size, sizeof size, "%dx%d", LW * k, LH * k);
    snprintf(filt, sizeof filt, "split[a][b];[a]palettegen=reserve_transparent=1:stats_mode=full[p];[b][p]paletteuse=alpha_threshold=96:dither=none");
    char *av[] = { "ffmpeg", "-nostdin", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgba", "-s", size, "-r", "14", "-i", "-",
                   "-vf", filt, "-gifflags", "-offsetting-transdiff", "-loop", "0", "-threads", "2", argv[6], NULL };
    int out; pid_t c = spawn(av, &out, NULL); if (c < 0) return 1;
    static unsigned char cv[LW * LH * 4]; unsigned char *big = malloc((size_t)LW * k * LH * k * 4); if (!big) return 1;
    int wind = 6, lunge = 5, hit = nfx * 2 + 2, back = 6, rest = 4, total = wind + lunge + hit + back + rest;
    for (int t = 0; t < total; t++) {
        memset(cv, 0, sizeof cv);
        int home = 16, reach = 70, ax = home, ay = 36, bx = 112, by = 38, white = 0, step = (t / 2) % 4; step = step == 3 ? 1 : step;
        int u = t - wind, h = u - lunge, r = h - hit;
        if (u < 0) ax = home - t;                                                  /* draw back */
        else if (u < lunge) { ax = home - wind + (reach - home + wind) * (u + 1) / lunge; ay -= (u < 3 ? u : lunge - 1 - u) * 4; }
        else if (h < hit) { ax = reach; if (h < 8) { bx += (h & 1) ? -3 : 7 - h / 2; white = !(h & 1); } }
        else if (r < back) ax = reach - (reach - home) * (r + 1) / back;
        actor(cv, &b, ib, 1, step, bx, by, white);                                 /* B faces left */
        actor(cv, &a, ia, 2, step, ax, ay, 0);                                     /* A faces right */
        if (h >= 0 && h / 2 < nfx) blit(cv, &fx, (h / 2) * fx.h, 0, fx.h, fx.h, 88, 14, 96, 96, 0);
        for (int y = 0; y < LH * k; y++) for (int x = 0; x < LW * k; x++) memcpy(big + 4 * ((size_t)y * LW * k + x), cv + 4 * ((y / k) * LW + x / k), 4);
        size_t n = (size_t)LW * k * LH * k * 4, sent = 0; ssize_t w;
        while (sent < n && (w = write(out, big + sent, n - sent)) > 0) sent += (size_t)w;
        if (sent != n) { fprintf(stderr, "battle_gif_op: ffmpeg stopped\n"); return 1; }
    }
    close(out); if (done(c)) return 1;
    printf("%s\n", argv[6]); return 0;
}
