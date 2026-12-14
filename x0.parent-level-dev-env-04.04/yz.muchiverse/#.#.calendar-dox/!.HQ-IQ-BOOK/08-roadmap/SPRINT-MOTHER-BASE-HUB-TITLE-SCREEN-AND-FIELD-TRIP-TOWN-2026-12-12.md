# NEXT SPRINT: the title screen, the mother base hub, and the field-trip town (written 2026-12-13, filed under dec-12 at the owner's request)

**Source:** the owner's brainstorm in `/home/no/Downloads/D12-mission-brief🐌️/` (`#.post-slug🐌️.txt`, `TRY&FORCE`, the Museum of Pals mission brief `NEXT-AGENT-MISSION-MUSEUM-OF-PALS-MICRO-CITY-AND-2D-FIRST-2026-12-12.md`) and the owner's message of 2026-12-13. Labels: **SAID** = the owner's words or intent; **READ** = read in a file today; **PLAN** = my proposal, not built; **NOT VERIFIED** = a guess to check.
**Order of the day:** the hint line and the In-mode answer came first (`16.game/HUD-HINT-LINE-STANDARD-AND-WHY-YOU-CANNOT-MOVE-IN-MODE-2026-12-13.md`), then this sprint.

## 1. The game in one paragraph (SAID)
A book game called **`the_title_screen`** opens on a classic start screen with clickable options: **New Game, Load Game, Online, Options**. New Game plays a basic placeholder **cutscene**, then a **character customization** screen, then the player stands on an **oil strut** in a line in front of an **officer** who explains the day: food, physical training, a war sim, then a **field trip** to a real mission site. The player then walks around the **mother base** (a base in the ocean), goes to lunch and does the other tasks. When all tasks are done, the **man at the helipad** flies the player to the first mission. In the helicopter the player opens a **tablet** that takes up the screen and shows **one mission (two to choose from, for now)**. The field trip **teleports the player to a new map**: an **auto dealership, an airport and a small town with traffic**, entities driving the cars we made from the blueprints. Later: houses and commercial buildings go in the empty lots (from blueprints) and the entities go in and out at set times for work and sleep.

