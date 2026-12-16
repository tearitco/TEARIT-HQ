#!/bin/sh
# pc_entity_ctx.sh <project_root>
#
# MILESTONE E (PCHQ-ENTITY-MENU-AND-TASKBAR-DESIGN.md).
# Reads pieces/display/pick.txt (published every frame by bv_render_3d,
# milestone D) and launches the SHARED khtpm_core_render on a generated
# context menu - no pc-hq-private menu renderer (§0). Each row's action=
# appends "CTX_<VERB> <x> <y> <z> <id>" to the game inbox, which
# pc_menu_input.c drains and dispatches.
#
# ALWAYS opens a window - even with no pick.txt or an empty cell - so the
# key -> menu chain is testable on its own. Every run appends one line to
# pieces/display/ctx_menu.log (tail that to confirm 'm' fired).
set -u
ROOT="${1:-}"
[ -n "$ROOT" ] && [ -d "$ROOT" ] || { echo "pc_entity_ctx: need project_root as argv[1]" >&2; exit 1; }
ROOT="$(cd "$ROOT" && pwd)"
CODE="$(cd "$(dirname "$0")/.." && pwd)"      # the programs (@.apps/piececraft-hq); ROOT is the DATA root of the board (the default instance, or another pc-hq instance: PCHQ-SESSIONS-DESIGN.md)

LOG="$ROOT/pieces/display/ctx_menu.log"
mkdir -p "$ROOT/pieces/display"

# house root = the dir that holds _.monads
HOUSE=""
d="$ROOT"
while [ "$d" != "/" ]; do
    [ -d "$d/_.monads/_.livedesk-taskbar" ] && { HOUSE="$d"; break; }
    d=$(dirname "$d")
done
[ -n "$HOUSE" ] || HOUSE="$(cd "$ROOT/../../.." && pwd)"
BIN="$HOUSE/_.monads/_.livedesk-taskbar/ops/+x/khtpm_core_render.+x"
# bkd <book>: the folder of a book (the instance, else the app that carries it, else the pc-hq store); no symlinks (owner 2026-11-18). Prints the instance path when not found.
bkd() { "$HOUSE/&.widgits/_shared-lib/ops/+x/book_path_op.+x" "$ROOT" "$HOUSE" "$1" 2>/dev/null || printf "%s/pieces/system/maps/%s\n" "$ROOT" "$1"; }
if [ ! -x "$BIN" ]; then
    echo "$(date '+%H:%M:%S') ERROR no renderer at $BIN" >> "$LOG"
    echo "pc_entity_ctx: missing renderer $BIN" >&2
    exit 1
fi

# In-board menu (IN-GAME-LAYOUTS-PLAN.md): the running board's package dir is recorded by open_pchq_board.sh; a
# board whose <dir>/state/ctx_overlay.on exists draws the generated menu itself (overlay id "ctx", spliced from
# <dir>/state/ctx_menu.chtpm) instead of this script opening a floating window. CTX_AT_X/Y = click point in canvas
# pixels (absent: the overlay centres itself). Desk entities' own menu.chtpm still opens as a window (below).
CTXDIR="$(cat "$ROOT/pieces/system/ctx_dir.txt" 2>/dev/null)"      # an instance board records its own template dir here (open_pchq_board.sh); the default board keeps the house-wide file
[ -n "$CTXDIR" ] || CTXDIR="$(cat "$HOUSE/#.desktop/pchq_ctx_dir.txt" 2>/dev/null)"
[ -n "$CTXDIR" ] && [ -f "$CTXDIR/state/ctx_overlay.on" ] || CTXDIR=""

