/* org_layout.c - WHERE EVERY DESK AND LINE GOES. Pure text-include after org_state.c (office.c draws it, org_op layout prints it for the harness). No agent is named here.
 * A tree of any depth. A node's children stand under it on one bus; too many for the width, they wrap into rows fed by a trunk in a gutter on their left, so no line crosses a desk.
 * Children styled "side" (right) or "side-left" (STYLE place) stand beside their parent, each with its own children under it, any number per side in ledger order. The nearest has a side line;
 * the ones further out hang from a rail that leaves the PARENT and runs over the nearer desks, so none reads as working for its neighbour. A dotted link is routed round the desks.
 * The biggest desk size that fits the window is taken. */
#define OL_SEG 1024
#define OL_DOTS 2048
typedef struct { int x, y, w, h; } OlRect;
typedef struct { int u, ts, bw, W, H, fits, ns, nd; OlRect box[ORG_MAX], seg[OL_SEG]; struct { short x, y; } dot[OL_DOTS]; } OrgLayout;
static const Org *ol_org; static unsigned char ol_side[ORG_MAX]; static OrgLayout *ol;
#define OL_HG 8                 /* between neighbours */
#define OL_GUT 14               /* the trunk's gutter */
static int ol_vg(void) { return ol->u / 4 > 12 ? ol->u / 4 : 12; }

/* Words of t into lines of at most fit characters, broken at spaces (a longer word is split): nothing is ever left out. Returns the new line count. */
static int of_wrap(const char *t, int fit, char out[][32], int n, int max) {
    if (fit > 31) fit = 31;
    if (fit < 1) fit = 1;
    while (*t == ' ') t++;
    while (*t && n < max) {
        int len = (int)strlen(t), c = len;
        if (len > fit) { c = fit; while (c > 0 && t[c] != ' ') c--; if (!c) c = fit; }
        snprintf(out[n++], 32, "%.*s", c, t); t += c; while (*t == ' ') t++;
    }
    return n;
}
/* the lines under a desk: the name (with the busy mark, \001 marks where the moving dots go), then the job */
static int of_lines(const OrgNode *a, int fit, char out[][32]) {
    char nm[56]; snprintf(nm, sizeof nm, "%s%s", a->label, a->busy ? " \001\001\001" : "");
    int n = of_wrap(nm, fit, out, 0, 12);
    return of_wrap(a->job, fit, out, n, 12);
}
static int ol_height(int i) { char line[12][32]; int n = of_lines(&ol_org->n[i], (ol->bw - 6 + ol->ts) / (6 * ol->ts), line); return 64 * ol->u / 48 + (n ? n : 1) * (7 * ol->ts + 4) + 6; }
#define OL_RAIL 12              /* headroom for the rail to the outer side desks */
/* the children of i that stand beside it on side s (1 right, 2 left), nearest first */
static int ol_beside(int i, int s, int *k) { int n = 0; for (int c = 0; s == 1 && c < ol_org->nn; c++) if (ol_org->n[c].parent == i && ol_side[c] == 4) k[n++] = c;
    /* "side-near" (4) hugs the parent on the right, whenever hired */
    for (int c = 0; c < ol_org->nn; c++) if (ol_org->n[c].parent == i && ol_side[c] == s) k[n++] = c;
    return n; }
/* the children of i that stand BELOW it: all but those beside it */
static int ol_kids(int i, int *k) {
    int n = 0;
    for (int c = 0; c < ol_org->nn; c++) if (ol_org->n[c].parent == i && !ol_side[c]) k[n++] = c;
    return n;
}

typedef struct { int w, h, ax /* centre of the node's own box, from the left */; } OlBlock;
static void ol_seg(int x0, int y0, int x1, int y1) {      /* a 3 px line, level or upright */
    if (ol->ns == OL_SEG) return;
    OlRect *r = &ol->seg[ol->ns++]; r->x = (x0 < x1 ? x0 : x1) - 1; r->y = (y0 < y1 ? y0 : y1) - 1; r->w = abs(x1 - x0) + 3; r->h = abs(y1 - y0) + 3;
}
static OlBlock ol_node(int i, int maxw, int x, int y, int draw, int side_ok, int depth);

