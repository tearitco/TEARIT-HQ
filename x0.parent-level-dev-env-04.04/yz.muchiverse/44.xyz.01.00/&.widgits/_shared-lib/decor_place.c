/* decor_place.c (2026-12-24): PURE block, no file I/O, no globals kept between calls except its own tables. Puts real-shaped DECOR (rugs, mats, paintings, lamps, mugs ...) into a house LOGICALLY and writes the desk's geom3d.txt rows.
 *
 * Why: the 3D engine draws at most 128 boxes a frame (the huum page already uses 60 to 78), but a desk's geom3d.txt holds 12288 shapes (the Mothra base and the frontier are drawn that way). So decor is a LIBRARY of small GEO groups
 * (items.geom3d.txt, upright, authored around the middle of a cell, front = +y) plus RULES saying where each belongs (place_rules.pdl); this block turns house + library + rules into geom3d rows. Nothing is drawn by hand.
 *
 * Inputs (text, rows split on ` | `, `#` lines skipped):

 * PLACEMENTS: center (room middle), corner (first free corner), wall (hung at elev, facing the room), edge (a FLOOR item standing against a wall, facing the room, not on furniture), on:<kind> (on top of furniture of that kind), door (just inside a door).
 *   interior  ROOM | id | kind | x | y | w | d | floor     ITEM | id | kind | room | x | y | w | d | h | elev | ...     DOOR | roomA | roomB | x | y | len | h or v     (huum-interior.pdl; a room's outer ring of cells is its WALL)
 *   library   `# ITEM | name |` starts a group, then its GEO rows (BOX, CYL, SEG, PRISM of &.widgits/board-viewer/ops/bv_geom_load.inc) in cell space around (0.5,0.5), heights above the item's own base
 *   index     ITEM | name | width | depth | height | wall/table/floor | note            rules   PLACE | item | on | room_kind | count | elev (see decor/place_rules.pdl)
 * API: long dp_run(const char *interior, const char *lib, const char *index, const char *rules, char *out, size_t cap, int *placed, char *err, size_t errcap, double ox, double oy)
 *      (+ double ox, double oy: added to every position, the house stamp offset in the page grid) returns the bytes written to out (>= 0) or -1 with a message in err (an item that has no library group or index row, a rule naming an unknown kind of placement). *placed = copies put down.
 * Deterministic: the same inputs give the same bytes. A copy that does not fit (item larger than the room, no free corner, no free wall cell) is skipped and counted in the `# SKIPPED` line, never forced. */
#ifndef DECOR_PLACE_C
#define DECOR_PLACE_C
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define DP_ROOMS 40
#define DP_ITEMS 160
#define DP_DOORS 40
#define DP_GROUPS 128
#define DP_GROWS 24
#define DP_USED 512
typedef struct { char id[24], kind[24]; int x, y, w, d; } DpRoom;
typedef struct { char id[32], kind[24], room[24]; double x, y, w, d, h, elev; } DpItem;
typedef struct { char a[24], b[24]; int x, y, len; char o; } DpDoor;
typedef struct { char name[40]; int n; char row[DP_GROWS][320]; double w, d, h; char where[12]; int has_index; } DpGroup;
typedef struct { DpRoom r[DP_ROOMS]; int nr; DpItem it[DP_ITEMS]; int ni; DpDoor dr[DP_DOORS]; int nd; DpGroup g[DP_GROUPS]; int ng; int used[DP_ROOMS][DP_USED][2]; int nused[DP_ROOMS]; } DpWorld;

