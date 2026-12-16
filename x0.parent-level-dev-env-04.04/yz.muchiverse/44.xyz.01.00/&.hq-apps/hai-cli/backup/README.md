# backup/ - a restorable snapshot of the whole `#.hai` folder (2026-11-29)

**Why:** `#.hai` lives OUTSIDE the house repo (`/home/no/Desktop/github/work/#.hai`: the separate `harnecient-hai` git repo plus the loose `HAI-IQ-BOOK` notes). Owner: it "could get lost and it is actually a big deal to us". This zip is the house's own copy of the data. The GitHub repo `jbro885wgu/harnecient-hai` is the other copy; `HAI-IQ-BOOK` exists nowhere else (and is an OLD snapshot: the repo's `book/` has newer versions of two of its four files).

**What is in it:** `hai-snapshot-2026-11-29.zip`, 867 files, 4.7 MB: `#.hai/harnecient-hai/` WITH its `.git` (full history, branch `hai`, last commit `b364e73`) and `#.hai/HAI-IQ-BOOK/`. Left out: compiled programs (`window/bin/`, rebuilt by `sh ../button.sh ensure`) and `*.log` files.

**Restore (RAN 2026-11-29 into a scratch folder: 867 files back, `git log` works, HAI-IQ-BOOK byte-identical):**
```
cd /home/no/Desktop/github/work && unzip hai-snapshot-2026-11-29.zip      # makes ./#.hai (do not unzip over an existing #.hai without comparing first)
sh "<house>/&.hq-apps/hai-cli/button.sh" ensure                             # rebuilds the three window programs
```
**Refresh it** after real work in `#.hai` (the zip is a snapshot, not a sync): `cd /home/no/Desktop/github/work && zip -r -q <house>/&.hq-apps/hai-cli/backup/hai-snapshot-<date>.zip '#.hai' -x '*/window/bin/*' -x '*.log' -x '*.log.old'`, test with `unzip -t`, and keep the old one until the new one restores.

**Install on click is EXPERIMENTAL:** see the header of `../button.sh` and the row `HAI_AUTO_INSTALL` in `../hai_home.pdl`.
