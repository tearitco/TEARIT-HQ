/* nb_worker_blob.c - Blob implementation (mechanical extract, single-TU include) */
/* Blob: real bytes (hidden `__nb_bytes` string) + size/type/slice.
 * slice and size are attached as own properties of every instance rather
 * than on Blob.prototype: registering on the prototype of a
 * JS_NewCFunction2 constructor did not take in this QuickJS build (measured
 * live 2026-10-21: typeof new Blob(['x']).slice was undefined, while the
 * identical add_class pattern works for FormData). Per-instance attachment
 * is equivalent for an immutable value object and cannot silently miss. */
static JSValue nb_blob_bytes(JSContext *ctx, JSValueConst this_val) {
    JSValue b = JS_GetPropertyStr(ctx, this_val, "__nb_bytes");
    if (JS_IsUndefined(b)) { JS_FreeValue(ctx, b); b = JS_NewString(ctx, ""); }
    return b;
}
/* Resolve `val` into a real Promise via the global Promise, taking ownership
 * of val. Blob.text()/arrayBuffer() are promise-returning in the spec, and a
 * page that awaits a plain value would silently see undefined. Falls back to
 * handing back the raw value if Promise is somehow absent. */
static JSValue nb_promise_resolve(JSContext *ctx, JSValue val) {
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue P = JS_GetPropertyStr(ctx, g, "Promise");
    JS_FreeValue(ctx, g);
    if (!JS_IsFunction(ctx, P)) { JS_FreeValue(ctx, P); return val; }
    JSAtom a = JS_NewAtom(ctx, "resolve");
    JSValue r = JS_Invoke(ctx, P, a, 1, (JSValueConst *)&val);
    JS_FreeAtom(ctx, a);
    JS_FreeValue(ctx, P);
    JS_FreeValue(ctx, val);
    return r;
}
/* Blob.text() / Blob.arrayBuffer() (2026-11-02): the worker models a blob's
 * bytes as the string in __nb_bytes (see nb_blob_from_parts), so text() hands
 * that string over and arrayBuffer() is its UTF-8 bytes - not an empty or
 * fabricated buffer, which is what a page reading bytes would mis-handle.
 * Installed PER INSTANCE, like slice: the constructor returns a plain object,
 * so nothing on Blob.prototype is reachable from an instance. */
/* Binary parts (2026-12-30): an ArrayBuffer or a view used to be stored as its ToString ("[object ArrayBuffer]"). A blob with a binary part keeps the exact
 * bytes in __nb_ab; arrayBuffer(), slice() and size read that. All-string blobs are as before. 1 = `v` is binary and *p, *n point at its bytes. */
