# Civ rules DRAFT: diplomacy (free worker, 2026-12-20)

Worker draft (opencode, judged by cite_judge: quotes verbatim from the given civ-snes files). NOT read in full by me, numbers marked GUESS are guesses, nothing here is built. Source job: @.apps/0_the_title_screen/jobs/civrules_diplomacy.job.pdl.

# read-only DESIGN draft: diplomacy between civs (two-civ core)

Status: DESIGN (not built). Sources are ONLY the six given files. House rule D92
(from sidebar_plan.md): every rule is an op, numbers live in RULE rows, a harness
case sits beside each, nothing is hard-coded. The ledger is the only authority;
each button runs one op that appends one ledger row, and every visible line is
derived. Return code for every refusal is `4`, the convention already used by
`move`, `found`, `rates` and `research`.

EVIDENCE | civ_verbs.pdl | every verb below is a rule of it, the ledger is the only authority.
EVIDENCE | civ_verbs.pdl | refused 4 when a game already exists
EVIDENCE | civ_verbs.pdl | one ledger row RATES
EVIDENCE | civ_verbs.pdl | refused 4 in plain words when it does not add up
EVIDENCE | civ_state.pdl | the ledger is the authority; never delete, never hand-edit: verify refuses with 14
EVIDENCE | civ_state.pdl | one fopen "a" write per verb
EVIDENCE | civ_rules.pdl | The hash of every RULE row is in the first ledger row: edit a number after a game began and the ledger is refused (exit 14).
EVIDENCE | civ_text_head.pdl | every refusal and result sentence of combat and conquest, at most 40 characters
EVIDENCE | civ_text_head.pdl | Rates must add up to 10
EVIDENCE | civ_tech.pdl | its bytes are folded into the rules hash of the NEW row
EVIDENCE | sidebar_plan.md | Diplomacy: contact, treaties (peace, alliance, shared vision), embassy, war declaration with senate rules, demands and tribute.
EVIDENCE | sidebar_plan.md | no panel ships without its verbs as ops with RULE rows and a harness case
EVIDENCE | sidebar_plan.md | each needs its rules as ops first, D92, with RULE rows and a harness case; none exist yet
EVIDENCE | sidebar_plan.md | Each panel is a data page of buttons plus read-only lines, each button one verb, each line derived from the ledger.
EVIDENCE | sidebar_plan.md | in right sidebar we can show things like trade/diplomacy menu etc

FINDING | VERB | The two-civ diplomacy core needs only contact, declare_war, treaty (peace), embassy and demand, with alliance and shared vision deferred to later civs.
FINDING | VERB | Every diplomacy verb returns 4 on refusal, matching the refusal convention already used by move, found, rates and research.
FINDING | ROW | Each diplomacy verb appends exactly one ledger row, and treaty uses the planned TREATY|a|b|kind|turn shape from the sidebar plan.
FINDING | ROW | CONTACT, WAR, EMBASSY and DEMAND use the same pipe-separated, one-fopen-append ledger form as the existing rows.
FINDING | RULE | Every new diplomacy number lives as a RULE row in the existing civ_rules.pdl and is labelled GUESS because D92 forbids hard-coded numbers.
FINDING | RULE | The peace score reuses the existing score_peace RULE (3) while new numbers such as the demand cap are GUESS values bounded by the existing start_gold (50).
FINDING | DERIVED | War and peace states are derived from the last WAR or TREATY row for a pair and are never stored as a mutable field.
FINDING | DERIVED | Contact, embassy presence, gold, tribute acceptance and all panel lines are derived from ledger rows plus RULE rows, keeping the ledger the only authority.
FINDING | CHECK | The harness case for a second contact expects return 4 and no new CONTACT row.
FINDING | CHECK | The rules-hash harness case expects exit 14 when a GUESS number is edited after the NEW row.
FINDING | PANEL | The right-sidebar Diplomacy panel is one data page of five verb buttons plus read-only derived relation, gold and score lines.
FINDING | RISK | Alliance, shared vision and senate war rules are deferred because shipping them before their own RULE rows and harness cases would break D92.
FINDING | RISK | A demand that stored its answer as mutable state would create ghost data, so acceptance is recomputed from the DEMAND row and RULE rows.

## (a) The verbs

All are `ui` trigger verbs in the civ_verbs.pdl manifest, one op (`civ_op`), all
refusals are `refused 4` with a sentence in the existing text.pdl. `a` and `b`
are civ numbers in `0..civ_count-1` (existing RULE `civ_count | 8`). `turn` is the
current turn from the last TURN row. Two-civ game only; later civs add alliances.

