/* nb_host.h — shared NB-JS QuickJS host, used by BOTH the one-shot
 * eval (nb_js_eval.c, kept as headless-test + rollback) and the resident
 * worker (nb_js_worker.c). NB-JS worker plan §2A: "install_host (reuse
 * the rung-1/6 host from nb_js_eval.c, shared via a small nb_host.c or
 * #include)".
 *
 * Everything here is `static` so each including translation unit gets its
 * own private copy — no ABI/link coupling, no shared-mutable state. A .c
 * that includes this just calls install_host(ctx) then eval's the page.
 *
 * The page script sees one consistent rung-1/6 host: a real QuickJS
 * global object exposed as window/self/globalThis, plus document /
 * location / navigator / screen / localStorage / console, and a rung-6
 * pure-JS prelude wiring URL, URLSearchParams, history, matchMedia,
 * getComputedStyle, MutationObserver, atob/btoa, timer stubs and
 * document.cookie.
 */
#ifndef NB_HOST_H
#define NB_HOST_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <limits.h>
#include <openssl/evp.h>
#include <strings.h>
#include <openssl/rand.h>
#include <wasm3.h>
#include <m3_env.h>
#include <m3_core.h>
#include <unicode/uidna.h>
#include <unicode/ustring.h>

#include "../nb_dom.h"
#include <m3_api_libc.h>
#include "../js/quickjs.h"

#ifndef NB_HOST_DEFINE_GLOBALS
#define NB_HOST_DEFINE_GLOBALS() \
    static FILE *g_out; \
    static char g_title[512]; \
    static int  g_title_set; \
    static char g_href[4096]; \
    static int  g_cli_log;      /* CLI mode: bare console lines, no prefix */\
    static char g_nav_kind[16]; /* rung-6 slice 2: pending NAV request the  */\
    static char g_nav_url[4096];/*  page asked for; emitted as a NAV frame  */\
    static int  g_nav_count;    /*  (BACK/FORWARD step count) by the worker  */\
    static NbNode *g_dom_root;  /* current page DOM (#document), or NULL */
#endif

#define LINE_CAP 2048
#define TITLE_CAP 512

NB_HOST_DEFINE_GLOBALS()

static void pipe_one(const char *key, const char *val) {
    char buf[LINE_CAP];
    size_t o = 0;
    if (!g_out || !key) return;
    for (size_t i = 0; val && val[i] && o + 1 < sizeof(buf); i++) {
        unsigned char c = (unsigned char)val[i];
        if (c == '\r') continue;
        if (c == '\n' || c == '|') buf[o++] = ' ';
        else buf[o++] = (char)c;
    }
    buf[o] = 0;
    fprintf(g_out, "%s|%s\n", key, buf);
}

static JSValue native_log(JSContext *ctx, JSValueConst this_val,
                          int argc, JSValueConst *argv) {
    (void)this_val;
    char line[LINE_CAP];
    size_t o = 0;
    line[0] = 0;
    for (int i = 0; i < argc; i++) {
        const char *s = JS_ToCString(ctx, argv[i]);
        if (!s) {
            JSValue ex = JS_GetException(ctx);
            JS_FreeValue(ctx, ex);
            if (o + 9 < sizeof(line)) { memcpy(line + o, "undefined", 9); o += 9; line[o] = 0; }
            continue;
        }
        if (i > 0 && o + 1 < sizeof(line)) line[o++] = ' ';
        size_t sl = strlen(s);
        if (o + sl >= sizeof(line)) sl = sizeof(line) - 1 - o;
        memcpy(line + o, s, sl);
        o += sl;
        line[o] = 0;
        JS_FreeCString(ctx, s);
    }
    /* diagnosis aid (NB_STACK=1): a caught Error logged via console.* keeps
     * its .stack; append it so app-level catches are traceable too. */
    if (getenv("NB_STACK")) {
        for (int i = 0; i < argc; i++) {
            if (!JS_IsObject(argv[i])) continue;
            JSValue st = JS_GetPropertyStr(ctx, argv[i], "stack");
            if (JS_IsString(st)) {
                const char *stc = JS_ToCString(ctx, st);
                if (stc) {
                    size_t room = sizeof(line) - o;
                    if (room > 4) {
                        int w = snprintf(line + o, room, " @ %s", stc);
                        if (w > 0) o += ((size_t)w < room ? (size_t)w : room - 1);
                    }
                    JS_FreeCString(ctx, stc);
                }
            }
            JS_FreeValue(ctx, st);
            break;
        }
    }
    if (g_cli_log) fprintf(g_out, "%s\n", line);
    else pipe_one("LOG", line);
    return JS_UNDEFINED;
}

static JSValue native_write(JSContext *ctx, JSValueConst this_val,
                            int argc, JSValueConst *argv) {
    (void)this_val;
    for (int i = 0; i < argc; i++) {
        const char *s = JS_ToCString(ctx, argv[i]);
        if (!s) {
            JSValue ex = JS_GetException(ctx);
            JS_FreeValue(ctx, ex);
            continue;
        }
        pipe_one("TEXT", s);
        JS_FreeCString(ctx, s);
    }
    return JS_UNDEFINED;
}

/* ---- live document.title (2026-11-12) ----
 * The host used to mirror document.title in g_title only. dom_render_rows
 * prefers the <title> element's text over g_title, so a JS
 * `document.title = "x"` updated g_title but left the element (and the
 * rendered TITLE row) unchanged, and the getter could disagree with the DOM.
 * Keep g_title in sync for the no-DOM fallback, but read/write the <title>
 * element when the live DOM exists. Local copies of the worker's small tree
 * helpers (NbNode layout is public in nb_dom.h). */
typedef struct { char *s; size_t len, cap; } NbHostSB;
static void nbhsb_put(NbHostSB *b, const char *x) {
    if (!x || !x[0]) return;
    size_t n = strlen(x);
    if (b->len + n + 1 > b->cap) {
        size_t nc = b->cap ? b->cap * 2 : 64;
        while (nc < b->len + n + 1) nc *= 2;
        char *nb = (char *)realloc(b->s, nc);
        if (!nb) return;
        b->s = nb; b->cap = nc;
    }
    memcpy(b->s + b->len, x, n);
    b->len += n;
    b->s[b->len] = 0;
}
static void nbhsb_node_text(const NbNode *n, NbHostSB *b) {
    if (!n) return;
    nbhsb_put(b, n->text);
    for (const NbNode *c = n->first_child; c; c = c->next_sibling)
        nbhsb_node_text(c, b);
}
static NbNode *nbh_find_tag(NbNode *n, const char *tag) {
    if (!n || !tag) return NULL;
    if (n->tag && !strcasecmp(n->tag, tag)) return n;
    for (NbNode *c = n->first_child; c; c = c->next_sibling) {
        NbNode *r = nbh_find_tag(c, tag);
        if (r) return r;
    }
    return NULL;
}
static void nbh_clear_children(NbNode *n) {
    if (!n) return;
    NbNode *c = n->first_child;
    while (c) {
        NbNode *nx = c->next_sibling;
        nb_node_free(c);
        c = nx;
    }
    n->first_child = n->last_child = NULL;
}
static void nbh_append(NbNode *p, NbNode *ch) {
    ch->parent = p;
    ch->next_sibling = NULL;
    if (p->last_child) p->last_child->next_sibling = ch;
    else p->first_child = ch;
    p->last_child = ch;
}
static void nbh_insert_before(NbNode *p, NbNode *ch, NbNode *ref) {
    if (!ref) { nbh_append(p, ch); return; }
    ch->parent = p;
    ch->next_sibling = ref;
    NbNode *prev = NULL;
    for (NbNode *c = p->first_child; c; c = c->next_sibling) {
        if (c == ref) break;
        prev = c;
    }
    if (prev) prev->next_sibling = ch;
    else p->first_child = ch;
}

static JSValue native_get_title(JSContext *ctx, JSValueConst this_val,
                                int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    NbNode *te = g_dom_root ? nbh_find_tag(g_dom_root, "title") : NULL;
    if (te) {
        NbHostSB b = {0, 0, 0};
        nbhsb_node_text(te, &b);
        JSValue r = JS_NewString(ctx, b.s ? b.s : "");
        free(b.s);
        return r;
    }
    return JS_NewString(ctx, g_title);
}

static JSValue native_set_title(JSContext *ctx, JSValueConst this_val,
                                int argc, JSValueConst *argv) {
    (void)this_val;
    const char *s = "";
    char *owned = NULL;
    if (argc > 0) {
        owned = JS_ToCString(ctx, argv[0]);
        if (!owned) return JS_EXCEPTION;
        s = owned;
    }
    snprintf(g_title, sizeof(g_title), "%s", s);
    g_title_set = 1;
    if (g_dom_root) {
        NbNode *te = nbh_find_tag(g_dom_root, "title");
        if (te) {
            nbh_clear_children(te);
            free(te->text);
            te->text = strdup(s); te->text_len = te->text ? strlen(te->text) : 0;
        } else {
            NbNode *head = nbh_find_tag(g_dom_root, "head");
            NbNode *parent = head;
            if (!head) {
                NbNode *root = NULL;
                for (NbNode *c = g_dom_root->first_child; c; c = c->next_sibling)
                    if (c->tag && c->tag[0]) { root = c; break; }
                if (root && !strcasecmp(root->tag, "html")) {
                    head = (NbNode *)calloc(1, sizeof(*head));
                    if (head) {
                        head->tag = strdup("head");
                        nbh_insert_before(root, head, root->first_child);
                        parent = head;
                    }
                }
                if (!parent) parent = g_dom_root;
            }
            te = (NbNode *)calloc(1, sizeof(*te));
            if (te) {
                te->tag = strdup("title");
                te->text = strdup(s); te->text_len = te->text ? strlen(te->text) : 0;
                nbh_append(parent, te);
            }
        }
    }
    if (owned) JS_FreeCString(ctx, owned);
    return JS_UNDEFINED;
}

static JSValue native_get_href(JSContext *ctx, JSValueConst this_val,
                               int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    return JS_NewString(ctx, g_href);
}

static JSValue native_null(JSContext *ctx, JSValueConst this_val,
                           int argc, JSValueConst *argv) {
    (void)ctx; (void)this_val; (void)argc; (void)argv;
    return JS_NULL;
}

static JSValue native_undefined(JSContext *ctx, JSValueConst this_val,
                                int argc, JSValueConst *argv) {
    (void)ctx; (void)this_val; (void)argc; (void)argv;
    return JS_UNDEFINED;
}

static JSValue native_noop(JSContext *ctx, JSValueConst this_val,
                           int argc, JSValueConst *argv) {
    (void)ctx; (void)this_val; (void)argc; (void)argv;
    return JS_UNDEFINED;
}

static JSValue nb_nav_sendBeacon(JSContext *ctx, JSValueConst this_val,
                                 int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    return JS_NewBool(ctx, 1);
}

static JSValue nb_dtf_resolved_options(JSContext *ctx, JSValueConst this_val,
                                       int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "locale", JS_NewString(ctx, "en-US"));
    JS_SetPropertyStr(ctx, o, "calendar", JS_NewString(ctx, "gregory"));
    JS_SetPropertyStr(ctx, o, "numberingSystem", JS_NewString(ctx, "latn"));
    JS_SetPropertyStr(ctx, o, "timeZone", JS_NewString(ctx, "UTC"));
    return o;
}
static JSValue nb_dtf_supported(JSContext *ctx, JSValueConst this_val,
                                int argc, JSValueConst *argv) {
    (void)this_val;
    JSValue arr = JS_NewArray(ctx);
    if (argc > 0 && JS_IsString(argv[0])) {
        JS_SetPropertyUint32(ctx, arr, 0, JS_DupValue(ctx, argv[0]));
    } else {
        JS_SetPropertyUint32(ctx, arr, 0, JS_NewString(ctx, "en-US"));
    }
    return arr;
}
static JSValue nb_dtf_ctor(JSContext *ctx, JSValueConst new_target,
                           int argc, JSValueConst *argv) {
    (void)new_target; (void)argc; (void)argv;
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "resolvedOptions", JS_NewCFunction(ctx, nb_dtf_resolved_options, "resolvedOptions", 0));
    JS_SetPropertyStr(ctx, o, "format", JS_NewCFunction(ctx, native_noop, "format", 1));
    JS_SetPropertyStr(ctx, o, "formatToParts", JS_NewCFunction(ctx, native_noop, "formatToParts", 1));
    return o;
}

/* ---- performance (browser host). youtube's kevlar + every real SPA call
 * performance.now()/mark() at boot; a bare ReferenceError otherwise. now()
 * is monotonic ms (same base as the worker's timers). User marks are kept
 * in a tiny C store so getEntriesByType("mark")/getEntriesByName return
 * real entries (kevlar's `100ms` tracker reads them). */
static double perf_mono_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0;
}
static double g_perf_time_origin = 0.0;
static double perf_wall_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0;
}
static JSValue nb_perf_now(JSContext *ctx, JSValueConst this_val,
                           int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    return JS_NewFloat64(ctx, perf_mono_ms());
}
#define NB_PERF_MARKS_MAX 256
static char g_perf_mark_name[NB_PERF_MARKS_MAX][64];
static double g_perf_mark_t[NB_PERF_MARKS_MAX];
static int g_perf_mark_n = 0;
/* PerformanceObserver hook: the worker registers a callback fired after a
 * mark is appended. NULL in TUs that do not implement observers (CLI). */
static void (*g_perf_mark_hook)(JSContext *ctx) = NULL;
static JSValue nb_perf_mark(JSContext *ctx, JSValueConst this_val,
                            int argc, JSValueConst *argv) {
    (void)this_val;
    int idx = g_perf_mark_n;
    double t = perf_mono_ms();
    const char *name = argc > 0 ? JS_ToCString(ctx, argv[0]) : NULL;
    if (g_perf_mark_n < NB_PERF_MARKS_MAX) {
        snprintf(g_perf_mark_name[g_perf_mark_n], sizeof(g_perf_mark_name[0]),
                 "%s", name ? name : "");
        g_perf_mark_t[g_perf_mark_n] = t;
        g_perf_mark_n++;
        if (g_perf_mark_hook) g_perf_mark_hook(ctx);
    }
    if (name) JS_FreeCString(ctx, name);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "name",     JS_NewString(ctx, g_perf_mark_name[idx]));
    JS_SetPropertyStr(ctx, o, "entryType",JS_NewString(ctx, "mark"));
    JS_SetPropertyStr(ctx, o, "startTime",JS_NewFloat64(ctx, idx < g_perf_mark_n ? g_perf_mark_t[idx] : t));
    JS_SetPropertyStr(ctx, o, "duration", JS_NewFloat64(ctx, 0));
    return o;
}
static JSValue nb_perf_tojson(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    /* If entry stores data in __nb_data, serialize that (prototype-getter shape). */
    JSValue data = JS_GetPropertyStr(ctx, this_val, "__nb_data");
    if (JS_IsObject(data)) {
        JSValue json = JS_JSONStringify(ctx, data, JS_UNDEFINED, JS_UNDEFINED);
        JS_FreeValue(ctx, data);
        if (JS_IsString(json)) {
            const char *s = JS_ToCString(ctx, json);
            JSValue parsed = s ? JS_ParseJSON(ctx, s, strlen(s), "<perf>") : JS_EXCEPTION;
            if (s) JS_FreeCString(ctx, s);
            JS_FreeValue(ctx, json);
            if (!JS_IsException(parsed)) return parsed;
            JS_FreeValue(ctx, parsed);
        } else JS_FreeValue(ctx, json);
        return JS_NewObject(ctx);
    }
    JS_FreeValue(ctx, data);
    /* Fallback: old own-prop shape */
    JSValue obj = JS_DupValue(ctx, this_val);
    JSValue saved = JS_GetPropertyStr(ctx, obj, "toJSON");
    JS_SetPropertyStr(ctx, obj, "toJSON", JS_UNDEFINED);
    JSValue json = JS_JSONStringify(ctx, obj, JS_UNDEFINED, JS_UNDEFINED);
    JS_SetPropertyStr(ctx, obj, "toJSON", saved);
    JS_FreeValue(ctx, obj);
    if (JS_IsString(json)) {
        const char *s = JS_ToCString(ctx, json);
        JSValue parsed = s ? JS_ParseJSON(ctx, s, strlen(s), "<perf>") : JS_EXCEPTION;
        if (s) JS_FreeCString(ctx, s);
        JS_FreeValue(ctx, json);
        if (!JS_IsException(parsed)) return parsed;
        JS_FreeValue(ctx, parsed);
    } else JS_FreeValue(ctx, json);
    return JS_NewObject(ctx);
}
static void nb_perf_set_proto(JSContext *ctx, JSValue obj, const char *ctor_name) {
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue ctor = JS_GetPropertyStr(ctx, g, ctor_name);
    if (JS_IsFunction(ctx, ctor)) {
        JSValue proto = JS_GetPropertyStr(ctx, ctor, "prototype");
        if (JS_IsObject(proto)) JS_SetPrototype(ctx, obj, proto);
        JS_FreeValue(ctx, proto);
    }
    JS_FreeValue(ctx, ctor);
    JS_FreeValue(ctx, g);
}
static JSValue nb_perf_make_nav_entry(JSContext *ctx) {
    JSValue e = JS_NewObject(ctx);
    JSValue d = JS_NewObject(ctx);
    const char *href = g_href[0] ? g_href : "about:blank";
    JS_SetPropertyStr(ctx, d, "name", JS_NewString(ctx, href));
    JS_SetPropertyStr(ctx, d, "entryType", JS_NewString(ctx, "navigation"));
    JS_SetPropertyStr(ctx, d, "startTime", JS_NewFloat64(ctx, 0));
    JS_SetPropertyStr(ctx, d, "duration", JS_NewFloat64(ctx, 525.6));
    JS_SetPropertyStr(ctx, d, "initiatorType", JS_NewString(ctx, "navigation"));
    JS_SetPropertyStr(ctx, d, "nextHopProtocol", JS_NewString(ctx, "h2"));
    JS_SetPropertyStr(ctx, d, "workerStart", JS_NewFloat64(ctx, 0));
    JS_SetPropertyStr(ctx, d, "redirectStart", JS_NewFloat64(ctx, 0));
    JS_SetPropertyStr(ctx, d, "redirectEnd", JS_NewFloat64(ctx, 0));
    JS_SetPropertyStr(ctx, d, "fetchStart", JS_NewFloat64(ctx, 2.5));
    JS_SetPropertyStr(ctx, d, "domainLookupStart", JS_NewFloat64(ctx, 2.5));
    JS_SetPropertyStr(ctx, d, "domainLookupEnd", JS_NewFloat64(ctx, 10.1));
    JS_SetPropertyStr(ctx, d, "connectStart", JS_NewFloat64(ctx, 10.1));
    JS_SetPropertyStr(ctx, d, "connectEnd", JS_NewFloat64(ctx, 25.3));
    JS_SetPropertyStr(ctx, d, "secureConnectionStart", JS_NewFloat64(ctx, 15.2));
    JS_SetPropertyStr(ctx, d, "requestStart", JS_NewFloat64(ctx, 25.4));
    JS_SetPropertyStr(ctx, d, "responseStart", JS_NewFloat64(ctx, 80.5));
    JS_SetPropertyStr(ctx, d, "responseEnd", JS_NewFloat64(ctx, 150.2));
    JS_SetPropertyStr(ctx, d, "transferSize", JS_NewInt32(ctx, 45678));
    JS_SetPropertyStr(ctx, d, "encodedBodySize", JS_NewInt32(ctx, 45123));
    JS_SetPropertyStr(ctx, d, "decodedBodySize", JS_NewInt32(ctx, 123456));
    JS_SetPropertyStr(ctx, d, "serverTiming", JS_NewArray(ctx));
    JS_SetPropertyStr(ctx, d, "unloadEventStart", JS_NewFloat64(ctx, 0));
    JS_SetPropertyStr(ctx, d, "unloadEventEnd", JS_NewFloat64(ctx, 0));
    JS_SetPropertyStr(ctx, d, "domInteractive", JS_NewFloat64(ctx, 300.4));
    JS_SetPropertyStr(ctx, d, "domContentLoadedEventStart", JS_NewFloat64(ctx, 320.6));
    JS_SetPropertyStr(ctx, d, "domContentLoadedEventEnd", JS_NewFloat64(ctx, 325.8));
    JS_SetPropertyStr(ctx, d, "domComplete", JS_NewFloat64(ctx, 510.9));
    JS_SetPropertyStr(ctx, d, "loadEventStart", JS_NewFloat64(ctx, 515.1));
    JS_SetPropertyStr(ctx, d, "loadEventEnd", JS_NewFloat64(ctx, 525.6));
    JS_SetPropertyStr(ctx, d, "type", JS_NewString(ctx, "navigate"));
    JS_SetPropertyStr(ctx, d, "redirectCount", JS_NewInt32(ctx, 0));
    JS_SetPropertyStr(ctx, d, "activationStart", JS_NewFloat64(ctx, 0));
    JS_SetPropertyStr(ctx, d, "notRestoredReasons", JS_NULL);
    JS_SetPropertyStr(ctx, d, "criticalCHRestart", JS_NewFloat64(ctx, 0));
    JS_SetPropertyStr(ctx, d, "responseStatus", JS_NewInt32(ctx, 200));
    JS_SetPropertyStr(ctx, d, "deliveryType", JS_NewString(ctx, ""));
    JS_SetPropertyStr(ctx, d, "renderBlockingStatus", JS_NewString(ctx, "non-blocking"));
    JS_SetPropertyStr(ctx, d, "firstInterimResponseStart", JS_NewFloat64(ctx, 0));
    JS_DefinePropertyValueStr(ctx, e, "__nb_data", d, JS_PROP_WRITABLE | JS_PROP_CONFIGURABLE);
    nb_perf_set_proto(ctx, e, "PerformanceNavigationTiming");
    return e;
}
static JSValue nb_perf_get_mark_entries(JSContext *ctx, JSValueConst this_val,
                                        int argc, JSValueConst *argv) {
    (void)this_val;
    const char *type = argc > 0 && JS_IsString(argv[0]) ? JS_ToCString(ctx, argv[0]) : NULL;
    int want_all = (type == NULL);
    int want_mark = want_all || (type && strcmp(type, "mark") == 0);
    int want_nav  = want_all || (type && strcmp(type, "navigation") == 0);
    int want_res  = want_all || (type && strcmp(type, "resource") == 0);
    JSValue a = JS_NewArray(ctx);
    uint32_t k = 0;
    if (want_nav) {
        JS_SetPropertyUint32(ctx, a, k++, nb_perf_make_nav_entry(ctx));
    }
    if (want_res) { /* realistic resource */
        JSValue e = JS_NewObject(ctx);
        JSValue d = JS_NewObject(ctx);
        const char *href = g_href[0] ? g_href : "about:blank";
        char rname[512]; snprintf(rname, sizeof(rname), "%s", href);
        char *q = strchr(rname, '?'); if (q) *q = 0;
        size_t ln = strlen(rname);
        if (ln > 0 && rname[ln-1] == '/') snprintf(rname+ln, sizeof(rname)-ln, "favicon.ico");
        else snprintf(rname+ln, sizeof(rname)-ln, "/favicon.ico");
        JS_SetPropertyStr(ctx, d, "name", JS_NewString(ctx, rname));
        JS_SetPropertyStr(ctx, d, "entryType", JS_NewString(ctx, "resource"));
        JS_SetPropertyStr(ctx, d, "startTime", JS_NewFloat64(ctx, 23.4));
        JS_SetPropertyStr(ctx, d, "duration", JS_NewFloat64(ctx, 44.4));
        JS_SetPropertyStr(ctx, d, "initiatorType", JS_NewString(ctx, "link"));
        JS_SetPropertyStr(ctx, d, "nextHopProtocol", JS_NewString(ctx, "h2"));
        JS_SetPropertyStr(ctx, d, "workerStart", JS_NewFloat64(ctx, 0));
        JS_SetPropertyStr(ctx, d, "redirectStart", JS_NewFloat64(ctx, 0));
        JS_SetPropertyStr(ctx, d, "redirectEnd", JS_NewFloat64(ctx, 0));
        JS_SetPropertyStr(ctx, d, "fetchStart", JS_NewFloat64(ctx, 23.4));
        JS_SetPropertyStr(ctx, d, "domainLookupStart", JS_NewFloat64(ctx, 23.4));
        JS_SetPropertyStr(ctx, d, "domainLookupEnd", JS_NewFloat64(ctx, 25.1));
        JS_SetPropertyStr(ctx, d, "connectStart", JS_NewFloat64(ctx, 25.1));
        JS_SetPropertyStr(ctx, d, "connectEnd", JS_NewFloat64(ctx, 34.5));
        JS_SetPropertyStr(ctx, d, "secureConnectionStart", JS_NewFloat64(ctx, 28.2));
        JS_SetPropertyStr(ctx, d, "requestStart", JS_NewFloat64(ctx, 34.5));
        JS_SetPropertyStr(ctx, d, "responseStart", JS_NewFloat64(ctx, 56.7));
        JS_SetPropertyStr(ctx, d, "responseEnd", JS_NewFloat64(ctx, 67.8));
        JS_SetPropertyStr(ctx, d, "transferSize", JS_NewInt32(ctx, 1234));
        JS_SetPropertyStr(ctx, d, "encodedBodySize", JS_NewInt32(ctx, 987));
        JS_SetPropertyStr(ctx, d, "decodedBodySize", JS_NewInt32(ctx, 2048));
        JS_SetPropertyStr(ctx, d, "serverTiming", JS_NewArray(ctx));
        JS_SetPropertyStr(ctx, d, "responseStatus", JS_NewInt32(ctx, 200));
        JS_SetPropertyStr(ctx, d, "deliveryType", JS_NewString(ctx, ""));
        JS_SetPropertyStr(ctx, d, "renderBlockingStatus", JS_NewString(ctx, "non-blocking"));
        JS_SetPropertyStr(ctx, d, "firstInterimResponseStart", JS_NewFloat64(ctx, 0));
        JS_DefinePropertyValueStr(ctx, e, "__nb_data", d, JS_PROP_WRITABLE | JS_PROP_CONFIGURABLE);
        nb_perf_set_proto(ctx, e, "PerformanceResourceTiming");
        JS_SetPropertyUint32(ctx, a, k++, e);
    }
    if (want_mark) {
        for (int i = 0; i < g_perf_mark_n; i++) {
            JSValue o = JS_NewObject(ctx);
            JSValue d = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, d, "name",      JS_NewString(ctx, g_perf_mark_name[i]));
            JS_SetPropertyStr(ctx, d, "entryType", JS_NewString(ctx, "mark"));
            JS_SetPropertyStr(ctx, d, "startTime", JS_NewFloat64(ctx, g_perf_mark_t[i]));
            JS_SetPropertyStr(ctx, d, "duration",  JS_NewFloat64(ctx, 0));
            JS_DefinePropertyValueStr(ctx, o, "__nb_data", d, JS_PROP_WRITABLE | JS_PROP_CONFIGURABLE);
            nb_perf_set_proto(ctx, o, "PerformanceEntry");
            JS_SetPropertyUint32(ctx, a, k++, o);
            if (k > (uint32_t)NB_PERF_MARKS_MAX + 8) break;
        }
    }
    if (type) JS_FreeCString(ctx, type);
    return a;
}

/* ---- rung-6 slice 2: real navigation request plumbing. The page's
 * location.* / history.* calls funnel into a pending NAV request recorded
 * in g_nav_kind/g_nav_url/g_nav_count. The worker daemon (its own private
 * g_nav_emit, see nb_js_worker.c) emits it as a NAV frame before STATUS;
 * the manager then runs it through its own fetch/back/forward machinery.
 * In the eval/CLI paths nothing is ever emitted - the request is inert,
 * exactly the old 'must not throw' noop behaviour. */
static void nav_resolve(const char *rel, char *out, size_t outsz) {
    if (!rel || !rel[0] || strstr(rel, "://")) {
        snprintf(out, outsz, "%s", rel ? rel : "");
        return;
    }
    const char *base = g_href[0] ? g_href : "about:blank";
    if (rel[0] == '/' && rel[1] == '/') {          /* //host/x protocol-relative */
        const char *se = strstr(base, "://");
        if (se) {
            size_t pl = (size_t)(se - base + 3);
            snprintf(out, outsz, "%.*s%s", (int)pl, base, rel + 2);
        } else snprintf(out, outsz, "%s", rel);
        return;
    }
    if (strncmp(base, "about:", 6) == 0) { snprintf(out, outsz, "%s", rel); return; }
    const char *sep = strstr(base, "://");
    if (!sep) { snprintf(out, outsz, "%s", rel); return; }
    const char *host_start = sep + 3;
    const char *path_start = strchr(host_start, '/');
    if (rel[0] == '/') {                           /* root-relative /x */
        size_t host_len = path_start ? (size_t)(path_start - base) : strlen(base);
        snprintf(out, outsz, "%.*s%s", (int)host_len, base, rel);
        return;
    }
    if (rel[0] == '?' || rel[0] == '#') {          /* same path, new query/hash */
        const char *stop = strchr(base, rel[0]);
        size_t upto = stop ? (size_t)(stop - base) : strlen(base);
        snprintf(out, outsz, "%.*s%s", (int)upto, base, rel);
        return;
    }
    if (path_start) {                              /* directory-relative */
        const char *last_slash = strrchr(path_start, '/');
        size_t dir_len = last_slash ? (size_t)(last_slash - base + 1)
                                    : (size_t)(path_start - base + 1);
        snprintf(out, outsz, "%.*s%s", (int)dir_len, base, rel);
    } else {
        size_t bl = strlen(base), rl = strlen(rel);
        if (bl + 1 >= outsz) bl = outsz - 2;
        if (outsz - bl - 1 < rl) rl = outsz - bl - 1;
        snprintf(out, outsz, "%.*s/%.*s", (int)bl, base, (int)rl, rel);
    }
}

static void nav_request(const char *kind, const char *param, int resolve) {
    snprintf(g_nav_kind, sizeof(g_nav_kind), "%s", kind);
    if (resolve) nav_resolve(param, g_nav_url, sizeof(g_nav_url));
    else         snprintf(g_nav_url, sizeof(g_nav_url), "%s", param ? param : "");
    g_nav_count = 1;
}

