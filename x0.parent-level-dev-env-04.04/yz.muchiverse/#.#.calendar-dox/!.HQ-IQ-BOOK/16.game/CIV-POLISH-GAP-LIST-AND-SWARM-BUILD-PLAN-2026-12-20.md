# Civ-planet: what a polished Civ 2-5 has that we lack, and the swarm build plan (2026-12-20, claude; owner: "document that up and push it off to free workers ... real cool assets, pics, dont skimp on the reusable architecture, use in-house AI standards for believable AI")
Labels: HAVE (ran), PARTIAL, MISSING (design only), WORKER (assigned to free workers, judged, not yet read).

## 1. Where we are (HAVE)
200x200 Earth map; settler/warrior/phalanx/legion; found city; build settler/warrior; research and rates verbs; conquest and Apollo victory; rival agent (`AGENT|` rows); ledger replay; globe page with extruded sprites (9 kinds x 2 civs, walk frames); jump bar, state mode, status panel, End turn; film tool + camera director (BOOK presentations section 28).

## 2. The gap list, ranked by how much a player notices
1. CITY screen and growth: food/shields/trade per worked tile, citizens, a build queue (PARTIAL: size number and one "making" line).
2. TERRAIN IMPROVEMENTS (workers: road, farm, mine; movement bonus on roads) (MISSING).
3. BUILDINGS (granary, barracks, library, temple, marketplace, harbor, aqueduct, courthouse, walls) and WONDERS beyond Apollo (MISSING).
4. TECH TREE screen with costs, prerequisites, unlocks (PARTIAL: `tech.pdl` data, no picker); research draft: `CIV-RULES-DRAFT-RESEARCH-...` (WORKER).
5. RESOURCES (bonus, strategic, luxury) (MISSING).
6. COMBAT depth: terrain/veteran/fortify exist; ranged, naval, siege, animation, a visible result (PARTIAL).
7. FOG OF WAR and borders on the globe (PARTIAL in the 2D rules, absent on the globe).
8. Event LOG and notifications (MISSING); encyclopedia and tooltips from `text.pdl` data (MISSING).
9. Governments, unrest, happiness (Civ 2); diplomacy and trade (drafts: `CIV-RULES-DRAFT-DIPLOMACY-...`, `...-TRADE-...`) (WORKER).
10. Culture and borders, great people, religion, civics, health, espionage (Civ 3-4); hex grid, one unit per tile, city-states, policies, tourism (Civ 5) (MISSING, later).
11. Polish: sound, music, move/combat animation, score graph, end screen, advisor, minimap territory colours, hot-seat/multiplayer (MISSING).
12. Save/load and difficulty (HAVE through the ledger and rules; needs a menu).

## 3. Reusable architecture (the rule, not per game)
- ONE RULE = a pure module + a CLI op + RULE rows in data + a registry row + a harness case + an event page (house rule D92, `02-architecture/STANDARD-RULES-AS-OPS-FOUNDATION-DESIGN-2026-11-18.md` section 17: every verb models a real process, named in the log; deviations labelled GAME CONVENTION). No rule is hard-coded in the engine or a driver.
- DATA-DRIVEN CONTENT: buildings, techs, governments, wonders, resources, improvements, units are rows in `.pdl` files (`BUILDING | name | cost | upkeep | effect | requires`), read by ONE op verb each; adding the 40th building adds a row and a sprite, no C. The sprite name is derived (`civ<N>_<kind>`), the text from `text.pdl`.
- LEDGER = the only authority; every panel, sprite, jump row and score is a PROJECTION regenerated from it (`civ_planet_op` project/events/buttons/statebar, `civ_turns_op`, the driver feed).
- ONE shell for all planets: the jump bar, state mode and the right-hand panels read a per-game CONFIG (`play.pdl`), so Earth, a metal sun, or a new game only adds data.
- Every new rule has a NEGATIVE harness check that must fail when the clause is sabotaged (lesson `rule_stomp`).
- Free workers draft DATA, TEXT, SPRITES and DESIGN with a script judge that fails on a stub; I read every line and install; code with a judge (build + cases) can be offloaded too.

