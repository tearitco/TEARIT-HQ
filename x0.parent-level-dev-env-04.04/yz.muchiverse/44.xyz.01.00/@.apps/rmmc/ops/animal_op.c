/* animal_op - the passive animals (chicken, sheep) of the survival loop (D233, 2026-12-08). Every fact is an append-only, FNV-hash-chained row; position and health are DERIVED, nothing is stored.
 *   animal_op <animals.pdl> <ledger> spawn <id> <chicken|sheep|zombie> <x> <z> <turn>   an animal appears (id: letters/digits, unique); a HOSTILE kind is refused 16 in daylight
 *   animal_op <animals.pdl> <ledger> pos <id> <turn>                              x= z= alive= hp= : where it is at that turn. WANDER is derived: each turn since the spawn, with chance wander_pct (FNV of id and turn, so a replay is exact) it steps one cell N/E/S/W, never beyond RULE radius from its spawn.
 *   animal_op <animals.pdl> <ledger> hit <id> <ax> <az> <turn> <dmg>              the actor at ax,az strikes; refused 13 unless within one cell (manhattan) of it at that turn. At hp 0 it dies and the answer carries drop=<item> n=<count>.
 *   animal_op <animals.pdl> <ledger> strike <ax> <az> <turn>                      the nearest alive animal within one cell takes RULE hit_dmg (animals.pdl); 13 if none near. Prints <id> hit hp=N or <id> dead drop=<item> n=<count>
 *   animal_op <animals.pdl> <ledger> night <turn>                                 night=1 or night=0: the game minute (420 + 10*turn) mod 1440 is night when >= RULE night_start (1080) or < RULE night_end (360), a GAME CONVENTION (Minecraft: hostile mobs spawn in the dark)
 *   animal_op <animals.pdl> <ledger> count                                         animals=N: every animal ever spawned (dead too), so a new id is kind+(N+1)
 *   animal_op <animals.pdl> <ledger> state <turn> | verify                         state = one line per animal; verify = the hash chain
 * Refusals write NOTHING: 2 usage, 9 unknown kind, 12 unknown animal, 13 too far / bad argument, 14 already dead, 15 id already used, 16 hostile kind in daylight (GAME CONVENTION; Minecraft: hostile mobs spawn in the dark), 40 ledger tampered.
 * Rows: ANIMAL | n | verb | args | h=<hex>. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/animal_op.+x ops/animal_op.c */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned long long u64;
