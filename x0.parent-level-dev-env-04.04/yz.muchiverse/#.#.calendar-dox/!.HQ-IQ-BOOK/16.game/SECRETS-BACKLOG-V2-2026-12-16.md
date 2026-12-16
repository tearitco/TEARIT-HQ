# TSOTSSECRETS — built vs extract backlog v2 (scratch, read-only research)

Date: 2026-12-16. House: `44.xyz.01.00/@.apps/chimochio/`. Live repo untouched.
Owner directive (SAID, task brief 2026-12-16): "treat secrets like a bible" — every
TSOTSSECRETS mechanic should eventually exist; keep pushing.

Labels: **SAID** = owner words quoted in a source · **READ** = corpus JS or op C read
directly this session · **DOC** = digest/summary doc · **INFERRED/PROPOSED** = this doc's
extrapolation (never presented as source). Citations: E = extract
`!.HQ-IQ-BOOK/16.game/TSOTSSECRETS-DESIGN-EXTRACT-2026-12-15.md`, V = vision summary
2026-11-05 in same folder, C = `Tsots Classical Peices.js` (0003 corpus), P =
`PrototypePeice.js`, S = `Tsots Script calls.js`, O = `Tsots Online mode.js`,
GM = `TsotsGAMEMANAGERglobal.js`, LB = `TSOTSlobbys .js`, PL = `TsotsPhysicallite.js`
(all under `/tmp/opencode/chim-names/unzipped_TSOTS_SECRET/TSOTS SECRETS]0003[/SpiritPeaces…]/`).
Op citations are `@.apps/chimochio/ops/<file>:<line>` as read in headers/grep this session.

## 0. Corpus read this session (beyond the extract)

- O (`Tsots Online mode.js`, 464 lines) READ: per-player time bar, skipped on timeout,
  hour passes when all acted (`:48-51`); "2 turns per move… 15second per turn 30 second
  turns" (`:231`); lobby = poker-lobby style, max 10 in expanse territory (`:209-211`);
  pull-out counts as loss/rating like chess (`:266-268`).
- GM (`TsotsGAMEMANAGERglobal.js`) READ: online 1-8 per room, games begin/end hourly or
  all-day, not-in-warehouse destroyed at end (`:64-74`); spirit-owned pieces act only at
  "THE GLOBAL HOUR TURN" after round-robin (`:84-87`).
- LB (`TSOTSlobbys .js`) READ: classic lobby timed games 5/10/20/40 min, hour (`:24-28`);
  30s to move before hour-up counts as global hour (`:37-42`); chess ELO (`:32-33`).
- PL READ: 6 comment lines only — stripped Classical, "no smart computers", physical-retail
  model (`TsotsPhysicallite.js:1-7`). Nothing to build from it beyond a "lite" mode label.
- C READ spots: hidden range `rangeLim` + energy/knowledge (`:161-164`), night invisibility
  (`:233`), KO <10% / dead <0% + crime (`:300-301`), 1 turn=1 gamehour, 12h=1 day (`:346-351`),
  night tired 15% faster, bed sleep 4 turns (`:452-454`), jobs/waits (`:707-709`), banker
  interest/negative/failure (`:741-754`), crime per piece, lawyer seize, repeat escalation,
  self-defence none (`:824-827,:1024-1031`), shipment 1-3 turns + bank buys less
  (`:1132-1138`), gasoline per turn adjusts stock (`:1168-1169`), slots 0 Money/1 seed/2 food
  (`:1082-1087`), animate 1:plant…5:undead (`:52-62` per E; `:52-59` seen READ).
- P READ: `movecount`/`peicemovelimit=5` "will tie into energy and hunger var", increments,
  logs, moves anyway (`PrototypePeice.js:29-41`).
- S READ: commented `checkmoveRange()` with `peicemoveRange=4` (`Tsots Script calls.js:257-268`).

## 1. Op inventory — what already exists (`@.apps/chimochio/ops/*.c`, 29 ops)

