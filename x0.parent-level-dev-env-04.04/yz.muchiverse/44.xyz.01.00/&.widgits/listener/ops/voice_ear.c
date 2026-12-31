/* voice_ear - the always-on ear behind the voice light window (2026-12-28; owner: "a special signal on screen when im talking", "always on listening ... at least while were working").
 *   voice_ear open              open the light window (&.hq-apps/voice-light); its <module> runs `voice_ear run`, so the microphone is on exactly while that window is on screen
 *   voice_ear run [--ui F] [--data DIR] [--wake F] [--hear PROG] [--file in.wav] [--mic-level N]
 *   voice_ear pick ID           show the session that began at ID in the window (0 = the newest); what a click in the side panel runs
 *   voice_ear toggle s|o|c     collapse or bring back the sessions, org or chat panel
 * Reads the microphone in 100 ms chunks. Speech (louder than the room by 9 dB for 2 chunks) lights the window with a bar that follows the level; after 700 ms of quiet or 14 s the piece is cleaned (high-pass, gain), turned into text HERE by `hear`
 * (whisper) and its audio deleted. One row per piece in <data>/heard.txt, newest last, at most 200 rows: `<epoch>|<who>|<text>`, who = the name from wake.pdl that was spoken, `reply` when it started within 12 s after a house voice ended, `-` for
 * anything else. Nothing is sent anywhere: an agent that watches the file acts on named rows only. While a house voice plays (<data>/playing.txt, written by voice_say) the ear is closed, so it never hears itself.
 * One ear at a time (lock on <data>/ear.txt, which holds its pid). The microphone level is lowered while it runs and put back at the end. --file streams a file instead (tests, no microphone). Exit 0 ended, 1 failed, 2 usage, 4 already running. */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <math.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/file.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "../../_shared-lib/audio_dsp.c"
#define PL 4096
#define SR 16000
#define CH 1600
#define MAXC 140                 /* 14 s in chunks */
static int g_remote = 1;                 /* 0 with --hear or --file: tests stay on this machine */
static volatile sig_atomic_t g_end;
static void on_end(int s) { (void)s; g_end = 1; }
static int run_to(const char *out, char *const av[]) {
    pid_t p = fork(); int st;
    if (p < 0) return -1;
    if (p == 0) { int n = open("/dev/null", O_RDWR), fd = out ? open(out, O_WRONLY | O_CREAT | O_TRUNC, 0600) : n; if (n >= 0) { dup2(n, 0); dup2(n, 2); } if (fd >= 0) dup2(fd, 1); execvp(av[0], av); _exit(127); }
    while (waitpid(p, &st, 0) < 0) if (!g_end) return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
#include "../../_shared-lib/khtpm_datetime.h"
#include "mic_level.c"
static char g_data[PL], g_ui[PL], g_wake[PL], g_hear[PL], g_house[PL], g_last[200] = "say Claude or Emma, then talk";
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec / 1e9; }
/* The top bar's pages (&.hq-apps/voice-light/topbar.pdl): BOOK | id | label and PAGE | book id | page id | flag. The flag "fresh" (JB 2026-12-31) marks a page not started yet: no chat, Q0,
 * idle desks, and nothing typed or heard is written from it. The page open is the one named in <ui folder>/page.txt (written by `voice_ear page ID`), else the first PAGE row. */
static void topbar_path(char *out, size_t cap) { snprintf(out, cap, "%.3000s/&.hq-apps/voice-light/topbar.pdl", g_house); }
static void page_path(char *out, size_t cap) { snprintf(out, cap, "%s", g_ui); char *q = strrchr(out, '/'); if (q) snprintf(q + 1, cap - (size_t)(q + 1 - out), "page.txt"); }
static int pdl_fields(const char *l, char f[][64], int max) {       /* the '|' fields of one row, trimmed; returns how many */
    int n = 0; const char *p = l;
    while (n < max) { const char *q = strchr(p, '|'); size_t k = q ? (size_t)(q - p) : strlen(p); while (k && isspace((unsigned char)*p)) { p++; k--; } while (k && isspace((unsigned char)p[k - 1])) k--; if (k > 63) k = 63; memcpy(f[n], p, k); f[n][k] = 0; n++; if (!q) break; p = q + 1; }
    return n;
}
static void page_open(char *book, size_t bc, char *page, size_t pc, int *fresh) {
    char t[PL + 64], l[300], f[8][64], want[64] = ""; FILE *g; int first = 1; book[0] = page[0] = 0; *fresh = 0;
    page_path(t, sizeof t); if ((g = fopen(t, "r"))) { if (fgets(want, sizeof want, g)) want[strcspn(want, "\r\n")] = 0; fclose(g); }
    topbar_path(t, sizeof t); if (!(g = fopen(t, "r"))) return;
    while (fgets(l, sizeof l, g)) if (pdl_fields(l, f, 8) >= 2 && !strcmp(f[0], "BOOK")) { snprintf(book, bc, "%s", f[1]); break; }
    rewind(g);
    while (fgets(l, sizeof l, g)) if (pdl_fields(l, f, 8) >= 3 && !strcmp(f[0], "PAGE") && !strcmp(f[1], book)) {
        if (first || (want[0] && !strcmp(f[2], want))) { snprintf(page, pc, "%s", f[2]); *fresh = pdl_fields(l, f, 8) >= 4 && !strcmp(f[3], "fresh"); }
        if (!first && want[0] && !strcmp(f[2], want)) break;
        first = 0;
    }
    fclose(g);
}
static int page_is_fresh(void) { char b[64], n[64]; int f = 0; page_open(b, sizeof b, n, sizeof n, &f); return f; }
/* `voice_ear page ID` (the top bar's page list): the page is remembered in <ui folder>/page.txt. An ID that is not a PAGE row of the open book is refused (1). */
static int page_set(const char *id) {
    char b[64], n[64], t[PL + 64], l[300], f[8][64], tmp[PL + 80]; int fresh = 0, ok = 0; FILE *g, *w;
    page_open(b, sizeof b, n, sizeof n, &fresh); topbar_path(t, sizeof t); if (!(g = fopen(t, "r"))) return 1;
    while (fgets(l, sizeof l, g)) if (pdl_fields(l, f, 8) >= 3 && !strcmp(f[0], "PAGE") && !strcmp(f[1], b) && !strcmp(f[2], id)) ok = 1;
    fclose(g); if (!ok) return 1;
    page_path(t, sizeof t); snprintf(tmp, sizeof tmp, "%s.%d", t, (int)getpid()); if (!(w = fopen(tmp, "w"))) return 1;
    fprintf(w, "%s\n", id); if (fclose(w) || rename(tmp, t)) { unlink(tmp); return 1; }
    return 0;
}
#include "office.c"
/* The three panels (SESSIONS, ORG, CHAT) collapse one by one to the bottom bar. <ui folder>/panels.txt holds which are OPEN, three digits (sessions, org, chat); no file = all open.
 * It outlives the window, so the choice survives a redraw and a reopen. */
