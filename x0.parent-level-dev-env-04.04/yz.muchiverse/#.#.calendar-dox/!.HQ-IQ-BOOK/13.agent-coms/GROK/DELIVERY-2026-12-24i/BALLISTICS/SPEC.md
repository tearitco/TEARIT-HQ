# B1 draft. Not applied. gun_op.c, the ledger, the engine and cells.txt were not edited.

## Switch

Add to `@.apps/doom/hangar/gun_rules.pdl`:

```
RULE | damage_model | 0
```

0 is today's `gun_op fire` and `gun_op kick`. 1 is the ballistics path. Missing rule means 0, so an old rules file stays on the old path.

## fire when damage_model is 1

`gun_op` stays pure. It does not link `ballistics_op`. It `fork`s and `execv`s `ballistics_op.+x` with the rules file and the verb. No shell. The parent reads one stdout line and waits. `mech_chain_op` was not opened this turn. The shape is the one the task named.

1. `flight <dist_m>` must exit 0. Its `energy_j` is not copied into damage. It is the range witness: a failed flight (bad distance, including the op's own cap at 5000) is a miss, `dmg=0`, and the FIRE line still prints.
2. `impact <dist_m>` supplies `damage_hp`. That integer replaces the linear falloff. `damage_base`, `range_full`, `range_max` and `aim_range_bonus` are not read on this path.
3. Spread stays the hip or aim rule. The FIRE line keeps the same four fields, so a locked ledger that only stored `FIRE` text can be compared field by field. The numbers change only when the switch is 1.

What flight does not do: it does not reach 0 damage inside the distances that matter here. Observed on the installed binary and `ballistics_rules.pdl` (RAN this turn):

- `impact 4` -> `energy_j=484 damage_hp=9`
- `impact 12` -> `energy_j=473 damage_hp=9`
- `flight 4` -> `time_ms=11 v_mps=348 drop_mm=1 energy_j=484`
- `flight 12` -> `time_ms=35 v_mps=344 drop_mm=6 energy_j=473`

So a 4 m shot goes from 10 to 9, and a 12 m shot goes from 0 to 9. That is the behaviour change. Do not describe it as a longer falloff. It is a different model that still hits at the old `range_max`.

## kick when damage_model is 1

`recoil` observed: `bullet_momentum_mns=2800 gas_momentum_mns=210 gun_mps_x100=401 gun_j_x100=604`.

`kick` today prints `back_milli` from `kick_back_milli` 700 through `kick_curve` (gun_op.c line 361). `gun_mps_x100` is a speed. `kick_back_milli` is the curve's amplitude. They are not the same unit. Mapping 401 into `back_milli` is CHOICE. Mapping 604 (`gun_j_x100`) into `back_milli` is the other CHOICE. Pitch, rise and fall stay the gun rules. The printed line stays `KICK back_milli= pitch_decideg=`.

This draft picks `gun_j_x100` (604 at age 0, before the curve) and says so. Claude can swap the field. The case below expects 604 only at age 0 with rise still in the future, which is `kick_curve`'s start. The curve function was not re-run. If age 0 is already inside the rise, the printed value is not 604. The case must assert the binary's line, not this note, once the diff is applied.

## Case rows

Old, switch 0, same rules file:

- `fire` at dist 4, aim 0: `dmg=10` (inside `range_full` 4, `damage_base` 10).
- `fire` at dist 12: `dmg=0` (`range_max` 12).
- `kick` at age 0: `back_milli=700` if `kick_curve` returns the amplitude at age 0. Confirm on the binary when the case is installed. This note did not run `gun_op kick`.

New, switch 1, HAND values from the run above:

- `fire` at dist 4: `dmg=9`.
- `fire` at dist 12: `dmg=9`.
- `kick` at age 0: `back_milli` is the curve of 604, not 700.

Mutant: switch 1 and the ballistics binary path empty. `fire` and `kick` must exit non-zero and must not print the old `dmg=10` or `back_milli=700`. Falling back would hide a missing op.

## Replay

Switch 0 is the locked-ledger path. Do not regenerate those rows. Switch 1 is a new rules file in the case's scratch house, not a rewrite of the hangar ledger.