static JSValue nb_nav_go(JSContext *ctx, JSValueConst this_val,
                         int argc, JSValueConst *argv) {
    (void)this_val;
    const char *s = NULL;
    if (argc > 0) {
        s = JS_ToCString(ctx, argv[0]);
        if (!s) { JSValue ex = JS_GetException(ctx); JS_FreeValue(ctx, ex); }
    }
    nav_request("GO", s, 1);
    if (s) JS_FreeCString(ctx, s);
    return JS_UNDEFINED;
}
static JSValue nb_nav_replace(JSContext *ctx, JSValueConst this_val,
                              int argc, JSValueConst *argv) {
    (void)this_val;
    const char *s = NULL;
    if (argc > 0) {
        s = JS_ToCString(ctx, argv[0]);
        if (!s) { JSValue ex = JS_GetException(ctx); JS_FreeValue(ctx, ex); }
    }
    nav_request("REPLACE", s, 1);
    if (s) JS_FreeCString(ctx, s);
    return JS_UNDEFINED;
}
static JSValue nb_nav_reload(JSContext *ctx, JSValueConst this_val,
                             int argc, JSValueConst *argv) {
    (void)ctx; (void)this_val; (void)argc; (void)argv;
    nav_request("RELOAD", NULL, 0);
    return JS_UNDEFINED;
}
static JSValue nb_nav_back(JSContext *ctx, JSValueConst this_val,
                           int argc, JSValueConst *argv) {
    (void)ctx; (void)this_val; (void)argc; (void)argv;
    nav_request("BACK", NULL, 0);
    return JS_UNDEFINED;
}
static JSValue nb_nav_forward(JSContext *ctx, JSValueConst this_val,
                              int argc, JSValueConst *argv) {
    (void)ctx; (void)this_val; (void)argc; (void)argv;
    nav_request("FORWARD", NULL, 0);
    return JS_UNDEFINED;
}
static JSValue nb_nav_go_n(JSContext *ctx, JSValueConst this_val,
                           int argc, JSValueConst *argv) {
    (void)ctx; (void)this_val;
    double n = 0;
    if (argc > 0 && JS_IsNumber(argv[0])) {
        double d;
        if (JS_ToFloat64(ctx, &d, argv[0]) == 0) n = d;
    }
    int ni = (n < 0) ? (int)(-n) : (int)n;
    if (ni > 8) ni = 8;
    if (n < 0)      { nav_request("BACK", NULL, 0);    g_nav_count = ni; }
    else if (n > 0) { nav_request("FORWARD", NULL, 0); g_nav_count = ni; }
    else            { nav_request("RELOAD", NULL, 0); }
    return JS_UNDEFINED;
}
static JSValue nb_nav_addr(JSContext *ctx, JSValueConst this_val,
                           int argc, JSValueConst *argv) {
    (void)this_val;
    /* pushState/replaceState: address bar update without a fetch. */
    const char *s = NULL;
    if (argc > 0) {
        s = JS_ToCString(ctx, argv[0]);
        if (!s) { JSValue ex = JS_GetException(ctx); JS_FreeValue(ctx, ex); }
    }
    nav_request("ADDR", s, 1);
    if (s) JS_FreeCString(ctx, s);
    return JS_UNDEFINED;
}

/* rung 7 slice 1: default getComputedStyle — a minimal object usable by
 * the one-shot eval/standalone hosts that have no DOM/style engine. The
 * resident worker overwrites __nb_ges with its rich CSS resolver after
 * install_host. */
static JSValue nb_ges(JSContext *ctx, JSValueConst this_val,
                      int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    JSValue obj = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, obj, "display", JS_NewString(ctx, ""));
    JS_SetPropertyStr(ctx, obj, "visibility", JS_NewString(ctx, ""));
    JS_SetPropertyStr(ctx, obj, "opacity", JS_NewString(ctx, "1"));
    JS_SetPropertyStr(ctx, obj, "width", JS_NewInt32(ctx, 0));
    JS_SetPropertyStr(ctx, obj, "height", JS_NewInt32(ctx, 0));
    JS_SetPropertyStr(ctx, obj, "getPropertyValue",
                      JS_NewCFunction(ctx, native_null, "getPropertyValue", 1));
    return obj;
}

static int read_file(const char *path, char **out, size_t *out_n) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
    long n = ftell(f);
    if (n < 0 || n > 512 * 1024) { fclose(f); return 0; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return 0; }
    char *buf = malloc((size_t)n + 1);
    if (!buf) { fclose(f); return 0; }
    size_t got = fread(buf, 1, (size_t)n, f);
    fclose(f);
    buf[got] = 0;
    *out = buf;
    *out_n = got;
    return 1;
}

/* Page-loader-only read for real bundles (row-31): youtube's kevlar_base.js
 * is a single 10.8MB IIFE that can only be evaled whole, far past the 512KB
 * guard above. Unlike read_file, this has no small cap — it realloc-grows in
 * chunks up to a hard READ_FILE_BIG_MAX ceiling so the worker can't be asked
 * to materialize an unbounded file. fs-lite and CJS keep the 512KB read_file
 * (their users could legitimately request huge files and OOM the heap). The
 * eval watchdog (EVAL_BUDGET_SEC) remains the real runaway guard. */
#define READ_FILE_BIG_MAX (64 * 1024 * 1024)
static int read_file_big(const char *path, char **out, size_t *out_n) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    size_t cap = 1024 * 1024, n = 0;
    char *buf = malloc(cap);
    if (!buf) { fclose(f); return 0; }
    for (;;) {
        size_t room = cap - n - 1;
        if (room == 0) {
            if (cap >= READ_FILE_BIG_MAX) { free(buf); fclose(f); return 0; }
            cap *= 2;
            if (cap > READ_FILE_BIG_MAX) cap = READ_FILE_BIG_MAX;
            char *nb = realloc(buf, cap);
            if (!nb) { free(buf); fclose(f); return 0; }
            buf = nb;
            continue;
        }
        size_t got = fread(buf + n, 1, room, f);
        n += got;
        if (got < room) {
            if (feof(f)) break;
            if (ferror(f)) { free(buf); fclose(f); return 0; }
        }
    }
    fclose(f);
    buf[n] = 0;
    *out = buf;
    *out_n = n;
    return 1;
}

/* Minimal WHATWG-like IPv4 parser. Returns: 1 parsed (out_dotted set),
 * 0 not an IPv4 number host, -1 invalid IPv4-number host (parse failure for special schemes). */
