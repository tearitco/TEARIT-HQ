/* bv_dispatch - board-viewer's one-shot game-loop op, TPMOS diamond
 * shape. Direct port of 101.mutaclsym...19.00/ops/game_dispatch.c's
 * "read ALL keys -> dispatch each -> render once -> exit" architecture
 * (pchq-vs-tpmos.md APPENDIX A, plan P-5). Replaces the pre-diamond
 * pal/main_module.pal loop that did ONE key + FOUR fork-ops + a full
 * bv_render_3d raymarch per 30ms iteration (~11-20 xelector moves/s).
 *
 * pal/main_module.pal now just:  loop: exec ./ops/+x/bv_dispatch ;
 *                                      sleep 16667 ; j loop
 *
 * Per tick this op:
 *   1. reads EVERY pending line of pieces/apps/player_app/interact_relay
 *      .txt into memory, then truncates it (same race-free drain
 *      game_dispatch.c uses),
 *   2. also notes whether pieces/display/bv_screen_changed.txt grew
 *      (host-driven board update - piece moved, map reload, etc.),
 *   3. forks ops/+x/bv_menu_input.+x <key> for each drained key (the
 *      exact per-key op the old loop called - reused, not reimplemented;
 *      key==0 is a no-op in that binary so idle ticks cost nothing),
 *   4. if any key was processed OR the screen changed, renders ONCE:
 *      bv_render_3d -> bv_compose_frame -> frame_changed marker.
 *
 * Idle tick (no keys, no screen change) = this process forks nothing,
 * does ~2 stat()s, exits. Held arrow key = N cheap bv_menu_input forks
 * + ONE raymarch per 16ms frame instead of per key.
 *
 * Self-contained, no shared headers. Usage: bv_dispatch.+x (no args).
 */
#define _GNU_SOURCE
#include "bv_move_range.c"   /* shared Move range finder + animation helpers */
#include "../../_shared-lib/cpu_admit.c"   /* cpu_admit_check: no NEW engine while the machine is busy (owner 2026-12-24); CPU_ADMIT_OVERRIDE for testing limits only */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#ifndef _WIN32
#include <sys/resource.h>   /* REAL WIN FIX 2026-12-18: MinGW has no sys/resource.h and this file never calls rusage/rlimit - include is dead on Windows */
#endif
#include <sys/stat.h>
#include <signal.h>
#include <fcntl.h>
#include <time.h>

#define MAX_LINE 512
#define PATH_BUF 4096
#define RELAY_BUF (MAX_LINE * 64)   /* plenty for a frame's worth of held-key input */

/* held-vs-released key handling (mc-speed-algos.md §7,
 * BOARD-VIEWER-3D-PERF-CEILING.md §6). khtpm writes each relay line as
 * "<code> <monotonic_ms>". A line older than the stale window means
 * the user has already let go and this is just backlog that piled up
 * behind a slow render - drop it so movement stops promptly on
 * release instead of coasting through the queue. A bare "<code>" line
 * (older khtpm) has no timestamp -> treated as fresh, exactly as
 * before (reverse compatible).
 *
 * The window is ADAPTIVE: a fixed 120ms was wrong under load - when a
 * frame takes 300-450ms, every key after the first ages out and the
 * xelector under-moves ("inaccurate"). Track the real cost instead:
 * stale = clamp(2 x last_3d_render_ms, floor, ceil). */
#define RELAY_STALE_FLOOR_MS 150
#define RELAY_STALE_CEIL_MS  900

static long long mono_ms(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}
/* also cap a backlog RUN of the same arrow key to a few moves/tick so
 * a deep queue can't teleport the xelector. */
#define BVD_ARROW_RUN_CAP 3

static char project_root[PATH_BUF] = "";

static void resolve_root(void) {
    const char *env = getenv("PRISC_PROJECT_ROOT");
    if (env && env[0]) {
        snprintf(project_root, sizeof(project_root), "%s", env);
    } else if (!getcwd(project_root, sizeof(project_root))) {
        project_root[0] = '\0';
    }
}

