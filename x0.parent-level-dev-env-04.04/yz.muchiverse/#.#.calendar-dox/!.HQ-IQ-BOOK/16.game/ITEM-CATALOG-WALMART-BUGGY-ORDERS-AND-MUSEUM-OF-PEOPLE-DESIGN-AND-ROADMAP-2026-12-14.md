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