| Op | One-line coverage (READ from header) |
|---|---|
| chim_act_op.c:1-9 | Validates defend/diplomacy only; appends nothing; diplo numbers from RULE row = EV58 -3/+2 (TO-TEST). |
| chim_ai3_op.c:1-10 | AI v3: derives legal ACTs, brain_op picks; relay protocol shared with v1. |
| chim_ai_op.c:1-8 | AI v1: drives human-equivalent relay keys (enter/arrows/space), never calls play_op. |
| chim_auto_op.c:1-6,97-103,138 | Auto-chess driver; max_turns+seed argv; 8 ACTs/turn cap; 400ms visual pacing sleep when env set. |
| chim_bank_op.c:1-21,126-128 | Banker/merchant presence gates + loan/repay/invest derivation; tax/loan-to-opponent/withdraw explicitly NOT MODELLED. |
| chim_board_op.c:1-5 | Prints assertable board counts (walls/events/seats/walkable). |
| chim_capture2_op.c:1-14,93,522 | Loyalty-or-damage capture validation; kill prints `crime=+1`; KO band noted. |
| chim_capture_op.c:1-9 | v1 adjacency capture validator (chess-like removal = GAME CONVENTION). |
| chim_chat_op.c:1-15 | Entity chat broker; replays ledger, hunger/thirst/fatigue + crop-ready speech edges. |
| chim_clock_op.c:1-7 | Derives per-seat chess-clock banks from CLOCK/TURN/MOVE/PASS rows. |
| chim_fsm_op.c:2-23,117 | Phase + 2-action budget (`ACTIONS_PER_TURN 2`); GAME_OVER only on RESULT row. |
| chim_life_op.c:1-12,28-36 | Sims needs: hunger/thirst/fatigue per own TURN, eat/drink/sleep heals; seat inventory. |
| chim_monster_op.c:2-20,393-397 | Evolve by XP threshold + unit_type/type_wheel lookup; caller appends EVOLVE. |
| chim_move_op.c:1-15,42-44,595-596 | Move vs move_points/range_lim + board VOID/WALLSLOT/WALL; cost = path steps. |
| chim_pieces_op.c:1-12 | Outside-game piece registry (pieces.pdl) gen/list/show/mod/apply. |
| chim_platform_op.c:1-8 | Front-door publisher + history archivist (modes/pieces/rules to gm feed). |
| chim_play_op.c:9-121 | Sole ledger writer: start/move/capture/skill/defend/diplo/chest/summon/lever/eat/drink/sleep/pass/resign. |
| chim_setup_op.c:1-12 | Verifies rules/modes rows present and sane; writes nothing. |
| chim_skill_op.c:1-18,68-77 | Skill cast vs cost_mp/cd/range/power/kind + optional lv= gate; MP only, no soul/crime/wait. |
| chim_soul_op.c:1-27,110-120 | Soul balance/charge/spend/revive + crime sum derivation; seize/escalation phase-2. |
| chim_stats_op.c:1-11 | Derive-only game/piece stats + html; level from XP rows (xp_op shape). |
| chim_summon_op.c:1-26 | Chest/summon/lever validation; nonzero summon_duration rejected in v1. |
| chim_trade_feed_op.c:1-15 | Trade-screen publisher to deskopoly feed; item legs inert in v1. |
| chim_trade_op.c:1-29,45-47 | Offer/accept/execute (unit/pts legs), trade_fee at execute; no merchant gate, items inert. |
| chim_train_op.c:1-17 | Outside-game dojo on its own train ledger; promote is human-reviewed hand-append. |
| chim_unit_at_op.c:1-8 | Binder: unit/seat derived at a board cell. |
| chim_win_op.c:1-8,37-47 | Winner = last seat standing (GAME CONVENTION); RESULT-row cross-check. |
| chim_xp_op.c:1-12 | XP/level derivation (RMMV curve); sources capture/skill/chest/harvest/summon. |
| chim_yield_op.c:1-18,51-53,64 | Plant/tend/harvest/build/pet; crop ready at plant_turn+grow_turns; PER-SEAT inventory. |

Live data rows (READ): `rules.pdl:58-59` bolt/mend, `:203-204` fire/heal lv-gated,
`:89-106` unit_type/type_wheel/evo, `:107-119` loyalty capture_max=1 + range_lim rows,
`:154` wheat crop grow_turns=2, `:160-178` chest/summon/fence, `:207-221` soul/crime_seize=50/
banker+merchant tokens/loans/diplo, `:223-229` sims needs. `modes.pdl:29-45,67-68` chess-style
MODE rows + auto rows; `:56-61` human_queue/elo OPP rows are labelled STUBS.

## 2. Coverage table — extract §1-7 vs built

BUILT = op validates/appends (via play_op) today. PARTIAL = derived/validated but a named
half is missing. NOT BUILT = no op/row found by grep this session.

