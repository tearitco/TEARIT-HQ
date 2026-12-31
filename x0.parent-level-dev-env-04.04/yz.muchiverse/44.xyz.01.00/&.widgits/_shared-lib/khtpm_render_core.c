/* khtpm_render_core.c — Stage 2a of the khtpm merge (au11-hq/
 * khtpm-merge-how2.md), 2026-08-16. Canonical source for the pieces of
 * the Elem/parse_chtpm() rendering model that are genuinely
 * byte-identical or functionally identical across the 3 apps that
 * actually share this architecture:
 *   khtpm_hq_render.c (db-hq), khtpm_events_hq_render.c (events-hq),
 *   chat_hai_hq_render.c (chat-hai).
 *
 * REAL FIX 2026-08-16, direct correction ("we try not to use headers
 * cept from cross os shims"): this was originally written as a .h with
 * `static inline` functions - a NEW in-house header, which this house
 * avoids (checked the real reference, 1.TPMOS_c_+rmmp.0103.0001/
 * projects/wraith-alpha/ops/*.c - zero in-house headers anywhere, only
 * system headers, with `#ifdef _WIN32 ... #else #include <unistd.h>
 * #endif`-shaped blocks being the one legitimate exception). Converted
 * to a plain .c file with NO include guard, meant to be pulled in via a
 * direct `#include "khtpm_render_core.c"` (yes, a .c file, not a
 * separate compiled+linked translation unit) - this is the only way to
 * share a real struct definition + real functions across multiple
 * standalone binaries without introducing a header. Functions stay
 * `static` (correct here, not just habit - each consumer text-includes
 * this file into its OWN translation unit, so `static` keeps these
 * symbols private to each resulting binary, exactly as if they'd been
 * hand-duplicated - which is the whole point).
 *
 * Real, verified overlap only (not assumed) - see local-2do-15.txt's own
 * "Stage 2 real-architecture finding" entry for how each piece here was
 * checked before being moved:
 *   - Elem struct: db-hq/chat-hai were already identical (incl. onclick/
 *     parent); events-hq's was a strict subset (never used those two
 *     fields) - the fuller struct here is a safe superset, not a
 *     behavior change for events-hq.
 *   - MAX_CHILDREN: was 32 in events-hq, 64 in db-hq/chat-hai - unified
 *     on 64 (more headroom, not a behavior change).
 *   - hit_test(): was BYTE-IDENTICAL across all 3 already (pure Elem
 *     geometry, zero X11/global dependency).
 *   - find_by_tag()/find_by_id(): functionally identical (whitespace
 *     differences only).
 *
 * Scope note: draw_elem()/render_tree() are NOT here yet (Stage 2b,
 * deferred) - they depend on each app's own dpy/screen/buf/gc/
 * xftdraw_buf/cmap X11 globals, and matching those exactly across all 3
 * files needs its own real verification pass before sharing, per
 * khtpm-merge-how2.md's own caution on this class of coupling.
 *
 * Real single-binary end goal (per direct instruction, confirmed
 * 2026-08-16 - wraith_parser_alpha.+x IS the standard: one generic
 * binary, argv[1] = .chtpm path, project.pdl resolved from convention,
 * ZERO per-app hardcoded C logic): db-hq/events-hq/chat-hai each still
 * have real, different, hardcoded business logic in C today (chat-hai's
 * session/ledger loading, events-hq's event.ir.pdl page/command
 * parsing, db-hq's common_events listing) - none of that is data-driven
 * yet, so they're still 3 separate binaries for now. This file is the
 * real-.c-sharing step BEFORE that bigger, separately-planned
 * single-binary migration - see local-2do-15.txt.
 *
 * Convention: same directory as khtpm_css_parser.c/.h and
 * stb_image_write.h (see README.md) - source-of-truth only, NOT a shared
 * runtime include path. Each consumer's build_*.sh copies this file into
 * its own ops/ dir before compiling (same `cp` shape as the other files
 * here), then the consumer's own .c does `#include "khtpm_render_core.c"`
 * - NOT added to the $CC command line as a separate translation unit
 * (unlike khtpm_css_parser.c, which IS compiled+linked separately - this
 * file is text-included instead, specifically to avoid needing a header
 * for the struct definition). Add a
 * `cp "$SHARED/khtpm_render_core.c" khtpm_render_core.c` line to any new
 * consumer's build script - don't hand-copy this file again. */

#include <string.h>
#include <stdio.h>

/* was 64, then 320. 320 was itself the browser's ceiling once the pool
 * stopped being the limiter: the network browser's content <scrolllist>
 * holds one child per visible content row, and at 320 children a
 * 682-row article lost 364 of its rows (measured 2026-10-12, now
 * reported as [WARN] children overflow instead of vanishing). 1024 puts
 * the ceiling above the manager's own projection cap for a big page
 * (content_count 683 on the 1500-paragraph fixture).
 *
 * WHAT IT COSTS, measured not guessed: this array is inline in Elem, so
 * every element grows by 8 bytes per slot - Elem goes 29,408 -> 35,040
 * bytes, and elem_new() memsets sizeof(Elem) per element. Measured on a
 * FRESH renderer process: VmSize 173,828 kB, VmRSS 19,636 kB on the small
 * article fixture (73 elements in use). The 683-row page peaks higher, but
 * that peak is reached by allocating elements, not by the array being
 * bigger - a window that uses 40 rows commits the same pages it always
 * did.
 *
 * The alternative - a growable child list - would remove the ceiling for
 * good instead of moving it, at the cost of one pointer chase per child
 * on every layout, hit-test and draw pass. Not taken unilaterally. */
#define MAX_CHILDREN 1024