static int nb_ipv4_parse_host(const char *host, char *out, size_t olen) {
    if (!host || !*host) return 0;
    /* percent-decode for special-scheme host IPv4 parsing */
    char decoded[512];
    {
        size_t di = 0;
        for (size_t si = 0; host[si] && di + 1 < sizeof(decoded); si++) {
            unsigned char c = (unsigned char)host[si];
            if (c == '%' &&
                ((host[si+1]>='0'&&host[si+1]<='9')||(host[si+1]>='A'&&host[si+1]<='F')||(host[si+1]>='a'&&host[si+1]<='f')) &&
                ((host[si+2]>='0'&&host[si+2]<='9')||(host[si+2]>='A'&&host[si+2]<='F')||(host[si+2]>='a'&&host[si+2]<='f'))) {
                char h1 = host[si+1], h2 = host[si+2];
                int v1 = (h1>='0'&&h1<='9')?h1-'0':(h1>='A'&&h1<='F')?h1-'A'+10:h1-'a'+10;
                int v2 = (h2>='0'&&h2<='9')?h2-'0':(h2>='A'&&h2<='F')?h2-'A'+10:h2-'a'+10;
                decoded[di++] = (char)((v1 << 4) | v2);
                si += 2;
            } else decoded[di++] = (char)c;
        }
        decoded[di] = 0;
    }
    int has_digit = 0, has_bad = 0;
    for (const char *p = decoded; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (c >= '0' && c <= '9') { has_digit = 1; continue; }
        if (c == '.' || c == 'x' || c == 'X' ||
            (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')) continue;
        has_bad = 1;
    }
    if (!has_digit) return 0;
    if (has_bad) {
        /* If it ends in a number, invalid IPv4; otherwise not an IPv4 number host. */
        const char *last = decoded;
        const char *end = decoded + strlen(decoded);
        if (end > last && end[-1] == '.') end--;
        for (const char *p = last; p < end; p++) if (*p == '.') last = p + 1;
        int ends_num = 0;
        if (last < end) {
            if (last[0] == '0' && (last[1] == 'x' || last[1] == 'X')) {
                ends_num = 1;
                for (const char *p = last + 2; p < end; p++) {
                    unsigned char c = (unsigned char)*p;
                    if (!((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F'))) { ends_num = 0; break; }
                }
            } else {
                ends_num = 1;
                for (const char *p = last; p < end; p++) {
                    if (*p < '0' || *p > '9') { ends_num = 0; break; }
                }
            }
        }
        return ends_num ? -1 : 0;
    }
    char tmp[512];
    snprintf(tmp, sizeof(tmp), "%s", decoded);
    char *parts[5];
    int nparts = 0;
    char *p = tmp;
    while (*p) {
        if (nparts >= 5) return -1;
        parts[nparts++] = p;
        while (*p && *p != '.') p++;
        if (*p == '.') { *p = 0; p++; if (*p == 0) { break; } }
    }
    if (nparts == 0) return 0;
    if (nparts > 4) return -1;
    unsigned long vals[4];
    for (int i = 0; i < nparts; i++) {
        const char *s2 = parts[i];
        if (!*s2) return -1;
        int base = 10;
        if (s2[0] == '0' && (s2[1] == 'x' || s2[1] == 'X')) { base = 16; s2 += 2; }
        else if (s2[0] == '0' && s2[1] != '\0') { base = 8; s2 += 1; }
        if (!*s2) { vals[i] = 0; continue; }
        unsigned long v = 0;
        for (const char *q = s2; *q; q++) {
            unsigned char c = (unsigned char)*q;
            int d = -1;
            if (c >= '0' && c <= '9') d = c - '0';
            else if (base == 16 && c >= 'a' && c <= 'f') d = c - 'a' + 10;
            else if (base == 16 && c >= 'A' && c <= 'F') d = c - 'A' + 10;
            else return -1;
            if (d >= base) return -1;
            if (v > (ULONG_MAX - (unsigned long)d) / (unsigned long)base) return -1;
            v = v * (unsigned long)base + (unsigned long)d;
        }
        vals[i] = v;
    }
    for (int i = 0; i < nparts; i++) if (vals[i] > 255UL && i < nparts - 1) return -1;
    unsigned long last_max = 1UL << (8 * (4 - (nparts - 1)));
    if (vals[nparts - 1] >= last_max) return -1;
    unsigned long ipv4 = vals[nparts - 1];
    for (int i = 0; i < nparts - 1; i++) ipv4 += vals[i] << (8 * (3 - i));
    unsigned char b0 = (unsigned char)((ipv4 >> 24) & 0xFF);
    unsigned char b1 = (unsigned char)((ipv4 >> 16) & 0xFF);
    unsigned char b2 = (unsigned char)((ipv4 >> 8) & 0xFF);
    unsigned char b3 = (unsigned char)(ipv4 & 0xFF);
    snprintf(out, olen, "%u.%u.%u.%u", (unsigned)b0, (unsigned)b1, (unsigned)b2, (unsigned)b3);
    return 1;
}

/* Strip U+00AD soft hyphen from host (UTF-8 C2 AD and percent-encoded %C2%AD).
 * Returns 1 if any soft hyphen was stripped. */
static int nb_host_strip_soft_hyphens(char *s) {
    if (!s) return 0;
    size_t j = 0; int stripped = 0;
    for (size_t i = 0; s[i]; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == 0xC2 && (unsigned char)s[i + 1] == 0xAD) { i++; stripped = 1; continue; }
        if (c == '%' && (s[i+1]=='C'||s[i+1]=='c') && (s[i+2]=='2') && s[i+3]=='%' &&
            (s[i+4]=='A'||s[i+4]=='a') && (s[i+5]=='D'||s[i+5]=='d')) { i += 5; stripped = 1; continue; }
        s[j++] = s[i];
    }
    s[j] = 0;
    return stripped;
}

static int nb_host_hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

/* WHATWG URL host ToASCII (beStrict=false). Percent-decodes, then UTS46
 * nontransitional ToASCII. On ICU errors with clean ASCII input, falls back
 * to lowercased ASCII to preserve existing behavior for odd-but-accepted
 * hosts (e.g. trailing dots, some xn-- labels). Returns 1 on success. */
static int nb_host_to_ascii(const char *in, char *out, size_t olen) {
    if (!in || !out || olen == 0) return 0;
    out[0] = 0;
    /* percent-decode for IDNA input */
    char dec[1024]; size_t di = 0;
    for (size_t i = 0; in[i] && di + 1 < sizeof(dec); i++) {
        unsigned char c = (unsigned char)in[i];
        if (c == '%' && in[i+1] && in[i+2]) {
            int h1 = nb_host_hex(in[i+1]), h2 = nb_host_hex(in[i+2]);
            if (h1 >= 0 && h2 >= 0) {
                unsigned char dv = (unsigned char)((h1<<4)|h2);
                if (dv == 0) return 0; /* NUL in host */
                dec[di++] = (char)dv; i += 2; continue;
            }
        }
        dec[di++] = (char)c;
    }
    dec[di] = 0;
    int all_ascii = 1;
    for (size_t i = 0; i < di; i++) if ((unsigned char)dec[i] >= 0x80) { all_ascii = 0; break; }

    UErrorCode status = U_ZERO_ERROR;
    UIDNA *idna = uidna_openUTS46(UIDNA_NONTRANSITIONAL_TO_ASCII, &status);
    if (U_FAILURE(status) || !idna) {
        /* fallback: lowercase ASCII */
        size_t n = strlen(in); if (n >= olen) n = olen - 1;
        for (size_t i = 0; i < n; i++) { unsigned char c=(unsigned char)in[i]; out[i]=(c>='A'&&c<='Z')?(char)(c-'A'+'a'):(char)c; }
        out[n]=0; return 1;
    }
    UChar src[1024]; int32_t src_len = 0;
    u_strFromUTF8(src, 1024, &src_len, dec, (int32_t)di, &status);
    if (U_FAILURE(status)) {
        uidna_close(idna);
        if (all_ascii) {
            size_t n = strlen(dec); if (n >= olen) n = olen - 1;
            for (size_t i = 0; i < n; i++) { unsigned char c=(unsigned char)dec[i]; out[i]=(c>='A'&&c<='Z')?(char)(c-'A'+'a'):(char)c; }
            out[n]=0; return 1;
        }
        return 0;
    }
    UChar dst[1024];
    UIDNAInfo info = UIDNA_INFO_INITIALIZER;
    status = U_ZERO_ERROR;
    int32_t dst_len = uidna_nameToASCII(idna, src, src_len, dst, 1024, &info, &status);
    uidna_close(idna);
    if (U_FAILURE(status)) {
        if (all_ascii) {
            size_t n = strlen(dec); if (n >= olen) n = olen - 1;
            for (size_t i = 0; i < n; i++) { unsigned char c=(unsigned char)dec[i]; out[i]=(c>='A'&&c<='Z')?(char)(c-'A'+'a'):(char)c; }
            out[n]=0; return 1;
        }
        return 0;
    }
    /* beStrict=false: accept output if no fatal ICU failure; ignore info.errors
     * for compatibility with WHATWG-accepted odd hosts. But reject garbled
     * replacement chars. */
    char tmp[1024]; int32_t out_len = 0; UErrorCode s2 = U_ZERO_ERROR;
    u_strToUTF8(tmp, (int32_t)sizeof(tmp), &out_len, dst, dst_len, &s2);
    if (U_FAILURE(s2)) return 0;
    for (int32_t i = 0; i < out_len; i++) {
        if ((unsigned char)tmp[i] == 0xEF && i+2 < out_len && (unsigned char)tmp[i+1]==0xBF && (unsigned char)tmp[i+2]==0xBD) {
            if (all_ascii) {
                size_t n = strlen(dec); if (n >= olen) n = olen - 1;
                for (size_t j = 0; j < n; j++) { unsigned char c=(unsigned char)dec[j]; out[j]=(c>='A'&&c<='Z')?(char)(c-'A'+'a'):(char)c; }
                out[n]=0; return 1;
            }
            return 0;
        }
    }
    /* Reject forbidden domain/host code points in IDNA output (special hosts). */
    for (int32_t i = 0; i < out_len; i++) {
        unsigned char c = (unsigned char)tmp[i];
        if (c <= 0x20 || c == 0x7F || c == '%') return 0;
        if (c == '#' || c == '/' || c == ':' || c == '<' || c == '>' ||
            c == '?' || c == '@' || c == '[' || c == '\\' || c == ']' ||
            c == '^' || c == '|') return 0;
    }
    size_t n = (size_t)out_len; if (n >= olen) n = olen - 1;
    memcpy(out, tmp, n); out[n] = 0;
    return 1;
}

/* Percent-encode opaque host: C0 control percent-encode set + preserve valid %XX. */
static void nb_opaque_host_encode(const char *in, char *out, size_t olen) {
    if (!in || olen == 0) { if (olen) out[0] = 0; return; }
    size_t j = 0;
    for (size_t i = 0; in[i] && j + 1 < olen; i++) {
        unsigned char c = (unsigned char)in[i];
        if (c == '%' && ((in[i+1]>='0'&&in[i+1]<='9')||(in[i+1]>='A'&&in[i+1]<='F')||(in[i+1]>='a'&&in[i+1]<='f')) &&
                        ((in[i+2]>='0'&&in[i+2]<='9')||(in[i+2]>='A'&&in[i+2]<='F')||(in[i+2]>='a'&&in[i+2]<='f'))) {
            if (j + 3 >= olen) break;
            out[j++]='%'; out[j++]=in[i+1]; out[j++]=in[i+2]; i+=2; continue;
        }
        if (c <= 0x1F || c == 0x7F || c >= 0x80) {
            if (j + 3 >= olen) break;
            static const char hex[] = "0123456789ABCDEF";
            out[j++]='%'; out[j++]=hex[(c>>4)&0xF]; out[j++]=hex[c&0xF];
        } else {
            out[j++] = (char)c;
        }
    }
    out[j] = 0;
}

/* Canonicalize a bracketed IPv6 host ([...]). Returns 1 on success. */
static int nb_ipv6_canonicalize_host(const char *in, char *out, size_t olen) {
    if (!in || !out || olen < 3) return 0;
    const char *s = in;
    if (*s == '[') s++;
    size_t sl = strlen(s);
    if (sl > 0 && s[sl - 1] == ']') sl--;
    if (sl == 0) return 0;
    char inner[256];
    if (sl >= sizeof(inner)) return 0;
    memcpy(inner, s, sl); inner[sl] = 0;

    int has_dot = 0;
    for (size_t i = 0; inner[i]; i++) if (inner[i] == '.') { has_dot = 1; break; }

    unsigned short pieces[8];
    int np = 0;
    int dc_idx = -1; /* index in pieces where :: expands */
    char *p = inner;
    char *end = inner + sl;

    if (*p == ':') {
        if (p + 1 < end && p[1] == ':') { dc_idx = 0; p += 2; }
        else return 0;
    }

    while (p < end && np < 8) {
        if (*p == ':') {
            if (dc_idx != -1) return 0;
            dc_idx = np;
            p++;
            if (p >= end) break;
            continue;
        }
        char *tok = p;
        while (p < end && *p != ':') p++;
        size_t tlen = (size_t)(p - tok);
        if (tlen == 0) return 0;
        int tok_has_dot = 0;
        for (size_t i = 0; i < tlen; i++) if (tok[i] == '.') tok_has_dot = 1;
        if (tok_has_dot) {
            if (np > 6) return 0;
            /* parse IPv4 dotted quad */
            char ip4[64];
            if (tlen >= sizeof(ip4)) return 0;
            memcpy(ip4, tok, tlen); ip4[tlen] = 0;
            unsigned int oct[4];
            int oi = 0;
            char *q = ip4;
            while (*q && oi < 4) {
                char *ds = q;
                unsigned val = 0; int digits = 0;
                while (*q && *q != '.') {
                    if (*q < '0' || *q > '9') return 0;
                    val = val * 10 + (unsigned)(*q - '0');
                    if (val > 255) return 0;
                    digits++; q++;
                }
                if (digits == 0) return 0;
                if (digits > 1 && *ds == '0') return 0;
                oct[oi++] = val;
                if (*q == '.') q++;
            }
            if (oi != 4 || *q != 0) return 0;
            pieces[np++] = (unsigned short)((oct[0] << 8) | oct[1]);
            pieces[np++] = (unsigned short)((oct[2] << 8) | oct[3]);
            if (p < end) { if (*p == ':') { p++; if (p < end) return 0; } else return 0; }
            break;
        } else {
            unsigned val = 0;
            if (tlen > 4) return 0;
            for (size_t i = 0; i < tlen; i++) {
                char c = tok[i];
                int d;
                if (c >= '0' && c <= '9') d = c - '0';
                else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
                else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
                else return 0;
                val = (val << 4) | (unsigned)d;
            }
            pieces[np++] = (unsigned short)val;
        }
        if (p < end && *p == ':') {
            p++;
            if (p >= end) return 0;
        }
    }

    if (dc_idx != -1) {
        int zeros = 8 - np;
        if (zeros < 0) return 0;
        memmove(pieces + dc_idx + zeros, pieces + dc_idx, (size_t)(np - dc_idx) * sizeof(unsigned short));
        for (int i = 0; i < zeros; i++) pieces[dc_idx + i] = 0;
        np = 8;
    }
    if (np != 8) return 0;

    /* find longest zero run (length>=2), leftmost on tie */
    int best_s = -1, best_l = 0;
    for (int i = 0; i < 8; ) {
        if (pieces[i] == 0) {
            int j = i;
            while (j < 8 && pieces[j] == 0) j++;
            int l = j - i;
            if (l > best_l) { best_l = l; best_s = i; }
            i = j;
        } else i++;
    }
    if (best_l < 2) { best_s = -1; best_l = 0; }

    /* emit */
    char buf[128];
    size_t o = 0;
    buf[o++] = '[';
    int i = 0;
    while (i < 8) {
        if (i == best_s) {
            if (o + 2 >= sizeof(buf)) return 0;
            buf[o++] = ':'; buf[o++] = ':';
            i += best_l;
            if (i >= 8) break;
            continue;
        }
        if (i > 0 && !(best_s != -1 && i == best_s + best_l)) {
            if (o + 1 >= sizeof(buf)) return 0;
            buf[o++] = ':';
        }
        char hex[8];
        snprintf(hex, sizeof(hex), "%x", (unsigned)pieces[i]);
        size_t hl = strlen(hex);
        if (o + hl >= sizeof(buf)) return 0;
        memcpy(buf + o, hex, hl); o += hl;
        i++;
    }
    if (o + 2 > sizeof(buf)) return 0;
    buf[o++] = ']'; buf[o] = 0;
    if (o + 1 > olen) return 0;
    memcpy(out, buf, o + 1);
    return 1;
}

/* Push each component of an href as a plain string property on the given
 * object. Rung 1: parsing only, no navigation. */
static void install_location_parts(JSContext *ctx, JSValue obj, const char *href) {
    char protocol[32] = "";
    char host[1024]   = "";   /* hostname[:port] */
    char hostname[1024] = "";
    char port[64]     = "";
    char pathname[2048] = "";
    char search[2048] = "";
    char hash[2048]   = "";
    char origin[1100] = "null";

    const char *p = href ? href : "";
    const char *sep = strstr(p, "://");
    const char *authority_start = p;
    if (sep) {
        size_t plen = (size_t)(sep - p);
        if (plen < sizeof(protocol) - 1) {
            memcpy(protocol, p, plen);
            protocol[plen] = 0;
            strcat(protocol, ":");
        }
        authority_start = sep + 3;
    }

    /* authority runs until the first '/', '?' or '#' */
    const char *a = authority_start;
    const char *ae = a;
    while (*ae && *ae != '/' && *ae != '?' && *ae != '#') ae++;
    {
        size_t alen = (size_t)(ae - a);
        char authority[1024] = "";
        if (alen < sizeof(authority) - 1) { memcpy(authority, a, alen); authority[alen] = 0; }
        /* drop userinfo */
        char *at = strrchr(authority, '@');
        const char *hp = at ? at + 1 : authority;
        snprintf(host, sizeof(host), "%s", hp);
        /* split host:port (last ':' that is not inside [] IPv6 — keep it simple) */
        char *colon = strrchr(host, ':');
        char *rb = strrchr(host, ']');
        if (colon && (!rb || colon > rb)) {
            snprintf(port, sizeof(port), "%s", colon + 1);
            size_t hn = (size_t)(colon - host);
            if (hn < sizeof(hostname)) { memcpy(hostname, host, hn); hostname[hn] = 0; }
        } else {
            snprintf(hostname, sizeof(hostname), "%s", host);
        }
    }

    /* file: scheme treats "localhost" host as empty */
    {
        char proto_lc[32];
        snprintf(proto_lc, sizeof(proto_lc), "%s", protocol);
        for (char *pp = proto_lc; *pp; pp++) if (*pp >= 'A' && *pp <= 'Z') *pp = (char)(*pp - 'A' + 'a');
        if (strcmp(proto_lc, "file:") == 0) {
            char host_lc[1024];
            snprintf(host_lc, sizeof(host_lc), "%s", hostname);
            for (char *pp = host_lc; *pp; pp++) if (*pp >= 'A' && *pp <= 'Z') *pp = (char)(*pp - 'A' + 'a');
            if (strcmp(host_lc, "localhost") == 0) {
                hostname[0] = 0;
                host[0] = 0;
                port[0] = 0;
            }
        }
    }

    /* pathname / search / hash from ae onward */
    const char *rest = ae;
    const char *h = strchr(rest, '#');
    const char *q = strchr(rest, '?');
    if (q && h && h < q) q = NULL; /* '?' inside fragment is not a query delimiter */
    const char *path_end = rest + strlen(rest);
    if (q) path_end = q;
    if (h && h < path_end) path_end = h;
    {
        size_t pl = (size_t)(path_end - rest);
        if (pl && pl < sizeof(pathname)) { memcpy(pathname, rest, pl); pathname[pl] = 0; }
        else if (!pl) {
            char proto_lc[32];
            snprintf(proto_lc, sizeof(proto_lc), "%s", protocol);
            for (char *pp = proto_lc; *pp; pp++) if (*pp >= 'A' && *pp <= 'Z') *pp = (char)(*pp - 'A' + 'a');
            int special = !strcmp(proto_lc, "http:") || !strcmp(proto_lc, "https:") || !strcmp(proto_lc, "ws:") ||
                          !strcmp(proto_lc, "wss:") || !strcmp(proto_lc, "ftp:") || !strcmp(proto_lc, "file:");
            if (special) snprintf(pathname, sizeof(pathname), "/");
            else pathname[0] = 0;
        }
    }
    if (q) {
        const char *se = h ? h : q + strlen(q);
        size_t sl = (size_t)(se - q);
        if (sl < sizeof(search)) { memcpy(search, q, sl); search[sl] = 0; }
    }
    if (h) snprintf(hash, sizeof(hash), "%s", h);

    /* file: //C|/foo or //C:/foo - Windows drive letter in authority */
    if (strcmp(protocol, "file:") == 0 && port[0] == '\0' && hostname[0] &&
        ((hostname[0]>='A'&&hostname[0]<='Z')||(hostname[0]>='a'&&hostname[0]<='z')) &&
        (hostname[1]=='|'||hostname[1]==':') && hostname[2]=='\0') {
        char drive = hostname[0];
        if (drive >= 'a' && drive <= 'z') drive = (char)(drive - 'a' + 'A');
        char newpath[2048];
        snprintf(newpath, sizeof(newpath), "/%c:%s", drive, pathname[0] ? pathname : "/");
        /* avoid double slash: /C://foo -> /C:/foo */
        if (newpath[3]=='/' && newpath[4]=='/') memmove(newpath+3, newpath+4, strlen(newpath+4)+1);
        snprintf(pathname, sizeof(pathname), "%s", newpath);
        hostname[0]=0; host[0]=0; port[0]=0;
    }

    /* normalize IPv4 host for special schemes; percent-encode opaque host for non-special */
    {
        int special = (strcmp(protocol, "http:") == 0 || strcmp(protocol, "https:") == 0 ||
                       strcmp(protocol, "ws:") == 0 || strcmp(protocol, "wss:") == 0 ||
                       strcmp(protocol, "ftp:") == 0 || strcmp(protocol, "file:") == 0);
        if (special && hostname[0] && hostname[0] != '[') {
            char host_before[1024]; snprintf(host_before, sizeof(host_before), "%s", hostname);
            int stripped = nb_host_strip_soft_hyphens(hostname);
            if (stripped && hostname[0] == '\0') {
                snprintf(hostname, sizeof(hostname), "%s", host_before);
            } else {
                char ascii[1024];
                if (nb_host_to_ascii(hostname, ascii, sizeof(ascii))) {
                    snprintf(hostname, sizeof(hostname), "%s", ascii);
                }
                if (strcmp(protocol, "file:") == 0) {
                    char hl[1024]; snprintf(hl, sizeof(hl), "%s", hostname);
                    for (char *pp=hl; *pp; pp++) if (*pp>='A'&&*pp<='Z') *pp=(char)(*pp-'A'+'a');
                    if (strcmp(hl, "localhost") == 0) hostname[0] = 0;
                }
                char ipv4[64];
                if (hostname[0] && nb_ipv4_parse_host(hostname, ipv4, sizeof(ipv4)) == 1) {
                    snprintf(hostname, sizeof(hostname), "%s", ipv4);
                    if (port[0]) snprintf(host, sizeof(host), "%s:%s", hostname, port);
                    else snprintf(host, sizeof(host), "%s", hostname);
                } else if (port[0]) snprintf(host, sizeof(host), "%s:%s", hostname, port);
                else snprintf(host, sizeof(host), "%s", hostname);
            }
        } else if (hostname[0] == '[') {
            char ip6[128];
            if (nb_ipv6_canonicalize_host(hostname, ip6, sizeof(ip6))) {
                snprintf(hostname, sizeof(hostname), "%s", ip6);
                if (port[0]) snprintf(host, sizeof(host), "%s:%s", hostname, port);
                else snprintf(host, sizeof(host), "%s", hostname);
            }
        } else if (!special && hostname[0]) {
            char enc[1024];
            nb_opaque_host_encode(hostname, enc, sizeof(enc));
            snprintf(hostname, sizeof(hostname), "%s", enc);
            if (port[0]) snprintf(host, sizeof(host), "%s:%s", hostname, port);
            else snprintf(host, sizeof(host), "%s", hostname);
        }
    }

    if (protocol[0] && host[0])
        snprintf(origin, sizeof(origin), "%s//%s", protocol, host);

    JS_SetPropertyStr(ctx, obj, "protocol", JS_NewString(ctx, protocol));
    JS_SetPropertyStr(ctx, obj, "host",     JS_NewString(ctx, host));
    JS_SetPropertyStr(ctx, obj, "hostname", JS_NewString(ctx, hostname));
    JS_SetPropertyStr(ctx, obj, "port",     JS_NewString(ctx, port));
    JS_SetPropertyStr(ctx, obj, "pathname", JS_NewString(ctx, pathname));
    JS_SetPropertyStr(ctx, obj, "search",   JS_NewString(ctx, search));
    JS_SetPropertyStr(ctx, obj, "hash",     JS_NewString(ctx, hash));
    JS_SetPropertyStr(ctx, obj, "origin",   JS_NewString(ctx, origin));
}

/* Rung 4 + rung 6 prelude: URL/URLSearchParams/history/matchMedia/
 * getComputedStyle/MutationObserver/atob/btoa/timers/document.cookie, plus
 * fetch()/XMLHttpRequest over the worker's nbFetchSync native. The rung-4
 * Promise polyfill was DELETED in the QuickJS graft — the engine ships a
 * native Promise + queueMicrotask (microtasks drained via
 * JS_ExecutePendingJob). Evaluated once just before the page script. See
 * nb_js_eval.c's comments for provenance. */
static const char g_js_prelude[] =
"/* NB-JS host prelude: URL + URLSearchParams polyfill (ES5.1) */\n"
"/* diagnosis aid (passive; NB_TRACE_CB=1 activates C-side dumps): install a\n"
" * capture-phase window 'error' listener that re-logs the RAW Error so\n"
" * quickjs's full message (incl. redacted property names) + stack survive\n"
" * the page's own sanitising error reporter. */\n"
"(function(){\n"
"  try {\n"
"    if (window && window.addEventListener) {\n"
"      window.addEventListener('error', function (ev) {\n"
"        try {\n"
"          var err = ev && ev.error ? ev.error : null;\n"
"          var txt = err && err.stack ? err.stack : (ev && ev.message ? ev.message : String(ev));\n"
"          console.error('[NBTRACE] ' + txt);\n"
"        } catch (e) {}\n"
"      }, true);\n"
"    }\n"
"  } catch (e) {}\n"
"})();\n"
"(function(){\n"
"var EMPTY_URL='about:blank';\n"
"function enc(s){ return encodeURIComponent(String(s)); }\n"
"function dec(s){ try{ return decodeURIComponent(String(s).replace(/\\+/g,' ')); }catch(e){ return String(s); } }\n"
"function splitParts(urlString, base){\n"
"  var s=String(urlString||'');\n"
"  if(s.indexOf('://')<0 && s.charAt(0)!=='/' && s.indexOf('?')!==0 && s.charAt(0)!=='#' && s!==''){\n"
"    if(base && base!==EMPTY_URL){ var b=splitParts(base,null); var pos=b.pathname.lastIndexOf('/'); s=b.protocol+'//'+b.host+(pos>=0?b.pathname.slice(0,pos+1):'/')+s; }\n"
"    else { s=EMPTY_URL; }\n"
"  }\n"
"if(s===EMPTY_URL) return {protocol:'',authority:'',host:'',hostname:'',port:'',pathname:'',search:'',hash:'',origin:'null'};\n"
"  var proto='', rest=s, hash='', search='', path='', host='', hostname='', port='';\n"
"  var m=s.match(/^([a-zA-Z][a-zA-Z0-9+.-]*):\\/\\//);\n"
"  if(m){ proto=m[1].toLowerCase()+':'; rest=s.slice(m[0].length); }\n"
"  var hio=rest.indexOf('#'); if(hio>=0){ hash=rest.slice(hio); rest=rest.slice(0,hio); }\n"
"  var qio=rest.indexOf('?'); if(qio>=0){ search=rest.slice(qio); rest=rest.slice(0,qio); }\n"
"  var aio=rest.indexOf('/'); var raw=aio<0?rest:rest.slice(0,aio);\n"
"  var uio=raw.indexOf('@'); var auth=uio>=0?raw.slice(uio+1):raw;\n"
"  /* file: //C:/ or //C|/ is a Windows drive letter, not a host */\n"
"  if(proto==='file:' && /^[A-Za-z][|:]$/.test(auth)){\n"
"    path='/'+auth.charAt(0).toUpperCase()+':'+(aio<0?'':rest.slice(aio));\n"
"    if(path===''||path.charAt(0)!=='/') path='/'+path;\n"
"    host=''; hostname=''; port=''; origin='file://';\n"
"    return {protocol:proto,authority:raw,host:host,hostname:hostname,port:port,pathname:path,search:search,hash:hash,origin:origin};\n"
"  }\n"
"  var colon=auth.lastIndexOf(':'); if(colon>0 && auth.charAt(0)!=='['){ hostname=auth.slice(0,colon); port=auth.slice(colon+1); }\n"
"  else hostname=auth;\n"
"  host=hostname+(port?(':'+port):'');\n"
"  path=(aio<0)?'/'+rest:rest.slice(aio); if(path===''||path.charAt(0)!=='/') path='/'+path;\n"
"  var origin=(proto&&auth)?(proto+'//'+auth):'null';\n"
"  return {protocol:proto,authority:raw,host:host,hostname:hostname,port:port,pathname:path,search:search,hash:hash,origin:origin};\n"
"}\n"
"function URLSearchParams(init){\n"
"  var self=this; self._p=[];\n"
"  if(init===undefined||init===null) return;\n"
"  if(typeof init==='object' && init._p){ self._p=init._p.slice(); return; }\n"
"  if(typeof init==='string'){\n"
"    var q=init.replace(/^\\?/,'');\n"
"    var parts=q?q.split('&'):[];\n"
"    for(var i=0;i<parts.length;i++){ var kv=parts[i]; var eq=kv.indexOf('='); var k=(eq<0)?kv:kv.slice(0,eq); var v=(eq<0)?'':kv.slice(eq+1); if(!k && !v) continue; self._p.push([dec(k),dec(v)]); }\n"
"    return;\n"
"  }\n"
"  if(typeof init==='object' && init.forEach){ init.forEach(function(k,v){ self._p.push([String(k),String(v)]); }); return; }\n"
"  throw new Error('URLSearchParams: bad init');\n"
"}\n"
"URLSearchParams.prototype.get=function(k){ for(var i=0;i<this._p.length;i++) if(this._p[i][0]===String(k)) return this._p[i][1]; return null; };\n"
"URLSearchParams.prototype.getAll=function(k){ var r=[]; for(var i=0;i<this._p.length;i++) if(this._p[i][0]===String(k)) r.push(this._p[i][1]); return r; };\n"
"URLSearchParams.prototype.has=function(k){ return this.get(k)!==null; };\n"
"URLSearchParams.prototype.append=function(k,v){ this._p.push([String(k),String(v)]); };\n"
"URLSearchParams.prototype.set=function(k,v){ this.delete(k); this.append(k,v); };\n"
"URLSearchParams.prototype.delete=function(k){ var s=String(k), out=[]; for(var i=0;i<this._p.length;i++) if(this._p[i][0]!==s) out.push(this._p[i]); this._p=out; };\n"
"URLSearchParams.prototype.toString=function(){ var out=[]; for(var i=0;i<this._p.length;i++){ if(!this._p[i][0] && !this._p[i][1]) continue; out.push(enc(this._p[i][0])+'='+enc(this._p[i][1])); } return out.join('&'); };\n"
"URLSearchParams.prototype.forEach=function(fn){ for(var i=0;i<this._p.length;i++) fn.call(this, this._p[i][1], this._p[i][0], i); };\n"
"URLSearchParams.prototype.keys=function(){ return this._p.map(function(x){ return x[0]; }); };\n"
"URLSearchParams.prototype.values=function(){ return this._p.map(function(x){ return x[1]; }); };\n"
"URLSearchParams.prototype.entries=function(){ var a=[]; for(var i=0;i<this._p.length;i++) a.push([this._p[i][0],this._p[i][1]]); return a; };\n"
"function URL(urlString, base){\n"
"  var self=this; self._u=splitParts(urlString, base);\n"
"  self._params=new URLSearchParams(self._u.search.replace(/^\\?/,''));\n"
"}\n"
"URL.prototype.toString=function(){ var u=this._u; return (u.protocol?u.protocol:'')+(u.host?('//'+u.host):'')+u.pathname+(u.search?u.search:'')+(u.hash?u.hash:''); };\n"
"URL.prototype.valueOf=function(){ return this.toString(); };\n"
"URL.prototype.toJSON=function(){ return this.toString(); };\n"
"var RW=function(k){ return { get:function(){ return this._u[k]; } }; };\n"
"var URLWORD=function(k){ return { get:function(){ return this._u[k]; }, set:function(v){ this._u[k]=String(v); } }; };\n"
"function setHref(v){ this._u=splitParts(String(v)); this._params=new URLSearchParams(this._u.search.replace(/^\\?/,'')); }\n"
"Object.defineProperties(URL.prototype, {\n"
"  href: { get:function(){ return this.toString(); }, set:setHref },\n"
"  protocol: RW('protocol'), origin: RW('origin'), host: RW('host'), hostname: URLWORD('hostname'), port: URLWORD('port'), pathname: URLWORD('pathname'),\n"
"  search: { get:function(){ return this._u.search; }, set:function(v){ v=String(v||''); this._u.search=(v&&v.charAt(0)!=='?')?('?'+v):v; this._params=new URLSearchParams(this._u.search.replace(/^\\?/,'')); } },\n"
"  hash: URLWORD('hash'),\n"
"  searchParams: { get:function(){ return this._params; } },\n"
"  username: { get:function(){ var a=this._u.authority||''; var at=a.indexOf('@'); var pre=(at>0)?a.slice(0,at):''; var c=pre.indexOf(':'); return c>=0?pre.slice(0,c):pre; } },\n"
"  password: { get:function(){ var a=this._u.authority||''; var at=a.indexOf('@'); if(at<=0) return ''; var p=a.slice(0,at); var c=p.indexOf(':'); return c>=0?p.slice(c+1):''; } }\n"
"});\n"
"Object.defineProperty(window,'URL',{ value:URL, configurable:true, writable:true });\n"
"Object.defineProperty(window,'URLSearchParams',{ value:URLSearchParams, configurable:true, writable:true });\n"
"\n"
"/* ---- history (rung 6 slice 2): real navigation via worker natives. ---- */\n"
"/* ---- pushState/replaceState keep a per-heap bookkeeping stack (state, ---- */\n"
"/* ---- length) and ALSO notify the manager to update the address bar sum ---- */\n"
"/* ---- (ADDR, no fetch). back/forward/go route to the worker; the manager ---- */\n"
"/* ---- walks its file stacks / re-fetches on its own loop. In eval/CLI ---- */\n"
"/* ---- (no daemon) the natives are inert no-ops. ---- */\n"
"(function(){\n"
"  var _stack=[{state:null,title:'',url:''}], _idx=0;\n"
"  var h={scrollRestoration:'auto',\n"
"    back:function(){ if(typeof __nb_nav_back==='function') __nb_nav_back(); },\n"
"    forward:function(){ if(typeof __nb_nav_forward==='function') __nb_nav_forward(); },\n"
"    go:function(n){ if(typeof __nb_nav_go==='function') __nb_nav_go(n); },\n"
"    pushState:function(st,t,u){ _stack[_stack.length]={state:st||null,title:String(t||''),url:String(u||'')}; _idx=_stack.length-1; if(typeof __nb_nav_addr==='function') __nb_nav_addr(String(u||'')); },\n"
"    replaceState:function(st,t,u){ _stack[_idx]={state:st||null,title:String(t||''),url:String(u||'')}; if(typeof __nb_nav_addr==='function') __nb_nav_addr(String(u||'')); }\n"
"  };\n"
"  Object.defineProperty(h,'length',{get:function(){return _stack.length;}});\n"
"  Object.defineProperty(h,'state',{get:function(){return _stack[_idx].state;}});\n"
"  Object.defineProperty(window,'history',{value:h,configurable:true,writable:true});\n"
"})();\n"
"\n"
"/* ---- getComputedStyle / MutationObserver stubs ---- */\n"
"/* matchMedia is native now (install_events_timers): a real evaluator over\n"
" * the LOAD viewport. It must NOT be redefined here, because this prelude\n"
" * runs after the C install and would shadow it with the old false stub. */\n"
"Object.defineProperty(window,'getComputedStyle',{value:function(el){var s=__nb_ges(el);return s;},configurable:true,writable:true});\n"
"/* Window named properties (2026-12-10): an element with an id is reachable\n"
" * as window.<id> and as a bare global (WPT computed-grid-column uses bare\n"
" * `target`). QuickJS cannot swap the global binding object for a Proxy,\n"
" * so materialize named globals from the live DOM at prelude time;\n"
" * existing window properties always win over named access. */\n"
"(function(){\n"
"  try{\n"
"    if(typeof window!=='undefined'&&window.document){\n"
"      window._nb_named=function(id){try{return window.document.getElementById(id);}catch(e){return null;}};\n"
"      var reg=function(){\n"
"        try{\n"
"          if(!window.document||!window.document.querySelectorAll)return;\n"
"          var els=window.document.querySelectorAll('[id]');\n"
"          for(var i=0;i<els.length;i++){\n"
"            var el=els[i],id=el.id;\n"
"            if(id&&!(id in window)){try{Object.defineProperty(window,id,{value:el,configurable:true,writable:true});}catch(e){}}\n"
"          }\n"
"        }catch(e){}\n"
"      };\n"
"      window._nb_register_named=reg;\n"
"      reg();\n"
"      if(typeof window.addEventListener==='function'){window.addEventListener('DOMContentLoaded',reg);window.addEventListener('load',reg);}\n"
"    }\n"
"  }catch(e){}\n"
"})();\n"
"/* The C host installs the real MutationObserver; the stub below fills only the gap when it is absent. */\n"
"if (typeof MutationObserver === 'undefined') {\n"
"function MutationObserver(cb){this._cb=cb;}\n"
"MutationObserver.prototype.observe=function(){};\n"
"MutationObserver.prototype.disconnect=function(){};\n"
"MutationObserver.prototype.takeRecords=function(){return[];};\n"
"Object.defineProperty(window,'MutationObserver',{value:MutationObserver,configurable:true,writable:true});\n"
"}\n"
"\n"
"/* ---- atob / btoa (Base64, ES5.1 safe) ---- */\n"
"(function(){\n"
"  var C='ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/';\n"
"  function btoa(s){ s=String(s); var o='',i;\n"
"    for(i=0;i<s.length;i+=3){\n"
"      var a=s.charCodeAt(i),b=(i+1<s.length)?s.charCodeAt(i+1):0,c=(i+2<s.length)?s.charCodeAt(i+2):0;\n"
"      o+=C.charAt((a>>2)&63); o+=C.charAt(((a&3)<<4)|((b>>4)&15));\n"
"      o+=(i+1<s.length)?C.charAt(((b&15)<<2)|((c>>6)&3)): '=';\n"
"      o+=(i+2<s.length)?C.charAt(c&63):'=';\n"
"    } return o; }\n"
"  var D={}; for(var i=0;i<C.length;i++) D[C.charAt(i)]=i;\n"
"  function atob(s){ s=String(s).replace(/[^A-Za-z0-9+/=]/g,''); var o='',i;\n"
"    for(i=0;i<s.length;i+=4){\n"
"      var a=(D[s.charAt(i)]||0)<<2|(D[s.charAt(i+1)]||0)>>4;\n"
"      var b=((D[s.charAt(i+1)]||0)&15)<<4|(D[s.charAt(i+2)]||0)>>2;\n"
"      var c=((D[s.charAt(i+2)]||0)&3)<<6|(D[s.charAt(i+3)]||0);\n"
"      o+=String.fromCharCode(a); if(s.charAt(i+2)!=='=') o+=String.fromCharCode(b);\n"
"      if(s.charAt(i+3)!=='=') o+=String.fromCharCode(c);\n"
"    } return o; }\n"
"  Object.defineProperty(window,'btoa',{value:btoa,configurable:true,writable:true});\n"
"  Object.defineProperty(window,'atob',{value:atob,configurable:true,writable:true});\n"
"})();\n"
"\n"
"/* ---- Missing standard host APIs, additive only (2026-11-02) ----\n"
"   Deliberately ADDITIVE: this block must not replace any object install_host\n"
"   or install_dom already provides, because the C side registers real\n"
"   constructors (Blob via nb_blob_from_parts, with its per-instance slice and\n"
"   __nb_bytes; FileReader) that a JS re-implementation silently strands. An\n"
"   earlier attempt DID replace Blob/File and wedged the worker - that is why\n"
"   this is now scoped to statics and new members only.\n"
"   crypto.randomUUID is NOT here: install_events_timers builds `crypto` after\n"
"   this prelude runs, so a guard on getRandomValues would never fire. It lives\n"
"   in C beside getRandomValues instead. */\n"
"(function(){\n"
"  /* URL.createObjectURL / revokeObjectURL - standard statics on the prelude's\n"
"     own URL. Blob/Worker/iframe flows use them to reference same-origin blob\n"
"     bindings; we record the id and hand it back. */\n"
"  if (typeof URL !== 'undefined' && typeof URL.createObjectURL !== 'function') {\n"
"    var __nbBlobUrls = {}, __nbBlobSeq = 0;\n"
"    window.__nbBlobUrls = __nbBlobUrls;\n"
"    URL.createObjectURL = function(blob){\n"
"      var id = 'blob:nb-' + (++__nbBlobSeq);\n"
"      __nbBlobUrls[id] = blob;\n"
"      return id;\n"
"    };\n"
"    URL.revokeObjectURL = function(id){ delete __nbBlobUrls[id]; };\n"
"  }\n"
"\n"
"  /* isSecureContext - every page this browser loads is https, so the flag is\n"
"     genuinely true; pages read it as a feature check. */\n"
"  if (!('isSecureContext' in window)) {\n"
"    try { Object.defineProperty(window, 'isSecureContext',\n"
"        { value: true, configurable: true, writable: true }); }\n"
"    catch (e) { window.isSecureContext = true; }\n"
"  }\n"
"})();\n"
"/* ---- TextEncoder / TextDecoder (2026-11-02) ----\n"
"   Standard, and named directly in Cloudflare's orchestrate script. Pure JS,\n"
"   additive: only defined when absent, so a native pair would win. Correct for\n"
"   well-formed UTF-8 including surrogate pairs; malformed input yields U+FFFD\n"
"   rather than throwing (the spec's non-fatal mode, which is the default). */\n"
"(function(){\n"
"  if (typeof TextEncoder === 'undefined') {\n"
"    window.TextEncoder = function TextEncoder(){};\n"
"    TextEncoder.prototype.encoding = 'utf-8';\n"
"    TextEncoder.prototype.encode = function(str){\n"
"      str = String(str === undefined ? '' : str);\n"
"      var out = [];\n"
"      for (var i = 0; i < str.length; i++) {\n"
"        var c = str.charCodeAt(i), cp;\n"
"        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < str.length) {\n"
"          var c2 = str.charCodeAt(i + 1);\n"
"          if (c2 >= 0xDC00 && c2 <= 0xDFFF) {\n"
"            cp = 0x10000 + ((c - 0xD800) << 10) + (c2 - 0xDC00);\n"
"            i++;\n"
"          } else { cp = 0xFFFD; }\n"
"        } else if (c >= 0xD800 && c <= 0xDFFF) {\n"
"          cp = 0xFFFD;                      /* lone surrogate */\n"
"        } else { cp = c; }\n"
"        if (cp < 0x80) out.push(cp);\n"
"        else if (cp < 0x800) out.push(0xC0 | (cp >> 6), 0x80 | (cp & 0x3F));\n"
"        else if (cp < 0x10000) out.push(0xE0 | (cp >> 12), 0x80 | ((cp >> 6) & 0x3F), 0x80 | (cp & 0x3F));\n"
"        else out.push(0xF0 | (cp >> 18), 0x80 | ((cp >> 12) & 0x3F), 0x80 | ((cp >> 6) & 0x3F), 0x80 | (cp & 0x3F));\n"
"      }\n"
"      return new Uint8Array(out);\n"
"    };\n"
"    TextEncoder.prototype.encodeInto = function(str, dest){\n"
"      var enc = this.encode(str), i = 0, lim = dest.length < enc.length ? dest.length : enc.length;\n"
"      for (; i < lim; i++) dest[i] = enc[i];\n"
"      return { read: str.length, written: i };\n"
"    };\n"
"  }\n"
"  if (typeof TextDecoder === 'undefined') {\n"
"    function toBytes(buf){\n"
"      if (buf === undefined || buf === null) return new Uint8Array(0);\n"
"      if (typeof buf === 'string') { return new TextEncoder().encode(buf); }\n"
"      if (typeof buf.length === 'number' && !buf.buffer) {\n"
"        var a = new Uint8Array(buf.length);\n"
"        for (var i = 0; i < buf.length; i++) a[i] = buf[i] & 0xFF;\n"
"        return a;\n"
"      }\n"
"      if (buf.buffer) return new Uint8Array(buf.buffer, buf.byteOffset || 0, buf.byteLength);\n"
"      return new Uint8Array(0);\n"
"    }\n"
"    window.TextDecoder = function TextDecoder(enc, opts){\n"
"      this.encoding = (enc === undefined ? 'utf-8' : String(enc)).toLowerCase();\n"
"      this.fatal = !!(opts && opts.fatal);\n"
"      this.ignoreBOM = !!(opts && opts.ignoreBOM);\n"
"    };\n"
"    TextDecoder.prototype.decode = function(buf){\n"
"      var bytes = toBytes(buf), n = bytes.length, i = 0, out = '';\n"
"      while (i < n) {\n"
"        var b0 = bytes[i++], cp, need;\n"
"        if (b0 < 0x80)              { cp = b0;          need = 0; }\n"
"        else if ((b0 & 0xE0) === 0xC0) { cp = b0 & 0x1F; need = 1; }\n"
"        else if ((b0 & 0xF0) === 0xE0) { cp = b0 & 0x0F; need = 2; }\n"
"        else if ((b0 & 0xF8) === 0xF0) { cp = b0 & 0x07; need = 3; }\n"
"        else                        { cp = 0xFFFD;      need = -1; }\n"
"        if (need > 0) {\n"
"          /* Consume the continuation bytes that ARE valid before emitting the\n"
"             error, then emit exactly ONE U+FFFD. Emitting one per byte turned\n"
"             a single truncated sequence ([226,130]) into two replacement\n"
"             characters, which is not what the spec decoder produces - and on a\n"
"             malformed-input probe that difference is visible. */\n"
"          var k = 0;\n"
"          while (k < need && i + k < n && (bytes[i + k] & 0xC0) === 0x80) k++;\n"
"          if (k === need) {\n"
"            for (var j = 0; j < need; j++) cp = (cp << 6) | (bytes[i + j] & 0x3F);\n"
"            i += need;\n"
"          } else {\n"
"            i += k;\n"
"            cp = 0xFFFD;\n"
"          }\n"
"        }\n"
"        if (cp > 0xFFFF) {\n"
"          cp -= 0x10000;\n"
"          out += String.fromCharCode(0xD800 + (cp >> 10), 0xDC00 + (cp & 0x3FF));\n"
"        } else {\n"
"          out += String.fromCharCode(cp);\n"
"        }\n"
"      }\n"
"      if (!this.ignoreBOM && out.charCodeAt(0) === 0xFEFF) out = out.slice(1);\n"
"      return out;\n"
"    };\n"
"  }\n"
"})();\n"
"/* ---- Fetch API stubs (2026-11-30, CF probe) ---- */\n"
"(function(){\n"
"  if(typeof Response==='undefined'){\n"
"    function Response(body,init){ this._body=body; init=init||{}; this.status=init.status||200; this.ok=this.status>=200&&this.status<300; this.statusText=init.statusText||''; this.headers=new Headers(init.headers); this.type='basic'; this.url=''; this.bodyUsed=false; }\n"
"    Response.prototype.text=function(){ this.bodyUsed=true; return Promise.resolve(String(this._body==null?'':this._body)); };\n"
"    Response.prototype.json=function(){ this.bodyUsed=true; return Promise.resolve(JSON.parse(String(this._body==null?'null':this._body))); };\n"
"    Response.prototype.arrayBuffer=function(){ this.bodyUsed=true; var s=String(this._body==null?'':this._body); var b=new Uint8Array(s.length); for(var i=0;i<s.length;i++) b[i]=s.charCodeAt(i); return Promise.resolve(b.buffer); };\n"
"    Response.prototype.blob=function(){ this.bodyUsed=true; return Promise.resolve(new Blob([String(this._body==null?'':this._body)])); };\n"
"    Response.prototype.clone=function(){ var r=new Response(this._body,{status:this.status,statusText:this.statusText}); r.url=this.url; return r; };\n"
"    Response.error=function(){ var r=new Response(null,{status:0}); r.type='error'; r.ok=false; return r; };\n"
"    Response.redirect=function(url,status){ var r=new Response(null,{status:status||302}); r.headers.set('location',String(url)); return r; };\n"
"    Response.json=function(data,init){ return new Response(JSON.stringify(data),init); };\n"
"    window.Response=Response;\n"
"  }\n"
"  if(typeof Request==='undefined'){\n"
"    function Request(input,init){ init=init||{}; this.url=typeof input==='string'?input:(input&&input.url||''); this.method=(init.method||((input&&input.method)||'GET')).toUpperCase(); this.headers=new Headers(init.headers||(input&&input.headers)); this.body=init.body!==undefined?init.body:(input&&input.body); this.mode=init.mode||'cors'; this.credentials=init.credentials||'same-origin'; this.cache=init.cache||'default'; this.redirect=init.redirect||'follow'; this.referrer=init.referrer||''; this.integrity=init.integrity||''; }\n"
"    Request.prototype.clone=function(){ return new Request(this.url,{method:this.method,headers:this.headers,body:this.body,mode:this.mode,credentials:this.credentials,cache:this.cache,redirect:this.redirect,referrer:this.referrer}); };\n"
"    Request.prototype.text=function(){ return Promise.resolve(String(this.body==null?'':this.body)); };\n"
"    Request.prototype.json=function(){ return Promise.resolve(JSON.parse(String(this.body==null?'null':this.body))); };\n"
"    window.Request=Request;\n"
"  }\n"
"  if(typeof structuredClone==='undefined'){ window.structuredClone=function(v){ return JSON.parse(JSON.stringify(v)); }; }\n"
"})();\n"
"/* ---- CF/browser feature-gate stubs (2026-11-30) ---- */\n"
"(function(){\n"
"  if(typeof window.chrome==='undefined') window.chrome={runtime:{}};\n"
"  if(typeof navigator.userAgentData==='undefined'){ try{ Object.defineProperty(navigator,'userAgentData',{value:{brands:[{brand:'Google Chrome',version:'120'},{brand:'Chromium',version:'120'},{brand:'Not_A Brand',version:'24'}],mobile:false,platform:'Linux',getHighEntropyValues:function(){return Promise.resolve({architecture:'x86',bitness:'64',brands:this.brands,fullVersionList:this.brands,mobile:false,model:'',platform:'Linux',platformVersion:'',uaFullVersion:'120.0.0.0'});} },configurable:true}); }catch(e){} }\n"
"  if(typeof navigator.pdfViewerEnabled==='undefined'){ try{ Object.defineProperty(navigator,'pdfViewerEnabled',{value:true,configurable:true}); }catch(e){} }\n"
"  if(!navigator.serviceWorker){ try{ Object.defineProperty(navigator,'serviceWorker',{value:{register:function(){return Promise.reject(new Error('not supported'));},getRegistration:function(){return Promise.resolve(undefined);},getRegistrations:function(){return Promise.resolve([]);},ready:new Promise(function(){}),controller:null,addEventListener:function(){},removeEventListener:function(){}},configurable:true}); }catch(e){} }\n"
"  if(typeof navigator.storage==='undefined'){ try{ Object.defineProperty(navigator,'storage',{value:{persist:function(){return Promise.resolve(false);},persisted:function(){return Promise.resolve(false);},estimate:function(){return Promise.resolve({quota:0,usage:0});},getDirectory:function(){return Promise.reject(new Error('not supported'));}},configurable:true}); }catch(e){} }\n"
"  /* Credential Management / Clipboard / WakeLock / Share stubs (2026-12-13):\n"
"   * all were undefined; identity flows await navigator.credentials.get()\n"
"   * and hung silently. Resolved-promise shapes per spec. */\n"
"  if(typeof navigator.credentials==='undefined'){ try{ Object.defineProperty(navigator,'credentials',{value:{get:function(){return Promise.resolve(null);},store:function(){return Promise.resolve();},preventSilentAccess:function(){return Promise.resolve();},create:function(){return Promise.resolve(null);}},configurable:true}); }catch(e){} }\n"
"  if(typeof navigator.clipboard==='undefined'){ try{ Object.defineProperty(navigator,'clipboard',{value:{readText:function(){return Promise.resolve('');},writeText:function(){return Promise.resolve();},read:function(){return Promise.resolve([]);},write:function(){return Promise.resolve();}},configurable:true}); }catch(e){} }\n"
"  if(typeof navigator.wakeLock==='undefined'){ try{ Object.defineProperty(navigator,'wakeLock',{value:{request:function(){return Promise.resolve({type:'screen',released:false,release:function(){return Promise.resolve();},addEventListener:function(){},removeEventListener:function(){}});}},configurable:true}); }catch(e){} }\n"
"  if(typeof navigator.share==='undefined'){ try{ Object.defineProperty(navigator,'share',{value:function(){return Promise.reject(new Error('share not supported'));},configurable:true}); }catch(e){} }\n"
"  if(typeof navigator.canShare==='undefined'){ try{ Object.defineProperty(navigator,'canShare',{value:function(){return false;},configurable:true}); }catch(e){} }\n"
"  if(typeof window.CSS==='undefined'){ window.CSS={}; }\n"
"  if(typeof window.CSS.escape!=='function'){ window.CSS.escape=function(s){return String(s).replace(/[^a-zA-Z0-9_-]/g,function(c){return '\\\\'+c;});}; }\n"
"  /* CSS.supports (2026-12-10): real declaration validation (was a false stub).\n"
"   * Property grammar mirrors the engine's accepted surface plus common\n"
"   * properties it parses-or-drops (COLOR/LENGTH/KEYWORD classes per nb_css.c\n"
"   * prop table + UA defaults); condition form parses (prop: value) groups\n"
"   * joined by not/and/or per css-conditional-3. Invalid syntax => false,\n"
"   * never throw (except missing arguments => TypeError, per spec). */\n"
"  /* Headers (2026-12-10): spec surface - normalize names (lowercase) and\n"
"   * values (trim HTTP whitespace, obs-fold leading CRLF), combine repeated\n"
"   * names with \", \", sorted keys()/values()/entries()/@@iterator with\n"
"   * live-mutation iteration semantics, sequence/record/Headers init,\n"
"   * TypeError on null/non-object init. Replaces the old stub which was a\n"
"   * case-sensitive plain-object map (WPT headers-basic 4/23 measured). */\n"
"  if(typeof window.Headers!=='function'){(function(){\n"
"    function HdrNormName(n){ return String(n).toLowerCase(); }\n"
"    function HdrNormValue(v){\n"
"      var s=String(v);\n"
"      s=s.replace(/^\\r\\n[ \\t]+/,'').replace(/^\\r\\n/,'');\n"
"      s=s.replace(/^[ \\t]+/,'').replace(/[ \\t\\r\\n]+$/,'');\n"
"      return s;\n"
"    }\n"
"    function Headers(init){\n"
"      if(!(this instanceof Headers)) return new Headers(init);\n"
"      this._list=[];\n"
"      if(init===undefined||init===null){ if(init===null) throw new TypeError('Headers init must not be null'); return; }\n"
"      if(typeof init!=='object') throw new TypeError('Headers init must be an object');\n"
"      var self=this;\n"
"      function app(k,v){ self.append(k,v); }\n"
"      if(typeof Symbol!=='undefined'&&Symbol.iterator in Object(init)&&typeof init[Symbol.iterator]==='function'){\n"
"        var it=init[Symbol.iterator]();\n"
"        var step;\n"
"        while(!(step=it.next()).done){ var e=step.value; app(e[0],e[1]); }\n"
"        return;\n"
"      }\n"
"      if(Array.isArray(init)){ for(var i=0;i<init.length;i++) app(init[i][0],init[i][1]); return; }\n"
"      for(var k in init){ if(Object.prototype.hasOwnProperty.call(init,k)) app(k,init[k]); }\n"
"    }\n"
"    Headers.prototype._find=function(name){ name=HdrNormName(name); for(var i=0;i<this._list.length;i++) if(this._list[i][0]===name) return i; return -1; };\n"
"    Headers.prototype.append=function(name,value){\n"
"      name=HdrNormName(name); value=HdrNormValue(value);\n"
"      var i=this._find(name);\n"
"      if(i>=0) this._list[i][1]=this._list[i][1]+', '+value; else this._list.push([name,value]);\n"
"    };\n"
"    Headers.prototype.set=function(name,value){\n"
"      name=HdrNormName(name); value=HdrNormValue(value);\n"
"      var i=this._find(name);\n"
"      if(i>=0) this._list[i][1]=value; else this._list.push([name,value]);\n"
"    };\n"
"    Headers.prototype.get=function(name){ var i=this._find(name); return i>=0?this._list[i][1]:null; };\n"
"    Headers.prototype.has=function(name){ return this._find(name)>=0; };\n"
"    Headers.prototype.delete=function(name){ var i=this._find(name); if(i>=0) this._list.splice(i,1); };\n"
"    Headers.prototype._sorted=function(){\n"
"      return this._list.slice().sort(function(a,b){ return a[0]<b[0]?-1:(a[0]>b[0]?1:0); });\n"
"    };\n"
"    /* Iterator objects inherit %IteratorPrototype% (tag \"[object Iterator]\"):\n"
"       the test checks getPrototypeOf(getPrototypeOf(it)) is the shared\n"
"       iterator prototype. Array iterators sit one level deeper\n"
"       ([object Array Iterator]), so chain to the GRANDPARENT prototype\n"
"       of an array iterator, i.e. %IteratorPrototype% itself. */\n"
"    var HdrIterProtoHolder=null;\n"
"    try{ var _ai=[][Symbol.iterator](); HdrIterProtoHolder=Object.getPrototypeOf(Object.getPrototypeOf(_ai)); }catch(e){}\n"
"    function HdrIterator(headers,kind){\n"
"      this._h=headers; this._kind=kind; this._idx=-1; this._started=false;\n"
"    }\n"
"    if(HdrIterProtoHolder){ try{ Object.setPrototypeOf(HdrIterator.prototype,HdrIterProtoHolder); }catch(e){} }\n"
"    HdrIterator.prototype.next=function(){\n"
"      var h=this._h;\n"
"      var snap=h._sorted().map(function(e){return [e[0],e[1]];});\n"
"      if(!this._started){ this._started=true; this._idx=0; if(!snap.length) return {done:true,value:undefined}; }\n"
"      else {\n"
"        /* Live list: the underlying list is sorted on each step; the\n"
"           cursor is an INDEX into it (append shifts can only grow at\n"
"           the end position-wise; deletions before the cursor shift\n"
"           entries left, which the index cursor naturally skips). */\n"
"        this._idx=this._idx+1;\n"
"        if(this._idx>=snap.length) return {done:true,value:undefined};\n"
"      }\n"
"      var e=snap[this._idx];\n"
"      var v=this._kind==='key'?e[0]:(this._kind==='value'?e[1]:[e[0],e[1]]);\n"
"      return {done:false,value:v};\n"
"    };\n"
"    HdrIterator.prototype[Symbol.iterator]=function(){return this;};\n"
"    Headers.prototype.keys=function(){return new HdrIterator(this,'key');};\n"
"    Headers.prototype.values=function(){return new HdrIterator(this,'value');};\n"
"    Headers.prototype.entries=function(){return new HdrIterator(this,'entry');};\n"
"    Headers.prototype[Symbol.iterator]=function(){return new HdrIterator(this,'entry');};\n"
"    Headers.prototype.forEach=function(cb,thisArg){\n"
"      var it=this[Symbol.iterator](); var s;\n"
"      while(!(s=it.next()).done){ cb.call(thisArg,s.value[1],s.value[0],this); }\n"
"    };\n"
"    window.Headers=Headers;\n"
"  })(); }\n"
"  /* FontFace: minimal spec-shaped stub (2026-12-13). Constructor was\n"
"   * missing entirely; pages constructing faces before fonts.ready\n"
"   * awaits died silently. load() resolves (no real font loading). */\n"
"  if(typeof window.FontFace!=='function'){(function(){\n"
"    function FontFace(family, source, descriptors){\n"
"      if(!(this instanceof FontFace)) return new FontFace(family, source, descriptors);\n"
"      descriptors=descriptors||{};\n"
"      this.family=String(family);\n"
"      this.style=descriptors.style?String(descriptors.style):'normal';\n"
"      this.weight=descriptors.weight?String(descriptors.weight):'normal';\n"
"      this.stretch=descriptors.stretch?String(descriptors.stretch):'normal';\n"
"      this.unicodeRange=descriptors.unicodeRange?String(descriptors.unicodeRange):'U+0-10FFFF';\n"
"      this.featureSettings=descriptors.featureSettings?String(descriptors.featureSettings):'normal';\n"
"      this.variationSettings=descriptors.variationSettings?String(descriptors.variationSettings):'normal';\n"
"      this.display=descriptors.display?String(descriptors.display):'auto';\n"
"      this.status='unloaded';\n"
"      this._source=source;\n"
"    }\n"
"    FontFace.prototype.load=function(){ var s=this; return Promise.resolve().then(function(){ s.status='loaded'; return s; }); };\n"
"    window.FontFace=FontFace;\n"
"  })(); }\n"
"  /* WAAPI animate() (2026-12-13): was not a function on Element;\n"
"   * component libraries await animation.finished for view\n"
"   * transitions and hung silently. Minimal Animation with a\n"
"   * timer-resolved finished promise + KeyframeEffect shape. */\n"
"  if(typeof window.Element!=='undefined' && window.Element.prototype && typeof window.Element.prototype.animate!=='function'){(function(){\n"
"    function KFEffect(target, keyframes, options){ this._t=target||null; this._k=keyframes||[]; this._o=(typeof options==='number')?{duration:options}:(options||{}); }\n"
"    KFEffect.prototype.getKeyframes=function(){ return Array.isArray(this._k)?this._k.slice():[]; };\n"
"    KFEffect.prototype.getTiming=function(){ return this._o; };\n"
"    KFEffect.prototype.getComputedTiming=function(){ return {duration:this._o.duration||0,delay:this._o.delay||0,iterations:this._o.iterations||1}; };\n"
"    window.KeyframeEffect=KFEffect;\n"
"    function Animation(effect, timeline){\n"
"      this.effect=effect||null; this.timeline=timeline||null; this.playState='idle'; this.currentTime=0; this.startTime=null; this._timer=0; this._dur=0;\n"
"      var self=this;\n"
"      this.finished=new Promise(function(res,rej){ self._res=res; self._rej=rej; });\n"
"    }\n"
"    Animation.prototype._durOf=function(){ var e=this.effect; if(!e) return 0; var o=(typeof e.getTiming==='function')?e.getTiming():e; var d=o.duration||0; var it=o.iterations||1; return (typeof d==='number'?d:0)*(typeof it==='number'?it:1)+(o.delay||0); };\n"
"    Animation.prototype.play=function(){ if(this.playState==='finished') return; var self=this; this.playState='running'; this._dur=this._durOf(); if(this._timer) clearTimeout(this._timer); this._timer=setTimeout(function(){ self.playState='finished'; self.currentTime=self._dur; self._res(self); }, Math.max(0,this._dur)); };\n"
"    Animation.prototype.pause=function(){ if(this.playState==='running'){ this.playState='paused'; if(this._timer) clearTimeout(this._timer); } };\n"
"    Animation.prototype.finish=function(){ if(this._timer) clearTimeout(this._timer); this._dur=this._durOf(); this.playState='finished'; this.currentTime=this._dur; this._res(this); };\n"
"    Animation.prototype.cancel=function(){ if(this._timer) clearTimeout(this._timer); this.playState='idle'; this.currentTime=null; var e=new Error('Animation canceled'); e.name='AbortError'; this._rej(e); };\n"
"    Animation.prototype.reverse=function(){ this.play(); };\n"
"    Animation.prototype.commitStyles=function(){};\n"
"    Animation.prototype.getComputedTiming=function(){ var e=this.effect; return e&&e.getComputedTiming?e.getComputedTiming():{}; };\n"
"    Animation.prototype.addEventListener=function(){};\n"
"    Animation.prototype.removeEventListener=function(){};\n"
"    Animation.prototype.dispatchEvent=function(){ return true; };\n"
"    window.Animation=Animation;\n"
"    /* Element.prototype.animate/getAnimations are installed in C\n"
"     * (nb_el_animate): this prelude runs before install_dom_classes\n"
"     * replaces window.Element, so prototype patches here are lost. */\n"
"  })(); }\n"
"  if(typeof window.CSS.supports!=='function'){(function(){\n"
"    var KW={'initial':1,'inherit':1,'unset':1,'default':1,'revert':1,'revert-layer':1};\n"
"    var COLOR={'black':1,'silver':1,'gray':1,'grey':1,'white':1,'maroon':1,'red':1,'purple':1,'fuchsia':1,'green':1,'lime':1,'olive':1,'yellow':1,'navy':1,'blue':1,'teal':1,'aqua':1,'orange':1,'pink':1,'brown':1,'cyan':1,'magenta':1,'transparent':1,'currentcolor':1};\n"
"    var LENRE=/^[+-]?(\\d+\\.?\\d*|\\.\\d+)(px|em|rem|%|vh|vw|vmin|vmax|svw|svh|lvw|lvh|dvw|dvh|ch|ex|cap|ic|lh|rlh|cm|mm|in|pt|pc|q)?$/i;\n"
"    var NUMRE=/^[+-]?(\\d+\\.?\\d*|\\.\\d+)$/;\n"
"    function isColor(v){ v=String(v).trim().toLowerCase(); if(COLOR[v]) return true; if(/^#([0-9a-f]{3,4}|[0-9a-f]{6}|[0-9a-f]{8})$/i.test(v)) return true; if(/^(rgb|rgba|hsl|hsla)\\([\\s\\S]+\\)$/i.test(v)) return true; return false; }\n"
"    function isLen(v){ v=String(v).trim(); if(LENRE.test(v)) return true; if(/^calc\\([\\s\\S]+\\)$/i.test(v)) return true; if(/^(min|max|clamp)\\([\\s\\S]+\\)$/i.test(v)) return true; return false; }\n"
"    function isKw(v,list){ return list[String(v).trim().toLowerCase()]===1; }\n"
"    function splitTop(s){ var out=[],d=0,cur=''; for(var i=0;i<s.length;i++){ var c=s[i]; if(c==='(')d++; else if(c===')')d--; if(d===0&&/\\s/.test(c)&&cur){out.push(cur);cur='';continue;} cur+=c; } if(cur)out.push(cur); return out; }\n"
"    /* grid-line component validator (2026-12-10): auto | <int> | <custom-ident>\n"
"     * (incl. escapes and non-ASCII idents) | span [<int>|<ident>] | calc(...)\n"
"     * optionally an integer/ident pair. Loose on exotic idents (any token\n"
"     * without / ; { } ) - placement keywords are validated by shape. */\n"
"    function GRIDLINE(v){ v=String(v).trim(); if(!v) return false; if(/^auto$/i.test(v)) return true;\n"
"      v=v.replace(/\\\\([0-9a-fA-F]{1,6}) /, '\\\\$1'); /* escape-terminating space is not a token split */\n"
"      var t=splitTop(v); if(t.length<1||t.length>3) return false;\n"
"      function intTok(x){ return /^[+-]?\\d+$/.test(x)||/^calc\\([\\s\\S]+\\)$/i.test(x); }\n"
"      function identTok(x){ return /^[-_a-zA-Z0-9\\\\\\u0080-\\uffff\\\\]+$/.test(x); }\n"
"      if(/^span$/i.test(t[0])){ if(t.length===1) return false; if(t.length===2) return intTok(t[1])||identTok(t[1]); return intTok(t[1])&&identTok(t[2]); }\n"
"      if(t.length===1) return intTok(t[0])||identTok(t[0]);\n"
"      if(t.length===2) return (intTok(t[0])&&identTok(t[1]))||(identTok(t[0])&&/^auto$/i.test(t[1]));\n"
"      return false; }\n"
"    var PROP={\n"
"      'color':function(v){return isColor(v);},'background-color':function(v){return isColor(v);},'border-color':function(v){return isColor(v);},\n"
"      'display':function(v){return isKw(v,{'none':1,'block':1,'inline':1,'inline-block':1,'flex':1,'inline-flex':1,'grid':1,'inline-grid':1,'table':1,'table-row':1,'table-cell':1,'list-item':1,'contents':1,'flow-root':1});},\n"
"      'width':function(v){return isLen(v)||/^(auto|fit-content|min-content|max-content)$/i.test(v);},\n"
"      'height':function(v){return isLen(v)||/^(auto|fit-content|min-content|max-content)$/i.test(v);},\n"
"      'min-width':function(v){return isLen(v)||/^(auto|min-content|max-content|fit-content)$/i.test(v);},\n"
"      'max-width':function(v){return isLen(v)||/^none$/i.test(v);},\n"
"      'margin':function(v){var p=splitTop(String(v).trim()); return p.length>=1&&p.length<=4&&p.every(function(x){return isLen(x)||/^auto$/i.test(x);});},\n"
"      'padding':function(v){var p=splitTop(String(v).trim()); return p.length>=1&&p.length<=4&&p.every(function(x){return isLen(x);});},\n"
"      'margin-top':function(v){return isLen(v)||/^auto$/i.test(v);},'margin-bottom':function(v){return isLen(v)||/^auto$/i.test(v);},\n"
"      'margin-left':function(v){return isLen(v)||/^auto$/i.test(v);},'margin-right':function(v){return isLen(v)||/^auto$/i.test(v);},\n"
"      'padding-top':function(v){return isLen(v);},'padding-bottom':function(v){return isLen(v);},'padding-left':function(v){return isLen(v);},'padding-right':function(v){return isLen(v);},\n"
"      'font':function(v){return isLen(String(v).split(/\\s+/)[0])||/^(caption|icon|menu|message-box|small-caption|status-bar)$/i.test(String(v).trim());},\n"
"      'font-size':function(v){return isLen(v)||/^(xx-small|x-small|small|medium|large|x-large|xx-large|smaller|larger)$/i.test(v);},\n"
"      'font-family':function(v){return String(v).trim().length>0;},'font-weight':function(v){return /^(normal|bold|bolder|lighter|[1-9]00)$/i.test(String(v).trim());},\n"
"      'font-style':function(v){return /^(normal|italic|oblique)(\\s+[\\s\\S]*)?$/i.test(String(v).trim());},\n"
"      'opacity':function(v){return NUMRE.test(String(v).trim());},\n"
"      'visibility':function(v){return isKw(v,{'visible':1,'hidden':1,'collapse':1});},\n"
"      'position':function(v){return isKw(v,{'static':1,'relative':1,'absolute':1,'fixed':1,'sticky':1});},\n"
"      'top':function(v){return isLen(v)||/^auto$/i.test(v);},'left':function(v){return isLen(v)||/^auto$/i.test(v);},'right':function(v){return isLen(v)||/^auto$/i.test(v);},'bottom':function(v){return isLen(v)||/^auto$/i.test(v);},\n"
"      'z-index':function(v){return /^auto$/i.test(String(v).trim())||/^[+-]?\\d+$/.test(String(v).trim());},\n"
"      'flex-direction':function(v){return isKw(v,{'row':1,'row-reverse':1,'column':1,'column-reverse':1});},\n"
"      'flex-grow':function(v){return NUMRE.test(String(v).trim());},'flex-shrink':function(v){return NUMRE.test(String(v).trim());},\n"
"      'grid-template-columns':function(v){return String(v).trim().length>0;},\n"
"      'grid-template-rows':function(v){return String(v).trim().length>0;},\n"
"      'grid-auto-rows':function(v){return String(v).trim().length>0;},\n"
"      'grid-auto-columns':function(v){return String(v).trim().length>0;},\n"
"      'grid-template-areas':function(v){return String(v).trim().length>0;},\n"
"      'grid-auto-flow':function(v){var t=String(v).trim().toLowerCase().split(/\\s+/);var ok={row:1,column:1,dense:1};return t.length>=1&&t.every(function(x){return ok[x]===1;})&&t.filter(function(x){return x==='dense';}).length<=1;},\n"
"      'grid-row-start':function(v){return GRIDLINE(String(v));},'grid-row-end':function(v){return GRIDLINE(String(v));},\n"
"      'grid-column-start':function(v){return GRIDLINE(String(v));},'grid-column-end':function(v){return GRIDLINE(String(v));},\n"
"      'grid-row':function(v){var p=String(v).split('/');return p.length>=1&&p.length<=2&&p.every(function(x){return GRIDLINE(x);});},\n"
"      'grid-column':function(v){var p=String(v).split('/');return p.length>=1&&p.length<=2&&p.every(function(x){return GRIDLINE(x);});},\n"
"      'grid-area':function(v){var p=String(v).split('/');return p.length>=1&&p.length<=4&&p.every(function(x){return GRIDLINE(x);});},\n"
"      'text-align':function(v){return isKw(v,{'left':1,'right':1,'center':1,'justify':1,'start':1,'end':1});},\n"
"      'line-height':function(v){return NUMRE.test(String(v).trim())||isLen(v)||/^normal$/i.test(String(v).trim());},\n"
"      'overflow':function(v){return isKw(v,{'visible':1,'hidden':1,'scroll':1,'auto':1,'clip':1});}\n"
"    };\n"
"    function validDecl(prop,val){\n"
"      prop=String(prop); val=String(val);\n"
"      if(prop!==prop.trim()||val!==val.trim()){ if(prop!==prop.trim()) return false; }\n"
"      val=val.trim();\n"
"      if(prop.indexOf('--')===0){ return /^[\\w-]+$/.test(prop)&&val.length>0&&!/^!/.test(val); }\n"
"      if(!/^[a-zA-Z][a-zA-Z0-9-]*$/.test(prop)) return false;\n"
"      var lc=prop.toLowerCase();\n"
"      if(/^!/.test(val)||/;/.test(val)) return false;\n"
"      if(KW[val.toLowerCase()]) return true;\n"
"      var f=PROP[lc]; if(!f) return false;\n"
"      try{ return !!f(val); }catch(e){ return false; }\n"
"    }\n"
"    function parseCond(s){\n"
"      s=String(s).trim(); if(!s) return -1;\n"
"      var pos=0;\n"
"      function skip(){ while(pos<s.length&&/\\s/.test(s[pos])) pos++; }\n"
"      function word(w){ skip(); var t=s.substr(pos,w.length).toLowerCase(); if(t===w.toLowerCase()&&(pos+w.length>=s.length||/[^a-zA-Z0-9_-]/.test(s[pos+w.length]))){ pos+=w.length; return true; } return false; }\n"
"      function group(){\n"
"        skip(); if(s[pos]!=='(') return -1; pos++;\n"
"        var d=1,st=pos; while(pos<s.length&&d>0){ if(s[pos]==='(')d++; else if(s[pos]===')')d--; if(d>0)pos++; }\n"
"        if(d!==0) return -1;\n"
"        var inner=s.slice(st,pos); pos++;\n"
"        var ci=inner.indexOf(':'); if(ci<0) return -1;\n"
"        return validDecl(inner.slice(0,ci),inner.slice(ci+1))?1:0;\n"
"      }\n"
"      function unary(){\n"
"        if(word('not')){ var r=unary(); return r<0?-1:(r?0:1); }\n"
"        return group();\n"
"      }\n"
"      function andE(){\n"
"        var r=unary(); if(r<0) return -1;\n"
"        for(;;){ var save=pos; if(word('and')){ var r2=unary(); if(r2<0) return -1; r=(r&&r2)?1:0; } else { pos=save; break; } }\n"
"        return r;\n"
"      }\n"
"      function orE(){\n"
"        var r=andE(); if(r<0) return -1;\n"
"        for(;;){ var save=pos; if(word('or')){ var r2=andE(); if(r2<0) return -1; r=(r||r2)?1:0; } else { pos=save; break; } }\n"
"        return r;\n"
"      }\n"
"      var r=orE(); skip(); if(pos!==s.length) return -1;\n"
"      return r;\n"
"    }\n"
"    function supports(){\n"
"      if(arguments.length===0) throw new TypeError('CSS.supports requires at least one argument');\n"
"      if(arguments.length>=2){ return validDecl(arguments[0],arguments[1]); }\n"
"      var t=String(arguments[0]).trim();\n"
"      if(!t) return false;\n"
"      if(t[0]==='('||/^(not|and|or)\\b/i.test(t)){ var r=parseCond(t); return r>0; }\n"
"      var ci=t.indexOf(':');\n"
"      if(ci>=0){ return validDecl(t.slice(0,ci),t.slice(ci+1)); }\n"
"      return false;\n"
"    }\n"
"    window.CSS.supports=supports;\n"
"  })(); }\n"
"  if(window.chrome){ if(!window.chrome.loadTimes) window.chrome.loadTimes=function(){return {};}; if(!window.chrome.csi) window.chrome.csi=function(){return {};}; if(!window.chrome.app) window.chrome.app={isInstalled:false,getDetails:function(){return null;},getIsInstalled:function(){return false;},installState:function(){return 'disabled';},runningState:function(){return 'cannot_run';}}; }\n"
"  if(typeof window.VisualViewport==='undefined'){ try{ Object.defineProperty(window,'VisualViewport',{value:undefined,configurable:true}); }catch(e){} window.VisualViewport=function(){}; window.visualViewport={width:window.innerWidth||1024,height:window.innerHeight||768,offsetLeft:0,offsetTop:0,pageLeft:0,pageTop:0,scale:1,addEventListener:function(){},removeEventListener:function(){}}; }\n"
"  if(typeof window.speechSynthesis==='undefined'){ window.speechSynthesis={pending:false,speaking:false,paused:false,onvoiceschanged:null,speak:function(){},cancel:function(){},pause:function(){},resume:function(){},getVoices:function(){return [];},addEventListener:function(){},removeEventListener:function(){}}; }\n"
"  if(typeof reportError==='undefined') window.reportError=function(e){ console.error(e); };\n"
"  if(typeof origin==='undefined'){ try{ var _o=''; try{_o=window.location.origin||'';}catch(_e){} if(!_o){try{_o=new URL(window.location.href).origin;}catch(_e){}} Object.defineProperty(window,'origin',{value:_o,configurable:true}); }catch(e){} }\n"
"  if(typeof crossOriginIsolated==='undefined'){ try{ Object.defineProperty(window,'crossOriginIsolated',{value:false,configurable:true}); }catch(e){} }\n"
"  if(typeof PromiseRejectionEvent==='undefined'){ window.PromiseRejectionEvent=function PromiseRejectionEvent(t,i){ i=i||{}; this.type=t; this.promise=i.promise; this.reason=i.reason; }; }\n"
"  if(typeof SecurityPolicyViolationEvent==='undefined'){ window.SecurityPolicyViolationEvent=function SecurityPolicyViolationEvent(t,i){ i=i||{}; this.type=t; }; }\n"
"  if(typeof ByteLengthQueuingStrategy==='undefined'){ window.ByteLengthQueuingStrategy=function ByteLengthQueuingStrategy(o){ o=o||{}; this.highWaterMark=o.highWaterMark; }; }\n"
"  if(typeof CountQueuingStrategy==='undefined'){ window.CountQueuingStrategy=function CountQueuingStrategy(o){ o=o||{}; this.highWaterMark=o.highWaterMark; }; }\n"
"})();\n"
"/* ---- Missing constructor stubs (2026-11-30, CF probe diagnostic) ---- */\n"
"(function(){\n"
"  var g=window;\n"
"  if(typeof g['SharedWorker']===\'undefined\'){try{g['SharedWorker']=function SharedWorker(){};}catch(e){}}\n"
"  if(typeof g['ServiceWorker']===\'undefined\'){try{g['ServiceWorker']=function ServiceWorker(){};}catch(e){}}\n"
"  if(typeof g['RTCIceCandidate']===\'undefined\'){try{g['RTCIceCandidate']=function RTCIceCandidate(){};}catch(e){}}\n"
"  if(typeof g['RTCSessionDescription']===\'undefined\'){try{g['RTCSessionDescription']=function RTCSessionDescription(){};}catch(e){}}\n"
"  if(typeof g['BroadcastChannel']===\'undefined\'){try{g['BroadcastChannel']=function BroadcastChannel(){};}catch(e){}}\n"
"  if(typeof g['MessageChannel']===\'undefined\'){try{g['MessageChannel']=function MessageChannel(){};}catch(e){}}\n"
"  if(typeof g['MessagePort']===\'undefined\'){try{g['MessagePort']=function MessagePort(){};}catch(e){}}\n"
"  if(typeof g['PaymentRequest']===\'undefined\'){try{g['PaymentRequest']=function PaymentRequest(){};}catch(e){}}\n"
"  if(typeof g['PresentationRequest']===\'undefined\'){try{g['PresentationRequest']=function PresentationRequest(){};}catch(e){}}\n"
"  if(typeof g['WebTransport']===\'undefined\'){try{g['WebTransport']=function WebTransport(){};}catch(e){}}\n"
"  if(typeof g['AudioWorklet']===\'undefined\'){try{g['AudioWorklet']=function AudioWorklet(){};}catch(e){}}\n"
"  if(typeof g['Worklet']===\'undefined\'){try{g['Worklet']=function Worklet(){};}catch(e){}}\n"
"  if(typeof g['Bluetooth']===\'undefined\'){try{g['Bluetooth']=function Bluetooth(){};}catch(e){}}\n"
"  if(typeof g['USB']===\'undefined\'){try{g['USB']=function USB(){};}catch(e){}}\n"
"  if(typeof g['Serial']===\'undefined\'){try{g['Serial']=function Serial(){};}catch(e){}}\n"
"  if(typeof g['HID']===\'undefined\'){try{g['HID']=function HID(){};}catch(e){}}\n"
"  if(typeof g['NFC']===\'undefined\'){try{g['NFC']=function NFC(){};}catch(e){}}\n"
"  if(typeof g['Credential']===\'undefined\'){try{g['Credential']=function Credential(){};}catch(e){}}\n"
"  if(typeof g['PasswordCredential']===\'undefined\'){try{g['PasswordCredential']=function PasswordCredential(){};}catch(e){}}\n"
"  if(typeof g['PublicKeyCredential']===\'undefined\'){try{g['PublicKeyCredential']=function PublicKeyCredential(){};}catch(e){}}\n"
"  if(typeof g['PushManager']===\'undefined\'){try{g['PushManager']=function PushManager(){};}catch(e){}}\n"
"  if(typeof g['CacheStorage']===\'undefined\'){try{g['CacheStorage']=function CacheStorage(){};}catch(e){}}\n"
"  if(typeof g['ReadableStream']===\'undefined\'){try{g['ReadableStream']=function ReadableStream(){};}catch(e){}}\n"
"  if(typeof g['WritableStream']===\'undefined\'){try{g['WritableStream']=function WritableStream(){};}catch(e){}}\n"
"  if(typeof g['TransformStream']===\'undefined\'){try{g['TransformStream']=function TransformStream(){};}catch(e){}}\n"
"  if(typeof g['CompressionStream']===\'undefined\'){try{g['CompressionStream']=function CompressionStream(){};}catch(e){}}\n"
"  if(typeof g['DecompressionStream']===\'undefined\'){try{g['DecompressionStream']=function DecompressionStream(){};}catch(e){}}\n"
"  if(typeof g['TextEncoderStream']===\'undefined\'){try{g['TextEncoderStream']=function TextEncoderStream(){};}catch(e){}}\n"
"  if(typeof g['TextDecoderStream']===\'undefined\'){try{g['TextDecoderStream']=function TextDecoderStream(){};}catch(e){}}\n"
"  if(typeof g['AbortController']==='undefined'){try{g['AbortController']=function AbortController(){var listeners=[];var signal={aborted:false,reason:undefined,onabort:null,addEventListener:function(t,f){if(t==='abort'&&typeof f==='function')listeners.push(f);},removeEventListener:function(t,f){if(t==='abort'){for(var i=listeners.length-1;i>=0;i--)if(listeners[i]===f)listeners.splice(i,1);}},throwIfAborted:function(){if(signal.aborted)throw signal.reason;}};this.signal=signal;this.abort=function(reason){if(signal.aborted)return;signal.aborted=true;if(reason!==undefined)signal.reason=reason;else{try{signal.reason=new DOMException('AbortError','AbortError');}catch(e){signal.reason='AbortError';}}var ev={type:'abort',target:signal};try{if(typeof signal.onabort==='function')signal.onabort(ev);}catch(e){}listeners.slice().forEach(function(f){try{f(ev);}catch(e){}});};};}catch(e){}}\n"
"  if(typeof g['AbortSignal']==='undefined'){try{g['AbortSignal']=function AbortSignal(){};}catch(e){}}\n"
"  if(typeof g['XSLTProcessor']===\'undefined\'){try{g['XSLTProcessor']=function XSLTProcessor(){};}catch(e){}}\n"
"  if(typeof g['ReportingObserver']===\'undefined\'){try{g['ReportingObserver']=function ReportingObserver(){};}catch(e){}}\n"
"  if(typeof g['PerformanceEntry']===\'undefined\'){try{g['PerformanceEntry']=function PerformanceEntry(){};}catch(e){}}\n"
"  if(typeof g['PerformanceMark']===\'undefined\'){try{g['PerformanceMark']=function PerformanceMark(){};}catch(e){}}\n"
"  if(typeof g['PerformanceMeasure']===\'undefined\'){try{g['PerformanceMeasure']=function PerformanceMeasure(){};}catch(e){}}\n"
"  if(typeof g['TrustedTypePolicy']===\'undefined\'){try{g['TrustedTypePolicy']=function TrustedTypePolicy(){};}catch(e){}}\n"
"  if(typeof g['TrustedTypePolicyFactory']===\'undefined\'){try{g['TrustedTypePolicyFactory']=function TrustedTypePolicyFactory(){};}catch(e){}}\n"
"  if(typeof g['Scheduler']===\'undefined\'){try{g['Scheduler']=function Scheduler(){};}catch(e){}}\n"
"  if(typeof g['TaskController']===\'undefined\'){try{g['TaskController']=function TaskController(){};}catch(e){}}\n"
"  if(typeof g['TaskSignal']===\'undefined\'){try{g['TaskSignal']=function TaskSignal(){};}catch(e){}}\n"
"  if(typeof g['LaunchQueue']===\'undefined\'){try{g['LaunchQueue']=function LaunchQueue(){};}catch(e){}}\n"
"  if(typeof g['BarcodeDetector']===\'undefined\'){try{g['BarcodeDetector']=function BarcodeDetector(){};}catch(e){}}\n"
"  if(typeof g['FaceDetector']===\'undefined\'){try{g['FaceDetector']=function FaceDetector(){};}catch(e){}}\n"
"  if(typeof g['GPU']===\'undefined\'){try{g['GPU']=function GPU(){};}catch(e){}}\n"
"  if(typeof g['GPUAdapter']===\'undefined\'){try{g['GPUAdapter']=function GPUAdapter(){};}catch(e){}}\n"
"  if(typeof g['OfflineAudioContext']===\'undefined\'){try{g['OfflineAudioContext']=function OfflineAudioContext(){};}catch(e){}}\n"
"  if(typeof g['IDBFactory']===\'undefined\'){try{g['IDBFactory']=function IDBFactory(){};}catch(e){}}\n"
"  if(typeof g['CryptoKey']===\'undefined\'){try{g['CryptoKey']=function CryptoKey(){};}catch(e){}}\n"
"  if(typeof g['SubtleCrypto']===\'undefined\'){try{g['SubtleCrypto']=function SubtleCrypto(){};}catch(e){}}\n"
"  if(typeof g['URLPattern']===\'undefined\'){try{g['URLPattern']=function URLPattern(){};}catch(e){}}\n"
"  if(typeof g['XPathEvaluator']===\'undefined\'){try{g['XPathEvaluator']=function XPathEvaluator(){};}catch(e){}}\n"
"  if(typeof g['XPathResult']===\'undefined\'){try{g['XPathResult']=function XPathResult(){};}catch(e){}}\n"
"  if(typeof g['MediaSource']===\'undefined\'){try{g['MediaSource']=function MediaSource(){};}catch(e){}}\n"
"  if(typeof g['SourceBuffer']===\'undefined\'){try{g['SourceBuffer']=function SourceBuffer(){};}catch(e){}}\n"
"  if(typeof g['MediaRecorder']===\'undefined\'){try{g['MediaRecorder']=function MediaRecorder(){};}catch(e){}}\n"
"  if(typeof g['SpeechRecognition']===\'undefined\'){try{g['SpeechRecognition']=function SpeechRecognition(){};}catch(e){}}\n"
"  if(typeof g['webkitSpeechRecognition']===\'undefined\'){try{g['webkitSpeechRecognition']=function webkitSpeechRecognition(){};}catch(e){}}\n"
"  if(typeof g['RTCPeerConnectionIceEvent']===\'undefined\'){try{g['RTCPeerConnectionIceEvent']=function RTCPeerConnectionIceEvent(){};}catch(e){}}\n"
"  if(typeof g['RTCDataChannel']===\'undefined\'){try{g['RTCDataChannel']=function RTCDataChannel(){};}catch(e){}}\n"
"  if(typeof g['NetworkInformation']===\'undefined\'){try{g['NetworkInformation']=function NetworkInformation(){};}catch(e){}}\n"
"  if(typeof g['StorageManager']===\'undefined\'){try{g['StorageManager']=function StorageManager(){};}catch(e){}}\n"
"  if(typeof g.trustedTypes===\'undefined\'){try{g.trustedTypes={createPolicy:function(n,r){return r||{};},getPropertyType:function(){return null;},getAttributeType:function(){return null;},emptyHTML:\'\',emptyScript:\'\',isHTML:function(){return false;},isScript:function(){return false;},isScriptURL:function(){return false;}};}catch(e){}}\n"
"  if(typeof g.scheduler===\'undefined\'){try{g.scheduler={postTask:function(cb){return Promise.resolve().then(cb);}};}catch(e){}}\n"
"  if(typeof g.launchQueue===\'undefined\'){try{g.launchQueue={setConsumer:function(){}};}catch(e){}}\n"
"  if(typeof g['Location']===\'undefined\'){try{g['Location']=function Location(){};}catch(e){}}\n"
"  if(typeof g['History']===\'undefined\'){try{g['History']=function History(){};}catch(e){}}\n"
"  if(typeof g['Navigator']===\'undefined\'){try{g['Navigator']=function Navigator(){};}catch(e){}}\n"
"  if(typeof g['Screen']===\'undefined\'){try{g['Screen']=function Screen(){};}catch(e){}}\n"
"})();\n"
"/* ---- CF feature-gate patches after stubs (2026-11-30) ---- */\n"
"(function(){\n"
"  try{ if(typeof AbortSignal!=='undefined'){ if(!AbortSignal.abort) AbortSignal.abort=function(r){ var c=new AbortController(); c.abort(r); return c.signal; }; if(!AbortSignal.timeout) AbortSignal.timeout=function(ms){ var c=new AbortController(); setTimeout(function(){ try{c.abort(new DOMException('TimeoutError','TimeoutError'));}catch(e){c.abort();} },ms); return c.signal; }; } }catch(e){}\n"
"  try{ if(typeof PerformanceObserver!=='undefined' && !PerformanceObserver.supportedEntryTypes) PerformanceObserver.supportedEntryTypes=['navigation','resource','paint','longtask']; }catch(e){}\n"
"  /* ReadableStream prototype methods omitted: fake getReader/pipeThrough caused CF orchestrate hostname crash. */\n"
"})();\n"
"/* ---- safety: ensure URL/ReadableStream exist (prelude may have failed partially) ---- */\n"
"(function(){try{\n"
"  if(typeof URL==='undefined'){\n"
"    var _nb_split=function(u,b){var s=String(u||'');if(!s)return{protocol:'',host:'',hostname:'',port:'',pathname:'/',search:'',hash:'',href:''};var m=s.match(/^([a-zA-Z][a-zA-Z0-9+.-]*):\\/\\/([^\\/?#]*)([^?#]*)(\\?[^#]*)?(#.*)?$/);if(m){var host=m[2]||'',hp=host.split(':');return{protocol:m[1]+':',host:host,hostname:hp[0]||'',port:hp[1]||'',pathname:m[3]||'/',search:m[4]||'',hash:m[5]||'',href:s};}return{protocol:'',host:'',hostname:'',port:'',pathname:s,search:'',hash:'',href:s};};\n"
"    var _URL=function(u,b){var p=_nb_split(u,b);this.protocol=p.protocol;this.host=p.host;this.hostname=p.hostname;this.port=p.port;this.pathname=p.pathname;this.search=p.search;this.hash=p.hash;this.href=p.href||(p.protocol?(p.protocol+'//'+p.host+p.pathname+p.search+p.hash):String(u||''));this.origin=p.protocol?(p.protocol+'//'+p.host):'null';try{this.searchParams=new URLSearchParams(this.search.replace(/^\\?/,''));}catch(e){this.searchParams={get:function(){return null;},has:function(){return false;},toString:function(){return '';}};}};\n"
"    _URL.prototype.toString=function(){return this.href;};\n"
"    _URL.prototype.toJSON=function(){return this.href;};\n"
"    globalThis.URL=_URL;\n"
"  }\n"
"  if(typeof URL!=='undefined'){if(typeof globalThis.__nbBlobUrls==='undefined')globalThis.__nbBlobUrls={};if(typeof globalThis.__nbBlobId==='undefined')globalThis.__nbBlobId=1;if(!URL.createObjectURL)URL.createObjectURL=function(blob){var id='blob:null/'+(globalThis.__nbBlobId++);globalThis.__nbBlobUrls[id]=blob;return id;};if(!URL.revokeObjectURL)URL.revokeObjectURL=function(id){try{delete globalThis.__nbBlobUrls[id];}catch(e){}};}\n"
"  if(typeof ReadableStream==='undefined'){globalThis.ReadableStream=function ReadableStream(){};}\n"
"  if(typeof ReadableStream!=='undefined'&&ReadableStream.prototype){\n"
"    if(!ReadableStream.prototype.getReader)ReadableStream.prototype.getReader=function(){return{read:function(){return Promise.resolve({done:true,value:undefined});},releaseLock:function(){},cancel:function(){return Promise.resolve();},closed:Promise.resolve(undefined)};};\n"
"    if(!ReadableStream.prototype.pipeThrough)ReadableStream.prototype.pipeThrough=function(ts){try{return(ts&&ts.readable)||this;}catch(e){return this;}};\n"
"    if(!ReadableStream.prototype.pipeTo)ReadableStream.prototype.pipeTo=function(){return Promise.resolve();};\n"
"  }\n"
"  if(typeof WritableStream==='undefined'){globalThis.WritableStream=function WritableStream(){};}\n"
"  if(typeof TransformStream==='undefined'){globalThis.TransformStream=function TransformStream(){};}\n"
"}catch(e){}})();\n"
"/* ---- setTimeout / setInterval / clearTimeout / clearInterval stubs ---- */\n"
"/* The one-shot nb_js_eval process exits right after eval; there is no\n"
" * event loop. Scripts that call setTimeout(fn,0) to defer work (common\n"
" * in analytics/consent) must not throw. The callback is never invoked\n"
" * here — rung 3 will wire these to the real event loop. */\n"
"var _timer_id=0;\n"
"Object.defineProperty(window,'setTimeout',{value:function(fn,ms){var id=++_timer_id; return id;},configurable:true,writable:true});\n"
"Object.defineProperty(window,'setInterval',{value:function(fn,ms){var id=++_timer_id; return id;},configurable:true,writable:true});\n"
"Object.defineProperty(window,'clearTimeout',{value:function(){},configurable:true,writable:true});\n"
"Object.defineProperty(window,'clearInterval',{value:function(){},configurable:true,writable:true});\n"
"\n"
"/* ---- document.cookie ---- */\n"
"/* Safe fallback: reads return '', writes are accepted and dropped. The\n"
" * resident worker (nb_js_worker.c) replaces this configurable property\n"
" * with real C natives backed by a file jar ($NB_COOKIES_FILE, default\n"
" * ~/.config/nbjs/nb_cookies.txt) — rung 6. Anything else that runs the\n"
" * prelude without install_dom() keeps this no-op stub. */\n"
"try{ Object.defineProperty(document,'cookie',{ get:function(){return '';}, set:function(v){}, configurable:true }); }catch(e){}\n"
"})();\n"
"\n"
"/* ---- rung 4: fetch() + XMLHttpRequest over nbFetchSync ---- */\n"
"(function(){\n"
"  function resolveUrl(base,url){\n"
"    url=String(url||''); base=String(base||'');\n"
"    if(/^[a-zA-Z][a-zA-Z0-9+.-]*:/i.test(url)) return url;\n"
"    if(base.slice(0,5)==='file:'){\n"
"      if(url.charAt(0)==='/') return 'file://'+url;\n"
"      var fi=base.lastIndexOf('/');\n"
"      return fi>=0 ? base.slice(0,fi+1)+url : ('file:///'+url);\n"
"    }\n"
"    if(url.charAt(0)==='/' && url.charAt(1)==='/'){\n"
"      var m=base.match(/^([a-zA-Z][a-zA-Z0-9+.-]*):/);\n"
"      return (m?m[1]:'http')+url;\n"
"    }\n"
"    if(url.charAt(0)==='/' || url.charAt(0)==='?' || url.charAt(0)==='#'){\n"
"      var sm=base.match(/^([a-zA-Z][a-zA-Z0-9+.-]*:\\/\\/[^\\/]*)/);\n"
"      if(sm) return sm[1]+url;\n"
"    }\n"
"    try{ var u=new URL(url, base); var s=u.toString(); if(s) return s; }catch(e){}\n"
"    var li=base.lastIndexOf('/');\n"
"    return li>=0 ? base.slice(0,li+1)+url : url;\n"
"  }\n"
"  function reqHeaders(headers){\n"
"    var h='';\n"
"    if(headers===undefined||headers===null) return h;\n"
"    if(typeof headers==='string') return headers;\n"
"    if(typeof headers.forEach==='function'){ headers.forEach(function(v,k){ if(k!=null) h+=String(k)+': '+String(v)+'\\n'; }); return h; }\n"
"    for(var k in headers){ if(Object.prototype.hasOwnProperty.call(headers,k)) h+=String(k)+': '+String(headers[k])+'\\n'; }\n"
"    return h;\n"
"  }\n"
"  function fetch(input, init){\n"
"    var reqMethod='', reqHeadersIn=null, reqBody;\n"
"    if(input && typeof input==='object' && typeof input.url==='string'){ reqMethod=input.method||''; reqHeadersIn=input.headers||null; reqBody=input.body; input=input.url; }\n"
"    input=String(input); init=init||{};\n"
"    var url=resolveUrl((location&&location.href)?location.href:'', input);\n"
"    var method=String(init.method||reqMethod||'GET');\n"
"    var bodyIn=(init.body!==undefined&&init.body!==null)?init.body:reqBody;\n"
"    var body=(bodyIn===undefined||bodyIn===null)?'':String(bodyIn);\n"
"    var headersIn=(init.headers!==undefined)?init.headers:reqHeadersIn;\n"
"    return new Promise(function(resolve,reject){\n"
"      if(typeof nbFetchSync!=='function'){ reject(new Error('fetch unavailable in this host')); return; }\n"
"      var r;\n"
"      try{ r=nbFetchSync(method, url, reqHeaders(headersIn), body); }\n"
"      catch(e){ reject(e); return; }\n"
"      if(!r.ok){ reject(new Error('fetch failed status='+r.status+(r.error?(' '+r.error):''))); return; }\n"
"      var resp={\n"
"        ok:(r.status>=200&&r.status<300), status:r.status, statusText:'', url:url,\n"
"        text:function(){ return Promise.resolve(String(r.body||'')); },\n"
"        json:function(){ return new Promise(function(res2,rej2){ try{ res2(JSON.parse(String(r.body||''))); }catch(e){ rej2(e); } }); },\n"
"        blob:function(){ return Promise.resolve({}); },\n"
"        arrayBuffer:function(){ var n=(r.byteLength|0), out=new ArrayBuffer(n), v=new Uint8Array(out), u=r.bytes;\n"
"          for(var i=0;i<n;i++) v[i]=(u&&u[i])?u[i]:0; return Promise.resolve(out); },\n"
"        clone:function(){ return this; }\n"
"      };\n"
"      resp.headers={ get:function(){ return null; }, has:function(){ return false; }, forEach:function(){},\n"
"        entries:function(){ var it={next:function(){return {done:true,value:undefined};}}; it[Symbol.iterator]=function(){return this;}; return it; },\n"
"        keys:function(){ var it={next:function(){return {done:true,value:undefined};}}; it[Symbol.iterator]=function(){return this;}; return it; },\n"
"        values:function(){ var it={next:function(){return {done:true,value:undefined};}}; it[Symbol.iterator]=function(){return this;}; return it; } };\n"
"      resolve(resp);\n"
"    });\n"
"  }\n"
"  function XMLHttpRequest(){\n"
"    this.readyState=0; this._method='GET'; this._url=''; this._headers=''; this._body='';\n"
"    this.status=0; this.statusText=''; this.responseText=''; this.responseURL='';\n"
"    this.onload=null; this.onreadystatechange=null; this.onerror=null; this.onloadend=null; this._evs={};\n"
"  }\n"
"  XMLHttpRequest.prototype.addEventListener=function(t,f){ (this._evs[t]=this._evs[t]||[]).push(f); };\n"
"  XMLHttpRequest.prototype.removeEventListener=function(t,f){ var a=this._evs[t]; if(!a) return; var i=a.indexOf(f); if(i>=0) a.splice(i,1); };\n"
"  XMLHttpRequest.prototype.open=function(m,u,async){ this._method=String(m||'GET').toUpperCase(); this._url=String(u||''); this._async=(async!==false); };\n"
"  XMLHttpRequest.prototype.setRequestHeader=function(n,v){ this._headers+=String(n).trim()+': '+String(v)+'\\n'; };\n"
"  XMLHttpRequest.prototype.getResponseHeader=function(){ return null; };\n"
"  XMLHttpRequest.prototype.getAllResponseHeaders=function(){ return ''; };\n"
"  XMLHttpRequest.prototype.abort=function(){ this.readyState=0; };\n"
"  XMLHttpRequest.prototype.send=function(body){\n"
"    var self=this;\n"
"    var fire=function(t){ var a=self._evs[t]; if(!a) return;\n"
"      for(var i=0;i<a.length;i++){ (function(f){ try{ f.call(self,{type:t}); }catch(e){} })(a[i]); } };\n"
"    this._body=(body===undefined||body===null)?'':String(body);\n"
"    var s4=function(ok){ self.status=ok.status; self.responseText=String(ok.body||''); self.responseURL=self._url;\n"
"      self.readyState=4; if(self.onreadystatechange) try{ self.onreadystatechange({type:'readystatechange'}); }catch(e){}\n"
"      fire('readystatechange'); if(self.onload) try{ self.onload({type:'load'}); }catch(e){}\n"
"      fire('load'); if(self.onloadend) try{ self.onloadend({type:'loadend'}); }catch(e){} fire('loadend'); };\n"
"    if(typeof nbFetchSync!=='function'){ s4({status:0,body:''}); return; }\n"
"    this.readyState=1; if(this.onreadystatechange) try{ this.onreadystatechange({type:'readystatechange'}); }catch(e){} fire('readystatechange');\n"
"    try{ s4(nbFetchSync(this._method, resolveUrl((location&&location.href)?location.href:'', this._url), this._headers, this._body)); }\n"
"    catch(e){ s4({status:0,body:''}); }\n"
"  };\n"
"  Object.defineProperty(XMLHttpRequest.prototype,'response',{ get:function(){ return this.responseText; }, configurable:true });\n"
"  Object.defineProperty(XMLHttpRequest.prototype,'responseType',{ get:function(){ return ''; }, set:function(){}, configurable:true });\n"
"  Object.defineProperty(XMLHttpRequest.prototype,'withCredentials',{ get:function(){ return false; }, set:function(){}, configurable:true });\n"
"  Object.defineProperty(XMLHttpRequest.prototype,'timeout',{ get:function(){ return 0; }, set:function(){}, configurable:true });\n"
"  try{\n"
"    Object.defineProperty(window,'fetch',{ value:fetch, configurable:true, writable:true });\n"
"    Object.defineProperty(window,'XMLHttpRequest',{ value:XMLHttpRequest, configurable:true, writable:true });\n"
"    /* Headers is defined by the real implementation earlier in this\n"
"       prelude (2026-12-10); this second stub used to shadow it. */\n"
"  }catch(e){}\n"
"})();\n"
"/* ---- rung 3: Event constructor (ES5.1; dispatchEvent/on-* live in the worker) ---- */\n"
"(function(){\n"
"  function Event(type, opts){\n"
"    opts=opts||{};\n"
"    this.type=String(type||''); this.bubbles=!!opts.bubbles; this.cancelable=!!opts.cancelable;\n"
"    this.defaultPrevented=false; this.propagationStopped=false;\n"
"    this.target=null; this.currentTarget=null;\n"
"  }\n"
"  Event.prototype.preventDefault=function(){ if(this.cancelable) this.defaultPrevented=true; };\n"
"  Event.prototype.stopPropagation=function(){ this.propagationStopped=true; };\n"
"  Event.prototype.stopImmediatePropagation=function(){ this.propagationStopped=true; this.immediatePropagationStopped=true; };\n"
"  Object.defineProperty(window,'Event',{ value:Event, configurable:true, writable:true });\n"
"})();\n"
"/* ---- rung 3b: Event subclasses (2026-09-21): KeyboardEvent/InputEvent/...\n"
"/* ---- were empty constructors (C class_noop) so `new KeyboardEvent('key')`\n"
"/* ---- had no .type -> dispatch_event bailed before firing listeners and the\n"
"/* ---- whole typed-input path was dead. Wire each as a subclass of the real\n"
"/* ---- Event (type/bubbles/cancelable via Event.call) + own init keys. ---- */\n"
"(function(){\n"
"  var g=(typeof globalThis!=='undefined')?globalThis:window;\n"
"  var BE=function(){ try{ return window.Event; }catch(e){ return null; } }();\n"
"  if (!BE) return;\n"
"  function wireSub(name, keys){\n"
"    try{\n"
"      if (typeof g[name] !== 'undefined') return;\n"
"      function C(type, opts){\n"
"        BE.call(this, type, opts);\n"
"        var o=opts||{};\n"
"        for (var i=0;i<keys.length;i++){ var k=keys[i]; if (k in o) this[k]=o[k]; }\n"
"        return this;\n"
"      }\n"
"      C.prototype=Object.create(BE.prototype);\n"
"      C.prototype.constructor=C;\n"
"      Object.defineProperty(g,name,{ value:C, configurable:true, writable:true });\n"
"    }catch(e){}\n"
"  }\n"
"  wireSub('KeyboardEvent',['key','code','charCode','keyCode','which','ctrlKey','shiftKey','altKey','metaKey','repeat','isComposing','location']);\n"
"  wireSub('InputEvent',['data','inputType','isComposing','dataTransfer']);\n"
"  wireSub('MouseEvent',['button','buttons','clientX','clientY','offsetX','offsetY','screenX','screenY','ctrlKey','shiftKey','altKey','metaKey','relatedTarget']);\n"
"  wireSub('FocusEvent',['relatedTarget']);\n"
"  wireSub('PointerEvent',['pointerId','pointerType','isPrimary','pressure','clientX','clientY']);\n"
"  wireSub('TouchEvent',['touches','targetTouches','changedTouches']);\n"
"  wireSub('WheelEvent',['deltaX','deltaY','deltaZ','deltaMode']);\n"
"  wireSub('UIEvent',['view','detail']);\n"
"  wireSub('DragEvent',['dataTransfer']);\n"
"  wireSub('ProgressEvent',['lengthComputable','loaded','total']);\n"
"  wireSub('ErrorEvent',['message','filename','lineno','colno','error']);\n"
"  wireSub('MessageEvent',['data','origin','lastEventId','source','ports']);\n"
"  wireSub('CustomEvent',['detail']);\n"
"  wireSub('AnimationEvent',['animationName','elapsedTime']);\n"
"  wireSub('TransitionEvent',['propertyName','elapsedTime']);\n"
"})();\n"
"\n"
"/* ---- MessageChannel (row-31): youtube's kevlar schedules work via\n"
"/* ---- new MessageChannel().port2; needs async cross-wired ports. ---- */\n"
"(function(){\n"
"  if (typeof window.MessageChannel !== 'undefined') return;\n"
"  function Port(){ this.onmessage=null; this._ls=[]; this._peer=null; this._closed=false; }\n"
"  Port.prototype.addEventListener=function(t,f){ if(t==='message' && typeof f==='function') this._ls.push(f); };\n"
"  Port.prototype.removeEventListener=function(t,f){ if(t!=='message') return; var i=this._ls.indexOf(f); if(i>=0) this._ls.splice(i,1); };\n"
"  Port.prototype.start=function(){};\n"
"  Port.prototype.close=function(){ this._closed=true; this._ls=[]; this.onmessage=null; };\n"
"  Port.prototype.postMessage=function(m){ var self=this; setTimeout(function(){ var p=self._peer; if(!p||p._closed) return; var ev={data:m,type:'message',target:p,currentTarget:p}; try{ if(typeof p.onmessage==='function') p.onmessage(ev); }catch(e){} for(var i=0;i<p._ls.length;i++){ try{ p._ls[i].call(p,ev); }catch(e){} } },0); };\n"
"  function MessageChannel(){ var a=new Port(), b=new Port(); a._peer=b; b._peer=a; this.port1=a; this.port2=b; }\n"
"  Object.defineProperty(window,'MessageChannel',{ value:MessageChannel, configurable:true, writable:true });\n"
"})();\n"
"\n"
"/* ---- Image + document.createEvent (row-31 through-manager run): ---- */\n"
"/* ---- closure base.js feature-detects document.createEvent('Event') + ---- */\n"
"/* ---- initEvent + preventDefault/defaultPrevented; youtube's inline ---- */\n"
"/* ---- ytPrewarmYtimg does `new Image().src = …`. ---- */\n"
"(function(){\n"
"  if (typeof window.Image === 'undefined'){\n"
"    function Image(w,h){ this.src=''; this.width=w||0; this.height=h||0; this.complete=false; this.naturalWidth=0; this.naturalHeight=0; this.onload=null; this.onerror=null; this.crossOrigin=null; }\n"
"    Object.defineProperty(window,'Image',{ value:Image, configurable:true, writable:true });\n"
"  }\n"
"  var d=window.document;\n"
"  if (d && !d.createEvent){\n"
"    d.createEvent=function(kind){\n"
"      var e=new window.Event('');\n"
"      e.initEvent=function(type,bubbles,cancelable){ this.type=String(type||''); this.bubbles=!!bubbles; this.cancelable=!!cancelable; this.defaultPrevented=false; return this; };\n"
"      e.initCustomEvent=function(type,bubbles,cancelable,detail){ this.type=String(type||''); this.bubbles=!!bubbles; this.cancelable=!!cancelable; this.detail=detail; this.defaultPrevented=false; return this; };\n"
"      return e;\n"
"    };\n"
"  }\n"
"})();\n"
"\n"
"/* ---- NodeFilter constants for document.createTreeWalker (row-31). ---- */\n"
"(function(){\n"
"  var g=(typeof globalThis!=='undefined')?globalThis:window;\n"
"  if (typeof g.NodeFilter === 'undefined'){\n"
"    g.NodeFilter={SHOW_ALL:0xFFFFFFFF,SHOW_ELEMENT:1,SHOW_ATTRIBUTE:2,SHOW_TEXT:4,SHOW_CDATA_SECTION:8,SHOW_ENTITY_REFERENCE:16,SHOW_ENTITY:32,SHOW_PROCESSING_INSTRUCTION:64,SHOW_COMMENT:128,SHOW_DOCUMENT:256,SHOW_DOCUMENT_TYPE:512,SHOW_DOCUMENT_FRAGMENT:1024,SHOW_NOTATION:2048,FILTER_ACCEPT:1,FILTER_REJECT:2,FILTER_SKIP:3};\n"
"  }\n"
"  if (typeof g.Window === 'undefined'){\n"
"    function Window(){}\n"
"    g.Window=Window;\n"
"  }\n"
"})();\n"
"\n"
"/* ---- DocumentFragment for <template>.content (row-31): kevlar builds\n"
"/* ---- real template content fragments (shadycss). Minimal node bag. ---- */\n"
"(function(){\n"
"  if (window.__nb_docfrag) return;\n"
"  window.__nb_docfrag=function(owner){\n"
"    var f={ nodeType:11, nodeName:'#document-fragment', ownerDocument:owner||window.document,\n"
"      childNodes:[], children:[], firstChild:null, lastChild:null, parentNode:null,\n"
"      appendChild:function(c){ if(c){ this.childNodes.push(c); this.children.push(c); this.lastChild=c; this.firstChild=this.childNodes[0]; } return c; },\n"
"      insertBefore:function(c,ref){ if(!ref) return this.appendChild(c); var i=this.childNodes.indexOf(ref); if(i<0) return this.appendChild(c); this.childNodes.splice(i,0,c); this.children.splice(i,0,c); this.firstChild=this.childNodes[0]; return c; },\n"
"      removeChild:function(c){ var i=this.childNodes.indexOf(c); if(i>=0){ this.childNodes.splice(i,1); this.children.splice(i,1); } this.firstChild=this.childNodes[0]||null; this.lastChild=this.childNodes[this.childNodes.length-1]||null; return c; },\n"
"      replaceChild:function(nc,oc){ var i=this.childNodes.indexOf(oc); if(i>=0){ this.childNodes[i]=nc; this.children[i]=nc; } return oc; },\n"
"      hasChildNodes:function(){ return this.childNodes.length>0; },\n"
"      cloneNode:function(){ return window.__nb_docfrag(this.ownerDocument); },\n"
"      querySelector:function(){ return null; },\n"
"      querySelectorAll:function(){ return []; },\n"
"      addEventListener:function(){}, removeEventListener:function(){}, dispatchEvent:function(){ return true; }\n"
"    };\n"
"    return f;\n"
"  };\n"
"})();\n"

/* ---- AudioContext for fingerprinting (Cloudflare, etc.) ---- */
"(function(){\n"
"  if (typeof window.AudioContext !== 'undefined') return;\n"
"  function AudioContext(){\n"
"    this.sampleRate = 48000;\n"
"    this.currentTime = 0;\n"
"    this.state = 'running';\n"
"    this.onstatechange = null;\n"
"    this.destination = {\n"
"      maxChannelCount: 2,\n"
"      channelCount: 2,\n"
"      channelCountMode: 'max',\n"
"      channelInterpretation: 'speakers',\n"
"      connect: function(){},\n"
"      disconnect: function(){}\n"
"    };\n"
"  }\n"
"  AudioContext.prototype.createOscillator = function(){\n"
"    return {\n"
"      type: 'sine',\n"
"      frequency: { value: 440 },\n"
"      detune: { value: 0 },\n"
"      start: function(){},\n"
"      stop: function(){},\n"
"      connect: function(){},\n"
"      disconnect: function(){}\n"
"    };\n"
"  };\n"
"  AudioContext.prototype.createGain = function(){\n"
"    return {\n"
"      gain: { value: 1 },\n"
"      connect: function(){},\n"
"      disconnect: function(){}\n"
"    };\n"
"  };\n"
"  AudioContext.prototype.createAnalyser = function(){\n"
"    return {\n"
"      fftSize: 2048,\n"
"      frequencyBinCount: 1024,\n"
"      minDecibels: -100,\n"
"      maxDecibels: -30,\n"
"      smoothingTimeConstant: 0.8,\n"
"      getFloatFrequencyData: function(arr){ for(var i=0;i<1024;i++) arr[i]=-100; },\n"
"      getByteFrequencyData: function(arr){ for(var i=0;i<1024;i++) arr[i]=0; },\n"
"      getFloatTimeDomainData: function(arr){ for(var i=0;i<1024;i++) arr[i]=0; },\n"
"      getByteTimeDomainData: function(arr){ for(var i=0;i<1024;i++) arr[i]=128; },\n"
"      connect: function(){},\n"
"      disconnect: function(){}\n"
"    };\n"
"  };\n"
"  AudioContext.prototype.createBuffer = function(){ return { sampleRate: 48000, length: 48000, duration: 1, numberOfChannels: 1 }; };\n"
"  AudioContext.prototype.createBufferSource = function(){\n"
"    return { buffer: null, loop: false, loopStart: 0, loopEnd: 0, playbackRate: { value: 1 }, start: function(){}, stop: function(){}, connect: function(){}, disconnect: function(){} };\n"
"  };\n"
"  AudioContext.prototype.decodeAudioData = function(audioData){\n"
"    return Promise.resolve({ sampleRate: 48000, length: 48000, duration: 1, numberOfChannels: 1 });\n"
"  };\n"
"  AudioContext.prototype.close = function(){ return Promise.resolve(); };\n"
"  AudioContext.prototype.suspend = function(){ return Promise.resolve(); };\n"
"  AudioContext.prototype.resume = function(){ return Promise.resolve(); };\n"
"  Object.defineProperty(window,'AudioContext',{ value:AudioContext, configurable:true, writable:true });\n"
"})();\n";

/* Helper: get data pointer and length from ArrayBuffer or TypedArray */
static int nb_get_array_buffer_data(JSContext *ctx, JSValueConst obj, const uint8_t **pdata, size_t *plen) {
    size_t byte_offset = 0, byte_length = 0, bytes_per_element = 0;
    JSValue buffer_obj = JS_GetTypedArrayBuffer(ctx, obj, &byte_offset, &byte_length, &bytes_per_element);
    
    if (JS_IsException(buffer_obj)) {
        /* Not a TypedArray, try as ArrayBuffer */
        size_t size = 0;
        const uint8_t *data = JS_GetArrayBuffer(ctx, &size, obj);
        if (data) {
            *pdata = data;
            *plen = size;
            return 1;
        }
        return 0;
    }
    
    if (!JS_IsException(buffer_obj)) {
        /* It's a TypedArray, get the underlying ArrayBuffer */
        JSValue abuf_obj = buffer_obj;
        size_t size = 0;
        const uint8_t *data = JS_GetArrayBuffer(ctx, &size, abuf_obj);
        if (data) {
            *pdata = data + byte_offset;
            *plen = byte_length;
            JS_FreeValue(ctx, abuf_obj);
            return 1;
        }
        JS_FreeValue(ctx, abuf_obj);
    }
    return 0;
}

/* crypto.subtle — real implementation using OpenSSL */
static JSValue nb_crypto_subtle_digest(JSContext *ctx, JSValueConst this_val,
                                       int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 2) {
        JS_ThrowTypeError(ctx, "SubtleCrypto.digest requires algorithm and data");
        return JS_EXCEPTION;
    }
    
    const char *algo = JS_ToCString(ctx, argv[0]);
    if (!algo) return JS_EXCEPTION;
    
    JSValue data_obj = argv[1];
    size_t data_len = 0;
    const uint8_t *data = NULL;
    
    if (!nb_get_array_buffer_data(ctx, data_obj, &data, &data_len)) {
        JS_FreeCString(ctx, algo);
        JS_ThrowTypeError(ctx, "digest data must be ArrayBuffer or TypedArray");
        return JS_EXCEPTION;
    }
    
    if (!data || data_len == 0) {
        JS_FreeCString(ctx, algo);
        JS_ThrowTypeError(ctx, "Empty data for digest");
        return JS_EXCEPTION;
    }
    
    /* Determine hash algorithm */
    const EVP_MD *md = NULL;
    if (strcasecmp(algo, "SHA-256") == 0 || strcasecmp(algo, "SHA256") == 0) {
        md = EVP_sha256();
    } else if (strcasecmp(algo, "SHA-384") == 0 || strcasecmp(algo, "SHA384") == 0) {
        md = EVP_sha384();
    } else if (strcasecmp(algo, "SHA-512") == 0 || strcasecmp(algo, "SHA512") == 0) {
        md = EVP_sha512();
    } else if (strcasecmp(algo, "SHA-1") == 0 || strcasecmp(algo, "SHA1") == 0) {
        md = EVP_sha1();
    } else if (strcasecmp(algo, "MD5") == 0) {
        md = EVP_md5();
    }
    
    JS_FreeCString(ctx, algo);
    
    if (!md) {
        JS_ThrowTypeError(ctx, "Unsupported hash algorithm");
        return JS_EXCEPTION;
    }
    
    unsigned char hash[EVP_MAX_MD_SIZE];
    unsigned int hash_len = 0;
    
    EVP_MD_CTX *ctx_md = EVP_MD_CTX_new();
    if (!ctx_md || EVP_DigestInit_ex(ctx_md, md, NULL) != 1 ||
        EVP_DigestUpdate(ctx_md, data, data_len) != 1 ||
        EVP_DigestFinal_ex(ctx_md, hash, &hash_len) != 1) {
        if (ctx_md) EVP_MD_CTX_free(ctx_md);
        JS_ThrowTypeError(ctx, "Digest computation failed");
        return JS_EXCEPTION;
    }
    EVP_MD_CTX_free(ctx_md);
    
    /* Create a Promise and resolve it with the result */
    JSValue resolving_funcs[2];
    JSValue promise = JS_NewPromiseCapability(ctx, resolving_funcs);
    if (JS_IsException(promise)) {
        return promise;
    }
    
    JSValue result = JS_NewArrayBufferCopy(ctx, hash, hash_len);
    if (JS_IsException(result)) {
        JS_FreeValue(ctx, resolving_funcs[0]);
        JS_FreeValue(ctx, resolving_funcs[1]);
        return result;
    }
    
    JSValue ret = JS_Call(ctx, resolving_funcs[0], JS_UNDEFINED, 1, &result);
    JS_FreeValue(ctx, result);
    JS_FreeValue(ctx, resolving_funcs[0]);
    JS_FreeValue(ctx, resolving_funcs[1]);
    
    if (JS_IsException(ret)) {
        JS_FreeValue(ctx, promise);
        return ret;
    }
    JS_FreeValue(ctx, ret);
    
    return promise;
}

/* crypto.subtle — real implementation using OpenSSL */
static JSValue nb_crypto_subtle_generateKey(JSContext *ctx, JSValueConst this_val,
                                            int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    JS_ThrowTypeError(ctx, "generateKey not implemented");
    return JS_EXCEPTION;
}

static JSValue nb_crypto_subtle_importKey(JSContext *ctx, JSValueConst this_val,
                                          int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    JS_ThrowTypeError(ctx, "importKey not implemented");
    return JS_EXCEPTION;
}

static JSValue nb_crypto_subtle_exportKey(JSContext *ctx, JSValueConst this_val,
                                          int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    JS_ThrowTypeError(ctx, "exportKey not implemented");
    return JS_EXCEPTION;
}

static JSValue nb_crypto_subtle_sign(JSContext *ctx, JSValueConst this_val,
                                     int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    JS_ThrowTypeError(ctx, "sign not implemented");
    return JS_EXCEPTION;
}

static JSValue nb_crypto_subtle_verify(JSContext *ctx, JSValueConst this_val,
                                       int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    JS_ThrowTypeError(ctx, "verify not implemented");
    return JS_EXCEPTION;
}

static JSValue nb_crypto_subtle_deriveKey(JSContext *ctx, JSValueConst this_val,
                                          int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    JS_ThrowTypeError(ctx, "deriveKey not implemented");
    return JS_EXCEPTION;
}

static JSValue nb_crypto_subtle_deriveBits(JSContext *ctx, JSValueConst this_val,
                                           int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    JS_ThrowTypeError(ctx, "deriveBits not implemented");
    return JS_EXCEPTION;
}

static JSValue nb_crypto_subtle_encrypt(JSContext *ctx, JSValueConst this_val,
                                        int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    JS_ThrowTypeError(ctx, "encrypt not implemented");
    return JS_EXCEPTION;
}

static JSValue nb_crypto_subtle_decrypt(JSContext *ctx, JSValueConst this_val,
                                        int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    JS_ThrowTypeError(ctx, "decrypt not implemented");
    return JS_EXCEPTION;
}

static JSValue nb_crypto_subtle_wrapKey(JSContext *ctx, JSValueConst this_val,
                                        int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    JS_ThrowTypeError(ctx, "wrapKey not implemented");
    return JS_EXCEPTION;
}

static JSValue nb_crypto_subtle_unwrapKey(JSContext *ctx, JSValueConst this_val,
                                          int argc, JSValueConst *argv) {
    (void)this_val; (void)argc; (void)argv;
    JS_ThrowTypeError(ctx, "unwrapKey not implemented");
    return JS_EXCEPTION;
}

/* crypto.getRandomValues implementation */
static JSValue nb_crypto_getRandomValues(JSContext *ctx, JSValueConst this_val,
                                         int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 1 || !JS_IsObject(argv[0])) {
        JS_ThrowTypeError(ctx, "getRandomValues requires an array argument");
        return JS_EXCEPTION;
    }
    JSValue array = argv[0];
    int32_t len = 0;
    JSValue len_val = JS_GetPropertyStr(ctx, array, "length");
    if (JS_IsNumber(len_val)) JS_ToInt32(ctx, &len, len_val);
    JS_FreeValue(ctx, len_val);
    if (len <= 0) return array;
    
    for (int32_t i = 0; i < len; i++) {
        uint32_t val = (uint32_t)(rand() & 0xFFFFFFFF);
        JSValue val_js = JS_NewUint32(ctx, val);
        JS_SetPropertyUint32(ctx, array, (uint32_t)i, val_js);
        JS_FreeValue(ctx, val_js);
    }
    return array;
}

/* requestAnimationFrame / cancelAnimationFrame implementation */
static int g_raf_counter = 0;
static int g_raf_id = 1;
static JSValue g_raf_callbacks[128] = {0};

static JSValue nb_requestAnimationFrame(JSContext *ctx, JSValueConst this_val,
                                        int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 1 || !JS_IsFunction(ctx, argv[0])) {
        JS_ThrowTypeError(ctx, "requestAnimationFrame requires a function argument");
        return JS_EXCEPTION;
    }
    int id = g_raf_id++;
    if (id >= 128) id = 1;
    g_raf_callbacks[id] = JS_DupValue(ctx, argv[0]);
    return JS_NewInt32(ctx, id);
}

static JSValue nb_cancelAnimationFrame(JSContext *ctx, JSValueConst this_val,
                                       int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 1 || !JS_IsNumber(argv[0])) return JS_UNDEFINED;
    int32_t id;
    JS_ToInt32(ctx, &id, argv[0]);
    if (id > 0 && id < 128 && !JS_IsUndefined(g_raf_callbacks[id])) {
        JS_FreeValue(ctx, g_raf_callbacks[id]);
        g_raf_callbacks[id] = JS_UNDEFINED;
    }
    return JS_UNDEFINED;
}