PICK="$ROOT/pieces/display/pick.txt"
SX=0; SY=0; SZ=0; KIND=none; ID=""; TMPL=""; GLYPH=""
NOTE=""
if [ $# -ge 6 ]; then
    # explicit target: pc_entity_ctx.sh <root> <x> <y> <z> <kind> <id>
    # (footer entities-bar cell click - no pick.txt round-trip)
    SX="$2"; SY="$3"; SZ="$4"; KIND="$5"; ID="$6"; TMPL="$6"
    [ "$ID" = _ ] && ID=""
elif [ -f "$PICK" ]; then
    kv() { sed -n "s/^$1=//p" "$PICK" | head -1; }
    SX=$(kv sel_x); SY=$(kv sel_y); SZ=$(kv sel_z)
    KIND=$(kv kind); ID=$(kv id); TMPL=$(kv template); GLYPH=$(kv glyph)
    : "${SX:=0}" "${SY:=0}" "${SZ:=0}" "${KIND:=air}" "${ID:=}"
else
    NOTE="no pick.txt - is milestone D built into this board session?"
fi

echo "$(date '+%H:%M:%S') open  kind=$KIND id=${ID:-.} cell=$SX,$SY,$SZ  $NOTE" >> "$LOG"

# A numbered map event. Play mode fires its on-click page (action
# button). Edit mode falls through to the context menu, whose Events
# row opens the same package in events-hq.
if [ "$KIND" = mapev ] && [ -n "$ID" ]; then
    W="$ROOT/pieces/world_01/state.txt"
    MAP=$(sed -n 's/^map_id=//p' "$W" | head -1)
    DESK=$(sed -n 's/^desk_id=//p' "$W" | head -1)
    PKG="$(bkd "$MAP")/$DESK/ev/$ID"
    # Start and stop must run while play is off. Every other page
    # still waits for play mode, same as the other entities.
    VERB=""
    [ -f "$PKG/verb.txt" ] && VERB=$(head -1 "$PKG/verb.txt")
    if [ "$VERB" = start_game ] || [ "$VERB" = stop_game ] || [ "$VERB" = restart_game ] || [ "$VERB" = continue_game ]; then
        sh "$CODE/ops/doom_event.sh" "$VERB" "$MAP" "$DESK"
        echo "$(date '+%H:%M:%S') $VERB mapev $ID" >> "$LOG"
        exit 0
    fi
    # Desk events.pdl is the cell-32 list. The ev/ package was built on
    # the old grid and its verb often disagrees. Play the pdl command.
    EVF="$(bkd "$MAP")/$DESK/events.pdl"
    CMD=""
    if [ -f "$EVF" ]; then
        CMD=$(awk -v id="$ID" '
            BEGIN { n=0 }
            $1=="EVENT" {
                n++
                if (n == id+0) {
                    for (i = 1; i <= NF; i++) {
                        if ($i ~ /^cmds=/) { split($i, a, "="); print a[2]; exit }
                    }
                }
            }
        ' "$EVF")
    fi
    case "$CMD" in
        start_standard|start_computer|start_player|start_king_pawn|start_endgame|stop_game|show_elo)
            sh "$CODE/ops/chess_event.sh" "$CMD"
            echo "$(date '+%H:%M:%S') chess $CMD mapev $ID" >> "$LOG"
            exit 0
            ;;
    esac
    if [ -n "$CMD" ] && grep -q '^mode=on' "$HOUSE/#.desktop/khtpm_play_mode.state.txt" 2>/dev/null; then
        case "$CMD" in
            select|land)
                sh "$CODE/ops/chess_event.sh" "$CMD" "$DESK" "$ID"
                echo "$(date '+%H:%M:%S') chess $CMD mapev $ID" >> "$LOG"
                exit 0
                ;;
            change_hp|change_armor|nukage|change_ammo|change_items|start_battle|next_level|player_start)
                sh "$CODE/ops/doom_event.sh" "$CMD"
                case "$CMD" in
                    player_start|next_level) ;;
                    *) sh "$CODE/ops/doom_event.sh" kill_event "$DESK" "$ID" ;;
                esac
                echo "$(date '+%H:%M:%S') pdl $CMD mapev $ID" >> "$LOG"
                exit 0
                ;;
        esac
    fi
    DP="$(bkd "$MAP")/deadpool.pdl"
    if [ -f "$DP" ] && awk -F'|' -v desk="$DESK" -v id="$ID" '
        { gsub(/^[ \t]+|[ \t]+$/, "", $2); gsub(/^[ \t]+|[ \t]+$/, "", $3) }
        $2=="desk" { d=$3 }
        $2=="ev" && $3==id && d==desk { hit=1 }
        END { exit hit ? 0 : 1 }
    ' "$DP"; then
        echo "$(date '+%H:%M:%S') dead mapev $ID" >> "$LOG"
        exit 0
    fi
    if grep -q '^mode=on' "$HOUSE/#.desktop/khtpm_play_mode.state.txt" 2>/dev/null; then
        W="$ROOT/pieces/world_01/state.txt"
        MAP=$(sed -n 's/^map_id=//p' "$W" | head -1)
        DESK=$(sed -n 's/^desk_id=//p' "$W" | head -1)
        PKG="$(bkd "$MAP")/$DESK/ev/$ID"
        if [ -d "$PKG/event_pkg" ]; then
            sh "$HOUSE/&.widgits/events-hq/ops/play_event.sh" "$PKG" "$HOUSE" on-click
            echo "$(date '+%H:%M:%S') play mapev $ID" >> "$LOG"
            exit 0
        fi
    fi
