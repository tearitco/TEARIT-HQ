# SPRITES.txt with 3 sections civ_settler_b civ_warrior_b civ_phalanx_b; each must be a WALK FRAME of orig_<name>.txt: valid like judge.sh AND differ from the original in 6..35 percent of the cells (legs/arms moved), same top 10 rows
NEED=3 sh judge.sh || exit 1
awk 'FNR==NR{next} 1' /dev/null SPRITES.txt >/dev/null
for n in settler warrior phalanx; do awk -v N="civ_${n}_b" '/^=== /{on=($2==N); next} on&&!/^#/&&NF{print}' SPRITES.txt > new_$n.txt; d=$(paste -d'\n' orig_$n.txt new_$n.txt | awk 'NR%2==1{a=$0;next}{for(i=1;i<=32;i++) if(substr(a,i,1)!=substr($0,i,1)) c++; t+=32} END{printf "%d", c*100/t}'); echo "$n diff=$d"; [ "$d" -ge 6 ] && [ "$d" -le 35 ] || { echo "FAIL $n walk diff $d%"; exit 1; }; done; echo OK
