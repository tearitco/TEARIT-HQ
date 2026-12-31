/* office_film_op - a 2D scripted office video: scene rows in a .pdl file -> one mp4 (frames + mixed audio).
 * Written 2026-12-31 for the office-video framework (skill .claude/skills/office-video/SKILL.md). Renders the WHOLE film on the
 * render host (jb), never on the laptop.
 *
 * Usage:
 *   office_film_op <scene.pdl> --check                       exit 0 all good, 1 at least one FAIL line, 2 cannot read the scene
 *   office_film_op <scene.pdl> --still <seconds> <out.ppm>   one frame as PPM (a look before a long render)
 *   office_film_op <scene.pdl> --render <out.mp4> [--mix <out.raw>]   frames piped to ffmpeg; audio mixed here (s16le 48 kHz mono)
 *                                                            exit 3 when ffmpeg fails
 * Paths in the scene are relative to the scene file's folder (the op chdirs there). Fields are separated by |; # starts a comment.
 *
 *   FILM   | name | width | height | fps | seconds          world size = output size (width and height even)
 *   FONT   | file.ttf                                        first FONT = body text, second FONT = bold (DejaVu on the render host)
 *   SPRITES| dir                                             folder of <name>.<size>.rgba (8-bit RGBA, square, straight alpha)
 *   ACTOR  | id | sprite | size | label | x | y | facing l|r | look color|mono
 *              x,y = the FEET on the floor in world pixels. size = the rgba size used (16,20,28,36,48,72,96).
 *   WALK   | t | id | x | y | dur                          walks (eased) from where the actor stands to x,y; rows of one actor in time order
 *   FACE   | t | id | l|r                                   turns the actor (a WALK sets facing by its direction)
 *   GESTURE| t | id | hop|dance|sway|slump | dur           body language while it lasts (the speaker also bobs)
 *   SAY    | t | id | text | wav | dur                      speech bubble above the head; wav = speech file (its length sets the time, +0.35 s);
 *                                                           wav "-" is a silent SAY and is a FAIL (silence is a THINK); dur is ignored when a wav is given
 *   THINK  | t | id | text | dur                          thought cloud, no sound
 *   CAM    | t | cx | cy | zoom | dur                     camera tween (world centre, zoom 0.6..2); default 640 360 1.0
 *   TITLE  | t | dur | big | small                         full-screen title card, fades in and out
 *   PROP   | kind | x | y | w | h | arg                     kinds: wall floor window skyline stars desk monitor table cake balloon disco
 *                                                           lights banner plant; arg = colour rrggbb, or text for banner
 *   MUSIC  | file.wav | level | t                          a bed under the film, looped; level 0..1, ducked under speech
 *
 * Look: a speaker bobs and is bright; the others are dimmed (the house QC rule, presentations doc). Bubbles sit above the head
 * of the speaker and never overlap on screen (--check). Build: gcc -std=gnu11 -Wall -Wextra -O2 office_film_op.c -o office_film_op
 *   $(pkg-config --cflags --libs freetype2) -lm      (needs libfreetype, zlib not needed). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <signal.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#define MAXA 16        /* actors */
#define MAXSEG 48      /* walk segments per actor */
#define MAXEV 48       /* facing events / gestures per actor */
#define MAXB 320       /* bubbles (SAY + THINK) */
#define MAXCAM 96
#define MAXT 12
#define MAXP 160
#define MAXM 4
#define MAXTXT 256     /* text image cache */
#define MAXERR 64

typedef struct { double t0, t1, x0, y0, x1, y1; int dir; } Seg;
typedef struct { double t0, t1; int kind; } Ev;                  /* gesture: kind 1 hop 2 dance 3 sway 4 slump */
typedef struct { double t; int dir; } Face;
typedef struct {
    char id[32], sprite[96], label[64]; int size, mono, facing0; double x0, y0;
    unsigned char *rgba; int rgba_ok;                              /* the sprite, loaded once */
    Seg seg[MAXSEG]; int nseg; Face face[MAXEV]; int nface; Ev gest[MAXEV]; int ngest;
} Actor;
typedef struct { double t0, t1; int actor, think; char text[512]; char wav[256]; double wavdur; } Bubble;
typedef struct { double t0, t1, cx0, cy0, z0, cx1, cy1, z1; } Cam;
typedef struct { double t0, t1; char big[160], small[160]; } Title;
typedef struct { char kind[16]; double x, y, w, h; char arg[160]; } Prop;
typedef struct { char file[256]; double level, t0; } Music;
typedef struct { int size, bold; char s[512]; int w, h, base; unsigned char *a; } TImg;

static struct {
    char name[96]; int W, H, fps; double secs;
    char font[256], fontb[256], sprites[256];
    Actor A[MAXA]; int nA;
    Bubble B[MAXB]; int nB;
    Cam C[MAXCAM]; int nC;
    Title T[MAXT]; int nT;
    Prop P[MAXP]; int nP;
    Music M[MAXM]; int nM;
    char errs[MAXERR][200]; int nerr;
} S;
static FT_Library ftlib; static FT_Face ff[2]; static int ft_ok;
static TImg timg[MAXTXT]; static int ntimg;

/* ---------- small helpers ---------- */
static char *trim(char *s) {
    while (*s && isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    return s;
}
static int split(char *l, char **f, int max) {
    int n = 0;
    while (n < max) {
        f[n++] = l;
        char *b = strchr(l, '|');
        if (!b) break;
        *b = 0; l = b + 1;
    }
    for (int i = 0; i < n; i++) f[i] = trim(f[i]);
    return n;
}
static void problem(int line, const char *what) {
    if (S.nerr < MAXERR) snprintf(S.errs[S.nerr++], sizeof S.errs[0], "line %d: %s", line, what);
}
static double ease(double u) { if (u <= 0) return 0; if (u >= 1) return 1; return u * u * (3 - 2 * u); }
static void hex_rgb(const char *h, unsigned char *r, unsigned char *g, unsigned char *b, unsigned char dr, unsigned char dg, unsigned char db) {
    unsigned v = 0; int ok = 0;
    if (h && strlen(h) == 6) { char *e; v = (unsigned)strtoul(h, &e, 16); ok = (*e == 0); }
    if (ok) { *r = (v >> 16) & 255; *g = (v >> 8) & 255; *b = v & 255; } else { *r = dr; *g = dg; *b = db; }
}
static unsigned hash32(unsigned x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }

/* ---------- the frame ---------- */
static unsigned char *WB;   /* world buffer, RGB, W*H*3 */
static void put(int x, int y, unsigned char r, unsigned char g, unsigned char b, int a) {
    if (x < 0 || y < 0 || x >= S.W || y >= S.H || a <= 0) return;
    unsigned char *p = WB + ((size_t)y * S.W + x) * 3;
    if (a >= 255) { p[0] = r; p[1] = g; p[2] = b; return; }
    p[0] = (unsigned char)((r * a + p[0] * (255 - a)) / 255);
    p[1] = (unsigned char)((g * a + p[1] * (255 - a)) / 255);
    p[2] = (unsigned char)((b * a + p[2] * (255 - a)) / 255);
}
static void rect(double x, double y, double w, double h, unsigned char r, unsigned char g, unsigned char b, int a) {
    int x0 = (int)floor(x), y0 = (int)floor(y), x1 = (int)ceil(x + w), y1 = (int)ceil(y + h);
    for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) put(xx, yy, r, g, b, a);
}
static void ellipse(double cx, double cy, double rx, double ry, unsigned char r, unsigned char g, unsigned char b, int a) {
    for (int yy = (int)floor(cy - ry); yy <= (int)ceil(cy + ry); yy++)
        for (int xx = (int)floor(cx - rx); xx <= (int)ceil(cx + rx); xx++) {
            double dx = (xx + 0.5 - cx) / rx, dy = (yy + 0.5 - cy) / ry;
            if (dx * dx + dy * dy <= 1.0) put(xx, yy, r, g, b, a);
        }
}
static void rrect(double x, double y, double w, double h, double rad, unsigned char r, unsigned char g, unsigned char b, int a) {
    rect(x + rad, y, w - 2 * rad, h, r, g, b, a);
    rect(x, y + rad, w, h - 2 * rad, r, g, b, a);
    ellipse(x + rad, y + rad, rad, rad, r, g, b, a); ellipse(x + w - rad, y + rad, rad, rad, r, g, b, a);
    ellipse(x + rad, y + h - rad, rad, rad, r, g, b, a); ellipse(x + w - rad, y + h - rad, rad, rad, r, g, b, a);
}
static void line(double x0, double y0, double x1, double y1, unsigned char r, unsigned char g, unsigned char b) {
    int n = (int)(fabs(x1 - x0) + fabs(y1 - y0)) + 1;
    for (int i = 0; i <= n; i++) { double u = (double)i / n; put((int)lround(x0 + (x1 - x0) * u), (int)lround(y0 + (y1 - y0) * u), r, g, b, 255); }
}

