/* crowd_synth - a stadium crowd made from noise and many small random voices, timed by rows. No samples, no downloads.
 *   crowd_synth <rows.pdl> <out.wav>          rows: END | ms     CROWD | start_ms | dur_ms | kind | level 0..1
 * kinds: murmur cheer boo applause gasp roar drumroll. 44100 Hz mono 16-bit. Same rows give the same bytes.
 * Exit 0 ok, 2 usage or a bad row. Build: gcc -std=gnu11 -Wall -Wextra -O2 crowd_synth.c -o crowd_synth -lm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#define SR 44100
#define PI 3.14159265358979f
static float *out; static long total; static uint32_t seed = 12345;
static float rnd(void) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0f; }
static float nz(void) { return rnd() * 2 - 1; }
typedef struct { float b0, a1, a2, x1, x2, y1, y2; } BP;
static BP bandpass(float f, float q) { float w = 2 * PI * f / SR, al = sinf(w) / (2 * q), a0 = 1 + al; BP b = { al / a0, -2 * cosf(w) / a0, (1 - al) / a0, 0, 0, 0, 0 }; return b; }
static float run(BP *b, float x) { float y = b->b0 * (x - b->x2) - b->a1 * b->y1 - b->a2 * b->y2; b->x2 = b->x1; b->x1 = x; b->y2 = b->y1; b->y1 = y; return y; }
/* one person: a buzzy source through two vowel formants, pitch gliding from f0 to f1 */
static void person(long at, long len, float f0, float f1, float fa, float fb, float amp, float breath) {
    BP A = bandpass(fa, 7), B = bandpass(fb, 9); float ph = rnd(), vr = 4 + 3 * rnd(), vd = 0.01f + 0.02f * rnd();
    for (long i = 0; i < len && at + i < total; i++) {
        float k = (float)i / len, t = (float)i / SR, f = (f0 + (f1 - f0) * k) * (1 + vd * sinf(2 * PI * vr * t));
        ph += f / SR; ph -= (int)ph; float src = 2 * ph - 1 + breath * nz();
        float e = k < 0.15f ? k / 0.15f : k > 0.55f ? (1 - k) / 0.45f : 1;
        if (at + i >= 0) out[at + i] += (run(&A, src) + 0.7f * run(&B, src)) * e * amp;
    }
}
static void clap(long at, float amp) { BP b = bandpass(900 + 1600 * rnd(), 1.6f); for (long i = 0; i < 700 && at + i < total; i++) out[at + i] += run(&b, nz()) * expf(-i / 120.0f) * amp * 3; }
static void wash(long s, long n, float lo, float hi, float q, float amp, int shape) {   /* shape 0 flat with soft ends, 1 rising */
    BP b = bandpass(lo, q);
    for (long i = 0; i < n && s + i < total; i++) {
        float k = (float)i / n; if (i % 256 == 0) { BP c = bandpass(lo + (hi - lo) * k, q); b.b0 = c.b0; b.a1 = c.a1; b.a2 = c.a2; }
        float e = shape ? (k < 0.8f ? k / 0.8f : (1 - k) / 0.2f) : fminf(1, fminf(k * n / (0.4f * SR), (1 - k) * n / (0.6f * SR)));
        float wob = 0.75f + 0.25f * sinf(2 * PI * 0.7f * i / SR) * sinf(2 * PI * 0.23f * i / SR + 1);
        out[s + i] += run(&b, nz()) * e * wob * amp;
    }
}
static void cheer(long s, long n, float lv, int people) {
    wash(s, n, 900, 1500, 0.8f, 0.5f * lv, 0);
    for (int p = 0; p < people; p++) {
        long at = s + (long)(rnd() * n * 0.5f), len = (long)(SR * (0.5f + 1.6f * rnd())); if (at + len > s + n) len = s + n - at; if (len < SR / 10) continue;
        float f = 190 + 330 * rnd(); person(at, len, f, f * (1.05f + 0.35f * rnd()), 650 + 250 * rnd(), 1100 + 500 * rnd(), lv * 0.09f, 0.25f);
    }
}
static void applause(long s, long n, float lv) {
    long claps = n * 220 / SR;
    for (long c = 0; c < claps; c++) { float k = rnd(), e = fminf(1, fminf(k * 6, (1 - k) * 3)); clap(s + (long)(k * n), lv * 0.16f * e * (0.5f + rnd())); }
}
int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "usage: crowd_synth rows.pdl out.wav\n"); return 2; }
    FILE *f = fopen(argv[1], "r"); if (!f) { fprintf(stderr, "crowd_synth: no rows file\n"); return 2; }
    char l[256]; int line = 0;
    while (fgets(l, sizeof l, f)) {
        line++; if (l[0] == '#' || l[0] == '\n') continue;
        long a, d; char kind[24]; float lv;
        if (sscanf(l, "END | %ld", &a) == 1) { if (a < 1 || a > 900000 || out) goto bad; total = a * (long)SR / 1000; out = calloc(total, sizeof *out); if (!out) return 1; continue; }
        if (!out || sscanf(l, "CROWD | %ld | %ld | %23s | %f", &a, &d, kind, &lv) != 4 || a < 0 || d <= 0 || lv < 0 || lv > 1) goto bad;
        long s = a * (long)SR / 1000, n = d * (long)SR / 1000; if (s >= total) goto bad; if (s + n > total) n = total - s;
        seed = 12345u + (uint32_t)line * 7919u;
        if (!strcmp(kind, "murmur")) { wash(s, n, 300, 360, 0.9f, 0.10f * lv, 0); wash(s, n, 800, 700, 1.5f, 0.04f * lv, 0); for (long p = 0; p < d / 150; p++) { long at = s + (long)(rnd() * n); long len = SR / 8 + (long)(rnd() * SR / 4); if (at + len > s + n) continue; float fr = 110 + 140 * rnd(); person(at, len, fr, fr * 0.95f, 350 + 400 * rnd(), 900 + 700 * rnd(), lv * 0.02f, 0.4f); } }
        else if (!strcmp(kind, "cheer")) { cheer(s, n, lv, 70); applause(s, n, lv * 0.7f); }
        else if (!strcmp(kind, "roar")) { cheer(s, n, lv, 190); applause(s, n, lv); wash(s, n, 500, 900, 0.6f, 0.45f * lv, 0); }
        else if (!strcmp(kind, "applause")) applause(s, n, lv);
        else if (!strcmp(kind, "boo")) { wash(s, n, 320, 250, 2.5f, 0.3f * lv, 0); for (int p = 0; p < 55; p++) { long at = s + (long)(rnd() * n * 0.3f), len = (long)(n * (0.45f + 0.25f * rnd())); if (at + len > s + n) len = s + n - at; float fr = 95 + 110 * rnd(); person(at, len, fr, fr * 0.82f, 300 + 60 * rnd(), 620 + 120 * rnd(), lv * 0.14f, 0.15f); } }
        else if (!strcmp(kind, "gasp")) { long m = n < SR ? n : SR; wash(s, m, 500, 2600, 1.4f, 0.55f * lv, 1); for (int p = 0; p < 40; p++) { long at = s + (long)(rnd() * SR * 0.08f), len = SR / 3 + (long)(rnd() * SR / 4); if (at + len > s + n) continue; float fr = 220 + 200 * rnd(); person(at, len, fr, fr * 1.5f, 800, 1700, lv * 0.05f, 1.2f); } }
        else if (!strcmp(kind, "drumroll")) {
            BP b = bandpass(1900, 0.7f);
            long hit = SR / 26;
            for (long i = 0; i < n; i++) { float k = (float)i / n, e = expf(-(float)(i % hit) / (SR * 0.018f)); out[s + i] += run(&b, nz()) * e * lv * (0.25f + 0.9f * k) + sinf(2 * PI * 180 * i / SR) * e * lv * 0.1f * k; }
        } else goto bad;
    }
    fclose(f); if (!out) { fprintf(stderr, "crowd_synth: no END row\n"); return 2; }
    f = fopen(argv[2], "wb"); if (!f) return 1;
    unsigned char h[44] = "RIFF....WAVEfmt "; uint32_t v = 36 + total * 2; memcpy(h + 4, &v, 4); v = 16; memcpy(h + 16, &v, 4); uint16_t s1 = 1; memcpy(h + 20, &s1, 2); memcpy(h + 22, &s1, 2); v = SR; memcpy(h + 24, &v, 4); v = SR * 2; memcpy(h + 28, &v, 4); uint16_t s2 = 2; memcpy(h + 32, &s2, 2); s2 = 16; memcpy(h + 34, &s2, 2); memcpy(h + 36, "data", 4); v = total * 2; memcpy(h + 40, &v, 4);
    fwrite(h, 1, 44, f);
    for (long i = 0; i < total; i++) { int16_t x = (int16_t)lrintf(tanhf(out[i]) * 30000); fwrite(&x, 2, 1, f); }
    fclose(f); printf("%s | %ld samples\n", argv[2], total); return 0;
bad:
    fprintf(stderr, "crowd_synth: bad row, line %d\n", line); return 2;
}
