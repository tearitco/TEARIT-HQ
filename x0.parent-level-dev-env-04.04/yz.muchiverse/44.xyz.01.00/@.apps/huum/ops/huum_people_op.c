/* huum_people_op - the SKATEBOARDING PEOPLE of the huum interior (drafted by a sub-agent 2026-12-23, read line by line and tested by claude; case huum_people). Nine MakeHumans live in the furnished house; person 0 is the player (not ours); this op moves the OTHERS.
 *
 *   huum_people_op <desk> init      people.pdl from crowd.pdl + spawns.pdl (REFUSED, exit 4, when people.pdl already has a JOIN row)
 *   huum_people_op <desk> tick      one step for everybody: append `TICK | n`, then per person one SKATE row (and TRICK rows while a trick runs), then re-project
 *   huum_people_op <desk> project   rewrite the inst lines of mesh.txt from the ledger only (idempotent: same bytes twice)
 *   huum_people_op <desk> status    one line per person: id name x y yaw trick
* POSES (RULE pose_slots 5): the slot of an inst row is body*5 + pose (0 idle, 1 walk_a, 2 walk_b, 3 prone_a, 4 prone_b), chosen from the ledger: PRONE rows (a crawl: RULE prone_every, prone_ticks, crawl_speed) then the last SKATE distance (moved > 0.05 = walking).
 *   huum_people_op <desk> rotate    archive the ledger as people.pdl.arch<T>, start a new one (EPOCH + JOIN rows); keeps 3 archives (the clock stage: a ledger that grows every second)
 *
 * FILES (all in <desk>, a folder like maps/huum/interior):
 *   crowd.pdl    CONFIG, read only. PERSON | id | name | sex | slot | skin r,g,b | top r,g,b | bottom r,g,b | voice | spawn
 *                RULE | skate_speed 1.4 | turn_deg 35 | look_ahead 2.5 | trick_every 9 | trick_ticks 3 | trick_rise 0.9 | floor 1 | person_radius 0.6   (defaults in this op = these numbers)
 *   people.pdl   the LEDGER, append only, capped at 1 MiB (a tick that would pass the cap is refused whole, exit 9, nothing written).
 *                JOIN | id | tick0 | x | y | yaw   SKATE | id | tick | x | y | yaw | speed   TRICK | id | tick | name | ticks_left   TICK | n
 *                A person's state = the LAST JOIN/SKATE row of that id; the current tick = the number of TICK rows. SKATE speed = the distance ACTUALLY moved this tick (0 when blocked all the way).
 *   spawns.pdl   `SPAWN | id | room | x | y` (a projection of the interior build; the spawn cell is x,y, the person stands at its centre x+.5,y+.5, yaw 0).
 *   map.txt      one text line per map row, one letter per cell, (0,0) top left, x right, y DOWN. Solid letters = the `RULE | solid | <letters>` row of <desk>/../<deskname>.rules.pdl
 *                (override: env HUUM_RULES=<file>). A cell outside the map, or beyond the end of a short map line, is solid.
 *   play_state.txt  (optional) pos_x, pos_y = the PLAYER's cell; the player stands at the cell centre and blocks like a person.
 *   mesh.txt     the PROJECTION target: lines `inst<k>=x,y,z,yaw,slot,board,skin(3),top(3),bottom(3)` (k = 1..8, roster order). Every other line is kept byte for byte.
 *                NOTE: the field list gives 15 numbers (4 + slot + board + 9 colours); the brief said "14": this op writes 15.
 *
 * RULES OF MOTION (all deterministic; no rand(), no time(); the same ledger gives the same walk byte for byte):
 *   HASH mix(id, tick, salt): FNV-1a 32-bit over the id bytes; xor tick*2654435761; xor salt*40503+salt; then the murmur3 finalizer (h^=h>>16; h*=0x85EBCA6B; h^=h>>13; h*=0xC2B2AE35; h^=h>>16).
 *   1. heading = last yaw (N=0, E=90, S=180, W=270; dx = sin(yaw), dy = -cos(yaw)).
 *   2. look ahead `look_ahead` cells along the heading and along heading -/+ 15 degrees (the sides); "blocked" = a solid cell, the map edge, another person (distance < 2*person_radius, people
 *      already moved this tick count at their NEW place) or the player. Anything that is only too close AND getting no closer to us than now does not block (so two overlapping ones can part).
 *   3. nothing ahead: turn a small wobble (hash salt 1 mod 21) - 10 degrees. Something ahead: look at the clearance at -/+turn_deg and -/+2*turn_deg, turn turn_deg toward the clearer side (tie: hash bit).
 *   4. move skate_speed along the new heading in sub-steps of 0.25 cells; stop at the first sub-step whose point is blocked. A point in a solid cell is never reached.
 *   5. a person not in a trick starts one when hash(id,tick,salt 2) mod trick_every == 0: name = ollie|kickflip|shuvit|grind by hash(salt 3). A trick lasts trick_ticks ticks, one TRICK row per tick with
 *      ticks_left = trick_ticks .. 1. Height z = floor + trick_rise * sin(pi * (trick_ticks - ticks_left + 0.5) / trick_ticks); outside a trick z = floor (a trick is "running" when its last TRICK row is of the current tick).
 * Exit 0 ok, 2 usage, 3 a required file missing or bad (nothing written), 4 refused (init twice), 9 write failure / cap. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <dirent.h>

#define MAXP 8
#define CAP (1024L * 1024L)
#define PATHL 4096
#define PI 3.14159265358979323846

typedef struct { char id[32], name[64], sex[4], voice[64], spawn[32]; int slot; int skin[3], top[3], bot[3]; } Person;
typedef struct { int have; double x, y, yaw, moved; int tr_tick, tr_left, pr_tick, pr_left; char tr_name[32]; } State;
static Person P[MAXP]; static int np = 0;
static State S[MAXP];
static double skate_speed = 1.4, turn_deg = 35, look_ahead = 2.5, trick_rise = 0.9, floor_z = 1.0, person_r = 0.6; static int board_on = 1;      /* RULE board 0 = the people WALK (no board under them: 1.4 m/s is a walking pace), 1 = they skate (the default, the 2026-12-23 first roster) */
static int pose_slots = 0, prone_every = 0, prone_ticks = 6; static double crawl_speed = 0.5;      /* RULE pose_slots 5 = the mesh holds each body in 5 POSES (slot = body * 5 + pose: 0 idle, 1 walk_a, 2 walk_b, 3 prone_a, 4 prone_b); 0 = one static pose (the older meshes). RULE prone_every n: a person starts a CRAWL when hash mod n == 0 (0 = never), PRONE rows like TRICK rows, prone_ticks long, at crawl_speed cells a tick */
static int trick_every = 9, trick_ticks = 3; static int talk_hold = 0;      /* RULE talk_hold n: two people who just spoke (a SAY row of talk.pdl with a listener, tick >= T - n) STAND and FACE each other for n ticks (petslike pets do not do this: GROK map NOT FOUND); 0 = off */
static char **grid; static int gh = 0, gw = 0; static char solid_set[128];
static int have_player = 0; static double plx, ply;
static int ntick = 0;
static const char *TN[4] = { "ollie", "kickflip", "shuvit", "grind" };

