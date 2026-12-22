---
name: pchq-3d-board-driving
description: How to drive, measure and photograph the 3D board of any pc-hq window (Teario-Make, rpg-edit, a phone editor) with the ENGINE key file: which key changes which state value, the limits and traps found by real runs on 2026-11-19, and the vocabulary (xelector cursor vs possessed hero_01 vs the game's own sprite). Use BEFORE touching a 3D camera, possession, a floating or mis-facing piece, or the Teario 3D view.
---

# Driving a pc-hq 3D board (verified 2026-11-19 on the Teario-Make window; every row RAN unless it says READ)

> **OWNER RULE 2026-12-22 (do not repeat): never show a wall (or flat floor-texture) point of view as a test result.** A frame that is one wall or one texture filling the screen means the camera is INSIDE the geometry or too close: it is a FAILED SHOT, not evidence, and it must not go into a report, a message or a photo list. Before you photograph: put the camera where a player would stand (the possessed figure at eye height, or third person outside the walls with the level above the wall height), then check the frame has variety (frame_ascii_op COUNT: sky and floor and wall classes, no single class above about 60 percent) and only then open and present it. If the first framing is a wall, fix the camera first and say nothing about the wall shot.

Paths are from the house `44.xyz.01.00/`. Quote them (`&`, `@`). Companions: skills `rpg-space-board-driving` (launch / recover / board_ctl), BOOK `18.pc-hq/3D-CONTROLS-AND-VIEWS-REVIEW-STANDARD-2026-11-19.md` (the review standard) and `18.pc-hq/XELECTOR-ENTITY.md`, `INTENDED.md`. Ask the owner before driving a window he may be using.

## 1. Vocabulary (I conflated these for hours: do not)
| Name | What it is | Where |
|---|---|---|
| **the game's player** | the extruded RPG Maker sprite (a row of the play desk's `events.txt`); stands on the ground | `maps/<book>/play/events.txt`, written by `game_core` |
| **xelector** | the cursor; drawn as the CYAN cube; arrows move it, `z`/`x` change its LEVEL; with `possessed_id` set its cell IS that piece's cell | `pieces/xelector_01/state.txt` |
| **hero_01** | the engine hero piece; INVISIBLE while unpossessed (moving only it changed nothing, RAN); `game_core` does NOT drive it | `pieces/hero_01/state.txt` |
| **moon_01 / sun_01** | sky pieces; the pale cube floating in the sky IS the moon (RAN: move it, the cube vanishes, restore it, it returns) | `pieces/moon_01/state.txt` |
| **floor_z** | the ground layer (16); a piece at `pos_z = floor_z + 1` (17) is at HUD `z=1`; the launcher resets hero and xelector to it | `pieces/system/board_manifest.txt` |
HUD (top-left): `pos x,y` = the SELECTOR from bv_state (default = page centre, why a fresh Teario session says 10,6) and `z` = xelector pos_z - floor_z; NOT the xelector cell and NOT the hero; `poss hero_01` = what it possesses; `click` / `ray` = the last mouse pick.

## 2. The recipe: engine keys, measured

> **CORRECTION 2026-11-27 (D152): the camera keys are now Y U I O P**, not the digits: `y` first person (mode 1), `u` third person (2), `i` free roam (3), `o` bird's eye (4), `p` toggles 2D/3D (was `0`); the digits belong to the game (the rmmc hotbar). Release possession in rmmc is `l` (was `u`). Applies to every board EXCEPT `rta-board` and `vox-pchq`, whose own game keys use those letters and which keep the digits for now (see decision D152 and case `camera_keys`). Where this document says `1`, `2`, `3`, `4` or `0` for a camera, read the letter. Check a board's real keys in its `pieces/system/keybinds.pdl` (`KEY | pov_mode_*`).

