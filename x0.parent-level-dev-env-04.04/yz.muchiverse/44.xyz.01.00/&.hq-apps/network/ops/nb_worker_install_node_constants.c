/* nb_worker_install_node_constants.c - Node static type constants (mechanical extract, single-TU include) */
    /* Node static constants (2026-09-20): kevlar's wrz() compares
     * O.nodeType === Node.ELEMENT_NODE when deciding to wrap a lone node into
     * an array before materialization. Without these the comparison is
     * false-on-undefined and rendered elements are silently dropped. */
    {
        const struct { const char *name; int v; } nc[] = {
            {"ELEMENT_NODE", 1}, {"ATTRIBUTE_NODE", 2}, {"TEXT_NODE", 3},
            {"CDATA_SECTION_NODE", 4}, {"ENTITY_REFERENCE_NODE", 5},
            {"ENTITY_NODE", 6}, {"PROCESSING_INSTRUCTION_NODE", 7},
            {"COMMENT_NODE", 8}, {"DOCUMENT_NODE", 9},
            {"DOCUMENT_TYPE_NODE", 10}, {"DOCUMENT_FRAGMENT_NODE", 11},
            {"NOTATION_NODE", 12},
        };
        for (size_t i = 0; i < sizeof(nc)/sizeof(nc[0]); i++) {
            JS_SetPropertyStr(ctx, Nf, nc[i].name, JS_NewInt32(ctx, nc[i].v));
            JS_SetPropertyStr(ctx, Np, nc[i].name, JS_NewInt32(ctx, nc[i].v));
        }
    }
