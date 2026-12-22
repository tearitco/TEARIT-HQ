# df-planet (DF planet)
Purpose: a 3D globe game book "the way civ-planet is" (data + one append-only ledger, one game tile = one globe tile), whose look and mechanics will come from Dwarf Fortress (df-hq tiles, RULES-df-hq.md). Created 2026-12-21.
Registration: a book is found by the folder layout alone (pchq_book_path.c step 2: `@.apps/df-planet/df-planet-pchq/pieces/system/maps/df-planet/game.pdl`); no other list exists.
Copied from earth-moth (`earth-moth-pchq/pieces/system/maps/earth-moth/planet_charlie/`): cells.txt, cells.rgba, cells.marker, map.txt, extrusion.pdl (the 200 x 200 globe terrain). Written new: game.pdl (1 desk, globe), camera.pdl (GLOBE row only), view.pdl, empty events.txt, rules.pdl (empty), state.pdl (ledger declaration).
NOT copied: geom3d (Mothra bases), pieces.pdl, ship/stake/walker/orbit, the 4 backup pages, frontier copies, earth-moth ops (no C of its own; reuse only).
NOT done: no mechanics, no ops, no ledger file, no tile art (inputs: cdda-hq / df-hq, left unmodified), no driver, no sidebars/layout. Window shows terrain only.

## Proof of concept (2026-12-21)
The same 24 x 24 patch with the Dwarf Fortress look (Mayday pack) and ONE mechanic: DIG. A dig order removes one rock cell (the block stands 6 high; the pit is below the ground) and yields 1 stone. State = `state/ledger.txt` only (rows n|DIG|x|y|z|chk); the dug set and the stone count are derived by replay. Order: `dig_next` takes the first undug rock cell of the designation rectangle (rules.pdl desig_*).
Files: `ops/+x/planet_poc_op.+x` (the same binary as cdda-planet, source `@.apps/cdda-planet/ops/planet_poc_op.c`), `rules.pdl`, `tiles.pdl`, `verbs.pdl`, `events/dig_next/`. Dig: `sh events/dig_next/event_pkg/pages/page_1/cmd_1.sh` (not bound to a key or button yet). Harness: `df_planet_poc` (21 checks). See the cdda-planet README for how the globe layer draws tiles.

## Fix round (2026-12-21)
Same as cdda-planet (see its README "Fix round"): `keys.pdl` has the Dig button (`dig_next`), `game.pdl` the driver, `globe/view.pdl` `start` + `start_z`, `render` writes `geom3d.txt` (trees, standing rock boxes; a dug cell has no box and a low pit tile).
