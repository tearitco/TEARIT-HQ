/* bv_cam_follow_test (2026-12-13, owner: "the board is stuck in the sky; rpg-dust follows, rmmc does not"): does the REAL engine's follow camera (modes 1 and 2) follow a possessed game-driven token (a desk events.txt row, how rmmc's Asa is moved), and how high is the eye above the xelector's layer?
 * Scratch project in argv[1] (the same shape as bv_token_follow_test), engine in env BV3D_BIN. It prints the scene receipt eye (cam_eye_x/y/z) for several token cells and xelector layers, and CHECKS: (1) mode 2: when the token moves 17 cells, the eye moves with it (within 9 cells of the token); (2) mode 1 likewise; (3) mode 3 with a camera base does NOT follow (control).
 * Exit 0 = all held, 1 = a check failed, 2 = setup/run problem. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <math.h>
#include <sys/stat.h>
static char dir[600]; static int bad = 0;
static void wr(const char *rel, const char *txt) { char p[800]; snprintf(p, sizeof p, "%s/%s", dir, rel); FILE *f = fopen(p, "w"); if (!f) { perror(p); exit(2); } fputs(txt, f); fclose(f); }
static void md(const char *rel) { char p[800]; snprintf(p, sizeof p, "%s/%s", dir, rel); mkdir(p, 0755); }
static void check(int ok, const char *what) { printf("%s: %s\n", ok ? "ok  " : "FAIL", what); if (!ok) bad = 1; }
static void token(int x, int y) { char b[900], p[900], row[200]; snprintf(b, sizeof b, "mkdir -p '%s/pieces/system/maps/m/d1'", dir); if (system(b)) exit(2); snprintf(row, sizeof row, "%d %d 200 60 60 joe 0 0 0 0 0\n", x, y); snprintf(p, sizeof p, "%s/pieces/system/maps/m/d1/events.txt", dir); FILE *f = fopen(p, "w"); if (!f) exit(2); fputs(row, f); fclose(f); }
static void setup(int mode, int sz, const char *extra) { md(""); md("pieces"); md("pieces/system"); md("pieces/display"); md("pieces/world_01"); md("pieces/xelector_01"); wr("pieces/world_01/state.txt", "desk_id=d1\nmap_id=m\n");
    char rows[1800] = ""; for (int i = 0; i < 40; i++) strcat(rows, "........................................\n"); wr("pieces/system/board.txt", rows);
    char b[900]; snprintf(b, sizeof b, "focused_project_root=%s\nrender_mode=1\ncamera_mode=%d\nselector_x=2\nselector_y=10\ncurrent_z=%d\ncam_yaw=180\ncam_pitch=6\ncam_pan_x=0\ncam_pan_y=0\ncam_pan_z=0\ncam_z_level=0\n%s", dir, mode, sz, extra); wr("pieces/system/bv_state.txt", b);
    snprintf(b, sizeof b, "entity_type=xelector\npos_x=2\npos_y=10\npos_z=%d\npossessed_id=joe\n", sz); wr("pieces/xelector_01/state.txt", b); }
static int eye(double *x, double *y, double *z) { const char *bin = getenv("BV3D_BIN"); if (!bin) bin = "ops/+x/bv_render_3d.+x"; char cmd[1900]; snprintf(cmd, sizeof cmd, "cd '%s' && timeout 60 '%s' >/dev/null 2>&1", dir, bin); if (system(cmd) != 0) return 2;
    char p[800], l[200]; snprintf(p, sizeof p, "%s/pieces/display/scene_receipt.pdl", dir); FILE *f = fopen(p, "r"); if (!f) return 2; *x = *y = *z = -9999; while (fgets(l, sizeof l, f)) { if (!strncmp(l, "cam_eye_x=", 10)) *x = atof(l + 10); if (!strncmp(l, "cam_eye_y=", 10)) *y = atof(l + 10); if (!strncmp(l, "cam_eye_z=", 10)) *z = atof(l + 10); } fclose(f); return *x == -9999 ? 2 : 0; }
int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s <scratch dir>\n", argv[0]); return 2; } snprintf(dir, sizeof dir, "%s", argv[1]); double x, y, z, x2, y2, z2;
    for (int mode = 2; mode >= 1; mode--) { setup(mode, 17, ""); token(3, 11); if (eye(&x, &y, &z)) { fprintf(stderr, "engine run failed\n"); return 2; } token(20, 11); if (eye(&x2, &y2, &z2)) return 2;
        printf("mode %d: token 3,11 eye %.1f %.1f %.1f | token 20,11 eye %.1f %.1f %.1f\n", mode, x, y, z, x2, y2, z2);
        check(fabs(x2 - 20.5) < 9.0, mode == 2 ? "mode 2: the eye follows the possessed token (within 9 cells of it)" : "mode 1: the eye follows the possessed token (within 9 cells of it)"); }
    setup(2, 17, ""); token(20, 11); if (eye(&x, &y, &z)) return 2; double a = y; setup(2, 25, ""); token(20, 11); if (eye(&x, &y, &z)) return 2; printf("eye height at xelector layer 17: %.1f, at layer 25: %.1f\n", a, y);
    check(y - a > 4.0, "the eye height follows the xelector layer (8 layers higher gives a clearly higher eye)");
    setup(3, 17, "cam_base_x=5\ncam_base_z=8\n"); token(3, 11); if (eye(&x, &y, &z)) return 2; token(20, 11); if (eye(&x2, &y2, &z2)) return 2; printf("mode 3 with a base: eye %.1f -> %.1f\n", x, x2);
    check(fabs(x2 - x) < 0.5, "CONTROL: mode 3 with its own camera base does not follow the token");
    return bad; }