## 4. Believable AI by the house standards (DESIGN; the existing rival is a basic scored-candidate agent)
Sources: `17.ai/HARNESS-AS-GAME-BRAIN.md` (the harness is the brain: a step list is data, verdicts are rows), `17.ai/META-STRATEGY-ATTRITION-HARNESS-TOOL-USE-AND-CHEAP-BUILDING-2026-11-22.md` (a model DESCRIBES in one fixed line and never sets a number; promotion is human-reviewed; an outside model is a bootstrap tier that must graduate away), `02-architecture/NO-GHOST-DATA-...` (the ledger decides).
- The AI is a PLAYER OF VERBS: it enumerates legal candidates (`civ_op legal`), scores them with weights that are DATA (`RULE | ai_weight_<goal> | n`), and appends the same rows a human would. Each decision is logged (`AGENT|civ|verb|id`, already built) so it is explainable and replayable.
- PERSONALITY = a weight table per leader (builder, warmonger, trader, scientist), not code. Difficulty = which information and bonuses the AI gets, also data. Believability rules: the AI plays by the SAME fog of war (no map hacking), has memory (last seen enemy positions as a derived projection), keeps promises and breaks them only by a personality roll recorded in the ledger, and never makes a move a human could not.
- GOAP/FSM layer: goals (expand, defend, tech, wonder, war), each a small state machine over the same verbs; harness playthrough tables score a goal by the outcome rows (cities, score, turns survived); weights are tuned from harness-generated runs only (no outside data, no hand-set numbers by a model).
- A language model, if any, only DESCRIBES (a diplomacy line, an advisor comment) from the derived state in a fixed format; it never chooses a verb or a number; its output is judged by a script and stored as text rows.

## 5. The swarm (free workers on debil, mac, jb; each job has a judge that fails on a stub)
- ART (6 jobs, 24 new sprites, the same `shared/brixels` picture format, J = civ colour, drawn with shading and detail): units (worker, galley, caravan, archer, horseman, catapult), buildings (barracks, library, temple, marketplace, granary, harbor, aqueduct, courthouse), wonders (pyramids, great library, hanging gardens, colossus, lighthouse, oracle), improvements and markers (road, farm, mine, fortress, ruins, flag).
- DESIGN/DATA (3 jobs): buildings + city screen + improvements as data rows with cross-references to `tech.pdl`; the believable-AI design above (inputs: the two AI standards, the candidates code, the rules); encyclopedia, advisor and event-log text (English; Japanese subtitles are drafts, not native-verified).
- Already drafted: research, diplomacy, trade (see the three `CIV-RULES-DRAFT-...` files; judged, not read in full).
- Order after the drafts land: I read and install; each accepted draft becomes a rule op + RULE rows + a harness case (buildings first), then the right-bar panels and the city screen, then AI weights, then a second art pass, then the film.

## Swarm status and tooling (2026-12-20, end of day)
- Installed from workers: 33 sprites (units: worker, galley, caravan, archer, horseman, catapult; buildings: barracks, library, temple, marketplace, granary, harbor; wonders: pyramids, great library, hanging gardens, colossus, lighthouse, oracle), each blue + red; pushed. Read by me: all except library, marketplace, great library (judge-only).
- Tools (all committed, cases green): `@.apps/civ-planet/art_catalog.pdl` (21 groups, 223 sprites incl. a badge per tech), `art_install_op`, `art_swarm_op` (plan/run, waves of <= 3, `ART_TIMEOUT` default 300 s), `oc_job_new_op ... local` (kilo CLI worker). AI design draft read in full: `CIV-AI-BELIEVABLE-PLAYERS-DESIGN-WORKER-DRAFT-READ-2026-12-20.md`.
- Observed reliability: with 900 s timeouts a run of 12 three-sprite jobs landed 3 of 7 finished jobs; with 300 s and one sprite per job, 3 accepted and 7 failed of the first 10 (free models overloaded). Repeat runs until the catalog is covered; add models/kilo to raise the hit rate.
- Not done: the buildings and text design jobs (refused BUSY, to relaunch), remote kilo worker templates (debil, jb have the CLI), reading the remaining sprites, the six HOW TO PLAY photos, a stranger cold-start test.
