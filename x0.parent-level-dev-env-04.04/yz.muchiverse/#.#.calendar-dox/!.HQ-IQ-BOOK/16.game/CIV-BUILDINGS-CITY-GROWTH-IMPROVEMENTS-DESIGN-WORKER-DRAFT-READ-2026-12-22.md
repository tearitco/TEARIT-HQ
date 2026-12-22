> STATUS 2026-12-22: DRAFT by a free worker (opencode subq-savant, job civdesign_buildings, judged ok), READ IN FULL by Claude. Design only: nothing here is built. Review notes: the 14 harness checks I hand-recomputed (C1, C3, C4, C8, C12, C13) are right; every building number is a GUESS (owner may tune); the work job uses the settler because no worker unit exists yet; POP row fields are the worker's guess and must be matched to the real civ_op POP row before building; C11 (walls) should be re-derived from the real wall_mult rule. Build order: city_yield, city_growth, city_build, terrain_work, each as pure module + op + RULE rows + case with a sabotage check.

# DESIGN-buildings.md

**Status:** read-only design draft (no code, no data file touched).

**Sources:** only the six given files: `civ_rules.pdl`, `civ_tech.pdl`, `civ_verbs.pdl`, `civ_state.pdl`, `gap_plan.md`, `rules_as_ops.md`.

**Labels:** `GUESS` = a number or name I invented because the six files do not give it (each has a removal condition, usually "read the real Civilopedia chart"). Everything else is quoted from the files with its RULE name. "Shields" is the display word for the file's `resources` (the R of F/R/T).

---

## 1. Scope and the house shape

The gap list ranks this work second and third: the city screen and growth are PARTIAL, terrain improvements and buildings are MISSING. This draft designs four rule ops, each in the house shape (D92: pure module + CLI op + RULE rows + registry row + harness case + event page):

| rule | pure module | CLI op | RULE rows | registry COMMAND | harness case | event page |
|---|---|---|---|---|---|---|
| city yield | `_shared-lib/rule_city_yield.c` | `ops/rule_city_yield_op.c` | yield_*, work_w_*, despot_cap, bld_*_pct, rate_* | `city_yield` | `harness/cases/city_yield.pdl` | `events/city_yield/event_pkg/pages/page_1/` |
| growth | `_shared-lib/rule_city_growth.c` | `ops/rule_city_growth_op.c` | food_per_citizen, food_box_mult, city_cap_noaq, city_cap_aq, bld_granary_keep_num/den | `city_growth` | `harness/cases/city_growth.pdl` | `events/city_growth/event_pkg/pages/page_1/` |
| buildings and queue | `_shared-lib/rule_city_build.c` | `ops/rule_city_build_op.c` | cost_*, upkeep_*, bld_* | `city_build` | `harness/cases/city_build.pdl` | `events/city_build/event_pkg/pages/page_1/` |
| terrain work | `_shared-lib/rule_terrain_work.c` | `ops/rule_terrain_work_op.c` | road_turns, farm_turns, mine_turns, road_move_cost, road_trade_add, farm_food_add, mine_res_add | `terrain_work` | `harness/cases/terrain_work.pdl` | `events/terrain_work/event_pkg/pages/page_1/` |

`<name>` placeholders are the template's own names in the architecture doc; the civ-snes deployment keeps its existing op path style (`ops/+x/civ_verb.+x` in `civ_verbs.pdl`). The registry row goes in `#.ref/menu/event_commands.registry.pdl`, and each op is one steppable command in Blueprintz.

Every number of this design is either an existing RULE (quoted by name) or a new RULE row ending in `# GUESS`. The RULE rows are part of the rules hash in the NEW ledger row, so a number edited after a game began refuses the ledger (exit 14).

---

## 2. Data rows

### 2.1 BUILDING rows (12)

Signature (the same one the gap plan gives): `BUILDING | name | cost | upkeep | effect | requires`.

The cost and upkeep columns hold **RULE keys**, not integers: numbers stay in RULE rows (the house rule), and a reader (op, panel) resolves the key. The tech column is a tech id that exists in `civ_tech.pdl`.

