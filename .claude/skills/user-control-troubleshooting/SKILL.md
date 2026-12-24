---
name: user-control-troubleshooting
description: Use WHENEVER the owner says his controls are messed up (nobody possessed, arrows do nothing, wrong first-person view, a gun instead of hands, the joystick moves the camera). The reproduce-in-his-state routine, the state files and keys to read, the acceptance matrix, the traps found 2026-12-24, and the cleanup. Keep using it until every row of the matrix passes on a NEW window.
---

# Troubleshooting the owner's controls (written 2026-12-24 from the huum controls regression; every fact below was RAN or READ that day)

Owner rule: **test and fix proactively before he tests; verify the OUTCOME in his state, never the mechanism** (AGENTS.md "Test the OUTCOME ..."). Companion skills: `controls-checklist` (the 93 checks and the gate op), `pchq-3d-board-driving`, `board-fast-driving`.

## 1. Reproduce in HIS state (do this before any theory)
1. Which window? `#.desktop/livedesk_hq_windows_<pid>.txt` rows `win=<id>|pid=<pid>|title=rpg-edit-hq board`; its package = `PCHQ_PKG` in `/proc/<pid>/environ` (default `@.apps/rpg-edit-hq/rpg-edit-hq-pchq`, extra windows `.../instances/<id>`); the engine session = `bv_session=` in `<pkg>/board/state/ui.txt` (the default window: `@.apps/rpg-edit-hq/board/state/ui.txt`). The HUD line `pid N` is the ENGINE pid.
2. State to read (read-only): `<pkg>/pieces/xelector_01/state.txt` (`possessed_id`, `last_possessed_id`, `pos_x/y`), `<session>/pieces/system/bv_state.txt` (`camera_mode` 1 first / 2 third / 3 free / 4 bird, `render_mode`), `<session>/pieces/display/scene_report.txt` (events read, boxes, geometry), `<pkg>/pieces/system/arrow_config.txt`, the window relay `#.desktop/entity_menu_history/<window pid>.txt` (what keys really arrived), `play_state.txt` of the desk.
3. A fix in the ENGINE (`bv_render_3d`, `bv_menu_input`) reaches only a NEW window (a window copies the binaries at launch). Check the binary is newer than its source first (case `board_input_fresh`).
4. Photograph: `dump_frame_png_op.+x <win id> out.png` (the window as he sees it, with the HUD) and OPEN it. `board_shot_op ... now` forces a fresh frame. A wall, fog or sky frame is a FAILED shot, not evidence.