/* what a column measured at a width (the same question is asked many times over) */
static struct { int maxw; OlBlock b; } ol_memo[ORG_MAX][4]; static unsigned char ol_memo_n[ORG_MAX];
/* a box with its children under it; (x, y) = top left of the block */
static OlBlock ol_column(int i, int maxw, int x, int y, int draw, int depth) {
    int kid[ORG_MAX], nk = depth < 32 ? ol_kids(i, kid) : 0, h = ol_height(i), vg = ol_vg();
    OlBlock b = { ol->bw, h, ol->bw / 2 };
    if (!nk) { if (draw) ol->box[i] = (OlRect){ x, y, ol->bw, h }; return b; }
    if (!draw) for (int m = 0; m < ol_memo_n[i] && m < 4; m++) if (ol_memo[i][m].maxw == maxw) return ol_memo[i][m].b;
    OlBlock cb[ORG_MAX]; int row[ORG_MAX], rw[ORG_MAX], rh[ORG_MAX], nr = 0, avail = maxw;
    for (int pass = 0; pass < 2; pass++) {      /* one row if they all fit, else rows beside a gutter */
        nr = 0;
        for (int c = 0; c < nk; c++) {
            cb[c] = ol_node(kid[c], avail, 0, 0, 0, 1, depth + 1);
            if (nr && rw[nr - 1] + OL_HG + cb[c].w <= avail) rw[nr - 1] += OL_HG + cb[c].w; else { rw[nr] = cb[c].w; rh[nr] = 0; nr++; }
            row[c] = nr - 1; if (cb[c].h > rh[nr - 1]) rh[nr - 1] = cb[c].h;
        }
        if (nr == 1 || pass) break;
        avail = maxw - OL_GUT;
    }
    int gut = nr > 1 ? OL_GUT : 0, wide = 0; for (int r = 0; r < nr; r++) if (rw[r] > wide) wide = rw[r];
    int bw = gut + wide > ol->bw ? gut + wide : ol->bw;
    int ax = nr == 1 && nk == 1 ? (bw - wide) / 2 + cb[0].ax : bw / 2;
    if (ax < ol->bw / 2) ax = ol->bw / 2;
    if (ax > bw - ol->bw / 2) ax = bw - ol->bw / 2;
    b.w = bw; b.ax = ax; b.h = h; for (int r = 0; r < nr; r++) b.h += vg + rh[r];
    if (!draw) { int m = ol_memo_n[i] % 4; ol_memo[i][m].maxw = maxw; ol_memo[i][m].b = b; if (ol_memo_n[i] < 200) ol_memo_n[i]++; return b; }
    int cx = x + ax, ry = y + h + vg, trunk = x + OL_GUT / 2, lastbus = 0;
    ol->box[i] = (OlRect){ cx - ol->bw / 2, y, ol->bw, h };
    for (int r = 0, c = 0; r < nr; r++) {
        int rx = x + gut + (bw - gut - rw[r]) / 2, bus = ry - vg / 2, lo = 1 << 30, hi = -(1 << 30);
        for (; c < nk && row[c] == r; c++) {
            OlBlock k = ol_node(kid[c], avail, rx, ry, 1, 1, depth + 1);
            int kx = rx + k.ax; ol_seg(kx, bus, kx, ry); rx += k.w + OL_HG;
            if (kx < lo) lo = kx;
            if (kx > hi) hi = kx;
        }
        if (nr > 1) lo = trunk;
        if (!r) { ol_seg(cx, y + h, cx, bus); if (cx < lo) lo = cx; if (cx > hi) hi = cx; }
        ol_seg(lo, bus, hi, bus);
        if (r) ol_seg(trunk, lastbus, trunk, bus);
        lastbus = bus; ry += rh[r] + vg;
    }
    return b;
}
/* a node and, if it has them, the ones beside it: [outer left] [left] node [right] [outer right] */
static OlBlock ol_node(int i, int maxw, int x, int y, int draw, int side_ok, int depth) {
    int left[ORG_MAX], right[ORG_MAX], nl = side_ok && depth < 32 ? ol_beside(i, 2, left) : 0, nr = side_ok && depth < 32 ? ol_beside(i, 1, right) : 0;
    if (!nl && !nr) return ol_column(i, maxw, x, y, draw, depth);
    int id[ORG_MAX], n = 0, me, gap = OL_HG * 3, want[ORG_MAX], give[ORG_MAX], sum = 0, rail = nl > 1 || nr > 1 ? OL_RAIL : 0;
    for (int k = nl - 1; k >= 0; k--) id[n++] = left[k];
    me = n; id[n++] = i;
    for (int k = 0; k < nr; k++) id[n++] = right[k];
    for (int k = 0; k < n; k++) { want[k] = ol_column(id[k], 1 << 20, 0, 0, 0, depth + (k != me)).w; sum += want[k]; give[k] = maxw; }
    int room = maxw - gap * (n - 1);
    if (sum > room) {      /* share the width out by what each would like */
        int rest = room;
        for (int k = 0; k < n; k++) if (k != me) { give[k] = (int)((long)room * want[k] / sum); if (give[k] < ol->bw) give[k] = ol->bw; rest -= give[k]; }
        give[me] = rest < ol->bw ? ol->bw : rest;
    }
    OlBlock q[ORG_MAX], b = { gap * (n - 1), 0, 0 };
    for (int k = 0; k < n; k++) { q[k] = ol_column(id[k], give[k], 0, 0, 0, depth + (k != me)); b.w += q[k].w; if (q[k].h > b.h) b.h = q[k].h; }
    for (int k = 0, at = 0; k <= me; at += q[k].w + gap, k++) b.ax = at + q[k].ax;
    b.h += rail;
    if (draw) {
        for (int k = 0, at = x; k < n; at += q[k].w + gap, k++) ol_column(id[k], give[k], at, y + rail, 1, depth + (k != me));
        OlRect *m = &ol->box[i];
        if (nr && ol_side[right[0]] == 4) {      /* twins: a "side-near" desk is joined on to its parent's right edge (JB 2026-12-31) */
            OlRect *t = &ol->box[right[0]]; int ox = t->x + t->w / 2, ob = t->y + t->h, kid[ORG_MAX]; t->x = m->x + m->w; t->y = m->y;
            if (ol_kids(right[0], kid)) { int ty = t->y + t->h / 2; ol_seg(t->x + t->w, ty, ox, ty); ol_seg(ox, ty, ox, ob); } }      /* its own children hang where it was drawn: join them to where it went */
        if (rail && ol_org->n[i].parent >= 0) ol_seg(m->x + m->w / 2, y, m->x + m->w / 2, m->y);      /* the drop from above reaches the lowered desk */
        for (int s = -1; s <= 1; s += 2) for (int k = me + s; k >= 0 && k < n; k += s) {
            OlRect *z = &ol->box[id[k]]; int my = m->y + (m->h < z->h ? m->h : z->h) / 2, edge = s > 0 ? m->x + m->w : m->x - 1;
            if (k == me + s) { ol_seg(edge, my, s > 0 ? z->x - 1 : z->x + z->w, my); continue; }      /* the nearest: a side line */
            int up = edge + s * OL_HG, ry = m->y - 6, zx = z->x + z->w / 2;      /* further out: up beside the parent, over, down */
            ol_seg(up, my, up, ry); ol_seg(up, ry, zx, ry); ol_seg(zx, ry, zx, z->y);
        }
    }
    return b;
}