## 2. Why this shape (SAID, from the brainstorm)
- **Always have a start screen** so nobody (human, Grok or opencode) mistakes a waiting game for a frozen one. A standard "start game" mini harness or instruction would fix the confusion.
- **The helicopter is the mission menu** (the MGSV idea): you do not choose a mission until you are in the helicopter, so the game never has to "start". Missions can also be started by talking to people (the GTA idea); both paths lead to the same mission rows.
- **Copy the mechanics first, change them later** (Assassin's Creed, Clancy, Far Cry, GTA, MGSV are "one or two different mechanics" each; toggle them as data later). Do NOT build fancy NPC-AI-made missions yet: a playable super-game you can mod later.
- **GTA is free roam until a mission is prompted**; the thing that blocks the player today is controls and a missing start interface, not the lack of a game.
- A mother base in the ocean first (round or flat is a later change), a helicopter that comes to the helipad, some mooks, a few levels of the basic base. Later: horse, dog, sniper partner, the car garage level (try the cars, call the helicopter back), fob missions and fulton deployments (R and D = the WSR economy, plus civ), flight battles, PVP.
- Cars are driven by entities with drivers; keep it small but with a living city. "We never knew if we wanted cars (we want horses and mounts too); change them later."

## 3. What already exists (READ today; verify before reuse)
| Piece | Where | State |
|---|---|---|
| Book-game generator, 3 kinds (ledger, realtime, editor) | `@.apps` via `game_new_op` (`16.game/GAME-FOUNDATION-GENERATOR-HOW-TO-AGENT-GUIDE-2026-11-09.md`) | built; the live Play half is UNVERIFIED |
| Museum book with a car exhibit and a rocket exhibit (one page per exhibit, 12 x 8 desks) | `@.apps/museum/` (`exhibits.pdl`, `museum_op`) | built, 2 exhibits |
| The island with walking Asa, vehicles, `rmmc_driver`, possession | `@.apps/rmmc/` | built; `16.game/RMMC-TUTORIAL-...` |
| The pink hint line | `bv_render_3d.c`, `rmmc_driver.c` | BUILT today, case `bv_hint` 11 of 11, not yet seen live |
| One shared AI chooser for any game (`legal` verb + personalities) | `brain_op`, `bots_op` | built (first slice); Teropoly and Civ not retrofitted |
| BOTS and AOW quick games, TEAR-IT Ranch pages | `@.apps/bots`; AOW not built; ranch pages not built | partial |
| Real blueprints (cars, houses, buildings) | `/home/no/Desktop/github/work/NNEST-12.00/#.NNEST_ASSETS` (SAID by the owner; contents NOT checked today) | UNVERIFIED |
| A town map | `@.apps/centon/` (the brief says "do Centon, focus in and spread out later") | exists; not read today |
| Tutorial films and harness-as-lesson | `@.apps/*/tutorials.pdl`, `tutorial_film_op` | built |
**Nothing called `the_title_screen` exists yet** (checked: no app of that name).

## 4. The step ladder (PLAN; each step has a judge that can fail and a thing a human SEES)
Rule for every step (AGENTS: every rule is an op, data in rows, ledger is the authority, a harness beside it, the screen is a projection: open the PNG).
- **S0. The start-screen standard (half a day).** One reusable page kind `title` in book games: rows `OPTION | label | action`, rendered by the shared khtpm renderer (no per-game C). A mini-harness verb `game_start <book>` that opens the title page, so "how do I start it" has ONE answer for agents. Judge: a case that opens the page headless and finds the four option rows; a photo of the real window. Hint line: `Click New Game to begin`.
- **S1. `the_title_screen` book.** Four options. New Game works; Load Game lists saves from the ledger (empty list says "no saves yet", not a blank); Online and Options are visible stubs that say "not yet" (a stub that silently does nothing is a defect). Judge: click path through the relay, ledger row `NEW_GAME`.
- **S2. Cutscene placeholder and character customization.** Cutscene = 3 to 5 stills with captions and a Skip key (reuse the tutorial-film stills path). Customization = pick from the existing rig/skin rows (name, skin, outfit); writes a `PLAYER` ledger row, reads the existing skin generator. Judge: the row exists and the next screen draws THAT skin (compare pixels or the rig id).
- **S3. The mother base page (ocean, flat first).** A book page: oil-strut platform, a briefing spot with the officer (an entity), a dining hall (lunch), a PT yard, a war-sim room, a helipad. Built with existing voxel tools in a small desk (museum desk size is the precedent). Judge: walk path from spawn to each spot exists (a path op on the desk), the player can reach every task.
- **S4. The day as five task rows.** Tasks are DATA rows (`TASK | id | place | verb | needs`), the officer briefing lists them, each completes through an op and a ledger row (`TASK_DONE`). Lunch first (cheapest: stand at the mess, press the use key, a row). PT and the war sim can be stubs that complete on a short action, labelled STUB. The helipad man refuses until all rows are done (and the hint line says which task is left). Judge: refusal with 4 of 5 done; acceptance with 5 of 5; negative control with a task skipped.
- **S5. The helicopter and the tablet.** Helipad man starts the helicopter ride (a short scripted move or a screen change: do NOT build flight yet). The tablet is a full-screen popup of mission cards (data rows `MISSION | id | title | map | text`); two rows, one playable. Picking a mission writes `MISSION_CHOSEN` and teleports (S6). Judge: the popup shows exactly the rows of the data file; choosing writes the row.
- **S6. The field-trip map ("the town").** A new page: auto dealership, airport, small town with roads, traffic, entities driving the cars from the blueprints. Start from the Museum car exhibit and Centon, not from scratch. Road network as data; a car is an entity with a driver seat; a driver is an entity following a route row (a simple FSM or the shared `brain_op` frame, no learning). Judge: after N ticks the cars have moved along legal road cells, never into water or buildings; a photo with several cars in different places.
- **S7. Buildings in the empty lots and day/night schedules (later).** Lots are data; a building is a blueprint model placed on a lot; entities have `SCHEDULE | entity | hour | place` rows (work, sleep) and go in and out. This is the "living city" step.

## 5. Questions for the owner (reply "recommended" to take the defaults)
1. **Where does the start screen live?** Recommended: a reusable `title` page kind plus the `game_start` verb, and `the_title_screen` as the first book that uses it (so every future book game gets one for free).
2. **Mission data format?** Recommended: `MISSION` rows in a `.pdl` per book, so talking to a person (GTA style) and the helicopter tablet read the same rows.
3. **Mother base first or flat round base?** Recommended: flat and square, in the ocean, because it is faster to path; change the shape later as data.
4. **How real are PT, the war sim and lunch?** Recommended: lunch real (a use action), PT and the war sim stubs for this sprint.
5. **Online and Options?** Recommended: visible stubs that say "not yet" and name what they will do.
6. **Which cars?** Recommended: reuse the museum car and import two blueprint cars from `#.NNEST_ASSETS` once their licence is checked (the mission brief's sourcing protocol applies; NOT checked today).

## 6. Design-choice test (AGENTS: answer before building)
One authority per fact: the ledger (`NEW_GAME`, `PLAYER`, `TASK_DONE`, `MISSION_CHOSEN`); screens are projections. Modular: title page kind, task rows, mission rows, route rows, schedule rows are DATA read by small ops. Scalable: the tenth game reuses the title kind and the hint line. Long term: this is the hub that the MGSV-style flow, the Museum of Pals assets and the civ simulation plug into. House shapes: ops plus event pages plus pdl plus a harness each; no new Python; no engine C for a rule. Cost and risk: S6 (traffic) is the big one; it is kept small by reusing the museum car and a route-following FSM.

## 7. Fences and honesty
- Unpublished lore and the owner's private files stay out of any public repo; real blueprints need a licence check before use; no weapons content beyond what the existing games already have.
- The `.NNEST_ASSETS` folder, Centon's contents and the `game_new_op` Play half were NOT opened or verified today.
- Everything in section 4 is PLAN; only the hint line (section 3) is built.
- Related: `13.agent-coms/...` brainstorm files; mission brief for the Museum of Pals (lane A assets, lane B Doom feel, lane C 2D-first); `08-roadmap/TMOJIO-TIMELINE-AND-ROADMAP-WITH-BOTS-AOW-CHIMOCHIO-2026-12-10.md`.
