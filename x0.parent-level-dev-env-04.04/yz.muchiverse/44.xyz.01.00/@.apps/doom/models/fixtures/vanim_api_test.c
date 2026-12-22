/* judge helper: exercises the reader API the engine will #include */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vanim_read.c"
int main(int argc, char **argv) {
    Vanim v; if (argc < 3 || vanim_load(argv[1], &v) != 0) { fprintf(stderr, "load failed\n"); return 2; }
    printf("dim=%d,%d,%d clips=%d\n", v.dx, v.dy, v.dz, v.nclips);
    int c = vanim_clip_index(&v, argv[2]); printf("index=%d\n", c); if (c < 0) { vanim_free(&v); return 3; }
    for (int i = 3; i < argc; i++) { int n = 0, f = -1; const unsigned char *p = vanim_pick(&v, c, atoll(argv[i]), &n, &f);
        printf("t=%s frame=%d n=%d", argv[i], f, n); if (n > 0 && p) printf(" first=%d,%d,%d,%d,%d,%d", p[0], p[1], p[2], p[3], p[4], p[5]); printf("\n"); }
    printf("missing=%d\n", vanim_clip_index(&v, "nosuchclip")); vanim_free(&v); return 0;
}
