/* khtpm_taskbar_manager_main.c — standalone "manager driver" binary.
 *
 * Per khtpm-strip-parser-design.md §5 decisions ("Binary split: manager
 * keeps KtbState + the file-relay loop only"): this is the CHTPM-manager
 * side of the new two-process strip architecture. It owns a KtbState
 * (reusing khtpm_taskbar_manager.c/.h completely unmodified — see that
 * file's header comment, this is done/live-verified logic, not touched
 * here), polls a bare-decimal-per-line strip_history.txt relay file the
 * new khtpm_strip_parser.c writes into, dispatches each code into the
 * existing ktb_* API, and on any state mutation writes strip_state.txt
 * (pipe-delimited, matching the house .pdl convention) plus appends a
 * single marker byte to strip_frame_changed.txt (mirroring CHTPM's own
 * frame_changed.txt touch-signal, see chtpm_parser.c's four `fopen(...,
 * "a")` appenders).
 *
 * This binary has ZERO platform/Xlib calls — pure logic + file relay,
 * exactly the shape the design's decisions section calls for.
 */
#ifndef _WIN32
#define _DEFAULT_SOURCE
#endif

#include "khtpm_taskbar_manager.h"

/* REAL FIX 2026-09-01, direct instruction ("we really dont make .h
 * files... u could move that into the .c with ease") - khtpm_strip_
 * codes.h inlined verbatim (was a real, genuine #include shared with
 * khtpm_core_render.c's own strip mode; that side already carries this
 * same content verbatim per its own "khtpm_strip_codes.h, verbatim"
 * comment, so the header itself was left with exactly one real
 * consumer - this file - and no reason left to exist as its own file).
 *
 * khtpm_strip_codes.h — shared decimal action-code protocol between
 * the strip's own real click/key resolution (khtpm_core_render.c's
 * strip_main(), writer) and this file (reader, polls
 * strip_history.txt and dispatches into the existing ktb_* manager
 * API).
 *
 * Per khtpm-strip-parser-design.md §2 ("Keys in"), the wire format on
 * strip_history.txt is CHTPM's own real convention: one bare decimal
 * integer per line ("%d\n"), no prefix. This is the single place both
 * sides agree on what each integer means.
 *
 * Judgment call (not specified field-by-field in the design doc):
 * CHTPM's own history.txt carries raw X keycodes/ASCII, so low values
 * (0-127) are reserved for literal ASCII (digit chars '0'-'9' =
 * 48-57, BackSpace = 8, Return = 13, Escape = 27 — the same codes
 * XLookupString/XLookupKeysym already normalize to). Values >= 1000
 * are strip-specific resolved actions (arrow-equivalents, tab clicks,
 * shortcut clicks, close) that have no natural single-byte ASCII code,
 * using the same "resolved action, not raw coordinates" shape. */
#define KSC_BACKSPACE   8
#define KSC_ENTER       13
#define KSC_ESCAPE      27
/* digit codes: ASCII '0'..'9' == 48..57, pushed as-is via ktb_digit_push */

#define KSC_FOCUS_LEFT    1001
#define KSC_FOCUS_RIGHT   1002
#define KSC_CLOSE_QUIT    1003
/* Right-click "arm nav" (bug 1, 2026-08-11 live-test fix): mirrors
 * tp_taskbar.c's button==3 ButtonPress handling on both strip_win/win —
 * see ktb_nav_arm() in khtpm_taskbar_manager.h/.c. Sent instead of
 * KSC_TAB_BASE/KSC_HQ_HEADER_BASE when the click was a right-click. */
#define KSC_NAV_ARM       1004

/* Tab activate:   2000 + tab_idx   (idx in [0, KTB_MAX_TABS) ) */
#define KSC_TAB_BASE      2000
/* Shortcut run:   3000 + shortcut_idx (idx in [0, KTB_MAX_SHORTCUTS) ) */
#define KSC_SHORTCUT_BASE 3000

/* --- HQ popup menu (top-left window) + cli-io modal, added for the
 * khtpm_strip_parser port of tp_taskbar.c's second (HQ/user/file/desks)
 * window (2026-08-11). KSC_ENTER/KSC_ESCAPE/KSC_FOCUS_LEFT/KSC_FOCUS_RIGHT
 * above are REUSED here (not redefined) for hq-popup/cli-io navigation,
 * exactly like tp_taskbar.c's agent_relay_dispatch() reuses the same
 * (code==13)/(code==27) checks contextually depending on which modal is
 * active (cli-io > hq popup > armed nav, see that function's own comment
 * on dispatch order) - this file's own dispatch_code() replicates the
 * same precedence, so no separate "hq enter" / "hq escape" codes exist.
 * Printable ASCII (already reserved 0-127 per this comment's own convention
 * above) doubles as cli-io typed text when cliio_typing is active - again
 * mirrored from agent_relay_dispatch()'s cli-io branch, which filters the
 * same raw ASCII through cliio_key_allowed() rather than using a separate
 * "typed char" code range. */

/* Strip header cell click: 4000 + which, which = (cell index + 1) over the
 * full 15-cell strip (2026-08-11 pass 2, matches tp_taskbar.c's
 * load_strip_config()+cells[] order exactly): 1=HQ, 2=USER, 3=file,
 * 4=desks, 5=pals, 6=palettes, 7=edit, 8=player, 9=db, 10=plugins,
 * 11=menus, 12=store, 13=network, 14=ai, 15=date/time. See
 * khtpm_taskbar_manager.h's KtbState comment and
 * ktb_hq_open()/ktb_strip_user_activate() for what each which does. */
#define KSC_HQ_HEADER_BASE 4000
/* HQ/dyn popup row click (mouse only - keyboard uses digits + ENTER,
 * exactly like the bottom bar's own nav digit buffer):
 * 5000 + row_idx (idx in [0, KTB_LIVEDESK_DYN_MAX) ). */
#define KSC_HQ_ITEM_BASE   5000
/* The "?" cell (tutorials, D218) has the cell id number 19, ABOVE KTB_STRIP_N_CELLS (16): the strip counts the cells whose nav numbers it owns, and raising that count would shift every bottom-bar tab number. A header click code is therefore valid for 1..KTB_STRIP_N_CELLS or exactly the ? cell (found 2026-12-06: the click 4019 was silently dropped and the dropdown never opened). */
#define KTB_HELP_CELL_POS  19
static int ktb_is_header_cell(int n) { return (n >= 1 && n <= KTB_STRIP_N_CELLS) || n == KTB_HELP_CELL_POS; }
/* Absolute focus set (2026-09-06): 6000 + nav_index. The X11 strip
 * renderer (khtpm_core_render.c dock mode) owns its own on-screen
 * highlight cursor g_focus_nav; whenever a mouse click or arrow key
 * moves it, it relays 6000+g_focus_nav here so this manager's
 * strip_focus_cell / tab_focus_idx snap to the exact same cell with no
 * drift (relative FOCUS_LEFT/RIGHT could accumulate an offset once the
 * two cursors ever disagreed - the split-brain a user hit where the
 * taskbar showed cell 14 and the ASCII mirror showed cell 6). nav
 * 1..KTB_STRIP_N_CELLS = header cells; above that = a bottom-bar tab. */
#define KSC_SET_FOCUS_BASE 6000

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <time.h>
#if defined(__linux__)
#include <dirent.h>
#endif
#ifndef _WIN32
#include <sys/types.h>
#include <unistd.h>
#include <sys/wait.h>
#endif
#include "kh_boot_mark.h"   /* startup timeline marks -> #.desktop/boot_timeline.txt */

/* REAL BUG FIX 2026-08-18, direct user report ("its still staggering" /
 * "u need a much tighter investigation of parity of the entire tpmos
 * pipeline"): a flat 300ms poll here (this file) chained in series with
 * khtpm_strip_parser.c's OWN flat 300ms poll (the relay it reads from)
 * meant a single relay-injected action could take up to ~600ms to reach
 * strip_state.txt - confirmed live via a timed round-trip test, ~173ms
 * for one hop alone. TPMOS's real, canonical standard (read directly,
 * not guessed - !.TPMOS_ONBORD_BIBLE_10.md §3 "Active Pulse Throttling"):
 * "Active: usleep(16667) (~60 FPS) when input is detected or layout is in
 * focus. Idle: usleep(100000) (10 FPS) when not active." A flat 300ms
 * with no active/idle distinction at all was never the real standard -
 * this file (and its parser sibling) had silently drifted from it.
 * Fixed: dual-rate poll, matching TPMOS's own two constants exactly (not
 * approximated), switching to the active rate for a short hold window
 * after any real mutation - see ACTIVE_HOLD_TICKS below. */
#define POLL_INTERVAL_ACTIVE_USEC 16667
#define POLL_INTERVAL_IDLE_USEC   100000
/* How many idle-checked ticks to keep polling at the ACTIVE rate after the
 * last real mutation, before dropping back to IDLE - covers a burst of
 * several quick keystrokes (e.g. digit-accumulation) without re-triggering
 * per keystroke. 30 ticks * 16667us =~ 500ms of held-active polling after
 * the last real state change, a real, deliberate value (not TPMOS's own -
 * TPMOS's reference module loop doesn't need a hold window since it's
 * driven by a live input stream every tick; this poll loop only sees
 * DISCRETE mutation events, so a short hold avoids flapping instantly back
 * to idle between two keystrokes ~100-200ms apart). */
#define ACTIVE_HOLD_TICKS 30

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#  define ktb_getpid() ((int)GetCurrentProcessId())
#  include <sys/stat.h>
#else
#  include <unistd.h>
#  include <sys/stat.h>
#  include <sys/time.h>
#  define ktb_getpid() ((int)getpid())
#endif

static volatile sig_atomic_t g_running = 1;

#ifndef _WIN32
static void on_sigterm(int sig) { (void)sig; g_running = 0; }
#endif

