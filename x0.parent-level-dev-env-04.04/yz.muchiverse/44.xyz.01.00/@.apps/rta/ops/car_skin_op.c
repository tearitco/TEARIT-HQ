/* car_skin_op <out rig_<name>.skin.csv> <sedan|pickup> <body r> <body g> <body b>
 * Writes the voxel SKIN of a car rig (prototype 2026-12-24, owner: "use more detail in the car"). A car rig reuses the six human part names:
 *   torso = the body (grid 12 wide x H high x 32 long), head = the windshield (12x5x2), rarm/larm/rleg/lleg = the four wheels (3x16x16, a true disc).
 * Skin format (bv_rig.h): `size,<part>,w,h,d` and `<part>,<face F B L R T D>,u,v,r,g,b`. A voxel WITHOUT a row is a HOLE (see-through): that is how the open cockpit, the pickup bed and the clear windshield glass are made.
 * Faces: F front (u across, v down), B back, L R sides (u along the car front to back, v down), T top (u across, v front to back), D bottom (also the cockpit floor: interior bottom voxels use it).
 * Detail: panel colour, door seams and handles, wheel arches, headlights, grille, tail lights, plate, bumpers, hood stripe (sedan), tailgate, round-cornered wheels with hubs, framed windshield.
 * Exit 0 ok | 2 usage | 6 write failed. stdout: `kind=<k> rows=<n> holes_top=<n>` (holes_top = top-face voxels left open). Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o car_skin_op car_skin_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define WN 32   /* the wheel grid: 3 wide x WN x WN voxels per wheel (a true disc; 16 gave a visible polygon) */
