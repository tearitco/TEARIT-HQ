# input: the ledger after: seed of 2100 old rows, then the stub run (2 rows: m1 no_output, m2 accept), then the failing stub (1 row: judge_fail). The cap (more than 2000 rows -> keep the last 1500) must have fired once, on the first append past 2000.
BEGIN { FS = " [|] " }
{ n++; row[n] = $0 }
END {
  if (n < 3) exit 1
  split(row[n-2], a, FS); split(row[n-1], b, FS); split(row[n], c, FS)
  if (a[1] != "JOBROW" || a[3] != "oc_job" || a[4] != "stubjob" || a[5] != "local" || a[6] != "m1" || a[8] != "no_output" || a[9] != "script" || a[10] != "na") exit 1
  if (b[4] != "stubjob" || b[6] != "m2" || b[8] != "accept" || b[9] != "script" || b[10] != "na") exit 1
  if (c[4] != "stubfail" || c[6] != "m3" || c[8] != "judge_fail" || c[9] != "script" || c[10] != "na") exit 1
  if (a[2] !~ /^20[0-9][0-9]-[01][0-9]-[0-3][0-9]T[0-2][0-9]:[0-5][0-9]:[0-5][0-9]Z$/ || a[7] !~ /^[0-9]+$/ || b[7] !~ /^[0-9]+$/) exit 1
  if (n > 2000) exit 1
  if (n != 1502) exit 1
}
