/* nb_worker_node_insert_arg.c - element insertion arg helper and mode macros (mechanical extract, single-TU include) */
/* ==================== Element/Node methods (2026-11-02) ====================
 *
 * WHY: a probe of the shipped engine (tests/probe_fingerprint.js, group
 * elementMethods.missing) found prepend, append, before, after, replaceWith,
 * remove, matches, closest, cloneNode, isEqualNode, getClientRects,
 * scrollIntoView, replaceChildren, element.querySelector/querySelectorAll and
 * element.getElementsBy* all absent. glassdoor.com's own page script throws
 * "TypeError: not a function" at `t.prepend(e)` - i.e. exactly here - and
 * these are bread-and-butter methods on any real page, not anything
 * site-specific, which is why they are worth building once properly.
 *
 * WHERE: installed on Element.prototype / Node.prototype in
 * install_dom_classes, so every element gets them - including ones created
 * later by createElement - which is how a browser exposes them. The natives
 * resolve `this` through get_node(), so it does not matter that the wrapper
 * also carries many of its older methods as own properties.
 *
 * WHAT IS DELIBERATELY NOT SPEC: these take Nodes and strings (a string
 * becomes a Text node). A DocumentFragment inserts as ONE node rather than
 * being expanded into its children, because the worker has no fragment node
 * type; inserting a node into itself or into its own descendant is skipped
 * rather than raising HierarchyRequestError. Both are noted where they
 * matter; neither is something an observed page depends on. */

#define NBI_APPEND  0
#define NBI_PREPEND 1
#define NBI_BEFORE  2
#define NBI_AFTER   3
#define NBI_REPLACE_CHILDREN 4

/* Resolve argument v into a DOM node (text node for string, existing node for object).
 * Does not detach; caller must validate then detach+orphan_remove before linking. */
static NbNode *nbi_resolve(JSContext *ctx, JSValueConst v) {
    NbNode *n = NULL;
    if (JS_IsString(v)) {
        const char *s = JS_ToCString(ctx, v);
        if (!s) return NULL;
        n = calloc(1, sizeof(*n));
        if (n) { n->text = strdup(s); n->text_len = n->text ? strlen(n->text) : 0; orphan_add(n); }
        JS_FreeCString(ctx, s);
        return n;
    } else if (JS_IsObject(v)) {
        n = get_node(ctx, v);
        if (n) return n;
        JSValue nt = JS_GetPropertyStr(ctx, v, "nodeType");
        int32_t nodeType = 0; JS_ToInt32(ctx, &nodeType, nt); JS_FreeValue(ctx, nt);
        if (nodeType == 10) {
            n = calloc(1, sizeof(*n));
            if (n) { n->tag = strdup("#doctype"); orphan_add(n); }
            return n;
        }
        /* not a DOM node - fall through to string conversion */
    }
    /* non-node: DOM spec converts to string; handle common cases */
    if (!JS_IsUndefined(v) && !JS_IsNull(v)) {
        const char *s = JS_ToCString(ctx, v);
        if (!s) return NULL;
        n = calloc(1, sizeof(*n));
        if (n) { n->text = strdup(s); n->text_len = n->text ? strlen(n->text) : 0; orphan_add(n); }
        JS_FreeCString(ctx, s);
        return n;
    }
    if (JS_IsNull(v)) {
        n = calloc(1, sizeof(*n));
        if (n) { n->text = strdup("null"); n->text_len = n->text ? strlen(n->text) : 0; orphan_add(n); }
        return n;
    }
    if (JS_IsUndefined(v)) {
        n = calloc(1, sizeof(*n));
        if (n) { n->text = strdup("undefined"); n->text_len = n->text ? strlen(n->text) : 0; orphan_add(n); }
        return n;
    }
    return NULL;
}

