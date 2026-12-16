/* doom_play_op — E1M1 ledger, one cardinal shot, one monster tick.
 * Not doom_event.sh. Numbers are fixed in this file for the first case:
 * pistol damage 10, range 8, monster hp 30, player hp 100, ammo 50.
 * Yaw is cardinal only: 0 east (+x), 90 south (+y), 180 west, 270 north.
 * A W cell stops the ray. Ammo 0 appends nothing.
 *
 *   doom_play_op selftest <dir>
 * Exit 0 when every VERDICT line passed. Exit 4 when a ledger line is refused.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAXM 32
#define MAPN 64

typedef struct { char id[16]; int x, y, hp, alive; } Mob;

static int ammo, hp;
static Mob mobs[MAXM];
static int nmob;

static void die_usage(void) {
    fprintf(stderr, "usage: doom_play_op selftest <dir>\n");
    exit(2);
}

static int fold_line(char *s) {
    char kind[16], a[16], b[16], c[16], d[16], e[16], f[16];
    int n;
    if (s[0] == 0 || s[0] == '#') return 0;
    n = sscanf(s, "%15s | %15s | %15s | %15s | %15s | %15s | %15s",
               kind, a, b, c, d, e, f);
    if (n < 3) return 4;
    if (!strcmp(kind, "OPEN") && !strcmp(a, "hp")) { hp = atoi(b); return 0; }
    if (!strcmp(kind, "OPEN") && !strcmp(a, "ammo")) { ammo = atoi(b); return 0; }
    if (!strcmp(kind, "SPAWN") && n >= 6) {
        if (nmob >= MAXM) return 4;
        snprintf(mobs[nmob].id, sizeof mobs[nmob].id, "%s", a);
        mobs[nmob].x = atoi(b);
        mobs[nmob].y = atoi(c);
        mobs[nmob].hp = atoi(e);
        mobs[nmob].alive = 1;
        nmob++;
        return 0;
    }
    if (!strcmp(kind, "SHOT")) { if (ammo > 0) ammo--; return 0; }
    if (!strcmp(kind, "DAMAGE") && n >= 4) {
        for (int i = 0; i < nmob; i++)
            if (!strcmp(mobs[i].id, a)) mobs[i].hp = atoi(c);
        if (!strcmp(a, "player")) hp = atoi(c);
        return 0;
    }
    return 4;
}

static int load_ledger(const char *path) {
    FILE *f = fopen(path, "r");
    char line[256];
    if (!f) return 9;
    hp = 0; ammo = 0; nmob = 0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        int rc = fold_line(line);
        if (rc) { fclose(f); return rc; }
    }
    fclose(f);
    return 0;
}

static int project(const char *ledger, const char *out) {
    int rc = load_ledger(ledger);
    FILE *f;
    if (rc) return rc;
    f = fopen(out, "w");
    if (!f) return 9;
    fprintf(f, "hp=%d\nammo=%d\nkeys=0\nbattle=0\narmor=0\n", hp, ammo);
    fclose(f);
    return 0;
}

static int cell_wall(char map[MAPN][MAPN], int w, int h, int x, int y) {
    if (x < 0 || y < 0 || x >= w || y >= h) return 1;
    return map[y][x] == 'W';
}

static Mob *mob_at(int x, int y) {
    for (int i = 0; i < nmob; i++)
        if (mobs[i].alive && mobs[i].hp > 0 && mobs[i].x == x && mobs[i].y == y)
            return &mobs[i];
    return NULL;
}

/* Append one cardinal shot. yaw 0/90/180/270. Returns 0, or 4 if ammo is 0
 * (ledger unchanged), or 3 if yaw is not cardinal. */
