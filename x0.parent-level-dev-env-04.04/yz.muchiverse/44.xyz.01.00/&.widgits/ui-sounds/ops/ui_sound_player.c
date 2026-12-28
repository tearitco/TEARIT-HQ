/* ui_sound_player - U2 of BOOK 19.audio/UI-SOUNDS-AND-STARTUP-DESIGN.md: reads UI cue lines from a marker file and plays the rendered sounds. One process per desktop.
 *   ui_sound_player --pdl <ui_sounds.pdl> --sounds <dir> --settings <hq_ui.pdl> --cues <file> [--dry-run <log>] [--drain] [--now <ms>] [--boot-stamp <file> [--boot-id <text>]] [--max-bytes <n>]
 *   --pdl       the CUE / THEME rows (event -> sound id, min_gap_ms, category; first THEME is the default theme)
 *   --sounds    the directory ui_sound_render wrote: <sounds>/<theme>/<id>.wav
 *   --settings  hq_ui.pdl, re-read for every batch of cues: sound_enabled (1) sound_volume (40) sound_ui (1) sound_startup (1) sound_theme (first THEME); missing key = the default in brackets
 *   --cues      append-only marker file; a line is `<monotonic_ms> <pid> <cue name>` (CLOCK_MONOTONIC, system wide). Live mode seeks to the END first (old cues are never replayed).
 *   --dry-run   write what WOULD happen to <log> instead of opening the sound server; decisions are identical to live
 *   --drain     process the whole file from the start once and exit (tests); without it: loop, checking the file size every 30 ms, forever
 *   --now       with --drain: the clock for the stale check (default = the last cue's own time, i.e. nothing is stale)
 *   --boot-stamp <file>   play the `startup` cue ONCE per login session: the session id is `<boot_id>:<XDG_SESSION_ID>` (--boot-id <text> overrides it, for tests); if the stamp file does not hold it, write it and handle a `startup` cue now (same decisions as any cue: muted, startup_off, theme, volume). A restart or `reset` inside the same session is silent.
 *   --max-bytes live mode: when the file is larger than this and fully consumed, truncate it to 0 (default 65536)
 * Decision per cue, in this order (the log line says which): unknown name -> `skip unknown`; sound_enabled=0 -> `skip muted`; category ui with sound_ui=0 -> `skip ui_off`; category startup with sound_startup=0 -> `skip startup_off`;
 *   older than 150 ms (startup exempt) -> `drop stale`; closer than the cue's min_gap_ms to the last PLAYED cue of that name, from ANY pid -> `coalesce`; volume 0 -> `skip volume0`; else `played <name> theme=<t> vol=<n> latency_ms=<now - cue time>`.
 *   A theme with no such wav falls back to the first theme (`fallback theme=<x>-><y>`); no wav at all -> `skip nofile`. A malformed line -> `skip bad_line`.
 * A cue with the SAME name as the sound still playing (judged from the cue times and the wav length, so it is the same in --dry-run) CUTS IT OFF: the log says `preempt <name>` before `played`. This is what makes a second theme click replace the first demo instead of playing after it.
 * Live playback: one pa_simple stream (libpulse-simple, 50 ms buffer, default prebuf, every sound padded with silence to 100 ms so it always starts), 44.1 kHz mono s16, sounds loaded on first use and scaled by volume/100, fed in 20 ms chunks paced by the clock (never more than 100 ms ahead; pa_simple_write itself does not pace) while the cue file is polled every ~8 ms; a different sound waits for the one playing (up to 4 queued, entries older than 250 ms are dropped), the same name preempts it (the old sound just stops being fed). No sound server: say so once on stderr and exit 0 (the desktop is unaffected).
 * Exit: 0 normal (drain finished, or no sound server), 2 usage / unreadable --pdl / --settings is allowed to be missing. Build: sh ops/build_ui_sound_player.sh */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <ctype.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <pulse/simple.h>
