#version 300 es
precision highp float;
precision highp int;
precision highp usampler3D;
precision highp sampler3D;
precision highp sampler2D;
precision highp sampler2DArray;
precision highp usampler2D;
out vec4 o_col;
uniform vec3  u_eye, u_fwd, u_right, u_up;
uniform float u_focal;
uniform vec2  u_res;
uniform vec3  u_wext;
uniform highp usampler3D u_grid;
uniform sampler2D u_leg;
uniform sampler2DArray u_terr;
uniform sampler2DArray u_ptex;      // 24x24 tile pictures of tile-faced pieces (unit 7)
uniform vec4  u_lbbox[64];
uniform float u_light;
uniform int   u_nl, u_amb_on;
uniform float u_amb;
uniform vec4  u_lpos[8], u_lcol[8];
uniform vec3  u_sky;
uniform int   u_cloud_on, u_cloud_clump, u_cloud_pct, u_cloud_seed;   // D226 SKY LAYER: a floating cloud slab drawn by a ray-plane test, zero boxes (the 128-box GPU budget is full on the rmmc island)
uniform vec4  u_cloud;   // x = altitude (world y of the slab bottom), y = thickness, z = map width, w = map depth (cells; clouds only over the map)
uniform int   u_globe;   // cells.txt globe=1: one smooth ball, the voxel columns are not drawn
uniform int   u_space;   // view.pdl space_sky=1: the space background (dark sky, stars, sun, moon) on a flat page
uniform vec4  u_globe_c; // xyz centre, w = sea-level radius
uniform int   u_gpal_on;   // cells.txt gpal_<tile>=r,g,b,h rows (2026-12-21): 0 = the built-in biome colours and heights below
uniform vec4  u_gpal[8];  // per tile code 0..7: rgb colour, w = height above sea level (cells)
uniform int   u_clear;
uniform float u_fog_start, u_fog_end;
uniform int   u_maker;
uniform int   u_zoff;
uniform int   u_rock;
uniform int   u_cut, u_cuty;
uniform vec3  u_cutp;
uniform float u_cutr, u_cuta, u_cutt, u_cutb;
uniform ivec2 u_mk;
uniform sampler2D u_atlas;
uniform highp usampler2D u_cells;
uniform int   u_under;
uniform sampler2D u_para;
uniform int   u_para_on;
uniform vec2  u_para_size;
uniform vec2  u_para_loop;
uniform int   u_nbox;
uniform float u_wire_edge;
uniform float u_wire_thin;
uniform vec3  u_bmin[128];
uniform vec3  u_bmax[128];
uniform vec3  u_bup[128];   // GLOBE pieces: direction the piece points (0 = upright), see BvGpuBox.up_*
uniform vec3  u_bpv[128];   // pivot the piece is turned about
uniform vec4  u_bcol[128];
uniform int   u_bmdl[128];
uniform highp sampler3D u_mdl;
uniform ivec3 u_mdim[88];
uniform float u_plants;   // crossed-sprite plants: density 0..1, 0 = off (default: unchanged picture)
uniform int   u_plant_seed;

bool slab(vec3 ro, vec3 rd, vec3 bn, vec3 bx, out float t, out int face) {
  float tmin = -1e30, tmax = 1e30; face = -1;
  for (int i = 0; i < 3; i++) {
    float o = ro[i], d = rd[i];
    if (abs(d) < 1e-9) { if (o < bn[i] || o > bx[i]) return false; }
    else {
      float t0 = (bn[i]-o)/d, t1 = (bx[i]-o)/d; int f0 = i*2;
      if (t0 > t1) { float tt=t0; t0=t1; t1=tt; f0 = i*2+1; }
      if (t0 > tmin) { tmin = t0; face = f0; }
      if (t1 < tmax) tmax = t1;
      if (tmin > tmax) return false;
    }
  }
  if (tmax < 0.0) return false;
  t = tmin < 0.0 ? 0.0 : tmin;
  return true;
}

bool solid_at(ivec3 c) {
  if (c.x < 0 || c.y < 0 || c.z < 0 || c.x >= int(u_wext.x) || c.y >= int(u_wext.y) || c.z >= int(u_wext.z)) return false;
  uint g = texelFetch(u_grid, ivec3(c.x, c.z, c.y), 0).r & 31u;   // D195: the top 3 bits are the cell shape, the legend index is the low 5
  return int(texelFetch(u_leg, ivec2(int(g), 0), 0).a * 255.0 + 0.5) > 0;
}

// Plants: same 32-bit integer hash family as the clouds (no 64-bit ints in GLSL ES).
uint plant_hash(int x, int z, int seed) { uint h = uint(x) * 73856093u ^ uint(z) * 19349663u ^ uint(seed) * 83492791u; h ^= h >> 13; h *= 2654435761u; h ^= h >> 16; return h; }
float plant_hash01(int x, int z, int seed) { return float(plant_hash(x, z, seed) >> 8) / 16777216.0; }

// The see-through face: a cell is blended when it is in a WALL column (the map's own extrusion: the column reaches
// u_cutb levels above the character's feet, so a door, a wall and a tall pillar count and a crate or a table does not),
// at or above the feet, in front of the character toward the camera (half-width u_cutr, out to u_cutt cells, never past
// the eye); or when it is roof, 3 levels above the feet, over the room.
bool is_ghost(ivec3 c) {
  if (u_cut == 0 || c.y < u_cuty) return false;
  vec2 h = vec2(float(c.x) + 0.5 - u_cutp.x, float(c.z) + 0.5 - u_cutp.z);
  vec2 e = u_eye.xz - u_cutp.xz;
  float el = length(e);
  if (el > 0.5) {
    vec2 d = e / el;
    float t = dot(h, d), s = dot(h, vec2(-d.y, d.x));
    if (abs(s) < u_cutr && t > 0.5 && t < min(u_cutt, el + 0.5) && (u_cutb <= 0.0 || solid_at(ivec3(c.x, u_cuty + int(u_cutb), c.z)))) return true;
  }
  return float(c.y) >= float(u_cuty) + 3.0 && abs(h.x) < u_cutr && abs(h.y) < u_cutr;
}

bool on_edge(vec3 hp, vec3 bn, vec3 bx, float e) {
  vec3 q = min(abs(hp - bn), abs(hp - bx));
  return (int(q.x < e) + int(q.y < e) + int(q.z < e)) >= 2;
}

/* SKY LAYERS (D227, 2026-12-08): up to 10 cloud GENERA, each a LAYER row. Per layer: a = (y, thickness, map width, map depth), b = (clump, pct, seed, look). The clump decision is the same integer hash as vox_op layer_kind (the data
 * authority, cell for cell at clump level); the LOOK is added on top: corner cells of puffy and dark clumps are eroded, and a column's height (1 .. thickness levels) is tallest at the clump centre, so a thick layer is a lump of voxels with
 * side faces, not a flat tile. Never adds a cloud where the data has none. look: 0 puffy, 1 flat, 2 thin, 3 dark. */
