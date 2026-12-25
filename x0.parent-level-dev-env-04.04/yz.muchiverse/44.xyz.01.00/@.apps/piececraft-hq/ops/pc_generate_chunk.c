/* pc_generate_chunk - real Phase 1 chunk terrain generation, per
 * PIECECRAFT_XYZ_DESIGN.md §6 and civ-vs-piece.md's own recommended
 * build order step 2. Deterministic, seed-driven, per-chunk-coordinate
 * (so a compressed chunk can regenerate identically later, per design
 * §2's own decompression requirement) - uses a real seeded-per-
 * coordinate integer hash, NOT raw srand(time()) (design §6's own
 * explicit callout: civ-txt's CONFIRM_START uses srand(time()) for
 * ONE-TIME generation, intentionally non-reproducible there - that
 * would break chunk regeneration here).
 *
 * P1 scope: ONE chunk (chunk_0_0), ONE biome (plains: grass surface,
 * dirt subsurface, stone below, air above) - no biome variety, no
 * trees/ore scatter yet (design §11: "terrain gen for ONE biome...
 * prove the render/nav loop" is the whole Phase 1 bar). 16x16 chunk,
 * 32 Z-layers (civ-vs-piece.md §2 decisions).
 *
 * Also writes pieces/world_01/state.txt (seed/tick/active) and
 * pieces/hero_01/state.txt (real entity, universal schema per
 * PORTABLE_ENTITY_ARCHITECTURE.md §3, placed standing on the newly
 * generated surface at the chunk's own center column) - co-located
 * here since both need the SAME computed surface height this op
 * already produces, avoiding duplicate height logic in a second op.
 *
 * Self-contained, no shared headers.
 * Usage: pc_generate_chunk.+x <seed> <chunk_x> <chunk_y> */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include "win_posix_shim.h"
#include "../../../&.widgits/_shared-lib/khtpm_locations.c"   /* loc_house_root() / loc_real_root(): one place that finds the house and real roots */
#include "../../../&.widgits/_shared-lib/pchq_book_path.c"   /* bp_book_dir(): a book is found where its app keeps it, no symlinks (owner 2026-11-18) */

#define MAX_PATH 4096
#define PATH_BUF (MAX_PATH + 256)
#define CHUNK_DIM 16
#define Z_COUNT 32

static char project_root[MAX_PATH] = ".";
/* real_root - the REAL, persistent (non-session) project root, read
 * from pieces/system/real_project_root.txt (already written by
 * button.sh at session start - same file OPEN_BOARD_WIDGET's own
 * handler already reads for the same reason). REAL BUG, caught live
 * 2026-08-03: this op's every write used to target project_root (the
 * EPHEMERAL session directory PRISC_PROJECT_ROOT points at) - config.
 * txt/board.txt/entities.txt survive that because button.sh explicitly
 * symlinks those SPECIFIC files back to the real root, but board_
 * manifest.txt/pieces/world_01/pieces/hero_01/pieces/system/chunks/
 * are all BRAND NEW files this op creates for the first time, which
 * button.sh has no symlink for - they were silently being written
 * into the session dir and vanishing the instant button.sh's own EXIT
 * trap ran `rm -rf "$SESSION_DIR"`. Exact same bug class as my-chara-
 * txt's own historical plots.txt symlink omission (see civ-txt's own
 * button.sh comment) and this project's own §2 "Silent fopen write
 * failure" pitfall - real persistent data must target the REAL root,
 * never the session root, unless a file is individually symlinked. */
static char real_root[MAX_PATH] = ".";
/* gbk - the folder of a book (the instance's own, else the app that carries it, else the pc-hq store): pchq_book_path.c. Static buffer, single thread. */
static const char *gbk(const char *map_id) {
    static char out[MAX_PATH], hr[MAX_PATH]; static char hr_for[MAX_PATH];
    if (strcmp(hr_for, real_root) != 0) { hr[0] = 0; loc_house_root(real_root, hr, sizeof hr); snprintf(hr_for, sizeof hr_for, "%s", real_root); }
    bp_book_dir(real_root, hr, map_id, out, sizeof out); return out;
}

#ifdef _WIN32
#include <windows.h>
/* UTF-8 path open for emoji house roots */
static FILE *host_fopen(const char *path, const char *mode) {
    wchar_t wpath[PATH_BUF], wmode[16];
    if (!path || !mode) return NULL;
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, PATH_BUF) <= 0 &&
        MultiByteToWideChar(CP_ACP, 0, path, -1, wpath, PATH_BUF) <= 0)
        return fopen(path, mode);
    if (MultiByteToWideChar(CP_UTF8, 0, mode, -1, wmode, 16) <= 0)
        MultiByteToWideChar(CP_ACP, 0, mode, -1, wmode, 16);
    FILE *f = _wfopen(wpath, wmode);
    return f ? f : fopen(path, mode);
}
static int host_access(const char *path) {
    wchar_t wpath[PATH_BUF];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, PATH_BUF) <= 0 &&
        MultiByteToWideChar(CP_ACP, 0, path, -1, wpath, PATH_BUF) <= 0)
        return access(path, F_OK);
    return _waccess(wpath, 0);
}
#else
#define host_fopen fopen
#define host_access(p) access((p), F_OK)
#endif