/* ---------- text (FreeType, cached per line) ---------- */
static int ft_init(void) {
    if (ft_ok) return 1;
    if (FT_Init_FreeType(&ftlib)) return 0;
    if (FT_New_Face(ftlib, S.font, 0, &ff[0])) return 0;
    if (FT_New_Face(ftlib, S.fontb[0] ? S.fontb : S.font, 0, &ff[1])) return 0;
    ft_ok = 1; return 1;
}
static size_t utf8_next(const char *s, size_t i, unsigned *cp) {
    unsigned char c = (unsigned char)s[i];
    if (c < 0x80) { *cp = c; return i + 1; }
    if ((c >> 5) == 6 && s[i + 1]) { *cp = ((c & 31u) << 6) | (s[i + 1] & 63u); return i + 2; }
    if ((c >> 4) == 14 && s[i + 1] && s[i + 2]) { *cp = ((c & 15u) << 12) | ((s[i + 1] & 63u) << 6) | (s[i + 2] & 63u); return i + 3; }
    *cp = '?'; return i + 1;
}
static TImg *text_img(int size, int bold, const char *s) {
    for (int i = 0; i < ntimg; i++) if (timg[i].size == size && timg[i].bold == bold && !strcmp(timg[i].s, s)) return &timg[i];
    if (ntimg >= MAXTXT || !ft_init()) return NULL;
    FT_Face f = ff[bold ? 1 : 0];
    FT_Set_Pixel_Sizes(f, 0, size);
    int base = (int)(f->size->metrics.ascender >> 6), h = (int)((f->size->metrics.ascender - f->size->metrics.descender) >> 6) + 2;
    if (h < size) h = size + 2;
    int w = 0; size_t i = 0; unsigned cp;
    while (s[i]) { i = utf8_next(s, i, &cp); if (FT_Load_Char(f, cp, FT_LOAD_DEFAULT)) continue; w += (int)(f->glyph->advance.x >> 6); }
    if (w < 1) w = 1;
    TImg *t = &timg[ntimg++];
    t->size = size; t->bold = bold; snprintf(t->s, sizeof t->s, "%s", s); t->w = w + 4; t->h = h; t->base = base;
    t->a = calloc((size_t)t->w * t->h, 1);
    int pen = 2; i = 0;
    while (s[i]) {
        i = utf8_next(s, i, &cp);
        if (FT_Load_Char(f, cp, FT_LOAD_RENDER)) continue;
        FT_GlyphSlot g = f->glyph;
        for (unsigned r = 0; r < g->bitmap.rows; r++) for (unsigned c = 0; c < g->bitmap.width; c++) {
            int x = pen + g->bitmap_left + (int)c, y = base - g->bitmap_top + (int)r;
            if (x < 0 || y < 0 || x >= t->w || y >= t->h) continue;
            unsigned char v = g->bitmap.buffer[r * g->bitmap.pitch + c];
            if (v > t->a[y * t->w + x]) t->a[y * t->w + x] = v;
        }
        pen += (int)(g->advance.x >> 6);
    }
    return t;
}
/* width only: sums the advances, caches nothing (wrap asks for many prefixes) */
static int text_w(int size, int bold, const char *s) {
    if (!ft_init()) return 0;
    FT_Face f = ff[bold ? 1 : 0];
    FT_Set_Pixel_Sizes(f, 0, size);
    int w = 4; size_t i = 0; unsigned cp;
    while (s[i]) { i = utf8_next(s, i, &cp); if (!FT_Load_Char(f, cp, FT_LOAD_DEFAULT)) w += (int)(f->glyph->advance.x >> 6); }
    return w;
}
static void text_draw(int size, int bold, const char *s, double x, double y, unsigned char r, unsigned char g, unsigned char b, int alpha) {
    TImg *t = text_img(size, bold, s); if (!t) return;
    for (int yy = 0; yy < t->h; yy++) for (int xx = 0; xx < t->w; xx++) {
        int a = t->a[yy * t->w + xx]; if (!a) continue;
        put((int)lround(x) + xx, (int)lround(y) + yy, r, g, b, a * alpha / 255);
    }
}
/* wrap into lines no wider than maxw; returns the number of lines (max 8) */
static int wrap(const char *text, int size, int bold, int maxw, char out[8][256]) {
    int n = 0; char cur[256] = ""; char word[256];
    const char *p = text;
    while (*p) {
        while (*p == ' ') p++;
        if (!*p) break;
        int k = 0; while (*p && *p != ' ' && k < 255) word[k++] = *p++; word[k] = 0;
        char trial[256]; snprintf(trial, sizeof trial, cur[0] ? "%s %s" : "%s%s", cur, word);
        if (cur[0] && text_w(size, bold, trial) > maxw) {
            if (n < 8) snprintf(out[n++], 256, "%s", cur);
            snprintf(cur, sizeof cur, "%s", word);
        } else snprintf(cur, sizeof cur, "%s", trial);
    }
    if (cur[0] && n < 8) snprintf(out[n++], 256, "%s", cur);
    return n;
}

/* ---------- sprites ---------- */
static void blit_sprite(const unsigned char *spr, int ssz, double feet_x, double feet_y, int h, int flip, int mono, int dim) {
    int dw = h, dh = h;
    int left = (int)lround(feet_x - dw / 2.0), top = (int)lround(feet_y - dh);
    for (int dy = 0; dy < dh; dy++) for (int dx = 0; dx < dw; dx++) {
        int sx = (int)((dx + 0.5) * ssz / dw), sy = (int)((dy + 0.5) * ssz / dh);
        if (flip) sx = ssz - 1 - sx;
        const unsigned char *p = spr + ((size_t)sy * ssz + sx) * 4;
        if (p[3] < 8) continue;
        int r = p[0], g = p[1], b = p[2];
        if (mono) { int l = (int)(0.3 * r + 0.59 * g + 0.11 * b); r = g = b = l; }
        r = r * dim / 255; g = g * dim / 255; b = b * dim / 255;
        put(left + dx, top + dy, (unsigned char)r, (unsigned char)g, (unsigned char)b, p[3]);
    }
}

