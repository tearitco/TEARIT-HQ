/* voice_say - read text aloud through the house Kokoro voice: voice_say [--text "..." | text on stdin] [--voice en-US-AnaNeural] [--max-chars 300] [--lead-ms 600] [--data DIR] [--tts <script>] [--player <program>]
 * (BOOK 19.audio/HOTSPRINGS-VOICE-MODE-DESIGN.md, speech back, 2026-12-28.) 1. CLEAN the text into something worth hearing: fenced code blocks are dropped, URLs are dropped, markdown marks (# * _ ` > |) and list bullets are removed, anything that
 * is not printable ASCII becomes a space (curly quotes and dashes become plain ones), spaces collapse; 2. SHORTEN to at most --max-chars (default 300) at the last sentence end that fits, else at the last space: speech is slow here (about 3x
 * slower than real time, niced), so a reply is spoken as its first sentences, never as a whole page; 3. ONE SPEAKER AT A TIME: an exclusive non-blocking lock on <data>/speaking.lock, busy = exit 4 and nothing is queued (a pile of
 * synthesis jobs would starve the machine); 4. SYNTHESIZE with the house runner @.apps/pet-trainer/ops/pet_tts_local.py (offline Kokoro; a voice name that is not a KMAP row of voices.pdl makes it exit 1 with no message), niced 15;
 * 5. add --lead-ms of silence in front (a Bluetooth speaker swallows the first fraction of a second) and play it with paplay; the temp files are deleted; one ledger row `SAY | ts | voice | chars | ms to make` goes to <data>/ledger.txt.
 * --tts and --player replace the runner and the player (tests: a stub that records its arguments). Exit 0 spoken, 1 a step failed, 2 usage, 3 nothing worth saying (nothing is synthesized), 4 busy. No microphone is involved.
 * Data default ~/.local/share/house-listener. The runner is found from this binary: ops/+x -> ../../../../@.apps/pet-trainer/ops/pet_tts_local.py. */
