/* skin_sheet_op <out.png> <px_per_unit> <skin.csv> [<skin.csv> ...] (2026-12-23): draws the FRONT and the BACK of a figure from each skin csv (part,face,u,v,r,g,b) as a flat picture, left to right: csv1 front, csv1 back, csv2 front, csv2 back ...
 * Each csv is drawn at the SAME physical size (the figure is 32 Minecraft units tall; a csv with k times the resolution gets 1/k of the pixels per voxel), so the finer skin shows more detail in the same space. A review picture of the skin DATA, not an engine render (no lighting, no pose).
 * In the front view the viewer's left limbs are rarm/rleg (F faces); in the back view they are larm/lleg (B faces) (rig_from_charset_op convention). Exit 0 ok, 2 usage, 3 csv unreadable. Build: gcc -std=gnu11 -O2 -o tools/+x/skin_sheet_op.+x tools/skin_sheet_op.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../../_shared-lib/stb_image_write.h"
#define MX 32
typedef struct { unsigned char c[6][2][MX][MX][3]; unsigned char has[6][2][MX][MX]; int w[6], h[6]; double ch[6]; int chibi; } Skin;   /* ch = the "# chibi" fractions head_w head_h torso_w torso_h leg_span leg_h */
static const char *PN[6] = { "head", "torso", "rarm", "larm", "rleg", "lleg" };
static int load(const char *path, Skin *s) {
    int chibi = 0; if (!strncmp(path, "chibi:", 6)) { chibi = 1; path += 6; }
    FILE *f = fopen(path, "r"); char ln[160]; if (!f) return 0; memset(s, 0, sizeof *s);
    while (fgets(ln, sizeof ln, f)) { if (!strncmp(ln, "# chibi ", 8)) { sscanf(ln, "# chibi head_w=%lf head_h=%lf torso_w=%lf torso_h=%lf leg_span=%lf leg_h=%lf", &s->ch[0], &s->ch[1], &s->ch[2], &s->ch[3], &s->ch[4], &s->ch[5]); continue; } { char sp[16]; int a1, a2, a3; if (sscanf(ln, " size,%15[^,],%d,%d,%d", sp, &a1, &a2, &a3) == 4) { for (int i = 0; i < 6; i++) if (!strcmp(sp, PN[i])) { s->w[i] = a1; s->h[i] = a2; } continue; } } char p[16], fc; int u, v, r, g, b; if (sscanf(ln, " %15[^,],%c,%d,%d,%d,%d,%d", p, &fc, &u, &v, &r, &g, &b) != 7) continue;
        int pi = -1, fi = fc == 'F' ? 0 : fc == 'B' ? 1 : -1; for (int i = 0; i < 6; i++) if (!strcmp(p, PN[i])) pi = i; if (pi < 0 || fi < 0 || u < 0 || v < 0 || u >= MX || v >= MX) continue;
        s->c[pi][fi][v][u][0] = r; s->c[pi][fi][v][u][1] = g; s->c[pi][fi][v][u][2] = b; s->has[pi][fi][v][u] = 1; if (u + 1 > s->w[pi]) s->w[pi] = u + 1; if (v + 1 > s->h[pi]) s->h[pi] = v + 1; }
    s->chibi = chibi; fclose(f); return s->w[0] > 0;
}
int main(int argc, char **argv) {
    if (argc < 4) return 2; int unit = atoi(argv[2]), n = argc - 3; if (unit < 1) return 2;
    static Skin sk[8]; if (n > 4) n = 4; for (int i = 0; i < n; i++) if (!load(argv[3 + i], &sk[i])) return 3;
    int fw = 24 * unit * 2, fh = 32 * unit * 2, W = fw * 2 * n, H_ = fh + 8, H = H_;   /* a figure box: 24 units wide, 32 tall, x 2 for the pixel size at 1x */
    unsigned char *img = malloc((size_t)W * H * 3); memset(img, 34, (size_t)W * H * 3);
    for (int i = 0; i < n; i++) for (int side = 0; side < 2; side++) {
        if (sk[i].chibi) { Skin *c = &sk[i]; const double H = 1.8, ppb = (double)(fh - 8) / H; double hw = c->ch[0] * H, hh = c->ch[1] * H, tw = 0.5 * c->ch[2] * H, th = c->ch[3] * H, lw = 0.25 * c->ch[2] * H, lh = c->ch[5] * H;
            double cx = (i * 2 + side) * fw + fw / 2.0; int L = side == 0 ? 2 : 3, R = side == 0 ? 3 : 2, LL = side == 0 ? 4 : 5, RL = side == 0 ? 5 : 4;
            struct { int p; double x, y, w, h; } d[6] = { { 0, cx - hw / 2 * ppb, 4, hw * ppb, hh * ppb }, { 1, cx - tw / 2 * ppb, 4 + hh * ppb, tw * ppb, th * ppb }, { L, cx - (tw / 2 + lw) * ppb, 4 + hh * ppb, lw * ppb, th * ppb }, { R, cx + tw / 2 * ppb, 4 + hh * ppb, lw * ppb, th * ppb }, { LL, cx - lw * ppb, 4 + (hh + th) * ppb, lw * ppb, lh * ppb }, { RL, cx, 4 + (hh + th) * ppb, lw * ppb, lh * ppb } };
            for (int q = 0; q < 6; q++) { int p = d[q].p; for (int v = 0; v < c->h[p]; v++) for (int u = 0; u < c->w[p]; u++) { if (!c->has[p][side][v][u]) continue;
                for (int yy = (int)(d[q].y + v * d[q].h / c->h[p]); yy < (int)(d[q].y + (v + 1) * d[q].h / c->h[p] + 0.999); yy++) for (int xx = (int)(d[q].x + u * d[q].w / c->w[p]); xx < (int)(d[q].x + (u + 1) * d[q].w / c->w[p] + 0.999); xx++) { if (xx < 0 || xx >= W || yy < 0 || yy >= H_) continue; memcpy(&img[((size_t)yy * W + xx) * 3], c->c[p][side][v][u], 3); } } }
            continue; }
        Skin *s = &sk[i]; int k = s->h[0] / 8; if (k < 1) k = 1; double px = (double)unit * 2.0 / k;   /* pixels per voxel of this csv */
        int ox = (i * 2 + side) * fw, headw = s->w[0], torw = s->w[1], limw = s->w[2], th = s->h[1], lh = s->h[4], hh = s->h[0];
        int totw = torw + 2 * limw, x0 = ox + (int)((fw - totw * px) / 2), yh = 4;
        struct { int part, x, y; } dr[6];
        int L = side == 0 ? 2 : 3, R = side == 0 ? 3 : 2, LL = side == 0 ? 4 : 5, RL = side == 0 ? 5 : 4;   /* viewer-left limb: front rarm/rleg, back larm/lleg */
        dr[0].part = 0; dr[0].x = x0 + (int)((limw + (torw - headw) / 2.0) * px); dr[0].y = yh;
        dr[1].part = 1; dr[1].x = x0 + (int)(limw * px); dr[1].y = yh + (int)(hh * px);
        dr[2].part = L; dr[2].x = x0; dr[2].y = yh + (int)(hh * px);
        dr[3].part = R; dr[3].x = x0 + (int)((limw + torw) * px); dr[3].y = yh + (int)(hh * px);
        dr[4].part = LL; dr[4].x = x0 + (int)(limw * px); dr[4].y = yh + (int)((hh + th) * px);
        dr[5].part = RL; dr[5].x = x0 + (int)((limw + limw) * px); dr[5].y = yh + (int)((hh + th) * px); (void)lh;
        for (int q = 0; q < 6; q++) { int p = dr[q].part; for (int v = 0; v < s->h[p]; v++) for (int u = 0; u < s->w[p]; u++) { if (!s->has[p][side][v][u]) continue;
            for (int yy = (int)(v * px); yy < (int)((v + 1) * px); yy++) for (int xx = (int)(u * px); xx < (int)((u + 1) * px); xx++) { int X = dr[q].x + xx, Y = dr[q].y + yy; if (X < 0 || X >= W || Y < 0 || Y >= H) continue; memcpy(&img[((size_t)Y * W + X) * 3], s->c[p][side][v][u], 3); } } }
    }
    int ok = stbi_write_png(argv[1], W, H, 3, img, W * 3); free(img); if (!ok) return 3; printf("WROTE %s %dx%d figures=%d\n", argv[1], W, H, n * 2); return 0;
}