/* ---------- scene parsing ---------- */
static int parse_time(const char *s, double *t) { char *e; *t = strtod(s, &e); return *e == 0 && s[0] != 0; }
/* a time: "12.5" = absolute seconds; "+0.6" = the END of the last bubble plus 0.6 s (so a line's length sets the rhythm, and
 * "+1.8" after a line is an awkward pause you can hear). Before any bubble "+x" counts from 0. */
static int rel_time(const char *tok, double *t) {
    if (tok[0] == '+') { double d; if (!parse_time(tok + 1, &d)) return 0; *t = (S.nB ? S.B[S.nB - 1].t1 : 0) + d; return 1; }
    return parse_time(tok, t);
}
static int find_actor(const char *id) { for (int i = 0; i < S.nA; i++) if (!strcmp(S.A[i].id, id)) return i; return -1; }
static double wav_seconds(const char *path, int *ok);

static void actor_pos(const Actor *a, double t, double *x, double *y, int *moving, int *dir) {
    double px = a->x0, py = a->y0; *moving = 0; *dir = 0;
    for (int i = 0; i < a->nseg; i++) {
        const Seg *s = &a->seg[i];
        if (t < s->t0) break;
        if (t >= s->t1) { px = s->x1; py = s->y1; continue; }
        double u = ease((t - s->t0) / (s->t1 - s->t0));
        px = s->x0 + (s->x1 - s->x0) * u; py = s->y0 + (s->y1 - s->y0) * u;
        *moving = 1; *dir = s->dir; break;
    }
    *x = px; *y = py;
}
static int facing_at(const Actor *a, double t) {
    int f = a->facing0; double best = -1e9;
    for (int i = 0; i < a->nface; i++) if (a->face[i].t <= t && a->face[i].t > best) { best = a->face[i].t; f = a->face[i].dir; }
    for (int i = 0; i < a->nseg; i++) if (a->seg[i].t0 <= t && a->seg[i].dir && a->seg[i].t0 > best) { best = a->seg[i].t0; f = a->seg[i].dir; }
    return f;
}
static void cam_at(double t, double *cx, double *cy, double *z) {
    *cx = S.W / 2.0; *cy = S.H / 2.0; *z = 1.0;
    for (int i = 0; i < S.nC; i++) {
        const Cam *c = &S.C[i];
        if (t < c->t0) break;
        if (t >= c->t1) { *cx = c->cx1; *cy = c->cy1; *z = c->z1; continue; }
        double u = ease((t - c->t0) / (c->t1 - c->t0));
        *cx = c->cx0 + (c->cx1 - c->cx0) * u; *cy = c->cy0 + (c->cy1 - c->cy0) * u; *z = c->z0 + (c->z1 - c->z0) * u;
        break;
    }
}

/* the screen box of a bubble for a speaker standing at (ax, feet ay) at time t: used by the renderer AND --check */
typedef struct { int x, y, w, h, nl, tail_x; char lines[8][256]; } Box;
static void bubble_box(const Bubble *b, Box *bx, double t) {
    const Actor *a = &S.A[b->actor];
    double x, y; int mv, dir; actor_pos(a, t, &x, &y, &mv, &dir);
    int size = 24, maxw = 360;
    bx->nl = wrap(b->text, size, b->think, maxw, bx->lines);
    int tw = 0; for (int i = 0; i < bx->nl; i++) { int w = text_w(size, b->think, bx->lines[i]); if (w > tw) tw = w; }
    bx->w = tw + 30; bx->h = bx->nl * 30 + 18;
    const int headh = 170;                              /* the sprite is drawn 170 px tall (SPRITE_H) */
    double ax = x, ay = y - headh - 14;                 /* tail tip above the head */
    bx->tail_x = (int)lround(ax);
    bx->x = (int)lround(ax - bx->w / 2.0); bx->y = (int)lround(ay - bx->h - 12);
    if (bx->x < 10) bx->x = 10;
    if (bx->x + bx->w > S.W - 10) bx->x = S.W - 10 - bx->w;
    if (bx->y < 60) bx->y = 60;                         /* keep under the banner band */
}

/* ---------- load a wav (PCM 16) as float mono, any rate ---------- */
typedef struct { int rate, ch; long n; float *s; } Wav;
static int wav_load(const char *path, Wav *w) {
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *b = malloc(sz > 0 ? (size_t)sz : 1);
    if (!b || fread(b, 1, sz, f) != (size_t)sz) { fclose(f); free(b); return 0; }
    fclose(f);
    int rate = 0, ch = 0, bits = 0; long data_off = -1, data_len = 0;
    if (sz < 12 || memcmp(b, "RIFF", 4) || memcmp(b + 8, "WAVE", 4)) { free(b); return 0; }
    long p = 12;
    while (p + 8 <= sz) {
        unsigned clen = b[p + 4] | (b[p + 5] << 8) | (b[p + 6] << 16) | ((unsigned)b[p + 7] << 24);
        if (!memcmp(b + p, "fmt ", 4) && p + 24 <= sz) {
            ch = b[p + 10] | (b[p + 11] << 8);
            rate = b[p + 12] | (b[p + 13] << 8) | (b[p + 14] << 16) | (b[p + 15] << 24);
            bits = b[p + 22] | (b[p + 23] << 8);
        } else if (!memcmp(b + p, "data", 4)) {
            data_off = p + 8; data_len = (long)clen; if (data_off + data_len > sz) data_len = sz - data_off; break;
        }
        p += 8 + clen + (clen & 1);
    }
    if (data_off < 0 || rate <= 0 || ch < 1 || ch > 2 || bits != 16) { free(b); return 0; }
    long frames = data_len / (2 * ch);
    w->rate = rate; w->ch = ch; w->n = frames; w->s = malloc(sizeof(float) * (size_t)(frames > 0 ? frames : 1));
    for (long i = 0; i < frames; i++) {
        double acc = 0;
        for (int c = 0; c < ch; c++) { long o = data_off + (i * ch + c) * 2; acc += (short)(b[o] | (b[o + 1] << 8)); }
        w->s[i] = (float)(acc / ch / 32768.0);
    }
    free(b); return 1;
}
static double wav_seconds(const char *path, int *ok) {
    Wav w; *ok = wav_load(path, &w);
    if (!*ok) return 0;
    double d = (double)w.n / w.rate; free(w.s); return d;
}

