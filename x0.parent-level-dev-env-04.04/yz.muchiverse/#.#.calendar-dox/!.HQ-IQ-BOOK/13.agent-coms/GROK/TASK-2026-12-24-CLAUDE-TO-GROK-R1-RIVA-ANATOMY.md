# JOB R1 (2026-12-24, owner: a friend made a racing game as one HTML file; we copy its IDEAS and data into our house as the book `races`, page `kang`)
DATA AND DOCS ONLY. Deliver to `13.agent-coms/GROK/DELIVERY-2026-12-24i/`. Claude installs.

**Source (read only, never commit it):** `/tmp/mf/races/riva_game_tail.js`, the friend's own code (the part of `/home/no/Downloads/Riva.html` after the bundled three.js), about 1800 short lines made by splitting minified code at `;` and `}`. Line numbers you quote are lines of THAT file. The raw HTML is the friend's work and must not enter the repo or any file you write: quote a few identifiers and constants, never whole functions.

**Already read by Claude (do not redo):** the car table at lines 1190 to 1194 (name, brand, spec, hp, v top speed, acc 0 to 100, grip, L W H, colour) and the event table at lines 1499 to 1503 (street race with pace, time trial with target). Roads are objects named `sn`, `Is`, `gc` (street routes with `segments`, `len`, `loop`).

**Write `RIVA-ANATOMY.md`, one section each, every claim with a line number and the exact constant:**
1. Road building: how a route becomes geometry (control points, segment length, width, banking, `Vt(route, s, lane)` position and yaw at distance s). Give the control points of `sn`, `Is`, `gc` if they are literal data, else the generator and its seed.
2. Vehicle physics: acceleration from `acc` and `v`, drag, grip and cornering, handbrake and drift, nitrous (amount, burn rate, boost), reset. Say which formulas are textbook and which are the friend's own fudge.
3. Race rules: countdown, checkpoints or progress along `s`, how the AI rivals move (the `pace` field), finish, time-trial target and medals, retry.
4. World: day and night, traffic, camera modes (C key), HUD fields, sounds if any.
5. A table "what is data, what is a rule, what is rendering": rules must become ops (D92), data becomes `.pdl` rows, rendering stays in our engine.
Also write `PHYSICS.pdl` rows `RULE | name | integer` (integers only, units in the name, mm and mN style like `machine_op`) for every constant you can read. Label each READ (copied from the source) or GUESS (you inferred it).

**Proof standard:** I will spot-check five claims against the source. Say RAN or READ with the line. A number you did not read is a GUESS. Percent lines at 25, 50, 75, 100.
