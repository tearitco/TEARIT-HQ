# mv_layers_judge.awk (2026-12-15): anatomy layer judge. With -v P=<prefix>: every one of the layers skin, muscle, bone, organ, vessel must have shapes named <P>_<layer>_*, with at least 8 skin, 10 muscle, 40 bone, 8 organ and 20 vessel shapes. Exit 0 = accept.
BEGIN { FS = " [|] " }
$1 ~ /^(BOX|CYL|SEG|PRISM)$/ { n = split($2, a, "_"); if (a[1] == P) c[a[2]]++ }
END { exit (c["skin"] >= 8 && c["muscle"] >= 10 && c["bone"] >= 40 && c["organ"] >= 8 && c["vessel"] >= 20) ? 0 : 1 }
