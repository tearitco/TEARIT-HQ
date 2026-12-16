#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WIN_LINE    "WIN | player"
#define VAULT_LINE  "VAULT | player"

/* Return 1 if line (of length len, possibly ending in '\n') is exactly target. */
static int line_equals(const char *line, size_t len, const char *target)
{
    size_t tlen = strlen(target);

    if (len > 0 && line[len - 1] == '\n')
        len--;
    return len == tlen && memcmp(line, target, tlen) == 0;
}

int main(int argc, char **argv)
{
    FILE *f;
    char *line = NULL;
    size_t cap = 0;
    ssize_t n;
    int vault_count = 0;
    int has_win = 0;
    int need_newline = 0;

    if (argc != 2) {
        fprintf(stderr, "Usage: %s <ledger_file>\n", argv[0]);
        return 2;
    }

    f = fopen(argv[1], "r");
    if (f == NULL)
        return 2;

    while ((n = getline(&line, &cap, f)) != -1) {
        if (line_equals(line, (size_t)n, WIN_LINE))
            has_win = 1;
        else if (line_equals(line, (size_t)n, VAULT_LINE))
            vault_count++;
        need_newline = (n == 0 || line[n - 1] != '\n');
    }

    free(line);
    fclose(f);

    if (has_win)
        return 0;

    if (vault_count >= 3) {
        FILE *out = fopen(argv[1], "a");

        if (out == NULL)
            return 2;
        if (need_newline)
            fputc('\n', out);
        fputs(WIN_LINE "\n", out);
        fclose(out);
    }

    return 0;
}
