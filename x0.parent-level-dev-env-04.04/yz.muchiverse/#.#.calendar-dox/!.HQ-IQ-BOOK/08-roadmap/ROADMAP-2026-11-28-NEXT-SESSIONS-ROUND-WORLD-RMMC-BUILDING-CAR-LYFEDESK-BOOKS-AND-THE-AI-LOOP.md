# Roadmap for the next sessions (written 2026-11-28, before the next "28 claude" work starts)

Labels: **OBS** seen or measured; **AGENT** reported by a sub agent, not re-run by me; **DOC** a plan, nothing runs. Effort numbers are DOC estimates, not measured. Companion: `16.game/HANDOFF-2026-11-28-GUNS-CAR-BUILDING-CIV-PROGRESS-AND-ROADMAP-TO-THE-GRAND-VISION.md` (what exists and the loose ends), decision log D150 to D167.

**Grand vision in one line:** one data description of a world, projected as 2D and 3D (and "round"), played by a human or an AI actor through ledger verbs, every rule an op (D92), proven by harnesses a stranger could pass, and learned from by the attrition loop.

**Standards for every item below (owner 2026-11-28):** hypothesis and a measured pass criterion written BEFORE the work; baseline; one variable at a time; a control that can fail; observed numbers only; live runs repeated with the spread; a pixel or row-count check beside every opened PNG; a stranger UX test; a visual fix is not done until re-photographed; explicit one-file commits (never a directory); push only on a plain "push"; heavy work on debil or the Mac; a presentation ends with the concept-score meta report (presentations doc section 14).

## 1. The owner's three questions, answered from the code (OBS, 2026-11-28)
**Q1. Do civ and earth-moth read the earth data? Is there a convert? How do they exist? Does it change with the map size?**
- Both read the SAME raw file directly, at run time, every process start: `#.NNEST_ASSETS/rta-sources/earth-moth/ETOPO5.DAT` (big-endian int16, 4320 x 2160, 12 cells per degree, row 0 = 90 N, col 0 = 0 E; 18,662,400 bytes). There is **no convert step and no cached per-size file**. They "exist" because the op samples the source when needed: `civ_op.c` `load_etopo` + `tile_elev` + `gen_earth`; `earth_moth_op.c` `load_etopo` + `elev_at`. The file is NOT in git; it was published as a dep (`etopo5`, pin `147f2112...`), but **neither op reads the dep path yet** (a fresh install has no Earth map until that fallback is added: item 0.1).
- **Civ:** a tile's elevation is the mean of `earth_sub x earth_sub` (3 x 3) samples over the tile's span, over the latitude band `earth_lat_north` 75 to `earth_lat_south` -60 and 360 degrees of longitude (RULE rows in `@.apps/civ-snes/rules.pdl`); then `earth_sea` 0, `earth_hill` 600, `earth_mount` 1800 classify water, grass, hills, mountain. **The setup row stores only a hash of the sampled grid** (replay re-derives the grid and refuses changed data), so the tile grid itself is a projection, never the authority.
- **Size:** yes, it changes: the same source is resampled at the chosen W x H (small 20x14, medium 30x22, large 40x30, huge 60x40), so a tile spans a different number of degrees (huge: 6 degrees of longitude per tile, small: 18) and each size has its own hand-checked fact and its own hash (AGENT, case `civ_snes_setup`). Cost: every process that needs the Earth map re-reads 18.6 MB and resamples (the agent measured `verify` at about 482 ms on a large 100-turn game); a derived cache validated by the stored hash would cut it (item 1.6).
- **Earth-moth** is a different projection of the same file: a full voxel ball (radius table `bodies.pdl`, earth 92, moon 25, mars 49) where each column's elevation is `elev_at(lat, lon)` from the same grid.
- **Antarctica is missing because of `earth_lat_south -60`**, not because of the data (ETOPO5 covers 90 N to 90 S). The map also stops at 75 N, so the high Arctic is cut too.

