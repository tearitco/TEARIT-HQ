# Chimochio — mechanics catalogue (DRAFT, TO-TEST)

Status: catalogue of play modes to test for fun. Built on
`CHIMOCHIO-PLAYABILITY-DESIGN-DRAFT-2026-12-15.md` (cited as §N below).
Owner decisions 2026-12-15: GO on the draft's assumptions; height/extrusion
does NOT matter (render-only, resolves draft OD-9 §10); chess-clock modes
wanted; skills, armies, trade (same-entity and cross-army) wanted; multiple
modes with different mechanics to test which are fun.

Labelling rule for every number below: `TO-TEST proposal` — a starting RULE
row to tune in a scratch house, never an owner-confirmed hand value (draft
§2 OD-3, §10). Base shapes reused from the draft: 4 seats `P1..P4` (§2),
one-unit move + optional capture per turn (§3), path-cost movement on the
42x52 map071 grid (§4), capture/win as ops (§5), append-only pipe ledger
(§6), AI/ELO as ops over ledger rows (§7), event pages + harness per op (§8).

Shared base (all modes): `chim_board_op` (§8 step 2), `chim_move_op` (§4),
`chim_capture_op` (§5), `chim_win_op` (§5), `chim_rules` RULE file (§8 step 1).
Height/layers/extrusion W=3 are never read by any op below (owner decision).

---

## 1. Classic Turns + Chess Clock

- Core loop: seats alternate one MOVE (+ optional CAPTURE, draft §3); a
  per-seat clock drains on that seat's turn and flag-fall ends the game.
- Fun hook: chess.com / lichess rapid-blitz-bullet time pressure on a
  tactics board — tension from the bank, not from new pieces.
- OPs: `chim_clock_op` (tick/deduct, reads TURN/MOVE timestamps or a
  deterministic turn-count clock in scratch), `chim_flag_op` (called by
  `chim_win_op` at bank<=0). RULE rows (all TO-TEST proposal):
  `clock_mode = none|rapid|blitz|bullet`, `bank_rapid=600s`,
  `bank_blitz=180s`, `bank_bullet=60s`, `increment=+2s/move`,
  `increment_blitz=+1s/move`, `increment_bullet=+0s`,
  `flag_lose=1` (flagged seat loses; draw if opponent cannot mate — TO-TEST).
- Ledger additions (§6 shape):
  ```
  CLOCK  | <mode> | bank | P1=<s> | P2=<s> | P3=<s> | P4=<s>   (in INIT ext)
  TICK   | P<n> | <seconds_spent> | bank_after | <s>
  FLAG   | P<n> | <bank_before>
  ```
- Harness assertions: `chim_clock` — a TICK deducting more than the bank
  emits exactly one FLAG row and RESULT=winner opponent (sabotage: bank
  never decreases -> case fails); `chim_clock_increment` — after N moves
  bank = start - spent + N*increment, replayed byte-identical.

## 2. Skills & Spells

- Core loop: units spend MP (or cooldowns) to fire ranged/AoE/heal/buff
  skills instead of, or after, moving; builds diverge per army (§2 types).
- Fun hook: Final Fantasy / Disgaea — job-like abilities, MP/cooldown
  budgeting, positioning for AoE shapes.
- OPs: `chim_skill_op` (legal iff MP/cooldown/turn derived from ledger),
  `chim_effect_op` (apply damage/heal/buff rows; pure, called by event
  pages). RULE rows (TO-TEST proposal): per type `mp_max`,
  `skill:<name>|cost_mp|cooldown_turns|range|area|power`;
  e.g. `bolt=3mp cd2 rng3 1-tile dmg2`, `mend=4mp cd3 rng2 heal2`,
  `stomp=2mp cd1 adj dmg3`, `mp_regen=+1/own-turn`, `mp_start=5`.
- Ledger additions:
  ```
  SKILL  | <unit> | <skill> | target | <x>,<y> | mp_after | <n> | cd_until | <turn>
  EFFECT | <unit> | <kind> | <hp_delta> | <mp_delta> | <buff> | <turns_left>
  ```
  HP/MP are derived by replay (no state file, §6) — a unit with no prior
  EFFECT rows has full RULE hp/mp.
