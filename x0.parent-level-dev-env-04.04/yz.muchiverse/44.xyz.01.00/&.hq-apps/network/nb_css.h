#ifndef NB_CSS_H
#define NB_CSS_H

#include "nb_dom.h"

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* nb_css.c — a browser-flavoured *subset* of CSS for the NB-JS worker.
 * Parses stylesheet/`<style>` text into a flat rule list and resolves a
 * deliberately small computed-style surface per element. The COMPLETE
 * property list, the contract around it, and the maintenance rule for
 * adding one live in nb_css.c, directly above the prop_id table - read
 * that comment before touching anything here; it is the module's law.
 *
 * Selector matching covers element, #id, .cls, `*`, descendant
 * combinator (space) and comma lists; attribute selectors and pseudo-
 * classes are tolerated (stripped) rather than evaluated. @media rules
 * are real since 2026-11-04 (nb_css_parse_vp(); viewport_px <= 0 skips
 * every block, exactly as before). Cascade: source order with the
 * standard id/class/type specificity triple - matching declarations
 * override only when the new rule is more specific or appears later;
 * !important bumps a rule above non-important ones. Inline
 * `style="..."` (passed separately) always wins. There is no inheritance
 * of any property. Units: px and bare numbers; %/em/rem are ignored.
 * This module has zero JS/engine deps so the headless suite can link it
 * directly (tests/nb_css_props_test.sh does).
 */

typedef struct NbCssRule {
    char *selector;         /* raw selector text (may be a comma list) */
    char *decls;            /* raw declaration block text (may be empty) */
    int imp;                /* 1 if any declaration carries !important */
    int n_id, n_cls, n_type;/* specificity triple (summed over the list) */
} NbCssRule;

/* @font-face rule (2026-10-22). Minimal: font-family, src, font-weight, font-style. */
typedef struct {
    char font_family[64];
    char src[256];
    int font_weight;  /* 400 normal, 700 bold, etc. */
    int font_style;   /* 0 normal, 1 italic, 2 oblique */
    unsigned char *font_data;
    size_t font_data_len;
} NbFontFace;

typedef struct NbCss {
    NbCssRule *r;
    size_t nr, cap;
    /* resolve cache (2026-12-11): entries are { const NbNode *el;
     * uint64_t hash; NbCssStyle st; } - see nb_css_resolve. Void here
     * because NbCssStyle is defined below. */
    void *resolve_cache;
    size_t resolve_cache_len, resolve_cache_cap;
    /* The viewport this sheet is being evaluated for, in CSS px, set by
     * nb_css_parse_vp(). 0 means "no viewport known", and then @media blocks
     * are SKIPPED exactly as they were before 2026-11-04 - a media query
     * cannot fire without a width, and a wrong guess would change layout.
     * Only nb_css_parse_vp() ever sets it; nb_css_parse() leaves it 0. */
    int viewport_px;
    /* @font-face rules (2026-10-22). Up to 8 fonts. */
    int font_face_count;
    struct {
        char font_family[64];
        char src[256];
        int font_weight;    /* 400 normal, 700 bold, etc. */
        int font_style;     /* 0 normal, 1 italic, 2 oblique */
        unsigned char *font_data;
        size_t font_data_len;
    } font_faces[8];
} NbCss;