**Q2. A flat or "round" civ map from the same map, entities move the same, gravity faked: is it possible? Can we add tiles for ocean?**
- **Yes, as a PROJECTION of the one desk** (the same rule the house already follows for 2D and 3D). The grid and the verbs (`move`, `found`, `build`) stay the authority and do not change; a "round" view only changes where each tile and piece is DRAWN. Nothing in the ledger knows about "round", so replay and the stranger tests are unaffected. Three shapes, in order of cost (DOC):
  1. **Wrap east-west (a cylinder; needed first).** The classic Civ world wraps left to right. `202.snes-civ` has it (`map.c` `map_wrap_x`, "wrap-X torus"); **`civ_op` does not wrap yet (OBS: no wrap code)**, so on the Earth map a unit cannot sail off the east edge and appear in the west. This is a RULE (`map_wrap_x`) plus the move, found, fog and path code, with tests (step off the east edge lands on the west edge; fog and city founding across the seam; replay).
  2. **A disc (azimuthal, polar view).** Angle = x / width x 360 degrees, radius = y / height x R (north pole at the centre, the south at the rim). The projector writes the same tiles at polar positions (each disc cell takes its source tile by inverse mapping); east-west wrap is natural (the angle wraps); the poles are tiny, so the polar rows are stretched in the flat view (the ordinary Mercator-like cost) and optionally given extra ocean or ice tiles. The existing engine floor is flat, so a disc is drawn on the flat floor: cheap.
  3. **A sphere (a planet).** The house already has the machinery: `earth-moth` builds a voxel ball from the same elevation grid and `planet_ball_op.c` is the shared "ball formula" (bodies radii in `bodies.pdl`). Mapping the civ grid onto it means each civ tile is a patch of the ball; pieces stand perpendicular to the surface, which is where the **faked gravity** lives: "down" is toward the centre, and it is only a view orientation (the sim stays grid-based, so no new physics). The Teario universe plan already designed a radial gravity field ("one gravity-field engine, axis + radial": `XO/31.Nov/nov-18`, `16.game/TEARIO-MAKE-PLAY-LEVEL-EDITOR-AND-PLATFORMER-PLAN-2026-11-09.md`). Cost is the highest: pieces are axis-aligned cubes in the engine, so tilting them on a sphere needs engine work or per-piece orientation rows.
- **Owner decisions needed:** (a) do the arrow keys stay grid-relative (up = north everywhere) or become view-relative (radial) in the round view? Recommended: grid-relative, so "entities move the same way". (b) disc first, or go straight to the sphere? Recommended: wrap, then disc, then sphere. (c) how do poles behave (stretched, extra ocean or ice tiles, or a reduced number of columns toward the poles)?
- **Extra ocean tiles: yes.** A map profile may pad rows with ocean or ice tiles (data rows, no code), e.g. to give Antarctica and the polar caps a full row each. Changing `earth_lat_north/south` changes the sampled grid and therefore its hash: make it a NEW map profile row (`earth_classic` 75/-60 stays as is so old games still replay; `earth_world` 90/-90, or 85/-90 plus padding, is the new default), never an edit in place.

## 2. The roadmap (phases in order; each item has its measured acceptance criterion)

### Phase 0: close the open proofs (cheap, high value; about 1 to 2 sessions)
| # | Item | Acceptance (measured) |
|---|---|---|
| 0.1 | Earth ops read the dep: in `civ_op.c` (`find_etopo`) and `earth_moth_op.c` try the old path, then `&.hq-apps/plus-phone/deps/etopo5/ETOPO5.DAT`; a real store `sync` + `install` of the dep in a scratch house | civ cases still 129/40/66/161/47; the earth case passes with the old path hidden; both paths missing still refuses with the same words (control); install ledger row shows the pinned commit and hash |
| 0.2 | Header cell harness case (D167): wiring check `${PID4}` + a render check | the case fails with `${PID}` restored (control) |
| 0.3 | D166 reaches the other petslike skins: rebuild on debil, glibc check, back up, install, NEW sessions | the empty-slot load keeps the saved files on each skin (case per skin or one shared) |
| 0.4 | The live-house `pchq_board_projector.+x` an agent rebuilt untracked: record its hash, back up, decide track or rebuild | hash recorded; a rebuilt copy equals it |
| 0.5 | Commit the three untracked camera-key instance files and decide the two digit-camera boards (`rta-board`, `vox-pchq`) | owner decision recorded |

