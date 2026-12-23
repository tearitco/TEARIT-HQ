/* WRITTEN-BY: grok 2026-12-23. Not installed.
 * vanim_wound_op.c - a crater on a baked .vanim (D280, the MODEL rows the box-rig skin does not touch).
 * A .vanim (reader vanim_read.c) is little-endian: magic VANM, version 1, grid dx dy dz, clip records (24-byte name, fps, frame count), then per frame a voxel offset and a count, then voxels of 6 bytes x,y,z,r,g,b. Only voxels that exist are stored. Empty cells are absent, so a frame can be a hollow shell. The figure faces +z (bv_vanim.h).
 *   vanim_wound_op wound <in.vanim> <out.vanim> <r> <g> <b> <depth>
 * The patch is the middle half of the width and the middle half of the height: x from dx/4 to dx/4+dx/2, y the same on dy. The front plane is the greatest z that still has a voxel inside that patch (so a second run cuts deeper: NOT idempotent). Shell s is z = front - s. Voxels with s < depth are removed. Voxels with s == depth are recoloured to r,g,b. Voxels outside the patch are copied. depth 0 or depth greater than the grid dz exits 2 and writes no file. A file that is not a .vanim exits 3. There is no fill mode: a hollow bake has no voxel on the crater floor to paint, and inventing those voxels would be a different file. That change belongs to the bake.
 * Exit: 0 ok (one line `voxels <n>`), 2 usage or a bad depth, 3 not a vanim or cannot write.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -I<. for vanim_read.c> -o vanim_wound_op vanim_wound_op.c
 */
#include "vanim_read.c"
#include <stdio.h>
#include <stdlib.h>

static void put_u16(unsigned char *p, unsigned v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); }
static void put_u32(unsigned char *p, unsigned v) {
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24);
}

int main(int argc, char **argv) {
    (void)vanim_clip_index; (void)vanim_pick;
    if (argc != 8 || strcmp(argv[1], "wound")) return 2;
    int r, g, b, depth;
    char *e;
    r = (int)strtol(argv[4], &e, 10); if (*e || r < 0 || r > 255) return 2;
    g = (int)strtol(argv[5], &e, 10); if (*e || g < 0 || g > 255) return 2;
    b = (int)strtol(argv[6], &e, 10); if (*e || b < 0 || b > 255) return 2;
    depth = (int)strtol(argv[7], &e, 10); if (*e) return 2;
    Vanim v;
    if (vanim_load(argv[2], &v) != 0) return 3;
    if (depth <= 0 || depth > v.dz) { vanim_free(&v); return 2; }
    int x0 = v.dx / 4, x1 = x0 + v.dx / 2;
    int y0 = v.dy / 4, y1 = y0 + v.dy / 2;
    int front = -1;
    for (unsigned vi = 0; vi < v.total_voxels; vi++) {
        const unsigned char *p = v.buf + v.voxel_off + 6 * (long long)vi;
        if (p[0] >= x0 && p[0] < x1 && p[1] >= y0 && p[1] < y1 && p[2] > front) front = p[2];
    }
    if (front < 0) { vanim_free(&v); return 2; }
    unsigned char *vox = malloc(6ull * v.total_voxels);
    unsigned int *counts = calloc(v.total_frames, sizeof(unsigned int));
    if (!vox || !counts) { free(vox); free(counts); vanim_free(&v); return 3; }
    unsigned int kept = 0;
    for (unsigned fi = 0; fi < v.total_frames; fi++) {
        const unsigned char *fr = v.buf + v.frame_off + 8 * (long long)fi;
        unsigned off = vanim_u32le(fr), cnt = vanim_u32le(fr + 4);
        for (unsigned i = 0; i < cnt; i++) {
            const unsigned char *p = v.buf + v.voxel_off + 6ull * (off + i);
            int in = p[0] >= x0 && p[0] < x1 && p[1] >= y0 && p[1] < y1;
            int shell = front - p[2];
            if (in && shell >= 0 && shell < depth) continue;
            unsigned char *d = vox + 6ull * kept;
            memcpy(d, p, 6);
            if (in && shell == depth) { d[3] = (unsigned char)r; d[4] = (unsigned char)g; d[5] = (unsigned char)b; }
            kept++;
            counts[fi]++;
        }
    }
    unsigned long long clips_b = 32ull * (unsigned)v.nclips;
    unsigned long long frames_b = 8ull * v.total_frames;
    unsigned long long vox_b = 6ull * kept;
    unsigned long long size = 24ull + clips_b + frames_b + vox_b;
    unsigned char *out = malloc(size);
    if (!out) { free(vox); free(counts); vanim_free(&v); return 3; }
    memset(out, 0, size);
    memcpy(out, "VANM", 4);
    put_u32(out + 4, 1);
    put_u16(out + 8, (unsigned)v.dx); put_u16(out + 10, (unsigned)v.dy); put_u16(out + 12, (unsigned)v.dz); put_u16(out + 14, (unsigned)v.nclips);
    put_u32(out + 16, v.total_frames);
    put_u32(out + 20, kept);
    memcpy(out + 24, v.buf + v.clip_off, clips_b);
    unsigned acc = 0;
    for (unsigned fi = 0; fi < v.total_frames; fi++) {
        unsigned char *fr = out + 24 + clips_b + 8ull * fi;
        put_u32(fr, acc);
        put_u32(fr + 4, counts[fi]);
        acc += counts[fi];
    }
    memcpy(out + 24 + clips_b + frames_b, vox, vox_b);
    FILE *f = fopen(argv[3], "wb");
    if (!f) { free(out); free(vox); free(counts); vanim_free(&v); return 3; }
    size_t wr = fwrite(out, 1, size, f);
    fclose(f);
    if (wr != size) { remove(argv[3]); free(out); free(vox); free(counts); vanim_free(&v); return 3; }
    printf("voxels %u\n", kept);
    free(out); free(vox); free(counts); vanim_free(&v);
    return 0;
}
