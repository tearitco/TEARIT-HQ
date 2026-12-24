# box.awk (2026-12-23): writes the OBJ of the bv_gpu_inst case: k=0 two BODIES (slot 0 at x=0, slot 1 at x=6), k=4 two SKATEBOARDS, k=1..3 one hidden dummy triangle (the grid file wants five material files). Plain awk, no state.
function box(x0,x1,y0,y1,z0,z1,   b) {
  b = nv;
  printf "v %g %g %g\nv %g %g %g\nv %g %g %g\nv %g %g %g\nv %g %g %g\nv %g %g %g\nv %g %g %g\nv %g %g %g\n", x0,y0,z0, x1,y0,z0, x1,y1,z0, x0,y1,z0, x0,y0,z1, x1,y0,z1, x1,y1,z1, x0,y1,z1;
  printf "f %d %d %d\nf %d %d %d\nf %d %d %d\nf %d %d %d\nf %d %d %d\nf %d %d %d\n", b+1,b+2,b+3, b+1,b+3,b+4, b+5,b+7,b+6, b+5,b+8,b+7, b+1,b+5,b+6, b+1,b+6,b+2;
  printf "f %d %d %d\nf %d %d %d\nf %d %d %d\nf %d %d %d\nf %d %d %d\nf %d %d %d\n", b+4,b+3,b+7, b+4,b+7,b+8, b+1,b+4,b+8, b+1,b+8,b+5, b+2,b+6,b+7, b+2,b+7,b+3;
  nv += 8;
}
BEGIN {
  if (k == 0) { box(-0.9,0.9, 0.6,4.6, -0.5,0.5); box(5.3,6.7, 0.6,3.6, -0.45,0.45); }
  else if (k == 4) { box(-1.6,1.6, 0,0.6, -0.45,0.45); box(4.4,7.6, 0,0.6, -0.45,0.45); }
  else { printf "v -0.05 2.6 -0.05\nv 0.05 2.6 -0.05\nv 0 2.7 0.05\nf 1 2 3\n"; }
}
