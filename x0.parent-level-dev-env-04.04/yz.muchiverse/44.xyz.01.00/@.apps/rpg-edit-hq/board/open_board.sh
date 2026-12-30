#!/bin/sh
# open_board.sh - open the rpg-edit-hq BOARD window (rpg-edit-hq as a module of the pc-hq board engine; the standalone window stays: sh ../button.sh run).
# 1) export the rooms as the book maps/rpg-edit-hq (map.png, events.txt, bar.txt, ascii_legend.txt, 3D set)  2) launch the pc-hq board with THIS folder's template
# (open_pchq_board.sh takes PCHQ_BOARD_TPL; the template must be named pchq-board.xhtpm)  3) tell the board to open the rpg-edit-hq book.
HERE="$(cd "$(dirname "$0")" && pwd)"; APP="$(dirname "$HERE")"; HOUSE="$(cd "$APP/../.." && pwd)"
# 2026-12-24 (owner): no NEW window while the machine is busy (hq-cpu-safety section 13); CPU_ADMIT_OVERRIDE="<reason>" only for testing limits
ADMIT="$HOUSE/&.widgits/_shared-lib/ops/+x/cpu_admit_op.+x"; if [ -x "$ADMIT" ] && ! MSG=$("$ADMIT" "$HOUSE" check open_board); then echo "board window NOT opened: $MSG"; exit 75; fi
# rpg-edit-hq runs on its OWN pc-hq instance (PCHQ-SESSIONS-DESIGN.md): data folder <app>/rpg-edit-hq-pchq (world, hero, xelector, maps, engine sessions), programs shared from @.apps/piececraft-hq. The launcher
# creates the folder when it is missing and only ever replaces THIS instance's board window, never another game's.
# Ask first (cpu_gate, hq-cpu-safety.md section 10): a relaunch starts a daemon, an engine and a window; do not start it on a machine that is already hot (waits up to 90 s for it to calm).
GATE="$HOUSE/&.widgits/_shared-lib/ops/+x/cpu_gate.+x"
[ -x "$GATE" ] && { "$GATE" "$HOUSE" check --wait 90 >/dev/null || { echo "open_board: the machine is too busy right now (cpu_gate); not relaunching" >&2; exit 1; }; }
# One editor window per session (2026-12-16). The first open uses rpg-edit-hq-pchq, which the rest of the house addresses by that path. A later open, while that window's pid is still alive, gets its own instance directory instances/<unix-time>-<pid> and does not kill the one already open. Closing one window ends only that session's engine.
export PCHQ_PKG="$APP/rpg-edit-hq-pchq"
# A window can be open WITHOUT board_window.pid naming it (2026-12-24, owner: "i opened a new rpg-edit window from toys and it closed the old one"): a window restored after a crash or started at boot has no PCHQ_PKG in its environment and no pid file, so the
# pid check above said "none open", PCHQ_KEEP_OPEN stayed unset and open_pchq_board.sh killed it (same_instance() counts a window with NO PCHQ_PKG as the default instance). So ALSO look at the processes: any pchq board window whose PCHQ_PKG is empty, the default, or an instances/ folder of this app is open.
_rpg_window_open() { for _p in $(pgrep -f 'khtpm_core_render\.\+x .*pchq-board\.xhtpm' 2>/dev/null); do _e="$(tr '\0' '\n' < "/proc/$_p/environ" 2>/dev/null | sed -n 's/^PCHQ_PKG=//p' | head -1)"
    case "$_e" in ""|"$APP/rpg-edit-hq-pchq"|"$APP/instances/"*) return 0 ;; esac; done; return 1; }
_LIVE_WPID="$(cat "$PCHQ_PKG/pieces/system/board_window.pid" 2>/dev/null)"
if { [ -n "$_LIVE_WPID" ] && [ -d "/proc/$_LIVE_WPID" ]; } || _rpg_window_open; then
    _SID="$(date +%s)-$$"
    export PCHQ_PKG="$APP/instances/$_SID"
    export PCHQ_KEEP_OPEN=1
    mkdir -p "$PCHQ_PKG"
    printf '%s\n' "$_SID" > "$PCHQ_PKG/session.id"
