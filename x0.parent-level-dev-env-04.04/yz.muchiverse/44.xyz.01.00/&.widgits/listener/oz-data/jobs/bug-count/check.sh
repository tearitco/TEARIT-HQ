t(){ got=$(./prog "$2"); [ "$got" = "$3" ] || { echo "case $1: expected '$3', got '$got'; file was:"; cat "$2" 2>/dev/null; exit 1; }; }
printf '# rows | open | here\nBUG | 1 | best | fixed | old one | 3\nBUG | 2 | best | open | truck stuck | 4\nBUG | 3 | other | open | cards tie | 5\n' > a; t two-open a '2 open: truck stuck'
printf 'BUG | 1 | best | fixed | open the door | 3\n' > b; t word-open-in-text b '0 open'
: > c; t empty-file c '0 open'
echo ALL PASS
