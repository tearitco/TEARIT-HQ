/* text_find_op - pure Find / Find & Replace logic on a byte buffer read from a file.
 *   text_find_op count <buffer_file> <needle>                    stdout: count=N
 *   text_find_op nth <buffer_file> <needle> <n>                  stdout: line=L col=C count=N
 *   text_find_op replace_one <buffer_file> <needle> <rep> <n> <out_file>
 *                                                                  stdout: replaced=1 count=M
 *   text_find_op replace_all <buffer_file> <needle> <rep> <out_file>
 *                                                                  stdout: replaced=K
 * Matching is byte-wise, case-sensitive, left to right, non-overlapping; the needle is a
 * literal string of 1..1000 bytes; line and column are 1-based and a column counts bytes.
 * The output file is written atomically (<out_file>.tmp then rename).
 * Exit 0 ok | 1 out_file unwritable | 2 usage/bad input | 3 buffer file unreadable.
 * Build: gcc -std=c11 -Wall -Wextra -Werror -O2 -o text_find_op text_find_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_NEEDLE 1000

static size_t validate_needle(const char *needle, int *rc_out) {
    size_t nlen = strlen(needle);
    if (nlen < 1 || nlen > MAX_NEEDLE) {
        fprintf(stderr, "text_find_op: needle must be 1 to %d bytes\n", MAX_NEEDLE);
        *rc_out = 2;
    } else {
        *rc_out = 0;
    }
    return nlen;
}

static int parse_int(const char *s, long *out) {
    char *end = NULL;
    long v = strtol(s, &end, 10);
    if (end == s || *end != '\0') return 2;
    *out = v;
    return 0;
}

static int read_buffer(const char *path, unsigned char **buf_out, size_t *len_out) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 3;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 3; }
    long sz = ftell(f);
    if (sz < 0) { fclose(f); return 3; }
    rewind(f);
    unsigned char *buf = malloc((size_t)sz + 1);
    if (buf == NULL) { fclose(f); return 3; }
    size_t got = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    if (got != (size_t)sz) { free(buf); return 3; }
    buf[sz] = '\0';
    *buf_out = buf;
    *len_out = (size_t)sz;
    return 0;
}
/* Collect all non-overlapping match positions (left to right). Returns 0 ok, 1 alloc fail. */
static int collect_matches(const unsigned char *buf, size_t len,
                           const unsigned char *needle, size_t nlen,
                           size_t **pos_out, size_t *count_out) {
    size_t *pos = malloc((len + 1) * sizeof(size_t));
    if (pos == NULL) return 1;
    size_t count = 0;
    size_t i = 0;
    while (i + nlen <= len) {
        if (memcmp(buf + i, needle, nlen) == 0) {
            pos[count] = i;
            count++;
            i += nlen;
        } else {
            i++;
        }
    }
    *pos_out = pos;
    *count_out = count;
    return 0;
}

/* 1-based line and column of byte position pos; column counts bytes from line start. */
static void line_col_at(const unsigned char *buf, size_t pos,
                        size_t *line, size_t *col) {
    size_t line_no = 1;
    size_t line_start = 0;
    for (size_t i = 0; i < pos; i++) {
        if (buf[i] == '\n') {
            line_no++;
            line_start = i + 1;
        }
    }
    *line = line_no;
    *col = pos - line_start + 1;
}