#define _GNU_SOURCE
#include <stdio.h>
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <glob.h>
#include <time.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#define PL 4096
static int run_io(const char *stdin_path, const char *capture_path, char *const argv[]) { /* fork+exec (PATH lookup), stdin from stdin_path and stdout to capture_path when given, stderr kept; the exit code */
    pid_t p = fork();
    if (p < 0) return -1;
    if (p == 0) {
        if (stdin_path) { int fi = open(stdin_path, O_RDONLY); if (fi < 0) _exit(126); dup2(fi, 0); close(fi); }
        if (capture_path) { int fd = open(capture_path, O_WRONLY | O_CREAT | O_TRUNC, 0600); if (fd < 0) _exit(126); dup2(fd, 1); close(fd); }
        execvp(argv[0], argv); _exit(127);
    }
    int st = 0; if (waitpid(p, &st, 0) < 0) return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static int run_to(const char *capture_path, char *const argv[]) { return run_io(NULL, capture_path, argv); }
/* a voice's own effect (2026-12-28, the speaker "zurg"): a row `FX | <voice> | say | key=value ...` of voices.pdl is applied HERE, after the speech is made, so it sounds the same from the Mac (which runs no effects) and from this machine.
 * Third column "say" = only voice_say reads it (the pet runner matches that column against a pitch, so it never applies it too). Rows are found from this binary; no row = the voice as it came. 1 = out holds the changed wav. */
static int voice_fx(const char *voice, const char *in, const char *out) {
    char self[PL], p[PL], l[600], v[64], keys[400] = ""; ssize_t k = readlink("/proc/self/exe", self, sizeof self - 1); if (k <= 0) return 0; self[k] = 0; char *q = strrchr(self, '/'); if (!q) return 0; *q = 0;
    snprintf(p, sizeof p, "%.3000s/../../../../@.apps/pet-trainer/voices.pdl", self); FILE *f = fopen(p, "r"); if (!f) return 0;
    while (fgets(l, sizeof l, f)) if (sscanf(l, "FX | %63s | say | %399[^\n]", v, keys) == 2 && !strcmp(v, voice)) break; else keys[0] = 0;
    fclose(f); if (!keys[0]) return 0;
    snprintf(p, sizeof p, "%.3000s/../../../_shared-lib/ops/+x/audio_fx.+x", self);
    char *a[24]; int n = 0; a[n++] = p; a[n++] = (char *)in; a[n++] = (char *)out; for (char *t = strtok(keys, " \t\r"); t && n < 23; t = strtok(NULL, " \t\r")) a[n++] = t; a[n] = NULL;
    if (run_to("/dev/null", a) == 0 && access(out, R_OK) == 0) return 1;
    fprintf(stderr, "voice_say: the effect of %s failed, speaking without it\n", voice); unlink(out); return 0;
}
/* the remote step (2026-12-28, owner: offload speech to the Mac): the TEXT goes over ssh's stdin (never into a shell command line, so nothing in it can be interpreted), the voice name is checked to be [A-Za-z0-9_-], the WAV comes back on stdout into wav. The host dir ~/house-tts-mac holds the runner tree, the Python packages and (in ~/.local/share/kokoro) the model. 0 = a non-empty WAV came back. */
static int remote_synth(const char *host, const char *voice, const char *txt_path, const char *wav) {
    for (const char *c = voice; *c; c++) if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '-' || *c == '_' || ((unsigned char)*c >= 0x80 && !strncmp(voice, "mac-", 4)))) return -1;      /* mac-Amélie: accented names are no shell characters */
    for (const char *c = host; *c; c++) if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '-' || *c == '_' || *c == '.' || *c == '@')) return -1;
    char cmd[1200]; int quickv = strncmp(voice, "mac-", 4) == 0;       /* mac-Daniel = the Mac's own `say` voice: half a second instead of 5 to 14 (2026-12-28) */
    if (quickv) snprintf(cmd, sizeof cmd, "W=/tmp/say_$$.wav; say -v %s -o $W --data-format=LEI16@22050 -f - && cat $W; r=$?; rm -f $W; exit $r", !strcmp(voice, "mac-grandpa-de") ? "'Grandpa (German (Germany))'" : voice + 4); else   /* the Mac's long names have spaces: a fixed short name for each one we use */
    snprintf(cmd, sizeof cmd, "T=$(cat); W=/tmp/say_$$.wav; cd $HOME/house-tts-mac/tree && PYTHONPATH=$HOME/house-tts-mac/lib PET_TTS_THREADS=3 nice -n 10 python3 @.apps/pet-trainer/ops/pet_tts_local.py --voice %s --text \"$T\" --write-media $W; r=$?; [ $r = 0 ] && cat $W; rm -f $W; exit $r", voice);
    if (!quickv) {   /* a Kokoro kept loaded on that machine (serve.py, 2026-12-28): same voice, about 1 s instead of 5 to 13. Not running = start it for next time and do it the old way now. */
        const char *rk = getenv("VOICE_RANK"); char old[1200]; snprintf(old, sizeof old, "%s", cmd); static char both[3600];
        /* the text is kept, so a server that cannot do this voice (it learns new ones only when it starts) falls through to the slower runner on that SAME machine, never to a heavy job here */
        snprintf(both, sizeof both, "T=$(cat); B=$HOME/house-tts-mac; if [ -f $B/serve.up ] && kill -0 $(cat $B/serve.up) 2>/dev/null; then J=$B/q/%c-$$; { echo %s; printf '%%s' \"$T\"; } > $J.tmp; mv $J.tmp $J.txt; n=0; while [ ! -f $J.wav ] && [ ! -f $J.err ] && [ $n -lt 500 ]; do sleep 0.05; n=$((n+1)); done; if [ -f $J.wav ]; then cat $J.wav; rm -f $J.wav $J.err $J.txt; exit 0; fi; rm -f $J.err $J.txt; elif [ -f $B/serve.py ]; then (cd $B; nohup python3 serve.py >serve.log 2>&1 </dev/null &) ; fi; printf '%%s' \"$T\" | ( %s )", rk && rk[0] >= '0' && rk[0] <= '9' ? rk[0] : '5', voice, old);
        char *aq[] = { "ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=5", "-o", "ServerAliveInterval=5", "-o", "ServerAliveCountMax=3", (char *)host, both, NULL };
        int rq = run_io(txt_path, wav, aq); struct stat sq; return rq == 0 && (stat(wav, &sq) != 0 || sq.st_size < 100) ? -1 : rq;
    }
    char *a[] = { "ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=5", "-o", "ServerAliveInterval=5", "-o", "ServerAliveCountMax=3", (char *)host, cmd, NULL };
    int rc = run_io(txt_path, wav, a);
    struct stat sb; if (rc == 0 && (stat(wav, &sb) != 0 || sb.st_size < 100)) rc = -1;
    return rc;
}
/* --airy N / VOICE_AIRY=N, opt-in (2026-12-30, Cursword: "a whisper in the air, reverb"): 1 = his voice, quieter, thinned, with a room; 2 = whispered (the pitch taken out: every frequency keeps its strength and gets a random phase), with a room;
 * 3 = the same whisper, farther off in a longer hall. Anything else = no effect. It runs AFTER the tail silence is joined on, so the echo dies away inside it. */