static char *readfile(const char *path, long *len) {
    FILE *f = fopen(path, "rb"); char *b; long n; if (!f) return NULL;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET); if (n < 0) { fclose(f); return NULL; }
    b = malloc((size_t)n + 1); if (!b) { fclose(f); return NULL; }
    if (fread(b, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(b); return NULL; }
    fclose(f); b[n] = 0; if (len) *len = n; return b;
}
static int atomic_write(const char *path, const char *data, size_t n) {
    char tmp[PATHL + 8]; FILE *f; snprintf(tmp, sizeof tmp, "%s.new", path); f = fopen(tmp, "wb");
    if (!f) return 0;
    if (fwrite(data, 1, n, f) != n || fclose(f) != 0) { remove(tmp); return 0; }
    if (rename(tmp, path) != 0) { remove(tmp); return 0; }
    return 1;
}
/* split a line on '|' into trimmed fields (in place); returns the count */
static int split(char *ln, char **fl, int max) {
    int n = 0; char *p = ln;
    ln[strcspn(ln, "\r\n")] = 0;
    for (;;) {
        char *e = strchr(p, '|'), *s = p, *t; if (e) *e = 0;
        while (*s == ' ' || *s == '\t') s++;
        t = s + strlen(s); while (t > s && (t[-1] == ' ' || t[-1] == '\t')) *--t = 0;
        if (n < max) fl[n++] = s;
        if (!e) break;
            p = e + 1;
    }
    return n;
}
static int rgb(const char *s, int *o) { return sscanf(s, " %d , %d , %d", &o[0], &o[1], &o[2]) == 3; }
static int pindex(const char *id) { for (int i = 0; i < np; i++) if (!strcmp(P[i].id, id)) return i; return -1; }

