/* bv_mesh_sil_test <grid.bin> <w> <h> : paints the silhouette and prints  sil painted=<n> minx=<> maxx=<> miny=<> maxy=<> mat0=<n> mat1=<n> mat2=<n> mat3=<n>  (a pixel is counted in the class of its colour: the test colours are 200/0/0, 0/200/0, 0/0/200, 200/200/0). Harness case bv_mesh_sil. */
#include <stdio.h>
#include "bv_mesh_sil.h"
int main(int argc, char **argv) {
    if (argc != 4) { fprintf(stderr, "usage: bv_mesh_sil_test <grid.bin> <w> <h>\n"); return 2; }
    FILE *f = fopen(argv[1], "rb"); if (!f) { fprintf(stderr, "error: cannot open\n"); return 2; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); unsigned char *b = malloc((size_t)n + 1); if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) return 2; fclose(f);
    int w = atoi(argv[2]), h = atoi(argv[3]); unsigned char *rgb = malloc((size_t)w * h * 3 + 1), *mk = malloc((size_t)w * h + 1);
    float col[3] = { 200 / 255.f, 0, 0 }, gc[7][3] = { { 0, 200 / 255.f, 0 }, { 0, 0, 200 / 255.f }, { 200 / 255.f, 200 / 255.f, 0 }, { 200 / 255.f, 0, 200 / 255.f }, { 0, 200 / 255.f, 200 / 255.f }, { 100 / 255.f, 100 / 255.f, 100 / 255.f }, { 255 / 255.f, 255 / 255.f, 255 / 255.f } };
    if (!bv_mesh_sil(b, (unsigned long)n, w, h, col, gc, rgb, mk)) { printf("sil refused\n"); return 1; }
    int cnt = 0, mnx = w, mxx = -1, mny = h, mxy = -1, mm[4] = { 0, 0, 0, 0 };
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (mk[y * w + x]) {
        cnt++; if (x < mnx) mnx = x; if (x > mxx) mxx = x; if (y < mny) mny = y; if (y > mxy) mxy = y;
        unsigned char *p = rgb + ((size_t)y * w + x) * 3; int c = p[0] > 100 && p[1] > 100 ? 3 : p[0] > 100 ? 0 : p[1] > 100 ? 1 : 2; mm[c]++;
    }
    printf("sil painted=%d minx=%d maxx=%d miny=%d maxy=%d mat0=%d mat1=%d mat2=%d mat3=%d\n", cnt, mnx, mxx, mny, mxy, mm[0], mm[1], mm[2], mm[3]); return 0;
}
