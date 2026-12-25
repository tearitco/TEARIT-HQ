/* huum_life_op - the CLOCK of the huum house (2026-12-23, owner: "add the clock"): the residents walk and talk by themselves, no player action needed.
 *
 *   huum_life_op <house> ensure <book> <page>   start the clock if the book is huum and the page is the Interior and a window shows it (the page_change hook row of rpg-edit-hq/board/page_hooks.pdl; returns at once)
 *   huum_life_op <house> run                    the clock itself (started by ensure through kh_spawn.sh, registered in the process registry): one tick every RULE life_tick_ms (default 1000) until nobody looks
 *   huum_life_op <house> once                   ONE tick now (what the clock does each time; the harness case and a human can call it)
 *   huum_life_op <house> stop                   end a running clock (SIGTERM to the pid in life.pid)
 *   huum_life_op <house> status                 `running pid=<n>` or `stopped`, the viewers, the last tick
 *
 * A TICK = people tick (huum_people_op: everybody takes a step, two people who just spoke stand and face each other for RULE talk_hold ticks) + chat tick (huum_chat_op: neighbours greet and answer, others mutter) +
 * the spoken lines (each SPEAK line goes to &.hq-apps/voice-fx voice_say, Kokoro, the pets' own voice path; one speaker process at a time, a line that comes while the previous is still speaking is only written, not spoken,
 * like the pets: a second speaker is dropped) + the CAPS (people.pdl or talk.pdl over 900000 bytes is ROTATED: archived as .arch<T>, a new ledger continues, the 3 newest archives kept; the voice folder keeps the 30
 * newest wavs and 200 log lines) + a NUDGE of every viewing window (one byte appended to its session's pieces/display/bv_screen_changed.txt: the engine redraws only when that marker grows).
 * VIEWERS: a window whose registry row #.desktop/livedesk_hq_windows_<pid>.txt names a live pid, whose environment PCHQ_PKG package shows map_id=huum desk_id=interior (<pkg>/pieces/world_01/state.txt). The clock ENDS after 5 checks (5 ticks) with no viewer,
 * when <desk>/life.stop exists, or on SIGTERM; it refuses to start twice (<desk>/life.pid, checked against /proc). A file <desk>/life.mute or the environment HUUM_NO_VOICE=1 silences the voices (the people still talk in the ledger).
 * Cost (measured, see the plan doc): one tick = two small ops and a few file reads; idle between ticks it sleeps.
  * CHAT: every line also goes to the editor sidebar chat (rpg-edit-hq/state/chat.txt, the pets own path), spoken or not.
 * Files: <desk> = <house>/@.apps/huum/huum-pchq/pieces/system/maps/huum/interior. Reads crowd.pdl (RULE life_tick_ms). Writes life.pid, life.status (one line, overwritten), the ops' own ledgers.
 * Exit 0 ok, 2 usage, 3 a required file or op missing, 4 refused (already running / nobody looking), 9 failure.
 * Build: gcc -std=gnu11 -Wall -Wextra -Wno-format-truncation -Wno-misleading-indentation -O2 -o +x/huum_life_op.+x huum_life_op.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <limits.h>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#define PL 4096
#define ROT 900000L
static char house[PL], desk[PL], ops[PL], vdir[PL];
static volatile sig_atomic_t g_stop = 0;
static pid_t speaker = 0; static time_t last_speak = 0; static int voice_gap = 45;      /* RULE voice_gap_s: at least this many seconds between two SPOKEN batches (Kokoro synthesis costs about 1.5 cores for a few seconds per line on this machine: measured 154% of a core when every line was spoken); the ledger still has every line */
static void on_term(int s) { (void)s; g_stop = 1; }

