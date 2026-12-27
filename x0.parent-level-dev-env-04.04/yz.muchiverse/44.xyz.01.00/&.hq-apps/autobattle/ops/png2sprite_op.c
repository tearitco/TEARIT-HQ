/* png2sprite_op.c - reusable: PNG (any size, RGBA) -> house sprite.csv (what khtpm_entity / <item sprite=> draw).
 * usage: png2sprite_op <in.png> <out.csv> [res=32]
 * Fits the picture inside res x res keeping aspect (centred, transparent padding), box-filter downscale, premultiplied-safe.
 * Output = same text format emoji_xtract writes: '# resolution=N', '# scale=1.0', '# transform=0,0,0', 'r,g,b,a', then N*N rows.
 * Exit: 0 ok, 1 bad usage, 2 cannot read png, 3 cannot write. Uses the vendored ops/lib/stb_image.h (same vendoring as egg-pals). */
#define STB_IMAGE_IMPLEMENTATION
#include "lib/stb_image.h"
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: png2sprite_op <in.png> <out.csv> [res=32]\n"); return 1; }
    int res = argc > 3 ? atoi(argv[3]) : 32; if (res < 4 || res > 256) res = 32;
    int w, h, n; unsigned char *src = stbi_load(argv[1], &w, &h, &n, 4);
    if (!src) { fprintf(stderr, "png2sprite_op: cannot read %s\n", argv[1]); return 2; }
    double sc = (double)res / (w > h ? w : h); int dw = (int)(w * sc + 0.5), dh = (int)(h * sc + 0.5); if (dw < 1) dw = 1; if (dh < 1) dh = 1;
    int ox = (res - dw) / 2, oy = (res - dh) / 2;
    FILE *f = fopen(argv[2], "wb"); if (!f) { stbi_image_free(src); return 3; }
    fprintf(f, "# resolution=%d\n# scale=1.0\n# transform=0,0,0\nr,g,b,a\n", res);
    for (int y = 0; y < res; y++) for (int x = 0; x < res; x++) {
        int sx = x - ox, sy = y - oy; double r = 0, g = 0, b = 0, a = 0; int cnt = 0;
        if (sx >= 0 && sy >= 0 && sx < dw && sy < dh) {
            int x0 = (int)(sx / sc), x1 = (int)((sx + 1) / sc), y0 = (int)(sy / sc), y1 = (int)((sy + 1) / sc);
            if (x1 <= x0) x1 = x0 + 1; if (y1 <= y0) y1 = y0 + 1; if (x1 > w) x1 = w; if (y1 > h) y1 = h;
            for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) { unsigned char *p = src + 4 * (yy * w + xx); double al = p[3]; r += p[0] * al; g += p[1] * al; b += p[2] * al; a += al; cnt++; }
        }
        if (cnt && a > 0) fprintf(f, "%d,%d,%d,%d\n", (int)(r / a + 0.5), (int)(g / a + 0.5), (int)(b / a + 0.5), (int)(a / cnt + 0.5));
        else fprintf(f, "0,0,0,0\n");
    }
    fclose(f); stbi_image_free(src); return 0;
}
