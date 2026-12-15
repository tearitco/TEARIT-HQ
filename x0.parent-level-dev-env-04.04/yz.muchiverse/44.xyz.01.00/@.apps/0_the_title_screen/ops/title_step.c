/* title_step (2026-12-13; fall_max.txt added 2026-12-15 by opencode/subq-savant-1.4-free via oc_job_op job mv_fall, read by me): the pure walking and interaction rule of a small room page. No files are written.
 *   title_step <desk_dir> spawn                          print POS from the last "spawn x y" line of hotspots.txt
 *   title_step <desk_dir> <x> <y> <left|right|up|down|enter>
 *   title_step <desk_dir> reach                          (2026-12-14) walk from the spawn over the same move rule: REACH yes <steps> <label> or REACH NO - <label> per hotspot
 * DATA <desk_dir>/map.txt: one text line per room row, one digit character per cell (the cell's height
 *      glyph); the first line is row y=0, the first character is column x=0.
 *      <desk_dir>/hotspots.txt: x TAB y TAB label TAB verb TAB arg per hotspot, then a last line "spawn x y".
 *      <desk_dir>/geom_cells.txt (optional): one cell per line, "x y h" (three integers, h 0..9).
 *      A line may end with a "#rrggbb" colour (geom_op writes one). Lines starting with # and lines that are not three integers are ignored; a later line for the
 *      same cell wins; any number of cells is kept (a grid; 2026-12-14, was capped at 8192 and silently dropped the rest). A listed cell's EFFECTIVE
 *      glyph is the larger of its map.txt character and the digit of h: geometry raises terrain but
 *      never lowers it (height 3 on sea 1 makes 3, under a building 9 it stays 9). The effective glyph
 *      is used for the BLOCKED digit comparison and for the cell you stand on. A missing file means
 *      no override.
 *      <desk_dir>/step_up.txt (optional, 2026-12-14): one integer N 1..35 = the tallest RISE one walking move may climb (a hill is walked up in steps of N); a missing file means 0 = never up. Glyph heights: 0-9 then A=10 .. Z=35.
 *      <desk_dir>/fall_max.txt (optional, 2026-12-15, precedent: rmmc rules.pdl fall_max): one integer N >= 0 = the largest DROP one walking move may make, a drop being the current cell's effective glyph level minus the target cell's effective glyph level (the same glyph value function used for heights: 0-9 then A=10 .. Z=35). A walking move that drops more than N is BLOCKED exactly like the other blocked moves (POS with the position unchanged, then BLOCKED). A missing file, or a file that does not start with a number, means NO LIMIT, so the op then behaves byte for byte as title_step.c did. 0 means no drop at all (a flat move is still allowed). Climbing is unchanged: step_up.txt still rules every RISE. The rule applies to the four walking keys and to the reach verb (which walks with the same move rule), not to enter or spawn.
 *      <desk_dir>/blocked_glyphs.txt (optional): one line of characters (e.g. "1"); spaces and
 *      newlines are ignored. A walking move into a cell whose EFFECTIVE glyph is one of them is
 *      BLOCKED. A missing file or an empty line means no extra blocking.
 * RULE a walking key moves one cell (left x-1, right x+1, up y-1, down y+1). Always print "POS <x> <y>"
 *      first (new position, or unchanged when blocked). BLOCKED (on the line after POS) when the target
 *      is outside the map, is a hotspot cell, its effective glyph is a blocked glyph, its effective
 *      digit is greater than the current cell's effective digit, or (2026-12-15) it drops more than fall_max.
 *      Then "HINT <label>: press Enter" for the first hotspot (file order) in a neighbour cell of the
 *      final position, else "HINT -". key enter prints "ACT <verb> <arg>" for the first neighbour
 *      hotspot in file order, else "NOTHING", with no POS or HINT.
 * Exit: 0 ok, 2 bad usage / unknown key / (x,y) outside the map, 4 a file cannot be read or (spawn) no spawn line.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/title_step.+x ops/title_step.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define LBUF 8192   /* 2026-12-14: the page is DYNAMIC now (rows are malloc'd from the file, geometry and hotspot masks are one calloc of rows x widest-row); no row or width cap except memory. Was MAXROW 512 and static char [512][8192] x2 = 8 MB */