static void resolve_root(void) {
#ifdef _WIN32
    if (access("pieces", F_OK) == 0) {
        snprintf(project_root, sizeof(project_root), ".");
    } else
#endif
    {
        const char *env = getenv("PRISC_PROJECT_ROOT");
        if (env && env[0]) snprintf(project_root, sizeof(project_root), "%s", env);
    }

    loc_real_root(project_root, real_root, sizeof(real_root));   /* shared: absolute / house-relative / stale (rebased) real_project_root.txt */
    /* If real_root is unusable (bad Unicode abs path), fall back to CWD
     * when it looks like the real project (has ops/+x and pieces). */
    if (host_access(real_root) != 0) {
#ifdef _WIN32
        char cwd[PATH_BUF];
        if (GetCurrentDirectoryA((DWORD)sizeof(cwd), cwd)) {
            char probe[PATH_BUF];
            snprintf(probe, sizeof(probe), "%s\\ops", cwd);
            if (GetFileAttributesA(probe) != INVALID_FILE_ATTRIBUTES)
                snprintf(real_root, sizeof(real_root), "%s", cwd);
        }
#else
        /* keep project_root */
        snprintf(real_root, sizeof(real_root), "%s", project_root);
#endif
    }
}

/* REAL FIX 2026-08-04, direct user report ("cycle speed stops
 * autotick... toggle doesn't restart it") - real root cause: this op
 * and pc_clock_daemon.c (a real, ALWAYS-running background process,
 * same session) both do this exact real read-whole-file/rewrite-
 * whole-file sequence on the SAME real world_01/state.txt, completely
 * independently, with no coordination at all. If they interleave (the
 * daemon reads its own snapshot, THIS op writes a real change, then
 * the daemon finishes writing its OWN now-stale snapshot), the
 * daemon's own write silently OVERWRITES the real change with old
 * data - a genuine lost-update race, not a logic bug in either write.
 * Real fix: a real OS file lock (flock), held for the ENTIRE real
 * read-then-write sequence via ONE shared file descriptor (not two
 * separate fopen calls like before - that gap between them was
 * exactly where the race lived) - any other process's own real
 * write_kv() now genuinely blocks until this one fully finishes. */
static void write_kv(const char *path, const char *key, const char *value) {
#ifdef _WIN32
    /* open()/ANSI fopen fail on emoji house paths — use host_fopen. */
    char lines[64][512];
    int nlines = 0;
    FILE *rf = host_fopen(path, "r");
    if (rf) {
        while (nlines < 64 && fgets(lines[nlines], 512, rf)) nlines++;
        fclose(rf);
    }
    FILE *wf = host_fopen(path, "w");
    if (!wf) return;
    size_t key_len = strlen(key);
    int found = 0;
    for (int i = 0; i < nlines; i++) {
        if (strncmp(lines[i], key, key_len) == 0 && lines[i][key_len] == '=') {
            fprintf(wf, "%s=%s\n", key, value);
            found = 1;
        } else {
            fputs(lines[i], wf);
        }
    }
    if (!found) fprintf(wf, "%s=%s\n", key, value);
    fclose(wf);
#else
    int fd = open(path, O_RDWR | O_CREAT, 0644);
    if (fd < 0) return;
    flock(fd, LOCK_EX);
    FILE *f = fdopen(fd, "r+");
    if (!f) { flock(fd, LOCK_UN); close(fd); return; }

    char lines[64][512];
    int nlines = 0;
    while (nlines < 64 && fgets(lines[nlines], 512, f)) nlines++;

    size_t key_len = strlen(key);
    int found = 0;
    fseek(f, 0, SEEK_SET);
    for (int i = 0; i < nlines; i++) {
        if (strncmp(lines[i], key, key_len) == 0 && lines[i][key_len] == '=') {
            fprintf(f, "%s=%s\n", key, value);
            found = 1;
        } else {
            fputs(lines[i], f);
        }
    }
    if (!found) fprintf(f, "%s=%s\n", key, value);
    fflush(f);
    long endpos = ftell(f);
    if (endpos >= 0) { int _rc = ftruncate(fd, endpos); (void)_rc; }
    flock(fd, LOCK_UN);
    fclose(f);
#endif
}

static void write_kv_int(const char *path, const char *key, long value) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%ld", value);
    write_kv(path, key, buf);
}

/* Real seeded-per-coordinate hash (a simplified integer avalanche
 * hash - xorshift-multiply, same family mutaclysm's own srand()-based
 * board gen would need if it ever required reproducibility, which it
 * doesn't per design §6's own honest note - this project DOES need
 * it). Deterministic: same (seed, chunk_x, chunk_y, col, row) always
 * produces the same value, which is the entire point (design §2's
 * decompression requirement). */
static unsigned int hash_coord(unsigned int seed, int chunk_x, int chunk_y, int col, int row) {
    unsigned int h = seed;
    h ^= (unsigned int)(chunk_x * 374761393 + chunk_y * 668265263 +
                         col * 2246822519u + row * 3266489917u);
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= (h >> 16);
    return h;
}

/* Real premade "vanilla debug" flat map, added 2026-08-03 (direct
 * instruction: "i want us to have option to select to use a premade-
 * map that is mostly flat with just a few trees, as a vanilla debug
 * testing ground" - real motivation confirmed same session: "i still
 * dont see player-avatar, so i want to make sure he spawns on flat,
 * clearly visible ground level" - seeded terrain's own +/-2 height
 * variation made it genuinely harder to confirm basic spawn/render
 * correctness, a flat, predictable ground removes that variable while
 * debugging). Fixed, deterministic tree positions (not seed-hashed) -
 * a STABLE debug layout is more useful for repeated testing than
 * scattered variety would be here; real biome-driven tree placement is
 * separate, later work (phase2-plan.md §4a), this is a debug fixture,
 * not real world-gen. */
#define FLAT_SURFACE_Z 16
#define TREE_COUNT 4
static const int tree_col[TREE_COUNT] = {4, 12, 3, 11};
static const int tree_row[TREE_COUNT] = {4, 4, 12, 12};

