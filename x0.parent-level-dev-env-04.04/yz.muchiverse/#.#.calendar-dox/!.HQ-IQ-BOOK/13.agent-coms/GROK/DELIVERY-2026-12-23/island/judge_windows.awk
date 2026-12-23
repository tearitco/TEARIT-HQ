# Scratch judge. argv: windows.pdl map.txt. Exit 1 on FAIL.
FNR == NR && $0 !~ /^#/ && $0 != "" {
  split($0, fld, " \\| ")
  if (fld[1] != "WINDOW") next
  n++
  x[n] = fld[2] + 0; y[n] = fld[3] + 0; note[n] = fld[4]
  next
}
FNR != NR { map[FNR - 1] = $0; if (length($0) > W) W = length($0); H = FNR }
END {
  minx = W; maxx = 0; miny = H; maxy = 0
  for (yy = 0; yy < H; yy++) for (xx = 0; xx < W; xx++) {
    c = substr(map[yy], xx + 1, 1)
    if (c != "W") {
      if (xx < minx) minx = xx
      if (xx > maxx) maxx = xx
      if (yy < miny) miny = yy
      if (yy > maxy) maxy = yy
    }
    if (c == "d") { nd++; dx[nd] = xx; dy[nd] = yy }
  }
  x0 = minx - 1; x1 = maxx + 1; y0 = miny - 1; y1 = maxy + 1
  notw = 0; door = 0; corner = 0; adj = 0
  north = 0; south = 0; west = 0; east = 0; shared = 0
  for (i = 1; i <= n; i++) {
    c = substr(map[y[i]], x[i] + 1, 1)
    if (c != "W") notw++
    if (c == "d") door++
    if (note[i] ~ /exterior/) {
      if ((y[i] == y0 || y[i] == y1) && (x[i] <= x0 + 2 || x[i] >= x1 - 2)) corner++
      if ((x[i] == x0 || x[i] == x1) && (y[i] <= y0 + 2 || y[i] >= y1 - 2)) corner++
    }
    for (j = i + 1; j <= n; j++) {
      ax = x[i] - x[j]; if (ax < 0) ax = -ax
      ay = y[i] - y[j]; if (ay < 0) ay = -ay
      if (ax <= 1 && ay <= 1) adj++
    }
    for (k = 1; k <= nd; k++) {
      ax = x[i] - dx[k]; if (ax < 0) ax = -ax
      ay = y[i] - dy[k]; if (ay < 0) ay = -ay
      if (ax <= 2 && ay <= 2) door++
    }
    if (note[i] ~ /north/) north++
    else if (note[i] ~ /south/) south++
    else if (note[i] ~ /west/) west++
    else if (note[i] ~ /east/) east++
    else shared++
  }
  f = 0
  if (notw || door || corner || adj || n < 1) {
    print "windows FAIL n=" n " not_W=" notw " near_door=" door " corner=" corner " adjacent=" adj
    f = 1
  } else print "windows PASS n=" n " not_W=0 near_door=0 corner=0 adjacent=0"
  print "counts north=" north " south=" south " west=" west " east=" east " shared=" shared
  if (shared < 1) { print "shared FAIL shared=0"; f = 1 } else print "shared PASS shared=" shared
  if (f) exit 1
}