uniform int u_cl_n; uniform vec4 u_cl_a[10]; uniform ivec4 u_cl_b[10];
uint cloud_hash(int cx, int cz, int seed) { uint h = uint(cx) * 73856093u ^ uint(cz) * 19349663u ^ uint(seed) * 83492791u; h ^= h >> 13; h *= 2654435761u; h ^= h >> 16; return h; }
float cl_hgt(int i, int cx, int cz) {   // 0.0 = no cloud in this column, else its height in levels (1 .. thickness)
  vec4 a = u_cl_a[i]; ivec4 b = u_cl_b[i];
  if (cx < 0 || cz < 0 || float(cx) >= a.z || float(cz) >= a.w) return 0.0;
  int cl = max(b.x, 1); int ux = cx / cl, uz = cz / cl;
  if (int(cloud_hash(ux, uz, b.z) % 100u) >= b.y) return 0.0;
  float half_ = float(cl) * 0.5; float dx = abs(float(cx - ux * cl) + 0.5 - half_), dz = abs(float(cz - uz * cl) + 0.5 - half_);
  float d = max(dx, dz) / half_;                                   // 0 centre .. 1 edge of the clump
  bool lumpy = (b.w == 0 || b.w == 3);
  if (lumpy && d > 0.60 && dx > 0.5 * half_ && dz > 0.5 * half_ && int(cloud_hash(cx, cz, b.z + 7) % 100u) < 60) return 0.0;   // corner cells: usually gone
  float th = max(a.y, 1.0);
  if (!lumpy || th < 1.5) return th < 1.5 ? 1.0 : th;
  float jit = float(cloud_hash(cx, cz, b.z + 11) % 100u) / 100.0;
  return clamp(floor((1.0 - 0.75 * d) * th + jit), 1.0, th);       // dome: tallest in the middle of the clump
}
vec3 cl_colour(int look) { return look == 1 ? vec3(0.80, 0.82, 0.86) : (look == 2 ? vec3(0.95, 0.97, 1.0) : (look == 3 ? vec3(0.48, 0.50, 0.56) : vec3(0.97, 0.98, 1.0))); }

