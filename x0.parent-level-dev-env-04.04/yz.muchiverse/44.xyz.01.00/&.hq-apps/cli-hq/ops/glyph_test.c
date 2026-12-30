/* glyph_test.c - pixel counts of the cli-hq glyphs drawn WITHOUT a font (block elements, braille, symbols, aliases), run by the harness case cli_hq_glyphs. It text-includes the manager with main renamed and calls draw_glyph on one 12 x 18 cell: the lit pixels are counted against HAND values (a quadrant is 6 x 9 = 54 px, a braille dot 2 x 2, a font dot 2 x 2). Build: gcc -std=gnu11 -Wall -Wextra -Werror -Wno-unused-function -O2 -o glyph_test glyph_test.c */
#define main cli_hq_unused_main
#include "cli_hq_manager.c"
#undef main
#include <stdlib.h>
static int lit(uint32_t ch) { memset(g_img, 0, (size_t)g_imgw * g_imgh * 4); draw_glyph(0, 0, ch, 0xFFFFFF, 0x000000); int n = 0; for (int i = 0; i < g_imgw * g_imgh; i++) if (g_img[i * 4] == 255 && g_img[i * 4 + 1] == 255 && g_img[i * 4 + 2] == 255) n++; return n; }
static int bad = 0;
static void expect(const char *what, int got, int want) { printf("%s %s got=%d want=%d\n", got == want ? "PASS" : "FAIL", what, got, want); if (got != want) bad++; }
int main(void) {
    g_imgw = CW; g_imgh = CHH; g_img = calloc((size_t)g_imgw * g_imgh, 4);
    expect("quadrants UL+UR+LL (U+259B)", lit(0x259b), 162); expect("braille all dots (U+28FF)", lit(0x28ff), 32); expect("braille dot 1 (U+2801)", lit(0x2801), 4); expect("braille blank (U+2800)", lit(0x2800), 0);
    expect("lower eighth (U+2581)", lit(0x2581), 24); expect("left three eighths (U+258D)", lit(0x258d), 72); expect("quadrants UR+LL (U+259E)", lit(0x259e), 108);
    expect("asterisk star (U+273B)", lit(0x273b), 76); expect("black circle (U+25CF)", lit(0x25cf), 84); expect("middle dot (U+00B7)", lit(0xb7), 4); expect("chevron (U+276F)", lit(0x276f), 28);
    expect("right curly quote equals ASCII quote", lit(0x2019), lit('\'')); expect("unknown code point equals ?", lit(0x1F600), lit('?'));
    expect("ASCII A still draws (not zero)", lit('A') > 0, 1); expect("full block still full", lit(0x2588), CW * CHH);
    printf("%s\n", bad ? "RESULT FAIL" : "RESULT OK"); return bad ? 1 : 0; }
