# Joystick button legend (PS2-style USB gamepad)

**2026-09-15.** Real, live-captured button/axis mapping for the actual
hardware plugged into this house (`lsusb`/`/proc/bus/input/devices`:
"USB Gamepad", `/dev/input/js0`, 6 axes / 12 buttons per
`JSIOCGAXES`/`JSIOCGBUTTONS`). Every row below was confirmed by the
user physically pressing the named button while a raw
`struct js_event` logger (reading `/dev/input/js0` directly, the same
API `khtpm_joystick_daemon.c` uses) printed the real button index —
not assumed from a PS2 diagram.

## Buttons

| Physical label | `struct js_event` button number |
|---|---|
| 1 | 0 |
| 2 | 1 |
| 3 | 2 |
| 4 | 3 |
| L1 | 4 |
| R1 | 5 |
| L2 | 6 |
| R2 | 7 |
| Select | 8 |
| Start | 9 |
| L3 (left stick click) | 10 |
| R3 (right stick click) | 11 |

All 12 buttons this pad reports are now named. Note the face buttons
are printed as plain digits "1"-"4" on this specific unit, not
PlayStation glyphs (△/○/×/□) - a real hardware detail, not a
naming choice made here.

## Axes (directional input)

Only axis 0 and axis 1 fired during live testing (moving the D-pad):
- **Axis 0**: negative = LEFT, positive = RIGHT
- **Axis 1**: negative = UP, positive = DOWN
- Both report full ±32767/0 swing with no intermediate values - this
  pad's D-pad behaves as a digital 3-state axis, not a true analog
  stick.

**Open, not yet tested**: axes 2-5 (this pad reports 6 total via
`JSIOCGAXES`) were never exercised during capture - likely a right
analog stick's X/Y plus 1-2 unused/reserved axes, but this is a real
guess, not confirmed. L3/R3 existing as separate digital buttons
(10/11) suggests there IS at least one real clickable analog stick
physically, whose movement axes haven't been identified yet. Test
these before assuming any mapping for them.

## What's wired today (v1, arrows only)

