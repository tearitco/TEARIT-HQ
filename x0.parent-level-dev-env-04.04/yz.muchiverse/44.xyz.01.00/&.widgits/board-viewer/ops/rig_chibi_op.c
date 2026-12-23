/* rig_chibi_op <skin.csv> <template_rig.pdl> <out_rig.pdl> (2026-12-23, owner: switch between voxel / chibi / triangle; "I had a formula for chibi character creation").
 * The sprite itself is chibi (Asa: head 57 percent of the height, legs 16 percent). rig_from_charset_op writes those measured fractions into the skin csv as ONE comment line
 *   # chibi head_w= head_h= torso_w= torso_h= leg_span= leg_h=          (fractions of the figure height; torso_w is the torso band INCLUDING the two arms)
 * This op turns them into the six body PART rows of a box-limb rig at a figure height H = 1.8 blocks, keeping every other row of the template (colours, pistol, ANIM, STATE, TRACK) as it is:
 *   head  : w = head_w H, h = head_h H, d = 0.9 w            torso : w = 0.5 torso_w H (the core: the arms are the outer quarters), h = torso_h H, d = 0.55 w
 *   arm   : w = d = 0.25 torso_w H, h = torso_h H (shoulder to hand)   leg : w = d = the arm width, h = leg_h H   (the torso stands on the legs: torso pos y = leg_h H)
 * Same part names, parents, pivots and the skin voxel resolution as the Minecraft rig, so the SAME skin csv and the SAME animations drive both. Exit 0 ok, 2 usage, 3 csv without the chibi line, 6 write error.
 * Build: gcc -std=gnu11 -O2 -o ops/+x/rig_chibi_op.+x ops/rig_chibi_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc, char **argv) {
    if (argc != 4) { fprintf(stderr, "usage: rig_chibi_op <skin.csv> <template_rig.pdl> <out_rig.pdl>\n"); return 2; }
    double hw_f = 0, hh_f = 0, tw_f = 0, th_f = 0, lh_f = 0, ls_f = 0; int got = 0; char ln[1024]; FILE *f = fopen(argv[1], "r"); if (!f) return 3;
    while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, "# chibi ", 8)) { got = sscanf(ln, "# chibi head_w=%lf head_h=%lf torso_w=%lf torso_h=%lf leg_span=%lf leg_h=%lf", &hw_f, &hh_f, &tw_f, &th_f, &ls_f, &lh_f) == 6; break; }
    fclose(f); if (!got || hw_f <= 0 || hh_f <= 0 || tw_f <= 0 || th_f <= 0 || lh_f <= 0) { fprintf(stderr, "rig_chibi_op: no valid '# chibi' line in %s\n", argv[1]); return 3; }
    const double H = 1.8, hw = hw_f * H, hh = hh_f * H, hd = 0.9 * hw, tw = 0.5 * tw_f * H, th = th_f * H, td = 0.55 * tw, lw = 0.25 * tw_f * H, lh = lh_f * H;
    FILE *in = fopen(argv[2], "r"); if (!in) return 6; char tp[4300]; snprintf(tp, sizeof tp, "%s.tmp", argv[3]); FILE *o = fopen(tp, "w"); if (!o) { fclose(in); return 6; }
    fprintf(o, "# CHIBI proportions (rig_chibi_op from %s, fractions of the figure height, H = 1.8): head %.3f x %.3f, torso %.3f x %.3f, arm %.3f, leg %.3f. Same skin, same animations as the Minecraft rig.\n", argv[1], hw, hh, tw, th, lw, lh);
    while (fgets(ln, sizeof ln, in)) {
        if (!strncmp(ln, "PART | torso |", 14)) fprintf(o, "PART | torso | -     | voxel | 8 | %.3f %.3f %.3f | %.4f 0 %.4f | 0 %.3f 0 | 0 0 0 | 1 1 1 | 255 | skin\n", tw, th, td, tw / 2, td / 2, lh);
        else if (!strncmp(ln, "PART | head ", 12)) fprintf(o, "PART | head  | torso | voxel | 8 | %.3f %.3f %.3f | %.4f 0 %.4f | 0 %.3f 0 | 0 0 0 | 1 1 1 | 255 | skin\n", hw, hh, hd, hw / 2, hd / 2, th);
        else if (!strncmp(ln, "PART | arm_r ", 13)) fprintf(o, "PART | arm_r | torso | voxel | 4 | %.3f %.3f %.3f | %.4f %.3f %.4f | %.4f %.3f 0 | 0 0 0 | 1 1 1 | 255 | skin\n", lw, th, lw, lw / 2, th, lw / 2, tw / 2 + lw / 2, th);
        else if (!strncmp(ln, "PART | arm_l ", 13)) fprintf(o, "PART | arm_l | torso | voxel | 4 | %.3f %.3f %.3f | %.4f %.3f %.4f | %.4f %.3f 0 | 0 0 0 | 1 1 1 | 255 | skin\n", lw, th, lw, lw / 2, th, lw / 2, -(tw / 2 + lw / 2), th);
        else if (!strncmp(ln, "PART | leg_r ", 13)) fprintf(o, "PART | leg_r | torso | voxel | 4 | %.3f %.3f %.3f | %.4f %.3f %.4f | %.4f 0 0 | 0 0 0 | 1 1 1 | 255 | skin\n", lw, lh, lw, lw / 2, lh, lw / 2, tw / 4);
        else if (!strncmp(ln, "PART | leg_l ", 13)) fprintf(o, "PART | leg_l | torso | voxel | 4 | %.3f %.3f %.3f | %.4f %.3f %.4f | %.4f 0 0 | 0 0 0 | 1 1 1 | 255 | skin\n", lw, lh, lw, lw / 2, lh, lw / 2, -tw / 4);
        else fputs(ln, o); }
    fclose(in); if (fclose(o) || rename(tp, argv[3])) return 6; printf("WROTE %s\n", argv[3]); return 0;
}
