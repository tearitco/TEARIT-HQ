/* board_shot_op (2026-12-21, owner: "build tools that make you feel like you have fast harnessed controls"): ONE command = point the 3D board's camera, wait until the engine has really drawn it, and write the PNG.
 *   board_shot_op <session> <window_id> <out.png> shot  <x> <y> <yaw> <pitch> <pan_x> <pan_y> <pan_z> <level>   (camdir_op shot)
 *   board_shot_op <session> <window_id> <out.png> eye   <x> <y> <z> <yaw> <pitch>                              (exact eye in scene coordinates: camdir_op shot to set yaw and pitch, then camdir_op eye)
 *   board_shot_op <session> <window_id> <out.png> keys  <text>                                                 (press the keys like a person, bv_keys, then photograph)
 *   board_shot_op <session> <window_id> <out.png> now                                                          (photograph what is on screen after a redraw nudge)
 * It records the mtime of pieces/display/rgb_frame_3d_overlay.raw, makes the change (camdir_op already appends the redraw key 126), polls every 20 ms until the frame file changes (limit 10 s), waits 150 ms for the window to show it, then runs dump_frame_png_op.
 * Prints `SHOT ok <ms to a new frame> <out.png>` or `SHOT stale <out.png>` (no new frame in 10 s: the picture may be OLD, do not trust it). Exit 0 ok, 3 stale, 2 usage, 4 a tool failed.
 * Tools are found beside this binary: ../tools/+x/camdir_op.+x, bv_keys.+x and the shared dump_frame_png_op.+x under ../../_shared-lib/ops/+x/. fork/exec only, no shell.
 * Build: gcc -std=gnu11 -Wall -Wextra -Wno-format-truncation -O2 -o tools/+x/board_shot_op.+x tools/board_shot_op.c */
#define _GNU_SOURCE
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static char tools[PATH_MAX], shared[PATH_MAX];

static int run(char *const argv[]) {
    pid_t p = fork();
    if (p < 0) return -1;
    if (p == 0) { int dn = open("/dev/null", O_WRONLY); if (dn >= 0) dup2(dn, 1); execv(argv[0], argv); _exit(127); }
    int st = 0; waitpid(p, &st, 0);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000.0 + t.tv_nsec / 1e6; }
static long long mtime_ns(const char *path) { struct stat s; if (stat(path, &s)) return -1; return (long long)s.st_mtim.tv_sec * 1000000000LL + s.st_mtim.tv_nsec; }
static void nap(int ms) { struct timespec t = { ms / 1000, (ms % 1000) * 1000000L }; nanosleep(&t, NULL); }

int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "usage: board_shot_op <session> <window_id> <out.png> shot|eye|keys|now ...\n"); return 2; }
    const char *ses = argv[1], *win = argv[2], *out = argv[3], *verb = argv[4];
    char self[PATH_MAX], cam[PATH_MAX + 64], keys[PATH_MAX + 64], dump[PATH_MAX + 64], frame[PATH_MAX + 64], relay[PATH_MAX + 64], *sl;
    ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
    if (n <= 0) return 4;
    self[n] = 0; sl = strrchr(self, '/'); if (!sl) return 4; *sl = 0;      /* .../tools/+x */
    snprintf(cam, sizeof cam, "%s/camdir_op.+x", self);
    snprintf(keys, sizeof keys, "%s/bv_keys.+x", self);
    snprintf(dump, sizeof dump, "%s/../../../_shared-lib/ops/+x/dump_frame_png_op.+x", self);
    snprintf(frame, sizeof frame, "%s/pieces/display/rgb_frame_3d_overlay.raw", ses);
    snprintf(relay, sizeof relay, "%s/pieces/apps/player_app/interact_relay.txt", ses);
    (void)tools; (void)shared;
    long long m0 = mtime_ns(frame); double t0 = now_ms(); int rc = 0;
    if (!strcmp(verb, "shot") && argc == 13) {
        char *a[] = { cam, "shot", (char *)ses, argv[5], argv[6], argv[7], argv[8], argv[9], argv[10], argv[11], argv[12], NULL };
        rc = run(a);
    } else if (!strcmp(verb, "eye") && argc == 10) {
        char cxs[24], czs[24]; snprintf(cxs, sizeof cxs, "%d", (int)atof(argv[5])); snprintf(czs, sizeof czs, "%d", (int)atof(argv[7]));      /* the cursor and camera base go to the eye cell: the board crops around the cursor, a cursor at 0,0 hid the Moon */
        char *a[] = { cam, "shot", (char *)ses, cxs, czs, argv[8], argv[9], "0", "0", "0", "-38", NULL };      /* level -38 = the baseline of the c/v height scale under an exact eye (bv_render_3d.c: h * 1.5^(level+38)); yaw and pitch (the cell is irrelevant under an exact eye) */
        rc = run(a);
        if (!rc) { char *b[] = { cam, "eye", (char *)ses, argv[5], argv[6], argv[7], NULL }; rc = run(b); }
    } else if (!strcmp(verb, "keys") && argc == 6) {
        char *a[] = { keys, (char *)ses, argv[5], NULL };
        rc = run(a);
    } else if (!strcmp(verb, "now") && argc == 5) {
        FILE *f = fopen(relay, "a"); if (f) { fputs("126\n", f); fclose(f); }
    } else { fprintf(stderr, "board_shot_op: bad verb or argument count\n"); return 2; }
    if (rc) { fprintf(stderr, "board_shot_op: a tool failed (%d)\n", rc); return 4; }
    int fresh = 0;
    for (int i = 0; i < 500; i++) { if (mtime_ns(frame) != m0) { fresh = 1; break; } nap(20); }
    double dt = now_ms() - t0;
    nap(150);
    { char *d[] = { dump, (char *)win, (char *)out, NULL }; if (run(d)) { fprintf(stderr, "board_shot_op: dump failed\n"); return 4; } }
    if (!fresh) { printf("SHOT stale %s\n", out); return 3; }
    printf("SHOT ok %.0f ms %s\n", dt, out);
    return 0;
}