### §1 Classical (E:9-63)
| Mechanic | Verdict | Evidence |
|---|---|---|
| 2 seats/4 quadrants, human/AI kinds, load SPAWN startPos | BUILT | play_op start (`chim_play_op.c:9-34`); modes players 2/4 (`modes.pdl:29-45`) |
| difficulty 1-100 stat ratchet (E:15-17) | PARTIAL | OPP cpu tiers 1-5 only (`modes.pdl:49-53`); no 1-100 ratchet row found |
| Roster pieces banker/merchant/lawyer/clown/clone/racecar/mech… (E:19-29) | PARTIAL | sheets are RMMV sprites (`rules.pdl:45-56`); banker/merchant are token substrings (`rules.pdl:215-216`), lawyer only a class label (`rules.pdl:192`) |
| Scalar rangeLim, hidden range (E:31-42, C:161-164,245-250) | PARTIAL | move_points + per-unit range_lim rows exist (`chim_move_op.c:42-44`; `rules.pdl:110-121`); range is shown/validated openly, energy/knowledge hiding NOT BUILT |
| Per-name ranges: human 3, merchant 1, racecar/airship 10 (E:34-38) | PARTIAL | range_lim 10/3/1 rows READ (`rules.pdl:110-121`); no merchant-1 row seen |
| checkmoveRange peicemoveRange=4 (E:38, S:257-268) | NOT BUILT | grep: no checkmove/peicemoveRange in ops |
| movecount/peicelimit=5 → energy+hunger (E:106-108, P:29-41) | NOT BUILT | grep: none in ops; hunger/fatigue counters exist but move cost is steps only (`chim_move_op.c:595-596`) |
| Vision/eyes, night hides non-adjacent (E:41-42, C:233) | NOT BUILT | no visibility derivation in ops (screen projection concern) |
| Menus Move/Attack/Defend (E:44-46) | PARTIAL | play verbs move/capture/defend exist; War Guns/Fly/Build menu extras NOT BUILT |
| preempt 50% negate adjacent (E:46-47, C:619-622) | NOT BUILT | act_op defend is absolute block until next TURN (header `chim_act_op.c:3-9`); no 50% roll |
| KO <10% HP revivable; dead ≤0% + crime (E:47-48, C:300-301) | PARTIAL | capture2 damage mode + `crime=+1` on kill (`chim_capture2_op.c:93,522`); soul revive exists; KO-band move refusal not verified in move_op |
| Loyalty capture ≤1; clone→clown <30% (E:48-50) | PARTIAL | loyalty capture BUILT (`capture_loyalty_max=1`, `rules.pdl:107-109`); clone→clown conversion NOT BUILT (header mention only, `chim_capture2_op.c:11`) |
| Banker dead ⇒ opponent takes all money/items (E:50-51) | NOT BUILT | win_op is last-seat-standing only (`chim_win_op.c:37-47`); no banker-death seizure |
| Chess clock start/stop on end turn, 1min-∞ (E:53-56) | BUILT | clock_op derivation + CLOCK row (`chim_clock_op.c:1-27`); modes banks 60s→∞ (`modes.pdl:29-45`) |
| 2 actions/turn; defend through enemy turn (E:55-59) | BUILT | fsm budget 2 (`chim_fsm_op.c:117`); defend expiry is capture2's (act header) |
| Rogue/clown free act 1/turn +crime (E:56, C:816-821) | NOT BUILT | no rogue-act derivation found |
| Day/night 1turn=1h, 12h vs 24h conflict, night tired +15% (E:56-58, C:233,346-354,452-454) | NOT BUILT | fatigue++ per own TURN flat (`chim_life_op.c:28-33,612`); no hour derivation |
| Win: king/queen and/or banker-death, unimplemented in source (E:61-63) | PARTIAL | ours: last_seat_standing invented+labelled (`chim_win_op.c:1-8`); king/queen/banker win NOT BUILT |

### §2 Story (E:65-83)
| Mechanic | Verdict | Evidence |
|---|---|---|
| 20-beat linear story, map1 payments (E:67-70) | NOT BUILT | tutorials exist (`tutorials.pdl` listed) but no story-beat op found |
| Halo Computer army storage/trade (E:70-72) | NOT BUILT | pieces_op is outside-game registry, not story army storage (`chim_pieces_op.c:1-12`) |
| Height level gates physical attacks (E:73-74) | NOT BUILT | move/capture are flat x,y (`chim_move_op.c:18`) |
| HP scaling glass-cannon (E:74-75) | PARTIAL | hp_max RULE rows flat 10 (`rules.pdl:63-85`); no story scaling |
| Inspiration-XP spirit skills (E:75-77) | PARTIAL | XP sources fixed set (`chim_xp_op.c:1-12`); talk/read/sketch sources NOT BUILT |
| Sketchbook money/turn economy (E:77-78) | NOT BUILT | chat/yield have no sketch verb |
| Trap capture, water diplomacy (E:78-79) | PARTIAL | loyalty capture stands in; trap/water verbs NOT BUILT |
| Post-game exponential AI scaling, unlocks (E:81-83) | NOT BUILT | no scaling/unlock op found |

### §3 Territory (E:85-100)
| Mechanic | Verdict | Evidence |
|---|---|---|
| Build empire, tile claim, buildings list (E:88-96) | PARTIAL | yield build wall/ladder/well only (`chim_yield_op.c:9-15`); barracks/courthouse/factory/bank-resident NOT BUILT |
| Banker/merchant must stay in building (E:95-96) | NOT BUILT | bank gates check token alive anywhere (`chim_bank_op.c:579-583`), not residence |
| Upkeep drains health/loyalty/hunger; zombie clowns (E:96-98) | PARTIAL | hunger drain BUILT (life_op); building upkeep drain NOT BUILT |
| Clone factory <50 produce (E:93-94) | NOT BUILT | summon is chest/name based (`chim_summon_op.c:21-26`) |
| terRank, base-raid loot transfer (E:98-100) | NOT BUILT | win_op has no territory rank/loot (READ header) |
| Pet care feed/clean/train (E:100) | BUILT | yield pet verb (`chim_yield_op.c:9-15`) |

