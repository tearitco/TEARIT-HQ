/* doom_skin_op - paints a Minecraft-style PIXEL SKIN for a Doom imp or demon (2026-12-09, owner: "new skins should be easy, use a generator").
 *   doom_skin_op <imp|demon> [skins.pdl] > rig_<name>.skin.csv      the palette comes from the PALETTE rows of skins.pdl (each row names a word of the concept bank image words), a role missing there uses the built-in value; header + 1632 rows `part,face,u,v,r,g,b`, the format of rmmc's rig_asa.skin.csv (the engine reads rig_<name>.skin.csv beside the desk)
 * Parts head torso larm rarm lleg rleg; faces F B L R T D; head faces 8x8, torso F/B 8x12, L/R 4x12, T/D 8x4, limbs F/B/L/R 4x12, T/D 4x4.
 * Deterministic: noise is an integer hash of part, face, u, v (no rand, no clock). Exit 0, 2 on a bad kind (nothing on stdout). Pure: writes only stdout.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/doom_skin_op.+x ops/doom_skin_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const char *PN[6] = { "head", "torso", "larm", "rarm", "lleg", "rleg" }, FN[6] = { 'F', 'B', 'L', 'R', 'T', 'D' };
static unsigned hash(int p, int f, int u, int v) { unsigned h = 2166136261u; int a[4] = { p, f, u, v }; for (int i = 0; i < 4; i++) { h ^= (unsigned)a[i] + 0x9e37u; h *= 16777619u; h ^= h >> 13; } return h; }
static int cl(int x) { return x < 0 ? 0 : x > 255 ? 255 : x; }
int main(int argc, char **argv) {
    int demon;
    if ((argc != 2 && argc != 3) || (strcmp(argv[1], "imp") && strcmp(argv[1], "demon"))) { fprintf(stderr, "usage: doom_skin_op <imp|demon> [skins.pdl]\n"); return 2; }
    demon = !strcmp(argv[1], "demon");
    int skin[3] = { demon ? 110 : 120, demon ? 30 : 72, demon ? 26 : 44 }, belly[3] = { demon ? 200 : 168, demon ? 150 : 112, demon ? 120 : 72 };
    int eye[3] = { 255, demon ? 120 : 210, demon ? 20 : 40 }, dark[3] = { demon ? 28 : 40, demon ? 18 : 28, demon ? 18 : 24 }, bone[3] = { 225, 215, 190 }, mouth[3] = { 50, 20, 16 };
    if (argc == 3) {   /* the PALETTE rows of skins.pdl: PALETTE | kind | role | r | g | b | word id (the word is a concept-bank image word; the op only reads the numbers) */
        FILE *pf = fopen(argv[2], "r"); char ln[200];
        if (!pf) { fprintf(stderr, "doom_skin_op: cannot read %s\n", argv[2]); return 3; }
        while (fgets(ln, sizeof ln, pf)) { char kd[16], ro[16]; int r, g, b; int *t = NULL;
            if (sscanf(ln, "PALETTE | %15s | %15s | %d | %d | %d", kd, ro, &r, &g, &b) != 5 || strcmp(kd, argv[1])) continue;
            t = !strcmp(ro, "skin") ? skin : !strcmp(ro, "belly") ? belly : !strcmp(ro, "eye") ? eye : !strcmp(ro, "mouth") ? mouth : !strcmp(ro, "dark") ? dark : !strcmp(ro, "bone") ? bone : NULL;
            if (t) { t[0] = cl(r); t[1] = cl(g); t[2] = cl(b); } }
        fclose(pf);
    }
    puts("part,face,u,v,r,g,b");
    for (int p = 0; p < 6; p++) for (int f = 0; f < 6; f++) {
        int w = 4, h = 12;
        if (p == 0) { w = 8; h = 8; }
        else if (p == 1) { if (f < 2) { w = 8; h = 12; } else if (f < 4) { w = 4; h = 12; } else { w = 8; h = 4; } }
        else if (f >= 4) { w = 4; h = 4; }
        for (int v = 0; v < h; v++) for (int u = 0; u < w; u++) {
            unsigned hv = hash(p, f, u, v); int n = (int)(hv % 29u) - 14; const int *c = skin; int r, g, b;
            if (p == 1 && f == 0 && u >= 1 && u <= 6 && v >= 3 && v <= 9) c = belly;                                   /* the lighter belly patch on the chest */
            if (p == 1 && f == 1 && u % 2 == 0 && v < 3) c = bone;                                                       /* a ridge of spikes down the top of the back */
            if (p == 0 && f == 0) { if (v == 3 && ((u >= 1 && u <= 2) || (u >= 5 && u <= 6))) c = eye; if (v == 5 && u >= 2 && u <= 5) c = mouth; }   /* the angry eyes and the mouth line */
            if (p == 0 && f == 4 && v == 3 && (u == 1 || u == 6 || (demon && (u == 2 || u == 5)))) c = bone;            /* the horn tips (the demon has two pairs) */
            if (p == 0 && f == 4 && demon && v == 2 && (u == 1 || u == 2 || u == 5 || u == 6)) c = bone;
            if ((p == 2 || p == 3) && f == 4 && u % 2 == 0 && v % 2 == 0) c = bone;                                       /* shoulder spikes */
            if ((p == 2 || p == 3) && (f == 0 || f == 1) && v == 11) c = dark;                                           /* the claws */
            if ((p == 4 || p == 5) && f == 0 && v == 11) c = dark;                                                       /* the toes */
            int noisy = !(c == eye || c == mouth || c == dark);
            r = c[0] + (noisy ? n : 0); g = c[1] + (noisy ? n * 2 / 3 : 0); b = c[2] + (noisy ? n / 2 : 0);
            printf("%s,%c,%d,%d,%d,%d,%d\n", PN[p], FN[f], u, v, cl(r), cl(g), cl(b));
        }
    }
    return 0;
}