static void pj(char *dst, size_t sz, const char *rel) {
    snprintf(dst, sz, "%s/%s", project_root, rel);
}
/* D155: the engine is respawned by this dispatcher while the board window is open (loop_guard no longer ends the loop on a crash). A broken engine (bad binary, no GPU) would be started on every tick, so a spawn is allowed at most once per ENGINE_SPAWN_GAP_MS; the stamp is a monotonic-ms file in the session (one small file, rewritten). */
#define ENGINE_SPAWN_GAP_MS 5000
/* D155: is the resident engine expected (the session has .gpu_enabled), missing (no live pid in .gpu_render.pid) and a respawn due (the 5 s gap since the last attempt has passed)? Read-only: it stamps nothing; engine_spawn_allowed() below does at the spawn site. Lets the tick respawn a dead engine in a window that nobody is touching, without a render every tick while it stays down. */
static int engine_respawn_due(void) {
    char gf[4400], gp[4400], sp[4400]; pj(gf, sizeof gf, "pieces/display/.gpu_enabled"); pj(gp, sizeof gp, "pieces/display/.gpu_render.pid"); pj(sp, sizeof sp, "pieces/display/.engine_spawn_ms");
    if (access(gf, F_OK) != 0) return 0;
    long pid = 0; FILE *pf = fopen(gp, "r"); if (pf) { if (fscanf(pf, "%ld", &pid) != 1) pid = 0; fclose(pf); }
    if (pid > 0 && kill((pid_t)pid, 0) == 0) return 0;
    long long last = 0, now = mono_ms(); FILE *f = fopen(sp, "r"); if (f) { if (fscanf(f, "%lld", &last) != 1) last = 0; fclose(f); }
    return !(last > 0 && now >= last && now - last < ENGINE_SPAWN_GAP_MS);
}
static int engine_spawn_allowed(void) {
    { double ld; int cn, ovr; if (!cpu_admit_check(&ld, &cn, NULL, &ovr)) { char hp[4400]; pj(hp, sizeof hp, "pieces/display/.engine_held"); FILE *hf = fopen(hp, "w"); if (hf) { fprintf(hf, "engine start held: machine busy (load %.2f on %d cores); retrying\n", ld, cn); fclose(hf); } return 0; } }   /* refuse BEFORE stamping the gap, so the next tick asks again; the projection .engine_held says why */
    { char hp2[4400]; pj(hp2, sizeof hp2, "pieces/display/.engine_held"); unlink(hp2); }   /* admitted: drop a stale hold note */
    char sp[4400]; pj(sp, sizeof sp, "pieces/display/.engine_spawn_ms"); long long last = 0, now = mono_ms(); FILE *f = fopen(sp, "r");
    if (f) { if (fscanf(f, "%lld", &last) != 1) last = 0; fclose(f); }
    if (last > 0 && now >= last && now - last < ENGINE_SPAWN_GAP_MS) return 0;
    f = fopen(sp, "w"); if (f) { fprintf(f, "%lld\n", now); fclose(f); } return 1;
}

/* fork+exec a board-viewer op with an argv vector, wait for it.
 * stdout/stderr -> /dev/null so a chatty op never pollutes the pal VM's
 * own stdout (same as game_dispatch.c's run_op). */
