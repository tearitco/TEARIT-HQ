/* review_video_op - turns a playtester's review pack into the video JB watches, and REFUSES a pack that would be text only (2026-12-29: JB rejected a car-lot video that had no game frames).
 * Usage: review_video_op <pack dir> <out.mp4> --face <face.png> [--voice NAME] [--tts PROG] [--check]
 * Pack: shot1.png, shot2.png ... (real captures of the game) and say.txt, one sentence per shot (at most 165 characters). s<i>.wav, if there, is that shot's voice; else it is made with the house voice runner.
 * Picture: the capture on top, the narrator's face and the caption below (never over the game). --check only judges the pack.
 * Refusals (exit 3, no video): no shot; a shot that is a picture of text (one colour, to 16 steps a channel, covers more than REVIEW_MAX_FLAT percent, default 90, or fewer than REVIEW_MIN_COLOURS colours, default 16);
 * a sentence missing or too long; no face; a silent voice file. Exit 0 made, 1 a step failed, 2 usage.
 * A flat-colour test cannot tell a drawn page of text on a busy background from a game: a person still looks. ffmpeg is run by fork/exec, never through a shell.
 * Build: gcc -std=gnu11 -O2 -Wall -o +x/review_video_op.+x review_video_op.c ; verify: harness review_video.pal */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#define MAXS 12