/* REAL, NEW 2026-09-14 (EVENT-TRIGGER-LAYER-PLAN.md §3 Step 3's own
 * "smallest provable proof" fixture) - loads a real, static, authored
 * map (pieces/system/maps/<map_id>/map.txt, a CHUNK_DIM x CHUNK_DIM
 * ASCII grid) instead of procedural generation. This is genuinely new:
 * no code anywhere previously read map.txt/events.pdl at all (confirmed
 * by direct grep - the trigger-layer plan's own §2 finding). Kept
 * intentionally minimal for this first slice: 'W' becomes a tall solid
 * column (visual only - no collision/movement blocking is wired up
 * anywhere in this codebase yet, out of scope for the trigger-layer
 * proof), every other glyph becomes flat, walkable floor at the same
 * FLAT_SURFACE_Z debug fixtures already use. Returns 1 (caller should
 * fall back / report failure) if the map file can't be read. */
/* REAL, NEW 2026-09-15, direct live report ("it should be a real
 * directory, with .pdl file that is 'board-game' type... just 2d, plus
 * their extrusion method, and chunks if there is multiples") -
 * generalizes the old hardcoded single 'W'=wall rule into a real,
 * declared, data-driven glyph->height-delta table, read from a sibling
 * pieces/system/maps/<map_id>/extrusion.pdl (SECTION|KEY|VALUE, same
 * convention every other real .pdl in this house uses):
 *   EXTRUDE | W       | 3        <- glyph W adds 3 to FLAT_SURFACE_Z
 *   EXTRUDE | default | 0        <- any glyph not listed above
 * Absent file = old hardcoded behavior exactly (W=wall, everything
 * else flat) - fully backward compatible with mineclonia_sample/
 * cdda_sample, which declare no extrusion.pdl of their own. */
#define MAX_EXTRUDE_GLYPHS 128   /* was 32: a desk with exactly 32 EXTRUDE rows silently lost every row appended after them (the races hill letters), so the cursor spawned one level low and the cars drew sunk (2026-12-24); a glyph is one char below 128, so 128 is the whole alphabet */
static void load_extrusion_table(const char *map_id, const char *desk_id, char glyphs[MAX_EXTRUDE_GLYPHS], int deltas[MAX_EXTRUDE_GLYPHS], int *n, int *default_delta) {
    *n = 0;
    *default_delta = 0;
    char path[PATH_BUF];
    snprintf(path, sizeof(path), "%s/%s/extrusion.pdl", gbk(map_id), desk_id);
    FILE *f = host_fopen(path, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "EXTRUDE", 7) != 0) continue;
        char *p1 = strchr(line, '|');
        if (!p1) continue;
        char *p2 = strchr(p1 + 1, '|');
        if (!p2) continue;
        char key[64]; int klen = (int)(p2 - (p1 + 1));
        while (*(p1 + 1) == ' ') p1++;
        if (klen <= 0 || klen >= (int)sizeof(key)) continue;
        memcpy(key, p1 + 1, (size_t)klen);
        key[klen] = '\0';
        /* trim trailing spaces off key */
        int kl = (int)strlen(key);
        while (kl > 0 && key[kl - 1] == ' ') key[--kl] = '\0';
        int val = atoi(p2 + 1);
        if (strcmp(key, "default") == 0) { *default_delta = val; continue; }
        if (*n < MAX_EXTRUDE_GLYPHS && key[0]) { glyphs[*n] = key[0]; deltas[*n] = val; (*n)++; }
        else if (key[0]) { fprintf(stderr, "pc_generate_chunk: extrusion.pdl has more than %d glyph rows, row %c ignored\n", MAX_EXTRUDE_GLYPHS, key[0]); }
    }
    fclose(f);
}

/* REAL FIX 2026-09-15, direct live report ("they should be a certain
 * 'desk' within project to show the first map, even if its only
 * 'desk1'... without desk there is no map. file = dir desk = map") -
 * a map_id directory is a real PROJECT (game.pdl declares its desks);
 * the actual map DATA lives one level deeper, under a real desk
 * subdirectory - `pieces/system/maps/<map_id>/<desk_id>/map.txt`.
 *
 * REAL FIX 2026-09-15 (2), direct live follow-up ("what if we made a
 * default desk 2... so i could validate desk switching works") - desk
 * was hardcoded "desk1" above; now a real, caller-supplied desk_id
 * (defaults to "desk1" in main() below when none given) so a second
 * desk is genuinely loadable, not just a folder that's never read. */
static int load_map_surface(const char *map_id, const char *desk_id, int ox, int oy, int surface[CHUNK_DIM][CHUNK_DIM], char surface_glyph[CHUNK_DIM][CHUNK_DIM]) {
    char map_path[PATH_BUF];
    snprintf(map_path, sizeof(map_path), "%s/%s/map.txt", gbk(map_id), desk_id);
    FILE *f = host_fopen(map_path, "r");
    if (!f) return 1;
    char ex_glyphs[MAX_EXTRUDE_GLYPHS]; int ex_deltas[MAX_EXTRUDE_GLYPHS], ex_n, ex_default;
    load_extrusion_table(map_id, desk_id, ex_glyphs, ex_deltas, &ex_n, &ex_default);
    char line[128];
    int file_row = 0;
    int row = 0;
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (file_row++ < oy) continue;
        if (row >= CHUNK_DIM) break;
        int len = (int)strlen(line);
        for (int col = 0; col < CHUNK_DIM; col++) {
            int src = ox + col;
            char glyph = (src < len) ? line[src] : 'f';
            int delta = ex_n > 0 ? ex_default : (glyph == 'W' ? 3 : 0); /* no table at all = old hardcoded rule */
            for (int i = 0; i < ex_n; i++) if (ex_glyphs[i] == glyph) { delta = ex_deltas[i]; break; }
            surface[row][col] = FLAT_SURFACE_Z + delta;
            /* REAL, NEW 2026-09-15 (3), direct live report ("the view
             * didn't change... maybe the map could use red blocks
             * instead of grass so i'd know") - the surface voxel was
             * ALWAYS hardcoded ',' (grass) below, regardless of the
             * map's own glyph - a real map switch only ever showed up
             * as a subtle height bump, easy to miss entirely. Now the
             * map's own glyph (terrain_legend.txt's real vocabulary,
             * e.g. 'R'=redblock) is threaded straight through to the
             * surface voxel instead of being discarded after computing
             * height. 'f' (bare floor, no legend entry) still reads as
             * plain grass, matching the old default look exactly. */
            surface_glyph[row][col] = (glyph == 'f') ? ',' : glyph;
        }
        row++;
    }
    fclose(f);
    /* Any row the file didn't provide (map shorter than CHUNK_DIM)
     * defaults to flat walkable floor, same as a too-short line above. */
    for (; row < CHUNK_DIM; row++)
        for (int col = 0; col < CHUNK_DIM; col++) {
            surface[row][col] = FLAT_SURFACE_Z;
            surface_glyph[row][col] = ',';
        }
    return 0;
}

