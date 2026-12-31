/* bv_render_3d - board-viewer's own 3D renderer.
 *
 * REWRITE 2026-08-02 pt.3, direct user instruction ("use the
 * raymarching, thats what we wanted" - after being asked directly
 * "did we do the real raymarching or cheat?" and answering honestly:
 * no, pt.1/pt.2 of this file were a RASTERIZER - project flat/boxed
 * geometry through a camera, sort back-to-front, fill polygons with
 * solid colors. That is NOT what mutaclysm does and is a fundamentally
 * different, lower-fidelity technique - no textures, no per-pixel
 * ray/geometry intersection, just solid-color polygons.
 *
 * THIS version is a real per-pixel DDA raymarcher (Amanatides & Woo
 * grid traversal) + real voxel-texture sampling, ported from
 * mutaclysm's own ops/compose_rgb_frame.c: ray_aabb_hit_3d() (slab
 * method box intersection, ported near-verbatim), box_face_uv() (hit-
 * point -> texture UV per face, ported verbatim), get_voxel8_cached()/
 * sample_voxel8_pixel() (real voxel PNG->CSV texture data, loaded from
 * pieces/registry/emoji_assets/<hex>/voxels_16.csv - the SAME real
 * assets this project's own 2D emoji-mode rendering already uses,
 * auto-generated earlier via chtpm_rgb_render's own generic on-demand
 * emoji-to-voxel pipeline, so 2D and 3D now show visually consistent
 * textures for the same terrain).
 *
 * Unlike mutaclysm's own split (floor as flat painter's-algorithm
 * quads, walls via a separate raymarch pass), this file tests EVERY
 * board cell as a thin-or-tall AABB in ONE unified per-pixel DDA walk -
 * simpler given board-viewer's own single-scalar-height terrain model
 * (no separate walkable/wall glyph registry the way mutaclysm has).
 *
 * Overlay-compositing architecture (writes pieces/display/
 * rgb_frame_3d_overlay.raw, never rgb_frame.raw directly - see
 * &.widgits/view-vs-muta.md) is UNCHANGED from the previous rewrite;
 * only the actual pixel-generation algorithm changed in this pass.
 *
 * Self-contained, no shared headers.
 * Usage: bv_render_3d.+x (no args) */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <math.h>
#include <omp.h>
/* REAL FIX 2026-10-04 (Ubuntu -> Debian 12 port, live: board rendered BLACK,
 * no_session=1, empty canvas_raw): <time.h> used to be included only inside
 * the `#ifdef BV_HAVE_GPU` block below, but nothing in it is GPU-specific -
 * bv_wallclock_ms()'s clock_gettime(CLOCK_MONOTONIC)/struct timespec and the
 * HUD's localtime_r()/struct tm are all unconditional. So the CPU-only build
 * (no EGL/GLES3 headers, which is exactly what scripts/build.sh's probe picks
 * on a box without the GPU dev packages) compiled with no <time.h> at all and
 * died on 'CLOCK_MONOTONIC undeclared'. That is not a self-contained failure:
 * scripts/build.sh runs under `set -e`, so it aborted the WHOLE board-viewer
 * build at this one file and ledger_peers.+x / ledger_append.+x /
 * bv_render_2d.+x were never produced. find_board_session() then found no
 * peer binary, returned 0, and the projector published no_session=1 with an
 * empty canvas - a blank board that reads exactly like a broken 2D/3D view.
 * Same class as the gitignored-ops gap already documented in
 * pchq_board_projector.c: a real cause whose visible symptom points
 * somewhere else entirely. Kept unconditional, above the GPU guard. */
#include <time.h>
#include "../../_shared-lib/load_governor.c"   /* lg_min_interval_ms(): the engine paces frames by the machine load (2026-11-03) */
#include "../../_shared-lib/xelector_look.c"   /* xel_look_pick(): the free / controlling look of the xelector, shared with bv_render_2d.c (view.pdl xelector_* rows) */
#include "../../_shared-lib/body_models.c"   /* bm_*: creature bodies as data rows (board-viewer/data/body_models.pdl), shared with ops/body_model_op.c (2026-12-24) */
#include "../../_shared-lib/box_cull.c"      /* bc_select(): which scenery is drawn when the scene holds 128 boxes, nearest first (2026-12-24, case box_cull) */

#ifdef BV_HAVE_GPU
#include "bv_gpu_raymarch.h"   /* Path A - GPU raymarch backend (BV-GPU-RENDER-DESIGN.md) */
#include "bv_geom_load.inc"    /* the desk's geom3d.txt -> BvGpuGeo shapes (G4) */
#define BV_PAGE_MAX_GEO 12288 /* 2026-12-21: was 4096; every planet frontier is a 326 shape group (13 of them) plus the Mothra copies and Earth: 6949 rows, the last groups (Earth) were dropped silently at 4096 */   /* shapes a PAGE may hold; the GPU sees at most BV_GPU_MAX_GEO of them per frame (the nearest), the rest are counted in gpu_geo_dropped, never lost silently (2026-12-14) */
static BvGpuGeo g_geo[BV_PAGE_MAX_GEO]; static int g_geo_n = 0, g_geo_dropped = 0, g_geo_culled = 0; static char g_geo_dir[4500]; static long g_geo_mark = -2;   /* the page folder of the loaded geometry and the size of its geom3d.marker when it was loaded (2026-12-21: a button that changes the geometry appends a byte to the marker; the frame path reloads when the size changes) */   /* the loaded desk's true geometry, cell space, replaced whenever the desk reloads */
#include <ctype.h>
#include <stdint.h>
#include "bv_particles.inc"    /* the desk particles.pdl: smoke, fire, sparks as a pure function of the clock (2026-12-14; same rule as @.apps/0_the_title_screen/ops/particle_op.c, case bv_particles) */
static BvPSet g_part; static int g_part_n = 0; static double g_part_t0 = 0;   /* the loaded desk particles (cell space) and the monotonic ms they started at */
typedef struct { float d; int i; } BvPOrd; static int bvp_ord_cmp(const void *a, const void *b) { float x = ((const BvPOrd *)a)->d, y = ((const BvPOrd *)b)->d; return (x > y) - (x < y); }
#include "bv_move_range.c"    /* shared Move range finder file helpers */
#include "../../_shared-lib/khtpm_locations.c"   /* loc_resolve_saved(): saved paths resolved against the live house root */
#include "../../_shared-lib/pchq_book_path.c"   /* bp_dir(): where a book lives, no symlinks (owner 2026-11-18) */
#include "../../_shared-lib/khtpm_pin_pick.c"   /* pin_path_pick(): a board obeys its OWN open_book_page.txt before the house-wide one (S3b-1) */
#include "../../_shared-lib/asset_ptr.c"   /* ap_fopen(): follow a desk ASSET row (assets.pdl) for parallax.rgba (D202, no symlinks) */
#include <signal.h>
#include <fcntl.h>
#include <unistd.h>
#include "../../_shared-lib/house_wait.h"
#include <sys/stat.h>
#define BV_MODEL_SOFT 80   /* D239: every model user except the torch sprite stops at the OLD limit of 80 slots, so nothing else changes; BV_GPU_MAX_MODEL (88) leaves 8 more slots only the torch cutout may take */
#endif

#ifndef BV_HAVE_GPU
/* REAL WIN FIX 2026-12-18: the CPU-only build (no EGL/GLES3 - exactly the
 * Windows case, and any headless Linux box) never compiled: load_house_root
 * and page_bound_pdl call loc_house_root()/pin_path_pick() unconditionally,
 * but those text-includes lived inside the BV_HAVE_GPU block above. Linux
 * always had the GPU headers, so the gap stayed latent. Same includes,
 * outside the GPU guard; the GPU build keeps its own copies above. */
#include "bv_move_range.c"    /* shared Move range finder file helpers */
#include "../../_shared-lib/khtpm_locations.c"   /* loc_resolve_saved(): saved paths resolved against the live house root */
#include "../../_shared-lib/pchq_book_path.c"   /* bp_dir(): where a book lives, no symlinks (owner 2026-11-18) */
#include "../../_shared-lib/khtpm_pin_pick.c"   /* pin_path_pick(): a board obeys its OWN open_book_page.txt before the house-wide one (S3b-1) */
#include "../../_shared-lib/asset_ptr.c"   /* ap_fopen(): follow a desk ASSET row (assets.pdl) for parallax.rgba (D202, no symlinks) */
#endif

#define MAX_LINE 512
#include "../../_shared-lib/mk_limit.c"   /* MK_MAX_DIM, mk_cell_cap(), mk_dims_ok(): the board size limit and its cell cap */
#define MAX_PATH 4096
#define PATH_BUF (MAX_PATH + 256)
#define MAX_BOARD_DIM 256   /* Doom at 32 map-units per cell is up to ~216 on a side. 128 cut E1M4 and the rest off the board. Fog (18..48) still hides the distance. */

/* Overlay dimensions - see bv_compose_frame.c's own matching marker-
 * skip line count (OVERLAY_H/GLYPH_H must divide evenly, kept in sync
 * manually between the two files, no shared header convention). */
#define GLYPH_H 16
#define FRAME_W 640      /* default / fallback frame size */
#define FRAME_H 480
/* REAL FIX 2026-09-30, direct live report ("drag window bigger... camera
 * lens doesn't get wider... only the sides out of the size of the
 * original screen [go black]"): FRAME_MAX_W/H used to be a hard pixel
 * CROP - any canvas bigger than 1280x960 just never got g_fw/g_fh past
 * that size at all, so kh_draw_canvas (khtpm_core_render.c) painted the
 * smaller raw image centered in the bigger canvas and left the
 * uncovered border black (the "sides"). Direct instruction on the fix:
 * "scale render to canvas, capped by cost budget" - not a raised crop
 * (still crops eventually) and not a cosmetic letterbox-color patch
 * (still doesn't fill the canvas). g_fw/g_fh now track the REAL
 * requested canvas size up to a generous sanity ceiling (real monitors,
 * not a raymarch cost bound); RAYMARCH_BUDGET_PX below is the actual
 * cost control - see its own comment where g_lod_step is computed. */
#define FRAME_MAX_W 3840 /* sanity ceiling only (4K) - not a cost bound, see RAYMARCH_BUDGET_PX */
#define FRAME_MAX_H 2160
/* Real raymarch cost budget, in raymarched-sample pixels per frame -
 * same real area FRAME_MAX_W/H used to hard-crop to (1280*960), now
 * enforced via g_lod_step (below) instead of a crop, so the FULL
 * requested canvas always gets covered, just blockier past this budget
 * exactly the same way a "moving" frame already goes blockier today. */
#define RAYMARCH_BUDGET_PX (1280 * 960)

#define M_PI_LOCAL 3.14159265358979323846

typedef struct { double x, y, z; } Vec3;

static char project_root[MAX_PATH] = ".";

/* pc-hq sessions (PCHQ-SESSIONS-DESIGN.md): prefer the file the board window wrote INSIDE this engine session (pieces/display/<name>) over the house-wide #.desktop one, so two boards do not read
 * each other's canvas size or click. A window launched before this change only writes the house-wide file: the path is then left alone (fallback). */
static void bv_prefer_session_file(char *path, size_t cap, const char *name) {
    char sp[4400]; snprintf(sp, sizeof(sp), "%s/pieces/display/%s", project_root, name);
    struct stat sst; if (stat(sp, &sst) == 0) snprintf(path, cap, "%s", sp);
}
/* The first frame of a new session must be drawn at THIS window's canvas size. The window writes the session's own pieces/display/board_view.txt on its first layout; until then the only size on disk is the shared
 * #.desktop/pchq_board_view.txt (another board's, or the last layout of a closed one: 717x430 against a 1127x741 canvas). A frame drawn from that is stretched into the window, so the HUD text and the corner map come
 * out too big and partly out of frame for one frame (owner 2026-11-17, "first frame of the hud started with font 2 big out of frame"; same cause as the earlier first-frame minimap scale report). Wait for the
 * session file (up to max_ms, then fall back to the shared one so a window that never writes it still works). Returns 1 when the session file exists. */
static int bv_wait_session_size(const char *proj, int max_ms) {
    char sp[4400]; snprintf(sp, sizeof(sp), "%s/pieces/display/board_view.txt", proj);
    struct stat sst; int waited = 0;
    while (stat(sp, &sst) != 0 && waited < max_ms) { struct timespec ts = { 0, 100 * 1000 * 1000 }; nanosleep(&ts, NULL); waited += 100; }
    return stat(sp, &sst) == 0;
}
static char house_root[MAX_PATH] = "";
/* vertical FOV, degrees. Wider default (was 60) so the sky / sun /
 * horizon are in frame, not tunnel-visioned onto the board - direct
 * instruction 2026-09-09 ("camera should be wider"). Override with
 * `fov_deg` in the host's pieces/system/arrow_config.txt. */
static double g_fov_deg = 82.0;
/* Third-person SHOULDER style (D262, owner 2026-12-22: "that's how the 3rd person camera is supposed to work", Metal Gear Solid V): a sideways offset of the
 * mode-2 eye along the camera's right vector, in cells. `tp_style=shoulder` in arrow_config.txt sets it (default 0.8, key `tp_shoulder`); `orbit` (the default
 * when the key is absent) leaves it 0 and the camera is byte-for-byte the old one. */
static double g_tp_shoulder = 0.0;
static double g_tp_lift = 0.0;     /* tp_lift (2026-12-24, owner: the focused entity must show ABOVE the hotbar): third person only; the eye moves DOWN the camera up vector with the look direction unchanged, so the figure rises on screen (the vertical twin of tp_shoulder). Cells; 0 = off. */
static double g_bird_h = 0.0;      /* bird_height (2026-12-24): the top-down eye height in metres when > 0 (default 0 = the old 12 + 2 per level); a TP row of the page camera.pdl */
/* FILM CLOCK (D267, owner 2026-12-22: "the mp4 presentations must capture the nuances of animation"). Every animation here is a function of a STAMP's age (the rmmc swing standard: the engine keeps no memory), so the scene
 * time can be told to the renderer: while `<session>/pieces/system/film_clock.txt` holds a positive integer (CLOCK_MONOTONIC milliseconds) every ANIMATION clock below reads THAT instead of the real one, and a film tool can
 * step a clip frame by frame at any rate (slow motion, exact 30 fps) with byte-identical results for the same value. No file = the real clock = behaviour unchanged. Profiling and cache clocks are not touched. */
static long long g_film_ms = 0;
#define BV_ANIM_TS(ts) do { if (g_film_ms > 0) { (ts).tv_sec = (time_t)(g_film_ms / 1000); (ts).tv_nsec = (long)(g_film_ms % 1000) * 1000000L; } } while (0)
/* D268 EXAGGERATION (owner 2026-12-22: "make the effect very exaggerated and noticeable, we can always scale back"): BV_FX_BIG scales the first-person pistol flash and the length of the flying bolt tail. 1.0 = the original size. */
#ifndef BV_FX_BIG
#define BV_FX_BIG 3.0
#endif
static void bv_film_clock_load(const char *root) {
    char p[4200]; long long v = 0; snprintf(p, sizeof p, "%s/pieces/system/film_clock.txt", root);
    FILE *f = fopen(p, "r"); if (f) { if (fscanf(f, "%lld", &v) != 1) v = 0; fclose(f); }
    g_film_ms = v > 0 ? v : 0;
}

#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <sys/stat.h>   /* REAL WIN FIX 2026-12-18: bv_prefer_session_file/bv_wait_session_size use struct stat unconditionally; <sys/stat.h> was inside the BV_HAVE_GPU block, so the Windows CPU build had an incomplete type. MinGW's real header is correct here (no win-compat shim on this TU's include path). */
#ifndef F_OK
#define F_OK 0
#endif
#define access _access
#endif

/* UTF-8 path open — MinGW ANSI fopen fails on emoji house paths. */
static FILE *host_fopen(const char *path, const char *mode) {
#ifdef _WIN32
    wchar_t wpath[PATH_BUF], wmode[16];
    if (!path || !mode) return NULL;
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, PATH_BUF) <= 0 &&
        MultiByteToWideChar(CP_ACP, 0, path, -1, wpath, PATH_BUF) <= 0)
        return fopen(path, mode);
    if (MultiByteToWideChar(CP_UTF8, 0, mode, -1, wmode, 16) <= 0)
        MultiByteToWideChar(CP_ACP, 0, mode, -1, wmode, 16);
    FILE *f = _wfopen(wpath, wmode);
    return f ? f : fopen(path, mode);
#else
    return fopen(path, mode);
#endif
}

static void resolve_root(void) {
#ifdef _WIN32
    if (access("pieces", F_OK) == 0) {
        snprintf(project_root, sizeof(project_root), ".");
        return;
    }
#endif
    const char *env = getenv("PRISC_PROJECT_ROOT");
    if (env && env[0]) snprintf(project_root, sizeof(project_root), "%s", env);
}

static void load_house_root(void) {
    house_root[0] = '\0';
    loc_house_root(project_root, house_root, sizeof(house_root));   /* shared resolver (_shared-lib/khtpm_locations.c): locations.pdl / house_root.txt / walk up */
}
/* The creature body table (2026-12-24): board-viewer/data/body_models.pdl parsed by _shared-lib/body_models.c, re-read when the file's size or mtime changes (so a new species shows without a restart).
 * A missing or malformed file leaves an EMPTY table (no animal is drawn) and says why once on stderr: it never crashes the frame. */
static const BmTable *bv_body_table(void) {
    static BmTable tab; static long sig = -2; static char *txt = NULL; char p[MAX_PATH + 64]; struct stat st; long cur;
    snprintf(p, sizeof p, "%s/&.widgits/board-viewer/data/body_models.pdl", house_root[0] ? house_root : project_root);
    cur = (stat(p, &st) == 0) ? (long)st.st_size * 1000003L + (long)st.st_mtime : -1;
    if (cur != sig) {
        sig = cur; memset(&tab, 0, sizeof tab);
        if (cur >= 0) { FILE *f = fopen(p, "r"); if (f) { free(txt); txt = (char *)malloc((size_t)st.st_size + 1); if (txt) { size_t n = fread(txt, 1, (size_t)st.st_size, f); txt[n] = 0; int bad = bm_parse(&tab, txt); if (bad) fprintf(stderr, "body_models.pdl: bad row at line %d (no animal bodies loaded)\n", bad); } fclose(f); } }
        else fprintf(stderr, "body_models.pdl not found at %s (no animal bodies loaded)\n", p);
    }
    return &tab;
}

/* Relative host paths (e.g. @.apps/aomorai-editor) resolve against house_root. */
static void resolve_host_root(const char *raw, char *out, size_t out_sz) {
    out[0] = '\0';
    if (!raw || !raw[0]) return;
    if ((raw[0] && raw[1] == ':') || raw[0] == '/' || raw[0] == '\\') {
        snprintf(out, out_sz, "%s", raw);
        return;
    }
    if (house_root[0]) {
        snprintf(out, out_sz, "%s/%s", house_root, raw);
        return;
    }
    snprintf(out, out_sz, "%s", raw);
}

/* DESK rows of the active livedesk page. Same cell rule as bv_render_2d. */
static void page_field_trim(char *s) {
    char *a = s;
    while (*a == ' ' || *a == '\t') a++;
    if (a != s) memmove(s, a, strlen(a) + 1);
    int n = (int)strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r' || s[n - 1] == '\n')) s[--n] = '\0';
}
static int page_pdl_value(const char *path, const char *key, char *out, int n) {
    FILE *f = host_fopen(path, "r");
    out[0] = '\0';
    if (!f) return 0;
    char line[MAX_LINE];
    while (fgets(line, sizeof(line), f)) {
        char *p1 = strchr(line, '|');
        if (!p1) continue;
        char *p2 = strchr(p1 + 1, '|');
        if (!p2) continue;
        *p2 = '\0';
        page_field_trim(p1 + 1);
        if (strcmp(p1 + 1, key) != 0) continue;
        char *val = p2 + 1;
        page_field_trim(val);
        char *bar = strchr(val, '|');
        if (bar) *bar = '\0';
        page_field_trim(val);
        snprintf(out, n, "%s", val);
        fclose(f);
        return out[0] != '\0';
    }
    fclose(f);
    return 0;
}
static char g_board_root[PATH_BUF] = "";      /* the board being drawn (its focused pc-hq folder), set once per frame; empty = unknown: the house-wide pin decides as before */
static int pin_readable(const char *p) {
    FILE *f = host_fopen(p, "r");
    if (!f) return 0;
    fclose(f);
    return 1;
}
/* 1 = the synch pin's desk file (desk-page mode: the page rows ARE the world), 2 = source=game (the board keeps its own map, floor and 3D set; hero_01 / xelector_01 / camera_01 and
 * the named rows come from this page), -1 = the board owns its map, 0 = no pin. Callers that mean "desk-page mode" must test == 1, never > 0.
 * A later livedesk page change does not move this view. Synch writes
 * a new pdl= line; that is the only time the desk page changes here. */
static int page_bound_pdl(const char *house, char *out, int n) {
    char ob[PATH_BUF], line[PATH_BUF], source[32] = "", stored[PATH_BUF] = "";
    pin_path_pick(house, g_board_root, pin_readable, ob, sizeof(ob));      /* the board's own pin first, then the house-wide one (S3b-1) */
    FILE *f = host_fopen(ob, "r");
    if (!f) return 0;
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "source=", 7) == 0) {
            snprintf(source, sizeof(source), "%s", line + 7);
            source[strcspn(source, "\r\n")] = '\0';
        } else if (strncmp(line, "pdl=", 4) == 0) {
            snprintf(stored, sizeof(stored), "%s", line + 4);
            stored[strcspn(stored, "\r\n")] = '\0';
        }
    }
    fclose(f);
    if (strcmp(source, "board") == 0) {
        if (n > 0) out[0] = '\0';
        return -1;
    }
    if (strcmp(source, "desk") != 0 && !stored[0]) return 0;
    if (!stored[0]) return 0;
    /* the saved pdl= may be house-relative or a stale absolute path (checkout moved): resolve against the LIVE house
     * root - see _shared-lib/khtpm_locations.c */
    char resolved[PATH_BUF];
    loc_resolve_saved(house, stored, resolved, sizeof(resolved));
    FILE *t = host_fopen(resolved, "r");
    if (!t) return 0;
    fclose(t);
    snprintf(out, n, "%s", resolved);
    return strcmp(source, "game") == 0 ? 2 : 1;      /* 2 = source=game: the board keeps its own map, only the entity rows come from this page (S3b-2); 1 = desk-page mode */
}
static void page_entity_cells(const char *house, int *xs, int *ys, int *n, int max) {
    *n = 0;
    if (!house || !house[0]) return;
    char users[PATH_BUF];
    snprintf(users, sizeof(users), "%s/xyzfs/users", house);
    DIR *d = opendir(users);
    if (!d) return;
    struct dirent *e;
    char pdl[PATH_BUF];
    pdl[0] = '\0';
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char sess[PATH_BUF], rootpdl[PATH_BUF], active[128], desk[128], sp[PATH_BUF];
        snprintf(sess, sizeof(sess), "%s/%s/home/livedesk/sessions", users, e->d_name);
        snprintf(rootpdl, sizeof(rootpdl), "%s/session.pdl", sess);
        if (!page_pdl_value(rootpdl, "active_session", active, sizeof(active))) continue;
        snprintf(sp, sizeof(sp), "%s/%s/session.pdl", sess, active);
        if (!page_pdl_value(sp, "active_desk", desk, sizeof(desk))) continue;
        snprintf(pdl, sizeof(pdl), "%s/%s/desks/%s.pdl", sess, active, desk);
        break;
    }
    closedir(d);
    {
        int page_pick = page_bound_pdl(house, pdl, sizeof(pdl));
        if (page_pick < 0) return;
        if (page_pick == 0 && !pdl[0]) return;
    }
    FILE *f = host_fopen(pdl, "r");
    if (!f) return;
    char line[MAX_LINE];
    while (*n < max && fgets(line, sizeof(line), f)) {
        if (strncmp(line, "DESK", 4) != 0) continue;
        char *fld[8];
        int nf = 0;
        char *p = line;
        while (nf < 8 && (p = strchr(p, '|'))) { p++; fld[nf++] = p; }
        if (nf < 6) continue;
        for (int i = 0; i < nf; i++) {
            char *bar = strchr(fld[i], '|');
            if (bar) *bar = '\0';
            page_field_trim(fld[i]);
        }
        if (!strcmp(fld[0], "hero_01") || !strcmp(fld[0], "tree_small") || !strcmp(fld[0], "chicken")
            || !strcmp(fld[0], "xelector_01") || !strcmp(fld[0], "camera_01"))
            continue;
        int cx = atoi(fld[4]), cy = atoi(fld[5]);
        int px = atoi(fld[2]), py = atoi(fld[3]);
        if (cx == 0 && cy == 0 && (px >= 40 || py >= 40 || px <= -40 || py <= -40)) {
            cx = px / 80; cy = py / 80;
        }
        xs[*n] = cx; ys[*n] = cy; (*n)++;
    }
    fclose(f);
}

static void read_kv_str(const char *path, const char *key, char *out, size_t out_sz) {
    out[0] = '\0';
    FILE *f = host_fopen(path, "r");
    if (!f) return;
    char l[MAX_LINE];
    size_t key_len = strlen(key);
    int first = 1;
    while (fgets(l, sizeof(l), f)) {
        char *line = l;
        if (first) {
            first = 0;
            if ((unsigned char)line[0] == 0xEF &&
                (unsigned char)line[1] == 0xBB &&
                (unsigned char)line[2] == 0xBF)
                line += 3;
        }
        if (strncmp(line, key, key_len) == 0 && line[key_len] == '=') {
            char *v = line + key_len + 1;
            v[strcspn(v, "\r\n")] = '\0';
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-truncation"
            snprintf(out, out_sz, "%s", v);
#pragma GCC diagnostic pop
        }
    }
    fclose(f);
}

/* map_id and desk_id of the shown page, read the OLD HARDENED way (CENTROID_GOLD_STD "Atomic state-file publish", HOUSE_CODE_PITFALLS 17: a read that fails or looks partial re-uses the last good copy and a new bad value is acted
 * on only once it persists). world_01/state.txt is rewritten in place by other processes while the engine runs, so one frame can read it half-written and see an empty map_id or desk_id; every reader used to treat that as "no page"
 * (the 3D scene went to sky and the corner map to the 256-cell glyph board for one frame; owner 2026-11-16: "sometimes minimap glitches for 1 frame"). Several readers run in ONE frame, so "persists" is a TIME (100 ms; a torn write
 * lasts microseconds), not a call count. A table of 4 files, keyed by path. No lock, no new file, no change to the writers. */
static void bv_world_ids(const char *path, char *map_id, size_t mn, char *desk_id, size_t dn) {
    static struct { char path[4352], map[128], desk[128]; long long bad_since; } T[4]; static int tn = 0;
    char m[128] = "", d[128] = ""; read_kv_str(path, "map_id", m, sizeof(m)); read_kv_str(path, "desk_id", d, sizeof(d));
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); long long now = (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
    int k = -1; for (int i = 0; i < tn; i++) if (strcmp(T[i].path, path) == 0) k = i;
    if (k < 0 && tn < 4 && m[0] && d[0]) { k = tn++; snprintf(T[k].path, sizeof(T[k].path), "%s", path); T[k].bad_since = 0; T[k].map[0] = T[k].desk[0] = 0; }
    if (m[0] && d[0]) { if (k >= 0) { snprintf(T[k].map, sizeof(T[k].map), "%s", m); snprintf(T[k].desk, sizeof(T[k].desk), "%s", d); T[k].bad_since = 0; } }
    else if (k >= 0 && T[k].map[0] && T[k].desk[0]) {
        if (!T[k].bad_since) T[k].bad_since = now;
        if (now - T[k].bad_since < 100) { snprintf(m, sizeof(m), "%s", T[k].map); snprintf(d, sizeof(d), "%s", T[k].desk); }
    }
    snprintf(map_id, mn, "%s", m); snprintf(desk_id, dn, "%s", d);
}

static int read_kv_int(const char *path, const char *key, int def) {
    char buf[64];
    read_kv_str(path, key, buf, sizeof(buf));
    return buf[0] ? atoi(buf) : def;
}

static double read_kv_double(const char *path, const char *key, double def) {
    char buf[64];
    read_kv_str(path, key, buf, sizeof(buf));
    return buf[0] ? atof(buf) : def;
}

/* ---- maker_view (RPG Maker tile terrain, owner key 7): per-desk cell atlas written by tsots-map-convert/tsots_paint.py ----
 * <map>/<desk>/cells.txt : width= height= tile_px= atlas_cols= atlas_tiles= then 'cells' + H rows of W tokens "F,Wl"
 *                          (F = floor atlas slot, Wl = wall atlas slot or 0; slot 0 = blank)
 * <map>/<desk>/cells.rgba: the atlas as raw RGBA8, atlas_cols*tile_px wide (no PNG decoder in this binary on purpose).
 * Cached by path: the daemon re-reads only when the focused desk changes. Returns 1 when g_mk is usable. */
typedef struct {
    char key[4352];
    int  ok, id, w, h, tile_px, cols, tiles, aw, ah;
    unsigned char  *atlas;
    unsigned short *cells;      /* w*h*2 uint16: floor slot, wall slot */
    /* Parallax sky. parallax.rgba is raw RGBA8, size in parallax.pdl.
     * NULL when this desk has show=0. sx/sy are not applied. */
    unsigned char *para;
    int para_w, para_h, para_lx, para_ly, para_ver;
    long para_stamp;
    /* Local lights (lights.pdl of the desk, opt-in): rows `AMBIENT | level` and `LIGHT | x | y | z | radius | r | g | b | strength` (x column, y row, z cells above the floor top, r g b 0..1). See BvGpuScene.light_*. */
    int light_n, light_amb_on; float light_amb, light[8][8];
    /* Event voxels (hotspots.txt of the desk, opt-in): rows `HOT | x | y | z | label` (x column, y row, z cells above the floor top). While In: is off (pieces/display/active_gui_is_typing.txt is 0) each one is outlined in orange so the owner can see where the events are; with In: on they are not drawn. */
    int hot_n; float hot[64][3];
    /* Visible map events (events.txt). Capped: the GPU scene holds 128
     * boxes and the selector, hero and range wires share that list. */
    struct { int x, y, r, g, b, index, dir, pat, has; float box[6]; float fx, fz, yaw, fy; char name[40]; } ev[384];
    int ev_n;
    char *glyph;            /* map.txt, w*h. 3D height comes from extrusion.pdl, not from the flat 2D picture. */
    unsigned char zh[128];  /* extrusion height for each glyph. 0 = no row. */
    unsigned char zs[128];  /* EXTRUDE value < 0: the glyph's surface is SUNK by that many levels (-5 = its top is 5 levels lower than the floor top); a planet seen below a hovering ship. 0 = not sunk. */
    unsigned char *cdepth;  /* cells.txt third token per cell ("F,Wl,D"): hung blocks under THIS cell, so an island underside can taper; absent = the glyph DEPTH row. */
    int cdepth_any;
    /* A SECOND solid run under a column (cells.txt tokens 4..6 per cell: "F,Wl,D,U,UD,US"): tile slot U for it, hung UD levels below the floor level, its top US levels below the floor TOP (zoff + 1 - US). A column is otherwise one contiguous run, so a hull floating over a planet could not keep the planet's own centre under it. 0 = none. */
    unsigned short *under; unsigned char *udep, *usink; int under_any;
    int rock;               /* cells.txt rock_slot=: atlas slot painted on the hung (negative z) blocks; 0 = the cell floor tile. */
    int nocard;             /* cells.txt furniture_cards=0: this desk is TERRAIN, a glyph of height 2 is a 2-high column, never a table card (the editor view.pdl event_draw=billboard turned every height-2 glyph of the rmmc island into a tile-less card over a black fill, seen 2026-11-25). */
    char autoposs[64];      /* cells.txt auto_possess=<token> (2026-12-24, plan HUUM-HOUSE-SYSTEMS section 3): the token a page-bound window possesses when its xelector row has no glyph (load_xelector); empty = nobody, the old behaviour */
    int evsink;             /* cells.txt event_lift=2 (huum island, 2026-12-23): event_lift=1 PLUS a sunk glyph (negative EXTRUDE: land below the floor, the house on a mountain) lowers an event onto the column top, lift = -zs; plain event_lift=1 keeps every other desk unchanged */
    int evlift;             /* cells.txt event_lift=1 (D114, the voxel desk): a map event stands ON TOP of its column (the extrusion height of its map.txt glyph minus the floor level) instead of inside it. */
    int space;              /* cells.txt space_sky=1 (2026-12-19): this page gets the globe pages' space background (dark sky, stars, sun, moon) while staying flat. */
    int globe;              /* cells.txt globe=1: draw one smooth sphere (sea level = radius 92) and skip the voxel columns. Other desks stay voxels. */
    int gpal_on; float gpal[8][4];   /* cells.txt gpal_<tile>=r,g,b,h: this page own per-tile colour and height (2026-12-21); gpal_on 0 = the built-in biomes */
    int side;               /* cells.txt axis=side: a row is the game's up. 3D draws that row as height over the column's ground, not as the next floor cell. */
    unsigned char depth[128]; /* DEPTH row: blocks hung BELOW the floor (negative z levels), the float depth of an island. */
    int zoff;               /* the deepest DEPTH in use: every grid level and every box is lifted by this so levels below the floor have a place. With DEPTH in use a cell with no floor and no wall tile has no block (the sky shows), so there is no separate hole key. */
    unsigned char draw[128]; /* 1 = EXTRUDE value "sprite": opaque pixels of the cell picture, same as a person. */
} MakerAtlas;
static MakerAtlas g_mk;
static char g_mk_desk[64] = "";   /* the desk the loaded cells.txt belongs to: auto-possess re-arms per DESK (alpha to beta have the same token, 2026-12-24: the beta arrival was not possessed) */

/* "In:" of the toolbar: the session's active_gui_is_typing.txt holds 1 while In: is ON (the projector's interact flag), 0 or missing when it is off. */
static int bv_in_on(const char *path) { FILE *f = fopen(path, "r"); if (!f) return 0; int c = fgetc(f); fclose(f); return c >= '1' && c <= '9'; }

/* The desk's hotspots.txt (see MakerAtlas.hot_n). Read with the desk and with lights.pdl; a missing file means no hotspots. */
static void maker_read_hotspots(const char *dir) {
    char path[4400], line[256]; snprintf(path, sizeof(path), "%s/hotspots.txt", dir); g_mk.hot_n = 0;
    FILE *f = fopen(path, "r"); if (!f) return;
    while (fgets(line, sizeof(line), f) && g_mk.hot_n < 64) {
        if (line[0] == '#') continue;
        char *fl[5]; int n = 0; char *p = line; while (n < 5) { fl[n++] = p; char *bar = strchr(p, '|'); if (!bar) break; *bar = 0; p = bar + 1; }
        if (n >= 4 && !strncmp(fl[0], "HOT", 3)) { for (int k = 0; k < 3; k++) g_mk.hot[g_mk.hot_n][k] = (float)atof(fl[k + 1]); g_mk.hot_n++; }
    }
    fclose(f);
}

/* The desk's voxedit.txt (opt-in, D148): single blocks a column desk cannot say. A desk cell is ONE solid run (its glyph height), so a block dug out of the SIDE of a hill, or a block placed in the air
 * beside one, had no picture (the game's ledger had the row, the screen did not change). Rows `x z level slot`: column x, desk row z, level relative to the floor block (0 = the floor block, the aim
 * convention), slot 0 = air (carve), >0 = solid (fill; drawn with its column's tiles). Applied to the grid AFTER the columns are built, in file order. Written by the game's projection (rmmc_project_op),
 * read with the desk (the cells.marker reload); a missing file = no edits, every other desk unchanged. Capped at BV_VOXEDIT_MAX rows. */
#define BV_VOXEDIT_MAX 16384   /* D182: was 4096 (the multi-storey building alone is 900+ cells); equal to MAXVE in rmmc_project_op.c, which refuses (exit 6) above it */
static struct { short x, z, lvl; unsigned short slot; unsigned char shape; } g_ve[BV_VOXEDIT_MAX];   /* shape (D195): optional 5th column, 0 full cube, 1 slab, 2..5 stair (high side +z +x -z -x): the GPU shader draws the cell as that shape; the CPU fallback still draws a full cube (STOPGAP, remove when the OpenMP loop gets the same sub-box test) */ static int g_ve_n = 0;
/* 2026-12-24 (owner: "i wanna see long and lat under minimaps in sf/sc"): the desk's geo.txt = `<west lon> <north lat> <metres per cell>` (rows run north to south); the HUD prints the selector cell's `lat, lon` under the corner map. No file = nothing drawn, every other desk unchanged. */
static struct { int ok; double lon0, lat0, m; } g_latlon;
static void maker_read_voxedit(const char *dir) {
    char path[4400], line[128]; snprintf(path, sizeof(path), "%s/voxedit.txt", dir); g_ve_n = 0;
    { char gp[4400]; snprintf(gp, sizeof(gp), "%s/geo.txt", dir); g_latlon.ok = 0; FILE *gf = fopen(gp, "r"); if (gf) { double a, b, c; if (fscanf(gf, "%lf %lf %lf", &a, &b, &c) == 3 && c > 0) { g_latlon.lon0 = a; g_latlon.lat0 = b; g_latlon.m = c; g_latlon.ok = 1; } fclose(gf); } }
    FILE *f = fopen(path, "r"); if (!f) return;
    while (fgets(line, sizeof(line), f) && g_ve_n < BV_VOXEDIT_MAX) {
        int x, z, l, s, sh = 0; if (line[0] == '#' || sscanf(line, "%d %d %d %d %d", &x, &z, &l, &s, &sh) < 4) continue;
        if (x < 0 || z < 0 || x > 32000 || z > 32000 || l < -1000 || l > 1000 || s < 0) continue;
        g_ve[g_ve_n].x = (short)x; g_ve[g_ve_n].z = (short)z; g_ve[g_ve_n].lvl = (short)l; g_ve[g_ve_n].slot = (unsigned short)(s > 65535 ? 65535 : s); g_ve[g_ve_n].shape = (unsigned char)((sh >= 0 && sh <= 7) ? sh : 0); g_ve_n++;
    }
    fclose(f);
}

/* The desk's lights.pdl (see MakerAtlas.light_n). Read again every frame like parallax.pdl, so a skin can change a lamp without a rebuild; a missing file means no lights and no ambient override, the old picture exactly. */
static void maker_read_lights(const char *dir) {
    char path[4400], line[256]; snprintf(path, sizeof(path), "%s/lights.pdl", dir);
    g_mk.light_n = 0; g_mk.light_amb_on = 0; g_mk.light_amb = 0;
    FILE *f = fopen(path, "r"); if (!f) return;
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == '#') continue;
        char *fl[10]; int n = 0; char *p = line; while (n < 10) { fl[n++] = p; char *bar = strchr(p, '|'); if (!bar) break; *bar = 0; p = bar + 1; }
        if (n >= 2 && !strncmp(fl[0], "AMBIENT", 7)) { g_mk.light_amb = (float)atof(fl[1]); g_mk.light_amb_on = 1; }
        else if (n >= 9 && !strncmp(fl[0], "LIGHT", 5) && g_mk.light_n < 8) { for (int k = 0; k < 8; k++) g_mk.light[g_mk.light_n][k] = (float)atof(fl[k + 1]); g_mk.light_n++; }
    }
    fclose(f);
}

/* The parallax sky of a painted desk: parallax.pdl (show, width, height, loop_x, loop_y, stamp) + parallax.rgba (raw RGBA8). A missing file leaves the old flat sky colour.
 * Called at load and again every frame: a changed `stamp` row (rpg-pet bumps it when its day / night phase changes the sky picture) reloads the pixels and bumps para_ver so the
 * GPU path re-uploads the texture; with no stamp (TSOTS) nothing is re-read after the load. */
static void maker_read_parallax(const char *dir) {
    char path[4400], line[256]; int pshow = 0, pw = 0, ph = 0, lx = 0, ly = 0; long stamp = 0;
    snprintf(path, sizeof(path), "%s/parallax.pdl", dir);
    FILE *f = fopen(path, "r");
    if (f) {
        while (fgets(line, sizeof(line), f)) {
            char *bar = strrchr(line, '|');
            if (!bar) continue;
            if (strstr(line, "show")) pshow = atoi(bar + 1);
            else if (strstr(line, "loop_x")) lx = atoi(bar + 1);
            else if (strstr(line, "loop_y")) ly = atoi(bar + 1);
            else if (strstr(line, "width")) pw = atoi(bar + 1);
            else if (strstr(line, "height")) ph = atoi(bar + 1);
            else if (strstr(line, "stamp")) stamp = atol(bar + 1);
        }
        fclose(f);
    }
    if (g_mk.para_stamp != -1 && stamp == g_mk.para_stamp) return;      /* unchanged since the last read (-1 = the first read of this desk) */
    g_mk.para_stamp = stamp; free(g_mk.para); g_mk.para = NULL; g_mk.para_w = g_mk.para_h = 0; g_mk.para_lx = lx; g_mk.para_ly = ly; g_mk.para_ver++;
    if (pshow == 1 && pw > 0 && ph > 0 && pw <= 4096 && ph <= 4096) {
        snprintf(path, sizeof(path), "%s/parallax.rgba", dir);
        f = ap_fopen(path, "rb");      /* D202: parallax.rgba may be an ASSET row of assets.pdl, not a file */
        size_t pn = (size_t)pw * (size_t)ph * 4;
        if (f) {
            g_mk.para = (unsigned char *)malloc(pn);
            if (g_mk.para && fread(g_mk.para, 1, pn, f) == pn) { g_mk.para_w = pw; g_mk.para_h = ph; }
            else { free(g_mk.para); g_mk.para = NULL; }
            fclose(f);
        }
    }
}

/* Map events (events.txt): x y r g b charset index direction pattern. Colour is the frame center; the charset name is for the 2D blit and the frame file lookup; the box uses r g b.
 * First 96 only. Re-read EVERY frame (the file is tiny): rpg-pet rewrites it as its monsters walk, and the old read-once-per-desk cache froze the sprites while the selector kept moving
 * (owner 2026-10-11: "the sprite stayed still but a blue block moved"). */
#include "mk_side_place.h"
/* A side-on level stores up as a row. mk_side_place is the one function (the harness compiles it alone). */
static int mk_side_lift(int x, int row, int *depth_out) {
    return mk_side_place(g_mk.side, g_mk.cells, g_mk.w, g_mk.h, x, row, depth_out);
}
/* D119 (2026-11-22): ONE snapshot of the shown desk's events.txt per frame. The driver rewrites that file atomically once per move; two reads in one frame (the xelector's token follow, then the drawn rows) could straddle the
 * write: the car drawn on the new cell, the HUD pos / outline on the old (RTA, one step behind). ev_snap_take() reads once before load_xelector(); desk_token_cell and maker_read_events both parse THIS copy. */
static char *g_ev_snap = NULL; static size_t g_ev_snap_len = 0; static char g_ev_snap_path[4400] = "";
#ifdef BV_TEST_HOOKS
static char g_tst_ev_path[4400] = "";
#endif
/* ROUNDED PETS: a book whose party.pdl says "ROUND | <art prefix>" has those pets modelled as rounded bodies, not flat-sided columns. A pet is found by its sheet and index
 * ("PET | name | sheet | index | art id"). The nearest party.pdl above the map decides; no ROUND row, or any other character, is drawn as before. Read only when a model is built. */
static int round_pet(const char *map_dir, const char *sheet, int index) {
    char dir[4400]; snprintf(dir, sizeof(dir), "%s", map_dir);
    for (int up = 0; up < 16; up++) {
        char *sl = strrchr(dir, '/'); if (!sl) break; *sl = 0;
        char path[4440]; snprintf(path, sizeof(path), "%s/party.pdl", dir);
        FILE *f = fopen(path, "r"); if (!f) continue;
        char ln[256], sh[64], art[64], mine[64] = "", want[64] = ""; int at;
        while (fgets(ln, sizeof(ln), f)) {
            if (sscanf(ln, "ROUND | %63s", want) == 1) continue;
            if (sscanf(ln, "PET |%*[^|]| %63s | %d | %63s", sh, &at, art) == 3 && at == index && !strcmp(sh, sheet)) snprintf(mine, sizeof(mine), "%s", art);
        }
        fclose(f);
        return want[0] && !strncmp(mine, want, strlen(want));
    }
    return 0;
}

static void maker_read_events(const char *dir) {
    char path[4400], line[256]; snprintf(path, sizeof(path), "%s/events.txt", dir); g_mk.ev_n = 0;
    FILE *f;
#ifndef BV_NO_EV_SNAP
    if (g_ev_snap && !strcmp(g_ev_snap_path, path)) f = fmemopen(g_ev_snap, g_ev_snap_len, "r"); else
#endif
    f = fopen(path, "r");
    if (!f) return;
    while (g_mk.ev_n < 384 && fgets(line, sizeof(line), f)) {
        int x, y, r, g, b, index, dir_, pat; char name[40];
        float x0, y0, z0, x1, y1, z1;
        int got = sscanf(line, "%d %d %d %d %d %39s %d %d %d %f %f %f %f %f %f",
                         &x, &y, &r, &g, &b, name, &index, &dir_, &pat, &x0, &y0, &z0, &x1, &y1, &z1);
        if (got != 9 && got != 15 && got != 11 && got != 12 && got != 13) continue;   /* 11 = the row plus `fx fz` (2026-12-24, owner: "we can modify events"): sub-cell decimals, so a driven car glides */
        g_mk.ev[g_mk.ev_n].x = x; g_mk.ev[g_mk.ev_n].y = y; g_mk.ev[g_mk.ev_n].r = r; g_mk.ev[g_mk.ev_n].g = g; g_mk.ev[g_mk.ev_n].b = b;
        g_mk.ev[g_mk.ev_n].index = index; g_mk.ev[g_mk.ev_n].dir = dir_; g_mk.ev[g_mk.ev_n].pat = pat;
        g_mk.ev[g_mk.ev_n].has = got == 15; g_mk.ev[g_mk.ev_n].fx = (got == 11 || got == 12 || got == 13) ? x0 : 0.f; g_mk.ev[g_mk.ev_n].fz = (got == 11 || got == 12 || got == 13) ? y0 : 0.f; g_mk.ev[g_mk.ev_n].yaw = (got == 12 || got == 13) ? z0 : 0.f; g_mk.ev[g_mk.ev_n].fy = got == 13 ? x1 : 0.f;   /* 13 = `fx fz yaw fy`: fy = the height in levels above the cell top (a car climbing terrain) */   /* 12 = `fx fz yaw`: the heading in degrees (forward = cos, sin in x, z); 0 = no yaw */
        if (got == 15) {
            g_mk.ev[g_mk.ev_n].box[0] = x0; g_mk.ev[g_mk.ev_n].box[1] = y0; g_mk.ev[g_mk.ev_n].box[2] = z0;
            g_mk.ev[g_mk.ev_n].box[3] = x1; g_mk.ev[g_mk.ev_n].box[4] = y1; g_mk.ev[g_mk.ev_n].box[5] = z1;
        }
        snprintf(g_mk.ev[g_mk.ev_n].name, sizeof(g_mk.ev[0].name), "%s", name);
        if (g_mk.side) { int dep = y; g_mk.ev[g_mk.ev_n].y = dep; /* lift stored in the spare box slot when the row has no box */ if (!g_mk.ev[g_mk.ev_n].has) { int lift = mk_side_lift(x, y, &dep); g_mk.ev[g_mk.ev_n].y = dep; g_mk.ev[g_mk.ev_n].box[1] = (float)lift; g_mk.ev[g_mk.ev_n].has = 2; } }
        g_mk.ev_n++;
    }
    fclose(f);
}

static char g_rb_kind[24][24]; static int g_rb_n[24], g_rb_nk, g_rb_seen, g_rb_pre;   /* D225 scene report: boxes spent per event kind this frame, events looked at (the loop stops at 80) */
static int g_land_box_on = 0; static float g_land_box[6];      /* debug_land=1: the planet page's volume as one wireframe cube (x0 y0 z0 x1 y1 z1 in world cells) */
static const char *g_ml_dir_override = NULL;      /* set while the land overlay loads its source desk: use this directory, leave the held-desk cache alone */
#include "bv_emoji.h"   /* view_emoji=1: the emoji picture style (key '\'): blocks, ground and people become emoji; the camera is not touched */
static int g_emv = 0;

static int maker_load_base(const char *root) {
    char wpath[4352], map_id[128] = "", desk_id[128] = "";
    snprintf(wpath, sizeof(wpath), "%s/pieces/world_01/state.txt", root);
    bv_world_ids(wpath, map_id, sizeof(map_id), desk_id, sizeof(desk_id));
    if (desk_id[0]) snprintf(g_mk_desk, sizeof g_mk_desk, "%.63s", desk_id);
    /* The old hardened reader rules (CENTROID_GOLD_STD "Atomic state-file publish", HOUSE_CODE_PITFALLS 17): a read that FAILS or LOOKS PARTIAL re-uses the last good copy, and a new bad value is acted on only when it is seen on two
     * consecutive frames. world_01/state.txt is rewritten by other processes while this runs, so one frame can read an empty or torn map_id/desk_id; that used to return 0 here, maker_ground went false and the corner map sized
     * itself from the 256-cell glyph board for that one frame (owner 2026-11-16: "sometimes minimap glitches for 1 frame to a different crop size"). No lock, no new file: the reader does not trust one bad frame. */
    static char s_good_dir[4352] = "", s_good_root[4352] = "", s_seen_bad[4352] = "";
    int partial = !map_id[0] || !desk_id[0];
    char dir[4352] = "";
    if (!partial) snprintf(dir, sizeof(dir), "%s/%s", bp_dir(root, map_id), desk_id);
    if (g_ml_dir_override) snprintf(dir, sizeof(dir), "%s", g_ml_dir_override);
    else {
        int usable = 0;
        if (!partial) { char ct[4500]; struct stat cs; snprintf(ct, sizeof(ct), "%s/cells.txt", dir); usable = stat(ct, &cs) == 0; }
        if (usable) s_seen_bad[0] = 0;
        else if (s_good_dir[0] && strcmp(s_good_root, root) == 0) {
            char bad[4400]; snprintf(bad, sizeof(bad), "%s", partial ? "(partial)" : dir);
            if (strcmp(s_seen_bad, bad) != 0) { snprintf(s_seen_bad, sizeof(s_seen_bad), "%s", bad); snprintf(dir, sizeof(dir), "%s", s_good_dir); partial = 0; }      /* first sighting: keep the last good page */
        }
        if (partial) return 0;
    }
    /* Reload when the book was re-exported. House standard (owner 2026-10-25, "always use the marker size checker"): the exporter appends one byte to <desk>/cells.marker after it wrote cells.rgba, and the stamp is that
     * file's SIZE (grows = new book, never st_mtime: two exports inside one second looked identical and the engine kept a stale atlas, "right shape, wrong blocks"). A desk with no marker yet (an exporter not converted)
     * falls back to the old mtime of cells.rgba. The directory key alone kept a stale atlas after gta-hq re-exported people and buildings. Camera state is not touched. */
    struct stat cst, mst; char rgba_path[4400], mark_path[4400]; snprintf(rgba_path, sizeof(rgba_path), "%s/cells.rgba", dir); snprintf(mark_path, sizeof(mark_path), "%s/cells.marker", dir);
    long long cell_stamp = (stat(mark_path, &mst) == 0) ? (long long)mst.st_size : (stat(rgba_path, &cst) == 0) ? (long long)cst.st_mtime : 0;
    static long long held_stamp = -1;
    static int held_emv = 0; if (!g_ml_dir_override && held_emv != g_emv) { held_emv = g_emv; g_mk.key[0] = 0; }      /* the emoji switch swaps the atlas: load again */
    if (!g_ml_dir_override && g_mk.key[0] && strcmp(g_mk.key, dir) == 0 && held_stamp == cell_stamp) return g_mk.ok;
    if (!g_ml_dir_override) held_stamp = cell_stamp;
    free(g_mk.atlas); free(g_mk.cells); free(g_mk.cdepth); free(g_mk.under); free(g_mk.udep); free(g_mk.usink); free(g_mk.para); free(g_mk.glyph);
    int prev_id = g_mk.id;
    memset(&g_mk, 0, sizeof(g_mk));
    g_mk.id = prev_id + 1;
    snprintf(g_mk.key, sizeof(g_mk.key), "%s", dir);
    char path[4400];
    snprintf(path, sizeof(path), "%s/cells.txt", dir);
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[262144];   /* a 4096 wide row of `f,w,depth,...` tokens fits; a longer row is REFUSED below, never cut */
    int in_cells = 0, row = 0;
    while (fgets(line, sizeof(line), f)) {
        { size_t ll0 = strlen(line); if (ll0 == sizeof(line) - 1 && line[ll0 - 1] != 0x0a) { fprintf(stderr, "bv_render_3d: a cells row is longer than %zu bytes: page refused, not cut\n", sizeof(line) - 1); fclose(f); return 0; } }
        if (!in_cells) {
            if (strncmp(line, "width=", 6) == 0) g_mk.w = atoi(line + 6);
            else if (strncmp(line, "height=", 7) == 0) g_mk.h = atoi(line + 7);
            else if (strncmp(line, "tile_px=", 8) == 0) g_mk.tile_px = atoi(line + 8);
            else if (strncmp(line, "atlas_cols=", 11) == 0) g_mk.cols = atoi(line + 11);
            else if (strncmp(line, "atlas_tiles=", 12) == 0) g_mk.tiles = atoi(line + 12);
            else if (strncmp(line, "rock_slot=", 10) == 0) g_mk.rock = atoi(line + 10);
            else if (strncmp(line, "axis=side", 9) == 0) g_mk.side = 1;
            else if (strncmp(line, "event_lift=1", 12) == 0) g_mk.evlift = 1;
            else if (strncmp(line, "event_lift=2", 12) == 0) { g_mk.evlift = 1; g_mk.evsink = 1; }
            else if (strncmp(line, "auto_possess=", 13) == 0) { snprintf(g_mk.autoposs, sizeof g_mk.autoposs, "%.63s", line + 13); g_mk.autoposs[strcspn(g_mk.autoposs, "\r\n")] = 0; }
            else if (strncmp(line, "globe=1", 7) == 0) g_mk.globe = 1;
            else if (strncmp(line, "gpal_", 5) == 0 && line[5] >= '0' && line[5] <= '7' && line[6] == '=') { int gt = line[5] - '0'; float gr, gg, gb, gh; if (sscanf(line + 7, "%f,%f,%f,%f", &gr, &gg, &gb, &gh) == 4) { g_mk.gpal[gt][0] = gr; g_mk.gpal[gt][1] = gg; g_mk.gpal[gt][2] = gb; g_mk.gpal[gt][3] = gh; g_mk.gpal_on = 1; } }
            else if (strncmp(line, "space_sky=1", 11) == 0) g_mk.space = 1;
            else if (strncmp(line, "furniture_cards=0", 17) == 0) g_mk.nocard = 1;
            else if (strncmp(line, "cells", 5) == 0) {
                if (!mk_dims_ok(g_mk.w, g_mk.h) || g_mk.cols < 1 || g_mk.tile_px < 1) { fprintf(stderr, "bv_render_3d: board %dx%d refused (max %d per side, %ld cells; BV_MK_MAX_CELLS raises the cap)\n", g_mk.w, g_mk.h, MK_MAX_DIM, mk_cell_cap()); fclose(f); return 0; }
                g_mk.cells = (unsigned short *)calloc((size_t)g_mk.w * (size_t)g_mk.h * 2, sizeof(unsigned short));
                g_mk.cdepth = (unsigned char *)calloc((size_t)g_mk.w * (size_t)g_mk.h, 1);
                g_mk.under = (unsigned short *)calloc((size_t)g_mk.w * (size_t)g_mk.h, 2); g_mk.udep = (unsigned char *)calloc((size_t)g_mk.w * (size_t)g_mk.h, 1); g_mk.usink = (unsigned char *)calloc((size_t)g_mk.w * (size_t)g_mk.h, 1);
                if (!g_mk.cells || !g_mk.cdepth || !g_mk.under || !g_mk.udep || !g_mk.usink) { fclose(f); return 0; }
                in_cells = 1;
            }
            continue;
        }
        if (row >= g_mk.h) break;
        const char *q = line;
        for (int x = 0; x < g_mk.w; x++) {
            char *e;
            long fl = strtol(q, &e, 10);
            if (e == q || *e != ',') break;
            q = e + 1;
            long wl = strtol(q, &e, 10);
            q = e;
            if (*q == ',') {      /* optional per-cell depth */
                long dv = strtol(q + 1, &e, 10); q = e;
                if (dv > 0 && dv <= 255) { g_mk.cdepth[(size_t)row * g_mk.w + x] = (unsigned char)dv; g_mk.cdepth_any = 1; if (dv > g_mk.zoff) g_mk.zoff = (int)dv; }
                if (*q == ',') {      /* optional second run under the column: tile, depth, sink */
                    long us = strtol(q + 1, &e, 10); q = e; long ud = 0, uk = 0;
                    if (*q == ',') { ud = strtol(q + 1, &e, 10); q = e; }
                    if (*q == ',') { uk = strtol(q + 1, &e, 10); q = e; }
                    if (us > 0 && ud > 0 && ud <= 255 && uk >= 0 && uk < ud) { size_t ci = (size_t)row * g_mk.w + x; g_mk.under[ci] = (unsigned short)us; g_mk.udep[ci] = (unsigned char)ud; g_mk.usink[ci] = (unsigned char)uk; g_mk.under_any = 1; if (ud > g_mk.zoff) g_mk.zoff = (int)ud; }
                }
            }
            g_mk.cells[((size_t)row * g_mk.w + x) * 2 + 0] = (unsigned short)fl;
            g_mk.cells[((size_t)row * g_mk.w + x) * 2 + 1] = (unsigned short)wl;
        }
        row++;
    }
    fclose(f);
    if (!in_cells || row < g_mk.h) return 0;
    g_mk.aw = g_mk.cols * g_mk.tile_px;
    g_mk.ah = ((g_mk.tiles + g_mk.cols - 1) / g_mk.cols) * g_mk.tile_px;
    if (g_mk.ah < 1) return 0;
    snprintf(path, sizeof(path), "%s/cells.rgba", dir);
    f = fopen(path, "rb");
    if (!f) return 0;
    size_t need = (size_t)g_mk.aw * (size_t)g_mk.ah * 4;
    g_mk.atlas = (unsigned char *)malloc(need);
    if (!g_mk.atlas || fread(g_mk.atlas, 1, need, f) != need) { fclose(f); return 0; }
    if (g_emv) { unsigned char *em = emv_retile(g_mk.atlas, g_mk.aw, g_mk.ah, g_mk.tile_px, 1); if (em) { free(g_mk.atlas); g_mk.atlas = em; } }
    if (g_emv) emv_pieces(g_mk.atlas, g_mk.aw, g_mk.ah, g_mk.tile_px, dir, g_mk.cols);
    fclose(f);
    g_mk.para_stamp = -1; maker_read_parallax(dir); maker_read_lights(dir); maker_read_hotspots(dir); maker_read_voxedit(dir);
    maker_read_events(dir);
    g_mk.glyph = (char *)malloc((size_t)g_mk.w * (size_t)g_mk.h);
    if (g_mk.glyph) {
        memset(g_mk.glyph, '.', (size_t)g_mk.w * (size_t)g_mk.h);
        snprintf(path, sizeof(path), "%s/map.txt", dir);
        f = fopen(path, "r");
        if (f) {
            int row = 0; char mline[8192];
            while (row < g_mk.h && fgets(mline, sizeof mline, f)) {
                for (int x = 0; x < g_mk.w && mline[x] && mline[x] != '\n'; x++) g_mk.glyph[row * g_mk.w + x] = mline[x];
                row++;
            }
            fclose(f);
        }
    }
    snprintf(path, sizeof(path), "%s/extrusion.pdl", dir);
    f = fopen(path, "r");
    if (f) {
        char mline[256];
        while (fgets(mline, sizeof mline, f)) {
            int is_depth = strstr(mline, "DEPTH") != NULL;
            if (!is_depth && !strstr(mline, "EXTRUDE")) continue;
            char *bar = strchr(mline, '|'); if (!bar) continue;
            bar++; while (*bar == ' ') bar++;
            char g = *bar; char *bar2 = strchr(bar, '|');
            if (bar2 && g > 32 && g < 127) {
                char *val = bar2 + 1; while (*val == ' ' || *val == '\t') val++;
                if (is_depth) { int dv = atoi(val); if (dv > 0 && dv <= 255) { g_mk.depth[(unsigned char)g] = (unsigned char)dv; if (dv > g_mk.zoff) g_mk.zoff = dv; } }
                else if (strncmp(val, "sprite", 6) == 0) g_mk.draw[(unsigned char)g] = 1;
                else { int hv = atoi(val); if (hv > 0 && hv <= 255) g_mk.zh[(unsigned char)g] = (unsigned char)hv; else if (hv < 0 && hv >= -255) g_mk.zs[(unsigned char)g] = (unsigned char)(-hv); }
            }
        }
        fclose(f);
    }
    g_mk.ok = 1;
    if (!g_ml_dir_override) { snprintf(s_good_dir, sizeof(s_good_dir), "%s", dir); snprintf(s_good_root, sizeof(s_good_root), "%s", root); }
#ifdef BV_HAVE_GPU
    if (!g_ml_dir_override) { snprintf(g_geo_dir, sizeof g_geo_dir, "%s", dir); g_geo_mark = -2; }
    if (!g_ml_dir_override) { char gp[4500]; snprintf(gp, sizeof gp, "%s/geom3d.txt", dir); g_geo_n = bvg_load(gp, g_geo, BV_PAGE_MAX_GEO); }      /* true geometry of this desk (cell space), reloaded with it; no file = 0 shapes, the picture is as before */
    if (!g_ml_dir_override) { char pp[4500]; snprintf(pp, sizeof pp, "%s/particles.pdl", dir); g_part_n = bvp_load(pp, &g_part); { struct timespec pt; clock_gettime(CLOCK_MONOTONIC, &pt); BV_ANIM_TS(pt); g_part_t0 = ((double)pt.tv_sec + pt.tv_nsec * 1e-9) * 1000.0; }  }  /* the desk particles, reloaded with it; no file = 0 emitters, the picture is as before */
#endif
    /* REAL WIN FIX 2026-12-18: both loads above are BV_HAVE_GPU-only state (g_geo/bvg_load, g_part/bvp_load live in the GPU block). The CPU build (Windows, headless Linux) referenced them unconditionally and never compiled - latent because Linux always had EGL headers. Guarded; CPU path simply has no true-geometry/particles, exactly as a desk without those files does. */
    return 1;
}

/* LAND ENTITY (owner 2026-10-25: "paint it with the old look but still allow the land to be an entity"): pieces/land_01/state.txt = pos_x pos_y (where the planet page's origin lies on this desk, may be negative), alt (levels the ship climbed: the planet sinks further), src (the desk that holds the planet page).
 * Every EMPTY cell of the shown desk (no floor tile, no wall tile) takes the cell of the src desk at (x - pos_x, y - pos_y): its floor tile, its glyph (trees / rocks flat, as seen from the ship), and a body 10 + its depth levels deep. The old textured, extruded
 * terrain look, moved by a number, no book rewrite. Applied to a fresh load of the desk; a changed state reloads the desk first. Assumes the desks of one book share one tile atlas (the skin exports one). */
static int maker_load(const char *root) {
    char sp[PATH_BUF], line[256], src[64] = ""; int present = 0, px = 0, py = 0, alt = 0; static char sig[160] = "none"; static int applied_id = -1;
    snprintf(sp, sizeof(sp), "%s/pieces/land_01/state.txt", root);
    FILE *f = host_fopen(sp, "r");
    if (f) { while (fgets(line, sizeof(line), f)) { if (!strncmp(line, "pos_x=", 6)) px = atoi(line + 6); else if (!strncmp(line, "pos_y=", 6)) py = atoi(line + 6); else if (!strncmp(line, "alt=", 4)) alt = atoi(line + 4); else if (!strncmp(line, "src=", 4)) { snprintf(src, sizeof(src), "%s", line + 4); src[strcspn(src, "\r\n")] = 0; } } fclose(f); present = src[0] != 0; }
    char nsig[160]; if (present) snprintf(nsig, sizeof(nsig), "%d %d %d %s", px, py, alt, src); else snprintf(nsig, sizeof(nsig), "none");
    int changed = strcmp(nsig, sig) != 0; snprintf(sig, sizeof(sig), "%s", nsig);
    if (changed) g_mk.key[0] = 0;      /* force a fresh, unmodified load of the desk */
    int ok = maker_load_base(root);
    if (!ok) return ok;
    g_land_box_on = 0;
    if (!present) { applied_id = g_mk.id; return ok; }
    { char vq0[PATH_BUF]; snprintf(vq0, sizeof(vq0), "%s/pieces/system/view.pdl", root); if (read_kv_int(vq0, "debug_land", 0)) { g_land_box_on = 1; g_land_box[0] = (float)(px - 16); g_land_box[2] = (float)(py - 16); g_land_box[3] = (float)(px + 32); g_land_box[5] = (float)(py + 32); g_land_box[1] = 0.0f; g_land_box[4] = 34.0f; }      /* the MAP LIMIT (owner 2026-10-25): the planet page and its eight neighbours (48 x 48 cells, direct_max = 16 from the planet), from the planet's underside up past the highest ship altitude; it moves with the land, so the hull touches a wall exactly at the limit */ }

    if (!changed && applied_id == g_mk.id) return ok;
    applied_id = g_mk.id + 0;
    char wpath[4352], map_id[128] = "", bv_tmp_d[128]; snprintf(wpath, sizeof(wpath), "%s/pieces/world_01/state.txt", root); bv_world_ids(wpath, map_id, sizeof(map_id), bv_tmp_d, sizeof(bv_tmp_d));
    char sdir[4352]; snprintf(sdir, sizeof(sdir), "%s/%s", bp_dir(root, map_id), src);
    MakerAtlas prim = g_mk; memset(&g_mk, 0, sizeof(g_mk)); g_ml_dir_override = sdir; int sok = maker_load_base(root); g_ml_dir_override = NULL;
    MakerAtlas lnd = g_mk; g_mk = prim;
    int filled = 0, under_n = 0;
    if (sok && lnd.cells && lnd.glyph && lnd.w > 0 && g_mk.cells && g_mk.glyph) {
        if (!g_mk.cdepth) g_mk.cdepth = (unsigned char *)calloc((size_t)g_mk.w * (size_t)g_mk.h, 1);
        for (int y = 0; y < g_mk.h; y++) for (int x = 0; x < g_mk.w; x++) {
            size_t ci = (size_t)y * g_mk.w + x; int hull = g_mk.cells[ci * 2] || g_mk.cells[ci * 2 + 1];
            int sx = x - px, sy = y - py; if (sx < 0 || sy < 0 || sx >= lnd.w || sy >= lnd.h) continue;
            size_t si = (size_t)sy * lnd.w + sx; if (!lnd.cells[si * 2]) continue;
            if (hull) {      /* under the hull: the planet's own centre as the SECOND solid run of the column (one run holds the hull floor), so the planet is whole under the ship (the 'missing centre' error of NIGHT 53) */
                if (g_mk.under && g_mk.udep && g_mk.usink) { int ud = 10 + (lnd.cdepth ? lnd.cdepth[si] : 0) + (alt > 0 ? alt : 0); if (ud > 16) ud = 16; g_mk.under[ci] = lnd.cells[si * 2]; g_mk.udep[ci] = (unsigned char)ud; g_mk.usink[ci] = (unsigned char)(lnd.glyph[si] == '~' ? 9 : 8); under_n++; g_mk.under_any = 1; g_mk.zoff = g_mk.zoff > ud ? g_mk.zoff : ud; }
                continue; }
            char gl = lnd.glyph[si]; if (gl == 'T') gl = 'G'; else if (gl == 'r') gl = 'p';
            g_mk.cells[ci * 2] = lnd.cells[si * 2]; g_mk.cells[ci * 2 + 1] = 0; g_mk.glyph[ci] = gl; filled++;
            int d = 10 + (lnd.cdepth ? lnd.cdepth[si] : 0) + (alt > 0 ? alt : 0); if (d > 16) d = 16; if (g_mk.cdepth) { g_mk.cdepth[ci] = (unsigned char)d; g_mk.cdepth_any = 1; } if (d > g_mk.zoff) g_mk.zoff = d;      /* the floor level rises to the body depth, as a baked planet does: without it the sunk columns fall below the grid and nothing shows */
        }
        if (alt) for (const char *gp = "~pG"; *gp; gp++) { int z = g_mk.zs[(unsigned char)*gp]; if (z > 0) { z += alt; if (z > 16) z = 16; if (z < 1) z = 1; g_mk.zs[(unsigned char)*gp] = (unsigned char)z; } }
        g_mk.id++; applied_id = g_mk.id;      /* the GPU path re-uploads on a new id */
    }
    { char vq[PATH_BUF]; snprintf(vq, sizeof(vq), "%s/pieces/system/view.pdl", root); if (read_kv_int(vq, "debug_land", 0)) { char lq[PATH_BUF]; snprintf(lq, sizeof(lq), "%s/pieces/system/land_debug.txt", root); FILE *df = fopen(lq, "a"); if (df) { fprintf(df, "overlay sig=%s src_ok=%d filled=%d under=%d zoff=%d zs_G=%d id=%d\n", nsig, sok, filled, under_n, g_mk.zoff, g_mk.zs[(unsigned char)'G'], g_mk.id); fclose(df); } } }      /* debug_land=1 in the desk's view.pdl logs every overlay to pieces/system/land_debug.txt */
    free(lnd.atlas); free(lnd.cells); free(lnd.cdepth); free(lnd.under); free(lnd.udep); free(lnd.usink); free(lnd.para); free(lnd.glyph);
    return ok;
}

static long long read_kv_ll(const char *path, const char *key, long long def) {
    char buf[64];
    read_kv_str(path, key, buf, sizeof(buf));
    return buf[0] ? atoll(buf) : def;
}

/* REAL FIX 2026-08-04, direct user report ("cam always reset showing
 * underground instead of above ground where the player/xelector is"):
 * current_z (which Z-layer/height a fresh session views) used to
 * default to a bare 0 everywhere - for any real multi-layer world
 * whose ground surface sits well above Z=0 (piececraft-xyz's own
 * debug map: ~16-18), that default IS underground. Real, generic fix:
 * if the focused host has a real hero_01 piece, its own real pos_z
 * (already "where the player actually is", pc_generate_chunk.c's own
 * real spawn write) is a genuinely better default than a magic
 * constant - a host with no hero (civ-txt/tactics-txt) falls back to
 * the old 0 unchanged, so this is a pure improvement, not a
 * regression risk for other real projects sharing this widget. */
/* Forward declaration - bv3d_has_z_manifest() is defined further down
 * this same file, needed here by default_render_mode() below. */
static int bv3d_has_z_manifest(const char *root, char *z_base_out, size_t z_base_sz, int *z_count_out);

/* Same real project-conditional default as bv_compose_frame.c/
 * bv_menu_input.c's own default_render_mode() (2026-08-04).
 * 2026-08-07, direct instruction ("start in 3d 3rd person as a
 * default, read from a config file so it's flexible"): the host's own
 * pieces/system/arrow_config.txt can now override both defaults,
 * mirroring the same two helpers in bv_menu_input.c/bv_compose_frame.c
 * so all three files still agree on a fresh session's default. */
static int default_render_mode(const char *root) {
    if (!root || !root[0]) return 0;
    char cfg[PATH_BUF];
    snprintf(cfg, sizeof(cfg), "%s/pieces/system/arrow_config.txt", root);
    int cfg_default = read_kv_int(cfg, "default_render_mode", -1);
    if (cfg_default == 0 || cfg_default == 1) return cfg_default;
    char z_base[PATH_BUF]; int z_count = 0;
    return bv3d_has_z_manifest(root, z_base, sizeof(z_base), &z_count) ? 1 : 0;
}

static int default_camera_mode(const char *root) {
    if (!root || !root[0]) return 2;
    char cfg[PATH_BUF];
    snprintf(cfg, sizeof(cfg), "%s/pieces/system/arrow_config.txt", root);
    int cfg_default = read_kv_int(cfg, "default_camera_mode", 2);
    if (cfg_default >= 1 && cfg_default <= 4) return cfg_default;
    return 2;
}

/* default_yaw=<0..359> in the host's pieces/system/arrow_config.txt (owner 2026-11-19, Teario: "player should be facing goal"): the yaw a first / third person camera (modes 1 and 2) starts and resets to. Missing, invalid or a host without the key = 180, exactly the old behaviour, so no other board changes. A side-on level that runs along x faces its goal at 90. Modes 3 and 4 (top-down) keep 180 on purpose. */
static int default_yaw(const char *root) {
    if (!root || !root[0]) return 180;
    char cfg[PATH_BUF];
    snprintf(cfg, sizeof(cfg), "%s/pieces/system/arrow_config.txt", root);
    int y = read_kv_int(cfg, "default_yaw", 180);
    return (y >= 0 && y <= 359) ? y : 180;
}

static int default_current_z(const char *root) {
    if (!root || !root[0]) return 0;
    char hero_state_path[PATH_BUF];
    snprintf(hero_state_path, sizeof(hero_state_path), "%s/pieces/hero_01/state.txt", root);
    int hero_pos_z = read_kv_int(hero_state_path, "pos_z", 0);
    if (!hero_pos_z) return 0;
    /* REAL FOLLOW-UP FIX 2026-08-04, direct user report ("broke the map
     * renders for 2d and 3d - blank/no emoji"): hero pos_z is the AIR
     * tile the hero stands IN (pc_generate_chunk.c's own real spawn
     * comment: "stands ON it, one level higher"), not the ground - a
     * fresh 2D session defaulting straight onto that tile shows a real,
     * correctly-rendered, entirely EMPTY Z-slice (every glyph really is
     * air there), which reads exactly like a broken/blank view even
     * though nothing crashed. Real fix: default one level BELOW the
     * hero, onto the real ground surface itself. */
    return hero_pos_z - 1;
}

/* Optional multi-Z chunk support, ADDED 2026-08-03 - real port of the
 * exact same convention bv_compose_frame.c's own resolve_board_path()
 * already uses for the 2D view (see that file's own header comment for
 * the full writeup - civ-vs-piece.md §3c, PIECECRAFT_XYZ_DESIGN.md
 * §1/§1a). This file's own board-reading code used to always read the
 * flat pieces/system/board.txt directly, which a host publishing a
 * board_manifest.txt (piececraft-xyz) no longer has at all - switching
 * to 3D mode against such a host correctly found no file and rendered
 * nothing (real, if silent, early-return - `if (!bf) return 0;`), which
 * is why 3D showed solid black while 2D correctly showed real terrain.
 * A host with no manifest (civ-txt, tactics-txt) is unaffected -
 * resolve_board_path_3d() falls back to the exact same flat read. */
static int bv3d_has_z_manifest(const char *root, char *z_base_out, size_t z_base_sz, int *z_count_out) {
    char manifest_path[PATH_BUF];
    snprintf(manifest_path, sizeof(manifest_path), "%s/pieces/system/board_manifest.txt", root);
    z_base_out[0] = '\0';
    *z_count_out = 0;
    read_kv_str(manifest_path, "z_base", z_base_out, z_base_sz);
    *z_count_out = read_kv_int(manifest_path, "z_count", 0);
    return (z_base_out[0] && *z_count_out > 0);
}

/* --- vector helpers --- */
static Vec3 v3_add(Vec3 a, Vec3 b) { Vec3 r = {a.x+b.x, a.y+b.y, a.z+b.z}; return r; }
static double v3_dot(Vec3 a, Vec3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
static Vec3 v3_cross(Vec3 a, Vec3 b) {
    Vec3 r = { a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x };
    return r;
}
static Vec3 v3_scale(Vec3 a, double s) { Vec3 r = {a.x*s, a.y*s, a.z*s}; return r; }
static Vec3 v3_norm(Vec3 a) {
    double len = sqrt(v3_dot(a, a));
    if (len < 1e-9) return a;
    Vec3 r = { a.x/len, a.y/len, a.z/len };
    return r;
}

/* --- terrain -> height + texture asset, now DATA-DRIVEN per host
 * project (real fix 2026-08-03, direct user catch: these three
 * functions used to be hardcoded C `switch` statements keyed on
 * literal glyph chars, with civ-txt's and tactics-txt's own specific
 * terrain baked directly into board-viewer's own source - exactly the
 * hardcoding board-viewer's whole "shared, focus-adaptive widget"
 * design was supposed to avoid (see @.apps/BOARD_WIDGET_ARCHITECTURE
 * .md §2's own focus-adaptive table). Every new host project that
 * wants a different glyph vocabulary - piececraft-xyz's real voxel
 * game needs a MUCH bigger one (dirt/stone/sand/wood/leaves/ore/...) -
 * would otherwise require editing board-viewer's own C files again.
 *
 * Fix: the FOCUSED host project's own pieces/system/terrain_legend.txt
 * (same per-host-data convention as board.txt/entities.txt), pipe-
 * delimited: glyph|height|r|g|b|asset_hex|name ("-" for asset_hex
 * means no texture, flat color only). Loaded ONCE per run (see
 * load_terrain_legend(), called right after load_entities() in
 * main()), looked up by these three functions instead of a switch.
 * Any glyph NOT found in the legend falls back to the exact same
 * defaults the old switch's own `default:` case used (height 0.0,
 * plains-ish flat color, no texture) - zero behavior change for any
 * project whose legend happens to be incomplete. civ-txt's and
 * tactics-txt's own legend files (seeded by their own button.sh, same
 * place board.txt/entities.txt already get touched) reproduce their
 * EXACT prior hardcoded values - this is a pure refactor. */
static unsigned char *g_bspr; static size_t g_bspr_cap; static int g_bspr_any; static int g_bspr_thick = 80;      /* building_thickness (percent of a cell, 10..100) */
      /* building_draw=sprite: per-cell flags of this frame (see render_one_frame) */
#define BSPR_MAX_BOXES 96      /* building_draw=sprite: boxes spent on building slabs (one per cell per level; the GPU scene holds 128 boxes shared with entities) */
#define BSPR_MAX_SLOTS 20      /* ... and distinct tile pictures (a model each; 80 models shared with entities) */
#define MAX_TERRAIN_LEGEND 32
typedef struct {
    char glyph;
    double height;
    unsigned char r, g, b;
    char asset_hex[16]; /* empty = no texture */
} TerrainLegendEntry;
static TerrainLegendEntry g_terrain_legend[MAX_TERRAIN_LEGEND];
static int g_terrain_legend_count = 0;

static void load_terrain_legend(const char *root) {
    g_terrain_legend_count = 0;
    char path[PATH_BUF];
    snprintf(path, sizeof(path), "%s/pieces/system/terrain_legend.txt", root);
    FILE *f = host_fopen(path, "r");
    if (!f) return;
    char line[MAX_LINE];
    while (g_terrain_legend_count < MAX_TERRAIN_LEGEND && fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = '\0';
        /* Comment lines only ("# text..."), NOT a real "#|1.8|..." data
         * row for tactics-txt's own wall glyph, which is itself the
         * literal character '#' - real bug, caught live in this same
         * pass: line[0]=='#' alone can't tell a comment from a legit
         * wall-glyph row, so also require line[1] to not be '|' (every
         * real data row has glyph immediately followed by '|'). */
        if (!line[0] || (line[0] == '#' && line[1] != '|')) continue;
        char *save = NULL;
        char *glyph_tok = strtok_r(line, "|", &save);
        char *h_tok = strtok_r(NULL, "|", &save);
        char *r_tok = strtok_r(NULL, "|", &save);
        char *g_tok = strtok_r(NULL, "|", &save);
        char *b_tok = strtok_r(NULL, "|", &save);
        char *asset_tok = strtok_r(NULL, "|", &save);
        if (!glyph_tok || !glyph_tok[0] || !h_tok || !r_tok || !g_tok || !b_tok) continue;
        TerrainLegendEntry *e = &g_terrain_legend[g_terrain_legend_count];
        e->glyph = glyph_tok[0];
        e->height = atof(h_tok);
        e->r = (unsigned char)atoi(r_tok);
        e->g = (unsigned char)atoi(g_tok);
        e->b = (unsigned char)atoi(b_tok);
        e->asset_hex[0] = '\0';
        if (asset_tok && asset_tok[0] && strcmp(asset_tok, "-") != 0) {
            snprintf(e->asset_hex, sizeof(e->asset_hex), "%s", asset_tok);
        }
        g_terrain_legend_count++;
    }
    fclose(f);
}

static const TerrainLegendEntry *terrain_legend_lookup(char g) {
    for (int i = 0; i < g_terrain_legend_count; i++) {
        if (g_terrain_legend[i].glyph == g) return &g_terrain_legend[i];
    }
    return NULL;
}

/* terrain_height() removed 2026-08-03 - dead once every voxel became a
 * uniform 1-unit cube (see load_voxel_chunk()'s own header comment for
 * the full writeup); TerrainLegendEntry's own "height" field/column is
 * left in terrain_legend.txt's own format and this struct unchanged
 * (harmless unused data, matches this house's own "extra key=value
 * lines are fine" convention) in case a future feature wants per-glyph
 * height variation again - just not read anywhere right now. */
static void terrain_color(char g, unsigned char *r, unsigned char *gr, unsigned char *b) {
    const TerrainLegendEntry *e = terrain_legend_lookup(g);
    if (e) { *r = e->r; *gr = e->g; *b = e->b; return; }
    *r=120; *gr=170; *b=80; /* same default the old switch's own default: case used */
}
static const char *terrain_asset_hex(char g) {
    const TerrainLegendEntry *e = terrain_legend_lookup(g);
    if (e && e->asset_hex[0]) return e->asset_hex;
    return NULL;
}

/* TRUE MULTI-LAYER VOXEL RENDERING, added 2026-08-03 - real, requested
 * fix for "why doesn't it look like a 3D game" (direct user diagnosis,
 * exactly correct): this file's own 3D mode only ever loaded ONE Z-
 * slice (resolve_board_path_3d()'s own current_z) and extruded each
 * glyph as a single-scalar-height 2D heightfield - the SAME shape
 * civ-txt's own flat single-layer board always used, ported unchanged
 * when piececraft-xyz's real multi-Z chunk storage (civ-vs-piece.md
 * §3c) landed. That's why "air" rendered as a solid sky-blue FLOOR
 * (terrain_height('_')==0.0, a real extruded slab) instead of being
 * see-through, and why moving through Z-levels never revealed real
 * verticality - each render only ever showed one flat plane.
 *
 * Real fix: for a host publishing board_manifest.txt (has_z_manifest()
 * - the SAME real per-host data-bank convention bv_compose_frame.c and
 * this file's own 2D board-loading already use), ALL Z-layer files are
 * loaded into a genuine 3D voxel grid, air is treated as fully
 * transparent (never tested as a hit at all), and the per-pixel DDA
 * (below, in main()) walks a real 3-axis Amanatides-Woo grid traversal
 * (col, row, AND level) instead of the old 2-axis (col, row)-only walk
 * with baked-in height. A host with no manifest (civ-txt, tactics-txt)
 * is completely unaffected - this whole path is gated behind
 * has_z_manifest() and the ORIGINAL single-slice 2D code below is left
 * completely untouched for that case, zero regression, zero shared
 * mutable state between the two paths. */
#define MAX_VOXEL_Z 256  /* a column plus its underside. Was 64, which cut a sphere off at the floor. */
static char g_voxel_air_glyph = '_'; /* real sentinel this project's own
    pc_generate_chunk.c writes for empty space - not yet legend-driven
    (a future terrain_legend.txt "is_air" column would be the real
    generalization, not built this session - flagged, not blocking). */

static int voxel_is_air(char g) {
    return (g == 0 || g == ' ' || g == g_voxel_air_glyph);
}

/* Loads a real voxel grid into board3d[lvl][row][col] - UNIFIED for
 * every host, per direct instruction ("we dont actually want single
 * slice rendering for anything"): a host publishing board_manifest.txt
 * (piececraft-xyz) gets every real Z-layer file loaded as true unit-
 * height voxel layers; a host with no manifest (civ-txt, tactics-txt)
 * gets its one flat board.txt loaded as a SINGLE layer (z_count=1) -
 * same loader, same DDA, same renderer, no second code path to
 * maintain. The single-layer case still uses that glyph's own real
 * terrain_legend height for ITS layer's own y0/y1 (see the per-pixel
 * DDA in main() below) rather than a uniform unit cube, so civ-txt's
 * existing hills-stick-up/water-sinks-down visual variety is preserved
 * exactly - only piececraft-xyz's own real multi-layer chunks use
 * uniform 1-unit voxel cubes per layer, since real verticality there
 * comes from the actual Z data, not a per-glyph height hint. Returns
 * the real z_count (>=1) on success, 0 on failure. */
static int load_voxel_chunk(const char *root, char board3d[MAX_VOXEL_Z][MAX_BOARD_DIM][MAX_BOARD_DIM],
                             int *board_w_out, int *board_h_out) {
    char z_base[PATH_BUF];
    int z_count = 0;
    int have_manifest = bv3d_has_z_manifest(root, z_base, sizeof(z_base), &z_count);
    if (!have_manifest) z_count = 1;
    if (z_count > MAX_VOXEL_Z) z_count = MAX_VOXEL_Z;
    if (z_count < 1) z_count = 1;

    int board_w = 0, board_h = 0;
    for (int lvl = 0; lvl < z_count; lvl++) {
        char z_path[PATH_BUF];
        if (have_manifest) {
            snprintf(z_path, sizeof(z_path), "%s/%s%d.txt", root, z_base, lvl);
        } else {
            snprintf(z_path, sizeof(z_path), "%s/pieces/system/board.txt", root);
        }
        FILE *zf = host_fopen(z_path, "r");
        if (!zf) continue; /* missing layer = treated as all-air, real graceful degradation */
        int row = 0;
        char line[MAX_LINE];
        while (row < MAX_BOARD_DIM && fgets(line, sizeof(line), zf)) {
            line[strcspn(line, "\r\n")] = '\0';
            int len = (int)strlen(line);
            if (len == 0) continue;
            if (len > MAX_BOARD_DIM) len = MAX_BOARD_DIM;
            memcpy(board3d[lvl][row], line, len);
            if (len > board_w) board_w = len;
            row++;
        }
        if (row > board_h) board_h = row;
        fclose(zf);
    }
    *board_w_out = board_w;
    *board_h_out = board_h;
    return (board_w > 0 && board_h > 0) ? z_count : 0;
}

/* --- entity rendering, part 1 (read-only, no click-to-select yet) ---
 * Same generic manifest bv_compose_frame.c's own load_entities() reads
 * (see that file's header comment for the full format/reasoning) -
 * duplicated, not shared, per this house's own no-shared-headers
 * convention. Rendered here as small solid-color boxes (untextured,
 * matching the legend cube's own convention - real voxel-textured
 * entities are later work, not this pass). */
#define MAX_ENTITIES 64
typedef struct {
    int pos_x, pos_y;
    char hex[16];
    unsigned char r, g, b;
    int owner_side;
} SimpleEntity;
static SimpleEntity g_entities[MAX_ENTITIES];
static int g_entity_count = 0;

static void load_entities(const char *root) {
    g_entity_count = 0;
    char path[PATH_BUF];
    snprintf(path, sizeof(path), "%s/pieces/system/entities.txt", root);
    FILE *f = host_fopen(path, "r");
    if (!f) return;
    char line[MAX_LINE];
    while (g_entity_count < MAX_ENTITIES && fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (!line[0]) continue;
        char *save = NULL;
        strtok_r(line, "|", &save); /* entity_id, unused here */
        char *px_tok = strtok_r(NULL, "|", &save);
        char *py_tok = strtok_r(NULL, "|", &save);
        char *hex_tok = strtok_r(NULL, "|", &save);
        char *r_tok = strtok_r(NULL, "|", &save);
        char *g_tok = strtok_r(NULL, "|", &save);
        char *b_tok = strtok_r(NULL, "|", &save);
        char *owner_tok = strtok_r(NULL, "|", &save);
        if (!px_tok || !py_tok || !hex_tok || !r_tok || !g_tok || !b_tok) continue;
        SimpleEntity *e = &g_entities[g_entity_count];
        e->pos_x = atoi(px_tok);
        e->pos_y = atoi(py_tok);
        snprintf(e->hex, sizeof(e->hex), "%s", hex_tok);
        e->r = (unsigned char)atoi(r_tok);
        e->g = (unsigned char)atoi(g_tok);
        e->b = (unsigned char)atoi(b_tok);
        e->owner_side = owner_tok ? atoi(owner_tok) : 1;
        g_entity_count++;
    }
    fclose(f);
}

/* VEHICLE PIECES (owner 2026-10-24: the rpg-space ship - and later the land - is meant to be an ENTITY with an xy, not cells painted into the map; "map should be just blank parallax").
 * pieces/ship_01/state.txt   pos_x / pos_y (cells, may be fractional), pos_z (world height of the underside), size_x / size_y (footprint in cells), size_h (height)
 * pieces/ship_01/model.txt   first line `dim X Y Z` (voxels along grid x / height / grid y, Y up to 32, Z up to 8), then one row per voxel `lx ly lz r g b`
 * The engine draws it as one box carrying a dense voxel model (the same GPU path the hero and the trees use), so moving it is a number in state.txt: no book rewrite, no reload. */
typedef struct { int lx, ly, lz; unsigned char r, g, b; } VehVox;
#define VEH_MAX 25      /* ship_01 + veh_1..veh_24 (2026-10-27: 1..9 are the space objects, 10..24 the small voxel things lying in a room: remnants, resource nodes; was 10) */
#define VEH_VOX 4096
/* TILE-FACED PIECES (owner 2026-10-27: the skiff is tile cubes with real tile pictures like the ship): a piece may also carry pieces/<name>/tile_model.txt (`dim X Y Z`, then `x y z top side` per CELL, top and
 * side = tile numbers) and pieces/<name>/tiles.rgba (24 x 24 RGBA tiles, one after the other). The GPU path then draws each cell's faces with those pictures (BvGpuScene.ptex); the voxel model.txt stays as
 * the fallback for the CPU path and for an engine without this. */
typedef struct { int dim[3], n, selflit; float x, y, z, sx, sy, sh; VehVox *vox; int tn, tdim[3], tex_n; VehVox *tvox; unsigned char *tex; } VehPiece;
static VehPiece g_veh[VEH_MAX]; static int g_veh_cnt = 0;
static const char *veh_name(int k) { static char nm[VEH_MAX][10]; if (k == 0) return "ship_01"; snprintf(nm[k], sizeof nm[k], "veh_%d", k); return nm[k]; }
static void load_vehicle(const char *root) {      /* every vehicle piece that exists, whose desk= (if given) is the desk on show */
    g_veh_cnt = 0; char path[PATH_BUF], cur[128] = "";
    snprintf(path, sizeof(path), "%s/pieces/world_01/state.txt", root); { char bv_tmp_m[128]; bv_world_ids(path, bv_tmp_m, sizeof(bv_tmp_m), cur, sizeof(cur)); }
    for (int k = 0; k < VEH_MAX; k++) {
        snprintf(path, sizeof(path), "%s/pieces/%s/state.txt", root, veh_name(k));
        FILE *f = host_fopen(path, "r"); if (!f) continue;
        VehPiece P; memset(&P, 0, sizeof P); P.sx = P.sy = P.sh = 1; char line[MAX_LINE], vdesk[128] = ""; int have = 0;
        while (fgets(line, sizeof(line), f)) {
            if (!strncmp(line, "pos_x=", 6)) { P.x = (float)atof(line + 6); have |= 1; }
            else if (!strncmp(line, "pos_y=", 6)) { P.y = (float)atof(line + 6); have |= 2; }
            else if (!strncmp(line, "pos_z=", 6)) P.z = (float)atof(line + 6);
            else if (!strncmp(line, "size_x=", 7)) P.sx = (float)atof(line + 7);
            else if (!strncmp(line, "size_y=", 7)) P.sy = (float)atof(line + 7);
            else if (!strncmp(line, "size_h=", 7)) P.sh = (float)atof(line + 7);
            else if (!strncmp(line, "selflit=", 8)) P.selflit = atoi(line + 8);
            else if (!strncmp(line, "desk=", 5)) { line[strcspn(line, "\r\n")] = 0; snprintf(vdesk, sizeof(vdesk), "%s", line + 5); }
        }
        fclose(f); if (have != 3 || (vdesk[0] && strcmp(vdesk, "*") && strcmp(cur, vdesk))) continue;      /* desk=* (owner 2026-10-27: the asteroids and the other ship must draw wherever space is visible, not only on the bridge desk): a piece for every desk */
        snprintf(path, sizeof(path), "%s/pieces/%s/model.txt", root, veh_name(k));
        f = host_fopen(path, "r"); if (!f) continue;
        P.vox = (VehVox *)malloc(sizeof(VehVox) * VEH_VOX); if (!P.vox) { fclose(f); continue; }
        while (fgets(line, sizeof(line), f)) {
            int a, b, c, r, g, bl;
            if (!strncmp(line, "dim ", 4)) { sscanf(line + 4, "%d %d %d", &P.dim[0], &P.dim[1], &P.dim[2]); continue; }
            if (P.n < VEH_VOX && sscanf(line, "%d %d %d %d %d %d", &a, &b, &c, &r, &g, &bl) == 6) { VehVox *v = &P.vox[P.n++]; v->lx = a; v->ly = b; v->lz = c; v->r = (unsigned char)r; v->g = (unsigned char)g; v->b = (unsigned char)bl; }
        }
        fclose(f);
        if (P.n > 0 && P.dim[0] > 0 && P.dim[1] > 0 && P.dim[2] > 0) {
            char tp[PATH_BUF]; snprintf(tp, sizeof(tp), "%s/pieces/%s/tile_model.txt", root, veh_name(k)); FILE *tf = host_fopen(tp, "r");
            if (tf) { VehVox *tv = (VehVox *)malloc(sizeof(VehVox) * 1024); int tn = 0, td[3] = {0, 0, 0};
                while (tv && fgets(line, sizeof(line), tf)) { int a, b, c, tt, ts;
                    if (!strncmp(line, "dim ", 4)) { sscanf(line + 4, "%d %d %d", &td[0], &td[1], &td[2]); continue; }
                    if (tn < 1024 && sscanf(line, "%d %d %d %d %d", &a, &b, &c, &tt, &ts) == 5 && tt >= 0 && tt < 128 && ts >= 0 && ts < 128) { tv[tn].lx = a; tv[tn].ly = b; tv[tn].lz = c; tv[tn].r = (unsigned char)tt; tv[tn].g = (unsigned char)ts; tv[tn].b = 0; tn++; } }
                fclose(tf);
                snprintf(tp, sizeof(tp), "%s/pieces/%s/tiles.rgba", root, veh_name(k)); FILE *xf = host_fopen(tp, "rb"); unsigned char *tex = NULL; int tex_n = 0;
                if (xf) { tex = (unsigned char *)malloc(32 * 24 * 24 * 4); if (tex) { size_t got = fread(tex, 1, 32 * 24 * 24 * 4, xf); tex_n = (int)(got / (24 * 24 * 4)); } fclose(xf); }
                if (tv && tex && tn > 0 && tex_n > 0 && td[0] > 0 && td[1] > 0 && td[2] > 0) { P.tn = tn; P.tdim[0] = td[0]; P.tdim[1] = td[1]; P.tdim[2] = td[2]; P.tvox = tv; P.tex = tex; P.tex_n = tex_n; }
                else { free(tv); free(tex); } }
            g_veh[g_veh_cnt++] = P;
        } else free(P.vox);
    }
}
static void free_vehicles(void) { for (int k = 0; k < g_veh_cnt; k++) { free(g_veh[k].vox); free(g_veh[k].tvox); free(g_veh[k].tex); } g_veh_cnt = 0; }

/* MESH PIECE (2026-12-20, owner: "i want it in real 3d"): ONE triangle mesh standing on the board, drawn by the GPU shader (bv_raymarch.frag mesh_ray, BvGpuScene.mesh_*). Same shape as the vehicle pieces:
 *   pieces/mesh_01/state.txt   pos_x / pos_y (grid cell, may be fractional), pos_z (world height of the FEET), scale (world units per mesh unit), yaw_deg (turn about the up axis), col_r / col_g / col_b (0..255),
 *                              mesh_ver (a number: the blob is read again ONLY when it changes), desk=<desk id>|* (the page it shows on; empty or * = every page)
 *   pieces/mesh_01/mesh.bin    the grid file written by makehuman_grid_op (triangles + a uniform grid, format in bv_gpu_raymarch.h); bounded to 64 MB
 * World (X, Y = height, Z) = (grid x, up, grid y), like the vehicle pieces. Needs the GPU backend (the CPU fallback does not draw it). No file = nothing drawn, the picture is exactly as before.
 * A PAGE CARRIES ITS OWN MESH (2026-12-20, owner: a page for the male and a page for the female): <book>/<desk>/mesh.txt (the same keys as state.txt) + <book>/<desk>/mesh.bin are looked at FIRST, so the
 * mesh travels with the page like cells.txt does; only when the page has none, pieces/mesh_01 above is used. The blob cache is keyed by (path, mesh_ver): two pages can both say mesh_ver=1. */
static struct { int on, mm_body; unsigned char *blob; unsigned long len; long file_ver; char key[PATH_BUF]; unsigned gpu_ver; float x, y, z, scale, yaw_deg, col[3], gcol[7][3]; float slot_pitch, slot_n, slot_hw, board_h, board0; int ninst; float inst[8][15]; } g_mesh;      /* gcol = colours of materials 1..3 (garments), 0..1 */
static double g_last_frame_wall_ms = 0;   /* 2026-12-24 LIVE-FRAME GOVERNOR: the wall time of the last frame; animation-only frames (idle clips, SPIN rows) are skipped while it is over BV_LIVE_MAX_FRAME_MS and spaced 3 frame-times apart otherwise (a 1.2 s GPU frame on a shared integrated GPU freezes the desktop compositor; the huum page cost 1.22 s a frame and asked for 8 a second) */
static int g_rig_drawn = 0;   /* 2026-12-23: 1 when the last frame drew a box-limb rig (its idle clip moves by the wall clock); the daemon re-renders at arrow_config rig_live_fps while it is 1 (default 0 = off) */
static char g_focus_root[PATH_BUF];   /* the focused project root of the last frame (the window instance whose arrow_config.txt holds this window camera and live settings); the daemon loop reads rig_live_fps from it, the session folder has no arrow_config.txt */
static void load_mesh_piece(const char *root) {
    g_mesh.on = 0; char path[PATH_BUF], blobp[PATH_BUF], cur[128] = "", mid[128] = "", mdesk[128] = "", line[MAX_LINE];
    snprintf(path, sizeof(path), "%s/pieces/world_01/state.txt", root); bv_world_ids(path, mid, sizeof(mid), cur, sizeof(cur));
    snprintf(path, sizeof(path), "%s/%s/mesh.txt", bp_dir(root, mid), cur); snprintf(blobp, sizeof(blobp), "%s/%s/mesh.bin", bp_dir(root, mid), cur);
    FILE *f = (mid[0] && cur[0]) ? host_fopen(path, "r") : NULL;
    if (!f) { snprintf(path, sizeof(path), "%s/pieces/mesh_01/state.txt", root); snprintf(blobp, sizeof(blobp), "%s/pieces/mesh_01/mesh.bin", root); f = host_fopen(path, "r"); }
    if (!f) return;
    float spitch = 0, sn = 1, shw = 0, bh = 0, b0 = 0; int ninst = 0; float inst[8][15];      /* MESH INSTANCES (2026-12-23): slot_pitch / slot_n / slot_half_w (several bodies in one grid), board_h (the skateboard under the feet, mesh units), board (the primary stands on one), inst1..inst8 = x,y,z,yaw,slot,board,skin(3),top(3),bottom(3) */
    float x = 0, y = 0, z = 1, sc = 1, yaw = 0, cr = 224, cg = 172, cb = 105; long ver = 0; int have = 0; int mmb = 0; float gc[7][3] = { { 200, 60, 60 }, { 60, 90, 200 }, { 230, 220, 80 }, { 120, 200, 120 }, { 200, 120, 200 }, { 120, 200, 200 }, { 200, 200, 200 } };
    while (fgets(line, sizeof(line), f)) {
        if (!strncmp(line, "pos_x=", 6)) { x = (float)atof(line + 6); have |= 1; }
        else if (!strncmp(line, "pos_y=", 6)) { y = (float)atof(line + 6); have |= 2; }
        else if (!strncmp(line, "pos_z=", 6)) z = (float)atof(line + 6);
        else if (!strncmp(line, "scale=", 6)) sc = (float)atof(line + 6);
        else if (!strncmp(line, "yaw_deg=", 8)) yaw = (float)atof(line + 8);
        else if (!strncmp(line, "col_r=", 6)) cr = (float)atof(line + 6);
        else if (!strncmp(line, "col_g=", 6)) cg = (float)atof(line + 6);
        else if (!strncmp(line, "col_b=", 6)) cb = (float)atof(line + 6);
        else if (!strncmp(line, "mesh_ver=", 9)) ver = atol(line + 9);
        else if (!strncmp(line, "minimap=body", 12)) mmb = 1;      /* the corner map shows the body silhouette instead of the page field (owner 2026-12-20) */
        else if (!strncmp(line, "col", 3) && line[3] >= 49 && line[3] <= 55 && line[4] == 95 && (line[5] == 'r' || line[5] == 'g' || line[5] == 'b') && line[6] == '=') gc[line[3] - '1'][line[5] == 'r' ? 0 : line[5] == 'g' ? 1 : 2] = (float)atof(line + 7);   /* col1_r= .. col7_b= : the colours of materials 1..7 */
        else if (!strncmp(line, "slot_pitch=", 11)) spitch = (float)atof(line + 11);
        else if (!strncmp(line, "slot_n=", 7)) sn = (float)atof(line + 7);
        else if (!strncmp(line, "slot_half_w=", 12)) shw = (float)atof(line + 12);
        else if (!strncmp(line, "board_h=", 8)) bh = (float)atof(line + 8);
        else if (!strncmp(line, "board=", 6)) b0 = (float)atof(line + 6);
        else if (!strncmp(line, "inst", 4) && line[4] >= '1' && line[4] <= '8' && line[5] == '=') {
            float v[15]; if (sscanf(line + 6, "%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8], &v[9], &v[10], &v[11], &v[12], &v[13], &v[14]) == 15) {
                int k = line[4] - '1'; memcpy(inst[k], v, sizeof v); if (k + 1 > ninst) ninst = k + 1; }
        }
        else if (!strncmp(line, "desk=", 5)) { line[strcspn(line, "\r\n")] = 0; snprintf(mdesk, sizeof(mdesk), "%s", line + 5); }
    }
    fclose(f);
    if (have != 3 || sc <= 0.0f || (mdesk[0] && strcmp(mdesk, "*") && strcmp(cur, mdesk))) return;
    if (!g_mesh.blob || ver != g_mesh.file_ver || strcmp(blobp, g_mesh.key)) {      /* read the blob again only when mesh_ver or the file changed (or the first time) */
        FILE *bf = host_fopen(blobp, "rb"); if (!bf) return;
        fseek(bf, 0, SEEK_END); long n = ftell(bf); fseek(bf, 0, SEEK_SET);
        if (n < 40 || n > 64L * 1024 * 1024) { fclose(bf); return; }
        unsigned char *nb = (unsigned char *)malloc((size_t)n);
        if (!nb || fread(nb, 1, (size_t)n, bf) != (size_t)n) { free(nb); fclose(bf); return; }
        fclose(bf); free(g_mesh.blob); g_mesh.blob = nb; g_mesh.len = (unsigned long)n; g_mesh.file_ver = ver; snprintf(g_mesh.key, sizeof(g_mesh.key), "%s", blobp); g_mesh.gpu_ver++;
    }
    g_mesh.mm_body = mmb; g_mesh.slot_pitch = spitch; g_mesh.slot_n = sn; g_mesh.slot_hw = shw; g_mesh.board_h = bh; g_mesh.board0 = b0; g_mesh.ninst = ninst; memcpy(g_mesh.inst, inst, sizeof inst);
    g_mesh.x = x; g_mesh.y = y; g_mesh.z = z; g_mesh.scale = sc; g_mesh.yaw_deg = yaw; g_mesh.col[0] = cr / 255.0f; g_mesh.col[1] = cg / 255.0f; g_mesh.col[2] = cb / 255.0f; for (int gi = 0; gi < 7; gi++) for (int ci = 0; ci < 3; ci++) g_mesh.gcol[gi][ci] = gc[gi][ci] / 255.0f; g_mesh.on = 1;
}

/* Real xelector cursor marker, added 2026-08-03 (direct user report:
 * "everything looks really great but i cant see the xelector indicator
 * anymore"). Root cause: the OLD selector-highlight code only ever lit
 * up a voxel the ray actually HIT - but the xelector's own real pos_z
 * (civ-vs-piece.md §6a/§6b) typically sits one unit ABOVE the ground
 * surface, in open air, since it's a free-floating cursor, not
 * embedded in terrain. With real voxel air now correctly transparent
 * (this same session's own true-3D-voxel rewrite), there is usually no
 * solid block AT the xelector's own exact position to highlight at
 * all - it never had anything to render. Real fix: draw the xelector
 * as its own small marker box, tested unconditionally every pixel
 * (same pattern g_entities[] already uses just above), reading its
 * REAL live position from pieces/xelector_01/state.txt directly - so
 * it's visible whether it's floating in open air, standing on ground,
 * or embedded in solid terrain. A host with no xelector_01 piece
 * (civ-txt, tactics-txt) simply never has one to draw - graceful, not
 * an error. */
static int g_xelector_present = 0;
static int g_xelector_x = 0, g_xelector_y = 0, g_xelector_z = 0;
/* Last canvas click that hit a solid voxel. Drawn apart from the cyan
 * keyboard xelector. 0 until pchq_canvas_click.txt names a new click. */
static int g_ray_hit = 0;
static int g_ray_x = 0, g_ray_y = 0, g_ray_z = 0;
static char g_xelector_possessed_id[64] = "";
/* FIRST PERSON PINNED TO THE BODY (2026-12-24, owner: "pin first person to that entity's literal body on the map, no fake voxel, move the human arms forward"): the possessed rig's HEAD centre (world units, stored while its boxes are drawn) is the next frame's eye; g_fp_age counts frames since it was stored (0 = this frame), so a rig that is not drawn gives the old camera back. */
static double g_fp_head[3] = { 0, 0, 0 }; static int g_fp_head_ok = 0, g_fp_age = 99;

/* REAL, NEW 2026-08-04, direct instruction ("sun and moon will have
 * their own directory as pieces/entities") - real, persistent
 * celestial-body pieces (pieces/sun_01/state.txt, pieces/moon_01/
 * state.txt), continuously written by pc_clock_daemon.c's own real
 * orbit math. This loader is generic (same function for both real
 * bodies) - real double pos_x/y/z (not int, unlike hero/xelector -
 * orbital position is genuinely continuous, snapping it to whole
 * blocks would look jerky as it sweeps across the sky). */
typedef struct {
    int present;
    double x, y, z;
} CelestialBody;

static CelestialBody load_celestial_body(const char *root, const char *entity_id) {
    CelestialBody b; b.present = 0; b.x = b.y = b.z = 0.0;
    char path[PATH_BUF];
    snprintf(path, sizeof(path), "%s/pieces/%s/state.txt", root, entity_id);
    FILE *f = host_fopen(path, "r");
    if (!f) return b;
    char line[MAX_LINE];
    int have_x = 0, have_y = 0, have_z = 0;
    while (fgets(line, sizeof(line), f)) {
        char buf[64];
        if (strncmp(line, "pos_x=", 6) == 0) { snprintf(buf, sizeof(buf), "%s", line + 6); b.x = atof(buf); have_x = 1; }
        else if (strncmp(line, "pos_y=", 6) == 0) { snprintf(buf, sizeof(buf), "%s", line + 6); b.y = atof(buf); have_y = 1; }
        else if (strncmp(line, "pos_z=", 6) == 0) { snprintf(buf, sizeof(buf), "%s", line + 6); b.z = atof(buf); have_z = 1; }
    }
    fclose(f);
    b.present = (have_x && have_y && have_z);
    return b;
}

static int page_row_meta(const char *house, const char *want, int *cx, int *cy,
                         char *glyph, int glen, int *tail);
static int page_named_cells(const char *house, const char *want, int *xs, int *ys, int max);
static void bv_set_kv_int(const char *path, const char *key, int val);
/* D118 (2026-11-22): a GAME-DRIVEN token (a row of the shown desk's events.txt: "x y r g b <name> ...", moved by the game's driver, no engine piece) that the xelector POSSESSES. The game moves it after the
 * forwarded keys, so the xelector (outline cube, HUD pos, 2D cursor) must follow it: the ENGINE owns the per-frame read, so it re-reads the token row here and writes the xelector's own pos_x/pos_y (the one authority,
 * the same file the arrow keys write). Returns 1 and the cell when poss names such a token. */
static int g_tf_set = 0, g_tf_x = 0, g_tf_y = 0;      /* D118: this frame the xelector followed a possessed token to g_tf_x,g_tf_y */
static void ev_snap_take(const char *root) {      /* D119: call once per frame, before load_xelector() */
    free(g_ev_snap); g_ev_snap = NULL; g_ev_snap_len = 0; g_ev_snap_path[0] = 0;
#ifndef BV_NO_EV_SNAP
    char wp[PATH_BUF], mid[128] = "", did[128] = "";
    snprintf(wp, sizeof wp, "%s/pieces/world_01/state.txt", root); bv_world_ids(wp, mid, sizeof mid, did, sizeof did);
    if (!mid[0] || !did[0] || strchr(mid, '/') || strchr(did, '/')) return;
    snprintf(g_ev_snap_path, sizeof g_ev_snap_path, "%s/%s/events.txt", bp_dir(root, mid), did);
    FILE *f = host_fopen(g_ev_snap_path, "r"); if (!f) { g_ev_snap_path[0] = 0; return; }
    size_t cap = 4096, n = 0; char *b = (char *)malloc(cap); if (!b) { fclose(f); g_ev_snap_path[0] = 0; return; }
    for (;;) { size_t r = fread(b + n, 1, cap - n, f); n += r; if (n < cap) break; cap *= 2; char *nb = (char *)realloc(b, cap); if (!nb) break; b = nb; }
    fclose(f); g_ev_snap = b; g_ev_snap_len = n;
#else
    (void)root;
#endif
}
static int desk_token_cell(const char *root, const char *poss, int *tx, int *ty) {
    if (!root || !poss || !poss[0] || !strcmp(poss, "none") || !strcmp(poss, ".") || !strcmp(poss, "hero_01") || strchr(poss, '/') || strstr(poss, "..")) return 0;
    char pp[PATH_BUF]; snprintf(pp, sizeof pp, "%s/pieces/%s/state.txt", root, poss);
    if (access(pp, F_OK) == 0) return 0;      /* an engine piece: the existing piece rules own it */
    char wp[PATH_BUF], mid[128] = "", did[128] = "", ep[PATH_BUF], ln[256];
    snprintf(wp, sizeof wp, "%s/pieces/world_01/state.txt", root); bv_world_ids(wp, mid, sizeof mid, did, sizeof did);
    if (!mid[0] || !did[0] || strchr(mid, '/') || strchr(did, '/')) return 0;
    snprintf(ep, sizeof ep, "%s/%s/events.txt", bp_dir(root, mid), did);
    FILE *f;
#ifndef BV_NO_EV_SNAP
    if (g_ev_snap && !strcmp(g_ev_snap_path, ep)) f = fmemopen(g_ev_snap, g_ev_snap_len, "r"); else
#endif
    f = host_fopen(ep, "r");
    if (!f) return 0;
    int found = 0;
    while (!found && fgets(ln, sizeof ln, f)) { int ex, ey, r, g, b; char nm[64]; if (sscanf(ln, "%d %d %d %d %d %63s", &ex, &ey, &r, &g, &b, nm) == 6 && !strcmp(nm, poss)) { *tx = ex; *ty = ey; found = 1; } }
    fclose(f); return found;
}
static void bv_set_kv_str(const char *path, const char *key, const char *val);
/* AUTO POSSESS (2026-12-24, owner: "why am i not controlling anyone"; plan HUUM-HOUSE-SYSTEMS section 3): a fresh window of a page whose cells.txt says `auto_possess=<token>` opens CONTROLLING that token, ONCE per window (the possession is written to the xelector state.txt like a `]` press, so the arrows follow it; releasing it with the release key is respected afterwards). A page with no such line (every other desk) is untouched. */
static void xel_auto_possess(const char *state_path) {
    static char applied[200]; char tag[200];
    if (!g_mk.autoposs[0] || !strcmp(g_mk.autoposs, "none")) { applied[0] = 0; return; }   /* another page (the title): re-arm, so coming back to the house possesses again (a page change clears possessed_id); releasing it inside the house is respected */
    snprintf(tag, sizeof tag, "%.90s|%.50s|%.50s", state_path, g_mk.autoposs, g_mk_desk); if (!strcmp(applied, tag)) return;
    snprintf(applied, sizeof applied, "%s", tag);
    if (g_xelector_possessed_id[0] && strcmp(g_xelector_possessed_id, "none") != 0 && strcmp(g_xelector_possessed_id, "-") != 0) return;   /* already controlling someone */
    snprintf(g_xelector_possessed_id, sizeof g_xelector_possessed_id, "%s", g_mk.autoposs);
    bv_set_kv_str(state_path, "possessed_id", g_mk.autoposs); bv_set_kv_str(state_path, "last_possessed_id", g_mk.autoposs);
}
static void load_xelector(const char *root) {
    g_xelector_present = 0;
    g_tf_set = 0;
    g_xelector_possessed_id[0] = '\0';
    int cx = 0, cy = 0, cz = 0;
    char glyph[64] = "";
    if (page_row_meta(house_root, "xelector_01", &cx, &cy, glyph, sizeof(glyph), &cz)) {
        g_xelector_x = cx; g_xelector_y = cy; g_xelector_z = cz;
        if (glyph[0] && strcmp(glyph, ".") != 0)
            snprintf(g_xelector_possessed_id, sizeof(g_xelector_possessed_id), "%s", glyph);
        if (g_xelector_possessed_id[0]) {
            int xs[4], ys[4];
            if (page_named_cells(house_root, g_xelector_possessed_id, xs, ys, 4) > 0) {
                g_xelector_x = xs[0];
                g_xelector_y = ys[0];
            }
        }
        {   /* source=game (S3b-2): x/y come from the page, but a page row carries no height; the board keeps its own selector level */
            char gp[PATH_BUF];
            if (house_root[0] && page_bound_pdl(house_root, gp, sizeof(gp)) == 2) {
                char zp[PATH_BUF];
                snprintf(zp, sizeof(zp), "%s/pieces/xelector_01/state.txt", root);
                int pz = bvr_kv_int(zp, "pos_z", -9999);
                if (pz != -9999) g_xelector_z = pz;
            }
        }
        g_xelector_present = 1;
        return;
    }
    char path[PATH_BUF];
    snprintf(path, sizeof(path), "%s/pieces/xelector_01/state.txt", root);
    FILE *f = host_fopen(path, "r");
    if (!f) return;
    char buf[64];
    int have_x = 0, have_y = 0, have_z = 0;
    char line[MAX_LINE];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (strncmp(line, "pos_x=", 6) == 0) { snprintf(buf, sizeof(buf), "%s", line + 6); g_xelector_x = atoi(buf); have_x = 1; }
        else if (strncmp(line, "pos_y=", 6) == 0) { snprintf(buf, sizeof(buf), "%s", line + 6); g_xelector_y = atoi(buf); have_y = 1; }
        else if (strncmp(line, "pos_z=", 6) == 0) { snprintf(buf, sizeof(buf), "%s", line + 6); g_xelector_z = atoi(buf); have_z = 1; }
        else if (strncmp(line, "possessed_id=", 13) == 0) { snprintf(g_xelector_possessed_id, sizeof(g_xelector_possessed_id), "%s", line + 13); }
    }
    fclose(f);
    g_xelector_present = (have_x && have_y && have_z);
    if (g_xelector_present) xel_auto_possess(path);
#ifndef BV_NO_TOKEN_FOLLOW
    {   int tx, ty;   /* D118: follow a possessed game-driven token (see desk_token_cell) */
        if (g_xelector_present && desk_token_cell(root, g_xelector_possessed_id, &tx, &ty) && (tx != g_xelector_x || ty != g_xelector_y)) {
            g_xelector_x = tx; g_xelector_y = ty;
            bv_set_kv_int(path, "pos_x", tx); bv_set_kv_int(path, "pos_y", ty);
            g_tf_set = 1; g_tf_x = tx; g_tf_y = ty;      /* the session bv_state.txt (selector_x/y: the HUD pos) is written where it is read, below */
        }
    }
#endif
}

/* Real hero marker, added 2026-08-03 (direct user report: "i still dont
 * see player-avatar" - real bug, not a rendering fluke: hero_01 had NO
 * visual representation at all until this fix - it was never added to
 * entities.txt and never got a marker the way xelector did. Same real
 * pattern as load_xelector() above, reading hero_01's own live
 * position directly. Distinct color from the xelector's own cyan/
 * yellow cursor marker (below) so the two are never confused - a real
 * avatar-derived skin-tone color is later work (phase2-plan.md §3),
 * a solid warm color is the honest placeholder for now. */
static int g_hero_present = 0;
static int g_hero_x = 0, g_hero_y = 0, g_hero_z = 0;

/* Forward declaration - real definition is later in this file
 * (ray_aabb_hit_3d(), ported from mutaclysm's own real slab-test
 * primitive, see that function's own header comment) - needed here
 * because test_phymoji_hit() (below) is defined earlier in the file
 * than that primitive, but calls it. */
static int ray_aabb_hit_3d(double ox, double oy, double oz, double dx, double dy, double dz,
                            double bx0, double bx1, double by0, double by1, double bz0, double bz1,
                            double *out_t, int *out_face);

static int page_named_cells(const char *house, const char *want, int *xs, int *ys, int max) {
    int n = 0;
    if (!house || !house[0]) return 0;
    char users[PATH_BUF];
    snprintf(users, sizeof(users), "%s/xyzfs/users", house);
    DIR *d = opendir(users);
    if (!d) return 0;
    struct dirent *e;
    char pdl[PATH_BUF];
    pdl[0] = '\0';
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char sess[PATH_BUF], rootpdl[PATH_BUF], active[128], desk[128], sp[PATH_BUF];
        snprintf(sess, sizeof(sess), "%s/%s/home/livedesk/sessions", users, e->d_name);
        snprintf(rootpdl, sizeof(rootpdl), "%s/session.pdl", sess);
        if (!page_pdl_value(rootpdl, "active_session", active, sizeof(active))) continue;
        snprintf(sp, sizeof(sp), "%s/%s/session.pdl", sess, active);
        if (!page_pdl_value(sp, "active_desk", desk, sizeof(desk))) continue;
        snprintf(pdl, sizeof(pdl), "%s/%s/desks/%s.pdl", sess, active, desk);
        break;
    }
    closedir(d);
    {
        int page_pick = page_bound_pdl(house, pdl, sizeof(pdl));
        if (page_pick < 0) return 0;
        if (page_pick == 0 && !pdl[0]) return 0;
    }
    FILE *f = host_fopen(pdl, "r");
    if (!f) return 0;
    char line[MAX_LINE];
    while (n < max && fgets(line, sizeof(line), f)) {
        if (strncmp(line, "DESK", 4) != 0) continue;
        char *fld[8];
        int nf = 0;
        char *p = line;
        while (nf < 8 && (p = strchr(p, '|'))) { p++; fld[nf++] = p; }
        if (nf < 6) continue;
        for (int i = 0; i < nf; i++) {
            char *bar = strchr(fld[i], '|');
            if (bar) *bar = '\0';
            page_field_trim(fld[i]);
        }
        if (strcmp(fld[0], want) != 0) continue;
        int cx = atoi(fld[4]), cy = atoi(fld[5]);
        int px = atoi(fld[2]), py = atoi(fld[3]);
        if (cx == 0 && cy == 0 && (px >= 40 || py >= 40 || px <= -40 || py <= -40)) {
            cx = px / 80; cy = py / 80;
        }
        xs[n] = cx; ys[n] = cy; n++;
    }
    fclose(f);
    return n;
}

static int page_row_meta(const char *house, const char *want, int *cx, int *cy,
                         char *glyph, int glen, int *tail) {
    int xs[1], ys[1];
    (void)xs; (void)ys;
    char pdl[PATH_BUF];
    if (!house || !house[0]) return 0;
    /* Reuse the same bound-or-active lookup by asking for one named cell's file. */
    int n = 0;
    char users[PATH_BUF];
    snprintf(users, sizeof(users), "%s/xyzfs/users", house);
    DIR *d = opendir(users);
    if (!d) return 0;
    struct dirent *e;
    pdl[0] = '\0';
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char sess[PATH_BUF], rootpdl[PATH_BUF], active[128], desk[128], sp[PATH_BUF];
        snprintf(sess, sizeof(sess), "%s/%s/home/livedesk/sessions", users, e->d_name);
        snprintf(rootpdl, sizeof(rootpdl), "%s/session.pdl", sess);
        if (!page_pdl_value(rootpdl, "active_session", active, sizeof(active))) continue;
        snprintf(sp, sizeof(sp), "%s/%s/session.pdl", sess, active);
        if (!page_pdl_value(sp, "active_desk", desk, sizeof(desk))) continue;
        snprintf(pdl, sizeof(pdl), "%s/%s/desks/%s.pdl", sess, active, desk);
        break;
    }
    closedir(d);
    {
        int page_pick = page_bound_pdl(house, pdl, sizeof(pdl));
        if (page_pick < 0) return 0;
        if (page_pick == 0 && !pdl[0]) return 0;
    }
    FILE *f = host_fopen(pdl, "r");
    if (!f) return 0;
    char line[MAX_LINE];
    int found = 0;
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "DESK", 4) != 0) continue;
        char *fld[8];
        int nf = 0;
        char *p = line;
        while (nf < 8 && (p = strchr(p, '|'))) { p++; fld[nf++] = p; }
        if (nf < 6) continue;
        for (int i = 0; i < nf; i++) {
            char *bar = strchr(fld[i], '|');
            if (bar) *bar = '\0';
            page_field_trim(fld[i]);
        }
        if (strcmp(fld[0], want) != 0) continue;
        if (cx) *cx = atoi(fld[4]);
        if (cy) *cy = atoi(fld[5]);
        if (glyph && glen > 0) snprintf(glyph, glen, "%s", nf > 6 ? fld[6] : ".");
        if (tail) *tail = nf > 7 ? atoi(fld[7]) : 0;
        found = 1;
        break;
    }
    fclose(f);
    (void)n;
    return found;
}

static void load_hero(const char *root) {
    g_hero_present = 0;
    char bound[PATH_BUF];
    /* A desk page does not carry the piececraft hero. */
    if (house_root[0] && page_bound_pdl(house_root, bound, sizeof(bound)) == 1) return;
    int xs[4], ys[4];
    if (page_named_cells(house_root, "hero_01", xs, ys, 4) > 0) {
        char sp[PATH_BUF];
        snprintf(sp, sizeof(sp), "%s/pieces/system/bv_state.txt", project_root);
        g_hero_x = xs[0];
        g_hero_y = ys[0];
        g_hero_z = read_kv_int(sp, "current_z", 0);
        {   /* The hero keeps its own z like any desk entity (desktop_pos.txt z=);
             * the page row has no z. Without one, the board's current level. */
            char rp[PATH_BUF], hp[PATH_BUF];
            int rx, ry;
            if (pgr_get(house_root, "hero_01", &rx, &ry, rp, sizeof(rp))) {
                snprintf(hp, sizeof(hp), "%s/%s/desktop_pos.txt", house_root, rp);
                int hz = bvr_kv_int(hp, "z", -9999);
                if (hz != -9999) g_hero_z = hz;
            }
        }
        g_hero_present = 1;
        return;
    }
    char path[PATH_BUF];
    snprintf(path, sizeof(path), "%s/pieces/hero_01/state.txt", root);
    FILE *f = host_fopen(path, "r");
    if (!f) return;
    char buf[64];
    int have_x = 0, have_y = 0, have_z = 0;
    char line[MAX_LINE];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (strncmp(line, "pos_x=", 6) == 0) { snprintf(buf, sizeof(buf), "%s", line + 6); g_hero_x = atoi(buf); have_x = 1; }
        else if (strncmp(line, "pos_y=", 6) == 0) { snprintf(buf, sizeof(buf), "%s", line + 6); g_hero_y = atoi(buf); have_y = 1; }
        else if (strncmp(line, "pos_z=", 6) == 0) { snprintf(buf, sizeof(buf), "%s", line + 6); g_hero_z = atoi(buf); have_z = 1; }
    }
    fclose(f);
    g_hero_present = (have_x && have_y && have_z);
}

/* Real PyMoji volumetric entity rendering, added 2026-08-04 per
 * phymoji.md (this project's own real adoption plan). Loads a real
 * generated voxel model (pieces/registry/phymoji_assets/<entity_id>/
 * voxels.csv, produced by ops/pc_phymoji_gen.c - see that file's own
 * header comment for the full generation pipeline) as a flat list of
 * real (x,y,z,r,g,b) voxels - a brute-force per-voxel test at render
 * time is cheap enough at this count, GATED behind a real coarse
 * world-space bounding-box test (added 2026-08-04, see this file's own
 * hero-hit-test call site header comment - a real perf regression was
 * traced to this loop running unconditionally on every pixel before
 * that gate existed), so no dedicated mini-DDA is needed for models
 * this small (phymoji.md §4a's own "own real DDA" was the general-case
 * plan; this simpler brute-force approach is the correct, real
 * implementation for today's actual voxel counts, not a shortcut -
 * flag for revisiting only if a future asset's own real voxel count
 * grows enough to matter). Sized for TILE_N=32's own real worst case
 * (pc_phymoji_gen.c's own 2026-08-04 resolution bump, direct user
 * report "solid cube, no detail" - 8x8 was too low-res to show real
 * limb/gap silhouette detail): 32*32*8 = 8192 real max. */
#define MAX_PHYMOJI_VOXELS 8192
typedef struct {
    unsigned char lx, ly, lz;       /* local 0..7 grid coords */
    unsigned char r, g, b;
} PhymojiVoxel;

/* A walking person is parts, not a skin box and not a flat picture. Each part is its own run of voxels: feet, leg bones, pants, pelvis, spine, ribs, heart, arms, hands, skull, brain, eyes, hair. Clothes differ by name. */
static int brixel_put(PhymojiVoxel *v, int n, int max, int *mx, int *my, int *mz, int x, int y, int z, int r, int g, int b) {
    if (n >= max || x < 0 || y < 0 || z < 0 || x > 31 || y > 31 || z > 7) return n;
    v[n].lx = (unsigned char)x; v[n].ly = (unsigned char)y; v[n].lz = (unsigned char)z;
    v[n].r = (unsigned char)r; v[n].g = (unsigned char)g; v[n].b = (unsigned char)b;
    if (x > *mx) *mx = x; if (y > *my) *my = y; if (z > *mz) *mz = z;
    return n + 1;
}
static int brixel_box(PhymojiVoxel *v, int n, int max, int *mx, int *my, int *mz, int x0, int y0, int z0, int x1, int y1, int z1, int r, int g, int b) {
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) for (int z = z0; z <= z1; z++)
        n = brixel_put(v, n, max, mx, my, mz, x, y, z, r, g, b);
    return n;
}
static int build_brixel_person(const char *name, PhymojiVoxel *v, int max, int *mx, int *my, int *mz) {
    int jr = 36, jg = 48, jb = 72, hr = 28, hg = 22, hb = 18, pr = 42, pg = 58, pb = 86, skin = 214, sg = 166, sb = 130;
    if (!strcmp(name, "nico")) { jr = 36; jg = 96; jb = 52; }
    else if (!strcmp(name, "lucia")) { jr = 160; jg = 42; jb = 44; hr = 20; hg = 16; hb = 14; }
    else if (!strcmp(name, "vic")) { jr = 48; jg = 48; jb = 54; hr = 36; hg = 36; hb = 40; }
    else if (!strcmp(name, "rio")) { jr = 214; jg = 214; jb = 208; hr = 214; hg = 176; hb = 90; pr = 214; pg = 166; pb = 130; }
    else if (!strcmp(name, "tess")) { jr = 210; jg = 168; jb = 40; }
    else if (!strcmp(name, "kane")) { jr = 110; jg = 72; jb = 40; hr = 40; hg = 32; hb = 24; }
    else if (strcmp(name, "voss")) return 0;
    *mx = *my = *mz = 0;
    int n = 0;
    n = brixel_box(v, n, max, mx, my, mz, 4, 0, 2, 6, 1, 5, 24, 24, 26);          /* left shoe */
    n = brixel_box(v, n, max, mx, my, mz, 9, 0, 2, 11, 1, 5, 24, 24, 26);         /* right shoe */
    n = brixel_box(v, n, max, mx, my, mz, 5, 2, 3, 6, 11, 4, pr, pg, pb);         /* left leg */
    n = brixel_box(v, n, max, mx, my, mz, 9, 2, 3, 10, 11, 4, pr, pg, pb);        /* right leg */
    n = brixel_box(v, n, max, mx, my, mz, 5, 2, 3, 5, 11, 3, 230, 220, 190);      /* left bone */
    n = brixel_box(v, n, max, mx, my, mz, 10, 2, 3, 10, 11, 3, 230, 220, 190);    /* right bone */
    n = brixel_box(v, n, max, mx, my, mz, 4, 12, 2, 11, 15, 5, jr, jg, jb);       /* pelvis */
    n = brixel_box(v, n, max, mx, my, mz, 7, 12, 3, 8, 23, 4, 230, 220, 190);     /* spine */
    n = brixel_box(v, n, max, mx, my, mz, 5, 16, 2, 10, 23, 5, jr, jg, jb);       /* torso */
    n = brixel_box(v, n, max, mx, my, mz, 5, 17, 2, 10, 20, 2, 236, 228, 210);    /* ribs, front */
    n = brixel_box(v, n, max, mx, my, mz, 7, 18, 3, 8, 19, 4, 160, 32, 40);       /* heart */
    n = brixel_box(v, n, max, mx, my, mz, 1, 16, 3, 3, 22, 4, jr, jg, jb);        /* left arm */
    n = brixel_box(v, n, max, mx, my, mz, 12, 16, 3, 14, 22, 4, jr, jg, jb);      /* right arm */
    n = brixel_box(v, n, max, mx, my, mz, 2, 16, 3, 2, 22, 3, 230, 220, 190);     /* left arm bone */
    n = brixel_box(v, n, max, mx, my, mz, 13, 16, 3, 13, 22, 3, 230, 220, 190);   /* right arm bone */
    n = brixel_box(v, n, max, mx, my, mz, 1, 14, 3, 3, 15, 4, skin, sg, sb);     /* left hand */
    n = brixel_box(v, n, max, mx, my, mz, 12, 14, 3, 14, 15, 4, skin, sg, sb);    /* right hand */
    n = brixel_box(v, n, max, mx, my, mz, 5, 24, 1, 10, 30, 6, skin, sg, sb);    /* skull */
    n = brixel_box(v, n, max, mx, my, mz, 6, 26, 2, 9, 28, 5, 210, 150, 160);     /* brain */
    n = brixel_box(v, n, max, mx, my, mz, 5, 28, 1, 6, 28, 1, 236, 232, 220);     /* left eye */
    n = brixel_box(v, n, max, mx, my, mz, 9, 28, 1, 10, 28, 1, 236, 232, 220);    /* right eye */
    n = brixel_box(v, n, max, mx, my, mz, 6, 28, 0, 6, 28, 0, 24, 28, 34);        /* pupils sit on the face */
    n = brixel_box(v, n, max, mx, my, mz, 9, 28, 0, 9, 28, 0, 24, 28, 34);
    n = brixel_box(v, n, max, mx, my, mz, 5, 29, 1, 10, 31, 6, hr, hg, hb);      /* hair */
    return n;
}

/* REAL FIX 2026-08-04, follow-up to the same-day generator fix (direct
 * user report: "phymoji is only showing 2 parallel sides, empty in the
 * middle"): pc_phymoji_gen.c no longer stretches a crop's own pixels
 * across a fixed 0..7 range (that stretch was the actual root cause of
 * the reported gap) - local coordinates are now the model's own REAL,
 * possibly-narrow extent (e.g. 0..1 for a 2-wide crop), not always
 * 0..7. This loader now also returns that REAL per-axis extent
 * (out_max_lx/ly/lz), so the renderer's own world-space scale (below,
 * test_phymoji_hit()) can map the model's TRUE size into its world
 * bounding box, instead of assuming a fixed 8-unit local grid that no
 * longer matches reality. */
static int load_phymoji_asset(const char *root, const char *entity_id,
                               PhymojiVoxel *out, int max_out,
                               int *out_max_lx, int *out_max_ly, int *out_max_lz) {
    char path[PATH_BUF];
    snprintf(path, sizeof(path), "%s/pieces/registry/phymoji_assets/%s/voxels.csv", root, entity_id);
    FILE *f = host_fopen(path, "r");
    if (!f) return 0;
    char line[MAX_LINE];
    int n = 0;
    int first = 1;
    int max_lx = 0, max_ly = 0, max_lz = 0;
    while (n < max_out && fgets(line, sizeof(line), f)) {
        if (first) { first = 0; if (strncmp(line, "x,y,z", 5) == 0) continue; } /* skip real header row */
        int x, y, z, r, g, b;
        if (sscanf(line, "%d,%d,%d,%d,%d,%d", &x, &y, &z, &r, &g, &b) == 6) {
            out[n].lx = (unsigned char)x; out[n].ly = (unsigned char)y; out[n].lz = (unsigned char)z;
            out[n].r = (unsigned char)r; out[n].g = (unsigned char)g; out[n].b = (unsigned char)b;
            if (x > max_lx) max_lx = x;
            if (y > max_ly) max_ly = y;
            if (z > max_lz) max_lz = z;
            n++;
        }
    }
    fclose(f);
    if (out_max_lx) *out_max_lx = max_lx;
    if (out_max_ly) *out_max_ly = max_ly;
    if (out_max_lz) *out_max_lz = max_lz;
    return n;
}

/* REAL PERFORMANCE FIX 2026-08-04, direct user report ("rendering
 * slows when trees come into view"): test_phymoji_hit() used to loop
 * every single voxel in a template on any pixel that hit the coarse
 * box - fine at the hero's own real ~1500-voxel scale, genuinely slow
 * once tree_small's own real crop grew to ~3400 voxels after the same-
 * day resolution bump (TILE_N 8->32). Real fix, a direct real
 * consequence of the generator's own "z is always normalized to a
 * fixed 0..7 range regardless of source resolution" property (PyMoji
 * §5.4, unaffected by TILE_N): group voxels into real (lx,ly) COLUMNS
 * (at most 8 z-layers each) ONCE per template load, then test ONE real
 * merged AABB per COLUMN instead of one per VOXEL - matches this same
 * file's own already-proven terrain empty-space-skip technique (mc-
 * speed-algos.md §3), same real principle applied to phymoji models. */
#define MAX_PHYMOJI_COLUMNS 2048
/* local (lx,ly) grid side for the column-DDA acceleration index below.
 * pc_phymoji_gen's TILE_N is 32, so local coords are 0..31. */
#define PHYMOJI_GRID_DIM 32
typedef struct {
    unsigned char lx, ly;
    unsigned char exists_mask; /* bit z set = voxel z present (z always 0..7) */
    unsigned char min_z, max_z; /* precomputed lowest/highest set bit of exists_mask */
    unsigned char cr[8], cg[8], cb[8];
} PhymojiColumn;

static int build_phymoji_columns(const PhymojiVoxel *voxels, int count, PhymojiColumn *cols, int max_cols) {
    int ncols = 0;
    for (int i = 0; i < count; i++) {
        const PhymojiVoxel *v = &voxels[i];
        int found = -1;
        for (int c = 0; c < ncols; c++) {
            if (cols[c].lx == v->lx && cols[c].ly == v->ly) { found = c; break; }
        }
        if (found < 0) {
            if (ncols >= max_cols) continue;
            found = ncols++;
            cols[found].lx = v->lx; cols[found].ly = v->ly;
            cols[found].exists_mask = 0;
        }
        int z = v->lz;
        if (z >= 0 && z < 8) {
            cols[found].exists_mask = (unsigned char)(cols[found].exists_mask | (1 << z));
            cols[found].cr[z] = v->r; cols[found].cg[z] = v->g; cols[found].cb[z] = v->b;
        }
    }
    for (int c = 0; c < ncols; c++) {
        int mn = 0, mx = 7;
        while (mn < 8 && !(cols[c].exists_mask & (1 << mn))) mn++;
        while (mx > 0 && !(cols[c].exists_mask & (1 << mx))) mx--;
        cols[c].min_z = (unsigned char)mn; cols[c].max_z = (unsigned char)mx;
    }
    return ncols;
}

/* (lx,ly) -> column index, or -1. Lets test_phymoji_hit() walk the
 * model with a 2D Amanatides-Woo DDA (front-to-back, stop at first
 * hit) instead of slab-testing EVERY column per pixel - the tree
 * (~425 cols after TILE_N 8->32) was ~30% of the whole 3D frame,
 * profiled 2026-09-09. Same DDA structure as this file's own board
 * traversal. */
static void build_phymoji_col_grid(const PhymojiColumn *cols, int count, short *grid) {
    for (int i = 0; i < PHYMOJI_GRID_DIM * PHYMOJI_GRID_DIM; i++) grid[i] = -1;
    for (int c = 0; c < count; c++) {
        if (cols[c].lx < PHYMOJI_GRID_DIM && cols[c].ly < PHYMOJI_GRID_DIM)
            grid[(int)cols[c].ly * PHYMOJI_GRID_DIM + (int)cols[c].lx] = (short)c;
    }
}

/* Real per-world-instance destructible state (phymoji.md §3's own
 * resolved decision: template stays read-only/shared, each PLACED
 * instance gets its own real mutable record - "<owner piece dir>/
 * phymoji_removed.txt", one "x,y,z" line per real destroyed local
 * voxel coordinate, matching voxels.csv's own coordinate system
 * directly - simpler and more robust than tracking a generation-
 * order-dependent linear index). Filters the already-loaded voxel
 * array in place, returns the real remaining count. Nothing writes
 * this file yet (real mining/pc_break_block integration is later
 * work, civ-vs-piece.md §6 item 6, phymoji.md §5 step 6) - reading an
 * absent file is a real, graceful no-op (every voxel survives). */
static int apply_phymoji_removed(const char *root, const char *owner_rel_path,
                                  PhymojiVoxel *arr, int count) {
    char path[PATH_BUF];
    snprintf(path, sizeof(path), "%s/pieces/%s/phymoji_removed.txt", root, owner_rel_path);
    FILE *f = host_fopen(path, "r");
    if (!f) return count;
    char line[MAX_LINE];
    while (fgets(line, sizeof(line), f)) {
        int rx, ry, rz;
        if (sscanf(line, "%d,%d,%d", &rx, &ry, &rz) != 3) continue;
        for (int i = 0; i < count; i++) {
            if (arr[i].lx == rx && arr[i].ly == ry && arr[i].lz == rz) {
                arr[i] = arr[count - 1];
                count--;
                i--;
                break;
            }
        }
    }
    fclose(f);
    return count;
}

/* Real per-pixel phymoji hit test - transforms the world-space ray
 * into the model's own LOCAL coordinate frame (translate by the world
 * bounding box's own origin, scale by the model's own REAL per-axis
 * extent / world_size - PER AXIS, not a shared constant, since a real
 * cropped model is rarely a perfect cube, see load_phymoji_asset()'s
 * own header comment on this same 2026-08-04 fix), then tests each
 * real remaining voxel via the SAME ray_aabb_hit_3d() primitive every
 * other hit test in this file already uses. Real math note: applying
 * the SAME per-axis scale to both the origin offset and the direction
 * keeps local_t EXACTLY EQUAL to world_t for any real intersection
 * point (each axis's own slab test only cares about that axis's own
 * consistent scale, not a shared one across axes) - no separate
 * conversion needed, the value ray_aabb_hit_3d returns can be compared
 * against best_t directly. */
static int test_phymoji_hit(double ox, double oy, double oz, double dirx, double diry, double dirz,
                             double wx0, double wy0, double wz0,
                             double world_size_x, double world_size_y, double world_size_z,
                             int max_lx, int max_ly, int max_lz,
                             const PhymojiColumn *cols, int col_count,
                             const short *col_grid,
                             double *out_t, int *out_face,
                             unsigned char *out_r, unsigned char *out_g, unsigned char *out_b) {
    (void)col_count;
    double scale_x = (double)(max_lx + 1) / world_size_x;
    double scale_y = (double)(max_ly + 1) / world_size_y;
    double scale_z = (double)(max_lz + 1) / world_size_z;
    double lox = (ox - wx0) * scale_x, loy = (oy - wy0) * scale_y, loz = (oz - wz0) * scale_z;
    double ldx = dirx * scale_x, ldy = diry * scale_y, ldz = dirz * scale_z;

    double best_local_t = 1e18;
    int best_face = -1, best_col = -1;

    /* Clip the ray to the model's local AABB (0..max_l+1 per axis), then
     * walk the (lx,ly) column grid with a 2D Amanatides-Woo DDA -
     * front-to-back, stop once the next cell boundary is past the best
     * hit. Same structure as this file's board DDA. Replaces the old
     * "slab-test EVERY column, keep the min" loop (up to ~425 double
     * ray/AABB tests per covered pixel for a TILE_N=32 tree). */
    double ent_t = 0.0, ext_t = 1e18;
    {
        double tmin = 0.0, tmax = 1e18;
        double axo[3] = { lox, loy, loz }, axd[3] = { ldx, ldy, ldz };
        double axhi[3] = { (double)(max_lx + 1), (double)(max_ly + 1), (double)(max_lz + 1) };
        for (int ax = 0; ax < 3; ax++) {
            if (fabs(axd[ax]) < 1e-12) { if (axo[ax] < 0.0 || axo[ax] > axhi[ax]) return 0; continue; }
            double t0 = (0.0 - axo[ax]) / axd[ax], t1 = (axhi[ax] - axo[ax]) / axd[ax];
            if (t0 > t1) { double tt = t0; t0 = t1; t1 = tt; }
            if (t0 > tmin) tmin = t0;
            if (t1 < tmax) tmax = t1;
            if (tmin > tmax) return 0;
        }
        if (tmax < 0.0) return 0;
        ent_t = tmin < 0.0 ? 0.0 : tmin;
        ext_t = tmax;
    }

    double sx = lox + ldx * ent_t, sy = loy + ldy * ent_t;
    int cx = (int)floor(sx), cy = (int)floor(sy);
    if (cx < 0) cx = 0; else if (cx > max_lx) cx = max_lx;
    if (cy < 0) cy = 0; else if (cy > max_ly) cy = max_ly;
    int step_x = (ldx > 1e-12) ? 1 : (ldx < -1e-12 ? -1 : 0);
    int step_y = (ldy > 1e-12) ? 1 : (ldy < -1e-12 ? -1 : 0);
    double tdx = (fabs(ldx) > 1e-12) ? fabs(1.0 / ldx) : 1e18;
    double tdy = (fabs(ldy) > 1e-12) ? fabs(1.0 / ldy) : 1e18;
    double tmx = (step_x > 0) ? ent_t + ((cx + 1) - sx) / ldx
               : (step_x < 0 ? ent_t + (cx - sx) / ldx : 1e18);
    double tmy = (step_y > 0) ? ent_t + ((cy + 1) - sy) / ldy
               : (step_y < 0 ? ent_t + (cy - sy) / ldy : 1e18);

    int guard = max_lx + max_ly + 4;
    for (int s = 0; s <= guard; s++) {
        if (cx >= 0 && cx <= max_lx && cy >= 0 && cy <= max_ly &&
            cx < PHYMOJI_GRID_DIM && cy < PHYMOJI_GRID_DIM) {
            short ci = col_grid[cy * PHYMOJI_GRID_DIM + cx];
            if (ci >= 0 && cols[ci].exists_mask) {
                double t; int face;
                if (ray_aabb_hit_3d(lox, loy, loz, ldx, ldy, ldz,
                                     (double)cols[ci].lx, (double)cols[ci].lx + 1.0,
                                     (double)cols[ci].ly, (double)cols[ci].ly + 1.0,
                                     (double)cols[ci].min_z, (double)cols[ci].max_z + 1.0,
                                     &t, &face) && t < best_local_t) {
                    best_local_t = t; best_face = face; best_col = ci;
                }
            }
        }
        double next_t = (tmx < tmy) ? tmx : tmy;
        if (best_col >= 0 && next_t > best_local_t) break;
        if (next_t > ext_t) break;
        if (tmx < tmy) { cx += step_x; tmx += tdx; }
        else           { cy += step_y; tmy += tdy; }
    }
    if (best_col < 0) return 0;
    /* Real exact z within the merged column - recover it from the
     * local hit point itself (same coordinate frame the column AABB
     * test above already used), clamp/search to the nearest real
     * SURVIVING z bit (only ever needed once real per-voxel mining
     * exists - today's exists_mask is always contiguous, so this is a
     * real, honest safety net, not dead code). */
    double hit_loz = loz + ldz * best_local_t;
    int z = (int)hit_loz;
    if (z < 0) z = 0;
    if (z > 7) z = 7;
    if (!(cols[best_col].exists_mask & (1 << z))) {
        int lo = z, hi = z;
        while (lo >= 0 || hi <= 7) {
            if (lo >= 0 && (cols[best_col].exists_mask & (1 << lo))) { z = lo; break; }
            if (hi <= 7 && (cols[best_col].exists_mask & (1 << hi))) { z = hi; break; }
            lo--; hi++;
        }
    }
    *out_t = best_local_t; /* real: local_t == world_t, per this function's own header note */
    *out_face = best_face;
    *out_r = cols[best_col].cr[z]; *out_g = cols[best_col].cg[z]; *out_b = cols[best_col].cb[z];
    return 1;
}

/* Real generic WORLD-PLACED phymoji entities (phymoji.md §4b/§5's own
 * resolved decision, "switch trees to real entities now" - direct
 * instruction). Reads pieces/world_01/phymoji_entities.txt, one real
 * "entity_id,x,y,z" line per placed object (pc_generate_chunk.c's own
 * writer, currently the 4 fixed debug-map trees). Each unique
 * entity_id's own voxels.csv is loaded ONCE and cached/reused across
 * every placed instance sharing that template - matches this file's
 * own g_entities[]/voxel-cache precedent just below (one real load,
 * many real placements), not a per-instance reload. */
#define MAX_PHYMOJI_ENTITIES 40
#define MAX_PHYMOJI_TEMPLATES 24
typedef struct {
    char entity_id[64];
    int x, y, z;
    int template_idx;
} PhymojiWorldEntity;
typedef struct {
    char entity_id[64];
    PhymojiVoxel voxels[MAX_PHYMOJI_VOXELS];
    int count;
    int max_lx, max_ly, max_lz;
    PhymojiColumn columns[MAX_PHYMOJI_COLUMNS];
    int column_count;
    short col_grid[PHYMOJI_GRID_DIM * PHYMOJI_GRID_DIM]; /* (ly*DIM+lx) -> column idx, -1 empty */
} PhymojiTemplate;

static PhymojiTemplate g_phymoji_templates[MAX_PHYMOJI_TEMPLATES];
static int g_phymoji_template_count = 0;
static PhymojiWorldEntity g_phymoji_world_entities[MAX_PHYMOJI_ENTITIES];
static int g_phymoji_world_entity_count = 0;

static int get_or_load_phymoji_template(const char *root, const char *entity_id) {
    for (int i = 0; i < g_phymoji_template_count; i++) {
        if (strcmp(g_phymoji_templates[i].entity_id, entity_id) == 0) return i;
    }
    if (g_phymoji_template_count >= MAX_PHYMOJI_TEMPLATES) return -1;
    PhymojiTemplate *t = &g_phymoji_templates[g_phymoji_template_count];
    snprintf(t->entity_id, sizeof(t->entity_id), "%s", entity_id);
    t->count = load_phymoji_asset(root, entity_id, t->voxels, MAX_PHYMOJI_VOXELS,
                                    &t->max_lx, &t->max_ly, &t->max_lz);
    if (t->count <= 0) return -1;
    t->column_count = build_phymoji_columns(t->voxels, t->count, t->columns, MAX_PHYMOJI_COLUMNS);
    build_phymoji_col_grid(t->columns, t->column_count, t->col_grid);
    return g_phymoji_template_count++;
}

static void load_phymoji_world_entities_file(const char *root, const char *rel_path) {
    char path[PATH_BUF];
    snprintf(path, sizeof(path), "%s/%s", root, rel_path);
    FILE *f = host_fopen(path, "r");
    if (!f) return;
    char line[MAX_LINE];
    while (g_phymoji_world_entity_count < MAX_PHYMOJI_ENTITIES && fgets(line, sizeof(line), f)) {
        char entity_id[64];
        int x, y, z;
        if (sscanf(line, "%63[^,],%d,%d,%d", entity_id, &x, &y, &z) != 4) continue;
        int tpl = get_or_load_phymoji_template(root, entity_id);
        if (tpl < 0) continue;
        PhymojiWorldEntity *e = &g_phymoji_world_entities[g_phymoji_world_entity_count++];
        snprintf(e->entity_id, sizeof(e->entity_id), "%s", entity_id);
        e->x = x; e->y = y; e->z = z; e->template_idx = tpl;
    }
    fclose(f);
}

/* Reads BOTH real positioned-entity files: phymoji_entities.txt (real
 * static decoration - trees) and animals.txt (real MOVABLE entities -
 * chicken, direct instruction 2026-08-04 "give the chicken the master-
 * ledger AI ... just to walk randomly" - pc_generate_chunk.c's own
 * header comment on animals.txt explains the real static/mutable
 * split). Same "entity_id,x,y,z" line format for both, so one shared
 * loader covers both real files - a host with neither (or only one)
 * is a real, graceful no-op per file. */
static void place_page_phymoji(const char *root, const char *id, int z) {
    int xs[16], ys[16];
    int n = page_named_cells(house_root, id, xs, ys, 16);
    for (int i = 0; i < n && g_phymoji_world_entity_count < MAX_PHYMOJI_ENTITIES; i++) {
        int tpl = get_or_load_phymoji_template(root, id);
        if (tpl < 0) return;
        PhymojiWorldEntity *e = &g_phymoji_world_entities[g_phymoji_world_entity_count++];
        snprintf(e->entity_id, sizeof(e->entity_id), "%s", id);
        e->x = xs[i]; e->y = ys[i]; e->z = z; e->template_idx = tpl;
    }
}

/* sprite.csv stood up: 8x8 of the pal picture, two voxels thick. */
static int load_sprite_template(const char *fullpath, const char *id) {
    for (int i = 0; i < g_phymoji_template_count; i++)
        if (strcmp(g_phymoji_templates[i].entity_id, id) == 0) return i;
    if (g_phymoji_template_count >= MAX_PHYMOJI_TEMPLATES) return -1;
    FILE *f = host_fopen(fullpath, "r");
    if (!f) return -1;
    PhymojiTemplate *t = &g_phymoji_templates[g_phymoji_template_count];
    memset(t, 0, sizeof(*t));
    snprintf(t->entity_id, sizeof(t->entity_id), "%s", id);
    int res = 64, data = 0, i = 0;
    if (res < 8) res = 8;
    char line[128];
    while (t->count < MAX_PHYMOJI_VOXELS && fgets(line, sizeof(line), f)) {
        if (line[0] == '#') {
            int r = 0;
            if (sscanf(line, "# resolution=%d", &r) == 1 && r > 0) res = r;
            continue;
        }
        if (!data) { if (strncmp(line, "r,g,b", 5) == 0) data = 1; continue; }
        int r, g, b, a;
        if (sscanf(line, "%d,%d,%d,%d", &r, &g, &b, &a) != 4) continue;
        int x = i % res, y = i / res;
        i++;
        if (y >= res) break;
        if (a < 16) continue;
        if (res < 8) res = 8;
        if ((x % (res / 8)) != 0 || (y % (res / 8)) != 0) continue;
        int sx = x * 8 / res; if (sx > 7) sx = 7;
        int sy = y * 8 / res; if (sy > 7) sy = 7;
        /* One voxel tall: the picture lies flat, ly is height and stays 0. */
        PhymojiVoxel *v = &t->voxels[t->count++];
        v->lx = (unsigned char)sx;
        v->ly = 0;
        v->lz = (unsigned char)sy;
        v->r = (unsigned char)r; v->g = (unsigned char)g; v->b = (unsigned char)b;
        if (sx > t->max_lx) t->max_lx = sx;
        if (sy > t->max_lz) t->max_lz = sy;
    }
    fclose(f);
    if (t->count <= 0) return -1;
    t->column_count = build_phymoji_columns(t->voxels, t->count, t->columns, MAX_PHYMOJI_COLUMNS);
    build_phymoji_col_grid(t->columns, t->column_count, t->col_grid);
    return g_phymoji_template_count++;
}

static void place_desk_sprites(int z) {
    char pdl[PATH_BUF];
    if (page_bound_pdl(house_root, pdl, sizeof(pdl)) != 1) return;
    FILE *f = host_fopen(pdl, "r");
    if (!f) return;
    char line[MAX_LINE];
    while (g_phymoji_world_entity_count < MAX_PHYMOJI_ENTITIES && fgets(line, sizeof(line), f)) {
        if (strncmp(line, "DESK", 4) != 0) continue;
        char *fld[8];
        int nf = 0;
        char *p = line;
        while (nf < 8 && (p = strchr(p, '|'))) { p++; fld[nf++] = p; }
        if (nf < 6) continue;
        for (int i = 0; i < nf; i++) {
            char *bar = strchr(fld[i], '|');
            if (bar) *bar = '\0';
            page_field_trim(fld[i]);
        }
        if (!strcmp(fld[0], "hero_01") || !strcmp(fld[0], "tree_small") || !strcmp(fld[0], "chicken")
            || !strcmp(fld[0], "xelector_01") || !strcmp(fld[0], "camera_01"))
            continue;
        int cx = atoi(fld[4]), cy = atoi(fld[5]);
        int px = atoi(fld[2]), py = atoi(fld[3]);
        if (cx == 0 && cy == 0 && (px >= 40 || py >= 40 || px <= -40 || py <= -40)) {
            cx = px / 80; cy = py / 80;
        }
        char full[PATH_BUF];
        snprintf(full, sizeof(full), "%s/%s/sprite.csv", house_root, fld[1]);
        int tpl = load_sprite_template(full, fld[0]);
        if (tpl < 0) continue;
        PhymojiWorldEntity *e = &g_phymoji_world_entities[g_phymoji_world_entity_count++];
        snprintf(e->entity_id, sizeof(e->entity_id), "%s", fld[0]);
        e->x = cx; e->y = cy; e->z = z; e->template_idx = tpl;
    }
    fclose(f);
}

/* A desk page owns the list. No tree_small or chicken row means those
 * shapes leave. The private txt files are only the piececraft map. */
static void load_phymoji_world_entities(const char *root) {
    g_phymoji_world_entity_count = 0;
    char bound[PATH_BUF];
    int xs[16], ys[16];
    /* Owner 2026-10-05: pressing z/x moved every entity on screen. This used the LIVE current_z (the level
     * the xelector is viewing, which z/x change) as the entities' own level, so the whole set was re-placed on
     * whatever level the cursor was on and rode along with it. Entities stay on the ground level instead:
     * default_current_z() is the stable "where the world's ground is" (one below the hero's own z), not the
     * viewed slice. (Still follows the hero if the hero itself changes level; a per-entity z belongs in the
     * page row and is the real fix - see 18.pc-hq/IN-GAME-LAYOUTS-PLAN.md part 3 note.) */
    int desk_page = house_root[0] && page_bound_pdl(house_root, bound, sizeof(bound)) == 1;
    /* A desk page is ONE floor layer (index 0), so its entities stand on top of it (z = 1). default_current_z() is the chunk
     * world's ground (hero pos_z - 1 = 16): used for a desk page it left every entity 16 voxels above the floor. */
    int z = desk_page ? 1 : default_current_z(root);
    if (!desk_page && page_named_cells(house_root, "tree_small", xs, ys, 16) > 0)
        place_page_phymoji(root, "tree_small", z);
    else if (!desk_page)
        load_phymoji_world_entities_file(root, "pieces/world_01/phymoji_entities.txt");
    if (!desk_page && page_named_cells(house_root, "chicken", xs, ys, 16) > 0)
        place_page_phymoji(root, "chicken", z);
    else if (!desk_page)
        load_phymoji_world_entities_file(root, "pieces/world_01/animals.txt");
    if (desk_page) place_desk_sprites(z);
}

/* fwd - real definition ~line 1532 (Windows-safe atomic rename) */
static void write_file_atomic(const char *path, const void *data, size_t len);

/* MILESTONE D (PCHQ-ENTITY-MENU-AND-TASKBAR-DESIGN.md) - publish what
 * the on-screen selector is currently pointing at, once per frame, so
 * pc_menu_input.c (right-click / Shift -> entity context menu) and the
 * future 7.edit rectangle selector share ONE "what's under the cursor"
 * primitive instead of each re-deriving it. Pure read of already-loaded
 * state - no raycast, no perf cost. Keyboard/selector-driven for now;
 * a real click ray can overwrite the same file later.
 *
 *   pieces/display/pick.txt   (key=value, atomic)
 *     sel_x= sel_y= sel_z=     the targeted cell
 *     kind=  hero | tree | chicken | entity | voxel | air
 *     id=    hero_01 | <entity_id> | <hex>        ("" if none)
 *     template=  <phymoji entity_id>              ("" if none)
 *     glyph= <char>   asset_hex= <hex>            (kind=voxel only)
 */
static void write_pick_txt(const char *root,
                           char board3d[MAX_VOXEL_Z][MAX_BOARD_DIM][MAX_BOARD_DIM],
                           int board_w, int board_h, int z_count,
                           int sx, int sy, int sz) {
    const char *kind = "air";
    const char *id = "";
    const char *tmpl = "";
    char glyph_buf[2] = "";
    const char *asset_hex = "";

    if (g_hero_present && g_hero_x == sx && g_hero_y == sy && g_hero_z == sz) {
        kind = "hero";
        id = "hero_01";
    }
    if (!id[0]) {
        for (int i = 0; i < g_phymoji_world_entity_count; i++) {
            PhymojiWorldEntity *e = &g_phymoji_world_entities[i];
            if (e->x != sx || e->y != sy || e->z != sz) continue;
            id = e->entity_id;
            tmpl = e->entity_id;
            kind = (strstr(e->entity_id, "chicken")) ? "chicken"
                 : (strstr(e->entity_id, "tree"))    ? "tree"
                 : "entity";
            break;
        }
    }
    if (!id[0]) {
        for (int i = 0; i < g_entity_count; i++) {
            if (g_entities[i].pos_x == sx && g_entities[i].pos_y == sy) {
                kind = "entity";
                id = g_entities[i].hex;
                break;
            }
        }
    }
    if (!id[0] && sx >= 0 && sx < board_w && sy >= 0 && sy < board_h &&
        sz >= 0 && sz < z_count) {
        char g = board3d[sz][sy][sx];
        if (!voxel_is_air(g)) {
            kind = "voxel";
            glyph_buf[0] = g;
            const TerrainLegendEntry *le = terrain_legend_lookup(g);
            if (le && le->asset_hex[0]) asset_hex = le->asset_hex;
        }
    }

    char buf[512];
    int n = snprintf(buf, sizeof(buf),
        "sel_x=%d\nsel_y=%d\nsel_z=%d\nkind=%s\nid=%s\ntemplate=%s\nglyph=%s\nasset_hex=%s\n",
        sx, sy, sz, kind, id, tmpl, glyph_buf, asset_hex);
    if (n > 0) {
        char path[PATH_BUF];
        snprintf(path, sizeof(path), "%s/pieces/display/pick.txt", root);
        write_file_atomic(path, buf, (size_t)n);
    }
}

/* --- real voxel texture cache, ported from mutaclysm's own
 * get_voxel8_cached()/sample_voxel8_pixel() (ops/compose_rgb_frame.c) -
 * sized for 256 entries (16x16) since this project's own real assets
 * are 16-res (chtpm_rgb_render's on-demand generator's own default),
 * not mutaclysm's 8x8 - the loader is resolution-agnostic (reads
 * "# resolution=%d" from the file itself), naming kept as "voxel8" to
 * match mutaclysm's own function names for citation traceability. */
#define MAX_VOXEL_CACHE 16
#define MAX_VOXEL_PIXELS 256
typedef struct {
    char path[PATH_BUF];
    int resolution;
    int count;
    unsigned char pixels[MAX_VOXEL_PIXELS][4];
    int loaded;
    /* Real opaque bounding box within the texture grid (col/row units,
     * [bbox_u0,bbox_u1)/[bbox_v0,bbox_v1)) - computed ONCE per asset
     * when first loaded, cached alongside the pixel data. Used to crop
     * out the transparent padding around a small emoji icon so it can
     * be stretched to fill an entity's own front/back face completely -
     * direct user correction: "we aren't supposed to render the blank
     * space around the emoji." Also backs edge_color() below (§ real
     * side/top color derived from the actual art, not an arbitrary
     * pick). */
    int bbox_u0, bbox_v0, bbox_u1, bbox_v1;
    unsigned char edge_r, edge_g, edge_b;
} Voxel8Cache;
static Voxel8Cache g_voxel8_cache[MAX_VOXEL_CACHE];
static int g_voxel8_cache_count = 0;

static void compute_bbox_and_edge_color(Voxel8Cache *c) {
    int res = c->resolution;
    int u0 = res, v0 = res, u1 = -1, v1 = -1;
    for (int row = 0; row < res; row++) {
        for (int col = 0; col < res; col++) {
            int idx = row * res + col;
            if (idx >= c->count) continue;
            if (c->pixels[idx][3] > 10) {
                if (col < u0) u0 = col;
                if (col > u1) u1 = col;
                if (row < v0) v0 = row;
                if (row > v1) v1 = row;
            }
        }
    }
    if (u1 < u0) { /* fully transparent asset - degenerate, use whole grid */
        u0 = 0; v0 = 0; u1 = res - 1; v1 = res - 1;
    }
    c->bbox_u0 = u0; c->bbox_v0 = v0; c->bbox_u1 = u1 + 1; c->bbox_v1 = v1 + 1;

    /* Real "edge color" - average of the opaque pixels lying exactly on
     * the bounding box's own perimeter (its actual outline/silhouette
     * color), not the whole image's average (which would be dominated
     * by interior detail/shading, less representative as a flat side
     * tone). Falls back to a mid-gray if the perimeter is somehow
     * fully transparent (shouldn't happen given the bbox is opaque-
     * derived, but stay safe). */
    long sr = 0, sg = 0, sb = 0, n = 0;
    for (int row = v0; row <= v1; row++) {
        for (int col = u0; col <= u1; col++) {
            int on_edge = (row == v0 || row == v1 || col == u0 || col == u1);
            if (!on_edge) continue;
            int idx = row * res + col;
            if (idx >= c->count || c->pixels[idx][3] <= 10) continue;
            sr += c->pixels[idx][0]; sg += c->pixels[idx][1]; sb += c->pixels[idx][2];
            n++;
        }
    }
    if (n > 0) {
        c->edge_r = (unsigned char)(sr / n);
        c->edge_g = (unsigned char)(sg / n);
        c->edge_b = (unsigned char)(sb / n);
    } else {
        c->edge_r = c->edge_g = c->edge_b = 120;
    }
}

static Voxel8Cache *get_voxel8_cached(const char *path) {
    for (int i = 0; i < g_voxel8_cache_count; i++) {
        if (strcmp(g_voxel8_cache[i].path, path) == 0) return &g_voxel8_cache[i];
    }
    if (g_voxel8_cache_count >= MAX_VOXEL_CACHE) return NULL;
    Voxel8Cache *c = &g_voxel8_cache[g_voxel8_cache_count++];
    snprintf(c->path, sizeof(c->path), "%s", path);
    c->count = 0; c->resolution = 0; c->loaded = 0;
    FILE *f = host_fopen(path, "r");
    if (!f) return c; /* cached as "not loaded" so we don't retry every hit */
    char line[MAX_LINE];
    while (fgets(line, sizeof(line), f) && c->count < MAX_VOXEL_PIXELS) {
        int r, g, b, a;
        if (line[0] == '#') { sscanf(line, "# resolution=%d", &c->resolution); continue; }
        if (sscanf(line, "%d,%d,%d,%d", &r, &g, &b, &a) == 4) {
            c->pixels[c->count][0] = (unsigned char)r;
            c->pixels[c->count][1] = (unsigned char)g;
            c->pixels[c->count][2] = (unsigned char)b;
            c->pixels[c->count][3] = (unsigned char)a;
            c->count++;
        }
    }
    fclose(f);
    if (c->resolution <= 0) for (c->resolution = 1; c->resolution * c->resolution < c->count; c->resolution++) {}
    c->loaded = (c->resolution > 0 && c->count > 0);
    if (c->loaded) compute_bbox_and_edge_color(c);
    return c;
}

/* Real, "clearly and stretched" entity front/back texturing - direct
 * user instruction. Remaps the incoming [0,1] face UV into the
 * texture's own OPAQUE bounding box only (see compute_bbox_and_edge_
 * color() above), so the actual emoji art fills the WHOLE face with no
 * blank transparent margin around it, instead of a small icon floating
 * in a mostly-empty tile. */
static int sample_voxel8_cropped(const char *path, double u, double v, unsigned char out_rgb[3]) {
    Voxel8Cache *c = get_voxel8_cached(path);
    if (!c || !c->loaded) return 0;
    if (u < 0.0) u = 0.0;
    if (u > 0.999999) u = 0.999999;
    if (v < 0.0) v = 0.0;
    if (v > 0.999999) v = 0.999999;
    int bw = c->bbox_u1 - c->bbox_u0;
    int bh = c->bbox_v1 - c->bbox_v0;
    if (bw <= 0 || bh <= 0) return 0;
    int col = c->bbox_u0 + (int)(u * bw);
    int row = c->bbox_v0 + (int)(v * bh);
    if (col >= c->bbox_u1) col = c->bbox_u1 - 1;
    if (row >= c->bbox_v1) row = c->bbox_v1 - 1;
    int idx = row * c->resolution + col;
    if (idx < 0 || idx >= c->count) return 0;
    if (c->pixels[idx][3] <= 10) return 0; /* still-transparent pixel inside the bbox (a real gap in the art) - caller falls back */
    out_rgb[0] = c->pixels[idx][0];
    out_rgb[1] = c->pixels[idx][1];
    out_rgb[2] = c->pixels[idx][2];
    return 1;
}

/* Real edge color for an asset, per direct user instruction ("tops and
 * sides are the side colors of the emoji" - confirmed via direct
 * follow-up: colors sampled from the emoji's own edge/border pixels,
 * not an arbitrary or team-tinted pick). */
static int get_edge_color(const char *path, unsigned char out_rgb[3]) {
    Voxel8Cache *c = get_voxel8_cached(path);
    if (!c || !c->loaded) return 0;
    out_rgb[0] = c->edge_r; out_rgb[1] = c->edge_g; out_rgb[2] = c->edge_b;
    return 1;
}

/* Real team-number marker, per direct instruction ("a colored number,
 * letter or w/e signifies that team, to be changed later, a number is
 * fine for now 1 or 2"). Reuses this project's own real ASCII bitmap
 * font (pieces/registry/fonts/ascii/<ascii-code>/glyph.txt, 8x16 '#'/'.'
 * pixel grid, already on disk, already used elsewhere in the shared
 * engine - no new asset generation needed) as a mask, blended in a
 * team color on top of whatever base color the caller already picked. */
#define GLYPH_PX_W 8
#define GLYPH_PX_H 16
static int g_glyph_1[GLYPH_PX_H][GLYPH_PX_W];
static int g_glyph_2[GLYPH_PX_H][GLYPH_PX_W];
static int g_glyphs_loaded = 0;

static void load_one_digit_glyph(const char *root, int ascii_code, int out[GLYPH_PX_H][GLYPH_PX_W]) {
    char path[PATH_BUF];
    snprintf(path, sizeof(path), "%s/pieces/registry/fonts/ascii/%d/glyph.txt", root, ascii_code);
    FILE *f = host_fopen(path, "r");
    if (!f) { memset(out, 0, sizeof(int) * GLYPH_PX_H * GLYPH_PX_W); return; }
    char line[64];
    for (int row = 0; row < GLYPH_PX_H; row++) {
        if (!fgets(line, sizeof(line), f)) { for (int c = 0; c < GLYPH_PX_W; c++) out[row][c] = 0; continue; }
        for (int c = 0; c < GLYPH_PX_W && line[c]; c++) out[row][c] = (line[c] == '#') ? 1 : 0;
    }
    fclose(f);
}

static void ensure_digit_glyphs_loaded(const char *root) {
    if (g_glyphs_loaded) return;
    load_one_digit_glyph(root, 49, g_glyph_1); /* ASCII '1' */
    load_one_digit_glyph(root, 50, g_glyph_2); /* ASCII '2' */
    g_glyphs_loaded = 1;
}

/* u,v in [0,1] over the TOP face; returns 1 if this pixel is part of
 * the digit's own real "on" pixels (caller should blend a team color
 * in), 0 otherwise (base color shows through unchanged). */
static int digit_mask(int owner_side, double u, double v) {
    int (*glyph)[GLYPH_PX_W] = (owner_side == 2) ? g_glyph_2 : g_glyph_1;
    int col = (int)(u * GLYPH_PX_W);
    int row = (int)(v * GLYPH_PX_H);
    if (col < 0) col = 0;
    if (col >= GLYPH_PX_W) col = GLYPH_PX_W - 1;
    if (row < 0) row = 0;
    if (row >= GLYPH_PX_H) row = GLYPH_PX_H - 1;
    return glyph[row][col];
}

/* --- ray/AABB slab test, ported verbatim from mutaclysm's own
 * ray_aabb_hit_3d() (ops/compose_rgb_frame.c:1067-1108, itself ported
 * from wraith_rgb_daemon.c's own ray_aabb_hit()). face: 0/1=-X/+X,
 * 2/3=-Y/+Y(3=top), 4/5=-Z/+Z. */
static int ray_aabb_hit_3d(double ox, double oy, double oz, double dx, double dy, double dz,
                            double bx0, double bx1, double by0, double by1, double bz0, double bz1,
                            double *out_t, int *out_face) {
    double tmin = -1e18, tmax = 1e18;
    int face = -1;

    if (fabs(dx) < 1e-12) {
        if (ox < bx0 || ox > bx1) return 0;
    } else {
        double t0 = (bx0 - ox) / dx, t1 = (bx1 - ox) / dx;
        int f0 = 0;
        if (t0 > t1) { double t = t0; t0 = t1; t1 = t; f0 = 1; }
        if (t0 > tmin) { tmin = t0; face = f0; }
        if (t1 < tmax) tmax = t1;
        if (tmin > tmax) return 0;
    }
    if (fabs(dy) < 1e-12) {
        if (oy < by0 || oy > by1) return 0;
    } else {
        double t0 = (by0 - oy) / dy, t1 = (by1 - oy) / dy;
        int f0 = 2;
        if (t0 > t1) { double t = t0; t0 = t1; t1 = t; f0 = 3; }
        if (t0 > tmin) { tmin = t0; face = f0; }
        if (t1 < tmax) tmax = t1;
        if (tmin > tmax) return 0;
    }
    if (fabs(dz) < 1e-12) {
        if (oz < bz0 || oz > bz1) return 0;
    } else {
        double t0 = (bz0 - oz) / dz, t1 = (bz1 - oz) / dz;
        int f0 = 4;
        if (t0 > t1) { double t = t0; t0 = t1; t1 = t; f0 = 5; }
        if (t0 > tmin) { tmin = t0; face = f0; }
        if (t1 < tmax) tmax = t1;
        if (tmin > tmax) return 0;
    }
    if (tmax < 0.0) return 0;
    if (tmin < 0.0) { tmin = 0.0; face = -1; }
    *out_t = tmin;
    if (out_face) *out_face = face;
    return 1;
}

/* --- hit point -> face UV, ported verbatim from mutaclysm's own
 * box_face_uv() (ops/compose_rgb_frame.c:1192-1202). */
static void box_face_uv(double wx, double wy, double wz,
                         double bx0, double bx1, double by0, double by1, double bz0, double bz1,
                         int face, double *u, double *v) {
    if (face == 2 || face == 3) {
        *u = (wx - bx0) / (bx1 - bx0);
        *v = (wz - bz0) / (bz1 - bz0);
    } else {
        *u = (face == 4 || face == 5) ? (wx - bx0) / (bx1 - bx0) : (wz - bz0) / (bz1 - bz0);
        *v = 1.0 - (wy - by0) / (by1 - by0);
    }
}

/* --- framebuffer ---
 * Sized to the board window's live canvas (g_fw x g_fh, set in main()
 * from #.desktop/pchq_board_view.txt) so the 3D view fills the window
 * instead of a fixed 640x480 letterboxed in a corner - direct
 * instruction 2026-09-09 ("open its view, show more of the 3D map, do
 * NOT stretch"). This is a genuinely larger native raymarch, capped at
 * FRAME_MAX_* for responsiveness. FB(x,y) -> that pixel's 4-byte RGBA. */
static int g_fw = FRAME_W, g_fh = FRAME_H;
/* adaptive resolution (mc-speed-algos.md §7): 1 = full res; >1 = a
 * mid-motion "coarse" frame - raymarch a 1/step grid and block-fill.
 * Set from pieces/display/.bv_render_lod (bv_dispatch writes it) x
 * motion_lod_step (host arrow_config.txt). step==1 is byte-for-byte
 * the old single-pixel path. */
static int g_lod_step = 1;
static unsigned char *g_fbuf = NULL;
#define FB(X,Y) (g_fbuf + ((size_t)(Y) * (size_t)g_fw + (size_t)(X)) * 4)

/* ===== HUD: engine-drawn text/minimap overlay (BV-HUD-TEXT-OVERLAY-AND-
 * MINIMAP.md). Milestone A: generic ascii text blitter reusing the SAME
 * on-disk 8x16 font as the team-digit mask above
 * (pieces/registry/fonts/ascii/<code>/glyph.txt) - no new asset. Painted
 * straight into g_fbuf as the LAST thing before write_file_atomic(), so
 * it rides along in rgb_frame_3d_overlay.raw and composites in via
 * chtpm_rgb_render's MAP3D_MARKER path. Skipped entirely when hud.pdl is
 * absent or hud_enabled=0 (frame stays byte-identical -> frame-history
 * only_on_change digest unaffected). */
#define HUD_FONT_LO 32
#define HUD_FONT_HI 126
#define HUD_FONT_N  (HUD_FONT_HI - HUD_FONT_LO + 1)
static unsigned char g_hud_glyph[HUD_FONT_N][GLYPH_PX_H][GLYPH_PX_W];
static char          g_hud_glyph_have[HUD_FONT_N];
static char          g_hud_font_root[PATH_BUF] = "";

/* Load every printable glyph once per (font root). Cheap: 95 tiny files,
 * one stat/open each, only on first HUD draw of a session. */
static void hud_ensure_font(const char *game_root) {
    if (g_hud_font_root[0] && strcmp(g_hud_font_root, game_root) == 0) return;
    snprintf(g_hud_font_root, sizeof(g_hud_font_root), "%s", game_root);
    memset(g_hud_glyph_have, 0, sizeof(g_hud_glyph_have));
    for (int code = HUD_FONT_LO; code <= HUD_FONT_HI; code++) {
        char path[PATH_BUF];
        snprintf(path, sizeof(path), "%s/pieces/registry/fonts/ascii/%d/glyph.txt", game_root, code);
        FILE *f = host_fopen(path, "r");
        if (!f) continue;
        int idx = code - HUD_FONT_LO;
        char line[64];
        for (int row = 0; row < GLYPH_PX_H; row++) {
            if (!fgets(line, sizeof(line), f)) { for (int c = 0; c < GLYPH_PX_W; c++) g_hud_glyph[idx][row][c] = 0; continue; }
            for (int c = 0; c < GLYPH_PX_W; c++) g_hud_glyph[idx][row][c] = (line[c] == '#') ? 1 : 0;
        }
        fclose(f);
        g_hud_glyph_have[idx] = 1;
    }
}

/* Blit str at (x,y) top-left corner, integer scale, colour fg[3].
 * box!=0 -> darken a 1-scale pad behind the whole run first so the text
 * stays readable over sky or bright voxels. Returns x past the last
 * glyph (so callers can chain). Clips to the framebuffer. */
static int bv_blit_text(int x, int y, const char *str,
                        unsigned char fr, unsigned char fg_, unsigned char fb_,
                        int scale, int box) {
    if (!g_fbuf || !str) return x;
    if (scale < 1) scale = 1;
    int gw = GLYPH_PX_W * scale, gh = GLYPH_PX_H * scale;
    int n = (int)strlen(str);
    if (box) {
        int bx0 = x - scale, by0 = y - scale;
        int bx1 = x + n * gw + scale, by1 = y + gh + scale;
        if (bx0 < 0) bx0 = 0;
        if (by0 < 0) by0 = 0;
        if (bx1 > g_fw) bx1 = g_fw;
        if (by1 > g_fh) by1 = g_fh;
        for (int by = by0; by < by1; by++)
            for (int bx = bx0; bx < bx1; bx++) {
                unsigned char *p = FB(bx, by);
                p[0] = (unsigned char)(p[0] / 4); p[1] = (unsigned char)(p[1] / 4);
                p[2] = (unsigned char)(p[2] / 4); p[3] = 255;
            }
    }
    int cx = x;
    for (int i = 0; i < n; i++, cx += gw) {
        unsigned char c = (unsigned char)str[i];
        if (c < HUD_FONT_LO || c > HUD_FONT_HI) continue;
        int idx = c - HUD_FONT_LO;
        if (!g_hud_glyph_have[idx]) continue;
        for (int row = 0; row < GLYPH_PX_H; row++)
            for (int cc = 0; cc < GLYPH_PX_W; cc++) {
                if (!g_hud_glyph[idx][row][cc]) continue;
                for (int sy = 0; sy < scale; sy++)
                    for (int sx = 0; sx < scale; sx++) {
                        int px = cx + cc * scale + sx, py = y + row * scale + sy;
                        if (px < 0 || px >= g_fw || py < 0 || py >= g_fh) continue;
                        unsigned char *p = FB(px, py);
                        p[0] = fr; p[1] = fg_; p[2] = fb_; p[3] = 255;
                    }
            }
    }
    return cx;
}

/* pipe-delimited "<tag> | <name> | <val>" reader, twin of
 * bv_dispatch.c's read_pdl_opt (spaces around pipes optional). */
static int hud_pdl_int(const char *pdl_path, const char *name, int def) {
    FILE *f = host_fopen(pdl_path, "r");
    if (!f) return def;
    char line[256];
    int val = def;
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == '#') continue;
        char *bar1 = strchr(line, '|'); if (!bar1) continue;
        char *bar2 = strchr(bar1 + 1, '|'); if (!bar2) continue;
        char field[128];
        char *ns = bar1 + 1, *ne = bar2;
        while (*ns == ' ' || *ns == '\t') ns++;
        while (ne > ns && (ne[-1] == ' ' || ne[-1] == '\t')) ne--;
        size_t fl = (size_t)(ne - ns); if (fl >= sizeof(field)) fl = sizeof(field) - 1;
        memcpy(field, ns, fl); field[fl] = '\0';
        if (strcmp(field, name) != 0) continue;
        char *vs = bar2 + 1;
        while (*vs == ' ' || *vs == '\t') vs++;
        val = atoi(vs);
        break;
    }
    fclose(f);
    return val;
}

static void hud_pdl_str(const char *pdl_path, const char *name, char *out, size_t out_sz, const char *def) {
    snprintf(out, out_sz, "%s", def);
    FILE *f = host_fopen(pdl_path, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == '#') continue;
        char *bar1 = strchr(line, '|'); if (!bar1) continue;
        char *bar2 = strchr(bar1 + 1, '|'); if (!bar2) continue;
        char field[128];
        char *ns = bar1 + 1, *ne = bar2;
        while (*ns == ' ' || *ns == '\t') ns++;
        while (ne > ns && (ne[-1] == ' ' || ne[-1] == '\t')) ne--;
        size_t fl = (size_t)(ne - ns); if (fl >= sizeof(field)) fl = sizeof(field) - 1;
        memcpy(field, ns, fl); field[fl] = '\0';
        if (strcmp(field, name) != 0) continue;
        char *vs = bar2 + 1;
        while (*vs == ' ' || *vs == '\t') vs++;
        size_t vl = strlen(vs);
        while (vl > 0 && (vs[vl-1] == '\n' || vs[vl-1] == '\r' || vs[vl-1] == ' ' || vs[vl-1] == '\t')) vs[--vl] = '\0';
        snprintf(out, out_sz, "%s", vs);
        break;
    }
    fclose(f);
}
/* the xelector's look in 3D (owner 2026-11-04): the wire-box COLOUR, lighter while it controls an entity (the box has no thickness knob; the px rows are 2D only). Cached: view.pdl is re-read at most every 60 frames or when the possessed id changes. */
static XelLook xel_look_3d(const char *view_pdl) {
    static XelLook cache; static char last_poss[64] = "\x01"; static int age = 999;
    if (age < 60 && !strcmp(last_poss, g_xelector_possessed_id)) { age++; return cache; }
    char fr[40] = "", cr[40] = ""; hud_pdl_str(view_pdl, "xelector_free_rgb", fr, sizeof fr, ""); hud_pdl_str(view_pdl, "xelector_ctl_rgb", cr, sizeof cr, "");
    cache = xel_look_pick(xel_look_controlling(g_xelector_possessed_id), fr, "", cr, ""); snprintf(last_poss, sizeof last_poss, "%s", g_xelector_possessed_id); age = 0; return cache; }

/* Cheap always-on fps (no BV_HAVE_GPU dependency - this file's own
 * bv_now_ms_ profiling helper is GPU-only). One static last-timestamp,
 * updated once per render_one_frame() call regardless of build. */
static double bv_wallclock_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}
static int bv_hud_fps(void) {
    static double s_last = 0;
    double now = bv_wallclock_ms();
    int fps = (s_last > 0 && now > s_last) ? (int)(1000.0 / (now - s_last)) : 0;
    s_last = now;
    return fps;
}

/* Draw the HUD for one frame. game_root == render_one_frame()'s
 * focused_project_root (that's where pieces/system/hud.pdl and the font
 * live). selx/sely/z = the same selector/current_z render_one_frame()
 * just fed to write_pick_txt() - re-reads its own pick.txt output
 * rather than duplicating the kind/id lookup (that file is already
 * fresh this exact frame, milestone D). Stacks up to 6 lines from the
 * configured corner. */
/* minimap data stash - set once per render_one_frame() call right
 * before bv_draw_hud(), read by bv_draw_minimap() further down. These
 * point INTO render_one_frame()'s own `static` locals (board3d/col_top
 * persist across calls, so aliasing them here is safe) rather than
 * threading 5 extra params through bv_draw_hud() for one sub-feature. */
static char (*g_mm_board3d)[MAX_BOARD_DIM][MAX_BOARD_DIM] = NULL;
static int (*g_mm_col_top)[MAX_BOARD_DIM] = NULL;
static int g_mm_board_w = 0, g_mm_board_h = 0, g_mm_selx = 0, g_mm_sely = 0;
/* Maker pages draw the cells file, not the glyph board. The corner map reads those cells directly, including a page wider than MAX_BOARD_DIM. */
static int g_mm_maker = 0;
#include "bv_minimap_fit.h"
#include "bv_mesh_sil.h"
#include "bv_piece_flag.h"
#include "bv_rig.h"      /* box-limb rig: an event whose charset starts with rig: is six boxes (BOOK 16.game/BOX-LIMB-RIG-FOR-WALKING-CHARACTERS-2026-11-25.md) */
#include "bv_vanim.h"      /* D258: baked voxel animation for rigs (a rig file MODEL row) */
/* 2026-12-01 (Doom death pose): a rig row whose pattern is 6 lies flat along its facing (the rig's rest pose, squashed: see the rig branch). */
#define BV_RIG_POSE_LYING 6
#include "bv_rig_anim_draw.h"   /* schema-2 rig (PART/ANIM/TRACK/STATE rows in rig_<name>.pdl): the same pure evaluator rig_pose_op tests (decision D140, stage 1) */
/* the CAMERA on the minimap (owner 2026-10-27: 'camera position should show on minimap (yellow) + view cone'): eye and the ground direction it looks along, in board cells; set with the other minimap data */
static double g_mm_cam_x = 0, g_mm_cam_z = 0, g_mm_cam_dx = 0, g_mm_cam_dz = 0; static int g_mm_cam_ok = 0;
/* Where the corner map was last painted, so a click on it can be turned back into a page cell (2026-11-17, owner: "when i click on mini map, it moves my cam / xelector there"). Set by bv_draw_minimap
 * (valid = 0 when no map was drawn), read by bv_ray_click. The cell maths is bv_minimap_cell in bv_minimap_fit.h (harness minimap_fit). */
static struct { int valid, x, y, w, h, cellpx, wx0, wy0, ww, wh, fw, fh, pw, ph; } g_mm_hit;
static int g_mm_click = 0;      /* 1 while the click being handled landed on the corner map (read by the callers that move the camera) */
static void bv_draw_minimap(const char *pdl, int pad, int text_top_anchor, int text_right_anchor, int text_block_h);
/* The corner map is sized by the PAINTED page (g_mk.w x g_mk.h) when there is one, not by the 3D glyph board (<= 256). The full frame AND the click's HUD-only repaint (bv_repaint_hud_only)
 * must both call this: the repaint used the glyph-board size, so after any click the map turned square, cropped to the page's top-left and pinned the eye to the right edge
 * (owner 2026-11-16: "scale / crop is weird again"; reproduced with a scratch session, before/after in CENTROID-TEST-AND-LIVE). Pass the flag of the last full frame. */
static void bv_mm_page_dims(int maker_ground) {
    g_mm_maker = 0;
    if (maker_ground && g_mk.ok && mk_dims_ok(g_mk.w, g_mk.h) && g_mk.cells) { g_mm_maker = 1; g_mm_board_w = g_mk.w; g_mm_board_h = g_mk.h; }
}

/* REAL FIX 2026-09-30, direct live report ("hud/mini map still isn't
 * moving to accommodate smaller window... they should size dynamically
 * not be part of camera's view"). Text HUD used a fixed hud_scale
 * (1-4, from hud.pdl only) and the minimap a fixed px_per_col/max_px -
 * neither tracked the real canvas size at all, so a small window just
 * clipped/dropped them (bv_draw_minimap's own existing "mm_w > g_fw ->
 * return" guard). Real fix: a canvas-relative multiplier, shrink-only
 * (never grows past the pdl-configured size on a big canvas - this is
 * about not clipping small, not maximizing large), applied on top of
 * whatever hud_scale/px_per_col/max_px the pdl already asks for. */
static double bv_hud_canvas_scale(void) {
    double sx = (double)g_fw / (double)FRAME_W;
    double sy = (double)g_fh / (double)FRAME_H;
    double s = sx < sy ? sx : sy;
    if (s > 1.0) s = 1.0;
    if (s < 0.35) s = 0.35;
    return s;
}

static void bv_draw_hud(const char *game_root, int current_z, int selx, int sely) {
    int fps = bv_hud_fps(); /* always call - keeps the fps clock ticking even when hidden */
    if (!g_fbuf || !game_root || !game_root[0]) return;
    char pdl[PATH_BUF];
    snprintf(pdl, sizeof(pdl), "%s/pieces/system/hud.pdl", game_root);
    if (!hud_pdl_int(pdl, "hud_enabled", 0)) return;

    int scale = hud_pdl_int(pdl, "hud_scale", 1);
    if (scale < 1) scale = 1;
    if (scale > 4) scale = 4;
    char anchor[24];
    hud_pdl_str(pdl, "hud_anchor", anchor, sizeof(anchor), "top-left");

    hud_ensure_font(game_root);

    char lines[12][112];
    int n = 0;

    if (hud_pdl_int(pdl, "hud_time", 1) && n < 8) {
        /* GAME clock, not wall clock - same world_01/state.txt
         * game_time_epoch_sec + %86400 -> HH:MM convention
         * pchq_board_projector.c's own toolbar clock already uses
         * (direct instruction 2026-09-09: "time on display should show
         * clock time, not real time"), reused verbatim so the HUD and
         * the toolbar never disagree. */
        char worldp[PATH_BUF];
        snprintf(worldp, sizeof(worldp), "%s/pieces/world_01/state.txt", game_root);
        long long ep = read_kv_ll(worldp, "game_time_epoch_sec", -1);
        if (ep >= 0) {
            long long tod = ep % 86400; if (tod < 0) tod += 86400;
            snprintf(lines[n++], sizeof(lines[0]), "time %02lld:%02lld", tod / 3600, (tod % 3600) / 60);
        } else {
            snprintf(lines[n++], sizeof(lines[0]), "time --:--");
        }
    }
    /* Level numbering (owner 2026-10-05): when the world publishes floor_z (board_manifest.txt) the floor is
     * level 0 and the xelector's own z is shown relative to it, so a board that loads at the spawn level
     * reads "z=1". Without floor_z (older worlds) the absolute z is shown, unchanged. */
    int hud_level = current_z;
    {
        char mp[PATH_BUF], xp[PATH_BUF];
        snprintf(mp, sizeof(mp), "%s/pieces/system/board_manifest.txt", game_root);
        int fz = read_kv_int(mp, "floor_z", -1);
        if (fz >= 0) {
            snprintf(xp, sizeof(xp), "%s/pieces/xelector_01/state.txt", game_root);
            hud_level = read_kv_int(xp, "pos_z", current_z) - fz;
        }
    }
    if (hud_pdl_int(pdl, "hud_coords", 1) && n < 8)
        snprintf(lines[n++], sizeof(lines[0]), "pos %d,%d,%d", selx, sely, hud_level);
    if (hud_pdl_int(pdl, "hud_zlevel", 1) && n < 8)
        snprintf(lines[n++], sizeof(lines[0]), "z=%d", hud_level);
    if (hud_pdl_int(pdl, "hud_possess", 1) && n < 8)
        { int pc = xel_look_controlling(g_xelector_possessed_id); snprintf(lines[n++], sizeof(lines[0]), "poss %s", pc ? g_xelector_possessed_id : "- press ] to take a body");      /* 2026-12-23 (owner: "my joystick only moves the camera, not the player"): nothing possessed = the arrows and the sticks move the CURSOR and the camera, not a body; the line says how to take one (] and [ cycle the bodies, l lets go) */ }      /* 2026-11-04: the xelector's own possessed_id (it used to print g_hero_present, which said "-" while state.txt said possessed_id=hero_01) */
    if (hud_pdl_int(pdl, "hud_pick", 1) && n < 8) {
        char pickp[PATH_BUF], kind[32] = "-", id[64] = "-";
        snprintf(pickp, sizeof(pickp), "%s/pieces/display/pick.txt", game_root);
        read_kv_str(pickp, "kind", kind, sizeof(kind));
        read_kv_str(pickp, "id", id, sizeof(id));
        if (!kind[0]) snprintf(kind, sizeof(kind), "-");
        snprintf(lines[n++], sizeof(lines[0]), "pick %s%s%s", kind, id[0] ? " " : "", id);
    }
    /* Shift+P (bv_state view_quad, see bv_menu_input.c): a visible marker of the 2x2 view flag, so a photo proves the toggle. */
    if (n < 8) {
        char vqp[PATH_BUF];
        snprintf(vqp, sizeof(vqp), "%s/pieces/system/bv_state.txt", project_root);
        snprintf(lines[n++], sizeof(lines[0]), "quad: %s", read_kv_int(vqp, "view_quad", 0) ? "on" : "off");
    }
    if (hud_pdl_int(pdl, "hud_fps", 0) && n < 8)
        snprintf(lines[n++], sizeof(lines[0]), "fps %d", fps);
    /* free-form extension: game-owned pieces/display/hud.txt line1..line4 */
    {
        char hudtxt[PATH_BUF];
        snprintf(hudtxt, sizeof(hudtxt), "%s/pieces/display/hud.txt", game_root);
        for (int li = 1; li <= 4 && n < 12; li++) {
            char key[16], val[64] = "";
            if (li == 2) continue; /* line2 is the stale world map:desk */
            snprintf(key, sizeof(key), "line%d", li);
            read_kv_str(hudtxt, key, val, sizeof(val));
            if (val[0]) snprintf(lines[n++], sizeof(lines[0]), "%s", val);
        }
    }
    /* Book and page from the pin, every frame. hud.txt line2 only
     * rewrote world_01 map_id when the menu op ran, so a Synch left
     * the debug line on the old map. */
    if (n < 12 && house_root[0]) {
        char ob[PATH_BUF], line[PATH_BUF];
        char book[40] = "", page[40] = "", source[16] = "";
        snprintf(ob, sizeof(ob), "%s/@.apps/piececraft-hq/pieces/display/open_book_page.txt", house_root);
        FILE *bf = host_fopen(ob, "r");
        if (bf) {
            while (fgets(line, sizeof(line), bf)) {
                if (!strncmp(line, "source=", 7)) {
                    snprintf(source, sizeof(source), "%s", line + 7);
                    source[strcspn(source, "\r\n")] = '\0';
                } else if (!strncmp(line, "book=", 5)) {
                    snprintf(book, sizeof(book), "%s", line + 5);
                    book[strcspn(book, "\r\n")] = '\0';
                } else if (!strncmp(line, "page=", 5)) {
                    snprintf(page, sizeof(page), "%s", line + 5);
                    page[strcspn(page, "\r\n")] = '\0';
                }
            }
            fclose(bf);
        }
        if (strcmp(source, "board") == 0 || !book[0] || !page[0]) {
            char worldp[PATH_BUF];
            snprintf(worldp, sizeof(worldp), "%s/pieces/world_01/state.txt", game_root);
            bv_world_ids(worldp, book, sizeof(book), page, sizeof(page));
        }
        if (!book[0]) snprintf(book, sizeof(book), "-");
        if (!page[0]) snprintf(page, sizeof(page), "-");
        snprintf(lines[n++], sizeof(lines[0]), "%s:%s", book, page);
    }
    /* REAL, NEW 2026-09-15 (4), direct live request ("the hud changes
     * aren't in pc-hq yet, i could prove it if we had pid in
     * screenshot") - a real, unconditional readback of THIS renderer
     * process's own live getpid(), no file round-trip (a stale/old
     * session's renderer has a DIFFERENT real PID, so this is a direct,
     * un-fakeable way to confirm which process a screenshot is actually
     * showing - the exact confusion a stale-session relaunch caused
     * earlier this same session). */
    if (n < 12) {
        char cp[PATH_BUF], pos[48] = "-", tm[16] = "-";
        snprintf(cp, sizeof(cp), "%s/pieces/display/click_hud.txt", game_root);
        char ray[48] = "-";
        read_kv_str(cp, "px", pos, sizeof(pos));
        read_kv_str(cp, "ray", ray, sizeof(ray));
        read_kv_str(cp, "time", tm, sizeof(tm));
        if (!pos[0]) snprintf(pos, sizeof(pos), "-");
        if (!ray[0]) snprintf(ray, sizeof(ray), "-");
        if (!tm[0]) snprintf(tm, sizeof(tm), "-");
        snprintf(lines[n++], sizeof(lines[0]), "click %s %s", pos, tm);
        if (n < 12) snprintf(lines[n++], sizeof(lines[0]), "ray %s", ray);
    }
    {   /* Move range finder label (bv_move_range.c) - only while it is open */
        BvRange rg;
        if (bvr_load(game_root, &rg) && n < 11) {
            bvr_label(game_root, project_root, lines[n], sizeof(lines[0]), lines[n + 1], sizeof(lines[0]));
            n += 2;
        }
    }
        if (n < 12) { char bnp[PATH_BUF], bnt[104] = ""; long long bns = 0; snprintf(bnp, sizeof bnp, "%s/pieces/display/banner.txt", project_root);   /* STATUS BANNER (2026-12-24, owner: "announce on the HUD what the driving script is doing, how far into loading it is, and when it is done"): line 1 = the text, line 2 = the unix time written; shown while younger than 300 s. A driver writes it with `printf 'name: step\n%s\n' "$(date +%s)" > <session>/pieces/display/banner.txt` */
            FILE *bnf = fopen(bnp, "r"); if (bnf) { char bl[200]; if (fgets(bl, sizeof bl, bnf)) { bl[strcspn(bl, "\r\n")] = 0; snprintf(bnt, sizeof bnt, "%s", bl); } if (fgets(bl, sizeof bl, bnf)) bns = atoll(bl); fclose(bnf); }
            if (bnt[0]) { struct timespec bnow; clock_gettime(CLOCK_REALTIME, &bnow); if (bnow.tv_sec - bns < 300) snprintf(lines[n++], sizeof(lines[0]), ">> %s", bnt); } }
        if (n < 12) { char lkp2[PATH_BUF], lkk[96] = "", lka[160] = "", lkn[32] = "", lkc2[16] = ""; long long lks = 0; snprintf(lkp2, sizeof lkp2, "%s/pieces/display/last_key.txt", project_root);   /* the controls HUD debug: the last key that reached the engine and what it is meant to do (written by bv_menu_input) */
            FILE *lkf2 = fopen(lkp2, "r"); if (lkf2) { char lkl[256]; while (fgets(lkl, sizeof lkl, lkf2)) { lkl[strcspn(lkl, "\r\n")] = 0; if (!strncmp(lkl, "key=", 4)) snprintf(lkk, sizeof lkk, "%s", lkl + 4); else if (!strncmp(lkl, "name=", 5)) snprintf(lkn, sizeof lkn, "%s", lkl + 5); else if (!strncmp(lkl, "action=", 7)) snprintf(lka, sizeof lka, "%s", lkl + 7); else if (!strncmp(lkl, "stamp=", 6)) lks = atoll(lkl + 6); else if (!strncmp(lkl, "count=", 6)) snprintf(lkc2, sizeof lkc2, "%s", lkl + 6); } fclose(lkf2); }
            if (lkk[0]) { struct timespec lnow; clock_gettime(CLOCK_REALTIME, &lnow); snprintf(lines[n++], sizeof(lines[0]), "key #%s %s (%s) -> %s [%llds]", lkc2, lkn, lkk, lka, (long long)lnow.tv_sec - lks); } else snprintf(lines[n++], sizeof(lines[0]), "key: none yet (click the view, In: ON)"); }
    if (n < 12) snprintf(lines[n++], sizeof(lines[0]), "pid %d", (int)getpid());
    double cscale = bv_hud_canvas_scale();
    int pad = (int)(6 * scale * cscale);
    if (pad < 2) pad = 2;
    int row_h = GLYPH_PX_H * scale + 3 * scale;
    int top_anchor = !strstr(anchor, "bottom");
    int right_anchor = strstr(anchor, "right") != NULL;

    /* WRAP (2026-12-24, owner: the debug lines ran to the middle of the screen, "cant it wrap to stay to the side"): every line is cut at a space to fit a column of hud_wrap_pct percent of the frame width (default 30), continuation rows are indented two spaces. hud.pdl `OPT | hud_wrap_pct | 0` turns wrapping off. */
    static char wl[40][112]; int wn = 0;
    {   int pct = hud_pdl_int(pdl, "hud_wrap_pct", 30);
        int maxc = pct > 0 ? (int)((double)g_fw * pct / 100.0) / (GLYPH_PX_W * scale) : 110;
        if (maxc < 12) maxc = 12;
        if (maxc > 108) maxc = 108;
        for (int i = 0; i < n && wn < 40; i++) {
            const char *s = lines[i]; int len = (int)strlen(s), pos = 0, first = 1;
            while (pos < len && wn < 40) {
                int room = first ? maxc : maxc - 2, take = len - pos < room ? len - pos : room, cut = take;
                if (pos + take < len) for (int k = take; k > take / 2; k--) if (s[pos + k - 1] == ' ') { cut = k; break; }
                int w = snprintf(wl[wn], sizeof wl[0], "%s%.*s", first ? "" : "  ", cut, s + pos);
                while (w > 0 && wl[wn][w - 1] == ' ') wl[wn][--w] = '\0';
                wn++; pos += cut; first = 0;
                while (pos < len && s[pos] == ' ') pos++;
            }
        }
    }
    for (int i = 0; i < wn; i++) {
        int y = top_anchor ? (pad + i * row_h) : (g_fh - pad - row_h * (wn - i));
        int tw = (int)strlen(wl[i]) * GLYPH_PX_W * scale;
        int x = right_anchor ? (g_fw - tw - pad) : pad;
        if (x < 0) x = 0;
        if (y < 0) y = 0;
        bv_blit_text(x, y, wl[i], 235, 245, 255, scale, 1);
    }

    /* 2026-12-23 THE ENTITY STAT LINES (D275, owner: hp / food small on black like the other HUD lines, bottom right, no big panel): up to 6 lines the GAME writes to <root>/pieces/display/hud_lines.txt as
     * l0=<text> l1=<text> ... (written by the op hud_op lines from the entity stat table). Drawn bottom-right with the same black-backed blit as the lines above, stacked upward from the bottom. Missing
     * file or empty text = nothing drawn (frame unchanged). hud.pdl `OPT | hud_lines | 0` turns it off. Drawn ONLY while the xelector is possessing something. */
    if (hud_pdl_int(pdl, "hud_lines", 1) && xel_look_controlling(g_xelector_possessed_id)) {   /* owner 2026-12-23: health and food only while something is POSSESSED (a bare HP with nobody to belong to is confusing); every game, one rule */
        char lp[PATH_BUF], lt[6][64]; int ln = 0;
        snprintf(lp, sizeof(lp), "%s/pieces/display/hud_lines.txt", game_root);
        for (int li = 0; li < 6; li++) { char kk[8]; snprintf(kk, sizeof kk, "l%d", li); lt[ln][0] = 0; read_kv_str(lp, kk, lt[ln], sizeof(lt[0])); if (lt[ln][0]) ln++; }
        for (int li = 0; li < ln; li++) {
            int ty = g_fh - pad - row_h * (ln - li), tw2 = (int)strlen(lt[li]) * GLYPH_PX_W * scale, tx = g_fw - tw2 - pad;
            if (tx < 0) tx = 0; if (ty < 0) ty = 0;
            bv_blit_text(tx, ty, lt[li], 235, 245, 255, scale, 1);
        }
    }

    /* THE HINT LINE (HUD standard, owner 2026-12-13: "a hint on top of the screen like hud text but in pink"). One line the GAME writes
     * to <root>/pieces/display/hint.txt (text=<words>, optional color=r,g,b, default pink 255,105,180), drawn centred at the top in a
     * dark box. Empty or missing text = nothing drawn. hud.pdl `OPT | hud_hint | 0` turns it off. It tells a stranger what to press NEXT
     * (e.g. "Press ] to take control of Asa"); the writer clears it when the player does it. Standard: BOOK 16.game HUD-HINT-LINE. */
#ifndef BV_NO_HINT
    if (hud_pdl_int(pdl, "hud_hint", 1)) {
        char hp[PATH_BUF], htext[160] = "", hcol[32] = "";
        snprintf(hp, sizeof(hp), "%s/pieces/display/hint.txt", game_root);
        read_kv_str(hp, "text", htext, sizeof(htext));
        read_kv_str(hp, "color", hcol, sizeof(hcol));
        if (htext[0]) {
            int cr = 255, cg = 105, cb = 180;
            if (hcol[0]) { int a, b2, c2; if (sscanf(hcol, "%d,%d,%d", &a, &b2, &c2) == 3 && a >= 0 && a < 256 && b2 >= 0 && b2 < 256 && c2 >= 0 && c2 < 256) { cr = a; cg = b2; cb = c2; } }
            int hs = scale > 1 ? scale : 1;
            int maxc = (g_fw - 2 * pad) / (GLYPH_PX_W * hs); if (maxc < 4) maxc = 4;
            if ((int)strlen(htext) > maxc) htext[maxc] = '\0';
            int tw = (int)strlen(htext) * GLYPH_PX_W * hs;
            int hx = (g_fw - tw) / 2; if (hx < 0) hx = 0;
            bv_blit_text(hx, pad, htext, (unsigned char)cr, (unsigned char)cg, (unsigned char)cb, hs, 1);
        }
    }
#endif

    /* milestone C minimap stacks in the SAME corner, right after the
     * text lines (n may be 0 - that's fine, it just starts at pad). */
    bv_draw_minimap(pdl, pad, top_anchor, right_anchor, wn * row_h);
    if (g_latlon.ok && g_mm_hit.valid) {   /* lat, lon of the selector cell under the corner map (equirectangular, fine at one block) */
        char gt[64]; double lat = g_latlon.lat0 - (double)sely * g_latlon.m / 110574.0, lon = g_latlon.lon0 + (double)selx * g_latlon.m / (111320.0 * cos(lat * 3.14159265358979 / 180.0));
        snprintf(gt, sizeof(gt), "%.5f, %.5f", lat, lon);
        bv_blit_text(g_mm_hit.x + g_mm_hit.w - (int)strlen(gt) * GLYPH_PX_W, g_mm_hit.y + g_mm_hit.h + 3, gt, 255, 255, 255, 1, 1);   /* right-aligned to the map box so the chat panel never clips it */
    }
}

/* clipped flat-fill rect, shared by the minimap's backing/cells/border/
 * marker - every caller already clips to g_fw/g_fh manually elsewhere in
 * this file, so keep the same convention here. */
static void bv_fill_rect(int x0, int y0, int x1, int y1, unsigned char r, unsigned char g, unsigned char b) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > g_fw) x1 = g_fw;
    if (y1 > g_fh) y1 = g_fh;
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
            unsigned char *p = FB(x, y);
            p[0] = r; p[1] = g; p[2] = b; p[3] = 255;
        }
}

/* A real gun model as boxes (owner 2026-12-22: first person shows REAL gun models; the arm stays boxes). held.txt may carry `model=<name>`: the rows BOX | x0 | x1 | y0 | y1 | z0 | z1 | r | g | b of
 * <house>/@.apps/doom/models/guns/<name>.boxes.pdl (written by obj_boxes_op from a downloaded OBJ, hand frame, z = barrel) are drawn in place of the hand-built gun boxes; no file or no rows = the old boxes. */
static double s_hold_mz = -0.20, s_hold_my = -0.10;      /* where the gun sits in the hand: a HOLD | z | y row of the model file (a long gun is held further back); defaults suit the pistol */
static int bv_model_load(const char *root, const char *sub, const char *name, float b[][6], unsigned char c[][3], int cap) {
    char p[PATH_BUF]; const char *at = strstr(root, "/@.apps/"); if (!at || !name[0]) return 0;
    for (const char *q = name; *q; q++) if (!((*q >= 'a' && *q <= 'z') || (*q >= '0' && *q <= '9') || *q == '_' || *q == '-')) return 0;
    snprintf(p, sizeof p, "%.*s/@.apps/doom/models/%s/%s.boxes.pdl", (int)(at - root), root, sub, name);
    FILE *f = fopen(p, "r"); if (!f) return 0;
    char l[200]; int n = 0; if (!strcmp(sub, "guns")) { s_hold_mz = -0.20; s_hold_my = -0.10; }
    while (n < cap && fgets(l, sizeof l, f)) { double v[6]; int r, g, bl; if (!strncmp(l, "HOLD", 4)) { sscanf(l, "HOLD | %lf | %lf", &s_hold_mz, &s_hold_my); continue; } if (strncmp(l, "BOX", 3)) continue;
        if (sscanf(l, "BOX | %lf | %lf | %lf | %lf | %lf | %lf | %d | %d | %d", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &r, &g, &bl) != 9) continue;
        for (int k = 0; k < 6; k++) b[n][k] = (float)v[k]; c[n][0] = (unsigned char)r; c[n][1] = (unsigned char)g; c[n][2] = (unsigned char)bl; n++; }
    fclose(f); return n;
}

/* First-person VIEW MODEL (owner 2026-11-26: "can't it just use the real arm"). Minecraft draws the hand in first person as its own small model fixed to the camera, because the body's arm hangs outside the
 * view; so does this: Asa's right arm (the rig's 4x12x4 limb, sleeve colour from rig_<name>.pdl `arm`, hand = its `head` skin) as real 3D boxes in CAMERA space, rotated, perspective-projected with the engine's
 * own focal length and face-lit (top light, front mid, side dark), painted over the finished frame in camera mode 1 only. The held item is built from the same boxes in the arm's frame: a tool = handle + head,
 * anything else = a cube in the block's colour. Input: <root>/pieces/system/held.txt, a PROJECTION the game driver writes (item=, swing= CLOCK_MONOTONIC ms of the last mine/place press, skin=r,g,b, sleeve=r,g,b);
 * no held.txt = no arm. A 300 ms swing tips the arm up and brings it toward the centre. A CPU rasteriser on purpose: boxes in the GPU scene are axis-aligned and cannot turn with the camera. */
typedef struct { double x, y, z; } VmV;
static VmV vm_add(VmV a, VmV b) { VmV r = { a.x + b.x, a.y + b.y, a.z + b.z }; return r; }
static VmV vm_mul(VmV a, double k) { VmV r = { a.x * k, a.y * k, a.z * k }; return r; }
static double vm_dot(VmV a, VmV b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static VmV vm_cross(VmV a, VmV b) { VmV r = { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; return r; }
static VmV vm_norm(VmV a) { double l = sqrt(vm_dot(a, a)); if (l < 1e-9) l = 1; return vm_mul(a, 1.0 / l); }
static void vm_poly(const double sx[4], const double sy[4], unsigned char r, unsigned char g, unsigned char b) {      /* a convex quad, one scanline at a time */
    double y0 = sy[0], y1 = sy[0]; for (int i = 1; i < 4; i++) { if (sy[i] < y0) y0 = sy[i]; if (sy[i] > y1) y1 = sy[i]; }
    for (int y = (int)floor(y0); y <= (int)ceil(y1); y++) { double xa = 1e9, xb = -1e9; double yy = y + 0.5;
        for (int i = 0; i < 4; i++) { int j = (i + 1) & 3; double ya = sy[i], yb = sy[j]; if ((yy < ya && yy < yb) || (yy > ya && yy > yb) || ya == yb) continue;
            double t = (yy - ya) / (yb - ya), x = sx[i] + (sx[j] - sx[i]) * t; if (x < xa) xa = x; if (x > xb) xb = x; }
        if (xa <= xb) bv_fill_rect((int)floor(xa), y, (int)ceil(xb), y + 1, r, g, b); }
}
/* one box in the arm's frame: origin o, axes ax (right) ay (up) az (along the arm); extents u0..u1, v0..v1, w0..w1; the three faces that face the camera, lit from the upper left */
static void vm_box(VmV o, VmV ax, VmV ay, VmV az, double u0, double u1, double v0, double v1, double w0, double w1, unsigned char r, unsigned char g, unsigned char b, double focal) {
    VmV P[8]; for (int i = 0; i < 8; i++) { double u = (i & 1) ? u1 : u0, v = (i & 2) ? v1 : v0, w = (i & 4) ? w1 : w0; P[i] = vm_add(o, vm_add(vm_mul(ax, u), vm_add(vm_mul(ay, v), vm_mul(az, w)))); }
    static const int F[6][4] = { {0,1,3,2}, {4,6,7,5}, {0,4,5,1}, {2,3,7,6}, {0,2,6,4}, {1,5,7,3} };      /* -w +w? by corner bits: w faces first, then v, then u */
    const VmV N[6] = { vm_mul(az, -1), az, vm_mul(ay, -1), ay, vm_mul(ax, -1), ax }; const VmV L = vm_norm((VmV){ -0.35, 0.8, -0.45 });
    for (int f = 0; f < 6; f++) { VmV c = { 0, 0, 0 }; for (int k = 0; k < 4; k++) c = vm_add(c, P[F[f][k]]); c = vm_mul(c, 0.25);
        if (vm_dot(N[f], c) >= 0) continue;                       /* facing away from the eye at the origin */
        double sx[4], sy[4]; int ok = 1; for (int k = 0; k < 4; k++) { VmV p = P[F[f][k]]; if (p.z < 0.06) { ok = 0; break; } sx[k] = g_fw * 0.5 + focal * p.x / p.z; sy[k] = g_fh * 0.5 - focal * p.y / p.z; }
        if (!ok) continue;
        double sh = 0.58 + 0.42 * (vm_dot(N[f], L) * 0.5 + 0.5); if (sh > 1.15) sh = 1.15;
        int rr = (int)(r * sh), gg = (int)(g * sh), bb = (int)(b * sh); vm_poly(sx, sy, (unsigned char)(rr > 255 ? 255 : rr), (unsigned char)(gg > 255 ? 255 : gg), (unsigned char)(bb > 255 ? 255 : bb)); }
}
static void bv_hand_color(const char *it, unsigned char *r, unsigned char *g, unsigned char *b) {
    static const struct { const char *n; unsigned char r, g, b; } T[] = { {"dirt",121,85,58}, {"grass",90,150,60}, {"stone",125,125,125}, {"cobble",110,110,110}, {"wood",110,85,50}, {"log",100,75,45},
        {"plank",170,130,75}, {"sand",219,205,140}, {"water",60,90,200}, {"brick",150,80,70}, {"leaf",50,120,40} };
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++) if (strstr(it, T[i].n)) { *r = T[i].r; *g = T[i].g; *b = T[i].b; return; }
    unsigned h = 7; for (const char *p = it; *p; p++) h = h * 31 + (unsigned char)*p; *r = 90 + h % 120; *g = 90 + (h >> 8) % 120; *b = 90 + (h >> 16) % 120;
}
static void bv_draw_hand(const char *root) {
    static char cached_root[PATH_BUF], item[48], shape[16], model[48], loaded_model[48], arm[48], loaded_arm[48]; static float mb[600][6], ab[600][6]; static unsigned char mc[600][3], ak[600][3]; static int nmb = 0, nab = 0; static long long swing = 0, kick = 0; static int kick_back = 0, kick_pitch = 0, kick_rise = 0, kick_fall = 0; static int have = 0, skin[3] = { 249, 193, 157 }, slv[3] = { 64, 72, 67 }; static struct timespec last;      /* kick* (D266): the gun KICKBACK stamp and its four rule numbers, written into held.txt by the driver from the RULE rows (gun_op kick is the same formula) */
    struct timespec now; clock_gettime(CLOCK_MONOTONIC, &now); BV_ANIM_TS(now); long long now_ms = (long long)now.tv_sec * 1000 + now.tv_nsec / 1000000;
    long long since = (long long)(now.tv_sec - last.tv_sec) * 1000 + (now.tv_nsec - last.tv_nsec) / 1000000;
    if (!g_fbuf || !root || !root[0]) return;
    if (strcmp(cached_root, root) || since > 150 || since < 0 || g_film_ms > 0) {      /* a film clock re-reads held.txt every frame: the stamp may have just been written */
        snprintf(cached_root, sizeof cached_root, "%s", root); last = now; have = 0; item[0] = 0; shape[0] = 0; model[0] = 0; arm[0] = 0; swing = 0; kick = 0; kick_back = kick_pitch = kick_rise = kick_fall = 0;
        char p[PATH_BUF], l[96]; snprintf(p, sizeof p, "%s/pieces/system/held.txt", root); FILE *f = fopen(p, "r");
        if (f) { have = 1; while (fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n")] = 0; if (!strncmp(l, "item=", 5)) snprintf(item, sizeof item, "%s", l + 5); else if (!strncmp(l, "shape=", 6)) snprintf(shape, sizeof shape, "%s", l + 6); else if (!strncmp(l, "model=", 6)) snprintf(model, sizeof model, "%s", l + 6); else if (!strncmp(l, "arm=", 4)) snprintf(arm, sizeof arm, "%s", l + 4); else if (!strncmp(l, "swing=", 6)) swing = atoll(l + 6);
                else if (!strncmp(l, "kick=", 5)) kick = atoll(l + 5); else if (!strncmp(l, "kick_back_milli=", 16)) kick_back = atoi(l + 16); else if (!strncmp(l, "kick_pitch_decideg=", 19)) kick_pitch = atoi(l + 19);
                else if (!strncmp(l, "kick_rise_ms=", 13)) kick_rise = atoi(l + 13); else if (!strncmp(l, "kick_fall_ms=", 13)) kick_fall = atoi(l + 13);
                else if (!strncmp(l, "skin=", 5)) sscanf(l + 5, "%d,%d,%d", &skin[0], &skin[1], &skin[2]); else if (!strncmp(l, "sleeve=", 7)) sscanf(l + 7, "%d,%d,%d", &slv[0], &slv[1], &slv[2]); } fclose(f); }
    }
    if (!have) return;
    if (strcmp(model, loaded_model)) { snprintf(loaded_model, sizeof loaded_model, "%s", model); nmb = model[0] ? bv_model_load(root, "guns", model, mb, mc, 600) : 0; }      /* the model file is read again only when the name changes */
    if (strcmp(arm, loaded_arm)) { snprintf(loaded_arm, sizeof loaded_arm, "%s", arm); nab = arm[0] ? bv_model_load(root, "arms", arm, ab, ak, 600) : 0; }      /* a real arm (MakeHuman body, cropped, boxes) replaces the skin and sleeve blocks */
    double focal = (g_fh / 2.0) / tan(g_fov_deg * M_PI_LOCAL / 360.0);
    double sw = 0; long long dt = now_ms - swing; if (swing > 0 && dt >= 0 && dt < 300) sw = sin(M_PI_LOCAL * (double)dt / 300.0);
    if (shape[0] && kick_back > 0) sw *= 0.15;      /* D266: only a gun whose driver wrote kickback numbers (Doom; rmmc guns look as before). A GUN does not swing like a tool (the 300 ms swing lifts the arm out of the frame); the flash below still runs the whole 300 ms from the same stamp and the kickback does the moving */
    /* D266 KICKBACK: the same integer formula as `gun_op kick` (rise then fall, truncating division), so the engine and the rules op cannot drift; the gun moves back along the arm and the muzzle tips up. No kick= stamp or no numbers = no kick. */
    double kk_back = 0, kk_pit = 0; { long long kdt = now_ms - kick; if (kick > 0 && kick_rise > 0 && kick_fall > 0 && kdt >= 0 && kdt < (long long)kick_rise + kick_fall) {
        long long b = kdt <= kick_rise ? (long long)kick_back * kdt / kick_rise : (long long)kick_back * (kick_rise + kick_fall - kdt) / kick_fall;
        long long pd = kdt <= kick_rise ? (long long)kick_pitch * kdt / kick_rise : (long long)kick_pitch * (kick_rise + kick_fall - kdt) / kick_fall;
        kk_back = (double)b / 1000.0; kk_pit = sin((double)pd / 10.0 * M_PI_LOCAL / 180.0); } }
    /* the arm: its shoulder end low and right of the eye, pointing forward, a little up and in; the swing tips it up and toward the centre */
    VmV az = vm_norm((VmV){ -0.30 - 0.45 * sw, 0.38 + 1.10 * sw + kk_pit, 1.0 }); VmV ax = vm_norm(vm_cross((VmV){ 0, 1, 0 }, az)); VmV ay = vm_cross(az, ax);
    VmV o = { (nab > 0 ? 0.44 : 0.46) - 0.30 * sw, (nab > 0 ? -0.36 : -0.50) + 0.20 * sw, 0.38 + 0.14 * sw - kk_back };      /* 2026-12-22: raised from -0.50 so the forearm clears the held-item bar that covers the bottom of the view */
    const double A = 0.115, LEN = 0.66;                           /* Minecraft's arm is 4 x 12 x 4: a quarter as wide as it is long (half width 0.115 here) */
    for (int q = 0; q < nab; q++) { int sl = (ab[q][4] + ab[q][5]) * 0.5 < LEN * 0.5; const int *cc = sl ? slv : skin;      /* the shoulder half in the sleeve colour, the hand half in skin; the model is centred on the arm axis by the -0.095 shift */
        vm_box(o, ax, ay, az, ab[q][0] * 1.5, ab[q][1] * 1.5, (ab[q][2] - 0.095) * 1.5, (ab[q][3] - 0.095) * 1.5, ab[q][4], ab[q][5], (unsigned char)cc[0], (unsigned char)cc[1], (unsigned char)cc[2], focal); }
    if (nab <= 0) vm_box(o, ax, ay, az, -A, A, -A, A, LEN * 0.52, LEN, (unsigned char)skin[0], (unsigned char)skin[1], (unsigned char)skin[2], focal);      /* the hand end: skin */
    if (nab <= 0) vm_box(o, ax, ay, az, -A, A, -A, A, 0.0, LEN * 0.52, (unsigned char)slv[0], (unsigned char)slv[1], (unsigned char)slv[2], focal);          /* the sleeve */
    VmV hand = vm_add(o, vm_mul(az, LEN * 0.92)); int tool = strstr(item, "axe") || strstr(item, "shovel") || strstr(item, "pick") || strstr(item, "sword") || strstr(item, "hoe");
    if (nmb > 0 && shape[0]) {      /* A REAL GUN MODEL (boxes from obj_boxes_op): placed so the grip sits in the hand (MY, MZ), the muzzle flash at its far end */
        const double MY = s_hold_my, MZ = s_hold_mz; double zmax = 0, ytop = 0; long long gdt = now_ms - swing; int fl = (swing > 0 && gdt >= 0 && gdt < 300); double fi = fl ? 1.0 - (double)gdt / 300.0 : 0.0;
        for (int q = 0; q < nmb; q++) { vm_box(hand, ax, ay, az, mb[q][0], mb[q][1], mb[q][2] + MY, mb[q][3] + MY, mb[q][4] + MZ, mb[q][5] + MZ, mc[q][0], mc[q][1], mc[q][2], focal);
            if (mb[q][5] > zmax) zmax = mb[q][5]; if (mb[q][3] > ytop) ytop = mb[q][3]; }
        if (fl) vm_box(hand, ax, ay, az, -0.04 * (0.6 + fi), 0.04 * (0.6 + fi), MY + ytop - 0.09, MY + ytop - 0.01, zmax + MZ, zmax + MZ + 0.12 + 0.12 * fi, 255, 230, 100, focal);
    } else
    if (shape[0]) {      /* A GUN (rmmc D158 D159; the driver writes shape= from the item's GUN row: pistol, rifle, tube, flame, water): boxes in the hand's frame, a muzzle flash / flame / water jet for the length of the swing */
        long long gdt = now_ms - swing; int fl = (swing > 0 && gdt >= 0 && gdt < 300); double fi = fl ? 1.0 - (double)gdt / 300.0 : 0.0;
        if (!strcmp(shape, "tube")) { vm_box(hand, ax, ay, az, -0.10, 0.10, -0.06, 0.14, -0.30, 0.95, 88, 110, 64, focal); vm_box(hand, ax, ay, az, -0.12, 0.12, -0.08, 0.16, 0.85, 1.00, 50, 60, 40, focal); vm_box(hand, ax, ay, az, -0.03, 0.03, -0.20, -0.06, 0.10, 0.30, 60, 50, 40, focal);
            if (fl) { vm_box(hand, ax, ay, az, -0.16 * (1.2 - fi), 0.16 * (1.2 - fi), 0.0, 0.26, 1.0, 1.0 + 0.5 * (1.3 - fi), 255, 170, 50, focal); vm_box(hand, ax, ay, az, -0.08, 0.08, 0.03, 0.17, 1.0, 1.4, 255, 240, 160, focal); } }
        else if (!strcmp(shape, "rifle")) { vm_box(hand, ax, ay, az, -0.04, 0.04, -0.06, 0.06, -0.20, 0.50, 44, 44, 52, focal); vm_box(hand, ax, ay, az, -0.02, 0.02, 0.0, 0.04, 0.50, 0.95, 150, 154, 164, focal); vm_box(hand, ax, ay, az, -0.025, 0.025, -0.20, -0.06, 0.10, 0.22, 60, 62, 70, focal); vm_box(hand, ax, ay, az, -0.03, 0.03, -0.12, -0.04, -0.15, -0.02, 140, 92, 46, focal);
            if (fl) { double B = BV_FX_BIG; vm_box(hand, ax, ay, az, -0.095 * B * (0.6 + fi), 0.095 * B * (0.6 + fi), -0.045 * B, 0.075 * B, 0.93, 1.05 + 0.12 * B * (0.4 + fi), 255, 160, 40, focal); vm_box(hand, ax, ay, az, -0.045 * B * (0.6 + fi), 0.045 * B * (0.6 + fi), -0.02 * B, 0.05 * B, 0.95, 1.08 + 0.1 * B * (0.4 + fi), 255, 245, 150, focal); } }   /* D268: the pistol flash is EXAGGERATED (an orange halo and a bright core, BV_FX_BIG times the old size); BV_FX_BIG 1.0 gives the old small box */
        else if (!strcmp(shape, "flame")) { vm_box(hand, ax, ay, az, -0.08, 0.08, -0.20, -0.02, -0.12, 0.22, 214, 96, 34, focal); vm_box(hand, ax, ay, az, -0.035, 0.035, -0.03, 0.06, -0.05, 0.60, 44, 44, 52, focal); vm_box(hand, ax, ay, az, -0.045, 0.045, -0.04, 0.07, 0.60, 0.70, 150, 154, 164, focal);
            if (fl) { for (int q = 0; q < 5; q++) { double s0 = 0.70 + 0.18 * q, wd = 0.04 + 0.05 * q; vm_box(hand, ax, ay, az, -wd, wd, -wd * 0.6 + 0.02 * q, wd * 0.9 + 0.03 * q, s0, s0 + 0.2, q % 2 ? 255 : 240, q % 2 ? 214 : 120, q % 2 ? 70 : 30, focal); } } }
        else if (!strcmp(shape, "water")) { vm_box(hand, ax, ay, az, -0.05, 0.05, -0.06, 0.08, -0.10, 0.40, 60, 110, 214, focal); vm_box(hand, ax, ay, az, -0.035, 0.035, -0.02, 0.05, 0.40, 0.62, 150, 196, 250, focal); vm_box(hand, ax, ay, az, -0.03, 0.03, -0.18, -0.06, -0.02, 0.10, 90, 140, 230, focal);
            if (fl) { for (int q = 0; q < 6; q++) { double s0 = 0.62 + 0.2 * q; vm_box(hand, ax, ay, az, -0.025 - 0.01 * q, 0.025 + 0.01 * q, -0.02 - 0.02 * q * q * 0.12, 0.04 - 0.02 * q * q * 0.12, s0, s0 + 0.14, 150, 200, 255, focal); } } }
        else { vm_box(hand, ax, ay, az, -0.04, 0.04, -0.05, 0.06, -0.12, 0.28, 44, 44, 52, focal); vm_box(hand, ax, ay, az, -0.02, 0.02, 0.0, 0.04, 0.28, 0.52, 150, 154, 164, focal); vm_box(hand, ax, ay, az, -0.03, 0.03, -0.17, -0.05, -0.10, 0.06, 140, 92, 46, focal);
            if (fl) { vm_box(hand, ax, ay, az, -0.04 * (0.6 + fi), 0.04 * (0.6 + fi), -0.005, 0.05, 0.52, 0.62 + 0.12 * fi, 255, 230, 100, focal); } }
    } else
    if (tool) { vm_box(hand, ax, ay, az, -0.03, 0.03, -0.03, 0.03, -0.05, 0.50, 120, 85, 45, focal);                                            /* the handle */
        vm_box(hand, ax, ay, az, -0.02, 0.02, 0.05, 0.30, 0.40, 0.55, 165, 170, 175, focal); }                                                  /* the head, across the end of the handle */
    else if (item[0]) { unsigned char r, g, b; bv_hand_color(item, &r, &g, &b); VmV top = vm_add(hand, vm_add(vm_mul(ay, 0.0), vm_mul(az, 0.0)));
        vm_box(top, ax, ay, az, -0.15, 0.15, 0.115, 0.43, -0.05, 0.25, r, g, b, focal); }                                                      /* a block held on the hand */
}

/* Milestone C - 3D-view minimap (BV-HUD-TEXT-OVERLAY-AND-MINIMAP.md
 * §4b). Reuses render_one_frame()'s OWN col_top[][] empty-space-skip
 * precompute (mc-speed-algos.md) - no second scan, no new geometry.
 * One flat block per column at its topmost solid voxel's terrain
 * colour; the possessed/camera-tracked cell gets a bright marker.
 * text_block_h = however tall the text HUD stack already drew (0 if
 * none), so the minimap stacks below it in the same corner instead of
 * overlapping. */
static void bv_draw_minimap(const char *pdl, int pad, int text_top_anchor, int text_right_anchor, int text_block_h) {
    g_mm_hit.valid = 0;
    if (!hud_pdl_int(pdl, "hud_minimap", 1)) return;
    if (g_mm_board_w <= 0 || g_mm_board_h <= 0) return;

    /* independent corner from the text HUD (direct instruction
     * 2026-09-10: "the words should be on the left side, and let hud
     * go to top" - text defaults top-left, minimap keeps its own
     * top-right default). Only stack past the text block when they
     * actually share a corner - otherwise the minimap sits flush at
     * its own pad, same as if no text HUD existed. */
    char mm_anchor[24];
    hud_pdl_str(pdl, "minimap_anchor", mm_anchor, sizeof(mm_anchor), "top-right");
    int top_anchor = !strstr(mm_anchor, "bottom");
    int right_anchor = strstr(mm_anchor, "right") != NULL;
    int same_corner = (top_anchor == text_top_anchor) && (right_anchor == text_right_anchor);
    if (!same_corner) text_block_h = 0;

    double cscale = bv_hud_canvas_scale();
    int px_per_col = hud_pdl_int(pdl, "minimap_px_per_col", 8);
    if (px_per_col < 1) px_per_col = 1;
    int max_px = hud_pdl_int(pdl, "minimap_max_px", 160);
    if (max_px < 8) max_px = 8;
    /* REAL FIX 2026-09-30 (see bv_hud_canvas_scale()'s own header) -
     * max_px used to be a flat pdl constant regardless of the real
     * canvas size, so a small window either overlapped it or (via the
     * caller's own mm_w > g_fw guard) dropped the minimap outright.
     * Scaled down with the same canvas-relative factor the text HUD's
     * pad now uses, so it shrinks to fit instead of vanishing. */
    max_px = (int)(max_px * cscale);
    if (max_px < 24) max_px = 24;
    /* THE MAP IS BIGGER THAN THE DESK (owner 2026-10-27: 'minimap isn't moving view finder to accommodate bigger map ... should have ability to do both'). Two knobs in hud.pdl, both off by default (0 = the old desk-only minimap):
     *   minimap_margin N   show N extra cells on every side of the desk (the land of a 16 x 16 desk with margin 16 is 48 x 48), so the camera and the objects outside the desk are on the map;
     *   minimap_follow 1   show only a window of minimap_view cells (default 24) that follows the camera, clamped to that area, so a big map stays readable at a small size.
     * The size itself is minimap_max_px / minimap_px_per_col as before. */
    int mm_margin = hud_pdl_int(pdl, "minimap_margin", 0); if (mm_margin < 0) mm_margin = 0; if (mm_margin > 64) mm_margin = 64;
    int wx0 = -mm_margin, wy0 = -mm_margin, ww = g_mm_board_w + 2 * mm_margin, wh = g_mm_board_h + 2 * mm_margin;
    if (!g_mk.globe && !g_mk.space && hud_pdl_int(pdl, "minimap_follow", 0) && g_mm_cam_ok) {   /* a space page shows the whole disc like a globe page */
        int view = hud_pdl_int(pdl, "minimap_view", 24); if (view < 4) view = 4;
        int vw = view < ww ? view : ww, vh = view < wh ? view : wh, cx0 = (int)floor(g_mm_cam_x) - vw / 2, cy0 = (int)floor(g_mm_cam_z) - vh / 2;
        if (cx0 < wx0) cx0 = wx0; if (cx0 > wx0 + ww - vw) cx0 = wx0 + ww - vw; if (cy0 < wy0) cy0 = wy0; if (cy0 > wy0 + wh - vh) cy0 = wy0 + wh - vh;
        wx0 = cx0; wy0 = cy0; ww = vw; wh = vh;
    }
    int cellpx = 0, mm_w = 0, mm_h = 0;
    bv_minimap_box(ww, wh, px_per_col, max_px, &mm_w, &mm_h, &cellpx);
    int body_mm = (g_mesh.on && g_mesh.mm_body && g_mesh.blob);      /* a BODY page (mesh.txt minimap=body): the corner map is a portrait box that shows only the body (owner 2026-12-20) */
    if (body_mm) { mm_h = max_px; if (mm_h > g_fh - 2 * pad) mm_h = g_fh - 2 * pad; mm_w = mm_h / 2; cellpx = 0; if (mm_h < 16) return; }
    if (mm_w <= 0 || mm_h <= 0 || mm_w > g_fw || mm_h > g_fh) return;

    int mm_y = top_anchor ? (pad + text_block_h) : (g_fh - pad - mm_h - text_block_h);
    int mm_x = right_anchor ? (g_fw - mm_w - pad) : pad;
    if (mm_x < 0) mm_x = 0;
    if (mm_y < 0) mm_y = 0;
    g_mm_hit.valid = 1; g_mm_hit.x = mm_x; g_mm_hit.y = mm_y; g_mm_hit.w = mm_w; g_mm_hit.h = mm_h; g_mm_hit.cellpx = cellpx;
    g_mm_hit.wx0 = wx0; g_mm_hit.wy0 = wy0; g_mm_hit.ww = ww; g_mm_hit.wh = wh; g_mm_hit.fw = g_fw; g_mm_hit.fh = g_fh; g_mm_hit.pw = g_mm_board_w; g_mm_hit.ph = g_mm_board_h;

    /* Real, new (direct user report: "the minimap is fliped along
     * vertical axis. chicken in on right in minimap but left in real
     * map"). build_camera()'s own real right-vector at the default
     * yaw=180 works out to (-1,0,0) - camera modes 1/2's own actual
     * screen-right points toward DECREASING world x (bv_menu_input.c's
     * own "left arrow is strafing right" fix, same coordinate-
     * handedness property) - a naive col-increases-rightward minimap
     * disagrees with that baseline view. Mirror X below so world x
     * still increases toward screen-right on the minimap, matching
     * what the default 3D view actually shows. Y is untouched - only
     * X was reported/observed flipped. */
    /* Minimap x is NOT mirrored: desk +x is screen-right in every view (ff12bfea7), and the minimap kept the old mirror
     * that matched the pre-flip follow camera, so desk-left items showed on its right (owner 2026-10-08). */

    /* dark backing + 1px light border, same legibility convention as
     * bv_blit_text's own box. A globe desk is a disc: no square plate behind it. */
    if (!g_mk.globe && !g_mk.space) {
    bv_fill_rect(mm_x - 2, mm_y - 2, mm_x + mm_w + 2, mm_y + mm_h + 2, 30, 30, 34);
    bv_fill_rect(mm_x - 2, mm_y - 2, mm_x + mm_w + 2, mm_y - 1, 150, 150, 160);
    bv_fill_rect(mm_x - 2, mm_y + mm_h + 1, mm_x + mm_w + 2, mm_y + mm_h + 2, 150, 150, 160);
    bv_fill_rect(mm_x - 2, mm_y - 2, mm_x - 1, mm_y + mm_h + 2, 150, 150, 160);
    bv_fill_rect(mm_x + mm_w + 1, mm_y - 2, mm_x + mm_w + 2, mm_y + mm_h + 2, 150, 150, 160);
    }

    if (body_mm) {      /* the body only: front silhouette in the skin and garment colours, painted into the dark box; no field, camera cone or dots, and a click on it does nothing */
        g_mm_hit.valid = 0;
        static unsigned char *s_rgb, *s_mask; static unsigned s_ver; static int s_w, s_h; static float s_col[3], s_g[7][3]; static int s_ok;
        if (!s_rgb || s_w != mm_w || s_h != mm_h || s_ver != g_mesh.gpu_ver || memcmp(s_col, g_mesh.col, sizeof s_col) || memcmp(s_g, g_mesh.gcol, sizeof s_g)) {
            free(s_rgb); free(s_mask); s_rgb = (unsigned char *)malloc((size_t)mm_w * mm_h * 3); s_mask = (unsigned char *)malloc((size_t)mm_w * mm_h);
            s_w = mm_w; s_h = mm_h; s_ver = g_mesh.gpu_ver; memcpy(s_col, g_mesh.col, sizeof s_col); memcpy(s_g, g_mesh.gcol, sizeof s_g);
            s_ok = (s_rgb && s_mask) ? bv_mesh_sil(g_mesh.blob, g_mesh.len, mm_w, mm_h, g_mesh.col, g_mesh.gcol, s_rgb, s_mask) : 0;
        }
        if (s_ok) for (int y = 0; y < mm_h; y++) for (int x = 0; x < mm_w; x++) if (s_mask[y * mm_w + x]) {
            unsigned char *p = FB(mm_x + x, mm_y + y); const unsigned char *q = s_rgb + ((size_t)y * mm_w + x) * 3; p[0] = q[0]; p[1] = q[1]; p[2] = q[2]; p[3] = 255;
        }
        return;
    }

    /* Real tile colours (2026-11-16, owner: "why dont i see snow on mini map?" on ark-age and live): one average colour per atlas slot, rebuilt only when the atlas is reloaded
     * (g_mk.id changes on every reload, including a skin swap). A cell paints the colour of its wall tile, else its floor tile; the old flat colours stay as the fallback. */
    static unsigned char s_mm_col[1024][3]; static unsigned char s_mm_has[1024]; static int s_mm_id = -1;
    if ((g_mm_maker || g_mk.globe || g_mk.space) && g_mk.atlas && g_mk.id != s_mm_id) {
        int nt = g_mk.tiles < 1024 ? g_mk.tiles : 1024;
        memset(s_mm_has, 0, sizeof s_mm_has);
        for (int s = 1; s < nt; s++) { int tr, tg, tb; if (bv_minimap_tile_avg(g_mk.atlas, g_mk.aw, g_mk.ah, g_mk.cols, g_mk.tile_px, s, &tr, &tg, &tb)) { s_mm_col[s][0] = (unsigned char)tr; s_mm_col[s][1] = (unsigned char)tg; s_mm_col[s][2] = (unsigned char)tb; s_mm_has[s] = 1; } }
        s_mm_id = g_mk.id;
    }
    /* One sample per output pixel when the page is bigger than the inset. A cell loop at 1px would be the whole 504 page and then get dropped. */
    int samples_x = cellpx > 0 ? ww : mm_w, samples_y = cellpx > 0 ? wh : mm_h;
    for (int row = 0; row < samples_y; row++) {
        for (int col = 0; col < samples_x; col++) {
            int bx, by, x0, y0, x1, y1;
            if (cellpx > 0) {
                bx = wx0 + col; by = wy0 + row;
                x0 = mm_x + col * cellpx; y0 = mm_y + row * cellpx; x1 = x0 + cellpx; y1 = y0 + cellpx;
            } else {
                bx = wx0 + (int)((double)col * (double)ww / (double)mm_w);
                by = wy0 + (int)((double)row * (double)wh / (double)mm_h);
                x0 = mm_x + col; y0 = mm_y + row; x1 = x0 + 1; y1 = y0 + 1;
            }
            unsigned char r, g, b;
            if (g_mk.globe) {
                float dx = (float)bx - (g_mk.w - 1) * 0.5f, dz = (float)by - (g_mk.h - 1) * 0.5f;
                if (dx * dx + dz * dz > 92.f * 92.f) { bv_fill_rect(x0, y0, x1, y1, 3, 4, 10); continue; }
                /* Floor slot is the biome. The wall is stone on every cell, and its atlas average is grey. */
                int slot = 0;
                if (g_mk.cells && bx >= 0 && by >= 0 && bx < g_mk.w && by < g_mk.h)
                    slot = g_mk.cells[((size_t)by * (size_t)g_mk.w + (size_t)bx) * 2];
                if (slot == 2 && ((bx * 7 + by * 3) % 9) == 0) slot = 5;   /* rmmc tree hash: a forest only where the close view also draws one */
                if (slot == 7) { r = 255; g = 26; b = 179; }   /* a placed piece (2026-12-20, place_mark_op): hot pink, a raised pillar in the 3D view */
                else if (slot == 4) { r = 230; g = 237; b = 242; }
                else if (slot == 5) { r = 41; g = 107; b = 46; }
                else if (slot == 2) { r = 61; g = 148; b = 51; }
                else if (slot == 3) { r = 194; g = 173; b = 102; }
                else if (slot == 1) { r = 26; g = 82; b = 158; }
                else { r = 13; g = 41; b = 97; }
                bv_fill_rect(x0, y0, x1, y1, r, g, b);
                continue;
            }
            if (bx < 0 || by < 0 || bx >= g_mm_board_w || by >= g_mm_board_h) { r = 12; g = 12; b = 24; }
            else if ((g_mm_maker || g_mk.globe || g_mk.space) && g_mk.cells && bx < g_mk.w && by < g_mk.h) {
                unsigned short fl = g_mk.cells[((size_t)by * (size_t)g_mk.w + (size_t)bx) * 2];
                unsigned short wl = g_mk.cells[((size_t)by * (size_t)g_mk.w + (size_t)bx) * 2 + 1];
                if (!fl && !wl) { if (g_mk.space) { r = 3; g = 4; b = 10; } else { r = 90; g = 150; b = 210; } }   /* a space page: empty cell = space, like the globe disc */
                else if (s_mm_id == g_mk.id && bv_cell_top_slot(fl, wl) < 1024 && s_mm_has[bv_cell_top_slot(fl, wl)]) { int sl = bv_cell_top_slot(fl, wl); r = s_mm_col[sl][0]; g = s_mm_col[sl][1]; b = s_mm_col[sl][2]; }
                else if (wl) { r = 150; g = 100; b = 60; }
                else { r = 70; g = 160; b = 55; }
                /* 2026-12-23 (owner: why is the map not drawing on the minimap): Doom's wall and floor atlas averages are both near-black (measured: floor 55,49,38 vs wall 52,52,52), so the walls were invisible. A DARK wall cell is lightened so it reads against the floor; a bright wall (rmmc, Teario) is left exactly as it was. */
                if (wl && fl && (int)r + (int)g + (int)b < 270) { r = (unsigned char)(r + 110 > 255 ? 255 : r + 110); g = (unsigned char)(g + 110 > 255 ? 255 : g + 110); b = (unsigned char)(b + 110 > 255 ? 255 : b + 110); }
            } else if (!g_mm_col_top || g_mm_col_top[by][bx] < 0 || !g_mm_board3d) { r = 18; g = 18; b = 22; }
            else {
                char glyph = g_mm_board3d[g_mm_col_top[by][bx]][by][bx];
                const TerrainLegendEntry *le = terrain_legend_lookup(glyph);
                if (le) { r = le->r; g = le->g; b = le->b; } else { r = 110; g = 110; b = 110; }
            }
            bv_fill_rect(x0, y0, x1, y1, r, g, b);
        }
    }

    /* Real, new (direct user report: "xelector player, trees and
     * chicken should all be on minimap. whats up?" - the marker below
     * used to be a single cell, hero-or-selector only, so every OTHER
     * live thing on the board was invisible). Draw every placed
     * phymoji world entity (trees, chickens, ...) as a small inset dot
     * - same kind classification write_pick_txt() already uses
     * (strstr on entity_id) - so the minimap and the "pick" HUD line
     * agree on what something is. Dots first (smallest, most numerous,
     * most likely to be UNDER something), xelector next, hero/player
     * LAST so it always wins visually when things overlap one cell. */
    int inset = cellpx / 4; if (inset < 1) inset = 1;
    int dot = cellpx - inset * 2; if (dot < 1) dot = 1;
    for (int i = 0; i < g_phymoji_world_entity_count; i++) {
        PhymojiWorldEntity *e = &g_phymoji_world_entities[i];
        if (e->x < wx0 || e->x >= wx0 + ww || e->y < wy0 || e->y >= wy0 + wh) continue;
        unsigned char r, g, b;
        if (strstr(e->entity_id, "chicken"))     { r = 235; g = 205; b = 70; }  /* yellow */
        else if (strstr(e->entity_id, "tree"))   { r = 18;  g = 80;  b = 24; }  /* dark forest green - direct report: too close to grass at (90,170,60) */
        else                                      { r = 225; g = 225; b = 225; } /* generic - light grey */
        int exi = 0, eyi = 0; bv_minimap_dot((double)e->x, (double)wx0, ww, mm_w, cellpx, &exi); bv_minimap_dot((double)e->y, (double)wy0, wh, mm_h, cellpx, &eyi);
        int cx = mm_x + exi + (cellpx > 0 ? inset : 0), cy = mm_y + eyi + (cellpx > 0 ? inset : 0);
        bv_fill_rect(cx, cy, cx + dot, cy + dot, r, g, b);
    }

    /* RIG TOKENS (2026-11-26, owner: "add ava to the level and mini map so i can easily find and posses her"): every rig:<name> event row of the shown desk is a 5 px marker in ITS OWN row colour (the r g b of its events.txt
     * line: data, so each character is findable at a glance) with a dark outline, above the faint generic dots. The same events the game drives and the keys [ and ] cycle through. */
    for (int ri = 0; ri < g_mk.ev_n; ri++) {
        if (strncmp(g_mk.ev[ri].name, "rig:", 4)) continue;
        if (g_mk.ev[ri].x < wx0 || g_mk.ev[ri].x >= wx0 + ww || g_mk.ev[ri].y < wy0 || g_mk.ev[ri].y >= wy0 + wh) continue;
        int mxi = 0, myi = 0; bv_minimap_dot((double)g_mk.ev[ri].x, (double)wx0, ww, mm_w, cellpx, &mxi); bv_minimap_dot((double)g_mk.ev[ri].y, (double)wy0, wh, mm_h, cellpx, &myi);
        int mx = mm_x + mxi - 2, my = mm_y + myi - 2; if (mx < mm_x + 1) mx = mm_x + 1; if (my < mm_y + 1) my = mm_y + 1; if (mx > mm_x + mm_w - 6) mx = mm_x + mm_w - 6; if (my > mm_y + mm_h - 6) my = mm_y + mm_h - 6;
        bv_fill_rect(mx - 1, my - 1, mx + 6, my + 6, 20, 20, 20);
        bv_fill_rect(mx, my, mx + 5, my + 5, g_mk.ev[ri].r, g_mk.ev[ri].g, g_mk.ev[ri].b);
    }

    /* xelector (the board's own targeting cursor, distinct from the
     * hero/player and from bv_draw_hud's plain "pos" selector) - cyan,
     * full cell so it's easy to find even off the player. */
    if (g_xelector_present && g_xelector_x >= wx0 && g_xelector_x < wx0 + ww &&
        g_xelector_y >= wy0 && g_xelector_y < wy0 + wh) {
        int cx0 = 0, cy0 = 0; bv_minimap_dot((double)g_xelector_x, (double)wx0, ww, mm_w, cellpx, &cx0); bv_minimap_dot((double)g_xelector_y, (double)wy0, wh, mm_h, cellpx, &cy0);
        int cx = mm_x + cx0, cy = mm_y + cy0, cw = cellpx > 0 ? cellpx : 3;
        bv_fill_rect(cx, cy, cx + cw, cy + cw, 80, 220, 255);
    }

    /* the desk's own edge when the map is bigger than it, and the voxel pieces (asteroids, other ships) as boxes in their average colour, lightened so they read on the dark space */
    if (ww != g_mm_board_w || wh != g_mm_board_h || wx0 != 0 || wy0 != 0) {
        int ex0 = 0, ey0 = 0, ex1 = 0, ey1 = 0;
        bv_minimap_dot(0, (double)wx0, ww, mm_w, cellpx, &ex0); bv_minimap_dot(0, (double)wy0, wh, mm_h, cellpx, &ey0);
        bv_minimap_dot((double)g_mm_board_w, (double)wx0, ww, mm_w, cellpx, &ex1); bv_minimap_dot((double)g_mm_board_h, (double)wy0, wh, mm_h, cellpx, &ey1);
        for (int t = ex0; t <= ex1; t++) { if (t >= 0 && t < mm_w) { if (ey0 >= 0 && ey0 < mm_h) bv_fill_rect(mm_x + t, mm_y + ey0, mm_x + t + 1, mm_y + ey0 + 1, 70, 70, 90); if (ey1 >= 0 && ey1 < mm_h) bv_fill_rect(mm_x + t, mm_y + ey1, mm_x + t + 1, mm_y + ey1 + 1, 70, 70, 90); } }
        for (int t = ey0; t <= ey1; t++) { if (t >= 0 && t < mm_h) { if (ex0 >= 0 && ex0 < mm_w) bv_fill_rect(mm_x + ex0, mm_y + t, mm_x + ex0 + 1, mm_y + t + 1, 70, 70, 90); if (ex1 >= 0 && ex1 < mm_w) bv_fill_rect(mm_x + ex1, mm_y + t, mm_x + ex1 + 1, mm_y + t + 1, 70, 70, 90); } }
    }
    for (int vk = 0; vk < g_veh_cnt; vk++) {
        VehPiece *V = &g_veh[vk]; long sr = 0, sg = 0, sb = 0; for (int q = 0; q < V->n; q++) { sr += V->vox[q].r; sg += V->vox[q].g; sb += V->vox[q].b; } if (V->n <= 0) continue;
        int rr = (int)(sr / V->n) + 40, gg = (int)(sg / V->n) + 40, bb = (int)(sb / V->n) + 40; if (rr > 255) rr = 255; if (gg > 255) gg = 255; if (bb > 255) bb = 255;
        int bx0 = 0, by0 = 0, bx1 = 0, by1 = 0;
        bv_minimap_dot(V->x, (double)wx0, ww, mm_w, cellpx, &bx0); bv_minimap_dot(V->y, (double)wy0, wh, mm_h, cellpx, &by0);
        bv_minimap_dot(V->x + V->sx, (double)wx0, ww, mm_w, cellpx, &bx1); bv_minimap_dot(V->y + V->sy, (double)wy0, wh, mm_h, cellpx, &by1);
        if (bx1 <= 0 || by1 <= 0 || bx0 >= mm_w || by0 >= mm_h) continue; if (bx0 < 0) bx0 = 0; if (by0 < 0) by0 = 0; if (bx1 > mm_w) bx1 = mm_w; if (by1 > mm_h) by1 = mm_h; if (bx1 - bx0 < 2) bx1 = bx0 + 2; if (by1 - by0 < 2) by1 = by0 + 2;
        bv_fill_rect(mm_x + bx0, mm_y + by0, mm_x + bx1, mm_y + by1, (unsigned char)rr, (unsigned char)gg, (unsigned char)bb);
    }

    /* CAMERA: a bright yellow dot (dark outline) at the eye, clamped onto the minimap when the camera is outside the desk, and two yellow rays at +-half the field of view along the ground direction it faces,
     * clipped to the minimap. Drawn under the hero cell so "you" stays visible. */
    if (g_mm_cam_ok) {
        int exi = 0, ezi = 0;
        int outside = bv_minimap_dot(g_mm_cam_x, (double)wx0, ww, mm_w, cellpx, &exi) | bv_minimap_dot(g_mm_cam_z, (double)wy0, wh, mm_h, cellpx, &ezi);
        double ex = (double)exi, ez = (double)ezi;
        double half = g_fov_deg * M_PI_LOCAL / 360.0, len = (mm_w > mm_h ? mm_w : mm_h) * 0.55;
        for (int side = -1; side <= 1; side += 2) {
            double a = side * half, ca = cos(a), sa = sin(a), rx = g_mm_cam_dx * ca - g_mm_cam_dz * sa, rz = g_mm_cam_dx * sa + g_mm_cam_dz * ca;
            for (double t = 2; t < len; t += 0.7) { int px = mm_x + (int)(ex + rx * t), py = mm_y + (int)(ez + rz * t); if (px < mm_x || py < mm_y || px >= mm_x + mm_w || py >= mm_y + mm_h) break; bv_fill_rect(px, py, px + 1, py + 1, 255, 240, 0); } }
        int dxp = mm_x + (int)ex, dyp = mm_y + (int)ez, rr = outside ? 3 : 2;
        bv_fill_rect(dxp - rr - 1, dyp - rr - 1, dxp + rr + 2, dyp + rr + 2, 20, 20, 20); bv_fill_rect(dxp - rr, dyp - rr, dxp + rr + 1, dyp + rr + 1, 255, 240, 0);
    }

    /* hero/player - red, drawn last (on top of everything else). Falls
     * back to the plain selector cursor when there's no hero at all,
     * so the minimap always shows at least one "you are here" cell -
     * matches bv_draw_hud's own "poss"/"pos" line convention. */
    int mark_x = g_hero_present ? g_hero_x : g_mm_selx;
    int mark_y = g_hero_present ? g_hero_y : g_mm_sely;
    if (mark_x >= wx0 && mark_x < wx0 + ww && mark_y >= wy0 && mark_y < wy0 + wh) {
        int hx = 0, hy = 0; bv_minimap_dot((double)mark_x, (double)wx0, ww, mm_w, cellpx, &hx); bv_minimap_dot((double)mark_y, (double)wy0, wh, mm_h, cellpx, &hy);
        int cx = mm_x + hx, cy = mm_y + hy, cw = cellpx > 0 ? cellpx : 3;
        bv_fill_rect(cx, cy, cx + cw, cy + cw, 255, 70, 70);
    }
}

/* FNV1a-64 over the finished framebuffer - same digest discipline
 * khtpm_core_render.c's own frame-history receipts use for their own
 * canonical frame text (kh_fnv1a64), so a text-only agent gets the SAME
 * "did the picture really change" guarantee for the engine's 3D content
 * that it already gets for chrome. Kept as its own local copy (no
 * cross-.c linking, per house standards) rather than importing khtpm's. */
static unsigned long long bv_fnv1a64(const unsigned char *p, size_t n) {
    unsigned long long h = 1469598103934665603ULL;
    for (size_t i = 0; i < n; i++) { h ^= (unsigned long long)p[i]; h *= 1099511628211ULL; }
    return h;
}

/* Real, new (BV-HUD-TEXT-OVERLAY-AND-MINIMAP.md §"dead code" follow-up,
 * direct user report: "make sure its all very legit" - khtpm's own
 * frame-history receipts describe chrome ONLY, kh_receipt_objects_walk
 * skips the <canvas> element itself, so a blind/non-PNG agent had ZERO
 * text description of what the 3D engine was actually showing). Written
 * every frame right alongside the RGBA overlay, same file, same root -
 * a text-only agent can read this instead of decoding rgb_frame_3d_
 * overlay.raw. Cheap: one snprintf'd buffer, one atomic write. */
/* A page stays one map in memory (Doom). The GPU rasterizes an
 * 8-chunk window around the eye (Minecraft render distance). Fog
 * ends at 48, and 8*16 is 128, so the eye stays inside the fog ball
 * until the window steps a chunk. A map that already fits is drawn
 * whole, origin 0. Camera yaw, pitch, and the stored eye are not
 * written. The GPU copy of the eye moves with the window. */
#define BV_VIEW_CHUNK 16
#define BV_VIEW_DIM   512      /* a page up to 512 on a side is drawn whole. 256 cut the 504-wide centroid live page down to a corner window. */
static int g_view_ox, g_view_oy, g_view_w, g_view_h;

static int bv_snap_chunk(int v) {
    if (v >= 0) return (v / BV_VIEW_CHUNK) * BV_VIEW_CHUNK;
    return -(((-v + BV_VIEW_CHUNK - 1) / BV_VIEW_CHUNK) * BV_VIEW_CHUNK);
}

static char g_dbg_big[3000];   /* scene_fgrp_<n> lines for scene_report (the group diagnostic) */
static void bv_view_window(int map_w, int map_h, double eye_x, double eye_z,
                           int *ox, int *oy, int *vw, int *vh) {
    if (map_w < 1) map_w = 1;
    if (map_h < 1) map_h = 1;
    if (map_w <= BV_VIEW_DIM && map_h <= BV_VIEW_DIM) {
        *ox = 0; *oy = 0; *vw = map_w; *vh = map_h;
        return;
    }
    int oc = 0, orow = 0;
    if (map_w > BV_VIEW_DIM) {
        oc = bv_snap_chunk((int)eye_x - BV_VIEW_DIM / 2);
        if (oc < 0) oc = 0;
        if (oc > map_w - BV_VIEW_DIM) oc = map_w - BV_VIEW_DIM;
    }
    if (map_h > BV_VIEW_DIM) {
        orow = bv_snap_chunk((int)eye_z - BV_VIEW_DIM / 2);
        if (orow < 0) orow = 0;
        if (orow > map_h - BV_VIEW_DIM) orow = map_h - BV_VIEW_DIM;
    }
    *ox = oc; *oy = orow;
    *vw = map_w - oc; if (*vw > BV_VIEW_DIM) *vw = BV_VIEW_DIM;
    *vh = map_h - orow; if (*vh > BV_VIEW_DIM) *vh = BV_VIEW_DIM;
}

static void bv_write_scene_receipt(const char *game_root, int board_w, int board_h, int z_count,
                                   int current_z, int selx, int sely,
                                   int camera_mode, int cam_yaw, int cam_pitch,
                                   double eye_x, double eye_y, double eye_z,
                                   unsigned long long overlay_digest) {
    if (!game_root || !game_root[0]) return;
    time_t now = time(NULL);
    char iso[40];
    strftime(iso, sizeof(iso), "%Y-%m-%dT%H:%M:%SZ", gmtime(&now));

    char *buf = NULL; size_t len = 0;
    FILE *r = open_memstream(&buf, &len);
    if (!r) return;
    fprintf(r, "receipt_type=bv_x3d_scenesnapshot\n");
    fprintf(r, "generated_by=bv_render_3d\n");
    fprintf(r, "generated_at_iso_utc=%s\n", iso);
    fprintf(r, "generated_at_epoch=%ld\n", (long)now);
    fprintf(r, "viewport_w=%d\nviewport_h=%d\n", g_fw, g_fh);
    fprintf(r, "board_w=%d\nboard_h=%d\nz_count=%d\n", board_w, board_h, z_count);
    fprintf(r, "view_ox=%d\nview_oy=%d\nview_w=%d\nview_h=%d\n",
            g_view_ox, g_view_oy, g_view_w, g_view_h);
    fprintf(r, "current_z=%d\n", current_z);
    fprintf(r, "selector_x=%d\nselector_y=%d\n", selx, sely);
    fprintf(r, "camera_mode=%d\ncam_yaw=%d\ncam_pitch=%d\n", camera_mode, cam_yaw, cam_pitch);
    fprintf(r, "cam_eye_x=%.2f\ncam_eye_y=%.2f\ncam_eye_z=%.2f\n", eye_x, eye_y, eye_z);
    fprintf(r, "hero_present=%d\n", g_hero_present);
    if (g_hero_present) fprintf(r, "hero_x=%d\nhero_y=%d\nhero_z=%d\n", g_hero_x, g_hero_y, g_hero_z);
    fprintf(r, "xelector_present=%d\n", g_xelector_present);
    if (g_xelector_present)
        fprintf(r, "xelector_x=%d\nxelector_y=%d\nxelector_z=%d\npossessed_id=%s\n",
                g_xelector_x, g_xelector_y, g_xelector_z,
                g_xelector_possessed_id[0] ? g_xelector_possessed_id : ".");
#ifdef BV_TEST_HOOKS   /* D119 test only: the cell of the DRAWN event row named like the possessed token (g_mk.ev, what the car is drawn from) */
    for (int i = 0; i < g_mk.ev_n; i++) if (g_xelector_possessed_id[0] && !strcmp(g_mk.ev[i].name, g_xelector_possessed_id)) { fprintf(r, "drawn_token_x=%d\ndrawn_token_y=%d\n", g_mk.ev[i].x, g_mk.ev[i].y); break; }
#endif
    {
        char pickp[PATH_BUF], kind[32] = "-", id[64] = "-";
        snprintf(pickp, sizeof(pickp), "%s/pieces/display/pick.txt", game_root);
        read_kv_str(pickp, "kind", kind, sizeof(kind));
        read_kv_str(pickp, "id", id, sizeof(id));
        fprintf(r, "pick_kind=%s\npick_id=%s\n", kind[0] ? kind : "-", id[0] ? id : "-");
    }
    int ne = g_phymoji_world_entity_count;
    if (ne > 16) ne = 16; /* cap, matches pchq_board_projector.c's own emit_entities() cap */
    fprintf(r, "n_entities=%d\n", ne);
    for (int i = 0; i < ne; i++) {
        PhymojiWorldEntity *e = &g_phymoji_world_entities[i];
        fprintf(r, "entity_%d_id=%s\nentity_%d_x=%d\nentity_%d_y=%d\nentity_%d_z=%d\n",
                i, e->entity_id, i, e->x, i, e->y, i, e->z);
    }
    fprintf(r, "overlay_checksum_fnv1a64=0x%016llx\n", overlay_digest);
    fclose(r);

    char path[PATH_BUF];
    snprintf(path, sizeof(path), "%s/pieces/display/scene_receipt.pdl", game_root);
    write_file_atomic(path, buf, len);
    free(buf);
}

/* REAL, NEW 2026-08-04, xyz-ngn-plan.md §2/§2b (piececraft-xyz's own
 * real day/night orbital plan, Step 1) - the sun's own real ELLIPTICAL
 * orbit ("long oval", direct instruction: "sun should be close to our
 * planet during day and orbit far away at night") driven by the SAME
 * real world clock pc_clock_daemon.c now advances continuously
 * (game_time_epoch_sec). Real ellipse: local_x = cos*a, local_z =
 * sin*b (b < a - a REAL stretched oval, not a circle) - this shape is
 * kept for later real Step 1c work (actually rendering a visible sun
 * OBJECT positioned along this same real orbit, "close in the sky
 * during day, far away at night").
 *
 * REVISED 2026-08-04, direct user correction ("day night is cycling
 * too fast... we should use the normal calendar and 24 hours, 12
 * light 12 dark"): brightness itself no longer comes from orbital
 * DISTANCE (§2b's original approach never guaranteed an even light/
 * dark split - the ellipse's own real geometry makes "near" and "far"
 * spend unequal fractions of the cycle, by design, for a genuinely
 * elliptical ORBIT shape). Real, clean fix: a full cycle is now a real
 * 24 GAME-HOUR calendar day (86400 game-seconds, matching game_
 * datetime's own real %H:%M display exactly - hour 12 = solar noon),
 * and brightness is a real sine curve over hour-of-day - guarantees an
 * EXACT 12h light / 12h dark split (crosses zero at exactly 06:00 and
 * 18:00), independent of the orbit's own real position/shape. */
#define SUN_PERIOD_SECONDS 86400.0  /* one real 24-GAME-hour calendar day, matching game_datetime's own %H:%M */
#define SUN_ORBIT_A 40.0            /* real semi-major axis (far reach) - for later Step 1c sun-object rendering, not brightness */
#define SUN_ORBIT_B 6.0             /* real semi-minor axis (close reach) - for later Step 1c sun-object rendering, not brightness */

static double compute_sun_light_level(long long game_epoch_sec) {
    double t = fmod((double)game_epoch_sec, SUN_PERIOD_SECONDS);
    if (t < 0) t += SUN_PERIOD_SECONDS;
    /* hour_of_day 0 = midnight, 12 = solar noon (peak brightness),
     * matching a real calendar exactly. sin() naturally crosses zero
     * at exactly the 1/4 and 3/4 points of the period (06:00/18:00),
     * giving a real, exact 12h/12h split with no separate threshold to
     * tune. */
    double angle = (t / SUN_PERIOD_SECONDS) * 2.0 * M_PI_LOCAL - (M_PI_LOCAL / 2.0);
    double sun_height = sin(angle); /* -1 at midnight, +1 at solar noon */
    double level = sun_height;
    if (level < 0.0) level = 0.0;
    if (level > 1.0) level = 1.0;
    return level;
}

/* Real, cheap 3-stop linear interpolation (xyz-ngn-plan.md §3) - day
 * blue -> sunset orange -> night navy, driven by the real sun_light_
 * level above instead of the plan doc's own original angle-based
 * placeholder. */
static void clear_sky(double sun_light_level) {
    unsigned char r, g, b;
    if (sun_light_level >= 0.6) {
        double f = (sun_light_level - 0.6) / 0.4; /* 0.6..1.0 -> 0..1 */
        if (f > 1.0) f = 1.0;
        r = (unsigned char)(255 + f * (135 - 255));
        g = (unsigned char)(150 + f * (180 - 150));
        b = (unsigned char)(90 + f * (220 - 90));
    } else if (sun_light_level >= 0.1) {
        double f = (sun_light_level - 0.1) / 0.5; /* 0.1..0.6 -> 0..1 */
        r = (unsigned char)(10 + f * (255 - 10));
        g = (unsigned char)(15 + f * (150 - 15));
        b = (unsigned char)(40 + f * (90 - 40));
    } else {
        double f = sun_light_level / 0.1; /* 0..0.1 -> 0..1 */
        if (f < 0.0) f = 0.0;
        r = (unsigned char)(10 * f);
        g = (unsigned char)(15 * f);
        b = (unsigned char)(40 * f);
    }
    for (int y = 0; y < g_fh; y++)
        for (int x = 0; x < g_fw; x++) {
            unsigned char *p = FB(x, y);
            p[0] = r; p[1] = g; p[2] = b; p[3] = 255;
        }
}

/* --- camera --- */
typedef struct {
    Vec3 eye, forward, right, up;
    double focal;
} Camera;

static Camera build_camera(int camera_mode, double yaw_deg, double pitch_deg,
                            double pan_x, double pan_y, double pan_z, double z_level,
                            double anchor_x, double anchor_z, double anchor_h,
                            double fp_face_dist, double fp_eye_height,
                            double tp_distance, double tp_height,
                            double tp_look_down_deg) {
    Camera cam;
    double yaw = yaw_deg * M_PI_LOCAL / 180.0;
    /* REAL FIX 2026-08-04, direct user report ("3rd person needs to
     * angle down to see the entity, but still look forward - currently
     * just above and straight forward"): mode 2 sits the eye BEHIND
     * and ABOVE the anchor (tp_distance/tp_height, real position-only
     * offsets) but the LOOK DIRECTION used to come from the exact same
     * shared pitch every other mode uses (r/t-adjustable, default a
     * near-level ~6deg) - correct for first-person (eye is basically AT
     * the subject), wrong for third-person (eye is elevated behind the
     * subject, so level pitch looks out over their head into the
     * distance instead of down at them). Real, config-driven fix: mode
     * 2 gets a real additive downward tilt on TOP of the user's own
     * real r/t pitch control (not a replacement for it) - yaw still
     * drives which way "forward" is, only the vertical look angle
     * changes for this one mode. */
    /* dir.y = sin(pitch) below - positive pitch looks UP in this
     * engine's own convention, so tp_look_down_deg (a positive, human-
     * friendly "look down by N degrees" config value) is SUBTRACTED,
     * not added. */
    double effective_pitch_deg = pitch_deg - (camera_mode == 2 ? tp_look_down_deg : 0.0);
    double pitch = effective_pitch_deg * M_PI_LOCAL / 180.0;

    Vec3 dir;
    dir.x = cos(pitch) * sin(yaw);
    dir.y = sin(pitch);
    dir.z = cos(pitch) * cos(yaw);
    cam.forward = v3_norm(dir);

    if (camera_mode == 1) {
        /* REAL FIX 2026-08-04, direct user report ("first person camera
         * is still stuck in body, move it out more till its right"):
         * even after the real anchor_h fix (bv_render_3d.c's own
         * main(), same session - eye height was landing inside the
         * solid ground block), sitting the eye EXACTLY at the anchor
         * cell's own center is still a real edge case (any voxel that
         * happens to occupy that exact cell/height, real or a rounding
         * sliver near a face boundary, fills the view). Real, larger
         * margin: +1.5 height (was +0.9 - a full half-block further
         * clear of the ground/hero's own cell) PLUS a small real
         * forward nudge in the camera's own facing direction (so the
         * eye isn't dead-center in its own cell at all, sitting instead
         * nearer the cell's forward edge) - both real, generous safety
         * margins, not just a minimal fix. */
        if (g_fp_head_ok && g_fp_age <= 2) { cam.eye.x = g_fp_head[0] + fp_face_dist * sin(yaw) + pan_x; cam.eye.y = g_fp_head[1]; cam.eye.z = g_fp_head[2] + fp_face_dist * cos(yaw) + pan_z; }   /* the eye IS the body's head (the one-frame lag is invisible) */
        else {
        cam.eye.x = anchor_x + fp_face_dist * sin(yaw) + pan_x;
        cam.eye.y = anchor_h + fp_eye_height + z_level * 2.0;
        cam.eye.z = anchor_z + fp_face_dist * cos(yaw) + pan_z;
        }
        g_fp_age++;
    } else if (camera_mode == 2) {
        /* w/a/s/d pan + c/v height offset the follow-camera in modes 1/2
         * too (direct instruction 2026-09-09 - wasd in every mode). */
        cam.eye.x = anchor_x - tp_distance * sin(yaw) + pan_x;
        cam.eye.y = anchor_h + tp_height + z_level * 2.0;
        cam.eye.z = anchor_z - tp_distance * cos(yaw) + pan_z;
    } else if (camera_mode == 3) {
        /* REAL FIX 2026-08-03, direct user report ("zx xelector movement
         * shouldn't move camera, thats a bug") - real precedent checked
         * (mutaclysm's own dox/ctrl-legend.md: "z/x = Hero Z level",
         * "c/v = Camera Z level", explicitly TWO SEPARATE axes). Modes
         * 3/4 are free-roam/bird's-eye - a genuinely DETACHED camera,
         * meant to be controlled only by wasd/c/v, never by wherever
         * the xelector/hero happens to be. anchor_h (mirrors current_z,
         * which z/x writes) used to be added into eye.y here too - so
         * moving the xelector vertically silently dragged the free
         * camera's own height along with it, exactly the reported bug.
         * Real fix: modes 3/4 build eye.y from z_level (c/v) ALONE, a
         * fixed base height, no anchor_h term - matches real precedent
         * exactly (these are the "all modes" c/v axis, not the z/x
         * hero axis). Modes 1/2 correctly KEEP anchor_h (first/third-
         * person are meant to follow the possessed/xelector position -
         * that's real, intended behavior, not this bug). */
        cam.eye.x = anchor_x + pan_x; cam.eye.y = 12.0 + z_level * 2.0; cam.eye.z = anchor_z + pan_z;
    } else { /* 4: bird's-eye, ABSOLUTE map coords - camera detached from any anchor */
        cam.eye.x = pan_x; cam.eye.y = (g_bird_h > 0.0 ? g_bird_h : 12.0) + z_level * 2.0; cam.eye.z = pan_y;
    }

    /* Two empirically-verified-correct branches (2026-08-02, see
     * &.widgits/view-vs-muta.md) - a single shared cross-product
     * ordering cannot produce a right-side-up, non-mirrored image for
     * BOTH near-vertical (bird's-eye) and near-horizontal (FPS-style)
     * pitch; each needs its own verified operand order. Do not
     * "simplify" this to one formula without re-verifying both cases
     * against a controlled test board (see view-vs-muta.md for the
     * methodology) - two earlier single-formula attempts each fixed
     * one case while silently breaking the other. */
    Vec3 right, up;
    if (fabs(cam.forward.y) > 0.999) {
        Vec3 fallback_up = { 0, 0, 1 };
        right = v3_norm(v3_cross(fallback_up, cam.forward));
        up = v3_norm(v3_cross(right, cam.forward));
        /* Every ray (CPU, GPU, click pick) mirrors screen x so desk +x lands on the right (ff12bfea7, written for the
         * follow camera, whose cross product puts +x on the left). This branch already had +x on the right, so that
         * mirror put the whole top-down picture backwards: desk-left items showed on the right of pc-hq (owner
         * 2026-10-08). Negate right here so the mirror lands it correctly; up stays as computed. */
        right = v3_scale(right, -1.0);
    } else {
        Vec3 world_up = { 0, 1, 0 };
        right = v3_norm(v3_cross(world_up, cam.forward));
        up = v3_norm(v3_cross(cam.forward, right));
    }
    cam.right = right;
    cam.up = up;
    if (camera_mode == 2 && g_tp_shoulder != 0.0)   /* D262: over-the-shoulder, the eye moves sideways and the look direction stays parallel: the hero sits off-centre, the crosshair centre is free */
        cam.eye = v3_add(cam.eye, v3_scale(right, -g_tp_shoulder));   /* `right` here is the engine's mirrored vector: -shoulder puts a POSITIVE tp_shoulder on the hero's RIGHT (calibrated by photo 2026-12-22) */
    if (camera_mode == 2 && g_tp_lift != 0.0)   /* tp_lift: the figure rises on screen (clear of the hotbar); sign calibrated by photo */
        cam.eye = v3_add(cam.eye, v3_scale(up, -g_tp_lift));

    double fov_rad = g_fov_deg * M_PI_LOCAL / 180.0;
    cam.focal = (g_fh / 2.0) / tan(fov_rad / 2.0);
    return cam;
}

/* Last frame's camera and floor, so a click can update the debug
 * line without waiting for the next full raymarch. */
static char (*g_click_board)[MAX_BOARD_DIM][MAX_BOARD_DIM];
static int g_click_bw, g_click_bh, g_click_zc;
static int g_click_z, g_click_sx, g_click_sy;
static Camera g_click_cam;
static int g_click_ready;
static char g_click_focus[PATH_BUF];

/* One canvas click -> one voxel. khtpm writes
 * #.desktop/pchq_canvas_click.txt as "cx cy cw ch". World axes match
 * the rasterizer: world (X, Y, Z) = (grid_x, height, grid_y). */
static int g_pick_maker = 0, g_pick_mw = 0, g_pick_mh = 0;
static int g_pick_cw = 0, g_pick_ch = 0;      /* the canvas size of the last click (for the round-trip check) */      /* 2026-11-04: a painted (maker) map has no solid voxels to hit: the click is a ray against the floor plane (top = world Y 1.0) inside the map's w x h */
/* GLOBE PICK (2026-12-21, owner: "ray miss is a bad error", he had the whole Earth on screen): a globe page is drawn by the GPU shader and its columns are not in board3d, so the voxel walk found nothing. The frame loop publishes the globe centre/radius here; a click that the walk misses is intersected with the sea-level shell and named by the SAME cell rule as the shader (floor of x,z + 0.5). */
static int g_pick_globe = 0;
static double g_pick_gc[4];
/* the sea-level shell of the globe page: ray (o + t d, pick coordinates column, row, up) -> the cell the shader would paint there; 0 = the ray misses the globe */
static int bv_globe_pick(double ox, double oy, double oz, double dx, double dy, double dz, int *hx, int *hy) {
    /* the shader's own order (bv_raymarch.frag, globe block): hit the outer shell (R + 2.2), name the cell, re-hit at that tile's height (R + bh), up to 4 passes; a refine that misses keeps the hit before it. Near the limb a fixed radius is several cells off. */
    if (!g_pick_globe) return 0;
    double R0 = g_pick_gc[3], Rt = R0 + 2.2;
    double lx = ox - g_pick_gc[0], ly = oy - g_pick_gc[2], lz = oz - g_pick_gc[1];
    int ok = 0, gx = 0, gy = 0;
    for (int k = 0; k < 4; k++) {
        double bq = lx * dx + ly * dy + lz * dz, cq = lx * lx + ly * ly + lz * lz - Rt * Rt, disc = bq * bq - cq;
        if (disc < 0) break;
        double ts = -bq - sqrt(disc);
        if (ts < 0) ts = -bq + sqrt(disc);
        if (ts <= 0) break;
        gx = (int)floor(ox + dx * ts + 0.5); gy = (int)floor(oy + dy * ts + 0.5); ok = 1;
        double bh = 0.0;
        if (g_mk.cells && gx >= 0 && gy >= 0 && gx < g_mk.w && gy < g_mk.h) {
            unsigned tl = g_mk.cells[((size_t)gy * g_mk.w + gx) * 2];
            bh = tl == 7 ? 9.0 : tl == 4 ? 6.0 : tl == 5 ? 4.5 : tl == 2 ? 3.2 : tl == 3 ? 1.4 : 0.0;
            if (g_mk.gpal_on) bh = g_mk.gpal[tl < 8 ? tl : 7][3];
        }
        Rt = R0 + bh;
    }
    if (!ok || gx < 0 || gy < 0) return 0;
    *hx = gx; *hy = gy;
    return 1;
}
static int bv_ray_click(const char *house, const Camera *cam,
                        char board3d[MAX_VOXEL_Z][MAX_BOARD_DIM][MAX_BOARD_DIM],
                        int board_w, int board_h, int z_count,
                        int *hx, int *hy, int *hz, int *pcx, int *pcy) {
    char path[PATH_BUF], seen_path[PATH_BUF];
    snprintf(path, sizeof(path), "%s/#.desktop/pchq_canvas_click.txt", house);
    snprintf(seen_path, sizeof(seen_path), "%s/#.desktop/pchq_canvas_click.seen", house);
    bv_prefer_session_file(path, sizeof(path), "canvas_click.txt");
    if (strstr(path, "/pieces/display/canvas_click.txt")) snprintf(seen_path, sizeof(seen_path), "%s/pieces/display/click_3d.seen", project_root);      /* a session click is tracked by a session stamp too */
    FILE *f = host_fopen(path, "r");
    if (!f) return 0;
    int cx = 0, cy = 0, cw = 0, ch = 0;
    if (fscanf(f, "%d %d %d %d", &cx, &cy, &cw, &ch) != 4) { fclose(f); return 0; }
    fclose(f);
    char stamp[64];
    snprintf(stamp, sizeof(stamp), "%d %d %d %d\n", cx, cy, cw, ch);
    f = host_fopen(seen_path, "r");
    if (f) {
        char prev[64] = "";
        if (fgets(prev, sizeof(prev), f) && strcmp(prev, stamp) == 0) { fclose(f); return 0; }
        fclose(f);
    }
    if (cw < 1 || ch < 1) return 0;
    g_pick_cw = cw; g_pick_ch = ch;
    if (pcx) *pcx = cx;
    if (pcy) *pcy = cy;
    g_mm_click = 0;
    if (g_mm_hit.valid && g_mm_hit.fw > 0 && g_mm_hit.fh > 0) {      /* the corner map: a click inside its box names a page cell, no ray (the box is in frame pixels, the click in canvas pixels) */
        int mpx = (int)((double)cx * (double)g_mm_hit.fw / (double)cw), mpy = (int)((double)cy * (double)g_mm_hit.fh / (double)ch), mcx = 0, mcy = 0;
        if (mpx >= g_mm_hit.x && mpy >= g_mm_hit.y && mpx < g_mm_hit.x + g_mm_hit.w && mpy < g_mm_hit.y + g_mm_hit.h) {
            f = host_fopen(seen_path, "w"); if (f) { fputs(stamp, f); fclose(f); }
            if (!bv_minimap_cell(mpx, mpy, g_mm_hit.x, g_mm_hit.y, g_mm_hit.w, g_mm_hit.h, g_mm_hit.cellpx, g_mm_hit.wx0, g_mm_hit.wy0, g_mm_hit.ww, g_mm_hit.wh, g_mm_hit.pw, g_mm_hit.ph, &mcx, &mcy)) return -1;      /* the margin or past the page: consumed, nothing moves */
            *hx = mcx; *hy = mcy; *hz = 0;
            if (!g_pick_maker && g_mm_col_top && mcx < MAX_BOARD_DIM && mcy < MAX_BOARD_DIM && g_mm_col_top[mcy][mcx] >= 0) *hz = g_mm_col_top[mcy][mcx];
            g_mm_click = 1; return 1;
        }
    }
    /* Match the picture: screen x is mirrored so desk +x stays on the right. */
    double ndc_x = 1.0 - (2.0 * cx / (double)cw);
    double ndc_y = 1.0 - (2.0 * cy / (double)ch);
    double fov_rad = g_fov_deg * M_PI_LOCAL / 180.0;
    double t = tan(fov_rad / 2.0);
    double aspect = (double)cw / (double)ch;
    Vec3 dir = v3_norm(v3_add(cam->forward,
        v3_add(v3_scale(cam->right, ndc_x * t * aspect),
               v3_scale(cam->up, ndc_y * t))));
    double ox = cam->eye.x, oy = cam->eye.z, oz = cam->eye.y;
    double dx = dir.x, dy = dir.z, dz = dir.y;
    if (g_pick_globe) {   /* a globe page is a painted-map page too: try the ball first, the flat floor pick below is for ordinary maps */
        int gx = 0, gy = 0;
        if (bv_globe_pick(ox, oy, oz, dx, dy, dz, &gx, &gy)) {
            f = host_fopen(seen_path, "w"); if (f) { fputs(stamp, f); fclose(f); }
            *hx = gx; *hy = gy; *hz = 0;
            return 1;
        }
    }
    if (g_pick_maker && g_pick_mw > 0 && g_pick_mh > 0) {      /* floor-plane pick */
        char seenw[PATH_BUF]; (void)seenw;
        double t_hit = (fabs(dz) > 1e-9) ? (1.0 - oz) / dz : -1.0;
        int ok = 0, gx = 0, gy = 0;
        if (t_hit > 0) { double fx = ox + dx * t_hit, fy = oy + dy * t_hit; gx = (int)floor(fx); gy = (int)floor(fy); ok = gx >= 0 && gx < g_pick_mw && gy >= 0 && gy < g_pick_mh; }
        f = host_fopen(seen_path, "w"); if (f) { fputs(stamp, f); fclose(f); }
        if (ok) { *hx = gx; *hy = gy; *hz = 0; return 1; }
        return -1;
    }
    if (dx == 0) dx = 1e-9;
    if (dy == 0) dy = 1e-9;
    if (dz == 0) dz = 1e-9;
    int x = (int)floor(ox), y = (int)floor(oy), z = (int)floor(oz);
    int eye_x = x, eye_y = y, eye_z = z;
    int step_x = dx > 0 ? 1 : -1, step_y = dy > 0 ? 1 : -1, step_z = dz > 0 ? 1 : -1;
    double tdx = fabs(1.0 / dx), tdy = fabs(1.0 / dy), tdz = fabs(1.0 / dz);
    double tmx = ((dx > 0 ? (x + 1) : x) - ox) / dx;
    double tmy = ((dy > 0 ? (y + 1) : y) - oy) / dy;
    double tmz = ((dz > 0 ? (z + 1) : z) - oz) / dz;
    if (tmx < 0) tmx = 0;
    if (tmy < 0) tmy = 0;
    if (tmz < 0) tmz = 0;
    int steps = 0;
    for (int n = 0; n < 256; n++) {
        int eye_cell = (x == eye_x && y == eye_y && z == eye_z);
        if (!eye_cell && x >= 0 && x < board_w && y >= 0 && y < board_h && z >= 0 && z < z_count) {
            steps++;
            int solid = !voxel_is_air(board3d[z][y][x]);
            if (solid || steps >= 6) {
                *hx = x; *hy = y; *hz = z;
                f = host_fopen(seen_path, "w");
                if (f) { fputs(stamp, f); fclose(f); }
                return 1;
            }
        }
        if (tmx <= tmy && tmx <= tmz) { x += step_x; tmx += tdx; }
        else if (tmy <= tmz) { y += step_y; tmy += tdy; }
        else { z += step_z; tmz += tdz; }
        if (x < -2 || y < -2 || z < -2 || x > board_w + 2 || y > board_h + 2 || z > z_count + 8)
            break;
    }
    f = host_fopen(seen_path, "w");
    if (f) { fputs(stamp, f); fclose(f); }
    return -1; /* new click, ray missed the board */
}

/* pixel -> ray -> cell -> pixel round trip of the last pick (see click_proj.txt); called from BOTH click paths (the frame loop and the idle poll) */
static void bv_write_click_proj(const char *focus, int hit, int hx, int hy, int hz, int cx, int cy, const Camera *cam) {
    if (hit > 0 && g_pick_cw > 0) {      /* 2026-11-04 ROUND TRIP (owner: "make sure all mouse tests align, including raycasting for 3d"): project the picked cell's centre back through the SAME camera and write where it lands on the canvas, so a test (or you, with the pointer marker) can see pixel -> ray -> cell -> pixel; err_px is the distance to the click */
            double wx = hx + 0.5, wy = g_pick_maker ? 1.0 : hz + 0.5, wz = hy + 0.5;      /* world X = column, Y = up, Z = row (the DDA's own mapping) */
            Vec3 v = { wx - cam->eye.x, wy - cam->eye.y, wz - cam->eye.z };
            double dpt = v3_dot(v, cam->forward), tt = tan(g_fov_deg * M_PI_LOCAL / 180.0 / 2.0), asp = (double)g_pick_cw / (double)g_pick_ch;
            char pp2[PATH_BUF]; snprintf(pp2, sizeof(pp2), "%s/pieces/display/click_proj.txt", focus); FILE *qf = host_fopen(pp2, "w");
            if (qf) {
                if (dpt > 1e-6) { double nx = v3_dot(v, cam->right) / (dpt * tt * asp), ny = v3_dot(v, cam->up) / (dpt * tt);
                    double ux = (1.0 - nx) * 0.5 * g_pick_cw, uy = (1.0 - ny) * 0.5 * g_pick_ch, ex = ux - cx, ey = uy - cy;
                    double bx0 = 1e9, bx1 = -1e9, by0 = 1e9, by1 = -1e9; int okc = 0;      /* bounding box of the cell's projected corners (a floor square for a painted map, a cube for a voxel hit) */
                    for (int k = 0; k < 8; k++) { double cxw = wx + ((k & 1) ? 0.5 : -0.5), czw = wz + ((k & 2) ? 0.5 : -0.5), cyw = g_pick_maker ? 1.0 : wy + ((k & 4) ? 0.5 : -0.5);
                        Vec3 cv = { cxw - cam->eye.x, cyw - cam->eye.y, czw - cam->eye.z }; double cd = v3_dot(cv, cam->forward); if (cd <= 1e-6) continue;
                        double qx = (1.0 - v3_dot(cv, cam->right) / (cd * tt * asp)) * 0.5 * g_pick_cw, qy = (1.0 - v3_dot(cv, cam->up) / (cd * tt)) * 0.5 * g_pick_ch;
                        if (qx < bx0) bx0 = qx; if (qx > bx1) bx1 = qx; if (qy < by0) by0 = qy; if (qy > by1) by1 = qy; okc++; }
                    int inside = okc == 8 && cx >= bx0 - 1 && cx <= bx1 + 1 && cy >= by0 - 1 && cy <= by1 + 1;
                    fprintf(qf, "cell=%d,%d,%d\nclick_px=%d,%d\ncell_px=%.1f,%.1f\nerr_px=%.1f\ncell_box=%.0f,%.0f,%.0f,%.0f\ninside=%d\ncanvas=%d,%d\nmaker=%d\n", hx, hy, hz, cx, cy, ux, uy, sqrt(ex * ex + ey * ey), bx0, by0, bx1, by1, inside, g_pick_cw, g_pick_ch, g_pick_maker); }
                else fprintf(qf, "cell=%d,%d,%d\ncell_px=behind-camera\n", hx, hy, hz);
                fclose(qf); } }
}

static void bv_write_click_hud(const char *focus, int hit,
                               int hx, int hy, int hz, int cx, int cy) {
    if (hit == 0 || !focus || !focus[0]) return;
    time_t now = time(NULL);
    struct tm tmv;
    localtime_r(&now, &tmv);
    char pp[PATH_BUF];
    snprintf(pp, sizeof(pp), "%s/pieces/display/click_hud.txt", focus);
    FILE *pf = host_fopen(pp, "w");
    if (!pf) return;
    char ray[32];
    if (hit > 0) snprintf(ray, sizeof(ray), "%d,%d,%d", hx, hy, hz);
    else snprintf(ray, sizeof(ray), "miss");
    fprintf(pf, "px=%d,%d\nray=%s\ntime=%02d:%02d:%02d\n",
            cx, cy, ray, tmv.tm_hour, tmv.tm_min, tmv.tm_sec);
    fclose(pf);
}

/* Click / drag -> xelector (owner 2026-10-06: "the xelector is basically the mouse, and should follow mouse click / drags").
 * The same two writes the arrow keys make in bv_menu_input.c: the board-viewer's selector_x/y (camera anchor + 2D highlight) and the xelector piece's own
 * pos_x/pos_y, then the screen-changed marker so the next frame draws it. Only for a solid-voxel hit (a sky miss moves nothing), and not while possessing
 * (then the xelector is tied to the hero and moving it would need a world tick: arrows own that). */
static void write_file_atomic(const char *path, const void *data, size_t len);
static void bv_set_kv_str(const char *path, const char *key, const char *val) {
    char *buf = NULL; size_t n = 0; long sz = 0; FILE *f = host_fopen(path, "r");
    if (f) { fseek(f, 0, SEEK_END); sz = ftell(f); fseek(f, 0, SEEK_SET); if (sz < 0) sz = 0;
             buf = malloc((size_t)sz + 1); if (buf) { n = fread(buf, 1, (size_t)sz, f); buf[n] = 0; } fclose(f); }
    size_t cap = n + 128, o = 0; char *out = malloc(cap); if (!out) { free(buf); return; }
    int done = 0; size_t kl = strlen(key); const char *p = buf ? buf : "";
    while (*p) {
        const char *e = strchr(p, '\n'); size_t ll = e ? (size_t)(e - p) : strlen(p);
        if (!done && ll > kl && !strncmp(p, key, kl) && p[kl] == '=') { o += (size_t)snprintf(out + o, cap - o, "%s=%s\n", key, val); done = 1; }
        else { memcpy(out + o, p, ll); o += ll; out[o++] = '\n'; }
        p += ll + (e ? 1 : 0);
    }
    if (!done) o += (size_t)snprintf(out + o, cap - o, "%s=%s\n", key, val);
    write_file_atomic(path, out, o); free(out); free(buf);
}
static void bv_set_kv_int(const char *path, const char *key, int val) { char v[32]; snprintf(v, sizeof v, "%d", val); bv_set_kv_str(path, key, v); }

/* Button-1 drag looks around while a character is possessed (owner 2026-12-02).
 * khtpm rewrites canvas_click.txt on the press and again while the button is held.
 * A sample within 500 ms of the last one is the same gesture: the pixel delta
 * is added to cam_yaw and cam_pitch. A later press only sets a new anchor, so a
 * fresh click does not spin the view. The player cell and the xelector stay put.
 * One path, every book on this board (Doom, Teropoly, rmmc). Returns 1 when the
 * click was consumed as a look. */
static int bv_fp_drag_look_at(const char *project_root, const char *focus, const char *house) {
    char cp[PATH_BUF], xp[PATH_BUF], poss[64] = "", sp[PATH_BUF], seen_path[PATH_BUF], mk[PATH_BUF];
    int cx = 0, cy = 0, cw = 0, ch = 0;
    static int anchor_ok, ax, ay;
    static long long anchor_ms;
    static char seen_stamp[64];
    struct timespec ts;
    long long now_ms;
    char stamp[64];
    FILE *f;
    if (!project_root || !project_root[0] || !focus || !focus[0] || !house || !house[0]) return 0;
    snprintf(xp, sizeof(xp), "%s/pieces/xelector_01/state.txt", focus);
    read_kv_str(xp, "possessed_id", poss, sizeof(poss));
    if (!poss[0] || strcmp(poss, "none") == 0) { anchor_ok = 0; return 0; }
    { char pa[PATH_BUF]; snprintf(pa, sizeof(pa), "%s/pieces/display/place_armed.txt", project_root);   /* PLACE MODE (owner 2026-12-23: a click on the map must pick the cell, it only turned the view): while a tool has armed placing (doom_stamp_op pick writes this marker, Esc removes it) a click is a PICK, never a look gesture */
      if (access(pa, F_OK) == 0) { anchor_ok = 0; return 0; } }
    snprintf(cp, sizeof(cp), "%s/#.desktop/pchq_canvas_click.txt", house);
    bv_prefer_session_file(cp, sizeof(cp), "canvas_click.txt");
    f = host_fopen(cp, "r");
    if (!f) return 0;
    if (fscanf(f, "%d %d %d %d", &cx, &cy, &cw, &ch) != 4) { fclose(f); return 0; }
    fclose(f);
    if (cw < 1 || ch < 1) return 0;
    snprintf(stamp, sizeof(stamp), "%d %d %d %d", cx, cy, cw, ch);
    if (strcmp(stamp, seen_stamp) == 0) return 1;
    snprintf(seen_stamp, sizeof(seen_stamp), "%s", stamp);
    clock_gettime(CLOCK_MONOTONIC, &ts);
    now_ms = (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
    if (!anchor_ok || now_ms - anchor_ms > 500) {
        anchor_ok = 1; ax = cx; ay = cy; anchor_ms = now_ms;
    } else if (cx != ax || cy != ay) {
        int yaw, pitch, dx = cx - ax, dy = cy - ay;
        snprintf(sp, sizeof(sp), "%s/pieces/system/bv_state.txt", project_root);
        yaw = read_kv_int(sp, "cam_yaw", 180) + (dx * 3) / 20;   /* 0.15 deg per pixel: ~10 deg per 67 px, same size as one Q/E step */
        pitch = read_kv_int(sp, "cam_pitch", 6) - (dy * 3) / 20;
        if (pitch < -80) pitch = -80;
        if (pitch > 40) pitch = 40;
        yaw %= 360; if (yaw < 0) yaw += 360;
        bv_set_kv_int(sp, "cam_yaw", yaw);
        bv_set_kv_int(sp, "cam_pitch", pitch);
        snprintf(mk, sizeof(mk), "%s/pieces/display/.gpu_render_req", project_root);
        { FILE *m = host_fopen(mk, "a"); if (m) { fputc('.', m); fclose(m); } }
        ax = cx; ay = cy; anchor_ms = now_ms;
    } else {
        anchor_ms = now_ms;
    }
    snprintf(seen_path, sizeof(seen_path), "%s/#.desktop/pchq_canvas_click.seen", house);
    if (strstr(cp, "/pieces/display/canvas_click.txt")) snprintf(seen_path, sizeof(seen_path), "%s/pieces/display/click_3d.seen", project_root);
    f = host_fopen(seen_path, "w");
    if (f) { fprintf(f, "%d %d %d %d\n", cx, cy, cw, ch); fclose(f); }
    return 1;
}

static void bv_xelector_to(const char *project_root, const char *focus, int hx, int hy) {
    char sp[PATH_BUF], xp[PATH_BUF], mk[PATH_BUF], poss[64] = "";
    int lim_x = MAX_BOARD_DIM, lim_y = MAX_BOARD_DIM;      /* a painted page can be wider (live is 504 x 364): the limit is the page, as the arrow keys already do (bv_menu_input) */
    if (g_mm_maker && g_mk.ok && mk_dims_ok(g_mk.w, g_mk.h)) { if (g_mk.w > lim_x) lim_x = g_mk.w; if (g_mk.h > lim_y) lim_y = g_mk.h; }
    if (!project_root || !project_root[0] || !focus || !focus[0] || hx < 0 || hy < 0 || hx >= lim_x || hy >= lim_y) return;
    snprintf(xp, sizeof(xp), "%s/pieces/xelector_01/state.txt", focus);
    read_kv_str(xp, "possessed_id", poss, sizeof(poss));
    int mm_click = g_mm_click; g_mm_click = 0;      /* consumed: only the move that came from THIS corner-map click may use the minimap rules below */
    snprintf(sp, sizeof(sp), "%s/pieces/system/bv_state.txt", project_root);
    if (poss[0] && strcmp(poss, "none") != 0) {
        /* A floor click does nothing while a character is possessed (the xelector is locked to it). A click on the corner map follows the page setting `minimap_click_possessed` (view.pdl of the page, then of the
         * project; owner 2026-11-17: "depends on desired game mode, keep flexible"): ignore (default) = same as a floor click; release = let go of the character as key 9 does (honouring the piece de_possessible lock), then move. */
        char pol[32] = "";
        if (mm_click) {
            char wp[PATH_BUF], mid[128] = "", did[128] = "", vp[PATH_BUF];
            snprintf(wp, sizeof(wp), "%s/pieces/world_01/state.txt", focus); bv_world_ids(wp, mid, sizeof(mid), did, sizeof(did));
            if (mid[0] && did[0] && !strchr(mid, '/') && !strchr(did, '/')) { snprintf(vp, sizeof(vp), "%s/view.pdl", bp_dir(focus, mid)); hud_pdl_str(vp, "minimap_click_possessed", pol, sizeof(pol), ""); }      /* house row form: VIEW | minimap_click_possessed | release, in the book view.pdl (the 2D reader uses the same file) */
            if (!pol[0]) { snprintf(vp, sizeof(vp), "%s/pieces/system/view.pdl", focus); hud_pdl_str(vp, "minimap_click_possessed", pol, sizeof(pol), ""); }
        }
        if (!(mm_click && strcmp(pol, "release") == 0 && !piece_pdl_flag(focus, poss, "de_possessible", 0))) return;
        bv_set_kv_str(xp, "last_possessed_id", poss); bv_set_kv_str(xp, "possessed_id", "none");
    }
    bv_set_kv_int(sp, "selector_x", hx); bv_set_kv_int(sp, "selector_y", hy);
    bv_set_kv_int(xp, "pos_x", hx); bv_set_kv_int(xp, "pos_y", hy);
    if (mm_click && read_kv_int(sp, "camera_mode", default_camera_mode(focus)) == 3 && read_kv_int(sp, "cam_base_x", -99999) != -99999) {      /* the free camera (mode 3) sits on its own base cell, not on the xelector: a click on the corner map moves that base too (mode 4 adds the selector to its pan, modes 1 and 2 follow the xelector) */
        bv_set_kv_int(sp, "cam_base_x", hx); bv_set_kv_int(sp, "cam_base_z", hy);
    }
    snprintf(mk, sizeof(mk), "%s/pieces/display/bv_screen_changed.txt", project_root);
    { FILE *m = host_fopen(mk, "a"); if (m) { fputc('.', m); fclose(m); } }
}

static void write_file_atomic(const char *path, const void *data, size_t len) {
    char tmp_path[PATH_BUF];
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);
    FILE *f = host_fopen(tmp_path, "wb");
    if (!f) return;
    if (fwrite(data, 1, len, f) != len) { fclose(f); remove(tmp_path); return; }
    fclose(f);
#ifdef _WIN32
    /* Windows rename does not overwrite an existing dest. Elsewhere,
     * rename(2) atomically replaces it - do NOT remove(path) first:
     * that leaves the file MISSING for a moment every frame, and a
     * consumer (khtpm's kh_draw_canvas) that stats it in that window
     * paints one grey frame. Visible as a flicker during a move. */
    remove(path);
#endif
    if (rename(tmp_path, path) != 0) {
        FILE *out = host_fopen(path, "wb");
        if (out) { fwrite(data, 1, len, out); fclose(out); }
        remove(tmp_path);
    }
}

/* Exact mutaclysm receipt format (ops/compose_rgb_frame.c:1999,
 * "overlay_w=%d\noverlay_h=%d\n" - no checksum, no other fields). */
static void write_overlay_receipt(const char *path, int ov_w, int ov_h) {
    char buf[128];
    int n = snprintf(buf, sizeof(buf), "overlay_w=%d\noverlay_h=%d\n", ov_w, ov_h);
    if (n > 0) write_file_atomic(path, buf, (size_t)n);
}

/* One 3D frame. Returns 0 = rendered (overlay written), 1 = hard
 * error (alloc), 2 = nothing to do (2D mode / session not ready).
 * bv_render_3d.+x runs this once; bv_render_3d.+x --daemon runs it in
 * a loop with the GPU context kept resident (Path A v2). */
#if 1   /* REAL WIN FIX 2026-12-18: this AIM block is pure CPU code (bv_draw_aim_outline even says "CPU path") but sat inside #ifdef BV_HAVE_GPU, so the CPU-only build (Windows/headless) failed on the aim symbols at its unconditional call sites. Unguarded; no GPU symbols inside. */
static double g_prof_load_ms = 0, g_prof_gpu_ms = 0, g_prof_write_ms = 0;
/* AIM (D147, owner 2026-11-27: "digging should be what hand literally contacts, or that mine pointer is pointed on. there should be a aim for that like in game"). Opt-in per board: `aim=1` in the host's
 * pieces/system/arrow_config.txt (no per-book code here; `aim_reach=<cells>`, default 5). In first person the engine casts the SCREEN-CENTRE ray with the same voxel walk as bv_ray_click (world X = column, Y = up,
 * Z = row), stops at the first solid voxel within reach, remembers the face the ray came in through, outlines that block and draws a crosshair. The hit is a PROJECTION of the camera, written to
 * pieces/system/aim.txt only when it changes:  cell=<col>,<row>,<level>  face=<dcol>,<drow>,<dlevel>  (the side you look at: a place goes into cell+face)  or  cell=none. Not in first person, or aim off:
 * the file is deleted, so a game falls back to its own rule. Nothing is decided here: the game reads the file, checks reach and writes the ledger row. */
static int g_aim_hit = 0, g_aim_x = 0, g_aim_y = 0, g_aim_z = 0, g_aim_fx = 0, g_aim_fy = 0, g_aim_fz = 0;
static int bv_aim_cfg(const char *root, int *reach) {
    *reach = 5; if (!root || !root[0]) return 0;
    char cfg[PATH_BUF]; snprintf(cfg, sizeof(cfg), "%s/pieces/system/arrow_config.txt", root);
    int r = read_kv_int(cfg, "aim_reach", 5); if (r >= 1 && r <= 32) *reach = r;
    return read_kv_int(cfg, "aim", 0) == 1;
}
static void bv_aim_write(const char *root, int on) {      /* rewrite aim.txt only when what it says changes (a file per frame would be a disk writer at 30 fps) */
    static char last[PATH_BUF + 96] = ""; char p[PATH_BUF], want[96];
    snprintf(p, sizeof(p), "%s/pieces/system/aim.txt", root);
    if (!on) { if (strcmp(last, "off")) { unlink(p); snprintf(last, sizeof(last), "off"); } return; }
    if (g_aim_hit) snprintf(want, sizeof(want), "cell=%d,%d,%d\nface=%d,%d,%d\n", g_aim_x, g_aim_y, g_aim_z, g_aim_fx, g_aim_fy, g_aim_fz);
    else snprintf(want, sizeof(want), "cell=none\n");
    char key[PATH_BUF + 96]; snprintf(key, sizeof(key), "%.900s|%s", root, want);
    if (!strcmp(key, last)) return;
    char t[PATH_BUF + 8]; snprintf(t, sizeof(t), "%s.tmp", p); FILE *f = fopen(t, "w"); if (!f) return;
    fputs(want, f); fclose(f); if (rename(t, p) == 0) snprintf(last, sizeof(last), "%s", key);
}
/* the cast walks the grid the GPU path RENDERS (sc.grid), so the block you see is the block you aim at: grid index col + row*W + lvl*W*H, the eye in grid space (x = col, y = level, z = row), a maker
 * (painted) map cropped by vox/voy and lifted by zo (= sc.zoff; 0 otherwise). Results in world cells: column = col + vox, row = row + voy, level = lvl - zo (0 = the floor level, the convention ADDWIRE uses). */
static void bv_aim_cast(const unsigned char *grid, int W, int H, int Z, int maker, double ex, double ey, double ez, double dx, double dy, double dz, int reach, int vox, int voy, int zo) {
    g_aim_hit = 0;
    if (!grid || W < 1 || H < 1 || Z < 1) return;
    double ox = ex, oy = ez, oz = ey; double rx = dx, ry = dz, rz = dy;      /* DDA axes: x = col, y = row, z = level */
    if (rx == 0) rx = 1e-9;
    if (ry == 0) ry = 1e-9;
    if (rz == 0) rz = 1e-9;
    int x = (int)floor(ox), y = (int)floor(oy), z = (int)floor(oz), sx0 = x, sy0 = y, sz0 = z;
    int sx = rx > 0 ? 1 : -1, sy = ry > 0 ? 1 : -1, sz = rz > 0 ? 1 : -1, axis = -1;
    double tdx = fabs(1.0 / rx), tdy = fabs(1.0 / ry), tdz = fabs(1.0 / rz);
    double tmx = ((rx > 0 ? (x + 1) : x) - ox) / rx, tmy = ((ry > 0 ? (y + 1) : y) - oy) / ry, tmz = ((rz > 0 ? (z + 1) : z) - oz) / rz, tcur = 0;
    for (int n = 0; n < 128 && tcur <= (double)reach; n++) {
        if (!(x == sx0 && y == sy0 && z == sz0) && x >= 0 && x < W && y >= 0 && y < H && z >= 0 && z < Z) {
            unsigned char b = grid[(size_t)x + (size_t)y * W + (size_t)z * W * H];
            if (b && (maker || !voxel_is_air((char)b))) {
                g_aim_hit = 1; g_aim_x = x + vox; g_aim_y = y + voy; g_aim_z = z - zo;
                g_aim_fx = axis == 0 ? -sx : 0; g_aim_fy = axis == 1 ? -sy : 0; g_aim_fz = axis == 2 ? -sz : 0;      /* the face the ray came in through: back along the last step */
                if (axis < 0) g_aim_fz = 1;
                return;
            }
        }
        if (tmx <= tmy && tmx <= tmz) { tcur = tmx; x += sx; tmx += tdx; axis = 0; }
        else if (tmy <= tmz) { tcur = tmy; y += sy; tmy += tdy; axis = 1; }
        else { tcur = tmz; z += sz; tmz += tdz; axis = 2; }
    }
}
static int g_aim_on = 0, g_aim_wired = 0;      /* this frame: aim active / the GPU path already outlined the block in 3D */
static void bv_aim_line(int x0, int y0, int x1, int y1) {      /* a 2-pixel dark line into the frame (Bresenham), clipped to the frame */
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (int n = 0; n < 8192; n++) {
        for (int t = 0; t < 2; t++) { int px = x0 + (dy < -dx ? t : 0), py = y0 + (dy < -dx ? 0 : t); if (px >= 0 && px < g_fw && py >= 0 && py < g_fh) { unsigned char *p = FB(px, py); p[0] = p[1] = p[2] = 20; p[3] = 255; } }
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err; if (e2 >= dy) { err += dy; x0 += sx; } if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
static void bv_draw_aim_outline(const Camera *cam) {      /* CPU path: the aimed block's 12 edges projected with the click round-trip maths (bv_write_click_proj); skipped when a corner is behind the eye */
    if (!g_fbuf || !g_aim_hit) return;
    double tt = tan(g_fov_deg * M_PI_LOCAL / 180.0 / 2.0), asp = (double)g_fw / (double)g_fh; int px[8], py[8];
    for (int k = 0; k < 8; k++) {
        Vec3 v = { g_aim_x + ((k & 1) ? 1.0 : 0.0) - cam->eye.x, g_aim_z + ((k & 4) ? 1.0 : 0.0) - cam->eye.y, g_aim_y + ((k & 2) ? 1.0 : 0.0) - cam->eye.z };      /* world X = column, Y = level, Z = row */
        double d = v3_dot(v, cam->forward); if (d <= 0.05) return;
        px[k] = (int)((1.0 - v3_dot(v, cam->right) / (d * tt * asp)) * 0.5 * g_fw); py[k] = (int)((1.0 - v3_dot(v, cam->up) / (d * tt)) * 0.5 * g_fh);
    }
    static const int E[12][2] = { {0,1},{2,3},{4,5},{6,7},{0,2},{1,3},{4,6},{5,7},{0,4},{1,5},{2,6},{3,7} };
    for (int e = 0; e < 12; e++) bv_aim_line(px[E[e][0]], py[E[e][0]], px[E[e][1]], py[E[e][1]]);
}
static void bv_draw_crosshair(void) {      /* a Minecraft-style "+" at the centre: light with a dark edge, so it shows on sky and on snow */
    if (!g_fbuf) return;
    int cx = g_fw / 2, cy = g_fh / 2, arm = g_fh / 60 < 6 ? 6 : g_fh / 60;
    for (int pass = 0; pass < 2; pass++) for (int d = -arm; d <= arm; d++) for (int w = -1 - (pass == 0); w <= 1 + (pass == 0); w++) {
        int pts[2][2] = { { cx + d, cy + w }, { cx + w, cy + d } };
        for (int k = 0; k < 2; k++) { int px = pts[k][0], py = pts[k][1]; if (px < 0 || px >= g_fw || py < 0 || py >= g_fh) continue; unsigned char *p = FB(px, py);
            unsigned char v = pass == 0 ? 20 : 235; if (pass == 1 && (w < -1 || w > 1)) continue; p[0] = v; p[1] = v; p[2] = v; p[3] = 255; } }
}
static double bv_now_ms_(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
#endif

static int render_one_frame(void) {
    g_rig_drawn = 0;
#ifdef BV_HAVE_GPU
    double prof_t0 = bv_now_ms_();
#endif
    resolve_root();
    load_house_root();

    /* frame size = the board window's live canvas px, which the khtpm
     * renderer writes to #.desktop/pchq_board_view.txt every layout.
     * Resize the window -> the 3D view resizes with it. Falls back to
     * 640x480; capped at FRAME_MAX_* so the raymarch stays responsive
     * (a bigger canvas letterboxes the rest - kh_draw_canvas centres). */
    {
        char vsz[PATH_BUF];
        snprintf(vsz, sizeof(vsz), "%s/#.desktop/pchq_board_view.txt", house_root); bv_prefer_session_file(vsz, sizeof(vsz), "board_view.txt");
        FILE *vf = host_fopen(vsz, "r");
        if (vf) {
            int a = 0, b = 0;
            if (fscanf(vf, "%d %d", &a, &b) == 2) { if (a > 0) g_fw = a; if (b > 0) g_fh = b; }
            fclose(vf);
        }
        if (g_fw < 160) g_fw = 160;
        if (g_fw > FRAME_MAX_W) g_fw = FRAME_MAX_W;
        if (g_fh < 120) g_fh = 120;
        if (g_fh > FRAME_MAX_H) g_fh = FRAME_MAX_H;
    }
    g_fbuf = (unsigned char *)calloc((size_t)g_fw * (size_t)g_fh, 4);
    if (!g_fbuf) return 1;

    char state_path[PATH_BUF];
    snprintf(state_path, sizeof(state_path), "%s/pieces/system/bv_state.txt", project_root);

    char focused_raw[PATH_BUF] = "", focused_project_root[PATH_BUF] = "";
    read_kv_str(state_path, "focused_project_root", focused_raw, sizeof(focused_raw));
    resolve_host_root(focused_raw, focused_project_root, sizeof(focused_project_root));
    if (!focused_project_root[0]) { free(g_fbuf); g_fbuf = NULL; return 2; }
    snprintf(g_focus_root, sizeof g_focus_root, "%s", focused_project_root);
    snprintf(g_board_root, sizeof(g_board_root), "%s", focused_project_root);

    /* REAL FIX 2026-08-04, direct user report ("still blank - map
     * screens are black"): this file's own render_mode default used to
     * be a bare 0, independently of bv_compose_frame.c's own real
     * project-conditional default (added the same session, "always
     * start in 3d mode") - a fresh session with no explicit render_mode
     * key yet ended up with compose_frame believing 3D (skips writing
     * the 2D emoji grid) while THIS file believed 2D (skips ALL 3D
     * work, early-returns here without writing any overlay at all) -
     * two files silently disagreeing, both real screens ended up
     * genuinely empty. Real fix: same real has_z_manifest()-conditional
     * default here too, so both files agree without either one having
     * to write a real key to disk first. */
    int render_mode = read_kv_int(state_path, "render_mode", default_render_mode(focused_project_root));
    g_emv = read_kv_int(state_path, "view_emoji", 0);
    if (g_emv) emv_load(house_root);
    if (!render_mode) { free(g_fbuf); g_fbuf = NULL; return 2; } /* 2D mode is chtpm_rgb_render's job */

    /* Real unified voxel grid - see load_voxel_chunk()'s own header
     * comment for the full writeup. static: MAX_VOXEL_Z(256) *
     * MAX_BOARD_DIM(256) * MAX_BOARD_DIM(256) is 16M chars, too big for
     * the stack. */
    static char board3d[MAX_VOXEL_Z][MAX_BOARD_DIM][MAX_BOARD_DIM];
    int board_w = 0, board_h = 0;
    int z_count = 0;
    char bound_pdl[PATH_BUF];
    int desk_page = house_root[0] && page_bound_pdl(house_root, bound_pdl, sizeof(bound_pdl)) == 1;
    if (desk_page) {
        /* Same rule as the 2D painter: a desk page is not the chunk
         * grid. One 16x16 floor layer, air everywhere else. */
        memset(board3d, '_', sizeof(board3d));
        board_w = 16;
        board_h = 16;
        {   /* the floor covers the page: at least 16x16, wider/taller when a row sits further out (pgr_extent) */
            int mx = 0, my = 0;
            if (pgr_extent(house_root, &mx, &my)) {
                if (mx + 1 > board_w) board_w = mx + 1;
                if (my + 1 > board_h) board_h = my + 1;
            }
            if (board_w > MAX_BOARD_DIM) board_w = MAX_BOARD_DIM;
            if (board_h > MAX_BOARD_DIM) board_h = MAX_BOARD_DIM;
        }
        z_count = 1;
        for (int row = 0; row < board_h; row++)
            for (int col = 0; col < board_w; col++)
                board3d[0][row][col] = '.';
    } else {
        z_count = load_voxel_chunk(focused_project_root, board3d, &board_w, &board_h);
        if (z_count == 0) { free(g_fbuf); g_fbuf = NULL; return 2; }
    }

    /* Real empty-space-skipping precompute - see mc-speed-algos.md for
     * the full writeup (real perf fix, 2026-08-03, direct user report:
     * "the render is super slow compared to civ/mutaclysm"). For each
     * column, find the real topmost/bottommost solid voxel AND verify
     * there's no gap between them, ONCE per frame (cheap: board_w*
     * board_h*z_count worst case, ~8192 ops for a 16x16x32 chunk -
     * negligible next to FRAME_W*FRAME_H per-pixel work).
     *
     * col_solid[row][col]==1 means the column is verified GAP-FREE
     * (every voxel from col_bottom to col_top is real solid material,
     * checked explicitly, not assumed) - ONLY these columns use the
     * fast single-merged-box DDA path below. Direct user concern,
     * addressed here rather than assumed away: "is it gonna make
     * things look weird and see thru sometimes? i dont like that" - a
     * column that ISN'T verified gap-free (col_solid==0) falls back to
     * the full, exact per-voxel walk for that one column, so this can
     * never silently render a real gap as solid, now or once Phase 2
     * (place/break) can actually carve real holes/caves. Today's
     * world-gen (pc_generate_chunk.c) never produces gaps, so every
     * column takes the fast path today - this check is what GUARANTEES
     * that stays true rather than just hoping it does. */
    static int col_top[MAX_BOARD_DIM][MAX_BOARD_DIM];
    static int col_bottom[MAX_BOARD_DIM][MAX_BOARD_DIM];
    static int col_solid[MAX_BOARD_DIM][MAX_BOARD_DIM];
    for (int row = 0; row < board_h; row++) {
        for (int col = 0; col < board_w; col++) {
            int top = -1, bottom = z_count;
            for (int lvl = 0; lvl < z_count; lvl++) {
                if (!voxel_is_air(board3d[lvl][row][col])) {
                    if (lvl > top) top = lvl;
                    if (lvl < bottom) bottom = lvl;
                }
            }
            col_top[row][col] = top;
            col_bottom[row][col] = bottom;
            int gapless = 1;
            if (top >= bottom) {
                for (int lvl = bottom; lvl <= top; lvl++) {
                    if (voxel_is_air(board3d[lvl][row][col])) { gapless = 0; break; }
                }
            }
            col_solid[row][col] = gapless;
        }
    }

    load_entities(focused_project_root);
    ev_snap_take(focused_project_root);
    load_xelector(focused_project_root);
#ifdef BV_TEST_HOOKS   /* D119 test only: BV_TEST_EV2 names a file copied over the live events.txt RIGHT AFTER the xelector's read, i.e. the driver's atomic rewrite landing mid-frame */
    {   const char *e2 = getenv("BV_TEST_EV2");
        if (e2 && e2[0] && g_ev_snap_path[0] == 0) {   /* snapshot off or unreadable: still need the live path */
            char wp[PATH_BUF], mid[128] = "", did[128] = ""; snprintf(wp, sizeof wp, "%s/pieces/world_01/state.txt", focused_project_root); bv_world_ids(wp, mid, sizeof mid, did, sizeof did);
            snprintf(g_tst_ev_path, sizeof g_tst_ev_path, "%s/%s/events.txt", bp_dir(focused_project_root, mid), did);
        } else if (e2 && e2[0]) snprintf(g_tst_ev_path, sizeof g_tst_ev_path, "%s", g_ev_snap_path);
        if (e2 && e2[0] && g_tst_ev_path[0]) { FILE *s = fopen(e2, "rb"), *d = fopen(g_tst_ev_path, "wb"); if (s && d) { char cb[4096]; size_t r; while ((r = fread(cb, 1, sizeof cb, s)) > 0) fwrite(cb, 1, r, d); } if (s) fclose(s); if (d) fclose(d); }
    }
#endif
    load_hero(focused_project_root);
    free_vehicles(); load_vehicle(focused_project_root); load_mesh_piece(focused_project_root);
    if (desk_page) {   /* one floor layer: the cursor stands in the air tile just above it (z = 1) */
        if (g_xelector_present) g_xelector_z = 1;
        if (g_hero_present) g_hero_z = 1;
    }

    /* Real hero phymoji model - "hero_humanoid" is today's real, fixed
     * placeholder source asset (direct instruction: "use the humanoid
     * emoji u just showed", real avatar-DNA-driven asset selection is
     * later work, phase2-plan.md §3 / phymoji.md §4c "basics first").
     * A host with no generated asset (hasn't run pc_phymoji_gen.+x
     * yet) gets 0 voxels back - real, graceful, falls through to the
     * OLD flat marker box below as an honest fallback, not a crash. */
    static PhymojiVoxel g_hero_phymoji[MAX_PHYMOJI_VOXELS];
    static PhymojiColumn g_hero_phymoji_columns[MAX_PHYMOJI_COLUMNS];
    static short g_hero_phymoji_col_grid[PHYMOJI_GRID_DIM * PHYMOJI_GRID_DIM];
    int g_hero_phymoji_column_count = 0;
    int hero_phymoji_count = 0;
    int hero_phymoji_max_lx = 7, hero_phymoji_max_ly = 7, hero_phymoji_max_lz = 7;
    if (g_hero_present) {
        hero_phymoji_count = load_phymoji_asset(focused_project_root, "hero_humanoid", g_hero_phymoji, MAX_PHYMOJI_VOXELS,
                                                  &hero_phymoji_max_lx, &hero_phymoji_max_ly, &hero_phymoji_max_lz);
        if (hero_phymoji_count > 0) {
            hero_phymoji_count = apply_phymoji_removed(focused_project_root, "hero_01", g_hero_phymoji, hero_phymoji_count);
            g_hero_phymoji_column_count = build_phymoji_columns(g_hero_phymoji, hero_phymoji_count, g_hero_phymoji_columns, MAX_PHYMOJI_COLUMNS);
            build_phymoji_col_grid(g_hero_phymoji_columns, g_hero_phymoji_column_count, g_hero_phymoji_col_grid);
        }
    }
    load_phymoji_world_entities(focused_project_root);
    /* Hero, chicken and trees belong to the one piececraft test level.
     * A painted desk is its own map: those three stay off it. The
     * xelector sits in the floor cell (z = 0). z = 1 is the air cell
     * above that floor, which left it a tile too high. Saved pos_z
     * and the camera keys are not written. */
    int maker_ground = maker_load(focused_project_root);
    if (desk_page) {      /* after maker_load: the map data of THIS frame (it was read one frame late before, and the camera then never got the floor height) */
        /* a VOXEL desk (event_lift=1, rmmc): the cursor / controlled character stands ON the top of its cell's column, the same rule the map events use (lift = extrusion - 1), so the follow camera tracks the real floor height
         * (owner 2026-11-26: the camera ignored the level and the character drifted to the frame edge in the low trench; the driver's sync_view wrote pos_z for the same reason, a stopgap this replaces) */
        if (g_mk.evlift && g_mk.glyph && g_xelector_present && g_xelector_x >= 0 && g_xelector_y >= 0 && g_xelector_x < g_mk.w && g_xelector_y < g_mk.h) {
            unsigned char gc = (unsigned char)g_mk.glyph[g_xelector_y * g_mk.w + g_xelector_x]; int gh = gc < 128 ? g_mk.zh[gc] : 0; g_xelector_z = gh > 1 ? gh : 1;
            if (gh <= 1 && g_mk.evsink && gc < 128 && g_mk.zs[gc] > 0) g_xelector_z = 1 - g_mk.zs[gc]; }   /* 2026-12-24 (owner: first person floats off the map; "real entity human eye, pinned, no faking"): on a SUNK column (event_lift=2, the huum house on its mountain) the map events are lowered by zs (the event loop below: lift = -zs), so the camera anchor, which is that lift + 1, must follow the same rule or the eye stays at the flat-floor height, zs levels above the body. Only event_lift=2 desks (huum) take this branch: rmmc is unchanged. */
    }
    if (maker_ground) {
        g_hero_present = 0;
        if (g_xelector_present) {      /* the xelector's pos_z in levels relative to where it stands on the floor (board_manifest floor_z + 1 = 0): the camera anchor, the z / x lift and the outline all follow it like pc-hq's stack. It used to be forced to 0 here, so z / x moved pos_z and nothing on screen (and the lift below then read 0 - floor - 1 and sat at the bottom of the hung rock). */
            char mfq[PATH_BUF]; snprintf(mfq, sizeof(mfq), "%s/pieces/system/board_manifest.txt", focused_project_root);
            int mfz0 = read_kv_int(mfq, "floor_z", -1);
            g_xelector_z = mfz0 >= 0 ? g_xelector_z - mfz0 - 1 : 0;
            if (g_xelector_z < -g_mk.zoff) g_xelector_z = -g_mk.zoff;
        }
        int kept = 0;
        for (int i = 0; i < g_phymoji_world_entity_count; i++) {
            const char *id = g_phymoji_world_entities[i].entity_id;
            if (!strcmp(id, "chicken") || !strcmp(id, "tree_small") || !strcmp(id, "hero_01"))
                continue;
            if (kept != i) g_phymoji_world_entities[kept] = g_phymoji_world_entities[i];
            g_phymoji_world_entities[kept].z = 1;
            kept++;
        }
        g_phymoji_world_entity_count = kept;
    }
    load_terrain_legend(focused_project_root);
    ensure_digit_glyphs_loaded(project_root);

    /* Where a fresh session starts looking (nothing saved in bv_state.txt yet): the middle of the board, and on a PAINTED page the middle of THAT page, not of the 256 glyph board behind it (2026-11-17, frame glitch: a relaunched editor on centroid:live, 504 x 364, opened on pos 128,128 = open sky beside the island). */
    int def_sx = board_w / 2, def_sy = board_h / 2;
    if (maker_ground && g_mk.ok && mk_dims_ok(g_mk.w, g_mk.h)) { def_sx = g_mk.w / 2; def_sy = g_mk.h / 2; }
    int selector_x = read_kv_int(state_path, "selector_x", def_sx);
    int selector_y = read_kv_int(state_path, "selector_y", def_sy);
    if (g_tf_set && (selector_x != g_tf_x || selector_y != g_tf_y)) { selector_x = g_tf_x; selector_y = g_tf_y; bv_set_kv_int(state_path, "selector_x", selector_x); bv_set_kv_int(state_path, "selector_y", selector_y); }   /* D118: HUD pos and 2D cursor follow */
    /* current_z is the SAME real field ops/bv_menu_input.c's own z/x
     * handler writes to the focused host's own pieces/xelector_01/
     * state.txt pos_z (civ-vs-piece.md §6b) - board-viewer's own
     * bv_state.txt copy of it is a mirror, read back here as the
     * selector's own real vertical position, clamped into the loaded
     * grid's own real z_count range. */
    int current_z = maker_ground ? 0
        : read_kv_int(state_path, "current_z", default_current_z(focused_project_root));
    if (current_z >= z_count) current_z = z_count - 1;
    if (current_z < 0) current_z = 0;

    /* MILESTONE D - publish the targeted cell for pc_menu_input's entity
     * context menu + the future 7.edit selector. Cheap, read-only. */
    write_pick_txt(focused_project_root, board3d, board_w, board_h, z_count,
                   selector_x, selector_y, current_z);

    /* camera_01's glyph is a snapshot. Reading it every frame froze
     * yaw, pitch, pan, height, and POV on m=2,y=180,p=6 while 1-4 and
     * q/e/r/t/wasd/c/v only wrote bv_state. Arrows, z/x, and 0 still
     * moved the picture because they do not go through that glyph.
     * The keyboard state wins. The desk row stays where it is. */
    int camera_mode = read_kv_int(state_path, "camera_mode", default_camera_mode(focused_project_root));
    /* REAL PARITY FIX 2026-08-07: fresh cam_pitch used to default to
     * -90 (straight down) in EVERY mode, so even the config-driven
     * "default_camera_mode=2 (third-person)" open rendered top-down,
     * visually identical to bird's-eye "view 4" - the "still starts
     * as view 4" report. Real default is now mode-consistent with the
     * '5'-'8' switch (moved from '1'-'4' 2026-08-31, see
     * bv_menu_input.c's own header comment) and 'f' reset handlers (6
     * for modes 1/2, -90 for free-roam 3 / bird's-eye 4). */
    int default_cam_pitch = (camera_mode == 1 || camera_mode == 2) ? 6 : -90;
    int cam_yaw = read_kv_int(state_path, "cam_yaw", default_yaw(focused_project_root));
    int cam_pitch = read_kv_int(state_path, "cam_pitch", default_cam_pitch);
    /* Default cam_pan_x/y to the SELECTOR's own position (matches
     * where the 2D view actually starts) - see &.widgits/
     * view-vs-muta.md, real user-caught bug, fixed 2026-08-02. */
    int pan_dflt_follow = maker_ground && (camera_mode == 1 || camera_mode == 2);      /* owner 2026-11-26: in the follow modes the pan is an OFFSET from the cursor, so a fresh session starts it at 0; defaulting it to the cursor cell made the camera drift away by the distance the cursor had moved since the first frame */
    int cam_pan_x = read_kv_int(state_path, "cam_pan_x", pan_dflt_follow ? 0 : selector_x);
    int cam_pan_y = read_kv_int(state_path, "cam_pan_y", pan_dflt_follow ? 0 : selector_y);
    int cam_pan_z = read_kv_int(state_path, "cam_pan_z", 0);
    /* FREE CAMERA BASE (owner 2026-10-27: "arrows move the xelector, not the camera ... same for 3D"): in mode 3 the camera used to sit at selector_x/y + pan, so every arrow press moved the camera. bv_menu_input.c now writes cam_base_x/z (the
     * camera's own anchor cell) the first time an arrow moves the xelector in mode 3, and pans it only when the xelector would leave the view. Without those keys mode 3 behaves exactly as before. */
    int cam_base_x = read_kv_int(state_path, "cam_base_x", -99999), cam_base_z = read_kv_int(state_path, "cam_base_z", -99999);
    int have_cam_base = (camera_mode == 3 && cam_base_x != -99999 && cam_base_z != -99999);
#ifdef BV_NO_CAM_BASE      /* -DBV_NO_CAM_BASE builds the engine as it was before the free camera base: the harness uses it as the NEGATIVE fixture of the 3D camera gate */
    have_cam_base = 0;
#endif
    /* REAL FIX 2026-08-04, direct user report ("still blank - map
     * screens are black"): mode 3/4's own eye.y = 12.0 + z_level*2.0
     * formula (build_camera(), deliberately anchor_h-FREE per this
     * file's own 2026-08-03 fix comment there) assumed a real ground
     * surface low enough for the z_level=0 default (eye.y=12) to clear
     * it - true for civ-txt/tactics-txt's own shallow boards, false for
     * piececraft-xyz's own real 32-layer world (surface ~16-18): a
     * fresh session's camera literally spawned INSIDE solid terrain,
     * which is exactly what a uniform near-black frame looks like (one
     * huge close-up voxel face filling the entire view). Real, generic
     * fix: default z_level from current_z (already the real ground
     * reference, not a magic constant) instead of a bare 0 - a shallow
     * board (current_z small) still gets 0, matching old behavior
     * exactly; a tall one gets real overhead clearance. */
    int default_z_level = (current_z > 12) ? ((current_z - 12 + 6) / 2) : 0;
    int cam_z_level = read_kv_int(state_path, "cam_z_level", default_z_level);
    /* Painted desk: the saved lift is the piececraft test stack
     * (cam_z_level 14 makes mode 3/4 eye.y = 12+28 = 40; pan 11/13/20
     * is that same stack). The desk itself is 3 cells tall. Remember
     * the numbers from the frame this desk opened and subtract them,
     * so the eye starts at the shallow-board height over the selector.
     * Keys pressed after that still move it: c/v and wasd change the
     * file, and only the change survives the subtract. Yaw and pitch
     * are not touched. The file itself is not rewritten. */
    {
        static char floor_cam_key[4352] = "";   /* the desk FOLDER, not g_mk.id: a reload of the same desk (the backslash skin swap appends to cells.marker) bumps the id and used to re-baseline the camera, snapping it home */
        static int floor_cam_z = 0, floor_pan_x = 0, floor_pan_y = 0, floor_pan_z = 0;
        if (maker_ground) {
            if (strcmp(floor_cam_key, g_mk.key) != 0) {
                snprintf(floor_cam_key, sizeof floor_cam_key, "%s", g_mk.key);
                floor_cam_z = cam_z_level;
                {   /* 2026-12-24: a desk change must not inherit the previous desk's pan from the state file (a bird or 2D pan = that desk's cursor cell, 1724 on a 2000 wide road): reset it to THIS desk's default before it becomes the baseline */
                    int dpx = pan_dflt_follow ? 0 : selector_x, dpy = pan_dflt_follow ? 0 : selector_y;
                    if (cam_pan_x != dpx || cam_pan_y != dpy || cam_pan_z != 0) { cam_pan_x = dpx; cam_pan_y = dpy; cam_pan_z = 0; bv_set_kv_int(state_path, "cam_pan_x", dpx); bv_set_kv_int(state_path, "cam_pan_y", dpy); bv_set_kv_int(state_path, "cam_pan_z", 0); }
                }
                floor_pan_x = cam_pan_x;
                floor_pan_y = cam_pan_y;
                floor_pan_z = cam_pan_z;
                {   /* the home framing of this desk (what the first view was): the ';' snap in bv_menu_input.c returns the camera to exactly this pan */
                    char hp[PATH_MAX + 32]; snprintf(hp, sizeof hp, "%s", state_path); char *sl = strrchr(hp, '/');
                    if (sl) { snprintf(sl + 1, 24, "cam_home.txt"); FILE *hf = fopen(hp, "w"); if (hf) { fprintf(hf, "%d %d %d %d\n", cam_pan_x, cam_pan_y, cam_pan_z, cam_z_level); fclose(hf); } }
                }
            }
            if (g_mk.globe) {      /* S1 (2026-12-21, D255): a GLOBE page has an ABSOLUTE camera. The rebase below made the first level an engine process saw its zero (eye = 12 + 2*(level - first level)), so the same jump level landed at a different height in every session, sometimes inside the planet (orange core / ball not drawn). Absolute: eye = 12 + 2*(level + 46) = 104 + 2*level, the baseline most sessions had; pans are not rebased. */
                cam_z_level += 46;
            } else {
                cam_z_level -= floor_cam_z;
                if (!pan_dflt_follow) { cam_pan_x -= floor_pan_x; cam_pan_y -= floor_pan_y; }   /* 2026-12-24: in the follow modes (1, 2) the pan is an OFFSET from the cursor (0 at the start), never a cursor cell: a baseline taken on the first frame of a desk in bird or free mode (pan = the cursor cell, 1724 on a 2000 wide road) made the third-person eye sit that many cells from the car, and a small board hid it */
                cam_pan_z -= floor_pan_z;
            }
            if (camera_mode == 4) {
                cam_pan_x += selector_x;
                cam_pan_y += selector_y;
            }
        }
    }

    double anchor_x = selector_x + 0.5, anchor_z = selector_y + 0.5;
    /* Modes 1 and 2 follow the xelector. Possessing an entity already
     * moved g_xelector_x/y onto that entity. Modes 3 and 4 stay detached. */
    if ((camera_mode == 1 || camera_mode == 2) && g_xelector_present) {
        anchor_x = g_xelector_x + 0.5;
        anchor_z = g_xelector_y + 0.5;
    }
    if (have_cam_base) { anchor_x = cam_base_x + 0.5; anchor_z = cam_base_z + 0.5; }      /* mode 3 with its own base: the xelector no longer drags the camera */
    /* REAL FIX 2026-08-03 (direct user diagnosis: "why doesn't it look
     * like a 3d game"): anchor_h used to come from terrain_height() of
     * a single glyph (the OLD single-slice extrusion model's own
     * height hint). Now that Y directly means "which real voxel layer"
     * (uniform unit cubes, see the DDA below), the camera's own anchor
     * height is simply the selector's own real current_z position -
     * the camera stands ON the same real voxel layer the selector/
     * xelector is actually at, exactly like a real Minecraft camera
     * tracks the player's own Y position, not a per-tile height hint. */
    /* REAL FIX 2026-08-04, direct user report ("1st person view is
     * still inside 'body', we cant see outside"): current_z's own
     * default was JUST changed (this same session) to the real GROUND
     * SURFACE (fixing the "2D view is all air" bug) - but anchor_h's
     * real job here is completely different: it's the camera's own EYE
     * height, which needs to be the AIR tile the player actually
     * stands IN, one level above the ground, not the ground block
     * itself. Reusing current_z for both meanings is exactly what put
     * the first-person eye INSIDE the solid ground voxel (eye.y =
     * current_z + 0.9, i.e. 0.9 units into a block that spans
     * current_z..current_z+1). Real fix: prefer the xelector's own
     * REAL, already-tracked pos_z (g_xelector_z, load_xelector()'s own
     * real per-frame read) - the actual air tile - falling back to
     * current_z+1 (same real "one above the drawn ground" logic) only
     * when no xelector exists at all. */
    double anchor_h = g_xelector_present ? (double)g_xelector_z : (double)current_z + 1.0;
    double pan_x = (camera_mode == 4) ? (cam_pan_x + 0.5) : (double)cam_pan_x;
    double pan_y = (camera_mode == 4) ? (cam_pan_y + 0.5) : (double)cam_pan_y;

    /* REAL FIX 2026-08-04, direct instruction ("all camera stuff needs
     * to be here [arrow_config.txt] including face distance for 1st,
     * tilt/height for 3rd - get it?"): same real config file
     * bv_menu_input.c's own arrow_config.txt already reads, extended
     * with the camera-geometry constants that used to be hardcoded
     * right here in build_camera() - a human can now retune first/
     * third-person framing by editing one text file and relaunching,
     * no C, no rebuild, matching the exact real request that produced
     * arrow_config.txt in the first place. */
    char cam_cfg_path[PATH_BUF];
    snprintf(cam_cfg_path, sizeof(cam_cfg_path), "%s/pieces/system/arrow_config.txt", focused_project_root);
    double fp_face_dist = read_kv_double(cam_cfg_path, "fp_face_distance", 0.3);
    double fp_eye_height = read_kv_double(cam_cfg_path, "fp_eye_height", 1.5);
    /* D262: `tp_style` = orbit (default: today's camera) or shoulder (over the shoulder). The style only picks the DEFAULTS; every tp_* key still overrides. */
    char tp_style[32] = ""; read_kv_str(cam_cfg_path, "tp_style", tp_style, sizeof(tp_style));
    int tp_is_shoulder = (strcmp(tp_style, "shoulder") == 0);
    double tp_distance = read_kv_double(cam_cfg_path, "tp_distance", tp_is_shoulder ? 5.0 : 3.0);
    double tp_height = read_kv_double(cam_cfg_path, "tp_height", tp_is_shoulder ? 4.5 : 4.0);
    double tp_look_down_deg = read_kv_double(cam_cfg_path, "tp_look_down_deg", tp_is_shoulder ? 12.0 : 20.0);
    g_tp_shoulder = read_kv_double(cam_cfg_path, "tp_shoulder", tp_is_shoulder ? 0.9 : 0.0);
    g_tp_lift = read_kv_double(cam_cfg_path, "tp_lift", 0.0);
    g_bird_h = read_kv_double(cam_cfg_path, "bird_height", 0.0);
    if (camera_mode == 4 && g_tf_set && read_kv_int(cam_cfg_path, "bird_follow", 0)) { pan_x = g_tf_x + 0.5; pan_y = g_tf_y + 0.5; }   /* 2026-12-24 (owner: "good camera even top down"): the top-down view follows the possessed game-driven token (a driven car); off by default */
    bv_gpu_set_ssaa(read_kv_int(cam_cfg_path, "render_ssaa", 1));   /* 2026-12-24: 1 = off; 2 or 3 = anti-aliased at rest (a TP row in the page camera.pdl) */
    double tp_aim_fov = read_kv_double(cam_cfg_path, "tp_aim_fov", 55.0);
    int tp_collide = read_kv_int(cam_cfg_path, "tp_collide", 1);      /* 1 = the third-person eye is pulled toward the character out of solid blocks (spring arm); 0 = old behaviour */
    int use_gpu_render = read_kv_int(cam_cfg_path, "use_gpu_render", 0);
    /* leave a flag bv_dispatch can cheaply stat, so it knows whether to
     * route 3D frames to the resident GPU daemon (no config parsing in
     * bv_dispatch). */
    bv_film_clock_load(project_root);      /* D267: the film clock for THIS frame (0 = the real clock) */
    {
        char gflag[PATH_BUF];
        snprintf(gflag, sizeof(gflag), "%s/pieces/display/.gpu_enabled", project_root);
        if (use_gpu_render) { FILE *gf = fopen(gflag, "w"); if (gf) fclose(gf); }
        else remove(gflag);
    }
    g_fov_deg = read_kv_double(cam_cfg_path, "fov_deg", 82.0);
    if (g_fov_deg < 40.0) g_fov_deg = 40.0;
    if (g_fov_deg > 120.0) g_fov_deg = 120.0;
    /* D262 aim zoom: while `aim=1` is in bv_state.txt (a projection the game bar writes from the aim verb) the third-person view narrows to tp_aim_fov. */
    if (camera_mode == 2 && read_kv_int(state_path, "aim", 0) == 1) {
        g_fov_deg = tp_aim_fov;
        if (g_fov_deg < 30.0) g_fov_deg = 30.0;
        if (g_fov_deg > 120.0) g_fov_deg = 120.0;
    }

    /* adaptive resolution: bv_dispatch writes "1" to .bv_render_lod for
     * a mid-burst coalesced refresh (camera still moving), "0"/absent
     * for the settled or host-driven frame. A "moving" frame raymarches
     * a 1/motion_lod_step grid and block-fills - blockier while you
     * move, one crisp full-res frame the instant the burst ends. */
    {
        char lodp[PATH_BUF]; int moving = 0;
        snprintf(lodp, sizeof(lodp), "%s/pieces/display/.bv_render_lod", project_root);
        FILE *lf = host_fopen(lodp, "r");
        if (lf) { if (fscanf(lf, "%d", &moving) != 1) moving = 0; fclose(lf); }
        g_lod_step = 1;   /* reset each frame (daemon mode reuses the global) */
        if (moving > 0) {
            int step = read_kv_int(cam_cfg_path, "motion_lod_step", 2);
            if (step < 1) step = 1;
            if (step > 4) step = 4;
            g_lod_step = step;
        }
        /* REAL FIX 2026-09-30, direct instruction ("scale render to
         * canvas, capped by cost budget... is there a compromise,
         * different step sizes?") - a canvas past RAYMARCH_BUDGET_PX
         * now raymarches at a coarser step instead of the old hard crop,
         * same block-fill-then-upscale mechanism "moving" already uses
         * above, just driven by size instead of motion. Whichever step
         * is larger wins (a big AND moving canvas still gets the size
         * floor, never finer than its own budget allows). size_step
         * grows with the ratio, not a fixed jump, so a canvas just over
         * budget only drops to step 2, not straight to 4. */
        {
            long px = (long)g_fw * (long)g_fh;
            int size_step = 1;
            while (size_step < 4 && px > (long)RAYMARCH_BUDGET_PX * size_step * size_step) size_step++;
            if (size_step > g_lod_step) g_lod_step = size_step;
        }
    }

    Camera cam = build_camera(camera_mode, cam_yaw, (camera_mode == 4 && g_tf_set && read_kv_int(cam_cfg_path, "bird_follow", 0) && read_kv_int(cam_cfg_path, "bird_down", 0)) ? -90.0 : cam_pitch, pan_x, pan_y, cam_pan_z, cam_z_level,
                               anchor_x, anchor_z, anchor_h,
                               fp_face_dist, fp_eye_height, tp_distance, tp_height,
                               tp_look_down_deg);
    {   /* DEBUG CAMERA (owner 2026-10-27: "you should be able to jump to whatever camera angle you need"): pieces/system/cam_look.txt of the focused project,
         * look_on=1 plus eye_x/eye_y/eye_z and at_x/at_y/at_z in WORLD coordinates (X = column, Y = up / level, Z = row; a painted map's floor top is Y 1.0).
         * It replaces the mode camera for the picture, the click pick and the cutaway; delete the file or look_on=0 to go back. Written by `board_ctl look`. */
        char lp[PATH_BUF]; snprintf(lp, sizeof(lp), "%s/pieces/system/cam_look.txt", focused_project_root);
        if (read_kv_int(lp, "look_on", 0) > 0) {
            Vec3 ey = { read_kv_double(lp, "eye_x", 0), read_kv_double(lp, "eye_y", 10), read_kv_double(lp, "eye_z", 0) };
            Vec3 at = { read_kv_double(lp, "at_x", 0), read_kv_double(lp, "at_y", 0), read_kv_double(lp, "at_z", 0) };
            if (read_kv_int(lp, "look_sel", 0) > 0 && g_xelector_present) {      /* look_sel=1: the target is the selector (in rpg-space the character you control), whatever the desk offset */
                at.x = g_xelector_x + 0.5; at.z = g_xelector_y + 0.5; at.y = (maker_ground ? 1.0 + g_xelector_z + 0.8 : g_xelector_z + 0.5);
            }
            {   double ld = read_kv_double(lp, "look_dist", 0);      /* look_dist above 0: orbit the target (look_yaw / look_pitch degrees, pitch negative = looking down) */
                if (ld > 0) { double yw = read_kv_double(lp, "look_yaw", 180) * M_PI_LOCAL / 180.0, pt = read_kv_double(lp, "look_pitch", -35) * M_PI_LOCAL / 180.0;
                    ey.x = at.x - ld * cos(pt) * sin(yw); ey.y = at.y - ld * sin(pt); ey.z = at.z - ld * cos(pt) * cos(yw); } }
            Vec3 dv = { at.x - ey.x, at.y - ey.y, at.z - ey.z };
            if (dv.x * dv.x + dv.y * dv.y + dv.z * dv.z > 1e-9) {
                cam.eye = ey; cam.forward = v3_norm(dv);
                if (fabs(cam.forward.y) > 0.999) { Vec3 fu = { 0, 0, 1 }; Vec3 rr = v3_norm(v3_cross(fu, cam.forward)); cam.up = v3_norm(v3_cross(rr, cam.forward)); cam.right = v3_scale(rr, -1.0); }
                else { Vec3 wu = { 0, 1, 0 }; cam.right = v3_norm(v3_cross(wu, cam.forward)); cam.up = v3_norm(v3_cross(cam.forward, cam.right)); }
            }
        }
    }

    g_click_board = board3d;
    g_click_bw = board_w; g_click_bh = board_h; g_click_zc = z_count;
    g_click_z = current_z; g_click_sx = selector_x; g_click_sy = selector_y;
    g_click_cam = cam;
    g_click_ready = 1;
    snprintf(g_click_focus, sizeof(g_click_focus), "%s", focused_project_root);
    {
        int hx, hy, hz, cx = 0, cy = 0, hit = 0;
        g_pick_maker = maker_ground; g_pick_mw = g_mk.w; g_pick_mh = g_mk.h; g_pick_globe = g_pick_globe && g_mk.globe;   /* the previous frame published the centre; valid only while this page is a globe */
        if (bv_fp_drag_look_at(project_root, focused_project_root, house_root)) hit = 0;
        else hit = bv_ray_click(house_root, &cam, board3d, board_w, board_h, z_count,
                               &hx, &hy, &hz, &cx, &cy);
        bv_write_click_hud(focused_project_root, hit, hx, hy, hz, cx, cy);
        bv_write_click_proj(focused_project_root, hit, hx, hy, hz, cx, cy, &cam);
        if (hit <= 0 && hit != 0) {      /* 2026-11-04: WHY did the pick miss? one extra line of facts next to the HUD (board size, solid voxels, camera) */
            long solid = 0; for (int zz = 0; zz < z_count && zz < MAX_VOXEL_Z; zz++) for (int yy = 0; yy < board_h && yy < MAX_BOARD_DIM; yy++) for (int xx = 0; xx < board_w && xx < MAX_BOARD_DIM; xx++) if (!voxel_is_air(board3d[zz][yy][xx])) solid++;
            char dp[PATH_BUF]; snprintf(dp, sizeof(dp), "%s/pieces/display/click_dbg.txt", focused_project_root); FILE *df = host_fopen(dp, "w");
            if (df) { fprintf(df, "board=%dx%dx%d solid=%ld maker_ground=%d eye=%.1f,%.1f,%.1f fwd=%.2f,%.2f,%.2f px=%d,%d\n", board_w, board_h, z_count, solid, (int)maker_ground, cam.eye.x, cam.eye.y, cam.eye.z, cam.forward.x, cam.forward.y, cam.forward.z, cx, cy); fclose(df); } }
        if (hit > 0) {
            g_ray_hit = 1; g_ray_x = hx; g_ray_y = hy; g_ray_z = hz;
            char pam[PATH_BUF]; snprintf(pam, sizeof(pam), "%s/pieces/display/place_armed.txt", project_root); int placing = access(pam, F_OK) == 0;
            if (!placing) bv_xelector_to(project_root, focused_project_root, hx, hy);      /* placing: the click moves only the PLACER (the green box), never the xelector, which is the possessed character */
            write_pick_txt(focused_project_root, board3d, board_w, board_h, z_count, hx, hy, hz);
            char pp[PATH_BUF];
            snprintf(pp, sizeof(pp), "%s/pieces/display/placer.txt", project_root);
            if (placing) { FILE *pf0 = host_fopen(pp, "w"); if (pf0) { fprintf(pf0, "armed=1\nx=%d\ny=%d\nz=%d\n", hx, hy, hz); fclose(pf0); } }
            else {
            /* Move range finder open: the click selects / places (desk behaviour). */
            /* Painted (maker) maps have no placer: the arrows must drive the xelector (rpg-pet INT moves its monster from it), and a stored canvas click re-arming the placer on every frame turned them into a giant
             * green selector in the sky. */
            if (maker_ground) {      /* 2026-11-04: a brush armed from the palettes bar places at the placer cell; on a painted map the click must move that cell too (it stayed where the arrows left it) */
                char bm2[PATH_BUF]; snprintf(bm2, sizeof(bm2), "%s/pieces/display/brush_mode.txt", project_root);
                if (access(bm2, F_OK) == 0 && read_kv_int(pp, "armed", 0) > 0) { int pz = read_kv_int(pp, "z", 0); FILE *pf2 = host_fopen(pp, "w"); if (pf2) { fprintf(pf2, "armed=1\nx=%d\ny=%d\nz=%d\n", hx, hy, pz); fclose(pf2); } }
            }
            if (!bvr_click(focused_project_root, project_root, hx, hy, board_w, board_h) && !maker_ground) {
                FILE *pf = host_fopen(pp, "w");
                if (pf) { fprintf(pf, "armed=1\nx=%d\ny=%d\nz=%d\n", hx, hy, hz); fclose(pf); }
            }
            }      /* end of the not-placing branch */
        }
    }

    /* Real, live game clock read - see clear_sky()/compute_sun_light_
     * level()'s own header comments (xyz-ngn-plan.md §1/§2). A host
     * with no real world_01/state.txt yet (civ-txt/tactics-txt, or
     * piececraft-xyz before Confirm & Start) gets game_epoch=0, a real
     * honest fallback (compute_sun_light_level(0) is still a valid,
     * real orbital position, not a crash). */
    /* REAL, NEW 2026-08-04, direct instruction ("allow turned on or
     * off in config file") - same real config file every other camera
     * tunable already lives in. Disabled: flat sky (matches this
     * file's own real pre-lighting-engine default exactly), flat 1.0
     * ground light (no darkening), sun/moon objects hidden below - a
     * real, honest fallback to the OLD behavior, not a half-measure. */
    int lighting_enabled = read_kv_int(cam_cfg_path, "lighting_enabled", 1);

    char world_state_path_sky[PATH_BUF];
    snprintf(world_state_path_sky, sizeof(world_state_path_sky), "%s/pieces/world_01/state.txt", focused_project_root);
    long long game_epoch_sky = read_kv_ll(world_state_path_sky, "game_time_epoch_sec", 0);
    double game_light_level_sky = lighting_enabled ? compute_sun_light_level(game_epoch_sky) : 1.0;
    if (lighting_enabled) clear_sky(game_light_level_sky);
    else { for (int yy = 0; yy < g_fh; yy++) for (int xx = 0; xx < g_fw; xx++) { unsigned char *p = FB(xx, yy); p[0]=135; p[1]=180; p[2]=220; p[3]=255; } }

    /* Distance fog (owner 2026-10-08, "show things in the distance like GTA"): #.desktop/hq_ui.pdl view_fog_start / view_fog_end in
     * cells; hits between them fade to the sky colour, beyond fog_end they are all sky colour. 0 / absent = off. Same two numbers
     * drive the GPU shader (u_fog_*) and this CPU loop. */
    double fog_start = 0, fog_end = 0;
    unsigned char fog_sky[3] = {135, 180, 220};
    if (house_root[0]) {
        char hqp[PATH_BUF];
        snprintf(hqp, sizeof(hqp), "%s/#.desktop/hq_ui.pdl", house_root);
        fog_start = (double)read_kv_int(hqp, "view_fog_start", 0);
        fog_end   = (double)read_kv_int(hqp, "view_fog_end", 0);
        if (fog_start < 0) fog_start = 0;
    }
    {   /* a page view.pdl wins, then the project view.pdl. House fog stays 18..48. */
        char vq[PATH_BUF], mapid[64], deskid[64];
        mapid[0] = 0; deskid[0] = 0;
        bv_world_ids(world_state_path_sky, mapid, sizeof(mapid), deskid, sizeof(deskid));
        int fe = -1, fs = -1;
        if (mapid[0] && deskid[0]) {
            snprintf(vq, sizeof(vq), "%s/%s/view.pdl", bp_dir(focused_project_root, mapid), deskid);
            fe = read_kv_int(vq, "view_fog_end", -1);
            fs = read_kv_int(vq, "view_fog_start", -1);
        }
        if (fe < 0) {
            snprintf(vq, sizeof(vq), "%s/pieces/system/view.pdl", focused_project_root);
            fe = read_kv_int(vq, "view_fog_end", -1);
            fs = read_kv_int(vq, "view_fog_start", -1);
        }
        if (fe >= 0) { fog_end = (double)fe; if (fs >= 0) fog_start = (double)fs; }
    }
    { unsigned char *fp = FB(g_fw / 2, g_fh / 2); fog_sky[0] = fp[0]; fog_sky[1] = fp[1]; fog_sky[2] = fp[2]; }   /* sky just filled, before any hit */

    CelestialBody sun_body = lighting_enabled ? load_celestial_body(focused_project_root, "sun_01") : (CelestialBody){0,0,0,0};
    CelestialBody moon_body = lighting_enabled ? load_celestial_body(focused_project_root, "moon_01") : (CelestialBody){0,0,0,0};

    /* Legend/reference cube world bounds - exact mutaclysm convention
     * (draw_debug_cube's own header comment): X+/right=red, X-/left=
     * blue, Y+/top=green, Y-/bottom=brown, Z+/back=white, Z-/front=
     * dark. Solid per-face colors, no texture (matches mutaclysm's own
     * debug cube - it's a calibration aid, not real terrain). */
    const double cube_x0 = -1, cube_x1 = 0, cube_y0 = -1, cube_y1 = 0, cube_z0 = -1, cube_z1 = 0;

    /* REAL FIX 2026-08-02, live-caught bug ("V shaped cutoff at the
     * bottom of the map when the camera moves back, whole map
     * disappears if it moves back further"): max_steps below used to
     * be a fixed `board_w + board_h + 8`, sized assuming the camera
     * starts near/inside the board. Once the camera pans away (bird's-
     * eye/free-roam modes), a ray converging toward the board from
     * OUTSIDE it needs roughly (distance-to-board, in cells) EXTRA DDA
     * steps just to reach col/row in [0,board_w)x[0,board_h) before it
     * can ever test a real hit - the fixed budget ran out before
     * distant/grazing-angle rays (concentrated near the bottom-center
     * of the screen when viewed from above at a distance, producing
     * exactly the observed "V" shape) ever got there, so they
     * incorrectly resolved to sky. Compute the camera's own distance
     * from the board's bounding box once per FRAME (cheap, not per
     * pixel) and size the per-pixel step budget to comfortably cover
     * it, regardless of how far the camera is ever panned. */
    /* REAL PERFORMANCE FIX 2026-08-02/03 (see &.widgits/board-viewer/
     * PITFALLS.txt pitfall 1 for the full story - this replaces an
     * earlier, real-but-wasteful attempt): the previous fix set an
     * UNCONDITIONAL max_steps floor of FRAME_W(640) - meaning every
     * pixel that's genuinely sky (a large fraction of ANY frame, even
     * at normal camera distance) walked up to 640 wasted DDA
     * iterations before giving up, tanking performance across the
     * board, not just at extreme camera distance. Live-caught: "since
     * we added greater length of view... it seems to have slowed down
     * render... mutaclysm is way faster."
     *
     * REAL FIX: a cheap, coarse per-pixel rejection test FIRST - one
     * single ray/AABB test against the board's OWN OUTER bounding box
     * (not per-cell) - before ever entering the expensive per-cell DDA
     * loop at all. A ray that can't possibly hit the board's overall
     * extents costs exactly one slab test (the same primitive already
     * used for the legend cube) and moves on - no DDA, no wasted
     * iterations, regardless of camera distance. A ray that DOES pass
     * this coarse test is now known to actually enter the board's own
     * bounding region, so a MODEST, board-scale max_steps
     * (board_w+board_h+32) is genuinely sufficient for the per-cell DDA
     * that follows - the earlier distance/height-scaled inflation is
     * no longer needed at all, since the coarse test already handles
     * "ray never reaches the board" cheaply and correctly, and once a
     * ray IS confirmed to reach the board's bounding region, the
     * number of individual CELLS it can possibly cross is bounded by
     * the board's own small size, not by how far away the camera
     * started. */
    /* REAL FIX 2026-08-03: -0.4..2.0 was sized for the OLD single-slice
     * terrain_height() range (plains 0.0 .. capital 1.2). A real voxel
     * grid spans 0..z_count (up to 32 for piececraft-xyz's own real
     * chunks) - the coarse rejection test and per-pixel step budget
     * both need to cover the ACTUAL loaded grid's own real height, not
     * the old hardcoded terrain-height range, or rays aimed at upper/
     * lower voxel layers would be coarsely (and wrongly) rejected
     * before the real per-cell DDA ever ran. */
    const double board_bbox_y0 = -0.4, board_bbox_y1 = (double)z_count + 0.5;
    int frame_max_steps = board_w + board_h + z_count + 32;
    /* A 256-wide page made this board_w+board_h, so every pixel walked
     * hundreds of cells on the CPU. Fog already hides past fog_end.
     * Cap the walk there. 96 is the hard ceiling either way. */
    if (fog_end > fog_start) {
        int fog_steps = (int)fog_end + 8;
        if (fog_steps < frame_max_steps) frame_max_steps = fog_steps;
    }
    if (frame_max_steps > 96) frame_max_steps = 96;

    /* Real texture-cache warm-up, added 2026-08-03 for the OpenMP
     * parallel per-pixel loop just below (real perf fix - see
     * mc-speed-algos.md for the full writeup). get_voxel8_cached()
     * mutates the shared g_voxel8_cache[]/g_voxel8_cache_count global
     * state on a CACHE MISS (real fopen+parse+insert) - safe from a
     * single thread, a genuine data race if two threads both miss the
     * SAME uncached path at once once the loop below runs in parallel.
     * Real fix: populate every texture this frame could possibly need
     * HERE, single-threaded, before the parallel region starts - by
     * the time any worker thread calls get_voxel8_cached(), every real
     * path is already a cache HIT (pure read, genuinely safe to share
     * across threads with no lock). Small, fixed set of real paths -
     * one call per DISTINCT terrain glyph asset + one per DISTINCT
     * entity asset, cheap next to the per-pixel work itself. */
    for (int i = 0; i < g_terrain_legend_count; i++) {
        if (!g_terrain_legend[i].asset_hex[0]) continue;
        char warm_path[PATH_BUF];
        snprintf(warm_path, sizeof(warm_path), "%s/pieces/registry/emoji_assets/%s/voxels_16.csv",
                 project_root, g_terrain_legend[i].asset_hex);
        get_voxel8_cached(warm_path);
    }
    for (int i = 0; i < g_entity_count; i++) {
        if (!g_entities[i].hex[0]) continue;
        char warm_path[PATH_BUF];
        snprintf(warm_path, sizeof(warm_path), "%s/pieces/registry/emoji_assets/%s/voxels_16.csv",
                 project_root, g_entities[i].hex);
        get_voxel8_cached(warm_path);
    }

    /* Real per-pixel DDA raymarch (Amanatides & Woo grid traversal),
     * ported from mutaclysm's own raymarch_walls_3d() core loop
     * structure (ops/compose_rgb_frame.c:1219-1416), adapted to this
     * project's own single-scalar-height terrain model: every board
     * cell is tested as ONE AABB (thin slab for flat/water terrain,
     * a real tall box for forest/hills/capital) in the SAME unified
     * walk, rather than mutaclysm's own separate floor-quad-pass +
     * wall-raymarch-pass split (that split exists there because
     * mutaclysm has a real walkable/wall glyph registry; this project
     * doesn't need that distinction). */
    /* Real multi-core parallelism, added 2026-08-03 (direct user report:
     * "the render is super slow... even mutaclysm can render more than
     * this"). OpenCL was considered and REJECTED - this environment has
     * the loader/headers installed but `clinfo` reports ZERO actual
     * platforms/devices, so an OpenCL kernel would compile but fail at
     * runtime with no hardware to run it on. OpenMP, by contrast, is a
     * real, available, CPU-only parallelism path (libgomp confirmed
     * present, 8 real cores available) - each pixel's own ray is fully
     * independent (reads shared read-only state: cam/board3d/col_top/
     * col_bottom/col_solid/terrain legend/entities/xelector - all
     * finished loading before this point; writes only to its own
     * disjoint fb[sy][sx] cell) - genuinely embarrassingly parallel,
     * matching the SAME core insight real GPU rasterizers exploit
     * (many independent per-pixel/per-fragment computations), just
     * applied to the CPU cores actually available here instead of a
     * GPU that isn't. See this file's own get_voxel8_cached() warm-up
     * loop just above for the ONE real thread-safety hazard this
     * required fixing first (a shared mutable texture cache). See
     * mc-speed-algos.md for the full writeup. */
    /* ---- Path A: GPU raymarch backend (BV-GPU-RENDER-DESIGN.md).
     * arrow_config.txt use_gpu_render=1. On any GL/EGL failure the
     * call returns non-zero and we fall through to the CPU loop
     * below, so this is a pure opt-in accelerator - nothing regresses
     * if the box has no working EGL. v1: terrain + flat-colour AABBs
     * (no phymoji voxel detail, no shadow rays). ---- */
    int gpu_done = 0;
    static int g_aim_reach = 5;      /* AIM (D147): decided once per frame here; the cast runs in the GPU path where the rendered grid exists (no grid = no aim: the CPU path keeps the game's own rule) */
    g_aim_on = camera_mode == 1 && bv_aim_cfg(focused_project_root, &g_aim_reach); g_aim_wired = 0; g_aim_hit = 0;
#ifdef BV_HAVE_GPU
    g_prof_load_ms = bv_now_ms_() - prof_t0;
    if (use_gpu_render) {
        double gpu_t0 = bv_now_ms_();
        static BvGpuScene sc;            /* static: ~7KB of box arrays */
        static unsigned char gpu_grid[MAX_BOARD_DIM * MAX_BOARD_DIM * MAX_VOXEL_Z];
        memset(&sc, 0, sizeof(sc));
        sc.w = g_fw; sc.h = g_fh; sc.focal = (float)cam.focal;
        sc.lod_step = g_lod_step;   /* motion frames raymarch at reduced res on the GPU too */
        sc.eye[0]=(float)cam.eye.x;   sc.eye[1]=(float)cam.eye.y;   sc.eye[2]=(float)cam.eye.z;
        sc.fwd[0]=(float)cam.forward.x; sc.fwd[1]=(float)cam.forward.y; sc.fwd[2]=(float)cam.forward.z;
        sc.right[0]=(float)cam.right.x; sc.right[1]=(float)cam.right.y; sc.right[2]=(float)cam.right.z;
        sc.up[0]=(float)cam.up.x;     sc.up[1]=(float)cam.up.y;     sc.up[2]=(float)cam.up.z;
        int vox = 0, voy = 0, vww = board_w, vwh = board_h;
        bv_view_window(board_w, board_h, cam.eye.x, cam.eye.z, &vox, &voy, &vww, &vwh);
        sc.board_w = vww; sc.board_h = vwh; sc.z_count = z_count;
        sc.eye[0] = (float)(cam.eye.x - vox);
        sc.eye[2] = (float)(cam.eye.z - voy);
        for (int lvl=0; lvl<z_count; lvl++)
          for (int row=0; row<vwh; row++)
            for (int col=0; col<vww; col++)
              gpu_grid[col + row*vww + lvl*vww*vwh] =
                  (unsigned char)board3d[lvl][row + voy][col + vox];
        sc.grid = gpu_grid;
        /* legend: SOLID glyphs only (air -> not in the LUT -> no hit).
         * Each gets a 16x16 emoji-texture slice from its asset_hex so
         * the GPU terrain looks like the CPU's per-voxel-face texturing,
         * not a flat colour plane. */
        sc.legend_n = 0;
        for (int i=0; i<g_terrain_legend_count && sc.legend_n<BV_GPU_MAX_LEGEND; i++) {
            if (voxel_is_air(g_terrain_legend[i].glyph)) continue;
            int L = sc.legend_n;
            sc.legend_glyph[L] = (unsigned char)g_terrain_legend[i].glyph;
            sc.legend_rgb[L][0] = g_terrain_legend[i].r / 255.0f;
            sc.legend_rgb[L][1] = g_terrain_legend[i].g / 255.0f;
            sc.legend_rgb[L][2] = g_terrain_legend[i].b / 255.0f;
            sc.legend_has_tex[L] = 0;
            sc.legend_bbox[L][0]=0; sc.legend_bbox[L][1]=0; sc.legend_bbox[L][2]=1; sc.legend_bbox[L][3]=1;
            if (g_terrain_legend[i].asset_hex[0]) {
                char ap[PATH_BUF];
                snprintf(ap, sizeof(ap), "%s/pieces/registry/emoji_assets/%s/voxels_16.csv",
                         project_root, g_terrain_legend[i].asset_hex);
                Voxel8Cache *vc = get_voxel8_cached(ap);
                if (vc && vc->loaded && vc->resolution == 16) {
                    for (int p = 0; p < 256; p++) {
                        int src = (p < vc->count) ? p : 0;
                        sc.legend_tex[L][p*4+0] = vc->pixels[src][0];
                        sc.legend_tex[L][p*4+1] = vc->pixels[src][1];
                        sc.legend_tex[L][p*4+2] = vc->pixels[src][2];
                        sc.legend_tex[L][p*4+3] = vc->pixels[src][3];
                    }
                    sc.legend_has_tex[L] = 1;
                    sc.legend_bbox[L][0] = vc->bbox_u0 / 16.0f;
                    sc.legend_bbox[L][1] = vc->bbox_v0 / 16.0f;
                    sc.legend_bbox[L][2] = vc->bbox_u1 / 16.0f;
                    sc.legend_bbox[L][3] = vc->bbox_v1 / 16.0f;
                }
            }
            if (g_emv) {   /* emoji view: a tile texture per legend letter, its own emoji, else the GLYPH row, else the TONE of its colour */
                const TerrainLegendEntry *le = &g_terrain_legend[i];
                const EmvRow *t = emv_tone(le->r, le->g, le->b);
                const char *hx = emv_pic(le->asset_hex) ? le->asset_hex : emv_glyph(le->glyph) ? emv_glyph(le->glyph) : t ? t->hex : "-";
                int cr = t ? t->out[0] : le->r, cg = t ? t->out[1] : le->g, cb = t ? t->out[2] : le->b;
                emv_tile(sc.legend_tex[L], 16, 16, 0, 0, 16, cr, cg, cb, hx);
                sc.legend_has_tex[L] = 1; sc.legend_rgb[L][0] = cr / 255.0f; sc.legend_rgb[L][1] = cg / 255.0f; sc.legend_rgb[L][2] = cb / 255.0f;
                sc.legend_bbox[L][0] = sc.legend_bbox[L][1] = 0; sc.legend_bbox[L][2] = sc.legend_bbox[L][3] = 1;
            }
            sc.legend_n++;
        }
        /* A TSOTS desk is the 3D map. POV 1-4 use it the same way mutaclysm
         * uses its voxel world. No separate key. Desks with no cells.rgba
         * fail maker_load and stay the old letter blocks. Camera locals
         * above are not written here. */
        if (maker_load(focused_project_root)) {
            bv_view_window(g_mk.w, g_mk.h, cam.eye.x, cam.eye.z, &vox, &voy, &vww, &vwh);
            sc.eye[0] = (float)(cam.eye.x - vox);
            sc.eye[2] = (float)(cam.eye.z - voy);
            static unsigned short view_cells[BV_VIEW_DIM * BV_VIEW_DIM * 2], view_under[BV_VIEW_DIM * BV_VIEW_DIM];
            int cropped = (vox || voy || vww != g_mk.w || vwh != g_mk.h);
            char vp[PATH_BUF], mode[32];
            snprintf(vp, sizeof(vp), "%s/pieces/system/view.pdl", focused_project_root);
            read_kv_str(vp, "event_draw", mode, sizeof(mode));
            int card_furn = strncmp(mode, "billboard", 9) == 0 && !g_mk.nocard;      /* a terrain desk opts out (cells.txt furniture_cards=0) */
            /* building_draw=sprite (view.pdl, default cubes; building_thickness=10..100 percent of a cell, default 80): tall glyph cells (height >= 3: walls, doors) are drawn like a sprite entity - the picture of the cell's tile, each opaque pixel a column,
             * transparent pixels left out - instead of a stack of cubes. Budget: at most BSPR_MAX_BOXES slabs (a cell of height h costs h) and BSPR_MAX_SLOTS distinct tile pictures (a model each); cells over the budget stay cubes. */
            char bmode[32]; read_kv_str(vp, "building_draw", bmode, sizeof(bmode));
            int bld = strncmp(bmode, "sprite", 6) == 0;
            g_bspr_any = 0;
            g_bspr_thick = read_kv_int(vp, "building_thickness", 80); if (g_bspr_thick < 10) g_bspr_thick = 10; if (g_bspr_thick > 100) g_bspr_thick = 100;
            if (bld) {
                size_t need = (size_t)g_mk.w * (size_t)g_mk.h;
                if (need > g_bspr_cap) { free(g_bspr); g_bspr = calloc(need, 1); g_bspr_cap = g_bspr ? need : 0; }
                if (!g_bspr) bld = 0;
            }
            if (bld) {
                int slots_seen[BSPR_MAX_SLOTS], ns = 0, nbox = 0;
                memset(g_bspr, 0, (size_t)g_mk.w * (size_t)g_mk.h);
                if (g_mk.glyph && g_mk.cells) {
                    for (int my = 0; my < g_mk.h && nbox < BSPR_MAX_BOXES; my++)
                        for (int mx = 0; mx < g_mk.w && nbox < BSPR_MAX_BOXES; mx++) {
                            unsigned char zg = (unsigned char)g_mk.glyph[my * g_mk.w + mx];
                            if (zg >= 128 || g_mk.draw[zg] || g_mk.zh[zg] < 3 || nbox + g_mk.zh[zg] > BSPR_MAX_BOXES) continue;
                            unsigned short *bc = g_mk.cells + ((size_t)my * g_mk.w + mx) * 2;
                            int bslot = bc[1] ? bc[1] : bc[0];
                            if (bslot <= 0) continue;
                            int known = 0; for (int k = 0; k < ns; k++) if (slots_seen[k] == bslot) known = 1;
                            if (!known) { if (ns >= BSPR_MAX_SLOTS) continue; slots_seen[ns++] = bslot; }
                            g_bspr[(size_t)my * g_mk.w + mx] = 1; nbox += g_mk.zh[zg]; g_bspr_any = 1;
                        }
                }
            }
#define BSPR(mx_, my_) (g_bspr && g_bspr_any && (mx_) >= 0 && (my_) >= 0 && (mx_) < g_mk.w && (my_) < g_mk.h && g_bspr[(size_t)(my_) * g_mk.w + (size_t)(mx_)])
            if (g_mk.key[0]) maker_read_events(g_mk.key);
            int z_count = 1;
            for (int row = 0; row < vwh; row++)
                for (int col = 0; col < vww; col++) {
                    int mx = col + vox, my = row + voy;
                    int h = 1, sprite = 0;
                    if (g_mk.glyph && mx >= 0 && my >= 0 && mx < g_mk.w && my < g_mk.h) {
                        unsigned char zg = (unsigned char)g_mk.glyph[my * g_mk.w + mx];
                        /* Height 2 is a table or stool. Billboard mode does not stack a cube. */
                        int furn = card_furn && zg < 128 && g_mk.zh[zg] == 2;
                        if (zg < 128 && g_mk.draw[zg]) sprite = 1;
                        else if (furn) sprite = 1;
                        else if (BSPR(mx, my)) sprite = 1;
                        else if (zg < 128 && g_mk.zh[zg] > 1) h = g_mk.zh[zg];
                    }
                    size_t src = ((size_t)my * g_mk.w + (size_t)mx) * 2;
                    if (h <= 1 && !sprite && my >= 0 && my < g_mk.h && mx >= 0 && mx < g_mk.w && g_mk.cells[src + 1] && !g_mk.evlift) h = 3;   /* a voxel desk (event_lift=1, rmmc) has a side tile on EVERY column: the painted-desk "wall tile = 3 high" rule made every 1-high cell 3 high, and the game logic (level +1) buried the character 2 levels deep in it (owner 2026-11-26, Asa invisible in the dirt trench) */
                    if (h > MAX_VOXEL_Z - g_mk.zoff) h = MAX_VOXEL_Z - g_mk.zoff;
                    if (h + g_mk.zoff > z_count) z_count = h + g_mk.zoff;
                }
            for (int i = 0; i < g_ve_n; i++) if (g_ve[i].slot) { int top = g_mk.zoff + g_ve[i].lvl + 1; if (top > MAX_VOXEL_Z) top = MAX_VOXEL_Z; if (top > z_count) z_count = top; }      /* voxedit (D148): room for a block placed above every column */
            memset(gpu_grid, 0, (size_t)vww * (size_t)vwh * (size_t)z_count);
            for (int row = 0; row < vwh; row++)
                for (int col = 0; col < vww; col++) {
                    int mx = col + vox, my = row + voy;
                    size_t src = ((size_t)my * g_mk.w + (size_t)mx) * 2;
                    int h = 1, sprite = 0, furn = 0;
                    if (g_mk.glyph && mx >= 0 && my >= 0 && mx < g_mk.w && my < g_mk.h) {
                        unsigned char zg = (unsigned char)g_mk.glyph[my * g_mk.w + mx];
                        furn = card_furn && zg < 128 && g_mk.zh[zg] == 2;
                        if (zg < 128 && g_mk.draw[zg]) sprite = 1;
                        else if (furn) sprite = 1;
                        else if (BSPR(mx, my)) sprite = 1;
                        else if (zg < 128 && g_mk.zh[zg] > 1) h = g_mk.zh[zg];
                    }
                    if (h <= 1 && !sprite && my >= 0 && my < g_mk.h && mx >= 0 && mx < g_mk.w && g_mk.cells[src + 1] && !g_mk.evlift) h = 3;   /* a voxel desk (event_lift=1, rmmc) has a side tile on EVERY column: the painted-desk "wall tile = 3 high" rule made every 1-high cell 3 high, and the game logic (level +1) buried the character 2 levels deep in it (owner 2026-11-26, Asa invisible in the dirt trench) */
                    {   /* holes have no block; DEPTH hangs blocks below the floor level (level zoff) */
                        int zo = g_mk.zoff, lo = zo, hi = zo + h, hole = 0;
                        if (g_mk.glyph && mx >= 0 && my >= 0 && mx < g_mk.w && my < g_mk.h) {
                            unsigned char zg = (unsigned char)g_mk.glyph[my * g_mk.w + mx];
                            if (zg < 128) { lo = zo - g_mk.depth[zg]; hi -= g_mk.zs[zg]; }      /* a sunk glyph: its top is zs levels below the floor top (negative EXTRUDE) */
                        }
                        if (g_mk.cdepth_any && mx >= 0 && my >= 0 && mx < g_mk.w && my < g_mk.h) lo = zo - g_mk.cdepth[(size_t)my * g_mk.w + mx];      /* per-cell depth wins: tapered undersides */
                        if (zo && !g_mk.cells[src] && !g_mk.cells[src + 1]) hole = 1;     /* no tile at all = air, once negative levels are in use */
                        if (hi <= lo) hole = 1;      /* a sunk surface with no hung body under it is nothing at all */
                        if (hi > z_count) hi = z_count;
                        if (!hole) for (int lvl = lo; lvl < hi; lvl++) gpu_grid[col + row * vww + lvl * vww * vwh] = 1;
                        view_under[(size_t)row * vww + col] = 0;
                        if (g_mk.under_any && mx >= 0 && my >= 0 && mx < g_mk.w && my < g_mk.h && g_mk.under[(size_t)my * g_mk.w + mx]) {      /* the second run: a planet under a hovering hull */
                            size_t ci = (size_t)my * g_mk.w + mx; int ulo = zo - g_mk.udep[ci], uhi = zo + 1 - g_mk.usink[ci];
                            if (uhi > ulo && ulo >= 0) { for (int lvl = ulo; lvl < uhi && lvl < z_count; lvl++) gpu_grid[col + row * vww + lvl * vww * vwh] = 1; view_under[(size_t)row * vww + col] = g_mk.under[ci]; } }
                    }
                    if (cropped || card_furn || g_bspr_any) {
                        unsigned short fl = g_mk.cells[src], wl = g_mk.cells[src + 1];
                        if (furn) {                     /* the cube's tile moves onto the card; the floor stays when it is a tile of its own or the ground next door, else it is black */
                            int ground = fl != wl;
                            for (int n = 0; !ground && n < 4; n++) {
                                int ax = mx + (n == 0) - (n == 1), ay = my + (n == 2) - (n == 3);
                                if (ax < 0 || ay < 0 || ax >= g_mk.w || ay >= g_mk.h) continue;
                                unsigned char ag = (unsigned char)g_mk.glyph[ay * g_mk.w + ax];
                                ground = (ag >= 128 || g_mk.zh[ag] != 2) && g_mk.cells[((size_t)ay * g_mk.w + ax) * 2] == fl;
                            }
                            if (!ground) fl = 0;
                            wl = 0;
                        }
                        if (BSPR(mx, my)) wl = 0;       /* the wall tile moves onto the extruded building picture; the floor stays */
                        view_cells[((size_t)row * vww + col) * 2] = fl;
                        view_cells[((size_t)row * vww + col) * 2 + 1] = wl;
                    }
                }
            sc.board_w = vww; sc.board_h = vwh; sc.z_count = z_count;
            for (int i = 0; i < g_ve_n; i++) {      /* voxedit (D148): single blocks the columns cannot say, after the columns, in file order */
                int col = g_ve[i].x - vox, row = g_ve[i].z - voy, lvl = g_mk.zoff + g_ve[i].lvl;
                if (col < 0 || row < 0 || col >= vww || row >= vwh || lvl < 0 || lvl >= z_count) continue;
                gpu_grid[col + row * vww + lvl * vww * vwh] = g_ve[i].slot ? (unsigned char)(1 | (g_ve[i].shape << 5)) : 0;   /* D195: the shape rides in the top 3 bits, the legend index stays in the low 5 (the shader masks it) */
            }
            sc.grid = gpu_grid;
            sc.legend_n = 1; sc.legend_glyph[0] = 1;
            sc.legend_rgb[0][0] = sc.legend_rgb[0][1] = sc.legend_rgb[0][2] = 0.5f;
            sc.legend_has_tex[0] = 0;
            sc.maker = 1; sc.maker_id = g_mk.id + (card_furn ? 100000 : 0) + (g_bspr_any ? 200000 : 0) + (cropped ? ((vox / BV_VIEW_CHUNK + 1) * 131071 + (voy / BV_VIEW_CHUNK + 1) * 8191) * 4 : 0);   /* 2026-12-24: the GPU re-uploads the cells only when this id changes, so the id must carry the crop ORIGIN of a board wider than 512 (BV_VIEW_DIM): without it the window moved and the ground tiles stayed those of the first window (no road under the car). 131071 and 8191 are distinct primes, so two origins never share a term */ sc.zoff = g_mk.zoff; sc.rock = g_mk.rock;
            if (g_mk.globe) {
                /* Same camera as every other desk. cam.* is not written. The pole is one cell under the cursor, so the usual third-person eye is a few units over the grass. */
                float cx = (g_mk.w - 1) * 0.5f - (float)vox, cz = (g_mk.h - 1) * 0.5f - (float)voy, R = 92.f;
                float top = g_xelector_present ? (float)g_xelector_z - 1.f : 0.f;
                sc.globe = 1; sc.globe_c[0] = cx; sc.globe_c[1] = top - R; sc.globe_c[2] = cz; sc.globe_c[3] = R;
                g_pick_globe = 1; g_pick_gc[0] = cx; g_pick_gc[1] = top - R; g_pick_gc[2] = cz; g_pick_gc[3] = R;
                sc.gpal_on = g_mk.gpal_on; memcpy(sc.gpal, g_mk.gpal, sizeof sc.gpal);
            }
            sc.atlas = g_mk.atlas; sc.atlas_w = g_mk.aw; sc.atlas_h = g_mk.ah; sc.atlas_cols = g_mk.cols; sc.tile_px = g_mk.tile_px;
            sc.cells = (cropped || card_furn || g_bspr_any) ? view_cells : g_mk.cells;
            sc.cells_w = vww; sc.cells_h = vwh; sc.under = g_mk.under_any ? view_under : NULL;      /* the under-run tile slots of this view (BvGpuScene.under) */
            sc.para = g_mk.para; sc.para_w = g_mk.para_w; sc.para_h = g_mk.para_h;
            sc.para_loop_x = g_mk.para_lx; sc.para_loop_y = g_mk.para_ly; sc.para_ver = g_mk.para_ver;
            sc.light_amb_on = g_mk.light_amb_on; sc.light_amb = g_mk.light_amb; sc.light_n = g_mk.light_n;      /* a desk's own lights (lights.pdl); world cell = column + 0.5, floor level + 1 + z, row + 0.5 */
            for (int li = 0; li < g_mk.light_n; li++) { const float *L = g_mk.light[li]; sc.light_pos[li][0] = L[0] + 0.5f; sc.light_pos[li][1] = (float)g_mk.zoff + 1.0f + L[2]; sc.light_pos[li][2] = L[1] + 0.5f; sc.light_pos[li][3] = L[3];
                sc.light_col[li][0] = L[4]; sc.light_col[li][1] = L[5]; sc.light_col[li][2] = L[6]; sc.light_col[li][3] = L[7]; }
            /* TRUE GEOMETRY (G4, BOOK 16.game ENGINE-GEOMETRY-LAYER-SCOPE...): the desk's geom3d.txt shapes in world space (X = x - vox, Z = y - voy, Y = zoff + 1 + height); drawn by the GPU path only (the CPU loop does not draw them) */
            {   /* every shape is spun and placed into world space each frame (a page may hold up to BV_PAGE_MAX_GEO); the GPU takes at most BV_GPU_MAX_GEO of them: when there are more, the NEAREST to the eye
                 * (centre distance minus the shape's own extent) are kept, so a city streams by distance and the rest is COUNTED in gpu_geo_dropped, never lost silently (2026-12-14) */
                static BvGpuGeo gpl[BV_PAGE_MAX_GEO]; static BvPOrd gor[BV_PAGE_MAX_GEO]; struct timespec gt; clock_gettime(CLOCK_MONOTONIC, &gt); BV_ANIM_TS(gt); double tnow = (double)gt.tv_sec + gt.tv_nsec * 1e-9;
                {   /* GEOMETRY RELOAD (2026-12-21): geom3d.marker grows when the page geometry was rewritten (piece_project_op after a scale button); reload then, never every frame */
                    char mp[4600];
                    struct stat mst;
                    snprintf(mp, sizeof mp, "%s/geom3d.marker", g_geo_dir);
                    long msz = g_geo_dir[0] && stat(mp, &mst) == 0 ? (long)mst.st_size : -1;
                    if (g_geo_mark == -2) {
                        g_geo_mark = msz;
                    } else if (msz != g_geo_mark) {
                        char gp2[4600];
                        snprintf(gp2, sizeof gp2, "%s/geom3d.txt", g_geo_dir);
                        g_geo_n = bvg_load(gp2, g_geo, BV_PAGE_MAX_GEO);
                        g_geo_mark = msz;
                    }
                }
                for (int gi = 0; gi < g_geo_n; gi++) { bvg_spin(&g_geo[gi], tnow, &gpl[gi]); bvg_place(&gpl[gi], vox, voy, g_mk.zoff); }
                /* GLOBE SHAPE GROUPS (2026-12-21, owner: Mothra base placed on the Earth, "do it proper"): a group authored upright around an ANCHOR cell (geom3d.txt ANCHOR row) is lifted so its lowest point sits on the ball under that cell and turned to stand along the ball normal, the way the events block above does for pieces. The shader turns the ray about the pivot (u_gup / u_gpv). Shapes without an anchor, and pages that are not a globe, are untouched (geo_nframe 0). */
                sc.geo_nframe = 0;
                if (sc.globe && bvg_nanc > 0) {
                    float Gcx = sc.globe_c[0], Gcy = sc.globe_c[1], Gcz = sc.globe_c[2], GR = sc.globe_c[3];
                    for (int fr = 0; fr < bvg_nanc; fr++) {
                        float ax = bvg_anc[fr][0] + 0.5f - (float)vox, az = bvg_anc[fr][1] + 0.5f - (float)voy;
                        float gcx = Gcx, gcy = Gcy, gcz = Gcz, gR = GR; int onball = 0;
                        float ex = ax - gcx, ez = az - gcz, d2 = ex * ex + ez * ez;
                        if (d2 >= gR * gR) {      /* S2 (2026-12-21, D255 option 6): not on the Earth: use the BALL (a SEG with both ends equal, no frame, radius >= 5) that holds the anchor cell, so every body copy is lifted onto its ball and turned to its surface like a group on the Earth */
                            int found = 0;
                            for (int bi = 0; bi < g_geo_n; bi++) {
                                const BvGpuGeo *q = &gpl[bi];
                                if (q->kind != 2 || q->frame1 != 0 || q->rad < 5.f) continue;
                                if (fabsf(q->a[0] - q->b[0]) > 1e-3f || fabsf(q->a[2] - q->b[2]) > 1e-3f) continue;
                                float bx = ax - q->a[0], bz = az - q->a[2];
                                if (bx * bx + bz * bz < q->rad * q->rad) { gcx = q->a[0]; gcy = q->a[1]; gcz = q->a[2]; gR = q->rad; found = 1; break; }
                            }
                            if (!found) continue;
                            ex = ax - gcx; ez = az - gcz; d2 = ex * ex + ez * ez; onball = 1;
                        }
                        /* the ball is not smooth: the shader raises a land cell above sea level (tile 7 mountain 9, 4 snow 6, 5 forest 4.5, 2 grass 3.2, 3 sand 1.4; bv_raymarch.frag). Lift the group by the height of the cell under its pivot, or a base on a land cell sits buried inside the land (measured 2026-12-21: invisible at scale 0.15, visible at 1.0). */
                        float bh = 0.f;
                        {
                            int tcx = (int)floorf(ax + 0.5f), tcy = (int)floorf(az + 0.5f);
                            if (g_mk.cells && tcx >= 0 && tcy >= 0 && tcx < g_mk.w && tcy < g_mk.h) {
                                unsigned tl = g_mk.cells[((size_t)tcy * g_mk.w + tcx) * 2];
                                bh = tl == 7 ? 9.f : tl == 4 ? 6.f : tl == 5 ? 4.5f : tl == 2 ? 3.2f : tl == 3 ? 1.4f : 0.f;
                                if (g_mk.gpal_on) bh = g_mk.gpal[tl < 8 ? tl : 7][3];
                            }
                        }
                        if (onball) bh = 0.f;      /* a ball has no land heights */
                        float gRb = gR + bh;
                        if (d2 >= gRb * gRb) continue;
                        float ny = sqrtf(gRb * gRb - d2), il = 1.f / gRb, base = 1e9f;
                        for (int gi = 0; gi < g_geo_n; gi++) {
                            const BvGpuGeo *q = &gpl[gi];
                            if (q->frame1 != fr + 1) continue;
                            float lo = q->kind == 2 ? ((q->a[1] < q->b[1] ? q->a[1] : q->b[1]) - q->rad) : q->y0;
                            if (lo < base) base = lo;
                        }
                        if (base > 1e8f) continue;
                        float top = gcy + ny + (onball ? 0.0002f : 0.05f) + bvg_anca[fr], dy = top - base;   /* + the ANCHOR altitude (2026-12-21) */
                        for (int gi = 0; gi < g_geo_n; gi++) {
                            BvGpuGeo *q = &gpl[gi];
                            if (q->frame1 != fr + 1) continue;
                            if (q->kind == 2) { q->a[1] += dy; q->b[1] += dy; } else { q->y0 += dy; q->y1 += dy; }
                        }
                        sc.geo_up[fr][0] = ex * il; sc.geo_up[fr][1] = ny * il; sc.geo_up[fr][2] = ez * il;
                        sc.geo_pv[fr][0] = ax; sc.geo_pv[fr][1] = top; sc.geo_pv[fr][2] = az;
                    }
                    sc.geo_nframe = bvg_nanc;
                }
                /* FOG CULL (2026-12-14, owner: "widen the per-frame limit"): the shader loops over EVERY shape for EVERY pixel, so a big town costs per shape (measured: one town frame 1.2 s at 256 shapes, 1.9 s at 994). A shape wholly beyond fog_end is sky colour anyway, so with fog on and a page of more than 48 shapes the far ones are not sent at all (they are NOT counted as dropped: nothing is lost). */
                int fogcull = (fog_end > fog_start && g_geo_n > 48 && sc.geo_nframe == 0);   /* 2026-12-21: never for globe shape groups (ANCHOR pieces): a close camera over a planet piece sits beyond fog_end of every shape and culled the whole base once the page passed 48 shapes (53, base + ISS: gpu_geo_culled=53) */
                if (g_geo_n <= BV_GPU_MAX_GEO && !fogcull) { memcpy(sc.geo, gpl, (size_t)g_geo_n * sizeof gpl[0]); sc.geo_n = g_geo_n; g_geo_culled = 0; }
                else {
                    int gkept = 0; g_geo_culled = 0;
                    /* SHAPE SELECTION AROUND THE EXACT EYE (2026-12-21, found by a button test): the selector cell tops out at 255, so a planet at x 620 to 1400 (Andromeda) left the camera base at 258 and the nearest-2048 pick dropped every shape of that frontier (black frame at the right eye). With cam_eye_x/y/z set, pick by distance to THAT eye. */
                    float se[3] = { sc.eye[0], sc.eye[1], sc.eye[2] };
                    { double sx = read_kv_double(state_path, "cam_eye_x", -1e30), sy = read_kv_double(state_path, "cam_eye_y", -1e30), sz = read_kv_double(state_path, "cam_eye_z", -1e30); if (sx > -1e29 && sy > -1e29 && sz > -1e29) { se[0] = (float)sx; se[1] = (float)sy; se[2] = (float)sz; } }
                    for (int gi = 0; gi < g_geo_n; gi++) {
                        const BvGpuGeo *q = &gpl[gi]; float mx, my, mz, ext;
                        if (q->kind == 0) { mx = mz = 0; for (int k = 0; k < q->n; k++) { mx += q->vx[k]; mz += q->vz[k]; } mx /= (float)q->n; mz /= (float)q->n; ext = 0; for (int k = 0; k < q->n; k++) { float ex = q->vx[k] - mx, ez = q->vz[k] - mz, e = sqrtf(ex * ex + ez * ez); if (e > ext) ext = e; } ext += (q->y1 - q->y0) * 0.5f; my = (q->y0 + q->y1) * 0.5f; }
                        else if (q->kind == 1) { mx = q->a[0]; mz = q->a[2]; my = (q->y0 + q->y1) * 0.5f; ext = q->rad + (q->y1 - q->y0) * 0.5f; }
                        else { mx = (q->a[0] + q->b[0]) * 0.5f; my = (q->a[1] + q->b[1]) * 0.5f; mz = (q->a[2] + q->b[2]) * 0.5f; float ex = q->b[0] - q->a[0], ey = q->b[1] - q->a[1], ez = q->b[2] - q->a[2]; ext = 0.5f * sqrtf(ex * ex + ey * ey + ez * ez) + q->rad; }
                        float dx = mx - se[0], dy = my - se[1], dz = mz - se[2], dd = sqrtf(dx * dx + dy * dy + dz * dz) - ext; if (dd < 0) dd = 0;
                        if (fogcull && dd > (float)fog_end) { g_geo_culled++; continue; }
                        gor[gkept].d = dd; gor[gkept].i = gi; gkept++;
                    }
                    qsort(gor, (size_t)gkept, sizeof gor[0], bvp_ord_cmp);
                    int gtake = gkept > BV_GPU_MAX_GEO ? BV_GPU_MAX_GEO : gkept;
                    for (int k = 0; k < gtake; k++) sc.geo[k] = gpl[gor[k].i];
                    sc.geo_n = gtake;
                }
                g_geo_dropped = g_geo_n - g_geo_culled - sc.geo_n;
                { static int warned = -1; if (g_geo_dropped != warned) { warned = g_geo_dropped; if (g_geo_dropped > 0) fprintf(stderr, "geometry: page holds %d shapes, the GPU takes the %d nearest per frame, %d not drawn this frame (gpu_geo_dropped)\n", g_geo_n, BV_GPU_MAX_GEO, g_geo_dropped); } }
            }
            /* GROUP DIAGNOSTIC (2026-12-21, the anchored-Moon slab): for every ANCHOR group, the bounding box of its PLACED shapes and its largest extent, written to scene_report as scene_fgrp_<n>. A degenerate or giant shape in a group shows here without a shader change. */
            { g_dbg_big[0] = 0; size_t go = 0;
              for (int fr = 0; fr < sc.geo_nframe && fr < 48 && go + 260 < sizeof g_dbg_big; fr++) {
                int cnt = 0, mk = -1, mkind = -1; float bx0 = 1e30f, bx1 = -1e30f, by0 = 1e30f, by1 = -1e30f, bz0 = 1e30f, bz1 = -1e30f, mr = 0, me = 0;
                for (int gi = 0; gi < sc.geo_n; gi++) { const BvGpuGeo *q = &sc.geo[gi]; if (q->frame1 != fr + 1) continue; cnt++;
                    float x, y, z, r = 0, ex = 0;
                    if (q->kind == 0) { x = q->vx[0]; z = q->vz[0]; y = q->y0; ex = q->y1 - q->y0; for (int k = 0; k < q->n; k++) { float dx = fabsf(q->vx[k] - x), dz = fabsf(q->vz[k] - z); if (dx > ex) ex = dx; if (dz > ex) ex = dz; } }
                    else if (q->kind == 1) { x = q->a[0]; y = (q->y0 + q->y1) * 0.5f; z = q->a[2]; r = q->rad; ex = r; }
                    else { x = (q->a[0] + q->b[0]) * 0.5f; y = (q->a[1] + q->b[1]) * 0.5f; z = (q->a[2] + q->b[2]) * 0.5f; r = q->rad; float ex1 = q->b[0] - q->a[0], ey1 = q->b[1] - q->a[1], ez1 = q->b[2] - q->a[2]; ex = 0.5f * sqrtf(ex1 * ex1 + ey1 * ey1 + ez1 * ez1) + r; }
                    if (x < bx0) bx0 = x; if (x > bx1) bx1 = x; if (y < by0) by0 = y; if (y > by1) by1 = y; if (z < bz0) bz0 = z; if (z > bz1) bz1 = z; if (r > mr) mr = r; if (ex > me) { me = ex; mk = gi; mkind = q->kind; } }
                if (cnt) go += (size_t)snprintf(g_dbg_big + go, sizeof g_dbg_big - go, "scene_fgrp_%d=n %d bbox x %.3f..%.3f y %.3f..%.3f z %.3f..%.3f maxrad %.4f maxext %.4f (shape %d kind %d)\n", fr, cnt, bx0, bx1, by0, by1, bz0, bz1, mr, me, mk, mkind); } }
            /* PARTICLES (2026-12-14, bv_particles.inc): the desk's emitters evaluated at the engine clock (nothing stored), cell space -> world like a shape (X = x - vox, Z = y - voy, Y = zoff + 1 + z), the nearest
             * BV_GPU_MAX_PART kept, drawn far to near by the shader as soft spheres. Looks only. */
            if (g_part_n > 0) {
                static BvPart pb[512]; static BvPOrd po[512]; struct timespec pt; clock_gettime(CLOCK_MONOTONIC, &pt); BV_ANIM_TS(pt);
                static int toff_done = 0; static double toff = 0; if (!toff_done) { char ac[PATH_BUF]; snprintf(ac, sizeof ac, "%s/pieces/system/arrow_config.txt", focused_project_root); toff = (double)read_kv_int(ac, "particle_t_ms", 0); toff_done = 1; fprintf(stderr, "particles: %d emitters, clock offset %.0f ms (arrow_config particle_t_ms at %s)\n", g_part_n, toff, ac); }   /* particle_t_ms (arrow_config, default 0): starts the particle clock that many ms in; a PHOTO knob (scene_shot cfg:particle_t_ms=3000 shows the plume at 3 s), read once */
                int pn = bvp_eval(&g_part, ((double)pt.tv_sec + pt.tv_nsec * 1e-9) * 1000.0 - g_part_t0 + toff, pb, 512);
                for (int pi = 0; pi < pn; pi++) { float wx = (float)(pb[pi].x - vox), wy = (float)(g_mk.zoff + 1 + pb[pi].z), wz = (float)(pb[pi].y - voy); float dx = wx - sc.eye[0], dy = wy - sc.eye[1], dz = wz - sc.eye[2]; po[pi].d = dx * dx + dy * dy + dz * dz; po[pi].i = pi; }
                qsort(po, (size_t)pn, sizeof po[0], bvp_ord_cmp);
                int keep = pn < BV_GPU_MAX_PART ? pn : BV_GPU_MAX_PART;
                for (int s = 0; s < keep; s++) { const BvPart *q = &pb[po[keep - 1 - s].i]; int o = sc.part_n++;   /* far to near */
                    sc.part_p[o][0] = (float)(q->x - vox); sc.part_p[o][1] = (float)(g_mk.zoff + 1 + q->z); sc.part_p[o][2] = (float)(q->y - voy); sc.part_p[o][3] = (float)(q->size < 0.02 ? 0.02 : q->size);
                    sc.part_c[o][0] = q->rgb[0]; sc.part_c[o][1] = q->rgb[1]; sc.part_c[o][2] = q->rgb[2]; sc.part_c[o][3] = (float)(q->alpha < 0 ? 0 : q->alpha > 1 ? 1 : q->alpha); }
            }
        }
        double ll = lighting_enabled ? game_light_level_sky : 1.0;
        if (ll < 0.15) ll = 0.15;
        sc.light_level = (float)ll;
        sc.fog_start = (float)fog_start; sc.fog_end = (float)fog_end;
        if (sc.globe) { sc.fog_start = 40.f; sc.fog_end = 220.f; }   /* the house fog is sized for a flat island; a short end paints the limb as sky */
        /* pieces/system/view.pdl see_through=1: no sky, no parallax.
         * Missed pixels are alpha 0. 0 brings the sky back. Read every
         * frame so editing the file does not need a rebuild. */
        {
            char vp[PATH_BUF];
            snprintf(vp, sizeof(vp), "%s/pieces/system/view.pdl", focused_project_root);
            sc.see_through = read_kv_int(vp, "see_through", 0);
        }
        { unsigned char *cp = FB(g_fw/2, g_fh/2);   /* clear_sky already ran */
          sc.sky[0]=cp[0]/255.0f; sc.sky[1]=cp[1]/255.0f; sc.sky[2]=cp[2]/255.0f;
          sc.space = g_mk.space; if (sc.globe || sc.space) { sc.sky[0] = 0.012f; sc.sky[1] = 0.015f; sc.sky[2] = 0.032f; } }
        /* boxes: xelector, sun, moon, entities, hero, world phymoji.
         * world (X,Y,Z) = (grid_x, grid_z, grid_y) - see bv_render_3d
         * CPU box tests. */
        #define ADDBOX(x0,y0,z0,x1,y1,z1,cr,cg,cb,slit) do { \
            if (sc.box_n < BV_GPU_MAX_BOX) { BvGpuBox *B=&sc.box[sc.box_n++]; \
              B->min_x=(float)(x0); B->min_y=(float)(y0); B->min_z=(float)(z0); \
              B->max_x=(float)(x1); B->max_y=(float)(y1); B->max_z=(float)(z1); \
              B->r=(float)(cr)/255.0f; B->g=(float)(cg)/255.0f; B->b=(float)(cb)/255.0f; \
              B->self_lit=(slit); B->model=-1; B->wire=0; } } while (0)
        #define ADDWIRE(x0,y0,z0,x1,y1,z1,cr,cg,cb) do { \
            ADDBOX(x0,y0,z0,x1,y1,z1,cr,cg,cb,1); \
            if (sc.box_n > 0) sc.box[sc.box_n-1].wire = 1; } while (0)
        #define ADDWIRE_THIN(x0,y0,z0,x1,y1,z1,cr,cg,cb) do { \
            ADDBOX(x0,y0,z0,x1,y1,z1,cr,cg,cb,1); \
            if (sc.box_n > 0) sc.box[sc.box_n-1].wire = 2; } while (0)
        BvrStyle rstyle;
        bvr_style(focused_project_root, &rstyle);   /* external move_range_style.pdl */
        sc.wire_edge = rstyle.placer_edge; sc.wire_thin = rstyle.range_edge;
        if (sun_body.present)
            ADDBOX(sun_body.x-2.0, sun_body.y-2.0, sun_body.z-2.0,
                   sun_body.x+2.0, sun_body.y+2.0, sun_body.z+2.0, 255,220,120, 1);
        if (moon_body.present)
            ADDBOX(moon_body.x-1.2, moon_body.y-1.2, moon_body.z-1.2,
                   moon_body.x+1.2, moon_body.y+1.2, moon_body.z+1.2, 210,210,225, 1);
        /* Maker (TSOTS-style painted) maps: the selector, the hero and the map events must be the SAME box - same 0.7 footprint, standing on the floor top (1.0) up to the sprite's 2.6 -
         * not a 0.7 cube floating at the pc-hq z level (owner 2026-10-10: "xelector and other cube should be same size and on same level as sprite"). */
        if (g_xelector_present && camera_mode != 1) {
            if (sc.maker) {
                /* z / x move the selector in levels: the floor (board_manifest floor_z + 1) is where it stands, each level down goes into the hung rock (the grid is lifted by zoff, so that is room for zoff levels) */
                double mdz = (double)g_xelector_z;      /* already relative to the floor (see maker_ground above) and clamped to the hung depth */
                double xey = g_xelector_y;
                double xgl = 0;   /* GLOBE page (2026-12-21, owner: "I do not see the click or the hover target"): the cursor box was drawn at the flat board height, about 11 levels above the ball at a cell 40 cells from the pole, out of sight. Drop it by the curvature at its cell: 0 on the pole cell, the sphere follows from there. */
                if (sc.globe) { double gdx = g_xelector_x - sc.globe_c[0], gdz = g_xelector_y - sc.globe_c[2], gq = (double)sc.globe_c[3] * sc.globe_c[3] - gdx * gdx - gdz * gdz; if (gq > 0) xgl = sqrt(gq) - sc.globe_c[3]; }
                if (g_mk.side) { int dep = 0; mdz += mk_side_lift(g_xelector_x, g_xelector_y, &dep); xey = dep; }
                char xlv[PATH_BUF]; snprintf(xlv, sizeof(xlv), "%s/pieces/system/view.pdl", focused_project_root); XelLook xl3 = xel_look_3d(xlv);      /* bolder while free, lighter while controlling (xelector_look.c) */
                if (xel_look_controlling(g_xelector_possessed_id)) ADDWIRE(g_xelector_x+0.02, 1.0+mdz+xgl, xey+0.02, g_xelector_x+0.98, 1.05+mdz+xgl, xey+0.98, xl3.r, xl3.g, xl3.b);      /* controlling someone: only a flat ring round their FEET, in the control colour (owner 2026-11-26: "just the bottom, xelecting yellow highlighting their feet") */
                else ADDWIRE(g_xelector_x+0.15, 1.0+mdz+xgl, xey+0.15, g_xelector_x+0.85, 2.6+mdz+xgl, xey+0.85, xl3.r, xl3.g, xl3.b);
            }      /* event voxels, orange, while In: is off (see MakerAtlas.hot_n); the same lifted box space as the selector above */
            if (sc.maker && g_mk.hot_n > 0) {
                char gp[PATH_BUF]; snprintf(gp, sizeof(gp), "%s/pieces/display/active_gui_is_typing.txt", project_root);
                if (!bv_in_on(gp)) for (int hi = 0; hi < g_mk.hot_n; hi++) {
                    const float *H = g_mk.hot[hi];
                    ADDWIRE(H[0] - 0.03, 1.0 + H[2] - 0.03, H[1] - 0.03, H[0] + 1.03, 2.6 + H[2], H[1] + 1.03, 255,140,0); }      /* a hair OUTSIDE the cell and as tall as a sprite box (2.6, like the selector): an event voxel that is a solid block (the console) hides an outline drawn inside it or only as high as itself */
            }      /* the same box as a sprite, as an outline so the selected sprite inside it stays visible */
            else ADDBOX(g_xelector_x+0.15, g_xelector_z+0.15, g_xelector_y+0.15,
                   g_xelector_x+0.85, g_xelector_z+0.85, g_xelector_y+0.85, 60,220,220, 0);
        }
        /* The cyan click marker is not drawn on painted (maker) maps: it did not follow the click there (owner 2026-10-11: "it doesn't work, prove it works or get rid of it") and the green xelector box is the one cursor. Other boards keep it. */
        if (g_ray_hit && !sc.maker)
            ADDWIRE(g_ray_x + 0.04, g_ray_z + 0.04, g_ray_y + 0.04,
                    g_ray_x + 0.96, g_ray_z + 0.96, g_ray_y + 0.96, 40, 220, 255);
        /* Green selector. Arrows move it while armed. Escape clears it. */
        {
            char pp[PATH_BUF];
            snprintf(pp, sizeof(pp), "%s/pieces/display/placer.txt", project_root);
            { BvRange rg; if (bvr_load(focused_project_root, &rg)) bvr_arm_placer(pp, focused_project_root); }
            if (read_kv_int(pp, "armed", 0)) {
                int sx = read_kv_int(pp, "x", 0);
                int sy = read_kv_int(pp, "y", 0);
                int sz = read_kv_int(pp, "z", 0);
                ADDWIRE(sx + 0.06, sz + 0.06, sy + 0.06,
                        sx + 0.94, sz + 0.94, sy + 0.94,
                        rstyle.placer_rgb[0], rstyle.placer_rgb[1], rstyle.placer_rgb[2]);
            }
        }
        for (int i=0; i<g_entity_count; i++)
            ADDBOX(g_entities[i].pos_x+0.25, 0.0, g_entities[i].pos_y+0.25,
                   g_entities[i].pos_x+0.75, 1.0, g_entities[i].pos_y+0.75,
                   g_entities[i].r, g_entities[i].g, g_entities[i].b, 0);
        /* --- phymoji models: dense local voxel grids the shader
         * raymarches inside each entity's world box (shaped hero /
         * trees / chicken instead of flat boxes). ports the CPU
         * test_phymoji_hit world->local mapping: local (lx,ly,lz) <-
         * scaled world (X, Y=height, Z). --- */
        #define GPU_ADD_MODEL(VOX,CNT,MLX,MLY,MLZ) ({ int _m=-1; \
            if ((CNT) > 0 && sc.model_n < BV_MODEL_SOFT) { \
                _m = sc.model_n++; \
                memset(sc.model_vox[_m], 0, sizeof(sc.model_vox[_m])); \
                int _dx=(MLX)+1, _dy=(MLY)+1, _dz=(MLZ)+1; \
                if (_dx>BV_GPU_MDL_DIM)_dx=BV_GPU_MDL_DIM; if (_dy>BV_GPU_MDL_DIM)_dy=BV_GPU_MDL_DIM; \
                if (_dz>BV_GPU_MDL_DEPTH)_dz=BV_GPU_MDL_DEPTH; \
                sc.model_dim[_m][0]=_dx; sc.model_dim[_m][1]=_dy; sc.model_dim[_m][2]=_dz; \
                for (int _i=0; _i<(CNT); _i++) { \
                    int _x=(VOX)[_i].lx, _y=(VOX)[_i].ly, _z=(VOX)[_i].lz; \
                    if (_x<0||_x>=_dx||_y<0||_y>=_dy||_z<0||_z>=_dz) continue; \
                    int _o=((_z*BV_GPU_MDL_DIM + _y)*BV_GPU_MDL_DIM + _x)*4; \
                    sc.model_vox[_m][_o+0]=(VOX)[_i].r; sc.model_vox[_m][_o+1]=(VOX)[_i].g; \
                    sc.model_vox[_m][_o+2]=(VOX)[_i].b; sc.model_vox[_m][_o+3]=255; } \
            } _m; })

        { char lbp[PATH_BUF]; snprintf(lbp, sizeof(lbp), "%s/pieces/system/limit_box.txt", focused_project_root); FILE *lf = host_fopen(lbp, "r");      /* debug: the limit of the map as one wireframe box, `x0 y0 z0 x1 y1 z1` in world cells (written by the skin, see rpg-space map_box) */
          if (lf) { float b[6]; if (fscanf(lf, "%f %f %f %f %f %f", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]) == 6) ADDWIRE(b[0], b[1], b[2], b[3], b[4], b[5], 200, 200, 210); fclose(lf); } }
        if (g_land_box_on) ADDWIRE(g_land_box[0], g_land_box[1], g_land_box[2], g_land_box[3], g_land_box[4], g_land_box[5], 235, 235, 255);      /* the land entity's cube (debug_land) */
        for (int vk = 0; vk < g_veh_cnt; vk++) {      /* vehicle pieces: one box each, a dense voxel model inside; world (X, Y = height, Z) = (grid x, up, grid y) */
            VehPiece *V = &g_veh[vk]; int vm = -1, tiled = 0;
            if (V->tn > 0 && V->tex_n > 0 && sc.ptex_n + V->tex_n <= BV_GPU_MAX_PTEX) {      /* a tile-faced piece: its cells carry tile numbers (offset to this frame's tile list) */
                static VehVox tmp[1024]; int base = sc.ptex_n; memcpy(sc.ptex[base], V->tex, (size_t)V->tex_n * 24 * 24 * 4);
                for (int q = 0; q < V->tn; q++) { tmp[q] = V->tvox[q]; tmp[q].r = (unsigned char)(tmp[q].r + base); tmp[q].g = (unsigned char)(tmp[q].g + base); }
                vm = GPU_ADD_MODEL(tmp, V->tn, V->tdim[0] - 1, V->tdim[1] - 1, V->tdim[2] - 1);
                if (vm >= 0) { tiled = 1; sc.ptex_n += V->tex_n; }
            }
            if (!tiled) vm = GPU_ADD_MODEL(V->vox, V->n, V->dim[0] - 1, V->dim[1] - 1, V->dim[2] - 1);
            ADDBOX(V->x, V->z, V->y, V->x + V->sx, V->z + V->sh, V->y + V->sy, 150, 150, 160, V->selflit);
            if (vm >= 0 && sc.box_n > 0) sc.box[sc.box_n - 1].model = vm + (tiled ? 256 : 0);
        }
        /* Map events. A 16x24 frame (written by tsots_events.py) is one
         * voxel slice. The shader stretches that slice through the box,
         * which is the same extrusion a phymoji model gets. No frame
         * file, or no free model slot: the old flat colour box. */
        if (sc.maker) {
            /* EXTRUDE | glyph | sprite. The cell stays flat. The picture in its wall slot
             * (else its floor slot) is extruded the same way a person frame is: each opaque
             * pixel is a column. A number in that column is still a solid slab. */
            /* event_draw=billboard is for table/stool sprites only. People stay columns. */
            char vp[PATH_BUF], mode[32];
            snprintf(vp, sizeof(vp), "%s/pieces/system/view.pdl", focused_project_root);
            read_kv_str(vp, "event_draw", mode, sizeof(mode));
            int card = strncmp(mode, "billboard", 9) == 0;
            /* Extrusion shows the sprite on the X/Y face (depth along Z).
             * The card keeps that face, and turns onto Z/Y when the camera looks along X. */
            int face_x = card && fabs(cam.forward.x) > fabs(cam.forward.z);
            if (g_mk.atlas && g_mk.glyph && g_mk.cells && g_mk.tile_px > 0 && g_mk.cols > 0) {
                int tp = g_mk.tile_px;
                int bslot_key[BSPR_MAX_SLOTS], bslot_model[BSPR_MAX_SLOTS], bslot_n = 0;      /* building pictures: one model per distinct tile, shared by every cell that shows it */
                for (int my = 0; my < g_mk.h && sc.model_n < BV_MODEL_SOFT - 6; my++)
                    for (int mx = 0; mx < g_mk.w && sc.model_n < BV_MODEL_SOFT - 6; mx++) {
                        unsigned char zg = (unsigned char)g_mk.glyph[my * g_mk.w + mx];
                        int furn = card && zg < 128 && g_mk.zh[zg] == 2;
                        int isb = BSPR(mx, my);
                        if (zg >= 128 || (!g_mk.draw[zg] && !furn && !isb)) continue;
                        unsigned short *cell = g_mk.cells + ((size_t)my * g_mk.w + mx) * 2;
                        int slot = cell[1] ? cell[1] : cell[0];
                        if (slot <= 0) continue;
                        if (isb) {
                            int hmb = -1, kb;
                            for (kb = 0; kb < bslot_n; kb++) if (bslot_key[kb] == slot) hmb = bslot_model[kb];
                            if (kb == bslot_n || hmb < 0) {
                                int bx = (slot % g_mk.cols) * tp, by = (slot / g_mk.cols) * tp;
                                static PhymojiVoxel bvox[16 * 24 * 8];
                                int bnv = 0, bcr = 160, bcg = 120, bcb = 70;
                                for (int py = 0; py < 16; py++)
                                    for (int px = 0; px < 16; px++) {
                                        int sx = bx + px * tp / 16, sy = by + py * tp / 16;
                                        if (sx < 0 || sy < 0 || sx >= g_mk.aw || sy >= g_mk.ah) continue;
                                        const unsigned char *bs = g_mk.atlas + ((size_t)sy * g_mk.aw + sx) * 4;
                                        if (bs[3] < 16) continue;
                                        bcr = bs[0]; bcg = bs[1]; bcb = bs[2];
                                        for (int z = 0; z < 8 && bnv < 16 * 24 * 8; z++) {
                                            bvox[bnv].lx = (unsigned char)px; bvox[bnv].ly = (unsigned char)(15 - py); bvox[bnv].lz = (unsigned char)z;
                                            bvox[bnv].r = bs[0]; bvox[bnv].g = bs[1]; bvox[bnv].b = bs[2]; bnv++;
                                        }
                                    }
                                hmb = (bnv > 0) ? GPU_ADD_MODEL(bvox, bnv, 15, 15, 7) : -1;
                                if (kb == bslot_n && bslot_n < BSPR_MAX_SLOTS) { bslot_key[bslot_n] = slot; bslot_model[bslot_n] = hmb; bslot_n++; }
                                (void)bcr; (void)bcg; (void)bcb;
                            }
                            if (hmb >= 0) {
                                int bh = g_mk.zh[zg];      /* one slab per level, each the tile picture 16 x 16 (the same repeat the cube stack had) */
                                for (int lvl = 0; lvl < bh; lvl++) {
                                    ADDBOX(mx + 0.0, 1.0 + lvl, my + 0.5 - g_bspr_thick / 200.0, mx + 1.0, 2.0 + lvl, my + 0.5 + g_bspr_thick / 200.0, 160, 120, 70, 0);
                                    if (sc.box_n > 0) sc.box[sc.box_n - 1].model = hmb;
                                }
                            }
                            continue;
                        }
                        int ox = (slot % g_mk.cols) * tp, oy = (slot / g_mk.cols) * tp;
                        PhymojiVoxel vox[16 * 24 * 8];
                        int nv = 0, cr = 160, cg = 120, cb = 70;
                        int depth = card ? 1 : 8;
                        for (int py = 0; py < 24; py++)
                            for (int px = 0; px < 16; px++) {
                                int sx = ox + px * tp / 16, sy = oy + py * tp / 24;
                                if (sx < 0 || sy < 0 || sx >= g_mk.aw || sy >= g_mk.ah) continue;
                                const unsigned char *s = g_mk.atlas + ((size_t)sy * g_mk.aw + sx) * 4;
                                if (s[3] < 16) continue;
                                cr = s[0]; cg = s[1]; cb = s[2];
                                for (int z = 0; z < depth && nv < 16 * 24 * 8; z++) {
                                    vox[nv].lx = (unsigned char)px;
                                    vox[nv].ly = (unsigned char)(23 - py);
                                    vox[nv].lz = (unsigned char)z;
                                    vox[nv].r = s[0]; vox[nv].g = s[1]; vox[nv].b = s[2];
                                    nv++;
                                }
                            }
                        int hm = (nv > 0) ? GPU_ADD_MODEL(vox, nv, 15, 23, depth - 1) : -1;
                        if (card) {
                            if (hm < 0) continue;
                            float x0, x1, z0, z1;
                            if (!face_x) {
                                x0 = mx + 0.10f; x1 = mx + 0.90f;
                                z0 = my + 0.48f; z1 = my + 0.52f;
                            } else {
                                x0 = mx + 0.48f; x1 = mx + 0.52f;
                                z0 = my + 0.10f; z1 = my + 0.90f;
                            }
                            ADDBOX(x0, 1.0, z0, x1, 1.9, z1, cr, cg, cb, 0);
                            if (sc.box_n > 0) sc.box[sc.box_n - 1].model = hm + (face_x ? 128 : 0);
                        } else {
                            ADDBOX(mx + 0.15, 1.0, my + 0.15, mx + 0.85, 1.9, my + 0.85, cr, cg, cb, 0);
                            if (hm >= 0 && sc.box_n > 0) sc.box[sc.box_n - 1].model = hm;
                        }
                    }
            }
            maker_read_events(g_mk.key); maker_read_parallax(g_mk.key); maker_read_lights(g_mk.key); maker_read_hotspots(g_mk.key);
            int budget = 80; g_rb_nk = 0; g_rb_seen = 0; g_rb_pre = sc.box_n;   /* D225: g_rb_* = the scene report (boxes per event kind, events looked at) */
            int used_model[96];
            char used_key[96][64];
            int used_n = 0;
            { int w = 0; for (int i = 0; i < g_mk.ev_n; i++) if (!strncmp(g_mk.ev[i].name, "machine:", 8) || !strncmp(g_mk.ev[i].name, "animal:", 7)) { if (i != w) { __typeof__(g_mk.ev[0]) t = g_mk.ev[i]; for (int j = i; j > w; j--) g_mk.ev[j] = g_mk.ev[j - 1]; g_mk.ev[w] = t; } w++; } }   /* D229: a MACHINE event is drawn FIRST (stable partition): the island is at the 128-box cap and the later events (trees, cracks) are the ones to drop, never the machine the player is looking at */
            /* SCENE BUDGET (2026-12-24, _shared-lib/box_cull.c, case box_cull). The scene holds BV_GPU_MAX_BOX boxes and the page itself already used g_rb_pre of them (78 on the huum island), so what is left must be SHARED by rule, not
             * by file order: the nearest scenery within BV_CULL_DIST cells is drawn, animals and trees competing on equal terms by distance, until the boxes left (cap - used - BV_CULL_RESERVE for people, the cursor and effects) run out.
             * Costs: an animal = the rows of its body in body_models.pdl, a tree = 3 boxes (crown radius 2 or more) else 2. Every other event kind costs 0 here and is drawn as before. Case box_cull has the hand values. */
            #define BV_CULL_DIST 30
            #define BV_CULL_RESERVE 24
            static unsigned char cull_drop[4096];
            { static BcItem bci[4096]; static int bck[4096]; int ne = g_mk.ev_n < 4096 ? g_mk.ev_n : 4096; const BmTable *bt = bv_body_table(); int room = BV_GPU_MAX_BOX - sc.box_n - BV_CULL_RESERVE;
              for (int i = 0; i < ne; i++) { char ak[24] = ""; int cost = 0;
                  if (!strncmp(g_mk.ev[i].name, "animal:", 7)) { sscanf(g_mk.ev[i].name + 7, "%23[a-z]", ak); cost = bm_count(bt, ak); }
                  else if (!strncmp(g_mk.ev[i].name, "tree:", 5)) { int tk = 0, tr = 0, th = 0; sscanf(g_mk.ev[i].name + 5, "%d:%d:%d", &tk, &tr, &th); cost = tr >= 2 ? 3 : 2; }
                  bci[i].x = g_mk.ev[i].x; bci[i].y = g_mk.ev[i].y; bci[i].cost = cost; bci[i].pinned = 0; }
              bc_select(bci, ne, (int)sc.eye[0], (int)sc.eye[2], BV_CULL_DIST, room > 0 ? room : 0, bck);
              for (int i = 0; i < ne; i++) cull_drop[i] = (bci[i].cost > 0 && !bck[i]); }
            int gl_b0[400], gl_n = 0;   /* box index where each event group starts (globe lift below; a `continue` inside the loop must not skip it) */
            for (int i = 0; i < g_mk.ev_n && budget > 0; i++, budget--) { int rb_b0 = sc.box_n; g_rb_seen = i + 1; if (i < 399) { gl_b0[i] = sc.box_n; gl_n = i + 1; }
                if (i < 4096 && cull_drop[i]) { budget++; continue; }   /* culled by the distance rule above: costs no boxes and no event budget */
                int hm = -1;
                char key[64];
                snprintf(key, sizeof(key), "%s_%d_%d_%d",
                         g_mk.ev[i].name, g_mk.ev[i].index, g_mk.ev[i].dir, g_mk.ev[i].pat);
                for (int k = 0; k < used_n; k++)
                    if (strcmp(used_key[k], key) == 0) hm = used_model[k];
                if (hm < 0 && used_n < 96 && sc.model_n < BV_MODEL_SOFT - 6) {
                    unsigned char frame[16 * 24 * 4];
                    char walk[4352], fp[4400];
                    int got = 0;
                    snprintf(walk, sizeof(walk), "%s", g_mk.key);
                    for (int up = 0; up < 16 && !got; up++) {
                        char *sl = strrchr(walk, '/');
                        if (!sl) break;
                        *sl = 0;
                        snprintf(fp, sizeof(fp),
                                 "%s/#.NNEST_ASSETS/tsots-characters/frames/%s.rgba",
                                 walk, key);
                        FILE *ff = fopen(fp, "rb");
                        if (!ff) continue;
                        got = fread(frame, 1, sizeof(frame), ff) == sizeof(frame);
                        fclose(ff);
                    }
                    if (!got) {
                        /* Brixel people have no RPG frame. shared/brixels/<name>-front.txt is the picture that must move with the event. A missing file leaves the flesh box. */
                        char bp[4400]; snprintf(bp, sizeof(bp), "%s", g_mk.key);
                        for (int up = 0; up < 16 && !got; up++) {
                            char *sl = strrchr(bp, '/'); if (!sl) break; *sl = 0;
                            char tp[4400]; snprintf(tp, sizeof(tp), "%s/shared/brixels/%s-front.txt", bp, g_mk.ev[i].name);
                            FILE *tf = fopen(tp, "r"); if (!tf) continue;
                            char rows[48][40]; int ny = 0; char ln[80];
                            while (ny < 48 && fgets(ln, sizeof ln, tf)) { if (ln[0] == '#' || ln[0] == '\n') continue; snprintf(rows[ny], 40, "%s", ln); ny++; }
                            fclose(tf);
                            if (ny < 20) continue;
                            for (int py = 0; py < 24; py++) for (int px = 0; px < 16; px++) {
                                int sy = py * ny / 24, sx = px * 32 / 16; char c = rows[sy][sx];
                                int r = 0, g = 0, b = 0, a = 255;
                                if (c == '.' || !c || c == '\n') a = 0;
                                else if (c == 'H' || c == 'K' || c == 'D') { r = 28; g = 22; b = 18; }
                                else if (c == 'h') { r = 62; g = 48; b = 36; }
                                else if (c == 'L') { r = 214; g = 176; b = 90; }
                                else if (c == 'S' || c == 'A') { r = 214; g = 166; b = 130; }
                                else if (c == 's') { r = 176; g = 124; b = 96; }
                                else if (c == 'W') { r = 236; g = 232; b = 220; }
                                else if (c == 'e' || c == 'B') { r = 24; g = 28; b = 34; }
                                else if (c == 'J') { r = 36; g = 48; b = 72; }
                                else if (c == 'G' || c == 'g') { r = 36; g = 96; b = 52; }
                                else if (c == 'R') { r = 160; g = 42; b = 44; }
                                else if (c == 'Y') { r = 210; g = 168; b = 40; }
                                else if (c == 'Z') { r = 110; g = 72; b = 40; }
                                else if (c == 'T' || c == 'C') { r = 214; g = 214; b = 208; }
                                else if (c == 'P' || c == 'p') { r = 42; g = 58; b = 86; }
                                else if (c == 'O' || c == 'o') { r = 24; g = 24; b = 26; }
                                else a = 0;
                                unsigned char *d = frame + (py * 16 + px) * 4; d[0] = (unsigned char)r; d[1] = (unsigned char)g; d[2] = (unsigned char)b; d[3] = (unsigned char)a;
                            }
                            got = 1;
                        }
                    }
                    if (got) {
                        /* People stay thick columns. Empty pixels are not written. */
                        PhymojiVoxel vox[16 * 24 * 8];
                        int nv = 0, round = round_pet(g_mk.key, g_mk.ev[i].name, g_mk.ev[i].index);
                        for (int py = 0; py < 24; py++)
                            for (int px = 0; px < 16; px++) {
                                const unsigned char *s = frame + ((py * 16 + px) * 4);
                                if (s[3] < 16) continue;
                                int zlim = strcmp(g_mk.ev[i].name, "door") == 0 ? 1 : 8;
                                int zlo = 0;
                                if (round) {      /* thickness follows the distance to the picture's edge */
                                    int d = 4;
                                    for (int dy = -3; dy <= 3; dy++) for (int dx = -3; dx <= 3; dx++) {
                                        int ax = px + dx, ay = py + dy, k = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
                                        if (k < d && (ax < 0 || ay < 0 || ax >= 16 || ay >= 24 || frame[(ay * 16 + ax) * 4 + 3] < 16)) d = k;
                                    }
                                    zlo = 4 - d; zlim = 4 + d;
                                }
                                for (int z = zlo; z < zlim && nv < 16 * 24 * 8; z++) {
                                    vox[nv].lx = (unsigned char)px;
                                    vox[nv].ly = (unsigned char)(23 - py);
                                    vox[nv].lz = (unsigned char)z;
                                    vox[nv].r = s[0]; vox[nv].g = s[1]; vox[nv].b = s[2];
                                    nv++;
                                }
                            }
                        if (nv > 0) {
                            hm = GPU_ADD_MODEL(vox, nv, 15, 23, 7);
                            if (hm >= 0) {
                                snprintf(used_key[used_n], sizeof(used_key[0]), "%s", key);
                                used_model[used_n++] = hm;
                            }
                        }
                    }
                }
                /* emoji view: whatever has a NAME row in emoji_view.pdl is that emoji, extruded: thick and upright (32 x 32) while the camera looks ahead, laid flat (16 x 16) when it looks steeply down (bird's eye, a free camera from above: upright it is a sliver) */
                const char *eh = g_emv ? emv_name(g_mk.ev[i].name) : NULL;
                int eflat = 0;
                if (eh && emv_pic(eh)) {
                    int flat = cam.forward.y < -0.85;
                    snprintf(key, sizeof(key), "emv:%.40s:%d", eh, flat);
                    hm = -1; for (int k = 0; k < used_n; k++) if (strcmp(used_key[k], key) == 0) hm = used_model[k];
                    if (hm < 0 && used_n < 96 && sc.model_n < BV_MODEL_SOFT - 6) {
                        static PhymojiVoxel vox[32 * 32 * 6]; static unsigned char fr[32 * 32 * 4]; int nv = 0, n = flat ? 16 : 32;
                        memset(fr, 0, sizeof fr);
                        emv_blit(fr, n, n, 0, 0, n, emv_pic(eh));
                        for (int py = 0; py < n; py++) for (int px = 0; px < n; px++) {
                            const unsigned char *s = fr + ((py * n + px) * 4);
                            if (s[3] < 96) continue;
                            for (int z = 0; z < (flat ? 2 : 6); z++) { vox[nv].lx = (unsigned char)px; vox[nv].ly = (unsigned char)(flat ? z : n - 1 - py); vox[nv].lz = (unsigned char)(flat ? py : z); vox[nv].r = s[0]; vox[nv].g = s[1]; vox[nv].b = s[2]; nv++; }
                        }
                        if (nv > 0) { hm = flat ? GPU_ADD_MODEL(vox, nv, 15, 1, 15) : GPU_ADD_MODEL(vox, nv, 31, 31, 5); if (hm >= 0) { snprintf(used_key[used_n], sizeof(used_key[0]), "%s", key); used_model[used_n++] = hm; } }
                    }
                    eflat = flat;
                } else eh = NULL;
                float top = (g_mk.ev[i].name[0] == '!') ? 1.9f : 2.6f;
                if (eh && hm >= 0) {
                    float elift = 0.f;
                    if (g_mk.evlift && g_mk.glyph && g_mk.ev[i].x >= 0 && g_mk.ev[i].y >= 0 && g_mk.ev[i].x < g_mk.w && g_mk.ev[i].y < g_mk.h) { int gh = g_mk.zh[(unsigned char)g_mk.glyph[g_mk.ev[i].y * g_mk.w + g_mk.ev[i].x]]; if (gh > 1) elift = (float)(gh - 1); }
                    if (eflat) ADDBOX(g_mk.ev[i].x + 0.02f, 1.0f + elift, g_mk.ev[i].y + 0.02f, g_mk.ev[i].x + 0.98f, 1.2f + elift, g_mk.ev[i].y + 0.98f, g_mk.ev[i].r, g_mk.ev[i].g, g_mk.ev[i].b, 0);
                    else ADDBOX(g_mk.ev[i].x + 0.0f, 1.0f + elift, g_mk.ev[i].y + 0.32f, g_mk.ev[i].x + 1.0f, 2.0f + elift, g_mk.ev[i].y + 0.68f, g_mk.ev[i].r, g_mk.ev[i].g, g_mk.ev[i].b, 0);
                } else if (!strcmp(g_mk.ev[i].name, "door")) {
                    /* The wall is 3 cubes. The door is the lower 2. The top cube is a window, not a third door cube. Both are 0.1 thick. */
                    ADDBOX(g_mk.ev[i].x + 0.08f, 3.05f, g_mk.ev[i].y + 0.45f,
                           g_mk.ev[i].x + 0.92f, 3.90f, g_mk.ev[i].y + 0.55f,
                           176, 214, 230, 0);
                    ADDBOX(g_mk.ev[i].x + 0.08f, 1.0f, g_mk.ev[i].y + 0.45f,
                           g_mk.ev[i].x + 0.92f, 2.95f, g_mk.ev[i].y + 0.55f,
                           g_mk.ev[i].r, g_mk.ev[i].g, g_mk.ev[i].b, 0);
                } else if ((!strcmp(g_mk.ev[i].name, "tracer") || !strcmp(g_mk.ev[i].name, "flash")) && g_mk.ev[i].has == 1 && g_mk.ev[i].index > 0) {
                    /* D268 (2026-12-22, owner: "show the bullet move", "I did not see a flash"): a STAMPED shot row. The writer puts the stamp of the shot (CLOCK_MONOTONIC ms mod 1e9, the swing
                     * standard) in field 7 (`index`); a tracer also carries its flight time in ms in field 8 (`dir`) and the travel sign in field 9 (`pat`: 1 = toward +x/+z, anything else = toward -x/-z).
                     * The row's box is the WHOLE PATH of the shot. A stamped flash is drawn only while its age is under 90 ms; a stamped tracer draws a bright 0.8-cell bolt whose head flies along the path in
                     * `dir` ms, and vanishes 120 ms after it arrives. The engine keeps no memory: the picture is a function of (now - stamp), so the film clock (D267) scrubs it. A row with stamp 0 is the old
                     * static box (branch below), unchanged. */
                    struct timespec bt; clock_gettime(CLOCK_MONOTONIC, &bt); BV_ANIM_TS(bt);
                    long long bnow = (long long)bt.tv_sec * 1000 + bt.tv_nsec / 1000000, bage = bv_va_age((long long)g_mk.ev[i].index, bnow);
                    float *b = g_mk.ev[i].box;
                    if (g_mk.ev[i].name[0] == 'f') {
                        if (bage < 90) ADDBOX(g_mk.ev[i].x + b[0], b[1], g_mk.ev[i].y + b[2], g_mk.ev[i].x + b[3], b[4], g_mk.ev[i].y + b[5], g_mk.ev[i].r, g_mk.ev[i].g, g_mk.ev[i].b, 0);
                    } else {
                        long long fl = g_mk.ev[i].dir > 0 ? g_mk.ev[i].dir : 150;
                        if (bage < fl + 120) {
                            float fr = bage >= fl ? 1.0f : (float)bage / (float)fl, tail = 0.8f * (float)BV_FX_BIG;
                            int alongx = (b[3] - b[0]) >= (b[5] - b[2]), pos = g_mk.ev[i].pat == 1;
                            float s0 = alongx ? b[0] : b[2], s1 = alongx ? b[3] : b[5], head = pos ? s0 + (s1 - s0) * fr : s1 - (s1 - s0) * fr, other = pos ? head - tail : head + tail;
                            if (pos && other < s0) other = s0; if (!pos && other > s1) other = s1;
                            float lo = head < other ? head : other, hi = head < other ? other : head;
                            if (alongx) ADDBOX(g_mk.ev[i].x + lo, b[1], g_mk.ev[i].y + b[2], g_mk.ev[i].x + hi, b[4], g_mk.ev[i].y + b[5], g_mk.ev[i].r, g_mk.ev[i].g, g_mk.ev[i].b, 0);
                            else ADDBOX(g_mk.ev[i].x + b[0], b[1], g_mk.ev[i].y + lo, g_mk.ev[i].x + b[3], b[4], g_mk.ev[i].y + hi, g_mk.ev[i].r, g_mk.ev[i].g, g_mk.ev[i].b, 0);
                        }
                    }
                } else if ((!strcmp(g_mk.ev[i].name, "pool") || !strcmp(g_mk.ev[i].name, "tracer") || !strcmp(g_mk.ev[i].name, "flash") || !strcmp(g_mk.ev[i].name, "blood")) && g_mk.ev[i].has == 1) {   /* 2026-12-09: the Doom BLOOD MARK is a small box from its six numbers like pool and flash; without this it fell into the generic branch and drew a full-cell block (found by the photos) */
                    /* 2026-12-01 (Doom hangar): a 15-field row named pool (a blood pool on the floor), tracer (the last shot) or flash (the muzzle
                     * flash, one action) is drawn as ITS OWN box, offset from the row's cell by the six floats (x0 y0 z0 x1 y1 z1), not as the full cell block. */
                    float *b = g_mk.ev[i].box;
                    ADDBOX(g_mk.ev[i].x + b[0], b[1], g_mk.ev[i].y + b[2],
                           g_mk.ev[i].x + b[3], b[4], g_mk.ev[i].y + b[5],
                           g_mk.ev[i].r, g_mk.ev[i].g, g_mk.ev[i].b, 0);
                } else if (!strcmp(g_mk.ev[i].name, "window") && g_mk.ev[i].has == 1) {
                    /* Box is the cell corner plus the FACE row. dir is only which way it looks out. The wall cubes stay. */
                    float *b = g_mk.ev[i].box;
                    ADDBOX(g_mk.ev[i].x + b[0], b[1], g_mk.ev[i].y + b[2],
                           g_mk.ev[i].x + b[3], b[4], g_mk.ev[i].y + b[5],
                           g_mk.ev[i].r, g_mk.ev[i].g, g_mk.ev[i].b, 0);
                } else if (!strcmp(g_mk.ev[i].name, "roof")) {
                    /* A 0.1 cap on the wall top, one sheet per cell. Not a second voxel stacked on the door. */
                    ADDBOX(g_mk.ev[i].x, 4.0, g_mk.ev[i].y,
                           g_mk.ev[i].x + 1.0f, 4.10f, g_mk.ev[i].y + 1.0f,
                           g_mk.ev[i].r, g_mk.ev[i].g, g_mk.ev[i].b, 0);
                } else if (!strncmp(g_mk.ev[i].name, "hurt:", 5) || !strncmp(g_mk.ev[i].name, "walk:", 5) || !strncmp(g_mk.ev[i].name, "atk:", 4) || !strncmp(g_mk.ev[i].name, "dead:", 5)) {
                    /* 2026-12-01 (Doom hit flash): a hurt:<id> row has NO geometry of its own; the rig branch of the rig row on the same cell
                     * reads it and draws that rig red for this action (see the rig branch below). D259: walk:<id> and atk:<id> are the same kind of row (the cue to
                     * restart the baked walk or attack clip) and draw nothing either. */
                } else {
                float lift = (g_mk.ev[i].has == 2) ? g_mk.ev[i].box[1] : 0.f;
                if (g_mk.evlift && g_mk.glyph && g_mk.ev[i].x >= 0 && g_mk.ev[i].y >= 0 && g_mk.ev[i].x < g_mk.w && g_mk.ev[i].y < g_mk.h) { int gh = g_mk.zh[(unsigned char)g_mk.glyph[g_mk.ev[i].y * g_mk.w + g_mk.ev[i].x]]; if (gh > 1) lift = (float)(gh - 1); else if (g_mk.evsink) { int zs = g_mk.zs[(unsigned char)g_mk.glyph[g_mk.ev[i].y * g_mk.w + g_mk.ev[i].x]]; if (zs > 0) lift = -(float)zs; } }   /* D114: stand on the column top (D292: a sunk column when event_lift=2) */
                if (g_mk.evlift && g_mk.ev[i].index > 0 && g_mk.ev[i].index < 100000 && bv_rig_is(g_mk.ev[i].name)) lift = (float)(g_mk.ev[i].index - 1);   /* 2026-12-24: an index of 100000 or more is a WALK CLOCK STAMP (Doom rows), not a level: without this bound a walking huum marine was drawn 38 million blocks up in the sky, which the owner saw as the first person camera "floating off the map upside down" after the first step */   /* D184: a rig whose events.txt field 7 is a level L (rmmc_project_op writes it when the actor stands inside or on top of the building) stands at level L: lift = L - 1, as the column rule above gives gh - 1 for the ground */
                if (bv_rig_is(g_mk.ev[i].name)) { g_rig_drawn = 1;      /* box-limb rig: 6 boxes, colours from rig_<name>.pdl beside the desk, pose from dir / pat and a 140 ms step of the wall clock */
                    float rb[BV_RIG_MAX][6]; unsigned char rc[12][3]; int rci[BV_RIG_MAX], rmask = 0, rfb[3] = { g_mk.ev[i].r, g_mk.ev[i].g, g_mk.ev[i].b }; struct timespec rt; clock_gettime(CLOCK_MONOTONIC, &rt); BV_ANIM_TS(rt);
                    bv_rig_colors(g_mk.key, g_mk.ev[i].name, rfb, rc, &rmask);
                    { /* 2026-12-01 (Doom hit flash): a hurt:<id> row on this rig's cell (written by hangar_events_op for one action) turns every
                       * part of the rig red. The rig keeps its own pose; only the colour changes. No such row = the rig as before. */
                        char hn[48]; int hit = 0; snprintf(hn, sizeof(hn), "hurt:%s", g_mk.ev[i].name + 4);
                        for (int hj = 0; hj < g_mk.ev_n && !hit; hj++) hit = !strcmp(g_mk.ev[hj].name, hn) && g_mk.ev[hj].x == g_mk.ev[i].x && g_mk.ev[hj].y == g_mk.ev[i].y;
                        if (hit) for (int k = 0; k < 12; k++) { rc[k][0] = 255; rc[k][1] = 32; rc[k][2] = 32; } }
                    int rpat = g_mk.ev[i].pat;   /* 2026-12-23: a walk pose (pattern 1 or 2) on a row whose index field is a clock stamp (>= 100000, ms mod 1e9 like the monster walk stamps) expires by itself after rig_walk_ms (arrow_config, default 450): the engine keeps no memory, the row says WHEN; small indexes (rmmc) keep the pose the row says */
                    if ((rpat == 1 || rpat == 2) && g_mk.ev[i].index >= 100000) { struct timespec wt; clock_gettime(CLOCK_MONOTONIC, &wt); BV_ANIM_TS(wt); long long wel = ((long long)wt.tv_sec * 1000 + wt.tv_nsec / 1000000) % 1000000000LL - (long long)g_mk.ev[i].index; if (wel < 0) wel += 1000000000LL; char wc[PATH_BUF]; snprintf(wc, sizeof wc, "%s/pieces/system/arrow_config.txt", g_focus_root[0] ? g_focus_root : project_root); if (wel > read_kv_int(wc, "rig_walk_ms", 450)) rpat = 0; }
                    int fp_body = (camera_mode == 1 && g_xelector_possessed_id[0] && !strcmp(g_mk.ev[i].name, g_xelector_possessed_id) && g_mk.ev[i].pat != BV_RIG_POSE_LYING); int rdir = g_mk.ev[i].dir; if (fp_body) { rpat = 9; double yr = cam_yaw * 3.14159265358979 / 180.0, ys = sin(yr), yc = cos(yr); rdir = (fabs(ys) >= fabs(yc)) ? (ys > 0 ? 6 : 4) : (yc > 0 ? 2 : 8); }   /* and the body FACES where the camera looks (cardinal): the Doom walk turns the body to its last step, which left the arms pointing sideways or behind the eye */   /* first person on the possessed body: pose 9 = the rig file's fp_hold (arms forward, DATA in rig_<name>.pdl) */
                    float rup[7][3], rpv[7][3]; int rtl[7] = { 0 };   /* STAGE 2 (2026-12-23): per limb the turn the shader applies (bv_rig_anim_draw.h) */
                    int rn = 0; { /* SCHEMA 2 (stage 1): a rig file with PART/ANIM/STATE rows is posed by the shared evaluator; no such rows (or not the six named parts) = the old stepped rig below. The phase is the wall clock plus a per-actor offset from the NAME (stable while the actor walks, so no pops, and two actors do not breathe in step). */
                        long long nms = (long long)rt.tv_sec * 1000 + rt.tv_nsec / 1000000; const BvaRig *r2 = bv_rig2_get(g_mk.key, g_mk.ev[i].name, nms);
                        if (r2) { float rb2[7][6]; int rci2[7]; unsigned nh = 0; float up2[7][3], pv2[7][3]; int tl2[7] = { 0 }; for (const char *nc = g_mk.ev[i].name; *nc; nc++) nh = nh * 31u + (unsigned char)*nc;
                            int n2 = bv_rig2_boxes(r2, rdir, rpat, (float)((nms + (long long)(nh % 2400u)) % 8400000LL), rb2, rci2, up2, pv2, tl2); if (n2 >= 6) { memcpy(rb, rb2, sizeof rb2); for (int k = 0; k < n2; k++) { rci[k] = rci2[k]; rtl[k] = tl2[k]; for (int j = 0; j < 3; j++) { rup[k][j] = up2[k][j]; rpv[k][j] = pv2[k][j]; } } rn = n2; } } }
                    if (access("pieces/display/.gpu_debug", F_OK) == 0) { FILE *rdf = fopen("pieces/display/engine_debug.log", "a"); if (rdf) { fprintf(rdf, "rig %s schema2=%d rn=%d dir=%d pat=%d head_y0=%.3f ms=%lld film=%lld\n", g_mk.ev[i].name, bv_rig2_get(g_mk.key, g_mk.ev[i].name, (long long)rt.tv_sec * 1000) ? 1 : 0, rn, rdir, g_mk.ev[i].pat, rn ? rb[0][1] : -1.0f, (long long)rt.tv_sec * 1000 + rt.tv_nsec / 1000000, g_film_ms); fclose(rdf); } }
                    if (!rn) rn = bv_rig_boxes_ex(1, rmask, rdir, rpat, (int)(((long long)rt.tv_sec * 1000 + rt.tv_nsec / 1000000) / 140), rb, rci);
                    if (g_mk.ev[i].pat == BV_RIG_POSE_LYING) {   /* 2026-12-01 (Doom death pose): the figure lies on the floor along its facing. Its height (0 to 1.8 blocks above the feet) becomes its
                       * distance along the facing (x 0.55, centred on the cell: the 1.8 block figure fits in the cell); each box is 0.12 high; the side extents (the width) stay. Numbers here are presentation only. */
                        int lfx = 0, lfz = 1; bv_rig_facing(rdir, &lfx, &lfz);
                        int fi = lfx ? 0 : 2, sg = lfx ? lfx : lfz;   /* the forward min index in rb (x0 or z0); the sign of the forward axis */
                        for (int rp = 0; rp < rn; rp++) {
                            float d0 = rb[rp][1] * 0.55f - 0.5f, d1 = rb[rp][4] * 0.55f - 0.5f, lo = d0 < d1 ? d0 : d1, hi = d0 < d1 ? d1 : d0;
                            if (sg > 0) { rb[rp][fi] = lo; rb[rp][fi + 3] = hi; } else { rb[rp][fi] = -hi; rb[rp][fi + 3] = -lo; }
                            rb[rp][1] = 0.f; rb[rp][4] = 0.12f;
                        } }
                    /* SKIN: with a rig_<name>.skin.csv beside the desk each of the six limb boxes carries a small voxel MODEL (one box slot, the box size is the voxel scale: 1/16 block pixels), so the sprite's whole pattern shows, not one colour a limb;
                     * the hair / sleeve / shoe / face extras are in the skin already, so they are skipped. No file: the flat-colour boxes as before. */
                    const unsigned char *skv = NULL; int sdim[3] = { 0, 0, 0 }, sfx = 0, sfz = 1; bv_rig_facing(rdir, &sfx, &sfz);
                    int skhit = 0; { char hn2[48]; snprintf(hn2, sizeof(hn2), "hurt:%s", g_mk.ev[i].name + 4); for (int hj = 0; hj < g_mk.ev_n && !skhit; hj++) skhit = !strcmp(g_mk.ev[hj].name, hn2) && g_mk.ev[hj].x == g_mk.ev[i].x && g_mk.ev[hj].y == g_mk.ev[i].y; }   /* 2026-12-09: the hurt flash must show on a PAINTED rig too: the flat-colour recolour above only reaches the limb boxes, and a skin model covers them */
                    const BvVanimEnt *vaE = bv_vanim_get(g_mk.key, g_mk.ev[i].name); int vdone = 0;      /* D258: a rig whose rig file has a MODEL row (a baked voxel animation) is ONE box carrying the frame of its state's clip; no row or no usable file = the limb boxes below */
                    if (vaE && sc.model_n < BV_MODEL_SOFT) {
                        struct timespec vt; clock_gettime(CLOCK_MONOTONIC, &vt); BV_ANIM_TS(vt);
                        long long vnow = (long long)vt.tv_sec * 1000 + vt.tv_nsec / 1000000, vph = (long long)(((long long)g_mk.ev[i].x * 7919 + (long long)g_mk.ev[i].y * 104729) % 2400);      /* each figure on its own phase */
                        /* D259: the CUE of this monster: dead when the rig lies (pattern 6), else the cue row on its own cell (hurt before attack before walk); its index field is the
                         * STAMP the writer put on it (monotonic ms mod 1e9, the rmmc swing standard). bv_va_choose plays the clip while the stamp is younger than the clip, then idle; no memory here. */
                        int vcue = g_mk.ev[i].pat == BV_RIG_POSE_LYING ? BV_VA_DEAD : BV_VA_IDLE, vcseq = vcue == BV_VA_DEAD ? -1 : 0;
                        if (vcue == BV_VA_DEAD) { char vdn[56]; snprintf(vdn, sizeof vdn, "dead:%s", g_mk.ev[i].name + 4); for (int vj = 0; vj < g_mk.ev_n; vj++) if (!strcmp(g_mk.ev[vj].name, vdn) && g_mk.ev[vj].x == g_mk.ev[i].x && g_mk.ev[vj].y == g_mk.ev[i].y) { vcseq = g_mk.ev[vj].index; break; } }   /* D259: the death cue row, else -1 = hold the last frame */
                        if (vcue == BV_VA_IDLE) { static const struct { const char *pre; int st; } vck[3] = { { "hurt:", BV_VA_HURT }, { "atk:", BV_VA_ATTACK }, { "walk:", BV_VA_WALK } };
                            for (int vk2 = 0; vk2 < 3 && vcue == BV_VA_IDLE; vk2++) { char vcn[56]; snprintf(vcn, sizeof vcn, "%s%s", vck[vk2].pre, g_mk.ev[i].name + 4);
                                for (int vj = 0; vj < g_mk.ev_n; vj++) if (!strcmp(g_mk.ev[vj].name, vcn) && g_mk.ev[vj].x == g_mk.ev[i].x && g_mk.ev[vj].y == g_mk.ev[i].y) { vcue = vck[vk2].st; vcseq = g_mk.ev[vj].index; break; } } }
                        long long vtm = 0; int vst = bv_va_choose(vaE, vcue, vcseq, vnow, vph, &vtm);
                        int vdim[3] = { 0, 0, 0 }, bnv = sc.box_n; float vk = BV_RIG_SCALE * vaE->scale, vh = (float)vaE->va.dx * 0.5f * vk;
                        ADDBOX(g_mk.ev[i].x + 0.5f - vh, 1.0f + lift, g_mk.ev[i].y + 0.5f - vh, g_mk.ev[i].x + 0.5f + vh, 1.0f + lift + (float)vaE->va.dy * vk, g_mk.ev[i].y + 0.5f + vh, 255, 255, 255, 0);
                        if (sc.box_n > bnv) { int mm = sc.model_n++; memset(sc.model_vox[mm], 0, sizeof(sc.model_vox[mm])); bv_vanim_fill(vaE, vst, vtm, sfx, sfz, skhit, sc.model_vox[mm], vdim);
                            sc.model_dim[mm][0] = vdim[0]; sc.model_dim[mm][1] = vdim[1]; sc.model_dim[mm][2] = vdim[2]; sc.box[sc.box_n - 1].model = mm; vdone = 1; } }
                    int skinned = bv_rig_skin_get(g_mk.key, g_mk.ev[i].name, sfx, sfz, 0, &skv, sdim) != NULL;
                    if (!vdone) for (int rp = 0; rp < rn; rp++) { const unsigned char *k = rc[rci[rp]]; if (skinned && rp >= 7) break;
                        if (fp_body) { float fcx = (rb[rp][0] + rb[rp][3]) * 0.5f, fcy = (rb[rp][1] + rb[rp][4]) * 0.5f, fcz = (rb[rp][2] + rb[rp][5]) * 0.5f, fwx = rb[rp][3] - rb[rp][0];   /* the eye is inside the head: hide head and torso (parts 0 and 1 in the six-box order head, torso, arm, arm, leg, leg; the head is the higher of the two) and every extra part (6 and up: the gun, hair, sleeves); keep arms and legs. BY INDEX, not by shape: a geometric test broke when the arms were pulled in beside the head */
                            if (rp < 2 || rp >= 6) { if (rp < 2 && fcy > 1.2f) { g_fp_head[0] = g_mk.ev[i].x + 0.5 + fcx; g_fp_head[1] = 1.0 + lift + fcy; g_fp_head[2] = g_mk.ev[i].y + 0.5 + fcz; g_fp_head_ok = 1; g_fp_age = 0; } continue; }
                            (void)fwx; (void)fcx;
                            if (access("pieces/display/.gpu_debug", F_OK) == 0) { FILE *fdf = fopen("pieces/display/engine_debug.log", "a"); if (fdf) { fprintf(fdf, "fp part %d box %.3f %.3f %.3f  %.3f %.3f %.3f  tl=%d up=%.2f %.2f %.2f pv=%.2f %.2f %.2f eye=%.2f %.2f %.2f\n", rp, rb[rp][0], rb[rp][1], rb[rp][2], rb[rp][3], rb[rp][4], rb[rp][5], rp < 7 ? rtl[rp] : -1, rup[rp < 7 ? rp : 0][0], rup[rp < 7 ? rp : 0][1], rup[rp < 7 ? rp : 0][2], rpv[rp < 7 ? rp : 0][0], rpv[rp < 7 ? rp : 0][1], rpv[rp < 7 ? rp : 0][2], g_fp_head[0], g_fp_head[1], g_fp_head[2]); fclose(fdf); } } }
                        int bn0 = sc.box_n;
                        ADDBOX(g_mk.ev[i].x + 0.5f + rb[rp][0], 1.0f + lift + rb[rp][1], g_mk.ev[i].y + 0.5f + rb[rp][2], g_mk.ev[i].x + 0.5f + rb[rp][3], 1.0f + lift + rb[rp][4], g_mk.ev[i].y + 0.5f + rb[rp][5], k[0], k[1], k[2], 0);
                        if (rp < 7 && rtl[rp] && sc.box_n > bn0) { BvGpuBox *tb = &sc.box[sc.box_n - 1]; tb->up_x = rup[rp][0]; tb->up_y = rup[rp][1]; tb->up_z = rup[rp][2]; tb->pv_x = g_mk.ev[i].x + 0.5f + rpv[rp][0]; tb->pv_y = 1.0f + lift + rpv[rp][1]; tb->pv_z = g_mk.ev[i].y + 0.5f + rpv[rp][2]; }   /* STAGE 2: the limb is turned about its joint by the shader (oriented box) */
                        if (skinned && rp < 6 && sc.box_n > bn0 && sc.model_n < BV_MODEL_SOFT && bv_rig_skin_get(g_mk.key, g_mk.ev[i].name, sfx, sfz, rp, &skv, sdim)) {
                            int mm = sc.model_n++; memset(sc.model_vox[mm], 0, sizeof(sc.model_vox[mm]));
                            for (int mz = 0; mz < sdim[2]; mz++) for (int my = 0; my < sdim[1]; my++) memcpy(&sc.model_vox[mm][((mz * BV_GPU_MDL_DIM + my) * BV_GPU_MDL_DIM) * 4], &skv[((mz * sdim[1] + my) * sdim[0]) * 4], (size_t)sdim[0] * 4);
                            if (skhit) for (int mz = 0; mz < sdim[2]; mz++) for (int my = 0; my < sdim[1]; my++) for (int mx = 0; mx < sdim[0]; mx++) { unsigned char *q = &sc.model_vox[mm][(((mz * BV_GPU_MDL_DIM + my) * BV_GPU_MDL_DIM) + mx) * 4]; if (q[3]) { q[0] = (unsigned char)(160 + q[0] / 2 > 255 ? 255 : 160 + q[0] / 2); q[1] = (unsigned char)(q[1] / 4); q[2] = (unsigned char)(q[2] / 4); } }   /* the one-beat red flash on the painted skin */
                            sc.model_dim[mm][0] = sdim[0]; sc.model_dim[mm][1] = sdim[1]; sc.model_dim[mm][2] = sdim[2]; sc.box[sc.box_n - 1].model = mm; } }
                } else if (!strncmp(g_mk.ev[i].name, "item:", 5)) {      /* a DROPPED item (rmmc): a 0.28 cube in the block's colour hovering above the column top, bobbing on the wall clock; the projection writes it and takes it away when it is collected */
                    struct timespec it; clock_gettime(CLOCK_MONOTONIC, &it); BV_ANIM_TS(it); float bob = 0.06f * sinf((float)(((long long)it.tv_sec * 1000 + it.tv_nsec / 1000000) % 1600) * 6.2831853f / 1600.f), hy = 1.0f + lift + 0.22f + bob;
                    ADDBOX(g_mk.ev[i].x + 0.33f, hy, g_mk.ev[i].y + 0.33f, g_mk.ev[i].x + 0.67f, hy + 0.34f, g_mk.ev[i].y + 0.67f, g_mk.ev[i].r, g_mk.ev[i].g, g_mk.ev[i].b, 0);
                } else if (!strncmp(g_mk.ev[i].name, "machine:", 8)) {      /* SIMPLE-MACHINE GYMS (D229, 2026-12-08): machine:<kind>:<a>:<b>:<c>, a PICTURE of one machine drawn from at most ~24 boxes (the island is near the 128-box cap), standing on the column top of the event cell. The numbers in the name are DERIVED by an op (lever_op), never decided here.
                     * lever:<effort cells>:<load cells>:<state>   a plank bar along +x on a pivot block; state 0 level, 1 effort end down (the load end rises k times as far per cell: a straight bar tilts about the pivot), a stone on the load end
                     * incline:<length>:<rise>     a staircase of boxes (the ramp) with a crate on it | wedge:<width>:<height>  a log split in two with a wedge driven between
                     * wheel:<big r>:<small r>     a ring of boxes (the wheel) on an axle block, a rope and a load | pulley:<ropes>:<lift>   a beam, a wheel and a load hanging on the rope | screw:<turns>:<pitch>   a shaft with a helix of boxes */
                    char mk[24] = ""; int pa = 0, pb = 0, pc = 0; sscanf(g_mk.ev[i].name + 8, "%23[a-z]:%d:%d:%d", mk, &pa, &pb, &pc);
                    float mx = (float)g_mk.ev[i].x, mz = (float)g_mk.ev[i].y, yb = 1.0f + lift; unsigned char mr = (unsigned char)g_mk.ev[i].r, mg = (unsigned char)g_mk.ev[i].g, mb = (unsigned char)g_mk.ev[i].b;
                    if (pa < 1) pa = 1; if (pa > 12) pa = 12; if (pb < 0) pb = 0; if (pb > 12) pb = 12;
                    if (!strcmp(mk, "lever")) {
                        float k = pc ? 0.30f : 0.0f, py = yb + 1.0f;   /* pivot block 1 high; the bar rests on it */
                        ADDBOX(mx + 0.15f, yb, mz + 0.15f, mx + 0.85f, py, mz + 0.85f, 110, 110, 118, 0);
                        for (int s = -pb; s < pa; s++) { float ym = py - k * ((float)s + 0.5f); ADDBOX(mx + (float)s, ym, mz + 0.3f, mx + (float)s + 1.0f, ym + 0.22f, mz + 0.7f, mr, mg, mb, 0); }
                        { float ye = py - k * (-(float)pb + 0.5f) + 0.22f; ADDBOX(mx - (float)pb + 0.1f, ye, mz + 0.2f, mx - (float)pb + 0.9f, ye + 0.8f, mz + 0.8f, 120, 120, 125, 0); }   /* the load: a stone on the LOAD end (negative x) */
                        { float yp = py - k * ((float)pa - 0.5f) - 0.12f; ADDBOX(mx + (float)pa - 0.9f, yp, mz + 0.15f, mx + (float)pa - 0.1f, yp + 0.12f, mz + 0.85f, 230, 200, 90, 0); }   /* the effort plate at the far end: where Asa stands */
                    } else if (!strcmp(mk, "incline")) {
                        for (int s = 0; s < pa; s++) { float h = (float)pb * (float)(s + 1) / (float)pa; if (h < 0.25f) h = 0.25f; ADDBOX(mx + (float)s, yb, mz + 0.1f, mx + (float)s + 1.0f, yb + h, mz + 0.9f, mr, mg, mb, 0); }
                        { int s = pc ? pa - 1 : 0; float h = (float)pb * (float)(s + 1) / (float)pa; ADDBOX(mx + (float)s + 0.1f, yb + h, mz + 0.2f, mx + (float)s + 0.9f, yb + h + 0.8f, mz + 0.8f, 150, 100, 55, 0); }   /* a crate on the ramp */
                    } else if (!strcmp(mk, "wedge")) {
                        for (int s = 0; s < pb + 2; s++) { float w = (float)pa * (float)(pb + 2 - s) / (float)(pb + 2); if (w < 0.3f) w = 0.3f; ADDBOX(mx, yb + (float)s, mz + 0.5f - w * 0.5f, mx + 1.2f, yb + (float)s + 1.0f, mz + 0.5f + w * 0.5f, 150, 150, 160, 0); }   /* an upright wedge: a tall triangle that narrows to the edge (the thin end up, like an axe head) */
                        ADDBOX(mx - 0.1f, yb + (float)pb + 2.0f, mz + 0.35f, mx + 1.3f, yb + (float)pb + 2.6f, mz + 0.65f, 120, 85, 50, 0);   /* the blow from above */
                        { float g = pc ? 0.8f : 0.0f, cw = (float)pa * 0.5f; ADDBOX(mx - 0.1f, yb, mz + 0.5f - cw - 1.0f - g, mx + 1.3f, yb + 1.5f, mz + 0.5f - cw - g, 120, 85, 50, 0); ADDBOX(mx - 0.1f, yb, mz + 0.5f + cw + g, mx + 1.3f, yb + 1.5f, mz + 0.5f + cw + 1.0f + g, 120, 85, 50, 0); }   /* the log the wedge splits: its two halves part when pc = 1 (D229 state) */
                    } else if (!strcmp(mk, "wheel")) {
                        float cy = yb + (float)pa + 0.5f, R = (float)pa, wl = pc ? 1.2f : 0.0f; ADDBOX(mx + 0.3f, cy - 0.2f, mz - 0.3f, mx + 0.7f, cy + 0.2f, mz + 1.3f, 90, 90, 95, 0);   /* the axle */
                        { int nr = 6 * (int)R; if (nr > 16) nr = 16; if (nr < 8) nr = 8; for (int a = 0; a < nr; a++) { float an = (float)a * 6.2831853f / (float)nr, px = mx + 0.5f + R * cosf(an), py2 = cy + R * sinf(an); ADDBOX(px - 0.42f, py2 - 0.42f, mz - 0.1f, px + 0.42f, py2 + 0.42f, mz + 0.4f, mr, mg, mb, 0); } }
                        ADDBOX(mx + 0.4f, yb + 0.3f + wl, mz + 0.9f, mx + 0.6f, cy - 0.2f, mz + 1.1f, 200, 180, 120, 0); ADDBOX(mx + 0.2f, yb + wl, mz + 0.7f, mx + 0.8f, yb + 0.6f + wl, mz + 1.3f, 120, 120, 125, 0);   /* pc = 1: the load is pulled up */
                    } else if (!strcmp(mk, "pulley")) {
                        float top = yb + 5.0f; ADDBOX(mx - 1.0f, top, mz + 0.2f, mx + 2.0f, top + 0.3f, mz + 0.8f, 150, 100, 55, 0);   /* the beam */
                        ADDBOX(mx + 0.2f, top - 0.8f, mz + 0.3f, mx + 0.8f, top, mz + 0.7f, mr, mg, mb, 0);   /* the wheel */
                        float lh = yb + 0.3f + (float)(pb + 4 * (pc ? 1 : 0)) * 0.5f;   /* pc = 1: the load is hauled up by two cells */ ADDBOX(mx + 0.4f, lh + 0.8f, mz + 0.45f, mx + 0.5f, top - 0.8f, mz + 0.55f, 200, 180, 120, 0); ADDBOX(mx + 0.1f, lh, mz + 0.2f, mx + 0.9f, lh + 0.8f, mz + 0.8f, 120, 120, 125, 0);   /* rope and load */
                        for (int r = 1; r < pa && r < 4; r++) ADDBOX(mx + 1.0f + 0.2f * (float)r, yb + 0.5f, mz + 0.45f, mx + 1.1f + 0.2f * (float)r, top - 0.8f, mz + 0.55f, 200, 180, 120, 0);   /* more rope runs: more ropes, less force */
                    } else if (!strcmp(mk, "screw")) {
                        float ys = yb - (pc ? 0.6f : 0.0f);   /* pc = 1: the screw has been driven in (sunk 0.6 of a cell) */
                        ADDBOX(mx + 0.25f, ys, mz + 0.25f, mx + 0.75f, ys + (float)pa * 4.0f * 0.3f * (float)(pb < 1 ? 1 : pb) + 0.6f, mz + 0.75f, 90, 90, 95, 0);   /* the shaft */
                        int n = pa * 4; if (n > 16) n = 16; for (int a = 0; a < n; a++) { float an = (float)a * 1.5707963f, hh = (float)a * 0.3f * (float)(pb < 1 ? 1 : pb); ADDBOX(mx + 0.5f + 0.6f * cosf(an) - 0.38f, ys + hh, mz + 0.5f + 0.6f * sinf(an) - 0.38f, mx + 0.5f + 0.6f * cosf(an) + 0.38f, ys + hh + 0.4f, mz + 0.5f + 0.6f * sinf(an) + 0.38f, mr, mg, mb, 0); }
                    }
                } else if (!strncmp(g_mk.ev[i].name, "animal:", 7)) {      /* PASSIVE ANIMALS (D233, 2026-12-08): animal:<chicken|sheep>:<hp>:0:0, a PICTURE of one animal from 6 to 8 boxes standing on its column, facing +z; the cell is DERIVED by animal_op (the wander), nothing here moves it. A dead animal is simply not in the events. Drawn first with the machines (the island is at the 128-box cap). */
                    char ak[24] = ""; int ahp = 0, adir = 0; sscanf(g_mk.ev[i].name + 7, "%23[a-z]:%d:%d", ak, &ahp, &adir); (void)ahp; adir &= 3;
                    float ax = (float)g_mk.ev[i].x, az = (float)g_mk.ev[i].y, yb = 1.0f + lift; unsigned char ar = (unsigned char)g_mk.ev[i].r, ag = (unsigned char)g_mk.ev[i].g, ab = (unsigned char)g_mk.ev[i].b;
                    #define ARB(u0,y0,v0,u1,y1,v1,cr,cg,cb) do { float ra = (u0) - 0.5f, rb = (v0) - 0.5f, rc = (u1) - 0.5f, rd = (v1) - 0.5f, qa, qb, qc, qd; \
                        switch (adir) { case 1: qa = rb; qb = -ra; qc = rd; qd = -rc; break; case 2: qa = -ra; qb = -rb; qc = -rc; qd = -rd; break; case 3: qa = -rb; qb = ra; qc = -rd; qd = rc; break; default: qa = ra; qb = rb; qc = rc; qd = rd; } \
                        ADDBOX(ax + 0.5f + (qa < qc ? qa : qc), (y0), az + 0.5f + (qb < qd ? qb : qd), ax + 0.5f + (qa < qc ? qc : qa), (y1), az + 0.5f + (qb < qd ? qd : qb), cr, cg, cb, 0); } while (0)   /* a box given in cell offsets facing +z, turned about the cell centre by adir quarter turns (0 +z, 1 +x, 2 -z, 3 -x) */
                    /* THE BODY IS DATA (2026-12-24, was a hard-coded chain per species): board-viewer/data/body_models.pdl read by _shared-lib/body_models.c; a new species is rows, not engine code. */
                    { const BmTable *bt = bv_body_table(); int nb = bm_count(bt, ak); float lf = bm_lift(bt, ak);
                      for (int bi = 0; bi < nb; bi++) { const BmBox *bb = bm_box(bt, ak, bi); int br, bg, bbl; bm_colour(bb, ar, ag, ab, &br, &bg, &bbl);
                          ARB(bb->a[0], yb + lf + bb->a[1], bb->a[2], bb->a[3], yb + lf + bb->a[4], bb->a[5], br, bg, bbl); } }
                    #undef ARB
                } else if (!strcmp(g_mk.ev[i].name, "spawner")) {   /* 2026-12-09: a SPAWNER (Minecraft's mob spawner): a metal cage (4 posts and a top ring of 4 bars) around a small self-lit zombie head. 1 block, destroyable (animal hit near it, or mine). 9 boxes (12 plus the head was cut by the 128 box cap in the photo). */
                    float sx0 = (float)g_mk.ev[i].x, sz0 = (float)g_mk.ev[i].y, sy0 = 1.0f + lift, t = 0.09f;
                    for (int ex = 0; ex < 2; ex++) for (int ez = 0; ez < 2; ez++) ADDBOX(sx0 + ex * (1.0f - t), sy0, sz0 + ez * (1.0f - t), sx0 + ex * (1.0f - t) + t, sy0 + 1.0f, sz0 + ez * (1.0f - t) + t, 104, 112, 138, 0);   /* the 4 posts */
                    for (int ey = 1; ey < 2; ey++) for (int ee = 0; ee < 2; ee++) {   /* the TOP ring only: 4 bars (a cage open at the floor), to stay inside the 128 box cap */
                        ADDBOX(sx0, sy0 + ey * (1.0f - t), sz0 + ee * (1.0f - t), sx0 + 1.0f, sy0 + ey * (1.0f - t) + t, sz0 + ee * (1.0f - t) + t, 104, 112, 138, 0);   /* 4 bars along x */
                        ADDBOX(sx0 + ee * (1.0f - t), sy0 + ey * (1.0f - t), sz0, sx0 + ee * (1.0f - t) + t, sy0 + ey * (1.0f - t) + t, sz0 + 1.0f, 104, 112, 138, 0); }   /* 4 bars along z */
                    ADDBOX(sx0 + 0.32f, sy0 + 0.30f, sz0 + 0.32f, sx0 + 0.68f, sy0 + 0.66f, sz0 + 0.68f, 140, 230, 110, 1);   /* the small zombie head inside, self-lit like the Minecraft spinning mob */
                } else if (!strncmp(g_mk.ev[i].name, "torch:", 6)) {      /* A TORCH (rmmc D239, owner 2026-12-09: "it will not be a box, thin like 2x2x8 in an 8x8x8 voxel box"): torch:<level> = a thin stick 2/8 x 6/8 x 2/8 standing in the middle of the cell at that level of the column (level 0 = the floor block, the same level rule as fire:) and a 2/8 cube flame on top, SELF-LIT (glows at night, like Minecraft's torch). TWO boxes of the 128 in the GPU scene. A real cutout texture needs shader alpha (not built); the silhouette here is the stick and the flame. The warm light itself is the desk's lights.pdl, written by rmmc_project_op --lights. */
                    int tlv = atoi(g_mk.ev[i].name + 6); float tbx = (float)g_mk.ev[i].x + 0.5f, tbz = (float)g_mk.ev[i].y + 0.5f, tyb = (float)tlv;
                    /* THE PNG CUTOUT (owner 2026-12-09: "a png transparency cutout, thin like 2x2x8 in an 8x8x8 voxel box"): when the desk folder has sprite_torch.rgba (16x16 RGBA, the torch picture; the projection copies it from the seed) the torch is ONE box holding a 16 x 16 x 2 voxel MODEL: every pixel with alpha above 127 becomes two voxels deep (a 2 wide, 2 deep, up to 16 tall pillar, Minecraft's own torch), every transparent pixel is EMPTY (the shader skips empty voxels). The box is SELF-LIT (a torch is full bright, as in Minecraft). No file, or no free model slot: the two plain boxes below. */
                    { static unsigned char tsp[1024]; static char tsp_key[4400] = ""; static long tsp_sz = -2; char tpth[4500]; struct stat tst; snprintf(tpth, sizeof tpth, "%s/sprite_torch.rgba", g_mk.key); long tcur = (stat(tpth, &tst) == 0) ? (long)tst.st_size : -1;
                      if (strcmp(tsp_key, g_mk.key) != 0 || tsp_sz != tcur) { snprintf(tsp_key, sizeof tsp_key, "%s", g_mk.key); tsp_sz = -1; if (tcur == 1024) { FILE *tf = fopen(tpth, "rb"); if (tf) { if (fread(tsp, 1, 1024, tf) == 1024) tsp_sz = 1024; fclose(tf); } } if (tsp_sz == 1024) tsp_sz = tcur; else tsp_sz = -1; }
                      if (tsp_sz == 1024 && sc.box_n < BV_GPU_MAX_BOX && sc.model_n < BV_GPU_MAX_MODEL) {
                          ADDBOX(tbx - 0.5f, tyb, tbz - 0.0625f, tbx + 0.5f, tyb + 1.0f, tbz + 0.0625f, 255, 196, 72, 1);
                          int tmm = sc.model_n++; memset(sc.model_vox[tmm], 0, sizeof(sc.model_vox[tmm]));
                          for (int tr = 0; tr < 16; tr++) for (int tc = 0; tc < 16; tc++) { const unsigned char *tp = &tsp[(tr * 16 + tc) * 4]; if (tp[3] > 127) for (int tz = 0; tz < 2; tz++) { unsigned char *tv = &sc.model_vox[tmm][((tz * BV_GPU_MDL_DIM + (15 - tr)) * BV_GPU_MDL_DIM + tc) * 4]; tv[0] = tp[0]; tv[1] = tp[1]; tv[2] = tp[2]; tv[3] = 255; } }
                          sc.model_dim[tmm][0] = 16; sc.model_dim[tmm][1] = 16; sc.model_dim[tmm][2] = 2; sc.box[sc.box_n - 1].model = tmm;
                      } else {
                          ADDBOX(tbx - 0.125f, tyb, tbz - 0.125f, tbx + 0.125f, tyb + 0.75f, tbz + 0.125f, 122, 84, 42, 0);              /* the stick */
                          ADDBOX(tbx - 0.125f, tyb + 0.75f, tbz - 0.125f, tbx + 0.125f, tyb + 1.0f, tbz + 0.125f, 255, 196, 72, 1);      /* the flame, self-lit */
                      } }
                } else if (!strncmp(g_mk.ev[i].name, "tree:", 5)) {      /* A TREE (rmmc): tree:<trunk>:<crown_r>:<crown_h>. A trunk box (wood brown) stands on the column top and a crown box in the event colour FLOATS on it: the crown spans crown_h blocks and
                     * its lowest block is crown_h - 1 under the trunk top, so the trunk shows below the leaves (the old column tree had leaves from the ground up and the trunk poking out of the top). Radius 2 or more gets a one block cap. The numbers are TREE rows of biomes.pdl. */
                    int tk = 5, cr = 1, ch = 3; sscanf(g_mk.ev[i].name + 5, "%d:%d:%d", &tk, &cr, &ch); if (tk < 1) tk = 1; if (tk > 16) tk = 16; if (cr < 0) cr = 0; if (cr > 4) cr = 4; if (ch < 1) ch = 1; if (ch > 8) ch = 8;
                    const char *c4 = g_mk.ev[i].name + 5; int nc = 0; while (*c4 && nc < 3) { if (*c4 == ':') nc++; c4++; } /* D238: a 4th field 'c' = crown only, trunks are world blocks now */
                    int crown_only = (nc == 3 && *c4 == 'c');
                    float tx = (float)g_mk.ev[i].x, tz = (float)g_mk.ev[i].y, yb = 1.0f + lift, ytop = yb + (float)tk + 1.0f, ybot = ytop - (float)ch;
                    if (!crown_only) ADDBOX(tx + 0.32f, yb, tz + 0.32f, tx + 0.68f, ytop - 0.5f, tz + 0.68f, 107, 79, 42, 0);
                    /* LEAF TEXTURE: each crown box carries an 8x8x8 voxel model (one slot, the box size is the scale) of three leaf shades with about one voxel in ten missing, hashed from the tree's cell so no two crowns match. */
                    #define LEAFMODEL(bn0) do { if (sc.box_n > (bn0) && sc.model_n < BV_MODEL_SOFT) { int mm = sc.model_n++; memset(sc.model_vox[mm], 0, sizeof(sc.model_vox[mm])); \
                        for (int lz = 0; lz < 8; lz++) for (int ly = 0; ly < 8; ly++) for (int lx = 0; lx < 8; lx++) { \
                            unsigned hh = (unsigned)(lx * 73856093) ^ (unsigned)(ly * 19349663) ^ (unsigned)(lz * 83492791) ^ (unsigned)((g_mk.ev[i].x * 31 + g_mk.ev[i].y) * 2654435761u); hh ^= hh >> 13; hh *= 1274126177u; hh ^= hh >> 16; \
                            int vv = (int)(hh % 100); if (vv < 10) continue; float sh = vv < 40 ? 0.74f : vv < 75 ? 1.0f : 1.22f; \
                            unsigned char *pp = &sc.model_vox[mm][((lz * BV_GPU_MDL_DIM + ly) * BV_GPU_MDL_DIM + lx) * 4]; int c0 = (int)(g_mk.ev[i].r * sh), c1 = (int)(g_mk.ev[i].g * sh), c2 = (int)(g_mk.ev[i].b * sh); \
                            pp[0] = (unsigned char)(c0 > 255 ? 255 : c0); pp[1] = (unsigned char)(c1 > 255 ? 255 : c1); pp[2] = (unsigned char)(c2 > 255 ? 255 : c2); pp[3] = 255; } \
                        sc.model_dim[mm][0] = sc.model_dim[mm][1] = sc.model_dim[mm][2] = 8; sc.box[sc.box_n - 1].model = mm; } } while (0)
                    int lb0 = sc.box_n;
                    ADDBOX(tx - (float)cr, ybot, tz - (float)cr, tx + (float)cr + 1.0f, ytop, tz + (float)cr + 1.0f, g_mk.ev[i].r, g_mk.ev[i].g, g_mk.ev[i].b, 0); LEAFMODEL(lb0);
                    if (cr >= 2) { int lb1 = sc.box_n; ADDBOX(tx - (float)cr + 1.0f, ytop, tz - (float)cr + 1.0f, tx + (float)cr, ytop + 1.0f, tz + (float)cr, g_mk.ev[i].r, g_mk.ev[i].g, g_mk.ev[i].b, 0); LEAFMODEL(lb1); }
                    #undef LEAFMODEL
                } else if (!strncmp(g_mk.ev[i].name, "cloud:", 6)) {      /* A CLOUD CLUMP (rmmc D225): cloud:<w>:<d>:<h>:<level>, the event cell is the clump's corner. ONE white box w by d by h blocks, level = the block level (vox y - shift; a block at level L fills y L..L+1, like fire:). It carries an 8x8x8 puff model (white and two greys, about one voxel in six missing, hashed from the cell) so it is a fluffy slab, not a plain box. The GPU scene holds 128 boxes, so the projection writes only the few clumps nearest the actor. */
                    int cw = 6, cd = 6, ch = 1, cl = 36; sscanf(g_mk.ev[i].name + 6, "%d:%d:%d:%d", &cw, &cd, &ch, &cl); if (cw < 1) cw = 1; if (cw > 16) cw = 16; if (cd < 1) cd = 1; if (cd > 16) cd = 16; if (ch < 1) ch = 1; if (ch > 4) ch = 4; if (cl < 0) cl = 0; if (cl > 200) cl = 200;
                    int cb0 = sc.box_n;
                    ADDBOX((float)g_mk.ev[i].x, (float)cl, (float)g_mk.ev[i].y, (float)(g_mk.ev[i].x + cw), (float)(cl + ch), (float)(g_mk.ev[i].y + cd), g_mk.ev[i].r, g_mk.ev[i].g, g_mk.ev[i].b, 0);
                    if (sc.box_n > cb0 && sc.model_n < BV_MODEL_SOFT) { int mm = sc.model_n++; memset(sc.model_vox[mm], 0, sizeof(sc.model_vox[mm]));
                        for (int lz = 0; lz < 8; lz++) for (int ly = 0; ly < 8; ly++) for (int lx = 0; lx < 8; lx++) {
                            unsigned hh = (unsigned)(lx * 73856093) ^ (unsigned)(ly * 19349663) ^ (unsigned)(lz * 83492791) ^ (unsigned)((g_mk.ev[i].x * 31 + g_mk.ev[i].y) * 2654435761u); hh ^= hh >> 13; hh *= 1274126177u; hh ^= hh >> 16;
                            int vv = (int)(hh % 100); if (vv < 16) continue; int sh = vv < 45 ? 214 : vv < 75 ? 236 : 255;
                            unsigned char *pp = &sc.model_vox[mm][((lz * BV_GPU_MDL_DIM + ly) * BV_GPU_MDL_DIM + lx) * 4]; pp[0] = pp[1] = (unsigned char)sh; pp[2] = (unsigned char)(sh + 0 > 255 ? 255 : sh); pp[3] = 255; }
                        sc.model_dim[mm][0] = sc.model_dim[mm][1] = sc.model_dim[mm][2] = 8; sc.box[sc.box_n - 1].model = mm; }
                } else if (!strncmp(g_mk.ev[i].name, "skylayer:", 9)) {      /* A SKY LAYER (rmmc D226): skylayer:<level>:<thickness>:<clump>:<pct>:<seed>:<width>:<depth>, ONE row per LAYER row of the book (vox_op layer_kind), no geometry here: the fragment shader (bv_raymarch.frag, u_cloud*) draws the slab by a ray-plane test with the same integer hash as vox_op, so it costs no box and no model (the 128-box GPU budget is full on the rmmc island). level = block level (a block at level L fills y L..L+1). Only the GPU path draws it. */
                    int sl = 33, sh = 1, sc2 = 6, sp = 22, ss = 0, sw = 0, sd = 0, slook = 0; sscanf(g_mk.ev[i].name + 9, "%d:%d:%d:%d:%d:%d:%d:%d", &sl, &sh, &sc2, &sp, &ss, &sw, &sd, &slook); if (slook < 0 || slook > 3) slook = 0;
                    if (sh < 1) sh = 1; if (sh > 8) sh = 8; if (sc2 < 1) sc2 = 1; if (sp < 0) sp = 0; if (sp > 100) sp = 100;
                    sc.cloud_on = 1; sc.cloud_y = (float)sl; sc.cloud_h = (float)sh; sc.cloud_clump = sc2; sc.cloud_pct = sp; sc.cloud_seed = ss; sc.cloud_w = (float)sw; sc.cloud_d = (float)sd;
                    if (sc.cl_n < 10) { int k = sc.cl_n++; sc.cl_a[k][0] = (float)sl; sc.cl_a[k][1] = (float)sh; sc.cl_a[k][2] = (float)sw; sc.cl_a[k][3] = (float)sd; sc.cl_b[k][0] = sc2; sc.cl_b[k][1] = sp; sc.cl_b[k][2] = ss; sc.cl_b[k][3] = slook; }   /* D227: up to 10 layers, one per cloud genus */
                } else if (!strncmp(g_mk.ev[i].name, "plants:", 7)) {      /* PLANTS (2026-12-09, owner: Minecraft grass and flowers): plants:<per mille>:<seed>, ONE row; crossed procedural sprites on empty cells over solid ground, drawn by the shader (u_plants); no row = none, the picture is byte identical to before */
                    int pm = 0, pseed = 1; sscanf(g_mk.ev[i].name + 7, "%d:%d", &pm, &pseed); if (pm < 0) pm = 0; if (pm > 1000) pm = 1000; sc.plants = (float)pm / 1000.0f; sc.plant_seed = pseed;
} else if (!strncmp(g_mk.ev[i].name, "chip:", 5)) {      /* BREAK CHIPS (rmmc): chip:<n> = n tiny cubes in the block's colour that fly out of the broken cell, rise, fall and shrink, in a 1.6 s loop on the wall clock (half the loop is the burst, half is calm); the projection writes it next to the item: event and takes it away with it */
                    int nc = atoi(g_mk.ev[i].name + 5); if (nc < 1) nc = 1; if (nc > 12) nc = 12; struct timespec ct; clock_gettime(CLOCK_MONOTONIC, &ct); BV_ANIM_TS(ct);
                    float ph = (float)(((long long)ct.tv_sec * 1000 + ct.tv_nsec / 1000000) % 1600) / 1600.f;
                    if (ph < 0.5f) { float q = ph / 0.5f;
                        for (int k = 0; k < nc; k++) { float ang = (float)k * 6.2831853f / (float)nc + (float)k * 0.7f, rad = (0.12f + 0.55f * q) * (0.8f + 0.12f * (float)(k % 3)), hgt = 0.15f + 1.7f * q * (1.0f - q) * (1.0f + 0.3f * (float)(k % 2)), sz = 0.07f * (1.0f - 0.5f * q);
                            float cx = (float)g_mk.ev[i].x + 0.5f + cosf(ang) * rad, cz = (float)g_mk.ev[i].y + 0.5f + sinf(ang) * rad, cy = 1.0f + lift + 0.35f + hgt;
                            ADDBOX(cx - sz, cy - sz, cz - sz, cx + sz, cy + sz, cz + sz, g_mk.ev[i].r, g_mk.ev[i].g, g_mk.ev[i].b, 0); } }
                } else if (!strncmp(g_mk.ev[i].name, "fire:", 5) || !strncmp(g_mk.ev[i].name, "char:", 5) || !strncmp(g_mk.ev[i].name, "wet:", 4)) {      /* FIRE, CHARCOAL and POURED WATER (rmmc D159): <kind>:<level> = ONE block-sized cube at that level of the column (level 0 = the floor block; a block at level L fills y L..L+1), drawn over whatever the grid holds there. The voxel grid draws every solid with its COLUMN's tile, so a burning, burnt or wet block cannot be a tile; the projection writes these events instead (colour = the event's r g b).
                     * fire: a glowing cube a hair bigger than the block with two flames licking up (flicker on the wall clock; THREE boxes in all: the GPU scene holds only BV_GPU_MAX_BOX 128 boxes, shared with every actor and tree); char: dark with one ember fleck; wet: blue. */
                    int isf = g_mk.ev[i].name[0] == 'f', isc = g_mk.ev[i].name[0] == 'c', lv = atoi(strchr(g_mk.ev[i].name, ':') + 1); float yb = (float)lv, x0 = (float)g_mk.ev[i].x, z0 = (float)g_mk.ev[i].y, e = isf ? 0.03f : (isc ? 0.02f : 0.04f);
                    struct timespec ft; clock_gettime(CLOCK_MONOTONIC, &ft); BV_ANIM_TS(ft); long long fms = (long long)ft.tv_sec * 1000 + ft.tv_nsec / 1000000; float ph = (float)(fms % 700) / 700.f;
                    float hgt = (!isf && !isc && g_mk.ev[i].pat > 0) ? 0.22f + 0.2f * (float)g_mk.ev[i].pat : 1.f; ADDBOX(x0 - e, yb - e, z0 - e, x0 + 1.f + e, yb + hgt + e, z0 + 1.f + e, g_mk.ev[i].r, g_mk.ev[i].g, g_mk.ev[i].b, isf ? 1 : 0);
                    if (!isf && !isc && sc.box_n > 0) sc.box[sc.box_n - 1].wire = 3;   /* D196: poured water is a TRANSLUCENT box (the GPU shader blends it over what is behind it; the CPU fallback still draws it opaque: STOPGAP, remove when the OpenMP loop blends) */
                    if (isf) { for (int k = 0; k < 1; k++) { float ang = (float)k * 1.5707963f + ph * 6.2831853f * 0.5f, ox = 0.5f + 0.28f * cosf(ang), oz = 0.5f + 0.28f * sinf(ang), hh = 0.35f + 0.35f * (0.5f + 0.5f * sinf(ph * 6.2831853f + (float)k * 1.7f)); ADDBOX(x0 + ox - 0.12f, yb + 1.f, z0 + oz - 0.12f, x0 + ox + 0.12f, yb + 1.f + hh, z0 + oz + 0.12f, k % 2 ? 255 : 250, k % 2 ? 214 : 150, k % 2 ? 70 : 40, 1); }
                        ADDBOX(x0 + 0.38f, yb + 1.f, z0 + 0.38f, x0 + 0.62f, yb + 1.f + 0.55f + 0.25f * sinf(ph * 6.2831853f), z0 + 0.62f, 255, 240, 160, 1); }
                    else if (isc) { ADDBOX(x0 + 0.18f, yb + 1.f, z0 + 0.2f, x0 + 0.34f, yb + 1.f + 0.04f, z0 + 0.36f, 214, 76, 22, 1); }
                } else if (!strncmp(g_mk.ev[i].name, "crack:", 6)) {      /* BREAK DAMAGE (rmmc): crack:<1..3> = dark slits down all four faces from the top edge, and lines across the top, more and longer with each stage (thin boxes a hair outside the block) */
                    int st = atoi(g_mk.ev[i].name + 6); if (st < 1) st = 1; if (st > 3) st = 3; float x0 = (float)g_mk.ev[i].x, z0 = (float)g_mk.ev[i].y, yt = 1.0f + lift, e = 0.015f, w = 0.07f;
                    unsigned char cr = g_mk.ev[i].r, cg = g_mk.ev[i].g, cb = g_mk.ev[i].b;
                    #define CK_SLIT(u, len) do { \
                        ADDBOX(x0 + (u) - w / 2, yt - (len), z0 - e, x0 + (u) + w / 2, yt, z0, cr, cg, cb, 0); \
                        ADDBOX(x0 + (u) - w / 2, yt - (len), z0 + 1.f, x0 + (u) + w / 2, yt, z0 + 1.f + e, cr, cg, cb, 0); \
                        ADDBOX(x0 - e, yt - (len), z0 + (u) - w / 2, x0, yt, z0 + (u) + w / 2, cr, cg, cb, 0); \
                        ADDBOX(x0 + 1.f, yt - (len), z0 + (u) - w / 2, x0 + 1.f + e, yt, z0 + (u) + w / 2, cr, cg, cb, 0); } while (0)
                    CK_SLIT(0.33f, 0.40f); ADDBOX(x0 + 0.04f, yt, z0 + 0.5f - w / 2, x0 + 0.96f, yt + e, z0 + 0.5f + w / 2, cr, cg, cb, 0);
                    if (st >= 2) { CK_SLIT(0.68f, 0.60f); CK_SLIT(0.50f, 0.25f); ADDBOX(x0 + 0.5f - w / 2, yt, z0 + 0.04f, x0 + 0.5f + w / 2, yt + e, z0 + 0.96f, cr, cg, cb, 0); }
                    if (st >= 3) { CK_SLIT(0.15f, 0.75f); CK_SLIT(0.85f, 0.70f);
                        ADDBOX(x0 + 0.08f, yt - 0.38f, z0 - e, x0 + 0.92f, yt - 0.32f, z0, cr, cg, cb, 0); ADDBOX(x0 + 0.08f, yt - 0.38f, z0 + 1.f, x0 + 0.92f, yt - 0.32f, z0 + 1.f + e, cr, cg, cb, 0);
                        ADDBOX(x0 - e, yt - 0.38f, z0 + 0.08f, x0, yt - 0.32f, z0 + 0.92f, cr, cg, cb, 0); ADDBOX(x0 + 1.f, yt - 0.38f, z0 + 0.08f, x0 + 1.f + e, yt - 0.32f, z0 + 0.92f, cr, cg, cb, 0); }
                    #undef CK_SLIT
                } else
                ADDBOX(g_mk.ev[i].x + 0.15f, 1.0f + lift, g_mk.ev[i].y + 0.15f,
                       g_mk.ev[i].x + 0.85f, top + lift, g_mk.ev[i].y + 0.85f,
                       g_mk.ev[i].r, g_mk.ev[i].g, g_mk.ev[i].b, 0);
                }
                if (hm >= 0 && sc.box_n > 0) sc.box[sc.box_n - 1].model = hm;
                { char kd[24]; size_t kl = strcspn(g_mk.ev[i].name, ":"); if (kl > 23) kl = 23; memcpy(kd, g_mk.ev[i].name, kl); kd[kl] = 0; int f = -1; for (int k = 0; k < g_rb_nk; k++) if (!strcmp(g_rb_kind[k], kd)) f = k; if (f < 0 && g_rb_nk < 24) { f = g_rb_nk++; snprintf(g_rb_kind[f], 24, "%s", kd); g_rb_n[f] = 0; } if (f >= 0) g_rb_n[f] += sc.box_n - rb_b0; }
                /* 2026-12-24 (owner: "we can modify events"): a row with the two extra fields `fx fz` is drawn that many cells further along x and z (decimals): the boxes this event added are shifted, pivots too, so a driven car glides instead of hopping whole cells. Rows without them (every existing row) are untouched. */
                if (g_mk.ev[i].fx != 0.f || g_mk.ev[i].fz != 0.f || g_mk.ev[i].yaw != 0.f || g_mk.ev[i].fy != 0.f) for (int bi = rb_b0; bi < sc.box_n; bi++) { BvGpuBox *SB = &sc.box[bi]; SB->min_y += g_mk.ev[i].fy; SB->max_y += g_mk.ev[i].fy; SB->min_x += g_mk.ev[i].fx; SB->max_x += g_mk.ev[i].fx; SB->min_z += g_mk.ev[i].fz; SB->max_z += g_mk.ev[i].fz; SB->pv_x += g_mk.ev[i].fx; SB->pv_z += g_mk.ev[i].fz;
                    if (g_mk.ev[i].yaw != 0.f && SB->up_x == 0.f && SB->up_y == 0.f && SB->up_z == 0.f) { float psi = (g_mk.ev[i].yaw - 90.0f) * 0.017453293f; if (psi > 1e-4f || psi < -1e-4f) { SB->pv_x = g_mk.ev[i].x + 0.5f + g_mk.ev[i].fx; SB->pv_z = g_mk.ev[i].y + 0.5f + g_mk.ev[i].fz; SB->pv_y = psi; } } }   /* YAW (12th field): the mesh is built facing south (+z), so the turn is heading minus 90 degrees about the cell centre plus (fx, fz); the shader turns the ray (bv_raymarch.frag) */
            }
            if (sc.globe) {   /* GLOBE PIECES (2026-12-20, owner: the civ units walk on the planet). Measured: an event's boxes are placed at the flat desk's COLUMN height (y 53..90 on this page), so they hung in the sky. Per event group: its lowest box edge is its ground; move the group so that ground sits on the ball under the event's cell (ball top at that x,z, +3 for the land bump). Done AFTER the loop so no `continue` skips it. Upright boxes: right near the cursor top, they lean wrong toward the limb. */
                float gcx = sc.globe_c[0], gcy = sc.globe_c[1], gcz = sc.globe_c[2], gR = sc.globe_c[3];
                for (int bi = 0; bi < sc.box_n; bi++) { sc.box[bi].up_x = sc.box[bi].up_y = sc.box[bi].up_z = 0.f; sc.box[bi].pv_x = sc.box[bi].pv_y = sc.box[bi].pv_z = 0.f; }   /* upright unless a group below says otherwise */
                for (int gi = 0; gi < gl_n; gi++) {
                    int b0 = gl_b0[gi], b1 = gi + 1 < gl_n ? gl_b0[gi + 1] : sc.box_n;
                    if (b1 <= b0) continue;
                    float ex = (float)g_mk.ev[gi].x + 0.5f - gcx, ez = (float)g_mk.ev[gi].y + 0.5f - gcz, d2 = ex * ex + ez * ez, base = 1e9f;
                    for (int bi = b0; bi < b1; bi++) if (sc.box[bi].min_y < base) base = sc.box[bi].min_y;
                    float dy = d2 < gR * gR ? gcy + sqrtf(gR * gR - d2) + 3.0f - base - (float)g_mk.zoff : -1000.f;   /* every box is lifted by zoff again further down (D-zoff pass), so take it out here: this was the sky bug, measured 2026-12-20 */
                    for (int bi = b0; bi < b1; bi++) { sc.box[bi].min_y += dy; sc.box[bi].max_y += dy; }
                    if (d2 < gR * gR) {   /* ORIENTED: point along the ball normal at the cell; pivot = base centre of the piece (its y here is final minus the zoff lift added later, so add zoff). The shader turns the ray about the pivot. */
                        float ny = sqrtf(gR * gR - d2), il = 1.f / gR;
                        for (int bi = b0; bi < b1; bi++) { sc.box[bi].up_x = ex * il; sc.box[bi].up_y = ny * il; sc.box[bi].up_z = ez * il; sc.box[bi].pv_x = (float)g_mk.ev[gi].x + 0.5f; sc.box[bi].pv_y = gcy + ny + 3.0f;   /* same space as the final box base: dy already took zoff out and the later lift puts it back (3 free workers + my check, 2026-12-20: a +zoff here shifted every tilted piece sideways) */ sc.box[bi].pv_z = (float)g_mk.ev[gi].y + 0.5f; }
                    }
                }
            }
        }

        if (g_hero_present && camera_mode != 1) {
            int hm = -1;
            if (hero_phymoji_count > 0)
                hm = GPU_ADD_MODEL(g_hero_phymoji, hero_phymoji_count,
                                   hero_phymoji_max_lx, hero_phymoji_max_ly, hero_phymoji_max_lz);
            double hs = 0.9;
            if (sc.maker) { double hy = g_hero_y, base = 1.0; if (g_mk.side) { int dep = 0; base += mk_side_lift(g_hero_x, g_hero_y, &dep); hy = dep; } ADDBOX(g_hero_x+0.15, base, hy+0.15, g_hero_x+0.85, base + 1.6, hy+0.85, 200,90,60, 0); }      /* same box as a map event sprite; a side level lifts it onto the ground column */
            else
            ADDBOX(g_hero_x+0.5-hs/2.0, g_hero_z+0.0, g_hero_y+0.5-hs/2.0,
                   g_hero_x+0.5+hs/2.0, g_hero_z+hs,  g_hero_y+0.5+hs/2.0, 200,90,60, 0);
            if (hm >= 0) sc.box[sc.box_n-1].model = hm;
        }
        if (camera_mode == 2 && tp_collide > 0 && sc.grid && !sc.globe) {      /* THIRD-PERSON SPRING ARM. A globe skips this: the chord columns are not a floor. */
            double zo = sc.maker ? (double)sc.zoff : 0.0;      /* a maker (desk) map: the grid floor is level zoff but the eye is floor-relative, so test the eye in GRID levels (it was tested 8 levels too low in the rmmc trench, read as "inside the wall", and the arm pulled the camera onto the character; owner 2026-11-26) */
            double tgt[3] = { anchor_x - vox, 0.0, anchor_z - voy }, eyp[3] = { sc.eye[0], sc.eye[1] + zo, sc.eye[2] };
            int ft = bv_gpu_column_top(&sc, (int)floor(tgt[0]), (int)floor(tgt[2]));
            tgt[1] = ft >= 0 ? ft + 1.5 : eyp[1];
            double kept = bv_gpu_pull_in(&sc, tgt, eyp, 40);
            if (kept < 1.0) {
                fprintf(stderr, "tp_collide: eye (%.2f,%.2f,%.2f) was inside a solid block; pulled to (%.2f,%.2f,%.2f), kept %.0f%% of the distance\n", sc.eye[0], sc.eye[1], sc.eye[2], eyp[0], eyp[1], eyp[2], kept * 100.0);
                sc.eye[0] = (float)eyp[0]; sc.eye[1] = (float)(eyp[1] - zo); sc.eye[2] = (float)eyp[2];
                cam.eye.x = eyp[0] + vox; cam.eye.y = eyp[1] - zo; cam.eye.z = eyp[2] + voy;
            }
        }
        if (g_aim_on && sc.grid) {      /* AIM (D147): the screen-centre ray through the grid this frame RENDERS (after the camera is final), then a dark outline round the hit block in world cells */
            double azo = sc.maker ? (double)sc.zoff : 0.0;
            bv_aim_cast(sc.grid, sc.board_w, sc.board_h, sc.z_count, sc.maker, sc.eye[0], sc.eye[1] + azo, sc.eye[2], cam.forward.x, cam.forward.y, cam.forward.z, g_aim_reach, vox, voy, (int)azo);
            if (g_aim_hit) { ADDWIRE(g_aim_x - 0.01, g_aim_z - 0.01, g_aim_y - 0.01, g_aim_x + 1.01, g_aim_z + 1.01, g_aim_y + 1.01, 20, 20, 20); g_aim_wired = 1; }
        }
        /* See-through cutaway (owner 2026-10-27: "make the wall in front of the camera where the character is highly translucent so we can
         * see through the building"). view.pdl (this map) or #.desktop/hq_ui.pdl: view_cut_on=1, view_cut_alpha=<percent, default 30>,
         * view_cut_radius=<half-width of the wall face in tenths of a cell, default 80>, view_cut_depth=<cells toward the camera, default 12>, view_cut_base=<levels above the feet a column must reach to count as a wall, default 1; 0 = no height test>. Cells at or above the character's level inside a tube from the eye to the character
         * are blended by the GPU shader (u_cut*); off by default. The target is the hero when one is possessed, else the xelector (painted or emoji-tile map): in rpg-space the selector sits on the controlled character. */
        {
            /* the three keys are read from two files; look at them once a second, not every frame (a frame is a few ms, a read is a file open) */
            static int cut_con = 0, cut_ca = 30, cut_cr = 80, cut_cd = 12, cut_cb = 1; static struct timespec cut_t;
            struct timespec cn; clock_gettime(CLOCK_MONOTONIC, &cn);
            if (cut_t.tv_sec == 0 || (cn.tv_sec - cut_t.tv_sec) * 1000 + (cn.tv_nsec - cut_t.tv_nsec) / 1000000 >= 1000) {
                char cvp[PATH_BUF], chp[PATH_BUF]; snprintf(cvp, sizeof(cvp), "%s/pieces/system/view.pdl", focused_project_root);
                snprintf(chp, sizeof(chp), "%s/#.desktop/hq_ui.pdl", house_root);
                cut_t = cn;
                cut_con = read_kv_int(cvp, "view_cut_on", -1); if (cut_con < 0) cut_con = house_root[0] ? read_kv_int(chp, "view_cut_on", 0) : 0;
                cut_ca = 30; cut_cr = 80; cut_cd = 12; cut_cb = 1;
                if (cut_con > 0) {
                    cut_ca = read_kv_int(cvp, "view_cut_alpha", -1); if (cut_ca < 0) cut_ca = house_root[0] ? read_kv_int(chp, "view_cut_alpha", 30) : 30;
                    cut_cr = read_kv_int(cvp, "view_cut_radius", -1); if (cut_cr < 0) cut_cr = house_root[0] ? read_kv_int(chp, "view_cut_radius", 80) : 80;
                    cut_cd = read_kv_int(cvp, "view_cut_depth", -1); if (cut_cd < 0) cut_cd = house_root[0] ? read_kv_int(chp, "view_cut_depth", 12) : 12;
                    cut_cb = read_kv_int(cvp, "view_cut_base", -1); if (cut_cb < 0) cut_cb = house_root[0] ? read_kv_int(chp, "view_cut_base", 1) : 1;
                }
            }
            int con = cut_con;
            int ctx = -1, cty = -1;      /* pieces/system/cut_target.txt: the game says where the controlled character is (x= y= cell); it wins over the selector, which only follows the character sometimes */
            if (con > 0) { char ctp[PATH_BUF]; snprintf(ctp, sizeof(ctp), "%s/pieces/system/cut_target.txt", focused_project_root); ctx = read_kv_int(ctp, "x", -1); cty = read_kv_int(ctp, "y", -1); }
            if (con > 0 && camera_mode != 1 && (g_hero_present || g_xelector_present || (ctx >= 0 && cty >= 0))) {
                int ca = cut_ca, cr = cut_cr;
                ca = ca < 5 ? 5 : ca > 95 ? 95 : ca; cr = cr < 5 ? 5 : cr > 400 ? 400 : cr;
                double fy, ty;   /* feet and head height of the target */
                double tx, tz;
                if (ctx >= 0 && cty >= 0 && !g_hero_present) { tx = ctx + 0.5; tz = cty + 0.5; fy = 1.0; ty = 2.6; }      /* feet_guess only matters when the column lookup below finds nothing */
                else if (g_hero_present) { tx = g_hero_x + 0.5; tz = g_hero_y + 0.5; if (sc.maker) { fy = 1.0; ty = 2.6; } else { fy = g_hero_z; ty = g_hero_z + 0.9; } }
                else if (sc.maker) { tx = g_xelector_x + 0.5; tz = g_xelector_y + 0.5; fy = 1.0 + g_xelector_z; ty = 2.6 + g_xelector_z; }
                else { tx = g_xelector_x + 0.5; tz = g_xelector_y + 0.5; fy = g_xelector_z; ty = g_xelector_z + 0.85; }      /* emoji-tile boards (rpg-space bridge): the selector sits on the controlled character, its box stands on level g_xelector_z */
                sc.cut_on = 1; sc.cut_y = (int)floor(fy + 0.001);
                {   /* the floor the character really stands on (the selector height this game reports is not a world level: seen 9, 17, -7): one above the highest solid cell of its column. With a wrong floor the floor and a planet below were blended too. */
                    int top = bv_gpu_column_top(&sc, (int)floor(tx), (int)floor(tz));
                    if (top >= 0) sc.cut_y = top + 1;
                    {   /* one line a second to pieces/system/cut_debug.txt: what the cutaway saw (a debugging aid for a wrong floor) */
                        static struct timespec dbg_t; struct timespec dn; clock_gettime(CLOCK_MONOTONIC, &dn);
                        if (dbg_t.tv_sec == 0 || dn.tv_sec - dbg_t.tv_sec >= 1) { dbg_t = dn; char dp[PATH_BUF]; snprintf(dp, sizeof(dp), "%s/pieces/system/cut_debug.txt", focused_project_root);
                            FILE *df = fopen(dp, "w"); if (df) { fprintf(df, "target=%.2f,%.2f feet_guess=%.2f col=%d,%d column_top=%d cut_y=%d grid=%dx%dx%d legend_n=%d maker=%d zoff=%d hero=%d xel=%d,%d,%d\n", tx, tz, fy, (int)floor(tx), (int)floor(tz), top, sc.cut_y, sc.board_w, sc.board_h, sc.z_count, sc.legend_n, sc.maker, sc.zoff, g_hero_present, g_xelector_x, g_xelector_y, g_xelector_z); fclose(df); } }
                    }
                } sc.cut_pos[0] = (float)tx; sc.cut_pos[1] = (float)((fy + ty) / 2.0); sc.cut_pos[2] = (float)tz;
                sc.cut_r = cr / 10.0f; sc.cut_a = ca / 100.0f; sc.cut_depth = (float)(cut_cd < 1 ? 1 : cut_cd > 60 ? 60 : cut_cd); sc.cut_base = cut_cb < 0 ? 0 : cut_cb > 8 ? 8 : cut_cb;
            }
        }
        int tmpl_model[MAX_PHYMOJI_TEMPLATES];
        for (int t=0; t<MAX_PHYMOJI_TEMPLATES; t++) tmpl_model[t] = -1;
        for (int wi=0; wi<g_phymoji_world_entity_count; wi++) {
            PhymojiWorldEntity *we = &g_phymoji_world_entities[wi];
            double wsx=1.0, wsy=1.0, wsz=1.0; int cr=60,cg=140,cb=50;
            if (strcmp(we->entity_id, "tree_small")==0) wsy = 3.0;
            if (strcmp(we->entity_id, "chicken")==0) { wsx=wsy=wsz=0.6; cr=cg=cb=210; }
            int ti = we->template_idx, wm = -1;
            if (ti >= 0 && ti < MAX_PHYMOJI_TEMPLATES && ti < g_phymoji_template_count) {
                if (tmpl_model[ti] < 0) {
                    PhymojiTemplate *pt = &g_phymoji_templates[ti];
                    tmpl_model[ti] = GPU_ADD_MODEL(pt->voxels, pt->count, pt->max_lx, pt->max_ly, pt->max_lz);
                }
                wm = tmpl_model[ti];
            }
            ADDBOX(we->x+0.5-wsx/2.0, we->z+0.0, we->y+0.5-wsz/2.0,
                   we->x+0.5+wsx/2.0, we->z+wsy, we->y+0.5+wsz/2.0, cr,cg,cb, 0);
            if (wm >= 0) sc.box[sc.box_n-1].model = wm;
        }
        /* Move range finder (the REAL range; 2D only renders it - see
         * @.apps/piececraft-hq/RENDER-STANDARD.md). Drawn only while
         * move_range_matrix.txt exists, one wire cell per in-range (x,y,z) -
         * a true 3D diamond, so the placer/entity can move up and down - centred on the entity being moved
         * (xelector/hero only as a fallback). Esc/Enter delete the
         * file (bv_menu_input.c), which closes it. */
        if (g_xelector_present || g_hero_present) {
            BvRange rng;
            if (bvr_load(focused_project_root, &rng)) {
                int ox = g_xelector_present ? g_xelector_x : g_hero_x;
                int oy = g_xelector_present ? g_xelector_y : g_hero_y;
                int oz = g_xelector_present ? g_xelector_z : g_hero_z;
                bvr_origin(focused_project_root, &ox, &oy, &oz);   /* the moving entity */
                int R = (rng.nr > rng.nc ? rng.nr : rng.nc) / 2;   /* deepest level the matrix reaches */
                for (int dz = -R; dz <= R; dz++)
                    for (int dy = -(rng.nr / 2); dy <= rng.nr / 2; dy++)
                        for (int dx = -(rng.nc / 2); dx <= rng.nc / 2; dx++) {
                            if (!dx && !dy && !dz) continue;         /* the entity's own cell */
                            if (!bvr_has3(&rng, dx, dy, dz)) continue;
                            ADDWIRE_THIN(ox + dx + 0.04, oz + dz + 0.04, oy + dy + 0.04,
                                         ox + dx + 0.96, oz + dz + 0.96, oy + dy + 0.96,
                                         rstyle.range_rgb[0] * rstyle.range_dim,
                                         rstyle.range_rgb[1] * rstyle.range_dim,
                                         rstyle.range_rgb[2] * rstyle.range_dim);
                        }
            }
        }
        #undef GPU_ADD_MODEL
        #undef ADDWIRE_THIN
        #undef ADDWIRE
        #undef ADDBOX
        if (sc.maker && g_mk.zoff) {      /* everything stands on level zoff now, not level 0 */
            sc.eye[1] += (float)g_mk.zoff;
            for (int bi = 0; bi < sc.box_n; bi++) { sc.box[bi].min_y += (float)g_mk.zoff; sc.box[bi].max_y += (float)g_mk.zoff; }
        {   /* S2 (2026-12-21, D255, roadmap 5u): the EXACT EYE command. bv_state.txt cam_eye_x / cam_eye_y / cam_eye_z (decimals, the same coordinates scene_report scene_eye prints) override the eye of any mode, so a camera can sit 0.02 of a globe cell above a 1/512-cell frontier: the whole-number level, pan and the +-200 caps of camdir_op cannot. All three must be present (a missing one leaves the normal camera); remove the lines to go back. Written by camdir_op eye. */
            double ex = read_kv_double(state_path, "cam_eye_x", -1e30), ey = read_kv_double(state_path, "cam_eye_y", -1e30), ez = read_kv_double(state_path, "cam_eye_z", -1e30);
            if (ex > -1e29 && ey > -1e29 && ez > -1e29) {
                /* the other camera keys stay alive (owner 2026-12-21: "the rest of the camera is no longer working"): w a s d (cam_pan_x / cam_pan_z) move the eye by half its height above the ground per press, so the step shrinks as you zoom in; c v (cam_z_level, jump base -38) scale that height by 1.5 per level; yaw and pitch were never affected. The jump writes pan 0. */
                double fl = read_kv_double(state_path, "cam_eye_floor", 25.5), h = ey - fl; if (h < 0.0005) h = 0.0005;
                int kpx = read_kv_int(state_path, "cam_pan_x", 0), kpz = read_kv_int(state_path, "cam_pan_z", 0), klv = read_kv_int(state_path, "cam_z_level", -38);
                if (klv < -80) klv = -80; if (klv > 20) klv = 20;
                ex += kpx * h * 0.5; ez += kpz * h * 0.5; ey = fl + h * pow(1.5, (double)(klv + 38));
                sc.eye[0] = (float)ex; sc.eye[1] = (float)ey; sc.eye[2] = (float)ez;
            }
        }
        }
        if (vox || voy) {
            for (int bi = 0; bi < sc.box_n; bi++) {
                sc.box[bi].min_x -= (float)vox; sc.box[bi].max_x -= (float)vox;
                sc.box[bi].min_z -= (float)voy; sc.box[bi].max_z -= (float)voy;
                if (fabsf(sc.box[bi].pv_y) > 1e-4f || sc.box[bi].up_x != 0.f || sc.box[bi].up_y != 0.f || sc.box[bi].up_z != 0.f) { sc.box[bi].pv_x -= (float)vox; sc.box[bi].pv_z -= (float)voy; }   /* 2026-12-24: a turned box (a yawed car, a globe piece) rotates about its PIVOT: it must move with the box or the shader turns the ray about a point a whole crop away and the car vanishes */
            }
        }
        g_view_ox = vox; g_view_oy = voy; g_view_w = vww; g_view_h = vwh;
        if (sc.globe && g_mk.key[0]) {
            /* walker.txt is the ledger cell the step verb last reached. stake.txt is where that walk started. The body is a mark. The eye stays on the orbit set above so the yaw and pitch keys still move. */
            char wp[4500]; int wx = 0, wy = 0, have = 0;
            snprintf(wp, sizeof wp, "%s/walker.txt", g_mk.key);
            FILE *wf = fopen(wp, "r");
            if (wf && fscanf(wf, "%d %d", &wx, &wy) == 2) have = 1;
            if (wf) fclose(wf);
            float cx = sc.globe_c[0], cz = sc.globe_c[2], R = sc.globe_c[3];
            if (have && R > 1.f && sc.part_n < BV_GPU_MAX_PART) {
                float dx = (float)wx - cx, dz = (float)wy - cz, d2 = dx * dx + dz * dz;
                if (d2 < (R - 1.f) * (R - 1.f)) {
                    float d = sqrtf(d2), yy = sqrtf(R * R - d * d), inv = 1.f / R, pr = 3.5f;
                    float nx = dx * inv, ny = yy * inv, nz = dz * inv;
                    int pi = sc.part_n++;
                    sc.part_p[pi][0] = cx + nx * (R + pr * 0.5f);
                    sc.part_p[pi][1] = sc.globe_c[1] + ny * (R + pr * 0.5f);
                    sc.part_p[pi][2] = cz + nz * (R + pr * 0.5f);
                    sc.part_p[pi][3] = pr;
                    sc.part_c[pi][0] = 0.95f; sc.part_c[pi][1] = 0.15f; sc.part_c[pi][2] = 0.12f; sc.part_c[pi][3] = 1.f;
                }
            }
            snprintf(wp, sizeof wp, "%s/ship.txt", g_mk.key);
            wf = fopen(wp, "r");
            if (wf) {
                int hx, hy, nship = 0;
                while (nship < 4 && fscanf(wf, "%d %d", &hx, &hy) == 2 && sc.part_n < BV_GPU_MAX_PART) {
                    float dx = (float)hx - cx, dz = (float)hy - cz, d2 = dx * dx + dz * dz;
                    if (R > 1.f && d2 < (R - 1.f) * (R - 1.f)) {
                        float d = sqrtf(d2), yy = sqrtf(R * R - d * d), inv = 1.f / R, pr = 2.8f;
                        int pi = sc.part_n++;
                        sc.part_p[pi][0] = cx + dx * inv * (R + pr);
                        sc.part_p[pi][1] = sc.globe_c[1] + yy * inv * (R + pr);
                        sc.part_p[pi][2] = cz + dz * inv * (R + pr);
                        sc.part_p[pi][3] = pr;
                        sc.part_c[pi][0] = 0.75f; sc.part_c[pi][1] = 0.82f; sc.part_c[pi][2] = 0.95f; sc.part_c[pi][3] = 1.f;
                    }
                    nship++;
                }
                fclose(wf);
            }
            snprintf(wp, sizeof wp, "%s/stake.txt", g_mk.key);
            wf = fopen(wp, "r");
            int sx = 0, sy = 0;
            if (wf && fscanf(wf, "%d %d", &sx, &sy) == 2 && sc.part_n < BV_GPU_MAX_PART) {
                float dx = (float)sx - cx, dz = (float)sy - cz, d2 = dx * dx + dz * dz;
                if (R > 1.f && d2 < (R - 1.f) * (R - 1.f)) {
                    float d = sqrtf(d2), yy = sqrtf(R * R - d * d), inv = 1.f / R, pr = 2.2f;
                    int pi = sc.part_n++;
                    sc.part_p[pi][0] = cx + dx * inv * (R + pr);
                    sc.part_p[pi][1] = sc.globe_c[1] + yy * inv * (R + pr);
                    sc.part_p[pi][2] = cz + dz * inv * (R + pr);
                    sc.part_p[pi][3] = pr;
                    sc.part_c[pi][0] = 0.95f; sc.part_c[pi][1] = 0.85f; sc.part_c[pi][2] = 0.15f; sc.part_c[pi][3] = 1.f;
                }
            }
            if (wf) fclose(wf);
        }
        {   /* SCENE REPORT (2026-12-07, D225; the "scene-tree introspection" a test can read as TEXT): what this frame READ and DREW, so "does the engine see my event row" is one cat, not a guess from pixels.
             * pieces/display/scene_report.txt, rewritten each frame (one small file, no growth): the desk folder, the event rows read and how many of each kind (name up to the first ':'), the GPU boxes and models used
             * (the scene holds BV_GPU_MAX_BOX 128 boxes), the box cap hit, and the camera eye. Read by board_probe_op and by hand. */
            char rp[4400], rt[4400]; snprintf(rp, sizeof rp, "%s/pieces/display/scene_report.txt", project_root); snprintf(rt, sizeof rt, "%s.tmp", rp); FILE *rf = fopen(rt, "w");
            if (rf) { fprintf(rf, "desk=%s\nevents_read=%d\n", g_mk.key, g_mk.ev_n);
                char kn[24][24]; int kc[24], nk = 0; for (int i = 0; i < g_mk.ev_n; i++) { char kind[24]; const char *nm = g_mk.ev[i].name; size_t kl = strcspn(nm, ":"); if (kl > 23) kl = 23; memcpy(kind, nm, kl); kind[kl] = 0; int f = -1; for (int k = 0; k < nk; k++) if (!strcmp(kn[k], kind)) f = k; if (f < 0 && nk < 24) { f = nk++; snprintf(kn[f], 24, "%s", kind); kc[f] = 0; } if (f >= 0) kc[f]++; }
                for (int k = 0; k < nk; k++) fprintf(rf, "event_kind_%s=%d\n", kn[k], kc[k]);
                fprintf(rf, "gpu_boxes=%d\ngpu_box_cap=%d\ngpu_models=%d\ngpu_box_full=%d\nboxes_before_events=%d\n", sc.box_n, BV_GPU_MAX_BOX, sc.model_n, sc.box_n >= BV_GPU_MAX_BOX, g_rb_pre);
                fprintf(rf, "scene_eye=%.2f,%.2f,%.2f\nscene_globe_c=%.2f,%.2f,%.2f,%.2f\nscene_geo_frames=%d\n", sc.eye[0], sc.eye[1], sc.eye[2], sc.globe_c[0], sc.globe_c[1], sc.globe_c[2], sc.globe_c[3], sc.geo_nframe);   /* 2026-12-21: the eye and the globe in world space, so a camera for a globe page is computed, not guessed */
                for (int fk = 0; fk < sc.geo_nframe && fk < 48; fk++) fprintf(rf, "scene_frame_%d=up %.4f,%.4f,%.4f pv %.4f,%.4f,%.4f\n", fk, sc.geo_up[fk][0], sc.geo_up[fk][1], sc.geo_up[fk][2], sc.geo_pv[fk][0], sc.geo_pv[fk][1], sc.geo_pv[fk][2]);   /* diagnostics 2026-12-21: where the engine put each ANCHOR group (up = ball normal, pv = pivot; all 0 = not placed) */
                fputs(g_dbg_big, rf);
                fprintf(rf, "gpu_geo=%d\ngpu_geo_loaded=%d\ngpu_geo_dropped=%d\ngpu_geo_culled=%d\ngpu_geo_cap=%d\ngpu_part=%d\ngpu_part_emitters=%d\ngpu_part_cap=%d\n", sc.geo_n, g_geo_n, g_geo_dropped, g_geo_culled, BV_GPU_MAX_GEO, sc.part_n, g_part_n, BV_GPU_MAX_PART);   /* TRUE GEOMETRY: shapes handed to the GPU this frame / loaded from the desk geom3d.txt */
                for (int k = 0; k < g_rb_nk; k++) fprintf(rf, "boxes_by_kind_%s=%d\n", g_rb_kind[k], g_rb_n[k]); fprintf(rf, "events_looked_at=%d\nevent_budget_hit=%d\n", g_rb_seen, g_rb_seen < g_mk.ev_n);
                fprintf(rf, "sky_layer_on=%d\nsky_layer_y=%g\nsky_layer_pct=%d\nsky_layers=%d\n", sc.cloud_on, sc.cloud_y, sc.cloud_pct, sc.cl_n);
                fprintf(rf, "globe=%d\nglobe_r=%g\nwalker_body=%d\n", sc.globe, sc.globe_c[3], sc.part_n);
                fprintf(rf, "mesh_on=%d\nmesh_gpu_ver=%u\nmesh_key=%s\nmesh_pos=%.2f,%.2f,%.2f\nmesh_in_scene=%d\n", g_mesh.on, g_mesh.gpu_ver, g_mesh.key, g_mesh.x, g_mesh.y, g_mesh.z, sc.mesh_blob != NULL); fprintf(rf, "mesh_inst=%d\nmesh_slot=%g,%g,%g\nmesh_board_h=%g\n", g_mesh.ninst, g_mesh.slot_pitch, g_mesh.slot_n, g_mesh.slot_hw, g_mesh.board_h); fprintf(rf, "eye=%.2f,%.2f,%.2f\n", cam.eye.x, cam.eye.y, cam.eye.z); fclose(rf); rename(rt, rp); } }
        if (g_mesh.on && g_mesh.blob && g_mesh.len >= 40) {      /* MESH PIECE (load_mesh_piece): the feet stand at pos_z, so the mesh origin sits scale * (grid minimum y) below that */
            unsigned bu = (unsigned)g_mesh.blob[28] | ((unsigned)g_mesh.blob[29] << 8) | ((unsigned)g_mesh.blob[30] << 16) | ((unsigned)g_mesh.blob[31] << 24); float bmin_y; memcpy(&bmin_y, &bu, 4);
            sc.mesh_blob = g_mesh.blob; sc.mesh_len = g_mesh.len; sc.mesh_ver = g_mesh.gpu_ver;
            sc.mesh_pos[0] = g_mesh.x; sc.mesh_pos[1] = g_mesh.z - bmin_y * g_mesh.scale; sc.mesh_pos[2] = g_mesh.y;
            sc.mesh_scale = g_mesh.scale; sc.mesh_yaw = g_mesh.yaw_deg * 3.14159265f / 180.0f; for (int ci = 0; ci < 3; ci++) { sc.mesh_col[ci] = g_mesh.col[ci]; sc.mesh_col1[ci] = g_mesh.gcol[0][ci]; sc.mesh_col2[ci] = g_mesh.gcol[1][ci]; sc.mesh_col3[ci] = g_mesh.gcol[2][ci]; for (int xi = 0; xi < 4; xi++) sc.mesh_colx[xi][ci] = g_mesh.gcol[3 + xi][ci]; }
            sc.mesh_slot[0] = g_mesh.slot_pitch; sc.mesh_slot[1] = g_mesh.slot_n; sc.mesh_slot[2] = g_mesh.slot_hw;
            if (g_mesh.ninst > 0 || g_mesh.slot_n > 1.5f || g_mesh.board_h > 0.0f) {      /* MESH INSTANCES (2026-12-23): instance 0 = the primary (pos_x, pos_y ... of mesh.txt), 1..n = the inst<k> lines. The body stands on the floor at z; a skateboard (board_h mesh units, built under the feet) lifts it, so a body with no board is lowered by board_h */
                int n = 0; float by = bmin_y * g_mesh.scale, bhs = g_mesh.board_h * g_mesh.scale;
                for (int i = 0; i <= g_mesh.ninst && n < 9; i++) {
                    float x0, y0, z0, yw, slot, board, cc[3][3];
                    if (i == 0) { x0 = g_mesh.x; y0 = g_mesh.y; z0 = g_mesh.z; yw = g_mesh.yaw_deg; slot = 0.0f; board = g_mesh.board0; for (int k = 0; k < 3; k++) { cc[0][k] = g_mesh.col[k]; cc[1][k] = g_mesh.gcol[0][k]; cc[2][k] = g_mesh.gcol[1][k]; } }
                    else { const float *v = g_mesh.inst[i - 1]; x0 = v[0]; y0 = v[1]; z0 = v[2]; yw = v[3]; slot = v[4]; board = v[5]; for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++) cc[c][k] = v[6 + c * 3 + k] / 255.0f; }
                    if (camera_mode == 1 && g_fp_head_ok && g_fp_age <= 2 && fabsf(x0 - (float)g_fp_head[0]) < 0.7f && fabsf(y0 - (float)g_fp_head[2]) < 0.7f) continue;   /* first person: the eye is inside the possessed body, so its MakeHuman mesh twin is not drawn (it filled the view with sky from inside its head) */
                    sc.mesh_ipos[n][0] = x0; sc.mesh_ipos[n][1] = z0 - by - (board > 0.5f ? 0.0f : bhs); sc.mesh_ipos[n][2] = y0; sc.mesh_ipos[n][3] = g_mesh.scale;
                    sc.mesh_iyaw[n] = yw * 3.14159265f / 180.0f; sc.mesh_iinfo[n][0] = slot; sc.mesh_iinfo[n][1] = board; sc.mesh_iinfo[n][2] = 0.0f; sc.mesh_iinfo[n][3] = 0.0f;
                    for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++) sc.mesh_icol[n][c][k] = cc[c][k];
                    n++;
                }
                sc.mesh_ninst = n;
            }
        }
        if (bv_gpu_raymarch(&sc, g_fbuf) == 0) gpu_done = 1;
        else fprintf(stderr, "bv_render_3d: GPU backend failed, using CPU\n");
        g_prof_gpu_ms = bv_now_ms_() - gpu_t0;
    }
#endif
    if (!gpu_done) {
    #pragma omp parallel for schedule(dynamic, 4)
    for (int sy = 0; sy < g_fh; sy += g_lod_step) {
        for (int sx = 0; sx < g_fw; sx += g_lod_step) {
            /* sample the block centre so the coarse frame keeps the
             * same field of view (no-op when g_lod_step == 1) */
            /* Same horizontal flip as the GPU ray: desk +x is screen-right. */
            double a = (g_fw / 2.0 - (sx + (g_lod_step - 1) * 0.5)) / cam.focal;
            double b = (g_fh / 2.0 - (sy + (g_lod_step - 1) * 0.5)) / cam.focal;
            Vec3 ray_dir = v3_norm(v3_add(cam.forward, v3_add(v3_scale(cam.right, a), v3_scale(cam.up, b))));

            double ox = cam.eye.x, oy = cam.eye.y, oz = cam.eye.z;
            double dirx = ray_dir.x, diry = ray_dir.y, dirz = ray_dir.z;

            double best_t = 1e18;
            int best_face = -1;
            char best_glyph = 0;
            int is_cube = 0;
            int entity_hit_idx = -1;
            int is_xelector_hit = 0;
            int is_hero_hit = 0;
            int hero_phymoji_voxel_idx = -1;
            int phy_wentity_idx = -1;
            int phy_wentity_voxel_idx = -1;
            unsigned char hero_phy_r = 0, hero_phy_g = 0, hero_phy_b = 0;
            unsigned char went_r = 0, went_g = 0, went_b = 0;
            int is_sun_hit = 0, is_moon_hit = 0;
            int shadow_row = -1, shadow_col = -1, shadow_lvl = -1;

            /* REAL, NEW 2026-08-04 - sun/moon as real visible objects
             * (direct instruction: "is sun a real thing with object
             * and light rays... that's how moon and mars will be
             * traveled too"). Real small solid box at their own real,
             * continuously-updated orbital position (pieces/sun_01,
             * pieces/moon_01 - pc_clock_daemon.c's own real write).
             * Same real unconditional-per-pixel test class as the
             * xelector marker just below - at most two real bodies
             * right now, genuinely cheap. Real light RAYS (actual
             * shadow casting) are explicitly NOT built yet - xyz-ngn-
             * plan.md §5 flags that as later, real, separately-costed
             * work, not silently implied by "an object now exists". */
            if (sun_body.present) {
                double sx0 = sun_body.x - 2.0, sx1 = sun_body.x + 2.0;
                double sy0 = sun_body.y - 2.0, sy1 = sun_body.y + 2.0;
                double sz0 = sun_body.z - 2.0, sz1 = sun_body.z + 2.0;
                double t; int face;
                if (ray_aabb_hit_3d(ox, oy, oz, dirx, diry, dirz, sx0, sx1, sy0, sy1, sz0, sz1, &t, &face)
                    && t < best_t) {
                    best_t = t; best_face = face; is_cube = 0; entity_hit_idx = -1;
                    is_xelector_hit = 0; is_hero_hit = 0; hero_phymoji_voxel_idx = -1;
                    phy_wentity_idx = -1; phy_wentity_voxel_idx = -1;
                    is_sun_hit = 1; is_moon_hit = 0;
                }
            }
            if (moon_body.present) {
                double mx0 = moon_body.x - 1.2, mx1 = moon_body.x + 1.2;
                double my0 = moon_body.y - 1.2, my1 = moon_body.y + 1.2;
                double mz0 = moon_body.z - 1.2, mz1 = moon_body.z + 1.2;
                double t; int face;
                if (ray_aabb_hit_3d(ox, oy, oz, dirx, diry, dirz, mx0, mx1, my0, my1, mz0, mz1, &t, &face)
                    && t < best_t) {
                    best_t = t; best_face = face; is_cube = 0; entity_hit_idx = -1;
                    is_xelector_hit = 0; is_hero_hit = 0; hero_phymoji_voxel_idx = -1;
                    phy_wentity_idx = -1; phy_wentity_voxel_idx = -1;
                    is_sun_hit = 0; is_moon_hit = 1;
                }
            }

            /* Coarse board-bbox test, hoisted ABOVE the board-adjacent
             * foreground tests (xelector / hero / world entities /
             * generic entities). Those objects all sit inside the
             * board's own bounding box, so a ray that misses the board
             * bbox misses all of them too - gating them here skips
             * ~8-10 per-pixel ray/AABB tests for every sky ray (~40%
             * of this loop's cost, profiled 2026-09-09). Sun/moon (sky
             * objects) and the legend cube (at -1..0, outside the
             * board) stay unconditional. Also yields board_exit_t for
             * the DDA's A&W volume clamp below. */
            int board_bbox_hit = 0;
            double board_exit_t = 1e18;
            {
                double t; int face;
                if (ray_aabb_hit_3d(ox, oy, oz, dirx, diry, dirz,
                                     0.0, (double)board_w, board_bbox_y0, board_bbox_y1, 0.0, (double)board_h,
                                     &t, &face)) {
                    board_bbox_hit = 1;
                    double ex = 1e18;
                    if (fabs(dirx) > 1e-12) { double a0=(0.0-ox)/dirx, a1=((double)board_w-ox)/dirx; double m=(a0>a1)?a0:a1; if (m<ex) ex=m; }
                    if (fabs(diry) > 1e-12) { double a0=(board_bbox_y0-oy)/diry, a1=(board_bbox_y1-oy)/diry; double m=(a0>a1)?a0:a1; if (m<ex) ex=m; }
                    if (fabs(dirz) > 1e-12) { double a0=(0.0-oz)/dirz, a1=((double)board_h-oz)/dirz; double m=(a0>a1)?a0:a1; if (m<ex) ex=m; }
                    board_exit_t = ex;
                }
            }

            /* Xelector marker - see load_xelector()'s own header
             * comment (2026-08-03 fix). Tested unconditionally, same
             * cost class as the entity-box test just below - at most
             * one real xelector exists per host. A real, slightly-
             * larger-than-entity footprint (0.15-0.85, vs entities'
             * 0.25-0.75) so it reads as visually distinct from any
             * entity standing at the same cell, not a same-size twin. */
            /* REAL FIX 2026-08-04, direct user report ("1st person cam
             * is 'in player' and all i can see is xelector color"):
             * mode 1's own eye position IS the xelector/hero anchor
             * position exactly (build_camera()'s camera_mode==1 branch)
             * - rendering the xelector's own marker box unconditionally
             * meant first-person was always looking at the INSIDE of
             * its own marker, filling the whole view with its flat
             * color. Real fix: skip the xelector's own marker specifically
             * in mode 1 (you ARE it, seeing it from outside makes no
             * sense there) - modes 2/3/4 are real external views and
             * correctly keep showing it. */
            if (board_bbox_hit && g_xelector_present && camera_mode != 1) {
                double xx0 = g_xelector_x + 0.15, xx1 = g_xelector_x + 0.85;
                double xz0 = g_xelector_y + 0.15, xz1 = g_xelector_y + 0.85;
                double xy0 = g_xelector_z + 0.15, xy1 = g_xelector_z + 0.85;
                double t; int face;
                if (ray_aabb_hit_3d(ox, oy, oz, dirx, diry, dirz,
                                     xx0, xx1, xy0, xy1, xz0, xz1, &t, &face)
                    && t < best_t) {
                    best_t = t; best_face = face; is_cube = 0; entity_hit_idx = -1; is_xelector_hit = 1; is_hero_hit = 0; hero_phymoji_voxel_idx = -1; phy_wentity_idx = -1; phy_wentity_voxel_idx = -1; is_sun_hit = 0; is_moon_hit = 0;
                }
            }

            /* Real hero phymoji rendering - see load_phymoji_asset()/
             * test_phymoji_hit()'s own header comments (2026-08-04,
             * phymoji.md). World footprint: 0.9x0.9x0.9 world units
             * (same overall size the OLD flat marker box used, now
             * filled with real generated voxel detail instead of a
             * flat color) - centered on the hero's own (x,y) cell,
             * standing on the ground at hero_z. Falls back to the OLD
             * flat marker box (is_hero_hit path, below) if no real
             * asset has been generated yet - honest, graceful, not a
             * silent invisible failure. */
            /* Same real "you ARE the anchor in mode 1" fix as the
             * xelector marker just above - the hero's own phymoji box
             * is centered on the exact same anchor position mode 1's
             * eye sits at. */
            if (board_bbox_hit && g_hero_present && hero_phymoji_count > 0 && camera_mode != 1) {
                double world_size = 0.9;
                double wx0 = g_hero_x + 0.5 - world_size / 2.0;
                double wy0 = g_hero_z + 0.0;
                double wz0 = g_hero_y + 0.5 - world_size / 2.0;
                /* PERFORMANCE FIX 2026-08-04 (direct user report: real
                 * slowdown after phymoji landed): the real per-voxel
                 * loop below (up to hero_phymoji_count real AABB tests,
                 * e.g. ~96) was running for EVERY pixel of the frame
                 * unconditionally, even pixels nowhere near the hero -
                 * that's the actual regression, not OpenMP/empty-space-
                 * skip breaking. Real fix: one cheap coarse box test
                 * against the hero's own OUTER world bounding box first
                 * (same ray_aabb_hit_3d() primitive, ONE call) - only
                 * pay the real per-voxel cost on pixels that already
                 * hit the coarse box. */
                double coarse_t; int coarse_face;
                if (ray_aabb_hit_3d(ox, oy, oz, dirx, diry, dirz,
                                     wx0, wx0 + world_size, wy0, wy0 + world_size, wz0, wz0 + world_size,
                                     &coarse_t, &coarse_face)
                    && coarse_t < best_t) {
                    double t; int face; unsigned char pr, pg, pb;
                    if (test_phymoji_hit(ox, oy, oz, dirx, diry, dirz, wx0, wy0, wz0,
                                          world_size, world_size, world_size,
                                          hero_phymoji_max_lx, hero_phymoji_max_ly, hero_phymoji_max_lz,
                                          g_hero_phymoji_columns, g_hero_phymoji_column_count, g_hero_phymoji_col_grid, &t, &face, &pr, &pg, &pb)
                        && t < best_t) {
                        best_t = t; best_face = face; is_cube = 0; entity_hit_idx = -1; is_xelector_hit = 0;
                        is_hero_hit = 1; hero_phymoji_voxel_idx = 1; phy_wentity_idx = -1; phy_wentity_voxel_idx = -1;
                        is_sun_hit = 0; is_moon_hit = 0;
                        hero_phy_r = pr; hero_phy_g = pg; hero_phy_b = pb;
                    }
                }
            } else if (board_bbox_hit && g_hero_present && camera_mode != 1) {
                /* Real, honest fallback - see this block's own header
                 * comment. Same flat marker box as before phymoji
                 * existed. */
                double hx0 = g_hero_x + 0.2, hx1 = g_hero_x + 0.8;
                double hz0 = g_hero_y + 0.2, hz1 = g_hero_y + 0.8;
                double hy0 = g_hero_z + 0.0, hy1 = g_hero_z + 0.9;
                double t; int face;
                if (ray_aabb_hit_3d(ox, oy, oz, dirx, diry, dirz,
                                     hx0, hx1, hy0, hy1, hz0, hz1, &t, &face)
                    && t < best_t) {
                    best_t = t; best_face = face; is_cube = 0; entity_hit_idx = -1; is_xelector_hit = 0;
                    is_hero_hit = 1; hero_phymoji_voxel_idx = -1; phy_wentity_idx = -1; phy_wentity_voxel_idx = -1; is_sun_hit = 0; is_moon_hit = 0;
                }
            }

            /* Real world-placed phymoji entities (trees, phymoji.md
             * §4b/§5's own resolved decision - "switch trees to real
             * entities now"). Same real coarse-box-then-per-voxel
             * pattern the hero uses just above (this file's own
             * 2026-08-04 perf fix header comment) - cheap for pixels
             * nowhere near any tree, real per-voxel detail for pixels
             * that are. World footprint: 1x3x1 world units (a tree
             * spans roughly 3 vertical blocks - trunk + canopy - not a
             * single hero-sized cube), standing on the ground at the
             * entity's own real placed z. */
            if (board_bbox_hit) for (int wi = 0; wi < g_phymoji_world_entity_count; wi++) {
                PhymojiWorldEntity *we = &g_phymoji_world_entities[wi];
                PhymojiTemplate *wt = &g_phymoji_templates[we->template_idx];
                /* REAL FIX 2026-08-04: world footprint now varies by
                 * real entity type instead of a single hardcoded
                 * "1x3x1 tree" box for every world entity - the newly
                 * added chicken (a real small animal, direct
                 * instruction "give the chicken ... just to walk
                 * randomly") would otherwise get squeezed into a tree's
                 * own tall, narrow box. */
                double wsx = 1.0, wsy = 1.0, wsz = 1.0;
                if (strcmp(we->entity_id, "tree_small") == 0) wsy = 3.0;
                if (strcmp(we->entity_id, "chicken") == 0) { wsx = 0.6; wsy = 0.6; wsz = 0.6; }
                double wx0 = we->x + 0.5 - wsx / 2.0;
                double wy0 = we->z + 0.0;
                double wz0 = we->y + 0.5 - wsz / 2.0;
                double coarse_t; int coarse_face;
                if (ray_aabb_hit_3d(ox, oy, oz, dirx, diry, dirz,
                                     wx0, wx0 + wsx, wy0, wy0 + wsy, wz0, wz0 + wsz,
                                     &coarse_t, &coarse_face)
                    && coarse_t < best_t) {
                    double t; int face; unsigned char pr, pg, pb;
                    if (test_phymoji_hit(ox, oy, oz, dirx, diry, dirz, wx0, wy0, wz0,
                                          wsx, wsy, wsz,
                                          wt->max_lx, wt->max_ly, wt->max_lz,
                                          wt->columns, wt->column_count, wt->col_grid, &t, &face, &pr, &pg, &pb)
                        && t < best_t) {
                        best_t = t; best_face = face; is_cube = 0; entity_hit_idx = -1; is_xelector_hit = 0;
                        is_hero_hit = 0; hero_phymoji_voxel_idx = -1;
                        phy_wentity_idx = wi; phy_wentity_voxel_idx = 1;
                        is_sun_hit = 0; is_moon_hit = 0;
                        went_r = pr; went_g = pg; went_b = pb;
                    }
                }
            }

            /* Legend cube test - fixed AABB, always tested. */
            {
                double t; int face;
                if (ray_aabb_hit_3d(ox, oy, oz, dirx, diry, dirz,
                                     cube_x0, cube_x1, cube_y0, cube_y1, cube_z0, cube_z1, &t, &face)
                    && t < best_t) {
                    best_t = t; best_face = face; is_cube = 1; is_xelector_hit = 0; is_hero_hit = 0; hero_phymoji_voxel_idx = -1; phy_wentity_idx = -1; phy_wentity_voxel_idx = -1; is_sun_hit = 0; is_moon_hit = 0;
                }
            }

            /* Entity tests - part 1, untextured solid-color boxes (see
             * load_entities()'s own header comment). Small box centered
             * within its own cell (0.25-0.75 footprint, full height 0-1)
             * so it reads as a distinct object standing on the terrain,
             * not just another full-cell block. Cheap - at most a
             * handful of entities exist (6 units today), a fixed-size
             * loop here costs far less than the per-cell DDA itself. */
            if (board_bbox_hit) for (int ei = 0; ei < g_entity_count; ei++) {
                double ex0 = g_entities[ei].pos_x + 0.25, ex1 = g_entities[ei].pos_x + 0.75;
                double ez0 = g_entities[ei].pos_y + 0.25, ez1 = g_entities[ei].pos_y + 0.75;
                double t; int face;
                if (ray_aabb_hit_3d(ox, oy, oz, dirx, diry, dirz,
                                     ex0, ex1, 0.0, 1.0, ez0, ez1, &t, &face)
                    && t < best_t) {
                    best_t = t; best_face = face; is_cube = 0; entity_hit_idx = ei; is_xelector_hit = 0; is_hero_hit = 0; hero_phymoji_voxel_idx = -1; phy_wentity_idx = -1; phy_wentity_voxel_idx = -1; is_sun_hit = 0; is_moon_hit = 0;
                }
            }

            /* (board_bbox_hit + board_exit_t computed above, hoisted so
             * the board-adjacent foreground tests can gate on it too.) */

            /* Board cells - REAL 2-AXIS grid DDA over (col,row), same
             * real Amanatides-Woo structure/cost as the ORIGINAL
             * single-slice version, restored 2026-08-03 as a real perf
             * fix (direct user report: "the render is super slow
             * compared to civ/mutaclysm" - see mc-speed-algos.md for
             * the full writeup). The naive 3-axis (col,row,lvl) walk
             * this replaced was CORRECT but slow: every column got
             * stepped through level-by-level even across large uniform
             * runs of air or stone. Real fix: col_top/col_bottom/
             * col_solid (precomputed once per frame, above) already
             * know each column's real solid extent - a VERIFIED
             * gap-free column (col_solid==1, true for every column in
             * today's world-gen) tests as ONE merged box, no inner
             * loop at all. A column that genuinely has a gap
             * (col_solid==0 - impossible today, real once Phase 2
             * mining exists) falls back to a true per-voxel walk, but
             * ONLY across that specific column's own real solid range,
             * not the whole grid - correct and fast in both cases, and
             * this can never render a real gap as solid, per the
             * col_solid check's own purpose. `lvl` is set to the REAL
             * entered Z on a hit (needed for correct texture UV/
             * selector-highlight below) - either the exact voxel hit
             * in the fallback path, or the ray's own real world-Y at
             * the merged-box hit point in the fast path (clamped into
             * the column's real solid range). */
            int col = (int)floor(ox), row = (int)floor(oz);
            int lvl = 0;
            if (board_bbox_hit) {
            int step_col = (dirx > 1e-12) ? 1 : (dirx < -1e-12 ? -1 : 0);
            int step_row = (dirz > 1e-12) ? 1 : (dirz < -1e-12 ? -1 : 0);
            double t_delta_x = (fabs(dirx) > 1e-12) ? fabs(1.0 / dirx) : 1e18;
            double t_delta_z = (fabs(dirz) > 1e-12) ? fabs(1.0 / dirz) : 1e18;
            double t_max_x = (step_col > 0) ? ((col + 1) - ox) / dirx : (step_col < 0 ? (col - ox) / dirx : 1e18);
            double t_max_z = (step_row > 0) ? ((row + 1) - oz) / dirz : (step_row < 0 ? (row - oz) / dirz : 1e18);

            int max_steps = frame_max_steps;
            for (int steps = 0; steps < max_steps; steps++) {
                if (col >= 0 && col < board_w && row >= 0 && row < board_h && col_top[row][col] >= col_bottom[row][col]) {
                    if (col_solid[row][col]) {
                        /* FAST PATH: one merged-box test, O(1). */
                        double t; int face;
                        if (ray_aabb_hit_3d(ox, oy, oz, dirx, diry, dirz,
                                             (double)col, (double)col + 1.0,
                                             (double)col_bottom[row][col], (double)col_top[row][col] + 1.0,
                                             (double)row, (double)row + 1.0,
                                             &t, &face) && t < best_t) {
                            double hit_y = oy + t * diry;
                            int entered_lvl = (int)floor(hit_y);
                            if (entered_lvl < col_bottom[row][col]) entered_lvl = col_bottom[row][col];
                            if (entered_lvl > col_top[row][col]) entered_lvl = col_top[row][col];
                            char g = board3d[entered_lvl][row][col];
                            best_t = t; best_face = face; best_glyph = g; is_cube = 0; entity_hit_idx = -1; is_xelector_hit = 0; is_hero_hit = 0; hero_phymoji_voxel_idx = -1; phy_wentity_idx = -1; phy_wentity_voxel_idx = -1; is_sun_hit = 0; is_moon_hit = 0; shadow_row = row; shadow_col = col;
                            lvl = entered_lvl;
                        }
                    } else {
                        /* SLOW FALLBACK: real per-voxel walk, but only
                         * across THIS column's own real solid range -
                         * never the full 0..z_count grid. */
                        for (int test_lvl = col_bottom[row][col]; test_lvl <= col_top[row][col]; test_lvl++) {
                            char g = board3d[test_lvl][row][col];
                            if (voxel_is_air(g)) continue;
                            double t; int face;
                            if (ray_aabb_hit_3d(ox, oy, oz, dirx, diry, dirz,
                                                 (double)col, (double)col + 1.0,
                                                 (double)test_lvl, (double)test_lvl + 1.0,
                                                 (double)row, (double)row + 1.0,
                                                 &t, &face) && t < best_t) {
                                best_t = t; best_face = face; best_glyph = g; is_cube = 0; entity_hit_idx = -1; is_xelector_hit = 0; is_hero_hit = 0; hero_phymoji_voxel_idx = -1; phy_wentity_idx = -1; phy_wentity_voxel_idx = -1; is_sun_hit = 0; is_moon_hit = 0; shadow_row = row; shadow_col = col;
                                lvl = test_lvl;
                            }
                        }
                    }
                }
                /* Once we have ANY hit, no cell further along the ray
                 * (beyond this DDA step) can be closer - safe to stop
                 * once the DDA's own next step distance exceeds it. */
                double next_t = (t_max_x < t_max_z) ? t_max_x : t_max_z;
                if (best_t < 1e17 && next_t > best_t) break;
                /* A&W volume clamp: once the ray has crossed the board
                 * bbox's far side, no remaining (col,row) cell can be a
                 * real hit - stop. This is the EXIT t (always >= the
                 * entry t), so a ray approaching from far outside the
                 * board still traverses the whole interior first - it
                 * does NOT have the "disappearing at distance" bug the
                 * old margin-check had (that one broke on the ENTRY
                 * side). Kills the ~90-step empty tail-walk that every
                 * grazing/sky ray used to pay. */
                if (next_t > board_exit_t) break;
                if (t_max_x < t_max_z) { col += step_col; t_max_x += t_delta_x; }
                else { row += step_row; t_max_z += t_delta_z; }
            }
            } /* end if (board_bbox_hit) */

            if (best_t >= 1e17) continue; /* sky, already cleared */

            unsigned char r, g, bl;
            if (is_sun_hit) {
                /* Real, bright, self-lit disc - a real light SOURCE
                 * shouldn't be darkened by the very light level it's
                 * causing, so this deliberately skips the real ground-
                 * light multiplier applied at the very end of this
                 * loop (that multiplier only darkens, never brightens,
                 * so a value already at 255 stays visually full either
                 * way - noted here for real clarity, not because it's
                 * currently a visible bug). */
                r = 255; g = 220; bl = 120;
            } else if (is_moon_hit) {
                r = 210; g = 210; bl = 225; /* real, cooler/dimmer pale tone */
            } else if (phy_wentity_idx >= 0 && phy_wentity_voxel_idx >= 0) {
                /* Real world-placed phymoji entity color (trees) - same
                 * real per-column baked color + face-darken pattern the
                 * hero block just below uses (2026-08-04 column-index
                 * perf fix - see build_phymoji_columns()'s own header
                 * comment - color now comes straight from
                 * test_phymoji_hit()'s own real column lookup, not a
                 * flat-array voxel index). */
                r = went_r; g = went_g; bl = went_b;
                if (best_face != 3) { r = (unsigned char)(r * 3 / 4); g = (unsigned char)(g * 3 / 4); bl = (unsigned char)(bl * 3 / 4); }
            } else if (is_hero_hit && hero_phymoji_voxel_idx >= 0) {
                /* Real phymoji voxel color (2026-08-04, phymoji.md) -
                 * the ACTUAL generated, depth-attenuated color for the
                 * specific voxel this ray hit, not a flat placeholder.
                 * A face-based darken still applies (matches every
                 * other solid entity in this file, e.g. the legend
                 * cube/generic entities below) since the generator
                 * bakes FRONT-facing depth attenuation but real per-
                 * face lighting (which side is lit) is still a render-
                 * time concern, same as everywhere else in this file. */
                r = hero_phy_r; g = hero_phy_g; bl = hero_phy_b;
                if (best_face != 3) { r = (unsigned char)(r * 3 / 4); g = (unsigned char)(g * 3 / 4); bl = (unsigned char)(bl * 3 / 4); }
            } else if (is_hero_hit) {
                /* Real, honest fallback (no generated asset yet) - the
                 * OLD flat placeholder color, see load_hero()'s own
                 * header comment for the original "i still dont see
                 * player-avatar" fix this traces back to. */
                if (best_face == 3) { r = 255; g = 220; bl = 177; }  /* top: light skin tone */
                else                { r = 200; g = 90;  bl = 60;  } /* sides/bottom: warm shirt-red */
            } else if (is_xelector_hit) {
                /* Bright, unmistakable solid cyan/yellow marker - not
                 * meant to look like real terrain/entity texture, a
                 * pure UI cursor indicator. Slightly darker on non-top
                 * faces so it still reads as a real 3D box, not a flat
                 * decal. */
                if (best_face == 3) { r = 255; g = 255; bl = 60; }   /* top: bright yellow */
                else                { r = 60;  g = 220; bl = 220; } /* sides/bottom: cyan */
            } else if (is_cube) {
                switch (best_face) {
                    case 1: r=220; g=40;  bl=40;  break; /* X+ red */
                    case 0: r=40;  g=60;  bl=220; break; /* X- blue */
                    case 3: r=40;  g=200; bl=60;  break; /* Y+ green */
                    case 2: r=120; g=80;  bl=40;  break; /* Y- brown */
                    case 5: r=235; g=235; bl=235; break; /* Z+ white */
                    default: r=25; g=25;  bl=25;  break; /* Z- dark */
                }
            } else if (entity_hit_idx >= 0) {
                /* REAL fix 2026-08-03, direct user correction ("emojis
                 * for non flat entities are supposed to render only the
                 * front and back face, clearly and stretch... tops and
                 * sides are the side colors of the emoji... a colored
                 * number signifies the team"). Face 4/5 (Z faces, see
                 * ray_aabb_hit_3d's own face numbering) are treated as
                 * front/back - the cropped, stretched emoji texture
                 * (sample_voxel8_cropped, no blank transparent margin).
                 * Every other face (0/1 sides, 2 bottom, 3 top) uses a
                 * real color sampled from the emoji's OWN edge/border
                 * pixels (get_edge_color), not an arbitrary tint - the
                 * side_r/g/b fields in entities.txt are now ONLY used
                 * as a fallback if the texture can't load at all. Top
                 * face additionally blends in a real team-number digit
                 * (real ASCII bitmap glyph, see digit_mask()). */
                SimpleEntity *se = &g_entities[entity_hit_idx];
                r = se->r; g = se->g; bl = se->b; /* fallback only */
                char asset_path[PATH_BUF];
                snprintf(asset_path, sizeof(asset_path), "%s/pieces/registry/emoji_assets/%s/voxels_16.csv",
                         project_root, se->hex[0] ? se->hex : "");
                double ex0 = se->pos_x + 0.25, ex1 = se->pos_x + 0.75;
                double ez0 = se->pos_y + 0.25, ez1 = se->pos_y + 0.75;
                double wx = ox + best_t * dirx, wy = oy + best_t * diry, wz = oz + best_t * dirz;
                double u, v;
                box_face_uv(wx, wy, wz, ex0, ex1, 0.0, 1.0, ez0, ez1, best_face, &u, &v);
                if ((best_face == 4 || best_face == 5) && se->hex[0]) {
                    unsigned char sampled[3];
                    if (sample_voxel8_cropped(asset_path, u, v, sampled)) {
                        r = sampled[0]; g = sampled[1]; bl = sampled[2];
                    }
                } else if (se->hex[0]) {
                    unsigned char edge[3];
                    if (get_edge_color(asset_path, edge)) { r = edge[0]; g = edge[1]; bl = edge[2]; }
                    if (best_face == 3 && digit_mask(se->owner_side, u, v)) {
                        /* Blend a real team color into the digit's own
                         * "on" pixels, base edge color shows through
                         * everywhere else on the top face. */
                        r = (se->owner_side == 2) ? 230 : 60;
                        g = (se->owner_side == 2) ? 60  : 90;
                        bl = (se->owner_side == 2) ? 50  : 230;
                    }
                    if (best_face != 3) { r = (unsigned char)(r * 3 / 4); g = (unsigned char)(g * 3 / 4); bl = (unsigned char)(bl * 3 / 4); }
                }
            } else {
                terrain_color(best_glyph, &r, &g, &bl);
                /* REAL FIX 2026-08-03: selector highlight now also
                 * checks lvl == current_z - with real multi-layer
                 * voxels, a (col,row) match alone is no longer
                 * sufficient (the SAME column exists on every layer);
                 * only the voxel on the selector's own actual layer
                 * should highlight, or every layer's column would light
                 * up identically regardless of which one the selector
                 * is really on. */
                if (col == selector_x && row == selector_y && lvl == current_z) {
                    r = (unsigned char)((r + 255) / 2);
                    g = (unsigned char)((g + 255) / 2);
                    bl = (unsigned char)(bl / 2);
                }
                const char *hex = terrain_asset_hex(best_glyph);
                if (hex) {
                    /* REAL FIX 2026-08-03: y0/y1 used to come from
                     * terrain_height() (the OLD per-glyph extrusion
                     * hint) - every real voxel is now a uniform 1-unit
                     * cube, so its own texture UV bounds are simply
                     * [lvl, lvl+1), matching the actual AABB the DDA
                     * above just tested against. */
                    double wx = ox + best_t * dirx, wy = oy + best_t * diry, wz = oz + best_t * dirz;
                    double u, v;
                    box_face_uv(wx, wy, wz, (double)col, (double)col + 1.0, (double)lvl, (double)lvl + 1.0, (double)row, (double)row + 1.0,
                                best_face, &u, &v);
                    char asset_path[PATH_BUF];
                    snprintf(asset_path, sizeof(asset_path), "%s/pieces/registry/emoji_assets/%s/voxels_16.csv",
                             project_root, hex);
                    /* REAL fix 2026-08-03: was sample_voxel8_pixel
                     * (raw, uncropped UV) - blank-transparent-margin
                     * problem, visible on mountains ('^' -> hills
                     * emoji) since terrain textures every face
                     * including the top with the full glyph asset.
                     * Cropped sampler fills the whole face with real
                     * opaque art, no margin. (Reverted the top-face
                     * edge-color split - not what was wanted here.) */
                    unsigned char sampled[3];
                    if (sample_voxel8_cropped(asset_path, u, v, sampled)) {
                        r = sampled[0]; g = sampled[1]; bl = sampled[2];
                    }
                }
                if (best_face != 3) { r = (unsigned char)(r * 3 / 4); g = (unsigned char)(g * 3 / 4); bl = (unsigned char)(bl * 3 / 4); }
            }
            /* xyz-ngn-plan.md §4 (Step 3 - real directional lighting):
             * same real sun_light_level clear_sky() already used for
             * the sky color, now applied to every real solid pixel too
             * - a real ambient floor (0.15) keeps night genuinely
             * visible instead of pure black, matching the plan doc's
             * own real formula exactly. Applied ONCE here, at the
             * single real point every per-pixel color path in this
             * loop already converges to, rather than threading it
             * through every individual branch above. */
            double ambient_floor = 0.15;
            double light_level = game_light_level_sky;
            if (light_level < ambient_floor) light_level = ambient_floor;

            /* xyz-ngn-plan.md §5 (Step 4 - real shadows, Unreal's own
             * real trick adapted): a real 2D column walk toward the
             * sun's own real world position, reusing col_top - the
             * SAME per-column height data already computed above for
             * the empty-space-skip optimization - as a de facto real
             * shadow map, exactly like the plan doc's own writeup.
             * Terrain-only (best_glyph != 0, shadow_row/col only ever
             * get set by a real terrain hit above) - phymoji entities
             * don't cast shadows yet, a real, stated limitation, not
             * an oversight. */
            if (lighting_enabled && sun_body.present && best_glyph != 0 && shadow_row >= 0) {
                double sun_dx = sun_body.x - (shadow_col + 0.5);
                double sun_dz = sun_body.z - (shadow_row + 0.5);
                double sun_dist_xz = sqrt(sun_dx * sun_dx + sun_dz * sun_dz);
                if (sun_dist_xz > 1e-6) {
                    sun_dx /= sun_dist_xz; sun_dz /= sun_dist_xz;
                    double step_x = shadow_col + 0.5, step_z = shadow_row + 0.5;
                    double my_height = (double)lvl;
                    int shadowed = 0;
                    int max_shadow_steps = 24; /* real, distance-bounded - matches this file's own real "max_steps" convention elsewhere */
                    for (int s = 1; s <= max_shadow_steps && !shadowed; s++) {
                        step_x += sun_dx; step_z += sun_dz;
                        int sc = (int)floor(step_x), sr = (int)floor(step_z);
                        if (sc < 0 || sc >= board_w || sr < 0 || sr >= board_h) break;
                        double dist_so_far = (double)s;
                        /* Real straight-line height from us to the sun
                         * at this real distance along the way - if the
                         * REAL terrain here is taller than that line,
                         * it blocks the sun from reaching us. */
                        double line_height = my_height + (sun_body.y - my_height) * (dist_so_far / sun_dist_xz);
                        if ((double)col_top[sr][sc] > line_height) shadowed = 1;
                    }
                    if (shadowed) light_level *= 0.4; /* real, partial darkening - not pure black, matches a real soft/ambient-bounced shadow look better than a hard 0 */
                }
            }

            r = (unsigned char)(r * light_level);
            g = (unsigned char)(g * light_level);
            bl = (unsigned char)(bl * light_level);
            if (fog_end > fog_start && best_t < 1e17) {   /* distance fog: same smoothstep as the GPU shader */
                double ff = (best_t - fog_start) / (fog_end - fog_start);
                if (ff < 0) ff = 0;
                if (ff > 1) ff = 1;
                ff = ff * ff * (3.0 - 2.0 * ff);
                r  = (unsigned char)(r  + (fog_sky[0] - r)  * ff);
                g  = (unsigned char)(g  + (fog_sky[1] - g)  * ff);
                bl = (unsigned char)(bl + (fog_sky[2] - bl) * ff);
            }
            /* block-fill the g_lod_step x g_lod_step cell this sample
             * covers (exactly one pixel when g_lod_step == 1). Sky
             * samples hit the `continue` above and keep the full-res
             * clear_sky fill. */
            int bxe = sx + g_lod_step; if (bxe > g_fw) bxe = g_fw;
            int bye = sy + g_lod_step; if (bye > g_fh) bye = g_fh;
            for (int by = sy; by < bye; by++)
                for (int bx = sx; bx < bxe; bx++) {
                    unsigned char *pdst = FB(bx, by);
                    pdst[0] = r; pdst[1] = g; pdst[2] = bl; pdst[3] = 255;
                }
        }
    }
    } /* end if (!gpu_done) - CPU raymarch loop */

    /* HUD overlay (BV-HUD-TEXT-OVERLAY-AND-MINIMAP.md) - last paint into
     * g_fbuf, on top of the raymarch, before the atomic write. */
    g_mm_board3d = board3d; g_mm_col_top = col_top;
    g_mm_board_w = board_w; g_mm_board_h = board_h;
    /* The letter grid stays at MAX_BOARD_DIM. A painted page is allowed up to the same 512 the cells loader already accepts, and the corner map scales it. */
    bv_mm_page_dims(maker_ground);
    { double fl = sqrt(cam.forward.x * cam.forward.x + cam.forward.z * cam.forward.z), dx = cam.forward.x, dz = cam.forward.z;
      if (fl < 0.25) { dx = cam.up.x; dz = cam.up.z; fl = sqrt(dx * dx + dz * dz); }      /* looking straight down: the screen-up direction is the way it faces */
      g_mm_cam_x = cam.eye.x; g_mm_cam_z = cam.eye.z; g_mm_cam_ok = fl > 1e-6; if (g_mm_cam_ok) { g_mm_cam_dx = dx / fl; g_mm_cam_dz = dz / fl; } }
    /* The selector defaults to the middle of the glyph board. On a
     * painted page the camera follows the xelector, so the minimap
     * marker follows it too. */
    if (maker_ground && g_xelector_present) {
        g_mm_selx = g_xelector_x; g_mm_sely = g_xelector_y;
    } else {
        g_mm_selx = selector_x; g_mm_sely = selector_y;
    }
    bv_draw_hud(focused_project_root, current_z, selector_x, selector_y);
    if (camera_mode == 1 && g_fp_age != 0) bv_draw_hand(focused_project_root);   /* the voxel view-model only when the possessed body was NOT drawn this frame (age 0): the body's own arms are the picture */      /* first-person held item and arm (held.txt), after the HUD so it paints over the world only */
    bv_aim_write(focused_project_root, g_aim_on);      /* AIM (D147): publish what the crosshair is on (rewritten only on change) */
    if (g_aim_on) { if (g_aim_hit && !g_aim_wired) bv_draw_aim_outline(&cam); bv_draw_crosshair(); }      /* AIM (D147): the crosshair (and on the CPU path the block outline), only where aim is on */

    size_t byte_count = (size_t)g_fw * (size_t)g_fh * 4;

    /* Scene receipt (BV-HUD-TEXT-OVERLAY-AND-MINIMAP.md, "make sure its
     * all very legit" follow-up) - the engine's own text-only frame
     * history, checksummed the same way khtpm's frame-history receipts
     * are, since those never describe the <canvas> content. Digest is
     * over the FINAL g_fbuf (HUD included) so it matches exactly what
     * rgb_frame_3d_overlay.raw is about to hold. */
    /* board_w here is the glyph board. A painted page replaces that
     * grid, so the receipt names the page that was drawn. */
    bv_write_scene_receipt(focused_project_root,
                           (maker_ground && g_mk.w > 0) ? g_mk.w : board_w,
                           (maker_ground && g_mk.h > 0) ? g_mk.h : board_h,
                           z_count,
                           current_z, selector_x, selector_y,
                           camera_mode, cam_yaw, cam_pitch,
                           cam.eye.x, cam.eye.y, cam.eye.z,
                           bv_fnv1a64(g_fbuf, byte_count));

    /* Writes ONLY the overlay file - never rgb_frame.raw itself (see
     * this file's own header comment + view-vs-muta.md). system/
     * chtpm_rgb_render (mutaclysm's own fork) remains the sole writer
     * of rgb_frame.raw, compositing this overlay in via its own
     * MAP3D_MARKER handling every time it redraws for any reason. */
    char overlay_path[PATH_BUF], overlay_receipt_path[PATH_BUF];
    snprintf(overlay_path, sizeof(overlay_path), "%s/pieces/display/rgb_frame_3d_overlay.raw", project_root);
    snprintf(overlay_receipt_path, sizeof(overlay_receipt_path), "%s/pieces/display/rgb_frame_3d_overlay.receipt.txt", project_root);

#ifdef BV_HAVE_GPU
    double wr_t0 = bv_now_ms_();
#endif
    write_file_atomic(overlay_path, g_fbuf, byte_count);
    write_overlay_receipt(overlay_receipt_path, g_fw, g_fh);
#ifdef BV_HAVE_GPU
    g_prof_write_ms = bv_now_ms_() - wr_t0;
#endif

    free(g_fbuf); g_fbuf = NULL;
    return 0;
}

#ifdef BV_HAVE_GPU
static volatile sig_atomic_t g_daemon_stop = 0;
/* N3 idle-cost gate (grok's back-to-sonnet-oc16): the daemon opened pchq_board_view.txt and pchq_canvas_click.txt on every 30 ms pass. A file is now only
 * re-read when its (size, mtime ns) differ from the last read, or when it was modified in the last 100 ms (the filesystem clock is coarse: a second write
 * in the same tick, same size, would otherwise be missed). The files are rewritten key/value lines, not append-only markers, so size alone cannot see a
 * changed value. */
typedef struct { long long sz, mt; } bv_sig_t;
static int bv_sig_changed(const char *p, bv_sig_t *s) {
    struct stat st; long long sz = -1, mt = -1; int racy = 0;
    if (stat(p, &st) == 0) { sz = (long long)st.st_size; mt = (long long)st.st_mtim.tv_sec * 1000000000LL + st.st_mtim.tv_nsec; struct timespec n; clock_gettime(CLOCK_REALTIME, &n); racy = ((long long)n.tv_sec * 1000000000LL + n.tv_nsec) - mt < 100000000LL; }
    int ch = (sz != s->sz || mt != s->mt || racy); s->sz = sz; s->mt = mt; return ch;
}
static void bv_note_death(const char *how, int sig);      /* defined below main-side setup: one line in pieces/display/.engine_exit.log */
static void bv_daemon_on_term(int sig) { bv_note_death("signal received (told to stop)", sig); g_daemon_stop = 1; }

static long long bv_file_size(const char *p) {
    struct stat st;
    return (stat(p, &st) == 0) ? (long long)st.st_size : -1;
}

/* Paint the debug lines onto the overlay already on disk. A click
 * must not wait for the next full 1656-wide raymarch. */
static void bv_repaint_hud_only(void) {
    if (!g_click_ready || !g_click_focus[0] || !project_root[0] || !house_root[0]) return;
    char vsz[PATH_BUF];
    snprintf(vsz, sizeof(vsz), "%s/#.desktop/pchq_board_view.txt", house_root); bv_prefer_session_file(vsz, sizeof(vsz), "board_view.txt");
    int a = g_fw, b = g_fh;
    FILE *vf = fopen(vsz, "r");
    if (vf) { if (fscanf(vf, "%d %d", &a, &b) != 2) { a = g_fw; b = g_fh; } fclose(vf); }
    if (a < 160) a = 160;
    if (b < 120) b = 120;
    if (a > FRAME_MAX_W) a = FRAME_MAX_W;
    if (b > FRAME_MAX_H) b = FRAME_MAX_H;
    size_t bytes = (size_t)a * (size_t)b * 4;
    unsigned char *buf = (unsigned char *)calloc(bytes, 1);
    if (!buf) return;
    char overlay[PATH_BUF], receipt[PATH_BUF];
    snprintf(overlay, sizeof(overlay), "%s/pieces/display/rgb_frame_3d_overlay.raw", project_root);
    snprintf(receipt, sizeof(receipt), "%s/pieces/display/rgb_frame_3d_overlay.receipt.txt", project_root);
    FILE *of = fopen(overlay, "rb");
    if (of) { fread(buf, 1, bytes, of); fclose(of); }
    g_fbuf = buf; g_fw = a; g_fh = b;
    g_mm_board3d = g_click_board;
    g_mm_board_w = g_click_bw; g_mm_board_h = g_click_bh;
    bv_mm_page_dims(g_mm_maker);      /* same page size as the full frame, or the map shrinks to the glyph board after a click */
    g_mm_selx = g_click_sx; g_mm_sely = g_click_sy;
    bv_draw_hud(g_click_focus, g_click_z, g_click_sx, g_click_sy);
    write_file_atomic(overlay, g_fbuf, bytes);
    write_overlay_receipt(receipt, g_fw, g_fh);
    free(g_fbuf); g_fbuf = NULL;
}

/* EXIT EVIDENCE (owner 2026-10-27: the engine died on a board the owner was driving, with no log line, no core and no kernel message; bv_dispatch double-forks it so nobody waits for its exit status).
 * One line per death in pieces/display/.engine_exit.log: "<epoch> engine pid N: <how>". how = a crash signal (11 SEGV, 6 ABRT, 7 BUS, 8 FPE, 4 ILL), a termination signal that was sent to it (15 TERM, 2 INT, 1 HUP: someone ended it), or "exit()" (normal end). A death with NO line is SIGKILL (the OOM killer or `kill -9`), which cannot be caught.
 * The signal path only uses open/write/close/getpid-free formatting (async-signal-safe). */
static char g_exit_log[PATH_MAX + 40], g_exit_pidtxt[16], g_exit_root[PATH_MAX];
static void bv_put_num(char *o, long v) { char t[24]; int n = 0, i = 0; if (v <= 0) { o[0] = '0'; o[1] = 0; return; } while (v > 0 && n < 22) { t[n++] = (char)('0' + v % 10); v /= 10; } while (n > 0) o[i++] = t[--n]; o[i] = 0; }
static void bv_note_death(const char *how, int sig) {      /* the session folder is deleted by teardown, so every line is ALSO appended to /tmp/bv_engine_exit.log (with the session path) */
    char ts[24], sg[8]; bv_put_num(ts, (long)time(NULL)); bv_put_num(sg, (long)sig);
    for (int k = 0; k < 2; k++) {
        int fd = open(k ? "/tmp/bv_engine_exit.log" : g_exit_log, O_WRONLY | O_APPEND | O_CREAT, 0644); if (fd < 0) continue;
        (void)!write(fd, ts, strlen(ts)); (void)!write(fd, " engine pid ", 12); (void)!write(fd, g_exit_pidtxt, strlen(g_exit_pidtxt)); (void)!write(fd, ": ", 2); (void)!write(fd, how, strlen(how));
        if (sig) { (void)!write(fd, " signal ", 8); (void)!write(fd, sg, strlen(sg)); }
        if (k) { (void)!write(fd, " root=", 6); (void)!write(fd, g_exit_root, strlen(g_exit_root)); } (void)!write(fd, "\n", 1); close(fd); } }
static void bv_death_signal(int sig) { bv_note_death("died on", sig); signal(sig, SIG_DFL); raise(sig); }
static void bv_death_atexit(void) { bv_note_death("exit()", 0); }

/* Path A v2 - resident GPU renderer. EGL context + shader + textures
 * are created once; each frame is a bv_state re-read + grid upload +
 * draw + readback (~1-5ms). bv_dispatch bumps .gpu_render_req (append)
 * to ask for a frame; we write .gpu_render_ack and append
 * frame_changed when done. SIGTERM -> clean exit. */
int main(int argc, char **argv) {
    int daemon_mode = (argc >= 2 && strcmp(argv[1], "--daemon") == 0);
    if (!daemon_mode) {
        int rc = render_one_frame();
        return rc == 1 ? 1 : 0;
    }

    signal(SIGTERM, bv_daemon_on_term);
    signal(SIGINT,  bv_daemon_on_term);
    signal(SIGHUP,  SIG_IGN);      /* survive the spawning bv_dispatch tick exiting */
    signal(SIGPIPE, SIG_IGN);
    setsid();                      /* detach from the spawner's session/pgrp */
    bv_gpu_set_persistent(1);

    resolve_root();                       /* sets project_root */
    if (house_root[0]) { char sp[PATH_BUF]; snprintf(sp, sizeof(sp), "%s/&.widgits/board-viewer/ops/bv_raymarch.frag", house_root); bv_gpu_set_shader_path(sp); }      /* the house copy of the shader file; the session binary copy is not next to it */
    snprintf(g_exit_log, sizeof g_exit_log, "%s/pieces/display/.engine_exit.log", project_root); bv_put_num(g_exit_pidtxt, (long)getpid()); snprintf(g_exit_root, sizeof g_exit_root, "%s", project_root);
    { int cs[] = { SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL }; for (unsigned i = 0; i < sizeof cs / sizeof cs[0]; i++) signal(cs[i], bv_death_signal); }
    atexit(bv_death_atexit);
    char reqp[PATH_BUF], ackp[PATH_BUF], pidp[PATH_BUF], mkp[PATH_BUF];
    snprintf(reqp, sizeof(reqp), "%s/pieces/display/.gpu_render_req", project_root);
    snprintf(ackp, sizeof(ackp), "%s/pieces/display/.gpu_render_ack", project_root);
    snprintf(pidp, sizeof(pidp), "%s/pieces/display/.gpu_render.pid", project_root);
    snprintf(mkp,  sizeof(mkp),  "%s/pieces/display/frame_changed.txt", project_root);

    { FILE *pf = fopen(pidp, "w"); if (pf) { fprintf(pf, "%d\n", (int)getpid()); fclose(pf); } }
    fprintf(stderr, "bv_render_3d --daemon: pid %d, req=%s\n", (int)getpid(), reqp);

    long long last_req = bv_file_size(reqp);
    long long served = 0;
    /* one render at start so the overlay exists before the first request */
    if (project_root[0]) bv_wait_session_size(project_root, 15000);      /* the first frame must be drawn at this window's canvas size, not another window's (see bv_wait_session_size) */
    render_one_frame();

    /* MILESTONE A (pc-hq board reframe) - the khtpm board window writes
     * #.desktop/pchq_board_view.txt on every layout (incl. a ⌟ drag
     * resize, which bv_dispatch is NOT in the loop for). Watch it here
     * so a window resize re-renders the 3D view at the new size without
     * needing a POV change to nudge it. Content compare (w h), not
     * mtime (prefer-marker-files rule). */
    char vszp[PATH_BUF]; vszp[0] = '\0';
    int last_vw = 0, last_vh = 0;
    if (house_root[0]) {
        snprintf(vszp, sizeof(vszp), "%s/#.desktop/pchq_board_view.txt", house_root); bv_prefer_session_file(vszp, sizeof(vszp), "board_view.txt");
        FILE *vf0 = fopen(vszp, "r");
        if (vf0) { if (fscanf(vf0, "%d %d", &last_vw, &last_vh) != 2) { last_vw = last_vh = 0; } fclose(vf0); }
    }

    /* REAL, NEW 2026-09-30, direct live report ("pc-hq... i suspect
     * something is up, stray sleep or something") - this loop's idle
     * branch was polling the request file's size AND re-opening/
     * re-scanning pchq_board_view.txt every 3ms, forever, whenever
     * genuinely idle (no new frame requested) - two real file opens
     * ~333 times/sec for no responsiveness benefit (even a human-
     * imperceptible 30ms idle poll is still far faster than any real
     * input latency budget). Compare khtpm_core_render.c's own dock
     * canvas poll (16.7ms active / 150ms idle) and khtpm_entity.c's
     * 200ms idle poll - this daemon was polling 50-65x more
     * aggressively than anything else in the house while sitting
     * completely idle. Bumped to 30ms; IDLE_EXIT_TICKS recomputed to
     * keep the same real ~270s orphan-cleanup exit at the new rate. */
    #define BV_IDLE_POLL_USEC 30000
    #define BV_IDLE_EXIT_TICKS (270000000 / BV_IDLE_POLL_USEC)
    long idle_exit_ticks = 0;   /* D150: 0 = never exit on idle (owner 2026-11-27); the 270 s orphan exit is gone, loop_guard and cpu_guard end an engine whose window is gone */ { const char *ie = getenv("BV_IDLE_EXIT_S"); if (ie && atoi(ie) > 0) idle_exit_ticks = (long)atoi(ie) * 1000000L / BV_IDLE_POLL_USEC; }      /* BV_IDLE_EXIT_S: test override (seconds), the only way to get an idle exit */
    { char ip[PATH_BUF]; snprintf(ip, sizeof ip, "%s/pieces/display/.engine_idle_exit", project_root); unlink(ip); }      /* a NEW engine: the last exit is no longer "idle" */
    int idle_ticks = 0;
    while (!g_daemon_stop) {
        long long now = bv_file_size(reqp);
        int vw = last_vw, vh = last_vh, view_changed = 0;
        static bv_sig_t vsig = { -2, -2 };
        if (house_root[0] && !strstr(vszp, "/pieces/display/board_view.txt")) {      /* still on the shared file: switch to the session's own the moment it exists, and force a re-read */
            char t[PATH_BUF]; snprintf(t, sizeof(t), "%s/#.desktop/pchq_board_view.txt", house_root); bv_prefer_session_file(t, sizeof(t), "board_view.txt");
            if (strcmp(t, vszp) != 0) { snprintf(vszp, sizeof(vszp), "%s", t); vsig.sz = -2; vsig.mt = -2; }
        }
        if (vszp[0] && bv_sig_changed(vszp, &vsig)) {
            FILE *vf = fopen(vszp, "r");
            if (vf) { if (fscanf(vf, "%d %d", &vw, &vh) == 2 &&
                          (vw != last_vw || vh != last_vh)) view_changed = 1;
                      fclose(vf); }
        }
        if (g_click_ready && house_root[0]) {
            char cp[PATH_BUF], stamp[64] = "";
            snprintf(cp, sizeof(cp), "%s/#.desktop/pchq_canvas_click.txt", house_root); bv_prefer_session_file(cp, sizeof(cp), "canvas_click.txt");
            static bv_sig_t csig = { -2, -2 }; static char cstamp[64];
            if (bv_sig_changed(cp, &csig)) { FILE *cf = fopen(cp, "r"); cstamp[0] = '\0'; if (cf) { if (!fgets(cstamp, sizeof(cstamp), cf)) cstamp[0] = '\0'; fclose(cf); } }
            snprintf(stamp, sizeof(stamp), "%s", cstamp);
            static char last_click[64];
            if (stamp[0] && strcmp(stamp, last_click) != 0) {
                int hx = 0, hy = 0, hz = 0, cx = 0, cy = 0;
                int hit = 0;
                if (bv_fp_drag_look_at(project_root, g_click_focus, house_root)) { hit = 0; idle_ticks = 0; }
                else hit = bv_ray_click(house_root, &g_click_cam, g_click_board,
                                       g_click_bw, g_click_bh, g_click_zc,
                                       &hx, &hy, &hz, &cx, &cy);
                snprintf(last_click, sizeof(last_click), "%s", stamp);
                if (hit != 0) {
                    bv_write_click_hud(g_click_focus, hit, hx, hy, hz, cx, cy);
                    bv_write_click_proj(g_click_focus, hit, hx, hy, hz, cx, cy, &g_click_cam);
                    if (hit > 0) bv_xelector_to(project_root, g_click_focus, hx, hy);
                    bv_repaint_hud_only();
                    idle_ticks = 0;
                }
            }
        }
        /* LIVE PAGES (owner 2026-12-13: the title screen is real time, "play always on, frames but real time"; the helicopter rotor must turn): when the SHOWN desk has a moving shape
         * (a SPIN row, geom3d.txt) the engine asks itself for a frame every 1000/live_fps ms (arrow_config live_fps, default 10, 0 = off; the load governor's minimum gap still applies
         * after each frame). A desk with no motion costs exactly what it did: this block does nothing. */
        int live_tick = 0;
        {
            int spin_n = g_part_n > 0 ? 1 : 0; for (int gi = 0; gi < g_geo_n; gi++) if (g_geo[gi].spin_dps != 0.0f) spin_n++;   /* particles move by the clock too (2026-12-14) */
            char lc0[PATH_BUF]; snprintf(lc0, sizeof(lc0), "%s/pieces/system/arrow_config.txt", g_focus_root[0] ? g_focus_root : project_root);
            int rig_fps = g_rig_drawn ? read_kv_int(lc0, "rig_live_fps", 0) : 0;      /* animated rigs: opt-in, a window that wants its idle clips to play sets rig_live_fps (the Doom page does, camera.pdl TP row) */
            if (spin_n || rig_fps > 0) {
                static double last_live_ms = 0; char lc[PATH_BUF]; snprintf(lc, sizeof(lc), "%s", lc0);
                int lfps = spin_n ? read_kv_int(lc, "live_fps", 10) : rig_fps; if (spin_n && rig_fps > lfps) lfps = rig_fps; double nowm = bv_now_ms_();
                double live_gap = 1000.0 / (double)lfps; if (g_last_frame_wall_ms * 3.0 > live_gap) live_gap = g_last_frame_wall_ms * 3.0;   /* a 25 percent GPU duty at most */
                { const char *lm = getenv("BV_LIVE_MAX_FRAME_MS"); double mx = lm && atoi(lm) > 0 ? atoi(lm) : 400.0; if (g_last_frame_wall_ms > mx) lfps = 0; }   /* too heavy a frame: no animation-only frames at all (input still draws) */
                if (lfps > 0 && nowm - last_live_ms >= live_gap) { live_tick = 1; last_live_ms = nowm; }
            }
        }
        if (now != last_req || view_changed || live_tick) {
            idle_ticks = 0;
            last_req = now;
            last_vw = vw; last_vh = vh;
            struct timespec ta, tb;
            clock_gettime(CLOCK_MONOTONIC, &ta);
            struct timespec ca; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ca);
            int rc = render_one_frame();
            clock_gettime(CLOCK_MONOTONIC, &tb);
            g_last_frame_wall_ms = (tb.tv_sec - ta.tv_sec) * 1e3 + (tb.tv_nsec - ta.tv_nsec) / 1e6;   /* feeds the live-frame governor above */
            struct timespec cb; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &cb);
            /* the engine paces itself by the machine's load (load_governor.c, 2026-11-03): after a frame wait out what is left of the minimum gap (40 ms calm, 80 ms / 150 ms when busy) */
            { long fu = (tb.tv_sec - ta.tv_sec) * 1000000L + (tb.tv_nsec - ta.tv_nsec) / 1000L; long gap = (long)lg_min_interval_ms() * 1000L - fu; if (gap > 0) house_wait_us((int)gap); }
            /* A slow frame must not be followed at the 30ms floor.
             * house_wait_us is the house wait; back off by the frame
             * itself so a pegged raymarch cannot queue the next one. */
            {
                long frame_us = (tb.tv_sec - ta.tv_sec) * 1000000L
                              + (tb.tv_nsec - ta.tv_nsec) / 1000L;
                if (frame_us > BV_IDLE_POLL_USEC)
                    house_wait_us((int)frame_us);
            }
            /* Per-frame profile (2026-11-03): the daemon's stderr is /dev/null, so BV_GPU_DEBUG printed nowhere. Now: env BV_GPU_DEBUG OR the marker file pieces/display/.gpu_debug (create/remove it
             * in a live session, no relaunch) appends one line per frame to pieces/display/engine_debug.log, with the frame's real CPU time next to its wall time; the log is cut to its last
             * 64 KB past 256 KB. Off by default: one access() per frame. */
            if (getenv("BV_GPU_DEBUG") || access("pieces/display/.gpu_debug", F_OK) == 0) {
                const char *dl = "pieces/display/engine_debug.log"; struct stat dst; if (stat(dl, &dst) == 0 && dst.st_size > 256 * 1024) { if (truncate(dl, 0) != 0) { /* best effort */ } }
                FILE *df = fopen(dl, "a");
                if (df) { fprintf(df, "frame %lld: wall %.1f ms cpu %.1f ms [load %.1f | gpu %.1f | write %.1f] (rc=%d)\n", served + 1, (tb.tv_sec - ta.tv_sec) * 1e3 + (tb.tv_nsec - ta.tv_nsec) / 1e6,
                          (cb.tv_sec - ca.tv_sec) * 1e3 + (cb.tv_nsec - ca.tv_nsec) / 1e6, g_prof_load_ms, g_prof_gpu_ms, g_prof_write_ms, rc); fclose(df); }
            }
            served++;
            { FILE *af = fopen(ackp, "w"); if (af) { fprintf(af, "%lld\n", served); fclose(af); } }
            if (rc == 0) { FILE *mf = fopen(mkp, "a"); if (mf) { fputc('F', mf); fputc('\n', mf); fclose(mf); } }
        } else if (idle_ticks < 100000000 && ++idle_ticks > 0 && idle_exit_ticks > 0 && idle_ticks > idle_exit_ticks) {
            fprintf(stderr, "bv_gpu daemon: idle timeout, exiting\n");
            /* An IDLE self-exit is not a death (owner 2026-10-27: the board froze after ~4.5 min untouched). Say so: .engine_idle_exit tells loop_guard that the dispatcher's keep-alive will respawn the engine on the next request, so a board whose window is still open must keep its loops. */
            { char ip[PATH_BUF]; snprintf(ip, sizeof ip, "%s/pieces/display/.engine_idle_exit", project_root); FILE *xf = fopen(ip, "w"); if (xf) { fputs("idle\n", xf); fclose(xf); } }
            bv_note_death("idle timeout (no frame requested), exiting", 0);
            break;
        }
        /* Bottom of every pass, not the idle else. house_wait_us
         * refuses a zero wait. 30ms is this loop's own floor. */
        /* D150 backoff: after about 21 s with no request poll every 120 ms instead of 30 ms (a click or key is read on the next pass, so a wake costs at most 0.12 s) */
        house_wait_us(idle_ticks > 700 ? 4 * BV_IDLE_POLL_USEC : BV_IDLE_POLL_USEC);
    }

    remove(pidp);
    bv_gpu_shutdown();
    return 0;
}
#else
int main(void) {
    int rc = render_one_frame();
    return rc == 1 ? 1 : 0;
}
#endif
