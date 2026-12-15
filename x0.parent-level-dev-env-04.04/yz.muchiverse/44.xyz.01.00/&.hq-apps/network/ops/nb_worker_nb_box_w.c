/* nb_worker_nb_box_w.c - box width helper (mechanical extract, single-TU include) */
static double nb_box_w(NbNode *n);

/* Max-content width (2026-12-10, column-flex support): declared width,
 * else the widest child's max-content (+ its horizontal edges), else
 * own text width. Used only to size flex COLUMN lines, where a block
 * child's width is its content width, not the fill width below. */
static double nb_content_w(NbNode *n) {
    if (!n || layout_hidden_anc(n)) return 0;
    if (n->tag && (!strcmp(n->tag, "#comment") || !strcmp(n->tag, "#pi") || !strcmp(n->tag, "#doctype"))) return 0;
    NbCssStyle st;
    nb_css_resolve(g_css, n, nb_attr_get(n, "style"), &st);
    if (st.has_width && st.width > 0) return st.width;
    double mx = 0;
    if (n->text && n->text[0]) mx = (double)strlen(n->text) * (double)NB_CHAR_PX;
    for (NbNode *c = n->first_child; c; c = c->next_sibling) {
        double w = nb_content_w(c) + nb_edge_pad_h(c);
        if (w > mx) mx = w;
    }
    return mx;
}

/* Group a flex COLUMN container's items into columns (main-axis overflow
 * wraps into the next column when flex-wrap is on and the container has
 * a definite height). Fills colw[k] = natural width of column k (max
 * item max-content + edges), *mycol_out = target's column. Returns the
 * column count (<=16 kept; extras fold into the last kept column). */
