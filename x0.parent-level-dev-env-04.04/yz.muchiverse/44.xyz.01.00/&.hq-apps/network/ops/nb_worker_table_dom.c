/* nb_worker_table_dom.c - minimal HTML table DOM getters/methods (targeted WPT fix) */
static JSValue nb_el_tBodies(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    JSValue arr = JS_NewArray(ctx);
    uint32_t idx = 0;
    if (n) {
        for (NbNode *c = n->first_child; c; c = c->next_sibling) {
            if (c->tag && strcmp(c->tag, "tbody") == 0)
                JS_SetPropertyUint32(ctx, arr, idx++, push_node(ctx, c));
        }
    }
    return arr;
}

static void nb_table_collect_rows(JSContext *ctx, NbNode *n, JSValue arr, uint32_t *idx) {
    if (!n) return;
    for (NbNode *c = n->first_child; c; c = c->next_sibling) {
        if (c->tag && strcmp(c->tag, "tr") == 0)
            JS_SetPropertyUint32(ctx, arr, (*idx)++, push_node(ctx, c));
    }
}

static JSValue nb_el_table_rows(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    JSValue arr = JS_NewArray(ctx);
    uint32_t idx = 0;
    if (n) {
        for (NbNode *c = n->first_child; c; c = c->next_sibling) {
            if (c->tag && strcmp(c->tag, "thead") == 0) nb_table_collect_rows(ctx, c, arr, &idx);
        }
        for (NbNode *c = n->first_child; c; c = c->next_sibling) {
            if (c->tag && strcmp(c->tag, "tbody") == 0) nb_table_collect_rows(ctx, c, arr, &idx);
        }
        for (NbNode *c = n->first_child; c; c = c->next_sibling) {
            if (c->tag && strcmp(c->tag, "tfoot") == 0) nb_table_collect_rows(ctx, c, arr, &idx);
        }
        /* rows directly in table (rare/invalid, but cheap to support) */
        for (NbNode *c = n->first_child; c; c = c->next_sibling) {
            if (c->tag && strcmp(c->tag, "tr") == 0)
                JS_SetPropertyUint32(ctx, arr, idx++, push_node(ctx, c));
        }
    }
    return arr;
}

static JSValue nb_el_section_rows(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    JSValue arr = JS_NewArray(ctx);
    uint32_t idx = 0;
    nb_table_collect_rows(ctx, n, arr, &idx);
    return arr;
}

static JSValue nb_el_tr_cells(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)argc; (void)argv;
    NbNode *n = get_this(ctx, this_val);
    JSValue arr = JS_NewArray(ctx);
    uint32_t idx = 0;
    if (n) {
        for (NbNode *c = n->first_child; c; c = c->next_sibling) {
            if (c->tag && (strcmp(c->tag, "td") == 0 || strcmp(c->tag, "th") == 0))
                JS_SetPropertyUint32(ctx, arr, idx++, push_node(ctx, c));
        }
    }
    return arr;
}

static int nb_table_row_count(NbNode *table) {
    int count = 0;
    if (!table) return 0;
    for (NbNode *s = table->first_child; s; s = s->next_sibling) {
        if (!s->tag) continue;
        if (strcmp(s->tag, "thead") == 0 || strcmp(s->tag, "tbody") == 0 || strcmp(s->tag, "tfoot") == 0) {
            for (NbNode *r = s->first_child; r; r = r->next_sibling)
                if (r->tag && strcmp(r->tag, "tr") == 0) count++;
        } else if (strcmp(s->tag, "tr") == 0) count++;
    }
    return count;
}

static NbNode *nb_table_row_at(NbNode *table, int index) {
    int i = 0;
    if (!table) return NULL;
    for (NbNode *s = table->first_child; s; s = s->next_sibling) {
        if (!s->tag) continue;
        if (strcmp(s->tag, "thead") == 0 || strcmp(s->tag, "tbody") == 0 || strcmp(s->tag, "tfoot") == 0) {
            for (NbNode *r = s->first_child; r; r = r->next_sibling) {
                if (r->tag && strcmp(r->tag, "tr") == 0) {
                    if (i == index) return r;
                    i++;
                }
            }
        }
    }
    for (NbNode *s = table->first_child; s; s = s->next_sibling) {
        if (s->tag && strcmp(s->tag, "tr") == 0) {
            if (i == index) return s;
            i++;
        }
    }
    return NULL;
}

static void nb_remove_nbnode(NbNode *n) {
    if (!n || !n->parent) return;
    NbNode *p = n->parent;
    NbNode *prev = NULL;
    for (NbNode *c = p->first_child; c; prev = c, c = c->next_sibling) {
        if (c == n) {
            if (prev) prev->next_sibling = c->next_sibling;
            else p->first_child = c->next_sibling;
            if (p->last_child == c) p->last_child = prev;
            c->parent = NULL;
            c->next_sibling = NULL;
            return;
        }
    }
}

static JSValue nb_el_table_deleteRow(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *table = get_this(ctx, this_val);
    if (!table) return JS_UNDEFINED;
    int32_t idx = -1;
    if (argc > 0) JS_ToInt32(ctx, &idx, argv[0]);
    int count = nb_table_row_count(table);
    if (idx == -1) idx = count - 1;
    if (idx < 0 || idx >= count) return JS_ThrowRangeError(ctx, "IndexSizeError");
    NbNode *row = nb_table_row_at(table, idx);
    if (row) nb_remove_nbnode(row);
    return JS_UNDEFINED;
}
