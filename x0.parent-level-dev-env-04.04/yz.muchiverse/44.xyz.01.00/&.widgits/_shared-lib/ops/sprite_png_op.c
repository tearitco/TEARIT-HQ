/* Drafted by the free worker opencode/subq-savant-1.4-free (job spng_jb, judge spng_judge, 2026-12-23); I read all 478 lines and changed nothing but this note. Spec: @.apps/doom/jobs/spng_task.txt. Case: sprite_png_op. */
/*
 * sprite_png_op.c
 *
 * Converts a house SPRITE .pdl file into an 8-bit RGBA PNG using only the
 * C standard library (stored deflate blocks, hand written CRC-32 and
 * Adler-32, no zlib / libpng).
 *
 * Usage: sprite_png_op <sprite.pdl> <out.png> [scale]
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_DIM   256
#define MAX_SCALE 16

typedef struct {
    unsigned char r, g, b;
    int set;
} PalEntry;

static PalEntry g_pal[256];
static char g_rows[MAX_DIM][MAX_DIM + 1];
static int g_h;
static int g_w = -1;
static int g_seen_sprite;

static void fail(int code, const char *msg)
{
    fprintf(stderr, "ERR %s\n", msg);
    exit(code);
}

static char *trim(char *s)
{
    char *end;

    while (*s == ' ' || *s == '\t')
        s++;
    end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t'))
        end--;
    *end = '\0';
    return s;
}

static char *read_all(const char *path, size_t *out_len)
{
    FILE *f;
    char *buf;
    size_t cap = 1u << 16, len = 0;

    f = fopen(path, "rb");
    if (!f)
        return NULL;
    buf = malloc(cap + 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    for (;;) {
        size_t got;

        if (len == cap) {
            char *nb;

            if (cap > (size_t)-1 / 2) {
                free(buf);
                fclose(f);
                return NULL;
            }
            cap *= 2;
            nb = realloc(buf, cap + 1);
            if (!nb) {
                free(buf);
                fclose(f);
                return NULL;
            }
            buf = nb;
        }
        got = fread(buf + len, 1, cap - len, f);
        len += got;
        if (got == 0)
            break;
    }
    if (ferror(f)) {
        free(buf);
        fclose(f);
        return NULL;
    }
    fclose(f);
    buf[len] = '\0';
    *out_len = len;
    return buf;
}

static int parse_component(const char *s, int *out)
{
    long v = 0;

    if (*s == '\0')
        return 0;
    for (; *s; s++) {
        if (*s < '0' || *s > '9')
            return 0;
        v = v * 10 + (*s - '0');
        if (v > 255)
            return 0;
    }
    *out = (int)v;
    return 1;
}

static void parse_pal(char *rest)
{
    char *q = rest;
    char *fields[5];
    int nf = 0;
    char *letter;
    int r, g, b;
    unsigned char c;

    while (*q == ' ' || *q == '\t')
        q++;
    if (*q != '|')
        fail(4, "malformed PAL record");
    q++;
    for (;;) {
        char *bar;

        if (nf == 5)
            fail(4, "malformed PAL record");
        fields[nf++] = q;
        bar = strchr(q, '|');
        if (!bar)
            break;
        *bar = '\0';
        q = bar + 1;
    }
    if (nf != 4)
        fail(4, "malformed PAL record");
    letter = trim(fields[0]);
    if (letter[0] == '\0' || letter[1] != '\0')
        fail(4, "malformed PAL record");
    if (!parse_component(trim(fields[1]), &r) ||
        !parse_component(trim(fields[2]), &g) ||
        !parse_component(trim(fields[3]), &b))
        fail(4, "malformed PAL colour");
    c = (unsigned char)letter[0];
    g_pal[c].r = (unsigned char)r;
    g_pal[c].g = (unsigned char)g;
    g_pal[c].b = (unsigned char)b;
    g_pal[c].set = 1;
}

static void parse_row(char *rest)
{
    char *q = rest;
    char *end;
    size_t n;

    while (*q == ' ' || *q == '\t')
        q++;
    if (*q != '|')
        fail(4, "malformed ROW record");
    q++;
    if (*q == ' ')
        q++;
    end = q + strlen(q);
    while (end > q && (end[-1] == ' ' || end[-1] == '\t'))
        end--;
    *end = '\0';
    n = (size_t)(end - q);
    if (n > MAX_DIM)
        fail(4, "too many columns");
    if (g_h >= MAX_DIM)
        fail(4, "too many rows");
    if (g_w < 0)
        g_w = (int)n;
    else if ((int)n != g_w)
        fail(4, "uneven rows");
    memcpy(g_rows[g_h], q, n);
    g_rows[g_h][n] = '\0';
    g_h++;
}

static void parse_input(char *buf)
{
    char *p = buf;

    while (*p) {
        char *line = p;
        char *nl = strchr(p, '\n');
        char *s;
        size_t l;

        if (nl) {
            *nl = '\0';
            p = nl + 1;
        } else {
            p += strlen(p);
        }
        l = strlen(line);
        while (l > 0 && line[l - 1] == '\r')
            line[--l] = '\0';
        s = line;
        while (*s == ' ' || *s == '\t')
            s++;
        if (*s == '\0' || *s == '#')
            continue;
        if (strncmp(s, "PAL", 3) == 0 &&
            (s[3] == '\0' || s[3] == ' ' || s[3] == '\t')) {
            parse_pal(s + 3);
        } else if (strncmp(s, "SPRITE", 6) == 0 &&
                   (s[6] == '\0' || s[6] == ' ' || s[6] == '\t')) {
            g_seen_sprite = 1;
        } else if (strncmp(s, "ROW", 3) == 0 &&
                   (s[3] == '\0' || s[3] == ' ' || s[3] == '\t')) {
            parse_row(s + 3);
        }
        /* Unknown records are ignored. */
    }
}

