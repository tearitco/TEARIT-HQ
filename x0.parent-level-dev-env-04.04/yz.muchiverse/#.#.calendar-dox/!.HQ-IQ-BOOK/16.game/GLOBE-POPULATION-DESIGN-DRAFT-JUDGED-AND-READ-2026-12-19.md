# Globe population design (buildings and entities on planet alpha / beta), 2026-12-19

> Drafted by a free worker (job `globe_pop`, machine mac, model `opencode/hy4-flash-free`; the first model returned nothing, debil was refused by a changed SSH host key). Judge `cite_judge.awk`: accepted (every quote is verbatim in the staged inputs; judge shown failing on an empty file first). READ in full by Claude Sonnet 5.5 before saving. Nothing below was built or seen on screen.

## What the reading says that matters (Claude, after reading every line)
1. **Today nothing is drawn on a globe except the walker body** (a particle). `planet alpha` and `planet beta` have no `geom3d.txt` and only 4 `block` rows in `events.txt`. So "no buildings when zoomed in" is expected, not a bug.
2. **Recommendation (sound, my read): buildings = oriented analytic shapes (candidate 2), people and animals = surface particles (candidate 1), paint-in-cell (candidate 3) only as a cheap first proxy.** Candidate 2 is engine work (an orientation field on every shape plus a ray transform in the shader): it stays with the owner-side engineer, not a free worker, but it has a judge (the `bv_gpu_geo_test` family plus one photograph).
3. **CAVEAT the worker marked "suspicious" and I confirm from its own quote:** the shader indexes cells by flat world x/z (`ivec2 cc = clamp(ivec2(floor(gp.xz - gc.xz + gc.xz ...`), so a 200 x 200 page is an **orthographic disk on the upper cap**, not a full-planet map. The lat/lon formula in section (c) is therefore for the visible cap only (pole at the disk centre, equator at the disk edge). A whole round Earth needs a second mapping (two caps or a cube/equirect lookup). This is an OPEN owner decision before any "populate the continents" work.
4. The scale table in (d) is the worker's derivation (1 cell = 1 world unit, R = 92), not an owner number: REALISTIC person 0.35 cell, building 2x2x3; BIG-THINGS person 3, building 12x12x20. Treat as a starting point.

## Worker report (verbatim, untouched)
# GLOBE POPULATION DESIGN (read-only)

No code changes. Inputs used only: `bodies.pdl.txt`, `geom3d_loader.c.txt`, `globe_camera_scene.c.txt`, `globe_walker_body.c.txt`, `shader_globe_march.frag.txt`, `planet_alpha_events.txt`. A globe page is a 200x200 cell map drawn as one smooth sphere; earth radius is 92 world units.

## (a) Three candidate ways to draw a building on the sphere

### Candidate 1 — Building as a cluster of surface-normal particles (extend the walker body)

EVIDENCE | globe_walker_body.c.txt | walker.txt is the ledger cell the step verb last reached
EVIDENCE | globe_walker_body.c.txt | float dx = (float)wx - cx, dz = (float)wy - cz, d2 = dx * dx + dz * dz
EVIDENCE | globe_walker_body.c.txt | float d = sqrtf(d2), yy = sqrtf(R * R - d * d), inv = 1.f / R, pr = 3.5f
EVIDENCE | globe_walker_body.c.txt | float nx = dx * inv, ny = yy * inv, nz = dz * inv
EVIDENCE | globe_walker_body.c.txt | sc.part_p[pi][0] = cx + nx * (R + pr * 0.5f)

Mechanism: reuse the exact particle path — for a building at cell (col,row) compute the same (nx,ny,nz) and push one or more `sc.part_p` spheres at `center + n * (R + size)`; a building becomes a stack/blob of soft spheres.
Cost: lowest — no shader change, no new struct field, copies roughly the ten lines above per building.
Risk: a building is only a round blob (no walls, roof, footprint or yaw); it is capped by `BV_GPU_MAX_PART`; a tall building cannot show a flat face or a door.
FINDING | ok | The walker, ship and stake bodies prove a ledger cell can be projected onto the sphere with a surface normal and drawn as a particle.
FINDING | unknown | No file shows a building drawn as a particle cluster, so the blob appearance at both scales is a prediction.

