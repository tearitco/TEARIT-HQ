/* khtpm_draw_core.c — real, shared generic draw layer (2026-08-16,
 * khtpm-merge-how2.md Stage 5 §5d, real generic-binary-merge follow-up
 * to css_layout_pass()). Ported verbatim from db-hq's own
 * khtpm_hq_render.c `alloc_pixel()`/`xft_color()`/`font_for()`/
 * `draw_elem()`/`render_tree()` (the most mature, most recently
 * bugfixed copy — includes the real 2026-08-16 dark-theme fallback
 * fixes) — this is the piece Stage 3 never extracted: css_layout_pass()
 * only computes geometry, every app's own PIXEL drawing was still
 * separate, bespoke C, confirmed via a direct grep finding zero shared
 * `draw_elem()` anywhere before this file.
 *
 * REAL, LOAD-BEARING INCLUDE-ORDER REQUIREMENT, same class as
 * khtpm_relay_utils.c (NOT like khtpm_render_core.c, which is
 * deliberately X11-free and included first): this file needs
 * `Display *dpy`, `int screen`, `Colormap cmap`, `GC gc`, `Pixmap buf`,
 * `XftDraw *xftdraw_buf`, `int g_focus_nav`, and a real `scaled(int)`
 * function ALL already declared by the consumer BEFORE this
 * `#include` — include it AFTER X11/Xft headers and after those
 * globals are declared, not near the top like khtpm_render_core.c.
 * This is a genuinely legitimate #include-shared case per this doc's
 * own "HOUSE STANDARD" decision rule: pure, stateless, per-frame
 * hot-path logic that needs direct access to the caller's own live X11
 * connection/drawable every single frame — real ops/fork-exec doesn't
 * fit here, this isn't a discrete one-shot action. */
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

/* Colour caches. cmap never changes after startup (DefaultColormap), so a
 * pixel/XftColor allocated for a given spec stays valid for the process
 * lifetime. Without this, a palette redraw (256+ tiles, each draw_elem()
 * calling alloc_pixel()/xft_color() several times) was ~1000+ synchronous
 * X round-trips = ~0.5s wall time per frame - the "palettes are
 * incredibly slow" report. A palette frame uses well under 32 distinct
 * colours. */
#define KH_COLOR_CACHE_N 64
static unsigned long alloc_pixel(const char *spec) {
    if (!spec || !spec[0]) return BlackPixel(dpy, screen);
    static struct { char spec[24]; unsigned long px; } cache[KH_COLOR_CACHE_N];
    static int ncache = 0;
    for (int i = 0; i < ncache; i++)
        if (strcmp(cache[i].spec, spec) == 0) return cache[i].px;
    XColor c;
    unsigned long px = BlackPixel(dpy, screen);
    if (spec[0] == '#') {
        if (XParseColor(dpy, cmap, spec, &c) && XAllocColor(dpy, cmap, &c)) px = c.pixel;
    } else if (XAllocNamedColor(dpy, cmap, spec, &c, &c)) {
        px = c.pixel;
    }
    if (ncache < KH_COLOR_CACHE_N && strlen(spec) < sizeof(cache[0].spec)) {
        snprintf(cache[ncache].spec, sizeof(cache[0].spec), "%s", spec);
        cache[ncache].px = px;
        ncache++;
    }
    return px;
}

/* NOT cached: callers XftColorFree() the result, so a shared/cached
 * XftColor would be use-after-free. XftColorAllocValue is one round-trip
 * (vs alloc_pixel's two) so the payoff is smaller anyway. */
static XftColor xft_color(const char *spec) {
    XftColor xc;
    XRenderColor rc = {0, 0, 0, 0xffff};
    if (spec && spec[0] == '#' && strlen(spec) >= 7) {
        unsigned int r, g, b;
        sscanf(spec + 1, "%02x%02x%02x", &r, &g, &b);
        rc.red = (unsigned short)(r * 257); rc.green = (unsigned short)(g * 257); rc.blue = (unsigned short)(b * 257);
    }
    XftColorAllocValue(dpy, DefaultVisual(dpy, screen), cmap, &rc, &xc);
    return xc;
}

/* REAL FIX 2026-09-04, direct live report ("white text doesn't have
 * black background... not readable") - a real, DIFFERENT bug from the
 * badge-blackout fix earlier this same day. Badges always sit on their
 * own fixed dark #141414 chip (that fix correctly stopped computing
 * contrast against the wrong surface, the element's own bg). Plain
 * dock-cell LABEL text has no such chip at all - it draws straight
 * onto the dock window's real fill, which for a dock window specifically
 * is g_theme_bg (redraw()'s own `window_is_dock() ? g_theme_bg :
 * "#1c1c1c"` fill), a user-changeable theme color, NOT the CSS's
 * hardcoded dark `window.dock-header { background: #1c1c1c }` the
 * .dock-cell text color (#cccccc) was tuned against. A light/tan theme
 * (this house's current default) makes light-on-light text unreadable.
 * This time the surface being tested really is the one the text sits
 * on - not the same mistake. Scoped to window_is_dock() only; every
 * other window's plain text keeps its existing, unrelated color. */
static int kh_hex_luma(const char *hex) {
    if (!hex || hex[0] != '#' || strlen(hex) < 7) return 255; /* honest default: assume light, matches this house's own light-theme default */
    unsigned int r, g, b;
    if (sscanf(hex + 1, "%02x%02x%02x", &r, &g, &b) != 3) return 255;
    return (int)(r * 299 + g * 587 + b * 114) / 1000;
}

/* Real font cache, same pattern as chat-hai/db-hq's own real
 * measure_text_px() fix (khtpm-merge-how2.md §3.2). Caller must NOT
 * XftFontClose() the returned font - shared, cached handle. */
static XftFont *font_for(const CssStyle *st) {
    char spec[128];
    /* g_ui_font_family - house-wide default font (hq_ui.pdl font_family=,
     * settings picker), declared in khtpm_core_render.c before this file
     * is #include'd there - falls back to "DejaVu Sans" if that global
     * were ever missing (defensive, not expected to trigger). A
     * window's own real CSS font-family (st->has_font_family) always
     * wins - this is only the default this file used to hard-literal. */
    const char *fam = st->has_font_family ? st->font_family : g_ui_font_family;
    /* PAGE ZOOM (2026-10-13): through zoomed(), not scaled(), so a zoom
     * changes glyphs and re-wraps without moving ROW_H (which IS a
     * scaled() macro - see zoomed()'s own comment for why that matters). */
    int size = zoomed(st->has_font_size ? st->font_size : 12);
    snprintf(spec, sizeof(spec), "%s:pixelsize=%d%s", fam, size, (st->has_font_weight && st->font_weight_bold) ? ":bold" : "");

    /* kh_font_cached(): the window's one multi-entry font cache, declared in khtpm_core_render.c before this file is #include'd (owner 2026-10-22: the single slot that used to be here
     * re-opened a font through fontconfig on every label whenever two specs alternated - 55 percent of a board window's CPU). Callers still must NOT XftFontClose() the result. */
    return kh_font_cached(spec, "DejaVu Sans:pixelsize=10");
}

/* A <text_area>'s OWN text zoom (the editor's - and + buttons): the file's text grows, the menu words do not (JB 2026-12-30). */
static int g_area_zoom_pct = 100;
static XftFont *font_for_area(const CssStyle *st) {
    if (g_area_zoom_pct == 100) return font_for(st);
    CssStyle z = *st; z.font_size = ((st->has_font_size ? st->font_size : 12) * g_area_zoom_pct + 50) / 100; z.has_font_size = 1;
    return font_for(&z);
}

/* Width of the line-number strip inside a <text_area class="line-numbers">, 0 for every other box. The numbers belong to the box, not to a
 * second list beside it: they are placed by the same loop that places the rows, so badge row, font, zoom and wrap cannot drift apart. The
 * drawing, the click hit test and the wrap measurer all ask here. Room for 3 digits at least, more when the file needs them. */
static int kh_ta_gutter_w(Elem *e, XftFont *font) {
    if (!font || strcmp(e->tag, "text_area") != 0 || !elem_has_class(e, "line-numbers")) return 0;
    int lines = 1;
    for (const char *p = kh_ta(e); (p = strchr(p, '\n')) != NULL; p++) lines++;
    char widest[16];
    int digits = snprintf(widest, sizeof(widest), "%d", lines);
    if (digits < 3) digits = 3;
    memset(widest, '0', (size_t)digits); widest[digits] = '\0';
    XGlyphInfo gi;
    XftTextExtentsUtf8(dpy, font, (const FcChar8 *)widest, digits, &gi);
    return gi.xOff + 10;
}

static void draw_text_emoji(XftFont *f, XftColor *c, int x, int y, const char *s);   /* fwd, defined below */
/* one line number, right-aligned just left of the text column, on the row's own baseline */
static void draw_line_number(XftFont *font, XftColor *col, int text_x, int baseline, int n) {
    char num[16];
    int len = snprintf(num, sizeof(num), "%d", n);
    XGlyphInfo gi;
    XftTextExtentsUtf8(dpy, font, (const FcChar8 *)num, len, &gi);
    draw_text_emoji(font, col, text_x - 8 - gi.xOff, baseline, num);
}

/* ---------- REAL sprite textures (2026-08-25, Stage 2 palettes port -
 * ported verbatim from khtpm_hq_render.c's own hq_sprite()/
 * hq_blit_sprite(), itself from khtpm_strip_parser.c's tab_sprite()/
 * blit_tab_sprite() - the house's one real emoji->image mechanism.
 * Placed in the SHARED draw layer (not per-mode) since it's pure,
 * stateless, X11-drawing code with zero db-hq/palettes-specific
 * dependencies - any future mode gets it for free. */
#define HQ_SPRITE_PX_MAX 64
#include "sprite_cache.c" /* decoded-sprite disk cache + per-frame load budget (palette tile lag, BOOK 03-pitfalls/palette-tile-load-lag.md) */
/* Display-only offset for the nav badge number (owner 2026-10-05, 18.pc-hq/CURSWORD-POSSESSION-
 * DESIGN.md): a window of class "nav-after-top" (the hotbar) shows its cells numbered AFTER the top
 * bar's, i.e. local index + base. Internal nav indexes (g_nav[], nav_index) stay local 1..N; only the
 * drawn number and the typed-number lookup in handle_key add / subtract this base. 0 = unchanged. */
static int g_nav_display_base = 0;
typedef struct {
    char path[512];
    unsigned char *rgba;
    int res;
    time_t mtime;
    long last_used; /* real LRU tick - see g_hq_sprite_tick's own comment */
} HqSprite;
/* REAL FIX 2026-08-28, part 2 (live report, direct: "caching isn't
 * having an effect this go round" - correctly caught a SECOND real
 * bug this same session, not the same one already fixed) - a fixed-
 * size cache with NO eviction, no matter how large, eventually
 * overflows once a real user browses enough DISTINCT sprite paths in
 * one session (confirmed live: World's A/B/C tabs alone already total
 * 32+256+256=544 unique paths, past even the 512 this file was just
 * bumped to). Bumping the number again would only move the same
 * failure further out, not fix it - real LRU eviction (least-recently-
 * used slot reused when the cache is full) is the actual durable fix,
 * ported as the standard fixed-capacity-cache pattern, not invented
 * from scratch. g_hq_sprite_tick is a simple monotonic counter, bumped
 * on every real access (hit or fresh load) - the slot with the
 * smallest stamp is the one nothing has touched longest. */
#define HQ_SPRITE_CACHE_N 512
static HqSprite g_hq_sprite_cache[HQ_SPRITE_CACHE_N];
/* startup-cost counters (owner 2026-10-06: bottom bar entity cells ~20 s to draw; is it sprite load or blit?). Read by the dock's
 * boot-timeline mark in khtpm_core_render.c; two clock_gettime calls per cell per paint - negligible. */
static double g_hqs_blit_ms = 0, g_hqs_load_ms = 0;
static int g_hqs_blits = 0, g_hqs_loads = 0;
static unsigned long g_paint_gen = 0;     /* bumped at the start of each redraw; keys the per-paint backdrop band in kh_blit_skin_tile */
static double g_hqs_skin_ms = 0; static int g_hqs_skin_blocks = 0; /* tile-skin blocks painted (kh_draw_skin_rect) */
static double hqs_now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000.0 + t.tv_nsec / 1e6; }
static long g_hq_sprite_tick = 0;

/* defer_ok=1 (palette/swatch grid tiles only): when this paint has already spent its load budget (sprite_cache.c), a COLD tile is not
 * decoded now; NULL comes back, the cell stays empty and spc_frame_deferred() makes redraw() schedule another paint. Cache hits
 * and callers with defer_ok=0 behave exactly as before. */
static HqSprite *hq_sprite_ex(const char *dir, int defer_ok) {
    if (!dir || !dir[0]) return NULL;
    char pth[512];
    snprintf(pth, sizeof(pth), "%s", dir);
    size_t pl = strlen(pth);
    while (pl > 0 && (pth[pl - 1] == '\n' || pth[pl - 1] == '\r' || pth[pl - 1] == ' ' || pth[pl - 1] == '\t'))
        pth[--pl] = 0;
    if (!pth[0]) return NULL;
    char csv_path[520];
    snprintf(csv_path, sizeof(csv_path), "%s/sprite.csv", pth);
    struct stat st;
    time_t mt = 0;
    int have_st = (stat(csv_path, &st) == 0);
    if (have_st) mt = st.st_mtime;
    for (int i = 0; i < HQ_SPRITE_CACHE_N; i++) {
        if (g_hq_sprite_cache[i].rgba && strcmp(g_hq_sprite_cache[i].path, pth) == 0) {
            if (mt != g_hq_sprite_cache[i].mtime) {
                free(g_hq_sprite_cache[i].rgba);
                memset(&g_hq_sprite_cache[i], 0, sizeof(HqSprite));
                break;
            }
            g_hq_sprite_cache[i].last_used = ++g_hq_sprite_tick;
            return &g_hq_sprite_cache[i];
        }
    }
    if (!have_st) return NULL;
    if (defer_ok && !spc_may_load()) return NULL; /* progressive load: budget spent, redraw() repaints for the rest */
    double _hqs_t0 = hqs_now_ms();
    int res = 0, _src = 0;
    unsigned char *pixels = spc_load(pth, &st, &res, &_src);
    if (!pixels) return NULL;
    int slot = -1;
    for (int i = 0; i < HQ_SPRITE_CACHE_N; i++) {
        if (!g_hq_sprite_cache[i].rgba) { slot = i; break; }
    }
    if (slot < 0) {
        /* Cache full - real LRU eviction (2026-08-28), not a silent
         * drop. Find the slot with the OLDEST last_used stamp (the one
         * nothing has touched longest) and reuse it - a real user
         * cycling through more distinct sprites than the cache can
         * hold at once should see the LEAST recently viewed ones
         * re-decoded on return, not a fixed hard wall past which
         * sprites just stop appearing. */
        long oldest = g_hq_sprite_cache[0].last_used;
        slot = 0;
        for (int i = 1; i < HQ_SPRITE_CACHE_N; i++) {
            if (g_hq_sprite_cache[i].last_used < oldest) { oldest = g_hq_sprite_cache[i].last_used; slot = i; }
        }
        free(g_hq_sprite_cache[slot].rgba);
    }
    snprintf(g_hq_sprite_cache[slot].path, sizeof(g_hq_sprite_cache[slot].path), "%s", pth);
    g_hq_sprite_cache[slot].rgba = pixels;
    g_hq_sprite_cache[slot].res = res;
    g_hq_sprite_cache[slot].mtime = mt;
    g_hq_sprite_cache[slot].last_used = ++g_hq_sprite_tick;
    spc_loaded(hqs_now_ms() - _hqs_t0);
    g_hqs_load_ms += hqs_now_ms() - _hqs_t0; g_hqs_loads++;
    return &g_hq_sprite_cache[slot];
}
static HqSprite *hq_sprite(const char *dir) { return hq_sprite_ex(dir, 0); }

/* sample_backdrop: when set, composite transparent pixels over the pixels
 * ACTUALLY already painted in `buf` behind the sprite (read back with
 * XGetImage), not over the flat bg_pixel. bg_pixel is only a guess at
 * what is behind the tile (theme colour), and is wrong wherever a window
 * body is deliberately tinted differently from the theme/header colour
 * (File Explorer body vs header). Falls back to bg_pixel for any pixel
 * outside the buffer or if the readback fails. */
static void hq_blit_sprite(HqSprite *sp, int x0, int y0, int px, unsigned long bg_pixel, int sample_backdrop) {
    Visual *vis = DefaultVisual(dpy, DefaultScreen(dpy));
    int depth = DefaultDepth(dpy, DefaultScreen(dpy));
    unsigned long rmask = vis->red_mask, gmask = vis->green_mask, bmask = vis->blue_mask;
    int rshift = 0, gshift = 0, bshift = 0;
    while (rmask && !(rmask & (1UL << rshift))) rshift++;
    while (gmask && !(gmask & (1UL << gshift))) gshift++;
    while (bmask && !(bmask & (1UL << bshift))) bshift++;
    unsigned long br = (bg_pixel >> rshift) & 0xff;
    unsigned long bg2 = (bg_pixel >> gshift) & 0xff;
    unsigned long bb = (bg_pixel >> bshift) & 0xff;
    int res = sp->res;
    unsigned char *bufpx = calloc((size_t)px * px, 4);
    if (!bufpx) return;
    XImage *back = NULL;
    int back_x = 0, back_y = 0, back_w = 0, back_h = 0;
    if (sample_backdrop) {
        Window root_ret; int gx, gy; unsigned int gw, gh, gb, gd;
        if (XGetGeometry(dpy, buf, &root_ret, &gx, &gy, &gw, &gh, &gb, &gd)) {
            int bx0 = x0 < 0 ? 0 : x0, by0 = y0 < 0 ? 0 : y0;
            int bx1 = x0 + px > (int)gw ? (int)gw : x0 + px;
            int by1 = y0 + px > (int)gh ? (int)gh : y0 + px;
            if (bx1 > bx0 && by1 > by0) {
                back = XGetImage(dpy, buf, bx0, by0, (unsigned)(bx1 - bx0), (unsigned)(by1 - by0), AllPlanes, ZPixmap);
                back_x = bx0; back_y = by0; back_w = bx1 - bx0; back_h = by1 - by0;
            }
        }
    }
    for (int y = 0; y < px; y++) {
        int sy = (y * res) / px;
        if (sy >= res) sy = res - 1;
        for (int x = 0; x < px; x++) {
            int sx = (x * res) / px;
            if (sx >= res) sx = res - 1;
            const unsigned char *pix = &sp->rgba[(sy * res + sx) * 4];
            int a = pix[3];
            int pr = (int)br, pg = (int)bg2, pb = (int)bb;
            if (back) {
                int ax = x0 + x - back_x, ay = y0 + y - back_y;
                if (ax >= 0 && ay >= 0 && ax < back_w && ay < back_h) {
                    unsigned long bp = XGetPixel(back, ax, ay);
                    pr = (int)((bp >> rshift) & 0xff);
                    pg = (int)((bp >> gshift) & 0xff);
                    pb = (int)((bp >> bshift) & 0xff);
                }
            }
            int r = (pix[0] * a + pr * (255 - a)) / 255;
            int g = (pix[1] * a + pg * (255 - a)) / 255;
            int b = (pix[2] * a + pb * (255 - a)) / 255;
            unsigned long word = ((unsigned long)r << rshift) | ((unsigned long)g << gshift) | ((unsigned long)b << bshift);
            bufpx[(y * px + x) * 4 + 0] = (unsigned char)(word & 0xff);
            bufpx[(y * px + x) * 4 + 1] = (unsigned char)((word >> 8) & 0xff);
            bufpx[(y * px + x) * 4 + 2] = (unsigned char)((word >> 16) & 0xff);
            bufpx[(y * px + x) * 4 + 3] = (unsigned char)((word >> 24) & 0xff);
        }
    }
    XImage *img = XCreateImage(dpy, vis, depth, ZPixmap, 0, (char *)bufpx, px, px, 32, 0);
    if (img) {
        img->byte_order = LSBFirst;
        XPutImage(dpy, buf, gc, img, 0, 0, x0, y0, px, px);
        XDestroyImage(img);
    } else {
        free(bufpx);
    }
    if (back) XDestroyImage(back);
}

/* RECTANGULAR blit (sprite-hero): stretch a square sprite.csv into a
 * dw x dh box. Deliberately uncached and backdrop-free (flattened onto
 * bg_pixel): a hero tile is one per page, and page screenshots are
 * opaque anyway. The square->rect stretch also restores the original
 * aspect of a 16:9 shot that was square-sampled into the sprite. */
static void hq_blit_sprite_rect(HqSprite *sp, int x0, int y0, int dw, int dh, unsigned long bg_pixel) {
    Visual *vis = DefaultVisual(dpy, DefaultScreen(dpy));
    int depth = DefaultDepth(dpy, DefaultScreen(dpy));
    unsigned long rmask = vis->red_mask, gmask = vis->green_mask, bmask = vis->blue_mask;
    int rshift = 0, gshift = 0, bshift = 0;
    while (rmask && !(rmask & (1UL << rshift))) rshift++;
    while (gmask && !(gmask & (1UL << gshift))) gshift++;
    while (bmask && !(bmask & (1UL << bshift))) bshift++;
    int br = (int)((bg_pixel >> rshift) & 0xff);
    int bg2 = (int)((bg_pixel >> gshift) & 0xff);
    int bb = (int)((bg_pixel >> bshift) & 0xff);
    int res = sp->res;
    if (dw <= 0 || dh <= 0 || res <= 0) return;
    unsigned char *bufpx = calloc((size_t)dw * dh, 4);
    if (!bufpx) return;
    for (int y = 0; y < dh; y++) {
        int sy = (y * res) / dh; if (sy >= res) sy = res - 1;
        for (int x = 0; x < dw; x++) {
            int sx = (x * res) / dw; if (sx >= res) sx = res - 1;
            const unsigned char *pix = &sp->rgba[(sy * res + sx) * 4];
            int a = pix[3];
            int r = (pix[0] * a + br * (255 - a)) / 255;
            int g = (pix[1] * a + bg2 * (255 - a)) / 255;
            int b = (pix[2] * a + bb * (255 - a)) / 255;
            unsigned long word = ((unsigned long)r << rshift) | ((unsigned long)g << gshift) | ((unsigned long)b << bshift);
            bufpx[(y * dw + x) * 4 + 0] = (unsigned char)(word & 0xff);
            bufpx[(y * dw + x) * 4 + 1] = (unsigned char)((word >> 8) & 0xff);
            bufpx[(y * dw + x) * 4 + 2] = (unsigned char)((word >> 16) & 0xff);
            bufpx[(y * dw + x) * 4 + 3] = (unsigned char)((word >> 24) & 0xff);
        }
    }
    XImage *img = XCreateImage(dpy, vis, depth, ZPixmap, 0, (char *)bufpx, dw, dh, 32, 0);
    if (img) {
        img->byte_order = LSBFirst;
        XPutImage(dpy, buf, gc, img, 0, 0, x0, y0, dw, dh);
        XDestroyImage(img);
    } else {
        free(bufpx);
    }
}

/* SKIN TILE CACHE (owner 2026-10-22: "cache those and push"). A skin tile is rescaled from its sprite.csv and alpha-blended over a flat colour one pixel at a time, then sent to the server with
 * XPutImage, on EVERY paint of every skinned tab and button: hq_blit_sprite under kh_draw_skin_rect was about half of the CPU of a board window (SIGPROF profile). With sample_backdrop off the
 * result depends only on (sprite file + mtime, tile size, background colour), so each distinct tile is rendered ONCE through hq_blit_sprite, captured into a server-side Pixmap, and every later
 * paint is one XCopyArea (no pixel work, no data over the socket). 128 tiles, least recently used is freed. A tile that would not lie fully inside the buffer is drawn the slow way, uncached. */
typedef struct { char path[512]; time_t mtime; int px; unsigned long bg; unsigned long long bd; Pixmap pm; long used; } KhSkinTile;
#define KH_SKIN_TILES 512
static KhSkinTile g_skin_tiles[KH_SKIN_TILES];
static long g_skin_tile_tick = 0;
/* sample != 0 (palette / swatch tiles): the tile is blended over what is ALREADY painted behind it, so the backdrop is part of the key. The region is read back once (small), hashed (FNV-1a), and
 * the hash joins the key: same sprite over the same backdrop is one XCopyArea, a different backdrop is a different tile, so the result is pixel-identical to the slow path. A tile that is not
 * fully inside the buffer is drawn the slow way, uncached. */
