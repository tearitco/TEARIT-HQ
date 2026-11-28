/* nb_worker_el_set_attribute.c - setAttribute helper (mechanical extract, single-TU include) */
static JSValue nb_el_setAttribute(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    char *nm = NULL, *vl = NULL;
    size_t vlen = 0;
    const char *name = (argc > 0 && JS_IsString(argv[0])) ? (nm = JS_ToCString(ctx, argv[0])) : NULL;
    const char *val = NULL;
    if (argc > 1) { vl = (char *)JS_ToCStringLen(ctx, &vlen, argv[1]); val = vl ? vl : ""; }
    if (!n || !name) { JS_FreeCString(ctx, nm); JS_FreeCString(ctx, vl); return JS_UNDEFINED; }
    /* HTML namespace + HTML doc: lowercase attribute name */
    char *name_lc = NULL;
    const char *use_name = name;
    if ((!n->ns || !strcmp(n->ns, "http://www.w3.org/1999/xhtml"))) {
        name_lc = nb_ascii_lower_dup(name);
        if (name_lc) use_name = name_lc;
    }
    if (!val) val = "";
    /* encode embedded NUL as %00 for C-string storage */
    char vbuf[4096]; const char *vstore = val;
    if (memchr(val, 0, vlen)) {
        size_t j=0; for(size_t i=0;i<vlen && j+1<sizeof(vbuf);i++){
            unsigned char c=(unsigned char)val[i];
            if(c==0){ if(j+3>=sizeof(vbuf)) break; vbuf[j++]='%';vbuf[j++]='0';vbuf[j++]='0'; }
            else vbuf[j++]=(char)c;
        }
        vbuf[j]=0; vstore=vbuf;
    }
    const char *old0 = nb_attr_get(n, use_name);
    char *old_value = old0 ? strdup(old0) : NULL;
    if (!strcasecmp(use_name, "id")) { free(n->id); n->id = strdup(vstore); }
    else if (!strcasecmp(use_name, "class")) { free(n->cls); n->cls = strdup(vstore); }
    char *na = attrs_set(n, use_name, vstore);
    free(n->attrs);
    n->attrs = na;
    nb_mutation_notify_attribute(ctx, n, use_name, old_value);
    free(old_value);
    free(name_lc);
    JS_FreeCString(ctx, nm); JS_FreeCString(ctx, vl);
    return JS_UNDEFINED;
}