static int nb_blob_binary(JSContext *ctx, JSValueConst v, const uint8_t **p, size_t *n) {
    if (!JS_IsObject(v)) return 0;
    uint8_t *b = JS_GetArrayBuffer(ctx, n, v);
    if (b) { *p = b; return 1; }
    JS_FreeValue(ctx, JS_GetException(ctx));
    JSValue ab = JS_GetPropertyStr(ctx, v, "__nb_ab");
    if (!JS_IsUndefined(ab)) { b = JS_GetArrayBuffer(ctx, n, ab); JS_FreeValue(ctx, ab); if (!b) return 0; *p = b; return 1; }
    ab = JS_GetPropertyStr(ctx, v, "buffer");
    if (!JS_IsObject(ab)) { JS_FreeValue(ctx, ab); return 0; }
    size_t total = 0; b = JS_GetArrayBuffer(ctx, &total, ab); JS_FreeValue(ctx, ab);
    if (!b) { JS_FreeValue(ctx, JS_GetException(ctx)); return 0; }
    uint32_t off = 0, len = 0;
    JSValue o = JS_GetPropertyStr(ctx, v, "byteOffset"), l = JS_GetPropertyStr(ctx, v, "byteLength");
    JS_ToUint32(ctx, &off, o); JS_ToUint32(ctx, &len, l); JS_FreeValue(ctx, o); JS_FreeValue(ctx, l);
    if ((size_t)off + len > total) return 0;
    *p = b + off; *n = len; return 1;
}
static JSValue nb_blob_text(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    return nb_promise_resolve(ctx, nb_blob_bytes(ctx, this_val));
}
static JSValue nb_blob_arraybuffer(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    JSValue raw = JS_GetPropertyStr(ctx, this_val, "__nb_ab");
    if (!JS_IsUndefined(raw)) {
        size_t rn = 0; uint8_t *rp = JS_GetArrayBuffer(ctx, &rn, raw);
        JSValue copy = JS_NewArrayBufferCopy(ctx, rp ? rp : (const uint8_t *)"", rp ? rn : 0);
        JS_FreeValue(ctx, raw);
        return nb_promise_resolve(ctx, copy);
    }
    JSValue b = nb_blob_bytes(ctx, this_val);
    size_t n = 0;
    const char *s = JS_ToCStringLen(ctx, &n, b);
    JSValue ab = JS_NewArrayBufferCopy(ctx, (const uint8_t *)(s ? s : ""), s ? n : 0);
    if (s) JS_FreeCString(ctx, s);
    JS_FreeValue(ctx, b);
    return nb_promise_resolve(ctx, ab);
}
static JSValue nb_blob_slice(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    JSValue b = nb_blob_bytes(ctx, this_val);
    size_t n = 0; const char *s = JS_ToCStringLen(ctx, &n, b);
    int32_t a = 0, z = (int32_t)n;
    if (argc > 0) JS_ToInt32(ctx, &a, argv[0]);
    if (argc > 1) JS_ToInt32(ctx, &z, argv[1]);
    if (a < 0) a += (int32_t)n;
    if (z < 0) z += (int32_t)n;
    if (a < 0) a = 0; if (z > (int32_t)n) z = (int32_t)n; if (z < a) z = a;
    JSValue out = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, out, "__nb_bytes", JS_NewStringLen(ctx, s + a, (size_t)(z - a)));
    JS_SetPropertyStr(ctx, out, "size", JS_NewInt64(ctx, (int64_t)(z - a)));
    JS_SetPropertyStr(ctx, out, "slice", JS_NewCFunction(ctx, nb_blob_slice, "slice", 2));
    /* A slice is itself a Blob, so it needs the same reader set. */
    JS_SetPropertyStr(ctx, out, "text", JS_NewCFunction(ctx, nb_blob_text, "text", 0));
    JS_SetPropertyStr(ctx, out, "arrayBuffer", JS_NewCFunction(ctx, nb_blob_arraybuffer, "arrayBuffer", 0));
    if (argc > 1) {
        JSValue t = JS_GetPropertyStr(ctx, this_val, "type");
        if (!JS_IsUndefined(t)) JS_SetPropertyStr(ctx, out, "type", t);
        else JS_FreeValue(ctx, t);
    }
    {
        JSValue raw = JS_GetPropertyStr(ctx, this_val, "__nb_ab");
        if (!JS_IsUndefined(raw)) {
            size_t rn = 0; uint8_t *rp = JS_GetArrayBuffer(ctx, &rn, raw);
            int32_t ra = 0, rz = (int32_t)rn;
            if (argc > 0) JS_ToInt32(ctx, &ra, argv[0]);
            if (argc > 1) JS_ToInt32(ctx, &rz, argv[1]);
            if (ra < 0) ra += (int32_t)rn;
            if (rz < 0) rz += (int32_t)rn;
            if (ra < 0) ra = 0; if (rz > (int32_t)rn) rz = (int32_t)rn; if (rz < ra) rz = ra;
            JS_SetPropertyStr(ctx, out, "__nb_ab", JS_NewArrayBufferCopy(ctx, rp ? rp + ra : (const uint8_t *)"", rp ? (size_t)(rz - ra) : 0));
            JS_SetPropertyStr(ctx, out, "size", JS_NewInt64(ctx, (int64_t)(rz - ra)));
        }
        JS_FreeValue(ctx, raw);
    }
    if (s) JS_FreeCString(ctx, s);
    JS_FreeValue(ctx, b);
    return out;
}
static JSValue nb_blob_from_parts(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    JSValue out = JS_NewObject(ctx);
    JSValue parts_out = JS_NewArray(ctx);
    uint32_t o = 0;
    uint8_t *all = NULL; size_t all_n = 0; int binary = 0;
    if (argc > 0) {
        JSValue parts = JS_GetPropertyStr(ctx, argv[0], "length");
        uint32_t n = 0; JS_ToUint32(ctx, &n, parts); JS_FreeValue(ctx, parts);
        for (uint32_t i = 0; i < n; i++) {
            JSValue el = JS_GetPropertyUint32(ctx, argv[0], i);
            const uint8_t *bp = NULL; size_t bn = 0; const char *ts = NULL;
            int bin = nb_blob_binary(ctx, el, &bp, &bn);
            if (bin) binary = 1;
            else { ts = JS_ToCStringLen(ctx, &bn, el); bp = (const uint8_t *)ts; if (!ts) bn = 0; }
            uint8_t *grown = realloc(all, all_n + bn + 1);
            if (grown) { all = grown; if (bn) memcpy(all + all_n, bp, bn); all_n += bn; }
            if (ts) JS_FreeCString(ctx, ts);
            JSValue es = bin ? JS_NewStringLen(ctx, (const char *)bp, bn) : JS_ToString(ctx, el);
            JS_SetPropertyUint32(ctx, parts_out, o++, es);
            JS_FreeValue(ctx, el);
        }
    }
    /* join in the engine: no public JS_ConcatString in this QuickJS build */
    JSAtom join_atom = JS_NewAtom(ctx, "join");
    JSValue sep = JS_NewString(ctx, "");
    JSValue joined = JS_Invoke(ctx, parts_out, join_atom, 1, &sep);
    JS_FreeValue(ctx, sep);
    JS_FreeAtom(ctx, join_atom);
    JS_FreeValue(ctx, parts_out);
    JS_SetPropertyStr(ctx, out, "__nb_bytes", joined);
    /* size as a plain data property; slice attached per-instance */
    {
        size_t n = 0;
        const char *cs = JS_ToCStringLen(ctx, &n, joined);
        if (cs) JS_FreeCString(ctx, cs);
        JS_SetPropertyStr(ctx, out, "size", JS_NewInt64(ctx, (int64_t)n));
    }
    if (binary) {
        JS_SetPropertyStr(ctx, out, "__nb_ab", JS_NewArrayBufferCopy(ctx, all ? all : (const uint8_t *)"", all_n));
        JS_SetPropertyStr(ctx, out, "size", JS_NewInt64(ctx, (int64_t)all_n));
    }
    free(all);
    JS_SetPropertyStr(ctx, out, "slice", JS_NewCFunction(ctx, nb_blob_slice, "slice", 2));
    JS_SetPropertyStr(ctx, out, "text", JS_NewCFunction(ctx, nb_blob_text, "text", 0));
    JS_SetPropertyStr(ctx, out, "arrayBuffer", JS_NewCFunction(ctx, nb_blob_arraybuffer, "arrayBuffer", 0));
    if (argc > 1) {
        JSValue t = JS_GetPropertyStr(ctx, argv[1], "type");
        if (!JS_IsUndefined(t)) JS_SetPropertyStr(ctx, out, "type", t);
        else JS_FreeValue(ctx, t);
    }
    return out;
}
