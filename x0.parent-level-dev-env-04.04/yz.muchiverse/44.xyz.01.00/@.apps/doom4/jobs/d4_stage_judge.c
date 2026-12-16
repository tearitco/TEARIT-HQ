/* Fails until doom4_stage_op.c paints the hero helmet gold pixel. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int fail(const char *m) { fprintf(stderr, "FAIL %s\nJUDGE FAILED\n", m); return 1; }
static int pix(const unsigned char *p, int w, int x, int y, int r, int g, int b) {
    const unsigned char *q = p + (y * w + x) * 3;
    return q[0] == r && q[1] == g && q[2] == b;
}
int main(void) {
    FILE *f;
    char hdr[64];
    unsigned char *buf;
    int n, w = 0, h = 0, maxv = 0;
    int rc = system("test -f doom4_stage_op.c");
    if (rc != 0) return fail("doom4_stage_op.c missing");
    rc = system("gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o s.bin doom4_stage_op.c");
    if (rc != 0) return fail("compile");
    rc = system("./s.bin; test $? -eq 2");
    if (rc != 0) return fail("no-args must exit 2");
    f = fopen("scene.txt", "w");
    if (!f) return fail("scene");
    fputs("TILE | floor.pdl | 4\nPLACE | hero.pdl | 80 | 40 | 10\n", f);
    fclose(f);
    rc = system("./s.bin . scene.txt out.ppm");
    if (rc != 0) return fail("run");
    f = fopen("out.ppm", "rb");
    if (!f) return fail("ppm missing");
    if (!fgets(hdr, sizeof hdr, f) || strcmp(hdr, "P6\n")) return fail("magic");
    if (!fgets(hdr, sizeof hdr, f)) return fail("size");
    if (sscanf(hdr, "%d %d", &w, &h) != 2 || w != 640 || h != 360) return fail("dims");
    if (!fgets(hdr, sizeof hdr, f) || sscanf(hdr, "%d", &maxv) != 1 || maxv != 255) return fail("maxv");
    n = w * h * 3;
    buf = malloc((size_t)n);
    if (!buf || (int)fread(buf, 1, (size_t)n, f) != n) return fail("body");
    fclose(f);
    /* hero row 0 is ".......GG......."; scale 10 at (80,40); sample inside the first G */
    if (!pix(buf, w, 80 + 7 * 10 + 1, 40 + 1, 198, 164, 62)) return fail("helmet gold");
    /* floor.pdl row 0 is all C (42,46,52); scale 4 covers the corner */
    if (!pix(buf, w, 0, 0, 42, 46, 52)) return fail("floor corner");
    /* corner may be a floor tile; either bg (if tile empty) or a floor PAL is ok.
       Helmet check is the proof. Empty-dot cell near hero must stay floor or bg, not gold. */
    if (pix(buf, w, 80 + 1, 40 + 1, 198, 164, 62)) return fail("dot painted gold");
    printf("JUDGE PASSED\n");
    return 0;
}
