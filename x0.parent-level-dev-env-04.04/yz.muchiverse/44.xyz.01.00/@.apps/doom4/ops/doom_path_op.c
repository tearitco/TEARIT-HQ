/* doom_path_op — name the existing move pages from one cell to another.
 * Does not walk, does not write a ledger, does not open a door.
 *   doom_path_op <map.txt> <rules.pdl> <play_state.txt> <goal_x> <goal_y>
 * North decreases y, east increases x, south increases y, west decreases x
 * (the same DY as doom_hangar_op). A glyph in RULE solid is a wall.
 * A living monster cell (mon.<id>.state not dead) is blocked.
 * stdout: STEPS | N move_n | E move_e
 * exit 0 found (PATH empty if already there), 2 usage or unreadable, 3 no path.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MH 256
#define MW 256
#define MAXM 64

static char map[MH][MW];
static int map_w[MH], map_h;
static char solid[32] = "W";
static int blocked[MH][MW];
static int seen[MH][MW];
static int px0[MH * MW], py0[MH * MW];
static unsigned char step[MH][MW];

static int parse_int(const char *s, int *out) {
    char *e;
    long v;
    if (!s || !*s) return 0;
    v = strtol(s, &e, 10);
    if (e == s || *e) return 0;
    *out = (int)v;
    return 1;
}

static void load_map(const char *path) {
    FILE *f = fopen(path, "r");
    char line[MW + 4];
    if (!f) return;
    while (map_h < MH && fgets(line, sizeof line, f)) {
        int n;
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0] || line[0] == '#') continue;
        n = (int)strlen(line);
        if (n >= MW) n = MW - 1;
        memcpy(map[map_h], line, (size_t)n);
        map[map_h][n] = 0;
        map_w[map_h] = n;
        map_h++;
    }
    fclose(f);
}

static void load_solid(const char *path) {
    FILE *f = fopen(path, "r");
    char line[256];
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        char *p = line, *bars[4];
        int n = 0;
        line[strcspn(line, "\r\n")] = 0;
        while (*p && n < 4) {
            while (*p == ' ' || *p == '\t') p++;
            bars[n++] = p;
            p = strchr(p, '|');
            if (!p) break;
            *p = 0;
            p++;
        }
        if (n >= 3) {
            char *a = bars[0], *b = bars[1], *c = bars[2];
            char *ae, *be, *ce;
            while (*a == ' ') a++;
            ae = a + strlen(a);
            while (ae > a && (ae[-1] == ' ' || ae[-1] == '\t')) *--ae = 0;
            while (*b == ' ') b++;
            be = b + strlen(b);
            while (be > b && (be[-1] == ' ' || be[-1] == '\t')) *--be = 0;
            while (*c == ' ') c++;
            ce = c + strlen(c);
            while (ce > c && (ce[-1] == ' ' || ce[-1] == '\t')) *--ce = 0;
            if (!strcmp(a, "RULE") && !strcmp(b, "solid") && c[0] && strlen(c) < sizeof solid)
                snprintf(solid, sizeof solid, "%s", c);
        }
    }
    fclose(f);
}

static int wall(int x, int y) {
    if (y < 0 || y >= map_h || x < 0 || x >= map_w[y]) return 1;
    return strchr(solid, map[y][x]) != NULL;
}

static void load_blocks(const char *path, int *px, int *py, int *have) {
    FILE *f = fopen(path, "r");
    char line[256];
    int mx[MAXM], my[MAXM], alive[MAXM];
    char id[MAXM][32];
    int n = 0, i;
    *have = 0;
    if (!f) return;
    for (i = 0; i < MAXM; i++) { mx[i] = -1; my[i] = -1; alive[i] = 1; id[i][0] = 0; }
    while (fgets(line, sizeof line, f)) {
        char *dot, *dot2, *val;
        line[strcspn(line, "\r\n")] = 0;
        val = strchr(line, '=');
        if (!val) continue;
        *val++ = 0;
        if (!strcmp(line, "pos_x")) { parse_int(val, px); *have |= 1; continue; }
        if (!strcmp(line, "pos_y")) { parse_int(val, py); *have |= 2; continue; }
        if (strncmp(line, "mon.", 4) != 0) continue;
        dot = strchr(line + 4, '.');
        if (!dot) continue;
        *dot = 0;
        dot2 = dot + 1;
        for (i = 0; i < n; i++) if (!strcmp(id[i], line + 4)) break;
        if (i == n && n < MAXM) {
            int k = 0;
            while (line[4 + k] && k < 31) { id[n][k] = line[4 + k]; k++; }
            id[n][k] = 0;
            n++;
        }
        if (!strcmp(dot2, "x")) parse_int(val, &mx[i]);
        else if (!strcmp(dot2, "y")) parse_int(val, &my[i]);
        else if (!strcmp(dot2, "state") && !strcmp(val, "dead")) alive[i] = 0;
    }
    fclose(f);
    for (i = 0; i < n; i++) {
        if (!alive[i] || mx[i] < 0 || my[i] < 0) continue;
        if (my[i] < MH && mx[i] < MW) blocked[my[i]][mx[i]] = 1;
    }
}

int main(int argc, char **argv) {
    static const int dx[4] = { 0, 1, 0, -1 };
    static const int dy[4] = { -1, 0, 1, 0 };
    static const char *name[4] = { "N", "E", "S", "W" };
    static const char *page[4] = { "move_n", "move_e", "move_s", "move_w" };
    int px = 0, py = 0, gx, gy, have = 0;
    int qh = 0, qt = 0;
    int dirs[512], nd = 0, i;
    if (argc != 6) {
        fprintf(stderr, "usage: doom_path_op <map.txt> <rules.pdl> <play_state.txt> <goal_x> <goal_y>\n");
        return 2;
    }
    if (!parse_int(argv[4], &gx) || !parse_int(argv[5], &gy)) return 2;
    load_map(argv[1]);
    if (!map_h) return 2;
    load_solid(argv[2]);
    load_blocks(argv[3], &px, &py, &have);
    if (have != 3) return 2;
    if (px == gx && py == gy) {
        printf("STEPS\n");
        return 0;
    }
    if (wall(gx, gy) || (gy >= 0 && gy < MH && gx >= 0 && gx < MW && blocked[gy][gx])) return 3;
    seen[py][px] = 1;
    px0[qt] = px;
    py0[qt] = py;
    step[py][px] = 255;
    qt++;
    while (qh < qt) {
        int x = px0[qh], y = py0[qh], d;
        qh++;
        for (d = 0; d < 4; d++) {
            int nx = x + dx[d], ny = y + dy[d];
            if (ny < 0 || ny >= MH || nx < 0 || nx >= MW) continue;
            if (seen[ny][nx] || wall(nx, ny) || blocked[ny][nx]) continue;
            seen[ny][nx] = 1;
            step[ny][nx] = (unsigned char)d;
            px0[qt] = nx;
            py0[qt] = ny;
            qt++;
            if (nx == gx && ny == gy) goto found;
        }
    }
    return 3;
found:
    {
        int x = gx, y = gy;
        while (!(x == px && y == py)) {
            int d = step[y][x];
            if (nd >= 512) return 3;
            dirs[nd++] = d;
            x -= dx[d];
            y -= dy[d];
        }
    }
    printf("STEPS");
    for (i = nd - 1; i >= 0; i--) printf(" | %s %s", name[dirs[i]], page[dirs[i]]);
    printf("\n");
    return 0;
}