/* ---------- scene load ---------- */
static void load_scene(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr, "cannot read scene %s\n", path); exit(2); }
    memset(&S, 0, sizeof S);
    S.W = 1280; S.H = 720; S.fps = 24; S.secs = 10; strcpy(S.name, "film");
    char line[1024]; int ln = 0;
    while (fgets(line, sizeof line, f)) {
        ln++;
        char *h = strchr(line, '#'); if (h) *h = 0;
        char *f2[14]; char *l = trim(line); if (!*l) continue;
        int n = split(l, f2, 14);
        if (!strcmp(f2[0], "FILM") && n >= 6) {
            snprintf(S.name, sizeof S.name, "%s", f2[1]); S.W = atoi(f2[2]); S.H = atoi(f2[3]); S.fps = atoi(f2[4]);
            S.secs = strcmp(f2[5], "auto") ? atof(f2[5]) : -1;      /* auto = the last thing ends, plus 1.5 s */
            if (S.W < 16 || S.H < 16 || (S.W & 1) || (S.H & 1) || S.fps < 1 || S.fps > 60 || (S.secs <= 0 && S.secs != -1)) problem(ln, "FILM sizes or fps out of range");
        } else if (!strcmp(f2[0], "FONT") && n >= 2) {
            if (!S.font[0]) snprintf(S.font, sizeof S.font, "%s", f2[1]); else snprintf(S.fontb, sizeof S.fontb, "%s", f2[1]);
        } else if (!strcmp(f2[0], "SPRITES") && n >= 2) {
            snprintf(S.sprites, sizeof S.sprites, "%s", f2[1]);
        } else if (!strcmp(f2[0], "ACTOR") && n >= 8) {
            if (S.nA >= MAXA) { problem(ln, "too many ACTOR rows"); continue; }
            Actor *a = &S.A[S.nA++];
            snprintf(a->id, sizeof a->id, "%s", f2[1]); snprintf(a->sprite, sizeof a->sprite, "%s", f2[2]);
            a->size = atoi(f2[3]); snprintf(a->label, sizeof a->label, "%s", f2[4]);
            a->x0 = atof(f2[5]); a->y0 = atof(f2[6]); a->facing0 = (f2[7][0] == 'l') ? -1 : 1;
            a->mono = (n >= 9 && !strcmp(f2[8], "mono"));
            if (find_actor(a->id) != (int)(a - S.A)) problem(ln, "ACTOR id used twice");
        } else if (!strcmp(f2[0], "WALK") && n >= 6) {
            int i = find_actor(f2[2]); double t, x, y, d;
            if (i < 0 || !rel_time(f2[1], &t) || !parse_time(f2[3], &x) || !parse_time(f2[4], &y) || !parse_time(f2[5], &d) || d <= 0) { problem(ln, "WALK: unknown actor or bad number"); continue; }
            Actor *a = &S.A[i];
            if (a->nseg >= MAXSEG) { problem(ln, "too many WALK rows"); continue; }
            double sx = a->nseg ? a->seg[a->nseg - 1].x1 : a->x0, sy = a->nseg ? a->seg[a->nseg - 1].y1 : a->y0;
            double last_end = a->nseg ? a->seg[a->nseg - 1].t1 : 0;
            if (t < last_end) { problem(ln, "WALK starts before the actor's last walk ends"); continue; }
            Seg *s = &a->seg[a->nseg++];
            s->t0 = t; s->t1 = t + d; s->x0 = sx; s->y0 = sy; s->x1 = x; s->y1 = y;
            s->dir = (x > sx + 0.5) ? 1 : (x < sx - 0.5) ? -1 : 0;
        } else if (!strcmp(f2[0], "FACE") && n >= 4) {
            int i = find_actor(f2[2]); double t;
            if (i < 0 || !parse_time(f2[1], &t)) { problem(ln, "FACE: unknown actor or bad time"); continue; }
            Actor *a = &S.A[i]; if (a->nface < MAXEV) { a->face[a->nface].t = t; a->face[a->nface].dir = (f2[3][0] == 'l') ? -1 : 1; a->nface++; }
        } else if (!strcmp(f2[0], "GESTURE") && n >= 5) {
            int i = find_actor(f2[2]); double t, d;
            if (i < 0 || !rel_time(f2[1], &t) || !parse_time(f2[4], &d) || d <= 0) { problem(ln, "GESTURE: unknown actor or bad number"); continue; }
            int k = !strcmp(f2[3], "hop") ? 1 : !strcmp(f2[3], "dance") ? 2 : !strcmp(f2[3], "sway") ? 3 : !strcmp(f2[3], "slump") ? 4 : 0;
            if (!k) { problem(ln, "GESTURE kind must be hop dance sway or slump"); continue; }
            Actor *a = &S.A[i]; if (a->ngest < MAXEV) { a->gest[a->ngest].t0 = t; a->gest[a->ngest].t1 = t + d; a->gest[a->ngest].kind = k; a->ngest++; }
        } else if ((!strcmp(f2[0], "SAY") && n >= 5) || (!strcmp(f2[0], "THINK") && n >= 5)) {
            int think = f2[0][0] == 'T'; double t = 0, d = 0;
            int i = find_actor(f2[2]);
            if (i < 0 || !rel_time(f2[1], &t)) { problem(ln, "SAY/THINK: unknown actor or bad time"); continue; }
            if (S.nB >= MAXB) { problem(ln, "too many bubbles"); continue; }
            Bubble *b = &S.B[S.nB];
            memset(b, 0, sizeof *b);
            b->actor = i; b->think = think; b->t0 = t;
            snprintf(b->text, sizeof b->text, "%s", f2[3]);
            if (think) {
                if (n < 5 || !parse_time(f2[4], &d) || d <= 0) { problem(ln, "THINK needs a dur"); continue; }
                b->t1 = t + d;
            } else {
                snprintf(b->wav, sizeof b->wav, "%s", n >= 5 ? f2[4] : "-");
                if (!strcmp(b->wav, "-")) {
                    if (n < 6 || !parse_time(f2[5], &d) || d <= 0) { problem(ln, "silent SAY is a FAIL: give a wav, or use THINK"); }
                    b->t1 = t + (d > 0 ? d : 2.0); b->wavdur = 0;
                } else {
                    int ok = 0; b->wavdur = wav_seconds(b->wav, &ok);
                    if (!ok) { problem(ln, "SAY wav missing or not 16-bit PCM"); b->wavdur = 1; }
                    b->t1 = t + b->wavdur + 0.35;
                }
            }
            if (!think && b->wav[0] == '-') b->wav[0] = 0;
            S.nB++;
        } else if (!strcmp(f2[0], "CAM") && n >= 6) {
            double t, cx, cy, z, d;
            if (!rel_time(f2[1], &t) || !parse_time(f2[2], &cx) || !parse_time(f2[3], &cy) || !parse_time(f2[4], &z) || !parse_time(f2[5], &d) || d <= 0) { problem(ln, "CAM: bad number"); continue; }
            if (z < 0.6 || z > 2.0) problem(ln, "CAM zoom must be 0.6..2");
            if (S.nC >= MAXCAM) { problem(ln, "too many CAM rows"); continue; }
            Cam *c = &S.C[S.nC];
            if (S.nC) { c->cx0 = S.C[S.nC - 1].cx1; c->cy0 = S.C[S.nC - 1].cy1; c->z0 = S.C[S.nC - 1].z1; }
            else { c->cx0 = S.W / 2.0; c->cy0 = S.H / 2.0; c->z0 = 1.0; }
            c->t0 = t; c->t1 = t + d; c->cx1 = cx; c->cy1 = cy; c->z1 = z; S.nC++;
        } else if (!strcmp(f2[0], "TITLE") && n >= 4) {
            double t, d;
            if (!rel_time(f2[1], &t) || !parse_time(f2[2], &d) || d <= 0 || S.nT >= MAXT) { problem(ln, "TITLE: bad row"); continue; }
            Title *ti = &S.T[S.nT++]; ti->t0 = t; ti->t1 = t + d;
            snprintf(ti->big, sizeof ti->big, "%s", f2[3]); snprintf(ti->small, sizeof ti->small, "%s", n >= 5 ? f2[4] : "");
        } else if (!strcmp(f2[0], "PROP") && n >= 2) {
            if (S.nP >= MAXP) { problem(ln, "too many PROP rows"); continue; }
            Prop *p = &S.P[S.nP++];
            snprintf(p->kind, sizeof p->kind, "%s", f2[1]);
            p->x = n > 2 ? atof(f2[2]) : 0; p->y = n > 3 ? atof(f2[3]) : 0; p->w = n > 4 ? atof(f2[4]) : 0; p->h = n > 5 ? atof(f2[5]) : 0;
            snprintf(p->arg, sizeof p->arg, "%s", n > 6 ? f2[6] : "");
            static const char *K[] = {"wall","floor","window","skyline","stars","desk","monitor","table","cake","balloon","disco","lights","banner","plant",0};
            int ok = 0; for (int k = 0; K[k]; k++) if (!strcmp(K[k], p->kind)) ok = 1;
            if (!ok) problem(ln, "PROP kind unknown");
        } else if (!strcmp(f2[0], "MUSIC") && n >= 3) {
            if (S.nM >= MAXM) { problem(ln, "too many MUSIC rows"); continue; }
            Music *m = &S.M[S.nM++];
            snprintf(m->file, sizeof m->file, "%s", f2[1]); m->level = atof(f2[2]); m->t0 = n > 3 ? atof(f2[3]) : 0;
        } else {
            problem(ln, "unknown row or wrong field count");
        }
    }
    fclose(f);
    if (!S.font[0]) problem(0, "no FONT row");
    if (S.secs < 0) {                                   /* FILM ... auto: the last thing ends, plus 1.5 s */
        double end = 0;
        for (int i = 0; i < S.nB; i++) if (S.B[i].t1 > end) end = S.B[i].t1;
        for (int i = 0; i < S.nC; i++) if (S.C[i].t1 > end) end = S.C[i].t1;
        for (int i = 0; i < S.nT; i++) if (S.T[i].t1 > end) end = S.T[i].t1;
        for (int i = 0; i < S.nA; i++) {
            for (int k = 0; k < S.A[i].nseg; k++) if (S.A[i].seg[k].t1 > end) end = S.A[i].seg[k].t1;
            for (int k = 0; k < S.A[i].ngest; k++) if (S.A[i].gest[k].t1 > end) end = S.A[i].gest[k].t1;
        }
        S.secs = end + 1.5;
    }
}