```
BUILDING | granary     | cost_granary     | upkeep_granary     | eff_granary     | pottery
BUILDING | barracks    | cost_barracks    | upkeep_barracks    | eff_barracks    | bronze_working
BUILDING | library     | cost_library     | upkeep_library     | eff_library     | writing
BUILDING | temple      | cost_temple      | upkeep_temple      | eff_temple      | ceremonial_burial
BUILDING | marketplace | cost_marketplace | upkeep_marketplace | eff_marketplace | currency
BUILDING | harbor      | cost_harbor      | upkeep_harbor      | eff_harbor      | map_making
BUILDING | aqueduct    | cost_aqueduct    | upkeep_aqueduct    | eff_aqueduct    | construction
BUILDING | courthouse  | cost_courthouse  | upkeep_courthouse  | eff_courthouse  | code_of_laws
BUILDING | walls       | cost_walls       | upkeep_walls       | eff_walls       | masonry
BUILDING | university  | cost_university  | upkeep_university  | eff_university  | university
BUILDING | amphitheater| cost_amphitheater| upkeep_amphitheater| eff_amphitheater| mysticism
BUILDING | smithy      | cost_smithy      | upkeep_smithy      | eff_smithy      | iron_working
```

Every required tech above is a TECH id in `civ_tech.pdl` (pottery, bronze_working, writing, ceremonial_burial, currency, map_making, construction, code_of_laws, masonry, university, mysticism, iron_working). The row says `requires`, and the `build` verb refuses 4 when the tech is unknown, naming it (the same style as `research`).

### 2.2 IMPROVE rows (3)

`IMPROVE | name | unit | terrains | effect`

```
IMPROVE | road | settler | grass forest hills mount | eff_road
IMPROVE | farm | settler | grass                  | eff_farm
IMPROVE | mine | settler | hills mount            | eff_mine
```

GUESS: `settler` is the worker, because the given rules have no worker unit (the gap plan lists only a worker sprite; a worker unit row with cost and moves is a later step). GUESS: the terrain lists; the real game allows more kinds, and civ-snes has only water/grass/forest/hills/mount.

### 2.3 New RULE rows (all GUESS)

Every row below is invented; the short reason is in the comment.

```
# ---- buildings: cost and upkeep (GUESS: no building number is in the given files)
RULE | cost_granary | 60         # GUESS
RULE | upkeep_granary | 1        # GUESS
RULE | cost_barracks | 40        # GUESS
RULE | upkeep_barracks | 1       # GUESS
RULE | cost_library | 80        # GUESS
RULE | upkeep_library | 1        # GUESS
RULE | cost_temple | 40         # GUESS
RULE | upkeep_temple | 1         # GUESS
RULE | cost_marketplace | 60    # GUESS
RULE | upkeep_marketplace | 1    # GUESS
RULE | cost_harbor | 60         # GUESS
RULE | upkeep_harbor | 1         # GUESS
RULE | cost_aqueduct | 120      # GUESS
RULE | upkeep_aqueduct | 2        # GUESS (a big work)
RULE | cost_courthouse | 80     # GUESS
RULE | upkeep_courthouse | 1     # GUESS
RULE | cost_walls | 60          # GUESS
RULE | upkeep_walls | 1          # GUESS
RULE | cost_university | 160    # GUESS
RULE | upkeep_university | 1     # GUESS
RULE | cost_amphitheater | 100  # GUESS
RULE | upkeep_amphitheater | 1   # GUESS
RULE | cost_smithy | 200        # GUESS
RULE | upkeep_smithy | 1         # GUESS

# ---- what the effect keys do (GUESS numbers; the mechanism is named)
RULE | bld_granary_keep_num | 1      # GUESS: on growth keep box * num/den
RULE | bld_granary_keep_den | 2      # GUESS
RULE | bld_library_sci_pct | 50      # GUESS
RULE | bld_temple_content | 1        # GUESS: one more content citizen
RULE | bld_marketplace_tax_pct | 50  # GUESS
RULE | bld_harbor_water_food | 1     # GUESS: per worked water tile
RULE | city_cap_aq | 12              # GUESS: the cap with an Aqueduct
RULE | bld_court_corrupt_pct | 50    # GUESS: corruption is a GAP, the term is 0 now
RULE | bld_university_sci_pct | 50   # GUESS
RULE | bld_amph_content | 1          # GUESS
RULE | bld_smithy_shield_pct | 50    # GUESS
RULE | bld_sell_pct | 50             # GUESS: a sold building returns half its cost

# ---- terrain improvements (GUESS: turns and the integer movement bonus)
RULE | road_turns | 2        # GUESS
RULE | farm_turns | 3        # GUESS
RULE | mine_turns | 3        # GUESS
RULE | work_mp_cost | 1       # GUESS: starting a job spends the unit's move
RULE | road_move_cost | 1     # GUESS: the integer form of the road bonus
RULE | road_trade_add | 1     # GUESS
RULE | farm_food_add | 1      # GUESS
RULE | mine_res_add | 1       # GUESS

# ---- the rival agent's new weights (GUESS)
RULE | aiw_building | 30      # GUESS
RULE | aiw_work | 10          # GUESS
RULE | aiw_queue | 25         # GUESS
```

