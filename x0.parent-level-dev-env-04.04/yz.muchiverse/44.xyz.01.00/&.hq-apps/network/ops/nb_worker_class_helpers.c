/* nb_worker_class_helpers.c - DOM class constructor helpers (mechanical extract, single-TU include) */
/* construct an inert constructor whose .prototype chains off `parent`
 * (or Object.prototype when parent is not an object). Returns an owned
 * function object; calling it yields undefined (see class_noop). */
static JSValue add_class(JSContext *ctx, const char *name, JSValueConst parent) {
    JSValue f = JS_NewCFunction2(ctx, class_noop, name, 1, JS_CFUNC_constructor, 0);
    JSValue p = JS_NewObject(ctx);
    if (JS_IsObject(parent)) JS_SetPrototype(ctx, p, parent);
    JS_SetPropertyStr(ctx, p, "constructor", JS_DupValue(ctx, f));
    JS_SetPropertyStr(ctx, f, "prototype", p);
    return f;
}
static int nb_domexception_code(const char *name) {
    if (!name) return 0;
    if (!strcmp(name, "IndexSizeError")) return 1;
    if (!strcmp(name, "HierarchyRequestError")) return 3;
    if (!strcmp(name, "WrongDocumentError")) return 4;
    if (!strcmp(name, "InvalidCharacterError")) return 5;
    if (!strcmp(name, "NotFoundError")) return 8;
    if (!strcmp(name, "NotSupportedError")) return 9;
    if (!strcmp(name, "InUseAttributeError")) return 10;
    if (!strcmp(name, "InvalidStateError")) return 11;
    if (!strcmp(name, "SyntaxError")) return 12;
    if (!strcmp(name, "InvalidModificationError")) return 13;
    if (!strcmp(name, "NamespaceError")) return 14;
    if (!strcmp(name, "InvalidAccessError")) return 15;
    if (!strcmp(name, "SecurityError")) return 18;
    if (!strcmp(name, "NetworkError")) return 19;
    if (!strcmp(name, "AbortError")) return 20;
    if (!strcmp(name, "URLMismatchError")) return 21;
    if (!strcmp(name, "QuotaExceededError")) return 22;
    if (!strcmp(name, "TimeoutError")) return 23;
    if (!strcmp(name, "InvalidNodeTypeError")) return 24;
    if (!strcmp(name, "DataCloneError")) return 25;
    return 0;
}
static JSValue nb_DOMException_ctor(JSContext *ctx, JSValueConst new_target, int argc, JSValueConst *argv) {
    (void)new_target;
    const char *msg = "";
    const char *name = "Error";
    char *msg_owned = NULL, *name_owned = NULL;
    if (argc > 0 && !JS_IsUndefined(argv[0])) { msg = msg_owned = JS_ToCString(ctx, argv[0]); if (!msg) return JS_EXCEPTION; }
    if (argc > 1 && !JS_IsUndefined(argv[1])) { name = name_owned = JS_ToCString(ctx, argv[1]); if (!name) { JS_FreeCString(ctx, msg_owned); return JS_EXCEPTION; } }
    JSValue e = JS_NewError(ctx);
    JS_SetPropertyStr(ctx, e, "name", JS_NewString(ctx, name ? name : "Error"));
    JS_SetPropertyStr(ctx, e, "message", JS_NewString(ctx, msg ? msg : ""));
    JS_SetPropertyStr(ctx, e, "code", JS_NewInt32(ctx, nb_domexception_code(name)));
    {
        JSValue glob = JS_GetGlobalObject(ctx);
        JSValue domex = JS_GetPropertyStr(ctx, glob, "DOMException");
        JSValue dp = JS_GetPropertyStr(ctx, domex, "prototype");
        if (JS_IsObject(dp)) JS_SetPrototype(ctx, e, dp);
        JS_FreeValue(ctx, dp);
        JS_FreeValue(ctx, domex);
        JS_FreeValue(ctx, glob);
    }
    JS_FreeCString(ctx, msg_owned);
    JS_FreeCString(ctx, name_owned);
    return e;
}
static void install_DOMException(JSContext *ctx, JSValueConst g) {
    JSValue ex = JS_GetPropertyStr(ctx, g, "DOMException");
    int present = !JS_IsUndefined(ex);
    JS_FreeValue(ctx, ex);
    if (present) return;
    JSValue f = JS_NewCFunction2(ctx, nb_DOMException_ctor, "DOMException", 2, JS_CFUNC_constructor, 0);
    JSValue p = JS_NewObject(ctx);
    JSValue err_proto = JS_GetPropertyStr(ctx, g, "Error");
    JSValue err_p = JS_GetPropertyStr(ctx, err_proto, "prototype");
    if (JS_IsObject(err_p)) JS_SetPrototype(ctx, p, err_p);
    JS_FreeValue(ctx, err_p);
    JS_FreeValue(ctx, err_proto);
    JS_SetPropertyStr(ctx, p, "constructor", JS_DupValue(ctx, f));
    JS_SetPropertyStr(ctx, f, "prototype", p);
    JS_SetPropertyStr(ctx, g, "DOMException", f);
}
/* register a constructor global only if the name is still free — the prelude
 * already defines Event (nb_el_click builds clicks through it) and URL-family
 * globals; clobbering them breaks dispatch and parsing. */
static void add_global_class(JSContext *ctx, JSValueConst g, const char *name, JSValueConst parent) {
    JSValue ex = JS_GetPropertyStr(ctx, g, name);
    int present = !JS_IsUndefined(ex);
    JS_FreeValue(ctx, ex);
    if (present) return;
    JS_SetPropertyStr(ctx, g, name, add_class(ctx, name, parent));
}
