/* banner_op <session> <text...>   put a status line on a board window's HUD (owner 2026-12-24: "announce on the HUD what the driving script is doing, how long into loading, and when it is done").
 * Writes <session>/pieces/display/banner.txt (line 1 text, line 2 unix time); the engine HUD shows it as `>> text` for 300 s (bv_render_3d.c, STATUS BANNER). `banner_op <session> --clear` removes it. A driver calls it at each step: `banner_op S "e5: loading 40s"`, ... `banner_op S "e5: script done"`.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o tools/+x/banner_op.+x tools/banner_op.c */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
int main(int argc, char **argv) {
    if (argc < 3) { fputs("usage: banner_op <session> <text...> | --clear\n", stderr); return 2; }
    char p[4400]; snprintf(p, sizeof p, "%s/pieces/display/banner.txt", argv[1]);
    if (!strcmp(argv[2], "--clear")) { unlink(p); return 0; }
    char t[200] = ""; for (int i = 2; i < argc; i++) { size_t l = strlen(t); snprintf(t + l, sizeof t - l, "%s%s", i > 2 ? " " : "", argv[i]); }
    for (char *c = t; *c; c++) if (*c == '\n' || *c == '\r') *c = ' ';
    FILE *f = fopen(p, "w"); if (!f) return 3; fprintf(f, "%.100s\n%lld\n", t, (long long)time(NULL)); fclose(f); return 0;
}
