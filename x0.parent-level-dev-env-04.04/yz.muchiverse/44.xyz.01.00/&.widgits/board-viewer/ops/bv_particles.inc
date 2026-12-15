/* bv_particles.inc (2026-12-14): the desk's particles (smoke, fire, sparks) for the 3D engine. PURE: a particle is a function of (emitter row, number k, time), nothing is stored, no
 * state file, no random number: the same time gives the same particles (the SAME law as the SPIN rows: the engine reads the clock, the ledger holds nothing about it).
 * The rule is the SAME as @.apps/0_the_title_screen/ops/particle_op.c (the op a person or a harness asks "what exists at t"); case bv_particles compares the two byte for byte,
 * because a rule that lives in two places needs a parity case (AGENTS.md).
 * File = the desk's particles.pdl (" | " rows, '#' comments): PKIND | kind | vx | vy | vz | gravity | life_ms | size0 | size1 | spread ; EMITTER | id | kind | x | y | z | rate | seed ;
 * PCOLOR | kind | r | g | b (0..255, the engine's own colour row; particle_op ignores it; no row = grey). x,y = the ground plane in page CELLS, z = height in levels.
 * Usage: #include "bv_particles.inc" after <stdio.h> <stdlib.h> <string.h> <stdint.h> <math.h> <ctype.h>. Limits: 16 kinds, 16 emitters, an emitter whose rate*life/1000 > 512 is skipped (a runaway file cannot flood a frame).
 * Looks only: sizes are radii in cells for the sphere the shader draws; the colour of a kind is a look. GENERIC V1 (owner: realistic smoke and fire later, by the same rows). */
#ifndef BV_PARTICLES_INC
#define BV_PARTICLES_INC
typedef struct { char kind[24]; double vx, vy, vz, g, life, s0, s1, spread; float rgb[3]; } BvPKind;
typedef struct { char id[24], kind[24]; double x, y, z; int rate, seed, ki; } BvPEmit;
typedef struct { BvPKind k[16]; int nk; BvPEmit e[16]; int ne; } BvPSet;
typedef struct { int em; long k; double x, y, z, size, alpha; float rgb[3]; } BvPart;
static char *bvp_trim(char *s) { while (*s && isspace((unsigned char)*s)) s++; char *e = s + strlen(s); while (e > s && isspace((unsigned char)e[-1])) e--; *e = 0; return s; }
static int bvp_split(char *ln, char *f[], int maxf) { int n = 0; char *p = ln; while (*p && n < maxf) { f[n++] = p; char *q = strchr(p, '|'); if (!q) break; *q = 0; p = q + 1; } for (int i = 0; i < n; i++) f[i] = bvp_trim(f[i]); return n; }
static uint32_t bvp_fnv(const char *s) { uint32_t h = 2166136261u; for (const unsigned char *p = (const unsigned char *)s; *p; p++) { h ^= *p; h *= 16777619u; } return h; }
static double bvp_jit(int seed, long k, char axis, double spread) { if (spread == 0.0) return 0.0; char b[96]; snprintf(b, sizeof b, "%d,%ld,%c", seed, k, axis); return spread * ((double)((int)(bvp_fnv(b) % 2001u) - 1000)) / 1000.0; }
/* Parse the file into s. Returns the number of usable emitters (0 = no file or none usable: the picture is exactly as before). A bad row is skipped, never fatal (a desk must still draw). */
static int bvp_load(const char *path, BvPSet *s) {
    memset(s, 0, sizeof *s); FILE *f = fopen(path, "r"); if (!f) return 0; char ln[1100];
    while (fgets(ln, sizeof ln, f)) {
        char *h = strchr(ln, '#'); if (h) *h = 0; char *t = bvp_trim(ln); if (!*t) continue; char *fl[12]; int nf = bvp_split(t, fl, 12);
        if (!strcmp(fl[0], "PKIND") && nf == 10 && s->nk < 16) { BvPKind *k = &s->k[s->nk]; memset(k, 0, sizeof *k); snprintf(k->kind, sizeof k->kind, "%.23s", fl[1]); k->rgb[0] = k->rgb[1] = k->rgb[2] = 0.6f;
            char *e; k->vx = strtod(fl[2], &e); k->vy = strtod(fl[3], &e); k->vz = strtod(fl[4], &e); k->g = strtod(fl[5], &e); k->life = strtod(fl[6], &e); k->s0 = strtod(fl[7], &e); k->s1 = strtod(fl[8], &e); k->spread = strtod(fl[9], &e); if (k->life > 0) s->nk++; }
        else if (!strcmp(fl[0], "PCOLOR") && nf == 5) { for (int i = 0; i < s->nk; i++) if (!strcmp(s->k[i].kind, fl[1])) for (int c = 0; c < 3; c++) { int v = atoi(fl[2 + c]); s->k[i].rgb[c] = (float)(v < 0 ? 0 : v > 255 ? 255 : v) / 255.0f; } }
        else if (!strcmp(fl[0], "EMITTER") && nf == 8 && s->ne < 16) { BvPEmit *e = &s->e[s->ne]; memset(e, 0, sizeof *e); snprintf(e->id, sizeof e->id, "%.23s", fl[1]); snprintf(e->kind, sizeof e->kind, "%.23s", fl[2]);
            char *x; e->x = strtod(fl[3], &x); e->y = strtod(fl[4], &x); e->z = strtod(fl[5], &x); e->rate = atoi(fl[6]); e->seed = atoi(fl[7]); e->ki = -1;
            if (e->rate >= 1) s->ne++; } }
    fclose(f);
    int ok = 0; for (int i = 0; i < s->ne; i++) { BvPEmit *e = &s->e[i]; for (int j = 0; j < s->nk; j++) if (!strcmp(s->k[j].kind, e->kind)) e->ki = j;
        if (e->ki >= 0 && (double)e->rate * s->k[e->ki].life / 1000.0 <= 512.0) { if (ok != i) s->e[ok] = *e; ok++; } }   /* keep only emitters with a known kind and a sane count */
    s->ne = ok; return ok; }
