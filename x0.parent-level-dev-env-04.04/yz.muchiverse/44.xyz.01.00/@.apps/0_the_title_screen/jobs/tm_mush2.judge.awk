# input: mushrooms.pdl (the first six) then mushrooms2.pdl (the 20 new ones)
BEGIN { FS = "[ ]*[|][ ]*"; split("hp atk def mat mdf agi luk", L, " "); for (i in L) okst[L[i]] = 1 }
FNR == NR { if ($1 == "MUSHROOM") seen[$3] = 1; next }
/^MUSHROOM/ { n++; want = "m" (n + 6); if ($2 != want) bad = 1
  if (seen[$3]) bad = 1; seen[$3] = 1
  if (!($5 in okst) || !($7 in okst) || $5 == $7) bad = 1; cnt[$5]++; cnt[$7]++
  k = (n <= 8) ? "good" : (n <= 14) ? "bad" : "weird"; if ($4 != k) bad = 1
  if (k == "good" && !($6 ~ /^\+[1-3]$/ && $8 ~ /^\+[12]$/)) bad = 1
  if (k == "bad" && !($6 ~ /^-[1-3]$/ && $8 ~ /^-[12]$/)) bad = 1
  if (k == "weird" && !($6 == "0" && $8 == "0")) bad = 1
  w = split($9, W, " "); if (w < 2 || w > 12) bad = 1; if ($9 ~ /[^ -~]/) bad = 1 }
/^#/ { c++ }
END { for (i in L) if (cnt[L[i]] < 2) bad = 1
  if (n != 20 || bad || c < 3) exit 1 }
