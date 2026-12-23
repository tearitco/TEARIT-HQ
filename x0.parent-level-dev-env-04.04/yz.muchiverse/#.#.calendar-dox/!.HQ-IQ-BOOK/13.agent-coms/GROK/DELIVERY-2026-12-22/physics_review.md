# Physics review of GUN-REAL-PHYSICS-BULLET-POWDER-AND-SIMPLE-MACHINES-DESIGN-2026-12-22 (40 lines max)

1. SAID by the owner in the doc: a physically real bullet, simple machines from the rmmc set, and real physics for the powder side. The doc correctly keeps formulations out.
2. READ, arithmetic checked: 8 g is 0.008 kg. 0.5 * 0.008 * 350 * 350 = 490 J. That line is right.
3. READ, arithmetic checked: 490 J / 0.1 m = 4900 N = 4.9 kN. Right only if that 490 J is the net work on the bullet.
4. DOC, doubtful: E/L is the average force on the bullet, not the chamber pressure. Bore force F = P*A is a different number once friction and the gas share are real.
5. READ, arithmetic checked: 3 m / 350 m/s = 0.00857 s, so "about 9 ms" is fair. Drop over that time is about 0.4 mm, which the doc never says.
6. DOC, missing step: "a few kJ per gram" never meets the 490 J. A 0.4 g charge at 4 kJ/g is 1600 J, so the bullet's share is about 30 percent. Write that efficiency. Do not leave it as a slogan.
7. DOC, doubtful formula: momentum is written as m_b*v_b = m_g*v_g "plus the gas". The gas term has to be inside the sum, with the gas speed, or the equality is false.
8. DOC, missing number: free recoil speed for a 1 kg gun is 0.008*350 = 2.8 m/s. Recoil energy is then about 4 J, not 490 J. The kick row should derive that, not the muzzle energy.
9. DOC, units: spin = 2*pi*v/twist is right only if twist is metres per turn and v is m/s. twist_mm used raw makes the spin 1000 times too big.
10. DOC, wedge: mechanical advantage = length/thickness is the frictionless slope. The same sentence names friction and then drops it from the formula.
11. DOC, correct: a spring is not one of the six simple machines. Keep that label.
12. DOC, overclaim: impact does not turn all kinetic energy into damage. An exiting bullet keeps energy. joules_per_hp must say "deposited", not "the" 1/2 mv^2.
13. DOC, no derivation: slow motion 1/35. 9 ms * 35 = 315 ms for 3 cells. Say why 35, or the factor is fitted and should be labelled FITTED.
14. DOC, clash: D268 flight is 60 ms + 45 ms per cell, so 3 cells take 195 ms, about 22 times real time, not 35. One film should not carry both factors.
15. DOC, scale: a cell is 1 m and the barrel is 0.1 cell. The in-barrel picture is smaller than a floor cell. The cutaway cannot use the hangar grid as the barrel scale.
16. DOC, beyond the textbook only at the edges: primer threshold and joules_per_hp are named conventions. The rest is textbook. Do not add a burn-rate law.
17. DOC, integer trap: 350 m/s squared, in mm and ms, will overflow a 32-bit multiply. The hand-valued case should state the unit before the op is drafted.
18. Change: one RULE row for mass, velocity, barrel length, charge mass, energy per gram, and efficiency, and print the derived joules, newtons, milliseconds, and recoil beside them. No typed damage.
