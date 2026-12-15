/* nb_worker_layout_xy.c - layout position helper (mechanical extract, single-TU include) */
/* Stretched cross size for an auto-height flex-row item (2026-12-10):
   align-items defaults to stretch, and align-content:stretch grows the
   LINES to fill the container - so an auto-height item's used height is
   its (stretched) line height, not its content height. Returns -1 when
   no stretch applies (declared height, non-flex parent, column flex). */
static double nb_flex_stretched_h(NbNode *n) {
    if (!n || !n->parent || !n->parent->tag) return -1;
    NbCssStyle pst, st;
    nb_css_resolve(g_css, n->parent, nb_attr_get(n->parent, "style"), &pst);
    if (!pst.has_display_flex || pst.display_flex != 1 || nb_flex_is_column(&pst)) return -1;
    nb_css_resolve(g_css, n, nb_attr_get(n, "style"), &st);
    if (st.has_height) return -1;
    double inner_w = nb_box_w(n->parent);
    if (inner_w <= 0) inner_w = g_col_px(n->parent);
    /* find n's line and its natural height */
    double lx = 0, lh = 0, myline_h = 0;
    int mine = 0;
    for (NbNode *s = n->parent->first_child; s; s = s->next_sibling) {
        if (layout_hidden_anc(s)) continue;
        double sw = nb_box_w(s);
        if (pst.has_flex_wrap && lx > 0 && lx + sw > inner_w) {
            if (mine && !myline_h) myline_h = lh;
            lx = 0; lh = 0; mine = 0;
        }
        if (s == n) mine = 1;
        double sh = nb_content_h(s);
        if (mine && sh > lh) { /* track current line max below */ }
        if (sh > lh) lh = sh;
        if (s == n) myline_h = lh;
        lx += sw + nb_edge_pad_h(s);
    }
    if (!myline_h) myline_h = lh;
    /* total lines cross size */
    double total_h = 0; lx = 0; lh = 0;
    for (NbNode *s = n->parent->first_child; s; s = s->next_sibling) {
        if (layout_hidden_anc(s)) continue;
        double sw = nb_box_w(s);
        if (pst.has_flex_wrap && lx > 0 && lx + sw > inner_w) { total_h += lh; lx = 0; lh = 0; }
        double sh = nb_content_h(s);
        if (sh > lh) lh = sh;
        lx += sw + nb_edge_pad_h(s);
    }
    total_h += lh;
    /* Single-line container (flex-wrap: nowrap): the one line's cross
       size IS the container's inner cross size (flexbox spec), even when
       items overflow it - stretched items shrink to it (minus own
       margins/padding). Multi-line (wrap) containers size lines by
       content instead, below. WPT align-content-wrap-002. */
    if (!pst.has_flex_wrap && pst.has_height) {
        double edges = nb_edge_pad(n, 1) + nb_edge_pad(n, 0);
        double v = pst.height - edges;
        return v > 0 ? v : 0;
    }
    if (pst.align_content == 0 && pst.has_height) {
        /* stretch: distribute free space equally over lines */
        double free = pst.height - total_h;
        if (free > 0) {
            int nlines = 1; double lx2 = 0; double myline = 0;
            lx = 0;
            for (NbNode *s = n->parent->first_child; s; s = s->next_sibling) {
                if (layout_hidden_anc(s)) continue;
                double sw = nb_box_w(s);
                if (pst.has_flex_wrap && lx2 > 0 && lx2 + sw > inner_w) { nlines++; lx2 = 0; }
                if (s == n) myline = (double)nlines;
                lx2 += sw + nb_edge_pad_h(s);
            }
            (void)myline; (void)lx;
            int nl = nlines;
            return myline_h + (nl > 0 ? free / nl : 0);
        }
    }
    return myline_h;
}
static void layout_xy(NbNode *n, double *out_x, double *out_y) {
    if (!n || layout_hidden_anc(n)) { *out_x = 0; *out_y = 0; return; }
    NbCssStyle st;
    nb_css_resolve(g_css, n, nb_attr_get(n, "style"), &st);
    /* position:absolute or position:fixed handling - positioned elements
     * are taken out of normal flow and positioned via top/left. */
    if (st.has_position && (st.position_absolute || st.position_fixed)) {
        double x = st.has_left ? st.left : 0;
        double y = st.has_top ? st.top : 0;
        if (st.position_fixed) {
            /* fixed: relative to viewport (window), not parent. Viewport
             * origin is (0,0) at window top-left. g_viewport_px is width. */
            *out_x = x;
            *out_y = y;
            return;
        }
        /* absolute: relative to nearest positioned ancestor (one with
         * has_position). relative/absolute/fixed all create positioning
         * contexts. If none, use viewport. */
        NbNode *anc = n->parent;
        while (anc && anc->tag) {
            NbCssStyle ast;
            nb_css_resolve(g_css, anc, nb_attr_get(anc, "style"), &ast);
            if (ast.has_position) {
                layout_xy(anc, out_x, out_y);
                *out_x += x;
                *out_y += y;
                return;
            }
            anc = anc->parent;
        }
        /* no positioned ancestor: fall back to viewport origin */
        *out_x = x;
        *out_y = y;
        return;
    }

    /* normal flow layout - original code continues below */
    double x = 0, y = 0;
    if (n->parent && n->parent->tag) {
        double px, py;
        layout_xy(n->parent, &px, &py);
        y += py;
        x += px;   /* 6.2: the parent ORIGIN, both axes */
        /* Inside the parent's content box: its padding-top, then this
         * node's own margin-top. G2.1's "strictly increasing y per depth"
         * depends on exactly this - without it a first child sits at the
         * same y as its parent and no amount of walking produces depth.
         * Parent MARGIN is not added (2026-12-10): it is already in the
         * parent's y (own level + stack walk via nb_outer_h); adding it
         * here double-counted it for every child (WPT wrap-001 got +5). */
        { NbCssStyle ppst; nb_css_resolve(g_css, n->parent, nb_attr_get(n->parent, "style"), &ppst);
          if (ppst.has_pad_top) y += ppst.pad_top; }
        y += nb_edge_pad(n, 1);
        /* Horizontal origin inside the parent: parent padding-left/margin-left
           plus this node's margin-left. For <body> specifically the UA
           stylesheet gives 8px margins (CSS2.1): every WPT layout test's
           expected offsets start at 8, and the house scroll/IO/RO suites
           are recalibrated to the same Chrome-verified model (X14). The
           manager's flat row projection does not paint this margin, so
           gbcr (nb_gbcr_test.sh) translates painted rows into this spec
           space by exactly this term - see its convention note. */
        { /* parent content-box left edge: padding-left only (margin-left
             belongs outside the parent's border box and is already in
             the parent's x - same double-count fix as the vertical axis). */
            NbCssStyle pst2;
            nb_css_resolve(g_css, n->parent, nb_attr_get(n->parent, "style"), &pst2);
            if (pst2.has_pad_left) x += pst2.pad_left;
        }
        {
            NbCssStyle nst;
            nb_css_resolve(g_css, n, nb_attr_get(n, "style"), &nst);
            if (nst.has_mar_left) x += nst.mar_left;
            if (n->tag && !strcasecmp(n->tag, "body") && !nst.has_mar_left) x += 8.0;
            if (n->tag && !strcasecmp(n->tag, "body") && !nst.has_mar_top) y += 8.0;
        }
    }
    /* 6.2/6.3 (2026-10-19) - THE HORIZONTAL AXIS. Before this, the walk
     * below accumulated heights unconditionally and finished `*out_x = 0`,
     * so a flex row's children all reported x=0 and only the renderer (once
     * it consumed display:flex) would have disagreed. That is the G2.2
     * re-open nb_flex_test.sh warns about.
     *
     * When the parent is a flex ROW, the main axis is horizontal: siblings
     * accumulate along x and every child shares the parent's content-box
     * top (NOT a stacked y). When it is not, behaviour is exactly as before
     * - heights accumulate, x stays at the parent origin - so no existing
     * page moves by a pixel. `flex-direction` defaults to ROW in CSS, so a
     * bare `display:flex` IS a row; only an explicit
     * `flex-direction:column` stacks. (Getting this backwards is how the
     * first cut kept the test red - see the note on parent_is_row below.)
     *
     * The child's own horizontal share is nb_box_w()'s job (6.3), not this
     * function's - this walk only places origins. */
    NbCssStyle pst;
    int parent_is_row = 0;
    if (n->parent && n->parent->tag) {
        nb_css_resolve(g_css, n->parent, nb_attr_get(n->parent, "style"), &pst);
        if (pst.has_display_flex && pst.display_flex == 2) {
            /* grid layout */
            int cols = pst.has_grid_template_columns && pst.grid_cols > 0 ? pst.grid_cols : 1;
            if (cols < 1) cols = 1;
            int idx = 0;
            for (NbNode *s = n->parent->first_child; s && s != n; s = s->next_sibling) {
                if (layout_hidden_anc(s)) continue;
                idx++;
            }
            int col = idx % cols;
            double row_w = nb_box_w(n->parent);
            if (row_w <= 0) row_w = g_col_px(n->parent);
            double gap = 0;
            double col_w = row_w / (double)cols;
            if (cols > 1) col_w = (row_w - gap * (cols - 1)) / (double)cols;
            if (col_w < 0) col_w = row_w / (double)cols;
            x += col * (col_w + gap);
            int row_idx = idx / cols;
            y += row_idx * 30;
            *out_x = x;
            *out_y = y;
            return;
        }
        /* flex-direction DEFAULTS TO ROW, per CSS. Only an explicit
         * `flex-direction:column` turns the main axis vertical. */
        int dir_col = nb_flex_is_column(&pst);
        parent_is_row = pst.has_display_flex && pst.display_flex == 1 && !dir_col;
    }
    if (parent_is_row) {
        double flex_base_y = y;   /* container content-box top (mirror anchor) */
        double wr_cont_h = -1;    /* container content height when distributing */
        double inner_w = nb_box_w(n->parent);
        if (inner_w <= 0) inner_w = g_col_px(n->parent);
        /* Wrapped lines (2026-12-10): walk siblings accumulating main-axis
           widths; a child that doesn't fit the remaining line width starts
           a new line below the tallest item of the finished line. With
           flex-wrap OFF this degenerates to the old single-line row. */
        double line_x = 0, line_y = 0, line_h = 0;
        int started_new_line = 0;
        for (NbNode *s = n->parent->first_child; s; s = s->next_sibling) {
            if (layout_hidden_anc(s)) continue;
            double sw = nb_box_w(s);
            double sh = nb_content_h(s);
            if (pst.has_flex_wrap && line_x > 0 && line_x + sw > inner_w) {
                line_y += line_h;
                line_x = 0;
                line_h = 0;
                started_new_line = 1;
            }
            if (s == n) {
                x += line_x;
                y += line_y;
                /* align-content distributes the LINES in the container's
                   cross axis (also for a single line when the container
                   has a definite height - flex-end/center on one line).
                   Always fall through to the distribution below. */
                break;
            }
            line_x += sw + nb_edge_pad_h(s);
            if (sh > line_h) line_h = sh;
        }
        (void)started_new_line;
        if (pst.has_height || pst.has_flex_wrap) {
            /* total cross size of all lines */
            double total_h = 0, lx = 0, lh = 0;
            for (NbNode *s = n->parent->first_child; s; s = s->next_sibling) {
                if (layout_hidden_anc(s)) continue;
                double sw = nb_box_w(s);
                if (lx > 0 && lx + sw > inner_w) { total_h += lh; lx = 0; lh = 0; }
                double sh = nb_content_h(s);
                if (sh > lh) lh = sh;
                lx += sw + nb_edge_pad_h(s);
            }
            total_h += lh;
            double cont_h = pst.has_height ? pst.height : total_h;
            wr_cont_h = cont_h;
            double free = cont_h - total_h;
            int nlines = 1;
            {
                double lx2 = 0;
                for (NbNode *s = n->parent->first_child; s; s = s->next_sibling) {
                    if (layout_hidden_anc(s)) continue;
                    double sw = nb_box_w(s);
                    if (lx2 > 0 && lx2 + sw > inner_w) { nlines++; lx2 = 0; }
                    lx2 += sw + nb_edge_pad_h(s);
                }
            }
            double extra = 0;
            /* Logical start/end (7/8) are physical block-start/end: in a
               wrap-reverse container they distribute opposite to
               flex-start/end in wrap coordinates (the mirror below then
               lands them on the correct physical edge). */
            int ac = pst.align_content;
            if (pst.flex_wrap_reverse) { if (ac == 7) ac = 2; else if (ac == 8) ac = 1; }
            switch (ac) {
            case 1: case 7: extra = 0; break;                    /* flex-start/start */
            case 2: case 8: extra = free; break;                 /* flex-end/end */
            case 3: extra = free / 2.0; break;                   /* center */
            case 4: extra = 0; break;                            /* space-between: per-line gap below */
            case 5: extra = nlines > 0 ? free / (2.0 * nlines) : 0; break; /* space-around */
            case 6: extra = free / (nlines + 1.0); break;        /* space-evenly */
            default: extra = 0; break;                           /* stretch: lines grow (heights handled by caller) */
            }
            y += extra;
            if (pst.align_content == 0 && free > 0 && nlines > 0) {
                /* stretch: each line grows by free/nlines; an item on
                   line k sits below k grown lines. */
                double lx3 = 0; int myline = 0;
                for (NbNode *s = n->parent->first_child; s && s != n; s = s->next_sibling) {
                    if (layout_hidden_anc(s)) continue;
                    double sw = nb_box_w(s);
                    if (pst.has_flex_wrap && lx3 > 0 && lx3 + sw > inner_w) { myline++; lx3 = 0; }
                    lx3 += sw + nb_edge_pad_h(s);
                }
                { double sw = nb_box_w(n); if (pst.has_flex_wrap && lx3 > 0 && lx3 + sw > inner_w) myline++; }
                y += myline * (free / nlines);
            }
            if (pst.align_content == 4 && nlines > 1 && free > 0) {
                /* space-between: distribute free space BETWEEN lines:
                   recompute which line n is on and add idx*gap_before */
                double lx3 = 0; int myline = 0;
                for (NbNode *s = n->parent->first_child; s && s != n; s = s->next_sibling) {
                    if (layout_hidden_anc(s)) continue;
                    double sw = nb_box_w(s);
                    if (lx3 > 0 && lx3 + sw > inner_w) { myline++; lx3 = 0; }
                    lx3 += sw + nb_edge_pad_h(s);
                }
                { double sw = nb_box_w(n); if (lx3 > 0 && lx3 + sw > inner_w) myline++; }
                y += myline * (free / (nlines - 1.0));
            }
            if (pst.align_content == 5 && nlines > 0 && free > 0) {
                double lx3 = 0; int myline = 0;
                for (NbNode *s = n->parent->first_child; s && s != n; s = s->next_sibling) {
                    if (layout_hidden_anc(s)) continue;
                    double sw = nb_box_w(s);
                    if (lx3 > 0 && lx3 + sw > inner_w) { myline++; lx3 = 0; }
                    lx3 += sw + nb_edge_pad_h(s);
                }
                { double sw = nb_box_w(n); if (lx3 > 0 && lx3 + sw > inner_w) myline++; }
                y += myline * (free / nlines);
            }
            if (pst.align_content == 6 && nlines > 0 && free > 0) {
                double lx3 = 0; int myline = 0;
                for (NbNode *s = n->parent->first_child; s && s != n; s = s->next_sibling) {
                    if (layout_hidden_anc(s)) continue;
                    double sw = nb_box_w(s);
                    if (lx3 > 0 && lx3 + sw > inner_w) { myline++; lx3 = 0; }
                    lx3 += sw + nb_edge_pad_h(s);
                }
                { double sw = nb_box_w(n); if (lx3 > 0 && lx3 + sw > inner_w) myline++; }
                y += myline * (free / (nlines + 1.0));
            }
        }
        /* wrap-reverse (2026-12-10): lines stack from the container's
           cross-end. Everything above computed wrap coordinates
           (align-content distribution included); mirror the item
           within the container content box - flex-start/end swap
           correctly under the mirror, symmetric values unaffected.
           WPT align-content-horiz-002 (wrap-reverse twin of 001a). */
        if (pst.flex_wrap_reverse && wr_cont_h >= 0) {
            double sh = nb_flex_stretched_h(n);
            double ih = sh >= 0 ? sh : nb_content_h(n);
            y = flex_base_y + (wr_cont_h - ((y - flex_base_y) + ih));
        }
        *out_x = x;
        *out_y = y;
        return;
    }
    /* Flex COLUMN (2026-12-10): main axis vertical, items wrap into
       columns along x. Transpose of the row branch: y accumulates
       preceding siblings' outer heights within the item's column;
       x takes the column offset with align-content distribution
       (container width definite or natural total). wrap-reverse
       mirrors columns within the container width. WPT
       align-content-vert-001a, align-content-wrap-002 (vertical). */
    if (nb_flex_is_column(&pst)) {
        double col_base_x = x;
        double colw_nat[16]; int mycol = -1;
        int ncols = nb_flex_columns(n->parent, &pst, colw_nat, &mycol, n);
        if (ncols > 0 && mycol >= 0) {
            double limit = (pst.has_flex_wrap && pst.has_height) ? pst.height : 1e18;
            double main_off = 0, acc = 0;
            int col = 0;
            for (NbNode *s = n->parent->first_child; s; s = s->next_sibling) {
                if (s == n) break;
                if (layout_hidden_anc(s)) continue;
                double mh = nb_outer_h(s);
                if (acc > 0 && acc + mh > limit && col < 15) { col++; acc = 0; }
                if (col == mycol) main_off += mh;
                acc += mh;
            }
            double colw[16], tot = 0;
            for (int i = 0; i < ncols; i++) { colw[i] = colw_nat[i]; tot += colw[i]; }
            double cont_w = pst.has_width ? pst.width : tot;
            double free = cont_w - tot;
            int ac = pst.align_content;
            double xoff = 0;
            if (ac == 0) { /* stretch: grow columns equally */
                if (free > 0) for (int i = 0; i < ncols; i++) colw[i] += free / ncols;
            } else {
                double extra = 0;
                switch (ac) {
                case 1: case 7: extra = 0; break;
                case 2: case 8: extra = free; break;
                case 3: extra = free / 2.0; break;
                case 4: extra = ncols > 1 ? mycol * (free / (ncols - 1)) : 0; break;
                case 5: extra = ncols > 0 ? free / (2.0 * ncols) + mycol * (free / ncols) : 0; break;
                case 6: extra = (mycol + 1) * (free / (ncols + 1)); break;
                default: break;
                }
                xoff += extra;
            }
            for (int i = 0; i < mycol; i++) xoff += colw[i];
            x += xoff;
            y += main_off;
            if (pst.flex_wrap_reverse) {
                double iw = nb_box_w(n);
                x = col_base_x + (cont_w - ((x - col_base_x) + iw));
            }
            *out_x = x;
            *out_y = y;
            return;
        }
    }
    /* Block flow (original stack) + float packing (2026-12-10): when the
       parent has any float:left children, pack them onto lines inside the
       content box; non-float siblings stack by outer height as before.
       The historical walk (heights accumulate over ALL preceding siblings)
       is preserved verbatim for the no-float case. */
    {
        int any_float = 0;
        if (n->parent) {
            for (NbNode *s = n->parent->first_child; s; s = s->next_sibling) {
                if (layout_hidden_anc(s)) continue;
                NbCssStyle sst;
                nb_css_resolve(g_css, s, nb_attr_get(s, "style"), &sst);
                if (sst.has_float_left) { any_float = 1; break; }
            }
        }
        if (!any_float) {
            for (NbNode *s = n->parent ? n->parent->first_child : NULL; s && s != n; s = s->next_sibling) {
                if (layout_hidden_anc(s)) continue;
                y += nb_outer_h(s);
            }
            *out_x = x; *out_y = y;
            return;
        }
        double flow_y = 0;
        double line_x = 0, line_h = 0;
        int in_float_run = 0;
        double avail_w = n->parent ? nb_box_w(n->parent) : g_col_px(n);
        if (avail_w <= 0) avail_w = g_col_px(n);
        for (NbNode *s = n->parent ? n->parent->first_child : NULL; s; s = s->next_sibling) {
            if (layout_hidden_anc(s)) continue;
            int isme = (s == n);
            /* Comment/PI/doctype siblings are transparent to float runs:
               they occupy no space and must not end the run. */
            if (s->tag && (!strcmp(s->tag, "#comment") || !strcmp(s->tag, "#pi") || !strcmp(s->tag, "#doctype"))) {
                if (isme) { *out_x = x; *out_y = y; return; }
                continue;
            }
            NbCssStyle sst;
            nb_css_resolve(g_css, s, nb_attr_get(s, "style"), &sst);
            if (sst.has_float_left) {
                double sw = nb_box_w(s) + nb_edge_pad_h(s);
                double sh = nb_outer_h(s);
                if (line_x > 0 && line_x + sw > avail_w) { flow_y += line_h; line_x = 0; line_h = 0; }
                if (isme) { x += line_x; y += flow_y; *out_x = x; *out_y = y; return; }
                line_x += sw;
                if (sh > line_h) line_h = sh;
                in_float_run = 1;
            } else {
                if (in_float_run) { flow_y += line_h; line_x = 0; line_h = 0; in_float_run = 0; }
                if (isme) { y += flow_y; *out_x = x; *out_y = y; return; }
                flow_y += nb_outer_h(s);
            }
        }
    }
    *out_x = x; *out_y = y;
}
