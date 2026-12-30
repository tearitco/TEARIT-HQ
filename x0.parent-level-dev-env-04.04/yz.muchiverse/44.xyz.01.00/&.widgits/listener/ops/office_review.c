/* office_review.c - the performance reviews on the board: `voice_ear toggle r` (the REVIEWS button) turns the office picture into the review table, page by page, and then back to the office.
 * Shows the latest closed quarter, then the open one, from the <calendar>/Y?-Q?/reviews.pdl that review_op writes; this file computes no score. <ui folder>/reviews.txt = the page shown, 0 or no file = the office.
 * Included by office.c. */
typedef struct { int n, rows, pages, y, q, open; char path[PL + 80]; } RvBook;
/* the two books there can be: [0] latest closed, [1] open. Returns the total number of pages */
static int of_review_books(RvBook b[2]) {
    CcStatus s; CcConf c; char dir[PL], l[300]; int total = 0; memset(b, 0, 2 * sizeof *b);
    if (!cc_walk(g_house, &s, NULL, NULL) || !cc_dir(g_house, dir, sizeof dir)) return 0;
    cc_conf(g_house, &c);
    for (int k = 0; k < 2; k++) {
        int q = k ? s.q : s.q - 1; if (q < 0) continue;
        snprintf(b[k].path, sizeof b[k].path, "%s/Y%d-Q%d/reviews.pdl", dir, q / c.per_year + 1, q % c.per_year + 1);
        FILE *f = fopen(b[k].path, "r"); if (!f) continue;
        char open[8] = "";
        if (fgets(l, sizeof l, f) && sscanf(l, "HEAD|%d|%d|%7[a-z]|%d|%d", &b[k].y, &b[k].q, open, &b[k].n, &b[k].rows) == 5 && b[k].rows > 0) {
            b[k].open = !strcmp(open, "open"); b[k].pages = b[k].n > 0 ? (b[k].n + b[k].rows - 1) / b[k].rows : 1; total += b[k].pages; }
        fclose(f);
    }
    return total;
}
static void of_review_file(char *p, size_t cap) { snprintf(p, cap, "%s", g_ui); char *s = strrchr(p, '/'); if (s) snprintf(s + 1, cap - (size_t)(s + 1 - p), "reviews.txt"); }
static int of_review_page(void) {
    char p[PL + 40]; int n = 0; of_review_file(p, sizeof p); FILE *f = fopen(p, "r"); if (!f) return 0;
    if (fscanf(f, "%d", &n) != 1) n = 0;
    fclose(f); return n > 0 ? n : 0;
}
static int of_review_toggle(void) {
    RvBook b[2]; int total = of_review_books(b), n = of_review_page() + 1; if (n > total) n = 0;
    char p[PL + 40], tmp[PL + 56]; of_review_file(p, sizeof p); snprintf(tmp, sizeof tmp, "%s.%d", p, (int)getpid());
    FILE *f = fopen(tmp, "w"); if (!f) return 1;
    fprintf(f, "%d\n", n); fclose(f); if (rename(tmp, p)) { unlink(tmp); return 1; }
    return 0;
}
static unsigned long of_review_sig(int page) {
    if (!page) return 0;
    RvBook b[2]; of_review_books(b); unsigned long h = (unsigned long)page;
    for (int k = 0; k < 2; k++) { struct stat st; if (b[k].path[0] && !stat(b[k].path, &st)) h = h * 1000003UL + (unsigned long)st.st_mtime * 31 + (unsigned long)st.st_size; }
    return h;
}
static void of_left(const char *t, int x, int y, int maxw, int s, unsigned rgb) {
    int n = (int)strlen(t), fit = (maxw + s) / (6 * s); if (n > fit) n = fit;
    for (int i = 0; i < n; i++, x += 6 * s) of_glyph((unsigned char)t[i], x, y, s, rgb);
}
static void of_review_draw(int page, int top) {
    RvBook books[2]; int total = of_review_books(books); if (!total) { of_text("NO REVIEWS YET", of_w / 2, top + 40, of_w, 2, 0xffffff); return; }
    if (page > total) page = total;
    int k = 0, at = page - 1; while (k < 1 && at >= books[k].pages) at -= books[k++].pages;
    const RvBook *b = &books[k]; FILE *f = fopen(b->path, "r"); if (!f) return;
    int s = of_w >= 640 ? 2 : 1, cw = 6 * s, u = s == 2 ? 24 : 16;
    /* columns, in characters after the portrait */
    static const int col[6] = { 0, 23, 29, 36, 41, 48 }; static const char *const head[6] = { "EMPLOYEE", "DONE", "TESTS", "BAD", "SCORE", "PAY" };
    int x0 = (of_w - (u + 8 + 55 * cw)) / 2; if (x0 < 4) x0 = 4;
    int tx = x0 + u + 8, y = top + 6;
    char t[200], rule[2][100] = { "", "" }, l[300];
    snprintf(t, sizeof t, "REVIEWS  YEAR %d Q%d%s   PAGE %d/%d", b->y, b->q, b->open ? " SO FAR" : "", page, total);
    of_rect(0, top, of_w, of_h - top, 0x17151a);
    of_text(t, of_w / 2, y, of_w, s, 0xffd866); y += 7 * s + 12;
    for (int c = 0; c < 6; c++) of_left(head[c], tx + col[c] * cw, y, 9 * cw, s, 0x9aa4b2);
    y += 7 * s + 5; of_rect(x0, y - 2, of_w - 2 * x0, 2, OF_LINE); y += 2;
    int rh = (of_h - y - 62) / b->rows; if (rh > u + 6) rh = u + 6;
    if (rh < 7 * s + 2) rh = 7 * s + 2;
    int row = -1, first = at * b->rows;
    while (fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n")] = 0;
        if (!strncmp(l, "RULE|", 5)) { char *m = strchr(l + 5, '|'); if (m) { *m = 0; snprintf(rule[1], sizeof rule[1], "%s", m + 1); } snprintf(rule[0], sizeof rule[0], "%s", l + 5); continue; }
        if (strncmp(l, "ROW|", 4)) continue;
        if (++row < first || row >= first + b->rows) continue;
        char *v[7]; int n = 0; for (char *q = strtok(l + 4, "|"); q && n < 7; q = strtok(NULL, "|")) v[n++] = q;
        if (n < 7) continue;
        if ((row - first) & 1) of_rect(x0, y, of_w - 2 * x0, rh, 0x211f26);
        OrgStyle st; org_style(g_house, v[0], &st);
        int uu = rh < u ? rh : u, py = y + (rh - uu) / 2;
        if (st.art[0] == '@') of_own(st.art + 1, st.band, x0, py, uu); else if (st.art[0]) of_blit(st.art, x0, py, uu, uu);
        int scored = strcmp(v[5], "-") != 0, gy = y + (rh - 7 * s) / 2;
        for (int c = 0; c < 6; c++) {
            const char *val = v[c + 1]; unsigned rgb = c == 0 ? 0xffffff : c == 4 && scored ? (val[0] == '-' ? 0xff6b6b : 0x7ee787) : c == 5 && scored ? 0xffd866 : 0xc9d6ea;
            if (c == 4 && !scored) { val = "NO DATA"; rgb = 0x77727f; }
            if (c == 5 && !scored) continue;
            of_left(val, tx + col[c] * cw, gy, (c == 0 ? 22 : c == 4 && !scored ? 8 : 6) * cw, s, rgb);
        }
        y += rh;
    }
    fclose(f);
    of_text("- MEANS NO DATA     PLAY COINS - NO REAL MONEY", of_w / 2, of_h - 52, of_w, s, 0x9aa4b2);
    of_text(rule[0], of_w / 2, of_h - 32, of_w, 1, 0x9aa4b2);
    of_text(rule[1], of_w / 2, of_h - 18, of_w, 1, 0x9aa4b2);
}
