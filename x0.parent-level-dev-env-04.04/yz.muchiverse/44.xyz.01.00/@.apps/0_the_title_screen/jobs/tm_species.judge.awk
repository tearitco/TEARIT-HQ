BEGIN { FS = "[ ]*[|][ ]*" }   # the judge sets its own separator: it must give the same answer however it is called
/^SPECIES/ { n++; if ($12 == $4 || $12 !~ /^#[0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f]$/) bad = 1; print $2, $3, $4, $5, $6, $7, $8, $9, $10, $11 }
/^STAGE/ { s++; print $2, $3, $4, $5 }
/^#/ { c++ }
!/^#/ && !/^SPECIES/ && !/^STAGE/ && !/^$/ { bad = 1 }
END { if (n != 4 || s != 4 || c < 3 || bad) exit 1 }
