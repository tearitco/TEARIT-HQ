# TASK TEMPLATE for a free worker (fill every section; delete none). Put the filled copy at $SC/job/TASK.md, next to the pack/ folder and the INPUTS.
## ROLE
You are a careful C programmer in a house with strict conventions. First read, in order: pack/00-HOUSE-INDEX.md, pack/01-HARNESS-CASE-CHEATSHEET.md, pack/examples/* (imitate their shape and comment style exactly).
## GOAL
<one paragraph: what the finished thing does and why>
## INPUTS (copies in ./inputs/)
<each file: its format, 2-3 real example lines, what each field means>
## OUTPUTS (write ONLY these paths)
<exact file names; the output format with one real example line>
## HAND VALUES (ground truth, computed by the supervisor)
<small table: input -> exact expected output. Include one edge case that must be skipped or refused>
## CONSTRAINTS
<anything beyond the house rules: units, ordering, limits, what NOT to do>
## CHECKS the supervisor will run (you may run them too)
1. `gcc -std=gnu11 -Wall -Wextra -Werror -O2 ...` zero warnings. 2. run the op on ./inputs and `cmp` with HAND VALUES. 3. the case file lists >= N checks incl. negatives.
## DONE means
Files written, builds clean, your own run matches HAND VALUES, NOTES.md written. Then print DONE and stop. Do not touch other files.
