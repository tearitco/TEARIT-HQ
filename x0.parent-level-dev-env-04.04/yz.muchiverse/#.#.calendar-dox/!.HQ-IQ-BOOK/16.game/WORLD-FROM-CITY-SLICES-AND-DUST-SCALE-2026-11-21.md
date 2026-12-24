# A whole world from the city slices (design only, 2026-11-21)

Nothing in this note is built. Centon and the bay slice stay the two worked examples. A later agent copies their pattern. It does not invent a new painter, and it does not start a Minecraft mode.

The planet ladder this note follows is `RPG-DUST-DESIGN.md` sections 3 to 5 (2026-10-23, proposed, not built): a scale row per level, a seed, a child hash, generated pages as cache, and an override ledger for anything a person changed. The ship-and-planets notes in `RPG-DUST-PETSLIKE-BOARD-DESIGN.md` (D12 to D19) are the same family: many planets, each with a seed, detail only where you are. The chemistry rulebook the index calls `DUSTOPIA-HACK.md` was not in the grok tree when this note was written. Do not treat this file as that rulebook.

## What the two cities already proved

Both cities are the same four files plus one op.

1. A CONFIG `.pdl`: one `BOX` (south, west, north, east), one `CELL` (metres, origin), and `FEAT` rows (`kind`, name, `line` or `polygon`, lon, lat). Kinds the painter knows: park, path, road, water, pier, building, beach.
2. `rta_city_op` rasters that file to a grid and a PNG. The grid caps at 220 by 300 cells. North row is file row 0. A grass cell that can reach the map border becomes water, which is how a harbour appears without a bay polygon.
3. `rta_stand_op` writes the editor desk. Building glyph `B` extrudes to height 3. The other glyphs stay flat.
4. `game_new_op` makes an editor book. The desk replaces the template board. The book shows up after the editor board is opened again.

Centon is 168 by 254 at 10 m (Charleston Battery through the College). The bay slice is 163 by 216 at 20 m (Dogpatch through the bridge landing, Salesforce Tower named on the nearest footprint). Real-city names on the data are labels of the source. The game name is Centon for the first slice only. The bay slice has no in-universe name. A later city keeps the real name on the source file until the owner names the place.

Play rules stay ops and ledger rows (`CAR`, `WALK`, `CASH`, `WANTED`, `MOM`). They are not part of the map generator.

## The setup menu is rows, like a Civilization start

The menu is a `.pdl` the editor can list. It is not a new window and not a branch in `game_core`.

```
WORLD | size    | small | standard | large
WORLD | body    | earth | moon | mars | seed
WORLD | seed    | <integer>
WORLD | cell_m  | 1000 | 256 | 20 | 10
WORLD | oceans  | 0.0 to 1.0
WORLD | detail  | centon | bay | <other stamp id>
```

Suggested sizes, in globe cells of about 1000 km, so the whole body fits one desk under the 220 by 300 cap:

| Size | Globe cells | What the player is choosing |
|---|---|---|
| small | about 16 by 8 | one band of a body, a test |
| standard | about 40 by 20 | one Earth-like body |
| large | about 80 by 40 | still one body, more coast |

`body=seed` means no downloaded city. `dust_seed` from the dust plan (a pure hash of the parent seed and the child address) fills land, water, and relief. `body=earth|moon|mars` means the coarse page is a scaled public raster, and cities are stamps on top. The same seed twice must write the same grid. A hand-edited generated file must not be the authority. Edits are `OVR` rows, as in `RPG-DUST-DESIGN.md` section 4.

A later `world_new_op` would read those rows and call the painter. It is not written. The five design-choice questions go in the decision log before that op.

## How detail sits on a coarse world

This is the dust scale ladder, used only at the levels a city needs.

| Level | Cell | Role |
|---|---|---|
| globe | about 1000 km | the body. One desk. Land, water, ice. |
| region | about 16 km | one coarse cell becomes a region page: coast, river, mountain. |
| area | about 256 m | a district. Still generated, or a scaled-down city stamp. |
| play | 10 m or 20 m | Centon and the bay slice, as they are now. |