fi
export PCHQ_NO_HERO=1   # this editor drives its own characters (rig: tokens): no hero_01 placeholder in its instance (owner 2026-11-26; pchq_instance_init.sh)
# D235: list the game letter keys in the editor's (git-ignored) keybinds.pdl so the engine forwards them: one GAMEKEY row per missing code, from gamekeys.pdl (idempotent)
KB="$PCHQ_PKG/pieces/system/keybinds.pdl"; if [ -f "$KB" ] && [ -f "$APP/gamekeys.pdl" ]; then while IFS= read -r gk; do case "$gk" in GAMEKEY*) code=$(printf '%s' "$gk" | cut -d'|' -f3 | sed 's/#.*//' | tr -d ' \t'); grep -q "^GAMEKEY.*|[ ]*$code[ ]*\(#.*\)\?$" "$KB" || printf '%s\n' "$gk" >> "$KB" ;; esac; done < "$APP/gamekeys.pdl"; fi
sh "$HOUSE/@.apps/piececraft-hq/ops/pchq_instance_init.sh" "$PCHQ_PKG" >/dev/null 2>&1
mkdir -p "$HERE/state"; [ -f "$HERE/state/sides.txt" ] || printf "side_left=\nside_right=1\n" > "$HERE/state/sides.txt"
# AIM (D147, owner 2026-11-27: dig what the crosshair points at): first person in this editor casts the screen-centre ray and writes pieces/system/aim.txt. Seeded only when the line is MISSING, so an edit you make stays (aim=0 turns it off); aim_reach matches the game's RULE reach (rmmc vox/rules.pdl)
AIMCFG="$PCHQ_PKG/pieces/system/arrow_config.txt"; [ -f "$AIMCFG" ] && { grep -q '^aim=' "$AIMCFG" || printf '# AIM (D147): crosshair + aim.txt in first person (aim=0 = off)\naim=1\naim_reach=4\n' >> "$AIMCFG"; }
"$APP/ops/+x/rpg_edit_hq.+x" export3d >/dev/null 2>&1
# the ONE rpg-edit-hq daemon (walks the pets, chat, clock, writes ../state/ui.txt): not a <module> of this window, a module runs with THIS folder as its app dir and would start a second house in board/state
# Registered through the spawn funnel (AGENTS.md: every process the house starts is recorded in #.desktop/proc_registry.pdl); it starts as lifetime keep and is handed to the window below.
FUNNEL="$HOUSE/&.widgits/_shared-lib/kh_spawn.sh"; REG="$HOUSE/&.widgits/_shared-lib/ops/+x/proc_reg_op.+x"
ps -eo stat,comm | awk '$2=="rpg_edit_hq.+x" && $1 !~ /Z/{f=1} END{exit !f}' || {
    KH_ROLE=daemon KH_APP=rpg-edit-hq sh "$FUNNEL" "$HOUSE" 0 rpg-edit-hq-daemon -- "$APP/ops/+x/rpg_edit_hq.+x" "$HOUSE" "$APP" >/dev/null 2>&1; }
# EXTRA WINDOW (2026-12-20, owner: "the engine needs a fix"): every window of this app used ONE board state folder ($HERE/state), and the projector writes bv_session and canvas_raw into
# $HERE/state/ui.txt, so a second window mirrored the FIRST window's picture and book (root cause found in handoff MAKEHUMAN-C-PORT-HANDOFF section 8b). The renderer resolves a relative
# vars= token against the template's own folder and an absolute one as it is, and the projector writes <template folder>/state/ui.txt, so an extra window gets its OWN board folder
# $PCHQ_PKG/board: a copy of the template whose vars= keep state/ui.txt and state/pchq/ui.txt RELATIVE (per window: bv_session, canvas_raw, labels) and point every other token at the
# shared files (the daemon's ../state/*, sides, pal, prefs, ctx, gm_defaults) by absolute path, exactly as the first window reads them. The first window (BD = $HERE) is unchanged.
BD="$HERE"
if [ -n "${PCHQ_KEEP_OPEN:-}" ]; then
    BD="$PCHQ_PKG/board"; mkdir -p "$BD/state"; [ -f "$BD/state/sides.txt" ] || printf "side_left=\nside_right=1\n" > "$BD/state/sides.txt"   # 2026-12-21: the sidebar switches (sides.txt, pal.txt) are PER WINDOW: seeded neutral (pets bar left, chat right) and then set by the book layout of the page it shows, read and written in this window own folder (vars= keeps them relative, pal_side bdir())
    for _f in pchq-board.css page_hooks.pdl side_style.pdl layout_runtime_keys.txt; do [ -f "$HERE/$_f" ] && cp "$HERE/$_f" "$BD/$_f"; done
    sed "5s#\.\./state/#$APP/state/#g; 5s# state/prefs_ui.txt# $HERE/state/prefs_ui.txt#; 5s# gm_defaults.txt# $HERE/gm_defaults.txt#; s#@.apps/rpg-edit-hq/board/state/ctx_menu.chtpm#$BD/state/ctx_menu.chtpm#; s#'\${HOUSE}/@.apps/rpg-edit-hq/board/state'#'$BD/state'#g" "$HERE/pchq-board.xhtpm" > "$BD/pchq-board.xhtpm"   # 2026-12-28: the in-canvas context menu is PER WINDOW (ctx.txt stays the window's own relative path, and the ctx overlay and its close buttons point at THIS window's state): before, a window read the base editor's ctx.txt while pc_entity_ctx.sh and the games write the window's own, so a menu never showed in an extra window
