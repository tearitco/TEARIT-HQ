/* nb_worker_split_lines.c - LOAD frame field splitter (mechanical extract, single-TU include) */
/* Split g_rbuf into the LOAD fields, copying each into a target buffer.
 * LOAD payload layout (newline-delimited):
 *   line 0 = "LOAD"
 *   line 1 = page.js path
 *   line 2 = fetch.dom path
 *   line 3 = href
 *   line 4 = title
 *   line 5 = css path
 *   line 6 = viewport width
 *   line 7 = viewport height
 *   line 8 = scrollbar gutter width (renderer decision)
 *   line 9 = method
 *   line 10 = post body
 *   line 11 = multipart spec
 *   line 12 = rendered row pitch (renderer ROW_H; 0/absent = reference pitch)
 */
static void split_lines(char *fields[13]) {
    int fi = 0;
    char *p = g_rbuf;
    fields[0] = p;
    for (size_t i = 0; i < g_rlen; i++) {
        if (g_rbuf[i] == '\n') {
            g_rbuf[i] = 0;
            if (i + 1 < g_rlen && fi < 12) fields[++fi] = &g_rbuf[i + 1];
        }
    }
    for (int k = fi + 1; k < 13; k++) fields[k] = NULL;
}
