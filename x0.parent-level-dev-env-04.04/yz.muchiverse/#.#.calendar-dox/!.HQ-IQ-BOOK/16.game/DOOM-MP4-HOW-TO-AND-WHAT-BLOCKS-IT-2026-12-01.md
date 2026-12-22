# Doom MP4: how to make it, and what blocks it (2026-12-01)

> **NOTE 2026-12-21:** the window relay (`entity_menu_history/<pid>.txt`) reaches the 3D engine only while the window counts as focused; GAME and CAMERA keys are sent reliably with `bv_keys` (the engine key file, no focus needed). Where this page drives game keys by `relay_drive` or `KEY_PRESSED`, that worked only on a focused window. See HQ `13.agent-coms/GROK/HOW-TO-DRIVE-A-BOARD-WINDOW-SELF-CONTAINED-FOR-GROK-2026-12-21.md`.

Status: NO mp4 exists. No Doom frame has been captured in a live or scratch window. Labels: RAN, READ, NOT.

## Why no mp4 yet
An mp4 is only honest if its frames are real window dumps of the Doom board running (the house standard, `WHAT-TO-LOOK-FOR-ACCEPTANCE-COMPENDIUM`). Three blockers, each READ or RAN:
1. **Launch on this laptop is unsafe.** `@.apps/piececraft-hq/open_pchq_board.sh` matches running boards by data path (board_pids, same_instance; lines ~258-268), so a scratch launch can match and terminate the owner's live board. `button.sh kill|k|stop` (lines ~558-576) runs unscoped `pkill -f` on `system/renderer`, `system/prisc+x` and similar, which hits every house's processes. READ, not run.
2. **The Doom start writes live state.** `@.apps/doom/open.sh` and `piececraft-hq/ops/doom_event.sh start_game` write world and state files. Use `doom_start_op` (commit 9fb444ea7) only in a scratch copy.
3. **Debil has no virtual display.** Debil (`debil@10.0.0.16`) has ffmpeg (`~/bin/ffmpeg`, static) and X socket files, but no running X server and no Xvfb. Debil's account has no sudo, so the owner must install Xvfb once. RAN: `which Xvfb xvfb-run` printed nothing.

## How to make the mp4 (once the blockers are cleared)
A. **Debil, after the owner installs Xvfb** (`sudo apt install xvfb`, owner runs it with su):
   1. Copy the house to `~/doom-scratch/` on debil (not `xyzfs`, not `.git`). Use a `PCHQ_PKG` name that is unique to scratch.
   2. Start a display: `Xvfb :99 -screen 0 1280x800x24 &` (log the pid; kill it by exact pid when done).
   3. Launch the scratch board with `DISPLAY=:99`, through the start op `doom_start_op start <desk>`, not `open.sh`.
   4. Drive by the window relay file `#.desktop/entity_menu_history/<pid>.txt` (append only), not xdotool.
   5. Dump each step with `dump_frame_png_op <window id> step-NN.png` and OPEN every PNG before you describe it.
   6. Encode: `~/bin/ffmpeg -framerate 2 -i step-%02d.png -c:v libx264 -pix_fmt yuv420p doom.mp4` (or use the presentation pipeline in `!.PRESENTATIONS-THE-ONE-PLACE-STYLE-TOOLS-AND-HOW-TO-2026-11-18.md`).
   7. Kill the Xvfb and any board you launched, by exact pid.
B. **Laptop, only after the scoped-kill fix and the owner's OK to open a window:** same steps, with `DISPLAY` of a second Xvfb, never the owner's desktop.

## What is NOT done
- Goals 1 to 4 (hangar in the main view, one arrow key changes the picture, New Game, shoot a hit) are not proven.
- The HUD `pos` source (31,27,-16 vs selector 9,66) is not traced.
- The overlay daemon acks without writing `rgb_frame_3d_overlay.raw`: cause not found.
- The mp4 is not made.

## Decisions for the owner
1. Install Xvfb on debil (one `sudo` command).
2. Approve a scoped kill in `button.sh` (we will not edit the shared tool without you).
