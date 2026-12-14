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
