/* race_terrain.c - THE GROUND UNDER A CAR as PURE functions (2026-12-24, owner: "make cars climb terrain"). Text-included by races_driver.c and race_terrain_op.c.
 * The ground is the page's map.txt: a hill cell is a glyph whose level L (1..12) is rl_level_of (race_relief.c); a road or plain cell is level 0. A cell's top is at height L (levels = metres) at its CENTRE; between centres the height is the BILINEAR blend of the four nearest cell centres, so a car glides up the one-metre terraces instead of hopping, and it reads exactly L at a cell centre. Outside the board the height is 0.
 *   double rt_h(const char *map, int W, int H, double x, double z)                      the ground height at (x, z) in levels (metres)
 *   double rt_grade(const char *map, int W, int H, double x, double z, double yaw, double d)   rise over run along the heading yaw (forward = cos, sin in x, z), a central difference over +-d metres (+ uphill)
 * The driver feeds the grade to race_step_g (gravity along the slope, tyre static friction) and the height to the events row (13th field fy). Honest limit: the car is a point on the ground (no pitch, no wheel contact, no airborne). */
#ifndef RACE_TERRAIN_C
#define RACE_TERRAIN_C
#include <math.h>
#include "race_relief.c"
static double rt_cell(const char *map, int W, int H, int i, int j) {
    if (i < 0) { i = 0; } if (j < 0) { j = 0; } if (i >= W) { i = W - 1; } if (j >= H) { j = H - 1; }
    return (double)rl_level_of(map[(size_t)j * W + i]);
}
__attribute__((unused)) static double rt_h(const char *map, int W, int H, double x, double z) {
    if (!map || W < 2 || H < 2 || x < 0 || z < 0 || x > W || z > H) { return 0.0; }
    double u = x - 0.5, v = z - 0.5; int i = (int)floor(u), j = (int)floor(v); double fu = u - i, fv = v - j;
    double a = rt_cell(map, W, H, i, j), b = rt_cell(map, W, H, i + 1, j), c = rt_cell(map, W, H, i, j + 1), d = rt_cell(map, W, H, i + 1, j + 1);
    return (a * (1 - fu) + b * fu) * (1 - fv) + (c * (1 - fu) + d * fu) * fv;
}
__attribute__((unused)) static double rt_grade(const char *map, int W, int H, double x, double z, double yaw, double d) {
    if (d < 0.1) { d = 0.1; }
    return (rt_h(map, W, H, x + cos(yaw) * d, z + sin(yaw) * d) - rt_h(map, W, H, x - cos(yaw) * d, z - sin(yaw) * d)) / (2.0 * d);
}
#endif