static unsigned mix(const char *id, int tick, unsigned salt) {
    unsigned h = 2166136261u; for (const char *c = id; *c; c++) { h ^= (unsigned char)*c; h *= 16777619u; }
    h ^= (unsigned)tick * 2654435761u; h ^= salt * 40503u + salt;
    h ^= h >> 16; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16; return h;
}

static int load_crowd(const char *desk) {
    char path[PATHL], *buf, *s; long len; snprintf(path, sizeof path, "%s/crowd.pdl", desk);
    if (!(buf = readfile(path, &len))) { fprintf(stderr, "huum_people_op: cannot read %s\n", path); return 0; }
    np = 0;
    for (s = buf; *s;) {
        char *e = strchr(s, '\n'), *fl[16]; int n; char save = 0;
        if (e) { save = *e; *e = 0; }
        if (*s != '#') {
            n = split(s, fl, 16);
            if (n >= 10 && !strcmp(fl[0], "PERSON")) {
                if (np >= MAXP) { fprintf(stderr, "huum_people_op: more than %d PERSON rows\n", MAXP); free(buf); return 0; }
                Person *p = &P[np];
                snprintf(p->id, sizeof p->id, "%s", fl[1]); snprintf(p->name, sizeof p->name, "%s", fl[2]); snprintf(p->sex, sizeof p->sex, "%s", fl[3]);
                p->slot = atoi(fl[4]);
                if (!rgb(fl[5], p->skin) || !rgb(fl[6], p->top) || !rgb(fl[7], p->bot)) { fprintf(stderr, "huum_people_op: bad colour in PERSON %s\n", fl[1]); free(buf); return 0; }
                snprintf(p->voice, sizeof p->voice, "%s", fl[8]); snprintf(p->spawn, sizeof p->spawn, "%s", fl[9]); np++;
            } else if (n >= 3 && !strcmp(fl[0], "RULE")) {
                double v = atof(fl[2]);
                if (!strcmp(fl[1], "skate_speed")) skate_speed = v; else if (!strcmp(fl[1], "turn_deg")) turn_deg = v;
                else if (!strcmp(fl[1], "look_ahead")) look_ahead = v; else if (!strcmp(fl[1], "trick_every")) trick_every = v >= 1 ? (int)v : 1;
                else if (!strcmp(fl[1], "trick_ticks")) trick_ticks = v >= 1 ? (int)v : 1; else if (!strcmp(fl[1], "trick_rise")) trick_rise = v;
                else if (!strcmp(fl[1], "floor")) floor_z = v; else if (!strcmp(fl[1], "person_radius")) person_r = v; else if (!strcmp(fl[1], "board")) board_on = v != 0.0; else if (!strcmp(fl[1], "talk_hold")) talk_hold = v >= 0 ? (int)v : 0;
                else if (!strcmp(fl[1], "pose_slots")) pose_slots = v >= 1 ? (int)v : 0; else if (!strcmp(fl[1], "prone_every")) prone_every = v >= 1 ? (int)v : 0;
                else if (!strcmp(fl[1], "prone_ticks")) prone_ticks = v >= 1 ? (int)v : 1; else if (!strcmp(fl[1], "crawl_speed")) crawl_speed = v;
            }
        }
        if (!e) break;
            *e = save; s = e + 1;
    }
    free(buf);
    if (np == 0) { fprintf(stderr, "huum_people_op: no PERSON rows in crowd.pdl\n"); return 0; }
    return 1;
}

