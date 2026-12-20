/*
 * makehuman_split_op -- split a makehuman target blob into one text file
 * per target.  C99, libc only.
 *
 * Blob layout: flat array of little-endian int16, T targets, V vertices,
 * 3 values (dx,dy,dz) per vertex.  Value k of target j lives at int16
 * index j*(V*3)+k.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define HEADER \
    "# makehuman target (data derived from makehuman-data, AGPL). Do not edit."

static void usage(void)
{
    fprintf(stderr,
            "usage: makehuman_split_op split <blob> <paths> <outdir>\n");
}

static void die(const char *msg)
{
    fprintf(stderr, "error: %s\n", msg);
    exit(2);
}

static unsigned char *read_whole_file(const char *name, long *out_size)
{
    FILE *f;
    long size;
    size_t got;
    unsigned char *buf;

    f = fopen(name, "rb");
    if (!f) {
        fprintf(stderr, "error: cannot open %s\n", name);
        exit(2);
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        fprintf(stderr, "error: cannot seek %s\n", name);
        exit(2);
    }
    size = ftell(f);
    if (size < 0) {
        fclose(f);
        fprintf(stderr, "error: cannot tell %s\n", name);
        exit(2);
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        fprintf(stderr, "error: cannot seek %s\n", name);
        exit(2);
    }
    buf = (unsigned char *)malloc((size_t)size + 1);
    if (!buf) {
        fclose(f);
        die("out of memory");
    }
    got = fread(buf, 1, (size_t)size, f);
    fclose(f);
    if (got != (size_t)size) {
        free(buf);
        fprintf(stderr, "error: cannot read %s\n", name);
        exit(2);
    }
    buf[size] = 0;
    *out_size = size;
    return buf;
}

/*
 * Split the paths file into one string per line.  A trailing newline does
 * not create an extra empty line.  Returns the number of paths in *out_n.
 */
static char **read_paths(const char *name, size_t *out_n)
{
    long size;
    unsigned char *buf;
    char **arr;
    size_t cap = 16, n = 0, i = 0;

    buf = read_whole_file(name, &size);
    arr = (char **)malloc(cap * sizeof(*arr));
    if (!arr) {
        free(buf);
        die("out of memory");
    }

    while (i < (size_t)size) {
        size_t start = i, len;

        while (i < (size_t)size && buf[i] != '\n')
            i++;
        len = i - start;
        if (i < (size_t)size) /* skip the newline */
            i++;
        if (len > 0 && buf[start + len - 1] == '\r')
            len--; /* tolerate CRLF */

        if (n == cap) {
            char **tmp;
            cap *= 2;
            tmp = (char **)realloc(arr, cap * sizeof(*arr));
            if (!tmp) {
                free(buf);
                die("out of memory");
            }
            arr = tmp;
        }
        arr[n] = (char *)malloc(len + 1);
        if (!arr[n]) {
            free(buf);
            die("out of memory");
        }
        memcpy(arr[n], buf + start, len);
        arr[n][len] = '\0';
        n++;
    }

    free(buf);
    *out_n = n;
    return arr;
}

static int16_t rd16le(const unsigned char *p)
{
    return (int16_t)(uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static char *out_path(const char *outdir, size_t j)
{
    size_t dlen = strlen(outdir);
    int sep = (dlen > 0 && outdir[dlen - 1] == '/') ? 0 : 1;
    char *path = (char *)malloc(dlen + (size_t)sep + 16);
    if (!path)
        die("out of memory");
    sprintf(path, "%s%st%04u.pdl", outdir, sep ? "/" : "", (unsigned int)j);
    return path;
}

int main(int argc, char **argv)
{
    const char *blob_name, *paths_name, *outdir;
    char **paths;
    size_t nt, j;
    FILE *blob;
    long blob_size, total_i16, target_i16;
    unsigned int nv;
    unsigned char *buf;
    size_t rows = 0;

    if (argc != 5 || strcmp(argv[1], "split") != 0) {
        usage();
        return 2;
    }
    blob_name = argv[2];
    paths_name = argv[3];
    outdir = argv[4];

    paths = read_paths(paths_name, &nt);

    blob = fopen(blob_name, "rb");
    if (!blob) {
        fprintf(stderr, "error: cannot open %s\n", blob_name);
        return 2;
    }
    if (fseek(blob, 0, SEEK_END) != 0) {
        fclose(blob);
        fprintf(stderr, "error: cannot seek %s\n", blob_name);
        return 2;
    }
    blob_size = ftell(blob);
    if (blob_size < 0) {
        fclose(blob);
        fprintf(stderr, "error: cannot tell %s\n", blob_name);
        return 2;
    }
    if (fseek(blob, 0, SEEK_SET) != 0) {
        fclose(blob);
        fprintf(stderr, "error: cannot seek %s\n", blob_name);
        return 2;
    }

    if (blob_size % 2 != 0) {
        fclose(blob);
        die("bad size");
    }
    total_i16 = blob_size / 2;

    if (nt == 0) {
        fclose(blob);
        if (total_i16 != 0)
            die("bad size");
        printf("split files=0 rows=0\n");
        return 0;
    }
    if (total_i16 % ((long)nt * 3) != 0) {
        fclose(blob);
        die("bad size");
    }
    nv = (unsigned int)(total_i16 / ((long)nt * 3));
    target_i16 = (long)nv * 3;

    buf = (unsigned char *)malloc(target_i16 > 0 ? (size_t)target_i16 * 2 : 1);
    if (!buf) {
        fclose(blob);
        die("out of memory");
    }

    for (j = 0; j < nt; j++) {
        char *path;
        FILE *out;
        unsigned int v;

        if (fseek(blob, (long)j * target_i16 * 2, SEEK_SET) != 0) {
            free(buf);
            fclose(blob);
            fprintf(stderr, "error: cannot seek %s\n", blob_name);
            return 2;
        }
        if (target_i16 > 0 &&
            fread(buf, 2, (size_t)target_i16, blob) != (size_t)target_i16) {
            free(buf);
            fclose(blob);
            fprintf(stderr, "error: cannot read %s\n", blob_name);
            return 2;
        }

        path = out_path(outdir, j);
        out = fopen(path, "wb");
        if (!out) {
            fprintf(stderr, "error: cannot create %s\n", path);
            free(path);
            free(buf);
            fclose(blob);
            return 2;
        }

        fprintf(out, "%s\n", HEADER);
        fprintf(out, "TARGET | %u | %s | %u\n", (unsigned int)j, paths[j], nv);

        for (v = 0; v < nv; v++) {
            const unsigned char *p = buf + (size_t)v * 6;
            int dx = rd16le(p);
            int dy = rd16le(p + 2);
            int dz = rd16le(p + 4);

            if (dx == 0 && dy == 0 && dz == 0)
                continue;
            fprintf(out, "D | %u | %d | %d | %d\n", v, dx, dy, dz);
            rows++;
        }

        if (fclose(out) != 0) {
            fprintf(stderr, "error: cannot write %s\n", path);
            free(path);
            free(buf);
            fclose(blob);
            return 2;
        }
        free(path);
    }

    free(buf);
    fclose(blob);
    printf("split files=%lu rows=%lu\n",
           (unsigned long)nt, (unsigned long)rows);
    return 0;
}