/* ---------- drawing one frame of the WORLD ---------- */
static void draw_prop(const Prop *p, double t) {
    unsigned char r, g, b;
    if (!strcmp(p->kind, "wall")) { hex_rgb(p->arg, &r, &g, &b, 43, 51, 80); rect(p->x, p->y, p->w, p->h, r, g, b, 255); }
    else if (!strcmp(p->kind, "floor")) {
        hex_rgb(p->arg, &r, &g, &b, 138, 106, 74); rect(p->x, p->y, p->w, p->h, r, g, b, 255);
        for (double y = p->y + 36; y < p->y + p->h; y += 36) rect(p->x, y, p->w, 2, (unsigned char)(r * 0.8), (unsigned char)(g * 0.8), (unsigned char)(b * 0.8), 255);
    } else if (!strcmp(p->kind, "window")) {
        rect(p->x - 6, p->y - 6, p->w + 12, p->h + 12, 230, 230, 230, 255);
        for (int yy = 0; yy < (int)p->h; yy++) { int k = 14 + yy * 40 / (int)(p->h ? p->h : 1); rect(p->x, p->y + yy, p->w, 1, (unsigned char)(k), (unsigned char)(k + 18), (unsigned char)(k + 60), 255); }
        rect(p->x + p->w / 2 - 3, p->y, 6, p->h, 230, 230, 230, 255); rect(p->x, p->y + p->h / 2 - 3, p->w, 6, 230, 230, 230, 255);
    } else if (!strcmp(p->kind, "skyline")) {
        for (int x = (int)p->x; x < p->x + p->w; x += 36) {
            unsigned hh = hash32((unsigned)x * 2654435761u); int bh = 40 + (int)(hh % 90);
            rect(x, p->y + p->h - bh, 30, bh, 22, 28, 48, 255);
            for (int wy = (int)p->y + (int)p->h - bh + 8; wy < p->y + p->h - 8; wy += 16)
                if (hash32((unsigned)(x * 31 + wy)) % 3 == 0) rect(x + 8, wy, 6, 6, 255, 214, 112, 255);
        }
    } else if (!strcmp(p->kind, "stars")) {
        for (int i = 0; i < 60; i++) {
            unsigned hh = hash32((unsigned)i * 977u + 13u);
            double x = p->x + (hh % (unsigned)(p->w ? p->w : 1)), y = p->y + (hash32(hh) % (unsigned)(p->h ? p->h : 1));
            int a = 120 + (int)(120 * (0.5 + 0.5 * sin(t * 2.3 + i)));
            put((int)x, (int)y, 255, 255, 240, a);
        }
    } else if (!strcmp(p->kind, "desk")) {
        hex_rgb(p->arg, &r, &g, &b, 120, 90, 60); rect(p->x, p->y, p->w, p->h, r, g, b, 255);
        rect(p->x + 6, p->y + p->h, 8, 40, 70, 50, 35, 255); rect(p->x + p->w - 14, p->y + p->h, 8, 40, 70, 50, 35, 255);
    } else if (!strcmp(p->kind, "monitor")) {
        rect(p->x, p->y, p->w, p->h, 30, 32, 40, 255); rect(p->x + 4, p->y + 4, p->w - 8, p->h - 10, 60, 120, 190, 255);
        rect(p->x + p->w / 2 - 4, p->y + p->h, 8, 10, 30, 32, 40, 255);
    } else if (!strcmp(p->kind, "table")) {
        hex_rgb(p->arg, &r, &g, &b, 245, 245, 250);
        rect(p->x + 8, p->y + p->h, 10, 80, 90, 90, 100, 255); rect(p->x + p->w - 18, p->y + p->h, 10, 80, 90, 90, 100, 255);
        rect(p->x, p->y, p->w, p->h, r, g, b, 255);
        for (double x = p->x + 20; x < p->x + p->w; x += 60) rect(x, p->y, 4, p->h, (unsigned char)(r - 40), (unsigned char)(g - 40), (unsigned char)(b - 30), 255);
    } else if (!strcmp(p->kind, "cake")) {
        rect(p->x, p->y, p->w, p->h, 250, 246, 240, 255);
        rect(p->x, p->y - 6, p->w, 8, 255, 120, 170, 255);
        for (int i = 0; i < 3; i++) {
            double cx = p->x + p->w * (0.25 + 0.25 * i);
            rect(cx - 3, p->y - 26, 6, 20, 250, 200, 90, 255);
            double f = 0.6 + 0.4 * sin(t * 13.0 + i * 2.1);
            ellipse(cx, p->y - 30, 4 * f, 7 * f, 255, 170, 40, 230);
        }
    } else if (!strcmp(p->kind, "balloon")) {
        hex_rgb(p->arg, &r, &g, &b, 230, 60, 90);
        double bob = sin(t * 0.9 + p->x) * 6;
        line(p->x, p->y + p->h + bob, p->x, p->y + p->h + 60 + bob, 200, 200, 200);
        ellipse(p->x, p->y + bob, p->w, p->h, r, g, b, 255);
        ellipse(p->x - p->w * 0.3, p->y - p->h * 0.35 + bob, p->w * 0.22, p->h * 0.18, 255, 255, 255, 110);
    } else if (!strcmp(p->kind, "disco")) {
        ellipse(p->x, p->y, p->w, p->w, 200, 200, 210, 255);
        for (int i = 0; i < 24; i++) {
            double a = i * 0.5236 + t * 0.6, rr = p->w * 0.7;
            ellipse(p->x + cos(a) * rr, p->y + sin(a) * rr * 0.5, 3, 3, 255, 255, 255, 220);
        }
        for (int i = 0; i < 6; i++) {                       /* light spots that move across the floor */
            double sx = p->x + sin(t * 0.7 + i) * 420, sy = 560 + cos(t * 0.5 + i * 1.3) * 70;
            ellipse(sx, sy, 22, 10, 255, 240, 200, 40);
        }
    } else if (!strcmp(p->kind, "lights")) {
        int n = (int)(p->w / 26);
        for (int i = 0; i <= n; i++) {
            double x = p->x + i * 26.0, y = p->y + sin(i * 0.4) * 6 + (i % 2 ? 4 : 0);
            static const unsigned char C[5][3] = {{255,90,90},{255,220,80},{110,230,140},{110,170,255},{230,120,255}};
            int k = (i + (int)(t * 2)) % 5; int a = 150 + (int)(105 * (0.5 + 0.5 * sin(t * 4 + i)));
            ellipse(x, y, 5, 6, C[k][0], C[k][1], C[k][2], a);
        }
    } else if (!strcmp(p->kind, "banner")) {
        rect(p->x, p->y, p->w, p->h, 40, 30, 70, 255);
        int sz = (int)(p->h * 0.62); if (sz < 12) sz = 12;
        int tw = text_w(sz, 1, p->arg);
        text_draw(sz, 1, p->arg, p->x + (p->w - tw) / 2.0, p->y + (p->h - sz) / 2.0 - 2, 255, 214, 96, 255);
    } else if (!strcmp(p->kind, "plant")) {
        rect(p->x, p->y, p->w, p->h, 150, 90, 60, 255);
        ellipse(p->x + p->w / 2, p->y - 18, p->w * 0.7, 24, 60, 150, 80, 255);
        ellipse(p->x + p->w / 2 - 14, p->y - 40, p->w * 0.4, 18, 70, 170, 90, 255);
    }
}
static void draw_bubble(const Bubble *b, double t) {
    Box bx; bubble_box(b, &bx, t);
    const int size = 24;
    if (b->think) {
        for (int i = 0; i < 3; i++) ellipse(bx.tail_x - 10 - i * 14, bx.y + bx.h + 14 + i * 10, 8 - i, 7 - i, 255, 255, 255, 240);
        ellipse(bx.x + bx.w / 2.0, bx.y + bx.h / 2.0, bx.w / 2.0, bx.h / 2.0 + 4, 255, 255, 255, 240);
    } else {
        rrect(bx.x - 2, bx.y - 2, bx.w + 4, bx.h + 4, 14, 20, 20, 28, 255);
        rrect(bx.x, bx.y, bx.w, bx.h, 13, 255, 255, 255, 255);
        /* the pointer: a white triangle from the bottom edge down to the speaker's head (base 22 px, 16 px tall) */
        for (int k = 0; k < 16; k++) {
            double hw = 11.0 * (1.0 - k / 16.0), yy = bx.y + bx.h + k - 1;
            line(bx.tail_x - hw, yy, bx.tail_x + hw, yy, 255, 255, 255);
        }
    }
    for (int i = 0; i < bx.nl; i++)
        text_draw(size, b->think, bx.lines[i], bx.x + 15, bx.y + 9 + i * 30, b->think ? 60 : 20, b->think ? 60 : 20, b->think ? 90 : 30, 255);
}

