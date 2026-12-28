/* voice_to_term - ONE spoken utterance typed into a cli-hq tab: voice_to_term <cli-hq instance folder> [--enter] [--seconds N] [--file in.wav] [--max-s N] [--wait-s N] [--prompt "hot words"] [--consent owner|synthetic] [--data DIR] [--cue <ui_cue file>] [--cue-wait-ms N] [--hang-ms N] [--fsm <voice_fsm.pdl>]
 * (BOOK 19.audio/HOTSPRINGS-VOICE-MODE-DESIGN.md, first slice, 2026-12-28.) Glue only, no new audio code: 1. listen_capture (the microphone, or --file for a test) records ONE utterance and stops on a real pause;
 * 2. hear (whisper.cpp tiny.en behind a speech gate) turns it into text; 3. cli_hq_manager ctl <folder> SEND '<text>' types it into the active tab of that window (the manager's own agent channel).
 * The text is typed WITHOUT Enter unless --enter is given, so the owner sees it and decides (a shell prompt must never run a misheard command); with --enter a carriage return is sent after it.
 * THE SESSION IS A STATE MACHINE IN DATA (voice_fsm.pdl, the house FSM row shape): every step is an EVENT (arm, speech, silence, text, empty, done, error); the table says the next state and the UI cue to play; each transition is logged as
 * `FSM | ts | from | event | to | cue` in <data>/ledger.txt (the same ledger as the listener's LISTEN and HEAR rows) and the cue is appended to the --cue file through ui_cue_op (the desktop UI sound player plays it: mic_on when the
 * microphone opens, mic_off when an utterance ended, mic_none when nothing was heard). Without --cue the session is silent. A transition missing from the table is REFUSED: logged, exit 1.
 * Text safety: only printable ASCII is kept (anything else becomes a space), a backslash is doubled (the SEND escape), runs of spaces collapse, and the text goes out in pieces of at most 200 characters because
 * the manager reads one SEND line into a 512 byte buffer. Exit 0 = typed, 3 = no speech heard (nothing typed), 1 = a step failed, 2 = usage. The microphone is opened only by this op's run, which only a person's arm action starts
 * (the listener's privacy rails: indicator file, ledger rows, no audio kept). Siblings are found next to this binary (ops/+x), ui_cue_op in ../../../ui-sounds/ops/+x, the manager in the window's own folder (<folder>/ops/+x/cli_hq_manager.+x). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#define PL 4096
#define CHUNK 200
typedef struct { char from[24], ev[24], to[24], cue[24]; } Edge;
static char g_self[PL], g_ledger[PL], g_cuefile[PL], g_cueop[PL];
static volatile sig_atomic_t g_stop = 0;                         /* SIGUSR1 = the person pressed the mic button again: end the recording window early (hold-to-talk) */
static void on_usr1(int s) { (void)s; g_stop = 1; }
static Edge g_edge[64]; static int g_ne = 0; static char g_state[24] = "idle";
/* --ui <file> (2026-12-28, the `hs` entity of the pre-design book): the session state for a MENU to show, as key=value lines the shared renderer reads with vars="...": hs_state (the FSM state), hs_text (the last transcript, printable ASCII,
 * at most 240 characters, or -), hs_pid (this process while it runs, 0 after), hs_when. Rewritten whole after every state change through a temp file and rename, so a reader never sees half a file; the final write (pid 0) is an atexit hook. */
