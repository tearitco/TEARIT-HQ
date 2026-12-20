# WSL Linux Test Handoff (2026-12-06)

Purpose: resume/test the LyfeDesk + pc-hq x11-HQ board path on Linux (WSL2) vs Windows, so a new agent can pick up immediately.

## What the user asked for
- Install/resume WSL so we can test if LyfeDesk/pc-hq works better with WSL (Linux) or on Windows alone.
- User had run a previous WSL install script and then reset the machine; asked to see if install can be resumed first.
- Keep good in-house docs so a new agent can pick up immediately.

## Machine / WSL state (confirmed 2026-12-06)

- OS: Windows, workspace `C:\Users\jbro8\OneDrive\Desktop\github\TEARIT-HQ\.opencode\worktrees\win-runtime` (git worktree, branch `opencode-win32`, upstream `origin/opencode-win32`).
- WSL engine was already present: `wsl --status` => `Default Version: 2`.
- `wsl -l -v` initially reported **no installed distributions** (this was the "half done" state: engine present, no distro).
- Resumed/completed by installing a distro (no reboot required):
  - `wsl --install -d Ubuntu-24.04 --no-launch` (succeeded)
  - User then completed first-launch user creation manually: `wsl -d Ubuntu-24.04`
  - Distro: `Ubuntu-24.04`, WSL2, user `jbro8`, host `windell`, kernel `6.18.33.2-microsoft-standard-WSL2`.
  - User stated WSL password is `root` (local dev VM; recorded here only because user asked for handoff continuity).
- WSLg is present (`/mnt/wslg/` exists, `/tmp/.X11-unix/X0` exists). In non-login shells `DISPLAY` may be empty; use `export DISPLAY=:0` (X11) for GUI runs.

## Build deps installed in Ubuntu-24.04 (2026-12-06)

Installed via apt (noninteractive):
- `build-essential pkg-config`
- X11/libs used by taskbar/renderer builds: `libx11-dev libxft-dev libxext-dev libxrender-dev libxrandr-dev libxi-dev libxfixes-dev`
- fonts/rendering: `libfontconfig1-dev libfreetype-dev libcairo2-dev librsvg2-dev libpng-dev`
- `libssl-dev` (common dep)

If a build fails with a missing header/lib, install the missing `-dev` package and record it here.

## How to run LyfeDesk in WSL (Linux path)

Worktree is mounted in WSL at:
`/mnt/c/Users/jbro8/OneDrive/Desktop/github/TEARIT-HQ/.opencode/worktrees/win-runtime`

Taskbar ops dir (Linux scripts):
`x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00/_.monads/_.livedesk-taskbar/ops/`

Build + run (one at a time; do not spawn storms):
```bash
wsl -d Ubuntu-24.04 -- bash -lc 'export DISPLAY=:0; cd "/mnt/c/Users/jbro8/OneDrive/Desktop/github/TEARIT-HQ/.opencode/worktrees/win-runtime/x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00/_.monads/_.livedesk-taskbar/ops" && ./run_khtpm_strip.sh new'
```

Useful actions (see `run_khtpm_strip.sh`): `new` (build fresh, stop old, launch), `status`, `stop`.
The script uses pgrep/pkill and confirms real PIDs; it logs build errors to `ops/+x/build_error.log` when using the logged build path.

Important: Linux produces `.+x` binaries under `ops/+x/` (separate from Windows `.exe`). Do not commit generated binaries/runtime state.

## How to run LyfeDesk on Windows (comparison)

From `_.monads/_.livedesk-taskbar/ops/` in PowerShell:
```powershell
.\run_khtpm_strip_win.ps1 new    # rebuild + launch
.\run_khtpm_strip_win.ps1 boot   # launch only (no rebuild)
.\run_khtpm_strip_win.ps1 status
.\run_khtpm_strip_win.ps1 stop
```
Windows launch is detached via WMI `Win32_Process.Create` (survives parent exit). Renderer self-logs to `#.desktop/khtpm_strip_parser.log`.

Last confirmed Windows boot before this handoff (post-merge rebuild): `run_khtpm_strip_win.ps1 boot` reported PIDs `20832` (`khtpm_core_render.exe`) and `17368` (`khtpm_taskbar_manager_main.exe`) alive after 4s. A rebuild was required earlier because the Windows exe was stale after merge.

## Current git/worktree state (do not disturb unrelated work)

- Branch: `opencode-win32` (upstream `origin/opencode-win32`).
- Pushed: `de5055bca` (pc-hq board launch fix), `da2ccb1af` (board-viewer blank-board fix), `7644d79b3` (Windows xhtpm shell-action dispatch fix), `5e52a3116` (merge `origin/opencode` -> `opencode-win32` with Windows-safe `*.`->`_.` path renames, force-pushed with lease).
- Local only (NOT pushed): `b1ec27959` "fix: unblock Windows lyfedesk build after opencode merge" (6 source files). Confirm before pushing.
- Dirty/untracked local state includes modified `_.monads/_.livedesk-taskbar/ops/+x/khtpm_taskbar_manager_main.exe` and untracked build/runtime junk (`ops/+x/khtpm_core_render.exe`, `#.desktop/boot_timeline.txt`, `#.desktop/dock_stack/`, `#.desktop/khtpm_drop_zones/`, board-viewer sessions, various `ops/+x/*.exe`). Do not commit these.