static void panels_path(char *out, size_t cap) { snprintf(out, cap, "%s", g_ui); char *q = strrchr(out, '/'); if (q) snprintf(q + 1, cap - (size_t)(q + 1 - out), "panels.txt"); }
static void panels_read(int on[3]) {
    char p[PL + 40], s[8] = ""; panels_path(p, sizeof p); FILE *f = fopen(p, "r"); on[0] = on[1] = on[2] = 1;
    if (!f) return;
    if (fgets(s, sizeof s, f)) for (int i = 0; i < 3 && (s[i] == '0' || s[i] == '1'); i++) on[i] = s[i] == '1';
    fclose(f);
}
/* `voice_ear toggle s|o|c`: a panel's own "_" button or its button in the bottom bar */
static int toggle(char which) {
    if (which == 'r') return of_review_toggle();      /* the board: office or a page of reviews */
    int on[3], i = which == 's' ? 0 : which == 'o' ? 1 : which == 'c' ? 2 : -1; if (i < 0) return 2;
    char p[PL + 40], tmp[PL + 56]; panels_read(on); on[i] = !on[i]; panels_path(p, sizeof p); snprintf(tmp, sizeof tmp, "%s.%d", p, (int)getpid());
    FILE *f = fopen(tmp, "w"); if (!f) return 1;
    fprintf(f, "%d%d%d\n", on[0], on[1], on[2]); fclose(f); if (rename(tmp, p)) { unlink(tmp); return 1; }
    return 0;
}
/* what the window needs: which panels exist, and the size class of the window (voice-light.css): it is as wide as what is open and, with all three closed, only the top bar and the bottom bar */
static void panels(char *b, size_t cap, size_t off) {
    int on[3]; panels_read(on); int s = on[0], o = on[1], c = on[2];
    const char *win = !s && !o && !c ? "w-bars" : o && c ? (s ? "w-full" : "w-nosess") : "w-small";
    const char *rail = !s ? "rail-off" : !o && !c ? "rail-all" : "rail-on";       /* sessions alone: it takes the whole width */
    if (off < cap) snprintf(b + off, cap - off, "win_cls=%s\nrail_cls=%s\np_s=%d\np_o=%d\np_oc=%d\np_lc=%d\ntg_s=%s SESSIONS\ntg_o=%s ORG\ntg_c=%s CHAT\ntc_s=%s\ntc_o=%s\ntc_c=%s\np_nc=%d\n",
        win, rail, s, o, o && c, !o && c, s ? "_" : "+", o ? "_" : "+", c ? "_" : "+", s ? "tg-on" : "tg-off", o ? "tg-on" : "tg-off", c ? "tg-on" : "tg-off", !c);
    { size_t at = strlen(b); int rv = of_review_page(); if (rv) snprintf(b + at, cap - at, "rv_label=REVIEWS %d >\nrv_cls=tg-on\n", rv); else snprintf(b + at, cap - at, "rv_label=REVIEWS\nrv_cls=tg-off\n"); }
}
/* Agents for the bottom bar, the same team as the office (read_team): n_agt, agt_N_label (the same keys as pchq_board_projector's emit_agents()) and agt_N_cls, the button width.
 * "Name: job", a busy one is followed by the moving dots. Also tells the window where the office picture is (canvas_raw) and, with bv_session, to report the canvas size next to it. */
static void agents(char *b, size_t cap, size_t off) {
    Agent ag[16]; int n = read_team(ag, 16);
    for (int i = 0; i < n && off < cap; i++) {
        const Agent *a = &ag[i]; char label[160]; int len = snprintf(label, sizeof label, "%s%s%s", a->name, a->job[0] ? ": " : "", a->job) + 4;       /* 4: room for the dots, so the button does not change width */
        off += (size_t)snprintf(b + off, cap - off, "agt_%d_label=%s%s%s\nagt_%d_cls=%s\n", i, label, a->busy ? " " : "", a->busy ? of_dots[of_frame()] : "", i, len <= 15 ? "ag-s" : len <= 25 ? "ag-m" : len <= 40 ? "ag-l" : "ag-x");
    }
    if (off < cap) off += (size_t)snprintf(b + off, cap - off, "n_agt=%d\n", n);
    const char *q = strrchr(g_ui, '/');
    if (q) { char dd[PATH_MAX]; snprintf(dd, sizeof dd, "%.*s/pieces", (int)(q - g_ui), g_ui); mkdir(dd, 0700); snprintf(dd, sizeof dd, "%.*s/pieces/display", (int)(q - g_ui), g_ui); mkdir(dd, 0700); }   /* the window writes canvas clicks there; without the folder every click was lost */
    if (q && off < cap) off += (size_t)snprintf(b + off, cap - off, "canvas_raw=%s/sprites/office.raw\nbv_session=%.*s\n", g_data, (int)(q - g_ui), g_ui);
    panels(b, cap, off);
}
/* the date and time as the LyfeDesk top bar writes it (same formatter, same datetime_lang key) */
static void clock_line(char *b, size_t cap) {
    char p[PL + 40], l[256], lang[16] = "zh", when[128]; snprintf(p, sizeof p, "%.3000s/#.desktop/livedesk_taskbar.pdl", g_house); FILE *f = fopen(p, "r");
    while (f && fgets(l, sizeof l, f)) { char k[64], v[16]; if (sscanf(l, "SECTION | %63s | %15s", k, v) == 2 && !strcmp(k, "datetime_lang")) snprintf(lang, sizeof lang, "%s", v); }
    if (f) fclose(f);
    format_datetime(when, sizeof when, lang); snprintf(b, cap, "vl_time=%s\n", when);
}
/* the top bar's book and page cells (&.hq-apps/voice-light/topbar.pdl): the first BOOK row is open, its PAGE rows are listed, the first one is the open page */
static void topbar(char *b, size_t cap) {
    char p[PL + 64], l[300], f[8][64], book[64] = "", page[64] = ""; size_t off = 0; int nb = 0, np = 0, fresh = 0; FILE *g;
    page_open(book, sizeof book, page, sizeof page, &fresh); topbar_path(p, sizeof p); g = fopen(p, "r");
    while (g && off + 300 < cap && fgets(l, sizeof l, g)) {
        if (pdl_fields(l, f, 8) < 3) continue;
        if (!strcmp(f[0], "BOOK")) { off += (size_t)snprintf(b + off, cap - off, "bk_%d_label=%s\nbk_%d_class=%s\n", nb, f[2], nb, nb ? "" : "pchq-menu-active"); nb++; }
        else if (!strcmp(f[0], "PAGE") && !strcmp(f[1], book)) { off += (size_t)snprintf(b + off, cap - off, "pg_%d_label=%s\npg_%d_id=%s\npg_%d_class=%s\n", np, f[2], np, f[2], np, !strcmp(f[2], page) ? "pchq-menu-active" : ""); np++; }
    }
    if (g) fclose(g);
    snprintf(b + off, cap - off, "n_bk=%d\nn_pg=%d\nbook_label=book:%s\npage_label=page:%s\npage_fresh=%d\n", nb, np, book[0] ? book : "?", page[0] ? page : "?", fresh);
}
/* The top bar's "player" cell (JB 2026-12-30): the house Play control, as rpg-edit's tb-player and LyfeDesk's player menu have it. The mode is the one LyfeDesk itself reads and writes,
 * <house>/#.desktop/khtpm_play_mode.state.txt (first line mode=on|off), so both bars always agree. `voice_ear player play` flips it, `player stop` sets it off. It starts and stops no process.
 * Pause rows for the house workers come later, in this same menu (voice-light.xhtpm, above "cancel"): they must run the listener folder's pause-helpers.sh and nothing else. */
