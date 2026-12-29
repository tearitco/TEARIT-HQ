/* bond_op: relationship bonds between colleagues from their gifts, favours and trades (owner 2026-12-29). Same shape as the pets' plan (BOOK 13.agent-coms/GROK/ANSWERS-FROM-CLAUDE.md:
 * append-only BOND rows, the score is DERIVED per pair and never stored).
 * Usage: bond_op <ledger> add <from> <to> <kind> [note]   kind = gift | returned (given back asking for improvements) | favor-asked | favor-done | trade
 *        bond_op <ledger> score [<a> <b>]                 one "a b score rows" line per pair
 *        bond_op <ledger> feel <a> <b>   what <a> feels about <b>: sentimental_value = 2 per gift received + 1 per time <a> asked for improvements (shared history),
 *                                        guilt_of_reciprocation = gifts received not yet answered by a gift or a favour done (first guesses; concept rows in @.apps/org-chart/concepts.pdl)
 * Weights (first guesses, change them here): gift 2, returned 1, favor-asked 0, favor-done 2, trade 3. Ledger capped at 64 KB (older file kept as .old, 128 KB in all; one row per event).
 * Exit 0, 2 usage, 3 refused. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o +x/bond_op.+x bond_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
static const char *KIND[] = { "gift", "returned", "favor-asked", "favor-done", "trade" }; static const int W[] = { 2, 1, 0, 2, 3 };
typedef struct { char a[32], b[32]; int score, rows; } Pair;
int main(int argc, char **argv) {
    if (argc >= 6 && !strcmp(argv[2], "add")) {
        int k = 0; while (k < 5 && strcmp(argv[5], KIND[k])) k++;
        if (k == 5 || !strcmp(argv[3], argv[4]) || strchr(argv[3], '|') || strchr(argv[4], '|') || strlen(argv[3]) > 31 || strlen(argv[4]) > 31) { fputs("refused\n", stderr); return 3; }
        struct stat s; if (!stat(argv[1], &s) && s.st_size > 65536) { char old[4096]; snprintf(old, sizeof old, "%s.old", argv[1]); rename(argv[1], old); }
        FILE *f = fopen(argv[1], "a"); if (!f) { perror(argv[1]); return 1; }
        char note[161]; snprintf(note, sizeof note, "%s", argc > 6 ? argv[6] : ""); for (char *p = note; *p; p++) if (*p == '|' || *p == '\n') *p = ' ';
        fprintf(f, "BOND|%ld|%s|%s|%s|%s\n", (long)time(NULL), argv[3], argv[4], KIND[k], note); return fclose(f) != 0;
    }
    if (argc == 5 && !strcmp(argv[2], "feel")) {                       /* what <a> feels about <b>: both derived, never stored */
        int got = 0, back = 0, revised = 0; char old[4096], line[512]; snprintf(old, sizeof old, "%s.old", argv[1]); const char *src[2] = { old, argv[1] };
        for (int s = 0; s < 2; s++) { FILE *f = fopen(src[s], "r"); if (!f) continue;
            while (fgets(line, sizeof line, f)) { char *t = strtok(line, "|"), *ts = strtok(NULL, "|"), *from = strtok(NULL, "|"), *to = strtok(NULL, "|"), *kind = strtok(NULL, "|\n");
                if (!t || strcmp(t, "BOND") || !ts || !from || !to || !kind) continue;
                int in = !strcmp(from, argv[4]) && !strcmp(to, argv[3]), out = !strcmp(from, argv[3]) && !strcmp(to, argv[4]);
                if (in && !strcmp(kind, "gift")) got++;
                if (out && (!strcmp(kind, "gift") || !strcmp(kind, "favor-done"))) back++;
                if (out && !strcmp(kind, "returned")) revised++;
                if ((in || out) && !strcmp(kind, "trade")) { got += in; back += out; } }
            fclose(f); }
        printf("sentimental_value %d\nguilt_of_reciprocation %d\n", got ? 2 * got + revised : 0, got > back ? got - back : 0); return 0;
    }
    if (argc < 3 || strcmp(argv[2], "score")) { fputs("usage: bond_op <ledger> add <from> <to> <kind> [note] | score [a b]\n", stderr); return 2; }
    static Pair p[256]; int n = 0; char old[4096], line[512]; snprintf(old, sizeof old, "%s.old", argv[1]); const char *src[2] = { old, argv[1] };
    for (int s = 0; s < 2; s++) { FILE *f = fopen(src[s], "r"); if (!f) continue;
        while (fgets(line, sizeof line, f)) { char *t = strtok(line, "|"), *ts = strtok(NULL, "|"), *from = strtok(NULL, "|"), *to = strtok(NULL, "|"), *kind = strtok(NULL, "|\n");
            if (!t || strcmp(t, "BOND") || !ts || !from || !to || !kind) continue;
            int k = 0; while (k < 5 && strcmp(kind, KIND[k])) k++; if (k == 5) continue;
            const char *a = strcmp(from, to) < 0 ? from : to, *b = a == from ? to : from; int i = 0; while (i < n && (strcmp(p[i].a, a) || strcmp(p[i].b, b))) i++;
            if (i == n) { if (n == 256) continue; snprintf(p[n].a, 32, "%s", a); snprintf(p[n].b, 32, "%s", b); n++; }
            p[i].score += W[k]; p[i].rows++; }
        fclose(f); }
    for (int i = 0; i < n; i++) if (argc < 5 || (!strcmp(p[i].a, argv[3]) && !strcmp(p[i].b, argv[4])) || (!strcmp(p[i].a, argv[4]) && !strcmp(p[i].b, argv[3]))) printf("%s %s %d %d\n", p[i].a, p[i].b, p[i].score, p[i].rows);
    return 0;
}