Zoom is a door to the child page, not a new camera. The child seed is the hash of the parent seed and the address. The child page must agree with the parent cell: if the globe cell is water, the play page may not be a city, and a gate fails the build. `RPG-DUST-PETSLIKE-BOARD-DESIGN.md` calls that the conservation rule (the fine page has to agree with the coarse page you just left).

A downloaded city is an override, not a second planet. The stamp names a box on the globe. Inside that box the play page is the city `.pdl`. Outside it, the seed stands. Removing the stamp deletes nothing but the override. The coarse world remains. Charleston and San Francisco are the first two stamps. More cities are the same stamp with a new box and a coarser `CELL` so the grid still fits 220 by 300.

Do not store the whole Earth at 10 m. That is tens of millions of cells on a side. The dust plan already says a planet is a seed plus a ledger, and a page is generated when a window needs it.

## Cities worth a stamp, and where the file comes from

Use one source per city. Prefer a city footprint service that answers GeoJSON for a box. OpenStreetMap through Overpass is the fallback for roads, water, parks, and piers. Overpass was at capacity on 2026-11-21 (HTTP 502, then a mirror that returned no bytes). When it is busy, use the city portal. Do not download a state or a country extract. The game does not call these servers while it runs. The file is CONFIG, saved once under `#.NNEST_ASSETS`, not in git.

Cell size is chosen so the box fits the painter cap. 10 m is a neighbourhood. 20 m is a few districts. 256 m is a metro as one area page. The list is the source, not a promise that the pull has been run.

| Place | First source | Fallback | Scale that fits one desk |
|---|---|---|---|
| Charleston (done, Centon) | `gis.charleston-sc.gov` EAM buildings, MapServer layer 18 | Overpass | 10 m, the Battery box |
| San Francisco (done, bay slice) | `data.sf.gov` footprints `ynuv-fyni`, streets `3psu-pn9h` | Overpass | 20 m, Dogpatch to the tower |
| New York | NYC Open Data building footprints `5zhs-2jue` on `data.cityofnewyork.us` (`nqwf-w8eh` is 404) | Overpass | 20 m for lower Manhattan, or 256 m for the five boroughs. A FiDi box is already cached |
| Chicago | Chicago building footprints `syp8-uezg` on `data.cityofchicago.org` (the map view is `hz9b-7nh8`) | Overpass | 20 m for the Loop, 256 m for the city. A Loop box is already cached |
| Los Angeles | LA GeoHub (`geohub.lacity.org`) building outlines | Overpass | 256 m for the basin, 20 m for one neighbourhood |
| London | OS Open Zoomstack (`osdatahub.os.uk`, open download) | Overpass | 256 m for Greater London, 20 m for the City |
| Paris, Rome, Cairo, Lagos, Mumbai, Shanghai, Mexico City, São Paulo, Sydney, Tokyo | Overpass for a box the owner names | a national portal only after a person checks the licence | 20 m for a centre, 256 m for the metro |

Tokyo's national maps are at the Geospatial Information Authority of Japan (`gsi.go.jp`). Use them only after the licence for a game cache is read. Until then the stamp is Overpass.

Street names in the `.pdl` are source labels. They are not in-universe names.

## Moon and Mars

These are coarse bodies, not street grids. A city stamp does not apply until a person names a site.

| Body | What to download | What becomes the grid |
|---|---|---|
| Moon | USGS Astrogeology lunar maps (`astrogeology.usgs.gov`) and LRO (`lunar.gsfc.nasa.gov`) | elevation and a mare or highland class, cells of 10 to 50 km so the near side fits one desk |
| Mars | USGS Mars maps on the same Astrogeology site, MOLA elevation | elevation, a dust or ice class, cells of about 50 km |

HiRISE and LRO camera frames are pictures. They are not the walk grid. The same rule as Google Maps on the Battery note: a picture is not CONFIG. The raster that becomes `CELL` values is the elevation product, sampled down to the desk cap.

In-universe names for the Moon and Mars stay in `22.lore-ip`. This note does not assign them.

## The puller (2026-11-21)

There was no script. The one-off curls that built Centon and the bay slice are not a tool. The tool is `rta_pull_op` (`@.apps/rta/ops/rta_pull_op.c`), catalog `@.apps/rta/sources.pdl`, harness `rta_pull` (16 checks, no network: a local file copies, the same id twice matches, an unknown id and an oversize body write nothing, a `later` row is refused).

