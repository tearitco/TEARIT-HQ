# Earth: slab cities, voxel mountains, roads and ramps, and the search box (plan, 2026-12-20)

Owner words (2026-12-20): "the earth is in flat slabs patterned around a sphere, so doing cities on top of those slabs should be pretty easy at a certain scale ... dont overthink it". Mountains: "voxel mountains like the sky island since everything is flat, with flat paved roads through mountains and 'triangle' ramp filler on voxel hills when necessary, or we can just fill them all, so everything stays diggable / minecraft destructable".
Companions: `EARTH-POPULATION-AS-ENTITY-PIECES-ROADMAP-AND-TIMELINE-2026-12-20.md` (M0-M8), `WORLD-BUILDING-TOOLCHAIN-HOW-TO-2026-12-19.md`, `STREAMING-AND-RENDER-TIERS-DRAFT-JUDGED-NOT-READ-IN-FULL-2026-12-20.md` (worker draft, unread).
Labels: OBSERVED = seen or run today; DESIGN = not built.

## 1. What the planet is (OBSERVED, `bv_raymarch.frag` lines ~293-320, `bv_render_3d.c` ~4641)
- A globe page draws ONE smooth sphere. Each cell of `cells.txt` is read by the hit point's x,z (a top-down lookup), so the grid is a flat map of tiles that the sphere shows; the tile slot picks colour and a small bump (sea 0, sand 1.4, grass 3.2, forest 4.5, snow 6, placed piece 9).
- The sphere's centre moves with the cursor so that the cursor cell is the top of the ball ("the pole is one cell under the cursor"). So jumping the cursor puts you on a flat patch, like Google Maps: this is why a place button works by moving the cursor (see section 5).
- One cell is about 218 km on planet alpha (R 92, 200 x 200). A city is about 10-30 km. So a city is a fraction of one cell: it needs its own finer grid. That is the "certain scale".

## 2. Slab cities (DESIGN)
1. A city is a **slab**: a flat rectangle of fine cells that REPLACES one globe cell's flat top when you are close (a level of detail, not a second world and not a child page; owner 2026-12-20: "no child page, entities load in depending on zoom").
2. Source data is the real data we already hold: `rta-battery` (Charleston 168x254 at 10 m), `rta-bay` (San Francisco 163x216 at 20 m), `rta-chicago`, `rta-giza`, `rta-jerusalem`, `rta-nyc` (`#.NNEST_ASSETS/`, `@.apps/rta/sources.pdl`).
3. Each building is a placed piece (hybrid, owner answer): a ledger piece for anything stateful (shop, house with an owner), a light placed-instance row for static buildings. A slab is therefore a LIST of rows, not a baked mesh: nothing to rebuild when one building changes.
4. Scale profiles (worker-derived numbers, not owner numbers): alpha realistic = person 0.35 cell, building 2x2x3; beta big = person 3 cells, building 12x12x20. The slab's fine cell size is a profile value, so alpha and beta are the same data at two scales (owner: alpha and beta are the control pair).
5. Orientation: the globe tile lookup is flat, so a slab needs no surface-normal maths while it stays small; only when slabs are viewed across the curve (far zoom) do shapes tilt wrong (OBSERVED earlier: flat shapes do not follow the surface). At far zoom a slab is a single coloured tile (tier 1, existing behaviour).
6. Build order: (a) one building on one slab by hand, (b) walk an entity across a slab, (c) Charleston slab from `rta-battery` through a `city_to_pieces_op` (a reusable tool, free-worker draft, judge = count of buildings against the source), (d) San Francisco, (e) tiers and culling (streaming draft). Each step ends with a photo and a harness case.

## 2b. Slab seams (DESIGN, the part to watch)
Neighbouring globe cells are different slabs. Roads and rivers crossing a seam must meet: store road and river rows in **globe-cell coordinates with a sub-cell offset**, never per slab, so both sides read the same row. Test: a road crossing the seam has the same endpoint from both slabs.

## 3. Height: voxel mountains, paved roads, ramps (DESIGN; owner's idea, kept as he said it)
- **Everything stays voxels.** A mountain is a stack of voxel columns on its slab, exactly like the sky-island pages (`rmmc_biome_op` columns, the 35-level cap applies to the 2D painter only; `geom3d.txt` has no cap, OBSERVED). So everything stays diggable and destructible, like Minecraft.
- **Heights come from real elevation**, scaled by the profile. OBSERVED limit today: the Earth page compresses height (ocean -5 levels, +1 above 2200 m, +3 above 4500 m), so real mountains are shallow bumps; slab heights need their own scale (per profile), separate from the globe's bump table.
- **Roads are flat paved strips cut through the voxel hills**, as the owner said: a road is a row (`ROAD | from | to | width`) that FLATTENS the columns it crosses to one level (cut where the hill is above, fill where below). The result is still voxels, so a road can be dug up.
- **Ramps are optional filler.** Two choices, both keep voxels:
  - FILL: raise every road cell's low side with voxel columns (steps of one voxel). Simplest, no new shape. Roads look stepped at small scale.
  - RAMP: use the engine's existing cell shapes (D195: slab and stair shapes, 2..5 = stair toward +z +x -z -x; OBSERVED in the shader grid decode) as the "triangle" filler where a road climbs one level. Smoother, still a voxel (diggable), no new renderer.
  Recommendation (DESIGN-CHOICE TEST, answer): FILL first, stair-shape ramps second; both are pure data in a `road_op` (one authority: the ROAD row; modular: no engine change; scalable: every city and country uses the same row; long term: matches "everything is a voxel, everything is destructible"; cost: low).
