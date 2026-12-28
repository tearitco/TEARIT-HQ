# Emojio: the live city (plan, 2026-12-28, DESIGN ONLY: nothing below is built unless it says BUILT)

Owner, 2026-12-28: "another emo ... actual emoji representations like cops, firefighter, nurse ... use Kenney assets or something so 2D/3D/RPG sprites look like our RPG theme. Emo won't be a single board: a big sprawling city in LIVE mode, like RTA, cars driving, people going in and out of buildings. The buildings are teleport-io buildings, pets-like: buying, selling, trading, eating, sleeping, working, fighting in designated arenas in tournaments, fighting pets. Swarm the free workers and the other computers. Use the 2D window scrolling from the other app, show the world map in the menu, build out the kind of game mechanics in the secrets, and the entities should BUILD the city as they go, like Minecraft / RimWorld. Leave the other lines alone for now."

This supersedes the text-only Emojio slice in `CHIMOCHIO-AND-EMOJIO-GAME-DESIGN-BIBLE-...` Part C (the glyph table, projector and parser stay useful as a SECOND front end on the same ledger). Privacy: this file names no lore; the bible it points to quotes unpublished notes. Worker briefs carry generic mechanics only (hunger, sleep, shop, arena), never lore names.

## 1. What the house already has (search done 2026-12-28: reuse, do not rebuild)
| Need | Exists | Where |
|---|---|---|
| Needs like a Sims piece (eat, sleep, hp), law and crime with fines, market and prices, trade, bank, ladder (Elo) and brackets, pets, FSM phases, AI personalities | BUILT as CLI ops that DERIVE from a ledger | `@.apps/chimochio/ops/chim_life_op`, `chim_law_op`, `chim_market_op`, `chim_trade_op`, `chim_bank_op`, `chim_ladder_op`, `chim_pet_op`, `chim_fsm_op`, `chim_clock_op`; `&.widgits/_shared-lib/ops/brain_op`, `shop_op`, `trade_op`, `bank_places_op` |
| City chunks from a seed, wanted level, police pursuit, traffic loops, damage, repair, lights, building models | BUILT (free-worker drafts, read and accepted) | `@.apps/0_the_title_screen/ops/{city_gen_op,wanted_op,cop_op,traffic_op,damage_op,repair_op,light_op}`, jobs `b_*.job.pdl` (apartment, bank, firestation, garage, hospital, hotel ...); RTA: `@.apps/rta/ops/{traffic_loop_op,traffic_events_op}` and `board_city.pdl`, `road.grid` |
| A 2D window that scrolls and zooms | BUILT in the shared painter | `&.widgits/board-viewer/ops/bv_render_2d.c` (page wider than the window scrolls, `+` and `-` set `view_2d_zoom` 0..5, the view follows the selector; also used by rpg-space and Teropoly) |
| A live driver with a clock, pages that follow the base window, a shared right-click menu with portraits | BUILT | `@.apps/tmojio/ops/tmojio_driver.c` (page follow, D298), `tmojio_portrait_op` |
| Doors that go to an interior (pets-like) | BUILT in rpg-pet | `@.apps/rpg-pet/rooms.pdl`, petslike_core verbs |
| Event pages, blueprintz, vox builder, units that place blocks | BUILT / partly | `vox_op`, `blueprintz`, `rmmc` verbs (place, dig) |
| Free-worker swarm | BUILT | `oc_job_op` (Mac opencode), kilo on the desktop (`jb@10.0.0.187`), skill `cline-free-worker` |
So Emojio is mostly a **live layer** (a world tick, pathing, a build queue) that CALLS those ops, plus content (sprites, buildings).

## 2. Shape (design-choice test, answers in D299)
- **One book `emojio`** (`@.apps/emojio`), own ledger (`<games>/emojio/ledger.txt`, append-only), own driver, own feed. Chimochio ops are called, never copied. Chimochio stays the turn-based classical game; Emojio is the live world.
- **Pages:** `city` (the big outdoor map, scrolling 2D, later the same data in 3D) and one INTERIOR page per building kind (`home`, `shop`, `work`, `arena`, `market`, `clinic` ...). A building is a door tile on `city` that TELEPORTS the entity to its interior page (the "teleport-io" idea); the interior runs the pets-like verbs (buy, sell, trade, eat, sleep, work, fight). Interiors are small pages (reuse the `tmojio` page-follow pattern: one ledger, one page played at a time per window, but the WORLD keeps ticking for all entities from the ledger).
- **Ledger rows are the only state** (no ghost data): `SPAWN`, `MOVE`, `ENTER`, `LEAVE`, `NEED`, `BUY`, `SELL`, `WORK`, `FIGHT`, `DESIGNATE`, `BUILD_STEP`, `BUILT`, `CRIME`, `FINE`. Everything on screen (`events.txt`, the world map, cars) is a PROJECTION rebuilt from the ledger.
- **Every rule is an op** (D92): pure op + CLI + RULE rows + harness case + event page. Numbers in `rules.pdl`.
- **Live clock:** one tick per second of real time (a RULE row), the driver appends tick rows, a day is a RULE number of ticks; light and traffic ops derive from the tick.
- **Cost rule:** idle cost near zero; the tick work is bounded per tick (a cap on entities moved per tick, RULE row) so the weak machine holds under 10 percent.