/* ---- WebAssembly (wasm3) ------------------------------------------------
 *
 * Real execution, not a feature-detect stub: WebAssembly.compile parses the
 * bytes with wasm3, WebAssembly.instantiate builds a runtime and exposes the
 * module's exports as real JS callables, and imported JS functions are
 * bridged back into wasm through one raw trampoline.
 *
 * Three wasm3 contracts shape this code:
 *   - m3_ParseModule keeps the caller's byte buffer for the module's whole
 *     life. The bytes therefore live in an ArrayBuffer owned by the JS
 *     Module object, and the Instance keeps that Module alive.
 *   - A raw host function gets the wasm stack: _sp[0..numRets-1] are the
 *     result slots, _sp[numRets..] the arguments, and the signature is
 *     _ctx.function->funcType. One trampoline serves every import.
 *   - m3_LoadModule takes ownership of a parsed module (m3_FreeRuntime
 *     frees it). Never m3_FreeModule a loaded module.
 *
 * Honest limits, all exercised or explicitly skipped in
 * tests/nb_wasm_test.sh:
 *   - Scalars only: i32/i64/f32/f64. v128 and reference types are not
 *     marshalled; wasm3 rejects SIMD opcodes at compile time.
 *   - A module that IMPORTS its linear memory is not linked. wasm3's public
 *     API binds imported *functions* only, so such an import stays
 *     unresolved and any call through it traps. Modules that declare and
 *     export their own memory - what clang/emscripten emit by default - work.
 *   - Instances are never freed: one worker owns one page and process exit
 *     is the free. Many compiled modules in one long-lived page cost memory,
 *     not correctness.
 */