typedef struct Elem {
    char tag[32];
    char id[64];
    char classes[CSS_MAX_CLASSES][32];
    int n_classes;
    /* REAL FIX 2026-09-23, direct live report (co-lab-hai long agent
     * posts clipping): the actual root cause was NOT missing word-wrap -
     * a generic wrap for any <text>/<item> row tall enough to need it
     * already existed house-wide since 2026-08-16/2026-09-03 (see
     * wrap_line_count()/scroll_row_span() in this file's own siblings).
     * The real cut point was upstream of wrap entirely: this field's
     * old 256-byte size truncated a long ${pend_msg}/${msg.text} token
     * substitution before the wrap logic ever saw the full string.
     * colab_hai_manager.c itself keeps up to ~2048 bytes per real
     * conversation line - sized to match, same reasoning as the
     * 2026-08-16 action[] bump just below (grep-confirmed no fixed-256
     * assumption reads this field elsewhere; every real site already
     * uses sizeof(e->label)). */
    char label[2048];
    /* REAL, NEW 2026-10-08 (inline clickable spans, phase 2 step 1) -
     * OPTIONAL inline segment payload on a <text> element. Additive by
     * construction: empty (the default, and the case for every existing
     * element in the house) means the element draws exactly as it always
     * has, from `label`. Nothing switches on a new tag, so the ~137
     * tag-dispatch sites are untouched.
     *
     * Encoding is mandatory and was ambiguous in the first draft:
     *   segments joined by \x1E (record separator)
     *   the three fields inside a segment by \x1F
     * Using one byte for both makes the stream unparseable - a 3-segment
     * group then emits 8 separators with no way to find a segment
     * boundary. See 2026-10-07-INLINE-SPANS-DESIGN.md.
     * Sizes are deliberately generous: a paragraph with two links runs to
     * a few hundred bytes once URLs are shell-quoted into the payload. */
    char segments[8192];
    /* INLINE TABLE COLUMNS (2026-10-09): positional cell payload for
     * equal-column table rows. Cells joined by \x1F (no kinds/urls -
     * plain text per cell, same escaping contract as segments: the
     * template splice escapes, apply_attr decodes). Empty cells are
     * significant (column i must mean the same column in every row),
     * so a trailing delimiter still opens a column. Rows without this
     * attribute draw from `label` exactly as before. */
    char cells[8192];
    /* TABLE COMPUTED WIDTHS (2026-10-11): per-column code-point width
     * maxima of this row's table run ("n0,n1,...", one number per
     * column), computed by the projector where the whole table is in
     * memory. The draw path paints deserialized tmp Elems (parent ==
     * NULL), so no sibling scan can ever work there - the maxima ride
     * the row like cells= itself. Empty (default) means the equal
     * split; arity or total mismatch also falls back, so stale or
     * hostile values degrade to the old grid, never to garbage. */
    char ccounts[512];
    /* REAL FIX 2026-08-16 (found live building khtpm_core_render.c,
     * Stage 2c proof): 64 was too small for a real objects.pdl-style
     * action= shell command (e.g. ava's real "Play" action is 200+
     * chars) - silently truncated mid-string, producing a malformed
     * command (an unterminated quote, confirmed live: "sh: Unterminated
     * quoted string"). db-hq/chat-hai only ever WRITE this field today,
     * never read it (grep-confirmed before bumping this) - safe size
     * increase, not a behavior change for them.
     *
     * REAL BUG FIX 2026-08-25, same bug class recurring - bookmarks'
     * own New+ postcmd (self path + consumed-newplus + house path + pal
     * path, each single-quoted per the &-in-path fix, this house's own
     * paths run 200+ bytes each with emoji dir names) measured 913
     * bytes and got silently truncated at 512, corrupting the trailing
     * argument and quote - New+ looked like it did nothing, no error
     * (same class of silent failure the 64->512 bump's own header
     * describes). 512 was already known to be an arbitrary "should be
     * plenty" guess, not a measured bound - bumped again, this time with
     * real headroom for this house's own long emoji-path convention
     * rather than waiting for the next consumer to hit the ceiling. */
    char onclick[1536];
    /* REAL, NEW 2026-08-24 (direct request: palettes must be "a matrix of
     * png render emojis ... like clock in toolbar or bookstack") - sprite=
     * attribute holds the path to a sprite DIRECTORY whose sprite.csv is
     * the real RGBA texture (emoji_gen_atlas.+x/emoji_xtract.+x pipeline,
     * same proven mechanism as the toolbar's own clock-face build_uid
     * glyph - see khtpm_strip_parser.c's tab_sprite()/blit_tab_sprite(),
     * which hq_render ports). Empty = plain text element, zero behavior
     * change for every existing consumer of this shared core. */
    char sprite[256];
    int active;   /* tab active / sidebar item selected */
    int nav_index; /* wraith-alpha-standard index nav: 1-based sequential
                     * number assigned to every interactive element each
                     * redraw; 0 = not navigable. Ported from
                     * wraith_parser_alpha.c's own digit_accum/do_jump/
                     * display_num convention. */
    /* REAL, NEW 2026-08-25 (live report: palettes' own scroll-arrow
     * badges ran off the right edge of the screen - they're tiny
     * (track-width) elements pinned at the window's own right edge, so
     * draw_elem()'s normal inline-right badge position had nowhere to
     * go. A real, generic capability (any narrow/edge-pinned element
     * could hit the same problem), not a palettes-only hack: when set,
     * draw_elem() ends the badge text AT the element's own left edge
     * instead of starting it at the label position and growing right.
     * Default 0 = every existing consumer's behavior is unchanged. */
    int badge_align_left;
    /* REAL, NEW 2026-08-31 (xperiments/khtpm-generic-dispatch-design.md
     * §5, generic capability #2, direct instruction: "see existing
     * chtpm parser std format... can khtpm parser be more similar?") -
     * ported directly from 1.TPMOS_c_+rmmp.0103.0001/pieces/chtpm/
     * plugins/chtpm_parser.c's own real, generic `<cli_io>` fields
     * (UIElement.input_buffer/target_id) - a real, generic, tag="cli_io"
     * text-input element every khtpm app can use with ZERO per-app C:
     * printable keys append to input_buffer while armed, target_id
     * (falls back to id) keys the real, generic per-window
     * cli_io_state.txt line this value live-syncs to, matching the
     * reference's own real "target_id-keyed gui_state.txt" design so
     * multiple cli_io fields in one window never collide. Empty/unused
     * = zero behavior change for every existing consumer. */
    char input_buffer[2048];      /* what a typing line can hold (raised from 256, 2026-12-30) */
    char target_id[64];
    /* REAL, NEW 2026-09-04 - generic "Interact Mode" capability (ports
     * tpmos chtpm_parser_pal.c's own onClick="INTERACT"/active_index
     * dual-mode key routing, same terminology on purpose - see
     * g_interact_relay_on's own declaration comment in
     * khtpm_core_render.c). Comma-separated target file path(s) this
     * item forwards raw keys to WHILE it carries class="interact-active"
     * (a live, data-driven state from a projector - the class is what
     * arms/disarms it, not the click that requested engagement). Empty
     * for every item that isn't an Interact Mode trigger. */
    char relay[300];
    /* REAL, NEW 2026-09-04, direct live request ("can we add grey and
     * brown to swatch colors... that shouldn't be hardcoded, should
     * be from layout/module") - a generic `bg="${var}"` attribute
     * (apply_attr(), khtpm_core_render.c): a hex color string a
     * manager/projector can publish per-element, applied in draw_elem()
     * (khtpm_draw_core.c) as an override on top of whatever CSS already
     * computed - lets a real DATA-DRIVEN color (not a fixed compile-
     * time CSS class) drive an element's background. Empty for every
     * element that doesn't set it - zero effect on anything existing. */
    char bg[16];
    /* REAL, NEW 2026-09-01 (live report: a long list of one-item-plus-
     * its-own-separate-delete-row pairs is real visual clutter - direct
     * instruction: "id like to add backspace to delete if possible,
     * instead of making all those delete spots") - a real, generic
     * second action any focused `<item>` can carry: Backspace runs
     * THIS instead of onclick, when set (see handle_key()'s own new
     * branch). Empty/unused = zero behavior change for every existing
     * consumer - nothing currently reads or sets this. */
    char backspace_action[1536];
    /* 2026-10-06 (direct request: "give the existing backspaces popup safeties"): optional confirm="Delete X?" on an <item>.
     * When set, Backspace does NOT run backspace_action at once: the renderer shows a confirm popup and runs it only on Enter or y;
     * any other key cancels. Empty = unchanged behaviour (items whose Backspace is a harmless toggle simply leave it unset). */
    char confirm[200];
    /* REAL, NEW 2026-09-01 (direct instruction: "build word-wrap/multi-
     * line/emoji into the generic cli_io first" - real generic
     * capability, not chat-hai-specific) - a real, generic <cli_io
     * rows="N"/> attribute (default 1, matching every existing single-
     * line consumer's real behavior unchanged): the number of real text
     * rows this field's own box should reserve, read by the layout
     * code that positions it (layout_fixed_rows_and_scrolllist()) so a
     * real multi-line composer actually gets a real taller box, not
     * just draw_elem()'s own real word-wrap with nowhere to put it. */
    int rows;
    /* REAL, NEW 2026-09-05 (08-roadmap/design-docs/CLI_IO-CURSOR-AND-
     * TEXT_AREA-MULTILINE-EDITING-DESIGN.md, direct instruction: "i
     * think cli-io should still have a cursor") - a real byte offset
     * into input_buffer, replacing the old append/backspace-at-the-
     * end-only editing. Set to strlen(input_buffer) when a cli_io is
     * armed (activate_focused()); moved by Left/Right/Home/End in
     * default_cli_io_handle_key(); insert/delete happen AT this
     * offset, not always at the end. This is the same primitive
     * text_area's own multi-line cursor logic will generalize from
     * (crossing embedded \n and visual post-wrap rows) - do not
     * duplicate a second cursor concept there. Threaded through the
     * frame serialize/reparse round trip (kh_serialize_frame_elem()/
     * kh_paint_frame_line()) same as every other live-typed field -
     * see those functions' own header comments for why that's
     * mandatory, not optional, for a field to actually reach the
     * screen. Zero effect on any element that isn't cli_io (stays 0,
     * unused). */
    int cursor;
    /* REAL, NEW 2026-09-05 (08-roadmap/design-docs/TEXT_AREA-SCROLL-
     * GUTTER-SELECTION-DESIGN.md, step 4/5 - "lets do the partial copy
     * out") - the fixed end of a text selection; `cursor` is the moving
     * end. Selection is [min(sel_anchor,cursor), max(...)).
     * `sel_anchor == cursor` means NO selection (a collapsed range,
     * the common bare-cursor case - works with the zero-init every
     * Elem already gets, no -1 sentinel needed). Shift+move sets
     * sel_anchor = cursor once (if not already selecting) then moves
     * cursor; any unshifted move collapses it (sel_anchor = cursor);
     * typing/paste/Backspace with a live selection replaces it;
     * Ctrl+C/X copy just the selected substring when one exists (else
     * fall back to the whole buffer). Threaded through the frame round
     * trip same as cursor - a plain int, no escaping. */
    int sel_anchor;
    /* REAL, NEW 2026-09-05 (08-roadmap/design-docs/CLI_IO-CURSOR-AND-
     * TEXT_AREA-MULTILINE-EDITING-DESIGN.md) - a real, generic
     * `<text_area>` element: a genuinely multi-line, cursor-addressable
     * text buffer, unlike cli_io (single-line, Enter submits). Real
     * `\n` characters are preserved exactly as typed - the renderer
     * word-wraps for DISPLAY only, at draw time, never mutating this
     * buffer to bake in a wrap break (see draw_elem()'s own text_area
     * branch). Much bigger than cli_io's input_buffer (256B, fine for
     * a chat line) since this is meant to hold real document content -
     * a large fixed cap, not dynamic, matching this codebase's general
     * style (see the design doc's own "explicitly not decided yet"
     * list for why fixed-vs-dynamic wasn't settled harder than this).
     * e->cursor (above) is shared with cli_io - same primitive,
     * generalized here to cross embedded \n and visual (post-wrap)
     * rows, not a second cursor concept. Empty for every element that
     * isn't text_area - zero effect on anything else. */
    /* the box's text is NOT in the Elem: it is a malloc'd buffer in g_kh_ta, found by key (kh_ta below), so it grows as
     * needed, costs nothing for other elements, and Elem copies and reparses keep it. */
    /* REAL, NEW 2026-09-05 (08-roadmap/design-docs/GRID-ELEMENT-DESIGN.md)
     * - a real `<grid>` element: one nav item for a whole spreadsheet-
     * shaped table, with its own internal 2D cursor instead of one nav
     * index per cell. Three real states: unarmed (plain nav item, all
     * four fields below unused/0), armed-navigating (`#` badge -
     * grid_cur_row/col move via arrows; grid_jump_buffer accumulates
     * letters/digits in either order, e.g. "a11" or "11a", resolved on
     * Enter), armed-editing (`^` badge - grid_edit_mode=1, the current
     * cell's text lives in grid_cell_buffer and is typed into using the
     * exact same single-line editing default_cli_io_handle_key() already
     * implements, just pointed at this buffer instead of input_buffer).
     * See the design doc's own "Decided" section for why `^` keeps its
     * existing house-wide "real text input is live here" meaning
     * (reserved for editing) while `#` is the new symbol for pure 2D
     * navigation. Threaded through the frame serialize/reparse round
     * trip (kh_serialize_frame_elem()/kh_paint_frame_line()) same as
     * every other live-typed field - grid_jump_buffer/grid_cell_buffer
     * need the same pipe escaping label just got (2026-09-05 fix) since
     * either could plausibly contain a literal '|'. Zero effect on any
     * element that isn't `<grid>`. */
    int grid_cur_row, grid_cur_col;
    int grid_edit_mode;
    char grid_jump_buffer[16];
    char grid_cell_buffer[256];
    /* REAL, NEW 2026-09-14 (network browser video V4 "Nav row with
     * play/pause + progress" request) - a real, generic `<bar>` element:
     * a progress/playhead strip. bar_value/bar_max are the same arbitrary
     * unit (both ints, e.g. centiseconds for a video player) - the fill
     * fraction is value/max, drawn by draw_elem()'s own bar branch. A bar
     * carrying an onclick= has it dispatched on click with any literal
     * `%FRAC` replaced by the 0.0..1.0 click fraction (see
     * activate_focused()'s own bar branch, khtpm_core_render.c) - a
     * generic click-to-seek that works for any app, not just video. Both
     * default 0 = draw_elem()'s generic chain is completely unchanged for
     * every existing element (this pairing has the max=0 no-fill guard). */
    int bar_value, bar_max;
    struct Elem *children[MAX_CHILDREN];
    int n_children;
    struct Elem *parent;
    /* computed layout, filled by each app's own layout_pass() */
    int x, y, w, h;
    CssStyle style;
} Elem;

