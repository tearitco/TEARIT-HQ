# ITEM CATALOG, THE WALMART, THE BUGGY, ORDERS TO HOUSES AND BUSINESSES, AND THE MUSEUM OF PEOPLE (design and roadmap, 2026-12-14)

**Owner's words (2026-12-14):** "we will do a museum of people and most importantly a dump of things like items sorted by type, weapons, furniture; use CDDA inventory item list and DF / RPG Maker item lists to generate before we start inventing stuff, but grab shopping lists from free workers, of blueprints, and we can store them in a 'walmart' which we will walk through with a buggy and buy stuff from, or order to our businesses/houses. Doc that and roadmap and do it."

Rule of this chapter: **generate from known lists first, invent last.** A new item is added only when no list below has it, with its source recorded in the row.

## 1. What exists now (RAN, 2026-12-14)
| Piece | Where | State |
|---|---|---|
| Taxonomy: 18 TYPEs, 12 DEPTs (store departments), SKIP prefixes, SKIPTOKENs, 150 KEYWORD sort rules | `@.apps/0_the_title_screen/catalog/item_types.pdl` | data, hand-written, a HEURISTIC first sort |
| `item_op` (verbs `ids`, `sort`, `check`) | `ops/item_op.c` | built strict; case `item_op` |
| The DUMP: every item-like CDDA id, sorted by type | `catalog/cdda_item_ids.txt` (3,585 ids), `catalog/items_cdda.pdl` | generated from the house tile list `shared/cdda-tiles.pdl` (14,440 unique ids; terrain `t_`, overlays, monsters, vehicle parts, furniture-on-map, fields and tileset connection pieces dropped; sprite variants `_m _f _mf` collapsed) |
| Counts by type (first sort) | food 82, drink 16, medicine 4, tool 46, weapon 107, ammo 26, armor 47, clothing 159, furniture 13, electronics 32, material 132, container 89, toy 3, sports 10, vehicle_part 28, book 37, jewelry 236, **misc 2,518** | the misc tail is real items the keywords did not catch (roadmap W1) |
| Store stock lists (shopping lists) from free workers | `jobs/stock_a|b|c.job.pdl` | see section 3 for the measured result |

## 2. Sources, licenses and what we copy (read before adding a list)
| Source | What we take | What we never take |
|---|---|---|
| **Cataclysm: DDA** (the house has its UltimateCataclysm tileset, CC-BY-SA 3.0, `#.NNEST_ASSETS/cdda-tilesets`) | the **id strings** of items (a name, found in the tile list) | pictures, statistics, descriptions, recipes, any JSON of the game. A row says `source cdda`. CC-BY-SA is share-alike: if the catalog is ever PUBLISHED (the approved-apps repo, the web copy), the ids' credit line and the license effect on derived data must be decided with the owner first. Not published today. |
| **Dwarf Fortress** (the house has `201.dwarf-fortress`, a Rust/C clone, and df tilesets; no raws) | item CATEGORY NAMES only (anvil, barrel, bolts, bed...), drafted by a worker from general knowledge, `source df` | raws, stats, material tables |
| **RPG Maker** default database (the house has the MV images) | generic category names only (potion, antidote, herb...), `source rpgmaker` | the default database values, the RTP art as items |
| **Everyday** items a worker names (`generic`) | names | none |
The free workers did **not browse the web** (their NOTES.md say so each time): the real item lists were not fetched from outside; the store stock comes from the worker's general knowledge checked by a script. A later job with a worker that really browses may fetch public retail category lists; it must list its sources.