static int load_map(const char *desk) {
    char path[PATHL], rules[PATHL], dsk[PATHL], *buf, *s, *base; long len; size_t dl; int n = 0;
    snprintf(dsk, sizeof dsk, "%s", desk); dl = strlen(dsk); while (dl > 1 && dsk[dl - 1] == '/') dsk[--dl] = 0;
    base = strrchr(dsk, '/'); base = base ? base + 1 : dsk;
    if (getenv("HUUM_RULES")) snprintf(rules, sizeof rules, "%s", getenv("HUUM_RULES")); else snprintf(rules, sizeof rules, "%s/../%s.rules.pdl", dsk, base);
    if (!(buf = readfile(rules, &len))) { fprintf(stderr, "huum_people_op: cannot read %s\n", rules); return 0; }
    solid_set[0] = 0;
    for (s = buf; *s;) {
        char *e = strchr(s, '\n'), *fl[8]; int k;
        if (e) *e = 0;
        k = split(s, fl, 8);
        if (k >= 3 && !strcmp(fl[0], "RULE") && !strcmp(fl[1], "solid")) snprintf(solid_set, sizeof solid_set, "%s", fl[2]);
        if (!e) break;
            s = e + 1;
    }
    free(buf);
    if (!solid_set[0]) { fprintf(stderr, "huum_people_op: no RULE | solid row in %s\n", rules); return 0; }
    snprintf(path, sizeof path, "%s/map.txt", desk);
    if (!(buf = readfile(path, &len))) { fprintf(stderr, "huum_people_op: cannot read %s\n", path); return 0; }
    for (s = buf; *s; ) { n++; s = strchr(s, '\n'); if (!s) break; s++; }
    grid = calloc((size_t)n + 1, sizeof *grid); gh = 0; gw = 0;
    for (s = buf; *s && gh < n;) {
        char *e = strchr(s, '\n'); size_t l = e ? (size_t)(e - s) : strlen(s);
        if (l && s[l - 1] == '\r') l--;
        grid[gh] = malloc(l + 1); memcpy(grid[gh], s, l); grid[gh][l] = 0; if ((int)l > gw) gw = (int)l; gh++;
        if (!e) break;
            s = e + 1;
    }
    free(buf);
    if (gh == 0 || gw == 0) { fprintf(stderr, "huum_people_op: empty map.txt\n"); return 0; }
    return 1;
}
static int solid_cell(int cx, int cy) {
    if (cx < 0 || cy < 0 || cy >= gh || cx >= (int)strlen(grid[cy])) return 1;
    return strchr(solid_set, grid[cy][cx]) != NULL;
}
static int solid_pt(double x, double y) { return solid_cell((int)floor(x), (int)floor(y)); }

static void load_player(const char *desk) {
    char path[PATHL], *buf, *a; long len; snprintf(path, sizeof path, "%s/play_state.txt", desk); have_player = 0;
    if (!(buf = readfile(path, &len))) return;
    {   int gx = 0, gy = 0; char *s = buf;
        while (*s) { if (!strncmp(s, "pos_x=", 6)) { plx = atof(s + 6); gx = 1; } else if (!strncmp(s, "pos_y=", 6)) { ply = atof(s + 6); gy = 1; } s = strchr(s, '\n'); if (!s) break; s++; }
        a = buf; (void)a; if (gx && gy) { have_player = 1; plx += 0.5; ply += 0.5; }
    }
    free(buf);
}

/* ---- ledger ---- */
static char *ledger = NULL; static long ledger_len = 0; static int njoin = 0;
static int load_ledger(const char *desk, int must) {
    char path[PATHL], *s; snprintf(path, sizeof path, "%s/people.pdl", desk);
    free(ledger); ledger = readfile(path, &ledger_len); njoin = 0; ntick = 0; memset(S, 0, sizeof S);
    if (!ledger) { if (must) fprintf(stderr, "huum_people_op: cannot read %s\n", path); return 0; }
    if (ledger_len > CAP) { fprintf(stderr, "huum_people_op: people.pdl is over the 1 MiB cap\n"); return -1; }
    {   char *cp = malloc((size_t)ledger_len + 1); memcpy(cp, ledger, (size_t)ledger_len + 1);
        for (s = cp; *s;) {
            char *e = strchr(s, '\n'), *fl[8]; int n, i;
            if (e) *e = 0;
            if (*s != '#') {
                n = split(s, fl, 8);
                if (n >= 6 && !strcmp(fl[0], "JOIN") && (i = pindex(fl[1])) >= 0) { njoin++; S[i].have = 1; S[i].x = atof(fl[3]); S[i].y = atof(fl[4]); S[i].yaw = atof(fl[5]); }
                else if (n >= 6 && !strcmp(fl[0], "SKATE") && (i = pindex(fl[1])) >= 0) { S[i].have = 1; S[i].x = atof(fl[3]); S[i].y = atof(fl[4]); S[i].yaw = atof(fl[5]); S[i].moved = n >= 7 ? atof(fl[6]) : 0; }
                else if (n >= 5 && !strcmp(fl[0], "PRONE") && (i = pindex(fl[1])) >= 0) { S[i].pr_tick = atoi(fl[2]); S[i].pr_left = atoi(fl[4]); }
                else if (n >= 5 && !strcmp(fl[0], "TRICK") && (i = pindex(fl[1])) >= 0) { S[i].tr_tick = atoi(fl[2]); snprintf(S[i].tr_name, sizeof S[i].tr_name, "%s", fl[3]); S[i].tr_left = atoi(fl[4]); }
                else if (n >= 2 && !strcmp(fl[0], "TICK")) { int tv = atoi(fl[1]); ntick = tv > ntick ? tv : ntick + 1; }
                else if (n >= 2 && !strcmp(fl[0], "EPOCH")) { int tv = atoi(fl[1]); if (tv > ntick) ntick = tv; }      /* a ROTATED ledger starts with EPOCH | T so the tick number goes on */
            }
            if (!e) break;
            s = e + 1;
        }
        free(cp);
    }
    return 1;
}

