#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static int is_digits(const char *s) {
    size_t i;
    if (s == NULL || s[0] == '\0')
        return 0;
    for (i = 0; s[i] != '\0'; i++) {
        if (s[i] < '0' || s[i] > '9')
            return 0;
    }
    return 1;
}

static int style_index(const char *s) {
    if (strcmp(s, "explore") == 0)
        return 0;
    if (strcmp(s, "hoard") == 0)
        return 1;
    if (strcmp(s, "gamble") == 0)
        return 2;
    if (strcmp(s, "haggle") == 0)
        return 3;
    if (strcmp(s, "collect") == 0)
        return 4;
    return -1;
}

static unsigned int noise_of(const char *seed, const char *verb) {
    uint32_t h = 5381u;
    size_t i;
    for (i = 0; seed[i] != '\0'; i++)
        h = h * 33u + (unsigned char)seed[i];
    h = h * 33u + (unsigned char)':';
    for (i = 0; verb[i] != '\0'; i++)
        h = h * 33u + (unsigned char)verb[i];
    return (unsigned int)(h % 10u);
}

static int parse_rival_line(char *line, char *id_out, int w[5]) {
    char *fields[16];
    int n = 0;
    char *p = line;
    size_t len = strlen(line);
    int i;
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
        line[len - 1] = '\0';
        len--;
    }
    if (strncmp(line, "RIVAL | ", 8) != 0)
        return 0;
    while (*p != '\0' && n < 16) {
        char *sep = strstr(p, " | ");
        fields[n++] = p;
        if (sep == NULL)
            break;
        *sep = '\0';
        p = sep + 3;
    }
    if (n < 9)
        return 0;
    strncpy(id_out, fields[1], 255);
    id_out[255] = '\0';
    for (i = 0; i < 5; i++) {
        char *end = NULL;
        long v = strtol(fields[4 + i], &end, 10);
        if (end == fields[4 + i])
            return 0;
        if (v < 0)
            v = 0;
        if (v > 100)
            v = 100;
        w[i] = (int)v;
    }
    return 1;
}

static int load_rival(const char *path, const char *want, int out[5]) {
    FILE *fp = fopen(path, "r");
    char buf[1200];
    int found = 0;
    if (fp == NULL)
        return -4;
    while (fgets(buf, sizeof(buf), fp) != NULL) {
        char id[256];
        int w[5];
        char line[1200];
        if (strchr(buf, '\n') == NULL && !feof(fp)) {
            int ch;
            while ((ch = fgetc(fp)) != EOF && ch != '\n') {
            }
            continue;
        }
        strncpy(line, buf, sizeof(line) - 1);
        line[sizeof(line) - 1] = '\0';
        if (parse_rival_line(line, id, w) && strcmp(id, want) == 0) {
            int i;
            for (i = 0; i < 5; i++)
                out[i] = w[i];
            found = 1;
        }
    }
    fclose(fp);
    if (!found)
        return -3;
    return 0;
}

int main(int argc, char **argv) {
    const char *seed;
    char *verbs;
    int weights[5];
    char *tok;
    char *save = NULL;
    int best = -1;
    char best_verb[256];
    int have = 0;
    int rc;
    if (argc != 5)
        return 2;
    seed = argv[3];
    verbs = argv[4];
    if (!is_digits(seed))
        return 2;
    if (strlen(verbs) > 2000)
        return 2;
    rc = load_rival(argv[1], argv[2], weights);
    if (rc != 0)
        return -rc;
    if (verbs[0] == '\0')
        return 6;
    if (verbs[0] == ',' || verbs[strlen(verbs) - 1] == ',' || strstr(verbs, ",,") != NULL)
        return 5; /* an empty entry in the list: strtok_r would skip it silently */
    best_verb[0] = '\0';
    tok = strtok_r(verbs, ",", &save);
    while (tok != NULL) {
        char *colon = strchr(tok, ':');
        int si;
        int score;
        if (colon == NULL || colon == tok || strlen(tok) > 255)
            return 5; /* no colon, an empty verb name, or a verb the 256-byte buffer would silently cut */
        *colon = '\0';
        si = style_index(colon + 1);
        if (si < 0)
            return 5;
        score = weights[si] * 10 + (int)noise_of(seed, tok);
        if (!have || score > best) {
            best = score;
            strncpy(best_verb, tok, sizeof(best_verb) - 1);
            best_verb[sizeof(best_verb) - 1] = '\0';
            have = 1;
        }
        tok = strtok_r(NULL, ",", &save);
    }
    if (!have)
        return 6;
    printf("%s\n", best_verb);
    return 0;
}
