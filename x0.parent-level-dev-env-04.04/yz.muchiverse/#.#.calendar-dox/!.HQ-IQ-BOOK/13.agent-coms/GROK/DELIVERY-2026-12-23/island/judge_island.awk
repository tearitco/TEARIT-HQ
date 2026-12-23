# Scratch judge. Exit 1 on any FAIL. Not a repo file.
BEGIN { FS = " \\| " }
$1 == "ALLOW" && $2 == "tree" { ok_tree[$3] = 1 }
$1 == "ALLOW" && $2 == "animal" { ok_an[$3] = 1 }
$1 == "TERRAIN" {
  letter[$2] = 1; name[$2] = $3; level[$2] = $4 + 0; solid[$2] = $6
}
$1 == "ROW" {
  y = $2 + 0; row[y] = $3; if (length($3) != 188) badw++
  nrows++
  if (y > ymax) ymax = y
}
$1 == "TREE" { nt++; tk[nt] = $2; tx[nt] = $3 + 0; ty[nt] = $4 + 0 }
$1 == "ANIMAL" { na++; ak[na] = $2; ax[na] = $3 + 0; ay[na] = $4 + 0 }
function cell(x, y) { return substr(row[y], x + 1, 1) }
function is_land(c) { return c != "O" && c != "H" && c != "L" && c != "" }
function is_water(c) { return c == "O" || c == "H" || c == "L" }
END {
  f = 0
  if (nrows != 131 || ymax != 130 || badw > 0) { print "grid FAIL rows=" nrows " ymax=" ymax " bad_width=" badw; f = 1 }
  else print "grid PASS rows=131 width=188"
  flat = 0; shown = 0
  for (y = 37; y <= 93; y++) for (x = 37; x <= 150; x++) {
    c = cell(x, y)
    inside = (x >= 40 && x <= 147 && y >= 40 && y <= 90)
    if (inside) {
      if (c != "#" || level[c] != 1) { flat++; if (shown < 3) print "flat_cell", x, y, c; shown++ }
    } else if (!is_land(c) || level[c] != 1) {
      flat++; if (shown < 3) print "apron_cell", x, y, c; shown++
    }
  }
  if (flat) { print "footprint_apron FAIL bad=" flat; f = 1 } else print "footprint_apron PASS bad=0"
  slope = 0
  for (y = 0; y <= 130; y++) for (x = 0; x < 188; x++) {
    c = cell(x, y)
    if (!is_land(c)) continue
    if (x + 1 < 188) {
      d = cell(x + 1, y)
      if (is_land(d) && (level[c] - level[d] > 1 || level[d] - level[c] > 1)) slope++
    }
    if (y + 1 <= 130) {
      d = cell(x, y + 1)
      if (is_land(d) && (level[c] - level[d] > 1 || level[d] - level[c] > 1)) slope++
    }
  }
  if (slope) { print "slope FAIL pairs=" slope; f = 1 } else print "slope PASS pairs=0"
  # flood from house cell 40,40
  qx[1] = 40; qy[1] = 40; qn = 1; seen[40, 40] = 1; reach = 1
  for (qi = 1; qi <= qn; qi++) {
    x = qx[qi]; y = qy[qi]
    for (dy = -1; dy <= 1; dy++) for (dx = -1; dx <= 1; dx++) {
      if (dx == 0 && dy == 0) continue
      nx = x + dx; ny = y + dy
      if (nx < 0 || ny < 0 || nx >= 188 || ny > 130) continue
      if (seen[nx, ny]) continue
      if (!is_land(cell(nx, ny))) continue
      seen[nx, ny] = 1
      qn++; qx[qn] = nx; qy[qn] = ny
      reach++
    }
  }
  other = 0; landn = 0
  for (y = 0; y <= 130; y++) for (x = 0; x < 188; x++) if (is_land(cell(x, y))) {
    landn++
    if (!seen[x, y]) other++
  }
  if (reach < 1 || other < 1) { print "landmass FAIL reached=" reach " other_land=" other; f = 1 }
  else print "landmass PASS reached=" reach " other_land=" other " land=" landn
  lake = 0; lake_open = 0
  for (y = 0; y <= 130; y++) for (x = 0; x < 188; x++) if (cell(x, y) == "L") {
    lake++
    for (dy = -1; dy <= 1; dy++) for (dx = -1; dx <= 1; dx++) {
      if (!dx && !dy) continue
      nx = x + dx; ny = y + dy
      c = (nx < 0 || ny < 0 || nx >= 188 || ny > 130) ? "O" : cell(nx, ny)
      if (c == "O" || c == "H") lake_open++
    }
  }
  if (lake < 100 || lake_open) { print "lake FAIL cells=" lake " open_edges=" lake_open; f = 1 }
  else print "lake PASS cells=" lake " open_edges=0"
  islet = 0; islet_touch = 0
  for (y = 0; y <= 130; y++) for (x = 0; x < 188; x++) if (is_land(cell(x, y)) && !seen[x, y]) {
    islet++
    for (dy = -1; dy <= 1; dy++) for (dx = -1; dx <= 1; dx++) {
      if (!dx && !dy) continue
      nx = x + dx; ny = y + dy
      c = (nx < 0 || ny < 0 || nx >= 188 || ny > 130) ? "O" : cell(nx, ny)
      if (is_land(c) && seen[nx, ny]) islet_touch++
      if (!is_land(c) && !is_water(c)) islet_touch++
    }
  }
  if (islet < 20 || islet_touch) { print "islet FAIL cells=" islet " touches_main=" islet_touch; f = 1 }
  else print "islet PASS cells=" islet " touches_main=0"
  edge = 0
  for (y = 0; y <= 130; y++) for (x = 0; x < 188; x++) if (is_land(cell(x, y))) {
    if (x < 15 || y < 15 || x > 172 || y > 115) edge++
  }
  if (edge) { print "margin FAIL land_cells=" edge; f = 1 } else print "margin PASS land_within_15=yes"
  badt = 0; dup = 0
  for (i = 1; i <= nt; i++) {
    c = cell(tx[i], ty[i])
    if (!ok_tree[tk[i]] || !is_land(c) || c == "#" ) badt++
    if (tx[i] >= 37 && tx[i] <= 150 && ty[i] >= 37 && ty[i] <= 93) badt++
    if (occ[tx[i], ty[i]]++) dup++
  }
  bada = 0
  for (i = 1; i <= na; i++) {
    c = cell(ax[i], ay[i])
    if (!ok_an[ak[i]] || !is_land(c) || c == "#") bada++
    if (ax[i] >= 37 && ax[i] <= 150 && ay[i] >= 37 && ay[i] <= 93) bada++
    if (occ[ax[i], ay[i]]) bada++
  }
  if (nt < 20 || nt > 30 || badt || dup) { print "trees FAIL n=" nt " bad=" badt " dup=" dup; f = 1 }
  else print "trees PASS n=" nt " bad=0 dup=0"
  if (na < 6 || na > 10 || bada) { print "animals FAIL n=" na " bad=" bada; f = 1 }
  else print "animals PASS n=" na " bad=0"
  if (f) exit 1
}