/* ---- projection ---- */
static double z_of(int i) {
    if (S[i].tr_tick == ntick && ntick > 0 && S[i].tr_left > 0)
        return floor_z + trick_rise * sin(PI * ((double)(trick_ticks - S[i].tr_left) + 0.5) / (double)trick_ticks);
    return floor_z;
}
/* POSE of a person (RULE pose_slots 5): prone while a PRONE row of the current tick still has ticks left (the crawl frames alternate by tick), else walking when the last step actually moved the person (walk_a / walk_b alternate by tick), else idle. The slot of the mesh = body type * pose_slots + pose. With pose_slots 0 the slot is the body type (one static pose, the older meshes). */
static int pose_of(int i) {
    if (pose_slots < 5) return 0;
    if (S[i].pr_tick == ntick && ntick > 0 && S[i].pr_left > 0) return 3 + (ntick & 1);
    if (S[i].moved > 0.05) return 1 + (ntick & 1);
    return 0;
}
static int slot_of(int i) { return P[i].slot * (pose_slots >= 1 ? pose_slots : 1) + pose_of(i); }
static int yaw_int(double y) { int v = (int)floor(y + 0.5) % 360; if (v < 0) v += 360; return v; }

static int project(const char *desk) {
    char path[PATHL], *old, *out; long len; size_t o = 0; char *s; int k;
    snprintf(path, sizeof path, "%s/mesh.txt", desk);
    if (!(old = readfile(path, &len))) { fprintf(stderr, "huum_people_op: cannot read %s\n", path); return 3; }
    out = malloc((size_t)len + 512 + (size_t)np * 160); if (!out) { free(old); return 9; }
    for (s = old; *s;) {
        char *e = strchr(s, '\n'); size_t ll = e ? (size_t)(e - s) : strlen(s); int drop = 0;
        if (!strncmp(s, "inst", 4)) { size_t d = 4; while (d < ll && s[d] >= '0' && s[d] <= '9') d++; if (d > 4 && d < ll && s[d] == '=') drop = 1; }
        if (!drop) { memcpy(out + o, s, ll); o += ll; out[o++] = '\n'; }
        s += ll; if (*s == '\n') s++;
    }
    for (k = 0; k < np; k++) if (S[k].have)
        o += (size_t)sprintf(out + o, "inst%d=%.3f,%.3f,%.3f,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", k + 1, S[k].x, S[k].y, z_of(k), yaw_int(S[k].yaw), slot_of(k), board_on,
                             P[k].skin[0], P[k].skin[1], P[k].skin[2], P[k].top[0], P[k].top[1], P[k].top[2], P[k].bot[0], P[k].bot[1], P[k].bot[2]);
    if (!atomic_write(path, out, o)) { fprintf(stderr, "huum_people_op: cannot write %s\n", path); free(old); free(out); return 9; }
    free(old); free(out); return 0;
}

/* ---- motion ---- */
static double X[MAXP], Y[MAXP]; static int moved_this_tick;
/* does the point (x,y) block person i, who now stands at (cx,cy)? */
static int blocked(int i, double cx, double cy, double x, double y) {
    double d2 = 2 * person_r; int j;
    if (solid_pt(x, y)) return 1;
    for (j = 0; j < np; j++) if (j != i && S[j].have) {
        double dn = hypot(x - X[j], y - Y[j]), dc = hypot(cx - X[j], cy - Y[j]);
        if (dn < d2 && dn < dc) return 1;
    }
    if (have_player) { double dn = hypot(x - plx, y - ply), dc = hypot(cx - plx, cy - ply); if (dn < d2 && dn < dc) return 1; }
    return 0;
}
/* clear distance along a heading, up to look_ahead, in steps of 0.5 */
static double clear_dist(int i, double yaw, double cx, double cy) {
    double a = yaw * PI / 180, dx = sin(a), dy = -cos(a), d;
    for (d = 0.5; d <= look_ahead + 1e-9; d += 0.5) if (blocked(i, cx, cy, cx + dx * d, cy + dy * d)) return d - 0.5;
    return look_ahead;
}
static double norm360(double y) { y = fmod(y, 360.0); if (y < 0) y += 360.0; return y; }

