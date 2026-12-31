t(){ got=$(./prog "$2" 90); [ "$got" = "$3" ] || { echo "case $1: expected $3, got '$got'; file was:"; cat "$2" 2>/dev/null; exit 1; }; }
now=$(date +%s)
printf '%s|claude|hi\n' $now > a; t fresh-talk a no
printf '100|claude|hi\n' > b; t old-talk b yes
printf '100|claude|hi\n%s|said-cursword|~ hmm ~\n' $now > c; t hum-does-not-count c yes
printf '100|claude|hi\n%s|said-cursword|hello there\n' $now > d; t cursword-words-count d no
printf '%s|claude|a|b|c\n' $now > e; t pipes-in-text e no
t missing-file nofile yes
echo ALL PASS