### 2.4 Effect keys

| key | owner | reads | does |
|---|---|---|---|
| eff_granary | granary | bld_granary_keep_num/den | on growth keeps half the box |
| eff_barracks | barracks | vet_num, vet_den, vet_pct | units built here start veterans |
| eff_library | library | bld_library_sci_pct | science +50% |
| eff_temple | temple | bld_temple_content | +1 content citizen |
| eff_marketplace | marketplace | bld_marketplace_tax_pct | tax +50% |
| eff_harbor | harbor | bld_harbor_water_food | +1 food per worked water tile |
| eff_aqueduct | aqueduct | city_cap_aq | size cap 10 becomes 12 |
| eff_courthouse | courthouse | bld_court_corrupt_pct | corruption -50% (no corruption rule yet) |
| eff_walls | walls | wall_mult, wall_ignore_att | defence x3 unless the attacker is 12+ |
| eff_university | university | bld_university_sci_pct | science +50%, stacks with the library |
| eff_amphitheater | amphitheater | bld_amph_content | +1 content citizen |
| eff_smithy | smithy | bld_smithy_shield_pct | shields +50% |
| eff_road | road | road_move_cost, road_trade_add | entering cost 1, trade +1 |
| eff_farm | farm | farm_food_add | food +1 |
| eff_mine | mine | mine_res_add | resources +1 |

---

## 3. Tile yields (food, shields, trade)

### 3.1 Base yields (existing RULE rows)

| terrain | food | shields | trade |
|---|---|---|---|
| water | 1 | 0 | 2 |
| grass | 2 | 0 | 0 |
| forest | 1 | 2 | 0 |
| hills | 1 | 0 | 0 |
| mountain | 0 | 1 | 0 |

### 3.2 Improvements add to a tile

- road: trade + `road_trade_add` (1), and the entering cost becomes `min(terrain cost, road_move_cost)` = 1.
- farm: food + `farm_food_add` (1), only on grass.
- mine: resources + `mine_res_add` (1), only on hills or mountain.

Examples (hand-computed):

| tile | F/R/T | after Despotism cap |
|---|---|---|
| grass + farm | 3/0/0 | 2/0/0 (the cap takes 1 food) |
| forest + road | 1/2/1 | 1/2/1 |
| forest + mine | 1/3/0 | 1/2/0 |
| hills + mine + road | 1/1/1 | 1/1/1 |
| mountain + mine + road | 0/2/1 | 0/2/1 |
| water + harbor | 2/0/2 | 2/0/2 |

### 3.3 The Despotism cap (existing)

`despot_cap` 3: a square producing 3 or more of one thing loses one of it, under Despotism (the only government at the start). It is applied per square per kind, after improvements, to every worked square including the centre. Monarchy lifts it (stage F rule).

### 3.4 Which tiles a city works (existing STOPGAP)

The centre plus `size` tiles with `dx*dx + dy*dy <= city_radius_sq` (5), scoring each tile `work_w_food*F + work_w_res*R + work_w_trade*T` (2, 2, 1), best first, ties in scan order, each tile once, cities in id order. The score uses the yield the city would actually get (after improvements and the cap). The player does not choose tiles yet; a choice verb would need its own ledger row, because a choice changes outcomes.

---

## 4. City growth and starvation

The state of a city this design folds:

- `size` starts at `city_start_size` (1) and changes only by POP rows.
- `box(size) = (size + 1) * food_box_mult` (10): 20, 30, 40, ...
- `eat = food_per_citizen (2) * size`.
- `surplus = worked food - eat`.
- `stock` starts at 0 and carries between turns.

One endturn, in order:

1. `stock = stock + surplus`.
2. If `stock >= box(size)` and `size < cap`: append `POP | city | size | size+1 | grow`; `size = size + 1`; `stock = box(old) * keep`, where keep is 0 without a granary and `bld_granary_keep_num / bld_granary_keep_den` (1/2) with one; then `box = (size + 1) * 10`.
3. If `size == cap`: `stock = min(stock, box)` (the box stays full, nothing is born). The cap is `city_cap_noaq` (10), or `city_cap_aq` (12) with an aqueduct.
4. If `stock < 0` and `size > 1`: append `POP | city | size | size-1 | starve`; `size = size - 1`; `stock = 0`. At size 1, `stock = 0` (STOPGAP: the sources do not say what happens at size 1).

Turns to grow (a derived panel number) = `ceil((box - stock) / surplus)` when surplus > 0, else "STARVING" or "FULL".

POP already exists as a row kind of an attack (a captured city loses a point); this draft gives every population change the same kind with a cause field. GUESS: the exact fields of the existing POP row are not in the given files, so `POP | city | old | new | cause` is my shape.

---

## 5. Production, trade split and the build queue

### 5.1 Shields and the queue

- Each city has a queue: the BUILD rows of the city, in order, minus the BUILT and CANCEL rows.
- `build city kind` appends one item (a unit kind or a BUILDING name). Refused 4 when the item is already in the queue, already built, or its tech is unknown.
- Each endturn the city adds `shields` (worked resources after the cap and the smithy multiplier) to the first item.
- While shields >= the item's cost: append `BUILT | city | item`, subtract the cost (the overflow carries), pop the item. With an empty queue the shields are lost.
- A produced unit is placed on the city tile (the stack limit `stack_max_city` 6 applies); a produced building joins the city's building list.
- `cancel city kind` removes one queued item (`CANCEL | city | item`).

### 5.2 The trade split (existing rows)

Trade is split by the civ's rates (tenths, `rate_sum` 10, `rate_max` 6 under Despotism), default 0 luxury / 5 tax / 5 science:

- `lux = T * lux_rate / 10`, `tax = T * tax_rate / 10`, `sci = T * sci_rate / 10`.
- GUESS: the remainder `T - lux - tax - sci` goes to tax.

### 5.3 Multipliers and what each share does

- shields: `R * (100 + bld_smithy_shield_pct) / 100` with a smithy (integer floor).
- science: `sci * (100 + library + university) / 100` (sum the percentages, apply once).
- tax: `tax * (100 + marketplace) / 100`, then `treasury = treasury + tax - upkeep_total`.
- luxury: `lux / lux_step` (2) steps; each step makes one unhappy citizen content. A temple and an amphitheater each add one content citizen (GUESS counts). The unhappy count is `size - content_limit(difficulty) - steps - martial - temple - amph`. The effects of unrest are a GAP; the panel shows the count.
- science points go into the pool of the researched advance; at `tech_cost_base (30) * (known + 1)` the advance is learned at the endturn (existing stage C rule).

### 5.4 Upkeep and selling

`upkeep_total` = the sum of the upkeep RULE of every building in every city. After the tax is added, if the treasury is negative: sell the newest building of the city with the highest id, append `SELL | city | item | refund` where refund is `cost * bld_sell_pct / 100`, repeat until the treasury is not negative or no building is left. GUESS: the forced-sale rule and the refund. `sell city kind` does the same on demand (refused 4 when the city does not have it).

The treasury is derived (start_gold 50 + every tax - every upkeep + refunds), never stored.

---

## 6. The 12 buildings at a glance

