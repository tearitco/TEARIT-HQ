/* bv_side_lift_test cells.txt x row
 * Prints "depth=N lift=N" from mk_side_place. axis=side in the header turns the lift on. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mk_side_place.h"
int main(int argc, char **argv) {
    if (argc != 4) { fprintf(stderr, "usage: bv_side_lift_test cells.txt x row\n"); return 2; }
    int x = atoi(argv[2]), row = atoi(argv[3]);
    FILE *f = fopen(argv[1], "r");
    if (!f) { perror(argv[1]); return 2; }
    char line[4096];
    int w = 0, h = 0, side = 0, in = 0, got = 0;
    unsigned short *cells = NULL;
    while (fgets(line, sizeof line, f)) {
        if (!in) {
            if (!strncmp(line, "width=", 6)) w = atoi(line + 6);
            else if (!strncmp(line, "height=", 7)) h = atoi(line + 7);
            else if (!strncmp(line, "axis=side", 9)) side = 1;
            else if (!strncmp(line, "cells", 5)) {
                if (w < 1 || h < 1 || w > 64 || h > 64) { fclose(f); return 2; }
                cells = calloc((size_t)w * (size_t)h * 2, sizeof *cells);
                if (!cells) { fclose(f); return 2; }
                in = 1;
            }
            continue;
        }
        if (got >= h) break;
        const char *q = line;
        for (int i = 0; i < w; i++) {
            char *e; long fl = strtol(q, &e, 10);
            if (e == q || *e != ',') break;
            q = e + 1; strtol(q, &e, 10); q = e;
            cells[((size_t)got * (size_t)w + (size_t)i) * 2] = (unsigned short)fl;
        }
        got++;
    }
    fclose(f);
    if (!cells || got < h) { free(cells); fprintf(stderr, "cells short\n"); return 2; }
    int depth = row, lift = mk_side_place(side, cells, w, h, x, row, &depth);
    printf("depth=%d lift=%d\n", depth, lift);
    free(cells);
    return 0;
}
