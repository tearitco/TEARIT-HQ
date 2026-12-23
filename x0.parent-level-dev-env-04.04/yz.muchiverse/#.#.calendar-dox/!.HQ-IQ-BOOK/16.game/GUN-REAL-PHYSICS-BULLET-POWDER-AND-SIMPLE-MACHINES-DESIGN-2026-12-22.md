# The gun as real physics: the bullet, the propellant and the simple machines (DESIGN, 2026-12-22, D269)

Owner, 2026-12-22, in three messages: "we should use a physically real bullet", "even real 'simple machines' for gun internals, from rmmc machines", "gunpowder etc, real physics". Status of everything below: **DESIGN, nothing built** except the stamped `tracer`/`flash` rows (D268) that draw a bullet in flight. Labels: **READ** = a textbook or public figure (verify before relying), **FITTED** = chosen to match something observed, **GAME CONVENTION** = a deliberate deviation, named. Scope: textbook mechanics of how a gun works (energy, pressure, force, momentum, drag). No propellant formulations and no construction details belong in this repo.

## 1. The chain of real processes (each one is a verb or a row, named in the concept bank; STANDARD-RULES-AS-OPS section 17)
| # | Process | The physics (the formula the op uses) | House piece |
|---|---|---|---|
| 1 | Trigger pull | a lever: effort force times effort arm equals load force times load arm; the trigger's mechanical advantage sets the pull weight | `lever_op` (BUILT) |
| 2 | Sear release | a small wedge/incline holds the hammer; the wedge's mechanical advantage = length / thickness; friction is a real loss | `machine_op wedge` (BUILT) |
| 3 | Hammer or striker falls | stored spring energy E = 1/2 k x^2 (Hooke, F = k x) becomes kinetic energy; the spring is the energy store, NOT one of the six simple machines (concept `spring`, PLAN) | new `spring` concept row |
| 4 | Primer ignites the charge | the strike energy must exceed the primer's ignition threshold (READ: an energy threshold, FITTED rule) | RULE row |
| 5 | The propellant burns | chemical energy per gram times grams = energy released (READ order of magnitude for smokeless propellant: a few kJ per gram); it becomes hot gas | RULE `powder_energy_j_per_g` |
| 6 | Gas pressure pushes the bullet | force on the bullet base F = P x A (A = bore area); acceleration a = F / m; the pressure falls as the gas expands along the barrel (FITTED average) | `ballistics_op` (WISH) |
| 7 | Work-energy | 1/2 m v^2 = (average force) x (barrel length) = share of the chemical energy that reaches the bullet (the rest is heat and gas; GAME CONVENTION number, READ range) | `ballistics_op` |
| 8 | Rifling | a screw (helix): one turn per `twist_mm` of barrel; spin = 2 pi v / twist_m (v in m/s, twist in METRES per turn: the RULE is in mm, convert) rad/s; it stabilises the bullet | `machine_op screw` (BUILT) |
| 9 | Recoil | conservation of momentum: m_bullet v_bullet + m_gas v_gas = m_gun v_gun (the powder gas leaves the muzzle too: RULE `gas_share_pct`, FITTED); the first-person kick numbers (D266 `kick_back_milli`) are DERIVED from this instead of typed | `gun_op kick` reads the result |
| 10 | Flight | gravity drop y = 1/2 g t^2; drag F = 1/2 rho Cd A v^2 slows it; time of flight over a distance; energy at the target | `ballistics_op` |
| 11 | Impact | kinetic energy at the target 1/2 m v^2 becomes damage; the mapping energy to hit points is a GAME CONVENTION (RULE `joules_per_hp`) | the hangar fire rule |
| 12 | Magazine and slide | the magazine spring and follower push rounds up an incline; the slide racks the next round (lever + incline); the extractor is a wedge/lever; reload is the latch lever plus the incline | `machine_op incline`, `lever_op` |

## 2. The numbers (a pistol-class round, as the first fixture; all READ order-of-magnitude, to be set in RULE rows and checked by hand-valued cases)
Bullet mass about 8 g; muzzle velocity about 350 m/s; so muzzle energy 1/2 m v^2 is about 490 J. Over a 100 mm barrel the average force is E / L, about 4.9 kN. One house cell is `machine_cell_mm` = 1000 mm = 1 m. **Consequence: a real bullet crosses 3 cells in about 9 ms.** No camera sees that in real time.

## 3. How a film shows it (the honest way)
The game keeps the physical time; the FILM shows it in **slow motion** with the factor printed on screen ("slow motion 1 / N", N COMPUTED from the numbers, section 7). The film clock (D267) already scrubs a stamped animation at any step, so no engine change is needed for slow motion. The D268 bolt flight today (60 ms + 45 ms per cell) is a GAME CONVENTION stopgap: remove it when `ballistics_op` supplies `flight_ms` from the real velocity.

## 4. Build order (each a bounded draft for a free worker, with a hand-valued judge)
1. `ballistics_op <rules> muzzle|flight|impact ...`: pure integer/fixed-point physics; RULE rows (mass, charge, bore, barrel length, efficiency, rho, Cd); a case with numbers computed by hand and a mutant control.
2. `gun_internals` rows: one row per part (trigger lever arms, sear wedge, magazine incline, rifling twist) solved through the existing `machine_op`/`lever_op` (no new machine code), plus the concept rows (`@.apps/doom/hangar/gun_concepts.pdl`).
3. The hangar fire rule takes damage from impact energy and range from the drag model (opt-in by a RULE, locked ledgers replay unchanged).
4. Recoil derived from momentum feeds `gun_op kick`; the film prints the slow-motion factor.
5. Reload as the real mechanism (latch lever, follower incline), with its sound (`sfx.pdl`) and animation.

