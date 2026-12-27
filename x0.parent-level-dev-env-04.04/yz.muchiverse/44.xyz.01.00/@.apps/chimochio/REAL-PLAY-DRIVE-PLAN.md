# FILM REAL HUMAN PLAY — live rpg-edit editor, book tsots-alpha, desk map071, **2D**
# Read-only plan. Nothing here was run against the live window (bounded subagent).
# House H = .../44.xyz.01.00/  ·  Book B = .../#.#.calendar-dox/!.HQ-IQ-BOOK/
# Every load-bearing claim cites file:line. Paths contain & @ # — always quote them.

## 0. The one thing to get right first: THREE key paths reach THREE consumers
`B/02-architecture/AGENT-TOOLBOX-AND-CONTROLS.md:21-26` (table):
| Path | Reaches | Does NOT reach |
|---|---|---|
| `board_ctl engine-key` / `bv_keys.+x` (engine relay `<session>/pieces/apps/player_app/interact_relay.txt`) | ENGINE: xelector, camera, `9`, Enter-possess | game daemon history |
| per-pid window relay `#.desktop/entity_menu_history/<pid>.txt` (`relay_drive`) | the khtpm WINDOW; Enter only reaches the game while the window believes it has X focus, else it activates the focused menu item | a reliable Enter |
| physical key (`board_ctl key`) | everything | — use only to prove Enter/Esc behaviour |
Consequence for this film: **window chrome (In:, menus) via `relay_drive`; xelector/possession/camera via the engine relay (`bv_keys` + raw arrow codes).** Never xdotool for game keys (`B/16.game/RMMC-...-2026-11-26.md:28`, §6 rule).

### Arrow codes — the trap that eats runs
- `relay_drive` window codes: up **200**, down **201**, left **202**, right **203** (`&.widgits/_shared-lib/ops/relay_drive.c:43`); enter 13, esc 27, space 32 (`relay_drive.c:43`).
- Engine xelector arrows: **1000 left, 1001 right, 1002 up, 1003 down**, each followed by **126** (redraw nudge) — `B/21.drive-doc-fix/HOW2-DRIVE-DOC-FIX.md:86-92`; "Codes 200–203 do not move the xelector" (`HOW2-DRIVE-DOC-FIX.md:84`).
- `bv_keys.c:2-5,17-22` writes one ASCII code per char of `<text>` to `interact_relay.txt` then 126 — it **cannot** emit 1000-1003. Arrows therefore go in as raw lines (HOW2 recipe above; same file `bv_keys` writes, `RMMC-...:116`).
- In 2D (`render_mode==0`) there is NO camera handedness: left is -x (`&.widgits/board-viewer/ops/bv_menu_input.c:812-815`).

## 1. Make the editor show tsots-alpha / map071 in 2D

### 1a. Identify the live session, window id, render pid (fresh, every run)
1. Session dir = `bv_session=` line of `@.apps/rpg-edit-hq/board/state/ui.txt:1` (observed this session: `.../board-viewer/pieces/sessions/1797375556-1744665`). NEWS nothing; **read it fresh** — a stale session dir is the classic dead end (`RMMC-...:36` trap 1, `AGENT-TOOLBOX...:44`).
2. Window id: `relay_drive findwin <W> <H>` prints the id of the ONE unnamed window of that size (±8 px), exit 1 if not exactly one (`relay_drive.c:9,56-60,150`). Sizes seen in docs: ≈1265×556 editor (`HOW2...:68`) and ≈1365×934 (`RMMC-...:116`). Try both; if both/neither match, use `xwininfo -root -tree` and pick by size — never reuse an old id (`HOW2...:68`).
3. Render pid (for the window relay): the `khtpm_core_render` whose argv contains `pchq-board.xhtpm` (`HOW2...:103`). `relay_drive` appends `KEY_PRESSED: <dec>` / `MOUSE_EVENT:` lines to `#.desktop/entity_menu_history/<pid>.txt` (`relay_drive.c:38-49`).
4. Sanity shot before touching anything: `relay_drive shot <winid> /tmp/opencode/chim-build19/00-start.png` (`relay_drive.c:10,151`; `dump_frame_png_op <win> <out>` usage `dump_frame_png_op.c:15`). OPEN it.

