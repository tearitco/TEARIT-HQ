/* body_models.c (2026-12-24): PURE block, no I/O, no globals. A creature or prop body as DATA: a list of boxes in CELL OFFSETS, per kind.
 *
 * Why: the engine drew each animal with a hard-coded run of box calls (chicken, sheep, zombie, cow ...), so a new species meant editing the 5000-line
 * renderer. Now a species is rows in board-viewer/data/body_models.pdl and the engine (and the free workers, and a harness) all read the same table.
 *
 * File rows (`#` and blank lines skipped, fields split on ` | `):
 *   LIFT | kind | y                                   the whole body is raised y blocks (a fish hangs under the water surface)
 *   COAT | kind | R | G | B                         the default coat colour a generator writes into the event row (bm_coat)
 *   BOX  | kind | u0 | y0 | v0 | u1 | y1 | v1 | colour | note
 *        u, v = cell offsets 0..1 facing +z (u across, v along the facing); y = blocks above the ground; colour = `coat` (the event row colour),
 *        `dark` (the coat halved and warmed: r/2+80, g/2+40, b/2) or `R,G,B` (fixed, 0..255).
 * API (text-include, the house shape for a pure block used by 2+ consumers: the engine and ops/body_model_op.c, case body_models):
 *   BmTable *t = static; int bad = bm_parse(t, text);          0 = ok, else the 1-based line of the first bad row (nothing is half-applied: t is cleared first)
 *   int n = bm_count(t, "cow");  const BmBox *b = bm_box(t, "cow", i);  float y = bm_lift(t, "fish");  bm_colour(b, cr, cg, cb, &r, &g, &b2);
 * Limits: 16 kinds name length 15, 512 boxes in all, 12 boxes per kind is not enforced here (the caller's budget is: see box_cull.c). */
#ifndef BODY_MODELS_C
#define BODY_MODELS_C
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define BM_MAX_BOX 512
#define BM_MAX_LIFT 32
typedef struct { char kind[16]; float a[6]; int mode, r, g, b; } BmBox;      /* a = u0 y0 v0 u1 y1 v1; mode 0 fixed rgb, 1 coat, 2 dark */
typedef struct { BmBox box[BM_MAX_BOX]; int n; char lk[BM_MAX_LIFT][16]; float ly[BM_MAX_LIFT]; int nl; char ck[BM_MAX_LIFT][16]; int cc[BM_MAX_LIFT][3]; int nc; } BmTable;

static inline int bm_parse(BmTable *t, const char *text) {
    const char *p = text; int line = 0; memset(t, 0, sizeof *t);
    while (*p) {
        char ln[400]; size_t k = 0; line++;
        while (*p && *p != '\n' && k < sizeof ln - 1) ln[k++] = *p++;
        ln[k] = 0; if (*p == '\n') p++; else while (*p && *p != '\n') p++;
        if (ln[0] == '#' || ln[0] == 0 || ln[0] == '\r') continue;
        if (!strncmp(ln, "LIFT | ", 7)) {
            char kd[16]; float y;
            if (sscanf(ln + 7, "%15[^ |] | %f", kd, &y) != 2 || t->nl >= BM_MAX_LIFT) { memset(t, 0, sizeof *t); return line; }
            snprintf(t->lk[t->nl], 16, "%s", kd); t->ly[t->nl++] = y;
        } else if (!strncmp(ln, "COAT | ", 7)) {
            char kd[16]; int r, g, b;
            if (sscanf(ln + 7, "%15[^ |] | %d | %d | %d", kd, &r, &g, &b) != 4 || t->nc >= BM_MAX_LIFT || r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255) { memset(t, 0, sizeof *t); return line; }
            snprintf(t->ck[t->nc], 16, "%s", kd); t->cc[t->nc][0] = r; t->cc[t->nc][1] = g; t->cc[t->nc][2] = b; t->nc++;
        } else if (!strncmp(ln, "BOX | ", 6)) {
            BmBox *b; char kd[16], col[40]; float a[6];
            if (t->n >= BM_MAX_BOX || sscanf(ln + 6, "%15[^ |] | %f | %f | %f | %f | %f | %f | %39[^ |]", kd, &a[0], &a[1], &a[2], &a[3], &a[4], &a[5], col) != 8) { memset(t, 0, sizeof *t); return line; }
            b = &t->box[t->n]; snprintf(b->kind, 16, "%s", kd); memcpy(b->a, a, sizeof a);
            if (!strcmp(col, "coat")) b->mode = 1;
            else if (!strcmp(col, "dark")) b->mode = 2;
            else if (sscanf(col, "%d,%d,%d", &b->r, &b->g, &b->b) != 3 || b->r < 0 || b->r > 255 || b->g < 0 || b->g > 255 || b->b < 0 || b->b > 255) { memset(t, 0, sizeof *t); return line; }
            if (a[0] > a[3] || a[1] > a[4] || a[2] > a[5] || a[0] < 0 || a[3] > 1 || a[2] < 0 || a[5] > 1.2f) { memset(t, 0, sizeof *t); return line; }   /* min <= max; u inside the cell; v may stick out a snout */
            t->n++;
        } else { memset(t, 0, sizeof *t); return line; }
    }
    return 0;
}
static inline int bm_count(const BmTable *t, const char *kind) { int i, n = 0; for (i = 0; i < t->n; i++) if (!strcmp(t->box[i].kind, kind)) n++; return n; }
static inline const BmBox *bm_box(const BmTable *t, const char *kind, int idx) { int i, n = 0; for (i = 0; i < t->n; i++) if (!strcmp(t->box[i].kind, kind) && n++ == idx) return &t->box[i]; return NULL; }
static inline float bm_lift(const BmTable *t, const char *kind) { int i; for (i = 0; i < t->nl; i++) if (!strcmp(t->lk[i], kind)) return t->ly[i]; return 0.0f; }
/* the default COAT of a kind (the event row colour when a map names none); 245 245 235 when the kind has no COAT row */
static inline void bm_coat(const BmTable *t, const char *kind, int *r, int *g, int *b) { int i; *r = 245; *g = 245; *b = 235; for (i = 0; i < t->nc; i++) if (!strcmp(t->ck[i], kind)) { *r = t->cc[i][0]; *g = t->cc[i][1]; *b = t->cc[i][2]; return; } }
static inline void bm_colour(const BmBox *b, int cr, int cg, int cb, int *r, int *g, int *bl) {
    if (b->mode == 1) { *r = cr; *g = cg; *bl = cb; } else if (b->mode == 2) { *r = cr / 2 + 80; *g = cg / 2 + 40; *bl = cb / 2; } else { *r = b->r; *g = b->g; *bl = b->b; }
}
#endif