- Harness assertions: `chim_skill` — casting with mp<cost or cd active is
  refused with distinct exit codes; `chim_skill_effect` — bolt on a unit
  reduces derived HP by exactly RULE power, and a unit at HP<=0 is OUT;
  sabotage: regen double-counted in replay -> final HP/MP mismatch fails.

## 3. Trade & Economy

- Core loop: seats earn points/items per turn (income, captures, holding
  tiles), then TRADE units, items or points with any other seat — ally or
  enemy army — by mutual offer/accept rows.
- Fun hook: Monopoly (deal-making, income) + Farmville (production/coins)
  + SimCity-lite (income from held territory) at board scale.
- OPs: `chim_trade_op` (offer/accept/cancel; executes only on both
  signatures in the ledger), `chim_income_op` (called at TURN open,
  appends INCOME from RULE territory/unit yields). RULE rows (TO-TEST
  proposal): `income_base=+2/seat/turn`, `income_per_held_tile=+1`,
  `income_per_unit=+0`, `capture_bounty=+3`, `trade_fee=0|1`,
  `min_trade=1pt`, `same_entity_trade=allowed` (within one army: swap
  unit<->item), `cross_army_trade=allowed` (any seat<->seat).
- Ledger additions:
  ```
  INCOME | P<n> | <turn> | base | <n> | territory | <n> | total | <n>
  OFFER  | <trade-id> | from P<a> | gives | <unit|item|pts:qty> | wants | <...>
  ACCEPT | <trade-id> | P<b>
  TRADE  | <trade-id> | <a> | <b> | <legs...> | fee | <n>
  ```
  Ownership transfers are derived from TRADE rows only; a unit's SPAWN
  seat never changes (§6 no-ghost-data).
- Harness assertions: `chim_trade` — TRADE without a prior ACCEPT by the
  counterparty is refused; executed trade moves exactly the offered
  unit/points between derived holdings; `chim_income` — INCOME total =
  RULE base + territory rows for that turn, and replay never double-pays
  a turn (TURN row is the pay key).

## 4. Monsters

- Core loop: units gain XP from captures/skills, evolve at thresholds into
  stronger types, and un-deployed units wait on a BENCH that can be summoned
  instead of moving (draft §2 armies, §3 turn).
- Fun hook: Pokémon (type wheel + evolution) + Teamfight Tactics-lite
  (bench, star-up/evolve, board-vs-bench choice).
- OPs: `chim_xp_op` (append XP on CAPTURE/SKILL damage), `chim_evolve_op`
  (legal iff derived XP >= RULE threshold; emits EVOLVE, type key changes
  by derivation), `chim_summon_op` (bench->free tile, counts as the turn's
  move). RULE rows (TO-TEST proposal): `xp_capture=+2`, `xp_damage=+1/pt`,
  `evo_xp=6` (stage2), `evo2_xp=14` (stage3),
  `type_wheel: fire>leaf>water>fire x2.0 dmg, neutral x1.0` (full wheel is
  data), `bench_max=4`, `summon_cost=full turn`, evolved types use their
  own move/attack RULE rows (OD-3 shape §2).
- Ledger additions:
  ```
  XP     | <unit> | <source-row-ref> | +<n> | total | <n>
  EVOLVE | <unit> | <old-type> | <new-type> | xp_spent | <n>
  BENCH  | <unit> | P<n> | <slot>          (units not deployed at INIT)
  SUMMON | <unit> | <x>,<y> | from_bench_slot | <n>
  ```
- Harness assertions: `chim_monster_type` — fire attacker vs leaf defender
  derives damage x2.0, vs water x0.5 (sabotage: wheel row flipped -> fail);
  `chim_evolve` — EVOLVE below threshold refused, at threshold the derived
  type/move_points change and replay reproduces it; `chim_bench` —
  SUMMON onto occupied/wall tile refused, bench overflow refused.

## 5. Advance Wars — Capture the Base + Injury/Repair

- Core loop: move onto a base/HQ tile and CAPTURE it over repeated turns;
  damaged units retreat to owned bases to repair at a points cost; lose
  your HQ (or all bases+units) and you are OUT (draft §5 win shape).