static u64 fnv(u64 h, const char *s) { for (; *s; s++) { h ^= (unsigned char)*s; h *= 1099511628211ULL; } return h; }
typedef struct { char name[16], drop[24], drop2[24]; int hp, dn, pct, rad, dn2; } Kind;
static Kind K[16]; static int nk;
static char host[8][16]; static int nh;
static void kinds(const char *f) { FILE *p = fopen(f, "r"); char b[200]; if (!p) return; while (fgets(b, sizeof b, p) && nk < 16) { Kind k; k.drop2[0] = 0; k.dn2 = 0; int sc = sscanf(b, "KIND | %15[^ ] | %d | %23[^ ] | %d | %d | %d | %23[^ ] | %d", k.name, &k.hp, k.drop, &k.dn, &k.pct, &k.rad, k.drop2, &k.dn2); if (sc >= 6) { if (sc < 8 || !strcmp(k.drop2, "-")) { k.drop2[0] = 0; k.dn2 = 0; } K[nk++] = k; } } fclose(p); }
typedef struct { int night_cap, night_pct, sp_every, sp_cap, sp_rad; } R2t; static R2t R2 = { 3, 30, 4, 4, 6 };   /* 2026-12-09 defaults; animals.pdl RULE rows override */
static void rules2(const char *f) { FILE *p = fopen(f, "r"); char b[200]; int v; if (!p) return; while (fgets(b, sizeof b, p)) { if (sscanf(b, "RULE | night_cap | %d", &v) == 1) R2.night_cap = v; else if (sscanf(b, "RULE | night_spawn_pct | %d", &v) == 1) R2.night_pct = v; else if (sscanf(b, "RULE | spawner_every | %d", &v) == 1) R2.sp_every = v; else if (sscanf(b, "RULE | spawner_cap | %d", &v) == 1) R2.sp_cap = v; else if (sscanf(b, "RULE | spawner_radius | %d", &v) == 1) R2.sp_rad = v; } fclose(p); }
static int hit_dmg = 2, start_min = 3, start_max = 9, night_start = 1080, night_end = 360; static char st_kind[8][16]; static int st_n[8], nst;
static void rules(const char *f) { FILE *p = fopen(f, "r"); char b[200]; int v; if (!p) return; while (fgets(b, sizeof b, p)) { char kn[16]; if (sscanf(b, "RULE | hit_dmg | %d", &v) == 1) hit_dmg = v; else if (sscanf(b, "RULE | start_min | %d", &v) == 1) start_min = v; else if (sscanf(b, "RULE | start_max | %d", &v) == 1) start_max = v; else if (sscanf(b, "RULE | night_start | %d", &v) == 1) night_start = v; else if (sscanf(b, "RULE | night_end | %d", &v) == 1) night_end = v; else if (sscanf(b, "HOSTILE | %15s", kn) == 1 && nh < 8) { snprintf(host[nh++], 16, "%s", kn); } else if (sscanf(b, "START | %15[^ ] | %d", kn, &v) == 2 && nst < 8) { snprintf(st_kind[nst], 16, "%s", kn); st_n[nst++] = v; } } fclose(p); }
static Kind *kind(const char *n) { for (int i = 0; i < nk; i++) if (!strcmp(K[i].name, n)) return &K[i]; return NULL; }
static int is_hostile(const char *n) { for (int i = 0; i < nh; i++) if (!strcmp(host[i], n)) return 1; return 0; }
static int is_night(int turn) { int m = (420 + 10 * turn) % 1440; if (m < 0) m += 1440; return m >= night_start || m < night_end; }
typedef struct { char id[24], kind[24]; int x, z, t0, hurt, dead; } A;
typedef struct { int x, z, last, broken; } Sp;   /* 2026-12-09: a SPAWNER block: where it stands, the turn of its last spawn (derived from the rows), and whether it was broken */
typedef struct { A a[64]; int n, rows; u64 h; Sp sp[8]; int nsp; } L;
static A *find(L *l, const char *id) { for (int i = 0; i < l->n; i++) if (!strcmp(l->a[i].id, id)) return &l->a[i]; return NULL; }
static int replay(const char *led, L *l) {
    memset(l, 0, sizeof *l); l->h = 1469598103934665603ULL; FILE *f = fopen(led, "r"); if (!f) return 0; char b[400];
    while (fgets(b, sizeof b, f)) {
        char *hp = strstr(b, " | h="); if (!hp) { fclose(f); return 40; }
        *hp = 0; u64 want = strtoull(hp + 5, NULL, 16); u64 h = fnv(l->h, b); if (h != want) { fclose(f); return 40; }
        l->h = h; l->rows++; char v[12], a1[24], a2[24]; int n, x, z, t, d;
        if (sscanf(b, "ANIMAL | %d | %11s | %23s | %23s | %d | %d | %d", &n, v, a1, a2, &x, &z, &t) >= 7 && (!strcmp(v, "spawn") || !strcmp(v, "sspawn")) && l->n < 64) { A *a = &l->a[l->n++]; memset(a, 0, sizeof *a); snprintf(a->id, 24, "%s", a1); snprintf(a->kind, 24, "%s", a2); a->x = x; a->z = z; a->t0 = t; if (!strcmp(v, "sspawn")) { int si = -1, q; if (sscanf(b, "ANIMAL | %d | %11s | %23s | %23s | %d | %d | %d | %d", &q, v, a1, a2, &x, &z, &t, &si) == 8 && si >= 0 && si < l->nsp) l->sp[si].last = t; } }
        else if (sscanf(b, "ANIMAL | %d | spawner | %d | %d | %d", &n, &x, &z, &t) == 4 && l->nsp < 8) { Sp *s = &l->sp[l->nsp++]; s->x = x; s->z = z; s->last = t; s->broken = 0; }
        else if (sscanf(b, "ANIMAL | %d | unspawner | %d | %d | %d", &n, &x, &z, &t) == 4) { for (int si = 0; si < l->nsp; si++) if (l->sp[si].x == x && l->sp[si].z == z) l->sp[si].broken = 1; }
        else if (sscanf(b, "ANIMAL | %d | %11s | %23s | %d | %d | %d", &n, v, a1, &x, &z, &d) >= 6 && !strcmp(v, "hit")) { A *a = find(l, a1); if (a) { a->hurt += d; Kind *k = kind(a->kind); if (k && a->hurt >= k->hp) a->dead = 1; } }
    }
    fclose(f); return 0;
}
/* the cell at a turn: replay the wander from the spawn turn */
static int g_dir;   /* the direction of the last step: 0 = +z, 1 = +x, 2 = -z, 3 = -x (where fills it) */
static void where(const A *a, const Kind *k, int turn, int *px, int *pz) {
    int x = a->x, z = a->z; g_dir = 0;
    for (int t = a->t0 + 1; t <= turn; t++) {
        char s[64]; snprintf(s, sizeof s, "%s|%d", a->id, t); u64 h = fnv(1469598103934665603ULL, s); h ^= h >> 29; h *= 0x9E3779B97F4A7C15ULL; h ^= h >> 32;
        if ((int)(h % 100) >= k->pct) continue;
        int dx = 0, dz = 0; switch ((h >> 8) & 3) { case 0: dz = -1; break; case 1: dx = 1; break; case 2: dz = 1; break; default: dx = -1; }
        int nx = x + dx, nz = z + dz; if (abs(nx - a->x) > k->rad || abs(nz - a->z) > k->rad) continue; x = nx; z = nz; g_dir = dx == 1 ? 1 : dx == -1 ? 3 : dz == -1 ? 2 : 0;
    }
    *px = x; *pz = z;
}
static int append(const char *led, L *l, const char *text) {
    char row[360]; snprintf(row, sizeof row, "ANIMAL | %d | %s", l->rows + 1, text); u64 h = fnv(l->h, row);
    FILE *f = fopen(led, "a"); if (!f) return 3; fprintf(f, "%s | h=%016llx\n", row, h); fclose(f); l->h = h; l->rows++; return 0;   /* the chain advances in memory too, so one run may append several rows (populate) */
}
int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: animal_op <animals.pdl> <ledger> spawn|pos|hit|night|state|verify ...\n"); return 2; }
    const char *led = argv[2], *vb = argv[3]; kinds(argv[1]); rules(argv[1]); rules2(argv[1]); L l; if (replay(led, &l)) { fprintf(stderr, "ledger tampered\n"); return 40; }
    if (!strcmp(vb, "verify")) { printf("ok rows=%d\n", l.rows); return 0; }
    if (!strcmp(vb, "count") && argc == 4) { printf("animals=%d\n", l.n); return 0; }   /* every animal ever spawned, dead ones too (ids are never reused) */
    if (!strcmp(vb, "night") && argc == 5) { printf("night=%d\n", is_night(atoi(argv[4]))); return 0; }
    if (!strcmp(vb, "spawn") && argc == 9) {
        Kind *k = kind(argv[5]); if (!k) return 9; if (is_hostile(argv[5]) && !is_night(atoi(argv[8]))) return 16; if (find(&l, argv[4])) return 15; if (l.n >= 64) return 13;
        for (const char *c = argv[4]; *c; c++) if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9'))) return 13;
        char t[200]; snprintf(t, sizeof t, "spawn | %s | %s | %d | %d | %d", argv[4], argv[5], atoi(argv[6]), atoi(argv[7]), atoi(argv[8])); int r = append(led, &l, t); if (!r) printf("spawned=%s\n", argv[4]); return r;
    }
    if (!strcmp(vb, "pos") && argc == 6) {
        A *a = find(&l, argv[4]); if (!a) return 12; Kind *k = kind(a->kind); int x, z; where(a, k, atoi(argv[5]), &x, &z);
        printf("x=%d z=%d alive=%d hp=%d\n", x, z, !a->dead, k->hp - a->hurt); return 0;
    }
    if (!strcmp(vb, "hit") && argc == 9) {
        A *a = find(&l, argv[4]); if (!a) return 12; if (a->dead) return 14; Kind *k = kind(a->kind); int d = atoi(argv[8]); if (d < 1) return 13;
        int x, z, ax = atoi(argv[5]), az = atoi(argv[6]); where(a, k, atoi(argv[7]), &x, &z); if (abs(ax - x) + abs(az - z) > 1) return 13;
        char t[200]; snprintf(t, sizeof t, "hit | %s | %d | %d | %d", a->id, ax, az, d); int r = append(led, &l, t); if (r) return r;
        if (a->hurt + d >= k->hp) { printf("dead drop=%s n=%d", k->drop, k->dn); if (k->dn2 > 0) printf(" drop2=%s n2=%d", k->drop2, k->dn2); printf("\n"); } else printf("hit hp=%d\n", k->hp - a->hurt - d); return 0;
    }
    if (!strcmp(vb, "populate") && argc == 7) {   /* populate <cx> <cz> <turn>: the START rows of animals.pdl appear around the player, ONCE (refused 16 when the ledger already has animals). Each cell is a hash of kind and index, start_min..start_max cells from the centre on both axes (the side picked by the hash): the same start gives the same animals. No HOSTILE kind has a START row, so a zombie never appears at survival start. */
        if (l.n > 0) return 16;
        if (start_max < start_min || start_min < 0) return 9;
        int cx = atoi(argv[4]), cz = atoi(argv[5]), t = atoi(argv[6]), made = 0;
        for (int s = 0; s < nst; s++) { if (!kind(st_kind[s])) return 9; for (int i = 1; i <= st_n[s] && made < 64; i++) {
            char key[64]; snprintf(key, sizeof key, "%s|start|%d", st_kind[s], i); u64 h = fnv(1469598103934665603ULL, key); h ^= h >> 31; h *= 0x9E3779B97F4A7C15ULL; h ^= h >> 29;
            int span = start_max - start_min + 1, dx = start_min + (int)(h % (u64)span), dz = start_min + (int)((h >> 16) % (u64)span); if ((h >> 40) & 1) dx = -dx; if ((h >> 41) & 1) dz = -dz;
            char t2[200]; snprintf(t2, sizeof t2, "spawn | %s%d | %s | %d | %d | %d", st_kind[s], made + 1, st_kind[s], cx + dx, cz + dz, t); int r = append(led, &l, t2); if (r) return r; made++; } }
        printf("populated=%d\n", made); return 0;
    }
    /* 2026-12-09: ZOMBIES AT NIGHT and the SPAWNER block. Every number is a RULE row in animals.pdl (GAME CONVENTION, Minecraft-like, scaled to manual turns). */
    if (!strcmp(vb, "nightspawn") && argc == 7) {   /* nightspawn <px> <pz> <turn>: at night, with chance night_spawn_pct per call, ONE zombie appears start_min..start_max cells from the player, while fewer than night_cap zombies are alive; 16 in daylight, none printed when the dice or the cap say no */
        int px = atoi(argv[4]), pz = atoi(argv[5]), t = atoi(argv[6]); if (!kind("zombie")) return 9; if (!is_night(t)) return 16;
        int alive = 0; for (int i = 0; i < l.n; i++) if (!l.a[i].dead && !strcmp(l.a[i].kind, "zombie")) alive++;
        char key[64]; snprintf(key, sizeof key, "nightspawn|%d", t); u64 h = fnv(1469598103934665603ULL, key); h ^= h >> 31; h *= 0x9E3779B97F4A7C15ULL; h ^= h >> 29;
        if (alive >= R2.night_cap || (int)(h % 100) >= R2.night_pct || l.n >= 64) { printf("none alive=%d\n", alive); return 0; }
        int span = start_max - start_min + 1, dx = start_min + (int)((h >> 8) % (u64)span), dz = start_min + (int)((h >> 20) % (u64)span); if ((h >> 40) & 1) dx = -dx; if ((h >> 41) & 1) dz = -dz;
        char id[24], t2[200]; snprintf(id, sizeof id, "zombie%d", l.n + 1); snprintf(t2, sizeof t2, "spawn | %s | zombie | %d | %d | %d", id, px + dx, pz + dz, t); int r = append(led, &l, t2); if (!r) printf("spawned=%s\n", id); return r;
    }
    if (!strcmp(vb, "spawner") && argc >= 6) {
        const char *sv = argv[4]; int sx = atoi(argv[5]);
        if (!strcmp(sv, "place") && argc == 8) { int sz = atoi(argv[6]), t = atoi(argv[7]); if (l.nsp >= 8) return 13; for (int i = 0; i < l.nsp; i++) if (!l.sp[i].broken && l.sp[i].x == sx && l.sp[i].z == sz) return 15;
            char t2[200]; snprintf(t2, sizeof t2, "spawner | %d | %d | %d", sx, sz, t); int r = append(led, &l, t2); if (!r) printf("placed %d %d\n", sx, sz); return r; }
        if (!strcmp(sv, "break") && argc == 8) { int sz = atoi(argv[6]), t = atoi(argv[7]), f = -1; for (int i = 0; i < l.nsp; i++) if (!l.sp[i].broken && l.sp[i].x == sx && l.sp[i].z == sz) f = i; if (f < 0) return 12;
            char t2[200]; snprintf(t2, sizeof t2, "unspawner | %d | %d | %d", sx, sz, t); int r = append(led, &l, t2); if (!r) printf("broken\n"); return r; }
        if (!strcmp(sv, "tick") && argc == 6) {   /* spawner tick <turn>: each standing spawner whose last spawn is spawner_every turns old, with fewer than spawner_cap alive zombies within spawner_radius (manhattan, at that turn), makes one zombie 2 to 3 cells away. ANY hour (GAME CONVENTION: Minecraft needs a dark spot, a dungeon is always dark) */
            int t = sx, made = 0;
            for (int i = 0; i < l.nsp; i++) { Sp *s = &l.sp[i]; if (s->broken || t - s->last < R2.sp_every || l.n >= 64) continue;
                int near = 0; for (int j = 0; j < l.n; j++) { A *a = &l.a[j]; if (a->dead || strcmp(a->kind, "zombie")) continue; int x, z; where(a, kind("zombie"), t, &x, &z); if (abs(x - s->x) + abs(z - s->z) <= R2.sp_rad) near++; }
                if (near >= R2.sp_cap) continue;
                char key[64]; snprintf(key, sizeof key, "spawner|%d|%d|%d", i, t, l.n); u64 h = fnv(1469598103934665603ULL, key); h ^= h >> 31; h *= 0x9E3779B97F4A7C15ULL; h ^= h >> 29;
                int dx = 2 + (int)(h % 2), dz = 2 + (int)((h >> 12) % 2); if ((h >> 40) & 1) dx = -dx; if ((h >> 41) & 1) dz = -dz;
                char t2[200]; snprintf(t2, sizeof t2, "sspawn | zombie%d | zombie | %d | %d | %d | %d", l.n + 1, s->x + dx, s->z + dz, t, i); int r = append(led, &l, t2); if (r) return r;
                A *na = &l.a[l.n++]; memset(na, 0, sizeof *na); snprintf(na->id, 24, "zombie%d", l.n); snprintf(na->kind, 24, "zombie"); na->x = s->x + dx; na->z = s->z + dz; na->t0 = t; s->last = t; made++; }
            printf("spawned=%d\n", made); return 0; }
        if (!strcmp(sv, "list") && argc == 6) { for (int i = 0; i < l.nsp; i++) if (!l.sp[i].broken) printf("spawner %d %d\n", l.sp[i].x, l.sp[i].z); return 0; }
        return 2;
    }
    if (!strcmp(vb, "strike") && argc == 7) {   /* strike <ax> <az> <turn>: the nearest ALIVE animal within one cell takes RULE hit_dmg; 13 if none */
        int ax = atoi(argv[4]), az = atoi(argv[5]), t = atoi(argv[6]), best = -1, bd = 99;
        for (int i = 0; i < l.n; i++) { A *a = &l.a[i]; if (a->dead) continue; int x, z; where(a, kind(a->kind), t, &x, &z); int d = abs(ax - x) + abs(az - z); if (d <= 1 && d < bd) { bd = d; best = i; } }
        if (best < 0) return 13;
        A *a = &l.a[best]; Kind *k = kind(a->kind); char t2[200]; snprintf(t2, sizeof t2, "hit | %s | %d | %d | %d", a->id, ax, az, hit_dmg); int r = append(led, &l, t2); if (r) return r;
        if (a->hurt + hit_dmg >= k->hp) { printf("%s dead drop=%s n=%d", a->id, k->drop, k->dn); if (k->dn2 > 0) printf(" drop2=%s n2=%d", k->drop2, k->dn2); printf("\n"); } else printf("%s hit hp=%d\n", a->id, k->hp - a->hurt - hit_dmg); return 0;
    }
    if (!strcmp(vb, "state") && argc == 5) {
        for (int i = 0; i < l.n; i++) { A *a = &l.a[i]; Kind *k = kind(a->kind); int x, z; where(a, k, atoi(argv[4]), &x, &z); printf("%s %s %d %d alive=%d hp=%d dir=%d\n", a->id, a->kind, x, z, !a->dead, k->hp - a->hurt, g_dir); }
        return 0;
    }
    return 2;
}
