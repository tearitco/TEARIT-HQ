# Vehicles, scale, materials and entry: expectations, findings and test plan (handoff, 2026-12-01)

One document for the whole thread: what the owner expects, what the code does today (READ, checked), what is open (DECIDE), and how each thing will be tested (PLAN). Labels: **READ** = read in code today; **RAN** = run today with output seen; **PLAN** = not built; **DECIDE** = the owner decides. Related docs: `DOGFIGHT-PLANE-AND-PRESENTATION-PLAN-2026-11-30.md` (planes, duel, events), `GLASS-WINDSHIELD-GLASS-BUILDING-AND-NAND-LOGIC-PLAN-2026-12-01.md` (windows, glass building, NAND logic), `RMMC-TUTORIAL-FIRST-PERSON-DRIVE-HANDOFF-AND-ROADMAP-2026-11-26.md` (the tutorial and keys).

## 1. What the owner expects (in his words, 2026-11-30 to 2026-12-01)
- **Entry like MC / CDDA / GTA.** Walk to the door, press the enter key, the character walks through the door and sits. The car reacts (the door opens, the character is inside, the view changes). Stated as: "expect mc/cdda style effect when u test".
- **Seeing inside.** You can see the entity inside the car through the windscreen (translucent). The windows behave like glass or water for now.
- **Realistic scale.** "everything is gonna be realistic scale": a person fits in a car, a plane fits its pilot, the building is a building.
- **Glass elevator first**, as a new museum page, built with NAND logic ("the redstone way"), and the logic documented for later engine sims.
- **Materials the player can get.** "are they accessible to player thru mineclonia or some kind of data block type to build with?" and "make that available as much as possible at least in code/docs".
- **Human UX.** "keep those ux human concerns in view ... fix them if u can if u see them": menu items, hotbar and key-code confusion are the owner's known stumbling points.

## 2. What the code does today (READ, and RAN where marked)
| Topic | Today | Evidence |
|---|---|---|
| Cell size | 1 cell = 1 m | `veh_cell_um` = 1000000 (`@.apps/rmmc/vox/rules.pdl`, vehicle rules) |
| Car size | 4 × 2 × 2 m (length × width × height) | `MODEL | car | 4 | 2 | 2` |
| Car cab height | body top at 17/16 m ≈ 1.06 m | `VBODY | car | ...` rows (sixteenths of a cell) |
| Person size | ≈ 2 cells tall (rig; to be confirmed) | `rig_asa.pdl` (NOT measured yet: PLAN check) |
| Seated head vs cab | a seated person's head is ~1.2–1.4 m above the ground; the body top is 1.06 m | **the cab is too low for a person** (computed from the numbers above) |
| Windows | the car is drawn as solid body tiles (`car_body`, `car_top`); no glass cells | `@.apps/rmmc/vox/vehicle_tiles.pdl` |
| Glass block | exists, translucent (`opaque 0`), used by the building | `@.apps/rmmc/vox/blocks.pdl` |
| Entry | door with a `car_key` (locked by default); enter from the door cell (reach 2) | `DOOR`/`SEAT` rows; RAN: `rmmc_vehicles` 15/15 |
| Entry animation | none | — |
| Recipes | planks, craft table, pickaxe, axe, shovel, pistol, autogun, and the burn rule (planks → charcoal) | `RECIPE` rows in `rules.pdl` |
| Glass, brick, roof, stair, steel, door | **no recipe**: only the generator makes them | `RECIPE` rows (none for these) |
| Mineclonia | only texture file names are used; its game recipes and items are not used | grep: appears only in biome and texture paths |
| Hotbar | digits 1–9 = hotbar; camera keys are letters (Y U I O P since D152); first person = `y` | `rpg-edit-hq` keys, `rmmc_driver` (RAN in the tutorial cases) |

## 3. What the owner will see when it works (the test expectations, PLAN)
1. **Approach and enter.** Stand at the car door (the door is a visible part, not hidden). Press the enter key. The door opens (if the car key is in the bag), the character walks through the door cell, the seat is taken, and the bar says "in the car".
2. **Inside.** The character is visible through the windscreen from the front and the side. The view can switch to first person inside the cab.
3. **Drive.** Throttle, steer and brake change the car; the character inside moves with it.
4. **Exit.** Press the exit key, the character steps out through the door cell; the bar says "on foot". Refused while the car is too fast (existing rule `veh_exit_max_um`).
5. **Scale check.** The character's head is below the roof with a margin (target: the roof at about 1.5 m, so the cab fits a seated person with room).
6. **Glass.** Windscreen and side windows are glass cells; they show the inside; the roof is glass or solid (DECIDE).
7. **Materials.** Each material the building uses has a recipe, or is marked "generator only" in the docs.

## 4. Decisions for the owner (DECIDE)
1. **Roof height:** raise the cab to about 1.5 m (my recommendation).
2. **Windows:** fully see-through, or tinted so a person shows as a shape (my recommendation: tinted, 40 percent)?
3. **Materials:** add recipe rows for glass (sand and fire, the classic way), steel (iron), brick (clay and fire), and any others you want (my recommendation: yes, as data rows, tested by the craft cases).
4. **Elevator:** 3 floors, the car answers the nearest call (my recommendation).
5. **NAND scope:** NAND for the elevator first; engine sims only where a sim needs it (my recommendation).
6. **Order:** the NAND evaluator op (with truth-table tests) → the glass elevator as a new museum page → the windows and roof → the entry effects → the recipes.

