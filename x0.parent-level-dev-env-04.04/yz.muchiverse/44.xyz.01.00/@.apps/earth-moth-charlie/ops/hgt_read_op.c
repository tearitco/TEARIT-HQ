#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

static int parse_double(const char *s, double *out)
{
    char *end = NULL;
    double v;

    errno = 0;
    v = strtod(s, &end);
    if (end == s || *end != '\0' || errno == ERANGE)
        return 0;
    *out = v;
    return 1;
}

int main(int argc, char **argv)
{
    const char *path;
    double tile_lat, tile_lon, lat, lon;
    long samples;
    char *end = NULL;
    FILE *f;
    struct stat st;
    unsigned long long s, fsize, offset;
    double rf, cf;
    long long row, col;
    unsigned char buf[2];
    int16_t v;

    if (argc != 7)
        return 2;

    path = argv[1];
    if (!parse_double(argv[2], &tile_lat) || !parse_double(argv[3], &tile_lon) ||
        !parse_double(argv[5], &lat) || !parse_double(argv[6], &lon))
        return 2;

    errno = 0;
    samples = strtol(argv[4], &end, 10);
    if (end == argv[4] || *end != '\0' || errno == ERANGE || samples <= 0)
        return 2;

    if (!(lat >= tile_lat && lat <= tile_lat + 1.0 &&
          lon >= tile_lon && lon <= tile_lon + 1.0))
        return 2;

    f = fopen(path, "rb");
    if (!f)
        return 2;

    if (fstat(fileno(f), &st) != 0 || st.st_size < 0) {
        fclose(f);
        return 2;
    }

    s = (unsigned long long)samples;
    fsize = (unsigned long long)st.st_size;
    if (s > 3000000000ULL || s * s * 2ULL != fsize) {
        fclose(f);
        return 2;
    }

    rf = (tile_lat + 1.0 - lat) * (double)(samples - 1);
    cf = (lon - tile_lon) * (double)(samples - 1);
    if (rf < 0.0)
        rf = 0.0;
    if (cf < 0.0)
        cf = 0.0;
    if (rf > (double)(samples - 1))
        rf = (double)(samples - 1);
    if (cf > (double)(samples - 1))
        cf = (double)(samples - 1);
    row = (long long)(rf + 0.5);
    col = (long long)(cf + 0.5);

    offset = ((unsigned long long)row * s + (unsigned long long)col) * 2ULL;
    if (fseeko(f, (off_t)offset, SEEK_SET) != 0) {
        fclose(f);
        return 2;
    }
    if (fread(buf, 1, sizeof buf, f) != sizeof buf) {
        fclose(f);
        return 2;
    }
    fclose(f);

    v = (int16_t)((uint16_t)((uint16_t)buf[0] << 8) | (uint16_t)buf[1]);
    if (v == -32768) {
        printf("VOID\n");
        return 3;
    }
    printf("ELEV %d\n", (int)v);
    return 0;
}