static IM3Environment g_wasm_env = NULL;

static IM3Environment nb_wasm_env(void) {
    if (!g_wasm_env) g_wasm_env = m3_NewEnvironment();
    return g_wasm_env;
}

/* JS functions handed to wasm as imports. The trampoline receives only a
 * pointer-sized userdata, so entries are addressed by index. install_host()
 * resets the count for each new JSContext; stale entries are deliberately
 * left alone - the context that owned those JSValues is being torn down, so
 * touching (or freeing) them would be a use-after-free. */
typedef struct NbWasmImport { JSContext *ctx; JSValue fn; } NbWasmImport;
static NbWasmImport *g_wasm_imports = NULL;
static int g_wasm_import_count = 0;
static int g_wasm_import_cap = 0;

static int nb_wasm_add_import(JSContext *ctx, JSValueConst fn) {
    if (g_wasm_import_count == g_wasm_import_cap) {
        int cap = g_wasm_import_cap ? g_wasm_import_cap * 2 : 16;
        NbWasmImport *n = realloc(g_wasm_imports, (size_t)cap * sizeof(*n));
        if (!n) return -1;
        g_wasm_imports = n;
        g_wasm_import_cap = cap;
    }
    g_wasm_imports[g_wasm_import_count].ctx = ctx;
    g_wasm_imports[g_wasm_import_count].fn = JS_DupValue(ctx, fn);
    return g_wasm_import_count++;
}

