# independent BFS oracle (awk): neighbours in the order up, right, down, left; first discovery sets the parent
function pass(c) { return c == "." || c == "R" || c == "D" }
BEGIN { dx[0]=0; dy[0]=-1; dx[1]=1; dy[1]=0; dx[2]=0; dy[2]=1; dx[3]=-1; dy[3]=0 }
FNR==NR { g[FNR-1] = $0; H = FNR; W = length($0); next }
{ sx=$2; sy=$3; ex=$4; ey=$5; delete par; delete seen; head=1; tail=0
  q[++tail] = sx "," sy; seen[sx "," sy] = 1
  while (head <= tail) { cur = q[head++]; split(cur, a, ","); cx=a[1]; cy=a[2]; if (cx==ex && cy==ey) break
    for (d=0; d<4; d++) { nx=cx+dx[d]; ny=cy+dy[d]; if (nx<0||ny<0||nx>=W||ny>=H) continue; if (!pass(substr(g[ny], nx+1, 1))) continue; k=nx "," ny; if (k in seen) continue; seen[k]=1; par[k]=cur; q[++tail]=k } }
  k = ex "," ey; if (!(k in seen)) { print "NOPATH"; next }
  n=0; while (k != sx "," sy) { p[++n] = k; k = par[k] } p[++n] = sx "," sy; out = "PATH " (n-1); for (i=n; i>=1; i--) out = out " " p[i]; print out }
