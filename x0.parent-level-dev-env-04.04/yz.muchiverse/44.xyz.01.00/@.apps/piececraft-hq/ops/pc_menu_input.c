/* pc_menu_input - piece.pdl METHOD-table-driven ACTION dispatch for
 * whichever piececraft-hq screen is currently showing. Modeled directly on
 * @.apps/civ-txt's own ops/civ_menu_input.c (real, proven,
 * live-verified precedent): screen SWITCHING is a real chtpm <button
 * href="..."> handled entirely by chtpm_parser_pal.c, never this op's
 * job; "which screen is current" is derived fresh every call from
 * pieces/display/current_layout.txt, never separately tracked mutable
 * state.
 *
 * P1 scope (CLONE ONLY - replicates civ-txt exactly): new_game.chtpm
 * (setup options writing config.txt) -> main.chtpm (turn counter, one
 * real END_TURN action). No Minecraft features yet - this is the
 * skeleton proving the real CHTPM nav + piece.pdl dispatch + ledger
 * loop works for THIS project, exactly like civ-txt did before board-viewer
 * was added.
 *
 * piececraft-hq-specific commands (clone phase):
 *   SET_VICTORY:<conquest|score_turnlimit|tech_score>
 *   SET_MAP_SIZE:<small|medium>
 *   SET_COMBAT:<abstract|per_unit>
 *   CONFIRM_START - locks in setup, navigates player to main.chtpm
 *   END_TURN - advances turn counter, appends ledger entry
 *   OPEN_BOARD_WIDGET - spawns the shared board-viewer widget
 *
 * Self-contained, no shared headers.
 * Usage: pc_menu_input.+x <keycode> */
#define _GNU_SOURCE
#ifndef _WIN32
#include <sys/wait.h>
#else
#define WIFEXITED(x) 1   /* system() returns the exit code directly on Windows */
#define WEXITSTATUS(x) (x)
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <time.h>
#include <signal.h>
#include <sys/stat.h>
#include "win_posix_shim.h"
#include "../../../&.widgits/_shared-lib/khtpm_locations.c"   /* loc_house_root() / loc_real_root(): one place that finds the house and real roots */
#include "../../../&.widgits/_shared-lib/pchq_book_path.c"   /* bp_dir(): where a book lives, no symlinks (owner 2026-11-18) */

#define MAX_LINE 512
#define MAX_PATH 4096
#define PATH_BUF (MAX_PATH + 256)
#define MAX_MENU_ITEMS 32

typedef struct {
    char label[128];
    char command[256];
} MenuItem;

static char project_root[MAX_PATH] = ".";

static void resolve_root(void) {
#ifdef _WIN32
    if (access("pieces", F_OK) == 0) {
        snprintf(project_root, sizeof(project_root), ".");
        return;
    }
#endif
    const char *env = getenv("PRISC_PROJECT_ROOT");
    if (env && env[0]) snprintf(project_root, sizeof(project_root), "%s", env);
}

#ifdef _WIN32
/* Launch house PE under ops/+x/*.+x.
 * Critical: emoji house paths + '+x' dir break CreateProcessA/CopyFileA
 * (ERROR_INVALID_NAME 123). Always use wide (UTF-16) path APIs and stage
 * a temp .exe under %TEMP% before CreateProcessW. */
static int win_run_pe(const char *exe_path, const char *args_tail,
                      const char *cwd_hint, int wait_ms, int detached) {
    wchar_t wcwd[PATH_BUF];
    wcwd[0] = 0;
    if (cwd_hint && cwd_hint[0] && !(cwd_hint[0] == '.' && cwd_hint[1] == '\0')) {
        if (MultiByteToWideChar(CP_UTF8, 0, cwd_hint, -1, wcwd, PATH_BUF) <= 0)
            MultiByteToWideChar(CP_ACP, 0, cwd_hint, -1, wcwd, PATH_BUF);
    } else {
        if (!GetCurrentDirectoryW(PATH_BUF, wcwd))
            return 0;
    }

    wchar_t wrel[PATH_BUF];
    if (MultiByteToWideChar(CP_UTF8, 0, exe_path, -1, wrel, PATH_BUF) <= 0)
        MultiByteToWideChar(CP_ACP, 0, exe_path, -1, wrel, PATH_BUF);
    for (wchar_t *p = wrel; *p; p++) if (*p == L'/') *p = L'\\';

    wchar_t wapp[PATH_BUF];
    if (wrel[0] && wrel[1] == L':') {
        wcsncpy(wapp, wrel, PATH_BUF - 1);
        wapp[PATH_BUF - 1] = 0;
    } else {
        _snwprintf(wapp, PATH_BUF, L"%s\\%s", wcwd, wrel);
        wapp[PATH_BUF - 1] = 0;
    }

    if (GetFileAttributesW(wapp) == INVALID_FILE_ATTRIBUTES) {
        wchar_t try_exe[PATH_BUF];
        _snwprintf(try_exe, PATH_BUF, L"%s.exe", wapp);
        if (GetFileAttributesW(try_exe) != INVALID_FILE_ATTRIBUTES)
            wcsncpy(wapp, try_exe, PATH_BUF - 1);
        else
            return 0;
    }

    wchar_t wtmp[MAX_PATH];
    if (GetTempPathW(MAX_PATH, wtmp) == 0) return 0;
    wchar_t wtmp_exe[MAX_PATH];
    _snwprintf(wtmp_exe, MAX_PATH, L"%shouse_pe_%lu_%lu.exe", wtmp,
               (unsigned long)GetCurrentProcessId(),
               (unsigned long)GetTickCount());
    if (!CopyFileW(wapp, wtmp_exe, FALSE)) return 0;

    wchar_t wcmd[PATH_BUF * 2];
    if (args_tail && args_tail[0]) {
        wchar_t wargs[PATH_BUF];
        if (MultiByteToWideChar(CP_UTF8, 0, args_tail, -1, wargs, PATH_BUF) <= 0)
            MultiByteToWideChar(CP_ACP, 0, args_tail, -1, wargs, PATH_BUF);
        _snwprintf(wcmd, PATH_BUF * 2, L"\"%s\" %s", wtmp_exe, wargs);
    } else {
        _snwprintf(wcmd, PATH_BUF * 2, L"\"%s\"", wtmp_exe);
    }

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    ZeroMemory(&pi, sizeof(pi));
    DWORD flags = CREATE_NO_WINDOW;
    if (detached) flags |= DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP;

    if (!CreateProcessW(wtmp_exe, wcmd, NULL, NULL, FALSE, flags, NULL, wcwd, &si, &pi))
        return 0;

    if (wait_ms != 0)
        WaitForSingleObject(pi.hProcess, wait_ms < 0 ? INFINITE : (DWORD)wait_ms);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    DeleteFileW(wtmp_exe);
    return (wait_ms == 0) ? 1 : (code == 0);
}
#endif

static void read_kv_str_local(const char *path, const char *key, char *out, size_t out_sz) {
    out[0] = '\0';
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[MAX_LINE];
    size_t key_len = strlen(key);
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, key, key_len) == 0 && line[key_len] == '=') {
            char *v = line + key_len + 1;
            v[strcspn(v, "\r\n")] = '\0';
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-truncation"
            snprintf(out, out_sz, "%s", v);
#pragma GCC diagnostic pop
            break;
        }
    }
    fclose(f);
}

static int read_kv_int(const char *path, const char *key, int def) {
    char buf[64];
    read_kv_str_local(path, key, buf, sizeof(buf));
    return buf[0] ? atoi(buf) : def;
}

/* REAL FIX 2026-08-04, direct user report ("cycle speed stops
 * autotick... toggle doesn't restart it") - real root cause: this op
 * and pc_clock_daemon.c (a real, ALWAYS-running background process,
 * same session) both do this exact real read-whole-file/rewrite-
 * whole-file sequence on the SAME real world_01/state.txt, completely
 * independently, with no coordination at all. If they interleave (the
 * daemon reads its own snapshot, THIS op writes a real change, then
 * the daemon finishes writing its OWN now-stale snapshot), the
 * daemon's own write silently OVERWRITES the real change with old
 * data - a genuine lost-update race, not a logic bug in either write.
 * Real fix: a real OS file lock (flock), held for the ENTIRE real
 * read-then-write sequence via ONE shared file descriptor (not two
 * separate fopen calls like before - that gap between them was
 * exactly where the race lived) - any other process's own real
 * write_kv() now genuinely blocks until this one fully finishes. */
static void write_kv(const char *path, const char *key, const char *value) {
    int fd = open(path, O_RDWR | O_CREAT, 0644);
    if (fd < 0) return;
    flock(fd, LOCK_EX);
    FILE *f = fdopen(fd, "r+");
    if (!f) { flock(fd, LOCK_UN); close(fd); return; }

    char lines[64][MAX_LINE];
    int nlines = 0;
    while (nlines < 64 && fgets(lines[nlines], MAX_LINE, f)) nlines++;

    size_t key_len = strlen(key);
    int found = 0;
    fseek(f, 0, SEEK_SET);
    for (int i = 0; i < nlines; i++) {
        if (strncmp(lines[i], key, key_len) == 0 && lines[i][key_len] == '=') {
            fprintf(f, "%s=%s\n", key, value);
            found = 1;
        } else {
            fputs(lines[i], f);
        }
    }
    if (!found) fprintf(f, "%s=%s\n", key, value);
    fflush(f);
    long endpos = ftell(f);
    if (endpos >= 0) { int _rc = ftruncate(fd, endpos); (void)_rc; }
    flock(fd, LOCK_UN);
    fclose(f);
}

/* IDLE-COST FIX (audit 2026-12-24): the idle pump (key 0) runs every ~360 ms and used to rewrite hud.txt (two locked read-modify-write passes) even when both lines were unchanged. Same bytes: skip the write. */
static void write_kv_changed(const char *path, const char *key, const char *value) {
    char cur[MAX_LINE]; read_kv_str_local(path, key, cur, sizeof cur);
    if (cur[0] && strcmp(cur, value) == 0) return;
    write_kv(path, key, value);
}
static void write_kv_int(const char *path, const char *key, int value) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%d", value);
    write_kv(path, key, buf);
}

static char *trim(char *s) {
    while (*s == ' ' || *s == '\t') s++;
    char *end = s + strlen(s) - 1;
    while (end > s && (*end == ' ' || *end == '\t' || *end == '\n' || *end == '\r')) *end-- = '\0';
    return s;
}

static int load_menu_items(const char *root, const char *piece_id, MenuItem *items, int max_items) {
    char pdl_path[PATH_BUF];
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-truncation"
    snprintf(pdl_path, sizeof(pdl_path), "%s/projects/piececraft-hq/pieces/%s/piece.pdl", root, piece_id);
#pragma GCC diagnostic pop
    FILE *f = fopen(pdl_path, "r");
    if (!f) return 0;
    char line[MAX_LINE];
    int n = 0;
    while (n < max_items && fgets(line, sizeof(line), f)) {
        if (strncmp(line, "METHOD", 6) != 0) continue;
        char *p1 = strchr(line, '|');
        if (!p1) continue;
        char *p2 = strchr(p1 + 1, '|');
        if (!p2) continue;
        *p2 = '\0';
        char *label = trim(p1 + 1);
        char *command = trim(p2 + 1);
        snprintf(items[n].label, sizeof(items[n].label), "%s", label);
        snprintf(items[n].command, sizeof(items[n].command), "%s", command);
        n++;
    }
    fclose(f);
    return n;
}

