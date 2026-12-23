#ifndef BV_RIG_ANIM_DRAW_H
#define BV_RIG_ANIM_DRAW_H
/* Stage 1 of the rig animation (decision D140, BOOK 16.game/TUTORIAL-HARNESS-...-2026-11-26.md section 11.6): the schema-2 pose (bv_rig_anim.h, the ONE evaluator) turned into the SAME six cell-relative boxes
 * bv_rig.h makes ({x0,y0,z0,x1,y1,z1} in blocks, x/z from the cell centre, y up from the feet), so the renderer, the skin models and the cracks need no other change. Boxes cannot tilt in this raymarcher yet (stage 2),
 * so each limb is the box of its own size and scale placed at the CENTRE where the rotated limb really is: a swing is a displacement now, a tilt later. REMOVAL CONDITION: delete the centre approximation when stage 2 renders the same rows.
 * The six parts are found by name, in this box order: head, torso, arm_r, arm_l, leg_r, leg_l (the skin parts of bv_rig.h). Any missing -> 0 and the caller keeps the old stepped rig.
 * Facing: direction as bv_rig.h (2 south, 4 west, 6 east, 8 north, 0 1 3 also accepted); the figure's right is actor +x, forward actor +z; south -> right is world west.
 * bv_rig2_get caches one parsed rig per (dir, name) and re-reads the file at most once a second, and only when its SIZE changed (marker rule, never mtime). */