// ---- TRUE GEOMETRY (2026-12-13): analytic prism / cylinder / capsule, same maths as bv_geom_ray.inc (checked against it by bv_gpu_geo_test) ----
uniform int   u_np;
uniform vec4  u_pp[128];   // PARTICLES: world x, y, z, radius (sorted far to near by the renderer)
uniform vec4  u_pc[128];   // r, g, b, alpha
uniform int   u_ngeo;
// The shapes live in a DATA TEXTURE (unit 8, RGBA32F, 8 texels wide, ONE ROW PER SHAPE) instead of uniform arrays: the old 64-entry vec4 arrays capped a page at 64 shapes and dropped the rest silently.
// texels 0..3 = A (kind, y0, y1, radius or corner count), B (rgb), C (cylinder cx, cz | capsule end a), D (capsule end b); texels 4..7 = the prism corners, 2 per texel (x0,z0,x1,z1).
uniform highp sampler2D u_gtex;
uniform vec3  u_gup[48];   // GLOBE shape frames (2026-12-21): the ball normal at an ANCHOR row; a shape with frame1 = n (texel B alpha) is turned about u_gpv[n-1] like an oriented box
uniform vec3  u_gpv[48];
#define GA(g) texelFetch(u_gtex, ivec2(0, (g)), 0)
#define GB(g) texelFetch(u_gtex, ivec2(1, (g)), 0)
#define GC(g) texelFetch(u_gtex, ivec2(2, (g)), 0)
#define GD(g) texelFetch(u_gtex, ivec2(3, (g)), 0)
vec2 geo_v(int g, int i) { vec4 v = texelFetch(u_gtex, ivec2(4 + i / 2, g), 0); return (i - (i / 2) * 2 == 0) ? v.xy : v.zw; }
bool geo_prism(vec3 ro, vec3 rd, int g, out float t, out vec3 nrm, out bool inside) {
  int n = int(GA(g).w + 0.5); float area = 0.0;
  for (int i = 0; i < 8; i++) { if (i >= n) break; vec2 p0 = geo_v(g, i), p1 = geo_v(g, (i + 1 >= n) ? 0 : i + 1); area += p0.x * p1.y - p1.x * p0.y; }
  float sg = area >= 0.0 ? 1.0 : -1.0, tmin = -1e30, tmax = 1e30; vec3 nin = vec3(0.0);
  for (int i = -2; i < 8; i++) {
    if (i >= n) break;
    vec3 pn; vec3 q;
    if (i == -2) { pn = vec3(0.0, -1.0, 0.0); q = vec3(ro.x, GA(g).y, ro.z); }
    else if (i == -1) { pn = vec3(0.0, 1.0, 0.0); q = vec3(ro.x, GA(g).z, ro.z); }
    else {
      vec2 p0 = geo_v(g, i), p1 = geo_v(g, (i + 1 >= n) ? 0 : i + 1), e = p1 - p0, nn = vec2(sg * e.y, -sg * e.x); float l = length(nn);
      if (l == 0.0) continue;
      nn /= l; pn = vec3(nn.x, 0.0, nn.y); q = vec3(p0.x, 0.0, p0.y);
    }
    float den = dot(pn, rd), dist = dot(pn, ro - q);
    if (abs(den) < 1e-9) { if (dist > 0.0) return false; continue; }
    float tt = -dist / den;
    if (den < 0.0) { if (tt > tmin) { tmin = tt; nin = pn; } } else if (tt < tmax) tmax = tt;
    if (tmin > tmax) return false;
  }
  if (tmax < 0.0) return false;
  nrm = nin; inside = tmin < 0.0; t = inside ? 0.0 : tmin; return true;
}
bool geo_cyl(vec3 ro, vec3 rd, int g, out float t, out vec3 nrm, out bool inside) {
  vec2 o2 = ro.xz - GC(g).xy, d2 = rd.xz; float r = GA(g).w, y0 = GA(g).y, y1 = GA(g).z;
  float a = dot(d2, d2), b = 2.0 * dot(o2, d2), cc = dot(o2, o2) - r * r, t0 = -1e30, t1 = 1e30;
  if (a < 1e-9) { if (cc > 0.0) return false; } else { float disc = b * b - 4.0 * a * cc; if (disc < 0.0) return false; float q = sqrt(disc); t0 = (-b - q) / (2.0 * a); t1 = (-b + q) / (2.0 * a); }
  float u0 = -1e30, u1 = 1e30;
  if (abs(rd.y) < 1e-9) { if (ro.y < y0 || ro.y > y1) return false; }
  else { float ta = (y0 - ro.y) / rd.y, tb = (y1 - ro.y) / rd.y; if (ta > tb) { float x = ta; ta = tb; tb = x; } u0 = ta; u1 = tb; }
  float tin = max(t0, u0), tout = min(t1, u1);
  if (tin > tout || tout < 0.0) return false;
  inside = tin < 0.0; t = inside ? 0.0 : tin; nrm = vec3(0.0);
  if (!inside) { if (u0 > t0) nrm.y = rd.y > 0.0 ? -1.0 : 1.0; else { vec2 p = normalize(o2 + tin * d2); nrm = vec3(p.x, 0.0, p.y); } }
  return true;
}
bool geo_sphere(vec3 ro, vec3 rd, vec3 c, float r, out float t) {
  vec3 m = ro - c; float a = dot(rd, rd), b = dot(m, rd), cc = dot(m, m) - r * r;
  if (a < 1e-9) return false; float disc = b * b - a * cc; if (disc < 0.0) return false;
  float ts = (-b - sqrt(disc)) / a; if (ts < 0.0) return false; t = ts; return true;
}
bool geo_cap(vec3 ro, vec3 rd, int g, out float t, out vec3 nrm, out bool inside) {
  vec3 a = GC(g).xyz, b = GD(g).xyz, u = b - a; float r = GA(g).w, L2 = dot(u, u), L = sqrt(L2);
  vec3 w = ro - a; float s = L2 > 0.0 ? clamp(dot(w, u) / L2, 0.0, 1.0) : 0.0; vec3 q = w - s * u;
  nrm = vec3(0.0);
  if (dot(q, q) <= r * r) { inside = true; t = 0.0; return true; }
  inside = false; float best = 1e30; vec3 bn = vec3(0.0);
  if (L > 0.0) {
    vec3 ax = u / L; float dp = dot(rd, ax), wp = dot(w, ax); vec3 dd = rd - dp * ax, ww = w - wp * ax;
    float A = dot(dd, dd), B = 2.0 * dot(dd, ww), C = dot(ww, ww) - r * r;
    if (A > 1e-9) { float disc = B * B - 4.0 * A * C; if (disc >= 0.0) { float tc = (-B - sqrt(disc)) / (2.0 * A);
      if (tc >= 0.0) { float along = wp + tc * dp; if (along >= 0.0 && along <= L) { best = tc; vec3 p = w + tc * rd - along * ax; bn = p / max(length(p), 1e-9); } } } }
  }
  float ts;
  if (geo_sphere(ro, rd, a, r, ts) && ts < best) { best = ts; bn = (ro + ts * rd - a) / r; }
  if (geo_sphere(ro, rd, b, r, ts) && ts < best) { best = ts; bn = (ro + ts * rd - b) / r; }
  if (best > 1e29) return false;
  t = best; nrm = bn; return true;
}
// ---- TRIANGLE MESH (2026-12-20, owner: "i want it in real 3d"): ONE triangle mesh (the MakeHuman body, 26,756 triangles) in a uniform grid. A ray walks the grid cells (3D DDA, Amanatides-Woo)
// and tests only the triangles listed in each cell (Moeller-Trumbore, two-sided). Data comes from makehuman_grid_op (file format in its header) as three data textures, 4096 texels wide:
//   unit 9  u_mtri  RGBA32F  triangle k = texels 3k, 3k+1, 3k+2 = v0, v1, v2 (xyz), in mesh units; the w of texel 3k = the MATERIAL number 0..3 (body, garments: file format v2), colour u_mcol / u_mcol1..3
//   unit 10 u_mcell RG32UI   cell (flat index x + nx*(y + ny*z)) -> (offset into the list, count)
//   unit 11 u_mlist R32UI    triangle numbers
// u_mesh = 0 draws exactly as before. The mesh frame is turned about +y by the yaw, scaled and moved into the world: world = pos + scale * R(yaw) * mesh. Checked against a CPU ray-triangle test by bv_gpu_mesh_test.
uniform int   u_mesh;
uniform vec4  u_mpos;      // xyz = world position of the mesh origin, w = scale (world units per mesh unit)
uniform vec2  u_myaw;      // cos, sin of the yaw
uniform vec4  u_mmin;      // xyz = grid minimum (mesh units), w = cell size (mesh units)
uniform ivec3 u_mn;        // grid cells along x, y, z
uniform vec3  u_mcol;      // material 0 colour (the body)
uniform vec3  u_mcol1, u_mcol2, u_mcol3;   // materials 1..3 (garments)
uniform vec3  u_mcolx[4];   // materials 4..7 (the anatomy showpiece: 8 colour slots)
uniform highp sampler2D  u_mtri;
uniform highp usampler2D u_mcell;
uniform highp usampler2D u_mlist;
// MESH INSTANCES (2026-12-23, owner: more MakeHumans in the house, 4 male 4 female skaters): the SAME grid drawn up to 9 times. Instance i has its own placement (u_ipos: xyz = world position of the mesh origin, w = scale), yaw (u_iyaw: cos, sin),
// a BODY SLOT and a board flag (u_iinfo: x = slot, y = 1 draws the skateboard material 4, 0 skips those triangles) and its own colours for materials 0..2 (u_icol: skin, top, bottom). Slot s is the body whose triangles were built s * pitch mesh
// units further along +x inside the one grid (makehuman_crowd_op), so the ray is moved by +s * pitch and its walk is CLIPPED to that body's box (u_mslot: x = pitch, y = number of slots, z = half width of a slot box, mesh units).
// u_ninst = 1, slot 0, u_mslot.y < 1.5: exactly the picture of one mesh as before.
uniform int   u_ninst;
uniform vec4  u_ipos[9];
uniform vec2  u_iyaw[9];
uniform vec4  u_iinfo[9];
uniform vec3  u_icol[27];
uniform vec3  u_mslot;
#define MTX(i) ivec2(int((i) & 4095u), int((i) >> 12))
bool mesh_ray(vec3 ro, vec3 rd, int idx, out float tw, out vec3 nw, out float mid) {
  vec4 ip = u_ipos[idx]; float sc = ip.w, cs = u_mmin.w, cy = u_iyaw[idx].x, sy = u_iyaw[idx].y;
  float slot = u_iinfo[idx].x; bool noboard = u_mslot.y > 1.5 && u_iinfo[idx].y < 0.5;      // material 4 is a SKATEBOARD only in a crowd grid (several slots); in a single mesh it is an ordinary colour slot (the anatomy showpiece uses 4..7)
  vec3 o = ro - ip.xyz;
  vec3 ob = vec3(cy * o.x - sy * o.z, o.y, sy * o.x + cy * o.z) / sc + vec3(slot * u_mslot.x, 0.0, 0.0);   // the ray in the mesh frame (inverse of the yaw, then 1/scale), moved into this body's slot of the grid
  vec3 db = vec3(cy * rd.x - sy * rd.z, rd.y, sy * rd.x + cy * rd.z);           // still unit length, so t is in mesh units
  vec3 inv = 1.0 / vec3(abs(db.x) < 1e-9 ? 1e-9 : db.x, abs(db.y) < 1e-9 ? 1e-9 : db.y, abs(db.z) < 1e-9 ? 1e-9 : db.z);
  vec3 gmin = u_mmin.xyz;                                                       // the grid origin: cell indexing always counts from here
  vec3 bmin = gmin, bmax = gmin + vec3(u_mn) * cs;                              // the box the ray may walk: the whole grid, or (several bodies in one grid) the box of this slot
  if (u_mslot.y > 1.5) { bmin.x = slot * u_mslot.x - u_mslot.z; bmax.x = slot * u_mslot.x + u_mslot.z; }
  vec3 t0 = (bmin - ob) * inv, t1 = (bmax - ob) * inv;
  vec3 tlo = min(t0, t1), thi = max(t0, t1);
  float tin = max(max(tlo.x, tlo.y), max(tlo.z, 0.0)), tex = min(min(thi.x, thi.y), thi.z);
  if (tin >= tex) return false;
  ivec3 c = clamp(ivec3(floor((ob + db * (tin + 1e-5 * cs) - gmin) / cs)), ivec3(0), u_mn - ivec3(1));
  ivec3 stp = ivec3(db.x < 0.0 ? -1 : 1, db.y < 0.0 ? -1 : 1, db.z < 0.0 ? -1 : 1);
  vec3 tdel = abs(cs * inv);
  vec3 edge = gmin + (vec3(c) + vec3(db.x > 0.0 ? 1.0 : 0.0, db.y > 0.0 ? 1.0 : 0.0, db.z > 0.0 ? 1.0 : 0.0)) * cs;
  vec3 tnext = (edge - ob) * inv;
  float best = 1e30; vec3 bn = vec3(0.0); float bmat = 0.0;
  for (int it = 0; it < 300; it++) {
    uint ci = uint(c.x + u_mn.x * (c.y + u_mn.y * c.z));
    uvec2 cc = texelFetch(u_mcell, MTX(ci), 0).rg;
    for (uint k = 0u; k < cc.y; k++) {
      uint li = cc.x + k;
      uint b0 = texelFetch(u_mlist, MTX(li), 0).r * 3u;
      vec4 v0w = texelFetch(u_mtri, MTX(b0), 0); vec3 v0 = v0w.xyz;
      if (noboard && v0w.w > 3.5 && v0w.w < 4.5) continue;                      // an instance without a skateboard skips the board triangles (material 4)
      vec3 e1 = texelFetch(u_mtri, MTX(b0 + 1u), 0).xyz - v0, e2 = texelFetch(u_mtri, MTX(b0 + 2u), 0).xyz - v0;
      vec3 pv = cross(db, e2); float det = dot(e1, pv);
      if (abs(det) < 1e-12) continue;
      float idet = 1.0 / det; vec3 tv = ob - v0;
      float u = dot(tv, pv) * idet; if (u < 0.0 || u > 1.0) continue;
      vec3 qv = cross(tv, e1); float v = dot(db, qv) * idet; if (v < 0.0 || u + v > 1.0) continue;
      float t = dot(e2, qv) * idet;
      if (t > 1e-6 && t < best) { best = t; bn = cross(e1, e2); bmat = v0w.w; }
    }
    float tcell = min(min(tnext.x, tnext.y), tnext.z);
    if (best <= tcell) break;                                                   // a hit inside this cell cannot be beaten by a farther cell
    if (tcell > tex) break;                                                     // left this body's box: the next cells belong to another body of the grid
    if (tnext.x < tnext.y && tnext.x < tnext.z) { c.x += stp.x; if (c.x < 0 || c.x >= u_mn.x) break; tnext.x += tdel.x; }
    else if (tnext.y < tnext.z) { c.y += stp.y; if (c.y < 0 || c.y >= u_mn.y) break; tnext.y += tdel.y; }
    else { c.z += stp.z; if (c.z < 0 || c.z >= u_mn.z) break; tnext.z += tdel.z; }
  }
  if (best > 1e29) return false;
  bn = normalize(bn);
  vec3 nwld = vec3(cy * bn.x + sy * bn.z, bn.y, -sy * bn.x + cy * bn.z);        // the normal back into the world (forward yaw)
  if (dot(nwld, rd) > 0.0) nwld = -nwld;                                        // two-sided: face the viewer
  tw = best * sc; nw = nwld; mid = bmat; return true;
}
void main() {
  float a = (u_res.x * 0.5 - gl_FragCoord.x) / u_focal;
  float b = (u_res.y * 0.5 - gl_FragCoord.y) / u_focal;
  vec3 rd = normalize(u_fwd + a * u_right + b * u_up);
  vec3 ro = u_eye;

  float bestT = 1e30;
  vec3  col   = u_sky;
  bool  hit = false, self_lit = false;
  int   face = -1;
  vec3  gacc = vec3(0.0);
  float mshade = -1.0;
  float gA = 0.0;
  float wT = 1e30; vec3 wC = vec3(0.0);   // D196: the nearest translucent box (poured water), blended after the terrain hit is known
  bool mirror_hit = false; vec3 mp = vec3(0.0), mn = vec3(0.0); float mir_tint = 1.0;   // D198: a pixel that hits a mirror cell (shape 7) is traced ONCE more along the reflected ray; every other pixel runs this loop once
  for (int bounce = 0; bounce < 2; bounce++) {

  for (int i = 0; i < u_nbox; i++) {
    float t; int f;
    /* ORIENTED BOX (2026-12-20): on a globe a piece points along the ball normal. Turn the RAY into the box frame (the rotation that carries world up onto n, applied transposed, about the pivot); a rigid turn keeps t, so it still competes with bestT. Everything below uses the BOX-frame bro/brd. */
    vec3 bro = ro, brd = rd;
    if (abs(u_bpv[i].y) > 1e-4 && dot(u_bup[i], u_bup[i]) <= 0.25) {   // 2026-12-24 YAW (owner: the car must turn smoothly, not in four steps): a piece that is NOT tilted may carry a yaw: its pivot slot holds (x, angle in radians, z). Turn the RAY about that vertical axis into the box frame (a rigid turn keeps t); skins and voxel models turn with it. Any tilted piece (globe, rig limbs) keeps the old path below; angle 0 = untouched.
      float ya = -u_bpv[i].y, cyw = cos(ya), syw = sin(ya); vec2 o2 = ro.xz - u_bpv[i].xz;
      bro = vec3(u_bpv[i].x + cyw * o2.x - syw * o2.y, ro.y, u_bpv[i].z + syw * o2.x + cyw * o2.y);
      brd = vec3(cyw * rd.x - syw * rd.z, rd.y, syw * rd.x + cyw * rd.z);
    }
    else
    if (dot(u_bup[i], u_bup[i]) > 0.25) {   // 2026-12-23 (rig limbs, STAGE 2): any piece with a non-zero up is turned, not only globe pieces (only globe pieces and tilted rig limbs ever set it)
      vec3 bn = normalize(u_bup[i]); vec3 bv = vec3(bn.z, 0.0, -bn.x); float bk = 1.0 / max(1.0 + bn.y, 1e-3);
      vec3 o = ro - u_bpv[i];
      bro = u_bpv[i] + (o - cross(bv, o) + cross(bv, cross(bv, o)) * bk);
      brd = rd - cross(bv, rd) + cross(bv, cross(bv, rd)) * bk;
    }
    if (!slab(bro, brd, u_bmin[i], u_bmax[i], t, f) || t >= bestT) continue;
    int raw = u_bmdl[i];
    bool tiled = raw >= 256;      // a tile-faced piece: the model voxels are CELLS, r = top tile, g = side tile
    if (tiled) raw -= 256;
    bool swp = raw >= 128;
    int mdl = swp ? raw - 128 : raw;
    if (mdl < 0) {
      if (u_bcol[i].a > 0.6 && u_bcol[i].a < 0.8) { if (t < wT) { wT = t; wC = u_bcol[i].rgb; } continue; }   // D196 translucent box: do not stop the ray
      bool wire = (u_bcol[i].a > 0.12 && u_bcol[i].a < 0.4);
      float we = (u_bcol[i].a < 0.2) ? u_wire_thin : u_wire_edge;
      if (wire && !on_edge(bro + brd * t, u_bmin[i], u_bmax[i], we)) continue;
      bestT = t; col = u_bcol[i].rgb; hit = true; mshade = -1.0;
      self_lit = (u_bcol[i].a < 0.5); face = f;
      continue;
    }
    /* raymarch the dense model grid inside the box (fixed sub-cell step) */
    vec3 bsz = max(u_bmax[i] - u_bmin[i], vec3(1e-4));
    ivec3 md0 = u_mdim[mdl];
    ivec3 md = swp ? md0.zyx : md0;
    vec3  cellw = bsz / vec3(md);
    float mn = min(min(cellw.x, cellw.y), cellw.z);
    float stepT = 0.5 * mn / max(length(brd), 1e-4);
    float mt = max(t, 0.0) + stepT * 0.5;
    ivec3 pli = ivec3(-1);
    for (int k = 0; k < 220; k++) {
      vec3 wp = bro + brd * mt;
      vec3 lf = (wp - u_bmin[i]) / bsz;
      if (lf.x < -0.02 || lf.y < -0.02 || lf.z < -0.02 ||
          lf.x > 1.02 || lf.y > 1.02 || lf.z > 1.02) break;
      ivec3 li0 = clamp(ivec3(lf * vec3(md)), ivec3(0), md - 1);
      ivec3 li = swp ? li0.zyx : li0;
      vec4 mv = texelFetch(u_mdl, ivec3(li.x, li.y, mdl * 16 + li.z), 0);
      if (mv.a > 0.5 && tiled) {
        // the exact entry point on the CELL, so each face shows the whole tile picture (the ship's tile cubes are drawn the same way)
        vec3 vmin = u_bmin[i] + vec3(li0) * cellw;
        float tt; int ff;
        vec3 hp = bro + brd * mt;
        if (slab(bro, brd, vmin - 0.0004, vmin + cellw + 0.0004, tt, ff)) { tt = max(tt, t); hp = bro + brd * tt; } else { tt = mt; ff = f; }
        vec3 fr = clamp((hp - vmin) / cellw, 0.0, 0.999);
        vec2 tuv;
        if (ff == 2 || ff == 3)      tuv = vec2(fr.x, fr.z);
        else if (ff == 4 || ff == 5) tuv = vec2(fr.x, 1.0 - fr.y);
        else                         tuv = vec2(fr.z, 1.0 - fr.y);
        int tl = (ff == 2 || ff == 3) ? int(mv.r * 255.0 + 0.5) : int(mv.g * 255.0 + 0.5);
        vec4 px = texelFetch(u_ptex, ivec3(clamp(ivec2(tuv * 24.0), ivec2(0), ivec2(23)), tl), 0);
        if (tt < bestT) { bestT = tt; col = px.rgb; hit = true; self_lit = (u_bcol[i].a < 0.5); face = ff; mshade = (ff == 3) ? 1.0 : 0.75; }
        break;
      }
      if (mv.a > 0.5) {
        if (mt < bestT) { bestT = mt; col = mv.rgb; hit = true; self_lit = (u_bcol[i].a < 0.5); face = f; mshade = -1.0;
          if (!swp && pli.x >= 0) {      // the face of the VOXEL the ray entered, not of the piece's box: top bright, sides dimmer, the two side axes differ, so a lump of voxels reads as a solid
            ivec3 dd = li0 - pli; ivec3 ad = abs(dd);
            if (ad.y >= ad.x && ad.y >= ad.z && ad.y > 0) mshade = dd.y < 0 ? 1.0 : 0.5;
            else if (ad.x >= ad.z && ad.x > 0) mshade = 0.82;
            else if (ad.z > 0) mshade = 0.66;
          }
        }
        break;
      }
      pli = li0;
      mt += stepT;
    }
  }

  // TRUE GEOMETRY (2026-12-13): the analytic shapes compete with the boxes through bestT; a ray that starts inside a shape does not draw it
  for (int g = 0; g < u_ngeo; g++) {
    float gt = 0.0; vec3 gn = vec3(0.0); bool gin = false, gh = false;
    int gk = int(GA(g).x + 0.5);
    vec3 gro = ro, grd = rd;
    int gfr = int(GB(g).a + 0.5) - 1;
    if (u_globe != 0 && gfr >= 0 && dot(u_gup[gfr], u_gup[gfr]) > 0.25) {   // the box maths above: a rigid turn keeps t, so the shape still competes with bestT
      vec3 bn = normalize(u_gup[gfr]); vec3 bv = vec3(bn.z, 0.0, -bn.x); float bk = 1.0 / max(1.0 + bn.y, 1e-3);
      vec3 o = ro - u_gpv[gfr];
      gro = u_gpv[gfr] + (o - cross(bv, o) + cross(bv, cross(bv, o)) * bk);
      grd = rd - cross(bv, rd) + cross(bv, cross(bv, rd)) * bk;
    }
    if (gk == 0) gh = geo_prism(gro, grd, g, gt, gn, gin); else if (gk == 1) gh = geo_cyl(gro, grd, g, gt, gn, gin); else gh = geo_cap(gro, grd, g, gt, gn, gin);
    if (!gh || gin || gt >= bestT) continue;
    bestT = gt; col = GB(g).rgb; hit = true; self_lit = false; face = -1;
    mshade = gn.y > 0.5 ? 1.0 : (gn.y < -0.5 ? 0.5 : (abs(gn.x) >= abs(gn.z) ? 0.82 : 0.66));   // the same face shades the terrain uses
  }
  // TRIANGLE MESH (2026-12-20): competes through bestT like the shapes above; lit by one fixed light so the form reads (0.35 ambient + 0.65 diffuse, the same shade the CPU rasteriser uses)
  if (u_mesh != 0) {
    for (int mi = 0; mi < u_ninst; mi++) {      // one instance (the single mesh) or several bodies of the same grid; each competes through bestT
      float mt = 0.0, mid = 0.0; vec3 mn = vec3(0.0);
      if (mesh_ray(ro, rd, mi, mt, mn, mid) && mt < bestT) {
        bestT = mt; col = mid > 6.5 ? u_mcolx[3] : mid > 5.5 ? u_mcolx[2] : mid > 4.5 ? u_mcolx[1] : mid > 3.5 ? u_mcolx[0] : mid > 2.5 ? u_mcol3 : mid > 1.5 ? u_icol[mi * 3 + 2] : mid > 0.5 ? u_icol[mi * 3 + 1] : u_icol[mi * 3]; hit = true; self_lit = false; face = -1;
        mshade = 0.35 + 0.65 * max(0.0, dot(mn, normalize(vec3(0.3, 0.5, -1.0))));   // the board looks along +z, so the light comes from the camera side (-z)
      }
    }
  }

  if (u_globe != 0) {
    vec3 gc = u_globe_c.xyz; float R0 = max(u_globe_c.w, 1.0); float Rt = R0 + 2.2; float gt = 0.0; bool gok = false; vec3 gp = vec3(0.0);
    float camH = length(ro - gc) - R0;
    /* CORE (2026-12-20, owner: fill the Earth so it does not look see-through up close): a ray that starts under the crust sees a solid interior, magma orange darkening with depth. */
    if (camH < 2.2 && length(ro - gc) < Rt && 0.0 < bestT) {
      float dep = clamp(length(ro - gc) / R0, 0.0, 1.0);
      bestT = 0.02; col = mix(vec3(1.0, 0.55, 0.12), vec3(0.45, 0.10, 0.02), 1.0 - dep); hit = true; self_lit = true; face = -1; mshade = 1.0;
    }
    int kmax = camH > 28.0 ? 1 : 4;   /* far: one sphere hit. Close: the bump refine. A far view does not pay for forests. */
    for (int k = 0; k < 4; k++) {
      if (k >= kmax) break;
      float ts;
      if (!geo_sphere(ro, rd, gc, Rt, ts) || ts >= bestT) { if (k == 0) gok = false; break; }   /* a refine miss at a grazing angle keeps the shell hit already found (2026-12-20: it used to drop the surface and show space through the ground) */
      gp = ro + rd * ts; gok = true; gt = ts;
      ivec2 cc = clamp(ivec2(floor(gp.xz - gc.xz + gc.xz + vec2(0.5))), ivec2(0), textureSize(u_cells, 0) - ivec2(1));
      uint tile = texelFetch(u_cells, cc, 0).r;
      if (kmax > 1 && tile == 2u) { uint hh = uint(cc.x) * 7u + uint(cc.y) * 3u; if ((hh % 9u) == 0u) tile = 5u; }   /* rmmc tree hash, close only */
      float bh = tile == 7u ? 9.0 : tile == 4u ? 6.0 : tile == 5u ? 4.5 : tile == 2u ? 3.2 : tile == 3u ? 1.4 : 0.0;
      if (u_gpal_on != 0) { bh = u_gpal[min(tile, 7u)].w; }
      Rt = R0 + bh;
    }
    if (gok && gt < bestT) {
      vec3 n = normalize(gp - gc);
      ivec2 cc = clamp(ivec2(floor(gp.xz - gc.xz + gc.xz + vec2(0.5))), ivec2(0), textureSize(u_cells, 0) - ivec2(1));
      uint tile = texelFetch(u_cells, cc, 0).r;
      if (kmax > 1 && tile == 2u) { uint hh = uint(cc.x) * 7u + uint(cc.y) * 3u; if ((hh % 9u) == 0u) tile = 5u; }
      vec3 biome = tile == 7u ? vec3(1.0, 0.10, 0.70) : tile == 4u ? vec3(0.90, 0.93, 0.95) : tile == 5u ? vec3(0.16, 0.42, 0.18) : tile == 2u ? vec3(0.24, 0.58, 0.20) : tile == 3u ? vec3(0.76, 0.68, 0.40) : tile == 1u ? vec3(0.10, 0.32, 0.62) : vec3(0.05, 0.16, 0.38);
      if (u_gpal_on != 0) { biome = u_gpal[min(tile, 7u)].rgb; }
      bestT = gt; col = biome; hit = true; self_lit = false; face = -1;
      mshade = clamp(dot(n, normalize(vec3(0.45, 0.55, 0.15))) * 0.9 + 0.12, 0.06, 1.2);
    }
  } else {
  float bt; int bf;
  if (slab(ro, rd, vec3(-1e-3), u_wext + vec3(1e-3), bt, bf)) {
    float tcur = max(bt, 0.0);
    vec3  p = ro + rd * (tcur + 1e-4);
    ivec3 c = clamp(ivec3(floor(p)), ivec3(0), ivec3(u_wext) - 1);
    ivec3 st = ivec3(sign(rd));
    vec3  tdelta = abs(1.0 / rd);
    vec3  tmax;
    for (int i = 0; i < 3; i++) {
      float nb = (st[i] > 0) ? float(c[i] + 1) : float(c[i]);
      tmax[i] = (abs(rd[i]) < 1e-9) ? 1e30 : (nb - ro[i]) / rd[i];
    }
    int ax = bf / 2;
    for (int it = 0; it < 96; it++) {
      if (u_fog_end > u_fog_start && tcur > u_fog_end) break;
      if (c.x < 0 || c.y < 0 || c.z < 0 ||
          c.x >= int(u_wext.x) || c.y >= int(u_wext.y) || c.z >= int(u_wext.z)) break;
      uint gv = texelFetch(u_grid, ivec3(c.x, c.z, c.y), 0).r;
      uint gs = gv >> 5;      // D195 cell shape: 0 full cube, 1 slab (low half), 2..5 stair with its high half toward +z +x -z -x
      uint g = gv & 31u;
      vec4 L = texelFetch(u_leg, ivec2(int(g), 0), 0);
      int lay = int(L.a * 255.0 + 0.5) - 1;
      if (lay >= 0) {
        bool ghosted = false;
        /* real per-cell slab test for the true hit face + t (the DDA
         * step axis is wrong for the first cell - it's the board-bbox
         * entry face, not this voxel's). Matches the CPU DDA. */
        float ct; int cf;
        /* SEAM FIX (2026-11-08): the DDA has just stepped INTO this solid cell, so the ray hits it. The exact slab test can fail by a rounding error exactly on a cell edge or corner (a low camera over a flat floor, columns of different thickness); the old code then fell through to "!ghosted -> break" with NO hit and the pixel showed the SKY: a one-pixel dotted line in the exact sky colour (reproduced offline, bv_gpu_seam_test). Fall back to the DDA's own entry distance and face (stepping +axis enters a cell through its min face 2*ax, stepping -axis through its max face 2*ax+1). */
        bool slab_ok = false, shaped_pass = false;
        if (gs != 0u && gs < 6u) {
          // D195: a shaped cell is up to two boxes (the low half slab, plus the high half of a stair); the nearest hit is the surface, no hit = the ray passes through the empty part and keeps marching
          vec3 cn = vec3(c); float bt = 1e30; int bfc = -1; float t1; int f1;
          if (slab(ro, rd, cn, cn + vec3(1.0, 0.5, 1.0), t1, f1) && t1 < bt) { bt = t1; bfc = f1; }
          if (gs >= 2u) {
            vec3 un = cn + vec3(0.0, 0.5, 0.0), ux = cn + vec3(1.0);
            if (gs == 2u) un.z += 0.5; else if (gs == 3u) un.x += 0.5; else if (gs == 4u) ux.z -= 0.5; else ux.x -= 0.5;
            if (slab(ro, rd, un, ux, t1, f1) && t1 < bt) { bt = t1; bfc = f1; }
          }
          if (bfc >= 0) { ct = bt; cf = bfc; slab_ok = true; } else { ct = 1e30; cf = 0; shaped_pass = true; }
        } else {
          slab_ok = slab(ro, rd, vec3(c), vec3(c) + 1.0, ct, cf);
          if (!slab_ok) { ct = tcur; cf = 2 * ax + ((st[ax] < 0) ? 1 : 0); }
        }
        if (!shaped_pass && ct < bestT) {
          float b0 = bestT, m0 = mshade; bool h0 = hit, s0 = self_lit; int f0 = face; vec3 c0 = col;
          bestT = ct; hit = true; self_lit = false; face = cf; mshade = -1.0;
          vec3 wp = ro + rd * ct;
          if (gs == 7u && bounce == 0) { mirror_hit = true; mp = wp; mn = vec3(0.0); mn[cf / 2] = ((cf & 1) == 0) ? -1.0 : 1.0; }   // D198: remember the mirror face point and its normal (a face index even = entered through the min plane)
          vec3 fr = wp - vec3(c);
          vec2 uv;
          if (cf == 2 || cf == 3)      uv = vec2(fr.x, fr.z);
          else if (cf == 4 || cf == 5) uv = vec2(fr.x, 1.0 - fr.y);
          else                         uv = vec2(fr.z, 1.0 - fr.y);
          vec4 bb = u_lbbox[lay];
          if (bb.z <= bb.x) bb = vec4(0.0, 0.0, 1.0, 1.0);
          vec2 tuv = bb.xy + clamp(uv, 0.0, 0.999) * (bb.zw - bb.xy);
          ivec2 ti = clamp(ivec2(tuv * 16.0), ivec2(0), ivec2(15));
          vec4 tx = texelFetch(u_terr, ivec3(ti, lay), 0);
          col = (tx.a > 0.04) ? tx.rgb : L.rgb;
          if (u_maker != 0) {
            uvec2 sl = texelFetch(u_cells, ivec2(c.x, c.z), 0).rg;
            /* A cell with both a top tile and a different side tile is furniture:
               the top face is the picture, the sides are the extruded edge.
               Walls keep the old split (floor on y=0, wall art above). */
            uint slot = (c.y <= u_zoff) ? sl.x : sl.y;
            if (c.y < u_zoff && u_rock > 0 && cf != 3) slot = uint(u_rock);
            /* Side tile only above the floor. Below it the column is the hung earth, and the rock slot stands. A house wall was painting that column orange (seen 2026-11-11 under the live roof). */
            if (c.y > u_zoff && sl.x != 0u && sl.y != 0u && sl.x != sl.y) slot = (cf == 3) ? sl.x : sl.y;
            if (u_under != 0 && c.y < u_zoff - 1) { uint us = texelFetch(u_cells, ivec2(c.x, c.z + int(u_wext.z)), 0).r; if (us != 0u) slot = us; }
            ivec2 ap = ivec2(int(slot) % u_mk.x, int(slot) / u_mk.x) * u_mk.y + ivec2(clamp(uv, 0.0, 0.999) * float(u_mk.y));
            vec4 at = texelFetch(u_atlas, ap, 0);
            if ((slot == 0u || at.a <= 0.5) && c.y > u_zoff) {
              slot = sl.x;
              ap = ivec2(int(slot) % u_mk.x, int(slot) / u_mk.x) * u_mk.y + ivec2(clamp(uv, 0.0, 0.999) * float(u_mk.y));
              at = texelFetch(u_atlas, ap, 0);
            }
            col = (slot != 0u && at.a > 0.5) ? at.rgb : vec3(0.10, 0.10, 0.12);
            if (c.y < u_zoff && u_rock <= 0 && cf != 3) col *= vec3(0.62, 0.50, 0.42);
          }
          bool isglass = (gs == 6u);   // D197: shape 6 = a glass window cell, drawn see-through (about 35 percent glass over what lies behind)
          if ((is_ghost(c) || isglass) && gA < 0.97) {
            vec3 gc = isglass ? vec3(0.62, 0.80, 0.92) * (cf != 3 ? 0.85 : 1.0) * vec3(u_amb_on != 0 ? u_amb : u_light) : col * (cf != 3 ? 0.75 : 1.0) * vec3(u_amb_on != 0 ? u_amb : u_light);
            float ga = isglass ? 0.35 : u_cuta;
            if (gA < 0.001) { gacc = ga * gc; gA = ga; }
            bestT = b0; hit = h0; self_lit = s0; face = f0; col = c0; mshade = m0; ghosted = true;
          }
        }
        if (!ghosted && !shaped_pass) break;
      }
      /* Plants: an empty cell over solid ground may carry two crossed vertical sprites (the cell
       * diagonals, offset by a hash within +-0.15). The cutout is procedural in plane coords
       * (u along the plane, v up the plant): three tapered blades, or a stem with a coloured
       * head. Empty cutout = the ray marches on; a plant only wins (and stops the DDA) when
       * its t beats the current bestT, so a cube behind the sprite still shows through gaps. */
      if (u_plants > 0.0 && lay < 0 && solid_at(ivec3(c.x, c.y - 1, c.z)) && plant_hash01(c.x, c.z, u_plant_seed) < u_plants) {
        bool flower = plant_hash01(c.x, c.z, u_plant_seed + 101) >= 0.70;
        float phgt = 0.55 + 0.45 * plant_hash01(c.x, c.z, u_plant_seed + 202);
        vec2 poff = vec2(plant_hash01(c.x, c.z, u_plant_seed + 303) - 0.5, plant_hash01(c.x, c.z, u_plant_seed + 404) - 0.5) * 0.30;
        vec3 pcol = vec3(0.85, 0.12, 0.10);   // flower head palette: red, yellow, white, blue
        if (flower) {
          int pick = int(plant_hash(c.x, c.z, u_plant_seed + 505) % 4u);
          pcol = pick == 0 ? vec3(0.85, 0.12, 0.10) : (pick == 1 ? vec3(0.92, 0.80, 0.14) : (pick == 2 ? vec3(0.96, 0.96, 0.92) : vec3(0.20, 0.32, 0.92)));
        }
        float pt_best = 1e30; vec3 pc_best = vec3(0.0); bool p_won = false;
        for (int pi = 0; pi < 2; pi++) {
          vec3 pn = (pi == 0) ? normalize(vec3(1.0, 0.0, -1.0)) : normalize(vec3(1.0, 0.0, 1.0));
          vec3 pp0 = (pi == 0) ? vec3(float(c.x) + poff.x, float(c.y), float(c.z) + poff.y)
                               : vec3(float(c.x) + 1.0 + poff.x, float(c.y), float(c.z) + poff.y);
          float dn = dot(rd, pn);
          if (abs(dn) < 1e-6) continue;
          float pt = dot(pp0 - ro, pn) / dn;
          if (pt <= 0.0 || pt >= pt_best) continue;
          vec3 hp = ro + rd * pt;
          if (hp.x < float(c.x) || hp.x > float(c.x) + 1.0 || hp.z < float(c.z) || hp.z > float(c.z) + 1.0) continue;
          float pu = (pi == 0) ? hp.x - (float(c.x) + poff.x) : (float(c.x) + 1.0 + poff.x) - hp.x;
          float pv = (hp.y - float(c.y)) / phgt;
          if (pu < 0.0 || pu > 1.0 || pv < 0.0 || pv > 1.0) continue;
          vec3 mc = vec3(0.0); bool mask = false;
          if (flower) {
            if (abs(pu - 0.5) < 0.035 && pv < 0.78) { mask = true; mc = vec3(0.14, 0.46, 0.12); }
            float dx = (pu - 0.5) * 1.4142, dy = pv - 0.84;
            if (dx * dx + dy * dy < 0.024) { mask = true; mc = pcol; }
          } else {
            if (pv < 1.00 && abs(pu - 0.28) < 0.11 * (1.0 - pv)) { mask = true; mc = vec3(0.08, 0.36, 0.08); }
            if (pv < 0.78 && abs(pu - 0.50) < 0.13 * (1.0 - pv / 0.78)) { mask = true; mc = vec3(0.15, 0.53, 0.11); }
            if (pv < 0.90 && abs(pu - 0.72) < 0.10 * (1.0 - pv / 0.90)) { mask = true; mc = vec3(0.05, 0.30, 0.06); }
          }
          if (mask) { pt_best = pt; pc_best = mc; p_won = true; }
        }
        if (p_won && pt_best < bestT) { bestT = pt_best; col = pc_best; hit = true; self_lit = false; face = 3; mshade = -1.0; break; }
      }
      if (tmax.x < tmax.y) { if (tmax.x < tmax.z) ax = 0; else ax = 2; }
      else               { if (tmax.y < tmax.z) ax = 1; else ax = 2; }
      tcur = tmax[ax];
      c[ax]   += st[ax];
      tmax[ax] += tdelta[ax];
    }
  }
  }

  if (mirror_hit && bounce == 0) {   // D198: restart from the mirror along the reflected ray; the accumulated see-through layers stay, bounce cap 1
    ro = mp + mn * 1e-3; rd = reflect(rd, mn); mir_tint = 0.9;
    bestT = 1e30; col = u_sky; hit = false; self_lit = false; face = -1; mshade = -1.0; wT = 1e30; mirror_hit = false;
    continue;
  }
  break;
  }

  /* SKY LAYERS (D227): march each layer's slab y0..y0+thickness and stop at the first cloud column; the earliest hit wins and a cloud in FRONT of the terrain hit (or with none) is drawn. Zero boxes, zero models. */
  if (u_cl_n > 0 && u_clear == 0) {
    float bestC = 1e30, hy1 = 0.0; vec3 colC = vec3(0.0);
    for (int li = 0; li < 10; li++) {
      if (li >= u_cl_n) break;
      vec4 a = u_cl_a[li]; ivec4 b = u_cl_b[li]; float y0 = a.x, y1 = a.x + max(a.y, 1.0);
      float dy = abs(rd.y) < 1e-5 ? 1e-5 : rd.y; float ta = (y0 - ro.y) / dy, tb = (y1 - ro.y) / dy;
      float t0 = max(min(ta, tb), 0.0), t1 = max(max(ta, tb), 0.0);
      if (t1 <= 0.0 || t0 >= 400.0 || t0 >= bestT || t0 >= bestC) continue;
      t1 = min(t1, min(bestT, 400.0));
      int n = int(clamp(ceil((t1 - t0) / 0.45), 1.0, 48.0)); float dt = (t1 - t0) / float(n);
      for (int s = 0; s < 48; s++) {
        if (s >= n) break;
        float t = t0 + (float(s) + 0.5) * dt; vec3 p = ro + rd * t; int cx = int(floor(p.x)), cz = int(floor(p.z));
        float hg = cl_hgt(li, cx, cz);
        if (hg > 0.0 && p.y - y0 < hg) {
          float v = 0.93 + 0.07 * float(cloud_hash(cx, cz, b.z + 3) % 100u) / 99.0;   // each cell a little different (stays above the probes' white bar)
          float rel = clamp((p.y - y0) / hg, 0.0, 1.0);                                // low in the column = a little darker
          float shade = (rd.y < 0.0) ? mix(0.92, 1.0, rel) : 0.80;                    // from above the lit top; from below the shaded underside
          float rim = 1.0; float fx = fract(p.x), fz = fract(p.z);
          if ((cl_hgt(li, cx + 1, cz) < 0.5 && fx > 0.75) || (cl_hgt(li, cx - 1, cz) < 0.5 && fx < 0.25) || (cl_hgt(li, cx, cz + 1) < 0.5 && fz > 0.75) || (cl_hgt(li, cx, cz - 1) < 0.5 && fz < 0.25)) rim = 0.90;
          bestC = t; hy1 = y1; colC = cl_colour(b.w) * shade * v * rim; break;
        }
      }
    }
    if (bestC < bestT) {
      /* CLOUD FADE (D229, 2026-12-08, owner: a shippable fix, an intuitive effect): a cloud is SOLID seen from below (the sky ceiling), a translucent VEIL seen from above (you see the ground through it, like looking down on a cloud sea), and it DISSOLVES as it gets near the camera (no white wall when you fly into it). One blend, no camera rule, no per-page setting. */
      float cl_above = (ro.y > hy1) ? 1.0 : 0.0;
      float cl_alpha = mix(1.0, 0.38, cl_above) * smoothstep(1.5, 9.0, bestC);
      if (cl_alpha > 0.985) { col = colC; bestT = max(bestC, 0.001); hit = true; self_lit = true; face = -1; gA = 0.0; wT = 1e30; }
      else if (cl_alpha > 0.004) { col = mix(hit ? col : u_sky, colC, cl_alpha); if (!hit) { hit = true; self_lit = true; face = -1; gA = 0.0; wT = 1e30; bestT = max(bestC, 0.001); } }
    }
  }
  /* Missed rays show the whole parallax picture. A screen-pixel
   * fetch only ever showed two rows, which wrapped as stripes.
   * u and v come from the ray that was already cast. This does not
   * write the camera. */
  if (!hit && u_para_on != 0 && u_clear == 0) {
    vec2 sz = max(u_para_size, vec2(1.0));
    float u = atan(rd.x, rd.z) / 6.2831853 + 0.5;
    float v = clamp(0.5 - rd.y * 0.5, 0.0, 0.999);
    if (u_para_loop.x < 0.5) u = clamp(u, 0.0, 0.999);
    else u = fract(u);
    ivec2 p = ivec2(clamp(vec2(u, v) * sz, vec2(0.0), sz - 1.0));
    col = texelFetch(u_para, p, 0).rgb;
  }
  if (hit && !self_lit) {
    if (mshade > 0.0) col *= mshade; else if (face != 3) col *= 0.75;
    vec3 L = vec3(u_amb_on != 0 ? u_amb : u_light);
    if (u_nl > 0) {
      vec3 hp = ro + rd * bestT;
      for (int i = 0; i < u_nl; i++) { float f = clamp(1.0 - distance(hp, u_lpos[i].xyz) / max(u_lpos[i].w, 1e-3), 0.0, 1.0); L += u_lcol[i].rgb * (u_lcol[i].a * f * f); }
    }
    col *= L;
  }
  if (mir_tint < 1.0) col *= mir_tint;   // D198: a mirror reflects a little less than it receives
  if (wT < bestT && gA < 0.001) { const float WATER_A = 0.6; gacc = WATER_A * wC * vec3(u_amb_on != 0 ? u_amb : u_light); gA = WATER_A; }   // D196 looks-only constant: poured water shows 60 percent water over what lies behind it
  if (gA > 0.0) col = gacc + (1.0 - gA) * col;
  float fa = (!hit && u_clear != 0) ? 0.0 : 1.0;
  if (gA > 0.0) fa = max(fa, gA);
  if (hit && u_fog_end > u_fog_start) {
    float f = smoothstep(u_fog_start, u_fog_end, bestT);
    if (u_clear != 0) fa = 1.0 - f;
    else col = mix(col, u_sky, f);
  }
  if ((u_globe != 0 || u_space != 0) && !hit) {
    col = vec3(0.012, 0.015, 0.032);
    vec2 sg = floor(rd.xy * 380.0 + rd.z * 90.0);
    float star = fract(sin(dot(sg, vec2(12.9898, 78.233))) * 43758.5453);
    if (star > 0.993) col += vec3(0.75, 0.82, 1.0) * (star - 0.993) * 50.0;
    vec3 sunD = normalize(vec3(0.45, 0.55, 0.15));
    vec3 moonD = normalize(vec3(-0.55, 0.35, 0.25));
    vec3 marsD = normalize(vec3(0.20, 0.28, -0.70));
    vec3 holeD = normalize(vec3(-0.15, 0.12, 0.85));
    float sd = dot(rd, sunD);
    if (sd > 0.9985) col = vec3(1.0, 0.96, 0.78);
    else if (sd > 0.992) col = mix(col, vec3(1.0, 0.82, 0.40), smoothstep(0.992, 0.9985, sd));
    float mdn = dot(rd, moonD);
    if (mdn > 0.9992) col = vec3(0.82, 0.84, 0.90);
    float mrd = dot(rd, marsD);
    if (mrd > 0.99955) col = vec3(0.75, 0.30, 0.16);
    float hd = dot(rd, holeD);
    if (hd > 0.99945) col = vec3(0.0);
    else if (hd > 0.9988 && hd < 0.99925) col = vec3(0.95, 0.55, 0.12);
    else if (hd > 0.9972) col = mix(col, vec3(0.12, 0.04, 0.02), smoothstep(0.9972, 0.9988, hd));
  }
  /* PARTICLES (2026-12-14, bv_particles.inc): soft translucent spheres (smoke, fire, sparks) blended over the finished picture, far to near (the renderer sorts them). A particle behind the
   * surface this ray hit is skipped. The edge fades (1 - d2/r2 squared) so a puff reads as a cloud, not a ball. Looks only: no light, no shadow. GENERIC V1. */
  float pa = 0.0;
  for (int i = 0; i < 128; i++) {
    if (i >= u_np) break;
    vec3 oc = u_pp[i].xyz - ro; float tc = dot(oc, rd);
    if (tc <= 0.0 || (hit && tc > bestT)) continue;
    float r2 = u_pp[i].w * u_pp[i].w, d2 = dot(oc, oc) - tc * tc;
    if (d2 >= r2) continue;
    float f = 1.0 - d2 / r2, a = u_pc[i].a * f * f;
    col = mix(col, u_pc[i].rgb, a); pa = max(pa, a);
  }
  fa = max(fa, pa);
  o_col = vec4(clamp(col, 0.0, 1.0), fa);
}
