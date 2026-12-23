/* perlin_noise.c - seeded 2D PERLIN noise and fractal (fBm) noise: a PURE text-include block (2026-12-23, owner: "perlin noise"). It is the "Noise block" that HQ 08-roadmap/design-docs/GAME-BUILDING-BLOCKS-AND-TOOLS-DESIGN.md
 * section 3 designed and nothing built (the house had integer-hash scatter and a "not real Perlin" generate_map.c). No state, no rand(), no time(): the same (seed, x, y) always gives the same value, so a page or a chunk regenerates identically.
 *   double pn_perlin2(unsigned seed, double x, double y)             classic gradient noise: a UNIT gradient at every integer lattice point (its angle from a hash of seed and the point), the dot product of each of the four corners with the
 *                                                                     offset to the point, the quintic fade 6t^5 - 15t^4 + 10t^3, bilinear blend. Value 0 at every lattice point; range [-1, 1] (the raw 2D unit-gradient maximum is
 *                                                                     sqrt(2)/2, scaled by sqrt(2)).
 *   double pn_fbm2(unsigned seed, double x, double y, int octaves, double gain)   the sum of octaves (frequency x2, amplitude x gain, seed + octave) divided by the sum of the amplitudes: range [-1, 1].
 *   double pn_unit(double v)                                          [-1, 1] to [0, 1].
 * Tested by harness case terrain_relief (range, lattice zero, continuity, determinism) through the CLI op perlin_op. Consumers: terrain_relief.c (huum island relief), perlin_op.c. No header, no link: text-include (house rule: pure, 2+ consumers). */
#ifndef PERLIN_NOISE_C
#define PERLIN_NOISE_C
#include <math.h>

static inline unsigned pn_hash(unsigned seed, int xi, int yi) {
    unsigned h = seed * 0x9E3779B1u; h ^= (unsigned)xi * 0x85EBCA6Bu; h = (h << 13) | (h >> 19); h ^= (unsigned)yi * 0xC2B2AE35u;
    h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; h *= 0x846CA68Bu; h ^= h >> 16; return h;
}
static inline double pn_fade(double t) { return t * t * t * (t * (t * 6.0 - 15.0) + 10.0); }
static inline double pn_dot(unsigned seed, int xi, int yi, double dx, double dy) {      /* the gradient at lattice point (xi, yi) is a unit vector at an angle taken from the hash */
    double a = (double)(pn_hash(seed, xi, yi) & 0xFFFFu) * (6.283185307179586 / 65536.0); return cos(a) * dx + sin(a) * dy;
}
static inline double pn_perlin2(unsigned seed, double x, double y) {
    double fx = floor(x), fy = floor(y); int xi = (int)fx, yi = (int)fy; double xf = x - fx, yf = y - fy;
    double n00 = pn_dot(seed, xi, yi, xf, yf), n10 = pn_dot(seed, xi + 1, yi, xf - 1.0, yf), n01 = pn_dot(seed, xi, yi + 1, xf, yf - 1.0), n11 = pn_dot(seed, xi + 1, yi + 1, xf - 1.0, yf - 1.0);
    double u = pn_fade(xf), v = pn_fade(yf), a = n00 + (n10 - n00) * u, b = n01 + (n11 - n01) * u;
    return (a + (b - a) * v) * 1.4142135623730951;
}
static inline double pn_fbm2(unsigned seed, double x, double y, int octaves, double gain) {
    double sum = 0.0, amp = 1.0, tot = 0.0, f = 1.0; if (octaves < 1) octaves = 1;
    for (int o = 0; o < octaves; o++) { sum += amp * pn_perlin2(seed + (unsigned)o * 7919u, x * f, y * f); tot += amp; amp *= gain; f *= 2.0; }
    return tot > 0.0 ? sum / tot : 0.0;
}
static inline double pn_unit(double v) { return 0.5 + 0.5 * v; }
#endif