`khtpm_joystick_daemon.c` currently only acts on axis 0/1 (see
`JOYSTICK-INPUT-HOUSE-WIDE-DESIGN.md`) - none of the 12 buttons above
are wired to any action yet. This table is the reference for doing
that next: a natural v2 default (not yet built) would be:
- Button 0 ("1") -> Enter/confirm (13) - matches the real precedent
  found in the sibling TPMOS prototype (`JOY_BUTTON_0` -> Enter there,
  same button-0-is-confirm convention, though that codebase's face
  buttons aren't labeled "1"-"4").
  Direct confirmation: the button that would need to be treated as
  primary Enter/confirm is the one labeled "1" here.
- Select/Start (8/9) and L1/R1/L2/R2 (4-7) - not yet assigned, real
  open question for the .pdl remap default table.

## UPDATE 2026-12-23: the sticks, MEASURED (read this before mapping any pad control)

The "Open, not yet tested" note above is closed. A raw capture (op `44.xyz.01.00/&.widgits/_shared-lib/harness/ops/joy_dump_op.c`, read-only, prints one line per `js_event` plus the kernel's init records) with the owner moving each control gave:

| Pad mode | What each control reports |
|---|---|
| **DIGITAL** (the pad's analog LED off, how it was found in 2026-09) | the D-pad AND a stick both land on **axes 0 and 1**, with only `-32767`, `0`, `+32767` (no in-between values). The sticks effectively do not exist. |
| **ANALOG** (the pad's mode button, LED on) | **LEFT stick = axes 0 (X) and 1 (Y); RIGHT stick = axes 2 (X) and 3 (Y)**, both truly analog (66, 73, 68 and 38 distinct values in one recording; a slow half-push of the left stick passed through 8 intermediate values). The pad reports six axes, all resting at 0; **axes 4 and 5 never moved**, so where the D-pad goes in analog mode is **UNTESTED** (the map has guessed hat rows on 4 and 5). |

- **Measured 2026-12-23 with a clean recording (pad in ANALOG mode, owner pushing up, down, left, right on each control):** LEFT stick: up = axis 1 negative, down = axis 1 positive, left = axis 0 negative, right = axis 0 positive. RIGHT stick: **axis 2 is VERTICAL** (up = negative, down = positive) and **axis 3 is HORIZONTAL** (left = negative, right = positive): its two axes are SWAPPED against the left stick, not inverted (an earlier "inverted" fix was a wrong guess and was undone). D-pad in analog mode: a hat on axis 4 (left = negative, right = positive) and axis 5 (up = negative, down = positive). The pad falls back to DIGITAL mode every time it is unplugged: press its analog button again (a recording in digital mode shows only axes 0 and 1 at 0 and +-32767). A stick that drifts crosses the threshold on the wrong axis for a moment (one stray left during an up push): a larger deadzone is a future map row.
- Buttons are exactly as the table above (a 12-press check on 2026-12-23 returned buttons 0 to 11 in order). L2 (6) and R2 (7) are buttons, not analog triggers.
- **Check the mode first.** If a stick "does nothing" or "is the D-pad", the pad is in digital mode: press its mode button. A map for the analog layout is wrong in digital mode (axes 0 and 1 then carry the D-pad and would send the LOOK keys).
- **How to learn what a pad sends (reusable recipe):** run `joy_dump_op` as a background task, NOT with a `&` inside the command (the task's shell then ends at once and the dump stops after the 18 init lines; this produced two false "nothing caught" results on 2026-12-23): `exec nice -n 15 timeout 300 joy_dump_op > <scratch file>` with `run_in_background`. Ask the owner to move one control at a time with a pause, then split the stream into groups with a gap rule (events more than 1.5 s apart start a new group) and read axes and distinct values per group. A negative result needs a positive control (a known control that must show).
- **Test the daemon without a pad:** `harness/ops/joy_feed_op.c` writes synthetic `js_event` records to a file; the real `khtpm_joystick_daemon` reads that file as its device (`khtpm_joystick_daemon <house> <device>`), replaying it after a 300 ms back-off (run under `timeout 0.15` for one pass). Case `joy_map`.
- **The map is data:** `#.desktop/joystick_map.pdl` (rows `BUTTON | n | down | up`, `CHORD | n | held | code_if_held | code_if_alone`, `AXISKEY | axis | neg | pos`, `REPEAT`), re-read on every event, no restart. The daemon logs the last 16 presses (`joystick_buttons_seen.txt`) and every axis that crosses the threshold (`joystick_axes_seen.txt`).
- Owner's map today (MGSV style, D284; sticks swapped 2026-12-23): **left stick = MOVE (the arrows 200-203, axis 0 neg = left, axis 1 neg = up)**, **right stick = LOOK (`w a s d`; axis 2 is vertical: neg = `w`, axis 3 is horizontal: neg = `a`)**, the D-pad (axes 4 and 5) also sends the arrows, L2 = aim (`j` on press, `k` on release), R2 = fire only while L2 is held, printed button 3 (index 2) = Enter. Still unexplained: "the right stick shoots".
- **2026-12-23 note (owner: left stick moves):** the first MGSV-style map sent the LEFT stick as the camera keys and only the RIGHT stick and the D-pad as arrows; the owner complained three times that "the joystick only moves the camera, not the human, keyboard arrows do". Fixed by data only (`#.desktop/joystick_map.pdl`, rows `AXISKEY | 0 | 202 | 203`, `1 | 200 | 201`, `2 | 119 | 115`, `3 | 97 | 100`); the pad was not re-captured. Case `joy_map` asserts the new rows and that the old ones are absent. A side effect: in DIGITAL mode (D-pad shares axes 0/1) the D-pad now moves the human instead of panning the camera.