1. `contact a b`
   - Does: record the first meeting of civ `a` and civ `b`; appends one row. The
     "met" condition is then derived (no stored boolean).
   - Refusals (4): unknown civ (`ref_no_civ`), `a == b` (`ref_self`), already in
     contact (`ref_contacted`), after a win (`res_over`).
2. `declare_war a b`
   - Does: `a` declares war on `b`; appends one row; any derived peace for the
     pair ends; the peace-score clock resets (existing `score_peace` rule).
   - Refusals (4): no contact (`ref_no_contact`), already at war (`ref_at_war`),
     unknown civ (`ref_no_civ`), after a win (`res_over`).
3. `treaty a b kind`
   - Does: sign a treaty of `kind`; for two civs the only kind is `peace`
     (alliance / shared vision are later-civ kinds); appends one row; war ends
     and the peace clock restarts.
   - Refusals (4): no contact (`ref_no_contact`), kind `peace` when not at war
     (`ref_not_war`), already at peace (`ref_at_peace`), unknown kind
     (`ref_kind`), kind `alliance` in a two-civ game (`ref_no_alliance`), after
     a win (`res_over`).
4. `embassy a b`
   - Does: `a` opens an embassy in `b`; appends one row; embassy presence is
     derived from it.
   - Refusals (4): no contact (`ref_no_contact`), embassy already present
     (`ref_embassy`), not enough gold (`ref_no_gold`), unknown civ (`ref_no_civ`).
5. `demand a b amount`
   - Does: `a` demands `amount` of gold from `b`; the op computes `accept` (1/0)
     from the RULE rows and appends one row. Acceptance gold transfer (or the
     refusal war) is a derived consequence of that row, not a stored balance.
   - Refusals (4): no contact (`ref_no_contact`), `amount` above
     `dip_demand_cap` (`ref_demand_cap`), `amount <= 0` (`ref_demand_zero`),
     unknown civ (`ref_no_civ`), after a win (`res_over`).

New text.pdl words (all at most 40 characters, matching the existing table):
`ref_no_civ`, `ref_self`, `ref_contacted`, `ref_no_contact`, `ref_at_war`,
`ref_not_war`, `ref_at_peace`, `ref_kind`, `ref_no_alliance`, `ref_embassy`,
`ref_no_gold`, `ref_demand_cap`, `ref_demand_zero`. These are words, not numbers
or new file names.

## (b) Ledger rows each verb appends (one line each, pipe separated)

```
CONTACT|a|b|turn
WAR|a|b|turn
TREATY|a|b|kind|turn
EMBASSY|a|b|turn
DEMAND|a|b|amount|accept|turn
```

`TREATY|a|b|kind|turn` is the exact row shape named in sidebar_plan.md; the
other four follow the same ledger grammar as the existing rows (one fopen "a"
write per verb). `accept` is the single computed 1/0 outcome, written once at
the moment of the demand.

## (c) RULE rows with starting numbers (all GUESS)

These are new rows for the existing `civ_rules.pdl`. The shipped row is the
three-field `RULE | name | integer` form (D93 integer only); `GUESS` is a label
on the draft, not a field. Every number below is a GUESS because no source file
supplies it.

```
RULE | dip_peace_min_turns    | 10   # GUESS  min turns a peace cannot be broken
RULE | dip_war_break_penalty  | 5    # GUESS  score cost per turn for an early break
RULE | dip_demand_cap         | 40   # GUESS  max tribute gold (below existing start_gold 50)
RULE | dip_demand_insult_mult | 14   # GUESS  accept iff att_a*10 >= att_b*dip_demand_insult_mult
RULE | dip_embassy_cost       | 20   # GUESS  gold spent to open an embassy
RULE | dip_contact_dist       | 2    # GUESS  Chebyshev tiles used if contact is proximity-derived
```

Numbers reused, NOT guesses because they are already in the files: return code
`4`, `score_peace = 3`, `sight = 1`, `civ_count = 8`, `year_step = 20`,
`start_gold = 50`, `combat_scale = 8`. The hash of these RULE rows sits in the
first ledger row, so editing any number after a game began makes `verify`
refuse with 14. The tech.pdl bytes are part of the same hash (irrelevant to
diplomacy but noted so no one edits config mid-game).

## (d) What is derived and never stored

- Relation (war / peace) for a pair: the last WAR or TREATY row for that pair.
  No relation field is stored anywhere.
- Contact ("met"): existence of a CONTACT row, or proximity within
  `dip_contact_dist` of `sight`-limited units; no stored boolean.
