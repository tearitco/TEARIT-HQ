/* bv_geom_load_test (2026-12-13): checks bv_geom_load.inc.   bv_geom_load_test <geom3d.txt> <vox> <voy> <zoff>   prints one line per loaded shape AFTER placement:
 *   PRISM n=<n> y=<y0>..<y1> rgb=<r,g,b> v=<x,z;...>   CYL c=<x,z> r=<r> y=<y0>..<y1> rgb=..   SEG a=<x,y,z> b=<x,y,z> r=<r> rgb=..   then  COUNT <n>
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -I. -o bv_geom_load_test bv_geom_load_test.c -lm */
#include "bv_gpu_raymarch.h"
#include "bv_geom_load.inc"
int main(int argc, char **argv) {
    if (argc != 5 && argc != 6) { fprintf(stderr, "usage: bv_geom_load_test <geom3d.txt> <vox> <voy> <zoff> [t_sec]   (t_sec: apply SPIN motion at that time before placing)\n"); return 2; }
    static BvGpuGeo g[BV_GPU_MAX_GEO]; int n = bvg_load(argv[1], g, BV_GPU_MAX_GEO);
    for (int i = 0; i < n; i++) {
        if (argc == 6) { BvGpuGeo tmp; bvg_spin(&g[i], atof(argv[5]), &tmp); g[i] = tmp; }
        bvg_place(&g[i], atoi(argv[2]), atoi(argv[3]), atoi(argv[4]));
        if (g[i].kind == 0) { printf("PRISM n=%d y=%.2f..%.2f rgb=%.3f,%.3f,%.3f v=", g[i].n, g[i].y0, g[i].y1, g[i].rgb[0], g[i].rgb[1], g[i].rgb[2]); for (int k = 0; k < g[i].n; k++) printf("%.2f,%.2f%s", g[i].vx[k], g[i].vz[k], k + 1 < g[i].n ? ";" : ""); printf("\n"); }
        else if (g[i].kind == 1) printf("CYL c=%.2f,%.2f r=%.2f y=%.2f..%.2f rgb=%.3f,%.3f,%.3f\n", g[i].a[0], g[i].a[2], g[i].rad, g[i].y0, g[i].y1, g[i].rgb[0], g[i].rgb[1], g[i].rgb[2]);
        else printf("SEG a=%.2f,%.2f,%.2f b=%.2f,%.2f,%.2f r=%.2f rgb=%.3f,%.3f,%.3f\n", g[i].a[0], g[i].a[1], g[i].a[2], g[i].b[0], g[i].b[1], g[i].b[2], g[i].rad, g[i].rgb[0], g[i].rgb[1], g[i].rgb[2]);
    }
    printf("COUNT %d\n", n); return 0;
}
