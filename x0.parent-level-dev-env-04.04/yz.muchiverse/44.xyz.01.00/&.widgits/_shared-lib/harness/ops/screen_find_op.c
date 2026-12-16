/* screen_find_op - the EYES of a "stranger" harness case (2026-11-28, BOOK 16.game presentations doc section 14): read only what a window's own screen feed says.
 * The feed is what the khtpm renderer writes for every window: <house>/#.desktop/ascii_frames/<pid>.frame.txt (the words, one nav row per line: `[>] 44. search: `)
 * and <pid>.<seq>.objects.pdl (one OBJECT row per element with id, x y w h in window pixels, nav number and label). A stranger may use no other file.
 *   screen_find_op label <objects.pdl> <text>   first OBJECT whose label contains <text> (case-insensitive): prints `id=<id> nav=<n> click=<cx>,<cy> label=<label>` (cx,cy = the centre, the point a person clicks). exit 0, else 1 `not on screen: <text>`
 *   screen_find_op has   <frame.txt>   <text>   exit 0 if the words are on the screen (case-insensitive substring of any line), else 1
 *   screen_find_op focus <frame.txt>            prints the label of the row marked `[>]` (the focused nav row); exit 1 if none
 *   screen_find_op rows  <frame.txt>   <first-nav> <last-nav>   prints how many nav rows (`[ ] N. label`) lie in that number range
 * Exit 2 on a usage or read error. COST: one short process, reads a file of a few KB. Harness: cases/book_search_stranger.pdl. Build: gcc -std=gnu11 -Wall -Wextra -O2 -o screen_find_op.+x screen_find_op.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>

static int has_ci(const char *hay, const char *needle) { return strcasestr(hay, needle) != NULL; }
static int intval(const char *line, const char *key) { char k[40]; snprintf(k, sizeof k, " %s=", key); const char *p = strstr(line, k); return p ? atoi(p + strlen(k)) : -1; }

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: screen_find_op label|has|focus|rows <file> [args]\n"); return 2; }
    FILE *f = fopen(argv[2], "r"); if (!f) { fprintf(stderr, "cannot read %s\n", argv[2]); return 2; }
    char ln[2048];
    if (!strcmp(argv[1], "label") && argc == 4) {
        while (fgets(ln, sizeof ln, f)) {
            if (strncmp(ln, "OBJECT ", 7)) continue;
            ln[strcspn(ln, "\r\n")] = 0;
            char *lab = strstr(ln, " label="); if (!lab || !has_ci(lab + 7, argv[3])) continue;
            char id[96] = "", *ip = strstr(ln, " id="); if (ip) sscanf(ip + 4, "%95s", id);
            int x = intval(ln, "x"), y = intval(ln, "y"), w = intval(ln, "w"), h = intval(ln, "h"), nav = intval(ln, "nav");
            printf("id=%s nav=%d click=%d,%d label=%s\n", id, nav, x + w / 2, y + h / 2, lab + 7); fclose(f); return 0;
        }
        fclose(f); printf("not on screen: %s\n", argv[3]); return 1;
    }
    if (!strcmp(argv[1], "has") && argc == 4) { while (fgets(ln, sizeof ln, f)) if (has_ci(ln, argv[3])) { fclose(f); return 0; } fclose(f); printf("not on screen: %s\n", argv[3]); return 1; }
    if (!strcmp(argv[1], "focus") && argc == 3) {
        while (fgets(ln, sizeof ln, f)) { char *p = strstr(ln, "[>]"); if (!p) continue; p += 3; while (*p == ' ') p++; while (isdigit((unsigned char)*p)) p++; if (*p == '.') p++; while (*p == ' ') p++; ln[strcspn(ln, "\r\n")] = 0; printf("%s\n", p); fclose(f); return 0; }
        fclose(f); printf("no focused row\n"); return 1;
    }
    if (!strcmp(argv[1], "rows") && argc == 5) {
        int lo = atoi(argv[3]), hi = atoi(argv[4]), n = 0;
        while (fgets(ln, sizeof ln, f)) { char *p = strstr(ln, "] "); if (!p || (ln[strspn(ln, " ")] != '[')) continue; p += 2; int nav = atoi(p); if (nav >= lo && nav <= hi && strchr(p, '.')) n++; }
        fclose(f); printf("%d\n", n); return 0;
    }
    fclose(f); fprintf(stderr, "usage: screen_find_op label|has|focus|rows <file> [args]\n"); return 2;
}