### §4 PrototypePiece (E:102-113)
| Mechanic | Verdict | Evidence |
|---|---|---|
| movecount/peicelimit=5 (P:29-41) | NOT BUILT | as §1 above |
| animate plant/animal/human/spirit/undead (E:108-109, C:52-62) | PARTIAL | RULE unit_type exists but with fire/leaf… values (`rules.pdl:89-100`); no animate consumers in move/capture/skill (grep empty) |
| machine vehicle/robot/mech (E:109-110) | PARTIAL | Vehicle sheet only (`rules.pdl:56,100`); robot/mech types NOT BUILT |
| human brain stress/hunger, lyfebook inventory+wallet (E:109-110) | PARTIAL | hunger/fatigue BUILT (life_op); per-UNIT wallet/inventory NOT BUILT (seat inventory, `chim_yield_op.c:64`) |
| No MP; wait-time instead (E:110-111, C:707-709) | PARTIAL | MP+cd BUILT (`chim_skill_op.c:18`); wait-to-cast NOT BUILT |

### §5 GAMEVARIABLES (E:115-125)
| Mechanic | Verdict | Evidence |
|---|---|---|
| Integer vars, random/script ops, transfer/get-location | NOT BUILT (by design) | house ledger is authority; no var-store op — INFERRED correct omission, keep out |

### §6 Script calls (E:127-141)
| Mechanic | Verdict | Evidence |
|---|---|---|
| labia/carnival/mainstreet test calls; peiceChoices menu | NOT BUILT (debug only) | no equivalents needed; menu shape covered by play verbs |

### §7 Trade/skills/evolution/economy/multiplayer (E:143-173)
| Mechanic | Verdict | Evidence |
|---|---|---|
| Negotiation menu money/stock/loans/billing (E:145-146, C:397-403) | PARTIAL | trade offer/accept/execute + feed BUILT; stock/billing NOT BUILT |
| Pieces hold own money/items, pay own buys (E:146-147) | PARTIAL | pts are per-seat in trade holdings; per-piece wallet NOT BUILT (`chim_bank_op.c:127-128` says per-unit there) |
| Banker Get Loan/Repay/Invest/Loan-to-opponent, 15000 tax, holds items (E:147-149) | PARTIAL | loan/repay/invest BUILT; tax+loan-to+withdraw NOT MODELLED (`chim_bank_op.c:126-127`) |
| Interest by level, can go negative (E:148, C:741-754) | BUILT | derive() interest incl. negative pct (`chim_bank_op.c:42-46,332-348`) |
| Merchant dead ⇒ no buy/sell (E:148-149) | PARTIAL | gate op BUILT (`chim_bank_op.c:579-583`) but NOT wired into trade_op execute (grep: no merchant in trade_op) |
| AI buy-low/sell-high/get-loan (E:149-150, C:492) | PARTIAL | ai3 picks ACTs via brain (`chim_ai3_op.c:1-10`); finance verbs not in ACT candidates seen |
| Supply shipment 1-3 turns; bank buys cheaper as you sell more (E:150-151, C:1132-1138) | NOT BUILT | grep shipment/restock in ops = none |
| Gasoline per turn adjusts prices (E:150-151, C:1168-1169) | NOT BUILT | grep gasoline/stock in ops = none |
| Item slots 0 Money…8 Aibot (E:151-152, C:1082-1087+) | NOT BUILT | item legs inert (`chim_trade_op.c:45-47,396`); no slot taxonomy rows |
| Crime uncapped, lawyer seize, escalation, self-defence none (E:152-153, C:824-827,1024-1031) | PARTIAL | crime SUM derived (`chim_soul_op.c:110-115,603-606`); seize/escalation/self-defence application NOT BUILT |
| Jobs with levels, teacher/practice, slots limited (E:155-158) | PARTIAL | lv= gate + XP/LEVEL BUILT (`chim_skill_op.c:68-77`); job-slot limit + teach verb NOT BUILT |
| Job wait instead of MP, early/late/cancel scrap (E:158-159, C:707-709) | NOT BUILT | skill_op has cd-after-cast only; no wait/estimate/cancel |
| EV58 spells: soul-blast/fire/spirit/nothing/sword/defend/diplo (E:159-161) | PARTIAL | fire/diplo/defend covered; sword (1 soul,+10 crime) and nothing (must-charge) NOT BUILT as rows — only header text (`chim_soul_op.c:16-20`) |
| EV26: charge +1, revive opp 5, zombie 1, nun precautions free, nun bury next to Lucky +1 soul (E:161-162) | PARTIAL | charge/spend/revive BUILT (`chim_soul_op.c:117-120`); bury-next-to-Lucky is an unchecked caller-row suggestion (`chim_soul_op.c:151-152`) |
| Evolution 10%: bat→demonpyre, fairy→soul demon +1hp/attack (E:162-164) | PARTIAL | XP-threshold evo BUILT (`chim_monster_op.c:18,393-397`); 10% rolls + fairy hp NOT BUILT; no play evolve verb (play header `:9-121` READ) |
| Clown 1/10 summon rainbowdash (E:164) | NOT BUILT | summon needs named RULE row (`chim_summon_op.c:22-23`); no clown roll row |
| Alpha Sinder clown→soldier 1 turn; clone→clown <30% (E:164-165) | NOT BUILT | no conversion/timed-transform op |
| Seeds→tree 5 turns (E:165) | PARTIAL | crop grow_turns→yield item BUILT (`chim_yield_op.c:51-53,1003-1006`); transform into tree UNIT not built |
| Mutant wakes after 10 turns (E:171) | NOT BUILT | only range_lim row `sleeping_mutant_4mv` (`rules.pdl:119`); grep wake/asleep in ops = none |
| Local 1P/2P/AI-vs-AI (E:167) | BUILT | hotseat + auto modes (`modes.pdl:54-68`; auto_op) |
| Online per-player bar 15s/30s, timeout skip (E:168-169, O:231) | NOT BUILT | clock banks exist; no per-turn deadline/skip op; OPP human rows are stubs (`modes.pdl:56-61`) |
| Global-hour spirit pieces act after all (E:169, GM:84-87) | NOT BUILT | no global-hour phase in fsm/auto (READ headers) |
| Lobby round-robin (E:169-170, LB:37-42) | NOT BUILT | platform_op publishes menus only (`chim_platform_op.c:1-8`) |
| Resupply 1-3 turns timer (E:170-171) | NOT BUILT | as shipment above |

