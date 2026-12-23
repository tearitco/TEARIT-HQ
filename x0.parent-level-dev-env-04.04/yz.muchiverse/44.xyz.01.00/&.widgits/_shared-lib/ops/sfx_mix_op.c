/* sfx_mix_op - mixes timed sound effects under a narration step (2026-12-22, D268; the owner: "we will want the sfx in the videos").
 *   sfx_mix_op <voice.wav> <sfx.pdl> <out.wav> [--dry]
 * sfx.pdl rows (separator |, a line whose first character is # is a comment): SFX | <wav path> | <offset_ms 0..60000> | <gain 0.0..3.0>
 * D268: a limiter (alimiter, 0.9, level=0 so it never re-levels the voice) follows the mix so LOUD effects (gain up to 3.0) cannot clip the voice. The output is the voice with every effect added at its offset; its LENGTH is the voice's (an effect that runs past the end is cut), the voice level is NOT changed (amix normalize=0).
 * --dry prints the ffmpeg command it would run (`RUN ...`) and writes nothing. An empty sfx.pdl (no SFX rows) copies the voice unchanged. Exit 0 ok, 2 usage or a bad row or a missing file, 6 ffmpeg failed.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/sfx_mix_op.+x ops/sfx_mix_op.c */
#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#define MAXS 24
typedef struct { char path[1024]; long off; double gain; } Sfx;
static char *trim(char *s) { while (*s && isspace((unsigned char)*s)) s++; char *e = s + strlen(s); while (e > s && isspace((unsigned char)e[-1])) *--e = 0; return s; }
int main(int argc, char **argv) {
    int dry = 0;
    if (argc == 5 && !strcmp(argv[4], "--dry")) dry = 1; else if (argc != 4) { fprintf(stderr, "ERR usage\n"); return 2; }
    if (access(argv[1], R_OK)) { fprintf(stderr, "ERR no voice file\n"); return 2; }
    FILE *f = fopen(argv[2], "r"); if (!f) { fprintf(stderr, "ERR no sfx file\n"); return 2; }
    static Sfx s[MAXS]; int n = 0; char line[2048];
    while (fgets(line, sizeof line, f)) {
        char *t = trim(line); if (!*t || *t == '#') continue;
        char *p[8]; int k = 0; char *c = t;
        for (;;) { char *bar = strchr(c, '|'); if (bar) *bar = 0; if (k < 8) p[k] = trim(c); k++; if (!bar) break; c = bar + 1; }
        char *e1, *e2;
        if (k != 4 || strcmp(p[0], "SFX") || n >= MAXS || strlen(p[1]) >= sizeof s[0].path) { fprintf(stderr, "ERR bad row\n"); fclose(f); return 2; }
        long off = strtol(p[2], &e1, 10); double g = strtod(p[3], &e2);
        if (*p[2] == 0 || *e1 || off < 0 || off > 60000 || *p[3] == 0 || *e2 || g < 0 || g > 3.0) { fprintf(stderr, "ERR bad number\n"); fclose(f); return 2; }
        if (access(p[1], R_OK)) { fprintf(stderr, "ERR missing sfx file\n"); fclose(f); return 2; }
        strcpy(s[n].path, p[1]); s[n].off = off; s[n].gain = g; n++;
    }
    fclose(f);
    char *av[16 + 2 * MAXS + 4]; int a = 0; char filt[8192] = ""; size_t fl = 0;
    av[a++] = "nice"; av[a++] = "-n"; av[a++] = "15"; av[a++] = "ffmpeg"; av[a++] = "-v"; av[a++] = "error"; av[a++] = "-y"; av[a++] = "-nostdin"; av[a++] = "-threads"; av[a++] = "1";
    av[a++] = "-i"; av[a++] = argv[1];
    if (n == 0) { av[a++] = "-c:a"; av[a++] = "pcm_s16le"; av[a++] = argv[3]; }
    else {
        for (int i = 0; i < n; i++) { av[a++] = "-i"; av[a++] = s[i].path; }
        fl += (size_t)snprintf(filt + fl, sizeof filt - fl, "[0:a]anull[v];");
        for (int i = 0; i < n; i++) fl += (size_t)snprintf(filt + fl, sizeof filt - fl, "[%d:a]aresample=44100,volume=%.3f,adelay=%ld|%ld[s%d];", i + 1, s[i].gain, s[i].off, s[i].off, i);
        fl += (size_t)snprintf(filt + fl, sizeof filt - fl, "[v]");
        for (int i = 0; i < n; i++) fl += (size_t)snprintf(filt + fl, sizeof filt - fl, "[s%d]", i);
        fl += (size_t)snprintf(filt + fl, sizeof filt - fl, "amix=inputs=%d:duration=first:normalize=0:dropout_transition=0,alimiter=limit=0.9:level=0[o]", n + 1);
        av[a++] = "-filter_complex"; av[a++] = filt; av[a++] = "-map"; av[a++] = "[o]"; av[a++] = "-c:a"; av[a++] = "pcm_s16le"; av[a++] = argv[3];
    }
    av[a] = NULL;
    if (dry) { fputs("RUN", stdout); for (int i = 0; av[i]; i++) printf(" %s", av[i]); putchar('\n'); return 0; }
    pid_t pid = fork(); if (pid < 0) return 6; if (!pid) { execvp(av[0], av); _exit(127); }
    int st = 0; waitpid(pid, &st, 0);
    if (!(WIFEXITED(st) && WEXITSTATUS(st) == 0)) { fprintf(stderr, "ERR ffmpeg\n"); return 6; }
    printf("MIXED sfx=%d out=%s\n", n, argv[3]); return 0;
}
