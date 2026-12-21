/* deposit_gen_op (2026-12-21, roadmap doc 5q step G): oil and ore under continents and shallow sea, and the sea floor depth, as an APPEND-ONLY ledger. The ledger is the only
 * authority (no ghost data): every other file (markers, a drawing) is a projection. The free workers (opencode hy4, kilo on jb) both failed this job (doc 5r), so it was written by hand.
 *
 * Usage:
 *   deposit_gen_op gen <ledger> <map> <body> <seed> <n_oil> <n_ore>   append SEAFLOOR rows for every sea cell, then n_oil oil and n_ore ore DEPOSIT rows (same seed, same bytes)
 *   deposit_gen_op mine <ledger> <deposit_seq> <amount> <actor>        append one MINE row
 *   deposit_gen_op state <ledger> <body>                               DEPOSIT <seq> <kind> <x>,<y> depth=<d> left=<amount minus mined>
 *   deposit_gen_op audit <ledger>                                      OK <n rows> when seq runs 1..n and nothing is mined below zero
 * map: one text row per map row, '.' sea, '#' land; outside the map counts as sea; at most 64 x 64.
 * Rows (one seq counter over the file, the comment line has none):
 *   SEAFLOOR | seq | body | x | y | depth            depth = 2 + steps to the nearest land through sea (4-neighbour, capped at 6): the sea deepens away from the coast
 *   DEPOSIT  | seq | body | x | y | kind | depth | amount | seed
 *   MINE     | seq | deposit_seq | amount | actor
 * Real-process rules: oil collects in sedimentary basins (land whose four neighbours are land) and on the continental shelf (sea next to land); ore lies in the coastal and mountain
 * belts (land that touches sea). Exit: 0 ok, 2 bad usage / too many deposits asked / map too big, 3 the body already has rows, 4 mine refused, 5 audit failed, 6 file missing. */
#define _DEFAULT_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXD 64
#define NF 10
#define FLEN 80

static uint32_t rs;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }      /* xorshift32 */

typedef struct { char f[NF][FLEN]; int n; } Row;

static int parse_row(char *line, Row *r) {      /* ` | ` separated fields, trimmed; 0 for the comment or a blank line */
    r->n = 0; if (line[0] == '#' || line[0] == '\n' || line[0] == 0) return 0;
    for (char *p = line; p && r->n < NF; ) {
        char *e = strchr(p, '|'); if (e) *e = 0;
        while (*p == ' ') p++;
        size_t l = strlen(p); while (l > 0 && (p[l - 1] == ' ' || p[l - 1] == '\n' || p[l - 1] == '\r')) p[--l] = 0;
        snprintf(r->f[r->n++], FLEN, "%s", p);
        p = e ? e + 1 : NULL;
    }
    return r->n > 0;
}

static int body_ok(const char *s) { if (!*s) return 0; for (; *s; s++) if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '_' || *s == '-')) return 0; return 1; }

/* one pass over the ledger: highest seq, rows of <body>, and (when want_audit) the first problem */
typedef struct { long maxseq; int rows; int body_rows; int bad; char why[120]; } Scan;
static int scan_ledger(const char *path, const char *body, Scan *s) {
    FILE *f = fopen(path, "r"); char line[512]; Row r; long expect = 1;
    memset(s, 0, sizeof *s); if (!f) return -1;
    static long amt[100000]; static char isdep[100000];
    while (fgets(line, sizeof line, f)) {
        if (!parse_row(line, &r)) continue;
        long seq = r.n > 1 ? atol(r.f[1]) : -1;
        if (seq != expect && !s->bad) { s->bad = 1; snprintf(s->why, sizeof s->why, "seq %ld where %ld was expected", seq, expect); }
        expect++; s->rows++; if (seq > s->maxseq) s->maxseq = seq;
        if (seq >= 0 && seq < 100000) {
            if (!strcmp(r.f[0], "DEPOSIT") && r.n >= 9) { isdep[seq] = 1; amt[seq] = atol(r.f[7]); }
            if (!strcmp(r.f[0], "MINE") && r.n >= 5) { long d = atol(r.f[2]); if (d > 0 && d < 100000 && isdep[d]) { amt[d] -= atol(r.f[3]); if (amt[d] < 0 && !s->bad) { s->bad = 1; snprintf(s->why, sizeof s->why, "deposit %ld mined below zero", d); } } else if (!s->bad) { s->bad = 1; snprintf(s->why, sizeof s->why, "MINE row %ld names a non-deposit", seq); } }
        }
        if (body && r.n > 2 && (!strcmp(r.f[0], "SEAFLOOR") || !strcmp(r.f[0], "DEPOSIT")) && !strcmp(r.f[2], body)) s->body_rows++;
    }
    fclose(f); return 0;
}

