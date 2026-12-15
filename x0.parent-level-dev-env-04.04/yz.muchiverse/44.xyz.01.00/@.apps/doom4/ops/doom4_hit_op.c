#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int valid_part(const char *part)
{
    return strcmp(part, "skin") == 0 || strcmp(part, "muscle") == 0 ||
           strcmp(part, "bone") == 0 || strcmp(part, "organ") == 0;
}

static int parse_points(const char *text, long *out)
{
    char *end = NULL;
    long value;

    errno = 0;
    value = strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0')
        return 0;
    if (value < 1 || value > 100)
        return 0;
    *out = value;
    return 1;
}

int main(int argc, char **argv)
{
    const char *app_dir;
    const char *part;
    long points;
    char *path;
    size_t path_len;
    FILE *ledger;

    if (argc != 4) {
        fprintf(stderr, "Usage: %s <app_dir> <skin|muscle|bone|organ> <points>\n",
                argc > 0 ? argv[0] : "doom4_hit_op");
        return 2;
    }

    app_dir = argv[1];
    part = argv[2];

    if (!valid_part(part) || !parse_points(argv[3], &points)) {
        fprintf(stderr, "Usage: %s <app_dir> <skin|muscle|bone|organ> <points>\n",
                argv[0]);
        return 2;
    }

    path_len = strlen(app_dir) + strlen("/ledger.txt") + 1;
    path = malloc(path_len);
    if (path == NULL) {
        fprintf(stderr, "doom4_hit_op: out of memory\n");
        return 1;
    }
    snprintf(path, path_len, "%s/ledger.txt", app_dir);

    ledger = fopen(path, "a");
    if (ledger == NULL) {
        fprintf(stderr, "doom4_hit_op: cannot open %s: %s\n", path,
                strerror(errno));
        free(path);
        return 1;
    }

    if (fprintf(ledger, "HIT | %s | %ld\n", part, points) < 0) {
        fprintf(stderr, "doom4_hit_op: cannot write %s: %s\n", path,
                strerror(errno));
        fclose(ledger);
        free(path);
        return 1;
    }

    if (fclose(ledger) != 0) {
        fprintf(stderr, "doom4_hit_op: cannot close %s: %s\n", path,
                strerror(errno));
        free(path);
        return 1;
    }

    free(path);
    return 0;
}
