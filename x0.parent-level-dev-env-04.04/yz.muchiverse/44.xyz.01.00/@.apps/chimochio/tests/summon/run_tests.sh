#!/bin/sh
# Scratch assert harness for chim_summon_op (build31). Not a house harness.
set -u
cd /tmp/opencode/chim-build31 || exit 99
MAP="/home/debil/Desktop/github/TEARIT-HQ/x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00/@.apps/piececraft-hq/pieces/system/maps/tsots-alpha/map071"
LIVE_RULES="/home/debil/Desktop/github/TEARIT-HQ/x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00/@.apps/chimochio/rules.pdl"
OP="./chim_summon_op"
mkdir -p fixtures
# rules fixture: copy of live rules.pdl + spec 3.2 rows appended verbatim.
# NOTE (READ): live rules.pdl already contains the 3.2 block at its tail
# (lines ~160-178 at build30 time); appending again per task instruction
# creates duplicate rows. Lookup is first-match, duplicates are valid 0
# duration / same tiles, so behaviour is unchanged; documented here.
cp "$LIVE_RULES" fixtures/rules.pdl
cat >> fixtures/rules.pdl <<'EOF'
RULE | chest | 18,23 | prize=summon
RULE | chest | 11,27 | prize=key
RULE | chest | 11,30 | prize=key
RULE | chest | 19,34 | prize=key
RULE | chest | 7,23  | prize=random
RULE | chest | 18,34 | prize=random
RULE | chest | 7,34  | prize=random
RULE | chest | 34,35 | prize=logistics
RULE | summon | race_car            | sheet=Vehicle       | char=5 | kind=ground | home=35,22
RULE | summon | air_ship            | sheet=Vehicle       | char=3 | kind=fly    | home=29,21
RULE | summon | dragon              | sheet=$BigMonster2  | char=0 | kind=fly    | home=33,39
RULE | summon | god_delusion        | sheet=$BigMonster2  | char=0 | kind=ground | home=34,39
RULE | summon | beast_666           | sheet=$BigMonster2  | char=0 | kind=ground | home=34,19
RULE | summon | nihilator           | sheet=Evil          | char=5 | kind=ground | home=32,18
RULE | summon | martian_vampire_bat | sheet=$BigMonster1  | char=0 | kind=fly    | home=33,37
RULE | summon | alpha_dog           | sheet=Monster       | char=1 | kind=ground | home=33,35
RULE | summon_duration | 0
RULE | fence | middle | tiles=18,28;18,29
RULE | lever | 19,23 | fence=middle
EOF
cp fixtures/rules.pdl fixtures/rules_bad_duration.pdl
printf 'RULE | summon_duration | 5\n' >> fixtures/rules_bad_duration.pdl
cp fixtures/rules.pdl fixtures/rules_bad_chest.pdl
printf 'RULE | chest | 99 | prize=x\n' >> fixtures/rules_bad_chest.pdl
cp fixtures/rules.pdl fixtures/rules_bad_fence.pdl
printf 'RULE | fence | broken | tiles=18,28;xx\n' >> fixtures/rules_bad_fence.pdl
cp fixtures/rules.pdl fixtures/rules_bad_leverfence.pdl
printf 'RULE | lever | 1,1 | fence=nothere\n' >> fixtures/rules_bad_leverfence.pdl

cat > fixtures/ledger_base.pdl <<'EOF'
SEAT | P1 | NW | human | Alice
SEAT | P2 | NE | human | Bob
SEAT | P3 | SW | human | Carol
SEAT | P4 | SE | human | Dave
SPAWN | u1 | P1 | People1 | 0 | 18 | 22
SPAWN | u2 | P1 | People1 | 1 | 17 | 28
SPAWN | u3 | P2 | People2 | 0 | 19 | 23
SPAWN | u4 | P2 | Vehicle | 3 | 29 | 21
TURN | 1 | P1 | 0
EOF
cp fixtures/ledger_base.pdl fixtures/ledger_chest.pdl
printf 'CHEST | u1 | 18,23 | prize | summon | seat | P1\n' >> fixtures/ledger_chest.pdl

cp fixtures/ledger_chest.pdl fixtures/ledger_c7.pdl
printf 'MOVE | u2 | 17,28 | 17,23 | cost | 5 | path | 17,28;17,23\n' >> fixtures/ledger_c7.pdl

cp fixtures/ledger_chest.pdl fixtures/ledger_s8.pdl
printf 'MOVE | u2 | 17,28 | 19,24 | cost | 6 | path | 17,28;19,24\n' >> fixtures/ledger_s8.pdl

cp fixtures/ledger_chest.pdl fixtures/ledger_s7.pdl
printf 'SUMMON | u1 | dragon | as | dragon | at | 19,24 | turn | 1\n' >> fixtures/ledger_s7.pdl

