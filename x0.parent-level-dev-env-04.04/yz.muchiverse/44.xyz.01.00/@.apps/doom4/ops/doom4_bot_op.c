#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

static char *trim(char *s)
{
    while (*s != '\0' && isspace((unsigned char)*s))
        s++;
    char *end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1]))
        end--;
    *end = '\0';
    return s;
}

/*
 * Consume one '|'-separated field from *cursor and report whether it equals
 * `want` after trimming surrounding blanks.  The cursor is advanced past the
 * field (and its separator) even when it does not match.
 */
static int take_field(const char **cursor, const char *want)
{
    const char *s = *cursor;
    while (*s == ' ' || *s == '\t')
        s++;
    const char *e = s;
    while (*e != '\0' && *e != '|')
        e++;
    const char *end = e;
    while (end > s && (end[-1] == ' ' || end[-1] == '\t'))
        end--;
    size_t len = (size_t)(end - s);
    int match = strlen(want) == len && strncmp(s, want, len) == 0;
    *cursor = (*e == '|') ? e + 1 : e;
    return match;
}

static const char *decide(const char *line)
{
    const char *p = line;
    int jump = take_field(&p, "JUMP");
    int player = take_field(&p, "player");
    if (jump && player)
        return "crouch";

    p = line;
    int vault = take_field(&p, "VAULT");
    player = take_field(&p, "player");
    if (vault && player)
        return "shoot";

    return "wait";
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <ledger_file>\n", argv[0]);
        return 2;
    }

    const char *path = argv[1];
    FILE *in = fopen(path, "r");
    if (in == NULL)
        return 2;

    char *line = NULL;
    size_t cap = 0;
    ssize_t n;
    char *last = NULL;
    int ends_with_newline = 1;

    while ((n = getline(&line, &cap, in)) != -1) {
        ends_with_newline = (n > 0 && line[n - 1] == '\n');
        char *t = trim(line);
        if (*t != '\0') {
            char *copy = strdup(t);
            if (copy == NULL) {
                free(last);
                free(line);
                fclose(in);
                return 1;
            }
            free(last);
            last = copy;
        }
    }

    int read_failed = ferror(in);
    fclose(in);
    free(line);
    if (read_failed) {
        free(last);
        return 2;
    }

    const char *action = (last != NULL) ? decide(last) : "wait";

    FILE *out = fopen(path, "a");
    if (out == NULL) {
        free(last);
        return 2;
    }
    if (!ends_with_newline)
        fputc('\n', out);
    fprintf(out, "ENEMY | %s\n", action);
    int write_failed = (fclose(out) != 0);

    free(last);
    return write_failed ? 1 : 0;
}