static void write_chtpm_bridge(const char *piece_id) {
    char chtpm_state_path[PATH_BUF];
    snprintf(chtpm_state_path, sizeof(chtpm_state_path), "%s/pieces/apps/player_app/state.txt", project_root);
    FILE *cf = fopen(chtpm_state_path, "w");
    if (cf) {
        fprintf(cf, "project_id=piececraft-hq\n");
        fprintf(cf, "active_target_id=%s\n", piece_id);
        fclose(cf);
    }
}

static void get_current_piece_id(const char *root, char *out, size_t out_sz) {
    /* REAL FIX 2026-08-30 (Piece 1 - completing the in-scene desks
     * screen, CURSWORD-DESKTOP-3D-AND-PIECECRAFT-INSCENE-DESKS-DESIGN.md
     * §2): this is the fallback used when current_layout.txt doesn't
     * exist yet - i.e. a genuinely fresh session. Was "new_game" (the
     * old blocking ATLAS-EDITOR setup screen this whole piece exists to
     * remove) - the earlier commit added the real select_world screen +
     * Create/Load infrastructure but never actually pointed a fresh
     * session at it, so the blocking screen was still the real first
     * thing every launch saw. select_world always offers Create New
     * Seeded/Debug Flat methods regardless of whether any saved worlds
     * exist yet (pc_compose_frame.c's own select_world block, confirmed
     * by reading it - the Create methods are appended unconditionally
     * after the load-world loop), so this is safe on a truly fresh
     * install with zero saved worlds too, not just on a return visit. */
    snprintf(out, out_sz, "select_world");
    char layout_path[PATH_BUF];
    snprintf(layout_path, sizeof(layout_path), "%s/pieces/display/current_layout.txt", root);
    FILE *f = fopen(layout_path, "r");
    if (!f) return;
    char line[MAX_LINE];
    if (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = '\0';
        const char *slash = strrchr(line, '/');
        const char *base = slash ? slash + 1 : line;
        char tmp[MAX_LINE];
        snprintf(tmp, sizeof(tmp), "%s", base);
        char *dot = strstr(tmp, ".chtpm");
        if (dot) *dot = '\0';
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-truncation"
        if (tmp[0]) snprintf(out, out_sz, "%s", tmp);
#pragma GCC diagnostic pop
    }
    fclose(f);
}

/* Forward declaration - real definition is later in this file, needed
 * here so ledger_append() below can resolve real_root internally
 * (same real symlink-timing fix as advance_tick(), see that function's
 * own header comment). */
static void resolve_real_root(const char *proj_root, char *out, size_t out_sz);

static void ledger_append(const char *proj_root, int turn, const char *actor, const char *action_type, const char *details) {
    char root[PATH_BUF];
    resolve_real_root(proj_root, root, sizeof(root));
    char path[PATH_BUF];
    snprintf(path, sizeof(path), "%s/data/master_ledger.txt", root);
    FILE *f = fopen(path, "a");
    if (!f) return;
    time_t now = time(NULL);
    char ts[64];
    strftime(ts, sizeof(ts), "%Y-%m-%dT%H:%M:%S", localtime(&now));
    fprintf(f, "%s|%d|%s|%s|%s\n", ts, turn, actor, action_type, details);
    fclose(f);
}

/* REAL, NEW 2026-09-14 (EVENT-TRIGGER-LAYER-PLAN.md §3 Step 1) - checks
 * whether the player's own CURRENT position matches a registered
 * `trigger=player-touch` EVENT row in the active map's own events.pdl,
 * and if so appends a real `touched_npc` line to data/master_ledger.txt
 * via the SAME ledger_append() every other real player action already
 * uses above - no new file, no new write mechanism, per that plan's own
 * §3 finding (superseded the original `board_events.txt` proposal).
 * events.pdl's real, existing pipe-delimited row format
 * (SECTION | KEY | VALUE) - KEY holds space-separated `x=N y=N
 * glyph=C` tokens, VALUE holds space-separated `trigger=<name>
 * cmds=...` tokens (real example: `EVENT | x=6 y=5 glyph=t |
 * trigger=player-touch cmds=change_hp,change_state`,
 * pieces/system/maps/cdda_sample/events.pdl - the exact fixture this
 * was proven against). world_01/state.txt's own `map_id` (written by
 * pc_generate_chunk.c's new map-load mode) is empty for procedural/flat
 * worlds - that's the real, honest "no static map, nothing to check"
 * signal, not a magic sentinel. */
static void check_player_touch_trigger(const char *proj_root, int turn, int px, int py) {
    char real_root_local[PATH_BUF];
    resolve_real_root(proj_root, real_root_local, sizeof(real_root_local));

    char world_state_path[PATH_BUF];
    snprintf(world_state_path, sizeof(world_state_path), "%s/pieces/world_01/state.txt", real_root_local);
    char map_id[128];
    char desk_id[128];
    read_kv_str_local(world_state_path, "map_id", map_id, sizeof(map_id));
    read_kv_str_local(world_state_path, "desk_id", desk_id, sizeof(desk_id));
    if (!map_id[0] || strchr(map_id, '/') || strchr(map_id, '\'')) return;

    char events_path[PATH_BUF];
    FILE *f = NULL;
    if (desk_id[0] && !strchr(desk_id, '/') && !strchr(desk_id, '\'')) {
        snprintf(events_path, sizeof(events_path),
                 "%s/%s/events.pdl",
                 bp_dir(real_root_local, map_id), desk_id);
        f = fopen(events_path, "r");
    }
    if (!f) {
        snprintf(events_path, sizeof(events_path),
                 "%s/events.pdl", bp_dir(real_root_local, map_id));
        f = fopen(events_path, "r");
    }
    if (!f) return;

    char line[MAX_LINE];
    int ev_n = 0;
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (strncmp(p, "EVENT", 5) != 0) continue;
        ev_n++;

        char *bar1 = strchr(p, '|');
        if (!bar1) continue;
        char *key_field = bar1 + 1;
        char *bar2 = strchr(key_field, '|');
        if (!bar2) continue;
        *bar2 = '\0';
        char *val_field = bar2 + 1;
        val_field[strcspn(val_field, "\r\n")] = '\0';

        int ex = -1, ey = -1;
        char key_buf[256];
        snprintf(key_buf, sizeof(key_buf), "%s", key_field);
        for (char *t = strtok(key_buf, " \t"); t; t = strtok(NULL, " \t")) {
            if (strncmp(t, "x=", 2) == 0) ex = atoi(t + 2);
            else if (strncmp(t, "y=", 2) == 0) ey = atoi(t + 2);
        }
        if (ex != px || ey != py) continue;

        char val_buf[512];
        snprintf(val_buf, sizeof(val_buf), "%s", val_field);
        char trigger_val[64] = "";
        for (char *t = strtok(val_buf, " \t"); t; t = strtok(NULL, " \t")) {
            if (strncmp(t, "trigger=", 8) == 0) { snprintf(trigger_val, sizeof(trigger_val), "%s", t + 8); break; }
        }
        if (strcmp(trigger_val, "player-touch") != 0) continue;

        char details[128];
        snprintf(details, sizeof(details), "x:%d,y:%d", px, py);
        ledger_append(proj_root, turn, "player", "touched_npc", details);

        /* Doom pages: same verb the hotbar runs from this events.pdl row.
         * Play has to be on. Start and stop stay on the bar. */
        if (strcmp(map_id, "doom") == 0 && desk_id[0]) {
            char cmd_name[64] = "";
            for (char *t = strtok(NULL, " \t"); t; t = strtok(NULL, " \t")) {
                if (strncmp(t, "cmds=", 5) == 0) {
                    snprintf(cmd_name, sizeof(cmd_name), "%s", t + 5);
                    break;
                }
            }
            int known = !strcmp(cmd_name, "change_hp") || !strcmp(cmd_name, "change_armor")
                || !strcmp(cmd_name, "nukage") || !strcmp(cmd_name, "change_ammo")
                || !strcmp(cmd_name, "change_items") || !strcmp(cmd_name, "start_battle")
                || !strcmp(cmd_name, "next_level") || !strcmp(cmd_name, "player_start");
            char pm[PATH_BUF];
            snprintf(pm, sizeof(pm), "%s/../../#.desktop/khtpm_play_mode.state.txt", real_root_local);
            FILE *pf = fopen(pm, "r");
            int play_on = 0;
            if (pf) {
                char mb[32];
                if (fgets(mb, sizeof(mb), pf) && strncmp(mb, "mode=on", 7) == 0) play_on = 1;
                fclose(pf);
            }
            if (play_on) {
                char shcmd[PATH_BUF * 2];
                /* 2026-10-15 (owner: all events go through play_event.sh): try the event page first. tsots_touch_event.sh finds the
                 * event on this cell through the desk's bar.txt and runs it with play_event.sh (so the blueprintz pause / step / trace
                 * gate sees it) but only when the page's own verb equals this tile's cmds= (the same thing the old call below would do; many
                 * imported pages carry a different verb). It exits 3 when it does not apply (no bar.txt, no touch row on this cell, a different
                 * verb, or nothing ran), and only then does the old direct verb call below run, so nothing runs twice. */
                snprintf(shcmd, sizeof(shcmd), "sh '%s/ops/tsots_touch_event.sh' '%s' '%d' '%d' '%s'", real_root_local, real_root_local, px, py, cmd_name);
                int rc0 = system(shcmd);
                int handled = (rc0 != -1 && WIFEXITED(rc0) && WEXITSTATUS(rc0) != 3);
                if (!handled && known) {
                    if (!strcmp(cmd_name, "player_start") || !strcmp(cmd_name, "next_level"))
                        snprintf(shcmd, sizeof(shcmd), "sh '%s/ops/doom_event.sh' '%s'", real_root_local, cmd_name);
                    else
                        snprintf(shcmd, sizeof(shcmd),
                            "sh '%s/ops/doom_event.sh' '%s'; sh '%s/ops/doom_event.sh' kill_event '%s' '%d'",
                            real_root_local, cmd_name, real_root_local, desk_id, ev_n);
                    int rc = system(shcmd);
                    (void)rc;
                }
            }
        }
        break; /* one trigger per move */
    }
    fclose(f);
}

/* REAL, NEW 2026-08-04, direct instruction (real house precedent
 * found: #.ref/Mar$.$treetRace]Q]k32]4K/wsr_clock.c) - launches the
 * real PERSISTENT clock daemon (ops/pc_clock_daemon.c) once per world,
 * right after generation. Real, simple "already running" check via
 * its own PID file (matches this house's own real precedent, wsr_
 * clock.c's own pid-file convention) - `kill -0` tests liveness
 * without actually signaling, so a stale PID from a crashed/killed
 * previous session doesn't block a fresh launch. */