static uint32_t g_crc_table[256];

static void crc32_init(void)
{
    uint32_t n;

    for (n = 0; n < 256; n++) {
        uint32_t c = n;
        int k;

        for (k = 0; k < 8; k++)
            c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        g_crc_table[n] = c;
    }
}

static uint32_t crc32_update(uint32_t crc, const unsigned char *buf, size_t len)
{
    size_t i;

    crc ^= 0xFFFFFFFFu;
    for (i = 0; i < len; i++)
        crc = g_crc_table[(crc ^ buf[i]) & 0xFFu] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

static uint32_t adler32_buf(const unsigned char *buf, size_t len)
{
    uint32_t a = 1, b = 0;

    while (len > 0) {
        size_t n = len < 5552 ? len : 5552;
        size_t i;

        for (i = 0; i < n; i++) {
            a += buf[i];
            b += a;
        }
        a %= 65521u;
        b %= 65521u;
        buf += n;
        len -= n;
    }
    return (b << 16) | a;
}

static void put_be32(unsigned char *p, uint32_t v)
{
    p[0] = (unsigned char)(v >> 24);
    p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);
    p[3] = (unsigned char)v;
}

static int write_chunk(FILE *f, const char *type, const unsigned char *data,
                       size_t len)
{
    unsigned char hdr[8];
    unsigned char crcb[4];
    uint32_t crc;

    put_be32(hdr, (uint32_t)len);
    memcpy(hdr + 4, type, 4);
    if (fwrite(hdr, 1, 8, f) != 8)
        return -1;
    crc = crc32_update(0, (const unsigned char *)type, 4);
    if (len > 0) {
        if (fwrite(data, 1, len, f) != len)
            return -1;
        crc = crc32_update(crc, data, len);
    }
    put_be32(crcb, crc);
    if (fwrite(crcb, 1, 4, f) != 4)
        return -1;
    return 0;
}

