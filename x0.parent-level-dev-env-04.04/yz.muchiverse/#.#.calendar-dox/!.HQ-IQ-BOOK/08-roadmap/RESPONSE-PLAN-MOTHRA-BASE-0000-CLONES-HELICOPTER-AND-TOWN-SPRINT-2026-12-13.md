# 🦋 Response plan: MOTHRA BASE _0000_ (Charanon), clones, helicopter, start screen, town (2026-12-13)
Answer to the owner's `#.post-slug` notes (XO `32.Dec/Dec-12-mission-brief+🐌️/`) and to the Dec-12 mission brief. **Nothing here is built yet.** Labels: **SAID** (owner) · **READ** (house file, checked today) · **RAN** (run today) · **OPEN** (not built) · **MY CALL** (my proposal, you decide). Builds on `SPRINT-MOTHER-BASE-HUB-TITLE-SCREEN-AND-FIELD-TRIP-TOWN-2026-12-12.md` (steps S0 to S7), which this plan REPLACES where they differ.

## 1. What I understood (please correct me)
1. **The start screen is the first thing, always** (SAID: "no excuse or confusion from a frozen game; this even confuses grok / opencode"). Rows: **NEW CLONE** (costs 1 tear/cone; death is permanent) · **LOAD CLONE** · **CENTROID** (with no clone and no faith you cannot possess anyone) · **OPTIONS** · **ADMIN** · **HELP**. Online/multiplayer is an option later.
2. **A new clone loads on Mothra Base** (above Atlantis, in the ocean): it is made and pre-trained there, then sent to the moon, Mars, the metal sun, then Centroid. Speed-runners or payers in Centroid get free clones; "spirits" in Centroid can play Elo PvP or TSOTS and earn naphesh; very weak terumon from random temple codes are free bodies; a super-weak clone may sit in Centroid to steal.
3. **A stolen clone** in LOAD is just marked stolen; the owner has a good chance to claim it back, back and forth, until one adds more faith; equal faith can mean it is shared (violently if both are online) (SAID, "chat it").
4. **The "field trip" is a trip to Tempt Island**: missions, come back to Mothra Base; no further until a pay step (4 levels, sp or irl?); Bible levels free through Centroid; your spirit plays through "DF" (autonomous civ evolution, steal souls, manipulate behaviour).
5. **Mother base first, in the ocean** (flat or round later). A **helicopter comes to the helipad**; basic base levels with some mooks; **choose a mission from the helicopter** (MGSV) AND start missions by **talking to people** (GTA); several missions from one person, missions in parallel. Free roam until a mission is prompted. Helicopter to the **car garage level**: try cars, call the heli back; horse, dog, "ava sniper"; copy the mechanics now, toggle later. **Do not get fancy with NPC-AI-made missions yet.**
6. **Daily loop** SWOA: Sleep, Cook, Eat, Shower. **Flight:** helicopter/saucer/tardis with a robo or clone pilot ("the helm works and the robo pilot relays"); loadout screen; FOB missions, fulton/deployments, R&D = WSR + civ; you physically fly to PvP. **VR missions** (MGSV) as tiny levels for mechanics (choke/CQC), and the place to settle FPS vs third person. Racing (pod racing, rings in space) is promised, not first. Later: Mother Base England and stone-age to middle-age civ map, tools discovered by levelling. "Fly to the Doom level: from the helicopter is the god control; use in-game controls from now."
7. **Story entry:** you are a granite-clearance "dog" clone (male or female), missions with/for Charanon, then infiltrate Lucky's ranch as a maid (red hair); picking specs with doctors (other clones). **Only Tempt Island: spawn, no id, no lore, respawn. Only Centroid: social hub, PvP, tutorials, trade.** Centroid has a ship yard; you can take off from any airport your pilot landed you at; an unmanned plane can be flown.
8. **Scope fence (SAID):** "just sus out a playable game you can mod later", simple first, start small but big in action (a living city), copy the screen and add houses later; **avantasy later**; cars in centon with drivers, ignore for now. **Question you asked me:** a Blender-like program, reusable saved scripts, and can rpg-edit open one stacked sidebar or isolate an entity in a "solo editor"?

