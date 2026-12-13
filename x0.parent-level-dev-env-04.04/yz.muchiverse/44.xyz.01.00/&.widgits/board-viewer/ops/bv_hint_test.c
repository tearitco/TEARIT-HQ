/* bv_hint_test - the HUD HINT LINE (owner 2026-12-13: "a hint on top of the screen like hud text but in pink"). Scratch project in argv[1], the font folder to copy in argv[2]
 * (<pchq>/pieces/registry/fonts/ascii). The REAL engine (env BV3D_BIN) draws a frame; the pink pixels (255,105,180 within 8) in the top 40 rows are counted.
 * Checks: no hint.txt = no pink; hint.txt text= = pink pixels, centred (the pink columns straddle the middle); color=0,255,0 = no pink but green;
 * hud.pdl OPT hud_hint 0 = no pink again; an empty text= = no pink. Exit 0 = all held, 1 = a check failed, 2 = setup/run problem. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#define W 640
#define H 480
static char dir[600]; static int bad = 0; static unsigned char fr[W * H * 4];
static void wr(const char *rel, const char *txt) { char p[800]; snprintf(p, sizeof p, "%s/%s", dir, rel); FILE *f = fopen(p, "w"); if (!f) { perror(p); exit(2); } fputs(txt, f); fclose(f); }
static void md(const char *rel) { char p[800]; snprintf(p, sizeof p, "%s/%s", dir, rel); mkdir(p, 0755); }
static void setup(const char *fonts) { md(""); md("pieces"); md("pieces/system"); md("pieces/display"); md("pieces/world_01"); md("pieces/xelector_01"); md("pieces/registry"); md("pieces/registry/fonts");
    char cmd[1700]; snprintf(cmd, sizeof cmd, "cp -r '%s' '%s/pieces/registry/fonts/ascii'", fonts, dir); if (system(cmd)) exit(2);
    wr("pieces/world_01/state.txt", "desk_id=d1\nmap_id=m\n"); char rows[800] = ""; for (int i = 0; i < 8; i++) strcat(rows, "........................................\n"); wr("pieces/system/board.txt", rows);
    char b[900]; snprintf(b, sizeof b, "focused_project_root=%s\nrender_mode=1\ncamera_mode=3\nselector_x=4\nselector_y=4\n", dir); wr("pieces/system/bv_state.txt", b);
    wr("pieces/xelector_01/state.txt", "entity_type=xelector\npos_x=4\npos_y=4\npos_z=1\n"); }
static void hud(int hint_on) { char b[300]; snprintf(b, sizeof b, "OPT | hud_enabled | 1\nOPT | hud_coords | 0\nOPT | hud_time | 0\nOPT | hud_possess | 0\nOPT | hud_pick | 0\nOPT | hud_minimap | 0\nOPT | hud_hint | %d\nKEY | hud_scale | 1\n", hint_on); wr("pieces/system/hud.pdl", b); }
static int frame(void) { const char *bin = getenv("BV3D_BIN"); if (!bin) bin = "ops/+x/bv_render_3d.+x"; char abs[800]; if (bin[0] != '/') { char cw[512]; if (!getcwd(cw, sizeof cw)) return 2; snprintf(abs, sizeof abs, "%s/%s", cw, bin); } else snprintf(abs, sizeof abs, "%s", bin);
    char cmd[1700]; snprintf(cmd, sizeof cmd, "cd '%s' && timeout 60 '%s' >/dev/null 2>&1", dir, abs); if (system(cmd) != 0) return 2;
    char p[800]; snprintf(p, sizeof p, "%s/pieces/display/rgb_frame_3d_overlay.raw", dir); FILE *f = fopen(p, "rb"); if (!f) return 2; size_t n = fread(fr, 1, sizeof fr, f); fclose(f); return n == sizeof fr ? 0 : 2; }
static int near(int a, int b) { return a > b - 8 && a < b + 8; }
/* count pixels of colour (r,g,b) in the top 40 rows; *minx / *maxx = their column span */
static int count(int r, int g, int b, int *minx, int *maxx) { int n = 0; *minx = W; *maxx = -1; for (int y = 0; y < 40; y++) for (int x = 0; x < W; x++) { const unsigned char *p = fr + ((size_t)y * W + x) * 4; if (near(p[0], r) && near(p[1], g) && near(p[2], b)) { n++; if (x < *minx) *minx = x; if (x > *maxx) *maxx = x; } } return n; }
static void check(int ok, const char *what) { printf("%s: %s\n", ok ? "ok  " : "FAIL", what); if (!ok) bad = 1; }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: %s <scratch dir> <fonts dir>\n", argv[0]); return 2; } snprintf(dir, sizeof dir, "%s", argv[1]); int lo, hi, n;
    setup(argv[2]); hud(1);
    if (frame()) { fprintf(stderr, "engine run failed\n"); return 2; } n = count(255, 105, 180, &lo, &hi); printf("no hint file: pink pixels %d\n", n); check(n == 0, "no hint.txt: no pink pixel in the top rows");
    wr("pieces/display/hint.txt", "text=Press ] to take control of Asa\n"); if (frame()) return 2; n = count(255, 105, 180, &lo, &hi); printf("hint: pink pixels %d, columns %d..%d\n", n, lo, hi);
    check(n > 60, "hint.txt text=: pink pixels are drawn"); check(lo < W / 2 && hi > W / 2, "the hint is centred (its pink columns straddle the middle)"); check(lo > 40 && hi < W - 40, "the hint is not jammed in a corner");
    wr("pieces/display/hint.txt", "text=Press ] to take control of Asa\ncolor=0,255,0\n"); if (frame()) return 2; n = count(255, 105, 180, &lo, &hi); int g = count(0, 255, 0, &lo, &hi); printf("green hint: pink %d, green %d\n", n, g);
    check(n == 0 && g > 60, "color=0,255,0: the same line is green, not pink");
    wr("pieces/display/hint.txt", "text=Press ] to take control of Asa\n"); hud(0); if (frame()) return 2; n = count(255, 105, 180, &lo, &hi); printf("hud_hint 0: pink pixels %d\n", n); check(n == 0, "OPT hud_hint 0 hides the hint");
    hud(1); wr("pieces/display/hint.txt", "text=\n"); if (frame()) return 2; n = count(255, 105, 180, &lo, &hi); check(n == 0, "an empty text= draws nothing");
    return bad; }
