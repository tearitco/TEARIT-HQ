/* vt_dump.c - feed a recorded byte file into vt_core and print the grid.
 * Usage: vt_dump <cols> <rows> <bytes> [<new cols> <new rows>]   (the last two: vt_resize the grid after feeding, then dump the new size)
 * First line "cursor X Y alt A vis V", second "reply <bytes the terminal would send back, ESC written \e>" (cli-hq builder 2026-12-23).
 * One row of characters per line (space for an empty cell). Then one line per non-default cell:
 *   AT x y U+code fg bg attr
 * fg/bg are the index, or 24:RRGGBB when the 24-bit bit is set. Exit 0, 2 usage, 3 cannot read.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o vt_dump vt_dump.c
 */
#include <stdio.h>
#include <stdlib.h>
#include "vt_core.c"

int main(int argc, char **argv) {
    if (argc != 4 && argc != 6) { fprintf(stderr, "usage: vt_dump <cols> <rows> <bytes> [<new cols> <new rows>]\n"); return 2; }
    int cols = atoi(argv[1]), rows = atoi(argv[2]);
    if (cols < 1 || rows < 1 || cols > 200 || rows > 80) return 2;
    FILE *f = fopen(argv[3], "rb");
    if (!f) { perror(argv[3]); return 3; }
    VtCell *pri = calloc((size_t)cols * (size_t)rows, sizeof(VtCell));
    VtCell *alt = calloc((size_t)cols * (size_t)rows, sizeof(VtCell));
    if (!pri || !alt) return 3;
    Vt v; vt_init(&v, pri, alt, cols, rows);
    unsigned char buf[4096]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) vt_feed(&v, buf, (int)n);
    fclose(f);
    if (argc == 6) {
        int nc = atoi(argv[4]), nr = atoi(argv[5]);
        if (nc < 1 || nr < 1 || nc > 200 || nr > 80) return 2;
        VtCell *np = calloc((size_t)nc * (size_t)nr, sizeof(VtCell)), *na = calloc((size_t)nc * (size_t)nr, sizeof(VtCell));
        if (!np || !na) return 3;
        vt_resize(&v, np, na, nc, nr);
        free(pri); free(alt); pri = np; alt = na; cols = nc; rows = nr;
    }
    printf("cursor %d %d alt %d vis %d\n", v.cx, v.cy, v.alt, v.cur_vis);
    printf("reply ");
    for (int i = 0; i < v.nrep; i++) { if (v.rep[i] == 27) printf("\\e"); else putchar(v.rep[i]); }
    printf("\n");
    for (int y = 0; y < rows; y++) {
        for (int x = 0; x < cols; x++) {
            uint32_t ch = vt_at(&v, x, y)->ch;
            unsigned char o = (ch >= 32 && ch < 127) ? (unsigned char)ch : '?';
            if (ch == ' ') o = ' ';
            putchar(o);
        }
        putchar('\n');
    }
    for (int y = 0; y < rows; y++) for (int x = 0; x < cols; x++) {
        VtCell *c = vt_at(&v, x, y);
        int plain = c->ch == ' ' && c->fg == 7 && c->bg == 0 && c->attr == 0;
        if (plain) continue;
        printf("AT %d %d U+%X ", x, y, c->ch);
        if (c->attr & VT_FG24) printf("fg 24:%06X ", c->fg); else printf("fg %u ", c->fg);
        if (c->attr & VT_BG24) printf("bg 24:%06X ", c->bg); else printf("bg %u ", c->bg);
        printf("attr %u\n", c->attr & ~(VT_FG24 | VT_BG24));
    }
    free(pri); free(alt);
    return 0;
}
