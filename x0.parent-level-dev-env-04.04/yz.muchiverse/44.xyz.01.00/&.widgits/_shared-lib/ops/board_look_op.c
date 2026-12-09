/* board_look_op - the board camera as ONE semantic command with a RECEIPT (2026-12-07, D225; the note "quality-control-Dec5": a command carries its full context and answers with a result, not a raw key).
 *   board_look_op <house> <app dir> orbit <x> <y> <level> <dist> <yaw> <pitch>       GAME order (column row level), like the HUD's `pos 7,7,1`; the camera orbits that cell
 *   board_look_op <house> <app dir> eye <col> <row> <level> <acol> <arow> <alevel>    GAME order too (bv_look converts to world itself; MEASURED 2026-12-07: bv_look eye 160 34 126 printed world 160.5 126.5 34.5). Only scene_shot.sh look:eye_x/y/z keys are WORLD (y up)
 * It calls bv_look.+x (the engine's debug camera, cam_look.txt) and prints ONE line: `LOOK|ok|mode=<m>|<bv_look's own line>` or `LOOK|refused|<reason>`.
 * It REFUSES the mistake that cost a session on 2026-12-07: a world-order triple (vertical value second) read as game order puts the camera 126 cells up. Also a pitch outside -90..90, a dist under 1 or over 80, a level over 80.
 * env BV_LOOK = another binary to call (a test double). Exit 0 ok, 2 usage, 5 refused, 6 bv_look failed. Build: gcc -std=gnu11 -O2 -o +x/board_look_op.+x board_look_op.c */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#define WORLD_Y_MAX 80.0   /* rmmc world_y_max is 40; anything over 80 is a mixed-up axis, not a camera */
static int refuse(const char *why) { printf("LOOK|refused|%s\n", why); return 5; }
int main(int argc, char **argv) {
    if (argc < 4) { fputs("usage: board_look_op <house> <app dir> orbit x y level dist yaw pitch | eye ex ey ez ax ay az\n", stderr); return 2; }
    const char *house = argv[1], *app = argv[2], *mode = argv[3]; char text[400]; double v[8]; int n = 0;
    for (int i = 4; i < argc && n < 8; i++) { char *e; v[n] = strtod(argv[i], &e); if (*e) return refuse("a number is not a number"); n++; }
    if (!strcmp(mode, "orbit")) { if (n != 6) return refuse("orbit needs x y level dist yaw pitch (6 numbers)");
        if (v[3] < 1 || v[3] > 80) return refuse("dist must be 1..80 cells"); if (v[5] < -90 || v[5] > 90) return refuse("pitch must be -90..90 degrees"); if (v[2] < 0 || v[2] > WORLD_Y_MAX) return refuse("level must be 0..80");
        snprintf(text, sizeof text, "%g %g %g %g %g %g", v[0], v[1], v[2], v[3], v[4], v[5]); }
    else if (!strcmp(mode, "eye")) { if (n != 6) return refuse("eye needs col row level acol arow alevel (6 GAME-order numbers)");
        if (v[2] > WORLD_Y_MAX || v[5] > WORLD_Y_MAX || v[2] < -10 || v[5] < -10) return refuse("the LEVEL (third value) is outside -10..80: eye takes GAME order col row level; a world triple (y second) looks like this");
        snprintf(text, sizeof text, "eye %g %g %g at %g %g %g", v[0], v[1], v[2], v[3], v[4], v[5]); }
    else return refuse("mode must be orbit or eye");
    for (int i = 0; i < n; i++) if (v[i] != v[i]) return refuse("nan");
    const char *bl = getenv("BV_LOOK"); char bin[PATH_MAX + 80]; if (bl) snprintf(bin, sizeof bin, "%s", bl); else snprintf(bin, sizeof bin, "%s/&.widgits/board-viewer/tools/+x/bv_look.+x", house);
    char appd[PATH_MAX + 8]; snprintf(appd, sizeof appd, "%s", app);
    int p[2]; if (pipe(p)) return 6; pid_t c = fork(); if (c == 0) { dup2(p[1], 1); dup2(p[1], 2); close(p[0]); close(p[1]); execl(bin, bin, appd, house, text, (char *)NULL); _exit(127); }
    close(p[1]); char out[500]; size_t k = 0; ssize_t r; while (k < sizeof out - 1 && (r = read(p[0], out + k, sizeof out - 1 - k)) > 0) k += (size_t)r; out[k] = 0; close(p[0]); int st = 0; waitpid(c, &st, 0); char *nl = strchr(out, '\n'); if (nl) *nl = 0;
    if (!WIFEXITED(st) || WEXITSTATUS(st)) { printf("LOOK|failed|bv_look exit %d: %s\n", WIFEXITED(st) ? WEXITSTATUS(st) : 99, out); return 6; }
    printf("LOOK|ok|mode=%s|%s\n", mode, out); return 0; }