/* GENERIC (2026-12-31, text-edit-hq Find scrolls to a match): <window text_top="N"> makes every <text_area> of this window
 * draw from logical line N (1-based), numbering its gutter from N. 0 or 1 = the top, as before. A window attribute, not an
 * element one: window attributes are read into globals on every parse, element attributes were lost on the way to the
 * drawn tree (2026-12-31). */
static int g_text_top = 0;

#include <stdlib.h>
#include <string.h>
#define KH_TA_MAX (256 * 1024)   /* one box; past this typing and loading stop (a redraw wraps the whole text) */
typedef struct { char key[128]; char *buf; size_t cap; int seeded; } KhTa;
static KhTa g_kh_ta[64];         /* one per <text_area> id this process has shown */
static KhTa *kh_ta_slot(const Elem *e) {
    static int n;
    if (!e || strcmp(e->tag, "text_area") != 0) return NULL;
    const char *key = e->target_id[0] ? e->target_id : e->id;
    for (int i = 0; i < n; i++) if (strncmp(g_kh_ta[i].key, key, sizeof(g_kh_ta[i].key) - 1) == 0) return &g_kh_ta[i];
    if (n >= (int)(sizeof(g_kh_ta) / sizeof(g_kh_ta[0]))) return NULL;
    char *b = calloc(1, 4096); if (!b) return NULL;
    snprintf(g_kh_ta[n].key, sizeof(g_kh_ta[n].key), "%s", key); g_kh_ta[n].buf = b; g_kh_ta[n].cap = 4096;
    return &g_kh_ta[n++];
}
/* grows the box so it can hold `need` bytes (with the NUL), up to KH_TA_MAX; returns the buffer (it may move) */
static char *kh_ta_reserve(const Elem *e, size_t need) {
    static char none[1];
    KhTa *t = kh_ta_slot(e); if (!t) { none[0] = 0; return none; }
    if (need > KH_TA_MAX) need = KH_TA_MAX;
    if (need > t->cap) { size_t c = t->cap; while (c < need) c *= 2; if (c > KH_TA_MAX) c = KH_TA_MAX;
        char *b = realloc(t->buf, c); if (b) { t->buf = b; t->cap = c; } }
    return t->buf;
}
static char *kh_ta(const Elem *e) { return kh_ta_reserve(e, 0); }
static size_t kh_ta_cap(const Elem *e) { KhTa *t = kh_ta_slot(e); return t ? t->cap : 1; }
/* a scratch string that grows with what is put in it (the draw and hit-test copies of a box's text) */
static char *kh_grow(char **p, size_t *cap, size_t need) {
    if (need > *cap) { char *b = realloc(*p, need + 4096); if (b) { *p = b; *cap = need + 4096; } }
    return *p;
}

