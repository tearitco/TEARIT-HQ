/* anatomy_skin_op (2026-12-23, D280): makes a body SOLID and cuts WOUNDS in it, as data. Reads a rig skin (rig_<name>.skin.csv: face rows and `size,` rows) and the layer table, writes a skin with `core,<part>,<wi>,<vi>,<di>,r,g,b` rows (interior voxels, read by bv_rig.h).
 *   anatomy_skin_op fill  <skin.csv> <anatomy.pdl> <species> <out.csv>
 *   anatomy_skin_op wound <skin.csv> <anatomy.pdl> <species> <part> <layer> <out.csv>
 *   anatomy_skin_op variants <desk> <rig name> <anatomy.pdl> <species>      writes, beside the desk, one wounded torso variant per DRAWABLE layer: rig_<name>~<layer>.skin.csv (the wound) and rig_<name>~<layer>.pdl (a copy of rig_<name>.pdl, the rig the engine reads by that name); prints `variant <name>~<layer>` per file and `variants n=<count>`. A layer that is not drawable at the skin resolution is skipped. Safe to delete and regenerate (a projection of the skin and the table).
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
#include <unistd.h>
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
/* D280 fix (2026-12-23, owner: "his no-hair is yellow instead of clear with a round head"): COVERAGE. cov[part][face][v][u] = 1 where the ORIGINAL skin has an opaque face row. An interior voxel is written only where the skin in front of it (the nearest face, the engine's own face and u v mapping in bv_rig_skin_build) is opaque, so a clear skin cell (the round corners, the bald top) stays clear instead of showing the fat layer behind it; a crater (face rows removed by `wound`) still shows what lies under real skin because coverage is taken from the skin BEFORE the cut. */
static unsigned char cov[6][6][32][32];
static int gen(const char *skin, const char *table, const char *spec, const char *wpart, const char *wlayer, const char *outp) {
    int wound = wpart[0] != 0;
    for (int i = 0; i < nlines; i++) free(lines[i]);
    nlines = 0; nl = 0;   /* gen runs once per variant: reload the table and drop the previous lines */
    int rc = load(table);
    if (rc) return rc;
    const char *sp = has_species(spec) ? spec : "default";
    if (!has_species(sp)) return 4;
    FILE *f = fopen(skin, "r");
    char ln[160];
    if (!f) return 3;
    memset(size, 0, sizeof size);
    memset(cov, 0, sizeof cov);
    for (int i = 0; i < 6; i++) { mxF[i][0] = mxF[i][1] = -1; mxL[i] = -1; }
    while (fgets(ln, sizeof ln, f) && nlines < MAXLINES) {
        char p[24], fc;
        int a, b, c, u, v;
        if (!strncmp(ln, "core,", 5)) continue;                        /* regenerated */
        lines[nlines++] = strdup(ln);
        if (sscanf(ln, " size,%23[^,],%d,%d,%d", p, &a, &b, &c) == 4) { for (int i = 0; i < 6; i++) if (!strcmp(p, PN[i])) { size[i][0] = a; size[i][1] = b; size[i][2] = c; } continue; }
        if (sscanf(ln, " %23[^,],%c,%d,%d", p, &fc, &u, &v) == 4) for (int i = 0; i < 6; i++) if (!strcmp(p, PN[i])) { { const char *fnm = strchr("FBLRTD", fc); if (fnm && fc && u >= 0 && u < 32 && v >= 0 && v < 32) cov[i][fnm - "FBLRTD"][v][u] = 1; } if (fc == 'F') { if (u > mxF[i][0]) mxF[i][0] = u; if (v > mxF[i][1]) mxF[i][1] = v; } if (fc == 'L' && u > mxL[i]) mxL[i] = u; }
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
        /* 2026-12-23 (owner: "residual yellow on the inner head", photographed: pale slivers at the hair edge): THE HEAD GETS NO INTERIOR. Its clear cells make the round head and the bald top; any interior voxel can show through a gap beside an outline cell. A wounded variant carries interior voxels for the WOUNDED part only (the torso): nothing else is ever cut open. */
        if (part == 0 || (wound && part != wp)) continue;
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
            { int dd[6] = { di, d - 1 - di, w - 1 - wi, wi, vi, h - 1 - vi }, bad = 0;   /* STRICT (2026-12-23, owner: "a little residual yellow on the inner head"): no interior voxel in the column behind a clear skin cell on ANY of the six faces, nor within one cell of such a column, near the surface (depth <= 2): a pit wall would show it at an angle */
              for (int q = 0; q < 6 && !bad; q++) {
                int cu = q == 0 ? wi : q == 1 ? w - 1 - wi : q == 2 ? di : q == 3 ? d - 1 - di : wi, cv = q < 4 ? vi : di;
                int fu = (q == 2 || q == 3) ? d : w, fv = q < 4 ? h : d;   /* the face size */
                int reach = dd[q] <= 2 ? 1 : 0;
                for (int du = -reach; du <= reach && !bad; du++) for (int dv = -reach; dv <= reach; dv++) { int uu = cu + du, vv = cv + dv; if (uu < 0 || vv < 0 || uu >= fu || vv >= fv || uu >= 32 || vv >= 32) continue; if (!cov[part][q][vv][uu]) { bad = 1; break; } }
              }
              if (bad) continue; }   /* the skin in front is clear somewhere around: the cell stays clear */
            if (wound && part == wp && wi >= w / 4 && wi < w - w / 4 && vi >= h / 4 && vi < h - h / 4 && di < rank) continue;   /* the prism cut: shells before the exposed layer are gone */
            fprintf(o, "core,%s,%d,%d,%d,%d,%d,%d\n", PN[part], wi, vi, di, L[shell_layer[k]].rgb[0], L[shell_layer[k]].rgb[1], L[shell_layer[k]].rgb[2]);
            ncore++;
        }
    }
    fclose(o);
    printf("core rows=%ld\n", ncore);
    return 0;
}
static int copyfile(const char *a, const char *b) {
    FILE *i = fopen(a, "r"), *o;
    char buf[4096];
    size_t n;
    if (!i) return 3;
    o = fopen(b, "w");
    if (!o) { fclose(i); return 3; }
    while ((n = fread(buf, 1, sizeof buf, i)) > 0) fwrite(buf, 1, n, o);
    fclose(i);
    return fclose(o) ? 3 : 0;
}
int main(int argc, char **argv) {
    if (argc == 6 && !strcmp(argv[1], "fill")) return gen(argv[2], argv[3], argv[4], "", "", argv[5]);
    if (argc == 8 && !strcmp(argv[1], "wound")) return gen(argv[2], argv[3], argv[4], argv[5], argv[6], argv[7]);
    if (argc == 6 && !strcmp(argv[1], "variants")) {
        char skin[4200], rigp[4200], out[4300], outp[4300], names[16][24];
        int idx[MAXL], na, made = 0, nn = 0;
        snprintf(skin, sizeof skin, "%s/rig_%s.skin.csv", argv[2], argv[3]);
        snprintf(rigp, sizeof rigp, "%s/rig_%s.pdl", argv[2], argv[3]);
        if (access(skin, R_OK) || access(rigp, R_OK)) return 3;
        nl = 0;
        int rc = load(argv[4]);
        if (rc) return rc;
        const char *sp = has_species(argv[5]) ? argv[5] : "default";
        if (!has_species(sp)) return 4;
        na = applicable(sp, "torso", idx);
        for (int q = 0; q < na && nn < 16; q++) if (L[idx[q]].from > 0) snprintf(names[nn++], sizeof names[0], "%.23s", L[idx[q]].name);
        for (int q = 0; q < nn; q++) {
            snprintf(out, sizeof out, "%s/rig_%s~%s.skin.csv", argv[2], argv[3], names[q]);
            snprintf(outp, sizeof outp, "%s/rig_%s~%s.pdl", argv[2], argv[3], names[q]);
            int g = gen(skin, argv[4], argv[5], "torso", names[q], out);
            if (g == 5) continue;
            if (g) return g;
            if (copyfile(rigp, outp)) return 3;
            printf("variant %s~%s\n", argv[3], names[q]);
            made++;
        }
        printf("variants n=%d\n", made);
        return 0;
    }
    fprintf(stderr, "usage: anatomy_skin_op fill <skin.csv> <anatomy.pdl> <species> <out.csv> | wound <skin.csv> <anatomy.pdl> <species> <part> <layer> <out.csv> | variants <desk> <rig name> <anatomy.pdl> <species>\n");
    return 2;
}
