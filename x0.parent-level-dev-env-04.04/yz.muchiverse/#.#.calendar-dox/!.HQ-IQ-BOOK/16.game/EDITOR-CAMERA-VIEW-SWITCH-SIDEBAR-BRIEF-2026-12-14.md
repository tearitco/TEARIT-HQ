# Brief: a camera-view switch in the editor's side bar (2026-12-14)

Owner: "I should have a switch for camera angles, in the left or right side bar, not something useless while we debug (where pal chat was supposed to be swapped for), and let me switch to a view that shows the many planets."

## Built and verified (commit e5028ede6)
- `@.apps/0_the_title_screen/camera_views.pdl`: VIEW rows (follow, globe, orbit, system, system_sun, system_frost) with page, eye and at points.
- `ops/cam_view_op.c`: `cam_view_op list <views.pdl>` and `cam_view_op apply <views.pdl> <name> <cam_look.txt>` (prints `PAGE <page>`; `follow` clears the pin). Case `cam_view` 15/15.
- Proven by hand on the live window: apply `system` to `@.apps/rpg-edit-hq/rpg-edit-hq-pchq/pieces/system/cam_look.txt`, then `sh @.apps/piececraft-hq/ops/pchq_board_action.sh <bv_session> desk system`: the window shows five bodies.

## The trap that cost the owner his controls
`cam_look.txt` `look_on=1` PINS the camera: arrows and the camera keys do nothing. The switch must always offer `follow` first and show which view is pinned.

## To build (a worker drafts, the lead judges; scratch copy first, the live window is the owner's)
1. A new bar mode `cams` for the left or right bar (`@.apps/rpg-edit-hq/layout.pdl` LAYOUT rows; the right bar already takes the modes hai | edit | network | none; `ops/pal_side.c` is the switch op and writes `board/state/sides.txt` and `pal.txt`; the window binds them in `rpg-edit-hq.xhtpm`). One button per VIEW row, labelled from the file's last column, the current one marked.
2. A button runs: `cam_view_op apply` on the live cam_look.txt, then (when the printed PAGE is not `-` and differs from the open page) `pchq_board_action.sh <session> desk <page>`, then a redraw nudge (grow `bv_screen_changed.txt`, see skill pchq-3d-board-driving).
3. Rules: harness case beside it (the bar lists exactly the VIEW rows; pressing a row writes the expected cam_look.txt; a removed row disappears: mutation); record the owner's layout and camera first and restore them after tests; never relaunch the window within minutes of its last launch; shared khtpm renderer code stays untouched (see the khtpm shared layout caution); heavy work through cpu_gate; the owner's window is photographed with `dump_frame_png_op` after `BOARD_CTL_SIZE=1844x925`.
4. Acceptance: a photo of the real window with the bar visible, a photo after pressing `system`, a photo after pressing `follow`, and the arrows moving the cursor again.

## Known limits seen today
Engine distance fog (hq_ui.pdl view_fog_start 18 / end 48, owner's file) and a shape cull make bodies 350+ cells away vanish; the engine page cap is 512 cells wide; `board_ctl` needs `BOARD_CTL_SIZE=1844x925` to find the window; the engine drops fast repeated keys (10 arrows arrive, 100 do not).
