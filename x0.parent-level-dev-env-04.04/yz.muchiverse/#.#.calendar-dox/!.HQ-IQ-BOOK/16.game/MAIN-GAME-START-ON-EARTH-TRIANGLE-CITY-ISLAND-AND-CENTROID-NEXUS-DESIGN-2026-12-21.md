# Main game: NEW CLONE spawns on Earth, the city is an island in the Bermuda Triangle, Centroid is the shared nexus (design + first step, 2026-12-21, claude)

Labels: SAID = the owner's words, READ = read in a file today, RAN = run today and looked at, ASSUMED = my judgement, OPEN = not built.

## 1. What the owner said (SAID, 2026-12-21)
- "wanna do the earth, mothra base and missions; restart; game start here instead of teleport (we can copy any of those events etc)"; "we will make a presentation showing how to start this game in GUI, since it will be main game (should start with new / load clone centroid etc menu window also)".
- "spawn on earth. same as we teleport from new clone. but not from mothra to 'city'. the city will be on an island within the bermuda triangle."
- "centroid is the multiversal mmo nexus for everyone playing. yes its same blockchain. even if not, trades are possible etc." (OPEN: the last sentence is ambiguous; read as "same chain for everyone, even where trading is not allowed, trades remain possible by rule". Confirm.)
- Earlier (SAID 2026-12-20): no child page; real cities load as entity pieces on the Earth; engine does not render what is not showing; prove single buildings and walking entities first.

## 2. What exists (READ unless RAN)
- **Start screen** `@.apps/0_the_title_screen/options.pdl`: NEW CLONE, LOAD CLONE, CENTROID, OPTIONS, ADMIN, HELP (the last three stubs); ledger `state/clones.ledger` (hash chained rows: CLONE_NEW, GRANT, POS x y, MISSION_START / DONE, store and vehicle rows); `GOTO | new_clone | mothra_base` switches the editor page; cutscene `morning` at Mothra Base ("send them to Centroid"). `centroid` verb: refuses without a living clone, else prints CENTROID OPEN (local only).
- **Mothra Base** as data (rooms, hotspots, missions.pdl, vehicles.pdl) with a browser version `&.hq-apps/mothra-web` (ledger byte-identical to the C ops).
- **Open-world file** `frontier_world.pdl`: buildings placed on ONE page by `world_op` (owner 2026-12-14: "all on the same map, not teleports").
- **Earth page** `@.apps/earth-moth` (round ETOPO5 globe, 200 x 200 disc, cell = about 1 degree = 110 km): one TELEPORT BUTTON per `PLACE` row of `places.pdl` (cap 16, search box reaches the rest), `earth_moth_op goto`, `latlon_cell_op`, `place_mark_op`, `hgt_read_op`. Plans: `EARTH-POPULATION-AS-ENTITY-PIECES-ROADMAP...` (M0 to M8) and `EARTH-SLAB-CITIES-VOXEL-MOUNTAINS-ROADS...`.
- Earlier design (SAID): a new clone loads on Mothra Base "above Atlantis, in the ocean"; the field trip is to Tempt Island; the Centroid / Centon town comes at milestone M9 of `RESPONSE-PLAN-MOTHRA-BASE...`.

