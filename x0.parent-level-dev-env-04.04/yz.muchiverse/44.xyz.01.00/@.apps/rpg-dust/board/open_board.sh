#!/bin/sh
# open_board.sh - open the rpg-dust BOARD window (rpg-dust on the shared pets-like core, as a module of the pc-hq board engine; first slice of this launcher is in git: da8fc7da9).
# 1) export the rooms as the book maps/rpg-dust (map.png, events.txt, bar.txt, ascii_legend.txt, 3D set)  2) launch the pc-hq board with THIS folder's template
# (open_pchq_board.sh takes PCHQ_BOARD_TPL; the template must be named pchq-board.xhtpm)  3) tell the board to open the rpg-dust book.
HERE="$(cd "$(dirname "$0")" && pwd)"; APP="$(dirname "$HERE")"; HOUSE="$(cd "$APP/../.." && pwd)"
# rpg-dust runs on its OWN pc-hq instance (PCHQ-SESSIONS-DESIGN.md): data folder <app>/rpg-dust-pchq (world, hero, xelector, maps, engine sessions), programs shared from @.apps/piececraft-hq. The launcher
# creates the folder when it is missing and only ever replaces THIS instance's board window, never another game's.
[ -x "$APP/ops/+x/rpg_dust.+x" ] && [ -x "$APP/ops/+x/dust_gen.+x" ] || sh "$APP/ops/build_rpg_dust.sh" >/dev/null || { echo "rpg-dust: build failed" >&2; exit 1; }
export PCHQ_PKG="$APP/rpg-dust-pchq"
sh "$HOUSE/@.apps/piececraft-hq/ops/pchq_instance_init.sh" "$PCHQ_PKG" >/dev/null 2>&1
# this game's own versions of instance config files (pchq-overlay/README.txt): the instance folder is gitignored and pchq_instance_init.sh never overwrites it, so they are copied in at every launch (2026-12-28: this loop was missing here although the README promised it, so the instance kept the Oct-9 digit keys and the p key did nothing; same two lines as rpg-space/board/open_board.sh)
for f in "$APP"/pchq-overlay/*.pdl; do [ -f "$f" ] && cp -f "$f" "$PCHQ_PKG/pieces/system/$(basename "$f")"; done
mkdir -p "$HERE/state"; [ -f "$HERE/state/sides.txt" ] || printf "side_left=1\nside_right=1\n" > "$HERE/state/sides.txt"
"$APP/ops/+x/rpg_dust.+x" export3d >/dev/null 2>&1
# the ONE rpg-dust daemon (walks the pets, chat, clock, writes ../state/ui.txt): not a <module> of this window, a module runs with THIS folder as its app dir and would start a second house in board/state
FUNNEL="$HOUSE/&.widgits/_shared-lib/kh_spawn.sh"; REG="$HOUSE/&.widgits/_shared-lib/ops/+x/proc_reg_op.+x"   # process registry: PROC-REGISTRY-STANDARD-AND-REFACTOR-PLAN-2026-11-02.md
ps -eo stat,comm | awk '$2=="rpg_dust.+x" && $1 !~ /Z/{f=1} END{exit !f}' || { KH_ROLE=daemon KH_APP=rpg-dust sh "$FUNNEL" "$HOUSE" 0 rpg-dust-daemon -- "$APP/ops/+x/rpg_dust.+x" "$HOUSE" "$APP" >/dev/null 2>&1; }
PCHQ_BOARD_TPL="$HERE/pchq-board.xhtpm" sh "$HOUSE/@.apps/piececraft-hq/open_pchq_board.sh" "$HOUSE" || exit 1
# The world stops with its window (owner decision 2026-11-02): hand the daemon to the board window, so closing the window ends the daemon (and the game clock it owns) within ~35 s.
# Opt-in to a world that keeps running with the window closed: SECTION | keep_running | 1 in this app's toy.pdl (the row then stays lifetime keep, still listed in the registry).
KEEP="$(awk -F'|' '$2 ~ /keep_running/ {gsub(/[ \t]/, "", $3); print $3}' "$APP/toy.pdl" 2>/dev/null)"
WPID="$(cat "$PCHQ_PKG/pieces/system/board_window.pid" 2>/dev/null)"
DPID="$([ -x "$REG" ] && "$REG" "$HOUSE" list 2>/dev/null | awk -F' [|] ' '$10 == "rpg-dust-daemon" {print $2}' | tail -1)"
if [ "$KEEP" != "1" ] && [ -x "$REG" ] && [ -n "$WPID" ] && [ -n "$DPID" ] && [ -d "/proc/$WPID" ] && [ -d "/proc/$DPID" ]; then
    "$REG" "$HOUSE" register "$DPID" owner "$WPID" daemon rpg-dust rpg-dust-daemon "$APP/ops/+x/rpg_dust.+x $HOUSE $APP" >/dev/null 2>&1 || true
fi
# Declare the window the OWNER of the engine's detached stack (it respawns with the book, so rules, not a one-time adopt): this instance's session folder and the board-viewer
# session this window reports in state/ui.txt. Rules live in #.desktop/proc_adopt_rules.pdl, are applied by the guard every ~30 s, and die with the window.
if [ -x "$REG" ] && [ -n "$WPID" ] && [ -d "/proc/$WPID" ]; then
    "$REG" "$HOUSE" rule-add "$WPID" "$PCHQ_PKG/pieces/sessions/" engine rpg-dust pchq-session >/dev/null 2>&1 || true
    "$REG" "$HOUSE" rule-add "$WPID" "@file:$HERE/state/ui.txt#bv_session" engine rpg-dust bv-session >/dev/null 2>&1 || true
    "$REG" "$HOUSE" apply-rules >/dev/null 2>&1 || true
fi
INBOX="$PCHQ_PKG/pieces/system/widget_cmds/inbox.txt"
sleep 8; printf 'CONFIRM_START_MAP:rpg-dust\n' >> "$INBOX"
