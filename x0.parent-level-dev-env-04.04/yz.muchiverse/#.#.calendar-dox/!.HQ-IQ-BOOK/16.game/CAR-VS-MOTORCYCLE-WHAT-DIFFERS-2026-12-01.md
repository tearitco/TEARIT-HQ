# Car vs motorcycle: what differs in our model (2026-12-01)

Both are rows in `@.apps/rmmc-vehicles/vox/rules.pdl` (the test map). The verbs are the same (`vspawn`, `move`, `door`, `enter`, `drive`, `exit`), so the difference is data, not code. Numbers are from the rules; the proofs are in harness `rmmc_vehicles` (car) and `rmmc_moto` (bike).

| | Car (`car`) | Motorcycle (`moto`) |
|---|---|---|
| Size (cells) | 4 long, 3 wide, 2 high (D207) | 2 long, 1 wide, 2 high |
| Wheels | 4, on 2 axles, outside the body | 2, one per axle, in line with the body |
| Seats | 2 (driver, passenger) | 1 (the rider has the driver role) |
| Door | keyed: the car key is needed | open: swing on from the left, no key |
| Glass | back window, windshield, two side windows (D206, D207) | none |
| Engine (rows) | 14000 | 4000 |
| Mass (grams, derived) | from the parts | 549000 |
| Drive result, 30 ticks at throttle 60 | 7 cells (z 18 to 11) | 5 cells (z 18 to 13) |
| Harness | `rmmc_vehicles` 15/15 | `rmmc_moto` 10/10 |

## What the bike shows that the car does not
1. **Wheels in the footprint.** The projection draws wheels only OUTSIDE the body footprint (D205). A bike's wheels are in line with the body, so they are inside it and are NOT drawn yet. Gap: the projection needs an in-line wheel rule (a wheel at ground level under the body, drawn as its own cell).
2. **No cab, so no glass.** The bike has no cab to glaze; the rider is in the open.
3. **One seat, no door to close.** The rider mounts from the side. The keyed door is a car rule.
4. **The engine decides the distance.** The bike has less engine in its rows, so the same throttle takes it 5 cells against the car's 7. This is a tuning choice in the rows, not a code difference.

## Not done
- The bike's wheels are not visible in the 3D view (gap 1 above).
- The wide car and its glass are in the repo, not in the live house.
