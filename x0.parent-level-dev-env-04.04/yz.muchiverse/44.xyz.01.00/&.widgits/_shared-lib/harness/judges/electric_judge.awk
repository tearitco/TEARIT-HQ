# electric_judge.awk (2026-12-24): the judge of the huum power data. awk -v MODE=cover -f electric_judge.awk huum-interior.pdl electric.pdl   -> MISSING <kind> per furniture kind with no ELECTRIC row, then `KINDS n MISSING m`
#                                                                  awk -v MODE=rows  -f electric_judge.awk electric.pdl                       -> BADCLASS / BADWATTS / SOURCE-WITHOUT-POWER / NONE-WITH-WATTS per bad row, then `ROWS n BAD b`
BEGIN { FS = " [|] " }
MODE == "cover" && FNR == NR { if ($1 == "ITEM") { if (!($3 in need)) nk++; need[$3] = 1 } next }
MODE == "cover" && $1 == "ELECTRIC" { have[$2] = 1 }
MODE == "rows" && $1 == "ELECTRIC" {
    c = $3
    if (c != "none" && c != "load" && c != "light" && c != "source" && c != "control" && c != "water" && c != "wire") { print "BADCLASS " $2; b++ }
    if ($4 !~ /^[0-9]+$/) { print "BADWATTS " $2; b++ }
    else if (c == "source" && $4 + 0 <= 0) { print "SOURCE-WITHOUT-POWER " $2; b++ }
    else if (c == "none" && $4 + 0 != 0) { print "NONE-WITH-WATTS " $2; b++ }
    n++
}
END {
    if (MODE == "cover") { for (k in need) if (!(k in have)) { print "MISSING " k; m++ } print "KINDS " nk " MISSING " (m + 0) }
    else print "ROWS " n " BAD " (b + 0)
}
