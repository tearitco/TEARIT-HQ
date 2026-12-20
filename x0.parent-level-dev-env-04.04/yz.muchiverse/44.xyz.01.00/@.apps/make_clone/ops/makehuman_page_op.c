/* makehuman_page_op: turn a raw RGBA picture into a board PAGE (a picture wall of 16 px tiles), so a rendered body can be shown in rpg-edit
 * in 2D and 3D with the shared cell/atlas path (no engine change). Stopgap until the shader has a triangle path (handoff doc, section 5).
 *   makehuman_page_op page <in.rgba> <w> <h> <outdir> [bg_r bg_g bg_b]
 * w and h are multiples of 16. Transparent pixels (alpha < 255) are composited over the background colour (default 38 52 78).
 * Writes <outdir>/cells.txt (width= height= tile_px=16 atlas_cols=16 atlas_tiles=N+1, then 'cells' and one row of "slot,0" per tile row),
 * <outdir>/map.txt (flat ground, one "." per cell), <outdir>/view.pdl (start = the middle), <outdir>/cells.rgba (the atlas, 16 tiles per row, slot 0 = blank/transparent, identical tiles share one slot) and <outdir>/cells.marker.
 * prints: page tiles_w=<w/16> tiles_h=<h/16> slots=<distinct tiles + blank> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TP 16
#define COLS 16

/* flat <dir>: give an existing page the two files that make it a REAL page: map.txt (a "." per cell, size from the page's own cells.txt width= / height=) and view.pdl
 * (start = the middle). Files that already exist are kept. Why: CONFIRM_START_MAP loads the book's FIRST desk (game.pdl desk_1_id) through pc_generate_chunk, which needs <desk>/map.txt;
 * make_clone's placeholder pages had only cells.txt, so the book fell back to a flat world and never opened (found 2026-12-20, handoff section 8c).
 * prints: flat map=<written|kept> view=<written|kept> tiles_w=.. tiles_h=.. */
