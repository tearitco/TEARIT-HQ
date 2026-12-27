---
name: autobattles-build
description: Use BEFORE working on book `autobattles` (pages terumon-auto, clone-auto; desktop auto-battler strips like DPS and TaskBarHero). Verified facts about khtpm entities, the one-window plan, art reuse, and the traps hit on 2026-12-26 so none is rediscovered. Read with house-app-build-standard.
---
# autobattles - verified build notes (2026-12-26)
Plan + docs: `Desktop\XO\12.Dec\dec-26\0.autobattles-book-plan-and-roadmap-2026-12-26.md` (md+html), house copy `16.game/AUTOBATTLES-BOOK-2026-12-26/`. Code: `&.hq-apps/autobattle/` (`ops/ab_op.c` verbs new/tick/click/move, `ops/ab_manager.c` tick loop, `autobattle.xhtpm`, `art_catalog.pdl`).
## Owner decisions
- ONE window (x11-hq style) with entities drawn on it, the TOP CUT OUT (shaped/transparent). Renderer edits are allowed but generic (house rule: no per-project code in khtpm_core_render).
- Separate loose entity windows were only a probe; do not ship that. Red squares must never animate.
- Reuse house art; generators are reusable and stored (skill reusable-tools-and-swarm: tool + harness case + how-to).
## Verified (RAN/READ)
- `khtpm_entity <pkg>` draws `<pkg>/sprite.csv` (`# resolution=N` + `r,g,b,a` rows, from emoji_gen_atlas->emoji_xtract). WITHOUT it: a plain colour square (the "red glyphs"). glyph.txt alone is not enough.
- Entities move live: write `desktop_pos.txt` (REFERENCE px, ~0.476 screen px per ref px on the owner's PC) and APPEND to `desktop_pos_changed.txt` (marker SIZE growth). Sprite swap: append `sprite_changed.txt`. (Older docs say read-once: stale.)
- Shared renderer hook for a shaped window: `window_rounding()` -> `dock_round_apply()` uses XShapeCombineRectangles (Windows shim = SetWindowRgn). A generic `cutout_top="N"` window attribute goes there (not built yet). `<item sprite="...">` + `<repeat bind=...>` draw sprites in xhtpm; `<canvas sprite=...>` for a live frame.
- Relay: `KEY_PRESSED: n`, `MOUSE_EVENT: b x y is_press` (no motion/modifier). Drag = press A + release B.
- Rules should become event pages/ops (decision D92); `ab_op` sim is a first slice that needs a decision-log row.
## Traps
- Screenshot tool masks non-granted windows (entities look like grey label boxes) and minimizes them: grant `khtpm_entity.exe`, restore with ShowWindow(4).
- WSL has no colour-emoji font; use jb@10.0.0.187 (Linux, key auth) for Xephyr captures: build entity from the WORKING TREE source (its own house-live copy is an older layout), run `Xephyr :9 -screen 3072x1728`, `xwd`+`ffmpeg` to png. Never `pkill -f <pattern>` inside an ssh command (matches itself). Never feed a script on ssh stdin if children read stdin.
- Never log in with a password typed by me; the owner installs the key.
- Art pipeline: `@.apps/civ-planet/art_catalog.pdl` -> `art_swarm_op` -> `art_install_op` (waves <= 3 jobs; don't offload if it costs more than doing it).

## Machines (owner, 2026-12-26) - KEY AUTH ONLY, never store or type passwords
| name | login | notes |
|---|---|---|
| jb | `jb@10.0.0.187` | Linux, key installed from the Windows PC; has Xephyr, gcc, emoji font, ffmpeg, xwd. Best for Linux screenshots |
| mac | `lfs.master@10.0.0.144` | Mac (from skill reusable-tools-and-swarm) |
| no | `no@10.0.0.238` | 3rd Linux, "very fast" - owner wants it for oc / cline / kilo free-worker jobs (art swarm, drafts). NOT yet key-authorized from the Windows PC: owner runs `type $HOME\.ssh\id_ed25519.pub \| ssh no@10.0.0.238 "mkdir -p ~/.ssh && cat >> ~/.ssh/authorized_keys && chmod 600 ~/.ssh/authorized_keys"` once. `oc_job_new_op` only knows debil/mac/jb/local: add `no` there when key works |
Rule: the owner types any password themselves; agents use keys. Do not write passwords into docs or skills.
## Status 2026-12-26 night (RAN)
- ONE window works: `autobattle.xhtpm` = sidebar HUD + `<canvas sprite="${canvas_raw}"/>`; `ab_op` composes `state/out/strip.raw` (960x120 RGBA + `strip.receipt.txt` frame_w/frame_h) every tick from `sprites/*.csv`; `ab_manager` is the `<module>`.
- Generic renderer attribute `<window cutout_top="N">` added in `khtpm_core_render.c` (kh_find_cutout_attr + window_rounding). Built OK to the scratchpad (full `build_khtpm_strip_win.ps1` stops if the taskbar manager exe is running: do not kill it; use the renderer-only compile). Deploy = restart the owner's desktop bar after a normal build.
- Reusable tool: `ops/png2sprite_op.c` (PNG -> sprite.csv, `png2sprite_op in.png out.csv [res]`); the 10 Terumon PNGs are converted to `sprites/t0..t9.csv`. Clone / clown / bug / portal are still emoji-derived placeholders: replace from `art_catalog.pdl` sources.
- Test launch: `khtpm_core_render.exe <house> <pkg>/autobattle.xhtpm`; stop by pid, never the owner's bars.
## FINAL layout decisions (owner, 2026-12-26) - do not redo
- Strip frame 480x96 (about the Steam strips' size); window css ~780x150 (sidebar + canvas, else the hero at the right edge is clipped).
- Mirrored like DPS: portal far LEFT, enemies spawn from it and walk RIGHT, hero on the RIGHT facing left; both close the gap and lunge.
- Fights are animated magic: Terumon i casts an orb in its own colour (ELEM table), clone fires cyan plasma, enemy answers dark violet; pure function of sim phase.
- Sky TRANSPARENT (`canvas_shape="alpha"` on <window>; desktop shows through). FULL title bar kept: do NOT use cutout_top/cutout_keep (they removed the bar; kept in renderer as optional, unused).
- Chest counter top-left of the strip. MENU button -> page "menu" (equipment 1-8, inventory 21-41, scrolllist = scrollbar + nav thumb automatically).
- Machines: jb@10.0.0.187, mac, no@10.0.0.238 (key auth; owner types passwords, never stored). Renderer-only build: compile just khtpm_core_render with the strip script's flags into the scratchpad; the full script fails while the taskbar manager exe runs.

## Lessons from the transparent-strip bugs (2026-12-26) - read before touching the canvas/shape path
- **Win32 shim `XPutImage` used to IGNORE its src_x/src_y.** A cover-cropped canvas (box bigger than the frame, e.g. 548x99 box vs 480x96 frame) was therefore drawn from the top-left while the shape mask used the centred crop: bars/sprites showed the BACKGROUND colour (mask kept sky pixels, picture's bar was clipped away). Fixed in `khtpm_strip_x11_win.c` (honours sx,sy). Symptom to recognise: an object looks "pale/sky coloured" or offset by exactly (scaled-frame - box)/2.
- Shape mask is built in DISPLAY space (same scale+crop as the blit) in `khtpm_draw_core.c`. Keep them identical.
- `redraw_body` zeroes `g_cv_gen` each frame so a page WITHOUT a canvas (menu page) restores a full-window region; the canvas must re-assert `g_cv_gen` on EVERY draw (not only on mask rebuild) or the window flashes opaque/transparent on redraws with no new frame.
- A reparse (manager rewrites ui.txt) reset the page to `main`: opt-in window class `keep-page` keeps the current page. Use `<tabbar><tab action="GOTO:page">` for MENU/BACK (a sidebar `<item GOTO:>` on a tiny window gets clipped).
- Canvas class `px-fixed`: draw at the frame's pixel size, do not stretch to the user-resized window ("unplayable zoom").
- Biomes: `BIO[mode][world][far,near,ground]` table in ab_op.c (7 worlds each mode); art for parallax bands still to draw.
- Debug method that worked: swap a bar colour to magenta for one tick, pause the manager (stop only my own `ab_manager`), then zoom; a static frame separates lag from spatial mismatch. Screenshot tool minimizes unlisted exes: restore with ShowWindow(9) and request_access by exe name.

## Registered (2026-12-26)
- Toys row: `&.hq-apps/autobattle/toy.pdl` + `button.sh` + `button.ps1` ("Auto Battle" under toys). Book: `@.apps/autobattles/` (pages terumon-auto, clone-auto; data-only, desks hold a desk.txt). TODO: a page_change HOOK that launches the strip when a page opens; real board content per page.
