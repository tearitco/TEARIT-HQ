/* nb_worker_install_events_timers.c - global event/timer/install helper (mechanical extract, single-TU include) */
static JSValue nb_stub_eventsource_ctor(JSContext *ctx, JSValueConst new_target, int argc, JSValueConst *argv) {
    (void)new_target;
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "readyState", JS_NewInt32(ctx, 2));
    JS_SetPropertyStr(ctx, o, "url", argc > 0 ? JS_DupValue(ctx, argv[0]) : JS_NewString(ctx, ""));
    JS_SetPropertyStr(ctx, o, "withCredentials", JS_NewBool(ctx, 0));
    JS_SetPropertyStr(ctx, o, "onopen", JS_NULL);
    JS_SetPropertyStr(ctx, o, "onmessage", JS_NULL);
    JS_SetPropertyStr(ctx, o, "onerror", JS_NULL);
    JS_SetPropertyStr(ctx, o, "close", JS_NewCFunction(ctx, native_noop, "close", 0));
    JS_SetPropertyStr(ctx, o, "addEventListener", JS_NewCFunction(ctx, native_noop, "addEventListener", 2));
    JS_SetPropertyStr(ctx, o, "removeEventListener", JS_NewCFunction(ctx, native_noop, "removeEventListener", 2));
    return o;
}
static JSValue nb_stub_offscreen_canvas_ctor(JSContext *ctx, JSValueConst new_target, int argc, JSValueConst *argv) {
    (void)new_target;
    int32_t w = 0, h = 0;
    if (argc > 0) JS_ToInt32(ctx, &w, argv[0]);
    if (argc > 1) JS_ToInt32(ctx, &h, argv[1]);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "width", JS_NewInt32(ctx, w));
    JS_SetPropertyStr(ctx, o, "height", JS_NewInt32(ctx, h));
    JS_SetPropertyStr(ctx, o, "getContext", JS_NewCFunction(ctx, (JSCFunction *)native_noop, "getContext", 1));
    return o;
}
static JSValue nb_stub_websocket_ctor(JSContext *ctx, JSValueConst new_target, int argc, JSValueConst *argv) {
    (void)new_target;
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "url", argc > 0 ? JS_DupValue(ctx, argv[0]) : JS_NewString(ctx, ""));
    JS_SetPropertyStr(ctx, o, "readyState", JS_NewInt32(ctx, 3));
    JS_SetPropertyStr(ctx, o, "bufferedAmount", JS_NewInt32(ctx, 0));
    JS_SetPropertyStr(ctx, o, "extensions", JS_NewString(ctx, ""));
    JS_SetPropertyStr(ctx, o, "protocol", JS_NewString(ctx, ""));
    JS_SetPropertyStr(ctx, o, "binaryType", JS_NewString(ctx, "blob"));
    JS_SetPropertyStr(ctx, o, "onopen", JS_NULL);
    JS_SetPropertyStr(ctx, o, "onmessage", JS_NULL);
    JS_SetPropertyStr(ctx, o, "onerror", JS_NULL);
    JS_SetPropertyStr(ctx, o, "onclose", JS_NULL);
    JS_SetPropertyStr(ctx, o, "close", JS_NewCFunction(ctx, native_noop, "close", 0));
    JS_SetPropertyStr(ctx, o, "send", JS_NewCFunction(ctx, native_noop, "send", 1));
    JS_SetPropertyStr(ctx, o, "addEventListener", JS_NewCFunction(ctx, native_noop, "addEventListener", 2));
    JS_SetPropertyStr(ctx, o, "removeEventListener", JS_NewCFunction(ctx, native_noop, "removeEventListener", 2));
    return o;
}
static JSValue nb_worker_post_to_main(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    /* Worker scope postMessage -> dispatch to main worker object's onmessage. */
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue main_w = JS_GetPropertyStr(ctx, g, "__nb_main_worker_obj");
    JS_FreeValue(ctx, g);
    if (JS_IsObject(main_w)) {
        JSValue onmsg = JS_GetPropertyStr(ctx, main_w, "onmessage");
        if (JS_IsFunction(ctx, onmsg)) {
            JSValue ev = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, ev, "data", argc > 0 ? JS_DupValue(ctx, argv[0]) : JS_NULL);
            JSValue r = JS_Call(ctx, onmsg, main_w, 1, (JSValueConst *)&ev);
            if (JS_IsException(r)) { JSValue ex = JS_GetException(ctx); JS_FreeValue(ctx, ex); }
            JS_FreeValue(ctx, r);
            JS_FreeValue(ctx, ev);
        }
        JS_FreeValue(ctx, onmsg);
    }
    JS_FreeValue(ctx, main_w);
    return JS_UNDEFINED;
}
static JSValue nb_worker_main_post(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    /* Main worker.postMessage -> dispatch to worker scope onmessage. */
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue scope = JS_GetPropertyStr(ctx, g, "__nb_worker_scope");
    JS_FreeValue(ctx, g);
    if (JS_IsObject(scope)) {
        JSValue onmsg = JS_GetPropertyStr(ctx, scope, "onmessage");
        if (JS_IsFunction(ctx, onmsg)) {
            JSValue ev = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, ev, "data", argc > 0 ? JS_DupValue(ctx, argv[0]) : JS_NULL);
            JSValue r = JS_Call(ctx, onmsg, scope, 1, (JSValueConst *)&ev);
            if (JS_IsException(r)) { JSValue ex = JS_GetException(ctx); JS_FreeValue(ctx, ex); }
            JS_FreeValue(ctx, r);
            JS_FreeValue(ctx, ev);
        }
        JS_FreeValue(ctx, onmsg);
    }
    JS_FreeValue(ctx, scope);
    return JS_UNDEFINED;
}
static JSValue nb_stub_worker_ctor(JSContext *ctx, JSValueConst new_target, int argc, JSValueConst *argv) {
    (void)new_target;
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "onmessage", JS_NULL);
    JS_SetPropertyStr(ctx, o, "onerror", JS_NULL);
    JS_SetPropertyStr(ctx, o, "terminate", JS_NewCFunction(ctx, native_noop, "terminate", 0));
    JS_SetPropertyStr(ctx, o, "postMessage", JS_NewCFunction(ctx, nb_worker_main_post, "postMessage", 1));
    JS_SetPropertyStr(ctx, o, "addEventListener", JS_NewCFunction(ctx, native_noop, "addEventListener", 2));
    JS_SetPropertyStr(ctx, o, "removeEventListener", JS_NewCFunction(ctx, native_noop, "removeEventListener", 2));

    const char *url = (argc > 0) ? JS_ToCString(ctx, argv[0]) : NULL;
    if (url && strncmp(url, "blob:", 5) == 0) {
        JSValue g = JS_GetGlobalObject(ctx);
        JSValue store = JS_GetPropertyStr(ctx, g, "__nbBlobUrls");
        JSValue blob = JS_IsObject(store) ? JS_GetPropertyStr(ctx, store, url) : JS_UNDEFINED;
        if (JS_IsObject(blob)) {
            JSValue bstr = JS_GetPropertyStr(ctx, blob, "__nb_bytes");
            size_t blen = 0;
            const char *bsrc = JS_ToCStringLen(ctx, &blen, bstr);
            fprintf(stderr, "DEBUG: blob worker %s (%zu bytes)\n", url, bsrc ? blen : (size_t)0);
            if (bsrc && blen > 0) {
                fprintf(stderr, "DEBUG: blob src preview: %.80s\n", bsrc);
                /* Minimal same-context worker shim: run blob code with worker scope. */
                JSValue scope = JS_NewObject(ctx);
                JS_SetPropertyStr(ctx, scope, "self", JS_DupValue(ctx, scope));
                JS_SetPropertyStr(ctx, scope, "onmessage", JS_NULL);
                JS_SetPropertyStr(ctx, scope, "onerror", JS_NULL);
                JS_SetPropertyStr(ctx, scope, "postMessage", JS_NewCFunction(ctx, nb_worker_post_to_main, "postMessage", 1));
                JS_SetPropertyStr(ctx, scope, "close", JS_NewCFunction(ctx, native_noop, "close", 0));
                JS_SetPropertyStr(ctx, scope, "addEventListener", JS_NewCFunction(ctx, native_noop, "addEventListener", 2));
                JS_SetPropertyStr(ctx, scope, "removeEventListener", JS_NewCFunction(ctx, native_noop, "removeEventListener", 2));
                JS_SetPropertyStr(ctx, g, "__nb_worker_scope", JS_DupValue(ctx, scope));
                JS_SetPropertyStr(ctx, g, "__nb_main_worker_obj", JS_DupValue(ctx, o));
                /* Eval blob in a function scope to avoid polluting globals. */
                const char *pre = "(function(){var self=globalThis.__nb_worker_scope;"
                                  "var postMessage=self.postMessage;"
                                  "var close=self.close;"
                                  "var addEventListener=function(t,f){self.addEventListener(t,f)};"
                                  "var removeEventListener=function(t,f){self.removeEventListener(t,f)};";
                const char *suf = "\n}).call(globalThis.__nb_worker_scope);";
                size_t plen = strlen(pre), slen = strlen(suf);
                char *wrap = (char *)malloc(plen + blen + slen + 1);
                if (wrap) {
                    memcpy(wrap, pre, plen);
                    memcpy(wrap + plen, bsrc, blen);
                    memcpy(wrap + plen + blen, suf, slen);
                    wrap[plen + blen + slen] = 0;
                    JSValue rv = JS_Eval(ctx, wrap, plen + blen + slen, url, JS_EVAL_TYPE_GLOBAL);
                    if (JS_IsException(rv)) {
                        JSValue ex = JS_GetException(ctx);
                        const char *es = JS_ToCString(ctx, ex);
                        fprintf(stderr, "DEBUG: blob worker eval err: %s\n", es ? es : "?");
                        if (es) JS_FreeCString(ctx, es);
                        JS_FreeValue(ctx, ex);
                    } else {
                        fprintf(stderr, "DEBUG: blob worker eval ok\n");
                    }
                    JS_FreeValue(ctx, rv);
                    free(wrap);
                }
                JS_FreeValue(ctx, scope);
            }
            if (bsrc) JS_FreeCString(ctx, bsrc);
            JS_FreeValue(ctx, bstr);
        } else {
            fprintf(stderr, "DEBUG: blob worker url not found: %s\n", url);
        }
        JS_FreeValue(ctx, blob);
        JS_FreeValue(ctx, store);
        JS_FreeValue(ctx, g);
    }
    if (url) JS_FreeCString(ctx, url);
    return o;
}
static JSValue nb_stub_rtc_ctor(JSContext *ctx, JSValueConst new_target, int argc, JSValueConst *argv) {
    (void)new_target; (void)argc; (void)argv;
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "localDescription", JS_NULL);
    JS_SetPropertyStr(ctx, o, "remoteDescription", JS_NULL);
    JS_SetPropertyStr(ctx, o, "signalingState", JS_NewString(ctx, "stable"));
    JS_SetPropertyStr(ctx, o, "iceConnectionState", JS_NewString(ctx, "new"));
    JS_SetPropertyStr(ctx, o, "connectionState", JS_NewString(ctx, "new"));
    JS_SetPropertyStr(ctx, o, "close", JS_NewCFunction(ctx, native_noop, "close", 0));
    JS_SetPropertyStr(ctx, o, "createOffer", JS_NewCFunction(ctx, _nb_promise_not_supported, "createOffer", 0));
    JS_SetPropertyStr(ctx, o, "createAnswer", JS_NewCFunction(ctx, _nb_promise_not_supported, "createAnswer", 0));
    JS_SetPropertyStr(ctx, o, "setLocalDescription", JS_NewCFunction(ctx, _nb_promise_not_supported, "setLocalDescription", 1));
    JS_SetPropertyStr(ctx, o, "setRemoteDescription", JS_NewCFunction(ctx, _nb_promise_not_supported, "setRemoteDescription", 1));
    JS_SetPropertyStr(ctx, o, "addIceCandidate", JS_NewCFunction(ctx, _nb_promise_not_supported, "addIceCandidate", 1));
    JS_SetPropertyStr(ctx, o, "createDataChannel", JS_NewCFunction(ctx, native_noop, "createDataChannel", 1));
    JS_SetPropertyStr(ctx, o, "addEventListener", JS_NewCFunction(ctx, native_noop, "addEventListener", 2));
    JS_SetPropertyStr(ctx, o, "removeEventListener", JS_NewCFunction(ctx, native_noop, "removeEventListener", 2));
    return o;
}
static void install_events_timers(JSContext *ctx) {
    g_perf_mark_hook = nb_po_on_mark;
    JSValue doc = get_global_attr(ctx, "document");
    JS_SetPropertyStr(ctx, doc, "addEventListener",
        JS_NewCFunction(ctx, nb_doc_addEventListener, "addEventListener", 2));
    JS_SetPropertyStr(ctx, doc, "removeEventListener",
        JS_NewCFunction(ctx, nb_doc_removeEventListener, "removeEventListener", 2));
    JS_SetPropertyStr(ctx, doc, "dispatchEvent",
        JS_NewCFunction(ctx, nb_doc_dispatchEvent, "dispatchEvent", 1));
    JS_SetPropertyStr(ctx, doc, "contains",
        JS_NewCFunction(ctx, nb_doc_contains, "contains", 1));
    for (int i = 0; ONPROPS[i]; i++) {
        char onname[64];
        snprintf(onname, sizeof(onname), "on%s", ONPROPS[i]);
        JSAtom key = JS_NewAtom(ctx, onname);
        JS_DefinePropertyGetSet(ctx, doc, key,
            JS_NewCFunctionMagic(ctx, nb_doc_onprop_get, onname, 0, JS_CFUNC_generic_magic, i),
            JS_NewCFunctionMagic(ctx, nb_doc_onprop_set, onname, 1, JS_CFUNC_generic_magic, i),
            JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
        JS_FreeAtom(ctx, key);
    }
    JS_FreeValue(ctx, doc);
    JSValue g = JS_GetGlobalObject(ctx);
    JS_SetPropertyStr(ctx, g, "__nb_sha1",   JS_NewCFunction(ctx, nb_sha1_native, "__nb_sha1", 1));
    JS_SetPropertyStr(ctx, g, "setTimeout",  JS_NewCFunction(ctx, nb_timer_setTimeout, "setTimeout", 2));
    JS_SetPropertyStr(ctx, g, "setInterval", JS_NewCFunction(ctx, nb_timer_setInterval, "setInterval", 2));
    JS_SetPropertyStr(ctx, g, "clearTimeout",  JS_NewCFunction(ctx, nb_timer_clearTimeout, "clearTimeout", 1));
    JS_SetPropertyStr(ctx, g, "clearInterval", JS_NewCFunction(ctx, nb_timer_clearInterval, "clearInterval", 1));
    JS_SetPropertyStr(ctx, g, "queueMicrotask", JS_NewCFunction(ctx, nb_queueMicrotask, "queueMicrotask", 1));
    JS_SetPropertyStr(ctx, g, "requestAnimationFrame", JS_NewCFunction(ctx, nb_raf, "requestAnimationFrame", 1));
    /* window.innerWidth is a VALUE in every browser, not a function. The
     * first version registered a native function here and
     * ""+window.innerWidth came back as "function innerWidth() { [native
     * code] }" - a stringified function where a number belongs, which
     * silently corrupts every page that does arithmetic on it. */
    JS_SetPropertyStr(ctx, g, "innerWidth", JS_NewFloat64(ctx, g_viewport_px));
    JS_SetPropertyStr(ctx, g, "innerHeight", JS_NewFloat64(ctx, g_viewport_h > 0.0 ? g_viewport_h : 600.0));
    JS_SetPropertyStr(ctx, g, "outerWidth", JS_NewFloat64(ctx, g_viewport_px));
    JS_SetPropertyStr(ctx, g, "outerHeight", JS_NewFloat64(ctx, g_viewport_h > 0.0 ? g_viewport_h : 600.0));
    JS_SetPropertyStr(ctx, g, "devicePixelRatio", JS_NewFloat64(ctx, 1.0));
    /* matchMedia: real evaluator (see nb_mq_*). The prelude used to install
     * a constant-false stub; that line is gone so this one is what pages see. */
    JS_SetPropertyStr(ctx, g, "matchMedia", JS_NewCFunction(ctx, nb_match_media, "matchMedia", 1));
    {
        JSAtom nm = JS_NewAtom(ctx, "scrollX");
        JS_DefinePropertyGetSet(ctx, g, nm, JS_NewCFunctionMagic(ctx, nb_win_scroll_get, "get scrollX", 0, JS_CFUNC_generic_magic, 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "scrollY");
        JS_DefinePropertyGetSet(ctx, g, nm, JS_NewCFunctionMagic(ctx, nb_win_scroll_get, "get scrollY", 0, JS_CFUNC_generic_magic, 1), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
        JS_FreeAtom(ctx, nm);
        /* Legacy aliases: pageYOffset is what most lazy loaders still read. */
        nm = JS_NewAtom(ctx, "pageXOffset");
        JS_DefinePropertyGetSet(ctx, g, nm, JS_NewCFunctionMagic(ctx, nb_win_scroll_get, "get pageXOffset", 0, JS_CFUNC_generic_magic, 0), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
        JS_FreeAtom(ctx, nm);
        nm = JS_NewAtom(ctx, "pageYOffset");
        JS_DefinePropertyGetSet(ctx, g, nm, JS_NewCFunctionMagic(ctx, nb_win_scroll_get, "get pageYOffset", 0, JS_CFUNC_generic_magic, 1), JS_UNDEFINED,
            JS_PROP_HAS_GET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
        JS_FreeAtom(ctx, nm);
    }
    JS_SetPropertyStr(ctx, g, "scrollTo", JS_NewCFunction(ctx, nb_win_scrollTo, "scrollTo", 2));
    JS_SetPropertyStr(ctx, g, "scrollBy", JS_NewCFunction(ctx, nb_win_scrollBy, "scrollBy", 2));
    JS_SetPropertyStr(ctx, g, "scroll", JS_NewCFunction(ctx, nb_win_scrollTo, "scroll", 2));
    JS_SetPropertyStr(ctx, g, "getSelection", JS_NewCFunction(ctx, nb_win_getSelection, "getSelection", 0));
    JS_SetPropertyStr(ctx, g, "nbFetchSync", JS_NewCFunction(ctx, nb_fetch_sync, "nbFetchSync", 4));
    JS_SetPropertyStr(ctx, g, "addEventListener",    JS_NewCFunction(ctx, nb_win_addEventListener, "addEventListener", 2));
    JS_SetPropertyStr(ctx, g, "removeEventListener", JS_NewCFunction(ctx, nb_win_removeEventListener, "removeEventListener", 2));
    JS_SetPropertyStr(ctx, g, "dispatchEvent",       JS_NewCFunction(ctx, nb_win_dispatchEvent, "dispatchEvent", 1));
    /* ShadyDOM (webcomponents-lite.js) captures "native" methods by copying
     * property descriptors off prototypes (L(Window.prototype, ...)); our
     * natives are own props on window/elements, so the copy is empty and
     * window.__shady_native_addEventListener stays undefined → Ae() throws
     * "not a function" at init. Define the aliases on window directly. */
    JS_SetPropertyStr(ctx, g, "__shady_native_addEventListener",    JS_NewCFunction(ctx, nb_win_addEventListener, "__shady_native_addEventListener", 2));
    JS_SetPropertyStr(ctx, g, "__shady_native_removeEventListener", JS_NewCFunction(ctx, nb_win_removeEventListener, "__shady_native_removeEventListener", 2));
    JS_SetPropertyStr(ctx, g, "__shady_native_dispatchEvent",       JS_NewCFunction(ctx, nb_win_dispatchEvent, "__shady_native_dispatchEvent", 1));
    JS_SetPropertyStr(ctx,g,"atob",JS_NewCFunction(ctx,_nb_atob,"atob",1));
    JS_SetPropertyStr(ctx,g,"btoa",JS_NewCFunction(ctx,_nb_btoa,"btoa",1));
    { JSValue p=JS_GetPropertyStr(ctx,g,"performance"); if(!JS_IsObject(p)){ JS_FreeValue(ctx,p); p=JS_NewObject(ctx); JS_SetPropertyStr(ctx,g,"performance",JS_DupValue(ctx,p)); } JS_SetPropertyStr(ctx,p,"now",JS_NewCFunction(ctx,_nb_perfnow,"now",0)); JS_FreeValue(ctx,p); }
    { JSValue c=JS_NewObject(ctx); JS_SetPropertyStr(ctx,c,"getRandomValues",JS_NewCFunction(ctx,_nb_grv,"getRandomValues",1)); JS_SetPropertyStr(ctx,c,"randomUUID",JS_NewCFunction(ctx,_nb_uuid,"randomUUID",0));
      { JSValue sub = JS_NewObject(ctx);
        const char *m[] = {"digest","importKey","exportKey","sign","verify","generateKey","deriveBits","deriveKey","encrypt","decrypt","wrapKey","unwrapKey",NULL};
        for (int mi=0; m[mi]; mi++) JS_SetPropertyStr(ctx, sub, m[mi], JS_NewCFunction(ctx, _nb_subtle_unimpl, m[mi], 1));
        JS_SetPropertyStr(ctx, c, "subtle", sub);
      }
      JS_SetPropertyStr(ctx,g,"crypto",c); }
    for (int i = 0; ONPROPS[i]; i++) {
        char onname[64];
        snprintf(onname, sizeof(onname), "on%s", ONPROPS[i]);
        JSAtom key = JS_NewAtom(ctx, onname);
        JS_DefinePropertyGetSet(ctx, g, key,
            JS_NewCFunctionMagic(ctx, nb_win_onprop_get, onname, 0, JS_CFUNC_generic_magic, i),
            JS_NewCFunctionMagic(ctx, nb_win_onprop_set, onname, 1, JS_CFUNC_generic_magic, i),
            JS_PROP_HAS_GET | JS_PROP_HAS_SET | JS_PROP_HAS_ENUMERABLE | JS_PROP_ENUMERABLE);
        JS_FreeAtom(ctx, key);
    }
    nb_gl_install_globals(ctx);
    {
        JSValue caches = JS_NewObject(ctx);
        const char *cm[] = {"open","match","has","delete","keys",NULL};
        for (int ci=0; cm[ci]; ci++) JS_SetPropertyStr(ctx, caches, cm[ci], JS_NewCFunction(ctx, _nb_promise_not_supported, cm[ci], 1));
        JS_SetPropertyStr(ctx, g, "caches", caches);
    }
    {
        JSValue idb = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, idb, "open", JS_NewCFunction(ctx, _nb_promise_not_supported, "open", 1));
        JS_SetPropertyStr(ctx, idb, "deleteDatabase", JS_NewCFunction(ctx, _nb_promise_not_supported, "deleteDatabase", 1));
        JS_SetPropertyStr(ctx, idb, "databases", JS_NewCFunction(ctx, _nb_promise_not_supported, "databases", 0));
        JS_SetPropertyStr(ctx, idb, "cmp", JS_NewCFunction(ctx, native_noop, "cmp", 2));
        JS_SetPropertyStr(ctx, g, "indexedDB", idb);
    }
    { JSValue es = JS_NewCFunction2(ctx, nb_stub_eventsource_ctor, "EventSource", 1, JS_CFUNC_constructor, 0);
      JS_SetPropertyStr(ctx, es, "CONNECTING", JS_NewInt32(ctx, 0));
      JS_SetPropertyStr(ctx, es, "OPEN", JS_NewInt32(ctx, 1));
      JS_SetPropertyStr(ctx, es, "CLOSED", JS_NewInt32(ctx, 2));
      JS_SetPropertyStr(ctx, g, "EventSource", es); }
    JS_SetPropertyStr(ctx, g, "OffscreenCanvas", JS_NewCFunction2(ctx, nb_stub_offscreen_canvas_ctor, "OffscreenCanvas", 2, JS_CFUNC_constructor, 0));
    { JSValue ws = JS_NewCFunction2(ctx, nb_stub_websocket_ctor, "WebSocket", 2, JS_CFUNC_constructor, 0);
      JS_SetPropertyStr(ctx, ws, "CONNECTING", JS_NewInt32(ctx, 0));
      JS_SetPropertyStr(ctx, ws, "OPEN", JS_NewInt32(ctx, 1));
      JS_SetPropertyStr(ctx, ws, "CLOSING", JS_NewInt32(ctx, 2));
      JS_SetPropertyStr(ctx, ws, "CLOSED", JS_NewInt32(ctx, 3));
      JS_SetPropertyStr(ctx, g, "WebSocket", ws); }
    JS_SetPropertyStr(ctx, g, "Worker", JS_NewCFunction2(ctx, nb_stub_worker_ctor, "Worker", 1, JS_CFUNC_constructor, 0));
    { JSValue rtc = JS_NewCFunction2(ctx, nb_stub_rtc_ctor, "RTCPeerConnection", 1, JS_CFUNC_constructor, 0);
      JS_SetPropertyStr(ctx, g, "RTCPeerConnection", JS_DupValue(ctx, rtc));
      JS_SetPropertyStr(ctx, g, "webkitRTCPeerConnection", rtc); }
    JS_FreeValue(ctx, g);
}
