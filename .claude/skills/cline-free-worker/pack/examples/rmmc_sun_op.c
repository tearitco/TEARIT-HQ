/* rmmc_sun_op - the sun and moon follow the GAME's day (D237, owner 2026-12-08: reuse the existing day/night cycle that uses the sun).
 * The vox clock (DAYLIGHT rows, minute_of(turn)) already decides when sleep is allowed; the 3D engine's sun_01 / moon_01 pieces were driven by the
 * wall clock (pc_clock_daemon update_celestial_body), so the sky and the bed disagreed. This op writes the SAME orbit (same constants, same formula,
 * period = one game day) from a game minute: a PROJECTION (derived, safe to delete, the ledger is untouched).
 *   rmmc_sun_op <pchq_root> <minute> <day_minutes>    writes <root>/pieces/sun_01/state.txt and moon_01 (half a cycle apart) and the time of day of world_01 game_time_epoch_sec (the sky and the HUD clock read it)
 * Exit 0 ok | 2 usage | 6 write failed.  Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/rmmc_sun_op.+x rmmc_sun_op.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <limits.h>
#include <unistd.h>
#include <sys/stat.h>
#define CX 8.0
#define CY 20.0
#define CZ 8.0
#define OA 40.0
#define OB 6.0
#define OH 30.0
static int body(const char *root, const char *id, double frac, double phase) {
    double ang = frac * 2.0 * M_PI - M_PI / 2.0 + phase; char d[PATH_MAX + 64], p[PATH_MAX + 96], t[PATH_MAX + 112];
    snprintf(d, sizeof d, "%s/pieces/%s", root, id); snprintf(p, sizeof p, "%s/state.txt", d); snprintf(t, sizeof t, "%s.tmp", p);
    if (access(d, F_OK) != 0) { char c[PATH_MAX + 80]; snprintf(c, sizeof c, "%s/pieces", root); if (access(c, F_OK) != 0) return 6; if (mkdir(d, 0755)) return 6; }
    FILE *o = fopen(t, "w"); if (!o) return 6;
    fprintf(o, "entity_type=celestial_body\npos_x=%.2f\npos_y=%.2f\npos_z=%.2f\n", CX + cos(ang) * OA, CY + sin(ang) * OH, CZ + sin(ang) * OB);
    if (fclose(o) || rename(t, p)) { remove(t); return 6; } return 0; }
/* the engine's SKY brightness and HUD clock read pieces/world_01/state.txt game_time_epoch_sec (bv_render_3d.c compute_sun_light_level): keep the DATE, replace the time of day with the game minute. autotick_enabled=0 in this book, so nothing else advances it. Absent file = nothing to do. */
static int world_clock(const char *root, long m) {
    char p[PATH_MAX + 96], t[PATH_MAX + 112], l[512]; snprintf(p, sizeof p, "%s/pieces/world_01/state.txt", root); snprintf(t, sizeof t, "%s.tmp", p);
    FILE *in = fopen(p, "r"); if (!in) return 0; FILE *o = fopen(t, "w"); if (!o) { fclose(in); return 6; } long long ep = 1767268800LL;
    while (fgets(l, sizeof l, in)) if (!strncmp(l, "game_time_epoch_sec=", 20)) ep = atoll(l + 20);
    rewind(in); long long nep = ep - ((ep % 86400 + 86400) % 86400) + (long long)m * 60;
    while (fgets(l, sizeof l, in)) { if (!strncmp(l, "game_time_epoch_sec=", 20)) fprintf(o, "game_time_epoch_sec=%lld\n", nep); else if (!strncmp(l, "game_time_epoch_ms=", 19)) fprintf(o, "game_time_epoch_ms=%lld\n", nep * 1000); else fputs(l, o); }
    fclose(in); if (fclose(o) || rename(t, p)) { remove(t); return 6; } return 0; }
int main(int argc, char **argv) {
    if (argc != 4) { fprintf(stderr, "usage: rmmc_sun_op <pchq_root> <minute> <day_minutes>\n"); return 2; }
    long m = atol(argv[2]), dm = atol(argv[3]); if (dm < 1 || m < 0) { fprintf(stderr, "rmmc_sun_op: bad minute\n"); return 2; }
    double f = (double)(m % dm) / (double)dm;
    if (body(argv[1], "sun_01", f, 0.0) || body(argv[1], "moon_01", f, M_PI) || world_clock(argv[1], (long)((long)dm == 1440 ? m % dm : (long)(f * 1440.0)))) return 6;
    printf("sun minute=%ld frac=%.4f\n", m % dm, f); return 0; }
