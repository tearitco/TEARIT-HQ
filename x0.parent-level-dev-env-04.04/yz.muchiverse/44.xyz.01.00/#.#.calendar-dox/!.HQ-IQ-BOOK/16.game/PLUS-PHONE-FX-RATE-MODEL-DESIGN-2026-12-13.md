
## 11. Implemented (2026-12-14, claude): the source switch, default `fixed`
- **Where:** `rate_at(pair, now)` in `fx_phone_op.c` (the one place a mid is read; the pair list, the pair page, the spread line and the buy all call it through `bid_ask`). Source chosen by the RULE row `rate_source` in `data/fx.pdl`: `fixed` (default: the data mid, nothing changes) or `cycle`.
- **Seed and phase:** the OPEN time of the ledger (no new ledger row kind, no migration). An old ledger with an OPEN row works as it is.
- **Parameters, in RULE rows, proposals until the owner decides:** `cycle_period_days 2557`, `cycle_amp_permille 100`, `cycle_noise_units 150`, `cycle_bucket_days 30`.
- **Integer arithmetic:** a triangle wave (no floats in the cycle or the noise); the noise is a hash of the seed, the pair and the bucket. The only float step is the final division for the 5 decimal places.
- **Checks, RAN (scratch):** `fx_rate` 3 of 3 (day-400 value 1.11891 with noise on; the same clock on a second instance gives the same value; the pair list shows the same value as the pair page); `fx_rate_quiet` 1 of 1 (with noise off, one period later gives 1.04919, the value at OPEN); `fx_rate_flat` 1 of 1 (amplitude 0, noise 0 gives the data mid 1.09990, the control); `fx_phone` 25 of 25 (the default is unchanged).
- **Sync:** the source of truth is `app-edit/projects/fx` (tracked). Earlier play-test fixes had only been made in the installed copy, `plus-phone/apps/fx`; both are now the same file, so the next install cannot undo them.
- **Not done:** a sim source (`sim`); the owner's choices in section 9; the default stays `fixed` until the owner says otherwise.