/* TALK HOLD (RULE talk_hold n > 0): who stands still and faces whom this tick. A SAY row of talk.pdl with a LISTENER (not `-`) and tick >= t - n holds BOTH people, each facing the other. Read only; a missing talk.pdl holds nobody. */
static int hold_with[MAXP];
static void load_holds(const char *desk, int t) {
    char path[PATHL], *buf, *s; long len; int i; for (i = 0; i < MAXP; i++) hold_with[i] = -1;
    if (talk_hold <= 0) return;
    snprintf(path, sizeof path, "%s/talk.pdl", desk); if (!(buf = readfile(path, &len))) return;
    for (s = buf; *s;) {
        char *e = strchr(s, '\n'), *fl[8]; int n, a, b;
        if (e) *e = 0;
        if (*s != '#') { n = split(s, fl, 8);
            if (n >= 6 && !strcmp(fl[0], "SAY") && strcmp(fl[4], "-") && atoi(fl[2]) >= t - talk_hold && (a = pindex(fl[3])) >= 0 && (b = pindex(fl[4])) >= 0) { hold_with[a] = b; hold_with[b] = a; } }
        if (!e) break;
        s = e + 1;
    }
    free(buf);
}
static int do_tick(const char *desk) {
    char *add = malloc(4096 + (size_t)np * 400), *nl; size_t o = 0, na; int i, t = ntick + 1; char path[PATHL];
    if (!add) return 9;
    o += (size_t)sprintf(add + o, "TICK | %d\n", t);
    for (i = 0; i < np; i++) { X[i] = S[i].x; Y[i] = S[i].y; }
    load_holds(desk, t);
    for (i = 0; i < np; i++) {
        double cx = X[i], cy = Y[i], yaw = S[i].yaw, dx, dy, a, step = 0.25, moved = 0, cl, cc, cr, sl, sr; unsigned h; int in_trick = (S[i].tr_tick == ntick && S[i].tr_left > 1), prone_cont = (S[i].pr_tick == ntick && S[i].pr_left > 1); double spd = prone_cont ? crawl_speed : skate_speed;
        if (hold_with[i] >= 0) { double ddx = X[hold_with[i]] - cx, ddy = Y[hold_with[i]] - cy; if (ddx != 0.0 || ddy != 0.0) yaw = norm360(atan2(ddx, -ddy) * 180.0 / PI); moved = 0; }      /* stand and FACE the partner */
        else {
        cc = clear_dist(i, yaw, cx, cy); cl = clear_dist(i, yaw - 15, cx, cy); cr = clear_dist(i, yaw + 15, cx, cy);
        if (cc < look_ahead || cl < look_ahead || cr < look_ahead) {
            sl = clear_dist(i, yaw - turn_deg, cx, cy) + clear_dist(i, yaw - 2 * turn_deg, cx, cy);
            sr = clear_dist(i, yaw + turn_deg, cx, cy) + clear_dist(i, yaw + 2 * turn_deg, cx, cy);
            if (sl > sr + 1e-9) yaw -= turn_deg; else if (sr > sl + 1e-9) yaw += turn_deg; else yaw += (mix(P[i].id, t, 4) & 1u) ? turn_deg : -turn_deg;
        } else yaw += (double)(mix(P[i].id, t, 1) % 21u) - 10.0;
        yaw = norm360(yaw); a = yaw * PI / 180; dx = sin(a); dy = -cos(a);
        for (int k = 1; spd > 0; k++) { double d = k * step, nx, ny; if (d > spd) d = spd; nx = cx + dx * d; ny = cy + dy * d; if (blocked(i, cx, cy, nx, ny)) break; moved = d; if (d >= spd) break; }
        X[i] = cx + dx * moved; Y[i] = cy + dy * moved;
        }
        o += (size_t)sprintf(add + o, "SKATE | %s | %d | %.4f | %.4f | %.3f | %.3f\n", P[i].id, t, X[i], Y[i], yaw, moved);
        h = mix(P[i].id, t, 2);
        if (prone_cont) o += (size_t)sprintf(add + o, "PRONE | %s | %d | crawl | %d\n", P[i].id, t, S[i].pr_left - 1);
        else if (prone_every > 0 && !in_trick && mix(P[i].id, t, 5) % (unsigned)prone_every == 0) o += (size_t)sprintf(add + o, "PRONE | %s | %d | crawl | %d\n", P[i].id, t, prone_ticks);
        else if (in_trick) o += (size_t)sprintf(add + o, "TRICK | %s | %d | %s | %d\n", P[i].id, t, S[i].tr_name, S[i].tr_left - 1);
        else if (h % (unsigned)trick_every == 0) o += (size_t)sprintf(add + o, "TRICK | %s | %d | %s | %d\n", P[i].id, t, TN[mix(P[i].id, t, 3) % 4], trick_ticks);
    }
    if (ledger_len + (long)o > CAP) { fprintf(stderr, "huum_people_op: people.pdl would pass the 1 MiB cap (%ld + %zu bytes); refused, nothing written\n", ledger_len, o); free(add); return 9; }
    na = (size_t)ledger_len + o; nl = malloc(na + 1); memcpy(nl, ledger, (size_t)ledger_len); memcpy(nl + ledger_len, add, o);
    snprintf(path, sizeof path, "%s/people.pdl", desk);
    if (!atomic_write(path, nl, na)) { fprintf(stderr, "huum_people_op: cannot write %s\n", path); free(add); free(nl); return 9; }
    free(add); free(nl); (void)moved_this_tick; return 0;
}

