/* race_physics.c - the friend's driving model as PURE functions (2026-12-24, book races). Text-include (house rule: pure and two consumers): races_driver.c (the live daemon) and race_physics_op.c (the CLI the harness case calls) both include it.
 * Source of every formula and constant: the friend's `Iv` step (Riva.html, read by Grok job R1 and spot-checked by Claude); the numbers are RULE rows in @.apps/races/rules.pdl, the car's own numbers (top speed, 0 to 100 time, grip) are a row of cars.pdl.
 * Units: metres, seconds, radians; 1 cell = 1 m; x east, z south. yaw 0 = east, yaw grows toward south (a clockwise turn seen from above). steer +1 = LEFT (the friend's A key).
 * Simplifications, named: no side slip or drift (the friend's side-slip damping, lines 1595 to 1596), no slope, no nitro tank refill by idle beyond the three numbers, no barrier push-back. Everything else is the friend's formula. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { double x, z, yaw, v, boost, steer, rate; } RaceCar;
typedef struct { int thr, brk, steer, hb, nitro; } RaceIn;   /* steer -1 right, 0, +1 left */
typedef struct { double top_mps, acc_num, acc_s, fade, brake, coast, nitro_a, nitro_cap, lin_on, lin_off, quad_on, quad_off, hb_drag, vmin,
    steer_gain, steer_pow, steer_k, wheelbase, yawcap, grip, hb_grip, off_grip, nitro_burn, refill_hb, refill_idle, tank, ease_p, ease_r, yaw_ease, yaw_ease_hb, G, mu; } RacePar;