/* INLINE SPANS step 5 (keyboard nav): segment cursor state. One cursor
 * per window (a window shows one focused row at a time). Lives HERE
 * (not in khtpm_draw_core.c with its accessors) so the reparse path in
 * khtpm_core_render.c - which runs BEFORE draw_core's text-include -
 * can clear it when the tree it names is discarded. See seg_cursor_on's
 * own comment in draw_core for the validity contract. */
static int g_seg_nav = 0;
static int g_seg_idx = -1;
static char g_seg_id[64] = "";

/* INLINE SPANS step 10 (keyboard range selection, 2026-10-11):
 * selection anchor as an actionable-run index on the cursor's own row.
 * Valid if and only if seg_cursor_on() holds for the same element -
 * the anchor borrows the cursor's (nav,index,id) identity instead of
 * carrying its own, so every place that kills the cursor (reparse,
 * dispatch, Esc, walk-off, clicks) kills the anchor with zero extra
 * hooks. -1 means none (including collapsed: anchor == cursor draws
 * no highlight and copies the whole label, exactly like no anchor).
 * Plain cursor moves and digit selects reset it explicitly - otherwise
 * a stale range would survive on the same row. */
static int g_seg_anchor = -1;

/* ROW-RUN SELECTION (2026-10-12): a contiguous run of whole rows, the
 * thing a browser user means by "select these paragraphs". Until now
 * selection was a character range INSIDE one row (sel_anchor/cursor,
 * seg_anchor/seg_idx), so "copy these three paragraphs" was impossible:
 * copy took the focused row's label, or the span range within it.
 *
 * One nav index is the whole state: the row the run STARTED on. The
 * running end is the focused row, g_focus_nav, which every other path
 * already maintains - so there is no second copy of the cursor to keep
 * honest. 0 means "no run".
 *
 * Nav indices, not Elem pointers, because the run is a DOCUMENT-ORDER
 * range over rows that are laid out and therefore clickable: a row
 * parked off screen has nav 0 and cannot be an endpoint of a selection a
 * user made by clicking. It also means the run is contiguous in nav
 * order, which is what a browser selects, chrome rows included.
 *
 * Dies with the tree on a reparse (cleared with the span cursor, right
 * below): after a rebuild those numbers may address different rows, and a
 * selection that silently re-points itself is worse than none. */
