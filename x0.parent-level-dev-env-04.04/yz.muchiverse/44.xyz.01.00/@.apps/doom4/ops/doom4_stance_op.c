#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *stance_row(const char *stance)
{
    if (strcmp(stance, "jump") == 0)
        return "JUMP | player\n";
    if (strcmp(stance, "crouch") == 0)
        return "CROUCH | player\n";
    if (strcmp(stance, "vault") == 0)
        return "VAULT | player\n";
    return NULL;
}

int main(int argc, char **argv)
{
    const char suffix[] = "/ledger.txt";
    const char *row;
    char *path;
    size_t len;
    FILE *ledger;
    int rc = 0;

    if (argc != 3) {
        fprintf(stderr, "usage: %s <app_dir> <jump|crouch|vault>\n", argv[0]);
        return 2;
    }

    row = stance_row(argv[2]);
    if (row == NULL) {
        fprintf(stderr, "usage: %s <app_dir> <jump|crouch|vault>\n", argv[0]);
        return 2;
    }

    len = strlen(argv[1]) + sizeof suffix;
    path = malloc(len);
    if (path == NULL) {
        perror("malloc");
        return 1;
    }
    snprintf(path, len, "%s%s", argv[1], suffix);

    ledger = fopen(path, "a");
    if (ledger == NULL) {
        fprintf(stderr, "%s: %s\n", path, strerror(errno));
        free(path);
        return 1;
    }

    if (fputs(row, ledger) == EOF) {
        fprintf(stderr, "%s: write failed\n", path);
        rc = 1;
    }
    if (fclose(ledger) != 0) {
        fprintf(stderr, "%s: close failed\n", path);
        rc = 1;
    }

    free(path);
    return rc;
}