static int shoot(const char *ledger, char map[MAPN][MAPN], int mw, int mh,
                 int x, int y, int yaw, int dmg, int range) {
    int dx = 0, dy = 0, step, rc;
    FILE *f;
    const char *hit_kind = "miss";
    char hit_id[16] = "-";
    if (yaw == 0) dx = 1;
    else if (yaw == 90) dy = 1;
    else if (yaw == 180) dx = -1;
    else if (yaw == 270) dy = -1;
    else return 3;
    rc = load_ledger(ledger);
    if (rc) return rc;
    if (ammo <= 0) return 4;
    for (step = 1; step <= range; step++) {
        int cx = x + dx * step, cy = y + dy * step;
        Mob *m;
        if (cell_wall(map, mw, mh, cx, cy)) { hit_kind = "wall"; break; }
        m = mob_at(cx, cy);
        if (m) {
            int before = m->hp;
            int after = before - dmg;
            if (after < 0) after = 0;
            hit_kind = "hit";
            snprintf(hit_id, sizeof hit_id, "%s", m->id);
            f = fopen(ledger, "a");
            if (!f) return 9;
            fprintf(f, "SHOT | player | %d | %d | %d | pistol | %d | %s | %s | %d\n",
                    x, y, yaw, ammo - 1, hit_kind, hit_id, dmg);
            fprintf(f, "DAMAGE | %s | %d | %d | player | 1\n", hit_id, before, after);
            fclose(f);
            return 0;
        }
    }
    f = fopen(ledger, "a");
    if (!f) return 9;
    fprintf(f, "SHOT | player | %d | %d | %d | pistol | %d | %s | %s | 0\n",
            x, y, yaw, ammo - 1, hit_kind, hit_id);
    fclose(f);
    return 0;
}

static int load_map(const char *path, char map[MAPN][MAPN], int *w, int *h) {
    FILE *f = fopen(path, "r");
    char line[MAPN + 2];
    int rows = 0, cols = 0;
    if (!f) return 9;
    memset(map, '.', sizeof(char) * MAPN * MAPN);
    while (rows < MAPN && fgets(line, sizeof line, f)) {
        int n = (int)strcspn(line, "\r\n");
        if (n > cols) cols = n;
        for (int i = 0; i < n && i < MAPN; i++) map[rows][i] = line[i];
        rows++;
    }
    fclose(f);
    *w = cols; *h = rows;
    return 0;
}

/* One monster tick. range 0 appends nothing. A monster with a clear
 * cardinal line to the player, within range, appends SHOT and DAMAGE. */
static int ai(const char *ledger, char map[MAPN][MAPN], int mw, int mh,
              int px, int py, int range, int dmg) {
    int rc = load_ledger(ledger);
    FILE *f;
    if (rc) return rc;
    if (range <= 0) return 0;
    for (int i = 0; i < nmob; i++) {
        int dx, dy, steps, clear = 1, sx, sy;
        if (!mobs[i].alive || mobs[i].hp <= 0) continue;
        dx = px - mobs[i].x;
        dy = py - mobs[i].y;
        if (dx != 0 && dy != 0) continue;
        steps = abs(dx) + abs(dy);
        if (steps == 0 || steps > range) continue;
        sx = dx == 0 ? 0 : (dx > 0 ? 1 : -1);
        sy = dy == 0 ? 0 : (dy > 0 ? 1 : -1);
        for (int s = 1; s < steps; s++) {
            if (cell_wall(map, mw, mh, mobs[i].x + sx * s, mobs[i].y + sy * s)) clear = 0;
        }
        if (!clear) continue;
        f = fopen(ledger, "a");
        if (!f) return 9;
        fprintf(f, "SHOT | %s | %d | %d | 180 | pistol | 0 | hit | player | %d\n",
                mobs[i].id, mobs[i].x, mobs[i].y, dmg);
        fprintf(f, "DAMAGE | player | %d | %d | %s | 1\n", hp, hp - dmg, mobs[i].id);
        fclose(f);
        return 0;
    }
    return 0;
}

static int file_has(const char *path, const char *needle) {
    FILE *f = fopen(path, "r");
    char buf[4096];
    size_t n;
    if (!f) return 0;
    n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    return strstr(buf, needle) != NULL;
}

