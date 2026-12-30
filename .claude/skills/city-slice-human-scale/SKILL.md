---
name: city-slice-human-scale
description: Use BEFORE turning any real city (San Francisco, Charleston, Chicago, NYC ...) into a walkable 3D desk at HUMAN scale (1 cell = 1 block = 1 m): where the data is, the cut, the painter options, real lidar heights, facade tiles, windows, the book layout, how to view it, the free-worker and Grok split, and every trap found on the first one (SF Union Square, 2026-12-24).
---
# City slice at human scale: the method (first run: SF Union Square, 4 blocks, 2026-12-24)
Paths from the house `44.xyz.01.00/`; quote `&`, `@`, `#`. Worked example: book `@.apps/ssf` (README in `@.apps/ssf/data/`). Doc: HQ `16.game/WORLD-FROM-CITY-SLICES-AND-DUST-SCALE-2026-11-21.md` (last sections). Do the steps in this order; each has a judge.

## 0. Search the house first (the owner told me twice "we already have it")
`#.NNEST_ASSETS/rta-*` (bay = SF 20 m cells, battery = Centon 10 m, chicago, nyc, giza, jerusalem), `@.apps/rta/sources.pdl`, `#.NNEST_ASSETS/rta-sources/INVENTORY.pdl`. Never fetch a city we hold. Saved files may have DROPPED fields (rta-bay kept only id + shape, no heights).

## 1. Pick the box and the cell
Human scale = CELL 1 m; the painter caps at 220 x 300 cells, so one slice is about 4 city blocks (211 x 287 m). Wider areas: 20 m cells (the old way, not human scale). Choose the most popular place (SF: Union Square), say the box in the doc.

## 2. Cut a feature file (no new fetch)
Feature rows are `FEAT | kind | name | line/polygon | ring | lon | lat`, one row per vertex; a polygon building's NAME is its id. Cut with awk (scratch, never committed as .sh): group consecutive rows by kind|name|ring, keep a group if ANY vertex is inside the box padded by 0.0004 deg, then add `BOX | south | .. | west | .. | north | .. | east | ..` and `CELL | meters | 1 | origin_lon | W | origin_lat | S`.

## 3. Painter `rta_city_op <tilesets> feat.pdl out.png out.grid` (build: gcc -lpng -lz -lm)
Rows to add for a 1 m slice: `SHORE | off` (else open ground floods to water), `LINEGAP | 400` (default 80 m DROPS block-length streets: only a few streets showed until this), `ROADW | 14` (centre line to a 14 m street over open ground), `HEIGHTS | <json>` (writes `out.grid.hgt`, metres per building cell). Cases `rta_city`, `rta_city_hs`, `rta_heights`.

## 4. Real heights = better data (fetch ONLY the box)
DataSF Building Footprints (`ynuv-fyni`, host `data.sf.gov`, follow redirects with `curl -L`): `?$select=sf16_bldgid,hgt_maxcm,hgt_mediancm,hgt_median_m,shape&$limit=2000&$where=within_box(shape,<north>,<west>,<south>,<east>)`. Lidar, 2010. Use `hgt_mediancm`. Other cities: OSM `height`/`building:levels` (Overpass, often 502: retry later) or the city GIS layer; a height-less cell gets a STATED default (12 m), never a silent guess. Licence: not checked; say so.

## 5. Stand up the desk `rta_stand_op <tilesets> out.grid <desk dir> out.grid.hgt`
22 height classes (letters a..w without `i`, 3 to 130 m) with an EXTRUDE row each (the engine extrudes per glyph, not per building; max 255 levels). Walls get a facade tile by class: slots 9 brick (<=15 m), 10 stone (<=40), 11 concrete panels (<=80), 12 glass curtain wall; roofs keep slot 8. Tiles are procedural and deterministic (`paint_tile`). Without the 4th argument the old B = 3 behaviour is unchanged.

