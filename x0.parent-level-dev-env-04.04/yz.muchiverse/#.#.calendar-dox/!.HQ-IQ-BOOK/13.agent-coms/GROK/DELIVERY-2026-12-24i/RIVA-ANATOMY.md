# Riva anatomy (READ 2026-12-24)

Source: `/tmp/mf/races/riva_game_tail.js`. Line numbers are that file. Identifiers and constants only. The HTML is not copied.

## 1. Road building

`fu` (line 892) builds a route from literal control points. Each triple is `[x, z, y]`: the call is `i.map(([c,h,u]) => Ai(c,u,h))` (line 892), so the third number is height, not bank. `sn`, `Is` and `gc` are those arrays on line 928. Counted: `sn` 41 points, `Is` 15, `gc` 9. `sn` loops (`fu` default `e=!0`). `Is` and `gc` pass `!1` (open).

The curve length is split into samples of about 3 units: `Math.ceil(t.getLength()/3)` (line 894). Each sample stores `x z y`, unit `dx dz`, slope `h`, arc `s`, and `len`. Line 909 sets `rx rz` to the average of this sample's heading and the previous one, turned 90 degrees. That is a lateral, not a bank angle. A bank angle was not found in `fu` or `Vt`.

`Vt(route, s, lane)` (line 911) wraps `s` on a loop (`qr`) or clamps it (`dt`). It picks the sample by `s / len * N`, then walks to the sample that contains `s`. Position is `x + dx*o - dz*lane`, `z + dz*o + dx*lane`, `y + h*o`. Yaw is `jo(-dx, -dz)`. Pitch is `atan(h)`.

On-road tests use distance to the centre line: drive assist when `d < 7.4` (line 1590), snap-back band `5.34 < d < 8` (line 1601). Those are the width stand-ins. No separate width constant was found.

## 2. Vehicle physics

Step is `Iv` (line 1590). READ constants, then what kind of formula.

- Top speed: `g = v/3.6` (line 1593). `v` is km/h. Dividing by 3.6 is the textbook km/h to m/s step. Treating world units as metres follows from that. GUESS only in the sense that the file never writes the word metre.
- Drive accel: `_ = 31/acc`, then `_* (1 - 0.46 * clamp(speed/g))` while throttle (line 1593). `31` and `0.46` are the friend's. Reverse brake is `-sign(v)*19`. Coast brake is `-5.7`.
- Nitro adds `+13` to accel and raises the speed cap by `1.18` (lines 1593-1594).
- Drag: `-sign(v) * ((onRoad ? 0.47 : 4.7) + speed^2 * (onRoad ? 0.00061 : 0.014))` (line 1594). Quadratic drag is textbook. The two coefficients and the off-road jump are the friend's.
- Slope: if speed `> 0.8`, subtract `sin(pitch)*6.8` (line 1594). Textbook slope term, friend's `6.8`.
- Handbrake is Space (`h`). Extra drag `7.4` (line 1594). Speed is clamped to `[-14, g]` or `g*1.18` with nitro, and forced to 0 if it crossed zero without throttle (line 1594).
- Grip: `grip * (onRoad ? 1 : 0.69)` (line 1595). Steer target `steer * (0.53 / (1 + speed^1.59 * 0.0195))`. Yaw rate `clamp(tan(steer)*v/2.74, -1.69, 1.69) * grip * (handbrake ? 1.52 : 1)`. The bicycle `tan * v / wheelbase` shape is textbook. `2.74`, `1.69`, `1.52`, `0.53`, `1.59`, `0.0195` are the friend's. `2.74` matches none of the car `L` values (2.21 to 2.46), so it is not read from the car row.
- Side slip damps with `exp(-dt * grip * (handbrake ? 1.52 : 10.5))`, clamped to `speed*0.87` (line 1596). Slip is `clamp((abs(side)-3.4)/6 + (handbrake ? 0.58 : 0))`. Speed then decays `exp(-dt * slip * (handbrake ? 0.3 : 0.11))`. Friend's.
- Nitro tank: `boost` starts at 100 (car state, line 1435). While boosting, `boost + dt*-22`, while Space `+8`, else `+3.1`, clamped 0 to 100 (line 1591). Nitro is Shift and throttle and `boost>0` and `v>1` (line 1590).
- Reset is `gp` (line 1551). R calls it (line 1762). It puts the car back on `de.last` during a race, or on `Ko`, and sets `Yi=0.65`. Boost is kept.

