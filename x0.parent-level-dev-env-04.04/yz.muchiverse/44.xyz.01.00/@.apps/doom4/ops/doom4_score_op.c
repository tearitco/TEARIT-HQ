/*
 * doom4_score_op - score a Doom 4 style action ledger.
 *
 * Usage: doom4_score_op <ledger_file>
 *
 * Reads the ledger and prints exactly one line to stdout: "SCORE <n>".
 * Ledger lines are matched exactly against the known actions below.
 * Exits 2 when the path is missing (no argument given, or the file
 * cannot be opened), and 0 otherwise.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

struct action {
    const char *line;
    int points;
};

static const struct action actions[] = {
    { "JUMP | player", 1 },
    { "CROUCH | player", 1 },
    { "VAULT | player", 2 },
    { "HIT | skin | 10", 1 },
    { "HIT | muscle | 15", 2 },
    { "HIT | bone | 25", 3 },
    { "HIT | organ | 40", 5 },
};

static int points_for(const char *line, size_t len)
{
    size_t i;

    for (i = 0; i < sizeof actions / sizeof actions[0]; i++) {
        if (len == strlen(actions[i].line) &&
            memcmp(line, actions[i].line, len) == 0)
            return actions[i].points;
    }
    return 0;
}

int main(int argc, char *argv[])
{
    FILE *ledger;
    char *line = NULL;
    size_t cap = 0;
    ssize_t len;
    long long score = 0;

    if (argc < 2)
        return 2;

    ledger = fopen(argv[1], "r");
    if (ledger == NULL)
        return 2;

    while ((len = getline(&line, &cap, ledger)) != -1) {
        if (len > 0 && line[len - 1] == '\n')
            line[--len] = '\0';
        score += points_for(line, (size_t)len);
    }

    free(line);
    fclose(ledger);

    printf("SCORE %lld\n", score);
    return 0;
}
