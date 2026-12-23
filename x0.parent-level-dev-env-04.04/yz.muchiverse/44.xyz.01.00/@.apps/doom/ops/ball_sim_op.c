/* ball_sim_op (2026-12-23, D279): the PURE projectile simulator for the standard bullet and the blue RUBBER bullet. Deterministic: the same inputs give the same lines.
 * Real processes (named in D279): ballistic flight under gravity; an inelastic impact with a coefficient of restitution e (normal velocity reversed and scaled by e, the tangential part kept);
 * rolling on the floor once the bounce is too small to leave it (GAME CONVENTION: a constant rolling deceleration `roll`; friction in the bounce itself is ignored).
 *   ball_sim_op <map.txt> <rubber|bullet> <x> <y> <h> <dx> <dy> <dh> [key=value ...]
 *     map.txt   one char per cell, y grows SOUTH; a cell is a WALL column when its glyph is in `solid` (default W), wall_h high (default 3.0 cells); the floor is h = 0; outside the map is a wall.
 *     x y h     start, cell units (x east, y south, h up; the cell of x is floor(x))
 *     dx dy dh  direction (any length; normalised); the speed is `speed` (cells/s; defaults rubber 12, bullet 40)
 *   keys: speed g e life(ms) stop roll dt_us sample_ms wall_h solid(string)       defaults rubber: g 9.8 e 0.8 life 4000; bullet: g 0 e 0 life 3000; stop 0.4 roll 2.0 dt_us 500 sample_ms 80
 *   output (times in whole ms, positions 3 decimals):
 *     P <t> <x> <y> <h>                          a sample every sample_ms
 *     BOUNCE <t> <x> <y> <h> <surface> <speed>   surface floor | wall_x | wall_y ; speed AFTER the bounce
 *     HIT <t> <x> <y> <h> <surface> <cellx> <celly> <face>   a bullet's first hit: surface floor | wall_x | wall_y; for a wall the cell struck and the face of THAT cell that was hit (N E S W), floor: D
 *     END <t> <reason>                           rest | life | wall_hit | outside
 *   Exit: 0 ok; 2 bad usage or a number out of range; 3 map unreadable; 4 the start is inside a wall.
 *   The step is fixed (dt_us); a floor crossing inside a step is solved EXACTLY (the quadratic root), so bounce times do not depend on the step.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o ops/+x/ball_sim_op.+x ops/ball_sim_op.c -lm */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXW 256
