/* MY TERRA: the office seen from above, one character per thing (text-included by office.c). A VIEW only: the same desks, the same places, the same right-click menu.
 * Rows: <house>/@.apps/org-chart/pets/terra_view.pdl. On/off: the file terra_view.on beside the window's ui file (a preference). */
#include "../../board-viewer/ops/bv_cjk_glyph.c"
static char of_terra_flag[PL + 40], of_terra_door[48] = "eden-seed";
static int of_terra_on(void) { return of_terra_flag[0] && !access(of_terra_flag, F_OK); }
static void of_terra_toggle(const char *dir) {
    char p[PL + 40]; snprintf(p, sizeof p, "%s/terra_view.on", dir);
    if (unlink(p)) { FILE *f = fopen(p, "w"); if (f) { fputs("on\n", f); fclose(f); } }
}
static void of_terra_char(unsigned cp, int cx, int cy, int px, unsigned rgb) {
    const unsigned char *a = bv_cjk_coverage(cp, px); if (!a) return;
    for (int j = 0; j < px; j++) for (int i = 0; i < px; i++) {
        int x = cx - px / 2 + i, y = cy - px / 2 + j, k = a[j * px + i]; if (!k || x < 0 || y < 0 || x >= of_w || y >= of_h) continue;
        unsigned char *q = of_px + 4 * ((size_t)y * of_w + x);
        q[0] = (unsigned char)((q[0] * (255 - k) + (int)(rgb >> 16 & 255) * k) / 255); q[1] = (unsigned char)((q[1] * (255 - k) + (int)(rgb >> 8 & 255) * k) / 255); q[2] = (unsigned char)((q[2] * (255 - k) + (int)(rgb & 255) * k) / 255);
    }
}
/* the character and colour of one desk, from the rows */
static void of_terra_look(const char *key, unsigned *cp, unsigned *rgb) {
    char p[PL + 80], l[200]; snprintf(p, sizeof p, "%.3000s/@.apps/org-chart/pets/terra_view.pdl", g_house); FILE *f = fopen(p, "r"); int got_c = 0, got_g = 0; *cp = 0x4EBA; *rgb = 0xe8dcc0; if (!f) return;
    while (fgets(l, sizeof l, f)) {
        char kind[12], pat[48], val[16]; if (sscanf(l, "%11s | %47s | %15s", kind, pat, val) != 3) continue;
        if (strcmp(pat, "*") && !strstr(key, pat)) continue;
        if (!got_g && !strcmp(kind, "GLYPH")) { *cp = bv_cjk_utf8_first(val); got_g = 1; }
        if (!got_c && !strcmp(kind, "COLOR")) { *rgb = (unsigned)strtoul(val, NULL, 16); got_c = 1; }
    }
    fclose(f);
}
static void of_terra_draw(const Org *o, const OlRect *box, const OrgStyle *st) {
    const int C = 28; of_rect(0, 0, of_w, of_h, 0x0c1410);
    for (int y = 0; y < of_h / C; y++) for (int x = 0; x < of_w / C; x++) {
        int wall = !x || !y || x == of_w / C - 1 || y == of_h / C - 1;
        if (wall) of_terra_char(0x5899, x * C + C / 2, y * C + C / 2, C - 6, 0x6a6258);      /* 墙 */
        else of_rect(x * C + C / 2 - 1, y * C + C / 2 - 1, 2, 2, 0x26382c);
    }
    of_text("MY TERRA", of_w / 2, C + 8, of_w - 4 * C, 3, 0x5fe07a);
    of_text("SHIFT + ? BACK TO THE OFFICE", of_w / 2, C + 36, of_w - 4 * C, 1, 0x9fb8a8);
    for (int i = 0; i < o->nn; i++) {
        const OlRect *r = &box[i]; if (r->w <= 0) continue;
        char key[400]; snprintf(key, sizeof key, "%s %s %s", o->n[i].id, o->n[i].style, st[i].art);
        unsigned cp, rgb; of_terra_look(key, &cp, &rgb);
        int cx = r->x + r->w / 2, cy = r->y + r->h / 2;
        of_rect(cx - 17, cy - 17, 34, 34, o->n[i].busy ? 0x4a3c10 : 0x0c1410);      /* lit while busy */
        of_terra_char(cp, cx, cy, 30, rgb);
        of_text(o->n[i].label, cx, cy + 20, r->w > 96 ? r->w : 96, 1, o->n[i].busy ? 0xffd866 : 0xc9d6c0);
    }
}
