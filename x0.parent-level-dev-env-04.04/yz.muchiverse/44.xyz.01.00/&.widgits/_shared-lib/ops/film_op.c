/* film_op - a narrated stage film from data rows: salon pet cards, a stadium, a fake-3D duel, a score table, a crowning.
 *   film_op voice  <film.pdl>                 one WAV per SAY row with the house Kokoro (only the missing ones)
 *   film_op music  <film.pdl>                 new music beds and stings in OUT/music (music_seq + gala_synth beside this binary)
 *   film_op plan   <film.pdl>                 timeline.txt, crowd.pdl and mix.pdl in OUT (no pictures)
 *   film_op video  <film.pdl> <out.mp4> [from_ms to_ms]   silent picture, 1280x720 (ranges let a long film be rendered in pieces)
 *   film_op still  <film.pdl> <out.png> <ms>  one frame
 * HOWTO: film_op.HOWTO.md beside this file. Exit 0 ok, 2 bad rows or missing art, 1 a child program failed.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 film_op.c -o film_op $(pkg-config --cflags --libs freetype2) -lm */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <ctype.h>
#include <time.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#define W 1280
#define H 720
#define CAPY 556              /* top of the caption band */
#define PI 3.14159265358979

static void die(const char *m, const char *w) { fprintf(stderr, "film_op: %s%s%s\n", m, w ? ": " : "", w ? w : ""); exit(2); }

/* ---------------- rows ---------------- */
enum { K_TITLE, K_WALL, K_NEWS, K_PET, K_CLIP, K_BATTLE, K_TABLE, K_CROWN, K_END, NK };
static const char *KN[NK] = { "title", "wall", "news", "pet", "clip", "battle", "table", "crown", "end" };
typedef struct { char id[24], sprite[64], colour[16]; unsigned char *px; int res; int level, xp, hunger, waste, trains, feeds, cleans, passes, reuses, has; char wants[16]; } Pet;
typedef struct { char pet[24], tag[16], text[160]; } Mod;
typedef struct { int scene; char hl[32], text[400], crowd[16]; int min_ms, start, dur, wav_ms; } Say;
typedef struct { char name[24], mood[24], arg[256]; int kind, start, dur, first, n, tempo; } Scene;
static Pet P[16]; static int np;
static Mod M[64]; static int nm;
static Say S[128]; static int ns;
static Scene C[40]; static int nc;
static char base[1024] = ".", inputs[1024], outdir[1024], voicedir[1024], house[1024], voice[32] = "ff_siwis", lang[16] = "en-gb";
static char mooddir[1100];
static int fps = 24, total;
static struct { char w[32]; long t; } rounds[64]; static int nrounds; static char fa[24], fb[24];

static char *trim(char *s) { while (*s == ' ' || *s == '\t') s++; char *e = s + strlen(s); while (e > s && isspace((unsigned char)e[-1])) *--e = 0; return s; }
static int split(char *l, char **f, int max) { int n = 0; while (n < max) { f[n++] = l; char *b = strchr(l, '|'); if (!b) break; *b = 0; l = b + 1; } for (int i = 0; i < n; i++) f[i] = trim(f[i]); return n; }
static void path_of(char *o, size_t cap, const char *p) { if (p[0] == '/') snprintf(o, cap, "%s", p); else snprintf(o, cap, "%s/%s", base, p); }
static Pet *pet(const char *id) { for (int i = 0; i < np; i++) if (!strcmp(P[i].id, id)) return &P[i]; return NULL; }

static unsigned char *load_sprite(const char *path, int *res) {
    FILE *f = fopen(path, "r"); if (!f) die("cannot open sprite", path);
    char l[256]; int n = 0, r = 0; unsigned char *px = NULL;
    while (fgets(l, sizeof l, f)) {
        int a, b, c, d;
        if (l[0] == '#') { sscanf(l, "# resolution=%d", &r); continue; }
        if (sscanf(l, "%d,%d,%d,%d", &a, &b, &c, &d) != 4) continue;
        if (!px) { if (r < 1 || r > 512) die("sprite has no resolution", path); px = calloc((size_t)r * r, 4); }
        if (n >= r * r) die("sprite too long", path);
        unsigned char *p = px + 4 * n++; p[0] = a; p[1] = b; p[2] = c; p[3] = d;
    }
    fclose(f); if (!px || n != r * r) die("sprite is short", path);
    *res = r; return px;
}
static int mood_tempo(const char *mood) {
    char path[1200], l[512], *f[12]; snprintf(path, sizeof path, "%s/mood.pdl", mooddir); FILE *fp = fopen(path, "r"); int t = 100;
    if (!fp) die("no mood.pdl", path);
    while (fgets(l, sizeof l, fp)) { char *s = trim(l); if (*s == '#') continue; if (split(s, f, 12) >= 9 && !strcmp(f[0], "MOOD") && !strcmp(f[1], mood)) t = atoi(f[4]); }
    fclose(fp); return t;
}
static void read_battles(const char *path) {
    FILE *f = fopen(path, "r"); if (!f) die("cannot open battles", path); char l[256], *x[6];
    while (fgets(l, sizeof l, f) && nrounds < 64) {
        if (split(trim(l), x, 6) < 4) continue;
        rounds[nrounds].t = atol(x[0]); snprintf(fa, sizeof fa, "%s", x[1]); snprintf(fb, sizeof fb, "%s", x[2]); snprintf(rounds[nrounds].w, 32, "%s", x[3]); nrounds++;
    }
    fclose(f);
}
static void read_film(const char *path) {
    FILE *f = fopen(path, "r"); if (!f) die("cannot open film", path);
    snprintf(base, sizeof base, "%s", path); char *sl = strrchr(base, '/'); if (sl) *sl = 0; else strcpy(base, ".");
    char l[1024], *x[20]; int line = 0;
    while (fgets(l, sizeof l, f)) {
        line++; char *s = trim(l); if (*s == '#' || !*s) continue;
        int n = split(s, x, 20); char num[16]; snprintf(num, sizeof num, "%d", line);
        if (!strcmp(x[0], "INPUTS") && n > 1) path_of(inputs, sizeof inputs, x[1]);
        else if (!strcmp(x[0], "OUT") && n > 1) path_of(outdir, sizeof outdir, x[1]);
        else if (!strcmp(x[0], "HOUSE") && n > 1) { path_of(house, sizeof house, x[1]); snprintf(mooddir, sizeof mooddir, "%s/&.widgits/music-daemon/gala", house); }
        else if (!strcmp(x[0], "VOICE") && n > 2) { snprintf(voice, sizeof voice, "%s", x[1]); snprintf(lang, sizeof lang, "%s", x[2]); }
        else if (!strcmp(x[0], "FPS") && n > 1) fps = atoi(x[1]);
        else if (!strcmp(x[0], "ART") && n > 3) {
            if (np >= 16) die("too many ART rows", num);
            Pet *p = &P[np++]; snprintf(p->id, sizeof p->id, "%s", x[1]); snprintf(p->sprite, sizeof p->sprite, "%s", x[2]); snprintf(p->colour, sizeof p->colour, "%s", x[3]);
        } else if (!strcmp(x[0], "PET") && n >= 13) {
            Pet *p = pet(x[1]); if (!p) die("PET row for a pet with no ART row, line", num);
            if (strcmp(p->sprite, x[2])) die("PET sprite is not the ART sprite, line", num);
            p->level = atoi(x[3]); p->xp = atoi(x[4]); p->hunger = atoi(x[5]); p->waste = atoi(x[6]); snprintf(p->wants, sizeof p->wants, "%s", x[7]);
            p->trains = atoi(x[8]); p->feeds = atoi(x[9]); p->cleans = atoi(x[10]); p->passes = atoi(x[11]); p->reuses = atoi(x[12]); p->has = 1;
        } else if (!strcmp(x[0], "MOD") && n > 3) { if (nm >= 64) die("too many MOD rows", num); snprintf(M[nm].pet, 24, "%s", x[1]); snprintf(M[nm].tag, 16, "%s", x[2]); snprintf(M[nm].text, 160, "%s", x[3]); nm++; }
        else if (!strcmp(x[0], "SCENE") && n > 3) {
            if (nc >= 40) die("too many scenes", num);
            Scene *c = &C[nc++]; snprintf(c->name, 24, "%s", x[1]); c->kind = -1; for (int i = 0; i < NK; i++) if (!strcmp(KN[i], x[2])) c->kind = i;
            if (c->kind < 0) die("unknown scene kind", x[2]);
            snprintf(c->mood, 24, "%s", x[3]); snprintf(c->arg, 256, "%s", n > 4 ? x[4] : ""); c->first = ns; c->n = 0;
        } else if (!strcmp(x[0], "SAY") && n > 2) {
            if (!nc || ns >= 128) die("SAY with no SCENE, line", num);
            Say *y = &S[ns++]; y->scene = nc - 1; snprintf(y->hl, 32, "%s", x[1]); snprintf(y->text, 400, "%s", x[2]); snprintf(y->crowd, 16, "%s", n > 3 ? x[3] : "-"); y->min_ms = n > 4 ? atoi(x[4]) : 0; C[nc - 1].n++;
        } else die("unknown row, line", num);
    }
    fclose(f);
    if (!*inputs || !*outdir || !*house || !nc) die("film needs INPUTS, OUT, HOUSE and SCENE rows", NULL);
    snprintf(voicedir, sizeof voicedir, "%s/voice", outdir);
    for (int i = 0; i < np; i++) {
        char p[1200]; if (strstr(P[i].sprite, "teru_")) snprintf(p, sizeof p, "%s/sprites/%s/001/sprite.csv", inputs, P[i].sprite); else snprintf(p, sizeof p, "%s/sprites/%s/sprite.csv", inputs, P[i].sprite);
        P[i].px = load_sprite(p, &P[i].res);
    }
    for (int i = 0; i < nc; i++) if (C[i].kind == K_PET && (!pet(C[i].arg) || !pet(C[i].arg)->has)) die("pet scene without PET row", C[i].arg);
    char bp[1200]; snprintf(bp, sizeof bp, "%s/battles.ledger", inputs); read_battles(bp);
}

