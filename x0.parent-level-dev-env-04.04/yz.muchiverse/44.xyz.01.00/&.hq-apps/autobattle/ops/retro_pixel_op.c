/* retro_pixel_op.c - generic "retro pixel art" filter. Self-contained (house std: no shared .h), one process per call, files in / files out.
 * Turns smooth or flat art into 8-bit looking art: a FIXED PALETTE (every picture shares the same colours, so a whole game looks cohesive), ORDERED
 * DITHERING (the grainy gradients of old consoles), and a dark 1 px OUTLINE where opaque pixels touch transparency.
 *
 *   retro_pixel_op raw <in.raw> <out.raw> <w> <h> [options]     raw RGBA, 4 bytes/pixel (what a khtpm <canvas sprite=".../x.raw"> shows)
 *   retro_pixel_op csv <in.csv> <out.csv>        [options]      house sprite.csv: '# ...' header lines (kept), then r,g,b,a per pixel, row-major, side = sqrt(n)
 *   options:  --pal db32|pico8|gb4|nes   (default db32)         palette (DawnBringer 32 / PICO-8 / Game Boy 4 / small NES-like set)
 *             --spread N   (default 22)  dither strength in 0..255 colour steps (0 = hard banding, 40 = very grainy)
 *             --block N    (default 1)   dither cell size in pixels (2 = chunkier grain)
 *             --outline 0|1 (default 1)  dark outline on opaque pixels that border a transparent one
 *             --alpha N    (default 128) alpha cut: below = transparent, at or above = opaque (pixel art has no half-transparent pixels)
 * Reusable by any house game: autobattle runs it on every frame's scenery; run it by hand on a sprite folder to restyle art:
 *   for f in sprites/e*.csv; do retro_pixel_op csv $f out/$(basename $f) --pal db32; done
 * Palettes: DawnBringer-32 (DB32) by Richard Fhager, PICO-8 16 colours by Lexaloffle: both are free to use as palettes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static const unsigned DB32[32] = {0x000000,0x222034,0x45283c,0x663931,0x8f563b,0xdf7126,0xd9a066,0xeec39a,0xfbf236,0x99e550,0x6abe30,0x37946e,0x4b692f,0x524b24,0x323c39,0x3f3f74,
                                  0x306082,0x5b6ee1,0x639bff,0x5fcde4,0xcbdbfc,0xffffff,0x9badb7,0x847e87,0x696a6a,0x595652,0x76428a,0xac3232,0xd95763,0xd77bba,0x8f974a,0x8a6f30};
static const unsigned PICO8[16] = {0x000000,0x1d2b53,0x7e2553,0x008751,0xab5236,0x5f574f,0xc2c3c7,0xfff1e8,0xff004d,0xffa300,0xffec27,0x00e436,0x29adff,0x83769c,0xff77a8,0xffccaa};
static const unsigned GB4[4] = {0x0f380f,0x306230,0x8bac0f,0x9bbc0f};
static const unsigned NES[20] = {0x000000,0xfcfcfc,0xbcbcbc,0x7c7c7c,0xa80020,0xf83800,0xfc9838,0xfcd800,0x00a800,0x58d854,0x006800,0x0058f8,0x3cbcfc,0xa4e4fc,0x6844fc,0xd800cc,0xf878f8,0x503000,0xac7c00,0x881400};
static const unsigned char BAYER[4][4] = {{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
static const unsigned *PAL = DB32; static int NPAL = 32;

static int nearest(int r, int g, int b) {
    int best = 0; long long bd = 1LL << 60;
    for (int i = 0; i < NPAL; i++) { int pr = (PAL[i] >> 16) & 255, pg = (PAL[i] >> 8) & 255, pb = PAL[i] & 255;
        long long dr = r - pr, dg = g - pg, db = b - pb, rm = (r + pr) / 2;                         /* "redmean" weighted distance: close to how eyes see colour */
        long long d = ((512 + rm) * dr * dr >> 8) + 4 * dg * dg + ((767 - rm) * db * db >> 8); if (d < bd) { bd = d; best = i; } }
    return best;
}
static void filter(unsigned char *px, int w, int h, int spread, int block, int outline, int acut) {
    unsigned char *src = (unsigned char *)malloc((size_t)w * h * 4); memcpy(src, px, (size_t)w * h * 4);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { unsigned char *p = px + 4 * ((size_t)y * w + x), *s = src + 4 * ((size_t)y * w + x);
        if (s[3] < acut) { p[0] = p[1] = p[2] = p[3] = 0; continue; }
        int t = (BAYER[(y / block) & 3][(x / block) & 3] * 2 - 15) * spread / 16;               /* -spread .. +spread */
        int r = s[0] + t, g = s[1] + t, b = s[2] + t; r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
        unsigned c = PAL[nearest(r, g, b)]; p[0] = (c >> 16) & 255; p[1] = (c >> 8) & 255; p[2] = c & 255; p[3] = 255; }
    if (outline) {                                                                              /* darken opaque pixels that touch transparency (silhouette line) */
        memcpy(src, px, (size_t)w * h * 4);
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { unsigned char *s = src + 4 * ((size_t)y * w + x); if (!s[3]) continue;
            int edge = 0; if (x > 0 && !src[4 * ((size_t)y * w + x - 1) + 3]) edge = 1; if (x < w - 1 && !src[4 * ((size_t)y * w + x + 1) + 3]) edge = 1;
            if (y > 0 && !src[4 * ((size_t)(y - 1) * w + x) + 3]) edge = 1; if (y < h - 1 && !src[4 * ((size_t)(y + 1) * w + x) + 3]) edge = 1;
            if (!edge) continue; unsigned c = PAL[nearest(s[0] * 38 / 100, s[1] * 38 / 100, s[2] * 42 / 100)]; unsigned char *p = px + 4 * ((size_t)y * w + x);
            p[0] = (c >> 16) & 255; p[1] = (c >> 8) & 255; p[2] = c & 255; } }
    free(src);
}
int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: retro_pixel_op raw <in> <out> <w> <h> [opts] | csv <in> <out> [opts]   (see header comment)\n"); return 2; }
    int spread = 22, block = 1, outline = 1, acut = 128, first = 4; const char *mode = argv[1];
    int w = 0, h = 0; if (!strcmp(mode, "raw")) { if (argc < 6) return 2; w = atoi(argv[4]); h = atoi(argv[5]); first = 6; }
    for (int i = first; i + 1 < argc; i += 2) { const char *k = argv[i], *v = argv[i + 1];
        if (!strcmp(k, "--spread")) spread = atoi(v); else if (!strcmp(k, "--block")) block = atoi(v) < 1 ? 1 : atoi(v); else if (!strcmp(k, "--outline")) outline = atoi(v);
        else if (!strcmp(k, "--alpha")) acut = atoi(v);
        else if (!strcmp(k, "--pal")) { if (!strcmp(v, "pico8")) { PAL = PICO8; NPAL = 16; } else if (!strcmp(v, "gb4")) { PAL = GB4; NPAL = 4; } else if (!strcmp(v, "nes")) { PAL = NES; NPAL = 20; } else { PAL = DB32; NPAL = 32; } } }
    if (!strcmp(mode, "raw")) {
        size_t n = (size_t)w * h * 4; unsigned char *buf = (unsigned char *)malloc(n); FILE *f = fopen(argv[2], "rb"); if (!f || fread(buf, 1, n, f) != n) { fprintf(stderr, "retro: cannot read %s\n", argv[2]); return 1; } fclose(f);
        filter(buf, w, h, spread, block, outline, acut); f = fopen(argv[3], "wb"); if (!f) return 1; fwrite(buf, 1, n, f); fclose(f); free(buf); return 0; }
    if (!strcmp(mode, "csv")) {
        FILE *f = fopen(argv[2], "r"); if (!f) { fprintf(stderr, "retro: cannot read %s\n", argv[2]); return 1; }
        static char hdr[64][160]; int nh = 0, cap = 1 << 16, n = 0; unsigned char *buf = (unsigned char *)malloc((size_t)cap * 4); char l[200];
        while (fgets(l, sizeof l, f)) { if (l[0] == '#' && nh < 64) { snprintf(hdr[nh++], 160, "%s", l); continue; } int r, g, b, a; if (sscanf(l, "%d,%d,%d,%d", &r, &g, &b, &a) == 4 && n < cap) { buf[n * 4] = (unsigned char)r; buf[n * 4 + 1] = (unsigned char)g; buf[n * 4 + 2] = (unsigned char)b; buf[n * 4 + 3] = (unsigned char)a; n++; } }
        fclose(f); int side = (int)(sqrt((double)n) + 0.5); if (side * side != n) { fprintf(stderr, "retro: %d pixels is not square\n", n); return 1; }
        filter(buf, side, side, spread, block, outline, acut); f = fopen(argv[3], "w"); if (!f) return 1;
        for (int i = 0; i < nh; i++) fputs(hdr[i], f); for (int i = 0; i < n; i++) fprintf(f, "%d,%d,%d,%d\n", buf[i * 4], buf[i * 4 + 1], buf[i * 4 + 2], buf[i * 4 + 3]); fclose(f); free(buf); return 0; }
    fprintf(stderr, "retro: unknown mode %s\n", mode); return 2;
}
