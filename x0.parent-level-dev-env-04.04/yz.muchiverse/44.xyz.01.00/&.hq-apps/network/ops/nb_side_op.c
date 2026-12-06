/* nb_side_op - the network browser's sidebar toggle (2026-12-06, owner: minimize the left and right sidebars, like rpg-edit).
 *   nb_side_op <left|right> <house_root> [extra args the renderer appends are ignored]
 * Writes ONE request line, "sidetoggle:left" or "sidetoggle:right", to <house_root>/#.desktop/network_browser_request.txt (the same single-slot request
 * file nb_write_reload.sh uses). The manager flips the preference in #.desktop/network_browser_sides.txt and republishes the page.
 * Exit 0 ok, 2 usage, 3 cannot write. Build: gcc -std=c11 -Wall -O2 -o ops/+x/nb_side_op.+x ops/nb_side_op.c (build.sh does it). */
#include <stdio.h>
#include <string.h>
int main(int argc, char **argv) {
    char path[4096];
    if (argc < 3 || (strcmp(argv[1], "left") && strcmp(argv[1], "right"))) { fprintf(stderr, "usage: nb_side_op <left|right> <house_root>\n"); return 2; }
    snprintf(path, sizeof path, "%s/#.desktop/network_browser_request.txt", argv[2]);
    FILE *f = fopen(path, "w");
    if (!f) { perror("nb_side_op"); return 3; }
    fprintf(f, "sidetoggle:%s\n", argv[1]);
    return fclose(f) == 0 ? 0 : 3;
}