/* ROTATE (the clock stage, 2026-12-23): a ledger that grows every second would hit the 1 MiB cap in about half an hour and then refuse forever. `rotate` ARCHIVES the whole ledger unchanged as people.pdl.arch<T> (T = the current tick) and starts a new people.pdl that says where everybody stands:
 * header, `EPOCH | T` (the tick number goes on) and one JOIN row per person with its place and heading. The 3 newest archives are kept, older ones are deleted (the runtime-file cap rule: an enforced cap, RUNTIME-FILE-GROWTH-STANDARD). A trick in the air at that moment is dropped (a skater lands). Prints `rotated T=<n> archive=<name>`. */
static int do_rotate(const char *desk) {
    char path[PATHL], arch[PATHL + 40], *add; size_t o = 0; int i; DIR *d; struct dirent *de; long nums[64]; int nn = 0;
    snprintf(path, sizeof path, "%s/people.pdl", desk); snprintf(arch, sizeof arch, "%s/people.pdl.arch%d", desk, ntick);
    if (rename(path, arch) != 0) { fprintf(stderr, "huum_people_op: cannot archive %s\n", path); return 9; }
    add = malloc(4096 + (size_t)np * 200); if (!add) return 9;
    o += (size_t)sprintf(add + o, "# people.pdl: the LEDGER of the huum people (append only, 1 MiB cap, rotated). Written by huum_people_op. The ledger before the EPOCH row is in people.pdl.arch%d.\nEPOCH | %d\n", ntick, ntick);
    for (i = 0; i < np; i++) o += (size_t)sprintf(add + o, "JOIN | %s | %d | %.4f | %.4f | %.3f\n", P[i].id, ntick, S[i].x, S[i].y, S[i].yaw);
    if (!atomic_write(path, add, o)) { fprintf(stderr, "huum_people_op: cannot write %s (the old ledger is at %s)\n", path, arch); free(add); return 9; }
    free(add);
    if ((d = opendir(desk))) {      /* keep the 3 newest archives */
        while ((de = readdir(d)) && nn < 64) if (!strncmp(de->d_name, "people.pdl.arch", 15)) nums[nn++] = atol(de->d_name + 15);
        closedir(d);
        for (int pass = 0; pass < nn - 3; pass++) {      /* delete the smallest, (nn-3) times */
            long mn = -1; for (i = 0; i < nn; i++) if (nums[i] >= 0 && (mn < 0 || nums[i] < mn)) mn = nums[i];
            if (mn < 0) break;
            for (i = 0; i < nn; i++) if (nums[i] == mn) nums[i] = -1;
            { char old[PATHL + 40]; snprintf(old, sizeof old, "%s/people.pdl.arch%ld", desk, mn); remove(old); }
        }
    }
    printf("rotated T=%d archive=people.pdl.arch%d\n", ntick, ntick); return 0;
}

static int need(const char *desk, const char *f) { char p[PATHL]; FILE *fp; snprintf(p, sizeof p, "%s/%s", desk, f); fp = fopen(p, "rb"); if (!fp) { fprintf(stderr, "huum_people_op: missing %s\n", p); return 0; } fclose(fp); return 1; }