/* ---------------- time ---------------- */
static int wav_ms(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) return -1;
    unsigned char h[12], c[8]; uint32_t rate = 0; int ch = 1, bits = 16, ms = -1;
    if (fread(h, 1, 12, f) == 12 && !memcmp(h, "RIFF", 4)) while (fread(c, 1, 8, f) == 8) {
        uint32_t len = c[4] | c[5] << 8 | c[6] << 16 | (uint32_t)c[7] << 24;
        if (!memcmp(c, "fmt ", 4)) { unsigned char m[16]; if (fread(m, 1, 16, f) != 16) break; ch = m[2]; rate = m[4] | m[5] << 8 | m[6] << 16; bits = m[14]; fseek(f, (long)len - 16, SEEK_CUR); }
        else if (!memcmp(c, "data", 4)) { if (rate) ms = (int)((double)len / (rate * ch * bits / 8) * 1000); break; }
        else fseek(f, len + (len & 1), SEEK_CUR);
    }
    fclose(f); return ms;
}
static void say_path(char *o, size_t cap, int i) { snprintf(o, cap, "%s/say_%03d.wav", voicedir, i); }
static void timeline(void) {
    int t = 0;
    for (int i = 0; i < nc; i++) {
        Scene *c = &C[i]; c->start = t; c->tempo = mood_tempo(c->mood); t += c->kind == K_TITLE ? 1500 : 450;
        for (int k = c->first; k < c->first + c->n; k++) {
            char p[1200]; say_path(p, sizeof p, k); int ms = wav_ms(p);
            if (ms < 0) die("no voice for a SAY row (run: film_op voice)", p);
            S[k].wav_ms = ms; S[k].start = t; S[k].dur = ms + 220; if (S[k].dur < S[k].min_ms) S[k].dur = S[k].min_ms; t += S[k].dur;
        }
        t += c->kind == K_CROWN || c->kind == K_END ? 2800 : 300;
        c->dur = t - c->start;
    }
    total = t;
}

/* ---------------- pixels ---------------- */
static unsigned char *cv;                      /* W*H*3 */
static void px(int x, int y, int r, int g, int b, int a) {
    if (x < 0 || y < 0 || x >= W || y >= H || a <= 0) return; if (a > 255) a = 255;
    unsigned char *p = cv + 3 * (y * W + x);
    p[0] += (r - p[0]) * a / 255; p[1] += (g - p[1]) * a / 255; p[2] += (b - p[2]) * a / 255;
}
static void add(int x, int y, int r, int g, int b) {
    if (x < 0 || y < 0 || x >= W || y >= H) return; unsigned char *p = cv + 3 * (y * W + x);
    int v = p[0] + r; p[0] = v > 255 ? 255 : v; v = p[1] + g; p[1] = v > 255 ? 255 : v; v = p[2] + b; p[2] = v > 255 ? 255 : v;
}
static void rect(int x, int y, int w, int h, uint32_t c, int a) {
    int x1 = x + w, y1 = y + h; if (x < 0) x = 0; if (y < 0) y = 0; if (x1 > W) x1 = W; if (y1 > H) y1 = H;
    for (int j = y; j < y1; j++) for (int i = x; i < x1; i++) px(i, j, c >> 16 & 255, c >> 8 & 255, c & 255, a);
}
static uint32_t mixc(uint32_t a, uint32_t b, double k) { if (k < 0) k = 0; if (k > 1) k = 1; int r = 0; for (int s = 0; s < 24; s += 8) r |= (int)((a >> s & 255) * (1 - k) + (b >> s & 255) * k) << s; return r; }
static void vgrad(int x, int y, int w, int h, uint32_t a, uint32_t b) { for (int j = 0; j < h; j++) rect(x, y + j, w, 1, mixc(a, b, (double)j / h), 255); }
static void ellipse(double cx, double cy, double rx, double ry, uint32_t c, int a) {
    if (rx < 1 || ry < 1) return;
    for (int y = (int)(cy - ry); y <= (int)(cy + ry); y++) for (int x = (int)(cx - rx); x <= (int)(cx + rx); x++) {
        double d = (x - cx) * (x - cx) / (rx * rx) + (y - cy) * (y - cy) / (ry * ry); if (d <= 1) px(x, y, c >> 16 & 255, c >> 8 & 255, c & 255, a);
    }
}
static void line(double x0, double y0, double x1, double y1, double th, uint32_t c, int a) {
    double dx = x1 - x0, dy = y1 - y0, len = sqrt(dx * dx + dy * dy); int n = (int)len + 1;
    for (int i = 0; i <= n; i++) { double x = x0 + dx * i / n, y = y0 + dy * i / n; if (th <= 1.5) px((int)x, (int)y, c >> 16 & 255, c >> 8 & 255, c & 255, a); else ellipse(x, y, th / 2, th / 2, c, a); }
}
static void star(double x, double y, double r, int a) {        /* a sparkle */
    for (int i = 0; i < (int)r; i++) { int k = (int)(a * (1 - i / r)); px(x + i, y, 255, 244, 190, k); px(x - i, y, 255, 244, 190, k); px(x, y + i, 255, 244, 190, k); px(x, y - i, 255, 244, 190, k); }
    ellipse(x, y, 2, 2, 0xffffff, a);
}
static unsigned hash(unsigned x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ x >> 16; }
static double ease(double k) { return k < 0 ? 0 : k > 1 ? 1 : k * k * (3 - 2 * k); }
#define GOLD 0xc9a227
#define OX 0x5b1a2a
#define IV 0xf5efe0
#define INK 0x1f2a44

/* ---------------- text ---------------- */
static FT_Library ft; static FT_Face face[4];
enum { F_REG, F_ITA, F_BOLD, F_SCRIPT };
static void fonts(void) {
    static const char *f[4] = { "P052-Roman", "P052-Italic", "P052-Bold", "Z003-MediumItalic" };
    if (FT_Init_FreeType(&ft)) die("freetype", NULL);
    for (int i = 0; i < 4; i++) { char p[256]; snprintf(p, sizeof p, "/usr/share/fonts/opentype/urw-base35/%s.otf", f[i]); if (FT_New_Face(ft, p, 0, &face[i])) die("no font", p); }
}
static int utf(const char **s) { const unsigned char *p = (const unsigned char *)*s; int c = *p++; if (c >= 0xc0) { int n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : 1; c &= 0x3f >> n; while (n-- && (*p & 0xc0) == 0x80) c = c << 6 | (*p++ & 0x3f); } *s = (const char *)p; return c; }
static int twidth(int f, int sz, const char *s) { FT_Set_Pixel_Sizes(face[f], 0, sz); int w = 0; while (*s) if (!FT_Load_Char(face[f], utf(&s), FT_LOAD_DEFAULT)) w += face[f]->glyph->advance.x >> 6; return w; }
/* y = baseline; align 0 left 1 centre 2 right */
static void text(int f, int sz, int x, int y, uint32_t c, const char *s, int align) {
    if (align) { int w = twidth(f, sz, s); x -= align == 1 ? w / 2 : w; }
    FT_Set_Pixel_Sizes(face[f], 0, sz);
    while (*s) {
        if (FT_Load_Char(face[f], utf(&s), FT_LOAD_RENDER)) continue;
        FT_GlyphSlot g = face[f]->glyph;
        for (unsigned j = 0; j < g->bitmap.rows; j++) for (unsigned i = 0; i < g->bitmap.width; i++)
            px(x + g->bitmap_left + i, y - g->bitmap_top + j, c >> 16 & 255, c >> 8 & 255, c & 255, g->bitmap.buffer[j * g->bitmap.pitch + i]);
        x += g->advance.x >> 6;
    }
}
static int wrap(int f, int sz, int maxw, const char *s, char out[][256], int maxl) {
    int n = 0; char cur[256] = ""; char buf[512]; snprintf(buf, sizeof buf, "%s", s);
    for (char *w = strtok(buf, " "); w; w = strtok(NULL, " ")) {
        char t[256]; snprintf(t, sizeof t, "%s%s%s", cur, *cur ? " " : "", w);
        if (*cur && twidth(f, sz, t) > maxw) { if (n < maxl) strcpy(out[n++], cur); snprintf(cur, sizeof cur, "%s", w); } else strcpy(cur, t);
    }
    if (*cur && n < maxl) strcpy(out[n++], cur);
    return n;
}
/* ---------------- sprites ---------------- */
/* feet at (cx, fy); h = drawn height of the whole sprite cell; white 0..255 flashes it */
static void sprite(const unsigned char *s, int res, double cx, double fy, double h, int flip, int white, int alpha, double sx, double sy) {
    double w = h * sx, hh = h * sy; if (w < 2 || hh < 2) return;
    int x0 = (int)(cx - w / 2), y0 = (int)(fy - hh);
    for (int j = 0; j < (int)hh; j++) for (int i = 0; i < (int)w; i++) {
        int u = (int)(i * res / w), v = (int)(j * res / hh); if (flip) u = res - 1 - u;
        const unsigned char *q = s + 4 * (v * res + u); if (q[3] < 2) continue;
        int r = q[0], g = q[1], b = q[2]; if (white) { r += (255 - r) * white / 255; g += (255 - g) * white / 255; b += (255 - b) * white / 255; }
        px(x0 + i, y0 + j, r, g, b, q[3] * alpha / 255);
    }
}
static Pet mime; static unsigned char *crown_dummy;

