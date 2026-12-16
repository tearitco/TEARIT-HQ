/* nb_worker_node_text_content.c - node textContent helper (mechanical extract, single-TU include) */
static void node_text_content(const NbNode *n, SB *b) {
    if (!n) return;
    if (n->tag && (!strcmp(n->tag, "#comment") || !strcmp(n->tag, "#pi"))) {
        size_t nlen = n->text_len ? n->text_len : (n->text ? strlen(n->text) : 0);
        sb_put_n(b, n->text, nlen);
        return;
    }
    {
        size_t nlen = n->text_len ? n->text_len : (n->text ? strlen(n->text) : 0);
        sb_put_n(b, n->text, nlen);
    }
    for (const NbNode *c = n->first_child; c; c = c->next_sibling) {
        if (c->tag && (!strcmp(c->tag, "#comment") || !strcmp(c->tag, "#pi"))) continue;
        node_text_content(c, b);
    }
}