fi

# DESK ENTITIES GET THEIR OWN MENU, AUTOMATICALLY (2026-10-05, direct
# instruction: cursword / the terumons / any page entity must have "the exact
# same" context menu in pc-hq as on the desktop). The desk's rule
# (khtpm_entity.c launch_khtpm_menu): if <entity dir>/menu.chtpm exists, open
# THAT file with the shared khtpm_core_render at the click position. Do the
# same here - no per-entity verb list, no copy of the menu: whatever the entity
# defines (Move via Act, Chat, Play, Bookmarks, Events, Inventory, Cli-io, ...)
# is what shows. A page row's path is <house>/xyzfs/users/*/home/livedesk/pals/<name>
# (or #.desktop/entities/<name>), found here by name. pc-hq's own pieces
# (hero_01, trees, chicken, voxels) have no such dir and keep the generated
# menu below.
DESK_MENU=""
if [ -n "$ID" ]; then
    for d in "$HOUSE"/xyzfs/users/*/home/livedesk/pals/"$ID" "$HOUSE/#.desktop/entities/$ID"; do
        [ -f "$d/menu.chtpm" ] && { DESK_MENU="$d/menu.chtpm"; break; }
    done
fi
if [ -n "$DESK_MENU" ]; then
    PIDF="$ROOT/pieces/display/ctx_menu_desk.pid"
    OLD=$(cat "$PIDF" 2>/dev/null)
    case "$OLD" in ""|*[!0-9]*) ;; *) [ "$(cat /proc/$OLD/comm 2>/dev/null)" = khtpm_core_rend ] && kill "$OLD" 2>/dev/null ;; esac
    # also drop a stale generated pc-hq menu, as the generated path does
    for p in $(pgrep -f "khtpm_core_render.+x .*ctx-menu\.xhtpm" 2>/dev/null); do
        [ "$(cat /proc/$p/comm 2>/dev/null)" = khtpm_core_rend ] && kill "$p" 2>/dev/null
    done
    if [ -n "${MENU_X:-}" ] && [ -n "${MENU_Y:-}" ]; then
        setsid nohup "$BIN" "$HOUSE" "$DESK_MENU" "$MENU_X" "$MENU_Y" >/dev/null 2>&1 < /dev/null &
    else
        setsid nohup "$BIN" "$HOUSE" "$DESK_MENU" >/dev/null 2>&1 < /dev/null &
    fi
    echo $! > "$PIDF"
    echo "$(date '+%H:%M:%S') desk menu  $DESK_MENU" >> "$LOG"
    echo "pc_entity_ctx: desk entity menu up [$ID]  ->  $DESK_MENU"
    exit 0
fi

case "$KIND" in
    none)          HEADER="nothing selected";        VERBS="EXIT" ;;
    air|"")        HEADER="nothing here @ $SX,$SY,$SZ"; VERBS="PLACE EXIT" ;;
    hero)          HEADER="hero: ${ID:-hero_01}";     VERBS="INSPECT POSSESS ACT STOP EVENTS INVENTORY DIR EXIT" ;;
    tree)          HEADER="tree: ${ID:-?}";           VERBS="INSPECT COPY PASTE DELETE TOENTITY ACT STOP EVENTS INVENTORY DIR EXIT" ;;
    chicken|entity) HEADER="${KIND}: ${ID:-?}";       VERBS="INSPECT COPY PASTE DELETE ACT STOP EVENTS INVENTORY DIR EXIT" ;;
    xelector)      HEADER="xelector: ${ID:-xelector_01}"; VERBS="INSPECT DIR EXIT" ;;
    mapev)         HEADER="event ${ID}"; VERBS="INSPECT COPY PASTE DELETE ACT STOP EVENTS INVENTORY DIR EXIT" ;;
    voxel)         HEADER="voxel '$GLYPH' @ $SX,$SY,$SZ"; VERBS="INSPECT COPY PASTE DELETE PLACE EXIT" ;;
    *)             HEADER="$KIND: ${ID:-?}";          VERBS="INSPECT EXIT" ;;
esac

# CHIMOCHIO (2026-12-15): a desk carrying chimochio_ctx.pdl gets chim rows
# instead of the generic mapev verbs. Direct-action rows (ACT precedent):
# the clicked cell names the unit via chim_unit_at_op over the chim ledger;
# the xelector cell (xelector_01/state.txt) is the move/capture target cell.
# Desk resolution tries candidate roots in order: selev spawns this script
# with ROOT=piececraft-hq (whose world_01 state is its own default desk),
# while the board being viewed may be another package (rpg-edit-hq-pchq);
# the first candidate whose desk carries chimochio_ctx.pdl wins.
CHIMUNIT=""; CHIMTGT=""; CHIMSEAT=""; CHIMSELX=0; CHIMSELY=0; CHIMDIR=""; CHIMMAP=""; CHIMLED=""
if [ "$KIND" = mapev ]; then
    for _ROOT in "$ROOT" "$HOUSE/@.apps/rpg-edit-hq/rpg-edit-hq-pchq"; do
        _W="$_ROOT/pieces/world_01/state.txt"; [ -f "$_W" ] || continue
        _MAP=$(sed -n 's/^map_id=//p' "$_W" 2>/dev/null | head -1)
        _DESK=$(sed -n 's/^desk_id=//p' "$_W" 2>/dev/null | head -1)
        [ -n "${_MAP:-}" ] && [ -n "${_DESK:-}" ] || continue
        _BOOK=$("$HOUSE/&.widgits/_shared-lib/ops/+x/book_path_op.+x" "$_ROOT" "$HOUSE" "$_MAP" 2>/dev/null)
        [ -n "${_BOOK:-}" ] || continue
        _MDIR="$_BOOK/$_DESK"
        [ -f "$_MDIR/chimochio_ctx.pdl" ] || continue
        CHIMDIR="$HOUSE/@.apps/chimochio"; CHIMMAP="$_MDIR"; CHIMLED="$CHIMDIR/state/ledger.pdl"
        if [ -x "$CHIMDIR/ops/+x/chim_unit_at_op.+x" ] && [ -f "$CHIMLED" ]; then
            CHIMUNIT=$("$CHIMDIR/ops/+x/chim_unit_at_op.+x" "$CHIMLED" unit "$SX" "$SY" 2>/dev/null)
            case "$CHIMUNIT" in REFUSE*|"") CHIMUNIT="";; esac
            CHIMSEAT=$("$CHIMDIR/ops/+x/chim_unit_at_op.+x" "$CHIMLED" seat "$SX" "$SY" 2>/dev/null)
            case "$CHIMSEAT" in REFUSE*|"") CHIMSEAT="P1";; esac
        fi
        CHIMSELX=$(sed -n 's/^pos_x=//p' "$_ROOT/pieces/xelector_01/state.txt" 2>/dev/null | head -1)
        CHIMSELY=$(sed -n 's/^pos_y=//p' "$_ROOT/pieces/xelector_01/state.txt" 2>/dev/null | head -1)
        : "${CHIMSELX:=0}"; : "${CHIMSELY:=0}"
        if [ -n "$CHIMUNIT" ]; then
            CHIMTGT=$("$CHIMDIR/ops/+x/chim_unit_at_op.+x" "$CHIMLED" unit "$CHIMSELX" "$CHIMSELY" 2>/dev/null)
            case "$CHIMTGT" in REFUSE*|"") CHIMTGT="";; esac
        fi
        HEADER="chimochio: ${CHIMUNIT:-event $ID} @ $SX,$SY"
        VERBS="INSPECT MOVEHERE CAPTURE CAPTURE2 SKILL TRADE EXIT"
        # dock off to the side of the centred board (owner 2026-12-15: taste)
        : "${CTX_AT_X:=950}"; : "${CTX_AT_Y:=150}"
        # in-board overlay: honour the ctx_dir this board recorded at launch
        # (open_pchq_board.sh) so the popup publishes into ITS window.
        if [ -f "$_ROOT/pieces/system/ctx_dir.txt" ]; then
            CTXDIR=$(cat "$_ROOT/pieces/system/ctx_dir.txt" 2>/dev/null)
            [ -n "${CTXDIR:-}" ] && [ ! -f "$CTXDIR/state/ctx_overlay.on" ] && CTXDIR=""
        fi
        break
    done
fi

PKG="$ROOT/pieces/display/ctx_menu"
mkdir -p "$PKG"
INBOX="$ROOT/pieces/system/widget_cmds/inbox.txt"
mkdir -p "$(dirname "$INBOX")"

label_for() {
    case "$1" in
        INSPECT) echo "Inspect" ;; COPY) echo "Copy" ;; PASTE) echo "Paste" ;;
        DELETE) [ "$KIND" = voxel ] && echo "Mine (delete)" || echo "Delete" ;;
        PLACE) echo "Place..." ;; POSSESS) echo "Possess" ;;
        TOENTITY) echo "Convert to entity" ;; EXIT) echo "Exit" ;;
        # REAL FIX 2026-09-30, direct instruction ("when i click theyre
        # entity i expect to see same kind of context menu that the desk
        # entities get, nothing different") - same three verbs a desk
        # pal's meta.pdl already ships (Events (hq)/Inventory/Dir), only
        # added to entity-like kinds above (hero/tree/chicken/entity),
        # never voxel/air which have no real pieces/<id> dir.
        EVENTS) echo "Events (hq)" ;; INVENTORY) echo "Inventory" ;;
        # Map events have no pieces/<id>. Events (hq) opens the package
        # the converter wrote under the desk. Play mode never gets here.
        DIR) echo "Dir" ;;
        # REAL, NEW 2026-09-29, direct instruction ("give it all the
        # context options asa has... act and its sub options") - same
        # real Play/Stop METHOD rows a desk pal's meta.pdl already has
        # (asa/ava's own: Play runs <ent_dir>/event_pkg/pages/page_1/
        # event.pal via prisc+x if it exists, else no-ops; Stop is a
        # real, deliberate `void` stub house-wide - no pal actually
        # implements a real Stop yet, this matches that exactly).
        ACT) echo "Act" ;; STOP) echo "Stop" ;;
        MOVEHERE) echo "Move here..." ;; CAPTURE) echo "Capture" ;;
        CAPTURE2) echo "Capture (validate)" ;; SKILL) echo "Skill: bolt at cursor" ;;
        TRADE) echo "Trade: holdings" ;;
        *) echo "$1" ;;
    esac
}

# SAME shape/look as a desktop entity menu (#.desktop/entities/*/menu.chtpm):
# class="entity-menu", flat <item> rows straight under <page>, no
# sidebar/panel, styled by the shared entity_menu_default.css. Popup
# mode auto-closes on an action; the explicit Close row + append.sh's
# kill are belt-and-suspenders.
{
    printf '<window class="entity-menu">\n'
    printf '  <page name="main">\n'
    printf '    <text label="%s" />\n' "$HEADER"
    [ -n "$NOTE" ] && printf '    <text label="%s" />\n' "$NOTE"
    # CHIMOCHIO sprite header (2026-12-15): the clicked unit's own sprite,
    # resolved from the desk events.txt row at (SX,SY) to the app sprites dir.
    if [ "$KIND" = mapev ] && [ -n "${CHIMUNIT:-}" ] && [ -n "${CHIMMAP:-}" ]; then
        _ROW=$(awk -v x="$SX" -v y="$SY" '$1==x && $2==y {printf "%s %s %s %s %s", $6, $7, $8, $9, $5; exit}' "$CHIMMAP/events.txt" 2>/dev/null)
        _SHEET=${_ROW%% *}; _REST=${_ROW#* }; _CHAR=${_REST%% *}
        _SP=$(printf '%s %s %s %s' $_ROW | awk '{printf "%s_%s_%s_%s", $1, $2, $3, $4}')
        # Face first (RMMV portrait, 144x144 crop of img/faces/<sheet>.png at
        # block <charIndex>, 4x2 grid). The sheet name IS the face file here
        # (10 sheets have faces); Actors.json maps some (sheet,char) pairs to
        # a different face index, so this is a labelled heuristic -- the
        # exact sprite always follows it, never replaced.
        if [ -n "${_SHEET:-}" ] && [ -n "${_CHAR:-}" ] && [ -f "$CHIMDIR/faces/${_SHEET}_${_CHAR}.png" ]; then
            printf '    <item label="%s (face)" class="sprite-inline sprite-big" sprite="%s/faces/%s_%s.png" action="void"/>\n' "$CHIMUNIT" "$CHIMDIR" "$_SHEET" "$_CHAR"
        fi
        if [ -n "$_SP" ] && [ -f "$CHIMDIR/sprites/$_SP.png" ]; then
            printf '    <item label="%s" class="sprite-inline sprite-big" sprite="%s/sprites/%s.png" action="void"/>\n' "$CHIMUNIT" "$CHIMDIR" "$_SP"
        fi
        # AAA polish: derived stats for the clicked unit, one compact line
        # per op that answers (class/lv/xp, needs, soul/crime). Refusals
        # print nothing -- the popup never shows an error line for these.
        _XP=$("$CHIMDIR/ops/+x/chim_xp_op.+x" "$CHIMDIR/data/classes.pdl" "$CHIMDIR/rules.pdl" "$CHIMLED" show "$CHIMUNIT" 2>/dev/null)
        case "$_XP" in XP*) printf '    <text label="%s" />\n' "$_XP" ;; esac
        _ND=$("$CHIMDIR/ops/+x/chim_life_op.+x" "$CHIMDIR/rules.pdl" "$CHIMLED" needs "$CHIMUNIT" 2>/dev/null)
        case "$_ND" in NEEDS*) printf '    <text label="%s" />\n' "$_ND" ;; esac
        _SL=$("$CHIMDIR/ops/+x/chim_soul_op.+x" "$CHIMDIR/rules.pdl" "$CHIMLED" balance "$CHIMUNIT" 2>/dev/null)
        case "$_SL" in SOUL*) printf '    <text label="%s" />\n' "$_SL" ;; esac
        _CR=$("$CHIMDIR/ops/+x/chim_soul_op.+x" "$CHIMDIR/rules.pdl" "$CHIMLED" crime "$CHIMUNIT" 2>/dev/null)
        case "$_CR" in CRIME*) printf '    <text label="%s" />\n' "$_CR" ;; esac
    fi
    for v in $VERBS; do
        [ "$v" = EXIT ] && continue
        # REAL FIX 2026-09-29, direct live report ("act submenu doesn't
        # open sub context menu like it does on desk") - a desk entity's
        # own menu.chtpm wires Act straight to entity-cli/
        # open_entity_act.sh as its action= (a real, synchronous UI
        # launch the shared renderer's own dispatch_action() runs
        # directly - see that file's own header: it opens a NEW
        # khtpm_core_render window built from the entity's skills.pdl,
        # e.g. "move/use/attack/back"). Every OTHER verb here goes
        # through append.sh -> the game's own CTX_<VERB> inbox because
        # it's a real game-state mutation pc_menu_input.c's tick loop
        # must own - Act is not one of those, it's a pure UI launch, so
        # routing it through that same async inbox could only ever run a
        # background command, never pop a window. Same real distinction,
        # not an inconsistency: STOP still routes through the inbox
        # (kept a real, dispatchable game verb, matching asa/ava's own
        # meta.pdl shape) even though it's a stub today.
        if [ "$KIND" = mapev ] && [ -n "${CHIMUNIT:-}" ]; then
            case "$v" in
                MOVEHERE)
                    printf '    <item label="%s" action="sh -c '\''exec &quot;%s/ops/+x/chim_play_op.+x&quot; &quot;%s&quot; &quot;%s&quot; &quot;%s&quot; move %s %s %s'\''"/>\n' \
                        "$(label_for "$v")" "$CHIMDIR" "$CHIMDIR" "$CHIMMAP" "$CHIMLED" "$CHIMUNIT" "$CHIMSELX" "$CHIMSELY"
                    continue ;;
                CAPTURE)
                    [ -n "${CHIMTGT:-}" ] && printf '    <item label="%s" action="sh -c '\''exec &quot;%s/ops/+x/chim_play_op.+x&quot; &quot;%s&quot; &quot;%s&quot; &quot;%s&quot; capture %s %s'\''"/>\n' \
                        "$(label_for "$v")" "$CHIMDIR" "$CHIMDIR" "$CHIMMAP" "$CHIMLED" "$CHIMUNIT" "$CHIMTGT"
                    continue ;;
                CAPTURE2)
                    [ -n "${CHIMTGT:-}" ] && printf '    <item label="%s" action="sh -c '\''exec &quot;%s/ops/+x/chim_capture2_op.+x&quot; &quot;%s&quot; &quot;%s&quot; %s %s loyalty'\''"/>\n' \
                        "$(label_for "$v")" "$CHIMDIR" "$CHIMDIR/rules.pdl" "$CHIMLED" "$CHIMUNIT" "$CHIMTGT"
                    continue ;;
                SKILL)
                    printf '    <item label="%s" action="sh -c '\''exec &quot;%s/ops/+x/chim_skill_op.+x&quot; &quot;%s&quot; &quot;%s&quot; %s bolt %s %s'\''"/>\n' \
                        "$(label_for "$v")" "$CHIMDIR" "$CHIMDIR/rules.pdl" "$CHIMLED" "$CHIMUNIT" "$CHIMSELX" "$CHIMSELY"
                    continue ;;
                TRADE)
                    printf '    <item label="%s" action="sh -c '\''exec &quot;%s/ops/+x/chim_trade_op.+x&quot; &quot;%s&quot; &quot;%s&quot; holdings %s'\''"/>\n' \
                        "$(label_for "$v")" "$CHIMDIR" "$CHIMDIR/rules.pdl" "$CHIMLED" "${CHIMSEAT:-P1}"
                    continue ;;
            esac
        fi
        if [ "$v" = EVENTS ] && [ "$KIND" = mapev ] && [ -n "$ID" ]; then
            W="$ROOT/pieces/world_01/state.txt"
            MAP=$(sed -n 's/^map_id=//p' "$W" | head -1)
            DESK=$(sed -n 's/^desk_id=//p' "$W" | head -1)
            EVPKG="$(bkd "$MAP")/$DESK/ev/$ID"
            printf '    <item label="%s" action="sh %s/&.widgits/events-hq/button.sh %s %s"/>\n' \
                "$(label_for "$v")" "$HOUSE" "$EVPKG" "$HOUSE"
            continue
        fi
        if [ "$v" = ACT ]; then
            ENT_DIR="$ROOT/pieces/${ID:-$KIND}"
            mkdir -p "$ENT_DIR"
            sh "$HOUSE/&.widgits/entity-cli/act_menu_row.sh" "$ENT_DIR" "$HOUSE" "$(label_for "$v")"
            continue
        fi
        printf '    <item label="%s" action="sh %s/append.sh %s %s %s %s %s %s %s %s"/>\n' \
            "$(label_for "$v")" "$PKG" "$v" "$SX" "$SY" "$SZ" "${ID:-_}" \
            "${KIND:-_}" "${GLYPH:-_}" "${TMPL:-_}"
    done
    printf '    <item label="Close" action="CLOSE"/>\n'
    # Same cli_io field a desk entity's menu.chtpm embeds (action = the
    # shared entity-cli commit script). cli.sh (below) supplies the entity
    # dir the renderer cannot know: it passes this menu's own package dir.
    # Entity-like kinds only - a bare voxel/air cell has no pieces/<id>.
    [ -n "${ID:-}" ] && printf '    <cli_io id="cmd" target_id="cmd" label="Cli-io: " action="%s/cli.sh"/>\n' "$PKG"
    printf '  </page>\n</window>\n'
} > "$PKG/ctx-menu.xhtpm"

