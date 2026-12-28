/* emojio_world_op - the live world of the Emojio city: one ledger, replayed on every call (2026-12-28, plan 16.game/EMOJIO-LIVE-CITY-PLAN-..., D299, harness case emojio_world).
 *   emojio_world_op <book_dir> <page> <game_dir> init            start a world: INIT and one SPAWN row per person (rules.pdl PEOPLE rows); refuses when a ledger exists (exit 3)
 *   emojio_world_op <book_dir> <page> <game_dir> tick            ONE world tick: every person (up to RULE cap_per_tick) does one thing: leave a building when its stay is over, choose the next building of its job plan (GOTO), enter when standing on the door (ENTER), else walk one step along emo_path_op's route (STEP); prints TICK n moved m entered e left l
 *   emojio_world_op <book_dir> <page> <game_dir> desk <out>      write the sprite rows (x y r g b sheet idx dir pat) of everyone outside to <out> (the page's events.txt, a PROJECTION, rebuilt byte for byte from the ledger)
  *   emojio_world_op <book_dir> <page> <game_dir> step <out>      tick + desk + state in ONE process (the driver uses this: one replay a second)
 *   emojio_world_op <book_dir> <page> <game_dir> state           WORLD | tick | people | inside | buildings, then E | id | job | x | y | inside | target building
 * LEDGER <game_dir>/ledger.txt, append only, rows ` | ` separated: INIT | seed | w | h   TICK | n   SPAWN | id | job | x | y   GOTO | id | building   STEP | id | x | y | dir   ENTER | id | building   LEAVE | id. Position, mode and plan position are DERIVED by replay, nothing else is state. The ledger stops growing at RULE ledger_cap_bytes (tick prints CAP, exit 4: the city sleeps).
  * Route search: emo_path_op.c text-included (-DEMO_PATH_LIB). Data: <book_dir>/kinds.pdl jobs.pdl rules.pdl and <page>/layout.txt (R road, D door, lowercase letter = building). A person walks on . R D only; a building's door is the D cell next to it.
 * Stand-in marked: the plan is a fixed per-job list of building kinds (emo_plan_op replaces it in wave 1); people do not block each other yet.
 * Exit 0 ok, 2 usage or bad data, 3 ledger exists / missing, 4 ledger cap, 6 cannot write. Build (from the app folder): gcc -std=gnu11 -Wall -Wextra -Werror -Wno-misleading-indentation -Wno-unused-function -O2 -o ops/+x/emojio_world_op.+x ops/emojio_world_op.c */
