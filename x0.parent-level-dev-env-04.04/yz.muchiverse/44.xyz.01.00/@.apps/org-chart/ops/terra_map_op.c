/* terra_map_op <house> <terra.pdl> <moves.ledger> book <outdir> [<epoch> <round>]
 *              <house> <terra.pdl> <moves.ledger> move <pet> <x> <y> <z> <actor> <epoch>
 *              <house> <terra.pdl> <moves.ledger> care <pet> <verb> <actor> <epoch>
 * The ledger "epoch|actor|pet|move|x|y|z|round" is the only authority for where a pet is (z = height above the floor). `move` and `care` are the verbs that append a row
 * (care: to the SPOT of that care verb; a verb with no SPOT moves nothing). `book` is a PROJECTION of the rows of terra.pdl plus the ledger: a house map book that is
 * never read back, so it can be deleted and written again with identical bytes. With <epoch> <round> the book stops after that battle round.
 * Exit 0 done, 2 usage or bad data. Build: scripts/build.sh */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#define MP 32
#define TP 24
typedef struct { char g, name[32]; int h, r, gr, b; } Leg;
typedef struct { char id[32], art[256]; int x, y, z; unsigned char px[24 * 16 * 4]; int r, g, b; } Pet;
typedef struct { char verb[16]; int x, y, z, across; } Spot;
typedef struct { char id[32], label[48]; int x, y, w, h; } Desk;
static Leg L[16]; static Pet P[MP]; static Spot S[16]; static Desk K[8]; static int nl, np, ns, nk, W, H, nr;
static char G[64][65];
static void die(const char *what, const char *arg) { fprintf(stderr, "terra_map_op: %s %s\n", what, arg); exit(2); }
static void load(const char *path) {
    FILE *f = fopen(path, "r"); char l[600]; if (!f) die("cannot read", path);
    while (fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n")] = 0; Leg *g = &L[nl]; Pet *p = &P[np]; Spot *s = &S[ns]; Desk *k = &K[nk];
        if (sscanf(l, "SIZE | %d | %d", &W, &H) == 2) continue;
        if (!strncmp(l, "ROW | ", 6)) { if (nr < 64) snprintf(G[nr++], 65, "%.64s", l + 6); }
        else if (nl < 15 && sscanf(l, "LEGEND | %c | %d | %d | %d | %d | %31[^\n]", &g->g, &g->h, &g->r, &g->gr, &g->b, g->name) == 6) nl++;
        else if (np < MP && sscanf(l, "PET | %31s | %255s | %d | %d | %d", p->id, p->art, &p->x, &p->y, &p->z) == 5) np++;
        else if (ns < 16 && sscanf(l, "SPOT | %15s | %d | %d | %d | %d", s->verb, &s->x, &s->y, &s->z, &s->across) == 5) ns++;
        else if (nk < 8 && sscanf(l, "DESK | %31s | %47[^|]| %d | %d | %d | %d", k->id, k->label, &k->x, &k->y, &k->w, &k->h) == 6) { size_t n = strlen(k->label); while (n && k->label[n - 1] == ' ') k->label[--n] = 0; nk++; }
    }
    fclose(f);
    if (W < 1 || H < 1 || W > 64 || H > 64 || nr != H || !np || !nk || !nl) die("bad SIZE, ROW, PET, DESK or LEGEND rows in", path);
    for (int y = 0; y < H; y++) if ((int)strlen(G[y]) != W) die("a ROW has the wrong width in", path);
    for (int i = 0; i < nk; i++) if (K[i].x < 0 || K[i].y < 0 || K[i].w < 1 || K[i].h < 1 || K[i].x + K[i].w > W || K[i].y + K[i].h > H) die("DESK outside the room:", K[i].id);
}
static int pet_at(const char *id) { for (int i = 0; i < np; i++) if (!strcmp(P[i].id, id)) return i; return -1; }
static int row(const char *l, long *e, char *pet, int *x, int *y, int *z, int *round) {
    return sscanf(l, "%ld|%*[^|]|%31[^|]|%*[^|]|%d|%d|%d|%d", e, pet, x, y, z, round) == 6;
}
/* replay into P[]; returns the number of rows applied */
static long replay(const char *path, long until_e, int until_r) {
    FILE *f = fopen(path, "r"); char l[300], id[32]; long e, n = 0; int x, y, z, r, seen = 0;
    while (f && fgets(l, sizeof l, f)) {
        if (!strchr(l, '\n') || !row(l, &e, id, &x, &y, &z, &r)) continue;
        int i = pet_at(id);
        if (until_e) { int hit = e == until_e && r == until_r; if (seen && !hit) break; seen |= hit; }
        if (i < 0 || x < 0 || y < 0 || x >= W || y >= H || z < 0 || z > 32) continue;
        P[i].x = x; P[i].y = y; P[i].z = z; n++;
    }
    if (f) fclose(f);
    if (until_e && !seen) die("the ledger has no such battle round", "");
    return n;
}
static void append(const char *ledger, const char *pet, const char *move, int x, int y, int z, const char *actor, long epoch) {
    if (pet_at(pet) < 0) die("no PET", pet);
    if (x < 0 || y < 0 || x >= W || y >= H || z < 0 || z > 32) die("outside the room:", pet);
    if (strpbrk(actor, "|\n") || strpbrk(move, "|\n")) die("bad actor or move", "");
    FILE *f = fopen(ledger, "a"); if (!f) die("cannot append to", ledger);
    fprintf(f, "%ld|%s|%s|%s|%d|%d|%d|0\n", epoch, actor, pet, move, x, y, z);
    if (fclose(f)) die("cannot append to", ledger);
}
/* sprite.csv (square, r,g,b,a rows) -> the 16x24 frame the board engine reads for a map event: the picture fills the lower 16x16, feet on the floor */
static void art(const char *house, Pet *p) {
    char path[4400], l[128]; snprintf(path, sizeof path, "%s/%s/sprite.csv", house, p->art);
    FILE *f = fopen(path, "r"); if (!f) die("no art:", path);
    static unsigned char s[128 * 128][4]; int res = 0, n = 0, data = 0, c[4];
    while (fgets(l, sizeof l, f)) {
        if (sscanf(l, "# resolution=%d", &res) == 1) continue;
        if (!data) { data = !strncmp(l, "r,g,b", 5); continue; }
        if (n < 128 * 128 && sscanf(l, "%d,%d,%d,%d", &c[0], &c[1], &c[2], &c[3]) == 4) { for (int k = 0; k < 4; k++) s[n][k] = (unsigned char)c[k]; n++; }
    }
    fclose(f);
    if (res < 16 || res > 128 || n != res * res) die("bad art:", path);
    int y0 = res, y1 = -1;      /* drop the empty lines under the picture so the pet stands ON its cell */
    for (int i = 0; i < n; i++) if (s[i][3] >= 16) { if (i / res < y0) y0 = i / res; if (i / res > y1) y1 = i / res; }
    if (y1 < 0) die("empty art:", path);
    long sr = 0, sg = 0, sb = 0, m = 0;
    memset(p->px, 0, sizeof p->px);
    for (int y = 0; y < 24; y++) for (int x = 0; x < 16; x++) {
        int sy = y1 - (23 - y) * res / 16, sx = x * res / 16 + res / 32;
        if (sy < y0) continue;
        const unsigned char *q = s[sy * res + sx]; if (q[3] < 16) continue;
        unsigned char *d = p->px + (y * 16 + x) * 4; d[0] = q[0]; d[1] = q[1]; d[2] = q[2]; d[3] = 255; sr += q[0]; sg += q[1]; sb += q[2]; m++;
    }
    p->r = m ? (int)(sr / m) : 128; p->g = m ? (int)(sg / m) : 128; p->b = m ? (int)(sb / m) : 128;
}
static void mk(const char *p) { mkdir(p, 0755); }
static FILE *out(const char *dir, const char *sub, const char *name) {
    char p[4600]; if (sub) snprintf(p, sizeof p, "%s/%s/%s", dir, sub, name); else snprintf(p, sizeof p, "%s/%s", dir, name);
    FILE *f = fopen(p, "wb"); if (!f) die("cannot write", p); return f;
}
static const Leg *leg(char c, int *slot) { for (int i = 0; i < nl; i++) if (L[i].g == c) { *slot = i + 1; return &L[i]; } die("no LEGEND for a glyph", ""); return NULL; }
static void book(const char *house, const char *dir, long rows) {
    mk(dir);
    char p[4500];
    snprintf(p, sizeof p, "%s/#.NNEST_ASSETS", dir); mk(p); snprintf(p, sizeof p, "%s/#.NNEST_ASSETS/tsots-characters", dir); mk(p);
    snprintf(p, sizeof p, "%s/#.NNEST_ASSETS/tsots-characters/frames", dir); mk(p);
    for (int i = 0; i < np; i++) { art(house, &P[i]); char n[64]; snprintf(n, sizeof n, "tm_%s_0_2_0.rgba", P[i].id);
        FILE *f = out(p, NULL, n); fwrite(P[i].px, 1, sizeof P[i].px, f); fclose(f); }
    FILE *g = out(dir, NULL, "game.pdl");
    fprintf(g, "SECTION      | KEY                | VALUE\n----------------------------------------------------------------------\nGAME         | type               | board-game\nGAME         | label              | MY TERRA\nGAME         | n_chunks           | 1\nGAME         | chunk_0_x          | 0\nGAME         | chunk_0_y          | 0\nGAME         | n_desks            | %d\n", nk);
    for (int i = 0; i < nk; i++) fprintf(g, "GAME         | desk_%d_id          | %s\nGAME         | desk_%d_label       | %s\n", i + 1, K[i].id, i + 1, K[i].label);
    fclose(g);
    g = out(dir, NULL, "view.pdl"); fprintf(g, "VIEW | cell_px | %d\nVIEW | default_style | tiles\n", TP); fclose(g);
    for (int d = 0; d < nk; d++) { Desk *k = &K[d]; const char *room = k->id;
        snprintf(p, sizeof p, "%s/%s", dir, room); mk(p);
        FILE *c = out(dir, room, "cells.txt"), *m = out(dir, room, "map.txt");
        fprintf(c, "width=%d\nheight=%d\ntile_px=%d\natlas_cols=16\natlas_tiles=%d\nrock_slot=1\nevent_lift=1\ncells\n", k->w, k->h, TP, nl + 1);
        for (int y = 0; y < k->h; y++) { for (int x = 0; x < k->w; x++) { int t; const Leg *q = leg(G[k->y + y][k->x + x], &t); fprintf(c, "%d,%d%c", t, q->h > 0 ? t : 0, x + 1 < k->w ? ' ' : '\n'); } fprintf(m, "%.*s\n", k->w, G[k->y + y] + k->x); }
        fclose(c); fclose(m);
        FILE *st = out(dir, room, "START.txt"); fprintf(st, "x=%d\ny=%d\n", k->w / 2, k->h / 2); fclose(st);
        FILE *ev = out(dir, room, "events.txt"), *ep = out(dir, room, "events.pdl");
        for (int i = 0; i < np; i++) { Pet *a = &P[i]; int x = a->x - k->x, y = a->y - k->y; if (x < 0 || y < 0 || x >= k->w || y >= k->h) continue;
            /* x y r g b name index dir pattern fx fz yaw fy: fy = the height above the floor */
            fprintf(ev, "%d %d %d %d %d tm_%s 0 2 0 0 0 0 %d\n", x, y, a->r, a->g, a->b, a->id, a->z);
            fprintf(ep, "# %s z=%d\nEVENT | x=%d y=%d glyph=%c | trigger=player-touch cmds=note\n", a->id, a->z, x, y, a->id[0]); }
        fclose(ev); fclose(ep);
        FILE *al = out(dir, room, "ascii_legend.txt"), *ex = out(dir, room, "extrusion.pdl");
        fprintf(ex, "SECTION      | KEY                | VALUE\n----------------------------------------------------------------------\nMETA         | map_id             | my-terra\nMETA         | desk_id            | %s\n", room);
        for (int i = 0; i < nl; i++) { fprintf(al, "%c|%d|%d|%d|%d|-|%s|%c\n", L[i].g, L[i].h, L[i].r, L[i].gr, L[i].b, L[i].name, L[i].g); fprintf(ex, "EXTRUDE      | %c                  | %d\n", L[i].g, L[i].h); }
        fprintf(ex, "EXTRUDE      | default            | 0\n"); fclose(al); fclose(ex);
        static unsigned char at[TP * 16 * TP * 4]; memset(at, 0, sizeof at);
        for (int i = 0; i < nl; i++) for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) { int edge = !x || !y, dot = ((x * 7 + y * 13 + (i + 1) * 5) % 23) == 0; unsigned char *q = at + (y * 16 * TP + (i + 1) * TP + x) * 4;
            int v[3] = { L[i].r, L[i].gr, L[i].b }; for (int z = 0; z < 3; z++) q[z] = (unsigned char)(edge ? v[z] * 8 / 10 : dot ? v[z] * 85 / 100 : v[z]); q[3] = 255; }
        FILE *a = out(dir, room, "cells.rgba"); fwrite(at, 1, sizeof at, a); fclose(a);
        /* the engine reloads a desk when this file's SIZE changes: one byte a ledger move */
        FILE *mf = out(dir, room, "cells.marker"); for (long b = 0; b <= rows && b < 100000; b++) fputc('1', mf); fclose(mf); }
    printf("BOOK %d desks, %d pets, %ld moves in %s\n", nk, np, rows, dir);
}
int main(int argc, char **argv) {
    if (argc < 6) die("usage: <house> <terra.pdl> <moves.ledger> book <outdir> [epoch round] | move <pet> <x> <y> <z> <actor> <epoch> | care <pet> <verb> <actor> <epoch>", "");
    load(argv[2]); const char *led = argv[3], *v = argv[4];
    if (!strcmp(v, "book") && (argc == 6 || argc == 8)) book(argv[1], argv[5], replay(led, argc == 8 ? atol(argv[6]) : 0, argc == 8 ? atoi(argv[7]) : 0));
    else if (!strcmp(v, "move") && argc == 11) append(led, argv[5], "walk", atoi(argv[6]), atoi(argv[7]), atoi(argv[8]), argv[9], atol(argv[10]));
    else if (!strcmp(v, "care") && argc == 9) { int i = pet_at(argv[5]); if (i < 0) return 0;
        for (int k = 0; k < ns; k++) if (!strcmp(S[k].verb, argv[6]) && S[k].across > 0) append(led, argv[5], argv[6], S[k].x + i % S[k].across, S[k].y + i / S[k].across, S[k].z, argv[7], atol(argv[8])); }
    else die("unknown verb", v);
    return 0;
}
