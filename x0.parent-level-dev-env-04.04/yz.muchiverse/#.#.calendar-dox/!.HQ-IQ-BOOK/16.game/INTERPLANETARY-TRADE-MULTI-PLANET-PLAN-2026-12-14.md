# Interplanetary trade: a multi-planet game on the ledger (plan, 2026-12-14)

Owner, 2026-12-14: "we should be multi planetary by now, doing interplanetary trade ... write this up in a plan, do it at scale efficiently". Status: PLAN. Nothing here is built except what section 2 lists as existing. Game only: tears are the game currency, no cash value, no cash exchange, family content only.

## 1. The one idea
Everything is ONE physics and ONE ledger. A planet is a row (mass, radius, orbit, atmosphere). A ship is parts (the same PART/ENGINE rows as the pickup). A trade is a ledger row. Travel time, fuel and delta-v are DERIVED from the rows on every read, never stored. A market's prices are derived from supply rows. The screen is a projection.

## 2. What exists today (observed, with evidence)
| Piece | Where | State |
|---|---|---|
| Ledger, hash chain, ORDER/BUY/DELIVER/VEHICLE_BOUGHT/MOUNT rows | `@.apps/0_the_title_screen/ops/title_op.c` | built, cases title_op 23, title_missions 47, title_orders 23 |
| Delivery lead times by destination | `destinations.pdl` (DEST rows), `title_op delivered` | built |
| 349-item catalog, prices, blueprints | `store/stock.pdl`, `store/blueprints.pdl` | built |
| Parts to mass to top speed physics | `@.apps/vox/ops/vox_op.c derive`, `vehicle_data/rules.pdl` | built (pickup 26.58 m/s) |
| Derived positions as a pure function of the clock | `ops/traffic_op.c`, `ops/swarm_op.c` | built (swarm has no case yet) |
| Seeded world generator, planet scale, gravity law, spaceship model | workers running | NOT verified yet |
| Ports, cranes, a port building, a hangar, a carrier | town geometry | pictures only, no economy |

## 3. Model (all data rows)
- `PLANET | id | name | mass | radius | orbit_radius | orbit_period | atmosphere_h | g` (derived: surface g, escape speed, circular orbit speed).
- `BODY` rows for moons and stations; a `PORT | id | planet | site | capacity | fee` row per spaceport (site comes from the generator's harbour/flat-site lists).
- `GOOD` rows (reuse the STOCK ids: food, fuel, metal, tools, machines) with per planet `SUPPLY | planet | good | rate | stock_cap` and `NEED | planet | good | rate`. Price is DERIVED: base x f(stock/need) with the stock derived from SHIPMENT and production rows. No price is stored.
- `SHIP` models are PART/AXLE/ENGINE rows with `TANK` (fuel mass) and `CARGO` (volume and mass) parts; `vox_op derive` gives dry mass, thrust, delta-v from the rocket equation (a new verb `derive` field, same op).
- Ledger rows (append-only, hash chained, validated on replay like MOUNT): `SHIPMENT | clone | ship | from_port | to_port | goods | depart_t`, `ARRIVE` is NEVER a row (derived: depart_t + transfer time), `TRADE_BUY | clone | port | good | qty | unit_price`, `TRADE_SELL`, `REFUEL`, `CHARTER | ship | clone | fee`. A replay that overspends, over-loads or departs without fuel is refused (tamper).
- Transfer time and fuel: circular coplanar Hohmann between orbit radii r1, r2: dv1 = sqrt(mu/r1)(sqrt(2 r2/(r1+r2)) - 1), dv2 likewise, time = pi sqrt(a^3/mu). Window waiting from the phase angle of the two planets (derived from the clock). A GAME CONVENTION rate scales real hours to game minutes.

## 4. The macro loop (what a player does)
1. Buy goods at a planet's port market (tears). 2. Load a ship (cargo volume and mass limits). 3. Plan a route (the op prints dv, fuel, time, next window). 4. Depart (a SHIPMENT row pays the fuel). 5. Time passes (derived). 6. Arrive, sell where NEED is high, price moves from the derived stock. 7. Pirates or weather events are ledger rows from a seeded pure function (no random state stored).
Missions on top: delivery contracts (`CONTRACT | id | from | to | good | qty | deadline | reward`), the same giver/goal/need columns as m_supplies.

## 5. Scale and efficiency (how it stays cheap)
- Data over code: a planet or good is ONE row; 8 planets, 40 goods and 20 ports need no new C.
- Pure derivation: nothing simulated per tick. Price, position and arrival are f(rows, clock): cost per read is microseconds, so 1000 ships cost nothing idle.
- One engine page per patch: surfaces use the generator's patches (512x512) and the 2048-shape page cap; orbit view is one page of coloured discs.
- Workers: each op is a bounded job (derive extension, market op, route op, contract rows) drafted by the free workers on the Mac, judged by hand-value harness cases, read and committed by the lead.

## 6. Build order and measurable done-criteria
| Step | Deliverable | Done when (observed) |
|---|---|---|
| M0 | planet_scale.pdl, gravity op, generator, globe picture (workers running) | case counts green, picture opened |
| M1 | `PLANET`/`PORT` rows and `route_op` (Hohmann dv, time, window) | hand values: Earth to Mars-like dv and time within 1 percent of the formula, negative control, mutation |
| M2 | `SHIP` with TANK/CARGO; `vox_op derive` returns delta-v | rocket equation hand value; a ship without enough fuel is refused |
| M3 | market op: derived prices from SUPPLY/NEED/SHIPMENT rows | a hand-worked 3-trade scenario ends at the exact tears; replay reproduces; tamper refused |
| M4 | `SHIPMENT`/`TRADE_*` rows in title_op with replay validation | case like title_missions: overspend, overload, no-fuel all refused |
| M5 | contracts as missions (after/need columns) | a full planet A to planet B delivery mission plays through the real driver |
| M6 | film on jb: launch, orbit, arrival, sale | a picture per stage opened and checked |
| M7 | event rows (pirates, storms, port strikes) as seeded pure functions | determinism case and a different-seed control |

## 7. Design-choice test (D251)
One authority per fact: the ledger plus data rows (no second market state). Modular: new ops, no per-planet code. Scalable: the 10th planet is a row. Long term: matches the generator, planets and ship work. House shapes: op + pdl + harness case. Risk: orbital mechanics is simplified (coplanar circular, no n-body); labelled GAME CONVENTION with the formula in the case.

## 8. Not decided and not built
Economy balance numbers, how many planets, real-time versus game-time ratio, multiplayer trade over the pet chain (a chain tx format needs PAL-CHAIN-STANDARD changes first), ship crafting from blueprints, the live engine's moving-vehicle drawing (ships in orbit are static coloured shapes in a film until the engine has a vehicle event kind).
