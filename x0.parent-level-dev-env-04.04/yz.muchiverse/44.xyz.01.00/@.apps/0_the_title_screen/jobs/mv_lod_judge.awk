# mv_lod_judge.awk (2026-12-15): the judge of job mv_lod. LOD bands (min_deg, max_deg, representation, max_shapes) must cover 0 to 180 with no gap and no overlap, use allowed representations, and the detail (max_shapes) must never shrink as the body grows; at least 7 bands and 2 BUDGET rows. Exit 0 = accept.
BEGIN { FS = " [|] " }
/^LOD/ { n++; mn[n] = $3 + 0; mx[n] = $4 + 0; sh[n] = $6 + 0; r = $5
  if (r != "speck" && r != "disc" && r != "globe_low" && r != "globe_mid" && r != "globe_high" && r != "terrain_patch" && r != "local_models") bad++ }
/^BUDGET/ { b++ }
END {
  for (i = 1; i <= n; i++) for (j = i + 1; j <= n; j++) if (mn[j] < mn[i]) { t = mn[i]; mn[i] = mn[j]; mn[j] = t; t = mx[i]; mx[i] = mx[j]; mx[j] = t; t = sh[i]; sh[i] = sh[j]; sh[j] = t }
  if (mn[1] != 0) bad++
  if (mx[n] != 180) bad++
  for (i = 2; i <= n; i++) { if (mn[i] != mx[i-1]) bad++; if (sh[i] < sh[i-1]) bad++ }
  exit (n >= 7 && b >= 2 && bad == 0) ? 0 : 1 }