cp fixtures/ledger_base.pdl fixtures/ledger_l1.pdl
printf 'MOVE | u1 | 18,22 | 19,22 | cost | 1 | path | 18,22;19,22\n' >> fixtures/ledger_l1.pdl

cp fixtures/ledger_base.pdl fixtures/ledger_l2.pdl
printf 'LEVER | u1 | 19,23 | off\nTURN | 2 | P2 | 0\n' >> fixtures/ledger_l2.pdl

cp fixtures/ledger_base.pdl fixtures/ledger_dead.pdl
printf 'CAPTURE | u3 | takes | u1 | 18,22\n' >> fixtures/ledger_dead.pdl

# USED-for-name proof: dragon SUMMONed by u3 (P2 seat), P1 right unspent.
cp fixtures/ledger_chest.pdl fixtures/ledger_usedsummon.pdl
printf 'SUMMON | u3 | dragon | as | dragon | at | 29,21 | turn | 1\n' >> fixtures/ledger_usedsummon.pdl

# Fence-off stage (P1 turn, chest right): summon onto fence tile still WALLSLOT in v1.
cp fixtures/ledger_chest.pdl fixtures/ledger_fenceoff.pdl
printf 'LEVER | u1 | 19,23 | off\n' >> fixtures/ledger_fenceoff.pdl

ERRF=/tmp/opencode/chim-build31/.last_stderr.txt
RUN=/tmp/opencode/chim-build31/run.txt
{
echo "chim_summon_op build31 run"
echo "source: /tmp/opencode/chim-build31/chim_summon_op.c"
echo "mapdir: $MAP"
echo "rules fixture: live rules.pdl copy + spec 3.2 rows appended (duplicates noted in run_tests.sh)"
echo "notes:"
echo "- summon_duration: nonzero row = exit2 in v1 (documented choice, header)"
echo "- summon right spent per seat: any SUMMON by a unit of that seat spends it"
echo "- fence tiles judged by board tokens in this op regardless of LEVER state (v1 scope)"
echo "- S5-control CONTRADICTION: spec section 4 says 'summon u1 air_ship 35 22' => OK, but"
echo "  section 3.3 NOZONE (35,22 is east/P2 zone, u1 is P1) requires REFUSE|NOZONE."
echo "  Implemented section 3.3 (normative check order); harness asserts NOZONE there and"
echo "  proves fly-onto-void OK separately at in-zone void tile 3,24 (S5b)."
echo ""
printf '| id | ledger | rules | call (after ledger) | expected stdout | exp exit | got exit | got stdout | sha256 unchanged | result | note |\n'
printf '|---|---|---|---|---|---|---|---|---|---|---|\n'
} > "$RUN"

