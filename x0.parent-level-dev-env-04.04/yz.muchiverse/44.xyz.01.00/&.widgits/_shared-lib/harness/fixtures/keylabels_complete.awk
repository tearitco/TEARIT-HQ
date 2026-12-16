# keylabels_complete.awk (2026-12-08, D236): awk -f this <keybinds.pdl> <keylabels.pdl>. Prints NOLABEL <gamekey name> for every GAMEKEY row of the first file that has no KEYLABEL row in the second (a `-` description counts as labelled: it is a deliberate hide).
FNR == 1 { fileno++ }
/^GAMEKEY[ \t]*\|/ && fileno == 1 { split($0, f, "|"); k = f[2]; gsub(/[ \t]/, "", k); want[k] = 1 }
/^KEYLABEL[ \t]*\|/ && fileno == 2 { split($0, f, "|"); k = f[2]; gsub(/[ \t]/, "", k); have[k] = 1 }
END { for (k in want) if (!(k in have)) print "NOLABEL " k }
