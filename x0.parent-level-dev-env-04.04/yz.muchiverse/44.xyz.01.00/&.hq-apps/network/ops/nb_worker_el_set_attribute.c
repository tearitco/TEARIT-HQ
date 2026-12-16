/* nb_worker_el_set_attribute.c - setAttribute helper (mechanical extract, single-TU include) */
static JSValue nb_throw_dom_ex(JSContext *ctx, const char *name, int code, const char *msg);
static JSValue nb_el_setAttribute(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    char *nm = NULL, *vl = NULL;
    size_t vlen = 0;
    const char *name = (argc > 0 && JS_IsString(argv[0])) ? (nm = JS_ToCString(ctx, argv[0])) : NULL;
    const char *val = NULL;
    if (argc > 1) { vl = (char *)JS_ToCStringLen(ctx, &vlen, argv[1]); val = vl ? vl : ""; }
    if (!n || !name) { JS_FreeCString(ctx, nm); JS_FreeCString(ctx, vl); return JS_UNDEFINED; }
    if (!name[0]) { JS_FreeCString(ctx, nm); JS_FreeCString(ctx, vl); return nb_throw_dom_ex(ctx, "InvalidCharacterError", 5, "InvalidCharacterError"); }
    for (const char *p = name; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (c <= 0x20 || c == '"' || c == '\'' || c == '>' || c == '/' || c == '=') {
            JS_FreeCString(ctx, nm); JS_FreeCString(ctx, vl);
            return nb_throw_dom_ex(ctx, "InvalidCharacterError", 5, "InvalidCharacterError");
        }
    }
    /* HTML namespace + HTML doc: lowercase attribute name */
    char *name_lc = NULL;
    const char *use_name = name;
    if ((!n->ns || !strcmp(n->ns, "http://www.w3.org/1999/xhtml"))) {
        name_lc = nb_ascii_lower_dup(name);
        if (name_lc) use_name = name_lc;
    }
    if (!val) val = "";
    const char *vstore = val;
    size_t vstore_len = vlen;
    const char *old0 = nb_attr_get(n, use_name);
    char *old_value = old0 ? strdup(old0) : NULL;
    /* For id/class fast fields keep C-string form (NUL encoded as %00) */
    char idcls_buf[4096];
    const char *idcls_val = vstore;
    if (memchr(vstore, 0, vstore_len)) {
        size_t j=0; for(size_t i=0;i<vstore_len && j+4<sizeof(idcls_buf);i++){ unsigned char c=(unsigned char)vstore[i]; if(c==0){idcls_buf[j++]='%';idcls_buf[j++]='0';idcls_buf[j++]='0';} else idcls_buf[j++]=(char)c; } idcls_buf[j]=0; idcls_val=idcls_buf;
    }
    if (!strcasecmp(use_name, "id")) { free(n->id); n->id = strdup(idcls_val); }
    else if (!strcasecmp(use_name, "class")) { free(n->cls); n->cls = strdup(idcls_val); }
    size_t na_len = 0;
    char *na = attrs_set(n, use_name, vstore, vstore_len, &na_len);
    free(n->attrs);
    n->attrs = na;
    n->attrs_len = na_len;
    nb_mutation_notify_attribute(ctx, n, use_name, old_value);
    free(old_value);
    free(name_lc);
    JS_FreeCString(ctx, nm); JS_FreeCString(ctx, vl);
    return JS_UNDEFINED;
}
