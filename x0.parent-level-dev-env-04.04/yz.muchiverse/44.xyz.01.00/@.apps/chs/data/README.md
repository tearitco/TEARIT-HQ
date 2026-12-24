# chs: Charleston SC, Broad St x Meeting St (the Four Corners of Law) and Church St, human scale (1 cell = 1 block = 1 m), 2026-12-24

Method: skill `city-slice-human-scale` (`.claude/skills/city-slice-human-scale/SKILL.md`), same layout as `@.apps/ssf`. Built by data and ops only (no window, no engine, nobody has SEEN this desk in a window; checks below are text and number checks).
Labels: READ = read from a source file or service by me this session; DOC = taken from a document; CHOICE = my decision, replaceable; ASSUMED = nothing measured.

## The box (CHOICE, 215 x 298 cells, cap 220 x 300)
south 32.7752, west -79.9318, north 32.7779, east -79.9295 (about 215 m x 298 m; Meeting St crosses at x about 71, Broad St at y about 155 from the north edge; the Broad and Meeting traffic signal (OSM) lands on road cell 71,156). `geo.txt` in the desk = `-79.9318 32.7779 1` (west lon, north lat, metres per cell; the painter's cell formula: 110540 m per degree of latitude, 111320 x cos(south lat) per degree of longitude).
Fetch pad: 0.0004 degrees on every side (as in the SF recipe), so about 80 of the 159 saved footprints touch the box; the painter clips the rest.

## Sources
- Roads, paths, crossings, lanes, businesses, trees: OpenStreetMap through Overpass, ONE query (`overpass-query.txt`), saved raw as `osm-charleston.json` (base timestamp 2026-12-24T17:27:51Z, ODbL, attribute OpenStreetMap contributors). READ. Trap: `overpass-api.de` answered 406 to curl's default user agent and 200 with `-A "lyfedesk-city-slice/1.0 (one-box fetch)"`; `kumi.systems` and `private.coffee` answered 504 that hour.
- Building footprints: City of Charleston GIS, `https://gis.charleston-sc.gov/arcgis2/rest/services/External/EAM_ASSETS/MapServer/18` ("Buildings", 2017 outlines). READ. Its fields are OBJECTID, PID, BLD_ID, COMMENT, CENTROID_X/Y, AREA: NO height or storeys (the saved `rta-battery` pages dropped everything but OBJECTID and PID). Saved as `city-eam18-buildings.geojson` (143 polygons for the padded box).
- Building HEIGHTS: City of Charleston GIS `https://gis.charleston-sc.gov/arcgis2/rest/services/External/Applications/MapServer/14` ("Buildings3D", lidar-derived roof model: HGT_AGL, AVGHT_M, MAXHT_M, MINHT_M, TOPELEV_M, BASEELEV_M, ROOFTYPE). READ. Saved as `city-buildings3d-lidar.geojson` (203 pieces). Lidar acquisition year: NOT FOUND in the layer description, not verified. Licence of the city GIS data: NOT CHECKED (same status as rta-bay and the DataSF data).
- OSM building tags (`height`, `building:levels`): 183 building ways in the same Overpass answer; used only where no lidar piece matched.

## How a height is chosen (op `@.apps/chs/ops/chs_cut_op.c`, CHOICE of the rules)
Footprints = every layer-18 polygon, plus Buildings3D pieces (>= 12 m2) whose centre is in no layer-18 polygon, plus OSM buildings whose centre is in neither. Then per footprint, first rule that applies:
1. LIDAR: area-weighted mean of `HGT_AGL` (roof top above ground) of the Buildings3D pieces whose centre lies in the footprint (or that contain its centre). CHOICE of HGT_AGL over AVGHT_M: against the OSM heights on the same buildings (129 footprints that had both, many of the OSM values are levels x 3) HGT_AGL had rms difference 2.88 m and bias -0.91 m, AVGHT_M 3.31 m and -1.35 m, and AVGHT_M repeats exactly 16.20 on several buildings whose HGT_AGL differ (12 to 19 m), which looks saturated. The other value stays in `charleston-heights.tsv` (`lidar_avght_m`, `lidar_hgt_agl_m`).
2. OSM_HEIGHT: the OSM `height` tag (mapper-entered; its origin is not known).
3. OSM_LEVELS: `building:levels` x 3 m. The 3 m storey is an ASSUMPTION.
4. ASSUMED: 9 m = 3 storeys x 3 m (CHOICE: the house default in `rta_stand_op` is 12 m; most downtown buildings here are 2 to 4 storeys).
`charleston-heights.json` is written in the record shape the shared painter already reads for its HEIGHTS row (`{"sf16_bldgid":"<id>","hgt_mediancm":"<cm>"}`: the key names are the DataSF ones, the loader only looks for those two keys; the extra `src` key is ignored). One row per footprint, `charleston-heights.tsv` carries source and detail per footprint. No height is hidden: every footprint's source is a row there.

## Numbers observed (2026-12-24)
- Grid 215 x 298 = 64070 cells: building 21725, road 6164 (+ V 312 + H 388 centre-line cells), pavement/path 3462, open ground 32019, water 0.
- Footprints saved (padded box): 159 = 143 city layer 18 + 9 Buildings3D-only + 7 OSM-only. Of them LIDAR 136, OSM_HEIGHT 4, OSM_LEVELS 3, ASSUMED 16.
- Footprints that touch the real box: 80 = LIDAR 69, OSM_HEIGHT 3, OSM_LEVELS 2, ASSUMED 6. Heights of those: 3.0 m to 21.0 m, median 9.18 m; LIDAR only: 3.63 m to 19.26 m, median 9.39 m.
- Class letters in the desk (22 classes, nearest class): a 570, b 1212, c 6738, d 1723, e 3498, f 7970, g 14 cells (3, 6, 9, 12, 15, 18, 21 m).
- Windows (`bldg_facade_op`, style `facade-style.pdl` copied from ssf): 9602 voxedit rows from 4707 facade cells (engine cap 16384).
- OSM in the saved answer: osm_feat_op made 164 ways (11 car-road ways on 7 named streets: Broad, Meeting, Church, Chalmers, Queen, Elliott, Tradd; the rest footways, crossings, alleys as paths: 168 road + 296 sidewalk + 63 crossing + 557 path vertex rows) and 164 POIs in `osm-poi.tsv` (66 trees, 18 benches, 16 street lamps, 19 crossing nodes, 5 signals, 5 restaurants, 2 courthouses, 2 places of worship ...). The POIs are NOT yet joined to buildings and no shop units or interiors exist.

## Checks run (text only)
- Rebuilding from the saved raw files gives byte-identical `charleston-1m.pdl`, `charleston-heights.json`, `osm-poi.tsv`, `map.txt`, `extrusion.pdl`, `cells.txt`, `cells.rgba`, `voxedit.txt`.
- All 21725 building cells have a height and the map glyph is the nearest height class (21725 of 21725); 0 class letters on a 0-height cell, 0 non-building cells with a height (negative controls).
- Of the footprints whose vertex mean lies in the grid, the painted height equals the rounded height in the table for all 50 whose mean falls on a building cell (3 more fall on a courtyard or concave notch, not counted).
- The 31 OSM road vertices inside the box lie on road cells (R 4, H 16, V 11).
- The same suite as `rta_heights` (hand value, default, negative controls) exists for the shared ops; no new harness case was written for `chs`.

## Rebuild (from the house root `44.xyz.01.00`; quote paths; `TS` = `#.NNEST_ASSETS/rmmv-www-img/tilesets` at the repo root; one step at a time, each niced)
```
R=@.apps/rta/ops; C=@.apps/chs; O=/tmp/mf/chs/bin; mkdir -p $O; BD=$C/chs-pchq/pieces/system/maps/chs/board
nice -n 15 gcc -std=gnu11 -O2 -Wall -Wextra -o $O/rta_city_op $R/rta_city_op.c -lpng -lz -lm
nice -n 15 gcc -std=gnu11 -O2 -Wall -Wextra -o $O/rta_stand_op $R/rta_stand_op.c -lpng -lz -lm
nice -n 15 gcc -std=gnu11 -O2 -Wall -Wextra -o $O/bldg_facade_op $R/bldg_facade_op.c
nice -n 15 gcc -std=gnu11 -O2 -Wall -Wextra -o $O/osm_feat_op $R/osm_feat_op.c
nice -n 15 gcc -std=gnu11 -O2 -Wall -Wextra -o $O/chs_cut_op $C/ops/chs_cut_op.c -lm
# 0. (only to refetch; the saved files below are the inputs) -A is needed for overpass-api.de:
#    curl -A "lyfedesk-city-slice/1.0" --data-urlencode "data@$C/data/overpass-query.txt" ... see the query file; envelope for the two city layers = -79.9322,32.7748,-79.9291,32.7783 (inSR 4326, outSR 4326, f geojson, outFields as in the layer pages)
# 1. roads: service ways become 1 m paths (CHOICE: an alley or parking aisle must not be widened to a street), then the op
sed 's/"highway": "service"/"highway": "path"/' $C/data/osm-charleston.json > /tmp/mf/chs/osm-nosvc.json
$O/osm_feat_op /tmp/mf/chs/osm-nosvc.json /tmp/mf/chs/osm-feat.pdl /tmp/mf/chs/osm-poi.tsv
# 2. footprints and heights (last argument agl = HGT_AGL; 9 = the assumed default in metres)
$O/chs_cut_op $C/data/city-eam18-buildings.geojson $C/data/city-buildings3d-lidar.geojson $C/data/osm-charleston.json /tmp/mf/chs/bldg.pdl $C/data/charleston-heights.json $C/data/charleston-heights.tsv 9 agl
# 3. the painter file = header rows + roads + buildings
{ cat $C/data/header.pdl; grep -v '^#' /tmp/mf/chs/osm-feat.pdl; grep -v '^#' /tmp/mf/chs/bldg.pdl; } > $C/data/charleston-1m.pdl
# 4. paint, stand up, windows
$O/rta_city_op "$TS" $C/data/charleston-1m.pdl /tmp/mf/chs/out.png /tmp/mf/chs/out.grid      # exit 10 is normal: no water in this slice
$O/rta_stand_op "$TS" /tmp/mf/chs/out.grid $BD /tmp/mf/chs/out.grid.hgt
$O/bldg_facade_op $BD/map.txt $BD/extrusion.pdl $C/data/facade-style.pdl $BD/voxedit.txt
# 5. desk files the ops do not write: possession line, geo, spawn, player rig, sky
awk '{print} /^atlas_tiles=/{print "auto_possess=rig:asa"}' $BD/cells.txt > /tmp/mf/chs/cells.new && cp /tmp/mf/chs/cells.new $BD/cells.txt
echo "-79.9318 32.7779 1" > $BD/geo.txt
echo "80 146 200 40 40 rig:asa 0 8 8" > $BD/events.txt          # spawn: pavement cell NE of the Broad x Meeting junction (checked '.' in map.txt)
cp @.apps/ssf/ssf-pchq/pieces/system/maps/ssf/board/rig_asa.pdl @.apps/ssf/ssf-pchq/pieces/system/maps/ssf/board/rig_asa.skin.csv $BD/
cp $C/data/parallax.pdl $C/data/parallax.rgba $BD/            # the SF sky (CHOICE: "parallax like SF")
```
`rta_stand_op` also appends one byte to `cells.marker` on every run (a growth marker): harmless.

## Palette: what Charleston would want (CHOICE, NOT built: the shared op is SF-tuned and was not edited)
`rta_stand_op` colours walls by height class only: <= 15 m brick (red-brown), <= 40 m grey stone blocks, <= 80 m concrete, above glass. Most Charleston buildings here are 6 to 19 m, so the classes f (18 m) and up come out as grey stone, which is wrong for the district. Wanted: (1) a Charleston brick tile (soft red-brown, lighter mortar) for every height up to about 20 m; (2) pastel stucco tiles (Rainbow Row family: pale pink, buttercup, sky blue, sage green, cream) chosen per building id, so a row of party-wall houses alternates colours; (3) white or cream trim and dark green or black shutter bands in the window rows; (4) painted-wood white for the piazza (porch) side; (5) slate-grey or tin roof for roofs. A palette per building would need a per-footprint colour key (the heights file already carries one id per footprint) plus a style row in `facade-style.pdl`; piazzas (side porches), gas lamps, cobbles on Chalmers St and Philadelphia Alley are not modelled. The sky is the SF fog-bank parallax (CHOICE: copied); a clear Lowcountry sky would suit better.

## Not done / not verified
No window, no photo, no engine run: whether it LOOKS right, whether the rig spawns at 80,146 and walks, and whether the HUD prints the right lat/lon from `geo.txt` are all untested (the lat/lon only checked by hand against the signal node). Street widths: one global ROADW 10 (roads about 11 cells wide) instead of lanes x 3.2 m from the OSM `lanes` rows (Charleston side streets are narrower than Broad and Meeting). Crossings and sidewalks are painted as plain pavement paths. 6 ASSUMED + 2 OSM_LEVELS + 3 OSM_HEIGHT footprints inside the box have no lidar value. Buildings3D pieces on a footprint with several roof heights collapse to one height. Interiors, shop units and cars not made. A footprint hole (courtyard inside a polygon, 8 rings) is skipped by the painter, so a courtyard inside one outline is filled in as building.


> **Licence note (2026-12-24, lead):** the raw City of Charleston GIS GeoJSON downloads (EAM layer 18 and Buildings3D) are NOT committed: their licence was not checked. The derived footprints and heights are in charleston-1m.pdl and charleston-heights.tsv. The OSM extract is ODbL (attribution: OpenStreetMap contributors). data/parallax.rgba is the same file as the desk copy and is not committed twice.