| building | effect key | effect |
|---|---|---|
| granary | eff_granary | on growth keep half the box |
| barracks | eff_barracks | units built here start veterans |
| library | eff_library | science +50% |
| temple | eff_temple | +1 content citizen |
| marketplace | eff_marketplace | tax +50% |
| harbor | eff_harbor | +1 food per worked water tile |
| aqueduct | eff_aqueduct | size cap 10 becomes 12 |
| courthouse | eff_courthouse | corruption -50% (hook; no corruption rule yet) |
| walls | eff_walls | defence x3, ignored by an attacker of 12 or more |
| university | eff_university | science +50%, stacks with the library |
| amphitheater | eff_amphitheater | +1 content citizen |
| smithy | eff_smithy | shields +50% |

A building is one per city: `build` refuses 4 when it is already there. Selling removes it; building it again costs the full price.

---

## 7. The improvements: road, farm, mine

`work unit impr` (new verb):

- the unit must be on the tile, have a move point, and be allowed by the IMPROVE row (settler);
- the terrain must be listed in the IMPROVE row (road: grass forest hills mount; farm: grass; mine: hills mount) - refused 4 otherwise, and on water;
- the tile must not already have that improvement - refused 4;
- the verb appends `WORK | unit | tile | impr | turns_left` (turns_left = the RULE) and spends `work_mp_cost` move point.
- each endturn the job's turns_left drops by 1 (derived); at 0 append `IMPROVE | tile | impr`. The unit stays; GUESS: moving the working unit cancels the job (the WORK row without an IMPROVE is the record).
- an IMPROVE row changes the tile's yield for every later city yield, and the entering cost for movement (road).

---

## 8. Verbs

Existing verbs reused (from `civ_verbs.pdl`): `build` (units, now buildings too), `endturn` (production, births, upkeep), `rates`, `research`, `move`, `found`, `fortify`.

New verb rows in the same style:

```
VERB | work   | yes | ui | unit impr  | starts road, farm or mine on the unit's tile (refused 4 on water, on a terrain the IMPROVE row does not name, when the tile already has it, or with no move left); one ledger row WORK, then IMPROVE after the RULE turns
VERB | cancel | yes | ui | city kind  | removes one item from the build queue (refused 4 when it is not queued); one ledger row CANCEL
VERB | sell   | yes | ui | city kind  | sells one building for cost * bld_sell_pct / 100 (refused 4 when the city does not have it); one ledger row SELL
```

Each new verb is an event page (`page=yes`), so it gets a row in `civ_verbs.pdl`, a page in the events tree and a harness case, like every existing verb.

---

## 9. Ledger rows

Existing row kinds in the given files: `NEW` (start), `TURN` (endturn), `RATES`, `RESEARCH`, `FORTIFY`, `ATTACK`, `COMBAT`, `KILLED`, `VET`, `POP`, `ELIMINATED`, `VICTORY`, `AGENT`, plus one row per verb (`MOVE`, `FOUND`, `BUILD`, `SEAT` - the row kind is the verb name in capitals, as RATES/RESEARCH/FORTIFY show).

New rows of this design:

```
WORK    | unit | tile | impr | turns_left      # a job starts
IMPROVE | tile | impr                         # the job is done
BUILT   | city | item                        # a queue item completes
CANCEL  | city | item                        # a queued item is removed
SELL    | city | item | refund               # a building is sold
POP     | city | old | new | cause            # grow, starve or capture (existing kind)
```

Only inputs and pinned consequences are rows: the WORK job, the IMPROVE fact, the BUILD/CANCEL queue edits, the BUILT completion, the SELL sale and the POP size change. The per-turn counters between them are replayed.

---

## 10. Derived and never stored

- size, food stock, the box and turns to grow (fold of POP rows from `city_start_size`)
- shields in the current item, the overflow and turns to build
- the queue order (BUILD minus BUILT and CANCEL) and the building list (BUILT minus SELL)
- the improvement list of every tile (IMPROVE rows)
- the worked-tile choice, the improved tile yields, the Despotism cap
- the trade split, science pool, luxury steps, content/unhappy counts
- the treasury, the upkeep total, the score terms
- the whole city screen, the panel lines, the building sprites (`civ<N>_<kind>`), the jump row and the minimap colours

All of these are PROJECTIONS of the fold and are regenerated, never read back as input.

---

## 11. The city screen

The 2D board already draws `map.txt`, `cells.txt`, `events.txt` and the legend from the project op. The city screen is:

1. the board focused on the city's fat cross (the same projections, a camera rectangle): worked tiles highlighted, each with its F/R/T after improvements and the cap, road/farm/mine markers, the centre marked;
2. the side panel in `game_ui.txt` with the existing keys `nick_line`, `stat_line`, `stat_line2`, `next` plus GUESS keys `city_food`, `city_shields`, `city_trade`, `city_queue`, `city_buildings` (the driver writes them only when the bytes change).

A mock of the panel:

```
nick_line:   Tenochtitlan (Civ 1)      size 3   upkeep 3 gold
city_food:   food 8/40  +2   grows in 16   [--------##]
city_shields: shields 6/40 granary   +5   in 7
city_trade:  trade 5 = 0 lux / 3 tax / 2 sci   science 3 +50% = 4
city_queue:  1 granary 40 (7)  2 temple 40  3 warrior 10
city_buildings: walls, temple
```

The screen is read-only: tiles are chosen by the STOPGAP, so the cursor (`sel.txt`, a PREFERENCE) changes no outcome. If a later verb lets the player choose tiles, that choice must be a ledger row, because it changes yields. A separate projection file for the city page (for example `city_ui.txt`) would be a new file name (GUESS) and must be declared in `civ_state.pdl`, or `civ_op <ledger> audit <dir> <this file>` fails on a ghost.

---

## 12. The rival agent

The agent already scores candidates with data weights (`aiw_found` 100, `aiw_explore` 4, `aiw_walk` 1, `aiw_build` 20, `ai_cities` 2). This design adds GUESS weights `aiw_building` 30 (queue a building when the city is safe and its tech is known), `aiw_work` 10 (start a road or mine next to the city) and `aiw_queue` 25 (keep the queue non-empty). The agent appends the same verbs and rows as a human (build, work, endturn), so its play stays explainable and replayable, and personality stays a weight table, not code.

---

## 13. Harness checks (14, each hand-computed)

Each check runs the op alone with a scene and a sabotage that must make it fail (the negative check the house requires).

**C1 - growth.** Size 1, all grass, box empty. Centre 2 + one grass 2 = 4 food; eat 2; surplus +2; box = (1+1) x 10 = 20; 20/2 = 10 turns. Expected: `POP | 1 | 2 | grow` on endturn 10, stock 0. Sabotage: eat 1 per citizen -> grows on turn 7; box = size x 10 -> turn 5.

**C2 - granary.** Same city with a granary. At turn 10 stock = 20 x 1/2 = 10. Size 2: centre + two grass = 6 food, eat 4, +2; box 30; needs 20 -> 10 turns -> second POP on turn 20. Without a granary: stock 0, needs 30 -> 15 turns -> turn 25. Sabotage: keep the full box -> second POP on turn 15.

**C3 - starvation.** Size 3: centre mountain 0 + forest 1 + forest 1 + hills 1 = 3 food; eat 6; surplus -3. Turn 1: stock -3 -> `POP | 3 | 2 | starve`, stock 0. Sabotage: starve only when stock < -box -> no POP on turn 1.

**C4 - farm and the cap.** Size 1, centre grass 2, one farmed grass 2+1 = 3 -> capped to 2. Food 4, eat 2, surplus 2. Without the cap: 5 - 2 = 3. Expected 2.

**C5 - mine and the cap.** Forest 1/2/0 + mine = 1/3/0 -> cap -> 1/2/0. Hills 1/0/0 + mine = 1/1/0 (1 < 3, no cap). Expected R2 and R1.

**C6 - road.** Forest entering cost 2 -> 1; trade 0 -> 1. A warrior (mp 2) enters two roaded forest tiles but one unroaded. Expected 2 steps vs 1.

**C7 - harbor.** Water 1/0/2 + harbor = 2/0/2. Size 2, centre grass, two water: with harbor 2+2+2 = 6 food, eat 4, +2; without 2+1+1 = 4, +0. Expected +2.

**C8 - aqueduct cap.** Size 10, surplus +2, box 110, stock 108. Turn 1: 110. Without an aqueduct (cap 10): no POP, stock 110. With one (cap 12): `POP | 10 | 11 | grow`, stock 0. Expected 0 vs 1 POP.

**C9 - library rounding.** Trade 6, rates 0/5/5: tax 3, sci 3. Library: 3 x 150/100 = 4 (4.5 floored). Expected 4. Sabotage: round up -> 5.