/* ---------------- shared scenery ---------------- */
static void gilt_frame(int x, int y, int w, int h, int th) {
    for (int i = 0; i < th; i++) {
        double k = (double)i / th; uint32_t c = mixc(mixc(0x7a5a10, 0xfff1a8, sin(k * PI)), 0x8c6a14, k * k);
        rect(x + i, y + i, w - 2 * i, 1, c, 255); rect(x + i, y + h - 1 - i, w - 2 * i, 1, c, 255); rect(x + i, y + i, 1, h - 2 * i, c, 255); rect(x + w - 1 - i, y + i, 1, h - 2 * i, c, 255);
    }
}
static void whiplash(int x, int y, int dx, int dy) {
    double px_ = 0, py = 0;
    for (int i = 0; i <= 60; i++) { double k = i / 60.0, a = 86 * k, b = 20 * sin(k * PI * 1.6) + 44 * (1 - k) * (1 - k); if (i) line(x + dx * px_, y + dy * py, x + dx * a, y + dy * b, 3, GOLD, 255); px_ = a; py = b; }
    ellipse(x + dx * 86, y + dy * (20 * sin(PI * 1.6)), 5, 5, GOLD, 255);
}
static void salon(const char *title) {
    for (int y = 0; y < CAPY; y++) for (int x = 0; x < W; x++) {
        double d = hypot((x - 640) / 760.0, (y - 180) / 470.0); uint32_t c = d < .7 ? mixc(0x7b2a3f, OX, d / .7) : mixc(OX, 0x2a0b14, (d - .7) / .5);
        unsigned char *p = cv + 3 * (y * W + x); p[0] = c >> 16; p[1] = c >> 8; p[2] = c;
    }
    vgrad(28, 14, W - 56, CAPY - 26, 0xfffaee, 0xe9dcbc);
    gilt_frame(20, 6, W - 40, CAPY - 10, 11); gilt_frame(38, 24, W - 76, CAPY - 46, 3);
    whiplash(46, 32, 1, 1); whiplash(W - 46, 32, -1, 1); whiplash(46, CAPY - 30, 1, -1); whiplash(W - 46, CAPY - 30, -1, -1);
    if (title && *title) { text(F_SCRIPT, 50, 640, 76, OX, title, 1); int w = twidth(F_SCRIPT, 50, title) / 2 + 40; rect(640 - w, 88, 2 * w, 2, GOLD, 255); rect(640 - w, 93, 2 * w, 1, GOLD, 255); }
}
static void crowd(int t, double excite, double shift, int horizon) {       /* stands: rows of little heads that bob */
    for (int row = 0; row < 6; row++) {
        int y = horizon - 118 + row * 22; uint32_t tier = mixc(0x141022, 0x2a2038, row / 6.0);
        rect(0, y + 8, W, 24, tier, 255); rect(0, y + 30, W, 2, 0x8c6a14, 150);
        for (int i = -4; i < 64; i++) {
            unsigned h = hash(row * 977 + i + 5000); double x = i * 22 + (row % 2) * 11 + (h % 7) + shift * (0.4 + row * 0.12);
            double bob = fabs(sin(t / (170.0 + h % 90) + h % 31)) * (2 + excite * 9);
            static const uint32_t col[7] = { 0x9a5468, 0x5f7a9a, 0xb89a5a, 0x6f8c6a, 0x8a6aa0, 0xc07850, 0xa8a8b8 };
            uint32_t c = mixc(0x120c1e, col[(h >> 3) % 7], 0.35 + row * 0.09);
            ellipse(x, y + 20 - bob, 8, 10, c, 255); ellipse(x, y + 8 - bob, 5.5, 5.5, mixc(0x120c1e, 0xe8c0a0, 0.3 + row * 0.1), 255);
            if (excite > 0.5 && h % 4 == 0) { line(x - 6, y + 16 - bob, x - 12, y + 2 - bob * 1.6, 3, c, 255); line(x + 6, y + 16 - bob, x + 12, y + 2 - bob * 1.6, 3, c, 255); }
            if (excite > 0.6 && h % 23 == 0 && (t / 90 + h) % 7 == 0) star(x, y - bob, 9, 230);
        }
    }
}
static void beam(double ox, double oy, double ang, double spread, uint32_t c, double power) {
    for (int y = (int)oy; y < CAPY; y += 1) {
        double d = y - oy, cx = ox + tan(ang) * d, half = 6 + d * spread;
        for (int x = (int)(cx - half); x <= (int)(cx + half); x++) { double k = power * (1 - fabs(x - cx) / half) * (1 - d / 900.0); if (k > 0) add(x, y, (c >> 16 & 255) * k, (c >> 8 & 255) * k, (c & 255) * k); }
    }
}
static double beat_pulse(int since, int tempo) { double b = since * tempo / 60000.0, fr = b - floor(b); return exp(-fr * 5); }
static void lights(int t, int since, int tempo, double power) {
    static const uint32_t col[5] = { 0xff4060, 0x40a0ff, 0xffd040, 0x60ff90, 0xc060ff };
    int beat = (int)(since * tempo / 60000.0); double p = beat_pulse(since, tempo);
    for (int i = 0; i < 4; i++) beam(150 + i * 327, -10, sin(t / (900.0 + i * 130) + i * 1.9) * 0.55, 0.11, col[(beat + i) % 5], power * (0.22 + 0.2 * p));
    for (int i = 0; i < 16; i++) { uint32_t c = col[(beat + i) % 5]; ellipse(40 + i * 80, 12, 7, 7, 0x333040, 255); ellipse(40 + i * 80, 12, 4 + 3 * p, 4 + 3 * p, c, 255); }
}
static void stadium(int t, double excite, int horizon) {
    vgrad(0, 0, W, horizon, 0x070512, 0x221a3c);
    for (int i = 0; i < 60; i++) { unsigned h = hash(i + 77); px(h % W, h / W % (horizon > 130 ? horizon - 120 : 1), 255, 245, 210, 120 + (int)(100 * sin(t / 300.0 + i))); }
    crowd(t, excite, 0, horizon);
    vgrad(0, horizon, W, CAPY - horizon, 0x4a2a20, 0x1c0e10);
    for (int i = -8; i <= 8; i++) line(640 + i * 60, horizon, 640 + i * 190, CAPY, 1, GOLD, 70);
    rect(0, horizon - 3, W, 5, GOLD, 255);
}
static void dust(int t, int n) {
    for (int i = 0; i < n; i++) {
        unsigned h = hash(i * 13 + 3); double x = fmod(h % W + t * (0.006 + (h >> 12) % 10 * 0.001) + 20 * sin(t / 900.0 + i), W), y = fmod(h / W % CAPY + CAPY - fmod(t * (0.008 + (h >> 20) % 7 * 0.002), CAPY), CAPY);
        int a = 60 + (int)(130 * fabs(sin(t / 380.0 + i)));
        if (i % 11 == 0) star(x, y, 7, a); else ellipse(x, y, 1.8, 1.8, 0xe8c050, a);
    }
}
static void confetti(int u, int n) {
    static const uint32_t col[6] = { 0xff505a, 0xffc828, 0x46dc78, 0x46aaff, 0xdc6eff, 0xffffff };
    double s = u / 1000.0;
    for (int k = 0; k < n; k++) {
        unsigned h = hash(k * 31 + 9), h2 = hash(h);
        double y = -(double)(h2 % 900) + s * (130 + h % 110), x = h % W + sin(s * 3 + k) * 22;
        if (y > CAPY) y = -20 + fmod(y - CAPY, CAPY);
        if (y < -10) continue;
        int w = 3 + (int)(7 * fabs(sin(s * 7 + k))); rect((int)x, (int)y, w, 8, col[h % 6], 235);
    }
}

/* ---------------- highlight boxes ---------------- */
static struct { char key[32]; int x, y, w, h; } B[48]; static int nb;
static void box(const char *key, int x, int y, int w, int h) { if (nb < 48) { snprintf(B[nb].key, 32, "%s", key); B[nb].x = x; B[nb].y = y; B[nb].w = w; B[nb].h = h; nb++; } }
static void highlight(const char *key, int u, int dur) {
    for (int i = 0; i < nb; i++) if (!strcmp(B[i].key, key)) {
        double in = ease(u / 260.0) * ease((dur - u) / 200.0), pulse = 0.75 + 0.25 * sin(u / 160.0);
        int grow = (int)(18 * (1 - ease(u / 300.0)));
        int x = B[i].x - 6 - grow, y = B[i].y - 6 - grow, w = B[i].w + 12 + 2 * grow, h = B[i].h + 12 + 2 * grow;
        for (int k = 0; k < 12; k++) { int a = (int)(in * pulse * (k < 4 ? 255 : 150 * (1 - (k - 4) / 8.0)));
            uint32_t c = k < 4 ? mixc(0xffe680, GOLD, k / 4.0) : 0xffcc30;
            int X = x - k, Y = y - k, Wd = w + 2 * k, Hd = h + 2 * k;
            rect(X, Y, Wd, 1, c, a); rect(X, Y + Hd - 1, Wd, 1, c, a); rect(X, Y + 1, 1, Hd - 2, c, a); rect(X + Wd - 1, Y + 1, 1, Hd - 2, c, a); }
        double per = 2.0 * (w + h);
        for (int k = 0; k < 7; k++) { double d = fmod(u * 0.42 + k * per / 7, per), sx, sy;
            if (d < w) { sx = x + d; sy = y; } else if (d < w + h) { sx = x + w; sy = y + d - w; } else if (d < 2 * w + h) { sx = x + w - (d - w - h); sy = y + h; } else { sx = x; sy = y + h - (d - 2 * w - h); }
            star(sx, sy, 8 + 8 * fabs(sin(u / 110.0 + k)), (int)(255 * in)); }
    }
}