/* POSIX rename(2) atomically REPLACES an existing destination. MinGW's CRT
 * rename() does not - it returns EEXIST when the destination exists, so a
 * bare rename(tmp, path) publishes the tmp exactly once (first tick) and
 * then silently fails forever, freezing the live file at its first
 * snapshot. write_small_file() below (strip_ui.txt, written every manager
 * tick) is the direct victim: the 2026-09-28 incident had strip_ui.txt
 * pinned to boot-time content while the manager kept writing fresh .tmp
 * files. MoveFileExA's MOVEFILE_REPLACE_EXISTING is the faithful Win32
 * spelling of POSIX rename's replace-existing contract, so route the
 * rename through it on Windows and keep the plain rename everywhere else. */
#ifdef _WIN32
static int ktb_atomic_rename(const char *oldp, const char *newp) {
    if (MoveFileExA(oldp, newp, MOVEFILE_REPLACE_EXISTING)) return 0;
    return -1;
}
#else
static int ktb_atomic_rename(const char *oldp, const char *newp) {
    return rename(oldp, newp);
}
#endif

static void path_join2(char *out, size_t n, const char *root, const char *rel) {
    size_t rl = strlen(root);
    if (rl > 0 && (root[rl - 1] == '/' || root[rl - 1] == '\\'))
        snprintf(out, n, "%s%s", root, rel);
    else
        snprintf(out, n, "%s/%s", root, rel);
}

/* Pipe-delimited strip_state.txt serializer. Per the design's resolved
 * decision (§5 "strip_state.txt schema"): TAB/SHORTCUT rows plus KEY|value
 * scalar rows, matching the house's own .pdl style (see desk_01.pdl /
 * livedesk_theme.pdl) rather than CHTPM's key=value convention. */
static size_t serialize_state(const KtbState *s, char *buf, size_t buf_sz) {
    size_t off = 0;
    for (int i = 0; i < s->n_tabs && off < buf_sz; i++) {
        int n = snprintf(buf + off, buf_sz - off, "TAB | %d | %d | %s | %s\n",
                          s->tabs[i].pid, s->tabs[i].nav, s->tabs[i].entity, s->tabs[i].path);
        if (n < 0) break;
        off += (size_t)n;
    }
    for (int i = 0; i < s->n_shortcuts && off < buf_sz; i++) {
        int n = snprintf(buf + off, buf_sz - off, "SHORTCUT | %s | %s\n",
                          s->shortcuts[i].glyph, s->shortcuts[i].command);
        if (n < 0) break;
        off += (size_t)n;
    }
    /* HQITEM rows: the currently-open HQ menu's rows, per the design's
     * pipe-delimited schema convention. Empty (0 rows) whenever hq_open
     * is 0 - the parser draws only the header buttons in that case. */
    for (int i = 0; i < s->hq_n_menu && off < buf_sz; i++) {
        int n = snprintf(buf + off, buf_sz - off, "HQITEM | %s | %s | %d\n",
                          s->hq_menu[i].label, s->hq_menu[i].command, s->hq_menu[i].nav);
        if (n < 0) break;
        off += (size_t)n;
    }
    if (off < buf_sz) {
        int n = snprintf(buf + off, buf_sz - off,
                          "KEY | theme_bg | %s\n"
                          "KEY | theme_fg | %s\n"
                          "KEY | digit_buf | %s\n"
                          "KEY | tab_focus_idx | %d\n"
                          "KEY | nav_armed | %d\n"
                          "KEY | n_tabs | %d\n"
                          "KEY | n_shortcuts | %d\n"
                          "KEY | hq_open | %d\n"
                          "KEY | hq_n_menu | %d\n"
                          "KEY | hq_focus | %d\n"
                          "KEY | cliio_active | %d\n"
                          "KEY | cliio_typing | %d\n"
                          "KEY | cliio_op | %s\n"
                          "KEY | cliio_buffer | %s\n"
                          "KEY | cliio_focus | %d\n"
                          "KEY | strip_focus_cell | %d\n"
                          "KEY | cliio_label | %s\n",
                          s->theme_bg, s->theme_fg, s->digit_buf,
                          s->tab_focus_idx, s->nav_armed, s->n_tabs, s->n_shortcuts,
                          s->hq_open, s->hq_n_menu, s->hq_focus,
                          s->cliio_active, s->cliio_typing, s->cliio_op,
                          s->cliio_buffer, s->cliio_focus, s->strip_focus_cell,
                          /* cliio_label: the layout's <cli_io label="${cliio_label}"/>
                           * needs a display label, and khtpm_strip_layout.c has no
                           * per-tag conditional logic (out of the locked 5-tag
                           * vocabulary) to derive one from cliio_op itself — so the
                           * manager, which already knows the op, computes it here,
                           * same as it already computes every other markup-fragment
                           * VAR this pass adds. new-user-id/new-user-name added
                           * 2026-08-11 for the USER cell signup flow (see
                           * ktb_cliio_open_new_user()'s header comment). */
                          (strcmp(s->cliio_op, "save-as") == 0) ? "new session" :
                          (strcmp(s->cliio_op, "new-user-id") == 0) ? "new user - enter user id" :
                          (strcmp(s->cliio_op, "new-user-name") == 0) ? "new user - enter display name" :
                          "rename desk");
        if (n > 0) off += (size_t)n;
    }
    if (off >= buf_sz) off = buf_sz - 1;
    buf[off] = '\0';
    return off;
}

/* ---------------------------------------------------------------------
 * Markup-fragment VAR files — khtpm_strip_layout.c's ${var} substitution
 * (ported from chtpm_parser.c's own substitute_vars_naked()/set_var()
 * pattern, see khtpm-strip-parser-SCOPE.md's "manager pre-renders markup
 * fragments" section) needs strip_tabs/strip_shortcuts/strip_hq_items as
 * single string values. Multi-line-value decision (SCOPE.md's own
 * necessitation, left open there as "(a) escaped-newline row vs. (b) one
 * small file per VAR"): RESOLVED AS (b), one file per VAR
 * (strip_var_tabs.txt / strip_var_shortcuts.txt / strip_var_hqitems.txt),
 * following the scope doc's own stated lean ("simpler to implement
 * correctly and matches the house's general preference for one-concern-
 * per-file") — no concrete reason surfaced during implementation to prefer
 * (a) instead. These are ADDITIVE to strip_state.txt's existing TAB/
 * SHORTCUT/HQITEM rows (kept for compatibility/debugging, per SCOPE.md's
 * "can stay" option — nothing currently reads them besides the old
 * hardcoded parser this pass replaces, but removing them isn't necessary
 * either and keeps this file's diff smaller).
 * ------------------------------------------------------------------- */
static void write_small_file(const char *house_root, const char *rel_path, const char *buf) {
    char path[KTB_PATH_BUF], tmp[KTB_PATH_BUF];
    path_join2(path, sizeof(path), house_root, rel_path);
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fputs(buf, f);
    fclose(f);
    /* REAL FIX 2026-09-13 (direct live incident: "some entities are
     * missing again... this didn't used to happen"): this used to
     * remove(path) THEN rename(tmp, path) - two separate syscalls, NOT
     * atomic. POSIX rename() already atomically REPLACES an existing
     * destination in one step; the preceding remove() only opened a
     * real window where path genuinely doesn't exist on disk at all.
     * strip_ui.txt (this function's main real caller, written on every
     * manager tick) is read by khtpm_core_render.c's parse_chtpm() via
     * a plain fopen(path, "r") for BOTH the header window and the dock
     * bottom peer - a reader's fopen() landing in that gap gets ENOENT,
     * parse_chtpm() returns NULL, and (for the dock peer specifically)
     * g_dock_peer was NULLed with no automatic retry, silently freezing
     * the bottom bar's last-painted pixels since nothing repaints a
     * NULL peer - exactly the live symptom, worst during rapid entity
     * churn (fast successive writes = more ENOENT windows to hit).
     * Every other writer in this codebase (livedesk_registry_add, etc.)
     * already does the correct fopen+rename-only pattern; this was the
     * one outlier. Real fix: drop the redundant remove(), let rename()
     * do its one real atomic job. */
    ktb_atomic_rename(tmp, path);
}

/* LOAD GUARD (2026-10-12, owner: "show cpu % on the top bar, and a warning if too many windows are open" after an overheat crash): the label that the CPU cell shows ("%35", "!%92" when a limit is passed). Limits are keys of #.desktop/livedesk_taskbar.pdl (warn_windows 6, warn_cpu 85, warn_temp 80;
 * 0 turns one off). House CPU standard: a long-lived process gates its expensive work with an in-memory CLOCK_MONOTONIC gate: sampled at most every 2 s (the /proc window scan every 4 s),
 * the CPU figure rounded to 5% steps so the dock republishes only when the label really changes. System-wide CPU = delta of /proc/stat; temperature = the hottest thermal zone; windows = processes
 * named khtpm_core_render (every khtpm window). Linux only: elsewhere the label stays empty and the cell is hidden. */