static void emit_chunk(int cx, int cy, int surface[CHUNK_DIM][CHUNK_DIM], char surface_glyph[CHUNK_DIM][CHUNK_DIM]) {
    char chunk_dir[PATH_BUF];
    char mkdir_cmd[PATH_BUF + 16];
    snprintf(chunk_dir, sizeof(chunk_dir), "%s/pieces/system/chunks/chunk_%d_%d", real_root, cx, cy);
#ifdef _WIN32
    win_mkdir_p(chunk_dir);      /* without it no page wider than one chunk was ever written on Windows */
#else
    snprintf(mkdir_cmd, sizeof(mkdir_cmd), "mkdir -p '%s'", chunk_dir);
    { int _rc = system(mkdir_cmd); (void)_rc; }
#endif
    for (int z = 0; z < Z_COUNT; z++) {
        char z_path[PATH_BUF];
        snprintf(z_path, sizeof(z_path), "%s/chunk_%d_%d_z%d.txt", chunk_dir, cx, cy, z);
        FILE *zf = host_fopen(z_path, "w");
        if (!zf) continue;
        for (int row = 0; row < CHUNK_DIM; row++) {
            for (int col = 0; col < CHUNK_DIM; col++) {
                int sh = surface[row][col];
                char glyph = (z > sh) ? '_' : (z == sh) ? surface_glyph[row][col] : (z >= sh - 3) ? '.' : 's';
                fputc(glyph, zf);
            }
            fputc('\n', zf);
        }
        fclose(zf);
    }
}

/* A map wider or taller than one chunk is also written as one board the
 * existing 2D/3D readers already accept (up to 64). A 16x16 map does not
 * take this path, so its chunk files stay the only board. */
static int emit_full_board(const char *map_id, const char *desk_id) {
    char map_path[PATH_BUF];
    snprintf(map_path, sizeof(map_path), "%s/%s/map.txt", gbk(map_id), desk_id);
    FILE *f = host_fopen(map_path, "r");
    if (!f) return 0;
    char ex_glyphs[MAX_EXTRUDE_GLYPHS]; int ex_deltas[MAX_EXTRUDE_GLYPHS], ex_n, ex_default;
    load_extrusion_table(map_id, desk_id, ex_glyphs, ex_deltas, &ex_n, &ex_default);
    /* 256 matches bv_render_3d.c MAX_BOARD_DIM. Doom at 32 units/cell
     * is up to about 216 wide. 128 cut that board in half. */
    static char lines[256][260];
    int nrows = 0, ncols = 0;
    char buf[1024];
    while (nrows < 256 && fgets(buf, sizeof(buf), f)) {
        buf[strcspn(buf, "\r\n")] = '\0';
        int len = (int)strlen(buf);
        if (len > 256) len = 256;
        memcpy(lines[nrows], buf, (size_t)len);
        lines[nrows][len] = '\0';
        if (len > ncols) ncols = len;
        nrows++;
    }
    fclose(f);
    /* Taller-but-still-16-wide maps (test_terraces has filler rows) stay
     * on the single chunk. Only a wider map becomes the full board. */
    if (ncols <= CHUNK_DIM) return 0;
    char dir[PATH_BUF], cmd[PATH_BUF + 16];
    snprintf(dir, sizeof(dir), "%s/pieces/system/chunks/board_full", real_root);
#ifdef _WIN32
    win_mkdir_p(dir);      /* without it no page wider than one chunk was ever written on Windows */
#else
    snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", dir);
    { int _rc = system(cmd); (void)_rc; }
#endif
    for (int z = 0; z < Z_COUNT; z++) {
        char z_path[PATH_BUF];
        snprintf(z_path, sizeof(z_path), "%s/board_full_z%d.txt", dir, z);
        FILE *zf = host_fopen(z_path, "w");
        if (!zf) continue;
        for (int row = 0; row < nrows; row++) {
            int len = (int)strlen(lines[row]);
            for (int col = 0; col < ncols; col++) {
                char glyph = (col < len && lines[row][col]) ? lines[row][col] : 'f';
                int delta = ex_n > 0 ? ex_default : (glyph == 'W' ? 3 : 0);
                for (int i = 0; i < ex_n; i++) if (ex_glyphs[i] == glyph) { delta = ex_deltas[i]; break; }
                int sh = FLAT_SURFACE_Z + delta;
                char out = (z > sh) ? '_' : (z == sh) ? ((glyph == 'f') ? ',' : glyph) : (z >= sh - 3) ? '.' : 's';
                fputc(out, zf);
            }
            fputc('\n', zf);
        }
        fclose(zf);
    }
    return 1;
}

