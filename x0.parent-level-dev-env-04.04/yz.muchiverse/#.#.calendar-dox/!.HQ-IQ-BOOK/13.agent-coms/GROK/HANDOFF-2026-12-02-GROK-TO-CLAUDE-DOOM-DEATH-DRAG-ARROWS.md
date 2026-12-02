# Handoff 2026-12-02: Grok to Claude (Doom on the rpg-edit board)

Grok stopped here. Quota was running out and a turn was killed. No compile was running at the stop. Do not start a renderer build, an engine, or ffmpeg until the machine is cool. `cpu_gate` refused the drag-look renderer twice (83% then 95% busy, limit 70%).

Live window is the rpg-edit board, session `&.widgits/board-viewer/pieces/sessions/1796192989-3574127`, window `0xe00003`. The 3D daemon in the pid file was `3967284`. Piececraft's engine (session `1796126615-182618`, pid `182618` / `280356`) was not touched. Do not `pkill -f prisc`. Do not press `f`, `r`, `t`, or `z` as camera keys. `z` is Doom restart while possessed.

The live checkout is branch `claude`. These edits were made there and committed on `grok` by copying the source files into `.kilo/worktrees/grok`. Do not commit them again onto `claude`.

## What the owner can do

- Arrows walk. Up and down are forward and back. Left and right strafe. Q and E turn the camera. The bottom bar changes the gun. Slots 6 and 7 are bare fists (`fist_l`, `fist_r`), damage 2, no ammo. Scratch proof was imp 30 to 28 to 26. The live imp was not punched.
- Walls, shots, and enemy steps collide in `doom_hangar_op.c`. The camera can still pass through a drawn rig. A shot does not break a brick. The yellow mark is one frozen tracer for the last shot, not a flying bullet.
- Death no longer opens the title desk. `died()` in `piececraft-hq/ops/doom_event.sh` turns play mode off and writes a **YOU DIED** panel plus a **Reset** button (centre popup and the bottom bar). Reset and Z call `restart_game`, which starts E1M1 and puts the pistol bar back. The red words use the class `ph-red`, which this window already had. The solid red fill is `.doom-dead` in `rpg-edit-hq/board/pchq-board.css`. That stylesheet was read when the window opened, so the fill shows the next time the board window starts.
- The ? tab rows were refreshed in `board/state/pal.txt` (runtime, not committed). Click a row to print the key note from `doom_tutorial_op`.

## Observed when the arrow question was cut off

Read at that moment, not a guess:

- `play_state.txt`: `status=dead`, cell `6,10`, `facing=N`. An earlier restart in this session had put them alive at `9,66` hp 100. They died again after that. Do not treat them as alive.
- Camera: `camera_mode=1`, `cam_yaw=130`, `cam_pitch=6`.
- Xelector: `pos_x=7`, `pos_y=13`, `possessed_id=rig:bolt`. The view anchor is not the body cell.

## Arrow keys vs facing (fixed 2026-12-02, after the first handoff)

Up walks the nearest cardinal of `cam_yaw`, using the same forward as `build_camera`: sin(yaw) is east, cos(yaw) is south. Down walks the opposite way. Right walks camera-right `(south, -east)`. Left walks the opposite of that. The key sends `DOOM_HANGAR:move:STEP:LOOK`. The ledger row is `IN | move | STEP | LOOK` when the look differs from the step, and the old `IN | move | STEP` row still faces the step. A strafe or a step back keeps the look cardinal, so the body stops turning to the strafe. `build_camera` was not edited. The session `bv_menu_input` binary has to be replaced for the open window to send the new verb. The shell and the op pick it up without a window restart.

## Arrow keys vs facing (the first reading, before the fix)

The owner asked for a write-up and a fix. The fix was not written. The running session binary `ops/+x/bv_menu_input.+x` (mtime 2026-12-02 00:46) contains `DOOM_HANGAR:move:%c`.

What the source does, in `bv_menu_input.c` after the existing mode 1/2 yaw snap (do not edit that math):

- Up is raw `(dx,dy)=(0,-1)`. The snap rotates by `theta = -(cam_yaw-180)` and keeps one cardinal. `+x` is sent as E, `-x` as W, `+y` as S, `-y` as N.
- That matches the camera forward in `build_camera`: `forward.x = cos(pitch)*sin(yaw)`, `forward.z = cos(pitch)*cos(yaw)`. World Z is map y. `+Z` is south. At yaw 180 the view looks north and up sends N. At yaw 90 up sends E. At the observed yaw 130 the bigger axis is east (`sin(130)≈0.77`, `cos(130)≈-0.64` so a smaller north component). Up would send E.

Why it feels wrong: there are two facings. Q and E change only `cam_yaw`. The ledger `facing` is what a shot and a punch use. A move sets `w->facing = in.dir` in `doom_hangar_op.c`, so a strafe turns the body to the strafe. At the reading, the body faced N while the camera looked mostly east, and the camera sat on cell 7,13 while the body was on 6,10.

Next fix, only this: for Doom, take the cardinal from that same forward (do not change `build_camera`), send up along it and back opposite, and send left and right along the camera right. Set the ledger facing from the look when the key is up or down, and do not replace facing on a strafe. Then install `bv_menu_input` into this session only.

## Drag look (source only)

`bv_fp_drag_look_at` in `bv_render_3d.c` writes `cam_yaw` and `cam_pitch` from a button-1 drag while `possessed_id` is set. About 0.15 degrees per pixel. Pitch is clamped to -80..40 so a drag does not snap the owner's pitch of 6 into the key clamp (-80..-25). The house source has it. The live daemon does not. `cpu_gate` refused the build. Teropoly and rmmc on this same board get it when that binary is installed. Do not copy it onto the piececraft session.

## Do not claim

The bullet does not fly. Brick damage is not built. The annex is not a maze. Drag-look is not on the open window. The death panel was not photographed. Arrow-follow-facing is not fixed.

## Dirty files left in the claude checkout that this commit did not take

`doom_page_op.c`, `doom/state.pdl`, `doom/verbs.pdl`, and `doom/events/{restart,turn_l,turn_r,use}/` were already dirty beside this work. They were not part of the files Grok is sure it authored, so they stayed unstaged. Look before sweeping them.