static int dp_split(char *ln, char **f, int max) { int n = 0; char *p = ln; for (;;) { while (*p == ' ') p++; f[n++] = p; if (n >= max) break; char *q = strstr(p, " | "); if (!q) break; *q = 0; p = q + 3; } for (int i = 0; i < n; i++) { char *e = f[i] + strlen(f[i]); while (e > f[i] && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; } return n; }
static int dp_line(const char **pp, char *ln, size_t cap) { const char *p = *pp; size_t k = 0; if (!*p) return 0; while (*p && *p != '\n') { if (k + 1 < cap) ln[k++] = *p; p++; } ln[k] = 0; if (*p == '\n') p++; *pp = p; return 1; }
static DpGroup *dp_group(DpWorld *w, const char *name) { for (int i = 0; i < w->ng; i++) if (!strcmp(w->g[i].name, name)) return &w->g[i]; return NULL; }

static void dp_rot(double dx, double dy, int r, double *ox, double *oy) { switch (r) { case 90: *ox = -dy; *oy = dx; break; case 180: *ox = -dx; *oy = -dy; break; case 270: *ox = dy; *oy = -dx; break; default: *ox = dx; *oy = dy; } }

/* cell (cx,cy) is covered by a furniture footprint taller than min_h */
static int dp_blocked(const DpWorld *w, const char *room, int cx, int cy, double min_h) {
    for (int i = 0; i < w->ni; i++) { const DpItem *t = &w->it[i]; if (strcmp(t->room, room)) continue; if (t->h < min_h) continue; int x1 = (int)ceil(t->x + t->w - 1e-9), y1 = (int)ceil(t->y + t->d - 1e-9); if (cx >= (int)floor(t->x) && cx < x1 && cy >= (int)floor(t->y) && cy < y1) return 1; }
    return 0;
}
static int dp_near_door(const DpWorld *w, const DpRoom *r, int cx, int cy) {
    for (int i = 0; i < w->nd; i++) { const DpDoor *d = &w->dr[i]; if (strcmp(d->a, r->id) && strcmp(d->b, r->id)) continue; int x0 = d->x, x1 = d->x + (d->o == 'h' ? d->len : 1), y0 = d->y, y1 = d->y + (d->o == 'h' ? 1 : d->len); if (cx >= x0 - 1 && cx <= x1 && cy >= y0 - 1 && cy <= y1) return 1; }
    return 0;
}

typedef struct { double px, py; int rot; double elev; } DpPut;
static int dp_emit(const DpGroup *g, const DpPut *p, const char *room, int serial, char *out, size_t cap, size_t *o, double ox, double oy) {
    int n = snprintf(out + *o, cap - *o, "# PLACE | %s | %s | %.2f | %.2f | turn %d | elev %.2f\n", g->name, room, p->px, p->py, p->rot, p->elev); if (n < 0 || (size_t)n >= cap - *o) return 0; *o += (size_t)n;
    for (int i = 0; i < g->n; i++) {
        char ln[320], *f[16]; int nf; snprintf(ln, sizeof ln, "%s", g->row[i]); nf = dp_split(ln, f, 16); if (nf < 8 || strcmp(f[0], "GEO")) continue;
        char nm[96]; snprintf(nm, sizeof nm, "%s_%d_%s", g->name, serial, f[2]); n = 0; double a, b, c, d2, e2;
        if (!strcmp(f[1], "BOX") && nf >= 13) { double cx = atof(f[8]) - 0.5, cy = atof(f[9]) - 0.5; dp_rot(cx, cy, p->rot, &a, &b); n = snprintf(out + *o, cap - *o, "GEO | BOX | %s | %.3f | %.3f | %.0f | %s | %s | %.3f | %.3f | %s | %s | %s\n", nm, atof(f[3]) + p->elev, atof(f[4]) + p->elev, atof(f[5]) + p->rot, f[6], f[7], p->px + ox + a, p->py + oy + b, f[10], f[11], f[12]); }
        else if (!strcmp(f[1], "CYL") && nf >= 11) { double cx = atof(f[7]) - 0.5, cy = atof(f[8]) - 0.5; dp_rot(cx, cy, p->rot, &a, &b); n = snprintf(out + *o, cap - *o, "GEO | CYL | %s | %.3f | %.3f | %s | %s | %.3f | %.3f | %s | %s\n", nm, atof(f[3]) + p->elev, atof(f[4]) + p->elev, f[5], f[6], p->px + ox + a, p->py + oy + b, f[9], f[10]); }
        else if (!strcmp(f[1], "SEG") && nf >= 10) { double x1, y1, x2, y2; if (sscanf(f[7], "%lf,%lf", &x1, &y1) == 2 && sscanf(f[8], "%lf,%lf", &x2, &y2) == 2) { dp_rot(x1 - 0.5, y1 - 0.5, p->rot, &a, &b); dp_rot(x2 - 0.5, y2 - 0.5, p->rot, &c, &d2); n = snprintf(out + *o, cap - *o, "GEO | SEG | %s | %.3f | %s | %s | %s | %.3f,%.3f | %.3f,%.3f | %s\n", nm, atof(f[3]) + p->elev, f[4], f[5], f[6], p->px + ox + a, p->py + oy + b, p->px + ox + c, p->py + oy + d2, f[9]); } }
        else if (!strcmp(f[1], "PRISM") && nf >= 9) { char pts[400] = ""; size_t k = 0; char *sv = NULL, *tk = strtok_r(f[7], " ", &sv); while (tk) { if (sscanf(tk, "%lf,%lf", &a, &b) == 2) { dp_rot(a - 0.5, b - 0.5, p->rot, &c, &d2); e2 = 0; (void)e2; k += (size_t)snprintf(pts + k, sizeof pts - k, "%s%.3f,%.3f", k ? " " : "", p->px + ox + c, p->py + oy + d2); } tk = strtok_r(NULL, " ", &sv); } n = snprintf(out + *o, cap - *o, "GEO | PRISM | %s | %.3f | %.3f | %s | %s | %s | %s\n", nm, atof(f[3]) + p->elev, atof(f[4]) + p->elev, f[5], f[6], pts, f[8]); }
        if (n < 0 || (size_t)n >= cap - *o) return 0;
        *o += (size_t)n;
    }
    return 1;
}

static long dp_run(const char *interior, const char *lib, const char *index, const char *rules, char *out, size_t cap, int *placed, char *err, size_t errcap, double ox, double oy) {
    static DpWorld W; DpWorld *w = &W; memset(w, 0, sizeof W); char ln[1200], *f[16]; const char *p; size_t o = 0; int skipped = 0; *placed = 0; err[0] = 0;
    p = interior; while (dp_line(&p, ln, sizeof ln)) { if (ln[0] == '#' || !ln[0]) continue; int nf = dp_split(ln, f, 16);
        if (!strcmp(f[0], "ROOM") && nf >= 7 && w->nr < DP_ROOMS) { DpRoom *r = &w->r[w->nr++]; snprintf(r->id, 24, "%s", f[1]); snprintf(r->kind, 24, "%s", f[2]); r->x = atoi(f[3]); r->y = atoi(f[4]); r->w = atoi(f[5]); r->d = atoi(f[6]); }
        else if (!strcmp(f[0], "ITEM") && nf >= 11 && w->ni < DP_ITEMS) { DpItem *t = &w->it[w->ni++]; snprintf(t->id, 32, "%s", f[1]); snprintf(t->kind, 24, "%s", f[2]); snprintf(t->room, 24, "%s", f[3]); t->x = atof(f[4]); t->y = atof(f[5]); t->w = atof(f[6]); t->d = atof(f[7]); t->h = atof(f[8]); t->elev = atof(f[9]); }
        else if (!strcmp(f[0], "DOOR") && nf >= 7 && w->nd < DP_DOORS) { DpDoor *d = &w->dr[w->nd++]; snprintf(d->a, 24, "%s", f[1]); snprintf(d->b, 24, "%s", f[2]); d->x = atoi(f[3]); d->y = atoi(f[4]); d->len = atoi(f[5]); d->o = f[6][0]; } }
    { DpGroup *cur = NULL; p = lib; while (dp_line(&p, ln, sizeof ln)) {
        if (!strncmp(ln, "# ITEM | ", 9)) { char tmp[400]; snprintf(tmp, sizeof tmp, "%.390s", ln + 2); dp_split(tmp, f, 16); cur = NULL; if (w->ng < DP_GROUPS) { cur = &w->g[w->ng++]; { char *sp = strchr(f[1], 32); if (sp) *sp = 0; } snprintf(cur->name, 40, "%s", f[1]); } }
        else if (cur && !strncmp(ln, "GEO | ", 6) && cur->n < DP_GROWS) snprintf(cur->row[cur->n++], 320, "%.318s", ln); } }
    p = index; while (dp_line(&p, ln, sizeof ln)) { if (ln[0] == '#' || !ln[0]) continue; int nf = dp_split(ln, f, 16); if (strcmp(f[0], "ITEM") || nf < 6) continue; DpGroup *g = dp_group(w, f[1]); if (!g) { snprintf(err, errcap, "index names %s but the library has no group for it", f[1]); return -1; } g->w = atof(f[2]); g->d = atof(f[3]); g->h = atof(f[4]); snprintf(g->where, 12, "%s", f[5]); g->has_index = 1; }
    o += (size_t)snprintf(out + o, cap - o, "# geom3d.txt PROJECTION of decor_place (never hand-edit): rugs, mats, paintings, lamps and small things put into the house by rule (place_rules.pdl) from the library (items.geom3d.txt). 1 cell = 1 m.\n");
    int serial = 0; p = rules; while (dp_line(&p, ln, sizeof ln)) { if (strncmp(ln, "PLACE | ", 8)) continue; int nf = dp_split(ln, f, 16); if (nf < 5) continue;
        DpGroup *g = dp_group(w, f[1]); if (!g || !g->has_index) { snprintf(err, errcap, "rule names %s which has no library group and index row", f[1]); return -1; }
        const char *on = f[2], *rk = f[3]; int count = atoi(f[4]); double elev_rule = nf >= 6 ? atof(f[5]) : -1; int known = !strcmp(on, "center") || !strcmp(on, "corner") || !strcmp(on, "wall") || !strcmp(on, "edge") || !strcmp(on, "door") || !strncmp(on, "on:", 3); if (!known) { snprintf(err, errcap, "rule for %s has an unknown placement %s", f[1], on); return -1; }
        for (int ri = 0; ri < w->nr; ri++) { const DpRoom *r = &w->r[ri]; if (strcmp(r->kind, rk) && strcmp(rk, "any")) continue;
            int (*used)[DP_USED][2] = w->used; int *nused = w->nused;
            int ix0 = r->x + 1, iy0 = r->y + 1, ix1 = r->x + r->w - 2, iy1 = r->y + r->d - 2;
            for (int c = 0; c < count; c++) { DpPut pt; int ok = 0; pt.rot = 0; pt.elev = 0;
                if (!strcmp(on, "center")) { if (g->w > r->w - 2 || g->d > r->d - 2) { if (g->d > r->w - 2 || g->w > r->d - 2) { skipped++; continue; } } int rr = ((g->w >= g->d) != (r->w >= r->d) && fabs(g->w - g->d) > 0.3) ? 90 : 0; pt.px = r->x + r->w / 2.0; pt.py = r->y + r->d / 2.0; pt.rot = rr; ok = 1; }
                else if (!strcmp(on, "corner")) { int cc[4][2] = { { ix0, iy0 }, { ix1, iy0 }, { ix1, iy1 }, { ix0, iy1 } }; for (int k = 0; k < 4 && !ok; k++) { int cx = cc[k][0], cy = cc[k][1]; int taken = 0; for (int u = 0; u < nused[ri]; u++) if (used[ri][u][0] == cx && used[ri][u][1] == cy) taken = 1; if (taken || dp_blocked(w, r->id, cx, cy, 0.0) || dp_near_door(w, r, cx, cy)) continue; double mx = (g->w > g->d ? g->w : g->d) / 2.0 - 0.5; if (mx < 0) mx = 0; pt.px = cx + 0.5 + (k == 0 || k == 3 ? mx : -mx); pt.py = cy + 0.5 + (k < 2 ? mx : -mx); pt.rot = k == 0 ? 0 : k == 1 ? 90 : k == 2 ? 180 : 270; ok = 1; if (nused[ri] < DP_USED) { used[ri][nused[ri]][0] = cx; used[ri][nused[ri]][1] = cy; nused[ri]++; } } }
                else if (!strcmp(on, "wall") || !strcmp(on, "edge")) { int edge = !strcmp(on, "edge"); double hang = edge ? 0.0 : (elev_rule >= 0 ? elev_rule : 1.4); int gap = edge ? 2 : 3; int ncand = 0; static int cand[4 * 400][3]; for (int x = ix0 + 1; x <= ix1 - 1 && ncand < 1590; x++) { cand[ncand][0] = x; cand[ncand][1] = iy0; cand[ncand++][2] = 0; } for (int y = iy0 + 1; y <= iy1 - 1 && ncand < 1590; y++) { cand[ncand][0] = ix1; cand[ncand][1] = y; cand[ncand++][2] = 90; } for (int x = ix1 - 1; x >= ix0 + 1 && ncand < 1590; x--) { cand[ncand][0] = x; cand[ncand][1] = iy1; cand[ncand++][2] = 180; } for (int y = iy1 - 1; y >= iy0 + 1 && ncand < 1590; y--) { cand[ncand][0] = ix0; cand[ncand][1] = y; cand[ncand++][2] = 270; }
                    int start = ncand ? (int)(((unsigned)(serial * 2654435761u + ri * 40503u)) % (unsigned)ncand) : 0;
                    for (int k = 0; k < ncand && !ok; k++) { int *cd = cand[(start + k) % ncand]; int cx = cd[0], cy = cd[1]; int far = 1; for (int u = 0; u < nused[ri]; u++) if (abs(used[ri][u][0] - cx) < gap && abs(used[ri][u][1] - cy) < gap) far = 0; if (!far || dp_blocked(w, r->id, cx, cy, edge ? 0.0 : hang - 0.1) || dp_near_door(w, r, cx, cy)) continue; double off = g->d / 2.0 + 0.01; pt.rot = cd[2]; pt.elev = hang;
                        if (cd[2] == 0) { pt.px = cx + 0.5; pt.py = iy0 + off; } else if (cd[2] == 90) { pt.px = ix1 + 1 - off; pt.py = cy + 0.5; } else if (cd[2] == 180) { pt.px = cx + 0.5; pt.py = iy1 + 1 - off; } else { pt.px = ix0 + off; pt.py = cy + 0.5; } ok = 1; if (nused[ri] < DP_USED) { used[ri][nused[ri]][0] = cx; used[ri][nused[ri]][1] = cy; nused[ri]++; } } }
                else if (!strncmp(on, "on:", 3)) { int idx[DP_ITEMS], ni = 0; for (int i = 0; i < w->ni; i++) if (!strcmp(w->it[i].room, r->id) && !strcmp(w->it[i].kind, on + 3) && ni < DP_ITEMS) idx[ni++] = i; if (ni) { const DpItem *t = &w->it[idx[c % ni]]; int slot = c / ni; pt.px = t->x + t->w / 2.0 + ((slot % 3) - 1) * 0.3; pt.py = t->y + t->d / 2.0 + (((slot / 3) % 3) - 1) * 0.15; pt.elev = t->elev + t->h; pt.rot = (c * 90) % 360; ok = 1; } }
                else if (!strcmp(on, "door")) { int made = 0; for (int i = 0; i < w->nd; i++) { const DpDoor *d = &w->dr[i]; if (strcmp(d->a, r->id) && strcmp(d->b, r->id)) continue; double mx = d->o == (char)104 ? d->x + d->len / 2.0 : 0; int rot = 0; if (d->o == 'h') { int inside_n = (d->y - 1 >= r->y + 1 && d->y - 1 <= r->y + r->d - 2 && (int)mx >= r->x + 1 && (int)mx <= r->x + r->w - 2); int inside_s = (d->y + 2 >= r->y + 1 && d->y + 2 <= r->y + r->d - 2 && (int)mx >= r->x + 1 && (int)mx <= r->x + r->w - 2); if (inside_n) { pt.px = mx; pt.py = d->y - 0.7; rot = 180; } else if (inside_s) { pt.px = mx; pt.py = d->y + 2.4; rot = 0; } else continue; } else continue; pt.rot = rot; pt.elev = 0; DpPut q = pt; if (dp_emit(g, &q, r->id, serial++, out, cap, &o, ox, oy)) (*placed)++; made = 1; } if (!made) skipped++; continue; }
                if (!ok) { skipped++; continue; }
                if (elev_rule >= 0 && strcmp(on, "wall") && strncmp(on, "on:", 3)) pt.elev = elev_rule;
                if (!dp_emit(g, &pt, r->id, serial++, out, cap, &o, ox, oy)) { snprintf(err, errcap, "output buffer full"); return -1; } (*placed)++; } } }
    o += (size_t)snprintf(out + o, cap - o, "# SKIPPED | %d | copies that did not fit (no free corner, wall cell or room big enough)\n", skipped);
    return (long)o;
}
#endif
