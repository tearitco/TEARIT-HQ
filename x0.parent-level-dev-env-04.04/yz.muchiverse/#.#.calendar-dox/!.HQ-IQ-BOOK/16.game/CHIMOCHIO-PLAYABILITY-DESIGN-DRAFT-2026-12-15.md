# Chimochio v1 — playability design draft (IN-HOUSE FIRST)

Status: DRAFT for owner review. No hand values are asserted below: every
number is a proposed RULE row marked `OWNER-DECISION` until confirmed.
Binding house rules applied: every mechanic is an OP called by an EVENT
PAGE (`@.apps/<app>/events/`), numbers live in RULE rows, state is an
append-only LEDGER only (no ghost data), one harness case beside each op
(D92; STANDARD-RULES design, sections 2 and 17).

## 1. Evidence about map071 (observed 2026-12-15, read-only)

Board directory: `@.apps/piececraft-hq/pieces/system/maps/tsots/map071/`

- `[READ] cells.txt:1-3` — `width=42`, `height=52`, `tile_px=24`;
  `[READ] cells.txt:6-58` — 52 rows x 42 cols of `atlas,frame` tokens
  (189 distinct tokens; most common `97,0` x436, `0,0` x374).
- `[READ] extrusion.pdl:3-7` — `map_id=tsots`, `desk_id=map071`,
  note `classic board4 plys`, `EXTRUDE W=3`, `default=0`. The `W=3`
  meaning (wall height? layer?) is `OWNER-DECISION OD-9`.
- `[READ] map.txt` — 52 rows x 42 cols; 118 `W` cells, 2066 `.` cells
  (2,184 = 42x52). `W` is the only non-`.` glyph observed. Proposed:
  `W` = impassable wall cells, `.` = walkable floor, pending OD-4.
- `[READ] events.txt` — 114 rows, 9 fields each
  (`x y r g b sheet charIndex direction frame` per task brief; the file
  itself has no header row). x range 1..40, y range 13..39, no duplicate
  (x,y) pairs observed. Directions observed: 2 (x76), 4 (x17), 8 (x11),
  6 (x10). Frames observed: 1, 2.
- `[READ] events.txt` — 21 distinct sheets; top counts: People2 x14,
  Actor3 x12, Monster x10, People3 x7, People1 x7, !Other1 x7, Nature x7,
  Evil x7, !Chest x6, !Switch1 x5, People4 x5, !Flame x5 (74 distinct
  sheet+charIndex pairs). Full sheet list is in the harness output of
  the research step; sheets prefixed `!`/`$` (e.g. !Chest, !Crystal,
  $BigMonster1) read as scenery/special, not plain units — OD-2.
- `[READ] events.txt, quadrant split at x=21, y=26 (PROPOSAL, not a
  file fact)` — NW 28 events, NE 29, SW 23, SE 34 (sums to 114).
- `[READ] layers.txt:1-3` — `width=42 height=52 layers=6` (render
  layers; not gameplay state unless OD-9 says so).

No Chimochio app, op, ledger or harness case was found in the house
(grep hit only unrelated `300.rtp-xyz/...wussup...txt` mentions);
v1 is greenfield inside the existing `game_core`/event-page shapes.

## 2. Players and armies (from map071 events)

- 4 seats, one per board quadrant (NW/NE/SW/SE): `P1..P4`, seat order
  clockwise from NW. Rationale is only the quadrant proposal above;
  spawn/army assignment is `OWNER-DECISION OD-1`.
- Proposed unit filter (OD-2): sheets `People1..4`, `Actor1..3`,
  `Monster`, `Evil`, `$BigMonster1/2`, `Vehicle` are candidate units;
  `!Chest !Crystal !Door2 !Flame !Other1 !Other2 !Switch1 Damage3
  Nature` are candidate props/hazards/blockers, not units.
- Proposed army = the units whose spawn (x,y) falls in the seat's
  quadrant, each unit keeping its `sheet+charIndex` as its type key and
  its `r g b` as team tint for the screen (projection only).
- No unit stat is invented: a per-type RULE table (move allowance,
  capture strength, points) is OD-3. Until OD-3 is answered the engine
  must refuse to start a rated/scoring game (harness case `chim_setup`
  fails on a missing RULE row).

## 3. Turn order

- One ledger `TURN` row at a time; seats act in fixed order
  P1 -> P2 -> P3 -> P4 -> P1 ... (clockwise proposal, OD-5).
