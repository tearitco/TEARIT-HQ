# Streaming and render tiers (worker draft)

> Drafted by a free worker (job stream, debil, subq-savant-1.4-free); cite_judge accepted. **NOT read in full by Claude yet**: treat every claim as unverified until read. Roadmap step M5 in EARTH-POPULATION-AS-ENTITY-PIECES-ROADMAP-AND-TIMELINE-2026-12-20.md.

# Streaming and render tiers for Earth entity pieces

Read-only design report, 2026-12-20. Scope: how a page of real-city entity pieces on the round Earth (globe radius 92) should be loaded, culled and drawn by camera distance, so the engine does not render what is not showing. Inputs: only the files in this folder (`geo_caps.c.txt`, `geo_nearest_keep.c.txt`, `roadmap.md`, `cite_judge.awk`). No code was changed.

Short version: keep the existing nearest-keep as the final budget guard, put a horizon test in front of it, classify what survives the horizon into three distance tiers, and drive region (city) loading from a hysteresis state machine whose report line is checkable by invariants.

## (a) How the existing nearest-keep works

The page keeps every shape in `g_geo`; every frame each shape is spun and placed into world space (`bvg_spin`, `bvg_place`), and then the GPU set is chosen:

1. **Fast path.** If the page holds no more than `BV_GPU_MAX_GEO` shapes and the fog cull is off, everything is copied to the scene and `g_geo_culled` is reset to 0.
2. **Slow path.** Otherwise, for every shape the code computes a centre `(mx, my, mz)` and an extent `ext` that depends on the shape kind (mesh vertices, cylinder radius, segment half-length plus radius), then a distance
   `dd = sqrt((mx-ex)² + (my-ey)² + (mz-ez)²) − ext`, clamped at 0. This is a conservative lower bound on the distance from the eye to the shape's bounding sphere: it never overstates how near a shape is.
3. **Fog cull (optional).** With fog on and more than 48 shapes, any shape with `dd > fog_end` is skipped and counted in `g_geo_culled`, not in `g_geo_dropped`.
4. **Sort and take.** Surviving `(dd, index)` pairs are sorted with `qsort` and the first `min(gkept, BV_GPU_MAX_GEO)` are copied to the scene: the nearest are kept, exactly.
5. **Accounting.** `g_geo_dropped = g_geo_n − g_geo_culled − sc.geo_n`, and a one-line warning is printed whenever that number changes.

What this gives the streaming design: `dd` is already the distance metric a tier rule needs; the sort-and-take is already the global budget guard that tiers must feed rather than replace; and the cost is O(n) extent work plus O(m log m) sorting per frame, which shrinks as tiers remove shapes earlier.

