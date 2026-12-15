/* nb_worker_script_src_helpers.c - script src storage and execution helpers (mechanical extract, single-TU include) */
/* ---- script src getter/setter for dynamic script loading (Cloudflare challenge) ---- */
/* This file is included long before the event machinery; declare what
 * nb_script_fire needs (signatures must match the later definitions). */
static int dispatch_event(JSContext *ctx, int kind, NbNode *node, JSValue ev, int bubbles);
static JSValue get_global_attr(JSContext *ctx, const char *name);
#define NB_SCRIPT_EVT_NODE 1   /* EVT_NODE in nb_worker_eval_watchdog.c */
#define MAX_SCRIPT_SRC 256
static struct { NbNode *n; char src[1024]; } g_script_src[256];
static int g_script_src_count = 0;
static NbNode *g_current_script_node = NULL;
static JSValue push_node(JSContext *ctx, NbNode *n);
static JSValue nb_doc_currentScript(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    if (g_current_script_node) return push_node(ctx, g_current_script_node);
    return JS_NULL;
}

static void script_set_src(NbNode *n, const char *s) {
    for (int i = 0; i < g_script_src_count; i++) if (g_script_src[i].n == n) { snprintf(g_script_src[i].src, sizeof(g_script_src[i].src), "%s", s); return; }
    if (g_script_src_count < MAX_SCRIPT_SRC) { g_script_src[g_script_src_count].n = n; snprintf(g_script_src[g_script_src_count].src, sizeof(g_script_src[g_script_src_count].src), "%s", s); g_script_src_count++; }
}

static const char *script_get_src(const NbNode *n) {
    for (int i = 0; i < g_script_src_count; i++) if (g_script_src[i].n == n) return g_script_src[i].src;
    return nb_attr_get(n, "src");
}

/* Execute a script in the worker context. Called from script src setter.
 * Returns 0 on success. */
static int nb_execute_script_in_worker(JSContext *ctx, const char *script_url, const char *script_src, NbNode *script_node) {
    if (!script_src || !script_src[0]) return -1;
    char errbuf[512];
    NbNode *prev_cs = g_current_script_node;
    g_current_script_node = script_node;
    int rc = peval_budget(ctx, script_src, strlen(script_src), errbuf, sizeof(errbuf));
    if (rc != 0) {
        fprintf(stderr, "WERR| dynamic script %s: %s\n", script_url, errbuf[0] ? errbuf : "eval error");
    }
    g_current_script_node = prev_cs;
    return rc;
}
/* Deferred dynamic-script execution (2026-12-13): browsers execute
 * dynamically-inserted scripts asynchronously - after the setter and
 * the loader's surrounding synchronous setup - never inside the src
 * assignment itself. Synchronous execution stranded Google's module
 * loader factories on accounts.google.com (factories appended to an
 * already-loaded module never run; the transport service's XSRF
 * param registration silently never happened). Queue execution as a
 * microtask job; load/error fires right after, as before. */
static void nb_script_fire(JSContext *ctx, NbNode *n, const char *type);
/* blob: URL content lookup (2026-12-13): URL.createObjectURL registers
 * blobs in window.__nbBlobUrls (prelude), bytes in __nb_bytes (the C
 * Blob). Script loads and fetches of blob: URLs previously always
 * errored, so loaders that inject chunks via blob URLs (Google's
 * boot loader among them) hung forever. Returns a malloc'd copy. */
