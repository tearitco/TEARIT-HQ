# civ-planet: reusing civ-snes (worker draft, findings read by Claude)

> Drafted by a free worker (job civplanet, debil, subq-savant-1.4-free); cite_judge accepted (69 evidence lines). Claude read all 41 FINDING lines (they match the slab plan and the Earth facts observed today); the EVIDENCE quotes are judged by script, not each re-read. Owner goal 2026-12-20: prove a Risk or Civilization style game on the planet, one tile = one game tile.

# CIV-PLANET-REUSE-REPORT

Read-only design report, 2026-12-20. Sources, and only these: `civ_plan.md`, `civ_rules.pdl`, `civ_tech.pdl`, `civ_state.pdl`, `civ_sphere_op.c.txt`, `slab_plan.md`.

Premise from the task: civ-planet is a new game page, a Risk or Civilization style game on the round Earth, and one game tile is one globe tile of the planet page. The exact civ-planet scope is not in the sources; GUESS it starts as a Civ-like slice because the civ-snes verbs are the mechanics this report can actually reuse. Each finding is REUSE, CHANGE, STEP or RISK, and every GUESS is marked.

## (a) What can be reused unchanged

The spine of civ-snes is data plus one append-only ledger; none of it needs a second engine for civ-planet.

FINDING | REUSE | The rules stay data: a planet mode is new RULE rows, and their hash in the NEW row still ties a ledger to its rules.
EVIDENCE | civ_rules.pdl | The hash of every RULE row is in the first ledger row: edit a number after a game began and the ledger is refused (exit 14).

FINDING | REUSE | The ledger is the save: replay is exact, so civ-planet needs no separate save format.
EVIDENCE | civ_plan.md | the ledger IS the save (replay is exact); no slot menu

FINDING | REUSE | The tech tree is reusable unchanged as data: its advances, prerequisites and UNLOCK rows can feed a Civilization-like civ-planet without new code.
EVIDENCE | civ_tech.pdl | 54 advances with two prerequisites, transcribed in full.
EVIDENCE | civ_tech.pdl | the other 14 are the BASE advances named in the key's prerequisites or in the doc text

FINDING | REUSE | The sphere op is reusable unchanged as the globe view of any game that writes the same flat desk, because it reads no ledger, rule or game state.
EVIDENCE | civ_sphere_op.c.txt | No ledger, no rule, no state of the game is read or written
EVIDENCE | civ_state.pdl | The ball desk is a PROJECTION written by civ_sphere_op project to its own folder.

FINDING | REUSE | One desk feeding both the 2D and 3D views is reusable unchanged, the Teropoly lesson.
EVIDENCE | civ_plan.md | Teropoly proves one desk is read by both views: the game writes ONE description and the board draws it flat or extruded
EVIDENCE | civ_state.pdl | the desk the 2D and 3D boards read (one folder, one scene): a PROJECTION of the fold, safe to delete

FINDING | REUSE | The east-west wrap is already reusable for a round Earth: move, attack, found distance, fog, city gap and the rival agent all work modulo the map width.
EVIDENCE | civ_rules.pdl | map_wrap_x: 1 = the Earth map profiles (earth, earth_classic, earth_world) wrap east-west
EVIDENCE | civ_rules.pdl | the east edge touches the west edge: move, attack, found distance, fog, city gap, the rival agent all work modulo the map width

FINDING | REUSE | The state discipline is reusable unchanged: every runtime file is declared, and the desk is a projection that is safe to delete.
EVIDENCE | civ_state.pdl | every file civ-snes may leave, and what kind of fact it is (no ghost data, owner 2026-11-07).

FINDING | REUSE | The verb-page shape is reusable unchanged: one verb, one verbs.pdl row, one registry COMMAND row and one harness case with a sabotage per clause.
EVIDENCE | civ_plan.md | a rule is one verb + one `verbs.pdl` row + one registry COMMAND row + one case; a civ is a `SEAT` row and weights in data
EVIDENCE | civ_plan.md | One harness case per verb with hand-computed numbers and a sabotage per clause