#include "bv_rig_anim.h"
#include <sys/stat.h>
#include <time.h>
static const char *const BV2_NAMES[6] = { "head", "torso", "arm_r", "arm_l", "leg_r", "leg_l" };
static const int BV2_CI[6] = { 0, 1, 2, 2, 3, 3 };      /* colour index per box: head, torso, arm, arm, leg, leg (bv_rig.h) */
static void bv2_facing(int direction, int *fx, int *fz) { switch (direction) { case 4: case 1: *fx = -1; *fz = 0; break; case 6: *fx = 1; *fz = 0; break; case 8: case 3: *fx = 0; *fz = -1; break; default: *fx = 0; *fz = 1; break; } }
/* Returns 6 and fills out/ci, or 0 (not a schema-2 rig of this shape). t_ms: any millisecond clock. */
/* STAGE 2 (2026-12-23, owner: "no tilt is bad, do the hard thing"): a limb is no longer a displaced upright box. For every part the function also returns the TURN: up[i] = the world direction of the part's own +y axis (the evaluator's matrix column 1, in the cell frame, facing applied) and pv[i] = the world position of its pivot (the joint). The renderer puts the part's box UPRIGHT at its rest place and the shader (bv_raymarch.frag, the oriented box of BvGpuBox.up_* / pv_*) turns the ray about the pivot, so the limb really tilts, skin voxels and all. tilt[i] = 1 when the turn is worth sending (more than about 1 degree off upright and not upside down: the shader's minimal turn is singular at straight down). The turn is the shortest one carrying +y onto up (no roll about the limb axis: exact for the single-axis swings a rig uses). Part 7 (index 6) is the optional `pistol` part (a child of arm_r): returned when the rig has it, flat colour (ci 8), else 6 is returned and nothing else changes. up/pv/tilt may be NULL (the old callers). */
static int bv_rig2_boxes(const BvaRig *r, int direction, int pattern, float t_ms, float out[7][6], int ci[7], float up[7][3], float pv[7][3], int tilt[7]) {
    if (!r || r->nparts < 6) return 0;
    int idx[7]; for (int i = 0; i < 6; i++) { idx[i] = bva_find_part(r, BV2_NAMES[i]); if (idx[i] < 0) return 0; }
    idx[6] = bva_find_part(r, "pistol"); int np = idx[6] >= 0 ? 7 : 6;
    static BvaPose po[BVA_MAX_PARTS]; bva_eval(r, bva_anim_for_pattern(r, pattern), t_ms, po);
    int fx, fz; bv2_facing(direction, &fx, &fz); int rx = -fz, rz = fx;
    for (int i = 0; i < np; i++) {
        const BvaPart *p = &r->part[idx[i]]; const BvaPose *q = &po[idx[i]];
        float c[3] = { p->size[0] * 0.5f - p->pivot[0], p->size[1] * 0.5f - p->pivot[1], p->size[2] * 0.5f - p->pivot[2] };      /* box centre in the part's space */
        float w[3]; for (int k = 0; k < 3; k++) w[k] = q->p[k] + q->m[k * 3] * c[0] + q->m[k * 3 + 1] * c[1] + q->m[k * 3 + 2] * c[2];
        float sx = 0.5f * p->size[0] * sqrtf(q->m[0] * q->m[0] + q->m[3] * q->m[3] + q->m[6] * q->m[6]), sy = 0.5f * p->size[1] * sqrtf(q->m[1] * q->m[1] + q->m[4] * q->m[4] + q->m[7] * q->m[7]), sz = 0.5f * p->size[2] * sqrtf(q->m[2] * q->m[2] + q->m[5] * q->m[5] + q->m[8] * q->m[8]);
        float wx = rx * w[0] + fx * w[2], wz = rz * w[0] + fz * w[2], hxw = fx ? sz : sx, hzw = fx ? sx : sz;
        out[i][0] = wx - hxw; out[i][1] = w[1] - sy; out[i][2] = wz - hzw; out[i][3] = wx + hxw; out[i][4] = w[1] + sy; out[i][5] = wz + hzw; ci[i] = (i < 6 ? BV2_CI[i] : 11);
        if (tilt) tilt[i] = 0;
        { float u0 = q->m[1], u1 = q->m[4], u2 = q->m[7], ul = sqrtf(u0 * u0 + u1 * u1 + u2 * u2);
          if (up && pv && tilt && ul > 1e-4f) { u0 /= ul; u1 /= ul; u2 /= ul;
            if (u1 < 0.9998f && u1 > -0.9f) {   /* tilted by more than about 1 degree, not hanging upside down */
                float cc[3] = { -p->pivot[0], -p->pivot[1], -p->pivot[2] };   /* the box corner (min) relative to the pivot; upright rest box = pivot + [-pivot, size - pivot] */
                float pw[3] = { q->p[0], q->p[1], q->p[2] };
                float rwx = rx * pw[0] + fx * pw[2], rwz = rz * pw[0] + fz * pw[2];   /* the pivot, cell frame */
                float hx0 = fx ? p->size[2] : p->size[0], hz0 = fx ? p->size[0] : p->size[2];   /* the box sides after the facing turn */
                float ex = 0.5f * hx0, ez = 0.5f * hz0, ey = 0.5f * p->size[1];
                float c0 = cc[0] + 0.5f * p->size[0], c1 = cc[1] + 0.5f * p->size[1], c2 = cc[2] + 0.5f * p->size[2];   /* the box centre relative to the pivot, actor frame */
                float cwx = rx * c0 + fx * c2, cwz = rz * c0 + fz * c2;
                float bx = rwx + cwx, by = pw[1] + c1, bz = rwz + cwz;
                out[i][0] = bx - ex; out[i][1] = by - ey; out[i][2] = bz - ez; out[i][3] = bx + ex; out[i][4] = by + ey; out[i][5] = bz + ez;
                up[i][0] = rx * u0 + fx * u2; up[i][1] = u1; up[i][2] = rz * u0 + fz * u2; pv[i][0] = rwx; pv[i][1] = pw[1]; pv[i][2] = rwz; tilt[i] = 1; } } }
    }
    return np;
}
/* The parsed rig of `rig:<name>` from <dir>/rig_<name>.pdl, or NULL when the file has no schema-2 parts. */
static const BvaRig *bv_rig2_get(const char *dir, const char *charset, long long now_ms) {
    static struct { char path[4700]; long size; long long checked; int ok; BvaRig rig; } c[4]; static int next = 0; static char buf[65536];
    char path[4700]; snprintf(path, sizeof path, "%s/rig_%s.pdl", dir, charset + 4); int s = -1;
    for (int i = 0; i < 4; i++) if (!strcmp(c[i].path, path)) s = i;
    if (s < 0) { s = next; next = (next + 1) & 3; snprintf(c[s].path, sizeof c[s].path, "%s", path); c[s].size = -1; c[s].checked = -100000; c[s].ok = 0; }
    if (now_ms - c[s].checked >= 1000 || now_ms < c[s].checked) {
        c[s].checked = now_ms; struct stat st;
        if (stat(path, &st) != 0) { c[s].ok = 0; c[s].size = -1; }
        else if (st.st_size != c[s].size) { c[s].size = st.st_size; c[s].ok = 0; FILE *f = fopen(path, "rb");
            if (f) { size_t n = fread(buf, 1, sizeof buf - 1, f); fclose(f); buf[n] = 0; if (n < sizeof buf - 1 && bva_parse(buf, &c[s].rig) == 0 && c[s].rig.nparts >= 6) c[s].ok = 1; } }
    }
    return c[s].ok ? &c[s].rig : NULL;
}
#endif
