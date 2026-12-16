# mv_bodies_judge.awk (2026-12-15): the second half of the judge of job mv_bodies (the first half is kepler_op check). At least 24 BODY rows, unique ids, the seven seed ids kept, tol_pct capped at 3.0 (1.0 for planet, moon, dwarf, station). Exit 0 = accept.
BEGIN { FS = " [|] " }
/^BODY/ { n++; id[$2]++; if (id[$2] > 1) bad++; if ($14 > 3.0) bad++; if (($15 == "planet" || $15 == "moon" || $15 == "dwarf" || $15 == "station") && $14 > 1.0) bad++ }
END { ok = (id["sgra"] && id["sun"] && id["earth"] && id["moon"] && id["iss"] && id["mars"] && id["s2"]); exit (n >= 24 && bad == 0 && ok) ? 0 : 1 }
