/* nb_worker_sb_put_attr_escaped.c - attribute escaping helper (mechanical extract, single-TU include) */
/* Attribute values are stored in the blob as valid markup: setAttribute
 * escapes on write and parser/load blobs already came from markup, so the
 * serializer can emit the blob verbatim. A raw '"' would terminate the
 * quoted value and a raw '&' could start an entity. Per the HTML spec,
 * attribute mode escapes '&', '"' and U+00A0 but leaves '<'/'>' literal. */
static void sb_put_attr_escaped_len(SB *b, const char *s, size_t len) {
    if (!s) return;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == 0xC2 && i + 1 < len && (unsigned char)s[i + 1] == 0xA0) { sb_put(b, "&nbsp;"); i++; continue; }
        switch (c) {
        case '&': sb_put(b, "&amp;"); break;
        case '"': sb_put(b, "&quot;"); break;
        case 0:   sb_put(b, "&#0;"); break; /* preserve raw NUL in attr blob */
        default: { char one[2] = { (char)c, 0 }; sb_put(b, one); }
        }
    }
}
static void sb_put_attr_escaped(SB *b, const char *s) {
    if (!s) return;
    sb_put_attr_escaped_len(b, s, strlen(s));
}