#define _GNU_SOURCE
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#define EMO_PATH_LIB   /* the route search is emo_path_op.c as a function: one authority for the rule, no fork per person per tick */
#include "emo_path_op.c"
#define PB 1200
#define MG 128
#define MB 1024
#define MP 256
#define MJ 32
#define MK 16
static char book[PB], page[96], gdir[PB], lay[PB + 160], ledp[PB + 16];
static char G[MG][MG + 2]; static int gw, gh;
typedef struct { int x, y, dx, dy; char kind; } Bld; static Bld B[MB]; static int nb;
static char kl[MK], kn[MK][40]; static int nk;
typedef struct { char name[24], sheet[24], plan[8][24]; int idx, r, g, b, np; } Job; static Job J[MJ]; static int nj;
typedef struct { int job, x, y, dir, steps, inside, since, target, planpos, alive; } Ent; static Ent E[MP]; static int ne;
static long seed = 7, stay = 3, capt = 64, capb = 4194304, rot = 262144, tick_n, people_n[MJ];
static uint64_t mix(uint64_t x) { x += 0x9e3779b97f4a7c15ULL; x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL; x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL; return x ^ (x >> 31); }
static int split(char *ln, char **f, int max) { int n = 0; char *p = ln; while (n < max) { f[n++] = p; char *q = strchr(p, '|'); if (!q) break; *q = 0; p = q + 1; } for (int i = 0; i < n; i++) { while (*f[i] == ' ' || *f[i] == '\t') f[i]++; char *e = f[i] + strlen(f[i]); while (e > f[i] && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r' || e[-1] == '\t')) *--e = 0; } return n; }
static int kind_by_name(const char *n) { for (int i = 0; i < nk; i++) if (!strcmp(kn[i], n)) return i; return -1; }
static int load_data(void) {
    char p[PB + 40], ln[512], *f[12]; FILE *fp;
    snprintf(p, sizeof p, "%s/kinds.pdl", book); if (!(fp = fopen(p, "r"))) return 0;
    while (fgets(ln, sizeof ln, fp)) if (!strncmp(ln, "KIND |", 6) && split(ln, f, 12) >= 4 && nk < MK) { kl[nk] = f[1][0]; snprintf(kn[nk], 40, "%s", f[2]); nk++; } fclose(fp);
    snprintf(p, sizeof p, "%s/jobs.pdl", book); if (!(fp = fopen(p, "r"))) return 0;
    while (fgets(ln, sizeof ln, fp)) if (!strncmp(ln, "JOB |", 5) && nj < MJ) { int n = split(ln, f, 12); if (n < 8) { fclose(fp); return 0; } Job *j = &J[nj++]; snprintf(j->name, 24, "%s", f[1]); snprintf(j->sheet, 24, "%s", f[2]); j->idx = atoi(f[3]); j->r = atoi(f[4]); j->g = atoi(f[5]); j->b = atoi(f[6]); j->np = 0;
        char *s = f[7], *c; while (s && *s && j->np < 8) { c = strchr(s, ','); if (c) *c = 0; if (kind_by_name(s) < 0) { fclose(fp); return 0; } snprintf(j->plan[j->np++], 24, "%s", s); s = c ? c + 1 : NULL; } if (j->np == 0) { fclose(fp); return 0; } } fclose(fp);
    snprintf(p, sizeof p, "%s/rules.pdl", book); if (!(fp = fopen(p, "r"))) return 0;
    while (fgets(ln, sizeof ln, fp)) { int n = split(ln, f, 6); if (n >= 3 && !strcmp(f[0], "RULE")) { long v = atol(f[2]); if (!strcmp(f[1], "seed")) seed = v; else if (!strcmp(f[1], "stay_ticks")) stay = v; else if (!strcmp(f[1], "cap_per_tick")) capt = v; else if (!strcmp(f[1], "ledger_cap_bytes")) capb = v; else if (!strcmp(f[1], "rotate_bytes")) rot = v; }
        else if (n >= 3 && !strcmp(f[0], "PEOPLE")) for (int i = 0; i < nj; i++) if (!strcmp(J[i].name, f[1])) people_n[i] = atol(f[2]); } fclose(fp);
    snprintf(lay, sizeof lay, "%s/emojio-pchq/pieces/system/maps/emojio/%s/layout.txt", book, page); if (!(fp = fopen(lay, "r"))) return 0;
    gh = 0; while (gh < MG && fgets(ln, sizeof ln, fp)) { size_t l = strlen(ln); while (l && (ln[l - 1] == '\n' || ln[l - 1] == '\r')) ln[--l] = 0; if (!l || l > MG) { fclose(fp); return 0; } if (gh && (int)l != gw) { fclose(fp); return 0; } gw = (int)l; memcpy(G[gh], ln, l + 1); memcpy(g[gh], ln, l); gh++; } fclose(fp); if (!gh) return 0;
    for (int y = 0; y < gh; y++) for (int x = 0; x < gw; x++) if (islower((unsigned char)G[y][x]) && nb < MB) { Bld *b = &B[nb]; b->x = x; b->y = y; b->kind = G[y][x]; b->dx = -1;
        const int d4[4][2] = { { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } }; for (int k = 0; k < 4; k++) { int nx = x + d4[k][0], ny = y + d4[k][1]; if (nx >= 0 && ny >= 0 && nx < gw && ny < gh && G[ny][nx] == 'D') { b->dx = nx; b->dy = ny; break; } } if (b->dx >= 0) nb++; }
    return nb > 0 && nk > 0 && nj > 0;
}
static void replay(long *bytes) {
    ne = 0; tick_n = 0; FILE *f = fopen(ledp, "r"); if (!f) return; char ln[256], *fl[12]; fseek(f, 0, SEEK_END); if (bytes) *bytes = ftell(f); rewind(f);
    while (fgets(ln, sizeof ln, f)) { int n = split(ln, fl, 12); if (n < 2) continue; int id = n > 1 ? atoi(fl[1]) : 0;
        if (!strcmp(fl[0], "INIT") && n >= 2) seed = atol(fl[1]);
        else if (!strcmp(fl[0], "TICK")) tick_n = atol(fl[1]);
        else if (!strcmp(fl[0], "SPAWN") && n >= 5 && id >= 0 && id < MP) { int j = -1; for (int i = 0; i < nj; i++) if (!strcmp(J[i].name, fl[2])) j = i; if (j < 0) continue; Ent *e = &E[id]; memset(e, 0, sizeof *e); e->job = j; e->x = atoi(fl[3]); e->y = atoi(fl[4]); e->dir = 2; e->target = -1; e->alive = 1; if (id >= ne) ne = id + 1; }
        else if (id >= 0 && id < MP && E[id].alive) { Ent *e = &E[id];
            if (!strcmp(fl[0], "GOTO") && n >= 3) e->target = atoi(fl[2]);
            else if (!strcmp(fl[0], "STEP") && n >= 5) { e->x = atoi(fl[2]); e->y = atoi(fl[3]); e->dir = atoi(fl[4]); e->steps++; }
            else if (!strcmp(fl[0], "SYNC") && n >= 10) { e->x = atoi(fl[2]); e->y = atoi(fl[3]); e->dir = atoi(fl[4]); e->steps = atoi(fl[5]); e->inside = atoi(fl[6]); e->since = atoi(fl[7]); e->target = atoi(fl[8]); e->planpos = atoi(fl[9]); }
            else if (!strcmp(fl[0], "ENTER")) { e->inside = 1; e->since = (int)tick_n; }
            else if (!strcmp(fl[0], "LEAVE")) { e->inside = 0; e->target = -1; e->planpos++; } } }
    fclose(f);
}
static int choose(int id, const Ent *e) {   /* the building for plan position e->planpos: the job's kind list, a hash of (seed, person, position) among the buildings of that kind */
    const Job *j = &J[e->job]; for (int t = 0; t < j->np; t++) { int k = kind_by_name(j->plan[(e->planpos + t) % j->np]); int cnt = 0; for (int i = 0; i < nb; i++) if (B[i].kind == kl[k]) cnt++; if (!cnt) continue;
        int pick = (int)(mix((uint64_t)seed * 7919ULL + (uint64_t)id * 104729ULL + (uint64_t)(e->planpos + t)) % (uint64_t)cnt); for (int i = 0; i < nb; i++) if (B[i].kind == kl[k] && pick-- == 0) return i; }
    return -1;
}
static int route_step(int x, int y, int tx, int ty, int *nx, int *ny) {   /* the second cell of the route (emo_path_route, text-included: no process per person per tick); 0 when there is none */
    static int rx[MAXD * MAXD], ry[MAXD * MAXD]; int n = emo_path_route(gw, gh, x, y, tx, ty, rx, ry); if (n < 2) return 0; *nx = rx[1]; *ny = ry[1]; return 1;
}
static int print_state(void) { int in = 0; for (int i = 0; i < ne; i++) if (E[i].alive && E[i].inside) in++; printf("WORLD | %ld | %d | %d | %d\n", tick_n, ne, in, nb); for (int i = 0; i < ne; i++) if (E[i].alive) printf("E | %d | %s | %d | %d | %d | %d\n", i, J[E[i].job].name, E[i].x, E[i].y, E[i].inside, E[i].target); return 0; }
static int write_desk(const char *path) {
    char tmp[PB + 8]; snprintf(tmp, sizeof tmp, "%s.tmp", path); FILE *f = fopen(tmp, "w"); if (!f) return 6; static const int pat[4] = { 0, 1, 2, 1 };
    for (int i = 0; i < ne; i++) if (E[i].alive && !E[i].inside) { const Job *j = &J[E[i].job]; fprintf(f, "%d %d %d %d %d %s %d %d %d\n", E[i].x, E[i].y, j->r, j->g, j->b, j->sheet, j->idx, E[i].dir, pat[E[i].steps % 4]); }
    if (fclose(f) || rename(tmp, path)) return 6; return 0;
}
/* ROTATION (2026-12-28, after the CPU guard incident of 12:35: every call replays the whole ledger, so the cost grew with the age of the city; the ledger also hit its byte cap after about 1.7 hours). When the ledger passes RULE rotate_bytes the world is written as a SNAPSHOT: INIT, TICK, and for every person a SPAWN row and a SYNC row holding the full replayed state (position, facing, steps, inside, since, target, plan position). The old ledger is kept once as ledger.txt.old (a hard link), the new one replaces it atomically. Replaying the snapshot gives exactly the state of the old ledger (case emojio_world, section rotation). */
static int rotate_ledger(void) {
    char np[PB + 24], op[PB + 24]; snprintf(np, sizeof np, "%s.new", ledp); snprintf(op, sizeof op, "%s.old", ledp); FILE *f = fopen(np, "w"); if (!f) return 6;
    fprintf(f, "INIT | %ld | %d | %d\nTICK | %ld\n", seed, gw, gh, tick_n);
    for (int i = 0; i < ne; i++) if (E[i].alive) { const Ent *e = &E[i]; fprintf(f, "SPAWN | %d | %s | %d | %d\nSYNC | %d | %d | %d | %d | %d | %d | %d | %d | %d\n", i, J[e->job].name, e->x, e->y, i, e->x, e->y, e->dir, e->steps, e->inside, e->since, e->target, e->planpos); }
    if (fclose(f)) return 6; unlink(op); if (link(ledp, op) != 0) { /* a filesystem without hard links: no old copy, the snapshot still replaces */ } return rename(np, ledp) == 0 ? 0 : 6;
}
/* ONE WORLD TICK on the replayed state in E (the caller has replayed; bytes = the ledger size then). Appends the rows, keeps E equal to what a replay of them gives (including facing and step count), rotates when the ledger is past rotate_bytes. Prints the TICK line. Returns 0, 4 (byte cap) or 6. */
static int do_tick(long bytes) {
    if (bytes >= capb) { puts("CAP"); return 4; }
    char out[MP * 120 + 64]; size_t o = 0; int moved = 0, entered = 0, left = 0; long n = tick_n + 1; o += (size_t)snprintf(out + o, sizeof out - o, "TICK | %ld\n", n);
    for (int id = 0; id < ne && id < capt; id++) { Ent *e = &E[id]; if (!e->alive) continue;
        if (e->inside) { if (n - e->since < stay) continue; e->inside = 0; e->target = -1; e->planpos++; left++; o += (size_t)snprintf(out + o, sizeof out - o, "LEAVE | %d\n", id); }
        if (e->target < 0) { int t = choose(id, e); if (t < 0) continue; e->target = t; o += (size_t)snprintf(out + o, sizeof out - o, "GOTO | %d | %d\n", id, t); }
        if (e->x == B[e->target].dx && e->y == B[e->target].dy) { e->inside = 1; e->since = (int)n; entered++; o += (size_t)snprintf(out + o, sizeof out - o, "ENTER | %d | %d\n", id, e->target); continue; }
        int nx, ny; if (route_step(e->x, e->y, B[e->target].dx, B[e->target].dy, &nx, &ny)) { int dir = nx > e->x ? 6 : nx < e->x ? 4 : ny > e->y ? 2 : 8; e->x = nx; e->y = ny; e->dir = dir; e->steps++; moved++; o += (size_t)snprintf(out + o, sizeof out - o, "STEP | %d | %d | %d | %d\n", id, nx, ny, dir); }
        else { e->planpos++; e->target = -1; } }
    FILE *f = fopen(ledp, "a"); if (!f) return 6; flock(fileno(f), LOCK_EX); fputs(out, f); if (fclose(f)) return 6; tick_n = n;
    printf("TICK %ld moved %d entered %d left %d\n", n, moved, entered, left);
    if (rot > 0 && bytes + (long)o >= rot) return rotate_ledger();
    return 0;
}
int main(int argc, char **argv) {
    if (argc < 5) { fputs("usage: emojio_world_op <book_dir> <page> <game_dir> init|tick|desk <out>|state\n", stderr); return 2; }
    snprintf(book, sizeof book, "%s", argv[1]); snprintf(page, sizeof page, "%s", argv[2]); snprintf(gdir, sizeof gdir, "%s", argv[3]); const char *verb = argv[4];
    for (const char *c = page; *c; c++) if (!isalnum((unsigned char)*c) && *c != '_' && *c != '-') { fputs("emojio_world_op: a page id is letters, digits, _ and - only\n", stderr); return 2; }
    if (!load_data()) { fputs("emojio_world_op: bad or missing data (kinds.pdl, jobs.pdl, rules.pdl, layout.txt)\n", stderr); return 2; }
    snprintf(ledp, sizeof ledp, "%s/ledger.txt", gdir); long bytes = 0;
    if (!strcmp(verb, "init")) {
        if (access(ledp, F_OK) == 0) { fputs("emojio_world_op: a ledger exists, refusing to start over\n", stderr); return 3; }
        mkdir(gdir, 0755); FILE *f = fopen(ledp, "w"); if (!f) return 6; fprintf(f, "INIT | %ld | %d | %d\n", seed, gw, gh); int id = 0;
        for (int j = 0; j < nj; j++) for (long c = 0; c < people_n[j] && id < MP; c++, id++) { int homes[MB], nh = 0; for (int i = 0; i < nb; i++) if (B[i].kind == 'h') homes[nh++] = i; int bi = nh ? homes[mix((uint64_t)seed * 31ULL + (uint64_t)id) % (uint64_t)nh] : (int)(mix((uint64_t)seed + (uint64_t)id) % (uint64_t)nb); fprintf(f, "SPAWN | %d | %s | %d | %d\n", id, J[j].name, B[bi].dx, B[bi].dy); }
        if (fclose(f)) return 6; printf("INIT people=%d buildings=%d\n", id, nb); return 0; }
    if (access(ledp, F_OK) != 0) { fputs("emojio_world_op: no ledger (run init)\n", stderr); return 3; }
    replay(&bytes);
    if (!strcmp(verb, "state")) return print_state();
    if (!strcmp(verb, "desk")) { if (argc < 6) return 2; return write_desk(argv[5]); }
    if (!strcmp(verb, "tick")) return do_tick(bytes);
    if (!strcmp(verb, "step")) { if (argc < 6) return 2; int rc = do_tick(bytes); if (rc) return rc; rc = write_desk(argv[5]); if (rc) return rc; return print_state(); }   /* tick + desk + state in ONE process: one replay a second instead of three */
    fputs("emojio_world_op: unknown verb\n", stderr); return 2;
}
