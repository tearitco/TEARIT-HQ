/* anatomy_skin_op (2026-12-23, D280): makes a body SOLID and cuts WOUNDS in it, as data. Reads a rig skin (rig_<name>.skin.csv: face rows and `size,` rows) and the layer table, writes a skin with `core,<part>,<wi>,<vi>,<di>,r,g,b` rows (interior voxels, read by bv_rig.h).
 *   anatomy_skin_op fill  <skin.csv> <anatomy.pdl> <species> <out.csv>
 *   anatomy_skin_op wound <skin.csv> <anatomy.pdl> <species> <part> <layer> <out.csv>
 * LADDER (the real process: a body is skin over tissue layers, outside in; a voxel grid cannot show a layer thinner than one voxel, a GAME CONVENTION that is stated, not hidden): a part of w x h x d voxels has n = (min(w,h,d) + 1) / 2 shells; shell 0 is the SKIN (the face rows, kept as they are), shells 1..n-1 are
 *   interior. The interior layers of the species and part (every row with from > 0; a part-specific row hides an `any` row of the same name) are placed outside in: while there are more layers than shells the THINNEST layer is dropped (fat goes first), each kept layer gets one shell, the shells left over go to the thickest layers. So a body at skin_res 2 has muscle, bone, organs (torso), a finer body has more.
 * `fill` writes a core row for every interior voxel (shell k >= 1) with its layer colour: nothing is hollow.
 * `wound` does `fill` and then cuts a PATCH on the front face of <part> (the middle half of its width and of its height): the face rows of the patch and every interior voxel of the patch in a shell BEFORE the named layer are not written, so the hole shows a crater whose floor is the named layer.
 *   The named layer must be on the part's ladder (exit 5 otherwise: it cannot be drawn at this resolution, and a caller treats a smaller wound as "no hole").
 * Part names are the skin's: head torso rarm larm rleg lleg; the layer table sees head and torso by name and the limbs as `any`. Sizes come from the `size,` rows, else from the face rows (max u of F, max v of F, max u of L).
 * Exit: 0 ok; 2 usage; 3 a file unreadable or no size for a part; 4 no layers for the species or `default`; 5 the layer is not on the ladder / unknown part. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/anatomy_skin_op.+x ops/anatomy_skin_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "anatomy_lib.h"
#define MAXLINES 40000
static const char *PN[6] = { "head", "torso", "rarm", "larm", "rleg", "lleg" };
static char *lines[MAXLINES];
static int nlines, size[6][3], mxF[6][2], mxL[6];
static void ladder(const char *sp, int part, int n, int *shell_layer) {
    int idx[MAXL], cand[MAXL], m = 0, na = applicable(sp, (part < 2 ? PN[part] : "any"), idx);
    for (int k = 0; k < n; k++) shell_layer[k] = -1;
    for (int q = 0; q < na; q++) if (L[idx[q]].from > 0) cand[m++] = idx[q];
    for (int a = 0; a < m; a++) for (int b = a + 1; b < m; b++) if (L[cand[b]].from < L[cand[a]].from) { int t = cand[a]; cand[a] = cand[b]; cand[b] = t; }   /* outside in */
    int ni = n - 1, cnt[MAXL];
    while (m > ni && m > 0) { int w = 0; for (int q = 1; q < m; q++) if (L[cand[q]].to - L[cand[q]].from < L[cand[w]].to - L[cand[w]].from) w = q; for (int q = w; q + 1 < m; q++) cand[q] = cand[q + 1]; m--; }
    if (m < 1) return;
    for (int q = 0; q < m; q++) cnt[q] = 1;
    for (int left = ni - m; left > 0; left--) { int w = 0; for (int q = 1; q < m; q++) if ((L[cand[q]].to - L[cand[q]].from) / cnt[q] > (L[cand[w]].to - L[cand[w]].from) / cnt[w]) w = q; cnt[w]++; }
    int k = 1;
    for (int q = 0; q < m; q++) for (int c = 0; c < cnt[q] && k < n; c++) shell_layer[k++] = cand[q];
}
int main(int argc, char **argv) {
    int wound = argc >= 7 && !strcmp(argv[1], "wound"), fill = argc == 6 && !strcmp(argv[1], "fill");
    if (!wound && !fill) { fprintf(stderr, "usage: anatomy_skin_op fill <skin.csv> <anatomy.pdl> <species> <out.csv> | wound <skin.csv> <anatomy.pdl> <species> <part> <layer> <out.csv>\n"); return 2; }
    const char *skin = argv[2], *table = argv[3], *spec = argv[4], *outp = argv[wound ? 7 : 5], *wpart = wound ? argv[5] : "", *wlayer = wound ? argv[6] : "";
    if (wound && argc != 8) return 2;
    int rc = load(table);
    if (rc) return rc;
    const char *sp = has_species(spec) ? spec : "default";
    if (!has_species(sp)) return 4;
    FILE *f = fopen(skin, "r");
    char ln[160];
    if (!f) return 3;
    memset(size, 0, sizeof size);
    for (int i = 0; i < 6; i++) { mxF[i][0] = mxF[i][1] = -1; mxL[i] = -1; }
    while (fgets(ln, sizeof ln, f) && nlines < MAXLINES) {
        char p[24], fc;
        int a, b, c, u, v;
        if (!strncmp(ln, "core,", 5)) continue;                        /* regenerated */
        lines[nlines++] = strdup(ln);
        if (sscanf(ln, " size,%23[^,],%d,%d,%d", p, &a, &b, &c) == 4) { for (int i = 0; i < 6; i++) if (!strcmp(p, PN[i])) { size[i][0] = a; size[i][1] = b; size[i][2] = c; } continue; }
        if (sscanf(ln, " %23[^,],%c,%d,%d", p, &fc, &u, &v) == 4) for (int i = 0; i < 6; i++) if (!strcmp(p, PN[i])) { if (fc == 'F') { if (u > mxF[i][0]) mxF[i][0] = u; if (v > mxF[i][1]) mxF[i][1] = v; } if (fc == 'L' && u > mxL[i]) mxL[i] = u; }
    }
    fclose(f);
    int wp = -1;
    if (wound) { for (int i = 0; i < 6; i++) if (!strcmp(wpart, PN[i])) wp = i; if (wp < 0) return 5; }
    FILE *o = fopen(outp, "w");
    if (!o) return 3;
    for (int i = 0; i < nlines; i++) {
        char p[24], fc;
        int u, v;
        if (wound && sscanf(lines[i], " %23[^,],%c,%d,%d", p, &fc, &u, &v) == 4 && !strcmp(p, wpart) && fc == 'F') {     /* the patch is decided below; defer: check here with the size */
            int w = size[wp][0] ? size[wp][0] : mxF[wp][0] + 1, h = size[wp][1] ? size[wp][1] : mxF[wp][1] + 1;
            if (u >= w / 4 && u < w - w / 4 && v >= h / 4 && v < h - h / 4) continue;
        }
        fputs(lines[i], o);
    }
    long ncore = 0;
    for (int part = 0; part < 6; part++) {
        int w = size[part][0] ? size[part][0] : mxF[part][0] + 1, h = size[part][1] ? size[part][1] : mxF[part][1] + 1, d = size[part][2] ? size[part][2] : mxL[part] + 1;
        if (w < 1 || h < 1 || d < 1) { fclose(o); return 3; }
        int mn = w < h ? w : h;
        if (d < mn) mn = d;
        int n = (mn + 1) / 2, shell_layer[64], rank = 0;
        if (n > 64) n = 64;
        ladder(sp, part, n, shell_layer);
        if (wound && part == wp) {
            for (int k = 1; k < n && !rank; k++) if (shell_layer[k] >= 0 && !strcmp(L[shell_layer[k]].name, wlayer)) rank = k;
            if (!rank) { fclose(o); remove(outp); return 5; }
        }
        for (int vi = 0; vi < h; vi++) for (int di = 0; di < d; di++) for (int wi = 0; wi < w; wi++) {
            int k = wi; if (w - 1 - wi < k) k = w - 1 - wi; if (di < k) k = di; if (d - 1 - di < k) k = d - 1 - di; if (vi < k) k = vi; if (h - 1 - vi < k) k = h - 1 - vi;
            if (k < 1 || k >= n || shell_layer[k] < 0) continue;
            if (wound && part == wp && wi >= w / 4 && wi < w - w / 4 && vi >= h / 4 && vi < h - h / 4 && di < rank) continue;   /* the prism cut: shells before the exposed layer are gone */
            fprintf(o, "core,%s,%d,%d,%d,%d,%d,%d\n", PN[part], wi, vi, di, L[shell_layer[k]].rgb[0], L[shell_layer[k]].rgb[1], L[shell_layer[k]].rgb[2]);
            ncore++;
        }
    }
    fclose(o);
    printf("core rows=%ld\n", ncore);
    return 0;
}