> **OPEN 2026-12-01: the board's PNG dump is moving from `p` to the APOSTROPHE (`'`, keycode 39).** History: D152 made `p` the 2D/3D toggle, but `p` was also the house PNG dump, so one press dumped AND flipped the view. The owner chose `'` for the dump (the one free key with no other meaning; the apostrophe has two p's in it, which is how the team remembers the move). Status: `bv_menu_input.c` has the `key == 39` branch (uncommitted), but a test on 2026-12-01 showed `'` wrote no dump, and `p` still dumps through the shared khtpm window renderer (`khtpm_core_render.c`, `dump_frame_png()`), which every window shares. Until that is fixed, `p` both dumps and toggles on board windows. Always check `render_mode` in `bv_state.txt`, not the picture, to know which view you have.
- Session: `S=$(sed -n 's/^bv_session=//p' @.apps/<app>/board/state/ui.txt | head -1)`; state: `$S/pieces/system/bv_state.txt` (camera, render mode); piece state: `@.apps/<app>/<app>-pchq/pieces/<piece>/state.txt`.
- Send: `&.widgits/board-viewer/tools/+x/bv_keys.+x "$S" <text>` (one char = one key; `zzzzzzzzzzzzz` = 13 presses; no owner focus needed). Wait 2 s, read the state, THEN photograph (`&.widgits/_shared-lib/ops/+x/dump_frame_png_op.+x <window id> out.png`, find the window by size with `xwininfo -root -tree`) and open the PNG.
- Do NOT hand-edit `hero_01` / `xelector_01` state to move things: the HUD followed my edit but the drawn pieces did not reliably; use the keys (`z`/`x`) which the engine applies itself.
- Measured table (start from `f`, default mode 2, yaw 180, pitch 6, pan 0,10,0): `q` yaw -10, `e` yaw +10 | `c` cam_z_level +1, `v` -1 | `w` pan_z -1, `s` +1, `a` pan_x -1, `d` +1 | `r`/`t` pitch (see traps) | `1` mode 1 first person (pitch 6) | `2` mode 2 third person | `3` mode 3 (pitch -90, pan_y 17) | `4` mode 4 (pitch -90, pan 8,10) | `0` toggles 2D flat view (`render_mode` 0, `view_2d_style=tiles`) | `f` resets view | `z` xelector level down 1, `x` up 1 (13 `z` took pos_z 30 -> 17 and the cyan block dropped onto the ground) | `;` snap camera (can fly the camera far off: `f` brings it back).
- Order to recover a lost view: `f`, then `2`, then `8` (xelector to hero) if the cyan block is off.

## 3. Traps (each one found by a real run)
- **Pitch keys clamp to -80..-25** (`PITCH_MIN/MAX`, `bv_menu_input.c` line 59-60) but a fresh view and `f` set pitch +6: ANY `r` or `t` jumps the camera to -25 and `t` can never go back; only `f` restores the level, ground-hugging view. `t` after `r` stays at -25. (Controls row: DIFFERS from "pitch up/down as expected".)
- **Facing:** the default yaw 180 looks ACROSS a level that runs along x (first person shows only sky). `q` x9 (yaw 90) faces the goal end of a Teario level; `e` x9 (yaw 270) faces away. So the "facing" the owner sees on the minimap is the camera's yaw cone, not a hero heading.
- **Layer files are read again after input**, not by file write alone: my hand-written layers did not show in photos taken with no key presses after the write, and appeared after the owner pressed keys. The book load (`pc_generate_chunk`, `map:` mode) rewrites `board_full_z*.txt` from `map.txt`.
- The engine idles out after about 270 s with no frame request (not a crash): a frozen picture, next input respawns it.
- **Launch:** `sh @.apps/teario-make/button.sh run` through `cpu_gate`; a clean launch has a frame file within about 10 s (`ls $S/pieces/display/rgb_frame*.raw`). Do not set `default_render_mode=0` in the package `arrow_config.txt`: the session then rendered NO frame for 80 s. Never relaunch within minutes of the last launch.
- The Make popup moves between launches; the stamp bar fills only when a Make level is open (press `new level`, nav 5, by the window relay `KEY_PRESSED: 53` then `13`).
- A claim needs a CONTROL: restore the original state (byte compare) and repeat the same keys; I falsified three of my own claims this way on 2026-11-19 (see the Teario plan, "FALSIFICATION").
- Never use Python; scripts are not committed; this skill file and BOOK docs are the record.