- A turn = move exactly one own unit, then optionally one capture
  action if the move ends in capture range (OD-6: combined vs separate
  verbs). `PASS` is a legal turn ending (row written, never silent).
- Elimination: a seat with no units (or no legal move AND no pass
  allowed, OD-6) is out; its later turns are skipped by derivation
  from the ledger, no state file records it.

## 4. Legal moves (tile-to-tile on the 42x52 grid)

Mechanic (section-17 naming): locomotion — a body moves across floor
tiles, spending energy per tile; walls and occupied tiles block it.
Every number below is a RULE row, not a constant in C.

- OP `chim_move_op` (module `rule_chim_move`): given unit, target tile,
  and the derived board, legal iff (a) target in bounds 0<=x<42,
  0<=y<52; (b) target not a `W` cell (OD-4 confirms `W` semantics and
  which prop sheets also block); (c) a 4-neighbour path (OD-7:
  4- vs 8-neighbourhood) exists whose cost <= unit's RULE
  `move_points`; per-tile cost by terrain sheet is OD-3; (d) target
  tile holds no own unit; (e) it is that seat's turn (derived).
- Movement is path-based, not teleport: the op prints the path; the
  ledger row records unit id, from, to, path cost, points spent.
- Diagonal/corner-cutting, stacking, and moving through enemy tiles:
  `OWNER-DECISION OD-7` (default proposal: no corner cutting, no
  stacking, enemy tiles block passage but may be a capture target).
- Reaction/animation: the 2D/3D screen is a projection of ledger rows;
  `frame`/`direction` in events.txt are spawn/projection data only.

## 5. Capture and win conditions (OP names, no hard-coded rules)

- OP `chim_capture_op` (`GAME CONVENTION` label required: a real
  process here would be subjugation/destruction of a body; chess-like
  instant removal by stepping onto/adjacent to a tile is a game
  convention, OD-8). Legal iff mover adjacent (per OD-7 neighbourhood)
  to target, target is an enemy unit, and RULE comparison
  (`attack` vs `defence` per type, OD-3) permits it. On success the
  target unit is removed by derivation (its CAPTURE row), never by
  deleting its spawn row.
- OP `chim_win_op`: checks, in proposal order, (1) last seat with units
  remaining wins; (2) optional objective-tile win (e.g. hold
  `!Crystal` spawn tile for N turns — N and tile are OD-8, default OFF);
  (3) stalemate/turn-limit draw (limit is a RULE row, OD-8).
- Event pages `@.apps/chimochio/events/` call these ops: `ev_move`,
  `ev_capture`, `ev_pass`, `ev_win_check`, `ev_ai_move` (names are
  proposals; the page-per-verb shape is the house requirement).

## 6. Ledger row formats (append-only, pipe-separated like house .pdl)

```
INIT    | game | <game-id> | seed | <int, OD-10> | rules_hash | <hash of RULE rows>
SEAT    | P1 | NW | human|ai | <name-or-ai-level>          (x4)
SPAWN   | <unit-id> | P<n> | <sheet> | <charIndex> | <x> | <y>
TURN    | <n> | P<n>                                        (opens seat n's turn)
MOVE    | <unit-id> | <x0>,<y0> | <x1>,<y1> | cost | <points> | path | <x>,<y>;<x>,<y>;...
CAPTURE | <unit-id> | takes | <unit-id> | <x>,<y>
PASS    | <unit-id-or-none>
OUT     | P<n> | eliminated|stalemate
RESULT  | winner | P<n>|draw | turns | <n> | captures | <per-seat counts>
ELO     | <seat-or-name> | <pre> | <post> | <k>             (see section 7)
```

State derivation: current positions, captures, turn and winner are
recomputed by replaying the ledger (byte cursor), never stored in a
state file. `state.pdl` must declare every file the app writes per the
no-ghost-data standard; projections (board image, hints) are
regenerable and listed as PROJECTION there.

## 7. Vs-computer and ELO hooks

- OP `chim_ai_op`: proposes one legal MOVE (and CAPTURE if the search
  finds one) for a seat marked `ai`. Deterministic given the ledger +
  `seed` from INIT (OD-10: seed source). Difficulty levels are RULE
  rows (search depth / randomness weight, OD-11) — no level numbers
  are asserted here.
- OP `chim_elo_op`: reads RESULT rows only and appends ELO rows;
  formula and K values are RULE rows (OD-12). Provisional/unrated
  flag until a seat has >=N rated games (N is OD-12). Multiplayer
  (4-seat) ELO update rule is OD-12, not invented here.