## 3. Entities build the city (RimWorld and Minecraft in one loop)
1. A **demand op** reads the ledger (homes full? jobs short? shops missing? arena missing?) and appends `DESIGNATE | <kind> | <lot>` rows (the city's wish list; a player can add one by hand, same row).
2. A **lot op** picks the lot (zoned land next to a road, not claimed) deterministically from the seed and the ledger.
3. Entities with the builder job **claim** a designation (`CLAIM`), walk there (path op), spend materials (`BUY` from a yard or `GATHER`), and append `BUILD_STEP` rows; when the steps reach the kind's cost, `BUILT` appears and the building's door and interior exist. Materials are RULE rows per kind (a house needs wood and stone units, a hospital more).
4. The **building models** are the existing `b_*` voxel jobs and the Kenney-style assets (section 5); the painter draws a building as its footprint tile plus a sprite, the 3D view as the model.
5. Crime and law (`chim_law_op`), fines only, no prisons (the first answer in the bible; owner may change it), wanted level and cops (`wanted_op`, `cop_op`).

## 4. The map and the screens
- **Scrolling 2D:** the shared painter already scrolls, zooms and follows the selector. The city page is a big page (target 128 by 128 cells first, chunked later by `city_gen_op`); nothing to build for scrolling except a cap test on the page size.
- **World map in the menu:** a new pure op `emo_map_op` turns the ledger into a small picture (one pixel per cell: roads grey, homes blue, shops yellow, arenas red, entities white dots, the viewport as a box) written to a PNG the menu shows, and a row-text form for the terminal front end. A click on the map (nav number) moves the selector there.
- **Right-click menu** like Tmojio: an entity's portrait, name, job, needs, current plan, and the verbs (follow, assign job, designate).
- **Text front end later:** the glyph projector and parser from Part C of the bible, on the same ledger (accessibility, AI agents, chat).

## 5. Sprites and models (owner: Kenney or similar, RPG theme)
- Profession roster from `#.NNEST_ASSETS/unicode-emoji/emoji-test-17.0.txt` (police officer, firefighter, health worker, judge, cook, mechanic, pilot, farmer, construction worker, scientist ...). Emoji names are public data.
- Art: the RPG Maker `People1-4`, `Actor1-3` sheets (already in the house) cover civilians and one uniformed type; missing professions come from ONE CC0 pack (Kenney or Quaternius, licence file read first), converted by a small sheet-converter op to the 144 by 192 character layout. Two steps: (a) a web check of exact pack names and licences, (b) the converter op with a case. Open: the owner's choice between the RPG Maker look and the Kenney look (asked 2026-12-28).
- Buildings: reuse `b_*` jobs; extra kinds (arena, market, clinic) as new `b_*` jobs on the swarm.

## 6. Swarm waves (every job = pure op or data, hand values from an independent oracle, `oc_job_op` recipe, a judge that builds with -Werror and compares; I read every line, add a negative case per robustness hole)
| Wave | Job | Judge hand values from | Lane |
|---|---|---|---|
| 0 | `emo_path_op`: shortest walk on a char grid (roads and doors passable), deterministic tie-break | small grids solved by hand | Mac opencode (PILOT) |
| 1 | `emo_plan_op`: what an entity does next from needs, hour and a table (eat, sleep, work, shop) | a decision table computed by awk | Mac |
| 1 | `emo_lot_op`: next lot for a DESIGNATE, from seed, roads and claims | grids by hand | desktop kilo |
| 1 | `emo_demand_op`: city counts to DESIGNATE rows | counts by awk | Mac |
| 2 | `emo_map_op`: ledger to the world-map picture and text | byte-exact against a hand picture | Mac |
| 2 | `emo_tick_op`: one world tick (move up to N entities one step along their path, advance needs) calling plan and path | two-entity scripted world | me (integration) |
| 2 | sheet converter and portrait cutter for the new sprites | pixel hand values | desktop kilo |
| 3 | building interiors as pets-like pages (home, shop, work) from `rooms.pdl` patterns | data checks plus a photo | Mac and kilo |
| 3 | arena and tournament: brackets from `chim_ladder_op`, fights through the existing battle ops | bracket hand values | me |
| 3 | driver `emojio_driver` (live tick, page follow, feed), painter hooks (building sprites, car sprites) | photos opened | me (engine and renderer code stays mine) |
Machines: the Mac (`lfs.master@10.0.0.144`, opencode, up and light at 2026-12-28), the desktop (`jb@10.0.0.187`, kilo, slower), this machine only for judging and my own code. The old debil address now belongs to the Windows machine: do NOT use it as a worker.
Rules that stay: scratch copies only, a worker never gets lore, unpublished notes or user data; a worker-written fixture is not an oracle; read every line; kill by exact pid.

## 7. Not decided (asks)
1. Art look: RPG Maker look or Kenney look (default: RPG Maker look, fill gaps from one CC0 pack).
2. Arrests: fines only (default) or a court and dungeon.
3. Day length: 12 or 24 hours; tick rate (default 1 tick per second).
4. First city size (default 128 by 128 cells, 20 to 40 entities, 8 building kinds).
5. Whether this plan file may be published (it names no lore, but it points to the private bible): default NOT pushed until the owner says.

## 8. Status log
- 2026-12-28: plan written; reuse search done; no code yet.
- 2026-12-28 (later): BUILT and RAN, shown in a real 2D window (book:Emojio page:city, an opened photo): `@.apps/emojio` (kinds, jobs, rules, game, rooms, state), `emojio_gen_op` (65 by 49 city, 192 buildings, 8 kinds, case `emojio_gen` 14), `emojio_world_op` (init, tick, desk, state over one ledger, case `emojio_world` 31, five mutants caught), `emojio_driver` (ticks once a second only while a window of the book is visible; its own feed panel), `emo_path_op` (wave 0 pilot: ACCEPTED from the Mac model iceman-free after one model returned nothing, 275 lines read, no defect; case `emo_path` 26; refactored by me into the function `emo_path_route` that the world op text-includes, ledgers byte-identical over 40 ticks).
- Footprint measured (producer: driver running, one visible 2D window, 1 tick a second, 27 people): driver 9.0 percent of a core with a fork per person per tick, 1.7 percent after the in-process route; the window about 7.5 percent.
- Stand-ins and gaps: the plan is a fixed list of kinds per job (wave 1 `emo_plan_op`); people do not block each other; no entering of interior pages yet (a building is a door that hides the person); no building by entities yet (waves 1 and 2); no world map in the menu yet; the ledger cap is reached after about 1.7 hours of visible play (snapshot op not built); the editor does not start the driver by itself for this book (Play button path untested, the driver was started by hand for the demonstration); no firefighter or true nurse sprite (needs the CC0 pack).
- 2026-12-28 (guard incident, fixed): the CPU guard reset at 12:35 (it ended the Emojio window and `emojio_driver`; the table showed the driver at 54 percent, not reproduced on a calm machine: 4.3 percent of a core with the real 2.1 MB ledger, children included, so the 54 percent is unexplained; throttling is only a hypothesis). Changes: `emojio_world_op` got `step` (tick, desk and state in ONE process, one replay a second instead of three) and LEDGER ROTATION (RULE `rotate_bytes` 262144: snapshot rows INIT, TICK, SPAWN and SYNC per person; old file kept once as `ledger.txt.old`; the 4 MiB cap is no longer reached); `emojio_driver` rests while the guard's own sample (`&.hq-apps/proc-mon/state/cpu_guard_last.txt`) says busy 50 percent or more or 80 C or more, a sample older than 30 s counts as unknown, feeds every 5 s, wakes twice a second, writes `tick_stats.txt` every 10 s. RAN: old and new world binaries give byte-identical ledgers over 60 ticks; a rotating world and a plain one give identical state and desk (checked at tick 3, 12 and 60); cases `emojio_world` 41 and `emojio_driver_rest` 10, mutants caught (no rotation, step that does not tick, snapshot that drops the step count, feed on every tick, stale sample treated as hot); measured on a copy of the real ledger with children and wakeups: 4.3 percent before, 0.4 percent after (producer: driver running, one scratch window, 27 people, rest not triggered). NOT verified: the driver started by the editor's Play button, the window renderer and the editor's `prisc+x` cost (28 percent and 27 percent in the guard sample: untouched, feed rewrite now every 5 s is a hypothesis for lowering it), a live window next to a browser after this change, Windows.
