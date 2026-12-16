# Far worlds, black holes, warp travel, quantum circuits, and one scale ladder: synergy and questions for the owner (2026-12-01)

Why this doc: the owner asked for these ideas to be written up, with questions, before they are built, and for the synergy between them to be found. Labels: **READ** = read in code or docs today; **RAN** = run today; **PLAN** = designed in a doc, not built; **IDEA** = said by the owner, not written anywhere yet; **DECIDE** = the owner decides.

## 1. What the owner asked for (IDEA, in his words, 2026-11-30 to 2026-12-01)
- **Black holes at the centre of galaxies**, eventually, when the sims cover Earth, Moon, Mars, the Metal Sun, Venus and Planet X, then the centroid, Andromeda and further out into the hydroverse.
- **A warp drive** ("Alcubierre", written "albicurre" in his message): a sim that tries to be realistic about far travel.
- **Quantum circuits**, later, in the 2D and 3D sims, described first.
- **Dustopia at different scales**: land on a small continent, or a huge walkable continent with cities. The same entities and buildings remembered at every scale, shown with more or less detail when you zoom in or out.
- **Glass elevator first** as a new museum page; cars sized and built like the real thing; materials the player can get.

## 2. What already exists for the scale question (READ)
The rpg-dust app (`@.apps/rpg-dust/`, design `16.game/RPG-DUST-DESIGN.md`) already has the scale ladder, written as data (`scale.pdl`):

| Level | Size of one cell | Generator | Shown as |
|---|---|---|---|
| system | 0.46 AU | `dust_gen_system` | star, planets, moons; orbits from the seed |
| globe | 1000 km | `dust_gen_globe` | one planet: oceans, land, ice, climate |
| region | 16 km | `dust_gen_region` | biomes, rivers, mountains |
| area | 256 m | `dust_gen_area` | a village, a forest, a coast (3D voxel) |
| play | 1 m | `dust_gen_play` | buildings, pets, plants: today's boards |
| body | 6 cm | `dust_gen_body` | bones and organs of one entity |
| tissue, cell, molecule, atom | down to 0.12 nm | ... | the smallest levels (molecules and atoms are a MODEL) |

- **READ:** the zoom is EVENTS (`verbs.pdl`, `events/{start,zoom_in,zoom_out}`), the only state is an append-only zoom ledger, and every address is from one seed (same seed, same bytes).
- **RAN (as recorded in the rpg-dust README):** the ladder check, the reaction check, the seed check, the generator check, the zoom check: 64, 39, 79, 115 and 79 checks.
- **READ, not built:** no board or window for the ladder yet; the zoom pages are not wired to any window; no generator above the system level.

## 3. The synergy (PLAN, from the docs above)
One ladder serves four of the owner's asks:
1. **Dustopia scales** = the existing ladder. "Small continent" and "huge continent" are the same region and area generators at different zoom, with the same seed, so a city you saw from the globe is the same city at play scale.
2. **Black holes and galaxies** = new levels ABOVE the system: `galaxy`, `cluster`, `hydroverse`. Scale is the same kind of data (a SCALE row with a size and a generator), so the galaxy is one more row, not a new engine. A black hole sits at the galaxy's centre as a row of the galaxy, and its gravity field is a rule the system and the globe read.
3. **Warp travel** = movement BETWEEN systems on the ladder, with real distances. Light takes years to cross the gaps, so a realistic trip is a matter of ships, fuel and time. The ladder already has the system level; a warp drive is a rule that moves a ship between two system addresses over time.
4. **Quantum circuits** = a gate kind in the same netlist as the NAND logic (the glass and NAND plan). A quantum gate is an op, and the 2D and 3D sims draw its state the way they draw any other part.

The one shared rule: **every new level is a SCALE row plus a generator op, and every rule is an op called from an event page** (the house rule from 2026-11-30). That gives reuse for free: the elevator's logic, the NAND evaluator, the gravity rule, and the zoom event all serve several levels.

## 4. What is NOT built (state it plainly)
- No galaxy, cluster or hydroverse level.
- No black-hole physics (no gravity field above the system).
- No warp drive, no inter-system travel.
- No quantum gate, no quantum state, no quantum simulator.
- No board or window for the scale ladder; no walkable continent.
- The car, the plane and the dogfight are separate (see the dogfight plan, the vehicles handoff).

## 5. Questions for the owner (DECIDE)
1. **Scale of the first real view:** should the first visible level be the globe (one planet you can rotate and zoom), or the region (a continent you can walk)? Recommendation: region first, because the zoom path (globe to region to area to play) already exists in the data.
2. **Black hole scope:** a visual only (a dark centre with a lensing effect), or a real gravity rule that bends orbits (more work, realistic)? Recommendation: visual first, with the gravity rule as a later step on the same galaxy row.
3. **Warp drive realism:** should the drive obey relativity (nothing faster than light, time dilation for the crew), or be a game speed with a clear note that it is not realistic? You said "try to be realistic", so my recommendation is relativistic travel with a visible time difference between the ship and the home system.
4. **Quantum circuits:** the first quantum gates as a simulated state vector on a small number of qubits (a few qubits, exact), or a model of the idea only (no state, a picture)? Recommendation: exact state for up to about 4 qubits, which is enough to show entanglement.
5. **Detail when zoomed out:** should a far-away city be a dot, a tile, or the same voxels at low resolution? Recommendation: the same generator at a coarser cell size, so the city keeps its shape and loses only detail.
6. **Order:** the NAND evaluator and the glass elevator first (in progress), then the first real scale view (region), then the galaxy row, then the warp rule, then the quantum gates? Or a different order?

## 6. Where these live
- The scale ladder and the zoom: `@.apps/rpg-dust/` (README, `scale.pdl`, `verbs.pdl`).
- Glass, NAND, elevator: `GLASS-WINDSHIELD-GLASS-BUILDING-AND-NAND-LOGIC-PLAN-2026-12-01.md`.
- Vehicles, scale, materials and entry: `VEHICLES-SCALE-MATERIALS-AND-ENTRY-EXPECTATIONS-HANDOFF-2026-12-01.md`.
- Planes and the dogfight: `DOGFIGHT-PLANE-AND-PRESENTATION-PLAN-2026-11-30.md`.
- This doc: the questions above, to be answered before any of the far-world work is built.