static char desk[3000];
static char **mrows; static int *roww, nrow, maxw_g; static char *hmask;
static char *gh;   /* geometry height per cell: 0 = none, else the digit character (2026-12-14: a GRID, was a 8192-cell list; the town has 87,517 cells and every cell past the first 8192 was silently ignored, so most of its walls and roads did not block a walk) */
static char bglyph[LBUF]; static int nbglyph;
static int step_up;   /* 2026-12-14: step_up.txt, optional, one integer: the tallest RISE a walking move may climb (default 0 = the old rule: never up). Heights are glyph levels: 0-9, then A=10 .. Z=35. */
static int fall_max, has_fall_max;   /* 2026-12-15: fall_max.txt, optional, one integer N >= 0: the largest DROP a walking move may make (default: no limit, has_fall_max = 0, so the old behaviour is kept exactly). Heights are glyph levels: 0-9, then A=10 .. Z=35. */
static struct { int x, y; char *label, *verb, *arg; } *hot; static int nhot, chot;
static int spawn_x, spawn_y, has_spawn;
static int hmask_ready;
static char *xstrdup(const char *s) { size_t n = strlen(s) + 1; char *p = malloc(n); if (p) memcpy(p, s, n); return p; }
static int parse_int(const char *s, int *v) { char *e; long n; if (!s || !*s) return 0; n = strtol(s, &e, 10); if (e == s || *e) return 0; *v = (int)n; return 1; }
static void strip_nl(char *s) { s[strcspn(s, "\r\n")] = 0; }
static int load_map(void) {
    char p[3400]; snprintf(p, sizeof p, "%s/map.txt", desk); FILE *f = fopen(p, "r");
    if (!f) { fprintf(stderr, "title_step: cannot read %s\n", p); return -1; }
    char *ln = NULL; size_t lcap = 0; ssize_t got; int cap = 0; nrow = 0; maxw_g = 0;
    while ((got = getline(&ln, &lcap, f)) >= 0) { strip_nl(ln);
        if (nrow >= cap) { int nc = cap ? cap * 2 : 256; char **nm = realloc(mrows, (size_t)nc * sizeof *nm); int *nw = realloc(roww, (size_t)nc * sizeof *nw); if (!nm || !nw) { fclose(f); return -1; } mrows = nm; roww = nw; cap = nc; }
        size_t L = strlen(ln); mrows[nrow] = malloc(L + 1); if (!mrows[nrow]) { fclose(f); return -1; } memcpy(mrows[nrow], ln, L + 1); roww[nrow] = (int)L; if ((int)L > maxw_g) maxw_g = (int)L; nrow++; }
    free(ln); fclose(f);
    gh = calloc((size_t)(nrow ? nrow : 1) * (size_t)(maxw_g ? maxw_g : 1), 1); hmask = calloc((size_t)(nrow ? nrow : 1) * (size_t)(maxw_g ? maxw_g : 1), 1); if (!gh || !hmask) return -1;
    return 0; }
static void load_geom(void) {
    char p[3400], ln[LBUF]; snprintf(p, sizeof p, "%s/geom_cells.txt", desk); FILE *f = fopen(p, "r");
    if (!f) return;
    while (fgets(ln, sizeof ln, f)) {
        int x, y, h, n = 0; strip_nl(ln);
        if (ln[0] == '#') continue;
        if (sscanf(ln, "%d %d %d%n", &x, &y, &h, &n) != 3) continue;
        while (ln[n] == ' ' || ln[n] == '\t') n++;
        if ((ln[n] && ln[n] != 0x23) || h < 0 || h > 9) continue;   /* a trailing "#rrggbb" colour (geom_op writes "x y h #rrggbb") is allowed; any other text means the line is not a cell */
        if (x >= 0 && y >= 0 && y < nrow && x < maxw_g) gh[(size_t)y * maxw_g + x] = (char)('0' + h); }   /* a later line for the same cell wins */
    fclose(f); }
static void load_blocked(void) {
    char p[3400]; snprintf(p, sizeof p, "%s/blocked_glyphs.txt", desk); FILE *f = fopen(p, "r");
    if (!f) return;
    int c; while ((c = fgetc(f)) != EOF) { if (c == '\n' || c == '\r' || c == ' ') continue; if (nbglyph < LBUF - 1) bglyph[nbglyph++] = (char)c; }
    fclose(f); }
static char eff_char(int x, int y) {
    char c = mrows[y][x];
    if (gh[(size_t)y * maxw_g + x] > c) c = gh[(size_t)y * maxw_g + x];
    return c; }
