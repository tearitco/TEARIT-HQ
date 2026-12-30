# Game design and game feel: the tools the house already has (2026-12-28)

Owner, while Tmojio got its first controls: "in house xelector / possession ... use that to make the pieces even more interactive", "there's also placing grid etc, use what house already has, that's your research", "research and document all the tools for game design and feel house already has".

**How to read the status column.** RAN = I ran it or watched it run in a window today (2026-12-28). READ = I read its header or source today; I did NOT run it, so treat it as "exists, as described by its own comment". A harness case name is the existing test, not something I re-ran. Paths are from the house root `44.xyz.01.00/` unless they start with `!.HQ-IQ-BOOK`. Companion index of controls and cameras: `02-architecture/FEATURE-INDEX-CHECK-BEFORE-BUILDING-2026-12-01.md`; the 93 controls: skill `controls-checklist`.

## 1. Select, possess, cursor (the xelector)

| Tool | What it does | Where | Status |
|---|---|---|---|
| xelector (the cursor piece) | arrows move it; `possessed_id` in `pieces/xelector_01/state.txt` says what it controls; when a token is possessed the cursor sits on the token's cell and follows it | `&.widgits/board-viewer/ops/bv_menu_input.c`, `bv_render_3d.c` (`load_xelector`) | READ |
| Enter on a token cell | possesses ANY events.txt row name not starting with `!` (a `!` row is a prop, never possessable) | `bv_menu_input.c` `desk_token_at` | READ |
| `]` and `[` cycle | possess the next / previous token, but ONLY rows named `rig:<something>`, in file order; the cursor jumps to its cell | `bv_menu_input.c` `desk_tokens`, `possess_cycle` | READ |
| GAMEKEY rows | while a game-driven token is possessed, listed keys (arrows 1000-1003, space, b, g, m, digits) go to the game's relay file and do NOT move the cursor | `@.apps/rpg-edit-hq/rpg-edit-hq-pchq/pieces/system/keybinds.pdl`, `bv_menu_input.c` ~831 | READ |
| `auto_possess=<token>` | a cells.txt header line: a fresh window of that page possesses the token once (huum uses it); I added it to the Tmojio page and it did NOT possess in an already-open window, so it is unproven for a reused window | `bv_render_3d.c` `xel_auto_possess` | READ + a failed try |
| last key per window | the engine writes every key it receives to `<session>/pieces/display/last_key.txt` (key, name, action, stamp, count); a driver can watch it with no possession | `bv_menu_input.c` | RAN (Tmojio keyboard, commit 30945b6c0) |
| relay input | `#.desktop/entity_menu_history/<window pid>.txt`: `MOUSE_EVENT: 1 x y 0`, then `1 x y 1`, then `1 x y 0` is a click (the two-step form did nothing); arrows via the window relay did not reach the engine, but a raw engine code (`1003`) written to `<session>/pieces/apps/player_app/interact_relay.txt` did | skill `user-control-troubleshooting` | RAN |

**Trap (found today):** token names double as sprite-sheet names in a 2D events row, so eight pieces sharing the sheet `Monster` are ONE token to the xelector (cursor-follow finds the first row of that name). Give each piece a unique `rig:` name and map the sheet separately (see section 7).

## 2. Place, grid, stamps, level making