static int play_on(void) {
    char p[PL + 64], l[64] = ""; snprintf(p, sizeof p, "%.3000s/#.desktop/khtpm_play_mode.state.txt", g_house); FILE *f = fopen(p, "r"); if (!f) return 0;
    if (!fgets(l, sizeof l, f)) l[0] = 0;
    fclose(f); return !strncmp(l, "mode=on", 7);
}
static int player(const char *verb) {
    int on = !strcmp(verb, "play") ? !play_on() : !strcmp(verb, "stop") ? 0 : -1; if (on < 0) return 2;
    char p[PL + 64]; snprintf(p, sizeof p, "%.3000s/#.desktop/khtpm_play_mode.state.txt", g_house); FILE *f = fopen(p, "w"); if (!f) return 1;
    fprintf(f, "mode=%s\n", on ? "on" : "off"); return fclose(f) ? 1 : 0;
}
static void light(const char *cls, const char *head, int bar) {
    static char old[6000]; static double when; char b[6000], tmp[PL + 8]; int i, n;
    double t = now(); static char ocls[24]; if (!strcmp(cls, ocls) && t - when < 0.25) return;        /* at most 4 writes a second in one state */
    n = snprintf(b, sizeof b, "vl_cls=%s\nvl_arm=%s\nvl_head=%s\nvl_text=%s\nvl_bar=", cls, strcmp(cls, "vl-off") ? "armed-mark" : "", head, page_is_fresh() ? "" : g_last);
    for (i = 0; i < 12; i++) n += snprintf(b + n, sizeof b - (size_t)n, "%s", i < bar ? "\xE2\x96\x88" : "\xE2\x96\x91");
    n += snprintf(b + n, sizeof b - (size_t)n, "\n");
    clock_line(b + n, sizeof b - (size_t)n); n += (int)strlen(b + n);
    topbar(b + n, sizeof b - (size_t)n); n += (int)strlen(b + n);
    n += snprintf(b + n, sizeof b - (size_t)n, "pl_play=play: %s\n", play_on() ? "ON" : "OFF");
    agents(b, sizeof b, (size_t)n);
    if (!strcmp(b, old)) return;
    snprintf(tmp, sizeof tmp, "%s.t", g_ui); FILE *f = fopen(tmp, "w"); if (!f) return;
    fputs(b, f); fclose(f); if (rename(tmp, g_ui)) unlink(tmp);
    strcpy(old, b); snprintf(ocls, sizeof ocls, "%s", cls); when = t;
}
static int playing(void) {
    char p[PL + 16]; long pid = 0; snprintf(p, sizeof p, "%s/playing.txt", g_data); FILE *f = fopen(p, "r"); if (!f) return 0;
    if (fscanf(f, "%ld", &pid) != 1) pid = 0;
    fclose(f); return pid > 1 && kill((pid_t)pid, 0) == 0;
}
static int bare_call(const char *s) { int words = 0, in = 0; for (; *s && *s != '\n'; s++) { int a = isalpha((unsigned char)*s) || *s == '\''; if (a && !in) words++; in = a; } return words <= 2; }   /* "Luna." or "Hey Luna" */
/* the name in wake.pdl (WAKE | word | who) whose word stands in the text as a whole word, or "-" */
static void who_is(const char *text, char *who, size_t cap) {
    char line[200], w[60], n[40]; const char *first = NULL; FILE *f = fopen(g_wake, "r"); snprintf(who, cap, "-"); if (!f) return;
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "WAKE | %59[a-z ] | %39[a-z]", w, n) != 2) continue;
        size_t l = strlen(w); while (l && w[l - 1] == ' ') w[--l] = 0;
        for (const char *q = text; l && (q = strcasestr(q, w)); q++) if ((q == text || !isalpha((unsigned char)q[-1])) && !isalpha((unsigned char)q[l])) { if (!first || q < first) { first = q; snprintf(who, cap, "%s", n); } break; }   /* the name said first wins, not the first row of wake.pdl */
    }
    fclose(f);
}
/* the words from a whisper kept loaded on the machine named in <data>/remote_tts.txt (listen.py there, 2026-12-28): 0.3 s and no work here, where a hot processor once took 20 s for one sentence. 0 = answered (txt may be empty), else use the local one.
 * The sound goes over ssh's stdin and is deleted there as soon as it is read. Not running there = started for next time. */
