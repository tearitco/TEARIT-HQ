# MY TERRA (the terrarium): where every Terumon stands

- Authority: `moves.ledger` in the pet data folder, rows `epoch|actor|pet|move|x|y|z|round` (z = height above the floor). Battle rows have round 1..6, care walks and `move` have 0.
- Writers: `pet_battle_op` (STEP rows of `org-chart/pets/battle.pdl`), `terumon_care_op` (SPOT rows), `terra_map_op ... move`.
- Projector: `terra_map_op <house> org-chart/pets/terra.pdl <moves.ledger> book <outdir> [epoch round]`. Nothing re-runs it by itself.
- `my-terra-pchq/pieces/system/maps/my-terra/` is a projection of `data/book_start.ledger` (one fight). Do not edit it by hand.
- Which art, where the bowl, bath, training floor and arena are: `org-chart/pets/terra.pdl`.
- Harness: `_shared-lib/harness/terra_map.pal`.
