/* gym_op.c - the ledger and verbs of the LEVER gym in the 3D world (D229, 2026-12-08). Every fact is an append-only row; the machine, the load, who stands on it and every push are DERIVED by replaying the rows.
 *   gym_op <rules.pdl> <ledger> build <lever|pulley|incline|wheel|wedge|screw> <x> <z> [p1 p2]   (dimensions default to RULE gym_default_<kind>_p1/p2; the lever physics is lever_op, the others machine_op)
 *   gym_op <rules.pdl> <ledger> load <mN>             put a load on the load plate (a stone); at most RULE gym_load_max_mN
 *   gym_op <rules.pdl> <ledger> board <asa|ava>       the actor steps onto the effort plate; the effort is RULE gym_actor_force_mN (a body weight)
 *   gym_op <rules.pdl> <ledger> push                  one push: lever_op solve decides if the effort balances the load (the load rises) or not
 *   gym_op <rules.pdl> <ledger> plate                 the cell of the effort plate, plate=x,z (the actor must stand there to board)
 *   gym_op <rules.pdl> <ledger> state | scene | verify   state = derived facts; scene = the events rows the board draws (machine: and rig:); verify = the hash chain
 * Rows: GYM | n | verb | args | result | h=<hex>, h = FNV-1a 64 over the previous h and this row's text: a hand-edited row breaks the chain and EVERY verb refuses (exit 40).
 * Refusals (like the vox verbs): 12 no machine built, 13 bad argument, 26 an actor is already aboard, 30 not boarded, 31 no load, 40 ledger tampered, 9 a rule is missing.
 * The physics is lever_op (next to this binary): load_force_mN = the heaviest load the effort can balance. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/gym_op.+x ops/gym_op.c */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

