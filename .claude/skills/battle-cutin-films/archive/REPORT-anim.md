# REPORT-anim (clone, battle animations)
## Plan
- apply animgen patch; tmojio fx.pdl (event -> effect) + tmojio_fx_op (ledger -> timeline); driver writes <desk>/fx.txt (+ lunge/shake via the existing slide.txt); painter change kept private as painter-fx.patch.
## Results
- battle_fx.patch applied to R; -Werror build ok; case battle_fx 181/181 pass.
- wrote @.apps/tmojio/fx.pdl + ops/tmojio_fx_op.c; driver plays fx.txt + jab/wobble via slide.txt. Case tmojio_fx 18/18; sabotage (shout row removed) -> 3 FAIL, restored.
- painter change: W/clone/painter-fx.patch (NOT applied), private build W/clone/painter/w/bv_render_2d_fx.
- all case sets after change: 457 pass / 0 fail (+ battle_fx 181). Committed (not pushed).
- proof: W/film/anim/hit-proof.mp4 (10.7 s, real window frames, PRIVATE fx painter). Frames looked at: shout on booper, jab, impact burst, flame, faint stars, zZ.
- script: W/clone/anim/capture_fx.sh. build_tmojio.sh now builds tmojio_fx_op and battle_fx_op; runall.sh has `fx`.
- commits: see git log (two, unpushed)
