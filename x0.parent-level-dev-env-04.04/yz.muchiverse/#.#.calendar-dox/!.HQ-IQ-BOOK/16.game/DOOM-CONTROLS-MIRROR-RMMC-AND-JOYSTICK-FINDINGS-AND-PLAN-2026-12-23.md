# Doom controls should mirror rmmc, and become joystick-ready: findings and plan (2026-12-23)

Owner 2026-12-23: "currently wasd moves player; i wanted arrows to move player; wasdqrtzx are for camera control like the right thumb on a joystick; we will map these to joystick and test them as well." Then: "in rmmc the controls are fine, you should mirror those; in Doom the cameras were hallucinated by Grok instead of mirroring rmmc. Think about those for now." STATUS: FINDINGS AND PLAN ONLY. Nothing below is built or adopted until the owner approves the key table in section 4.

## 1. The rule (the rmmc contract, READ from `@.apps/rmmc/rmmc-pchq/pieces/system/keybinds.pdl` and the engine `bv_menu_input.c`)
| Role | Keys | Where it lives |
|---|---|---|
| WALK (the left thumb) | the four ARROWS | game keys (GAMEKEY 1000-1003), forwarded to the game while it is possessed |
| CAMERA (the right thumb) | `q e` turn, `r t` tilt, `w a s d` pan, `c v` height, `f` reset, `z x` xelector level, `y u i o p` views | the ENGINE, never the game; the game must not use these letters |
| Game actions | `Space` jump, `b` mine, `g` place, digits = hotbar, `m` craft, `k` panel, Enter = take the helm, Esc release, Home spawn, `?` cheat sheet | GAMEKEY rows |
| A game action that wants a camera letter | SHIFT+letter (Shift+E inventory, Shift+R eat, Shift+Q sleep, Shift+F animal, Shift+T survival) | D232-D236 |
So the owner's "right thumb" set is exactly the engine camera set already; the design is right. The fault is that Doom does not follow it.

## 2. What Doom does today (RAN: read from the instance `keybinds.pdl` and the engine)
Doom verbs sit on LETTERS: `j` move N, `k` move S, `l` move E, `b` move W, `n` fire, **`q` turn left, `e` turn right** (the camera yaw keys), `Space` use (rmmc: jump), **`z` restart** (the xelector level key), `.` tick. The engine ALSO has a special case "Doom arrows are the walk" (`bv_menu_input.c` near line 782, 2026-12-22), so the arrows walk too. Two schemes coexist, and the letter scheme collides with the camera keys: `q e` mean "turn the facing" in the game and "turn the camera" in the engine; `z` restarts the game and lowers the xelector. The start camera was a high third-person overview in `camera.pdl` (fixed 2026-12-23, POV row). `w a s d` themselves pan the camera in the engine (measured: `w` moves cam_pan_z by -1), which in first person looks like the player moving: that is what the owner saw.

## 3. Plan: Doom mirrors rmmc (proposal)
- WALK = arrows only (forward/back/strafe, relative to the facing). Delete the letter walk rows `j k l b`.
- FACING = the camera yaw. In rmmc first person the camera yaw IS the facing; Doom (D270 free turn) should do the same: `q e` rotate the camera and the facing together; the game verbs `turn:L/R` and the `q`/`e` rows go away. Fire/use go along the facing.
- ACTIONS on the rmmc action keys: fire = `b` (rmmc "mine", the attack key), use (door, lift) = Enter (rmmc "use/helm"), jump = `Space` (rmmc jump; D273 obstacles), reload/weapon change = digits (the hotbar is the inventory, D275 add. 3), restart = not a key (the menu), tick = removed (Doom is real time in the plan).
- CAMERA keys untouched: `w a s d q e r t c v f z x y u i o p`.
- One generated cheat sheet (`?`) like rmmc (D236) so the table cannot drift again.
Design-choice test (five questions): one authority per fact (ONE action table, not a second scheme); modular (the same table for rmmc, Doom, planets); scalable (the tenth game copies the contract); long term (joystick, below); house shape (`keybinds.pdl` rows + a harness case that fails when a game binds a camera letter).

## 4. Decisions for the owner (nothing is built until these are answered)
1. Fire on `b` (rmmc mine/attack) and use on Enter: yes or another key?
2. Doom facing = camera yaw (q/e turn the camera), the separate turn verbs deleted: yes?
3. Keep the old letter keys `j k l n` as hidden aliases for one release, or delete now?

