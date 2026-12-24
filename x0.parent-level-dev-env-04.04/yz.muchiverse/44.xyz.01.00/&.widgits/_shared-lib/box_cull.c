/* box_cull.c (2026-12-24): PURE block, no I/O, no globals. Which scenery items are DRAWN when the scene holds only so many boxes.
 *
 * Why: the GPU scene holds 128 boxes (BV_GPU_MAX_BOX) and the engine used to draw every event in file order until they ran out, so a far animal
 * cost the same boxes as a near one and the later events silently vanished. This block decides it by rule instead: an item that is PINNED is
 * always kept (its cost is taken off the budget first); the others are kept nearest-first while they are within max_dist cells of the viewer and
 * the budget lasts. Deterministic: equal distances keep the lower index first. No float, no sqrt: squared distances in long integers.
 *
 * Use (text-include, the house shape for a pure block used by 2+ consumers): the engine bv_render_3d.c and the CLI ops/box_cull_op.c (case box_cull).
 *   BcItem it[n] = { x, y, cost, pinned };  int keep[n];
 *   int kept_boxes = bc_select(it, n, viewer_x, viewer_y, max_dist, budget, keep);   -> keep[i] = 1 drawn, 0 culled; returns the boxes used
 * Cell units in, boxes out. Items with cost <= 0 are kept (they cost nothing). Negative budget counts as 0. max_dist < 0 = no distance limit. */
#ifndef BOX_CULL_C
#define BOX_CULL_C
typedef struct { int x, y, cost, pinned; } BcItem;

static inline long bc_d2(const BcItem *a, int vx, int vy) { long dx = (long)a->x - vx, dy = (long)a->y - vy; return dx * dx + dy * dy; }

static inline int bc_select(const BcItem *it, int n, int vx, int vy, int max_dist, int budget, int *keep) {
    int used = 0, i, pass; long lim = max_dist < 0 ? -1 : (long)max_dist * max_dist;
    if (budget < 0) budget = 0;
    for (i = 0; i < n; i++) keep[i] = 0;
    for (i = 0; i < n; i++) if (it[i].pinned || it[i].cost <= 0) { keep[i] = 1; if (it[i].cost > 0) used += it[i].cost; }
    /* the rest, nearest first: repeatedly take the closest not yet decided item (n is small, a few hundred at most, so O(n^2) is fine and stays stable) */
    for (pass = 0; pass < n; pass++) {
        int best = -1; long bd = 0;
        for (i = 0; i < n; i++) {
            long d; if (keep[i] || it[i].pinned || it[i].cost <= 0) continue; d = bc_d2(&it[i], vx, vy);
            if (best < 0 || d < bd) { best = i; bd = d; }
        }
        if (best < 0) break;
        if (lim >= 0 && bd > lim) break;                         /* everything left is farther still */
        if (used + it[best].cost > budget) keep[best] = -1;       /* does not fit: decided out (-1); a cheaper and farther one may still fit */
        else { keep[best] = 1; used += it[best].cost; }
    }
    for (i = 0; i < n; i++) if (keep[i] < 0) keep[i] = 0;
    return used;
}
#endif
