/* music_search_op - writes ONE search command into music-player-hq's action
 * file. The SEARCH line's <cli_io> action calls this; no shell is involved.
 *
 *   cli_io: music_search_op.+x search <pkg> <house> '<typed text>'
 *           (the renderer appends pkg, house and the text, shell-quoted)
 *
 * Writes <pkg>/music_player_action.txt as "seq=N" / "cmd=SEARCH:<text>" -
 * the same file the MUS_* verbs write; the manager's poll_action() hands it
 * to do_cmd(). N is the seq already in that file + 1 (no counter file of
 * its own). Written tmp + rename, so the manager never reads half a command.
 * Empty text = "SEARCH:" = show all again.
 *
 * The text is untrusted: control bytes become spaces, surrounding spaces are
 * dropped, length is capped at FILTER_MAX-1. Build (by the manager's build
 * script): gcc -std=c11 -Wall -Wextra -O2 -o +x/music_search_op.+x music_search_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#define FILTER_MAX 64      /* must match music_player_manager.c */
#define PATHB      4096

int main(int argc, char **argv) {
    if (argc < 3) return 2;
    if (strcmp(argv[1], "search") != 0) return 0;     /* unknown verb: nothing */
    const char *pkg  = argv[2];
    const char *text = (argc >= 5) ? argv[4] : "";

    /* sanitize the typed text (same rules as set_filter in the manager) */
    char tmp[FILTER_MAX];
    size_t k = 0;
    for (size_t i = 0; text[i] && k + 1 < sizeof(tmp); i++) {
        unsigned char c = (unsigned char)text[i];
        tmp[k++] = (c < 0x20 || c == 0x7f) ? ' ' : (char)c;
    }
    tmp[k] = '\0';
    size_t start = 0;
    while (start < k && tmp[start] == ' ') start++;
    while (k > start && tmp[k - 1] == ' ') k--;
    char clean[FILTER_MAX];
    memcpy(clean, tmp + start, k - start);
    clean[k - start] = '\0';

    char ap[PATHB], tp[PATHB];
    int n1 = snprintf(ap, sizeof(ap), "%s/music_player_action.txt", pkg);
    int n2 = snprintf(tp, sizeof(tp), "%s/music_player_action.txt.tmp", pkg);
    if (n1 < 0 || n1 >= (int)sizeof(ap) || n2 < 0 || n2 >= (int)sizeof(tp)) return 1;

    /* the seq already in the action file (0 if there is none yet) */
    long seq = 0;
    FILE *f = fopen(ap, "r");
    if (f) {
        char line[256];
        while (fgets(line, sizeof(line), f)) {
            if (strncmp(line, "seq=", 4) == 0) {
                char *end = NULL;
                long v = strtol(line + 4, &end, 10);
                if (end != line + 4 && v >= 0 && v < INT_MAX - 1) seq = v;
                break;
            }
        }
        fclose(f);
    }

    f = fopen(tp, "w");
    if (!f) return 1;
    int ok = fprintf(f, "seq=%ld\ncmd=SEARCH:%s\n", seq + 1, clean) >= 0;
    if (fclose(f) != 0) ok = 0;
    if (!ok) { remove(tp); return 1; }
    if (rename(tp, ap) != 0) { remove(tp); return 1; }
    return 0;
}