## 3. The design (ASSUMED, to be confirmed)
1. **One world, no page teleport between the base and the city.** Mothra Base and the city island are both places on the Earth map inside the Bermuda Triangle. The player travels between them by helicopter or boat (a moving entity over the map), not by a page switch. This is the same rule as the 2026-12-14 open-world decision, now on the planet.
2. **NEW CLONE is the one allowed teleport:** the ledger gets the clone rows as today, and the player appears on the Earth page at the `mothra_base` hotpoint (the base piece), with the `morning` cutscene copied, not rewritten.
3. **The city is "Tempt Island"** (the lore name; the owner's rmmc island is the first Tempt map): an island piece at its lat/lon with a slab city, loaded when the camera is near (the slab-city plan). Position and size are ASSUMED and are data (`places.pdl`).
4. **Centroid = the multiversal nexus:** one shared place (a hotpoint and a page) where every player of every instance appears, on the ONE chain. The ledger rows of all clones are chain rows; the nexus reads them; what may be traded there is a RULE row (so "no trades" and "trades" are the same code with a different row). OPEN: how instances find each other (a relay / the existing `palnet_peer` and server router are 127.0.0.1 or LAN today), and the chain message format (needs `PAL-CHAIN-STANDARD` changed first).
5. **Distances and time are rules:** `triangle_op` (below) gives great-circle km, bearing and minutes per vehicle from `travel.pdl` (GAME CONVENTION speeds).

## 4. First step built (RAN 2026-12-21)
- **WHERE (owner correction 2026-12-21: "use a copy of earth alpha or beta, earth charlie"):** all of this lives in the NEW book `@.apps/earth-moth-charlie` (a copy of Sphere alpha: own game.pdl, rooms, pages, data files; `ops` is the shared link alpha and beta also use), NOT in the live `earth-moth` book, whose `places.pdl` I had edited and then restored byte for byte (commit after e1e66b7b4). My first button test also ran against the live book and appended `MOVE` rows to its `state/ledger.txt` (see the report); do not test against the live book again.
- charlie `places.pdl` starts with five Triangle places: bermuda (32.30, -64.75), miami (25.76, -80.19), san_juan (18.47, -66.11) (real, approximate) and mothra_base (25.50, -70.40), tempt_island (23.00, -72.00) (ASSUMED positions, the owner picks). `latlon_cell_op 200 92 to_cell` puts Bermuda on cell (66, 66), Miami (59, 73), San Juan (66, 81): the whole Triangle is only about 15 cells wide, so the base and the island are *pieces* placed on the globe, not cells.
- `ops/triangle_op.c` (`dist`, `travel`, `inside`), `travel.pdl` (walk 5, boat 40, helicopter 250, jet 900 km/h: GAME CONVENTION), judge `jobs/triangle_judge.txt` (independent awk haversine; fails on a stub), harness case `earth_triangle` (7 checks; a mutant with the wrong radian factor turns 3 red). Values: Miami to Bermuda 1,665.64 km (the real world: about 1,670); base to island 321.84 km = 8.0 h by boat, 77.2 min by helicopter, 21.5 min by jet; both are inside the Triangle.

## 5. Milestones (each leaves a tool and a harness case; the proof is a photograph a stranger can check)
| # | Milestone | Proof |
|---|---|---|
| G0 | Triangle places, `triangle_op`, case (done) | case green, mutant red |
| G1 | The Triangle hotpoint buttons visible on the Earth page; raise the 16-button cap if the UI allows | photo of the buttons; each button jumps the camera to its place |
| G2 | Mothra Base as an entity piece at its lat/lon (Earth plan M1) | close photo at the right cell; wrong-lat control lands elsewhere |
| G3 | NEW CLONE spawns on the Earth page at the base (ledger POS in lat/lon, not page x/y); copy the `morning` cutscene | stranger test: start, NEW CLONE, see the arrival, from the on-screen instructions only |
| G4 | Tempt Island piece and a first slab city | photo; chunk pause counts |
| G5 | Helicopter/boat entity between base and island using `triangle_op` minutes; first mission copied from `missions.pdl` | the trip takes the computed minutes at the chosen time scale; mission reward is a GRANT row |
| G6 | Centroid nexus read-only: list clones of all instances from the chain; then a rule-gated trade | two instances see each other's clone; the trade row is refused when the rule says no |
| G7 | Voiced film: how to start the main game in the GUI (open the editor, pick the book, NEW CLONE, play, pause, save, LOAD CLONE, CENTROID) | mp4 + mp3; skill `game-viewer-instructions` |

## 6. Open decisions (OPEN)
1. Time scale: 77 minutes by helicopter is long for play; keep real time with fast-forward, or scale (GAME CONVENTION)?
2. Is the Earth page (an orthographic ball) where the player walks and drives, or the map from which they drop into a flat local page of the island? (The engine draws one page at a time.)
3. Where exactly are the base and the island (they are placeholders)?
4. Centroid: how do separate installs meet (a relay server, the Mac, a public node)? What is shared first: names, clones, or the chain only?
5. "Even if not, trades are possible": which rule row decides, and who sets it?

## 7. Evidence from the first window test (RAN 2026-12-21, run against the LIVE earth-moth book by mistake, now moved to charlie)
- The Earth page opened (round globe, minimap marker at Caserta, cell 106,57); the bottom-bar cell `stamps` (nav 15) opened the left bar with North, East, South, West and then one button per `PLACE` row: `> bermuda`, `> miami`, `> san juan` were visible (the list scrolls; the first 16 rows are shown).
- NOT proven: that a Triangle button jumps to the right cell. A typed nav number did nothing visible; two relay mouse taps appended `MOVE | 60 | 60 | goto` rows to the live ledger and the HUD position stayed 106,57 (the HUD may not have been redrawn, or the tap hit another button). Redo on charlie, with a fresh state folder, and compare the ledger row with `latlon_cell_op` (Bermuda 66,66).