| Tool | What it does | Where | Status |
|---|---|---|---|
| Brush placer | a brush armed in the palettes bar (`board/state/brush.txt`) is placed as a furniture row: Enter in brush mode appends `x y z` to `<session>/pieces/display/place_requests.txt`; the editor polls it; the sprite becomes a one-tile sheet and a catalog row; undo is a REMOVE row, move is a MOVE row; refused unless the board shows the app's own book | `&.widgits/_shared-lib/petslike_placer.c` (text-included), verbs `voxel <x> <y>` and `place <id> x y` in `@.apps/rpg-edit-hq/ops/rpg_edit_hq.c` | READ; cases `live_place_and_move`, `live_placer_verb` (live, need `LIVE_OK=1`), `place_piece`, `place_lock` |
| Palettes sidebar and Palette Studio | the left bar of tiles/sprites to arm as a brush; a studio window makes palettes | `&.widgits/palettes/`, `@.apps/generator-hq/ops/palette_studio_op.c`, design `PALETTE-STUDIO-WINDOW-AND-USER-CONCEPTS-DESIGN-2026-11-05.md` | READ |
| Stamp bank (Make mode) | a Mario-Maker style bank of stamps, a picked one, a cell, a place; the bar list is a per-book feed `stamps_ui.txt` | `@.apps/make_clone`, `@.apps/doom/ops/doom_stamp_op.c`, plan `TEARIO-MAKE-PLAY-LEVEL-EDITOR-AND-PLATFORMER-PLAN-2026-11-09.md`; case `doom_stamp_place` | READ |
| Copy, decor, hero, lock | copy a desk (`desk_copy_op`), put rugs/lamps by rule (`decor_place_op`), place a hero (`hero_place_op`), lock a placement (`place_lock_op`), place a window (`window_place_op`) | `&.widgits/_shared-lib/ops/`, `@.apps/doom/ops/` | READ; cases `decor_place`, `hero_place`, `place_lock`, `window_place` |
| Tile picker | `tp_set_brush`, `tp_place` (map), `tp_place_desktop` | `&.widgits/tile-picker/` | READ |
| Event editors | blueprintz (book, pages, events; the compiler) is the book tool; `event-ez` is a simple RPG-Maker-style event list; `event-editor` is design | `&.widgits/event-ez/HOW2_USER_GUIDE.md`, memory `project-blueprintz-is-the-book-tool` | READ |
| Page cells | `cells.txt` + `cells.rgba` atlas (`1,0,1` = tile 1, level 0, height 1), `map.txt`, `events.txt`, `extrusion.pdl`, `skin.txt` | any `*-pchq/pieces/system/maps/<book>/<page>/` | RAN (Tmojio meadow) |
| Controls rows for building | place / select / move / scale / rotate / copy as numbered checks with harness names | `&.widgits/controls-check/controls.pdl` (`build.*` rows) | READ |

## 3. Rules and mechanics as ops (every rule is an op, D92)

| Tool | What it does | Where | Status |
|---|---|---|---|
| `rule_*_op` (13) | pickup, stomp, spawn, win, goal, coin, brick, fall, fireball, food, input, patrol, teleport: one pure rule each, with a CLI face for harness, event page and AI | `&.widgits/_shared-lib/ops/rule_*_op.c` | READ (6 headers) |
| `mech_new_op`, `mech_step_op` | generate a mechanic from args (verb row, event page, RULE rows, a failing-capable case, a concept proposal); the generic spend/gain/cap step | `&.widgits/_shared-lib/ops/` | READ |
| `game_new_op` | game foundation generator: `new <name> --kind ledger/realtime/editor`, data templates on one `game_core` | `&.widgits/_shared-lib/harness/ops/game_new_op.c`, guide `GAME-FOUNDATION-GENERATOR-HOW-TO-AGENT-GUIDE-2026-11-09.md`, case `game_new` | READ |
| Mechanic ops of the title book | `damage_op`, `wanted_op`, `cop_op`, `traffic_op`, `repair_op`, `light_op`, `city_gen_op`, `terrain_op` | `@.apps/0_the_title_screen/ops/` | READ |
| Physics | `phys_field_op` (gravity-field body step), `lever_op` (simple machines), `&.widgits/physics-nodes/` | `&.widgits/_shared-lib/ops/`, `@.apps/simple-machines/ops/lever_op.c` | READ |
| Life layer | needs, rates, effects on a slow cadence | `life_op.c` | READ |
| `brain_op` | the ONE shared AI chooser: scores `legal` ACT lines by a personality's WEIGHT rows, picks an action; knows no rules; linter `brain_lint` | `&.widgits/_shared-lib/ops/` | READ |
| `selfplay_op` | plays a game many times through its rules op (fork/exec) for balance and training rows | same | READ |
| Ladder and clock | Elo (start 1200, K 32) derived from finished ledgers; bank plus increment per completed turn, flag at 0 | `@.apps/chimochio/ops/chim_ladder_op.c`, `chim_clock_op.c` | READ |
| Save and load | 16 slots (`game_slot_op`), content-addressed snapshots with a real restore (`game_snapshot_op`) | `&.widgits/_shared-lib/ops/` | READ |
| Terrain | Perlin relief and skirts for rolling land | `terrain_relief_op`, `perlin_op` (case `terrain_relief`) | READ |

