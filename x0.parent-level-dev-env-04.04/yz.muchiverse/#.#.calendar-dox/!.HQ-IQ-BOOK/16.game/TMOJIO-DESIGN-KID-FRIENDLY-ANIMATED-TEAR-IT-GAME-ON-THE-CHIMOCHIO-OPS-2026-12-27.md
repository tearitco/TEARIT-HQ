# 🌈 Tmojio: the Tear-it version of Emojio, a kid-friendly animated board game (design, 2026-12-27)

Labels: **READ** = I read the file or header. **RAN** = I ran it today. **DOC** = my proposal, untested. Every number below is a starting guess to tune by playing. Nothing here has been shown to a child yet.

## 0. The one-line idea
**Emojio's rules, drawn as a cuddly animated game.** Four friendly creatures a side meet on a small meadow, take turns to hop, boop, snack and nap, and race to collect stars. No one is ever "killed": a friend that runs out of hearts takes a nap and comes back. It plays in the **rpg-edit** editor and as a **+phone** app, and it has the same modes as Chimochio (practice, quick match, a rated ladder) in a gentle form.

**Relation to the other games (DOC):**
| Game | Who it is for | Look | Rules |
|---|---|---|---|
| Chimochio | the full strategy game | RPG Maker art, 42 by 52 board | the full rule set (bodies, law, economy) |
| Emojio | text and AI play | emoji in any text window | a small slice, no art needed |
| **Tmojio** | **kids and families** | **animated creatures, big touch squares** | **the Emojio slice, made gentler and shorter** |

All three share one ledger and the same ops, so a personality that plays Emojio can play Tmojio, and the Tmojio ladder uses the Chimochio ladder math.

