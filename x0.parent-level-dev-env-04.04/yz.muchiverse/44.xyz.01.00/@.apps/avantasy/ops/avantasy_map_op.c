/* avantasy_map_op <world.pdl> <map.pdl> <ledger> book <outdir> | ascii [room] | picture <out.ppm> [room]
 * The map is a PROJECTION: the ledger (through `avantasy_op ... dump`) plus the rows of map.pdl, written as a house map book. Nothing here is read back as input,
 * so the whole book can be deleted and written again with identical bytes. No rule is here.
 * book:    game.pdl view.pdl and, for every room, <room>/{cells.txt map.txt events.txt events.pdl ascii_legend.txt extrusion.pdl cells.rgba}
 * ascii:   the same room as text, with a key (default: the room the army is in)
 * picture: my own small isometric drawing of the room (PPM). It is NOT the house 3D engine's render.
 * Exit 0 done, 2 usage or bad data. avantasy_op is the program beside this one. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
typedef struct { char f[9][96]; int n; } Row;
static Row M[320], D[512]; static int nm, nd;
#define TP 24
static int split(char *s, Row *r) { r->n = 0; while (s && r->n < 9) { char *q = strstr(s, " | "); if (q) { *q = 0; q += 3; } else if ((q = strchr(s, '|'))) *q++ = 0; while (*s == ' ') s++; size_t n = strlen(s); while (n && strchr(" \r\n", s[n-1])) s[--n] = 0; snprintf(r->f[r->n++], 96, "%s", s); s = q; } return r->n; }
static int is(const Row *r, const char *k) { return !strcmp(r->f[0], k); }
static const char *here(void) { for (int i = 0; i < nd; i++) if (is(&D[i], "room") && atoi(D[i].f[3])) return D[i].f[1]; return ""; }
static Row *legend(char g) { for (int i = 0; i < nm; i++) if (is(&M[i], "LEGEND") && M[i].f[1][0] == g) return &M[i]; fprintf(stderr, "no LEGEND for '%c'\n", g); exit(2); }
static int legend_index(char g) { int k = 1; for (int i = 0; i < nm; i++) if (is(&M[i], "LEGEND")) { if (M[i].f[1][0] == g) return k; k++; } return 0; }
static Row *mark(const char *k) { for (int i = 0; i < nm; i++) if (is(&M[i], "MARK") && !strcmp(M[i].f[1], k)) return &M[i]; fprintf(stderr, "no MARK %s\n", k); exit(2); }
static Row *spot(const char *room, const char *k) { for (int i = 0; i < nm; i++) if (is(&M[i], "SPOT") && !strcmp(M[i].f[1], room) && !strcmp(M[i].f[2], k)) return &M[i]; return NULL; }
static const char *G[64]; static int gh, gw;
static void room_grid(const char *room) { gh = gw = 0; for (int i = 0; i < nm; i++) if (is(&M[i], "ROW") && !strcmp(M[i].f[1], room) && gh < 64) { G[gh] = M[i].f[2]; int w = (int)strlen(G[gh]); if (!gw) gw = w; if (w != gw) { fprintf(stderr, "room %s: row %d has width %d, not %d\n", room, gh + 1, w, gw); exit(2); } gh++; } if (!gh) { fprintf(stderr, "no ROW for room %s\n", room); exit(2); } }
/* FIELD desks: one battle field per foe, made from FIELD / SHAPE rows and the ledger's battle history. Nothing is placed by hand. */
static int is_field(const char *id) { return !strncmp(id, "field_", 6); }
static Row *frow(const char *key, const char *sub) { for (int i = 0; i < nm; i++) if (is(&M[i], "FIELD") && !strcmp(M[i].f[1], key) && (!sub || !strcmp(M[i].f[2], sub))) return &M[i]; return NULL; }
static Row *need_frow(const char *key) { Row *r = frow(key, NULL); if (!r) { fprintf(stderr, "no FIELD %s\n", key); exit(2); } return r; }
static void grid(const char *id) {
    if (!is_field(id)) { room_grid(id); return; }
    static char FG[64][65]; Row *s = need_frow("size"), *g = frow("ground", id + 6); if (!g) g = frow("ground", "*"); if (!g) { fprintf(stderr, "no FIELD ground for %s\n", id); exit(2); }
    gw = atoi(s->f[2]); gh = atoi(s->f[3]); if (gw < 8 || gw > 64 || gh < 8 || gh > 64) { fprintf(stderr, "bad FIELD size\n"); exit(2); }
    for (int y = 0; y < gh; y++) { for (int x = 0; x < gw; x++) FG[y][x] = (!x || !y || x == gw - 1 || y == gh - 1) ? g->f[4][0] : g->f[3][0]; FG[y][gw] = 0; G[y] = FG[y]; }
}
typedef struct { int x, y, r, g, b; char letter; char what[128]; int down; } Ev;
static Ev E[200]; static int ne;
static void add(int x, int y, int r, int g, int b, char letter, const char *what) { if (ne >= 200) return; Ev *e = &E[ne++]; e->x = x; e->y = y; e->r = r; e->g = g; e->b = b; e->letter = letter; e->down = 0; snprintf(e->what, sizeof e->what, "%s", what); }
/* the markers of one room, from state */
static Row *battle(const char *room) { for (int i = 0; i < nd; i++) if (is(&D[i], "battle") && !strcmp(D[i].f[1], room)) return &D[i]; return NULL; }
static int ceil_div(int a, int b) { return (a + b - 1) / b; }
/* the k-th place of a formation, counted from its front line: SHAPE | form | step_x | step_y | widths of each line (the last repeats) */
static void place(const char *form, int k, int *x, int *depth) {
    Row *s = NULL; for (int i = 0; i < nm; i++) if (is(&M[i], "SHAPE") && !strcmp(M[i].f[1], form)) s = &M[i];
    if (!s) { fprintf(stderr, "no SHAPE %s\n", form); exit(2); }
    int sx = atoi(s->f[2]), sy = atoi(s->f[3]), w = 0; const char *p = s->f[4];
    for (int line = 0;; line++) { int used = 0, v = 0; if (sscanf(p, "%d%n", &v, &used) == 1) { w = v; p += used; } if (w < 1) { fprintf(stderr, "bad SHAPE %s\n", form); exit(2); }
        if (k < w) { *x = gw / 2 - (w - 1) * sx / 2 + k * sx; *depth = line * sy; return; } k -= w; }
}
static void stand(int x, int y, const char *colour_row, unsigned rgb, char letter, const char *what, int down) {
    x = x < 1 ? 1 : x > gw - 2 ? gw - 2 : x; y = y < 1 ? 1 : y > gh - 2 ? gh - 2 : y;
    int r = rgb >> 16 & 255, g = rgb >> 8 & 255, b = rgb & 255;
    if (colour_row) { Row *m = mark(colour_row); r = atoi(m->f[2]); g = atoi(m->f[3]); b = atoi(m->f[4]); }
    if (down) { Row *m = mark("fallen"); r = atoi(m->f[2]); g = atoi(m->f[3]); b = atoi(m->f[4]); letter = m->f[5][0]; }
    int before = ne; add(x, y, r, g, b, letter, what); if (ne > before) E[before].down = down;
}
static void field_events(const char *room) { ne = 0;
    Row *b = battle(room); if (!b) { fprintf(stderr, "no battle at %s\n", room); exit(2); }
    int foe_start = atoi(b->f[3]), foe_now = atoi(b->f[4]), clashes = atoi(b->f[7]), ranks_total = 0;
    for (int i = 0; i < nd; i++) if (is(&D[i], "fighter") && !strcmp(D[i].f[1], room) && atoi(D[i].f[7]) == 1) ranks_total += atoi(D[i].f[4]);
    int most = atoi(need_frow("max_markers")->f[2]), per = atoi(need_frow("per_marker")->f[2]); if (per < 1 || most < 1) { fprintf(stderr, "bad FIELD numbers\n"); exit(2); }
    int big = ranks_total > foe_start ? ranks_total : foe_start; if (ceil_div(big, per) > most) per = ceil_div(big, most);
    Row *gp = need_frow("gap"); int gap = atoi(gp->f[2]) - clashes * atoi(gp->f[3]); if (gap < 1) gap = 1;
    int mine_front = gh / 2 + (gap + 1) / 2, foe_front = mine_front - gap - 1, k = 0, rear = 0;
    char t[128];
    for (int i = 0; i < nd; i++) if (is(&D[i], "fighter") && !strcmp(D[i].f[1], room) && atoi(D[i].f[7]) == 1) { Row *u = &D[i];
        int start = atoi(u->f[4]), now = atoi(u->f[5]), places = ceil_div(start, per), live = ceil_div(now, per); unsigned c = (unsigned)strtoul(u->f[8] + 1, NULL, 16);
        snprintf(t, sizeof t, "%s: %d of %d stand", u->f[3], now, start);
        for (int j = 0; j < places; j++, k++) { int x, d; place(b->f[6], k, &x, &d); if (d > rear) rear = d; stand(x, mine_front + d, NULL, c, mark(u->f[6])->f[5][0], t, j < places - live); } }
    int officers = 0;
    for (int i = 0; i < nd; i++) if (is(&D[i], "fighter") && !strcmp(D[i].f[1], room) && atoi(D[i].f[7]) > 1) { Row *u = &D[i]; unsigned c = (unsigned)strtoul(u->f[8] + 1, NULL, 16); int down = atoi(u->f[5]) <= 0;
        snprintf(t, sizeof t, "%s%s", u->f[3], down ? " has fallen" : "");
        int side = (officers % 2) ? (officers + 1) / 2 : -(officers / 2); officers++;
        stand(gw / 2 + side * 2, mine_front + rear + atoi(u->f[7]), NULL, c, mark(u->f[6])->f[5][0], t, down); }
    int places = ceil_div(foe_start, per), live = ceil_div(foe_now, per);
    snprintf(t, sizeof t, "%s: %d of %d stand", b->f[2], foe_now, foe_start);
    for (int j = 0; j < places; j++) { int x, d; place(b->f[5], j, &x, &d); stand(x, foe_front - d, "foe", 0, mark("foe")->f[5][0], t, j < places - live); }
}
static void room_events(const char *room) { ne = 0; char t[128]; Row *s;
    if ((s = spot(room, "stores"))) { Row *m = mark("stores"); add(atoi(s->f[3]), atoi(s->f[4]), atoi(m->f[2]), atoi(m->f[3]), atoi(m->f[4]), m->f[5][0], m->f[6]); }
    for (int i = 0; i < nd; i++) if (is(&D[i], "foe") && !strcmp(D[i].f[1], room) && atoi(D[i].f[3]) > 0 && (s = spot(room, "foe"))) { Row *m = mark("foe"); snprintf(t, sizeof t, "%s, %s strong", D[i].f[2], D[i].f[3]); add(atoi(s->f[3]), atoi(s->f[4]), atoi(m->f[2]), atoi(m->f[3]), atoi(m->f[4]), m->f[5][0], t); }
    { int k = 0; for (int i = 0; i < nd; i++) if (is(&D[i], "folk") && !strcmp(D[i].f[2], room) && (s = spot(room, "work"))) { Row *m = mark(D[i].f[4]); snprintf(t, sizeof t, "%s workers x%s at %s", D[i].f[4], D[i].f[3], D[i].f[1]); add(atoi(s->f[3]) + (k % 6) * 2, atoi(s->f[4]) + k / 6, atoi(m->f[2]), atoi(m->f[3]), atoi(m->f[4]), m->f[5][0], t); k++; } }
    if (strcmp(room, here()) || !(s = spot(room, "army"))) return;
    int k = 0; for (int i = 0; i < nd; i++) if (is(&D[i], "unit")) { Row *u = &D[i]; unsigned c = (unsigned)strtoul(u->f[5] + 1, NULL, 16); snprintf(t, sizeof t, "%s x%s", u->f[2], u->f[3]); add(atoi(s->f[3]) + (k % 6) * 2, atoi(s->f[4]) + k / 6, c >> 16 & 255, c >> 8 & 255, c & 255, mark(u->f[4])->f[5][0], t); k++; } }