#include <pulse/error.h>
#include "audio_dsp.c"
#define MAXC 64
#define MAXT 16
typedef struct { char name[48], sound[48], cat[24]; long gap, last; } CueDef;
static CueDef CU[MAXC];
static int ncue = 0;
static char TH[MAXT][48];
static int nth = 0;
static FILE *g_log = NULL;
static int g_dry = 0;
static pa_simple *g_pa = NULL;
static char g_cur_name[48] = "";      /* the sound the cue times say is still playing, and until when (ms on the cue clock) */
static long g_cur_until = -1;
static long now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
static void logf_(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
#include <stdarg.h>
static void logf_(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    FILE *o = g_log ? g_log : stdout;
    vfprintf(o, fmt, ap);
    fputc('\n', o);
    fflush(o);
    va_end(ap);
}
static void cp(char *d, size_t n, const char *s) {
    size_t l = strlen(s);
    if (l >= n) {
        l = n - 1;
    }
    memcpy(d, s, l);
    d[l] = 0;
}
static int split_bar(char *line, char **f, int max) {
    int n = 0;
    char *p = line;
    while (n < max) {
        f[n++] = p;
        char *b = strchr(p, '|');
        if (!b) {
            break;
        }
        *b = 0;
        p = b + 1;
    }
    for (int i = 0; i < n; i++) {
        while (*f[i] == ' ') {
            f[i]++;
        }
        char *e = f[i] + strlen(f[i]);
        while (e > f[i] && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) {
            *--e = 0;
        }
    }
    return n;
}
static int load_pdl(const char *path) {
    FILE *fp = fopen(path, "r");
    char ln[1024];
    if (!fp) {
        return 0;
    }
    while (fgets(ln, sizeof ln, fp)) {
        char *f[8];
        char *s = ln;
        while (*s == ' ') {
            s++;
        }
        if (!strncmp(s, "THEME", 5) && nth < MAXT) {
            if (split_bar(s, f, 8) >= 2) {
                cp(TH[nth++], sizeof TH[0], f[1]);
            }
        } else if (!strncmp(s, "CUE", 3) && ncue < MAXC) {
            if (split_bar(s, f, 8) >= 5) {
                CueDef *c = &CU[ncue++];
                cp(c->name, sizeof c->name, f[1]);
                cp(c->sound, sizeof c->sound, f[2]);
                c->gap = atol(f[3]);
                cp(c->cat, sizeof c->cat, f[4]);
                c->last = -1000000000L;
            }
        }
    }
    fclose(fp);
    return nth > 0 && ncue > 0;
}
typedef struct { int enabled, volume, ui, startup; char theme[48]; } Set;
static void load_settings(const char *path, Set *s) {
    s->enabled = 1;
    s->volume = 40;
    s->ui = 1;
    s->startup = 1;
    cp(s->theme, sizeof s->theme, TH[0]);
    FILE *fp = fopen(path, "r");
    char ln[512];
    if (!fp) {
        return;
    }
    while (fgets(ln, sizeof ln, fp)) {
        char *eq = strchr(ln, '=');
        if (!eq || ln[0] == '#') {
            continue;
        }
        *eq = 0;
        char *v = eq + 1;
        v[strcspn(v, "\r\n")] = 0;
        char *e;
        long n = strtol(v, &e, 10);
        int isnum = *v && !*e;
        if (!strcmp(ln, "sound_enabled") && isnum) {
            s->enabled = n != 0;
        } else if (!strcmp(ln, "sound_volume") && isnum) {
            s->volume = n < 0 ? 0 : n > 100 ? 100 : (int)n;
        } else if (!strcmp(ln, "sound_ui") && isnum) {
            s->ui = n != 0;
        } else if (!strcmp(ln, "sound_startup") && isnum) {
            s->startup = n != 0;
        } else if (!strcmp(ln, "sound_theme") && *v) {
            cp(s->theme, sizeof s->theme, v);
        }
    }
    fclose(fp);
}
static int wav_path(const char *dir, const char *theme, const char *id, char *out, size_t n) {
    if (strlen(dir) + strlen(theme) + strlen(id) + 8 > n) {
        return 0;
    }
    cp(out, n, dir);
    strcat(out, "/");
    strcat(out, theme);
    strcat(out, "/");
    strcat(out, id);
    strcat(out, ".wav");
    return access(out, R_OK) == 0;
}
/* ---- live playback: a current sound fed in 20 ms chunks, a short queue behind it ---- */
#define CHUNK 882
#define PAD_SAMPLES 4410      /* >= tlength / 2 bytes per sample, plus margin: see pa_buffer_attr in main */
typedef struct { short *pcm; long n, pos; char name[48]; long born; } Snd;
static Snd g_cur = { NULL, 0, 0, "", 0 };
static long g_cur_t0 = 0;          /* when the current sound started feeding (ms) */
#define LEAD_SAMPLES 4410          /* never feed more than 100 ms of audio ahead of the clock */
static void start_cur(const Snd *n) {
    g_cur = *n;
    g_cur_t0 = now_ms();
}
static Snd g_q[4];
static int g_nq = 0;
static int g_drain_sync = 0;      /* --drain without --dry-run: play each sound to the end at once (no loop to feed it from) */
static int load_snd(Snd *o, const char *path, int vol, const char *name) {
    short *pcm = NULL;
    long n = 0;
    int sr = 0;
    if (adsp_read_wav(path, &pcm, &n, &sr) != 0 && !pcm) {
        return 0;
    }
    for (long i = 0; i < n; i++) {
        pcm[i] = (short)(pcm[i] * vol / 100);
    }
    if (n < PAD_SAMPLES) {
        short *pad = calloc((size_t)PAD_SAMPLES, sizeof *pad);
        if (pad) {
            memcpy(pad, pcm, (size_t)n * sizeof *pcm);
            free(pcm);
            pcm = pad;
            n = PAD_SAMPLES;
        }
    }
    o->pcm = pcm;
    o->n = n;
    o->pos = 0;
    cp(o->name, sizeof o->name, name);
    o->born = now_ms();
    return 1;
}
static void snd_free(Snd *o) {
    free(o->pcm);
    o->pcm = NULL;
    o->n = o->pos = 0;
}
static void play_request(const char *path, int vol, const char *name, int preempt) {
    Snd nw;
    if (!load_snd(&nw, path, vol, name)) {
        return;
    }
    if (g_drain_sync) {
        int err = 0;
        pa_simple_write(g_pa, nw.pcm, (size_t)nw.n * 2, &err);
        pa_simple_drain(g_pa, &err);
        snd_free(&nw);
        return;
    }
    if (preempt && g_cur.pcm) {
        /* just stop feeding the old sound: the server buffer holds only ~50 ms of it. pa_simple_flush was tried and MEASURED to leave the stream silent in 2 of 3 runs on this sink. */
        snd_free(&g_cur);
        start_cur(&nw);
        return;
    }
    if (!g_cur.pcm) {
        start_cur(&nw);
        return;
    }
    if (g_nq < 4) {
        g_q[g_nq++] = nw;
    } else {
        snd_free(&nw);
    }
}
/* write one chunk of the current sound; start the next queued one when it ends. Returns 1 while something is playing. */
static int play_step(void) {
    while (!g_cur.pcm && g_nq > 0) {
        start_cur(&g_q[0]);
        for (int i = 1; i < g_nq; i++) {
            g_q[i - 1] = g_q[i];
        }
        g_nq--;
        if (now_ms() - g_cur.born > 250) {
            snd_free(&g_cur);      /* waited too long: a late blip is worse than none */
        }
    }
    if (!g_cur.pcm) {
        return 0;
    }
    /* pa_simple_write does NOT pace us on this server (measured: a 1.08 s sound was accepted in about 1 ms), so pace by the clock: feed only what the elapsed time plus LEAD_SAMPLES allows. That bounds what is queued in the server, so a same-name cue can replace the sound within ~100 ms. */
    long allowed = (now_ms() - g_cur_t0) * 44100L / 1000L + LEAD_SAMPLES;
    if (g_cur.pos >= allowed) {
        return 1;
    }
    long left = g_cur.n - g_cur.pos;
    long take = left < CHUNK ? left : CHUNK;
    int err = 0;
    pa_simple_write(g_pa, g_cur.pcm + g_cur.pos, (size_t)take * 2, &err);
    g_cur.pos += take;
    if (g_cur.pos >= g_cur.n) {
        snd_free(&g_cur);
    }
    return 1;
}
static void handle(const char *line, const Set *s, const char *sounds, long now) {
    long ts = 0;
    long pid = 0;
    char name[64] = "";
    if (sscanf(line, "%ld %ld %63s", &ts, &pid, name) != 3) {
        logf_("skip bad_line");
        return;
    }
    CueDef *c = NULL;
    for (int i = 0; i < ncue; i++) {
        if (!strcmp(CU[i].name, name)) {
            c = &CU[i];
        }
    }
    if (!c) {
        logf_("skip unknown %s", name);
        return;
    }
    int is_startup = !strcmp(c->cat, "startup");
    if (!s->enabled) {
        logf_("skip muted %s", name);
    } else if (!is_startup && !s->ui) {
        logf_("skip ui_off %s", name);
    } else if (is_startup && !s->startup) {
        logf_("skip startup_off %s", name);
    } else if (!is_startup && now - ts > 150) {
        logf_("drop stale %s age_ms=%ld", name, now - ts);
    } else if (ts - c->last < c->gap) {
        logf_("coalesce %s gap_ms=%ld<%ld", name, ts - c->last, c->gap);
    } else if (s->volume == 0) {
        logf_("skip volume0 %s", name);
    } else {
        char path[1200];
        const char *theme = s->theme;
        if (!wav_path(sounds, theme, c->sound, path, sizeof path)) {
            if (!wav_path(sounds, TH[0], c->sound, path, sizeof path)) {
                logf_("skip nofile %s", name);
                return;
            }
            logf_("fallback theme=%s->%s", theme, TH[0]);
            theme = TH[0];
        }
        c->last = ts;
        struct stat wst;
        long dur_ms = (stat(path, &wst) == 0 && wst.st_size > 44) ? (long)((wst.st_size - 44) * 1000 / 88200) : 0;
        int preempt = (g_cur_until > ts && !strcmp(g_cur_name, name));
        if (preempt) {
            logf_("preempt %s", name);
        }
        cp(g_cur_name, sizeof g_cur_name, name);
        g_cur_until = ts + dur_ms;
        logf_("played %s theme=%s vol=%d latency_ms=%ld", name, theme, s->volume, now - ts);
        if (!g_dry) {
            play_request(path, s->volume, name, preempt);
        }
    }
}
/* Who ended me? (2026-11-03: after a desktop reset the player vanished 22-28 s after start with nothing in its log.) A fatal signal is written to stderr (= state/player.log) with the
 * sender's pid and command line, then the player exits as it always did. Only write/open/read are used in the handler. */
#include <signal.h>
static void who_ended_me(int sig, siginfo_t *si, void *ctx) {
    (void)ctx; char b[600]; int n = 0; const char *m = "ui_sound_player: ended by signal "; while (*m) b[n++] = *m++;
    b[n++] = (char)('0' + (sig / 10) % 10); b[n++] = (char)('0' + sig % 10); const char *f = " from pid "; while (*f) b[n++] = *f++;
    long pid = si ? (long)si->si_pid : 0; char t[24]; int k = 0; if (pid == 0) t[k++] = '0'; while (pid > 0 && k < 20) { t[k++] = (char)('0' + pid % 10); pid /= 10; } while (k) b[n++] = t[--k];
    b[n++] = ' '; if (si && si->si_pid > 0) { char path[48]; const char *pre = "/proc/"; int q = 0; while (*pre) path[q++] = *pre++; long pp = si->si_pid; char u[24]; int uk = 0; while (pp > 0 && uk < 20) { u[uk++] = (char)('0' + pp % 10); pp /= 10; } while (uk) path[q++] = u[--uk];
        const char *suf = "/cmdline"; while (*suf) path[q++] = *suf++; path[q] = 0; int fd = open(path, O_RDONLY); if (fd >= 0) { ssize_t r = read(fd, b + n, 400); close(fd); if (r > 0) { for (ssize_t i = 0; i < r; i++) if (!b[n + i]) b[n + i] = ' '; n += (int)r; } } }
    b[n++] = '\n'; ssize_t w = write(2, b, (size_t)n); (void)w; _exit(0);
}
/* After the cue file was rewritten (ui_cue_op trims it by temp file + rename) the lines we already handled are still in it. Comparing TIMES to find them is wrong: cue writers use clocks that disagree after a suspend
 * (a renderer cue 47 minutes "in the future" lifted a newest-time floor above every real cue and swallowed them, 2026-12-28). We compare the exact TEXT of the last line we handled instead. */
static void last_line_of(const char *path, char *out, size_t cap) {   /* the final complete line of the file, "" when none */
    out[0] = 0;
    FILE *f = fopen(path, "r");
    if (!f) {
        return;
    }
    char ln[256];
    while (fgets(ln, sizeof ln, f)) {
        size_t l = strlen(ln);
        if (l > 0 && ln[l - 1] == '\n' && l < cap) {
            memcpy(out, ln, l + 1);
        }
    }
    fclose(f);
}
static long lines_through_last(const char *path, const char *line) {  /* how many lines end at the LAST occurrence of `line` (0 = not in the file) */
    long n = 0, at = 0;
    FILE *f = fopen(path, "r");
    if (!f) {
        return 0;
    }
    char ln[256];
    while (fgets(ln, sizeof ln, f)) {
        n++;
        if (!strcmp(ln, line)) {
            at = n;
        }
    }
    fclose(f);
    return at;
}
int main(int argc, char **argv) {
    { struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = who_ended_me; sa.sa_flags = SA_SIGINFO; sigemptyset(&sa.sa_mask); int sg[] = { SIGTERM, SIGHUP, SIGINT, SIGQUIT, SIGPIPE }; for (size_t k = 0; k < sizeof sg / sizeof sg[0]; k++) sigaction(sg[k], &sa, NULL); }
    const char *pdl = NULL, *sounds = NULL, *settings = NULL, *cues = NULL, *dry = NULL;
    int drain = 0, have_now = 0;
    long fixed_now = 0, max_bytes = 65536;
    const char *boot_stamp = NULL, *boot_id = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--pdl") && i + 1 < argc) {
            pdl = argv[++i];
        } else if (!strcmp(argv[i], "--sounds") && i + 1 < argc) {
            sounds = argv[++i];
        } else if (!strcmp(argv[i], "--settings") && i + 1 < argc) {
            settings = argv[++i];
        } else if (!strcmp(argv[i], "--cues") && i + 1 < argc) {
            cues = argv[++i];
        } else if (!strcmp(argv[i], "--dry-run") && i + 1 < argc) {
            dry = argv[++i];
        } else if (!strcmp(argv[i], "--drain")) {
            drain = 1;
        } else if (!strcmp(argv[i], "--now") && i + 1 < argc) {
            fixed_now = atol(argv[++i]);
            have_now = 1;
        } else if (!strcmp(argv[i], "--boot-stamp") && i + 1 < argc) {
            boot_stamp = argv[++i];
        } else if (!strcmp(argv[i], "--boot-id") && i + 1 < argc) {
            boot_id = argv[++i];
        } else if (!strcmp(argv[i], "--max-bytes") && i + 1 < argc) {
            max_bytes = atol(argv[++i]);
        } else {
            fprintf(stderr, "ui_sound_player: unknown or incomplete argument '%s'\n", argv[i]);
            return 2;
        }
    }
    if (!pdl || !sounds || !settings || !cues) {
        fprintf(stderr, "usage: ui_sound_player --pdl F --sounds DIR --settings F --cues F [--dry-run LOG] [--drain] [--now MS] [--max-bytes N]\n");
        return 2;
    }
    if (!load_pdl(pdl)) {
        fprintf(stderr, "ui_sound_player: %s is unreadable or has no THEME / CUE rows\n", pdl);
        return 2;
    }
    if (dry) {
        g_dry = 1;
        g_log = fopen(dry, "a");
        if (!g_log) {
            fprintf(stderr, "ui_sound_player: cannot write %s\n", dry);
            return 2;
        }
    } else {
        pa_sample_spec ss = { PA_SAMPLE_S16LE, 44100, 1 };
        int err = 0;
        pa_buffer_attr ba;
        /* prebuf must be SET: an unset field is uninitialized stack memory (0 on this build). With prebuf 0 a resident stream that sat idle for seconds stayed
         * silent when the first cue came (2026-12-01: recording of the default sink -91 dB; the same build with prebuf = server default -16 dB, same cue, same wait). */
        memset(&ba, 0, sizeof ba);
        ba.prebuf = (uint32_t)-1;   /* the server default (= tlength) */
        ba.maxlength = (uint32_t)-1;
        ba.tlength = 4410;      /* 4410 BYTES = 2205 samples = 50 ms at 44.1 kHz mono s16 (the sound pad below is 100 ms); prebuf is the default (= tlength). MEASURED on this machine's sink: prebuf=0 makes NOTHING play, and a sound shorter than the prebuf never starts (a 20/70 ms blip is lost, or comes out later when more audio arrives), so every sound is padded with silence up to PAD_SAMPLES (load_snd) so that it always reaches the prebuf and starts at once */
        ba.minreq = (uint32_t)-1;
        ba.fragsize = (uint32_t)-1;
        g_pa = pa_simple_new(NULL, "LyfeDesk", PA_STREAM_PLAYBACK, NULL, "ui sounds", &ss, NULL, &ba, &err);
        /* the sound server may not be up yet when the desktop autostarts us (2026-11-03: after a reset the player exited with "Connection refused" and stayed gone): retry about 30 s,
         * but only in the resident player, never in the one-shot drain mode */
        for (int tries = 0; !g_pa && !drain && tries < 15; tries++) { sleep(2); g_pa = pa_simple_new(NULL, "LyfeDesk", PA_STREAM_PLAYBACK, NULL, "ui sounds", &ss, NULL, &ba, &err); }
        g_drain_sync = drain;
        if (!g_pa) {
            fprintf(stderr, "ui_sound_player: no sound server (%s); UI sounds are off\n", pa_strerror(err));
            return 0;
        }
    }
    if (boot_stamp) {
        char id[200] = "", old[200] = "";
        if (boot_id) {
            cp(id, sizeof id, boot_id);
        } else {
            FILE *bf = fopen("/proc/sys/kernel/random/boot_id", "r");
            char b[64] = "";
            if (bf) {
                if (fgets(b, sizeof b, bf)) {
                    b[strcspn(b, "\r\n")] = 0;
                }
                fclose(bf);
            }
            const char *sess = getenv("XDG_SESSION_ID");
            snprintf(id, sizeof id, "%s:%.40s", b, sess ? sess : "");
        }
        FILE *sf = fopen(boot_stamp, "r");
        if (sf) {
            if (fgets(old, sizeof old, sf)) {
                old[strcspn(old, "\r\n")] = 0;
            }
            fclose(sf);
        }
        if (id[0] && strcmp(id, old)) {
            sf = fopen(boot_stamp, "w");
            if (sf) {
                fprintf(sf, "%s\n", id);
                fclose(sf);
            }
            Set set;
            char line[64];
            long t = have_now ? fixed_now : now_ms();
            load_settings(settings, &set);
            snprintf(line, sizeof line, "%ld %ld startup", t, (long)getpid());
            handle(line, &set, sounds, t);
        }
    }
    long off = 0;
    char last_line[256] = "";               /* the exact text of the last cue line handled (live mode starts at the file's last line: everything in the file at start is old) */
    long skip_to = 0;                       /* while re-reading a rewritten file: this many lines (up to and including last_line) are old news */
    ino_t cue_ino = 0;    /* identity of the file the offset belongs to (2026-12-28): ui_cue_op trims by temp file + rename, so a rewrite can be the SAME size or LARGER and the size test alone read a stale offset: a half line, and the new cue lost */
    if (!drain) {
        struct stat st;
        if (stat(cues, &st) == 0) {
            off = st.st_size;
            cue_ino = st.st_ino;
            last_line_of(cues, last_line, sizeof last_line);
        }
    }
    for (;;) {
        struct stat st;
        if (stat(cues, &st) != 0) {
            if (drain) {
                fprintf(stderr, "ui_sound_player: cannot read %s\n", cues);
                return 2;
            }
            off = 0;
            cue_ino = 0;
        } else {
            if (st.st_size < off || (cue_ino && st.st_ino != cue_ino)) {
                off = 0;        /* shrank, or replaced by a rename: read the whole new file again, but silently skip the lines up to the last one already handled (the 200 kept lines are old news: no log line, no work); not found = handle all */
                skip_to = last_line[0] ? lines_through_last(cues, last_line) : 0;
            }
            cue_ino = st.st_ino;
            if (st.st_size > off) {
                FILE *fp = fopen(cues, "r");
                if (fp) {
                    char ln[256];
                    long seen = 0;
                    Set set;
                    load_settings(settings, &set);
                    fseek(fp, off, SEEK_SET);
                    while (fgets(ln, sizeof ln, fp)) {
                        size_t l = strlen(ln);
                        if (l == 0 || ln[l - 1] != '\n') {
                            break;      /* a half-written line: wait for the rest */
                        }
                        off += (long)l;
                        long ts = 0;
                        long now = have_now ? fixed_now : (drain ? 0 : now_ms());
                        if (drain && !have_now) {
                            sscanf(ln, "%ld", &ts);
                            now = ts;
                        }
                        if (skip_to > 0 && seen < skip_to) {
                            seen++;
                            continue;   /* already handled before the rewrite */
                        }
                        handle(ln, &set, sounds, now);
                        if (!drain) {
                            snprintf(last_line, sizeof last_line, "%s", ln);
                        }
                    }
                    skip_to = 0;
                    fclose(fp);
                }
            }
            if (!drain && off > max_bytes && stat(cues, &st) == 0 && st.st_size == off) {
                if (truncate(cues, 0) == 0) {
                    off = 0;
                    logf_("truncated cues");
                }
            }
        }
        if (drain) {
            return 0;
        }
        if (!g_dry && play_step()) {
            usleep(8000);      /* playing: feed by the clock and poll the cue file again soon */
            continue;
        }
        usleep(30000);
    }
}
