#!/bin/sh
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$HERE/+x"
gcc -std=gnu11 -Wall -Wextra -Wno-format-truncation -Wno-misleading-indentation -O2 -o "$HERE/+x/exchange_manager.+x" "$HERE/exchange_manager.c" -lm
gcc -std=gnu11 -Wall -Wextra -Wno-format-truncation -Wno-misleading-indentation -O2 -o "$HERE/+x/exchange_chart.+x" "$HERE/exchange_chart.c" -lm
gcc -std=gnu11 -O2 -o "$HERE/+x/xch_drive.+x" "$HERE/xch_drive.c" -lX11 /usr/lib/x86_64-linux-gnu/libXtst.so.6 || echo "xch_drive not built (needs libX11-dev and libXtst)"
echo "OK $HERE/+x/exchange_manager.+x and exchange_chart.+x"
# the test chains need the house chain programs (custody, see ../DESIGN.md)
CH="$HERE/../../../041.pal-chain⛓️"; mkdir -p "$CH/ops/+x"
for o in create_wallet login balance send miner new faucet escrow; do [ -x "$CH/ops/+x/chain_$o.+x" ] || gcc -O2 -o "$CH/ops/+x/chain_$o.+x" "$CH/ops/chain_$o.c" -lcrypto; done