static int g_sel_run_anchor = 0;

/* INLINE SPANS step 8 (hover highlight, 2026-10-09): pointer hover
 * target. Same (nav, index, id) shape and lazy contract as the
 * keyboard cursor, but set by pointer motion instead of keys and
 * cleared the same places (reparse rebuild, plus any motion landing
 * outside a link span). Hover only ever TINTS (link text goes white);
 * clicks/keys/dispatch never consult it, so a stale hover is cosmetic
 * for at most one frame. No LeaveNotify handling: leaving the window
 * freezes the last highlight until the next motion lands - harmless,
 * documented. */
static int g_hover_nav = 0;
static int g_hover_idx = -1;
static char g_hover_id[64] = "";

/* FIND IN PAGE (2026-10-12): the query the user is typing, plus which
 * match is current. Lives beside the span/hover state because it obeys
 * the same contract: renderer-side transient state that a reparse
 * invalidates (khtpm_core_render.c clears it where it clears g_seg_*),
 * never a frame-protocol field and never persisted.
 *
 * g_find_query is the ARMED query: non-empty means a find is active and
 * matches are highlighted. g_find_hits counts matches on the CURRENT
 * page; g_find_at is the 1-based index of the current one (0 = none
 * selected yet), so the UI can say "2 of 7" without re-searching. */
static char g_find_query[128] = "";
static int g_find_hits = 0;
static int g_find_at = 0;
/* g_find_mode is the ARMED flag and is deliberately NOT the same thing
 * as "the query is non-empty": Ctrl+F arms find BEFORE the user has
 * typed anything, and a mode that only existed once a character was in
 * it could never receive that first character (the key handler asks
 * "is find armed?" to decide whether this keystroke is text, so an
 * empty-query find would drop every letter on the floor). Highlights
 * still key off the query being non-empty - arming with nothing typed
 * highlights nothing, which is correct. */
static int g_find_mode = 0;

/* Pure Elem-tree geometry - topmost-child-first hit test (children drawn
 * later win the hit, matching draw order), no X11/global dependency.
 * Verified byte-identical across db-hq/events-hq/chat-hai before being
 * moved here. */
static Elem *hit_test(Elem *e, int px, int py) {
    for (int i = e->n_children - 1; i >= 0; i--) {
        Elem *r = hit_test(e->children[i], px, py);
        if (r) return r;
    }
    if (px >= e->x && px < e->x + e->w && py >= e->y && py < e->y + e->h) return e;
    return NULL;
}

/* Depth-first, first-match-wins tag lookup. Verified functionally
 * identical (chat-hai/db-hq had this exact shape; events-hq didn't use
 * it - harmless to gain it as dead code if unused). */
