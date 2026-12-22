/* DRAFTED 2026-12-22 by the free worker opencode/subq-savant-1.4-free (job vanim on jb, task @.apps/doom/jobs/vanim.task.txt), judged by vanim_judge.txt, READ line by line and accepted by Claude; harness case vanim. Step S4a of D258: the .vanim file format. Text-included by the engine (bv_render_3d.c) and by vanim_op.c. */
/* vanim_op.c - command line tool for .vanim baked voxel animations.
 *
 * Verbs:
 *   vanim_op pack <out.vanim> <spec.pdl>
 *   vanim_op info <file>
 *   vanim_op frame <file> <clip> <t_ms>
 */
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../&.widgits/_shared-lib/vanim_read.c"

#define MAX_CLIPS 16
#define MAX_FRAMES_PER_CLIP 64
#define MAX_TOTAL_FRAMES (MAX_CLIPS * MAX_FRAMES_PER_CLIP)

typedef struct {
    unsigned int offset, count;
} PackFrame;

typedef struct {
    char name[24];
    int fps, loop, nframes;
    unsigned int frame_first;
    char *file[MAX_FRAMES_PER_CLIP];
} PackClip;

typedef struct {
    unsigned char *vox;
    size_t nvox, cap;
} VoxBuf;

static char *trim(char *s)
{
    char *e;

    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')
        s++;
    e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' ||
                     e[-1] == '\r' || e[-1] == '\n'))
        e--;
    *e = '\0';
    return s;
}

static int split_fields(char *line, char **fields, int max)
{
    int n = 0;
    char *p = line;

    for (;;) {
        char *bar;

        if (n >= max)
            return -1;
        bar = strchr(p, '|');
        if (bar)
            *bar = '\0';
        fields[n++] = trim(p);
        if (!bar)
            break;
        p = bar + 1;
    }
    return n;
}

static int parse_long(const char *s, long *out)
{
    char *end;
    long v;

    if (!s || !*s)
        return -1;
    errno = 0;
    v = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0')
        return -1;
    *out = v;
    return 0;
}

static unsigned char *read_whole(const char *path, long long *size)
{
    FILE *f;
    long sz;
    unsigned char *buf;
    size_t got;

    f = fopen(path, "rb");
    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    sz = ftell(f);
    if (sz < 0) { fclose(f); return NULL; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }
    buf = malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return NULL; }
    got = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    if (got != (size_t)sz) {
        free(buf);
        return NULL;
    }
    buf[sz] = '\0';
    if (size)
        *size = (long long)sz;
    return buf;
}

static int vox_add(VoxBuf *vb, const unsigned char *v)
{
    if (vb->nvox == vb->cap) {
        size_t nc = vb->cap ? vb->cap * 2 : 256;
        unsigned char *np = realloc(vb->vox, nc * 6);

        if (!np)
            return -1;
        vb->vox = np;
        vb->cap = nc;
    }
    memcpy(vb->vox + vb->nvox * 6, v, 6);
    vb->nvox++;
    return 0;
}

static int add_frame(const char *path, int dx, int dy, int dz, VoxBuf *vb)
{
    unsigned char *text;
    char *line;
    int rc = -1;

    text = read_whole(path, NULL);
    if (!text)
        return -1;
    line = (char *)text;
    while (line && *line) {
        char *nl = strchr(line, '\n');
        char *tok[8];
        char *p;
        int nt = 0;

        if (nl)
            *nl = '\0';
        trim(line);
        if (*line == '\0' || *line == '#') {
            line = nl ? nl + 1 : NULL;
            continue;
        }
        p = line;
        for (;;) {
            while (*p == ' ' || *p == '\t' || *p == '\r')
                p++;
            if (!*p)
                break;
            if (nt >= 8)
                goto out;
            tok[nt++] = p;
            while (*p && *p != ' ' && *p != '\t' && *p != '\r')
                p++;
            if (*p)
                *p++ = '\0';
        }
        if (nt != 7 || strcmp(tok[0], "V") != 0)
            goto out;
        {
            unsigned char val[6];
            long nums[6];
            int k;

            for (k = 0; k < 6; k++) {
                if (parse_long(tok[k + 1], &nums[k]) != 0)
                    goto out;
                if (nums[k] < 0 || nums[k] > 255)
                    goto out;
            }
            if (nums[0] >= dx || nums[1] >= dy || nums[2] >= dz)
                goto out;
            for (k = 0; k < 6; k++)
                val[k] = (unsigned char)nums[k];
            if (vox_add(vb, val) != 0)
                goto out;
        }
        line = nl ? nl + 1 : NULL;
    }
    rc = 0;
out:
    free(text);
    return rc;
}

static void put_u16(unsigned char *p, unsigned long v)
{
    p[0] = (unsigned char)(v & 0xffu);
    p[1] = (unsigned char)((v >> 8) & 0xffu);
}

