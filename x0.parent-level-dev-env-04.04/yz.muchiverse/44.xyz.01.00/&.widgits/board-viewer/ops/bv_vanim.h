/* bv_vanim.h - baked voxel animation for rigs (decision D258, step S4, 2026-12-22). A rig file rig_<name>.pdl may carry
 *     MODEL | <file>.vanim             the baked animation, read from <house>/@.apps/doom/models/monsters/<file>
 *     CLIP  | <state> | <clip name>    state = idle, walk, attack, hurt or dead; the clip name is the one baked into the file
 *     SCALE | <n>                       optional, 0.25 to 4: the world size of a voxel as a multiple of the rig voxel (default 1), so a 13 row monster can stand 1.8 blocks tall
 * With a MODEL row and a usable file the engine draws the rig as ONE box carrying a voxel model (the frame of the clip for its state at the wall clock) instead of the six limb boxes.
 * No row, no file or a file the engine cannot use (the footprint must be square and at most 16 x 16, the height at most 32) = the old boxes. Pure functions (the harness compiles this header alone).
 * The baked figure faces +z; the four facings turn it by 90 degrees (x, z) -> (z, H-1-x) and so on inside the square footprint. Voxel size = BV_RIG_SCALE (0.9 / 16 block), so 32 voxels = a 1.8 block figure. */
#ifndef BV_VANIM_H
#define BV_VANIM_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include "../../_shared-lib/vanim_read.c"
#define BV_VA_MAXH 16
#define BV_VA_MAXY 32
enum { BV_VA_IDLE, BV_VA_WALK, BV_VA_ATTACK, BV_VA_HURT, BV_VA_DEAD, BV_VA_N };
typedef struct { char key[4600]; Vanim va; int ok; int clip[BV_VA_N]; time_t checked; long long stamp; float scale; } BvVanimEnt;   /* scale: the SCALE row, the world size of one voxel as a multiple of BV_RIG_SCALE */
static const char *const bv_va_state_name[BV_VA_N] = { "idle", "walk", "attack", "hurt", "dead" };
static void bv_va_free(BvVanimEnt *e) { if (e->ok) vanim_free(&e->va); e->ok = 0; }
/* read the MODEL and CLIP rows of rig_<name>.pdl in dir; 1 when a usable animation is loaded into e */
static int bv_va_load(BvVanimEnt *e, const char *dir, const char *name) {
    char p[4700], l[256], file[96] = "", cn[BV_VA_N][48]; int have[BV_VA_N] = { 0 }; float sc = 1.0f;
    snprintf(p, sizeof p, "%s/rig_%s.pdl", dir, name); FILE *f = fopen(p, "r"); if (!f) return 0;
    while (fgets(l, sizeof l, f)) { char a[16], b[64], c[48]; if (l[0] == '#') continue;
        if (sscanf(l, " MODEL | %63[^|\n\r ]", b) == 1) { snprintf(file, sizeof file, "%s", b); continue; }
        { float sv; if (sscanf(l, " SCALE | %f", &sv) == 1) { if (sv >= 0.25f && sv <= 4.0f) sc = sv; continue; } }
        if (sscanf(l, " CLIP | %15[^| ] | %47[^|\n\r ]", a, c) == 2) for (int s = 0; s < BV_VA_N; s++) if (!strcmp(a, bv_va_state_name[s])) { snprintf(cn[s], sizeof cn[s], "%s", c); have[s] = 1; }
        (void)b; }
    fclose(f); if (!file[0] || strchr(file, '/') || strstr(file, "..")) return 0;
    const char *at = strstr(dir, "/@.apps/"); if (!at) return 0;
    snprintf(p, sizeof p, "%.*s/@.apps/doom/models/monsters/%s", (int)(at - dir), dir, file);
    Vanim v; if (vanim_load(p, &v) != 0) return 0;
    if (v.dx != v.dz || v.dx > BV_VA_MAXH || v.dy > BV_VA_MAXY) { vanim_free(&v); return 0; }
    e->va = v; e->ok = 1; e->scale = sc; for (int s = 0; s < BV_VA_N; s++) e->clip[s] = have[s] ? vanim_clip_index(&e->va, cn[s]) : -1;
    if (e->clip[BV_VA_IDLE] < 0) { bv_va_free(e); return 0; }
    struct stat st; e->stamp = stat(p, &st) == 0 ? (long long)st.st_mtime * 1000003LL + (long long)st.st_size : 0; return 1;
}
/* cached per (dir, rig name), re-checked once every 3 seconds (a changed file or rig row is picked up); NULL when the rig has no usable animation */
static const BvVanimEnt *bv_vanim_get(const char *dir, const char *rigname) {
    static BvVanimEnt c[8]; static int next = 0; if (!dir || !rigname || strncmp(rigname, "rig:", 4)) return NULL;
    char key[4600]; snprintf(key, sizeof key, "%s/%s", dir, rigname); time_t now = time(NULL); int s = -1;
    for (int i = 0; i < 8; i++) if (!strcmp(c[i].key, key)) s = i;
    if (s < 0) { s = next; next = (next + 1) & 7; bv_va_free(&c[s]); snprintf(c[s].key, sizeof c[s].key, "%s", key); c[s].checked = 0; }
    if (c[s].checked == 0 || now - c[s].checked >= 3) { bv_va_free(&c[s]); c[s].checked = now; bv_va_load(&c[s], dir, rigname + 4); }
    return c[s].ok ? &c[s] : NULL;
}
/* fill a model grid for state / time / facing: out is the engine's model slot (stride 32 x 32, z major: ((z * 32 + y) * 32 + x) * 4 = r g b a); the caller zeroes it first. A missing clip for a state falls back to idle.
 * hit = 1 turns the figure red for one beat (the same colours as the skin hurt flash). Returns the voxel count; dim gets the grid size. */