## 5. Joystick (the owner's next step; design)
Same contract, one action layer: an ACTION table (`walk_x`, `walk_y`, `look_x`, `look_y`, `jump`, `fire`, `use`, `slot_next`, `slot_prev`, `pause`) maps to key codes (the rows above) and a compiled C op reads the joystick (Linux evdev `/dev/input/js*`) and writes the SAME relay lines a key press writes (`KEY_PRESSED: <code>` to the window relay / `bv_keys` for the engine), so the game cannot tell a pad from a keyboard. Left stick = the four arrows with a dead zone, right stick = `q e` (x) and `r t` (y) held as repeats, `A`=Space, `X`/trigger=fire, `Y`=use, bumpers = hotbar left/right. Testing: a harness case feeds SYNTHETIC axis/button events (a recorded evdev file) to the op and expects the exact key lines, with a negative control (a dead-zone value produces nothing); a live check photographs the Doom window after a scripted stick sequence. Needs: no pad is assumed present on this machine; the op must run without one (reads a file).

## 6. Not verified
I did not drive the arrows in the live Doom window (it would append game ledger rows); the claim "arrows walk in Doom" is READ from the engine special case and the Doom tutorial text, not photographed in this session. The claim that Grok invented the Doom letter scheme is the owner's; the table shows the letters exist, not who wrote them.

## 7. LIVE DRIVE RESULTS (RAN 2026-12-23, owner: "drive it live, let's just try it")
Setup: the owner's Doom editor window, In ON, possessed the marine with `]` (it cycles imp1, imp2, then `rig:asa`: the marine is the THIRD press, not the first). Position measured by `doom_hangar_op <house> status` (the ledger replay), not by eye.
| Test | Result |
|---|---|
| `w` (engine key 119) | camera pan only: `cam_pan_z` -14 -> -15, marine unmoved; `s` put it back. WASD = camera, as designed. |
| Up arrow (engine 1002) with an imp on BOTH the north and south cell | no move, no ledger row, turn counter unchanged: a blocked move costs no turn. |
| Right arrow (engine 1001) | `IN | move | W`, marine (10,64) -> (9,64), turn 19 -> 20, the three monster phases ran after it. |
| Left arrow (engine 1000) | `IN | move | E`, back to (10,64), turn 21. |
| Arrow injected through the WINDOW relay (`KEY_PRESSED: 200/202/203`) | NOTHING: the window forwards keys to the engine only for real X key events while the window HAS FOCUS (`g_x11_window_focused`, khtpm_core_render.c ~13975); an injected relay line is not that. So the window-to-engine arrow path needs a real keypress (or a focused window) to test; the engine side is proven. |
FINDING A (sync, real): the arrow directions are relative to the marine's LEDGER FACING, which is independent of the camera yaw. In the live window the camera looked NORTH (cam_yaw 180) while Right moved WEST, i.e. the marine faced SOUTH (the facing had been flipped by `turn` calls, partly my own HUD-refresh calls). So on screen "Right" walked LEFT. The plan in section 3 (facing = camera yaw, arrows relative to the screen) is what fixes this; today the two can disagree by any multiple of 90 degrees.
FINDING B: `]` takes imps before the marine; a player expects the marine. A `[`/`]` cycle that starts on the player's own token (or a first-press rule "the possessable that the page marks as player") is needed for a stranger.
FINDING C: a driver that wants a HUD refresh must not call a game verb (`turn`) as a dummy action: it changes the game (my mistake today); the page-open hook (wishlist hud_at_page_open) is the right path.
RESTORE: the game was left in the post-drive state (turn 21, In ON, marine possessed, facing flipped) because the restore from the pre-session snapshot was blocked by the auto-mode classifier; the owner decides. Snapshots (outside the repo): the pre-session state checksum `fdc6de69fe56` and the pre-drive state `bcec03311797`.