static int run_argv(char *const argv[]) {
#ifdef _WIN32
    /* REAL WIN FIX 2026-12-18: fork/execv/waitpid do not exist on Windows.
     * Same contract via CreateProcessW: run, wait, return the exit code,
     * child stdout/stderr to NUL. The canonical tree names ops *.+x; the
     * Windows build installs both names, but prefer the .exe sibling so
     * the loader never has to guess at a non-.exe extension. */
    {
        char exe[PATH_BUF];
        snprintf(exe, sizeof(exe), "%s", argv[0] ? argv[0] : "");
        size_t en = strlen(exe);
        if (en > 3 && strcmp(exe + en - 3, ".+x") == 0) memcpy(exe + en - 3, ".exe", 5);
        char cl[8192] = "";
        for (int i = 0; argv[i]; i++) {
            const char *tok = (i == 0) ? exe : argv[i];
            if (i) strncat(cl, " ", sizeof(cl) - strlen(cl) - 1);
            size_t o = strlen(cl);
            if (o + 2 < sizeof(cl)) cl[o++] = '"';
            for (const char *q = tok; *q && o + 2 < sizeof(cl); q++) {
                if (*q == '"' || *q == '\\') cl[o++] = '\\';
                cl[o++] = *q;
            }
            if (o + 1 < sizeof(cl)) cl[o++] = '"';
            cl[o] = 0;
        }
        wchar_t wexe[PATH_BUF], wcl[8192];
        MultiByteToWideChar(CP_UTF8, 0, exe, -1, wexe, PATH_BUF);
        MultiByteToWideChar(CP_UTF8, 0, cl, -1, wcl, 8192);
        HANDLE hn = CreateFileA("NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        STARTUPINFOW si; PROCESS_INFORMATION pi;
        ZeroMemory(&si, sizeof(si)); si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = hn != INVALID_HANDLE_VALUE ? hn : NULL;
        si.hStdOutput = hn != INVALID_HANDLE_VALUE ? hn : NULL;
        si.hStdError = hn != INVALID_HANDLE_VALUE ? hn : NULL;
        ZeroMemory(&pi, sizeof(pi));
        BOOL ok = CreateProcessW(wexe, wcl, NULL, NULL, hn != INVALID_HANDLE_VALUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
        if (hn != INVALID_HANDLE_VALUE) CloseHandle(hn);
        if (!ok) return -1;
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD rc = 1; GetExitCodeProcess(pi.hProcess, &rc);
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        return (int)rc;
    }
#else
    pid_t pid = fork();
    if (pid == 0) {
        if (!freopen("/dev/null", "w", stdout)) _exit(1);
        if (!freopen("/dev/null", "w", stderr)) _exit(1);
        execv(argv[0], argv);
        _exit(1);
    } else if (pid > 0) {
        int status;
        waitpid(pid, &status, 0);
        return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    }
    return -1;
#endif
}
static int run_op(const char *path, const char *arg1) {
    char *av[3] = { (char *)path, (char *)arg1, NULL };
    if (!arg1) av[1] = NULL;
    return run_argv(av);
}

static long file_size(const char *path) {
    struct stat st;
    return (stat(path, &st) == 0) ? (long)st.st_size : 0;
}

/* one int key out of pieces/system/bv_state.txt (flat key=value) */
static int read_state_int(const char *key, int def) {
    char path[PATH_BUF];
    pj(path, sizeof(path), "pieces/system/bv_state.txt");
    FILE *f = fopen(path, "r");
    if (!f) return def;
    size_t kl = strlen(key);
    char line[MAX_LINE];
    int v = def;
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, key, kl) == 0 && line[kl] == '=') { v = atoi(line + kl + 1); break; }
    }
    fclose(f);
    return v;
}

static void read_state_str(const char *key, char *out, size_t osz) {
    out[0] = '\0';
    char path[PATH_BUF];
    pj(path, sizeof(path), "pieces/system/bv_state.txt");
    FILE *f = fopen(path, "r");
    if (!f) return;
    size_t kl = strlen(key);
    char line[MAX_LINE];
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, key, kl) == 0 && line[kl] == '=') {
            char *v = line + kl + 1;
            v[strcspn(v, "\r\n")] = '\0';
            snprintf(out, osz, "%s", v);
            break;
        }
    }
    fclose(f);
}

/* pipe-delimited pdl OPT lookup: a line "<any> | <name> | <val>"
 * (spaces around the pipes optional) -> atoi(<val>); else `def`.
 * Used for keybinds.pdl's "OPT | multipress_compensator | 0|1". */
static int read_pdl_opt(const char *pdl_path, const char *name, int def) {
    FILE *f = fopen(pdl_path, "r");
    if (!f) return def;
    char line[MAX_LINE];
    int val = def;
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == '#') continue;
        /* split on '|' into up to 3 trimmed fields */
        char *bar1 = strchr(line, '|'); if (!bar1) continue;
        char *bar2 = strchr(bar1 + 1, '|'); if (!bar2) continue;
        char field[128], vbuf[64];
        char *ns = bar1 + 1, *ne = bar2;
        while (*ns == ' ' || *ns == '\t') ns++;
        while (ne > ns && (ne[-1] == ' ' || ne[-1] == '\t')) ne--;
        size_t fl = (size_t)(ne - ns); if (fl >= sizeof(field)) fl = sizeof(field) - 1;
        memcpy(field, ns, fl); field[fl] = '\0';
        if (strcmp(field, name) != 0) continue;
        char *vs = bar2 + 1;
        while (*vs == ' ' || *vs == '\t') vs++;
        snprintf(vbuf, sizeof(vbuf), "%s", vs);
        val = atoi(vbuf);
        break;
    }
    fclose(f);
    return val;
}