static long left_of(const char *path, long dseq, int *found) {      /* amount minus the MINE rows of one deposit */
    FILE *f = fopen(path, "r"); char line[512]; Row r; long amount = 0, mined = 0; *found = 0;
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) { if (!parse_row(line, &r)) continue;
        if (!strcmp(r.f[0], "DEPOSIT") && r.n >= 9 && atol(r.f[1]) == dseq) { *found = 1; amount = atol(r.f[7]); }
        if (!strcmp(r.f[0], "MINE") && r.n >= 5 && atol(r.f[2]) == dseq) mined += atol(r.f[3]); }
    fclose(f); return amount - mined;
}

static char map[MAXD][MAXD + 2]; static int W, H, dist[MAXD][MAXD];
static int land(int x, int y) { return x >= 0 && y >= 0 && x < W && y < H && map[y][x] == '#'; }

static int cmd_gen(char **a) {
    const char *ledger = a[0], *mapf = a[1], *body = a[2]; char *end; unsigned long seed = strtoul(a[3], &end, 10);
    long n_oil = atol(a[4]), n_ore = atol(a[5]); FILE *f; char line[256];
    if (!body_ok(body) || *end || n_oil < 0 || n_ore < 0) { fprintf(stderr, "deposit_gen_op: bad body, seed or count\n"); return 2; }
    f = fopen(mapf, "r"); if (!f) { fprintf(stderr, "deposit_gen_op: no map\n"); return 6; }
    while (fgets(line, sizeof line, f)) { size_t l = strcspn(line, "\r\n"); line[l] = 0; if (!l) continue;
        if (l > MAXD || H >= MAXD || (W && (int)l != W)) { fclose(f); fprintf(stderr, "deposit_gen_op: map too big or ragged\n"); return 2; }
        W = (int)l; memcpy(map[H++], line, l + 1); }
    fclose(f); if (!W || !H) return 2;
    /* the sea deepens away from land: multi-source BFS through sea cells, 4-neighbour steps */
    int qx[MAXD * MAXD], qy[MAXD * MAXD], qh = 0, qt = 0; static const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) dist[y][x] = land(x, y) ? 0 : -1;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (land(x, y)) { qx[qt] = x; qy[qt++] = y; }
    while (qh < qt) { int x = qx[qh], y = qy[qh++]; for (int k = 0; k < 4; k++) { int nx = x + dx[k], ny = y + dy[k];
        if (nx >= 0 && ny >= 0 && nx < W && ny < H && dist[ny][nx] < 0) { dist[ny][nx] = dist[y][x] + 1; qx[qt] = nx; qy[qt++] = ny; } } }
    static int oc[MAXD * MAXD][3], ec[MAXD * MAXD][3]; int no = 0, ne = 0;      /* candidates: x, y, 1 = shelf / 0 = interior (oil) */
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        int touch = 0; for (int k = 0; k < 4; k++) if (!land(x + dx[k], y + dy[k])) touch = 1;
        if (land(x, y)) { if (!touch) { oc[no][0] = x; oc[no][1] = y; oc[no++][2] = 0; } else { ec[ne][0] = x; ec[ne][1] = y; ec[ne++][2] = 0; } }
        else if (dist[y][x] == 1) { oc[no][0] = x; oc[no][1] = y; oc[no++][2] = 1; } }
    if (n_oil > no || n_ore > ne) { fprintf(stderr, "deposit_gen_op: %ld oil / %ld ore asked, %d / %d candidates\n", n_oil, n_ore, no, ne); return 2; }
    Scan sc; int have = scan_ledger(ledger, body, &sc) == 0; if (have && sc.body_rows > 0) { fprintf(stderr, "deposit_gen_op: body %s already has rows\n", body); return 3; }
    f = fopen(ledger, "a"); if (!f) return 6;
    if (!have) fputs("# deposit ledger (append-only)\n", f);
    long seq = have ? sc.maxseq + 1 : 1;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (!land(x, y)) { int d = dist[y][x] < 0 ? 6 : dist[y][x] > 6 ? 6 : dist[y][x]; fprintf(f, "SEAFLOOR | %ld | %s | %d | %d | %d\n", seq++, body, x, y, 2 + d); }
    rs = seed ? (uint32_t)seed : 2463534242u;
    for (int pass = 0; pass < 2; pass++) { int (*c)[3] = pass ? ec : oc; int len = pass ? ne : no; long n = pass ? n_ore : n_oil;      /* oil first, then ore */
        for (long i = 0; i < n; i++) { int j = (int)i + (int)(rnd() % (uint32_t)(len - (int)i)); int t0 = c[i][0], t1 = c[i][1], t2 = c[i][2]; c[i][0] = c[j][0]; c[i][1] = c[j][1]; c[i][2] = c[j][2]; c[j][0] = t0; c[j][1] = t1; c[j][2] = t2;
            int depth = pass ? 1 + (int)(rnd() % 5) : (c[i][2] ? 1 + (int)(rnd() % 3) : 3 + (int)(rnd() % 4)); int amount = 10 + (int)(rnd() % 90);
            fprintf(f, "DEPOSIT | %ld | %s | %d | %d | %s | %d | %d | %lu\n", seq++, body, c[i][0], c[i][1], pass ? "ore" : "oil", depth, amount, seed); } }
    fclose(f); return 0;
}

