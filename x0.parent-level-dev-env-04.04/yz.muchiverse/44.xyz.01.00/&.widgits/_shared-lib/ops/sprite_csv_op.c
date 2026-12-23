/* sprite_csv_op <sprite.pdl> <out_dir>: converts a house SPRITE pdl (PAL | letter | r | g | b, SPRITE | name, ROW | chars; `.` = transparent) into the house SPRITE FOLDER the khtpm renderer draws for
 * sprite="<dir>" (hq_sprite_ex in khtpm_draw_core.c): <out_dir>/sprite.csv with `# resolution=N`, `# scale=1.0`, `# transform=0,0,0`, the line `r,g,b,a`, then N*N rows r,g,b,a (row-major).
 * The sprite must be square (N x N, 1..256). Exit 0 prints `OK <N>`, 2 usage, 3 cannot read input or write output, 4 bad data (no ROW, not square, a character with no PAL row, a PAL value not 0..255).
 * Written to sprite.csv.part then renamed; on any error nothing is left behind. Owner 2026-12-23: the hotbar can show images (D275). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
static int fail(int code, const char *msg) { fprintf(stderr, "ERR %s\n", msg); return code; }
int main(int argc, char **argv) {
    if (argc != 3) return fail(2, "usage: sprite_csv_op <sprite.pdl> <out_dir>");
    FILE *f = fopen(argv[1], "r");
    if (!f) return fail(3, "cannot read input");
    static int pr[256], pg[256], pb[256], have[256];
    static char rows[256][258];
    int nr = 0, w = -1;
    char line[600];
    while (fgets(line, sizeof line, f)) {
        char *s = line;
        while (*s == ' ' || *s == '\t') s++;
        if (!strncmp(s, "PAL", 3)) {
            char *p[5]; int k = 0;
            for (char *c = s; k < 5; ) { p[k++] = c; char *bar = strchr(c, '|'); if (!bar) break; *bar = 0; c = bar + 1; }
            if (k != 5) { fclose(f); return fail(4, "malformed PAL row"); }
            char *l = p[1]; while (*l == ' ') l++;
            int r, g, b; char junk;
            if (!l[0] || (l[1] && l[1] != ' ') || sscanf(p[2], "%d %c", &r, &junk) != 1 || sscanf(p[3], "%d %c", &g, &junk) != 1 || sscanf(p[4], "%d %c", &b, &junk) != 1 || r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255) { fclose(f); return fail(4, "bad PAL row"); }
            unsigned char u = (unsigned char)l[0]; pr[u] = r; pg[u] = g; pb[u] = b; have[u] = 1;
        } else if (!strncmp(s, "ROW", 3)) {
            char *bar = strchr(s, '|'); if (!bar) { fclose(f); return fail(4, "malformed ROW"); }
            bar++; if (*bar == ' ') bar++;
            size_t n = strlen(bar); while (n && (bar[n-1] == '\n' || bar[n-1] == '\r' || bar[n-1] == ' ')) bar[--n] = 0;
            if (n < 1 || n > 256 || nr >= 256) { fclose(f); return fail(4, "bad row length or too many rows"); }
            if (w < 0) w = (int)n; else if ((int)n != w) { fclose(f); return fail(4, "uneven rows"); }
            memcpy(rows[nr++], bar, n + 1);
        }
    }
    fclose(f);
    if (nr == 0) return fail(4, "no ROW");
    if (nr != w) return fail(4, "the sprite must be square");
    for (int y = 0; y < nr; y++) for (int x = 0; x < w; x++) { unsigned char c = (unsigned char)rows[y][x]; if (c != '.' && !have[c]) return fail(4, "a character has no PAL row"); }
    mkdir(argv[2], 0755);
    char part[1100], fin[1100];
    snprintf(part, sizeof part, "%s/sprite.csv.part", argv[2]); snprintf(fin, sizeof fin, "%s/sprite.csv", argv[2]);
    FILE *o = fopen(part, "w");
    if (!o) return fail(3, "cannot write output");
    fprintf(o, "# resolution=%d\n# scale=1.0\n# transform=0,0,0\nr,g,b,a\n", w);
    for (int y = 0; y < nr; y++) for (int x = 0; x < w; x++) { unsigned char c = (unsigned char)rows[y][x]; if (c == '.') fprintf(o, "0,0,0,0\n"); else fprintf(o, "%d,%d,%d,255\n", pr[c], pg[c], pb[c]); }
    if (fclose(o) != 0 || rename(part, fin) != 0) { remove(part); return fail(3, "cannot write output"); }
    printf("OK %d\n", w);
    return 0;
}
