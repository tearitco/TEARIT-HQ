/* bv_gpu_raymarch - Path A (BV-GPU-RENDER-DESIGN.md): the 3D voxel
 * raymarch on the GPU via headless EGL + GLES3, instead of the OpenMP
 * CPU loop in bv_render_3d.c.
 *
 * bv_render_3d.c fills a BvGpuScene from the same locals its CPU loop
 * uses and calls bv_gpu_raymarch(). Return 0 = the RGBA frame is in
 * `out` (w*h*4, top-left origin, same as the CPU buffer). Non-zero =
 * GL/EGL unavailable or failed -> caller runs the CPU loop.
 *
 * Persistence: by default every call builds and tears down the EGL
 * context (fine for the one-shot CPU-replacement mode, but ~0.25s of
 * driver init dominates). bv_gpu_set_persistent(1) keeps the context +
 * program + textures resident across calls - the daemon (bv_render_3d
 * --daemon) does this once, then each frame is ~1-5ms.
 *
 * v1 scope: terrain DDA + flat-colour AABBs for entities / hero /
 * trees / xelector / sun / moon + one ground light level + one sky
 * colour. No phymoji voxel detail, no per-column shadow rays (v3). */
#ifndef BV_GPU_RAYMARCH_H
#define BV_GPU_RAYMARCH_H

#include <stddef.h>

#define BV_GPU_MAX_LEGEND 64
#define BV_GPU_MAX_BOX    128
#define BV_GPU_MAX_PTEX   32     /* tile pictures a frame can carry for tile-faced pieces */
#define BV_GPU_PTEX_PX    24
#define BV_GPU_MAX_MODEL  88     /* charset extrusions share this list with hero/trees; 24 left classic-board people as flat boxes */
#define BV_GPU_MDL_DIM    32     /* max local grid side */
#define BV_GPU_MDL_DEPTH  16     /* phymoji lz is 0..7; vehicle pieces (ship_01) use up to 16 */

typedef struct {
    float min_x, min_y, min_z;   /* world-space AABB */
    float max_x, max_y, max_z;
    float r, g, b;               /* 0..1 flat colour (used when model < 0) */
    int   self_lit;              /* 1 = skip the ground-light multiply (sun/moon) */
    int   wire;                  /* 0 = solid, 1 = edges only (wire_edge wide), 2 = thin edges (wire_thin wide), 3 = translucent (D196: blended over what is behind, poured water) */
    int   model;                 /* >=0 -> raymarch phymoji model[model] inside the box instead of a flat fill */
    float up_x, up_y, up_z;      /* GLOBE pieces (2026-12-20): the direction this piece points (planet centre to its cell); 0,0,0 = upright (the default). The shader rotates the ray into the box frame about pv_*, so a tower stands straight out of the ball at every cell */
    float pv_x, pv_y, pv_z;      /* the pivot the rotation turns about (centre of the piece's base) */
} BvGpuBox;

/* TRUE GEOMETRY (2026-12-13, BOOK 16.game ENGINE-GEOMETRY-LAYER-SCOPE...): analytic shapes beside the boxes, tested per pixel in the shader with the same maths as bv_geom_ray.inc.
 * kind 0 = convex prism (n <= 8 corners vx,vz in the XZ plane, solid between y0 and y1; a turned box is a 4-corner prism), 1 = upright cylinder (centre cx,cz = a[0],a[2]... see below), 2 = capsule (round rail).
 * prism: y0,y1,n,vx[],vz[]   cylinder: y0,y1, r in rad, centre in a[0] (x) and a[2] (z)   capsule: rad, ends a[] and b[] (x,y,z). rgb 0..1 flat colour. A ray that starts inside a shape does not draw it. */
#define BV_GPU_MAX_PART 128   /* particles per frame: two vec4 each (the shader arrays u_pp and u_pc must match); the renderer keeps the nearest ones */
#define BV_GPU_MAX_GEO 2048   /* shapes the GPU sees PER FRAME: one data-texture ROW each (8 RGBA32F texels, texture unit 8; was 64 uniform vec4 arrays until 2026-12-14, which dropped the rest silently). A page may hold more: the renderer keeps the nearest ones and reports gpu_geo_dropped */
typedef struct {
    int   kind;
    float y0, y1, rad;
    float a[3], b[3];
    float rgb[3];
    int   n;
    float vx[8], vz[8];
    char  name[24];              /* the geometry row name (the loader matches SPIN rows by it) */
    float spin_dps, spin_x, spin_z; /* MOTION: degrees per second about the pivot (cell space), 0 = still; applied by bvg_spin before placing; the GPU never reads these */
    int   frame1;                /* GLOBE (2026-12-21): 0 = none; n = this shape belongs to anchor n-1 (geom3d.txt ANCHOR row): it is lifted onto the ball at that cell and the shader turns the ray about the anchor so the shape stands along the surface normal (same maths as BvGpuBox.up_*). */
} BvGpuGeo;

