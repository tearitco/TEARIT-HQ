/* clip_motion_op - MOTION NUMBERS and the MP4 of a scrubbed clip (2026-12-22, D267).
 * Usage: clip_motion_op <dir> <name> [--crop W:H:X:Y] [--mp4 <out.mp4>] [--min N]
 *   Reads <dir>/<name>_0000.png ... (from clip_shots_op), scales the (cropped) frames to 170x80 grey through ffmpeg, and prints
 *   `MOTION k=<k> diff=<mean abs difference 0..255 x100>` for every consecutive pair, then
 *   `CLIP frames=N moving=M peak=P total=T verdict=MOVES|STATIC` (moving = pairs with diff >= 1.00; MOVES when total >= --min, default 300 = 3.00).
 *   --mp4 also writes the clip at <name>.fps (default 20) for the film assembler (tutorial_film_op assemble, <od>/anim/NNNN.mp4).
 * Exit 0 MOVES, 1 STATIC, 2 usage or no frames, 6 ffmpeg failed. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/clip_motion_op.+x ops/clip_motion_op.c */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#define W 170
#define H 80
static int run(char *const av[]) { pid_t p = fork(); if (p < 0) return 1; if (!p) { execvp(av[0], av); _exit(127); } int st = 0; waitpid(p, &st, 0); return !(WIFEXITED(st) && WEXITSTATUS(st) == 0); }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "ERR usage\n"); return 2; }
    const char *dir = argv[1], *name = argv[2], *crop = NULL, *mp4 = NULL; long minv = 300;
    for (int i = 3; i < argc; i++) {
        if (!strcmp(argv[i], "--crop") && i + 1 < argc) crop = argv[++i];
        else if (!strcmp(argv[i], "--mp4") && i + 1 < argc) mp4 = argv[++i];
        else if (!strcmp(argv[i], "--min") && i + 1 < argc) minv = atol(argv[++i]);
        else { fprintf(stderr, "ERR usage\n"); return 2; }
    }
    char first[4096], pat[4096]; snprintf(first, sizeof first, "%s/%s_0000.png", dir, name); snprintf(pat, sizeof pat, "%s/%s_%%04d.png", dir, name);
    if (access(first, R_OK)) { fprintf(stderr, "ERR no frames\n"); return 2; }
    char vf[256]; if (crop) snprintf(vf, sizeof vf, "crop=%s,scale=%d:%d,format=gray", crop, W, H); else snprintf(vf, sizeof vf, "scale=%d:%d,format=gray", W, H);
    char cmd[8192]; snprintf(cmd, sizeof cmd, "nice -n 15 ffmpeg -v error -nostdin -threads 1 -i '%s' -vf '%s' -f rawvideo - 2>/dev/null", pat, vf);
    FILE *p = popen(cmd, "r"); if (!p) return 6;
    static unsigned char a[W * H], b[W * H]; int n = 0; long moving = 0, peak = 0, total = 0;
    while (fread(b, 1, sizeof b, p) == sizeof b) {
        if (n > 0) { long s = 0; for (int i = 0; i < W * H; i++) s += abs((int)a[i] - (int)b[i]); long d = s * 100 / (W * H); printf("MOTION k=%d diff=%ld\n", n - 1, d); if (d >= 100) moving++; if (d > peak) peak = d; total += d; }
        memcpy(a, b, sizeof a); n++;
    }
    if (pclose(p) != 0 || n < 1) { fprintf(stderr, "ERR ffmpeg\n"); return 6; }
    int ok = total >= minv;
    printf("CLIP frames=%d moving=%ld peak=%ld total=%ld verdict=%s\n", n, moving, peak, total, ok ? "MOVES" : "STATIC");
    if (mp4) {
        char fp[4096], fps[16] = "20"; snprintf(fp, sizeof fp, "%s/%s.fps", dir, name); FILE *f = fopen(fp, "r"); if (f) { if (!fgets(fps, sizeof fps, f)) strcpy(fps, "20"); fclose(f); fps[strcspn(fps, "\n")] = 0; }
        char cr[300]; if (crop) snprintf(cr, sizeof cr, "crop=%s,scale=1280:-2,format=yuv420p", crop); else snprintf(cr, sizeof cr, "scale=1280:-2,format=yuv420p");
        char *av[] = {"nice", "-n", "15", "ffmpeg", "-v", "error", "-y", "-nostdin", "-threads", "2", "-framerate", fps, "-i", pat, "-vf", cr, "-c:v", "libx264", "-preset", "veryfast", (char *)mp4, NULL};
        if (run(av)) { fprintf(stderr, "ERR mp4\n"); return 6; }
        printf("MP4 %s\n", mp4);
    }
    return ok ? 0 : 1;
}