## 2. Drive it like him
Real keys through the relay file (append-only), In: ON: `KEY_PRESSED: <decimal>` (arrows 200-203, `]`=93, `[`=91, `y`=121, `u`=117, `i`=105, `o`=111, ESC=27). `bv_keys.+x <session> <text>` writes the ENGINE key file: it proves the engine, not his path, and a stray key can open a top-bar menu (a page dropdown opened on the owner's window on 2026-12-24: close it with `KEY_PRESSED: 27` on the relay, then re-dump and look). Never click a live game canvas. Scratch windows only for risky tests, and CLOSE them (window pid and its engine pid, exact pids) when done.

## 3. The acceptance matrix (all rows must pass on a NEW window, each a photo or a harness case)
| # | Check | Status 2026-12-24 |
|---|---|---|
| 1 | a new window opens CONTROLLING the player; the HUD `poss <name>` names who | PASS 2026-12-24 (auto_possess, engine patch, a new window showed `poss rig:asa`) |
| 2 | arrows move that person (keyboard) | PASS with In: ON (play.txt MOVE rows; judge by the ledger, not the cursor file); In: off = dead; `huum_enter` engages In only if off (on to no-op seen, off to on NOT seen) |
| 3 | the pad's left stick does the same as the arrows | not re-tested |
| 4 | first person shows HUMAN hands, no gun, when no weapon is chosen | PARTIAL: no gun (item=hand), but a blocky voxel arm with a teal cube, not a human hand |
| 5 | third person, free roam, bird's eye all show the possessed person | not re-tested |
| 6 | the hotbar shows the book's items, not Doom ammo | FAIL (pistol22, 22 ammo, KEYS) |
| 7 | `]` and `[` cycle the residents and the HUD names the one possessed | `]` works (took rig:asa), `[` not tested |
Update this table in the same commit as any control fix.

## 4. Traps found
- Possession in a page-bound window comes from the page's `xelector_01` row glyph (`load_xelector`, `page_row_meta`), NOT from `xelector_01/state.txt` alone: the state file said `rig:asa` while the HUD said nobody.
- huum plays the Doom RULES (`rules = doom`), so Doom's inventory feed leaks into the hotbar and the first-person view model draws the selected item's GUN row.
- `board_shot_op shot x y yaw pitch pan_x pan_y pan_z level`: on the huum island level -5 puts the eye about 2 m up; negative pitch looks DOWN in mode 3; levels -6 to -4 can be inside the ground; the HUD `pos` shows the cursor cell, not the eye.
- Several extra windows pile up: the owner wants ONE window of the book in use; close mine.

## 5. When it is sorted
Write what changed into the huum plan doc (`16.game/HUUM-HOUSE-SYSTEMS-...-PLAN-2026-12-24.md`) section 3, run `controls_check_op ... gate`, keep the matrix above current, and only then say "works".

## 6. Learned 2026-12-24 (night)
- **A relay letter key is not a real key.** `KEY_PRESSED: 117` reaches the engine only when Interact is armed AND the X window has focus (`g_x11_window_focused`, set by a real X KeyPress; only Esc forces it). `bv_keys` writes the ENGINE file and skips both gates. So a relay test of y/u/i/o can fail while the owner's real keys work: use `bv_keys` to prove the engine and say so; arrows and digits do pass through the relay.
- **Judge a Doom-path body by the ledger.** A `rig:` token in a doom-rules book moves through `DOOM_HANGAR:move` rows (`play.txt`, `play_state.txt`, `events.txt`), never the xelector cursor file.
- **One verb drops you in:** `PCHQ_PKG=<window package> sh @.apps/piececraft-hq/ops/doom_event.sh huum_enter` (archive play ledger, START row, project, events, bodies, held=hand, In on if off, first person). Possession itself is the page's `auto_possess=` line.

## 7. Added late 2026-12-24
Never test in the window the owner is using: open a NEW one, close yours by exact pid (window and the engine pid shown as `pid N` in the HUD). A hook's page argument is the label ("Interior"). The default package keeps `board/state/ui.txt` beside it. First person must sit at the body's eye: the camera anchor follows the same sunk-column lift as the body (`event_lift=2` only). Full wisdom: book `16.game/CLAUDE-LEARNINGS-WISDOM-HUUM-CONTROLS-NIGHT-2026-12-24.md` (copy in XO dec-24).

## 8. Pitfall to guard: the camera after the first STEP (2026-12-24)
Test the camera STANDING, then after 3 arrow steps, a turn and a page change, and read `eye=` in `pieces/display/scene_report.txt`: a huge y means a walk clock stamp was read as a level (HOUSE_CODE_PITFALLS.md, "First-person camera floating..."). The owner found it before I did because I only photographed a standing body.

## 9. Added 2026-12-24 (very late): see the keys, announce the script, test alpha and beta
- **See what the engine got:** the HUD key line (`key 'a' (97) -> action [age s]`, file `<session>/pieces/display/last_key.txt`). No line or a stale age = the key never arrived (a focused text field, In: off, window focus). The relay history (`#.desktop/entity_menu_history/<pid>.txt`) holds injected keys only, never the owner's real keyboard.
- **Announce a driving script on the HUD:** `&.widgits/board-viewer/tools/+x/banner_op.+x <session> "name: step N of M"` at each step and `... "name: script done"` at the end (shown 300 s). The owner is watching the window while you drive a new one: do it every time.
- **FPS keys:** arrows move, q e a d turn, w s r t tilt. If w a s d pan the eye instead, `look_orbit` did not reach the engine: `page_look_orbit()` reads it from the page camera.pdl; check `cam_pan_x` and `eye=` after a key.
- **Alpha/beta:** open a NEW window, `CONFIRM_START_MAP:huum`, then `CONFIRM_SET_DESK:interior_alpha` (or `_beta`); the HUD shows `huum:interior_alpha`. Known gap: the beta arrival was not auto-possessed in one run.
- **2026-12-24 (arms):** a hand-shaped picture at the bottom of the first-person view is not proof the rig arms work: change the pose and see whether the PICTURE changes (it did not). **Per-desk state:** anything remembered "once per window" must include the desk in its key (auto-possess did not re-arm alpha to beta).
