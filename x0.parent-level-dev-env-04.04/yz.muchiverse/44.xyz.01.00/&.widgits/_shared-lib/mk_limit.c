/* mk_limit.c - the BOARD SIZE LIMIT as PURE functions (2026-12-24), text-included by bv_render_3d.c and by the CLI mk_limit_op (case mk_limit). */
#include <stdlib.h>
/* BOARD SIZE LIMIT (2026-12-24, owner: "raise the limit permanently, test and flex safely, harden"): a cells page (the maker board) used to be refused above a literal 512 by 512. Now MK_MAX_DIM per side and a total-cells cap that protects the weak machine: every cell costs about 10 bytes of RAM (cells 4, under 2, cdepth, udep, usink, glyph 1 each), so the DEFAULT cap of 16 M cells is about 160 MB. The environment variable BV_MK_MAX_CELLS (1024 to the hard ceiling 64 M) lowers or raises the cap for one engine; anything outside is clamped, never trusted. A refused page prints one line on stderr and loads nothing (the window shows the empty board, never a crash). */
#define MK_MAX_DIM 4096
#define MK_DEF_CELLS (16L * 1024 * 1024)
#define MK_HARD_CELLS (64L * 1024 * 1024)
static long mk_cell_cap(void) { const char *e = getenv("BV_MK_MAX_CELLS"); long v = e ? atol(e) : MK_DEF_CELLS; if (v < 1024) v = MK_DEF_CELLS; if (v > MK_HARD_CELLS) v = MK_HARD_CELLS; return v; }
static int mk_dims_ok(long w, long h) { return w >= 1 && h >= 1 && w <= MK_MAX_DIM && h <= MK_MAX_DIM && w * h <= mk_cell_cap(); }