## Known blockers / parity gaps (from checkpoint)

- End-to-end Windows proof still missing: clicking pc-hq `tb-in` has not been exercised (only engine-side key-13 injection verified); relay dispatch not re-proven after bad relay line / manager restart.
- `open_pchq_board.ps1` missing Linux STEP 6 session lifecycle (detect/reuse live board-viewer session, lock, start/reuse engine without visible consoles, wait for registration/canvas, reap stale renderer/projector/widget/session state). `open_pchq_board.sh` is the authoritative spec.
- Windows build/run path may be fragile: renderer was manually built with `-include win-compat/khtpm_win_compat_prelude.h`; confirm `build_khtpm_strip_win.ps1` passes equivalent flags.
- User-reported parity gap not located: "no book is showing \"?\" is missing (this was added in claude) etc" for top LyfeDesk taskbar. Current/claude `khtpm_strip_header.xhtpm` and `#.desktop/livedesk_taskbar.pdl` show no diff and no `?`/book cell; source unclear.
- Relay safety rule: never test relay codes with `Set-Content`; relay file is append-only (`4012`, then `5018` for `HQITEM:18` in last verified case). Re-read relay item index rather than assuming stable.
- Generated `.exe`/runtime session/state/history/ledger files must not be committed.

## WSL/Linux test log

### 2026-12-06 - setup
- Confirmed WSL engine present, no distro installed.
- Installed `Ubuntu-24.04` (WSL2). User completed first-launch account creation (`jbro8`).
- Installed Linux build deps (see list above).
- Next: build/run LyfeDesk in WSL (`run_khtpm_strip.sh new`) and compare behavior to Windows boot.

### 2026-12-06 - Linux build/run (WSL)

**CRLF gotcha (important):** The worktree is a Windows checkout; `*.sh` scripts had CRLF line endings, which makes Linux fail with `required file not found` / `set: Illegal option -`.
- Converted to LF (in-place) for: `_.monads/_.livedesk-taskbar/**/*.sh` and `&.widgits/_shared-lib/**/*.sh` (and `_shared-lib/ops/*.sh`).
- This dirties the worktree (line-ending-only changes). **Do not commit these blindly**; decide on a proper policy (`.gitattributes`/core.autocrlf) or reconvert as needed. Re-running on Windows is unaffected for PowerShell scripts; bash scripts on Linux need LF.

**Build:**
- `bash ./build_core_render.sh` succeeded (warnings only). Produced:
  - `ops/+x/khtpm_core_render.+x` (531376 bytes, Dec 6 04:47)
  - `ops/+x/khtpm_entity.+x` (122752 bytes)
- `khtpm_taskbar_manager_main.+x` was built earlier by `build_khtpm_strip.sh` (159208 bytes, Dec 6 04:43).
- `run_khtpm_strip.sh new` (full build) failed mid-way due to NTFS/chmod issue on `/mnt/c`: `chmod: changing permissions of '+x/sprite_phymoji_gen.+x': Operation not permitted` (and emoji atlas helpers missing from wsr-pal copy path: `WARN: +x/emoji_gen_atlas.+x missing ...`). Build stopped under `set -e` before launch. Log: `ops/+x/build_error.log`.

**Launch (worked):**
- Used launch-only path (skips rebuild): 
  - `wsl -d Ubuntu-24.04 -- bash -lc "export DISPLAY=:0; cd '/mnt/c/Users/jbro8/OneDrive/Desktop/github/TEARIT-HQ/.opencode/worktrees/win-runtime/x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00/_.monads/_.livedesk-taskbar/ops' && bash ./run_khtpm_strip.sh boot"`
- Result: `OK — khtpm running, PID(s): 4473 4468`
  - `4468` `khtpm_taskbar_manager_main.+x` (Ss)
  - `4473` `khtpm_core_render.+x` (Ds) - alive after 2s check
- Log (`#.desktop/khtpm_strip_parser.log`) showed non-fatal X error: `khtpm_entity_menu_render: events-hq: X error (non-fatal): BadMatch (invalid parameter attributes) (request 42.0)`

**Comparison vs Windows (so far):**
- Windows (earlier, post-rebuild): `run_khtpm_strip_win.ps1 boot` reported PIDs `20832 khtpm_core_render.exe` and `17368 khtpm_taskbar_manager_main.exe` alive after 4s. Before that rebuild, user reported "died immediately / not up to date".
- WSL/Linux: both processes alive under WSLg (`DISPLAY=:0`). Visual/functional parity not fully verified in this session (needs user eyeball confirmation: do bars appear, do buttons/interact work, does pc-hq board open?).
- Known WSL caveat: running from `/mnt/c` (NTFS) causes chmod permission errors in build scripts and may be slower; binaries run. Consider a Linux-native clone or build-copy later if this becomes painful.