## 4. Open (do not treat as known)
Which key reaches 2D "platform" play (none: platform mode is a GAME mode, not a camera); what raised the cursor to level 30; the pale cube above the ground (hero_01 placeholder? unproven); whether camera mode 3 / 4 photos were taken before the engine finished redrawing (5 s was too short once).

## 5. Update 2026-11-19 (late): the facing fix exists
`default_yaw=<0..359>` in a package's `pieces/system/arrow_config.txt` sets the yaw that camera modes 1 and 2 start at and `f` / the POV keys reset to (missing = 180, every other board unchanged; modes 3 and 4 keep 180). The Teario launcher sets it to 90, so a fresh first-person view looks along the level at the goal. Engine change in `bv_menu_input.c` and `bv_render_3d.c`, built with `scripts/build.sh` through `cpu_gate`; an OPEN board needs a NEW session (relaunch) to get the new binary. Proof recipe (RAN): fresh session -> key `1` gives yaw 90 -> `qq` then `f` gives 90; negative control: delete the line, `f` and `1` give 180, restore the line and byte-compare the file. The key is reread on every key press, so no relaunch is needed to toggle the config. Decision D96.

## 6. Photograph a played board: read this first (added 2026-12-01)
- **CORRECTION 2026-12-21:** the "relay keys `]` `[` `y`" in the next bullet are WINDOW-relay keys for the rmmc/rpg-edit editor window. For ANY board key (camera, possession, game verbs) the channel is `bv_keys` (section 2), which needs no window focus. `]`/`[` (`possess_next`/`possess_prev`) exist only in books whose `keybinds.pdl` binds them (rmmc); Doom/piececraft binds only Enter (13, `possess_commit`) and `9` (release). Tested on a live Doom window: `bv_keys S '\n'` possessed (none -> hero_01), `bv_keys S 'l'` moved the marine one cell. Always run a positive control (`e` then read `cam_yaw`) before claiming a key does nothing. Full recipe: `13.agent-coms/GROK/HOW-TO-DRIVE-A-BOARD-WINDOW-SELF-CONTAINED-FOR-GROK-2026-12-21.md`.
- The step-by-step recipe for a photo of a played board from the scratch copy on debil (nested display, open the board, relay keys `]` `[` `y`, the `board_ctl camset` camera, the stale-copy trap, the hand-edit ban) is in the book: `13.agent-coms/GROK/SKILL-BOARD-PHOTO-AND-DRIVING-FOR-GROK-2026-12-01.md`. It was run on 2026-12-01.
- `board_ctl camset <app> key=value` writes exact camera numbers. Use it instead of relative keys. A raised eye can still sit inside a solid block: place the camera outside the building in third person.
- Why this section exists: the 2026-12-01 session spent hours steering the camera with guessed keys before this tool was found. See `16.game/ELEVATOR-RIDE-SESSION-POSTMORTEM-WHY-IT-TOOK-SO-LONG-2026-12-01.md`.
- **Stale 3D picture (RAN 2026-12-01):** the 3D picture redraws only when `bv_screen_changed.txt` grows. A photo taken after a key without a bump can show the frame from one action earlier. Bump the file, wait, then check that `current_frame.txt` changed (`stat -c %Y`). The Doom muzzle, hit and death photos were all retaken this way.
- **Input needs In on and the relay armed.** A key sent while In is off does nothing on the board, so a "no effect" result proves nothing until In is on.
- **Small rig features are hard to read at the default camera.** A flash box or a flat death pose needs a close camera (`board_ctl camset`) and a zoomed crop; check the crop, not the full frame.