static void events(const char *id) { if (is_field(id)) field_events(id + 6); else room_events(id); }
static FILE *out(const char *dir, const char *sub, const char *name) { char p[4096]; if (sub) snprintf(p, sizeof p, "%s/%s/%s", dir, sub, name); else snprintf(p, sizeof p, "%s/%s", dir, name); FILE *f = fopen(p, "wb"); if (!f) { perror(p); exit(2); } return f; }
static char DK[32][96], DL[32][192]; static int ndk; static long moves;
static void desks(void) { ndk = 0; for (int i = 0; i < nd && ndk < 32; i++) if (is(&D[i], "room")) { snprintf(DK[ndk], 96, "%s", D[i].f[1]); snprintf(DL[ndk++], 192, "%s", D[i].f[2]); }
    for (int i = 0; i < nd && ndk < 32; i++) if (is(&D[i], "battle")) { snprintf(DK[ndk], 96, "field_%.80s", D[i].f[1]); snprintf(DL[ndk++], 192, "Field: %.90s", D[i].f[2]); } }
static void book(const char *dir) {
    mkdir(dir, 0755);
    FILE *g = out(dir, NULL, "game.pdl"); int nl = 0; desks();
    for (int i = 0; i < nm; i++) nl += is(&M[i], "LEGEND");
    fprintf(g, "SECTION      | KEY                | VALUE\n----------------------------------------------------------------------\nGAME         | type               | board-game\nGAME         | icon               | 🏰\nGAME         | label              | Avantasy\nGAME         | n_chunks           | 1\nGAME         | chunk_0_x          | 0\nGAME         | chunk_0_y          | 0\nGAME         | n_desks            | %d\n", ndk);
    for (int i = 0; i < ndk; i++) fprintf(g, "GAME         | desk_%d_id          | %s\nGAME         | desk_%d_label       | %s\n", i + 1, DK[i], i + 1, DL[i]);
    fclose(g);
    g = out(dir, NULL, "view.pdl"); fprintf(g, "VIEW | cell_px | %d\nVIEW | default_style | tiles\n", TP); fclose(g);
    for (int i = 0; i < ndk; i++) { const char *room = DK[i]; grid(room); events(room);
        char p[4096]; snprintf(p, sizeof p, "%s/%s", dir, room); mkdir(p, 0755);
        FILE *c = out(dir, room, "cells.txt"), *m = out(dir, room, "map.txt");
        fprintf(c, "width=%d\nheight=%d\ntile_px=%d\natlas_cols=16\natlas_tiles=%d\nrock_slot=1\ncells\n", gw, gh, TP, nl + 1);
        /* cells are "floor slot, wall slot" (no depth: the floor stays at level 1): a raised glyph wears its own tile on its sides (its height comes from extrusion.pdl) */
        for (int y = 0; y < gh; y++) { for (int x = 0; x < gw; x++) { int h = atoi(legend(G[y][x])->f[2]), t = legend_index(G[y][x]); fprintf(c, "%d,%d%c", t, h > 0 ? t : 0, x + 1 < gw ? ' ' : '\n'); } fprintf(m, "%s\n", G[y]); }
        fclose(c); fclose(m);
        /* START.txt: the cell a viewer begins on (the house's chunk generator reads it). The free floor cell nearest the middle, so a page never opens on empty sky. */
        { int bx = gw / 2, by = gh / 2, best = 1 << 30; for (int y = 0; y < gh; y++) for (int x = 0; x < gw; x++) if (atoi(legend(G[y][x])->f[2]) == 0) { int d = (x - gw / 2) * (x - gw / 2) + (y - gh / 2) * (y - gh / 2); if (d < best) { best = d; bx = x; by = y; } }
          FILE *st = out(dir, room, "START.txt"); fprintf(st, "x=%d\ny=%d\n", bx, by); fclose(st); }
        FILE *ev = out(dir, room, "events.txt"), *ep = out(dir, room, "events.pdl");
        for (int k = 0; k < ne; k++) { if (E[k].down) fprintf(ev, "%d %d %d %d %d blood 0 0 0 0.10 1.00 0.10 0.90 1.12 0.90\n", E[k].x, E[k].y, E[k].r, E[k].g, E[k].b); else fprintf(ev, "%d %d %d %d %d !%c 0 2 1\n", E[k].x, E[k].y, E[k].r, E[k].g, E[k].b, E[k].letter);
            fprintf(ep, "# %s\nEVENT | x=%d y=%d glyph=%c | trigger=player-touch cmds=note\n", E[k].what, E[k].x, E[k].y, E[k].letter); }
        for (int x = 0; x < nd; x++) if (is(&D[x], "exit") && !strcmp(D[x].f[1], room)) { int dy = !strcmp(D[x].f[2], "north") ? 0 : !strcmp(D[x].f[2], "south") ? gh - 1 : gh / 2; int dx = !strcmp(D[x].f[2], "west") ? 0 : !strcmp(D[x].f[2], "east") ? gw - 1 : -1;
            if (dx < 0) { const char *q = strchr(G[dy], 'D'); dx = q ? (int)(q - G[dy]) : gw / 2; }
            fprintf(ep, "EVENT | x=%d y=%d glyph=D | trigger=player-touch cmds=go %s\n", dx, dy, D[x].f[2]); }
        fclose(ev); fclose(ep);
        FILE *al = out(dir, room, "ascii_legend.txt"), *ex = out(dir, room, "extrusion.pdl");
        fprintf(ex, "SECTION      | KEY                | VALUE\n----------------------------------------------------------------------\nMETA         | map_id             | avantasy\nMETA         | desk_id            | %s\n", room);
        for (int k = 0; k < nm; k++) if (is(&M[k], "LEGEND")) { Row *l = &M[k]; fprintf(al, "%s|%s|%s|%s|%s|-|%s|%s\n", l->f[1], l->f[2], l->f[3], l->f[4], l->f[5], l->f[6], l->f[7]); fprintf(ex, "EXTRUDE      | %s                  | %s\n", l->f[1], l->f[2]); }
        fprintf(ex, "EXTRUDE      | default            | 0\n"); fclose(al); fclose(ex);
        /* the atlas: tile 0 clear, then one tile per LEGEND row in its colour, with a darker edge and a sparse speckle */
        static unsigned char at[16 * TP * 4 * TP * 4]; int tiles = nl + 1, ah = (tiles + 15) / 16 * TP, aw = 16 * TP; if (tiles > 64) { fprintf(stderr, "too many LEGEND rows\n"); exit(2); }
        memset(at, 0, sizeof at); for (int k = 0, t = 1; k < nm; k++) if (is(&M[k], "LEGEND")) { for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) { int edge = !x || !y, dot = ((x * 7 + y * 13 + t * 5) % 23) == 0; unsigned char *px = at + ((size_t)(t / 16 * TP + y) * aw + t % 16 * TP + x) * 4;
                    for (int c = 0; c < 3; c++) { int v = atoi(M[k].f[3 + c]); v = edge ? v * 7 / 10 : dot ? v * 85 / 100 : v; px[c] = (unsigned char)v; } px[3] = 255; } t++; }
        FILE *a = out(dir, room, "cells.rgba"); fwrite(at, 4, (size_t)aw * ah, a); fclose(a);
        /* the engine reloads a desk when this file's SIZE changes: one byte a ledger move, so the same ledger gives the same bytes */
        FILE *mk = out(dir, room, "cells.marker"); for (long b = 0; b <= moves && b < 100000; b++) fputc('1', mk); fclose(mk); }
    printf("BOOK %d desks in %s\n", ndk, dir);
}
static const char *room_name(const char *id) { desks(); for (int i = 0; i < ndk; i++) if (!strcmp(DK[i], id)) return DL[i]; fprintf(stderr, "no room %s\n", id); exit(2); }
static void ascii(const char *room) {
    const char *name = room_name(room); grid(room); events(room); printf("%s%s\n", name, strcmp(is_field(room) ? room + 6 : room, here()) ? "" : " (your army is here)");
    int top = 0, bottom = gh - 1; if (is_field(room) && ne) { top = gh; bottom = 0; for (int k = 0; k < ne; k++) { if (E[k].y - 1 < top) top = E[k].y - 1; if (E[k].y + 1 > bottom) bottom = E[k].y + 1; } }
    for (int y = top; y <= bottom; y++) { for (int x = 0; x < gw; x++) { char c = legend(G[y][x])->f[7][0]; for (int k = 0; k < ne; k++) if (E[k].x == x && E[k].y == y) c = E[k].letter; putchar(c); } putchar('\n'); }
    for (int k = 0; k < ne; k++) { int seen = 0; for (int j = 0; j < k; j++) seen |= E[j].letter == E[k].letter && !strcmp(E[j].what, E[k].what); if (!seen) printf("  %c  %s\n", E[k].letter, E[k].what); }
    printf("  "); for (int k = 0; k < nm; k++) if (is(&M[k], "LEGEND")) { char g = M[k].f[1][0]; int used = 0; for (int y = 0; y < gh; y++) used |= strchr(G[y], g) != NULL; if (used) printf("%s %s  ", M[k].f[7], M[k].f[6]); } puts("");
}
#define IW 800
#define IH 520
static unsigned char P[IH][IW][3];
static void px(int x, int y, int r, int g, int b) { if (x >= 0 && x < IW && y >= 0 && y < IH) { P[y][x][0] = (unsigned char)r; P[y][x][1] = (unsigned char)g; P[y][x][2] = (unsigned char)b; } }
/* a block whose top is the diamond centred at cx,cy (half width 20, half height 10), standing `deep` pixels above its foot */
static void block(int cx, int cy, int hw, int deep, int r, int g, int b) { int hh = hw / 2;
    for (int dx = -hw; dx <= hw; dx++) { int e = hh - abs(dx) * hh / hw; int side = dx < 0 ? 72 : 52; for (int y = cy + e; y <= cy + e + deep; y++) px(cx + dx, y, r * side / 100, g * side / 100, b * side / 100); for (int y = cy - e; y <= cy + e; y++) px(cx + dx, y, r, g, b); } }