static const char *airy_filter(int level) {
#define WHISPER "afftfilt=real='hypot(re,im)*cos((random(0)*2-1)*2*3.14)':imag='hypot(re,im)*sin((random(1)*2-1)*2*3.14)':win_size=128:overlap=0.8,"
    if (level == 1) return ",highpass=f=280,aecho=0.8:0.7:60|130:0.32|0.2,volume=2.0";
    if (level == 2) return "," WHISPER "highpass=f=400,lowpass=f=7500,aecho=0.8:0.7:70|150|240:0.35|0.24|0.14,volume=3.5";
    if (level == 4) return ",aresample=24000,asetrate=26939,aresample=24000,atempo=0.8909,highpass=f=200,asplit[dry][w];[w]" WHISPER "anull[wh];[dry][wh]amix=inputs=2:weights=0.65 0.5:normalize=0,"   /* part whisper, chorus, the room of 1 (JB 2026-12-30) */
        "chorus=0.7:0.85:45|62:0.35|0.3:0.25|0.35:1.6|1.2,aecho=0.8:0.7:60|130:0.32|0.2,volume=2.4";
    if (level == 3) return "," WHISPER "highpass=f=500,lowpass=f=6500,aecho=0.8:0.8:110|230|370|520:0.45|0.33|0.22|0.14,volume=0.9";
    return "";
}
/* clean `in` into `out` (cap bytes): see the header */
static size_t clean_text(const char *in, char *out, size_t cap) {
    size_t m = 0; int sp = 1, fence = 0, bol = 1;
    for (size_t i = 0; in[i] && m + 4 < cap; i++) {
        unsigned char c = (unsigned char)in[i];
        if (bol && c == '`' && in[i + 1] == '`' && in[i + 2] == '`') { fence = !fence; while (in[i] && in[i] != '\n') i++; if (!in[i]) break; bol = 1; continue; }
        if (c == '\n') { bol = 1; if (!fence && !sp) { out[m++] = ' '; sp = 1; } continue; }
        if (fence) { bol = 0; continue; }
        if (bol && (c == '-' || c == '*' || c == '+') && in[i + 1] == ' ') { i++; bol = 0; continue; }   /* a list bullet */
        bol = 0;
        if (!strncmp(in + i, "http://", 7) || !strncmp(in + i, "https://", 8)) { while (in[i] && in[i] != ' ' && in[i] != '\n' && in[i] != ')') i++; i--; continue; }
        if (c == 0xE2 && (unsigned char)in[i + 1] == 0x80) { unsigned char d = (unsigned char)in[i + 2]; if (d == 0x98 || d == 0x99) c = '\''; else if (d == 0x9C || d == 0x9D) c = '"'; else if (d == 0x93 || d == 0x94) c = '-'; else c = ' '; if (in[i + 2]) i += 2; }
        else if (c >= 0x80) { while (((unsigned char)in[i + 1] & 0xC0) == 0x80) i++; c = ' '; }
        if (c < 32 || c == '#' || c == '*' || c == '_' || c == '`' || c == '>' || c == '|') c = ' ';
        if (c == ' ') { if (!sp) out[m++] = ' '; sp = 1; continue; }
        sp = 0; out[m++] = (char)c;
    }
    while (m && out[m - 1] == ' ') m--;
    out[m] = 0; return m;
}
static size_t shorten(char *s, size_t m, size_t max) { /* cut at the last sentence end that fits, else at the last space, else hard */
    if (m <= max) return m;
    size_t cut = 0;
    for (size_t i = 0; i < max; i++) if ((s[i] == '.' || s[i] == '!' || s[i] == '?') && (s[i + 1] == ' ' || s[i + 1] == 0)) cut = i + 1;
    if (!cut) { for (size_t i = max; i > 0; i--) if (s[i] == ' ') { cut = i; break; } }
    if (!cut) cut = max;
    while (cut && s[cut - 1] == ' ') cut--;
    s[cut] = 0; return cut;
}
/* second guard after the full disk of 2026-12-28: whatever a killed run left in the temp folder (say_*.wav, sayf_*.wav, say_*.txt older than 3 minutes) is removed at the next start */
static void sweep(const char *tmp) {
    static const char *pat[] = { "say_*.wav", "sayf_*.wav", "say_*.txt" }; glob_t g; char p[1200]; struct stat st; time_t t = time(NULL);
    for (int k = 0; k < 3; k++) { snprintf(p, sizeof p, "%.1000s/%s", tmp, pat[k]); if (glob(p, 0, NULL, &g)) continue; for (size_t i = 0; i < g.gl_pathc; i++) if (!lstat(g.gl_pathv[i], &st) && S_ISREG(st.st_mode) && st.st_uid == getuid() && t - st.st_mtime > 180) unlink(g.gl_pathv[i]); globfree(&g); }
}
/* turn taking (2026-12-28, owner: "make a sound come before it ... and when you're listening, so I don't overlap you"): wait until the ear says nobody is talking (at most 10 s: a television never stops), chime, speak, chime "your turn".
 * The two chimes are the house cues mic_done (I am about to speak) and mic_on (now you): CUE rows of ui_sounds.pdl, made once into <data>/cue_<name>.wav; a missing one is silence, never an error. */
static int someone_talks(const char *dd) { char p[PL]; long pid = 0; snprintf(p, sizeof p, "%.4000s/talking.txt", dd); FILE *f = fopen(p, "r"); if (!f) return 0; if (fscanf(f, "%ld", &pid) != 1) pid = 0; fclose(f); return pid > 1 && kill((pid_t)pid, 0) == 0; }
/* A pause between two sentences is not the end of a turn (owner 2026-12-28: "you interrupted me while I was talking"; it waited 0.6 s): the room must be still for 2.5 s, waited for up to 30 s. No ear running (talking.txt absent) = the short wait. */
static int wait_turn(const char *dd) {
    char p[PL]; snprintf(p, sizeof p, "%.4000s/ear.txt", dd); const char *q = getenv("VOICE_CALM"); int cq = q ? atoi(q) : 0, need = access(p, F_OK) == 0 ? (cq >= 6 && cq <= 100 ? cq : 25) : 6,   /* VOICE_CALM = tenths of a second of stillness: the quick helper answers after 1 s */
        calm = 0, talked = 0;
    for (int i = 0; i < 300 && calm < need; i++) { if (someone_talks(dd)) { calm = 0; talked = 1; } else calm++; if (calm < need) usleep(100000); }
    return talked;
}
static char g_file[600];      /* --file PATH: added to the chat row so a click on the line opens it; not spoken */
/* --answers EPOCH (2026-12-28, owner: "it should drop the old idea when you speak again"): the line answers what was heard up to EPOCH (the time in the newest heard.txt row the speaker had read). If a person has said something newer, or starts to talk while the voice waits for its turn, the line is dropped: no sound, no row in the chat, exit 7, and the speaker answers the newer words instead.
 * The chat row is written at the moment of speaking, not before, so the window never shows a line that was not said. */
