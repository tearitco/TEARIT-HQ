#!/bin/sh

# macOS leg (2026-08-23): macOS has no setsid(2) wrapper binary - expand
# to nothing there, keep real setsid on Linux. Unquoted $SETSID so the
# empty case vanishes from the command line entirely.
SETSID="setsid"
[ "$(uname)" = "Darwin" ] && SETSID=""
# run_khtpm_strip.sh — manual runner for the khtpm strip parser/manager
# pair, same spirit as $.crypts/button.sh but scoped to this one taskbar
# system.
#
# REAL FIX 2026-09-01 - the parser half (PARSER below) is no longer its
# own binary. khtpm_strip_parser.c/khtpm_strip_layout.c/.h/
# khtpm_strip_codes.h were folded verbatim into khtpm_core_render.c as
# a new mode (strip_main(), dispatched on argc==2 - this mode's own
# real invocation shape is exactly <house_root>, no .chtpm path, unlike
# every other mode that binary serves). Real house-standard
# consolidation this session: no cross-.c linking/#include to share
# behavior across binaries - genuinely the same file, or fork/exec+
# file-IPC (the manager, khtpm_taskbar_manager_main.+x, stays exactly
# that - a real, separate, unrelated process). khtpm_pids() below can
# no longer just pgrep the old binary NAME (khtpm_core_render.+x now
# also serves every HQ app window) - it scans /proc directly for a
# real strip-mode invocation: argv[0] matching khtpm_core_render AND
# exactly one argument after it (this mode's own real, exactly-2-argc
# shape - every other mode always has a 2nd argv, a .chtpm path).
#
# Encapsulates the exact safe kill/build/launch/verify cycle used by hand
# all through the 2026-08-11 build-out session: never trust a bare exit
# code for a backgrounded X11 GUI launch, always confirm real PIDs via
# pgrep.
#
# 2026-08-11: legacy tp_taskbar.c retired (archived to
# _.monads/_.livedesk-taskbar/ops/LEGACY-ARCHIVE-20260811.zip, originals
# deleted). Binaries dropped their "_test" suffix now that khtpm is the
# real, only taskbar. The `legacy`/`restore` action this script used to
# have (relaunch tp_taskbar.c as a fallback) is gone — there is no legacy
# binary left to relaunch.

set -u
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
# Shared path vars: KHTPM_HOUSE, KHTPM_LOG, KHTPM_PID (single source of truth
# for the log/pid paths - see khtpm_vars.sh's own header comment).
. "$SCRIPT_DIR/khtpm_vars.sh"
HOUSE="$KHTPM_HOUSE"
PARSER="$SCRIPT_DIR/+x/khtpm_core_render.+x"
ACTION="${1:-help}"

# REAL FIX 2026-09-21, direct follow-up to the BUILD FAILED splash
# (livedesk_splash.c): "yes, log it" - a restart triggered from the
# taskbar UI runs in the background with no visible terminal, so the
# splash's "check the terminal/log" advice pointed nowhere real. This
# runs a build under `tee` so live terminal output for an interactive
# `run_khtpm_strip.sh new` is unchanged, AND writes the same real gcc/
# script output to a durable file next to the build's own +x/ output.
# POSIX-safe (dash has no `set -o pipefail`, so a pipeline's own $?
# would reflect `tee`, not the build) - the real exit code is captured
# via a temp file instead.
BUILD_LOG="$SCRIPT_DIR/+x/build_error.log"
run_build_logged() {
    mkdir -p "$SCRIPT_DIR/+x"
    _rcfile="$(mktemp 2>/dev/null || echo "/tmp/khtpm_build_rc.$$")"
    { "$@"; echo $? > "$_rcfile"; } 2>&1 | tee "$BUILD_LOG"
    _rc="$(cat "$_rcfile" 2>/dev/null || echo 1)"
    rm -f "$_rcfile"
    return "$_rc"
}

# One pgrep over the whole process table. The old version walked /proc in shell and forked tr+sed+printf+grep per process:
# 1.9 s PER CALL on a 349-process box (measured 2026-10-06, HQ-IQ-BOOK 04-bugs/TASKBAR-STARTUP-LATENCY-RESEARCH-2026-10-06.md),
# and a start called it 3+ times before launching anything - that was the startup wait, not the bar itself.
# Same match as before: argv[0] ends in khtpm_core_render.+x and the args name a strip template.
strip_parser_pids() {
    pgrep -f '^([^ ]*/)?khtpm_core_render\.\+x .*(khtpm_strip_header\.xhtpm|khtpm_strip_bottom\.xhtpm|strip_header\.chtpm|strip_bottom\.chtpm)' 2>/dev/null
}

