# gamekeys_listed.awk (2026-12-08, D235): awk -f this <rmmc keybinds.pdl> <editor keybinds.pdl>. Prints MISSING <name> <code> for every GAMEKEY of the first file (Enter 13 and Esc 27 excepted: the engine gives them possess and release meanings) whose code is not a GAMEKEY row of the second. The engine forwards a key to the game ONLY when its code is a GAMEKEY row of the editor's file (bv_menu_input.c pdl_gamekey), and a forwarded key is not also a camera key.
FNR == 1 { fileno++ }
/^GAMEKEY[ \t]*\|/ { split($0, f, "|"); k = f[2]; v = f[3]; gsub(/[ \t]/, "", k); sub(/#.*/, "", v); gsub(/[ \t]/, "", v); v += 0; if (fileno == 1) want[k] = v; else have[v] = 1 }
END { for (k in want) if (want[k] != 13 && want[k] != 27 && !(want[k] in have)) print "MISSING " k " " want[k] }