static int nb_blob_lookup(JSContext *ctx, const char *url, char **out, size_t *out_len) {
    if (!url || strncmp(url, "blob:", 5) != 0) return 0;
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue reg = JS_GetPropertyStr(ctx, g, "__nbBlobUrls");
    JS_FreeValue(ctx, g);
    if (!JS_IsObject(reg)) { JS_FreeValue(ctx, reg); return 0; }
    JSValue blob = JS_GetPropertyStr(ctx, reg, url);
    JS_FreeValue(ctx, reg);
    if (!JS_IsObject(blob)) { JS_FreeValue(ctx, blob); return 0; }
    JSValue bytes = JS_GetPropertyStr(ctx, blob, "__nb_bytes");
    JS_FreeValue(ctx, blob);
    if (!JS_IsString(bytes)) { JS_FreeValue(ctx, bytes); return 0; }
    size_t n = 0;
    const char *s = JS_ToCStringLen(ctx, &n, bytes);
    JS_FreeValue(ctx, bytes);
    if (!s) return 0;
    *out = malloc(n + 1);
    if (*out) { memcpy(*out, s, n); (*out)[n] = 0; *out_len = n; }
    JS_FreeCString(ctx, s);
    return *out != NULL;
}
typedef struct { char *url; char *src; NbNode *node; } NbPendingScript;
static NbPendingScript g_pending_scripts[64];
static JSValue nb_script_exec_job(JSContext *ctx, int argc, JSValueConst *argv) {
    int32_t idx = -1;
    if (argc > 0) JS_ToInt32(ctx, &idx, argv[0]);
    if (idx < 0 || idx >= 64) return JS_UNDEFINED;
    NbPendingScript *ps = &g_pending_scripts[idx];
    if (!ps->src) return JS_UNDEFINED;
    char *url = ps->url, *src = ps->src;
    NbNode *node = ps->node;
    ps->url = NULL; ps->src = NULL; ps->node = NULL;
    int erc = nb_execute_script_in_worker(ctx, url, src, node);
    nb_script_fire(ctx, node, erc == 0 ? "load" : "error");
    free(url); free(src);
    return JS_UNDEFINED;
}
static int nb_script_enqueue(JSContext *ctx, const char *url, const char *src, NbNode *node) {
    for (int i = 0; i < 64; i++) {
        if (g_pending_scripts[i].src) continue;
        g_pending_scripts[i].url = strdup(url);
        g_pending_scripts[i].src = strdup(src);
        g_pending_scripts[i].node = node;
        JSValue jv = JS_NewInt32(ctx, i);
        if (JS_EnqueueJob(ctx, nb_script_exec_job, 1, &jv) < 0) {
            JS_FreeValue(ctx, jv);
            /* queue unavailable: fall back to synchronous execution */
            int erc = nb_execute_script_in_worker(ctx, url, src, node);
            nb_script_fire(ctx, node, erc == 0 ? "load" : "error");
            free(g_pending_scripts[i].url); free(g_pending_scripts[i].src);
            g_pending_scripts[i].url = NULL; g_pending_scripts[i].src = NULL; g_pending_scripts[i].node = NULL;
        }
        return 1;
    }
    return 0;
}
/* Fire a non-bubbling load/error event at a script element (the src setter
 * executes synchronously, so without this the loader waits forever and
 * retries the same module in a curl+execute loop - measured on
 * accounts.google.com post-click module churn, 2026-12-12). */
static void nb_script_fire(JSContext *ctx, NbNode *n, const char *type) {
    /* Legacy loaders (Closure boot) also listen for readystatechange and
     * poll script.readyState; without it they retry the same module
     * forever (measured: accounts.google.com post-click chunk churn).
     * Set readyState and fire readystatechange ahead of load/error. */
    if (!strcmp(type, "load")) {
        JSValue w = push_node(ctx, n);
        JS_SetPropertyStr(ctx, w, "readyState", JS_NewString(ctx, "complete"));
        JS_FreeValue(ctx, w);
        JSValue Event0 = get_global_attr(ctx, "Event");
        if (JS_IsFunction(ctx, Event0)) {
            JSValue o0 = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, o0, "bubbles", JS_NewBool(ctx, 0));
            JS_SetPropertyStr(ctx, o0, "cancelable", JS_NewBool(ctx, 0));
            JSValue a0[2]; a0[0] = JS_NewString(ctx, "readystatechange"); a0[1] = o0;
            JSValue ev0 = JS_CallConstructor(ctx, Event0, 2, a0);
            JS_FreeValue(ctx, Event0); JS_FreeValue(ctx, a0[0]); JS_FreeValue(ctx, o0);
            if (!JS_IsException(ev0)) { dispatch_event(ctx, NB_SCRIPT_EVT_NODE, n, ev0, 0); JS_FreeValue(ctx, ev0); }
            else JS_FreeValue(ctx, ev0);
        } else JS_FreeValue(ctx, Event0);
    }
    JSValue Event = get_global_attr(ctx, "Event");
    if (!JS_IsFunction(ctx, Event)) { JS_FreeValue(ctx, Event); return; }
    JSValue opts = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, opts, "bubbles", JS_NewBool(ctx, 0));
    JS_SetPropertyStr(ctx, opts, "cancelable", JS_NewBool(ctx, 0));
    JSValue cargv[2];
    cargv[0] = JS_NewString(ctx, type);
    cargv[1] = opts;
    JSValue ev = JS_CallConstructor(ctx, Event, 2, cargv);
    JS_FreeValue(ctx, Event);
    JS_FreeValue(ctx, cargv[0]);
    JS_FreeValue(ctx, opts);
    if (JS_IsException(ev)) { JS_FreeValue(ctx, ev); return; }
    dispatch_event(ctx, NB_SCRIPT_EVT_NODE, n, ev, 0);
    JS_FreeValue(ctx, ev);
}
