# mv_vessels_judge.awk (2026-12-15): judge of job mv_vessels. Reads ships_and_pilots_library.pdl first (skin shapes of rebel_pilot_male: names containing skin), then mv_vessels_geometry.pdl; needs >= 40 vessel_ shapes and every vessel point inside the skin bounding box (x,y by the prism/seg points or the BOX/CYL centre, z within the skin z range). Exit 0 = accept. Field handling is generic: the first numeric x,y pair or cx,cy per shape row.
BEGIN { FS = " [|] " }
FNR == 1 { f++ }
f == 1 && $1 ~ /^(BOX|CYL|SEG|PRISM)$/ && $2 ~ /skin/ {
  if ($1 == "BOX") { x = $8; y = $9; z0 = $3; z1 = $4 } else if ($1 == "CYL") { x = $8; y = $9; z0 = $3; z1 = $4 } else next
  if (!s++ || x < sx0) sx0 = x; if (x > sx1) sx1 = x; if (!sy++ || y < sy0) sy0 = y; if (y > sy1) sy1 = y; if (z0 < sz0 || !sz++) sz0 = z0; if (z1 > sz1) sz1 = z1 }
f == 2 && $1 ~ /^(BOX|CYL|SEG|PRISM)$/ && $2 ~ /^vessel_/ { n++
  if ($1 == "BOX" || $1 == "CYL") { x = $8; y = $9; z = $3 } else if ($1 == "SEG") { split($7, p, ","); x = p[1]; y = p[2]; z = $3 } else { split($7, p, " "); split(p[1], q, ","); x = q[1]; y = q[2]; z = $3 }
  if (x < sx0 - 1 || x > sx1 + 1 || y < sy0 - 1 || y > sy1 + 1 || z < sz0 - 1 || z > sz1 + 1) bad++ }
END { exit (n >= 40 && s > 0 && bad == 0) ? 0 : 1 }
