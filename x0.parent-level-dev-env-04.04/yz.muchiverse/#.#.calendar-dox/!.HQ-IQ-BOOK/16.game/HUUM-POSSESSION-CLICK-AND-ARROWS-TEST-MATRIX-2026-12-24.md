# Possession test matrix: click an entity, possession jumps, arrows move it

Status of every row: **UNTESTED** (written 2026-12-24 by a read-only worker; nothing was driven).
Book: huum, page interior (`map_id=huum`, `desk_id=interior`). Window = rpg-edit-hq editor.

## Read-only facts this matrix depends on (READ, file:line)

- Arrow codes reaching the op are 1000-1003 (`&.widgits/board-viewer/ops/bv_menu_input.c:67-70`). The window relay carries 200-203 (AGENTS.md); the mapping between them is NOT VERIFIED.
- Arrows are only handled while In is ON (`bv_menu_input.c:663-665` comment: arrow codes arrive only inside real INTERACT mode).
- Huum arrows take the DOOM path: `book_plays_doom()` (`bv_menu_input.c:413-422`) reads `@.apps/huum/huum-pchq/pieces/system/maps/huum/game.pdl` = `GAME | rules | doom` (line 7). The arrow block at `bv_menu_input.c:922-944` then sends `DOOM_HANGAR:move:<step>:<look>` and returns WITHOUT moving the xelector cursor.
- The body moves in the doom ledger, not in xelector: `piececraft-hq/ops/doom_event.sh:499` (`interior) [ "$HUUM" = 1 ] || exit 0`), `doom_event.sh:17` (needs window `map_id=huum`), then `doom_hangar_op` writes `maps/huum/interior/play.txt` and `play_state.txt`, and `events.txt` row `rig:asa` is the projection.
- Live evidence (READ today, 03:44): `maps/huum/interior/play.txt` has `IN | move | S` then `MOVE | player | 109 | 63`; `events.txt` row is now `109 63 ... rig:asa`. So the arrow-to-body path has run end to end in this book. The owner's report is not explained by the code alone.
- Keys: `pieces/system/keybinds.pdl` (rpg-edit-hq-pchq) `pov_mode_1`=121 (y), `pov_mode_2`=117 (u), `pov_mode_3`=105 (i), `pov_mode_4`=111 (o), `possess_commit`=13 (Enter), `possess`=57 (9), `possess_next`=93 (]), `possess_prev`=91 ([), `possess_release_alt`=108 (l), `possess_enter_anywhere`=1. GAMEKEY 1000-1003 at lines 114-117.
- `bv_menu_input.c` main (line 1864+) applies each key with `handle_one_key`. Binary `ops/+x/bv_menu_input.+x` (Dec 24 03:42) is newer than its source (Dec 23 15:08): not stale now.

## Where each state is read

| Question | File to read | Field |
|---|---|---|
| Who is possessed | `<instance>/pieces/xelector_01/state.txt` | `possessed_id` (`none` = nothing) |
| Cursor cell | same file | `pos_x`, `pos_y` (moves for engine pieces and for free roam, NOT for a doom-driven rig) |
| Rig body cell (huum) | `@.apps/huum/huum-pchq/pieces/system/maps/huum/interior/play_state.txt` (or the instance's copy) | `pos_x`, `pos_y` |
| Rig body move audit | `.../maps/huum/interior/play.txt` | last `IN | move | <dir>` then `MOVE | player | x | y` |
| Rig token on the page | `.../maps/huum/interior/events.txt` | `x y r g b rig:asa ...` |
| Bottom bar list | `.../maps/huum/interior/bar.txt` | currently Health/Ammo/Monster rows; NO rig:asa row (READ) |

For a rig, the test PASS is on play_state/play.txt, not on the xelector cursor. The xelector pos should NOT change in the doom arrow path (negative for the cursor).

## Matrix

Input path for every row: relay line `KEY_PRESSED: <decimal>` in the window's key relay history (exact file for an rpg-edit window: NOT VERIFIED; the house pattern is `#.desktop/entity_menu_history/<pid>.txt`, see AGENTS.md). Arrow = 200-203 (which code is which: NOT VERIFIED). Drive like a person: gentle relay_drive, never xdotool (`feedback-relay-not-xdotool`). Take a dump before and after.

Common PRE-STEP for every row: fresh session (new window) unless the row says restored; record `possessed_id`, `pos_x`, `pos_y`, `camera_mode`, `render_mode`, and In state; do not move the owner's own window (`feedback-dont-move-owner-windows`).

| # | Condition | Input path (decimal keys) | Read after | PASS | Negative control | Status |
|---|---|---|---|---|---|---|
| R1 | Cam 1 (first person), In ON, rig:asa on page, nothing possessed | `KEY 121` (y), In ON, then `KEY 93` (]) to take the token, then arrow 200-203 once | xelector possessed_id; play_state pos_x/pos_y; play.txt last MOVE | possessed_id=rig:asa; play_state changes by exactly 1 cell in the arrow's direction; a photo shows the body moved | same arrow with In OFF: play_state unchanged | UNTESTED |
| R2 | Cam 2 (third person), In ON, same | `KEY 117` (u), `KEY 93`, arrow 200-203 | same | same as R1 | arrow before `]`: no possession, play_state unchanged | UNTESTED |
| R3 | Cam 3 (free), In ON, same | `KEY 105` (i), `KEY 93`, arrow | same | same; cursor does not drag the body | cursor pos moves but play_state does not, when not possessed | UNTESTED |
| R4 | Cam 4 (bird), In ON, same | `KEY 111` (o), `KEY 93`, arrow | same | same | same as R3 | UNTESTED |
| R5 | In OFF, rig possessed | `KEY 93`, then arrows with In OFF | play_state | NO change (arrow not an INTERACT key) | In ON, same arrow: change | UNTESTED |
| R6 | Click a PET row (left bar `pt<n>`) while NOT possessing | click row; then In ON, arrow | xelector possessed_id | possessed_id must become the pet and arrows move the pet: NOT EXISTING (see fact F2); expected FAIL today | a plain selection leaves possessed_id=none | UNTESTED (expected fail) |
| R7 | Click a PET row while POSSESSING rig:asa | click pet row; read possessed_id | possessed_id | would overwrite rig:asa with the pet (F3); record what happens, do not call it PASS | click the same pet row with nothing possessed: stays none | UNTESTED |
| R8 | Click the rig in the bottom bar | click the bar cell `selev` | possessed_id | must possess rig:asa; TODAY the bar has no rig row (F4): expected FAIL | click a Health cell: opens ctx menu, possessed_id unchanged | UNTESTED (expected fail) |
| R9 | Entity is a PERSON (a pal / Harold, game state) | `select` of pal id, then arrow | possessed_id, world state | possession moves only if the daemon owns it; NOT verified | pet not possessed: arrow changes only cursor | UNTESTED |
| R10 | Entity is a PET (engine-less, game state) | `KEY 13` (Enter) on its cell, then arrow | possessed_id; pet state | possessed_id = pet id; arrows move the pet via its own rule, not play_state | Enter on empty cell: none | UNTESTED |
| R11 | Entity already possessed (rig:asa), press `]` | `KEY 93` twice | possessed_id cycles rig:asa to next rig token (only 1 rig on interior: expect wrap to same) | wrap is the same token; no crash | `KEY 91` likewise | UNTESTED |
| R12 | Entity on a different level/z | move cursor to another z (`KEY 120` x, `KEY 122` z), then `KEY 13` | possessed_id, pos_z | possession only if rig z matches (`entity_at_cell` ignores z for rig: NOT VERIFIED); record result | same cell other z: no possession | UNTESTED |
| R13 | Two entities on one cell | put rig and an engine piece on one cell; `KEY 13` | possessed_id | rig wins (`bv_menu_input.c:217` comment: rig: beats engine piece); record | one entity only: possessed | UNTESTED |
| R14 | Window freshly opened | open the huum interior page in a NEW window (no restored state); R1 steps | as R1 | as R1 | restored window with stale possessed_id: arrows should still work after `]` | UNTESTED |
| R15 | Window restored (reopened, state kept) | close and reopen the same instance, then R1 | as R1 | as R1; and possessed_id is what the file says, no ghost | none | UNTESTED |
| R16 | A menu open (top-bar dropdown or context menu) | open Menu, press arrow | play_state | arrows must NOT move the body while a menu is open (menu takes keys; NOT VERIFIED); close menu then arrow works | menu closed: arrow moves | UNTESTED |
| R17 | Pad left stick (not keyboard) | pad via joystick daemon (`#.desktop/joystick_map.pdl`), stick to arrow | play_state | same as R1 | pad with In OFF: no move | UNTESTED |
| R18 | Doom-arrow fallback check (negative for cursor) | any R1 move | xelector pos_x/pos_y | xelector pos UNCHANGED (doom path returns before cursor move, `bv_menu_input.c:944`) | non-doom book: cursor moves | UNTESTED |
| R19 | Window binary freshness | `ls -l` binary vs `bv_menu_input.c` before run | timestamps | binary newer than source (checked READ today: ok) | a stale binary must FAIL the check | UNTESTED (the check itself is READ ok) |

## Facts found (READ, not run)

- F1: arrows for the huum rig are a DOOM move, consumed by `doom_event.sh hangar` through the window inbox (`pieces/system/widget_cmds/inbox.txt`, `board_widget_bridge.txt`). Which process reads that inbox for an rpg-edit window is NOT VERIFIED.
- F2: a pet row click runs `rpg_edit_hq.+x select <id>`: `pchq-board.xhtpm:143`, handled by `&.widgits/_shared-lib/petslike_core.c:1681-1693`. `select` writes `possessed_id` ONLY when already possessing (`follow_selection`, `petslike_core.c:1939-1944`). So a click does not possess from none.
- F3: `follow_selection` calls `mark_possessed(id)` when possessed_id is not `none` (`petslike_core.c:1943`). A pet click while possessing rig:asa therefore overwrites possessed_id with the pet (`mark_possessed`, `petslike_core.c:1945-1947`). Live effect NOT VERIFIED.
- F4: the bottom bar for huum comes from `bar.txt` written by `doom_event.sh:179-211`; current rows are Health/Ammo/Monster (READ). `selev` (`petslike_core.c:1674-1680`) selects pets and hero only; other cells open the entity context menu.
- F5: `possess_at_xelector` (`petslike_core.c:1949-1959`) is the only existing writer that sets possessed_id from none, via Enter (`KEY 13`) or the `possess` verb (`petslike_core.c:1715`).

## Negative control rules

- Every PASS needs the same row run with the one condition flipped (In OFF, no possession, or a non-doom book) showing NO change.
- A PASS needs an opened photo of the body moved, not only a changed state value.