static int flat_page(const char *dir) {
    char path[4096]; snprintf(path, sizeof path, "%s/cells.txt", dir); FILE *f = fopen(path, "r"); if (!f) { fprintf(stderr, "error: cannot read %s\n", path); return 2; }
    long tw = 0, th = 0; char ln[256];
    while (fgets(ln, sizeof ln, f)) { if (!strncmp(ln, "width=", 6)) tw = atol(ln + 6); else if (!strncmp(ln, "height=", 7)) th = atol(ln + 7); else if (!strncmp(ln, "cells", 5)) break; }
    fclose(f); if (tw < 1 || th < 1 || tw > 512 || th > 512) { fprintf(stderr, "error: bad width/height in %s\n", path); return 2; }
    int mw = 0, vw = 0;
    snprintf(path, sizeof path, "%s/map.txt", dir);
    if (!(f = fopen(path, "r"))) { f = fopen(path, "w"); if (!f) return 2; for (long y = 0; y < th; y++) { for (long x = 0; x < tw; x++) fputc('.', f); fputc('\n', f); } mw = 1; }
    fclose(f);
    snprintf(path, sizeof path, "%s/view.pdl", dir);
    if (!(f = fopen(path, "r"))) { f = fopen(path, "w"); if (!f) return 2; fprintf(f, "start | %ld %ld\n", tw / 2, th / 2); vw = 1; }
    fclose(f);
    snprintf(path, sizeof path, "%s/START.txt", dir);      /* pc_generate_chunk (a desk SWITCH) puts the cursor and camera on 8,8 without this: the body stood outside the view */
    if (!(f = fopen(path, "r"))) { f = fopen(path, "w"); if (!f) return 2; fprintf(f, "x=%ld\ny=%ld\n", tw / 2, th / 2); }
    fclose(f);
    printf("flat map=%s view=%s tiles_w=%ld tiles_h=%ld\n", mw ? "written" : "kept", vw ? "written" : "kept", tw, th);
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 3 && strcmp(argv[1], "flat") == 0) return flat_page(argv[2]);
    if ((argc != 6 && argc != 9) || strcmp(argv[1], "page") != 0) { fprintf(stderr, "usage: makehuman_page_op page <in.rgba> <w> <h> <outdir> [bg_r bg_g bg_b]\n"); return 2; }
    long w = atol(argv[3]), h = atol(argv[4]); int bg[3] = {38, 52, 78};
    if (argc == 9) for (int i = 0; i < 3; i++) bg[i] = atoi(argv[6 + i]);
    if (w < TP || h < TP || w % TP || h % TP || w > 8192 || h > 8192) { fprintf(stderr, "error: w and h must be multiples of 16\n"); return 2; }
    size_t bytes = (size_t)w * h * 4; unsigned char *img = malloc(bytes);
    FILE *f = fopen(argv[2], "rb"); if (!img || !f || fread(img, 1, bytes, f) != bytes) { fprintf(stderr, "error: cannot read %s (need %zu bytes)\n", argv[2], bytes); return 2; }
    fclose(f);
    for (size_t i = 0; i < (size_t)w * h; i++) {
        unsigned char *p = &img[i * 4]; if (p[3] == 255) continue;
        double a = p[3] / 255.0; for (int c = 0; c < 3; c++) p[c] = (unsigned char)(p[c] * a + bg[c] * (1 - a) + 0.5); p[3] = 255;
    }
    long tw = w / TP, th = h / TP; size_t ntiles = (size_t)tw * th;
    unsigned char *tiles = malloc(ntiles * TP * TP * 4); long *slot = malloc(ntiles * sizeof *slot); long nslots = 1;   /* slot 0 = blank */
    if (!tiles || !slot) return 2;
    for (long ty = 0; ty < th; ty++) for (long tx = 0; tx < tw; tx++) {
        unsigned char t[TP * TP * 4];
        for (int y = 0; y < TP; y++) memcpy(&t[y * TP * 4], &img[((size_t)(ty * TP + y) * w + tx * TP) * 4], TP * 4);
        long found = 0;
        for (long s = 1; s < nslots; s++) if (!memcmp(&tiles[(size_t)(s - 1) * TP * TP * 4], t, sizeof t)) { found = s; break; }
        if (!found) { memcpy(&tiles[(size_t)(nslots - 1) * TP * TP * 4], t, sizeof t); found = nslots++; }
        slot[ty * tw + tx] = found;
    }
    char path[4096]; snprintf(path, sizeof path, "%s/cells.txt", argv[5]); FILE *o = fopen(path, "w"); if (!o) { fprintf(stderr, "error: cannot write %s\n", path); return 2; }
    fprintf(o, "width=%ld\nheight=%ld\ntile_px=%d\natlas_cols=%d\natlas_tiles=%ld\nevent_lift=1\ncells\n", tw, th, TP, COLS, nslots);
    for (long ty = 0; ty < th; ty++) { for (long tx = 0; tx < tw; tx++) fprintf(o, "%s%ld,0", tx ? " " : "", slot[ty * tw + tx]); fputc('\n', o); }
    if (fclose(o)) return 2;
    long rows = (nslots + COLS - 1) / COLS; size_t aw = (size_t)COLS * TP, ah = (size_t)rows * TP; unsigned char *atlas = calloc(aw * ah * 4, 1); if (!atlas) return 2;
    for (long s = 1; s < nslots; s++) for (int y = 0; y < TP; y++)
        memcpy(&atlas[(((size_t)(s / COLS) * TP + y) * aw + (size_t)(s % COLS) * TP) * 4], &tiles[((size_t)(s - 1) * TP * TP + (size_t)y * TP) * 4], TP * 4);
    snprintf(path, sizeof path, "%s/cells.rgba", argv[5]); o = fopen(path, "wb"); if (!o || fwrite(atlas, 1, aw * ah * 4, o) != aw * ah * 4 || fclose(o)) { fprintf(stderr, "error: cannot write %s\n", path); return 2; }
    snprintf(path, sizeof path, "%s/map.txt", argv[5]); o = fopen(path, "w"); if (!o) return 2;      /* a page counts as real only with a map.txt: flat ground, one "." per cell */
    for (long ty = 0; ty < th; ty++) { for (long tx = 0; tx < tw; tx++) fputc('.', o); fputc('\n', o); }
    if (fclose(o)) return 2;
    snprintf(path, sizeof path, "%s/view.pdl", argv[5]); o = fopen(path, "w"); if (!o) return 2; fprintf(o, "start | %ld %ld\n", tw / 2, th / 2); fclose(o);
    snprintf(path, sizeof path, "%s/START.txt", argv[5]); o = fopen(path, "w"); if (!o) return 2; fprintf(o, "x=%ld\ny=%ld\n", tw / 2, th / 2); fclose(o);
    snprintf(path, sizeof path, "%s/cells.marker", argv[5]); o = fopen(path, "w"); if (!o) return 2; fputc('1', o); fclose(o);
    printf("page tiles_w=%ld tiles_h=%ld slots=%ld\n", tw, th, nslots);
    return 0;
}
