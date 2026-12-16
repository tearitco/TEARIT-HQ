/* gym_shot_op.c - photograph what a DRIVEN gym session produced (D229, 2026-12-08, owner: "real playable driven video frame proofs").
 *   gym_shot_op <house> <events.txt of the session's desk> <out.png> [high|low]
 * The events file is the PROJECTION the real verbs wrote (rmmc_verb -> gym_op -> rmmc_project_op --gym): this op takes its `machine:` row(s) and Asa's `rig:asa` row and injects exactly those into a scratch copy of the live board
 * (scene_shot.sh with edit: arguments; trees, cracks and the live Asa row are cut from the COPY, the island is at the 128-box cap), at the camera that frames the machine. Nothing here decides a position or a state: no row, no photograph.
 * Exit 0 the photograph was made; 2 usage; 3 no machine row in the events file; 4 scene_shot failed. The engine is the current build (SHOT_BIN). Prints the rows it injected. */
#define _POSIX_C_SOURCE 200809L
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
static void esc(const char *s, char *o, size_t n) { size_t k = 0; for (; *s && k + 2 < n; s++) if (*s != '\n' && *s != '\r') o[k++] = *s; o[k] = 0; }   /* the raw row: scene_shot.sh takes one argv element per edit and does NOT decode %20 (only tutorial_shoot_op does) */
int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: gym_shot_op <house> <events.txt> <out.png> [high|low]\n"); return 2; }
    const char *house = argv[1], *evf = argv[2], *out = argv[3], *cam = argc > 4 ? argv[4] : "low";
    FILE *f = fopen(evf, "r"); if (!f) { fprintf(stderr, "no events file %s\n", evf); return 3; }
    char l[300], mrow[300] = "", arow[300] = "";
    while (fgets(l, sizeof l, f)) { if (strstr(l, " machine:")) snprintf(mrow, sizeof mrow, "%s", l); else if (strstr(l, " rig:asa ")) snprintf(arow, sizeof arow, "%s", l); }
    fclose(f); if (!mrow[0]) { fprintf(stderr, "no machine row in %s\n", evf); return 3; }
    static const char *EV = "pieces/system/maps/rmmc/rmmc-alpha/events.txt";
    char app[PATH_MAX + 64], sh[PATH_MAX + 96], bin[PATH_MAX + 96], a1[400], a2[400], c1[400], c2[400], c3[400], e1[PATH_MAX], e2[PATH_MAX], e3[PATH_MAX], m[400], a[400], ma[PATH_MAX + 500], aa[PATH_MAX + 500];
    snprintf(app, sizeof app, "%s/@.apps/rpg-edit-hq", house); snprintf(sh, sizeof sh, "%s/&.widgits/board-viewer/tools/scene_shot.sh", house); snprintf(bin, sizeof bin, "%s/&.widgits/board-viewer/ops/+x/bv_render_3d.+x", house);
    setenv("SHOT_BIN", bin, 1);
    const char *eye = !strcmp(cam, "high") ? "look:eye_x=160.5 look:eye_y=15 look:eye_z=121.5 look:at_x=158.3 look:at_y=10 look:at_z=114.8" : "look:eye_x=160.5 look:eye_y=11 look:eye_z=119 look:at_x=158.3 look:at_y=7.5 look:at_z=114.8";
    (void)a1; (void)a2; (void)c1; (void)c2; (void)c3;
    snprintf(e1, sizeof e1, "edit:%s|/tree:/d", EV); snprintf(e2, sizeof e2, "edit:%s|/crack:/d", EV); snprintf(e3, sizeof e3, "edit:%s|/rig:asa/d", EV);
    esc(mrow, m, sizeof m); snprintf(ma, sizeof ma, "edit:%s|1i%s", EV, m);
    char *av[24]; int n = 0; av[n++] = "sh"; av[n++] = sh; av[n++] = app; av[n++] = (char *)out;
    char eyecopy[400]; snprintf(eyecopy, sizeof eyecopy, "%s", eye); for (char *t = strtok(eyecopy, " "); t && n < 14; t = strtok(NULL, " ")) av[n++] = strdup(t);
    av[n++] = e1; av[n++] = e2; av[n++] = e3; av[n++] = ma;
    if (arow[0]) { esc(arow, a, sizeof a); snprintf(aa, sizeof aa, "edit:%s|1i%s", EV, a); av[n++] = aa; }
    av[n] = NULL; printf("machine row: %.*s\n", (int)strcspn(mrow, "\n"), mrow); if (arow[0]) printf("asa row: %.*s\n", (int)strcspn(arow, "\n"), arow);
    fflush(stdout); pid_t c = fork(); if (c == 0) { execv("/bin/sh", av); _exit(127); }
    int st = 0; waitpid(c, &st, 0); if (!WIFEXITED(st) || WEXITSTATUS(st) != 0) { fprintf(stderr, "scene_shot failed (%d)\n", WIFEXITED(st) ? WEXITSTATUS(st) : -1); return 4; }
    printf("photo %s\n", out); return 0;
}
