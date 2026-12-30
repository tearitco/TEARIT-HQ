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

## Screenshot rule (owner 2026-12-26): full-screen screenshots hide/close the owner's desktop
The computer-use `screenshot` minimizes EVERY window not on its allowlist: LyfeDesk bars, entities, DPS, TaskBarHero, and any open taskbar dropdown (focus loss closes it). Never take full-screen shots while the owner is using the desktop. Use `app_screenshot` on my own test exe only, or read state from files (`--dump-menus`, frame dumps). If it happens, restore with ShowWindow(h,4) for windows that IsIconic.

## Footer pick bar (owner 2026-12-26) + open TODO
- Picks live in a `<footer class="pchq-footer">` with `<repeat count="${n_pick}" bind="pick">` of `<item class="pchq-ft skin-bar sprite-big ${pick.cls}" label="" sprite="${pick.sprite}" action="ab_op new ${pick.kind} ${pick.idx}">` (same as rpg-edit's pet buttons). Images only. `sprite=` is a FOLDER with `sprite.csv` (`icons/p0..p11`, copied from sprites/*.csv). `sprite-big` lifts the 24px icon cap. The renderer's generic footer pager (+/-) scrolls overflow. Size: footer 28px, items 66x26 = the LyfeDesk bottom bar height (owner 2026-12-26: "perfect"). ab_op publishes n_pick/pick_N_label|sprite|kind|idx|cls.
- Verified by relay: nav 4 + Enter picked the yellow Terumon (game.txt hero=2).
- TODO (owner): Windows taskbar dropdowns leave a gap and look like a separate menu; on Linux they attach flush to the bar. Fix in the Win32 shim / dock dropdown placement (compare dropdown window y with bar bottom). Do not test with full-screen screenshots.

## Footer = copy LyfeDesk's bottom bar (owner 2026-12-26: "bottom lyfedesk is what you could use to precisely fix this")
- LOOK at the reference first: `app_screenshot` of ONE window (the bottom bar is the 1616x27 window of khtpm_core_render.exe), never the full screen. LyfeDesk cell = flat, `[ ]18.` chip + icon + label ON ONE LINE.
- Why my chips floated above the icons: `khtpm_draw_core.c` (nav badge block) draws the chip ABOVE the tile for any `sprite=` item with e->y>=16 unless it has class `dock-cell`, `dropdown-child` or `sprite-inline`. Fix = add class `sprite-inline` (no `skin-bar` wooden tile, no `sprite-big`). A `<row class="toolbar dock-flexrow">` wrapper inside a `<footer>` draws NOTHING in a non-dock window.
- Footer `+`/`-` pager (`FOOTER_ROWS:+1/-1`) only exists when items wrap to >1 row; `+`/`-` KEYS are zoom, so paging is click or nav number (here nav 11 = `-`, 12 = `+`). Its two cells were 20px (clipped chip): generic fix `aw = scaled(46)` in khtpm_core_render.c. Make cells wide enough (78px) that the last picks overflow, else no pager shows.
- Installing a new renderer while bars run: `Remove .old`, rename the running exe to `.old`, copy the new one; running windows keep the old image. Then my window must be relaunched. Kill only my own pids (found via CommandLine match 'autobattle'), never by image name.

## Footer rows must not squeeze the game (owner 2026-12-26)
- Window class `footer-grow` (generic, khtpm_core_render.c): `FOOTER_ROWS:+1/-1` also changes `g_win_h` by one footer row (`g_footer_row_px`), so the window grows and the content above keeps its size. It must be done in the +/- handler: a user-resizable window keeps its current g_win_h on relayout, so setting it in the CSS-height branch does nothing (tried first, failed). Verified: 178 -> 206 -> 178.
- MENU tab: `#menubtn { width: 120px }` keeps the whole word readable (the focused chip `[>]1.` ate the width at the default).
- A renderer exe in `+x/` can be swapped while it runs only by RENAMING it (`.prevHHMMSS`; `.old` stays locked while the owner's bars use it), then copying the new one in.

## Half-size window, staggered enemies, info toggle (owner 2026-12-26)
- Rival auto-battlers are about half our size: window 430x178, strip 320x96 (FW 320, 16 cells), hero cell 12, portal cell 0, enemies spawn at sim pos 15 (short walk). Sidebar 92px with 4 short lines (`3-2 Lv.13`, `HP n`, `next n`, `gold n`): long "cur/max" strings wrap, publish short keys.
- Enemies are staggered by HERO LEVEL (= the MV expForLevel curve), never by a separate timer: Lv1-2 one walker; Lv3 spiky (red + spikes, bites back at melee range); Lv5 flyer (wings, hovers); Lv6 two at once; Lv12 three at once; stage 10 = a lone boss (kind 3, 2x size, 3x hp). Dying to a boss sends the hero back 3 stages to farm. Enemy state = `en0..en2=alive,hp,max,atk,pos,kind` in game.txt.
- Sidebar minimize is the rpg-edit pattern: a toggle flag in state (`toggle side` verb, published `side_full` / `side_cls`), texts use `show="${side_full}"`, a tab to flip it and an "info show / hide" row on the MENU page. `show=` is read at PARSE time and the layout needs a sidebar element to exist, so shrink it (`.side-min {width:6px}`) rather than hide it. A `${var}` in the WINDOW class does not re-apply: the window width does not follow.
- Renderer: a CSS `width` on a `<tab>` is now a MINIMUM (the focused [>]N. chip is wider, so "MENU" flickered "ME..."). Tabs otherwise size to chip + text and ignore CSS width.
- When new XHTPM keys are used before the new ab_op is installed the live window hides them (blank sidebar): install the exe first, or publish before editing the layout.
- Headless balance test: copy the app's `sprites/` to a scratch dir, `ab_op new terumon 2 <dir>`, loop `ab_op tick <dir>`, read `state/game.txt` and `ledger.txt` (about 60 ms per tick on Windows).

## No tab bar: nav items live in the sidebar (owner 2026-12-26)
- Main page has NO `<tabbar>`; the sidebar holds, top to bottom: the info toggle (`<`/`>`), MENU, then the stat lines. The MENU page's sidebar holds BACK. Collapsed sidebar = `.side-min {width:58px}` with only the toggle item left (MENU + texts use `show="${side_full}"`), so it stays clickable. Removing the bar frees ~22px: window 446x174 (a window size change only applies on a fresh launch, not on live reparse).
- Nav numbers: the footer picks come first (1..), sidebar items after (8, 9 ...). Relay test: `KEY_PRESSED: 57` + `13` = nav 9 (MENU), `49` + `13` = nav 1.

## Chrome at the bottom, top transparent (owner 2026-12-26)
- Window class `chrome-bottom` (generic, khtpm_core_render.c): layout stays the normal one (chrome row on top) and the 24px chrome row is MOVED to the bottom at present time: `kh_present` rotates the buffer into a second pixmap (the Windows shim's window `XCopyArea` ignores the destination offset and stretches, so a rotate straight into the window does not work: do pixmap-to-pixmap, then one full copy), the canvas-alpha shape mask is built in the same rotated rows (`kh_cb_y_to_win`), and pointer y is mapped back at the top of `hq_dispatch_xevent` (`kh_cb_y_from_win`).
- In that mode the mask keeps only: the sidebar column above the strip, the strip's own alpha, the footer and the chrome row; the panel padding and right strip are cut, so the top of the window is the transparent sky.
- Checkpoint before this change: git tag `autobattle-checkpoint-before-bottom-chrome` (ac0db55e4) and a copy under XO/12.Dec/dec-26/checkpoint-autobattle-ac0db55e4. Mouse clicks through the remap are not yet verified (only the relay keys).

## Parallax = the hero never moves (owner 2026-12-26)
- The reference-game trick, all in `ab_op.c` `compose()`: FAR layer (big hills / peaks / buildings / planets, space worlds) never moves; MID layer (small trees, rocks, poles) scrolls at HALF speed; FORE layer (big trees on the standing line) at full speed; GRASS strip is the lowest layer and is drawn AFTER the sprites (in front of their feet); brown 8-bit brick dirt below it, sliding at full speed. Enemies are not "walking": the front enemy advancing 1 cell = the ground sliding 1 cell (`G[SCROLL] += CELLPX`), and with nobody on the field the hero keeps walking so the world keeps sliding. When the front enemy is in range nothing scrolls.
- Standing line `FEET = FH-30`; the sprites, bars and magic all hang off FEET (never `FH-6`). Strip is 320x112 so it fills the panel (a 96px strip left a grey panel band under it).
- Portal is procedural (24px swirl, turns with `G[SPIN]`, which never resets), always at the left.
- Far-layer art per (mode, world) is a `switch` in `far_layer()`; tree shapes per world in `tree()`; add a world by adding a case, not a sprite.

## MP, skills, enemy abilities, enemy art (2026-12-26, all in `ab_op.c`)
- **Hero MP**: `maxmp = 20 + 4*Lv`, +1 per 3 ticks (`G[SPIN]%3`), full refill on level-up and after a death. Sidebar line `MP ${mp_now}` (published `mp_now`, `mp_max`) between HP and next: main sidebar is now 5 text lines (toggle, MENU, stage/Lv, HP, MP, next, gold = 2 buttons + 5 lines; the window height was NOT re-checked in the real renderer, look at it before shipping). A thin blue MP bar sits above the hero's HP bar.
- **Skills** (unlock by hero Lv on the MV curve, auto-cast in `pick_skill`, checked on every hero attack = every 3rd fight tick): bolt free 1.0x | Burst Lv4, 6 MP, 2.2x | Drain Lv8, 8 MP, 1.4x + heals `0.6*dmg + maxhp/20` + 3 MP back | Multi Lv12, 12 MP, 3 bolts x0.9 (one per enemy nearest first, else all on the front). AI order: Multi if 2+ enemies (or a boss and MP >= 20); Drain if hero HP < 60%; Burst if the target has > 2 plain hits left; else bolt. Ledger rows: `LEARN`, `CAST | skill=burst|multi ...`, `DRAIN | dmg heal mp ...`.
- **Looks** (`hero_magic`, pure function of `skill`=last skill id, `h_cd`, `ticks`): Terumon = round, element colour; Burst big orb + shell ring + spark trail + big impact, Drain wavy green beam + motes + green `+` over the hero, Multi three orbs in three lanes. Clone = plasma, cyan, square: Burst overcharge needle bolt with arcs + vertical flash column, Drain straight lime beam + square motes + box on the hero, Multi three short needles + spark squares.
- **Enemy abilities** (`atype`, staggered by WORLD; `En.ab` = 7th field of `enN=`): world>=2 ~30% of non-boss enemies MP-drain (type `drain`: hit 0.5x, hero MP -(4+2*world), enemy heals max/8, only every 2nd cycle), world>=3 ~30% `double` (2 x 0.6x per cycle), world>=4 bosses `aoe` (2 x 0.7x per cycle), every boss winds up a `heavy` hit on every 3rd cycle (2.2x; that cycle is 6 ticks instead of 4 and is TELEGRAPHED: blinking `!` over the boss, growing orange orb, then a big burst + white flash). Pips right of the enemy HP bar tell which one it is (purple drain, 2 orange double, 2 red aoe). Ledger: `EABIL | stage | type=... | dmg ...`; `KILL` rows carry `ab=`; `DEATH` rows carry stage/lv/boss. State keys added to game.txt: `mp skill e_ab e_cyc` (G is 40 slots now), enemy line has 7 fields (old 6-field saves load with ab=0).
- **Enemy art**: compositor looks for `sprites/e<m><w>_<k>.csv` (m mode 0/1, w=(world-1)%7, k kind 0..3); if present no red tint/spikes/wings overlay (boss still drawn 2x, flyer still hovers), otherwise the old bug/clown + overlays. Species names per world (`SPECIES[mode][world]`) show in the stage-clear message.
- **Terumon fight geometry**: melee range is 2 cells so hero and enemy overlapped and spells had no room; in the picture only, enemies now stand 30 px further left while a Terumon fight is on (sim untouched). Clone range is 8 cells and needed nothing.
- `ab_op run <N> <dir>` = N ticks in one call (headless balance runs, 3000 ticks < 1 s). Per-tick `tick` is still what the manager uses.
- **Verified (RAN)**: 12000-tick runs, terumon: Lv25, world 6 (5 boss clears), all three skills cast hundreds of times, all four enemy ability types in the ledger; clone: Lv23, world 5 at 8000. Progress is faster than the pre-change build (which was at world 3 stage 2 after 8000 ticks) and boss deaths converge (about 8 boss deaths per 6000 ticks, all later cleared). Looked at (strip.raw -> PNG, `raw2png`): Burst/Drain/Multi in both modes, double/drain/aoe/heavy telegraph + impact frames. NOT verified: the live window (sidebar height with the extra MP line, relay clicks), anything with the real renderer.

## Retro pixel-art style + the reusable filter (owner 2026-12-26: "make a filter/generator to reuse")
- `ops/retro_pixel_op.c` (self-contained, exec'd, no shared .h) restyles ANY art: fixed DawnBringer-32 palette (`--pal db32|pico8|gb4|nes`), ordered Bayer dithering (`--spread N`, `--block N`), 1px dark outline against transparency (`--outline 0|1`), alpha cut (`--alpha N`). Modes: `raw <in> <out> <w> <h>` (RGBA frames) and `csv <in> <out>` (house sprite.csv, header lines kept). Restyle a folder: `for f in sprites/e*.csv; do retro_pixel_op csv $f out/$(basename $f); done`. Reuse it for any house game; do not copy its code, call it.
- In the game: `ab_op` runs it on the scenery+sprite layer every tick (`retro_pass()`, ~78 ms/tick total on Windows, via CreateProcess with CREATE_NO_WINDOW, never `system()` which can flash a console), then draws the UI (health/MP bars, pips: queued with `uirect`, flushed after the filter so they stay crisp), then magic and the chest counter. Hand shading for the filter to bite on: `blob3()` 3-tone tree canopies, rim-lit + dithered hills. Lower `--spread` on light biomes if snow looks dirty (14 now).
- Default is retro; MENU row "art: retro/classic" flips `classic` in game.txt (`toggle style`). Classic = tag `autobattle-art-classic` (962f2ebfb) and the unfiltered code path, kept intact.
- Build list in button.sh includes retro_pixel_op; install exe as both `.exe` and `.+x` in ops/+x.

## THE FAILURE LADDER (JB 2026-12-30: "it's important" - this is for every free-worker job)
1. **Free workers**, and **rotate machines** before giving up: a model that fails on one machine (Mac, jb desktop, Windows box) is tried on another; model names differ per machine. Never the laptop for heavy work.
2. Only when every free try on every machine has failed: **a Haiku subagent** writes it.
3. Only if Haiku fails too: **you** write it yourself.
The same script judge decides at every step. A failure is reported, never hidden. Prefer a reusable tool over a one-off.
(`oc_job_op` does this by itself: machines from `_shared-lib/oc_machines.pdl`, then Haiku, same judge. `OC_JOB_FALLBACK=off` stops the Haiku step.)
