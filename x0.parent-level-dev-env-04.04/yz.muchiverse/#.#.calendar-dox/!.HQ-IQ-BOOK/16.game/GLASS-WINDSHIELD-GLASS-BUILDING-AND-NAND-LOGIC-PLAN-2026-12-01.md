# Glass windshield, glass building with a NAND-logic elevator, and NAND logic for minor sims (PLAN, 2026-12-01)

Owner asks (2026-12-01): (1) see the entity inside a car through the windshield (translucent); (2) a modern glass-and-metal building with furniture and an elevator, its control logic built like redstone but from NAND gates ("prefer NAND switches as the way of doing logic"); (3) the same logic for minor engine sims where it fits. Labels: **READ** = read in code today; **PLAN** = not built; **DECIDE** = needs the owner.

## 1. Windshield (READ, then PLAN)
- **READ:** the car is drawn from `vehicle_tiles.pdl` with two tiles only, `car_body` and `car_top` (`rmmc/vox/vehicle_tiles.pdl`, D204). Its body is solid, so a seated entity inside the cab is hidden.
- **READ:** `blocks.pdl` already has a translucent `glass` block (`opaque 0`), used by the building.
- **PLAN:** (a) add a `car_glass` tile and make the windshield, the side windows and the roof glass cells; (b) keep the seat cells open so the seated entity is drawn inside the cab; (c) make the entity sprite draw through the glass (the engine must honour translucency for sprites behind a glass cell: CHECK first, on debil with EGL offscreen).
- **Test (PLAN):** a harness case that checks the car's glass cells are in the window positions and the seat cells are not solid; a photo of a seated entity through the windshield, from the front and from the side (opened and checked, like every visual).

## 2. Glass building with an elevator (PLAN)
- **Shape:** a modern metal-and-glass block: steel frame, glass curtain walls (the existing `glass` block), floors with furniture (table, chair, bed, shelves as small blocks), an elevator shaft.
- **Build:** through the existing building generator (`building.pdl`, `bld_op gen`, D180), new block kinds only (`steel_frame`, `curtain`, `elevator_door`), no new engine code.
- **Elevator logic:** the controller is NAND gates (§3): call buttons on each floor and an in-car panel feed a latch per floor, a direction state, and a motor output that moves the car one floor per tick. Doors open when the car is at a floor and the latch is set.

## 3. NAND logic (the house way of doing logic, PLAN)
- **Why NAND:** one gate type is enough to build everything (NOT, AND, OR, latches, counters), so a logic circuit is one kind of row. The redstone idea (wires carry a signal, a torch inverts it) maps onto NAND directly: a NAND with its output fed back is a NOT.
- **Data (rows, one authority, like the ledger):** `INPUT | name | value`, `GATE | name | in1 | in2 | out` (a NAND), `WIRE | out | in` (a fan-out), `OUTPUT | name | net`. The netlist is CONFIG; the values are derived each tick, never stored.
- **Op:** `nand_sim` (pure, like `plane_phys`): evaluates the netlist in a fixed order (topological, with a fixed iteration count for latches), prints the outputs. Deterministic.
- **Use:** the elevator controller (§2), and small engine logic later (a gear selector, a door interlock, a fuel cut-off) if the sim needs it. Each use is an event page calling the op, with a harness case.
- **Tests (PLAN):** truth tables of NAND, NOT, AND, OR and XOR built from NANDs; an SR latch holds its state; a 3-floor elevator reaches a called floor and does not move with the doors open (sabotage: remove the interlock, the case must fail).

## 4. Events and reuse (the rule from 2026-11-30)
Every rule is an op called from an event page. The elevator's call and move rules, and the NAND evaluation, are ops with their own cases; any book can reuse them (the building in rmmc, a future city, a machine in an engine sim).

## 5. DECIDE (owner)
1. **Windshield:** how opaque should the glass be (fully see-through, or tinted so the entity is a shape)? Recommend tinted at 40 percent.
2. **Elevator:** how many floors, and should the car stop on every floor when called (simple) or serve the nearest call (realistic)? Recommend 3 floors, nearest call.
3. **NAND scope:** NAND logic for the elevator first, then the engine sims only where a sim needs it (my recommendation), or the engine sims too now?

## 6. Order of work
1. Check translucency on debil (EGL offscreen): can a sprite behind a glass cell draw? (decides §1).
2. `nand_sim` op + truth-table case (§3), no game change yet.
3. Windshield tiles and seat cells, photos (§1).
4. Glass building through `bld_op`, furniture, then the elevator controller on `nand_sim` (§2).
