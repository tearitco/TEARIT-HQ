/* shot_fake_op - a stand-in for scene_shot.sh so board_probe_op can be tested OFFLINE (2026-12-07, D225). board_probe_op runs it when env BOARD_PROBE_SHOT names it.
 *   shot_fake_op <app dir> <out.png> [overrides...]       env FAKE_DIR (holds base.png, var.png, report_base.txt, report_var.txt), FAKE_EVENTS (the events file the probe injects into), FAKE_NEEDLE (text)
 * If FAKE_EVENTS contains FAKE_NEEDLE it writes var.png + report_var.txt (the row was injected), else base.png + report_base.txt, copied to <out.png> and <out.png>.report.txt. Prints one line, exit 0; exit 2 usage; 3 a file is missing.
 * A test builds its own pictures (ffmpeg drawbox) and reports, so every verdict path of board_probe_op can be driven and sabotaged. Build: gcc -std=gnu11 -O2 -o +x/shot_fake_op.+x shot_fake_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int copy(const char *a, const char *b) { FILE *f = fopen(a, "rb"); if (!f) return 3; FILE *g = fopen(b, "wb"); if (!g) { fclose(f); return 3; } char buf[65536]; size_t n; while ((n = fread(buf, 1, sizeof buf, f)) > 0) fwrite(buf, 1, n, g); fclose(f); fclose(g); return 0; }
int main(int argc, char **argv) {
    const char *d = getenv("FAKE_DIR"), *e = getenv("FAKE_EVENTS"), *nd = getenv("FAKE_NEEDLE"); if (argc < 3 || !d || !e || !nd) { fputs("usage: shot_fake_op <app> <out.png> (env FAKE_DIR FAKE_EVENTS FAKE_NEEDLE)\n", stderr); return 2; }
    int var = 0; FILE *f = fopen(e, "rb"); if (f) { fseek(f, 0, SEEK_END); long z = ftell(f); rewind(f); char *b = calloc((size_t)z + 1, 1); if (fread(b, 1, (size_t)z, f) != (size_t)z) z = 0; var = strstr(b, nd) != NULL; free(b); fclose(f); }
    char a[2000], r[2000], o[2000]; snprintf(a, sizeof a, "%s/%s.png", d, var ? "var" : "base"); snprintf(r, sizeof r, "%s/report_%s.txt", d, var ? "var" : "base"); snprintf(o, sizeof o, "%s.report.txt", argv[2]);
    if (copy(a, argv[2]) || copy(r, o)) return 3; printf("shot_fake %s\n", var ? "variant" : "base"); return 0; }