khtpm_pids() { { strip_parser_pids; pgrep -f "khtpm_taskbar_manager_main\.\+x" 2>/dev/null; } 2>/dev/null; }

# Cursword is skipped by every normal entity loop (always open), so a restart left it in the mode it was started in: after a change of always-on-top it alone kept the old one (owner 2026-12-28), and `stop` looked for the renderer's name while
# entities have run as khtpm_entity since 2026-09-20, so a quit left it open. By program name (comm) and this house's path, never by a command-line pattern. On a restart the manager starts it again at once (livedesk_ensure_cursword).
stop_cursword() {
    cw_pids=""
    for d in /proc/[0-9]*; do
        case "$(cat "$d/comm" 2>/dev/null)" in khtpm_entity*|khtpm_core_rend*) ;; *) continue ;; esac
        tr '\0' '\n' < "$d/cmdline" 2>/dev/null | grep -F "$HOUSE/" | grep -qF "/pals/cursword" && cw_pids="$cw_pids ${d#/proc/}"
    done
    [ -n "$cw_pids" ] || return 0
    kill -TERM $cw_pids 2>/dev/null
    for _i in 1 2 3 4 5 6 7 8 9 10; do _l=""; for p in $cw_pids; do kill -0 "$p" 2>/dev/null && _l="$_l $p"; done; [ -n "$_l" ] || break; sleep 0.2; done
    [ -z "$_l" ] || kill -KILL $_l 2>/dev/null
    echo "cursword stopped (was PID(s):$cw_pids)"
}
kill_khtpm() {
    pids="$(khtpm_pids)"
    if [ -n "$pids" ]; then
        echo "$pids" | xargs -r kill -TERM
        # REAL FIX 2026-08-30, direct live incident: a fixed 1s sleep was
        # not always enough for the manager to actually exit before this
        # script relaunched a new one - the new instance's own real
        # kill(pid,0) liveness-check singleton guard (khtpm_taskbar_
        # manager_main.c) then correctly saw the OLD pid still alive and
        # refused to start at all, leaving NO manager running (confirmed
        # live via khtpm_strip_parser.log's own "refusing to start" line)
        # - the parser came up, the manager silently didn't, and every
        # desktop entity that was alive stayed alive but the taskbar's
        # own live registry/menu logic (which the manager owns) went
        # dark, looking like "entities in toolbar but not on screen."
        # Poll for real death instead of guessing a fixed delay, same
        # TERM-then-KILL escalation convention documented elsewhere in
        # this house (TASKBAR-MENU-ARCHITECTURE.md's own button.sh
        # recipe).
        i=0
        while [ "$i" -lt 30 ]; do
            still="$(khtpm_pids)"
            [ -z "$still" ] && break
            sleep 0.1
            i=$((i + 1))
        done
        still="$(khtpm_pids)"
        if [ -n "$still" ]; then
            echo "$still" | xargs -r kill -KILL
            sleep 0.3
        fi
        echo "khtpm stopped (was PID(s): $(echo $pids | tr '\n' ' '))"
    else
        echo "khtpm was not running"
    fi
}

