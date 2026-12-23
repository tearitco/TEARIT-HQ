/* held_stamp_op - stamp "an action just happened" into the first-person hand's projection (2026-12-22, D266; the rmmc swing standard, stateless engine).
 * The engine (bv_render_3d.c, the first-person view model) animates the hand and gun from the AGE of a stamp: `swing=` (the 300 ms swing / muzzle flash) and `kick=` (the gun kickback curve);
 * both are CLOCK_MONOTONIC milliseconds, the same clock the engine reads, which a shell cannot read: this op can.
 * Usage: held_stamp_op <held.txt> <key> [<key>...]      key is `swing` or `kick`
 *   Rewrites <held.txt> with each named key's line replaced (or appended when absent) by `<key>=<now ms>`; every other line is kept byte for byte, in order. Atomic: written to <held.txt>.tmp then renamed.
 *   Prints one line `STAMP <key>=<ms>` per key. No held.txt = no arm, so a missing file is NOT created: exit 3.
 * Exit: 0 ok, 2 usage / unknown key, 3 held.txt missing or unreadable, 4 write failed.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/held_stamp_op.+x ops/held_stamp_op.c */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <limits.h>

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: held_stamp_op <held.txt> <swing|kick>...\n"); return 2; }
    for (int i = 2; i < argc; i++) if (strcmp(argv[i], "swing") && strcmp(argv[i], "kick")) { fprintf(stderr, "ERR unknown key %s\n", argv[i]); return 2; }
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    long long now = (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
    FILE *in = fopen(argv[1], "r"); if (!in) { fprintf(stderr, "ERR no held.txt (no arm): %s\n", argv[1]); return 3; }
    char tmp[PATH_MAX]; if (snprintf(tmp, sizeof tmp, "%s.tmp", argv[1]) >= (int)sizeof tmp) { fclose(in); return 2; }
    FILE *out = fopen(tmp, "w"); if (!out) { fclose(in); return 4; }
    int seen[argc]; memset(seen, 0, sizeof seen);
    char line[4096];
    while (fgets(line, sizeof line, in)) {
        int rep = 0;
        for (int i = 2; i < argc && !rep; i++) { size_t kl = strlen(argv[i]); if (!strncmp(line, argv[i], kl) && line[kl] == '=') { fprintf(out, "%s=%lld\n", argv[i], now); seen[i] = 1; rep = 1; } }
        if (!rep) fputs(line, out);
    }
    fclose(in);
    for (int i = 2; i < argc; i++) if (!seen[i]) fprintf(out, "%s=%lld\n", argv[i], now);
    if (fclose(out) != 0 || rename(tmp, argv[1]) != 0) { remove(tmp); return 4; }
    for (int i = 2; i < argc; i++) printf("STAMP %s=%lld\n", argv[i], now);
    return 0;
}
