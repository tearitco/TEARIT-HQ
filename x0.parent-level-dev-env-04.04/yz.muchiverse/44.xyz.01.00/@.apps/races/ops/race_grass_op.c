/* race_grass_op - paints ONE GRASS TILE into a desk's atlas cells.rgba (2026-12-24): the shared atlas (Charleston/RPG Maker tiles) has road, sand, brick and bushes on white, but no ground that looks like land. Usage: race_grass_op <cells.rgba> [tile = 1]. The atlas is 16 tiles of 48 x 48 in one row (768 x 48 RGBA = 147456 bytes); any other size is refused (exit 3). Deterministic: a base green with hashed per-pixel variation and darker blades; the same input gives the same bytes (case race_relief). Exit 0 | 2 usage or tile out of 0..15 | 3 wrong file | 6 write failed. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/race_grass_op.+x ops/race_grass_op.c */
#include <stdio.h>
#include <stdlib.h>
static unsigned hh(unsigned a, unsigned b) { unsigned x = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u); x ^= x >> 15; x *= 0x85EBCA6Bu; x ^= x >> 13; x *= 0xC2B2AE35u; x ^= x >> 16; return x; }
int main(int argc, char **argv) {
    if (argc < 2) { fputs("usage: race_grass_op <cells.rgba> [tile]\n", stderr); return 2; }
    int tile = argc > 2 ? atoi(argv[2]) : 1; if (tile < 0 || tile > 15) { fputs("race_grass_op: tile 0..15\n", stderr); return 2; }
    FILE *f = fopen(argv[1], "rb"); if (!f) return 3;
    static unsigned char buf[768 * 48 * 4 + 8]; size_t got = fread(buf, 1, sizeof buf, f); fclose(f);
    if (got != 768 * 48 * 4) { fprintf(stderr, "race_grass_op: %s is %zu bytes, an atlas of 16 tiles of 48 x 48 is %d\n", argv[1], got, 768 * 48 * 4); return 3; }
    for (int py = 0; py < 48; py++) for (int px = 0; px < 48; px++) { unsigned h = hh((unsigned)(py * 48 + px), 77u); int v = (int)(h % 33u) - 16, blade = (h >> 8) % 11u == 0;
        unsigned char *p = buf + ((size_t)py * 768 + (size_t)tile * 48 + (size_t)px) * 4; int r = 84 + v / 2, g = 140 + v, b = 56 + v / 2; if (blade) { r -= 24; g -= 30; b -= 16; }
        p[0] = (unsigned char)r; p[1] = (unsigned char)g; p[2] = (unsigned char)b; p[3] = 255; }
    f = fopen(argv[1], "wb"); if (!f) return 6; size_t wr = fwrite(buf, 1, 768 * 48 * 4, f); if (fclose(f) || wr != 768 * 48 * 4) return 6; return 0;
}
