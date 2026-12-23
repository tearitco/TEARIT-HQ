/* rig_skin_check_op <rig_name_dir> <name> (2026-12-23, mini-voxel resolution is DATA): loads <dir>/rig_<name>.skin.csv through the REAL bv_rig.h and prints one line per part:
 *   PART <name> dim=<GX>x<h>x<GZ> voxels=<solid count>   for the front-facing model (fx 0, fz 1), then  MAX <largest side>  and  CAP <BV_RIG_SKIN_MAX>.
 * Exit 0 ok, 3 no skin file. Used by harness case rig_skin_res. Build: gcc -std=gnu11 -O2 -o rig_skin_check_op rig_skin_check_op.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "bv_rig.h"
int main(int argc, char **argv) {
    static const char *pn[6] = { "head", "torso", "rarm", "larm", "rleg", "lleg" }; char nm[300]; int mx = 0;
    if (argc != 3) return 2; snprintf(nm, sizeof nm, "rig_%s", argv[2]);
    for (int p = 0; p < 6; p++) { const unsigned char *v; int d[3]; if (!bv_rig_skin_get(argv[1], nm, 0, 1, p, &v, d)) return 3; int n = 0; for (int i = 0; i < d[0] * d[1] * d[2]; i++) n += v[i * 4 + 3] ? 1 : 0;
        printf("PART %s dim=%dx%dx%d voxels=%d\n", pn[p], d[0], d[1], d[2], n); for (int k = 0; k < 3; k++) if (d[k] > mx) mx = d[k]; }
    printf("MAX %d\nCAP %d\n", mx, BV_RIG_SKIN_MAX); return 0; }