static void put_u32(unsigned char *p, unsigned long v)
{
    p[0] = (unsigned char)(v & 0xffu);
    p[1] = (unsigned char)((v >> 8) & 0xffu);
    p[2] = (unsigned char)((v >> 16) & 0xffu);
    p[3] = (unsigned char)((v >> 24) & 0xffu);
}

static int cmd_pack(const char *outpath, const char *specpath)
{
    unsigned char *spec = NULL;
    VoxBuf vb;
    PackFrame frames[MAX_TOTAL_FRAMES];
    PackClip clips[MAX_CLIPS];
    int nclips = 0, nframes = 0;
    int dimx = 0, dimy = 0, dimz = 0, have_dim = 0;
    unsigned char *out = NULL;
    size_t outsize = 0;
    const char *msg = "bad spec";
    int rc = 2;
    char *line;
    int ci, fi;

    memset(&vb, 0, sizeof vb);
    memset(clips, 0, sizeof clips);
    memset(frames, 0, sizeof frames);

    spec = read_whole(specpath, NULL);
    if (!spec) {
        msg = "cannot read spec";
        goto done;
    }

    line = (char *)spec;
    while (line && *line) {
        char *nl = strchr(line, '\n');
        char *fields[8];
        int nf;

        if (nl)
            *nl = '\0';
        trim(line);
        if (*line == '\0') {
            line = nl ? nl + 1 : NULL;
            continue;
        }
        nf = split_fields(line, fields, 8);
        if (nf < 1)
            goto done;
        if (strcmp(fields[0], "DIM") == 0) {
            long a, b, c;

            if (nf != 4 || have_dim)
                goto done;
            if (parse_long(fields[1], &a) != 0 ||
                parse_long(fields[2], &b) != 0 ||
                parse_long(fields[3], &c) != 0)
                goto done;
            if (a < 1 || a > 64 || b < 1 || b > 64 || c < 1 || c > 64)
                goto done;
            dimx = (int)a;
            dimy = (int)b;
            dimz = (int)c;
            have_dim = 1;
        } else if (strcmp(fields[0], "CLIP") == 0) {
            PackClip *cl;
            long fps, loop;
            char *p;
            int nf2 = 0;

            if (nf != 5 || nclips >= MAX_CLIPS)
                goto done;
            if (!fields[1][0] || strlen(fields[1]) > 23)
                goto done;
            for (p = fields[1]; *p; p++)
                if (isspace((unsigned char)*p))
                    goto done;
            if (parse_long(fields[2], &fps) != 0 ||
                parse_long(fields[3], &loop) != 0)
                goto done;
            if (fps < 1 || fps > 60 || (loop != 0 && loop != 1))
                goto done;
            for (ci = 0; ci < nclips; ci++)
                if (strcmp(clips[ci].name, fields[1]) == 0)
                    goto done;
            cl = &clips[nclips];
            memcpy(cl->name, fields[1], strlen(fields[1]));
            cl->fps = (int)fps;
            cl->loop = (int)loop;
            p = fields[4];
            for (;;) {
                while (*p == ' ' || *p == '\t')
                    p++;
                if (!*p)
                    break;
                if (nf2 >= MAX_FRAMES_PER_CLIP)
                    goto done;
                cl->file[nf2++] = p;
                while (*p && *p != ' ' && *p != '\t')
                    p++;
                if (*p)
                    *p++ = '\0';
            }
            if (nf2 < 1)
                goto done;
            cl->nframes = nf2;
            nclips++;
        } else {
            goto done;
        }
        line = nl ? nl + 1 : NULL;
    }
    if (!have_dim)
        goto done;

    for (ci = 0; ci < nclips; ci++) {
        PackClip *cl = &clips[ci];

        cl->frame_first = (unsigned int)nframes;
        for (fi = 0; fi < cl->nframes; fi++) {
            PackFrame *fr = &frames[nframes];

            if (vb.nvox > 0xffffffffu) {
                msg = "too many voxels";
                goto done;
            }
            fr->offset = (unsigned int)vb.nvox;
            if (add_frame(cl->file[fi], dimx, dimy, dimz, &vb) != 0) {
                msg = "bad frame file";
                goto done;
            }
            fr->count = (unsigned int)(vb.nvox - fr->offset);
            nframes++;
        }
    }
    if (vb.nvox > 0xffffffffu) {
        msg = "too many voxels";
        goto done;
    }

    outsize = (size_t)(24ull + 32ull * (unsigned long long)nclips +
                       8ull * (unsigned long long)nframes +
                       6ull * (unsigned long long)vb.nvox);
    out = malloc(outsize);
    if (!out) {
        msg = "out of memory";
        goto done;
    }
    {
        size_t pos = 0;

        memcpy(out, "VANM", 4);
        pos = 4;
        put_u32(out + pos, 1); pos += 4;
        put_u16(out + pos, (unsigned long)dimx); pos += 2;
        put_u16(out + pos, (unsigned long)dimy); pos += 2;
        put_u16(out + pos, (unsigned long)dimz); pos += 2;
        put_u16(out + pos, (unsigned long)nclips); pos += 2;
        put_u32(out + pos, (unsigned long)nframes); pos += 4;
        put_u32(out + pos, (unsigned long)vb.nvox); pos += 4;
        for (ci = 0; ci < nclips; ci++) {
            const PackClip *cl = &clips[ci];

            memset(out + pos, 0, 32);
            memcpy(out + pos, cl->name, strlen(cl->name));
            put_u16(out + pos + 24, (unsigned long)cl->fps);
            put_u16(out + pos + 26, (unsigned long)cl->nframes);
            out[pos + 28] = (unsigned char)cl->loop;
            pos += 32;
        }
        for (fi = 0; fi < nframes; fi++) {
            put_u32(out + pos, frames[fi].offset);
            put_u32(out + pos + 4, frames[fi].count);
            pos += 8;
        }
        if (vb.nvox)
            memcpy(out + pos, vb.vox, vb.nvox * 6);
        pos += vb.nvox * 6;
        if (pos != outsize) {
            msg = "internal size mismatch";
            goto done;
        }
    }
    {
        FILE *f = fopen(outpath, "wb");

        if (!f) {
            msg = "cannot write output";
            goto done;
        }
        if (fwrite(out, 1, outsize, f) != outsize) {
            fclose(f);
            remove(outpath);
            msg = "cannot write output";
            goto done;
        }
        if (fclose(f) != 0) {
            remove(outpath);
            msg = "cannot write output";
            goto done;
        }
    }
    rc = 0;
done:
    if (rc != 0)
        fprintf(stderr, "vanim_op: %s\n", msg);
    free(spec);
    free(vb.vox);
    free(out);
    return rc;
}