## 1. Who it is for, and what "done" means
- **Who:** a child aged about 5 to 10 with a parent beside them, and any family member who wants a quick game. A first game takes 5 to 8 minutes.
- **The completion test (the owner's standard, DOC):** a stranger, a child with no help, finishes a first game in 10 minutes **and can say what they did**. Not "it works"; a person played it. Until that happens, nothing is called finished.

## 2. The game in plain rules (full kid text: `TMOJIO-HOW-TO-PLAY-FOR-KIDS-AND-PARENTS-2026-12-27.md`)
- **Board:** a 7 by 7 meadow with a row of hedges across the middle and **three gates** (RAN: `tmojio_board`, 45 walkable squares, 4 hedge squares).
- **Teams:** blue and orange, **4 friends each**: one Flame 🔥, one Leaf 🍃, one Splash 💧, one Helper 🐥 (DOC; which creatures wear these roles is open, see section 8).
- **Hearts:** every friend has 3 ❤️.
- **Each turn you do 2 things** with your friends (one friend can do both):
  - **Hop** ➡️ move up to 2 squares (not through hedges).
  - **Boop** 🫧 a friend next to you: they lose 1 ❤️. A **big boop** (2 ❤️) if your family beats theirs: Flame beats Leaf, Leaf beats Splash, Splash beats Flame (like rock, paper, scissors; the Helper has no family).
  - **Snack** 🍎 give 1 ❤️ back to yourself or a friend next to you (the Helper heals 2).
  - **Nap** 💤 skip the action and rest (a friend that naps gets 1 ❤️ back).
- **At 0 ❤️ a friend falls asleep** 😴 for one round, then wakes with 1 ❤️. A sleeping friend cannot be booped again, so nobody gets piled on. No one leaves the game.
- **Stars ⭐** appear on the meadow, one new star every round in a seeded spot. Hop onto a star to take it.
- **Winning:** first team to **5 stars**, or after **10 rounds** the team with more stars (a tie is a happy draw 🤝).
- **No hidden rules:** the board shows hearts, naps and stars; nothing is a secret from the child.

## 3. Modes (the Chimochio set, made kind) (DOC)
| Mode | What it is | Reuse |
|---|---|---|
| 🎓 **Learn** | five short guided steps with a spoken voice and arrows pointing at the board | the house tutorial format (`tutorials.pdl` plus lesson rows, as Chimochio's `chim01` lesson) and the house voice path |
| 🤖 **Play a buddy** | a computer friend with a name and a style: **Sunny** (loves stars), **Zippy** (loves boops), **Cleo** (careful, heals first) | `brain_op` personalities, weights in rows; "difficulty" makes the buddy's friends a little stronger and the game says so |
| 👨‍👩‍👧 **Pass and play** | two people, one phone or one screen | the same ledger, seat 2 is a human |
| 📱📱 **Two phones** | later; needs a privacy review first (section 7) | the phone texting and router work |
| 🏅 **Star League** | a rated ladder shown as medals, not numbers | `chim_ladder_op` (Elo: expected score `1/(1+10^((Rb-Ra)/400))`, then `R' = R + K(score - E)`, READ in its header) |
| 🧩 **Daily Meadow** | a fixed puzzle each day, same board for everyone: "win in 6 hops" | the seeded board and a fixed ledger replay |

**Star League, the gentle version (DOC):** the rating is real inside (so matches are fair), but the screen shows a **medal level that never goes down** and a "best level" line. A loss shows what went well. The match ends with a thumbs up, not a score of shame.

## 4. Animation (the fun part) (DOC; nothing drawn yet)
| Moment | Animation | Time |
|---|---|---|
| Hop | squash, spring, tiny dust puff | 250 ms |
| Boop | a bubble grows, pops, a heart floats off the friend | 350 ms |
| Big boop | the same, with a ✨ sparkle ring | 450 ms |
| Snack | a heart floats up into the friend | 300 ms |
| Nap | the friend curls up, 💤 drifts up | 400 ms |
| Star | the star spins into a counter at the top | 300 ms |
| Win | confetti and a happy dance for every friend | 2 s |
| Turn start | the active team's ring pulses once | 200 ms |

- **Reuse:** the house **particle system** (`@.apps/0_the_title_screen/ops/particle_op.c`, case `particle_op`, `particle_presets.pdl` with seven preset kinds; READ). Which presets fit (hearts, confetti, sparkle, puff) is to be checked against that file before any new one is made.
- **Frame budget on the weak dev machine:** animation must run on the same box we call the "average customer": no GPU shader work, 2D sprites only (DOC). Measure with a browser open and put the idle and active cost in the commit (house rule).
- **Skip and speed:** a child can tap to skip an animation; parents get a "calm mode" with no flashing.

## 5. Where it plays
- **rpg-edit (the editor's Play button):** a 2D top-down view of the meadow, sprite frames for hop and nap, the particle system for effects. The board is the `meadow7` map folder (RAN: `chim_board_op` reads it). Reuse the Chimochio popup (tap a friend, see a few big buttons).
- **+phone app:** a portrait 7 by 7 grid of large squares, one-thumb play: **tap a friend, tap a square**; the buttons for Boop, Snack and Nap appear as big round icons. The phone platform guide and App Store design say how an app is shaped; Tmojio would be an app on top of the same ops.
- **Text fallback:** the Emojio text view, so an agent or a screen reader can play the same game.

## 6. What exists and what is new (honest)
| Piece | State |
|---|---|
| 7 by 7 meadow map (hedge row, 3 gates, 8 friends) | **DONE and tested**: `@.apps/tmojio/meadow7/`, case `tmojio_board` **11 PASS, 0 FAIL** (RAN), including 3 negative controls |
| Chimochio board, FSM, play, act, skill, ladder ops | exist (READ headers; opencode branch merged); I have **not** run them on this meadow |
| `brain_op` and personalities | exist, case `brain` 19/0 (RAN) |
| Hearts, boop, nap, stars as ops | **NOT BUILT**. Chimochio has capture and hp-style ops; whether they can express "0 hearts means nap, never removed" is **unknown** until I read them (step S-T2) |
| Creature art | **not made**; the editor has sprite sheets (the meadow uses the generic `Monster` sheet as a stand-in) |
| Voice for Learn | the house voice path exists; lines not written |
| Everything online | **not planned yet** |

## 7. Kid-safety rules (design now, because they shape everything) (DOC, not legal advice)
- **No free text between players.** Only fixed stickers (😀 👍 🎉 🙈). No names shown beyond a nickname picked from a list.
- **No ads, no purchases, no links out** in the kid game.
- **Offline first.** The first release is local play (one device, or pass and play). Anything that connects a child to a stranger needs a **children's privacy review before it is built**, not after.
- **Readable:** icons first, words at most 8 per sentence; every sentence can be read aloud by the voice; colours are never the only difference (shape or icon too), so colour-blind players can play.
- **Parents corner:** how the game works in one screen, how to turn sound and calm mode on, how to reset a child's medals.

## 8. Open questions (DOC)
1. **Which creatures** wear the three families and the helper? The house already has its own creature game (the title-screen "terumon" species). Using them would give one family of friends across games; I have not matched their types to Flame, Leaf and Splash, and would not guess.
2. Is **10 rounds** right, or shorter (6) for the youngest?
3. Does the Helper heal 2 for everyone, or only teammates? (kids will argue about this; pick the simplest.)
4. **Star League** shown as medals only, or hidden until 10 games?
5. Art: generate from the house's own sheets, or make a small new kid-friendly sprite set (needs an owner pick)?

## 9. Build plan (one small step at a time; each ends with a case or a picture)
| Step | Deliverable | Judge | State |
|---|---|---|---|
| S-T1 | the meadow map folder and `tmojio_board` case | 11 PASS incl. 3 negatives | **DONE** |
| S-T2 | read the Chimochio act, capture, skill and monster ops; list what can express hearts, boop, nap and stars; decide reuse or 3 tiny new ops (`boop`, `nap`, `star`) each with RULE rows and a case | a written table with file:line, then hand values per op | next |
| S-T3 | `friends.pdl` (the four roles, families, advantages) and `rules.pdl` for Tmojio | a case that loads it and refuses a bad row | |
| S-T4 | a scripted game: buddies Sunny, Zippy and Cleo play each other on a fixed seed | same seed, same ledger bytes; Zippy and Sunny play differently (measured) | |
| S-T5 | rpg-edit Play view and the first animations; the Learn lesson in house tutorial format | an opened photo of each animation frame and a stranger test | |
| S-T6 | +phone app shell | a photo from a phone window, tap path tested | |
| S-T7 | Star League with the ladder op | hand-computed Elo values, a negative control | |
| S-T8 | a child plays it (the real test) | what the child did, in the child's words | |

**Free workers:** S-T3, the ladder wrapper, the lesson text and the phone layout data are bounded with a judge; S-T2 (reading) and the animation timings stay with me. Nothing from the owner's private notes goes into worker prompts.

## 10. References
`@.apps/tmojio/meadow7/`; case `harness/cases/tmojio_board.pdl`; `@.apps/chimochio/ops/chim_board_op.c`, `chim_ladder_op.c`; `&.widgits/_shared-lib/ops/brain_op.c`; `@.apps/0_the_title_screen/ops/particle_op.c`; `16.game/EMOJIO-RULES-PUBLIC-DRAFT-2026-12-27.md`; `17.ai/SHARED-BRAIN-AND-MODULES-ACROSS-CHIMOCHIO-DSR-HUUM-HAI-CLI-2026-12-27.md`; `16.game/PLUS-PHONE-PLATFORM-DEV-GUIDE-2026-11-15.md`; `16.game/TUTORIAL-HARNESS-ONBOARDING-GAMIFICATION-AND-NEAR-TERM-DRIVE-PLAN-2026-11-26.md` (tutorial formats).

## 12. The rpg-edit book exists (2026-12-27, step S-T1b; READ and RAN, not yet opened in the live editor)
- **Folder:** `@.apps/tmojio/` with `game.pdl` (no driver row, so Play starts nothing), `rooms.pdl` (one page), `state.pdl` (the meadow is CONFIG, no ledger yet) and the pc-hq package `tmojio-pchq/pieces/system/maps/tmojio/` (`game.pdl` with one desk, and the page `meadow7/`: `map.txt`, `cells.txt`, `events.txt`, `skin.txt`, `extrusion.pdl`, `cells.rgba` and `cells.marker`).
- **Art:** the meadow reuses the 48-tile grass-and-hedge atlas that `hai-pal` already ships (same bytes; grass tiles 39 and 42 in a checker, hedge tile 36). Friends are the Monster sheet rows of the Chimochio book. Real Tmojio art is still open question 5.
- **Checks that ran:** case `tmojio_board` 11 pass 0 fail (now reading the page inside the book, so there is one authority for the map); `book_check`: B1 to B4 pass, A1 and A2 fail with A3 to A10 skipped, the same page-file gap `chutes` and `hai-pal` have.
- **Not done:** the editor was not opened, so nobody has seen the page. The editor lists a book at its next board relaunch (section 2 of the open-a-project doc). Step S-T2 (hearts, boop, nap, stars as ops) is next.

## 13. Playable in rpg-edit (2026-12-27, step S-T2; RAN, seen on screen, controls UI not yet)
- **Built:** `@.apps/tmojio/ops/tmojio.c` (rules over ONE ledger; every verb replays it, a hand-edited row is refused with exit 3), `tmojio_driver.c` (the Play driver; the buddy plays one step every 700 ms), `tmojio_ctl.c` (what a button runs), `rules.pdl` (numbers), `start.txt` (start squares), and the 2D sprite draw in `bv_render_2d.c` (opt-in marker `sprites2d.txt`). Case `tmojio_rules` 31 pass 0 fail on hand values computed first; a mutant that removes the element advantage fails 9 checks; the board case 11/0.
- **Rules as built:** 3 hearts, 2 actions a turn for the whole side, a hop of up to 2 squares (over a hedge is fine, it needs a free grass square), boop to a neighbour (2 damage with the element advantage flame > leaf > splash > flame, else 1), snack +1 heart, a Tmoji at 0 hearts naps for one round and wakes with 1 heart, nobody is removed, a side wins when every Tmoji of the other side naps at once. NOT built: stars and the scoreboard, Elo and clocks, the three buddy personalities (one set of numbers), `brain_op` as the chooser (the buddy has its own small scoring).
- **Seen live (new window, book Tmojio):** the eight Tmojis on the meadow with team bases; New game, hop, next Tmoji, the buddy's reply; the board redraws by itself and the ledger rows match the picture.
- **Open:** the button strip (`gmbar_*`) and sidebar lines the driver publishes are in the window's feed copy but the window did not draw them (the game-bar row never appeared in the window's object list); until that is fixed the buttons can be pressed only through `tmojio_ctl` (what the strip would run). Keyboard control through `state/interact_relay.txt` is the next thing to try. Found while doing this: Play runs through the shared base editor, so a driver must write `state/feeds/<book>/game_ui.txt` and never the shared `state/game_ui.txt` unless its book is the base window's (a first version wrote the shared file next to the owner's earth-moth driver; fixed, exact-pid kill, no cleanup write).

## 14. Controls in the editor window (2026-12-28, RAN in a new window, photos opened)

- **Mouse:** the bottom strip (Next Tmoji, Hop up/down/left/right, Boop!, Snack, End turn, New game) and the right-hand roster (`> ` marks the active Tmoji, `*` hearts, `zZ` napping). A click runs `tmojio_ctl`, which appends one line to `action.txt`; the driver turns it into a ledger row. Seen: click on Hop down, ledger `HOP | 8 | 0 | 1 | 4`, the flame Tmoji two squares lower in the next photo.
- **Keyboard (needs In: ON):** arrows hop the active Tmoji, `1`-`4` pick a blue Tmoji, `B` boop, `G` snack, `N` next, Space end turn. The driver reads only each window's own `<session>/pieces/display/last_key.txt` (key and count, the file the HUD key line shows): no possession, no shared relay, so no key reaches another game. Seen: `4` moved the `>` marker to the helper, engine code 1003 (down) hopped the helper, ledger `HOP | 9 | 3 | 5 | 2`. NOT tested: a physical keyboard press (the engine code was written to the session relay, the same file the real path ends in).
- **Why the strip and roster never drew (root cause):** the window loads `state/hud_ui.txt` AFTER the game feed, and a window first opened on another book keeps that book's `hud_ui.txt` (it had `gmbar_on=` and `gm_pop=` blank), which overrides the feed. A book without `hud.pdl` never rewrites it. Fix: `@.apps/tmojio/hud.pdl` (a SOURCE row, no STAT rows: a STAT whose key is missing shows its MAX, a made-up number) so `hud_op page` rewrites the window's `hud_ui.txt` on every page change. Also `gm_pop=` must be EMPTY (as earth-moth), not `0`.
- The empty left bar was the editor's pets bar, switched on by my feed; it is now off. The strip covers the bottom two rows of a small window (open a bigger window).
- The case `tmojio_board` read the live projection (`events.txt`) and began to fail once the game moved Tmojis; it now reads `start.txt` (config), 11 pass 0 fail.

## 15. Possession: the house selector drives the Tmojis (2026-12-28, RAN in my window, photos opened)

- **Tokens:** `tmojio desk` now writes every Tmoji as its own possessable row `rig:<team>_<role>_<id>` (for example `rig:blue_leaf_1`) instead of the sheet name, so the engine's `]` and `[` cycle them in file order and the cursor can tell them apart. The 2D painter draws a `rig:` row with the sheet named by the marker line `rig_sheet=Monster` in `meadow7/sprites2d.txt` (`bv_render_2d.c` `p2d_rig_sheet`). Hand values of case `tmojio_rules` section E were set first (`rig:blue_flame_0`, `rig:orange_leaf_2`), 31 pass 0 fail; the OLD output (`Monster`) cannot produce those strings, but I did not run the old build as a separate negative control.
- **Who is driving:** the driver READS the window's own `pieces/xelector_01/state.txt` (`possessed_id`, a cursor preference, never game state). The strip title says `You are driving: leaf ***` (or `Nobody yet: press ] or 1-4`), the roster marks `>`, and the selector is the engine's white frame around that Tmoji. The flat view draws no engine HUD lines (`hud_lines.txt` is drawn only by the 3D renderer), so the game feed carries the text.
- **Keys:** `]` `[` possess (engine); `1`-`4` and `N` take a blue Tmoji by writing the same four keys the engine writes (possessed_id, last_possessed_id, pos_x, pos_y); arrows hop ONLY whoever is possessed (otherwise they move the cursor, as in rmmc); `B` boop, `G` snack, Space end turn. After every hop the driver moves the window's cursor onto the possessed Tmoji (the 3D engine does this each frame and is idle in the flat view; without it the frame stayed one cell behind, seen in a photo).
- **Seen:** `]` twice took `rig:blue_flame_0` (napping, title `flame zZ`) then `rig:blue_leaf_1`; engine code 1001 hopped the leaf from (2,2) to (4,2), the next photo showed the frame on it only after the cursor sync; code 1000 hopped it back to (2,2), frame on it. NOT tested: a physical keyboard, Enter on a Tmoji's cell, `[`, possessing in the base editor window, the 3D view (it shows only sky: the cursor sits off the 7 by 7 page and the book has no 3D camera setup).
- **Right-click context menu (owner question, 2026-12-28):** the editor's in-board menu is the `ctx` row of the board layout, filled by `pc_entity_ctx.sh` from `pieces/display/pick.txt`; `pick.txt` is written only by the 3D renderer (`bv_render_3d.c write_pick_txt`), which also does the click raycast. In the flat view nothing writes it: a right-click on a Tmoji left `ctx_visible=0` and `pick.txt` stale (`kind=air`). I did not test rpg-dust; it uses the same board template, so its menu should come from the same 3D pick (unverified). To get a menu in Tmojio's flat view: the 2D painter must turn the right-click cell into a `pick.txt` for the `rig:` row at that cell, then the same `pc_entity_ctx.sh` builds the rows (design only, not built).

## 16. Click to highlight, right-click for the in-canvas menu (2026-12-28; the chain RAN, a real mouse click was NOT tested)

- **Is it a house standard?** Yes. The board layout has a `ctx` row (`canvas-overlay-at`): the shared renderer splices `<window>/board/state/ctx_menu.chtpm` (its `<page>` children; the first `<text>` becomes the title bar, `class="ov-row"` is the default row) at the point given by the vars `ctx_x` and `ctx_y` (canvas pixels, clamped inside the canvas) while `ctx_visible` is set in `<window>/board/state/ctx.txt`. For pieces `@.apps/piececraft-hq/ops/pc_entity_ctx.sh` fills it from `pieces/display/pick.txt` with a verb list per kind: hero `INSPECT POSSESS ACT STOP EVENTS INVENTORY DIR`, entity `INSPECT COPY PASTE DELETE ACT STOP EVENTS INVENTORY DIR`, map event the same, voxel `INSPECT COPY PASTE DELETE PLACE`, empty cell `PLACE`, a pet `INSPECT MOVEHERE CAPTURE CAPTURE2 SKILL TRADE`. Each row appends `CTX_<VERB> x y z id kind glyph template` to the board inbox, which `pc_menu_input.c` dispatches; the EVENTS verb opens `events-hq` on that entity (`pc_menu_input.c` ~1507). A numbered map event in edit mode falls through to the same menu. So events are wired in for PIECES and numbered map events.
- **Tmojis are rows, not event packages,** so the house EVENTS verb has nothing to open yet. Until a Tmoji is an event page (the house rule: every mechanic is an event page behind an op), the menu is filled by the game driver with game verbs; the house vocabulary (`TRADE`, `CAPTURE`, `MOVEHERE`) is the model for the next verbs. Whether `events-hq` is the same tool as blueprintz is NOT verified here.
- **The click:** the flat painter (`bv_render_2d.c` `p2d_pick_publish`) writes `pieces/display/pick.txt` on a canvas click (sel_x, sel_y, kind, id, plus button, canvas_x, canvas_y, click stamp). The button comes from the last `CANVAS_CLICK: <button>` line of the per-pid relay log: STOPGAP, remove when the shared renderer publishes the button in `canvas_click.txt` (it writes only `cx cy w h`).
- **The driver** (`tmojio_driver.c` `pick_one`, `open_menu`): left click on a blue Tmoji takes it (the engine's frame highlights it); right click writes a thin menu: own Tmoji `Take it`, `Snack`; a buddy Tmoji `Boop it`; an empty square `Hop here`. Rows use the existing `tm-row` class (200 px), the menu is placed with `ctx_x=2000, ctx_y=8` so the renderer clamps it to the top right of the canvas, over the water beside the 7 by 7 board and clear of the bottom strip. The title cell shares its row with the `_` and `x` chrome and is about 50 px wide, so it is left blank and the name, hearts and team go on the line below. Item actions are `tmojio_ctl take_N`, `snack_N`, `boop_N`, `hopto_X_Y`; any command closes the menu (`ctx.txt` carries `tmojio=1` so only this driver's menus are closed).
- **Seen (photos opened):** with the renderer's two output files written by hand (the relay cannot inject a canvas click; only a real pointer makes the shared renderer publish one) the painter wrote `pick.txt` for cell (2,2) `rig:blue_leaf_1` `button=3`, the driver opened the menu, photos show it top right without touching the board or the strip. Running the "Take it" action moved possession to `rig:blue_helper_3` and closed the menu; `hopto_5_2` hopped the helper to (5,2). NOT tested: a real right click, a real left click on a menu row (a relay click highlighted the row but did not run it), `Boop it`.
- **Why the menu did not show before (two traps):** (1) an extra window's layout read `ctx.txt` from the BASE editor's state while games and `pc_entity_ctx.sh` write the window's own, so `ctx_visible` never reached it; (2) the window reparses on a file change of a different size or content, so rewrite `ctx.txt` with `ctx_x`/`ctx_y` lines (the house tmp-and-rename), never in place with the same byte count. `open_board.sh` line 49 now keeps `state/ctx.txt` relative and points the ctx overlay and its close buttons at the window's own state folder; checked by a dry run of that sed on the template, NOT by launching a new window. The window I opened was patched by hand the same way.
- **Left click acts (2026-12-28, owner: "left click should hop or boop too"):** LEFT on a blue Tmoji takes it; LEFT on an enemy boops it with the active Tmoji; LEFT on a square hops the active Tmoji there; RIGHT opens the in-canvas menu. The rules op refuses what is illegal and the strip says why. Tested against a SCRATCH copy of the book and a fake window (pick.txt files written by hand; no live state touched), hand values set first: far enemy refused (`Not next to each other`, no row), hedge refused (`A hedge is in the way`, no row), adjacent enemy `BOOP | 2 | 0 | 5 | 2 | 1`, free square `HOP | 3 | 0 | 1 | 2`, then the automatic `END | 4` and the buddy's rows. Negative control: the previous driver source on the same script writes only `NEW`. The scratch script is in /tmp, NOT a harness case yet (house rule: it should become one). Not tested: a real X click. The engine decides a Tmoji's team by the half of the board its start square is in (`2*y < H` is blue), not by the colour column of start.txt.
- **Still open (found 2026-12-28 by reading `khtpm_core_render.c`):** a real right-click on the board canvas opened LyfeDesk's "empty click" menu, not this one. In the shared renderer's button-3 branch (~line 16843) a click counts as a board click only when the canvas is a nav item with id `view`; otherwise it falls to `kh_open_cli_io_context_menu`. The generic fix (a canvas right-press on a `pchq-board` window never opens that menu; the click is already published for the painter) needs a rebuild of the shared renderer and reaches only NEW windows.
- **LyfeDesk empty-click menu suppressed on board canvases (2026-12-28, source change + rebuild, NOT yet tried with a real right-click):** `khtpm_core_render.c` button-3 branch: `if (!hit && strstr(g_chtpm_path, "pchq-board.xhtpm") && kh_canvas_hit(x, y)) return;` (generic, no project name). Built with `build_core_render.sh` through `cpu_gate`; the new binary is 541,888 bytes against 536,536 for the Dec 25 one (the tree held newer renderer source than that binary, so it carries other changes too; the old binary is kept at /tmp/gp/khtpm_core_render.before, sha c5d1e86a43ecdfcd, and a reboot wipes /tmp). Only NEW windows run it; a new extra window (#2457252, instance 1798450763-2456921) was opened on Tmojio with the same commands as before, then `hud_op page` by hand. The `open_board.sh` per-window ctx fix WORKED for this extra window (its layout has `state/ctx.txt` and its own `ctx_menu.chtpm` path with no hand edits). `last_book.txt` restored to its original hash prefix ef9b429ef334ab.

## 17. Tactics controls: command menu, house Move range placer, Skills, Items (2026-12-28; the Move range RAN in a window, the click paths below were NOT clicked by me)

- **Flow (owner: "real tactics controls, like move, skills, inventory"):** click your own Tmoji (or the strip's Move / Skills / Items / Wait) and the in-canvas menu offers Move, Skills, Items, Wait. Move opens the HOUSE move-range placer; Skills lists Boop and highlights the foes it may boop in red; Items lists Snack; Wait ends the turn. Keys: `M` Move (again cancels), `K` Skills, `E` (Shift+E) Items, Space Wait. Skills has ONE entry and Items ONE entry because Boop and Snack are the only rules that exist; role skills and a counted bag are new rule ops (each with a case), not built.
- **The rules answer the range, the UI never guesses:** `tmojio reach <id>` prints `REACH | id | x | y` for every legal hop square and `tmojio targets <id>` prints `TARGET | id | t` for every Tmoji it may boop; both ask `hop_why` / `boop_why`, the same checks the live hop and boop use. Case `tmojio_rules` section F (hand values set first: 9 squares for the blue flame on the case start, no hedge, no taken square; one target; none for a Tmoji with nobody beside it; none for the side not on turn): 36 pass 0 fail; a mutant without the hedge check made reach 11 squares and failed the two reach checks, source restored by hash.
- **Move = the house range finder (owner: "clicking Move should open the move range placer"):** the driver writes `pieces/display/move_range_matrix.txt` ('#' = a square the RULES allow, centred on the origin) and `move_range_entity.txt` (`entity=rig:blue_helper_3`) for each Tmojio window: the one switch the renderers and the engine's Esc read (`bv_move_range.c`). The origin falls back to the window's xelector, so Move also possesses the active Tmoji. The flat painter drew the house range only when NO painted page is shown; `p2d_range_token` lets it draw for a `rig:` entity, so the range shows over the painted meadow (seen: yellow squares round the active helper, hedges and the buddy's square excluded, photo opened). The house flow is select then confirm: the first click on a yellow square selects (the renderer arms the green placer), a second click on the SAME square hops (the rules decide); a click outside, a right click or Esc cancels (the driver notices the range files gone). `bvr_confirm` queues a piece move into `pieces/<entity>/`, which does not exist for a token, so it writes nothing (`mvr_queue_write3` only does fopen).
- **Skill Boop highlight:** `<desk>/hilite.txt` (rows `x y r g b a`, a PROJECTION like events.txt, runtime, not committed) drawn under the sprites by `p2d_hilite_flat`; STOPGAP beside the house range finder, which has no "foe" layer; remove when it has one.
- **NOT tested by me:** a real click on Move, the two-click confirm, the Skills and Items menus, Boop mode, K and E keys. Only `cmd_move` (the command the Move button runs) was sent and photographed. Another session also changed `pick_one` (left click acts directly: 479d28ced); the tactics layer sits on top of it.
- **A guard action happened (02:01):** I compiled the painter with freetype through `cpu_gate` while several 3D engine windows were open and Chrome was busy; the machine read 100% busy (normal about 26%), the guard acted, and the editor windows closed. My footprint: next time stop the engines first (`cpu_gate --stop-engines`) or compile with no window open.

### 17b. One menu for every Tmoji, right-click highlight, the bottom bar (2026-12-28; seen in a window unless it says NOT)
- **One menu (owner: "all entities should have the same menu for now, show their sprite in the ctx + name like on lyfedesk"):** every Tmoji, blue or buddy, opens the same in-canvas menu: the house header shape (`pc_entity_ctx.sh`: an item `sprite-inline sprite-big` with the unit's own frame), its name, team and hearts, then Move / Skills / Items / Wait, which act on the Tmoji you drive (the menu says "you drive <role>" when you opened a buddy). Photographed for a blue and a buddy helper.
- **Sprite files:** `@.apps/tmojio/sprites/Monster_<idx>_2_1-bgr.png`, the 48x48 frame (index, facing down, middle step) cut from the Monster sheet; the six that chimochio also holds were pixel-identical before conversion. TRAP: the menu's sprite loader reads BGR byte order (the hotbar files are `*-bgr.png` for the same reason); a plain RGB file drew red and blue swapped (a purple Tmoji came out pink with a cyan crest). The files are flattened on the menu row colour because the loader ignores alpha.
- **Right click highlights (owner: "it should auto highlight them"):** `highlight()` in the driver: a Tmoji you can drive is taken (possessed, white frame, active); a buddy or a sleeper gets the free-look frame moved onto its cell and control does not change (photo: thin frame on the buddy, the white base still on the blue helper).
- **Bottom bar (owner: "all entities on screen should be in the bottom tb like usual"):** `write_desk` writes `<desk>/bar.txt` beside `events.txt` (a projection of the same units, TAB rows `id name x y trigger hp`, hp = ko asleep / low at one heart / ok): the projector turns it into the strip's `ent_N_*` rows and the bar draws "N Name (team)" with a health bar (photo: Flame grey asleep, Leaf and Splash with three green pips). Case `tmojio_rules` section G (hand values from the start rows; the negative check was mutation-tested: without the `events.txt` name guard it fails). TRAP: the id column must be numeric (the projector parses `%d`) and the strip looks a `sprite.csv` up by that number in `#.desktop/entities/<id>`, so ids 1, 2, 3 showed a squid on the Leaf; ids are `7000 + unit`.
- **NOT done / NOT verified:** (1) only about three entries fit beside the editor's fixed cells; the `-` and `+` cells are the strip's own scroll, I did not press them. (2) A real mouse click on a strip entry: a relay click only moved the nav highlight; the house `selev` would open the HOUSE entity menu (`pc_entity_ctx.sh`), not this shared menu, so strip clicks need routing to the driver (not built). (3) Real Tmoji faces in the strip need a PNG to `sprite.csv` converter (the format is `# resolution=N` then N*N `r,g,b,a` rows; `sprite_csv_op` converts a SPRITE pdl, not a PNG): not built. (4) The hp `low`/`ko` mapping has one photographed instance (Flame asleep) and no hand-valued case row.

### 17c. CPU: the driver was at 75% of a core, fixed (2026-12-28; MEASURED idle with a live game, see CPU-OPTIMIZATION-PITFALLS item 39)
The owner saw the window's CPU as abnormally high. It was this driver: it counted closed windows' instance folders (which still said tmojio) and compared every window with one global possessed unit, so it re-projected every tick. Now only a live window counts (its `module_parent.pid`) and possession is remembered per window. Before: driver 3.7 s CPU per 5 s, projector 26%, renderer 31%. After: driver 0.4-0.5% of a core at 10 wakeups per second, projector 0%, renderer 1-2%. What a Tmojio window costs now: idle (game live, nobody touching it) about 0.5% for the driver plus the renderer's 1-2%. NOT measured: sustained clicking, and the 3D view. Open: a case that starts the driver with a stale and a live instance and fails on the old code.
