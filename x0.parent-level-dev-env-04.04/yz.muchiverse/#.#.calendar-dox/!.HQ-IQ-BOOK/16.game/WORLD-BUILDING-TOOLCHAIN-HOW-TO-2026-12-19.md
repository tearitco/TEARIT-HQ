> Drafted by a free worker (job toolchain_doc, machine jb, model subq-savant-1.4-free, cite_judge accepted); read in full and corrected by Claude Sonnet 5.5. The worker's EVIDENCE/FINDING lines are removed; the corrections are in the last section.

# World-building toolchain: putting a model-library design on a flat page

This how-to is for a future agent who has to turn a model-library design into a flat page (a "desk") again. It uses only the files in this folder: the header fragments `hdr_geom_op.c.txt`, `hdr_geom_xform_op.c.txt`, `hdr_rmmc_biome_op.c.txt`, `hdr_split.c.txt`, and the run notes in `observed.txt`. Where a fact is not in those files it is marked unknown.

## 1 The chain in one picture

```text
planet_model_library.pdl                 planet_city.pdl (INSTANCE rows)
          \                               /
           \                             /
            v                           v
   (optional pre-pass) pdl_model_split_op    shift each "# FILE:" section so min z = 0
                       |
                       v
                geom_xform_op               place one model: move, scale, turn, recolour, rename
                       |
                       v
                   geom_op                  GEOMETRY rows -> BIOME cells + geom3d.txt
                       |
                       v
                rmmc_biome_op               BIOME/TILE/RULE/TREE rows -> the desk (flat page)
                       |
                       v
   desk_dir: cells.txt, map.txt, extrusion.pdl, cells.rgba,
             cells.marker, events.txt   (skin.txt untouched)
```

The split pre-pass is only needed when the library's z range goes below zero; the city chain that exists today goes straight from placement to painting.


## 2 Each tool

### geom_op

Purpose: reads GEOMETRY rows and writes BIOME rows (the 2D cells) plus, optionally, `geom3d.txt` (true primitives for the 3D engine).

Command line:

```text
geom_op <geometry.pdl> <out_biomes.pdl> [out_geom3d.txt]
```

Input rows (`#` comment, fields separated by `|`, spaces trimmed):

- Cell shorthand (2D only): `POLY`, `LINE`, `CIRCLE`, `RING`.
- True geometry (2D cells and 3D primitives): `PRISM` (convex polygon, concave refused), `SEG` (round rail / pipe), `CYL`, `BOX`.

Output: BIOME cells and one `GEO` row per true primitive in `geom3d.txt`; later rows overwrite earlier ones in the 2D cells.

Limits: the cell board is `W` x `H` = 512 x 512, a polygon has at most `MP` = 64 points, and a flat slab counts as the level it lies on (a car is not stopped by a 2 cm curb).

Exit codes: 0 ok, 2 usage, 3 file, 4 bad row. There is no partial success: on error the output files are removed.


### geom_xform_op

Purpose: move, scale, turn and recolour a GEOMETRY file so one model (a globe, a tower, a car from the planet-foundry library) can be placed many times.

Command line:

```text
geom_xform_op <in.pdl> <out.pdl> <ox> <oy> <oz> <scale> <tx> <ty> <tz> <name_prefix> [rot=0|90|180|270] [from>to ...]
```

Input rows it understands: `BOX`, `CYL`, `SEG`, `PRISM`. `#` lines and rows it does not know are copied as they are.

