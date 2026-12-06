# Windows status, and a note to the Windows agent (2026-12-06)

Written by the Claude agent after logging into the Windows machine over ssh and running the merged `claude` branch there.
Labels: **RAN** = done and seen today. **READ** = read in a file or command output today. **NOT SEEN** = not verified. Nothing here is a claim about a window I did not photograph.

## 1. Where Windows LyfeDesk really runs (READ)

| Fact | Value |
|---|---|
| Machine | `windell` (Windows 11, 10.0.0.16 at the time; the same address has also been the Linux box `debil`, so check `ver` first) |
| Checkout | `C:\Users\jbro8\OneDrive\Desktop\github\TEARIT-HQ` (branch `kilo`, 2026-10-01, stale: 3562 commits behind `claude`) |
| What actually runs | the worktree `.opencode\worktrees\win-runtime`, branch `opencode-win32`, inside **WSL2 Ubuntu-24.04 with WSLg** (`DISPLAY=:0`, Weston). The binaries are the LINUX `+x/` ones, built in WSL, living on the Windows drive (`/mnt/c/...`). It is NOT the native `.exe` path that `WIN-PORT-NOTES.txt` and `WINDOWS-TASKBAR-PORT.md` describe. |
| Was `claude` merged? | Only up to `fd0819804` (merged 2026-12-06 08:44); `claude` had moved 39 commits since. That is why it "did not seem merged". |
| Now | branch `claude-into-win32-2026-12-06` in that worktree, commit `9ad97d319`, 0 commits behind `origin/claude` (`f546ee5f3`). One conflict, in `khtpm_core_render.c` `layout_dock_bar`: kept the Windows 96 px bottom-bar margin and claude's flex width. `opencode-win32` itself was NOT touched. |

## 2. What I ran and saw (RAN)

1. `git fetch` + merge as above.
2. `build_khtpm_strip.sh` in WSL: `khtpm_core_render.+x` compiled (`OK`), the manager and entity were "up to date by hash".
3. Stopped the old manager and header renderer by exact pid; started the manager and then the header renderer through `&.widgits/_shared-lib/kh_spawn.sh` (registered, owner = the manager).
4. Photographed both bars with `dump_frame_png_op.+x`: the top bar (1306x29) shows `net`, `?`, a CPU cell that wraps (pid over `%`); the bottom bar (1904x29) draws with the orange frame, empty (nothing open).

## 3. The gaps, in the order they bite (each one observed)

1. **CRLF shell scripts.** `core.autocrlf=true` and no `.gitattributes`: all 23 `.sh` in `_.livedesk-taskbar/ops` (5,100 tracked `.sh` overall) are CRLF, so `sh` dies with `set: Illegal option -` on `set -e\r`. Every Linux script is unusable until fixed. I converted the tracked `.sh` in this worktree to LF to get a build. **Fix (done on `claude`):** a root `.gitattributes` forces LF for `.sh .xhtpm .css` (the types that are 100% LF in the repo; `.pal` 4, `.pdl` 7 and `.chtpm` 36 tracked files still hold CR and are NOT forced yet). **Your step:** `git config core.autocrlf input`, merge this, then `git add --renormalize .` is NOT needed on the Linux side (the blobs are already LF); just re-checkout or `sed -i 's/\r$//'` the scripts.
2. **WSL git cannot read this worktree.** Its `.git` file holds `gitdir: C:/Users/...`, so `git` inside WSL says "not a git repository". Use Windows git (PowerShell) for git, WSL only for build and run. A worktree created from inside WSL would not have this problem.
3. **`chmod` on `/mnt/c` is refused** ("Operation not permitted"). `build_khtpm_strip.sh` runs `chmod` on `sprite_phymoji_gen.+x` under `set -e`, so the script exits 1 AFTER the renderer built, and leaves `+x/.build_failed.txt` (a lying marker). **Fix options:** mount with metadata (`/etc/wsl.conf`: `[automount] options="metadata,umask=022"`, then `wsl --shutdown`), or build from a clone on the WSL ext4 disk (`~/`), or make the script tolerate `chmod` failure.
4. **Missing helpers:** `emoji_gen_atlas.+x` and `emoji_xtract.+x` ("wsr-pal copy unavailable"). The emoji sprite path will be incomplete.
5. **The new Linux-side features are OFF on Windows:** `#.desktop/livedesk_taskbar.pdl` there has only `strip_x_offset 0`. No `bar_corner_radius`, `window_corner_radius` or `bottom_bar_flex` rows, so the bars are square and the bottom bar is full width. WSLg's X server has the SHAPE extension, so rounding is possible; NOT SEEN with the rows set.
6. **Sizes differ:** bars are 29 px tall on WSLg (45 on the Linux desk); the bottom bar is 1904 wide and the header 1306. Cause not investigated (scale, or the 96 px margin code).
7. **No entities on the desk:** only the two bars run. The user folder `xyzfs\users\0a9558a7-...` exists, but no `khtpm_entity` was started. Not investigated.
8. **Slow:** recursive greps and `git status` over `/mnt/c` take minutes. Avoid whole-tree greps from WSL.
9. **Dirty state:** after my CR strip, Windows `git status` lists about 4,974 tracked files as modified, but a sample `git diff` was empty (stat or mode noise, `core.fileMode=false`). Never `git add -A` there; commit explicit paths, and check `git diff --stat` first. NOT resolved.
10. **The stale main checkout** (`kilo`) has 307 tracked changes, mostly deletions; it is not what runs. Do not trust it as "the Windows state".

## 4. Note to the Windows agent: how to make it work like Linux

1. Work in WSL for build and run, in a clone on the **ext4** disk if you can (fast, `chmod` works, symlink-free anyway): `git clone` from Windows git into `\\wsl$\Ubuntu-24.04\home\jbro8\TEARIT-HQ`, branch from `origin/claude`.
2. Set `git config core.autocrlf input` first, then the `.gitattributes` from `claude` makes scripts LF.
3. Build: `LIVEDESK_NO_SPLASH=1 nice -n 15 sh _.monads/_.livedesk-taskbar/ops/build_khtpm_strip.sh`; check `+x/.build_failed.txt` does not exist.
4. Start: use `kh_spawn.sh` (never a bare `setsid nohup`): manager first, then the header renderer with the house path and `khtpm_strip_header.xhtpm` (see section 2, step 3).
5. Prefer the real `button.sh run` once the CRLF and `chmod` gaps are closed; the manual start above is a stopgap.
6. Before you claim a window works, photograph it (`dump_frame_png_op.+x <id> out.png`, open the PNG).
7. Merge `origin/claude` often: it moved 39 commits in one day. Keep Windows-only code (the 96 px margin) behind a config row or an `#ifdef`, so a merge does not conflict on the same lines again.

## 5. Not tested (NOT SEEN)

Rounded corners and the flex bottom bar on WSLg; clicking and the relay file; the network browser, hai-cli and any HQ window; entities; the native `.exe` path; audio; the 3D engine.
