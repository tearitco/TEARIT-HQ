# Battle FX map (weights are GUESSES until a playtest changes them)

| event | effect (battle_fx row) | ms | on whom | sound idea | fun 0-10 |
|---|---|---|---|---|---|
| boop (every hit) | `impact` | 360 | target | "bonk" | 9 |
| SPLOOSH (splash hits flame) | `shout` on booper + `impact`, then `splash` on target | 480 + 360 + 560 | booper, target | wet slap + glug | 10 |
| FWOOMP (flame hits leaf) | `shout` + `impact`, then `flame` | 480 + 360 + 640 (cut the loop) | booper, target | low whoomph + crackle | 10 |
| SPROING (leaf hits splash) | `shout` + `impact`, then `leaf` | 480 + 360 + 720 (cut the loop) | booper, target | rubber-band boing | 9 |
| faint = the boop that reaches 0 hearts | `faint` (stars), then `sleep` | 880, then 1280 | target | slide whistle down, thud | 8 |
| nap (still asleep) | `sleep`, keeps looping | 1280 per loop | napper | soft snore | 7 |
| snack (+1 heart) | NEW row `snack` | 480 | eater | crunch crunch, "mm" | 6 |
| wake (start of own turn, 1 heart) | NEW row `wake` | 360 | waker | rising "bwip!" + yawn | 7 |
| win | NEW row `win`, played 3 times | 960 | every awake winner | 3-note fanfare | 9 |

**Faint:** the game has no faint separate from nap. A boop to 0 hearts IS the nap. `faint` is only the first beat of it; never caption it "fainted" or "KO".

## What the 7 effects lack
No snack, wake or win (also no level-up). One row each, appended to `files/ops/battle_fx.pdl`. A row can only reuse the 7 drawing kinds (colour, count, speed, size), so these are stand-ins:
```
FX   | snack  | leaf   | 32   | 6      | 80  | 21   | 3     | d77bba | ffffff | 45283c
FX   | wake   | impact | 32   | 6      | 60  | 4    | 6     | 639bff | ffffff | 222034
FX   | win    | impact | 32   | 8      | 120 | 17   | 20    | fbf236 | ffffff | ac3232
```
`snack` = pink swirl (loops: stop after one pass), `wake` = blue pop, `win` = gold burst. Not generated or looked at. A real heart, cookie or confetti needs a new kind in battle_fx_op.c, not a row. New rows change the output, so the harness pinned hash needs updating.

## Wiring notes for the builder
- Events: `BOOP | id target dmg left` (left=0 means nap starts); `SHOUT | word | id target` is printed only when dmg > 1; `SNACK | id`; wake happens inside `END` (no row of its own: compare nap before and after); win is `winner` in STATE.
- Effect frames replace the entity's picture while they play (per NOTES), so go back to sprite.csv afterwards; a napper stays on `sleep`. For the film, overlay the frames ON TOP of the piece so it stays visible.
- Film priority: boop + three shouts + faint/nap first. That is what answers "no battle animations".
