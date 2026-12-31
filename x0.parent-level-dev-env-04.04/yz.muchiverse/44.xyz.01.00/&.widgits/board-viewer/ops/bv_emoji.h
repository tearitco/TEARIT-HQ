/* bv_emoji.h - the EMOJI PICTURE STYLE (bv_state view_emoji=1, key '\'; owner 2026-12-30). One painter for every point of view: 2D tiles, 2D people, 3D block textures and 3D people all ask here.
 * It only changes PICTURES: the camera, the render mode and the book are never written, so switching it off gives back exactly the view before.
 * Data: board-viewer/emoji_view.pdl (rows TONE, NAME, GLYPH). Pictures: board-viewer/pieces/registry/emoji_view/<HEX>.rgba, 64 x 64 RGBA, made by ops/emoji_art_op.c.
 * Self-contained; include once per program, call emv_load(house_root) before use. */
#ifndef BV_EMOJI_H
#define BV_EMOJI_H
#define EMV_N 64
#define EMV_ROWS 512
typedef struct { char kind; char key[48]; int in[3]; char hex[40]; int out[3]; } EmvRow;
static EmvRow emv_rows[EMV_ROWS];
static int emv_nrows = -1;
static char emv_dir[4600];
static struct { char hex[40]; unsigned char *px; } emv_pics[EMV_N];
static int emv_npics;

static void emv_load(const char *house) {
    if (emv_nrows >= 0) return;
    emv_nrows = 0;
    snprintf(emv_dir, sizeof emv_dir, "%s/&.widgits/board-viewer", house);
    char p[4700], l[256];
    snprintf(p, sizeof p, "%s/emoji_view.pdl", emv_dir);
    FILE *f = fopen(p, "r");
    if (!f) return;
    while (emv_nrows < EMV_ROWS && fgets(l, sizeof l, f)) {
        EmvRow *r = &emv_rows[emv_nrows];
        memset(r, 0, sizeof *r); char pb[41], pg[2]; unsigned rgb = 0;
        if (sscanf(l, "TONE | %d %d %d | %39s | %d %d %d", &r->in[0], &r->in[1], &r->in[2], r->hex, &r->out[0], &r->out[1], &r->out[2]) == 7) r->kind = 'T';
        else if (sscanf(l, "NAME | %47s | %39s", r->key, r->hex) == 2) r->kind = 'N';
        else if (sscanf(l, "GLYPH | %47s | %39s", r->key, r->hex) == 2) r->kind = 'G';
        else if (sscanf(l, "PIECE | %40s | %1s | %39s | %x", pb, pg, r->hex, &rgb) == 4) { r->kind = 'P'; snprintf(r->key, sizeof r->key, "/maps/%s/%s", pb, pg); r->out[0] = (int)(rgb >> 16 & 255); r->out[1] = (int)(rgb >> 8 & 255); r->out[2] = (int)(rgb & 255); }
        else continue;
        emv_nrows++;
    }
    fclose(f);
}

/* 64 x 64 RGBA of one emoji; NULL for "-" or a missing file */
static const unsigned char *emv_pic(const char *hex) {
    if (!hex || !hex[0] || !strcmp(hex, "-")) return NULL;
    for (int i = 0; i < emv_npics; i++) if (!strcmp(emv_pics[i].hex, hex)) return emv_pics[i].px;
    if (emv_npics >= EMV_N) return NULL;
    char p[4700];
    snprintf(p, sizeof p, "%s/pieces/registry/emoji_view/%s.rgba", emv_dir, hex);
    unsigned char *px = NULL;
    FILE *f = fopen(p, "rb");
    if (f) { px = (unsigned char *)malloc(64 * 64 * 4); if (px && fread(px, 1, 64 * 64 * 4, f) != 64 * 64 * 4) { free(px); px = NULL; } fclose(f); }
    snprintf(emv_pics[emv_npics].hex, sizeof emv_pics[0].hex, "%s", hex);
    emv_pics[emv_npics].px = px;
    return emv_pics[emv_npics++].px;
}

/* the tile row nearest to a colour (NULL with no rows) */
static const EmvRow *emv_tone(int r, int g, int b) {
    const EmvRow *best = NULL; long bd = 0;
    for (int i = 0; i < emv_nrows; i++) {
        const EmvRow *t = &emv_rows[i];
        if (t->kind != 'T') continue;
        long dr = r - t->in[0], dg = g - t->in[1], db = b - t->in[2], d = dr * dr + dg * dg + db * db;
        if (!best || d < bd) { best = t; bd = d; }
    }
    return best;
}

