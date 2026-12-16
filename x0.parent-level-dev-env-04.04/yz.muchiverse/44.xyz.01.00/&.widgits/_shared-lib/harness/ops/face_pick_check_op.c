/* face_pick_check_op - checks one narrator-face pick and cuts that face (presentations doc 3c and 13b; owner 2026-12-01: every deck
 * draws a random face from the Monster or Evil RPG Maker sheet). Used by harness case face_pick (cases/face_pick.pdl).
 *
 * Usage: face_pick_check_op "<pick line>" <faces dir> <out.png> [ledger.txt]
 *   pick line: exactly  face sheet=<Monster|Evil> col=<0-3> row=<0-1>   (the line film-make.sh --pick-face prints)
 *   faces dir: #.NNEST_ASSETS/rmmv-www-img/faces (each sheet is 576x288: 4 columns x 2 rows of 144 px)
 * Checks (each one can fail):
 *   - the line is EXACTLY the pick form (no extra text, no missing field); sheet is Monster or Evil; col 0..3; row 0..1
 *   - the source sheet is 576x288 (the 4x2 grid the cut assumes)
 *   - the cut (ffmpeg crop=144:144:144*col:144*row, one frame, no shell) succeeds and the written PNG is 144x144 by its IHDR
 * Exit 0 = PASS, 1 = FAIL (the reason is printed), 2 = usage. If a ledger path is given, a passing pick line is appended to it
 * (the case reads the ledger to prove that both sheets and several cells were really drawn: a vacuity guard).
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o <bin> face_pick_check_op.c   (compiled into the scratch dir by the case)
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/types.h>

static unsigned be32(const unsigned char *p) { return ((unsigned)p[0] << 24) | ((unsigned)p[1] << 16) | ((unsigned)p[2] << 8) | p[3]; }

/* reads width and height from a PNG IHDR; 0 on success */
static int png_size(const char *path, unsigned *w, unsigned *h) {
    unsigned char hd[24];
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    size_t n = fread(hd, 1, sizeof hd, f);
    fclose(f);
    if (n < sizeof hd || memcmp(hd, "\x89PNG\r\n\x1a\n", 8) != 0 || memcmp(hd + 12, "IHDR", 4) != 0) return -1;
    *w = be32(hd + 16);
    *h = be32(hd + 20);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 4 || argc > 5) {
        fprintf(stderr, "usage: face_pick_check_op \"<pick line>\" <faces dir> <out.png> [ledger.txt]\n");
        return 2;
    }
    const char *line = argv[1], *faces = argv[2], *out = argv[3];
    char sheet[16] = "", want[128], src[1024], ffcrop[64];
    int col = -1, row = -1;

    /* the pick line must be exactly the pick form: parse, rebuild, compare */
    if (sscanf(line, "face sheet=%15[A-Za-z] col=%d row=%d", sheet, &col, &row) != 3) {
        printf("FAIL: pick line is not 'face sheet=<S> col=<C> row=<R>': [%s]\n", line);
        return 1;
    }
    snprintf(want, sizeof want, "face sheet=%s col=%d row=%d", sheet, col, row);
    if (strcmp(want, line) != 0) {
        printf("FAIL: pick line has extra text: [%s]\n", line);
        return 1;
    }
    if (strcmp(sheet, "Monster") != 0 && strcmp(sheet, "Evil") != 0) {
        printf("FAIL: sheet %s is not Monster or Evil\n", sheet);
        return 1;
    }
    if (col < 0 || col > 3) { printf("FAIL: col %d is outside 0..3\n", col); return 1; }
    if (row < 0 || row > 1) { printf("FAIL: row %d is outside 0..1\n", row); return 1; }

    snprintf(src, sizeof src, "%s/%s.png", faces, sheet);
    unsigned w = 0, h = 0;
    if (png_size(src, &w, &h) != 0) { printf("FAIL: cannot read PNG header of %s\n", src); return 1; }
    if (w != 576 || h != 288) { printf("FAIL: %s is %ux%u, the cut assumes 576x288\n", src, w, h); return 1; }

    /* the cut: fork/exec ffmpeg, no shell */
    snprintf(ffcrop, sizeof ffcrop, "crop=144:144:%d:%d", 144 * col, 144 * row);
    pid_t pid = fork();
    if (pid < 0) { printf("FAIL: fork\n"); return 1; }
    if (pid == 0) {
        execlp("ffmpeg", "ffmpeg", "-v", "error", "-y", "-i", src, "-vf", ffcrop, "-frames:v", "1", out, (char *)NULL);
        _exit(127);
    }
    int st = 0;
    if (waitpid(pid, &st, 0) < 0 || !WIFEXITED(st) || WEXITSTATUS(st) != 0) { printf("FAIL: ffmpeg cut exited non-zero\n"); return 1; }

    if (png_size(out, &w, &h) != 0) { printf("FAIL: the cut %s is not a PNG\n", out); return 1; }
    if (w != 144 || h != 144) { printf("FAIL: the cut %s is %ux%u, not 144x144\n", out, w, h); return 1; }

    printf("PASS: %s\n", want);
    if (argc == 5) {
        FILE *lg = fopen(argv[4], "a");
        if (!lg) { printf("FAIL: cannot append to ledger %s\n", argv[4]); return 1; }
        fprintf(lg, "%s\n", want);
        fclose(lg);
    }
    return 0;
}