## 5. UX concerns to check (PLAN)
- **Digits are the hotbar, so `1` is not first person** (known trap; the camera keys are letters). Check every help line and the bar label say the same keys.
- **Enter and exit keys**: confirm which key does each, and that the bar shows it at the moment it is needed (not only in the help).
- **Hotbar slot versus item**: the bar should show the item name in the selected slot; confirm after each craft.
- **Menu items**: the Tools tab lists tests and tutorials; check the new items appear where a player expects them.
If a fix is small and clearly right, it is done with its test; otherwise it is written here as an open item.

## 6. Test plan (what gets run, and what each run must show)
| Test | Kind | Must show |
|---|---|---|
| `rmmc_vehicles` (15) | existing | spawn, key refusal, enter, drive, exit still pass |
| `plane_phys` (10) | existing | the plane step is unchanged |
| `rmmc_tutorial` (20), `rmmc_verbs` (111), `rmmc_seat` (53) | existing | no regression (baseline 2026-11-30) |
| `nand_sim` truth tables | new (PLAN) | NAND, NOT, AND, OR, XOR; SR latch holds; sabotage fails |
| `car_cab_fit` | new (PLAN) | the cab height clears a seated person's head |
| `car_glass` | new (PLAN) | the windscreen cells are glass; the seat cells are open |
| `recipe_glass` and the other material recipes | new (PLAN) | craft gives the item from its ingredients; refusal without them |
| Photographs | visual (PLAN) | a seated character seen through the windscreen; the glass elevator; each photo opened and checked |
| Film (MP4) | visual (PLAN) | the car lesson in four points of view, EN voice with JA subtitles, built with the house pipeline (`build.sh`, see the debil WU film) |

## 7. Status (2026-12-01)
- **Done:** the vehicle map and car test (RAN), the plane step op (RAN 10/10), the vox event manifest (RAN, verbgen PASS), the glass and NAND plans (committed), this handoff.
- **Not done:** the NAND op, the glass elevator, the windows, the cab height, the recipes, the entry effects, the UX fixes, the films.
- **Blockers:** (1) the editor and the film need a display: this laptop has one; debil needs `xvfb`, which needs the owner to install it with `su`; (2) the verbgen tool allows one command per app, so the enter and exit pages need a wrapper or a tool change (decision pending).

## 8. Next step
Owner answers §4, then: NAND op and its truth-table tests first, then the glass elevator as a new museum page, then the cab height and windows, then the recipes, then the entry effects, with a photo and a test at each step.

## 9. Owner requests added 2026-12-01 (NOT BUILT; findings from the code are READ)
- **Windshields:** the owner asks for a front windshield, side windows and a back windshield, all glass. READ: the car has one box called `screen` (`VBODY | car | screen`, rows 36 to 38 along the length), and no side or back glass. PLAN: glass cells for each of the three (see the glass plan, section 1).
- **Wheels:** the owner says the car still has no wheels, and asks whether a plain cube shape is enough. READ: `@.apps/rmmc/vox/rules.pdl` has four wheel rows (`wheel_fl`, `wheel_fr`, `wheel_rl`, `wheel_rr`), each a dark cube (20 20 20). So the model has wheels; they are not visible in the owner's render. OPEN: find out why (the engine may not draw them, or the body may hide them). A cube wheel is already the model; a round wheel would be a later change. Check: a photo of the car from the side, with the wheels named in the picture.
- **Controls, like GTA, with a rear view:** the owner asks for steering and throttle that feel like GTA, and a key that looks back (rear view). READ: no rear-view or look-back key exists (no matching code in `@.apps/rmmc/ops`). PLAN: a look-back key that turns the camera 180 degrees while held, and a control spec with the GTA feel named as a target (test: the same drive case, with the rear view photographed).
- **Wheel rule (owner, 2026-12-01, NOT BUILT):** the wheels turn 90 degrees every move (a visible quarter-turn each step of the car, not a spin). A test: move the car one cell, photograph the wheel, it is turned 90 degrees from the last photo.
- **Why the wheels do not show (READ, 2026-12-01):** the `VBODY` rows (the car body, the screen, the four wheels) are written in `rules.pdl` in both `rmmc` and `rmmc-vehicles`, and NO code reads them: a search of every op and every C file finds no reader. So the wheel boxes are data that is never drawn. The car on screen is the tile set (`car_body`, `car_top`). Fix options (DECIDE): (a) add the four wheels as tiles or boxes the renderer draws; (b) read `VBODY` in one op and draw each box as a voxel. Recommend (b): one reader, so the rows are the authority and the wheel turn-by-90 rule has a place to live.
- Owner note, verbatim: "car can have side and front windsheild", "still has no wheels (even cube shape?)", "back windsheild 2 . car controls eps for joy will be like gta and allow rear view".