static int remote_words(const char *wav, const char *txt) {
    char p[PL + 24], host[200] = ""; snprintf(p, sizeof p, "%s/remote_tts.txt", g_data); FILE *f = fopen(p, "r"); if (!f) return -1;
    if (!fgets(host, sizeof host, f)) host[0] = 0;
    fclose(f); host[strcspn(host, "\r\n")] = 0; if (!host[0] || host[0] == '-') return -1;
    for (char *c = host; *c; c++) if (!isalnum((unsigned char)*c) && !strchr("@.-_", *c)) return -1;
    static const char *cmd = "B=$HOME/house-tts-mac; if [ -f $B/listen.up ] && kill -0 $(cat $B/listen.up) 2>/dev/null; then J=$B/hq/$(date +%s)-$$; cat > $J.part; mv $J.part $J.wav; n=0; while [ ! -f $J.txt ] && [ $n -lt 200 ]; do sleep 0.05; n=$((n+1)); done; [ -f $J.txt ]; r=$?; [ $r = 0 ] && cat $J.txt; rm -f $J.txt $J.wav; exit $r; fi; cat >/dev/null; [ -f $B/listen.py ] && (cd $B; nohup python3 listen.py >listen.log 2>&1 </dev/null &); exit 9";
    pid_t k = fork(); int st; if (k < 0) return -1;
    if (k == 0) { int i = open(wav, O_RDONLY), o = open(txt, O_WRONLY | O_CREAT | O_TRUNC, 0600), n = open("/dev/null", O_WRONLY); if (i < 0 || o < 0) _exit(126); dup2(i, 0); dup2(o, 1); if (n >= 0) dup2(n, 2); execlp("ssh", "ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=3", "-o", "ServerAliveInterval=4", "-o", "ServerAliveCountMax=2", host, cmd, (char *)NULL); _exit(127); }
    if (waitpid(k, &st, 0) < 0) return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static int has_speech(const char *wav) { short *s; long n; int sr; AdspSeg g[8]; if (adsp_read_wav(wav, &s, &n, &sr)) return 1; int k = adsp_vad(s, n, sr, 700, 150, g, 8); free(s); return k > 0; }   /* whisper invents words for noise: the same gate `hear` has */
/* why a sound left no words: <data>/ear/drops.txt, `epoch|reason|tenths of a second|loudest dB|floor dB`, started again at 64 KB */
static void drop(const char *why, int n, double peak, double fl) {
    char p[PL + 24]; struct stat st; snprintf(p, sizeof p, "%s/ear/drops.txt", g_data); FILE *f = fopen(p, stat(p, &st) == 0 && st.st_size > 65536 ? "w" : "a"); if (!f) return;
    fprintf(f, "%ld|%s|%d|%.0f|%.0f\n", (long)time(NULL), why, n, peak, fl); fclose(f);
}
/* one row onto <data>/heard.txt or typed.txt, under <data>/heard.lock. At 200 rows the oldest are moved to <name>-archive.txt first (golden rule, JB 2026-12-29: never just trim) and the newest 100 stay. */
static int rows_append(const char *path, const char *row) {
    if (page_is_fresh()) return 0;      /* a fresh page (topbar.pdl flag): what is typed or heard there is not written to the live house */
    char lp[PL + 16], tmp[PL + 48], ar[PL + 48], rows[200][2300]; int n = 0, i, rc = 0; FILE *f;
    snprintf(lp, sizeof lp, "%s/heard.lock", g_data); int lk = open(lp, O_CREAT | O_RDWR | O_CLOEXEC, 0600); if (lk >= 0) flock(lk, LOCK_EX);
    if ((f = fopen(path, "r"))) { while (fgets(rows[n % 200], sizeof rows[0], f)) n++; fclose(f); }
    if (n < 199) { int fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0600); if (fd < 0 || write(fd, row, strlen(row)) < 0) rc = 1; if (fd >= 0) close(fd); }
    else {
        snprintf(ar, sizeof ar, "%.*s-archive.txt", (int)(strlen(path) - 4), path); FILE *k = fopen(ar, "a");
        if (!k) rc = 1;
        else { for (i = n > 200 ? n - 200 : 0; i < n - 99; i++) fputs(rows[i % 200], k); if (fclose(k)) rc = 1; }      /* the old rows are kept before anything is shortened */
        if (!rc) { snprintf(tmp, sizeof tmp, "%s.%d", path, (int)getpid()); FILE *o = fopen(tmp, "w");
            if (!o) rc = 1; else { for (i = n - 99; i < n; i++) fputs(rows[i % 200], o); fputs(row, o); fclose(o); if (rename(tmp, path)) { unlink(tmp); rc = 1; } } }
    }
    if (lk >= 0) close(lk);
    return rc;
}
/* mishearings put right before anyone reads the line: fixes.pdl beside wake.pdl (FIX | as heard | meant, whole words, any case). The heard original is kept. */
static void fix_words(char *t, size_t cap) {
    char p[PL + 32], l[200], was[1200]; snprintf(p, sizeof p, "%s", g_wake); char *sl = strrchr(p, '/'); snprintf(sl ? sl + 1 : p, 16, "fixes.pdl");
    FILE *f = fopen(p, "r"); if (!f) return; snprintf(was, sizeof was, "%s", t);
    while (fgets(l, sizeof l, f)) {
        char from[64], to[64]; if (sscanf(l, "FIX | %63[^|\n] | %63[^|\n]", from, to) != 2) continue;
        size_t n = strlen(from), m; while (n && from[n - 1] == ' ') from[--n] = 0; m = strlen(to); while (m && to[m - 1] == ' ') to[--m] = 0; if (!n || !m) continue;
        for (char *q = t; (q = strcasestr(q, from)); ) {
            if ((q != t && isalpha((unsigned char)q[-1])) || isalpha((unsigned char)q[n]) || strlen(t) - n + m >= cap) { q++; continue; }
            memmove(q + m, q + n, strlen(q + n) + 1); memcpy(q, to, m); q += m;
        }
    }
    fclose(f);
    if (strcmp(was, t)) { char lp[PL + 32], old[PL + 36]; struct stat st; snprintf(lp, sizeof lp, "%s/ear/fixed.txt", g_data); snprintf(old, sizeof old, "%s.1", lp);
        if (!stat(lp, &st) && st.st_size > 65536) rename(lp, old);
        if ((f = fopen(lp, "a"))) { fprintf(f, "%ld|%s|%s\n", (long)time(NULL), was, t); fclose(f); } }
}
/* child: one piece of sound to one row */
static void piece(const char *wav, int follow) {
    char cl[PL + 40], txt[PL + 40], sub[PL + 8], heard[PL + 16], tmp[PL + 24], t[1200] = "", who[40], last[2300] = "", row[1400]; int k = 0; FILE *f;
    snprintf(cl, sizeof cl, "%s.c.wav", wav); snprintf(txt, sizeof txt, "%s.txt", wav); snprintf(sub, sizeof sub, "%s/ear", g_data);
    char *a[] = { "ffmpeg", "-loglevel", "error", "-y", "-i", (char *)wav, "-af", "highpass=f=100,dynaudnorm=f=200:g=21:m=30", "-ar", "16000", "-ac", "1", cl, NULL };
    char *h[] = { "nice", "-n", "19", g_hear, cl, "--threads", "2", "--consent", "owner", "--quick", "--data", sub, NULL };
    int rc = run_to(NULL, a); unlink(wav);
    if (rc == 0 && g_remote && !has_speech(cl)) { unlink(cl); _exit(3); }
    /* the Mac does the hearing (owner 2026-12-28, after a crash: "voice listen needs to offload to mac"): when a machine is named and does not answer, the piece is given up (4), never heard with a heavy job here */
    if (rc == 0 && g_remote) { int m = remote_words(cl, txt); if (m > 0) m = remote_words(cl, txt); if (m > 0) { unlink(cl); unlink(txt); _exit(4); } if (m == 0) { unlink(cl); goto words; } }
    { char q[PL + 16]; snprintf(q, sizeof q, "%s/ear/one.lock", g_data); int o1 = open(q, O_CREAT | O_RDWR | O_CLOEXEC, 0600); if (o1 >= 0) flock(o1, LOCK_EX); if (rc == 0) rc = run_to(txt, h); if (o1 >= 0) close(o1); }   /* one whisper at a time on 2 threads: three at once took 6 of 8 cores (2026-12-28) */
    unlink(cl);
words:
    if (rc == 0 && (f = fopen(txt, "r"))) { if (!fgets(t, sizeof t, f)) t[0] = 0; fclose(f); }
    unlink(txt); snprintf(tmp, sizeof tmp, "%s/ledger.txt", sub); unlink(tmp);                        /* hear's own log of this folder: the row below is the record */
    { char *r = t, *w = t; int br = 0, sr = 0; for (; *r; r++) { if (*r == 42) { sr = strchr(r + 1, 42) && !sr; } else if (sr) continue; else if (*r == '[' || *r == '(') br++; else if (*r == ']' || *r == ')') { if (br) br--; } else if (!br) *w++ = (unsigned char)*r < 32 || (unsigned char)*r > 126 || *r == '|' ? ' ' : *r; } *w = 0; }   /* [MUSIC], (laughs) and star-marked noises: whisper annotations */
    while (t[k] == ' ') k++;
    memmove(t, t + k, strlen(t + k) + 1); for (k = (int)strlen(t); k && t[k - 1] == ' ';) t[--k] = 0;
    if (k < 2) _exit(3);                                                                              /* 3 = a noise, no words: main() backs off */
    fix_words(t, sizeof t);
    who_is(t, who, sizeof who); if (who[0] == '-' && follow) strcpy(who, "reply");
    snprintf(heard, sizeof heard, "%s/heard.txt", g_data);
    if ((f = fopen(heard, "r"))) { char l[2300]; while (fgets(l, sizeof l, f)) strcpy(last, l); fclose(f); }
    if (last[0] && (who[0] == '-' || !strcmp(who, "reply"))) { char pw[40], x[40]; long e; int at = 0; if (sscanf(last, "%ld|%39[a-z]|%n", &e, pw, &at) == 2 && at && time(NULL) - e <= 8 && bare_call(last + at)) { who_is(last + at, x, sizeof x); if (!strcmp(x, pw)) snprintf(who, sizeof who, "%s", pw); } }   /* a name, a pause, then the request: the request keeps the name */
    snprintf(row, sizeof row, "%ld|%s|%.1100s\n", (long)time(NULL), who, t);
    _exit(rows_append(heard, row));
}
static void last_row(void) {
    char p[PL + 16], l[2300], keep[2300] = ""; snprintf(p, sizeof p, "%s/heard.txt", g_data); FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) strcpy(keep, l);
    fclose(f); char *q = strchr(keep, '|'); if (q) q = strchr(q + 1, '|'); if (!q) return;
    q[strcspn(q, "\n")] = 0; snprintf(g_last, sizeof g_last, "%.70s%s", q + 1, strlen(q + 1) > 70 ? "..." : "");
}
/* A SESSION is a run of heard.txt rows (JB and the house voices) with no gap longer than SESSION_GAP; its id is the time of its first row. state/session.txt holds the id picked in the side panel; empty or
 * missing = the newest one, which the window then follows. heard.txt keeps at most 200 rows, so older sessions drop off. */
#define SESSION_GAP 1800
#define MAXR 256
#define CHAT_W 54                /* characters in a chat line, time and name included: one row of the right bar */
static void pick_path(char *out, size_t cap) { snprintf(out, cap, "%s", g_ui); char *q = strrchr(out, '/'); if (q) snprintf(q + 1, cap - (size_t)(q + 1 - out), "session.txt"); }
static long picked(void) { char p[PL + 40]; long v = 0; pick_path(p, sizeof p); FILE *f = fopen(p, "r"); if (!f) return 0; if (fscanf(f, "%ld", &v) != 1) v = 0; fclose(f); return v; }
/* `voice_ear pick <id>`: a click in the side panel. The running ear redraws the chat within half a second. */
static int pick(long id) {
    char p[PL + 40], tmp[PL + 56]; pick_path(p, sizeof p); snprintf(tmp, sizeof tmp, "%s.%d", p, (int)getpid());
    FILE *f = fopen(tmp, "w"); if (!f) return 1;
    if (id > 0) fprintf(f, "%ld\n", id);
    fclose(f); if (rename(tmp, p)) { unlink(tmp); return 1; }
    return 0;
}
/* A file path named in a chat line (~/... or /home/...): the longest part that exists, so names with spaces work. Chat text may be heard speech, so a click
 * carries only the row's time, never the text: `voice_ear reveal <epoch>` reads the row again. `reveal last` = the file Lloyd holds. 1 = found. */