/* ---- dotted links: cheapest way round the desks on a 4 px grid (a turn costs, running along a solid line costs) ---- */
#define OL_G 4
static void ol_route(int from, int to, int below) {
    int gw = ol->W / OL_G + 1, gh = ol->H / OL_G + 1, n = gw * gh;
    unsigned char *cost = (unsigned char *)calloc((size_t)n, 1); int *dist = (int *)malloc((size_t)n * 5 * sizeof(int)), *prev = (int *)malloc((size_t)n * 5 * sizeof(int));
    long cap = (long)n * 24; int *heap = (int *)malloc((size_t)cap * 2 * sizeof(int)); long hn = 0;
    if (!cost || !dist || !prev || !heap) goto done;
    for (int i = 0; i < ol_org->nn; i++) { OlRect *r = &ol->box[i]; for (int y = (r->y - 3) / OL_G; y <= (r->y + r->h + 2) / OL_G; y++) for (int x = (r->x - 3) / OL_G; x <= (r->x + r->w + 2) / OL_G; x++) if (x >= 0 && y >= 0 && x < gw && y < gh) cost[y * gw + x] = 255; }
    for (int i = 0; i < ol->ns; i++) { OlRect *r = &ol->seg[i]; for (int y = (r->y - 2) / OL_G; y <= (r->y + r->h + 1) / OL_G; y++) for (int x = (r->x - 2) / OL_G; x <= (r->x + r->w + 1) / OL_G; x++) if (x >= 0 && y >= 0 && x < gw && y < gh && cost[y * gw + x] != 255) cost[y * gw + x] = 12; }
    OlRect a = ol->box[from], b = ol->box[to];
    for (int i = 0; i < n * 5; i++) { dist[i] = 1 << 30; prev[i] = -1; }
#define OL_PUSH(st, d) do { if (hn < cap) { long at = hn++; while (at && heap[(at - 1) / 2 * 2] > (d)) { heap[at * 2] = heap[(at - 1) / 2 * 2]; heap[at * 2 + 1] = heap[(at - 1) / 2 * 2 + 1]; at = (at - 1) / 2; } heap[at * 2] = (d); heap[at * 2 + 1] = (st); } } while (0)
    static const int dx[5] = { 1, -1, 0, 0, 0 }, dy[5] = { 0, 0, 1, -1, 0 };
    /* out of a side of the source, a few steps before it may turn */
    int right = b.x + b.w / 2 >= a.x + a.w / 2, my = (a.y + a.h / 2) / OL_G;
    for (int side = 0; side < 2; side++) {
        int d = side ? !right : right, x = d ? (a.x + a.w + 2) / OL_G + 1 : (a.x - 3) / OL_G - 1, k;
        for (k = 0; k < 4 && x >= 0 && x < gw && cost[my * gw + x] != 255; k++) x += d ? 1 : -1;
        if (k < 1) continue;
        x -= d ? 1 : -1; int st = (my * gw + x) * 5 + (d ? 0 : 1), pen = side ? 60 : 0;
        dist[st] = pen; OL_PUSH(st, pen);
    }
    /* into the top of the target, off centre when a solid drop already comes in there */
    int gx = (b.x + b.w / 2 + (below ? b.w / 4 : 0)) / OL_G, gy = (b.y - 3) / OL_G - 1, found = -1;
    if (gy < 0) gy = 0;
    while (hn) {
        int d = heap[0], st = heap[1]; hn--;
        { int ld = heap[hn * 2], ls = heap[hn * 2 + 1]; long at = 0; for (;;) { long c = at * 2 + 1; if (c >= hn) break; if (c + 1 < hn && heap[(c + 1) * 2] < heap[c * 2]) c++; if (heap[c * 2] >= ld) break; heap[at * 2] = heap[c * 2]; heap[at * 2 + 1] = heap[c * 2 + 1]; at = c; } heap[at * 2] = ld; heap[at * 2 + 1] = ls; }
        if (d > dist[st]) continue;
        int cell = st / 5, dir = st % 5, x = cell % gw, y = cell / gw;
        if (x == gx && y == gy) { found = st; break; }
        for (int nd = 0; nd < 4; nd++) {
            int nx = x + dx[nd], ny = y + dy[nd]; if (nx < 0 || ny < 0 || nx >= gw || ny >= gh || cost[ny * gw + nx] == 255) continue;
            int step = 1 + cost[ny * gw + nx] + (dir != 4 && nd != dir ? 20 : 0), ns = (ny * gw + nx) * 5 + nd;
            if (d + step < dist[ns]) { dist[ns] = d + step; prev[ns] = st; OL_PUSH(ns, d + step); }
        }
    }
    if (found >= 0) {      /* dots every 10 px, counted back from the desk it ends on */
        int px = gx * OL_G, py = b.y - 2, left = 0;
        for (int st = found; st >= 0; st = prev[st]) {
            int cx = st / 5 % gw * OL_G, cy = st / 5 / gw * OL_G;
            while (px != cx || py != cy) {
                if (!left && ol->nd < OL_DOTS) { ol->dot[ol->nd].x = (short)px; ol->dot[ol->nd].y = (short)py; ol->nd++; left = 10; }
                if (px != cx) px += px < cx ? 1 : -1; else py += py < cy ? 1 : -1;
                if (left) left--;
            }
        }
        int out = px > a.x + a.w / 2;
        for (int x = px; out ? x > a.x + a.w : x < a.x - 1; x += out ? -10 : 10) if (ol->nd < OL_DOTS) { ol->dot[ol->nd].x = (short)x; ol->dot[ol->nd].y = (short)py; ol->nd++; }
    }
#undef OL_PUSH
done:
    free(cost); free(dist); free(prev); free(heap);
}

