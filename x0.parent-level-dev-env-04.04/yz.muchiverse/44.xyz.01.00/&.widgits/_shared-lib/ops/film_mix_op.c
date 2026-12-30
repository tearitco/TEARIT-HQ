/* film_mix_op - the sound track from rows: narration, music beds that duck under it and swell between lines, stings, a crowd.
 *   film_mix_op <mix.pdl> <out.wav> [stem_prefix]      (stems: <prefix>.voice.wav .music.wav .crowd.wav)
 * rows: END | ms   VOICE | wav | start_ms   MUSIC | wav | start_ms | end_ms (looped)   STING | wav | start_ms   CROWD | wav
 *       LEVEL | name | dB    names: voice(-19) under(-18) swell(-8) sting(-6) crowd_under(-13) crowd_over(-3)
 * voice is the RMS of the speech in dBFS; the others are dB relative to it (RMS). 44100 Hz mono 16-bit out; inputs may be any rate, mono 16-bit.
 * Exit 0 ok, 2 bad rows or a missing file. Build: gcc -std=gnu11 -Wall -Wextra -O2 film_mix_op.c -o film_mix_op -lm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#define SR 44100
static void die(const char *m, const char *w) { fprintf(stderr, "film_mix_op: %s: %s\n", m, w); exit(2); }
static float *load(const char *path, long *n) {
    FILE *f = fopen(path, "rb"); if (!f) die("cannot open", path);
    unsigned char h[12], c[8]; uint32_t rate = 0; int ch = 0, bits = 0;
    if (fread(h, 1, 12, f) != 12 || memcmp(h, "RIFF", 4)) die("not a WAV", path);
    while (fread(c, 1, 8, f) == 8) {
        uint32_t len; memcpy(&len, c + 4, 4);
        if (!memcmp(c, "fmt ", 4)) { unsigned char m[16]; if (fread(m, 1, 16, f) != 16) die("short fmt", path); ch = m[2]; memcpy(&rate, m + 4, 4); bits = m[14]; fseek(f, (long)len - 16, SEEK_CUR); }
        else if (!memcmp(c, "data", 4)) {
            if (ch != 1 || bits != 16 || !rate) die("want mono 16-bit", path);
            long in = len / 2; int16_t *s = malloc(len); if (!s) die("memory", path); in = (long)fread(s, 2, in, f); fclose(f);
            long out = (long)((double)in * SR / rate); float *o = malloc(sizeof *o * (out + 1)); if (!o) die("memory", path);
            for (long i = 0; i < out; i++) { double p = (double)i * rate / SR; long a = (long)p; double k = p - a; long b = a + 1 < in ? a + 1 : a; o[i] = (float)((s[a] * (1 - k) + s[b] * k) / 32768.0); }
            free(s); *n = out; return o;
        } else fseek(f, len + (len & 1), SEEK_CUR);
    }
    die("no data", path); return NULL;
}
static double rms(const float *s, long n) { double a = 0; long c = 0; for (long i = 0; i < n; i++) if (fabsf(s[i]) > 0.003f) { a += (double)s[i] * s[i]; c++; } return c ? sqrt(a / c) : 1e-6; }
static double lin(double db) { return pow(10, db / 20); }
static void save(const char *path, const float *s, long n) {
    FILE *f = fopen(path, "wb"); if (!f) die("cannot write", path);
    uint32_t v; uint16_t w; fwrite("RIFF", 1, 4, f); v = 36 + n * 2; fwrite(&v, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); v = 16; fwrite(&v, 4, 1, f); w = 1; fwrite(&w, 2, 1, f); fwrite(&w, 2, 1, f); v = SR; fwrite(&v, 4, 1, f); v = SR * 2; fwrite(&v, 4, 1, f); w = 2; fwrite(&w, 2, 1, f); w = 16; fwrite(&w, 2, 1, f); fwrite("data", 1, 4, f); v = n * 2; fwrite(&v, 4, 1, f);
    for (long i = 0; i < n; i++) { float x = s[i]; if (x > 0.98f) x = 0.98f; if (x < -0.98f) x = -0.98f; int16_t q = (int16_t)lrintf(x * 32767); fwrite(&q, 2, 1, f); }
    fclose(f);
}
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: film_mix_op mix.pdl out.wav [stem_prefix]\n"); return 2; }
    FILE *f = fopen(argv[1], "r"); if (!f) die("cannot open", argv[1]);
    double lv_voice = -19, lv_under = -18, lv_swell = -8, lv_sting = -6, lv_cu = -13, lv_co = -3;
    static struct { char kind, path[1024]; long a, b; } R[256]; int n = 0; long total = 0; char l[1400];
    while (fgets(l, sizeof l, f)) {
        if (l[0] == '#' || l[0] == '\n') continue;
        char k[16], p[1024], name[24]; long a = 0, b = 0; double db;
        if (sscanf(l, "END | %ld", &a) == 1) { total = a * SR / 1000; continue; }
        if (sscanf(l, "LEVEL | %23s | %lf", name, &db) == 2) { if (!strcmp(name, "voice")) lv_voice = db; else if (!strcmp(name, "under")) lv_under = db; else if (!strcmp(name, "swell")) lv_swell = db; else if (!strcmp(name, "sting")) lv_sting = db; else if (!strcmp(name, "crowd_under")) lv_cu = db; else if (!strcmp(name, "crowd_over")) lv_co = db; else die("unknown level", name); continue; }
        int got = sscanf(l, "%15s | %1023[^|\n] | %ld | %ld", k, p, &a, &b);
        if (got < 2 || n >= 256) die("bad row", l);
        for (char *e = p + strlen(p); e > p && e[-1] == ' ';) *--e = 0;
        if (strcmp(k, "VOICE") && strcmp(k, "MUSIC") && strcmp(k, "STING") && strcmp(k, "CROWD")) die("unknown row", k);
        R[n].kind = k[0]; strcpy(R[n].path, p); R[n].a = a * SR / 1000; R[n].b = b * SR / 1000; n++;
    }
    fclose(f); if (total <= 0 || total > 900L * SR) die("no usable END row", argv[1]);
    float *voice = calloc(total, 4), *music = calloc(total, 4), *crowd = calloc(total, 4), *duck = calloc(total, 4), *mix = calloc(total, 4);
    /* narration first: it sets the reference and says where speech is */
    double vref = lin(lv_voice);
    for (int i = 0; i < n; i++) if (R[i].kind == 'V') {
        long m; float *s = load(R[i].path, &m); double g = vref / rms(s, m); float pk = 0; for (long j = 0; j < m; j++) if (fabsf(s[j]) > pk) pk = fabsf(s[j]); if (pk * g > 0.9) g = 0.9 / pk;
        for (long j = 0; j < m && R[i].a + j < total; j++) { voice[R[i].a + j] += (float)(s[j] * g); duck[R[i].a + j] = 1; }
        free(s);
    }
    /* duck envelope: full 0.15 s before a line, let go over 0.45 s after it */
    { float e = 0; for (long i = total - 1; i >= 0; i--) { e -= 1.0f / (0.15f * SR); if (duck[i] >= 1) e = 1; else if (e > duck[i]) duck[i] = e; if (e < 0) e = 0; }
      e = 0; for (long i = 0; i < total; i++) { if (duck[i] >= 1) e = 1; else { e -= 1.0f / (0.45f * SR); if (e < 0) e = 0; if (e > duck[i]) duck[i] = e; else e = duck[i]; } } }
    for (int i = 0; i < n; i++) if (R[i].kind == 'M') {
        long m; float *s = load(R[i].path, &m); if (m < SR) die("music bed shorter than a second", R[i].path);
        double g = vref / rms(s, m); long end = R[i].b < total ? R[i].b : total, fade = SR * 6 / 10;
        for (long t = R[i].a; t < end; t++) {
            long u = t - R[i].a; double edge = fmin(1.0, fmin((double)u / fade, (double)(end - t) / fade));
            double db = lv_swell + (lv_under - lv_swell) * duck[t];
            music[t] += (float)(s[u % m] * g * lin(db) * edge);
        }
        free(s);
    }
    for (int i = 0; i < n; i++) if (R[i].kind == 'S') {
        long m; float *s = load(R[i].path, &m); double g = vref / rms(s, m);
        for (long j = 0; j < m && R[i].a + j < total; j++) { long t = R[i].a + j; music[t] += (float)(s[j] * g * lin(lv_sting + (lv_under - lv_sting) * duck[t])); }
        free(s);
    }
    for (int i = 0; i < n; i++) if (R[i].kind == 'C') {
        long m; float *s = load(R[i].path, &m);
        /* one gain for the whole crowd so a roar stays louder than a murmur: its loudest second sits at the reference */
        double loud = 1e-6; for (long a = 0; a + SR <= m; a += SR / 2) { double r = 0; for (long j = 0; j < SR; j++) r += (double)s[a + j] * s[a + j]; r = sqrt(r / SR); if (r > loud) loud = r; }
        double g = vref / loud;
        for (long t = 0; t < m && t < total; t++) crowd[t] += (float)(s[t] * g * lin(lv_co + (lv_cu - lv_co) * duck[t]));
        free(s);
    }
    float peak = 0; for (long i = 0; i < total; i++) { mix[i] = voice[i] + music[i] + crowd[i]; if (fabsf(mix[i]) > peak) peak = fabsf(mix[i]); }
    for (long i = 0; i < total; i++) { float x = mix[i]; if (fabsf(x) > 0.7f) mix[i] = copysignf(0.7f + 0.25f * tanhf((fabsf(x) - 0.7f) / 0.25f), x); }
    save(argv[2], mix, total);
    if (argc > 3) { char p[1200]; snprintf(p, sizeof p, "%s.voice.wav", argv[3]); save(p, voice, total); snprintf(p, sizeof p, "%s.music.wav", argv[3]); save(p, music, total); snprintf(p, sizeof p, "%s.crowd.wav", argv[3]); save(p, crowd, total); }
    /* measured, not assumed: speech against music and crowd while someone is talking, and the music between lines */
    double v = 0, mu = 0, cr = 0, gap = 0; long nv = 0, ng = 0;
    for (long i = 0; i < total; i++) { if (duck[i] >= 1) { v += (double)voice[i] * voice[i]; mu += (double)music[i] * music[i]; cr += (double)crowd[i] * crowd[i]; nv++; } else if (duck[i] <= 0) { gap += (double)music[i] * music[i]; ng++; } }
    if (nv && ng) printf("speech: voice %.1f dB, music %.1f dB, crowd %.1f dB (music %.1f under, crowd %.1f under)\ngaps: music %.1f dB\npeak before limiter %.2f\n",
        10 * log10(v / nv + 1e-12), 10 * log10(mu / nv + 1e-12), 10 * log10(cr / nv + 1e-12), 10 * log10((v + 1e-12) / (mu + 1e-12)), 10 * log10((v + 1e-12) / (cr + 1e-12)), 10 * log10(gap / ng + 1e-12), peak);
    return 0;
}