## 3. Ranked build backlog — next 12 items

Sizes S/M/L = op+play wiring+fixture scope (INFERRED). All row forms PROPOSED unless
marked READ-existing. Fixtures follow house shape: scratch rules.pdl prepending the new
RULE row (first-match-wins precedent, `chim_capture2_op.c:27-29` READ) + ledger variants.

### 1. Merchant-alive gate inside trade execution — S
Depends: nothing (token RULEs READ-existing `rules.pdl:215-216`; gate derivation READ
`chim_bank_op.c:579-583`). Add to `chim_trade_op` offer AND execute checks:
`REFUSE | NOMERCHANT` when no living merchant-token unit of the offering seat
(design: dead merchant ⇒ cannot buy/sell, E:148-149 DOC; which seat's merchant —
offerer vs either — is an OWNER decision, default offerer's).
Rows: none new. RULE: `RULE | merchant_token | <tok>` (existing).
Fixture: ledger_deadmerchant-style (pattern READ in tests/bank listing) × trade offer ok→
execute REFUSE NOMERCHANT; alive merchant ⇒ TRADED unchanged.

### 2. Banker completion: 15000 tax + loan-to-opponent + invest withdrawal — M
Depends: #1 token convention. All three are named NOT MODELLED (`chim_bank_op.c:126-127` READ).
Tax (E:147 DOC; amount READ in bank header): `RULE | banker_tax | 15000`;
ledger `TAX | <unit> | <amt> | turn=<counter>`; verb `tax <unit>` refused NOBANKER once
per counter per unit (derive from TAX rows). Loan-to-opponent: `loanto <unit> <opp-unit> <amt>`
→ `LOANTO | <lender> | <borrower> | <amt> | turn=<counter>`; borrower owes (extend derive()).
Invest withdrawal: `withdraw <unit> <amt>` → `WITHDRAW | <unit> <amt> | turn=<counter>`,
subtracts from the separate invest bucket (today REPAY never touches it,
`chim_bank_op.c:91-94` READ) — derive must net WITHDRAW against invest rows in order.
Fixture: balance before/after each; withdraw>invest ⇒ REFUSE NOINVEST; loan-to dead
borrower ⇒ DEAD.

### 3. Lawyer seize + escalation + self-defence — M
Depends: soul/crime derivation BUILT (READ `chim_soul_op.c:603-606`). Extend soul_op (or new
`chim_law_op` reusing its replay): `seize <lawyer-unit> <unit>` prints
`OK | <lawyer> seizes <unit> | pts=<crime_seize% of derived crime…>` — OWNER decision:
percent of *what* (points? seat pts? unit money?) — `crime_seize=50` row exists
(`rules.pdl:213`) but header calls it "percent a phase-2 lawyer verb would seize"
(`chim_soul_op.c:47-49` READ) without a base. Escalation: `SEIZE | <lawyer> | <unit> | <pts> | turn=<n>`
rows; n-th seize multiplier from `RULE | crime_escalate_pct | <n>` (PROPOSED).
Self-defence: CRIME rows with source `selfdefence` add 0 (source field READ-existing
form `CRIME | <unit> | <points> | <source>`, `chim_soul_op.c:68-70`).
Fixture: crime sum 100, seize 50% ⇒ 50 credited; second seize escalated; selfdefence kill ⇒ points unchanged.
Design source DOC: E:152-153; READ C:1024-1031 (repeat offenses escalate, self-defence none).

### 4. EV58 spell-economy completion: sword + Nothing must-charge + nun bury — M
Depends: skill_op optional-field precedent (lv= field 8, `chim_skill_op.c:68-77` READ) and
soul_op spend (READ `chim_soul_op.c:117-120`).
- Sword (E:160-161 DOC): `RULE | skill | sword | cost_mp=0 | cd=1 | range=1 | power=5 | kind=damage | soul=1 | crime=10`
  (PROPOSED trailing fields; absent = 0). Cast appends via play: `SKILL…` + `SOUL | <unit> | -1 | sword`
  (spend form) + `CRIME | <unit> | 10 | sword`. Refuse NOSOUL before NOMANA.
- Nothing blast must-charge (E:160 DOC): distinct from soul-charge banking. PROPOSED:
  `RULE | skill | nothing | … | wait=2`; first cast ⇒ `CASTSTART | <unit> | nothing | turn=<n>`,
  refused again with NOTREADY until owner-turn counter ≥ n+wait, then normal SKILL row;
  PASS by the unit before ready ⇒ charge scrapped (derive: CASTSTART with no CAST).
- Nun bury-next-to-Lucky (E:161-162 DOC): `bury <unit> <tx> <ty>` in soul_op checks nun-token
  unit adjacent to a Lucky-sheet unit; caller appends `SOUL | <unit> | 1 | bury-next-to-lucky`
  — this exact row is already named as unchecked suggestion (`chim_soul_op.c:151-152` READ),
  so this item only adds the check. Nun precautions free ⇒ no row (E DOC).
Fixture: sword with soul=0 REFUSE; nothing cast turn1 OK-START, turn2 REFUSE NOTREADY,
turn3 OK; bury adjacent vs 2-away.

### 5. Day/night: 1 turn = 1 hour, night fatigue — M
Depends: life_op fatigue replay (READ `chim_life_op.c:28-33`). Source conflict READ:
12h=day (C:346-351) vs Fastcount 24h (C:233) — OWNER picks via
`RULE | hours_per_day | 12|24` (PROPOSED). Derive `hour = (turn_counter mod (2*hours_per_day))`;
night = hour>=hours_per_day. Night fatigue: accumulate in tenths —
`RULE | night_fatigue_permille | 1150` (15% faster, C:452 READ) applied in life_op drain:
fatigue_tenths += 10 day / 11.5→ use integer permille accumulator, display divides by 10
(PROPOSED mechanics; chat_op bands must read the same derivation or stay cosmetic —
labelled split). Night hiding/vision gate: phase 2, screen-side (OWNER-scale, §4).
Fixture: 12h rule, turn 13 ⇒ night; fatigue after 10 night turns = day-10-turns +15% (rounded per rule).

### 6. Job waits: skill-by-wait at high level — M
Depends: #4 CASTSTART machinery ideally shared. Source READ C:707-709 (wait instead of MP,
estimated beforehand, early/late, cancel scraps). PROPOSED: optional `wait=` field on skill
RULE; effective wait derived: `wait_turns = base_wait + max(0, skill_lv - caster_lv)*wait_per_lv`
(RULEs `skill_wait_per_lv`), printed as `wait=<n>` in the OK line (the "estimate").
Cast ⇒ CASTSTART row; completion on/after counter+wait; cancel verb appends `CASTSCRAP`
(PROPOSED) — scrapped project loses nothing else. Early/late: completion allowed in
[ready, ready+late_window], after that REFUSE STALE (numbers OWNER).
Fixture: lv1 caster, lv5 skill ⇒ wait printed > lv5 caster's; cancel ⇒ re-cast fresh.