- Web (GH-Pages, chess.com-like) is a later projection of the same
  ledger: the web client submits the same verbs; the hidden rule is
  that web code never decides legality — `chim_move_op` does, server
  side in-house and re-checked in the web build (OD-13).

## 8. Minimal first playable slice (build first, in this order)

1. `chim_rules` RULE rows file (all OD-3 numbers as owner-confirmed
   constants; harness `chim_setup` fails if any row is missing).
2. `chim_board_op`: parse map071 (`cells.txt` floor + `map.txt` walls +
   `events.txt` spawns) into a derived board; print counts that a
   harness can assert (114 events, 118 W cells, 42x52).
3. `chim_move_op` + `ev_move` page; hotseat 4 seats, one unit each
   (subset of spawns chosen in OD-1) on the real map071 floor/walls.
4. `chim_capture_op` + `ev_capture`; `chim_win_op` limited to
   last-seat-standing.
5. Ledger writer in `game_core` via event pages only (no new C rules
   in `game_core`); screen projection shows units on the painted map.
6. Deferred to v1.1: full 114-event armies, props (`!Crystal` etc.),
   AI, ELO, web interface. Each is a separate OD-gated step.

Harness cases that CAN fail (pal + case .pdl + C ops, scratch house):

- `chim_setup`: missing RULE row -> non-zero exit (negative control).
- `chim_board`: asserts 42x52, 118 W, 114 spawns, 0 duplicate spawns;
  sabotage: flip a wall bit, case must fail.
- `chim_move`: legal step ok; wall target, out-of-bounds, over-budget
  path, enemy-blocked path, wrong turn all refused with distinct codes.
- `chim_capture`: capture iff adjacency+strength rows say so;
  sabotage: set defence > attack, capture must be refused.
- `chim_ledger`: replay reproduces final positions byte-for-byte;
  hand-edited ledger (extra MOVE row) refused by hash/derivation;
  deleting projections regenerates identical bytes.
- `chim_win`: last-seat-standing and stalemate draw each reachable in
  a scripted scratch game; wrong-winner sabotage fails.
- `chim_ai` (v1.1): same ledger+seed -> same move; illegal AI move
  sabotage fails.

## 9. Five design-choice questions (with recommendation)

1. One authority per fact? Yes: ledger rows are the only game state;
   map071 files are CONFIG inputs, screen/AI hints are projections.
2. Modular? Yes: one small op per mechanic + event page per verb;
   `game_core` gains no Chimochio rules (D92). Board parsing is its
   own op shared by any map071 game.
3. Scalable to the 10th consumer? Board op is map-generic (dims from
   cells.txt); rules/RULE tables are per-game data, so a 5th map or a
   2-player variant is data, not code.
4. Long-term direction? Ledger+ops is the house shape and the only
   shape the later web client can re-check; a Phaser-style web-only
   ruleset (OD-13 rejected alternative) would fork the rules.
5. Cost/risk of the recommended shape? Cost: ledger replay + op per
   verb is more up-front work than one web script. Risk: low — the
   failure mode is a harness case going red, which is the point.
Recommendation: ledger + ops + event pages, web as a dumb projection
later. Deciding reason: one authority, re-checkable everywhere.

## 10. OWNER-DECISION items (nothing here is built until answered)

- OD-1 Seat/army assignment: quadrant->seat mapping, which events are
  units, starting subset for the slice; human/AI seat mix.
- OD-2 Sheet classification: unit vs prop/hazard/blocker for all 21
  sheets, incl. `!`/`$`-prefixed and `Vehicle`,`Nature`,`Damage3`.
- OD-3 All numbers: per-type move_points, per-tile terrain cost,
  attack/defence, unit points — as RULE rows; provide or approve.
- OD-4 `map.txt` semantics: confirm `W`=impassable, `.`=walkable;
  which cells.txt tokens (189 distinct, observed) cost/block.
- OD-5 Turn order: clockwise P1..P4? Simultaneity? Pass allowed?
- OD-6 Turn shape: move-then-capture combined, or one action/turn?
  Can a unit move twice? Capture without moving?
- OD-7 Geometry: 4- vs 8-neighbourhood, corner cutting, stacking,
  passing through enemy/ally tiles, capture range/adjacency.
- OD-8 Capture/win: capture comparison rule; objective tile (e.g.
  !Crystal) on/off; turn limit and stalemate handling; scoring.
- OD-9 `extrusion.pdl` W=3 and `layers.txt` (6 layers): gameplay or
  render-only? Height/level rules wanted in v1?
