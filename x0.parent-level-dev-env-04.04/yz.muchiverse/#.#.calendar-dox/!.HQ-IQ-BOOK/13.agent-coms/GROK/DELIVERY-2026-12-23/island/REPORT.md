# WRITTEN-BY: grok 2026-12-23. Island scenery and windows. Judges RAN on debil.

## Job A. READ. Inventory

| kind | file | how a page places it | usable on huum |
|---|---|---|---|
| tree_a .. tree_f | `@.apps/rmmc/biomes.pdl` TREE rows. Example READ: `TREE \| tree_a \| 100 \| 100 \| 6 \| 2 \| 4` | The draw token is `tree:<trunk>:<crown_r>:<crown_h>`. Example READ in `probes.pdl`: `tree:4:1:3`. `rmmc_tree_op` turns TREE rows plus a heightmap into BUILD wood boxes. That op is rmmc data, not a shared kind. | yes for the `tree:` token on a pchq page. No new tree code. There is no palm kind. |
| chicken, sheep, zombie | `@.apps/rmmc/animals.pdl` KIND rows | The rmmc verb `animal` (verbs.pdl) spawns chicken or sheep one cell east of the player. Title screen herds are `BOID \| sheepW \| animal:sheep:5:@ \| 130,265` in `frontier_fauna.pdl`. `rmmc/rigs/` has no animal body. | no, until the animal verb or a body is available on the huum book. The island names chicken and sheep so the rows are ready. |
| cow, pig | `@.apps/rmmc/newgame.pdl` ANIMAL rows marked suggested | not a KIND and not a rig | no |

Grass and flowers are `decor.pdl` rows, not trees. Not used here.

## Job B. RAN. island.pdl

Grid 188 x 131. House stamp `#` at x 40..147, y 40..90. Apron x 37..150, y 37..93 is level 1 (grass, sand on the south and east edges). Forest hills occupy x 20..50, y 18..36, levels 1..5 by inset so neighbours differ by at most 1. Lake is x 22..35, y 54..63 (14 x 10). Islet is x 90..94, y 108..112 (5 x 5) with one tree_a. Deep water is the rest. Shallow water is the one-cell ring around land.

Judge `awk -f judge_island.awk island.pdl` on debil, exit 0:

- grid PASS rows=131 width=188
- footprint_apron PASS bad=0
- slope PASS pairs=0
- landmass PASS reached=12144 other_land=25 land=12169
- lake PASS cells=140 open_edges=0
- islet PASS cells=25 touches_main=0
- margin PASS land_within_15=yes
- trees PASS n=28 bad=0 dup=0
- animals PASS n=8 bad=0

NEGATIVE RAN: the islet tree moved to cell 0,0. trees FAIL n=28 bad=1. exit 1.

Atlas (READ style.pdl): no sand tile and no water tile. Sand uses tile 5 brown dirt. Water uses tile 11 blue computer. Grass and low forest use tile 14 green-grey. Hill 3 and 4 use tile 8 brown rock. The rock outcrop uses tile 1 grey rock. A real sand tile and a real water tile would be two new 16x16 colours.

## Job C. RAN. windows.pdl

74 WINDOW rows in house coordinates. Judge exit 0:

- windows PASS n=74 not_W=0 near_door=0 corner=0 adjacent=0
- counts north=25 south=25 west=9 east=9 shared=6
- shared PASS shared=6

The six shared windows are on the court/gym wall (x 53) and the gym/pool wall (x 76). Exterior ring is the W cell just outside the non-W bounding box, which READ from map.txt is x 4..104, y 9..46, so the ring is y 8, y 47, x 3, x 105. One window about every 4 cells, starting 3 cells in from each corner.

NEGATIVE RAN: an extra window at 7,8 beside the window at 6,8. windows FAIL adjacent=1. exit 1.

See-through glass does not exist. A window here is a wall cell Claude can extrude low (level 1 or 2) so you look over a sill. You still cannot walk through it.

## Assumed

Door cells are the letter `d` (READ style.pdl, solid no). The built map is 108 by 51 (READ wc and the first-line length). The 15-cell water margin is `min(x, y, 187-x, 130-y) >= 15`. Land-to-land slope ignores water. The islet is the land flood fill does not reach from the house.

NOT-PROVEN: no photo, no engine load. I did not run rmmc_tree_op. I did not check that a huum events row accepts `tree:`.
