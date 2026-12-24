# V1. Why page kang in 2D is a blue field and one tile. READ, not a photo from this turn.

Claude's photo (his RAN, not mine): key `p`, render_mode 0, view_2d_style tiles, blue field, one tan tile under the cursor, a green block at the top right, no road and no car. 3D draws the 500 by 300 map.

## (a) Who draws the 2D picture

`bv_render_2d.c` `main` (line 1585). For style `tiles` it does not take the scene early-out (line 1724, only `scene`). There is no `map.png` in `maps/races/kang/` (directory listing this turn), so the map.png blit (line 1754) does not run. The cells picture is `p2d_atlas_main` (line 1423), called at line 1882. It reads `cells.txt`, `cells.rgba`, `map.txt`, and `extrusion.pdl` (lines 1427, 1467, 1476, 1484). Events are `p2d_events_flat` (line 1399), called at line 1569. The top-right block is `p2d_cells_minimap` (line 1317), called at line 2019.

## (b) Why one tile

Live window, READ: `rpg-edit-hq/instances/1798146859-3796171` has `map_id=races`, `desk_id=kang`, and `board_manifest.txt` `floor_z=16`.

`p2d_atlas_main` draws one z slice. With `floor_z` 16 the fallback slice is 17 (line 1881, when `current_z` is absent). For every glyph that is not space, the height is `c` or `b` or else `a` (line 1554). `extrusion.pdl` sets `a` to 3, and the `.` rows of `map.txt` are not `a`, `b` or `c`, so they still get height 3. Top is `floor_z + 3` = 19. Slice 17 is below that top, and the cells third field is 0, so the rock test fails and the tile is forced to 0 (lines 1556-1559). A zero tile is painted blue 90, 150, 210 (line 1565). That is the field.

`cells.rgba` was sampled this turn. Tile 14 is opaque (150, 148, 142), 2304 pixels. The floor slots in `cells.txt` are `14,0`. They would be tan if the slice test did not zero them.

The one tan square is the second events row. `events.txt` is `x y r g b name ...` (3D parser, `bv_render_3d.c` lines 574 and 599). The two kang rows both start `226 1`. The second is `226 1 200 160 120 rig:eli ...`, so `p2d_events_flat` paints rgb 200, 160, 120 at cell (226, 1). That is one cell, near the top of the map. Both actors share that cell in the file that was read, so the car is not a second square.

The green block is the minimap. Slot 14 is `v > 0`, which `p2d_cells_minimap` paints 70, 160, 55 (line 1370). It is placed at the top right (line 1354, `ox = W - mw - 8`, `oy = 8`). It does not use the z slice, so it is green while the main view is blue.

Not the cause: board size 500 by 300 (the loader allows 8192, line 1446). No `board_full_z*.txt` is read by this function. A missing tiles row is not it. Tile 14 exists and is opaque.

## (c) rpg-pet

rpg-pet does not draw the 2D map itself. `HOW-TO-RPG-PET.md` lines 209 and 214: it writes `map.png` and `events.txt`, and the board viewer blits that png (key `0`) or the glyph view (backtick). A second style, `scene`, blits a raw frame the game paints (`view.pdl` `default_style scene`, same doc line 280). That path can show a desk. It needs a picture the game paints, or a `map.png`. The cells atlas path is the one kang is on, and it can show this desk once the slice matches the floor.

## (d) Smallest fix

Data in the desk cannot do it. The `.` row is already `EXTRUDE | . | 1`. The reader never looks up `.`. It only special-cases `a`, `b` and `c`, and every other glyph inherits `a`, which this page sets to 3 for the 3D height classes. Changing `a` would change the 3D hills.

The one-line change is in `2D-FIX.diff`. A glyph that is not `a`, `b` or `c` uses height 1, which is what the `.` row already asks for. Top becomes `floor_z + 1`, the slice matches, and tile 14 draws. Not applied.
