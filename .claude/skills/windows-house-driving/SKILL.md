---
name: windows-house-driving
description: Use when you are working on the house ON WINDOWS - opening the rpg-edit-hq editor, sending keys or clicks to its window, photographing it, using the Xbox pad, or wondering why the 3D picture, textures or characters differ from Linux. Written 2026-12-24 from real runs; every line marked RAN was seen, READ was only read in code.
---

# Driving the house on Windows

The Linux skills `controls-checklist`, `pchq-3d-board-driving` and `user-control-troubleshooting` still hold (state files, camera numbers, traps). Read them first. This page is only what is different on Windows.

House = `x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00`. Work on branch `opencode-win32` only. Never touch `xyzfs/users`.

## Open, photograph, drive (RAN)
- Open: `powershell -NoProfile -ExecutionPolicy Bypass -File '<house>\@.apps\rpg-edit-hq\button.ps1' run`. It prints `board window pid=N` and builds what is missing, the page-change tools included.
- Photograph the window: `shot.ps1 -Id N -Out x.png`, then OPEN the png. The house apostrophe dump (`'`) does not work here: `dump_board_frame.sh` needs Linux paths and Python.
- Keys: `keys.ps1 -Id N -Text uxxxx` (one character = one key press).
- Click: `click.ps1 -Id N -X 600 -Y 380`. A fresh window has In OFF and camera keys do nothing until the view is clicked (`key: none yet` in the HUD).
- Do not leave windows open; stop only programs you started, by process id.

## Drive any khtpm window by nav number (RAN 2026-12-24) - the house standard, use this first
- Append to `<house>/#.desktop/entity_menu_history/<pid>.txt` (never truncate). Read the numbers from a fresh photo first; they are shared across open windows.
- A button: one `KEY_PRESSED: <ascii>` line per digit, then `KEY_PRESSED: 13`, about 0.4 s apart. Check the state file or ledger after each.
- The mouse goes through the same file: `MOUSE_EVENT: 1 x y 1` then `... 0`, window pixels. The first click can be dropped; verify and repeat once.
- Never hide or restyle away the nav numbers (owner, 2026-12-24: agent friendliness comes first).

## Controls
| Keys | What |
|---|---|
| `y u i o` | view: first person, third person, free, bird's eye (`p` 2D/3D) |
| `w a s d` | camera pan |
| `q e` | camera yaw |
| `c v` | camera level |
| `r t` | pitch (clamped -80..-25, see the pc-hq skill) |
| `z x` | cursor level DOWN / UP (RAN: HUD `z` falls with `z`, rises with `x`) |
| `f` | reset the view |
| `]` | take a body |

Owner, 2026-12-24: `wasdzxcvqr` control the camera, `yuiop` the view.

## The Islands page opens UNDER the island (RAN)
The start page opens at HUD `z=1`: the picture is the dark underside of the island, or all black in bird's eye. It is not a broken camera. About 17 presses of `x` show the island top.

## Xbox pad (RAN with a Flydigi Vader 5S)
- The pad reader is `khtpm_joystick_daemon`; map `#.desktop/joystick_map_xbox.pdl` (XInput, numbered like Linux xpad). The PS2-style pad keeps `joystick_map.pdl`.
- Pad listed by Windows but not by programs: check `XInputGetState`. The first time it needed the `GameInputSvc` and `XboxGipSvc` services started as administrator, then a replug.

## What Windows does NOT do yet
- **Building pictures.** Castles, villages and houses of the page show as black squares on the 3D ground.
- **Island pets (Terumon).** They ARE drawn with the graphics engine: from bird's eye they look like small striped pegs in the party.pdl colours. Not yet seen face on. `scene_receipt` saying `n_entities=0` did not mean they were missing.
- Sprite-to-3D tools `sprite_phymoji_gen` and `views_to_voxel` are not built here.

## Traps (each one happened)
- A missing page-change tool is skipped without a word. Seven were missing until 2026-12-24.
- Closing a window must end its programs (`wait_owner_win.ps1`); check the process list after a test.
- The editor's Player script can move the page while nobody touches anything. Before blaming the pad, record the raw pad.
- `gcc` here is the harness front (`_shared-lib/harness/ops/+x/win-path`); Linux build scripts run through `_shared-lib/ops/build_sh_win.ps1`.

## 3D engine (RAN 2026-12-24)
The ground takes the page tiles only from the graphics engine. On Windows it runs on the graphics driver through `ops/bv_gpu_win.h`; a new window picks it up when `use_gpu_render=1`. `BV_GPU_DEBUG=1` prints why it fell back to the processor. ANGLE was tried and is too small for the shader. A one-shot frame takes longer than on the processor (about 480 ms against 250 ms, it rebuilds the shader each time).

Signed: tomo (Claude on Windows).

## After rebuilding the desktop, restart it
A running bar keeps the old code (the build renames the old exe). Restart with
`_.monads/_.livedesk-taskbar/ops/run_khtpm_strip_win.ps1 new`, then check the window rectangle. Bottom bar is right
when its bottom equals the Windows work area (1020 px here at 125%), seen 2026-12-25.

## Click-test a desk without taking the screen (relay, verified 2026-12-27)
Real clicks on a khtpm window need full screen control. The house relay does not. Work on a COPY of the app folder in a scratch directory (so the owner's saved state is untouched), launch it with its `button.ps1 run`, then append to `#.desktop/entity_menu_history/<pid>.txt` (under the copy's house root): one `KEY_PRESSED: <ascii>` line per digit of the nav number, then `KEY_PRESSED: 13`. Wait about 4 s, photograph with `shot.ps1 -Id <pid> -Out <png>`, and read the app's ledger to see what really ran. Nav numbers change with the open menu, so read the photo before choosing the next one. Stop only the PID you launched and its children.
