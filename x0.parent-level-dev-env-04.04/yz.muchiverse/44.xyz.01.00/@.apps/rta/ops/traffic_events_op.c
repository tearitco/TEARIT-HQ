/* traffic_events_op: project traffic_loop_op output into the entity rows of a desk's events.txt (cars and their seated drivers). Prototype 2026-12-24.
 * Usage: traffic_events_op <traffic.tsv> <base events.txt> <out events.txt>
 * traffic.tsv (traffic_loop_op): `id x z heading dist in_view model driver`, heading E/S/W/N, `#` lines skipped.
 * Out = every row of the base file (the marine etc., kept byte for byte) + per car: `<x> <z> 90 90 100 rig:<model> 0 <dir> 0` and per driver `<x> <z> 200 160 120 rig:<driver> 0 <dir> 20`.
 *   Engine row = `x y r g b name index dir pat` (integer cells). dir: E 6, W 4, N 8, S 2 (bv_rig_facing). Car pat 0 (wheel roll), driver pat 20 (seated pose).
 *   The driver name must not equal the possessed rig (`rig:asa`), or the engine treats it as the player's body: a driver `-` means no driver row.
 * Exit 0 ok, 2 bad input, 6 write failed. Writes <out>.tmp then renames. stdout: `cars=<n>`. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o traffic_events_op traffic_events_op.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
int main(int argc, char **argv) {
    if (argc != 4) { fputs("usage: traffic_events_op <traffic.tsv> <base events.txt> <out events.txt>\n", stderr); return 2; }
    FILE *t = fopen(argv[1], "r"); if (!t) return 2; char ln[600], tmp[1200]; snprintf(tmp, sizeof tmp, "%s.tmp", argv[3]);
    char *body = malloc(1 << 16); size_t n = 0; if (!body) return 6; body[0] = 0; int cars = 0;
    FILE *b = fopen(argv[2], "r"); if (b) { while (fgets(ln, sizeof ln, b)) { size_t l = strlen(ln); if (n + l + 1 < (1u << 16)) { memcpy(body + n, ln, l); n += l; } } fclose(b); body[n] = 0; }
    while (fgets(ln, sizeof ln, t)) { if (ln[0] == '#' || ln[0] == '\n') continue; char id[64], h[8], model[48], drv[48]; double x, z, d; int iv;
        if (sscanf(ln, "%63s %lf %lf %7s %lf %d %47s %47s", id, &x, &z, h, &d, &iv, model, drv) != 8) { fclose(t); free(body); return 2; }
        int dir = h[0] == 'E' ? 6 : h[0] == 'W' ? 4 : h[0] == 'N' ? 8 : h[0] == 'S' ? 2 : -1; if (dir < 0 || n + 200 >= (1u << 16)) { fclose(t); free(body); return 2; }
        n += (size_t)snprintf(body + n, (1u << 16) - n, "%d %d 90 90 100 rig:%s 0 %d 0\n", (int)floor(x + 0.5), (int)floor(z + 0.5), model, dir);
        if (strcmp(drv, "-")) n += (size_t)snprintf(body + n, (1u << 16) - n, "%d %d 200 160 120 rig:%s 0 %d 20\n", (int)floor(x + 0.5), (int)floor(z + 0.5), drv, dir);
        cars++; }
    fclose(t); FILE *o = fopen(tmp, "w"); if (!o) { free(body); return 6; }
    if (fputs(body, o) == EOF || fclose(o) || rename(tmp, argv[3])) { remove(tmp); free(body); return 6; }
    free(body); printf("cars=%d\n", cars); return 0;
}