typedef struct {
    int   w, h;                  /* output frame size (always written full) */
    int   lod_step;              /* 1 = full res; >1 = raymarch at w/step x h/step and nearest-upscale (motion frames) */
    float focal;                 /* cam.focal (already fov/height-derived) */

    float eye[3], fwd[3], right[3], up[3];   /* camera, world space */

    /* voxel grid: board3d[lvl][row][col], glyph byte per cell.
     * dims: cols = board_w, rows = board_h, levels = z_count.
     * world extents: X in [0,board_w], Y in [0,z_count], Z in [0,board_h]. */
    int   board_w, board_h, z_count;
    const unsigned char *grid;   /* board_w*board_h*z_count bytes, index (col + row*board_w + lvl*board_w*board_h) */

    /* legend: glyph byte -> colour + solidity. Bytes not listed = air. */
    int   legend_n;
    unsigned char legend_glyph[BV_GPU_MAX_LEGEND];
    float legend_rgb[BV_GPU_MAX_LEGEND][3];   /* 0..1 flat fallback colour */
    /* per-legend terrain texture: a 16x16 RGBA slice (from the glyph's
     * emoji_assets/<hex>/voxels_16.csv) + the opaque bounding box to
     * crop to (0..1). has_tex=0 -> slice is ignored, flat colour used. */
    int   legend_has_tex[BV_GPU_MAX_LEGEND];
    unsigned char legend_tex[BV_GPU_MAX_LEGEND][16 * 16 * 4];
    float legend_bbox[BV_GPU_MAX_LEGEND][4];  /* u0,v0,u1,v1 in 0..1 */

    float light_level;           /* ground light 0..1 (ambient floor already applied) */
    /* Local lights (a desk's lights.pdl, opt-in): light_amb_on != 0 REPLACES the sun's light_level with light_amb for this desk (a ship interior is lit by its own lamps, not the clock); each light adds colour * strength * (1 - d / radius)^2 at a hit point d cells away.
     * pos = x, y, z (world cells, the same space as the grid and the boxes), radius; col = r, g, b (0..1), strength. light_n == 0 and light_amb_on == 0 draws exactly as before. */
#define BV_GPU_MAX_LIGHT 8
    int   light_n, light_amb_on; float light_amb;
    float light_pos[BV_GPU_MAX_LIGHT][4], light_col[BV_GPU_MAX_LIGHT][4];
    float sky[3];                /* 0..1 */

    /* maker_view (RPG Maker tile terrain): per-cell atlas. When maker != 0 the grid holds solid voxels (legend glyph 1) and each hit
     * voxel is textured from the atlas: level 0 uses the cell's floor slot, levels above use its wall slot. cells = cells_w*cells_h
     * pairs of uint16 {floor_slot, wall_slot} (slot 0 = blank); atlas = RGBA8 atlas_w x atlas_h, atlas_cols tiles per row of tile_px px.
     * maker_id changes whenever the atlas/cell data changes (the GL textures are re-uploaded only then). */
    int   rock;                 /* maker maps: atlas slot of the hung (negative z) blocks, 0 = none */
    int   zoff;                 /* maker maps: grid level of the floor (levels below it are DEPTH blocks) */
    int   maker, maker_id, atlas_w, atlas_h, atlas_cols, tile_px, cells_w, cells_h;
    const unsigned short *under;   /* maker maps, optional: cells_w * cells_h tile slots of a second solid run under a column (see the cells.txt tokens 4..6 in bv_render_3d.c); a voxel below the floor level minus one in such a column is painted with this slot. NULL = none. */
    const unsigned char  *atlas;
    const unsigned short *cells;
    /* Far-plane sky. Sampled only when a ray misses. para == NULL keeps u_sky.
     * loop tiles across the frame. The camera vectors are not involved. */
    const unsigned char *para;
    int para_w, para_h, para_loop_x, para_loop_y;
    int para_ver;               /* bumped when the sky pixels change under the same maker_id (a day / night phase change): re-upload */
    int see_through;             /* view.pdl see_through=1: no sky, no parallax, miss alpha 0 */
    float fog_start, fog_end;    /* distance fog in cells: hits fade to the sky colour between start and end; fog_end <= fog_start = off */
    float wire_edge, wire_thin;  /* edge half-widths in cells for wire 1 / wire 2; 0 = defaults (0.10 / 0.03) */
    int   cut_on, cut_y;         /* see-through cutaway: cells with level >= cut_y between the eye and cut_pos are blended over what is behind them */
    float cut_pos[3], cut_r, cut_a;  /* cut_pos = world point to keep visible (the character); cut_r = half-width of the blended wall face in cells (0 = 8); cut_a = opacity of the blended cells (0 = 0.3) */
    float cut_depth;            /* how many cells toward the camera the face reaches (0 = 12) */
    int   cut_base;             /* a column must reach this many levels above cut_y to count as a wall (the map's own extrusion height); 0 = no height test */
    int   cloud_on, cloud_clump, cloud_pct, cloud_seed;   /* D226 SKY LAYER: ray-plane cloud slab, zero boxes */
    float cloud_y, cloud_h, cloud_w, cloud_d;             /* slab bottom (world y), thickness, map width, map depth in cells */
    int   space;                  /* view.pdl space_sky=1 (2026-12-19): the globe pages' space background (dark sky, stars, sun, moon, black hole) on ANY page; 0 = unchanged. */
    int   globe;                  /* cells.txt globe=1: one smooth sphere instead of the voxel columns. 0 = the picture is unchanged. */
    float globe_c[4];             /* xyz centre in the same space as the eye, w = sea-level radius */
    int   gpal_on;                /* 1 = this page carries its own per-tile palette (cells.txt gpal_<tile>=r,g,b,h) */
    float gpal[8][4];             /* per tile code 0..7: rgb 0..1 and height in cells */
    int   cl_n; float cl_a[10][4]; int cl_b[10][4];        /* D227 SKY LAYERS (up to 10 kinds): a = y, thickness, map width, map depth; b = clump, pct, seed, look (0 puffy 1 flat 2 thin 3 dark) */
    float plants;                                          /* crossed-sprite plants on empty cells above solid ground: density 0..1, 0 = off (zero-initialised scenes keep the old picture) */
    int   plant_seed;                                      /* plant placement hash seed */
    int   box_n;
    BvGpuBox box[BV_GPU_MAX_BOX];
    int   geo_n;                  /* true-geometry shapes (BvGpuGeo above); 0 = none, the picture is exactly as before */
    BvGpuGeo geo[BV_GPU_MAX_GEO];
    int   geo_nframe;             /* GLOBE shape frames (one per ANCHOR row, at most 16): up = the ball normal at the anchor, pv = the pivot (centre of the group's base); the frame of a shape is BvGpuGeo.frame1 - 1 */
    float geo_up[48][3];
    float geo_pv[48][3];
    /* TRIANGLE MESH (2026-12-20, owner: "i want it in real 3d"): ONE triangle mesh drawn per pixel by the shader through a uniform grid (bv_raymarch.frag mesh_ray). mesh_blob is the file written by
     * makehuman_grid_op (header: u32 magic 0x4D475231, nx, ny, nz, ntris, nlist; f32 bmin x y z, cell size; then ntris*9 f32, nx*ny*nz*(u32 offset, u32 count), nlist u32). The scene does NOT own the
     * bytes. mesh_ver changes whenever the blob does (the textures are rebuilt then and only then). world = mesh_pos + mesh_scale * R(mesh_yaw about +y) * mesh. mesh_blob NULL (a zero-initialised scene) = no mesh, the picture is exactly as before. */
    const unsigned char *mesh_blob; unsigned long mesh_len; unsigned mesh_ver;
    float mesh_pos[3], mesh_scale, mesh_yaw, mesh_col[3];
    float mesh_col1[3], mesh_col2[3], mesh_col3[3];   /* colours of materials 1..3 (garments); the file format v2 (magic 0x4D475232) adds a trailer of one material byte per triangle, padded to 4 bytes */
    float mesh_colx[4][3];       /* colours of materials 4..7 (2026-12-20: 8 colour slots, the anatomy showpiece) */
    /* MESH INSTANCES (2026-12-23, owner: more MakeHumans, 4 male 4 female skaters): the SAME grid drawn mesh_ninst times (0 = one mesh as before, from mesh_pos / mesh_scale / mesh_yaw / mesh_col*; at most 9). Instance i: mesh_ipos = world
     * position of the mesh origin (xyz) and scale (w), mesh_iyaw (radians), mesh_iinfo x = body SLOT and y = 1 draws the skateboard material 4, mesh_icol = skin, top, bottom colours (materials 0..2). mesh_slot = pitch (mesh units),
     * number of slots, half width of a slot box: several bodies share one grid, slot s built s * pitch further along +x (makehuman_crowd_op); the shader walks only that slot box. mesh_slot[1] < 1.5 = the whole grid. */
    int   mesh_ninst;
    float mesh_ipos[9][4], mesh_iyaw[9], mesh_iinfo[9][4], mesh_icol[9][3][3], mesh_slot[3];
    int   part_n;                /* PARTICLES (2026-12-14, bv_particles.inc): soft translucent spheres drawn after the scene, far to near; 0 = none, the picture is exactly as before */
    float part_p[BV_GPU_MAX_PART][4];   /* world x, y, z, radius */
    float part_c[BV_GPU_MAX_PART][4];   /* r, g, b, alpha */

    /* phymoji models: dense local occupancy+colour grids. model_dim[m]
     * = {lx_count, ly_count, lz_count}; voxel (x,y,z) at
     * model_vox[m][((z*BV_GPU_MDL_DIM + y)*BV_GPU_MDL_DIM + x)*4],
     * RGBA, a=255 solid. */
    /* TILE-FACED MODEL PIECES (owner 2026-10-27: the skiff is tile cubes with real tile textures like the ship, not a mosaic of voxel colours): a box whose .model is
     * (model id + 256) carries a model whose voxels are CELLS: r = tile index for the top face, g = tile index for the side faces (into ptex), a = 255 solid. The shader gives each
     * cell's faces the picture of that tile (BV_GPU_PTEX_PX x BV_GPU_PTEX_PX RGBA, uv across the whole face), exactly how the ship's own tile cubes are drawn. ptex_n tiles are used. */
    int   ptex_n;
    unsigned char ptex[BV_GPU_MAX_PTEX][BV_GPU_PTEX_PX * BV_GPU_PTEX_PX * 4];
    int   model_n;
    int   model_dim[BV_GPU_MAX_MODEL][3];
    unsigned char model_vox[BV_GPU_MAX_MODEL][BV_GPU_MDL_DIM * BV_GPU_MDL_DIM * BV_GPU_MDL_DEPTH * 4];
} BvGpuScene;