int main(int argc, char **argv) {
    const char *desk, *verb; int i, r;
    if (argc != 3) { fputs("usage: huum_people_op <desk> init|tick|project|status\n", stderr); return 2; }
    desk = argv[1]; verb = argv[2];
    if (strcmp(verb, "init") && strcmp(verb, "tick") && strcmp(verb, "project") && strcmp(verb, "status") && strcmp(verb, "rotate")) { fputs("usage: huum_people_op <desk> init|tick|project|status|rotate\n", stderr); return 2; }
    if (!need(desk, "crowd.pdl") || !load_crowd(desk)) return 3;
    if (!strcmp(verb, "init")) {
        char *add, path[PATHL], *buf, *s; long len; int ns = 0; static int sx[MAXP], sy[MAXP]; size_t o = 0; char *old;
        if (!load_map(desk) || !need(desk, "spawns.pdl") || !need(desk, "mesh.txt")) return 3;
        r = load_ledger(desk, 0); if (r < 0) return 9;
        if (r > 0 && njoin > 0) { fputs("huum_people_op: people.pdl already has JOIN rows; init refused\n", stderr); return 4; }
        snprintf(path, sizeof path, "%s/spawns.pdl", desk); buf = readfile(path, &len); if (!buf) return 3;
        for (i = 0; i < np; i++) sx[i] = sy[i] = -1;
        for (s = buf; *s;) {
            char *e = strchr(s, '\n'), *fl[8]; int n;
            if (e) *e = 0;
            n = split(s, fl, 8);
            if (n >= 5 && !strcmp(fl[0], "SPAWN")) for (i = 0; i < np; i++) if (!strcmp(P[i].spawn, fl[1])) { sx[i] = atoi(fl[3]); sy[i] = atoi(fl[4]); ns++; }
            if (!e) break;
            s = e + 1;
        }
        free(buf);
        for (i = 0; i < np; i++) {
            if (sx[i] < 0) { fprintf(stderr, "huum_people_op: spawn %s of %s not in spawns.pdl\n", P[i].spawn, P[i].id); return 3; }
            if (solid_cell(sx[i], sy[i])) { fprintf(stderr, "huum_people_op: spawn %s of %s is a solid cell\n", P[i].spawn, P[i].id); return 3; }
        }
        add = malloc(4096 + (size_t)np * 200); o += (size_t)sprintf(add + o, "# people.pdl: the LEDGER of the skateboarding people (append only, 1 MiB cap). Written by huum_people_op.\n");
        old = ledger; (void)old;
        for (i = 0; i < np; i++) o += (size_t)sprintf(add + o, "JOIN | %s | 0 | %d.5000 | %d.5000 | 0.000\n", P[i].id, sx[i], sy[i]);
        snprintf(path, sizeof path, "%s/people.pdl", desk);
        if (!atomic_write(path, add, o)) { fprintf(stderr, "huum_people_op: cannot write %s\n", path); return 9; }
        free(add);
        if (load_ledger(desk, 1) <= 0) return 9;
        return project(desk);
    }
    if (!need(desk, "people.pdl")) return 3;
    r = load_ledger(desk, 1); if (r < 0) return 9; if (r == 0) return 3;
    if (njoin == 0) { fputs("huum_people_op: people.pdl has no JOIN rows (run init)\n", stderr); return 3; }
    if (!strcmp(verb, "status")) {
        for (i = 0; i < np; i++) if (S[i].have) {
            if (S[i].tr_tick == ntick && ntick > 0 && S[i].tr_left > 0) printf("%s %s %.3f %.3f %d %s(%d)\n", P[i].id, P[i].name, S[i].x, S[i].y, yaw_int(S[i].yaw), S[i].tr_name, S[i].tr_left);
            else printf("%s %s %.3f %.3f %d none\n", P[i].id, P[i].name, S[i].x, S[i].y, yaw_int(S[i].yaw));
        }
        return 0;
    }
    if (!need(desk, "mesh.txt")) return 3;
    if (!strcmp(verb, "project")) return project(desk);
    if (!strcmp(verb, "rotate")) { r = do_rotate(desk); if (r) return r; if (load_ledger(desk, 1) <= 0) return 9; return project(desk); }
    /* tick */
    if (!load_map(desk)) return 3;
    load_player(desk);
    for (i = 0; i < np; i++) if (!S[i].have) { fprintf(stderr, "huum_people_op: person %s has no JOIN row\n", P[i].id); return 3; }
    r = do_tick(desk); if (r) return r;
    if (load_ledger(desk, 1) <= 0) return 9;
    return project(desk);
}