**Not tested this session:**
- Clicking/interacting with taskbar items end-to-end in WSL.
- pc-hq board open/interact in WSL (`open_pchq_board.sh` is the authoritative Linux STEP 6 path).
- Whether the WSLg-rendered bars look/behave better than Windows build.

## Xephyr audit run (2026-12-06)

- Installed xserver-xephyr in Ubuntu.
- Started nested X server: export DISPLAY=:0; Xephyr :1 -screen 1600x900 -ac -resizeable >/tmp/xephyr.log 2>&1 & (Xephyr PID 4908 at time of launch).
- Launched LyfeDesk inside Xephyr: export DISPLAY=:1; bash ./run_khtpm_strip.sh boot from _.monads/_.livedesk-taskbar/ops/ (PIDs 4967/4962 at time of launch).
- Stop LyfeDesk: ash ./run_khtpm_strip.sh stop (in same ops dir). Stop Xephyr: kill 4908 (or pkill Xephyr after confirming it's the right one).
- This gives an auditable contained window (no mixing with Windows desktop/taskbar geometry).

### Xephyr audit snapshot
- Screenshot: /tmp/lyfedesk-xephyr-2026-12-06.png (captured from DISPLAY=:1 root window).
- xwininfo -tree -root (DISPLAY=:1, Xephyr 1600x900):
  -  x200002 1064x24+200+50 (top strip)
  -  x200005 1200x24+200+876 (bottom strip, bottom-aligned in Xephyr)
- Both windows: _NET_WM_WINDOW_TYPE_DOCK, no _NET_WM_STRUT_PARTIAL, states SKIP_TASKBAR|SKIP_PAGER, no WM_NAME/WM_CLASS.
- Observation: bars are not full-width and are x-offset (+200) in this Xephyr session; top bar is at y=50 (not y=0). This may relate to the user-reported "bottom tb open half in middle of my screen" on real display (geometry/anchoring issue). Needs confirmation against intended layout and against Windows.

### 2026-12-06 geom fix (WSL desktop)
- Symptom: bottom taskbar appeared "in middle"/behind Windows taskbar on WSLg desktop; top bar offset. Xephyr showed bars at x=200 due to config.
- Root causes: #.desktop/livedesk_taskbar.pdl had strip_x_offset=200, strip_y_offset=50. Dock bars were WM-managed (Mutter focus workaround) so WSLg/Weston repositioned bottom bar. No _NET_WM_STRUT_PARTIAL was set.
- Fixes (uncommitted in win-runtime): set strip offsets to 0/0 in #.desktop/livedesk_taskbar.pdl; in khtpm_core_render.c added strut partial/strut properties in pply_dock_window_hints(), used override-redirect for dock windows when WSL_DISTRO_NAME/WSL_INTEROP is set (keeps WM-managed on non-WSL), and added bottom margin 96px (g_win_y = sh - g_win_h - 96) so bar clears Windows taskbar.
- Verified on WSLg: top +0+0, bottom +8+1003/955 depending on margin; final running with 96px margin.

## Suggested next moves for next agent
1. **Confirm what the user sees now:** Linux LyfeDesk was launched in WSL (`run_khtpm_strip.sh boot`, PIDs 4473/4468 at time of launch). Ask if bars appeared and whether buttons/interact work better than Windows.
2. Stop Linux LyfeDesk when done: `wsl -d Ubuntu-24.04 -- bash -lc "cd '/mnt/c/Users/jbro8/OneDrive/Desktop/github/TEARIT-HQ/.opencode/worktrees/win-runtime/x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00/_.monads/_.livedesk-taskbar/ops' && bash ./run_khtpm_strip.sh stop"` (or `status`).
3. Compare against Windows `run_khtpm_strip_win.ps1 boot/new` behavior (same worktree). Note specific parity gaps.
4. For pc-hq board Linux-vs-Windows test: on Linux use `open_pchq_board.sh` (authoritative STEP 6 lifecycle); on Windows use `open_pchq_board.ps1` but expect missing STEP 6 lifecycle.
5. Resolve CRLF-for-WSL policy: either `.gitattributes` for `*.sh` LF, or a documented conversion step; avoid committing accidental line-ending churn.
6. Resolve `/mnt/c` chmod/build friction for full `build_khtpm_strip.sh` (or build key targets individually / use Linux-native clone).
7. If continuing Windows path: re-prove pc-hq interact by clicking `tb-in` / relay-launching, then port STEP 6 lifecycle into `open_pchq_board.ps1`.
8. Do not commit/push/merge without explicit user prompt; do not commit generated binaries/runtime state.
