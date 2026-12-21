/* vol_mesh_op - a stack of voxel slices (raw bytes) -> a surface mesh (OBJ) (2026-12-21; written by hand against jobs/vol_mesh_judge.txt, the free-worker job was still on its first model).
 *   vol_mesh_op mesh <raw> <nx> <ny> <nz> <step> <sx> <sy> <sz> <out.obj>
 * raw = nx*ny*nz bytes, voxel (x,y,z) at x + nx*(y + ny*z), byte > 0 = filled. Blocks of step^3 voxels; a block is filled when MORE THAN HALF of the voxels that exist in it are filled.
 * Every face of a filled block whose neighbour is empty or outside becomes two outward-facing triangles. Vertices sit on the block lattice at (i*step*sx, j*step*sy, k*step*sz);
 * only used vertices are written, in ascending lattice index. stdout: mesh vertices=V triangles=T voxels=N (N = filled blocks). Errors: stderr, exit 2, no output file. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void die(const char *m, const char *tmp) {
    fprintf(stderr, "error: %s\n", m);
    if (tmp) remove(tmp);
    exit(2);
}

static long to_int(const char *s) {
    char *e;
    long v = strtol(s, &e, 10);
    if (e == s || *e || v < 1) return -1;
    return v;
}
static double to_pos(const char *s) {
    char *e;
    double v = strtod(s, &e);
    if (e == s || *e || !(v > 0)) return -1;
    return v;
}

int main(int argc, char **argv) {
    if (argc != 11 || strcmp(argv[1], "mesh")) die("usage: vol_mesh_op mesh <raw> <nx> <ny> <nz> <step> <sx> <sy> <sz> <out.obj>", NULL);
    long nx = to_int(argv[3]), ny = to_int(argv[4]), nz = to_int(argv[5]), step = to_int(argv[6]);
    double sx = to_pos(argv[7]), sy = to_pos(argv[8]), sz = to_pos(argv[9]);
    if (nx < 1 || ny < 1 || nz < 1 || step < 1) die("nx, ny, nz and step must be integers >= 1", NULL);
    if (sx < 0 || sy < 0 || sz < 0) die("sx, sy and sz must be numbers > 0", NULL);
    if ((double)nx * (double)ny * (double)nz > 2000000000.0) die("volume too large", NULL);
    size_t total = (size_t)nx * (size_t)ny * (size_t)nz;
    FILE *f = fopen(argv[2], "rb");
    if (!f) die("cannot read the raw file", NULL);
    uint8_t *raw = malloc(total);
    if (!raw) die("out of memory", NULL);
    size_t got = fread(raw, 1, total, f);
    int extra = fgetc(f) != EOF;
    fclose(f);
    if (got != total || extra) die("raw size is not nx*ny*nz", NULL);
    long bx = (nx + step - 1) / step, by = (ny + step - 1) / step, bz = (nz + step - 1) / step;
    uint8_t *fill = calloc((size_t)bx * (size_t)by * (size_t)bz, 1);
    if (!fill) die("out of memory", NULL);
    long nfilled = 0;
    for (long k = 0; k < bz; k++) {
        for (long j = 0; j < by; j++) {
            for (long i = 0; i < bx; i++) {
                long x1 = (i + 1) * step < nx ? (i + 1) * step : nx, y1 = (j + 1) * step < ny ? (j + 1) * step : ny, z1 = (k + 1) * step < nz ? (k + 1) * step : nz;
                long have = 0, on = 0;
                for (long z = k * step; z < z1; z++) {
                    for (long y = j * step; y < y1; y++) {
                        const uint8_t *row = raw + (size_t)nx * ((size_t)y + (size_t)ny * (size_t)z);
                        for (long x = i * step; x < x1; x++) {
                            have++;
                            if (row[x]) on++;
                        }
                    }
                }
                if (on * 2 > have) {
                    fill[(size_t)i + (size_t)bx * ((size_t)j + (size_t)by * (size_t)k)] = 1;
                    nfilled++;
                }
            }
        }
    }
    free(raw);
    long lx = bx + 1, ly = by + 1, lz = bz + 1;
    int32_t *vid = calloc((size_t)lx * (size_t)ly * (size_t)lz, sizeof *vid);
    if (!vid) die("out of memory", NULL);
#define FL(i, j, k) ((i) >= 0 && (j) >= 0 && (k) >= 0 && (i) < bx && (j) < by && (k) < bz && fill[(size_t)(i) + (size_t)bx * ((size_t)(j) + (size_t)by * (size_t)(k))])
#define LI(i, j, k) ((size_t)(i) + (size_t)lx * ((size_t)(j) + (size_t)ly * (size_t)(k)))
    /* corner offsets of the six faces, outward counter-clockwise: +x -x +y -y +z -z */
    static const int dir[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    static const int cor[6][4][3] = {
        { { 1, 0, 0 }, { 1, 1, 0 }, { 1, 1, 1 }, { 1, 0, 1 } },
        { { 0, 0, 0 }, { 0, 0, 1 }, { 0, 1, 1 }, { 0, 1, 0 } },
        { { 0, 1, 0 }, { 0, 1, 1 }, { 1, 1, 1 }, { 1, 1, 0 } },
        { { 0, 0, 0 }, { 1, 0, 0 }, { 1, 0, 1 }, { 0, 0, 1 } },
        { { 0, 0, 1 }, { 1, 0, 1 }, { 1, 1, 1 }, { 0, 1, 1 } },
        { { 0, 0, 0 }, { 0, 1, 0 }, { 1, 1, 0 }, { 1, 0, 0 } },
    };
    long ntri = 0;
    for (long k = 0; k < bz; k++) {
        for (long j = 0; j < by; j++) {
            for (long i = 0; i < bx; i++) {
                if (!FL(i, j, k)) continue;
                for (int d = 0; d < 6; d++) {
                    if (FL(i + dir[d][0], j + dir[d][1], k + dir[d][2])) continue;
                    ntri += 2;
                    for (int c = 0; c < 4; c++) vid[LI(i + cor[d][c][0], j + cor[d][c][1], k + cor[d][c][2])] = 1;
                }
            }
        }
    }
    char tmp[4096];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", argv[10]) >= (int)sizeof tmp) die("output path too long", NULL);
    FILE *out = fopen(tmp, "w");
    if (!out) die("cannot write the output", NULL);
    long nv = 0;
    for (long k = 0; k < lz; k++) {
        for (long j = 0; j < ly; j++) {
            for (long i = 0; i < lx; i++) {
                if (!vid[LI(i, j, k)]) continue;
                vid[LI(i, j, k)] = (int32_t)++nv;
                fprintf(out, "v %.6f %.6f %.6f\n", (double)i * (double)step * sx, (double)j * (double)step * sy, (double)k * (double)step * sz);
            }
        }
    }
    for (long k = 0; k < bz; k++) {
        for (long j = 0; j < by; j++) {
            for (long i = 0; i < bx; i++) {
                if (!FL(i, j, k)) continue;
                for (int d = 0; d < 6; d++) {
                    if (FL(i + dir[d][0], j + dir[d][1], k + dir[d][2])) continue;
                    long q[4];
                    for (int c = 0; c < 4; c++) q[c] = vid[LI(i + cor[d][c][0], j + cor[d][c][1], k + cor[d][c][2])];
                    fprintf(out, "f %ld %ld %ld\nf %ld %ld %ld\n", q[0], q[1], q[2], q[0], q[2], q[3]);
                }
            }
        }
    }
    if (fclose(out)) die("cannot write the output", tmp);
    if (rename(tmp, argv[10])) die("cannot move the output into place", tmp);
    printf("mesh vertices=%ld triangles=%ld voxels=%ld\n", nv, ntri, nfilled);
    free(vid);
    free(fill);
    return 0;
}
