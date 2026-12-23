# Gun cutaway storyboard (2026-12-22)

Camera for every stage: a fixed side cross-section, no housing, so the parts are the cutaway. The top-down inset shows the same part from above. The first-person inset shows the marine's hand on the pistol, not the inside. Each part moves with the stamp age of that stage, starting when the stage starts. No spring constant is invented.

Slow motion is printed only where both a shown time and a real time have a source. The fixture gives real times for the barrel run (arithmetic below) and the 3 m flight (8.6 ms). It gives no real duration for the trigger, the sear, the spring, the recoil, or the ramp, so those stages print no factor.

## Stage 1, trigger lever
Moves: the trigger lever swings back toward the sear.
Printed: effort arm 60 mm, load arm 20 mm, ideal mechanical advantage 60/20 = 3. Real pull is higher because a RULE keeps 95 percent. Real effort = ideal effort / 0.95. No pull weight is printed, because the fixture has no load force.
Sound: none in sfx.pdl fits. Request `trigger_click`: a short metal click as the lever meets the sear.
Highlight: a red circle on the trigger lever for the whole stage. No second count.
Slow motion: none printed.

## Stage 2, sear wedge
Moves: the sear wedge slips and frees the striker.
Printed: length 6 mm, thickness 2 mm, ideal advantage 6/2 = 3. A RULE keeps 85 percent, so real effort = ideal effort / 0.85. Friction is the loss.
Sound: none fits. Request `sear_snap`: a small tick as the wedge lets go.
Highlight: a red circle on the sear wedge for the whole stage.
Slow motion: none printed.

## Stage 3, striker spring
Moves: the striker falls toward the primer. The spring shortens.
Printed: the formula 1/2 k x^2 only. The 1 and the 2 are the Hooke formula named in the task. No value of k and no value of x.
Sound: none fits. Request `striker_fall`: a short falling tone that ends in a tap.
Highlight: a red arrow along the striker, toward the primer, for the whole stage.
Slow motion: none printed.

## Stage 4, primer and propellant energy
Moves: the energy bar shrinks. No flame model and no chemistry.
Printed: 0.4 g times 3.5 kJ/g = 1.4 kJ = 1400 J released. 35 percent of 1400 J = 490 J in the bullet. 35 percent is a GAME CONVENTION inside the fixture.
Sound: `pistol_crack` as the energy reaches the bullet.
Highlight: a red circle on the energy bar for the whole stage.
Slow motion: none printed. This stage has no real duration in the fixture.

## Stage 5, pressure on the bullet
Moves: the bullet travels from the chamber end to the muzzle, 100 mm.
Printed: average force = 490 J / 0.1 m = 4900 N = 4.9 kN. This is E/L, not chamber pressure. Speed grows from rest to 350 m/s. Constant force means constant acceleration, so the time is 2 * 0.1 / 350 = 0.000571 s = 0.571 ms. The 2 is the constant-acceleration identity t = 2L/v, shown here, not a fixture measurement.
Sound: no second shot sound. The crack from stage 4 is the event.
Highlight: a red arrow on the bullet, pointing to the muzzle, for the 0.571 ms real run.
Slow motion: no shown time is in the fixture for the barrel alone, so no factor is printed.

## Stage 6, rifling
Moves: the bullet spins as it rides the screw.
Printed: twist 250 mm = 0.25 m per turn. 350 / 0.25 = 1400 turns each second.
Sound: none fits. Request `rifling_whir`: a soft rising tone, not a machine design.
Highlight: a red circle on the rifling groove for the whole stage.
Slow motion: none printed. Spin rate is not a duration.

## Stage 7, recoil
Moves: the pistol jumps back as the bullet leaves.
Printed: without the gas, 0.008 kg * 350 m/s = 2.8 kg m/s, so a 1 kg gun moves at 2.8 m/s. Energy = 1/2 * 1 * 2.8 * 2.8 = 3.92 J, the fixture's "about 4 J". The gas term is a RULE and is not computed.
Sound: `pistol_thump`.
Highlight: a red arrow on the pistol, pointing back, for the whole stage.
Slow motion: none printed. Recoil speed is not a duration.

## Stage 8, slide and magazine ramp
Moves: the slide runs back, then the next round rises on the incline.
Printed: ramp length 40 mm, rise 10 mm, ideal advantage 40/10 = 4. A RULE keeps 90 percent, so real effort = ideal effort / 0.90.
Sound: `reload_slide`, then `reload_click`.
Highlight: a red arrow up the ramp for the whole stage.
Slow motion: none printed.

## Stage 9, summary card
Moves: nothing. The card holds.
Printed, real, from the fixture or the arithmetic above: 1400 J released, 490 J in the bullet, 350 m/s, 4.9 kN, barrel time 0.571 ms, 1400 turns each second, recoil 2.8 m/s and about 4 J, flight 8.6 ms and drop 0.36 mm over 3 m.
Printed, GAME CONVENTION or RULE: 35, 95, 85, and 90 percent, and the uncomputed gas term.
Slow motion, one number, for the 3 m flight only. READ from section 7 of the design doc, which this task said to read: the D268 picture is 60 ms plus 45 ms per cell. Three cells: 60 + 45*3 = 195 ms. Factor = 195 / 8.6 = 22.7. The 60 and the 45 are not in the fixture. If those two are refused, this factor is the one number to drop, and no other factor was printed.
Sound: none.
Highlight: a red circle on the card for the whole stage.

## Parts (one board row each)
trigger lever; sear wedge; striker; striker spring; primer face; energy bar; bullet; barrel; rifling screw; slide; magazine follower; follower ramp; next round.
