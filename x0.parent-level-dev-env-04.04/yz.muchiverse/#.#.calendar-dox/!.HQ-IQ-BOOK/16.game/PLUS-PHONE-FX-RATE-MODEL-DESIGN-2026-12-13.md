# +fx: a rate model that moves (DESIGN ONLY, 2026-12-13, claude)

**Status: design only. Nothing here is built.** Your notes put this after the pair page is right (the owner's order). The pair page and the buy are built and live-checked (`PLUS-PHONE-FX-APP-DESIGN-2026-12-11.md`, sections 7 and the live notes).

## 1. The problem
Rates are fixed placeholders in `data/fx.pdl` (EURUSD mid 1.10000, spread 0.00020, and so on). The app needs rates that move over time, but:
- every reader of a pair page must see the same rate at the same moment (a page you photograph must match what another reader sees);
- a trade must replay to the same money: `TRADE` rows already store the rate used (5 decimals), so replay does not need the rate series;
- no state file of rates (that would be ghost data: `NO-GHOST-DATA-THE-LEDGER-IS-THE-AUTHORITY-2026-11-07.md`).

## 2. Options (the design-choice test)
- **A. Stored rate rows.** A tick verb writes `RATE|ts|PAIR|mid` rows to the ledger. Authority is the ledger; but it needs a clock trigger, and the ledger grows every tick.
- **B. Derived series (recommended).** The rate at time `t` is a pure function of two things already in the ledger: a seed row written at OPEN, and the OPEN time. Nothing is stored per tick. Same inputs, same rate, on any machine and any reader.
- **C. Random number at each view.** Rejected: not reproducible, so a photograph, a replay and a trade can disagree.

**Recommend B.** Deciding reason: one authority (the ledger holds the seed and the open time), no state file, the same answer for every reader, and it is testable with the `FX_NOW` clock override the op already has. It is also the natural input for the later sim (`wsr_preferred`), because it is a pure function.

## 3. The rule (what would be built)
- **Seed:** one `SEED|ts|<n>` row written at OPEN (one per instance). It is data, written once.
- **Bucket:** `k = floor((now - OPEN_ts) / BUCKET_SEC)`. `BUCKET_SEC` is a `RULE` row in data (value is an owner decision, see section 5).
- **Step:** an integer hash `h = mix64(seed, pair_index, k)` mapped to a step in `[-MAX_STEP, +MAX_STEP]`, in integer units of 0.00001 (one pip is 0.00010). Integers only, so every machine gets the same result (no float drift).
- **Rate:** `mid(k) = mid_0 + sum of steps 1..k`, clamped to `[mid_0 - BAND, mid_0 + BAND]` (BAND is a `RULE` row). The spread from the data is applied on top, unchanged.
- **Replay:** each `TRADE` row's stored rate must equal the derived rate at its timestamp. A mismatch means the row or the seed was changed by hand.
- **Cost:** `k` steps per read; k is small if buckets are long. A cumulative table can be computed once per read, with no file written.

## 4. Harness cases (to write when built)
1. **Determinism:** the same seed and clock give the same rate on two runs (`FX_NOW` fixed).
2. **Replay:** every `TRADE` row's rate equals the derived rate at its timestamp, in a fixture ledger with many trades.
3. **Bounds:** over N buckets, no single step exceeds `MAX_STEP` and the rate stays inside the band.
4. **No state file:** an audit finds no rate file in the instance (only the ledger and the config).
5. **Negative control:** a sabotaged hash (the same step every time) must make cases 1 and 3 fail, as the rounding control did for the buy.

## 5. Owner decisions (not made here)
- **Bucket length** (how often the rate can move: per minute, per hour, per day).
- **Step size and band** per pair (how much a pair can move, and how far from its start).
- **One market or one per phone:** if every phone sees the same rates, the seed is one shared value (that touches the trunk-and-branch shared-data rule, `TRUNK-AND-BRANCH-SHARED-DATA-STANDARD-2026-11-16.md`); if each phone has its own market, the seed stays per instance (the simplest, and what this design assumes).
- **Mean reversion or pure walk:** whether rates drift back toward the start mid, or wander freely inside the band.

## 6. Phases (once the owner decides section 5)
1. Pure function + the five harness cases above, scratch only (no change to the pair page).
2. Wire the derived rate into the pair page and the buy; write the seed at OPEN (a new ledger row kind, so old ledgers replay with no seed as "fixed rates").
3. Owner review of the parameters, then a live check on phone 2 (photos, and a replay check of the ledger).

## 7. What this design does NOT do
- No charts, orders, limits, margin or fees (section 6 of the fx design doc).
- No economy or sim (`wsr_preferred`); this is only the rate input for it.
- No change to the existing two test trades (they keep their stored fixed rates, as history).

## 8. Owner direction (2026-12-14): rates cycle, like real markets over about seven years
**Direction, in the owner's words:** "rates should be cyclical like irl over 7 years or w/e." This answers part of section 5 (the shape): a cycle around the start mid, not a plain random walk. Still open: the amplitude per pair, the exact period, and whether the cycle is anchored per player or to the calendar (section 9).

**Proposed model (integer only, so every machine gets the same rate):**
- **Cycle:** a triangle wave with period `P` (2557 days, about seven years), amplitude `A` per pair (proposal: plus or minus 10% of the mid for EURUSD). A triangle wave is used instead of a sine on purpose: it needs no floating point, so the value is the same on every machine.
- **Noise:** a small integer term per 30-day bucket, from the hash of the instance seed and the bucket number (proposal: plus or minus 0.0015 on EURUSD). It stops the cycle from being a perfect, learnable curve.
- **Phase:** a per-instance offset from the seed, so two players do not start at the same point of the cycle (or the start mid is kept at phase 0; owner choice).
- **Formula:** `rate(t) = mid_0 + A * tri((t + phase) mod P) + noise(k)`, with `k = floor(t / 30 days)`. No state: `t` is the time since OPEN, and the seed, the phase and the OPEN time are ledger rows.

**Prototype (scratch only, `cycle.c`, not in the repo):** EURUSD, mid 1.10000, plus or minus 10% and the noise above.
- Over one seven-year period the rate ranges from 0.99121 to 1.20926 (one seed).
- With the noise off, the rate at day 0 and at day P is the same (0.99000), so the cycle repeats.
- The sampled path (one value per year, day 0 to day 4770) is in the scratch output: it goes from 0.99 up to 1.18, back down to 1.05 and up again, roughly once per seven years.

**Tradeoff for the owner:**
- A pure cycle is predictable. A player who learns it wins every time, so the game gets boring in a new way. The noise and the per-player phase are what keep it from being solved; the noise has to stay large compared with the cycle's slope over one bucket.
- Real markets also have trends that break the cycle. Adding a slow drift is possible, but it needs its own parameter; this design does not add one.

## 9. Decisions still open (owner)
1. **Amplitude per pair** (the proposal is plus or minus 10%; real majors have moved within roughly that range over years, but this is a choice, not a fact).
2. **Period:** seven years (proposed), or another length.
3. **Anchor:** per player (a seed-based phase, each phone its own market; the design so far assumes this), or the calendar (every phone sees the same rate on the same day, which makes one shared market and brings in the shared-data standard).
4. **Start point:** at the mid (phase 0), or a random point of the cycle for each new player.
5. **Noise size** (the tradeoff above).
Nothing is built. The next step, when the owner has chosen 1 to 5, is the pure function plus its harness cases (section 4).

## 10. Flexibility: the rate is a SOURCE, not the cycle (2026-12-14, owner: "later it ties to a real sim, do not get married to it")
- **One interface, several sources.** The pair page and the buy call one function, `rate_at(pair, t)`. Its implementation is chosen by a RULE row, `rate_source = fixed | cycle | sim`. `fixed` is today's placeholder; `cycle` is section 8; `sim` is the later real sim. Nothing else in the app knows which one is in use.
- **Each source is pure:** its output depends only on the pair, the time `t`, and the inputs the ledger holds (the seed, the phase, the OPEN time, and its own RULE rows). No source keeps state, so no source writes a file of rates (no ghost data).
- **History does not change when the source does.** A trade stores the rate it used (`TRADE` rows). Switching `rate_source` changes future rates only; the replay still checks each trade against the rate it stored.
- **Parameters live in RULE rows**, never in code: period, amplitude per pair, noise size, bucket length. A sim source brings its own rows, and the cycle's rows are left alone.
- **Harness shape:** a shared test runs every source through the same cases (determinism, replay, bounds). A new source must pass them before it is selectable.
- **Concept bank (2026-12-14, committed with this section):** masters `cycle`, `price`, `exchange`; spokes `fx exchange rate`, `fx bid ask spread`, `fx round trip cost` (real arithmetic) and `fx market cycle` (labelled GAME CONVENTION: real currency rates do not repeat on a fixed seven-year cycle). Weights are hand-seeded and say so; the owner's and harness's measurements replace them later.
- **Still open (owner):** section 9, and whether a real sim feeds rates per phone or as one market.