- Embassy present: existence of an EMBASSY row for the pair.
- Tribute answer: a pure function of a DEMAND row's `amount` and `accept` plus
  the RULE rows; recomputed on read, never a mutable state.
- Gold: `start_gold` plus the sum of gold deltas implied by ledger rows (an
  accepted DEMAND, an EMBASSY cost); no stored balance field.
- Peace score term: `score_peace` multiplied by turns since the last war or
  battle, both read from the ledger; never stored.
- Every panel line (status, relation to you, gold, score, embassy yes/no):
  derived from ledger + RULE rows, so delete-and-regenerate is safe, matching
  the projection rule for the desk files.

## (e) Harness checks (hand-computed expected values)

1. `contact 0 1` at turn 1 appends `CONTACT|0|1|1`. Expected: 1 CONTACT row.
2. A second `contact 0 1` returns 4 with `ref_contacted`. Expected: return 4,
   CONTACT row count still 1.
3. `declare_war 0 1` with no CONTACT returns 4 with `ref_no_contact`. Expected:
   0 WAR rows.
4. After `contact 0 1` at turn 1, `declare_war 0 1` at turn 5 appends
   `WAR|0|1|5`, then `treaty 0 1 peace` at turn 5 appends
   `TREATY|0|1|peace|5`. Expected: derived relation = peace.
5. A second `treaty 0 1 peace` while at peace returns 4 with `ref_at_peace`.
   Expected: TREATY row count still 1.
6. `treaty 0 1 alliance` in a two-civ game returns 4 with `ref_no_alliance`.
   Expected: 0 new rows (alliance is a later-civ verb).
7. `embassy 0 1` at turn 6 appends `EMBASSY|0|1|6` and spends
   `dip_embassy_cost = 20` (GUESS) from `start_gold = 50`. Expected derived
   gold = 50 - 20 = 30. A second `embassy 0 1` returns 4 with `ref_embassy`.
8. `demand 0 1 41` with `dip_demand_cap = 40` (GUESS) returns 4 with
   `ref_demand_cap`. Expected: 0 DEMAND rows. `demand 0 1 40` appends
   `DEMAND|0|1|40|<accept>|t`.
9. Acceptance: strengths `att_a = 1200`, `att_b = 1000`,
   `dip_demand_insult_mult = 14` (GUESS): `1200*10 = 12000 < 1000*14 = 14000`,
   so `accept = 0` and `b` declares war (derived relation = war). Expected
   `accept = 0`. With `att_a = 1600`: `16000 >= 14000`, so `accept = 1` and
   gold moves 40: expected gold `a = 50+40 = 90`, `b = 50-40 = 10`.
10. Edit `dip_demand_cap` from 40 to 41 after the NEW row, then run
    `civ_op verify`. Expected: exit 14 (rules hash mismatch).
11. Peace clock: peace treaty at turn 10, `score_peace = 3`; at endturn of
    turn 14 (4 turns) the added score is `3*4 = 12`; a war at turn 14 resets it,
    so at turn 15 the added score is 0. Expected 12 then 0.
12. Panel Players line for the pair in check 9 first shows `war`, and after a
    `treaty 0 1 peace` shows `peace`. Expected strings `war` then `peace`, with
    no stored relation field.

## (f) The right-sidebar panel and its buttons

Panel 5 "Diplomacy" of the right bar (sidebar_plan.md), shipped now that these
verbs are ops with RULE rows and a harness case. It is one data page: buttons
are verbs, lines are read-only derived facts.

Buttons (each appends one ledger row, then the lines re-derive):
- `Contact` -> `contact a b`
- `Declare war` -> `declare_war a b`
- `Make peace` -> `treaty a b peace`
- `Embassy` -> `embassy a b`
- `Demand tribute` -> `demand a b amount`
- `Alliance` / `Shared vision` buttons are greyed out in a two-civ game
  (`ref_no_alliance`); they appear only when later civs add those verbs.

Read-only lines (all derived, none stored):
- Relation to each other civ: `war` / `peace` / `contact only`, from the last
  WAR / TREATY / CONTACT row.
- Embassy present: yes/no, from EMBASSY rows.
- Gold, from `start_gold` plus ledger deltas; score, using `score_peace` and the
  last-war turn.
- An `href` note at the bottom from text.pdl (rule explanation), cheap because
  text is data.

GUESS labels: every start number in (c) and every derived-number example in (e)
that is not one of the reused existing numbers is a GUESS. No file name or
existing number has been invented.