Transform: every point `p` becomes `t + R(p - o) * scale` (a quarter-turn rotation, clockwise seen from above in the page's x-right, y-down axes); z becomes `tz + (z - oz) * scale`. Box half sizes are swapped for 90 and 270 degree turns, and cylinder and segment radii scale by `<scale>`. `name_prefix` goes in front of every shape name (`-` means none); each `from>to` is a TILE prefix swap on the top and side columns.

Limits: PRISM and SEG points are written as whole cells; a prism that rounding makes degenerate or non-convex is dropped and counted on stderr.

Exit codes: 0 ok, 2 usage, 3 file, 4 a number does not parse. No partial success: the output is removed on error.


### rmmc_biome_op

Purpose: paint a desk (page) from BIOME DATA ROWS; the numbers live in `biomes.pdl`, the op holds none.

Command lines:

```text
rmmc_biome_op <biomes.pdl> <desk_dir>
rmmc_biome_op check <biomes.pdl> <desk_dir> [<src_desk|-> [key]]
rmmc_biome_op png <desk_dir> <out.png> [px_per_cell]
```

The first form repaints the desk in place. The `check` form reads the desk back and prints `key value` lines (with a key, only that value) for the harness. The `png` form makes a top-down picture.

Input rows of `biomes.pdl`: `RULE` (seed, noise_scale, snow_line, rock_tile, tile_px, tree_trunk, tree_leaves), `INCLUDE` (pull in another file; a later row with the same name replaces the earlier one in place), `TILE` (name, slot, png, fallback colour, tint, overlay), `BIOME` (shape `all`, `ellipse`, `rect`, `rim`, `span`; mode `flat` or `cone`; top and side tiles; optional cap and cap_from; jitter), and `TREE`.

What it reads and writes: it takes the island outline and underside depth from the desk's current `cells.txt`, then writes `cells.txt`, `map.txt`, `extrusion.pdl`, `cells.rgba`, `cells.marker`, and `events.txt`; `skin.txt` is untouched. It is deterministic: the same input gives the same bytes (integer-only seeded hash, no clock, no float in the painting).

Limits: exit 5 with nothing written if the board is over 256 cells, a height is above 255, or a height is outside the glyph table. Nothing is half written: the whole desk is built in memory first, then the files are written.

Exit codes: 0 ok, 2 usage, 3 a file is missing or unreadable, 4 a bad row (unknown tile, bad number, no biome rows), 5 engine limit.


### pdl_model_split_op

Purpose: split a model file into its `# FILE:` sections and shift each section so its lowest z is 0, so `geom_op` will accept it.

Command line: not documented in this folder. Only `hdr_split.c.txt` is present, and it is a source fragment (includes and the start of the `Entry` / table structs), not a usage header.

Observed behaviour: finished 52 rows, unfinished 44 rows, pair 1 row; `geom_op` then gives the same GEO counts.

Exit codes: not documented in this folder.


### page_from_model_op (planned)

Not written yet. No header, source or run notes for it are in this folder, so its command line, input rows, limits and exit codes are all unknown here.


## 3 Recipe: put a model library design on a flat page

1. Collect the design: `planet_model_library.pdl` holds the models and `planet_city.pdl` holds INSTANCE rows that place them.
2. If any z is negative (the Death Star library reaches z0 -15), run `pdl_model_split_op` first so each `# FILE:` section has its lowest z at 0. Its exact command line is not documented in this folder.
3. Place and transform the model with `geom_xform_op <in.pdl> <out.pdl> <ox> <oy> <oz> <scale> <tx> <ty> <tz> <name_prefix> [rot=0|90|180|270] [from>to ...]`; use `from>to` to swap tile prefixes and `name_prefix` to keep names unique.
4. Rasterise the geometry with `geom_op <geometry.pdl> <out_biomes.pdl> [out_geom3d.txt]`; this produces the BIOME cells and, if you name a third file, the 3D primitives.
5. Fix the tiles: make sure every TILE name used by the BIOME rows exists. `city_tiles.pdl` lacks `cblack`, `cdarkgrey` and `cyellow`, so include `death_star_tiles.pdl` when those are needed.
6. Paint the page with `rmmc_biome_op <biomes.pdl> <desk_dir>`.
7. Read the result back for the harness with `rmmc_biome_op check <biomes.pdl> <desk_dir> [<src_desk|-> [key]]`.
8. Preview with `rmmc_biome_op png <desk_dir> <out.png> [px_per_cell]`.
9. Check the limits before a long run: board at most 256 cells and heights inside the glyph table.


## 4 Limits and traps (from observed.txt)

- `geom_op` refuses a CYL with z0 below 0 and refuses DESIGN and INSTANCE rows; the Death Star library has z0 down to -15.
- `pdl_model_split_op` shifts each `# FILE:` section so its lowest z is 0 (finished 52 rows, unfinished 44 rows, pair 1 row); after that `geom_op` gives the same GEO counts.
- `rmmc_biome_op` refuses a board larger than 256 cells and any height above 35 levels (glyph table -2..35).
- Heights did not scale in proportion: scale 1.0 gave 37, 0.9 gave 52, 2.0 gave 49.
- BIOME rows name TILE colours; `city_tiles.pdl` lacks cblack, cdarkgrey, cyellow (a `death_star_tiles.pdl` file adds them).
- The existing page chain for the city is `planet_city.pdl` INSTANCE rows plus `planet_model_library.pdl`, through `geom_xform_op`, `geom_op`, `rmmc_biome_op`.


## 5 What is still missing

- A usage header for `pdl_model_split_op`: only a source fragment (`hdr_split.c.txt`) is here, so its command line, row grammar and exit codes are unknown.
- `page_from_model_op`: planned, with no header, source or notes here.
- An explanation of the non-proportional height scaling in `rmmc_biome_op` (1.0 gave 37, 0.9 gave 52, 2.0 gave 49).
- A reconciling note on the height limit: the header says 255, the observed runs say 35 levels.
- The tile set that fills the gaps in `city_tiles.pdl` (cblack, cdarkgrey, cyellow) is only described as coming from a `death_star_tiles.pdl` file.


## 6 Where a harness case should go

These files do not show the harness tree, so the exact directory for a new harness case is unknown. What is known is the read-back interface the harness uses: `rmmc_biome_op check <biomes.pdl> <desk_dir> [<src_desk|-> [key]]` prints `key value` lines (or one value when a key is given) from the desk. A harness case should therefore drive the tools above and assert on those key/value lines, but the location of the case itself is not in these files.


## 7 Corrections after the worker (Claude, 2026-12-19; observed)
- **pdl_model_split_op** now exists: `@.apps/0_the_title_screen/ops/pdl_model_split_op.c`. Usage `pdl_model_split_op <in.pdl> <outdir>` (exit 0 ok, 2 usage, 3 file). For each `# FILE: <name>.pdl` section with geometry it writes `<outdir>/<name>.pdl` with every z shifted so the lowest is 0 and prints `FILE <name>.pdl rows=<n> shift=<minz>`; all other rows go to `<outdir>/<input>.meta.txt`. Observed on the Death Star plans: finished 52, unfinished 44, pair 1 (a ground plane).
- **page_from_model_op** now exists: `@.apps/0_the_title_screen/ops/page_from_model_op.c`. Usage `page_from_model_op <opsdir> <model.pdl> <tiles.pdl> <biomes_base.pdl> <page_dir> <cx> <cy> <scale|auto> <out_png>`; `<opsdir>` holds executables named `geom_xform_op`, `geom_op`, `rmmc_biome_op` (copy them without the `.+x`). `auto` tries 1.0 down to 0.3 and keeps the first that passes. Observed: the finished Death Star auto-picked scale 0.6 and copied 52 shapes onto a 200 x 200 page.
- **The 35-level limit** is real in practice (`rmmc_biome: maxH=35`); the header's 255 is the engine ceiling, the glyph table is the working limit. Heights are not proportional to the scale because z is rounded to whole levels.
- `death_star_tiles.pdl` was a scratch file; the three colours are in `jobs/pagemodel/tiles_all.pdl` (city_tiles + cblack 15161a, cdarkgrey 3a3f45, cyellow e8c53a; colours are mine, OPEN for the owner).
- **Harness case location:** `&.widgits/_shared-lib/harness/cases/` (see its README; example `geom_check_op.pdl`). Not yet written for the two new ops: the job judges (`jobs/ds_import.job.pdl`, `jobs/pagemodel.job.pdl`) hold the checks.
- A page built this way (`metalsun_alpha`, `metalsun_beta` in the earth-moth book) starts from a copy of `planet beta` and keeps its sea disc; a top-down picture (`rmmc_biome_op png`) shows only a small yellow disc, the 3D look must be seen in the editor.

## 8 More lessons (Claude, 2026-12-19, later the same day; observed)
- **Which Death Star file is the good one:** `orbital-stations.pdl` (XO `#.GROKIN/death-stars/`, same checksum as `public/orbital-stations.pdl` in Grok's workspace, the file its viewer exports as "Download PDL rings") builds the sphere from RING cylinders (`station_complete` 102 rows, `station_unfinished` 63, z 3..45, no negative z). `death_star_finished_vs_unfinished.pdl` is the older stack-of-drums version (finished 52, unfinished 44). Grok's screenshots (`.../xqPp5KsYxZDgyfmH-grok-workspace/screenshots/`) show the viewer, not our engine.
- **Colour names:** `@.apps/0_the_title_screen/station_tiles.pdl` (chull, cdark, camber) and `death_star_tiles.pdl` (cblack, cdarkgrey, cyellow) are DATA; `cat city_tiles.pdl death_star_tiles.pdl station_tiles.pdl` for the tiles argument. Colours are mine (OPEN).
- **The 35-level cap is only the 2D painter's.** `geom_op`'s `geom3d.txt` has no such cap: the 3D engine draws the full-size shapes (scale 2 gave z up to 80). So make the 3D file with `geom_xform_op` + `geom_op` at the size you want and keep the painter's auto scale only for the 2D footprint.
- **rmmc_biome_op paints nothing without land** (`land=0` on an all-empty base) and **rewrites the cells.txt header, dropping unknown rows** such as `space_sky=1`: re-add them after a run (page_from_model_op should do this: owed).
- **A page setting `space_sky=1` in cells.txt** gives any page the space background and the round whole-page minimap (engine change e63ebd9f4; needs a new board session).
- **Camera:** a station bigger than the page puts the default camera inside the hull; scale it to fit and frame with `board_ctl camset`.
