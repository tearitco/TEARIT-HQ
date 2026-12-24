/* voice_say - one spoken line, made off the window's thread: voice_say <package_dir> <house_root> <voice name> <label> <text> [speed= pitch= formant= bright= warm= vib_hz= vib_cents= breath= accent=]
 * 1. stand-in engine: @.apps/pet-trainer/ops/pet_tts_local.py (offline Kokoro; voice name -> Kokoro voice by the KMAP rows; speed -> --rate) writes a wav;
 * 2. our knobs: &.widgits/_shared-lib/ops/audio_fx (in-house C: speed, formant, pitch, vibrato, warm/bright shelves, breath; BOOK 19.audio/VOICE-FX.md); the accent goes to the engine (--accent) because it rewrites phonemes before speaking;
 * 3. plays it with paplay (one at a time: a lock), appends  SAY | ts | label | voice | speed | pitch_st | seconds-to-make | file  to state/ledger.txt, writes the wav path to state/last.txt.
  * 2026-12-23: env VOICE_SAY_WAIT=1 makes the play lock BLOCKING (speech QUEUES behind the line being played instead of being dropped; default unchanged: a busy lock drops the playback, the wav and the ledger row still exist); used by the huum people so a greeting and its answer both play.
 * A file is never overwritten: <label>.wav, then <label>_r2.wav ... Status lines (append-only) go to state/say.txt. Exit 0 = made, 1 = failed.
 * Docs: &.hq-apps/voice-fx/README.md; design BOOK 19.audio/. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <fcntl.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <dirent.h>
#define PL 4096
static char g_say[PL];
static void status(const char *m) { FILE *f = fopen(g_say, "a"); if (f) { fprintf(f, "%s\n", m); fclose(f); } }
static int run(char *const argv[], int timeout_s) {
    pid_t p = fork(); if (p < 0) return -1;
    if (p == 0) { int nul = open("/dev/null", O_RDWR); if (nul >= 0) { dup2(nul, 0); dup2(nul, 1); dup2(nul, 2); } execvp(argv[0], argv); _exit(127); }
    for (int t = 0; t < timeout_s * 5; t++) { int st; pid_t r = waitpid(p, &st, WNOHANG); if (r == p) return WIFEXITED(st) ? WEXITSTATUS(st) : -1; usleep(200000); }
    kill(p, SIGKILL); waitpid(p, NULL, 0); return -1;
}
/* REMOTE SYNTHESIS (2026-12-24, owner: "use whatever machine the other pets use for kokoro"; AGENTS.md: heavy work goes to debil): when <house>/&.hq-apps/voice-fx/remote.pdl has a row `REMOTE | user@host | timeout_s`, the plain-speed, plain-accent lines are made THERE by the house's own ~/house-tts/one_line.py (base64 text in, wav on stdout; the same path the presentations use) and only the light effects step runs here.
 * The Kokoro voice is the KMAP row of @.apps/pet-trainer/voices.pdl for the edge voice name (a name that is already a Kokoro name, e.g. af_heart, is used as is). Plain `ssh` with BatchMode: an unknown host key is a failure, never overridden. Any failure returns 0 and the caller makes the line locally as before. */