### 7. Roll-driven transforms: evolution 10% + clown 1/10 + loyalty conversions — M
Depends: monster_op evo derivation (READ `chim_monster_op.c:18,373-397`) + summon_op.
Missing piece is play wiring + rolls (play has no evolve verb, READ header `:9-121`).
PROPOSED deterministic roll: `roll_permille = splitmix64(seed_from_INIT, turn_counter, unit_idx) % 1000`
(house seed precedent in auto_op `:66-68` READ) — never stored, derived identically by all ops.
Rows: `RULE | evo | <from> | <to> | <xp> | chance=<permille>` (trailing optional, legacy = always).
Triggers (OWNER picks per row): on MOVE and/or on attack-that-hits.
 bat→demonpyre 100‰×10% , fairy→soul-demon +`EFFECT | <u> | fairy_evo | 1 | 0 | none | 0` on attacking (E:162-164 DOC).
Clown: `RULE | summon_chance | clown | rainbowdash | 100` (1/10, E:164 DOC) checked in
summon_op when actor sheet/token matches; success uses existing SUMMON row form.
Conversions: clone loyalty<30% ⇒ clown (C:983-987 READ), Alpha Sinder clown→soldier 1 turn
(E:164-165 DOC) as timed EVOLVE with expiry counter (depends on #8 timed mechanism).
Fixture: seeded ledger where roll known hit/miss both asserted; XP evo legacy row still passes.

### 8. Timed unit transforms: seeds→tree (5 turns) + sleeping mutant wakes (10 turns) — S/M
Depends: yield crop timing (READ `chim_yield_op.c:51-53,1003-1006`: ready iff
counter ≥ plant_turn+grow_turns) — yield covers *timing*, not *transformation*.
- Seeds→tree: `RULE | crop | seed | grow_turns=5 | yield_item=none | yield_qty=0 | becomes=tree`
  (PROPOSED trailing field; yield_qty=0 currently malformed — `yield_qty<=0` bad row READ
  `chim_yield_op.c:732` — so this needs a schema decision). On ready, caller appends
  `SPAWN`/`EVOLVE` row seed→tree (monster_op EVOLVE form READ `chim_monster_op.c:32`).
- Mutant: `RULE | wake_turns | sleeping_mutant | 10` (PROPOSED); unit derived ASLEEP while
  counter < spawn_turn+10; move_op/capture2 refuse `REFUSE | ASLEEP` (extending existing
  DEAD-first refusal order). Spawn turn derived from SPAWN row position in ledger
  (precedent: plant_turn stored on FARM row, `chim_yield_op.c:114` READ).
Fixture: plant turn n, harvest refused NOTREADY until n+5; mutant move refused turn n+9, ok n+10.

### 9. Item slots 0-8 + per-unit wallet/inventory — L
Depends: #2 wallets decision. Source DOC E:151-152 (0 Money,1 seed,2 food,3 ?,4 blood,
5 building,6 electrical,7 Computer/Lyfebook,8 Aibot — middle slots partly unread in C this
session; C:1082-1087 READ covers 0-2 only). Today: seat inventory (`chim_yield_op.c:64` READ)
and inert trade item legs (`chim_trade_op.c:45-47,396` READ).
PROPOSED: `RULE | slot | <n> | <name> | <per_unit|per_seat>` for 0..8; per-unit rows
`ITEM | <unit> | <slot> | <item> | <qty_delta>` derived alongside seat HARVEST/EAT.
Wallet = slot0 per unit (resolves bank_op per-unit note `chim_bank_op.c:127-128` READ vs
trade per-seat pts — OWNER decision which authority wins; PROPOSED: unit wallet rows,
seat pts = sum, old ledgers still replay).
Fixture: harvest⇒unit slot2 +1; trade item leg moves qty (no longer inert); slot>8 row = exit2.

