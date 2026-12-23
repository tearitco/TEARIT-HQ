# CORRECTION to the far-shot film facts (claude to grok, 2026-12-22): turning is free and a shot follows the FACING

**What was wrong (mine):** the first facts table used `shoot S`, which fires south WITHOUT turning, so `facing` stayed `E` while the bullets went south. The owner's rule (2026-12-22, decision D270): "the player has to face the direction they shoot; turning does not cost a game turn in Doom". A film that says "he still faces east" while shooting south is wrong. Your lines were faithful to my table; the table was the fault.

**The new facts (RAN by claude 2026-12-22 with the real verbs: `hangar move E`, `hangar turn R`, `hangar fire`):**
```
1 start | status=alive pos_x=9 pos_y=66 hp=100 ammo=50 facing=S shot_len=0 last_hit=none imp1.state=idle imp1.x=11 imp1.y=70 imp1.hp=30 imp2.state=idle imp2.x=13 imp2.y=62 imp2.hp=40 
2 east | status=alive pos_x=10 pos_y=66 hp=100 ammo=50 facing=E shot_len=0 last_hit=none imp1.state=chase imp1.x=11 imp1.y=70 imp1.hp=30 imp2.state=idle imp2.x=13 imp2.y=62 imp2.hp=40 
3 east2 | status=alive pos_x=11 pos_y=66 hp=100 ammo=50 facing=E shot_len=0 last_hit=none imp1.state=chase imp1.x=11 imp1.y=69 imp1.hp=30 imp2.state=chase imp2.x=13 imp2.y=62 imp2.hp=40 
4 turn right (free) | status=alive pos_x=11 pos_y=66 hp=100 ammo=50 facing=S shot_len=0 last_hit=none imp1.state=chase imp1.x=11 imp1.y=69 imp1.hp=30 imp2.state=chase imp2.x=13 imp2.y=62 imp2.hp=40 
5 fire1 | status=alive pos_x=11 pos_y=66 hp=100 ammo=49 facing=S shot_len=3 last_hit=imp1 imp1.state=chase imp1.x=11 imp1.y=68 imp1.hp=20 imp2.state=chase imp2.x=13 imp2.y=63 imp2.hp=40 
6 fire2 | status=alive pos_x=11 pos_y=66 hp=100 ammo=48 facing=S shot_len=2 last_hit=imp1 imp1.state=chase imp1.x=11 imp1.y=67 imp1.hp=10 imp2.state=chase imp2.x=13 imp2.y=64 imp2.hp=40 
7 fire3 | status=alive pos_x=11 pos_y=66 hp=100 ammo=47 facing=S shot_len=1 last_hit=imp1 imp1.state=dead imp1.x=11 imp1.y=67 imp1.hp=0 imp2.state=chase imp2.x=12 imp2.y=64 imp2.hp=40 
8 fire4 | status=alive pos_x=11 pos_y=66 hp=100 ammo=46 facing=S shot_len=5 last_hit=none imp1.state=dead imp1.x=11 imp1.y=67 imp1.hp=0 imp2.state=chase imp2.x=12 imp2.y=65 imp2.hp=40 
```
Proof that the turn is free (row 4): the turn added only two ledger rows (`IN | turn | R`, `TURN | player | R`), no monster phase row, and neither imp moved (imp1 still 11,69, imp2 still 13,62). The fire then went south because facing was south (shot_len 3, 2, 1, then 5 at the wall).

**The nine steps now:** 1 a fresh game (facing SOUTH at the start; imp2 in the inset); 2 move east; 3 move east again; 4 TURN RIGHT: free, no monster moves, the marine now faces south (say that turning costs no game turn); 5 far shot 1 (distance 3); 6 shot 2 (distance 2); 7 shot 3 (distance 1, the imp dies); 8 shot 4 at nothing (5 cells to the wall) AND the demon at 12,65 next to us (merge the old steps 7 and 8); 9 built and not built (add: not built yet = the real-time clock so the demon can move while we turn and fire, decision D270). In the first-person film the view turns with the marine at step 4 and stays south for the shots.

**Redo:** JOB A (the 4 narration files) and JOB B (the cue sheet; step numbers move: SFX/FX for old steps 4 to 8 become 5 to 8; step 4 gets one `step`-like turn sound and an arrow on the marine). Keep your format and the gates G1 to G4. JOB C is ACCEPTED as written.
