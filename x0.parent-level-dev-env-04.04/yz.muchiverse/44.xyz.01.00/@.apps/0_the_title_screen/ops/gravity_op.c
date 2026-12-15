/* gravity_op (2026-12-14, owner: "it should be on a globe at this point and there should be spaceships; it is all ONE thing, physics").
 * ONE gravity law for ground vehicles, planes and spaceships, and the planet's mapping onto local walkable pages. A PURE function of data plus the append-only ship ledger.
 *   gravity_op <app_dir> <verb> [args]      <app_dir> holds planet_scale.pdl (THE ONE SCALE), planet_data/ (vehicle rules + SHUTTLE parts), state/ (the ship ledger, created)
 * SCALE: planet_scale.pdl is the only place a constant lives. R = patches_equator x patch_cells x cell_m / 2 pi, GM = g R^2, nothing stored.
 * Verbs (prints, exit 0):
 *   scale                         the scale numbers and the derived R, GM, circular speed at the surface, escape speed
 *   g <alt_m>                     g(r) = GM / (R + alt)^2 in mm/s2 (integer)
 *   vcirc <alt_m> | period <alt_m> | vesc <alt_m>     circular speed (mm/s), period (ms), escape speed (mm/s) at that altitude
 *   air <alt_m>                   IN_ATMOSPHERE or SPACE (alt < atmo_m)
 *   check                         the ONE-law check: planet g equals veh_g_mms2 of planet_data/rules.pdl (and of vehicle_data/rules.pdl when present); exit 5 on a mismatch
 *   euler_orbit <alt_m> <dt_ms>   semi-implicit Euler through one analytic period: prints the radius error and angle error (ppm): the numeric integration agrees with sqrt(GM/r)
 *   fall <alt_m> <dt_ms>          Euler free fall from a small alt to the ground at g(r): time in ms (compare sqrt(2h/g))
 *   patch <lat> <lon>             the PAGE that holds that point: planet_<row>_<col>, 256 rows of patch_cells (half the meridian), ring i holds n_i = max(1, floor(patches_equator x cos(lat of the ring))) pages, plus the local cell x y
 *   edge <row> <col> <n|s|e|w>    the neighbour page when a walker crosses that edge (e/w wrap around the ring; n/s map the column proportionally; the poles are refused)
 *   ship <model>                  dry mass (vox_op derive of planet_data), fuel, wet mass, thrust, TWR on the pad, delta-v (Tsiolkovsky)
 *   launch <ship> <model> <lat> <lon> <t_ms> | orbit <ship> <alt_m> <incl_deg> <t_ms> | land <ship> <lat> <lon> <t_ms>   append ledger rows (LAUNCH, ORBIT, LAND), refusing what physics refuses
 *   status <ship> [t_ms]          replay the ledger: phase, fuel left, and in ORBIT the ground track (lat lon) at t_ms, a pure function of the clock
 * LEDGER state/ship.ledger: LAUNCH | ship | model | lat | lon | t_ms   ORBIT | ship | alt_m | incl_deg | t_ms   LAND | ship | lat | lon | t_ms ; each row ends with | h=<8 hex> = 32-bit FNV-1a of (previous h text, "0" first) then the row text.
 * Burns are DERIVED, never stored: m1 = m0 exp(-dv / (isp g)); ORBIT burns vcirc(alt) + ascent_loss_mps, LAND burns land_dv_pct of vcirc(alt of the last orbit).
 * Exit: 0 ok, 2 usage, 3 missing or tampered data, 4 physics refuses (TWR below 1, no fuel, wrong phase), 5 the one-law check failed.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/gravity_op.+x ops/gravity_op.c -lm */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#define PI_ 3.14159265358979323846
static char app[2000];
static struct { char k[40]; double v; } sc[40]; static int nsc;
static double S(const char *k) { for (int i = 0; i < nsc; i++) if (!strcmp(sc[i].k, k)) return sc[i].v; fprintf(stderr, "gravity_op: planet_scale.pdl has no SCALE %s\n", k); exit(3); }
static void trim(char *s) { char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; char *b = s; while (*b == ' ') b++; if (b != s) memmove(s, b, strlen(b) + 1); }
static int split(char *ln, char **g, int max) { int k = 0; char *c = ln; while (k < max) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; } for (int i = 0; i < k; i++) trim(g[i]); return k; }
static void load_scale(void) { char p[2100], ln[600]; snprintf(p, sizeof p, "%s/planet_scale.pdl", app); FILE *f = fopen(p, "r"); if (!f) { fprintf(stderr, "gravity_op: no planet_scale.pdl in %s\n", app); exit(3); }
    while (fgets(ln, sizeof ln, f)) { char *g[4]; int k = split(ln, g, 4); if (k >= 3 && !strcmp(g[0], "SCALE") && nsc < 40) { snprintf(sc[nsc].k, 40, "%.39s", g[1]); sc[nsc].v = atof(g[2]); nsc++; } } fclose(f); }
