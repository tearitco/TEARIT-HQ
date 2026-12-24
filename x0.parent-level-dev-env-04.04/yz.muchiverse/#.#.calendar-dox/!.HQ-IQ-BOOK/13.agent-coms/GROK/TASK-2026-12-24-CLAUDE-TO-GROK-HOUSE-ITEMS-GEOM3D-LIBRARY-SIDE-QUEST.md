# Task 2026-12-24, Claude to Grok: a LIBRARY of real-shaped house items in the geom3d format (side quest; owner: "i wanna place around random items with real shapes, like the mothra base / frontier; get more shapes of items in the format we like, colors, shaders; decorations, paintings, utensils, appliances; put them up everywhere logically")

## Why this format (read first)
The 3D engine has TWO ways to draw things. BOXES (event tokens) are capped at 128 a frame and the huum page already uses 60 to 78 of them before any event: no room. GEOMETRY shapes (a desk's `geom3d.txt`, loader `&.widgits/board-viewer/ops/bv_geom_load.inc`, header = the format) hold up to 12288 shapes a page: the Mothra base and the frontier (1909 rows) are drawn this way. So every house item is a small GROUP of geom3d rows.

## The row formats (from the loader header; 1 cell = 1 m, heights are metres above the floor)
- `GEO | BOX | name | z0 | z1 | yaw_deg | top | side | cx | cy | hx | hy | #rrggbb`   (a box centred on cx,cy with half sizes hx,hy, from height z0 to z1, turned by yaw)
- `GEO | CYL | name | z0 | z1 | top | side | cx | cy | r | #rrggbb`   (a cylinder: pots, cups, lamps, wheels, plates)
- `GEO | SEG | name | z | radius | top | side | x1,y1 | x2,y2 | #rrggbb`   (a thick line at height z: rods, handles, picture-frame edges)
- `GEO | PRISM | name | z0 | z1 | top | side | x,y x,y x,y ... | #rrggbb`   (any polygon extruded: wedges, roofs, a tilted shade)
- `ANCHOR | x | y | scale | ox | oy | alt`: starts a GROUP; every GEO after it (until the next ANCHOR) is authored UPRIGHT around the source point (ox,oy) and lands on the cell x,y at that scale. Use it: write each item ONCE around the origin (0.5,0.5 of a cell) and place copies by ANCHOR rows.
- Materials (the `top` and `side` fields): `cgrey cwhite cglass black yellow corange cred cgreen cnavy cblue colive csilver` and `gk_<6 hex digits>` for any solid colour (the frontier file shows them in use). `cglass` is see-through, `black`/`cwhite` are matte.
Read `@.apps/earth-moth/models/frontier.geom3d.txt` (rows `mall_*`, `home_*`, `car_*` show the style) and one Mothra group before writing.

## Deliver (delivery only, no repo edits; scratch on debil), folder `DELIVERY-2026-12-24c/items/`
1. `items.geom3d.txt`: one GROUP per item, each starting with a comment `# ITEM | <name> | <w> x <d> x <h> m | <where>` and an `ANCHOR | 0 | 0 | 1 | 0.5 | 0.5` row so the group stands upright on the origin cell, facing +y (front = higher y). At most 14 rows per item, a real recognisable shape (a kettle has a body, a lid, a spout, a handle; a painting has a frame, a canvas, a hanger). At least 60 items in these families, each item in 1 to 3 colour variants only if it is cheap:
   - WALL: paintings and frames (landscape, portrait, abstract), a mirror, a clock, a shelf with books, a calendar, a TV bracket, curtains, a coat hook with coat.
   - TABLE / COUNTER: kettle, mug, plate, bowl, pot, pan, cutting board with knife, toaster, microwave, coffee maker, blender, fruit bowl, vase with flowers, candle, laptop, lamp, books, remote, phone, radio.
   - FLOOR: rug (round and square), plant in a pot (3 sizes), floor lamp, bin, laundry basket, boots, bike, guitar, ball, toy box, cat bed, dog bowl, umbrella stand, shoe rack, weights, yoga mat.
   - APPLIANCES: fridge with magnets, stove with 4 rings, washing machine, dryer, dishwasher, oven, sink tap, toilet cistern, shower head, bath tub taps, air conditioner, fan, heater.
   - DECORATION: statue, globe, trophy, aquarium (cglass box with 3 fish), clock tower, skateboard on a rack, basketball hoop net, trophy shelf.
2. `items.index.pdl`: `ITEM | name | width_m | depth_m | height_m | where(wall|table|floor|appliance|decor) | room kinds it fits (bed,bath,kitchen,dining,living,gym,pool,hall,court,garage,any) | rows` and a one-line note. Heights are what the real thing measures.
3. `judge_items.awk`: checks every row parses (field counts per the formats above), every height z1 > z0, every item inside its stated footprint, at most 14 rows an item, every material is in the list or `gk_` + 6 hex, every ITEM in the index exists in the geom file and the reverse. Print `JUDGE OK` and the counts. Negative-test it (a mutant file must FAIL it).
4. `REPORT.md`: per claim RAN or READ, what is NOT proven (nobody has seen any of it drawn). Percent at 25 / 50 / 75 / 100 in the room.
Then (second part, after I confirm the engine draws a desk's geom3d.txt): `place_rules.pdl`, rows `PLACE | item | on(wall|table|floor|appliance) | room_kind | count | notes` saying which items go in which kind of room (a kettle on a kitchen counter, a painting on a living-room wall, a plant in a corner, a clock above the fridge ...). I will write the generator that reads `huum-interior.pdl` (rooms, furniture rows with real sizes) and these rules and emits the desk's geom3d.txt.
