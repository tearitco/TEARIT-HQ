/* nb_worker_dom_walk_render.c - DOM walk/render serializer (mechanical extract, single-TU include) */
static int css_hidden(const NbNode *n);
/* Walker-local hidden test: same as css_hidden, except visibility on the
 * html/body roots does not prune (see the prune site below). display:none
 * on any ancestor-or-self still prunes, as do the never-rendered tags. */
static int walker_hidden(const NbNode *n) {
    for (const NbNode *a = n; a; a = a->parent) {
        const char *tag = a->tag ? a->tag : "";
        if (strcasecmp(tag, "head") == 0 || strcasecmp(tag, "style") == 0 ||
            strcasecmp(tag, "script") == 0 || strcasecmp(tag, "meta") == 0 ||
            strcasecmp(tag, "link") == 0 || strcasecmp(tag, "title") == 0 ||
            strcasecmp(tag, "noscript") == 0 || strcasecmp(tag, "template") == 0)
            return 1;
        /* aria-hidden="true" subtrees are decorative/hidden by intent;
         * without this they leak as raw-markup TEXT rows (measured on
         * accounts.google.com: the aria-hidden logo <img> and the
         * hiddenPassword trick field rendered as TEXT rows). The img
         * element ITSELF still emits its IMG row (browsers render
         * aria-hidden images; only the text leak is suppressed). */
        {
            const char *ah = nb_attr_get(a, "aria-hidden");
            if (ah && !strcasecmp(ah, "true") && !(a == n && !strcasecmp(tag, "img"))) return 1;
        }
        NbCssStyle st;
        nb_css_resolve(g_css, a, nb_attr_get(a, "style"), &st);
        if (strcmp(st.display, "none") == 0) return 1;
        int is_root = !strcasecmp(tag, "html") || !strcasecmp(tag, "body") ||
                      !strcasecmp(tag, "#document");
        if (!is_root && (strcmp(st.visibility, "hidden") == 0 ||
                         strcmp(st.visibility, "collapse") == 0))
            return 1;
    }
    return 0;
}
static void dom_walk_render(const NbNode *n, int *titled, SB *b, int no_text) {
    if (!n) return;
    const char *tg = n->tag;
    if (tg && (!strcmp(tg, "#comment") || !strcmp(tg, "#pi"))) return;
    /* display:none/visibility:hidden collapse the subtree from projection,
     * matching browser layout. Applies to parsed and JS-created nodes.
     * EXCEPT the html/body roots for visibility: a page (or the WPT
     * insertAdjacent tests, which set docElement.style.visibility=
     * "hidden" and never unset it) can leave the root visibility:hidden
     * while real content sits below; pruning at the root would erase
     * the whole projection. Roots still prune on display:none. */
    if (tg && strcmp(tg, "#document") != 0 && walker_hidden(n)) return;
    /* Raw-text/RCDATA bodies are data, not visible prose: script/style/
     * noscript/xmp/iframe/noembed/noframes/plaintext text now survives parsing
     * (JSON data islands, style rules, embedded markup strings) and must never
     * become a TEXT row. A <title> is handled below. */
    if (tg && (!strcasecmp(tg, "script") || !strcasecmp(tg, "style") || !strcasecmp(tg, "noscript")
            || !strcasecmp(tg, "xmp") || !strcasecmp(tg, "iframe") || !strcasecmp(tg, "noembed")
            || !strcasecmp(tg, "noframes") || !strcasecmp(tg, "plaintext")))
        return;
    /* REAL, NEW 2026-10-07 (live scroll-through: Wikipedia's own footer
     * farm rendered as article content) - prune chrome SUBTREES here,
     * structurally: nav/footer/aside landmarks + ARIA sectioning roles.
     * Same predicate family as the static extractor's tag_is_chrome()
     * (worker side of the lane split) - never text matching, so no site
     * can ever be hardcoded. Whole subtree unwalked. */
    if (tg) {
        if (!strcasecmp(tg, "nav") || !strcasecmp(tg, "footer") || !strcasecmp(tg, "aside"))
            return;
        const char *role = nb_attr_get(n, "role");
        if (role && (!strcasecmp(role, "navigation") || !strcasecmp(role, "banner") ||
                     !strcasecmp(role, "complementary") || !strcasecmp(role, "search") ||
                     !strcasecmp(role, "contentinfo")))
            return;
    }
    int caption_used = 0;   /* element's own text already surfaced as TITLE/LINK/IMG */
    if (tg && !strcasecmp(tg, "title") && !*titled) {
        SB t = {0, 0, 0};
        node_text_content(n, &t);
        rw_sel(b, n);
        rw_row(b, "TITLE", t.s ? t.s : "");
        free(t.s);
        *titled = 1;
        caption_used = 1;
    } else if (tg && !strcasecmp(tg, "a")) {
        const char *href = nb_attr_get(n, "href");
        if (href && *href) {
            SB t = {0, 0, 0};
            node_text_content(n, &t);
            char linkbuf[2048];
            snprintf(linkbuf, sizeof(linkbuf), "%s|%s", href, t.s && t.s[0] ? t.s : href);
            rw_sel(b, n);
            rw_row(b, "LINK", linkbuf);
            free(t.s);
            caption_used = 1;
        }
    } else if (tg && !strcasecmp(tg, "img")) {
        char srcbuf[1024] = "", altbuf[1024] = "";
        snprintf(srcbuf, sizeof(srcbuf), "%s", img_get_src(n));
        snprintf(altbuf, sizeof(altbuf), "%s", nb_attr_get(n, "alt"));
        if (!srcbuf[0]) {
            const char *attrs[] = {"data-src", "data-lazy-src", "data-original", "srcset", "data-srcset", NULL};
            for (int ai = 0; attrs[ai] && !srcbuf[0]; ai++) {
                const char *v = nb_attr_get(n, attrs[ai]);
                if (!v || !v[0]) continue;
                char raw[1024] = ""; snprintf(raw, sizeof(raw), "%s", v);
                char *pick = raw;
                if (strstr(attrs[ai], "srcset")) {
                    char *last = raw;
                    for (char *c = raw; *c; c++) if (*c == ',') last = c + 1;
                    while (*last == ' ' || *last == '\t') last++;
                    pick = last;
                    char *sp = pick; while (*sp && *sp != ' ' && *sp != '\t') sp++; *sp = 0;
                }
                while (*pick == ' ' || *pick == '\t') pick++;
                if (*pick) snprintf(srcbuf, sizeof(srcbuf), "%s", pick);
            }
        }
        if (srcbuf[0]) {
            int dw = 0, dh = 0;
            if (!img_get_decoded(n, &dw, &dh) && srcbuf[0]) {
                if (strncmp(srcbuf, "data:image/", 11) == 0) {
                    const char *comma = strchr(srcbuf, ',');
                    if (comma && strstr(srcbuf, ";base64,")) {
                        size_t png_len = 0;
                        unsigned char *png_data = b64_decode(comma+1, &png_len);
                        if (png_data && png_len) {
                            int w = 0, h = 0, comp = 0;
                            unsigned char *rgba = stbi_load_from_memory(png_data, (int)png_len, &w, &h, &comp, 4);
                            if (rgba) { img_set_decoded((NbNode *)n, w, h, rgba); dw = w; dh = h; }
                            free(png_data);
                        }
                    }
                }
            }
            char imgbuf[2048];
            if (img_get_decoded(n, &dw, &dh) && dw > 0 && dh > 0) {
                // Write decoded RGBA to temp file for renderer (Step 3 wire)
                char imgpath[256];
                snprintf(imgpath, sizeof(imgpath), "/tmp/nb_img_%p.png", (void*)n);
                // Find decoded data
                unsigned char *rgba = NULL;
                for (int i = 0; i < g_img_decoded_count; i++) if (g_img_decoded[i].n == n) { rgba = g_img_decoded[i].data; break; }
                if (rgba) stbi_write_png(imgpath, dw, dh, 4, rgba, dw * 4);
                snprintf(imgbuf, sizeof(imgbuf), "%s|%d|%d|%s|%s", srcbuf, dw, dh, imgpath, altbuf);
            } else {
                snprintf(imgbuf, sizeof(imgbuf), "%s|%s", srcbuf, altbuf);
            }
            rw_sel(b, n);
            /* Emit raw: rw_row() maps '|' to space, which would destroy IMG
             * field separators the manager parses (src|alt / src|w|h|path|alt). */
            for (char *q = imgbuf; *q; q++) { if (*q == '\n' || *q == '\r') *q = ' '; }
            if (b->len < RENDER_MAX) { sb_put(b, "IMG|"); sb_put(b, imgbuf); sb_put(b, "\n"); }
            caption_used = 1;
        }
    }
    /* the fetch.dom wire form carries an element's direct text inline on
     * the element node, so surface n->text itself (skip captions above and
     * whitespace-only runs, matching the static extractor) */
    if (!no_text && !caption_used && n->text && n->text[0] && strspn(n->text, " \t\r\n") < strlen(n->text)) {
        size_t L = strlen(n->text);
        char *copy = malloc(L + 1);
        /* #text nodes have no selector of their own; a click on their row
         * belongs to the element that owns them, as events would bubble. */
        const NbNode *seln = (n->tag && n->tag[0]) ? n : (n->parent ? n->parent : n);
        if (copy) { memcpy(copy, n->text, L + 1); rw_wrap(b, copy, seln); free(copy); }
    }
    /* A caption row (TITLE/LINK/IMG) already carries this element's whole
     * textContent, so a #text child must not be emitted a second time as a
     * TEXT row. Only TEXT is silenced; nested elements still render. */
    for (const NbNode *c = n->first_child; c; c = c->next_sibling)
        dom_walk_render(c, titled, b, no_text || caption_used);
}
