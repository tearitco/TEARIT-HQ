set -e
gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o hr hgt_read_op.c -lm
test "$(./hr t3.hgt 10 20 3 10.0 20.0)" = "ELEV 700"
test "$(./hr t3.hgt 10 20 3 11.0 21.0)" = "ELEV 300"
test "$(./hr t3.hgt 10 20 3 10.5 20.5)" = "ELEV 500"
test "$(./hr t3.hgt 10 20 3 11.0 20.0)" = "ELEV 100"
ok=0; ./hr t3.hgt 10 20 3 10.5 21.0 > o1 || ok=$?; test "$ok" = 3; test "$(cat o1)" = VOID
ok=0; ./hr t3.hgt 10 20 3 12.0 20.5 > o2 || ok=$?; test "$ok" = 2; test ! -s o2
ok=0; ./hr t3.hgt 10 20 4 10.5 20.5 > o3 || ok=$?; test "$ok" = 2; test ! -s o3
echo JUDGE_OK