static void kh_blit_skin_tile(HqSprite *sp, int x0, int y0, int px, unsigned long bg_pixel, int sample) {
    /* LIVE THEME CHANGE (owner 2026-10-28: "old theme still rendering behind some entities on the bottom tb where alpha transparency was and didn't update"). The per-row backdrop band below is read ONCE at the
     * first tile of a row, which is only true for a grid of tiles that nothing paints over. A dock cell paints its own skin right before its icon, i.e. after that band was read, so the cache key could not tell
     * stone from no skin: after a skin or theme change an icon blended over the OLD backdrop was served again from the cache (a taskbar restart emptied the cache, which is why a restart "fixed" it). Measured:
     * fresh bar vs the same bar after a live switch differed by 1353 pixels, all inside the icon rows. A dock holds a handful of small icons, so it blends over its true live backdrop every paint and skips the cache. */
    if (sample && window_is_dock()) { hq_blit_sprite(sp, x0, y0, px, bg_pixel, 1); return; }
    Window root_ret; int gx, gy; unsigned int gw, gh, gb, gd;
    int inside = x0 >= 0 && y0 >= 0 && XGetGeometry(dpy, buf, &root_ret, &gx, &gy, &gw, &gh, &gb, &gd) && x0 + px <= (int)gw && y0 + px <= (int)gh;
    unsigned long long bd = 0;
    if (sample) {
        if (!inside) { hq_blit_sprite(sp, x0, y0, px, bg_pixel, 1); return; }
        /* one XGetImage per ROW of tiles per paint (a round trip costs about 0.3 ms however small the image: 256 per-tile reads were most of a palette paint); tiles of a row are side by side, never overlapping, so
         * the band read at the first tile of the row still holds the true backdrop of the later ones. g_paint_gen is bumped at the start of every redraw. */
        static XImage *band = NULL; static unsigned long band_gen = 0; static int band_y = -1, band_h = 0, band_buf_w = 0;
        if (!band || band_gen != g_paint_gen || band_y != y0 || band_h != px || band_buf_w != (int)gw) {
            if (band) { XDestroyImage(band); band = NULL; }
            band = XGetImage(dpy, buf, 0, y0, gw, (unsigned)px, AllPlanes, ZPixmap);
            band_gen = g_paint_gen; band_y = y0; band_h = px; band_buf_w = (int)gw;
        }
        if (!band) { hq_blit_sprite(sp, x0, y0, px, bg_pixel, 1); return; }
        int bpp = band->bits_per_pixel / 8;
        bd = 1469598103934665603ULL;
        for (int yy = 0; yy < px; yy++) {
            const unsigned char *d = (const unsigned char *)band->data + (size_t)yy * band->bytes_per_line + (size_t)x0 * bpp;
            for (int i = 0; i < px * bpp; i++) { bd ^= d[i]; bd *= 1099511628211ULL; }
        }
        if (!bd) bd = 1;
    }
    KhSkinTile *hit = NULL, *free_slot = NULL, *lru = NULL;
    for (int i = 0; i < KH_SKIN_TILES; i++) {
        KhSkinTile *t = &g_skin_tiles[i];
        if (!t->pm) { if (!free_slot) free_slot = t; continue; }
        if (t->px == px && t->bg == bg_pixel && t->bd == bd && t->mtime == sp->mtime && strcmp(t->path, sp->path) == 0) { hit = t; break; }
        if (!lru || t->used < lru->used) lru = t;
    }
    if (hit) { hit->used = ++g_skin_tile_tick; XCopyArea(dpy, hit->pm, buf, gc, 0, 0, (unsigned)px, (unsigned)px, x0, y0); return; }
    hq_blit_sprite(sp, x0, y0, px, bg_pixel, sample);      /* the one slow render of this tile */
    if (!inside) return;
    KhSkinTile *t = free_slot ? free_slot : lru;
    if (!t) return;
    if (t->pm) { XFreePixmap(dpy, t->pm); t->pm = 0; }
    Pixmap pm = XCreatePixmap(dpy, buf, (unsigned)px, (unsigned)px, gd);
    if (!pm) return;
    XCopyArea(dpy, buf, pm, gc, x0, y0, (unsigned)px, (unsigned)px, 0, 0);
    snprintf(t->path, sizeof(t->path), "%s", sp->path); t->mtime = sp->mtime; t->px = px; t->bg = bg_pixel; t->bd = bd; t->pm = pm; t->used = ++g_skin_tile_tick;
}

/* ---------- RPG Maker tile bar skin (2026-10-08, owner: "we need these tile renders") ----------
 * bar_skin=<id> in #.desktop/hq_ui.pdl (empty = off = today's solid fills) names a SKIN row in
 * &.widgits/taskbar-settings/bar_skins.pdl: three folders (left cap, repeated middle, right cap) that each hold
 * a sprite.csv, drawn through the same hq_sprite()/hq_blit_sprite() the Palettes tiles use. An element opts in
 * with class="skin-bar". The bar is WHOLE BLOCKS: block = the element's height (square), count = width / block,
 * the run is centred and the sub-block remainder keeps the element's own fill. No stretching, ever; fewer than
 * 2 blocks wide draws nothing special. Includers that never call kh_bar_skin_load() just see the skin off. */
static char g_bar_skin_id[48];
static char g_bar_skin_dir[3][400]; /* the SELECTED skin: left, middle, right - house-absolute */
static int g_bar_skin_light; /* middle tile of the selected skin is bright: labels on it go dark */

/* Average opaque luminance of a skin part's sprite.csv. Same cutoff the settings chips use (140). */
static int kh_sprite_csv_light(const char *dir) {
    char path[512], line[80];
    long sum = 0;
    int n = 0;
    FILE *f;
    if (!dir || !dir[0]) return 0;
    snprintf(path, sizeof(path), "%s/sprite.csv", dir);
    f = fopen(path, "r");
    if (!f) return 0;
    while (fgets(line, sizeof(line), f)) {
        int r, g, b, a;
        if (sscanf(line, "%d,%d,%d,%d", &r, &g, &b, &a) != 4) continue;
        if (a < 16) continue;
        sum += (r * 299 + g * 587 + b * 114) / 1000;
        n++;
    }
    fclose(f);
    return n > 0 && (sum / n) >= 140;
}

/* Label color for text that sits on the selected bar skin. NULL when the skin is off. */
static const char *kh_skin_label_hex(void) {
    if (!g_bar_skin_id[0]) return NULL;
    return g_bar_skin_light ? "#111111" : "#ffffff";
}
/* the whole catalog, so a swatch can draw ITS OWN skin (class="skin-bar skin-for-<id>") */
#define KH_SKIN_MAX 24
static struct { char id[48]; char dir[3][400]; } g_skin_cat[KH_SKIN_MAX];
static int g_n_skin_cat = 0;

static void kh_bar_skin_load(const char *house_root) {
    char want[48] = "";
    char path[1024], line[1200];
    /* GameFont (M+ 1m, the TTF RPG Maker MV ships as fonts/mplus-1m-regular.ttf) is the house default font: register it
     * with fontconfig from the settings folder, always (skin on or off). Missing file = fontconfig substitutes. */
    {
        static int font_registered = 0;
        if (!font_registered && house_root && house_root[0]) {
            snprintf(path, sizeof(path), "%s/&.widgits/taskbar-settings/fonts/mplus-1m-regular.ttf", house_root);
#ifdef _WIN32
            if (access(path, R_OK) == 0) font_registered = 1; /* Windows: skip FcConfigAppFontAddFile */
#else
            if (access(path, R_OK) == 0 && FcConfigAppFontAddFile(NULL, (const FcChar8 *)path)) font_registered = 1;
#endif
        }
    }
    g_bar_skin_id[0] = '\0';
    g_bar_skin_light = 0;
    g_bar_skin_dir[0][0] = g_bar_skin_dir[1][0] = g_bar_skin_dir[2][0] = '\0';
    g_n_skin_cat = 0;
    if (!house_root || !house_root[0]) return;
    snprintf(path, sizeof(path), "%s/#.desktop/hq_ui.pdl", house_root);
    FILE *f = fopen(path, "r");
    if (!f) return;
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "bar_skin=", 9) == 0) {
            snprintf(want, sizeof(want), "%s", line + 9);
            want[strcspn(want, "\r\n")] = '\0';
            break;
        }
    }
    fclose(f);
    snprintf(path, sizeof(path), "%s/&.widgits/taskbar-settings/bar_skins.pdl", house_root);
    f = fopen(path, "r");
    if (!f) return;
    while (g_n_skin_cat < KH_SKIN_MAX && fgets(line, sizeof(line), f)) {
        if (strncmp(line, "SKIN", 4) != 0) continue;
        char *fld[6]; int n = 0; char *p = line;
        while (n < 6) {
            fld[n++] = p;
            char *bar = strchr(p, '|');
            if (!bar) break;
            *bar = '\0'; p = bar + 1;
        }
        if (n < 6) continue;
        for (int i = 1; i < 6; i++) {
            while (*fld[i] == ' ') fld[i]++;
            size_t l = strcspn(fld[i], "\r\n");
            while (l > 0 && fld[i][l - 1] == ' ') l--;
            fld[i][l] = '\0';
        }
        snprintf(g_skin_cat[g_n_skin_cat].id, sizeof(g_skin_cat[0].id), "%s", fld[1]);
        for (int k = 0; k < 3; k++)
            snprintf(g_skin_cat[g_n_skin_cat].dir[k], sizeof(g_skin_cat[0].dir[k]), "%s/%s", house_root, fld[3 + k]);
        if (want[0] && strcmp(fld[1], want) == 0) {
            snprintf(g_bar_skin_id, sizeof(g_bar_skin_id), "%s", want);
            for (int k = 0; k < 3; k++)
                snprintf(g_bar_skin_dir[k], sizeof(g_bar_skin_dir[k]), "%s", g_skin_cat[g_n_skin_cat].dir[k]);
            g_bar_skin_light = kh_sprite_csv_light(g_bar_skin_dir[1]);
        }
        g_n_skin_cat++;
    }
    fclose(f);
}

/* Paint a run of whole blocks into any rectangle: block = height (square), n = width / block (>= 2), the run is
 * centred, the sub-block remainder keeps whatever is already painted there. Returns 1 when it painted. */
static int kh_draw_skin_rect(const char (*dirs)[400], int x, int y, int w, int h, unsigned long bg_pixel) {
    int b = h;
    if (b < 8) return 0;
    int n = w / b;
    if (n < 1) return 0;
    HqSprite *l = hq_sprite(dirs[0]);
    HqSprite *m = hq_sprite(dirs[1]);
    HqSprite *r = hq_sprite(dirs[2]);
    if (!l || !m || !r) return 0;
    int x0 = x + (w - n * b) / 2;
    double _sk0 = hqs_now_ms();
    for (int i = 0; i < n; i++)   /* n == 1: a single middle block (a narrow dock cell) */
        kh_blit_skin_tile(n == 1 ? m : (i == 0 ? l : (i == n - 1 ? r : m)), x0 + i * b, y, b, bg_pixel, 0);
    g_hqs_skin_ms += hqs_now_ms() - _sk0; g_hqs_skin_blocks += n;
    return 1;
}

/* the selected skin over a rectangle (window header strips, bars); no-op while the skin is off */
static int kh_draw_selected_skin(int x, int y, int w, int h, unsigned long bg_pixel) {
    if (!g_bar_skin_id[0]) return 0;
    return kh_draw_skin_rect((const char (*)[400])g_bar_skin_dir, x, y, w, h, bg_pixel);
}

/* true when it painted the blocks (caller still draws border + label on top). An element with
 * class="skin-for-<id>" draws that catalog skin even when the global skin is off (the picker's swatches). */
static int kh_draw_bar_skin(Elem *e, unsigned long bg_pixel) {
    if (!elem_has_class(e, "skin-bar")) return 0;
    const char (*dirs)[400] = g_bar_skin_dir;
    int own = 0;
    for (int c = 0; c < e->n_classes && !own; c++)
        if (strncmp(e->classes[c], "skin-for-", 9) == 0)
            for (int k = 0; k < g_n_skin_cat; k++)
                if (strcmp(g_skin_cat[k].id, e->classes[c] + 9) == 0) { dirs = (const char (*)[400])g_skin_cat[k].dir; own = 1; break; }
    if (!own && !g_bar_skin_id[0]) return 0;
    return kh_draw_skin_rect(dirs, e->x, e->y, e->w, e->h, bg_pixel);
}

/* Real, generic, CSS-driven single-element draw: background fill,
 * border, wraith-alpha-standard focus ring, nav-index badge
 * ("[>]1." / "[ ]1.", bracket holds ONLY the state glyph, number is a
 * separate suffix - verified against the real reference,
 * wraith_parser_alpha.c ~line 2221-2224/2283), and label text via the
 * real font/color cache above. Includes the real, documented
 * `active`-state fallback for `.tab`/`.item` tags (dashboard.css's own
 * `.tab.active`/`.data-item.active` rules are real, confirmed DEAD CSS
 * - `active` is a C struct bool, never pushed into e->classes[] as a
 * matchable string - these hardcoded fallbacks are the REAL active-
 * state colors until that's fixed for real, a separate, not-yet-done
 * follow-up). */
/* ---------- REAL, ported 2026-08-25 (live report: bookmarks' paths
 * carry real emoji dir names, e.g. this house's own folder names, and
 * rendered as tofu boxes - "open-hai has an implementation for this we
 * can steal") - verbatim port of khtpm_open_hai_render.c's own inline
 * text+emoji mixed-run renderer (that file's own header: "chtpm uses a
 * function to convert emoji to .csv first use that"). Pre-generated
 * 16x16 RGBA voxel CSVs (emoji_gen_atlas.+x + emoji_xtract.+x, same
 * house-standard pipeline khtpm_hq_render.c's own sprite tiles use, but
 * a separate lower-res registry meant for INLINE-with-text use, not
 * grid tiles) are loaded once and blitted between Xft-drawn text runs.
 * Placed in the shared draw layer (not open-hai-only) since ANY label
 * text in ANY consumer of this file can legitimately contain emoji
 * (this house's own directory names prove that, not a hypothetical) -
 * draw_elem()'s own plain-text branch below now calls draw_text_emoji()
 * instead of a bare XftDrawStringUtf8(). Zero-effect for a consumer
 * that never calls khtpm_load_emoji_tiles() (g_emoji_n stays 0,
 * build_segs() finds no matches, falls straight through to one plain
 * text run - same bytes drawn as before this port). ---------- */
#define EMOJI_TILE 16
#define EMOJI_ADV 18
typedef struct {
    unsigned int cp;
    unsigned char px[EMOJI_TILE * EMOJI_TILE * 4];
} EmojiTile;
static EmojiTile g_emoji_tiles[512];
static int g_emoji_n = 0;
static int g_px_rshift = 0, g_px_gshift = 0, g_px_bshift = 0;
static int g_emoji_tiles_loaded = 0;

