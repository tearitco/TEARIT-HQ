BEGIN { FS = "[ ]*[|][ ]*" }
function wc(s,   a) { return split(s, a, " ") }
/^BEAT/ { n++; if ($2 != n || $3 != (n == 1 ? 8 : n == 2 ? 7 : 5)) bad = 1
  if (wc($4) < 3 || wc($4) > 10 || wc($5) < 4 || wc($5) > 20) bad = 1
  kw = (n == 1) ? "mushroom" : (n == 2) ? "bigger" : "trade"; if (index(tolower($5), kw) == 0) bad = 1
  if ($0 ~ /[^ -~]/) bad = 1 }
/^CARD/ { m++; if (wc($2) < 6 || wc($2) > 14 || index(tolower($2), "terumon") == 0 || $2 ~ /[^ -~]/) bad = 1 }
/^#/ { c++ }
END { if (n != 3 || m != 1 || bad || c < 3) exit 1 }
