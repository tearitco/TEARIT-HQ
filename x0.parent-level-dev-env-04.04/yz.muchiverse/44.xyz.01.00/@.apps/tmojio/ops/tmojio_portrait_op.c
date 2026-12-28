/* tmojio_portrait_op - the menu portraits of a Tmojio page (2026-12-28, forks of the page: tactics, rtb, rpg, mmo, rts).
 *   tmojio_portrait_op <book_dir> <page> [--force]
 * For every row of <book>/tmojio-pchq/pieces/system/maps/tmojio/<page>/start.txt (x y r g b sheet idx dir pat) it cuts the FRONT frame (facing down, middle step = the 48x48 cell of an RPG Maker character sheet) of character <idx> from <sheet>
 * and writes <book>/sprites/<sheet>_<idx>_2_1-bgr.png, the file the shared Tmoji menu shows (tmojio_driver: sprite=.../sprites/<sheet>_<idx>_2_1-bgr.png). 48x48 RGB, transparency flattened on 0x383838 (the menu's own grey), R and B SWAPPED
 * (the menu loader reads BGR byte order, like the hotbar files). A file that exists is left alone unless --force. One authority per fact: the sheet (#.NNEST_ASSETS/tsots-characters/<sheet>.png, found by walking up from the book) and start.txt; the PNG is a PROJECTION, safe to delete.
 * TMOJIO_SHEET_DIR (env) names a folder of <sheet>.png files instead of the house asset folder (tests). A sheet is 4 characters wide and 2 tall, each 3 frames across and 4 facings down (144 x 192 px): character c is at column c % 4, row c / 4.
 * Prints one line per file (WROTE / KEPT <path>). Exit 0 ok, 2 usage or a bad start.txt, 3 a sheet is missing or unreadable, 6 cannot write.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -Wno-format-truncation -O2 -o ops/+x/tmojio_portrait_op.+x ops/tmojio_portrait_op.c -lpng   (paths are bounded by PB and the sheet must exist) */
#define _GNU_SOURCE
#include <ctype.h>
#include <limits.h>
#include <png.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define PB 4096