static int khtpm_utf8_decode(const unsigned char *s, unsigned int *cp) {
    if (s[0] < 0x80) { *cp = s[0]; return 1; }
    if ((s[0] & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80) { *cp = ((s[0] & 0x1F) << 6) | (s[1] & 0x3F); return 2; }
    if ((s[0] & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) { *cp = ((s[0] & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F); return 3; }
    if ((s[0] & 0xF8) == 0xF0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80 && (s[3] & 0xC0) == 0x80) { *cp = ((s[0] & 0x07) << 18) | ((s[1] & 0x3F) << 12) | ((s[2] & 0x3F) << 6) | (s[3] & 0x3F); return 4; }
    *cp = 0xFFFD; return 1;
}

static int khtpm_mask_shift(unsigned long m) {
    int s = 0;
    while (m && !(m & 1UL)) { m >>= 1; s++; }
    return s;
}

/* Call once, after dpy/screen open - house_root is used to derive the
 * SAME registry path open-hai's own AUDIT_EMOJI_REL points at (a
 * house-wide asset cache, not open-hai-private data). */
static void khtpm_load_emoji_tiles(const char *house_root) {
    if (g_emoji_tiles_loaded) return;
    g_emoji_tiles_loaded = 1;
    Visual *v = DefaultVisual(dpy, screen);
    g_px_rshift = khtpm_mask_shift(v->red_mask);
    g_px_gshift = khtpm_mask_shift(v->green_mask);
    g_px_bshift = khtpm_mask_shift(v->blue_mask);
    char emoji_dir[PATH_BUF];
    snprintf(emoji_dir, sizeof(emoji_dir), "%s/&.widgits/open-hai/pieces/registry/emoji_assets", house_root);
    DIR *d = opendir(emoji_dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) && g_emoji_n < 512) {
        if (e->d_name[0] == '.') continue;
        char csv[PATH_BUF];
        snprintf(csv, sizeof(csv), "%s/%s/voxels_16.csv", emoji_dir, e->d_name);
        FILE *f = fopen(csv, "r");
        if (!f) continue;
        unsigned int cp = (unsigned int)strtoul(e->d_name, NULL, 16);
        EmojiTile *t = &g_emoji_tiles[g_emoji_n];
        memset(t, 0, sizeof(*t));
        t->cp = cp;
        char line[64];
        int npix = 0;
        while (fgets(line, sizeof(line), f) && npix < EMOJI_TILE * EMOJI_TILE) {
            if (line[0] == '#' || line[0] == '\n') continue;
            if (line[0] == 'r' && line[1] == ',') continue;
            int r, g, b, a;
            if (sscanf(line, "%d,%d,%d,%d", &r, &g, &b, &a) == 4) {
                size_t o = (size_t)npix * 4;
                t->px[o] = (unsigned char)r; t->px[o + 1] = (unsigned char)g;
                t->px[o + 2] = (unsigned char)b; t->px[o + 3] = (unsigned char)a;
                npix++;
            }
        }
        fclose(f);
        if (npix == EMOJI_TILE * EMOJI_TILE) g_emoji_n++;
    }
    closedir(d);
}

static const EmojiTile *khtpm_emoji_for_cp(unsigned int cp) {
    for (int i = 0; i < g_emoji_n; i++) if (g_emoji_tiles[i].cp == cp) return &g_emoji_tiles[i];
    return NULL;
}

static void khtpm_blit_emoji_tile(const EmojiTile *t, int x, int ytop) {
    Visual *v = DefaultVisual(dpy, screen);
    for (int yy = 0; yy < EMOJI_TILE; yy++) {
        for (int xx = 0; xx < EMOJI_TILE; xx++) {
            size_t o = ((size_t)yy * EMOJI_TILE + xx) * 4;
            if (t->px[o + 3] < 128) continue;
            unsigned long px = ((((unsigned long)t->px[o]) << g_px_rshift) & v->red_mask) |
                               ((((unsigned long)t->px[o + 1]) << g_px_gshift) & v->green_mask) |
                               ((((unsigned long)t->px[o + 2]) << g_px_bshift) & v->blue_mask);
            XSetForeground(dpy, gc, px);
            XDrawPoint(dpy, buf, gc, x + xx, ytop + yy);
        }
    }
}

typedef struct { const char *s; int len; int is_emoji; const EmojiTile *tile; } KhtpmDrawSeg;
static int khtpm_build_segs(const char *text, KhtpmDrawSeg *segs, int maxsegs) {
    int n = 0;
    const unsigned char *p = (const unsigned char *)text;
    const unsigned char *run = p;
    while (*p) {
        unsigned int cp; int clen = khtpm_utf8_decode(p, &cp);
        int zero_w = (cp == 0xFE0F || cp == 0x200D || cp == 0x200C || cp == 0x200B);
        const EmojiTile *t = zero_w ? NULL : khtpm_emoji_for_cp(cp);
        if (t || zero_w) {
            if (p > run && n < maxsegs) { segs[n].s = (const char *)run; segs[n].len = (int)(p - run); segs[n].is_emoji = 0; segs[n].tile = NULL; n++; }
            if (t && n < maxsegs) { segs[n].s = (const char *)p; segs[n].len = clen; segs[n].is_emoji = 1; segs[n].tile = t; n++; }
            p += clen; run = p;
        } else {
            p += clen;
        }
    }
    if (p > run && n < maxsegs) { segs[n].s = (const char *)run; segs[n].len = (int)(p - run); segs[n].is_emoji = 0; segs[n].tile = NULL; n++; }
    return n;
}

/* Drop-in replacement for a plain XftDrawStringUtf8() label draw -
 * same signature shape (font/color/x/baseline-y/text). */
static int g_swirl_letters = 0;   /* set while drawing an element with class swirl-letters: its letters cycle pink, purple, blue (Cursword, JB 2026-12-30) */
static void draw_text_emoji(XftFont *f, XftColor *c, int x, int y, const char *s) {
    if (!s || !*s) return;
    KhtpmDrawSeg segs[512];
    int n = khtpm_build_segs(s, segs, 512);
    int sx = x;
    int tile_top = y - 13;
    for (int i = 0; i < n; i++) {
        if (segs[i].is_emoji) {
            khtpm_blit_emoji_tile(segs[i].tile, sx, tile_top);
            sx += EMOJI_ADV;
        } else {
            if (g_swirl_letters) {
                static XftColor sw[3]; static int ready;
                int at = 0;
                if (!ready) { sw[0] = xft_color("#ff7ad9"); sw[1] = xft_color("#c58bff"); sw[2] = xft_color("#6ab7ff"); ready = 1; }
                int px = sx;
                for (int b = 0; b < segs[i].len; ) {
                    int n = 1; while (b + n < segs[i].len && ((unsigned char)segs[i].s[b + n] & 0xC0) == 0x80) n++;   /* one whole UTF-8 letter */
                    const FcChar8 *ch = (const FcChar8 *)(segs[i].s + b);
                    XGlyphInfo g; XftTextExtentsUtf8(dpy, f, ch, n, &g);
                    if (*ch != ' ') XftDrawStringUtf8(xftdraw_buf, &sw[at++ % 3], f, px, y, ch, n);
                    px += g.xOff; b += n;
                }
            } else
            XftDrawStringUtf8(xftdraw_buf, c, f, sx, y, (const FcChar8 *)segs[i].s, segs[i].len);
            XGlyphInfo gi;
            XftTextExtentsUtf8(dpy, f, (const FcChar8 *)segs[i].s, segs[i].len, &gi);
            sx += gi.xOff;
        }
    }
}

/* REMOVED 2026-09-04 (RENDERER-MODULARITY-AND-PERF-AUDIT.md-adjacent
 * finding - live report: "nav numbers get blacked out... this also
 * happens in tb and other windows"). badge_contrast_color()/badge_
 * focus_color() used to live here, picking a color by the ELEMENT'S
 * OWN background luminance (dark text for a light element bg). That
 * made sense in 2026-08-25 when they were written - at the time, a
 * badge could be drawn directly on an element's own bg with no
 * backing chip. Some time after that, drawing a fixed dark #141414
 * backing chip behind EVERY badge (sprite tiles, swatch tiles, and -
 * unconditionally, no gate at all - every other element via this same
 * function's own general branch) became universal, but nobody removed
 * the now-obsolete contrast-vs-own-bg logic when that happened - so
 * any element anywhere in the house with a light/bright own bg-color
 * (a themed dock cell, a light row, a bright swatch) got a DARK badge
 * color chosen to contrast against ITS OWN bg, rendered on the
 * ALWAYS-dark chip instead, and read as invisible. Confirmed by direct
 * grep this was their only 2 call sites, both replaced with the same
 * fixed colors every other case already used correctly - see the
 * badge-color block below. */

/* Generic XML/HTML entity decode for on-screen labels. chtpm attribute
 * values must stay escaped in the file (`&amp;` `&gt;` for well-formed
 * tags). apply_attr() already decodes label= at parse; this runs in the
 * shared draw path so a raw leftover `&amp;`/`&gt;` never paints as the
 * escape sequence. No-op if the string is already decoded. Not
 * network-specific. */
static void khtpm_decode_label_entities(char *s) {
    char *r = s, *w = s;
    while (*r) {
        if (*r == '&') {
            if (strncmp(r, "&quot;", 6) == 0) { *w++ = '"'; r += 6; continue; }
            if (strncmp(r, "&apos;", 6) == 0) { *w++ = '\''; r += 6; continue; }
            if (strncmp(r, "&nbsp;", 6) == 0) { *w++ = ' '; r += 6; continue; }
            if (strncmp(r, "&gt;", 4) == 0) { *w++ = '>'; r += 4; continue; }
            if (strncmp(r, "&lt;", 4) == 0) { *w++ = '<'; r += 4; continue; }
            if (strncmp(r, "&amp;", 5) == 0) { *w++ = '&'; r += 5; continue; }
            if (r[1] == '#') {
                const char *q = r + 2;
                int hex = 0;
                if (*q == 'x' || *q == 'X') { hex = 1; q++; }
                if (*q) {
                    char *end = NULL;
                    unsigned long cp = strtoul(q, &end, hex ? 16 : 10);
                    if (end && end > q && *end == ';') {
                        if (cp == 39 || cp == 8216 || cp == 8217) *w++ = '\'';
                        else if (cp == 34 || cp == 8220 || cp == 8221) *w++ = '"';
                        else if (cp == 160) *w++ = ' ';
                        else if (cp >= 32 && cp < 128) *w++ = (char)cp;
                        r = end + 1;
                        continue;
                    }
                }
            }
        }
        *w++ = *r++;
    }
    *w = '\0';
}

/* REAL, NEW 2026-09-03 (direct live report: co-lab-hai's own agent
 * messages, often long, drew with the plain single-line "..." clip
 * instead of wrapping like chat-hai's own rows appear to - root cause
 * found by reading this file directly: the real word-wrap path a few
 * lines down was gated to `tag=="cli_io"` specifically (2026-09-01's
 * own "build word-wrap into the generic cli_io FIRST" - a real,
 * deliberate first slice, not a permanent restriction). A plain
 * <text> row in a scrolllist is always exactly one ROW_H tall by
 * default (scroll_row_span()'s own real default, khtpm_core_render.c),
 * so it never had the height headroom the wrap path already checks
 * for even once the tag restriction is lifted - see that function's
 * own 2026-09-03 fix for the layout-side half of this.
 *
 * This helper counts how many real wrapped lines a label needs at a
 * given available width - same greedy word-wrap algorithm draw_elem()
 * itself uses below, factored out so the LAYOUT side (scroll_row_span())
 * can ask "how tall a box does this text really need" before draw_elem()
 * ever runs, without duplicating the wrap logic or re-deriving it by
 * guesswork. Real, generic, not co-lab-hai-specific - any future
 * scrolllist consumer with long text gets this for free. */
static int wrap_line_bounds(XftFont *font, const char *text, int avail_w,
                            int (*cuts)[2], int maxlines) {
    /* INLINE SPANS step 6 (wrapping): the greedy wrap stepping, factored
     * so the line COUNT (layout, via wrap_line_count below) and the line
     * BOUNDS (wrapped span draw, below) cannot drift apart - one loop,
     * two views. cuts[] gets [start,end) byte offsets per line (end
     * exclusive; the consumed break space never starts the next line,
     * exactly the plain convention). maxlines caps STORAGE; extra lines
     * still COUNT, the caller clips to its own box. Stepping copied
     * verbatim from the original wrap_line_count loop. */
    int n = 0;
    const char *p = text;
    if (!font || !text || !text[0] || avail_w <= 0) return 1;
    while (*p) {
        int i = 0, last_good_space = -1;
        for (;;) {
            char c = p[i];
            if (c == '\0') break;
            if (c == ' ') last_good_space = i;
            XGlyphInfo lw;
            XftTextExtentsUtf8(dpy, font, (const FcChar8 *)p, i + 1, &lw);
            if (lw.width > avail_w) break;
            i++;
        }
        int cut = i;
        int has_more_after = (p[i] != '\0');
        if (has_more_after && last_good_space >= 0) cut = last_good_space;
        if (cut == 0 && p[i] != '\0') cut = 1;
        if (cuts && n < maxlines) {
            cuts[n][0] = (int)(p - text);
            cuts[n][1] = (int)(p - text) + cut;
        }
        n++;
        p += cut;
        while (*p == ' ') p++;
    }
    return n < 1 ? 1 : n;
}

/* the font and width the armed, wrapped typing line was last drawn with: Up/Down walk the same rows (2026-12-30) */
static XftFont *g_cliw_font = NULL;
static int g_cliw_avail = 0;
static int wrap_line_count(XftFont *font, const char *text, int avail_w) {
    return wrap_line_bounds(font, text, avail_w, NULL, 0);
}

/* <canvas sprite="<raw-RGBA-path>"/> - a live pixel framebuffer element.
 * Reads dims from "<path>.receipt.txt" (overlay_w= / overlay_h=), reads
 * the raw BGRA/RGBA bytes, and XPutImage-s them at native size clipped
 * to the element rect. XImage + read buffer cached per (path,w,h). The
 * board-viewer 2D/3D view for piececraft-hq is the first consumer; some
 * other process keeps the .raw fresh (this only ever reads it). */
/* A canvas with nothing to show yet (no engine session, or its first frame not written): a "loading" panel in the 3D sky colour, so the first real frame replaces it without a black flash
 * (owner 2026-10-21: "whats the black screen when it first starts up, looks bad"). Was a flat #101014 fill. */
static void kh_draw_canvas_loading(Elem *e) {
    XSetForeground(dpy, gc, alloc_pixel("#84aeca"));
    XFillRectangle(dpy, buf, gc, e->x, e->y, (unsigned)e->w, (unsigned)e->h);
    static const char msg[] = "loading...";
    XSetForeground(dpy, gc, alloc_pixel("#1c2733"));
    XDrawString(dpy, buf, gc, e->x + e->w / 2 - 30, e->y + e->h / 2, msg, (int)(sizeof msg - 1));
}
/* Generic (2026-12-26): <window canvas_shape="alpha"> makes the canvas's alpha channel cut the WINDOW SHAPE, so transparent canvas pixels show
 * the desktop behind. The decoder below keeps a 1-bit mask of the last decoded frame; khtpm_core_render's window_rounding() turns it into a region. */
static int g_cv_shape_on = 0;
static unsigned char *g_cv_mask = NULL;
static int g_cv_w = 0, g_cv_h = 0, g_cv_x = 0, g_cv_y = 0;
static unsigned long g_cv_gen = 0;
static void kh_draw_canvas(Elem *e) {
    static char  c_path[512];
    static int   c_w, c_h;
    static XImage *c_img;
    static unsigned char *c_buf;
    /* CPU safety (hq-cpu-safety.md): the decoded frame is reused while the file is unchanged. A repaint caused by anything else (a label, a bar) used to re-read the whole raw file and convert
     * every pixel through XPutPixel (about 25 ms for 660x430) before blitting the same picture. Identity = inode + size + mtime (the producers replace the file by rename). */
    static unsigned long c_gen = 0;      /* bumped on every decoded frame: the scaled copy below is rebuilt only when this or the target size changes */
    static int c_valid = 0; static unsigned long c_ino = 0; static long c_size = -1, c_mt_s = 0, c_mt_ns = 0;
    const char *spr = e->sprite;
    {
        const char *cr = kh_get_var("canvas_raw");
        if (cr && cr[0]) spr = cr;
    }
    if (!spr[0]) {
        kh_draw_canvas_loading(e);
        return;
    }
    /* the board-viewer convention is <base>.raw next to <base>.receipt.txt
     * (sibling, NOT <base>.raw.receipt.txt) - strip a trailing ".raw"
     * before appending, falling back to the naive append for any other
     * producer that really does use "<path>.receipt.txt". */
    char rc[512];
    { const char *dot = strrchr(spr, '.');
      if (dot && strcmp(dot, ".raw") == 0)
          snprintf(rc, sizeof(rc), "%.*s.receipt.txt", (int)(dot - spr), spr);
      else
          snprintf(rc, sizeof(rc), "%s.receipt.txt", spr);
    }
    int w = 0, h = 0;
    FILE *rf = fopen(rc, "r");
    if (rf) {
        char l[128];
        while (fgets(l, sizeof(l), rf)) {
            /* bv_render_3d overlay receipt uses overlay_w/h;
             * chtpm_rgb_render's composited rgb_frame.receipt.txt uses
             * frame_w/h (pchq-vs-muta.md B1 - the <canvas> now blits the
             * composited frame so 2D mode isn't blank). */
            if (!strncmp(l, "overlay_w=", 10)) w = atoi(l + 10);
            else if (!strncmp(l, "overlay_h=", 10)) h = atoi(l + 10);
            else if (!w && !strncmp(l, "frame_w=", 8)) w = atoi(l + 8);
            else if (!h && !strncmp(l, "frame_h=", 8)) h = atoi(l + 8);
        }
        fclose(rf);
    }
    /* REAL FIX 2026-09-04, live report ("render for pc-hq is sometimes
     * blanking, maybe every 10 seconds - the old one didn't do this") -
     * the receipt/raw pair is written by a SEPARATE producer process
     * (bv_render_3d.c) with no atomicity guarantee visible from this
     * side; a read landing mid-write can see w/h==0 for one tick, or
     * (below) a short/partial .raw read. This used to unconditionally
     * XFillRectangle a dark background FIRST, every call, then only
     * overpaint it with the real frame if that tick's read succeeded -
     * so a single bad tick (out of ~30/sec) blanked the canvas for one
     * visible frame, repeating however often the producer's own write
     * cycle collides with our read. Real fix: only fill-and-clear when
     * there is no previous good frame cached yet (c_img == NULL, i.e.
     * genuinely nothing to show); once a real frame has been decoded
     * once, a bad tick simply leaves the LAST good frame's XImage
     * on screen (below) instead of blanking - no visible flicker, same
     * spirit as the old implementation apparently already had. */
    if (w <= 0 || h <= 0) {
        /* bad receipt tick (read landed mid-write -> w/h==0). redraw()
         * has already cleared the window buffer, so returning here
         * leaves the canvas box grey - re-blit the LAST good frame
         * instead (fall through with its cached size). Only fill when
         * there's genuinely nothing cached yet. */
        if (c_img && c_w > 0 && c_h > 0) {
            w = c_w; h = c_h;
        } else {
            kh_draw_canvas_loading(e);
            return;
        }
    }
    if (strcmp(c_path, spr) != 0 || c_w != w || c_h != h || !c_img) {
        snprintf(c_path, sizeof(c_path), "%s", spr);
        c_w = w; c_h = h;
        free(c_buf); c_buf = (unsigned char *)malloc((size_t)w * h * 4); c_valid = 0;
        if (c_img) { XDestroyImage(c_img); c_img = NULL; }
        char *data = (char *)malloc((size_t)w * h * 4);
        c_img = data ? XCreateImage(dpy, DefaultVisual(dpy, screen),
                                    (unsigned)DefaultDepth(dpy, screen), ZPixmap, 0,
                                    data, (unsigned)w, (unsigned)h, 32, 0)
                     : NULL;
    }
    if (!c_img || !c_buf) return;
    struct stat c_st; int c_same = (c_valid && stat(spr, &c_st) == 0 && (unsigned long)c_st.st_ino == c_ino && (long)c_st.st_size == c_size &&
                                    (long)c_st.st_mtim.tv_sec == c_mt_s && (long)c_st.st_mtim.tv_nsec == c_mt_ns);
    if (!c_same) {
    FILE *of = fopen(spr, "rb");
    if (of) {
        size_t need = (size_t)w * h * 4, got = fread(c_buf, 1, need, of);
        fclose(of);
        if (got == need) {
            c_gen++;
            const unsigned int one = 1; int little = *(const unsigned char *)&one == 1;
            if (little && c_img->bits_per_pixel == 32 && c_img->byte_order == LSBFirst && c_img->red_mask == 0xff0000UL && c_img->green_mask == 0xff00UL && c_img->blue_mask == 0xffUL) {
                for (int y = 0; y < h; y++) {          /* direct 32-bit stores: the same 0xRRGGBB value XPutPixel would store, without a call per pixel */
                    unsigned int *dst = (unsigned int *)(c_img->data + (size_t)y * (size_t)c_img->bytes_per_line);
                    const unsigned char *s = c_buf + (size_t)y * w * 4;
                    for (int x = 0; x < w; x++, s += 4) dst[x] = ((unsigned int)s[0] << 16) | ((unsigned int)s[1] << 8) | (unsigned int)s[2];
                }
            } else {
                for (int y = 0; y < h; y++)
                    for (int x = 0; x < w; x++) {
                        size_t o = ((size_t)y * w + x) * 4;
                        unsigned long px = ((unsigned long)c_buf[o]   << 16) |
                                           ((unsigned long)c_buf[o+1] <<  8) |
                                            (unsigned long)c_buf[o+2];
                        XPutPixel(c_img, x, y, px);
                    }
            }
            if (stat(spr, &c_st) == 0) { c_valid = 1; c_ino = (unsigned long)c_st.st_ino; c_size = (long)c_st.st_size; c_mt_s = (long)c_st.st_mtim.tv_sec; c_mt_ns = (long)c_st.st_mtim.tv_nsec; } else c_valid = 0;
        }
    }
    }
    /* A frame the exact size of its canvas box blits 1:1 (bv_render_2d).
     * A smaller frame (bv_render_3d's fixed 640x480) is CENTRED, never
     * up-scaled - direct instruction 2026-09-09: "don't resize voxels
     * on screen, camera should be wider". A larger frame is cropped. */
    g_cv_x = e->x; g_cv_y = e->y;
    if (w == e->w && h == e->h) {
        XPutImage(dpy, buf, gc, c_img, 0, 0, e->x, e->y, (unsigned)w, (unsigned)h);
    } else {
        /* Cover the canvas, preserving the frame's aspect ratio and cropping the excess. */
        int sw = e->w, sh = (int)(((long)h * e->w + w - 1) / w);
        if (sh < e->h) { sh = e->h; sw = (int)(((long)w * e->h + h - 1) / h); }
        if (sw < 1) sw = 1; if (sh < 1) sh = 1;
        static XImage *s_img; static int s_w, s_h; static unsigned long s_gen;
        if (!s_img || s_w != sw || s_h != sh || s_gen != c_gen) {
            if (!s_img || s_w != sw || s_h != sh) {
                if (s_img) { XDestroyImage(s_img); s_img = NULL; }
                char *sd = (char *)malloc((size_t)sw * sh * 4);
                s_img = sd ? XCreateImage(dpy, DefaultVisual(dpy, screen), (unsigned)DefaultDepth(dpy, screen), ZPixmap, 0, sd, (unsigned)sw, (unsigned)sh, 32, 0) : NULL;
                s_w = sw; s_h = sh;
            }
            if (s_img) {
                const unsigned int one = 1; int fast = *(const unsigned char *)&one == 1 && s_img->bits_per_pixel == 32 && s_img->byte_order == LSBFirst && s_img->red_mask == 0xff0000UL && s_img->green_mask == 0xff00UL && s_img->blue_mask == 0xffUL;
                for (int y = 0; y < sh; y++) {
                    const unsigned char *srow = c_buf + (size_t)((long)y * h / sh) * w * 4;
                    unsigned int *dst = (unsigned int *)(s_img->data + (size_t)y * (size_t)s_img->bytes_per_line);
                    for (int x = 0; x < sw; x++) { const unsigned char *s = srow + (size_t)((long)x * w / sw) * 4; unsigned int px = ((unsigned int)s[0] << 16) | ((unsigned int)s[1] << 8) | (unsigned int)s[2]; if (fast) dst[x] = px; else XPutPixel(s_img, x, y, px); }
                }
                s_gen = c_gen;
            }
        }
        XSetForeground(dpy, gc, alloc_pixel("#0c0c0c"));
        XFillRectangle(dpy, buf, gc, e->x, e->y, (unsigned)e->w, (unsigned)e->h);
        if (s_img) XPutImage(dpy, buf, gc, s_img, (sw - e->w) / 2, (sh - e->h) / 2,
                             e->x, e->y, (unsigned)e->w, (unsigned)e->h);
    }

    /* canvas_shape="alpha": build the 1-bit mask in DISPLAY space (what was actually blitted: 1:1, or the cover-scaled + centre-cropped copy),
     * so transparent canvas pixels line up with the picture whatever the canvas box size is. Rebuilt only when the frame or box changes. */
    if (g_cv_shape_on && c_buf && w > 0 && h > 0 && e->w > 0 && e->h > 0) {
        static unsigned long m_gen, m_genval; static int m_w, m_h, m_cw, m_ch;
        if (m_gen != c_gen || m_w != e->w || m_h != e->h || m_cw != w || m_ch != h || !g_cv_mask) {
            int sw = w, sh = h;
            if (!(w == e->w && h == e->h)) { sw = e->w; sh = (int)(((long)h * e->w + w - 1) / w); if (sh < e->h) { sh = e->h; sw = (int)(((long)w * e->h + h - 1) / h); } if (sw < 1) sw = 1; if (sh < 1) sh = 1; }
            int ox = (sw - e->w) / 2, oy = (sh - e->h) / 2;
            g_cv_mask = (unsigned char *)realloc(g_cv_mask, (size_t)e->w * e->h);
            if (g_cv_mask) {
                for (int dy = 0; dy < e->h; dy++) { long sy = (long)(dy + oy) * h / sh; if (sy >= h) sy = h - 1;
                    for (int dx = 0; dx < e->w; dx++) { long sx = (long)(dx + ox) * w / sw; if (sx >= w) sx = w - 1; g_cv_mask[(size_t)dy * e->w + dx] = c_buf[((size_t)sy * w + sx) * 4 + 3] >= 128; } }
                g_cv_w = e->w; g_cv_h = e->h; m_genval = c_gen + 1 + (unsigned long)e->w * 7 + (unsigned long)e->h * 13; m_gen = c_gen; m_w = e->w; m_h = e->h; m_cw = w; m_ch = h;
            }
        }
        if (g_cv_mask) g_cv_gen = m_genval;   /* every draw, not only on rebuild: redraw_body zeroes it per frame */
    }
}

/* REAL, NEW 2026-09-05 (mouse drag-select for cli_io/text_area) -
 * factored out of draw_elem()'s own inline nav-badge-width computation
 * (kept as a real, small, deliberate duplicate against draw_elem()'s
 * own copy rather than a bigger refactor, since draw_elem() needs the
 * font handle again later for the actual badge draw). Used by
 * kh_input_offset_at_click() (khtpm_core_render.c) to know where past
 * the nav badge a click's real text-relative x actually starts.
 *
 * REAL, RESTORED 2026-09-14 - this function (and kh_text_offset_at_x
 * below) were silently dropped from this file during a concurrent-
 * agent commit collision (c9b0b7ff, "network bar V4") that overwrote
 * this file from a copy predating this feature - reapplied verbatim
 * from the original commit (13aba0a1) on top of that commit's own
 * real <bar> draw work, not reverting it. */
static int kh_elem_badge_label_x(Elem *e) {
    int pad = e->style.has_padding ? e->style.padding : 4;
    int label_x = e->x + pad;
    int badge_label_x = label_x;
    if (e->nav_index > 0 || elem_has_class(e, "nav-zero")) {
        char prefix[8];
        int is_scope = (g_dbhq_active_scope_root && e == g_dbhq_active_scope_root) ||
                       (g_default_input_elem && e->id[0] && strcmp(e->id, g_default_input_elem->id) == 0) ||
                       (g_default_active_scope_id[0] && e->id[0] &&
                        strcmp(e->id, g_default_active_scope_id) == 0) ||
                       (g_default_scope_confine && g_default_active_tab_id[0] && e->id[0] &&
                        strcmp(e->id, g_default_active_tab_id) == 0) ||
                       (g_interact_relay_on && e->relay[0]) ||
                       elem_has_class(e, "nav-selected");      /* a row the app marks as the selected one (the cast bar's selected character): "^" like the armed In: tab */
        elem_cursor_prefix(e, e->nav_index > 0 ? g_focus_nav : ((g_focus_zero && g_focus_nav == 0) ? 0 : -1), is_scope, prefix, sizeof(prefix));
        char nav_badge[16];
        snprintf(nav_badge, sizeof(nav_badge), "%s%d.", prefix, e->nav_index + g_nav_display_base);
        static char badge_cached_spec2[48] = "";
        static XftFont *badge_cached_font2 = NULL;
        char numspec[48];
        snprintf(numspec, sizeof(numspec), "DejaVu Sans Mono:pixelsize=%d", scaled(9));
        XftFont *nav_badge_font;
        if (badge_cached_font2 && strcmp(badge_cached_spec2, numspec) == 0) {
            nav_badge_font = badge_cached_font2;
        } else {
            if (badge_cached_font2) XftFontClose(dpy, badge_cached_font2);
            nav_badge_font = XftFontOpenName(dpy, screen, numspec);
            if (!nav_badge_font) { snprintf(numspec, sizeof(numspec), "DejaVu Sans:pixelsize=%d", scaled(9)); nav_badge_font = XftFontOpenName(dpy, screen, numspec); }
            badge_cached_font2 = nav_badge_font;
            snprintf(badge_cached_spec2, sizeof(badge_cached_spec2), "%s", numspec);
        }
        if (nav_badge_font) {
            XGlyphInfo nav_badge_ext;
            XftTextExtentsUtf8(dpy, nav_badge_font, (const FcChar8 *)nav_badge, (int)strlen(nav_badge), &nav_badge_ext);
            badge_label_x = label_x + nav_badge_ext.width + 5;
        }
    }
    return badge_label_x;
}

/* REAL, NEW 2026-09-14 - same investigation as kh_elem_badge_label_x()
 * above: the byte offset into a UTF-8 string whose glyph boundary is
 * closest to target_x pixels in - a linear XftTextExtentsUtf8 scan,
 * real but O(n) per call (n = string length), acceptable for a single
 * click/drag-motion event, not a per-frame hot path. */
static int kh_text_offset_at_x(XftFont *f, const char *text, int target_x) {
    if (!f || !text) return 0;
    if (target_x <= 0) return 0;
    int len = (int)strlen(text);
    XGlyphInfo ext;
    XftTextExtentsUtf8(dpy, f, (const FcChar8 *)text, len, &ext);
    if (target_x >= ext.width) return len;
    int best = 0, best_d = target_x;
    for (int i = 0; i <= len; i++) {
        XGlyphInfo e2;
        XftTextExtentsUtf8(dpy, f, (const FcChar8 *)text, i, &e2);
        int d = target_x - (int)e2.width; if (d < 0) d = -d;
        if (d <= best_d) { best_d = d; best = i; }
    }
    return best;
}

/* Theme classes (owner 2026-10-06: the in-game menus/hotbar must take the livedesk theme, not hard-coded greys; a css
 * rule cannot name a theme colour). class "theme" = the theme background, "theme-2" = 14% lighter (rows),
 * "theme-3" = 28% lighter (title bars, chrome buttons); text = the theme foreground (dark on a light theme, as the dock
 * does), border = 45% lighter. Applied at draw, so it is idempotent and follows a live theme change. */
static void kh_theme_shade(const char *hex, int pct, char *out, size_t n) {
    unsigned r = 0x1c, g = 0x1c, b = 0x1c;
    if (hex && hex[0] == '#' && strlen(hex) >= 7) sscanf(hex + 1, "%2x%2x%2x", &r, &g, &b);
    r += (255 - r) * pct / 100; g += (255 - g) * pct / 100; b += (255 - b) * pct / 100;
    snprintf(out, n, "#%02x%02x%02x", r, g, b);
}
static void kh_theme_classes(Elem *e) {
    int lv = elem_has_class(e, "theme-3") ? 28 : elem_has_class(e, "theme-2") ? 14 : elem_has_class(e, "theme") ? 0 : -1;
    if (lv < 0) return;
    kh_theme_shade(g_theme_bg, lv, e->style.bg_color, sizeof(e->style.bg_color));
    e->style.has_bg_color = 1;
    snprintf(e->style.fg_color, sizeof(e->style.fg_color), "%s", kh_hex_luma(g_theme_bg) > 140 ? "#1c1c1c" : g_theme_fg);
    e->style.has_fg_color = 1;
    kh_theme_shade(g_theme_bg, 45, e->style.border_color, sizeof(e->style.border_color));
    e->style.has_border_color = 1;
}

/* INLINE SPANS step 4 (2026-10-09): one shared segment walker for the
 * draw branch (draw_elem, below) AND click hit-testing
 * (seg_hit_action, below; called from popup_handle_click() in
 * khtpm_core_render.c - this file is text-included there, same TU).
 *
 * Encoding (see Elem.segments' own field comment): kind \x1F text \x1F
 * url [\x1F action] per segment, segments joined by \x1E. The action
 * field is optional: 3-field segments (old payloads, text-only rows)
 * parse with act == "". A segment of any other shape makes the WHOLE
 * payload unusable (return -1: caller falls back to the plain label
 * path) - skipping one segment would shift every later span off its
 * text, which is worse than no tint at all.
 *
 * Each text is measured with the SAME XftTextExtentsUtf8 xOff advance
 * the draw loop always used, so runs[] screen ranges are exactly where
 * the glyphs land. Zero-width (empty-text) segments produce no run.
 * Pointers aim INTO e->segments: valid for synchronous use (draw now,
 * copy-out for dispatch). Actions longer than 1023 bytes arrive as ""
 * (tinted but unclickable) - the projector bakes ~150 bytes; anything
 * longer is hostile, not real. */
typedef struct {
    int x0, x1;          /* screen pixels, x1 exclusive */
    int is_link;
    const char *text;    /* into e->segments, NOT NUL-terminated */
    size_t tlen;         /* capped to 1023, matching the draw buffer */
    const char *act;     /* into e->segments, "" when absent */
    size_t actlen;
} SegRun;
/* cached white, one X round-trip ever: the keyboard cursor's underline,
 * shared by the single-line and wrapped span draw loops. Same convention
 * as the badge font caches. */
static unsigned long seg_focus_px = 0;
static int seg_measure_runs(Elem *e, XftFont *font, int x0, SegRun *runs, int maxruns) {
    const char *sp = e->segments;
    int n = 0;
    if (!sp || !*sp || !font || !runs || maxruns <= 0) return -1;
    while (*sp) {
        const char *seg_end = strchr(sp, '\x1e');
        size_t seg_len = seg_end ? (size_t)(seg_end - sp) : strlen(sp);
        const char *f1 = (const char *)memchr(sp, '\x1f', seg_len);
        const char *f2 = f1 ? (const char *)memchr(f1 + 1, '\x1f',
                              seg_len - (size_t)(f1 + 1 - sp)) : NULL;
        const char *f3 = f2 ? (const char *)memchr(f2 + 1, '\x1f',
                              seg_len - (size_t)(f2 + 1 - sp)) : NULL;
        if (!f1 || !f2) return -1;
        /* field order: kind is the FIRST field (sp..f1), visible text
         * the second (f1+1..f2), url the third (f2+1..f3-or-end),
         * action the optional fourth (f3+1..end). */
        size_t klen = (size_t)(f1 - sp);
        int is_link;
        if (klen == 4 && strncmp(sp, "link", 4) == 0) is_link = 1;
        else if (klen == 4 && strncmp(sp, "text", 4) == 0) is_link = 0;
        else return -1;
        size_t tlen = (size_t)(f2 - (f1 + 1));
        const char *uend = f3 ? f3 : (seg_end ? seg_end : sp + seg_len);
        const char *aend = seg_end ? seg_end : sp + seg_len;
        const char *act = f3 ? f3 + 1 : "";
        size_t actlen = f3 ? (size_t)(aend - (f3 + 1)) : 0;
        (void)uend;
        if (tlen > 1023) tlen = 1023;
        if (actlen > 1023) { act = ""; actlen = 0; }
        if (tlen > 0) {
            XGlyphInfo sx_ext;
            XftTextExtentsUtf8(dpy, font, (const FcChar8 *)(f1 + 1), (int)tlen, &sx_ext);
            if (n >= maxruns) return -1;
            runs[n].x0 = x0;
            runs[n].x1 = x0 + sx_ext.xOff;
            runs[n].is_link = is_link;
            runs[n].text = f1 + 1;
            runs[n].tlen = tlen;
            runs[n].act = act;
            runs[n].actlen = actlen;
            n++;
            x0 += sx_ext.xOff;
        }
        if (!seg_end) break;
        sp = seg_end + 1;
    }
    return n;
}

/* INLINE SPANS step 4: click resolution for a segments row. Recomputes
 * the draw branch's own fit gate (full-label extents vs avail_w) with
 * the SAME inputs - when draw fell back to plain (overlong row), the
 * on-screen text sits at the plain path's positions, so segment
 * geometry MUST NOT apply. Start-x comes from kh_elem_badge_label_x(),
 * the same helper the cli_io click-offset path already trusts, not a
 * second copy of the badge math. Returns 1 with the link segment's
 * action copied out when px lands inside one, else 0 (caller falls
 * through to row-level behavior). */
static int seg_fitting_runs(Elem *e, XftFont **font_out, SegRun *runs, int maxruns) {
    /* one gate implementation shared by click (below), keyboard cursor
     * and Enter (step 5, further below): run count, or -1 when span
     * geometry must not apply. */
    XftFont *font;
    int pad, x0, avail_w;
    XGlyphInfo extents;
    /* draw's own gate measures shown_label (entity-decoded copy), not
     * the raw label - mirror it exactly (same function, same buffer
     * size) or a label carrying "&" disagrees about the fit. Click/keys
     * only, never the per-frame draw path (which measures inline). */
    char shown[2048];
    if (!e || !e->segments[0] || e->sprite[0]) return -1;
    /* sprite gate: draw's own segments branch requires !drew_sprite
     * (the start-x helper has no sprite branch) - a row carrying both
     * falls back to the sprite path on screen, so span geometry must
     * not apply to clicks or keys either. */
    font = font_for(&e->style);
    if (!font) return -1;
    snprintf(shown, sizeof(shown), "%s", e->label);
    khtpm_decode_label_entities(shown);
    x0 = kh_elem_badge_label_x(e);
    pad = e->style.has_padding ? e->style.padding : 4;
    avail_w = e->w > 0 ? (e->x + e->w) - x0 - pad : -1;
    XftTextExtentsUtf8(dpy, font, (const FcChar8 *)shown, (int)strlen(shown), &extents);
    if (!(avail_w > 0 && extents.width <= avail_w)) return -1;
    if (font_out) *font_out = font;
    return seg_measure_runs(e, font, x0, runs, maxruns);
}

/* step 8: index-carrying twin is defined right below - declared here so
 * the thin wrapper below it can stay a one-liner. */
static int seg_hit_action_idx(Elem *e, int px, int *seg_idx_out,
                              char *actout, size_t actsz);

static int seg_hit_action(Elem *e, int px, char *actout, size_t actsz) {
    return seg_hit_action_idx(e, px, NULL, actout, actsz);
}

/* step 8: same with the actionable-run index out (NULL-tolerant, so
 * the click path is untouched). */
static int seg_hit_action_idx(Elem *e, int px, int *seg_idx_out,
                              char *actout, size_t actsz) {
    SegRun runs[64];
    int nrun, ri, nact = 0;
    if (!actout || actsz == 0) return 0;
    nrun = seg_fitting_runs(e, NULL, runs, 64);
    if (nrun < 0) return 0;
    for (ri = 0; ri < nrun; ri++) {
        size_t n;
        if (!runs[ri].is_link || runs[ri].actlen == 0) continue;
        if (px >= runs[ri].x0 && px < runs[ri].x1) {
            if (seg_idx_out) *seg_idx_out = nact;
            n = runs[ri].actlen;
            if (n >= actsz) n = actsz - 1;
            memcpy(actout, runs[ri].act, n);
            actout[n] = '\0';
            return 1;
        }
        nact++;
    }
    return 0;
}

/* INLINE SPANS step 5 (keyboard nav): segment cursor state. One cursor
 * per window (a window shows one focused row at a time, so one cursor
 * is exact, not a shortcut): g_seg_idx indexes the focused row's
 * ACTIONABLE link runs (link kind AND carrying an action - text spans
 * are never stops). Lazy invalidation - valid only while nav, index
 * AND element id all still match, so a row step, click elsewhere, or
 * reorder clears it with zero hooks into kh_nav_step, the click path,
 * or the layout passes (reparse_chtpm_if_changed() clears it outright
 * on rebuild - the state lives in khtpm_render_core.c for exactly that
 * reason, before draw_core's text-include). Up/Down leave the row
 * (cursor dies by mismatch); Left/Right walk spans; Enter dispatches
 * the cursor's span; Esc drops back to row-level. Relay
 * arrows/digits/Enter reach all of it unmodified (codes 200-203/13). */
static int seg_cursor_on(const Elem *e) {
    return e && g_seg_idx >= 0 && g_seg_nav == e->nav_index &&
           e->nav_index > 0 && e->id[0] && strcmp(g_seg_id, e->id) == 0;
}
/* INLINE SPANS step 10: an active SELECTION is a non-collapsed anchor
 * on the cursor's own row (anchor == cursor draws nothing and copies
 * the whole label, exactly like no anchor). Validity rides the cursor
 * triple, so no second identity to invalidate anywhere. */
static int seg_anchor_on(const Elem *e) {
    return seg_cursor_on(e) && g_seg_anchor >= 0 && g_seg_anchor != g_seg_idx;
}

/* ================= FIND IN PAGE (2026-10-12) =================
 *
 * Generic across every window (same contract as the span/hover state
 * above it): Ctrl+F arms a query, Enter steps to the next match,
 * Escape clears. Deliberately NOT an app feature - it searches
 * whatever rows the window already has.
 *
 * WHY IT LIVES HERE AND NOT IN THE MANAGER: a match is a property of
 * the RENDERED ROW, and this TU already owns "which row is focused" and
 * "how a row's text is measured". Doing it here means the highlight
 * lands under the exact glyph run the user can see, with no frame-
 * protocol field and nothing for the state files to carry.
 *
 * Case-insensitive substring match on the row's own label. Honest
 * about what it is NOT: no regex, no whole-word mode, and no match
 * inside a rich row's LINK RUNS beyond its label text - a query for a
 * domain does not match a row whose visible text is the link label. */
static int kh_find_active(void) { return g_find_mode; }
static int kh_find_label_match(const char *label, int *lo, int *hi) {
    if (!g_find_query[0] || !label || !label[0]) return 0;
    size_t ql = strlen(g_find_query);
    if (ql == 0) return 0;
    for (size_t i = 0; label[i]; i++) {
        size_t k = 0;
        while (k < ql && label[i + k]) {
            int a = tolower((unsigned char)label[i + k]);
            int b = tolower((unsigned char)g_find_query[k]);
            if (a != b) break;
            k++;
        }
        if (k == ql) { if (lo) *lo = (int)i; if (hi) *hi = (int)(i + ql); return 1; }
    }
    return 0;
}
static int kh_find_row_is_match(const Elem *e) {
    return e && kh_find_active() && g_find_query[0] && kh_find_label_match(e->label, NULL, NULL);
}
int kh_find_is_armed(void) { return kh_find_active(); }

/* ROW-RUN SELECTION, draw side (2026-10-12): is this row inside the
 * contiguous run the user is selecting? Pure arithmetic on the two nav
 * indices the renderer owns (the anchor and the focused row), so the
 * draw pass asks one question per row and holds no state of its own.
 * A run of one row answers true for that row alone - which is why the
 * suite distinguishes "selected several rows" from "highlighted one" by
 * the band spanning several visual rows, not by this predicate. */
int kh_row_in_sel_run(const Elem *e) {
    if (!e || g_sel_run_anchor <= 0 || g_focus_nav < 1) return 0;
    int lo = g_sel_run_anchor < g_focus_nav ? g_sel_run_anchor : g_focus_nav;
    int hi = g_sel_run_anchor < g_focus_nav ? g_focus_nav : g_sel_run_anchor;
    return e->nav_index >= lo && e->nav_index <= hi;
}

/* Fill a selection band behind one visual line of text. Same colour as
 * the in-row span selection (#2f5f8f) because it IS a selection to the
 * user; drawn before the glyphs so the text stays readable on top, the
 * same order the span band and the find band already use. */
static void sel_band_fill(Drawable d, GC gc, int x, int y, int w, int h) {
    if (w <= 0 || h <= 0) return;
    XSetForeground(dpy, gc, alloc_pixel("#2f5f8f"));
    XFillRectangle(dpy, d, gc, x, y, (unsigned)w, (unsigned)h);
}

/* Count matches over a WHOLE scroll region, not just the rows laid out
 * right now.
 *
 * Why this exists: only rows inside the viewport get a nav slot (the
 * rest are parked at y=-100000 with nav 0), so a search that walked
 * g_nav[] alone could only ever find what was already on screen. On a
 * long article - the entire reason find-in-page exists - the needle is
 * almost always below the fold, and find would report "0 matches" on the
 * one page class it was built for. Measured live: a 124-row article, the
 * single needle paragraph sat off-screen and find found nothing.
 *
 * Walks the container's children the same way the layout does, sprite-
 * flow runs included, so every row counted here is a row the user could
 * actually scroll to. first_out receives the matches (up to cap) so the
 * caller can reveal the chosen one. */
/* Recursive on purpose: a page's rows are NOT direct children of the
 * page element. They sit inside <scrolllist>, which itself sits inside
 * a <sidebar>/<panel> - so a direct-children walk sees the containers
 * and none of the content, which is why the first version of this
 * reported "0 matches" on a page whose needle was plainly there.
 * Depth is bounded by the tree itself; every real row is a leaf-ish
 * child so this cannot run away. */
static int kh_find_walk(Elem *node, Elem **out, int cap, int n) {
    if (!node) return n;
    for (int i = 0; i < node->n_children; i++) {
        Elem *c = node->children[i];
        /* Same sprite-flow run skip the layout does. Inlined rather than
         * calling the renderer's static helpers: this file is text-
         * included after them, so they are not in scope here. */
        if ((strcmp(c->tag, "item") == 0 || strcmp(c->tag, "text") == 0) &&
            c->sprite[0] && elem_has_class(c, "sprite-flow")) {
            int run = 1;
            while (i + run < node->n_children) {
                Elem *n2 = node->children[i + run];
                if (!((strcmp(n2->tag, "item") == 0 || strcmp(n2->tag, "text") == 0) &&
                      n2->sprite[0] && elem_has_class(n2, "sprite-flow"))) break;
                run++;
            }
            i += run - 1;
            continue;
        }
        int is_row = (strcmp(c->tag, "item") == 0 || strcmp(c->tag, "text") == 0 ||
                      strcmp(c->tag, "cli_io") == 0 || strcmp(c->tag, "text_area") == 0 ||
                      strcmp(c->tag, "bar") == 0);
        if (is_row) {
            if (kh_find_label_match(c->label, NULL, NULL)) {
                if (out && n < cap) out[n] = c;
                n++;
            }
        } else {
            n = kh_find_walk(c, out, cap, n);
        }
    }
    return n;
}

int kh_find_count_in(Elem *root, Elem **out, int cap, int *n_out) {
    int n = 0;
    if (out) out[0] = NULL;
    if (n_out) *n_out = 0;
    if (!root || !kh_find_active() || !g_find_query[0]) return 0;
    n = kh_find_walk(root, out, cap, n);
    /* Honest about the cap: report the true total even when the list
     * filled up, so a page with 700 matches of a 512 slot never claims
     * 512 and lets Enter walk off the end of nothing. */
    if (n_out) *n_out = n;
    return n;
}
/* seg_any_runs is defined further below (single-fit first, else
 * wrapped); the range helpers need it here. */
static int seg_any_runs(Elem *e, SegRun *runs, int maxruns);
/* Label-offset span of the selected range, inclusive of everything
 * between the anchor and cursor links (intermediate text spans ride
 * along, so the copy is contiguous visible text). Same seg_any_runs
 * domain as walk/digits/dispatch - single-line first, else wrapped -
 * so the offsets agree with what those paths address. Returns 1 with
 * [lo,hi) character offsets, else 0 (no selection). */
static int seg_range_offsets(Elem *e, int *lo_out, int *hi_out) {
    SegRun runs[64];
    int nrun, ri, nact = 0, lo, hi, off = 0;
    int slo = -1, shi = -1;
    if (!e || !seg_anchor_on(e)) return 0;
    lo = g_seg_anchor < g_seg_idx ? g_seg_anchor : g_seg_idx;
    hi = g_seg_anchor < g_seg_idx ? g_seg_idx : g_seg_anchor;
    nrun = seg_any_runs(e, runs, 64);
    if (nrun < 0) return 0;
    /* boundary links contribute their full text; text runs strictly
     * between them ride by position (off-range overlap); trailing
     * text past the hi-boundary link is NOT included. */
    for (ri = 0; ri < nrun; ri++) {
        int ai = -1;
        if (runs[ri].is_link && runs[ri].actlen > 0) ai = nact++;
        if (ai == lo && slo < 0) slo = off;
        if (ai == hi) shi = off + (int)runs[ri].tlen;
        off += (int)runs[ri].tlen;
    }
    if (slo < 0 || shi <= slo) return 0;
    if (lo_out) *lo_out = slo;
    if (hi_out) *hi_out = shi;
    return 1;
}
/* Plain visible text of the selected range into buf (link text as
 * text, never URLs - same contract as row-label copy). Returns 1 on
 * success, else 0. */
static int seg_range_text(Elem *e, char *buf, size_t bufsz) {
    SegRun runs[64];
    int nrun, ri, nact = 0, lo, hi;
    size_t pos = 0;
    int started = 0, done = 0;
    if (!buf || bufsz == 0 || !e || !seg_anchor_on(e)) return 0;
    lo = g_seg_anchor < g_seg_idx ? g_seg_anchor : g_seg_idx;
    hi = g_seg_anchor < g_seg_idx ? g_seg_idx : g_seg_anchor;
    nrun = seg_any_runs(e, runs, 64);
    if (nrun < 0) return 0;
    for (ri = 0; ri < nrun && !done; ri++) {
        int ai = -1;
        if (runs[ri].is_link && runs[ri].actlen > 0) {
            ai = nact++;
            if (ai == lo) started = 1;
        }
        if (started && !done) {
            size_t tl = runs[ri].tlen;
            if (pos + tl + 1 >= bufsz) return 0;
            memcpy(buf + pos, runs[ri].text, tl);
            pos += tl;
        }
        if (ai == hi) done = 1;
    }
    if (!started || !done) return 0;
    buf[pos] = '\0';
    return pos > 0;
}
/* INLINE SPANS step 7 (wrapped hit-testing): wrapped geometry for
 * click/keys, mirroring the segwrap draw block's own entry conditions
 * exactly (segments, label, sprite, font, decoded fit-miss, multiline
 * box, parseable, storable, box-fitting). Fills runs (absolute screen
 * x via the badge helper), line cuts, line count, first-baseline ty
 * and line_h. Returns run count, or -1 when the row does NOT draw
 * wrapped spans (single-line case included - seg_fitting_runs owns
 * that; unparseable/unstorable rows fall back to plain). Click maps py
 * to a line then x to a slice; keys only need to know spans draw at
 * all (Enter dispatches by run index, geometry-free). */
static int seg_wrapped_geom(Elem *e, SegRun *runs, int maxruns,
                            int (*cuts)[2], int maxlines,
                            int *nlines_out, int *ty0_out, int *line_h_out) {
    XftFont *font;
    int pad, x0, avail_w, line_h, nlines, max_ln, nrun;
    XGlyphInfo extents;
    char shown[2048];
    if (!e || !e->segments[0] || !e->label[0] || e->sprite[0] ||
        !runs || maxruns <= 0 || !cuts || !nlines_out) return -1;
    font = font_for(&e->style);
    if (!font) return -1;
    snprintf(shown, sizeof(shown), "%s", e->label);
    khtpm_decode_label_entities(shown);
    if (!shown[0]) return -1;
    x0 = kh_elem_badge_label_x(e);
    pad = e->style.has_padding ? e->style.padding : 4;
    avail_w = e->w > 0 ? (e->x + e->w) - x0 - pad : -1;
    if (avail_w <= 0) return -1;
    XftTextExtentsUtf8(dpy, font, (const FcChar8 *)shown, (int)strlen(shown), &extents);
    if (extents.width <= avail_w) return -1; /* single-line owns this row */
    line_h = font->ascent - font->descent > 0 ? font->ascent - font->descent : 12;
    line_h += 4;
    if (!((e->h > (line_h * 3) / 2) && avail_w > 0)) return -1;
    nrun = seg_measure_runs(e, font, x0, runs, maxruns);
    if (nrun <= 0) return -1;
    nlines = wrap_line_bounds(font, shown, avail_w, cuts, maxlines);
    max_ln = (e->h + line_h - 1) / line_h;
    if (max_ln < 1) max_ln = 1;
    if (nlines > max_ln) nlines = max_ln;
    /* storable check mirrors draw: more lines than storage falls back
     * to the plain path (which ellipsizes honestly). */
    {
        int full = wrap_line_bounds(font, shown, avail_w, NULL, 0);
        if (full > maxlines) return -1;
    }
    *nlines_out = nlines;
    if (ty0_out) *ty0_out = e->y + font->ascent + 2;
    if (line_h_out) *line_h_out = line_h;
    return nrun;
}

/* step 7: click resolution on a WRAPPED spans row. py selects the
 * visual line (clamped - box padding past the text belongs to the
 * edge lines, the same whole-row mapping single-line uses for x),
 * then x walks that line's slices with the draw loop's own
 * (ri,rstart)/pos discipline, measuring each slice identically. */
static int seg_hit_wrapped_idx(Elem *e, int px, int py, int *seg_idx_out,
                               char *actout, size_t actsz);

static int seg_hit_wrapped(Elem *e, int px, int py, char *actout, size_t actsz) {
    return seg_hit_wrapped_idx(e, px, py, NULL, actout, actsz);
}

/* step 8: same with the actionable-run index out (NULL-tolerant). */
static int seg_hit_wrapped_idx(Elem *e, int px, int py, int *seg_idx_out,
                               char *actout, size_t actsz) {
    SegRun runs[64];
    int cuts[64][2];
    int nlines = 0, ty0 = 0, line_h = 0;
    int nrun, li, ls, le, ri, lx;
    size_t rstart, pos;
    XftFont *font;
    if (!actout || actsz == 0) return 0;
    nrun = seg_wrapped_geom(e, runs, 64, cuts, 64, &nlines, &ty0, &line_h);
    if (nrun < 0 || nlines < 1 || line_h <= 0) return 0;
    /* Glyphs render ABOVE their baseline (ty-ascent..ty+descent), so a
     * bare floor((py-ty0)/line_h) credits the top ~ascent pixels of
     * every line to the line above - almost every click landed one
     * line high (live symptom: wrapped span clicks never dispatched).
     * Offset by the ascent first, then clamp (box padding past the text
     * belongs to the edge lines). */
    {
        XftFont *font = font_for(&e->style);
        int ascent = font ? font->ascent : 12;
        li = (py - ty0 + ascent) / line_h;
    }
    if (li < 0) li = 0;
    if (li >= nlines) li = nlines - 1;
    ls = cuts[li][0]; le = cuts[li][1];
    font = font_for(&e->style);
    if (!font) return 0;
    lx = kh_elem_badge_label_x(e);
    ri = 0; rstart = 0;
    while (ri < nrun && rstart + runs[ri].tlen <= (size_t)ls) {
        rstart += runs[ri].tlen;
        ri++;
    }
    pos = rstart > (size_t)ls ? rstart : (size_t)ls;
    while (ri < nrun && pos < (size_t)le) {
        size_t rend = rstart + runs[ri].tlen;
        size_t se = rend < (size_t)le ? rend : (size_t)le;
        if (se > pos) {
            size_t slen = se - pos;
            char slice[2048];
            XGlyphInfo sl_ext;
            if (slen >= sizeof(slice)) slen = sizeof(slice) - 1;
            memcpy(slice, runs[ri].text + (pos - rstart), slen);
            slice[slen] = '\0';
            XftTextExtentsUtf8(dpy, font, (const FcChar8 *)slice, (int)slen, &sl_ext);
            if (runs[ri].is_link && runs[ri].actlen > 0 &&
                px >= lx && px < lx + sl_ext.xOff) {
                size_t n = runs[ri].actlen;
                if (seg_idx_out) {
                    /* payload-order index: actionable runs before ri. */
                    int kk, kkact = 0;
                    for (kk = 0; kk < ri; kk++)
                        if (runs[kk].is_link && runs[kk].actlen > 0) kkact++;
                    *seg_idx_out = kkact;
                }
                if (n >= actsz) n = actsz - 1;
                memcpy(actout, runs[ri].act, n);
                actout[n] = '\0';
                return 1;
            }
            lx += sl_ext.xOff;
            pos = se;
        }
        if (se >= rend) {
            rstart = rend;
            ri++;
            pos = rstart;
        } else {
            break;
        }
    }
    return 0;
}

/* runs for an element by EITHER geometry (single fit first, then
 * wrapped-drawn): the payload walk behind the cursor count and
 * Enter-dispatch, both geometry-free once runs exist. -1 when span
 * geometry must not apply anywhere. */
static int seg_any_runs(Elem *e, SegRun *runs, int maxruns) {
    int nrun;
    nrun = seg_fitting_runs(e, NULL, runs, maxruns);
    if (nrun < 0) {
        int cuts[64][2], nl = 0;
        nrun = seg_wrapped_geom(e, runs, maxruns, cuts, 64, &nl, NULL, NULL);
    }
    return nrun;
}

/* actionable runs for an element: single-line fit first (the common
 * case, one walk), else wrapped-drawn (step 7). 0 when span geometry
 * must not apply anywhere - row-level keys/clicks proceed. */
static int seg_actionable_count(Elem *e) {
    SegRun runs[64];
    int nrun, ri, n = 0;
    nrun = seg_any_runs(e, runs, 64);
    if (nrun < 0) return 0;
    for (ri = 0; ri < nrun; ri++)
        if (runs[ri].is_link && runs[ri].actlen > 0) n++;
    return n;
}
/* copy the idx-th actionable run's action out (cursor order, not run
 * order - text runs are skipped). */
static int seg_action_at_idx(Elem *e, int idx, char *actout, size_t actsz) {
    SegRun runs[64];
    int nrun, ri, n = 0;
    if (!actout || actsz == 0 || idx < 0) return 0;
    nrun = seg_any_runs(e, runs, 64);
    if (nrun < 0) return 0;
    for (ri = 0; ri < nrun; ri++) {
        size_t len;
        if (!runs[ri].is_link || runs[ri].actlen == 0) continue;
        if (n++ != idx) continue;
        len = runs[ri].actlen;
        if (len >= actsz) len = actsz - 1;
        memcpy(actout, runs[ri].act, len);
        actout[len] = '\0';
        return 1;
    }
    return 0;
}
/* step 8: hover validity. Same id rule intent as seg_cursor_on above,
 * but the id check is OPTIONAL rather than required. A row whose markup
 * carries no id= attribute (every hand-written fixture, and any generic
 * window not built by the browser template) must still be able to
 * highlight: nav_index is already unique per row per reparse, and
 * reparse clears the whole triple outright, so an id-less row keyed on
 * (nav,idx) alone can never go stale across a rebuild. */
static int seg_hover_on(const Elem *e) {
    return e && g_hover_idx >= 0 && g_hover_nav == e->nav_index &&
           e->nav_index > 0 && (!e->id[0] || strcmp(g_hover_id, e->id) == 0);
}
/* step 8: pointer tracking. Tries single-line geometry first, then
 * wrapped - the click path's own order. Sets (nav,idx,id) on a link
 * span, clears otherwise. Redraws ONLY on change: a motion storm must
 * not repaint (PITFALL #52), so callers never redraw around this. The
 * dummy action buffer is never dispatched - hover only ever tints. */
static int seg_hover_move(int px, int py) {
    int i, nh_nav = 0, nh_idx = -1;
    char nh_id[64] = "";
    char dummy[1024];
    for (i = 0; i < g_n_nav; i++) {
        Elem *it = g_nav[i];
        int idx = -1;
        if (px < it->x || px >= it->x + it->w || py < it->y || py >= it->y + it->h) continue;
        if (!it->segments[0] || it->nav_index <= 0) continue;
        if (!kh_elem_in_scope(it)) continue;
        if (seg_hit_action_idx(it, px, &idx, dummy, sizeof(dummy))) {
            /* single-line span */
        } else if (!seg_hit_wrapped_idx(it, px, py, &idx, dummy, sizeof(dummy))) {
            continue;
        }
        nh_nav = it->nav_index; nh_idx = idx;
        snprintf(nh_id, sizeof(nh_id), "%s", it->id);
        break;
    }
    if (nh_nav == g_hover_nav && nh_idx == g_hover_idx &&
        (nh_nav == 0 || strcmp(nh_id, g_hover_id) == 0)) return 0;
    g_hover_nav = nh_nav; g_hover_idx = nh_idx;
    snprintf(g_hover_id, sizeof(g_hover_id), "%s", nh_id);
    redraw();
    return 1;
}
/* Left/Right on a focused segments row: enter the spans (Right: first
 * link, Left: last), walk them, walk off either end back to row-level.
 * Returns 1 when consumed (already redrawn), 0 for normal row stepping
 * (plain rows, overlong rows, grids - anything without spans). */
static int seg_cursor_step(Elem *focused, int dir) {
    int nact, cur;
    if (!focused || !focused->segments[0]) return 0;
    nact = seg_actionable_count(focused);
    if (nact <= 0) return 0;
    cur = seg_cursor_on(focused) ? g_seg_idx : -1;
    if (cur < 0) cur = (dir > 0) ? 0 : nact - 1;
    else cur += dir;
    /* a plain (unshifted) walk collapses any selection: the range
     * cannot survive its endpoint moving without Shift. */
    g_seg_anchor = -1;
    if (cur < 0 || cur >= nact) {
        g_seg_idx = -1;
    } else {
        g_seg_nav = focused->nav_index;
        g_seg_idx = cur;
        snprintf(g_seg_id, sizeof(g_seg_id), "%s", focused->id);
    }
    redraw();
    return 1;
}
/* INLINE SPANS step 10: Shift+Left/Right extends a selection anchor
 * across the focused row's links. Entry mirrors seg_cursor_step
 * (dir>0 at the first link, dir<0 at the last) with the anchor
 * collapsed onto the cursor; further shifted steps move the cursor
 * while the anchor holds, so the range grows and shrinks like any
 * text selection. Walking off either end drops both (same honesty as
 * the plain walk-off). Returns 1 when consumed, else 0 for normal row
 * stepping (plain rows, overlong rows, grids). */
static int seg_anchor_extend(Elem *focused, int dir) {
    int nact, cur, fresh, prev;
    if (!focused || !focused->segments[0]) return 0;
    nact = seg_actionable_count(focused);
    if (nact <= 0) return 0;
    /* read freshness BEFORE touching state: setting nav/id first and
     * asking after would resurrect a stale idx from another row. */
    fresh = !seg_cursor_on(focused);
    prev = g_seg_idx;                 /* cursor BEFORE this move */
    if (fresh) {
        /* A Shift+move onto a row with no cursor ENTERS that row first: the
         * cursor lands on the first (or last) span with the anchor on it, so
         * that press selects nothing. I "fixed" this on 2026-10-17 to make the
         * press select immediately instead - and it took nb_span_select_test.sh
         * from 7/10 to 0/8, because every step's expectation is written
         * against enter-then-extend. Reverted, with the measurement recorded:
         * the apparent off-by-one was the suite's contract, not a bug. */
        cur = (dir > 0) ? 0 : nact - 1;
    } else {
        cur = g_seg_idx + dir;
    }
    if (cur < 0 || cur >= nact) {
        g_seg_idx = -1;
        g_seg_anchor = -1;
    } else {
        g_seg_nav = focused->nav_index;
        g_seg_idx = cur;
        snprintf(g_seg_id, sizeof(g_seg_id), "%s", focused->id);
        /* REAL FIX 2026-10-17. This used to be `if (fresh) g_seg_anchor = cur;`
         * and that is wrong for the most ordinary sequence there is. A plain
         * Right walks the cursor and sets g_seg_anchor = -1 (seg_cursor_step
         * does it deliberately: an unshifted walk collapses the selection).
         * A Shift+Right AFTER that is NOT `fresh` - the cursor is already on
         * the row - so the anchor was never re-established: the index moved,
         * the anchor stayed -1, seg_anchor_on() went false, and the row drew
         * no band at all. Ctrl+C then took the no-selection path and copied
         * the WHOLE label. Measured live: a 205-character copy where a
         * two-character range had just been asked for.
         *
         * Which is why the suites were flaky rather than plainly broken: it
         * only fires when a plain walk happened to precede the Shift, and
         * that differs per test step. Right then Shift+Right selects one
         * character in every real editor; here it selected nothing. */
        if (fresh || g_seg_anchor < 0 || g_seg_anchor == cur)
            g_seg_anchor = (prev >= 0 && prev < nact) ? prev : cur;
    }
    redraw();
    return 1;
}

/* INLINE TABLE COLUMNS step 2 (computed widths, 2026-10-11): the
 * equal split (avail_w / ncols, toolbar-row precedent, no cross-row
 * state) is the honest fallback, but a [Team|<empty>] row should not
 * spend half the pane on an empty column while [a & b|1] squeezes.
 * Column widths come from content: the projector measures each table
 * run's per-column code-point maxima (it holds the whole table; the
 * draw path paints deserialized tmp Elems with parent == NULL, so no
 * sibling scan can ever work there) and they ride the row as ccounts=
 * ("n0,n1,..."), exactly like cells= itself. Leftover space goes back
 * PROPORTIONALLY to content, not equally: on a wide pane equal shares
 * wash short/long columns back toward equal, which is the thing being
 * replaced. Both directions are deterministic functions of (counts,
 * avail_w), so every row of the run computes identical widths and
 * column starts stay aligned across rows - the table-test contract. */
#define TABLE_COL_GAP 16
#define TABLE_MAX_COLS 64

/* "12,4,37" -> nat[], exactly ncols numbers in [0,1000000] with a
 * nonzero total. Anything else (stale arity, hostile text, all-empty)
 * returns 0 and the caller keeps the equal split. */
static int table_parse_counts(const char *s, int ncols, int nat[64]) {
    int i, total = 0;
    const char *p;
    if (!s || !s[0] || ncols < 1 || ncols > TABLE_MAX_COLS) return 0;
    p = s;
    for (i = 0; i < ncols; i++) {
        long v = 0;
        int ndig = 0;
        while (*p >= '0' && *p <= '9') {
            v = v * 10 + (*p - '0');
            if (v > 1000000) return 0;
            p++; ndig++;
        }
        if (ndig == 0) return 0;
        nat[i] = (int)v;
        total += nat[i];
        if (i + 1 < ncols) {
            if (*p != ',') return 0;
            p++;
        }
    }
    if (*p != '\0') return 0;
    return total > 0;
}

/* Pure width math: nat[] maxima + avail_w -> col_w[]. Returns 0 when
 * the grid cannot honor content (a non-empty column would starve below
 * one "..." ellipsis) - the caller draws the joined label instead of
 * "..." past its budget. */
static int table_widths_from_nat(const int *nat, int ncols, int avail_w,
                                 int ellw, int col_w[64]) {
    int ci, total = 0, gaps, slack, budget, sum = 0, last_full = 0;
    for (ci = 0; ci < ncols; ci++) total += nat[ci];
    if (total <= 0) return 0;
    gaps = TABLE_COL_GAP * (ncols - 1);
    if (total + gaps <= avail_w) {
        slack = avail_w - total - gaps;
        for (ci = 0; ci < ncols; ci++) {
            col_w[ci] = nat[ci] + (int)((long)slack * nat[ci] / total);
            if (nat[ci] > 0) last_full = ci;
        }
        /* integer-division remainder lands on the last non-empty
         * column so the grid still ends exactly at avail_w. */
        for (ci = 0; ci < ncols; ci++) sum += col_w[ci];
        col_w[last_full] += avail_w - gaps - sum;
    } else {
        budget = avail_w - gaps;
        if (budget <= 0) return 0;
        for (ci = 0; ci < ncols; ci++) {
            col_w[ci] = (int)((long)nat[ci] * budget / total);
            if (nat[ci] > 0 && col_w[ci] < ellw) return 0;
        }
    }
    return 1;
}

static void draw_elem_inner(Elem *e, int hover_id_hash) {
    (void)hover_id_hash;
    kh_theme_classes(e);
    /* REAL FIX 2026-08-29 (EVENTS-HQ-RENDER-UNIFICATION-PLAN.md's own
     * open "ghosting" regression, root-caused: evhq_zero_subtree()
     * zeros an Elem's w/h to hide a whole subtree when a view mode
     * switches away from it, but this function's label-drawing branch
     * below (`if (!drew_sprite && e->label[0])`) never checked w/h at
     * all - a 0x0 XFillRectangle/XDrawRectangle is a real no-op, but
     * text was drawn regardless, so "hidden" titles like Scripting
     * mode's "Trigger"/"Commands" block-title labels kept bleeding
     * through as faint ghosts over Scratch/Blueprints content. This
     * guard was believed to already exist here (see the plan doc's own
     * now-corrected note) but never actually did - fixing it here,
     * once, fixes every mode that relies on zeroing a subtree to hide
     * it, not just events-hq. */
    if (e->w <= 0 || e->h <= 0) return;
    if (strcmp(e->tag, "canvas") == 0) { kh_draw_canvas(e); return; }
    /* REAL, NEW 2026-09-04, direct live request ("can we add grey and
     * brown to swatch colors... that shouldn't be hardcoded, should
     * be from layout/module") - a real, generic `bg="${var}"`
     * attribute (parsed in apply_attr(), khtpm_core_render.c), letting
     * a manager/projector publish a genuinely arbitrary hex color per
     * element - not just a fixed set of compile-time CSS classes.
     * Applied once, here, at the top of the ONE shared draw function
     * every element already funnels through, so it overrides whatever
     * `css_compute_style()` (35 call sites, one per layout mode) may
     * have already computed for this element's style.bg_color - no
     * changes needed at any of those call sites. First real consumer:
     * taskbar-settings-pal.xhtpm's own swatch grid, generated by a
     * <repeat> over a manager-owned color list instead of a fixed set
     * of hardcoded <item class="sw-<name>"> tags + matching compile-
     * time CSS rules (khtpm-house-standards's own "static template +
     * real manager, no hardcoding" rule, applied to color DATA, not
     * just item count). */
    if (e->bg[0]) {
        snprintf(e->style.bg_color, sizeof(e->style.bg_color), "%s", e->bg);
        e->style.has_bg_color = 1;
    }
    /* checkerboard is a PNG-transparency cue for sprite tiles only. A
     * class="swatch" item is by definition a plain filled colour square
     * (taskbar-settings-pal.xhtpm's colour picker, etc.) - it never
     * wants the transparency cue, in any window. Only "pal-tile" (real
     * sprite art) gets it. 2026-09-04: previously gated on the
     * (permanently unreachable) swatch-picker window-class flag -
     * root cause of the settings colour picker showing checkerboard
     * instead of solid colours, since its real live template never set
     * that class. */
    int is_grid_tile_bg = elem_has_class(e, "pal-tile");
    if (e->style.has_bg_color && is_grid_tile_bg) {
        /* PNG-style transparency checkerboard behind a sprite cell -
         * reads as "this holds an image with alpha", instead of the flat
         * tile colour showing through every transparent edge.
         * PERF: built ONCE as a 12x12 tile Pixmap and stamped with a
         * FillTiled GC (one XFillRectangle per cell, zero XAllocColor
         * round-trips) - the earlier per-6px-square alloc_pixel()+fill
         * loop was ~13k colour round-trips per palette redraw. */
        static Pixmap ck_tile = 0;
        if (!ck_tile) {
            enum { CK_P = 12, CK_SQ = 6 };
            ck_tile = XCreatePixmap(dpy, DefaultRootWindow(dpy), CK_P, CK_P, (unsigned)DefaultDepth(dpy, screen));
            XSetFillStyle(dpy, gc, FillSolid);
            XSetForeground(dpy, gc, alloc_pixel("#ffffff"));
            XFillRectangle(dpy, ck_tile, gc, 0, 0, CK_P, CK_P);
            XSetForeground(dpy, gc, alloc_pixel("#b8b8b8"));
            XFillRectangle(dpy, ck_tile, gc, 0, 0, CK_SQ, CK_SQ);
            XFillRectangle(dpy, ck_tile, gc, CK_SQ, CK_SQ, CK_SQ, CK_SQ);
        }
        XGCValues tv;
        tv.fill_style = FillTiled; tv.tile = ck_tile;
        tv.ts_x_origin = e->x; tv.ts_y_origin = e->y;
        XChangeGC(dpy, gc, GCFillStyle | GCTile | GCTileStipXOrigin | GCTileStipYOrigin, &tv);
        XFillRectangle(dpy, buf, gc, e->x, e->y, e->w, e->h);
        XSetFillStyle(dpy, gc, FillSolid);
    } else if (e->style.has_bg_color) {
        XSetForeground(dpy, gc, alloc_pixel(e->style.bg_color));
        XFillRectangle(dpy, buf, gc, e->x, e->y, e->w, e->h);
    }
    if (e->style.has_border_color) {
        XSetForeground(dpy, gc, alloc_pixel(e->style.border_color));
        int bw = e->style.has_border_width ? e->style.border_width : 1;
        for (int i = 0; i < bw; i++)
            XDrawRectangle(dpy, buf, gc, e->x + i, e->y + i, e->w - 1 - 2 * i, e->h - 1 - 2 * i);
    }
    /* livedesk top + bottom bars: every dock cell (an <item> in a dock window) wears the selected skin */
    if (g_bar_skin_id[0] && window_is_dock() && strcmp(e->tag, "item") == 0) {
        /* readable on the tile itself: dark writing on a bright skin, white on a dark one */
        snprintf(e->style.fg_color, sizeof(e->style.fg_color), "%s", g_bar_skin_light ? "#111111" : "#ffffff");
        e->style.has_fg_color = 1;
        kh_draw_selected_skin(e->x, e->y, e->w, e->h, alloc_pixel(e->style.has_bg_color ? e->style.bg_color : "#2c2c2c"));
    }
    if (elem_has_class(e, "skin-bar") &&
        kh_draw_bar_skin(e, alloc_pixel(e->style.has_bg_color ? e->style.bg_color : "#2c2c2c"))) {
        {
            /* A picker chip names its own tone. A board row just wears the selected skin, so use that skin's brightness. */
            int light = elem_has_class(e, "tone-light");
            if (!light && !elem_has_class(e, "tone-dark")) {
                int own = 0;
                for (int c = 0; c < e->n_classes && !own; c++)
                    if (strncmp(e->classes[c], "skin-for-", 9) == 0) own = 1;
                light = !own && g_bar_skin_light;
            }
            snprintf(e->style.fg_color, sizeof(e->style.fg_color), "%s", light ? "#111111" : "#ffffff");
        }
        e->style.has_fg_color = 1;
    }
    /* REAL, NEW 2026-09-14 (network-browser video V4 "Nav row with
     * play/pause + progress" request) - a real, generic `<bar>` element:
     * progress/playhead strip (see Elem's own bar_value/bar_max comment
     * in khtpm_render_core.c). The element's own bg (CSS or bg= override
     * above) is the TRACK; the fill is value/max of the foreground width;
     * a 1px bright playhead line marks the fill edge; an optional centered
     * label (the v1 consumer publishes "0:07 / 0:18" time text) overlays
     * the middle. max<=0 draws track-only (zero fill) - every existing
     * element is untouched because nothing else ever sets bar_max. */
    if (strcmp(e->tag, "bar") == 0) {
        if (!e->style.has_bg_color) {
            XSetForeground(dpy, gc, alloc_pixel("#222222"));
            XFillRectangle(dpy, buf, gc, e->x, e->y, e->w, e->h);
        }
        if (e->bar_max > 0) {
            int frac = e->bar_value;
            if (frac < 0) frac = 0;
            if (frac > e->bar_max) frac = e->bar_max;
            int fill_px = (int)((long long)e->w * frac / e->bar_max);
            if (fill_px > 0) {
                XSetForeground(dpy, gc, alloc_pixel(e->style.has_fg_color ? e->style.fg_color : "#2f8f5f"));
                XFillRectangle(dpy, buf, gc, e->x, e->y, (unsigned)fill_px, (unsigned)e->h);
                /* 1px bright playhead at the fill edge (visible even when
                 * value==max - the trailing edge of the last pixel). */
                XSetForeground(dpy, gc, alloc_pixel("#ffcc00"));
                int px = e->x + fill_px - 1;
                if (px < e->x) px = e->x;
                XDrawLine(dpy, buf, gc, px, e->y, px, e->y + e->h);
            }
        }
        if (e->label[0]) {
            XftFont *font = font_for(&e->style);
            const char *def_fg = (window_is_dock() && kh_hex_luma(g_theme_bg) > 140) ? "#1c1c1c" : "#cccccc";
            XftColor col = xft_color(e->style.has_fg_color ? e->style.fg_color : def_fg);
            XGlyphInfo ext;
            XftTextExtentsUtf8(dpy, font, (const FcChar8 *)e->label, (int)strlen(e->label), &ext);
            int lx = e->x + (e->w - ext.width) / 2;
            if (lx < e->x) lx = e->x;
            int ly = e->y + (e->h + (font->ascent - font->descent)) / 2;
            /* VIDEO PLAYHEAD readability (2026-10-11): the centered
             * label used to draw in one color, so wherever it crossed
             * the green fill it read ~2.4:1. Split it at the fill edge
             * instead: the part over the fill draws in a fill-luma-
             * picked dark-or-light both chosen against the fill's own
             * color (custom fills included, not just the default
             * green), the rest exactly as before. Split point walks
             * character starts only, so no multibyte glyph is ever cut.
             * (The track side keeps today's color unconditionally - a
             * custom light track with default text is still on the
             * app to fix, same as any other element's own bg.) */
            {
                int fpx = 0;
                if (e->bar_max > 0) {
                    int fr = e->bar_value;
                    if (fr < 0) fr = 0;
                    if (fr > e->bar_max) fr = e->bar_max;
                    fpx = (int)((long long)e->w * fr / e->bar_max);
                }
                int edge = e->x + fpx;
                if (fpx > 0 && edge > lx && edge < lx + (int)ext.width) {
                    const char *fill_hex = e->style.has_fg_color ? e->style.fg_color : "#2f8f5f";
                    XftColor fcol = xft_color(kh_hex_luma(fill_hex) > 140 ? "#1c1c1c" : "#0e0e0e");
                    size_t llen = strlen(e->label);
                    size_t cut = 0;
                    int cw = 0;
                    char p1[2048], p2[2048];
                    size_t i = 0;
                    XGlyphInfo cur;
                    if (llen >= sizeof(p1)) llen = sizeof(p1) - 1;
                    /* measure prefixes at character ends only - never
                     * mid-glyph (continuation bytes advance the end,
                     * never start a measurement). */
                    while (i < llen) {
                        size_t en = i + 1;
                        while (en < llen && ((unsigned char)e->label[en] & 0xC0) == 0x80) en++;
                        XftTextExtentsUtf8(dpy, font, (const FcChar8 *)e->label, (int)en, &cur);
                        if (lx + (int)cur.width > edge) break;
                        cw = cur.width;
                        i = en;
                    }
                    cut = i;
                    memcpy(p1, e->label, cut);
                    p1[cut] = '\0';
                    snprintf(p2, sizeof(p2), "%s", e->label + cut);
                    /* left part sits on the fill (dark-or-light above),
                     * right part on the track (today's color). Which
                     * side is which never depends on direction: edge is
                     * always right of lx here. */
                    draw_text_emoji(font, &fcol, lx, ly, p1);
                    draw_text_emoji(font, &col, lx + cw, ly, p2);
                    XftColorFree(dpy, DefaultVisual(dpy, screen), cmap, &fcol);
                } else if (fpx > 0 && edge >= lx + (int)ext.width) {
                    /* label fully over the fill: one dark-on-fill draw. */
                    const char *fill_hex = e->style.has_fg_color ? e->style.fg_color : "#2f8f5f";
                    XftColor fcol = xft_color(kh_hex_luma(fill_hex) > 140 ? "#1c1c1c" : "#0e0e0e");
                    draw_text_emoji(font, &fcol, lx, ly, e->label);
                    XftColorFree(dpy, DefaultVisual(dpy, screen), cmap, &fcol);
                } else {
                    draw_text_emoji(font, &col, lx, ly, e->label);
                }
            }
            XftColorFree(dpy, DefaultVisual(dpy, screen), cmap, &col);
        }
        return;
    }
    if (strcmp(e->tag, "tab") == 0 && e->active && !e->style.has_bg_color) {
        XSetForeground(dpy, gc, alloc_pixel("#2a2a2a"));
        XFillRectangle(dpy, buf, gc, e->x, e->y, e->w, e->h);
    }
    if (strcmp(e->tag, "item") == 0 && e->active && !e->style.has_bg_color) {
        XSetForeground(dpy, gc, alloc_pixel("#2f5f8f"));
        XFillRectangle(dpy, buf, gc, e->x, e->y, e->w, e->h);
    }
    if (e->nav_index > 0 && e->nav_index == g_focus_nav) {
        XSetForeground(dpy, gc, alloc_pixel(g_theme_accent));
        /* The focus box is a 1px halo drawn just OUTSIDE the element
         * (x-1..x+w, y-1..y+h) - correct for every compact <item>,
         * dropdown row, strip cell, etc., and how it has always
         * worked. REAL FIX 2026-09-05, direct live report ("moving
         * that orange selector rectangle seemed to make it 'off' on
         * other screens where it was working fine... maybe give a
         * special case for text_area instead") - the earlier attempt
         * gated the inset-box variant on a SIZE heuristic (w>120 ||
         * h>60), which also caught menu rows / strip cells that were
         * fine, drawing their halo detached/clipped. Now ONLY a
         * <text_area> (a genuinely window-filling editor whose halo
         * really does clip at the window edge and cut across the
         * header) gets the inset box; <grid> already returns before
         * this on its own draw path. Everything else keeps the halo,
         * unchanged. */
        if (strcmp(e->tag, "text_area") == 0) {
            /* Inset, and start one badge-row down so the box sits
             * BELOW the "[^]N." line (see the text_area draw's own
             * badge_reserve). */
            int top_pad = (e->nav_index > 0) ? scaled(18) : 1;
            XDrawRectangle(dpy, buf, gc, e->x + 1, e->y + top_pad, e->w - 3, e->h - top_pad - 2);
        } else {
            XDrawRectangle(dpy, buf, gc, e->x - 1, e->y - 1, e->w + 1, e->h + 1);
        }
    }
    /* REAL, NEW 2026-09-05 (08-roadmap/design-docs/GRID-ELEMENT-DESIGN.md,
     * direct live request: "truly expecting cross hatch lines, like
     * tic-tac-toe") - a real, self-contained draw branch, returning
     * before the generic label-drawing chain below (same early-return
     * shape "canvas" already uses above) since a grid's content is a
     * genuine 2D table, not one wrappable string. Real, deliberate v1
     * scope: cell BORDERS/header row/row numbers/cursor highlight are
     * real and drawn here; actual cell VALUES are NOT wired yet (step 5
     * of the design doc's own build order - a consumer's per-cell vars
     * aren't published/read yet) - every data cell draws empty except
     * the one currently being edited, which shows its own live
     * grid_cell_buffer text + cursor bar. Fixed pixel cell sizing
     * (CELL_W_PX/CELL_H_PX) rather than measuring real content width -
     * a real, working table now, real column-width-fits-content sizing
     * is a future refinement, not attempted here. */
    if (strcmp(e->tag, "grid") == 0) {
        enum { CELL_W_PX = 64, CELL_H_PX = 22, ROWLABEL_W_PX = 32, STATUS_H_PX = 18 };
        int visible_cols = (e->w - ROWLABEL_W_PX) / CELL_W_PX;
        if (visible_cols < 1) visible_cols = 1;
        int table_y = e->y + STATUS_H_PX; /* real status row reserved above the table itself */
        int visible_rows = (e->h - STATUS_H_PX) / CELL_H_PX - 1; /* -1 for the header row */
        if (visible_rows < 1) visible_rows = 1;
        int armed = (g_default_input_elem && e->id[0] && strcmp(e->id, g_default_input_elem->id) == 0);
        int cur_row = armed ? g_default_input_elem->grid_cur_row : e->grid_cur_row;
        int cur_col = armed ? g_default_input_elem->grid_cur_col : e->grid_cur_col;
        int edit_mode = armed ? g_default_input_elem->grid_edit_mode : 0;
        XftFont *gfont = font_for(&e->style);
        const char *default_fg = (window_is_dock() && kh_hex_luma(g_theme_bg) > 140) ? "#1c1c1c" : "#cccccc";
        XftColor gcol = xft_color(e->style.has_fg_color ? e->style.fg_color : default_fg);
        /* REAL FIX 2026-09-05, direct live report ("i still dont see
         * its nav button for human entry") - this branch `return`s
         * before the generic "[ ]N."/"[>]N." nav-badge draw further
         * down in this function (the same real gap every early-return
         * tag, e.g. canvas, already has to solve for itself) - a human
         * had no visible way to tell the grid was even a real,
         * clickable/nav-reachable element. elem_cursor_prefix() only
         * knows "[ ]"/"[>]"/"[^]" (2-3 states); grid needs a real 4th
         * (# = armed-navigating vs ^ = armed-editing, see the design
         * doc's own "Decided" section), so this is a small, deliberate
         * duplicate of that function's own logic rather than a forced
         * generalization of a house-wide helper for one new tag.
         * REAL, NEW 2026-09-05 (direct live follow-up: "it should have
         * space to show digit combo jump accumulation") - the badge AND
         * the pending jump buffer now share a real, dedicated status
         * row reserved above the table itself (STATUS_H_PX), instead of
         * either cramming into the small corner cell or overlapping a
         * data cell's own real content (which would be confusable with
         * actually-typed cell text). */
        {
            const char *prefix = "[ ]";
            if (armed) prefix = edit_mode ? "[^]" : "[#]";
            else if (e->nav_index > 0 && e->nav_index == g_focus_nav) prefix = "[>]";
            char status_line[48];
            /* REAL, NEW 2026-09-05, direct live follow-up ("it should
             * echo input, can have a cursor, would that help?") - a
             * real, always-visible cursor glyph right after the jump
             * buffer text (even when the buffer is still empty) while
             * armed-navigating, so a human watching this exact spot can
             * tell at a glance whether a keypress reached this process
             * at all - real diagnostic value on top of real UX, not
             * either/or. */
            if (armed && !edit_mode)
                snprintf(status_line, sizeof(status_line), "%s%d. jump: %s_", prefix, e->nav_index, g_default_input_elem->grid_jump_buffer);
            else
                snprintf(status_line, sizeof(status_line), "%s%d.", prefix, e->nav_index + g_nav_display_base);
            const char *badge_fg = armed ? (edit_mode ? "#ffcc00" : g_theme_accent) :
                                    (e->nav_index == g_focus_nav ? g_theme_accent : "#888888");
            XftColor bcol = xft_color(badge_fg);
            draw_text_emoji(gfont, &bcol, e->x + 2, e->y + gfont->ascent + 1, status_line);
            XftColorFree(dpy, DefaultVisual(dpy, screen), cmap, &bcol);
        }
        XSetForeground(dpy, gc, alloc_pixel("#444444"));
        for (int r = 0; r <= visible_rows + 1; r++) {
            int ly = table_y + r * CELL_H_PX;
            XDrawLine(dpy, buf, gc, e->x, ly, e->x + ROWLABEL_W_PX + visible_cols * CELL_W_PX, ly);
        }
        for (int c = 0; c <= visible_cols + 1; c++) {
            int lx = e->x + (c == 0 ? 0 : ROWLABEL_W_PX + (c - 1) * CELL_W_PX);
            XDrawLine(dpy, buf, gc, lx, table_y, lx, table_y + (visible_rows + 1) * CELL_H_PX);
        }
        for (int c = 0; c < visible_cols; c++) {
            /* Base-26 column letter (A=0..Z=25, AA=26...) - a small,
             * deliberately duplicated inline version of
             * grid_col_to_letters() (khtpm_core_render.c): that helper
             * is defined LATER in this same translation unit (this
             * file is #included before it), so it isn't callable here
             * yet - the algorithm is tiny enough that duplicating it is
             * simpler and safer than reordering the whole file. */
            char letters[8]; int nl = 0; long v = c + 1;
            while (v > 0 && nl < (int)sizeof(letters)) { long rem = (v - 1) % 26; letters[nl++] = (char)('A' + rem); v = (v - 1) / 26; }
            char colbuf[9]; int li = 0;
            for (int k = nl - 1; k >= 0; k--) colbuf[li++] = letters[k];
            colbuf[li] = '\0';
            int cx = e->x + ROWLABEL_W_PX + c * CELL_W_PX + 4;
            int cy = table_y + gfont->ascent + 2;
            draw_text_emoji(gfont, &gcol, cx, cy, colbuf);
        }
        for (int r = 0; r < visible_rows; r++) {
            char rowbuf[8];
            snprintf(rowbuf, sizeof(rowbuf), "%d", r + 1);
            int rx = e->x + 4;
            int ry = table_y + (r + 1) * CELL_H_PX + gfont->ascent + 2;
            draw_text_emoji(gfont, &gcol, rx, ry, rowbuf);
        }
        /* REAL FIX 2026-09-05, direct live follow-up ("does it remember
         * input?") - step 5's own edit-SEED wiring (default_grid_handle_
         * key()'s Enter-into-edit branch) only ever populated
         * grid_cell_buffer for the ONE cell being actively edited; every
         * OTHER cell's real published value (cell_<r>_<c>, the same var
         * a consumer's manager writes) was never actually drawn - a
         * committed edit really did reach the manager (confirmed via
         * status="Set A2." + cell_1_0=42 in the real UI file) but had no
         * visible way back onto the screen once the cursor moved off
         * it. Skips the cell currently mid-edit (drawn separately,
         * below, from the LIVE grid_cell_buffer - the manager's last-
         * published value there is one tick stale by definition while
         * a human is actively typing). */
        for (int r = 0; r < visible_rows; r++) {
            for (int c = 0; c < visible_cols; c++) {
                if (armed && edit_mode && r == cur_row && c == cur_col) continue;
                char varname[80];
                snprintf(varname, sizeof(varname), "%s%d_%d", e->target_id[0] ? e->target_id : "cell_", r, c);
                const char *val = kh_get_var(varname);
                if (!val[0]) continue;
                int vx = e->x + ROWLABEL_W_PX + c * CELL_W_PX + 4;
                int vy = table_y + (r + 1) * CELL_H_PX + gfont->ascent + 2;
                draw_text_emoji(gfont, &gcol, vx, vy, val);
            }
        }
        /* Current-cell highlight - only meaningful while this exact
         * grid is the armed element (g_default_input_elem); an
         * unarmed grid still draws its real border/header lines above,
         * just no cursor. */
        if (armed && cur_row >= 0 && cur_row < visible_rows && cur_col >= 0 && cur_col < visible_cols) {
            int hx = e->x + ROWLABEL_W_PX + cur_col * CELL_W_PX;
            int hy = table_y + (cur_row + 1) * CELL_H_PX;
            /* # = navigating (state 0), ^ = editing (state 1) - see the
             * design doc's own "Decided" section for why these two
             * badges, not one. The pending jump buffer (state 0) is
             * shown in the real status row above, not here - see that
             * row's own comment for why. */
            XSetForeground(dpy, gc, alloc_pixel(edit_mode ? "#ffcc00" : g_theme_accent));
            XDrawRectangle(dpy, buf, gc, hx, hy, CELL_W_PX, CELL_H_PX);
            if (edit_mode) {
                /* The one real cell being edited shows its own live
                 * grid_cell_buffer text (real per-cell VALUE display
                 * for every other cell is step 5, not this pass) plus
                 * a real cursor bar at e->cursor's byte offset. */
                draw_text_emoji(gfont, &gcol, hx + 4, hy + gfont->ascent + 2, g_default_input_elem->grid_cell_buffer);
                XGlyphInfo pre_ext;
                XftTextExtentsUtf8(dpy, gfont, (const FcChar8 *)g_default_input_elem->grid_cell_buffer,
                                    g_default_input_elem->cursor, &pre_ext);
                int ccx = hx + 4 + pre_ext.width;
                XSetForeground(dpy, gc, alloc_pixel(e->style.has_fg_color ? e->style.fg_color : default_fg));
                XDrawLine(dpy, buf, gc, ccx, hy + 2, ccx, hy + CELL_H_PX - 2);
            }
        }
        XftColorFree(dpy, DefaultVisual(dpy, screen), cmap, &gcol);
        return;
    }
    int pad = e->style.has_padding ? e->style.padding : 4;
    int label_x = e->x + pad;
    /* REAL FIX 2026-08-25 (Stage 2 palettes port, direct carry-over from
     * the SAME bug already found+fixed live in khtpm_hq_render.c this
     * session, "i dont see the nav on the emojis"): badge geometry is
     * computed here (reserves room in label_x for the text path below),
     * but the ACTUAL badge draw happens LAST, after sprite/label - see
     * the end of this function. Porting the OLD draw-badge-first order
     * would silently reintroduce the identical sprite-paints-over-badge
     * bug fresh in this binary; not repeating that mistake. */
    char nav_badge[16] = "";
    XftFont *nav_badge_font = NULL;
    XGlyphInfo nav_badge_ext = {0};
    int badge_label_x = label_x;
    /* 2026-09-02: always draw "[ ]N." when nav_index>0. Digit-jump
     * and AI control of the window need the visible brackets. class=quiet
     * may still color the fill; it does not hide the badge. */
    if (e->nav_index > 0 || elem_has_class(e, "nav-zero")) {      /* nav-zero: the "0." badge (2026-11-15) */
        int focused = (e->nav_index > 0 ? e->nav_index == g_focus_nav : (g_focus_zero && g_focus_nav == 0));
        char prefix[8];
        /* REAL, NEW 2026-08-31 - a real, generic ARMED cli_io field
         * reuses this SAME existing "[^]" active-scope visual (direct
         * instruction: cli_io should show "^" once armed, not the plain
         * "[>]" a merely-focused-but-not-yet-typing element gets) -
         * not a new bespoke prefix state, the exact one db-hq's own
         * scope root already uses. Real nav-blocking while armed is
         * already handled separately, in handle_key()'s own real
         * key-order check (g_default_input_elem is tested before any
         * Up/Down/Enter dispatch reaches the generic nav code at all).
         * REAL FIX 2026-08-31 (found live, same investigation as
         * dbhq_serialize_frame_elem()'s own input_buffer fix): compared
         * by POINTER at first, which can never match here - the default/
         * popup mode's own real content draw (redraw()'s "now the
         * shared, generic render_tree()" path) calls draw_elem() on a
         * fresh, freshly-built temp Elem parsed from a text frame file
         * (dbhq_paint_frame_line()), never on the live g_pool[] Elem a
         * human is actually typing into - `e == g_default_input_elem`
         * was comparing two different objects' addresses and could
         * never be true from that path. Real fix: compare by id, the
         * one identifying field the frame-file round trip already
         * carries faithfully - safe because a real .chtpm's ids are
         * already relied on to be unique per window (find_page()/
         * dispatch() etc. all key off id the same way). */
        /* TPMOS chtpm_parser.c render_element():
         *   is_active  -> [^]
         *   is_focused && (no scope || navigable) -> [>]
         *   else [ ]
         * Active = the trigger id (and the remembered <tab> id while
         * confined). Draw copies have no parent pointers — do not gate
         * this on kh_elem_in_scope(). */
        int is_scope = (g_dbhq_active_scope_root && e == g_dbhq_active_scope_root) ||
                       (g_default_input_elem && e->id[0] && strcmp(e->id, g_default_input_elem->id) == 0) ||
                       (g_default_active_scope_id[0] && e->id[0] &&
                        strcmp(e->id, g_default_active_scope_id) == 0) ||
                       (g_default_scope_confine && g_default_active_tab_id[0] && e->id[0] &&
                        strcmp(e->id, g_default_active_tab_id) == 0) ||
                       /* REAL, NEW 2026-09-04 - Interact Mode trigger:
                        * "^" while g_interact_relay_on genuinely holds
                        * the keyboard (matches run_pchq_board_mode's own
                        * is_engaged badge, see g_interact_relay_on's own
                        * declaration comment in khtpm_core_render.c). */
                       (g_interact_relay_on && e->relay[0]) ||
                       elem_has_class(e, "nav-selected");
        elem_cursor_prefix(e, e->nav_index > 0 ? g_focus_nav : ((g_focus_zero && g_focus_nav == 0) ? 0 : -1), is_scope, prefix, sizeof(prefix));
        snprintf(nav_badge, sizeof(nav_badge), "%s%d.", prefix, e->nav_index + g_nav_display_base);
        (void)focused;
        /* REAL FIX 2026-08-25 (live perf report: "nav is really slow" with
         * 113 palette tiles on screen) - this was opening a fresh XftFont
         * via XftFontOpenName() for EVERY nav-badged element, EVERY redraw
         * (a full-tree redraw fires on every nav keypress) - same bug
         * class font_for() above already fixed once for labels, never
         * ported to the badge path. 113 tiles x 1 font-server round trip
         * each, per keypress, was the actual bottleneck - not sprites,
         * which were already cached via hq_sprite(). Same cache pattern
         * as font_for(): keyed on pixel size (the only thing that varies
         * here), reused across the whole tree/frame. */
        static char badge_cached_spec[48] = "";
        static XftFont *badge_cached_font = NULL;
        char numspec[48];
        snprintf(numspec, sizeof(numspec), "DejaVu Sans Mono:pixelsize=%d", scaled(9));
        if (badge_cached_font && strcmp(badge_cached_spec, numspec) == 0) {
            nav_badge_font = badge_cached_font;
        } else {
            if (badge_cached_font) XftFontClose(dpy, badge_cached_font);
            nav_badge_font = XftFontOpenName(dpy, screen, numspec);
            if (!nav_badge_font) { snprintf(numspec, sizeof(numspec), "DejaVu Sans:pixelsize=%d", scaled(9)); nav_badge_font = XftFontOpenName(dpy, screen, numspec); }
            badge_cached_font = nav_badge_font;
            snprintf(badge_cached_spec, sizeof(badge_cached_spec), "%s", numspec);
        }
        if (nav_badge_font) {
            XftTextExtentsUtf8(dpy, nav_badge_font, (const FcChar8 *)nav_badge, (int)strlen(nav_badge), &nav_badge_ext);
            badge_label_x = label_x + nav_badge_ext.width + 5;
        }
    }
    /* REAL, ported 2026-08-25 (Stage 2 palettes port) - an element
     * carrying a real sprite= texture draws the image INSTEAD of its own
     * label text, same convention as khtpm_hq_render.c's own palettes
     * matrix. Sprite draws BEFORE the badge (see above) so the badge is
     * never painted over. */
    int drew_sprite = 0;
    if (e->sprite[0] && strlen(e->sprite) > 4 && !strcmp(e->sprite + strlen(e->sprite) - 4, ".png")) {
        int pw = 0, ph = 0, comp = 0;
        unsigned char *rgba = stbi_load(e->sprite, &pw, &ph, &comp, 4);
        if (rgba) {
            int pad_s = e->style.has_padding ? e->style.padding : 4;
            int box_w = e->w - 2 * pad_s, box_h = e->h - 2 * pad_s;
            int dst_w = pw, dst_h = ph;
            if (dst_w > box_w) dst_w = box_w;
            if (dst_h > box_h) dst_h = box_h;
            if (dst_w > 0 && dst_h > 0) {
                int blit_x = e->x + (e->w - dst_w) / 2;
                int blit_y = e->y + (e->h - dst_h) / 2;
                XImage *xim = XCreateImage(dpy, DefaultVisual(dpy, screen), DefaultDepth(dpy, screen), ZPixmap, 0, (char *)rgba, dst_w, dst_h, 32, 0);
                if (xim) { XPutImage(dpy, buf, gc, xim, 0, 0, blit_x, blit_y, dst_w, dst_h); XDestroyImage(xim); drew_sprite = 1; }
                else free(rgba);
            } else free(rgba);
            if (!drew_sprite) free(rgba);
        }
    } else if (e->sprite[0]) {
        HqSprite *sp = hq_sprite_ex(e->sprite, elem_has_class(e, "swatch") || elem_has_class(e, "pal-tile"));
        if (sp) {
            int pad_s = e->style.has_padding ? e->style.padding : 4;
            int has_under_label = (e->h >= 64 && e->label[0] && !(e->label[0] == ' ' && e->label[1] == '\0'));
            int label_reserve = has_under_label ? 18 : 0;
            int box_w = e->w - 2 * pad_s, box_h = e->h - 2 * pad_s - label_reserve;
            int px = box_w < box_h ? box_w : box_h;
            /* 2026-11-15 (plus phone: "icons make themselves as big as they can"): a swatch tile whose own css asked for a size above the default may draw its art up to 256px; every other tile keeps the 64px cap */
            { int pxcap = (elem_has_class(e, "sprite-hero") || (elem_has_class(e, "swatch") && e->style.has_width && e->style.width > 34)) ? 256 : HQ_SPRITE_PX_MAX; if (px > pxcap) px = pxcap; } /* sprite-hero: opt-in large centred blit (page screenshot hero), generic class only */
            if (px > 0) {
                /* REAL FIX 2026-09-03 - sprite alpha is flattened onto
                 * bg_pixel at blit time (this window's visual has no
                 * per-pixel alpha), so bg_pixel MUST match the colour
                 * actually painted behind the tile or transparent PNG
                 * edges show a wrong-coloured box/halo. The fallback was
                 * a hardcoded "#1c1c1c"; after a theme change (swatch
                 * picker -> livedesk_theme.pdl COLOR|bg) the real
                 * surface is g_theme_bg, so every transparent icon sat
                 * on a stale grey square. Follow the theme. */
                unsigned long bg_pixel =
                    (e->style.has_bg_color && elem_has_class(e, "pal-tile"))
                        ? alloc_pixel("#dcdcdc")               /* checkerboard mean - matte transparent edges to a light grey */
                    : e->style.has_bg_color
                        ? alloc_pixel(e->style.bg_color)
                        : alloc_pixel(g_theme_bg[0] ? g_theme_bg : "#1c1c1c");
                int blit_x, blit_y;
                /* A palette/swatch GRID tile is short (h<64) too, but it
                 * wants the pre-2026-09-03 behaviour: sprite centered,
                 * filling the cell, no 24px cap, no left/nav offset. Only
                 * real taskbar-strip items (short cell + a caption beside
                 * the icon) take the left-anchored path. */
                int is_grid_tile = elem_has_class(e, "pal-tile") ||
                                   elem_has_class(e, "swatch") ||
                                   elem_has_class(e, "sprite-hero");
                int short_bar = (e->h < 64) && !is_grid_tile;
                if (short_bar) {
                    /* Taskbar-height cells: sprite LEFT of the label,
                     * after the nav badge — not centered over it. */
                    if (px > 24 && !elem_has_class(e, "sprite-big")) px = 24;   /* sprite-big: fill the cell height (owner 2026-10-06: entity images too small) */
                    blit_x = e->x + pad_s + ((e->nav_index > 0 || elem_has_class(e, "nav-zero")) ? 36 : 0);
                    blit_y = e->y + (e->h - px) / 2;
                    badge_label_x = blit_x + px + 4;
                } else {
                    blit_x = e->x + (e->w - px) / 2;
                    blit_y = (e->h >= 64)
                        ? (e->y + pad_s)
                        : (e->y + (e->h - px) / 2);
                }
                {   double _b0 = hqs_now_ms();
                    if (elem_has_class(e, "sprite-hero"))
                        hq_blit_sprite_rect(sp, e->x + pad_s, e->y + pad_s, box_w, box_h, bg_pixel);
                    else
                        kh_blit_skin_tile(sp, blit_x, blit_y, px, bg_pixel, !e->style.has_bg_color);
                    g_hqs_blit_ms += hqs_now_ms() - _b0; g_hqs_blits++;
                }
                drew_sprite = 1;
            }
        }
    }
    /* REAL, NEW 2026-08-31 (generic capability #2 - see Elem's own
     * input_buffer field comment) - a real, generic cli_io tag shows
     * its own live-typed input_buffer appended after its static label,
     * with a real cursor glyph while it's the currently focused (armed)
     * field - zero per-app code needed for any consumer of this shared
     * draw path. */
    char cli_io_shown[2048 + 300];
    static char *text_area_shown; static size_t text_area_shown_cap; /* grows with the box */
    /* REAL FIX 2026-09-23, direct live report (co-lab-hai long messages
     * STILL cutting off after both the Elem.label[] cap and the
     * wrap-loop's own local buf[] were already bumped to match) - this
     * is the real, third choke point: EVERY plain <text> label (not
     * text_area, per the branch below) gets silently re-truncated to
     * 600 bytes here for entity-decoding, downstream of Elem.label but
     * upstream of the wrap loop that draws it - so neither earlier fix
     * could have shown any visible difference. Same exact reasoning the
     * comment right below already applies to text_area_shown (~4400B) -
     * never extended to this plain-<text> path. Sized to match
     * Elem.label. */
    char label_decoded[2048];
    const char *shown_label = e->label;
    int cli_io_armed = 0;
    if (strcmp(e->tag, "text_area") == 0) {
        /* REAL, NEW 2026-09-05 - same label+buffer convention as
         * cli_io just below, own (much bigger) buffer. label_decoded
         * (600B) can't hold this - the text_area draw branch further
         * down reads `shown_label` directly, never through
         * label_decoded, so HTML-entity decoding is intentionally
         * skipped for text_area's own content this pass (a real
         * document is far more likely to contain a literal `&` the
         * user typed than an intentional entity reference - decoding
         * it would corrupt real typed content, unlike cli_io's short
         * composer strings where entities are the more common real
         * case). */
        if (kh_grow(&text_area_shown, &text_area_shown_cap, strlen(e->label) + strlen(kh_ta(e)) + 1)) {
            snprintf(text_area_shown, text_area_shown_cap, "%s%s", e->label, kh_ta(e));
            shown_label = text_area_shown;
        }
    } else if (strcmp(e->tag, "cli_io") == 0) {
        /* REAL, NEW 2026-09-05 (CLI_IO-CURSOR-AND-TEXT_AREA-MULTILINE-
         * EDITING-DESIGN.md) - the old trailing "_" glyph was a crude
         * stand-in for a real cursor, always at the very end regardless
         * of where e->cursor actually was. A real cursor bar is drawn
         * at its own real position further down (single-line path
         * only, see that comment) - no fake trailing glyph needed here
         * anymore. */
        snprintf(cli_io_shown, sizeof(cli_io_shown), "%s%s", e->label, e->input_buffer);
        shown_label = cli_io_shown;
        /* REAL FIX 2026-09-05, direct live report ("i noticed that
         * interact mode... was not enabled '^' nor was nav even on
         * 'text input' area") - found while re-verifying: this was
         * checking nav-FOCUS equality, not real armed state, so the
         * cursor bar could render on a field a human just tabbed past
         * without ever arming it for typing - misleading, and NOT the
         * same real check the "^" badge just above already uses
         * correctly (g_default_input_elem, matched by id, since this
         * is a fresh frame-round-trip tmp Elem, never the same pointer
         * as the live one). Use that exact same real armed-state check
         * here too, instead of a second, looser, home-grown one. */
        cli_io_armed = (g_default_input_elem && e->id[0] && strcmp(e->id, g_default_input_elem->id) == 0);
    }
    if (strcmp(e->tag, "text_area") != 0) {
        /* REAL, NEW 2026-09-05 - text_area's own shown_label (up to
         * ~4400 bytes) skips this: label_decoded is only 600B, and
         * would silently truncate a real document every single draw.
         * See text_area_shown's own declaration comment for why entity
         * decoding is skipped for it anyway, not just this buffer-size
         * mechanics. */
        snprintf(label_decoded, sizeof(label_decoded), "%s", shown_label);
        khtpm_decode_label_entities(label_decoded);
        shown_label = label_decoded;
    }
    int sprite_under_label = drew_sprite && e->h >= 64 && shown_label[0] && !(shown_label[0] == ' ' && shown_label[1] == '\0');
    int sprite_beside_label = drew_sprite && e->h < 64 && shown_label[0] &&
                              !elem_has_class(e, "pal-tile") && !elem_has_class(e, "swatch");
    /* REAL, NEW 2026-09-05 (CLI_IO-CURSOR-AND-TEXT_AREA-MULTILINE-
     * EDITING-DESIGN.md) - text_area gets its own real, separate draw
     * path rather than folding into cli_io's word-wrap loop below:
     * that loop treats its whole string as ONE continuously-wrappable
     * stream with no concept of a real `\n` - exactly the thing
     * text_area exists to have. Real logical lines (split on actual
     * `\n` bytes) are wrapped independently here, each starting a
     * fresh visual row regardless of how much of its own width budget
     * the previous logical line used - the real distinction this
     * whole feature is about. No ellipsis-on-overflow handling yet
     * (cli_io's single-line/wrap paths both have it) - real, deliberate
     * v1 scope note, not an oversight: text overflowing the box's
     * visible rows is simply not drawn past the last one, matching the
     * word-wrap loop's own max_lines clamp without ellipsis's added
     * real complexity of computing this per REAL logical line boundary
     * too. */
    if (strcmp(e->tag, "text_area") == 0) {
        XftFont *font = font_for_area(&e->style);
        const char *default_fg = (window_is_dock() && kh_hex_luma(g_theme_bg) > 140) ? "#1c1c1c" : "#cccccc";
        XftColor col = xft_color(e->style.has_fg_color ? e->style.fg_color : default_fg);
        int gutter_w = kh_ta_gutter_w(e, font);
        int avail_w = e->w > 0 ? (e->x + e->w) - (e->x + 4 + gutter_w) : -1;
        int line_h = font->ascent - font->descent > 0 ? font->ascent - font->descent : 12;
        line_h += 4;
        /* REAL FIX 2026-09-05, direct live report ("interact nav is
         * overlapping first line. maybe have that not happen?") - the
         * top-pinned "[^]N." badge sits at e->y; reserve one row for it
         * so the first line of real text starts below it, not under it.
         * Only when the element actually has a badge (nav_index > 0). */
        int badge_reserve = (e->nav_index > 0 || elem_has_class(e, "nav-zero")) ? line_h : 0;
        int max_lines = (e->h - badge_reserve) / line_h;
        if (max_lines < 1) max_lines = 1;
        int text_x = e->x + 4 + gutter_w;
        XftColor num_col;
        int file_line = 0; /* number of the last logical line drawn */
        if (gutter_w) {
            char cls[1][32] = { "lineno" };
            CssStyle ns;
            css_compute_style(&g_sheet, "text", NULL, cls, 1, 0, &ns);
            num_col = xft_color(ns.has_fg_color ? ns.fg_color : "#666666");
        }
        int ty = e->y + badge_reserve + font->ascent + 2;
        /* REAL FIX 2026-09-05 - same real armed-state check as cli_io's
         * own cli_io_armed just above (see its own comment) - not
         * nav-focus equality, which would show a cursor bar on a
         * text_area a human just tabbed past without ever arming it. */
        int armed = (g_default_input_elem && e->id[0] && strcmp(e->id, g_default_input_elem->id) == 0);
        int cursor_off = -1;
        /* REAL, NEW 2026-09-05 (TEXT_AREA-SCROLL-GUTTER-SELECTION-
         * DESIGN.md, step 4) - selection highlight range, in shown_label
         * space (label prefix + buffer). Drawn per visual row below,
         * BEFORE the row's glyphs, as a solid band behind the selected
         * span. Only when this text_area is the live armed field and
         * its selection is a real (non-collapsed) range. */
        int sel_lo = -1, sel_hi = -1;
        if (armed) {
            int label_len = (int)strlen(shown_label) - (int)strlen(kh_ta(e));
            if (label_len < 0) label_len = 0; /* honest guard - shown_label is always label+buffer below */
            cursor_off = label_len + e->cursor;
            Elem *live = g_default_input_elem;
            if (live && live->sel_anchor != live->cursor) {
                int a = live->sel_anchor < live->cursor ? live->sel_anchor : live->cursor;
                int b = live->sel_anchor < live->cursor ? live->cursor : live->sel_anchor;
                sel_lo = label_len + a;
                sel_hi = label_len + b;
            }
        }
        int consumed = 0; /* absolute offset into `shown_label` already drawn */
        int line_no = 0;
        const char *lp = shown_label; /* walks one REAL logical line at a time */
        /* GENERIC text_top (2026-12-31, window attribute text_top=N, see g_text_top): the text boxes of this window draw
         * from logical line N, numbered from N. file_line is bumped before each row, so it is one less than the first. */
        if (g_text_top > 1) {
            for (int skip = 1; skip < g_text_top && *lp; skip++) {
                const char *nl2 = strchr(lp, '\n');
                lp = nl2 ? nl2 + 1 : lp + strlen(lp);
            }
            file_line = g_text_top - 1;
        }
        while (line_no < max_lines) {
            const char *nl = strchr(lp, '\n');
            int logical_len = nl ? (int)(nl - lp) : (int)strlen(lp);
            /* Word-wrap THIS logical line only - a manual newline
             * always starts a fresh visual row, independent of the
             * greedy width-wrap below. */
            const char *sp = lp;
            file_line++;
            if (gutter_w) draw_line_number(font, &num_col, text_x, ty, file_line);
            int remaining = logical_len;
            do {
                int last_good_space = -1, i = 0;
                XGlyphInfo lw;
                for (;;) {
                    if (i >= remaining) break;
                    if (sp[i] == ' ') last_good_space = i;
                    XftTextExtentsUtf8(dpy, font, (const FcChar8 *)sp, i + 1, &lw);
                    if (avail_w > 0 && lw.width > avail_w) break;
                    i++;
                }
                int cut = i;
                int more_in_logical = (i < remaining);
                if (more_in_logical && last_good_space >= 0) cut = last_good_space;
                if (cut == 0 && more_in_logical) cut = 1; /* single glyph wider than the box - take it anyway, avoid an infinite loop */
                char row_buf[600];
                snprintf(row_buf, sizeof(row_buf), "%.*s", cut, sp);
                /* selection band for the part of [sel_lo,sel_hi) that
                 * falls on THIS visual row - drawn before the glyphs */
                if (sel_hi > sel_lo) {
                    int row_start = (int)(sp - shown_label);
                    int row_end = row_start + cut;
                    int hl_lo = sel_lo > row_start ? sel_lo : row_start;
                    int hl_hi = sel_hi < row_end ? sel_hi : row_end;
                    if (hl_hi > hl_lo) {
                        XGlyphInfo pre, span;
                        XftTextExtentsUtf8(dpy, font, (const FcChar8 *)sp, hl_lo - row_start, &pre);
                        XftTextExtentsUtf8(dpy, font, (const FcChar8 *)sp, hl_hi - row_start, &span);
                        int hx = text_x + pre.width;
                        int hw = span.width - pre.width;
                        if (hw < 2) hw = 2; /* a caret-width sliver for a zero-glyph edge (selecting past EOL) */
                        XSetForeground(dpy, gc, alloc_pixel("#2f5f8f"));
                        XFillRectangle(dpy, buf, gc, hx, ty - font->ascent, (unsigned)hw, (unsigned)line_h);
                    }
                }
                if (kh_row_in_sel_run(e)) {
                    /* the row's own right edge, not the wrap width: the
                     * band should read as "this row is selected", which
                     * is what a browser paints, and a band that stops at
                     * the last glyph looks like a text selection. */
                    int rw = e->x + e->w - text_x;
                    sel_band_fill(buf, gc, text_x, ty - font->ascent, rw, line_h);
                }
                draw_text_emoji(font, &col, text_x, ty, row_buf);
                if (cursor_off >= 0) {
                    int row_start_off = (int)(sp - shown_label);
                    int row_end_off = row_start_off + cut;
                    if (cursor_off >= row_start_off && cursor_off <= row_end_off) {
                        XGlyphInfo pre_ext;
                        XftTextExtentsUtf8(dpy, font, (const FcChar8 *)sp, cursor_off - row_start_off, &pre_ext);
                        int cx = text_x + pre_ext.width;
                        int cy0 = ty - font->ascent, cy1 = ty + (font->descent > 0 ? font->descent : 2);
                        XSetForeground(dpy, gc, alloc_pixel(e->style.has_fg_color ? e->style.fg_color : default_fg));
                        XDrawLine(dpy, buf, gc, cx, cy0, cx, cy1);
                        cursor_off = -1;
                    }
                }
                ty += line_h;
                line_no++;
                sp += cut;
                remaining -= cut;
                while (remaining > 0 && *sp == ' ') { sp++; remaining--; } /* consumed break space never starts the next visual row */
            } while (remaining > 0 && line_no < max_lines);
            consumed = (int)(lp - shown_label) + logical_len;
            if (!nl) break; /* no more real logical lines */
            lp = nl + 1;
            /* An armed field whose cursor sits exactly ON the real \n
             * itself (end of a logical line, before the one below)
             * needs the bar drawn here - the per-visual-row check above
             * only ever sees offsets strictly inside a drawn row's own
             * span, never the boundary character itself when it's the
             * `\n` consumed by advancing to the next logical line. */
            if (cursor_off == consumed) {
                XGlyphInfo pre_ext;
                XftTextExtentsUtf8(dpy, font, (const FcChar8 *)sp, 0, &pre_ext); /* honest zero-width - bar lands at row start */
                (void)pre_ext;
                int cy0 = ty - font->ascent, cy1 = ty + (font->descent > 0 ? font->descent : 2);
                XSetForeground(dpy, gc, alloc_pixel(e->style.has_fg_color ? e->style.fg_color : default_fg));
                XDrawLine(dpy, buf, gc, text_x, cy0, text_x, cy1);
                cursor_off = -1;
            }
        }
        if (gutter_w) {
            /* a short file still shows a full strip: number the empty rows under the text */
            for (int y = ty, row = line_no, n = file_line + 1; row < max_lines; row++, n++, y += line_h)
                draw_line_number(font, &num_col, text_x, y, n);
            XftColorFree(dpy, DefaultVisual(dpy, screen), cmap, &num_col);
        }
        XftColorFree(dpy, DefaultVisual(dpy, screen), cmap, &col);
    } else
    if ((!drew_sprite || sprite_under_label || sprite_beside_label) && shown_label[0]) {
        XftFont *font = font_for(&e->style);
        /* See kh_hex_luma()'s own header comment - dock windows fill
         * with the real, user-changeable g_theme_bg, not the CSS's
         * fixed dark window background, so the default label color
         * needs to track it for readability, not stay hardcoded. Only
         * when the item has no explicit CSS fg_color of its own -
         * an explicit fg_color is a deliberate per-element choice,
         * left alone.
         *
         * REAL FIX 2026-09-15, direct live report ("the font should be
         * using secondary color from user color settings picker, or
         * they will never match, this should be a layout renderer
         * standard") - g_theme_fg IS that user-picked color (loaded
         * straight from #.desktop/livedesk_theme.pdl's own `fg` row,
         * the same value the color picker writes); every unstyled
         * item/text label house-wide now defaults to it instead of a
         * flat "#cccccc" a per-widget CSS file had to override by hand
         * to ever match. Dock's own light-bg readability override above
         * still wins when it applies (a real, narrower exception, not
         * touched here); off-dock this is now g_theme_fg, with
         * "#cccccc" only as the literal fallback if the theme file
         * hasn't loaded a fg value yet. */
        const char *default_fg = (window_is_dock() && kh_hex_luma(g_theme_bg) > 140)
                                      ? "#1c1c1c"
                                      : (g_theme_fg[0] ? g_theme_fg : "#cccccc");
        XftColor col = xft_color(e->style.has_fg_color ? e->style.fg_color : default_fg);
        XGlyphInfo extents;
        XftTextExtentsUtf8(dpy, font, (const FcChar8 *)shown_label, (int)strlen(shown_label), &extents);
        /* REAL FIX 2026-09-23, direct live report (co-lab-hai long
         * messages overlapping/leaving gaps once real long text stopped
         * getting silently truncated at the old 256-byte label[] cap):
         * this MUST match scroll_row_span()'s own avail_w exactly
         * (w - pad*2, khtpm_core_render.c) - that function decides how
         * many ROW_H units this row gets laid out with, this is what
         * actually draws into that space. It was previously only
         * subtracting pad ONCE (the left side, via badge_label_x),
         * never the matching right-side pad - invisible at 1-2 lines,
         * but a small width drift changes word-wrap decisions right at
         * a line boundary, so a long multi-line label could compute a
         * different line count here than the layout pass reserved
         * height for: MORE lines overflowed into the next row's own
         * space (the overlap in the live report); FEWER lines left a
         * gap. int pad mirrors scroll_row_span()'s own default (4) when
         * no explicit CSS padding is set. */
        int pad = e->style.has_padding ? e->style.padding : 4;
        int avail_w = e->w > 0 ? (e->x + e->w) - badge_label_x - pad : -1;
        int line_h = font->ascent - font->descent > 0 ? font->ascent - font->descent : 12;
        line_h += 4; /* real, small leading - matches this file's own general text-row spacing feel */
        /* REAL, NEW 2026-09-01 (direct instruction: "build word-wrap/
         * multi-line/emoji into the generic cli_io first" - a real,
         * generic capability, not chat-hai-specific, so chat-hai's own
         * eventual migration doesn't lose real features it already has)
         * - a <cli_io> whose own real h is declared taller than roughly
         * 1.5 real text rows gets REAL multi-line word-wrap within that
         * fixed box; a plain single-row cli_io (open-hai's own real
         * composer today, h==ROW_H) is COMPLETELY unaffected - same
         * single-line, vertically-centered path as before, zero risk to
         * anything already working. Real, deliberate scope for this
         * first slice: fixed-height wrap only, no dynamic auto-growth/
         * sibling-reflow as the user types past the box - that's a real
         * layout-engine feature, flagged as separate future work, not
         * silently attempted here under time pressure. */
        /* REAL FIX 2026-09-03 - generalized from cli_io-only (see
         * wrap_line_count()'s own header comment above for the real
         * "co-lab-hai's long agent messages don't wrap" incident this
         * traces back to). The real gate is just "is this box tall
         * enough for more than one line" - which tag asked for it
         * doesn't matter. Every existing single-ROW_H element (every
         * sidebar/panel <text>, every plain composer) is completely
         * unaffected, since scroll_row_span()'s own default height is
         * still exactly one line for anything that doesn't need more -
         * this only activates for a box some other real code path
         * already decided needs to be taller. */
        int is_multiline_box = (e->h > (line_h * 3) / 2) && avail_w > 0 && !sprite_under_label;      /* 2026-11-15 (plus phone): a sprite tile keeps its caption on ONE line under the art (single-line path), it used to word-wrap from the top over the picture */
        int find_lo = -1, find_hi = -1;
        if (kh_find_active()) kh_find_label_match(shown_label, &find_lo, &find_hi);
        /* INLINE SPANS (phase 2, step 1b/step 3, 2026-10-09) - when the
         * element carries a segments= payload (see khtpm_render_core.c's
         * own Elem.segments field comment for the encoding) and the whole
         * plain label fits this row, paint the label one segment at a
         * time so a "link" segment is tinted. This is checked BEFORE the
         * multiline/single-line split right below, deliberately: a real
         * flat-list row is ROW_H tall, so it ALWAYS takes the multiline
         * wrap path - a segment branch living in the single-line else
         * would never run for the real rows the browser emits.
         *
         * Honest scope: a segments row is drawn single-line only while the
         * whole label fits (extents.width <= avail_w). If it does not fit,
         * this block is skipped entirely and the normal wrap/ellipsis path
         * below draws the plain label - i.e. no coloured spans on an
         * overlong row, rather than drawing past the box (the 2026-09-23
         * avail_w overlap incident). Wrapping coloured spans is real
         * future work and needs scroll_row_span() taught about segments
         * first. Runs are measured once by seg_measure_runs() (above) so
         * click hit-testing resolves the exact same x-ranges the glyphs
         * landed on. Link runs also get a 1px GC underline under the
         * baseline. Keyboard/relay nav per link segment is not here yet
         * (mouse click first, deliberately). */
        int drew_segments = 0;
        if (e->segments[0] && !drew_sprite && avail_w > 0 && extents.width <= avail_w) {
            XftColor link_col = xft_color("#8fb8ff");
            int sty = e->y + (e->h + font->ascent - font->descent) / 2;
            SegRun runs[64];
            int nrun;
            if (sty < e->y + font->ascent) sty = e->y + font->ascent + pad / 2;
            /* start-x here is badge_label_x; seg_hit_action() resolves
             * clicks from kh_elem_badge_label_x() - the two agree because
             * segments rows never carry sprites (the helper has no sprite
             * branch, hence the !drew_sprite gate above). */
            nrun = seg_measure_runs(e, font, badge_label_x, runs, 64);
            if (nrun >= 0) {
                /* step 10: selection band behind the anchor..cursor
                 * span - the fields' own convention (solid #2f5f8f
                 * under the glyphs, same alloc_pixel+fill as every
                 * other rect here). Edges come from the boundary
                 * links' own measured x-ranges, so the band agrees
                 * with the glyphs by construction. */
                if (seg_anchor_on(e)) {
                    int loA = g_seg_anchor < g_seg_idx ? g_seg_anchor : g_seg_idx;
                    int hiA = g_seg_anchor < g_seg_idx ? g_seg_idx : g_seg_anchor;
                    int ai, ai_n = 0, xs = -1, xe = -1, q;
                    for (q = 0; q < nrun; q++) {
                        if (runs[q].is_link && runs[q].actlen > 0) {
                            ai = ai_n++;
                            if (ai == loA) xs = runs[q].x0;
                            if (ai == hiA) xe = runs[q].x1;
                        }
                    }
                    if (xs >= 0 && xe > xs) {
                        XSetForeground(dpy, gc, alloc_pixel("#2f5f8f"));
                        XFillRectangle(dpy, buf, gc, xs, sty - font->ascent,
                                       (unsigned)(xe - xs), (unsigned)line_h);
                    }
                }
                int ri, link_no = -1;
                XftColor hov_col;
                if (!seg_focus_px) seg_focus_px = alloc_pixel("#ffffff");
                hov_col = xft_color("#ffffff");
                for (ri = 0; ri < nrun; ri++) {
                    char seg_text[1024];
                    size_t tl = runs[ri].tlen;
                    XftColor sc;
                    if (tl >= sizeof(seg_text)) tl = sizeof(seg_text) - 1;
                    memcpy(seg_text, runs[ri].text, tl);
                    seg_text[tl] = '\0';
                    /* link_no counts actionable runs in payload order
                     * (same domain as cursor/hover indices and
                     * seg_action_at_idx); incremented here so both the
                     * text tint below and the underline focus check see
                     * this run's own index. */
                    if (runs[ri].is_link && runs[ri].actlen > 0) link_no++;
                    sc = runs[ri].is_link ? link_col : col;
                    /* step 8: hovered link span draws white TEXT (the
                     * keyboard cursor instead whitens the underline) -
                     * the two marks compose, never collide. */
                    if (runs[ri].is_link && runs[ri].actlen > 0 &&
                        seg_hover_on(e) && link_no == g_hover_idx)
                        sc = hov_col;
                    draw_text_emoji(font, &sc, runs[ri].x0, sty, seg_text);
                    if (runs[ri].is_link && runs[ri].x1 > runs[ri].x0) {
                        int focused = 0;
                        /* underline: 1px GC rect just under the baseline,
                         * same GC+fill convention as every other rect in
                         * this file (cursor bar, badges), never
                         * XRenderFillRectangle. White when the keyboard
                         * cursor sits on this span (step 5). */
                        if (runs[ri].actlen > 0) {
                            focused = seg_cursor_on(e) && link_no == g_seg_idx;
                        }
                        XSetForeground(dpy, gc, focused ? seg_focus_px : link_col.pixel);
                        XFillRectangle(dpy, buf, gc, runs[ri].x0, sty + 2,
                                       (unsigned)(runs[ri].x1 - runs[ri].x0), 1);
                    }
                }
                drew_segments = 1;
            }
        }
        int drew_segwrap = 0;
        if (!drew_segments && is_multiline_box && e->segments[0] && e->label[0] && !drew_sprite) {
            /* INLINE SPANS step 6 (wrapping): overlong span rows wrap
             * tinted instead of falling back to plain. Lines split with
             * wrap_line_bounds() - the SAME greedy loop the layout counts
             * with, so the box always fits (layout input is the raw label
             * which entity-decoding only ever shrinks; the badge estimate
             * keeps layout avail <= draw avail). Each line's [start,end)
             * maps back onto segments by text offset (label == concat of
             * segment texts by projector contract) and draws span by
             * span. Start-x/ty/line_h mirror the plain multiline path
             * exactly (badge_label_x, e->y+ascent+2, line_h) so wrapped
             * rows sit on the same grid. No ellipsis and no per-line
             * capacity math beyond max_lines: with the layout upper bound
             * every line fits; the cap is dead insurance that clips
             * instead of overlapping (the 2026-09-23 class). Payloads
             * needing more than 64 stored lines fall back to the plain
             * path (which ellipsizes honestly) - our projector caps
             * labels at 1500 chars (~30 lines), so only hostile input
             * takes that branch. Clicks map py to a line then x to a
             * slice (seg_hit_wrapped); the keyboard cursor walks
             * actionable runs in payload order with its underline
             * following across lines. */
            SegRun sgruns[64];
            int sgn = seg_measure_runs(e, font, 0, sgruns, 64);
            if (sgn > 0) {
                char wrapbuf[2048];
                int cuts[64][2];
                int nlines, max_ln, li;
                XftColor link_col = xft_color("#8fb8ff");
                XftColor hov_col = xft_color("#ffffff");
                snprintf(wrapbuf, sizeof(wrapbuf), "%s", shown_label);
                if (wrapbuf[0]) {
                    nlines = wrap_line_bounds(font, wrapbuf, avail_w, cuts, 64);
                    max_ln = (e->h + line_h - 1) / line_h;
                    if (max_ln < 1) max_ln = 1;
                    if (nlines > max_ln) nlines = max_ln;
                    if (nlines <= 64) {
                        /* (ri, rstart): runs[ri] starts at label offset
                         * rstart - persistent across lines. rstart is the
                         * RUN's start, never the draw cursor: deriving run
                         * ends from the cursor (roff + tlen) silently
                         * stretched every run by its already-drawn prefix
                         * and froze ri at 0 forever - live symptom: full
                         * grey box, zero tint, reads past run ends.
                         * act_seen counts actionable runs strictly before
                         * runs[ri] (payload order = cursor index domain,
                         * same as the single-line loop's link_no). */
                        int ri = 0;
                        size_t rstart = 0;
                        int act_seen = 0;
                        /* step 10: selection offsets once per frame (not
                         * per slice) - seg_range_offsets rewalks the
                         * same runs, but only while a range is active. */
                        int sel_loO = 0, sel_hiO = 0;
                        int have_sel = seg_range_offsets(e, &sel_loO, &sel_hiO);
                        for (li = 0; li < nlines; li++) {
                            int ty_line = e->y + font->ascent + 2 + li * line_h;
                            int lx = badge_label_x;
                            int ls = cuts[li][0], le = cuts[li][1];
                            size_t pos;
                            while (ri < sgn && rstart + sgruns[ri].tlen <= (size_t)ls) {
                                if (sgruns[ri].is_link && sgruns[ri].actlen > 0) act_seen++;
                                rstart += sgruns[ri].tlen;
                                ri++;
                            }
                            pos = rstart > (size_t)ls ? rstart : (size_t)ls;
                            while (ri < sgn && pos < (size_t)le) {
                                size_t rend = rstart + sgruns[ri].tlen;
                                size_t se = rend < (size_t)le ? rend : (size_t)le;
                                if (se > pos) {
                                    size_t slen = se - pos;
                                    char slice[2048];
                                    XGlyphInfo sl_ext;
                                    XftColor ssc;
                                    int focused = 0;
                                    if (slen >= sizeof(slice)) slen = sizeof(slice) - 1;
                                    memcpy(slice, sgruns[ri].text + (pos - rstart), slen);
                                    slice[slen] = '\0';
                                    ssc = sgruns[ri].is_link ? link_col : col;
                                    /* step 8: hovered link slice draws
                                     * white text (cursor whitens the
                                     * underline instead). act_seen is
                                     * this slice's payload-order index,
                                     * same domain as g_hover_idx. */
                                    if (sgruns[ri].is_link && sgruns[ri].actlen > 0 &&
                                        seg_hover_on(e) && act_seen == g_hover_idx)
                                        ssc = hov_col;
                                    /* step 10: selection band for the
                                     * overlapped part of this slice -
                                     * same #2f5f8f-under-glyphs as the
                                     * fields. All four candidate edges
                                     * (slice ends, link boundaries) are
                                     * character-safe, so the sub-ranges
                                     * measure exactly. */
                                    if (have_sel) {
                                        size_t olo = pos > (size_t)sel_loO ? pos : (size_t)sel_loO;
                                        size_t ohi = se < (size_t)sel_hiO ? se : (size_t)sel_hiO;
                                        if (ohi > olo) {
                                            XGlyphInfo pre_ext, sub_ext;
                                            int dx = 0;
                                            if (olo > pos) {
                                                XftTextExtentsUtf8(dpy, font, (const FcChar8 *)slice,
                                                                   (int)(olo - pos), &pre_ext);
                                                dx = pre_ext.xOff;
                                            }
                                            XftTextExtentsUtf8(dpy, font,
                                                               (const FcChar8 *)(slice + (olo - pos)),
                                                               (int)(ohi - olo), &sub_ext);
                                            if (sub_ext.xOff > 0) {
                                                XSetForeground(dpy, gc, alloc_pixel("#2f5f8f"));
                                                XFillRectangle(dpy, buf, gc, lx + dx, ty_line - font->ascent,
                                                               (unsigned)sub_ext.xOff, (unsigned)line_h);
                                            }
                                        }
                                    }
                                    draw_text_emoji(font, &ssc, lx, ty_line, slice);
                                    XftTextExtentsUtf8(dpy, font, (const FcChar8 *)slice,
                                                       (int)slen, &sl_ext);
                                    if (sgruns[ri].is_link) {
                                        if (sgruns[ri].actlen > 0)
                                            focused = seg_cursor_on(e) && act_seen == g_seg_idx;
                                        XSetForeground(dpy, gc, focused ? seg_focus_px : link_col.pixel);
                                        XFillRectangle(dpy, buf, gc, lx, ty_line + 2,
                                                       (unsigned)sl_ext.xOff, 1);
                                    }
                                    lx += sl_ext.xOff;
                                    pos = se;
                                }
                                if (se >= rend) {
                                    if (sgruns[ri].is_link && sgruns[ri].actlen > 0) act_seen++;
                                    rstart = rend;
                                    ri++;
                                    pos = rstart;
                                } else {
                                    break;
                                }
                            }
                        }
                        drew_segwrap = 1;
                    }
                }
            }
        }
        int drew_cells = 0;
        if (!drew_segments && !drew_segwrap && e->cells[0] && !drew_sprite && avail_w > 0) {
            /* INLINE TABLE COLUMNS (2026-10-09, widths computed
             * 2026-10-11): cells= carries \x1F-joined cell texts
             * (positional - empty cells significant, ragged rows grid
             * differently per row, honestly). ccounts= carries the
             * run's per-column code-point maxima ("n0,n1,..."); the
             * widths below are a deterministic function of (counts,
             * avail_w), so every row of the run computes identical
             * widths and column starts stay aligned. No counts, stale
             * arity, or a starved pane falls back to the plain equal
             * split (avail_w / ncols, the 2026-10-09 behavior,
             * pixel-identical: gap 0 and x == badge_label_x + ci * cw
             * exactly). Cells draw left-aligned on the row's first
             * line, ellipsis-clipped to their column. The clip mirrors
             * the single-line path's own measure/back-off/UTF-8-safe
             * logic - duplicated, not refactored, so the proven hot
             * path stays byte-identical. No wrapping, no per-cell
             * clicks (cell links are already folded at extract), no nav
             * change. Overlong payloads (>64 cells) or hairline columns
             * fall back to the joined label exactly as today. */
            int ncols = 1;
            const char *cc;
            for (cc = e->cells; *cc; cc++) if (*cc == '\x1f') ncols++;
            if (ncols >= 1 && ncols <= 64) {
                int col_w[64], col_x[64], ci, cgap = 0;
                int nat[64];
                XGlyphInfo cw_ell;
                int cw_ellw = 0;
                /* the '...' floor for the starvation check below. */
                XftTextExtentsUtf8(dpy, font, (const FcChar8 *)"...", 3, &cw_ell);
                cw_ellw = cw_ell.width;
                if (e->ccounts[0] && table_parse_counts(e->ccounts, ncols, nat) &&
                    table_widths_from_nat(nat, ncols, avail_w, cw_ellw, col_w)) {
                    cgap = TABLE_COL_GAP;
                } else {
                    int cw = avail_w / ncols;
                    if (cw <= 0) cw = 0;
                    for (ci = 0; ci < ncols; ci++) col_w[ci] = cw;
                }
                /* Gate matches the old `cw > 0` exactly on the fallback
                 * path (all col_w equal cw there); on the computed path
                 * at least one non-empty column always carries width
                 * (the starvation check above guarantees it), while an
                 * all-empty LEADING column legitimately holds 0 - so
                 * the gate is "any width", never "first width". */
                { int ci_any, any_w = 0;
                  for (ci_any = 0; ci_any < ncols; ci_any++)
                      if (col_w[ci_any] > 0) { any_w = 1; break; }
                  if (any_w) {
                    int cty = is_multiline_box ? e->y + font->ascent + 2                              : e->y + (e->h + font->ascent - font->descent) / 2;
                    const char *cp = e->cells;
                    if (cty < e->y + font->ascent) cty = e->y + font->ascent + pad / 2;
                    col_x[0] = badge_label_x;
                    for (ci = 1; ci < ncols; ci++)
                        col_x[ci] = col_x[ci-1] + col_w[ci-1] + cgap;
                    for (ci = 0; ci < ncols; ci++) {
                        const char *ce = strchr(cp, '\x1f');
                        size_t clen = ce ? (size_t)(ce - cp) : strlen(cp);
                        if (clen > 0 && col_w[ci] > 0) {
                            char cellbuf[1024];
                            XGlyphInfo cw_ext;
                            static const char *CELL_ELLIPSIS = "...";
                            if (clen >= sizeof(cellbuf)) clen = sizeof(cellbuf) - 1;
                            memcpy(cellbuf, cp, clen);
                            cellbuf[clen] = '\0';
                            XftTextExtentsUtf8(dpy, font, (const FcChar8 *)cellbuf, (int)clen, &cw_ext);
                            if (cw_ext.width > col_w[ci]) {
                                XGlyphInfo ell_ext;
                                size_t len = clen;
                                XftTextExtentsUtf8(dpy, font, (const FcChar8 *)CELL_ELLIPSIS, 3, &ell_ext);
                                {
                                    int target_w = col_w[ci] - ell_ext.width;
                                    if (target_w < 0) target_w = 0;
                                    while (len > 0) {
                                        XGlyphInfo cur_ext;
                                        XftTextExtentsUtf8(dpy, font, (const FcChar8 *)cellbuf, (int)len, &cur_ext);
                                        if (cur_ext.width <= target_w) break;
                                        len--;
                                        while (len > 0 && ((unsigned char)cellbuf[len] & 0xC0) == 0x80) len--;
                                    }
                                }
                                cellbuf[len] = '\0';
                                snprintf(cellbuf + len, sizeof(cellbuf) - len, "%s", CELL_ELLIPSIS);
                            }
                            draw_text_emoji(font, &col, col_x[ci], cty, cellbuf);
                        }
                        if (!ce) break;
                        cp = ce + 1;
                    }
                    drew_cells = 1;
                    } /* if (any_w) */
                } /* widths scope */
            }
        }
        if (!drew_segments && !drew_segwrap && !drew_cells && is_multiline_box) {
            /* Real, generic greedy word-wrap: pack words onto each line
             * (measuring real glyph width via Xft, not a char-count
             * guess - same discipline chai_measure_text_px() already
             * uses elsewhere in this house), starting a new line
             * whenever the next word wouldn't fit; stop once no more
             * real vertical space remains in the box (the last visible
             * line gets a real "..." ellipsis if there's more text than
             * fits, same real convention the single-line clip path
             * already uses). */
            Pixmap wrap_target_buf = buf; /* captured BEFORE the local `char buf[]` below shadows the outer Pixmap `buf` for the rest of this block */
            /* REAL FIX 2026-09-23, direct live report (co-lab-hai long
             * messages still cutting off mid-sentence, no "..." shown,
             * even after the Elem.label[] cap and the avail_w drift
             * above were both fixed): this local copy was still only
             * 600 bytes - shown_label itself can legitimately be up to
             * ~2047 bytes now (matches Elem.label[2048]), so THIS
             * snprintf was silently re-truncating before a single word
             * got wrapped, independent of both earlier fixes. Sized to
             * match Elem.label exactly, same reasoning as that bump.
             *
             * REAL FIX 2026-09-29, direct live report + real screenshot
             * ("do u see how the message was cut off even tho there
             * was plenty of space") - a THIRD occurrence of this exact
             * bug class, missed by the fix just above: shown_label for
             * a <text_area> comes from text_area_shown (4396 bytes, see
             * its own declaration comment - "text_area's own shown_
             * label (up to ~4400 bytes)"), not from the smaller
             * Elem.label[2048] this buf was actually sized to match.
             * A real ~2170-byte pending-approval message sailed straight
             * past this 2048 cap - every fix so far (content= sourcing,
             * text_area_buffer, text_area_shown, the layout-side wrap
             * measurement) was already correct all the way up to this
             * exact line, which then quietly cut it again right before
             * drawing. Matched to text_area_shown's own real size. */
            static char *buf; static size_t buf_cap;
            if (!kh_grow(&buf, &buf_cap, strlen(shown_label) + 1)) return;
            snprintf(buf, buf_cap, "%s", shown_label);
            /* REAL FIX 2026-09-23 - scroll_row_span() (khtpm_core_render.c)
             * sizes e->h via CEILING division (lines*line_h+ROW_H-1)/ROW_H
             * so a real message never gets less height than it needs. This
             * floor division (e->h/line_h) could under-report by exactly
             * one line whenever e->h isn't a clean multiple of line_h -
             * silently dropping the box's own last real line of content
             * with no ellipsis (the ellipsis path only fires when max_lines
             * itself is already the final line, never sees the dropped
             * one). Matching ceiling division here removes that
             * asymmetry - this box is guaranteed enough real pixel height
             * for one extra partial line if rounding needs it. */
            int max_lines = (e->h + line_h - 1) / line_h;
            if (max_lines < 1) max_lines = 1;
            int ty = e->y + font->ascent + 2;
            int line_no = 0;
            char *p = buf;
            /* REAL, NEW 2026-09-05 (CLI_IO-CURSOR-AND-TEXT_AREA-
             * MULTILINE-EDITING-DESIGN.md) - a cli_io box tall enough
             * to take THIS wrap path (h > ~1.5 lines) is still just as
             * real a cli_io as the single-line one - it needs the same
             * real cursor bar, not silently none at all. Track which
             * wrapped visual line contains e->cursor's own offset as
             * this loop already walks them one at a time; draw the bar
             * on that specific line once found. This is genuinely
             * single-line-content cursor math applied per wrapped
             * row, NOT the harder "cursor moves across rows via real
             * Up/Down" work - that generalization stays <text_area>'s
             * own job, per this plan's own scope split. */
            int cursor_off = -1;
            if (strcmp(e->tag, "cli_io") == 0 && cli_io_armed) {
                int label_len = (int)strlen(e->label);
                cursor_off = label_len + e->cursor;
                if (cursor_off < 0) cursor_off = 0;
                if (cursor_off > (int)strlen(buf)) cursor_off = (int)strlen(buf);
                g_cliw_font = font; g_cliw_avail = avail_w;
            }
            while (*p && line_no < max_lines) {
                int last_good_space = -1;
                int i = 0;
                XGlyphInfo lw;
                for (;;) {
                    char c = p[i];
                    if (c == '\0') break;
                    if (c == ' ') last_good_space = i;
                    XftTextExtentsUtf8(dpy, font, (const FcChar8 *)p, i + 1, &lw);
                    if (lw.width > avail_w) break;
                    i++;
                }
                int cut = i;
                int has_more_after = (p[i] != '\0');
                if (has_more_after && last_good_space >= 0) cut = last_good_space;
                if (cut == 0 && p[i] != '\0') cut = 1; /* a single glyph wider than the whole box - avoid an infinite loop, take it anyway */
                char line_buf[600];
                int is_last_visible_line = (line_no == max_lines - 1);
                int real_more_remains = has_more_after && (cut < (int)strlen(p) || p[cut] != '\0');
                if (is_last_visible_line && real_more_remains) {
                    /* Real ellipsis on the box's own last visible line
                     * only, matching the single-line clip path's own
                     * real convention - trims further until "..." fits,
                     * UTF-8-safe (never cuts mid-codepoint). */
                    int len2 = cut;
                    static const char *ELLIPSIS = "...";
                    XGlyphInfo ell_ext;
                    XftTextExtentsUtf8(dpy, font, (const FcChar8 *)ELLIPSIS, 3, &ell_ext);
                    int target_w = avail_w - ell_ext.width;
                    if (target_w < 0) target_w = 0;
                    while (len2 > 0) {
                        XGlyphInfo cw;
                        XftTextExtentsUtf8(dpy, font, (const FcChar8 *)p, len2, &cw);
                        if (cw.width <= target_w) break;
                        len2--;
                        while (len2 > 0 && ((unsigned char)p[len2] & 0xC0) == 0x80) len2--;
                    }
                    snprintf(line_buf, sizeof(line_buf), "%.*s%s", len2, p, ELLIPSIS);
                } else {
                    snprintf(line_buf, sizeof(line_buf), "%.*s", cut, p);
                }
                /* ROW-RUN SELECTION (2026-10-12): the band for a selected
                 * row goes on EVERY visual line of that row, drawn
                 * before the glyphs so the text stays readable - the same
                 * order the in-row span band and the find band use.
                 *
                 * This is the site that actually paints a content
                 * paragraph. The two other band sites in this function
                 * (the span-wrap path and the single-line path) cover
                 * link rows and single-line rows respectively; a plain
                 * multi-line <text> row takes THIS one, which is why the
                 * first version of this feature painted nothing at all
                 * on an article while looking perfectly correct on a
                 * one-line row - found by measuring pixels, not by
                 * reading the diff.
                 *
                 * The drawable is wrap_target_buf, NOT `buf`: this block
                 * declares its own `char buf[]` for the text being
                 * wrapped, which shadows the Pixmap `buf` for the rest
                 * of the block (see the capture just above it). */
                if (kh_row_in_sel_run(e)) {
                    int band_h = font->ascent + (font->descent > 0 ? font->descent : 2);
                    int rw = e->x + e->w - badge_label_x;
                    sel_band_fill(wrap_target_buf, gc, badge_label_x, ty - font->ascent, rw, band_h);
                }
                /* FIND IN PAGE (2026-10-12): paint the match band
                 * behind the glyphs on THIS visual row only, clipped to
                 * the row's own span and measured with the same
                 * XftTextExtentsUtf8 prefix trick the cursor and the
                 * selection band already use here, so the band agrees
                 * with the glyphs by construction rather than by eye.
                 *
                 * The drawable is wrap_target_buf, NOT `buf`: this
                 * block declares its own `char buf[]` (the text being
                 * wrapped) which shadows the Pixmap `buf` for the rest
                 * of the block - passing that char* to XFillRectangle
                 * is a BadDrawable on every match, with no band painted
                 * and an X-error spew per frame. The shadowing already
                 * bit this file once, which is why the block above
                 * captures the real drawable under that name. */
                if (find_lo >= 0) {
                    int fs = (int)(p - buf), fe = fs + (int)strlen(line_buf);
                    int hl = find_lo > fs ? find_lo : fs;
                    int hh2 = find_hi < fe ? find_hi : fe;
                    if (hh2 > hl) {
                        XGlyphInfo pre, span2;
                        XftTextExtentsUtf8(dpy, font, (const FcChar8 *)p, hl - fs, &pre);
                        XftTextExtentsUtf8(dpy, font, (const FcChar8 *)p, hh2 - fs, &span2);
                        int hw = span2.width - pre.width;
                        if (hw < 2) hw = 2;
                        XSetForeground(dpy, gc, alloc_pixel("#7a5c00"));
                        XFillRectangle(dpy, wrap_target_buf, gc, badge_label_x + pre.width,
                                       ty - font->ascent, (unsigned)hw, (unsigned)line_h);
                    }
                }
                draw_text_emoji(font, &col, badge_label_x, ty, line_buf);
                if (cursor_off >= 0) {
                    int line_start_off = (int)(p - buf);
                    int line_end_off = line_start_off + cut;
                    if (cursor_off >= line_start_off && cursor_off <= line_end_off) {
                        XGlyphInfo pre_ext;
                        XftTextExtentsUtf8(dpy, font, (const FcChar8 *)p, cursor_off - line_start_off, &pre_ext);
                        int cx = badge_label_x + pre_ext.width;
                        int cy0 = ty - font->ascent;
                        int cy1 = ty + (font->descent > 0 ? font->descent : 2);
                        XSetForeground(dpy, gc, alloc_pixel(e->style.has_fg_color ? e->style.fg_color : default_fg));
                        XDrawLine(dpy, wrap_target_buf, gc, cx, cy0, cx, cy1);
                        cursor_off = -1; /* drawn once - don't redraw on a later line if math ever double-matches a boundary */
                    }
                }
                ty += line_h;
                line_no++;
                p += cut;
                while (*p == ' ') p++; /* real, plain word-wrap convention - a consumed break space never starts the next line */
                if (is_last_visible_line) break;
            }
        } else if (!drew_segments && !drew_segwrap && !drew_cells) {
            /* REAL, NEW 2026-09-01 (found live testing open-hai's own
             * real sidebar - a real session snippet longer than the
             * sidebar's own real 220px width drew straight past its own
             * element box into the panel column beside it, looking
             * exactly like a garbled double-render until traced back to
             * plain unclipped text overflow) - a real, generic fix, not
             * open-hai-specific: any element with a real w>0 now gets
             * its own label truncated (with a real "..." ellipsis,
             * UTF-8-safe - real message text can and does contain
             * multi-byte emoji, never cut mid-codepoint) to fit the
             * space actually available between its own badge and its
             * own right edge. A harmless no-op for any label that
             * already fits - nothing currently working can regress from
             * this. */
            char clipped_buf[600];
            const char *draw_label = shown_label;
            if (avail_w > 0 && extents.width > avail_w) {
                snprintf(clipped_buf, sizeof(clipped_buf), "%s", shown_label);
                size_t len = strlen(clipped_buf);
                static const char *ELLIPSIS = "...";
                XGlyphInfo ell_ext;
                XftTextExtentsUtf8(dpy, font, (const FcChar8 *)ELLIPSIS, 3, &ell_ext);
                int target_w = avail_w - ell_ext.width;
                if (target_w < 0) target_w = 0;
                while (len > 0) {
                    XGlyphInfo cur_ext;
                    XftTextExtentsUtf8(dpy, font, (const FcChar8 *)clipped_buf, (int)len, &cur_ext);
                    if (cur_ext.width <= target_w) break;
                    len--;
                    while (len > 0 && ((unsigned char)clipped_buf[len] & 0xC0) == 0x80) len--; /* don't cut mid-UTF8-codepoint */
                }
                clipped_buf[len] = '\0';
                snprintf(clipped_buf + len, sizeof(clipped_buf) - len, "%s", ELLIPSIS);
                draw_label = clipped_buf;
            }
            int ty = e->y + (e->h + font->ascent - font->descent) / 2;
            if (ty < e->y + font->ascent) ty = e->y + font->ascent + pad / 2;
            if (sprite_under_label) {
                ty = e->y + e->h - 4;
                if (ty < e->y + font->ascent) ty = e->y + font->ascent;
                badge_label_x = e->x + pad;
            }
            if (find_lo >= 0) {
                int dlen = (int)strlen(draw_label);
                int hl = find_lo < dlen ? find_lo : dlen;
                int hh2 = find_hi < dlen ? find_hi : dlen;
                if (hh2 > hl) {
                    XGlyphInfo pre, span2;
                    XftTextExtentsUtf8(dpy, font, (const FcChar8 *)draw_label, hl, &pre);
                    XftTextExtentsUtf8(dpy, font, (const FcChar8 *)draw_label, hh2, &span2);
                    int hw = span2.width - pre.width;
                    if (hw < 2) hw = 2;
                    int band_h = font->ascent + (font->descent > 0 ? font->descent : 2);
                    XSetForeground(dpy, gc, alloc_pixel("#7a5c00"));
                    XFillRectangle(dpy, buf, gc, badge_label_x + pre.width,
                                   ty - font->ascent, (unsigned)hw, (unsigned)band_h);
                }
            }
            if (kh_row_in_sel_run(e)) {
                int band_h = font->ascent + (font->descent > 0 ? font->descent : 2);
                int rw = e->x + e->w - badge_label_x;
                sel_band_fill(buf, gc, badge_label_x, ty - font->ascent, rw, band_h);
            }
            draw_text_emoji(font, &col, badge_label_x, ty, draw_label);
            /* REAL, NEW 2026-09-05 (CLI_IO-CURSOR-AND-TEXT_AREA-
             * MULTILINE-EDITING-DESIGN.md, direct instruction: "i
             * think cli-io should still have a cursor") - a real
             * cursor bar at e->cursor's own actual position, not a
             * fake trailing glyph always at the end. Scoped to the
             * single-line (this branch) case only: `draw_label ==
             * shown_label` means the text was NOT ellipsis-clipped
             * above, so the substring-width measurement below is
             * still measuring the real, on-screen string - a clipped
             * cli_io (rare; only very long typed text in a narrow
             * box) skips the cursor draw rather than show it at a
             * wrong position. The word-wrapped (rows>1) case above
             * does not get a cursor bar yet - real multi-row cursor
             * positioning is exactly the harder half of work this
             * plan hands to <text_area>, not silently guessed at
             * here for cli_io. */
            if (strcmp(e->tag, "cli_io") == 0 && cli_io_armed) g_cliw_font = NULL;
            if (strcmp(e->tag, "cli_io") == 0 && cli_io_armed && draw_label == shown_label) {
                int label_len = (int)strlen(e->label);
                int cursor_off = label_len + e->cursor;
                if (cursor_off < 0) cursor_off = 0;
                if (cursor_off > (int)strlen(shown_label)) cursor_off = (int)strlen(shown_label);
                XGlyphInfo pre_ext;
                XftTextExtentsUtf8(dpy, font, (const FcChar8 *)shown_label, cursor_off, &pre_ext);
                int cx = badge_label_x + pre_ext.width;
                int cy0 = ty - font->ascent;
                int cy1 = ty + (font->descent > 0 ? font->descent : 2);
                XSetForeground(dpy, gc, alloc_pixel(e->style.has_fg_color ? e->style.fg_color : default_fg));
                XDrawLine(dpy, buf, gc, cx, cy0, cx, cy1);
            }
        }
        XftColorFree(dpy, DefaultVisual(dpy, screen), cmap, &col);
    }
    /* Badge draws LAST - see the big comment above. For sprite tiles,
     * position it in the real ~16px row-gap ABOVE the tile (matching
     * khtpm_hq_render.c's own live-verified fix, "i think they should go
     * above the tile, not on it") with a solid backing chip for
     * contrast against any sprite color; non-sprite elements keep the
     * original inline position. REAL, NEW 2026-09-04 - swatch tiles
     * (small color squares without sprites, class="swatch") also get
     * the badge positioned ABOVE the tile, not overlapping it, for
     * readability - was previously gated on the (permanently
     * unreachable) swatch-picker window-class flag, so it never fired
     * for the real live taskbar-settings-pal.xhtpm window. */
    if ((e->nav_index > 0 || elem_has_class(e, "nav-zero")) && nav_badge_font) {      /* nav-zero (2026-11-15) */
        int focused = (e->nav_index > 0 ? e->nav_index == g_focus_nav : (g_focus_zero && g_focus_nav == 0));
        /* REAL FIX 2026-09-05, direct live report ("[the text_area
         * nav badge] is in middle of page and not top") - the badge y
         * is vertically CENTERED in the element, which reads fine for a
         * ~24px row (<item>, a label) but for a TALL box (a <text_area>
         * editor, h can be hundreds of px) dumps "[ ]6." dead-center
         * over the empty content area. Top-pin the badge for any box
         * clearly taller than a couple of text rows - a multi-line
         * field's nav marker belongs at its top-left corner, like every
         * real editor's own "you are here" cue. */
        int numy;
        if (strcmp(e->tag, "text_area") == 0 || e->h > scaled(48))
            numy = e->y + nav_badge_font->ascent + 3;
        else
            numy = e->y + (e->h + nav_badge_font->ascent - nav_badge_font->descent) / 2;
        int is_swatch_tile = elem_has_class(e, "swatch") || elem_has_class(e, "pal-tile");
        int chip_drawn = 0; /* REAL FIX 2026-09-05, direct live report ("nav on [ ]2 <username> and timestamp proves it") - see this block's final `if (!chip_drawn)` for the real story: the "every badge gets a chip" claim from 2026-09-04 (below) was wrong. A SHORT dock-cell WITH a sprite (a taskbar avatar badge, h<64 so it misses the tall-sprite chip, y<16 so it misses the above-tile chip) fell through all three branches - the general chip was gated `!e->sprite[0]`, so it never ran either. Tracking chip_drawn and falling back to the general inline chip whenever NONE of the special-position branches actually drew one closes that gap for real, instead of re-guessing another special case. */
        if (e->sprite[0] && e->h >= 64) {
            /* REAL FIX 2026-09-02 - tall sprite rows (scrolllist) have
             * room INSIDE the box; drawing the chip above e->y painted
             * it onto the previous text line. Palettes tiles stay on
             * the old above-tile path (h < 64). */
            int chip_pad = 1;
            int numy_above = e->y + nav_badge_font->ascent + 3;
            int chip_x0 = e->x - chip_pad;
            int chip_y0 = numy_above - nav_badge_font->ascent - chip_pad;
            int chip_w = nav_badge_ext.width + 2 * chip_pad;
            int chip_h = nav_badge_font->ascent + nav_badge_font->descent + 2 * chip_pad;
            numy = numy_above;
            label_x = e->x;
            XSetForeground(dpy, gc, alloc_pixel("#141414"));
            XFillRectangle(dpy, buf, gc, chip_x0, chip_y0, (unsigned)chip_w, (unsigned)chip_h);
            chip_drawn = 1;
        } else if ((e->sprite[0] || is_swatch_tile) && e->y >= 16 && !elem_has_class(e, "dock-cell") &&
                   !elem_has_class(e, "dropdown-child") &&
                   !elem_has_class(e, "sprite-inline")) { /* sprite-inline rows keep the inline chip; REAL FIX 2026-09-23 (bug_bounty.md "tax_robot nav badge missing") - dropdown-child rows (khtpm_core_render.c's dock-menu popup, layout_dock_bar()'s stacking loop) pack with ZERO vertical gap exactly like dock-cell rows already excluded above on 2026-09-15, but that exclusion never covered this newer row class - a dropdown-child WITH a real (even if unloadable, e.g. tax_robot's sprite path pointing at a pal dir with no sprite.csv) e->sprite path fell into this above-tile bleed branch, shifting its badge chip up into the PREVIOUS row's box where it visually vanished. Every dropdown row shares this zero-gap packing, so exclude the whole class the same way dock-cell already is. */
            /* Sprite tiles and swatch-picker tiles: draw badge ABOVE the tile
             * with a dark backing chip for contrast.
             *
             * REAL FIX 2026-09-15, direct live report ("navigating the
             * bottom tb and pager, it jumps index after a while and
             * also the pager elements disappeared... pc-hq's same
             * bottom tb pager work fine"): reproduced live - opening
             * the dock's second row (a real sprite-bearing dock-cell
             * at y=45, e->y>=16) made THIS branch fire and draw its
             * badge ABOVE the tile (numy_above = e->y - gap_margin -
             * descent), landing back inside ROW 1's own box - the
             * dock strip packs rows with ZERO vertical gap
             * (DOCK_BAR_H per row, no margin), unlike the swatch/
             * palette grids this branch was written for, which DO
             * have real vertical spacing between rows for an
             * above-tile badge to sit in. Every row-2+ dock-cell's
             * own badge bled up into the row above it, visually
             * "stealing" that space while row 2 itself looked
             * unnumbered - not a nav-index bug at all (the underlying
             * data, read straight from the frame file, was always
             * correct: sequential 17..35, row 2 genuinely at y=45).
             * The "+/- pager disappeared" half of the same report was
             * this same misdraw pushing the badge chip (and the real
             * separator line drawn right after) into row 1's paint
             * pass, visually burying the pager off in the noise - the
             * pager's own real Elem/frame-file entry was never
             * actually missing (confirmed live: still present, still
             * numbered, in every dump taken). dock-cell rows exclude
             * themselves from this branch and fall through to the
             * general inline chip below instead, matching row 1's own
             * already-correct placement. */
            int chip_pad = 1;
            int gap_margin = 2;
            int numy_above = e->y - gap_margin - nav_badge_font->descent;
            int chip_x0 = e->x - chip_pad;
            int chip_y0 = numy_above - nav_badge_font->ascent - chip_pad;
            int chip_w = nav_badge_ext.width + 2 * chip_pad;
            int chip_h = nav_badge_font->ascent + nav_badge_font->descent + 2 * chip_pad;
            numy = numy_above;
            label_x = e->x;
            XSetForeground(dpy, gc, alloc_pixel("#141414"));
            XFillRectangle(dpy, buf, gc, chip_x0, chip_y0, (unsigned)chip_w, (unsigned)chip_h);
            chip_drawn = 1;
        }
        /* Sprite tiles and swatch tiles draw the badge on the dark #141414 backing chip
         * above (not on the tile's own bg), so it always needs the
         * light color - badge_contrast_color() would otherwise read the
         * tile's own bg and (wrongly) pick an unreadable color. */
        /* TPMOS ASCII prefixes sit on a dark frame; tab/sidebar fills
         * here ate [^]/[>] via contrast-on-same-luma. Chip + fixed
         * glyph colors so the three-state cursor is always readable. */
        int draw_x = e->badge_align_left ? (e->x - (int)nav_badge_ext.width - scaled(4)) : label_x;
        if (!chip_drawn) {
            int chip_pad = 1;
            int chip_h = nav_badge_font->ascent + nav_badge_font->descent + 2 * chip_pad;
            int chip_y0 = numy - nav_badge_font->ascent - chip_pad;
            XSetForeground(dpy, gc, alloc_pixel("#141414"));
            XFillRectangle(dpy, buf, gc, draw_x - chip_pad, chip_y0,
                           (unsigned)(nav_badge_ext.width + 2 * chip_pad), (unsigned)chip_h);
        }
        {
            /* REAL FIX 2026-09-04, direct live report ("some nav
             * numbers get blacked out... 2,4,6&7... this also
             * happens in tb and other windows"). Confirmed the bug is
             * systemic, not swatch-specific: EVERY badge in this
             * function is drawn on a fixed dark #141414 backing chip -
             * the tall-sprite branch draws its own chip, the sprite/
             * swatch-tile branch draws its own chip, and this
             * function's own FINAL, GENERAL branch (right above, `if
             * (!e->sprite[0] && !is_swatch_tile) { ... XFillRectangle
             * ... }`) draws the identical chip UNCONDITIONALLY for
             * every other element - a plain <item>/<tab>/dock-cell,
             * no position or style gate at all. There is no code path
             * left where a badge is drawn WITHOUT this chip. So
             * badge_contrast_color()/badge_focus_color() - which pick
             * a DARK color specifically for a LIGHT element background
             * (`luma > 140 -> "#000000"`/`"#7a1a00"`) - were always
             * computing contrast against the wrong surface: the
             * element's own bg, never the dark chip the text actually
             * sits on. Any element anywhere in the house with a
             * light/bright own bg-color (a themed dock cell, a light
             * row, etc.) hit the exact same invisible-badge bug the
             * swatch tiles did, just via the general branch instead of
             * the swatch-specific one. Fix: since a dark chip is now
             * confirmed universal, every badge (focused or not, sprite
             * or not, swatch or not) uses the same two fixed colors
             * every other branch already used correctly - no per-
             * element contrast calculation needed anywhere. */
            const char *badge_fg = "#cccccc";
            if (nav_badge[1] == '^') badge_fg = "#ffd24a";
            else if (nav_badge[1] == '>') badge_fg = g_theme_accent;
            else if (focused) badge_fg = g_theme_accent;
            XftColor numcol = xft_color(badge_fg);
            XftDrawStringUtf8(xftdraw_buf, &numcol, nav_badge_font, draw_x, numy, (const FcChar8 *)nav_badge, (int)strlen(nav_badge));
            XftColorFree(dpy, DefaultVisual(dpy, screen), cmap, &numcol);
        }
        /* REAL FIX 2026-08-25 (live report, corrupted badge rendering) -
         * nav_badge_font is now the shared cache added earlier this pass
         * (same contract as font_for() above: caller must NOT close it).
         * This XftFontClose() used to run after EVERY element's badge
         * draw, closing the very handle the cache had just stored for
         * reuse - the next element to hit the cache-hit branch got a
         * dangling XftFont*, corrupting every badge after the first. */
    }
}

/* 2026-12-23 (owner: co-lab "looks weird, it is the format"): the ONE draw entry. A row of a <scrolllist class="clip-rows"> that straddles the band edge carries clip_y/clip_h (set by
 * layout_scroll_region); its drawing is clipped to [clip_y, clip_y + clip_h) so a long wrapped message shows only the lines inside the band and never paints over the toolbar above or
 * the composer below. Both X and Xft drawing are clipped, and the clip is cleared right after, so nothing else is affected. clip_h == 0 (the default) is the old path, byte for byte. */
static void draw_elem(Elem *e, int hover_id_hash) {
    g_swirl_letters = e && elem_has_class(e, "swirl-letters");
    int clip_y = 0, clip_h = 0;
    for (int i = 0; i < e->n_classes; i++) if (!strncmp(e->classes[i], "kclip=", 6)) { sscanf(e->classes[i] + 6, "%d:%d", &clip_y, &clip_h); break; }
    if (clip_y > 0 && clip_h > 0 && e->y > -90000 && e->w > 0) {
        XRectangle r;
        int rx = e->x < 0 ? 0 : e->x;
        r.x = (short)rx; r.y = (short)clip_y; r.width = (unsigned short)(e->w + (e->x < 0 ? e->x : 0)); r.height = (unsigned short)clip_h;
        XSetClipRectangles(dpy, gc, 0, 0, &r, 1, YXBanded);
        XftDrawSetClipRectangles(xftdraw_buf, 0, 0, &r, 1);
        draw_elem_inner(e, hover_id_hash);
        XSetClipMask(dpy, gc, None);
        XftDrawSetClip(xftdraw_buf, NULL);
        return;
    }
    draw_elem_inner(e, hover_id_hash);
}

/* absolute-positioned children (a floating block-title) are painted in
 * a later pass than their parent - this walk draws non-title children
 * first, titles last, matching db-hq's own real design intent. */
static void render_tree(Elem *e, int depth) {
    if (depth == 0) draw_elem(e, 0);
    for (int i = 0; i < e->n_children; i++) {
        Elem *c = e->children[i];
        if (strcmp(c->tag, "title") == 0) continue; /* deferred */
        if (strcmp(c->tag, "module") == 0) continue; /* pure config, never visual */
        /* REAL, NEW 2026-09-03 - a real, generic dropdown ("Menu"
         * request, "work for all layouts"): class="dropdown-child"
         * defers to the SAME end-of-list pass <title> already uses,
         * so a dropdown always draws on top of every sibling that
         * comes after its trigger in the tree, regardless of where
         * the trigger itself sits - reusing this file's own already-
         * proven "draw this later" mechanism instead of inventing a
         * second one. Real layout (khtpm_core_render.c) still decides
         * WHERE it draws (or off-screen, when closed) - this only
         * decides WHEN, in draw order. */
        if (elem_has_class(c, "dropdown-child")) continue; /* deferred */
        draw_elem(c, 0);
        render_tree(c, depth + 1);
    }
    for (int i = 0; i < e->n_children; i++) {
        Elem *c = e->children[i];
        if (strcmp(c->tag, "title") == 0) draw_elem(c, 0);
        else if (elem_has_class(c, "dropdown-child")) { draw_elem(c, 0); render_tree(c, depth + 1); }
    }
}
