# Dogfight, the plane, and the MP4 presentations: design and status (2026-11-30)

Owner asks (2026-11-30): (1) a PvP dogfight, Asa and Ava, chosen from a menu, planes with guns and health, three rounds, built on events; (2) presentations as MP4: tutorials, different points of view, the usual standard. Labels: **RAN** = run and seen today; **READ** = read in code; **PLAN** = nothing built yet; **DECIDE** = needs the owner.

## 1. What exists (RAN / READ)
- **Vehicles are rows** (`@.apps/rmmc/vox/rules.pdl`): `MODEL`, `PART`, `AXLE`, `ENGINE`, `SEAT`, `DOOR`, with mass, force, traction and top speed DERIVED on every read. Car spawn, door (needs a `car_key`), enter, drive and exit all work headless on the new map `@.apps/rmmc-vehicles` (RAN, harness `rmmc_vehicles` 15/15).
- **Rocket** (`MODEL | rocket`, `THRUSTER`, `TANK`, D207): a thruster flies it. The flight is a **vertical** step (`ops/rocket_phys`), gravity and fuel are real, orbit is flown by keys (READ, D207 + D208 step 6).
- **Guns** exist as `GUN` rows (pistol22, autogun, bazooka, flamer, watergun) and a `SHOOT` verb (READ, `vox_op.c` `v_shoot`). They damage **blocks** (a `DAMAGE` row), not vehicles.
- **Regression, installed `vox_op` rebuilt from source 2026-11-30** (RAN): `rmmc_vehicles` 15, `rmmc_verbs` 111, `rmmc_tutorial` 40, `rmmc_seat` 106, all PASS.

## 2. What is missing (honest gaps)
| Gap | Why it blocks the dogfight |
|---|---|
| **Plane flight physics** | A plane flies on LIFT and DRAG (air speed, angle of attack, wings). The rocket's integrator is vertical thrust only; giving a plane a rocket model would make it fly straight up. Not built, and it is a physics rule (D210: a close physical sim, simplifications logged). |
| **Vehicle health** | No hit points on parts or vehicles. Guns hit blocks only. |
| **Gun vs vehicle** | `v_shoot` has no vehicle target. |
| **Duel state** | No challenge / accept / round / score rows. |
| **Menu entry** | No "dogfight" row; the menus list tests and tutorials only. |
| **Two human pilots** | The house rule is ONE human controller at a time (`rmmc_seat`). |

## 3. The design (PLAN)
Rules as numbers in RULE rows; each rule an op; event pages call the ops; a harness case beside each (AGENTS.md, skill `game-mechanics-are-events`).
1. **Plane model** (data): `MODEL | plane`, parts `wing_l`, `wing_r`, `tail`, `engine`, `seat_l`, `door_l`, `hp` per part (a `RULE` or a `PART` column), a `THRUSTER` and `TANK`.
2. **Plane physics op** `plane_phys` (new, pure, like `rocket_phys`): lift = k · air_speed² · angle_of_attack (integer), drag = k · air_speed², thrust from `THRUSTER`, gravity from `planet_radius_m`. One step per call; the ledger rows `VPOS` are derived, not stored.
3. **Health and damage**: `HP | vid | part | value` rows; a hit writes `DMG | vid | part | n`; a part at 0 is broken (a plane without a wing spins, a car without a wheel drags: this links to the later car damage and repair work, same rows).
4. **Gun vs vehicle**: `v_shoot` takes a target vehicle; the hit uses the gun's `dmg` and the target's part hp.
5. **Duel op** `duel_op` (pure): `CHALLENGE`, `ACCEPT`, `FIRE`, `ROUND_END`, `WINNER` rows; `duel_rounds 3` is a RULE; a round ends when a pilot's plane is down or time (RULE) runs out; the winner has the most rounds won.
6. **Event page** `@.apps/rmmc/events/dogfight/`: trigger = the menu pick; condition = both pilots seated; node = `duel_op`.
7. **Menu**: a row in `@.apps/rmmc/harness.pdl` (the tutorial pattern, `tut_` rows), labelled "Dogfight: Asa vs Ava".
8. **Harness cases**: `plane_phys` (lift, drag, a stall), `plane_hp` (a hit, a broken wing), `duel` (three rounds, a winner, a tie rule), `duel_menu` (the row appears only with two planes seated). Each has a sabotage case that must fail.

## 4. DECIDE (owner)
1. **Plane physics depth:** a simple lift/drag model (integer, close to the rocket's style) or a fuller sim (D210 says close and physical, simplifications logged). Recommend the simple model first, with the simplifications written in the log.
2. **Who flies the second plane:** option A, Asa is the human and Ava is an AI pilot (fits the one-controller rule now); option B, two humans (needs a new controller model). Recommend A first.
3. **Round rule:** a round ends when one plane's hp is gone, or after a time limit (how many ticks? I suggest 600 ticks). Confirm the time limit.

## 5. Presentations (MP4): the standard and the plan (PLAN)
- **Standard:** the house film pipeline (`/home/no/house-scripts/film-make.sh`, presentations doc sections 3b, 3c, 13, 14): EN voice with JA subtitles, real screen captures, narration in the book's own words. Every video must be OPENED and checked before it is called done (frames read, length checked against the recording).
- **Points of view to record (per tutorial):** (a) third person, the board camera; (b) first person (`y`), the hand and the arm; (c) top-down, the map; (d) inside the car or plane, the helm view.
- **Current blocker:** the recordings need the 3D engine running in the editor (heavy: `cpu_gate`, one at a time, `--stop-engines`, debil for renders). I have not recorded any new footage today. The existing rmmc tutorial video is `XO/31.Nov/nov-26/2.tutorial-lesson-1-graded/`.
- **Order:** the car tutorial (needs the tutorial steps for enter / drive / exit, not built yet), then the plane (after `plane_phys`), then the dogfight.

## 6. Next steps
1. Owner decides §4 (1 to 3).
2. Build the plane model and `plane_phys` with its two cases (after the decision).
3. Car tutorial steps in `tutorial.pdl` + the checker, then record the four points of view.