# argv from the renderer: package_dir house_root typed_text. Forwarded to the
# SHARED entity_cli_commit.sh with the real entity dir as its target.
if [ -n "${ID:-}" ]; then
mkdir -p "$ROOT/pieces/$ID"
cat > "$PKG/cli.sh" <<CLI
#!/bin/sh
exec sh "$HOUSE/&.widgits/entity-cli/ops/entity_cli_commit.sh" "$ROOT/pieces/$ID" "\$2" "\$3"
CLI
chmod +x "$PKG/cli.sh"
fi

cat > "$PKG/append.sh" <<APP
#!/bin/sh
# CTX_<VERB> x y z id kind glyph template   ('_' = empty field)
V="\$1"; X="\$2"; Y="\$3"; Z="\$4"; ID="\$5"; KIND="\$6"; GLYPH="\$7"; TMPL="\$8"
[ "\$V" != EXIT ] && printf 'CTX_%s %s %s %s %s %s %s %s\n' \
    "\$V" "\$X" "\$Y" "\$Z" "\${ID:-_}" "\${KIND:-_}" "\${GLYPH:-_}" "\${TMPL:-_}" >> "$INBOX"
echo "\$(date '+%H:%M:%S') click \$V \$X,\$Y,\$Z \${ID} \${KIND}" >> "$LOG"
[ -n "$CTXDIR" ] && printf 'ctx_visible=0\n' > "$CTXDIR/state/ctx.txt"
for p in \$(pgrep -f "khtpm_core_render.+x .*ctx-menu\\.xhtpm" 2>/dev/null); do
    [ "\$(cat /proc/\$p/comm 2>/dev/null)" = khtpm_core_rend ] && kill "\$p" 2>/dev/null