static double Rm(void) { return S("patches_equator") * S("patch_cells") * S("cell_m") / (2 * PI_); }
static double G0(void) { return S("g_mms2") / 1000.0; }
static double GM(void) { double r = Rm(); return G0() * r * r; }
static double gat(double alt) { double r = Rm() + alt; return GM() / (r * r); }
static double vc(double alt) { return sqrt(GM() / (Rm() + alt)); }
static double vesc(double alt) { return sqrt(2 * GM() / (Rm() + alt)); }
static double per(double alt) { double r = Rm() + alt; return 2 * PI_ * r / vc(alt); }
static uint32_t fnv(uint32_t h, const char *s) { for (; *s; s++) { h ^= (unsigned char)*s; h *= 16777619u; } return h; }
/* ---- patches: rows of the globe ---- */
static int rows(void) { return (int)(S("patches_equator") / 2); }   /* half the equator in patches = half a meridian: 256 */
static int ring_n(int row) { double latc = -90.0 + (row + 0.5) * 180.0 / rows(); int n = (int)floor(S("patches_equator") * cos(latc * PI_ / 180)); return n < 1 ? 1 : n; }
/* ---- ship ---- */
static double isp_s, thrust_n, fuel_g, dry_g;
static int load_ship(const char *model) {
    char p[2100], ln[600]; snprintf(p, sizeof p, "%s/planet_data/rules.pdl", app); FILE *f = fopen(p, "r"); if (!f) return 0; int ok = 0; isp_s = thrust_n = fuel_g = 0;
    while (fgets(ln, sizeof ln, f)) { char *g[8]; int k = split(ln, g, 8); if (k >= 5 && !strcmp(g[0], "THRUSTER") && !strcmp(g[1], model)) { thrust_n = atof(g[3]); isp_s = atof(g[4]); ok |= 1; } else if (k >= 3 && !strcmp(g[0], "TANK") && !strcmp(g[1], model)) { fuel_g = atof(g[2]) * atof(g[3]); ok |= 2; } }
    fclose(f); if (ok != 3) return 0;
    char cmd[4400]; snprintf(cmd, sizeof cmd, "'%s/../vox/ops/+x/vox_op.+x' derive '%s/planet_data' /dev/null %s 2>/dev/null", app, app, model);   /* vox_op sits beside the app in @.apps (the rmmc physics: parts -> mass) */
    if (strchr(app, 0x27)) return 0;
    FILE *pp = popen(cmd, "r"); if (!pp) return 0; char b[600]; size_t n = fread(b, 1, sizeof b - 1, pp); b[n] = 0; pclose(pp);
    char *t = strstr(b, "mass_g="); if (!t) return 0; dry_g = atof(t + 7); return dry_g > 0; }