## 2. Answers to your two direct questions
- **"Do we have a program like Blender in house? Where?"** READ: **no Blender-like program exists.** The nearest pieces: `@.apps/vox` (`vox_op`, voxel rules and ledger), `@.apps/museum` (`museum_op`, exhibit desks, a car and a rocket), the generator ops `@.apps/rmmc/ops/rmmc_*_op` (tree, ore, sprite, tex: scripted, repeatable), `&.hq-apps/app-edit`, `@.apps/layout-studio`, and rpg-edit's block tools. The reusable-script idea is already the house shape (an op with data rows in, model rows out): **MY CALL:** do not build a Blender; build ONE `vox_gen_op` (spec rows to voxel model rows, deterministic) with saved spec files. That is the "run saved scripts" you describe and it is what the brief's Asset Ladder (S3) asks for.
- **"Can rpg-edit isolate one entity or a sidebar in a solo editor?"** OPEN, not verified. I will test what the editor can do today (open one entity's page; show a single sidebar) in step M1 and report; if not, the cheapest fix is a per-book layout row (precedent: `book_layout`, Teario stamp bank).

## 3. What exists now (READ unless marked)
Title/start: **nothing named `the_title_screen`**; rmmc has `newgame.pdl` (D217: the setup SPACE, read by nothing yet). Game generator `game_new_op` (3 kinds). `@.apps/museum` (car + rocket exhibits). `@.apps/centon` and `@.apps/centroid` (town maps, not read today). `rmmc_driver` (possession, walking, camera follow: **RAN today, working**), `plane_phys.c` (plane lift/drag, step case), `helm.pdl` (helm), vehicles in vox rows (car 15/15, READ Dec 1). Packaging: `pack_op` (**RAN today**). Start-up film + proof tools: `video_op`. Clone/faith/tear economy: the TEAR-IT chain rules (`chain.js`, `tear_chain_op.c`) (READ, not re-run today). `#.NNEST_ASSETS` has tilesets and doom/minecraft packs but **no `blueprints` folder** (checked today); the blueprints you mentioned are NOT there yet.

## 4. The sprint (small steps; each ends in something you can SEE; I stop and report after each)
Rule for all: every rule is an op + data rows + a harness case with a control; the ledger is the authority; open the PNG; offload drafts to hy4/cline; heavy jobs through `cpu_gate`.
| Step | What you will see | How (shapes reused) | Proof that can fail |
|---|---|---|---|
| **M0 Lock the reference (done today)** | the known-good zip, rmmc-0000/0001, `pack_op` | `RMMC-KNOWN-GOOD` zip | restore test: unzip + 3 key checks |
| **M1 Start-screen standard** | a `title` page kind: rows `OPTION | label | action`; verb `game_start <book>` opens it | shared khtpm renderer, no per-game C (precedent: tutorials page) | case: every option has an action; a blank option is refused; photo |
| **M2 `the_title_screen` book** | New Clone / Load Clone / Centroid / Options / Admin / Help. Load lists clones from the ledger ("no clones yet", never blank); Centroid with no clone shows the "you cannot possess anyone" rule; Online/Options say "not yet" | `newgame.pdl` becomes read by a `newgame_op`; ledger rows `CLONE_NEW (1 tear)`, `CLONE_DEAD` (permanent) | replay reproduces; dead clone cannot load (control); a hand-edited ledger is refused |
| **M3 Clone ownership rules** | stolen mark, claim back, shared faith | ONE rule op on top of the wallet/faith rows (`tear_chain_op` shape) | table-driven cases incl. "equal faith = shared" |
| **M4 Mothra Base, flat** | ocean platform: officer briefing, mess (Cook/Eat), PT yard, shower, bunk (Sleep), helipad | a museum-size desk, `vox_gen_op` + existing blocks; SWOA = 4 `TASK` rows | path from spawn to each spot (pixel+ledger); each task writes `TASK_DONE` |
| **M5 Helicopter + tablet** | heli arrives; tablet lists missions (2 cards, one playable); pick one then teleport | scripted move first (no flight model); `MISSION` rows; reuse `helm` for the pilot later | `MISSION_CHOSEN` row; unknown mission refused |
| **M6 Tempt Island** | spawn, no id, respawn; missions; return to base by heli | the rmmc island as the first Tempt map; a mission = a rule page | dies and respawns by ledger; return works |
| **M7 Talk-to-start missions** | walk to a person, talk, get a mission (GTA style); several per person; parallel | `TALK` rows + the same `MISSION` rows | two parallel missions both tracked |
| **M8 Garage level + vehicles** | heli to the garage; drive a car; call the heli back; horse/dog as toggled mounts | existing vehicle rows + museum car; copy mechanics, toggle later | enter/drive/exit rows; heli recall row |
| **M9 Town (Centon-style)** | dealership, airport, roads, cars driven by entities | `city_gen_op` (OPEN) from D145; traffic as FSM | seeded run, zero collisions; a stuck light causes a failure |
Later (parked, SAID "chill on that"): houses/schedules, racing, VR missions, FOB/fulton, England/civ map, avantasy.

## 5. Offloading and cost (house rules)
Drafts of ops/cases/data go to **hy4/cline** with the pack and template; I judge with a script, read every line, run the case, commit. Engine and renderer code stay with me. Heavy runs: one at a time, `cpu_gate`, debil for video/TTS. Voice for demo films: Kokoro (debil), EN voice + JA subs; I open a frame of every film before I send it.

## 6. Questions (answer "recommended" to take my default)
1. **NEW CLONE cost:** 1 tear/cone from the existing chain rules, paid on creation (recommended), refunded never.
2. **Stealing:** a rule op with a faith comparison and a cooldown (recommended: claim-back window, no instant flip-flop) vs fully free-for-all.
3. **Mothra Base first map size:** one desk (like a museum exhibit), flat, 4 rooms (recommended).
4. **Helicopter in M5:** a scripted arrival and a screen change, no flight yet (recommended).
5. **Tempt Island = the current rmmc island** for M6 (recommended; the Centroid/Centon town comes at M9).
6. **Where the blueprints are:** they are not in `#.NNEST_ASSETS`; tell me the folder or I start with the generic pickup (recommended: generic pickup, own model, blueprint as reference only).
7. **Names:** "Mothra Base" (header says MOTHRA, brief says mother base): one spelling for the book id (recommended: `mothra_base`).
8. **ADMIN row:** the existing editor/harness tools behind a gate (recommended), not a new tool.
9. **Order:** M1 → M2 → M4 → M5 (a visible first loop: title → clone → base → helicopter → tablet) before M3 and M6 to M9 (recommended).

## 7. Design-choice test (D-log row to add when you approve)
One authority per fact: clones/faith/tears live in ledger rows, the menu and the base are projections. Modular: `title` page kind and `vox_gen_op` are shared, nothing per-book in C. Scalable: the 10th book gets a start screen by adding OPTION rows. Long term: matches MGSV-style "in-game god control" and the existing event-page rule. House shapes: op + `.pdl` rows + harness case + photo. Risk: a big scope; mitigated by the nine steps and a stop after each.

## 8. Not done / honest limits
Nothing in sections 4 to 6 is built. I have not read `@.apps/centon`, `@.apps/centroid`, or the TMOJIO roadmap and NIGHT 76 script in this session; I will before M1. The owner's "naphesh", "faith", "tear/cone" economy rules were not re-read from the chain code today.