**C10 - science buildings add first.** Trade 2, rates 0/5/5: sci 1. Library + university: 1 x (100+50+50)/100 = 2. Applying each with a floor: 1 -> 1. Expected 2.

**C11 - walls.** Warrior attacker 1 x combat_scale 8 = 8 < 12 -> defence x wall_mult/fort_none = 12/4 = 3. Veteran legion 3 x 8 x 3/2 = 36 >= 12 -> walls ignored, x1. Expected 3 vs 1.

**C12 - queue and overflow.** 7 shields a turn, queue [barracks 40, granary 60]. Turn 6: 42 -> `BUILT barracks`, 2 carried. Granary: 2 + 9 x 7 = 65 >= 60 -> `BUILT granary` on turn 15. Expected carry 2 after turn 6 and the granary on turn 15. Sabotage: overflow lost -> granary has 0 at turn 6.

**C13 - upkeep and the forced sale.** Two buildings (walls, granary), upkeep 2, tax 0, treasury 0. One endturn: -2 -> sell the newest (granary) for 60 x 50/100 = 30 -> treasury 28, upkeep 1. Expected `SELL | granary | 30` and treasury 28. Sabotage: no forced sale -> treasury -2.

**C14 - work turns.** Settler on hills, `WORK road` at turn 0, road_turns 2 -> `IMPROVE road` on endturn 2; then hills cost 2 -> 1 and trade 0 -> 1. Expected IMPROVE on turn 2. Sabotage: road_turns 3 -> turn 3. A MOVE row by the working unit before turn 2 means no IMPROVE.

---

## 14. Risks and open gaps

- **No worker unit.** The work job is given to the settler (GUESS); the real game's worker is a separate unit with its own cost and moves.
- **Corruption.** The courthouse effect is a hook; no corruption rule exists, so its percentage changes no current outcome.
- **Unrest.** The temple and amphitheater only change the content count; disorder effects are not modelled.
- **Movement bonus.** Roads give an integer cost of 1, not the real game's fraction (D93: integers only; a finer movement scale would be needed).
- **New files.** `buildings.pdl` (CONFIG) and any city projection file are new names (GUESS) and must be declared in `civ_state.pdl` before the audit passes; `buildings.pdl` bytes must be folded into the NEW row hash like `tech.pdl`.
- **All building numbers** are GUESS; they need the real chart or the owner's tuning.

---

## 15. Evidence and findings

EVIDENCE | civ_rules.pdl | one citizen eats 2 food per turn (PC-MAN)
EVIDENCE | civ_rules.pdl | the city works its centre plus `size` tiles with dx*dx + dy*dy <= city_radius_sq (5 = the 21-square fat cross of the real game)
EVIDENCE | civ_rules.pdl | STOPGAP the best of w_food*F + w_res*R + w_trade*T, first in scan order, each tile worked once (cities in id order)
EVIDENCE | civ_rules.pdl | a negative box starves one point down to size 1 (STOPGAP: the sources do not say what happens at size 1)
EVIDENCE | civ_rules.pdl | city_cap_noaq = the largest size without an Aqueduct (PC-MAN 10; the Aqueduct building is not built yet)
EVIDENCE | civ_rules.pdl | Despotism (the only government yet): a square producing this many of one thing or more loses one of it (PC-MAN)
EVIDENCE | civ_rules.pdl | trade split: rates in tenths, the sum is always 10 (SNES-MAN p.14)
EVIDENCE | civ_rules.pdl | City Walls 12 = x3 and replace fortification
EVIDENCE | civ_tech.pdl | ids are the names in lower case with _ for a space
EVIDENCE | civ_tech.pdl | the unit's att/def/cost/moves are RULE rows
EVIDENCE | civ_verbs.pdl | The rules are ONE op (civ_op, decision D157): every verb below is a rule of it, the ledger is the only authority.
EVIDENCE | civ_verbs.pdl | what a city makes: settler or warrior (refused 4 when it already makes that)
EVIDENCE | civ_verbs.pdl | Next turn: append TURN n+1, then production, births, fresh move points, then the rival agent plays (the only thing that advances time)
EVIDENCE | civ_state.pdl | the ledger is the authority; never delete, never hand-edit: verify refuses with 14
EVIDENCE | civ_state.pdl | a PROJECTION of the fold, safe to delete
EVIDENCE | civ_state.pdl | the driver writes the side panel keys (nick_line, stat_line, stat_line2, next) only when the bytes change
EVIDENCE | gap_plan.md | CITY screen and growth: food/shields/trade per worked tile, citizens, a build queue (PARTIAL: size number and one "making" line).
EVIDENCE | gap_plan.md | TERRAIN IMPROVEMENTS (workers: road, farm, mine; movement bonus on roads) (MISSING).
EVIDENCE | gap_plan.md | BUILDINGS (granary, barracks, library, temple, marketplace, harbor, aqueduct, courthouse, walls) and WONDERS beyond Apollo (MISSING).
EVIDENCE | gap_plan.md | Every new rule has a NEGATIVE harness check that must fail when the clause is sabotaged (lesson `rule_stomp`).
EVIDENCE | gap_plan.md | read by ONE op verb each; adding the 40th building adds a row and a sprite, no C.
EVIDENCE | rules_as_ops.md | a small reusable program invoked by name with data in and rows out
EVIDENCE | rules_as_ops.md | RULE rows, part of the rules hash, so a changed number is a different game and replay refuses a forged run.
EVIDENCE | rules_as_ops.md | A harness case that can fail sits beside every op
EVIDENCE | rules_as_ops.md | A pin copied from the program's output is not hand-computed; a case nobody has tried to break proves nothing.
EVIDENCE | rules_as_ops.md | runs the op ALONE with hand-computed expectations plus a sabotage proof