static int b64(const char *s, char *o, size_t on) { static const char T[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; size_t n = strlen(s), i, k = 0; for (i = 0; i < n; i += 3) { unsigned v = (unsigned char)s[i] << 16 | (i + 1 < n ? (unsigned char)s[i + 1] << 8 : 0) | (i + 2 < n ? (unsigned char)s[i + 2] : 0); if (k + 5 > on) return 0; o[k++] = T[v >> 18 & 63]; o[k++] = T[v >> 12 & 63]; o[k++] = i + 1 < n ? T[v >> 6 & 63] : '='; o[k++] = i + 2 < n ? T[v & 63] : '='; } o[k] = 0; return 1; }
static int remote_synth(const char *house, const char *voice, const char *text, const char *outwav) {
    char p[PL], ln[300], host[120] = "", kv[40] = "", lang[12] = "en-us"; int tmo = 60; FILE *f; struct stat st;
    snprintf(p, sizeof p, "%s/&.hq-apps/voice-fx/remote.pdl", house); if (!(f = fopen(p, "r"))) return 0;
    while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, "REMOTE |", 8)) { if (sscanf(ln + 8, " %119[^ |] | %d", host, &tmo) < 1) host[0] = 0; break; }
    fclose(f); if (!host[0] || strlen(text) > 240) return 0;
    snprintf(kv, sizeof kv, "%s", voice); snprintf(p, sizeof p, "%s/@.apps/pet-trainer/voices.pdl", house);
    if ((f = fopen(p, "r"))) { while (fgets(ln, sizeof ln, f)) { char e[60], k[40], l[12]; if (!strncmp(ln, "KMAP |", 6) && sscanf(ln + 6, " %59[^|] | %39[^|] | %11s", e, k, l) == 3) { char *t = e + strlen(e); while (t > e && t[-1] == ' ') *--t = 0; t = k + strlen(k); while (t > k && t[-1] == ' ') *--t = 0; if (!strcmp(e, voice)) { snprintf(kv, sizeof kv, "%s", k); snprintf(lang, sizeof lang, "%s", l); break; } } } fclose(f); }
    for (const char *c = kv; *c; c++) if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '_')) return 0;      /* only a plain Kokoro voice name goes into the remote command */
    for (const char *c = host; *c; c++) if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '@' || *c == '.' || *c == '-' || *c == '_')) return 0;
    { char e64[700], cmd[900]; if (!b64(text, e64, sizeof e64)) return 0; snprintf(cmd, sizeof cmd, "PYTHONPATH=$HOME/house-tts/lib python3 $HOME/house-tts/one_line.py %s %s 2 %s", e64, kv, !strcmp(lang, "en-gb") ? "en-gb" : "en-us");
      pid_t pid = fork(); if (pid < 0) return 0;
      if (pid == 0) { int o = open(outwav, O_WRONLY | O_CREAT | O_TRUNC, 0644), nul = open("/dev/null", O_RDWR); if (o < 0) _exit(127); dup2(nul, 0); dup2(o, 1); dup2(nul, 2); execlp("ssh", "ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=6", host, cmd, (char *)NULL); _exit(127); }
      for (int t = 0; t < tmo * 5; t++) { int s; pid_t r = waitpid(pid, &s, WNOHANG); if (r == pid) return WIFEXITED(s) && WEXITSTATUS(s) == 0 && !stat(outwav, &st) && st.st_size > 1000; usleep(200000); }
      kill(pid, SIGKILL); waitpid(pid, NULL, 0); unlink(outwav); return 0; }
}
int main(int argc, char **argv) {
    if (argc < 6) return 2; const char *pkg = argv[1], *house = argv[2], *voice = argv[3], *label = argv[4], *text = argv[5];      /* then key=value: speed pitch formant bright warm vib_hz vib_cents breath accent */
    snprintf(g_say, sizeof g_say, "%s/state/say.txt", pkg); char dir[PL]; snprintf(dir, sizeof dir, "%s/state/audio", pkg); mkdir(dir, 0755);
    time_t t0 = time(NULL); char out[PL], tmp[PL], msg[PL], tts[PL]; snprintf(out, sizeof out, "%s/%s.wav", dir, label); struct stat st;
    for (int r = 2; r < 100 && !stat(out, &st); r++) snprintf(out, sizeof out, "%s/%s_r%d.wav", dir, label, r);
    snprintf(tmp, sizeof tmp, "%s/tmp_%d.wav", dir, (int)getpid()); snprintf(tts, sizeof tts, "%s/@.apps/pet-trainer/ops/pet_tts_local.py", house);
    char accent[48] = "--accent=none", fxargs[10][48]; int nfx = 0, spd_ms = 0; (void)spd_ms; char speed[24] = "1.0", summary[300] = "";
    for (int i = 6; i < argc; i++) { if (!strncmp(argv[i], "accent=", 7)) snprintf(accent, sizeof accent, "--accent=%s", argv[i] + 7); else if (!strncmp(argv[i], "speed=", 6)) snprintf(speed, sizeof speed, "%s", argv[i] + 6); else if (nfx < 10) snprintf(fxargs[nfx++], 48, "%s", argv[i]); size_t l = strlen(summary); snprintf(summary + l, sizeof summary - l, "%s ", argv[i]); }
    /* THE VOICE CACHE (2026-12-24, owner: huum CPU was far above rmmc / rpg-pet / planet-charlie; Kokoro synthesis costs ~150 % of a core per line and the residents say lines from a FIXED pool): the finished wav is kept under state/cache/<hash>.wav, the hash of voice, text, speed, accent and every effect argument. A line that was spoken once is played from the cache: no model load, no synthesis, no effects. Cap: 400 files, the oldest are removed. */
    char ckey[PL] = "", cfile[PL] = ""; int cached = 0; { unsigned long long h = 1469598103934665603ULL; char kb[1600]; int kn = snprintf(kb, sizeof kb, "%s\x1f%s\x1f%s\x1f%s", voice, text, speed, accent); for (int i = 0; i < nfx && kn < (int)sizeof kb - 60; i++) kn += snprintf(kb + kn, sizeof kb - (size_t)kn, "\x1f%s", fxargs[i]); for (int i = 0; i < kn; i++) { h ^= (unsigned char)kb[i]; h *= 1099511628211ULL; }
      snprintf(ckey, sizeof ckey, "%s/state/cache", pkg); mkdir(ckey, 0755); snprintf(cfile, sizeof cfile, "%s/%016llx.wav", ckey, h); if (!stat(cfile, &st) && st.st_size > 100) cached = 1; }
    if (cached) { snprintf(out, sizeof out, "%s", cfile); snprintf(msg, sizeof msg, "cached: %s", label); status(msg); } else {
    snprintf(msg, sizeof msg, "making: %s", label); status(msg);
    char rate[24]; snprintf(rate, sizeof rate, "--rate=%+d%%", (int)((atof(speed) - 1.0) * 100.0 + (atof(speed) >= 1.0 ? 0.5 : -0.5)));
    int made = 0; if (!strcmp(accent, "--accent=none") && atof(speed) == 1.0) made = remote_synth(house, voice, text, tmp);      /* heavy work on the voice host when remote.pdl names one */
    if (made) status("made on the voice host"); else
    { char *a[] = { "nice", "-n", "10", tts, "--voice", (char *)voice, rate, "--pitch=+0Hz", "--no-fx", accent, "--text", (char *)text, "--write-media", tmp, NULL }; if (run(a, 90) != 0 || stat(tmp, &st) || st.st_size < 100) { unlink(tmp); status("failed: the voice engine made no sound (voice has no local Kokoro mapping?)"); return 1; } }
    { char fxb[PL]; snprintf(fxb, sizeof fxb, "%s/&.widgits/_shared-lib/ops/+x/audio_fx.+x", house); char *a[20]; int n = 0; a[n++] = fxb; a[n++] = tmp; a[n++] = out; for (int i = 0; i < nfx; i++) a[n++] = fxargs[i]; a[n] = NULL;
      if (run(a, 90) != 0 || stat(out, &st)) { unlink(tmp); status("failed: audio_fx (our own voice effects) step"); return 1; } }
    unlink(tmp);
    if (link(out, cfile) == 0) { DIR *cd = opendir(ckey); if (cd) { struct dirent *de; int cn = 0; char oldest[PL] = ""; time_t ot = 0; while ((de = readdir(cd))) { char pp[PL]; struct stat s2; if (de->d_name[0] == (char)46) continue; cn++; snprintf(pp, sizeof pp, "%s/%s", ckey, de->d_name); if (!stat(pp, &s2) && (!oldest[0] || s2.st_mtime < ot)) { ot = s2.st_mtime; snprintf(oldest, sizeof oldest, "%s", pp); } } closedir(cd); if (cn > 400 && oldest[0]) unlink(oldest); } }   /* keep the new wav in the cache (a hard link), at most 400 files */
    }
    { char lp[PL]; snprintf(lp, sizeof lp, "%s/state/ledger.txt", pkg); FILE *f = fopen(lp, "a"); if (f) { fprintf(f, "SAY | %ld | %s | %s | %s%s | %ld | %s\n", (long)t0, label, voice, summary, accent, (long)(time(NULL) - t0), out); fclose(f); } }
    { char lp[PL]; snprintf(lp, sizeof lp, "%s/state/last.txt", pkg); FILE *f = fopen(lp, "w"); if (f) { fprintf(f, "%s\n", out); fclose(f); } }
    snprintf(msg, sizeof msg, "done: %s in %ld s", out, (long)(time(NULL) - t0)); status(msg);
    { char lp[PL]; snprintf(lp, sizeof lp, "%s/state/play.lock", pkg); int fd = open(lp, O_CREAT | O_RDWR, 0644); const char *wait = getenv("VOICE_SAY_WAIT"); if (fd >= 0 && flock(fd, LOCK_EX | (wait && wait[0] == (char)49 ? 0 : LOCK_NB)) == 0) { char *a[] = { "nice", "-n", "10", "paplay", "--volume=32000", out, NULL }; run(a, 30); } }
    return 0;
}