- Fun hook: Advance Wars — capture-the-HQ pressure, front-line damage
  traded against repair downtime, base income.
- OPs: `chim_base_op` (base ownership derived, capture progress per unit),
  `chim_repair_op` (on friendly base, spends points, restores HP over
  turns — never instant-free). RULE rows (TO-TEST proposal):
  `base_capture_points=20` (unit capture strength = move onto base adds its
  `capture_pts` per turn finished on the base), `hq_capture_points=40`,
  `repair_hp_per_turn=+2`, `repair_cost=1pt/hp`, `base_income=+3/turn`
  (feeds §3 op if both modes on), `lose_hq=out`, `lose_all_bases_and_units=out`.
- Ledger additions:
  ```
  BASE   | <base-id> | <x>,<y> | <type:base|hq> | owner | P<n>|none   (INIT ext)
  BCAP   | <unit> | <base-id> | +<pts> | progress | <n>
  BTAKE  | <base-id> | P<n> | <turn>
  REPAIR | <unit> | <base-id> | +<hp> | -<pts> | hp_after | <n>
  ```
- Harness assertions: `chim_base` — a unit leaving the base stops progress
  accumulating (progress derives only from consecutive BCAP rows on-tile);
  `chim_repair` — REPAIR off a friendly base or without points refused;
  HP after = min(max, before+hp) and pts deducted exactly once.

## 6. CTF — Capture the Flag / Crystal

- Core loop: take the flag/crystal prop (§1 `!Crystal` candidate, OD-2/OD-8),
  carry it across the board while opponents hunt the carrier, score by
  bringing it home to your spawn/base tile.
- Fun hook: Capture the Flag (Halo/Quake CTF) — escort-the-carrier tension,
  interception > annihilation.
- OPs: `chim_flag_op` (pickup/drop/return legality, carrier derived),
  `chim_score_op` (delivery check, feeds `chim_win_op` score mode §5).
  RULE rows (TO-TEST proposal): `flag_tiles=1 per seat`,
  `carry_slowdown=-1 move_pt`, `carrier_capture_drop=1` (captured carrier
  drops flag on its tile), `score_per_delivery=1`, `win_score=3`,
  `flag_return_turns=3` (unpicked dropped flag returns home), flag tile =
  a `!Crystal`/`!Chest` spawn tile chosen at INIT (OD-2 pending).
- Ledger additions:
  ```
  FLAGINIT | P<n> | <x>,<y>
  PICKUP   | <unit> | P<n> | <x>,<y>
  DROP     | <unit> | <x>,<y> | <reason: capture|pass|death>
  RETURN   | P<n> | <x>,<y> | home|delivered
  SCORE    | P<n> | <turn> | total | <n>
  ```
- Harness assertions: `chim_ctf` — only the derived carrier can SCORE;
  delivery to the wrong home tile refused; carrier CAPTURE row forces a
  DROP row on the carrier's tile before any PICKUP by another unit.

## 7. Free-For-All (4 seats, last-standing variant)

- Core loop: draft §3 turns with no teams — every seat scores for its own
  captures/survival; first to the score cap wins, or last seat with units
  standing wins (draft §5 option 1 generalised).
- Fun hook: League of Legends free-for-all / Fortnite last-standing —
  unmanaged diplomacy: anyone can hit anyone, king-of-the-hill scoring.
- OPs: none new except `chim_score_op` (shared with §6) configured by RULE;
  `chim_win_op` gains a `win_mode` RULE branch. RULE rows (TO-TEST
  proposal): `win_mode=ffa_score|ffa_last|ffa_both`,
  `score_capture=+1`, `score_survival_per_round=+1`,
  `win_score=10`, `round_limit=40`, `tiebreak=most_captures_then_draw`.
- Ledger additions: reuse §6 `RESULT`, plus per-seat derived score is read
  from CAPTURE rows + `SCORE` rows if survival scoring is on:
  ```
  SCORE  | P<n> | <round> | <reason:capture|survival> | total | <n>
  ```
- Harness assertions: `chim_ffa` — scripted 4-seat scratch game reaches
  RESULT at exactly the first turn any seat's derived score >= win_score;
  eliminating the leader's last unit before the cap flips the winner;
  sabotage: counting a CAPTURE by a dead unit -> case fails.