- OD-10 Seed/AI determinism source; OD-11 AI levels/depths.
- OD-12 ELO: formula, K, provisional threshold, 4-player update.
- OD-13 Web plan: GH-Pages later — confirm server-recheck model and
  account/identity shape (key-based per TEAR-IT wallet rules?).

## 11. Open risks

- Quadrant armies are unbalanced on paper (NW28/NE29/SW23/SE34 events,
  and unit-filtered counts will differ) — harness `chim_board` prints
  per-seat unit counts so the owner sees the imbalance before OD-1.
- 189 distinct cell tokens with no legend in the directory: terrain
  cost cannot be finished before OD-4 supplies or approves a mapping.
- The slice proves move/capture/win on subset units; full-army play
  balance is unproven until OD-1..OD-3 are answered and played.

## 12. Owner decisions (2026-12-15, after the questions video)
SAID by owner after watching the questions deck (XO DEC-15 `1.chimochio-playability-questions-2026-12-15`): "Sounds good, let's go!" — assumptions A1-A5 accepted as the working defaults; questions OD-1..OD-13 remain tunable RULE rows (TO-TEST), not blockers for the first slice.
- OD-9 ANSWERED: height/extrusion does NOT matter for gameplay (render-only).
- Wanted in playability proof: skills, armies, trade between same entities and between different armies.
- Multiple play modes with different mechanics; test which feels fun (named references: Final Fantasy, Disgaea, Monopoly, Civilization, Farmville, SimCity, LoL, TFT, Advance Wars, Pokemon, Pokemon TCG, PvP CTF, free-for-all).
- Setup must look like chess.com choices (bullet/blitz/rapid/classical time controls, vs computer / matched opponent) on a platform shell using the house layout-menu/title-screen shapes.
- Mode/rule catalogue, platform shell spec, and `chim_board_op` slice were swarmed to free workers 2026-12-15 (scratch outputs judged by lead before install).

## 13. TSOTSSECRETS reconciliation (added 2026-12-15, extract in `TSOTSSECRETS-DESIGN-EXTRACT-2026-12-15.md`)
Originals pulled from the project machine (`xv...RMMV+sec]linux`, `RMMV_TSOTS.../www/data/Map071.json` + `xdb/TSOTS_SECRETS*.zip`). READ findings that CONFLICT with §§2-8 assumptions - owner to ratify which governs:
- Movement: NO chess vectors anywhere. Scalar hidden `rangeLim` per piece (human 3 spaces, merchant 1, race car/airship 10; prototype default 5; map071 names carry it: "3moves", "3mv", "1mv(HEAVY)", "20 mvs"). Our per-sheet move_points is compatible in shape; per-UNIT ranges from names/notes differ.
- Capture: loyalty-based ("loyalty below 1 u can capture peice", diplomacy -3 enemy loyalty; clone <30% loyalty swaps to clown), NOT attack>defence HP removal. KO at <10% HP = revivable; death <=0% + crime penalty.
- Turn: 2 ACTIONS per turn (EV97, MOVES=2); defend lasts through enemy turn; preempt 50% counter. Our 1-move+optional-capture differs.
- Skills: cost WAIT TURNS not MP (highest skill "takes wait time, instead of mp"); job/method levels by teaching/practice. Spell table (EV58, Sol): Soul-blast 2dmg/10sp/1soul, Fire 3/5/2, Spirit blast 5/2/3, sword 5dmg/1soul/+10crime, diplomacy -3/+2 loyalty.
- Trade: NEGOTIATION MENU; merchant dead => no buy/sell; banker holds all items, loans/interest, 15,000 tax; banker death => opponent takes ALL money+items (checkmate hint).
- Win: NONE coded. Hints: king/queen victory (EV97 truncated), banker-death financial collapse. Our last-standing is INVENTED - label GAME CONVENTION.
- Clock: chess clocks started/stopped on END TURN (EV12 switch), 1 turn = 1 game hour; limit 1min-infinity.
- Evolution: 10% per-move rolls in names (vampire bat->demonpyre, fairy->soul demon faerie), Alpha Sinder clown->soldier 1 turn, seeds->tree 5 turns.
Proposals (owner decides): adopt per-unit rangeLim from names; 2 actions/turn; KO<10% revivable + death<=0 crime; loyalty capture as Classic mode rule; wait-turn skill costs (keep MP as Story-mode resource); merchant/banker trade gates; king/queen+banker win variants as modes.