static FILE *g_f; static int g_rows;
static void P(const char *part, char face, int u, int v, int r, int g, int b) { fprintf(g_f, "%s,%c,%d,%d,%d,%d,%d\n", part, face, u, v, r, g, b); g_rows++; }
static int cl(int x) { return x < 0 ? 0 : x > 255 ? 255 : x; }
int main(int argc, char **argv) {
    if (argc != 6 || (strcmp(argv[2], "sedan") && strcmp(argv[2], "pickup"))) { fprintf(stderr, "usage: car_skin_op <out.skin.csv> <sedan|pickup> <r> <g> <b>\n"); return 2; }
    int pick = !strcmp(argv[2], "pickup"), R = cl(atoi(argv[3])), G = cl(atoi(argv[4])), B = cl(atoi(argv[5]));
    g_f = fopen(argv[1], "w"); if (!g_f) return 6;
    const int W = 12, H = pick ? 5 : 4, D = 32;
    fprintf(g_f, "size,head,12,5,2\nsize,torso,%d,%d,%d\nsize,rarm,3,%d,%d\nsize,larm,3,%d,%d\nsize,rleg,3,%d,%d\nsize,lleg,3,%d,%d\n", W, H, D, WN, WN, WN, WN, WN, WN, WN, WN);
    int dr = R * 55 / 100, dg = G * 55 / 100, db = B * 55 / 100;
    /* cockpit (open top) and, for the pickup, the open bed; everything else on top is painted */
    int ck0 = pick ? 9 : 11, ck1 = pick ? 17 : 22, bed0 = 20, bed1 = 30, holes = 0;
    /* ---- body: front, back */
    for (int v = 0; v < H; v++) for (int u = 0; u < W; u++) {
        int r = R, g = G, b = B;
        if (v == H - 1) { r = g = 170; b = 175; }                                  /* bumper */
        else if (v == 1 && ((u >= 1 && u <= 2) || (u >= 9 && u <= 10))) { r = 255; g = 245; b = 180; }   /* headlights */
        else if (u >= 4 && u <= 7 && v >= 1) { r = 25; g = 25; b = 28; }           /* grille */
        P("torso", 'F', u, v, r, g, b);
        r = R; g = G; b = B;
        if (v == H - 1) { r = g = 170; b = 175; }
        else if (v <= 1 && (u <= 2 || u >= 9)) { r = 255; g = 30; b = 30; }       /* tail lights */
        else if (v == 1 && u >= 4 && u <= 7) { r = 240; g = 240; b = 230; }       /* plate */
        P("torso", 'B', u, v, r, g, b);
    }
    /* ---- body: the two sides */
    for (int s = 0; s < 2; s++) for (int v = 0; v < H; v++) for (int u = 0; u < D; u++) {
        int r = R, g = G, b = B;
        if (v >= H - 2 && ((u >= 3 && u <= 9) || (u >= 23 && u <= 29))) { r = 18; g = 18; b = 20; }       /* wheel arches */
        else if ((u == 13 || u == 22) && v < H - 1) { r = dr; g = dg; b = db; }                         /* door seams */
        else if (u == 15 && v == 1) { r = 210; g = 210; b = 215; }                                      /* handle */
        else if (pick && u >= bed0 - 1 && u <= bed1 && v == 0) { r = dr; g = dg; b = db; }              /* bed rail */
        P("torso", s ? 'R' : 'L', u, v, r, g, b);
    }
    /* ---- body: top (u across, v front to back) and bottom */
    for (int v = 0; v < D; v++) for (int u = 0; u < W; u++) {
        int open = (v >= ck0 && v <= ck1) || (pick && v >= bed0 && v <= bed1);
        if (open) { holes++; continue; }
        int r = R, g = G, b = B;
        if (!pick && v < ck0 && (u == 5 || u == 6)) r = g = b = 235;               /* hood stripe */
        if (pick && v > ck1 && v < bed0) { r = dr; g = dg; b = db; }               /* cab back wall */
        P("torso", 'T', u, v, r, g, b);
    }
    for (int v = 0; v < D; v++) for (int u = 0; u < W; u++) P("torso", 'D', u, v, 34, 34, 38);   /* underside and cockpit floor */
    /* ---- windshield: frame, clear glass (no row = hole) */
    for (int f = 0; f < 2; f++) for (int v = 0; v < 5; v++) for (int u = 0; u < 12; u++) {
        if (v == 0) P("head", f ? 'B' : 'F', u, v, 30, 60, 110);                     /* sun strip */
        else if (v == 4 || u == 0 || u == 11) P("head", f ? 'B' : 'F', u, v, 22, 22, 26);
    }
    for (int v = 0; v < 2; v++) for (int u = 0; u < 12; u++) { P("head", 'T', u, v, 22, 22, 26); P("head", 'D', u, v, 22, 22, 26); }
    for (int v = 0; v < 5; v++) for (int u = 0; u < 2; u++) { P("head", 'L', u, v, 22, 22, 26); P("head", 'R', u, v, 22, 22, 26); }
    /* ---- wheels (2026-12-24, owner: "make wheels round"): a 3 x WN x WN grid per wheel, WN = 32 (the old one was an 8 x 8 octagon). The side faces L and R carry a true DISC: a voxel is a hole (see-through) when its centre is farther than WN/2 voxels from the axle, so the silhouette is round; black tyre out to 0.7 of the radius, silver rim with a cross and an X of lighter spokes, a grey hub inside 0.275. Squared radii, so no maths library. The tread faces (F B T D) are the black tyre. */
    static const char *wp[4] = { "rarm", "larm", "rleg", "lleg" };
    for (int w = 0; w < 4; w++) {
        for (int v = 0; v < WN; v++) for (int u = 0; u < WN; u++) {
            double dx = u - (WN - 1) / 2.0, dy = v - (WN - 1) / 2.0, rr = dx * dx + dy * dy, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, df = ax > ay ? ax - ay : ay - ax;
            if (rr > (WN / 2.0) * (WN / 2.0)) continue;                                    /* outside the tyre: a hole */
            int r = 22, g = 22, b = 24;                                 /* the tyre */
            if (rr <= 0.49 * (WN / 2.0) * (WN / 2.0)) { r = 112; g = 112; b = 118; if (ax < 0.1125 * WN / 2.0 || ay < 0.1125 * WN / 2.0 || df < 0.1125 * WN / 2.0) { r = 205; g = 205; b = 210; } }   /* the rim, spokes lighter */
            if (rr <= 0.0756 * (WN / 2.0) * (WN / 2.0)) { r = g = b = 100; }                        /* the hub */
            P(wp[w], 'L', u, v, r, g, b); P(wp[w], 'R', u, v, r, g, b);
        }
        for (int v = 0; v < WN; v++) for (int u = 0; u < 3; u++) { P(wp[w], 'F', u, v, 22, 22, 24); P(wp[w], 'B', u, v, 22, 22, 24); }
        for (int v = 0; v < WN; v++) for (int u = 0; u < 3; u++) { P(wp[w], 'T', u, v, 22, 22, 24); P(wp[w], 'D', u, v, 22, 22, 24); }
    }
    if (fclose(g_f)) return 6;
    printf("kind=%s rows=%d holes_top=%d\n", argv[2], g_rows, holes);
    return 0;
}