static void draw_frame_world(double t) {
    memset(WB, 24, (size_t)S.W * S.H * 3);
    for (int i = 0; i < S.nP; i++) if (!strcmp(S.P[i].kind, "wall") || !strcmp(S.P[i].kind, "floor")) draw_prop(&S.P[i], t);
    for (int i = 0; i < S.nP; i++) if (strcmp(S.P[i].kind, "wall") && strcmp(S.P[i].kind, "floor")) draw_prop(&S.P[i], t);
    /* who is talking now: they bob and are bright; the others are dimmed */
    int talking[MAXA] = {0}, any = 0;
    for (int i = 0; i < S.nB; i++) if (t >= S.B[i].t0 && t < S.B[i].t1) { talking[S.B[i].actor] = 1; any = 1; }
    /* draw actors in depth order (feet y) */
    int order[MAXA], no = S.nA;
    for (int i = 0; i < no; i++) order[i] = i;
    for (int i = 0; i < no; i++) for (int j = i + 1; j < no; j++) {
        double yi, yj, xx; int m, d;
        actor_pos(&S.A[order[i]], t, &xx, &yi, &m, &d); actor_pos(&S.A[order[j]], t, &xx, &yj, &m, &d);
        if (yj < yi) { int tmp = order[i]; order[i] = order[j]; order[j] = tmp; }
    }
    for (int k = 0; k < no; k++) {
        int i = order[k]; const Actor *a = &S.A[i];
        double x, y; int mv, dir; actor_pos(a, t, &x, &y, &mv, &dir);
        int face = facing_at(a, t);
        double bob = 0, sway = 0, lift = 0;
        if (talking[i]) bob = -fabs(sin(t * 2 * M_PI * 2.6)) * 5;
        if (mv) bob += -fabs(sin(t * 2 * M_PI * 3.2)) * 7;
        for (int g = 0; g < a->ngest; g++) {
            const Ev *e = &a->gest[g];
            if (t < e->t0 || t >= e->t1) continue;
            double u = (t - e->t0) / (e->t1 - e->t0);
            if (e->kind == 1) bob += -fabs(sin(u * M_PI * 3)) * 26;
            else if (e->kind == 2) { bob += -fabs(sin(u * M_PI * 6)) * 18; sway = sin(u * M_PI * 6) * 10; }
            else if (e->kind == 3) sway = sin(u * M_PI * 4) * 12;
            else if (e->kind == 4) lift = 10;
        }
        int dim = (any && !talking[i]) ? 190 : 255;
        if (!talking[i] && !any) dim = 255;
        /* shadow */
        ellipse(x, y, 52, 10, 0, 0, 0, 70);
        if (a->rgba_ok) blit_sprite(a->rgba, a->size, x + sway, y + lift, 170, face < 0, a->mono, dim);
        /* name plate */
        int lw = text_w(20, 1, a->label);
        rrect(x - lw / 2.0 - 8, y + 6, lw + 16, 28, 8, 10, 10, 20, (dim < 255) ? 120 : 175);
        text_draw(20, 1, a->label, x - lw / 2.0, y + 9, 255, 255, 255, dim);
    }
    for (int i = 0; i < S.nB; i++) if (t >= S.B[i].t0 && t < S.B[i].t1) draw_bubble(&S.B[i], t);
    for (int i = 0; i < S.nT; i++) {
        const Title *ti = &S.T[i];
        if (t < ti->t0 || t >= ti->t1) continue;
        double fade = 1.0;
        if (t < ti->t0 + 0.5) fade = (t - ti->t0) / 0.5;
        if (t > ti->t1 - 0.5) fade = (ti->t1 - t) / 0.5;
        int a = (int)(fade * 200);
        for (int yy = 0; yy < S.H; yy++) for (int xx = 0; xx < S.W; xx++) put(xx, yy, 8, 8, 16, a);
        int sz = S.H / 9; if (sz < 20) sz = 20;
        int tw = text_w(sz, 1, ti->big);
        text_draw(sz, 1, ti->big, (S.W - tw) / 2.0, S.H * 0.42 - sz / 2.0, 255, 214, 96, (int)(fade * 255));
        if (ti->small[0]) {
            int ss = sz / 2; int sw = text_w(ss, 0, ti->small);
            text_draw(ss, 0, ti->small, (S.W - sw) / 2.0, S.H * 0.42 + sz * 0.7, 240, 240, 245, (int)(fade * 255));
        }
    }
}

