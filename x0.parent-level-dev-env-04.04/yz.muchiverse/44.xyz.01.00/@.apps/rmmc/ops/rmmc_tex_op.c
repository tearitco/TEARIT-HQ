/*
 * rmmc_tex_op - recolour dark flecks in a 16 x 16 RGBA texture.
 *
 * Usage: rmmc_tex_op retint <in.rgba> <out.rgba> <threshold_luma> <r1> <g1> <b1> <r2> <g2> <b2>
 *
 * Format: input and output are raw 16 x 16 RGBA textures, exactly
 * 1024 bytes (4 bytes per pixel: R G B A). For every pixel,
 * luma = 0.299*R + 0.587*G + 0.114*B (double). If luma is below
 * threshold_luma, the pixel is a fleck: with t = luma / threshold_luma,
 * each RGB channel is replaced by c1 + (c2 - c1) * t, rounded to the
 * nearest integer and clamped to 0..255, where (r1,g1,b1) is the dark
 * colour and (r2,g2,b2) is the bright colour. Alpha is never changed.
 * A pixel with luma >= threshold_luma is copied byte for byte.
 * Threshold 0 is valid and changes nothing.
 *
 * On success exactly one line is printed on stdout: changed=<n>,
 * where n counts fleck pixels even if the new colour equals the old.
 * The output is written atomically via <out>.tmp then rename.
 *
 * Exit codes: 0 on success; 2 with a one-line reason on stderr for a
 * wrong argument count, an unreadable input, an input that is not
 * exactly 1024 bytes, a threshold or colour that is not an integer
 * in the range 0..255, or an output that cannot be written.
 *
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o rmmc_tex_op rmmc_tex_op.c -lm
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int parse_byte(const char *s, int *out)
{
    size_t i = 0;
    int neg = 0;
    long v = 0;

    if (s == NULL || s[0] == '\0') {
        return 0;
    }
    if (s[i] == '+' || s[i] == '-') {
        neg = (s[i] == '-');
        i++;
        if (s[i] == '\0') {
            return 0;
        }
    }
    for (; s[i] != '\0'; i++) {
        if (s[i] < '0' || s[i] > '9') {
            return 0;
        }
        if (v <= 10000L) {
            v = v * 10L + (long)(s[i] - '0');
        }
    }
    if (neg) {
        if (v != 0L) {
            return 0;
        }
        v = 0L;
    }
    if (v < 0L || v > 255L) {
        return 0;
    }
    *out = (int)v;
    return 1;
}

static int blend_channel(int c1, int c2, double t)
{
    double v = (double)c1 + ((double)c2 - (double)c1) * t;
    long r = llround(v);

    if (r < 0L) {
        r = 0L;
    }
    if (r > 255L) {
        r = 255L;
    }
    return (int)r;
}

int main(int argc, char *argv[])
{
    int threshold;
    int c1[3];
    int c2[3];
    const char *in_path;
    const char *out_path;
    FILE *in;
    unsigned char buf[1025];
    size_t nread;
    int changed = 0;
    size_t out_len;
    char *tmp_path;
    FILE *out;
    size_t written;
    int flush_ok;
    int close_ok;
    int i;

    if (argc != 11 || strcmp(argv[1], "retint") != 0) {
        fprintf(stderr, "error: usage: rmmc_tex_op retint <in.rgba> <out.rgba> <threshold_luma> <r1> <g1> <b1> <r2> <g2> <b2>\n");
        return 2;
    }

    if (!parse_byte(argv[4], &threshold) ||
        !parse_byte(argv[5], &c1[0]) ||
        !parse_byte(argv[6], &c1[1]) ||
        !parse_byte(argv[7], &c1[2]) ||
        !parse_byte(argv[8], &c2[0]) ||
        !parse_byte(argv[9], &c2[1]) ||
        !parse_byte(argv[10], &c2[2])) {
        fprintf(stderr, "error: threshold and colours must be integers in 0..255\n");
        return 2;
    }

    in_path = argv[2];
    out_path = argv[3];

    in = fopen(in_path, "rb");
    if (in == NULL) {
        fprintf(stderr, "error: cannot read input\n");
        return 2;
    }
    nread = fread(buf, 1, sizeof buf, in);
    if (ferror(in)) {
        fclose(in);
        fprintf(stderr, "error: cannot read input\n");
        return 2;
    }
    fclose(in);
    if (nread != 1024) {
        fprintf(stderr, "error: input is not exactly 1024 bytes\n");
        return 2;
    }

    if (threshold > 0) {
        for (i = 0; i < 256; i++) {
            size_t base = (size_t)i * 4u;
            double r = (double)buf[base + 0];
            double g = (double)buf[base + 1];
            double b = (double)buf[base + 2];
            double luma = 0.299 * r + 0.587 * g + 0.114 * b;

            if (luma < (double)threshold) {
                double t = luma / (double)threshold;

                buf[base + 0] = (unsigned char)blend_channel(c1[0], c2[0], t);
                buf[base + 1] = (unsigned char)blend_channel(c1[1], c2[1], t);
                buf[base + 2] = (unsigned char)blend_channel(c1[2], c2[2], t);
                changed++;
            }
        }
    }

    out_len = strlen(out_path);
    tmp_path = (char *)malloc(out_len + 5u);
    if (tmp_path == NULL) {
        fprintf(stderr, "error: cannot write output\n");
        return 2;
    }
    memcpy(tmp_path, out_path, out_len);
    memcpy(tmp_path + out_len, ".tmp", 5);

    out = fopen(tmp_path, "wb");
    if (out == NULL) {
        free(tmp_path);
        fprintf(stderr, "error: cannot write output\n");
        return 2;
    }
    written = fwrite(buf, 1, 1024, out);
    flush_ok = (fflush(out) == 0);
    close_ok = (fclose(out) == 0);
    if (written != 1024 || !flush_ok || !close_ok) {
        remove(tmp_path);
        free(tmp_path);
        fprintf(stderr, "error: cannot write output\n");
        return 2;
    }
    if (rename(tmp_path, out_path) != 0) {
        remove(tmp_path);
        free(tmp_path);
        fprintf(stderr, "error: cannot write output\n");
        return 2;
    }
    free(tmp_path);

    printf("changed=%d\n", changed);
    return 0;
}