## 5. Traps
- Do not type a damage or a velocity that the physics should produce; derive it and label the convention.
- Real speeds are invisible: never speed the game up to "look right"; use the film clock and say "slow motion".
- The gas/propellant part stays an energy budget, not a chemistry model (the owner said "real physics", and the real quantity that matters to a game is the energy and the pressure curve).

## 6. The cutaway film: how the gun works, as a cross-section animation (owner 2026-12-22: "we will show animation, cross section / cutout of how a gun works mechanically, as a video / presentation as well")
**The shape that fits the house:** a board PAGE (like the simple-machines gym pages, `@.apps/simple-machines`, `machine:<kind>:...` rows the engine already draws) whose pieces are the parts of the mechanism, each a separate box with NO housing: that IS a cutaway, and a section view needs no engine clipping feature. Every part moves as a function of a STAMP's age (the swing standard, D259): trigger lever, sear wedge, hammer/striker on its spring, the round in the chamber, the bullet travelling down the barrel, the slide and the magazine follower on its incline. The film clock (D267) scrubs any instant, so the cutaway is filmed in true slow motion, like the bullet.
**What the film shows, step by step (each step = one process of section 1):** trigger pull (a lever, with its arms and mechanical advantage printed), the sear releasing (a wedge), the striker falling (spring energy 1/2 k x^2 printed), the primer strike, the propellant energy release (a labelled energy bar, not a chemistry model), the pressure pushing the bullet down the barrel (F = P x A, the velocity growing), rifling spin (a screw), recoil (momentum), the slide cycling and the next round rising (incline). Numbers on screen come from the RULE rows and the physics ops, never typed in the film.
**Camera:** side cross-section (a fixed side view) plus a top-down view and a small first-person inset; narrated EN with JA subtitles, narrator face, and the sound effects for each stage; the slow-motion factor printed on screen. Standard: skill `game-film-pov-and-tools` section 0b.
**Build order addition (after section 4):** 6. a `gun-gym` page of mechanism rows (one row per part, solved by `lever_op` / `machine_op`), stamp-driven part poses in the engine's machine-row branch (a generic `age` argument, so every machine in the gym can animate, not only the gun); 7. the cutaway recipe (`film_scene_op`, wish) and the film.

## 7. Corrections after the Grok review (2026-12-22; Grok's `physics_review.md`, 18 points; claude checked the arithmetic and accepted all of them)
- **Efficiency written out (point 6):** a 0.4 g charge at 3.5 kJ/g releases 1400 J; 35 percent reaches the bullet = 490 J (RULE `efficiency_pct`, a GAME CONVENTION number inside the READ range for a pistol round); the rest is heat and gas. `ballistics_op` prints all three numbers.
- **E / L is the AVERAGE force over the barrel (point 4):** 490 J / 0.1 m = 4.9 kN is the net work divided by the path, NOT the chamber pressure. The peak pressure is higher and the pressure curve is FITTED; do not call F = E/L a pressure.
- **Momentum with the gas (points 7, 8):** m_bullet v_bullet + m_gas v_gas = m_gun v_gun. Free recoil of a 1 kg gun without the gas term is 0.008 x 350 = 2.8 m/s, recoil energy about 4 J (not 490 J). The kick rows (`kick_back_milli`) are DERIVED from this momentum, never from the muzzle energy.
- **Spin units (point 9):** spin = 2 pi v / twist with v in m/s and twist in metres per turn; the RULE `twist_mm` must be converted (a raw mm value is 1000 times too big).
- **Wedge (point 10):** ideal MA = length / thickness; the real force is the ideal one times the friction efficiency (RULE `machine_eff_wedge_pct`, already in `machine_op`), so the sear's pull weight is computed, not ideal.
- **Impact (point 12):** only the energy DEPOSITED in the target becomes damage (a bullet that exits keeps the rest): RULE `joules_per_hp` is per deposited joule, a GAME CONVENTION.
- **Drop (point 5):** over 3 m the real flight is about 8.6 ms and the drop about 0.36 mm; state it, it is one of the numbers the film prints.
- **One slow-motion factor (points 13, 14):** the real flight over 3 cells is 8.6 ms; the D268 bolt takes 195 ms for 3 cells (60 ms + 45 ms per cell), about 22 times slower, NOT 35. The on-screen factor must be COMPUTED as shown time divided by real time (here about 22) and printed; "1 / 35" was an unsupported example. When `ballistics_op` supplies `flight_ms`, the stopgap formula goes away and the factor is a RULE (`film_slow_x`).
- **Scale (point 15):** a cell is 1 m and a barrel is 0.1 cell, so the cutaway page uses its own scale (`machine_cell_mm` set per page), not the hangar grid.
- **Integer trap (point 17):** v squared in mm and ms overflows 32 bits; `ballistics_op` uses unsigned 64-bit with the units stated in its header and its hand-valued case.
- **No typed damage (point 18):** one RULE group (mass, charge mass, energy per gram, efficiency, barrel length, gas share, drag, gravity); the op prints the derived joules, newtons, milliseconds and recoil beside them; damage is derived through `joules_per_hp`.