### 10. Supply shipment 1-3 turns + stock prices + gasoline per turn — L
Depends: #9 (items must exist to ship). Sources READ C:1132-1138 (resupply 1-3 turns by
delivery paid; bank buys less the more you sell), C:1168-1169 (gasoline per turn, prices adjust).
PROPOSED rows: `SHIP | <seat> | <item> | <qty> | arrives_turn=<n>` appended at order,
derived-credited when counter ≥ arrives (same pattern as crops); `RULE | ship_delay | <min> | <max>`
player picks delay ≤3 (pay more = sooner, OWNER numbers).
Prices: derive-only op extension (trade_feed or new `chim_price_op`):
`price(item,turn) = base(RULE) * f(gas_supplied_turn, sold_to_bank_cumulative)` — f is
OWNER-tuned RULE permilles (`RULE | price | <item> | base=<n> | gas_permille=<n> | decay_permille=<n>` PROPOSED).
Gas: `GAS | <seat> | <qty> | turn=<n>` income row auto-modelled by play pass drain (precedent:
life drain patch `chim_play_op.c:108` READ).
Fixture: ship arrives n+2 not n+1; price drops after repeated sells; gas row raises price next turn.

### 11. Online / global-hour spirit pieces / lobby — L, DESIGN-ONLY first
Depends: #5 hour derivation (global hour = the turn counter's hour). Sources READ:
GM:84-87 (spirit pieces only at GLOBAL HOUR TURN), O:48-51 (time bar, skip, hour passes),
O:231 (15s/30s), LB:24-28+37-42 (timed lobby games, 30s global hour), PL (lite mode).
Built today: clocks (banks, not per-turn deadlines), OPP human rows are stubs
(`modes.pdl:56-61` READ). PROPOSED design (no code yet): `SPIRIT` ownership derivation —
units spawned by seat kind=spirit act only in a global phase appended by play_op `hour` verb
after every seat has TURNed/PASSed; per-turn deadline = MODE-row field (see §4) enforced by
clock_op derive (flag/SKIP row), never wall-clock sleeps in ops. Lobby = platform feed rows
over existing SEAT/SPAWN (round-robin order = entry order, GM:78-80 READ).
Deliverable for this item: design doc + fixture sketches only; networking itself OUT (INFERRED house rule: harness must not touch network — V/COMPANION precedent DOC).

### 12. Movement/energy/type substrate: peicemoveRange=4, movecount limit 5, animate types — M
Depends: #5 fatigue tenths (energy). Sources: S:257-268 (`peicemoveRange=4` READ),
P:29-41 (movecount≥5 logs, moves anyway READ), E:108-110 DOC (animate/machine types),
C:52-62 (animate list READ partially).
- `RULE | check_range | <unit-or-all> | 4` PROPOSED default-from-S; move_op already has
  range_lim per unit (`chim_move_op.c:42-44` READ) — this item makes 4 the named default
  and adds the hidden-range display mode as OWNER option (C:161-164 READ: mysterious =
  energy+knowledge; PROPOSED: displayed range = derived from fatigue band, true range stays RULE).