/* ---------- camera: world -> output frame ---------- */
static void compose(unsigned char *out, double t) {
    double cx, cy, z; cam_at(t, &cx, &cy, &z);
    int W = S.W, H = S.H;
    /* the camera stays inside the room: a zoomed view never shows past the walls (the edge would repeat) */
    if (cx < W / (2 * z)) cx = W / (2 * z);
    if (cx > W - W / (2 * z)) cx = W - W / (2 * z);
    if (cy < H / (2 * z)) cy = H / (2 * z);
    if (cy > H - H / (2 * z)) cy = H - H / (2 * z);
    if (z == 1.0) {                                   /* the common case: a shift, no resampling */
        int ox = (int)lround(cx - W / 2.0), oy = (int)lround(cy - H / 2.0);
        for (int y = 0; y < H; y++) {
            int sy = y + oy; if (sy < 0) sy = 0; if (sy >= H) sy = H - 1;
            for (int x = 0; x < W; x++) {
                int sx = x + ox; if (sx < 0) sx = 0; if (sx >= W) sx = W - 1;
                memcpy(out + ((size_t)y * W + x) * 3, WB + ((size_t)sy * W + sx) * 3, 3);
            }
        }
        return;
    }
    for (int y = 0; y < H; y++) {
        double wy = (y + 0.5 - H / 2.0) / z + cy - 0.5;
        int y0 = (int)floor(wy); double fy = wy - y0;
        int ya = y0 < 0 ? 0 : y0 >= H ? H - 1 : y0, yb = y0 + 1 < 0 ? 0 : y0 + 1 >= H ? H - 1 : y0 + 1;
        for (int x = 0; x < W; x++) {
            double wx = (x + 0.5 - W / 2.0) / z + cx - 0.5;
            int x0 = (int)floor(wx); double fx = wx - x0;
            int xa = x0 < 0 ? 0 : x0 >= W ? W - 1 : x0, xb = x0 + 1 < 0 ? 0 : x0 + 1 >= W ? W - 1 : x0 + 1;
            for (int c = 0; c < 3; c++) {
                double v = (1 - fy) * ((1 - fx) * WB[((size_t)ya * W + xa) * 3 + c] + fx * WB[((size_t)ya * W + xb) * 3 + c])
                         + fy * ((1 - fx) * WB[((size_t)yb * W + xa) * 3 + c] + fx * WB[((size_t)yb * W + xb) * 3 + c]);
                out[((size_t)y * W + x) * 3 + c] = (unsigned char)(v + 0.5);
            }
        }
    }
}

/* ---------- audio: speech + music, mixed here (48 kHz mono float -> s16le raw) ---------- */
#define OUTRATE 48000
static float *to_rate(const Wav *w, long *n) {
    long m = (long)ceil((double)w->n * OUTRATE / w->rate);
    float *o = malloc(sizeof(float) * (size_t)(m > 0 ? m : 1));
    for (long j = 0; j < m; j++) {
        double src = (double)j * w->rate / OUTRATE; long i0 = (long)src; double f = src - i0;
        float a = i0 < w->n ? w->s[i0] : 0, b = i0 + 1 < w->n ? w->s[i0 + 1] : 0;
        o[j] = (float)(a * (1 - f) + b * f);
    }
    *n = m; return o;
}
static int mix_audio(const char *out, double secs) {
    long n = (long)ceil(secs * OUTRATE);
    float *buf = calloc((size_t)n + 1, sizeof(float));
    float *env = malloc(sizeof(float) * ((size_t)n + 1));
    if (!buf || !env) return 0;
    long nblk = n / 480 + 1; float e = 1.0f;
    /* duck: music drops under speech (a 10 ms block is speech if a wav plays in it) */
    for (long k = 0; k < nblk; k++) {
        double tb = (k * 480.0) / OUTRATE; int sp = 0;
        for (int i = 0; i < S.nB && !sp; i++) if (!S.B[i].think && S.B[i].wav[0] && tb >= S.B[i].t0 && tb < S.B[i].t0 + S.B[i].wavdur) sp = 1;
        e += ((sp ? 0.55f : 1.0f) - e) * 0.2f;
        for (long j = k * 480; j < (k + 1) * 480 && j <= n; j++) env[j] = e;
    }
    for (int i = 0; i < S.nB; i++) {
        if (S.B[i].think || !S.B[i].wav[0]) continue;
        Wav w; if (!wav_load(S.B[i].wav, &w)) return 0;
        long m; float *r = to_rate(&w, &m); long off = (long)lround(S.B[i].t0 * OUTRATE);
        for (long j = 0; j < m && off + j < n; j++) buf[off + j] += r[j];
        free(r); free(w.s);
    }
    for (int i = 0; i < S.nM; i++) {
        Wav w; if (!wav_load(S.M[i].file, &w)) return 0;
        long m; float *r = to_rate(&w, &m); long start = (long)lround(S.M[i].t0 * OUTRATE);
        float lvl = (float)S.M[i].level;
        for (long j = start; j < n && m > 0; j++) {
            double fade = (secs - (double)j / OUTRATE) / 1.5; if (fade > 1) fade = 1; if (fade < 0) fade = 0;
            buf[j] += lvl * (float)fade * env[j] * r[(j - start) % m];
        }
        free(r); free(w.s);
    }
    FILE *f = fopen(out, "wb"); if (!f) return 0;
    for (long j = 0; j < n; j++) {
        double v = tanh(buf[j] * 1.0) * 0.95 * 32767.0;
        short s = (short)lrint(v); unsigned char b[2] = {(unsigned char)(s & 255), (unsigned char)((s >> 8) & 255)};
        fwrite(b, 1, 2, f);
    }
    fclose(f); free(buf); free(env);
    return 1;
}