static int cmd_info(const char *path)
{
    Vanim v;
    int c;

    if (vanim_load(path, &v) != 0) {
        fprintf(stderr, "vanim_op: cannot load %s\n", path);
        return 2;
    }
    printf("vanim dim=%dx%dx%d clips=%d frames=%u voxels=%u bytes=%lld\n",
           v.dx, v.dy, v.dz, v.nclips, v.total_frames, v.total_voxels, v.size);
    for (c = 0; c < v.nclips; c++) {
        const unsigned char *e = v.buf + v.clip_off + 32 * (long long)c;
        unsigned int fps = vanim_u16le(e + 24);
        unsigned int nframes = vanim_u16le(e + 26);
        unsigned int loop = e[28];
        unsigned int voxels = 0;
        unsigned int f;
        long long first = 0;
        int i;

        for (i = 0; i < c; i++)
            first += vanim_u16le(v.buf + v.clip_off + 32 * (long long)i + 26);
        for (f = 0; f < nframes; f++)
            voxels += vanim_u32le(v.buf + v.frame_off +
                                  8 * (first + (long long)f) + 4);
        printf("clip %s fps=%u loop=%u frames=%u voxels=%u\n",
               (const char *)e, fps, loop, nframes, voxels);
    }
    vanim_free(&v);
    return 0;
}

static int cmd_frame(const char *path, const char *clipname, const char *tstr)
{
    Vanim v;
    long long t;
    char *end;
    int c, n = 0, fi = -1, i;
    const unsigned char *p;

    errno = 0;
    t = strtoll(tstr, &end, 10);
    if (errno != 0 || end == tstr || *end != '\0') {
        fprintf(stderr, "vanim_op: bad time '%s'\n", tstr);
        return 2;
    }
    if (vanim_load(path, &v) != 0) {
        fprintf(stderr, "vanim_op: cannot load %s\n", path);
        return 2;
    }
    c = vanim_clip_index(&v, clipname);
    if (c < 0) {
        fprintf(stderr, "vanim_op: unknown clip '%s'\n", clipname);
        vanim_free(&v);
        return 2;
    }
    p = vanim_pick(&v, c, t, &n, &fi);
    printf("frame %d voxels=%d\n", fi, n);
    for (i = 0; i < n && p; i++)
        printf("V %u %u %u %u %u %u\n",
               (unsigned int)p[6 * i], (unsigned int)p[6 * i + 1],
               (unsigned int)p[6 * i + 2], (unsigned int)p[6 * i + 3],
               (unsigned int)p[6 * i + 4], (unsigned int)p[6 * i + 5]);
    vanim_free(&v);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 4 && strcmp(argv[1], "pack") == 0)
        return cmd_pack(argv[2], argv[3]);
    if (argc == 3 && strcmp(argv[1], "info") == 0)
        return cmd_info(argv[2]);
    if (argc == 5 && strcmp(argv[1], "frame") == 0)
        return cmd_frame(argv[2], argv[3], argv[4]);
    fprintf(stderr,
            "usage: vanim_op pack <out.vanim> <spec.pdl> | info <file> | "
            "frame <file> <clip> <t_ms>\n");
    return 2;
}