## 8. DONE 2026-12-23 (owner: "b and enter can use/fire for now"; "hp food on screen always, for all engines, but only when possessing")
- KEYS (RAN, case `doom_keys_contract` 8/0 with a proven negative control): `b` = fire, Enter = use; the letter walk rows `j k l`, the turn rows `q e` and the restart row `z` are GONE from the Doom rows (`@.apps/doom/doom-pchq`, `piececraft-hq`, `doom4` keybinds and the editor runtime copy); `n` (fire) and Space (use) stay as hidden aliases for now; arrows stay the walk (engine special case, direction from the camera yaw: the arrow code already sends `DOOM_HANGAR:move:<step>:<look>` with `look` taken from `cam_yaw`, so my section 7 "Finding A" (arrows independent of the camera) was WRONG for the arrow path: the ledger facing is set from the camera on every step; what I saw was the camera handedness, still to be checked against the screen).
- HP / FOOD (D275): drawn by the ENGINE from `<root>/pieces/display/hud_lines.txt`, now ONLY while the xelector possesses something (every game, one rule). Every game gets its lines the same way: ship `@.apps/<book>/hud.pdl` (STAT rows plus `SOURCE | <state file>` rows) and the page-change hook `hud_op page <house> <book> <page>` (registered in the editor's page_hooks.pdl) writes THIS window's `board/state/hud_ui.txt` and `pieces/display/hud_lines.txt`. Doom is the first book; each other game (rmmc, planets, civ, Teario) needs its own `hud.pdl` and a refresh call from its driver: rows in the wishlist.
- OPEN: Grok's rmmc-style `doom_keys/keys.pdl` + `keylabels.pdl` draft (DELIVERY-2026-12-23) is not yet installed; Space = jump (D273), the camera-handedness check for the arrow direction, the joystick op.

## 9. Arrow direction versus the camera, worked from the renderer's own maths (2026-12-23, READ, not photographed)
`build_camera` (bv_render_3d.c ~3544) uses `right = normalize(cross(world_up, forward))` with `forward = (sin yaw, ., cos yaw)` in (x, z). At yaw 180 the forward is (0, ., -1), the engine's "north", and the cross gives right = (-1, 0, 0): numerically -x, which the arrow code names WEST (`Right` = `(look+3)&3`, comment "the camera's right, which is (south, -east)"). The arrow mapping and the camera's right vector therefore AGREE: the move follows the same vector the picture is built from. Whether the picture is a mirror of the minimap (x east, z south is a left-handed frame, and `cross(up, forward)` is the right vector of a LEFT-handed frame, so it is consistent) is not proven by a photograph here: the proof is one scripted walk with a before/after frame, to be done in the film. Consequence: section 7 Finding A is retracted (the arrow direction is not independent of the camera); what stays true from section 7 is Finding B (`]` order) and Finding C (no dummy game verbs for HUD refresh; the page hook now does it).

## 10. "Arrow keys did not move" and the third-person camera: what was found (2026-12-23)
- **The walk works.** Arrows reach `DOOM_HANGAR:move:<step>:<look>` and the game moves (RAN: up went east, down went back west, via the engine relay codes 1002 and 1003). Arrows are camera relative: at yaw 90 the RIGHT arrow means "strafe north". My first test pressed right while an imp stood on the cell north of the marine, so it was refused and I wrongly read "dead". Test a direction that is free.
- **Why it still looked dead to the owner:** the marine row was hard coded `rig:asa 0 2 0` (always facing south, always idle), so a step teleported the marine with no turn and no walk. Now `hangar_events_op` writes the facing and a walk pose with a stamp (case `doom_walk_pose` 9/0, negative control included).
- **Possession must be on.** A freshly opened window can have `possessed_id=none` and no third-person config (the page camera hook had not run); then arrows move the xelector cursor and `w a s d` slide the camera ("the camera moved independent of the player"). Check `possessed_id` before debugging the keys.
- **Third person while possessing:** `look_orbit=1` turns `a d w s` into the look stick (orbit and tilt). Built and compiled; live proof pending.
- **How to open the book without hand-driving:** `@.apps/doom/tests/doom-open-drive.pdl` (see the lyfedesk-taskbar-driving skill, section 8).
- **doom4:** `@.apps/doom4` is the Doom lessons and tutorial app; its `harness.pdl` points at book Doom, page E1M1 Hangar. One game.
- **Third person under the floor (RAN 2026-12-23):** see the `pchq-3d-board-driving` skill section 7: the eye follows the cursor height, so Doom now sets `XLEVEL | 1` and `TP | tp_height | 4.0` in `camera.pdl`. Photographed: the marine from behind in the real hangar, imps beside him, above the floor.
- **Look keys proven (third person, mode 2):** `a`/`d` orbit the view (yaw 90 to 100 and back), `w`/`s` tilt by 10 degrees from the page pitch, the pan offsets stay 0 (the camera stays on the marine). Opened by `doom-open-drive.pdl` (17/0 on a fresh window).
- **Triangles vs voxels:** NOT switched. The marine and imps are six-box rigs, the demon a baked voxel clip; the engine has one static triangle mesh per page only (see the monster render levels doc, section 6).

## 11. Camera lessons from the 2026-12-23 films (owner)
- The marine floated in the stamps film and in the first-person/top-down film: the view was raised with the cursor level, which also moved the possessed marine (cursor = his cell). Raise the camera with camera levels, tp_height and pitch only, keep HUD z=1.
- The camera must follow the LEDGER marine by possession, never a cursor cell set by a director tool.
- The first-person of the older film was a raised, tilted camera (gun in the sky, bolt on the floor): not first person.
- Wanted next (owner): a visible FACE (eyes), the pistol arm held OUT while idle and walking, shots only along the facing, arrow = face that way and walk.
- Triangles: the engine has ONE static triangle mesh per page; animated triangle creatures are not built (D276).

- 2026-12-23 incident: clicking the 3D map of the LIVE hangar window fired four shots and the marine (HP 5) died in the live ledger; see skill pchq-3d-board-driving section 9. Mouse clicks on the canvas are look gestures only when the marine is possessed AND no stamp is armed; the fire comes through a different path.