`list` prints each id. `pull <catalog> <id> <outdir>` saves one row. `http` uses curl with a 32 MiB cap. `file` copies a path beside the catalog. `later` is a named source that is not a desk-sized file, and the op exits 5 with nothing written.

The on-disk list, with sizes and sha256, is `#.NNEST_ASSETS/rta-sources/INVENTORY.pdl`. It is not in git. Any later game may read those files as CONFIG. The handoff that says what to build next is `XO/31.Nov/nov-22/0.rta-cities-handoff.md`.

Saved, outside git, under `#.NNEST_ASSETS`:

| Cache | What it is | Observed |
|---|---|---|
| `rta-battery/` | Charleston Battery through the College, already on disk | 16 MB |
| `rta-bay/` | Dogpatch through the tower, already on disk | 24 MB |
| `rta-sources/nyc-fidi.geojson` | NYC footprints `5zhs-2jue`, box 40.704 to 40.714, -74.018 to -74.008 | 281572 bytes, 270 features |
| `rta-sources/chicago-loop.geojson` | Chicago footprints `syp8-uezg`, box 41.878 to 41.890, -87.640 to -87.625 | 537079 bytes, 406 features |

The old NYC id `nqwf-w8eh` returns 404. The Chicago map id `hz9b-7nh8` is the map view. The table id above is the one that returned polygons. Both boxes came back under the 1500-row page cap, so the file is the whole box. Overpass still returned no bytes on 2026-11-21, so Paris and the other centre rows stay `later`. London Zoomstack, the LA hub, the lunar LOLA DEM, and the Mars MOLA grid stay `later` because each file is a whole country or a whole body. A Moon or Mars pull waits on a bounded elevation tile.

## What a later agent does, in order

1. Read this file and `RPG-DUST-DESIGN.md` sections 3 to 5. Read `RTA-BATTERY-CONVERSION-2026-11-21.md` for the painter.
2. Add the setup rows and one pure op that writes a tiny seeded globe. Harness: the same seed twice matches, a different seed does not, a water parent cell cannot host a city stamp.
3. One Earth coarse page from a public land-ocean raster, scaled into the desk cap. No cities yet.
4. Stamp Centon onto one cell of that page. The play page is the existing Centon desk. The conservation check compares the stamp's water fraction to the parent cell.
5. Repeat for the bay slice, then one city from the table above, at 20 m or 256 m, in a scratch house.
6. Moon or Mars is the same op with a different `body` row and no street layer.

Do not turn on the world clock. Do not put the generator in `game_core.c`. Do not download a new city until the owner names the box.

## Human-scale slice: SF Union Square, 4 blocks at 1 m cells (2026-12-24)

Owner 2026-12-24: "on a nearby island across a bridge, 4 blocks of the city data we have, the most popular section, at human scale"; we pretend the player is in Oakland and the far side of the bridge is the Golden Gate. No new fetch: the slice is CUT from the existing `#.NNEST_ASSETS/rta-bay/bay.pdl` (DataSF streets and footprints, 20 m cells in its own desk).
- **Data (local asset folder, untracked in git like `rta-bay`; rebuild with the cut below):** `#.NNEST_ASSETS/rta-sf-union/union-square-1m.pdl` (box south 37.7867, west -122.4086, north 37.7893, east -122.4062; CELL 1 m; 120 features: 9 named streets and 1736 footprint rows) and its `.grid` (211 x 287, glyphs `.KPRSWiB`: 15131 road, 30077 building, 15349 open ground). Made by an awk cut (keep a feature if any vertex is in the box plus 0.0004 degrees) and `rta_city_op`. Seen: the opened picture shows the Union Square plaza with four blocks around it and 14 m streets.
- **Painter options added to `rta_city_op`** (case `rta_city_hs` 3 PASS 0 FAIL with negative controls, `rta_city` 11/0 unchanged): `SHORE | off` (existing), `LINEGAP | <m>` (road vertices further apart than this start a new line; default 80 dropped every block-length street at 1 m cells), `ROADW | <m>` (widen a centre line over open ground only).
- **Not yet done, needs decisions:** (1) HEIGHTS: the footprints carry no height, `rta_stand_op` extrudes every building to 3; human scale needs real storeys (3 blocks a storey), so a height source or a rule is needed (the plaza ring has big stores of 6 to 10 storeys). (2) The ISLAND and BRIDGE: the huum island map is 188 x 131 and this slice is 211 x 287, so it is a second island/desk reached by a bridge; Grok's Golden Gate data (`13.agent-coms/GROK/DELIVERY-2026-12-24e/GG/`: DIMENSIONS.pdl with sources, CROSSSECTION, TOWER, COMPRESS.md options A main span 160 m and B 320 m, tower 227 m and deck 27 m kept at true size) says the real main span cannot fit; the owner picks A or B. (3) The slice uses the RPG Maker tile painter; a voxel/3D desk needs `rta_stand_op` plus the height rule.

