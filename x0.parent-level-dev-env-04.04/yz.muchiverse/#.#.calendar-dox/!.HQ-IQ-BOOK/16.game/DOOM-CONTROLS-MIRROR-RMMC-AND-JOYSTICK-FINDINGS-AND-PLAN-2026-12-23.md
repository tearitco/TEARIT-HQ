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
