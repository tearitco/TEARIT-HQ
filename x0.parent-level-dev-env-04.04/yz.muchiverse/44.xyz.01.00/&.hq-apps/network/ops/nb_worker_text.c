/* nb_worker_text.c - CharacterData/Text helpers (mechanically extracted, single-TU include) */
static JSValue nb_cdata_length_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    if (!n || !n->text) return JS_NewInt32(ctx, 0);
    size_t nlen = n->text_len ? n->text_len : strlen(n->text);
    JSValue s = JS_NewStringLen(ctx, n->text, nlen);
    JSValue lv = JS_GetPropertyStr(ctx, s, "length");
    JS_FreeValue(ctx, s);
    return lv;
}
static JSValue nb_throw_dom_exception(JSContext *ctx, const char *name, const char *msg) {
    JSValue glob = JS_GetGlobalObject(ctx);
    JSValue domex = JS_GetPropertyStr(ctx, glob, "DOMException");
    JSValue er;
    if (JS_IsFunction(ctx, domex)) {
        JSValue args[2] = { JS_NewString(ctx, msg), JS_NewString(ctx, name) };
        er = JS_CallConstructor(ctx, domex, 2, args);
        JS_FreeValue(ctx, args[0]);
        JS_FreeValue(ctx, args[1]);
        if (JS_IsException(er)) { JS_FreeValue(ctx, er); er = JS_UNDEFINED; }
    } else {
        er = JS_UNDEFINED;
    }
    JS_FreeValue(ctx, domex);
    JS_FreeValue(ctx, glob);
    if (JS_IsUndefined(er)) {
        er = JS_NewError(ctx);
        JS_SetPropertyStr(ctx, er, "name", JS_NewString(ctx, name));
        JS_SetPropertyStr(ctx, er, "message", JS_NewString(ctx, msg));
        if (strcmp(name, "IndexSizeError") == 0)
            JS_SetPropertyStr(ctx, er, "code", JS_NewInt32(ctx, 1));
    }
    return JS_Throw(ctx, er);
}
static JSValue nb_cdata_substringData(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_NewString(ctx, "");
    if (argc < 2) return JS_ThrowTypeError(ctx, "not enough arguments");
    uint32_t off = 0, cnt = 0;
    JS_ToUint32(ctx, &off, argv[0]);
    JS_ToUint32(ctx, &cnt, argv[1]);
    size_t nlen = n->text_len ? n->text_len : (n->text ? strlen(n->text) : 0);
    JSValue s = JS_NewStringLen(ctx, n->text ? n->text : "", nlen);
    JSValue lv = JS_GetPropertyStr(ctx, s, "length");
    uint32_t slen = 0;
    JS_ToUint32(ctx, &slen, lv);
    JS_FreeValue(ctx, lv);
    if (off > slen) {
        JS_FreeValue(ctx, s);
        return nb_throw_dom_exception(ctx, "IndexSizeError", "IndexSizeError: offset out of range");
    }
    if ((uint64_t)off + (uint64_t)cnt > slen) cnt = slen - off;
    JSAtom aslice = JS_NewAtom(ctx, "slice");
    JSValue args2[2] = { JS_NewInt32(ctx, (int32_t)off), JS_NewInt32(ctx, (int32_t)(off + cnt)) };
    JSValue sub = JS_Invoke(ctx, s, aslice, 2, args2);
    JS_FreeAtom(ctx, aslice);
    JS_FreeValue(ctx, args2[0]);
    JS_FreeValue(ctx, args2[1]);
    JS_FreeValue(ctx, s);
    return sub;
}
static JSValue nb_cdata_appendData(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_UNDEFINED;
    if (argc < 1) return JS_ThrowTypeError(ctx, "not enough arguments");
    size_t alen = 0;
    const char *a = JS_ToCStringLen(ctx, &alen, argv[0]);
    if (!a) return JS_EXCEPTION;
    const char *cur = n->text ? n->text : "";
    size_t l1 = n->text_len ? n->text_len : (n->text ? strlen(n->text) : 0);
    char *nv = (char *)malloc(l1 + alen + 1);
    if (nv) { memcpy(nv, cur, l1); memcpy(nv + l1, a, alen); nv[l1+alen]=0; }
    JS_FreeCString(ctx, a);
    if (!nv) return JS_ThrowOutOfMemory(ctx);
    JSValue argv1[1]; argv1[0] = JS_NewStringLen(ctx, nv, l1 + alen);
    JSValue r = nb_text_data_set(ctx, this_val, 1, argv1);
    JS_FreeValue(ctx, argv1[0]); free(nv);
    return r;
}
static JSValue nb_cdata_replaceData(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_UNDEFINED;
    if (argc < 3) return JS_ThrowTypeError(ctx, "not enough arguments");
    uint32_t off = 0, cnt = 0;
    JS_ToUint32(ctx, &off, argv[0]);
    JS_ToUint32(ctx, &cnt, argv[1]);
    size_t dlen = 0;
    const char *d = JS_ToCStringLen(ctx, &dlen, argv[2]);
    if (!d) return JS_EXCEPTION;
    size_t nlen = n->text_len ? n->text_len : (n->text ? strlen(n->text) : 0);
    JSValue s = JS_NewStringLen(ctx, n->text ? n->text : "", nlen);
    JSValue lv = JS_GetPropertyStr(ctx, s, "length");
    uint32_t slen = 0;
    JS_ToUint32(ctx, &slen, lv);
    JS_FreeValue(ctx, lv);
    if (off > slen) {
        JS_FreeValue(ctx, s);
        JS_FreeCString(ctx, d);
        return nb_throw_dom_exception(ctx, "IndexSizeError", "IndexSizeError: offset out of range");
    }
    if ((uint64_t)off + (uint64_t)cnt > slen) cnt = slen - off;
    JSValue dstr = JS_NewStringLen(ctx, d ? d : "", dlen);
    JS_FreeCString(ctx, d);

    JSAtom aslice = JS_NewAtom(ctx, "slice");
    JSAtom aconcat = JS_NewAtom(ctx, "concat");
    JSValue a1[2] = { JS_NewInt32(ctx, 0), JS_NewInt32(ctx, (int32_t)off) };
    JSValue s1 = JS_Invoke(ctx, s, aslice, 2, a1);
    JS_FreeValue(ctx, a1[0]); JS_FreeValue(ctx, a1[1]);
    JSValue a2[1] = { JS_NewInt32(ctx, (int32_t)(off + cnt)) };
    JSValue s2 = JS_Invoke(ctx, s, aslice, 1, a2);
    JS_FreeValue(ctx, a2[0]);
    JSValue tmp = JS_Invoke(ctx, s1, aconcat, 1, &dstr);
    JSValue res = JS_Invoke(ctx, tmp, aconcat, 1, &s2);

    JS_FreeAtom(ctx, aslice);
    JS_FreeAtom(ctx, aconcat);
    JS_FreeValue(ctx, s); JS_FreeValue(ctx, dstr);
    JS_FreeValue(ctx, s1); JS_FreeValue(ctx, s2); JS_FreeValue(ctx, tmp);

    if (JS_IsException(res)) return res;
    JSValue argv1[1] = { res };
    JSValue r = nb_text_data_set(ctx, this_val, 1, argv1);
    JS_FreeValue(ctx, res);
    return r;
}
static JSValue nb_cdata_insertData(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc < 2) return JS_ThrowTypeError(ctx, "not enough arguments");
    JSValue argv3[3];
    argv3[0] = JS_DupValue(ctx, argv[0]);
    argv3[1] = JS_NewInt32(ctx, 0);
    argv3[2] = JS_DupValue(ctx, argv[1]);
    JSValue r = nb_cdata_replaceData(ctx, this_val, 3, argv3);
    JS_FreeValue(ctx, argv3[0]); JS_FreeValue(ctx, argv3[1]); JS_FreeValue(ctx, argv3[2]);
    return r;
}
static JSValue nb_cdata_deleteData(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (argc < 2) return JS_ThrowTypeError(ctx, "not enough arguments");
    JSValue argv3[3];
    argv3[0] = JS_DupValue(ctx, argv[0]);
    argv3[1] = JS_DupValue(ctx, argv[1]);
    argv3[2] = JS_NewString(ctx, "");
    JSValue r = nb_cdata_replaceData(ctx, this_val, 3, argv3);
    JS_FreeValue(ctx, argv3[0]); JS_FreeValue(ctx, argv3[1]); JS_FreeValue(ctx, argv3[2]);
    return r;
}
static int nb_is_text_node(const NbNode *n) {
    return n && (!n->tag || n->tag[0] == '\0');
}
static JSValue nb_text_wholeText(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_NewString(ctx, "");
    if (!nb_is_text_node(n)) return JS_NewString(ctx, n->text ? n->text : "");
    NbNode *left = n;
    if (n->parent) {
        /* find leftmost of contiguous text run containing n */
        NbNode *run_start = NULL;
        for (NbNode *c = n->parent->first_child; c; c = c->next_sibling) {
            if (nb_is_text_node(c)) {
                if (!run_start) run_start = c;
                if (c == n) { left = run_start; break; }
            } else {
                run_start = NULL;
            }
        }
    }
    size_t total = 0;
    for (NbNode *p = left; p; p = p->next_sibling) {
        if (!nb_is_text_node(p)) break;
        { size_t tl = p->text_len ? p->text_len : (p->text ? strlen(p->text) : 0); total += tl; }
    }
    char *buf = (char *)malloc(total + 1);
    if (!buf) return JS_ThrowOutOfMemory(ctx);
    size_t off = 0;
    for (NbNode *p = left; p; p = p->next_sibling) {
        if (!nb_is_text_node(p)) break;
        if (p->text) {
            size_t l = p->text_len ? p->text_len : strlen(p->text);
            memcpy(buf + off, p->text, l);
            off += l;
        }
    }
    buf[off] = '\0';
    JSValue r = JS_NewStringLen(ctx, buf, off);
    free(buf);
    return r;
}
static JSValue nb_text_splitText(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_UNDEFINED;
    if (!nb_is_text_node(n)) return JS_UNDEFINED;
    int32_t off = 0;
    if (argc > 0) JS_ToInt32(ctx, &off, argv[0]);
    size_t nlen = n->text_len ? n->text_len : (n->text ? strlen(n->text) : 0);
    JSValue s = JS_NewStringLen(ctx, n->text ? n->text : "", nlen);
    JSValue lv = JS_GetPropertyStr(ctx, s, "length");
    int32_t len = 0;
    JS_ToInt32(ctx, &len, lv);
    JS_FreeValue(ctx, lv);
    if (off < 0 || off > len) {
        JS_FreeValue(ctx, s);
        return nb_throw_dom_exception(ctx, "IndexSizeError", "IndexSizeError: offset out of range");
    }
    JSAtom aslice = JS_NewAtom(ctx, "slice");
    JSValue a1[2] = { JS_NewInt32(ctx, 0), JS_NewInt32(ctx, off) };
    JSValue left = JS_Invoke(ctx, s, aslice, 2, a1);
    JS_FreeValue(ctx, a1[0]); JS_FreeValue(ctx, a1[1]);
    JSValue a2[1] = { JS_NewInt32(ctx, off) };
    JSValue right = JS_Invoke(ctx, s, aslice, 1, a2);
    JS_FreeValue(ctx, a2[0]);
    JS_FreeAtom(ctx, aslice);
    JS_FreeValue(ctx, s);
    if (JS_IsException(left) || JS_IsException(right)) {
        JS_FreeValue(ctx, left); JS_FreeValue(ctx, right);
        return JS_EXCEPTION;
    }
    JSValue argvL[1] = { left };
    JSValue rs = nb_text_data_set(ctx, this_val, 1, argvL);
    JS_FreeValue(ctx, rs);
    JS_FreeValue(ctx, left);

    size_t rlen = 0;
    const char *rstr = JS_ToCStringLen(ctx, &rlen, right);
    JS_FreeValue(ctx, right);
    NbNode *nn = calloc(1, sizeof(*nn));
    if (!nn) { JS_FreeCString(ctx, rstr); return JS_ThrowOutOfMemory(ctx); }
    nn->text = (char *)malloc(rlen + 1);
    if (nn->text) { memcpy(nn->text, rstr ? rstr : "", rlen); nn->text[rlen] = 0; nn->text_len = rlen; }
    JS_FreeCString(ctx, rstr);
    orphan_add(nn);
    JSValue w = push_node(ctx, nn);

    if (n->parent) {
        NbNode *ref = n->next_sibling;
        local_insert_before(n->parent, nn, ref);
        orphan_remove(nn);
        nb_mutation_notify_childlist(ctx, n->parent, nn, NULL, n, ref);
    }
    return w;
}
