# Writing a harness CASE (.pdl) the house way. Copy the shape of examples/rmmc_sun.pdl.
Header: first line `# name (date, decision): what it proves. HAND numbers: ...` (numbers computed BY HAND in the comment, never taken from your own output). Then `RESULTS | ../results/<name>.txt`.
Each test group: `CASE | name` then `SCRATCH` (fresh $T folder), then steps:
- `RUN | cmd | arg | arg ...` runs a program. A literal pipe inside an argument is written `\p`. `$T` = scratch folder, `$HOUSE` = repo house root.
- `WRITE | relative/file | text with \n for newlines` creates an input file. `MKDIR | relative/dir`.
- `EXPECT_EXIT | 0 | label` checks the exit of the previous RUN. `EXPECT_HAS | file | text | label` file contains text. `EXPECT_LACKS | file | text | label`. `EXPECT_NOFILE | file | label`. `EXPECT_OUT_IS | exact stdout | label` (strict, trailing spaces matter).
- Labels: start with `HAND-` when the expected value was computed by hand. Every case needs at least one NEGATIVE-/control line that must fail on wrong input (a bad argument exits 2, a missing file exits 6, a wrong value is absent).
- Compile inside the case: `RUN | gcc | -std=gnu11 | -Wall | -Wextra | -O2 | -o | $T/op | $HOUSE/@.apps/rmmc/ops/<op>.c | -lm`.