static const char *FONT = "A25755 B65656 C34443 D65556 E74647 F74644 G34553 H55755 I72227 J11152 K55655 L44447 M57755 N65555 O25552 P65644 Q25573 R65655 S34216 T72222 U55557 V55522 W55775 X55255 Y55222 Z71247 ";
static void letter(int x, int y, char ch, int k) { const char *p = strchr(FONT, ch); while (p && (p - FONT) % 7) p = strchr(p + 1, ch); if (!p) return; for (int r = 0; r < 5; r++) { int bits = p[1 + r] - '0'; for (int c = 0; c < 3; c++) if (bits >> (2 - c) & 1) for (int a = 0; a < k; a++) for (int b = 0; b < k; b++) px(x + c * k + a, y + r * k + b, 255, 255, 255); } }
static void picture(const char *path, const char *room) {
    room_name(room); grid(room); events(room); for (int y = 0; y < IH; y++) for (int x = 0; x < IW; x++) px(x, y, 14, 14, 24);
    int hw = 20, ox = IW / 2 - (gw - gh) * hw / 2, oy = 90;
    for (int s = 0; s <= gw + gh - 2; s++) for (int x = 0; x < gw; x++) { int y = s - x; if (y < 0 || y >= gh) continue; Row *l = legend(G[y][x]); int h = atoi(l->f[2]), cx = ox + (x - y) * hw, cy = oy + (x + y) * hw / 2;
        block(cx, cy - h * 8, hw, 14 + h * 8, atoi(l->f[3]), atoi(l->f[4]), atoi(l->f[5]));
        for (int k = 0; k < ne; k++) if (E[k].x == x && E[k].y == y) { int top = cy - (h > 0 ? h : 0) * 8 - 26; block(cx, top, 11, 24, E[k].r, E[k].g, E[k].b); letter(cx - 4, top - 24, E[k].letter, 3); } }
    FILE *f = fopen(path, "wb"); if (!f) { perror(path); exit(2); } fprintf(f, "P6\n%d %d\n255\n", IW, IH); fwrite(P, 1, sizeof P, f); fclose(f); printf("PICTURE %s\n", path);
}
static void dump(const char *self, const char *world, const char *ledger) {
    char op[4096]; snprintf(op, sizeof op, "%s", self); char *s = strrchr(op, '/'); snprintf(s ? s + 1 : op, 64, "%s", strstr(self, ".+x") ? "avantasy_op.+x" : "avantasy_op.bin");
    int fd[2]; if (pipe(fd)) exit(2); pid_t p = fork(); if (!p) { dup2(fd[1], 1); close(fd[0]); execl(op, op, world, ledger, "dump", (char *)NULL); perror(op); _exit(127); }
    close(fd[1]); FILE *f = fdopen(fd[0], "r"); char ln[512]; while (nd < 512 && fgets(ln, sizeof ln, f)) if (split(ln, &D[nd]) > 1) nd++; fclose(f);
    int st = 0; waitpid(p, &st, 0); if (!WIFEXITED(st) || WEXITSTATUS(st)) { for (int i = 0; i < nd; i++) fprintf(stderr, "%s %s\n", D[i].f[0], D[i].f[1]); fprintf(stderr, "avantasy_map_op: the state could not be read\n"); exit(2); }
}
int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "usage: avantasy_map_op world.pdl map.pdl ledger book <outdir> | ascii [room] | picture <out.ppm> [room]\n"); return 2; }
    FILE *f = fopen(argv[2], "r"); if (!f) { perror(argv[2]); return 2; } char ln[512]; while (nm < 320 && fgets(ln, sizeof ln, f)) if (strncmp(ln, "# ", 2) && split(ln, &M[nm]) > 1) nm++; fclose(f);
    dump(strchr(argv[0], '/') ? argv[0] : "./x", argv[1], argv[3]);
    { FILE *l = fopen(argv[3], "r"); int c; while (l && (c = fgetc(l)) != EOF) moves += c == '\n'; if (l) fclose(l); }
    const char *v = argv[4];
    if (!strcmp(v, "book") && argc > 5) book(argv[5]);
    else if (!strcmp(v, "ascii")) { static char id[96]; snprintf(id, sizeof id, "%s", argc > 5 ? argv[5] : here()); Row *b = argc > 5 ? NULL : battle(here());   /* while a fight is on, the room you stand in is its battle field */
        if (b && atoi(b->f[4]) > 0 && atoi(b->f[7]) > 0) snprintf(id, sizeof id, "field_%.80s", b->f[1]); 
        ascii(id); }
    else if (!strcmp(v, "picture") && argc > 5) picture(argv[5], argc > 6 ? argv[6] : here());
    else { fprintf(stderr, "unknown map verb %s\n", v); return 2; }
    return 0;
}
