/* follow_step_op.c - one pure step of a companion toward its leader (Doom dog follows the marine, duck follows the dog).
 *   follow_step_op <lx> <ly> <ox> <oy> <gap>
 * lx,ly is the leader cell. ox,oy is this follower's cell. gap is the Chebyshev distance at which the follower stops (0 or more).
 * If max(|lx-ox|, |ly-oy|) <= gap, print the follower's own cell and clip=idle.
 * Otherwise step one cell on the axis with the larger absolute delta (a tie steps x), toward the leader, and print clip=walk.
 * Never steps more than one cell. Same inputs always print the same line. Writes nothing.
 * Exit: 0 ok, 2 usage (not exactly five integers), 3 gap is negative.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o follow_step_op follow_step_op.c
 */
#include <stdio.h>
#include <stdlib.h>

static int argi(const char *s, int *out) {
    char *e;
    long v;
    if (!s || !s[0]) return 0;
    v = strtol(s, &e, 10);
    if (*e) return 0;
    if (v > 1000000 || v < -1000000) return 0;
    *out = (int)v;
    return 1;
}

int main(int argc, char **argv) {
    int lx, ly, ox, oy, gap, dx, dy, adx, ady, cheb;
    if (argc != 6 || !argi(argv[1], &lx) || !argi(argv[2], &ly) || !argi(argv[3], &ox) || !argi(argv[4], &oy) || !argi(argv[5], &gap)) {
        fprintf(stderr, "usage: follow_step_op <lx> <ly> <ox> <oy> <gap>   (five integers)\n");
        return 2;
    }
    if (gap < 0) { fprintf(stderr, "ERR gap must be 0 or more\n"); return 3; }
    dx = lx - ox;
    dy = ly - oy;
    adx = dx < 0 ? -dx : dx;
    ady = dy < 0 ? -dy : dy;
    cheb = adx > ady ? adx : ady;
    if (cheb <= gap) {
        printf("x=%d y=%d clip=idle\n", ox, oy);
        return 0;
    }
    if (adx >= ady) ox += dx > 0 ? 1 : -1;
    else oy += dy > 0 ? 1 : -1;
    printf("x=%d y=%d clip=walk\n", ox, oy);
    return 0;
}