/* Resolved computed style for one element (the properties we model). */
typedef struct NbCssStyle {
    char display[16];       /* "none" if display:none, else "" (default shown) */
    char visibility[16];    /* "hidden" if visibility:hidden, else "" */
    char opacity[16];       /* normalized string (e.g. "0.5"), else "" (=1) */
    double width, height;   /* CSS px when declared, else 0 */
    int has_width, has_height;
    double max_width;       /* CSS px when declared, else 0 (clamps used width) */
    int has_max_width;
    double min_height;      /* CSS px when declared, else 0 (floor for used height) */
    int has_min_height;
    /* FLEX, G2.3 steps 6.2/6.3 (2026-10-19). Mirrors the renderer's own
     * shared CSS layer (khtpm_css_parser.h:42-45 has exactly these four,
     * with has_/value pairs and the same meanings) rather than inventing a
     * second vocabulary - CENTROID_GOLD_STD §1a: share the shape, do not
     * write a private copy of the idea. The worker originally had none of
     * these, which is why a flex div laid its children out vertically: the
     * model had no horizontal axis at all (layout_xy() ended `*out_x = 0`).
     *
     * has_display_flex is DELIBERATELY separate from display[16] above:
     * display keeps the raw keyword for getComputedStyle, while these are
     * the typed values layout reads. Same split the renderer makes. */
    int has_display_flex, display_flex;      /* 1 flex, 2 grid */
    int writing_vertical;                  /* writing-mode: vertical-* (flex main axis becomes vertical) */
    int has_flex_direction, flex_row;        /* 1=row, 0=column. CSS default (like the
                                              * renderer's model) is ROW, so layout must
                                              * treat "no direction set" as row, NOT column:
                                              * only an explicit column is vertical. */
    int has_flex_grow; double flex_grow;     /* weight for remaining main-axis space */
    int has_grid_template_columns, grid_cols;
    int grid_col_w[8];
    /* Box model (2026-10-14, G2.1). These existed NOWHERE before: the
     * resolver had no fields for them, so a declared padding/margin was
     * silently dropped and layout_xy could not offset a child from its
     * parent. That is why the G2-a fixture's `#d1 { padding: 10px }` had
     * no effect and every y came back 0 - the walk was correct, the BOX
     * MODEL underneath it did not exist. Only the shorthand's first
     * (top) value is modelled, which is all a single-number declaration
     * carries; `padding: 1px 2px` parses its first component. */
    double pad_top, pad_bottom, mar_top, mar_bottom;
    int has_pad_top, has_pad_bottom, has_mar_top, has_mar_bottom;
    /* Horizontal box edges (2026-12-10): the SAME shorthand-first-value
       convention as the vertical pair; needed for float packing and
       flex-row sibling displacement (margin-right on the WPT flex
       containers). Single-value declarations only, like the verticals. */
    double pad_left, pad_right, mar_left, mar_right;
    int has_pad_left, has_pad_right, has_mar_left, has_mar_right;
    /* float / flex-wrap / align-content (2026-12-10): typed values for
       the modeled layout (layout_xy float packing + wrapped flex lines). */
    int has_float_left;                  /* float: left */
    int has_flex_wrap;                   /* flex-wrap: wrap */
    int flex_wrap_reverse;               /* flex-wrap: wrap-reverse */
    int align_content;                   /* 0 unset/stretch default, 1 flex-start, 2 flex-end, 3 center,
                                            4 space-between, 5 space-around, 6 space-evenly, 7 start(=flex-start), 8 end(=flex-end) */
    /* Position (2026-10-21). Mirrors khtpm_css_parser.h: position_absolute,
     * position_fixed, top, left, z_index. Used by layout_xy() for
     * fixed/absolute positioning. */
    int has_position;       int position_absolute;  /* 0=static/relative, 1=absolute */
    int position_fixed;     /* 1=fixed (viewport-relative), 0=absolute/relative */
    int has_top;            double top;    /* px, signed */
    int has_left;           double left;   /* px, signed */
    int has_z_index;        int z_index;   /* stacking context */
    /* font-family (2026-10-22). Resolved font-family for @font-face resolution. */
    char font_family[64];
    double font_size;       /* px when declared (em basis for computed resolution) */
    int has_font_size;
    /* Grid placement raw declaration text (2026-12-10): carried verbatim
     * (trimmed, lowercased value tails are the caller's job to normalize)
     * so getComputedStyle can expand shorthands per spec. Empty = unset. */
    char grid_area[256], grid_row[256], grid_column[256];
    char grid_row_start[160], grid_row_end[160], grid_column_start[160], grid_column_end[160];
    char grid_auto_flow[64];
    int has_grid_area, has_grid_row, has_grid_column;
    int has_grid_row_start, has_grid_row_end, has_grid_column_start, has_grid_column_end;
    int has_grid_auto_flow;
    /* background-color raw text (2026-12-10): serialized at the computed
       style layer (rgb() comma form). Empty = unset (initial transparent). */
    char background_color[96];
    int has_background_color;
} NbCssStyle;

/* Parse CSS text into a fresh NbCss (never NULL; rules may be 0). Free with
 * nb_css_free. `text` need not be NUL-terminated (len given). */
NbCss *nb_css_parse(const char *text, size_t len);

/* Same, but evaluated for a viewport of `viewport_px` CSS px, so @media
 * blocks whose query matches become real rules (G2.5, 2026-11-04). The
 * supported prelude grammar is deliberately only what real pages write:
 *   [only|all|screen] [and] (min-width: N) [and] (max-width: N) [and] (width: N)
 * with N in px, em or rem (1em = 16px) and top-level commas as OR. A prelude
 * naming anything else (print, orientation, prefers-*, a `not`) does NOT
 * match: a rule that never fires is a missing nicety, while a rule that fires
 * wrongly changes layout. Nested @media is evaluated recursively, in source
 * order, so the sheet's cascade order is preserved. viewport_px <= 0 behaves
 * exactly like nb_css_parse() - every @media block is skipped. */
NbCss *nb_css_parse_vp(const char *text, size_t len, int viewport_px);

/* Resolve the computed style for `el`. `inline_style` is the element's
 * `style` attribute value (may be NULL/empty) and — matching browsers —
 * overrides every stylesheet rule. `css` may be NULL. */
void nb_css_resolve(const NbCss *css, const NbNode *el,
                    const char *inline_style, NbCssStyle *out);

/* True when `el` (or any ancestor) computes to display:none / hidden. */
int nb_css_hidden(const NbCss *css, const NbNode *el);

/* Generic cascade lookup for getComputedStyle (2026-12-12): the winning
 * raw declared value of `prop` (kebab-case, or a --custom property) for
 * `el` across stylesheets + inline style, using the same scoring as
 * nb_css_resolve (specificity+order, !important +3e9, inline base 4e9).
 * Shorthand declarations expand to their longhands (margin/padding/
 * inset/border-width|style|color 1-4 values, overflow, gap). `prop`
 * may itself be a shorthand name, which then matches only identical
 * declarations. Returns 1 and copies the trimmed value (without a
 * trailing !important) when found. */
int nb_css_declared(const NbCss *css, const NbNode *el,
                    const char *inline_style, const char *prop,
                    char *out, size_t cap);

void nb_css_free(NbCss *css);

#ifdef __cplusplus
}
#endif

#endif /* NB_CSS_H */