### Phase 1: the civ world (the owner's current priority; 3 to 5 sessions)
| # | Item | Acceptance |
|---|---|---|
| 1.1 | East-west wrap (`RULE map_wrap_x`) in `civ_op` move, found, fog and rival agent | a unit stepping off the east edge lands on the west edge; fog and a city across the seam; replay identical; sabotage (wrap off) turns a check red |
| 1.2 | Map profiles: `earth_classic` (75/-60, unchanged hash) and `earth_world` (90/-90, with Antarctica and the Arctic), padded ocean/ice tile rows as data | Antarctica row has land tiles (hand-checked fact); the classic hash is unchanged (control); a hash per profile and size |
| 1.3 | Round view, disc first: the projector writes the same desk at polar positions; arrows stay grid-relative; one desk for 2D, 3D and round | a piece at the east edge and one at the west are neighbours on the disc seam (pixel check); the flat and round views read byte-identical `map.txt`; photographs of both, opened |
| 1.4 | Live proofs never done: found a city, rival in fog (2D and 3D), sizes, 2 and 3 rivals, easy and hard, Books dropdown, Blueprintz; then the video, compared with real SNES Civ (plan section 13) | each criterion measured twice with the spread; the video ends with the meta report |
| 1.5 | Real art (16 x 16 units, city, animated terrain) and the rival policy, huts, combat, tech | stranger case through setup and lesson 1; new verbs as ops with cases |
| 1.6 | Cache the sampled Earth grid as a PROJECTION validated by the stored hash | `verify` on a large earth game drops (baseline 482 ms: measure); a stale or wrong cache is refused (control) |
| 1.7 | Sphere view (planet) via the ball machinery and a radial gravity orientation | design-choice row first; only after the disc works |

### Phase 2: rmmc (the voxel world; 4 to 6 sessions)
| # | Item | Acceptance |
|---|---|---|
| 2.1 | Guns visuals: first-person water flood, flat fire (a first fix failed and was reverted: try a textured or flicker cube slightly larger than the block, and no wet cube in the camera cell) | pixel count of the water in the frame below a stated limit; before and after photographs opened |
| 2.2 | The multi-story building to the rooftop, per D162: `BUILD` boxes before the heightmap, a `walk` floor search, a `door` verb (D162 findings), `bldg_gen_op`, traversal case with 8+ mutants, stranger case | the ascent in FIRST (Y) and THIRD (U) person: a numbered photograph per stage tied to the x,y,z track (z rising by at most `step_up` per walk row, no teleport row), the same walk run twice, pixel difference between consecutive frames, a video of both passes |
| 2.3 | Car (D161): part rows, verbs `enter exit door throttle steer brake`, `vehicle_step`, possession | mass from parts, only driven axles propel, door gate, enter-drive-exit round trip and replay, stranger case |
| 2.4 | Plane only after the car passes | stall speed derived; below it no climb |

### Phase 3: LyfeDesk books (D164, D165; 3 to 5 sessions, its own session)
Shared book list (one op, a PROJECTION read by LyfeDesk and rpg-edit), `book_desk_op` (desk = book + page; z from the page layer; cursword `c`/`v` already walk z), explicit Save that persists with a no-Save control, the autosave PREFERENCE toggle (default off), `new / copy / save as` through a two-field name popup with plain-words refusals. Acceptance: the two lists are identical and a book added to the store appears in both (control: a side with its own list fails); round trip: edit, Save, reopen persists, no Save does not. Not started: the entity-edit signal for autosave, and what happens to sessions.

### Phase 4: proofs as tutorials and the AI loop
`presentation_meta_op` (generates the meta report slide), the stranger spine extended past lesson 1 (craft, fire a gun, douse, drive, reach the roof), civ and rmmc verbs registered as work-intent entries in the bank, the tool-use log feeding promotion (human-reviewed, never automatic), and the actor that learns the ledger (NIGHT 66 and 67). Acceptance: a held-out goal set (written BEFORE the entries) routes correctly at a stated rate.