fi
# FEED PER WINDOW (2026-12-21): this window reads ITS OWN copy of the game feed (board/state/game_ui.txt, stamps_ui.txt); the projector refreshes it from the feed of the book the window shows (state/feeds/<book>/), else from the shared file. Config rows only, no game name.
mkdir -p "$BD/state"; printf 'FEEDS | %s\nSHARED | %s\nWORLD | %s\nPICK | chat_ui.txt | %s/state/ui_chat_%%v.txt | %s/state/flag_chatmode.txt | %s/state/flag_chatmode.txt | edit\n' "$APP/state/feeds" "$APP/state" "$PCHQ_PKG/pieces/world_01/state.txt" "$APP" "$BD" "$APP" > "$BD/state/feed_sync.pdl"
PCHQ_BOARD_TPL="$BD/pchq-board.xhtpm" sh "$HOUSE/@.apps/piececraft-hq/open_pchq_board.sh" "$HOUSE" || exit 1
# The world stops with its window (owner decision 2026-11-02): hand the daemon to the board window, so closing the window ends the daemon (and the game clock it owns) within ~35 s.
# Opt-in to a world that keeps running with the window closed: SECTION | keep_running | 1 in this app's toy.pdl (the row then stays lifetime keep, still listed in the registry).
KEEP="$(awk -F'|' '$2 ~ /keep_running/ {gsub(/[ \t]/, "", $3); print $3}' "$APP/toy.pdl" 2>/dev/null)"
WPID="$(cat "$PCHQ_PKG/pieces/system/board_window.pid" 2>/dev/null)"
DPID="$([ -x "$REG" ] && "$REG" "$HOUSE" list 2>/dev/null | awk -F' [|] ' '$10 == "rpg-edit-hq-daemon" {print $2}' | tail -1)"
# Relaunch race (found 2026-11-03): when this runs over an OPEN editor, the daemon the check above saw alive belonged to the OLD window, and the registry ended it when that window was replaced.
# If the daemon is gone by now, start a fresh one (through the funnel) before handing it to the new window.
if [ -z "$DPID" ] || [ ! -d "/proc/$DPID" ]; then
    KH_ROLE=daemon KH_APP=rpg-edit-hq sh "$FUNNEL" "$HOUSE" 0 rpg-edit-hq-daemon -- "$APP/ops/+x/rpg_edit_hq.+x" "$HOUSE" "$APP" >/dev/null 2>&1; sleep 2
    DPID="$([ -x "$REG" ] && "$REG" "$HOUSE" list 2>/dev/null | awk -F' [|] ' '$10 == "rpg-edit-hq-daemon" {print $2}' | tail -1)"
fi
# An extra session must not become the owner of the shared town daemon. Closing that window would end the daemon the first editor still uses. Its own engine is owned by its own window pid inside open_pchq_board.sh.
# 2026-12-21 (owner: "make the daemon outlive any window"): the daemon is NO LONGER handed to the first window as its owner. Closing that window ended it within ~35 s and every other editor window lost its feed and left bank. It stays lifetime keep; the CPU guard ends house processes when NO LyfeDesk window exists for 120 s (hq-cpu-safety.md 8b).
if false && [ -z "${PCHQ_KEEP_OPEN:-}" ] && [ "$KEEP" != "1" ] && [ -x "$REG" ] && [ -n "$WPID" ] && [ -n "$DPID" ] && [ -d "/proc/$WPID" ] && [ -d "/proc/$DPID" ]; then
    "$REG" "$HOUSE" register "$DPID" owner "$WPID" daemon rpg-edit-hq rpg-edit-hq-daemon "$APP/ops/+x/rpg_edit_hq.+x $HOUSE $APP" >/dev/null 2>&1 || true
