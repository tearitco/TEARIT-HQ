# cdda-planet (CDDA planet)
Purpose: a 3D globe game book "the way civ-planet is" (data + one append-only ledger, one game tile = one globe tile), whose look and mechanics will come from Cataclysm DDA (cdda-hq tiles, RULES-cdda-hq.md). Created 2026-12-21.
Registration: a book is found by the folder layout alone (pchq_book_path.c step 2: `@.apps/cdda-planet/cdda-planet-pchq/pieces/system/maps/cdda-planet/game.pdl`); no other list exists.
Copied from earth-moth (`earth-moth-pchq/pieces/system/maps/earth-moth/planet_charlie/`): cells.txt, cells.rgba, cells.marker, map.txt, extrusion.pdl (the 200 x 200 globe terrain). Written new: game.pdl (1 desk, globe), camera.pdl (GLOBE row only), view.pdl, empty events.txt, rules.pdl (empty), state.pdl (ledger declaration).
NOT copied: geom3d (Mothra bases), pieces.pdl, ship/stake/walker/orbit, the 4 backup pages, frontier copies, earth-moth ops (no C of its own; reuse only).
NOT done: no mechanics, no ops, no ledger file, no tile art (inputs: cdda-hq / df-hq, left unmodified), no driver, no sidebars/layout. Window shows terrain only.

## Proof of concept (2026-12-21)
A 24 x 24 patch (globe cells 94..117, 70..93, Africa, 573 of 576 cells land) with the CDDA look and ONE mechanic: a survivor WALKS in cold air; body temperature = metabolic heat of a step (60 mC) minus convective loss (140 open, 70 when a tree is on a side: a windbreak). State = `state/ledger.txt` only (hash-chained rows); temperature is derived by replay.
Files: `ops/planet_poc_op.c` (one op, shared with df-planet; binary `ops/+x/planet_poc_op.+x`; build line in its header comment: gcc -std=gnu11 -O2 planet_poc_op.c -lm), `rules.pdl`, `tiles.pdl`, `verbs.pdl`, `events/` (verbgen: spawn move_n move_e move_s move_w).
Play: `sh events/move_n/event_pkg/pages/page_1/cmd_1.sh` (also e, s, w, spawn): does the rule, then renders. NOT bound to keys or buttons yet (no driver for these books). Harness: `cdda_planet_poc` (21 checks).
How the globe layer really draws (read from bv_raymarch.frag): per cell a TILE 0..7 -> colour and height from the header rows `gpal_<n>=r,g,b,h`; the 2D look is the atlas slot. Entities stand as a tall tile (a pillar), not as a sprite. 2D mode of a globe page showed only sea at the page corner (no key found to pan it).