static double dv_of(double m0, double m1) { return isp_s * G0() * log(m0 / m1); }
static double burn_to(double m0, double dv) { return m0 * exp(-dv / (isp_s * G0())); }
/* ---- ledger replay ---- */
static struct { char ship[40], model[40]; int phase; double lat, lon, alt, incl, t0, lon0, mass_g, lastalt; } sh;   /* phase 0 none 1 pad 2 orbit 3 landed */
static int replay(const char *ship, int verify_only) {
    char p[2100], ln[600]; snprintf(p, sizeof p, "%s/state/ship.ledger", app); FILE *f = fopen(p, "r"); memset(&sh, 0, sizeof sh); if (!f) return 0; char prev[16] = "0"; int any = 0;
    while (fgets(ln, sizeof ln, f)) { trim(ln); if (!ln[0] || ln[0] == '#') continue; char *h = strstr(ln, " | h="); if (!h) { fprintf(stderr, "gravity_op: ledger row without h\n"); exit(3); }
        char text[600]; size_t tl = (size_t)(h - ln); memcpy(text, ln, tl); text[tl] = 0; char want[16]; snprintf(want, sizeof want, "%08x", (unsigned)fnv(fnv(2166136261u, prev), text));
        if (strcmp(want, h + 5)) { fprintf(stderr, "gravity_op: ledger tampered (chain value mismatch)\n"); exit(3); } snprintf(prev, sizeof prev, "%s", want);
        char c[600]; snprintf(c, sizeof c, "%s", text); char *g[8]; int k = split(c, g, 8); if (k < 2 || strcmp(g[1], ship)) continue; any = 1; (void)verify_only;
        if (!strcmp(g[0], "LAUNCH") && k >= 6) { snprintf(sh.ship, 40, "%s", g[1]); snprintf(sh.model, 40, "%s", g[2]); sh.lat = atof(g[3]); sh.lon = atof(g[4]); sh.lon0 = sh.lon; sh.phase = 1; if (!load_ship(sh.model)) { fprintf(stderr, "gravity_op: ledger names a model with no parts\n"); exit(3); } sh.mass_g = dry_g + fuel_g; }
        else if (!strcmp(g[0], "ORBIT") && k >= 5) { load_ship(sh.model); sh.alt = atof(g[2]); sh.incl = atof(g[3]); sh.t0 = atof(g[4]); sh.lastalt = sh.alt; sh.phase = 2; sh.mass_g = burn_to(sh.mass_g, vc(sh.alt) + S("ascent_loss_mps")); }
        else if (!strcmp(g[0], "LAND") && k >= 5) { load_ship(sh.model); sh.mass_g = burn_to(sh.mass_g, vc(sh.lastalt) * S("land_dv_pct") / 100.0); sh.lat = atof(g[2]); sh.lon = atof(g[3]); sh.phase = 3; sh.alt = 0; } }
    fclose(f); return any; }
static void append(const char *text) {
    char p[2100], ln[600]; snprintf(p, sizeof p, "%s/state", app); char cmd[2200]; if (!strchr(p, 0x27)) { snprintf(cmd, sizeof cmd, "mkdir -p '%s'", p); if (system(cmd)) exit(3); }
    snprintf(p, sizeof p, "%s/state/ship.ledger", app); FILE *f = fopen(p, "r"); char prev[16] = "0";
    if (f) { while (fgets(ln, sizeof ln, f)) { char *h = strstr(ln, " | h="); if (h) { snprintf(prev, sizeof prev, "%.8s", h + 5); } } fclose(f); }
    f = fopen(p, "a"); if (!f) exit(3); fprintf(f, "%s | h=%08x\n", text, (unsigned)fnv(fnv(2166136261u, prev), text)); fclose(f); }