static int nb_flex_columns(NbNode *parent, NbCssStyle *pst, double *colw,
                           int *mycol_out, NbNode *target) {
    int col = 0;
    double main = 0;
    double limit = (pst->has_flex_wrap && pst->has_height) ? pst->height : 1e18;
    for (int i = 0; i < 16; i++) colw[i] = 0;
    if (mycol_out) *mycol_out = -1;
    for (NbNode *s = parent ? parent->first_child : NULL; s; s = s->next_sibling) {
        if (layout_hidden_anc(s)) continue;
        double mh = nb_outer_h(s);
        if (main > 0 && main + mh > limit && col < 15) { col++; main = 0; }
        if (s == target && mycol_out) *mycol_out = col;
        main += mh;
        double cw = nb_content_w(s) + nb_edge_pad_h(s);
        if (cw > colw[col]) colw[col] = cw;
    }
    return col + 1;
}
static double nb_box_w_raw(NbNode *n) {
    if (!n || layout_hidden_anc(n)) return 0;
    /* Comment/PI/doctype nodes occupy no layout space (their text is
       not rendered): zero width here as well as zero height. */
    if (n->tag && (!strcmp(n->tag, "#comment") || !strcmp(n->tag, "#pi") || !strcmp(n->tag, "#doctype"))) return 0;
    NbCssStyle st;
    nb_css_resolve(g_css, n, nb_attr_get(n, "style"), &st);
    if (st.has_width && st.width > 0) return st.width;

    /* 6.3 (2026-10-19) - a FLEX ROW's child takes a SHARE of the row, not
     * the whole content column. Without this every child of the test's
     * `#fx` would report w=389 (the full column), so three "columns" would
     * total 1167px inside a 389px span and clause 4 of nb_flex_test.sh
     * would fail - the widths, not the positions, are what make it a row.
     *
     * Equal share when no child declares flex-grow; otherwise weighted by
     * flex-grow, which is what the renderer's css_layout_pass() already
     * does (grow_total/fixed_total). The test's three children carry no
     * CSS beyond display:flex, so they take the equal-share path.
     *
     * Only block-level children are sized here; an inline child keeps its
     * shrink-to-fit behaviour below (a <span> in a flex row still hugs its
     * text), matching how the renderer treats inline content. */
    if (n->parent && n->parent->tag) {
        NbCssStyle pst;
        nb_css_resolve(g_css, n->parent, nb_attr_get(n->parent, "style"), &pst);
        if (pst.has_display_flex && pst.display_flex == 2) {
            /* simple grid: distribute across grid_cols */
            int cols = pst.has_grid_template_columns && pst.grid_cols > 0 ? pst.grid_cols : 1;
            if (cols < 1) cols = 1;
            double row_w = nb_box_w(n->parent);
            if (row_w > 0) {
                /* count visible children to place */
                int idx = 0;
                for (NbNode *s = n->parent->first_child; s && s != n; s = s->next_sibling) {
                    if (layout_hidden_anc(s)) continue;
                    idx++;
                }
                int col = idx % cols;
                /* compute column width */
                double col_w = row_w / (double)cols;
                if (pst.has_grid_template_columns) {
                    /* rough equal split */
                    col_w = row_w / (double)cols;
                }
                return col_w;
            }
        }
        if (pst.has_display_flex && pst.display_flex == 1 &&
            !nb_flex_is_column(&pst) &&  /* default is ROW */
            layout_is_block_tag(n->tag)) {
            double row_w = nb_box_w(n->parent);
            if (row_w > 0) {
                int nvis = 0;
                double grow_total = 0.0, grow_me = 0.0;
                for (NbNode *s = n->parent->first_child; s; s = s->next_sibling) {
                    if (layout_hidden_anc(s)) continue;
                    nvis++;
                    NbCssStyle sst;
                    nb_css_resolve(g_css, s, nb_attr_get(s, "style"), &sst);
                    if (sst.has_flex_grow && sst.flex_grow > 0) grow_total += sst.flex_grow;
                    if (s == n && sst.has_flex_grow && sst.flex_grow > 0) grow_me = sst.flex_grow;
                }
                if (nvis < 1) nvis = 1;
                if (grow_total > 0.0 && grow_me > 0.0)
                    return row_w * (grow_me / grow_total);
                if (grow_total <= 0.0)
                    return row_w / (double)nvis;   /* equal share */
                /* mixed: a grow child is handled above; a fixed child with
                 * no grow falls through to shrink-to-text/column below. */
            }
        }
        /* Flex COLUMN child: cross axis is horizontal. Auto width
           stretches to the item's column line width (align-items
           stretch, the default): single-line (nowrap) container lines
           take the container width; wrapped lines take their natural
           max-content width, grown equally by align-content:stretch
           when the container width is definite. Definite-width items
           returned at the top and are never stretched. */
        if (pst.has_display_flex && pst.display_flex == 1 &&
            nb_flex_is_column(&pst) &&
            layout_is_block_tag(n->tag)) {
            double colw[16]; int mycol = -1;
            int ncols = nb_flex_columns(n->parent, &pst, colw, &mycol, n);
            if (ncols > 0 && mycol >= 0) {
                double line_w;
                if (!pst.has_flex_wrap && pst.has_width) {
                    line_w = pst.width;
                } else {
                    line_w = colw[mycol];
                    if (pst.align_content == 0 && pst.has_width && pst.has_flex_wrap) {
                        double tot = 0;
                        for (int i = 0; i < ncols; i++) tot += colw[i];
                        double free = pst.width - tot;
                        if (free > 0) line_w += free / ncols;
                    }
                }
                double w = line_w - nb_edge_pad_h(n);
                return w > 0 ? w : 0;
            }
        }
    }

    if (!layout_is_block_tag(n->tag)) {
        /* shrink to text, clamped to the column so a long span still has
         * SOME width rather than none */
        double text_w = (n->text && n->text[0])
                        ? (double)strlen(n->text) * (double)NB_CHAR_PX : 0.0;
        double avail = nb_box_w(n->parent);
        if (avail <= 0) avail = g_col_px(n);
        return text_w < avail ? text_w : avail;
    }
    if (n->parent) {
        double avail = nb_box_w(n->parent);
        if (avail > 0) {
            /* Block width fills the parent's content box minus this
               element's own horizontal margins, including the UA body
               margin (8px/side, CSS2.1) when undeclared - the model the
               WPT flex offsets and house IO/RO/scroll suites assert
               (X14, Chrome-verified). The flat row projection paints
               full-pane rows; gbcr translates for exactly this term. */
            NbCssStyle ost;
            nb_css_resolve(g_css, n, nb_attr_get(n, "style"), &ost);
            double mine = (ost.has_mar_left ? ost.mar_left : 0) + (ost.has_mar_right ? ost.mar_right : 0);
            if (n->tag && !strcasecmp(n->tag, "body")) {
                if (!ost.has_mar_left) mine += 8.0;
                if (!ost.has_mar_right) mine += 8.0;
            }
            double w = avail - mine;
            return w > 0 ? w : avail;
        }
    }
    return g_col_px(n);            /* the document's usable content column */
}

/* max-width clamp (2026-12-10): used width never exceeds a declared
 * max-width, whatever path produced it (declared width, fill, flex
 * share). WPT align-content-horiz-001b sizes its container purely by
 * max-width. `none` parses as no numeric value, so no clamp. */
static double nb_box_w(NbNode *n) {
    double w = nb_box_w_raw(n);
    if (w > 0 && n && !layout_hidden_anc(n)) {
        NbCssStyle st;
        nb_css_resolve(g_css, n, nb_attr_get(n, "style"), &st);
        if (st.has_max_width && st.max_width >= 0 && w > st.max_width) w = st.max_width;
    }
    return w;
}