### Update the same night: real heights and the `ssf` book
- **Better data fetched:** the saved DataSF file kept only id and shape. The public dataset `ynuv-fyni` (Building Footprints) carries lidar heights (`hgt_mediancm`); one small request for this box returned 67 buildings, heights 5 m to 133 m (median max-height 32 m). Saved as `@.apps/ssf/data/union-square-heights.json`.
- **Painter:** `HEIGHTS | <file>` row makes `rta_city_op` write `<grid>.hgt` (metres per building cell; 27510 of 30077 cells got a measured height, the rest are 0). **Stand-up:** `rta_stand_op <tiles> <grid> <desk> <grid.hgt>` turns each building cell into one of 22 class letters (3 to 130 m, nearest class) with an EXTRUDE row each; 0 = the 12 m default. Case `rta_heights` 6 PASS 0 FAIL (hand values 15 m class e, 12 m default class d, negative controls), `rta_stand` 5/0 and `rta_city` 11/0 unchanged.
- **Book `ssf`** (`@.apps/ssf`, desk `board`, 211 x 287): opened in a new window, the 3D view draws the real-height towers on the plaza ground. Rough: building walls use the roof tile, the ground tile is pixelated, there are no windows, no door, no interior, no entities. The `board_shot_op eye` verb put the cursor outside the map (it is tuned for the frontier page): use `shot <x> <y> <yaw> <pitch> 0 0 0 0` here.

