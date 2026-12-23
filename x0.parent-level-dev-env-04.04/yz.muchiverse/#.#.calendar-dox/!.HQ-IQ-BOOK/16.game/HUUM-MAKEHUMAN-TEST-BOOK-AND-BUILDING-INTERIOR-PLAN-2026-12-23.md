# huum: the MakeHuman test book (2026-12-23) and the plan for a furnished building with nine humans

Owner 2026-12-23: "for make human we are copying book doom and its pages as huum and we will leave this voxel one as is"; "change the parallax of this level to one from planets so we know it is a different one"; "use the make human interface to add clothes and make a reusable entity"; "huum should get the left sidebar doom had"; "i want inside to look like inside of a building, lots of furniture, beds, bath, office, living, play sports, gym, swim ... populate it with many other make humans (9) to see different AI: chase, flee, wander, walk up and talk to, missions".

## 1. What exists now (RAN, photographed; the owner saw the human on his own screen)

| Thing | Where | Evidence |
|---|---|---|
| The book | `@.apps/huum/huum-pchq/pieces/system/maps/huum/` (`game.pdl`: pages `title`, `e1m1_hangar`) | `edit_open.sh <house> huum e1m1_hangar` prints `book=huum ...`; a bad page is refused (exit 2) |
| DATA-ONLY copy of Doom | cells, map, camera, extrusion, bar from `doom` `title` and `e1m1_hangar`; NO event pages (the Doom title events call `doom_event.sh start_game` and were removed), NO ledger, NO rig, NO rule ops | `grep -rl doom` over the book = 0 files; Doom page files unchanged (mtimes) |
| A different sky | `e1m1_hangar/parallax.pdl` + `parallax.rgba` = the `rpg-space` AREA daylight sky (816x816). The planet books have NO parallax image (the engine draws their sky), so this is the nearest planet-style sky | photo: overcast daylight behind the hangar, not Doom's purple nebula with the orange eclipse |
| A MakeHuman body on the page | `e1m1_hangar/mesh.txt` + `mesh.bin` (v2 grid, several materials), feet at `pos_z=16`, `pos_x=12`, `pos_y=66` (three cells east of the marine start 9,66), scale 0.105 (the body is about 17.3 mesh units tall: 1.8 m) | photo `XO/32.Dec/dec-23/2.drafts-not-final/7.portals/huum-makehuman-dressed-three-distances-daylight-sky-39.png`; the engine reports `mesh_on=1`, `mesh_pos=12.00,66.00,16.00` |
| Clothes through the MakeHuman interface | the body bar (`makehuman_body_op <house> open|step|cycle`, data in `$MH_PDL_DIR`, `$MH_CLOTHES_DIR`, default `/home/no/Downloads/makehuman-data-scratch`): ledger `e1m1_hangar/body.pdl` = `SET gender 0.1 .. 1.0` (ten steps), `SET top Tank_Top_01`, `SET bottom ShortJeans`, `SET feet shoes01` | each step about 1 s; the mesh is DERIVED from the ledger (delete `mesh.bin`, redo any step, same bytes) |
| The Doom left sidebar | `doom_stamp_op <house> book huum <verb>` (new `book <name>` prefix, default `doom`, unchanged); page hook `HOOK page_change doom_stamp_op ${HOUSE} book huum feed ${BOOK}` in `@.apps/rpg-edit-hq/board/page_hooks.pdl` | harness `huum_stamps` 15/0 (a huum place writes the huum ledger and NEVER the Doom ledger; a path-like book name is refused); `doom_stamp` 66/0 and `doom_stamp_place` 13/0 still pass; the previous binary fails the new call (rc 2) |

## 2. Traps found today
- **`makehuman_body_op close` writes override rows into `@.apps/rpg-edit-hq/board/state/body_ui.txt`** (`side_pal=1`, `side_left=1`), which the window reads LAST. With the stamp bar open that made THREE left bars (pets, stamps, palettes) and the palettes bar's `_` could not hide itself. Fix used: rewrite the file as `body_on=` / `body_off=1` (it is a projection; the op regenerates it). The op should write no `side_*` rows on close (wishlist `body_close_no_side_override`).
- The stamp bar feed records the path of whichever binary WROTE it. Run `doom_stamp_op` from `@.apps/doom/ops/+x/`, never a scratch build, or the live bar points at the scratch file.
- A mesh page is re-read only on a page load (`CONFIRM_SET_DESK` to another page and back), not when `mesh.txt` changes.
- The default body of a desk whose name does not start with `male` is FEMALE (gender 0.0): move the slider through the op to keep the male body.
- Photographing: the `shot` camera form with the hangar's own first camera (`9 66 180 -30 0 0 8 3`, then move `pan_z` closer, 4 then 1) shows the body; the exact-eye form (`eye`) put the camera in the sky on this page, and low levels (below 3) put it inside the walls. Open each frame before using it.
- Changing the book of a window rewrites `#.desktop/last_pchq_book_page.txt` (what the next launch opens): record and restore it, and do not switch a window the owner is watching.

