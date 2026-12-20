set -e
gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o cp civ_planet_op.c -lm
rm -f led.txt
test "$(./cp found cells.txt 11 5 rules.pdl led.txt a 5 5)" = "FOUND a 5 5"
test "$(wc -l < led.txt)" = 1
ok=0; ./cp found cells.txt 11 5 rules.pdl led.txt b 6 5 > o1 || ok=$?; test "$ok" = 5; test "$(cat o1)" = "fail gap"
ok=0; ./cp found cells.txt 11 5 rules.pdl led.txt b 5 6 > o2 || ok=$?; test "$ok" = 5
ok=0; ./cp found cells.txt 11 5 rules.pdl led.txt b 5 5 > o2b || ok=$?; test "$ok" = 5
test "$(wc -l < led.txt)" = 1
test "$(./cp found cells.txt 11 5 rules.pdl led.txt b 9 5)" = "FOUND b 9 5"
ok=0; ./cp found cells.txt 11 5 rules.pdl led.txt b 5 1 > o3 || ok=$?; test "$ok" = 4; test "$(cat o3)" = "fail sea"
ok=0; ./cp found cells.txt 11 5 rules.pdl led.txt a 1 1 > o4 || ok=$?; test "$ok" = 3; test "$(cat o4)" = "fail off"
ok=0; ./cp found cells.txt 11 5 rules_nogap.pdl led.txt a 5 9 > o5 || ok=$?; test "$ok" = 2; test ! -s o5
ok=0; ./cp found cells.txt 11 5 rules.pdl led.txt 'a b' 5 9 > o6 || ok=$?; test "$ok" = 2
ok=0; ./cp found cells.txt 11 5 rules.pdl led.txt a 11 5 > o7 || ok=$?; test "$ok" = 2
test "$(wc -l < led.txt)" = 2
./cp cities led.txt > cl; test "$(sed -n 1p cl)" = "CITY a 5 5"; test "$(sed -n 2p cl)" = "CITY b 9 5"; test "$(sed -n 3p cl)" = "n=2"
test "$(./cp cities nofile.txt)" = "n=0"
test "$(./cp found cells.txt 11 5 rules.pdl led.txt c 5 9)" = "FOUND c 5 9"
echo JUDGE_OK