static int path_in(const char *s, char *out, size_t cap) {
    const char *home = getenv("HOME"); const char *p = strstr(s, "~/"), *q = strstr(s, "/home/"); if (q && (!p || q < p)) p = q; if (!p || !home) return 0;
    char full[PL]; if (*p == '~') snprintf(full, sizeof full, "%s%s", home, p + 1); else snprintf(full, sizeof full, "%s", p);
    full[strcspn(full, "\r\n|")] = 0;
    for (size_t n = strlen(full); n > strlen(home) + 1; n--) { if (full[n] && !strchr(" .,;:)!?\"'", full[n])) continue; char c = full[n]; full[n] = 0;
        if (!access(full, F_OK)) { snprintf(out, cap, "%s", full); return 1; } full[n] = c; }
    return 0;
}
static int reveal(const char *which) {
    if (!strcmp(which, "last")) { of_cat_open(); return 0; }
    char p[PL + 16], l[2300], file[PL]; snprintf(p, sizeof p, "%s/heard.txt", g_data); long at = atol(which); FILE *f = fopen(p, "r"); if (!f) return 1;
    while (fgets(l, sizeof l, f)) { if (atol(l) != at || !path_in(l, file, sizeof file)) continue; fclose(f);
        const char *x = strrchr(file, '.');      /* JB 2026-12-30: "isn't opening screen when i click": a video plays in the house player, other files are shown in their folder */
        if (x && (!strcasecmp(x, ".mp4") || !strcasecmp(x, ".webm") || !strcasecmp(x, ".mkv"))) { char sh[PL + 80]; snprintf(sh, sizeof sh, "%s/&.hq-apps/video-player-hq/open_video_player_hq.sh", g_house); of_view("sh", sh, file); }
        else if (!access("/usr/bin/nautilus", X_OK)) of_view("nautilus", "--select", file); else { char *s = strrchr(file, '/'); if (s) *s = 0; of_calendar_open(file); }
        return 0; }
    fclose(f); return 1;
}
/* JB 2026-12-31: "thinking @jb ..." while someone is working on a reply, like "is typing". <data>/thinking/<name> holds the epoch they
 * picked the line up; it stops showing when that name speaks, or after ten minutes (a dead worker must not look busy for ever). */