### Candidate 2 — Surface-normal analytic geometry (sphere-aware placement plus an oriented shape)

EVIDENCE | geom3d_loader.c.txt | bvg_place moves one shape to WORLD space like the renderer's boxes
EVIDENCE | geom3d_loader.c.txt | X = x - vox, Z = y - voy, Y = zoff + 1 + height
EVIDENCE | geom3d_loader.c.txt | a BOX becomes a 4-corner PRISM
EVIDENCE | geom3d_loader.c.txt | Rows it cannot read are skipped (never half-read)
EVIDENCE | globe_camera_scene.c.txt | bvg_spin(&g_geo[gi], tnow, &gpl[gi]); bvg_place(&gpl[gi], vox, voy, g_mk.zoff)
EVIDENCE | shader_globe_march.frag.txt | TRUE GEOMETRY (2026-12-13): the analytic shapes compete with the boxes through bestT
EVIDENCE | shader_globe_march.frag.txt | if (!gh || gin || gt >= bestT) continue
EVIDENCE | geom3d_loader.c.txt | g->vx[np] = (float)x; g->vz[np] = (float)y

Mechanism: load `geom3d.txt` rows via `bvg_load`, then replace the flat `bvg_place` mapping with a placement that rotates the shape's local +Y onto the surface normal n from Candidate 1 and translates by `center + n * (R + height)`; add a per-shape orientation to `BvGpuGeo` and inverse-transform rays inside `geo_prism`/`geo_cyl`/`geo_cap`. The analytic loop already runs before the globe branch, so a shape whose hit is nearer than the sphere shows in front of the biome paint.
Cost: medium — new per-frame basis math, a new orientation field on every shape, and a ray transform in three shader functions.
Risk: flat shapes tilt wrongly away from the pole — `bvg_place` gives only world +Y as "up" with no normal, so a shape not at the pole stands at the wrong angle, floats or sinks at the limb; it also pays the per-shader-loop cost below, and a shape behind the sphere is overwritten by the globe paint.
FINDING | immodular | bvg_place only knows flat world space and carries no surface normal, so a loaded shape cannot stand upright away from the pole.
FINDING | inefficient | The shader loops over every shape for every pixel, so populating a globe with many buildings costs per shape per frame.
FINDING | unknown | No rotation field or surface-normal placement for BvGpuGeo appears in any of these files.

### Candidate 3 — Paint the building into the globe surface hit (per-cell layer sampled at cc)

EVIDENCE | shader_globe_march.frag.txt | uint tile = texelFetch(u_cells, cc, 0).r
EVIDENCE | shader_globe_march.frag.txt | vec3 n = normalize(gp - gc)
EVIDENCE | shader_globe_march.frag.txt | bestT = gt; col = biome; hit = true; self_lit = false; face = -1

Mechanism: mirror the biome path — add a second per-cell building/entity layer, sample it at the same `cc`, and override `col` with the building colour (optionally raising `bh` for a bump), so the mark is on the surface by construction.
Cost: low-to-medium — one new texture and a few lines in the globe branch; no ray-shape math and no per-shape orientation.
Risk: buildings are flat paint, not 3D (no roof, wall or silhouette at close zoom), and detail is limited by the 200x200 cell grid; entities cannot be distinguished from decals.
FINDING | ok | The globe branch already resolves a cell and a normal at the surface hit, which is a ready hook for an on-surface layer.
FINDING | unknown | No building or entity layer texture is described in any of these files.

## (b) Recommendation

Recommend Candidate 2 as the target design for buildings, with Candidate 1's particle mechanism for people and animals, and Candidate 3 only as a cheap first-test proxy.

EVIDENCE | bodies.pdl.txt | earth ball (92), not kilometres. A body not listed here is refused.
EVIDENCE | globe_camera_scene.c.txt | float cx = (g_mk.w - 1) * 0.5f - (float)vox, cz = (g_mk.h - 1) * 0.5f - (float)voy, R = 92.f

