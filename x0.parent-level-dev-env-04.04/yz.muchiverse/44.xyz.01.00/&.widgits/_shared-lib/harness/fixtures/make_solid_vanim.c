/* WRITTEN-BY: grok 2026-12-23. Writes one solid 8x8x8 .vanim: 1 clip, 1 frame, 512 voxels, colour 10 20 30. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void u16(unsigned char *p, unsigned v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); }
static void u32(unsigned char *p, unsigned v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24); }
int main(int argc, char **argv) {
    if (argc != 2) return 2;
    unsigned n = 512;
    unsigned long long size = 24ull + 32ull + 8ull + 6ull * n;
    unsigned char *b = calloc(1, size);
    if (!b) return 3;
    memcpy(b, "VANM", 4); u32(b + 4, 1); u16(b + 8, 8); u16(b + 10, 8); u16(b + 12, 8); u16(b + 14, 1); u32(b + 16, 1); u32(b + 20, n);
    memcpy(b + 24, "idle", 4); u16(b + 24 + 24, 1); u16(b + 24 + 26, 1);
    u32(b + 56, 0); u32(b + 60, n);
    unsigned char *p = b + 64;
    for (int z = 0; z < 8; z++) for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        *p++ = (unsigned char)x; *p++ = (unsigned char)y; *p++ = (unsigned char)z; *p++ = 10; *p++ = 20; *p++ = 30;
    }
    FILE *f = fopen(argv[1], "wb");
    if (!f) return 3;
    fwrite(b, 1, size, f); fclose(f); free(b); return 0;
}