static void launch_clock_daemon_if_needed(const char *proj_root) {
    char real_root[PATH_BUF];
    resolve_real_root(proj_root, real_root, sizeof(real_root));
    char pid_path[PATH_BUF];
    snprintf(pid_path, sizeof(pid_path), "%s/pieces/system/pc_clock_daemon.pid", real_root);
    FILE *pf = fopen(pid_path, "r");
    if (pf) {
        int pid = 0;
        if (fscanf(pf, "%d", &pid) == 1 && pid > 0 && kill(pid, 0) == 0) {
            fclose(pf);
            return; /* already real, alive */
        }
        fclose(pf);
    }
#ifdef _WIN32
    {
        char env_kv[PATH_BUF + 32];
        snprintf(env_kv, sizeof(env_kv), "PRISC_PROJECT_ROOT=%s", proj_root);
        _putenv(env_kv);
        /* Prefer real_root ops (persistent), cwd = session for relative env */
        char daemon_path[PATH_BUF];
        snprintf(daemon_path, sizeof(daemon_path), "%s\\ops\\+x\\pc_clock_daemon.+x", real_root);
        for (char *p = daemon_path; *p; p++) if (*p == '/') *p = '\\';
        if (!win_run_pe(daemon_path, NULL, proj_root, 0, 1))
            win_run_pe("ops\\+x\\pc_clock_daemon.+x", NULL, proj_root, 0, 1);
        /* best-effort pid file (process id unknown after detached spawn) */
        FILE *wf = fopen(pid_path, "w");
        if (wf) { fprintf(wf, "1\n"); fclose(wf); }
    }
#else
    char cmd[PATH_BUF * 2];
    snprintf(cmd, sizeof(cmd),
             "PRISC_PROJECT_ROOT='%s' setsid '%s/ops/+x/pc_clock_daemon.+x' >/dev/null 2>&1 < /dev/null &",
             proj_root, proj_root);
    { int _rc = system(cmd); (void)_rc; }
#endif
}

/* REAL, NEW 2026-09-14 (EVENT-TRIGGER-LAYER-PLAN.md §3 Step 2) - the
 * persistent bridge-watcher daemon (pc_trigger_watcher.c) that tails
 * data/master_ledger.txt for touched_npc lines and fires the matching
 * Common Event via play_event.sh. Byte-for-byte the same real launch
 * shape as launch_clock_daemon_if_needed() above (PID-file + kill(pid,0)
 * liveness check, setsid-detached) - the second daemon in this project
 * shaped exactly like the first, not a new pattern. */
static void launch_trigger_watcher_if_needed(const char *proj_root) {
    char real_root[PATH_BUF];
    resolve_real_root(proj_root, real_root, sizeof(real_root));
    char pid_path[PATH_BUF];
    snprintf(pid_path, sizeof(pid_path), "%s/pieces/system/pc_trigger_watcher.pid", real_root);
    FILE *pf = fopen(pid_path, "r");
    if (pf) {
        int pid = 0;
        if (fscanf(pf, "%d", &pid) == 1 && pid > 0 && kill(pid, 0) == 0) {
            fclose(pf);
            return; /* already real, alive */
        }
        fclose(pf);
    }
#ifdef _WIN32
    {
        char env_kv[PATH_BUF + 32];
        snprintf(env_kv, sizeof(env_kv), "PRISC_PROJECT_ROOT=%s", proj_root);
        _putenv(env_kv);
        char daemon_path[PATH_BUF];
        snprintf(daemon_path, sizeof(daemon_path), "%s\\ops\\+x\\pc_trigger_watcher.+x", real_root);
        for (char *p = daemon_path; *p; p++) if (*p == '/') *p = '\\';
        if (!win_run_pe(daemon_path, NULL, proj_root, 0, 1))
            win_run_pe("ops\\+x\\pc_trigger_watcher.+x", NULL, proj_root, 0, 1);
        FILE *wf = fopen(pid_path, "w");
        if (wf) { fprintf(wf, "1\n"); fclose(wf); }
    }
#else
    char cmd[PATH_BUF * 2];
    snprintf(cmd, sizeof(cmd),
             "PRISC_PROJECT_ROOT='%s' setsid '%s/ops/+x/pc_trigger_watcher.+x' >/dev/null 2>&1 < /dev/null &",
             proj_root, proj_root);
    { int _rc = system(cmd); (void)_rc; }
#endif
}

/* Host project id for board-viewer ledger scoping (board-viewer:<host>). */
static const char *host_project_id(void) {
    const char *hid = getenv("PCHQ_HOST_ID");      /* pc-hq sessions: the instance folder name (set by button.sh); unset = the default instance */
    if (hid && hid[0]) return hid;
    const char *pid = getenv("PRISC_PROJECT_ID");
    if (pid && pid[0]) return pid;
    return "piececraft-hq";
}

/* SOLVED 2026-12-16 - MULTI-WINDOW BOARDS. DO NOT RE-FIX.
 * Two rpg-edit boards could not be open at once: the widget ledger id was
 * per HOST ("board-viewer:<host>"), so a second board found the first's
 * session and REFOCUSED it instead of spawning its own. The id is now per
 * SESSION: the piececraft session folder name is appended
 * ("board-viewer:<host>:<session-id>"), and the same uid is passed to
 * board-viewer/button.sh run-widget as its second argument so the widget
 * registers under the identical id. The quit-side kill in button.sh is
 * scoped the same way (only this session's widget). A standalone launch
 * (no session uid) keeps the old identity. If you are reading this
 * because boards still close each other: check that the spawn site passes
 * the uid (both the C menu and button.sh's auto-boot), not that this
 * function needs changing. */
static void instance_uid(const char *project_root, char *out, size_t cap) {
    out[0] = '\0';
    if (!project_root) return;
    const char *m = strstr(project_root, "/pieces/sessions/");
    if (!m) return;
    const char *p = m + strlen("/pieces/sessions/");
    const char *e = strchr(p, '/');
    size_t n = e ? (size_t)(e - p) : strlen(p);
    if (n == 0 || n >= cap) return;
    memcpy(out, p, n);
    out[n] = '\0';
}

/* Spawn or refocus &.widgits/board-viewer (GL map widget).
 * Linux: button.sh run-widget. Windows: button.ps1 run-widget.
 * Only triggered by the OPEN_BOARD_WIDGET menu command (restored to 00.10
 * behavior - the Win pass had added auto-open on CONFIRM_START/CONFIRM_
 * START_DEBUG, which wrongly opened the widget without the user pressing
 * the "View Board" button; that drift is removed here). */
static void open_board_widget(const char *project_root, char *message, size_t message_sz) {
    char house_root_path[PATH_BUF], house_root[PATH_BUF] = "";
    (void)house_root_path;
    loc_house_root(project_root, house_root, sizeof(house_root));   /* shared resolver, no file required */

    char real_root[PATH_BUF] = "";
    loc_real_root(project_root, real_root, sizeof(real_root));   /* shared: absolute / house-relative / stale (rebased); falls back to project_root */

    const char *host = host_project_id();
    char uid[128];
    instance_uid(project_root, uid, sizeof uid);   /* SOLVED 2026-12-16: per-session boards */
    char ledger_id[256];
    snprintf(ledger_id, sizeof(ledger_id), "board-viewer:%s%s%s", host,
             uid[0] ? ":" : "", uid);

    char widget_button[PATH_BUF];
#ifdef _WIN32
    snprintf(widget_button, sizeof(widget_button), "%s/&.widgits/board-viewer/button.ps1", house_root);
#else
    snprintf(widget_button, sizeof(widget_button), "%s/&.widgits/board-viewer/button.sh", house_root);
#endif

    char peer_session_root[PATH_BUF] = "";
#ifndef _WIN32
    /* Linux only: popen with env PREFIX is not valid on cmd.exe (Win). */
    if (house_root[0]) {
        char peer_cmd[PATH_BUF * 2];
        snprintf(peer_cmd, sizeof(peer_cmd),
                 "PRISC_PROJECT_ROOT='%s' '%s/&.widgits/board-viewer/ops/+x/ledger_peers.+x' widget 2>/dev/null",
                 project_root, house_root);
        FILE *pf = popen(peer_cmd, "r");
        if (pf) {
            char peer_line[MAX_LINE];
            while (fgets(peer_line, sizeof(peer_line), pf)) {
                peer_line[strcspn(peer_line, "\r\n")] = '\0';
                char *save = NULL;
                char *sess_tok = strtok_r(peer_line, "|", &save);
                strtok_r(NULL, "|", &save);
                strtok_r(NULL, "|", &save);
                char *proj_tok = strtok_r(NULL, "|", &save);
                if (proj_tok && sess_tok && strcmp(proj_tok, ledger_id) == 0) {
                    snprintf(peer_session_root, sizeof(peer_session_root), "%s", sess_tok);
                    break;
                }
            }
            pclose(pf);
        }
    }
#endif

    if (peer_session_root[0] && real_root[0]) {
        char peer_state_path[PATH_BUF];
        snprintf(peer_state_path, sizeof(peer_state_path), "%s/pieces/system/bv_state.txt", peer_session_root);
        write_kv(peer_state_path, "focused_project_id", host);
        write_kv(peer_state_path, "focused_project_root", real_root);
        snprintf(message, message_sz, "Board widget already open - refocusing on %s.", host);
        return;
    }

#ifdef _WIN32
    {
        /* Wide path check — ANSI access() fails on emoji house paths. */
        wchar_t wbtn[PATH_BUF];
        int has_btn = 0;
        if (MultiByteToWideChar(CP_UTF8, 0, widget_button, -1, wbtn, PATH_BUF) > 0 ||
            MultiByteToWideChar(CP_ACP, 0, widget_button, -1, wbtn, PATH_BUF) > 0) {
            has_btn = (GetFileAttributesW(wbtn) != INVALID_FILE_ATTRIBUTES);
        }
        if (house_root[0] && real_root[0] && has_btn) {
            wchar_t wcmd[PATH_BUF * 3];
            wchar_t wps1[PATH_BUF], wfocus[PATH_BUF];
            MultiByteToWideChar(CP_UTF8, 0, widget_button, -1, wps1, PATH_BUF);
            MultiByteToWideChar(CP_UTF8, 0, real_root, -1, wfocus, PATH_BUF);
            /* Prefer house-relative focus for board-viewer button.ps1 */
            _snwprintf(wcmd, PATH_BUF * 3,
                       L"powershell -NoProfile -ExecutionPolicy Bypass -File \"%s\" run-widget \"%s\"",
                       wps1, wfocus);
            STARTUPINFOW si; PROCESS_INFORMATION pi;
            ZeroMemory(&si, sizeof(si)); si.cb = sizeof(si); ZeroMemory(&pi, sizeof(pi));
            SetEnvironmentVariableW(L"RUN_PROFILE", L"widget");
            if (CreateProcessW(NULL, wcmd, NULL, NULL, FALSE,
                               CREATE_NEW_CONSOLE | CREATE_NEW_PROCESS_GROUP, NULL, NULL, &si, &pi)) {
                CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
                snprintf(message, message_sz, "Board widget launching (GL)...");
            } else {
                snprintf(message, message_sz, "Board widget launch failed (err=%lu).",
                         (unsigned long)GetLastError());
            }
        } else {
            snprintf(message, message_sz,
                     "Board widget missing (need &.widgits/board-viewer/button.ps1).");
        }
    }
#else
    if (house_root[0] && real_root[0] && access(widget_button, F_OK) == 0) {
        char cmd_buf[PATH_BUF * 2];
        /* NO_GL=1 - real fix, same as button.sh's own identical launch
         * site (see that file's own header comment): stops the legacy
         * x11_mirror.+x display from ever mapping at all (a real,
         * visible flash otherwise), safe since bv_render_3d.c - the
         * real 3D data this khtpm window reads - is entirely
         * independent of it. */
        snprintf(cmd_buf, sizeof(cmd_buf),
                 "setsid env RUN_PROFILE=widget NO_GL=1 bash '%s' run-widget '%s' '%s' >/dev/null 2>&1 < /dev/null &",
                 widget_button, real_root, uid);
        { int _rc = system(cmd_buf); (void)_rc; }
        /* REAL, NEW 2026-08-30, direct live report ("the khtpm
         * piececraft is the one that is supposed to open when
         * piececraft-hq is clicked. why isn't it there yet?") - launch
         * the real khtpm-family board window right after the legacy
         * board-viewer widget (still needed - it's the real DATA
         * GENERATOR, bv_render_3d.c/chtpm_parser_pal.c, not just a
         * display). A short real sleep first - session discovery
         * (ledger_peers.+x, run by pchq_board_projector.+x) needs the
         * widget's real ONLINE ledger row to exist first, which only
         * happens after its own real session/ledger_append.c init
         * runs, not instantly at process spawn.
         * 2026-09-04: cut over to pchq-board.xhtpm (static template +
         * pchq_board_projector.+x, see that file's own header) - the
         * old khtpm_core_render.c run_pchq_board_mode() / <window
         * class="pchq-board"> / pchq-board.chtpm path this launched
         * before is retired (canvas rendering + Interact Mode both
         * live-verified against the new path this session). */
        char khtpm_bin[PATH_BUF], khtpm_xhtpm[PATH_BUF];
        snprintf(khtpm_bin, sizeof(khtpm_bin), "%s/_.monads/_.livedesk-taskbar/ops/+x/khtpm_core_render.+x", house_root);
        snprintf(khtpm_xhtpm, sizeof(khtpm_xhtpm), "%s/pchq-board.xhtpm", real_root);
        if (access(khtpm_bin, F_OK) == 0 && access(khtpm_xhtpm, F_OK) == 0) {
            /* generic-mode launch, no argv[3]/[4] - pchq-board.xhtpm's
             * own <module args="piececraft-hq"/> already carries the
             * host id, unlike the old run_pchq_board_mode() which took
             * it as argv[3]. */
            char khtpm_cmd[PATH_BUF * 3];
            snprintf(khtpm_cmd, sizeof(khtpm_cmd),
                     "( sleep 1.5; setsid '%s' '%s' '%s' >/dev/null 2>&1 < /dev/null & ) &",
                     khtpm_bin, house_root, khtpm_xhtpm);
            int _rc2 = system(khtpm_cmd); (void)_rc2;
        }
        snprintf(message, message_sz, "Board widget launching (separate GL window)...");
    } else {
        snprintf(message, message_sz,
                 "Board widget missing (need &.widgits/board-viewer/button.sh).");
    }
#endif
}