/* ---------------- the pictures ---------------- */
static const char *cap_first(const char *s) { static char b[8][32]; static int k; k = (k + 1) % 8; snprintf(b[k], 32, "%s", s); b[k][0] = toupper((unsigned char)b[k][0]); return b[k]; }
static uint32_t accent(const Pet *p) {
    static const struct { const char *n; uint32_t c; } t[] = { {"red",0xc8553d},{"yellow",0xd9a92b},{"blue",0x4f93ad},{"tan",0xa06a3c},{"black",0x2a2433},{"white",0x9a9fb0},{"purple",0x7b57a6},{"brown",0x8a5a32},{"green",0x5f8f4b} };
    for (int i = 0; i < 9; i++) if (!strcmp(t[i].n, p->colour)) return t[i].c;
    return GOLD;
}
static void portrait(const Pet *p, int cx, int cy, int rx, int ry, int t) {
    ellipse(cx, cy, rx + 12, ry + 12, 0x7a5a10, 255); ellipse(cx, cy, rx + 9, ry + 9, 0xf0d878, 255); ellipse(cx, cy, rx + 4, ry + 4, GOLD, 255);
    for (int y = -ry; y <= ry; y++) { double k = sqrt(1 - (double)y * y / ((double)ry * ry)) * rx; uint32_t c = mixc(0xffffff, accent(p), (y + ry) / (2.0 * ry) * 1.1); rect(cx - (int)k, cy + y, 2 * (int)k, 1, c, 255); }
    ellipse(cx, cy + ry * 0.56, rx * 0.5, ry * 0.07, 0x20101a, 90);
    double br = 1 + 0.018 * sin(t / 330.0);
    sprite(p->px, p->res, cx, cy + ry * 0.66, (rx < ry ? rx : ry) * 1.75, 0, 0, 255, 1, br);
}
static void bar(int x, int y, int w, int v, uint32_t c) { rect(x, y, w, 18, 0xd8c9a4, 255); rect(x, y, w * (v > 100 ? 100 : v) / 100, 18, c, 255); gilt_frame(x - 2, y - 2, w + 4, 22, 2); }
typedef struct { char what[64], when[16]; } Last;
static int last_rows(const char *id, Last *o, int max) {
    char path[1200], l[256], *f[6]; snprintf(path, sizeof path, "%s/%s.ledger", inputs, id); FILE *fp = fopen(path, "r"); if (!fp) die("no ledger", path);
    Last ring[8]; int n = 0;
    while (fgets(l, sizeof l, fp)) {
        if (split(trim(l), f, 6) < 3 || !strcmp(f[2], "tick")) continue;
        time_t tt = atol(f[0]); struct tm *tm = localtime(&tt);
        snprintf(ring[n % 8].what, 64, "%s by %s", !strcmp(f[2], "train") ? "Trained" : !strcmp(f[2], "feed") ? "Fed" : !strcmp(f[2], "clean") ? "Cleaned" : !strcmp(f[2], "pass") ? "Passed a lesson" : !strcmp(f[2], "fail") ? "Failed a lesson" : !strcmp(f[2], "reuse") ? "Reused a lesson" : f[2], f[1]);
        strftime(ring[n % 8].when, 16, "%H:%M", tm); n++;
    }
    fclose(fp);
    int k = n < max ? n : max; for (int i = 0; i < k; i++) o[i] = ring[(n - 1 - i) % 8]; return k;
}
static void pet_scene(const Scene *c, int t) {
    Pet *p = pet(c->arg); char b[200];
    salon(cap_first(p->id));
    portrait(p, 220, 270, 128, 154, t); box("portrait", 80, 104, 280, 332);
    snprintf(b, sizeof b, "Level %d   \xc2\xb7   %d XP", p->level, p->xp); text(F_BOLD, 31, 220, 474, OX, b, 1); box("level", 62, 440, 316, 46);
    /* needs */
    text(F_BOLD, 26, 420, 134, OX, "Needs", 0);
    snprintf(b, sizeof b, "Hunger %d / 100", p->hunger); text(F_REG, 24, 420, 172, INK, b, 0); bar(640, 155, 230, p->hunger, 0xb5541f);
    snprintf(b, sizeof b, "Mess %d / 100", p->waste); text(F_REG, 24, 420, 208, INK, b, 0); bar(640, 191, 230, p->waste, 0x6f6a3a);
    snprintf(b, sizeof b, "Wants: %s", p->wants); text(F_ITA, 24, 420, 244, INK, b, 0); box("needs", 410, 108, 470, 148);
    /* latest moves */
    text(F_BOLD, 26, 910, 134, OX, "Latest in the ledger", 0);
    Last L[4]; int n = last_rows(p->id, L, 4);
    for (int i = 0; i < n; i++) { text(F_REG, 21, 910, 168 + i * 27, INK, L[i].what, 0); text(F_ITA, 17, 1214, 168 + i * 27, 0x8c6a14, L[i].when, 2); }
    box("moves", 900, 108, 322, 148);
    rect(420, 270, 794, 2, GOLD, 255);
    snprintf(b, sizeof b, "All its rows:  %d trained  \xc2\xb7  %d fed  \xc2\xb7  %d cleaned  \xc2\xb7  lessons passed %d  \xc2\xb7  reused %d", p->trains, p->feeds, p->cleans, p->passes, p->reuses);
    text(F_REG, 21, 420, 300, INK, b, 0); box("totals", 410, 278, 800, 32);
    text(F_BOLD, 26, 420, 344, OX, "Modifications", 0);
    int y = 378;
    for (int i = 0; i < nm; i++) if (!strcmp(M[i].pet, p->id) || !strcmp(M[i].pet, "all")) {
        uint32_t tc = !strcmp(M[i].tag, "built") ? 0x4f6b45 : !strcmp(M[i].tag, "coming") ? 0xa2461f : 0x6b6470;
        rect(420, y - 18, 118, 24, tc, 255); text(F_BOLD, 15, 479, y - 1, 0xffffff, M[i].tag, 1);
        char w[3][256]; int k = wrap(F_REG, 21, 650, M[i].text, w, 2); for (int j = 0; j < k; j++) text(F_REG, 21, 552, y + j * 24, INK, w[j], 0);
        y += 24 * (k ? k : 1) + 10;
    }
    box("mods", 410, 320, 800, y - 340);
    dust(t, 26);
}
static void wall_scene(int t) {
    salon("Eight portraits");
    for (int i = 0; i < np && i < 8; i++) {
        Pet *p = &P[i]; int x = 74 + (i % 4) * 285, y = 108 + (i / 4) * 206; char b[64];
        rect(x, y, 260, 196, IV, 255); gilt_frame(x, y, 260, 196, 7);
        portrait(p, x + 130, y + 76, 62, 58, t + i * 900);
        text(F_ITA, 30, x + 130, y + 172, OX, cap_first(p->id), 1);
        snprintf(b, sizeof b, "Level %d", p->level); text(F_REG, 17, x + 242, y + 26, INK, b, 2);
        box(p->id, x, y, 260, 196);
    }
    box("wall", 66, 100, 1148, 414);
    dust(t, 30);
}
static void news_scene(int t) {
    salon("What really changed");
    static const struct { const char *tag, *head, *body; uint32_t c; } n[4] = {
        { "BUILT", "A ping that waits, with a time limit", "On its branch, not yet merged.", 0x4f6b45 },
        { "BUILT", "Play rewards only for a met need", "Cube's work, on a branch, not yet merged.", 0x4f6b45 },
        { "COMING", "Many small moves, learned choice, combos", "No move rows in any ledger yet, so none are shown.", 0xa2461f },
        { "NOT STARTED", "Glacine anatomy, concept banks, Glacine's own brain", "Nothing to show yet.", 0x6b6470 } };
    for (int i = 0; i < 4; i++) {
        int y = 118 + i * 98; char k[8]; snprintf(k, sizeof k, "n%d", i + 1);
        rect(90, y, 1100, 84, 0xfffaee, 255); gilt_frame(90, y, 1100, 84, 4);
        rect(116, y + 24, 170, 36, n[i].c, 255); text(F_BOLD, 19, 201, y + 49, 0xffffff, n[i].tag, 1);
        text(F_BOLD, 29, 318, y + 39, INK, n[i].head, 0); text(F_ITA, 22, 318, y + 68, OX, n[i].body, 0);
        box(k, 90, y, 1100, 84);
    }
    dust(t, 22);
}
static void title_scene(const Scene *c, int t) {
    int u = t - c->start; stadium(t, 0.7, 320); lights(t, u, c->tempo, 1.0);
    double in = ease(u / 1400.0);
    int y = 92 - (int)((1 - in) * 90);
    rect(190, y - 8, 900, 196, 0x2a0b14, 215); gilt_frame(190, y - 8, 900, 196, 8);
    text(F_SCRIPT, 92, 640, y + 82, 0xf6e27a, "Le Grand Gala", 1);
    text(F_BOLD, 40, 640, y + 138, IV, "THE TERUMON PAGEANT", 1);
    text(F_ITA, 24, 640, y + 170, 0xd8c9a4, "eight pets  \xc2\xb7  one duel  \xc2\xb7  one crown", 1);
    box("title", 190, y - 8, 900, 196);
    for (int i = 0; i < np && i < 8; i++) {
        double x = 105 + i * 153, a = ease((u - 600 - i * 140) / 500.0), hop = fabs(sin((u * c->tempo / 60000.0 + i * 0.5) * PI)) * 16;
        if (a > 0) { ellipse(x, 500, 42 * a, 8, 0x000000, 120); sprite(P[i].px, P[i].res, x, 502 - hop + (1 - a) * 80, 118, i > 3, 0, (int)(255 * a), 1, 1); }
    }
    box("pets", 46, 392, 1188, 118);
    dust(t, 50);
}