case "$ACTION" in
    boot|new|test|run)
        # Single-restart lock (2026-09-09, direct report: "i clicked
        # restart 3 times ... it took a very long time ... shouldn't
        # allow restarts while others are in progress"). Each restart
        # runs build_khtpm_strip.sh (hash-gated per binary as of
        # 2026-09-28 - fast when nothing changed, a real gcc of
        # whichever binaries actually need it otherwise) then
        # kill+relaunch; N concurrent ones race on the same +x/ output
        # and the same PIDs. mkdir is an atomic test-and-set on every
        # POSIX fs; a dead holder (crashed mid-build) is reclaimed by
        # its recorded pid. `boot` (autostart) is exempt - it never
        # calls build_khtpm_strip.sh at all when both key binaries
        # already exist, and only runs once at login.
        if [ "$ACTION" != "boot" ]; then
            _RS_LOCK="$HOUSE/#.desktop/.khtpm_restart.lock"
            if ! mkdir "$_RS_LOCK" 2>/dev/null; then
                _rs_holder="$(cat "$_RS_LOCK/pid" 2>/dev/null || echo '')"
                if [ -n "$_rs_holder" ] && kill -0 "$_rs_holder" 2>/dev/null; then
                    echo "khtpm restart already in progress (pid $_rs_holder) — ignoring this click"
                    exit 0
                fi
                rm -rf "$_RS_LOCK"
                mkdir "$_RS_LOCK" 2>/dev/null || { echo "khtpm restart already in progress — ignoring"; exit 0; }
            fi
            echo $$ > "$_RS_LOCK/pid"
            trap 'rm -rf "$_RS_LOCK"' EXIT INT TERM
        fi
        # `boot` = launch-only, NO rebuild - for $.crypts/autostart.pdl so
        # the desktop start button is snappy. `new`/`run`/`test` are an
        # explicit "build fresh" verb - they always RUN build_khtpm_strip.sh
        # (unlike `boot`, which skips calling it at all when both key
        # binaries already exist), but no longer FORCE past a gate.
        #
        # REAL FIX 2026-09-28 (direct instruction: "extend gate and not
        # ignore it"): KHTPM_FORCE_BUILD used to bypass
        # build_khtpm_strip.sh's old coarse, all-or-nothing mtime gate,
        # because mtime alone couldn't distinguish "a real source edit"
        # from "nothing actually changed" - so a dev typing `new` had no
        # way to get a real rebuild without forcing EVERYTHING to
        # recompile. That gate is gone; every binary build_khtpm_strip.sh
        # builds is now individually hash-gated (content hash, not
        # mtime - EVENT-MODULARITY-AND-BUILD-SPEED.md §2), so there is
        # nothing left to force past: a real edit rebuilds exactly what
        # depends on it, every time, with no flag needed, and a no-op
        # `new` is now just as fast as `boot`. LIVEDESK_START_SPLASH=1:
        # same "Building livedesk…" window the desktop start button
        # shows, so a restart click is never a silent freeze on the rare
        # case something genuinely does need rebuilding.
        if [ "$ACTION" != "boot" ]; then
            LIVEDESK_START_SPLASH=1 run_build_logged sh "$SCRIPT_DIR/build_khtpm_strip.sh" || { echo "BUILD FAILED — not launching (full output: $BUILD_LOG)"; exit 1; }
        elif [ ! -s "$SCRIPT_DIR/+x/khtpm_core_render.+x" ] || [ ! -s "$SCRIPT_DIR/+x/khtpm_taskbar_manager_main.+x" ]; then
            # first-ever boot with no binaries: fall back to a build.
            # REAL FIX 2026-09-23, direct live report ("hq no longer
            # starting from desktop shortcut"): -x alone is true for a
            # 0-byte file that still carries the executable bit (exactly
            # what a build killed mid-link/mid-write leaves behind, e.g.
            # an interrupted `new` racing a CPU crash) - boot then tried
            # to exec an empty "binary", failed instantly and silently in
            # the background, and autostart reported success regardless
            # (it only checks its OWN launch step, not whether khtpm
            # actually came up). -s (non-empty) catches that dead-file
            # case too, not just "missing outright" - a real, deliberate
            # edge case fix, not just the common path. Independent of
            # (and kept despite) not carrying over this same commit's
            # KHTPM_FORCE_BUILD - that part is superseded by 2026-09-28's
            # per-binary hash gating, this -s fix is not.
            run_build_logged sh "$SCRIPT_DIR/build_khtpm_strip.sh" || { echo "BUILD FAILED — not launching (full output: $BUILD_LOG)"; exit 1; }
        fi
        kill_khtpm
        [ "$ACTION" = boot ] || stop_cursword
        rm -f "$KHTPM_LOG"
        # cd into HOUSE first — the parser's own children (the manager)
        # inherit this cwd, and relative menu commands (livedesk_taskbar.pdl)
        # depend on it being house root, not wherever this script was invoked from.
        # the app icon follows the current theme colors after any (re)start (also the HQ "$.restart" = `new`)
        [ -f "$HOUSE/\$.crypts/livedesk-icon-refresh.sh" ] && sh "$HOUSE/\$.crypts/livedesk-icon-refresh.sh" </dev/null >/dev/null 2>&1 &
        # startup timeline (kh_boot_mark.h): reset at the start of a boot; the manager and the bottom dock append their own marks
        rm -f "$HOUSE/#.desktop/dock_stack/draw_stamp.txt" 2>/dev/null
        { : > "$HOUSE/#.desktop/boot_timeline.txt"; echo "$(date +%s%3N) script boot started" >> "$HOUSE/#.desktop/boot_timeline.txt"; } 2>/dev/null
        # (The "Loading livedesk..." strip is started by build_khtpm_strip.sh / livedesk-launch.sh and exists only for a COMPILE - owner 2026-10-06:
        #  entities load fast now - so nothing is started here.)
        MANAGER="$SCRIPT_DIR/+x/khtpm_taskbar_manager_main.+x"
        HEADER_CHTPM="$(cd "$SCRIPT_DIR/.." && pwd)/khtpm_strip_header.xhtpm"
        # Started through the spawn funnel (AGENTS.md: every process the house starts is registered in a file, before it does any work): lifetime `house`, log kept.
        FUNNEL="$HOUSE/&.widgits/_shared-lib/kh_spawn.sh"
        tb_spawn() { # <name> <cmd...>
            _n="$1"; shift
            [ -f "$FUNNEL" ] || { echo "run_khtpm_strip: missing the spawn funnel $FUNNEL" >&2; return 1; }
            (cd "$HOUSE" && KH_ROLE=manager KH_APP=taskbar KH_LIFETIME=house sh "$FUNNEL" "$HOUSE" 0 "$_n" -- sh -c 'log="$1"; shift; exec "$@" >> "$log" 2>&1 < /dev/null' tb_launch "$KHTPM_LOG" env DISPLAY="${DISPLAY:-:0}" "$@" >/dev/null)
        }
        tb_spawn taskbar-manager "$MANAGER" "$HOUSE"
        i=0
        while [ "$i" -lt 50 ]; do
            [ -s "$HOUSE/#.desktop/strip_ui.txt" ] && break
            sleep 0.1
            i=$((i + 1))
        done
        tb_spawn taskbar-strip "$PARSER" "$HOUSE" "$HEADER_CHTPM"
        sleep 2
        # restart the HQ windows listed in $.crypts/close_on_restart.pdl too (the hotbar): `new` only restarts the strip, so the OLD hotbar stayed on screen and nothing relaunched it
        # (owner report 2026-10-06). Only rows that were running are brought back. Proof: the pal harness harness/close_listed.pal (run from &.widgits/_shared-lib/harness, README there)
        [ -f "$HOUSE/\$.crypts/close_listed.sh" ] && sh "$HOUSE/\$.crypts/close_listed.sh" "$HOUSE" --relaunch </dev/null >/dev/null 2>&1
        pids="$(khtpm_pids)"
        if [ -n "$pids" ]; then
            echo "OK — khtpm running, PID(s): $(echo $pids | tr '\n' ' ')"
            echo "log: $KHTPM_LOG"
        else
            echo "FAILED to launch — check the log:"
            cat "$HOUSE/#.desktop/khtpm_strip_parser.log" 2>/dev/null
            exit 1
        fi
        ;;
    stop)
        kill_khtpm
        # REAL FIX 2026-09-15, direct live report ("i tried to quit tb
        # but cursword is still open. it needs to be added to kill
        # list"). cursword is deliberately exempt from every normal
        # entity kill loop (it's the "always-on assistant, 1st entity")
        # - the ONE place that's supposed to override that for a real
        # quit is ktb_reap_launched() (khtpm_taskbar_manager.c), but
        # that only runs from the taskbar's OWN internal X.quit/[X]/
        # KSC_CLOSE_QUIT dispatch, never from this script's own plain
        # external kill -TERM (same real distinction that function's
        # own header comment already draws: "A plain SIGTERM... does
        # NOT reap: the user may just be restarting the bar" - true for
        # `new`, but `stop` here IS a genuine explicit quit, not a
        # restart, so it should behave the same way). Same real
        # cmdline-match + TERM-then-KILL shape ktb_reap_launched() uses
        # in C, scoped to THIS house_root so a different house's
        # cursword is never touched.
        stop_cursword
        ;;
    status)
        pids="$(khtpm_pids)"
        if [ -n "$pids" ]; then
            echo "khtpm: RUNNING (PID(s): $(echo $pids | tr '\n' ' '))"
        else
            echo "khtpm: stopped"
        fi
        ;;
    build)
        # KHTPM_FORCE_BUILD no longer means anything (2026-09-28,
        # "extend gate and not ignore it" - build_khtpm_strip.sh's old
        # coarse gate it used to bypass is gone, replaced by per-binary
        # hash gating with nothing left to force past). Kept as a plain
        # call for the same "just run the build directly" use case.
        sh "$SCRIPT_DIR/build_khtpm_strip.sh"
        ;;
    help|h|-h|--help|*)
        cat <<EOF
run_khtpm_strip.sh — manual runner for the khtpm strip parser/manager

  sh run_khtpm_strip.sh new       # build fresh, kill any running khtpm, launch
  sh run_khtpm_strip.sh stop      # kill khtpm
  sh run_khtpm_strip.sh status    # show whether khtpm is running
  sh run_khtpm_strip.sh build     # build_khtpm_strip.sh only, no process changes

Always ends with a real pgrep-confirmed PID, never a bare exit code.
EOF
        ;;
esac