### 1b. Load book + desk (inbox commands, not key 54/6 — those are dead)
`@.apps/piececraft-hq/ops/pchq_board_action.sh` is the toolbar's own action script; everything it does is appending to the session's history files / inbox (`pchq_board_action.sh:4-7`):
```
sh "$H/@.apps/piececraft-hq/ops/pchq_board_action.sh" "$SESSION" load-map tsots-alpha
sh "$H/@.apps/piececraft-hq/ops/pchq_board_action.sh" "$SESSION" desk map071
```
- `load-map <arg>` (arg may be empty ⇒ loads nothing, `:221`) writes `CONFIRM_START_MAP:<arg>` to `<pchq>/pieces/system/widget_cmds/inbox.txt` (`:222-223`). The real package is resolved via `pieces/system/real_project_root.txt` in the session, falling back to piececraft-hq (`:35-41`) — for the editor that is `rpg-edit-hq-pchq`.
- `desk <arg>` where arg is the **desk_id** (not a row index): writes `CONFIRM_SET_DESK:<arg>` (`:245-261`). Desk ids come from the book's `game.pdl` `desk_N_id` rows — tsots-alpha has `desk_71_id | map071` (`@.apps/piececraft-hq/pieces/system/maps/tsots-alpha/game.pdl:262`).
- Doc precedent, same shape: `sh .../pchq_board_action.sh "$SESSION" desk rmmc-0001` (`RMMC-...:38`).
- POSITIVE CONTROL after load: `<pchq>/pieces/world_01/state.txt` shows `map_id=tsots-alpha` / `desk_id=map071` and HUD shows `line2=tsots-alpha:map071` (`.../rpg-edit-hq-pchq/pieces/display/hud.txt`). Also assert in PNG the map tiles + `see` step (below). Book must be an `f_*_arg` row in `ui.txt` or it is not in the menu (`HOW2...:56`); observed `f_32_arg=tsots-alpha`, `d_70_id=map071` (`ui.txt:150,377`) — re-read, don't trust this note.

### 1c. Force 2D: `render_mode=0` in `<session>/pieces/system/bv_state.txt`
- `render_mode==0` ⇒ "2D mode is chtpm_rgb_render's job", the 3D renderer returns 2 (`bv_render_3d.c:3807-3808`); 0 is the flat tile grid (`bv_dispatch.c:414,421`).
- Toggle key is **`p`** since D152 (camera keys Y U I O P; digits belong to the game): `key_toggle_render_mode='p'` (`bv_menu_input.c:639`), handler flips 0↔1 and stamps `view_2d_style=tiles` when entering 2D (`bv_menu_input.c:1051-1058`).
- Procedure: read `render_mode` first. If already `0`, **do nothing** (a stray `p` flips you to 3D). If `1`, send `p` via engine relay: `"$H/&.widgits/board-viewer/tools/+x/bv_keys.+x" "$SESSION" 'p'` (`bv_keys.c:2-5`). Then re-read the file and require `render_mode=0`. (Direct `sed` on bv_state.txt also works — the engine reads it every frame — but the key path is the human path and leaves `view_2d_style` correct.)
- Zoom in 2D only: `+`/`=`/`-` adjust `view_2d_zoom` (`bv_menu_input.c:1079` area); observed live value `view_2d_zoom=3`. Camera pan in 2D is `w/a/s/d` — arrows move the XELECTOR, not the camera (`bv_menu_input.c:1066`).
- POSITIVE CONTROL: PNG shows flat tiles (not perspective/sky); `bv_state.txt: render_mode=0`; a header/view label in PNG. FAIL if PNG is sky/void — that is the stale-session or wrong-desk signature (`RMMC-...:108`).