FINDING | REUSE | A selected unit as a PREFERENCE and every outcome as a ledger row is reusable unchanged.
EVIDENCE | civ_plan.md | The selected unit is a PREFERENCE (a UI cursor), exactly as `play/pick.txt` is in rmmc. Everything that changes an outcome is a row.

FINDING | REUSE | The ETOPO5 Earth data is the reusable terrain source for the planet, since the Earth map already reads the file earth-moth reads.
EVIDENCE | civ_plan.md | The Earth map reuses the ETOPO5 file `@.apps/earth-moth` reads

## (b) What must change for a globe of about 218 km tiles

The planet page is a 200 x 200 flat tile grid shown on a sphere; the civ-snes board and the sphere op are sized and measured for a much smaller flat map, so size, metrics, poles and pieces are where the reuse stops.

FINDING | CHANGE | The map must be planet-sized: one game tile per globe tile means the full 200 x 200 planet grid, far beyond the sphere op's MAXW 64 and MAXT 4096 and the civ-snes huge preset of 60 x 40.
EVIDENCE | slab_plan.md | One cell is about 218 km on planet alpha (R 92, 200 x 200).
EVIDENCE | civ_sphere_op.c.txt | #define MAXW 64
EVIDENCE | civ_sphere_op.c.txt | #define MAXT 4096
EVIDENCE | civ_rules.pdl | the huge preset (60 x 40 = 2400 tiles; under the desk limit 64 x 64)

FINDING | CHANGE | The sphere op must accept the planet desk or a window of it: a desk wider than MAXW is refused with exit 5 today, and that refusal has no case row.
EVIDENCE | civ_plan.md | Not tested on the 60 x 40 huge map: the desk limit is 64 x 64 and MAXT 4096, the code refuses larger input with exit 5 but that refusal has no case row.

FINDING | CHANGE | The game must choose its sphere renderer: the planet page shows a 200 x 200 flat tile grid with the cursor cell at the top of the ball, while the sphere op maps a full 360 by 180 W x H map onto a chord ball, and they are not the same projection.
EVIDENCE | slab_plan.md | Each cell of `cells.txt` is read by the hit point's x,z (a top-down lookup), so the grid is a flat map of tiles that the sphere shows
EVIDENCE | slab_plan.md | The sphere's centre moves with the cursor so that the cursor cell is the top of the ball
EVIDENCE | civ_sphere_op.c.txt | Tile (x,y) of a W x H map is the patch lon (x+.5)/W*360-180, lat 90-(y+.5)/H*180
EVIDENCE | civ_sphere_op.c.txt | The ball is the earth-moth chord ball (planet_ball_op / earth_moth_op): an N x N desk, N = 2R+1, centre (R,R)

FINDING | CHANGE | The view must cover more than a hemisphere: the ball shows one hemisphere at a time, so rotation and probably a whole-planet mode are needed, and the rotation keys are not wired.
EVIDENCE | civ_plan.md | The ball shows one hemisphere at a time (rotation, not a full planet at once).
EVIDENCE | civ_plan.md | no key is wired: the rotation and flat/sphere keys need `keys.pdl` and `civ_driver.c`

FINDING | CHANGE | Pole handling must change: the ball clamps latitude to the edge tile rows, squeezes many tile columns into few ball columns, and draws no tile that falls between ball columns.
EVIDENCE | civ_sphere_op.c.txt | *ty = y < 0 ? 0 : y >= H ? H - 1 : y;
EVIDENCE | civ_sphere_op.c.txt | no tile is invented, tiles that fall between ball columns are not drawn.

FINDING | CHANGE | The flat metrics must change: citygap is Manhattan, sight is Chebyshev and a city works a square fat cross, none of which is a metric on a sphere, and only the east-west wrap exists.
EVIDENCE | civ_rules.pdl | citygap = the smallest Manhattan distance between two cities
EVIDENCE | civ_rules.pdl | fog: a unit or city sees this many tiles in every direction (Chebyshev), and remembers
EVIDENCE | civ_rules.pdl | the city works its centre plus `size` tiles with dx*dx + dy*dy <= city_radius_sq (5 = the 21-square fat cross of the real game)