## 6. Windows and homes (jobs given to helpers)
`bldg_facade_op`: windows as `voxedit.txt` rows `x z level slot shape` (shape 6 = glass block), one band per 3 m storey, shop fronts on the ground storey, none on corners; cap 16384 rows in the engine (`BV_VOXEDIT_MAX`), so only windows near the player or a few hero buildings. Apartment templates and the stair/lobby core are DATA in the huum `huum-interior.pdl` row format (`ROOM | DOOR | ITEM`), reuse `huum_interior_op` and `decor_place`.

## 7. Make the book (additive, nothing live is touched)
`@.apps/<name>/<name>-pchq/pieces/system/maps/<name>/game.pdl` (copy bay-slice's, change the label) plus desk folder `board/` (cells.txt, cells.rgba, map.txt, extrusion.pdl, cells.marker, events.txt). No registry row: the folder layout is the registry. Keep the source data in `@.apps/<name>/data/` with a README that rebuilds it.

## 8. View it (new window, never the owner's)
Open a window, `CONFIRM_START_MAP:<book>` then `CONFIRM_SET_DESK:board`, wait about 45 s. Announce every step on the HUD with `banner_op`. Use `board_shot_op <S> <W> out.png shot <x> <y> <yaw> <pitch> 0 0 0 0` and open the PNG. DO NOT use the `eye` verb here: it is tuned for the frontier page and put the cursor at row 330 (outside a 287-row map), the engine drew only sky. The cursor must be inside the map.

## 9. Traps (each cost time)
- `sed` replacement containing a path with `&` inserts the matched text: use awk to write paths.
- Harness case args split on ` | `: write a shell pipe as `\p`, `||` as `\p\p`; an unquoted `&` in a path backgrounds the command: quote it.
- JSON scan offsets: `"sf16_bldgid":"` is 15 characters, `"hgt_mediancm":"` is 16; my first run was off by one and matched nothing (the test showed 0 heights, not an error).
- `#.NNEST_ASSETS` is NOT tracked in git; keep reproducible inputs in the book's `data/` folder.
- A window runs its own copy of the ops: a fix needs a NEW window. Never test in a window the owner is using (it happened again: he was clicking in the SF window).
- Report numbers you observed: the painter prints its counts, the harness cases pin hand values with negative controls.

## 10. Who did what (free helpers, 2026-12-24)
Grok (collab room): Golden Gate data `DELIVERY-2026-12-24e/GG`, then apartments and the building core `DELIVERY-2026-12-24f` (data only, DOC/CHOICE labelled). Free worker (`opencode` hy4, task template + pack): `bldg_facade_op` in a scratch copy, judged by the hand values in its TASK.md; the supervisor reads every line. Record the outcome of each helper job in the doc, including a failed one.

## 11. Better street data (added 2026-12-24)
DataSF centre lines have no width. One Overpass query for the box gives lanes (width = lanes x 3.2 m), sidewalks, crossings, signals, trees, benches and the named BUSINESSES (restaurants, cafes, shops) as points; save it in the book data folder (`osm-<place>.json`) and point-in-footprint each business to its building. Mirrors: try overpass-api.de, then kumi.systems, then private.coffee; 504/502 = retry later. The DataSF catalog search returned nothing on data.sf.gov.

## THE FAILURE LADDER (JB 2026-12-30: "it's important" - this is for every free-worker job)
1. **Free workers**, and **rotate machines** before giving up: a model that fails on one machine (Mac, jb desktop, Windows box) is tried on another; model names differ per machine. Never the laptop for heavy work.
2. Only when every free try on every machine has failed: **a Haiku subagent** writes it.
3. Only if Haiku fails too: **you** write it yourself.
The same script judge decides at every step. A failure is reported, never hidden. Prefer a reusable tool over a one-off.
(`oc_job_op` does this by itself: machines from `_shared-lib/oc_machines.pdl`, then Haiku, same judge. `OC_JOB_FALLBACK=off` stops the Haiku step.)