## 3. HARD LIMIT for the nine humans (honest)
The engine draws ONE static triangle mesh per page (`pieces/mesh_01`, GPU only, no animation, no instances). Nine independent, moving MakeHumans can NOT be drawn that way today. The AI tests the owner wants (chase, flee, wander, walk up and talk to, missions) need BODIES THAT MOVE. Options, with the cost of each:
- **A. Multi-instance static mesh (engine change):** the same uploaded grid drawn up to 9 times with a per-instance position, yaw and colour rows (uniform array in `bv_raymarch.frag`, rows in the page). Bodies slide on the floor in one pose. Enough to test the AI behaviours (movement is the test), not walking animation. Needs a NEW board session to deploy; shader + uploader work; case + photo.
- **B. Voxel rig bodies (exists, animated):** the marine's box rig with the mini-voxel skin and the clips (idle, walk, lowered). AI tests run today; they look like the marine, not like MakeHuman.
- **C. Pose-swap:** A plus 2 to 3 pre-built pose meshes (stand, walk-a, walk-b) switched by row. Later.
Recommendation (design-choice test: one authority per fact, the AI is rows read by an op, the picture is a projection): **B now for the AI logic (nothing blocks it), A in parallel for the MakeHuman look**, C when A works. The behaviours themselves (chase, flee, wander, approach and talk, missions) are RULES: ops called by event pages with numbers in RULE rows, a ledger row per decision, a harness case each (skill `game-mechanics-are-events`); they are NOT hard-coded in an engine file.

## 4. The furnished building (design, NOT built)
Today's page is the Doom hangar with Doom's walls; "inside of a building" means a new floor plan with rooms and FURNITURE.
- **Rooms** (the owner's list): bedrooms (beds), bathrooms (bath, toilet, sink), office (desks, chairs), living room (sofas, tables, a TV), a sports hall (court lines, hoops), a gym (benches, racks, treadmills) and a swimming pool (water, steps, a ledge). Footprint: the page is 125 x 108 cells (1 cell = 1 m), enough for all of them.
- **Furniture** = box shapes. The house already generates shapes from rows (`geom_op` from `*_geometry.pdl` `BOX | name | y0 | y1 | 0 | colA | colB | x | z | dx | dz`, judged by `geom_check_op`; precedents `arch_homescape_geometry.pdl`, `arch_hotel_geometry.pdl` in `@.apps/0_the_title_screen/`). Search those first for beds, tables and tubs before drawing new ones (only 6 rows of the frontier model match furniture words today).
- **Shape of the build (reuse, no new paradigm):** DATA `interior.pdl` rows (`ROOM | name | x | y | w | h | floor_colour`, `DOOR | ...`, `ITEM | kind | room | x | y | rot`) read by ONE op that writes the page projections (map, cells, extrusion, geom rows) deterministically; a harness case (rooms do not overlap, every room has a door, every item is inside its room); the stamp bar can still add and remove items by hand.
- **Open questions for the owner:** (1) one big building or a house plus a gym building; (2) water: a real swimming pool needs a transparent or animated surface the engine does not have (a flat blue slab is the first version); (3) are the nine humans to be MakeHumans in a static pose (option A) or the voxel rig (option B) for the first AI tests.

## 5. The reusable entity (design, NOT built)
Owner: "use the make human interface to add clothes and make a reusable entity". The ledger `body.pdl` + the derived `mesh.bin` + `mesh.txt` of the page IS the body; a reusable entity = that folder saved under a name (`@.apps/huum/entities/<id>/` with `body.pdl`, a label) and a verb to place it on any page (copy the ledger, rebuild the mesh with the same chain, write `mesh.txt`). Until option A exists a page shows ONE body, so a placed entity replaces the page's body. Not built: no code, no case yet.

## 6. Not done / untested
- The body in first person and from the other sides (only three distances from one side were photographed); whether the feet touch the floor exactly (they look planted; not measured).
- Stamps placed from the huum bar in a real window (the op is proven in a scratch house; a click was not tried).
- Nothing about the nine humans or the building is built.