static Elem *find_by_tag(Elem *e, const char *tag) {
    if (!e) return NULL;
    if (strcmp(e->tag, tag) == 0) return e;
    for (int i = 0; i < e->n_children; i++) {
        Elem *r = find_by_tag(e->children[i], tag);
        if (r) return r;
    }
    return NULL;
}

/* Depth-first, first-match-wins id lookup. Verified functionally
 * identical across all 3 (whitespace-only diffs). Disambiguates
 * same-tag elements (e.g. chat-hai's "status" vs "composer-text", both
 * tag "text") - use this over find_by_tag() whenever an id exists. */
static Elem *find_by_id(Elem *e, const char *id) {
    if (!e) return NULL;
    if (strcmp(e->id, id) == 0) return e;
    for (int i = 0; i < e->n_children; i++) {
        Elem *r = find_by_id(e->children[i], id);
        if (r) return r;
    }
    return NULL;
}

/* LayDoc Gap 3: flat preorder walk, same child order as
 * dbhq_serialize_frame_subtree (non-title/module first, titles last).
 * Root is entry 0, parent_index -1. Returns count, or -1 if cap
 * too small (no silent truncate). */
typedef struct {
    int index;
    int parent_index;
    Elem *elem;
} ElemFlatEntry;

static int elem_flatten_add(Elem *e, int parent_idx, ElemFlatEntry *out, int cap, int *n) {
    int me, i;
    if (!e) return 0;
    if (*n >= cap) return -1;
    me = *n;
    out[me].index = me;
    out[me].parent_index = parent_idx;
    out[me].elem = e;
    (*n)++;
    for (i = 0; i < e->n_children; i++) {
        Elem *c = e->children[i];
        if (strcmp(c->tag, "title") == 0 || strcmp(c->tag, "module") == 0) continue;
        if (elem_flatten_add(c, me, out, cap, n) < 0) return -1;
    }
    for (i = 0; i < e->n_children; i++) {
        Elem *c = e->children[i];
        if (strcmp(c->tag, "title") != 0) continue;
        if (elem_flatten_add(c, me, out, cap, n) < 0) return -1;
    }
    return 0;
}

int elem_flatten(Elem *root, ElemFlatEntry *out, int cap) {
    int n = 0;
    if (!root || !out || cap < 1) return -1;
    if (elem_flatten_add(root, -1, out, cap, &n) < 0) return -1;
    return n;
}

/* LayDoc Gap 5: computed cursor prefix, never stored in e->label.
 * 2-state until is_active_scope (Gap 2): "[>]" focused, "[ ]" else.
 * is_active_scope is the LayDoc [^] active-index branch. */
void elem_cursor_prefix(const Elem *e, int focus_nav, int is_active_scope, char *out, size_t outsz) {
    if (!out || outsz == 0) return;
    if (e && e->nav_index == 0 && focus_nav == 0) { for (int zi = 0; zi < e->n_classes; zi++) if (strcmp(e->classes[zi], "nav-zero") == 0) { snprintf(out, outsz, "[>]"); return; } }      /* the bar's nav-zero cell, focused by typing 0 (2026-11-15) */
    if (!e || e->nav_index <= 0) { snprintf(out, outsz, "[ ]"); return; }
    if (is_active_scope) { snprintf(out, outsz, "[^]"); return; }
    for (int ai = 0; ai < e->n_classes; ai++) if (strcmp(e->classes[ai], "armed-mark") == 0) { snprintf(out, outsz, "[^]"); return; }      /* opt-in: a switch that is ON wears the armed cursor, as a typing line does */
    if (e->nav_index == focus_nav) { snprintf(out, outsz, "[>]"); return; }
    snprintf(out, outsz, "[ ]");
}

typedef Elem *(*ElemFactory)(void *row, void *ctx);
void elem_inject_loop(Elem *parent, void **rows, int n, ElemFactory fn, void *ctx) {
    int i;
    if (!parent || !fn || n <= 0 || !rows) return;
    for (i = 0; i < n; i++) {
        Elem *e;
        if (parent->n_children >= MAX_CHILDREN) return;
        e = fn(rows[i], ctx);
        if (!e) continue;
        e->parent = parent;
        parent->children[parent->n_children++] = e;
    }
}

/* REAL START 2026-08-16, Stage 3 (khtpm-merge-how2.md §5) - real box-
 * model/flex layout engine, built against the real 9-pattern inventory
 * in that doc's own §5.1b (all 3 real consumers' current layout_pass()
 * functions read in full first, not guessed). Lives HERE (not
 * khtpm_css_parser.c) because it operates on Elem, which only exists in
 * this file - khtpm_css_parser.c knows nothing about trees, only flat
 * per-element style computation (css_compute_style()).
 *
 * REAL, DELIBERATE DESIGN CONSTRAINT: this engine has ZERO access to
 * real text measurement (Xft/font state is each app's own X11 global,
 * not available at this shared-library level - see §5.1b pattern #2's
 * own "measure_text_px()" note). Real contract: for any child whose
 * real size should be its OWN NATURAL/measured content size (pattern
 * #2's tab labels, footer buttons, etc) rather than an explicit CSS
 * width/height, the CALLER must pre-populate that child's own e->w/e->h
 * (via measure_text_px() or equivalent) BEFORE calling this function on
 * its PARENT. This function treats an already-nonzero e->w/e->h as the
 * real natural size for any child with no explicit style.has_width/
 * has_height and no flex_grow - it never re-measures text.
 *
 * Real contract for position:absolute children (§5.1b pattern #5's
 * <title> case): skipped entirely from normal flex flow (matches every
 * real app's own existing `continue` in this exact spot today),
 * positioned at parent_origin + top/left offset instead, using
 * whatever e->w/e->h the caller already set (same pre-measured-size
 * contract as above - position:absolute doesn't change that).
 *
 * Real contract for flex_grow (§5.1b pattern #3): a child with
 * style.has_flex_grow set consumes a real weighted share of whatever
 * main-axis space is left after every fixed/natural-sized sibling is
 * accounted for - matches db-hq/events-hq's own real "sidebar fixed,
 * panel gets the remainder" pattern with flex_grow:1 on the panel.
 *
 * Real contract for block (non-flex, the default): children are left
 * completely untouched by this function - matches every real app's own
 * existing pattern of positioning some elements by hand outside the
 * normal stacking flow (chat-hai's own phantom settings elements,
 * §5.1b pattern #9) - the engine only recurses into real flex
 * containers, it does not silently reposition things a caller
 * deliberately manages itself.
 *
 * NOT YET LIVE-TESTED against a real app as of this write - see
 * khtpm-merge-how2.md §5.3 step 3/4 for the real, required standalone-
 * test-then-port-db-hq-first sequence before this is trusted on a live
 * window. */