static long g_answers; static const char *g_as;
static int newer_speech(const char *dd) {
    char p[PL], l[1200]; long e; int hit = 0; snprintf(p, sizeof p, "%.4000s/heard.txt", dd); FILE *f = fopen(p, "r"); if (!f) return 0;
    while (fgets(l, sizeof l, f)) { char *b = strchr(l, '|'); if (b && sscanf(l, "%ld", &e) == 1 && e > g_answers && strncmp(b + 1, "said-", 5)) hit = 1; }
    fclose(f); return hit;
}
static void print_newer(const char *dd) {      /* the dropped line's reason, for the speaker to answer at once (owner: "drop the old reply, but keep it if it is relevant and say it later") */
    char p[PL], l[1200]; long e; snprintf(p, sizeof p, "%.4000s/heard.txt", dd); printf("DROPPED: someone spoke since. Answer this first, then say the old line if it still matters:\n"); FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) { char *b = strchr(l, '|'); if (b && sscanf(l, "%ld", &e) == 1 && e > g_answers && strncmp(b + 1, "said-", 5)) printf("NEW|%s", l); }
    fclose(f);
}
static void say_row(const char *dd, const char *text) {      /* --as opus: one row for the chat history, in the file the ear writes */
    if (!g_as) return;
    char hp[PL], lk[PL]; snprintf(hp, sizeof hp, "%.4000s/heard.txt", dd); snprintf(lk, sizeof lk, "%.4000s/heard.lock", dd); int hl = open(lk, O_CREAT | O_RDWR | O_CLOEXEC, 0600); if (hl >= 0) flock(hl, LOCK_EX);
    FILE *hf = fopen(hp, "a"); if (hf) { fprintf(hf, "%ld|said-%.20s|%.1000s%s%.300s\n", (long)time(NULL), g_as, text, g_file[0] ? "  " : "", g_file); fclose(hf); }
    if (hl >= 0) close(hl);
}
static void chime(const char *dd, const char *player, const char *name) { char p[PL]; p[0] = 0; if (g_as) { snprintf(p, sizeof p, "%.4000s/cue_%s_%.20s.wav", dd, name, g_as); if (access(p, R_OK) != 0) p[0] = 0; }   /* a speaker may have its own cue (JB: zurg, a robot beep) */
    if (!p[0]) snprintf(p, sizeof p, "%.4000s/cue_%s.wav", dd, name);
    if (access(p, R_OK) != 0) return;
    char *a[] = { (char *)player, p, NULL };
    run_to(NULL, a);
}
/* --fast (2026-12-28, owner: "I expect feedback faster than this"): one copy of this program per sentence makes its sound at the same time (--out), and they are played in order, so the first words come after the first SENTENCE is made, not after the
 * whole text. The sounds are made BEFORE the speaker lock is taken and the lock is waited for (up to 90 s), so a second voice can get ready while the first is still talking. */