- Energy/hunger tie (P:30 READ): PROPOSED `RULE | move_energy | per_step`… concretely:
  effective move_points -= fatigue_band (0/1/2 from life_op bands READ `chim_life_op.c:69-72`)
  and movecount row `MOVECT | <unit> | <n>` derived per turn; at ≥5 (`RULE | peice_limit | 5`)
  unit refuses further MOVE with `REFUSE | SPENT` until sleep/eat resets — stricter than P
  (which moved anyway); OWNER decides log-only vs refuse.
- Animate consumers: RULEs `RULE | animate | <sheet> | plant|animal|human|spirit|undead` and
  `RULE | machine | <sheet> | vehicle|robot|mech` (PROPOSED; unit_type fire/leaf rows stay
  for type_wheel). Consumers to propose per type (OWNER picks): plant=rooted (move refused),
  undead=immune to morale/diplo delta, spirit=acts in global hour (#11) + ignores WALLSLOT,
  machine=needs slot6 fuel (#9/#10), vehicle=driver-swap hide (E:24-25 DOC, race car).
Fixture: tired unit effective range shrinks by band; plant move REFUSE ROOTED; spirit move
onto wallslot OK where human REFUSE WALLSLOT.

## 4. Pace spectrum — one game, chess-to-FPS paces

Owner frame (SAID, task brief): competitive like chess/poker/monopoly, but paces like
civ/FPS all at once. Source timers (DOC/READ): chess clocks 1min–∞ (E:16-17 DOC),
lobby timed games 5/10/20/40/60 min (LB:24-28 READ), online turns 15s/30s (O:231 READ),
1 turn = 1 hour (E:56-57 DOC, C:346-351 READ), job waits (C:707-709 READ), resupply 1-3 turns.
Vision adds: timed classic 5-60min + ELO (V:25 DOC); hour passes when all moved (V:24 DOC).

Existing substrate (READ): MODE rows already carry bank/increment/players/win_kind
(`modes.pdl:6,29-45,67-68`); auto_op has ACTS_PER_TURN=8 (`chim_auto_op.c:138`) and a
400ms visual sleep knob (`:97-103`); play rows carry t_ms (clock_op `:1-7`).

PROPOSED mode families (new MODE rows, same 7-field form; win_kind values beyond the two
in modes.pdl:13-14 are PROPOSED):
| Family | MODE id (PROPOSED) | Bank/inc | Players | Pace knobs (PROPOSED) | Win kind |
|---|---|---|---|---|---|
| Bullet duel | reuse `bullet_1_0` (BUILT row) | 60/0 | 2 | acts/turn=2 (fsm), visual 0ms | last_seat_standing (BUILT win) |
| Online turn-15 | `online_15s` | -1 (no bank; per-turn deadline 15s instead) | 2/4 | deadline enforced by clock derive; timeout=SKIP (O:48-51 READ) | last_seat_standing |
| Online turn-30 | `online_30s` | -1, 30s deadline | 2/4 | as above | last_seat_standing |
| Civ hour | `civ_hour` | -1 | 2-4 | 1 turn=1h (#5), global-hour phase (#11), job waits on | banker_death_or_economic (PROPOSED, E:61-63 DOC hint, never coded in source) |
| FPS-ish auto | reuse `auto_bullet_1_0` (BUILT row) | 60/0 | 2 | ACTS_PER_TURN raised via new RULE `acts_per_turn` (PROPOSED, default 8 READ), visual_ms RULE (default 400 READ) | last_seat_standing |
| Friendly sandbox | reuse `friendly_none` (BUILT row) | -1 | 4 | no clock, territory/yield focus | objective_hold (row exists `modes.pdl:41`; win_op implementation NOT BUILT) |

Auto_op pace knobs (PROPOSED, backward-compatible): optional trailing RULEs read by
auto_op instead of recompiled constants —
`RULE | acts_per_turn | <n>` (supersedes `#define ACTS_PER_TURN 8`, `chim_auto_op.c:138` READ)
and `RULE | visual_ms | <n>` (supersedes fixed 400ms sleep `:97-103` READ); absent ⇒ today's values.
Chess-clock flag-fall is already a RULE (`flag_fall | lose_seat`, `rules.pdl:16` READ);
online-deadline modes need the parallel `RULE | turn_deadline | <s>` (PROPOSED) derived by
clock_op from t_ms rows — t_ms already rides TURN/MOVE/PASS (`chim_clock_op.c:1-7` READ).

OWNER-scale decisions (labelled, not proposed-as-fact): 12h vs 24h day (#5); which seat's
merchant gates trade (#1); crime_seize percent base (#3); log-only vs refuse at peice_limit (#12);
whether per-turn deadlines exist at all outside online modes (bullet rows suggest bank-only).

## 5. What "done" would look like

Every §2 row above flips to BUILT with a harness case beside it (house standard: verdict in
DOC §2 is a claim until a case name backs it). Order above is dependency-first: gates (#1-2)
and crime (#3) before spells (#4), hour substrate (#5) before global-hour online (#11),
items (#9) before shipment/prices (#10), transforms (#7-8) anywhere after #4's cast rows.
Nothing in this doc was implemented; scratch only.
