set -e
gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ps place_search_op.c
test "$(./ps places.pdl san)" = "MATCH san_francisco_bay 37.77 -122.40"
test "$(./ps places.pdl 'NEW YORK')" = "MATCH new_york 40.71 -74.01"
test "$(./ps places.pdl ro)" = "MATCH rome 41.90 12.50"
test "$(./ps places.pdl '41.9, 12.5')" = "COORD 41.9 12.5"
test "$(./ps places.pdl a | wc -l)" -ge 8
ok=0; ./ps places.pdl zzz > o1 || ok=$?; test "$ok" = 1; test ! -s o1
ok=0; ./ps places.pdl '91,0' > o2 || ok=$?; test "$ok" = 2; test ! -s o2
ok=0; ./ps nofile.pdl a > o3 2>/dev/null || ok=$?; test "$ok" = 2
ok=0; ./ps places.pdl '' > o4 2>/dev/null || ok=$?; test "$ok" = 2
echo JUDGE_OK