static void report(const char *ship, double t_ms) {
    printf("SHIP %s model=%s phase=%s fuel_kg=%.1f", ship, sh.model, sh.phase == 1 ? "PAD" : sh.phase == 2 ? "ORBIT" : sh.phase == 3 ? "LANDED" : "NONE", (sh.mass_g - dry_g) / 1000.0);
    if (sh.phase == 2) { double r = Rm() + sh.alt, th = (t_ms - sh.t0) / 1000.0 * vc(sh.alt) / r, i = sh.incl * PI_ / 180;
        double lat = asin(sin(i) * sin(th)) * 180 / PI_, lon = sh.lon0 + atan2(cos(i) * sin(th), cos(th)) * 180 / PI_; while (lon > 180) lon -= 360; while (lon < -180) lon += 360;
        printf(" alt_m=%.0f theta_deg=%.2f lat=%.2f lon=%.2f", sh.alt, fmod(th * 180 / PI_, 360.0), lat, lon); }
    else { printf(" lat=%.2f lon=%.2f", sh.lat, sh.lon); }
    printf("\n"); }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: gravity_op <app_dir> scale|g|vcirc|period|vesc|air|check|euler_orbit|fall|patch|edge|ship|launch|orbit|land|status ...\n"); return 2; }
    snprintf(app, sizeof app, "%s", argv[1]); load_scale(); const char *v = argv[2];
    if (!strcmp(v, "scale")) { printf("SCALE cell_m=%.0f z_m=%.0f patch_cells=%.0f patches_equator=%.0f g_mms2=%.0f\nDERIVED R_m=%.1f R_cells=%.1f GM=%.1f vcirc_surface_mms=%.0f vesc_surface_mms=%.0f period_surface_ms=%.0f atmo_m=%.0f\n", S("cell_m"), S("z_m"), S("patch_cells"), S("patches_equator"), S("g_mms2"), Rm(), Rm() / S("cell_m"), GM(), vc(0) * 1000, vesc(0) * 1000, per(0) * 1000, S("atmo_m")); return 0; }
    if (!strcmp(v, "g") && argc >= 4) { printf("G %.0f mms2\n", gat(atof(argv[3])) * 1000); return 0; }
    if (!strcmp(v, "vcirc") && argc >= 4) { printf("VCIRC %.0f mms\n", vc(atof(argv[3])) * 1000); return 0; }
    if (!strcmp(v, "vesc") && argc >= 4) { printf("VESC %.0f mms\n", vesc(atof(argv[3])) * 1000); return 0; }
    if (!strcmp(v, "period") && argc >= 4) { printf("PERIOD %.0f ms\n", per(atof(argv[3])) * 1000); return 0; }
    if (!strcmp(v, "air") && argc >= 4) { puts(atof(argv[3]) < S("atmo_m") ? "IN_ATMOSPHERE" : "SPACE"); return 0; }
    if (!strcmp(v, "check")) { int bad = 0; const char *fs[2] = { "planet_data/rules.pdl", "vehicle_data/rules.pdl" };
        for (int i = 0; i < 2; i++) { char p[2100], ln[600]; snprintf(p, sizeof p, "%s/%s", app, fs[i]); FILE *f = fopen(p, "r"); if (!f) { if (i == 0) { puts("CHECK missing planet_data/rules.pdl"); return 5; } continue; }
            int found = 0; while (fgets(ln, sizeof ln, f)) { char *g[4]; int k = split(ln, g, 4); if (k >= 3 && !strcmp(g[0], "RULE") && !strcmp(g[1], "veh_g_mms2")) { found = 1; if (atof(g[2]) != S("g_mms2")) { printf("CHECK MISMATCH %s veh_g_mms2=%s planet g_mms2=%.0f\n", fs[i], g[2], S("g_mms2")); bad = 1; } } } fclose(f); if (!found) { printf("CHECK %s has no veh_g_mms2\n", fs[i]); bad = 1; } }
        if (bad) { return 5; }
        puts("CHECK OK one g in the planet and in the vehicle rules"); return 0; }
    if (!strcmp(v, "euler_orbit") && argc >= 5) { double alt = atof(argv[3]), dt = atof(argv[4]) / 1000.0, r0 = Rm() + alt, T = per(alt), x = r0, y = 0, vx = 0, vy = vc(alt); long n = (long)(T / dt); double gm = GM();
        for (long i = 0; i < n; i++) { double r = sqrt(x * x + y * y), a = gm / (r * r * r); vx -= a * x * dt; vy -= a * y * dt; x += vx * dt; y += vy * dt; }
        double rend = sqrt(x * x + y * y), ang = atan2(y, x), expect = 2 * PI_ * n * dt / T; ang -= expect; while (ang > PI_) ang -= 2 * PI_; while (ang < -PI_) ang += 2 * PI_;
        printf("EULER_ORBIT steps=%ld radius_err_ppm=%.0f angle_err_ppm=%.0f\n", n, fabs(rend - r0) / r0 * 1e6, fabs(ang) / (2 * PI_) * 1e6); return 0; }
    if (!strcmp(v, "fall") && argc >= 5) { double h = atof(argv[3]), dt = atof(argv[4]) / 1000.0, y = h, vy = 0, t = 0; while (y > 0 && t < 1e5) { vy -= gat(y) * dt; y += vy * dt; t += dt; } printf("FALL ms=%.0f\n", t * 1000); return 0; }
    if (!strcmp(v, "patch") && argc >= 5) { double lat = atof(argv[3]), lon = atof(argv[4]); if (lat < -90 || lat > 90 || lon < -180 || lon > 180) return 2; int nr = rows(); int i = (int)floor((lat + 90) / 180 * nr); if (i >= nr) i = nr - 1; int n = ring_n(i); int j = (int)floor((lon + 180) / 360 * n); if (j >= n) j = n - 1;
        double pc = S("patch_cells"); printf("PATCH planet_%d_%d ring=%d of %d local=%d %d\n", i, j, n, nr, (int)floor(((lon + 180) / 360 * n - j) * pc), (int)floor(((lat + 90) / 180 * nr - i) * pc)); return 0; }
    if (!strcmp(v, "edge") && argc >= 5) { int i = atoi(argv[3]), j = atoi(argv[4]), nr = rows(); if (i < 0 || i >= nr || j < 0 || j >= ring_n(i)) return 2; int n = ring_n(i); if (argc < 6) return 2; char d = argv[5][0];
        if (d == 'e') j = (j + 1) % n; else if (d == 'w') j = (j + n - 1) % n; else if (d == 'n' || d == 's') { int i2 = d == 'n' ? i + 1 : i - 1; if (i2 < 0 || i2 >= nr) { puts("EDGE POLE refused"); return 4; } int n2 = ring_n(i2); j = (int)floor((j + 0.5) * n2 / n); if (j >= n2) j = n2 - 1; i = i2; n = n2; } else return 2;
        printf("EDGE planet_%d_%d ring=%d\n", i, j, n); return 0; }
    if (!strcmp(v, "ship") && argc >= 4) { if (!load_ship(argv[3])) { fprintf(stderr, "gravity_op: no model %s\n", argv[3]); return 3; } double m0 = dry_g + fuel_g;
        printf("SHIP %s dry_kg=%.1f fuel_kg=%.1f wet_kg=%.1f thrust_N=%.0f twr_pad=%.3f dv_mps=%.1f\n", argv[3], dry_g / 1000, fuel_g / 1000, m0 / 1000, thrust_n, thrust_n / (m0 / 1000 * G0()), dv_of(m0, dry_g)); return 0; }
    if (!strcmp(v, "launch") && argc >= 8) { if (replay(argv[3], 0) && sh.phase != 3) { puts("REFUSED this ship is already flying"); return 4; } if (!load_ship(argv[4])) { fprintf(stderr, "gravity_op: no model %s\n", argv[4]); return 3; }
        double m0 = dry_g + fuel_g, twr = thrust_n / (m0 / 1000 * G0()); if (twr < 1.0) { printf("REFUSED cannot lift off: thrust to weight %.3f is below 1\n", twr); return 4; }
        char t[300]; snprintf(t, sizeof t, "LAUNCH | %s | %s | %s | %s | %s", argv[3], argv[4], argv[5], argv[6], argv[7]); append(t); printf("LAUNCH ok twr=%.3f\n", twr); return 0; }
    if (!strcmp(v, "orbit") && argc >= 7) { if (!replay(argv[3], 0) || sh.phase != 1) { puts("REFUSED the ship is not on the pad"); return 4; } double alt = atof(argv[4]); if (alt < S("orbit_min_alt_m")) { puts("REFUSED orbit below the minimum altitude"); return 4; }
        double need = vc(alt) + S("ascent_loss_mps"), m1 = burn_to(sh.mass_g, need); if (m1 < dry_g) { printf("REFUSED not enough fuel: need dv %.1f, ship has %.1f\n", need, dv_of(sh.mass_g, dry_g)); return 4; }
        char t[300]; snprintf(t, sizeof t, "ORBIT | %s | %s | %s | %s", argv[3], argv[4], argv[5], argv[6]); append(t); printf("ORBIT ok dv=%.1f fuel_left_kg=%.1f\n", need, (m1 - dry_g) / 1000); return 0; }
    if (!strcmp(v, "land") && argc >= 7) { if (!replay(argv[3], 0) || sh.phase != 2) { puts("REFUSED the ship is not in orbit"); return 4; } double need = vc(sh.lastalt) * S("land_dv_pct") / 100.0, m1 = burn_to(sh.mass_g, need); if (m1 < dry_g) { printf("REFUSED not enough fuel to land: need dv %.1f, ship has %.1f\n", need, dv_of(sh.mass_g, dry_g)); return 4; }
        char t[300]; snprintf(t, sizeof t, "LAND | %s | %s | %s | %s", argv[3], argv[4], argv[5], argv[6]); append(t); printf("LAND ok dv=%.1f fuel_left_kg=%.1f\n", need, (m1 - dry_g) / 1000); return 0; }
    if (!strcmp(v, "status") && argc >= 4) { if (!replay(argv[3], 0)) { puts("SHIP none"); return 0; } load_ship(sh.model); report(argv[3], argc >= 5 ? atof(argv[4]) : sh.t0); return 0; }
    fprintf(stderr, "gravity_op: bad verb or arguments\n"); return 2; }
