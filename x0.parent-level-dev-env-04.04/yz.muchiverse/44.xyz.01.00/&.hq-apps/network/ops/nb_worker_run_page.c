/* nb_worker_run_page.c - page load/run helper (mechanical extract, single-TU include) */
static void run_page(void) {
    /* phase-2 (commit 7): per-page event/timer/microtask state. The previous
     * LOAD's held callbacks belong to the old heap — release them FIRST, then
     * reset the counters so live_teardown()'s free_held_callbacks is a no-op. */
    if (g_live_ctx) free_held_callbacks(g_live_ctx);
    g_timer_count = 0; g_evl_count = 0; g_onprop_count = 0;
    g_next_id = 1; g_invocations = 0; g_raf_fires = 0;
    g_pending_err = 0; g_pending_errmsg[0] = 0;
    g_scroll_x = 0; g_scroll_y = 0;

    /* rung-6 slice 2: only the daemon (manager) can act on navigation. */
    g_nav_kind[0] = 0; g_nav_url[0] = 0; g_nav_count = 1;
    g_nav_emit = !g_cli;

    /* rung-6: sessionStorage is per-LOAD — fresh session for this page. */
    g_ss_count = 0;

    /* devtools console EVAL: a previous LOAD may still have its resident
     * heap + DOM alive; tear it down before building this page. */
    live_teardown();

    g_dom_root = NULL;
    g_orphans = NULL;
    g_css = NULL;
    node_index_reset();

    /* build the DOM tree from the manager's fetch.dom (if present) */
    fprintf(stderr, "DEBUG: g_fetch_dom = '%s'\n", g_fetch_dom);
    if (g_fetch_dom[0]) {
        FILE *df = fopen(g_fetch_dom, "rb");
        if (!df) {
            /* SILENT BEFORE (2026-10-13): a fetch.dom the worker cannot
             * open left g_dom_root NULL and the page rendered as its
             * title only, with STATUS ok. */
            char m[900];
            snprintf(m, sizeof(m),
                     "DOM: cannot open fetch.dom (%s) - the page will render as its title only",
                     g_fetch_dom);
            send_worker_error(m);
        } else {
            fprintf(stderr, "DEBUG: loading DOM from fetch.dom\n");
            g_dom_root = nb_dom_load(df);
            fclose(df);
            fprintf(stderr, "DEBUG: nb_dom_load returned %p\n", (void*)g_dom_root);
            if (!g_dom_root) {
                /* Same silence, same consequence. nb_dom_load() reads the
                 * nb_serialize() wire format, not HTML - anything else
                 * (an HTML file, a stray comment at the top) returns
                 * NULL, which until now looked exactly like a page with
                 * no content. */
                send_worker_error("DOM: fetch.dom did not deserialize "
                                  "(nb_dom_load returned NULL; the file must be "
                                  "nb_serialize output, not HTML) - the page will "
                                  "render as its title only");
            } else {
                fprintf(stderr, "DEBUG: DOM loaded, root tag: %s, children: %d\n", g_dom_root->tag ? g_dom_root->tag : "NULL", g_dom_root->first_child ? 1 : 0);
                if (g_dom_root->first_child) {
                    for (NbNode *c = g_dom_root->first_child; c; c = c->next_sibling) {
                        fprintf(stderr, "DEBUG: child tag: %s\n", c->tag ? c->tag : "NULL");
                    }
                }
            }
        }
    } else if (g_cli) {
        /* standalone nbjs: give the page an empty document/body */
        static const char empty_html[] = "<html><body></body></html>";
        g_dom_root = nb_parse_html(empty_html, sizeof(empty_html) - 1);
    }
    if (!g_dom_root) {
        /* Scripts need at least a document scaffold (head/body) to run.
         * CF managed-challenge bootstrap appends to document.head and
         * crashes on a NULL DOM (2026-11-30 diag: pexels challenge). */
        static const char empty_html[] = "<html><head></head><body></body></html>";
        g_dom_root = nb_parse_html(empty_html, sizeof(empty_html) - 1);
    }

    /* rung 7: parse the LOAD-delivered stylesheet into a rule cache.
     * nb_css_parse accepts empty files (nr==0), so no special casing
     * needed when there are no inline <style> blocks. */
    if (g_style_css[0]) {
        char *sc = NULL; size_t sn = 0;
        if (read_file(g_style_css, &sc, &sn)) {
            /* G2.5 (2026-11-04): parse WITH the viewport the page was laid
             * out in, so an @media block whose query matches becomes real
             * rules. g_viewport_px is set by the LOAD handler (field 6, the
             * pane's content width) before run_page() is called, and it is
             * the same value window.innerWidth reports - one viewport, one
             * number, so a page's own JS and its CSS cannot disagree about
             * how wide it is. viewport 0 (unmeasured) keeps the old
             * skip-every-@media behaviour. */
            g_css = nb_css_parse_vp(sc, sn, (int)g_viewport_px);
            free(sc);
        }
    }

    /* Read page.js FIRST to detect modules BEFORE creating runtime. */
    char *src = NULL;
    size_t src_n = 0;
    if (!read_file_big(g_page_js, &src, &src_n)) {
        send_status("STATUS err:cannot read page.js");
        live_teardown();
        return;
    }
    if (src_n == 0) { free(src); send_status("STATUS ok"); return; }

    /* Detect if page has any module scripts (by checking for marker). */
    int has_module = 0;
    if (src_n >= 15 && memcmp(src, "/*nbjs-module*/", 15) == 0) has_module = 1;
    else {
        const char *p = src;
        for (; p + 15 < src + src_n; p++) {
            if (p[0] == '/' && p[1] == '*' && memcmp(p, "/*nbjs-module*/", 15) == 0) {
                has_module = 1; break;
            }
        }
    }

    if (has_module) {
        /* Module page: use a completely isolated, non-resident runtime.
         * Module evaluation corrupts the runtime (GC list not empty), so we
         * create a fresh runtime, run the page, and free it immediately.
         * No resident context = no EVAL support for module pages. */
        JSRuntime *rt = JS_NewRuntime();
        nb_watchdog_install(rt);
        if (!rt) { free(src); send_status("STATUS err:heap"); return; }
        JSContext *ctx = JS_NewContext(rt);
        if (!ctx) { JS_FreeRuntime(rt); free(src); send_status("STATUS err:heap"); return; }
        install_host(ctx);

        /* rung 7: the worker's CSS resolve wins over install_host's
         * minimal __nb_ges default (the prelude reads __nb_ges at call time). */
        JSValue ge = JS_GetGlobalObject(ctx);
        JS_SetPropertyStr(ctx, ge, "__nb_ges",
                          JS_NewCFunction(ctx, nb_ges_rich, "__nb_ges", 1));
        JS_FreeValue(ctx, ge);

        /* rung-6 prelude: swallow its own failure, page continues */
        (void)peval_budget(ctx, g_js_prelude, strlen(g_js_prelude), NULL, 0);

        boot_install_safe(ctx);

        /* For module pages in isolated runtime: strip 'export ' and module markers,
         * evaluate as classic script to avoid JS_EVAL_TYPE_MODULE GC corruption. */
        {
            char *buf = malloc(src_n + 1);
            if (buf) {
                size_t j = 0;
                for (size_t i = 0; i < src_n; ) {
                    if (i + 7 <= src_n && memcmp(src + i, "export ", 7) == 0) {
                        i += 7;
                    } else if (i + 6 <= src_n && memcmp(src + i, "export", 6) == 0 &&
                               (i+6 == src_n || isspace((unsigned char)src[i+6]))) {
                        i += 6;
                    } else if (i + 15 <= src_n && memcmp(src + i, "/*nbjs-module*/", 15) == 0) {
                        i += 15;
                        /* skip optional whitespace/newline after marker */
                        while (i < src_n && (src[i] == '\n' || src[i] == '\r' || src[i] == ' ' || src[i] == '\t'))
                            i++;
                    } else {
                        buf[j++] = src[i++];
                    }
                }
                buf[j] = 0;
                run_scripts_slices(ctx, buf, j);
                free(buf);
            } else {
                run_scripts_slices(ctx, src, src_n);
            }
        }
        free(src);

        /* phase-2: lifecycle + event loop — timers/microtasks now fire */
        int ev_err = run_event_loop(ctx);
        if (ev_err) {
            char msg[1100];
            snprintf(msg, sizeof(msg), "STATUS err:%s",
                     g_pending_errmsg[0] ? g_pending_errmsg : "event loop error");
            send_status(msg);
            JS_FreeContext(ctx);
            JS_FreeRuntime(rt);
            return;
        }

        /* Emit RENDER rows from the post-JS DOM, then STATUS. */
        SB r = {0, 0, 0};
        dom_render_rows(&r);
        if (r.s && r.s[0]) {
            size_t rn = strlen(r.s);
            char *pay = NULL;
            size_t pn = 0;
            if (rn < RENDER_MAX) {
                pn = 7 + rn;
                pay = malloc(pn + 1);
                if (pay) {
                    memcpy(pay, "RENDER\n", 7);
                    memcpy(pay + 7, r.s, rn);
                    pay[pn] = 0;
                    send_payload(pay, pn);
                }
            }
            free(pay);
            /* Record what we just pushed so tick_slice() does not resend an
             * identical frame when ticking is armed (G1.3 idle-page silence). */
            free(g_last_push);
            g_last_push = r.s;
            r.s = NULL;
        }
        free(r.s);

        /* Navigation handling */
        if (g_nav_emit && g_nav_kind[0]) {
            char pay[4600];
            int pn = 0;
            if (g_nav_kind[0] == 'B' || g_nav_kind[0] == 'F')
                pn = snprintf(pay, sizeof(pay), "NAV\n%s\n%d\n", g_nav_kind,
                              g_nav_count > 0 ? g_nav_count : 1);
            else
                pn = snprintf(pay, sizeof(pay), "NAV\n%s\n%s\n", g_nav_kind, g_nav_url);
            if (pn > 0 && pn < (int)sizeof(pay)) {
                char *ppay = malloc((size_t)pn + 1);
                if (ppay) {
                    memcpy(ppay, pay, (size_t)pn); ppay[pn] = 0;
                    send_payload(ppay, (size_t)pn);
                    free(ppay);
                }
            }
        }

        /* Free the isolated runtime immediately - no resident context */
        JS_FreeContext(ctx);
        JS_FreeRuntime(rt);
        g_module_page_loaded = 1;
        send_status("STATUS ok (no EVAL for module pages)");
    } else {
        /* Classic page: use the standard resident runtime for EVAL support. */
        JSRuntime *rt = JS_NewRuntime();
        nb_watchdog_install(rt);
        if (!rt) { free(src); live_teardown(); send_status("STATUS err:heap"); return; }
        JSContext *ctx = JS_NewContext(rt);
        if (!ctx) { JS_FreeRuntime(rt); free(src); live_teardown(); send_status("STATUS err:heap"); return; }
        g_live_rt = rt;
        g_live_ctx = ctx;   /* resident from here on — kept alive for EVAL */
        install_host(ctx);

        /* rung 7: the resident worker's CSS resolve wins over install_host's
         * minimal __nb_ges default (the prelude reads __nb_ges at call time). */
        JSValue ge = JS_GetGlobalObject(ctx);
        JS_SetPropertyStr(ctx, ge, "__nb_ges",
                          JS_NewCFunction(ctx, nb_ges_rich, "__nb_ges", 1));
        JS_FreeValue(ctx, ge);

        /* rung-6 prelude: swallow its own failure, page continues */
        (void)peval_budget(ctx, g_js_prelude, strlen(g_js_prelude), NULL, 0);

        boot_install_safe(ctx);

        /* Window named properties must exist before page scripts run
           (2026-12-10: WPT computed-grid-column reads bare `target` in a
           test() callback - DOMContentLoaded registration was too late).
           Re-run the prelude's registrar now that the DOM is installed. */
        {
            JSValue gv = JS_GetGlobalObject(ctx);
            JSValue reg = JS_GetPropertyStr(ctx, gv, "_nb_register_named");
            if (JS_IsFunction(ctx, reg)) {
                JSValue rr = JS_Call(ctx, reg, JS_UNDEFINED, 0, NULL);
                if (JS_IsException(rr)) { JSValue ex = JS_GetException(ctx); JS_FreeValue(ctx, ex); }
                JS_FreeValue(ctx, rr);
            }
            JS_FreeValue(ctx, reg);
            JS_FreeValue(ctx, gv);
        }

        /* NB_WIZ_TRACE=1 diagnostic (2026-12-13): trap WIZ_global_data
         * assignment + SNlM0e reads to trace Google's XSRF token capture
         * (configure-time read returns null in the live worker while the
         * value is present post-load). Logs land in window.__wizreads. */
        {
            const char *wt = getenv("NB_WIZ_TRACE");
            if (wt && wt[0] == '1') {
                const char *snip =
                    "(function(){try{var store=null;window.__wizreads=[];"
                    "function wrap(v){if(!v||typeof v!==\"object\")return v;return new Proxy(v,{"
                    "get:function(t,k){if(k===\"SNlM0e\"){try{window.__wizreads.push(\"READ \"+String(t[k]).slice(0,24)+\" :: \"+new Error().stack.split(\"\\n\").slice(1,4).join(\" | \"));}catch(e){}}return t[k];},"
                    "has:function(t,k){return k in t;}});}"
                    "Object.defineProperty(window,\"WIZ_global_data\",{configurable:true,get:function(){return store;},"
                    "set:function(v){store=wrap(v);try{window.__wizreads.push(\"SET SNlM0e=\"+(v?typeof v.SNlM0e:\"nullv\"));}catch(e){}}});"
                    "var oi=Array.prototype.indexOf;Array.prototype.indexOf=function(x){var r=oi.apply(this,arguments);try{if(this.length===2&&this[0]===\"POST\"&&this[1]===\"PUT\"){window.__wizreads.push(\"VA Pn idxOf(\"+String(x)+\")=\"+r+\" :: \"+new Error().stack.split(\"\\n\").slice(1,3).join(\" | \"));}}catch(e){}return r;};"
                    "function isWqAt(o){try{return !!(o&&typeof o===\"object\"&&o.wa&&o.wa.ea===\"at\");}catch(e){return false;}}"
                    "var ap=Array.prototype.push;Array.prototype.push=function(x){if(isWqAt(x)){try{window.__wizreads.push(\"PUSH at-param :: \"+new Error().stack.split(\"\\n\").slice(1,4).join(\" | \"));}catch(e){}}return ap.apply(this,arguments);};"
                    "if(Array.prototype.includes){var ai=Array.prototype.includes;Array.prototype.includes=function(x){var r=ai.apply(this,arguments);if(isWqAt(x)){try{window.__wizreads.push(\"INCLUDES at-param -> \"+r+\" :: \"+new Error().stack.split(\"\\n\").slice(1,4).join(\" | \"));}catch(e){}}return r;};}"
                    "var apx=Array.prototype.push;Array.prototype.push=function(x){try{if(x&&typeof x===\"object\"&&\"wa\" in x&&window.__wizreads.length<400){window.__wizreads.push(\"PUSHANY wa=\"+(typeof x.wa)+\" ea=\"+String(x.wa&&x.wa.ea).slice(0,20)+\" ctor=\"+(x.constructor&&x.constructor.name));}}catch(e){}return apx.apply(this,arguments);};"
                    "try{var OMO=window.MutationObserver;if(typeof OMO===\"function\"){window.MutationObserver=function(cb){var n=0;return new OMO(function(recs,obs){n++;if(n<=25||n%200===0){try{console.log(\"MOWRAP n=\"+n+\" recs=\"+recs.length+\" :: \"+String(new Error().stack).split(\"\\n\").slice(1,5).join(\" | \"));}catch(e){}}return cb.call(this,recs,obs);});};window.MutationObserver.prototype=OMO.prototype;}}catch(e){}"
                    "try{['IntersectionObserver','ResizeObserver','PerformanceObserver'].forEach(function(nm){var OC=window[nm];if(typeof OC===\"function\"){window[nm]=function(cb,opts){var n2=0;var self=this;return new OC(function(a,b){n2++;if(n2<=15||n2%500===0){try{console.log(\"OBSWrap \"+nm+\" n=\"+n2+\" entries=\"+(a?a.length:0)+\" :: \"+String(new Error().stack).split(\"\\n\").slice(1,4).join(\" | \"));}catch(e){}}return cb.apply(self,arguments);},opts);};window[nm].prototype=OC.prototype;}});}catch(e){}"
                    "try{var __tn=0;var __ot=Promise.prototype.then;Promise.prototype.then=function(a,b){__tn++;if(__tn%3000===0){try{console.log(\"PROMISETHEN n=\"+__tn+\" :: \"+String(new Error().stack).split(\"\\n\").slice(1,6).join(\" | \"));}catch(e){}}return __ot.call(this,a,b);};window.__promiseThenCount=function(){return __tn;};}catch(e){}"
                    "try{if(typeof window.queueMicrotask===\"function\"){var __oq=window.queueMicrotask;var __qn=0;window.queueMicrotask=function(cb){__qn++;if(__qn%2000===0){try{console.log(\"QMWRAP n=\"+__qn+\" :: \"+String(new Error().stack).split(\"\\n\").slice(1,6).join(\" | \"));}catch(e){}}return __oq(cb);};}}catch(e){}"
                    "try{var __gn=0;var __ogbcr=Element.prototype.getBoundingClientRect;if(__ogbcr){Element.prototype.getBoundingClientRect=function(){__gn++;if(__gn%50===0){try{console.log(\"GBCRWRAP n=\"+__gn+\" :: \"+String(new Error().stack).split(\"\\n\").slice(1,6).join(\" | \"));}catch(e){}}return __ogbcr.apply(this,arguments);};}}catch(e){}"
                    "try{var __pn=0;var onow=performance.now.bind(performance);performance.now=function(){__pn++;if(__pn%20000===0){try{console.log(\"NOWWRAP n=\"+__pn+\" :: \"+String(new Error().stack).split(\"\\n\").slice(1,6).join(\" | \"));}catch(e){}}return onow();};}catch(e){}"
                    "try{var __cn=0;var ogcs=window.getComputedStyle;if(ogcs){window.getComputedStyle=function(el,p){__cn++;if(__cn%100===0){try{console.log(\"GCSWRAP n=\"+__cn+\" :: \"+String(new Error().stack).split(\"\\n\").slice(1,6).join(\" | \"));}catch(e){}}return ogcs.call(window,el,p);};}}catch(e){}"
                    "try{if(window.requestAnimationFrame){var __rn=0;var oraf0=window.requestAnimationFrame;window.requestAnimationFrame=function(cb){__rn++;if(__rn%2000===0){try{console.log(\"RAFWRAP n=\"+__rn+\" :: \"+String(new Error().stack).split(\"\\n\").slice(1,6).join(\" | \"));}catch(e){}}return oraf0.call(window,cb);};}}catch(e){}"
                    "try{if(window.customElements&&window.customElements.whenDefined){var owd=customElements.whenDefined.bind(customElements);customElements.whenDefined=function(n){console.log(\"WDWRAP whenDefined:\"+n);return owd(n);};var odf=customElements.define.bind(customElements);customElements.define=function(n,c,o){console.log(\"WDWRAP define:\"+n);return odf(n,c,o);};}}catch(e){}"
                    ""
                    "}catch(e){}})();";
                (void)peval_budget(ctx, snip, strlen(snip), NULL, 0);
            }
        }
        run_scripts_slices(ctx, src, src_n);
        free(src);

        /* phase-2 (commit 7): lifecycle + event loop — timers/microtasks now fire */
        int ev_err = run_event_loop(ctx);
        if (ev_err) {
            char msg[1100];
            snprintf(msg, sizeof(msg), "STATUS err:%s",
                     g_pending_errmsg[0] ? g_pending_errmsg : "event loop error");
            send_status(msg);
            live_teardown();
            return;
        }

        /* step 4: emit RENDER rows from the post-JS DOM, then STATUS. The
         * manager merges these into page.state.txt so JS mutations show. */
        SB r = {0, 0, 0};
        dom_render_rows(&r);
        if (r.s && r.s[0]) {
            size_t rn = strlen(r.s);
            char *pay = NULL;
            size_t pn = 0;
            if (rn < RENDER_MAX) {
                pn = 7 + rn;                       /* "RENDER\n" + rows */
                pay = malloc(pn + 1);
                if (pay) {
                    memcpy(pay, "RENDER\n", 7);
                    memcpy(pay + 7, r.s, rn);
                    pay[pn] = 0;
                    send_payload(pay, pn);
                }
            }
            free(pay);
            /* Record what we just pushed so tick_slice() does not resend an
             * identical frame when ticking is armed (G1.3 idle-page silence). */
            free(g_last_push);
            g_last_push = r.s;
            r.s = NULL;
        }
        free(r.s);

        /* rung-6 slice 2: if the page asked to navigate, ship a NAV frame so the
         * manager follows it through its own fetch/stack machinery (manager
         * worker_load captures it, the main loop consumes it next tick). */
        if (g_nav_emit && g_nav_kind[0]) {
            char pay[4600];
            int pn = 0;
            if (g_nav_kind[0] == 'B' || g_nav_kind[0] == 'F')  /* BACK/FORWARD: step count */
                pn = snprintf(pay, sizeof(pay), "NAV\n%s\n%d\n", g_nav_kind,
                              g_nav_count > 0 ? g_nav_count : 1);
            else
                pn = snprintf(pay, sizeof(pay), "NAV\n%s\n%s\n", g_nav_kind, g_nav_url);
            if (pn > 0 && pn < (int)sizeof(pay)) {
                char *ppay = malloc((size_t)pn + 1);
                if (ppay) {
                    memcpy(ppay, pay, (size_t)pn); ppay[pn] = 0;
                    send_payload(ppay, (size_t)pn);
                    free(ppay);
                }
            }
        }

        /* devtools console EVAL: keep the heap + DOM tree resident so an
         * eval:<js> snippet can run against this page context (see cmd_eval);
         * live_teardown() reclaims it at the next LOAD / QUIT / error. */
        fprintf(stderr, "DEBUG: run_page end g_live_ctx=%p\n", (void*)g_live_ctx);
        send_status("STATUS ok");
    }
}
