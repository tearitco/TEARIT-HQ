/* gray_spread_op - how much a picture has in it, for a presentation check (2026-11-29).
 *   gray_spread_op <raw8.gray>      raw 8-bit gray pixels (ffmpeg -vf format=gray -f rawvideo); prints ONE number: max - min of the pixels (0 = a flat blank frame, 255 = full contrast)
 * Pure measurement, no network, deterministic. Exit 0 ok, 1 cannot read or empty, 2 usage. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o gray_spread_op gray_spread_op.c */
#include <stdio.h>
int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: gray_spread_op <raw8.gray>\n"); return 2; }
    FILE *f = fopen(argv[1], "rb"); if (!f) { perror(argv[1]); return 1; }
    int c, lo = 255, hi = 0, n = 0;
    while ((c = fgetc(f)) != EOF) { n++; if (c < lo) lo = c; if (c > hi) hi = c; }
    fclose(f); if (!n) { fprintf(stderr, "empty\n"); return 1; }
    printf("%d\n", hi - lo); return 0;
}
