# Enemy sprites (56)

`e<m><w>_<k>.csv`, 32x32, bug.csv format. m: 0 terumon, 1 clone/Mars clowns. w: world 0..6. k: 0 walker, 1 spiky/heavy, 2 flyer, 3 boss (drawn 2x).
All face LEFT like bug.csv (head on the left); mirror in the game if they must face right.
Made by `sprites/gen/gen_enemies.py` (Windows: python + PySide6, Segoe UI Emoji colour glyphs + small painter overlays
such as eyes, hats, stilts, tints, 1px dark outline). Run: `python gen_enemies.py <sprites_dir> [contact_sheet.png]`.
Contact sheet: `sprites/gen/enemies_contact_sheet.png` (columns: m0 k0-3, then m1 k0-3; rows: world 0..6).

| world | terumon walker / spiky / flyer / boss | clone walker / heavy / flyer / boss |
|---|---|---|
| 0 | snail / beetle / bee / boar | clown / elephant / balloon / clown+top hat |
| 1 | lizard / scorpion / vulture / mummy king | stilt clown / bear / kite / juggler |
| 2 | wolf / spider / owl / treant | robo-clown / microbe / helicopter / drama masks |
| 3 | penguin / ice wisp / swan / yeti | rat / hedgehog / mosquito / tunnel serpent |
| 4 | imp / fire spirit / ember bat / magma moai | clown car / bus / plane / fire truck |
| 5 | skull / rock golem / ghost / lich | cop / guardsman / UFO drone / villain+hat |
| 6 | shadow / eye / genie wraith / void dragon | monkey / lion / parrot / ringmaster |
