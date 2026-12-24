# ssf: SF Union Square, 4 blocks at human scale (1 cell = 1 block = 1 m), 2026-12-24

Rebuild (from the house root; tileset dir = `#.NNEST_ASSETS/rmmv-www-img/tilesets` at the repo root):
1. `rta_city_op <tilesets> @.apps/ssf/data/union-square-1m.pdl out.png out.grid`  (writes `out.grid` and `out.grid.hgt`, metres per cell)
2. `rta_stand_op <tilesets> out.grid @.apps/ssf/ssf-pchq/pieces/system/maps/ssf/board out.grid.hgt`  (height-class letters a..w, EXTRUDE rows in metres)
Sources: footprints and streets cut from `#.NNEST_ASSETS/rta-bay/bay.pdl` (DataSF, untracked); heights = DataSF Building Footprints `ynuv-fyni` (lidar, `hgt_mediancm`) for this box only, fetched 2026-12-24 (data.sf.gov, public). Unmeasured buildings default to 12 m (a stated default, not a measurement). Licence of DataSF data: NOT CHECKED here (same status as rta-bay).
