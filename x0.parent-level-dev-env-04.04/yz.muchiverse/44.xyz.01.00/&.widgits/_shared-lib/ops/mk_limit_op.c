/* mk_limit_op - CLI face of mk_limit.c for the harness (2026-12-24). Usage: mk_limit_op <w> <h> -> `ok` or `refused`, then `cap=<cells>`. The cap follows the environment variable BV_MK_MAX_CELLS exactly as the engine reads it (clamped to 1024 .. the 64 M hard ceiling; below 1024 or not a number = the 16 M default).
 * Exit 0 always except usage 2. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/mk_limit_op.+x ops/mk_limit_op.c */
#include <stdio.h>
#include "../mk_limit.c"
int main(int argc, char **argv) { if (argc < 3) { fputs("usage: mk_limit_op <w> <h>\n", stderr); return 2; } printf("%s\ncap=%ld\nmax_dim=%d\n", mk_dims_ok(atol(argv[1]), atol(argv[2])) ? "ok" : "refused", mk_cell_cap(), MK_MAX_DIM); return 0; }
