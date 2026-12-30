BEGIN { FS = "[ ]*[|][ ]*" }   # the judge sets its own separator: it must give the same answer however it is called
BEGIN { col["explorer"] = 5; col["hoarder"] = 6; col["gambler"] = 7; col["haggler"] = 8; col["collector"] = 9
  want["r1"] = "Mags haggler"; want["r2"] = "Pico hoarder"; want["r3"] = "Dax gambler"; want["r4"] = "Wren explorer"; want["r5"] = "Odo collector" }
/^RIVAL/ { n++; if (want[$2] != $3 " " $4) bad = 1; if (!($4 in col)) { bad = 1; next }
  own = col[$4]
  for (c = 5; c <= 9; c++) { if ($c !~ /^[0-9]+$/) { bad = 1; continue } v = $c + 0; if (v > 100) bad = 1
    if (c == own) { if (v < 80) bad = 1 } else { if (v < 5 || v > 40) bad = 1 } }
  w = split($10, W, " "); if (w < 4 || w > 14) bad = 1 }
/^#/ { k++ }
END { if (n != 5 || bad || k < 3) exit 1 }