static int idok(const char *s) { if (!*s || strlen(s) > 40) return 0; for (; *s; s++) if (!isalnum((unsigned char)*s) && *s != '_' && *s != '-') return 0; return 1; }
/* <house>/#.NNEST_ASSETS/tsots-characters/<sheet>.png, searched upward from the book folder */
static int find_sheet(const char *book, const char *sheet, char *out, size_t cap) {
    const char *ov = getenv("TMOJIO_SHEET_DIR");   /* test override: a folder holding <sheet>.png */
    if (ov && *ov) { snprintf(out, cap, "%s/%s.png", ov, sheet); return access(out, R_OK) == 0; }
    char d[PB]; snprintf(d, sizeof d, "%s", book);
    for (int up = 0; up < 16; up++) { snprintf(out, cap, "%s/#.NNEST_ASSETS/tsots-characters/%s.png", d, sheet); if (access(out, R_OK) == 0) return 1; char *sl = strrchr(d, '/'); if (!sl) break; *sl = 0; }
    return 0;
}
static int load_rgba(const char *path, unsigned char **px, int *w, int *h) {
    png_image im; memset(&im, 0, sizeof im); im.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&im, path)) return 0;
    im.format = PNG_FORMAT_RGBA; *px = malloc(PNG_IMAGE_SIZE(im)); if (!*px) { png_image_free(&im); return 0; }
    if (!png_image_finish_read(&im, NULL, *px, 0, NULL)) { free(*px); png_image_free(&im); return 0; }
    *w = (int)im.width; *h = (int)im.height; return 1;
}
static int write_portrait(const char *out, const unsigned char *sheet, int sw, int sh, int idx) {
    int x0 = (idx % 4) * 144 + 48, y0 = (idx / 4) * 192;          /* column idx % 4, row idx / 4; facing down is the first row of the character, the middle step the second column */
    if (x0 + 48 > sw || y0 + 48 > sh) return 3;
    unsigned char buf[48 * 48 * 3];
    for (int y = 0; y < 48; y++) for (int x = 0; x < 48; x++) {
        const unsigned char *p = sheet + ((size_t)(y0 + y) * sw + x0 + x) * 4; int a = p[3]; unsigned char *o = buf + ((size_t)y * 48 + x) * 3;
        int r = (p[0] * a + 0x38 * (255 - a) + 127) / 255, g = (p[1] * a + 0x38 * (255 - a) + 127) / 255, b = (p[2] * a + 0x38 * (255 - a) + 127) / 255;
        o[0] = (unsigned char)b; o[1] = (unsigned char)g; o[2] = (unsigned char)r;      /* R and B swapped on purpose */
    }
    png_image im; memset(&im, 0, sizeof im); im.version = PNG_IMAGE_VERSION; im.width = 48; im.height = 48; im.format = PNG_FORMAT_RGB;
    return png_image_write_to_file(&im, out, 0, buf, 0, NULL) ? 0 : 6;
}
int main(int argc, char **argv) {
    if (argc < 3) { fputs("usage: tmojio_portrait_op <book_dir> <page> [--force]\n", stderr); return 2; }
    const char *book = argv[1], *page = argv[2]; int force = argc > 3 && !strcmp(argv[3], "--force");
    if (!idok(page)) { fputs("tmojio_portrait_op: a page id is letters, digits, _ and - only\n", stderr); return 2; }
    char sp[PB * 2]; snprintf(sp, sizeof sp, "%s/tmojio-pchq/pieces/system/maps/tmojio/%s/start.txt", book, page);
    FILE *f = fopen(sp, "r"); if (!f) { fprintf(stderr, "tmojio_portrait_op: %s is missing\n", sp); return 2; }
    char ln[256], done[64][64]; int nd = 0, rc = 0;
    while (fgets(ln, sizeof ln, f)) {
        char *t = ln; while (*t == ' ' || *t == '\t') t++; if (!*t || *t == '#' || *t == '\n') continue;
        int x, y, r, g, b, idx, dir, pat; char sheet[41];
        if (sscanf(t, "%d %d %d %d %d %40s %d %d %d", &x, &y, &r, &g, &b, sheet, &idx, &dir, &pat) != 9 || !idok(sheet) || idx < 0 || idx > 7) { fputs("tmojio_portrait_op: a start.txt row needs 9 fields, a plain sheet name and a character 0 to 7\n", stderr); rc = 2; break; }
        char key[64]; snprintf(key, sizeof key, "%s_%d", sheet, idx); int seen = 0; for (int i = 0; i < nd; i++) if (!strcmp(done[i], key)) seen = 1; if (seen) continue; if (nd < 64) snprintf(done[nd++], 64, "%s", key);
        char out[PB * 2]; snprintf(out, sizeof out, "%s/sprites/%s_%d_2_1-bgr.png", book, sheet, idx);
        if (!force && access(out, F_OK) == 0) { printf("KEPT %s\n", out); continue; }
        char sh[PB]; if (!find_sheet(book, sheet, sh, sizeof sh)) { fprintf(stderr, "tmojio_portrait_op: sheet %s not found under #.NNEST_ASSETS/tsots-characters\n", sheet); rc = 3; break; }
        unsigned char *px = NULL; int sw = 0, shh = 0; if (!load_rgba(sh, &px, &sw, &shh)) { fprintf(stderr, "tmojio_portrait_op: cannot read %s\n", sh); rc = 3; break; }
        int w = write_portrait(out, px, sw, shh, idx); free(px); if (w) { fprintf(stderr, "tmojio_portrait_op: cannot write %s (%d)\n", out, w); rc = w; break; }
        printf("WROTE %s\n", out);
    }
    fclose(f); return rc;
}