/* scoring: XP - hunger - mess; a tie is broken by more lessons passed, then by name */
static int score(const Pet *p) { return p->xp - p->hunger - p->waste; }
static void ranking(Pet **o) {
    for (int i = 0; i < np; i++) o[i] = &P[i];
    for (int i = 1; i < np; i++) for (int j = i; j > 0; j--) {
        Pet *a = o[j - 1], *b = o[j];
        if (score(b) > score(a) || (score(b) == score(a) && (b->passes > a->passes || (b->passes == a->passes && strcmp(b->id, a->id) < 0)))) { o[j - 1] = b; o[j] = a; } else break;
    }
}
static void table_scene(const Scene *c, int t) {
    int u = t - c->start; Pet *o[16]; ranking(o); char b[64];
    stadium(t, 0.35, 190); lights(t, u, c->tempo, 0.45);
    rect(150, 30, 980, 512, 0x17102a, 238); gilt_frame(150, 30, 980, 512, 8);
    text(F_SCRIPT, 44, 640, 78, 0xf6e27a, "The Scoreboard", 1);
    text(F_BOLD, 26, 640, 114, IV, "SCORE  =  XP from the ledger  \xe2\x88\x92  hunger  \xe2\x88\x92  mess", 1); box("formula", 320, 90, 640, 32);
    text(F_ITA, 19, 640, 140, 0xd8c9a4, "A tie is broken by more lessons passed.", 1); box("tierule", 450, 122, 380, 26);
    static const int cx[7] = { 190, 270, 520, 650, 760, 880, 1070 };
    static const char *hd[7] = { "#", "Pet", "XP", "hunger", "mess", "lessons", "SCORE" };
    for (int i = 0; i < 7; i++) text(F_BOLD, 21, cx[i], 176, GOLD, hd[i], i < 2 ? 0 : 2);
    rect(175, 186, 930, 2, GOLD, 255);
    for (int i = 0; i < np; i++) {
        Pet *p = o[i]; int y = 196 + i * 42; double a = ease((u - 200 - (np - 1 - i) * 220) / 400.0); if (a <= 0) continue;
        int tie = (i && score(o[i - 1]) == score(p)) || (i + 1 < np && score(o[i + 1]) == score(p));
        int dx = (int)((1 - a) * 400);
        rect(175 + dx, y, 930, 38, i == 0 ? 0x6a4a10 : i % 2 ? 0x241a40 : 0x2d2250, 255);
        snprintf(b, sizeof b, "%d", i + 1); text(F_BOLD, 24, cx[0] + dx, y + 27, IV, b, 0);
        sprite(p->px, p->res, 250 + dx, y + 39, 42, 0, 0, 255, 1, 1);
        text(F_ITA, 27, cx[1] + 14 + dx, y + 27, IV, cap_first(p->id), 0);
        if (tie) { rect(400 + dx, y + 7, 52, 24, 0xa2461f, 255); text(F_BOLD, 16, 426 + dx, y + 25, 0xffffff, "TIE", 1); }
        int v[5] = { p->xp, p->hunger, p->waste, p->passes, score(p) };
        for (int k = 0; k < 5; k++) { snprintf(b, sizeof b, "%d", v[k]); text(k == 4 ? F_BOLD : F_REG, k == 4 ? 28 : 23, cx[k + 2] + dx, y + 27, k == 4 ? 0xf6e27a : IV, b, 2); }
        char key[40]; snprintf(key, sizeof key, "row:%s", p->id); box(key, 175, y, 930, 38);
        snprintf(key, sizeof key, "place:%d", i + 1); box(key, 175, y, 930, 38);
    }
    dust(t, 24);
}
static void crown_shape(double x, double y, double s, int t) {
    for (int i = 0; i < (int)(40 * s); i++) { double k = i / (40 * s); rect((int)(x - 62 * s), (int)(y - i), (int)(124 * s), 1, mixc(0x9a7414, 0xffe070, k), 255); }
    double tipx[5] = { -62, -31, 0, 31, 62 }, tiph[5] = { 88, 72, 100, 72, 88 };
    for (int j = 0; j < 5; j++) {
        for (int i = 0; i < (int)((tiph[j] - 36) * s); i++) { double k = i / ((tiph[j] - 36) * s), hw = 17 * s * (1 - k), cx = x + tipx[j] * s * 0.86; rect((int)(cx - hw), (int)(y - 39 * s - i), (int)(2 * hw), 1, mixc(0xd8a820, 0xfff0a0, k), 255); }
        ellipse(x + tipx[j] * s * 0.86, y - tiph[j] * s, 8 * s, 8 * s, j % 2 ? 0x46aaff : 0xff4060, 255);
    }
    for (int j = -1; j <= 1; j++) ellipse(x + j * 34 * s, y - 18 * s, 9 * s, 9 * s, j ? 0x46dc78 : 0xff4060, 255);
    for (int i = 0; i < 4; i++) star(x + (i * 47 % 120 - 60) * s, y - (20 + i * 23) * s, (10 + 8 * fabs(sin(t / 140.0 + i))) * s, 230);
}
static const Say *said(const Scene *c, const char *hl) { for (int k = c->first; k < c->first + c->n; k++) if (!strcmp(S[k].hl, hl)) return &S[k]; return NULL; }
static void crown_scene(const Scene *c, int t) {
    int u = t - c->start; Pet *o[16]; ranking(o);
    const Say *cr = said(c, "crown"); int drop = cr ? t - cr->start : -1;
    double ex = drop > 900 ? 1.0 : 0.35;
    stadium(t, ex, 300); lights(t, u, c->tempo, drop > 900 ? 1.2 : 0.55);
    if (drop < 900) rect(0, 0, W, CAPY, 0x000000, 70);
    beam(640, -20, 0, 0.3, 0xfff0c0, 0.33);
    static const int px_[3] = { 640, 320, 960 }, top[3] = { 380, 424, 440 };
    for (int i = 0; i < 3; i++) {
        Pet *p = o[i]; int x = px_[i], y = top[i]; char b[80];
        vgrad(x - 130, y, 260, CAPY - y - 8, 0x7b2a3f, 0x2a0b14); gilt_frame(x - 130, y, 260, CAPY - y - 8, 5);
        snprintf(b, sizeof b, "%d", i + 1); text(F_BOLD, 56, x, y + 58, 0xf6e27a, b, 1);
        snprintf(b, sizeof b, "%s  %d", cap_first(p->id), score(p)); text(F_ITA, 28, x, y + 92, IV, b, 1);
        double h = i ? 170 : 250, hop = (i == 0 && drop > 900) ? fabs(sin(u * c->tempo / 60000.0 * PI)) * 26 : 0;
        ellipse(x, y, 70, 10, 0x000000, 130);
        sprite(p->px, p->res, x, y + h * 0.1 - hop, h, 0, 0, 255, 1, 1);
        char key[16]; snprintf(key, sizeof key, "place:%d", i + 1); box(key, x - 130, i ? y - 150 : y - 230, 260, i ? 250 : 310);
        if (i == 0 && drop >= 0) {
            double k = drop / 900.0; if (k > 1) k = 1;
            double bounce = drop > 900 && drop < 1500 ? fabs(sin((drop - 900) / 600.0 * PI * 2)) * 24 * (1 - (drop - 900) / 600.0) : 0;
            crown_shape(x, -40 + (y - h * 0.68 + 40) * k * k - bounce - hop, 1.0, t);
        }
    }
    if (drop > 900) { confetti(drop - 900, 320); if (drop < 1100) rect(0, 0, W, CAPY, 0xfff4c0, 220 - (drop - 900));
        text(F_SCRIPT, 62, 640, 70, 0xf6e27a, "Winner of the Pageant", 1); }
    dust(t, 40);
}
static void end_scene(const Scene *c, int t) {
    int u = t - c->start; Pet *o[16]; ranking(o); char b[100];
    stadium(t, 0.8, 330); lights(t, u, c->tempo, 0.9);
    text(F_SCRIPT, 110, 640, 150, 0xf6e27a, "Fin", 1);
    snprintf(b, sizeof b, "Crowned: %s, score %d", cap_first(o[0]->id), score(o[0])); text(F_BOLD, 34, 640, 210, IV, b, 1); box("end", 340, 176, 600, 46);
    sprite(mime.px, mime.res, 640, 506, 200, 0, 0, 255, 1, 1);
    for (int i = 0; i < np && i < 8; i++) {
        double x = i < 4 ? 120 + i * 120 : 800 + (i - 4) * 120, hop = fabs(sin((u * c->tempo / 60000.0 + i * 0.5) * PI)) * 26;
        ellipse(x, 500, 40, 8, 0, 120); sprite(P[i].px, P[i].res, x, 502 - hop, 112, i > 3, 0, 255, 1, 1);
    }
    confetti(u + 3000, 160); dust(t, 30);
}