/* 0 = success (out filled), non-zero = fall back to CPU. */
int  bv_gpu_raymarch(const BvGpuScene *s, unsigned char *out);

/* Keep the EGL context + GL objects alive across bv_gpu_raymarch()
 * calls (daemon mode). Passing 0 tears them down. */
void bv_gpu_set_persistent(int on);
/* SSAA factor 1 (off, default) to 3: at rest render n times bigger and average down; see bv_gpu_raymarch.c */
void bv_gpu_set_ssaa(int n);
int bv_gpu_column_top(const BvGpuScene *s, int gx, int gz);   /* highest solid level of a grid column, -1 = none / outside; the cutaway floor */
/* 1 when the point (x = column, y = up / level, z = row, grid coordinates) lies inside a solid voxel of the grid; 0 for air and for anything outside the grid. */
int bv_gpu_solid_at(const BvGpuScene *s, double x, double y, double z);
/* Third-person spring arm (owner 2026-10-28: "the camera must not start in the floor"): eye[3] is the camera, target[3] the character. If the eye is in a solid voxel it is pulled toward the
 * target along the straight line, in `steps` equal steps, to the first point that is clear, plus one more step of slack. Returns the fraction of the original distance kept (1.0 = untouched,
 * 0.0 = no clear point on the line, eye left where it was). Pure: reads the grid only. */
double bv_gpu_pull_in(const BvGpuScene *s, const double target[3], double eye[3], int steps);
void bv_gpu_set_shader_path(const char *path);   /* where ops/bv_raymarch.frag is (the fragment shader lives in that file, read when the GL context is created; BV_SHADER_FILE overrides) */

/* Explicit teardown (called on daemon exit; also implied by
 * set_persistent(0)). Safe to call when nothing is initialised. */
void bv_gpu_shutdown(void);

#endif