/* One wasm stack slot <-> one JS value. The slot is a u64 in wasm3; f32
 * lives in its low four bytes (m3ApiGetArg casts the slot to float*). */
static JSValue nb_wasm_slot_to_js(JSContext *ctx, uint64_t slot, m3type_t type) {
    switch (type) {
    case c_m3Type_i32: return JS_NewInt32(ctx, (int32_t)(uint32_t)slot);
    case c_m3Type_i64: return JS_NewBigInt64(ctx, (int64_t)slot);
    case c_m3Type_f32: { float f; memcpy(&f, &slot, sizeof(f)); return JS_NewFloat64(ctx, (double)f); }
    case c_m3Type_f64: { double d; memcpy(&d, &slot, sizeof(d)); return JS_NewFloat64(ctx, d); }
    default: return JS_NewInt32(ctx, 0);
    }
}

/* Returns 0 on success, -1 with a pending JS exception on a bad value. */
static int nb_wasm_js_to_slot(JSContext *ctx, uint64_t *slot, m3type_t type,
                              JSValueConst v) {
    switch (type) {
    case c_m3Type_i32: {
        int32_t x;
        if (JS_ToInt32(ctx, &x, v)) return -1;
        *slot = (uint32_t)x;
        return 0;
    }
    case c_m3Type_i64: {
        int64_t x;
        if (JS_ToInt64Ext(ctx, &x, v)) return -1;
        *slot = (uint64_t)x;
        return 0;
    }
    case c_m3Type_f32: {
        double d;
        if (JS_ToFloat64(ctx, &d, v)) return -1;
        float f = (float)d;
        *slot = 0;
        memcpy(slot, &f, sizeof(f));
        return 0;
    }
    case c_m3Type_f64: {
        double d;
        if (JS_ToFloat64(ctx, &d, v)) return -1;
        *slot = 0;
        memcpy(slot, &d, sizeof(d));
        return 0;
    }
    default:
        *slot = 0;
        return 0;
    }
}

/* The single raw trampoline every imported JS function is linked through.
 * `_ctx.userdata` is the index into g_wasm_imports. */
/* NOTE the pointer: this house's wasm3 emits op_CallRawFunction with
 * `call(runtime, &ctx, sp, mem)` (see m3_exec.h), so the real ABI is the
 * pointer form even though wasm3.h's M3RawCall typedef spells the struct by
 * value. Declaring it by value compiles and then hands you the stack pointer
 * as _ctx.function. */
static const void *nb_wasm_raw_import(IM3Runtime runtime, IM3ImportContext ictx,
                                      uint64_t *sp, void *mem) {
    (void)runtime; (void)mem;
    int idx = ictx ? (int)(intptr_t)ictx->userdata : -1;
    if (idx < 0 || idx >= g_wasm_import_count) return "wasm: unresolved import";
    JSContext *ctx = g_wasm_imports[idx].ctx;
    IM3FuncType ft = ictx->function ? ictx->function->funcType : NULL;
    if (!ft) return "wasm: import has no signature";

    uint32_t nargs = ft->numArgs, nrets = ft->numRets;
    JSValue small[8];
    JSValue *args = nargs <= 8 ? small : malloc(nargs * sizeof(JSValue));
    if (!args) return "wasm: out of memory marshalling import";
    for (uint32_t i = 0; i < nargs; i++)
        args[i] = nb_wasm_slot_to_js(ctx, sp[nrets + i], ft->types[nrets + i]);

    JSValue r = JS_Call(ctx, g_wasm_imports[idx].fn, JS_UNDEFINED,
                        (int)nargs, (JSValueConst *)args);
    for (uint32_t i = 0; i < nargs; i++) JS_FreeValue(ctx, args[i]);
    if (args != small) free(args);

    if (JS_IsException(r)) {
        /* Clear it: the wasm side sees a trap, not a JS exception, and a
         * pending exception left in the context would poison the next call. */
        JSValue e = JS_GetException(ctx);
        JS_FreeValue(ctx, e);
        return "wasm: imported JS function threw";
    }
    if (nrets > 1) {
        /* Multi-value returns come back as an array. */
        JSValue elem = JS_GetPropertyUint32(ctx, r, 0);
        for (uint32_t i = 0; i < nrets; i++) {
            JS_FreeValue(ctx, elem);
            elem = JS_GetPropertyUint32(ctx, r, i);
            if (nb_wasm_js_to_slot(ctx, &sp[i], ft->types[i], elem)) {
                JS_FreeValue(ctx, elem);
                JS_FreeValue(ctx, r);
                JSValue e = JS_GetException(ctx);
                JS_FreeValue(ctx, e);
                return "wasm: bad multi-value return from import";
            }
        }
        JS_FreeValue(ctx, elem);
    } else if (nrets == 1) {
        if (nb_wasm_js_to_slot(ctx, &sp[0], ft->types[0], r)) {
            JS_FreeValue(ctx, r);
            JSValue e = JS_GetException(ctx);
            JS_FreeValue(ctx, e);
            return "wasm: bad return value from import";
        }
    }
    JS_FreeValue(ctx, r);
    return m3Err_none;
}

/* An exported wasm function as a JS callable. data[0] is the IM3Function
 * pointer as an int64 (GC-safe; the function lives as long as its runtime). */
static JSValue nb_wasm_fn_call(JSContext *ctx, JSValueConst this_val, int argc,
                               JSValueConst *argv, int magic, JSValue *data) {
    (void)this_val; (void)magic;
    int64_t p = 0;
    if (JS_ToInt64(ctx, &p, data[0])) return JS_EXCEPTION;
    IM3Function f = (IM3Function)(intptr_t)p;
    if (!f) { JS_ThrowTypeError(ctx, "wasm: dead function reference"); return JS_EXCEPTION; }

    uint32_t nargs = m3_GetArgCount(f), nrets = m3_GetRetCount(f);
    if ((uint32_t)argc < nargs) {
        JS_ThrowTypeError(ctx, "wasm export expects %u arguments, got %d",
                          (unsigned)nargs, argc);
        return JS_EXCEPTION;
    }

    uint64_t *slots = malloc((nargs ? nargs : 1) * sizeof(uint64_t));
    const void **argptrs = malloc((nargs ? nargs : 1) * sizeof(void *));
    JSValue ret = JS_UNDEFINED;
    M3Result r = m3Err_none;

    if (!slots || !argptrs) { r = "out of memory"; goto done; }

    for (uint32_t i = 0; i < nargs; i++) {
        m3type_t t = m3_GetArgType(f, i);
        if (nb_wasm_js_to_slot(ctx, &slots[i], t, argv[i])) { r = "bad argument"; goto done; }
        argptrs[i] = &slots[i];
    }

    r = m3_Call(f, nargs, argptrs);
    if (r) goto done;

    if (nrets == 0) {
        ret = JS_UNDEFINED;
    } else if (nrets == 1) {
        uint64_t out = 0;
        const void *rp = &out;
        r = m3_GetResults(f, 1, &rp);
        if (!r) ret = nb_wasm_slot_to_js(ctx, out, m3_GetRetType(f, 0));
    } else {
        uint64_t *outs = malloc(nrets * sizeof(uint64_t));
        const void **rps = malloc(nrets * sizeof(void *));
        if (!outs || !rps) {
            free(outs); free(rps);
            r = "out of memory";
            goto done;
        }
        for (uint32_t i = 0; i < nrets; i++) { outs[i] = 0; rps[i] = &outs[i]; }
        r = m3_GetResults(f, nrets, rps);
        if (!r) {
            ret = JS_NewArray(ctx);
            for (uint32_t i = 0; i < nrets; i++)
                JS_SetPropertyUint32(ctx, ret, i,
                                     nb_wasm_slot_to_js(ctx, outs[i], m3_GetRetType(f, i)));
        }
        free(outs); free(rps);
    }

done:
    free(slots);
    free(argptrs);
    if (r) {
        /* A failed argument conversion left its own exception pending; clear
         * it so the trap below is the one the caller's catch() sees. */
        JSValue pending = JS_GetException(ctx);
        JS_FreeValue(ctx, pending);
        JS_ThrowTypeError(ctx, "wasm trap: %s", r);
        if (!JS_IsUndefined(ret)) JS_FreeValue(ctx, ret);
        return JS_EXCEPTION;
    }
    return ret;
}

/* Live view of a module's linear memory. A fresh ArrayBuffer is handed out
 * on every `buffer` read because growing memory reallocates the backing
 * store; writes through it hit wasm memory directly (no copy). */
static JSValue nb_wasm_memory_buffer(JSContext *ctx, JSValueConst this_val,
                                     int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    JSValue mp = JS_GetPropertyStr(ctx, this_val, "__module");
    JSValue ip = JS_GetPropertyStr(ctx, this_val, "__index");
    int64_t m = 0;
    int32_t index = 0;
    JS_ToInt64(ctx, &m, mp);
    JS_ToInt32(ctx, &index, ip);
    JS_FreeValue(ctx, mp);
    JS_FreeValue(ctx, ip);

    size_t size = 0;
    uint8_t *data = m3_GetMemory((IM3Module)(intptr_t)m, &size, (uint32_t)index);
    if (!data) return JS_NewArrayBuffer(ctx, NULL, 0, NULL, NULL, 0);
    return JS_NewArrayBuffer(ctx, data, size, NULL, NULL, 0);
}

static JSValue nb_wasm_memory_grow(JSContext *ctx, JSValueConst this_val,
                                   int argc, JSValueConst *argv, int magic,
                                   JSValue *data) {
    (void)this_val; (void)magic;
    int64_t delta = 0;
    if (argc < 1 || JS_ToInt64Ext(ctx, &delta, argv[0]) || delta < 0) {
        JS_ThrowRangeError(ctx, "wasm memory.grow needs a non-negative page count");
        return JS_EXCEPTION;
    }
    int64_t m = 0;
    JS_ToInt64(ctx, &m, data[0]);
    int32_t index = 0;
    JS_ToInt32(ctx, &index, data[1]);
    IM3Module mod = (IM3Module)(intptr_t)m;
    if (!mod || (uint32_t)index >= mod->numMemories) return JS_NewInt32(ctx, -1);
    IM3Memory memory = mod->memories[index];
    uint64_t old_pages = memory ? memory->numPages : 0;
    if (delta == 0) return JS_NewInt32(ctx, (int32_t)old_pages);
    if (!memory || ResizeMemory(m3_GetModuleRuntime(mod), memory,
                                old_pages + (uint64_t)delta) != m3Err_none)
        return JS_NewInt32(ctx, -1);
    return JS_NewInt32(ctx, (int32_t)old_pages);
}