/* ---- the duel: two billboards on a floor seen through a turning camera (a drawn trick, not a 3D engine) ---- */
typedef struct { double a, dist; } Cam;
static int proj(Cam c, double x, double y, double z, double *sx, double *sy, double *k) {
    double xr = x * cos(c.a) - z * sin(c.a), zr = x * sin(c.a) + z * cos(c.a) + c.dist;
    if (zr < 0.6) return 0;
    *k = 620.0 / zr; *sx = 640 + xr * *k; *sy = 212 + (2.3 - y) * *k; return 1;
}
static void floor_line(Cam c, double x0, double z0, double x1, double z1, uint32_t col, int a, double th) {
    double px0 = 0, py0 = 0; int have = 0;
    for (int i = 0; i <= 24; i++) {
        double k = i / 24.0, sx, sy, s;
        if (!proj(c, x0 + (x1 - x0) * k, 0, z0 + (z1 - z0) * k, &sx, &sy, &s) || sy > CAPY + 80) { have = 0; continue; }
        if (have) line(px0, py0, sx, sy, th, col, a);
        px0 = sx; py0 = sy; have = 1;
    }
}
static void battle_scene(const Scene *c, int t) {
    int u = t - c->start;
    /* which round is on stage, and how far through it */
    int r = -1, nwa = 0, nwb = 0; double q = 0; int slow = 0, hitage = 100000, shown = 0;
    const Say *cur = NULL; for (int k = c->first; k < c->first + c->n; k++) if (t >= S[k].start) cur = &S[k];
    if (cur) {
        int v = t - cur->start;
        if (!strncmp(cur->hl, "round:", 6)) {
            r = atoi(cur->hl + 6) - 1; int action = 2100; q = (double)v / action; if (q > 1) q = 1;
            hitage = v - (int)(0.5 * action); shown = hitage >= 0 ? r + 1 : r;
        } else if (!strcmp(cur->hl, "montage")) {
            int first = 3, n = nrounds - 1 - first, each = (cur->dur - 500) / (n > 0 ? n : 1); if (each < 60) each = 60;
            int i = v / each; if (i >= n) i = n - 1; r = first + i; q = (double)(v - i * each) / each; if (q > 1) q = 1;
            hitage = v - i * each - each / 2; shown = hitage >= 0 ? r + 1 : r;
        } else if (!strcmp(cur->hl, "final")) {
            r = nrounds - 1; slow = 1; int windup = 2600;
            q = v < windup ? 0.5 * pow((double)v / windup, 1.6) : 0.5 + (v - windup) / 2400.0; if (q > 1) q = 1;
            hitage = v - windup; shown = hitage >= 0 ? nrounds : nrounds - 1;
        } else if (!strcmp(cur->hl, "after")) { r = nrounds - 1; q = 1; shown = nrounds; }
    }
    for (int i = 0; i < shown && i < nrounds; i++) if (!strcmp(rounds[i].w, fa)) nwa++; else nwb++;
    Cam cam = { 0.42 * sin(u / 3400.0), 7.4 - 0.9 * ease(u / 4000.0) };
    if (slow) { double k = ease(q * 2); cam.dist = 6.5 - 2.0 * k; cam.a += 0.35 * k; }
    double excite = hitage >= 0 && hitage < 700 ? 1.0 : 0.4;
    vgrad(0, 0, W, 214, 0x05040e, 0x1d1434);
    crowd(t, excite, -cam.a * 130, 214);
    vgrad(0, 214, W, CAPY - 214, 0x5a3426, 0x160a0e);
    for (int i = -9; i <= 9; i++) { floor_line(cam, i, -6, i, 9, GOLD, 80, 1); floor_line(cam, -9, i, 9, i, GOLD, 80, 1); }
    for (int i = 0; i < 64; i++) floor_line(cam, 3.4 * cos(i * PI / 32), 3.4 * sin(i * PI / 32), 3.4 * cos((i + 1) * PI / 32), 3.4 * sin((i + 1) * PI / 32), 0xff4060, 230, 4);
    rect(0, 211, W, 4, GOLD, 255);
    lights(t, u, c->tempo, 0.65);
    /* the fighters */
    Pet *A = pet(fa), *Bp = pet(fb); if (!A || !Bp) die("battle names a pet with no ART row", NULL);
    int winA = r >= 0 && !strcmp(rounds[r].w, fa);
    double pos[2] = { -2.0, 2.0 }, hop[2] = { 0, 0 }, sq[2] = { 1, 1 }; int white[2] = { 0, 0 };
    if (r >= 0) {
        int w = winA ? 0 : 1, l = 1 - w;
        if (q < 0.3) { double k = ease(q / 0.3); pos[0] -= 0.6 * k; pos[1] += 0.6 * k; sq[0] = sq[1] = 1 - 0.14 * k; }
        else if (q < 0.5) { double k = (q - 0.3) / 0.2; k = k * k; pos[0] = -2.6 + 2.15 * k; pos[1] = 2.6 - 2.15 * k; hop[0] = hop[1] = 0.55 * sin(PI * k); }
        else { double k = ease((q - 0.5) / 0.5); pos[w] = (w ? 0.45 : -0.45) * (1 - k) + (w ? 2.0 : -2.0) * k; pos[l] = (l ? 1.0 : -1.0) * (0.45 + 2.6 * ease((q - 0.5) / 0.22) * (1 - 0.35 * k));
            hop[l] = 1.1 * sin(PI * fmin(1, (q - 0.5) / 0.3)); if (hop[l] < 0) hop[l] = 0; hop[w] = q > 0.7 ? 0.5 * fabs(sin((q - 0.7) / 0.3 * 2 * PI)) : 0; sq[l] = 1 - 0.3 * (1 - k); }
        if (hitage >= 0 && hitage < 110) white[l] = 255;
    } else { hop[0] = 0.12 * fabs(sin(u / 260.0)); hop[1] = 0.12 * fabs(cos(u / 260.0)); }
    Pet *who[2] = { A, Bp }; double sxw[2], syw[2], kw[2]; int order[2] = { 0, 1 };
    double z0 = pos[0] * sin(cam.a), z1 = pos[1] * sin(cam.a); if (z1 > z0) { order[0] = 1; order[1] = 0; }
    for (int n = 0; n < 2; n++) {
        int i = order[n]; double gx, gy, s;
        if (!proj(cam, pos[i], 0, 0, &gx, &gy, &s)) continue;
        ellipse(gx, gy, s * 0.62 * (1 - hop[i] * 0.25), s * 0.15, 0x000000, 140);
        sxw[i] = gx; syw[i] = gy - hop[i] * s; kw[i] = s;
        if (r >= 0 && q > 0.3 && q < 0.5) for (int g = 3; g >= 1; g--) { double bx, by, bs; if (proj(cam, pos[i] + (i ? g : -g) * 0.3, hop[i], 0, &bx, &by, &bs)) sprite(who[i]->px, who[i]->res, bx, by + bs * 0.12, bs * 1.8, i == 1, 0, 110 - g * 28, 1, 1); }
        sprite(who[i]->px, who[i]->res, gx, syw[i] + s * 0.12 * sq[i], s * 1.8, i == 1, white[i], 255, 2 - sq[i], sq[i]);
    }
    for (int i = 0; i < 2; i++) { int above = (int)(syw[i] - kw[i] * 1.75); if (above < 120) above = 120; text(F_BOLD, 26, sxw[i], above, i ? 0xffffff : 0xf6e27a, i ? "NIL" : "VOID", 1); }
    if (hitage >= 0 && hitage < (slow ? 1500 : 420)) {
        double k = (double)hitage / (slow ? 1500 : 420), mx, my, s;
        if (proj(cam, 0, 0.8, 0, &mx, &my, &s)) {
            for (int i = 0; i < 18; i++) { unsigned h = hash(i + r * 100); double a = i * PI / 9 + h % 10 * 0.05, d0 = 30 + 260 * k, d1 = d0 + 90 * (1 - k); line(mx + cos(a) * d0, my + sin(a) * d0 * 0.7, mx + cos(a) * d1, my + sin(a) * d1 * 0.7, 5 * (1 - k) + 1, i % 2 ? 0xffe060 : 0xffffff, (int)(255 * (1 - k))); }
            for (int i = 0; i < 90; i++) { double a = i * PI / 45; ellipse(mx + cos(a) * 320 * k, my + sin(a) * 120 * k, 3, 3, 0xffd040, (int)(220 * (1 - k))); }
            star(mx, my, 80 * (1 - k) + 5, 255);
        }
        if (hitage < 90) rect(0, 0, W, CAPY, 0xffffff, 170);
    }
    /* the scoreboard */
    char b[64];
    rect(330, 26, 620, 84, 0x0c0818, 240); gilt_frame(330, 26, 620, 84, 5); box("score", 330, 26, 620, 84);
    text(F_BOLD, 34, 350, 82, 0xf6e27a, "VOID", 0); snprintf(b, sizeof b, "%d", nwa); text(F_BOLD, 58, 530, 90, 0xf6e27a, b, 1);
    text(F_BOLD, 34, 930, 82, IV, "NIL", 2); snprintf(b, sizeof b, "%d", nwb); text(F_BOLD, 58, 750, 90, IV, b, 1);
    if (r >= 0) { snprintf(b, sizeof b, "ROUND %d of %d", r + 1, nrounds); text(F_REG, 20, 640, 58, 0xd8c9a4, b, 1); }
    else text(F_REG, 20, 640, 58, 0xd8c9a4, "THE DUEL", 1);
    if (slow && hitage < 0) { rect(0, 118, W, 34, 0x000000, 160); text(F_BOLD, 24, 640, 142, 0xffffff, "S L O W   M O T I O N", 1); }
    if (r >= 0 && hitage > 120 && cur && strcmp(cur->hl, "montage")) { snprintf(b, sizeof b, "%s takes it!", winA ? "Void" : "Nil"); text(F_SCRIPT, slow ? 74 : 50, 640, 530, winA ? 0xf6e27a : 0xffffff, b, 1); }
    if (slow && hitage >= 0) confetti(hitage, 150);
}

/* ---------------- clip reader (frames of another film, e.g. puppet_op) ---------------- */
static int clip_fd = -1, clip_scene = -1, clip_frames; static pid_t clip_pid; static unsigned char clip_buf[960 * 540 * 3];
static pid_t spawn(char *const av[], int *in, int *out) {
    int p[2]; if (pipe(p)) return -1; pid_t c = fork(); if (c < 0) return -1;
    if (!c) { if (out) dup2(p[1], 1); else dup2(p[0], 0); close(p[0]); close(p[1]); execvp(av[0], av); _exit(127); }
    if (out) { close(p[1]); *out = p[0]; } else { close(p[0]); *in = p[1]; }
    return c;
}
static int waitok(pid_t c) { int st; return waitpid(c, &st, 0) == c && WIFEXITED(st) && !WEXITSTATUS(st) ? 0 : -1; }
static int read_all(int fd, unsigned char *b, size_t n) { size_t g = 0; ssize_t r; while (g < n && (r = read(fd, b + g, n - g)) > 0) g += r; return g == n; }
static void clip_scene_draw(int si, int t) {
    const Scene *c = &C[si]; int want = (t - c->start) * fps / 1000 + 1;
    if (clip_scene != si || want < clip_frames) {
        if (clip_fd >= 0) { close(clip_fd); kill(clip_pid, SIGTERM); waitpid(clip_pid, NULL, 0); }
        char p[1200], vf[128], ss[32]; path_of(p, sizeof p, c->arg); if (access(p, R_OK)) die("no clip", p);
        snprintf(vf, sizeof vf, "fps=%d,scale=960:540:flags=neighbor", fps); snprintf(ss, sizeof ss, "%.3f", (want - 1) / (double)fps);
        char *av[] = { "ffmpeg", "-nostdin", "-v", "quiet", "-threads", "2", "-ss", ss, "-i", p, "-vf", vf, "-f", "rawvideo", "-pix_fmt", "rgb24", "-", NULL };
        clip_pid = spawn(av, NULL, &clip_fd); clip_scene = si; clip_frames = want - 1; memset(clip_buf, 0, sizeof clip_buf);
    }
    while (clip_frames < want) { static unsigned char tmp[sizeof clip_buf]; if (!read_all(clip_fd, tmp, sizeof tmp)) break; memcpy(clip_buf, tmp, sizeof tmp); clip_frames++; }
    vgrad(0, 0, W, CAPY, 0x2a0b14, 0x0e0408);
    for (int y = 0; y < 540; y++) memcpy(cv + 3 * ((y + 8) * W + 160), clip_buf + 3 * 960 * y, 960 * 3);
    gilt_frame(152, 0, 976, 556, 8);
    for (int i = 0; i < 2; i++) { int x = i ? 1204 : 76; for (int k = 0; k < 4; k++) { double pl = beat_pulse(t - c->start + k * 120, c->tempo); ellipse(x, 90 + k * 120, 26, 26, 0x3a1420, 255); ellipse(x, 90 + k * 120, 10 + 12 * pl, 10 + 12 * pl, k % 2 ? 0xffc840 : 0xff5070, 255); } }
    box("stage", 160, 8, 960, 540);
}

