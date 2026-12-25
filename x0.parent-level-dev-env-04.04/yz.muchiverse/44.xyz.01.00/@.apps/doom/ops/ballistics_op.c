/* ballistics_op - the textbook MECHANICS of one shot, as a pure rules op (2026-12-24; D92: every rule is an op, numbers in RULE rows; design 16.game/GUN-REAL-PHYSICS-BULLET-POWDER-AND-SIMPLE-MACHINES-DESIGN-2026-12-22.md section 1 rows 3 to 11).
 * Scope (owner and design doc): energy, pressure, force, momentum, drag. NO propellant formulations and NO construction details live here: the charge is one number (grams) times one READ figure (joules per gram).
 * Usage: ballistics_op <rules.pdl> strike | muzzle | spin | recoil | flight <dist_m> | impact <dist_m> | lint
 *   strike -> `strike_energy_mj= threshold_mj= fires=yes|no`         E = 1/2 k x^2 (Hooke): the hammer spring is the ENERGY STORE (not one of the six simple machines); fires only if it beats the primer threshold
 *   muzzle -> `released_j= bullet_j= muzzle_mps= avg_force_n= bore_area_mm2_x100= avg_pressure_mpa= barrel_time_us=`   work-energy: 1/2 m v^2 = efficiency x charge x J/g = (average force) x (barrel length); pressure = force / bore area; constant force so mean speed = v / 2
 *   recoil -> `bullet_momentum_mns= gas_momentum_mns= gun_mps_x100= gun_j_x100=`   conservation of momentum: m_b v_b + m_gas v_gas = m_gun v_gun (the powder gas leaves the muzzle too, at gas_speed_pct of the bullet speed: FITTED)
 *   flight -> `dist_m= time_ms= v_mps= drop_mm= energy_j=`   horizontal drag only, closed form: k = rho Cd A / (2 m), v(x) = v0 exp(-k x), t = (exp(k x) - 1) / (k v0); gravity drop = g t^2 / 2 (no lift, flat fire)
 *   impact -> `dist_m= energy_j= damage_hp=`   GAME CONVENTION: hit points = energy / RULE joules_per_hp (floor)
 *   spin   -> `twist_mm= turns_per_s= spin_rad_s=`   rifling is a screw (a helix): one turn per RULE twist_mm of barrel, so turns per second = v / twist (m) and spin = 2 pi x turns (it stabilises the bullet)
 *   lint   -> checks every RULE exists and is positive, prints `lint ok rules=<n>`
 * Exit 0 ok | 2 usage or bad argument | 9 a rule is missing or not positive. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/ballistics_op.+x ops/ballistics_op.c -lm */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const char *NEED[] = { "bullet_mass_mg", "charge_mg", "powder_energy_j_per_g", "efficiency_pct", "bore_um", "barrel_mm", "gun_mass_g", "gas_speed_pct",
    "air_density_mg_m3", "drag_cd_x1000", "gravity_mm_s2", "joules_per_hp", "spring_k_n_per_m", "spring_x_mm", "primer_threshold_mj", "twist_mm", NULL };