Why: it is the only candidate that gives a true upright 3D building at any latitude, and it reuses two things already proven here — the surface-normal projection from the walker body and the analytic-shape renderer that already draws shapes in front of the sphere through `bestT`. Candidate 1 cannot make an architectural shape; Candidate 3 cannot make a 3D shape at close zoom. Radius 92 is the shared scale for every body, so the same mapping and scale rules work for the other listed bodies if the owner allows them.
FINDING | ok | Surface-normal placement is already proven for point marks, and analytic shapes already render through the same bestT test, so Candidate 2 extends existing mechanisms rather than inventing a new renderer.
FINDING | unknown | Whether the owner wants 3D buildings or painted map marks is not stated in any file.

## (c) Lat/lon to cell mapping

EVIDENCE | globe_camera_scene.c.txt | sc.globe = 1; sc.globe_c[0] = cx; sc.globe_c[1] = top - R; sc.globe_c[2] = cz; sc.globe_c[3] = R;
EVIDENCE | globe_walker_body.c.txt | float cx = sc.globe_c[0], cz = sc.globe_c[2], R = sc.globe_c[3]
EVIDENCE | globe_walker_body.c.txt | float nx = dx * inv, ny = yy * inv, nz = dz * inv
EVIDENCE | shader_globe_march.frag.txt | ivec2 cc = clamp(ivec2(floor(gp.xz - gc.xz + gc.xz + vec2(0.5)))

The walker formula is an orthographic projection of the upper hemisphere onto the flat cell disk: `dx = col - c0`, `dz = row - c0`, `d2 = dx*dx + dz*dz`, `ny = sqrt(R*R - d2)/R`, `n = (dx/R, ny, dz/R)`. Inverting it for latitude φ and longitude λ (φ ≥ 0 for the visible cap) gives the unit normal `n = (cosφ cosλ, sinφ, cosφ sinλ)`, hence:

- `col = c0 + R * cos(φ) * cos(λ)`
- `row = c0 + R * cos(φ) * sin(λ)`
- `c0 = (200 - 1) * 0.5 = 99.5`, `R = 92`; accept only `d2 < R*R` and `0 <= col,row <= 199`.

Worked example (round to nearest cell for the ledger/particle lookup):

| Point | lat φ | lon λ | cos φ | col | row | cell | normal n |
| --- | --- | --- | --- | --- | --- | --- | --- |
| A North pole | 90 | 0 | 0.000 | 99.5 | 99.5 | (100,100) | (0, 1, 0) |
| B Equator, prime meridian | 0 | 0 | 1.000 | 191.5 | 99.5 | (192,100) | (1, 0, 0) |
| C Mid-latitude | 30 | 90 | 0.866 | 99.5 | 179.2 | (100,179) | (0, 0.5, 0.866) |

Check C: `dx = 0`, `dz = 92 * 0.866 = 79.67`, `yy = sqrt(92^2 - 79.67^2) = 46.0 = 92 * sin30`, so `n = (0, 0.5, 0.866)` and the mark sits at `center + n*(R+height)`. Inverse for any cell: `φ = acos(sqrt(d2)/R)`, `λ = atan2(dz, dx)`.
FINDING | suspicious | The globe cell lookup gp.xz - gc.xz + gc.xz reduces to gp.xz, so the surface is indexed by flat X/Z rather than by latitude.
FINDING | unknown | No latitude-longitude to cell mapping appears in any of these files, so the formula above is a derivation from the walker projection.

## (d) SCALE table

EVIDENCE | globe_camera_scene.c.txt | float cx = (g_mk.w - 1) * 0.5f - (float)vox, cz = (g_mk.h - 1) * 0.5f - (float)voy, R = 92.f
EVIDENCE | geom3d_loader.c.txt | X = x - vox, Z = y - voy, Y = zoff + 1 + height
EVIDENCE | shader_globe_march.frag.txt | int kmax = camH > 28.0 ? 1 : 4
EVIDENCE | shader_globe_march.frag.txt | float bh = tile == 4u ? 6.0 : tile == 5u ? 4.5 : tile == 2u ? 3.2 : tile == 3u ? 1.4 : 0.0

Derivation: `bvg_place` makes one cell equal one world unit, so `R = 92` is 92 cells and the visible disk is `2R = 184` cells across. "Zoomed in" is the close branch `camH <= 28` world units (28 cells), where `kmax = 4`.

| Profile | person radius pr (cells) | building footprint (cells) | building height h (cells) | h / R (R=92) | building : planet diameter (184) | feel |
| --- | --- | --- | --- | --- | --- | --- |
| REALISTIC | 0.35 | 2 x 2 | 3 | 3.3% | 1 : 61 | planet feels big |
| BIG-THINGS | 3.0 | 12 x 12 | 20 | 21.7% | 1 : 9 | planet feels small |

Both footprints fit the disk: `c0 ± R = 7.5 .. 191.5`, leaving room for half a 12-cell building. Keep `col + R*cosφ*cosλ` inside that band.
FINDING | unknown | Whether a realistic-scale 3-cell building stays visible against the 6.0-unit tree bump is not settled by these files.
FINDING | unknown | The intended numeric size for people and buildings at either scale is not given in any file.

## (e) Smallest first test

EVIDENCE | globe_walker_body.c.txt | walker_body=%d
EVIDENCE | globe_walker_body.c.txt | gpu_geo_dropped=%d
EVIDENCE | globe_camera_scene.c.txt | the GPU takes at most BV_GPU_MAX_GEO of them
EVIDENCE | shader_globe_march.frag.txt | int kmax = camH > 28.0 ? 1 : 4
EVIDENCE | geom3d_loader.c.txt | static int bvg_load(const char *path, BvGpuGeo *out, int max)

Build a page with `globe=1`, earth radius 92, and exactly five buildings and five people placed by the (c) formula; five lat/lon pairs can be taken from the sample rows of `planet_alpha_events.txt` only if the owner confirms their meaning. Use Candidate 3 paint for the five buildings and Candidate 1 particles for the five people (cheapest path). Set the eye to `camH <= 28` and read `pieces/display/scene_report.txt`.

Passing picture: at close zoom the pole point sits at the disk centre `(100,100)`, the equator point sits at the disk edge near `(192,100)`, the five people are small dots glued to the cap, and the five buildings are upright along the local normal (their long axis points away from the sphere centre); orbiting with yaw/pitch keeps every mark on the surface instead of sliding in world space. The report shows non-zero `gpu_geo` / `walker_body` counts and zero `gpu_geo_dropped`.
Failing picture: marks pile at cell `(100,100)` (lat/lon ignored), float above or sink under the sphere, stay flat horizontal while the surface curves away (wrong normal), vanish at close zoom but appear at far zoom where `kmax = 1`, or `gpu_geo_dropped` is non-zero so shapes were culled.
FINDING | unknown | The predicted passing and failing pictures are design expectations, not facts present in any input file.
FINDING | unknown | Which five lat/lon pairs to use for the first test is not specified in any file.

## (f) Open questions for the owner

EVIDENCE | planet_alpha_events.txt | 107 69 210 170 120 block 0 2 1
EVIDENCE | planet_alpha_events.txt | 108 68 40 140 40 block 0 2 1
EVIDENCE | bodies.pdl.txt | earth ball (92), not kilometres. A body not listed here is refused.

FINDING | unknown | The meaning of the nine columns in planet_alpha_events.txt is not stated in any file.
FINDING | unknown | It is not stated whether those "block" rows are buildings, decorations, or something else.
FINDING | unknown | No data source for people or animals beyond walker.txt, ship.txt and stake.txt is described in these files.
FINDING | unknown | The longitude zero direction and the sign convention for latitude on the flat disk are not defined in any file.
FINDING | unknown | Which bodies besides earth (radius 92) may carry buildings and entities is not stated.
FINDING | unknown | No target frame budget is given, so the acceptable shape count under the per-shader-loop cost is unknown.