int main(int argc, char **argv)
{
    int scale = 1;
    size_t len;
    char *buf;
    int out_w, out_h;
    size_t stride, raw_len, nblocks, zlen, zi, off;
    unsigned char *raw, *z;
    uint32_t adler;
    char *part;
    size_t plen;
    FILE *f;
    int ok;
    unsigned char ihdr[13];
    static const unsigned char sig[8] = {
        0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A
    };
    int y, x;

    if (argc < 3 || argc > 4)
        fail(2, "usage: sprite_png_op <sprite.pdl> <out.png> [scale]");
    if (argc == 4) {
        const char *s = argv[3];
        long v = 0;

        if (*s == '\0')
            fail(2, "bad scale");
        for (; *s; s++) {
            if (*s < '0' || *s > '9')
                fail(2, "bad scale");
            v = v * 10 + (*s - '0');
            if (v > MAX_SCALE)
                fail(2, "bad scale");
        }
        if (v < 1)
            fail(2, "bad scale");
        scale = (int)v;
    }

    buf = read_all(argv[1], &len);
    if (!buf)
        fail(3, "cannot read input");
    parse_input(buf);
    free(buf);

    if (!g_seen_sprite)
        fail(4, "no SPRITE record");
    if (g_h == 0)
        fail(4, "no ROW record");
    if (g_w <= 0)
        fail(4, "empty sprite");

    for (y = 0; y < g_h; y++) {
        for (x = 0; x < g_w; x++) {
            unsigned char c = (unsigned char)g_rows[y][x];

            if (c != '.' && !g_pal[c].set)
                fail(4, "character with no PAL entry");
        }
    }

    out_w = g_w * scale;
    out_h = g_h * scale;
    stride = 1 + (size_t)out_w * 4;
    raw_len = stride * (size_t)out_h;
    raw = malloc(raw_len);
    if (!raw)
        fail(3, "out of memory");
    for (y = 0; y < out_h; y++) {
        unsigned char *dst = raw + (size_t)y * stride;
        const char *src = g_rows[y / scale];

        *dst++ = 0; /* filter type: none */
        for (x = 0; x < out_w; x++) {
            unsigned char c = (unsigned char)src[x / scale];

            if (c == '.') {
                dst[0] = 0;
                dst[1] = 0;
                dst[2] = 0;
                dst[3] = 0;
            } else {
                dst[0] = g_pal[c].r;
                dst[1] = g_pal[c].g;
                dst[2] = g_pal[c].b;
                dst[3] = 255;
            }
            dst += 4;
        }
    }

    /* zlib stream made of deflate "stored" blocks. */
    nblocks = (raw_len + 65534u) / 65535u;
    if (nblocks == 0)
        nblocks = 1;
    zlen = 2 + raw_len + nblocks * 5 + 4;
    z = malloc(zlen);
    if (!z)
        fail(3, "out of memory");
    zi = 0;
    z[zi++] = 0x78; /* CMF: deflate, 32K window */
    z[zi++] = 0x01; /* FLG: check bits, no dictionary */
    off = 0;
    {
        size_t i;

        for (i = 0; i < nblocks; i++) {
            size_t n = raw_len - off;
            unsigned nn;

            if (n > 65535)
                n = 65535;
            z[zi++] = (i == nblocks - 1) ? 0x01 : 0x00; /* BFINAL, BTYPE 00 */
            z[zi++] = (unsigned char)(n & 0xFF);
            z[zi++] = (unsigned char)((n >> 8) & 0xFF);
            nn = (~(unsigned)n) & 0xFFFFu;
            z[zi++] = (unsigned char)(nn & 0xFF);
            z[zi++] = (unsigned char)((nn >> 8) & 0xFF);
            if (n > 0)
                memcpy(z + zi, raw + off, n);
            zi += n;
            off += n;
        }
    }
    adler = adler32_buf(raw, raw_len);
    z[zi++] = (unsigned char)(adler >> 24);
    z[zi++] = (unsigned char)(adler >> 16);
    z[zi++] = (unsigned char)(adler >> 8);
    z[zi++] = (unsigned char)adler;
    free(raw);

    crc32_init();

    plen = strlen(argv[2]);
    part = malloc(plen + 6);
    if (!part)
        fail(3, "out of memory");
    memcpy(part, argv[2], plen);
    memcpy(part + plen, ".part", 6);

    f = fopen(part, "wb");
    if (!f) {
        free(part);
        fail(3, "cannot write output");
    }
    ok = fwrite(sig, 1, 8, f) == 8;
    put_be32(ihdr, (uint32_t)out_w);
    put_be32(ihdr + 4, (uint32_t)out_h);
    ihdr[8] = 8;  /* bit depth */
    ihdr[9] = 6;  /* colour type: RGBA */
    ihdr[10] = 0; /* compression */
    ihdr[11] = 0; /* filter */
    ihdr[12] = 0; /* interlace */
    if (ok)
        ok = write_chunk(f, "IHDR", ihdr, 13) == 0;
    if (ok)
        ok = write_chunk(f, "IDAT", z, zi) == 0;
    if (ok)
        ok = write_chunk(f, "IEND", NULL, 0) == 0;
    if (fclose(f) != 0)
        ok = 0;
    free(z);
    if (!ok) {
        remove(part);
        free(part);
        fail(3, "cannot write output");
    }
    if (rename(part, argv[2]) != 0) {
        remove(part);
        free(part);
        fail(3, "cannot write output");
    }
    free(part);
    printf("OK %dx%d\n", out_w, out_h);
    return 0;
}