/* the emoji of an event / actor name: the longest NAME prefix wins, NAME | * is everyone else. "-" = keep the normal drawing. */
static const char *emv_name(const char *name) {
    const char *hex = NULL, *star = NULL; size_t best = 0;
    for (int i = 0; i < emv_nrows; i++) {
        const EmvRow *t = &emv_rows[i];
        if (t->kind != 'N') continue;
        if (!strcmp(t->key, "*")) { star = t->hex; continue; }
        size_t n = strlen(t->key);
        if (n > best && !strncmp(name, t->key, n)) { best = n; hex = t->hex; }
    }
    if (!hex) hex = star;
    return hex && strcmp(hex, "-") ? hex : NULL;
}

static const char *emv_glyph(char g) {
    for (int i = 0; i < emv_nrows; i++) if (emv_rows[i].kind == 'G' && emv_rows[i].key[0] == g) return emv_rows[i].hex;
    return NULL;
}

/* scale an emoji into a size x size square at (x0,y0), alpha blended; each target pixel is the average of its source box */
static void emv_blit(unsigned char *dst, int W, int H, int x0, int y0, int size, const unsigned char *pic) {
    if (!pic || size < 1) return;
    for (int y = 0; y < size; y++) {
        if (y0 + y < 0 || y0 + y >= H) continue;
        int sy0 = y * 64 / size, sy1 = (y + 1) * 64 / size; if (sy1 <= sy0) sy1 = sy0 + 1;
        for (int x = 0; x < size; x++) {
            if (x0 + x < 0 || x0 + x >= W) continue;
            int sx0 = x * 64 / size, sx1 = (x + 1) * 64 / size; if (sx1 <= sx0) sx1 = sx0 + 1;
            unsigned r = 0, g = 0, b = 0, a = 0, n = 0;
            for (int j = sy0; j < sy1; j++) for (int i = sx0; i < sx1; i++) { const unsigned char *s = pic + (j * 64 + i) * 4; r += s[0] * s[3]; g += s[1] * s[3]; b += s[2] * s[3]; a += s[3]; n++; }
            if (!a) continue;
            unsigned al = a / n; unsigned char *d = dst + ((size_t)(y0 + y) * W + x0 + x) * 4;
            d[0] = (unsigned char)((r / a * al + d[0] * (255 - al)) / 255);
            d[1] = (unsigned char)((g / a * al + d[1] * (255 - al)) / 255);
            d[2] = (unsigned char)((b / a * al + d[2] * (255 - al)) / 255);
            if (d[3] < al) d[3] = (unsigned char)al;
        }
    }
}

/* one map tile the emoji way: dark gap, bevelled colour square, one emoji on it (or a plain square when hex is "-") */
static void emv_tile(unsigned char *dst, int W, int H, int x0, int y0, int size, int r, int g, int b, const char *hex) {
    int gap = size >= 12 ? size / 16 + 1 : 0, hi = size / 12;
    for (int y = 0; y < size; y++) {
        if (y0 + y < 0 || y0 + y >= H) continue;
        for (int x = 0; x < size; x++) {
            if (x0 + x < 0 || x0 + x >= W) continue;
            int cr = r, cg = g, cb = b;
            if (x < gap || y < gap || x >= size - gap || y >= size - gap) { cr = 28; cg = 40; cb = 56; }
            else if (y < gap + hi || x < gap + hi) { cr = r + (255 - r) / 3; cg = g + (255 - g) / 3; cb = b + (255 - b) / 3; }
            unsigned char *d = dst + ((size_t)(y0 + y) * W + x0 + x) * 4;
            d[0] = (unsigned char)cr; d[1] = (unsigned char)cg; d[2] = (unsigned char)cb; d[3] = 255;
        }
    }
    int e = size * 13 / 16;
    emv_blit(dst, W, H, x0 + (size - e) / 2, y0 + (size - e) / 2, e, emv_pic(hex));
}

/* a tiled picture (atlas or painted map) turned into emoji tiles: each tile becomes the TONE row of its own average colour. Returns a new image, w*scale x h*scale; NULL = keep the old one.
 * A tile that covers little of its square (an object drawn over a floor) stays see-through around its emoji. */
