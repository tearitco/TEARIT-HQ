#!/bin/sh
# Compiles every ops/*.c into ops/+x, so a fresh copy of the house can run it (compiled programs are in no branch; compile-runner.sh finds this file).
cd "$(dirname "$0")/.." || exit 1
mkdir -p ops/+x; rc=0
for f in ops/*.c; do
    n=$(basename "$f" .c); libs=-lm
    grep -q '#include <png.h>' "$f" && libs="-lpng -lz -lm"
    nice -n 15 gcc -std=gnu11 -O2 -o "ops/+x/$n.+x" "$f" $libs || { echo "FAILED $n"; rc=1; }
done
exit $rc