static char g_load_label[96] = "";
static int g_load_warn = 0;
static int ktb_load_sample(const char *house_root) {
#if defined(__linux__)
    static struct timespec last; static unsigned long long p_busy = 0, p_tot = 0; static int wins = 0, cpu = 0, temp = 0; static int win_tick = 0;
    struct timespec now; clock_gettime(CLOCK_MONOTONIC, &now);
    double el = (double)(now.tv_sec - last.tv_sec) * 1000.0 + (double)(now.tv_nsec - last.tv_nsec) / 1e6;
    if (last.tv_sec != 0 && el < 2000.0) return 0;
    last = now;
    { FILE *f = fopen("/proc/stat", "r"); if (f) { unsigned long long u = 0, n = 0, sy = 0, id = 0, io = 0, ir = 0, so = 0, st = 0;
        if (fscanf(f, "cpu %llu %llu %llu %llu %llu %llu %llu %llu", &u, &n, &sy, &id, &io, &ir, &so, &st) >= 4) {
            unsigned long long tot = u + n + sy + id + io + ir + so + st, busy = tot - id - io;
            if (p_tot && tot > p_tot) cpu = (int)((busy - p_busy) * 100ULL / (tot - p_tot));
            p_busy = busy; p_tot = tot; }
        fclose(f); } }
    { int hot = 0; for (int z = 0; z < 16; z++) { char tp[96]; snprintf(tp, sizeof(tp), "/sys/class/thermal/thermal_zone%d/temp", z); FILE *f = fopen(tp, "r"); if (!f) continue; int mt = 0; if (fscanf(f, "%d", &mt) == 1 && mt / 1000 > hot) hot = mt / 1000; fclose(f); } temp = hot; }
    if (win_tick++ % 2 == 0) { int cnt = 0; DIR *d = opendir("/proc"); if (d) { struct dirent *e; while ((e = readdir(d))) { if (e->d_name[0] < '1' || e->d_name[0] > '9') continue;
            char cp[300], cm[32] = ""; snprintf(cp, sizeof(cp), "/proc/%s/comm", e->d_name); FILE *f = fopen(cp, "r"); if (!f) continue; if (fgets(cm, sizeof(cm), f)) { cm[strcspn(cm, "\n")] = 0; if (!strcmp(cm, "khtpm_core_rend")) {
                /* the header and the hotbar are always open: they are not "too many windows" (owner 2026-10-12: red at 10% CPU, the count sat at 4-5 with only the always-on bars and two boards) */
                char kp[300], ka[1024] = ""; snprintf(kp, sizeof(kp), "/proc/%s/cmdline", e->d_name); FILE *kf = fopen(kp, "r"); if (kf) { size_t kn = fread(ka, 1, sizeof(ka) - 1, kf); fclose(kf); for (size_t ki = 0; ki < kn; ki++) if (!ka[ki]) ka[ki] = ' '; ka[kn] = 0; }
                if (!strstr(ka, "khtpm_strip_header") && !strstr(ka, "hotbar-desk.xhtpm")) cnt++; } } fclose(f); }
        closedir(d); wins = cnt; } }
    int wl = 7, cl = 85, tl = 80; { char pdl[KTB_PATH_BUF], v[16]; snprintf(pdl, sizeof(pdl), "%s/#.desktop/livedesk_taskbar.pdl", house_root);
        v[0] = 0; read_key_value(pdl, "warn_windows", v, sizeof(v)); if (v[0]) wl = atoi(v); v[0] = 0; read_key_value(pdl, "warn_cpu", v, sizeof(v)); if (v[0]) cl = atoi(v); v[0] = 0; read_key_value(pdl, "warn_temp", v, sizeof(v)); if (v[0]) tl = atoi(v); }
    int cp5 = (cpu + 2) / 5 * 5; if (cp5 > 100) cp5 = 100;
    /* hysteresis (owner: the top bar flickered when the CPU hovered at the limit): once warning, stay warning until every figure is clearly below its limit (10 points / 2 windows / 5 degrees lower; windows = the open windows other than the header and the hotbar) */
    int warn = (wl > 0 && wins >= wl) || (cl > 0 && cpu >= cl) || (tl > 0 && temp >= tl);
    if (!warn && g_load_warn) warn = (wl > 0 && wins >= wl - 2) || (cl > 0 && cpu >= cl - 10) || (tl > 0 && temp >= tl - 5);
    char lab[96]; snprintf(lab, sizeof(lab), warn ? "!%%%d" : "%%%d", cp5);      /* just the number (owner: "%<#>" next to the pid); the warning reasons (windows, temperature) only turn it red */
    /* Return bits: 1 = the label changed (reported at most every 10 s: the windows follow it through the load marker), 2 = the warning flipped (reported at once). The dock header is republished ONLY on bit 2: a
     * republish of the whole strip every 2 s made the top bar flicker (2026-10-12 owner bug), so its % follows the existing once-a-minute datetime publish. */
    static struct timespec last_rep; int r = 0;
    int lab_changed = strcmp(lab, g_load_label) != 0, warn_flip = warn != g_load_warn;
    double since = (double)(now.tv_sec - last_rep.tv_sec) * 1000.0 + (double)(now.tv_nsec - last_rep.tv_nsec) / 1e6;
    if (warn_flip) r |= 2;
    if (warn_flip || (lab_changed && (last_rep.tv_sec == 0 || since >= 10000.0))) { r |= 1; last_rep = now; snprintf(g_load_label, sizeof(g_load_label), "%s", lab); g_load_warn = warn; }
    return r;
#else
    (void)house_root; return 0;
#endif
}

static void format_datetime(char *out, size_t out_sz, const char *lang) {
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    if (!tm_info) { snprintf(out, out_sz, "??:??"); return; }

    if (lang && strcmp(lang, "zh") == 0) {
          static const char *zh_wday[] = { "\xe6\x97\xa5", "\xe4\xb8\x80", "\xe4\xba\x8c", "\xe4\xb8\x89", "\xe5\x9b\x9b", "\xe4\xba\x94", "\xe5\x85\xad" };
        int year = tm_info->tm_year + 1900;
        int mon = tm_info->tm_mon + 1;
        int mday = tm_info->tm_mday;
        snprintf(out, out_sz, "%04d\xe5\xb9\xb4%02d\xe6\x9c\x88%02d\xe6\x97\xa5 \xe6\x98\x9f\xe6\x9c\x9f%s %02d:%02d",
                 year, mon, mday,
                 zh_wday[tm_info->tm_wday],
                 tm_info->tm_hour, tm_info->tm_min);
    } else {
        strftime(out, out_sz, "%Y-%m-%d %H:%M %a", tm_info);
    }
}

