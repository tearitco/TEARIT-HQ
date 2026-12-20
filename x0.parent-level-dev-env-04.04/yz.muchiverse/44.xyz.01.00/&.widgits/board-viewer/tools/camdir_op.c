/* camdir_op (2026-12-20): the CAMERA DIRECTOR, the one op that frames a shot on a 3D board deterministically (film and presentation standard, BOOK !.PRESENTATIONS... section "Film standard").
 * Why it exists (measured in bv_render_3d.c, 2026-12-20): in camera mode 3 the camera sits on its OWN base cell (cam_base_x/cam_base_z in bv_state.txt), not on the cursor; eye = base + pan, eye.y = 12 + 2*cam_z_level; yaw and pitch are absolute. A jump that moves only the cursor and the camera numbers leaves the base behind, so the framing drifts. This op writes target, cursor, base and the camera numbers TOGETHER.
 * Usage: camdir_op shot <session_dir> <x> <y> <yaw> <pitch> <pan_x> <pan_y> <pan_z> <z_level>   write the shot (atomic), then bump bv_screen_changed so the engine redraws
 *        camdir_op show <session_dir>                                                           print the camera keys as `key=value` lines
 * Exit 0 ok; 2 bad usage or number out of range (x,y 0..999, yaw 0..359, pitch -90..89, pan/level -200..200); 3 session folder or bv_state.txt missing. Writes only the camera keys, the selector and the base; every other line is kept. A camera is a view, not a game fact: no ledger row. */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXL 400
static int parse(const char *s, long lo, long hi, long *out) { char *e; long v; if (!*s) return 0; v = strtol(s, &e, 10); if (*e || v < lo || v > hi) return 0; *out = v; return 1; }

int main(int argc, char **argv) {
    char path[PATH_MAX], tmp[PATH_MAX + 8], *lines[MAXL]; int n = 0, i, k; FILE *f;
    if (argc >= 3 && !strcmp(argv[1], "show") && argc == 3) {
        char ln[512];
        snprintf(path, sizeof path, "%s/pieces/system/bv_state.txt", argv[2]);
        if (!(f = fopen(path, "r"))) return 3;
        while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, "cam_", 4) || !strncmp(ln, "selector_", 9) || !strncmp(ln, "camera_mode", 11)) fputs(ln, stdout);
        fclose(f); return 0;
    }
    if (argc == 11 && !strcmp(argv[1], "shot")) {
        long x, y, yaw, pitch, px, py, pz, lv; char kv[9][2][40]; char ln[512];
        if (!parse(argv[3], 0, 999, &x) || !parse(argv[4], 0, 999, &y) || !parse(argv[5], 0, 359, &yaw) || !parse(argv[6], -90, 89, &pitch) || !parse(argv[7], -200, 200, &px) || !parse(argv[8], -200, 200, &py) || !parse(argv[9], -200, 200, &pz) || !parse(argv[10], -200, 200, &lv)) return 2;
        snprintf(path, sizeof path, "%s/pieces/system/bv_state.txt", argv[2]);
        if (!(f = fopen(path, "r"))) return 3;
        while (n < MAXL && fgets(ln, sizeof ln, f)) lines[n++] = strdup(ln);
        fclose(f);
        { const char *keys[9] = { "selector_x", "selector_y", "cam_base_x", "cam_base_z", "camera_mode", "cam_yaw", "cam_pitch", "cam_pan_x", "cam_pan_y" };
          long vals[9] = { x, y, x, y, 3, yaw, pitch, px, py };
          for (k = 0; k < 9; k++) { snprintf(kv[k][0], 40, "%s", keys[k]); snprintf(kv[k][1], 40, "%ld", vals[k]); } }
        { const char *k2[2] = { "cam_pan_z", "cam_z_level" }; long v2[2] = { pz, lv }; char extra[2][2][40]; int e;
          for (e = 0; e < 2; e++) { snprintf(extra[e][0], 40, "%s", k2[e]); snprintf(extra[e][1], 40, "%ld", v2[e]); }
          for (k = 0; k < 11; k++) {
            const char *key = k < 9 ? kv[k][0] : extra[k - 9][0], *val = k < 9 ? kv[k][1] : extra[k - 9][1]; int hit = 0; size_t kl = strlen(key);
            for (i = 0; i < n; i++) if (!strncmp(lines[i], key, kl) && lines[i][kl] == '=') { char nl[800]; snprintf(nl, sizeof nl, "%s=%s\n", key, val); free(lines[i]); lines[i] = strdup(nl); hit = 1; break; }
            if (!hit && n < MAXL) { char nl[800]; snprintf(nl, sizeof nl, "%s=%s\n", key, val); lines[n++] = strdup(nl); }
          } }
        snprintf(tmp, sizeof tmp, "%s.tmp", path);
        if (!(f = fopen(tmp, "w"))) return 3;
        for (i = 0; i < n; i++) { fputs(lines[i], f); free(lines[i]); }
        if (fclose(f) != 0 || rename(tmp, path) != 0) return 3;
        { char np[PATH_MAX]; snprintf(np, sizeof np, "%s/pieces/system/bv_screen_changed.txt", argv[2]); f = fopen(np, "a"); if (f) { fputc('.', f); fclose(f); } }   /* the redraw marker grows */
        printf("SHOT %ld,%ld yaw %ld pitch %ld pan %ld,%ld,%ld level %ld\n", x, y, yaw, pitch, px, py, pz, lv);
        return 0;
    }
    fprintf(stderr, "usage: camdir_op shot <session> x y yaw pitch pan_x pan_y pan_z level | show <session>\n");
    return 2;
}
