NR==FNR { p[$1] = FNR - 1; next }
{ printf "t%04d.pdl\n", p[$1] }