fi
# The joystick (owner 2026-11-26: "make sure it starts when rpg-edit starts, if plugged in"). The house already has the daemon (_.monads/_.livedesk-taskbar/ops/khtpm_joystick_daemon.c, arrows from the D-pad into the FOCUSED window's relay file) but nothing launched it, so the controller did nothing anywhere.
# Started through the funnel like the daemon above, ALWAYS, with or without a pad (v4 of the daemon waits in the kernel for a pad to appear and survives an unplug, 2026-11-26: it used to exit and stay dead after a re-plug), once (a registered live one is reused), and handed to the board window so closing the editor ends it.
JSD="$HOUSE/_.monads/_.livedesk-taskbar/ops/+x/khtpm_joystick_daemon.+x"
jreg() { [ -x "$REG" ] && "$REG" "$HOUSE" list 2>/dev/null | awk -F' [|] ' '$10 == "joystick-daemon" {print $2}' | tail -1; }
JPID="$(jreg)"
if [ -x "$JSD" ] && { [ -z "$JPID" ] || [ ! -d "/proc/$JPID" ]; }; then
    KH_ROLE=daemon KH_APP=rpg-edit-hq sh "$FUNNEL" "$HOUSE" 0 joystick-daemon -- "$JSD" "$HOUSE" >/dev/null 2>&1; sleep 1; JPID="$(jreg)"
fi
if [ -z "${PCHQ_KEEP_OPEN:-}" ] && [ "$KEEP" != "1" ] && [ -x "$REG" ] && [ -n "$WPID" ] && [ -n "$JPID" ] && [ -d "/proc/$WPID" ] && [ -d "/proc/$JPID" ]; then
    "$REG" "$HOUSE" register "$JPID" owner "$WPID" daemon rpg-edit-hq joystick-daemon "$JSD $HOUSE" >/dev/null 2>&1 || true
fi
INBOX="$PCHQ_PKG/pieces/system/widget_cmds/inbox.txt"
# Re-open where the owner WAS (2026-11-17, owner: "make sure the last book page opens"): nothing called edit_last.sh save since 2026-11-08, so state/last_book.txt was stale (deskopoly/board) and every relaunch
# fell back to it. The page this editor had open is in its own persisted world_01/state.txt (map_id, desk_id); save it as the last book first. A page that no longer exists is refused by save and the older row is used.
CURB=$(sed -n 's/^map_id=//p' "$PCHQ_PKG/pieces/world_01/state.txt" 2>/dev/null | head -1); CURP=$(sed -n 's/^desk_id=//p' "$PCHQ_PKG/pieces/world_01/state.txt" 2>/dev/null | head -1)
if [ -n "$CURB" ] && [ -n "$CURP" ]; then sh "$APP/ops/edit_last.sh" save "$APP/state/last_book.txt" "$CURB" "$CURP" --house "$HOUSE" --maps "$PCHQ_PKG/pieces/system/maps" >/dev/null 2>&1 || true; fi
# Last edited book, or the Islands demo (page start) when the row is missing or names a book this instance cannot open.
LINE=$(sh "$APP/ops/edit_last.sh" resolve "$APP/state/last_book.txt" --house "$HOUSE" --maps "$PCHQ_PKG/pieces/system/maps" --demo-book rpg-edit-hq --demo-page start) || exit 1
BOOK=${LINE#book=}; BOOK=${BOOK%% page=*}; PAGE=${LINE#*page=}
# User preference (state/prefs.txt, key=value, set from the editor's own Settings tab by ops/edit_prefs.c): editor_open=last (default: the book you edited last) | own (always this editor's own Islands book,
# the only book where its voxel placement is allowed: the daemon refuses on any other book).
case "$(sed -n 's/^editor_open=//p' "$APP/state/prefs.txt" 2>/dev/null | tail -1)" in own) BOOK=rpg-edit-hq; PAGE=start ;; esac
case "$BOOK" in
    *[!A-Za-z0-9_-]*|"") exit 1 ;;
