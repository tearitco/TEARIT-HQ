#ifndef MK_SIDE_PLACE_H
#define MK_SIDE_PLACE_H
/* One place for the platformer lift. cells[(y * w + x) * 2] is the floor slot (0 = air).
 * side = 0: the row stays a floor cell (depth = row, lift = 0). That is the picture of a body beside the pad.
 * side = 1: depth is the lowest solid row in the column, and lift is how far the body sits above it.
 * A column with no solid cell is left where it is. MK_SIDE_OFF is the mutant the harness uses to prove the lift check can fail. */
static int mk_side_place(int side, const unsigned short *cells, int w, int h, int x, int row, int *depth_out) {
#ifdef MK_SIDE_OFF
    (void)side; (void)cells; (void)w; (void)h; (void)x;
    if (depth_out) *depth_out = row;
    return 0;
#else
    if (!side || !cells || w < 1 || h < 1) { if (depth_out) *depth_out = row; return 0; }
    if (x < 0) x = 0;
    if (x >= w) x = w - 1;
    int found = 0, ground = row;
    for (int y = h - 1; y >= 0; y--) {
        if (cells[((size_t)y * (size_t)w + (size_t)x) * 2]) { ground = y; found = 1; break; }
    }
    if (!found) { if (depth_out) *depth_out = row; return 0; }
    if (depth_out) *depth_out = ground;
    int lift = ground - row;
    if (lift < 0) lift = 0;
    return lift;
#endif
}
#endif
