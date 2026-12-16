/* nb_worker_img_dimension_getters.c - image dimension/complete getters (mechanical extract, single-TU include) */
static JSValue nb_img_naturalWidth_get(JSContext *ctx, JSValueConst this_val) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_NewInt32(ctx, 0);
    int w, h; if (img_get_decoded(n, &w, &h)) return JS_NewInt32(ctx, w);
    const char *src = img_get_src(n);
    if (src && strncmp(src, "data:image/", 11) == 0) {
        const char *comma = strchr(src, ',');
        if (comma && strstr(src, ";base64,")) {
            size_t png_len = 0; unsigned char *png_data = b64_decode(comma+1, &png_len);
            if (png_data && png_len) {
                int ww = 0, hh = 0, comp = 0;
                unsigned char *rgba = stbi_load_from_memory(png_data, (int)png_len, &ww, &hh, &comp, 4);
                if (rgba) { img_set_decoded(n, ww, hh, rgba); w = ww; h = hh; free(png_data); return JS_NewInt32(ctx, w); }
                free(png_data);
            }
        }
    }
    return JS_NewInt32(ctx, 0);
}
static JSValue nb_img_naturalHeight_get(JSContext *ctx, JSValueConst this_val) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_NewInt32(ctx, 0);
    int w, h; if (img_get_decoded(n, &w, &h)) return JS_NewInt32(ctx, h);
    const char *src = img_get_src(n);
    if (src && strncmp(src, "data:image/", 11) == 0) {
        const char *comma = strchr(src, ',');
        if (comma && strstr(src, ";base64,")) {
            size_t png_len = 0; unsigned char *png_data = b64_decode(comma+1, &png_len);
            if (png_data && png_len) {
                int ww = 0, hh = 0, comp = 0;
                unsigned char *rgba = stbi_load_from_memory(png_data, (int)png_len, &ww, &hh, &comp, 4);
                if (rgba) { img_set_decoded(n, ww, hh, rgba); w = ww; h = hh; free(png_data); return JS_NewInt32(ctx, h); }
                free(png_data);
            }
        }
    }
    return JS_NewInt32(ctx, 0);
}
/* HTMLImageElement.decode() (2026-12-13): was missing; pages awaiting
 * it hung silently. Resolves once the image is decoded (complete),
 * pends on load/error listeners otherwise, rejects on empty src. */