static char g_ui[PL], g_ui_text[260] = "-"; static int g_ui_live = 0;
static void write_ui(void) {
    if (!g_ui[0]) return;
    char tmp[PL + 8]; snprintf(tmp, sizeof tmp, "%s.tmp", g_ui);
    FILE *f = fopen(tmp, "w"); if (!f) return;
    fprintf(f, "hs_state=%s\nhs_text=%s\nhs_pid=%d\nhs_when=%ld\n", g_state, g_ui_text, g_ui_live ? (int)getpid() : 0, (long)time(NULL));
    fclose(f); if (rename(tmp, g_ui) != 0) unlink(tmp);
}
static void ui_done(void) { g_ui_live = 0; write_ui(); }
/* --stop <ui file>: the second press of the mic for a menu: SIGUSR1 to the pid in hs_pid, but ONLY when that pid runs this very binary (never a stale or reused pid). Exit 0 signalled, 1 nothing to stop. */
static int stop_verb(const char *ui) {
    FILE *f = fopen(ui, "r"); if (!f) { fprintf(stderr, "voice_to_term: no session file %s\n", ui); return 1; }
    char ln[200]; long pid = 0; while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, "hs_pid=", 7)) pid = atol(ln + 7);
    fclose(f);
    if (pid <= 1) { fprintf(stderr, "voice_to_term: nothing is recording\n"); return 1; }
    char lp[64], mine[PL], theirs[PL]; snprintf(lp, sizeof lp, "/proc/%ld/exe", pid);
    ssize_t a = readlink(lp, theirs, sizeof theirs - 1), b = readlink("/proc/self/exe", mine, sizeof mine - 1);
    if (a <= 0 || b <= 0) { fprintf(stderr, "voice_to_term: pid %ld is not running\n", pid); return 1; }
    theirs[a] = 0; mine[b] = 0;
    if (strcmp(theirs, mine)) { fprintf(stderr, "voice_to_term: pid %ld is not a voice_to_term, not signalled\n", pid); return 1; }
    return kill((pid_t)pid, SIGUSR1) == 0 ? 0 : 1;
}
static int run_to(const char *capture_path, char *const argv[]) { /* fork+exec, stdout to capture_path (or inherited when NULL); returns the exit code */
    pid_t p = fork();
    if (p < 0) return -1;
    if (p == 0) {
        if (capture_path) { int fd = open(capture_path, O_WRONLY | O_CREAT | O_TRUNC, 0600); if (fd < 0) _exit(126); dup2(fd, 1); close(fd); }
        execv(argv[0], argv); _exit(127);
    }
    int st = 0; if (waitpid(p, &st, 0) < 0) return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
/* --mic-level N (2026-12-28): turn the default microphone DOWN to N percent only while the recording window is open, then put the person's own level back. Measured that day in one room with a TV on, same phrase: at 71 percent the input is
 * clipped (mean -3 dB) and whisper heard something else; at 25 and 15 percent it heard every word. A level already at or below N is left alone. The old level is written to <data>/mic_restore.txt BEFORE the change and removed after it is restored,
 * so if a recording is killed half way the next one puts it back first. */
static char g_mickeep[PL];
static void mic_set(const char *v) { char *a[] = { "/usr/bin/env", "pactl", "set-source-volume", "@DEFAULT_SOURCE@", (char *)v, NULL }; run_to("/dev/null", a); }
static void mic_restore(void) {
    if (!g_mickeep[0]) return;
    FILE *f = fopen(g_mickeep, "r"); if (!f) return;
    long v = 0; int ok = fscanf(f, "%ld", &v) == 1; fclose(f);
    if (ok && v > 0 && v <= 98304) { char s[24]; snprintf(s, sizeof s, "%ld", v); mic_set(s); }
    unlink(g_mickeep);
}
static void mic_lower(int pct, const char *data) {
    snprintf(g_mickeep, sizeof g_mickeep, "%.4000s/mic_restore.txt", data); mic_restore();
    char out[PL + 8]; snprintf(out, sizeof out, "%s.q", g_mickeep);
    char *a[] = { "/usr/bin/env", "LC_ALL=C", "pactl", "get-source-volume", "@DEFAULT_SOURCE@", NULL }; int rc = run_to(out, a);
    char b[400] = ""; FILE *f = fopen(out, "r"); if (f) { if (!fgets(b, sizeof b, f)) b[0] = 0; fclose(f); }
    unlink(out); char *c = strchr(b, ':'); if (c) c = strchr(c + 1, ':');                 /* Volume: front-left: 46801 /  71% ... */
    long v = c ? atol(c + 1) : 0; if (rc != 0 || v <= 0 || v * 100 <= (long)pct * 65536) return;
    f = fopen(g_mickeep, "w"); if (!f) return;
    fprintf(f, "%ld\n", v); if (fclose(f) != 0) return;
    char s[16]; snprintf(s, sizeof s, "%d%%", pct); mic_set(s);
}
static void sibling(const char *rel, char *out, size_t cap) { snprintf(out, cap, "%.*s/%s", (int)(strrchr(g_self, '/') - g_self), g_self, rel); }
static int load_fsm(const char *path) { /* FSM | from | event | next | cue ; '#' comments; a name is [a-z_]+ of at most 23 characters */
    FILE *f = fopen(path, "r"); if (!f) return 0;
    char line[512];
    while (fgets(line, sizeof line, f) && g_ne < 64) {
        if (strncmp(line, "FSM | ", 6)) continue;
        Edge *e = &g_edge[g_ne]; char a[600];
        snprintf(a, sizeof a, "%s", line + 6); a[strcspn(a, "\r\n")] = 0;
        char *f1 = a;
        char *f2 = strstr(f1, " | "); if (!f2) continue;
        *f2 = 0; f2 += 3;
        char *f3 = strstr(f2, " | "); if (!f3) continue;
        *f3 = 0; f3 += 3;
        char *f4 = strstr(f3, " | "); if (!f4) continue;
        *f4 = 0; f4 += 3;
        if (strlen(f1) > 23 || strlen(f2) > 23 || strlen(f3) > 23 || strlen(f4) > 23) continue;
        snprintf(e->from, sizeof e->from, "%s", f1); snprintf(e->ev, sizeof e->ev, "%s", f2); snprintf(e->to, sizeof e->to, "%s", f3); snprintf(e->cue, sizeof e->cue, "%s", f4);
        g_ne++;
    }
    fclose(f); return g_ne > 0;
}
static void ledger(const char *from, const char *ev, const char *to, const char *cue) {
    FILE *f = fopen(g_ledger, "a"); if (!f) return;
    fprintf(f, "FSM | %ld | %s | %s | %s | %s\n", (long)time(NULL), from, ev, to, cue); fclose(f);
}
static void play_cue(const char *name) { /* ui_cue_op <cue file> <clock ms> <pid> <name> ; presentation only, a failure is ignored */
    if (!g_cuefile[0] || access(g_cueop, X_OK) != 0) return;
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    char ms[32], pid[32]; snprintf(ms, sizeof ms, "%lld", (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000); snprintf(pid, sizeof pid, "%d", (int)getpid());
    char *a[] = { g_cueop, g_cuefile, ms, pid, (char *)name, NULL }; run_to("/dev/null", a);
}
static int step(const char *ev) { /* 0 = taken, -1 = refused (not in the table) */
    for (int i = 0; i < g_ne; i++) if (!strcmp(g_edge[i].from, g_state) && !strcmp(g_edge[i].ev, ev)) {
        ledger(g_state, ev, g_edge[i].to, g_edge[i].cue);
        if (strcmp(g_edge[i].cue, "-")) play_cue(g_edge[i].cue);
        snprintf(g_state, sizeof g_state, "%s", g_edge[i].to); write_ui(); return 0;
    }
    ledger(g_state, ev, "REFUSED", "-"); fprintf(stderr, "voice_to_term: the state machine has no transition %s on %s\n", g_state, ev); return -1;
}
static void strip_annotations(char *s) { /* whisper writes [BLANK_AUDIO], (laughs), [ Silence ] for sounds that are not words: those are never the speaker's text. Spans of at most 30 characters are removed. */
    char *w = s, *r = s;
    while (*r) {
        if (*r == '[' || *r == '(') {
            char close = *r == '[' ? ']' : ')'; char *e = strchr(r + 1, close);
            if (e && e - r <= 31) { r = e + 1; continue; }
        }
        *w++ = *r++;
    }
    *w = 0;
}
int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--stop")) return stop_verb(argv[2]);
    if (argc < 2) { fprintf(stderr, "usage: voice_to_term <cli-hq instance folder> [--mic-level N] [--no-term] [--ui <state file>] [--enter] [--seconds N] [--file in.wav] [--max-s N] [--wait-s N] [--prompt \"hot words\"] [--consent owner|synthetic] [--data DIR] [--cue <ui_cue file>] [--cue-wait-ms N] [--hang-ms N] [--fsm <voice_fsm.pdl>]\n"); return 2; }
    const char *folder = argv[1], *file = NULL, *maxs = "30", *waits = "15", *prompt = NULL, *consent = "owner", *data = NULL, *fsm = NULL, *hang = "1500"; int enter = 0, cuewait = 900, secs = 0, noterm = 0, miclvl = 0;
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--enter")) enter = 1;
        else if (!strcmp(argv[i], "--mic-level") && i + 1 < argc) { miclvl = atoi(argv[++i]); if (miclvl < 1 || miclvl > 100) { fprintf(stderr, "voice_to_term: --mic-level must be 1..100\n"); return 2; } }
        else if (!strcmp(argv[i], "--no-term")) noterm = 1;      /* do not type into a cli-hq tab: the transcript goes to stdout and to --ui (the folder is then only a name for the caller) */
        else if (!strcmp(argv[i], "--ui") && i + 1 < argc) snprintf(g_ui, sizeof g_ui, "%.4000s", argv[++i]);
        else if (!strcmp(argv[i], "--file") && i + 1 < argc) file = argv[++i];
        else if (!strcmp(argv[i], "--max-s") && i + 1 < argc) maxs = argv[++i];
        else if (!strcmp(argv[i], "--wait-s") && i + 1 < argc) waits = argv[++i];
        else if (!strcmp(argv[i], "--prompt") && i + 1 < argc) prompt = argv[++i];
        else if (!strcmp(argv[i], "--consent") && i + 1 < argc) consent = argv[++i];
        else if (!strcmp(argv[i], "--data") && i + 1 < argc) data = argv[++i];
        else if (!strcmp(argv[i], "--cue") && i + 1 < argc) snprintf(g_cuefile, sizeof g_cuefile, "%.2000s", argv[++i]);
        else if (!strcmp(argv[i], "--fsm") && i + 1 < argc) fsm = argv[++i];
        else if (!strcmp(argv[i], "--hang-ms") && i + 1 < argc) hang = argv[++i];
        else if (!strcmp(argv[i], "--cue-wait-ms") && i + 1 < argc) cuewait = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--seconds") && i + 1 < argc) { secs = atoi(argv[++i]); if (secs < 1 || secs > 60) { fprintf(stderr, "voice_to_term: --seconds must be 1..60\n"); return 2; } }
        else { fprintf(stderr, "voice_to_term: unknown argument %s\n", argv[i]); return 2; }
    }
    signal(SIGUSR1, on_usr1);                                       /* before anything slow: the default action of SIGUSR1 would end us */
    ssize_t n = readlink("/proc/self/exe", g_self, sizeof g_self - 1);
    if (n <= 0) { fprintf(stderr, "voice_to_term: cannot find myself\n"); return 1; }
    g_self[n] = 0;
    char cap[PL], hear[PL], mgr[PL], wav[PL], txt[PL], fsmp[PL], dd[PL];
    sibling("listen_capture.+x", cap, sizeof cap); sibling("hear.+x", hear, sizeof hear); sibling("../../../ui-sounds/ops/+x/ui_cue_op.+x", g_cueop, sizeof g_cueop);
    if (fsm) snprintf(fsmp, sizeof fsmp, "%.4000s", fsm); else sibling("../../voice_fsm.pdl", fsmp, sizeof fsmp);
    if (data) snprintf(dd, sizeof dd, "%.4000s", data); else { const char *hm = getenv("HOME"); snprintf(dd, sizeof dd, "%.2000s/.local/share/house-listener", hm ? hm : "."); }
    snprintf(g_ledger, sizeof g_ledger, "%.4000s/ledger.txt", dd);
    snprintf(mgr, sizeof mgr, "%.2000s/ops/+x/cli_hq_manager.+x", folder);
    if ((!noterm && access(mgr, X_OK) != 0) || access(cap, X_OK) != 0 || access(hear, X_OK) != 0) { fprintf(stderr, "voice_to_term: missing a program (%s, %s or %s)\n", cap, hear, mgr); return 1; }
    if (!load_fsm(fsmp)) { fprintf(stderr, "voice_to_term: no state machine rows in %s\n", fsmp); return 1; }
    const char *tmp = getenv("TMPDIR"); if (!tmp) tmp = "/tmp";
    snprintf(wav, sizeof wav, "%.1000s/vtt_%d.wav", tmp, (int)getpid()); snprintf(txt, sizeof txt, "%.1000s/vtt_%d.txt", tmp, (int)getpid());
    if (g_ui[0]) { g_ui_live = 1; atexit(ui_done); }              /* the status file says recording from the first transition, and pid 0 whichever way main returns */
    if (step("arm")) return 1;                                   /* idle -> listening (cue mic_on) */
    if (g_cuefile[0] && cuewait > 0) { struct timespec w = { cuewait / 1000, (long)(cuewait % 1000) * 1000000L }; nanosleep(&w, NULL); }   /* let the mic_on sound finish BEFORE the microphone opens, so it is neither recorded nor cut off */
    int rc = 0, k = 0;
    if (secs > 0) {
        /* 1a. FIXED WINDOW (2026-12-28): the level-based "stop after a pause" cut the owner off (room noise about -53 dB with peaks near -42, speech -33 to -41 at the 16 percent input volume: too close to find a pause).
         * Record exactly <secs> seconds, then high-pass (fan rumble) and automatic gain (what a browser does for a web mic) before whisper. Privacy rails kept: the indicator file while the mic is open, one LISTEN ledger row, no audio kept. */
        char rawf[PL], ind[PL]; snprintf(rawf, sizeof rawf, "%.1000s/vtt_%d.raw", tmp, (int)getpid()); snprintf(ind, sizeof ind, "%.4000s/listening.txt", dd);
        const char *src = file;
        if (!file) {
            if (miclvl) { signal(SIGTERM, on_usr1); signal(SIGINT, on_usr1); atexit(mic_restore); mic_lower(miclvl, dd); }   /* a quit during the window ends it early, so the level is always put back */
            FILE *fi = fopen(ind, "w"); if (fi) { fprintf(fi, "%d\n", (int)getpid()); fclose(fi); }
            pid_t p = fork();
            if (p == 0) { int fd = open(rawf, O_WRONLY | O_CREAT | O_TRUNC, 0600); if (fd < 0) _exit(126); dup2(fd, 1); close(fd); execlp("parecord", "parecord", "--raw", "--format=s16le", "--rate=16000", "--channels=1", (char *)NULL); _exit(127); }
            if (p < 0) { unlink(ind); step("error"); return 1; }
            for (int ms = 0; ms < secs * 1000 && !g_stop; ms += 50) { struct timespec w = { 0, 50 * 1000000L }; nanosleep(&w, NULL); }   /* the window, in 50 ms steps so a stop request ends it early */
            kill(p, SIGTERM); waitpid(p, NULL, 0); unlink(ind); mic_restore(); if (miclvl) { signal(SIGTERM, SIG_DFL); signal(SIGINT, SIG_DFL); }
            FILE *fl = fopen(g_ledger, "a"); if (fl) { fprintf(fl, "LISTEN | %ld | button | %d | 1 | fixed window\n", (long)time(NULL), secs); fclose(fl); }
            src = rawf;
        }
        char *af[24]; k = 0; af[k++] = "/usr/bin/ffmpeg"; af[k++] = "-loglevel"; af[k++] = "error"; af[k++] = "-y";
        if (!file) { af[k++] = "-f"; af[k++] = "s16le"; af[k++] = "-ar"; af[k++] = "16000"; af[k++] = "-ac"; af[k++] = "1"; }
        af[k++] = "-i"; af[k++] = (char *)src; af[k++] = "-af"; af[k++] = "highpass=f=100,dynaudnorm=f=200:g=21:m=30"; af[k++] = "-ar"; af[k++] = "16000"; af[k++] = "-ac"; af[k++] = "1"; af[k++] = wav; af[k] = NULL;
        rc = run_to("/dev/null", af); if (!file) unlink(rawf);
        if (rc != 0) { step("error"); fprintf(stderr, "voice_to_term: ffmpeg failed (%d)\n", rc); unlink(wav); return 1; }
        if (step("speech")) { unlink(wav); return 1; }           /* listening -> heard (cue mic_off) */
    } else {
    /* 1. record ONE utterance */
    char *a1[20]; k = 0; a1[k++] = cap; a1[k++] = wav; a1[k++] = "--max-s"; a1[k++] = (char *)maxs; a1[k++] = "--wait-s"; a1[k++] = (char *)waits; a1[k++] = "--hang-ms"; a1[k++] = (char *)hang; a1[k++] = "--arm"; a1[k++] = (char *)(file ? "file" : "button");
    if (file) { a1[k++] = "--file"; a1[k++] = (char *)file; }
    if (data) { a1[k++] = "--data"; a1[k++] = (char *)data; }
    a1[k] = NULL;
    rc = run_to("/dev/null", a1);
    if (rc == 3) { step("silence"); fprintf(stderr, "voice_to_term: no speech heard, nothing typed\n"); unlink(wav); return 3; }
    if (rc != 0) { step("error"); fprintf(stderr, "voice_to_term: listen_capture failed (%d)\n", rc); unlink(wav); return 1; }
    if (step("speech")) { unlink(wav); return 1; }               /* listening -> heard (cue mic_off) */
    }
    /* 2. transcribe (the speech gate lives in hear; the wav is deleted at once) */
    char *a2[12]; k = 0; a2[k++] = hear; a2[k++] = wav; a2[k++] = "--consent"; a2[k++] = (char *)consent;
    if (prompt) { a2[k++] = "--prompt"; a2[k++] = (char *)prompt; }
    if (data) { a2[k++] = "--data"; a2[k++] = (char *)data; }
    a2[k] = NULL;
    rc = run_to(txt, a2); unlink(wav);
    if (rc == 3) { step("empty"); fprintf(stderr, "voice_to_term: no speech heard, nothing typed\n"); unlink(txt); return 3; }
    if (rc != 0) { step("error"); fprintf(stderr, "voice_to_term: hear failed (%d)\n", rc); unlink(txt); return 1; }
    FILE *f = fopen(txt, "r"); if (!f) { step("error"); return 1; }
    char raw[2048]; size_t got = fread(raw, 1, sizeof raw - 1, f); fclose(f); unlink(txt); raw[got] = 0;
    strip_annotations(raw); got = strlen(raw);
    /* 3. clean: printable ASCII only, one space between words, backslash doubled for the SEND escape */
    char clean[4400]; size_t m = 0; int sp = 1;
    for (size_t i = 0; i < got && m < sizeof clean - 3; i++) {
        unsigned char c = (unsigned char)raw[i];
        if (c < 32 || c > 126) c = ' ';
        if (c == ' ') { if (!sp) clean[m++] = ' '; sp = 1; continue; }
        sp = 0; if (c == '\\') clean[m++] = '\\';
        clean[m++] = (char)c;
    }
    while (m && clean[m - 1] == ' ') m--;
    clean[m] = 0;
    if (!m) { step("empty"); fprintf(stderr, "voice_to_term: empty transcript, nothing typed\n"); return 3; }
    { size_t u = 0; for (size_t i = 0; i < m && u < 240; i++) { if (clean[i] == '\\' && i + 1 < m && clean[i + 1] == '\\') i++; g_ui_text[u++] = clean[i]; } g_ui_text[u] = 0; if (u < m && u >= 240) strcpy(g_ui_text + 237, "..."); }   /* what the menu shows (the SEND escape undone) */
    if (step("text")) return 1;                                  /* heard -> typed */
    /* 4. type it, in pieces that fit the manager's line buffer; never split a doubled backslash. --no-term skips it all */
    size_t pos = noterm ? m : 0;
    while (pos < m) {
        size_t len = m - pos < CHUNK ? m - pos : CHUNK;
        if (len < m - pos) { size_t b = 0; for (size_t i = pos + len; i > pos && clean[i - 1] == '\\'; i--) b++; if (b & 1) len--; }
        char piece[CHUNK + 4]; memcpy(piece, clean + pos, len); piece[len] = 0;
        char *a3[] = { mgr, "ctl", (char *)folder, "SEND", piece, NULL };
        if (run_to(NULL, a3) != 0) { step("error"); fprintf(stderr, "voice_to_term: the manager refused the text\n"); return 1; }
        pos += len;
        if (pos >= m && !enter) { char *a5[] = { mgr, "ctl", (char *)folder, "SEND", " ", NULL }; if (run_to(NULL, a5) != 0) { step("error"); return 1; } }   /* a space, so the next utterance does not run into this one (2026-12-28) */
    }
    if (enter && !noterm) { char *a4[] = { mgr, "ctl", (char *)folder, "SEND", "\\r", NULL }; if (run_to(NULL, a4) != 0) { step("error"); return 1; } }
    step("done");                                                /* typed -> idle */
    printf("%s\n", clean);
    return 0;
}