static unsigned char *emv_retile(const unsigned char *src, int w, int h, int tile, int scale) {
    if (!src || tile < 4 || scale < 1 || !emv_nrows) return NULL;
    int ow = w * scale, oh = h * scale, ot = tile * scale;
    unsigned char *out = (unsigned char *)calloc((size_t)ow * (size_t)oh, 4);
    if (!out) return NULL;
    for (int ty = 0; ty + tile <= h; ty += tile)
        for (int tx = 0; tx + tile <= w; tx += tile) {
            long r = 0, g = 0, b = 0, n = 0;
            for (int y = 0; y < tile; y++) for (int x = 0; x < tile; x++) { const unsigned char *s = src + ((size_t)(ty + y) * w + tx + x) * 4; if (s[3] < 128) continue; r += s[0]; g += s[1]; b += s[2]; n++; }
            if (n * 20 < (long)tile * tile) continue;
            const EmvRow *t = emv_tone((int)(r / n), (int)(g / n), (int)(b / n));
            if (!t) continue;
            if (n * 100 >= (long)tile * tile * 85) emv_tile(out, ow, oh, tx * scale, ty * scale, ot, t->out[0], t->out[1], t->out[2], t->hex);
            else if (strcmp(t->hex, "-")) emv_blit(out, ow, oh, tx * scale + ot / 16, ty * scale + ot / 16, ot - ot / 8, emv_pic(t->hex));
            else emv_tile(out, ow, oh, tx * scale + ot / 4, ty * scale + ot / 4, ot / 2, t->out[0], t->out[1], t->out[2], "-");
        }
    return out;
}

/* a board book's PIECES are painted into its square pictures, so a retile by colour loses them: PIECE | <book> | <map.txt glyph> | <hex> | <disc rrggbb> draws each one back, a disc and its emoji.
 * atlas_cols > 0: img is that desk's tile atlas (the slot comes from cells.txt); 0: img is the painted map itself */
static void emv_pieces(unsigned char *img, int w, int h, int tile, const char *desk, int atlas_cols) {
    int n = 0; for (int i = 0; i < emv_nrows; i++) if (emv_rows[i].kind == 'P') { char need[48]; snprintf(need, sizeof need, "%.*s", (int)strlen(emv_rows[i].key) - 1, emv_rows[i].key); if (strstr(desk, need)) n++; }
    if (!n || !img || tile < 4) return;
    char p[4700], ml[512], cl[8192];
    snprintf(p, sizeof p, "%s/map.txt", desk); FILE *m = fopen(p, "r"); if (!m) return;
    FILE *c = NULL;
    if (atlas_cols > 0) { snprintf(p, sizeof p, "%s/cells.txt", desk); c = fopen(p, "r"); if (!c) { fclose(m); return; } while (fgets(cl, sizeof cl, c) && strncmp(cl, "cells", 5)) { } }
    for (int y = 0; fgets(ml, sizeof ml, m); y++) {
        char *q = NULL; if (c) { if (!fgets(cl, sizeof cl, c)) break; q = cl; }
        for (int x = 0; ml[x] && ml[x] != '\n' && ml[x] != '\r'; x++) {
            int slot = -1; if (c) { char *e; long f = strtol(q, &e, 10); if (e == q || *e != ',') break; slot = (int)f; strtol(e + 1, &q, 10); }
            const EmvRow *r = NULL;
            for (int i = 0; i < emv_nrows && !r; i++) { const EmvRow *t = &emv_rows[i]; size_t k = strlen(t->key); char need[48]; if (t->kind != 'P' || t->key[k - 1] != ml[x]) continue; snprintf(need, sizeof need, "%.*s", (int)k - 1, t->key); if (strstr(desk, need)) r = t; }
            if (!r) continue;
            int px = c ? slot % atlas_cols * tile : x * tile, py = c ? slot / atlas_cols * tile : y * tile;
            if (px < 0 || py < 0 || px + tile > w || py + tile > h) continue;
            int rad = tile * 7 / 16;
            for (int j = 0; j < tile; j++) for (int i = 0; i < tile; i++) { int dx = i - tile / 2, dy = j - tile / 2; if (dx * dx + dy * dy > rad * rad) continue; unsigned char *d = img + ((size_t)(py + j) * w + px + i) * 4; d[0] = (unsigned char)r->out[0]; d[1] = (unsigned char)r->out[1]; d[2] = (unsigned char)r->out[2]; d[3] = 255; }
            int es = tile * 11 / 16; emv_blit(img, w, h, px + (tile - es) / 2, py + (tile - es) / 2, es, emv_pic(r->hex));
        }
    }
    if (c) fclose(c);
    fclose(m);
}

#endif