#define PARTS 4   /* 2026-12-29: 8 sentences made at once starved the voice server: long answers had silent holes and seemed cut off */
static int fast(const char *self, const char *text, const char *voice, const char *dd, const char *tts, const char *player, const char *remote, int local, int lead, int vol) {
    char part[PARTS][2100], w[PARTS][PL], mark[PL], lock[PL], led[PL], ls[16]; pid_t kid[PARTS]; int n = 0, i, bad = 0, lfd; const char *p = text, *tmp = getenv("TMPDIR"); if (!tmp) tmp = "/tmp";
    struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0);
    while (*p && n < PARTS) {
        size_t l = 0; while (p[l]) { l++; if (n < PARTS - 1 && l >= 12 && (p[l - 1] == '.' || p[l - 1] == '?' || p[l - 1] == '!') && p[l] == ' ') break; }
        snprintf(part[n], sizeof part[n], "%.*s", (int)(l < 2000 ? l : 2000), p); p += l; while (*p == ' ') p++; n++;
    }
    for (i = 0; i < n; i++) {
        snprintf(w[i], sizeof w[i], "%.1000s/sayf_%d_%d.wav", tmp, (int)getpid(), i); snprintf(ls, sizeof ls, "%d", i ? 1 : lead);       /* every sentence gets the 0.4 s tail: a Bluetooth speaker cut the last word */
        char *a[20]; int k = 0; a[k++] = (char *)self; a[k++] = "--text"; a[k++] = part[i]; a[k++] = "--voice"; a[k++] = (char *)voice; a[k++] = "--max-chars"; a[k++] = "2000"; a[k++] = "--lead-ms"; a[k++] = ls; a[k++] = "--data"; a[k++] = (char *)dd; a[k++] = "--out"; a[k++] = w[i];
        if (tts) { a[k++] = "--tts"; a[k++] = (char *)tts; }
        if (remote) { a[k++] = "--remote"; a[k++] = (char *)remote; } else if (local) a[k++] = "--local";
        a[k] = NULL; kid[i] = fork(); if (kid[i] == 0) { char rk[2] = { (char)(48 + i), 0 }; setenv("VOICE_RANK", rk, 1); int z = open("/dev/null", O_WRONLY); if (z >= 0) dup2(z, 1); execv(self, a); _exit(127); }
    }
    snprintf(lock, sizeof lock, "%.4000s/speaking.lock", dd); snprintf(mark, sizeof mark, "%.4000s/playing.txt", dd); snprintf(led, sizeof led, "%.4000s/ledger.txt", dd);
    /* JB 2026-12-30: a reply must not sit unseen behind the voice queue. After 8 seconds of waiting its chat row is written now; it is still spoken in its turn */
    int early = 0; lfd = open(lock, O_WRONLY | O_CREAT | O_CLOEXEC, 0600); for (i = 0; lfd >= 0 && flock(lfd, LOCK_EX | LOCK_NB) != 0 && i < 900; i++) { if (i == 80 && g_as && !early) { say_row(dd, text); early = 1; } usleep(100000); }
    int mine = lfd >= 0 && i < 900, shown = 0, rang = 0; long ms = 0;
    for (i = 0; i < n; i++) {
        int st = 1; pid_t got = kid[i] < 0 ? -1 : waitpid(kid[i], &st, WNOHANG);
        if (got == 0) { if (mine && i) unlink(mark); got = waitpid(kid[i], &st, 0); }   /* silent while the next sentence is still being made: do not say "talking" */
        if (got <= 0 || st != 0) { bad++; unlink(w[i]); continue; }
        if (!i) { clock_gettime(CLOCK_MONOTONIC, &t1); ms = (long)((t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000); }
        if (mine && !shown) {      /* the first piece that really plays, not piece 0: a failed first piece was heard without a chat row (JB 2026-12-29) */
            shown = 1;
            int talked = wait_turn(dd);
            if (g_answers && (talked || newer_speech(dd))) { for (int j = 0; j < n; j++) { if (j > i) waitpid(kid[j], &st, 0); unlink(w[j]); } FILE *f = fopen(led, "a"); if (f) { fprintf(f, "DROP | %ld | newer speech\n", (long)time(NULL)); fclose(f); } print_newer(dd); return 7; }
            if (!early) say_row(dd, text);
        }
        if (mine) { FILE *pm = fopen(mark, "w"); if (pm) { fprintf(pm, "%d\n", (int)getpid()); fclose(pm); } if (!rang) { rang = 1; chime(dd, player, "before"); } char vs[32]; snprintf(vs, sizeof vs, "--volume=%d", vol * 65536 / 100); char *a3[] = { (char *)player, vol == 100 ? w[i] : vs, vol == 100 ? NULL : w[i], NULL }; if (run_to(NULL, a3) != 0) bad++; }
        unlink(w[i]);
    }
    if (mine) { chime(dd, player, "your_turn"); unlink(mark); }
    { FILE *f = fopen(led, "a"); if (f) { fprintf(f, "SAY | %ld | %s | %zu | %ld | fast %d failed %d\n", (long)time(NULL), voice, strlen(text), ms, n, bad); fclose(f); } }
    if (!mine) return 4;
    printf("%s\n", text); return bad ? 1 : 0;
}
/* a name of speakers.pdl instead of a voice: its voice, depth and softness; any other word is a plain voice name as before */
static const char *speaker(const char *name) {
    static char v[64]; char p[PL], l[300], n[64], s[16]; int d; ssize_t k = readlink("/proc/self/exe", p, sizeof p - 40); if (k <= 0) return name;
    p[k] = 0; char *q = strrchr(p, '/'); if (!q) return name;
    strcpy(q, "/../../speakers.pdl"); FILE *f = fopen(p, "r"); if (!f) return name;
    /* EQ | name | low | mid | high (dB, -40..12) and LEVEL | name | dB (gain in the sound file). Name * = every voice without its own row; a default never
     * replaces what a named speaker already set (the --fast parts run this again with the plain voice name). */
    for (int pass = 0; pass < 2; pass++) {
        const char *want = pass ? name : "*";
        while (fgets(l, sizeof l, f)) { int lo, mid, hi; char e[48];
            if (sscanf(l, "EQ | %63s | %d | %d | %d", n, &lo, &mid, &hi) == 4 && !strcmp(n, want)) { snprintf(e, sizeof e, "%d %d %d", lo, mid, hi); setenv("VOICE_EQ", e, pass); }
            else if (sscanf(l, "LEVEL | %63s | %d", n, &lo) == 2 && !strcmp(n, want)) { snprintf(e, sizeof e, "%d", lo); setenv("VOICE_LEVEL", e, pass); }
        }
        rewind(f);
    }
    while (fgets(l, sizeof l, f)) if (sscanf(l, "SPEAKER | %63s | %63s | %d | %15s", n, v, &d, s) == 4 && !strcmp(n, name)) { fclose(f); char b[12]; snprintf(b, sizeof b, "%d", d); setenv("VOICE_DEEPER", b, 1); if (!strcmp(s, "soft")) setenv("VOICE_SOFT", "1", 1); else if (!strncmp(s, "airy", 4)) setenv("VOICE_AIRY", s + 4, 1); return v; }
    fclose(f); return name;
}
/* the owner's choice per voice, <data>/voice_volume.txt (written by voice_set): opus*, sonnet* rows; a missing file or row = opus 135, sonnet 75, not muted; any other voice name stays 100 */
static void voice_choice(const char *dd, const char *name, int *vol, int *mute) {
    const char *who; int v, mu = 0;
    if (!strcmp(name, "opus") || !strcmp(name, "opus-serious") || !strcmp(name, "opus-first")) { who = "opus"; v = 135; }
    else if (!strcmp(name, "sonnet") || !strcmp(name, "sonnet-first")) { who = "sonnet"; v = 75; }
    else return;
    char p[PL], l[128], mk[32]; snprintf(p, sizeof p, "%.4000s/voice_volume.txt", dd); snprintf(mk, sizeof mk, "%s_mute", who);
    size_t wl = strlen(who), ml = strlen(mk); FILE *f = fopen(p, "r");
    if (f) {
        while (fgets(l, sizeof l, f)) {
            if (!strncmp(l, who, wl) && l[wl] == '=') v = atoi(l + wl + 1);
            else if (!strncmp(l, mk, ml) && l[ml] == '=') mu = atoi(l + ml + 1) != 0;
        }
        fclose(f);
    }
    *vol = v < 10 ? 10 : v > 200 ? 200 : v; *mute = mu;
}
int main(int argc, char **argv) {
    const char *as = NULL;
    const char *text = NULL, *voice = "en-US-AnaNeural", *data = NULL, *tts = NULL, *player = "paplay", *remote = NULL, *outwav = NULL; int maxc = 300, lead = 600, no_remote = 0, quick = 0, vol = 100, vol_given = 0, file_vol = 100, muted = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--text") && i + 1 < argc) text = argv[++i];
        else if (!strcmp(argv[i], "--voice") && i + 1 < argc) voice = argv[++i];
        else if (!strcmp(argv[i], "--max-chars") && i + 1 < argc) maxc = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--lead-ms") && i + 1 < argc) lead = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--data") && i + 1 < argc) data = argv[++i];
        else if (!strcmp(argv[i], "--tts") && i + 1 < argc) tts = argv[++i];
        else if (!strcmp(argv[i], "--player") && i + 1 < argc) player = argv[++i];
        else if (!strcmp(argv[i], "--remote") && i + 1 < argc) remote = argv[++i];
        else if (!strcmp(argv[i], "--local")) no_remote = 1;
        else if (!strcmp(argv[i], "--volume") && i + 1 < argc) { vol = atoi(argv[++i]); vol_given = 1; }
        else if (!strcmp(argv[i], "--as") && i + 1 < argc) as = argv[++i];
        else if (!strcmp(argv[i], "--file") && i + 1 < argc) snprintf(g_file, sizeof g_file, "%s", argv[++i]);      /* shown in the chat row (clickable), never spoken (JB 2026-12-30) */
        else if (!strcmp(argv[i], "--deeper") && i + 1 < argc) setenv("VOICE_DEEPER", argv[++i], 1);      /* percent lower in pitch, same speed */
        else if (!strcmp(argv[i], "--answers") && i + 1 < argc) g_answers = atol(argv[++i]);
        else if (!strcmp(argv[i], "--soft")) setenv("VOICE_SOFT", "1", 1);      /* a little slower and less sharp (owner, for Sonnet, 2026-12-28); the copies of --fast inherit it */
        else if (!strcmp(argv[i], "--airy") && i + 1 < argc) setenv("VOICE_AIRY", argv[++i], 1);      /* 1 to 4: see airy_filter */
        else if (!strcmp(argv[i], "--fast")) quick = 1;
        else if (!strcmp(argv[i], "--out") && i + 1 < argc) outwav = argv[++i];
        else { fprintf(stderr, "usage: voice_say [--text \"...\"] [--voice NAME] [--max-chars N] [--lead-ms N] [--data DIR] [--tts <script>] [--player <program>] [--remote user@host | --local] [--as NAME] [--answers EPOCH] [--soft] [--airy 1|2|3] [--deeper PCT] [--fast [--volume PCT]] [--out made.wav]   (text on stdin when --text is not given)\n"); return 2; }
    }
    char dd[PL];
    if (data) snprintf(dd, sizeof dd, "%.4000s", data); else { const char *hm = getenv("HOME"); snprintf(dd, sizeof dd, "%.2000s/.local/share/house-listener", hm ? hm : "."); }
    if (!outwav && !vol_given) { voice_choice(dd, voice, &file_vol, &muted); vol = file_vol; }   /* while voice is still the speaker name */
    if (!outwav) voice = speaker(voice);
    if (maxc < 20 || maxc > 2000 || lead < 0 || lead > 5000) { fprintf(stderr, "voice_say: --max-chars 20..2000, --lead-ms 0..5000\n"); return 2; }
    static char in[16384], out[16384];
    if (text) snprintf(in, sizeof in, "%s", text); else { size_t n = fread(in, 1, sizeof in - 1, stdin); in[n] = 0; }
    size_t m = clean_text(in, out, sizeof out);
    m = shorten(out, m, (size_t)maxc);
    if (!m) { fprintf(stderr, "voice_say: nothing worth saying\n"); return 3; }
    char self[PL], lock[PL], ledger[PL], runner[PL], wav[PL], wav2[PL], lead_s[1000];
    ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1); if (n <= 0) return 1; self[n] = 0;
    snprintf(lock, sizeof lock, "%.4000s/speaking.lock", dd); snprintf(ledger, sizeof ledger, "%.4000s/ledger.txt", dd);
    if (tts) snprintf(runner, sizeof runner, "%.4000s", tts); else snprintf(runner, sizeof runner, "%.*s/../../../../@.apps/pet-trainer/ops/pet_tts_local.py", (int)(strrchr(self, '/') - self), self);
    if (as && !outwav) g_as = as;
    if (g_answers && !outwav && newer_speech(dd)) { print_newer(dd); return 7; }   /* before any work is done */
    if (muted) { say_row(dd, out); printf("%s\n", out); return 0; }   /* muted: the chat row only, no synthesis, no sound */
    if (!quick && !outwav) say_row(dd, out);
    { const char *st = getenv("TMPDIR"); if (!outwav) sweep(st ? st : "/tmp"); }
    if (quick && lead == 600) lead = 1000;                           /* and it needs longer to wake than 0.6 s */
    if (quick) return fast(self, out, voice, dd, tts, player, remote, no_remote, lead, vol);
    int lfd = open(lock, O_WRONLY | O_CREAT, 0600);
    if (!outwav && (lfd < 0 || flock(lfd, LOCK_EX | LOCK_NB) != 0)) { fprintf(stderr, "voice_say: someone is already speaking, skipped\n"); return 4; }
    const char *tmp = getenv("TMPDIR"); if (!tmp) tmp = "/tmp";
    snprintf(wav, sizeof wav, "%.1000s/say_%d.wav", tmp, (int)getpid()); snprintf(wav2, sizeof wav2, "%.1000s/say_%d_d.wav", tmp, (int)getpid());
    struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0);
    /* VOICE_KEEP=1: a short fixed line ("Here.") is made once and then played from <data>/said-cache at once (JB 2026-12-30: "should respond immediately").
     * Only lines up to 60 bytes, and only while the folder holds fewer than 200 of them. The name is a hash of voice, effects and words. */
    char kept[PL] = ""; const char *play = NULL; char wavx[PL] = ""; int via_remote = 0; long ms = 0;
    if (getenv("VOICE_KEEP") && !outwav && strlen(out) <= 60) {
        unsigned long long k = 1469598103934665603ULL;
        const char *part[] = { voice, getenv("VOICE_AIRY"), getenv("VOICE_DEEPER"), getenv("VOICE_SOFT"), getenv("VOICE_EQ"), getenv("VOICE_LEVEL"), out };
        for (int i = 0; i < 7; i++) { for (const unsigned char *c = (const unsigned char *)(part[i] ? part[i] : ""); *c; c++) { k ^= *c; k *= 1099511628211ULL; } k ^= 31; k *= 1099511628211ULL; }
        k ^= (unsigned long long)lead; k *= 1099511628211ULL;
        snprintf(kept, sizeof kept, "%.4000s/said-cache/%016llx.wav", dd, k);
        if (access(kept, R_OK) == 0) { play = kept; goto say_it; }
    }
    /* where to synthesize: --remote user@host, else the first line of <data>/remote_tts.txt, unless --local or --tts (a test stub) is given; a remote failure falls back to the local runner (one stderr line says so) */
    char rhost[256] = "", txt[PL]; int rc = -1;
    if (!no_remote && (remote || !tts)) { if (remote) snprintf(rhost, sizeof rhost, "%.255s", remote); else { char rp[PL]; snprintf(rp, sizeof rp, "%.4000s/remote_tts.txt", dd); FILE *rf = fopen(rp, "r"); if (rf) { if (fgets(rhost, sizeof rhost, rf)) rhost[strcspn(rhost, "\r\n")] = 0; fclose(rf); } } }
    if (rhost[0]) {
        snprintf(txt, sizeof txt, "%.1000s/say_%d.txt", tmp, (int)getpid());
        FILE *tf = fopen(txt, "w"); if (tf) { fputs(out, tf); fclose(tf); rc = remote_synth(rhost, voice, txt, wav); unlink(txt); }
        if (rc == 0 && access(wav, R_OK) == 0) via_remote = 1; else { fprintf(stderr, "voice_say: the remote voice on %s failed (%d), using the local runner\n", rhost, rc); unlink(wav); }
    }
    if (!via_remote && !strncmp(voice, "mac-", 4)) voice = "en-US-GuyNeural";              /* no Mac: the local runner knows only KMAP names */
    if (!via_remote) {
        char *a1[16]; int k = 0;
        a1[k++] = "nice"; a1[k++] = "-n"; a1[k++] = "15";
        size_t rl = strlen(runner); if (rl > 3 && !strcmp(runner + rl - 3, ".py")) a1[k++] = "python3";
        a1[k++] = runner; a1[k++] = "--voice"; a1[k++] = (char *)voice; a1[k++] = "--text"; a1[k++] = out; a1[k++] = "--write-media"; a1[k++] = wav; a1[k] = NULL;
        rc = run_to(NULL, a1);
        if (rc != 0 || access(wav, R_OK) != 0) { fprintf(stderr, "voice_say: the voice runner failed (%d); a voice name must be a KMAP row of voices.pdl\n", rc); unlink(wav); return 1; }
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    ms = (long)((t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000);
    play = wav; snprintf(wavx, sizeof wavx, "%.1000s/say_%d_x.wav", tmp, (int)getpid());
    if (voice_fx(voice, wav, wavx)) play = wavx;
    const char *ap = getenv("VOICE_AIRY"); const char *airy = airy_filter(ap ? atoi(ap) : 0);
    char eq[160] = ""; const char *es = getenv("VOICE_EQ"); int lo = 0, mid = 0, hi = 0;
    if (es && sscanf(es, "%d %d %d", &lo, &mid, &hi) == 3) {
        lo = lo < -40 ? -40 : lo > 12 ? 12 : lo; mid = mid < -40 ? -40 : mid > 12 ? 12 : mid; hi = hi < -40 ? -40 : hi > 12 ? 12 : hi;
        snprintf(eq, sizeof eq, ",bass=g=%d:f=200,equalizer=f=1100:t=o:w=%s:g=%d,treble=g=%d:f=4000", lo, mid <= -30 ? "2.5" : "1.6", mid, hi);
    }
    { const char *lv = getenv("VOICE_LEVEL"); int db = lv ? atoi(lv) : 0; db = db < -30 ? -30 : db > 6 ? 6 : db;
      if (db) { size_t at = strlen(eq); snprintf(eq + at, sizeof eq - at, ",volume=%ddB", db); } }
    if (lead > 0 || airy[0] || eq[0]) {
        char deep[120] = ""; const char *dp = getenv("VOICE_DEEPER"); int pct = dp ? atoi(dp) : 0;
        if (pct > 0 && pct <= 25) snprintf(deep, sizeof deep, "aresample=24000,asetrate=%d,aresample=24000,atempo=%.4f,", 240 * (100 - pct), 100.0 / (100 - pct));
        snprintf(lead_s, sizeof lead_s, "[0:a]%s%sadelay=%d|%d[a];aevalsrc=0:d=%s[s];[a][s]concat=n=2:v=0:a=1%s%s", deep, getenv("VOICE_SOFT") ? "atempo=0.94,treble=g=-5:f=4500,lowpass=f=8000," : "", lead, lead, airy[0] ? "1.0" : "0.4", airy, eq);   /* finite by construction: apad=pad_dur ran forever on some inputs and filled the disk (9.7 GB, 2026-12-28) */
        char *a2[] = { "ffmpeg", "-nostdin", "-loglevel", "error", "-y", "-i", (char *)play, "-filter_complex", lead_s, "-fs", "20000000", wav2, NULL };
        if (run_to("/dev/null", a2) == 0 && access(wav2, R_OK) == 0) play = wav2;
    }
    if (outwav) { char *mv[] = { "mv", "-f", (char *)play, (char *)outwav, NULL }; rc = run_to(NULL, mv); unlink(wav); unlink(wav2); unlink(wavx); return rc ? 1 : 0; }      /* made, not played */
    if (kept[0]) {                                                   /* keep this one for next time */
        char cdir[PL]; snprintf(cdir, sizeof cdir, "%.4000s/said-cache", dd); mkdir(cdir, 0700);
        int have = 0; DIR *cd = opendir(cdir); if (cd) { while (readdir(cd)) have++; closedir(cd); }
        if (have < 200) { char *cp[] = { "cp", "-f", (char *)play, kept, NULL }; run_to("/dev/null", cp); }
    }
say_it: ;
    char mark[PL]; snprintf(mark, sizeof mark, "%.4000s/playing.txt", dd); { FILE *pm = fopen(mark, "w"); if (pm) { fprintf(pm, "%d\n", (int)getpid()); fclose(pm); } }   /* the always-on ear closes while this names a living process */
    char vs[32]; snprintf(vs, sizeof vs, "--volume=%d", file_vol * 65536 / 100);
    char *a3[] = { (char *)player, file_vol == 100 ? (char *)play : vs, file_vol == 100 ? NULL : (char *)play, NULL };
    int rc_play = run_to(NULL, a3); unlink(mark);
    unlink(wav); unlink(wav2); unlink(wavx);
    FILE *f = fopen(ledger, "a"); if (f) { fprintf(f, "SAY | %ld | %s | %zu | %ld | %s\n", (long)time(NULL), voice, m, ms, via_remote ? "remote" : "local"); fclose(f); }
    if (rc_play != 0) { fprintf(stderr, "voice_say: the player failed (%d)\n", rc_play); return 1; }
    printf("%s\n", out);
    return 0;
}