/* Write data atomically: <path>.tmp then rename onto <path>. Returns 0 ok, 1 fail. */
static int write_atomic(const char *path, const unsigned char *data, size_t len) {
    size_t plen = strlen(path);
    char *tmp = malloc(plen + 5);
    if (tmp == NULL) return 1;
    memcpy(tmp, path, plen);
    memcpy(tmp + plen, ".tmp", 5);
    int rc = 1;
    FILE *o = fopen(tmp, "wb");
    if (o != NULL) {
        if (fwrite(data, 1, len, o) == len && fclose(o) == 0 && rename(tmp, path) == 0)
            rc = 0;
        if (rc != 0) remove(tmp);
    }
    free(tmp);
    return rc;
}
int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "text_find_op: expected a command (count|nth|replace_one|replace_all)\n");
        return 2;
    }
    const char *cmd = argv[1];

    if (strcmp(cmd, "count") == 0) {
        if (argc != 4) {
            fprintf(stderr, "text_find_op: count needs <buffer_file> <needle>\n");
            return 2;
        }
        int rc = 0;
        size_t nlen = validate_needle(argv[3], &rc);
        if (rc != 0) return rc;
        unsigned char *buf = NULL;
        size_t len = 0;
        rc = read_buffer(argv[2], &buf, &len);
        if (rc != 0) return rc;
        size_t *pos = NULL;
        size_t count = 0;
        if (collect_matches(buf, len, (const unsigned char *)argv[3], nlen, &pos, &count) != 0) {
            free(buf);
            return 1;
        }
        free(pos);
        printf("count=%zu\n", count);
        free(buf);
        return 0;
    }

    if (strcmp(cmd, "nth") == 0) {
        if (argc != 5) {
            fprintf(stderr, "text_find_op: nth needs <buffer_file> <needle> <n>\n");
            return 2;
        }
        int rc = 0;
        size_t nlen = validate_needle(argv[3], &rc);
        if (rc != 0) return rc;
        long n = 0;
        if (parse_int(argv[4], &n) != 0) return 2;
        unsigned char *buf = NULL;
        size_t len = 0;
        rc = read_buffer(argv[2], &buf, &len);
        if (rc != 0) return rc;
        size_t *pos = NULL;
        size_t count = 0;
        if (collect_matches(buf, len, (const unsigned char *)argv[3], nlen, &pos, &count) != 0) {
            free(buf);
            return 1;
        }
        if (n < 1 || (size_t)n > count) {
            free(pos);
            free(buf);
            return 2;
        }
        size_t line = 0, col = 0;
        line_col_at(buf, pos[(size_t)n - 1], &line, &col);
        printf("line=%zu col=%zu count=%zu\n", line, col, count);
        free(pos);
        free(buf);
        return 0;
    }
    if (strcmp(cmd, "replace_one") == 0) {
        if (argc != 7) {
            fprintf(stderr, "text_find_op: replace_one needs <buffer_file> <needle> <rep> <n> <out_file>\n");
            return 2;
        }
        int rc = 0;
        size_t nlen = validate_needle(argv[3], &rc);
        if (rc != 0) return rc;
        const char *rep = argv[4];
        size_t rlen = strlen(rep);
        long n = 0;
        if (parse_int(argv[5], &n) != 0) return 2;
        unsigned char *buf = NULL;
        size_t len = 0;
        rc = read_buffer(argv[2], &buf, &len);
        if (rc != 0) return rc;
        size_t *pos = NULL;
        size_t count = 0;
        if (collect_matches(buf, len, (const unsigned char *)argv[3], nlen, &pos, &count) != 0) {
            free(buf);
            return 1;
        }
        if (n < 1 || (size_t)n > count) {
            free(pos);
            free(buf);
            return 2; /* no out_file created */
        }
        size_t mpos = pos[(size_t)n - 1];
        size_t nlen_new = len - nlen + rlen;
        unsigned char *nbuf = malloc(nlen_new + 1);
        if (nbuf == NULL) { free(pos); free(buf); return 1; }
        memcpy(nbuf, buf, mpos);
        memcpy(nbuf + mpos, rep, rlen);
        memcpy(nbuf + mpos + rlen, buf + mpos + nlen, len - mpos - nlen);
        size_t *pos2 = NULL;
        size_t mcount = 0;
        if (collect_matches(nbuf, nlen_new, (const unsigned char *)argv[3], nlen, &pos2, &mcount) != 0) {
            free(nbuf); free(pos); free(buf);
            return 1;
        }
        free(pos2);
        rc = write_atomic(argv[6], nbuf, nlen_new);
        free(nbuf);
        free(pos);
        free(buf);
        if (rc != 0) return 1;
        printf("replaced=1 count=%zu\n", mcount);
        return 0;
    }
    if (strcmp(cmd, "replace_all") == 0) {
        if (argc != 6) {
            fprintf(stderr, "text_find_op: replace_all needs <buffer_file> <needle> <rep> <out_file>\n");
            return 2;
        }
        int rc = 0;
        size_t nlen = validate_needle(argv[3], &rc);
        if (rc != 0) return rc;
        const char *rep = argv[4];
        size_t rlen = strlen(rep);
        unsigned char *buf = NULL;
        size_t len = 0;
        rc = read_buffer(argv[2], &buf, &len);
        if (rc != 0) return rc;
        size_t *pos = NULL;
        size_t count = 0;
        if (collect_matches(buf, len, (const unsigned char *)argv[3], nlen, &pos, &count) != 0) {
            free(buf);
            return 1;
        }
        size_t nlen_new = len - count * nlen + count * rlen;
        unsigned char *nbuf = malloc(nlen_new + 1);
        if (nbuf == NULL) { free(pos); free(buf); return 1; }
        size_t dst = 0;
        size_t src = 0;
        for (size_t m = 0; m < count; m++) {
            size_t mpos = pos[m];
            memcpy(nbuf + dst, buf + src, mpos - src);
            dst += mpos - src;
            memcpy(nbuf + dst, rep, rlen);
            dst += rlen;
            src = mpos + nlen;
        }
        memcpy(nbuf + dst, buf + src, len - src);
        dst += len - src;
        nbuf[nlen_new] = '\0';
        size_t *pos2 = NULL;
        size_t mcount = 0;
        if (collect_matches(nbuf, nlen_new, (const unsigned char *)argv[3], nlen, &pos2, &mcount) != 0) {
            free(nbuf); free(pos); free(buf);
            return 1;
        }
        free(pos2);
        rc = write_atomic(argv[5], nbuf, nlen_new);
        free(nbuf);
        free(pos);
        free(buf);
        if (rc != 0) return 1;
        printf("replaced=%zu\n", count);
        return 0;
    }

    fprintf(stderr, "text_find_op: unknown command '%s'\n", cmd);
    return 2;
}