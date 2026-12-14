/* rig_stack_op - check the demon body stack of a rig by the TEXT of its size fields, never by adding floats.
 * A future edit that changes a height text must fail this program.
 *   rig_stack_op <rig.pdl>
 * Input:  PART | name | parent | kind | n | "x y z" | ...
 *         (fields split on '|', trimmed; the height is the 2nd word of the size triple)
 *         Other kinds (RIG, SCHEMA, ANIM, ...) are ignored; '#' lines are comments.
 * Output: stdout one line on success: torso=1.0125 leg=1.0125 head=0.675 horns=2
 * Exit:   0 ok | 2 usage, unreadable rig file or no PART rows (stdout empty)
 *         | 3 a height text differs from the hand value or a horn is missing
 *           (stdout empty, one FAIL line on stderr)
 * Build:  gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o rig_stack_op rig_stack_op.c
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *trim(char *s) {
    char *e;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    e = s + strlen(s);
    while (e > s && strchr(" \t\r\n", e[-1])) *--e = '\0';
    return s;
}

static char *field(char **p) {
    char *s = *p, *bar;
    if (!s) return NULL;
    bar = strchr(s, '|');
    if (bar) { *bar = '\0'; *p = bar + 1; } else *p = NULL;
    return trim(s);
}

/* the second whitespace-delimited word of s, as a fresh string (NULL when absent) */
static char *second_word(const char *s) {
    const char *p = s, *start;
    size_t n;
    char *w;
    while (*p && !isspace((unsigned char)*p)) p++;
    while (*p && isspace((unsigned char)*p)) p++;
    start = p;
    while (*p && !isspace((unsigned char)*p)) p++;
    n = (size_t)(p - start);
    if (!n) return NULL;
    w = malloc(n + 1);
    if (!w) return NULL;
    memcpy(w, start, n);
    w[n] = '\0';
    return w;
}

static int fail(const char *what, const char *got, const char *want) {
    fprintf(stderr, "FAIL %s %s want %s\n", what, got ? got : "missing", want);
    return 3;
}

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: rig_stack_op <rig.pdl>\n"); return 2; }
    FILE *in = fopen(argv[1], "r");
    if (!in) { fprintf(stderr, "rig_stack_op: cannot read %s\n", argv[1]); return 2; }
    char *line = NULL, *torso = NULL, *leg = NULL, *head = NULL;
    size_t cap = 0;
    long parts = 0;
    int horn_r = 0, horn_l = 0, rc = 0;
    while (getline(&line, &cap, in) >= 0) {
        char c, *rest, *f, *name = NULL, *size = NULL;
        int i = 0;
        if (strncmp(line, "PART", 4)) continue;
        c = line[4];
        if (c && c != '|' && c != ' ' && c != '\t' && c != '\r' && c != '\n') continue;
        parts++;
        rest = line;
        while ((f = field(&rest))) {
            if (i == 1) name = f;
            else if (i == 5) size = f;
            i++;
        }
        if (!name) continue;
        if (!strcmp(name, "torso")) { if (!torso) torso = size ? second_word(size) : NULL; }
        else if (!strcmp(name, "leg_r")) { if (!leg) leg = size ? second_word(size) : NULL; }
        else if (!strcmp(name, "head")) { if (!head) head = size ? second_word(size) : NULL; }
        else if (!strcmp(name, "horn_r")) horn_r = 1;
        else if (!strcmp(name, "horn_l")) horn_l = 1;
    }
    free(line);
    fclose(in);
    if (!parts) { fprintf(stderr, "rig_stack_op: no PART rows in %s\n", argv[1]); return 2; }
    if (!torso || strcmp(torso, "1.0125")) rc = fail("torso", torso, "1.0125");
    else if (!leg || strcmp(leg, "1.0125")) rc = fail("leg_r", leg, "1.0125");
    else if (!head || strcmp(head, "0.675")) rc = fail("head", head, "0.675");
    else if (!horn_r || !horn_l) {
        fprintf(stderr, "FAIL horns missing:%s%s\n", horn_r ? "" : " horn_r", horn_l ? "" : " horn_l");
        rc = 3;
    }
    if (!rc) printf("torso=%s leg=%s head=%s horns=2\n", torso, leg, head);
    free(torso);
    free(leg);
    free(head);
    return rc;
}
