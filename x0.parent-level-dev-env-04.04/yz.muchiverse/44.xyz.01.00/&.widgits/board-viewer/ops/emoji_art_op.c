/* emoji_art_op - draws the pictures the emoji view uses: for every hex in emoji_view.pdl (and any given on the command line) a 64 x 64 RGBA file <out-dir>/<HEX>.rgba.
 * A JOINED emoji (nurse 1F469-200D-2695-FE0F) is ONE glyph: the codepoints are shaped with HarfBuzz before FreeType draws, so it does not come out as a plain woman (the old first-codepoint limit).
 * HarfBuzz has no dev headers on the house machines, so the few calls are declared here and the library is opened at run time.
 * Usage: emoji_art_op <emoji_view.pdl|-> <out-dir> [HEX ...]     build: gcc -O2 -o emoji_art_op emoji_art_op.c $(pkg-config --cflags --libs freetype2) -ldl */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <dlfcn.h>
#include <ft2build.h>
#include FT_FREETYPE_H

typedef struct { uint32_t codepoint, mask, cluster, v1, v2; } HbInfo;
static void *(*hb_blob_file)(const char *);
static void *(*hb_face)(void *, unsigned);
static void *(*hb_font)(void *);
static void *(*hb_buf)(void);
static void (*hb_add)(void *, const uint32_t *, int, unsigned, int);
static void (*hb_guess)(void *);
static void (*hb_shape_)(void *, void *, const void *, unsigned);
static HbInfo *(*hb_infos)(void *, unsigned *);

/* the glyph of one "1F469-200D-2695-FE0F" string; 0 = the font has no single picture for it */
static unsigned glyph_of(void *font, const char *seq) {
    uint32_t cp[16]; int n = 0;
    for (const char *p = seq; *p && n < 16; ) { char *e; cp[n++] = (uint32_t)strtoul(p, &e, 16); if (e == p) return 0; p = *e == '-' ? e + 1 : e; }
    if (!n) return 0;
    void *b = hb_buf(); hb_add(b, cp, n, 0, n); hb_guess(b); hb_shape_(font, b, NULL, 0);
    unsigned m = 0; HbInfo *g = hb_infos(b, &m);
    unsigned first = 0, shown = 0;
    for (unsigned i = 0; i < m; i++) if (g[i].codepoint > 3) { if (!shown) first = g[i].codepoint; shown++; }
    return shown == 1 ? first : 0;
}

static int draw_one(FT_Face face, void *font, const char *seq, const char *dir) {
    unsigned gid = glyph_of(font, seq);
    if (!gid || FT_Load_Glyph(face, gid, FT_LOAD_COLOR) || FT_Render_Glyph(face->glyph, FT_RENDER_MODE_NORMAL)) return 0;
    FT_Bitmap *bm = &face->glyph->bitmap;
    if (bm->pixel_mode != FT_PIXEL_MODE_BGRA || !bm->width || !bm->rows) return 0;
    static unsigned char out[64 * 64 * 4]; memset(out, 0, sizeof out);
    int side = (int)(bm->width > bm->rows ? bm->width : bm->rows);
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
        unsigned r = 0, g = 0, b = 0, a = 0, n = 0;
        int x0 = x * side / 64 - (side - (int)bm->width) / 2, x1 = (x + 1) * side / 64 - (side - (int)bm->width) / 2;
        int y0 = y * side / 64 - (side - (int)bm->rows) / 2, y1 = (y + 1) * side / 64 - (side - (int)bm->rows) / 2;
        for (int j = y0; j < (y1 > y0 ? y1 : y0 + 1); j++) for (int i = x0; i < (x1 > x0 ? x1 : x0 + 1); i++) {
            n++;
            if (i < 0 || j < 0 || i >= (int)bm->width || j >= (int)bm->rows) continue;
            const unsigned char *s = bm->buffer + j * bm->pitch + i * 4;      /* BGRA, colour already multiplied by alpha */
            b += s[0]; g += s[1]; r += s[2]; a += s[3];
        }
        unsigned char *d = out + (y * 64 + x) * 4;
        if (!a) continue;
        d[0] = (unsigned char)(r * 255 / a > 255 ? 255 : r * 255 / a); d[1] = (unsigned char)(g * 255 / a > 255 ? 255 : g * 255 / a); d[2] = (unsigned char)(b * 255 / a > 255 ? 255 : b * 255 / a); d[3] = (unsigned char)(a / n);
    }
    char p[4096]; snprintf(p, sizeof p, "%s/%s.rgba", dir, seq);
    FILE *f = fopen(p, "wb"); if (!f) return 0;
    int ok = fwrite(out, 1, sizeof out, f) == sizeof out; fclose(f); return ok;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: emoji_art_op <emoji_view.pdl|-> <out-dir> [HEX ...]\n"); return 2; }
    const char *fontp = getenv("EMOJI_FONT") ? getenv("EMOJI_FONT") : "/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf";
    void *hb = dlopen("libharfbuzz.so.0", RTLD_NOW);
    if (!hb) { fprintf(stderr, "emoji_art_op: no libharfbuzz.so.0\n"); return 1; }
    *(void **)&hb_blob_file = dlsym(hb, "hb_blob_create_from_file"); *(void **)&hb_face = dlsym(hb, "hb_face_create"); *(void **)&hb_font = dlsym(hb, "hb_font_create");
    *(void **)&hb_buf = dlsym(hb, "hb_buffer_create"); *(void **)&hb_add = dlsym(hb, "hb_buffer_add_utf32"); *(void **)&hb_guess = dlsym(hb, "hb_buffer_guess_segment_properties");
    *(void **)&hb_shape_ = dlsym(hb, "hb_shape"); *(void **)&hb_infos = dlsym(hb, "hb_buffer_get_glyph_infos");
    if (!hb_blob_file || !hb_face || !hb_font || !hb_buf || !hb_add || !hb_guess || !hb_shape_ || !hb_infos) { fprintf(stderr, "emoji_art_op: HarfBuzz is too old\n"); return 1; }
    FT_Library lib; FT_Face face;
    if (FT_Init_FreeType(&lib) || FT_New_Face(lib, fontp, 0, &face) || !face->num_fixed_sizes || FT_Select_Size(face, 0)) { fprintf(stderr, "emoji_art_op: cannot use %s\n", fontp); return 1; }
    void *font = hb_font(hb_face(hb_blob_file(fontp), 0));
    int made = 0, bad = 0;
    FILE *f = strcmp(argv[1], "-") ? fopen(argv[1], "r") : NULL;
    char l[256];
    while (f && fgets(l, sizeof l, f)) {
        char a[48], h[40];
        if (sscanf(l, "TONE | %*d %*d %*d | %39s", h) != 1 && sscanf(l, "NAME | %47s | %39s", a, h) != 2 && sscanf(l, "GLYPH | %47s | %39s", a, h) != 2 && sscanf(l, "PIECE | %*s | %*s | %39s", h) != 1) continue;
        if (!strcmp(h, "-")) continue;
        if (draw_one(face, font, h, argv[2])) made++; else { fprintf(stderr, "emoji_art_op: no picture for %s\n", h); bad++; }
    }
    if (f) fclose(f);
    for (int i = 3; i < argc; i++) if (draw_one(face, font, argv[i], argv[2])) made++; else { fprintf(stderr, "emoji_art_op: no picture for %s\n", argv[i]); bad++; }
    printf("emoji_art_op: %d drawn, %d failed\n", made, bad);
    return bad ? 1 : 0;
}