/* REAL FIX 2026-08-04, direct instruction ("give the chicken the
 * master-ledger AI mutaclysm zombies have, but just to walk
 * randomly") - real precedent checked directly (101.mutaclsym's own
 * ops/tick_monsters.c: one real step per hero-turn tick, logged to its
 * own real master_ledger.txt via append_ledger()). This is the
 * deliberately SIMPLER "just walk randomly" version - no chase/flee
 * decision_mode, no monster_types.txt registry lookup (piececraft-hq has
 * neither yet) - just a real, honest random step per real world tick,
 * clamped to the debug map's own 16x16 bounds, logged through this
 * SAME ledger_append() every other real player action already uses
 * (now actor-parameterized so an animal's own entries say so
 * honestly, not "player"). */
static void resolve_real_root(const char *proj_root, char *out, size_t out_sz) {
    loc_real_root(proj_root, out, out_sz);   /* shared: _shared-lib/khtpm_locations.c */
}

static void tick_animals(const char *proj_root, int tick) {
    char real_root[PATH_BUF];
    resolve_real_root(proj_root, real_root, sizeof(real_root));
    char animals_path[PATH_BUF];
    snprintf(animals_path, sizeof(animals_path), "%s/pieces/world_01/animals.txt", real_root);
    FILE *f = fopen(animals_path, "r");
    if (!f) return;

    static int seeded = 0;
    if (!seeded) { srand((unsigned)time(NULL) ^ (unsigned)getpid()); seeded = 1; }

    char rewritten[64][MAX_LINE];
    int n = 0;
    char line[MAX_LINE];
    while (n < 64 && fgets(line, sizeof(line), f)) {
        char entity_id[64];
        int x, y, z;
        if (sscanf(line, "%63[^,],%d,%d,%d", entity_id, &x, &y, &z) == 4) {
            int dx = (rand() % 3) - 1; /* -1, 0, or 1 */
            int dy = (rand() % 3) - 1;
            int nx = x + dx, ny = y + dy;
            if (nx < 0) nx = 0; if (nx > 15) nx = 15;
            if (ny < 0) ny = 0; if (ny > 15) ny = 15;
            snprintf(rewritten[n], MAX_LINE, "%s,%d,%d,%d\n", entity_id, nx, ny, z);
            if (nx != x || ny != y) {
                char details[64];
                snprintf(details, sizeof(details), "x:%d,y:%d", nx, ny);
                ledger_append(real_root, tick, entity_id, "wander", details);
            }
        } else {
            snprintf(rewritten[n], MAX_LINE, "%s", line);
        }
        n++;
    }
    fclose(f);

    FILE *wf = fopen(animals_path, "w");
    if (wf) {
        for (int i = 0; i < n; i++) fputs(rewritten[i], wf);
        fclose(wf);
    }
}

/* advance_tick - real Phase 2 world-tick counter (design §5), replacing
 * the old civ-txt clone's own config.txt "turn" field for anything
 * gameplay-real (phase2-plan.md §6 step 1). "the world only advances
 * when the player acts... one real thing happens, then the world
 * catches up by exactly one step" - direct instruction confirmed both
 * movement AND the manual End Turn button should advance this same
 * real counter ("movement will end turn and so can button"), so this
 * is a real, shared helper both call into, not two separate counters
 * drifting apart. Returns the NEW tick value (post-increment) so the
 * caller can log/display it without a second read. */
/* MILESTONE E (PCHQ-ENTITY-MENU-AND-TASKBAR-DESIGN.md) - remove one
 * "id,x,y,z" line from the two positioned-entity manifests bv_render_3d
 * reads (animals.txt = movable, phymoji_entities.txt = static decor).
 * Returns 1 if a line was removed. Reached via the CTX_DELETE inbox
 * verb the shared context-menu window (pc_entity_ctx.sh) appends. */
static int ctx_delete_world_entity(const char *proj_root, const char *id,
                                   int x, int y, int z, char *msg, size_t msgsz) {
    char real_root[MAX_PATH];
    resolve_real_root(proj_root, real_root, sizeof(real_root));
    const char *files[2] = { "pieces/world_01/animals.txt",
                             "pieces/world_01/phymoji_entities.txt" };
    for (int fi = 0; fi < 2; fi++) {
        char path[MAX_PATH];
        snprintf(path, sizeof(path), "%s/%s", real_root, files[fi]);
        FILE *f = fopen(path, "r");
        if (!f) continue;
        static char lines[256][160];
        int n = 0, removed = 0;
        char line[160];
        while (n < 256 && fgets(line, sizeof(line), f)) {
            char lid[64]; int lx = 0, ly = 0, lz = 0;
            if (sscanf(line, "%63[^,],%d,%d,%d", lid, &lx, &ly, &lz) == 4 &&
                lx == x && ly == y && lz == z &&
                (!id[0] || strcmp(lid, id) == 0)) {
                removed++;
                continue;
            }
            snprintf(lines[n++], sizeof(lines[0]), "%s", line);
        }
        fclose(f);
        if (removed) {
            FILE *w = fopen(path, "w");
            if (w) {
                for (int i = 0; i < n; i++) fputs(lines[i], w);
                fclose(w);
            }
            snprintf(msg, msgsz, "Deleted %s @ %d,%d,%d", id[0] ? id : "entity", x, y, z);
            return 1;
        }
    }
    snprintf(msg, msgsz, "Nothing to delete at %d,%d,%d", x, y, z);
    return 0;
}

/* MILESTONE E slice 3 - set one chunk cell (glyph '_' = clear to air).
 * Reads board_manifest.txt z_base, rewrites row y / col x of the
 * <z_base><z>.txt layer bv_render_3d loads. Returns 1 on success. */
static int ctx_set_voxel(const char *proj_root, int x, int y, int z, char glyph,
                         char *msg, size_t msgsz) {
    char real_root[MAX_PATH];
    resolve_real_root(proj_root, real_root, sizeof(real_root));
    char man[PATH_BUF], zbase[512] = "";
    snprintf(man, sizeof(man), "%s/pieces/system/board_manifest.txt", real_root);
    read_kv_str_local(man, "z_base", zbase, sizeof(zbase));
    if (!zbase[0]) { snprintf(msg, msgsz, "no board_manifest z_base"); return 0; }
    char path[PATH_BUF];
    snprintf(path, sizeof(path), "%s/%s%d.txt", real_root, zbase, z);
    FILE *f = fopen(path, "r");
    if (!f) { snprintf(msg, msgsz, "no chunk layer z%d", z); return 0; }
    static char rows[64][160];
    int n = 0; char line[160];
    while (n < 64 && fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = '\0';
        snprintf(rows[n++], sizeof(rows[0]), "%s", line);
    }
    fclose(f);
    if (y < 0 || y >= n || x < 0 || x >= (int)strlen(rows[y])) {
        snprintf(msg, msgsz, "cell %d,%d out of chunk range", x, y);
        return 0;
    }
    rows[y][x] = glyph;
    FILE *wf = fopen(path, "w");
    if (!wf) { snprintf(msg, msgsz, "cannot write chunk layer"); return 0; }
    for (int i = 0; i < n; i++) fprintf(wf, "%s\n", rows[i]);
    fclose(wf);
    if (glyph == '_') snprintf(msg, msgsz, "Removed voxel @ %d,%d,%d", x, y, z);
    else              snprintf(msg, msgsz, "Placed '%c' @ %d,%d,%d", glyph, x, y, z);
    return 1;
}

/* append "name,x,y,z" to a positioned-entity manifest (animals.txt for
 * a chicken, phymoji_entities.txt for anything else). */
static int ctx_place_entity(const char *proj_root, const char *name,
                            int x, int y, int z, char *msg, size_t msgsz) {
    if (!name || !name[0]) { snprintf(msg, msgsz, "clipboard empty"); return 0; }
    char real_root[MAX_PATH];
    resolve_real_root(proj_root, real_root, sizeof(real_root));
    const char *rel = strstr(name, "chicken") ? "pieces/world_01/animals.txt"
                                              : "pieces/world_01/phymoji_entities.txt";
    char path[PATH_BUF];
    snprintf(path, sizeof(path), "%s/%s", real_root, rel);
    FILE *f = fopen(path, "a");
    if (!f) { snprintf(msg, msgsz, "cannot write %s", rel); return 0; }
    fprintf(f, "%s,%d,%d,%d\n", name, x, y, z);
    fclose(f);
    snprintf(msg, msgsz, "Placed %s @ %d,%d,%d", name, x, y, z);
    return 1;
}