/* side[i]: where node i's style stands: 0 below its parent, 1 beside it on the right, 2 on the left, 3 roams (not placed here) */
static void org_layout(const Org *o, const unsigned char *side, int W, int H, OrgLayout *out) {
    static const int size[7][3] = { { 96, 2, 165 }, { 72, 2, 150 }, { 48, 2, 112 }, { 48, 1, 84 }, { 36, 1, 66 }, { 28, 1, 52 }, { 20, 1, 40 } };
    ol_org = o; ol = out; memcpy(ol_side, side, sizeof ol_side);
    int root[ORG_MAX], nroot = 0; for (int i = 0; i < o->nn; i++) if (o->n[i].parent < 0 && side[i] != 3) root[nroot++] = i;
    OlBlock b[ORG_MAX]; int total = 0, tall = 0, top;
    for (int s = 0; s < 7; s++) {
        ol->u = size[s][0]; ol->ts = size[s][1]; ol->bw = size[s][2]; ol->W = W; ol->H = H; ol->ns = ol->nd = 0;
        memset(ol_memo_n, 0, sizeof ol_memo_n);
        total = -OL_HG; tall = 0; top = ol->u / 6 + 2;
        for (int r = 0; r < nroot; r++) { b[r] = ol_node(root[r], W - 4, 0, 0, 0, 1, 0); total += b[r].w + OL_HG; if (b[r].h > tall) tall = b[r].h; }
        ol->fits = total <= W && tall + top + 2 <= H;
        if (ol->fits || s == 6) break;
    }
    memset(ol->box, 0, sizeof ol->box);
    for (int r = 0, x = (W - total) / 2; r < nroot; r++) { ol_node(root[r], W - 4, x, ol->u / 6 + 2, 1, 1, 0); x += b[r].w + OL_HG; }
    for (int i = 0; i < o->nl; i++) {
        int f = -1, t = -1; for (int k = 0; k < o->nn; k++) { if (!strcmp(o->n[k].id, o->l[i].from)) f = k; if (!strcmp(o->n[k].id, o->l[i].to)) t = k; }
        if (f < 0 || t < 0 || f == t) continue;
        int drop = o->n[t].parent >= 0 && !ol_side[t];      /* a solid line already comes into its top: from above, or off the rail */
        for (int k = 0; k < t; k++) if (ol_side[t] && o->n[k].parent == o->n[t].parent && ol_side[k] == ol_side[t]) drop = 1;
        ol_route(f, t, drop);
    }
}
