/* nb_worker_append_child.c - appendChild helper (mechanical extract, single-TU include) */
#ifndef NBI_APPEND
#define NBI_APPEND 0
#endif
static int nbi_js_is_doc(JSContext *ctx, JSValueConst v);
static int nbi_do(JSContext *ctx, int argc, JSValueConst *argv, NbNode *self, int mode, JSValueConst this_val);
/* Inline dynamic-script execution on insertion (2026-12-13): a script
 * element with text content inserted into the document executes it
 * (once), then fires load. Loaders that fetch chunk text and inject
 * via createElement+text+appendChild previously hung forever - the
 * chunk never ran and no load event ever fired (measured on
 * accounts.google.com's boot loader). Src scripts are handled by
 * their existing paths; non-JS types (JSON/data blocks) are skipped. */
static void nb_script_maybe_exec_inline(JSContext *ctx, NbNode *ch) {
    if (!ch || !ch->tag || strcmp(ch->tag, "script")) return;
    const char *src = nb_attr_get(ch, "src");
    if (src && src[0]) return;
    const char *type = nb_attr_get(ch, "type");
    if (type && type[0]) {
        char tb[64];
        snprintf(tb, sizeof(tb), "%s", type);
        for (char *q = tb; *q; q++) *q = (char)tolower((unsigned char)*q);
        if (!strstr(tb, "javascript") && !strstr(tb, "ecmascript")) return;
    }
    JSValue w = push_node(ctx, ch);
    JSValue ran = JS_GetPropertyStr(ctx, w, "__nbInlineRan");
    int done = JS_ToBool(ctx, ran);
    JS_FreeValue(ctx, ran);
    if (done) { JS_FreeValue(ctx, w); return; }
    JS_SetPropertyStr(ctx, w, "__nbInlineRan", JS_NewBool(ctx, 1));
    JS_FreeValue(ctx, w);
    SB b = {0, 0, 0};
    for (NbNode *c = ch->first_child; c; c = c->next_sibling) {
        /* text children: parser-made carry "#text"; textContent-setter
         * made ones have NULL tag with text set (measured live). */
        if ((!c->tag || !strcmp(c->tag, "#text")) && c->text && !c->first_child)
            sb_put_n(&b, c->text, c->text_len ? c->text_len : strlen(c->text));
    }
    if (!b.s || !b.len) {
        free(b.s);
        /* script.text expando fallback (loaders set .text directly) */
        JSValue w2 = push_node(ctx, ch);
        JSValue tp = JS_GetPropertyStr(ctx, w2, "text");
        JS_FreeValue(ctx, w2);
        if (!JS_IsString(tp)) { JS_FreeValue(ctx, tp); return; }
        size_t tl = 0;
        const char *ts = JS_ToCStringLen(ctx, &tl, tp);
        JS_FreeValue(ctx, tp);
        if (!ts || !tl) { if (ts) JS_FreeCString(ctx, ts); return; }
        int erc2 = nb_execute_script_in_worker(ctx, "<inline>", ts, ch);
        JS_FreeCString(ctx, ts);
        nb_script_fire(ctx, ch, erc2 == 0 ? "load" : "error");
        return;
    }
    int erc = nb_execute_script_in_worker(ctx, "<inline>", b.s, ch);
    free(b.s);
    nb_script_fire(ctx, ch, erc == 0 ? "load" : "error");
}
static int nb_collect_script_children(NbNode *frag, NbNode **out, int maxout) {
    int n = 0;
    if (!frag) return 0;
    for (NbNode *c = frag->first_child; c && n < maxout; c = c->next_sibling)
        if (c->tag && !strcmp(c->tag, "script")) out[n++] = c;
    return n;
}
static JSValue nb_el_appendChild(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (argc < 1) return JS_ThrowTypeError(ctx, "appendChild: argument required");
    /* WebIDL conversion precedes pre-insert validation: appendChild(null)
       on a leaf node throws TypeError, not HierarchyRequestError
       (WPT Node-appendChild testLeaf). */
    if (!JS_IsObject(argv[0])) return JS_ThrowTypeError(ctx, "appendChild: argument is not a Node");
    if (!n) {
        JSValue nt = JS_GetPropertyStr(ctx, this_val, "nodeType");
        int32_t t=0; JS_ToInt32(ctx,&t,nt); JS_FreeValue(ctx,nt);
        if (t>0 && t!=1 && t!=9 && t!=11) return nb_throw_hierarchy(ctx, "HierarchyRequestError: parent cannot have children");
        if (nbi_js_is_doc(ctx, this_val)) {
            if (nbi_do(ctx, argc, argv, NULL, NBI_APPEND, this_val) < 0) return JS_EXCEPTION;
            return JS_DupValue(ctx, argv[0]);
        }
        return JS_NULL;
    }
    NbNode *ch = JS_IsObject(argv[0]) ? get_node(ctx, argv[0]) : NULL;
    if (!ch) {
        /* A Document wrapper has no NbNode here; still a hierarchy
           error, not a TypeError (pre-insert step 5). */
        JSValue ntv = JS_GetPropertyStr(ctx, argv[0], "nodeType");
        int32_t nt = 0; JS_ToInt32(ctx, &nt, ntv); JS_FreeValue(ctx, ntv);
        if (nt == 9) return nb_throw_hierarchy(ctx, "HierarchyRequestError: cannot append a Document");
        return JS_ThrowTypeError(ctx, "appendChild: argument is not a Node");
    }
    if (n->tag && !strcmp(n->tag, "template")) {   /* appends land in content */
        NbNode *frag = nb_template_content_frag(ctx, this_val, n);
        if (frag) n = frag;
    }
    if (ch == n) {
        /* ShadyDOM shadyUpgradeFragment flow: the stamped root fragment
         * was adopted AS the shadow root surrogate by the patched
         * attachShadow, so Polymer's subsequent appendChild(root) is
         * fragment-to-self with the children already in place - in
         * browsers ShadyDOM's patched appendChild makes this a no-op.
         * Mirror that for fragment self-appends only. */
        if (ch->tag && nb_is_doc_fragment_node(ch))
            return JS_DupValue(ctx, argv[0]);
        return nb_throw_hierarchy(ctx, "HierarchyRequestError: cannot append self");
    }
    /* Pre-insert: a Document node can never be inserted. */
    if (ch->tag && !strcmp(ch->tag, "#document"))
        return nb_throw_hierarchy(ctx, "HierarchyRequestError: cannot append a Document");
    /* Parent must be able to contain children: Document, DocumentFragment, Element. */
    if (!n->tag || !n->tag[0]) {
        return nb_throw_hierarchy(ctx, "HierarchyRequestError: parent cannot have children");
    } else if (!strcmp(n->tag, "#comment") || !strcmp(n->tag, "#pi") ||
               !strcmp(n->tag, "#doctype") || !strcmp(n->tag, "#cdata-section")) {
        return nb_throw_hierarchy(ctx, "HierarchyRequestError: parent cannot have children");
    }
    if (nb_is_doc_fragment_node(ch)) {
        if (nb_node_is_ancestor(ch, n))
            return nb_throw_hierarchy(ctx, "HierarchyRequestError: the fragment contains this node");
        NbNode *frag_scripts[16];
        int nscr = nb_collect_script_children(ch, frag_scripts, 16);
        orphan_remove(ch);
        nb_insert_fragment_children(ctx, n, ch, NULL);
        orphan_add(ch);
        for (int i = 0; i < nscr; i++) nb_script_maybe_exec_inline(ctx, frag_scripts[i]);
        return JS_DupValue(ctx, argv[0]);   /* spec returns the fragment */
    }
    node_detach(ch);
    orphan_remove(ch);
    local_append(n, ch);
    nb_mutation_notify_childlist(ctx, n, ch, NULL, NULL, NULL);
    nb_script_maybe_exec_inline(ctx, ch);

    /* If a script element with src is appended to head/body, fetch and execute it */
    if (ch && ch->tag && !strcmp(ch->tag, "script")) {
        fprintf(stderr, "DEBUG: script element appended, tag: %s\n", ch->tag);
        const char *src = nb_attr_get(ch, "src");
        fprintf(stderr, "DEBUG: script src: %s\n", src ? src : "(null)");
        if (src && src[0]) {
            /* Resolve URL against current page URL */
            char resolved_url[2048];
            resolve_doc_url(src, resolved_url, sizeof(resolved_url));

            /* Fetch the script content */
            char *rb = NULL; size_t rn = 0; int status = 0; char errbuf[256] = "";

            if (strncmp(resolved_url, "file:", 5) == 0) {
                const char *p = resolved_url + 5;
                while (*p == '/') p++;
                if (strncmp(p, "localhost", 9) == 0 && p[9] == '/') p += 10;
                char abspath[2048];
                snprintf(abspath, sizeof(abspath), "/%s", p);
                if (read_file(abspath, &rb, &rn)) status = 200;
                else snprintf(errbuf, sizeof(errbuf), "cannot read %s", abspath);
            } else if (strncmp(resolved_url, "http:", 5) == 0 || strncmp(resolved_url, "https:", 6) == 0) {
                /* Direct curl fallback */
                char cfgpath[1024] = "";
                char t1[] = "/tmp/nbfetch.XXXXXX";
                int fd1 = mkstemp(t1);
                if (fd1 < 0) {
                    snprintf(errbuf, sizeof(errbuf), "mkstemp failed");
                } else {
                    close(fd1);
                    snprintf(cfgpath, sizeof(cfgpath), "%s", t1);
                    FILE *cf = fopen(cfgpath, "w");
                    if (!cf) {
                        snprintf(errbuf, sizeof(errbuf), "cannot write curl config");
                    } else {
                        cfg_line(cf, "url", resolved_url);
                        cfg_line(cf, "user-agent", "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36");
                        cfg_line(cf, "max-time", "8");
                        fputs("silent\nlocation\nfail\n", cf);
                        {
                            char ckhdr[4096];
                            cookie_header_for_url(resolved_url, ckhdr, sizeof(ckhdr));
                            if (ckhdr[0]) cfg_line(cf, "header", ckhdr);
                        }
                        char hdrpath[256] = "";
                        {
                            char t3[] = "/tmp/nbfetchhdr.XXXXXX";
                            int fd3 = mkstemp(t3);
                            if (fd3 >= 0) { close(fd3); snprintf(hdrpath, sizeof(hdrpath), "%s", t3); cfg_line(cf, "dump-header", hdrpath); }
                        }
                        cfg_line(cf, "output", "/tmp/nbfetchbody");
                        fclose(cf);

                        char cmd[2048];
                        snprintf(cmd, sizeof(cmd), "curl -K '%s' 2>/dev/null", cfgpath);
                        int rc = system(cmd);
                        unlink(cfgpath);

                        if (rc == 0) {
                            FILE *bf = fopen("/tmp/nbfetchbody", "rb");
                            if (bf) {
                                fseek(bf, 0, SEEK_END);
                                long fsize = ftell(bf);
                                fseek(bf, 0, SEEK_SET);
                                if (fsize > 0 && fsize < 4 * 1024 * 1024) {
                                    rb = malloc((size_t)fsize + 1);
                                    if (rb) {
                                        rn = fread(rb, 1, (size_t)fsize, bf);
                                        rb[rn] = 0;
                                        status = 200;
                                    }
                                }
                                fclose(bf);
                            }
                            unlink("/tmp/nbfetchbody");
                            if (hdrpath[0]) unlink(hdrpath);
                        }
                    }
                }
            }

            if (status == 200 && rb && rn > 0) {
                char errbuf2[512];
                NbNode *prev_cs = g_current_script_node;
                g_current_script_node = ch;
                if (peval_budget(ctx, rb, rn, errbuf2, sizeof(errbuf2)) != 0) {
                    fprintf(stderr, "WERR| dynamic script appendChild %s: %s\n", resolved_url, errbuf2[0] ? errbuf2 : "eval error");
                }
                g_current_script_node = prev_cs;
                free(rb);
            } else {
                if (rb) free(rb);
                if (errbuf[0]) fprintf(stderr, "WERR| script load appendChild %s: %s\n", resolved_url, errbuf);
            }
        }
    }

    return push_node(ctx, ch);
}