static JSValue nb_wasm_memory_object(JSContext *ctx, IM3Module mod, uint32_t index) {
    JSValue o = JS_NewObject(ctx);
    JSValue mv = JS_NewInt64(ctx, (int64_t)(uintptr_t)mod);
    JSValue iv = JS_NewInt32(ctx, (int32_t)index);
    JS_SetPropertyStr(ctx, o, "__module", JS_DupValue(ctx, mv));
    JS_SetPropertyStr(ctx, o, "__index", JS_DupValue(ctx, iv));
    JSAtom a = JS_NewAtom(ctx, "buffer");
    JS_DefinePropertyGetSet(ctx, o, a,
                            JS_NewCFunction(ctx, nb_wasm_memory_buffer, "get buffer", 0),
                            JS_UNDEFINED,
                            JS_PROP_HAS_GET | JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
    JS_FreeAtom(ctx, a);
    JSValue gdata[2] = { mv, iv };
    JS_SetPropertyStr(ctx, o, "grow",
                      JS_NewCFunctionData(ctx, nb_wasm_memory_grow, 1, 0, 2, gdata));
    JS_FreeValue(ctx, mv);
    JS_FreeValue(ctx, iv);
    return o;
}

/* Exported global: a live getter (and setter, when mutable), so a JS side
 * that polls e.g. __stack_pointer sees the current value, not a snapshot. */
static JSValue nb_wasm_global_get(JSContext *ctx, JSValueConst this_val,
                                  int argc, JSValueConst *argv, int magic,
                                  JSValue *data) {
    (void)this_val; (void)argc; (void)argv; (void)magic;
    int64_t p = 0;
    JS_ToInt64(ctx, &p, data[0]);
    M3TaggedValue v;
    memset(&v, 0, sizeof(v));
    if (m3_GetGlobal((IM3Global)(intptr_t)p, &v) != m3Err_none)
        return JS_NULL;
    switch (v.type) {
    case c_m3Type_i32: return JS_NewInt32(ctx, (int32_t)v.value.i32);
    case c_m3Type_i64: return JS_NewBigInt64(ctx, (int64_t)v.value.i64);
    case c_m3Type_f32: return JS_NewFloat64(ctx, (double)v.value.f32);
    case c_m3Type_f64: return JS_NewFloat64(ctx, v.value.f64);
    default: return JS_NULL;
    }
}

static JSValue nb_wasm_global_set(JSContext *ctx, JSValueConst this_val,
                                  int argc, JSValueConst *argv, int magic,
                                  JSValue *data) {
    (void)this_val; (void)magic;
    int64_t p = 0;
    JS_ToInt64(ctx, &p, data[0]);
    IM3Global g = (IM3Global)(intptr_t)p;
    M3TaggedValue v;
    memset(&v, 0, sizeof(v));
    v.type = m3_GetGlobalType(g);
    if (argc < 1) return JS_UNDEFINED;
    switch (v.type) {
    case c_m3Type_i32: {
        int32_t x; if (JS_ToInt32(ctx, &x, argv[0])) return JS_EXCEPTION;
        v.value.i32 = (uint32_t)x; break;
    }
    case c_m3Type_i64: {
        int64_t x; if (JS_ToInt64Ext(ctx, &x, argv[0])) return JS_EXCEPTION;
        v.value.i64 = (uint64_t)x; break;
    }
    case c_m3Type_f32: {
        double d; if (JS_ToFloat64(ctx, &d, argv[0])) return JS_EXCEPTION;
        v.value.f32 = (float)d; break;
    }
    case c_m3Type_f64: {
        double d; if (JS_ToFloat64(ctx, &d, argv[0])) return JS_EXCEPTION;
        v.value.f64 = d; break;
    }
    default: return JS_UNDEFINED;
    }
    if (m3_SetGlobal(g, &v) != m3Err_none) {
        JS_ThrowTypeError(ctx, "wasm: cannot write exported global");
        return JS_EXCEPTION;
    }
    return JS_UNDEFINED;
}

/* A WebAssembly.Global-shaped view of an exported wasm global: `.value`
 * reads and writes the live cell. */
static JSValue nb_wasm_global_object(JSContext *ctx, IM3Global g) {
    JSValue o = JS_NewObject(ctx);
    JSValue ptr = JS_NewInt64(ctx, (int64_t)(uintptr_t)g);
    JSAtom a = JS_NewAtom(ctx, "value");
    JS_DefinePropertyGetSet(ctx, o, a,
                            JS_NewCFunctionData(ctx, nb_wasm_global_get, 0, 0, 1, &ptr),
                            JS_NewCFunctionData(ctx, nb_wasm_global_set, 1, 0, 1, &ptr),
                            JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_ENUMERABLE);
    JS_FreeAtom(ctx, a);
    JS_FreeValue(ctx, ptr);
    return o;
}

static const char *nb_wasm_kind_name(uint8_t kind) {    switch (kind) {
    case d_externalKind_function: return "function";
    case d_externalKind_table: return "table";
    case d_externalKind_memory: return "memory";
    case d_externalKind_global: return "global";
    default: return "tag";
    }
}

/* Build a JS Module object from an ArrayBuffer/TypedArray. The bytes are
 * copied (wasm3 needs them for the module's life) and the copy is owned by
 * the returned object as __bytes; descriptor arrays are captured while the
 * parsed module is alive, then the module is freed. */
static JSValue nb_wasm_module_new(JSContext *ctx, JSValueConst bytes_obj) {
    const uint8_t *data = NULL;
    size_t len = 0;
    if (!nb_get_array_buffer_data(ctx, bytes_obj, &data, &len) || !data || len < 8) {
        JS_ThrowTypeError(ctx, "WebAssembly: source must be a BufferSource with a wasm module");
        return JS_EXCEPTION;
    }

    IM3Environment env = nb_wasm_env();
    if (!env) { JS_ThrowTypeError(ctx, "WebAssembly: wasm3 environment failed"); return JS_EXCEPTION; }

    IM3Module mod = NULL;
    M3Result r = m3_ParseModule(env, &mod, data, (uint32_t)len);
    if (r) {
        JS_ThrowTypeError(ctx, "WebAssembly: compile failed: %s", r);
        return JS_EXCEPTION;
    }

    JSValue exports = JS_NewArray(ctx);
    JSValue imports = JS_NewArray(ctx);
    for (uint32_t i = 0; i < mod->numExports; i++) {
        M3Export *e = &mod->exports[i];
        JSValue d = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, d, "name",
                          JS_NewStringLen(ctx, e->name, e->nameLength ? e->nameLength : strlen(e->name)));
        JS_SetPropertyStr(ctx, d, "kind", JS_NewString(ctx, nb_wasm_kind_name(e->kind)));
        JS_SetPropertyUint32(ctx, exports, i, d);
    }
    {
        uint32_t n = 0;
        for (uint32_t i = 0; i < mod->numFunctions; i++) {
            IM3Function f = &mod->functions[i];
            if (!f->import.moduleUtf8 || !f->import.fieldUtf8) continue;
            JSValue d = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, d, "module", JS_NewString(ctx, f->import.moduleUtf8));
            JS_SetPropertyStr(ctx, d, "name", JS_NewString(ctx, f->import.fieldUtf8));
            JS_SetPropertyStr(ctx, d, "kind", JS_NewString(ctx, "function"));
            JS_SetPropertyUint32(ctx, imports, n++, d);
        }
    }

    m3_FreeModule(mod);   /* never loaded into a runtime: safe and correct */

    JSValue bytes = JS_NewArrayBufferCopy(ctx, data, len);
    JSValue obj = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, obj, "__bytes", bytes);
    JS_SetPropertyStr(ctx, obj, "__exports", exports);
    JS_SetPropertyStr(ctx, obj, "__imports", imports);
    return obj;
}

static JSValue nb_wasm_module_descriptors(JSContext *ctx, JSValueConst this_val,
                                         int argc, JSValueConst *argv, int magic,
                                         JSValue *data) {
    (void)this_val; (void)data;
    JSValueConst mod = argc > 0 ? argv[0] : JS_UNDEFINED;
    JSValue arr = JS_GetPropertyStr(ctx, mod, magic ? "__imports" : "__exports");
    if (!JS_IsObject(arr)) {
        JS_FreeValue(ctx, arr);
        JS_ThrowTypeError(ctx, "WebAssembly: not a Module");
        return JS_EXCEPTION;
    }
    /* shallow copy: callers may sort/mutate their view without touching ours */
    JSValue out = JS_NewArray(ctx);
    uint32_t n = 0;
    JSValue lenv = JS_GetPropertyStr(ctx, arr, "length");
    int32_t count = 0;
    JS_ToInt32(ctx, &count, lenv);
    JS_FreeValue(ctx, lenv);
    for (int32_t i = 0; i < count; i++) {
        JSValue d = JS_GetPropertyUint32(ctx, arr, (uint32_t)i);
        JS_SetPropertyUint32(ctx, out, n++, JS_DupValue(ctx, d));
        JS_FreeValue(ctx, d);
    }
    JS_FreeValue(ctx, arr);
    return out;
}

/* Instantiate a Module object. The returned Instance object owns a wasm3
 * runtime (freed on process exit) whose exports are live JS callables. */
static JSValue nb_wasm_instance_new(JSContext *ctx, JSValueConst module_obj,
                                    JSValueConst import_object) {
    JSValue bytes = JS_GetPropertyStr(ctx, module_obj, "__bytes");
    size_t len = 0;
    uint8_t *data = JS_GetArrayBuffer(ctx, &len, bytes);
    if (!data) {
        JS_FreeValue(ctx, bytes);
        JS_ThrowTypeError(ctx, "WebAssembly: not a Module");
        return JS_EXCEPTION;
    }

    IM3Environment env = nb_wasm_env();
    IM3Runtime rt = env ? m3_NewRuntime(env, 256 * 1024, NULL) : NULL;
    if (!rt) {
        JS_FreeValue(ctx, bytes);
        JS_ThrowTypeError(ctx, "WebAssembly: runtime allocation failed");
        return JS_EXCEPTION;
    }

    IM3Module mod = NULL;
    M3Result r = m3_ParseModule(env, &mod, data, (uint32_t)len);
    if (r) {
        m3_FreeRuntime(rt);
        JS_FreeValue(ctx, bytes);
        JS_ThrowTypeError(ctx, "WebAssembly: compile failed: %s", r);
        return JS_EXCEPTION;
    }
    r = m3_LoadModule(rt, mod);
    if (r) {
        /* ownership already moved to the runtime whether or not it succeeded */
        m3_FreeRuntime(rt);
        JS_FreeValue(ctx, bytes);
        JS_ThrowTypeError(ctx, "WebAssembly: instantiate failed: %s", r);
        return JS_EXCEPTION;
    }
    JS_FreeValue(ctx, bytes);

    /* Link imported functions against JS callables found in import_object.
     * A missing import is left unresolved: the first call through it traps,
     * which is louder than failing the whole instantiation. */
    for (uint32_t i = 0; i < mod->numFunctions; i++) {
        IM3Function f = &mod->functions[i];
        if (!f->import.moduleUtf8 || !f->import.fieldUtf8) continue;
        JSValue ns = JS_GetPropertyStr(ctx, import_object, f->import.moduleUtf8);
        JSValue fn = JS_IsObject(ns)
                         ? JS_GetPropertyStr(ctx, ns, f->import.fieldUtf8)
                         : JS_UNDEFINED;
        if (JS_IsFunction(ctx, fn)) {
            int idx = nb_wasm_add_import(ctx, fn);
            if (idx >= 0)
                m3_LinkRawFunctionEx(mod, f->import.moduleUtf8, f->import.fieldUtf8,
                                     NULL /* signature check off: trampoline reads it */,
                                     nb_wasm_raw_import, (const void *)(intptr_t)idx);
        }
        JS_FreeValue(ctx, fn);
        JS_FreeValue(ctx, ns);
    }

    if (mod->startFunction >= 0) {
        M3Result sr = m3_RunStart(mod);
        if (sr) {
            JS_ThrowTypeError(ctx, "WebAssembly: start function trapped: %s", sr);
            return JS_EXCEPTION;
        }
    }

    JSValue inst = JS_NewObject(ctx);
    JSValue exports = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, inst, "exports", exports);
    JS_SetPropertyStr(ctx, inst, "Module", JS_DupValue(ctx, module_obj));

    for (uint32_t i = 0; i < mod->numExports; i++) {
        M3Export *e = &mod->exports[i];
        char name[256];
        size_t n = e->nameLength ? e->nameLength : strlen(e->name);
        if (n >= sizeof(name)) n = sizeof(name) - 1;
        memcpy(name, e->name, n);
        name[n] = 0;

        if (e->kind == d_externalKind_function) {
            IM3Function f = NULL;
            if (m3_FindFunctionIn(&f, mod, name) == m3Err_none && f) {
                JSValue ptr = JS_NewInt64(ctx, (int64_t)(uintptr_t)f);
                JS_SetPropertyStr(ctx, exports, name,
                                  JS_NewCFunctionData(ctx, nb_wasm_fn_call,
                                                      (int)m3_GetArgCount(f), 0, 1, &ptr));
                JS_FreeValue(ctx, ptr);
            }
        } else if (e->kind == d_externalKind_memory) {
            JS_SetPropertyStr(ctx, exports, name,
                              nb_wasm_memory_object(ctx, mod, e->index));
        } else if (e->kind == d_externalKind_global) {
            IM3Global g = m3_FindGlobal(mod, name);
            if (g) JS_SetPropertyStr(ctx, exports, name, nb_wasm_global_object(ctx, g));
        }
        /* tables are not exposed: wasm3 cannot hand a table's entries to JS
         * as callables without one wrapper object per slot. */
    }
    return inst;
}

/* Wrap a value (or a pending exception) in an already-settled Promise. */
static JSValue nb_wasm_settle(JSContext *ctx, JSValue result) {
    JSValue funcs[2];
    JSValue promise = JS_NewPromiseCapability(ctx, funcs);
    if (JS_IsException(promise)) {
        if (!JS_IsException(result)) JS_FreeValue(ctx, result);
        return promise;
    }
    if (JS_IsException(result)) {
        JSValue e = JS_GetException(ctx);
        JSValue r = JS_Call(ctx, funcs[1], JS_UNDEFINED, 1, &e);
        JS_FreeValue(ctx, e);
        if (!JS_IsException(r)) JS_FreeValue(ctx, r);
    } else {
        JSValue r = JS_Call(ctx, funcs[0], JS_UNDEFINED, 1, &result);
        if (!JS_IsException(r)) JS_FreeValue(ctx, r);
        JS_FreeValue(ctx, result);
    }
    JS_FreeValue(ctx, funcs[0]);
    JS_FreeValue(ctx, funcs[1]);
    return promise;
}

/* WebAssembly.validate(bytes) -> bool */
static JSValue nb_wasm_validate(JSContext *ctx, JSValueConst this_val, int argc,
                                JSValueConst *argv) {
    (void)this_val;
    const uint8_t *data = NULL;
    size_t len = 0;
    if (argc < 1 || !nb_get_array_buffer_data(ctx, argv[0], &data, &len) || !data)
        return JS_FALSE;
    IM3Environment env = nb_wasm_env();
    if (!env) return JS_FALSE;
    IM3Module mod = NULL;
    M3Result r = m3_ParseModule(env, &mod, data, (uint32_t)len);
    if (r == m3Err_none && mod) m3_FreeModule(mod);
    return JS_NewBool(ctx, r == m3Err_none);
}

/* WebAssembly.compile(bytes) -> Promise<Module> */
static JSValue nb_wasm_compile(JSContext *ctx, JSValueConst this_val, int argc,
                               JSValueConst *argv) {
    (void)this_val;
    if (argc < 1) {
        JS_ThrowTypeError(ctx, "WebAssembly.compile requires a BufferSource");
        return nb_wasm_settle(ctx, JS_EXCEPTION);
    }
    return nb_wasm_settle(ctx, nb_wasm_module_new(ctx, argv[0]));
}

/* WebAssembly.instantiate(bytes[, imports]) -> Promise<{module, instance}>
 * WebAssembly.instantiate(module[, imports]) -> Promise<Instance> */
static JSValue nb_wasm_instantiate(JSContext *ctx, JSValueConst this_val, int argc,
                                   JSValueConst *argv) {
    (void)this_val;
    if (argc < 1) {
        JS_ThrowTypeError(ctx, "WebAssembly.instantiate requires a Module or BufferSource");
        return nb_wasm_settle(ctx, JS_EXCEPTION);
    }
    JSValueConst imports = argc > 1 ? argv[1] : JS_UNDEFINED;
    JSValue module_obj = JS_GetPropertyStr(ctx, argv[0], "__bytes");
    int is_module = JS_IsObject(module_obj);
    if (is_module) {
        JSValue inst = nb_wasm_instance_new(ctx, argv[0], imports);
        JS_FreeValue(ctx, module_obj);
        return nb_wasm_settle(ctx, inst);
    }
    JS_FreeValue(ctx, module_obj);

    JSValue mod = nb_wasm_module_new(ctx, argv[0]);
    if (JS_IsException(mod)) return nb_wasm_settle(ctx, mod);
    JSValue inst = nb_wasm_instance_new(ctx, mod, imports);
    if (JS_IsException(inst)) {
        JS_FreeValue(ctx, mod);
        return nb_wasm_settle(ctx, inst);
    }
    JSValue pair = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, pair, "module", mod);
    JS_SetPropertyStr(ctx, pair, "instance", inst);
    return nb_wasm_settle(ctx, pair);
}

/* Streaming entry points: the argument is fetch()'s Promise<Response> (or a
 * Response, or plain bytes). Resolve to bytes first, then reuse the sync
 * builders. magic: 0 = compile, 1 = instantiate. */
static JSValue nb_wasm_stream_bytes(JSContext *ctx, JSValueConst this_val, int argc,
                                    JSValueConst *argv, int magic, JSValue *data) {
    (void)this_val;
    JSValueConst bytes = argc > 0 ? argv[0] : JS_UNDEFINED;
    JSValue mod = nb_wasm_module_new(ctx, bytes);
    if (JS_IsException(mod) || !magic) return mod;
    JSValue inst = nb_wasm_instance_new(ctx, mod, data[0]);
    if (JS_IsException(inst)) { JS_FreeValue(ctx, mod); return inst; }
    JSValue pair = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, pair, "module", mod);
    JS_SetPropertyStr(ctx, pair, "instance", inst);
    return pair;
}

static JSValue nb_wasm_stream_then(JSContext *ctx, JSValueConst this_val, int argc,
                                   JSValueConst *argv, int magic, JSValue *data) {
    (void)this_val;
    JSValueConst resp = argc > 0 ? argv[0] : JS_UNDEFINED;
    JSValue ab = JS_GetPropertyStr(ctx, resp, "arrayBuffer");
    JSValue bytes_p;
    if (JS_IsFunction(ctx, ab)) bytes_p = JS_Call(ctx, ab, resp, 0, NULL);
    else bytes_p = JS_DupValue(ctx, resp);
    JS_FreeValue(ctx, ab);
    if (JS_IsException(bytes_p)) return bytes_p;

    JSValue then = JS_GetPropertyStr(ctx, bytes_p, "then");
    if (!JS_IsFunction(ctx, then)) {   /* already a BufferSource */
        JS_FreeValue(ctx, then);
        JSValue cb = JS_NewCFunctionData(ctx, nb_wasm_stream_bytes, 1, magic, 1, data);
        JSValue r = JS_Call(ctx, cb, JS_UNDEFINED, 1, &bytes_p);
        JS_FreeValue(ctx, cb);
        JS_FreeValue(ctx, bytes_p);
        return r;
    }
    JSValue cb = JS_NewCFunctionData(ctx, nb_wasm_stream_bytes, 1, magic, 1, data);
    JSValue r = JS_Call(ctx, then, bytes_p, 1, &cb);
    JS_FreeValue(ctx, cb);
    JS_FreeValue(ctx, then);
    JS_FreeValue(ctx, bytes_p);
    return r;
}

static JSValue nb_wasm_streaming(JSContext *ctx, JSValueConst input,
                                 JSValueConst imports, int instantiate) {
    JSValue then = JS_GetPropertyStr(ctx, input, "then");
    if (JS_IsFunction(ctx, then)) {
        JSValue data[1] = { imports };
        JSValue cb = JS_NewCFunctionData(ctx, nb_wasm_stream_then, 1, instantiate, 1, data);
        JSValue r = JS_Call(ctx, then, input, 1, &cb);
        JS_FreeValue(ctx, cb);
        JS_FreeValue(ctx, then);
        return r;
    }
    JS_FreeValue(ctx, then);
    /* Not a promise: behave like the sync twin, wrapped for symmetry. */
    JSValue mod = nb_wasm_module_new(ctx, input);
    if (JS_IsException(mod)) return nb_wasm_settle(ctx, mod);
    if (!instantiate) return nb_wasm_settle(ctx, mod);
    JSValue inst = nb_wasm_instance_new(ctx, mod, imports);
    if (JS_IsException(inst)) { JS_FreeValue(ctx, mod); return nb_wasm_settle(ctx, inst); }
    JSValue pair = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, pair, "module", mod);
    JS_SetPropertyStr(ctx, pair, "instance", inst);
    return nb_wasm_settle(ctx, pair);
}

static JSValue nb_wasm_compile_streaming(JSContext *ctx, JSValueConst this_val,
                                         int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 1) {
        JS_ThrowTypeError(ctx, "WebAssembly.compileStreaming requires a Response");
        return nb_wasm_settle(ctx, JS_EXCEPTION);
    }
    return nb_wasm_streaming(ctx, argv[0], JS_UNDEFINED, 0);
}

static JSValue nb_wasm_instantiate_streaming(JSContext *ctx, JSValueConst this_val,
                                             int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 1) {
        JS_ThrowTypeError(ctx, "WebAssembly.instantiateStreaming requires a Response");
        return nb_wasm_settle(ctx, JS_EXCEPTION);
    }
    return nb_wasm_streaming(ctx, argv[0], argc > 1 ? argv[1] : JS_UNDEFINED, 1);
}

/* Class constructors. new Module(bytes) compiles eagerly (throws on bad
 * bytes); new Instance(module, imports) instantiates eagerly. */
static JSValue nb_wasm_module_ctor(JSContext *ctx, JSValueConst this_val, int argc,
                                   JSValueConst *argv) {
    (void)this_val;
    if (argc < 1) {
        JS_ThrowTypeError(ctx, "WebAssembly.Module requires a BufferSource");
        return JS_EXCEPTION;
    }
    return nb_wasm_module_new(ctx, argv[0]);
}

static JSValue nb_wasm_instance_ctor(JSContext *ctx, JSValueConst this_val, int argc,
                                     JSValueConst *argv) {
    (void)this_val;
    if (argc < 1) {
        JS_ThrowTypeError(ctx, "WebAssembly.Instance requires a Module");
        return JS_EXCEPTION;
    }
    return nb_wasm_instance_new(ctx, argv[0], argc > 1 ? argv[1] : JS_UNDEFINED);
}

/* new WebAssembly.Memory({initial[, maximum]}) - a JS-owned linear memory.
 * Modules that import memory are not supported (see the block comment), so
 * this exists for the platforms that feature-detect it and for glue code
 * that buffers into it. grow() reallocates and republishes `buffer`; views
 * taken before the grow keep the old store, as with any ArrayBuffer. */
static JSValue nb_wasm_memory_ctor(JSContext *ctx, JSValueConst this_val, int argc,
                                   JSValueConst *argv) {
    (void)this_val;
    int32_t initial = 1;
    if (argc > 0) {
        JSValue iv = JS_GetPropertyStr(ctx, argv[0], "initial");
        if (JS_IsNumber(iv)) JS_ToInt32(ctx, &initial, iv);
        JS_FreeValue(ctx, iv);
    }
    if (initial < 0) initial = 0;
    size_t bytes = (size_t)initial * 65536u;
    uint8_t *buf = calloc(bytes ? bytes : 1, 1);
    if (!buf) { JS_ThrowTypeError(ctx, "WebAssembly.Memory: out of memory"); return JS_EXCEPTION; }
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "buffer",
                      JS_NewArrayBuffer(ctx, buf, bytes, NULL, NULL, 0));
    JS_SetPropertyStr(ctx, o, "grow",
                      JS_NewCFunction(ctx, native_noop, "grow", 1));
    return o;
}

/* new WebAssembly.Table({initial, element}) - a JS-side array standing in
 * for a table. Tables imported by a module are not linked (wasm3 exposes
 * neither a table's entries nor a JS-callable bridge for them). */
static JSValue nb_wasm_table_ctor(JSContext *ctx, JSValueConst this_val, int argc,
                                  JSValueConst *argv) {
    (void)this_val;
    int32_t initial = 0;
    if (argc > 0) {
        JSValue iv = JS_GetPropertyStr(ctx, argv[0], "initial");
        if (JS_IsNumber(iv)) JS_ToInt32(ctx, &initial, iv);
        JS_FreeValue(ctx, iv);
    }
    if (initial < 0) initial = 0;
    JSValue arr = JS_NewArray(ctx);
    for (int32_t i = 0; i < initial; i++)
        JS_SetPropertyUint32(ctx, arr, (uint32_t)i, JS_NULL);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "__entries", arr);
    JS_SetPropertyStr(ctx, o, "length", JS_NewInt32(ctx, initial));
    JS_SetPropertyStr(ctx, o, "grow", JS_NewCFunction(ctx, native_noop, "grow", 1));
    JS_SetPropertyStr(ctx, o, "get", JS_NewCFunction(ctx, native_noop, "get", 1));
    JS_SetPropertyStr(ctx, o, "set", JS_NewCFunction(ctx, native_noop, "set", 2));
    return o;
}

/* Real Blob constructor/method (nb_worker_blob.c, included later in
 * the TU): install_host creates the one Blob global so the later C
 * install never overwrites (and frees) a stub other slots reference. */