static void publish_var_fragments(const KtbState *s, const char *house_root) {
    char frag[48 * 1024];
    size_t off;

    /* strip_tabs: one <button label="N. entity" onClick="TAB:i"/> per tab,
     * matching khtpm_strip_header.chtpm/khtpm_strip_bottom.chtpm's onClick
     * dispatch convention (TAB:i -> KSC_TAB_BASE+i in khtpm_strip_parser.c).
     *
     * sprite="<entity dir>" (2026-08-11, "i want to put sprites back"):
     * carries s->tabs[i].path straight through as a new attribute — the
     * SAME path tp_taskbar.c's own tab_sprite(tabs[i].path) reads (that
     * function appends "/sprite.csv" itself, confirmed by reading it in
     * full; not duplicated here). khtpm_strip_layout.c's generic attribute
     * parser now recognizes "sprite" (see its own LAY_SPRITE_LEN comment)
     * and khtpm_strip_parser.c's draw_bottom() loads/blits it via its own
     * port of tab_sprite()/blit_tab_sprite(). Emitted unconditionally (even
     * when the entity has no sprite.csv) — the parser's tab_sprite() falls
     * back to text-only on a missing/unreadable file, matching legacy's own
     * "never a crash" contract, so no existence check is needed here. */
    off = 0;
    for (int i = 0; i < s->n_tabs && off < sizeof(frag); i++) {
        /* REAL FIX 2026-09-04 - same "N. " label-baking bug fixed just
         * above in the live tab_%d_label path (see that fix's own
         * header comment). khtpm_strip_parser.c (the Linux consumer
         * this comment block's own header references) doesn't exist in
         * this tree anymore - only khtpm_strip_parser_win.c (Windows)
         * does, confirming this whole publish_var_fragments() fragment
         * is dead on Linux today. Left in place (not this fix's scope
         * to remove dead code), but changed for consistency so it
         * doesn't silently reintroduce the same duplicate-number bug
         * if it's ever revived. */
        int n = snprintf(frag + off, sizeof(frag) - off,
                          "<button label=\"%s\" onClick=\"TAB:%d\" sprite=\"%s\"/>",
                          s->tabs[i].entity, i, s->tabs[i].path);
        if (n < 0) break;
        off += (size_t)n;
    }
    if (off >= sizeof(frag)) off = sizeof(frag) - 1;
    frag[off] = '\0';
    write_small_file(house_root, "#.desktop/strip_var_tabs.txt", frag);

    /* strip_shortcuts: one <button label="glyph" onClick="SHORTCUT:i"/> per
     * shortcut (SHORTCUT:i -> KSC_SHORTCUT_BASE+i). */
    off = 0;
    for (int i = 0; i < s->n_shortcuts && off < sizeof(frag); i++) {
        int n = snprintf(frag + off, sizeof(frag) - off,
                          "<button label=\"%s\" onClick=\"SHORTCUT:%d\"/>",
                          s->shortcuts[i].glyph, i);
        if (n < 0) break;
        off += (size_t)n;
    }
    if (off >= sizeof(frag)) off = sizeof(frag) - 1;
    frag[off] = '\0';
    write_small_file(house_root, "#.desktop/strip_var_shortcuts.txt", frag);

    /* strip_hq_items: one <button label=".." onClick="HQITEM:i"/> per row
     * of whichever cell's submenu is currently open (hq_menu[] is reused
     * across cells — see khtpm_taskbar_manager.h's KtbState comment).
     * Empty string when hq_open==0, matching the layout's own "only the
     * currently-ACTIVATEd cell's row renders" ACTIVATE-scope behavior —
     * the parser never shows this content unless some cell is actually
     * active, so an empty var here for the closed case is never visible
     * even if it briefly lags a state transition. */
    off = 0;
    if (s->hq_open) {
        /* REAL FIX 2026-08-30, direct live report ("pals entity in
         * 5.pals tb dropdown aren't actually drawing the pals pngs...
         * tb shows emojis and pngs already for user, and pid (clock)
         * see? why cant they use same?"). Direct hit: the real,
         * generic sprite mechanism (khtpm_strip_layout.c's
         * lay_get_sprite()/khtpm_strip_parser.c's tab_sprite()+
         * blit_tab_sprite()) already draws real sprite.csv images for
         * ANY button element that carries a real sprite="<dir>"
         * attribute - the strip_tabs fragment above already emits one
         * per tab (line ~234), and the header's own avatar cell does
         * too (via ${avatar_dir}). This HQITEM fragment (every HQ
         * popup's rows - session/desk/pals/etc., hq_menu[] is reused
         * across cells) never emitted one AT ALL, so every popup row
         * fell back to plain text-only, pals included - not a missing
         * drawing capability, just a missing attribute on this one
         * fragment. Fixed here, scoped to ONLY the pals cell
         * (ktb_hq_open()'s own real "which" value, confirmed via
         * khtpm_taskbar_manager.h's own "hq_open is 0 (closed) or
         * which" comment) - every other cell's rows (session/desk/etc.)
         * have no real per-row image and keep their exact current
         * text-only rendering, unaffected.
         *
         * REAL FIX 2026-09-17, direct live report ("h-ai... clock...
         * dropdown missing") led to finding this same stale-5 bug in
         * TWO places (this one + publish_strip_ui()'s own duplicate
         * check) - pals moved from 5 to 6 when 5.menu was inserted
         * 2026-09-14, this comment's own citation was already stale
         * the day it was written. Now resolves via ktb_cell_id() (the
         * real, data-declared position->id lookup,
         * livedesk_header_cell_ids.txt's own "6|pals" row) first, the
         * literal 6 kept only as the fallback for a missing/deleted
         * row - same incremental-adoption convention as
         * ktb_hq_open()'s own cid-first dispatch. */
        int is_pals = (strcmp(ktb_cell_id(s, s->hq_open), "pals") == 0 || s->hq_open == 6);
        char pals_root[KTB_PATH_BUF] = "";
        if (is_pals) livedesk_pals_root(s->house_root, pals_root, sizeof(pals_root));
        for (int i = 0; i < s->hq_n_menu && off < sizeof(frag); i++) {
            int n;
            /* command is "livedesk:pal:<name>" for every real pals row
             * (livedesk_build_pals_menu()'s own format, see that
             * function) - the trailing "Cancel" row's command is empty
             * and correctly falls through to the no-sprite branch. */
            if (is_pals && pals_root[0] && strncmp(s->hq_menu[i].command, "livedesk:pal:", 13) == 0) {
                n = snprintf(frag + off, sizeof(frag) - off,
                              "<button label=\"%s\" onClick=\"HQITEM:%d\" sprite=\"%s/%s\"/>",
                              s->hq_menu[i].label, i, pals_root, s->hq_menu[i].command + 13);
            } else if (strcmp(s->hq_menu[i].command, "livedesk:zorder-toggle") == 0) {
                /* REAL, NEW 2026-09-01 - the global always-on-top ("@")
                 * row. Emitted with a special onClick (not HQITEM:i) so
                 * the strip parser handles it locally with X (the parser
                 * owns g_dpy; this manager has NO Xlib access by design,
                 * see ktb_activate_tab()'s own comment chain). The label
                 * reflects the live mode, kept fresh in s->zorder_above
                 * by ktb_load_zorder_mode() on each reload. */
                if (s->zorder_above) {
                    n = snprintf(frag + off, sizeof(frag) - off,
                                  "<button label=\"@ always-on-top: ON\" onClick=\"ZORDER_TOGGLE\"/>");
                } else {
                    n = snprintf(frag + off, sizeof(frag) - off,
                                  "<button label=\"@ always-on-top: OFF\" onClick=\"ZORDER_TOGGLE\"/>");
                }
            } else {
                n = snprintf(frag + off, sizeof(frag) - off,
                              "<button label=\"%s\" onClick=\"HQITEM:%d\"/>",
                              s->hq_menu[i].label, i);
            }
            if (n < 0) break;
            off += (size_t)n;
        }
    }
    if (off >= sizeof(frag)) off = sizeof(frag) - 1;
    frag[off] = '\0';
    write_small_file(house_root, "#.desktop/strip_var_hqitems.txt", frag);

    /* Real gap fix (2026-08-11, direct request: "the button vars for
     * user/file/desk") — live username / file / desks labels, same
     * write_small_file() pattern as the three fragments above. Called
     * unconditionally each publish, matching tp_taskbar.c's own
     * once-a-second re-check-and-compare-before-redraw cadence in spirit
     * (this file's own publish cadence already gates on real state
     * changes via dispatch_code(), so no extra staleness guard needed
     * here — a cheap shell-out + string compare-free re-write each time
     * state actually changes is fine). */
    {
        /* KTB_PATH_BUF, not 256 — ktb_get_avatar_dir() builds a full
         * house_root-prefixed path, and this house's real paths are long
         * (deep emoji-segmented directories) — 256 would silently
         * truncate it, pointing tab_sprite() at a broken path. */
        char label[KTB_PATH_BUF];
        ktb_get_username(s, label, sizeof(label));
        write_small_file(house_root, "#.desktop/strip_var_username.txt", label);
        ktb_get_file_label(s, label, sizeof(label));
        write_small_file(house_root, "#.desktop/strip_var_file_label.txt", label);
        ktb_get_desks_label(s, label, sizeof(label));
        write_small_file(house_root, "#.desktop/strip_var_desks_label.txt", label);
        ktb_get_avatar_dir(s, label, sizeof(label));
        write_small_file(house_root, "#.desktop/strip_var_avatar_dir.txt", label);

        /* datetime — live-formatted date/time, updated every dispatch.
         * Read language from livedesk_taskbar.pdl's datetime_lang key
         * (default: zh for Chinese, en for English). */
        char pdl_path[KTB_PATH_BUF];
        snprintf(pdl_path, sizeof(pdl_path), "%s/#.desktop/livedesk_taskbar.pdl", house_root);
        char datetime_lang[16] = "zh";
        read_key_value(pdl_path, "datetime_lang", datetime_lang, sizeof(datetime_lang));
        char datetime_str[128];
        format_datetime(datetime_str, sizeof(datetime_str), datetime_lang);
        write_small_file(house_root, "#.desktop/strip_var_datetime.txt", datetime_str);
    }
}

static void write_strip_state(const char *house_root, const char *buf) {
    char path[KTB_PATH_BUF], tmp[KTB_PATH_BUF];
    path_join2(path, sizeof(path), house_root, "#.desktop/strip_state.txt");
    path_join2(tmp, sizeof(tmp), house_root, "#.desktop/strip_state.txt.tmp");
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fputs(buf, f);
    fclose(f);
    ktb_atomic_rename(tmp, path);
}

/* Mirrors CHTPM's frame_changed.txt touch-signal (chtpm_parser.c's four
 * fopen(..., "a") appenders): a growing file is the whole signal, the byte
 * value itself is irrelevant. */
static void touch_frame_changed(const char *house_root) {
    char path[KTB_PATH_BUF];
    path_join2(path, sizeof(path), house_root, "#.desktop/strip_frame_changed.txt");
    FILE *f = fopen(path, "a");
    if (f) { fputc('x', f); fclose(f); }
}

static void xml_esc(const char *in, char *out, size_t out_sz) {
    size_t o = 0;
    for (; *in && o + 8 < out_sz; in++) {
        if (*in == '&') { memcpy(out + o, "&amp;", 5); o += 5; }
        else if (*in == '<') { memcpy(out + o, "&lt;", 4); o += 4; }
        else if (*in == '>') { memcpy(out + o, "&gt;", 4); o += 4; }
        else if (*in == '"') { memcpy(out + o, "&quot;", 6); o += 6; }
        else out[o++] = *in;
    }
    out[o] = '\0';
}

static void ui_put(char *buf, size_t *off, size_t cap, const char *key, const char *val) {
    char esc[2048];
    int n;
    xml_esc(val ? val : "", esc, sizeof(esc));
    if (*off >= cap) return;
    n = snprintf(buf + *off, cap - *off, "%s=%s\n", key, esc);
    if (n > 0) *off += (size_t)n;
}


/* The process calls of ktb_layout_autosave(), one twin per OS (2026-12-24).
 * layout_save_busy(): 1 while the last save is still running (reaps it when it ended).
 * layout_save_start(): run `<op> save <house> <out> --xgeom` with no window and no output. A missing op starts nothing. */