int main(int argc, char **argv) {
    if (argc < 4) {
        fprintf(stderr, "Usage: pc_generate_chunk.+x <seed> <chunk_x> <chunk_y> [flat|map:<map_id>[:<desk_id>]]\n");
        return 1;
    }
    resolve_root();

    unsigned int seed = (unsigned int)strtoul(argv[1], NULL, 10);
    int chunk_x = atoi(argv[2]);
    int chunk_y = atoi(argv[3]);
    int flat_mode = (argc >= 5 && strcmp(argv[4], "flat") == 0);
    static char map_id_buf[128];
    static char desk_id_buf[64];
    const char *map_id = NULL;
    snprintf(desk_id_buf, sizeof(desk_id_buf), "desk1");   /* real default: v1's only desk */
    if (argc >= 5 && strncmp(argv[4], "map:", 4) == 0) {
        const char *rest = argv[4] + 4;
        const char *colon = strchr(rest, ':');
        if (colon) {
            int mlen = (int)(colon - rest);
            if (mlen >= (int)sizeof(map_id_buf)) mlen = (int)sizeof(map_id_buf) - 1;
            memcpy(map_id_buf, rest, (size_t)mlen);
            map_id_buf[mlen] = '\0';
            snprintf(desk_id_buf, sizeof(desk_id_buf), "%s", colon + 1);
        } else {
            snprintf(map_id_buf, sizeof(map_id_buf), "%s", rest);
        }
        map_id = map_id_buf;
    }
    const char *desk_id = desk_id_buf;
    /* A book whose desks are not named desk1 (TSOTS: map001 ...): when no desk was given and desk1 has no map.txt, use the book's
     * first desk - game.pdl desk_1_id. Without this the File-menu load of such a book fell back to flat. */
    if (map_id && strcmp(desk_id_buf, "desk1") == 0) {
        char probe[PATH_BUF];
        snprintf(probe, sizeof(probe), "%s/%s/map.txt", gbk(map_id), desk_id_buf);
        if (host_access(probe) != 0) {
            char gp[PATH_BUF], gl[256];
            snprintf(gp, sizeof(gp), "%s/game.pdl", gbk(map_id));
            FILE *gf = host_fopen(gp, "r");
            if (gf) {
                while (fgets(gl, sizeof(gl), gf)) {
                    char *k = strstr(gl, "desk_1_id");
                    char *bar = k ? strchr(k, '|') : NULL;
                    if (!bar) continue;
                    bar++;
                    while (*bar == ' ') bar++;
                    bar[strcspn(bar, "\r\n")] = '\0';
                    while (bar[0] && bar[strlen(bar) - 1] == ' ') bar[strlen(bar) - 1] = '\0';
                    if (bar[0]) snprintf(desk_id_buf, sizeof(desk_id_buf), "%s", bar);
                    break;
                }
                fclose(gf);
            }
        }
    }

    char chunk_dir[PATH_BUF];
    char mkdir_cmd[PATH_BUF + 16];
    snprintf(chunk_dir, sizeof(chunk_dir), "%s/pieces/system/chunks/chunk_%d_%d", real_root, chunk_x, chunk_y);
#ifdef _WIN32
    win_mkdir_p(chunk_dir);
#else
    snprintf(mkdir_cmd, sizeof(mkdir_cmd), "mkdir -p '%s'", chunk_dir);
    { int _rc = system(mkdir_cmd); (void)_rc; }
#endif

    /* Per-column surface height: flat mode uses a fixed height
     * everywhere (real debug fixture, see is_tree_column()'s own header
     * comment above) - seeded mode keeps its real +/-2 hash variation
     * (base 16, middle of 32). Multiple biomes / real noise octaves are
     * later work (design §6), not Phase 1's bar either way. */
    int surface[CHUNK_DIM][CHUNK_DIM];
    char surface_glyph[CHUNK_DIM][CHUNK_DIM];
    for (int row = 0; row < CHUNK_DIM; row++)
        for (int col = 0; col < CHUNK_DIM; col++)
            surface_glyph[row][col] = ',';   /* real default: plain grass, same look as before this fix */
    int map_load_failed = 0;
    if (map_id) {
        map_load_failed = load_map_surface(map_id, desk_id, chunk_x * CHUNK_DIM, chunk_y * CHUNK_DIM, surface, surface_glyph);
    }
    if (!map_id || map_load_failed) {
        for (int row = 0; row < CHUNK_DIM; row++) {
            for (int col = 0; col < CHUNK_DIM; col++) {
                if (flat_mode) {
                    surface[row][col] = FLAT_SURFACE_Z;
                } else {
                    unsigned int h = hash_coord(seed, chunk_x, chunk_y, col, row);
                    int variation = (int)(h % 5) - 2; /* -2..+2 */
                    surface[row][col] = 16 + variation;
                }
            }
        }
        if (map_load_failed) {
            fprintf(stderr, "pc_generate_chunk: map '%s' not found, falling back to flat\n", map_id);
            map_id = NULL;
        }
    }

    for (int z = 0; z < Z_COUNT; z++) {
        char z_path[PATH_BUF];
        snprintf(z_path, sizeof(z_path), "%s/chunk_%d_%d_z%d.txt", chunk_dir, chunk_x, chunk_y, z);
        FILE *zf = host_fopen(z_path, "w");
        if (!zf) continue;
        for (int row = 0; row < CHUNK_DIM; row++) {
            for (int col = 0; col < CHUNK_DIM; col++) {
                int sh = surface[row][col];
                char glyph;
                /* Trees are REAL PHYMOJI ENTITIES now (phymoji.md §4b's
                 * own resolved decision, "Yes, switch trees to real
                 * entities now" - direct instruction), written below to
                 * phymoji_entities.txt, NOT embedded as terrain glyphs
                 * here anymore. Ground under a tree column is now plain
                 * grass, same as everywhere else. */
                if (z > sh) glyph = '_';                  /* air */
                else if (z == sh) glyph = surface_glyph[row][col]; /* real map glyph, was hardcoded ',' */
                else if (z >= sh - 3) glyph = '.';         /* dirt subsurface */
                else glyph = 's';                          /* stone below */
                fputc(glyph, zf);
            }
            fputc('\n', zf);
        }
        fclose(zf);
    }

    /* board_manifest.txt - real per-host data-bank board-viewer's own
     * resolve_board_path() reads (added this same session, see
     * &.widgits/board-viewer/ops/bv_compose_frame.c's own header
     * comment on that change). Points at THIS chunk's own Z-file base. */
    char manifest_path[PATH_BUF];
    snprintf(manifest_path, sizeof(manifest_path), "%s/pieces/system/board_manifest.txt", real_root);
    FILE *mf = host_fopen(manifest_path, "w");
    if (mf) {
        fprintf(mf, "z_base=pieces/system/chunks/chunk_%d_%d/chunk_%d_%d_z\n", chunk_x, chunk_y, chunk_x, chunk_y);
        fprintf(mf, "z_count=%d\n", Z_COUNT);
        /* floor_z: the layer BELOW the spawn level. Owner 2026-10-05: "the floor represents level 0", the
         * hero/xelector/entities live on level 1, and a board always loads at level 1. The HUD shows
         * (z - floor_z); open_pchq_board.sh resets the hero and xelector to floor_z + 1 on launch. */
        fprintf(mf, "floor_z=%d\n", FLAT_SURFACE_Z);
        fclose(mf);
    }
    if (map_id && emit_full_board(map_id, desk_id_buf)) {
        /* Other 16x16 slices listed in game.pdl. The window reads the
         * full board written above, not one slice. */
        char gp[PATH_BUF];
        snprintf(gp, sizeof(gp), "%s/game.pdl", gbk(map_id));
        FILE *gf = host_fopen(gp, "r");
        int cxs[64], cys[64], seen[64];
        for (int i = 0; i < 64; i++) { cxs[i] = cys[i] = 0; seen[i] = 0; }
        if (gf) {
            char gl[256];
            while (fgets(gl, sizeof(gl), gf)) {
                char *ck = strstr(gl, "chunk_");
                if (!ck) continue;
                int idx = -1;
                char axis = 0;
                if (sscanf(ck, "chunk_%d_%c", &idx, &axis) != 2 || idx < 0 || idx >= 64) continue;
                char *bar = strrchr(gl, '|');
                if (!bar) continue;
                int coord = atoi(bar + 1);
                seen[idx] = 1;
                if (axis == 'x') cxs[idx] = coord;
                if (axis == 'y') cys[idx] = coord;
            }
            fclose(gf);
            for (int i = 0; i < 64; i++) if (seen[i]) {
                int surface2[CHUNK_DIM][CHUNK_DIM];
                char glyphs2[CHUNK_DIM][CHUNK_DIM];
                if (load_map_surface(map_id, desk_id_buf, cxs[i] * CHUNK_DIM, cys[i] * CHUNK_DIM, surface2, glyphs2) == 0)
                    emit_chunk(cxs[i], cys[i], surface2, glyphs2);
            }
        }
        mf = host_fopen(manifest_path, "w");
        if (mf) {
            fprintf(mf, "z_base=pieces/system/chunks/board_full/board_full_z\n");
            fprintf(mf, "z_count=%d\n", Z_COUNT);
            fprintf(mf, "floor_z=%d\n", FLAT_SURFACE_Z);
            fclose(mf);
        }
    }

    /* world_01/state.txt - real world/tick state (design §5). */
    char world_dir[PATH_BUF];
    snprintf(world_dir, sizeof(world_dir), "%s/pieces/world_01", real_root);
#ifdef _WIN32
    win_mkdir_p(world_dir);
#else
    snprintf(mkdir_cmd, sizeof(mkdir_cmd), "mkdir -p '%s'", world_dir);
    { int _rc = system(mkdir_cmd); (void)_rc; }
#endif
    char world_state_path[PATH_BUF];
    snprintf(world_state_path, sizeof(world_state_path), "%s/state.txt", world_dir);
    write_kv(world_state_path, "name", "World 01");
    write_kv(world_state_path, "type", "world");
    write_kv_int(world_state_path, "seed", (long)seed);
    write_kv_int(world_state_path, "tick", 0);
    write_kv_int(world_state_path, "active", 1);

    /* REAL, NEW 2026-08-04, direct instruction ("] will start or stop
     * autotick... show time/date as variable in view screen"). Real
     * game clock, stored as whole game-seconds since a fixed base
     * epoch (2026-01-01T00:00:00 UTC, an arbitrary but real, stable
     * start point) - see pc_compose_frame.c's own advance_game_clock()
     * for the real elapsed-time-to-game-seconds math and pc_menu_input.
     * c's own TOGGLE_AUTOTICK handler for the '] ' key. Starts paused
     * (autotick_enabled=0) - a fresh world doesn't silently start
     * ticking before the player asks for it.
     *
     * REAL FIX 2026-08-04, direct instruction ("aomo viewer... we should
     * set it at daylight default"): base epoch alone (1767225600 =
     * 2026-01-01T00:00:00 UTC) put every fresh world at midnight -
     * pc_clock_daemon.c's update_celestial_body() then placed the sun
     * below the horizon from the very first frame. +43200s = same date
     * at 12:00:00 UTC (noon), so a new world's sun starts up and lit. */
    /* A desk switch used to force noon and autotick off, so a clock the player had started died on every page change. A world that already has the keys keeps them. A new world still starts at noon, paused. */
    long keep_epoch = 1767268800L;
    long keep_tick = 0;
    int have_clock = 0;
    {
        FILE *prev = host_fopen(world_state_path, "r");
        if (prev) {
            char pl[256];
            while (fgets(pl, sizeof pl, prev)) {
                if (!strncmp(pl, "game_time_epoch_sec=", 21)) { keep_epoch = atol(pl + 21); have_clock = 1; }
                if (!strncmp(pl, "autotick_enabled=", 17)) { keep_tick = atol(pl + 17); have_clock = 1; }
            }
            fclose(prev);
        }
    }
    write_kv_int(world_state_path, "game_time_epoch_sec", have_clock ? keep_epoch : 1767268800L);
    write_kv_int(world_state_path, "game_time_epoch_ms", (have_clock ? keep_epoch : 1767268800L) * 1000L);
    write_kv_int(world_state_path, "autotick_enabled", have_clock ? keep_tick : 0);
    if (!have_clock) {
        write_kv(world_state_path, "autotick_speed", "min");
        write_kv_int(world_state_path, "autotick_last_real_ms", 0);
    }

    /* REAL, NEW 2026-09-14 (EVENT-TRIGGER-LAYER-PLAN.md §3/§4) - the
     * MOVE handler in pc_menu_input.c reads this back to know which
     * map's events.pdl to check the player's position against. Empty
     * string (write_kv still writes the key) for procedural/flat worlds
     * - a blank map_id is the real, honest "no static map loaded, no
     * trigger check to run" signal, not a magic sentinel string. */
    write_kv(world_state_path, "map_id", map_id ? map_id : "");
    /* REAL, NEW 2026-09-15 (2) - desk switching's own live state, same
     * empty-means-nothing-loaded convention as map_id above. */
    write_kv(world_state_path, "desk_id", map_id ? desk_id : "");

    /* pieces/world_01/phymoji_entities.txt - real positioned phymoji
     * objects (phymoji.md §4b), one "entity_id,x,y,z" line per placed
     * tree, board-viewer's own bv_render_3d.c reads this generically
     * (any entity_id with a matching pieces/registry/phymoji_assets/
     * <entity_id>/voxels.csv works, not just trees). Same TREE_COUNT/
     * tree_col/tree_row fixed debug positions the OLD terrain-glyph
     * trees used, so the debug map's own layout doesn't shift. */
    if (flat_mode) {
        char phymoji_entities_path[PATH_BUF];
        snprintf(phymoji_entities_path, sizeof(phymoji_entities_path),
                 "%s/phymoji_entities.txt", world_dir);
        FILE *pef = host_fopen(phymoji_entities_path, "w");
        if (pef) {
            for (int i = 0; i < TREE_COUNT; i++) {
                int col = tree_col[i], row = tree_row[i];
                fprintf(pef, "tree_small,%d,%d,%d\n", col, row, surface[row][col] + 1);
            }
            fclose(pef);
        }

        /* pieces/world_01/animals.txt - real MOVABLE phymoji entities,
         * direct instruction ("give the chicken the master-ledger AI
         * mutaclysm zombies have, but just to walk randomly"). Kept
         * separate from phymoji_entities.txt on purpose: that file is
         * real static decoration (trees never move, tick_animals()
         * below never touches it); this one is real per-tick mutable
         * state, same "static template vs mutable instance" split
         * phymoji.md §3 already established for destructible voxels.
         * Same "entity_id,x,y,z" line format as phymoji_entities.txt so
         * board-viewer's own generic loader needs zero new parsing to
         * read this file too (see bv_render_3d.c's own
         * load_phymoji_world_entities(), updated this same session to
         * read both files). */
        char animals_path[PATH_BUF];
        snprintf(animals_path, sizeof(animals_path), "%s/animals.txt", world_dir);
        FILE *af = host_fopen(animals_path, "w");
        if (af) {
            int chick_col = 8, chick_row = 5;
            fprintf(af, "chicken,%d,%d,%d\n", chick_col, chick_row, surface[chick_row][chick_col] + 1);
            fclose(af);
        }
    } else {
        /* Book/map path: the test trees and chicken belong to the flat
         * debug world only. bv_render_3d reads these two files for every
         * book, so a stale copy from the last flat run drew a chicken and
         * trees inside Doom. Write both empty (owner + grok 2026-10-09). */
        const char *names[2] = { "phymoji_entities.txt", "animals.txt" };
        for (int ni = 0; ni < 2; ni++) {
            char ep[PATH_BUF];
            snprintf(ep, sizeof(ep), "%s/%s", world_dir, names[ni]);
            FILE *ef = host_fopen(ep, "w");
            if (ef) fclose(ef);
        }
    }

    /* hero_01/state.txt - real entity, universal schema per
     * PORTABLE_ENTITY_ARCHITECTURE.md §3 (entity_type/hp/pos_x/pos_y/
     * owner_id), PLUS aomorai-editor's own pos_z (real Z-axis, this
     * time correctly on the HERO's own entity state, not
     * pieces/system/config.txt like the original mutation had it - see
     * mutant-clone.txt). Placed standing on the chunk's own center
     * column surface (col=8,row=8), one Z above the grass tile itself
     * (surface[8][8] is the grass block's own Z; the hero stands ON
     * it, one level higher). */
    char hero_dir[PATH_BUF];
    snprintf(hero_dir, sizeof(hero_dir), "%s/pieces/hero_01", real_root);
#ifdef _WIN32
    win_mkdir_p(hero_dir);
#else
    snprintf(mkdir_cmd, sizeof(mkdir_cmd), "mkdir -p '%s'", hero_dir);
    { int _rc = system(mkdir_cmd); (void)_rc; }
#endif
    /* Real map mode spawns at a fixed, known-walkable floor tile
     * (row=1,col=1 - cdda_sample's own 'f' floor ring) rather than the
     * procedural center column (8,8) - cdda_sample's own (8,8) is a
     * real registered event tile (the door, events.pdl's own
     * `x=8 y=8 glyph=D` row), so spawning there would land the player
     * directly on an event before the trigger-layer proof even starts
     * moving. Procedural/flat worlds keep the original center spawn. */
    /* No START.txt used to mean (1,1) on every real map. The selector
     * still defaults to board_w/2, so the edit board opened with the
     * piece in the corner and the selector at 8,8. The center is the
     * fallback. (1,1) stays only for a page whose center is an event
     * (cdda_sample's door, events.pdl `x=8 y=8`). */
    int spawn_col = 8;
    int spawn_row = 8;
    if (map_id && map_id[0]) {
        char epath[PATH_BUF];
        snprintf(epath, sizeof(epath), "%s/events.pdl", gbk(map_id));
        FILE *ef = host_fopen(epath, "r");
        if (ef) {
            char eline[256];
            while (fgets(eline, sizeof(eline), ef)) {
                if (strstr(eline, "x=8") && strstr(eline, "y=8")) {
                    spawn_col = 1;
                    spawn_row = 1;
                    break;
                }
            }
            fclose(ef);
        }
    }
    /* The S on the page is the player start. START.txt is that cell.
     * The fallback is above: the center, or (1,1) for a page whose center is an event. The
     * surface table is one 16x16 chunk, so a start outside it must
     * not index that table. */
    if (map_id && desk_id && desk_id[0]) {
        char spath[PATH_BUF];
        snprintf(spath, sizeof(spath), "%s/%s/START.txt",
                 gbk(map_id), desk_id);
        FILE *sf = host_fopen(spath, "r");
        if (sf) {
            char line[128];
            int sx = -1, sy = -1;
            while (fgets(line, sizeof(line), sf)) {
                if (strncmp(line, "x=", 2) == 0) sx = atoi(line + 2);
                else if (strncmp(line, "y=", 2) == 0) sy = atoi(line + 2);
            }
            fclose(sf);
            if (sx >= 0 && sy >= 0 && sx < 256 && sy < 256) {
                spawn_col = sx;
                spawn_row = sy;
            }
        }
    }
    int spawn_z = 0;
    if (spawn_row < CHUNK_DIM && spawn_col < CHUNK_DIM)
        spawn_z = surface[spawn_row][spawn_col] + 1;
    int spawn_cx = spawn_col / CHUNK_DIM;
    int spawn_cy = spawn_row / CHUNK_DIM;

    char hero_state_path[PATH_BUF];
    snprintf(hero_state_path, sizeof(hero_state_path), "%s/state.txt", hero_dir);
    { const char *nh = getenv("PCHQ_NO_HERO"); if (nh && nh[0] == '1') { unlink(hero_state_path); } else {   /* PCHQ_NO_HERO=1: a board that drives its own rig: tokens has no hero placeholder (owner 2026-11-26) */
    write_kv(hero_state_path, "entity_type", "hero");
    write_kv_int(hero_state_path, "hp", 20);
    write_kv_int(hero_state_path, "pos_x", spawn_col);
    write_kv_int(hero_state_path, "pos_y", spawn_row);
    write_kv_int(hero_state_path, "pos_z", spawn_z);
    write_kv(hero_state_path, "owner_id", "player");
    write_kv_int(hero_state_path, "chunk_x", spawn_cx);
    write_kv_int(hero_state_path, "chunk_y", spawn_cy); } }

    /* pieces/xelector_01/state.txt - real, separate cursor entity, per
     * civ-vs-piece.md §6a's own real precedent citation (fuzz-op's own
     * live pieces/xlector/state.txt fixture - a genuinely separate
     * piece, not fields tacked onto hero's own state, which the FIRST
     * pass of this op incorrectly did - see hero_state_path's own
     * now-dead interact_mode/xlector_pos_x/y writes above, left in
     * place harmlessly per this house's own "unused extra fields are
     * fine" convention rather than stripped mid-session). The xelector
     * is a free-roaming CURSOR, not the player - starts possessing the
     * hero by default (mutaclysm's own real possessed_id shape: "none"
     * or a target piece_id), but its own pos_x/y/z move independently
     * of whatever it currently possesses - board-viewer's own z/x
     * handling (ops/bv_menu_input.c, this same session) writes THIS
     * file's pos_z directly, unconstrained by gravity/collision/any
     * other entity rule, matching "even into the sky or underground"
     * per direct instruction. */
    char xelector_dir[PATH_BUF];
    snprintf(xelector_dir, sizeof(xelector_dir), "%s/pieces/xelector_01", real_root);
#ifdef _WIN32
    win_mkdir_p(xelector_dir);
#else
    snprintf(mkdir_cmd, sizeof(mkdir_cmd), "mkdir -p '%s'", xelector_dir);
    { int _rc = system(mkdir_cmd); (void)_rc; }
#endif
    char xelector_state_path[PATH_BUF];
    snprintf(xelector_state_path, sizeof(xelector_state_path), "%s/state.txt", xelector_dir);
    write_kv(xelector_state_path, "entity_type", "xelector");
    write_kv_int(xelector_state_path, "pos_x", spawn_col);
    write_kv_int(xelector_state_path, "pos_y", spawn_row);
    write_kv_int(xelector_state_path, "pos_z", spawn_z);
    /* Owner 2026-10-05: the xelector starts as a FREE cursor (possessed_id=none), so
     * the arrow keys move the xelector and it can select the hero, cursword or any
     * entity; possession is explicit (Enter on an entity). It used to be seeded as
     * "hero_01", which made arrows drive the hero from the first keypress. */
    write_kv(xelector_state_path, "possessed_id", "none");
    write_kv_int(xelector_state_path, "chunk_x", spawn_cx);
    write_kv_int(xelector_state_path, "chunk_y", spawn_cy);

    printf("chunk_%d_%d generated: seed=%u surface_center=%d\n", chunk_x, chunk_y, seed, surface[8][8]);
    return 0;
}
