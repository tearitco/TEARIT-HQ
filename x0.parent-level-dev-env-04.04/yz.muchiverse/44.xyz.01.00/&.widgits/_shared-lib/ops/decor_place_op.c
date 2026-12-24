/* decor_place_op (2026-12-24): the command line of the pure block ../decor_place.c: put rugs, mats, paintings, lamps and small things into a house by rule and write the desk's geom3d.txt.
 *   decor_place_op <interior.pdl> <items.geom3d.txt> <items.index.pdl> <place_rules.pdl> <out geom3d.txt> [dx dy]   (dx dy = where the house stamp sits in the page grid, added to every position; default 0 0)
 * Prints `PLACED <n>` and `SKIPPED <m>`; exit 0 ok, 2 usage, 3 an input is unreadable or refused (the message says which item or rule; nothing is written), 9 write failure.
 * The output is a PROJECTION (never hand-edit it); run it again after changing a rule, the library or the house. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/decor_place_op.+x ops/decor_place_op.c -lm */
#include "../decor_place.c"
static char *slurp(const char *p) { FILE *f = fopen(p, "r"); long n; char *b; if (!f) return NULL; fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET); b = (char *)malloc((size_t)n + 1); if (!b) { fclose(f); return NULL; } n = (long)fread(b, 1, (size_t)n, f); b[n] = 0; fclose(f); return b; }
int main(int argc, char **argv) {
    char *in[4]; static char out[4 * 1024 * 1024], err[300]; int placed = 0, i; long n; FILE *f;
    if (argc != 6 && argc != 8) { fprintf(stderr, "usage: decor_place_op <interior.pdl> <items.geom3d.txt> <items.index.pdl> <place_rules.pdl> <out> [dx dy]\n"); return 2; }
    for (i = 0; i < 4; i++) if (!(in[i] = slurp(argv[i + 1]))) { fprintf(stderr, "cannot read %s\n", argv[i + 1]); return 3; }
    n = dp_run(in[0], in[1], in[2], in[3], out, sizeof out, &placed, err, sizeof err, argc == 8 ? atof(argv[6]) : 0.0, argc == 8 ? atof(argv[7]) : 0.0);
    if (n < 0) { fprintf(stderr, "refused: %s\n", err); return 3; }
    if (!(f = fopen(argv[5], "w"))) return 9;
    if (fwrite(out, 1, (size_t)n, f) != (size_t)n) { fclose(f); return 9; } fclose(f);
    { int sk = 0; const char *s = strstr(out, "# SKIPPED | "); if (s) sk = atoi(s + 12); printf("PLACED %d\nSKIPPED %d\n", placed, sk); }
    return 0;
}