FINDING | VERB | The existing build verb is extended to queue any unit or BUILDING row and refuses 4 when the item is already queued, already built, or its tech is unknown.
FINDING | VERB | A new work verb starts a road, farm or mine job for a settler and appends a WORK row.
FINDING | VERB | New cancel and sell verbs remove a queued item and a built building and append a CANCEL row and a SELL row.
FINDING | ROW | Each BUILDING row is pipe separated as name, cost RULE key, upkeep RULE key, effect key and required tech, and every tech id exists in civ_tech.pdl.
FINDING | ROW | The three IMPROVE rows name road, farm and mine with their allowed terrains and effect keys.
FINDING | RULE | All 24 building cost and upkeep numbers and the 12 building effect numbers are new RULE rows, each labelled GUESS because the given files contain none.
FINDING | RULE | A granary keeps half the food box on growth, an aqueduct raises the size cap from 10 to 12, and a harbor adds one food to each worked water tile.
FINDING | RULE | A farm adds one food to grassland but the Despotism cap takes it back, so a farmed grassland still yields two food.
FINDING | RULE | A mine adds one resource on hills or mountains, and a forest with a mine is capped back from three to two.
FINDING | RULE | A road sets the cost of entering its tile to one and adds one trade, which is the integer form of the movement bonus.
FINDING | DERIVED | The food box, the shields in the current item, the queue order, the building list, the improvement list and the treasury are folded from the ledger and never stored.
FINDING | DERIVED | The worked-tile choice, the tile yields, the trade split, the upkeep total and the turns-to-grow numbers are recomputed on every read.
FINDING | CHECK | The design lists 14 harness checks, each with a hand-computed expected value and a sabotage that must make it fail.
FINDING | PANEL | The city screen shows size, food box and surplus, shields and the current item, the trade split, the worked fat cross with improvements, the queue, the buildings and the upkeep.
FINDING | AI | The rival agent queues buildings and starts improvements through the same verbs, with three new weights as GUESS RULE rows.
FINDING | RISK | No worker unit exists in the given rules, so the design gives the work job to the settler as a GUESS.
FINDING | RISK | Corruption has no rule yet, so the courthouse effect is a data hook whose percentage does not change any current outcome.
FINDING | RISK | A separate city screen projection file would be a new file name and must be declared in civ_state.pdl or the audit verb fails on a ghost.
FINDING | RISK | The road bonus is one move point instead of a fraction, because the existing movement costs are integers.
FINDING | RULE | Each of the four new rules keeps the D92 shape of a pure module, a CLI op, RULE rows, a registry COMMAND row, a harness case and an event page.