## 4. Game feel (what the player sees, hears and feels)

| Tool | What it does | Where | Status |
|---|---|---|---|
| Event sprite frames | an events row is `x y r g b sheet index dir pat`; `dir` and `pat` choose the walk frame, so a changing `pat` animates | page `events.txt`; my 2D blit `p2d_event_sprite` in `&.widgits/board-viewer/ops/bv_render_2d.c` (opt-in marker `sprites2d.txt`) | RAN |
| `particle_op` | stateless emitter (smoke, fire; 7 preset kinds in the title book data) for a game | `@.apps/0_the_title_screen/ops/particle_op.c` (case `particle_op`) | READ |
| `vanim_op` | the `.vanim` animation file format and reader (free-worker draft, accepted); `vanim_wound_op` | `@.apps/doom/ops/` (case `vanim`) | READ |
| Held-item swing | `held_stamp_op` stamps "an action just happened" so the first-person hand animates (stateless engine) | `&.widgits/_shared-lib/ops/held_stamp_op.c` | READ |
| HUD meters | `hud_op`: hearts/food glyph meters, counts, numbers, clickable BUTTON rows, ICON rows; `hud.pdl` per book; `hud_op page` rewrites a window's `hud_ui.txt` | `&.widgits/_shared-lib/ops/hud_op.c` | RAN (Tmojio `hud.pdl`) |
| Game feed | the strip (`gmbar_*`), the roster and chat panel (`gml_*`, `gm_chat_title`), the popup (`gm_pop` truthy), per-book at `state/feeds/<book>/game_ui.txt`; load order puts `hud_ui.txt` LAST | `@.apps/rpg-edit-hq/board/pchq-board.xhtpm` (`vars=`) | RAN |
| Cameras and shots | `board_ctl camset/camera/snap`, `board_shot_op`, `board_batch_op`, `frame_ascii_op`; presets in `camera_presets.pdl` | `&.widgits/board-viewer/tools/` | READ (skill `board-fast-driving`) |
| Sound | the 3D engine and `rmmc_pick_op` reference sfx; `music_daemon` plays music; `audio_fx` changes a voice; `sfx_mix_op` puts timed effects under narration (videos) | `&.widgits/music-daemon/`, `&.widgits/_shared-lib/ops/`, chapter `19.audio` | READ; in-game sfx for a NEW game not checked |
| Video effects | `fx_op`: red circle, arrow, highlight frame (after-effects); `clip_motion_op` motion numbers | `&.widgits/_shared-lib/ops/` | READ |
| Layout and icons | `layout_check` validates any `.xhtpm` (catalog of every tag); `emoji_icon_op`, `glyph_sheet_op`, `sprite_*` ops turn an emoji or csv into a sprite | `@.apps/layout-studio/`, shared ops | READ |
| Skins and bodies | `doom_skin_op`, `anatomy_skin_op`, rigs (`rig_expand_op`, `rig_color_op`), baked voxel monsters, MakeHuman | skill `voxel-triangle-anatomy-assets` | READ |
| Tutorials | a tutorial is DATA (`tutorials.pdl` + lesson `.pdl`) read by `harness_menu_op tutorials`; videos film themselves (`tutorial_shoot_op`, `tutorial_video_op`) | `@.apps/fx/tutorials.pdl`, AGENTS route row | READ |

## 5. Test and drive (the judge)

`harness_case_op` (pal + case `.pdl` + C ops, no Python, no new `.sh`), `relay_drive`, `dump_frame_png_op`, `play_shots_op` (play a game with its real verbs and photograph each step), `controls_check_op` (gate before building on a control), `tool_log_op`, `tool_score_op`, `tool_ab_op`, free-worker ops `cline_job_op`, `oc_job_op`. Rule: a changed value is not the picture; open the PNG.

## 6. What Tmojio uses now, and what it should adopt next

