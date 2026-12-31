/* hum_op - Cursword hums while the voice chat is quiet (JB 2026-12-31), so JB knows they and the chat are still there.
 *   hum_op <datadir> <musicdir> due           prints yes|no: is the chat quiet long enough to hum?
 *   hum_op <datadir> <musicdir> once [--dry]  hum now: a short tune from the house synth + one chat row (--dry = no sound)
 *   hum_op <datadir> <musicdir> loop          the standing hummer: waits min..max seconds, hums if due
 * Settings are rows of <datadir>/cursword/hum.pdl, re-read every time: HUM | on|min|max|quiet|mood|volume|notes | value
 * Files: cursword/hum/{p.txt,s.wav} are overwritten each hum (no growth). The chat row is skipped when the last row is already a hum. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#define PL 4096
static char g_data[PL], g_music[PL];
static int on = 1, mn = 60, mx = 120, quiet = 90, vol = 80, notes = 2; static char mood[32] = "calm";
static void settings(void) {
    char p[PL + 32], l[200], k[16], v[32]; snprintf(p, sizeof p, "%s/cursword/hum.pdl", g_data); FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) if (sscanf(l, "HUM | %15s | %31s", k, v) == 2) {
        if (!strcmp(k, "on")) on = atoi(v); else if (!strcmp(k, "min")) mn = atoi(v); else if (!strcmp(k, "max")) mx = atoi(v);
        else if (!strcmp(k, "quiet")) quiet = atoi(v); else if (!strcmp(k, "volume")) vol = atoi(v); else if (!strcmp(k, "notes")) notes = atoi(v) == 1 ? 1 : 2; else if (!strcmp(k, "mood")) snprintf(mood, sizeof mood, "%s", v); }
    fclose(f); if (mn < 10) mn = 10; if (mx < mn) mx = mn; if (vol < 0) vol = 0; if (vol > 100) vol = 100;
}
/* the last chat row: its time, and whether it is a hum */
static long last_row(int *hum) {
    char p[PL + 16], l[2400]; long at = 0; *hum = 0; snprintf(p, sizeof p, "%s/heard.txt", g_data); FILE *f = fopen(p, "r"); if (!f) return 0;
    while (fgets(l, sizeof l, f)) if (atol(l) > 0) { at = atol(l); *hum = strstr(l, "|said-cursword|~") != NULL; }
    fclose(f); return at;
}
/* quiet since the last real line; hums do not count as talk */
static int due(void) { int hum; long at = last_row(&hum); return on && (hum || time(NULL) - at >= quiet); }
static int run(const char *dir, char *const a[]) {
    pid_t p = fork(); if (p < 0) return -1;
    if (!p) { if (dir && chdir(dir)) _exit(126); int n = open("/dev/null", O_WRONLY); if (n >= 0) { dup2(n, 1); dup2(n, 2); } execvp(a[0], a); _exit(127); }
    int st = 0; waitpid(p, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
/* a hum is one or two soft flute notes, not the whole tune (JB 2026-12-31): keep the header, take the first flute pitches of the
 * generated phrase (so they stay in the mood's scale) and play just those. */
/* the same voice as Cursword's speech (voice_say airy level 4 + their EQ cut of the mids), so a hum is known to be theirs; the low cut is lower than for speech or the deep notes would go */
#define CURSWORD_FX "[0:a]apad=pad_dur=0.6,highpass=f=80,asplit[dry][w];[w]afftfilt=real='hypot(re,im)*cos((random(0)*2-1)*2*3.14)':imag='hypot(re,im)*sin((random(1)*2-1)*2*3.14)':win_size=128:overlap=0.8[wh];[dry][wh]amix=inputs=2:weights=0.8 0.35:normalize=0,chorus=0.7:0.85:45|62:0.35|0.3:0.25|0.35:1.6|1.2,aecho=0.8:0.7:60|130:0.32|0.2,equalizer=f=1100:t=o:w=2.5:g=-30,volume=2.4,alimiter=limit=0.8"
static void trim_to_hum(const char *tune) {
    static char out[8192]; char l[200]; size_t n = 0; int pit[2], k = 0, any = 0; FILE *f = fopen(tune, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) { int t, p;
        if (sscanf(l, "NOTE track=%d pitch=%d", &t, &p) == 2) { if (!any) any = p; if (t == 2 && k < notes) pit[k++] = p; continue; }
        if (!strncmp(l, "bars=", 5)) snprintf(l, sizeof l, "bars=1\n");
        if (n + strlen(l) < sizeof out - 200) n += (size_t)snprintf(out + n, sizeof out - n, "%s", l); }
    fclose(f); if (!k) pit[k++] = any ? any : 72;
    int deep = rand() % 5 ? 24 : 12;          /* most hums sit two octaves down: it sounds like a hum (JB 2026-12-31) */
    for (int i = 0; i < k; i++) n += (size_t)snprintf(out + n, sizeof out - n, "NOTE track=2 pitch=%d start=%d len=%d vel=90\n", pit[i] - deep, i * 480, i == k - 1 ? 960 : 420);
    if ((f = fopen(tune, "w"))) { fputs(out, f); fclose(f); }
}
static int once(int dry) {
    srand((unsigned)time(NULL) ^ (unsigned)getpid());
    char w[PL + 32], tune[PL + 48], wav[PL + 48], seq[PL + 32], syn[PL + 32], seed[32], ph[8], v[16], pv[32];
    snprintf(w, sizeof w, "%s/cursword", g_data); mkdir(w, 0700); snprintf(w, sizeof w, "%s/cursword/hum", g_data); mkdir(w, 0700);
    snprintf(tune, sizeof tune, "%s/p.txt", w); snprintf(wav, sizeof wav, "%s/s.wav", w);
    snprintf(seq, sizeof seq, "%s/ops/+x/music_seq.+x", g_music); snprintf(syn, sizeof syn, "%s/ops/+x/music_synth.+x", g_music);
    snprintf(seed, sizeof seed, "%ld", (long)time(NULL) ^ getpid()); snprintf(ph, sizeof ph, "%d", atoi(seed) & 3);
    snprintf(v, sizeof v, "1.00");   /* made at full level; the one volume control is the playback (made quiet twice = inaudible, 2026-12-31) */ snprintf(pv, sizeof pv, "--volume=%d", vol * 655);
    char *a[] = { seq, "--data", ".", "--mood", mood, "--seed", seed, "--phrase", ph, "-o", tune, NULL };
    char *b[] = { syn, "--data", ".", "--volume", v, "-o", wav, tune, NULL };
    if (run(g_music, a) || (trim_to_hum(tune), run(g_music, b))) { fprintf(stderr, "hum_op: the synth failed\n"); return 1; }
    char fx[PL + 48]; snprintf(fx, sizeof fx, "%s/fx.wav", w);
    char *e[] = { "ffmpeg", "-nostdin", "-loglevel", "error", "-y", "-i", wav, "-filter_complex", CURSWORD_FX, "-fs", "3000000", fx, NULL };
    if (!run(NULL, e)) rename(fx, wav); else fprintf(stderr, "hum_op: the voice effect failed, humming without it\n");
    int hum; last_row(&hum);
    if (!hum) {
        char lk[PL + 16], hp[PL + 16]; snprintf(lk, sizeof lk, "%s/heard.lock", g_data); snprintf(hp, sizeof hp, "%s/heard.txt", g_data);
        int fd = open(lk, O_WRONLY | O_CREAT, 0600); if (fd >= 0) flock(fd, LOCK_EX);
        FILE *f = fopen(hp, "a"); if (f) { fprintf(f, "%ld|said-cursword|~ hmm, hm hmm ~\n", (long)time(NULL)); fclose(f); }
        if (fd >= 0) close(fd);
    }
    if (!dry) { char *c[] = { "timeout", "15", "paplay", pv, wav, NULL }; run(NULL, c); }
    puts("hummed"); return 0;
}
int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: hum_op <datadir> <musicdir> due|once [--dry]|loop\n"); return 2; }
    mkdir(argv[1], 0700); if (!realpath(argv[1], g_data)) { perror("hum_op: datadir"); return 1; } if (!realpath(argv[2], g_music)) { perror("hum_op: musicdir"); return 1; }
    settings();
    if (!strcmp(argv[3], "due")) { puts(due() ? "yes" : "no"); return 0; }
    if (!strcmp(argv[3], "once")) return once(argc > 4 && !strcmp(argv[4], "--dry"));
    if (strcmp(argv[3], "loop")) return 2;
    char lk[PL + 32]; snprintf(lk, sizeof lk, "%s/cursword", g_data); mkdir(lk, 0700); snprintf(lk, sizeof lk, "%s/cursword/hum.lock", g_data);
    int one = open(lk, O_WRONLY | O_CREAT | O_CLOEXEC, 0600); if (one < 0 || flock(one, LOCK_EX | LOCK_NB)) return 0;
    for (;;) { settings(); sleep((unsigned)(mn + rand() % (mx - mn + 1))); settings(); if (due()) once(0); }
}