static void thinkers(char *out, size_t cap) {
    char d[PL + 16], p[PL + 300]; snprintf(d, sizeof d, "%s/thinking", g_data); out[0] = 0; DIR *dp = opendir(d); if (!dp) return; struct dirent *e;
    while ((e = readdir(dp))) { if (e->d_name[0] == '.') continue; snprintf(p, sizeof p, "%s/%s", d, e->d_name); FILE *f = fopen(p, "r"); long at = 0; if (!f) continue;
        if (fscanf(f, "%ld", &at) == 1 && time(NULL) - at < 600 && strlen(out) + 90 < cap) snprintf(out + strlen(out), cap - strlen(out), "%.60s:%ld ", e->d_name, at); fclose(f); }
    closedir(dp);
}
/* the side panel's list and the chosen session's last 60 rows, as key=value lines for the window; long lines are cut at a space into rows of their own */
static void chat(int live) {
    static off_t old = -1; static int was = -1; static long wsel = -1; struct stat st; char p[PL + 16], o[PL + 40], tmp[PL + 48], l[2300]; static char rows[MAXR][2300]; int n = 0, i, j, k = 0, ns = 0, sel, start[MAXR]; FILE *f, *w;
    long want = picked(); int fresh = page_is_fresh(); static int wfresh = -1;      /* a fresh page shows no rows, no sessions and no thinking marks */
    snprintf(p, sizeof p, "%s/heard.txt", g_data); if (stat(p, &st) || fresh) st.st_size = 0;
    char th[600], *tp; static char wth[600]; if (fresh) th[0] = 0; else thinkers(th, sizeof th);
    if (st.st_size == old && live == was && want == wsel && !strcmp(th, wth) && fresh == wfresh) return;
    old = st.st_size; was = live; wsel = want; wfresh = fresh; snprintf(wth, sizeof wth, "%s", th); f = fresh ? NULL : fopen(p, "r");
    while (f && fgets(l, sizeof l, f)) { char *a = strchr(l, '|'); if (!a || !strchr(a + 1, '|')) continue; if (n == MAXR) { memmove(rows, rows + 1, sizeof rows - sizeof rows[0]); n--; } snprintf(rows[n++], sizeof rows[0], "%s", l); }
    if (f) fclose(f);
    for (i = 0; i < n; i++) if (!i || atol(rows[i]) - atol(rows[i - 1]) > SESSION_GAP) start[ns++] = i;
    sel = ns - 1;
    if (want > 0) for (sel = 0; sel + 1 < ns && atol(rows[start[sel + 1]]) <= want;) sel++;      /* the last one that began by then: still right after old rows were trimmed */
    snprintf(o, sizeof o, "%s", g_ui); { char *q = strrchr(o, '/'); if (!q) return; snprintf(q + 1, 10, "chat.txt"); }
    snprintf(tmp, sizeof tmp, "%s.t", o); if (!(w = fopen(tmp, "w"))) return;
    for (i = ns - 1, j = 0; i >= 0; i--, j++) {                                                  /* newest first; picking the newest means "follow" (0) */
        time_t t = (time_t)atol(rows[start[i]]); char when[32]; strftime(when, sizeof when, "%b %d %H:%M", localtime(&t));
        fprintf(w, "sess_%d_label=%s (%d)\nsess_%d_id=%ld\nsess_%d_class=%s\n", j, when, (i + 1 < ns ? start[i + 1] : n) - start[i], j, i == ns - 1 ? 0L : (long)t, j, i == sel ? "vs-on" : "vs-off");
    }
    fprintf(w, "n_sess=%d\n", ns);
    char who[64] = ""; int alt = 0;      /* JB 2026-12-30: two messages in a row by one speaker look like one, so every other one gets a slightly different hue */
    int from = ns ? start[sel] : 0, to = ns && sel + 1 < ns ? start[sel + 1] : n;
    for (i = to - from > 60 ? to - 60 : from; i < to; i++) {
        char r[2300]; snprintf(r, sizeof r, "%s", rows[i]);
        char *a = strchr(r, '|'), *b = a ? strchr(a + 1, '|') : NULL, when[8]; time_t t = (time_t)atol(r); int first = 1; if (!b) continue;
        *b++ = 0; a++; b[strcspn(b, "\n")] = 0; strftime(when, sizeof when, "%H:%M", localtime(&t)); int said = !strncmp(a, "said-", 5); if (said) a += 5;
        char found[PL]; int link = path_in(b, found, sizeof found);
        if (said && !strcmp(a, "jb")) { said = 0; }      /* a typed /command: JB's own line, written as said- so nothing obeys it */
        if (!said && !strncmp(b, "[typed] ", 8)) b += 8;      /* the mark is for whoever reads heard.txt */
        const char *sp = said ? a : "JB"; alt = !strcasecmp(sp, who) ? !alt : 0; snprintf(who, sizeof who, "%s", sp);
        /* JB 2026-12-30: a file shows as its NAME only, on one line of its own (the click reads the whole path from the saved message) */
        char nb[2400]; int nameat = -1, namelen = 0;
        if (link) { char *t1 = strstr(b, "~/"), *t2 = strstr(b, "/home/"), *fp = t1 && (!t2 || t1 < t2) ? t1 : t2;
            if (fp) { char *end = fp + strcspn(fp, " "), *nm, name[48]; while (end > fp + 2 && strchr(".,;:)!?/", end[-1])) end--;
                for (nm = end; nm > fp && nm[-1] != '/';) nm--;
                int len = (int)(end - nm); if (len > 40) snprintf(name, sizeof name, "%.22s...%.15s", nm, end - 15); else snprintf(name, sizeof name, "%.*s", len, nm);
                while (*end && strchr(".,;:) ", *end)) end++;
                nameat = (int)(fp - b); namelen = (int)strlen(name); snprintf(nb, sizeof nb, "%.*s%s%s%s", nameat, b, name, *end ? " " : "", end); b = nb; } }
        char face[PL + 96] = "", tag[16] = "", head[64]; { char id[48]; size_t m = 0; for (const char *c = sp; *c && m + 1 < sizeof id; c++) if (isalnum((unsigned char)*c) || *c == '-' || *c == '_') id[m++] = (char)tolower((unsigned char)*c); id[m] = 0;
            if (!strcmp(id, "opus")) strcpy(id, "boss"); if (!strcmp(id, "cat")) strcpy(id, "lloyd");
            char p[PL + 120]; snprintf(face, sizeof face, "%.3000s/chat-face/%s", g_data, id); snprintf(p, sizeof p, "%s/sprite.csv", face); if (!m || access(p, R_OK)) face[0] = 0;
            snprintf(p, sizeof p, "%.3000s/chat-face/%s/tag.txt", g_data, id); FILE *tf = fopen(p, "r"); if (tf) { if (fscanf(tf, "%15s", tag) != 1) tag[0] = 0; fclose(tf); } }
        snprintf(head, sizeof head, tag[0] ? "%.32s [%.12s]" : "%.32s", said ? a : "JB", tag);
        /* JB 2026-12-30: JB, the Boss and Cursword get a coloured name line of their own (JB green, Boss blue, Cursword purple) with the words under it in white; nobody else is white */
        const char *mine = !said ? "vc-jb-name" : (!strcasecmp(a, "boss") || !strcasecmp(a, "opus")) ? "vc-boss-name" : !strcasecmp(a, "cursword") ? "vc-cursword-name swirl-letters" : NULL;
        if (mine) {
            fprintf(w, "msg_%d_text=%s  %s\n", k, when, head);
            if (face[0]) fprintf(w, "msg_%d_face=%s\nmsg_%d_ic=sprite-inline\n", k, face, k); else fprintf(w, "msg_%d_face=\nmsg_%d_ic=\n", k, k);
            fprintf(w, "msg_%d_link=0\nmsg_%d_plain=1\nmsg_%d_at=%ld\nmsg_%d_class=%s\n", k, k, k, (long)t, k, mine); k++; first = 0;
        }
        const char *b0 = b;
        while (*b) {
            size_t c = strlen(b), room = CHAT_W - (first ? strlen(when) + strlen(head) + 4 + (face[0] ? 3 : 0) : 7); if (c > room) { c = room; while (c > 20 && b[c] != ' ') c--; if (b[c] != ' ') c = room; }
            if (nameat >= 0) { int off = (int)(b - b0); if (off < nameat && off + (int)c > nameat) c = (size_t)(nameat - off); else if (off == nameat) c = (size_t)namelen; }
            if (first) fprintf(w, "msg_%d_text=%s  %s: %.*s\n", k, when, head, (int)c, b); else fprintf(w, mine ? "msg_%d_text=   %.*s\n" : "msg_%d_text=       %.*s\n", k, (int)c, b);
            if (first && face[0]) fprintf(w, "msg_%d_face=%s\nmsg_%d_ic=sprite-inline\n", k, face, k); else fprintf(w, "msg_%d_face=\nmsg_%d_ic=\n", k, k);
            /* one colour per speaker; opus is the Boss's voice name and sonnet an Emma's */
            fprintf(w, "msg_%d_link=%d\nmsg_%d_plain=%d\nmsg_%d_at=%ld\n", k, link, k, !link, k, (long)t);
            if (mine) fprintf(w, "msg_%d_class=%s\n", k++, alt ? "vc-white-b" : "vc-white"); else {   /* several in a row: white, tan, white */ fprintf(w, "msg_%d_class=%s", k++, !said ? "vc-jb" : !strcasecmp(a, "boss") || !strcasecmp(a, "opus") ? "vc-boss" : !strcasecmp(a, "luna") ? "vc-luna" : !strncasecmp(a, "emma", 4) || !strncasecmp(a, "sonnet", 6) ? "vc-emma" : "vc-other"); fprintf(w, "%s\n", alt ? "-b" : ""); } b += c; while (*b == ' ') b++; first = 0;
        }
    }
    for (tp = th; sel == ns - 1 && *tp; tp += strcspn(tp, " "), tp += *tp == ' ') {
        char nm[64], tag[80]; long at; int spoke = 0; if (sscanf(tp, "%63[^:]:%ld", nm, &at) != 2) continue; snprintf(tag, sizeof tag, "|said-%s|", nm);
        for (i = 0; i < n; i++) if (atol(rows[i]) >= at && strstr(rows[i], tag)) spoke = 1;
        if (!spoke) { fprintf(w, "msg_%d_text=>>>    %s is thinking @jb ...\nmsg_%d_class=vc-live\nmsg_%d_plain=1\nmsg_%d_link=0\nmsg_%d_face=\nmsg_%d_ic=\n", k, nm, k, k, k, k, k); k++; }
    }
    if (live && sel == ns - 1) { fprintf(w, "msg_%d_text=%s\nmsg_%d_class=vc-live\nmsg_%d_plain=1\nmsg_%d_link=0\n", k, live == 1 ? ">>>    JB is talking..." : ">>>    writing it down...", k, k, k); k++; }
    else if (live && !ns) { fprintf(w, "msg_%d_text=>>>    ...\nmsg_%d_class=vc-live\nmsg_%d_plain=1\nmsg_%d_link=0\n", k, k, k, k); k++; }
    fprintf(w, "msgs_count=%d\n", k); fclose(w); if (rename(tmp, o)) unlink(tmp);
}
/* a short soft sound: `hear` when a voice starts, `heard` when it has ended (owner 2026-12-28: "a sound when you heard me speak and when you stop hearing me"). <data>/cue_<name>.wav; missing = silence. Not waited for. */
static void blip(const char *name) {
    char p[PL + 40]; snprintf(p, sizeof p, "%s/cue_%s.wav", g_data, name); if (access(p, R_OK) != 0) return;
    if (fork() == 0) { if (fork() == 0) { int n = open("/dev/null", O_RDWR); if (n >= 0) { dup2(n, 1); dup2(n, 2); } execlp("paplay", "paplay", p, (char *)NULL); } _exit(0); }
}
static void sc_state(char *out, size_t cap, const char *name);
static int open_window(const char *app, const char *pos) {
    char bin[PL + 80], x[PL + 80], dir[PL + 40], reg[PL + 80], me[24]; snprintf(dir, sizeof dir, "%s/&.hq-apps/%s", g_house, app); snprintf(x, sizeof x, "%s/%s.xhtpm", dir, app);
    snprintf(bin, sizeof bin, "%s/_.monads/_.livedesk-taskbar/ops/+x/khtpm_core_render.+x", g_house); snprintf(reg, sizeof reg, "%s/&.widgits/_shared-lib/ops/+x/proc_reg_op.+x", g_house);
    if (!strcmp(app, "voice-light")) {   /* already open (an ear holds ear.txt): a second window would be deaf */
        char lp[PL + 40]; snprintf(lp, sizeof lp, "%s/ear.txt", g_data); int lf = open(lp, O_RDWR | O_CLOEXEC);
        if (lf >= 0) { int held = flock(lf, LOCK_EX | LOCK_NB); close(lf); if (held) { puts("voice is already open"); return 0; } } }
    if (!strcmp(app, "voice-light")) { snprintf(g_ui, sizeof g_ui, "%s/state/ui.txt", dir); char st[PL + 60]; snprintf(st, sizeof st, "%s/state", dir); mkdir(st, 0755); light("vl-off", "STARTING", 0); }
    if (!strcmp(app, "voice-light")) { char cm[PL + 60]; snprintf(cm, sizeof cm, "%s/state/ctx_menu.chtpm", dir); if (access(cm, F_OK)) ofm_put("ctx_menu.chtpm", "<window class=\"entity-menu\"><page name=\"main\">\n</page></window>\n"); ofm_put("ctx.txt", "ctx_visible=0\n"); }      /* a fresh clone has no menu file yet, and the window does not open without one */
    char pf[PL + 60]; snprintf(pf, sizeof pf, "%s/window_pos.txt", dir); FILE *f = fopen(pf, "w"); if (f) { fputs(pos, f); fclose(f); }
    if (fork()) return 0;
    setsid(); int n = open("/dev/null", O_RDWR); if (n >= 0) { dup2(n, 0); dup2(n, 1); dup2(n, 2); }
    if (!strcmp(app, "voice-schedule")) { char wp[PL]; sc_state(wp, sizeof wp, "window.pid"); FILE *w = fopen(wp, "w"); if (w) { fprintf(w, "%d\n", (int)getpid()); fclose(w); } }
    snprintf(me, sizeof me, "%d", (int)getpid()); char *r[] = { reg, g_house, "register", me, "owner", me, "window", (char *)app, (char *)app, NULL }; run_to(NULL, r);
    char *a[] = { "nice", "-n", "10", bin, g_house, x, dir, NULL }; execvp("nice", a); _exit(127);
}
#include "schedule.c"
#include "typed.c"
int main(int c, char **v) {
    const char *file = NULL, *hm = getenv("HOME"); int i, mic = 20; ssize_t l = readlink("/proc/self/exe", g_house, sizeof g_house - 1); if (l < 0 || !hm) return 1;
    g_house[l] = 0; for (i = 0; i < 5; i++) { char *q = strrchr(g_house, 47); if (q) *q = 0; }                               /* <house>/&.widgits/listener/ops/+x/voice_ear.+x */
    snprintf(g_data, sizeof g_data, "%.3000s/.local/share/house-listener", hm); snprintf(g_ui, sizeof g_ui, "%.3000s/&.hq-apps/voice-light/state/ui.txt", g_house);
    snprintf(g_wake, sizeof g_wake, "%.3000s/&.widgits/listener/wake.pdl", g_house); snprintf(g_hear, sizeof g_hear, "%.3000s/&.widgits/listener/ops/+x/hear.+x", g_house);
    if (c == 2 && !strcmp(v[1], "open")) return open_window("voice-light", "900 100\n");
    if (c > 2 && !strcmp(v[1], "pick")) return pick(atol(v[2]));                             /* the click adds two more words (package, house): not used */
    if (c > 1 && !strcmp(v[1], "mic")) { char p[PL + 16]; snprintf(p, sizeof p, "%s/mic.off", g_data); mkdir(g_data, 0700); if (unlink(p)) { FILE *f = fopen(p, "w"); if (f) fclose(f); } return 0; }      /* the listening strip: microphone off and on. The ear stays running (never drop the listener); while off, what it reads is thrown away unheard */
    if (c > 4 && !strcmp(v[1], "say")) { char d[PL + 16]; snprintf(d, sizeof d, "%.3000s/state", v[2]); if (!access(d, F_OK)) snprintf(g_ui, sizeof g_ui, "%.3000s/ui.txt", d); return typed_line(v[c - 1]); }                          /* the cli_io: `voice_ear say <package> <house> <text>` */
    if (c > 1 && !strcmp(v[1], "help")) return typed_line("/help");
    if (c > 2 && !strcmp(v[1], "dm")) return ofm_dm(c, v);
    if (c > 2 && !strcmp(v[1], "reveal")) return reveal(v[2]);
    if (c > 2 && !strcmp(v[1], "toggle")) return toggle(v[2][0]);
    if (c > 2 && !strcmp(v[1], "page")) return page_set(v[2]);                              /* the top bar's page list: remembered in state/page.txt */
    if (c > 2 && !strcmp(v[1], "player")) return player(v[2]);
    if (c > 1 && !strcmp(v[1], "schedule")) return sc_cmd(c, v);
    if (c > 2 && !strcmp(v[1], "ctx")) return ofm_cmd(c, v);
    if (c > 3 && !strcmp(v[1], "terra")) { of_terra_key(v[2], atoi(v[3])); return 0; }      /* `voice_ear terra <state dir> <key code>`: the window's keys (Shift+?, y u i o p q e w s a d) */
    { char *b = c > 1 ? strrchr(v[1], 47) : NULL; if (b) v[1] = b + 1; }                                  /* the renderer resolves every <module> word to a path: <house>/run */
    if (c < 2 || strcmp(v[1], "run")) { fprintf(stderr, "usage: voice_ear open | run [--ui F] [--data DIR] [--wake F] [--hear PROG] [--file in.wav] [--mic-level N]\n"); return 2; }
    for (i = 2; i + 1 < c; i += 2) {
        if (!strcmp(v[i], "--ui")) snprintf(g_ui, sizeof g_ui, "%s", v[i + 1]); else if (!strcmp(v[i], "--data")) snprintf(g_data, sizeof g_data, "%.3000s", v[i + 1]); else if (!strcmp(v[i], "--wake")) snprintf(g_wake, sizeof g_wake, "%s", v[i + 1]);
        else if (!strcmp(v[i], "--hear")) { snprintf(g_hear, sizeof g_hear, "%s", v[i + 1]); g_remote = 0; } else if (!strcmp(v[i], "--file")) file = v[i + 1]; else if (!strcmp(v[i], "--mic-level")) mic = atoi(v[i + 1]);
    }
    char p[PL + 32]; mkdir(g_data, 0700); snprintf(p, sizeof p, "%s/ear", g_data); mkdir(p, 0700); snprintf(p, sizeof p, "%s/ear.txt", g_data);
    int lk = open(p, O_CREAT | O_RDWR | O_CLOEXEC, 0600); if (lk < 0) return 1;
    if (flock(lk, LOCK_EX | LOCK_NB)) { fprintf(stderr, "voice_ear: already running\n"); return 4; }
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = on_end; sigaction(SIGTERM, &sa, NULL); sigaction(SIGINT, &sa, NULL); sigaction(SIGHUP, &sa, NULL);
    if (!file) prctl(PR_SET_PDEATHSIG, SIGTERM);                                                       /* the window is gone: so is the ear */
    if (!file) mic_lower(mic, g_data);
    if (ftruncate(lk, 0) == 0) dprintf(lk, "%d\n", (int)getpid());
    if (!file) sc_resume();
    if (!file) {      /* the pets are always on (JB 2026-12-29): start their loop if the data folder has one; it holds a lock, so a second start does nothing */
        char sh[PL + 80], loop[PL + 80]; snprintf(sh, sizeof sh, "%s/&.widgits/_shared-lib/kh_spawn.sh", g_house); snprintf(loop, sizeof loop, "%.3000s/pet-loop.sh", g_data);
        if (!access(loop, R_OK) && !fork()) { setsid(); int n = open("/dev/null", O_RDWR); if (n >= 0) { dup2(n, 0); dup2(n, 1); dup2(n, 2); } for (int fd = 3; fd < 1024; fd++) close(fd); execlp("sh", "sh", sh, g_house, "0", "pet-loop", "--", "bash", loop, (char *)NULL); _exit(127); }
        char kp[PL + 80]; snprintf(kp, sizeof kp, "%s/&.widgits/listener/ops/+x/oz_op.+x", g_house);      /* keeper.pal: the keep-alive list is honoured while the window has been opened */
        if (!access(kp, X_OK) && !fork()) { setsid(); int n = open("/dev/null", O_RDWR); if (n >= 0) { dup2(n, 0); dup2(n, 1); dup2(n, 2); } for (int fd = 3; fd < 1024; fd++) close(fd); execlp("sh", "sh", sh, g_house, "0", "keeper", "--", kp, "keeprun", (char *)NULL); _exit(127); }
    }
    pick(0);                                                                                          /* a new window starts on the newest session */
    { char sd[PL + 40]; snprintf(sd, sizeof sd, "%s", g_ui); char *q = strrchr(sd, 47); if (q) { snprintf(q + 1, 8, "pieces"); mkdir(sd, 0755); strcat(sd, "/display"); mkdir(sd, 0755); } }   /* where the window reports its canvas size */
    int fd[2]; if (pipe2(fd, O_CLOEXEC)) return 1;
    pid_t src = fork();
    if (src == 0) { prctl(PR_SET_PDEATHSIG, SIGTERM); dup2(fd[1], 1); int n = open("/dev/null", O_RDWR); if (n >= 0) { dup2(n, 0); dup2(n, 2); }
        if (file) execlp("ffmpeg", "ffmpeg", "-loglevel", "quiet", "-re", "-i", file, "-f", "s16le", "-ar", "16000", "-ac", "1", "-", (char *)NULL); else execlp("parecord", "parecord", "--raw", "--format=s16le", "--rate=16000", "--channels=1", "--latency-msec=100", (char *)NULL); _exit(127); }
    close(fd[1]);
    static pid_t work[3]; double peak = -100, rest = 0, room = 9;   /* dB a voice must be above the room; the one tuning knob: <data>/ear_db.txt (6 to 24), read at start. Higher = less sensitive */
    { char tf[PL + 16]; snprintf(tf, sizeof tf, "%s/ear_db.txt", g_data); FILE *t = fopen(tf, "r"); double v; if (t) { if (fscanf(t, "%lf", &v) == 1 && v >= 6 && v <= 24) room = v; fclose(t); } } int duds = 0, real = 0;   /* duds = noises in a row that held no words: each one after the second makes the ear 3 dB less eager, up to 12 dB; one real sentence resets it. real = enough voice to say so on screen and to make the house voices wait */
    static short buf[(MAXC + 8) * CH], pre[5][CH]; short ch[CH]; size_t have = 0; int n = 0, np = 0, above = 0, quiet = 0, talk = 0, seen = 0, kids = 0, mute = 0, follow = 0, serial = 0; double floor_db = 0, said = -100, shown = 0, deaf = 0, lastb = -10; int beeped = 0;
    while (!g_end) {
        { static double eased; static int was; if (duds != was) { was = duds; eased = now(); } else if (duds && now() - eased > 60) { was = --duds; eased = now(); } }   /* one step more eager again after each minute without a new noise */
        struct pollfd pf = { fd[0], POLLIN, 0 }; int st, pr = poll(&pf, 1, 500), flush = 0, got = 0;
        for (pid_t k; (k = waitpid(-1, &st, WNOHANG)) > 0;) for (int j = 0; j < 3; j++) if (work[j] == k) { int e = WIFEXITED(st) ? WEXITSTATUS(st) : 1; work[j] = 0; kids--; if (e == 0) { duds = 0; last_row(); } else if (e == 3) { if (duds < 6) duds++; drop("no-words", 0, peak, floor_db); } else if (e == 4) drop("mac-silent", 0, peak, floor_db), snprintf(g_last, sizeof g_last, "the Mac did not answer: please say that again"); }   /* only the pieces count, not a blip */
        { static double ct; int lv = real ? 1 : kids > 0 ? 2 : 0; static int olv, otalk; if (real != otalk) { char tp[PL + 16]; snprintf(tp, sizeof tp, "%s/talking.txt", g_data); otalk = real; if (real) { FILE *tf = fopen(tp, "w"); if (tf) { fprintf(tf, "%d\n", (int)getpid()); fclose(tf); } } else unlink(tp); }   /* the voices wait while this names a living ear */ if (lv != olv || now() - ct > 0.5) { ct = now(); olv = lv; chat(lv); } }
        { static double seen; static int board; if (now() - seen > 0.6) { seen = now(); int open[3]; panels_read(open); board = open[1]; if (board) office(); }        /* redrawn only when the signature changes: every dot frame while somebody works, else never */
          else if (board) { char cd[PL + 8]; snprintf(cd, sizeof cd, "%s", g_ui); char *q = strrchr(cd, '/'); if (q) { *q = 0; of_calendar_click(cd); } } }   /* every chunk (0.1 s): a drag is told from a press by the gap between writes, so the file must be read more often than that 0.5 s */
        if (pr <= 0) continue;
        ssize_t r = read(fd[0], (char *)ch + have, sizeof ch - have);
        if (r <= 0) { if (talk) flush = 1; else break; } else { have += (size_t)r; if (have < sizeof ch) continue; have = 0; got = 1; }
        if (got) {
            { char off[PL + 16]; snprintf(off, sizeof off, "%s/mic.off", g_data); if (!access(off, F_OK)) { talk = real = beeped = 0; n = np = above = quiet = 0; light("vl-off", "MICROPHONE OFF - CLICK TO TURN ON", 0); continue; } }
            if (playing()) { said = now(); mute = 1; } else if (mute && now() - said > 0.7) { mute = 0; np = 0; above = 0; }
            if (mute) { if (talk) flush = 1; light("vl-say", "HOUSE VOICE IS TALKING", 0); }
            else {
                double db = adsp_frame_db(ch, CH); seen++;
                if (seen <= 6) { if (seen == 1 || db < floor_db) floor_db = db; } else if (db < floor_db) floor_db = db; else if (!talk) floor_db += 0.02;
                double thr = (floor_db + room > -50 + room - 9 ? floor_db + room : -50 + room - 9) + (duds > 2 ? 3 * (duds - 2) : 0); if (!talk) peak = db; else if (db > peak) peak = db;
                if (talk && peak - 24 > thr) thr = peak - 24;                                       /* once somebody talks, a sound 24 dB under their voice (18 may have cut soft words) is the room, not them (owner: "it's still listening even though I'm done") */
                int loud = seen > 6 && db > thr && now() > deaf, bar = (int)((db - thr) / 2) + 3; if (bar > 12) bar = 12; if (bar < 1) bar = 1;
                if (!talk) {
                    memcpy(pre[np++ % 5], ch, sizeof ch); above = loud ? above + 1 : 0;
                    if (above >= 2) { int k = np < 5 ? np : 5; for (n = 0; n < k; n++) memcpy(buf + n * CH, pre[(np - k + n) % 5], sizeof ch); talk = 1; quiet = 0; follow = now() - said < 12; beeped = 0; }
                } else { memcpy(buf + n++ * CH, ch, sizeof ch); quiet = loud ? 0 : quiet + 1; rest = loud ? 0 : rest + db; if (quiet >= 7 || n >= MAXC) flush = 1;
                    if (quiet >= 7 && rest / quiet > floor_db && rest / quiet < peak - 24) floor_db = rest / quiet; }              /* what is left when the voice stops IS the room: the new floor, so a hum does not start the next piece */
                if (talk && !beeped && !file && n - quiet >= 13 && now() - lastb > 2.5) { blip("hear"); beeped = 1; }   /* 0.8 s of real speech, and never two pairs close together: a beep at every small sound annoyed the owner */
                if (talk && n - quiet >= (duds > 2 ? 12 : 8)) real = 1;                                    /* n starts with up to 5 chunks from before the sound: 0.3 s of voice, 0.7 s after a row of noises */
                if (real) { light("vl-hear", "I HEAR A VOICE", loud ? bar : 1); shown = now(); }
                else if (kids > 0) light("vl-write", "WRITING IT DOWN", 0);
                else if (now() - shown > 0.5) light("vl-on", "LISTENING - TALK ANY TIME", 0);
            }
        }
        if (flush) {
            if (beeped && !mute) { blip("heard"); lastb = now(); deaf = now() + 0.8; }                                     /* its own sound must not count as a voice */
            talk = 0; real = 0; above = 0; np = 0;
            if (n - quiet >= 6 && kids < 3) {                                                          /* 3 pieces in work at most: a busy room must not pile up jobs */
                char w[PL + 64]; snprintf(w, sizeof w, "%s/ear/p%d.wav", g_data, serial++);
                if (adsp_write_wav(w, buf, (long)n * CH, SR) == 0) { pid_t k = fork(); if (k == 0) { signal(SIGTERM, SIG_DFL); close(lk); piece(w, follow); } if (k > 0) { kids++; for (int j = 0; j < 3; j++) if (!work[j]) { work[j] = k; break; } } }
            }
            else drop(kids < 3 ? "too-short" : "busy", n - quiet, peak, floor_db);
            n = 0; quiet = 0; if (!got) break;
        }
    }
    kill(src, SIGTERM); while (kids > 0 && file) { int st; pid_t k = wait(&st); if (k < 0) break; if (k != src) kids--; }
    { char tp[PL + 16]; snprintf(tp, sizeof tp, "%s/talking.txt", g_data); unlink(tp); }
    chat(0); last_row(); light("vl-off", "MICROPHONE OFF", 0); mic_restore(); if (ftruncate(lk, 0)) return 1;
    return 0;
}
