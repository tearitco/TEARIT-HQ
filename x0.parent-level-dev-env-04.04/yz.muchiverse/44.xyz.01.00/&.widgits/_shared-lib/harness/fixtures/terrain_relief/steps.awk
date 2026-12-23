# steps.awk (2026-12-23): reads a relief grid on stdin and counts CLIFFS = pairs of side-by-side land cells whose levels differ by more than 1, the letters of the terrain_relief fixture config
# (G 1, P 0, Q -1, B -2, F 1, S 0, T -1). House cells W and water O, H are skipped. Prints cliffs=<n> levels=<distinct levels seen> top=<cells at level 1> rows=<n>.
BEGIN { lv["G"]=1; lv["P"]=0; lv["Q"]=-1; lv["B"]=-2; lv["F"]=1; lv["S"]=0; lv["T"]=-1 }
{ row[NR]=$0; w=length($0) }
END { c=0; top=0
  for (y=1; y<=NR; y++) for (x=1; x<=w; x++) { a=substr(row[y],x,1); if (!(a in lv)) continue; seen[lv[a]]=1; if (lv[a]==1) top++
    if (x<w) { b=substr(row[y],x+1,1); if (b in lv) { d=lv[a]-lv[b]; if (d<0) d=-d; if (d>1) c++ } }
    if (y<NR) { b=substr(row[y+1],x,1); if (b in lv) { d=lv[a]-lv[b]; if (d<0) d=-d; if (d>1) c++ } } }
  n=0; for (k in seen) n++
  print "cliffs=" c " levels=" n " top=" top " rows=" NR }
