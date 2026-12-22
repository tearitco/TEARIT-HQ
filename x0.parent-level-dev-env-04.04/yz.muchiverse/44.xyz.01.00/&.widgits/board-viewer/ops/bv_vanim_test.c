/* harness helper: compiles bv_vanim.h alone. usage: bv_vanim_test <desk dir> <rig:name> <state 0..4> <t_ms> <fx> <fz> <hit>
 * prints the model grid voxels as `x y z r g b`, then a count line */
#include "bv_vanim.h"

int main(int argc, char **argv)
{
    static unsigned char m[32 * 32 * 16 * 4];
    (void)bv_va_choose;   /* D259: the cue stamp functions are tested by bv_vanim_clock_test.c; this helper only references them */
    int dim[3], n;
    const BvVanimEnt *e;

    if (argc < 8)
        return 2;
    e = bv_vanim_get(argv[1], argv[2]);
    if (!e) {
        printf("none\n");
        return 3;
    }
    n = bv_vanim_fill(e, atoi(argv[3]), atoll(argv[4]), atoi(argv[5]), atoi(argv[6]), atoi(argv[7]), m, dim);
    printf("dim %d %d %d clips idle=%d hurt=%d dead=%d\n", dim[0], dim[1], dim[2],
           e->clip[BV_VA_IDLE], e->clip[BV_VA_HURT], e->clip[BV_VA_DEAD]);
    printf("scale %.2f\n", (double)e->scale);
    for (int z = 0; z < 16; z++)
        for (int y = 0; y < 32; y++)
            for (int x = 0; x < 32; x++) {
                const unsigned char *q = &m[(((size_t)z * 32 + y) * 32 + x) * 4];
                if (q[3])
                    printf("%d %d %d %d %d %d\n", x, y, z, q[0], q[1], q[2]);
            }
    printf("count %d\n", n);
    return 0;
}