static double rp_rule(const char *file, const char *name, int *miss) {
    FILE *f = fopen(file, "r"); char b[256]; if (!f) { *miss = 1; return 0; }
    while (fgets(b, sizeof b, f)) { char n[96]; long long v; if (sscanf(b, "RULE | %95[^ ] | %lld", n, &v) == 2 && !strcmp(n, name)) { fclose(f); return (double)v; } }
    fclose(f); *miss = 1; return 0;
}
/* load the rules and one car row (`CAR | id | brand | name | engine | hp | top_kmh | acc_s | grip_x100 | L | W | H | colour`). Returns 0, 3 unknown car, 9 a rule is missing */
static int race_par_load(const char *rules, const char *cars, const char *car, RacePar *p) {
    int m = 0; memset(p, 0, sizeof *p);
    p->acc_num = rp_rule(rules, "drive_accel_num", &m); p->fade = rp_rule(rules, "drive_fade_x100", &m) / 100.0; p->brake = rp_rule(rules, "reverse_brake_mps2", &m);
    p->coast = rp_rule(rules, "coast_brake_mps2_x10", &m) / 10.0; p->nitro_a = rp_rule(rules, "nitro_accel_mps2", &m); p->nitro_cap = rp_rule(rules, "nitro_speed_mul_x100", &m) / 100.0;
    p->lin_on = rp_rule(rules, "drag_onroad_lin_x100", &m) / 100.0; p->lin_off = rp_rule(rules, "drag_offroad_lin_x10", &m) / 10.0;
    p->quad_on = rp_rule(rules, "drag_onroad_quad_x1e6", &m) / 1e6; p->quad_off = rp_rule(rules, "drag_offroad_quad_x1000", &m) / 1000.0;
    p->hb_drag = rp_rule(rules, "handbrake_extra_drag_x10", &m) / 10.0; p->vmin = -rp_rule(rules, "speed_floor_mps", &m);
    p->steer_gain = rp_rule(rules, "steer_gain_x100", &m) / 100.0; p->steer_pow = rp_rule(rules, "steer_speed_pow_x100", &m) / 100.0; p->steer_k = rp_rule(rules, "steer_speed_k_x10000", &m) / 1e4;
    p->wheelbase = rp_rule(rules, "yaw_wheelbase_mm", &m) / 1000.0; p->yawcap = rp_rule(rules, "yaw_rate_cap_x100", &m) / 100.0; p->hb_grip = rp_rule(rules, "handbrake_grip_mul_x100", &m) / 100.0;
    p->off_grip = rp_rule(rules, "offroad_grip_x100", &m) / 100.0; p->nitro_burn = rp_rule(rules, "nitro_burn_per_s", &m); p->refill_hb = rp_rule(rules, "nitro_refill_space_per_s", &m);
    p->refill_idle = rp_rule(rules, "nitro_refill_idle_per_s_x10", &m) / 10.0; p->tank = rp_rule(rules, "nitro_tank_full", &m);
    p->ease_p = rp_rule(rules, "steer_ease_press_x10", &m) / 10.0; p->ease_r = rp_rule(rules, "steer_ease_release_x10", &m) / 10.0;
    p->yaw_ease = rp_rule(rules, "yaw_ease_x10", &m) / 10.0; p->yaw_ease_hb = rp_rule(rules, "yaw_ease_handbrake_x10", &m) / 10.0;
    p->G = rp_rule(rules, "gravity_x100", &m) / 100.0; p->mu = rp_rule(rules, "tyre_static_mu_x100", &m) / 100.0;   /* real physics on a slope (2026-12-24): gravity along the grade and the tyre static friction that holds a parked car */
    if (m) return 9;
    FILE *f = fopen(cars, "r"); char b[400]; if (!f) return 3;
    while (fgets(b, sizeof b, f)) { char id[48]; double hp, top, acc, grip; if (strncmp(b, "CAR |", 5)) continue;
        if (sscanf(b, "CAR | %47[^ |] | %*[^|] | %*[^|] | %*[^|] | %lf | %lf | %lf | %lf", id, &hp, &top, &acc, &grip) == 5 && !strcmp(id, car)) { fclose(f); p->top_mps = top / 3.6; p->acc_s = acc; p->grip = grip / 100.0; return 0; } }
    fclose(f); return 3;
}
static double rp_sgn(double x) { return x > 0 ? 1 : x < 0 ? -1 : 0; }
static double rp_clamp(double x, double a, double b) { return x < a ? a : x > b ? b : x; }
/* one physics step of dt seconds. on_road: the car is on the asphalt (the friend's `d < 7.4` from the centre line; here the glyph under the car) */
/* grade = rise over run along the heading (+ uphill). REAL PHYSICS: gravity along the slope a = -G sin(theta), sin = grade / sqrt(1 + grade^2); a stopped car with no pedal is HELD while G sin <= mu G cos (tyre static friction), and rolls when the slope is steeper than atan(mu); the normal force scales rolling grip by cos(theta). Flat ground (grade 0) is exactly the friend's model. */
static void race_step_g(RaceCar *c, const RaceIn *in, const RacePar *p, int on_road, double dt, double grade) {
    double g = p->top_mps, u = fabs(c->v), v0 = c->v, a = 0;
    int f = in->nitro && c->boost > 0 && in->thr && c->v > 1;
    int pbr = (in->brk && c->v > 0) || (in->thr && c->v < 0);
    c->steer += ((double)in->steer - c->steer) * (1.0 - exp(-dt * (in->steer ? p->ease_p : p->ease_r)));
    c->boost = rp_clamp(c->boost + dt * (f ? -p->nitro_burn : in->hb ? p->refill_hb : p->refill_idle), 0, p->tank);
    a = pbr ? -rp_sgn(c->v) * p->brake : in->thr ? (p->acc_num / p->acc_s) * (1.0 - p->fade * rp_clamp(u / g, 0, 1)) : in->brk ? -p->coast : 0;
    a += f ? p->nitro_a : 0;
    a -= rp_sgn(c->v) * ((on_road ? p->lin_on : p->lin_off) + u * u * (on_road ? p->quad_on : p->quad_off));
    if (in->hb) a -= rp_sgn(c->v) * p->hb_drag;
    double sn = grade / sqrt(1.0 + grade * grade), cs = 1.0 / sqrt(1.0 + grade * grade), ag = -p->G * sn; int holds = fabs(ag) <= p->mu * p->G * cs;   /* gravity along the slope; the tyres hold a stopped car up to atan(mu) */
    a += ag;
    c->v = rp_clamp(c->v + a * dt, p->vmin, g * (f ? p->nitro_cap : 1.0));
    if (((!in->brk && !in->thr && holds) || in->hb) && c->v * v0 <= 0) c->v = 0;
    double grip = p->grip * (on_road ? 1.0 : p->off_grip) * cs, T = c->steer * (p->steer_gain / (1.0 + pow(u, p->steer_pow) * p->steer_k));
    double tgt = rp_clamp(tan(T) * c->v / p->wheelbase, -p->yawcap, p->yawcap) * grip * (in->hb ? p->hb_grip : 1.0);
    c->rate += (tgt - c->rate) * (1.0 - exp(-dt * (in->hb ? p->yaw_ease_hb : p->yaw_ease)));
    c->yaw -= c->rate * dt;   /* +steer is LEFT; on a map with z south a left turn DEcreases the heading angle */
    c->x += cos(c->yaw) * c->v * dt; c->z += sin(c->yaw) * c->v * dt;
}
/* flat ground: exactly the friend's model */
__attribute__((unused)) static void race_step(RaceCar *c, const RaceIn *in, const RacePar *p, int on_road, double dt) { race_step_g(c, in, p, on_road, dt, 0.0); }