FINDING | CHANGE | Pieces must change: pieces stand toward the viewer, not along the radius, so at the limb they stand beside the ball surface.
EVIDENCE | civ_sphere_op.c.txt | Pieces are upright columns on top of their ball column (the engine draws axis-aligned cubes/columns only)
EVIDENCE | civ_sphere_op.c.txt | toward the viewer, not along the radius

FINDING | CHANGE | Cities need the slab level of detail: a 10-30 km city is a fraction of a 218 km globe cell, so a finer grid replaces the cell's flat top when close.
EVIDENCE | slab_plan.md | A city is about 10-30 km. So a city is a fraction of one cell: it needs its own finer grid.

FINDING | CHANGE | Slab seams must be stored in globe-cell coordinates with a sub-cell offset, never per slab, so both sides of a seam read the same row.
EVIDENCE | slab_plan.md | Neighbouring globe cells are different slabs. Roads and rivers crossing a seam must meet
EVIDENCE | slab_plan.md | never per slab, so both sides read the same row.

FINDING | CHANGE | Sea movement must be added: water is impassable for land units and ships and ocean travel are not in the civ-snes slice, while much of the Earth is water.
EVIDENCE | civ_rules.pdl | movement: cost of entering a tile (water is never entered by a land unit); move points per turn; the last step may overspend
EVIDENCE | civ_plan.md | ships and ocean travel

FINDING | CHANGE | Shared and per-game RULE rows must be decided early: editing a rule or tech file after a game began refuses that ledger.
EVIDENCE | civ_rules.pdl | The hash of every RULE row is in the first ledger row: edit a number after a game began and the ledger is refused (exit 14).
EVIDENCE | civ_tech.pdl | its bytes are folded into the rules hash of the NEW row (edit it after a game began and the ledger is refused, exit 14).

## (c) Build order, six steps, each ending in a photo or a harness case

1. Measure, 2. make the sphere op planet-sized, 3. add the wrapped-globe rules, 4. settle the poles, 5. wire the view and photograph it, 6. ship one playable page.

FINDING | STEP | Step 1: measure the planet desk with the existing stats and poles verbs on the 200 x 200 fixture and add the missing case row for the over-limit refusal, ending in a harness case.
EVIDENCE | slab_plan.md | One cell is about 218 km on planet alpha (R 92, 200 x 200).
EVIDENCE | civ_plan.md | Not tested on the 60 x 40 huge map: the desk limit is 64 x 64 and MAXT 4096, the code refuses larger input with exit 5 but that refusal has no case row.

FINDING | STEP | Step 2: extend the sphere op to the planet size by raising or windowing MAXW and MAXT and pin it with a harness case on the 200 x 200 fixture plus a sabotage, ending in a harness case.
EVIDENCE | civ_sphere_op.c.txt | #define MAXW 64
EVIDENCE | civ_sphere_op.c.txt | #define MAXT 4096

FINDING | STEP | Step 3: add a planet RULE profile for the wrapped globe and a harness case proving move, found, fog and city gap agree across the seam, ending in a harness case.
EVIDENCE | civ_rules.pdl | map_wrap_x: 1 = the Earth map profiles (earth, earth_classic, earth_world) wrap east-west
EVIDENCE | civ_rules.pdl | the east edge touches the west edge: move, attack, found distance, fog, city gap, the rival agent all work modulo the map width

FINDING | STEP | Step 4: define pole adjacency, sight and picking at the top and bottom rows and case them against the poles output, ending in a harness case.
EVIDENCE | civ_sphere_op.c.txt | no tile is invented, tiles that fall between ball columns are not drawn.
EVIDENCE | civ_sphere_op.c.txt | *ty = y < 0 ? 0 : y >= H ? H - 1 : y;

FINDING | STEP | Step 5: wire the rotation and flat/sphere keys in keys.pdl and the driver, then photograph the ball in 2D and 3D in the real window on debil, ending in a photo.
EVIDENCE | civ_plan.md | no key is wired: the rotation and flat/sphere keys need `keys.pdl` and `civ_driver.c`
EVIDENCE | civ_plan.md | NO real-window proof on debil, so no photograph of the ball

