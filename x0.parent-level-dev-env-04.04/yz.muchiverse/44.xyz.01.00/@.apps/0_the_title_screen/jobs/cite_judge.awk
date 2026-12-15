# cite_judge.awk (2026-12-15): the REUSABLE judge for any free-worker REPORT that must be evidence-backed (generalised from mv_ux_judge.awk and night68_judge.awk; use it instead of writing a new one).
# Run in the folder that holds copies of the input files:  awk -v FILES="a.c b.pdl" -v MINEV=10 -v MINFILES=3 -v MINFIND=3 -f cite_judge.awk REPORT.md
# Every line "EVIDENCE | <file> | <quote>": <file> must be in FILES and <quote> (8 to 220 chars, no pipe) must occur VERBATIM in it. Every line "FINDING | <kind> | <one sentence>" counts as a finding (kind: immodular, inefficient, suspicious, ok, unknown). Needs >= MINEV evidence lines from >= MINFILES files and >= MINFIND findings. Exit 0 = accept; prints each failure.
BEGIN { n = split(FILES, F, " "); for (i = 1; i <= n; i++) { t = ""; while ((getline l < F[i]) > 0) t = t l "\n"; close(F[i]); T[F[i]] = t; ok[F[i]] = 1 } FS = " [|] " }
/^EVIDENCE \| / { total++; f = $2; q = $3; for (k = 4; k <= NF; k++) q = q " | " $k; gsub(/^[ \t"`]+|[ \t"`]+$/, "", q)
  if (!(f in ok)) { print "FAIL unknown file: " f; bad++; next }
  if (length(q) < 8 || length(q) > 220) { print "FAIL quote length: " substr(q, 1, 60); bad++; next }
  if (index(T[f], q) == 0) { print "FAIL quote not in " f ": " substr(q, 1, 80); bad++; next }
  used[f]++ }
/^FINDING \| / { find++ }
END { for (f in used) files++; print "evidence=" total+0 " bad=" bad+0 " files=" files+0 " findings=" find+0
  exit (total >= MINEV && bad == 0 && files >= MINFILES && find >= MINFIND) ? 0 : 1 }
