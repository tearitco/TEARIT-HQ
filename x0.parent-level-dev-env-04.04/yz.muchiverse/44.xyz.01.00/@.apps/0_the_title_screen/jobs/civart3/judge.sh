# SPRITES.txt: sections "=== <name>" then 20..29 rows of exactly 32 chars from the palette; each section needs >=18% opaque cells and the civ colour letter J
awk 'function fin(){ if(name==""){return} if(rows<20||rows>29){print "FAIL " name " rows=" rows; bad=1} else if(opq*100/(rows*32)<18){print "FAIL " name " too empty"; bad=1} else if(!hasJ){print "FAIL " name " no J civ colour"; bad=1} else ok++ }
/^=== /{fin(); name=$2; rows=0; opq=0; hasJ=0; next}
/^#/||/^$/{next}
{ if(name==""){next} if(length($0)!=32||$0!~/^[.HKDhLSAsWeBNGgRYZTCPpOoJ]+$/){print "FAIL " name " bad row: " $0; bad=1} rows++; n=gsub(/[^.]/,"&"); opq+=n; if($0~/J/)hasJ=1 }
END{fin(); print "sprites_ok=" ok+0; exit (bad||ok<NEED)}' NEED="$NEED" SPRITES.txt