/* The live particles at t_ms (>= 0) in emitter order, k ascending, at most max. The loop starts at the first particle that can still be alive: cost follows the LIVE count, not the age of the world. */
static int bvp_eval(const BvPSet *s, double t_ms, BvPart *out, int max) {
    int n = 0; if (t_ms < 0) return 0; long tms = (long)t_ms;
    for (int i = 0; i < s->ne; i++) { const BvPEmit *e = &s->e[i]; const BvPKind *k = &s->k[e->ki];
        long k0 = 0, lf = (long)k->life + 1; if (tms > lf) { k0 = ((tms - lf) * (long)e->rate) / 1000L - 2; if (k0 < 0) k0 = 0; }
        for (long kk = k0; n < max; kk++) { long birth = (kk * 1000L) / (long)e->rate; if (birth > tms) break; long age_ms = tms - birth; if (age_ms >= (long)k->life) continue;   /* the SAME test as particle_op.c (compared with the truncated life) */
            double age = (double)age_ms / 1000.0, frac = (double)age_ms / k->life; BvPart *p = &out[n++]; p->em = i; p->k = kk;
            p->x = e->x + k->vx * age + bvp_jit(e->seed, kk, 'x', k->spread); p->y = e->y + k->vy * age + bvp_jit(e->seed, kk, 'y', k->spread);
            p->z = e->z + k->vz * age + 0.5 * k->g * age * age; p->size = k->s0 + (k->s1 - k->s0) * frac; p->alpha = 1.0 - frac; p->rgb[0] = k->rgb[0]; p->rgb[1] = k->rgb[1]; p->rgb[2] = k->rgb[2]; } }
    return n; }
#endif