### Phase 5: housekeeping
Memory index consolidation (over its size cap; needs the owner's OK), the Japanese subtitles and a longer NIGHT 67, a real-key Backspace test, the `cline` question (there is no `cline` branch anywhere), pushes only on a plain "push".

## 3. Suggested order and owner decisions
1. Phase 0.1 and 0.3 first (they close real gaps), then 1.1 to 1.3 (wrap, profiles, disc): that answers the owner's current questions with photographs. 2. Then rmmc 2.1 and 2.2 (the climb proof the owner asked for). 3. Then the LyfeDesk book cell as its own session. Decisions: grid-relative vs view-relative controls on the round view; disc before sphere; pole behaviour; Antarctica via a new profile; track `ETOPO5.DAT` in git or only as a dep; the two digit-camera boards; memory index consolidation.

## 4. External references
Repo `https://github.com/tearitco/TEARIT-HQ.git` (branch `claude`, `main`), approved-apps repo `https://github.com/tearitco/lyfedesk-approved-apps` (pin `147f21128a2b4ad727498f1cad2c12ca09a1b4ea`), NOAA NCEI ETOPO5 (public domain, not for navigation), `@.apps/civ-snes/`, `@.apps/earth-moth/`, `&.widgits/_shared-lib/harness/ops/planet_ball_op.c`, `202.snes-civ/` (the wrap-X torus precedent), the Teario universe plan (radial gravity), the presentations doc section 14.

## 5. Owner decisions 2026-11-28 (later) and the WIN CASES spec (test-first; DOC, nothing below is built)
**Decisions (SAID):** controls on the round view are **grid-relative** (up is north everywhere; entities move the same way); **wrap east-west is necessary**; **the disc is dropped**; **the SPHERE stays** and must be **playable with proof**; but **harden the win cases first** (science, domination, culture, money, and the rest) before the sphere. So the order of Phase 1 becomes: 1.0 win cases (this section) -> 1.1 wrap -> 1.2 map profiles (Antarctica) -> 1.3 sphere view (the disc item is cancelled) -> 1.4 live proofs and video -> 1.5 art and the rest.

**Finding that shapes the work (OBS, `civ_op.c` 634 lines and `rules.pdl`):** civ-snes has NO victory, NO score, NO economy (no gold, science or culture), NO tech and NO combat. Today a unit can only `move`, `found`, `build` (warrior or settler) and the player `endturn`s. A "win case" therefore needs a minimal economy, a combat verb and a referee, all as ops with RULE rows (D92), derived from the ledger (no ghost data), replayed and refused when forged.

**Proposed rules (numbers are RULE rows the owner may change; every one has a hand-computed pin before code):**
- **Yields per endturn, per civ (derived rows `YIELD civ gold sci cul`):** each city gives `city_gold` 2, `city_sci` 1, `city_cul` 1; each warrior beyond `free_units` 2 costs `unit_upkeep` 1 gold; the treasury never goes below 0 (the `upkeep_short` behaviour: a warrior is disbanded when the treasury is 0 and upkeep is due: DECISION to confirm). Accumulators per civ: treasury, science points, culture points.
- **Victories (checked once, at the end of each `endturn`, after every civ has acted; fixed priority when several fire on the same turn: domination, science, culture, money, then score):**
  1. **Domination:** every rival has 0 cities and 0 units. Needs combat (below).
  2. **Science:** techs = science points / `tech_cost` 50 (integer); victory at techs >= `win_techs` 8 (400 points). Also the tech count is shown on the bar.
  3. **Culture:** culture points >= `win_culture` 300.
  4. **Money:** treasury >= `win_gold` 500.
  5. **Score at the turn limit** (`turn_limit` 200): score = 10 x cities + 5 x techs + culture / 10 + gold / 50 + units; the highest wins; a tie is a draw (`VICTORY | none | tie`).
- **Combat (`attack <unit> <dir>`, needed for domination; deterministic, no dice):** a warrior attacks an adjacent enemy unit or city; attacker strength `atk_warrior` 3 against defender strength `def_warrior` 2, +1 on hills, +2 on mountain (RULE `def_hills`, `def_mountain`), +1 in a city (`def_city`); the attacker wins iff attacker strength > defender strength (a tie goes to the defender); the loser is removed; an EMPTY enemy city that a warrior moves into is **captured** (owner changes, size kept). Settlers cannot attack and have defence 0.
- **After a victory:** one ledger row `VICTORY | civ | kind | turn` is written once; every later mutating verb is refused in plain words ("the game is over: Romans won by science"); a forged or duplicated `VICTORY` row is refused on replay (exit 14); the `victory` query prints the winner, kind, turn, and for every civ its treasury, techs, culture and score (so the HUD and the video can show a scoreboard).
- **Round and wrap:** nothing here depends on the view; wrap (1.1) changes adjacency only (the east edge touches the west edge), so combat and domination must be re-tested across the seam.

**Harness case `civ_snes_victory` (hand pins; each pin has a control and each rule a sabotage mutant):**
1. One human city founded at known tile on a fixture map, then `endturn` x 5: treasury = 2 x 5 = 10 (hand), science 5, culture 5; with `win_gold` set to 10 in a scratch rules file the money victory fires exactly on the 5th endturn and not on the 4th (boundary pin); `win_gold` 11 does not (control).
2. Science: `tech_cost` 5 and `win_techs` 2: victory after 10 points; the tech count at 9 points is 1 (integer floor pin).
3. Culture: `win_culture` 3 fires on the 3rd endturn.
4. Priority: set money and culture to fire on the same turn: the winner is culture (fixed order), proving the order rule; swapping the order in a mutant turns the check red.
5. Combat: warrior 3 vs warrior 2 on grass wins; on hills (2 + 1 = 3) loses (tie goes to the defender); in a city on hills (2 + 1 + 1 = 4) loses; mountain +2; an empty city is captured by moving in; a settler cannot attack.
6. Domination: a two-civ fixture where the rival has one warrior and no city: killing it ends the game with `VICTORY civ1 domination`; an unrelated unit left alive keeps the game running (control).
7. Score at the limit: `turn_limit` 3 with known cities and gold: the highest score wins; equal scores give the tie row.
8. After `VICTORY`: `move`, `found`, `build`, `endturn`, `attack` are all refused with the plain sentence and write NO row (control: the same verbs work one turn earlier); a hand-added second `VICTORY` row and a forged `VICTORY` before its condition are refused on replay (14).
9. Replay from scratch reproduces treasury, science, culture and the winner byte for byte; deleting the derived `YIELD` rows from the ledger is refused (derived rows must match).
10. Sabotage mutants (at least 10): yields off by one, tech floor changed to ceiling, tie to attacker, priority order swapped, victory checked before the other civs act, upkeep ignored, `VICTORY` allowed twice, post-victory verbs allowed, capture keeps the old owner, domination ignores units.

**Where each piece lives:** numbers in `@.apps/civ-snes/rules.pdl` (RULE rows, in the NEW row's rules hash: adding rows changes that hash, so the existing pins for the hash must be re-derived by hand, not copied), verbs in `verbs.pdl` plus a page per new verb (`attack`) and the `victory` query, text in `text.pdl` (every refusal and victory sentence fits the 40-character bar: two lines of 20), the case in `&.widgits/_shared-lib/harness/cases/civ_snes_victory.pdl`, a D-log row first (next free number: D168), and the stranger case extended so a stranger can see the scoreboard and the reason a game ended. Effort (DOC): 2 to 3 sessions. Then 1.1 wrap (1 session), 1.2 profiles (small), 1.3 sphere (design row first; the largest item).

## 6. CORRECTION 2026-11-28 (owner): the win-case rules in section 5 are WITHDRAWN
The owner said that is not how Civilization for the SNES works. Section 5's "culture victory", "money victory", the flat combat numbers and the invented yields were my invention and are superseded by `16.game/CIV1-REAL-RULES-FROM-THE-MANUALS-AND-WHAT-CIV-SNES-MUST-CHANGE-2026-11-28.md` (sources: the PC manual, the SNES manual text, the reverse-engineered combat thread; every row labelled, gaps marked). Real endings: conquest (all rival cities taken), space race (a spaceship reaches Alpha Centauri), and the highest score at the terminal year (2100, 2080, 2060, 2040, 2020 AD by difficulty); there is no culture or money victory. The decisions that stand: grid-relative controls, wrap east-west necessary, disc dropped, sphere kept, win cases first. Phase 1.0 is now the staged plan A to F in section 10 of the rules doc (A = combat and conquest first).

## 7. RESUME HERE (kept current; last updated 2026-11-29, start of the "finish the civ line" push)
**Owner order 2026-11-29:** finish the civ line end to end (real rules stages B to F, wrap, Antarctica profile, flat and SPHERE views in 2D and 3D, the start tutorial, the voiced presentation with the meta report), then resume this roadmap immediately (Phase 0.3/0.4, rmmc, LyfeDesk books). The roadmap stays the authority; each agent below updates its row here when it stops.
| Track | State | Evidence |
|---|---|---|
| 0.1 Earth ops read the dep | DONE (not a real store install) | `9069545ef`, D168 |
| 0.2 PID4 header case | DONE | `24e494f02`, 34/34 |
| 0.3 petslike Load fix rebuilt in other skins | NOT started (touches the live house: needs a go) | handoff section 10 |
| 0.4 live projector binary record | NOT started | handoff |
| Civ stage A combat + conquest | BUILT, live photos NOT done | `aa3a8b050`, D169, `civ_snes_combat` 239 |
| Civ wrap + `earth_world` profile + stage B | BUILT | `370fcc117` D170, `9f72e6716` D173 |
| Civ stage C technology (68 advances) | BUILT | `033f71f67` D174 |
| Civ stage D score and terminal year | BUILT (2026-11-29), live photos NOT done | `a445c9c10` D175, case `civ_snes_score` 114; `civ_snes` 129, `civ_snes_combat` 239, `civ_snes_setup` 161, `civ_snes_view` 92 still PASS |
| Civ sphere + flat view, 2D and 3D | PART: projection op BUILT + harness; keys, board page and live proof NOT done (agent S stopped) | `civ_sphere_op`, case `civ_snes_view` 92 PASS x2, 14 mutants, D171, plan doc section 16; needs agent R driver/keys for rotate and toggle, then the debil real-window run |
| Civ stages E (space race) and F (governments, happiness) | BUILT 2026-11-29 (E: `61da0df38` D177, case `civ_snes_space` 54; F: `a40f62de7` D176, case `civ_snes_gov` 57); 13 civ cases, 1247 checks, 0 failed | live photographs of D, E, F NOT done (no keys or pages yet) |
| Civ presentation (voiced, meta report) | DONE 2026-11-29: XO `31.Nov/nov-29/0.civ-snes-rules-and-views-deck-en-voice-ja-subs.mp4` + mp3; presentations doc section 15; bank entry `work.civ_rules` | NOT done: sphere keys + board page, found-city / fog-rival live proof, tutorial video, wonders and temples; resume after Phases 2 and 3 |
| rmmc building / car / guns visuals, LyfeDesk book cell | BUILDING DONE as a first cut 2026-11-29: generator D179, inside vox_op D180, `bdoor` verb D181 (case `rmmc_building_vox` 81), projection + tiles D182 and the door fold + textured ALIAS tiles + player level D190 (case `rmmc_building_board` 131; `rmmc_project` 83), photographed in first and third person on debil: XO nov-29 items 12 and 16 (POV walk 106 s with narrator face). KNOWN LOOK PROBLEMS: stairs are full cubes (no shaped stair/slab block in the engine, Mineclonia `mcl_stairs` nodeboxes are not drawn), a closed door looks like the wall (one tile per column), the camera is low. NEXT for the building: shaped blocks (half-height slab / stair per cell in `bv_render_3d`), per-cell tiles, locks and keys. NOT built: car use keys and visuals, guns visuals (water in first person, flat view), LyfeDesk book cell | `3aa171ad4`, `66793af0a`, D190 |
Unpushed commits are listed by `git log origin/claude..claude`; push only on a plain "push".