typedef unsigned long long u64;
static u64 fnv(u64 h, const char *s) { for (; *s; s++) { h ^= (unsigned char)*s; h *= 1099511628211ULL; } return h; }
static long long rule(const char *file, const char *name, int *ok) {
    FILE *f = fopen(file, "r"); char b[256]; *ok = 0; if (!f) return 0;
    while (fgets(b, sizeof b, f)) { char n[96]; long long v; if (sscanf(b, "RULE | %95[^ ] | %lld", n, &v) == 2 && !strcmp(n, name)) { *ok = 1; fclose(f); return v; } }
    fclose(f); return 0;
}
typedef struct { int built, x, z; char kind[16]; long long de, dl, load; char actor[8]; int boarded, pushes, lifted_last, rows; u64 h; } G;   /* de, dl = p1, p2 of the machine (the lever's arms; see machine_op for the other kinds) */
static int replay(const char *led, G *g) {
    memset(g, 0, sizeof *g); g->h = 1469598103934665603ULL; FILE *f = fopen(led, "r"); if (!f) return 0; char b[512];
    while (fgets(b, sizeof b, f)) {
        char *hp = strstr(b, " | h="); if (!hp) { fclose(f); return 40; }
        *hp = 0; u64 want = strtoull(hp + 5, NULL, 16); u64 h = fnv(g->h, b); if (h != want) { fclose(f); return 40; }
        g->h = h; g->rows++; char v[16] = "", a1[64] = "", a2[64] = "", a3[64] = "", a4[64] = "", a5[64] = ""; int n;
        if (sscanf(b, "GYM | %d | %15s | %63s | %63s | %63s | %63s | %63s", &n, v, a1, a2, a3, a4, a5) < 3) continue;
        if (!strcmp(v, "build")) { g->built = 1; snprintf(g->kind, sizeof g->kind, "%s", a1); g->x = atoi(a2); g->z = atoi(a3); g->de = atoll(a4); g->dl = atoll(a5); g->load = 0; g->boarded = 0; g->actor[0] = 0; g->lifted_last = 0; }
        else if (!strcmp(v, "load")) g->load = atoll(a1);
        else if (!strcmp(v, "board")) { snprintf(g->actor, sizeof g->actor, "%s", a1); g->boarded = 1; }
        else if (!strcmp(v, "push")) { g->pushes++; g->lifted_last = !strcmp(a1, "lifted"); }
    }
    fclose(f); return 0;
}
static int append(const char *led, G *g, const char *text) {
    char row[600]; snprintf(row, sizeof row, "GYM | %d | %s", g->rows + 1, text); u64 h = fnv(g->h, row);
    FILE *f = fopen(led, "a"); if (!f) return 3; fprintf(f, "%s | h=%016llx\n", row, h); fclose(f); return 0;
}
int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: gym_op <rules.pdl> <ledger> build|load|board|push|state|scene|verify ...\n"); return 2; }
    const char *rules = argv[1], *led = argv[2], *verb = argv[3]; G g; int ok, rc = replay(led, &g);
    if (rc) { fprintf(stderr, "ledger tampered: the hash chain does not hold\n"); return 40; }
    if (!strcmp(verb, "verify")) { printf("ok rows=%d\n", g.rows); return 0; }
    if (!strcmp(verb, "build")) {   /* build <kind> <x> <z> [p1 p2]: the dimensions default to RULE gym_default_<kind>_p1/p2 */
        if (argc < 7) return 13; const char *kd = argv[4]; if (strcmp(kd, "lever") && strcmp(kd, "pulley") && strcmp(kd, "incline") && strcmp(kd, "wheel") && strcmp(kd, "wedge") && strcmp(kd, "screw")) return 13;
        char rn[64]; snprintf(rn, sizeof rn, "gym_default_%s_p1", kd); long long p1 = rule(rules, rn, &ok); if (!ok) return 9; snprintf(rn, sizeof rn, "gym_default_%s_p2", kd); long long p2 = rule(rules, rn, &ok); if (!ok) return 9;
        if (argc >= 9) { p1 = atoll(argv[7]); p2 = atoll(argv[8]); }
        if (!strcmp(kd, "lever")) { if (p1 < 500 || p1 > 9000 || p2 < 500 || p2 > 9000) return 13; } else if (!strcmp(kd, "pulley")) { if (p1 < 1 || p1 > 12) return 13; } else if (p1 < 1 || p2 < 1) return 13;
        char t[300]; snprintf(t, sizeof t, "build | %s | %d | %d | %lld | %lld", kd, atoi(argv[5]), atoi(argv[6]), p1, p2);   /* a1=kind a2=x a3=z a4=p1 a5=p2 (a lever row is unchanged) */
        if (append(led, &g, t)) return 3; printf("built %s at %d,%d dimensions %lld/%lld\n", kd, atoi(argv[5]), atoi(argv[6]), p1, p2); return 0;
    }
    if (!g.built) { fprintf(stderr, "no machine built\n"); return 12; }
    if (!strcmp(verb, "load")) {
        long long m = argc > 4 ? atoll(argv[4]) : -1, mx = rule(rules, "gym_load_max_mN", &ok); if (!ok) return 9; if (m < 1 || m > mx) return 13;
        char t[100]; snprintf(t, sizeof t, "load | %lld", m); if (append(led, &g, t)) return 3; printf("load %lld mN on the load plate\n", m); return 0;
    }
    if (!strcmp(verb, "board")) {
        if (argc < 5 || (strcmp(argv[4], "asa") && strcmp(argv[4], "ava"))) return 13; if (g.boarded) { fprintf(stderr, "%s is already aboard\n", g.actor); return 26; }
        char t[100]; snprintf(t, sizeof t, "board | %s", argv[4]); if (append(led, &g, t)) return 3; printf("%s stands on the effort plate\n", argv[4]); return 0;
    }
    if (!strcmp(verb, "push")) {
        if (!g.boarded) { fprintf(stderr, "nobody is on the effort plate\n"); return 30; } if (g.load < 1) { fprintf(stderr, "no load on the load plate\n"); return 31; }
        long long ef = rule(rules, "gym_actor_force_mN", &ok); if (!ok) return 9;
        char self[PATH_MAX], cmd[PATH_MAX + 400], res[400] = ""; if (!realpath(argv[0], self)) return 3; char *sl = strrchr(self, '/'); if (sl) *sl = 0;
        int islever = !strcmp(g.kind, "lever");
        if (islever) snprintf(cmd, sizeof cmd, "'%s/lever_op.+x' '%s' solve %lld %lld %lld 2>&1", self, rules, g.de, g.dl, ef); else snprintf(cmd, sizeof cmd, "'%s/machine_op.+x' '%s' solve %s %lld %lld %lld 2>&1", self, rules, g.kind, g.de, g.dl, ef);
        FILE *p = popen(cmd, "r"); if (!p) return 3; if (!fgets(res, sizeof res, p)) res[0] = 0; pclose(p);
        long long maxload = 0; char *q = strstr(res, "load_force_mN="); if (!q) { fprintf(stderr, "the physics op said: %s\n", res); return 3; } maxload = atoll(q + 14);
        const char *out = g.load <= maxload ? "lifted" : "stuck"; char t[200]; snprintf(t, sizeof t, "push | %s | maxload %lld | load %lld", out, maxload, g.load); if (append(led, &g, t)) return 3;
        printf("%s: the effort balances up to %lld mN, the load is %lld mN\n", out, maxload, g.load); return 0;
    }
    if (!strcmp(verb, "state")) {
        printf("machine=%s x=%d z=%d effort_arm_mm=%lld load_arm_mm=%lld load_mN=%lld aboard=%s pushes=%d last=%s rows=%d\n", g.kind, g.x, g.z, g.de, g.dl, g.load, g.boarded ? g.actor : "-", g.pushes, g.pushes ? (g.lifted_last ? "lifted" : "stuck") : "-", g.rows); return 0;
    }
    if (!strcmp(verb, "plate")) { if (strcmp(g.kind, "lever")) { printf("plate=%d,%d\n", g.x, g.z + 1); return 0; }   /* every other machine: the actor stands on the cell just south of it */
        long long cell = rule(rules, "machine_cell_mm", &ok); if (!ok || cell < 1) return 9; long long a = (g.de + cell / 2) / cell; if (a < 1) a = 1; if (a > 12) a = 12; printf("plate=%lld,%d\n", (long long)g.x + a - 1, g.z); return 0; }   /* the lever: the far effort cell */
    if (!strcmp(verb, "scene")) {
        if (strcmp(g.kind, "lever")) { char self[PATH_MAX], cmd[PATH_MAX + 300]; if (!realpath(argv[0], self)) return 3; char *sl = strrchr(self, '/'); if (sl) *sl = 0;
            snprintf(cmd, sizeof cmd, "'%s/machine_op.+x' '%s' row %s %d %d %lld %lld %d 2>&1", self, rules, g.kind, g.x, g.z, g.de, g.dl, g.lifted_last); FILE *p = popen(cmd, "r"); if (!p) return 3; char l[200]; while (fgets(l, sizeof l, p)) fputs(l, stdout); pclose(p); return 0; }
        long long cell = rule(rules, "machine_cell_mm", &ok); if (!ok || cell < 1) return 9; long long a = (g.de + cell / 2) / cell, b = (g.dl + cell / 2) / cell; if (a < 1) a = 1; if (a > 12) a = 12; if (b < 1) b = 1; if (b > 12) b = 12;
        printf("%d %d 200 180 120 machine:lever:%lld:%lld:%d 0 0 0\n", g.x, g.z, a, b, g.lifted_last);   /* effort end down only when the last push lifted */
        if (g.boarded) printf("%lld %d 200 90 60 rig:%s 0 4 %d\n", (long long)g.x + a - 1, g.z, g.actor, !strcmp(g.actor, "asa") ? 2 : 0);   /* the actor on the effort plate (the far +x cell) */
        return 0;
    }
    return 2;
}