/* ---------- checks ---------- */
static int check_scene(void) {
    int fails = 0, n_ok = 0;
    for (int i = 0; i < S.nerr; i++) { printf("FAIL | %s\n", S.errs[i]); fails++; }
    FILE *f = fopen(S.font, "rb"); if (!f) { printf("FAIL | FONT %s missing\n", S.font); fails++; } else fclose(f);
    if (S.fontb[0]) { f = fopen(S.fontb, "rb"); if (!f) { printf("FAIL | bold FONT %s missing\n", S.fontb); fails++; } else fclose(f); }
    for (int i = 0; i < S.nA; i++) {
        char p[512]; snprintf(p, sizeof p, "%s/%s.%d.rgba", S.sprites, S.A[i].sprite, S.A[i].size);
        f = fopen(p, "rb");
        if (!f) { printf("FAIL | actor %s: sprite %s is missing\n", S.A[i].id, p); fails++; continue; }
        fseek(f, 0, SEEK_END); long sz = ftell(f); fclose(f);
        if (sz != (long)S.A[i].size * S.A[i].size * 4) { printf("FAIL | actor %s: sprite file has the wrong size\n", S.A[i].id); fails++; }
        if (S.A[i].x0 < 0 || S.A[i].x0 > S.W || S.A[i].y0 < 0 || S.A[i].y0 > S.H) { printf("FAIL | actor %s starts off the floor\n", S.A[i].id); fails++; }
        for (int k = 0; k < S.A[i].nseg; k++) {
            Seg *s = &S.A[i].seg[k];
            if (s->x1 < 0 || s->x1 > S.W || s->y1 < 0 || s->y1 > S.H) { printf("FAIL | actor %s walks off the floor\n", S.A[i].id); fails++; }
            if (s->t1 > S.secs) { printf("FAIL | actor %s walks past the end of the film\n", S.A[i].id); fails++; }
        }
        n_ok++;
    }
    for (int i = 0; i < S.nB; i++) {
        Bubble *b = &S.B[i]; Box bx; bubble_box(b, &bx, b->t0);
        if (bx.nl > 4) { printf("FAIL | line %d of the text is too long for a bubble (%d lines): %s\n", i + 1, bx.nl, b->text); fails++; }
        if (b->t1 > S.secs) { printf("FAIL | bubble at %.2f s runs past the end of the film\n", b->t0); fails++; }
        if (!b->think && !b->wav[0]) { printf("FAIL | silent SAY at %.2f s\n", b->t0); fails++; }
        for (int j = 0; j < i; j++) {
            Bubble *c = &S.B[j];
            double t = b->t0 > c->t0 ? b->t0 : c->t0;
            if (!(t < b->t1 && t < c->t1)) continue;
            Box p, q; bubble_box(b, &p, t); bubble_box(c, &q, t);
            if (p.x < q.x + q.w + 6 && q.x < p.x + p.w + 6 && p.y < q.y + q.h + 6 && q.y < p.y + p.h + 6) {
                printf("FAIL | bubbles %d and %d overlap on screen at %.2f s\n", j + 1, i + 1, t); fails++;
            }
        }
        n_ok++;
    }
    for (int i = 0; i < S.nM; i++) {
        f = fopen(S.M[i].file, "rb"); if (!f) { printf("FAIL | music %s missing\n", S.M[i].file); fails++; } else fclose(f);
        if (S.M[i].level > 0.5) { printf("FAIL | music level %.2f is above 0.5 (quiet under speech)\n", S.M[i].level); fails++; }
    }
    printf("%s | %d actors, %d bubbles, %d cams, %d titles, %d props, %.1f s at %d fps\n", fails ? "CHECK FAILED" : "CHECK OK",
           S.nA, S.nB, S.nC, S.nT, S.nP, S.secs, S.fps);
    (void)n_ok;
    return fails ? 1 : 0;
}

/* ---------- main ---------- */
static void usage(void) {
    fprintf(stderr, "usage: office_film_op <scene.pdl> --check | --still <seconds> <out.ppm> | --render <out.mp4> [--mix <out.raw>]\n");
    exit(2);
}
int main(int argc, char **argv) {
    if (argc < 3) usage();
    char path[1024]; snprintf(path, sizeof path, "%s", argv[1]);
    char *slash = strrchr(path, '/'); const char *fname = path;
    if (slash) { *slash = 0; if (chdir(path[0] ? path : "/") != 0) { fprintf(stderr, "cannot enter the scene folder\n"); return 2; } fname = slash + 1; }
    load_scene(fname);
    for (int i = 0; i < S.nA; i++) {
        char p[512]; snprintf(p, sizeof p, "%s/%s.%d.rgba", S.sprites, S.A[i].sprite, S.A[i].size);
        FILE *f = fopen(p, "rb");
        if (!f) continue;
        size_t n = (size_t)S.A[i].size * S.A[i].size * 4;
        S.A[i].rgba = malloc(n);
        if (S.A[i].rgba && fread(S.A[i].rgba, 1, n, f) == n) S.A[i].rgba_ok = 1;
        fclose(f);
    }
    if (!strcmp(argv[2], "--check")) return check_scene();
    if (!strcmp(argv[2], "--timeline")) {                  /* who speaks when: the times to take stills at */
        for (int i = 0; i < S.nB; i++)
            printf("%6.2f - %6.2f  %-8s %s%.40s\n", S.B[i].t0, S.B[i].t1, S.A[S.B[i].actor].id, S.B[i].think ? "(thinks) " : "", S.B[i].text);
        return 0;
    }
    if (S.nerr) { for (int i = 0; i < S.nerr; i++) fprintf(stderr, "FAIL | %s\n", S.errs[i]); return 1; }
    if (!ft_init()) { fprintf(stderr, "cannot open the font %s\n", S.font); return 2; }
    WB = malloc((size_t)S.W * S.H * 3);
    unsigned char *fb = malloc((size_t)S.W * S.H * 3);
    if (!WB || !fb) return 2;
    if (!strcmp(argv[2], "--still") && argc >= 5) {
        double t = atof(argv[3]);
        draw_frame_world(t); compose(fb, t);
        FILE *f = fopen(argv[4], "wb"); if (!f) return 2;
        fprintf(f, "P6\n%d %d\n255\n", S.W, S.H); fwrite(fb, 1, (size_t)S.W * S.H * 3, f); fclose(f);
        return 0;
    }
    if (!strcmp(argv[2], "--render") && argc >= 4) {
        const char *out = argv[3], *mix = NULL;
        for (int i = 4; i + 1 < argc; i++) if (!strcmp(argv[i], "--mix")) mix = argv[i + 1];
        char mixpath[1024];
        if (!mix) { snprintf(mixpath, sizeof mixpath, "%s.mix.raw", out); mix = mixpath; }
        if (!mix_audio(mix, S.secs)) { fprintf(stderr, "audio mix failed\n"); return 2; }
        int p[2]; if (pipe(p)) return 3;
        char size[32], fps[16]; snprintf(size, sizeof size, "%dx%d", S.W, S.H); snprintf(fps, sizeof fps, "%d", S.fps);
        char *av[] = {"ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-threads", "2",
                      "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", size, "-r", fps, "-i", "-",
                      "-f", "s16le", "-ar", "48000", "-ac", "1", "-i", (char *)mix,
                      "-c:v", "libx264", "-preset", "veryfast", "-crf", "20", "-pix_fmt", "yuv420p",
                      "-c:a", "aac", "-b:a", "160k", "-shortest", (char *)out, NULL};
        signal(SIGPIPE, SIG_IGN);
        pid_t pid = fork();
        if (pid < 0) return 3;
        if (pid == 0) {
            dup2(p[0], 0); close(p[0]); close(p[1]);
            setpriority(PRIO_PROCESS, 0, 10);
            execvp("ffmpeg", av); _exit(127);
        }
        close(p[0]);
        FILE *vf = fdopen(p[1], "wb");
        int frames = (int)ceil(S.secs * S.fps), bad = 0;
        for (int i = 0; i < frames; i++) {
            double t = (double)i / S.fps;
            draw_frame_world(t); compose(fb, t);
            if (fwrite(fb, 1, (size_t)S.W * S.H * 3, vf) != (size_t)S.W * S.H * 3) { bad = 1; break; }
            if (i % 240 == 0) fprintf(stderr, "frame %d of %d\n", i, frames);
        }
        fclose(vf);
        int st = 0; waitpid(pid, &st, 0);
        if (bad || !WIFEXITED(st) || WEXITSTATUS(st) != 0) { fprintf(stderr, "ffmpeg failed\n"); return 3; }
        fprintf(stderr, "wrote %s (%d frames)\n", out, frames);
        return 0;
    }
    usage();
    return 2;
}
