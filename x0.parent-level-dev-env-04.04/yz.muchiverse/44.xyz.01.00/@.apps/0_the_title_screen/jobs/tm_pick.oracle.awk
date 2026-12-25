# INDEPENDENT oracle for rival_pick_op (written by the supervisor, not the worker): score = weight(style)*10 + (djb2 of "seed:verb" mod 2^32) mod 10; the highest score wins, ties go to the first verb in the list.
BEGIN { FS = " [|] "; split("explore hoard gamble haggle collect", S, " "); for (i = 1; i < 128; i++) ord[sprintf("%c", i)] = i
  nv = split("sell:haggle,keep:hoard,bet:gamble,roam:explore,swap:collect", V, ",") }
/^RIVAL/ { for (i = 1; i <= 5; i++) w[$2, S[i]] = $(4 + i); id[++n] = $2 }
function noise(s,   h, k) { h = 5381; for (k = 1; k <= length(s); k++) h = (h * 33 + ord[substr(s, k, 1)]) % 4294967296; return h % 10 }
END { ns = split("1 7 42 99", SD, " ")
  for (r = 1; r <= n; r++) for (q = 1; q <= ns; q++) { best = -1; pick = ""
    for (j = 1; j <= nv; j++) { split(V[j], P, ":"); sc = w[id[r], P[2]] * 10 + noise(SD[q] ":" P[1]); if (sc > best) { best = sc; pick = P[1] } }
    print pick } }