## 8. Poker-style Heads-Up Wager (abstract points only)

- Core loop: 2 seats (or 2 of 4) ante points into a pot each round; play
  turns; a seat may FOLD (pass-and-lose-pot) or CALL/contest to the
  showdown — winner of the round takes the pot. Points only, no money.
- Fun hook: heads-up poker — bluff/pressure through the wager schedule
  (ante, raise-equivalent stakes, fold equity) on a tactics board.
- OPs: `chim_pot_op` (ante/stake/fold/payout rows; escrow derived),
  `chim_fold_op` (ends the round, pot to opponent). RULE rows (TO-TEST
  proposal): `ante=5pts/seat/round`, `stake_steps=[0,2,5,10]` (a seat may
  add a stake instead of a capture), `max_rounds=20`,
  `fold_loses_pot=1`, `showdown=last-standing-or-score-leader`,
  `start_stack=25pts`, `bust=stack<=0 loses match`. Every number TO-TEST.
- Ledger additions:
  ```
  ANTE   | P<n> | -<n> | pot | <n>
  STAKE  | P<n> | -<n> | pot | <n> | <step>
  FOLD   | P<n> | <turn> | pot_to | P<m>
  PAYOUT | P<n> | +<pot> | stack_after | <n>
  ```
- Harness assertions: `chim_pot` — pot arithmetic: sum(ANTE+STAKE) ==
  PAYOUT, and stacks+pot are conserved across every round (sabotage:
  pot double-payout -> conservation check fails); `chim_fold` — FOLD
  before any STAKE still pays the full pot to the opponent and ends the
  round (no further TURN rows for the folded seat are legal).

---

## Recommended build order — 3 slices

Slice 1 — Core + clock (modes 1, 7 skeleton): draft §8 steps 1-5 verbatim
(`chim_rules`, `chim_board_op`, `chim_move_op`, `chim_capture_op`,
`chim_win_op` last-standing), then `chim_clock_op`/`chim_flag_op` (§1) and
ffa scoring via `chim_score_op` (§7). Proves ledger replay (§8 `chim_ledger`)
before any economy exists. Harness: `chim_setup`, `chim_board`, `chim_move`,
`chim_capture`, `chim_ledger`, `chim_win`, `chim_clock`, `chim_ffa`.

Slice 2 — Armies depth (modes 2, 4, 5): `chim_skill_op`/`chim_effect_op`
(§2), `chim_xp_op`/`chim_evolve_op`/`chim_summon_op` (§4), `chim_base_op`/
`chim_repair_op` (§5). All read/write HP/MP/XP/base rows derived by replay.
Harness: `chim_skill`, `chim_monster_type`, `chim_evolve`, `chim_bench`,
`chim_base`, `chim_repair`. AI (§7 of draft) hooks in here against a stable
derived state.

Slice 3 — Interaction/economy + objectives (modes 3, 6, 8): `chim_income_op`/
`chim_trade_op` (§3), `chim_flag_op` (§6), `chim_pot_op`/`chim_fold_op` (§8),
`chim_elo_op` over RESULT rows (draft §7). Latest because trade/pot move
points between seats and need the derived-ownership rules from slices 1-2
proven first. Harness: `chim_trade`, `chim_income`, `chim_ctf`, `chim_pot`,
`chim_fold`. Web projection (draft §7/OD-13) only after slice 3 re-checks.

Shared ops across modes: `chim_board_op`, `chim_move_op`, `chim_capture_op`,
`chim_win_op` (all modes); `chim_score_op` (§6 CTF + §7 FFA, configured by
RULE `win_mode`); `chim_income_op` (§3 trade + §5 bases, income rows feed
both); `chim_effect_op` (§2 skills + §4 type-wheel damage + §5 repair HP);
ledger replay/`chim_ledger` derivation (§6 of draft, every mode).

Each mode stays one op per mechanic + one event page per verb + RULE rows
(D92, draft §9) — a mode is data (RULE `mode=` selection + rows) over the
shared ops, not new C in `game_core`. All values above remain TO-TEST
proposals until the owner confirms OD-3-class numbers per mode.