## METHOD for the next city (owner 2026-12-24: "we will have lots more cities to do") and the build-out of `ssf`
The step-by-step recipe with every trap is the skill `city-slice-human-scale` (`.claude/skills/city-slice-human-scale/SKILL.md`): search the house first, cut the box (no fetch), painter rows (SHORE off, LINEGAP, ROADW, HEIGHTS), fetch ONLY the box for real heights, stand up with height classes and facade tiles, windows by an op, homes from templates, make the book, view it in a NEW window, helper split. Add a city by copying the `ssf` pattern: `@.apps/<city>/data/` (cut pdl, heights json, style, README), never code per city.
**Build-out state (2026-12-24 night, all seen or pinned by a case):**
- Facade tiles: `rta_stand_op` paints four procedural wall tiles (slots 9 to 12: brick up to 15 m, stone to 40 m, concrete panels to 80 m, glass curtain wall above) and gives every building cell the wall tile of its height class: 7806 brick, 12929 stone, 8131 concrete, 1211 glass cells in the SF desk. `rta_stand` 5/0 and `rta_heights` 6/0 still pass. Not yet photographed on a NEW window (the one open was the owner's; I stopped driving it).
- Windows: `@.apps/rta/ops/bldg_facade_op.c` (data: `@.apps/ssf/data/facade-style.pdl`) writes voxedit glass rows from the map: one band per 3 m storey, shop fronts on the ground storey, no glass on corners. Case `bldg_facade` 4 PASS 0 FAIL (hand values 24 rows / 16 facade cells / 25 building cells, negative controls). Whole SF desk: 15480 rows, under the engine cap `BV_VOXEDIT_MAX` 16384, max level 128; installed as the desk's `voxedit.txt`.
- Homes: Grok job H1/H2 delivered `DELIVERY-2026-12-24f/APARTMENTS.pdl` (studio 7x4 = 28, one bed 9x5 = 45, two bed 10x7 = 70, rows verified by hand against the huum `ROOM/DOOR/ITEM` format) and `CORE.pdl` (40x24 plate, stair, lift, lobby, corridor). NOT yet used: no op places units into a building yet (next: `bldg_units_op`, one hero building first).
- Free worker: `opencode` hy4 given the `bldg_facade_op` task with the pack and hand values: see the commit message for the outcome; the supervisor wrote the op (same spec) when no file arrived.
- **SEEN (2026-12-24, my own test window, photo XO `32.Dec/dec-24/0.ssf-union-square-facades-windows-sky-2026-12-24.png`):** street-level view from the street at cell 149,100: brick facades with the window bands, an asphalt street, blue sky over the fog-bank parallax (`SeaofClouds`, `@.apps/ssf/data/parallax.rgba`), and a glass-curtain tower far right. Ground now has its own tiles: slot 13 asphalt (roads), slot 14 sidewalk pavement (open ground); the grass-blade tile only remains for park cells. Rough: the lane-marking dots are speckly, no doors, no street furniture. **Camera trap:** `shot x y yaw pitch 0 0 0 <level>` with a NEGATIVE level puts the free camera under the ground (two photos showed the underside); use level 0 or above. Fog hides everything beyond about 30 cells, so shoot from a street beside a building.

### Better street and business data (2026-12-24, owner: "you should be able to find better street data")
Fetched ONE Overpass query for the Union Square box (works on `overpass-api.de`; `kumi.systems` answered 504 that minute, so try the next mirror) and saved it as `@.apps/ssf/data/osm-union-square.json` (288 KB, ODbL, attribute OpenStreetMap contributors). It holds what the DataSF centre lines lack: `lanes` on 54 streets (2 to 5), `sidewalk` tags, 190 footway segments (sidewalks, crossings, steps, pedestrian ways), 55 crossings, 11 traffic signals, 37 trees, benches (17), waste baskets (24), post boxes (8), bike parking (19), and the BUSINESSES: 19 restaurants, 14 cafes, 9 fast food, 6 bars and about 70 shops (26 clothes, 9 beauty, 7 shoes, 6 jewelry ...), 176 distinct names (Anzu, Hinodeya Ramen, Lori's Diner, E&O Kitchen and Bar, The Cheesecake Factory ...). The DataSF catalog API found nothing on `data.sf.gov` (empty result sets): go to a dataset id directly. **Use it next:** road width = lanes x 3.2 m (the Golden Gate DIMENSIONS use the same 3.2 m lane, COMPUTED) instead of the guessed ROADW 14; footways painted as sidewalks and crossings as zebra; POIs become shop/restaurant units on the ground storey of the building that contains them (point in footprint), the unit TYPE choosing an interior template. Not built yet.

- **Macro road paint (2026-12-24, owner: "right paving, macro not tiny yellow dots"):** `CENTER | on` row (with ROADW): `rta_city_op` marks straight road centre cells V (north-south) or H (east-west) by the road cells in a 9-cell window along the row and column (a slanted stair-stepped street still counts, a junction has both and stays plain). `rta_stand_op` paints smooth asphalt (no speckle) and a continuous double-yellow band tile for V/H (slots 3 and 5 reused in city mode; P path = pavement). Counts on the SF slice: 621 V + 615 H of 13895 road cells. SEEN on my own new window (XO 0.ssf-macro-roads-centre-lines): smooth asphalt, long yellow centre lines, brick facades with windows. Not done: crossings (zebra), bus/bike lanes, curbs, from the OSM data. Photo trap: a pitch of -85 shows the underside, keep pitch above about -60.

### Cars in a rhythm (2026-12-24, owner: "humans in different cars, drive them round, keep them in a rhythm to drive to the camera")
- **Built:** `@.apps/rta/ops/traffic_loop_op.c` (Haiku subagent, rebuilt and judged by me): cars on closed axis-aligned road loops, position = fmod(offset + speed x tick, L), heading, distance and in-view flag to a CAMERA row; case `traffic_loop` 9 PASS 0 FAIL (hand values at ticks 3, 6, 16, one of my own hand values was wrong, sqrt(101) = 10.050, and the subagent caught it against its own arithmetic). Rhythm = give each car an offset so one passes the camera every L / (n x speed) ticks.
- **Data:** Grok H5 `13.agent-coms/GROK/DELIVERY-2026-12-24h/RIG_CARS.pdl`: sedan and pickup rigs plus a seated-driver pose (wheel period 100 ms is a CHOICE).
- **Engine row format (read in bv_render_3d.c ~590):** `x y r g b <name> index dir pat [x0 y0 z0 x1 y1 z1]`, integer cells, name `rig:<rig>`; a car moves one cell per tick.
- **NOT done:** the rigs split into `rig_sedan.pdl` / `rig_pickup.pdl` in the ssf desk, a `traffic.pdl` loop round the plaza (Geary, Powell, Post, Stockton centre lines), a projection op writing the car and driver rows of events.txt from the ledger tick, the clock that advances the tick, a photo of a car passing the camera. Drivers: rig humans seated (the one-static-mesh limit rules out MakeHuman meshes for several drivers).

### 2026-12-24 evening: what was SEEN, what was not (cars, interiors, Charleston, lat/lon)
All numbers below were observed; pictures are in XO `32.Dec/dec-24/` (`0.ssf-restaurant-interior-and-street-door`, `0.charleston-broad-meeting-latlon`, `0.ssf-car-on-road-driver-not-visible`).
- **Lat/lon under the minimap (BUILT, SEEN on SF and Charleston).** A desk folder may hold `geo.txt` = `<west lon> <north lat> <metres per cell>`; the HUD prints the selector cell's `lat, lon` right-aligned under the corner map (`bv_render_3d.c`, `g_latlon`). Charleston cell 80,146 printed `32.77658, -79.93095`; hand check 32.7779 - 146/110574 = 32.77658. No file = nothing drawn.
- **Restaurant interior (BUILT, SEEN once).** `unit_place_op` carved Grok's RESTAURANT template into the building at 137,69 (rooms, kitchen partition, doors, glazed street row; case `unit_place` 7/0). First person at 146,76 shows a real carved room with brick walls and a floor, and the street door opening onto the street (sky and road behind it). NOT seen: tables and the bar (the first shot placed the marine INSIDE the solid bar block: place a marine on a free aisle cell, never on an ITEM footprint). Walls reuse the exterior brick tile and the floor the grey slab: interior materials (wood floor, plaster) need their own tile slots.
- **Cars (PARTLY).** `traffic_loop_op` + `road_path_op` + `traffic_events_op` (cases 9, 7, 8 PASS) drive two cars round a 565-cell road loop with a rhythm. The engine poses a schema-2 rig ONLY when it has the six human part names, so the car rigs map body=torso, windshield=head, wheels=arms and legs. SEEN: a car (dark body, wheels, pale windshield) on the Union Square road. NOT working: the seated DRIVER. The rig evaluator (`rig_pose_op ... @20 500 boxes 6`) puts the driver's torso at y 0.67 to 1.35 and head to 1.79, above the 0.85 body top, and the scene report counts all 33 rig boxes (5 rigs), yet the frame shows only a speck. Cause UNKNOWN (renderer side). Nothing about get-in-and-drive (GTA style) is built: that needs an event page and a ledger verb that attaches the possessed body to a car.
- **Charleston (DATA, SEEN once).** `@.apps/chs`, 215 x 298 cells, built by a subagent with `chs_cut_op` (lidar HGT_AGL heights for 69 of 80 footprints in the box, the rest labelled OSM or assumed). A street between two multi-storey brick buildings with windows is visible from the free camera. Known: grey stone above 15 m (SF palette), one global road width, courtyards filled.
- **Third person in huum (NOT FIXED, measured).** Doom's third person is a low over-the-shoulder view (tp_height 4.0, look-down 12); huum's is high (8.5, 20) and the marine hides behind the hotbar. The page camera hook now resolves page labels like "Interior Alpha (white walls)", so alpha/beta read their own camera.pdl; the 12 degree trial did not change the picture (the `u` key was sent before the desk was entered in that run), so the angle question is still open.
