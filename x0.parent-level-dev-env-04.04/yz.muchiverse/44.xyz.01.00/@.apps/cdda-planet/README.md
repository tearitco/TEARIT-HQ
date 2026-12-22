# cdda-planet (CDDA planet)
Purpose: a 3D globe game book "the way civ-planet is" (data + one append-only ledger, one game tile = one globe tile), whose look and mechanics will come from Cataclysm DDA (cdda-hq tiles, RULES-cdda-hq.md). Created 2026-12-21.
Registration: a book is found by the folder layout alone (pchq_book_path.c step 2: `@.apps/cdda-planet/cdda-planet-pchq/pieces/system/maps/cdda-planet/game.pdl`); no other list exists.
Copied from earth-moth (`earth-moth-pchq/pieces/system/maps/earth-moth/planet_charlie/`): cells.txt, cells.rgba, cells.marker, map.txt, extrusion.pdl (the 200 x 200 globe terrain). Written new: game.pdl (1 desk, globe), camera.pdl (GLOBE row only), view.pdl, empty events.txt, rules.pdl (empty), state.pdl (ledger declaration).
NOT copied: geom3d (Mothra bases), pieces.pdl, ship/stake/walker/orbit, the 4 backup pages, frontier copies, earth-moth ops (no C of its own; reuse only).
NOT done: no mechanics, no ops, no ledger file, no tile art (inputs: cdda-hq / df-hq, left unmodified), no driver, no sidebars/layout. Window shows terrain only.
