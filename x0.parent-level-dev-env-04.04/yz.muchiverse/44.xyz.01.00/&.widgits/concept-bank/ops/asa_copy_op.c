/* asa_copy_op - prove the hangar and annex Asa rigs are byte-identical and keep the pistol box size.
 * A future edit that changes one copy, or the pistol size text, must fail this program.
 *   asa_copy_op <hangar.pdl> <annex.pdl>
 * Input:  two PDL rig files (lines of KIND | field | field ...; '#' lines are comments).
 *         The pistol part is the PART line whose name field is pistol; its 6th
 *         '|'-split field, trimmed, is the box size text and must be exactly
 *         "0.08 0.06 0.28".
 * Output: stdout one line on success: copies=1 pistol=0.08 0.06 0.28
 * Exit:   0 ok
 *         | 2 usage, an unreadable input file, or a file over 1 MiB (stdout empty)
 *         | 3 the files differ, the pistol part is missing, there is more than one
 *           pistol part, or its size text differs (stdout empty, one FAIL line on stderr)
 * Build:  gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o asa_copy_op asa_copy_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_BYTES (1024u * 1024u)
#define PISTOL_SIZE "0.08 0.06 0.28"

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

/* 0 ok, -1 unreadable file, -2 over the 1 MiB cap, -3 out of memory */
static int load_file(const char *path, char **out, size_t *out_len) {
    FILE *in = fopen(path, "rb");
    char *buf;
    size_t n;
    if (!in) {
        fprintf(stderr, "asa_copy_op: cannot read %s\n", path);
        return -1;
    }
    buf = malloc(MAX_BYTES + 2);
    if (!buf) {
        fclose(in);
        fprintf(stderr, "asa_copy_op: out of memory\n");
        return -3;
    }
    n = fread(buf, 1, MAX_BYTES + 1, in);
    if (ferror(in)) {
        free(buf);
        fclose(in);
        fprintf(stderr, "asa_copy_op: cannot read %s\n", path);
        return -1;
    }
    fclose(in);
    if (n > MAX_BYTES) {
        free(buf);
        fprintf(stderr, "asa_copy_op: %s is over 1 MiB\n", path);
        return -2;
    }
    buf[n] = '\0';
    *out = buf;
    *out_len = n;
    return 0;
}

/* Count PART lines named pistol (buf is modified in place) and keep the
 * trimmed 6th '|'-split field of the first one in *size. */
static int pistol_size(char *buf, const char **size) {
    char *line = buf;
    const char *found = NULL;
    int count = 0;
    while (line && *line) {
        char *next = strchr(line, '\n');
        char *rest, *f, *kind = NULL, *name = NULL, *sz = NULL;
        int i = 0;
        if (next) { *next = '\0'; next++; }
        rest = line;
        while ((f = field(&rest))) {
            if (i == 0) kind = f;
            else if (i == 1) name = f;
            else if (i == 5) sz = f;
            i++;
        }
        if (kind && !strcmp(kind, "PART") && name && !strcmp(name, "pistol")) {
            count++;
            if (count == 1) found = sz;
        }
        line = next;
    }
    *size = found;
    return count;
}

int main(int argc, char **argv) {
    char *hangar = NULL, *annex = NULL;
    size_t hangar_len = 0, annex_len = 0;
    const char *size = NULL;
    int rc, count, status = 0;

    if (argc != 3) {
        fprintf(stderr, "usage: asa_copy_op <hangar.pdl> <annex.pdl>\n");
        return 2;
    }
    rc = load_file(argv[1], &hangar, &hangar_len);
    if (rc == 0) rc = load_file(argv[2], &annex, &annex_len);
    if (rc) {
        free(hangar);
        free(annex);
        return 2;
    }
    if (hangar_len != annex_len || memcmp(hangar, annex, hangar_len)) {
        fprintf(stderr, "FAIL copies differ\n");
        status = 3;
    } else {
        count = pistol_size(hangar, &size);
        if (count == 0) {
            fprintf(stderr, "FAIL pistol part missing\n");
            status = 3;
        } else if (count > 1) {
            fprintf(stderr, "FAIL more than one pistol part\n");
            status = 3;
        } else if (!size || strcmp(size, PISTOL_SIZE)) {
            fprintf(stderr, "FAIL pistol size \"%s\" want \"%s\"\n",
                    size ? size : "(none)", PISTOL_SIZE);
            status = 3;
        } else {
            printf("copies=1 pistol=%s\n", PISTOL_SIZE);
        }
    }
    free(hangar);
    free(annex);
    return status;
}
