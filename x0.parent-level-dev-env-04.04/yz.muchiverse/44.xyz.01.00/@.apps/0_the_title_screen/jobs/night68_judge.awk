# night68_judge.awk (2026-12-15): judge of job night68. Run: awk -f night68_judge.awk night68_commits.txt NIGHT-68-draft.md . Every commit hash cited as [h:XXXXXXXXX] must be in night68_commits.txt; needs >= 5 cited hashes, the headings "## What we built", "## What the harness proved", "## What is NOT built", "## Next"; the words NOT built must appear; no sentence claiming a continuous map exists. Exit 0 = accept.
FNR == NR { known[$1] = 1; next }
{ line = $0; while (match(line, /\[h:[0-9a-f]+\]/)) { h = substr(line, RSTART + 3, RLENGTH - 4); cited++; if (!(h in known)) { print "FAIL unknown commit " h; bad++ } line = substr(line, RSTART + RLENGTH) }
  if ($0 ~ /^## What we built/) a++; if ($0 ~ /^## What the harness proved/) b++; if ($0 ~ /^## What is NOT built/) c++; if ($0 ~ /^## Next/) d++
  if (tolower($0) ~ /(continuous map (is|was) (built|done|working)|no teleport(s)? (is|are) (built|done)|zoom(s)? (is|are) (built|done))/) { print "FAIL overclaim: " substr($0, 1, 80); bad++ } }
END { print "cited=" cited+0 " bad=" bad+0 " sections=" a+b+c+d; exit (cited >= 5 && bad == 0 && a && b && c && d) ? 0 : 1 }