#define MAXH 256
static char M[MAXH][MAXW + 2];
static int mw, mh;
static char SOLID[16] = "W";
static int wall_at(int cx, int cy) {
    if (cx < 0 || cy < 0 || cx >= mw || cy >= mh) return 1;
    return M[cy][cx] && strchr(SOLID, M[cy][cx]) != NULL;
}
static int num(const char *s, double *o) {
    char *e;
    double v = strtod(s, &e);
    if (e == s || *e) return 0;
    *o = v;
    return 1;
}
int main(int argc, char **argv) {
    if (argc < 9) { fprintf(stderr, "usage: ball_sim_op <map.txt> <rubber|bullet> <x> <y> <h> <dx> <dy> <dh> [key=value ...]\n"); return 2; }
    int rubber = !strcmp(argv[2], "rubber");
    if (!rubber && strcmp(argv[2], "bullet")) { fprintf(stderr, "ball_sim_op: kind must be rubber or bullet\n"); return 2; }
    double p[3], d[3];
    for (int i = 0; i < 3; i++) if (!num(argv[3 + i], &p[i]) || !num(argv[6 + i], &d[i])) return 2;
    double speed = rubber ? 12 : 40, g = rubber ? 9.8 : 0, e = rubber ? 0.8 : 0, life = rubber ? 4000 : 3000, stop = 0.4, roll = 2.0, dt_us = 500, sample = 80, wall_h = 3.0;
    for (int i = 9; i < argc; i++) {
        char *eq = strchr(argv[i], '=');
        double v;
        if (!eq) return 2;
        *eq = 0;
        if (!strcmp(argv[i], "solid")) { snprintf(SOLID, sizeof SOLID, "%s", eq + 1); continue; }
        if (!num(eq + 1, &v)) return 2;
        if (!strcmp(argv[i], "speed")) speed = v;
        else if (!strcmp(argv[i], "g")) g = v;
        else if (!strcmp(argv[i], "e")) e = v;
        else if (!strcmp(argv[i], "life")) life = v;
        else if (!strcmp(argv[i], "stop")) stop = v;
        else if (!strcmp(argv[i], "roll")) roll = v;
        else if (!strcmp(argv[i], "dt_us")) dt_us = v;
        else if (!strcmp(argv[i], "sample_ms")) sample = v;
        else if (!strcmp(argv[i], "wall_h")) wall_h = v;
        else return 2;
    }
    if (speed <= 0 || e < 0 || e > 1 || life <= 0 || dt_us < 50 || dt_us > 20000 || sample < 1 || wall_h <= 0 || g < 0 || roll < 0 || stop < 0) { fprintf(stderr, "ball_sim_op: a number is out of range\n"); return 2; }
    FILE *f = fopen(argv[1], "r");
    if (!f) return 3;
    char ln[MAXW + 8];
    while (mh < MAXH && fgets(ln, sizeof ln, f)) {
        ln[strcspn(ln, "\r\n")] = 0;
        int n = (int)strlen(ln);
        if (n > MAXW) n = MAXW;
        memcpy(M[mh], ln, (size_t)n);
        M[mh][n] = 0;
        if (n > mw) mw = n;
        mh++;
    }
    fclose(f);
    double L = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (L < 1e-9) return 2;
    double v[3] = { d[0] / L * speed, d[1] / L * speed, d[2] / L * speed };   /* x, y (south), h (up) */
    if (wall_at((int)floor(p[0]), (int)floor(p[1])) && p[2] < wall_h) return 4;
    double dt = dt_us / 1e6, t = 0, next_sample = sample;
    int rolling = 0;
    printf("P 0 %.3f %.3f %.3f\n", p[0], p[1], p[2]);
    while (t * 1000 < life) {
        double ox = p[0], oy = p[1], oh = p[2];
        double nx = ox + v[0] * dt, ny = oy + v[1] * dt, nh = rolling ? 0 : oh + v[2] * dt - 0.5 * g * dt * dt;
        if (!rolling && nh < 0) {          /* the floor, inside this step: the positive root of oh + vh s - g s^2 / 2 = 0 */
            double s;
            if (g > 1e-12) s = (v[2] + sqrt(v[2] * v[2] + 2 * g * oh)) / g;
            else s = v[2] < -1e-12 ? -oh / v[2] : dt;
            if (s < 0) s = 0;
            if (s > dt) s = dt;
            double vh = v[2] - g * s, tt = (t + s) * 1000;
            p[0] = ox + v[0] * s; p[1] = oy + v[1] * s; p[2] = 0; t += s;
            if (!rubber) { printf("HIT %.0f %.3f %.3f 0.000 floor %d %d D\nEND %.0f wall_hit\n", tt, p[0], p[1], (int)floor(p[0]), (int)floor(p[1]), tt); return 0; }
            v[2] = -vh * e;
            if (v[2] < stop) { v[2] = 0; rolling = 1; }      /* too small to leave the floor: it rolls */
            printf("BOUNCE %.0f %.3f %.3f 0.000 floor %.3f\n", tt, p[0], p[1], sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]));
            continue;
        }
        int ocx = (int)floor(ox), ocy = (int)floor(oy), ncx = (int)floor(nx), ncy = (int)floor(ny);
        if ((ncx != ocx || ncy != ocy) && wall_at(ncx, ncy) && nh < wall_h) {      /* entered a wall column: the exact time the first crossed face was reached */
            int hx = ncx != ocx, hy = ncy != ocy;
            double sx = hx && fabs(v[0]) > 1e-12 ? ((ncx > ocx ? ncx : ncx + 1) - ox) / v[0] : 1e9, sy = hy && fabs(v[1]) > 1e-12 ? ((ncy > ocy ? ncy : ncy + 1) - oy) / v[1] : 1e9;
            double s = sx < sy ? sx : sy;
            if (s < 0) s = 0;
            if (s > dt) s = dt;
            int axis_x = sx <= sy;                                 /* the axis crossed first is the one that reflects */
            const char *surf = axis_x ? "wall_x" : "wall_y";
            char face = axis_x ? (ncx > ocx ? 'W' : 'E') : (ncy > ocy ? 'N' : 'S');
            double tt = (t + s) * 1000;
            p[0] = ox + v[0] * s; p[1] = oy + v[1] * s; p[2] = rolling ? 0 : oh + v[2] * s - 0.5 * g * s * s;
            if (!rolling) v[2] -= g * s;
            t += s;
            if (!rubber) { printf("HIT %.0f %.3f %.3f %.3f %s %d %d %c\nEND %.0f wall_hit\n", tt, p[0], p[1], p[2], surf, ncx, ncy, face, tt); return 0; }
            if (axis_x) { v[0] = -v[0] * e; p[0] += v[0] > 0 ? 1e-6 : -1e-6; }
            else { v[1] = -v[1] * e; p[1] += v[1] > 0 ? 1e-6 : -1e-6; }
            printf("BOUNCE %.0f %.3f %.3f %.3f %s %.3f\n", tt, p[0], p[1], p[2], surf, sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]));
            continue;
        }
        if (nx < 0 || ny < 0 || nx >= mw || ny >= mh) { printf("END %.0f outside\n", t * 1000); return 0; }
        p[0] = nx; p[1] = ny; p[2] = nh;
        if (rolling) {                                      /* constant rolling deceleration along the direction of travel */
            double sp = sqrt(v[0] * v[0] + v[1] * v[1]), ns = sp - roll * dt;
            if (ns < stop) { printf("END %.0f rest\n", (t + dt) * 1000); return 0; }
            v[0] *= ns / sp; v[1] *= ns / sp;
        } else v[2] -= g * dt;
        t += dt;
        while (t * 1000 >= next_sample) { printf("P %.0f %.3f %.3f %.3f\n", next_sample, p[0], p[1], p[2]); next_sample += sample; }
    }
    printf("END %.0f life\n", t * 1000);
    return 0;
}
