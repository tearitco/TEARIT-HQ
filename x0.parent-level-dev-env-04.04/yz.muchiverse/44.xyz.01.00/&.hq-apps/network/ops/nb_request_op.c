/* nb_request_op - write ONE request line for the network browser manager (2026-12-06; it replaced nb_side_op and covers the dead Stop button).
 *   nb_request_op <request-line> <house_root> [extra args the renderer appends are ignored]
 * Writes "<request-line>\n" to <house_root>/#.desktop/network_browser_request.txt, the single-slot file the manager consumes (the same file the
 * nb_write_*.sh scripts write). Used for: "stop:" (the toolbar Stop button; its old script nb_write_stop.sh never existed), "sidetoggle:left" and
 * "sidetoggle:right" (the minimize / restore of the side columns, D203). Only known request lines are accepted, so an action cannot write a fetch.
 * Exit 0 ok, 2 usage / unknown line, 3 cannot write. Build: gcc -std=c11 -Wall -O2 -o ops/+x/nb_request_op.+x ops/nb_request_op.c (build.sh does it). */
#include <stdio.h>
#include <string.h>
int main(int argc, char **argv) {
    static const char *ok[] = { "stop:", "sidetoggle:left", "sidetoggle:right", NULL };
    char path[4096];
    int i, known = 0;
    if (argc < 3) { fprintf(stderr, "usage: nb_request_op <stop:|sidetoggle:left|sidetoggle:right> <house_root>\n"); return 2; }
    for (i = 0; ok[i]; i++) if (!strcmp(argv[1], ok[i])) known = 1;
    if (!known) { fprintf(stderr, "nb_request_op: unknown request line\n"); return 2; }
    snprintf(path, sizeof path, "%s/#.desktop/network_browser_request.txt", argv[2]);
    FILE *f = fopen(path, "w");
    if (!f) { perror("nb_request_op"); return 3; }
    fprintf(f, "%s\n", argv[1]);
    return fclose(f) == 0 ? 0 : 3;
}