static int selftest(const char *dir) {
    char ledger[512], out1[512], out2[512], map_path[512], bad[512];
    char map[MAPN][MAPN];
    int mw, mh, rc;
    FILE *f;
    snprintf(ledger, sizeof ledger, "%s/ledger.txt", dir);
    snprintf(out1, sizeof out1, "%s/state.txt", dir);
    snprintf(out2, sizeof out2, "%s/state2.txt", dir);
    snprintf(map_path, sizeof map_path, "%s/map.txt", dir);
    snprintf(bad, sizeof bad, "%s/bad.txt", dir);
    f = fopen(ledger, "w");
    if (!f) return 9;
    fputs("OPEN | hp | 100\nOPEN | ammo | 50\nSPAWN | m1 | 4 | 1 | imp | 30\nSPAWN | m2 | 8 | 1 | imp | 30\n", f);
    fclose(f);
    f = fopen(map_path, "w");
    if (!f) return 9;
    fputs("-----------\n-P--M-W-M--\n-----------\n", f);
    fclose(f);
    rc = project(ledger, out1);
    if (rc) return rc;
    rc = project(ledger, out2);
    if (rc) return rc;
    if (!file_has(out1, "hp=100\nammo=50\nkeys=0\nbattle=0\narmor=0\n")) return 5;
    if (!file_has(out2, "hp=100\nammo=50\n")) return 5;
    printf("VERDICT project-match\n");
    rc = load_map(map_path, map, &mw, &mh);
    if (rc) return rc;
    rc = shoot(ledger, map, mw, mh, 1, 1, 0, 10, 8);
    if (rc) return rc;
    if (!file_has(ledger, "SHOT | player | 1 | 1 | 0 | pistol | 49 | hit | m1 | 10")) return 5;
    if (!file_has(ledger, "DAMAGE | m1 | 30 | 20 | player | 1")) return 5;
    if (file_has(ledger, "hit | m2")) return 5;
    printf("VERDICT shoot-hit\n");
    /* second shot from x=5 still east: wall at x=6 stops before m2 at x=8 */
    rc = shoot(ledger, map, mw, mh, 5, 1, 0, 10, 8);
    if (rc) return rc;
    if (!file_has(ledger, "SHOT | player | 5 | 1 | 0 | pistol | 48 | wall | - | 0")) return 5;
    printf("VERDICT shoot-wall\n");
    f = fopen(ledger, "a");
    if (!f) return 9;
    /* drain is not how ammo is stored; rewrite a dry ledger */
    fclose(f);
    snprintf(bad, sizeof bad, "%s/dry.txt", dir);
    f = fopen(bad, "w");
    if (!f) return 9;
    fputs("OPEN | hp | 100\nOPEN | ammo | 0\nSPAWN | m1 | 4 | 1 | imp | 30\n", f);
    fclose(f);
    rc = shoot(bad, map, mw, mh, 1, 1, 0, 10, 8);
    if (rc != 4) return 5;
    if (file_has(bad, "SHOT")) return 5;
    printf("VERDICT shoot-dry\n");
    {
        long sz1, sz2;
        FILE *g = fopen(bad, "rb");
        if (!g) return 9;
        fseek(g, 0, SEEK_END); sz1 = ftell(g); fclose(g);
        rc = ai(bad, map, mw, mh, 1, 1, 0, 10);
        if (rc) return rc;
        g = fopen(bad, "rb");
        fseek(g, 0, SEEK_END); sz2 = ftell(g); fclose(g);
        if (sz1 != sz2) return 5;
        printf("VERDICT ai-quiet\n");
    }
    rc = ai(ledger, map, mw, mh, 1, 1, 8, 10);
    if (rc) return rc;
    if (!file_has(ledger, "DAMAGE | player | 100 | 90 | m1 | 1")) return 5;
    printf("VERDICT ai-hit\n");
    f = fopen(bad, "w");
    if (!f) return 9;
    fputs("NOPE | x\n", f);
    fclose(f);
    rc = load_ledger(bad);
    if (rc != 4) return 5;
    printf("VERDICT bad-ledger\n");
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "selftest")) return selftest(argv[2]);
    die_usage();
    return 2;
}
