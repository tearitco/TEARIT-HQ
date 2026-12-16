/*
 * chim_common.c -- shared helpers for the Chimochio ops, TEXT-INCLUDED.
 *
 * HOUSE SHAPE (owner 2026-12-16: "we dont like .h files but can there be
 * shared op/ pal?"):
 *   - in-process sharing is a text-include of a .c (the petslike_core.c
 *     pattern), never a header: an op that wants these helpers writes
 *       #include "chim_common.c"
 *     after its own #includes. This file is NEVER compiled on its own
 *     and must not define main().
 *   - cross-process sharing stays a shared OP (a sibling .+x the driver
 *     runs), never duplicated logic.
 *
 * What lives here: the parsing idioms every chim op copied by hand
 * (trim / split_fields / parse_int / parse_pair). Copied verbatim from
 * the existing ops (chim_pet_op.c) so a pilot conversion is
 * byte-identical; extend only with idioms that at least two ops
 * duplicate.
 */
#ifndef CHIM_COMMON_INCLUDED   /* include guard: text-include may nest */
#define CHIM_COMMON_INCLUDED

/* Trim leading/trailing blanks in place; return pointer to trimmed start. */
static char *trim(char *s)
{
    while (*s && isspace((unsigned char)*s))
        s++;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1]))
        s[--len] = '\0';
    return s;
}

/* Split a line on '|' in place; trim each field. Returns field count. */
static int split_fields(char *line, char *fields[], int maxf)
{
    int n = 0;
    char *p = line;
    for (;;) {
        char *bar = strchr(p, '|');
        if (bar)
            *bar = '\0';
        if (n < maxf)
            fields[n] = trim(p);
        n++;
        if (!bar)
            break;
        p = bar + 1;
    }
    return n;
}

/* Strict whole-string int parse. Returns 1 on success. */
static int parse_int(const char *s, int *out)
{
    if (!s || !*s)
        return 0;
    char *end = NULL;
    long v = strtol(s, &end, 10);
    if (end == s || *end != '\0' || v < INT_MIN || v > INT_MAX)
        return 0;
    *out = (int)v;
    return 1;
}

/* Parse "<x>,<y>". Returns 1 on success. */
static int parse_pair(const char *s, int *x, int *y)
{
    const char *comma = strchr(s, ',');
    if (!comma)
        return 0;
    char left[32];
    size_t llen = (size_t)(comma - s);
    if (llen == 0 || llen >= sizeof left)
        return 0;
    memcpy(left, s, llen);
    left[llen] = '\0';
    return parse_int(trim(left), x) && parse_int(trim((char *)comma + 1), y);
}

#endif /* CHIM_COMMON_INCLUDED */