static double rule(const char *file, const char *name, int *miss) {
    FILE *f = fopen(file, "r"); char b[256]; if (!f) { *miss = 1; return 0; }
    while (fgets(b, sizeof b, f)) { char n[96]; long long v; if (sscanf(b, "RULE | %95[^ ] | %lld", n, &v) == 2 && !strcmp(n, name)) { fclose(f); if (v <= 0) *miss = 1; return (double)v; } }
    fclose(f); *miss = 1; return 0;
}
static long long rnd(double x) { return (long long)llround(x); }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: ballistics_op <rules.pdl> strike|muzzle|recoil|flight <m>|impact <m>|lint\n"); return 2; }
    const char *rf = argv[1], *verb = argv[2];
    int miss = 0, n = 0; for (n = 0; NEED[n]; n++) { int m0 = 0; rule(rf, NEED[n], &m0); if (m0) { fprintf(stderr, "ballistics_op: rule %s missing or not positive in %s\n", NEED[n], rf); miss = 1; } }
    if (miss) return 9;
    if (!strcmp(verb, "lint")) { printf("lint ok rules=%d\n", n); return 0; }
    int z = 0;
    double m_b = rule(rf, "bullet_mass_mg", &z) / 1e6, charge_g = rule(rf, "charge_mg", &z) / 1000.0, jpg = rule(rf, "powder_energy_j_per_g", &z), eff = rule(rf, "efficiency_pct", &z) / 100.0,
           bore_m = rule(rf, "bore_um", &z) / 1e6, L = rule(rf, "barrel_mm", &z) / 1000.0, m_g = rule(rf, "gun_mass_g", &z) / 1000.0, gas_pct = rule(rf, "gas_speed_pct", &z) / 100.0,
           rho = rule(rf, "air_density_mg_m3", &z) / 1e6, cd = rule(rf, "drag_cd_x1000", &z) / 1000.0, g = rule(rf, "gravity_mm_s2", &z) / 1000.0, jhp = rule(rf, "joules_per_hp", &z);
    double area = M_PI * (bore_m / 2) * (bore_m / 2), e_rel = charge_g * jpg, e_b = e_rel * eff, v0 = sqrt(2 * e_b / m_b);
    if (!strcmp(verb, "strike")) {
        double k = rule(rf, "spring_k_n_per_m", &z), x = rule(rf, "spring_x_mm", &z) / 1000.0, th = rule(rf, "primer_threshold_mj", &z), e_mj = 0.5 * k * x * x * 1000.0;
        printf("strike_energy_mj=%lld threshold_mj=%lld fires=%s\n", rnd(e_mj), rnd(th), e_mj >= th ? "yes" : "no"); return 0;
    }
    if (!strcmp(verb, "spin")) {
        double tw = rule(rf, "twist_mm", &z) / 1000.0, tps = v0 / tw;
        printf("twist_mm=%lld turns_per_s=%lld spin_rad_s=%lld\n", rnd(tw * 1000), rnd(tps), rnd(2 * M_PI * tps)); return 0;
    }
    if (!strcmp(verb, "muzzle")) {
        double F = e_b / L, P = F / area;
        printf("released_j=%lld bullet_j=%lld muzzle_mps=%lld avg_force_n=%lld bore_area_mm2_x100=%lld avg_pressure_mpa=%lld barrel_time_us=%lld\n",
               rnd(e_rel), rnd(e_b), rnd(v0), rnd(F), rnd(area * 1e6 * 100), rnd(P / 1e6), rnd(2 * L / v0 * 1e6)); return 0;
    }
    if (!strcmp(verb, "recoil")) {
        double mg = charge_g / 1000.0, pb = m_b * v0, pg = mg * v0 * gas_pct, vg = (pb + pg) / m_g;
        printf("bullet_momentum_mns=%lld gas_momentum_mns=%lld gun_mps_x100=%lld gun_j_x100=%lld\n", rnd(pb * 1000), rnd(pg * 1000), rnd(vg * 100), rnd(0.5 * m_g * vg * vg * 100)); return 0;
    }
    if (!strcmp(verb, "flight") || !strcmp(verb, "impact")) {
        if (argc < 4) { fprintf(stderr, "ballistics_op: %s needs a distance in metres\n", verb); return 2; }
        char *end = NULL; double d = strtod(argv[3], &end); if (end == argv[3] || d < 0 || d > 5000) { fprintf(stderr, "ballistics_op: bad distance %s\n", argv[3]); return 2; }
        double k = rho * cd * area / (2 * m_b), vt = v0 * exp(-k * d), t = d == 0 ? 0 : (exp(k * d) - 1) / (k * v0), et = 0.5 * m_b * vt * vt;
        if (!strcmp(verb, "flight")) printf("dist_m=%lld time_ms=%lld v_mps=%lld drop_mm=%lld energy_j=%lld\n", rnd(d), rnd(t * 1000), rnd(vt), rnd(0.5 * g * t * t * 1000), rnd(et));
        else printf("dist_m=%lld energy_j=%lld damage_hp=%lld\n", rnd(d), rnd(et), (long long)floor(et / jhp));
        return 0;
    }
    fprintf(stderr, "ballistics_op: unknown verb %s\n", verb); return 2;
}