- **Destruction:** digging is a ledger row on the voxel (existing rmmc verbs). A dug road stays dug; the ROAD row is the plan, the ledger is the fact (no ghost data). A repair verb can re-apply the ROAD row.

## 4. Core and see-through (OBSERVED today)
Close to the ground the globe showed black holes and floating tiles; cause: the second (bump refine) ray at a grazing angle missed and dropped the shell hit; fixed in `bv_raymarch.frag` (commit `ea438cbf8`): the first hit is kept. A magma-orange core for a camera under the crust is in the shader but NOT seen yet (no camera went under the crust). Digging through the planet is a later question: it needs a real voxel interior, not a colour.

## 5. The place buttons and the search box
- OBSERVED: the left stamp bar lists one button per `PLACE` row of `@.apps/earth-moth/places.pdl`; two clicks (arm, run) call `earth_moth_op goto`, which writes the ledger row and moves the cursor and the camera (selector rewrite + Right/Left arrows + nudge; a 2 s re-assert because a sidebar click also arrives as a ground pick). Result: close view, camera mode 3, pitch -80, height -30. About 1 cell off in x on one run.
- DESIGN, search box: a text field above the buttons; typing filters the `PLACE` rows (substring, case-insensitive) and the first 16 matches become the buttons. Data source: `places.pdl` first (12 places, coordinates from memory, OPEN verify), later a gazetteer file (city, lat, lon, country) built from a public list by a free worker with a judge (known cities must land on the right cell). The filter is an op (`place_search_op <places.pdl> <text>` -> the stamp rows) called by the driver; a harness case with 3 positives and a no-match negative. Also: type "lat,lon" to jump to coordinates.
- Open: how a text field is typed in this sidebar (the house has the `jump:` typed-ref mechanism in `bv_menu_input.c` ~510, and cli_io fields; read them before building).

## 6. Open questions (owner)
1. Slab fine-cell size per profile (alpha realistic: 10 m like Charleston data; beta big: ?).
2. Ramps: fill-only first, then stair-shape ramps: confirm.
3. Elevation source for slabs: ETOPO5 is far too coarse (about 9 km). SRTM-class data needs a download: OK? (outside data; free; large).
4. Do slabs of different cities share one `cells` format with the globe cell, or a new `slab.txt`? (recommended: new `slab.txt` per city, referenced by a globe cell row, so the globe file never grows).

## 7. Owner answers and additions (2026-12-20, later the same day; his words in quotes)
1. **Slab cities: yes.** "this lets us proc gen and render only when zoomed, pause activity in chunks". So a slab is generated on demand and its simulation (animals, shops, traffic) is paused when it is not near the camera (chunk pause). DESIGN: a slab has states unloaded / paused / active, driven by camera distance with hysteresis (see the streaming draft); the ledger keeps the facts while it sleeps.
2. **Fine cell size: "not sure, default / hybrid".** Decision: the profile decides; default = hybrid (alpha realistic uses the real source resolution, e.g. 10 m for Charleston; the big profile uses "1 tile = 1 game tile").
3. **Big profile: "each tile can be 1 tile in game".** And: "prove this by making a risk or civilization style game soon": a `civ-planet` page reusing the civ-snes mechanics. A worker report (job civplanet, debil) is being drafted; mechanics stay ops (D92).
4. **Elevation data: do it on free workers.** Job hgt (jb) drafts `hgt_read_op` (SRTM tile reader, hand-value judge). Downloading real tiles is a separate, owner-visible step (outside data, large).
5. **Search box: yes.** Job psearch (mac) drafts `place_search_op` (substring and `lat,lon`, judged).
6. **Core:** "visible using camera zoom, but the player would have to dig or use the free cam; yes planet core". Planned: a real voxel interior later, with **caves and tunnels, caverns, lava, hordes and mobs, minerals** "like in minecraft". DESIGN only; the shader core colour is a placeholder.
7. **Ocean: "swimmable, have animals etc, so we may want sea floor data".** OBSERVED: the Earth page already reads ETOPO5 negative values (ocean floor depth) but compresses them to -5 levels. DESIGN: ocean columns get a real depth profile per profile scale (water volume = swimmable voxels; animals are entities with a depth band). Data: ETOPO5 (have, ~9 km) first; finer sea-floor grids (GEBCO, ETOPO 2022) are a later outside download, owner OK needed. SRTM tiles are land only (no ocean), so the hgt reader does not cover this.

## 8. civ-planet step 1 result (RAN 2026-12-20, `civ_sphere_op tile2ball 200 200 0 46 <x> <y>`)
- Caserta tile (106,57) -> ball (53,18); the centre tile (100,100) -> ball (47,46); San Francisco (37,60), Sydney (177,134) and (0,0) -> `far`.
- Meaning: the civ sphere op reads a W x H desk as a flat 360 x 180 degree map (equirectangular). The planet page's 200 x 200 grid is NOT that: it is the orthographic disc of the globe (OBSERVED in `earth_moth_op.c`: x = c + lon/180*R, y = c - lat/90*R, only inside the disc). The two projections disagree, so feeding the planet desk to the sphere op gives wrong places.
- Consequence (DESIGN, simpler than the worker report's steps 2-4): civ-planet should NOT use the sphere op. The planet page already is the ball view (jump, camera, markers all work). civ-planet = the planet page plus civ rules over the same 200 x 200 disc tiles; the sphere op caps (MAXW 64) then do not matter. What still needs deciding: adjacency and wrap at the disc edge (the page's step verb already reflects east/west through the centre and over the poles, OBSERVED `step_op`), sight and city-gap metrics on a disc, and sea movement.
- Next (not done): a `civ_planet_op` that loads the planet cells as the civ map (land/sea from the slots), one found-city verb on a planet tile, proven by replay plus a photo.