static void nb_img_decode_settle(JSContext *ctx, JSValueConst el, int ok) {
    JSValue arr = JS_GetPropertyStr(ctx, el, "__nbDecodeRes");
    if (!JS_IsArray(ctx, arr)) { JS_FreeValue(ctx, arr); return; }
    JSValue lv = JS_GetPropertyStr(ctx, arr, "length");
    uint32_t len = 0; if (JS_IsNumber(lv)) JS_ToUint32(ctx, &len, lv);
    JS_FreeValue(ctx, lv);
    for (uint32_t i = 0; i < len; i++) {
        JSValue pair = JS_GetPropertyUint32(ctx, arr, i);
        if (JS_IsObject(pair)) {
            JSValue fn = JS_GetPropertyUint32(ctx, pair, ok ? 0 : 1);
            if (JS_IsFunction(ctx, fn)) {
                JSValue r;
                if (ok) { r = JS_Call(ctx, fn, JS_UNDEFINED, 0, NULL); }
                else {
                    JSValue e = JS_NewError(ctx);
                    JS_SetPropertyStr(ctx, e, "name", JS_NewString(ctx, "EncodingError"));
                    r = JS_Call(ctx, fn, JS_UNDEFINED, 1, &e);
                    JS_FreeValue(ctx, e);
                }
                JS_FreeValue(ctx, r);
            }
            JS_FreeValue(ctx, fn);
        }
        JS_FreeValue(ctx, pair);
    }
    JS_SetPropertyStr(ctx, arr, "length", JS_NewInt32(ctx, 0));
    JS_FreeValue(ctx, arr);
}
static JSValue nb_img_decode_onload(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    nb_img_decode_settle(ctx, this_val, 1);
    return JS_UNDEFINED;
}
static JSValue nb_img_decode_onerror(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    nb_img_decode_settle(ctx, this_val, 0);
    return JS_UNDEFINED;
}
static JSValue nb_img_decode(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    JSValue funcs[2];
    JSValue p = JS_NewPromiseCapability(ctx, funcs);
    if (JS_IsException(p)) return p;
    const char *src = n ? img_get_src(n) : NULL;
    if (!src || !src[0]) {
        JSValue e = JS_NewError(ctx);
        JS_SetPropertyStr(ctx, e, "name", JS_NewString(ctx, "InvalidStateError"));
        JSValue r = JS_Call(ctx, funcs[1], JS_UNDEFINED, 1, &e);
        JS_FreeValue(ctx, r); JS_FreeValue(ctx, e);
        JS_FreeValue(ctx, funcs[0]); JS_FreeValue(ctx, funcs[1]);
        return p;
    }
    JSValue comp = nb_img_complete_get(ctx, this_val);
    int done = JS_ToBool(ctx, comp);
    JS_FreeValue(ctx, comp);
    if (done) {
        JSValue r = JS_Call(ctx, funcs[0], JS_UNDEFINED, 0, NULL);
        JS_FreeValue(ctx, r);
        JS_FreeValue(ctx, funcs[0]); JS_FreeValue(ctx, funcs[1]);
        return p;
    }
    JSValue arr = JS_GetPropertyStr(ctx, this_val, "__nbDecodeRes");
    if (!JS_IsArray(ctx, arr)) {
        JS_FreeValue(ctx, arr);
        arr = JS_NewArray(ctx);
        JS_SetPropertyStr(ctx, this_val, "__nbDecodeRes", JS_DupValue(ctx, arr));
    }
    JSValue pair = JS_NewArray(ctx);
    JS_SetPropertyUint32(ctx, pair, 0, JS_DupValue(ctx, funcs[0]));
    JS_SetPropertyUint32(ctx, pair, 1, JS_DupValue(ctx, funcs[1]));
    JSValue lv = JS_GetPropertyStr(ctx, arr, "length");
    uint32_t len = 0; if (JS_IsNumber(lv)) JS_ToUint32(ctx, &len, lv);
    JS_FreeValue(ctx, lv);
    JS_SetPropertyUint32(ctx, arr, len, pair);
    JS_FreeValue(ctx, pair);
    JS_FreeValue(ctx, arr);
    JS_FreeValue(ctx, funcs[0]); JS_FreeValue(ctx, funcs[1]);
    JSValue wired = JS_GetPropertyStr(ctx, this_val, "__nbDecodeWired");
    int is_wired = JS_ToBool(ctx, wired);
    JS_FreeValue(ctx, wired);
    if (!is_wired) {
        JS_SetPropertyStr(ctx, this_val, "__nbDecodeWired", JS_NewBool(ctx, 1));
        JSValue ael = JS_GetPropertyStr(ctx, this_val, "addEventListener");
        if (JS_IsFunction(ctx, ael)) {
            JSValue args[2];
            args[0] = JS_NewString(ctx, "load");
            args[1] = JS_NewCFunction(ctx, nb_img_decode_onload, "_nbDecodeLoad", 0);
            JSValue r = JS_Call(ctx, ael, this_val, 2, args);
            JS_FreeValue(ctx, r); JS_FreeValue(ctx, args[0]); JS_FreeValue(ctx, args[1]);
            args[0] = JS_NewString(ctx, "error");
            args[1] = JS_NewCFunction(ctx, nb_img_decode_onerror, "_nbDecodeError", 0);
            r = JS_Call(ctx, ael, this_val, 2, args);
            JS_FreeValue(ctx, r); JS_FreeValue(ctx, args[0]); JS_FreeValue(ctx, args[1]);
        }
        JS_FreeValue(ctx, ael);
    }
    return p;
}
static JSValue nb_img_complete_get(JSContext *ctx, JSValueConst this_val) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_NewBool(ctx, 0);
    int w, h; if (img_get_decoded(n, &w, &h)) return JS_NewBool(ctx, 1);
    const char *src = img_get_src(n);
    if (src && strncmp(src, "data:image/", 11) == 0) {
        const char *comma = strchr(src, ',');
        if (comma && strstr(src, ";base64,")) {
            size_t png_len = 0; unsigned char *png_data = b64_decode(comma+1, &png_len);
            if (png_data && png_len) {
                int ww = 0, hh = 0, comp = 0;
                unsigned char *rgba = stbi_load_from_memory(png_data, (int)png_len, &ww, &hh, &comp, 4);
                if (rgba) { img_set_decoded(n, ww, hh, rgba); return JS_NewBool(ctx, 1); }
                free(png_data);
            }
        }
    }
    return JS_NewBool(ctx, 0);
}