EVIDENCE | geo_caps.c.txt | the GPU sees at most BV_GPU_MAX_GEO of them per frame (the nearest), the rest are counted in gpu_geo_dropped, never lost silently (2026-12-14)
EVIDENCE | geo_caps.c.txt | static BvGpuGeo g_geo[BV_PAGE_MAX_GEO]; static int g_geo_n = 0, g_geo_dropped = 0, g_geo_culled = 0;
EVIDENCE | geo_nearest_keep.c.txt | the GPU takes at most BV_GPU_MAX_GEO of them: when there are more, the NEAREST to the eye
EVIDENCE | geo_nearest_keep.c.txt | (centre distance minus the shape's own extent) are kept, so a city streams by distance and the rest is COUNTED in gpu_geo_dropped, never lost silently (2026-12-14)
EVIDENCE | geo_nearest_keep.c.txt | float dx = mx - sc.eye[0], dy = my - sc.eye[1], dz = mz - sc.eye[2], dd = sqrtf(dx * dx + dy * dy + dz * dz) - ext; if (dd < 0) dd = 0;
EVIDENCE | geo_nearest_keep.c.txt | int gtake = gkept > BV_GPU_MAX_GEO ? BV_GPU_MAX_GEO : gkept;
EVIDENCE | geo_nearest_keep.c.txt | g_geo_dropped = g_geo_n - g_geo_culled - sc.geo_n;
EVIDENCE | geo_nearest_keep.c.txt | A shape wholly beyond fog_end is sky colour anyway, so with fog on and a page of more than 48 shapes the far ones are not sent at all (they are NOT counted as dropped: nothing is lost).

## (b) Three render tiers

**Inputs of the rule.** `R = 92` (globe radius, world units), `h = |C| − R` (camera height above the sphere surface along the radial), and for a piece `dd` as defined in (a): eye-to-centre distance minus the piece extent.

**Horizon distance.** The tangent distance from the eye to the horizon is

```
t_h = sqrt((R+h)^2 - R^2) = sqrt(h * (2R + h))
```

For h small this is about `sqrt(2Rh)`; it is the natural outer bound of everything the camera can possibly see, and it is already in the units of `dd`.

**Tier rule (proposal).**

```
near full detail : dd <= min(0.35 * t_h, 24)
mid box          : dd <= min(0.75 * t_h, 120)
far marker       : otherwise, up to the horizon
```

| h (above R=92) | t_h | near ≤ | mid ≤ | marker range |
|---|---|---|---|---|
| 0.35 | 8.0 | 2.8 | 6.0 | 6.0 – 8.0 |
| 1 | 13.6 | 4.8 | 10.2 | 10.2 – 13.6 |
| 5 | 30.7 | 10.7 | 23.0 | 23.0 – 30.7 |
| 20 | 63.9 | 22.4 | 47.9 | 47.9 – 63.9 |
| 92 | 159.3 | 24.0 | 119.5 | 119.5 – 159.3 |
| 500 | 584.8 | 24.0 | 120.0 | 120.0 – 584.8 |

**Why these two shapes.** The fractions of `t_h` make the tiers scale with the visible cap while the camera is low (a walking camera at h ≈ 0.35 sees a cap of radius 8, so 2.8 for full detail is a sensible bubble), and the caps (24, 120) stop the near and mid bubbles from growing without bound when the camera is high: apparent size of a fixed piece falls as `1/dd` regardless of h, so full detail at 300 units is wasted work no matter how high the camera is. The caps are in world units and must be scaled together with the realistic/big profile and the city compress factor.

**What each tier draws.**

- **far marker**: a single point or billboard, no mesh vertices; enough to see that a city is there and where.
- **mid box**: the piece's bounding box (the same centre and extent already computed in (a)), cheap and solid.
- **near full detail**: the piece's real shapes, as the GPU path draws them today.

**Interaction with the existing guard.** Tiers produce the candidate set; the nearest-keep sort and the `BV_GPU_MAX_GEO` take stay underneath as the budget guard, so a tier rule that is too generous still cannot overflow the GPU. Order of operations per frame: horizon test → small-size test → tier classify → nearest-keep → draw.

EVIDENCE | roadmap.md | lat = dy/R*90`, R = 92 (READ)
EVIDENCE | roadmap.md | Zoom tiers: how many (far: markers, mid: building boxes, near: full detail)? Starting proposal 3.
EVIDENCE | roadmap.md | the worker derived 0.35 / 2x2x3 realistic and 3 / 12x12x20 big; not owner numbers

## (c) Horizon rule

A piece whose surface normal faces away from the camera is not loaded.

For a piece anchored at surface point `P` with outward unit normal `n = P/|P|` (sphere centred at the origin) and a camera at `C`, the segment from `C` to `P` does not cross the sphere exactly when

```
n · (C - P) > 0
```

which, since `n · P = R`, is the same as

```
n · C > R   <=>   n · C_hat > R / (R + h) = cos(alpha_h)
```

with `alpha_h = acos(R/(R+h))` the angular radius of the visible cap around the sub-camera point. This is a hard cull that runs before any tier: a piece can be behind the horizon and still be at a distance that a tier rule would otherwise accept.

Two useful notes:

- For a zero-extent point exactly on the sphere, `dd > t_h` is *equivalent* to being behind the horizon (both reduce to `cos(phi) < R/(R+h)`), so a distance test is a cheap pre-filter. The normal test is the rule because it stays correct for pieces with height and extent: a tall building just over the horizon can still be visible, and its base anchor's normal test with an extent margin `n · (C-P) > -ext` keeps it.
- The test depends only on camera *position*, not view direction. Frustum culling (what the camera is looking at) is a separate, orthogonal filter and is not covered by this report.

Today the pieces do not have a reliable normal: the globe draws buildings as flat shapes in world space, and per-shape orientation is a later milestone. So the horizon test can be applied per piece from its lat/lon anchor now, but not from the GPU shape data until orientation lands.

EVIDENCE | roadmap.md | Buildings are flat shapes placed in world space: they do not stand on the sphere's surface direction away from the pole
EVIDENCE | roadmap.md | close-zoom photo, long axis points away from the centre, stays on the surface while orbiting

## (d) Region-set loading with hysteresis

A city is a region: a set of pieces with a region id, a bounding cap (centre lat/lon and angular radius) and a priority. Loading decisions are made on regions first, then on pieces inside loaded regions.

**Region distance.** `d_r = |C - centre| - region_radius`, the same conservative metric as (a) with the region's cap radius playing the role of the extent.

**Region state machine (hysteresis).**

```
UNLOADED --(d_r < T_in)--> LOADED
LOADED   --(d_r > T_out)--> UNLOADED      with T_out = 1.25 * T_in + 4
```

The band must be wider than the distance the camera can travel in one frame (`band >= v_max * dt`), otherwise a fast jet crosses the whole band between frames and the state still chatters. `v_max` is not defined in these files (OPEN).

**Piece tier hysteresis.** Inside a loaded region, each piece has a tier with two thresholds per boundary:

```
promote near/mid when dd < T * 0.9
demote  near/mid when dd > T * 1.1
and hold a tier for at least K frames (proposal K = 30) before changing
```

Without the band, a piece sitting exactly at `T` flips tier on every frame of numerical jitter; without the dwell, a piece skimming the boundary can still flip at frame rate. Both are needed.

**Budget.** The sum of pieces in loaded regions can exceed `BV_GPU_MAX_GEO` (2048 per the roadmap). Proposal: regions are admitted nearest-first while they fit; the region that does not fit stays UNLOADED and its pieces are not counted as loaded. Inside the nearest region, if it alone exceeds the budget, pieces are taken nearest-first and the shortfall is reported as `dropped`, not as unloaded, so the region does not appear to vanish.

**Why region granularity.** A city loading piece by piece shows holes; a city loading as a unit shows up or not. Hysteresis at region level plus tier level is what keeps both stable.

EVIDENCE | roadmap.md | load pieces within a radius of the camera, drop pieces behind the horizon or too small to see, show counts

## (e) Report fields that prove it

One line per frame (or per change), with the rule inputs so the numbers can be recomputed by hand:

```
stream: R=92 h=5.0 horizon=30.7 regions=3/8 candidates=1070 loaded=340
        culled_horizon=210 culled_small=520 tier_far=180 tier_mid=120
        tier_near=40 sent=340 dropped=0 culled_fog=0
```

| field | meaning | what it proves |
|---|---|---|
| `R`, `h`, `horizon` | the rule inputs and `t_h` | the numbers are reproducible from the line |
| `regions` | loaded / total | the region state machine is doing something |
| `candidates` | pieces in loaded regions | the denominator of every other count |
| `culled_horizon` | pieces failing the normal test (with extent margin) | the horizon rule ran; it is 0 only if the camera sees the whole set |
| `culled_small` | in-horizon pieces whose extent projects below one pixel | the "too small to see" cull ran |
| `loaded` | pieces that survived both culls | what the engine actually considers showing |
| `tier_far`, `tier_mid`, `tier_near` | loaded pieces per tier | the tier thresholds are applied |
| `sent` | shapes handed to the GPU (`sc.geo_n`) | the budget guard |
| `dropped` | `g_geo_dropped` | the budget guard had to drop |
| `culled_fog` | `g_geo_culled` | the fog cull, kept separate |

**Invariants (each can fail):**

1. `candidates = culled_horizon + culled_small + loaded`
2. `loaded = tier_far + tier_mid + tier_near`
3. `loaded = sent + dropped + culled_fog`
4. while the camera flies smoothly, each piece's tier changes at most once per boundary crossing (checked by the harness, not by the line)

A report that satisfies 1–3 and still looks wrong is possible only if a piece is in the wrong tier, which is what the harness in (f) checks.

EVIDENCE | roadmap.md | report numbers: `loaded`, `culled_horizon`, `culled_small`; flying around keeps the frame budget
EVIDENCE | roadmap.md | a page may hold 4096, the GPU sees the nearest 2048 per frame

## (f) Harness case outline that can fail

No harness format exists in this folder, so this is an outline, not a runnable case (OPEN).

```
CASE globe_stream_tiers
PAGE   earth, R = 92
PIECES P1 at (0, 0)            # sub-camera
       P2 at (0, +90)          # quarter turn
       P3 at (0, 180)          # antipodal
       P4..P7 at dd = T_near*(1 +/- 0.05) and T_mid*(1 +/- 0.05)
CAMERA h = 5, above (0, 0), looking down

EXPECT horizon = 30.74
EXPECT P3 in culled_horizon                 # alpha_h = acos(92/97) = 18.5 deg
EXPECT P1 tier = near
EXPECT candidates = culled_horizon + culled_small + loaded
EXPECT loaded = tier_far + tier_mid + tier_near
EXPECT loaded = sent + dropped + culled_fog

MOVE the camera outward in 1% steps from h = 5 to h = 6
ASSERT each piece changes tier at most once
ASSERT no piece changes tier while |dd - T| > 0.15 * T   # hysteresis band held
ASSERT tier_near never increases while the camera moves away

BUDGET CASE: 3000 pieces in one region
ASSERT sent <= 2048 and dropped = loaded - sent
```

**Why it can fail.** Each assert is a number that is wrong if the corresponding rule is missing:

- remove the horizon test: `P3` is loaded and `culled_horizon` is 0 → fail;
- remove the tier split: `tier_near` is 0 or `tier_far` equals `loaded` → fail;
- remove the hysteresis band: `P4` oscillates across `T_near` in the 1% sweep → fail;
- remove the budget take: `sent` exceeds 2048 → fail;
- break the accounting: invariant 1 or 3 does not close → fail.

**Negative control.** Run the same case with the horizon rule disabled; it must fail. A case that passes in both configurations proves nothing.

EVIDENCE | cite_judge.awk | Needs >= MINEV evidence lines from >= MINFILES files and >= MINFIND findings.
EVIDENCE | cite_judge.awk | Exit 0 = accept; prints each failure.

## (g) OPEN questions

1. **Tier constants.** 0.35, 0.75, 24 and 120 are proposals with no measurement behind them; a harness sweep over h and piece counts must choose them.
2. **Scale profiles.** The caps are world units, so they must scale with realistic vs big and with the city compress factor (a city is about 1/90 of an Earth cell at true scale, per the roadmap). No number for the compress factor is in these files.
3. **What "loaded" means.** The existing code has two counts, the page's true geometry (`g_geo_n`) and the GPU set (`sc.geo_n`); the roadmap's report field `loaded` does not say which. Proposal: `loaded` is post-cull, pre-budget, with `sent` separate.
4. **Normals.** `BvGpuGeo` shows no per-shape orientation in these files; the horizon test for GPU shapes waits on the M2 orientation work. Until then the test can only use the lat/lon anchor from the piece row.
5. **Hysteresis sizing.** The band and dwell depend on camera speed, and no speed is defined for the jet/ship mp4.
6. **Region identity.** Whether a city is a ledger piece or a lighter instance row is an open decision in the roadmap.
7. **Budget policy.** Region granularity wastes budget; piece granularity can split a city. Which one is acceptable is a product call.
8. **Cost.** Whether the per-frame `qsort` is cheap enough once tiers shrink the set, or whether a bounded heap is needed, must be measured.
9. **Fog cull overlap.** The fog cull only switches on above 48 shapes; tier culling may make it redundant, or the two may double-count in ways the report must keep separate.
10. **Markers.** Whether far markers are `BvGpuGeo` shapes (cheap boxes) or a separate point list is undecided; the GPU path currently takes shapes only.
11. **Frustum culling.** Not covered here; a piece behind the camera is not "facing away from the planet" but is equally not showing.

EVIDENCE | roadmap.md | zoom tiers and horizon culling are **not** built (OPEN)

## Findings

FINDING | ok | The nearest-keep metric is already eye distance minus shape extent, so a tier rule can reuse the same dd without defining a second distance.
FINDING | inefficient | The per-shape extent is recomputed from every vertex on every frame before sorting, so a tier pass should reuse that loop instead of walking the vertices again.
FINDING | suspicious | The fog cull switches on only when a page holds more than 48 shapes, so streaming counts can jump discontinuously as a region loads past that size.
FINDING | ok | Sorting the kept entries by dd and taking the first BV_GPU_MAX_GEO yields exactly the nearest set, which is the budget guard the tiers should keep underneath them.
FINDING | immodular | The whole nearest-keep pass, its static buffers and its warning live inline in the frame loop, so adding tiers there would grow one block instead of a streaming module.
FINDING | suspicious | The drop warning prints only when g_geo_dropped changes, so a steady overflow is silent after its first line.
FINDING | unknown | BvGpuGeo shows no per-shape orientation or normal in these files, so the horizon test has nothing to read until the M2 orientation work lands.
FINDING | unknown | The numeric value of BV_GPU_MAX_GEO is in neither C file; the 2048 figure comes only from the roadmap.
FINDING | ok | The horizon condition n dot (C - P) > 0 reduces to n dot C_hat > R/(R+h), so it needs only the piece normal, the camera position and R.
FINDING | inefficient | Both gpl and gor are static arrays of BV_PAGE_MAX_GEO entries, resident whether a page holds 4 shapes or 4096.
FINDING | unknown | No hysteresis constants, tier fractions or report field values exist in any file here, so they must be chosen and proven by a harness.
FINDING | ok | The roadmap's M5 proof fields loaded, culled_horizon and culled_small match the report fields this design proposes.