esac
# The edit package only ships its own map. Every other book is FOUND where its app keeps it (book_path_op, the shared locator: no symlinks, owner 2026-11-18), so the book dropdown lists it and a new book appears without a code change.
BPO="$HOUSE/&.widgits/_shared-lib/ops/+x/book_path_op.+x"
if ! "$BPO" "$PCHQ_PKG" "$HOUSE" "$BOOK" >/dev/null 2>&1; then
    BOOK=rpg-edit-hq
    PAGE=start
fi
# START_MAP regenerates the book on its default page (centroid: test) and that finishes AFTER a SET_DESK sent in the same instant, so the desk the owner was on was lost again (2026-11-17, found after the last-book fix: resolve said live, the editor opened test). Send START_MAP, wait until the engine's world_01/state.txt names the book (up to 40 s), let the generate settle, then SET_DESK.
PSTART="$HOUSE/&.widgits/_shared-lib/ops/+x/page_start_op.+x"
sleep 8; printf 'CONFIRM_START_MAP:%s\n' "$BOOK" >> "$INBOX"
for _i in $(seq 1 20); do sleep 2; [ "$(sed -n 's/^map_id=//p' "$PCHQ_PKG/pieces/world_01/state.txt" 2>/dev/null | head -1)" = "$BOOK" ] && break; done
# 2026-12-28: someone switched books while this was still waiting: do not send the OLD page name to the NEW book (it blanked the window to "book:default, Desk 1" in front of the owner).
if [ "$(sed -n 's/^map_id=//p' "$PCHQ_PKG/pieces/world_01/state.txt" 2>/dev/null | head -1)" = "$BOOK" ]; then sleep 6; printf 'CONFIRM_SET_DESK:%s\n' "$PAGE" >> "$INBOX"; else PAGE=""; fi
# 2026-11-17 (owner: start over land so there is something to see): once the page has loaded, put the cursor on the page's start cell (a `start | x y` row of the page's view.pdl, else its middle): the same shared op the phone editor uses.
if [ -x "$PSTART" ] && [ -n "$PAGE" ]; then sleep 8; _S="$(sed -n 's/^bv_session=//p' "$BD/state/ui.txt" 2>/dev/null | head -1)"; [ -n "$_S" ] && [ -d "$_S" ] && "$PSTART" "$PCHQ_PKG" "$BOOK" "$PAGE" "$_S" >/dev/null 2>&1; fi
# Declare the window the OWNER of the engine's detached stack: it leaves the process we registered, and it RESPAWNS when the board reloads its book, which is how a closed board
# used to leave a trigger watcher, a clock daemon and the board-viewer prisc / parser / renderer running for hours. Two explicit rules in #.desktop/proc_adopt_rules.pdl, applied on
# every registry pass (the guard, every ~30 s) while the window lives: this instance's session folder, and the board-viewer session this window reports in state/ui.txt
# (bv_session, re-read each pass). What they adopt becomes rows in proc_registry.pdl (auditable) and ends with the window.
if [ -x "$REG" ] && [ -n "$WPID" ] && [ -d "/proc/$WPID" ]; then
    "$REG" "$HOUSE" rule-add "$WPID" "$PCHQ_PKG/pieces/sessions/" engine rpg-edit-hq pchq-session >/dev/null 2>&1 || true
    "$REG" "$HOUSE" rule-add "$WPID" "@file:$BD/state/ui.txt#bv_session" engine rpg-edit-hq bv-session >/dev/null 2>&1 || true
    "$REG" "$HOUSE" apply-rules >/dev/null 2>&1 || true
fi
# Sidebar start layout: last used (state/sides_history.pdl), or the `sidebar_start=` preference in state/prefs.txt (last|pets|palettes|none); first run = palettes with pets minimized.
[ -x "$APP/ops/+x/edit_prefs.+x" ] && "$APP/ops/+x/edit_prefs.+x" "$HOUSE" show >/dev/null 2>&1
[ -x "$APP/ops/+x/pal_side.+x" ] && "$APP/ops/+x/pal_side.+x" "$HOUSE" restore >/dev/null 2>&1 || true
