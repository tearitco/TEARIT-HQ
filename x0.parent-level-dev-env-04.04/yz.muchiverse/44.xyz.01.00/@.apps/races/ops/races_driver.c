/* races_driver - the live DRIVE loop of book races (2026-12-24; shape of rmmc_driver: tails the key relay, no engine code of its own, ONE controller).
 *   races_driver <house> <pkg> <desk> <car id> <car rig> [--no-enter]
 * pkg = the editor window's package (PCHQ_PKG); desk = kang or slug; car id = a row of data/cars.pdl (veloce ...); car rig = the rig name of the drawn body (sedan, pickup).
 * What it does, every 50 ms: reads new arrow and space presses from the window relay (<pkg>/state/interact_relay.txt, and the session copy), keeps each as "held" for HOLD_MS (the OS key repeat starts ~500 ms after the first press, so a press must outlive that gap),
 * steps the friend's physics (race_physics.c, numbers in @.apps/races/rules.pdl) and rewrites <desk>/events.txt atomically: the car and its seated driver as rows with the 11-field form `... pat fx fz` (decimals: the car glides; the engine facing stays one of four).
 * It touches the engine only by appending one byte to the session's bv_screen_changed.txt when something moved (an idle car costs no redraw). On start it turns In: ON and shows the banner (the instant-control rule), once.
 * LEDGER (no ghost data): <desk>/race_ledger.txt gets `INPUT | ms | thr brk steer hb` on every input change and `POS | ms | x z yaw v` every 2 s while moving; the file is capped (renamed to .old above 128 KB). The in-memory car is a cache of that, rebuilt from the events row at start.
 * It ends itself when the session folder is gone or the window shows another desk. Exit 0 ok | 2 usage | 3 no desk or car row | 4 no session after 90 s | 9 a rule is missing. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/races_driver.+x ops/races_driver.c -lm */