done
APP
chmod +x "$PKG/append.sh"

if [ -n "$CTXDIR" ]; then
    # publish into the board: the menu file (same markup the window would render), then the position + visible
    cp "$PKG/ctx-menu.xhtpm" "$CTXDIR/state/ctx_menu.chtpm.tmp" && mv "$CTXDIR/state/ctx_menu.chtpm.tmp" "$CTXDIR/state/ctx_menu.chtpm"
    printf 'ctx_visible=1\n' > "$CTXDIR/state/ctx.txt.tmp"
    [ -n "${CTX_AT_X:-}" ] && printf 'ctx_x=%s\nctx_y=%s\n' "$CTX_AT_X" "${CTX_AT_Y:-0}" >> "$CTXDIR/state/ctx.txt.tmp"
    mv "$CTXDIR/state/ctx.txt.tmp" "$CTXDIR/state/ctx.txt"
    echo "$(date '+%H:%M:%S') overlay  [$HEADER] at ${CTX_AT_X:-center},${CTX_AT_Y:-}" >> "$LOG"
    echo "pc_entity_ctx: in-board menu up [$HEADER]"
    exit 0
fi
for p in $(pgrep -f "khtpm_core_render.+x .*ctx-menu\.xhtpm" 2>/dev/null); do
    [ "$(cat /proc/$p/comm 2>/dev/null)" = khtpm_core_rend ] && kill "$p" 2>/dev/null
done
if [ -n "${MENU_X:-}" ] && [ -n "${MENU_Y:-}" ]; then
    setsid nohup "$BIN" "$HOUSE" "$PKG/ctx-menu.xhtpm" "$MENU_X" "$MENU_Y" >/dev/null 2>&1 < /dev/null &
else
    setsid nohup "$BIN" "$HOUSE" "$PKG/ctx-menu.xhtpm" >/dev/null 2>&1 < /dev/null &
fi
echo "pc_entity_ctx: menu up [$HEADER]  ->  $INBOX"
