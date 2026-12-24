# judge_pose.awk (claude, 2026-12-23): independent judge for makehuman_pose_op output. Usage (one pose at a time):
#   awk -v REST=input/body.obj -v MODE=idle|walk_a|walk_b|prone_a|prone_b -v MIRROR=<other pose body obj for walk_b, optional> -f judge_pose.awk posed_body.obj
# Reads REST first (the rest-pose body), then the posed body (the file given as the argument). Prints PASS/FAIL lines and `JUDGE OK` or `JUDGE FAIL n`.
function fail(m) { print "FAIL " m; bad++ }
function ok(m) { print "PASS " m }
FNR == 1 { fi++ }
{ if ($1 == "v") { if (fi == 1) { rn++; rx[rn] = $2; ry[rn] = $3; rz[rn] = $4 } else { pn++; px[pn] = $2; py[pn] = $3; pz[pn] = $4; if ($2 != $2 + 0 || $3 != $3 + 0 || $4 != $4 + 0) nanv++ }
  } else if ($1 == "f") { if (fi == 1) { rfn++; rf[rfn] = $2 " " $3 " " $4 " " $5 } else { pfn++; pf[pfn] = $2 " " $3 " " $4 " " $5 } } }
END {
  if (REST == "" || pn == 0) { print "FAIL usage"; exit 1 }
  if (rn == pn) ok("vertex count same " pn); else fail("vertex count " rn " vs " pn)
  if (rfn == pfn) { same = 1; for (i = 1; i <= rfn; i++) if (rf[i] != pf[i]) { same = 0; break } if (same) ok("face list identical (" pfn ")"); else fail("face list differs") } else fail("face count " rfn " vs " pfn)
  if (nanv == 0) ok("no NaN or text in a vertex"); else fail(nanv " bad vertex values")
  for (i = 1; i <= rn; i++) { if (i == 1 || ry[i] < rymn) rymn = ry[i]; if (i == 1 || ry[i] > rymx) rymx = ry[i]; if (i == 1 || rz[i] < rzmn) rzmn = rz[i]; if (i == 1 || rz[i] > rzmx) rzmx = rz[i]; if (i == 1 || rx[i] < rxmn) rxmn = rx[i]; if (i == 1 || rx[i] > rxmx) rxmx = rx[i] }
  for (i = 1; i <= pn; i++) { if (i == 1 || py[i] < pymn) pymn = py[i]; if (i == 1 || py[i] > pymx) pymx = py[i]; if (i == 1 || pz[i] < pzmn) pzmn = pz[i]; if (i == 1 || pz[i] > pzmx) pzmx = pz[i]; if (i == 1 || px[i] < pxmn) pxmn = px[i]; if (i == 1 || px[i] > pxmx) pxmx = px[i] }
  H = rymx - rymn; moved = 0; for (i = 1; i <= pn; i++) { d = (px[i] - rx[i]) ^ 2 + (py[i] - ry[i]) ^ 2 + (pz[i] - rz[i]) ^ 2; if (d > 0.0001) moved++ }
  # stretch: worst edge ratio over the first 2000 faces edges (posed length / rest length)
  worst = 0; nbig = 0; ne = 0
  for (i = 1; i <= rfn && i <= 6000; i++) { split(rf[i], q, " "); for (k = 1; k <= 3; k++) { a = q[k]; b = q[(k % 3) + 1]; if (a == b) continue; lr = sqrt((rx[a] - rx[b]) ^ 2 + (ry[a] - ry[b]) ^ 2 + (rz[a] - rz[b]) ^ 2); lp = sqrt((px[a] - px[b]) ^ 2 + (py[a] - py[b]) ^ 2 + (pz[a] - pz[b]) ^ 2); if (lr > 0.02) { r = lp / lr; ne++; if (r > worst) worst = r; if (r > 2.0) nbig++ } } }
  printf "INFO H=%.2f posed y %.2f..%.2f z %.2f..%.2f x %.2f..%.2f moved=%d worst_edge_ratio=%.2f edges_over_2x=%d of %d\n", H, pymn, pymx, pzmn, pzmx, pxmn, pxmx, moved, worst, nbig, ne
  if (nbig * 100 <= ne * 2) ok("skin does not tear (under 2 percent of edges stretched over 2x)"); else fail("tearing: " nbig " of " ne " edges over 2x")
  # feet = vertices in the lowest 6 percent of the REST height; their mean z and x per side
  lim = rymn + H * 0.06; for (i = 1; i <= rn; i++) if (ry[i] < lim) { if (rx[i] > 0) { rfr += rz[i]; nfr++ } else { rfl += rz[i]; nfl++ } }
  rfr /= nfr; rfl /= nfl; for (i = 1; i <= rn; i++) if (ry[i] < lim) { if (rx[i] > 0) { pfr += pz[i]; pfl += py[i] } else { pfl2 += pz[i] } }
  # posed foot z means for the same vertices (vertex identity is kept)
  sr = 0; sl = 0; for (i = 1; i <= rn; i++) if (ry[i] < lim) { if (rx[i] > 0) sr += pz[i]; else sl += pz[i] } sr /= nfr; sl /= nfl
  dr = sr - rfr; dl = sl - rfl
  printf "INFO foot z shift: x>0 side %.2f, x<0 side %.2f\n", dr, dl
  if (MODE == "idle") { if (moved > 0) ok("idle differs from rest in " moved " vertices (arms relaxed)"); else fail("idle is identical to rest"); if (pymx - pymn > H * 0.97 && pymx - pymn < H * 1.03) ok("idle height within 3 percent"); else fail("idle height changed") }
  if (MODE == "walk_a" || MODE == "walk_b") {
    if ((dr > 0.8 && dl < -0.8) || (dr < -0.8 && dl > 0.8)) ok("the two feet move in OPPOSITE directions (a stride)"); else fail("feet do not stride: " dr " / " dl)
    if (pymx - pymn > H * 0.9 && pymx - pymn < H * 1.03) ok("walk height within 10 percent of standing (feet do not sink)"); else fail("walk height " (pymx - pymn))
    if (pymn > rymn - H * 0.03 && pymn < rymn + H * 0.03) ok("lowest point stays at the floor (within 3 percent)"); else fail("floor moved to " pymn)
  }
  if (MODE == "prone_a" || MODE == "prone_b") {
    ey = pymx - pymn; ez = pzmx - pzmn; ex = pxmx - pxmn; lng = (ez > ex) ? ez : ex
    if (ey < H * 0.4) ok("prone is LOW: vertical extent " ey " under 40 percent of " H); else fail("prone is not low: " ey)
    if (lng > H * 0.75) ok("prone is LONG: horizontal extent " lng " over 75 percent of " H); else fail("prone is not long: " lng)
    if (pymn > rymn - H * 0.03 && pymn < rymn + H * 0.03) ok("lying on the floor (lowest point within 3 percent of rest floor)"); else fail("floor moved to " pymn)
    # face down: the front (toes / belly) is down. Check the head is the highest-z or highest-x? (axis free) -> instead require chest (rest y 70 percent of H) vertices to be LOWER than back vertices: mean y of vertices with rest z in the upper half (front) < mean y of those in the lower half (back)
    zmid = (rzmn + rzmx) / 2; for (i = 1; i <= rn; i++) if (ry[i] > rymn + H * 0.55 && ry[i] < rymn + H * 0.75) { if (rz[i] > zmid) { fy += py[i]; nf2++ } else { by += py[i]; nb2++ } }
    if (nf2 > 0 && nb2 > 0) { fy /= nf2; by /= nb2; if (fy < by) ok("FACE DOWN: the front of the chest (mean y " fy ") is lower than the back (" by ")"); else fail("lying on the back or side: front " fy " back " by) }
  }
  if (MIRROR != "") { print "INFO mirror check is done by the caller (walk_b feet shifts must be the negative of walk_a)" }
  if (bad == 0) print "JUDGE OK"; else print "JUDGE FAIL " bad
}