/* 2026-12-10: a <footer> in a flex row takes no row space (see the FIX comment in the flex loop). -DKH_FLEX_FOOTER_OLD rebuilds the
 * old behaviour for the harness negative control (case flex_footer). */
#ifdef KH_FLEX_FOOTER_OLD
#define KH_FLEX_FOOTER_SKIP(c) 0
#else
#define KH_FLEX_FOOTER_SKIP(c) (strcmp((c)->tag, "footer") == 0 && !(c)->style.has_width)
#endif
static void css_layout_pass(Elem *e, int x, int y, int avail_w, int avail_h) {
    e->x = x;
    e->y = y;
    /* REAL FIX 2026-09-11, direct live report ("resizing browser to
     * full screen isn't working... window is bigger but browser window
     * is in small window in big window") - live-confirmed via a PNG
     * dump: chrome/border tracked the new fullscreen size correctly,
     * but the flex-laid-out content (sidebar/nb-body/nb-console, the
     * only window in the house using this css_layout_pass() flex path
     * directly on its <page>) stayed frozen at its very first-ever
     * size. Root cause: an element with no CSS width/height used to
     * fall back to keeping its OWN PREVIOUS e->w/e->h if already
     * nonzero, instead of the fresh avail_w/avail_h this call was
     * just given - so avail_w only ever "won" on the very first pass
     * (e->w starts at 0), and every later relayout (a window resize,
     * fullscreen toggle, or any future live resize) silently kept the
     * original size forever. avail_w/avail_h IS this element's real,
     * current, authoritative size for this pass (computed by whichever
     * caller invoked this function, be it the top-level layout_
     * sidebar_panel() with g_win_w or a flex-parent handing down a
     * proportioned child size a few lines below) - always use it when
     * there's no explicit CSS size, never a stale remembered value. */
    e->w = (e->style.has_width && !e->style.width_is_pct) ? e->style.width
         : (e->style.has_width && e->style.width_is_pct) ? (avail_w * e->style.width) / 100
         : avail_w;
    e->h = (e->style.has_height && !e->style.height_is_pct) ? e->style.height
         : (e->style.has_height && e->style.height_is_pct) ? (avail_h * e->style.height) / 100
         : avail_h;

    int is_flex = e->style.has_display && e->style.display_flex;
    if (!is_flex) return; /* block: children untouched, caller manages them by hand */
    /* display:flex = 1, display:grid = 2 */
    int is_grid = (e->style.display_flex == 2);

    /* CSS default: flex-direction is row when unset. The worker mirrors this
     * (nb_css.c/nb_js_worker.c) after the first cut got it backwards. Treat
     * an explicit column as column; everything else is row. */
    int is_row = !(e->style.has_flex_direction && !e->style.flex_row);
    int n = e->n_children;

    /* flex-wrap:wrap on a row container = a wrapping grid (periodic
     * table, tile pickers). Children flow left-to-right at their own
     * width; when the next one would overflow the container's content
     * width, it starts a fresh line one (tallest-so-far + gap) below.
     * flex-grow is ignored in this mode (a wrapped grid has fixed
     * cells); nowrap / column keep the original path below. */
    if (is_grid) {
        int wpad = e->style.has_padding ? e->style.padding : 0;
        int wgap = e->style.has_gap ? e->style.gap : 0;
        int x0 = e->x + wpad, y0 = e->y + wpad;
        int cols = e->style.has_grid_template_columns ? e->style.grid_cols : 1;
        if (cols <= 0) cols = 1;
        int cw_eff[8];
        int avail_inner = e->w - 2 * wpad;
        if (cols <= 1) {
            cw_eff[0] = avail_inner;
            for (int i = 1; i < cols && i < 8; i++) cw_eff[i] = avail_inner;
        } else {
            int fixed = 0, fr_count = 0;
            for (int i = 0; i < cols && i < 8; i++) {
                if (e->style.grid_col_w[i] > 0) fixed += e->style.grid_col_w[i];
                else fr_count++;
            }
            int remain = avail_inner - fixed - (cols - 1) * wgap;
            if (remain < 0) remain = avail_inner - (cols - 1) * wgap;
            for (int i = 0; i < cols && i < 8; i++) {
                if (e->style.grid_col_w[i] > 0) cw_eff[i] = e->style.grid_col_w[i];
                else cw_eff[i] = fr_count > 0 ? remain / fr_count : 0;
            }
        }
        int cx = x0, cy = y0, line_h = 0;
        int k = 0;
        for (int i = 0; i < n; i++) {
            Elem *c = e->children[i];
            if (c->style.has_position && (c->style.position_absolute || c->style.position_fixed)) {
                int t = c->style.has_top ? c->style.top : 0;
                int l = c->style.has_left ? c->style.left : 0;
                if (c->style.position_fixed) {
                    /* fixed: relative to viewport (window), not parent */
                    css_layout_pass(c, l, t, c->w, c->h);
                } else {
                    css_layout_pass(c, e->x + l, e->y + t, c->w, c->h);
                }
                continue;
            }
            int col = k % cols;
            if (col == 0 && k > 0) {
                cx = x0; cy += line_h + wgap; line_h = 0;
            }
            int chh = c->style.has_height ? c->style.height : (c->h > 0 ? c->h : 24);
            css_layout_pass(c, cx, cy, cw_eff[col], chh);
            cx += cw_eff[col] + wgap;
            if (chh > line_h) line_h = chh;
            k++;
        }
        return;
    }

    if (e->style.has_flex_wrap && e->style.flex_wrap && is_row) {
        int wpad = e->style.has_padding ? e->style.padding : 0;
        int wgap = e->style.has_gap ? e->style.gap : 0;
        int x0 = e->x + wpad, y0 = e->y + wpad;
        int right = e->x + e->w - wpad;
        int cx = x0, cy = y0, line_h = 0;
        for (int i = 0; i < n; i++) {
            Elem *c = e->children[i];
            if (c->style.has_position && (c->style.position_absolute || c->style.position_fixed)) {
                int t = c->style.has_top ? c->style.top : 0;
                int l = c->style.has_left ? c->style.left : 0;
                if (c->style.position_fixed) {
                    css_layout_pass(c, l, t, c->w, c->h);
                } else {
                    css_layout_pass(c, e->x + l, e->y + t, c->w, c->h);
                }
                continue;
            }
            int cw = c->style.has_width  ? c->style.width  : (c->w > 0 ? c->w : 40);
            int chh = c->style.has_height ? c->style.height : (c->h > 0 ? c->h : 24);
            if (cx != x0 && cx + cw > right) { cx = x0; cy += line_h + wgap; line_h = 0; }
            css_layout_pass(c, cx, cy, cw, chh);
            cx += cw + wgap;
            if (chh > line_h) line_h = chh;
        }
        return;
    }
    /* REAL 2026-08-16, added after db-hq's own real live tabbar port
     * found the gap (see khtpm_css_parser.h's own header comment on
     * these 2 fields for the full real story) - `padding` insets flow
     * children on BOTH axes (real box-model padding, all 4 sides);
     * `gap` is real, additive main-axis space BETWEEN consecutive flow
     * children only (never before the first or after the last).
     * position:absolute children are deliberately NOT inset by padding
     * (matches this file's own already-tested/passing real behavior -
     * db-hq's own <title> is positioned relative to the parent's raw
     * x/y, not its padding box, and that's the real, already-verified
     * contract, not something this change should alter). */
    int pad = e->style.has_padding ? e->style.padding : 0;
    int gap = e->style.has_gap ? e->style.gap : 0;

    int fixed_total = 0, grow_total = 0, flow_count = 0;
    for (int i = 0; i < n; i++) {
        Elem *c = e->children[i];
        if (c->style.has_position && (c->style.position_absolute || c->style.position_fixed)) continue; /* out of flow entirely */
        flow_count++;
        int c_grow = c->style.has_flex_grow ? c->style.flex_grow : 0;
        if (c_grow > 0) { grow_total += c_grow; continue; }
        /* 2026-12-10 FIX (hai window centre went blank on any click; traced with gdb on a scratch copy): a <footer> child of a flex
         * page has NO css size, so its size fell back to its own c->w. The first pass leaves c->w = 0, but the dedicated footer
         * layout (khtpm_core_render.c, after this pass) then sets footer->w to the window width. Every LATER pass (any focus
         * change calls assign_nav_and_layout again) counted that stale 779 as fixed width, remaining hit 0 and the grow panel got
         * width 0. A footer is laid out by its own code and takes no row space, so its size here is always 0, exactly what the
         * first pass already gave it. Rebuilds healed it only because they reset c->w to 0. */
        int c_size = KH_FLEX_FOOTER_SKIP(c) ? 0 : is_row
            ? (c->style.has_width ? c->style.width : c->w)
            : (c->style.has_height ? c->style.height : c->h);
        fixed_total += c_size;
    }
    int gap_total = flow_count > 1 ? gap * (flow_count - 1) : 0;
    int main_avail = (is_row ? e->w : e->h) - 2 * pad;
    int remaining = main_avail - fixed_total - gap_total;
    if (remaining < 0) remaining = 0;

    int pos = (is_row ? e->x : e->y) + pad;
    int cross_origin = (is_row ? e->y : e->x) + pad;
    int cross_size = (is_row ? e->h : e->w) - 2 * pad;
    for (int i = 0; i < n; i++) {
        Elem *c = e->children[i];
        if (c->style.has_position && (c->style.position_absolute || c->style.position_fixed)) {
            int t = c->style.has_top ? c->style.top : 0;
            int l = c->style.has_left ? c->style.left : 0;
            if (c->style.position_fixed) {
                css_layout_pass(c, l, t, c->w, c->h);
            } else {
                css_layout_pass(c, e->x + l, e->y + t, c->w, c->h);
            }
            continue;
        }
        int c_grow = c->style.has_flex_grow ? c->style.flex_grow : 0;
        int main_size;
        if (c_grow > 0 && grow_total > 0) main_size = (remaining * c_grow) / grow_total;
        else if (KH_FLEX_FOOTER_SKIP(c)) main_size = 0; /* same rule as the first loop */
        else main_size = is_row
            ? (c->style.has_width ? c->style.width : c->w)
            : (c->style.has_height ? c->style.height : c->h);
        if (is_row) css_layout_pass(c, pos, cross_origin, main_size, cross_size);
        else css_layout_pass(c, cross_origin, pos, cross_size, main_size);
        pos += main_size + gap;
    }
}
