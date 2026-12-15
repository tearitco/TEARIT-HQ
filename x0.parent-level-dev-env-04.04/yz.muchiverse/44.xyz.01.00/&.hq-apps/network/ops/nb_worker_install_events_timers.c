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
    JS_SetPropertyStr(ctx, doc, "defaultView", JS_GetGlobalObject(ctx));
    {
        JSValue gtmp = JS_GetGlobalObject(ctx);
        JSValue loc = JS_GetPropertyStr(ctx, gtmp, "location");
        if (!JS_IsUndefined(loc)) JS_SetPropertyStr(ctx, doc, "location", loc);
        else JS_FreeValue(ctx, loc);
        JS_FreeValue(ctx, gtmp);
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
    /* JS fetch/XMLHttpRequest wrappers over nbFetchSync (prelude may not install them). */
    {
        const char *fjs =
            "(function(){try{"
            "if(typeof fetch==='function'&&typeof XMLHttpRequest==='function'){}else{"
            "function resolveUrl(base,url){url=String(url||'');base=String(base||'');if(/^[a-zA-Z][a-zA-Z0-9+.-]*:/i.test(url))return url;if(url.charAt(0)==='/'&&url.charAt(1)==='/'){var m=base.match(/^([a-zA-Z][a-zA-Z0-9+.-]*):/);return(m?m[1]:'http')+url;}if(url.charAt(0)==='/'||url.charAt(0)==='?'||url.charAt(0)==='#'){var sm=base.match(/^([a-zA-Z][a-zA-Z0-9+.-]*:\\/\\/[^\\/]*)/);if(sm)return sm[1]+url;}try{var u=new URL(url,base);var s=u.toString();if(s)return s;}catch(e){}var li=base.lastIndexOf('/');return li>=0?base.slice(0,li+1)+url:url;}"
            "function reqHeaders(headers){var h='';if(headers===undefined||headers===null)return h;if(typeof headers==='string')return headers;if(typeof headers.forEach==='function'){headers.forEach(function(v,k){if(k!=null)h+=String(k)+': '+String(v)+'\\n';});return h;}for(var k in headers){if(Object.prototype.hasOwnProperty.call(headers,k))h+=String(k)+': '+String(headers[k])+'\\n';}return h;}"
            "if(typeof fetch!=='function'){window.fetch=function(input,init){input=String(input);init=init||{};var url=resolveUrl((location&&location.href)?location.href:'',input);var method=String(init.method||'GET');var body=(init.body===undefined||init.body===null)?'':String(init.body);return new Promise(function(resolve,reject){if(typeof nbFetchSync!=='function'){reject(new Error('fetch unavailable'));return;}var r;try{r=nbFetchSync(method,url,reqHeaders(init.headers),body);}catch(e){reject(e);return;}var resp={ok:(r.status>=200&&r.status<300),status:r.status,statusText:'',url:url,text:function(){return Promise.resolve(String(r.body||''));},json:function(){return new Promise(function(res2,rej2){try{res2(JSON.parse(String(r.body||'')));}catch(e){rej2(e);}});},blob:function(){return Promise.resolve({});},arrayBuffer:function(){var n=(r.byteLength|0),out=new ArrayBuffer(n),v=new Uint8Array(out),u=r.bytes;for(var i=0;i<n;i++)v[i]=(u&&u[i])?u[i]:0;return Promise.resolve(out);},clone:function(){return this;},headers:(function(){var H=String(r.headers||'');var L=[];H.split('\\n').forEach(function(ln){var j=ln.indexOf(':');if(j>0)L.push([ln.slice(0,j).trim().toLowerCase(),ln.slice(j+1).trim()]);});return {get:function(k){k=String(k||'').toLowerCase();for(var i=0;i<L.length;i++)if(L[i][0]===k)return L[i][1];return null;},has:function(k){k=String(k||'').toLowerCase();for(var i=0;i<L.length;i++)if(L[i][0]===k)return true;return false;},forEach:function(cb,t){for(var i=0;i<L.length;i++)cb.call(t,L[i][1],L[i][0]);},entries:function(){return L.slice();},keys:function(){return L.map(function(x){return x[0];});},values:function(){return L.map(function(x){return x[1];});}};})()};resolve(resp);});};}"
            "if(typeof XMLHttpRequest!=='function'){function XHR(){this.readyState=0;this._method='GET';this._url='';this._headers='';this._body='';this.status=0;this.statusText='';this.responseText='';this.responseURL='';this.onload=null;this.onreadystatechange=null;this.onerror=null;this.onloadend=null;this._evs={};}XHR.prototype.addEventListener=function(t,f){(this._evs[t]=this._evs[t]||[]).push(f);};XHR.prototype.removeEventListener=function(t,f){var a=this._evs[t];if(!a)return;var i=a.indexOf(f);if(i>=0)a.splice(i,1);};XHR.prototype.open=function(m,u,async){this._method=String(m||'GET').toUpperCase();this._url=String(u||'');};XHR.prototype.setRequestHeader=function(n,v){var _n=String(n).trim();if(_n.toLowerCase()==='cf-chl'){try{if(window._cf_chl_opt&&window._cf_chl_opt.cFPWv!==undefined)window.__nb_cf_cFPWv=window._cf_chl_opt.cFPWv;}catch(_e){}if(v===undefined||v===null||String(v)==='undefined'){try{if(window.__nb_cf_cFPWv!==undefined&&window.__nb_cf_cFPWv!==null)v=window.__nb_cf_cFPWv;}catch(_e){}}}this._headers+=_n+': '+String(v)+'\\n';};XHR.prototype.getResponseHeader=function(n){n=String(n||'').toLowerCase();var h=String(this._respHeaders||'');var lines=h.split('\\n');for(var i=0;i<lines.length;i++){var ln=lines[i];var j=ln.indexOf(':');if(j<=0)continue;var k=ln.slice(0,j).trim().toLowerCase();if(k===n)return ln.slice(j+1).trim();}return null;};XHR.prototype.getAllResponseHeaders=function(){var h=String(this._respHeaders||'');if(!h)return '';return h.replace(/\\n/g,'\\r\\n');};XHR.prototype.abort=function(){this.readyState=0;};XHR.prototype.send=function(body){var self=this;var fire=function(t){var a=self._evs[t];if(!a)return;for(var i=0;i<a.length;i++){try{a[i].call(self,{type:t});}catch(e){}}};this._body=(body===undefined||body===null)?'':String(body);var s4=function(ok){self.status=ok.status;self.responseText=String(ok.body||'');self.responseURL=self._url;self._respHeaders=String(ok.headers||'');self.readyState=4;var _cp=String(self._url||'').indexOf('challenge-platform')>=0;if(self.onreadystatechange)try{self.onreadystatechange({type:'readystatechange'});}catch(e){if(_cp){try{window.__nb_last_cf_err={name:String(e&&e.name),msg:String(e&&e.message),stack:String(e&&e.stack||'').slice(0,2000),url:String(self._url||''),status:self.status,rt:self.responseText.length};}catch(_e){}try{console.log('DBG|cp.rsc.err|'+String(e&&e.name)+'|'+String(e&&e.message)+'|'+String(e&&e.stack||'').slice(0,1200));}catch(_e){}}}fire('readystatechange');if(self.onload)try{self.onload({type:'load'});}catch(e){}fire('load');if(self.onloadend)try{self.onloadend({type:'loadend'});}catch(e){}fire('loadend');if(_cp)try{console.log('DBG|cp.done');}catch(_e){}};if(typeof nbFetchSync!=='function'){s4({status:0,body:'',headers:''});return;}this.readyState=1;if(self.onreadystatechange)try{self.onreadystatechange({type:'readystatechange'});}catch(e){}fire('readystatechange');try{s4(nbFetchSync(this._method,resolveUrl((location&&location.href)?location.href:'',this._url),this._headers,this._body));}catch(e){s4({status:0,body:'',headers:''});}};Object.defineProperty(XHR.prototype,'response',{get:function(){return this.responseText;},configurable:true});window.XMLHttpRequest=XHR;}"
            "/* Headers: real implementation in the nb_host.h prelude (2026-12-10); no stub here. */"
            "}"
            "if(typeof TextEncoder!=='function'){window.TextEncoder=function(enc){this.encoding=(enc||'utf-8').toLowerCase();};TextEncoder.prototype.encode=function(s){s=String(s==null?'':s);var a=[],i=0;while(i<s.length){var c=s.codePointAt(i);if(c<0x80){a.push(c);}else if(c<0x800){a.push(192|(c>>6),128|(c&63));}else if(c<0x10000){a.push(224|(c>>12),128|((c>>6)&63),128|(c&63));}else{a.push(240|(c>>18),128|((c>>12)&63),128|((c>>6)&63),128|(c&63));i++;}i++;}return new Uint8Array(a);};}"
            "if(typeof TextDecoder!=='function'){window.TextDecoder=function(enc){this.encoding=(enc||'utf-8').toLowerCase();this.fatal=false;this.ignoreBOM=false;};TextDecoder.prototype.decode=function(input){var b=input;if(b instanceof ArrayBuffer)b=new Uint8Array(b);if(!b||b.length===undefined){try{b=new Uint8Array(b);}catch(e){b=[];}}var s='',i=0;while(i<b.length){var c=b[i++];if(c<0x80){s+=String.fromCharCode(c);}else if(c<0xe0){s+=String.fromCharCode(((c&31)<<6)|(b[i++]&63));}else if(c<0xf0){var c2=b[i++]&63,c3=b[i++]&63;s+=String.fromCharCode(((c&15)<<12)|(c2<<6)|c3);}else{var c2=b[i++]&63,c3=b[i++]&63,c4=b[i++]&63;var cp=((c&7)<<18)|(c2<<12)|(c3<<6)|c4;cp-=0x10000;s+=String.fromCharCode(0xD800+(cp>>10),0xDC00+(cp&1023));}}return s;};}"
            "if(typeof structuredClone!=='function'){window.structuredClone=function(v){try{return JSON.parse(JSON.stringify(v));}catch(e){return v;}};}"
            "if(typeof getComputedStyle!=='function'){window.getComputedStyle=function(el,pseudo){if(typeof __nb_ges==='function')return __nb_ges(el,pseudo);return {display:'',visibility:'visible',opacity:'1',width:'0px',height:'0px',getPropertyValue:function(){return '';}};};}"
            "if(typeof requestIdleCallback!=='function'){window.requestIdleCallback=function(cb,opts){return setTimeout(function(){cb({didTimeout:false,timeRemaining:function(){return 50;}});},(opts&&opts.timeout)?Math.min(opts.timeout,50):1);};}"
            "if(typeof cancelIdleCallback!=='function'){window.cancelIdleCallback=function(id){clearTimeout(id);};}"
            "if(typeof RTCSessionDescription==='undefined'){window.RTCSessionDescription=function(init){init=init||{};this.type=init.type||'';this.sdp=init.sdp||'';this.toJSON=function(){return{type:this.type,sdp:this.sdp};};};}"
            "if(typeof URLSearchParams!=='undefined'&&typeof URLSearchParams.prototype.get!=='function'){var _USP=URLSearchParams;var USP=function(init){this._p=[];if(init===undefined||init===null)return;if(typeof init==='string'){var s=init;if(s.charAt(0)==='?')s=s.slice(1);if(!s)return;var parts=s.split('&');for(var i=0;i<parts.length;i++){var p=parts[i];if(!p)continue;var eq=p.indexOf('=');var k=eq>=0?p.slice(0,eq):p;var v=eq>=0?p.slice(eq+1):'';try{k=decodeURIComponent(k.replace(/\\+/g,' '));}catch(e){}try{v=decodeURIComponent(v.replace(/\\+/g,' '));}catch(e){}this._p.push([k,v]);}return;}if(init&&typeof init.forEach==='function'){init.forEach(function(v,k){this._p.push([String(k),String(v)]);},this);return;}if(init&&typeof init==='object'){for(var k2 in init){if(Object.prototype.hasOwnProperty.call(init,k2))this._p.push([String(k2),String(init[k2])]);}}};try{USP.prototype=Object.create(_USP.prototype);}catch(e){USP.prototype={};}USP.prototype.constructor=USP;USP.prototype.get=function(k){k=String(k);var p=this._p||[];for(var i=0;i<p.length;i++)if(p[i][0]===k)return p[i][1];return null;};USP.prototype.getAll=function(k){k=String(k);var r=[],p=this._p||[];for(var i=0;i<p.length;i++)if(p[i][0]===k)r.push(p[i][1]);return r;};USP.prototype.has=function(k){return this.get(k)!==null;};USP.prototype.append=function(k,v){(this._p=this._p||[]).push([String(k),String(v)]);};USP.prototype.set=function(k,v){this.delete(k);this.append(k,v);};USP.prototype.delete=function(k){k=String(k);var p=this._p||[];for(var i=p.length-1;i>=0;i--)if(p[i][0]===k)p.splice(i,1);};USP.prototype.toString=function(){var p=this._p||[],o=[];for(var i=0;i<p.length;i++)o.push(encodeURIComponent(p[i][0])+'='+encodeURIComponent(p[i][1]));return o.join('&');};USP.prototype.forEach=function(cb,thisArg){var p=this._p||[];for(var i=0;i<p.length;i++)cb.call(thisArg,p[i][1],p[i][0],this);};USP.prototype.entries=function(){return(this._p||[]).slice();};USP.prototype.keys=function(){var p=this._p||[],r=[];for(var i=0;i<p.length;i++)r.push(p[i][0]);return r;};USP.prototype.values=function(){var p=this._p||[],r=[];for(var i=0;i<p.length;i++)r.push(p[i][1]);return r;};USP.prototype[Symbol.iterator]=function(){var p=(this._p||[]).slice(),i=0;return{next:function(){if(i<p.length){var v=p[i++];return{value:v,done:false};}return{value:undefined,done:true};}};};window.URLSearchParams=USP;}"
            "try{var _cfp=setInterval(function(){try{var o=window._cf_chl_opt;if(o&&o.cFPWv!==undefined){window.__nb_cf_cFPWv=o.cFPWv;clearInterval(_cfp);}}catch(_e){}},1);}catch(_e){} }catch(e){}})();";
        JSValue rv = JS_Eval(ctx, fjs, strlen(fjs), "<worker_fetch>", JS_EVAL_TYPE_GLOBAL);
        if (JS_IsException(rv)) { JSValue ex=JS_GetException(ctx); JS_FreeValue(ctx,ex); }
        JS_FreeValue(ctx, rv);
    }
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
    /* Minimal iframe shim: CF/orchestrate probes contentWindow.eval */
    {
        const char *ijs =
            "(function(){try{"
            "if(typeof HTMLIFrameElement!=='undefined'&&HTMLIFrameElement.prototype){"
            "var p=HTMLIFrameElement.prototype;"
            "if(!Object.getOwnPropertyDescriptor(p,'contentWindow'))Object.defineProperty(p,'contentWindow',{get:function(){return window;},configurable:true});"
            "if(!Object.getOwnPropertyDescriptor(p,'contentDocument'))Object.defineProperty(p,'contentDocument',{get:function(){return window.document;},configurable:true});"
            "}"
            /* frames[0] shim: first iframe's contentWindow is this window
               in our model, so frames[0].document is the main document
               (WPT Node-appendChild adopting tests). */
            "try{if(document.querySelector('iframe')&&!Object.getOwnPropertyDescriptor(window,'0'))Object.defineProperty(window,'0',{get:function(){return window;},configurable:true});}catch(e){}"
            "}catch(e){}})();";
        JSValue rv = JS_Eval(ctx, ijs, strlen(ijs), "<worker_iframe>", JS_EVAL_TYPE_GLOBAL);
        if (JS_IsException(rv)) { JSValue ex=JS_GetException(ctx); JS_FreeValue(ctx,ex); }
        JS_FreeValue(ctx, rv);
    }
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
    /* Browser fingerprint parity stubs (CF/bot checks). Keep inert/safe. */
    {
        const char *fps =
            "(function(){try{"
            "var _nt=new WeakSet();var _nf=new WeakMap();function _mkN(f,n){_nt.add(f);_nf.set(f,'function '+n+'() { [native code] }');return f;}var _ots=Function.prototype.toString;Function.prototype.toString=function(){if(_nt.has(this))return _nf.get(this);return _ots.call(this);};_mkN(Function.prototype.toString,'toString');"
            "function _mkCls(name){var C=function(){};C.prototype=Object.create(Object.prototype);Object.defineProperty(C.prototype,Symbol.toStringTag,{value:name});_mkN(C,name);return C;}if(!window.PluginArray)window.PluginArray=_mkCls('PluginArray');if(!window.MimeTypeArray)window.MimeTypeArray=_mkCls('MimeTypeArray');if(!window.Plugin)window.Plugin=_mkCls('Plugin');if(!window.MimeType)window.MimeType=_mkCls('MimeType');"
            "if(!window.chrome)window.chrome={};"
            "if(!window.chrome.app)window.chrome.app={isInstalled:false,getDetails:_mkN(function(){return null;},'getDetails'),getIsInstalled:_mkN(function(){return false;},'getIsInstalled'),installState:_mkN(function(){return 'disabled';},'installState'),runningState:_mkN(function(){return 'cannot_run';},'runningState')};"
            "if(!window.chrome.runtime)window.chrome.runtime={OnInstalledReason:{CHROME_UPDATE:'chrome_update',INSTALL:'install',SHARED_MODULE_UPDATE:'shared_module_update',UPDATE:'update'},OnRestartRequiredReason:{APP_UPDATE:'app_update',OS_UPDATE:'os_update',PERIODIC:'periodic'},PlatformArch:{ARM:'arm',ARM64:'arm64',MIPS:'mips',MIPS64:'mips64',X86_32:'x86-32',X86_64:'x86-64'},PlatformNaclArch:{ARM:'arm',MIPS:'mips',MIPS64:'mips64',X86_32:'x86-32',X86_64:'x86-64'},PlatformOs:{ANDROID:'android',CROS:'cros',LINUX:'linux',MAC:'mac',OPENBSD:'openbsd',WIN:'win'},RequestUpdateCheckStatus:{NO_UPDATE:'no_update',THROTTLED:'throttled',UPDATE_AVAILABLE:'update_available'}};"
            "if(!window.chrome.csi)window.chrome.csi=_mkN(function(){return {onloadT:Date.now(),startE:Date.now(),pageT:1};},'csi');"
            "if(!window.chrome.loadTimes)window.chrome.loadTimes=_mkN(function(){return {commitLoadTime:Date.now()/1000,connectionInfo:'http/1.1',finishDocumentLoadTime:Date.now()/1000,finishLoadTime:Date.now()/1000,firstPaintAfterLoadTime:0,firstPaintTime:Date.now()/1000,navigationType:'Other',npnNegotiatedProtocol:'unknown',requestTime:Date.now()/1000,startLoadTime:Date.now()/1000,wasAlternateProtocolAvailable:false,wasFetchedViaSpdy:false,wasNpnNegotiated:false};},'loadTimes');"
            "function mkMime(t,d,s){return {type:t,description:d,suffixes:s,enabledPlugin:null};}"
            "function mkPlugin(n,d,f,m){var p={name:n,description:d,filename:f,length:m.length,item:_mkN(function(i){return m[i]||null;},'item'),namedItem:_mkN(function(k){for(var i=0;i<m.length;i++)if(m[i].type===k||m[i].suffixes===k)return m[i];return null;},'namedItem')};for(var i=0;i<m.length;i++){p[i]=m[i];m[i].enabledPlugin=p;}return p;}"
            "var m1=mkMime('application/pdf','Portable Document Format','pdf');"
            "var m2=mkMime('text/pdf','Portable Document Format','pdf');"
            "var p1=mkPlugin('PDF Viewer','Portable Document Format','internal-pdf-viewer',[m1,m2]);"
            "var p2=mkPlugin('Chrome PDF Viewer','Portable Document Format','internal-pdf-viewer',[m1,m2]);"
            "var p3=mkPlugin('Chromium PDF Viewer','Portable Document Format','internal-pdf-viewer',[m1,m2]);"
            "var p4=mkPlugin('Microsoft Edge PDF Viewer','Portable Document Format','internal-pdf-viewer',[m1,m2]);"
            "var p5=mkPlugin('WebKit built-in PDF','Portable Document Format','internal-pdf-viewer',[m1,m2]);"
            "var plugins=[p1,p2,p3,p4,p5];"
            "var pa={length:5,item:_mkN(function(i){return plugins[i]||null;},'item'),namedItem:_mkN(function(n){for(var i=0;i<plugins.length;i++)if(plugins[i].name===n)return plugins[i];return null;},'namedItem'),refresh:_mkN(function(){},'refresh')};try{Object.defineProperty(pa,Symbol.toStringTag,{value:'PluginArray'});}catch(e){}"
            "for(var i=0;i<plugins.length;i++)pa[i]=plugins[i];try{Object.setPrototypeOf(pa,window.PluginArray.prototype);}catch(e){}for(var i=0;i<plugins.length;i++){try{Object.setPrototypeOf(plugins[i],window.Plugin.prototype);}catch(e){}}"
            "var mimes=[m1,m2];var ma={length:2,item:_mkN(function(i){return mimes[i]||null;},'item'),namedItem:_mkN(function(n){for(var i=0;i<mimes.length;i++)if(mimes[i].type===n)return mimes[i];return null;},'namedItem')};try{Object.defineProperty(ma,Symbol.toStringTag,{value:'MimeTypeArray'});}catch(e){}"
            "for(var i=0;i<mimes.length;i++)ma[i]=mimes[i];try{Object.setPrototypeOf(ma,window.MimeTypeArray.prototype);}catch(e){}for(var i=0;i<mimes.length;i++){try{Object.setPrototypeOf(mimes[i],window.MimeType.prototype);}catch(e){}}"
            "try{Object.defineProperty(navigator,'plugins',{get:function(){return pa;},configurable:true});}catch(e){}"
            "try{Object.defineProperty(navigator,'mimeTypes',{get:function(){return ma;},configurable:true});}catch(e){}"
            "try{Object.defineProperty(navigator,'pdfViewerEnabled',{get:function(){return true;},configurable:true});}catch(e){}"
            "if(!navigator.permissions){try{Object.defineProperty(navigator,'permissions',{get:function(){return {query:_mkN(function(){return Promise.resolve({state:'prompt',onchange:null});},'query')};},configurable:true});}catch(e){}}"
            "if(typeof Notification==='undefined'){window.Notification=function(){};Notification.permission='default';Notification.requestPermission=_mkN(function(){return Promise.resolve('default');},'requestPermission');}"
            "try{Object.defineProperty(navigator,'webdriver',{get:function(){return false;},configurable:true});}catch(e){}"
            "try{Object.defineProperty(navigator,'languages',{get:function(){return ['en-US','en'];},configurable:true});}catch(e){}"
            "try{Object.defineProperty(navigator,'language',{get:function(){return 'en-US';},configurable:true});}catch(e){}"
            "try{if(!navigator.userAgentData){var _b=[{brand:'Not_A Brand',version:'8'},{brand:'Chromium',version:'120'},{brand:'Google Chrome',version:'120'}];var _uad={brands:_b,mobile:false,platform:'Linux',getHighEntropyValues:_mkN(function(h){h=h||[];var r={brands:_b,mobile:false,platform:'Linux'};for(var i=0;i<h.length;i++){var k=h[i];if(k==='architecture')r.architecture='x86';else if(k==='bitness')r.bitness='64';else if(k==='model')r.model='';else if(k==='platformVersion')r.platformVersion='6.5.0';else if(k==='uaFullVersion')r.uaFullVersion='120.0.0.0';else if(k==='fullVersionList')r.fullVersionList=[{brand:'Not_A Brand',version:'8.0.0.0'},{brand:'Chromium',version:'120.0.0.0'},{brand:'Google Chrome',version:'120.0.0.0'}];}return Promise.resolve(r);},'getHighEntropyValues'),toJSON:_mkN(function(){return {brands:_b,mobile:false,platform:'Linux'};},'toJSON')};try{Object.defineProperty(_uad,Symbol.toStringTag,{value:'NavigatorUAData'});}catch(e){}Object.defineProperty(navigator,'userAgentData',{get:function(){return _uad;},configurable:true});}}catch(e){}"
            "try{if(!window.visualViewport){var _vv={width:window.innerWidth||438,height:window.innerHeight||531,offsetLeft:0,offsetTop:0,pageLeft:0,pageTop:0,scale:1,addEventListener:function(){},removeEventListener:function(){}};Object.defineProperty(window,'visualViewport',{get:function(){return _vv;},configurable:true});}}catch(e){}"
            "try{if(!window.speechSynthesis){window.speechSynthesis={pending:false,speaking:false,paused:false,onvoiceschanged:null,getVoices:function(){return [];},speak:function(){},cancel:function(){},pause:function(){},resume:function(){},addEventListener:function(){},removeEventListener:function(){}};}}catch(e){}"
            "try{if(!navigator.credentials)Object.defineProperty(navigator,'credentials',{get:function(){return {get:function(){return Promise.resolve(null);},store:function(){return Promise.resolve(null);},create:function(){return Promise.resolve(null);},preventSilentAccess:function(){return Promise.resolve();}};},configurable:true});}catch(e){}"
            "try{if(!navigator.storage)Object.defineProperty(navigator,'storage',{get:function(){return {persisted:function(){return Promise.resolve(false);},persist:function(){return Promise.resolve(false);},estimate:function(){return Promise.resolve({quota:0,usage:0});}};},configurable:true});}catch(e){}"
            "try{if(typeof navigator.getBattery!=='function')navigator.getBattery=_mkN(function(){return Promise.resolve({charging:true,chargingTime:0,dischargingTime:Infinity,level:1,addEventListener:function(){},removeEventListener:function(){}});},'getBattery');}catch(e){}"
            "try{if(typeof navigator.javaEnabled!=='function')navigator.javaEnabled=_mkN(function(){return false;},'javaEnabled');}catch(e){}"
            "try{if(typeof document.permissionsPolicy==='undefined'&&typeof document.featurePolicy==='undefined'){document.permissionsPolicy={allowsFeature:function(){return true;},allowedFeatures:function(){return [];},getAllowlistForFeature:function(){return [];},features:function(){return [];}};}}catch(e){}"
            "try{if(!window.CSS)window.CSS={};if(typeof CSS.supports!=='function')CSS.supports=_mkN(function(){return false;},'supports');}catch(e){}"
            "}catch(e){}})();";
        JSValue rvfp = JS_Eval(ctx, fps, strlen(fps), "<worker_fp_stubs>", JS_EVAL_TYPE_GLOBAL);
        if (JS_IsException(rvfp)) { JSValue ex=JS_GetException(ctx); JS_FreeValue(ctx,ex); }
        JS_FreeValue(ctx, rvfp);
    }
    JS_FreeValue(ctx, g);
}