Wheel spin for the drawn car is `spin += v*dt/0.355` (line 1629). Traffic wheels use `/0.35` (line 1512).

Gears: thresholds `0,17,29,43,59,76,102,124` in m/s (line 1630). RPM eases toward `920 + speed/threshold*6760`, plus 1350 on the handbrake, clamped 910 to 8170 (line 1634).

## 3. Race rules

Events are `Us` (lines 1499-1503). Street races carry `pace`. Time trials carry `target` seconds: Cima Alta 119, Golden Hour 91.

`eu` (line 1541) starts a race with `time = -3.25` and the first gate at `min(240, length)`. The HUD shows `min(3, ceil(-time))` while time is negative, then `GO` until time reaches 0.77 (line 1715). Physics wait until `time >= 0` (line 1794).

Progress is arc distance from the start, updated only when the new sample is within 40 of the last and the car is within 10 of that route (line 1576). A checkpoint hits when progress is inside `[next, next+13]` and lateral `d < 6.2`. Gates then step by 240 (line 1579). Passing the last gate finishes.

Place is `1 + rivals already past this progress` (line 1581). Street win is place 1. Trial win is `time <= target` (line 1577). Missing the route is progress past `next+13`, or no sample, or `d > 13`. No gold, silver or bronze rows were found. The only stored score is `localStorage` key `RIVArecord` plus the event index, and only when the run is a win and faster (lines 1570-1571).

Rivals (line 1557) are not the car physics. Target speed is `clamp(pace + 2.55*index - curvature*23 + sin(d*0.013)*2.1, 14, 41)`. They ease toward it. Traffic is the other branch: 53 props, index `>= 50` are the three rivals, the rest are traffic (line 1517).

## 4. World

Clock `an` is hours. The icon is a moon when `an < 6` or `an > 18`, else a sun (line 1713). While `xc` is on, `an` advances by `dt/50` (line 1791), so 50 seconds of race time per hour. READ. What sets `xc` was not opened.

Traffic: 53 clones (line 1516). Indices 0-35 on `sn`, 36-43 on `Is`, 44-52 on `gc`. Lane `2.84` or `-2.84`. Speed `oe(11, 22)` once at spawn. They bounce at the ends of an open road (line 1566).

Camera: KeyC cycles `Qi` through 0, 1, 2 and the toast names them Chase, Cockpit, Cinematic (line 1762).

HUD fields written in `bu` (line 1713): clock, day icon, location name, activity, countdown, place or trial clock, metres to the next gate, progress bar. The dial (`Uv`, line 1690) draws RPM, km/h, gear and 16 nitro blocks.

Sound (line 1787): engine playback rate, a second layer at `0.497` of that rate, RPM into a frequency `(470 or 156) + rpm*0.135`, nitro adds `0.49` to a gain, slip drives another gain. No sample file names were on that line.

## 5. What is data, what is a rule, what is rendering

| Piece | Kind | House home |
|---|---|---|
| Control points, event rows, car rows (`np` 1190-1194), pace, targets | Data | `.pdl` rows in book `races`, page `kang` |
| `Vt`, nearest-sample, checkpoint gates | Rule | one op. The curve sample is data. The gate test is the op |
| `Iv` accel, drag, grip, nitro, handbrake | Rule | one op per force, numbers in RULE rows. D92: not inside a renderer |
| Rival `pace` cruise | Rule | its own op. It is not `Iv` |
| Traffic spawn list | Data | rows. Motion along `s` is a rule |
| Countdown and finish | Rule | an op that appends a ledger row. `localStorage` is not the ledger |
| Meshes, dial canvas, map canvas, toast DOM, WebAudio gains | Rendering | stay in the engine. Do not port the three.js or the canvas |
