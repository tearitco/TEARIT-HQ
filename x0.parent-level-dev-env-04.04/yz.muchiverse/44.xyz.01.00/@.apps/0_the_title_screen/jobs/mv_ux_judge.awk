# mv_ux_judge.awk (2026-12-15): judge of job mv_ux. Run as: awk -v FILES="a.pdl b.c ..." -f mv_ux_judge.awk UX-FRAMEWORK-draft.md   in the folder that holds copies of the input files.
# Every line of the draft that starts with "EVIDENCE | " must be "EVIDENCE | <file> | <quote>": <file> one of FILES, <quote> (8 to 220 chars, no pipe) found VERBATIM in that file. Needs: >= 30 evidence lines from >= 6 distinct files; the section headings "## 1." to "## 8."; a line that starts "UNKNOWN |" at least 3 times (what the evidence does NOT show). Exit 0 = accept. Prints each failure.
BEGIN { n = split(FILES, F, " "); for (i = 1; i <= n; i++) { t = ""; while ((getline l < F[i]) > 0) t = t l "\n"; close(F[i]); T[F[i]] = t; ok[F[i]] = 1 } FS = " [|] " }
/^EVIDENCE \| / { total++; f = $2; q = $3; for (k = 4; k <= NF; k++) q = q " | " $k; gsub(/^[ \t"`]+|[ \t"`]+$/, "", q)
  if (!(f in ok)) { print "FAIL unknown file: " f; bad++; next }
  if (length(q) < 8 || length(q) > 220) { print "FAIL quote length (" length(q) "): " substr(q, 1, 60); bad++; next }
  if (index(T[f], q) == 0) { print "FAIL quote not in " f ": " substr(q, 1, 80); bad++; next }
  used[f]++ }
/^## [1-8]\./ { sec++ }
/^UNKNOWN \| / { unk++ }
END { for (f in used) files++
  print "evidence=" total " bad=" bad+0 " files=" files+0 " sections=" sec+0 " unknown=" unk+0
  exit (total >= 30 && bad == 0 && files >= 6 && sec >= 8 && unk >= 3) ? 0 : 1 }