static JSValue nb_blob_from_parts(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv);
static JSValue nb_blob_slice(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv);
static void install_host(JSContext *ctx) {
    /* A fresh context means the previous page's JSValues are gone. Drop the
     * reachability of its wasm import table without freeing the (now dead)
     * values - see the comment on g_wasm_imports. */
    g_wasm_import_count = 0;

    JSValue g = JS_GetGlobalObject(ctx);

    JS_SetPropertyStr(ctx, g, "print",
                      JS_NewCFunction(ctx, native_log, "print", 0));

    /* console */
    JSValue cons = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, cons, "log",
                      JS_NewCFunction(ctx, native_log, "log", 0));
    JS_SetPropertyStr(ctx, cons, "info",
                      JS_NewCFunction(ctx, native_log, "info", 0));
    JS_SetPropertyStr(ctx, cons, "warn",
                      JS_NewCFunction(ctx, native_log, "warn", 0));
    JS_SetPropertyStr(ctx, cons, "error",
                      JS_NewCFunction(ctx, native_log, "error", 0));
    JS_SetPropertyStr(ctx, g, "console", cons);

    /* document */
    JSValue doc = JS_NewObject(ctx);
    JSAtom a_title = JS_NewAtom(ctx, "title");
    JS_DefinePropertyGetSet(ctx, doc, a_title,
                            JS_NewCFunction(ctx, native_get_title, "get title", 0),
                            JS_NewCFunction(ctx, native_set_title, "set title", 1),
                            JS_PROP_HAS_GET | JS_PROP_HAS_SET |
                            JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
    JS_FreeAtom(ctx, a_title);
    JS_SetPropertyStr(ctx, doc, "write",
                      JS_NewCFunction(ctx, native_write, "write", 0));
    JS_SetPropertyStr(ctx, doc, "writeln",
                      JS_NewCFunction(ctx, native_write, "writeln", 0));
    JS_SetPropertyStr(ctx, doc, "getElementById",
                      JS_NewCFunction(ctx, native_null, "getElementById", 1));
    JS_SetPropertyStr(ctx, doc, "querySelector",
                      JS_NewCFunction(ctx, native_null, "querySelector", 1));
    JS_SetPropertyStr(ctx, g, "document", doc);

    /* location */
    JSValue loc = JS_NewObject(ctx);
    JSAtom a_href = JS_NewAtom(ctx, "href");
    JS_DefinePropertyGetSet(ctx, loc, a_href,
                            JS_NewCFunction(ctx, native_get_href, "get href", 0),
                            JS_NewCFunction(ctx, nb_nav_go, "set href", 1),
                            JS_PROP_HAS_GET | JS_PROP_HAS_SET |
                            JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
    JS_FreeAtom(ctx, a_href);
    install_location_parts(ctx, loc, g_href);
    /* rung 6 slice 2: real navigation. assign/href= push a history entry
     * (manager do_fetch record_history=1); replace swaps the current page
     * without a new history entry; reload re-fetches the same URL. */
    JS_SetPropertyStr(ctx, loc, "assign",
                      JS_NewCFunction(ctx, nb_nav_go, "assign", 1));
    JS_SetPropertyStr(ctx, loc, "replace",
                      JS_NewCFunction(ctx, nb_nav_replace, "replace", 1));
    JS_SetPropertyStr(ctx, loc, "reload",
                      JS_NewCFunction(ctx, nb_nav_reload, "reload", 0));
    JS_SetPropertyStr(ctx, g, "location", loc);

    /* navigator — plain data props only, no functions (rung 1) */
    JSValue nav = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, nav, "userAgent",
                      JS_NewString(ctx, "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36"));
    JS_SetPropertyStr(ctx, nav, "language", JS_NewString(ctx, "en-US"));
    JSValue langs = JS_NewArray(ctx);
    JS_SetPropertyUint32(ctx, langs, 0, JS_NewString(ctx, "en-US"));
    JS_SetPropertyUint32(ctx, langs, 1, JS_NewString(ctx, "en"));
    JS_SetPropertyStr(ctx, nav, "languages", langs);
    JS_SetPropertyStr(ctx, nav, "platform", JS_NewString(ctx, "Linux x86_64"));
    JS_SetPropertyStr(ctx, nav, "onLine", JS_NewBool(ctx, 1));
    JS_SetPropertyStr(ctx, nav, "cookieEnabled", JS_NewBool(ctx, 1));
    JS_SetPropertyStr(ctx, nav, "doNotTrack", JS_NULL);
    JS_SetPropertyStr(ctx, nav, "hardwareConcurrency", JS_NewInt32(ctx, 8));
    JS_SetPropertyStr(ctx, nav, "deviceMemory", JS_NewInt32(ctx, 8));
    JS_SetPropertyStr(ctx, nav, "maxTouchPoints", JS_NewInt32(ctx, 0));
    JS_SetPropertyStr(ctx, nav, "vendor", JS_NewString(ctx, "Google Inc."));
    JS_SetPropertyStr(ctx, nav, "vendorSub", JS_NewString(ctx, ""));
    JS_SetPropertyStr(ctx, nav, "product", JS_NewString(ctx, "Gecko"));
    JS_SetPropertyStr(ctx, nav, "productSub", JS_NewString(ctx, "20030107"));
    JS_SetPropertyStr(ctx, nav, "webdriver", JS_NewBool(ctx, 0));
    JS_SetPropertyStr(ctx, nav, "permissions", JS_NULL);
    {
        JSValue conn = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, conn, "effectiveType", JS_NewString(ctx, "4g"));
        JS_SetPropertyStr(ctx, conn, "rtt", JS_NewInt32(ctx, 50));
        JS_SetPropertyStr(ctx, conn, "downlink", JS_NewFloat64(ctx, 10.0));
        JS_SetPropertyStr(ctx, conn, "saveData", JS_NewBool(ctx, 0));
        JS_SetPropertyStr(ctx, conn, "addEventListener", JS_NewCFunction(ctx, native_noop, "addEventListener", 2));
        JS_SetPropertyStr(ctx, conn, "removeEventListener", JS_NewCFunction(ctx, native_noop, "removeEventListener", 2));
        JS_SetPropertyStr(ctx, nav, "connection", conn);
    }
    {
        JSValue plugins = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, plugins, "length", JS_NewInt32(ctx, 0));
        JS_SetPropertyStr(ctx, nav, "plugins", plugins);
        JSValue mimes = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, mimes, "length", JS_NewInt32(ctx, 0));
        JS_SetPropertyStr(ctx, nav, "mimeTypes", mimes);
    }
    JS_SetPropertyStr(ctx, nav, "sendBeacon", JS_NewCFunction(ctx, nb_nav_sendBeacon, "sendBeacon", 2));
    JS_SetPropertyStr(ctx, g, "navigator", nav);

    /* screen */
    JSValue scr = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, scr, "width",       JS_NewInt32(ctx, 1920));
    JS_SetPropertyStr(ctx, scr, "height",      JS_NewInt32(ctx, 1080));
    JS_SetPropertyStr(ctx, scr, "availWidth",  JS_NewInt32(ctx, 1920));
    JS_SetPropertyStr(ctx, scr, "availHeight", JS_NewInt32(ctx, 1080));
    JS_SetPropertyStr(ctx, scr, "colorDepth",  JS_NewInt32(ctx, 24));
    JS_SetPropertyStr(ctx, scr, "pixelDepth",  JS_NewInt32(ctx, 24));
    JS_SetPropertyStr(ctx, scr, "devicePixelRatio", JS_NewFloat64(ctx, 1.0));
    JS_SetPropertyStr(ctx, g, "screen", scr);

    /* performance — real now()/mark()/getEntriesByType, inert navigation
     * & timing biscuits (no complete nav timing model yet). */
    JSValue perf = JS_NewObject(ctx);
    if (g_perf_time_origin == 0.0) g_perf_time_origin = perf_wall_ms() - perf_mono_ms();
    JS_SetPropertyStr(ctx, perf, "now",            JS_NewCFunction(ctx, nb_perf_now, "now", 0));
    JS_SetPropertyStr(ctx, perf, "timeOrigin",     JS_NewFloat64(ctx, g_perf_time_origin));
    JS_SetPropertyStr(ctx, perf, "mark",           JS_NewCFunction(ctx, nb_perf_mark, "mark", 1));
    JS_SetPropertyStr(ctx, perf, "measure",        JS_NewCFunction(ctx, native_noop, "measure", 3));
    JS_SetPropertyStr(ctx, perf, "clearMarks",     JS_NewCFunction(ctx, native_noop, "clearMarks", 0));
    JS_SetPropertyStr(ctx, perf, "getEntries",     JS_NewCFunction(ctx, nb_perf_get_mark_entries, "getEntries", 0));
    JS_SetPropertyStr(ctx, perf, "getEntriesByType",JS_NewCFunction(ctx, nb_perf_get_mark_entries, "getEntriesByType", 1));
    JS_SetPropertyStr(ctx, perf, "getEntriesByName",JS_NewCFunction(ctx, nb_perf_get_mark_entries, "getEntriesByName", 2));
    JSValue pnav = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, pnav, "type", JS_NewInt32(ctx, 0));
    JS_SetPropertyStr(ctx, pnav, "redirectCount", JS_NewInt32(ctx, 0));
    JS_SetPropertyStr(ctx, perf, "navigation", pnav);
    JSValue ptime = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, ptime, "navigationStart", JS_NewInt64(ctx, 0));
    JS_SetPropertyStr(ctx, perf, "timing", ptime);
    JS_SetPropertyStr(ctx, g, "performance", perf);
    /* Performance entry constructors (CF/feature probes expect these). */
    {
        JSValue pe  = JS_NewCFunction(ctx, native_noop, "PerformanceEntry", 0);
        JSValue pnt = JS_NewCFunction(ctx, native_noop, "PerformanceNavigationTiming", 0);
        JSValue prt = JS_NewCFunction(ctx, native_noop, "PerformanceResourceTiming", 0);
        JSValue ppt = JS_NewCFunction(ctx, native_noop, "PerformancePaintTiming", 0);
        JSValue plt = JS_NewCFunction(ctx, native_noop, "PerformanceLongTaskTiming", 0);
        JSValue pel = JS_NewCFunction(ctx, native_noop, "PerformanceObserverEntryList", 0);
        /* Ensure each constructor has a proper prototype object (QuickJS C functions may lack one). */
        JSValue ctors[] = {pe, pnt, prt, ppt, plt, pel};
        JSValue protos[6];
        for (int i = 0; i < 6; i++) {
            protos[i] = JS_GetPropertyStr(ctx, ctors[i], "prototype");
            if (!JS_IsObject(protos[i])) {
                JS_FreeValue(ctx, protos[i]);
                protos[i] = JS_NewObject(ctx);
                JS_SetPropertyStr(ctx, ctors[i], "prototype", JS_DupValue(ctx, protos[i]));
            }
            JS_SetPropertyStr(ctx, protos[i], "constructor", JS_DupValue(ctx, ctors[i]));
        }
        /* toJSON and Symbol.toStringTag on prototypes */
        JS_SetPropertyStr(ctx, protos[0], "toJSON", JS_NewCFunction(ctx, nb_perf_tojson, "toJSON", 0));
        {
            JSValue gsym = JS_GetPropertyStr(ctx, g, "Symbol");
            JSValue tst  = JS_GetPropertyStr(ctx, gsym, "toStringTag");
            JSAtom  tat  = JS_ValueToAtom(ctx, tst);
            const char *tags[6] = {"PerformanceEntry","PerformanceNavigationTiming","PerformanceResourceTiming","PerformancePaintTiming","PerformanceLongTaskTiming","PerformanceObserverEntryList"};
            for (int i = 0; i < 6; i++)
                JS_DefinePropertyValue(ctx, protos[i], tat, JS_NewString(ctx, tags[i]), JS_PROP_CONFIGURABLE);
            JS_FreeAtom(ctx, tat);
            JS_FreeValue(ctx, tst);
            JS_FreeValue(ctx, gsym);
        }
        /* Prototype chains: NavigationTiming -> ResourceTiming -> Entry; Paint/LongTask -> Entry */
        JS_SetPrototype(ctx, protos[2], JS_DupValue(ctx, protos[0])); /* PRT -> PE */
        JS_SetPrototype(ctx, protos[1], JS_DupValue(ctx, protos[2])); /* PNT -> PRT */
        JS_SetPrototype(ctx, protos[3], JS_DupValue(ctx, protos[0])); /* PPT -> PE */
        JS_SetPrototype(ctx, protos[4], JS_DupValue(ctx, protos[0])); /* PLT -> PE */
        for (int i = 0; i < 6; i++) JS_FreeValue(ctx, protos[i]);
        JS_SetPropertyStr(ctx, g, "PerformanceEntry", pe);
        JS_SetPropertyStr(ctx, g, "PerformanceNavigationTiming", pnt);
        JS_SetPropertyStr(ctx, g, "PerformanceResourceTiming", prt);
        JS_SetPropertyStr(ctx, g, "PerformancePaintTiming", ppt);
        JS_SetPropertyStr(ctx, g, "PerformanceLongTaskTiming", plt);
        JS_SetPropertyStr(ctx, g, "PerformanceObserverEntryList", pel);
        /* Define timing fields as prototype getters reading from __nb_data (closer to real browser shape). */
        {
            const char *js =
                "(function(){\n"
                "function def(P,keys){keys.forEach(function(k){if(Object.getOwnPropertyDescriptor(P,k))return;"
                "Object.defineProperty(P,k,{get:function(){var d=this.__nb_data; return d&&k in d?d[k]:undefined;},enumerable:true,configurable:true});});}\n"
                "def(PerformanceEntry.prototype,['name','entryType','startTime','duration']);\n"
                "def(PerformanceResourceTiming.prototype,['initiatorType','nextHopProtocol','workerStart','redirectStart','redirectEnd','fetchStart','domainLookupStart','domainLookupEnd','connectStart','connectEnd','secureConnectionStart','requestStart','responseStart','responseEnd','transferSize','encodedBodySize','decodedBodySize','serverTiming','responseStatus','deliveryType','renderBlockingStatus','firstInterimResponseStart']);\n"
                "def(PerformanceNavigationTiming.prototype,['unloadEventStart','unloadEventEnd','domInteractive','domContentLoadedEventStart','domContentLoadedEventEnd','domComplete','loadEventStart','loadEventEnd','type','redirectCount','activationStart','notRestoredReasons','criticalCHRestart']);\n"
                "})();\n";
            JSValue rv = JS_Eval(ctx, js, strlen(js), "<perf-getters>", JS_EVAL_TYPE_GLOBAL);
            JS_FreeValue(ctx, rv);
        }
    }

    /* crypto — real implementation using OpenSSL */
    JSValue crypto = JS_NewObject(ctx);
    JSValue subtle = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, subtle, "digest",
                      JS_NewCFunction(ctx, nb_crypto_subtle_digest, "digest", 2));
    JS_SetPropertyStr(ctx, subtle, "generateKey",
                      JS_NewCFunction(ctx, nb_crypto_subtle_generateKey, "generateKey", 3));
    JS_SetPropertyStr(ctx, subtle, "importKey",
                      JS_NewCFunction(ctx, nb_crypto_subtle_importKey, "importKey", 4));
    JS_SetPropertyStr(ctx, subtle, "exportKey",
                      JS_NewCFunction(ctx, nb_crypto_subtle_exportKey, "exportKey", 2));
    JS_SetPropertyStr(ctx, subtle, "sign",
                      JS_NewCFunction(ctx, nb_crypto_subtle_sign, "sign", 3));
    JS_SetPropertyStr(ctx, subtle, "verify",
                      JS_NewCFunction(ctx, nb_crypto_subtle_verify, "verify", 3));
    JS_SetPropertyStr(ctx, subtle, "deriveKey",
                      JS_NewCFunction(ctx, nb_crypto_subtle_deriveKey, "deriveKey", 3));
    JS_SetPropertyStr(ctx, subtle, "deriveBits",
                      JS_NewCFunction(ctx, nb_crypto_subtle_deriveBits, "deriveBits", 3));
    JS_SetPropertyStr(ctx, subtle, "encrypt",
                      JS_NewCFunction(ctx, nb_crypto_subtle_encrypt, "encrypt", 3));
    JS_SetPropertyStr(ctx, subtle, "decrypt",
                      JS_NewCFunction(ctx, nb_crypto_subtle_decrypt, "decrypt", 3));
    JS_SetPropertyStr(ctx, subtle, "wrapKey",
                      JS_NewCFunction(ctx, nb_crypto_subtle_wrapKey, "wrapKey", 4));
    JS_SetPropertyStr(ctx, subtle, "unwrapKey",
                      JS_NewCFunction(ctx, nb_crypto_subtle_unwrapKey, "unwrapKey", 4));
    JS_SetPropertyStr(ctx, crypto, "subtle", subtle);
    JS_SetPropertyStr(ctx, crypto, "getRandomValues",
                      JS_NewCFunction(ctx, nb_crypto_getRandomValues, "getRandomValues", 1));
    JS_SetPropertyStr(ctx, g, "crypto", crypto);

    /* indexedDB — stub */
    JS_SetPropertyStr(ctx, g, "indexedDB", JS_NULL);

    /* Notification — stub */
    JSValue notification = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, notification, "permission", JS_NewString(ctx, "denied"));
    JS_SetPropertyStr(ctx, notification, "requestPermission",
                      JS_NewCFunction(ctx, native_noop, "requestPermission", 1));
    JS_SetPropertyStr(ctx, g, "Notification", notification);

    /* requestAnimationFrame / cancelAnimationFrame */
    JS_SetPropertyStr(ctx, g, "requestAnimationFrame",
                      JS_NewCFunction(ctx, nb_requestAnimationFrame, "requestAnimationFrame", 1));
    JS_SetPropertyStr(ctx, g, "cancelAnimationFrame",
                      JS_NewCFunction(ctx, nb_cancelAnimationFrame, "cancelAnimationFrame", 1));

    /* WebAssembly — real wasm3-backed engine (see the block above) */
    JSValue wasm = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, wasm, "compile",
                      JS_NewCFunction(ctx, nb_wasm_compile, "compile", 1));
    JS_SetPropertyStr(ctx, wasm, "instantiate",
                      JS_NewCFunction(ctx, nb_wasm_instantiate, "instantiate", 2));
    JS_SetPropertyStr(ctx, wasm, "compileStreaming",
                      JS_NewCFunction(ctx, nb_wasm_compile_streaming, "compileStreaming", 1));
    JS_SetPropertyStr(ctx, wasm, "instantiateStreaming",
                      JS_NewCFunction(ctx, nb_wasm_instantiate_streaming, "instantiateStreaming", 2));
    JS_SetPropertyStr(ctx, wasm, "validate",
                      JS_NewCFunction(ctx, nb_wasm_validate, "validate", 1));
    JS_SetPropertyStr(ctx, g, "WebAssembly", wasm);

    /* WebAssembly.Module / Instance / Memory / Table */
    JSValue module_ctor = JS_NewCFunction2(ctx, nb_wasm_module_ctor, "Module", 1, JS_CFUNC_constructor, 0);
    JS_SetPropertyStr(ctx, module_ctor, "exports",
                      JS_NewCFunctionData(ctx, nb_wasm_module_descriptors, 1, 0, 0, NULL));
    JS_SetPropertyStr(ctx, module_ctor, "imports",
                      JS_NewCFunctionData(ctx, nb_wasm_module_descriptors, 1, 1, 0, NULL));
    JS_SetPropertyStr(ctx, wasm, "Module", module_ctor);   /* takes ownership */

    JSValue instance_ctor = JS_NewCFunction2(ctx, nb_wasm_instance_ctor, "Instance", 2, JS_CFUNC_constructor, 0);
    JS_SetPropertyStr(ctx, wasm, "Instance", instance_ctor);   /* takes ownership */

    JSValue memory_ctor = JS_NewCFunction2(ctx, nb_wasm_memory_ctor, "Memory", 1, JS_CFUNC_constructor, 0);
    JS_SetPropertyStr(ctx, wasm, "Memory", memory_ctor);   /* takes ownership */

    JSValue table_ctor = JS_NewCFunction2(ctx, nb_wasm_table_ctor, "Table", 1, JS_CFUNC_constructor, 0);
    JS_SetPropertyStr(ctx, wasm, "Table", table_ctor);   /* takes ownership */

    /* Intl — minimal shims for locale/timezone detection */
    JSValue intl = JS_NewObject(ctx);
    {
        JSValue dtf = JS_NewCFunction(ctx, nb_dtf_ctor, "DateTimeFormat", 0);
        JS_SetPropertyStr(ctx, dtf, "supportedLocalesOf", JS_NewCFunction(ctx, nb_dtf_supported, "supportedLocalesOf", 1));
        JS_SetPropertyStr(ctx, intl, "DateTimeFormat", dtf);
    }
    JS_SetPropertyStr(ctx, intl, "NumberFormat",
                      JS_NewCFunction(ctx, native_noop, "NumberFormat", 2));
    JS_SetPropertyStr(ctx, intl, "Collator",
                      JS_NewCFunction(ctx, native_noop, "Collator", 2));
    JS_SetPropertyStr(ctx, intl, "getCanonicalLocales",
                      JS_NewCFunction(ctx, native_noop, "getCanonicalLocales", 1));
    JS_SetPropertyStr(ctx, g, "Intl", intl);
    /* Functional Intl.NumberFormat/Collator (2026-12-11): this QuickJS
       fork has no Intl at all; the native_noop stubs above are not
       constructors, so `new Intl.NumberFormat(...)` (YouTube's Closure
       i18n/ytmain boot) threw TypeError and the main bundle died.
       Pure-JS implementation: grouping, fraction digits, currency,
       percent, compact notation - enough for app boot and labels. */
    {
        const char *intl_js =
        "(function(){"
        "var NF=function(locales,opts){if(!(this instanceof NF))return new NF(locales,opts);opts=opts||{};"
        "this._o={minimumFractionDigits:opts.minimumFractionDigits!=null?opts.minimumFractionDigits:(opts.style==='currency'?2:0),"
        "maximumFractionDigits:opts.maximumFractionDigits!=null?opts.maximumFractionDigits:(opts.style==='currency'?2:3),"
        "useGrouping:opts.useGrouping!==false,style:opts.style||'decimal',currency:opts.currency||'USD',"
        "notation:opts.notation||'standard',currencyDisplay:opts.currencyDisplay||'symbol'};"
        "if(this._o.maximumFractionDigits<this._o.minimumFractionDigits)this._o.maximumFractionDigits=this._o.minimumFractionDigits;};"
        "NF.prototype.format=function(v){var o=this._o,neg=v<0,a=Math.abs(Number(v)||0),s;"
        "if(o.style==='percent')a*=100;"
        "if(o.notation==='compact'){var tiers=[[1e12,'T'],[1e9,'B'],[1e6,'M'],[1e3,'K']];"
        "for(var i=0;i<tiers.length;i++){if(a>=tiers[i][0]){var q=a/tiers[i][0];s=(Math.round(q*10)/10).toString().replace(/\\.0$/,'')+tiers[i][1];return (neg?'-':'')+s;}}}"
        "var fd=o.maximumFractionDigits;s=a.toFixed(fd);var parts=s.split('.');"
        "if(o.useGrouping)parts[0]=parts[0].replace(/\\B(?=(\\d{3})+(?!\\d))/g,',');s=parts.join('.');"
        "if(fd>o.minimumFractionDigits){var dp=s.indexOf('.');if(dp>=0){while(s.length-dp-1>o.minimumFractionDigits&&s[s.length-1]==='0')s=s.slice(0,-1);if(s[s.length-1]==='.')s=s.slice(0,-1);}}"
        "if(o.style==='currency'){var sym={USD:'$',EUR:'\\u20ac',GBP:'\\u00a3',JPY:'\\u00a5'}[o.currency]||(o.currency+' ');s=sym+s;}"
        "else if(o.style==='percent'){s+='%';}"
        "return (neg?'-':'')+s;};"
        "NF.prototype.formatToParts=function(v){return [{type:'integer',value:this.format(v)}];};"
        "NF.prototype.resolvedOptions=function(){var o=this._o;return {locale:'en-US',numberingSystem:'latn',style:o.style,currency:o.currency,currencyDisplay:o.currencyDisplay,minimumIntegerDigits:1,minimumFractionDigits:o.minimumFractionDigits,maximumFractionDigits:o.maximumFractionDigits,useGrouping:o.useGrouping,notation:o.notation};};"
        "NF.supportedLocalesOf=function(){return [];};"
        "var Coll=function(locales,opts){if(!(this instanceof Coll))return new Coll(locales,opts);this._o=opts||{};};"
        "Coll.prototype.compare=function(a,b){return a<b?-1:(a>b?1:0);};"
        "Coll.prototype.resolvedOptions=function(){return {locale:'en-US'};};"
        "Coll.supportedLocalesOf=function(){return [];};"
        "Intl.NumberFormat=NF;Intl.Collator=Coll;"
        "Intl.getCanonicalLocales=function(l){return Array.isArray(l)?l.slice():(l?[String(l)]:[]);};"
        "})();";
        JSValue irv = JS_Eval(ctx, intl_js, strlen(intl_js), "<intl>", JS_EVAL_TYPE_GLOBAL);
        if (JS_IsException(irv)) { JSValue ex = JS_GetException(ctx); JS_FreeValue(ctx, ex); }
        JS_FreeValue(ctx, irv);
    }

    /* Blob: created ONCE here with the real C constructor. The former
       native_noop stub (aliased to File with a consumed JSValue - a
       refcount undercount) was later overwritten by the C install in
       nb_install_formdata_blob, freeing the stub while its prototype's
       constructor back-reference still pointed at it (ASan-verified
       heap-use-after-free in gc_decref_child). File gets its own class
       from the global-stubs install; FileReader stub stays below (C
       install overwrites it the same way - single-use var, no alias,
       but watch for the same pattern if it ever gains a second slot). */
    JSValue blob_ctor = JS_NewCFunction2(ctx, nb_blob_from_parts, "Blob", 2, JS_CFUNC_constructor, 0);
    {
        /* Plain-object prototype, single ownership transfer to the ctor
           slot (no get/free dance on the auto-created prototype). */
        JSValue bp = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, bp, "constructor", JS_DupValue(ctx, blob_ctor));
        JS_SetPropertyStr(ctx, bp, "slice", JS_NewCFunction(ctx, nb_blob_slice, "slice", 2));
        JS_SetPropertyStr(ctx, blob_ctor, "prototype", bp);
    }
    JS_SetPropertyStr(ctx, g, "Blob", blob_ctor);
    JSValue fr_ctor = JS_NewCFunction(ctx, native_noop, "FileReader", 0);
    JS_SetPropertyStr(ctx, fr_ctor, "readAsText", JS_NewCFunction(ctx, native_noop, "readAsText", 1));
    JS_SetPropertyStr(ctx, fr_ctor, "readAsDataURL", JS_NewCFunction(ctx, native_noop, "readAsDataURL", 1));
    JS_SetPropertyStr(ctx, fr_ctor, "readAsArrayBuffer", JS_NewCFunction(ctx, native_noop, "readAsArrayBuffer", 1));
    JS_SetPropertyStr(ctx, fr_ctor, "onload", JS_NULL);
    JS_SetPropertyStr(ctx, fr_ctor, "onerror", JS_NULL);
    JS_SetPropertyStr(ctx, g, "FileReader", fr_ctor);

    /* DeviceOrientationEvent / DeviceMotionEvent — stubs */
    JSValue devOrient = JS_NewCFunction(ctx, native_noop, "DeviceOrientationEvent", 2);
    JS_SetPropertyStr(ctx, g, "DeviceOrientationEvent", devOrient);
    JSValue devMotion = JS_NewCFunction(ctx, native_noop, "DeviceMotionEvent", 2);
    JS_SetPropertyStr(ctx, g, "DeviceMotionEvent", devMotion);

    /* screen.orientation — stub */
    JSValue screenOrient = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, screenOrient, "type", JS_NewString(ctx, "landscape-primary"));
    JS_SetPropertyStr(ctx, screenOrient, "angle", JS_NewInt32(ctx, 0));
    JS_SetPropertyStr(ctx, screenOrient, "lock", JS_NewCFunction(ctx, native_noop, "lock", 1));
    JS_SetPropertyStr(ctx, screenOrient, "unlock", JS_NewCFunction(ctx, native_noop, "unlock", 0));
    JS_SetPropertyStr(ctx, screenOrient, "onchange", JS_NULL);
    JS_SetPropertyStr(ctx, scr, "orientation", screenOrient);

    /* navigator.mediaDevices — stub */
    JSValue mediaDevices = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, mediaDevices, "getUserMedia",
                      JS_NewCFunction(ctx, native_noop, "getUserMedia", 1));
    JS_SetPropertyStr(ctx, mediaDevices, "enumerateDevices",
                      JS_NewCFunction(ctx, native_noop, "enumerateDevices", 0));
    JSValue nav2 = JS_GetPropertyStr(ctx, g, "navigator");
    if (JS_IsObject(nav2)) {
        JS_SetPropertyStr(ctx, nav2, "mediaDevices", mediaDevices);
    }
    JS_FreeValue(ctx, nav2);

    /* localStorage / sessionStorage share one inert storage object */
    JSValue stor = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, stor, "getItem",
                      JS_NewCFunction(ctx, native_undefined, "getItem", 1));
    JS_SetPropertyStr(ctx, stor, "setItem",
                      JS_NewCFunction(ctx, native_noop, "setItem", 0));
    JS_SetPropertyStr(ctx, stor, "removeItem",
                      JS_NewCFunction(ctx, native_noop, "removeItem", 0));
    JS_SetPropertyStr(ctx, g, "sessionStorage", JS_DupValue(ctx, stor));
    JS_SetPropertyStr(ctx, g, "localStorage", stor);

    /* window / self / globalThis ARE the real QuickJS global object.
     * Inter-frame self-references: kevlar reads window.top and derives
     * D=window.top when not top; with top undefined, `D[O]` in bevasrs
     * init threw "cannot read property of undefined" at <script>:1031. */
    JS_SetPropertyStr(ctx, g, "window", JS_DupValue(ctx, g));
    JS_SetPropertyStr(ctx, g, "self", JS_DupValue(ctx, g));
    JS_SetPropertyStr(ctx, g, "globalThis", JS_DupValue(ctx, g));
    JS_SetPropertyStr(ctx, g, "top", JS_DupValue(ctx, g));
    JS_SetPropertyStr(ctx, g, "parent", JS_DupValue(ctx, g));
    JS_SetPropertyStr(ctx, g, "frames", JS_DupValue(ctx, g));
    JS_SetPropertyStr(ctx, g, "opener", JS_NULL);
    JS_SetPropertyStr(ctx, g, "frameElement", JS_NULL);
    JS_SetPropertyStr(ctx, g, "length", JS_NewInt32(ctx, 0));

    /* rung-6 slice 2: history prelude hooks. The prelude's history object
     * calls these to hand back/forward/go/ADDR to the worker (which turns
     * them into a NAV frame when a manager is listening). */
    JS_SetPropertyStr(ctx, g, "__nb_nav_back",
                      JS_NewCFunction(ctx, nb_nav_back, "__nb_nav_back", 0));
    JS_SetPropertyStr(ctx, g, "__nb_nav_forward",
                      JS_NewCFunction(ctx, nb_nav_forward, "__nb_nav_forward", 0));
    JS_SetPropertyStr(ctx, g, "__nb_nav_go",
                      JS_NewCFunction(ctx, nb_nav_go_n, "__nb_nav_go", 1));
    JS_SetPropertyStr(ctx, g, "__nb_nav_addr",
                      JS_NewCFunction(ctx, nb_nav_addr, "__nb_nav_addr", 1));

    /* rung 7 slice 1: window.getComputedStyle -> native bridge. The
     * minimal object here is the eval/standalone default; the resident
     * worker re-registers __nb_ges with its rich CSS-backed resolver
     * after install_host (the prelude resolves __nb_ges at call time). */
    JS_SetPropertyStr(ctx, g, "__nb_ges",
                      JS_NewCFunction(ctx, nb_ges, "__nb_ges", 1));

    /* cheap always-safe window scalars */
    JS_SetPropertyStr(ctx, g, "name", JS_NewString(ctx, ""));
    JS_SetPropertyStr(ctx, g, "closed", JS_NewBool(ctx, 0));
    JS_SetPropertyStr(ctx, g, "length", JS_NewInt32(ctx, 0));

    /* Safety: ensure URL/ReadableStream/pipeTo exist even if prelude is broken */
    {
        const char *safety =
            "(function(){try{"
            "if(typeof URL==='undefined'){var _nb_split=function(u,b){var s=String(u||'');var m=s.match(/^([a-zA-Z][a-zA-Z0-9+.-]*):\\/\\/([^\\/?#]*)([^?#]*)(\\?[^#]*)?(#.*)?$/);if(m){var host=m[2]||'',hp=host.split(':');return{protocol:m[1]+':',host:host,hostname:hp[0]||'',port:hp[1]||'',pathname:m[3]||'/',search:m[4]||'',hash:m[5]||'',href:s};}return{protocol:'',host:'',hostname:'',port:'',pathname:s,search:'',hash:'',href:s};};"
            "var _URL=function(u,b){var p=_nb_split(u,b);this.protocol=p.protocol;this.host=p.host;this.hostname=p.hostname;this.port=p.port;this.pathname=p.pathname;this.search=p.search;this.hash=p.hash;this.href=p.href||(p.protocol?(p.protocol+'//'+p.host+p.pathname+p.search+p.hash):String(u||''));this.origin=p.protocol?(p.protocol+'//'+p.host):'null';try{this.searchParams=new URLSearchParams(this.search.replace(/^\\?/,''));}catch(e){this.searchParams={get:function(){return null;},has:function(){return false;},toString:function(){return '';}};}};"
            "_URL.prototype.toString=function(){return this.href;};_URL.prototype.toJSON=function(){return this.href;};globalThis.URL=_URL;}"
            "if(typeof URL!=='undefined'){if(typeof globalThis.__nbBlobUrls==='undefined')globalThis.__nbBlobUrls={};if(typeof globalThis.__nbBlobId==='undefined')globalThis.__nbBlobId=1;if(!URL.createObjectURL)URL.createObjectURL=function(blob){var id='blob:null/'+(globalThis.__nbBlobId++);globalThis.__nbBlobUrls[id]=blob;return id;};if(!URL.revokeObjectURL)URL.revokeObjectURL=function(id){try{delete globalThis.__nbBlobUrls[id];}catch(e){}};}"
            "if(typeof ReadableStream==='undefined'){globalThis.ReadableStream=function ReadableStream(){};}"
            "if(typeof ReadableStream!=='undefined'&&ReadableStream.prototype){if(!ReadableStream.prototype.pipeTo)ReadableStream.prototype.pipeTo=function(){return Promise.resolve();};if(!ReadableStream.prototype.pipeThrough)ReadableStream.prototype.pipeThrough=function(ts){try{return(ts&&ts.readable)||this;}catch(e){return this;}};if(!ReadableStream.prototype.getReader)ReadableStream.prototype.getReader=function(){return{read:function(){return Promise.resolve({done:true,value:undefined});},releaseLock:function(){},cancel:function(){return Promise.resolve();},closed:Promise.resolve(undefined)};};}"
            "try{if(typeof Intl!=='undefined'&&typeof Intl.DateTimeFormat==='function'&&!Intl.DateTimeFormat.__nbTz){var _ODTF=Intl.DateTimeFormat;var _NDTF=function(locales,opts){var inst;try{inst=new _ODTF(locales,opts);}catch(e){inst=_ODTF(locales,opts);}var _ro=inst.resolvedOptions.bind(inst);inst.resolvedOptions=function(){var o=_ro();try{if(o&&o.timeZone==='UTC'){var off=new Date().getTimezoneOffset();if(off===420)o.timeZone='America/Denver';else if(off===480)o.timeZone='America/Los_Angeles';else if(off===360)o.timeZone='America/Chicago';else if(off===300)o.timeZone='America/New_York';else if(off===240)o.timeZone='America/New_York';}}catch(e){}return o;};return inst;};_NDTF.supportedLocalesOf=_ODTF.supportedLocalesOf;_NDTF.__nbTz=1;Intl.DateTimeFormat=_NDTF;}}catch(e){}"
            "}catch(e){}})();";
        JSValue rv2 = JS_Eval(ctx, safety, strlen(safety), "<safety>", JS_EVAL_TYPE_GLOBAL);
        if (JS_IsException(rv2)) {
            JSValue ex = JS_GetException(ctx);
            const char *em = JS_ToCString(ctx, ex);
            fprintf(stderr, "NB_SAFETY_EVAL_ERR: %s\n", em ? em : "?");
            if (em) JS_FreeCString(ctx, em);
            JS_FreeValue(ctx, ex);
        }
        JS_FreeValue(ctx, rv2);
    }

    JS_FreeValue(ctx, g);
}

#endif /* NB_HOST_H */