#define MAXC 165
#define WRAP 55
#define PB 4300
/* run argv; `out` (if any) receives up to cap bytes of stdout, the length in *got */
static int run(char *const av[], unsigned char *out, size_t cap, size_t *got) {
    int fd[2] = { -1, -1 }, st; if (out && pipe(fd)) return -1;
    pid_t p = fork(); if (p < 0) return -1;
    if (p == 0) { int n = open("/dev/null", O_RDWR); if (n >= 0) { dup2(n, 0); if (!out) dup2(n, 1); } if (out) { dup2(fd[1], 1); close(fd[0]); close(fd[1]); } execvp(av[0], av); _exit(127); }
    if (out) { close(fd[1]); size_t have = 0; ssize_t r; unsigned char sink[4096];
        while ((r = read(fd[0], have < cap ? out + have : sink, have < cap ? cap - have : sizeof sink)) > 0) if (have < cap) have += (size_t)r;
        close(fd[0]); if (got) *got = have; }
    if (waitpid(p, &st, 0) < 0) return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static int no(const char *why, const char *what) { fprintf(stderr, "REFUSED: %s%s%s\n", why, what ? ": " : "", what ? what : ""); return 3; }
static int limit(const char *name, int dflt) { const char *v = getenv(name); return v && *v ? atoi(v) : dflt; }
/* 0 a picture, 1 a picture of text, -1 unreadable */
static int flat(const char *png) {
    enum { W = 320, H = 180 }; static unsigned char px[W * H * 3]; static int c[4096]; size_t got = 0; memset(c, 0, sizeof c);
    char *a[] = { "ffmpeg", "-v", "error", "-i", (char *)png, "-vf", "scale=320:180:flags=neighbor", "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "rgb24", "-", NULL };
    if (run(a, px, sizeof px, &got) || got != sizeof px) return -1;
    int top = 0, n = 0;
    for (int i = 0; i < W * H; i++) { int k = (px[3 * i] >> 4) << 8 | (px[3 * i + 1] >> 4) << 4 | px[3 * i + 2] >> 4; if (!c[k]++) n++; if (c[k] > top) top = c[k]; }
    return top * 100 > W * H * limit("REVIEW_MAX_FLAT", 90) || n < limit("REVIEW_MIN_COLOURS", 16);
}
/* the sound's length in seconds, 0 when there is nothing in it (longer than 60 s counts as 60) */
static double heard(const char *wav) {
    static unsigned char pcm[16000 * 2 * 60]; size_t got = 0;
    char *a[] = { "ffmpeg", "-v", "error", "-i", (char *)wav, "-f", "s16le", "-ac", "1", "-ar", "16000", "-", NULL };
    if (run(a, pcm, sizeof pcm, &got)) return 0;
    for (size_t i = 0; i + 1 < got; i += 2) { int s = (short)(pcm[i] | pcm[i + 1] << 8); if (s > 500 || s < -500) return (double)got / 32000.0; }
    return 0;
}
static void wrap(const char *s, FILE *f) {
    size_t col = 0;
    while (*s) { size_t n = strcspn(s, " "); if (col && col + 1 + n > WRAP) { fputc('\n', f); col = 0; } else if (col) { fputc(' ', f); col++; }
        fwrite(s, 1, n, f); col += n; s += n; while (*s == ' ') s++; }
}
int main(int c, char **v) {
    const char *pack = NULL, *out = NULL, *face = NULL, *voice = "maxine-kid", *tts = NULL; int check = 0;
    for (int i = 1; i < c; i++) {
        if (!strcmp(v[i], "--face") && i + 1 < c) face = v[++i]; else if (!strcmp(v[i], "--voice") && i + 1 < c) voice = v[++i]; else if (!strcmp(v[i], "--tts") && i + 1 < c) tts = v[++i];
        else if (!strcmp(v[i], "--check")) check = 1; else if (!pack) pack = v[i]; else if (!out) out = v[i]; else pack = "";
    }
    if (!pack || !*pack || (!out && !check)) { fprintf(stderr, "usage: review_video_op <pack dir> <out.mp4> --face <png> [--voice NAME] [--tts PROG] [--check]\n"); return 2; }
    if (!face || access(face, R_OK)) return no("no narrator face", face);
    static char say[MAXS][600]; static char p[PB]; int n = 0, lines = 0;
    snprintf(p, sizeof p, "%s/say.txt", pack); FILE *f = fopen(p, "r"); if (!f) return no("no say.txt", p);
    while (lines < MAXS && fgets(say[lines], sizeof say[0], f)) { say[lines][strcspn(say[lines], "\r\n")] = 0; if (say[lines][0]) lines++; }
    fclose(f);
    for (; n < MAXS; n++) {
        snprintf(p, sizeof p, "%s/shot%d.png", pack, n + 1); if (access(p, R_OK)) break;
        int t = flat(p); if (t < 0) return no("unreadable picture", p); if (t) return no("this is a picture of text, not of the game", p);
        if (n >= lines) return no("no sentence in say.txt for", p);
        size_t chars = 0; for (const char *s = say[n]; *s; s++) chars += (*s & 0xC0) != 0x80;
        if (chars > MAXC) return no("sentence too long to read (165 characters)", say[n]);
    }
    if (!n) return no("no game picture (shot1.png)", pack);
    if (check) { printf("OK %d shot(s)\n", n); return 0; }
    char dir[] = "/tmp/review_video_XXXXXX"; if (!mkdtemp(dir)) return 1;
    static char shot[PB], wav[PB], cap[200], seg[200], filter[1200], list[200], mine[MAXS][200];
    char runner[PB]; if (!tts) { ssize_t l = readlink("/proc/self/exe", runner, sizeof runner - 100); if (l < 0) return 1; runner[l] = 0; char *q = strrchr(runner, '/');
        snprintf(q, sizeof runner - (size_t)(q - runner), "/../../../../@.apps/pet-trainer/ops/pet_tts_local.py"); tts = runner; }
    int rc = 0; snprintf(list, sizeof list, "%s/list", dir); FILE *lf = fopen(list, "w"); if (!lf) return 1;
    for (int i = 0; i < n && !rc; i++) {
        snprintf(shot, sizeof shot, "%s/shot%d.png", pack, i + 1); snprintf(wav, sizeof wav, "%s/s%d.wav", pack, i + 1);
        if (access(wav, R_OK)) { snprintf(mine[i], sizeof mine[0], "%s/s%d.wav", dir, i + 1); snprintf(wav, sizeof wav, "%s", mine[i]);
            char *a[] = { "nice", "-n", "15", (char *)tts, "--voice", (char *)voice, "--text", say[i], "--write-media", wav, NULL };
            if (run(a, NULL, 0, NULL)) { fprintf(stderr, "the voice could not be made\n"); rc = 1; break; } }
        double secs = heard(wav); if (secs <= 0) { rc = no("the voice is silent", wav); break; }
        char len[32]; snprintf(len, sizeof len, "%.2f", secs + 0.7);   /* every shot has a fixed length: a looped still with only -shortest never ended */
        snprintf(cap, sizeof cap, "%s/c%d.txt", dir, i + 1); FILE *cf = fopen(cap, "w"); if (!cf) { rc = 1; break; } wrap(say[i], cf); fclose(cf);
        snprintf(seg, sizeof seg, "%s/v%d.mp4", dir, i + 1);
        snprintf(filter, sizeof filter, "[0:v]scale=1280:520:force_original_aspect_ratio=decrease,pad=1280:720:(ow-iw)/2:(520-ih)/2:black[a];[1:v]scale=-2:150[f];[a][f]overlay=24:545[b];"
            "[b]drawtext=fontfile=/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf:textfile=%s:expansion=none:fontcolor=white:fontsize=32:line_spacing=12:x=200:y=560,format=yuv420p[v];[2:a]apad=pad_dur=0.7[s]", cap);
        char *a[] = { "nice", "-n", "10", "ffmpeg", "-v", "error", "-y", "-loop", "1", "-framerate", "10", "-i", shot, "-i", (char *)face, "-i", wav, "-filter_complex", filter, "-map", "[v]", "-map", "[s]",
            "-c:v", "libx264", "-preset", "veryfast", "-threads", "2", "-c:a", "aac", "-ar", "44100", "-ac", "1", "-t", len, seg, NULL };
        if (run(a, NULL, 0, NULL)) { rc = 1; break; }
        fprintf(lf, "file v%d.mp4\n", i + 1);
    }
    fclose(lf);
    if (!rc) { char *a[] = { "ffmpeg", "-v", "error", "-y", "-f", "concat", "-safe", "0", "-i", list, "-c", "copy", (char *)out, NULL }; rc = run(a, NULL, 0, NULL) ? 1 : 0; }
    for (int i = 1; i <= n; i++) { const char *const k[] = { "%s/s%d.wav", "%s/c%d.txt", "%s/v%d.mp4" }; for (int j = 0; j < 3; j++) { snprintf(p, sizeof p, k[j], dir, i); unlink(p); } }
    unlink(list); rmdir(dir);
    if (!rc) printf("MADE %s (%d shot(s))\n", out, n);
    return rc;
}