#define _GNU_SOURCE
#include "race_physics.c"
#include <errno.h>
#include <stdarg.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#define HOLD_MS 620
#define TICK_MS 50
static long long now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static int kv(const char *path, const char *key, char *out, size_t n) {
    FILE *f = fopen(path, "r"); char ln[1200]; size_t kl = strlen(key); out[0] = 0; if (!f) return 0;
    while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, key, kl) && ln[kl] == '=') { snprintf(out, n, "%s", ln + kl + 1); out[strcspn(out, "\r\n")] = 0; fclose(f); return 1; }
    fclose(f); return 0;
}
static void bump(const char *ses) { char p[1400]; snprintf(p, sizeof p, "%s/pieces/display/bv_screen_changed.txt", ses); FILE *f = fopen(p, "a"); if (f) { fputc('x', f); fclose(f); } }
static char g_led[1700];
static void led(const char *fmt, ...) {
    struct stat st; if (stat(g_led, &st) == 0 && st.st_size > 131072) { char old[1800]; snprintf(old, sizeof old, "%s.old", g_led); rename(g_led, old); }
    FILE *f = fopen(g_led, "a"); if (!f) return; va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap); fputc('\n', f); fclose(f);
}
typedef struct { char path[1400]; long long cur; } Relay;
static int relay_poll(Relay *r, int *keys, int cap) {   /* new lines since the cursor: the first integer of each line is the key code */
    struct stat st; if (stat(r->path, &st) != 0) return 0;
    if (r->cur < 0 || r->cur > st.st_size) r->cur = r->cur < 0 ? st.st_size : 0;
    if (st.st_size == r->cur) return 0;
    FILE *f = fopen(r->path, "r"); if (!f) return 0; fseek(f, (long)r->cur, SEEK_SET); char ln[200]; int n = 0;
    while (fgets(ln, sizeof ln, f) && n < cap) { int k = atoi(ln); if (k > 0) keys[n++] = k; }
    r->cur = ftell(f); fclose(f); return n;
}
#include <dirent.h>
static int engine_alive(const char *ses) {   /* an engine process whose working directory is this session: the folder outlives the engine, the process does not */
    DIR *d = opendir("/proc"); if (!d) return 1; struct dirent *e; int found = 0; char p[300], t[1500]; const char *base = strrchr(ses, '/'); base = base ? base + 1 : ses; if (!*base) return 1;
    while (!found && (e = readdir(d))) { if (e->d_name[0] < '0' || e->d_name[0] > '9') continue; snprintf(p, sizeof p, "/proc/%s/cwd", e->d_name); ssize_t n = readlink(p, t, sizeof t - 1); if (n > 0) { t[n] = 0; if (strstr(t, base)) found = 1; } }
    closedir(d); return found;
}
static int dir_of(double yaw, int cur) {   /* 6 east, 2 south, 4 west, 8 north, with hysteresis: keep the current facing until the heading is 50 degrees off it */
    double a = fmod(yaw, 2 * M_PI); if (a < 0) a += 2 * M_PI; int d = (int)floor((a + M_PI / 4) / (M_PI / 2)) % 4; static const int D[4] = { 6, 2, 4, 8 }, A[4] = { 0, 1, 2, 3 };
    int want = D[d]; if (cur == 6 || cur == 2 || cur == 4 || cur == 8) { int ci = cur == 6 ? 0 : cur == 2 ? 1 : cur == 4 ? 2 : 3; double ca = ci * M_PI / 2, df = fabs(remainder(a - ca, 2 * M_PI)); if (df < 50.0 * M_PI / 180.0) return cur; (void)A; }
    return want;
}
/* THE DASHBOARD (owner 2026-12-24: "we shouldn't need the hotbar, but we could use it for a speedometer and things like that"): the four stat lines the ENGINE draws bottom right from <pkg>/pieces/display/hud_lines.txt (`l0=` ... , at most 6 lines of 63 characters, stacked upward, drawn only while something is possessed; the same channel as the HP and FOOD lines of the entity HUD, D275). A VIEW derived from the physics state, never game state; written only when the bytes change. (The editor's bottom bars are owner preferences shared by every window: this driver does not touch them. The game-bar `gmbar_*` feed was tried first and never drew on this page.) */
static void put_changed(const char *path, const char *buf, size_t n) {
    char cur[2048]; FILE *f = fopen(path, "r"); if (f) { size_t got = fread(cur, 1, sizeof cur, f); int more = fgetc(f) != EOF; fclose(f); if (!more && got == n && !memcmp(cur, buf, n)) return; }
    char t[1800]; snprintf(t, sizeof t, "%s.tmp", path); f = fopen(t, "w"); if (!f) return; fwrite(buf, 1, n, f); fclose(f); rename(t, path);
}
static void dash_write(const char *path, const RaceCar *c, const RacePar *p, const RaceIn *in, int road, double trip_m) {
    static const char *pt[8] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
    double deg = fmod(c->yaw * 180.0 / M_PI + 90.0, 360.0); if (deg < 0) deg += 360.0; int hd = (int)floor((deg + 22.5) / 45.0) % 8;
    const char *dr = in->hb ? "HANDBRAKE" : (in->thr && c->v < -0.1) ? "BRAKING" : in->thr ? "GAS" : in->brk ? (c->v > 0.5 ? "BRAKE" : "REVERSE") : fabs(c->v) > 0.5 ? "COAST" : "PARKED";
    char b[512]; int n = snprintf(b, sizeof b, "l0=TRIP %d m   %s %d\nl1=%s   %s\nl2=TOP %d km/h\nl3=SPEED %d km/h\n", (int)llround(trip_m), pt[hd], (int)llround(deg), road ? "ROAD" : "OFF ROAD", dr, (int)llround(p->top_mps * 3.6), (int)llround(fabs(c->v) * 3.6));
    if (n > 0 && n < (int)sizeof b) put_changed(path, b, (size_t)n);
}
int main(int argc, char **argv) {
    if (argc < 6) { fputs("usage: races_driver <house> <pkg> <desk> <car id> <car rig> [--no-enter]\n", stderr); return 2; }
    const char *house = argv[1], *pkg = argv[2], *desk = argv[3], *car = argv[4], *rig = argv[5]; int enter = !(argc > 6 && !strcmp(argv[6], "--no-enter"));
    char book[1400], dir[1500], rules[1400], cars[1400], evp[1600], mapp[1600], ui[1500], ses[1200] = "";
    snprintf(book, sizeof book, "%s/@.apps/races/races-pchq/pieces/system/maps/races", house); snprintf(dir, sizeof dir, "%s/%s", book, desk);
    snprintf(rules, sizeof rules, "%s/@.apps/races/rules.pdl", house); snprintf(cars, sizeof cars, "%s/@.apps/races/data/cars.pdl", house);
    snprintf(evp, sizeof evp, "%s/events.txt", dir); snprintf(mapp, sizeof mapp, "%s/map.txt", dir); snprintf(g_led, sizeof g_led, "%s/race_ledger.txt", dir);
    RacePar P; int rc = race_par_load(rules, cars, car, &P); if (rc) { fprintf(stderr, "races_driver: %s\n", rc == 3 ? "unknown car" : "a rule is missing"); return rc == 3 ? 3 : 9; }
    for (int i = 0; i < 90 && !ses[0]; i++) {   /* the engine session of this window */
        snprintf(ui, sizeof ui, "%s/board/state/ui.txt", pkg); kv(ui, "bv_session", ses, sizeof ses);
        if (!ses[0]) { snprintf(ui, sizeof ui, "%s/../board/state/ui.txt", pkg); kv(ui, "bv_session", ses, sizeof ses); }
        struct stat st; if (ses[0] && stat(ses, &st) != 0) ses[0] = 0;
        if (!ses[0]) sleep(1);
    }
    if (!ses[0]) { fputs("races_driver: no engine session\n", stderr); return 4; }
    char *map = NULL; int mw = 0, mh = 0; { FILE *f = fopen(mapp, "r"); if (f) { char *ln = malloc(8192); size_t cap = 0; while (ln && fgets(ln, 8192, f)) { size_t l = strcspn(ln, "\r\n"); if (!mw) mw = (int)l; char *g = realloc(map, (size_t)(mh + 1) * (size_t)mw); if (!g) break; map = g; memset(map + (size_t)mh * mw, '.', (size_t)mw); memcpy(map + (size_t)mh * mw, ln, l < (size_t)mw ? l : (size_t)mw); mh++; } (void)cap; free(ln); fclose(f); } }
    RaceCar c; memset(&c, 0, sizeof c); c.boost = P.tank; int cdir = 8; char want[80]; snprintf(want, sizeof want, "rig:%s", rig);
    { FILE *f = fopen(evp, "r"); char ln[300]; int found = 0; while (f && fgets(ln, sizeof ln, f)) { int x, z, r1, g1, b1, ix, d, pt; char nm[48]; if (sscanf(ln, "%d %d %d %d %d %47s %d %d %d", &x, &z, &r1, &g1, &b1, nm, &ix, &d, &pt) == 9 && !strcmp(nm, want)) { c.x = x + 0.5; c.z = z + 0.5; cdir = d; c.yaw = d == 6 ? 0 : d == 2 ? M_PI / 2 : d == 4 ? M_PI : -M_PI / 2; found = 1; break; } } if (f) fclose(f); if (!found) { fputs("races_driver: no car row in events.txt\n", stderr); return 3; } }
    Relay rl[2]; snprintf(rl[0].path, sizeof rl[0].path, "%s/state/interact_relay.txt", pkg); snprintf(rl[1].path, sizeof rl[1].path, "%s/pieces/apps/player_app/interact_relay.txt", ses); rl[0].cur = rl[1].cur = -1;
    { int tmp[8]; relay_poll(&rl[0], tmp, 8); relay_poll(&rl[1], tmp, 8); }   /* cursors to the END: history is never replayed */
    if (enter) {   /* the instant-control rule: In: ON and a banner, once (the engine needs a few seconds after a page change) */
        sleep(3); char cmd[3200]; snprintf(cmd, sizeof cmd, "sh '%s/@.apps/piececraft-hq/ops/pchq_board_action.sh' '%s' interact_on_only >/dev/null 2>&1; '%s/&.widgits/board-viewer/tools/+x/banner_op.+x' '%s' 'YOU ARE DRIVING (%s, page %s): up = gas, down = brake and reverse, left and right = steer, space = handbrake' >/dev/null 2>&1", house, ses, house, ses, car, desk);
        if (system(cmd)) { /* best effort */ }
    }
    if (enter) {   /* closed loop: the car is a body like any other, so take it with the house next-body key `]` until the xelector state names it (at most 8 presses, 2 s apart; a page without an xelector row has no auto_possess) */
        char xs[1500], cur[200]; snprintf(xs, sizeof xs, "%s/pieces/xelector_01/state.txt", pkg);
        for (int k = 0; k < 8; k++) { cur[0] = 0; kv(xs, "possessed_id", cur, sizeof cur); if (!strcmp(cur, want)) break;
            char cmd2[3200]; snprintf(cmd2, sizeof cmd2, "'%s/&.widgits/board-viewer/tools/+x/bv_keys.+x' '%s' ']' >/dev/null 2>&1", house, ses); if (system(cmd2)) { /* best effort */ } sleep(2); }
        led("POSSESS | %lld | %s", now_ms(), cur);
    }
    char feed[1700]; { char d1[1500]; snprintf(d1, sizeof d1, "%s/pieces/display", pkg); mkdir(d1, 0755); snprintf(feed, sizeof feed, "%s/hud_lines.txt", d1); }
    double trip = 0; long long last_dash = 0;
    long long until[5] = { 0, 0, 0, 0, 0 }, last = now_ms(), last_pos = 0, last_chk = 0, last_poss = 0; RaceIn in = { 0, 0, 0, 0, 0 }, lastin = in; double lx = -1e9, lz = -1e9, lyaw = 0, lv = 1e9; int first = 1;
    led("START | %lld | %s | %s | %.1f %.1f", now_ms(), desk, car, c.x, c.z);
    for (;;) {
        long long t = now_ms(); double dt = (t - last) / 1000.0; if (dt > 0.1) dt = 0.1; last = t;
        int keys[40]; int n = relay_poll(&rl[0], keys, 40); n += relay_poll(&rl[1], keys + n, 40 - n);
        for (int i = 0; i < n; i++) { switch (keys[i]) { case 1002: until[0] = t + HOLD_MS; break; case 1003: until[1] = t + HOLD_MS; break; case 1000: until[2] = t + HOLD_MS; until[3] = 0; break; case 1001: until[3] = t + HOLD_MS; until[2] = 0; break; case 32: until[4] = t + HOLD_MS; break; default: break; } }
        in.thr = t < until[0]; in.brk = t < until[1]; in.steer = (t < until[2]) - (t < until[3]); in.hb = t < until[4]; in.nitro = 0;
        if (memcmp(&in, &lastin, sizeof in)) { led("INPUT | %lld | %d %d %d %d", t, in.thr, in.brk, in.steer, in.hb); lastin = in; }
        int ix = (int)floor(c.x), iz = (int)floor(c.z), road = (map && ix >= 0 && iz >= 0 && ix < mw && iz < mh) ? (map[(size_t)iz * mw + ix] == 'R' || map[(size_t)iz * mw + ix] == 'H') : 0;
        int moving = fabs(c.v) > 0.01 || fabs(c.rate) > 0.001 || in.thr || in.brk || in.steer;
        if (moving) race_step(&c, &in, &P, road, dt);
        if (mw > 0 && (c.x < 1 || c.z < 1 || c.x > mw - 2 || c.z > mh - 2)) { c.x = rp_clamp(c.x, 1, mw - 2); c.z = rp_clamp(c.z, 1, mh - 2); c.v = 0; }   /* the edge of the map is a wall */
        if (fabs(c.x - lx) > 0.005 || fabs(c.z - lz) > 0.005 || fabs(c.yaw - lyaw) > 0.002 || first) {
            int nd = dir_of(c.yaw, cdir); cdir = nd; ix = (int)floor(c.x); iz = (int)floor(c.z); char tmp[1700]; snprintf(tmp, sizeof tmp, "%s.tmp", evp); FILE *f = fopen(tmp, "w");
            if (f) { fprintf(f, "%d %d 190 40 40 rig:%s 0 %d 0 %.3f %.3f\n%d %d 200 160 120 rig:eli 0 %d 20 %.3f %.3f\n", ix, iz, rig, cdir, c.x - ix - 0.5, c.z - iz - 0.5, ix, iz, cdir, c.x - ix - 0.5, c.z - iz - 0.5); fclose(f); if (rename(tmp, evp) == 0) bump(ses); }
            lx = c.x; lz = c.z; lyaw = c.yaw; first = 0;
        }
        if (moving && t - last_pos > 2000) { led("POS | %lld | %.2f %.2f %.3f %.2f", t, c.x, c.z, c.yaw, c.v); last_pos = t; }
        if (fabs(c.v - lv) > 0.5) lv = c.v;
        trip += fabs(c.v) * dt; if (t - last_dash > 150) { dash_write(feed, &c, &P, &in, road, trip); last_dash = t; }
        if (enter && t - last_poss > 4000) {   /* keep the car possessed: a page change (kang to slug and back) clears the xelector's possession; take it again when the state is EMPTY (a body the player chose, like the driver, is left alone) */
            char xs2[1500], cur2[200]; snprintf(xs2, sizeof xs2, "%s/pieces/xelector_01/state.txt", pkg); cur2[0] = 0; kv(xs2, "possessed_id", cur2, sizeof cur2);
            if (!cur2[0] || !strcmp(cur2, "none") || !strcmp(cur2, "-")) { char c3[3200]; snprintf(c3, sizeof c3, "'%s/&.widgits/board-viewer/tools/+x/bv_keys.+x' '%s' ']' >/dev/null 2>&1", house, ses); if (system(c3)) { /* best effort */ } led("REPOSSESS | %lld", t); }
            last_poss = t;
        }
        if (t - last_chk > 1000) {   /* leave when the engine session is gone or the window shows another desk */
            last_chk = t; struct stat st; if (stat(ses, &st) != 0 || !engine_alive(ses)) break;
            char wp[1500], did[100]; snprintf(wp, sizeof wp, "%s/pieces/world_01/state.txt", pkg); if (kv(wp, "desk_id", did, sizeof did) && strcmp(did, desk)) break;
        }
        struct timespec ts = { 0, (long)(moving ? TICK_MS : 100) * 1000000L }; nanosleep(&ts, NULL);   /* 20 Hz while driving, 10 Hz parked */
    }
    led("END | %lld", now_ms()); free(map); return 0;
}