/* ---------------- one frame ---------------- */
static void caption(int t) {
    vgrad(0, CAPY, W, H - CAPY, 0x17070f, 0x05020a); rect(0, CAPY, W, 3, GOLD, 255); rect(0, CAPY + 6, W, 1, GOLD, 160);
    const Say *s = NULL; for (int i = 0; i < ns; i++) if (t >= S[i].start && t < S[i].start + S[i].dur) s = &S[i];
    int talking = s && t < s->start + s->wav_ms;
    double nod = talking ? fabs(sin(t / 120.0)) * 4 : 0;
    ellipse(96, 636, 72, 72, 0x7a5a10, 255); ellipse(96, 636, 69, 69, 0xf0d878, 255); ellipse(96, 636, 64, 64, 0x8d7fb0, 255);
    sprite(mime.px, mime.res, 96, 696 - nod, 124, 0, 0, 255, 1, 1);
    text(F_ITA, 17, 96, 716, 0xf6e27a, "Le Mime", 1);
    if (!s) return;
    int sz = 34; char w[5][256]; int n = wrap(F_REG, sz, W - 240, s->text, w, 5);
    if (n > 3) { sz = 29; n = wrap(F_REG, sz, W - 240, s->text, w, 4); }
    int lh = sz + 8, y = CAPY + 12 + (H - CAPY - 12 - n * lh) / 2 + sz - 2;
    for (int i = 0; i < n; i++) text(F_REG, sz, 196, y + i * lh, 0xfffaee, w[i], 0);
}
static void draw(int t) {
    int si = 0; while (si + 1 < nc && t >= C[si + 1].start) si++;
    const Scene *c = &C[si]; nb = 0;
    switch (c->kind) {
    case K_TITLE: title_scene(c, t); break;
    case K_WALL: wall_scene(t); break;
    case K_NEWS: news_scene(t); break;
    case K_PET: pet_scene(c, t); break;
    case K_CLIP: clip_scene_draw(si, t); break;
    case K_BATTLE: battle_scene(c, t); break;
    case K_TABLE: table_scene(c, t); break;
    case K_CROWN: crown_scene(c, t); break;
    case K_END: end_scene(c, t); break;
    }
    for (int k = c->first; k < c->first + c->n; k++) if (t >= S[k].start && t < S[k].start + S[k].dur && c->kind != K_BATTLE) highlight(S[k].hl, t - S[k].start, S[k].dur);
    /* slow push-in on the still scenes, shake on the loud ones */
    static unsigned char tmp[W * CAPY * 3];
    double z = 1, ox = 640, oy = CAPY / 2.0; int sx = 0, sy = 0;
    if (c->kind == K_PET || c->kind == K_WALL || c->kind == K_NEWS) { double k = (double)(t - c->start) / c->dur; z = 1 + 0.028 * k; ox = 640 + (si % 2 ? 60 : -60) * k; }
    int shake_from = -1; double amp = 0;
    for (int k = c->first; k < c->first + c->n; k++) {
        int at = -1; double a = 0;
        if (!strncmp(S[k].hl, "round:", 6)) { at = S[k].start + 1050; a = 14; }
        else if (!strcmp(S[k].hl, "final")) { at = S[k].start + 2600; a = 24; }
        else if (!strcmp(S[k].hl, "crown")) { at = S[k].start + 900; a = 14; }
        if (at >= 0 && t >= at && t < at + 450) { shake_from = at; amp = a * (1 - (t - at) / 450.0); }
    }
    if (shake_from >= 0) { unsigned h = hash((t - shake_from) / 40 + shake_from); sx = (int)(amp * ((h & 1) ? 1 : -1)); sy = (int)(amp * .6 * ((h & 2) ? 1 : -1)); z = 1.05; }
    if (z != 1 || sx || sy) {
        memcpy(tmp, cv, sizeof tmp);
        for (int y = 0; y < CAPY; y++) for (int x = 0; x < W; x++) {
            int X = (int)(ox + (x - ox) / z + 0.5) - sx, Y = (int)(oy + (y - oy) / z + 0.5) - sy;
            X = X < 0 ? 0 : X >= W ? W - 1 : X; Y = Y < 0 ? 0 : Y >= CAPY ? CAPY - 1 : Y;
            memcpy(cv + 3 * (y * W + x), tmp + 3 * (Y * W + X), 3);
        }
    }
    /* gilded wipe into every scene after the first */
    int u = t - c->start;
    if (si && u < 560) {
        double k = u / 560.0; int edge = (int)(-260 + (W + 520) * ease(k));
        for (int y = 0; y < CAPY; y++) { int e = edge + (CAPY / 2 - y) / 3;
            for (int x = e - 150; x < e + 150; x++) { double d = abs(x - e) / 150.0; uint32_t col = mixc(0xfff1a8, 0x8c6a14, d); px(x, y, col >> 16, col >> 8 & 255, col & 255, (int)(255 * (1 - d * d))); }
            if (k < 0.5) rect(e + 120, y, W - e, 1, 0x2a0b14, (int)(255 * (1 - k * 2))); }
        for (int i = 0; i < 24; i++) star(edge + (int)(hash(i) % 200) - 100, hash(i + 99) % CAPY, 12 * (1 - k) + 3, 230);
    }
    caption(t);
}

/* ---------------- outputs ---------------- */
static void plan(void) {
    char p[1200]; FILE *f;
    snprintf(p, sizeof p, "%s/timeline.txt", outdir); f = fopen(p, "w"); if (!f) die("cannot write", p);
    for (int i = 0; i < nc; i++) { fprintf(f, "SCENE | %s | %s | %d | %d\n", C[i].name, KN[C[i].kind], C[i].start, C[i].dur); for (int k = C[i].first; k < C[i].first + C[i].n; k++) fprintf(f, "SAY | %d | %d | %d | %s | %s\n", k, S[k].start, S[k].wav_ms, S[k].hl, S[k].text); }
    fprintf(f, "END | %d\n", total); fclose(f);
    /* crowd rows: a bed under everything, then what each SAY asks for */
    snprintf(p, sizeof p, "%s/crowd.pdl", outdir); f = fopen(p, "w"); if (!f) die("cannot write", p);
    fprintf(f, "END | %d\n", total);
    for (int i = 0; i < nc; i++) if (C[i].kind != K_PET && C[i].kind != K_WALL && C[i].kind != K_NEWS && C[i].kind != K_CLIP) fprintf(f, "CROWD | %d | %d | murmur | 0.5\n", C[i].start, C[i].dur);
    for (int k = 0; k < ns; k++) {
        const Say *s = &S[k]; if (!strcmp(s->crowd, "-")) continue;
        int at = s->start + (int)(s->wav_ms * 0.85), dur = 2200; double lv = 0.8;
        if (!strncmp(s->hl, "round:", 6)) at = s->start + 1100;
        else if (!strcmp(s->hl, "final")) { at = s->start + 2650; dur = 4200; lv = 1.0; }
        else if (!strcmp(s->crowd, "roar")) { at = s->start + 900; dur = 6500; lv = 1.0; }
        else if (!strcmp(s->crowd, "drumroll")) { at = s->start; dur = s->dur; lv = 0.8; }
        else if (!strcmp(s->hl, "montage")) { at = s->start; dur = s->dur; }
        if (at + dur > total) dur = total - at;
        fprintf(f, "CROWD | %d | %d | %s | %.2f\n", at, dur, s->crowd, lv);
    }
    fclose(f);
    /* mix rows: voices, one music bed per run of the same mood */
    snprintf(p, sizeof p, "%s/mix.pdl", outdir); f = fopen(p, "w"); if (!f) die("cannot write", p);
    fprintf(f, "END | %d\n", total);
    for (int k = 0; k < ns; k++) { char w[1200]; say_path(w, sizeof w, k); fprintf(f, "VOICE | %s | %d\n", w, S[k].start); }
    for (int i = 0; i < nc;) { int j = i + 1; while (j < nc && !strcmp(C[j].mood, C[i].mood)) j++; fprintf(f, "MUSIC | %s/music/%s.wav | %d | %d\n", outdir, C[i].mood, C[i].start, C[j - 1].start + C[j - 1].dur); i = j; }
    fprintf(f, "STING | %s/music/fanfare_sting.wav | %d\n", outdir, 0);
    for (int i = 0; i < nc; i++) if (C[i].kind == K_CROWN) { const Say *s = said(&C[i], "crown"); if (s) fprintf(f, "STING | %s/music/crown_sting.wav | %d\n", outdir, s->start + 850); }
    fprintf(f, "CROWD | %s/crowd.wav\n", outdir);
    fclose(f);
    printf("plan: %d scenes, %d lines, %d ms\n", nc, ns, total);
}
/* be a good neighbour: start a heavy step only when the machine is below 55% busy, so that one more single-core job stays under the CPU guard's 85% line */
static void calm(void) {
    int quiet = 0;
    for (int tries = 0; tries < 700; tries++) {
        unsigned long long a[2], t[2];
        for (int i = 0; i < 2; i++) {
            unsigned long long v[8] = {0}; FILE *f = fopen("/proc/stat", "r"); if (!f) return;
            if (fscanf(f, "cpu %llu %llu %llu %llu %llu %llu %llu %llu", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]) < 4) { fclose(f); return; }
            fclose(f); a[i] = v[3] + v[4]; t[i] = 0; for (int k = 0; k < 8; k++) t[i] += v[k];
            if (!i) sleep(2);
        }
        if (t[1] > t[0] && 100 - 100 * (a[1] - a[0]) / (t[1] - t[0]) < 55) { if (++quiet >= 3) return; sleep(4); continue; }
        quiet = 0;
        if (tries % 6 == 0) { fprintf(stderr, "film_op: machine busy, waiting\n"); }
        sleep(8);
    }
    die("the machine stayed busy for an hour", NULL);
}
static void b64(const char *s, char *o) { static const char *T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; size_t n = strlen(s), i = 0; while (i < n) { unsigned v = (unsigned char)s[i] << 16 | (i + 1 < n ? (unsigned char)s[i + 1] << 8 : 0) | (i + 2 < n ? (unsigned char)s[i + 2] : 0); *o++ = T[v >> 18 & 63]; *o++ = T[v >> 12 & 63]; *o++ = i + 1 < n ? T[v >> 6 & 63] : '='; *o++ = i + 2 < n ? T[v & 63] : '='; i += 3; } *o = 0; }
static void voices(void) {
    const char *home = getenv("HOME"); char lib[600], script[600]; snprintf(lib, sizeof lib, "%s/house-tts/lib", home); snprintf(script, sizeof script, "%s/house-tts/one_line.py", home);
    mkdir(outdir, 0755); mkdir(voicedir, 0755); setenv("PYTHONPATH", lib, 1); setenv("OMP_NUM_THREADS", "1", 1);
    for (int k = 0; k < ns; k++) {
        /* a WAV is reused only while its words are unchanged */
        char w[1200], tp[1220], old[512] = "", enc[700], tmp[1220]; say_path(w, sizeof w, k); snprintf(tp, sizeof tp, "%s.txt", w); snprintf(tmp, sizeof tmp, "%s.part", w);
        FILE *f = fopen(tp, "r"); if (f) { if (!fgets(old, sizeof old, f)) old[0] = 0; fclose(f); }
        if (!strcmp(old, S[k].text) && wav_ms(w) > 0) continue;
        b64(S[k].text, enc); int tries = 0;
    again:
        calm(); pid_t c = fork();
        if (!c) { if (!freopen(tmp, "w", stdout)) _exit(126); execlp("taskset", "taskset", "-c", "0", "nice", "-n", "15", "python3", script, enc, voice, "1", lang, (char *)NULL); _exit(127); }
        int st = 0; waitpid(c, &st, 0);
        if (WIFSIGNALED(st) && WTERMSIG(st) == SIGTERM && ++tries < 8) { fprintf(stderr, "film_op: line %d was shed (guard or another stop); waiting 150 s for the machine\n", k + 1); sleep(150); goto again; }
        if (!WIFEXITED(st) || WEXITSTATUS(st) || wav_ms(tmp) <= 0 || rename(tmp, w)) { fprintf(stderr, "film_op: voice child status %d (signal %d), %d bytes-ms\n", st, WIFSIGNALED(st) ? WTERMSIG(st) : 0, wav_ms(tmp)); die("voice failed for line", S[k].text); }
        f = fopen(tp, "w"); if (f) { fputs(S[k].text, f); fclose(f); }
        printf("voice %d/%d %d ms\n", k + 1, ns, wav_ms(w)); fflush(stdout);
    }
}