int main(void) {
    resolve_root();
    if (!project_root[0]) return 0;

    /* "multipress compensator" (stale-key drop + arrow-run cap,
     * mc-speed-algos.md §7). Toggle in the focused host's
     * keybinds.pdl: `OPT | multipress_compensator | 0` disables it.
     * Default on. Cheap to re-read every tick. */
    int compensator = 1;
    int pause_on_minimize = 0;
    /* Drop tuning (keybinds.pdl OPT rows, defaults = the old #defines):
     * stale = clamp(factor x last 3D render ms, floor, ceil); a same-arrow
     * run is capped at arrow_cap moves per tick. */
    int stale_factor = 2, stale_floor = RELAY_STALE_FLOOR_MS, stale_ceil = RELAY_STALE_CEIL_MS;
    int arrow_cap = BVD_ARROW_RUN_CAP;
    {
        char froot[PATH_BUF] = "";
        read_state_str("focused_project_root", froot, sizeof(froot));
        if (froot[0] == '/') {
            char kbp[PATH_BUF];
            snprintf(kbp, sizeof(kbp), "%s/pieces/system/keybinds.pdl", froot);
            compensator = read_pdl_opt(kbp, "multipress_compensator", 1);
            pause_on_minimize = read_pdl_opt(kbp, "minimize_pauses_game", 0);
            stale_factor = read_pdl_opt(kbp, "dispatch_stale_factor", stale_factor);
            stale_floor  = read_pdl_opt(kbp, "dispatch_stale_floor_ms", stale_floor);
            stale_ceil   = read_pdl_opt(kbp, "dispatch_stale_ceil_ms", stale_ceil);
            arrow_cap    = read_pdl_opt(kbp, "dispatch_arrow_run_cap", arrow_cap);
            if (stale_factor < 1) stale_factor = 1;
            if (stale_floor < 0) stale_floor = 0;
            if (stale_ceil < stale_floor) stale_ceil = stale_floor;
            if (arrow_cap < 1) arrow_cap = 1;
        }
    }

    /* REAL, NEW 2026-09-29, direct live report ("well its cause i
     * minimized the window, but for long game sessions that needs to
     * be chill") - pchq_board_projector.c's own renderer_says_minimized()
     * writes this plain "1"/"0" file into THIS session every ~300ms
     * (it's the only process with a real path to the owning khtpm
     * window's own minimized state - see its header comment). A
     * standalone board-viewer session with no owning pc-hq window
     * simply never gets this file written - file_size() returns 0,
     * minimized stays 0, this whole feature is a no-op for it. */
    char minimized_path[PATH_BUF];
    pj(minimized_path, sizeof(minimized_path), "pieces/display/window_minimized.txt");
    int minimized = 0;
    { FILE *mf = fopen(minimized_path, "r"); if (mf) { if (fscanf(mf, "%d", &minimized) != 1) minimized = 0; fclose(mf); } }
    if (minimized && pause_on_minimize) return 0; /* real pause: no drain, no dispatch, no render */

    char relay_path[PATH_BUF], screen_path[PATH_BUF], pos_path[PATH_BUF],
         marker_path[PATH_BUF], op_path[PATH_BUF];
    pj(relay_path,  sizeof(relay_path),  "pieces/apps/player_app/interact_relay.txt");
    pj(screen_path, sizeof(screen_path), "pieces/display/bv_screen_changed.txt");
    pj(pos_path,    sizeof(pos_path),    "pieces/display/.bv_dispatch_screen_pos");
    pj(marker_path, sizeof(marker_path), "pieces/display/frame_changed.txt");

    /* adaptive stale window from the last 3D render's real duration */
    char dur_path[PATH_BUF];
    pj(dur_path, sizeof(dur_path), "pieces/display/.bv_dispatch_3d_dur_ms");
    long long last_3d_dur = 0;
    { FILE *df = fopen(dur_path, "r"); if (df) { if (fscanf(df, "%lld", &last_3d_dur) != 1) last_3d_dur = 0; fclose(df); } }
    long long stale_ms = stale_factor * last_3d_dur;
    if (stale_ms < stale_floor) stale_ms = stale_floor;
    if (stale_ms > stale_ceil)  stale_ms = stale_ceil;

    /* --- 1. drain interact_relay.txt (read all, then truncate) --- */
    char buf[RELAY_BUF];
    size_t used = 0;
    buf[0] = '\0';
    FILE *rf = fopen(relay_path, "r");
    if (rf) {
        char line[MAX_LINE];
        while (fgets(line, sizeof(line), rf)) {
            size_t l = strlen(line);
            if (used + l < sizeof(buf) - 1) { memcpy(buf + used, line, l); used += l; }
        }
        buf[used] = '\0';
        fclose(rf);
        FILE *tr = fopen(relay_path, "w");   /* truncate; keys after this are next tick's */
        if (tr) fclose(tr);
    }

    /* --- 2. host-driven screen-change trigger (bv_screen_changed.txt) --- */
    long screen_now = file_size(screen_path);
    long screen_last = 0;
    { FILE *pf = fopen(pos_path, "r"); if (pf) { if (fscanf(pf, "%ld", &screen_last) != 1) screen_last = 0; fclose(pf); } }
    int external_change = (screen_now != screen_last);
    int fast_tick = 0;
    /* Move range finder (bv_move_range.c) lives in the REAL project, whose
     * Move script can't reach this session's marker. Its file appearing,
     * changing or vanishing is therefore a change trigger too. */
    {
        char rrp[PATH_BUF], rr[PATH_BUF] = "", mp[PATH_BUF], lp[PATH_BUF];
        pj(rrp, sizeof(rrp), "pieces/system/real_project_root.txt");
        FILE *rrf = fopen(rrp, "r");
        if (rrf) { if (fgets(rr, sizeof(rr), rrf)) rr[strcspn(rr, "\r\n")] = 0; fclose(rrf); }
        if (rr[0]) {
            snprintf(mp, sizeof(mp), "%s/pieces/display/move_range_matrix.txt", rr);
            long range_now = file_size(mp);
            long range_last = 0;
            pj(lp, sizeof(lp), "pieces/display/.bv_dispatch_range_sz");
            FILE *lf = fopen(lp, "r");
            if (lf) { if (fscanf(lf, "%ld", &range_last) != 1) range_last = 0; fclose(lf); }
            char stp[PATH_BUF];
            pj(stp, sizeof(stp), "pieces/display/.bv_move_step_ms");
            { char ap2[PATH_BUF]; snprintf(ap2, sizeof(ap2), "%s/pieces/display/move_active.txt", rr); fast_tick = (access(ap2, F_OK) == 0) || range_now > 0; }   /* a Move is walking or a range is on show: the pal loop must keep the fast tick */
            if (bvr_step(rr, stp)) external_change = 1;   /* Move animation tick */
            if (range_now != range_last) {
                external_change = 1;
                lf = fopen(lp, "w");
                if (lf) { fprintf(lf, "%ld\n", range_now); fclose(lf); }
            }
        }
    }
    {   /* FOOTPRINT (owner 2026-10-25): publish whether the pal loop may idle. pieces/display/.bv_fast_tick has size > 0 only while a Move or range needs the fast tick; the loop reads it with read_pos (no process) and otherwise execs this op only when keys or the screen marker moved, or every 8th idle tick. */
        char fp[PATH_BUF]; pj(fp, sizeof(fp), "pieces/display/.bv_fast_tick"); long fsz = file_size(fp);
        if (fast_tick && fsz == 0) { FILE *ff = fopen(fp, "w"); if (ff) { fputs("1\n", ff); fclose(ff); } }
        else if (!fast_tick && fsz > 0) { FILE *ff = fopen(fp, "w"); if (ff) fclose(ff); }
    }
    if (external_change) {
        FILE *pf = fopen(pos_path, "w");
        if (pf) { fprintf(pf, "%ld\n", screen_now); fclose(pf); }
    }

    /* --- 3. dispatch ALL drained keys through ONE bv_menu_input.+x
     * (P-6: was fork+exec+wait per key). argv = [path, k1, k2, ..., NULL] --- */
#define BVD_MAX_KEYS 512
    int any_key = 0;
    int dropped_stale = 0;
    pj(op_path, sizeof(op_path), "ops/+x/bv_menu_input.+x");
    char keystr[BVD_MAX_KEYS][16];
    char *av[BVD_MAX_KEYS + 2];
    int nk = 0;
    av[0] = op_path;
    long long drain_now_ms = mono_ms();
    int arrow_run_code = 0, arrow_run_n = 0;   /* collapse a run of the same arrow key */
    for (char *p = buf; *p && nk < BVD_MAX_KEYS; ) {
        int keycode = 0;
        long long ts_ms = 0;
        char *nl = strchr(p, '\n');
        if (nl) *nl = '\0';                 /* isolate THIS line - %lld skips newlines otherwise */
        int got = sscanf(p, "%d %lld", &keycode, &ts_ms);
        if (got >= 1 && keycode != 0) {
            /* got==2 -> timestamped: drop if the user already let go.
             * got==1 -> old bare format: always fresh. */
            /* z / x (xelector level down / up) are single steps, not held movement: with a slow frame (about 1 s on the wide island board) every one of them aged out and the xelector seemed dead */
            int is_level_key = (keycode == 'z' || keycode == 'x');
            if (compensator && got == 2 && !is_level_key && (drain_now_ms - ts_ms) > stale_ms) {
                dropped_stale++;
            } else {
                int is_arrow = (keycode >= 1000 && keycode <= 1003);
                if (compensator && is_arrow) {
                    if (keycode == arrow_run_code) {
                        arrow_run_n++;
                        if (arrow_run_n > arrow_cap) goto next_line; /* cap the run */
                    } else {
                        /* direction change inside one drained batch: the
                         * run so far is the key the user just moved OFF
                         * of. Drop it (pop the already-emitted entries)
                         * so movement flips immediately instead of
                         * coasting through the old key's backlog. */
                        if (arrow_run_code >= 1000 && arrow_run_n > 0) {
                            int pop = arrow_run_n;                 /* how many of the old run we EMITTED */
                            if (pop > arrow_cap) pop = arrow_cap;  /* the rest were cap-dropped already */
                            if (pop > nk) pop = nk;
                            nk -= pop;
                            dropped_stale += pop;  /* -> still renders once, shows in BVD_DEBUG */
                        }
                        arrow_run_code = keycode;
                        arrow_run_n = 1;
                    }
                } else if (!is_arrow) {
                    arrow_run_code = 0;
                    arrow_run_n = 0;
                }
                snprintf(keystr[nk], sizeof(keystr[0]), "%d", keycode);
                av[1 + nk] = keystr[nk];
                nk++;
                any_key = 1;
            }
        }
    next_line:;
        if (!nl) break;
        p = nl + 1;
    }
    if (getenv("BVD_DEBUG"))
        fprintf(stderr, "bvd: kept=%d stale_dropped=%d any_key=%d stale_ms=%lld (last_3d_dur=%lld)\n",
                nk, dropped_stale, any_key, stale_ms, last_3d_dur);
    if (nk > 0) { av[1 + nk] = NULL; run_argv(av); }

    /* --- 4. render --- (pchq-vs-tpmos.md P-6/P-7)
     * bv_render_3d.+x is a ~0.3s 640x480 DDA raymarch - the single most
     * expensive step. Rendering it on every tick that had a key gives
     * ~3 fps while an arrow is held (each tick blocks the whole loop for
     * 0.3s). So:
     *   - bv_compose_frame (cheap text/2D + marker) runs on EVERY change
     *     tick, so xelector position / state stays live and immediate;
     *   - bv_render_3d is COALESCED: it runs only when the input burst
     *     has settled (relay came up empty after the drain) OR at most
     *     once per BV3D_MIN_MS while a burst is ongoing. Holding an arrow
     *     now streams smooth 2D updates + a 3D refresh every ~150ms
     *     instead of a 0.3s-blocked ~3 fps, and you get one crisp final
     *     3D frame the instant you let go. */
#define BV3D_MIN_MS 150
    /* dropped_stale>0 with no fresh key == the user just released mid-
     * render and we dropped the backlog: still render once, so a
     * lingering coarse motion frame gets replaced by a crisp full one
     * (burst_ongoing will be 0 below -> full res). */
    /* REAL, NEW 2026-09-29 - see this function's own header comment on
     * `minimized` above: game logic (steps 1/3 above) already ran
     * unconditionally, exactly as requested ("keep game logic alive")
     * - this is the one place that's actually expensive (raymarch/
     * compose), so it's the one place minimized skips, unconditionally,
     * regardless of any_key/external_change/dropped_stale. Nothing can
     * see this frame anyway; the very next tick after restore picks up
     * cleanly since bv_screen_changed.txt / relay state were never
     * touched by this skip. */
    int engine_due = engine_respawn_due();      /* D155 */
    if ((any_key || external_change || dropped_stale || engine_due) && !minimized) {
        /* PCHQ-2D-TILE-VIEW.md: render_mode==0 -> the flat tile grid
         * (bv_render_2d), NOT the raymarch and NOT bv_compose_frame
         * (that's the legend/status text chrome we're dropping). It's a
         * cheap pixel-fill so it runs every change tick, no coalescing. */
        /* render_mode==2: real side-scroll/Mario slice, same flat
         * bv_render_2d pipeline as mode 0 - see that file's own
         * load_side_board() header comment for the real reasoning. */
        int rm = read_state_int("render_mode", 1);
        /* Shift+P (bv_state view_quad, bv_menu_input.c): the 2x2 view shows the flat pane AND the 3D pane, so a quad tick renders both.
         * The projector composes them (quad_compose in pchq_board_projector.c). The 3D daemon renders async, so its frame arrives later and the projector picks it up on its own pass. */
        int vq = read_state_int("view_quad", 0) == 1;
        int flat_mode = (rm == 0 || rm == 2);
        if (flat_mode || vq) {
            pj(op_path, sizeof(op_path), "ops/+x/bv_render_2d.+x");
            run_op(op_path, NULL);
            FILE *mk = fopen(marker_path, "a");
            if (mk) { fputc('F', mk); fputc('\n', mk); fclose(mk); }
        }
        if (!flat_mode || vq) {
        /* did more keys already queue while we were dispatching? */
        long still = file_size(relay_path);
        int burst_ongoing = (still > 0);

        char t_path[PATH_BUF];
        pj(t_path, sizeof(t_path), "pieces/display/.bv_dispatch_3d_ms");
        long long now_ms = mono_ms();
        long long last_ms = 0;
        { FILE *tf = fopen(t_path, "r"); if (tf) { if (fscanf(tf, "%lld", &last_ms) != 1) last_ms = 0; fclose(tf); } }

        int do_3d = external_change
                 || !burst_ongoing                       /* burst settled */
                 || (now_ms - last_ms) >= BV3D_MIN_MS;    /* or rate-limit tick */

        if (do_3d) {
            /* adaptive resolution (mc-speed-algos.md §7): a mid-burst
             * rate-limited refresh (camera still moving) renders
             * coarse; the settled / host-driven frame renders full. */
            int motion_frame = burst_ongoing && !external_change;
            char lod_path[PATH_BUF];
            pj(lod_path, sizeof(lod_path), "pieces/display/.bv_render_lod");
            FILE *lf = fopen(lod_path, "w");
            if (lf) { fprintf(lf, "%d\n", motion_frame ? 1 : 0); fclose(lf); }

            /* Path A v2 (BV-GPU-RENDER-DESIGN.md): if the resident GPU
             * daemon is up, ask IT for the frame (append to
             * .gpu_render_req) instead of exec'ing a fresh renderer -
             * ~40ms vs ~230ms. .gpu_enabled is the flag bv_render_3d
             * drops when arrow_config.txt use_gpu_render=1. If enabled
             * but the daemon isn't running, spawn it detached and do a
             * one-shot this frame. */
            char gflag[PATH_BUF], gpid[PATH_BUF], greq[PATH_BUF];
            pj(gflag, sizeof(gflag), "pieces/display/.gpu_enabled");
            pj(gpid,  sizeof(gpid),  "pieces/display/.gpu_render.pid");
            pj(greq,  sizeof(greq),  "pieces/display/.gpu_render_req");
            int gpu_enabled = (file_size(gflag) >= 0);
            int daemon_pid = 0;
            { FILE *pf = fopen(gpid, "r"); if (pf) { if (fscanf(pf, "%d", &daemon_pid) != 1) daemon_pid = 0; fclose(pf); } }
            int daemon_live = (daemon_pid > 0 && kill(daemon_pid, 0) == 0);

            long long r0 = mono_ms();
            if (gpu_enabled && daemon_live) {
                FILE *rf = fopen(greq, "a");    /* one byte = "render a frame" */
                if (rf) { fputc('x', rf); fclose(rf); }
                /* daemon renders async + appends frame_changed itself;
                 * the bv_compose_frame + marker below still fire so the
                 * window repaints even if the daemon is a beat behind. */
            } else {
#ifndef _WIN32
                /* REAL WIN FIX 2026-12-18: the double-fork daemon spawn below is POSIX-only (setsid/SIGHUP/setpriority). On Windows this falls through to the one-shot run_op() right after, which is the same fallback the CPU path uses. */
                if (gpu_enabled && !daemon_live && engine_spawn_allowed()) {
                    pid_t dp = fork();
                    if (dp == 0) {
                        /* double-fork + detach so the daemon outlives this
                         * per-tick bv_dispatch process cleanly */
                        setsid();
                        signal(SIGHUP, SIG_IGN);
                        pid_t dp2 = fork();
                        if (dp2 > 0) _exit(0);
                        int devnull = open("/dev/null", O_RDWR);
                        if (devnull >= 0) { dup2(devnull, 0); dup2(devnull, 1); dup2(devnull, 2);
                                            if (devnull > 2) close(devnull); }
                        /* AGENTS.md: every process the house starts is registered in a file, and heavy work is niced (2026-11-03: this engine was unregistered and ran at normal priority,
                         * and it was part of the load that made the CPU guard end 31 house processes). The house root is the part of the session path before /&.widgits/board-viewer/pieces/sessions/;
                         * the row is lifetime `house` (a house quit ends it; loop_guard ends it when its window is gone). A missing op or an unrecognised path is not an error. */
                        setpriority(PRIO_PROCESS, 0, 10);
                        {
                            char cwd[4096]; const char *mark = "/&.widgits/board-viewer/pieces/sessions/";
                            if (getcwd(cwd, sizeof cwd)) { char *at = strstr(cwd, mark);
                                if (at) { *at = 0; char op[4200], me[32]; snprintf(op, sizeof op, "%s/&.widgits/_shared-lib/ops/+x/proc_reg_op.+x", cwd); snprintf(me, sizeof me, "%ld", (long)getpid());
                                    if (access(op, X_OK) == 0) { pid_t rp = fork();
                                        if (rp == 0) { execl(op, op, cwd, "register", me, "house", "0", "engine", "board-viewer", "bv-render-3d-daemon", "bv_render_3d.+x --daemon", (char *)NULL); _exit(127); }
                                        if (rp > 0) { int rst; waitpid(rp, &rst, 0); } } } }
                        }
                        char *av[] = { (char *)"ops/+x/bv_render_3d.+x", (char *)"--daemon", NULL };
                        execv(av[0], av);
                        _exit(127);
                    } else if (dp > 0) {
                        waitpid(dp, NULL, 0);   /* reap the immediate child (it _exit(0)s after its own fork) */
                    }
                }
#endif
                pj(op_path, sizeof(op_path), "ops/+x/bv_render_3d.+x");
                run_op(op_path, NULL);
            }
            long long r1 = mono_ms();
            FILE *tf = fopen(t_path, "w");
            if (tf) { fprintf(tf, "%lld\n", now_ms); fclose(tf); }
            FILE *df2 = fopen(dur_path, "w");   /* feeds next tick's adaptive stale window */
            if (df2) { fprintf(df2, "%lld\n", r1 - r0); fclose(df2); }
        }
        pj(op_path, sizeof(op_path), "ops/+x/bv_compose_frame.+x");
        run_op(op_path, NULL);
        FILE *mk = fopen(marker_path, "a");   /* == prisc `hit_frame` */
        if (mk) { fputc('F', mk); fputc('\n', mk); fclose(mk); }
        }
    }

    /* Record bv_screen_changed.txt's size AFTER our own bv_menu_input
     * calls (each does bump_screen_changed()) so those self-caused bumps
     * don't read back as an "external" host change on the next tick -
     * only a bump from the host game itself counts. */
    {
        long after = file_size(screen_path);
        FILE *pf = fopen(pos_path, "w");
        if (pf) { fprintf(pf, "%ld\n", after); fclose(pf); }
    }

    return 0;
}