pass=0; fail=0
run_case() {
  id=$1; ledger=$2; rules=$3; expout=$4; expcode=$5; note=$6; shift 6
  before=$(sha256sum "$ledger" | cut -d' ' -f1)
  out=$("$OP" "$MAP" "$rules" "$ledger" "$@" 2>"$ERRF"); code=$?
  after=$(sha256sum "$ledger" | cut -d' ' -f1)
  shaok=no; [ "$before" = "$after" ] && shaok=yes
  result=FAIL
  if [ "$out" = "$expout" ] && [ "$code" = "$expcode" ] && [ "$shaok" = yes ]; then result=PASS; pass=$((pass+1)); else fail=$((fail+1)); fi
  errline=$(head -1 "$ERRF")
  printf '| %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s %s |\n' \
    "$id" "$(basename "$ledger")" "$(basename "$rules")" "$*" "$expout" "$expcode" "$code" "$out" "$shaok" "$result" "$note" "$errline" >> "$RUN"
}
R=fixtures/rules.pdl
B=fixtures/ledger_base.pdl
CH=fixtures/ledger_chest.pdl
run_case C1 "$B" "$R" "OK | u1 opens chest 18,23 | prize=summon | seat=P1" 0 "spec4" chest u1 18 23
run_case C2 "$B" "$R" "REFUSE | NORANGE" 3 "spec4 u2 dist6" chest u2 18 23
run_case C3 "$B" "$R" "REFUSE | NORANGE" 3 "spec4" chest u1 7 23
run_case C4 "$B" "$R" "REFUSE | NORANGE" 3 "spec4 void chest tile dist>1" chest u1 34 35
run_case C5 "$B" "$R" "REFUSE | NOUNIT" 3 "spec4" chest ghost 18 23
run_case C6 "$B" "$R" "REFUSE | NOTURN" 3 "spec4 u3=P2" chest u3 18 23
run_case C7 fixtures/ledger_c7.pdl "$R" "REFUSE | USED" 3 "spec4 u2 moved to 17,23" chest u2 18 23
run_case S1 "$CH" "$R" "OK | u1 summons dragon as dragon at 19,24 | sheet=\$BigMonster2 | seat=P1" 0 "spec4" summon u1 dragon 19 24
run_case S2 "$B" "$R" "REFUSE | NOSUMMONRIGHT" 3 "spec4 no chest" summon u1 dragon 19 24
run_case S3 "$CH" "$R" "REFUSE | NORULE" 3 "spec4 no horse row" summon u1 horse 19 24
run_case S4 "$CH" "$R" "REFUSE | VOID" 3 "spec4 ground on void 35,22 VOID before NOZONE" summon u1 race_car 35 22
run_case S5 "$CH" "$R" "REFUSE | NOZONE" 3 "spec4 dragon fly to P2 zone" summon u1 dragon 30 20
run_case S5-control "$CH" "$R" "REFUSE | NOZONE" 3 "CONTRADICTS spec4 OK line; follows spec3.3" summon u1 air_ship 35 22
run_case S5b "$CH" "$R" "OK | u1 summons air_ship as air_ship at 3,24 | sheet=Vehicle | seat=P1" 0 "extra: fly onto in-zone void 3,24 (0,0)" summon u1 air_ship 3 24
run_case S6 "$CH" "$R" "REFUSE | WALLSLOT" 3 "spec4 fence tile 18,28=97,124" summon u1 dragon 18 28
run_case S7 fixtures/ledger_s7.pdl "$R" "REFUSE | NOSUMMONRIGHT" 3 "spec4 right spent per seat" summon u1 air_ship 19 24
run_case S8 fixtures/ledger_s8.pdl "$R" "REFUSE | OCCUPIED" 3 "spec4 u2 moved to 19,24" summon u1 dragon 19 24
run_case L1 fixtures/ledger_l1.pdl "$R" "OK | u1 flips lever 19,23 | fence=middle | state=off" 0 "spec4 u1 at 19,22" lever u1 19 23
run_case L2 fixtures/ledger_l2.pdl "$R" "OK | u3 flips lever 19,23 | fence=middle | state=on" 0 "spec4 constructed: LEVER off + TURN P2, u3 on tile" lever u3 19 23
run_case L3 "$B" "$R" "REFUSE | NOLEVER" 3 "spec4 end-turn switch excluded" lever u1 1 30
run_case L4 "$B" "$R" "REFUSE | NORANGE" 3 "spec4" lever u2 19 23
run_case X1-DEAD fixtures/ledger_dead.pdl "$R" "REFUSE | DEAD" 3 "extra CAPTURE target u1" chest u1 18 23
run_case X2-BOUNDS "$CH" "$R" "REFUSE | BOUNDS" 3 "extra x=42=w" summon u1 dragon 42 24
run_case X3-WALL "$CH" "$R" "REFUSE | WALL" 3 "extra 2,16 glyph W (WALL before WALLSLOT)" summon u1 dragon 2 16
run_case X4-NOCHEST "$B" "$R" "REFUSE | NOCHEST" 3 "extra no rule at 0,0 before NORANGE" chest u1 0 0
run_case X5-GVOID "$CH" "$R" "REFUSE | VOID" 3 "extra ground in-zone void 3,24" summon u1 race_car 3 24
run_case X6-LCTRL "$B" "$R" "REFUSE | NORANGE" 3 "extra spec4 L1 parenthetical base control" lever u1 19 23
run_case X7-USEDNAME fixtures/ledger_usedsummon.pdl "$R" "REFUSE | USED" 3 "extra dragon SUMMONed by P2 unit, P1 right unspent" summon u1 dragon 19 24
run_case X8-FENCEOFF fixtures/ledger_fenceoff.pdl "$R" "REFUSE | WALLSLOT" 3 "extra fence-off landing still WALLSLOT (v1 scope)" summon u1 dragon 18 28
run_case X9-USAGE "$B" "$R" "" 2 "extra unknown verb" frobnicate u1 1 1
run_case X10-DUR fixtures/ledger_base.pdl fixtures/rules_bad_duration.pdl "" 2 "extra nonzero summon_duration exit2" chest u1 18 23
run_case X11-BADRULE fixtures/ledger_base.pdl fixtures/rules_bad_chest.pdl "" 2 "extra malformed chest RULE exit2" chest u1 18 23
run_case X12-BADFENCE fixtures/ledger_base.pdl fixtures/rules_bad_fence.pdl "" 2 "extra malformed fence tiles exit2" chest u1 18 23
run_case X13-BADLEVERF fixtures/ledger_base.pdl fixtures/rules_bad_leverfence.pdl "" 2 "extra lever->unknown fence exit2" chest u1 18 23
{
echo ""
echo "SUMMARY pass=$pass fail=$fail"
echo "ledger sha256 unchanged asserted per-case above (sha256 unchanged column)"
} >> "$RUN"
cat "$RUN"
rm -f "$ERRF"
[ "$fail" = 0 ]
