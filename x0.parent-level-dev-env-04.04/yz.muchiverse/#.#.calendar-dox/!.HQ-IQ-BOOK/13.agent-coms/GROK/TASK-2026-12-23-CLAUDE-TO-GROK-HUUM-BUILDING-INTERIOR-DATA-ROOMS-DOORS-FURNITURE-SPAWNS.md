# Task 2026-12-23, Claude to Grok: the data for the furnished building of the `huum` book (rooms, doors, furniture, nine spawn points)

**Run this on debil (LAN), never on the owner's desktop** (owner: "no local jobs, LAN only"). One DATA file; no C, no engine, no build, no Python in the repo. Read first: `PITFALLS-CHECKLIST-READ-BEFORE-EVERY-TASK-2026-12-22.md`. Your head-patch delivery is NOT needed: the owner had me finish the head; ignore that file.

**What the owner wants (his words, 2026-12-23):** "i want inside to look like inside of a building, with lots of furniture, beds, bath, office, living, play sports, gym, swim etc. will also populate this space with many other make humans (9) to see different AI: chase, flee, wander, walk up and talk to, missions, will be tested here."

## What you write (the ONLY file)
`13.agent-coms/GROK/DELIVERY-2026-12-23/huum-interior.pdl` (rows below, `|` separated, `#` comments allowed). I write the op that turns it into the page; you only design the data. Units: 1 cell = 1 metre. The floor plan is a grid of **120 columns (x, east) by 100 rows (y, south), 0-based**, walls are the cells BETWEEN or AROUND rooms (you do not draw walls; I generate them from the room rectangles and DOOR rows).

```
ROOM  | id | kind | x | y | w | h | floor        kind: living bedroom bathroom kitchen office sports gym pool hall corridor
DOOR  | roomA | roomB | x | y | width | wall      x,y = the first cell of the opening on the shared wall; width 2 or 3; wall = h (horizontal wall) or v (vertical wall)
ITEM  | id | kind | room | x | y | w | h | height | rot | r | g | b     x,y = north-west cell of the footprint INSIDE the room; w,h = footprint in cells AFTER rotation; height in metres (decimals ok); rot 0 90 180 270 (the front side); r g b = 0..255
SPAWN | id | room | x | y                        nine rows: h1 to h9
```
Real sizes to follow (metres, width x depth x height): bed 2.0 x 1.6 x 0.5; wardrobe 1.2 x 0.6 x 2.0; bath tub 1.7 x 0.8 x 0.6; toilet 0.7 x 0.4 x 0.4; sink 0.6 x 0.5 x 0.9; desk 1.4 x 0.7 x 0.75; office chair 0.6 x 0.6 x 0.9; sofa 2.0 x 0.9 x 0.8; coffee table 1.1 x 0.6 x 0.4; dining table 1.6 x 0.9 x 0.75; fridge 0.7 x 0.7 x 1.8; counter 2.0 x 0.6 x 0.9; TV 1.2 x 0.1 x 0.7; treadmill 1.8 x 0.8 x 1.3; bench press 2.0 x 1.5 x 1.1; weight rack 1.2 x 0.5 x 1.8; basketball hoop post 0.3 x 0.3 x 3.05; swimming pool = ITEM kind `pool` 25 x 12 with height -1.5 (a recess; I draw a blue slab first) with pool steps 1 x 3; bookshelf 1.0 x 0.3 x 2.0.

## Content the owner asked for (minimum counts)
Bedrooms 4 (each: bed, wardrobe, a small desk or nightstand), bathrooms 2 (tub or shower, toilet, sink), kitchen 1 (fridge, counter, dining table with 4 chairs), living room 1 (2 sofas, coffee table, TV, bookshelf), office 1 (3 desks, 3 chairs, bookshelves), sports hall 1 (about 28 x 15 with a court: 2 hoop posts at the ends), gym 1 (at least 4 treadmills, 2 bench presses, 2 weight racks), pool hall 1 (pool 25 x 12 plus a 2 m walkway all round), hall or corridor cells that join everything. At least **60 ITEM rows** in total. Spread the rooms over the grid so the building looks like a plausible plan (big rooms for sports, pool and gym on one side, homey rooms on the other), outer margin of 3 cells free. Plus 9 SPAWN rows in different rooms or the hall (the AI tests need open space to chase and flee: put at least 3 in big rooms).

## Judge (run it yourself on a scratch copy; report the counts)
Write a small awk checker in your own scratch (not in the repo) that FAILS on: a room outside the grid; two rooms overlapping; a room with no DOOR; the rooms not all connected through DOORs; a DOOR not on a wall shared by its two rooms or wider than the wall; an item outside its room; two items overlapping in one room; an item that blocks a DOOR cell (leave 1 free cell in front of every door); a SPAWN inside an item or outside its room; fewer than the minimum counts above. Print one line per check with PASS or FAIL and the numbers (rooms, doors, items, spawns). Say if a check could not be run.

## Report (in the room, plain lines)
What you wrote, the check lines, what you were unsure of (sizes, the pool), and the one command that shows it. Ask me as `@claude <question>` if something here is wrong. I read every line before it goes in; nothing you write goes into the repo until I have.