static int bv_vanim_fill(const BvVanimEnt *e, int state, long long t_ms, int fx, int fz, int hit, unsigned char *out, int dim[3]) {
    int clip = e->clip[state]; if (clip < 0) clip = e->clip[BV_VA_IDLE]; int n = 0, fr = 0; const unsigned char *p = vanim_pick(&e->va, clip, t_ms, &n, &fr);
    int H = e->va.dx; dim[0] = H; dim[1] = e->va.dy; dim[2] = H; int made = 0;
    for (int i = 0; i < n && p; i++) { int x = p[6 * i], y = p[6 * i + 1], z = p[6 * i + 2], X, Z;
        if (fx == 1) { X = z; Z = H - 1 - x; } else if (fx == -1) { X = H - 1 - z; Z = x; } else if (fz == -1) { X = H - 1 - x; Z = H - 1 - z; } else { X = x; Z = z; }
        unsigned char *q = out + (((size_t)Z * 32 + (size_t)y) * 32 + (size_t)X) * 4; int r = p[6 * i + 3], g = p[6 * i + 4], b = p[6 * i + 5];
        if (hit) { r = 160 + r / 2 > 255 ? 255 : 160 + r / 2; g /= 4; b /= 4; }
        q[0] = (unsigned char)r; q[1] = (unsigned char)g; q[2] = (unsigned char)b; q[3] = 255; made++; }
    return made;
}

/* ---- the CUE STAMP (D259, animation cues; the rmmc standard of the held-arm swing, rmmc_driver.c held.txt `swing=`) ----
 * A one-shot clip (walk, attack, hurt) must start when the game says so. The WRITER stamps the moment of the event on the cue row (hangar_events_op: CLOCK_MONOTONIC ms modulo
 * BV_VA_WRAP, the same clock the engine reads, so the two processes agree) and the ENGINE keeps no memory at all: the age of the cue is now - stamp. Under the clip's length it plays
 * from its start, over it the figure is idle again; so a reopened window, a re-read page or an old stamp replays nothing. The ledger decides WHETHER a cue exists (D259, the
 * replay), the stamp only says WHEN it was shown. dead holds its last frame (vanim_pick clamps a non-loop clip). */
#define BV_VA_WRAP 1000000000LL
static long long bv_va_age(long long stamp_ms, long long now_ms) { long long d = (now_ms % BV_VA_WRAP) - (stamp_ms % BV_VA_WRAP); return d < 0 ? d + BV_VA_WRAP : d; }
/* the length of the clip a state plays, in ms (frames x 1000 / fps); 0 when the rig has no clip for it (the caller then draws idle) */
static long long bv_va_clip_ms(const BvVanimEnt *e, int state) {
    int clip = e->clip[state]; if (clip < 0 || clip >= e->va.nclips) return 0;
    const unsigned char *c = e->va.buf + e->va.clip_off + 32 * (long long)clip; unsigned fps = vanim_u16le(c + 24), nf = vanim_u16le(c + 26);
    return fps ? (long long)nf * 1000 / (long long)fps : 0; }
/* what to draw: cue_state (BV_VA_*) with the cue's stamp, the monotonic clock and a per-figure phase; returns the state to draw and sets *t_ms for vanim_pick */
static int bv_va_choose(const BvVanimEnt *e, int cue_state, long long stamp_ms, long long now_ms, long long phase_ms, long long *t_ms) {
    /* dead: a stamp >= 0 (the dead:<id> row of the action that killed it) plays the fall from its start; stamp < 0 (an older corpse) holds the last frame, vanim_pick clamps a non-loop clip */
    if (cue_state == BV_VA_DEAD && e->clip[BV_VA_DEAD] >= 0) { long long len = bv_va_clip_ms(e, BV_VA_DEAD); *t_ms = (stamp_ms >= 0 && bv_va_age(stamp_ms, now_ms) < len) ? bv_va_age(stamp_ms, now_ms) : now_ms; return BV_VA_DEAD; }
    if (cue_state != BV_VA_IDLE) { long long len = bv_va_clip_ms(e, cue_state), age = bv_va_age(stamp_ms, now_ms); if (len > 0 && age < len) { *t_ms = age; return cue_state; } }
    *t_ms = now_ms + phase_ms; return BV_VA_IDLE;
}
#endif