## 3. The pipeline (data, one authority per fact)
`sources (id lists)` -> **item_op ids / sort** -> `items_cdda.pdl` (the DUMP, ITEM rows) -> **workers draft STOCK lists** (judged by `item_op check`: format, unique ids, cdda ids verified, at least 15 per department) -> `store/stock.pdl` (merged, checked again) -> **WALMART pages** (one per department) -> **BUY / ORDER ledger rows** -> **inventories** derived from the ledger.
Rows (all `" | "` separated, `#` comments):
- `ITEM | id | type | source` the dump. `STOCK | dept | id | name | type | price | unit | source` what the store sells; price in **tears**, an integer 1..999 (GAME CONVENTION, tuned later; a clone costs 1, a mission pays about 5; **never cash, never convertible to cash**).
- `BLUEPRINT | id | name | needs...` and `NEED | blueprint | item_id | qty` (the bill of materials: a shed needs planks, nails, hinges, paint). The blueprint list IS the shopping list: every NEED item must be a STOCK id (a check, W1).
- LEDGER rows (`state/clones.ledger`, hash chained like the others): `BUY | clone | item_id | qty | unit_price` (the price is IN the row, so a replay never depends on a later price change; total = qty x unit_price must not exceed the clone's tears), `ORDER | clone | item_id | qty | unit_price | destination | tick_ms` (a purchase delivered to a HOUSE or BUSINESS after a lead time; **delivered = now >= tick_ms + lead_ms, derived**, nothing is stored), `BUGGY | clone | take|return`.
- **Inventory is derived**: a clone's bag = the BUY rows minus later uses; a house's or business's stock = delivered ORDER rows minus what its blueprints consumed. No inventory file is a fact.

## 4. The Walmart
- A big page `walmart` (64 x 44 cells): an entrance with a **TAKE A BUGGY** hotspot, twelve aisles (one per department, shelf boxes in the department colour), registers, and a hotspot at each aisle head into the department page.
- One page per department, `shop_<dept>` (12 pages, GENERATED from the stock by `title_op shop <dept>` the way the clone chooser is: the driver rebuilds the page on arrival). Each item is a hotspot "NAME price"; **Enter beside it = buy one** (`act buy_<id>` -> a `BUY` row, or "not enough tears").
- **The buggy** (a shopping cart): you walk the store with it; while you hold one the carry limit is higher (a rule number in options, W3) and you may take items from several aisles into ONE checkout; without a buggy you carry a few things. The buggy is a vehicle row so it can later be driven like the garage cars.
- **Ordering instead of carrying:** a register hotspot "ORDER TO..." lists your houses and businesses (entities with ids, W4); an ORDER row delivers to one of them after a lead time (bigger things take longer). Businesses and houses consume stock for their blueprints and production (W5).
- Not built yet (this commit): everything in this section except the data it needs (taxonomy, dump, stock jobs). Section 6 has the order.

## 5. The Museum of People (design only today)
A showroom page like the car lot and the friend's Museum cars: **archetypes of people** (a baker, a mechanic, a pilot, a farmer, a nurse, a child, an elder, a soldier, a clown...) as small voxel or smooth figures from a table of real proportions (height, build), sorted by role, each with a plaque row (`PERSON | id | role | height_m | outfit items`). Outfits are ITEM ids from the dump (clothing, armor, tools), so the museum and the store use ONE item list. **Generic archetypes only: no real persons, no likenesses.** The friend's Museum of Pals page already has a pixel `person` and `bot` sprite and a part-based voxel generator to borrow from. Order: W6.

## 6. Roadmap
| Step | What | Judge | Status |
|---|---|---|---|
| **W0** | taxonomy + `item_op` + the CDDA dump (3,585 ids) + three worker jobs for stock lists + this doc | case `item_op`; the judge of each job (proved to pass and fail) | **DONE 2026-12-14** (stock results in the commit message) |
| **W1** | classify the 2,518 `misc` ids (workers, chunks of 300, judged by "every id once, a valid type"); extend KEYWORD rows from the answers; merge the three stock lists into `store/stock.pdl`; BLUEPRINT/NEED lists from a worker, with a check that every NEED item is in the stock | `item_op check` on the merge; a BOM check | next |
| **W2** | `walmart` page + 12 `shop_<dept>` pages; `title_op shop` and `act buy_<id>`; the `BUY` ledger row, tears check, inventory verb | harness case with hand values (tears before/after, replay, a hand-edited row refused); a live play-through photographed | next |
| **W3** | the buggy (BUGGY rows, carry limit as a RULE) and the register | case + photo | |
| **W4** | houses and businesses as entities; `ORDER` rows and delivery by the clock | replay case: an order is NOT delivered before its lead time and IS after | |
| **W5** | blueprints consume stock (build a shed from NEEDs); a business produces from stock | case per blueprint | |
| **W6** | Museum of People page (archetypes) | dimension judge like `geom_check_op` + photo | |
| **W7** | JS twin of the ledger rows (the web copy), license decision on publishing the catalog | a parity case C vs JS | owner decision first |
| **Later** | prices from a market model (the concept bank has `price` and `exchange` masters), items with real use in rules (a hammer lets you build) | | |

## 7. Design-choice test (D249)
1. **One authority per fact?** Yes: the catalog is data, prices are IN the ledger row, inventories are derived. 2. **Modular?** Yes: one op (`item_op`) for lists, `title_op` for ledger rows, pages generated from data, no per-item code. 3. **Scales to the 10th consumer?** Yes: a new department or item is a data row; a new source list is a row of SKIP/KEYWORD rules and an `ids` run. 4. **Long term?** Fits the roadmap to the car city (shops, trade, businesses) and the chain economy. 5. **House shapes?** pdl rows, C op, hash-chained ledger, harness case that can fail, generated projections.
**Open owner decisions:** (a) the currency scale: tears for everything (prices 1..999 against a start of 3 tears) or a second currency; (b) CDDA share-alike if the catalog is published; (c) whether a worker that really browses should fetch public retail lists.

## 8. ADDENDUM (owner, 2026-12-14, later the same day): OPEN WORLD, store kinds and a building swarm

**Owner's words:** "the walmart should have the look, feel, colours of a supermarket, like a Walmart, or even a mall, a separate shopping mall, and even a warehouse fulfilment center, and later port shipments; put that in docs and keep using free agents to swarm. Different buildings should all be on the same map (not teleports anymore for the car level), just a big open world with buildings all on the same map, spread them out. We were going to use buildings made from Grok. ... want an aircraft carrier? a different building shape? a garage? a hangar? you name it." and "widen the per-frame limit if you need".

### 8.1 What changed (built, RAN)
- **One open map: the town** (`town`, 240 x 248 cells = 480 x 496 m). `world_op` (`@.apps/0_the_title_screen/ops/world_op.c`, case `world_op` 15) composes it from `town_world.pdl`: `PLACE | file | dx | dy | prefix` moves a building's geometry file by whole cells and prefixes its shape names; `RAW` rows add roads. **To move a building edit `town_world.pdl`, never the generated `town_geometry.pdl`.** The garage in the base now has ONE hotspot, TOWN (OPEN WORLD); the chain of teleports between the showroom pages is gone (the old pages stay as desks).
- **Only two kinds of hotspot remain on the town:** BACK TO BASE and the INTERIOR doors (today: WALMART: ENTER at the supermarket door, which opens the department pages; the way back lands at the town spawn: a "return to the door" memory is a carry-forward).
- **Per-frame shape cap widened 256 -> 1024** (`BV_GPU_MAX_GEO`). The shader loops over only the shapes the frame actually holds, so small pages pay nothing more; **the frame cost of a full town on the owner's GPU is NOT measured yet** (roadmap T3).
- **Grok's buildings are in:** `jobs/grok_extract.js` runs Grok's three.js scenes (`XO/32.Dec/dec-14/20.GROK_PAYLOAD`) with a stub THREE and writes their boxes and cylinders as geometry rows (`grok_mall_geometry.pdl` 142 shapes, 3 storeys, atrium, stairs, 12 shop fronts; `grok_store_geometry.pdl` 63 shapes, aisles and shelves; 208 tiny shelf products dropped). Grok's dark palette is lightened in `town_tiles.pdl`.

### 8.2 Store KINDS (each its own building, its own look, one catalog)
| Kind | Look and feel | Departments | Status |
|---|---|---|---|
| **Supermarket (Walmart style)** | white box, blue facade band, yellow sign, glass entrance and canopy, blue-and-yellow sign tower, back dock, cart corrals, parking stripes, aisle shelves in red, orange and green | grocery, household, health, hardware, tools, garden, auto + later electronics, toys, sporting, clothing, furniture (stock lists in `store/stock.pdl`) | **building placed** (`b_supermarket.pdl`, free worker, 110 x 64 m); interior = the generated department pages; walking interior = roadmap T5 |
| **Mall** | three storeys, glass bands, atrium, shop fronts in colour, big sign | one shop per department, 12 fronts (Grok's design) | **building placed** (Grok); shops are not hotspots yet |
| **Warehouse / fulfilment centre** | very long low box, twelve dock doors, trucks at the docks, office annex, conveyor gallery | where ORDERS (section 3) are picked, packed and shipped to a house or business; the lead time of an `ORDER` row = the pick-pack time | **worker job running** (`b_warehouse`) |
| **Port** | container ship, quay cranes, container stacks, trucks | PORT SHIPMENTS: bulk imports for the stores and exports; a `SHIPMENT` row (container ids, ship, days) arrives by the clock like an order | **worker job queued** (`b_port`); the rows are later (roadmap T7) |
| **Hangar, garage, aircraft carrier** | grey arched hangar with a fighter; four-bay service garage; a 200 m light carrier with eight fighters | vehicle service, aircraft, naval | hangar PLACED; garage and carrier jobs running |

### 8.3 The swarm (how the buildings are made)
One free-worker job per building (the PACK of the cline-free-worker skill): a dimension table of REAL sizes (`jobs/b_<name>.dims.pdl`), a brief (`b_<name>.task.txt`), a recipe (`b_<name>.job.pdl`), judged by `geom_op` and `geom_check_op` (size, centre, shape count), then I read every line. Mac slots (3, opencode) and the desktop (kilo, 25 min a job) run in parallel. Reuse and scale: a design that is "like" another (a bigger warehouse, a second garage) is a `PLACE` of the same file at another offset, or a worker job that takes the first as its INPUT and scales it; never a copy-paste. **Workers do not browse the web**: sizes come from tables I supply (public specifications), real plans come from Grok through the owner (`XO/32.Dec/dec-14/21.GROK-PROMPT-buildings-list`).

### 8.4 Roadmap additions
| Step | What | Judge |
|---|---|---|
| **T1** | all swarm buildings placed in the town (warehouse, garage, carrier, port) | geom_check_op each + a photo of each |
| **T2** | replace worker buildings with Grok-plan buildings as they arrive (the same PLACE, a new file) | a dimension check against the plan |
| **T3** | MEASURE the frame cost of the full town (fps with 700 to 1,000 shapes, near and far) and, if needed, cull shapes by distance in the shader | a number, with the producer state next to it |
| **T4** | a first-person walk from the base garage to the Walmart door with the buggy | a relay-key play-through, photographed |
| **T5** | walkable supermarket interior (aisles are the department pages; items drawn as labelled boxes) | a photo of an aisle with item names |
| **T6** | mall shops as hotspots (one per department); the warehouse as the order desk | cases |
| **T7** | `SHIPMENT` rows and the port; trucks (traffic) bring stock to the stores | replay case: a shipment is not delivered before its time |

## 9. STATUS 2026-12-14 (end of the day): what is built since section 8
| Roadmap | State |
|---|---|
| **One city page** | the six showroom pages are COLLAPSED into `town` (256 x 248 cells, 1,182 shapes, 20 places, 0 footprint overlaps); the editor was opened on it (pictures XO dec-14 28 and 31) |
| **W1** stock | 349 items, 12 departments (household 45, furniture 49 after the fourth worker list); `item_op check` bad 0 |
| **W2** buying | `BUY` row, derived bag, generated department pages (case title_shop 19) |
| **W3** the buggy | `BUGGY` rows, carry 5 by hand / 40 with a buggy, Walmart hotspots TAKE A BUGGY / RETURN THE BUGGY (case title_orders 23) |
| **W4** orders | `ORDER` rows paid now, delivered by the clock (`delivered <dest> <now_ms>`), destinations as data (`destinations.pdl`); houses and businesses as entities NOT yet |
| **W5** blueprints | 16 blueprints with 119 NEED rows (free worker), judged by `item_op bom`; `title_op blueprints [id]` prints each cost DERIVED from the stock (fence 34 to single garage 236 tears); consuming stock to BUILD is NOT built (case title_blueprints 7) |
| **W6** Museum of People | built as a building with eight generic figures at real height (free worker, 76 shapes); the figures stand inside behind the door, not visible from outside |
| **T1** buildings | placed: supermarket, mall, grocery, warehouse, hangar, garage, carrier, port, hospital, school, gas station, fire station, police station (all but the mall and grocery from free workers; the workers did not browse) |
| **T3** frame cost | cap 2048; one headless town frame 1.2 s at 256 shapes vs 1.9 s at 994; fog culling is in the engine but its effect (gpu_geo_culled above 0) is NOT yet read from the owner's live report |
Still open: item names drawn as text in the shops, a walkable supermarket interior, houses and businesses as entities (order destinations), SHIPMENT rows and the port economy, blueprints that consume stock, the JS twin and the web copy, the Grok blueprint and building lists (prompts in XO dec-14 20 and 21).

## 10. STATUS 2026-12-14 (night): three town missions, driving, and five old bugs the walk uncovered
**Missions (data, `missions.pdl`, new optional columns `after` and `need`):** m_town (board, then the welcome sign in town, +5), m_supplies (bread, 2 apples, banana from the Walmart grocery to the dorm bunk, supplies leave the bag as DELIVER rows, +12, after m_town), m_truck (test drive 30 cells, buy the pickup, +6, after m_supplies). Hand economy: 2, 7, 1, 13, 1, 7 tears (observed in a real playthrough). New hotspots: MISSION BOARD (base 95,83), WELCOME SIGN (town 19,116), TEST DRIVE (41,74), SALES DESK (44,74).
**Driving:** ledger rows MOUNT, DISMOUNT, VEHICLE_BOUGHT, DELIVER; verbs mount, dismount, speed, drove; acts drive_<veh>, buyveh_<veh>. Distance is derived from POS rows while mounted. The dealer sells only after 30 driven cells. **The rmmc car was reused for its physics only:** `vox_op derive` on PART rows (`vehicle_data/rules.pdl`, a copy of the rmmc RULE and MATERIAL rows; the sedan equals the rmmc car exactly: 1149 kg, 20.6 m/s). New models: pickup 1908.6 kg, 26.58 m/s (7 cells per key); box truck 3231.4 kg, 21.43 m/s. Not reused: the voxel enter/exit/door verbs (the town is true geometry, a different world). One key = 600 ms at top speed, a GAME CONVENTION in options.pdl.
**Bugs found and fixed:** (1) `title_step` kept only 8192 of the town's 87,517 geometry cells, so most walls did not block a walk (now a grid; proof: wall cell on line 11194); (2) roads were cell height 4 (a 3.02 top rounded up), which would have walled every road (geom_op FLAT_EPS 0.05; 6836 town cells changed); (3) the garage desk still sent the player to the retired `lot` page, so the base had NO way into the town (desk rebuilt from rooms.pdl); (4) inventory printed x0 lines; (5) the driver showed only the first line of an action (a purchase hid MISSION DONE).
**New check:** `title_step <desk> reach` walks from the spawn: base 8 of 8, town 5 of 5; the garage's ARMORED CAR hotspot is NOT reachable (not fixed). Cases title_missions 47, title_drive 29 (three mutations each fail the intended checks); every other title case unchanged; web_mothra 1 to 5 failures because the unrepublished web copy differs (not synced: its JS twin lacks the new columns).
**Not built:** the moving car body in the live engine (no vehicle event kind; films compose it from the lot's shapes in a scratch desk), steering and turns, traffic collisions, hotspot markers and the clone are invisible on the base page (marker layer off, figure under the deck). Film: frames and playthrough scripts were made in scratch; narration and encode still to do, on jb.