FINDING | STEP | Step 6: ship a minimal civ-planet page with one played turn, a unit crossing the seam and a city slab on one globe cell, proven by replay and verify plus a photograph, ending in a photo.
EVIDENCE | slab_plan.md | Build order: (a) one building on one slab by hand, (b) walk an entity across a slab
EVIDENCE | civ_plan.md | the ledger IS the save (replay is exact); no slot menu

## (d) Risks and unknowns

The largest risks are scale (the planet grid against the ledger and desk limits), the poles (a lossy ball), and the fact that no sphere view has been photographed in a real window yet.

FINDING | RISK | The planet map can outgrow the ledger: civ-snes refuses beyond 400000 rows and the replay tripwire is about 12000 rows, while every unit and city adds rows each turn.
EVIDENCE | civ_plan.md | refused beyond 400000 rows
EVIDENCE | civ_plan.md | below the D156 tripwire of about 12000

FINDING | RISK | The sphere op cannot draw the planet until its caps change, and the refusal path is itself untested.
EVIDENCE | civ_sphere_op.c.txt | #define MAXW 64
EVIDENCE | civ_plan.md | Not tested on the 60 x 40 huge map: the desk limit is 64 x 64 and MAXT 4096, the code refuses larger input with exit 5 but that refusal has no case row.

FINDING | RISK | The poles are lossy: a unit or city on a tile squeezed out between ball columns can be neither seen nor picked.
EVIDENCE | civ_sphere_op.c.txt | no tile is invented, tiles that fall between ball columns are not drawn.
EVIDENCE | civ_sphere_op.c.txt | the flat ASCII view of the ball desk reads as a round map

FINDING | RISK | The ball view is unproven in a real window: no photograph exists, so readability and piece placement are unknown.
EVIDENCE | civ_plan.md | NO real-window proof on debil, so no photograph of the ball

FINDING | RISK | A flat tile game may be unreadable in 3D, and the first photograph decides before any rule is polished.
EVIDENCE | civ_plan.md | a flat tile game may be unreadable in 3D (guidance section 7): the first photograph decides, before any rule is polished.

FINDING | RISK | Flat metrics can make rules that pass at the equator wrong near the poles, and GUESS city distance and city radius break first.
EVIDENCE | civ_rules.pdl | citygap = the smallest Manhattan distance between two cities
EVIDENCE | civ_rules.pdl | the city works its centre plus `size` tiles with dx*dx + dy*dy <= city_radius_sq (5 = the 21-square fat cross of the real game)

FINDING | RISK | The Earth grid and the planet grid may not line up: the Earth map is 9 degrees a tile at large while a planet cell is about 218 km, and no file defines the mapping.
EVIDENCE | civ_plan.md | The Earth map is 9 degrees a tile at large: Italy, Egypt, the Aztec home are tiles, not countries.
EVIDENCE | slab_plan.md | One cell is about 218 km on planet alpha (R 92, 200 x 200).

FINDING | RISK | A fresh clone has no Earth map: ETOPO5 is untracked, so civ-planet on the round Earth needs the file copied first.
EVIDENCE | civ_plan.md | a fresh clone has no Earth map until the file is copied; random maps never need it.

FINDING | RISK | The city slab work is unproven and seam bugs are likely, since neighbouring globe cells are different slabs.
EVIDENCE | slab_plan.md | Neighbouring globe cells are different slabs. Roads and rivers crossing a seam must meet
EVIDENCE | slab_plan.md | At far zoom a slab is a single coloured tile

FINDING | RISK | The ocean has no movement model yet, so a Risk-style game on Earth cannot cross the sea.
EVIDENCE | civ_rules.pdl | movement: cost of entering a tile (water is never entered by a land unit); move points per turn; the last step may overspend
EVIDENCE | civ_plan.md | ships and ocean travel

## Unknowns not settled by these files

Whether civ-planet shares `civ_op` or gets its own op, whether it is Risk-like or Civ-like, and how seats and turns are organised are GUESS-level decisions: the files here only prove the mechanics listed above. The one thing the sources settle is that the globe view is a pure projection of a flat desk, so a civ-planet renderer can be swapped without touching the game rules.
