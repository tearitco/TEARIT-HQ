/* sync_clip_op - a SYNC CLIP: the picture changes at the exact moment the voice names the action (2026-12-22, D272; film rule 1: "the change happens when it is narrated").
 *   sync_clip_op <before.png> <after.png> <change_ms> <total_ms> <out.mp4> [--fps N] [--crop W:H:X:Y] [--dry]
 * Frames before change_ms show the BEFORE picture, frames from change_ms to total_ms the AFTER picture (scaled to the BEFORE size when they differ). H.264 yuv420p, constant N fps (default 20), no audio, even width and height.
 * --crop applies to both pictures first. --dry prints one `RUN ...` line (the ffmpeg command) and runs nothing. Prints `CLIP <out> frames=<total_ms*N/1000> change_frame=<change_ms*N/1000>` (nearest).
 * Exit 0 ok, 2 usage / bad number / missing input, 6 ffmpeg failed. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/sync_clip_op.+x ops/sync_clip_op.c */
#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
static int bad(const char *w) { fprintf(stderr, "ERR %s\n", w); return 2; }
static int pos(const char *s, long *v) { char *e; if (!*s) return 0; for (const char *p = s; *p; p++) if (!isdigit((unsigned char)*p)) return 0; *v = strtol(s, &e, 10); return *v > 0; }
int main(int argc, char **argv) {
    if (argc < 6) return bad("usage");
    long change, total, fps = 20; int dry = 0; const char *crop = NULL;
    if (!pos(argv[3], &change) || !pos(argv[4], &total) || change >= total) return bad("bad time");
    for (int i = 6; i < argc; i++) {
        if (!strcmp(argv[i], "--dry")) dry = 1;
        else if (!strcmp(argv[i], "--fps") && i + 1 < argc) { if (!pos(argv[++i], &fps) || fps > 60) return bad("bad fps"); }
        else if (!strcmp(argv[i], "--crop") && i + 1 < argc) { crop = argv[++i]; int n = 0; long a[4]; char *c = strdup(crop), *t = strtok(c, ":"); while (t && n < 4) { char *e; a[n] = strtol(t, &e, 10); if (!*t || *e || a[n] < 0) { n = 9; break; } n++; t = strtok(NULL, ":"); } int okc = n == 4 && !t && a[0] > 0 && a[1] > 0; free(c); if (!okc) return bad("bad crop"); }
        else return bad("usage");
    }
    if (access(argv[1], R_OK) || access(argv[2], R_OK)) return bad("missing input");
    char cs[96] = ""; if (crop) snprintf(cs, sizeof cs, "crop=%s", crop); else snprintf(cs, sizeof cs, "null");
    char filt[512]; snprintf(filt, sizeof filt, "[0:v]%s[a0];[1:v]%s[b0];[b0][a0]scale2ref[b][a];[a][b]concat=n=2:v=1:a=0,crop=trunc(iw/2)*2:trunc(ih/2)*2,format=yuv420p[v]", cs, cs);
    char fr[16], t1[24], t2[24]; snprintf(fr, sizeof fr, "%ld", fps); snprintf(t1, sizeof t1, "%.3f", change / 1000.0); snprintf(t2, sizeof t2, "%.3f", (total - change) / 1000.0);
    char *av[] = {"nice", "-n", "15", "ffmpeg", "-v", "error", "-y", "-nostdin", "-threads", "2", "-loop", "1", "-framerate", fr, "-t", t1, "-i", argv[1], "-loop", "1", "-framerate", fr, "-t", t2, "-i", argv[2],
                  "-filter_complex", filt, "-map", "[v]", "-r", fr, "-c:v", "libx264", "-preset", "veryfast", "-crf", "12", "-pix_fmt", "yuv420p", argv[5], NULL};
    if (dry) { fputs("RUN", stdout); for (int i = 0; av[i]; i++) printf(" %s", av[i]); putchar('\n'); return 0; }
    pid_t p = fork(); if (p < 0) return 6; if (!p) { execvp(av[0], av); _exit(127); }
    int st = 0; waitpid(p, &st, 0); if (!(WIFEXITED(st) && WEXITSTATUS(st) == 0)) { fprintf(stderr, "ERR ffmpeg\n"); return 6; }
    printf("CLIP %s frames=%ld change_frame=%ld\n", argv[5], (total * fps + 500) / 1000, (change * fps + 500) / 1000); return 0;
}
