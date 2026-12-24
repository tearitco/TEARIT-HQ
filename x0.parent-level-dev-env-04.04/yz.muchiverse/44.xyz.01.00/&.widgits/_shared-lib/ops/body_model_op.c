/* body_model_op (2026-12-24): the command line of the pure block ../body_models.c.
 *   body_model_op <body_models.pdl> check                  parse the file; prints `OK kinds=<k> boxes=<n>` (exit 0) or `BAD line <n>` (exit 3)
 *   body_model_op <body_models.pdl> boxes <kind> [r g b]   one line per box `<u0> <y0> <v0> <u1> <y1> <v1> <R> <G> <B>` with the coat colour r g b (default 200 200 200)
 *   body_model_op <body_models.pdl> count <kind>           the number of boxes (0 = unknown kind);  lift <kind> prints the LIFT row y (0.000 when none)
 * Exit 0 ok, 2 usage, 3 unreadable or malformed file. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/body_model_op.+x ops/body_model_op.c */
#include "../body_models.c"
int main(int argc, char **argv) {
    static BmTable t; static char txt[262144]; FILE *f; size_t n; int bad, i;
    if (argc < 3) { fprintf(stderr, "usage: body_model_op <body_models.pdl> check|boxes <kind> [r g b]|count <kind>\n"); return 2; }
    if (!(f = fopen(argv[1], "r"))) { fprintf(stderr, "cannot read %s\n", argv[1]); return 3; }
    n = fread(txt, 1, sizeof txt - 1, f); txt[n] = 0; fclose(f);
    if ((bad = bm_parse(&t, txt))) { printf("BAD line %d\n", bad); return 3; }
    if (!strcmp(argv[2], "check")) {
        char seen[64][16]; int ns = 0, k; for (i = 0; i < t.n; i++) { for (k = 0; k < ns; k++) if (!strcmp(seen[k], t.box[i].kind)) break; if (k == ns && ns < 64) snprintf(seen[ns++], 16, "%s", t.box[i].kind); }
        printf("OK kinds=%d boxes=%d\n", ns, t.n); return 0;
    }
    if (argc >= 4 && !strcmp(argv[2], "coat")) { int r, g, b; bm_coat(&t, argv[3], &r, &g, &b); printf("%d %d %d\n", r, g, b); return 0; }
    if (argc >= 4 && !strcmp(argv[2], "lift")) { printf("%.3f\n", (double)bm_lift(&t, argv[3])); return 0; }
    if (argc >= 4 && !strcmp(argv[2], "count")) { printf("%d\n", bm_count(&t, argv[3])); return 0; }
    if (argc >= 4 && !strcmp(argv[2], "boxes")) {
        int cr = argc >= 7 ? atoi(argv[4]) : 200, cg = argc >= 7 ? atoi(argv[5]) : 200, cb = argc >= 7 ? atoi(argv[6]) : 200;
        for (i = 0; i < bm_count(&t, argv[3]); i++) { const BmBox *b = bm_box(&t, argv[3], i); int r, g, bl; bm_colour(b, cr, cg, cb, &r, &g, &bl);
            printf("%.3f %.3f %.3f %.3f %.3f %.3f %d %d %d\n", b->a[0], b->a[1], b->a[2], b->a[3], b->a[4], b->a[5], r, g, bl); }
        return 0;
    }
    fprintf(stderr, "unknown verb %s\n", argv[2]); return 2;
}
