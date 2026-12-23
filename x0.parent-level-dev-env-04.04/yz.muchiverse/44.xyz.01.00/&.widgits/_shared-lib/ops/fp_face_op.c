/* fp_face_op - turn the FIRST-PERSON camera to the direction the marine faces (2026-12-22, D271; owner: "the flash/gunshot goes in the wrong direction of the monster").
 *   fp_face_op <session> <play_state.txt> [--dry]
 * Reads `facing=N|E|S|W` from the play-state projection and writes `cam_yaw=` into <session>/pieces/system/bv_state.txt (atomic temp + rename; the key is appended when missing).
 * The engine's forward vector is (sin yaw, cos yaw) with world x = east and world z = south (bv_render_3d.c build_camera), so yaw 0 = SOUTH, 90 = EAST, 180 = NORTH, 270 = WEST.
 * The camera yaw is a PREFERENCE (the keys q/e write the same key), never game state. Only the session you name is touched: never pass the owner's live session.
 * Prints `FACE facing=<c> yaw=<deg>`; --dry prints it and writes nothing. Exit 0 ok, 2 usage or no/bad facing line, 3 a file is missing or not writable.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/fp_face_op.+x ops/fp_face_op.c */
#define _POSIX_C_SOURCE 200809L
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int main(int argc, char **argv) {
    int dry = argc == 4 && !strcmp(argv[3], "--dry");
    if (argc != 3 && !dry) { fprintf(stderr, "ERR usage\n"); return 2; }
    FILE *f = fopen(argv[2], "r"); if (!f) { fprintf(stderr, "ERR no play state\n"); return 3; }
    char line[512], c = 0; while (fgets(line, sizeof line, f)) if (!strncmp(line, "facing=", 7)) c = line[7];
    fclose(f);
    int yaw = c == 'S' ? 0 : c == 'E' ? 90 : c == 'N' ? 180 : c == 'W' ? 270 : -1;
    if (yaw < 0) { fprintf(stderr, "ERR no facing\n"); return 2; }
    printf("FACE facing=%c yaw=%d\n", c, yaw);
    if (dry) return 0;
    char sp[PATH_MAX], tp[PATH_MAX + 8];
    snprintf(sp, sizeof sp, "%s/pieces/system/bv_state.txt", argv[1]); snprintf(tp, sizeof tp, "%s.tmp", sp);
    FILE *in = fopen(sp, "r"); if (!in) { fprintf(stderr, "ERR no bv_state\n"); return 3; }
    FILE *out = fopen(tp, "w"); if (!out) { fclose(in); fprintf(stderr, "ERR cannot write\n"); return 3; }
    int seen = 0; while (fgets(line, sizeof line, in)) { if (!strncmp(line, "cam_yaw=", 8)) { fprintf(out, "cam_yaw=%d\n", yaw); seen = 1; } else fputs(line, out); }
    if (!seen) fprintf(out, "cam_yaw=%d\n", yaw);
    fclose(in); if (fclose(out) != 0 || rename(tp, sp) != 0) { fprintf(stderr, "ERR cannot write\n"); return 3; }
    return 0;
}
