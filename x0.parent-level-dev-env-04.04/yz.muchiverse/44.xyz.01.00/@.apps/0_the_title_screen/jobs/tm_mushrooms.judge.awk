BEGIN { FS = "[ ]*[|][ ]*" }   # the judge sets its own separator: it must give the same answer however it is called
BEGIN { split("hp atk def mat mdf agi luk", L, " "); for (i in L) okst[L[i]] = 1 }
/^MUSHROOM/ { n++; id[n] = $2; kind[n] = $4; nm[$3]++; if (nm[$3] > 1) bad = 1
  if (!($5 in okst) || !($7 in okst) || $5 == $7) bad = 1
  if ($4 == "good" && !($6 ~ /^\+[1-3]$/ && $8 ~ /^\+[12]$/)) bad = 1
  if ($4 == "bad" && !($6 ~ /^-[1-3]$/ && $8 ~ /^-[12]$/)) bad = 1
  if ($4 == "weird" && !($6 == "0" && $8 == "0")) bad = 1
  w = split($9, W, " "); if (w < 2 || w > 12) bad = 1 }
/^#/ { c++ }
END { if (n != 6 || bad || c < 3) exit 1
  if (id[1] != "m1" || id[6] != "m6") exit 1
  if (kind[1] != "good" || kind[2] != "good" || kind[3] != "bad" || kind[4] != "bad" || kind[5] != "weird" || kind[6] != "weird") exit 1 }