static int advance_tick(const char *proj_root) {
    /* REAL FIX 2026-08-04, direct user report ("tick didn't change
     * time... autotick isn't moving time forward"): this used to write
     * pieces/world_01/state.txt via the raw EPHEMERAL session root -
     * fine for a file that already existed (and was symlinked) when
     * the session started, wrong for world_01/state.txt on a session
     * that launched BEFORE Confirm & Start ever generated it (pc_
     * generate_chunk.c's own real world-gen write already correctly
     * uses real_root, see that file's own header comment) - the two
     * ended up silently writing/reading two DIFFERENT files, real
     * "symlink omission" bug, same real class this house has hit
     * before. Real fix: resolve real_root here too, matching pc_
     * generate_chunk.c and tick_animals() above. */
    char root[PATH_BUF];
    resolve_real_root(proj_root, root, sizeof(root));
    char world_state_path[PATH_BUF];
    snprintf(world_state_path, sizeof(world_state_path), "%s/pieces/world_01/state.txt", root);
    int tick = read_kv_int(world_state_path, "tick", 0);
    tick += 1;
    write_kv_int(world_state_path, "tick", tick);
    return tick;
}

int main(int argc, char **argv) {
    if (argc < 2) return 1;
    resolve_root();

    /* BV-HUD-TEXT-OVERLAY-AND-MINIMAP.md milestone B - hud.txt's own
     * game-owned line, mirrored from the SAME real world_01/state.txt
     * tick advance_tick() owns. bv_render_3d.c's bv_draw_hud() reads
     * this back as an optional line - most HUD fields (coords/zlevel/
     * possess/pick) come straight from the renderer's own live state,
     * this is the one field only the game side actually knows. Cheap,
     * unconditional (every invocation, not gated on which action ran). */
    {
        /* real_root, not project_root - bv_render_3d.c's own focused_
         * project_root (where it looks for hud.txt) resolves the same
         * way write_pick_txt()/tick_animals() do, and world_01/state.txt
         * itself is only ever real on real_root (advance_tick()'s own
         * header comment, same "symlink omission" class of bug). */
        char real_root[MAX_PATH];
        resolve_real_root(project_root, real_root, sizeof(real_root));
        char world_state_path[PATH_BUF], hud_path[PATH_BUF];
        snprintf(world_state_path, sizeof(world_state_path), "%s/pieces/world_01/state.txt", real_root);
        int tick = read_kv_int(world_state_path, "tick", 0);
        snprintf(hud_path, sizeof(hud_path), "%s/pieces/display/hud.txt", real_root);
        char tickbuf[16];
        snprintf(tickbuf, sizeof(tickbuf), "tick %d", tick);
        write_kv_changed(hud_path, "line1", tickbuf);
        /* REAL, NEW 2026-09-15 (3), direct live request ("maybe u can
         * add <filename>:<desk-name> to the hud debug display for
         * sanity") - a real, live readback of exactly what this SAME
         * session thinks is loaded (world_01/state.txt's own map_id/
         * desk_id, the same two fields CONFIRM_START_MAP/CONFIRM_SET_
         * DESK write) - lets a click be sanity-checked without
         * guessing from the render alone whether a session picked up a
         * desk switch at all. */
        char map_id_hud[128] = "", desk_id_hud[64] = "";
        read_kv_str_local(world_state_path, "map_id", map_id_hud, sizeof(map_id_hud));
        read_kv_str_local(world_state_path, "desk_id", desk_id_hud, sizeof(desk_id_hud));
        char mdbuf[192];
        snprintf(mdbuf, sizeof(mdbuf), "%s:%s",
                 map_id_hud[0] ? map_id_hud : "(none)",
                 desk_id_hud[0] ? desk_id_hud : "(none)");
        write_kv_changed(hud_path, "line2", mdbuf);
    }

    char state_path[PATH_BUF], config_path[PATH_BUF];
    snprintf(state_path, sizeof(state_path), "%s/projects/piececraft-hq/pieces/pc_menu/state.txt", project_root);
    snprintf(config_path, sizeof(config_path), "%s/pieces/system/config.txt", project_root);

    /* REAL BUG FIX 2026-08-20 (see sim-smell-fix.md's own widget_cmds/
     * inbox.txt writeup): under the copy-based symlink-elimination
     * strategy, PRISC_PROJECT_ROOT stays the disposable session dir, but
     * board-viewer writes real inbox commands to the REAL (non-session)
     * project root - see OPEN_BOARD_WIDGET's own real_root resolution
     * above, board_widget_bridge.txt's inbox_path is resolved against
     * board-viewer's own focused_project_root, which IS real_root, not
     * the session dir. This op must drain the SAME real location board-
     * viewer actually writes to, not its own session-local copy (which
     * would silently never see new commands at all). */
    char inbox_real_root[PATH_BUF];
    resolve_real_root(project_root, inbox_real_root, sizeof(inbox_real_root));
    char inbox_path[PATH_BUF];
    snprintf(inbox_path, sizeof(inbox_path), "%s/pieces/system/widget_cmds/inbox.txt", inbox_real_root);
    char inbox_cmd_buf[MAX_LINE] = "";
    {
        FILE *ibf = fopen(inbox_path, "r");
        if (ibf) {
            if (fgets(inbox_cmd_buf, sizeof(inbox_cmd_buf), ibf)) {
                inbox_cmd_buf[strcspn(inbox_cmd_buf, "\r\n")] = '\0';
            }
            fclose(ibf);
        }
        if (inbox_cmd_buf[0]) {
            FILE *tf = fopen(inbox_path, "w");
            if (tf) fclose(tf);
        }
    }

    int key = atoi(argv[1]);

    if (key == 0 && !inbox_cmd_buf[0]) {
        char derived[128];
        get_current_piece_id(project_root, derived, sizeof(derived));
        char chtpm_state_path[PATH_BUF];
        snprintf(chtpm_state_path, sizeof(chtpm_state_path), "%s/pieces/apps/player_app/state.txt", project_root);
        char current_target[128];
        read_kv_str_local(chtpm_state_path, "active_target_id", current_target, sizeof(current_target));
        if (strcmp(derived, current_target) == 0) return 0;

        write_chtpm_bridge(derived);

        char marker_path[PATH_BUF];
        snprintf(marker_path, sizeof(marker_path), "%s/pieces/display/pc_screen_changed.txt", project_root);
        FILE *mf = fopen(marker_path, "a");
        if (mf) { fputc('.', mf); fclose(mf); }
        return 0;
    }

    char active_piece[128];
    get_current_piece_id(project_root, active_piece, sizeof(active_piece));

    MenuItem items[MAX_MENU_ITEMS];
    int item_count = load_menu_items(project_root, active_piece, items, MAX_MENU_ITEMS);

    int resolved_item = 0;
    if (key >= '0' && key <= '9') resolved_item = (key - '0') - 1;
    else if (key > 9 && key < 1000) resolved_item = key - 1;

    char message[MAX_LINE];
    read_kv_str_local(state_path, "last_message", message, sizeof(message));

    const char *cmd = NULL;
    if (inbox_cmd_buf[0]) {
        cmd = inbox_cmd_buf;
    } else if (resolved_item >= 1 && resolved_item <= item_count) {
        cmd = items[resolved_item - 1].command;
    }

    if (cmd) {
        if (strcmp(cmd, "CONFIRM_START") == 0) {
            /* REPLACED 2026-08-03, real Phase 1 divergence per
             * civ-vs-piece.md §2/§6: civ-txt's own Victory/Map/Combat
             * setup options and single-flat-board.txt generation are
             * gone - a voxel sandbox has neither concept. Real chunk
             * generation now: a random seed (civ-vs-piece.md's own
             * "auto-random on Confirm & Start" decision - manual seed
             * entry needs the house's real cli_io text-input mechanic,
             * flagged as separate later work, not blocking this), then
             * pc_generate_chunk.+x does the actual terrain/world/hero
             * state writing (see that op's own header comment for the
             * full writeup - seeded per-coordinate hash, not raw
             * srand(time()), since chunks must regenerate identically
             * later per design §2's decompression requirement). */
            write_kv(config_path, "game_state", "playing");

            unsigned int world_seed = (unsigned int)time(NULL) ^ (unsigned int)getpid();

#ifdef _WIN32
            {
                char env_kv[PATH_BUF + 32];
                snprintf(env_kv, sizeof(env_kv), "PRISC_PROJECT_ROOT=%s", project_root);
                _putenv(env_kv);
                char args[64];
                snprintf(args, sizeof(args), "%u 0 0", world_seed);
                int ok = win_run_pe("ops\\+x\\pc_generate_chunk.+x", args, project_root, 60000, 0);
                if (!ok) {
                    snprintf(message, sizeof(message),
                             "CONFIRM_START: pc_generate_chunk failed (Win spawn/write).");
                }
            }
#else
            {
                char gen_cmd[PATH_BUF + 64];
                snprintf(gen_cmd, sizeof(gen_cmd),
                         "PRISC_PROJECT_ROOT='%s' '%s/ops/+x/pc_generate_chunk.+x' %u 0 0 >/dev/null 2>&1",
                         project_root, project_root, world_seed);
                { int _rc = system(gen_cmd); (void)_rc; }
            }
#endif
            launch_clock_daemon_if_needed(project_root);
            launch_trigger_watcher_if_needed(project_root);

            snprintf(message, sizeof(message), "World generated (seed %u). Game started.", world_seed);
        } else if (strcmp(cmd, "CONFIRM_START_DEBUG") == 0) {
            /* Real premade "vanilla debug" flat map - see pc_generate_
             * chunk.c's own header comment on is_tree_column() for the
             * full writeup (direct instruction: "premade-map that is
             * mostly flat with just a few trees, as a vanilla debug
             * testing ground" + "i want to make sure he spawns on flat,
             * clearly visible ground level"). Same generation op, same
             * seed mechanism (still real/deterministic, just ignored
             * for height since flat mode fixes it) - only the extra
             * "flat" argv flag differs from CONFIRM_START above. */
            write_kv(config_path, "game_state", "playing");

            unsigned int world_seed = (unsigned int)time(NULL) ^ (unsigned int)getpid();

#ifdef _WIN32
            {
                char env_kv[PATH_BUF + 32];
                snprintf(env_kv, sizeof(env_kv), "PRISC_PROJECT_ROOT=%s", project_root);
                _putenv(env_kv);
                char args[64];
                snprintf(args, sizeof(args), "%u 0 0 flat", world_seed);
                int ok = win_run_pe("ops\\+x\\pc_generate_chunk.+x", args, project_root, 120000, 0);
                if (!ok) {
                    snprintf(message, sizeof(message),
                             "CONFIRM_START_DEBUG: pc_generate_chunk failed to launch.");
                }
            }
#else
            {
                char gen_cmd[PATH_BUF + 64];
                snprintf(gen_cmd, sizeof(gen_cmd),
                         "PRISC_PROJECT_ROOT='%s' '%s/ops/+x/pc_generate_chunk.+x' %u 0 0 flat >/dev/null 2>&1",
                         project_root, project_root, world_seed);
                { int _rc = system(gen_cmd); (void)_rc; }
            }
#endif
            launch_clock_daemon_if_needed(project_root);
            launch_trigger_watcher_if_needed(project_root);

            snprintf(message, sizeof(message), "Debug flat world generated. Game started.");
        } else if (strncmp(cmd, "CONFIRM_START_MAP:", 18) == 0) {
            /* REAL, NEW 2026-09-14 (EVENT-TRIGGER-LAYER-PLAN.md §3 Step
             * 3's own "smallest provable proof" fixture) - loads a real,
             * static, authored map (pieces/system/maps/<map_id>/) via
             * pc_generate_chunk.c's new map-load mode, instead of
             * procedural/flat generation. Same real dispatch shape as
             * CONFIRM_START_DEBUG above, only the generation-op argv
             * differs. Reachable today via the same inbox-relay
             * mechanism every other real command already uses
             * (`inbox_cmd_buf` above) - no menu button wired up yet,
             * left as a real, separate, later UI increment; the trigger
             * mechanism itself doesn't depend on one.
             *
             * REAL FIX 2026-09-15, direct live report ("would loading
             * 'default' load the default map?") - this branch NEVER
             * actually ran, for any map, ever, since it was first
             * written 2026-09-14: "CONFIRM_START_MAP:" is 18 real
             * characters (confirmed: `printf '%s' "CONFIRM_START_MAP:"
             * | wc -c` -> 18), but both this strncmp's length AND the
             * cmd+19 offset just below used 19 - a real off-by-one.
             * strncmp(..., 19) compares one byte past the literal's own
             * content into cmd's own next real character (e.g. 'd' of
             * "default") against the literal's implicit '\0' - always a
             * mismatch, so this branch was silently, permanently dead
             * code. Found via a live strace-less debug trace (added
             * fprintf right before this branch and one INSIDE it - the
             * outer one fired with the exact right cmd string, the
             * inner one never printed at all, proving the strncmp
             * itself was the break). Fixed to the real, counted length
             * (18) - cmd+18 (not +19) just below for the same reason. */
            write_kv(config_path, "game_state", "playing");
            /* This pick is the board's own page. Synch's pin must not
             * keep the name and the strip on the desk page. */
            {
                char pin_root[PATH_BUF], pin_path[PATH_BUF];
                resolve_real_root(project_root, pin_root, sizeof(pin_root));
                snprintf(pin_path, sizeof(pin_path), "%s/pieces/display/open_book_page.txt", pin_root);
                FILE *pf = fopen(pin_path, "w");
                if (pf) { fputs("source=board\n", pf); fclose(pf); }
            }

            char map_id_arg[128];
            snprintf(map_id_arg, sizeof(map_id_arg), "%s", cmd + 18);
            unsigned int world_seed = (unsigned int)time(NULL) ^ (unsigned int)getpid();

#ifdef _WIN32
            {
                char env_kv[PATH_BUF + 32];
                snprintf(env_kv, sizeof(env_kv), "PRISC_PROJECT_ROOT=%s", project_root);
                _putenv(env_kv);
                char args[192];
                snprintf(args, sizeof(args), "%u 0 0 map:%s", world_seed, map_id_arg);
                int ok = win_run_pe("ops\\+x\\pc_generate_chunk.+x", args, project_root, 120000, 0);
                if (!ok) {
                    snprintf(message, sizeof(message),
                             "CONFIRM_START_MAP: pc_generate_chunk failed to launch.");
                }
            }
#else
            {
                char gen_cmd[PATH_BUF + 192];
                snprintf(gen_cmd, sizeof(gen_cmd),
                         "PRISC_PROJECT_ROOT='%s' '%s/ops/+x/pc_generate_chunk.+x' %u 0 0 map:%s >/dev/null 2>&1",
                         project_root, project_root, world_seed, map_id_arg);
                { int _rc = system(gen_cmd); (void)_rc; }
            }
#endif
            launch_clock_daemon_if_needed(project_root);
            launch_trigger_watcher_if_needed(project_root);

            snprintf(message, sizeof(message), "Map '%s' loaded. Game started.", map_id_arg);
        } else if (strncmp(cmd, "CONFIRM_SET_DESK:", sizeof("CONFIRM_SET_DESK:") - 1) == 0) {
            /* REAL, NEW 2026-09-15 (2), direct live request ("what if
             * we made a default desk 2... so i could validate desk
             * switching works") - real desk switching, wired the same
             * way CONFIRM_START_MAP is, deliberately using
             * sizeof(LITERAL)-1 instead of a hand-counted length
             * constant (per this same session's own off-by-one bug in
             * CONFIRM_START_MAP just above, and the harness-hardening
             * TODO it produced) so this can never suffer that exact
             * class of bug. Reloads the CURRENTLY loaded map
             * (world_01/state.txt's own map_id, same live field
             * CONFIRM_START_MAP/pc_generate_chunk.c write/read - NOT
             * board_config.txt) with a different desk_id - a no-op if
             * no map is loaded (empty map_id = procedural/flat world,
             * no desk concept applies). */
            char real_root_local[PATH_BUF];
            resolve_real_root(project_root, real_root_local, sizeof(real_root_local));
            char world_state_path[PATH_BUF];
            snprintf(world_state_path, sizeof(world_state_path), "%s/pieces/world_01/state.txt", real_root_local);
            char cur_map_id[128];
            read_kv_str_local(world_state_path, "map_id", cur_map_id, sizeof(cur_map_id));
            if (!cur_map_id[0]) {
                snprintf(message, sizeof(message), "No map loaded - nothing to switch desks on.");
            } else {
                write_kv(config_path, "game_state", "playing");
                {
                    char pin_root[PATH_BUF], pin_path[PATH_BUF];
                    resolve_real_root(project_root, pin_root, sizeof(pin_root));
                    snprintf(pin_path, sizeof(pin_path), "%s/pieces/display/open_book_page.txt", pin_root);
                    FILE *pf = fopen(pin_path, "w");
                    if (pf) { fputs("source=board\n", pf); fclose(pf); }
                }
                char desk_id_arg[64];
                snprintf(desk_id_arg, sizeof(desk_id_arg), "%s", cmd + (sizeof("CONFIRM_SET_DESK:") - 1));
                unsigned int world_seed = (unsigned int)time(NULL) ^ (unsigned int)getpid();
#ifdef _WIN32
                {
                    char env_kv[PATH_BUF + 32];
                    snprintf(env_kv, sizeof(env_kv), "PRISC_PROJECT_ROOT=%s", project_root);
                    _putenv(env_kv);
                    char args[192];
                    snprintf(args, sizeof(args), "%u 0 0 map:%s:%s", world_seed, cur_map_id, desk_id_arg);
                    int ok = win_run_pe("ops\\+x\\pc_generate_chunk.+x", args, project_root, 120000, 0);
                    if (!ok) {
                        snprintf(message, sizeof(message),
                                 "CONFIRM_SET_DESK: pc_generate_chunk failed to launch.");
                    }
                }
#else
                {
                    char gen_cmd[PATH_BUF + 192];
                    snprintf(gen_cmd, sizeof(gen_cmd),
                             "PRISC_PROJECT_ROOT='%s' '%s/ops/+x/pc_generate_chunk.+x' %u 0 0 'map:%s:%s' >/dev/null 2>&1",
                             project_root, project_root, world_seed, cur_map_id, desk_id_arg);
                    { int _rc = system(gen_cmd); (void)_rc; }
                }
#endif
                launch_clock_daemon_if_needed(project_root);
                launch_trigger_watcher_if_needed(project_root);
                snprintf(message, sizeof(message), "Desk '%s' loaded.", desk_id_arg);
            }
        } else if (strcmp(cmd, "END_TURN") == 0) {
            /* Manual tick-advance fallback (design §5, phase2-plan.md
             * §6 step 1) - the SAME real world_01/state.txt tick
             * counter real movement now also advances (see bv_menu_
             * input.c's own MOVE-notifies-host wiring), not a separate
             * civ-txt-leftover "turn" counter. */
            int tick = advance_tick(project_root);
            char details[128];
            snprintf(details, sizeof(details), "tick:%d", tick);
            ledger_append(project_root, tick, "player", "end_turn", details);
            tick_animals(project_root, tick);
            snprintf(message, sizeof(message), "Tick %d.", tick);
        } else if (strcmp(cmd, "TOGGLE_AUTOTICK") == 0) {
            /* REAL, NEW 2026-08-04, direct instruction ("] will start
             * or stop autotick"). The actual real-time advancement
             * (elapsed wall-clock -> game seconds, chicken wander on
             * each real game-minute crossed) lives in pc_compose_frame.
             * c's own advance_game_clock() - runs every real poll
             * regardless of which key was last pressed, so this
             * handler's ENTIRE job is flipping the one real flag that
             * gates it. */
            char real_root_ws[PATH_BUF];
            resolve_real_root(project_root, real_root_ws, sizeof(real_root_ws));
            char world_state_path[PATH_BUF];
            snprintf(world_state_path, sizeof(world_state_path), "%s/pieces/world_01/state.txt", real_root_ws);
            int enabled = read_kv_int(world_state_path, "autotick_enabled", 0);
            enabled = !enabled;
            write_kv_int(world_state_path, "autotick_enabled", enabled);
            if (enabled) {
                write_kv_int(world_state_path, "autotick_last_real_ms", 0); /* real, fresh baseline - see advance_game_clock()'s own header comment on why 0 means "just starting" */
                /* REAL FIX 2026-09-09, direct live report ("dont see sun
                 * even after pressing '.'"): clock ADVANCEMENT is
                 * exclusively pc_clock_daemon.c's job now (see
                 * pc_compose_frame.c read_game_clock_ms()'s header -
                 * this file no longer advances anything). The daemon is
                 * only launched at CONFIRM_START/CONFIRM_START_DEBUG, so
                 * toggling autotick on for an already-"playing" world
                 * (engine-mode board launch, no fresh world-gen) flipped
                 * the flag with nothing running to act on it - clock
                 * frozen, sun/sky frozen. Same launch guard the
                 * world-gen paths use; no-op if the daemon is already
                 * alive (pid-file + kill(pid,0) check). */
                launch_clock_daemon_if_needed(project_root);
                launch_trigger_watcher_if_needed(project_root);
            }
            snprintf(message, sizeof(message), "Autotick %s.", enabled ? "ON" : "off");
        } else if (strcmp(cmd, "CYCLE_TICK_SPEED") == 0) {
            /* REAL, NEW 2026-08-04, direct instruction ("[" cycles time
             * speeds) - real fixed cycle through every real rate
             * pc_compose_frame.c's own advance_game_clock() understands
             * (cent/sec/min/hour/day, same real names/order the user's
             * own game_centiseconds_per_real_millisecond table used). */
            char real_root_ws[PATH_BUF];
            resolve_real_root(project_root, real_root_ws, sizeof(real_root_ws));
            char world_state_path[PATH_BUF];
            snprintf(world_state_path, sizeof(world_state_path), "%s/pieces/world_01/state.txt", real_root_ws);
            char speed[16] = "min";
            read_kv_str_local(world_state_path, "autotick_speed", speed, sizeof(speed));
            const char *next_speed = "min";
            if (strcmp(speed, "cent") == 0) next_speed = "sec";
            else if (strcmp(speed, "sec") == 0) next_speed = "min";
            else if (strcmp(speed, "min") == 0) next_speed = "hour";
            else if (strcmp(speed, "hour") == 0) next_speed = "day";
            else if (strcmp(speed, "day") == 0) next_speed = "cent";
            write_kv(world_state_path, "autotick_speed", next_speed);
            snprintf(message, sizeof(message), "Tick speed: %s.", next_speed);
        } else if (strcmp(cmd, "MOVE") == 0) {
            /* Real movement-driven tick advance (design §5, direct
             * instruction "movement will end turn and so can button").
             * board-viewer's own bv_menu_input.c now appends this
             * action to this host's own real inbox every time the
             * xelector's real position actually changes (arrow keys) -
             * this handler doesn't move anything itself (the xelector's
             * own pos_x/y/z were already written directly by board-
             * viewer, cross-project, before this ever arrives here) -
             * it only advances the shared world tick, matching END_
             * TURN's own real counter exactly. */
            int tick = advance_tick(project_root);
            char details[128];
            snprintf(details, sizeof(details), "tick:%d", tick);
            ledger_append(project_root, tick, "player", "move", details);
            tick_animals(project_root, tick);

            /* REAL, NEW 2026-09-14 (EVENT-TRIGGER-LAYER-PLAN.md §3 Step
             * 1) - board-viewer already wrote the xelector's own new
             * pos_x/pos_y before this MOVE ever arrived here (this
             * handler's own header comment above), so it's real,
             * current data to check against events.pdl right now. */
            {
                char real_root_for_touch[PATH_BUF];
                resolve_real_root(project_root, real_root_for_touch, sizeof(real_root_for_touch));
                char xelector_state_path[PATH_BUF];
                snprintf(xelector_state_path, sizeof(xelector_state_path), "%s/pieces/xelector_01/state.txt", real_root_for_touch);
                int px = read_kv_int(xelector_state_path, "pos_x", -9999);
                int py = read_kv_int(xelector_state_path, "pos_y", -9999);
                if (px != -9999 && py != -9999)
                    check_player_touch_trigger(project_root, tick, px, py);
            }
        } else if (strncmp(cmd, "JUMP", 4) == 0) {
            /* Real plumbing, honest stub mechanic (phase2-plan.md §6
             * step 1 - real jump PHYSICS is genuinely later work, this
             * wires the real key->inbox->dispatch path end-to-end so
             * Phase 2's own possession/constraint system has something
             * real to build on, per that doc's own §3 writeup). Jump
             * still advances the real world tick (a real action did
             * happen), and posts a real, honest ledger entry - not
             * pretending physics exists yet. */
            int tick = advance_tick(project_root);
            char details[128];
            snprintf(details, sizeof(details), "tick:%d", tick);
            ledger_append(project_root, tick, "player", "jump", details);
            tick_animals(project_root, tick);
            snprintf(message, sizeof(message), "Jump (tick %d) - physics not implemented yet.", tick);
        } else if (strncmp(cmd, "MINE", 4) == 0) {
            /* Same real-plumbing-honest-stub shape as JUMP above - real
             * block removal is Phase 2's own pc_break_block op
             * (civ-vs-piece.md §6, not built this pass). */
            int tick = advance_tick(project_root);
            char details[128];
            snprintf(details, sizeof(details), "tick:%d", tick);
            ledger_append(project_root, tick, "player", "mine", details);
            tick_animals(project_root, tick);
            snprintf(message, sizeof(message), "Mine (tick %d) - block removal not implemented yet.", tick);
        } else if (strncmp(cmd, "BUILD", 5) == 0) {
            /* Same real-plumbing-honest-stub shape as JUMP/MINE above -
             * real block placement is Phase 2's own pc_place_block op
             * (civ-vs-piece.md §6, not built this pass). */
            int tick = advance_tick(project_root);
            char details[128];
            snprintf(details, sizeof(details), "tick:%d", tick);
            ledger_append(project_root, tick, "player", "build", details);
            tick_animals(project_root, tick);
            snprintf(message, sizeof(message), "Build (tick %d) - block placement not implemented yet.", tick);
        } else if (strcmp(cmd, "CTX_MENU") == 0) {
            /* MILESTONE E slice 2 - the ctx_menu VERB (keybinds.pdl,
             * fires even unpossessed) reaches here. Launch the shared
             * context-menu window on whatever pick.txt currently says. */
            char rr[MAX_PATH];
            resolve_real_root(project_root, rr, sizeof(rr));
            {   /* breadcrumb: proves the verb arrived even if the
                 * script can't open a window (e.g. no renderer built) */
                char lg[MAX_PATH];
                snprintf(lg, sizeof(lg), "%s/pieces/display/ctx_menu.log", rr);
                FILE *lf = fopen(lg, "a");
                if (lf) { fprintf(lf, "CTX_MENU verb reached pc_menu_input (root=%s)\n", rr); fclose(lf); }
            }
#ifndef _WIN32
            char c[MAX_PATH * 2];
            snprintf(c, sizeof(c),
                     "setsid sh '%s/ops/pc_entity_ctx.sh' '%s' >>'%s/pieces/display/ctx_menu.log' 2>&1 &",
                     rr, rr, rr);
            int rc = system(c); (void)rc;
#endif
            snprintf(message, sizeof(message), "context menu");
        } else if (strncmp(cmd, "CTX_", 4) == 0 && strcmp(cmd, "CTX_MENU") != 0) {
            /* CTX_<VERB> x y z id kind glyph template  ('_' = empty).
             * append.sh (pc_entity_ctx.sh) emits this shape. */
            char verb[16] = "";
            int x = 0, y = 0, z = 0;
            char id[64] = "", kind[32] = "", glyph[8] = "", tmpl[64] = "";
            sscanf(cmd, "CTX_%15s", verb);
            const char *rest = strchr(cmd, ' ');
            if (rest) sscanf(rest + 1, "%d %d %d %63s %31s %7s %63s",
                             &x, &y, &z, id, kind, glyph, tmpl);
            #define UNDOT(s) do { if (strcmp((s), "_") == 0) (s)[0] = '\0'; } while (0)
            UNDOT(id); UNDOT(kind); UNDOT(glyph); UNDOT(tmpl);
            #undef UNDOT
            char clip[PATH_BUF]; char rr_c[MAX_PATH];
            resolve_real_root(project_root, rr_c, sizeof(rr_c));
            snprintf(clip, sizeof(clip), "%s/pieces/display/ctx_clipboard.txt", rr_c);

            if (strcmp(verb, "INSPECT") == 0) {
                snprintf(message, sizeof(message), "%s%s @ %d,%d,%d",
                         kind[0] ? kind : "cell", id[0] ? id : "", x, y, z);
            } else if (strcmp(verb, "DELETE") == 0) {
                if (!ctx_delete_world_entity(project_root, id, x, y, z, message, sizeof(message))
                    && strcmp(kind, "voxel") == 0)
                    ctx_set_voxel(project_root, x, y, z, '_', message, sizeof(message));
            } else if (strcmp(verb, "COPY") == 0) {
                FILE *cf = fopen(clip, "w");
                if (cf) {
                    fprintf(cf, "kind=%s\nglyph=%s\ntemplate=%s\nid=%s\n",
                            kind, glyph, tmpl, id);
                    fclose(cf);
                }
                snprintf(message, sizeof(message), "Copied %s", kind[0] ? kind : "cell");
            } else if (strcmp(verb, "PASTE") == 0) {
                char ck[32] = "", cg[8] = "", ctpl[64] = "", cid[64] = "";
                read_kv_str_local(clip, "kind", ck, sizeof(ck));
                read_kv_str_local(clip, "glyph", cg, sizeof(cg));
                read_kv_str_local(clip, "template", ctpl, sizeof(ctpl));
                read_kv_str_local(clip, "id", cid, sizeof(cid));
                if (strcmp(ck, "voxel") == 0 && cg[0])
                    ctx_set_voxel(project_root, x, y, z, cg[0], message, sizeof(message));
                else if (ctpl[0] || cid[0])
                    ctx_place_entity(project_root, ctpl[0] ? ctpl : cid, x, y, z,
                                     message, sizeof(message));
                else
                    snprintf(message, sizeof(message), "Clipboard empty - Copy something first");
            } else if (strcmp(verb, "PLACE") == 0) {
                snprintf(message, sizeof(message), "Place: pick a block palette (todo)");
            } else if (strcmp(verb, "STOP") == 0) {
                /* REAL, NEW 2026-09-29 - matches asa/ava's own meta.pdl:
                 * Stop is a real, deliberate `void` everywhere in this
                 * house (no pal anywhere implements a real Stop yet) -
                 * matched here, not invented as a fake promise this menu
                 * doesn't keep. (ACT used to be handled in this same
                 * branch via the CTX_ inbox - removed 2026-09-29: Act is
                 * a pure UI launch now wired directly as the menu item's
                 * own action= via act_menu_row.sh, same real
                 * dispatch_action() path a desk entity's Act uses,
                 * bypassing this inbox entirely - see pc_entity_ctx.sh's
                 * own header comment on that item.) */
                snprintf(message, sizeof(message), "Stop: not implemented (house-wide - see asa/meta.pdl's own Stop=void)");
            } else if (strcmp(verb, "EVENTS") == 0 || strcmp(verb, "INVENTORY") == 0 || strcmp(verb, "DIR") == 0) {
                /* REAL FIX 2026-09-30, direct instruction ("when i click
                 * their entity i expect to see same kind of context menu
                 * that the desk entities get, nothing different") -
                 * these three exactly mirror the real METHOD rows a desk
                 * pal's own meta.pdl already uses (see e.g.
                 * xyzfs/.../pals/door_civ/meta.pdl's Events (hq)/
                 * Inventory/Dir rows) - same events-hq/button.sh call,
                 * same file-explorer inventory-instance shape, same
                 * xdg-open. Only reachable for entity-like kinds (hero/
                 * tree/chicken/entity, see pc_entity_ctx.sh's VERBS) - a
                 * bare voxel/air cell has no real pieces/<id> dir for
                 * any of these three to act on. */
                if (!id[0]) {
                    snprintf(message, sizeof(message), "%s - no entity here", verb);
                } else {
                    char house_root_path[PATH_BUF], house_root[PATH_BUF] = "";
                    (void)house_root_path;
                    loc_house_root(rr_c, house_root, sizeof(house_root));   /* shared resolver, no file required */
                    if (!house_root[0]) {
                        snprintf(message, sizeof(message), "%s - cannot find the house root for this project", verb);
                    } else {
                        char ent_dir[PATH_BUF];
                        snprintf(ent_dir, sizeof(ent_dir), "%s/pieces/%s", rr_c, id);
#ifndef _WIN32
                        char c[PATH_BUF * 3];
                        if (strcmp(verb, "EVENTS") == 0) {
                            snprintf(c, sizeof(c),
                                "sh '%s/&.widgits/_shared-lib/kh_spawn.sh' '%s' 0 %s -- sh -c 'exec \"%s/&.widgits/events-hq/button.sh\" \"%s\" \"%s\"' >/dev/null 2>&1 &",
                                house_root, house_root, "pchq-events-hq", house_root, ent_dir, house_root);
                        } else if (strcmp(verb, "INVENTORY") == 0) {
                            snprintf(c, sizeof(c),
                                "sh '%s/&.widgits/_shared-lib/kh_spawn.sh' '%s' 0 %s -- sh -c 'H=\"%s\"; I=\"$H/&.widgits/file-explorer/instances/inv-pchq-%s\"; mkdir -p \"%s/inventory\" \"$I\"; printf \"mode=LOAD\\nstart_dir=%s/inventory\\n\" > \"$I/fe_request.txt\"; exec sh \"$H/&.widgits/file-explorer/button.sh\" run-instance \"$I\"' >/dev/null 2>&1 &",
                                house_root, house_root, "pchq-inventory-fe", house_root, id, ent_dir, ent_dir);
                        } else {
                            snprintf(c, sizeof(c), "sh '%s/&.widgits/_shared-lib/kh_spawn.sh' '%s' 0 %s -- xdg-open '%s' >/dev/null 2>&1 &", house_root, house_root, "pchq-xdg-open", ent_dir);
                        }
                        int rc = system(c); (void)rc;
#endif
                        snprintf(message, sizeof(message), "%s: %s", verb, id);
                    }
                }
            } else {
                snprintf(message, sizeof(message), "%s - not implemented yet", verb);
            }
        } else if (strcmp(cmd, "OPEN_BOARD_WIDGET") == 0) {
            open_board_widget(project_root, message, sizeof(message));
        } else if (strcmp(cmd, "OPEN_VIEW_EDITOR") == 0) {
            /* REAL, NEW 2026-08-04, direct instruction - the new "View
             * Editor" menu entry added alongside "View Board". Honest
             * stub for now: the real editor widget (file-menu/maps/
             * tiles/db/plugins/play-pause-reset) doesn't exist yet -
             * this is real, working PLUMBING (the button, the command,
             * this handler) so the real widget has somewhere to plug
             * in later, not a placeholder that silently does nothing.
             * See piececraft-hq-blueprint.md once written for the real
             * design this will eventually open. */
            snprintf(message, sizeof(message),
                     "View Editor - not built yet (see piececraft-hq-blueprint.md).");
        } else if (strcmp(cmd, "SWITCH_WORLD") == 0) {
            /* REAL, NEW 2026-08-30 (Piece 1 implementation): navigate to
             * the select_world piece (in-scene world selection screen,
             * replacing the old blocking new_game setup). */
            char layout_path[PATH_BUF];
            snprintf(layout_path, sizeof(layout_path), "%s/pieces/display/current_layout.txt", project_root);
            FILE *lf = fopen(layout_path, "w");
            if (lf) {
                fprintf(lf, "pieces/chtpm/layouts/select_world.chtpm\n");
                fclose(lf);
            }
            snprintf(message, sizeof(message), "Loading world select screen...");
        } else if (strncmp(cmd, "DOOM_HANGAR:", 12) == 0) {
            /* 2026-12-01 (owner: the hangar keys): a VERB row in keybinds.pdl sends DOOM_HANGAR:move:N (or :fire). Only the
             * argument characters a shell word can hold are passed on; doom_event.sh hangar checks the desk and does nothing elsewhere. */
            char hv[64] = "";
            int hok = 1;
            snprintf(hv, sizeof(hv), "%s", cmd + 12);
            for (char *p = hv; *p; p++) {
                if (*p == ':') *p = ' ';
                else if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || *p == ' ')) hok = 0;
            }
            if (hok) {
                char real_root[PATH_BUF];
                resolve_real_root(project_root, real_root, sizeof(real_root));
                char hcmd[PATH_BUF * 2];
                /* 2026-12-22 (owner: Doom must run in the editor): the script is the Doom book's, found from the HOUSE. The old path was <this window's real root>/ops/doom_event.sh, which only a piececraft window has; the editor package (rpg-edit-hq-pchq) has no ops folder, so the hangar verbs silently never ran there. */
                char hroot[PATH_BUF] = "";
                loc_house_root(project_root, hroot, sizeof(hroot));
                if (hroot[0]) snprintf(hcmd, sizeof(hcmd), "sh '%s/@.apps/piececraft-hq/ops/doom_event.sh' hangar %s", hroot, hv);
                else snprintf(hcmd, sizeof(hcmd), "sh '%s/ops/doom_event.sh' hangar %s", real_root, hv);
                int _rc = system(hcmd);
                (void)_rc;
            }
        } else if (strncmp(cmd, "LOAD_WORLD:", 11) == 0) {
            /* REAL, NEW 2026-08-30: load a saved piececraft world by name.
             * Calls pc_world_manager.+x to handle the actual file copying
             * and state restoration. */
            const char *world_name = cmd + 11;
            char real_root[PATH_BUF];
            resolve_real_root(project_root, real_root, sizeof(real_root));

            char manager_cmd[PATH_BUF * 2];
#ifdef _WIN32
            {
                char env_kv[PATH_BUF + 32];
                snprintf(env_kv, sizeof(env_kv), "PRISC_PROJECT_ROOT=%s", project_root);
                _putenv(env_kv);
                char args[PATH_BUF];
                snprintf(args, sizeof(args), "load %s", world_name);
                int ok = win_run_pe("ops\\+x\\pc_world_manager.+x", args, project_root, 30000, 0);
                if (!ok) {
                    snprintf(message, sizeof(message), "LOAD_WORLD: pc_world_manager failed.");
                } else {
                    snprintf(message, sizeof(message), "World '%s' loaded. Returning to game...", world_name);
                    char layout_path[PATH_BUF];
                    snprintf(layout_path, sizeof(layout_path), "%s/pieces/display/current_layout.txt", project_root);
                    FILE *lf = fopen(layout_path, "w");
                    if (lf) {
                        fprintf(lf, "pieces/chtpm/layouts/main.chtpm\n");
                        fclose(lf);
                    }
                }
            }
#else
            {
                snprintf(manager_cmd, sizeof(manager_cmd),
                         "PRISC_PROJECT_ROOT='%s' '%s/ops/+x/pc_world_manager.+x' load '%s' >/dev/null 2>&1",
                         project_root, project_root, world_name);
                int rc = system(manager_cmd);
                if (rc != 0) {
                    snprintf(message, sizeof(message), "LOAD_WORLD: pc_world_manager failed.");
                } else {
                    snprintf(message, sizeof(message), "World '%s' loaded. Returning to game...", world_name);
                    char layout_path[PATH_BUF];
                    snprintf(layout_path, sizeof(layout_path), "%s/pieces/display/current_layout.txt", project_root);
                    FILE *lf = fopen(layout_path, "w");
                    if (lf) {
                        fprintf(lf, "pieces/chtpm/layouts/main.chtpm\n");
                        fclose(lf);
                    }
                }
            }
#endif
        } else if (strcmp(cmd, "CREATE_WORLD_SEEDED") == 0) {
            /* REAL, NEW 2026-08-30: create a new seeded world. Same as the
             * old CONFIRM_START flow, but now refactored within the in-scene
             * world select screen. Saves the new world to pieces/piececraft-
             * desks/ with auto-generated name based on timestamp. */
            write_kv(config_path, "game_state", "playing");

            unsigned int world_seed = (unsigned int)time(NULL) ^ (unsigned int)getpid();
            time_t now = time(NULL);
            struct tm *tm_info = localtime(&now);
            char world_name[64];
            strftime(world_name, sizeof(world_name), "world_%Y%m%d_%H%M%S", tm_info);

#ifdef _WIN32
            {
                char env_kv[PATH_BUF + 32];
                snprintf(env_kv, sizeof(env_kv), "PRISC_PROJECT_ROOT=%s", project_root);
                _putenv(env_kv);
                char args[64];
                snprintf(args, sizeof(args), "%u 0 0", world_seed);
                int ok = win_run_pe("ops\\+x\\pc_generate_chunk.+x", args, project_root, 60000, 0);
                if (!ok) {
                    snprintf(message, sizeof(message),
                             "CREATE_WORLD_SEEDED: pc_generate_chunk failed (Win spawn/write).");
                } else {
                    snprintf(message, sizeof(message), "Seeded world created (seed %u). Returning to game...", world_seed);
                    char layout_path[PATH_BUF];
                    snprintf(layout_path, sizeof(layout_path), "%s/pieces/display/current_layout.txt", project_root);
                    FILE *lf = fopen(layout_path, "w");
                    if (lf) {
                        fprintf(lf, "pieces/chtpm/layouts/main.chtpm\n");
                        fclose(lf);
                    }
                }
            }
#else
            {
                char gen_cmd[PATH_BUF + 64];
                snprintf(gen_cmd, sizeof(gen_cmd),
                         "PRISC_PROJECT_ROOT='%s' '%s/ops/+x/pc_generate_chunk.+x' %u 0 0 >/dev/null 2>&1",
                         project_root, project_root, world_seed);
                int rc = system(gen_cmd);
                if (rc != 0) {
                    snprintf(message, sizeof(message), "CREATE_WORLD_SEEDED: pc_generate_chunk failed.");
                } else {
                    snprintf(message, sizeof(message), "Seeded world created (seed %u). Returning to game...", world_seed);
                    char layout_path[PATH_BUF];
                    snprintf(layout_path, sizeof(layout_path), "%s/pieces/display/current_layout.txt", project_root);
                    FILE *lf = fopen(layout_path, "w");
                    if (lf) {
                        fprintf(lf, "pieces/chtpm/layouts/main.chtpm\n");
                        fclose(lf);
                    }
                }
            }
#endif
            launch_clock_daemon_if_needed(project_root);
            launch_trigger_watcher_if_needed(project_root);

        } else if (strcmp(cmd, "CREATE_WORLD_DEBUG") == 0) {
            /* REAL, NEW 2026-08-30: create a new debug flat world. Same as
             * the old CONFIRM_START_DEBUG flow, refactored within the
             * in-scene world select screen. */
            write_kv(config_path, "game_state", "playing");

            unsigned int world_seed = (unsigned int)time(NULL) ^ (unsigned int)getpid();
            time_t now = time(NULL);
            struct tm *tm_info = localtime(&now);
            char world_name[64];
            strftime(world_name, sizeof(world_name), "debug_%Y%m%d_%H%M%S", tm_info);

#ifdef _WIN32
            {
                char env_kv[PATH_BUF + 32];
                snprintf(env_kv, sizeof(env_kv), "PRISC_PROJECT_ROOT=%s", project_root);
                _putenv(env_kv);
                char args[64];
                snprintf(args, sizeof(args), "%u 0 0 flat", world_seed);
                int ok = win_run_pe("ops\\+x\\pc_generate_chunk.+x", args, project_root, 120000, 0);
                if (!ok) {
                    snprintf(message, sizeof(message),
                             "CREATE_WORLD_DEBUG: pc_generate_chunk failed to launch.");
                } else {
                    snprintf(message, sizeof(message), "Debug flat world created. Returning to game...");
                    char layout_path[PATH_BUF];
                    snprintf(layout_path, sizeof(layout_path), "%s/pieces/display/current_layout.txt", project_root);
                    FILE *lf = fopen(layout_path, "w");
                    if (lf) {
                        fprintf(lf, "pieces/chtpm/layouts/main.chtpm\n");
                        fclose(lf);
                    }
                }
            }
#else
            {
                char gen_cmd[PATH_BUF + 64];
                snprintf(gen_cmd, sizeof(gen_cmd),
                         "PRISC_PROJECT_ROOT='%s' '%s/ops/+x/pc_generate_chunk.+x' %u 0 0 flat >/dev/null 2>&1",
                         project_root, project_root, world_seed);
                int rc = system(gen_cmd);
                if (rc != 0) {
                    snprintf(message, sizeof(message), "CREATE_WORLD_DEBUG: pc_generate_chunk failed.");
                } else {
                    snprintf(message, sizeof(message), "Debug flat world created. Returning to game...");
                    char layout_path[PATH_BUF];
                    snprintf(layout_path, sizeof(layout_path), "%s/pieces/display/current_layout.txt", project_root);
                    FILE *lf = fopen(layout_path, "w");
                    if (lf) {
                        fprintf(lf, "pieces/chtpm/layouts/main.chtpm\n");
                        fclose(lf);
                    }
                }
            }
#endif
            launch_clock_daemon_if_needed(project_root);
            launch_trigger_watcher_if_needed(project_root);
        }
    }

    write_kv(state_path, "last_message", message);

    char marker_path[PATH_BUF];
    snprintf(marker_path, sizeof(marker_path), "%s/pieces/display/pc_screen_changed.txt", project_root);
    FILE *mf = fopen(marker_path, "a");
    if (mf) { fputc('.', mf); fclose(mf); }

    return 0;
}