static int hlev(char c) { static const char HG[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabdefghijklmnopqrstuvwxyz"; const char *p = c ? strchr(HG, c) : NULL; return p ? (int)(p - HG) : 0; }   /* heights 0..60 (2026-12-14, same table as terrain_op.c: 'c' skipped) */
static void load_stepup(void) { char p[3400]; snprintf(p, sizeof p, "%s/step_up.txt", desk); FILE *f = fopen(p, "r"); step_up = 0; if (!f) return; int v; if (fscanf(f, "%d", &v) == 1 && v > 0 && v < 62) step_up = v; fclose(f); }
static void load_fallmax(void) { char p[3400]; snprintf(p, sizeof p, "%s/fall_max.txt", desk); FILE *f = fopen(p, "r"); fall_max = 0; has_fall_max = 0; if (!f) return; int v; if (fscanf(f, "%d", &v) == 1 && v >= 0) { fall_max = v; has_fall_max = 1; } fclose(f); }   /* 2026-12-15: a missing file or one that does not start with a number means NO LIMIT */
static int is_bglyph(char c) { for (int i = 0; i < nbglyph; i++) if (bglyph[i] == c) return 1; return 0; }
static int add_hot(int x, int y, char *label, char *verb, char *arg) {
    if (nhot >= chot) { int nc = chot ? chot * 2 : 16; void *np = realloc(hot, (size_t)nc * sizeof *hot); if (!np) return -1; hot = np; chot = nc; }
    hot[nhot].x = x; hot[nhot].y = y; hot[nhot].label = xstrdup(label); hot[nhot].verb = xstrdup(verb); hot[nhot].arg = xstrdup(arg);
    if (!hot[nhot].label || !hot[nhot].verb || !hot[nhot].arg) return -1;
    nhot++; return 0; }
static int load_hotspots(void) {
    char p[3400]; snprintf(p, sizeof p, "%s/hotspots.txt", desk); FILE *f = fopen(p, "r");
    if (!f) { fprintf(stderr, "title_step: cannot read %s\n", p); return -1; }
    char ln[LBUF]; nhot = 0; has_spawn = 0;
    while (fgets(ln, sizeof ln, f)) { strip_nl(ln); if (!ln[0]) continue;
        if (!strncmp(ln, "spawn", 5) && (ln[5] == ' ' || ln[5] == '\t')) { int sx, sy; if (sscanf(ln + 5, "%d %d", &sx, &sy) == 2) { spawn_x = sx; spawn_y = sy; has_spawn = 1; } continue; }
        char *fld[5]; int nf = 0; fld[nf++] = ln; char *c = ln;
        while (nf < 5) { char *t = strchr(c, '\t'); if (!t) break; *t = 0; fld[nf++] = t + 1; c = t + 1; }
        if (nf < 5) continue;
        int x, y; if (!parse_int(fld[0], &x) || !parse_int(fld[1], &y)) continue;
        if (add_hot(x, y, fld[2], fld[3], fld[4])) { fclose(f); return -1; } }
    fclose(f); return 0; }
static int is_hotspot(int x, int y) { if (hmask_ready) return hmask[(size_t)y * maxw_g + x]; for (int i = 0; i < nhot; i++) if (hot[i].x == x && hot[i].y == y) return 1; return 0; }
static void build_hmask(void) { for (int i = 0; i < nhot; i++) if (hot[i].y >= 0 && hot[i].y < nrow && hot[i].x >= 0 && hot[i].x < maxw_g) hmask[(size_t)hot[i].y * maxw_g + hot[i].x] = 1; hmask_ready = 1; }   /* an O(1) hotspot test: reach walks a whole page */
static int find_neighbour(int x, int y) {
    for (int i = 0; i < nhot; i++) { int dx = hot[i].x - x, dy = hot[i].y - y; if (dx < 0) dx = -dx; if (dy < 0) dy = -dy; if (dx + dy == 1) return i; }
    return -1; }
static int step_ok(int x, int y, int nx, int ny) {   /* THE move rule, shared by a walk and by `reach`: inside the map, not a hotspot cell, not a blocked glyph, never UP to a taller cell, and (2026-12-15) never a DROP larger than fall_max */
    if (nx < 0 || ny < 0 || ny >= nrow || nx >= roww[ny]) return 0;
    if (is_hotspot(nx, ny)) return 0;
    if (is_bglyph(eff_char(nx, ny))) return 0;
    if (step_up == 0) { if (eff_char(nx, ny) > eff_char(x, y)) return 0; }
    else if (hlev(eff_char(nx, ny)) > hlev(eff_char(x, y)) + step_up) return 0;
    if (has_fall_max && hlev(eff_char(x, y)) - hlev(eff_char(nx, ny)) > fall_max) return 0;
    return 1; }
static int usage(void) { fprintf(stderr, "usage: title_step <desk_dir> spawn| <x> <y> <left|right|up|down|enter>\n"); return 2; }
int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[2], "spawn")) {
        snprintf(desk, sizeof desk, "%s", argv[1]);
        if (load_map() || load_hotspots()) return 4;
        if (!has_spawn) { fprintf(stderr, "title_step: no spawn line in hotspots.txt\n"); return 4; }
        printf("POS %d %d\n", spawn_x, spawn_y); return 0; }
    if (argc == 3 && !strcmp(argv[2], "reach")) {   /* reach (2026-12-14): a breadth-first WALK from the spawn over the real move rule (step_ok); for every hotspot: can a cell beside it be stood on (so Enter works), and the fewest steps. A mission whose hotspot says NO can never be finished. */
        snprintf(desk, sizeof desk, "%s", argv[1]);
        if (load_map() || load_hotspots()) return 4;
        load_geom(); load_blocked(); load_stepup(); load_fallmax(); build_hmask();
        if (!has_spawn) { fprintf(stderr, "title_step: no spawn line in hotspots.txt\n"); return 4; }
        if (spawn_y < 0 || spawn_y >= nrow || spawn_x < 0 || spawn_x >= roww[spawn_y]) { fprintf(stderr, "title_step: the spawn is outside the map\n"); return 4; }
        int maxw = maxw_g;
        long cells = (long)nrow * maxw; int *dist = malloc((size_t)cells * sizeof *dist); int *q = malloc((size_t)cells * sizeof *q); if (!dist || !q) return 4;
        for (long i = 0; i < cells; i++) dist[i] = -1;
        static const int DX[4] = { 1, -1, 0, 0 }, DY[4] = { 0, 0, 1, -1 };
        long qh = 0, qt = 0; dist[(long)spawn_y * maxw + spawn_x] = 0; q[qt++] = spawn_y * maxw + spawn_x;
        while (qh < qt) { int cur = q[qh++]; int cy = cur / maxw, cx = cur % maxw;
            for (int d = 0; d < 4; d++) { int nx = cx + DX[d], ny = cy + DY[d]; if (!step_ok(cx, cy, nx, ny)) continue; if (dist[(long)ny * maxw + nx] >= 0) continue; dist[(long)ny * maxw + nx] = dist[cur] + 1; q[qt++] = ny * maxw + nx; } }
        int unreach = 0;
        for (int i = 0; i < nhot; i++) { int best = -1;
            for (int d = 0; d < 4; d++) { int nx = hot[i].x + DX[d], ny = hot[i].y + DY[d]; if (ny < 0 || ny >= nrow || nx < 0 || nx >= roww[ny]) continue; int v = dist[(long)ny * maxw + nx]; if (v >= 0 && (best < 0 || v < best)) best = v; }
            if (best < 0) { unreach++; printf("REACH NO - %s\n", hot[i].label); } else printf("REACH yes %d %s\n", best, hot[i].label); }
        printf("REACHABLE %d of %d hotspots\n", nhot - unreach, nhot); free(dist); free(q); return 0; }
    if (argc != 5) return usage();
    int x, y; if (!parse_int(argv[2], &x) || !parse_int(argv[3], &y)) return usage();
    const char *key = argv[4]; int dx = 0, dy = 0, enter = 0;
    if (!strcmp(key, "left")) dx = -1; else if (!strcmp(key, "right")) dx = 1;
    else if (!strcmp(key, "up")) dy = -1; else if (!strcmp(key, "down")) dy = 1;
    else if (!strcmp(key, "enter")) enter = 1; else return usage();
    snprintf(desk, sizeof desk, "%s", argv[1]);
    if (load_map() || load_hotspots()) return 4;
    load_geom(); load_blocked(); load_stepup(); load_fallmax(); build_hmask();
    if (x < 0 || y < 0 || y >= nrow || x >= roww[y]) { fprintf(stderr, "title_step: (%d,%d) outside the map\n", x, y); return 2; }
    if (enter) { int i = find_neighbour(x, y); if (i >= 0) printf("ACT %s %s\n", hot[i].verb, hot[i].arg); else printf("NOTHING\n"); return 0; }
    int nx = x + dx, ny = y + dy, blocked = !step_ok(x, y, nx, ny);
    if (blocked) { nx = x; ny = y; }
    printf("POS %d %d\n", nx, ny);
    if (blocked) printf("BLOCKED\n");
    int i = find_neighbour(nx, ny);
    if (i >= 0) printf("HINT %s: press Enter\n", hot[i].label); else printf("HINT -\n");
    return 0; }