#ifdef _WIN32
static HANDLE g_layout_child = NULL;
static int layout_save_busy(void) {
    if (!g_layout_child) return 0;
    if (WaitForSingleObject(g_layout_child, 0) == WAIT_TIMEOUT) return 1;
    CloseHandle(g_layout_child);
    g_layout_child = NULL;
    return 0;
}
static void layout_save_start(const char *op, const char *house_root, const char *out) {
    char exe[KTB_PATH_BUF], cmd[KTB_PATH_BUF * 4];
    wchar_t wexe[KTB_PATH_BUF], wcmd[KTB_PATH_BUF * 4];
    size_t n = strlen(op);
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    if (n > 3 && strcmp(op + n - 3, ".+x") == 0) n -= 3;      /* Linux "x.+x" is "x.exe" here */
    snprintf(exe, sizeof(exe), "%.*s.exe", (int)n, op);
    if (!MultiByteToWideChar(CP_UTF8, 0, exe, -1, wexe, KTB_PATH_BUF)) return;
    if (GetFileAttributesW(wexe) == INVALID_FILE_ATTRIBUTES) return;
    snprintf(cmd, sizeof(cmd), "\"%s\" save \"%s\" \"%s\" --xgeom", exe, house_root, out);
    if (!MultiByteToWideChar(CP_UTF8, 0, cmd, -1, wcmd, KTB_PATH_BUF * 4)) return;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    ZeroMemory(&pi, sizeof(pi));
    if (!CreateProcessW(wexe, wcmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) return;
    CloseHandle(pi.hThread);
    g_layout_child = pi.hProcess;
}
#else
static pid_t g_layout_child = 0;
static int layout_save_busy(void) {
    if (g_layout_child > 0 && waitpid(g_layout_child, NULL, WNOHANG) == g_layout_child) {
        g_layout_child = 0;
    }
    return g_layout_child > 0;
}
static void layout_save_start(const char *op, const char *house_root, const char *out) {
    if (access(op, X_OK) != 0) {
        return;
    }
    g_layout_child = fork();
    if (g_layout_child == 0) {
        if (!freopen("/dev/null", "w", stdout) || !freopen("/dev/null", "w", stderr)) {
            _exit(126);
        }
        execl(op, op, "save", house_root, out, "--xgeom", (char *)NULL);
        _exit(127);
    }
    if (g_layout_child < 0) {
        g_layout_child = 0;
    }
}
#endif

/* 2026-12-21 (owner: "they should be saved and auto restart"): remember where the book windows are. Runs the shared op `win_layout_op save --xgeom` in a plain child (short-lived: no setsid, no registry row; reaped here with waitpid) at most once a minute, and at once when the number of windows changed. The op keeps the old file when no book window is open. Data switch: livedesk_taskbar.pdl `layout_autosave | 0` turns it off (absent or 1 = on). */
static void ktb_layout_autosave(const char *house_root, int windows_changed) {
    static struct timespec last;
    struct timespec now;
    if (layout_save_busy()) {
        return;
    }
    clock_gettime(CLOCK_MONOTONIC, &now);
    double ms = (now.tv_sec - last.tv_sec) * 1000.0 + (now.tv_nsec - last.tv_nsec) / 1e6;
    if (!windows_changed && last.tv_sec != 0 && ms < 60000.0) {
        return;
    }
    last = now;
    char pdl[KTB_PATH_BUF], v[16] = "", op[KTB_PATH_BUF], out[KTB_PATH_BUF];
    snprintf(pdl, sizeof(pdl), "%s/#.desktop/livedesk_taskbar.pdl", house_root);
    read_key_value(pdl, "layout_autosave", v, sizeof(v));
    if (v[0] && atoi(v) == 0) {
        return;
    }
    snprintf(op, sizeof(op), "%s/&.widgits/_shared-lib/ops/+x/win_layout_op.+x", house_root);
    snprintf(out, sizeof(out), "%s/#.desktop/window_layout.pdl", house_root);
    layout_save_start(op, house_root, out);
}

static void publish_strip_ui(const KtbState *s, const char *house_root) {
    char body[96 * 1024], key[64], relay[KTB_PATH_BUF], act[KTB_PATH_BUF];
    char user_lab[KTB_PATH_BUF], file_lab[KTB_PATH_BUF], desks_lab[KTB_PATH_BUF];
    char avatar[KTB_PATH_BUF], dt[128], drop[64];
    size_t off = 0;
    int i;
    snprintf(relay, sizeof(relay),
             "%s/_.monads/_.livedesk-taskbar/ops/strip_relay.sh", house_root);
    ktb_get_username(s, user_lab, sizeof(user_lab));
    ktb_get_file_label(s, file_lab, sizeof(file_lab));
    ktb_get_desks_label(s, desks_lab, sizeof(desks_lab));
    ktb_get_avatar_dir(s, avatar, sizeof(avatar));
    {
        char pdl_path[KTB_PATH_BUF], datetime_lang[16] = "zh";
        snprintf(pdl_path, sizeof(pdl_path), "%s/#.desktop/livedesk_taskbar.pdl", house_root);
        read_key_value(pdl_path, "datetime_lang", datetime_lang, sizeof(datetime_lang));
        format_datetime(dt, sizeof(dt), datetime_lang);
    }
    drop[0] = '\0';
    /* REAL FIX 2026-09-17, direct live report ("clock entered active
     * mode (shows '^' and locks to number)... doesn't show a
     * dropdown") - same stale-numbering class as khtpm_taskbar_
     * manager.c's own notes-row fallback switch (fixed same day), but
     * here it silently broke every dropdown for the highest-numbered
     * cell: hardcoded `<= 15` predates 5.menu's 2026-09-14 insertion
     * (which pushed clock from 15 to 16) - hq_open==16 (clock) failed
     * this check, so drop_target published EMPTY. The xhtpm template's
     * dropdown-child rows (target_id="${drop_target}") then had
     * nowhere to attach and never rendered, even though n_hqitems
     * itself was correct - the cell's own nav focus still highlighted
     * (the "^"), because THAT'S driven by hq_open directly, not
     * drop_target. Real fix: use the real shared cell-count macro,
     * not another hand-counted literal - the exact bug class this
     * literal already was. */
    if (ktb_is_header_cell(s->hq_open))
        snprintf(drop, sizeof(drop), "strip-cell-%d", s->hq_open);

    ui_put(body, &off, sizeof(body), "username", user_lab);
    ui_put(body, &off, sizeof(body), "file_label", file_lab);
    ui_put(body, &off, sizeof(body), "desks_label", desks_lab);
    ui_put(body, &off, sizeof(body), "avatar_dir", avatar);
    ui_put(body, &off, sizeof(body), "datetime", dt);
    ui_put(body, &off, sizeof(body), "cpu_label", g_load_label);      /* the CPU / temperature / window-count cell; cpu_ok and cpu_warn pick the calm or the red cell (show=) */
    ui_put(body, &off, sizeof(body), "cpu_ok", g_load_label[0] && !g_load_warn ? "1" : "");
    ui_put(body, &off, sizeof(body), "cpu_warn", g_load_warn ? "1" : "");
    ui_put(body, &off, sizeof(body), "drop_target", drop);

    {
        char nbuf[16];
        snprintf(nbuf, sizeof(nbuf), "%d", s->hq_open ? s->hq_n_menu : 0);
        ui_put(body, &off, sizeof(body), "n_hqitems", nbuf);
    }
    if (s->hq_open) {
        /* REAL FIX 2026-09-17, same stale-numbering drift as
         * publish_strip_ui()'s own drop_target check just above -
         * pals moved from 5 to 6 when 5.menu was inserted 2026-09-14.
         * This one didn't break the dropdown itself (that's driven by
         * n_hqitems/drop_target, already correct), just meant pals
         * rows never got their real per-pal sprite icon (is_pals was
         * true for "menu" instead of "pals"). Now resolves via
         * ktb_cell_id() first, literal 6 kept as fallback - see the
         * other is_pals site's own header comment for the full
         * reasoning. */
        int is_pals = (strcmp(ktb_cell_id(s, s->hq_open), "pals") == 0 || s->hq_open == 6);
        char pals_root[KTB_PATH_BUF] = "";
        if (is_pals) livedesk_pals_root(s->house_root, pals_root, sizeof(pals_root));
        for (i = 0; i < s->hq_n_menu; i++) {
            char spr[KTB_PATH_BUF] = "";
            const char *lab = s->hq_menu[i].label;
            char zlab[64];
            if (is_pals && pals_root[0] &&
                strncmp(s->hq_menu[i].command, "livedesk:pal:", 13) == 0)
                snprintf(spr, sizeof(spr), "%s/%s", pals_root, s->hq_menu[i].command + 13);
            if (strcmp(s->hq_menu[i].command, "livedesk:zorder-toggle") == 0) {
                snprintf(zlab, sizeof(zlab), "@ always-on-top: %s",
                         s->zorder_above ? "ON" : "OFF");
                lab = zlab;
                snprintf(key, sizeof(key), "hi_%d_label", i);
                ui_put(body, &off, sizeof(body), key, lab);
                snprintf(key, sizeof(key), "hi_%d_sprite", i);
                ui_put(body, &off, sizeof(body), key, "");
                snprintf(key, sizeof(key), "hi_%d_cmd", i);
                ui_put(body, &off, sizeof(body), key, "ZORDER_TOGGLE");
            } else {
                snprintf(key, sizeof(key), "hi_%d_label", i);
                ui_put(body, &off, sizeof(body), key, lab);
                snprintf(key, sizeof(key), "hi_%d_sprite", i);
                ui_put(body, &off, sizeof(body), key, spr);
                snprintf(act, sizeof(act), "'%s' %d", relay, 5000 + i);
                snprintf(key, sizeof(key), "hi_%d_cmd", i);
                ui_put(body, &off, sizeof(body), key, act);
            }
        }
    }

    {
        char nbuf[16];
        snprintf(nbuf, sizeof(nbuf), "%d", s->n_tabs);
        ui_put(body, &off, sizeof(body), "n_tabs", nbuf);
    }
    for (i = 0; i < s->n_tabs; i++) {
        char lab[KTB_PATH_BUF];
        /* REAL FIX 2026-09-04, direct live report ("tb still has issues
         * with nav color... navs are white but no black background")
         * - root cause was NOT a color/chip bug at all: this row baked
         * "N. " into the label TEXT itself (plain, unchipped label
         * text), while khtpm_core_render.c's generic nav-badge system
         * ALSO independently numbers this same item (confirmed via a
         * live frame dump - nav_index was already correctly 16, 17...
         * for these exact items) and draws ITS OWN numbered badge, with
         * the real dark #141414 chip, right next to it. The visible
         * "16. cursword" the report describes was the plain baked-in
         * label text, not the (correctly chipped, just easy to miss
         * next to its own duplicate) real badge. Fix: stop duplicating
         * the number here - publish the plain entity name, exactly like
         * the hqwin row above (hi_%d_label, never number-prefixed) that
         * already renders its badges correctly - and let the one real,
         * generic badge mechanism be the only place a number appears. */
        snprintf(lab, sizeof(lab), "%s", s->tabs[i].entity);
        snprintf(key, sizeof(key), "tab_%d_label", i);
        ui_put(body, &off, sizeof(body), key, lab);
        snprintf(key, sizeof(key), "tab_%d_sprite", i);
        ui_put(body, &off, sizeof(body), key, s->tabs[i].path);
        snprintf(act, sizeof(act), "'%s' %d", relay, 2000 + i);
        snprintf(key, sizeof(key), "tab_%d_action", i);
        ui_put(body, &off, sizeof(body), key, act);
    }

    {
        char nbuf[16];
        snprintf(nbuf, sizeof(nbuf), "%d", s->n_shortcuts);
        ui_put(body, &off, sizeof(body), "n_sc", nbuf);
    }
    for (i = 0; i < s->n_shortcuts; i++) {
        snprintf(key, sizeof(key), "sc_%d_label", i);
        ui_put(body, &off, sizeof(body), key, s->shortcuts[i].glyph);
        snprintf(act, sizeof(act), "'%s' %d", relay, 3000 + i);
        snprintf(key, sizeof(key), "sc_%d_action", i);
        ui_put(body, &off, sizeof(body), key, act);
    }

    {
        char nbuf[16];
        snprintf(nbuf, sizeof(nbuf), "%d", s->n_hq_wins);
        ui_put(body, &off, sizeof(body), "n_hqwins", nbuf);
    }
    int hq_show_pid = 0;
    {
        char pdlp[KTB_PATH_BUF], pv[16] = "";
        snprintf(pdlp, sizeof(pdlp), "%s/#.desktop/livedesk_taskbar.pdl", house_root);
        read_key_value(pdlp, "hq_show_pid", pv, sizeof(pv));
        hq_show_pid = pv[0] && atoi(pv) != 0;
    }
    for (i = 0; i < s->n_hq_wins; i++) {
        char lab[768], oc[128];
        /* 2026-12-21 (owner: "pid should show in rpg-edit windows and in bottom tb"): livedesk_taskbar.pdl `hq_show_pid | 1` appends " #<pid>" to every window cell (the registry row already carries pid=). Data switch, off when the key is absent. */
        if (hq_show_pid) snprintf(lab, sizeof(lab), "🪟 %s #%d", s->hq_wins[i].title, s->hq_wins[i].pid);
        else snprintf(lab, sizeof(lab), "🪟 %s", s->hq_wins[i].title);
        snprintf(key, sizeof(key), "hw_%d_label", i);
        ui_put(body, &off, sizeof(body), key, lab);
        snprintf(key, sizeof(key), "hw_%d_minclass", i);
        ui_put(body, &off, sizeof(body), key, s->hq_wins[i].minimized ? " hqwin-minimized" : "");
        snprintf(oc, sizeof(oc), "FOCUSWIN:0x%lx:%d",
                 s->hq_wins[i].win, s->hq_wins[i].pid);
        snprintf(key, sizeof(key), "hw_%d_onclick", i);
        ui_put(body, &off, sizeof(body), key, oc);
    }

    /* nav_digits: the nav digits typed so far (digit_buf), published as a
     * variable so every surface (top bar, bottom bar, pc-hq windows) echoes
     * the SAME buffer next to the focus mark. Drawn via khtpm_nav_echo.c. */
    ui_put(body, &off, sizeof(body), "nav_digits", s->digit_buf);
    ui_put(body, &off, sizeof(body), "cliio_on", s->cliio_active ? "1" : "0");
    ui_put(body, &off, sizeof(body), "cliio_label",
           s->cliio_buffer[0] ? s->cliio_buffer : (s->cliio_op[0] ? s->cliio_op : "input"));
    snprintf(act, sizeof(act), "'%s' submit", relay);
    ui_put(body, &off, sizeof(body), "cliio_action", act);

    if (off >= sizeof(body)) off = sizeof(body) - 1;
    body[off] = '\0';
    {   static int first_publish = 1;
        if (first_publish) { first_publish = 0; kh_boot_mark(house_root, "manager", "first strip_ui.txt publish (the header can now draw)"); }
    }
    write_small_file(house_root, "#.desktop/strip_ui.txt", body);
}

static void publish_state(const KtbState *s, const char *house_root) {
    char buf[64 * 1024];
    serialize_state(s, buf, sizeof(buf));
    write_strip_state(house_root, buf);
    publish_var_fragments(s, house_root);
    publish_strip_ui(s, house_root);
    touch_frame_changed(house_root);
}

/* Run a shortcut's command. The manager driver has no Xlib/platform code,
 * but system()-launching an external app is already something
 * khtpm_taskbar_manager.c itself does in several places (livedesk_copy_full,
 * livedesk_spawn_desk, etc. — all use system() directly), so this mirrors
 * that existing precedent rather than inventing a new "platform hook"
 * mechanism. Modeled on khtpm_taskbar_plat_x11.c's ktb_plat_run_command(),
 * duplicated here (not called directly) since that function lives in the
 * X11-only plat file and this binary must build without libX11. */
#ifndef _WIN32
/* macOS leg (2026-08-22): macOS ships no `setsid` binary and no
 * `xdg-open`. Every HQ-menu row (dir/cli/db/events/...) flows through
 * here, so both are handled at runtime: drop the setsid prefix (nohup+&
 * already detaches for this launcher shape — same thing the mac start
 * script does) and translate xdg-open → open. Linux output is
 * byte-identical; PDL stays canonical (no per-OS rewrites). */
# ifdef __APPLE__
#  define KTB_SETSID ""
static void ktb_portable_darwin(char *cmd, size_t sz) {
    if (strncmp(cmd, "xdg-open", 8) == 0 && (cmd[8] == ' ' || cmd[8] == '\0')) {
        char rest[KTB_PATH_BUF];
        snprintf(rest, sizeof(rest), "%s", cmd[8] ? cmd + 9 : "");
        snprintf(cmd, sz, "open %s", rest);
    }
}
# else
#  define KTB_SETSID "setsid "
static void ktb_portable_darwin(char *cmd, size_t sz) { (void)cmd; (void)sz; }
# endif
static void run_shortcut(const char *cmd) {
    if (!cmd || !cmd[0]) return;
    char portable[KTB_PATH_BUF];
    ktb_action_portable(cmd, portable, sizeof(portable));
    ktb_portable_darwin(portable, sizeof(portable));
    char sh[KTB_PATH_BUF * 2];
    snprintf(sh, sizeof(sh), KTB_SETSID "nohup sh -c '%s' >/dev/null 2>&1 &", portable);
    int rc = system(sh);
    (void)rc;
}
#else
static void run_shortcut(const char *cmd) { (void)cmd; }
#endif

/* Dispatch one decimal code (see khtpm_strip_codes.h) into the existing
 * ktb_* API surface. Returns 1 if state may have mutated (caller decides
 * whether to publish — kept simple: any recognized code is treated as
 * potentially-mutating, matching how cheap ktb_reload()/ktb_focus_delta()
 * etc. already are). */
static void dispatch_code(KtbState *s, int code) {
    /* Space is Enter on the strip (same as the dock's own handle_key), except
     * while a cli-io field is being typed into, where it stays a literal. */
    if (code == 32 && !(s->cliio_active && s->cliio_typing)) code = KSC_ENTER;
    /* Same precedence order as tp_taskbar.c's agent_relay_dispatch():
     * cli-io modal > hq popup > (else) the pre-existing bottom-bar
     * digit/focus/tab/shortcut dispatch below, unchanged. */
    if (s->cliio_active) {
        if (s->cliio_typing) {
            if (code == KSC_ESCAPE) ktb_cliio_stop_typing(s);
            else if (code == KSC_BACKSPACE) ktb_cliio_backspace(s);
            else if (code == KSC_ENTER) ktb_cliio_submit(s);
            else if (code >= 0x20 && code < 0x7f) ktb_cliio_type(s, (char)code);
        } else {
            if (code == KSC_ESCAPE) ktb_cliio_close(s);
            else if (code == KSC_ENTER) ktb_cliio_start_typing(s);
            /* Additive fix (2026-08-11): cli-io's 2 rows (field/cancel)
             * previously had no keyboard focus-toggle at all — see
             * ktb_cliio_focus_delta()'s own header comment in
             * khtpm_taskbar_manager.c for why, ported from tp_taskbar.c's
             * real cli-io nav-mode Up/Down handling. */
            else if (code == KSC_FOCUS_LEFT) ktb_cliio_focus_delta(s, -1);
            else if (code == KSC_FOCUS_RIGHT) ktb_cliio_focus_delta(s, 1);
        }
        return;
    }
    /* Bug 1 fix (2026-08-11): right-click "arm nav", ported from
     * tp_taskbar.c's button==3 handling — must be checked BEFORE the
     * hq_open branch below since legacy's close_popups() (called from that
     * same branch) is exactly what tears down an open hq popup on a
     * right-click. Gated out while cli-io is active, matching close_popups()
     * itself never touching g_cliio_active/g_cliio_win. */
    if (code == KSC_NAV_ARM) {
        ktb_nav_arm(s);
        return;
    }
    /* Real HQ menu's "X.quit" row (ktb_hq_open() which==5) can only
     * raise a flag from inside ktb_hq_activate() - see that field's own
     * header comment in khtpm_taskbar_manager.h. This check must be BEFORE
     * the hq_open block because ktb_hq_close() sets hq_open=0, so if the
     * check stayed inside the hq_open block, it would be unreachable.
     * This is the one place that actually stops the event loop, mirroring
     * tp_taskbar.c's own "quit" command branch in agent_relay_dispatch().
     *
     * DO NOT kill(getppid()) here (removed 2026-09-07, direct live
     * report: "i clicked quit in hq and it actually logged me out. i
     * just wanted it to close the house tabs & entities"). Under this
     * house's setsid/nohup launch the taskbar manager's parent is
     * `systemd --user` (or init) — SIGTERMing it ends the whole login
     * session. The `ppid > 1` guard only spares init, not the session
     * manager. Legacy's spec is "CLOSE relays + pid unlink" only
     * (#.livedesk/livedesk-editor-design.md line 149); logout is a
     * separate, explicitly-labelled action (USER menu -> Logout ->
     * user:logout). X.quit now behaves exactly like the strip's own
     * [X] close button (KSC_CLOSE_QUIT below): close everything, stop
     * the strip, stay logged in. See HOUSE_CODE_PITFALLS.md. */
    if (s->hq_quit_requested) {
        s->hq_quit_requested = 0;
        ktb_quit_and_save(s);
        ktb_stop_strip_renderers(s->house_root); /* take the bar off screen too (2026-09-08) */
        ktb_reap_launched(s->house_root); /* reap every tb-launched HQ window/toy (2026-09-09) */
        g_running = 0;
        return;
    }
    if (s->hq_open) {
        if (code == KSC_ESCAPE) {
            ktb_hq_close(s);
        } else if (code == KSC_ENTER) {
            ktb_hq_activate(s, s->hq_focus);
        } else if (code == KSC_FOCUS_LEFT) {
            ktb_hq_focus_delta(s, -1);
        } else if (code == KSC_FOCUS_RIGHT) {
            ktb_hq_focus_delta(s, 1);
        } else if (code >= '0' && code <= '9') {
            ktb_hq_digit(s, code - '0');
        } else if (code >= KSC_HQ_ITEM_BASE && code < KSC_HQ_ITEM_BASE + KTB_LIVEDESK_DYN_MAX) {
            ktb_hq_activate(s, code - KSC_HQ_ITEM_BASE);
        } else if (code >= KSC_HQ_HEADER_BASE && ktb_is_header_cell(code - KSC_HQ_HEADER_BASE)) {
            /* Real bug fix (2026-08-12, direct live-test report: "click
             * another button from header while previous is open, it just
             * shows [the] open submenu under [the] new button"). Root
             * cause: this whole s->hq_open branch unconditionally
             * `return`s once it's entered, so a header-cell click code
             * (KSC_HQ_HEADER_BASE+n, sent the instant the CLIENT
             * optimistically switches its local popup scope to the
             * newly-clicked button - see khtpm_strip_parser.c's
             * dispatch_onclick() ACTIVATE branch) matched none of the
             * ESCAPE/ENTER/FOCUS/digit/HQITEM checks above and was
             * silently swallowed - the manager never rebuilt hq_menu[]
             * for the new cell, so the client kept showing the OLD
             * cell's stale ${strip_hq_items} content under the new
             * button forever (no self-correcting tick ever came).
             * Fixed: treat a header-cell click as "switch directly to
             * that cell's menu" even while another cell's menu is
             * already open, same as a fresh click from the closed state
             * below does. */
            ktb_hq_open(s, code - KSC_HQ_HEADER_BASE);
        }
        if (s->hq_quit_requested) {
            /* see the identical block above for why this no longer
             * kill()s getppid() (2026-09-07 logout regression fix).
             *
             * REAL FIX 2026-09-15 (6), direct live report ("u need to
             * quit cursword, its still not on 1.hq quit kill list") -
             * this is a SECOND, separate X.quit trigger site (mouse
             * click on the HQ header cell, vs. the keyboard-shortcut
             * site above) that was missing ktb_reap_launched() - the
             * one real call that actually kills cursword (and every
             * other tb-launched HQ window/toy) on explicit quit
             * (2026-09-09's own fix, see that function's header
             * comment). The keyboard path got it, this mouse path
             * never did - a real, silent gap between two code paths
             * that are supposed to do the exact same thing on quit. */
            s->hq_quit_requested = 0;
            ktb_quit_and_save(s);
            ktb_stop_strip_renderers(s->house_root);
            ktb_reap_launched(s->house_root);
            g_running = 0;
        }
        return;
    }
    /* Full 12-cell strip header click (pass 2, 2026-08-11): which =
     * code - KSC_HQ_HEADER_BASE, matching KtbState's own 1=HQ..12=network
     * cell-order comment. which==2 (USER) used to have no submenu at all
     * (routed to ktb_strip_user_activate() instead of ktb_hq_open() so its
     * legacy strip_user_cmd action wasn't silently swallowed by the
     * "inert cell" branch) - changed 2026-08-11 to route through
     * ktb_hq_open() like every other cell now that USER has a real
     * submenu (New User/Switch/Logout, see livedesk_build_user_menu() in
     * khtpm_taskbar_manager.c + au11-hq/USER_CREATION.md). */
    if (code >= KSC_HQ_HEADER_BASE && ktb_is_header_cell(code - KSC_HQ_HEADER_BASE)) {
        int which = code - KSC_HQ_HEADER_BASE;
        ktb_hq_open(s, which);
        return;
    }

    if (code >= KSC_SET_FOCUS_BASE && code < KSC_SET_FOCUS_BASE + 128) {
        int nav_n = code - KSC_SET_FOCUS_BASE;
        if (nav_n >= 1 && nav_n <= KTB_STRIP_N_CELLS) {
            s->strip_focus_cell = nav_n - 1;
        } else if (nav_n > KTB_STRIP_N_CELLS) {
            int t = nav_n - KTB_STRIP_N_CELLS - 1;
            /* BUG-LOG.md 2026-09-10 #2: the "tab half" of the strip is
             * entity cells (n_tabs) FOLLOWED BY hq-window cells
             * (n_hq_wins) - both are positionally navigable, so clamp
             * against the combined count, not n_tabs alone. */
            if (t >= 0 && t < s->n_tabs + s->n_hq_wins + KTB_TAB_FOCUS_PAGER_MARGIN) { s->strip_focus_cell = -1; s->tab_focus_idx = t; }
        }
        return;
    }

    if (code >= 48 && code <= 57) {
        ktb_digit_push(s, (char)code);
    } else if (code == KSC_BACKSPACE) {
        ktb_digit_backspace(s);
    } else if (code == KSC_ENTER) {
        ktb_nav_enter(s);
    } else if (code == KSC_ESCAPE) {
        ktb_digit_clear(s);
    } else if (code == KSC_FOCUS_LEFT) {
        ktb_nav_focus_delta(s, -1);
    } else if (code == KSC_FOCUS_RIGHT) {
        ktb_nav_focus_delta(s, 1);
    } else if (code == KSC_CLOSE_QUIT) {
        ktb_quit_and_save(s);
        ktb_stop_strip_renderers(s->house_root);
        ktb_reap_launched(s->house_root); /* reap every tb-launched HQ window/toy (2026-09-09) */
        g_running = 0;
    } else if (code >= KSC_TAB_BASE && code < KSC_TAB_BASE + KTB_MAX_TABS) {
        ktb_activate_tab(s, code - KSC_TAB_BASE);
    } else if (code >= KSC_SHORTCUT_BASE && code < KSC_SHORTCUT_BASE + KTB_MAX_SHORTCUTS) {
        int idx = code - KSC_SHORTCUT_BASE;
        if (idx >= 0 && idx < s->n_shortcuts)
            run_shortcut(s->shortcuts[idx].command);
    }
    /* unrecognized codes are silently ignored, matching CHTPM's own
     * `if (code > 0)` best-effort dispatch in tp_taskbar.c's
     * agent_relay_dispatch() callers. */
}

/* Cheap size-check + cursor polling of strip_history.txt, mirroring
 * tp_taskbar.c's poll_agent_relay() (see that function, ~line 3368):
 * short-circuit on unchanged/absent file, resync (don't replay) on
 * truncation, never consume a partial trailing line, don't replay backlog
 * on startup (cursor seeded to current size on first sight of the file). */
static long g_relay_cursor = -1;

static int poll_strip_history(KtbState *s, const char *house_root) {
    char path[KTB_PATH_BUF];
    path_join2(path, sizeof(path), house_root, "#.desktop/strip_history.txt");
    struct stat st;
    if (stat(path, &st) != 0) return 0;
    if (g_relay_cursor < 0) { g_relay_cursor = st.st_size; return 0; }
    if (st.st_size < g_relay_cursor) { g_relay_cursor = st.st_size; return 0; }
    if (st.st_size == g_relay_cursor) return 0;

    FILE *f = fopen(path, "r");
    if (!f) return 0;
    fseek(f, g_relay_cursor, SEEK_SET);
    char line[32];
    long consumed = g_relay_cursor;
    int mutated = 0;
    while (fgets(line, sizeof(line), f)) {
        char *nl = strchr(line, '\n');
        if (!nl) break; /* partial line - wait for the rest next poll */
        *nl = '\0';
        long here = ftell(f);
        int code = atoi(line);
        if (code > 0) {
            dispatch_code(s, code);
            mutated = 1;
        }
        consumed = here;
    }
    fclose(f);
    g_relay_cursor = consumed;
    return mutated;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: khtpm_taskbar_manager_main <house_root>\n");
        return 1;
    }
    const char *house_root = argv[1];
    if (argc >= 3 && !strcmp(argv[2], "--dump-menus")) { ktb_dump_menu_index(house_root); return 0; }      /* the menu index for the 1.hq search; no window, no relay */

    /* REAL FIX 2026-08-19 (direct live report: taskbar HQ menu's "cli"
     * row - and any other row whose command is a relative/portable path,
     * e.g. ktb_action_portable()'s own rewritten &.widgits/$.crypts/
     * @.apps paths - silently did nothing). Root cause: this process
     * never chdir()'d to house_root, so its cwd was whatever directory
     * launched it (confirmed live: /proc/<pid>/cwd was $HOME, not house
     * root) - every system()/popen() call elsewhere in this file that
     * passes a relative path (the entire point of ktb_action_portable(),
     * plus raw relative commands like open_cli.sh's PDL row) has always
     * silently depended on cwd already being house_root, with nothing
     * enforcing it. One chdir() here, once, at startup, makes that
     * assumption actually true regardless of how/from-where this binary
     * gets launched. */
#ifdef _WIN32
    {
        wchar_t wh[KTB_PATH_BUF];
        if (MultiByteToWideChar(CP_UTF8, 0, house_root, -1, wh, KTB_PATH_BUF))
            SetCurrentDirectoryW(wh);
    }
#else
    { int chdir_rc = chdir(house_root); (void)chdir_rc; }
#endif

#ifndef _WIN32
    signal(SIGTERM, on_sigterm);
    signal(SIGINT, on_sigterm);
#endif

    KtbState st;
    kh_boot_mark(house_root, "manager", "main entered, ktb_init start (spawns cursword + the whole active desk)");
    ktb_init(&st, house_root);
    kh_boot_mark(house_root, "manager", "ktb_init done");

    /* REAL FIX 2026-08-12, direct report ("i sawn u double render all
     * entities in toolbar on accident. we should have a guard so that
     * never happens"): livedesk_taskbar.pid (st.pid_path) already
     * existed but nothing ever CHECKED it before this process started
     * doing real work - it was purely a courtesy record for humans/
     * scripts to read, not an enforced singleton. Traced live: manually
     * launching this binary a second time (while strip_parser's own
     * ensure_manager_running()/launch_manager() already had a live one
     * running as its tracked child) produced TWO managers both polling
     * the same strip_history.txt/livedesk_open.txt/reset dispatch at
     * once - every relay command got handled twice, so "reset entities"
     * spawned every entity twice. This is now a REAL, enforced
     * singleton: if pid_path names a still-alive OTHER process, this
     * instance refuses to start at all (kill(pid,0) liveness probe -
     * same convention tp_desktop_window.c's own "already open -> just
     * add a tab" singleton check already uses elsewhere in this house).
     * A second manager launched by mistake (human or code) now exits
     * immediately instead of silently running alongside the real one. */
#ifndef _WIN32
    {
        FILE *pf = fopen(st.pid_path, "r");
        if (pf) {
            long existing = 0;
            if (fscanf(pf, "%ld", &existing) == 1) {
                fclose(pf);
                if (existing > 0 && existing != (long)ktb_getpid() &&
                    kill((pid_t)existing, 0) == 0) {
                    fprintf(stderr,
                        "khtpm_taskbar_manager_main: refusing to start - "
                        "pid %ld already running for this house_root "
                        "(%s)\n", existing, st.pid_path);
                    return 1;
                }
            } else {
                fclose(pf);
            }
        }
    }
#endif

    ktb_write_pidfile(&st, ktb_getpid());
    ktb_reload(&st);
    publish_state(&st, house_root); /* initial state so the parser has something to draw */

    /* Fixed-interval polling, matching poll_agent_relay()'s own precedent
     * in this taskbar (~400ms tick, same interval khtpm_taskbar_plat_x11.c
     * already uses for its select() timeout) — see design §5 "Poll
     * interval" decision. */
    int active_ticks = ACTIVE_HOLD_TICKS; /* start hot - matches TPMOS's own "layout in focus" active default right after launch */
    while (g_running) {
        int mutated = poll_strip_history(&st, house_root);
        /* consume a `widget:` menu row's result (menu-widget.sh writes
         * #.desktop/livedesk_widget_result.txt): load a picked session,
         * save-as under a typed name, etc. */
        ktb_poll_widget_result(&st);
        /* also periodically reload so external tab/shortcut/theme file
         * changes (livedesk_open.txt, livedesk_shortcuts.pdl, etc.) are
         * picked up, matching ktb_plat_run()'s own per-tick ktb_reload(). */
        int prev_n_tabs = st.n_tabs, prev_n_sc = st.n_shortcuts;
        int prev_focus = st.tab_focus_idx;
        /* REAL, NEW 2026-09-01 - the global always-on-top toggle runs
         * LOCALLY in the strip parser (it owns the X Display) and writes
         * #.desktop/khtpm_zorder_mode.state.txt, never sending a code to
         * this manager. This manager's ktb_reload() mirrors that file into
         * s->zorder_above every tick, but without this comparison the
         * mirror change never counted as "reload_changed", so the strip
         * fragment never republished and the open HQ menu kept showing the
         * stale ON/OFF label. Include it so a toggle republishes at once. */
        int prev_zorder = st.zorder_above;
        int prev_n_hq = st.n_hq_wins;
        /* REAL FIX 2026-09-28 (cpu_loop_analysis.txt, direct live report:
         * "getting throttling again... kilo analysis" - real, confirmed
         * by direct code read, same shape as the earlier world_manager
         * fix): ktb_reload() ran on EVERY tick, unconditionally, up to
         * POLL_INTERVAL_ACTIVE_USEC's own ~60Hz - and it's not cheap:
         * load_tabs() (flock + parse + per-line PID verify),
         * sync_tab_claims()/sync_strip_claims() (claims file I/O),
         * load_shortcuts()/load_theme(), ktb_load_zorder_mode(), and
         * ktb_merge_hq_windows() (a real opendir/readdir scan of
         * #.desktop/ plus a liveness check per HQ window found) - all of
         * it re-run up to 60 times a second regardless of whether
         * anything on disk actually changed. Throttled to once per 250ms
         * (4Hz) - fast enough that no external writer (tab open/close, a
         * shortcut edit, a theme change, the always-on-top toggle) needs
         * faster-than-human-perceptible pickup, ~15x fewer redundant
         * reloads than the previous unthrottled ceiling. Deliberately
         * does NOT touch load_tabs()'s own disabled self-heal path (see
         * ktb_reload()'s own header comment on that - three real
         * incidents already came from touching that shape) - this only
         * changes HOW OFTEN the whole read-only reload pass runs, not
         * what it does once it runs. */
        static struct timespec s_last_reload;
        struct timespec now_reload;
        clock_gettime(CLOCK_MONOTONIC, &now_reload);
        double reload_elapsed_ms = (s_last_reload.tv_sec == 0 && s_last_reload.tv_nsec == 0) ? 1e9 :
            (double)(now_reload.tv_sec - s_last_reload.tv_sec) * 1000.0 +
            (double)(now_reload.tv_nsec - s_last_reload.tv_nsec) / 1e6;
        int reload_changed = 0;
        if (reload_elapsed_ms >= 250.0) {
            s_last_reload = now_reload;
            {   struct timespec _r0, _r1; clock_gettime(CLOCK_MONOTONIC, &_r0);
                ktb_reload(&st);
                clock_gettime(CLOCK_MONOTONIC, &_r1);
                double _rms = (_r1.tv_sec - _r0.tv_sec) * 1000.0 + (_r1.tv_nsec - _r0.tv_nsec) / 1e6;
                if (_rms > 100.0) { char m[96]; snprintf(m, sizeof(m), "SLOW ktb_reload %.0fms (n_tabs=%d)", _rms, st.n_tabs); kh_boot_mark(house_root, "manager", m); }
            }
            ktb_layout_autosave(house_root, st.n_hq_wins != prev_n_hq);
            reload_changed = (st.n_tabs != prev_n_tabs || st.n_shortcuts != prev_n_sc ||
                               st.tab_focus_idx != prev_focus || st.zorder_above != prev_zorder ||
                               st.n_hq_wins != prev_n_hq);
        }
        {
            char pdl_path[KTB_PATH_BUF], datetime_lang[16] = "zh", dt[128];
            static char last_dt[128];
            snprintf(pdl_path, sizeof(pdl_path), "%s/#.desktop/livedesk_taskbar.pdl", house_root);
            read_key_value(pdl_path, "datetime_lang", datetime_lang, sizeof(datetime_lang));
            format_datetime(dt, sizeof(dt), datetime_lang);
            if (strcmp(dt, last_dt) != 0) {
                snprintf(last_dt, sizeof(last_dt), "%s", dt);
                reload_changed = 1;
            }
            int lr = ktb_load_sample(house_root);      /* gated to one sample per 2 s inside; bit 1 = write the windows' state + marker, bit 2 = the warning flipped */
            if (lr & 2) reload_changed = 1;      /* only a warning flip republishes the dock; the % in the header rides the minute datetime publish */
            if (lr) {
                { char ls[160]; snprintf(ls, sizeof(ls), "load_label=%s\nload_ok=%s\nload_warn=%s\n", g_load_label, g_load_label[0] && !g_load_warn ? "1" : "", g_load_warn ? "1" : "");
                  write_small_file(house_root, "#.desktop/load_state.txt", ls);      /* the game windows read this; then the marker grows (append-only: its SIZE is the signal) */
                  char mp[KTB_PATH_BUF]; path_join2(mp, sizeof(mp), house_root, "#.desktop/load_changed.txt"); FILE *mf = fopen(mp, "a"); if (mf) { fputc('x', mf); fclose(mf); } }
            }
        }
        if (mutated || reload_changed) {
            static int n_pub = 0;
            if (++n_pub <= 60) {   /* startup evidence: when the manager signals the dock (pairs with the dock's redraw marks) */
                char m[128]; snprintf(m, sizeof(m), "publish#%d n_tabs=%d mutated=%d reload_changed=%d", n_pub, st.n_tabs, mutated, reload_changed);
                kh_boot_mark(house_root, "manager", m);
            }
            publish_state(&st, house_root);
        }
        if (mutated || reload_changed) active_ticks = ACTIVE_HOLD_TICKS;
        else if (active_ticks > 0) active_ticks--;
        int interval = active_ticks > 0 ? POLL_INTERVAL_ACTIVE_USEC : POLL_INTERVAL_IDLE_USEC;

#ifndef _WIN32
        struct timeval tv = { 0, interval };
        select(0, NULL, NULL, NULL, &tv);
#else
        Sleep(interval / 1000);
#endif
    }

    /* Clean up any subwindows (h-ai, db-hq, etc.) and desktop entities on exit */
    ktb_quit_and_save(&st);

    ktb_unlink_pidfile(&st);
    return 0;
}