## 2. In: ON — exact method, then verify on screen
**Use the STEP verb, not pixel coordinates.** `STEP | in | on` reads the `tb-in` element from the window's own objects dump; if its label lacks `ON` it presses `tb-in`, then re-reads and asserts (`relay_drive.c:138`). Gentle mode is mandatory for the editor: `RELAY_DRIVE_NO_ESC=1` — normal mode sends Esc (flips In:, closes dropdowns) and a `p` (types into an open dropdown's search) (`relay_drive.c:15-17`; `B/16.game/TEROPOLY-...-2026-11-08.md:41-43`).
Coordinate fallback (only if `tb-in` can't be found by id): toolbar sits at **y≈48** (not the title strip y=22); clicks are two-step — first click only focuses (`[>]` badge), second activates (`HOW2...:103-105`). Use `tap` (focus+activate, `relay_drive.c:5,134`) or `tapid` (two mouse clicks at element centre, `relay_drive.c:7,124`), never a single blind `click`.
Verify, don't assume: `in on` step prints `in on -> ok`; then `shot` and OPEN the PNG — toolbar must read `In: ON`, and a `see tb-in` step must PASS. State-file cross-check: `interact_on` = non-zero `<session>/pieces/display/active_gui_is_typing.txt` (`pchq_board_action.sh:114-117`). **While In is ON, digits go to the game world** (`relay_drive.c:138` comment; TEROPOLY `:41`) — that is exactly why the film works, and why §6 forbids digits while In is OFF.

## 3. Possess a unit (Enter on the xelector cell; `9` releases)
Authority: `possessed_id` in `@.apps/rpg-edit-hq/rpg-edit-hq-pchq/pieces/xelector_01/state.txt` is THE possession fact (decision D1) — `AGENT-TOOLBOX...:31`; harness `possess_enter` (26 checks, `&.widgits/_shared-lib/harness/cases/possess_enter.pdl:12-16`: `fire possess` ⇒ `possessed_id=ember`, `<id> chosen (Enter)`).
Mechanics (engine, `bv_menu_input.c`): `key_possess_commit=13` Enter (`:641`), `key_possess='9'` (`:640`).
- Enter while NOT possessing: possess the entity **standing on the xelector's cell** if `possessable` (default 1) — engine piece branch writes `possessed_id`+`last_possessed_id` and snaps selector (`:1224-1236`); game-driven desk token branch (no engine piece): cursor stays, `possessed_id` names the token (`:1237-1240`). Empty cell ⇒ nobody (possess_enter case `NEGATIVE-an-empty-cell`, `.pdl:28-36`).
- `9` while possessing: RELEASE ONLY — records `last_possessed_id`, sets `possessed_id=none`, steps xelector onto the entity's cell (`:1246-1256`). Blocked if `de_possessible` (`:1248-1251`). **Trap:** `9` while NOT possessing reverse-jumps and RE-possesses `last_possessed_id` (`:1267-1275`) — so a doubled `9` silently re-possesses. Press once, verify file.
- Sexier alternative — `[` / `]` cycle tokens (`possess_next/prev`, `:775-779`) — only if bound in this book's keybinds; check `arrow_config.txt` KEY rows first (`bv_menu_input.c:677,703`). Don't assume.
- Send Enter via ENGINE relay for reliability: `bv_keys "$SESSION" '\n'` (13, `bv_keys.c:3`). Window-relay Enter (`relay_drive key enter`) only reaches the game if the window believes it has X focus (`AGENT-TOOLBOX...:25`) — acceptable as a second attempt, never as proof.
- HUD honesty warning: the status line prints `Possessing: %s (press 9 to %s)` but for any non-`hero_01` id the %s is literally **`none (free camera)`** (`bv_compose_frame.c:661-664`). So the on-screen label can read "none" while `possessed_id` is set. **Assert on the state file, photograph the HUD anyway.** (`possess hero` vs `release` wording has the same bug.)
- HOLD ON — which target is even on this desk? The live tokens come from the desk's own data, NOT from the chimochio test ledger. Cross-check three sources before filming: (a) live PNG (unit visibly on screen), (b) `names.pdl` for map071 (`@.apps/piececraft-hq/pieces/system/maps/tsots-alpha/map071/names.pdl:1` header: `NAME | x | y | sheet | event name`), (c) game2p ledger geometry below for capture-adjacency. If they disagree, the PNG+state file win and the step is re-planned.

### Target unit (nominated from `@.apps/chimochio/tests/game2p.ledger.pdl`, SPAWN = id|owner|type|z|x|y)
Capture-adjacent pair (vertically adjacent, same column x=29): `Actor1-2 | 29 | 24` (`game2p.ledger.pdl:17`) and `Actor1-3 | 29 | 25` (`:18`) — both confirmed as named map071 spawns: `NAME | 29 | 24 | Actor1 | clone #001 3 moves` and `NAME | 29 | 25 | Actor1 | clone #001 3moves` (`names.pdl:24-25`). Fallback single target near the observed selector start: `People1-7 | 7 | 18` (`game2p...:74` = `prince ino`, `names.pdl:109`) with neighbour `People3-4 | 7 | 19` (`game2p...:47` = `EV142`, `names.pdl:81`).
Plan: walk xelector onto **(29,24)**, Enter ⇒ expect `possessed_id` names Actor1-2's token; walk one cell south to (29,25) **while possessed** (see §4 — after possession arrows may forward to the game instead of moving the cursor; assert which file changed); that is the capture-adjacent frame.
⚠ Observed live xelector at plan-writing time was `pos 8,8 possessed_id=none last_possessed_id=Actor1` while `bv_state.txt` selector was `7,19` — selector/body split is a documented state (`B/21.drive-doc-fix/PLAY-SENSE.md:36`). READ BOTH files at film time; bv_menu_input prefers xelector `pos_x/pos_y`, falling back to selector (`:83-84`). If they disagree, trust xelector pos and note it.

## 4. Move with arrows only; capture-adjacent; shoot every step; Esc release
Per step (slow is correct — one key, then look: `HOW2...:54` loop step 1):
1. Append to `<session>/pieces/apps/player_app/interact_relay.txt`:
   ```
   1001     (right; 1000 left, 1002 up, 1003 down)
   126      (nudge — engine only redraws on a change, RMMC-...:41)
   ```
   (`HOW2...:86-92`.) Equivalent human path for chars only: `bv_keys "$SESSION" '9'` etc.
2. `sleep 400-600` (engine wake is fast but a dump trails the frame; gentle `press` polls ≤5 s for exactly this, `relay_drive.c:118-119`).
3. Read state, then `relay_drive shot <winid> /tmp/opencode/chim-build19/NN-<step>.png`; OPEN it. A same-bytes PNG = the key did nothing (`HOW2...:80`).
4. Assert: xelector `pos_x/pos_y` moved exactly one cell the intended way (or, once possessed by a game token, the GAMEKEY branch forwards listed keys to `<host>/../state/interact_relay.txt` as `<code> <ms>` and the cursor does NOT move — `bv_menu_input.c:744-763`; hero/engine-piece possession still moves the piece). Record which of the two happened in the step log — that distinction IS part of the film's correctness.
Release, manners: `9` once via `bv_keys` ⇒ `possessed_id=none` (verify) — or Esc: first Esc releases possession and STAYS In, second Esc leaves In (`AGENT-TOOLBOX...:34`). End state: leave the editor as found — `STEP | in | off` (one Esc internally, `relay_drive.c:138`), or press `tb-in` once (`TEROPOLY...:41`).

## 5. Positive control + failure check per step (assert in PNG via `see`, and in files)
`STEP | see | <id|label:text> [| absent]` asserts what is ON SCREEN from the newest `<pid>.<seq>.objects.pdl`, polling ≤5 s (`relay_drive.c:105-114,139`). `STEP | expect | <file> | contains|absent | <text> | <timeout_s>` polls a file (`relay_drive.c:141-143`). `STEP | ensure | <target> | <opener>` opens a menu only if the target isn't already there (`relay_drive.c:137`).
| Step | PASS looks like | FAIL signature → stop & diagnose |
|---|---|---|
| 0 baseline shot | PNG readable, window content, not black | black PNG = wrong winid/GL path (`HOW2...:80`) |
| load-map+desk | world state `map_id=tsots-alpha desk_id=map071`; HUD line2 same; PNG tiles change | state unchanged ⇒ inbox undrained: engine not running (check `Engine: ON` label, `ui.txt:14` / `RMMC-...:130`) |
| 2D | bv_state `render_mode=0`; flat tile PNG | perspective/sky ⇒ `p` flipped wrong way or stale session |
| In: ON | `in on -> ok`; PNG toolbar `In: ON`; `see tb-in` PASS | label still off ⇒ typing field armed (§6) or wrong pid |
| walk ×N | xelector pos ±1 cell/step in state file; PNG cursor moved; bytes differ | pos unchanged ⇒ sent 200-203 (window codes) to engine relay, or In: off |
| possess Enter | `possessed_id != none` in xelector state; HUD line present | `nobody to possess` ⇒ wrong cell (re-read pos), `de_possessible`/locked (§6), or other-book guard (`possess_enter.pdl:38-46`) |
| possessed move | EITHER piece pos changed OR daemon relay gained `<code> <ms>` line — name which | neither ⇒ GAMEKEY not listed for this book; cursor-only move is the fallback behaviour, film that honestly |
| release `9` | `possessed_id=none`, `last_possessed_id` set | still set ⇒ pressed `9` twice (reverse-jump) or `de_possessible` |
| Esc ×2 / in off | PNG `In:` off; nav digits work again | digits still swallowed ⇒ still In; one more Esc |
Negative control (do once, cheap): on an EMPTY cell press Enter ⇒ `possessed_id` stays `none` (mirror `possess_enter.pdl:28-36`). If that "possesses", your assertion can't fail and nothing above means anything.

## 6. Risks / traps + mitigations
1. **Focus**: window-relay Enter activates the focused menu item instead of possessing (`AGENT-TOOLBOX...:25`). ⇒ possess via engine relay (`bv_keys`), verify in state file.
2. **Typing field armed**: non-gentle `press` needs Esc+`p`; `p` into an armed field does nothing and the dump never lands (`relay_drive.c:69-76,121`). ⇒ ALWAYS `RELAY_DRIVE_NO_ESC=1` for this editor (`relay_drive.c:15-17`, TEROPOLY `:42`).
3. **Digits launch top-bar rows / are swallowed**: In: OFF ⇒ digits are nav (launch rows); In: ON ⇒ digits go to game world (`relay_drive.c:138`, TEROPOLY `:41`). ⇒ never send digits except: (a) `press` popup buttons while In is OFF and intended, matched **by id/label never by number** (nav numbers shift 22/27/37, TEROPOLY `:43`); (b) game hotbar digits in rmmc only — **this film sends no digits at all** except release `9` via engine relay. Camera keys are letters **Y U I O P** (`bv_menu_input.c:639` toggle=`p`, `:652` pov `y/u/i/o`; D152 `RMMC-...:39`), `p`=2D/3D toggle — digits are NOT camera here.
4. **Stale engine session**: a session runs its OWN binary copy; a fix reaches an open board only via NEW session + `bv_session_sync` (`AGENT-TOOLBOX...:13,44`; `RMMC-...:36`). ⇒ confirm `bv_session=` fresh; after any engine rebuild use `cpu_gate ... --stop-engines` (`AGENT-TOOLBOX...:12`) and relaunch — tell the owner first, relaunch moves their window (`RMMC-...:36,65`).
5. **Wandering pets / daemon re-pin**: pets move even with INT on; `board_ctl freeze` before measuring positions, `thaw` after (`AGENT-TOOLBOX...:36`). Same class: the live-game-has-events-paused note (`RMMC-...:115`) — read `#.desktop/blueprintz_debug.txt` before blaming keys.
6. **Selector≠xelector split** (`PLAY-SENSE.md:36`, §3 above) ⇒ assert on xelector `pos_*`, cross-check selector.
7. **Possession lock**: `lockhero` sets hero `de_possessible 1`, others `possessable 0`, daemon refuses pets (`possess_enter.pdl:48-70`; AGENT `:35`). ⇒ if Enter refuses a visible unit, check piece.pdl flags before moving cells.
8. **Don't drive over the owner's live game**: ask first; record `last_book.txt`, play-mode, sides and restore by hash (`TEROPOLY...:46`; `RMMC-...:65`). One heavy job at a time via `cpu_gate`, `nice`, never compile while engine runs (`AGENT-TOOLBOX...:12,44`).
9. **Stale feed passes vacuously**: delete stale `game_ui.txt`-style feeds before waiting on them (`TEROPOLY...:45`).

## 7. Copy-pasteable STEP skeleton (relay_drive STEP format)
Format (pipe-separated, `#` comments): verbs `key|type|click|tap|press|tapid|sleep|expect|shot|ensure|in|see` — `relay_drive.c:12-13` (header) + `:131-144` (dispatch incl. ensure/in/see). Relative paths resolve against house root (`relay_drive.c:14,65`). Run: `RELAY_DRIVE_NO_ESC=1 relay_drive <pid> run <script.pdl> <winid>` — exit 1 on any FAIL (`relay_drive.c:11,146-147`).
Engine arrows/possess are NOT STEP verbs (200-203 don't move the xelector) — they are interleaved shell lines, marked `# ENGINE:`.

```
# chim-build19: tsots-alpha/map071 2D human-play film. PID/WINID filled at film time.
STEP | shot  | /tmp/opencode/chim-build19/00-baseline.png
STEP | in    | on
STEP | see   | tb-in
STEP | shot  | /tmp/opencode/chim-build19/01-in-on.png
# ENGINE: walk xelector to (29,24) — repeat per cell, asserting pos each time:
#   printf '1001\n126\n' >> "$SESSION/pieces/apps/player_app/interact_relay.txt"   # right
#   printf '1003\n126\n' >> "$SESSION/pieces/apps/player_app/interact_relay.txt"   # down
#   (1000 left / 1002 up)  — then: STEP | shot | .../02-at-target.png ; read xelector state.txt
# ENGINE: possess:  "$H/&.widgits/board-viewer/tools/+x/bv_keys.+x" "$SESSION" '\n'
STEP | expect | @.apps/rpg-edit-hq/rpg-edit-hq-pchq/pieces/xelector_01/state.txt | contains | possessed_id= | 5
STEP | shot  | /tmp/opencode/chim-build19/03-possessed.png
# ENGINE: one possessed step south (capture-adjacent to 29,25): printf '1003\n126\n' >> interact_relay.txt
STEP | shot  | /tmp/opencode/chim-build19/04-adjacent.png
# ENGINE: release once: bv_keys "$SESSION" '9'   (verify possessed_id=none, last_possessed_id set)
STEP | in    | off
STEP | shot  | /tmp/opencode/chim-build19/05-released-in-off.png
```
Pre-flight shell block (not STEP):
```
SESSION=$(sed -n 's/^bv_session=//p' "$H/@.apps/rpg-edit-hq/board/state/ui.txt" | head -n1)
grep -E '^(map_id|desk_id)=' "$H/@.apps/rpg-edit-hq/rpg-edit-hq-pchq/pieces/world_01/state.txt"
grep '^render_mode=' "$SESSION/pieces/system/bv_state.txt"   # must become 0 via §1c, not by assumption
cat "$H/@.apps/rpg-edit-hq/rpg-edit-hq-pchq/pieces/xelector_01/state.txt"
WINID=$(relay_drive findwin 1365 934) || WINID=$(relay_drive findwin 1260 556)
```
Exit criteria for the film: every numbered PNG opened by eye AND its state-file assertion green; any FAIL stops the run (a passing ledger with an empty screen is a failed test — `B/21.drive-doc-fix/00-INDEX.md:35`).

## 8. Concrete command sequence (the film, one human step at a time)
Substitute `$H $SESSION $PID $WINID` from §7 pre-flight. Order matters; do not batch.

```
# 0 baseline (OPEN the PNG)
relay_drive shot "$WINID" /tmp/opencode/chim-build19/00-baseline.png

# 1 load book+desk, then poll state (each inbox drains next engine tick)
sh "$H/@.apps/piececraft-hq/ops/pchq_board_action.sh" "$SESSION" load-map tsots-alpha
sh "$H/@.apps/piececraft-hq/ops/pchq_board_action.sh" "$SESSION" desk map071
#   assert: world_01/state.txt map_id=tsots-alpha desk_id=map071  (retry shots ≤10 s)

# 2 2D: read render_mode; ONLY if 1: bv_keys "$SESSION" 'p'  → re-read, require 0
#   shot 01-2d.png — flat tiles, HUD line2=tsots-alpha:map071

# 3 In: ON via STEP file §7 (in on + see tb-in) → shot 02-in-on.png, toolbar reads In: ON

# 4 walk: ONE arrow-line pair per step, then state-read + shot, repeat to (29,24)
#   right: printf '1001\n126\n' >> "$SESSION/pieces/apps/player_app/interact_relay.txt"
#   down : printf '1003\n126\n' >> "$SESSION/pieces/apps/player_app/interact_relay.txt"
#   left : 1000 · up: 1002        (HOW2:86-92; 200-203 window codes do NOT move xelector)
#   after each: grep -E 'pos_x|pos_y|possessed_id' .../xelector_01/state.txt  (±1 cell or stop)

# 5 possess: bv_keys "$SESSION" '\n'  → require possessed_id != none (state file is authority;
#   HUD may literally print "Possessing: none (free camera)" for non-hero — bv_compose:661-664)
#   shot 03-possessed.png · negative control first on an empty cell if time (§5)

# 6 capture-adjacent step south to (29,25): one '1003\n126\n'; NAME which file moved
#   (xelector piece pos vs daemon interact_relay "<code> <ms>" — bv_menu_input:744-763)
#   shot 04-adjacent.png

# 7 release ONCE: bv_keys "$SESSION" '9' → possessed_id=none, last_possessed_id set
#   (a second 9 RE-possesses — bv_menu_input:1267-1275)
#   STEP in off → shot 05-released-in-off.png · editor handed back as found
```

## 9. What this plan does NOT claim
- That Actor1-2/Actor1-3 tokens are live on the editor desk right now — names/game2p nominate,
  the live PNG + xelector state decide (§3). If neither pair is visible, pick the nearest
  visible named unit from `names.pdl` and redo §4 from its cell; the method is unchanged.
- That arrows after possession move the chimochio unit — that depends on this book's GAMEKEY
  rows (`bv_menu_input.c:746`); §5 makes the film assert which consumer moved.
- Any window size/pid/session id — all are read fresh in §1a/§7. Observed values in this
  plan are dated evidence of shape, not reusable constants.