/* film_op music: per mood used by the film, four phrases from music_seq (seed = hash of the film title rows) joined into one bed, plus the hand-written stings. music_seq and gala_synth sit beside film_op. */
static void calm(void);
static void run1(char *const av[]) { if (strstr(av[0], "gala_synth")) calm(); pid_t c = fork(); if (!c) { execvp(av[0], av); _exit(127); } if (c < 0 || waitok(c)) die("music step failed", av[0]); }
static void join_wavs(char in[][1200], int n, const char *outp) {
    static unsigned char *d; size_t total_b = 0, cap = 0; unsigned char h[44];
    for (int i = 0; i < n; i++) { FILE *f = fopen(in[i], "rb"); if (!f || fread(h, 1, 44, f) != 44) die("bad phrase", in[i]); uint32_t len; memcpy(&len, h + 40, 4); if (total_b + len > cap) { cap = total_b + len; d = realloc(d, cap); } if (fread(d + total_b, 1, len, f) != len) die("short phrase", in[i]); total_b += len; fclose(f); unlink(in[i]); }
    FILE *f = fopen(outp, "wb"); if (!f) die("cannot write", outp); uint32_t v = 36 + total_b; memcpy(h + 4, &v, 4); v = total_b; memcpy(h + 40, &v, 4); fwrite(h, 1, 44, f); fwrite(d, 1, total_b, f); fclose(f);
}
static void music(void) {
    char self[1024], bin[1024], dirm[1100]; ssize_t l = readlink("/proc/self/exe", self, sizeof self - 1); if (l < 0) die("cannot find myself", NULL); self[l] = 0; snprintf(bin, sizeof bin, "%.*s", (int)(strrchr(self, '/') - self), self);
    mkdir(outdir, 0755); snprintf(dirm, sizeof dirm, "%s/music", outdir); mkdir(dirm, 0755);
    char seq[1100], syn[1100]; calm(); snprintf(seq, sizeof seq, "%s/music_seq", bin); snprintf(syn, sizeof syn, "%s/gala_synth", bin);
    for (int i = 0; i < nc; i++) {
        int seen = 0; for (int j = 0; j < i; j++) if (!strcmp(C[j].mood, C[i].mood)) seen = 1; if (seen) continue;
        char parts[4][1200];
        for (int k = 0; k < 4; k++) {
            char pat[1200], seed[64], ph[8]; snprintf(pat, sizeof pat, "%s/%s_%d.pat", dirm, C[i].mood, k); snprintf(parts[k], 1200, "%s/%s_%d.wav", dirm, C[i].mood, k); snprintf(seed, sizeof seed, "gala-2026-12-30-%s", C[i].mood); snprintf(ph, sizeof ph, "%d", k);
            char *a[] = { seq, "--data", mooddir, "--mood", C[i].mood, "--seed", seed, "--phrase", ph, "-o", pat, NULL }; run1(a);
            char *b[] = { syn, "--data", mooddir, "--rate", "44100", "-o", parts[k], pat, NULL }; run1(b);
        }
        char bed[1200]; snprintf(bed, sizeof bed, "%s/%s.wav", dirm, C[i].mood); join_wavs(parts, 4, bed); printf("bed %s\n", bed);
    }
    static const char *st[2] = { "fanfare_sting", "crown_sting" };
    for (int i = 0; i < 2; i++) { char pat[1200], w[1200]; snprintf(pat, sizeof pat, "%s/%s.pat", mooddir, st[i]); snprintf(w, sizeof w, "%s/%s.wav", dirm, st[i]); char *b[] = { syn, "--data", mooddir, "--rate", "44100", "-o", w, pat, NULL }; run1(b); printf("sting %s\n", w); }
}
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: film_op voice|plan|video|still film.pdl [out] [ms]\n"); return 2; }
    (void)crown_dummy;
    read_film(argv[2]);
    if (!strcmp(argv[1], "voice")) { voices(); return 0; }
    if (!strcmp(argv[1], "music")) { music(); return 0; }
    char mp[1200]; snprintf(mp, sizeof mp, "%s/sprites/mime_169/sprite.csv", inputs); mime.px = load_sprite(mp, &mime.res);
    timeline();
    if (!strcmp(argv[1], "plan")) { mkdir(outdir, 0755); plan(); return 0; }
    fonts(); cv = calloc(W * H, 3); signal(SIGPIPE, SIG_IGN);
    int still = !strcmp(argv[1], "still");
    int from = 0, to = total; if (!still && argc == 6) { from = atoi(argv[4]); to = atoi(argv[5]); if (to > total) to = total; argc = 4; }
    if (!(still && argc == 5) && !(!strcmp(argv[1], "video") && argc == 4)) die("bad command", argv[1]);
    char size[32], rate[16]; snprintf(size, sizeof size, "%dx%d", W, H); snprintf(rate, sizeof rate, "%d", fps);
    char *av[40]; int n = 0; char *head[] = { "ffmpeg", "-nostdin", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", size, "-r", rate, "-i", "-", "-threads", "2" };
    for (size_t i = 0; i < sizeof head / sizeof *head; i++) av[n++] = head[i];
    if (!still) { char *x[] = { "-c:v", "libx264", "-preset", "veryfast", "-crf", "20", "-pix_fmt", "yuv420p", "-movflags", "+faststart" }; for (int i = 0; i < 10; i++) av[n++] = x[i]; }
    else { av[n++] = "-frames:v"; av[n++] = "1"; av[n++] = "-update"; av[n++] = "1"; }
    av[n++] = argv[3]; av[n] = NULL;
    int fd; pid_t c = spawn(av, &fd, NULL); if (c < 0) return 1;
    int first = (int)(((long)from * fps + 999) / 1000), frames = still ? 1 : (int)(((long)to * fps + 999) / 1000) - first;
    if (!still) calm();
    for (int k = 0; k < frames; k++) {
        draw(still ? atoi(argv[4]) : (int)((long)(first + k) * 1000 / fps));
        size_t len = W * H * 3, sent = 0; ssize_t w;
        while (sent < len && (w = write(fd, cv + sent, len - sent)) > 0) sent += w;
        if (sent != len) { fprintf(stderr, "film_op: ffmpeg stopped\n"); return 1; }
        if (!still && k % 500 == 0) { printf("frame %d/%d\n", k, frames); fflush(stdout); }
    }
    close(fd);
    /* 2026-12-30: stop the clip reader BEFORE waiting for the encoder - the reader inherited the encoder's input, so the encoder never saw end of file and both waited forever */
    if (clip_fd >= 0) { close(clip_fd); kill(clip_pid, SIGTERM); waitpid(clip_pid, NULL, 0); }
    if (waitok(c)) return 1;
    printf("%s | frames %d\n", argv[3], frames); return 0;
}