| Need | Now | House tool to adopt (no new engine rule) |
|---|---|---|
| Pick and drive a Tmoji | key `1`-`4`, strip buttons, last_key polling | possession of unique `rig:` tokens: Enter on a Tmoji or `]` `[` cycles, cursor follows, GAMEKEYs hop; HUD shows `poss` |
| Aim by cursor | none | free cursor on an unpossessed board: Enter on an enemy next to the active Tmoji boops, Enter on a legal empty square hops (the cursor cell is `pos_x`, `pos_y` in the window's xelector state) |
| Make levels | hand-written `map.txt`, `cells.txt` | brush placer + palettes bar + stamp bank; hedge and gate as stamps; `desk_copy_op` to clone a page |
| Boop, nap, win feedback | a text line | `particle_op` bursts, `pat` frame change, a `vanim` pose, `hud_op` hearts meter, an in-game sfx |
| Buddy personalities | one scorer in `tmojio.c` | `brain_op` WEIGHT rows (a personality is data) and `selfplay_op` to balance |
| Elo, clocks, medals | web mock-up only | `chim_ladder_op` and `chim_clock_op` reading the ledgers |
| Save and load, ez controls | ledger only | `game_slot_op` / `game_snapshot_op` |
| Kid onboarding | none | `tutorials.pdl` with a step-by-step lesson |
| New mechanics (capture, trade) | none | `mech_new_op` skeleton, one op + case each (D92) |

## 7. The possession plan for Tmojio (steps 1, 2 and 4 built 2026-12-28 for `]` and 1-4, see the Tmojio design doc section 15; Enter-on-cell and free-cursor targeting NOT built)

1. `tmojio desk` writes `rig:blue_flame`, `rig:blue_leaf`, ... instead of the sheet name; a marker line in `sprites2d.txt` (`rig_sheet Monster`) tells the 2D painter which sheet to blit for a `rig:` row. The hand values of case `tmojio_rules` section E (the projection) change with it and must be recomputed BEFORE the run.
2. The driver reads the window's xelector state: `possessed_id` of the form `rig:<team>_<role>` makes that Tmoji the active one; no possession means the cursor is free and Enter acts on the cursor cell.
3. Keep the strip and the number keys as a second route, so a child who never presses Enter can still play.
4. Verify as the owner would: a new window, `]` and Enter on a Tmoji, a photo of the cursor on the active piece, then a hop.

Open question for the owner: when a Tmoji is possessed, should the hop keys be the arrows only (GAMEKEYs, cursor locked to the piece), or should the free cursor also stay on screen so a click can target an enemy?

## 8. Not covered (do not assume)
In-game sound for a NEW book (only engine references and the video tools were read), the stamp bank on a non-Teario book, whether the palettes bar arms brushes in a book that has no furniture catalog, and the live placer cases (they need a real window and were not re-run).

## 9. What the owner expects of a game's controls and feel, and what building Tmojio's controls taught (2026-12-28; his words are quoted, the rest is RAN unless marked)

**His words, in the order he said them (the whole brief):** "interactive asap (move tmojis, view menus, stats etc), should be playful even if not understood" · "use the in-house xelector / possession to make the pieces even more interactive" · "there's also placing grid etc, use what the house already has, that's your research" · "should be a selector on screen or say who's possessed, there can be text on screen through the hud; look at the rmmc / doom controls better" · "when I right click an entity a context window should pop up like on lyfedesk entities, but in rpg-edit" · "mouse click should highlight the entity, right click should open the in-canvas context menu (not on the desk window, in a canvas-drawn square)" · "put it on the right side, not overlapping the bottom hotbar", "a bit thinner" · "I wanna see real tactics controls, like move, skills, inventory" · "clicking Move should open the move range placer" · "all entities should have the same menu ctx for now, show their sprite in the ctx + name like on lyfedesk" · "when I right click a new entity it should auto highlight them" · "all entities on screen should be in the bottom tb like usual".
**What that adds up to (the standard to build to):**
1. **Reuse the house control, never invent one.** Every request above named an existing house mechanism: the xelector and possession, the in-canvas `ctx` overlay, the move-range placer, the bottom bar's entity strip, the HUD feed. I lost time each time I built a stopgap first (a green `hilite.txt` before using the range finder; a hand-made menu before reading `pc_entity_ctx.sh`). Read section 1 to 4 of this doc FIRST, then build only the missing adapter (here: the driver, a `bar.txt`, a `rig:` entity name).
2. **Every unit must be reachable three ways:** a click (highlight), a right click (the one shared menu), the bottom bar (it lists everything on screen). If a thing is on the board and not in the bar, it is a bug to him.
3. **The picture is the proof.** He tests in his own window, with his own clicks. A state value, a ledger row or a passing case is not "works"; open the PNG (AGENTS.md "Test the OUTCOME"). I found six visual bugs only by looking: the menu title cut off, a 400 px wide menu, red and blue swapped in a sprite, a squid drawn for a Leaf, a label drawn over a sprite, an empty `[ ]` box where a hidden menu had been.
4. **Playful and legible beats complete:** the first thing he asked for was something to poke at; the rules op answers "which squares are legal" so the UI highlights only true choices (reach and targets), and Skills / Items list only what exists (Boop, Snack), never fake entries.

**Feel and FX: what exists to reuse, and what Tmojio does NOT have yet (the honest gap):**
| Feel | Reuse | Tmojio today |
|---|---|---|
| A hop that slides, a boop that flashes | events row `pat` animates the frame (section 4); an events row per frame is a projection of the ledger | NOT built: a unit jumps cell to cell with no in-between |
| Hit flash, damage number, screen shake | `held_stamp_op` style stamp ("an action just happened", stateless) read by the painter | NOT built |
| Particles (dust on a hop, sparks on a boop) | `particle_op` (7 presets, stateless) | NOT built |
| Sound (hop, boop, snack, win) | engine sfx references, `sfx_mix_op` (videos only checked) | NOT built; in-game sfx for a new book is unchecked |
| Selection feedback | xelector frame (free and controlling looks), the move range, the red target tint | BUILT and photographed |
| Who am I / what can I do | HUD strip and roster, `hud.pdl`, title line with the mode hint | BUILT and photographed |
| Faces and sprites in menus and the bar | `sprite-inline sprite-big` items, `sprite.csv` folders | menu BUILT (BGR files); the bar shows text and health pips, real faces need a PNG to `sprite.csv` tool (not built) |
The owner has not yet said what FX he wants for Tmojio; the table is what the house can do, not a decision. Ask him, or follow the kid-friendly, animated, playful brief of the Tmojio design doc, and add every FX as a rule op plus event page plus case (D92), never as painter code that decides anything.

**Traps learned (each cost real time; fix or avoid):**
- A relay `MOUSE_EVENT` can highlight a nav cell but does NOT run an in-canvas overlay item or produce a canvas click; only a real X pointer does. Simulate a canvas click by writing `<session>/pieces/display/canvas_click.txt` (`cx cy w h`) plus a `CANVAS_CLICK: <btn> cx cy 1` line in `#.desktop/entity_menu_history/<winpid>.txt` plus a `126` nudge, and SAY it was simulated.
- A menu sprite is read as BGR (the hotbar files end `-bgr.png`), ignores alpha, and needs an absolute path. The strip finds a sprite by a NUMERIC entity id in `#.desktop/entities/<id>`: pick ids that cannot collide (`7000 + n`).
- The in-canvas menu reparses on a CONTENT change: rewriting `ctx.txt` with the same byte count shows nothing; write tmp and rename, and make the content differ.
- A window's `hud_ui.txt` is loaded last; a stale one from another book blanks the strip. A window session keeps its OWN copy of every op: an engine or painter fix reaches only a NEW window (or an `mv` over that copy).
- Never `grep` `ps` args for a process name from the tool shell (it can match the shell; I killed my own once): select by `comm`. Never compile with freetype next to open 3D engine windows: it read 100% busy and the CPU guard closed every editor window (02:01). Stop the engines or use `cpu_gate --stop-engines`.
- A harness check can pass while unable to fail: `EXPECT_OUT` is a SUBSTRING match, and a scratch folder is not wiped between runs. Mutation-test every new check (break the source, expect a FAIL, restore by hash). I needed three rounds on one check.
- `sed` edits can silently not apply (a delimiter inside the text): `grep -c` the result every time. `Edit` needs the file read first.
- Another agent may be committing to the same checkout: stage only your own paths, read `git diff --cached --name-only` before every commit.
**Not verified:** a real mouse click on a bottom-bar entry (the house `selev` in `petslike_core.c` runs `pc_entity_ctx.sh`, the HOUSE menu, so the shared Tmoji menu is not reached from the bar yet; it needs routing, a shared-C change to ask the owner about) and the bar's `-` / `+` scroll cells.
