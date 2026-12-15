#ifndef NB_DOM_H
#define NB_DOM_H

#include <stddef.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* nb_dom.c — a compact, tolerant HTML tag tree + pre-order serializer.
 * Phase 1 step 1 of the NB-JS persistent-worker plan. The manager parses
 * the fetched HTML once into a node tree and serializes it to fetch.dom;
 * the (future) worker reads that file and rebuilds the tree in its own
 * heap for lazy QuickJS accessors. This file has zero JS/engine deps.
 *
 * Intentionally NOT a full HTML5 parser: keeps the ELEMENT and its source
 * TEXT for script/style/title/noscript/textarea (raw-text/RCDATA bodies are
 * data, never markup), skips comments, handles void elements + a few common
 * real-page auto-close cases, and otherwise requires well-formed-ish nesting. If a
 * page's markup defeats the parser, it degrades gracefully (text-only,
 * no crash) — the manager falls back to its existing linear extractor.
 */

typedef struct NbNode {
    char *tag;          /* canonical lowercase tag for internal matching, e.g. "div" */
    char *id;           /* id attr value, or NULL */
    char *cls;          /* class attr value (space-joined as-is), or NULL */
    char *attrs;        /* raw attribute blob, or NULL (see nb_attr_get) */
    size_t attrs_len;   /* byte length of attrs blob, valid when attrs != NULL */
    char *text;         /* text data, or NULL; may contain embedded NUL */
    size_t text_len;    /* byte length of text, valid when text != NULL */
    /* Optional DOM identity metadata for JS-exposed nodes (runtime-created).
     * When NULL, callers derive legacy/default behavior from tag/context. */
    char *ns;           /* namespace URI, or NULL */
    char *local_name;   /* localName, or NULL */
    char *qname;        /* qualified name, or NULL */
    char *ns_attrs;     /* NS attr blob: "ns\x1fqname\x1value\x1e" ... */
    struct NbNode *parent;
    struct NbNode *host;    /* #shadow-root only: host element (worker-local,
                               never serialized; isConnected follows it) */
    struct NbNode *first_child;
    struct NbNode *next_sibling;
    struct NbNode *last_child;
    struct NbNode *orphan_next; /* detached-node free list linkage ONLY.
                               * Never share next_sibling for this: a node
                               * linked into both lists cycles whichever
                               * walk follows the shared field (measured
                               * 2026-12-09: worker spinning in orphan walks
                               * during ChildNode.before() on a Comment). */
    /* Worker-local element scroll offsets (scrollLeft/scrollTop). The renderer
     * owns the native pane scroll, so these record what the page set and read
     * back, exactly like window.scrollTo's g_scroll_x/g_scroll_y. Kept on the
     * node (not a side table) so a freed node cannot pass its value to a new
     * node allocated at the same address. Never serialized; load zeroes it. */
    double scroll_x, scroll_y;
} NbNode;

/* Parse a whole HTML document. Returns a root NbNode* (a synthetic
 * <#document> node) or NULL on failure. Caller frees with nb_node_free. */
NbNode *nb_parse_html(const char *html, size_t len);
NbNode *nb_parse_html_nodes(const char *html, size_t len);

/* Serialize a tree to `out` in pre-order with the plan §3 wire format:
 *   N|<tag>|<id>|<cls>|<textlen>|<text>|<attrlen>|<attrs>\n   a node
 *   D\n   (first emit) ... then N... children ... U\n   close/back-up
 * Text and attr blobs are length-prefixed so they may contain newlines
 * and '|'. Returns number of nodes written, or -1 on error. */
long nb_serialize(FILE *out, const NbNode *root);

/* Quirks-mode flag for the most recently parsed/loaded document. */
extern int nb_dom_quirks;

/* Deserialize a tree written by nb_serialize back into a fresh NbNode
 * tree (the worker rebuilds the manager's fetch.dom in its own heap —
 * no shared memory / ABI coupling). Returns a root NbNode* (a synthetic
 * <#document> node) or NULL on malformed input / hitting the node cap.
 * Caller frees with nb_node_free. */
NbNode *nb_dom_load(FILE *in);

/* Decode HTML entities in [p,p+n) into out (caller provides buffer, typically >= 4*n+1). */
size_t nb_decode_entities(const char *p, size_t n, char *out, int allow_nul);

/* Value (decoded) of a single named attribute, or "" if absent. */
const char *nb_attr_get(const NbNode *n, const char *name);
/* Like nb_attr_get but returns value length (decoded). out may be NULL. */
const char *nb_attr_get_len(const NbNode *n, const char *name, size_t *out_len);

/* Presence of a named attribute, including bare valueless ones
 * (`<option selected>`). nb_attr_get() returns "" for those, so it cannot
 * answer "is this boolean attribute set?" — see the note in nb_dom.c. */
int nb_attr_has(const NbNode *n, const char *name);

/* Free an entire tree. */
void nb_node_free(NbNode *root);

/* Count nodes (for the 50k cap). */
long nb_count(const NbNode *root);

#ifdef __cplusplus
}
#endif

#endif /* NB_DOM_H */
