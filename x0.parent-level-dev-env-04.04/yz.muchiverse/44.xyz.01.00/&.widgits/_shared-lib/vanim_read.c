/* DRAFTED 2026-12-22 by the free worker opencode/subq-savant-1.4-free (job vanim on jb, task @.apps/doom/jobs/vanim.task.txt), judged by vanim_judge.txt, READ line by line and accepted by Claude; harness case vanim. Step S4a of D258: the .vanim file format. Text-included by the engine (bv_render_3d.c) and by vanim_op.c. */
/* vanim_read.c - reader for .vanim baked voxel animation files.
 *
 * This file is meant to be text-included (a game engine or vanim_op.c does
 * #include "vanim_read.c"): it has no main and every function is static.
 * All integers in the format are little-endian and are decoded byte by byte,
 * never by casting a struct over the buffer.
 */
#ifndef VANIM_READ_C
#define VANIM_READ_C

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int dx, dy, dz, nclips;
    unsigned int total_frames, total_voxels;
    long long size;
    long long clip_off, frame_off, voxel_off;
    unsigned char *buf;
} Vanim;

static unsigned int vanim_u16le(const unsigned char *p)
{
    return (unsigned int)p[0] | ((unsigned int)p[1] << 8);
}

static unsigned int vanim_u32le(const unsigned char *p)
{
    return (unsigned int)p[0] | ((unsigned int)p[1] << 8) |
           ((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
}

static int vanim_load(const char *path, Vanim *v)
{
    FILE *f;
    long sz;
    size_t got;
    unsigned long long need, seen;
    int i;

    if (!v)
        return 1;
    memset(v, 0, sizeof *v);
    if (!path)
        return 1;
    f = fopen(path, "rb");
    if (!f)
        return 1;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 1; }
    sz = ftell(f);
    if (sz < 0) { fclose(f); return 1; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return 1; }
    if (sz < 24) { fclose(f); return 1; }
    v->buf = malloc((size_t)sz);
    if (!v->buf) { fclose(f); return 1; }
    got = fread(v->buf, 1, (size_t)sz, f);
    fclose(f);
    if (got != (size_t)sz) {
        free(v->buf);
        memset(v, 0, sizeof *v);
        return 1;
    }
    v->size = (long long)sz;

    if (memcmp(v->buf, "VANM", 4) != 0)
        goto bad;
    if (vanim_u32le(v->buf + 4) != 1)
        goto bad;
    v->dx = (int)vanim_u16le(v->buf + 8);
    v->dy = (int)vanim_u16le(v->buf + 10);
    v->dz = (int)vanim_u16le(v->buf + 12);
    v->nclips = (int)vanim_u16le(v->buf + 14);
    v->total_frames = vanim_u32le(v->buf + 16);
    v->total_voxels = vanim_u32le(v->buf + 20);
    v->clip_off = 24;
    v->frame_off = 24 + 32 * (long long)v->nclips;
    v->voxel_off = v->frame_off + 8 * (long long)v->total_frames;

    need = 24ull + 32ull * (unsigned long long)v->nclips +
           8ull * (unsigned long long)v->total_frames +
           6ull * (unsigned long long)v->total_voxels;
    if (need != (unsigned long long)v->size)
        goto bad;

    seen = 0;
    for (i = 0; i < v->nclips; i++) {
        const unsigned char *c = v->buf + v->clip_off + 32 * (long long)i;
        if (!memchr(c, 0, 24))
            goto bad;
        seen += vanim_u16le(c + 26);
        if (seen > (unsigned long long)v->total_frames)
            goto bad;
    }
    if (seen != (unsigned long long)v->total_frames)
        goto bad;

    for (unsigned int fi = 0; fi < v->total_frames; fi++) {
        const unsigned char *fr = v->buf + v->frame_off + 8 * (long long)fi;
        unsigned long long off = vanim_u32le(fr);
        unsigned long long cnt = vanim_u32le(fr + 4);
        if (off + cnt > (unsigned long long)v->total_voxels)
            goto bad;
    }

    for (unsigned int vi = 0; vi < v->total_voxels; vi++) {
        const unsigned char *p = v->buf + v->voxel_off + 6 * (long long)vi;
        if (p[0] >= v->dx || p[1] >= v->dy || p[2] >= v->dz)
            goto bad;
    }

    return 0;
bad:
    free(v->buf);
    memset(v, 0, sizeof *v);
    return 1;
}

static void vanim_free(Vanim *v)
{
    if (!v)
        return;
    free(v->buf);
    memset(v, 0, sizeof *v);
}

static int vanim_clip_index(const Vanim *v, const char *name)
{
    int i;

    if (!v || !v->buf || !name)
        return -1;
    for (i = 0; i < v->nclips; i++) {
        const unsigned char *c = v->buf + v->clip_off + 32 * (long long)i;
        if (strncmp((const char *)c, name, 24) == 0)
            return i;
    }
    return -1;
}

static const unsigned char *vanim_pick(const Vanim *v, int clip, long long t_ms,
                                       int *count, int *frame_index)
{
    const unsigned char *c, *fr;
    long long idx, start;
    unsigned int fps, nframes, off, cnt;
    int i;

    if (count)
        *count = 0;
    if (frame_index)
        *frame_index = -1;
    if (!v || !v->buf || clip < 0 || clip >= v->nclips)
        return NULL;
    c = v->buf + v->clip_off + 32 * (long long)clip;
    fps = vanim_u16le(c + 24);
    nframes = vanim_u16le(c + 26);
    if (nframes == 0) {
        if (frame_index)
            *frame_index = 0;
        return NULL;
    }
    if (t_ms < 0)
        t_ms = 0;
    if (fps == 0) {
        idx = 0;
    } else if ((unsigned long long)t_ms >
               (unsigned long long)(LLONG_MAX / (long long)fps)) {
        idx = LLONG_MAX;
    } else {
        idx = t_ms * (long long)fps / 1000;
    }
    if (c[28])
        idx %= (long long)nframes;
    else if (idx > (long long)nframes - 1)
        idx = (long long)nframes - 1;

    start = 0;
    for (i = 0; i < clip; i++)
        start += vanim_u16le(v->buf + v->clip_off + 32 * (long long)i + 26);
    fr = v->buf + v->frame_off + 8 * start + 8 * idx;
    off = vanim_u32le(fr);
    cnt = vanim_u32le(fr + 4);
    if (count)
        *count = cnt > (unsigned int)INT_MAX ? INT_MAX : (int)cnt;
    if (frame_index)
        *frame_index = (int)idx;
    if (cnt == 0)
        return NULL;
    return v->buf + v->voxel_off + 6 * (long long)off;
}

#endif /* VANIM_READ_C */
