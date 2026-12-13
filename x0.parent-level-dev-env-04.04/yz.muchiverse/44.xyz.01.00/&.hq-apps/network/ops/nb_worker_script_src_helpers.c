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
/* Fire a non-bubbling load/error event at a script element (the src setter
 * executes synchronously, so without this the loader waits forever and
 * retries the same module in a curl+execute loop - measured on
 * accounts.google.com post-click module churn, 2026-12-12). */
static void nb_script_fire(JSContext *ctx, NbNode *n, const char *type) {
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
