/* plane_phys.c - the flight step of a fixed-wing plane (DOGFIGHT plan, decision D212: a HYBRID model: simple integer lift and drag now,
 * a fuller simulation later behind the same rule rows). A PURE op: one state in, one state out, no ledger (vox_op will write the VFLY rows later).
 *
 *   plane_phys <rules.pdl> step <state>      state = "alt_um vx_mms vy_mms aoa_deg fuel_units"
 *                                             prints the state after ONE step of RULE plane_dt_ms (same fields)
 *   plane_phys <rules.pdl> show              prints the rule numbers it read
 *
 * Units (integer, like the rocket): altitude and displacement in micrometres, speeds in mm/s, angle of attack in degrees, mass in kg,
 * area in dm2, air density in kg/m3 x 1000, lift and drag coefficients x 1000, forces in newtons (computed in 128-bit integers).
 * Lift  L = 1/2 rho v^2 S CL(aoa)   CL = cl_per_deg x aoa, up to stall_deg; past the stall it falls back to cl_post_stall (a crude model: the simplification is logged)
 * Drag  D = 1/2 rho v^2 S CD        CD = cd_x1000 / 1000 (constant)
 * Thrust T = thrust_N x throttle (0 or 100 percent: the throttle is a RULE, fuel burns at thrust_N / isp per second)
 * Gravity acts down; the plane cannot go below altitude 0 (the ground: vertical speed stops, horizontal speed decays with drag only).
 * Exit: 0 ok, 2 usage or bad state, 3 a rule is missing. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef struct { long dt_ms, mass_kg, thrust_N, area_dm2, rho_x1000, cl_x1000_per_deg, stall_deg, cl_post_x1000, cd_x1000, g_mms2, isp_s, burn_g_per_s_x1000; } Rules;

static int rule_get(const char *name, long *out, const char *path) {
    FILE *f = fopen(path, "r"); if (!f) return 0; char line[512]; int ok = 0;
    while (fgets(line, sizeof line, f)) {
        char *p = line; while (*p == ' ') p++; if (*p == '#' || strncmp(p, "RULE", 4)) continue;
        char key[96] = "", val[64] = ""; if (sscanf(p, "RULE | %95s | %63s", key, val) == 2 && !strcmp(key, name)) { *out = atol(val); ok = 1; break; }
    }
    fclose(f); return ok;
}

static int load(Rules *r, const char *path) {
    long *slot[] = { &r->dt_ms, &r->mass_kg, &r->thrust_N, &r->area_dm2, &r->rho_x1000, &r->cl_x1000_per_deg, &r->stall_deg, &r->cl_post_x1000, &r->cd_x1000, &r->g_mms2, &r->isp_s, &r->burn_g_per_s_x1000 };
    const char *names[] = { "plane_dt_ms", "plane_mass_kg", "plane_thrust_N", "plane_area_dm2", "air_rho_x1000", "plane_cl_x1000_per_deg", "plane_stall_deg", "plane_cl_post_x1000", "plane_cd_x1000", "veh_g_mms2", "plane_isp_s", "plane_burn_g_per_s_x1000" };
    for (int i = 0; i < 12; i++) if (!rule_get(names[i], slot[i], path)) { fprintf(stderr, "missing rule %s\n", names[i]); return 0; }
    return 1;
}

/* one step. throttle_pct is 0 or 100 (the caller decides; the op does not refuse, it burns what it is given). */
static int step(const Rules *r, long *alt_um, long *vx, long *vy, long *aoa, long *fuel, int throttle_pct) {
    if (*alt_um < 0) *alt_um = 0;
    /* air speed squared in (mm/s)^2 */
    __int128 v2 = (__int128)(*vx) * (*vx) + (__int128)(*vy) * (*vy);
    /* CL: linear up to the stall, a fixed lower value past it (x1000) */
    long aoa_c = *aoa; if (aoa_c < -10) aoa_c = -10; if (aoa_c > 45) aoa_c = 45;
    long cl = aoa_c <= r->stall_deg ? r->cl_x1000_per_deg * aoa_c : r->cl_post_x1000;
    if (cl < 0) cl = 0; /* no negative lift in this model */
    /* forces in N: q = 1/2 rho v^2 (N with v in m/s), v^2 = v2 / 1e6 -> rho_x1000 * v2 * area_dm2 / (2 * 1e6 * 1000 * 100) */
    __int128 denom = (__int128)2 * 1000000 * 1000 * 100;
    __int128 lift_N1000 = (__int128)r->rho_x1000 * v2 * r->area_dm2 * cl / 1000; /* lift x1000 * denom: keeps integers */
    __int128 drag_N1000 = (__int128)r->rho_x1000 * v2 * r->area_dm2 * r->cd_x1000 / 1000;
    long lift_N = (long)(lift_N1000 / denom), drag_N = (long)(drag_N1000 / denom);
    long thrust = 0, burn = 0;
    if (throttle_pct > 0 && *fuel > 0) { thrust = r->thrust_N; burn = r->burn_g_per_s_x1000 * r->dt_ms / 1000000; /* grams: x1000 per s times ms */ }
    if (burn < 1 && thrust > 0) burn = 1;
    if (thrust > 0 && *fuel < burn) { thrust = 0; burn = 0; }
    *fuel -= burn;
    /* direction: the thrust and drag act along the air speed direction (drag) and along the nose (thrust, nose = aoa above the flight path);
     * here the nose is along x (horizontal) plus the angle, so thrust pushes along the nose and drag opposes the flight path: a crude 2D model */
    double a_deg = (double)aoa_c * M_PI / 180.0;
    double fx = (double)thrust * cos(a_deg) - (double)drag_N * (double)(*vx) / (sqrt((double)v2) > 0 ? sqrt((double)v2) : 1.0);
    double fy = (double)thrust * sin(a_deg) + (double)lift_N * cos(a_deg) - (double)drag_N * (double)(*vy) / (sqrt((double)v2) > 0 ? sqrt((double)v2) : 1.0) - (double)r->mass_kg * (double)r->g_mms2 / 1000.0;
    /* on the ground the ground pushes back: a downward force is absorbed, so the plane does not sink into it (a simplification: no wheels, no friction) */
    if (*alt_um <= 0 && fy < 0) fy = 0.0;
    /* accelerations in mm/s^2: F (N) * 1000 / mass (kg) */
    double ax = fx * 1000.0 / (double)r->mass_kg, ay = fy * 1000.0 / (double)r->mass_kg;
    double dt = (double)r->dt_ms / 1000.0;
    double nvx = (double)(*vx) + ax * dt, nvy = (double)(*vy) + ay * dt;
    double nalt = (double)(*alt_um) + (double)(*vy) * (double)r->dt_ms; /* mm/s x ms = um */
    if (nalt < 0) { nalt = 0; if (nvy < 0) nvy = 0; if (nvx > 0) { double sp = nvx; (void)sp; } }
    *alt_um = (long)llround(nalt); *vx = (long)llround(nvx); *vy = (long)llround(nvy);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: plane_phys <rules.pdl> step <state> | show\n"); return 2; }
    Rules r; if (!load(&r, argv[1])) return 3;
    if (!strcmp(argv[2], "show")) { printf("dt_ms=%ld mass_kg=%ld thrust_N=%ld area_dm2=%ld rho_x1000=%ld cl_per_deg_x1000=%ld stall_deg=%ld cl_post_x1000=%ld cd_x1000=%ld g_mms2=%ld isp_s=%ld\n", r.dt_ms, r.mass_kg, r.thrust_N, r.area_dm2, r.rho_x1000, r.cl_x1000_per_deg, r.stall_deg, r.cl_post_x1000, r.cd_x1000, r.g_mms2, r.isp_s); return 0; }
    if (!strcmp(argv[2], "step") && argc >= 4) {
        long alt, vx, vy, aoa, fuel; int throttle = argc >= 5 ? atoi(argv[4]) : 100;
        if (sscanf(argv[3], "%ld %ld %ld %ld %ld", &alt, &vx, &vy, &aoa, &fuel) != 5) { fprintf(stderr, "bad state (want: alt_um vx_mms vy_mms aoa_deg fuel_units)\n"); return 2; }
        step(&r, &alt, &vx, &vy, &aoa, &fuel, throttle);
        printf("%ld %ld %ld %ld %ld\n", alt, vx, vy, aoa, fuel); return 0;
    }
    fprintf(stderr, "usage: plane_phys <rules.pdl> step <state> [throttle_pct] | show\n"); return 2;
}