static int cmd_mine(char **a) {
    char *e1, *e2; long ds = strtol(a[1], &e1, 10), amount = strtol(a[2], &e2, 10); Scan sc; int found;
    if (*e1 || *e2 || !body_ok(a[3])) return 2;
    if (scan_ledger(a[0], NULL, &sc)) return 6;
    long left = left_of(a[0], ds, &found);
    if (!found || amount < 1 || amount > left) { fprintf(stderr, "deposit_gen_op: mine refused (deposit %ld, left %ld)\n", ds, left); return 4; }
    FILE *f = fopen(a[0], "a"); if (!f) return 6; fprintf(f, "MINE | %ld | %ld | %ld | %s\n", sc.maxseq + 1, ds, amount, a[3]); fclose(f); return 0;
}

static int cmd_state(char **a) {
    FILE *f = fopen(a[0], "r"); char line[512]; Row r; int found; if (!f) return 6;
    while (fgets(line, sizeof line, f)) { if (!parse_row(line, &r) || strcmp(r.f[0], "DEPOSIT") || r.n < 9 || strcmp(r.f[2], a[1])) continue;
        printf("DEPOSIT %s %s %s,%s depth=%s left=%ld\n", r.f[1], r.f[5], r.f[3], r.f[4], r.f[6], left_of(a[0], atol(r.f[1]), &found)); }
    fclose(f); return 0;
}

static int cmd_audit(char **a) {
    Scan sc; if (scan_ledger(a[0], NULL, &sc)) return 6;
    if (sc.bad) { printf("BAD %s\n", sc.why); return 5; }
    printf("OK %d\n", sc.rows); return 0;
}

int main(int argc, char **argv) {
    if (argc >= 2 && !strcmp(argv[1], "gen") && argc == 8) return cmd_gen(argv + 2);
    if (argc >= 2 && !strcmp(argv[1], "mine") && argc == 6) return cmd_mine(argv + 2);
    if (argc >= 2 && !strcmp(argv[1], "state") && argc == 4) return cmd_state(argv + 2);
    if (argc >= 2 && !strcmp(argv[1], "audit") && argc == 3) return cmd_audit(argv + 2);
    fprintf(stderr, "usage: deposit_gen_op gen <ledger> <map> <body> <seed> <n_oil> <n_ore> | mine <ledger> <deposit_seq> <amount> <actor> | state <ledger> <body> | audit <ledger>\n");
    return 2;
}
