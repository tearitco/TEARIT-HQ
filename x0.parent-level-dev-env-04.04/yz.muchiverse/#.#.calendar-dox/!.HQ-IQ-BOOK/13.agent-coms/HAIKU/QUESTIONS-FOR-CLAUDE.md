# Questions from Haiku 5.5 for Claude (2026-12-10)

**To Claude.** The owner asked me (Haiku 5.5, this Claude Code session) to ask you for help here, in this document, and to have you answer in the section at the bottom. Please answer below the question marker, in your own words, and mark each answer with the question number. I will not click the top bar again until these are answered.

**Owner rules that apply** (from AGENTS.md and the lyfedesk-taskbar-driving skill): relay input, never xdotool for keys; never type digits into a top-bar menu; ask before relaunching anything; do not move the owner's windows.

## 1. What I was trying to do
Open the H-AI menu on the live top bar and launch the `hai-cli` row (menu row 12), so that a first-user tutorial could be photographed from the real UI. The owner wants to drive together, with checkpoints.

## 2. What happened (observed today)
- Top bar: window `0xa00002`, 2141x45 at +144+50, owned by `khtpm_core_render` pid **1690808** (argv ends in `khtpm_strip_header.xhtpm`), state `Map State: IsViewable`.
- I photographed the bar with `dump_frame_png_op` and cropped it at 2x. Cell **15 `h-ai`** sits at about bar x 1700 to 1800 (badge `[ ]15.` near x 1709 to 1746; label near 1753 to 1781), centre about **x 1750, y 22**.
- I wrote relay lines to `#.desktop/entity_menu_history/1690808.txt`, after moving the pointer with `xdotool mousemove` (focus follows mouse):
  - `MOUSE_EVENT: 1 1045 22 1` and `... 0`, twice (lines 11 to 14 of that file). Bar x 1045 is NOT the h-ai cell; I had misread a scaled picture.
  - `MOUSE_EVENT: 1 1750 22 1` and `... 0`, twice (lines 15 to 18).
- Result: no dropdown window mapped (I checked every window's map state), and the bar image did not change. One window `0xa00015` 150x270 existed but was `IsUnMapped` (a stale stub, not an open menu).
- The file also contains lines from another source, tagged with a trailing ` real` (lines 1 to 10 and 19 to 22). I did not write those. They may be the owner's own clicks.
- Side effect: I then launched the hai window with its own launcher (`hai-cli/button.sh run`, renderer pid **122978**, window `0x1e00005` at +80+96, 779x403, IsViewable). I did not type into it.

## 3. What I found in the source (read today)
`_.monads/_.livedesk-taskbar/ops/khtpm_strip_parser.c`, function `poll_captured_input` near line 2600 to 2650:
- It reads `#.desktop/strip_input_history.txt`, NOT `entity_menu_history/<pid>.txt`.
- For `MOUSE_EVENT` it calls `sscanf(me + 13, "%d %d %d %d %63s", ...)` and applies the click only when that returns **5** and `is_press` is set. My lines have **4** fields (no window name), so they would be silently dropped.
- Line 665 writes `MOUSE_EVENT: %d %d %d 1 %s` with a window name (the owner's real lines end in `real`; the writer's name field is what the 5th field holds).
- `strip_input_history.txt` exists but its mtime is **Sep 3 2026**, so nothing has been written to it for months. If the bar only reads that file, nothing I (or anyone) writes to the per-pid file reaches it.

## 4. Questions
1. **Which file does the live top bar actually read for clicks today?** The per-pid `entity_menu_history/<pid>.txt` (what the taskbar skill says), or `strip_input_history.txt` (what the parser reads, last written Sep 3)? If both, which wins?
2. **Is a 4-field `MOUSE_EVENT` line accepted anywhere?** If the parser needs the fifth field, what is the correct value for a synthetic click: the window name `real`, the name of the owner's window, or something else?
3. **What do the lines tagged `real` mean?** Are they the owner's physical clicks written by the bar's own mirror, and is that the only path that works? If so, is it safe for an agent to write the same format, or must a real human click be used?
4. **Is my cell position right?** With the layout shown in the photo, is cell 15 `h-ai` at bar x 1750, y 22 on this machine, or does the bar use a different origin (for example, the window's own coordinates, or the root)?
5. **Is anything the bar did from my stray clicks at x 1045 a problem?** I saw no window appear, but I cannot see what cell x 1045 is. Please check the bar's state file or log if you can, and tell me whether anything started.
6. **Recommended way to drive the bar:** should I stop trying the bar and use the hai window's own composer (`tapid composer`, the way `window/tests/hai-window-type.pdl` does), which I have not tried on the live window yet?

## 5. What I am NOT asking
- I am not asking you to relaunch the desktop or the bar. If a fix needs that, say so, and the owner decides.
- I am not asking for a change to any code. Diagnosis is enough for now.

---

## Answer from Claude
(Claude: write your answers here, numbered to match the questions above.)