static long fsize(const char *p) { struct stat st; return stat(p, &st) == 0 ? (long)st.st_size : -1; }
/* reads a whole file; works for /proc files too (their size is 0, so read until EOF, not by size) */
static char *slurp(const char *p, long *n) {
    FILE *f = fopen(p, "rb"); char *b = NULL; size_t cap = 0, len = 0, r; if (!f) return NULL;
    for (;;) { if (len + 4097 > cap) { cap = cap ? cap * 2 : 8192; b = realloc(b, cap); if (!b) { fclose(f); return NULL; } } r = fread(b + len, 1, 4096, f); len += r; if (r < 4096) break; }
    fclose(f); b[len] = 0; if (n) *n = (long)len; return b;
}
static int alive(long pid) { char p[64]; snprintf(p, sizeof p, "/proc/%ld", pid); return pid > 0 && access(p, F_OK) == 0; }
/* run argv, capture stdout (up to cap-1 bytes) into out; returns the exit status or -1 */
static int run_cap(char *const argv[], char *out, size_t cap) {
    int pf[2]; pid_t p; size_t n = 0; int st;
    if (out) out[0] = 0;
    if (pipe(pf) != 0) return -1;
    p = fork(); if (p < 0) { close(pf[0]); close(pf[1]); return -1; }
    if (p == 0) { int nul = open("/dev/null", O_RDWR); dup2(pf[1], 1); if (nul >= 0) { dup2(nul, 0); dup2(nul, 2); } close(pf[0]); close(pf[1]); execv(argv[0], argv); _exit(127); }
    close(pf[1]);
    for (;;) { char tmp[1024]; ssize_t r = read(pf[0], tmp, sizeof tmp); if (r <= 0) break; if (out && n + (size_t)r < cap) { memcpy(out + n, tmp, (size_t)r); n += (size_t)r; } }
    close(pf[0]); if (out) out[n] = 0;
    if (waitpid(p, &st, 0) < 0) return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static void paths(const char *h) {
    snprintf(house, sizeof house, "%s", h); snprintf(desk, sizeof desk, "%s/@.apps/huum/huum-pchq/pieces/system/maps/huum/interior", h);
    snprintf(ops, sizeof ops, "%s/@.apps/huum/ops/+x", h); snprintf(vdir, sizeof vdir, "%s/#.desktop/huum_voice", h);
}
/* ---- who is looking: package dirs of live windows that show the huum interior (up to 8) ---- */
/* g_hidden: huum windows that are MINIMIZED (their registry row says minimized=1). A minimized window is NOT a viewer: no tick, no redraw nudge, no voice (2026-12-24, owner: a huum window kept the machine busy and slowed his keyboard; other books stop when minimized). The clock idles (a cheap 2 s poll) instead of ending, because the restart hook only fires on a page change. */
static int g_hidden;
static int viewers(char pk[][PL], int max) {
    char dd[PL]; DIR *d; struct dirent *de; int n = 0; g_hidden = 0; snprintf(dd, sizeof dd, "%s/#.desktop", house);
    if (!(d = opendir(dd))) return 0;
    while ((de = readdir(d)) && n < max) {
        char rp[PL], *row, *q; long pid, len; char ep[64], *env, *e; size_t i; int minz;
        if (strncmp(de->d_name, "livedesk_hq_windows_", 20)) continue; if (!strstr(de->d_name, ".txt") || strstr(de->d_name, ".tmp")) continue;
        snprintf(rp, sizeof rp, "%s/%s", dd, de->d_name); if (!(row = slurp(rp, &len))) continue;
        q = strstr(row, "pid="); pid = q ? atol(q + 4) : 0; minz = strstr(row, "minimized=1") != NULL; free(row); if (!alive(pid)) continue;
        snprintf(ep, sizeof ep, "/proc/%ld/environ", pid); if (!(env = slurp(ep, &len))) continue;
        for (i = 0; i < (size_t)len; i += strlen(env + i) + 1) if (!strncmp(env + i, "PCHQ_PKG=", 9)) {
            char sp[PL], *st; long sl; snprintf(sp, sizeof sp, "%s/pieces/world_01/state.txt", env + i + 9);
            if ((st = slurp(sp, &sl))) { if (strstr(st, "map_id=huum") && strstr(st, "desk_id=interior\n")) { if (minz) { g_hidden++; } else { snprintf(pk[n], PL, "%s", env + i + 9); n++; } } free(st); }
            break;
        }
        (void)e; free(env);
    }
    closedir(d); return n;
}
/* the engine session of a package: <pkg>/board/state/ui.txt (an extra window) or <pkg>/../board/state/ui.txt (the first window), key bv_session= */
static int session_of(const char *pkg, char *out, size_t cap) {
    char p[PL], *b; char *q; const char *tries[2] = { "%s/board/state/ui.txt", "%s/../board/state/ui.txt" }; int k;
    for (k = 0; k < 2; k++) { snprintf(p, sizeof p, tries[k], pkg); if ((b = slurp(p, NULL))) { q = strstr(b, "bv_session="); if (q) { size_t l = strcspn(q + 11, "\r\n"); if (l && l < cap) { memcpy(out, q + 11, l); out[l] = 0; free(b); return 1; } } free(b); } }
    return 0;
}
static void nudge(const char *pkg) {
    char se[PL], mk[PL]; if (!session_of(pkg, se, sizeof se)) return;
    snprintf(mk, sizeof mk, "%s/pieces/display/bv_screen_changed.txt", se);
    if (fsize(mk) >= 0 && fsize(mk) < 65536) { FILE *f = fopen(mk, "a"); if (f) { fputs("l\n", f); fclose(f); } }
}
/* ---- voice caps ---- */
static void trim_log(const char *p) {
    long n; char *b = slurp(p, &n), *s; int lines = 0, skip; if (!b) return; for (s = b; *s; s++) if (*s == '\n') lines++;
    if (lines > 400) { skip = lines - 200; s = b; while (skip > 0 && *s) { if (*s == '\n') skip--; s++; } { char t[PL + 8]; FILE *f; snprintf(t, sizeof t, "%s.cut", p); if ((f = fopen(t, "w"))) { fputs(s, f); if (fclose(f) == 0) rename(t, p); } } }
    free(b);
}
static void cap_voice(void) {
    char ad[PL]; DIR *d; struct dirent *de; static char nm[256][160]; static long mt[256]; int n = 0, i, j;
    snprintf(ad, sizeof ad, "%s/state/audio", vdir); if ((d = opendir(ad))) {
        while ((de = readdir(d)) && n < 256) if (strstr(de->d_name, ".wav")) { struct stat st; char fp[PL]; snprintf(fp, sizeof fp, "%s/%s", ad, de->d_name); if (stat(fp, &st) == 0) { snprintf(nm[n], sizeof nm[n], "%s", de->d_name); mt[n] = (long)st.st_mtime; n++; } }
        closedir(d);
        for (i = 0; i < n - 30; i++) { int o = -1; for (j = 0; j < n; j++) if (mt[j] >= 0 && (o < 0 || mt[j] < mt[o])) o = j; if (o < 0) break; { char fp[PL]; snprintf(fp, sizeof fp, "%s/%s", ad, nm[o]); remove(fp); } mt[o] = -1; }
    }
    { char p[PL]; snprintf(p, sizeof p, "%s/state/ledger.txt", vdir); trim_log(p); snprintf(p, sizeof p, "%s/state/say.txt", vdir); trim_log(p); }
}
/* speak the SPEAK lines of one chat tick, in order, in ONE child process; skipped when the previous child still speaks (a second speaker is dropped) */
static void speak(const char *out) {
    char vs[PL], mute[PL]; char *copy, *line, *sp; int n = 0; static char voice[8][96], label[8][48], text[8][512];
    if (speaker > 0) { int st; if (waitpid(speaker, &st, WNOHANG) == 0) return; speaker = 0; }
    if (getenv("HUUM_NO_VOICE") && getenv("HUUM_NO_VOICE")[0] == (char)49) return;
    { char sp[PL]; char *sb; snprintf(sp, sizeof sp, "%s/life.spoke", desk); if ((sb = slurp(sp, NULL))) { last_speak = (time_t)atol(sb); free(sb); } }      /* the time of the last SPOKEN batch is a file (a restarted clock keeps the gap) */
    if (last_speak != 0 && time(NULL) - last_speak < voice_gap) return;
    snprintf(mute, sizeof mute, "%s/life.mute", desk); if (access(mute, F_OK) == 0) return;
    snprintf(vs, sizeof vs, "%s/&.hq-apps/voice-fx/ops/+x/voice_say.+x", house); if (access(vs, X_OK) != 0) return;
    copy = strdup(out); if (!copy) return;
    for (line = strtok_r(copy, "\n", &sp); line && n < 2; line = strtok_r(NULL, "\n", &sp)) {      /* SPEAK | n | voice | name | text */
        char *f[6]; int k = 0; char *p = line; f[k++] = p; while (*p && k < 5) { if (*p == '|') { *p = 0; f[k++] = p + 1; } p++; }
        if (k < 5 || strncmp(f[0], "SPEAK", 5)) continue;
        for (int i = 1; i < 5; i++) { while (*f[i] == ' ') f[i]++; size_t l = strlen(f[i]); while (l && f[i][l - 1] == ' ') f[i][--l] = 0; }
        snprintf(label[n], sizeof label[n], "huum_say_%s", f[1]); snprintf(voice[n], sizeof voice[n], "%s", f[2]); snprintf(text[n], sizeof text[n], "%s", f[4]); n++;
    }
    free(copy); if (n == 0) return;
    { char ad[PL]; snprintf(ad, sizeof ad, "%s/state/audio", vdir); char mk[PL]; snprintf(mk, sizeof mk, "%s/state", vdir); mkdir(vdir, 0755); mkdir(mk, 0755); mkdir(ad, 0755); cap_voice(); }
    last_speak = time(NULL); { char sp[PL]; FILE *sf; snprintf(sp, sizeof sp, "%s/life.spoke", desk); if ((sf = fopen(sp, "w"))) { fprintf(sf, "%ld\n", (long)last_speak); fclose(sf); } }
    speaker = fork(); if (speaker < 0) { speaker = 0; return; }
    if (speaker == 0) { int nul = open("/dev/null", O_RDWR); if (nul >= 0) { dup2(nul, 0); dup2(nul, 1); dup2(nul, 2); } setenv("VOICE_SAY_WAIT", "1", 1);
        for (int i = 0; i < n; i++) { pid_t c = fork(); if (c == 0) { execl(vs, vs, vdir, house, voice[i], label[i], text[i], (char *)NULL); _exit(127); } if (c > 0) { int st; waitpid(c, &st, 0); } }
        _exit(0); }
}
/* SIDEBAR CHAT (owner 2026-12-23: "does it not show up in the sidebar chat? do what the pal kokoro does and reuse"): the pets' `say` (petslike_core.c:748) appends `name: text` to the editor's chat.txt and trims it past ~24 KB to the newest ~8 KB; the residents do the SAME, for EVERY line (the voice is throttled, the chat is not).
 * File: <house>/@.apps/rpg-edit-hq/state/chat.txt (the file the editor's Chat tab, mode `edit`, shows). It is shared by every editor window, like the pets' chat. The trim writes a pid-named tmp then renames (a kill never leaves half a log). */
static void sidebar_chat(const char *out) {
    char cp[PL], *copy, *line, *sp; FILE *f; long sz;
    snprintf(cp, sizeof cp, "%s/@.apps/rpg-edit-hq/state/chat.txt", house); if (access(cp, F_OK) != 0) return;      /* no editor state: nothing to show it in */
    if (!(copy = strdup(out))) return;
    if ((f = fopen(cp, "a"))) {
        for (line = strtok_r(copy, "\n", &sp); line; line = strtok_r(NULL, "\n", &sp)) {      /* SPEAK | n | voice | name | text */
            char *fl[6]; int k = 0; char *p = line; fl[k++] = p; while (*p && k < 5) { if (*p == '|') { *p = 0; fl[k++] = p + 1; } p++; }
            if (k < 5 || strncmp(fl[0], "SPEAK", 5)) continue;
            for (int i = 3; i < 5; i++) { while (*fl[i] == ' ') fl[i]++; size_t l = strlen(fl[i]); while (l && fl[i][l - 1] == ' ') fl[i][--l] = 0; }
            fprintf(f, "%s: %.240s\n", fl[3], fl[4]);
        }
        fclose(f);
    }
    free(copy);
    if ((sz = fsize(cp)) >= 24000) {
        long n; char *b = slurp(cp, &n), *s; char tmp[PL + 24];
        if (b && n > 8000) { s = b + (n - 8000); { char *nl = strchr(s, '\n'); if (nl) s = nl + 1; } snprintf(tmp, sizeof tmp, "%s.%ld.new", cp, (long)getpid());
            if ((f = fopen(tmp, "w"))) { fputs(s, f); if (fclose(f) == 0) rename(tmp, cp); else remove(tmp); } }
        free(b);
    }
}
static int g_ticks_done = 0;
static int one_tick(int nview, char pk[][PL]) {
    char pe[PL], ce[PL], buf[16384]; char *a1[4], *a2[4]; int rc, i;
    snprintf(pe, sizeof pe, "%s/huum_people_op.+x", ops); snprintf(ce, sizeof ce, "%s/huum_chat_op.+x", ops);
    if (access(pe, X_OK) || access(ce, X_OK)) { fprintf(stderr, "huum_life_op: %s or %s is not built\n", pe, ce); return 3; }
    { char pp[PL], tp[PL]; snprintf(pp, sizeof pp, "%s/people.pdl", desk); snprintf(tp, sizeof tp, "%s/talk.pdl", desk);
      if (fsize(pp) > ROT) { char *r[4] = { pe, desk, "rotate", NULL }; run_cap(r, NULL, 0); }
      if (fsize(tp) > ROT) { char *r[4] = { ce, desk, "rotate", NULL }; run_cap(r, NULL, 0); } }
    a1[0] = pe; a1[1] = desk; a1[2] = "tick"; a1[3] = NULL; rc = run_cap(a1, NULL, 0); if (rc != 0) { fprintf(stderr, "huum_life_op: people tick failed (%d)\n", rc); return 9; }
    a2[0] = ce; a2[1] = desk; a2[2] = "tick"; a2[3] = NULL; rc = run_cap(a2, buf, sizeof buf); if (rc != 0) { fprintf(stderr, "huum_life_op: chat tick failed (%d)\n", rc); return 9; }
    sidebar_chat(buf);
    speak(buf);
    for (i = 0; i < nview; i++) nudge(pk[i]);
    g_ticks_done++; return 0;
}
static int tick_ms(void) {      /* also reads RULE voice_gap_s (the name says ms: one parse of crowd.pdl for both) */
    char p[PL], *b, *s; int ms = 1000; snprintf(p, sizeof p, "%s/crowd.pdl", desk); if (!(b = slurp(p, NULL))) return ms;
    s = strstr(b, "life_tick_ms"); if (s && (s = strchr(s, (char)124))) { int v = atoi(s + 1); if (v >= 200 && v <= 10000) ms = v; }
    s = strstr(b, "voice_gap_s"); if (s && (s = strchr(s, (char)124))) { int v = atoi(s + 1); if (v >= 0 && v <= 600) voice_gap = v; }
    free(b); return ms;
}
static long read_pid(void) { char p[PL], *b; long v = 0; snprintf(p, sizeof p, "%s/life.pid", desk); if ((b = slurp(p, NULL))) { v = atol(b); free(b); } return v; }
static int is_clock(long pid) { char p[64], *b; int ok = 0; long n; snprintf(p, sizeof p, "/proc/%ld/cmdline", pid); if ((b = slurp(p, &n))) { for (long i = 0; i < n; i++) if (!b[i]) b[i] = ' '; ok = strstr(b, "huum_life_op") != NULL && strstr(b, " run") != NULL; free(b); } return ok; }

int main(int argc, char **argv) {
    char pk[8][PL]; int nview;
    if (argc < 3) { fputs("usage: huum_life_op <house> ensure <book> <page> | run | once | stop | status\n", stderr); return 2; }
    paths(argv[1]);
    if (!strcmp(argv[2], "status")) { long pid = read_pid(); nview = viewers(pk, 8); if (pid > 0 && alive(pid) && is_clock(pid)) printf("running pid=%ld viewers=%d\n", pid, nview); else printf("stopped viewers=%d\n", nview); return 0; }
    if (!strcmp(argv[2], "stop")) { long pid = read_pid(); if (pid > 0 && alive(pid) && is_clock(pid)) { kill((pid_t)pid, SIGTERM); printf("stopped pid=%ld\n", pid); } else printf("not running\n"); return 0; }
    if (!strcmp(argv[2], "once")) { nview = viewers(pk, 8); int r = one_tick(nview, pk); if (r == 0) printf("life tick done viewers=%d\n", nview); return r; }
    if (!strcmp(argv[2], "ensure")) {
        char ks[PL], pp[PL]; long pid = read_pid(); pid_t c;
        if (argc < 5 || strcmp(argv[3], "huum") || strncmp(argv[4], "Interior", 8)) return 0;      /* only the huum Interior page runs the clock */
        if (pid > 0 && alive(pid) && is_clock(pid)) { printf("already running pid=%ld\n", pid); return 0; }
        snprintf(pp, sizeof pp, "%s/people.pdl", desk); if (access(pp, F_OK) != 0) { fputs("huum_life_op: no people.pdl yet (run huum_people_op init)\n", stderr); return 3; }
        nview = viewers(pk, 8); if (nview == 0) { fputs("huum_life_op: no window shows the huum interior (yet)\n", stderr); return 4; }
        snprintf(ks, sizeof ks, "%s/&.widgits/_shared-lib/kh_spawn.sh", house); if (access(ks, R_OK) != 0) { fputs("huum_life_op: kh_spawn.sh missing\n", stderr); return 3; }
        c = fork(); if (c < 0) return 9;
        if (c == 0) { int nul = open("/dev/null", O_RDWR); if (nul >= 0) { dup2(nul, 0); dup2(nul, 1); dup2(nul, 2); } setenv("KH_ROLE", "clock", 1); setenv("KH_APP", "huum", 1); setenv("KH_LIFETIME", "keep", 1);
            { char self[PL]; ssize_t l = readlink("/proc/self/exe", self, sizeof self - 1); if (l <= 0) _exit(127); self[l] = 0;
              execl("/bin/sh", "sh", ks, house, "0", "huum_life", "--", self, house, "run", (char *)NULL); } _exit(127); }
        { int st; waitpid(c, &st, 0); } printf("started\n"); return 0;
    }
    if (!strcmp(argv[2], "run")) {
        long pid = read_pid(); char pf[PL]; int idle = 0, ms, fails = 0; struct timespec ts;
        if (pid > 0 && pid != (long)getpid() && alive(pid) && is_clock(pid)) { fprintf(stderr, "huum_life_op: already running (pid %ld)\n", pid); return 4; }
        signal(SIGTERM, on_term); signal(SIGINT, on_term); signal(SIGCHLD, SIG_DFL);
        if (nice(15) < 0) { /* best effort: everything the clock starts runs at low priority so a browser is never slowed by the house */ }
        snprintf(pf, sizeof pf, "%s/life.pid", desk); { FILE *f = fopen(pf, "w"); if (f) { fprintf(f, "%ld\n", (long)getpid()); fclose(f); } }
        ms = tick_ms();
        while (!g_stop) {
            char sf[PL]; snprintf(sf, sizeof sf, "%s/life.stop", desk); if (access(sf, F_OK) == 0) { remove(sf); break; }
            nview = viewers(pk, 8);
            if (nview == 0 && g_hidden > 0) { idle = 0; { struct timespec hs = { 2, 0 }; nanosleep(&hs, NULL); } continue; }   /* only minimized huum windows: wait, do not tick */
            if (nview == 0) { if (++idle >= 5) break; } else idle = 0;
            if (nview > 0) { if (one_tick(nview, pk) != 0) { if (++fails >= 5) break; } else fails = 0; }
            { char st[PL]; FILE *f; snprintf(st, sizeof st, "%s/life.status", desk); if ((f = fopen(st, "w"))) { fprintf(f, "pid=%ld ticks=%d viewers=%d\n", (long)getpid(), g_ticks_done, nview); fclose(f); } }
            ts.tv_sec = ms / 1000; ts.tv_nsec = (long)(ms % 1000) * 1000000L; nanosleep(&ts, NULL);
        }
        if (read_pid() == (long)getpid()) remove(pf); return 0;
    }
    fputs("usage: huum_life_op <house> ensure <book> <page> | run | once | stop | status\n", stderr); return 2;
}
