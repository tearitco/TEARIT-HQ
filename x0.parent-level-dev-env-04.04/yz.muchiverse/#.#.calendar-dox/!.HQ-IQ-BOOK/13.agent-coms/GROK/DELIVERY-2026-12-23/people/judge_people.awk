# judge_people.awk (2026-12-23, claude): the judge of Grok job 1. Usage: awk -f judge_people.awk roster.pdl voices.kmap chat.pdl   Prints FAIL lines, then JUDGE OK or JUDGE FAILED n.
function trim(s) { gsub(/^ +| +$/, "", s); return s }
function bad(m) { print "FAIL " m; nf++ }
BEGIN { FS = "|" }
FNR == 1 { fileno++ }
/^#/ || /^[ ]*$/ { next }
fileno == 1 && $1 ~ /^PERSON/ {
  n++; id = trim($2); name = trim($3); sex = trim($4); slot = trim($5); voice = trim($9); spawn = trim($10)
  if (NF != 10) bad("roster row " n " has " NF " fields, not 10")
  if (id != tolower(name)) bad(id " id is not the lowercase name " name)
  if (id ~ /[0-9#]/ || name ~ /[0-9#]/ || tolower(name) ~ /pal/) bad(name " has a digit, # or pal")
  if (name !~ /^[A-Z][a-z]+$/) bad(name " is not a plain capitalised first name")
  if (name == "Kai" || name == "Leo" || name == "Mia" || name == "Zoe") bad(name " is one of the OLD four")
  if (sex != "M" && sex != "F") bad(id " sex " sex)
  if (sex == "M" && slot != 0) bad(id " male needs slot 0"); if (sex == "F" && slot != 1) bad(id " female needs slot 1")
  if (voice != "huum-" id) bad(id " voice key must be huum-" id " not " voice)
  if (spawn != "h" (n + 1)) bad(id " spawn must be h" (n + 1) " not " spawn)
  for (c = 6; c <= 8; c++) { v = trim($c); if (v !~ /^[0-9]+,[0-9]+,[0-9]+$/) bad(id " colour field " c " is " v); else { split(v, r, ","); for (k = 1; k <= 3; k++) if (r[k] > 255) bad(id " colour over 255") } }
  if (seenid[id]++) bad("duplicate id " id); if (seenname[name]++) bad("duplicate name " name)
  combo = trim($7) "/" trim($8); if (seencombo[combo]++) bad(id " same top and bottom as another person")
  sx[id] = sex; if (sex == "M") nm++; else nfm++
  next
}
fileno == 2 && $1 ~ /^KMAP/ {
  nk++; key = trim($2); kv = trim($3); lang = trim($4); if (NF != 4) bad("kmap row " nk " fields " NF)
  if (lang != "en-us") bad(key " language " lang); if (kv !~ /^(am|bm|af|bf)_[a-z]+$/) bad(key " voice " kv " is not a Kokoro english name")
  if (seenv[kv]++) bad("voice " kv " used twice"); kmap[key] = kv
  next
}
fileno == 3 && $1 ~ /^LINE/ {
  l++; id = trim($2); kind = trim($3); text = trim($4); if (NF != 4) bad("line row " l " has " NF " fields (a pipe inside the text?)")
  if (!(id in sx)) bad("line for unknown person " id); if (kind != "hi" && kind != "re" && kind != "idle") bad(id " kind " kind)
  cnt[id, kind]++; w = split(text, ww, " "); if (w < 3 || w > 14) bad(id " line of " w " words: " text)
  if (text ~ /[^A-Za-z .,?!']/) bad(id " has a character outside letters and . , ? ! ': " text)
  if (text ~ /[0-9]/) bad(id " digit in " text); if (seenl[tolower(text)]++) bad("repeated line: " text)
  for (p in sx) { if (index(tolower(text), tolower(substr(p, 1, 1) substr(p, 2))) > 0 && length(p) > 2 && text ~ ("[ ]" toupper(substr(p, 1, 1)) substr(p, 2))) bad("a line names " p ": " text) }
  next
}
END {
  if (n != 8) bad("roster has " n " people, not 8"); if (nm != 4 || nfm != 4) bad("needs 4 M and 4 F, has " nm "/" nfm)
  if (nk != 8) bad("kmap has " nk " rows, not 8")
  for (id in sx) { key = "huum-" id; if (!(key in kmap)) bad(id " has no kmap row"); else { pre = substr(kmap[key], 2, 1) == "m" ? "M" : "F"; if (pre != sx[id]) bad(id " is " sx[id] " but voice " kmap[key] " is " pre) }
    if (cnt[id, "hi"] != 3) bad(id " hi lines " cnt[id, "hi"] + 0); if (cnt[id, "re"] != 3) bad(id " re lines " cnt[id, "re"] + 0); if (cnt[id, "idle"] != 4) bad(id " idle lines " cnt[id, "idle"] + 0) }
  if (l != 80) bad("lines " l ", not 80")
  if (nf) print "JUDGE FAILED " nf; else print "JUDGE OK"
}
