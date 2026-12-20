s=$(grep -c '^SHOT | ' FILM-SCRIPT.md); j=$(grep -c '^JA | ' FILM-SCRIPT.md)
[ "$s" = 12 ] && [ "$j" = 12 ] || { echo "FAIL shots=$s ja=$j"; exit 1; }
awk -F ' [|] ' '/^SHOT \| /{n=split($4,w," "); if(n>22){print "FAIL long shot " $2; bad=1}} END{exit bad}' FILM-SCRIPT.md || exit 1
grep '^SHOT | ' FILM-SCRIPT.md | awk -F ' [|] ' '{print $3}' | while read p; do grep -q "$p" facts.txt || { echo "FAIL photo $p"; exit 1; }; done
echo OK
