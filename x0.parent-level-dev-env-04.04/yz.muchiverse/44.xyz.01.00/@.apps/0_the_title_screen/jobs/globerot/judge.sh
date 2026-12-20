set -e
gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o rot globe_rot_op.c -lm
t() { r=$(./rot $1); [ "$r" = "$2" ] || { echo "FAIL rot $1 => $r (want $2)"; exit 1; }; }
t "0 1 0 1 2 3" "LOCAL 1.000 2.000 3.000"
t "1 0 0 1 0 0" "LOCAL 0.000 1.000 0.000"
t "1 0 0 0 1 0" "LOCAL -1.000 0.000 0.000"
t "0 0 1 0 0 1" "LOCAL 0.000 1.000 0.000"
t "0 0 2 0 0 5" "LOCAL 0.000 5.000 0.000"
./rot 1 2 3 >/dev/null 2>&1 && { echo "FAIL bad argc accepted"; exit 1; } || true
echo OK
