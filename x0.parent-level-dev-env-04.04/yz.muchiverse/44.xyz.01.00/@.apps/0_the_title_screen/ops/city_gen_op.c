/* city_gen_op (2026-12-14): deterministic city chunk generator, a pure function of (seed, chunk x, chunk z). DRAFTED by a free worker (opencode subq-savant-1.4-free), read line by line and accepted by claude; judged by case city_gen (hand values from an independent node oracle).
 *   city_gen_op <seed> <cx> <cz>   seed 0..2147483647, cx cz decimal integers (may be negative)
 * Output (stdout, exit 0): "CHUNK <seed> <cx> <cz>" then 16 lines of 16 chars (lz 0..15, lx 0..15).
 *   '=' road (mx==0 or mz==0), '.' pavement (mx or mz is 1 or 7), else block (bx,bz): FNV-1a 32
 *   over "<seed>,<bx>,<bz>" -> 'p' if h%5==0 else '1'+((h/5)%9). gx=cx*16+lx, gz=cz*16+lz.
 * Exit: 0 ok, 2 bad usage / bad arguments.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/city_gen_op.+x ops/city_gen_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>

static int usage(void) {
    fprintf(stderr, "usage: city_gen_op <seed> <cx> <cz>\n");
    return 2;
}

/* Parse a decimal integer (optional leading minus). Rejects empty, trailing junk, overflow. */
static int parse_i64(const char *s, long long *out) {
    char *e;
    long long v;
    if (!s || !*s) return 0;
    errno = 0;
    v = strtoll(s, &e, 10);
    if (e == s || *e != '\0' || errno == ERANGE) return 0;
    *out = v;
    return 1;
}

/* Floor modulo 8: result 0..7, correct for negatives (C % truncates toward zero). */
static int mod8(long long a) {
    int r = (int)(a % 8);
    if (r < 0) r += 8;
    return r;
}

/* Floor division by 8: correct for negatives (C / truncates toward zero). */
static long long floordiv8(long long a) {
    long long r = a % 8;
    if (r < 0) r += 8;
    return (a - r) / 8;
}

/* FNV-1a 32 bit over a NUL-terminated ASCII string. */
static uint32_t fnv1a(const char *s) {
    uint32_t h = 2166136261u;
    while (*s) {
        h ^= (uint8_t)*s++;
        h *= 16777619u;
    }
    return h;
}

int main(int argc, char **argv) {
    long long seed, cx, cz;
    if (argc != 4) return usage();
    if (!parse_i64(argv[1], &seed) || !parse_i64(argv[2], &cx) || !parse_i64(argv[3], &cz))
        return usage();
    if (seed < 0 || seed > 2147483647LL) return usage();
    /* Reject chunk coords whose origin would overflow signed 64-bit math. */
    if (cx > (LLONG_MAX - 15) / 16 || cx < (LLONG_MIN + 15) / 16) return usage();
    if (cz > (LLONG_MAX - 15) / 16 || cz < (LLONG_MIN + 15) / 16) return usage();

    /* Print header with the three numbers as given, re-printed as integers. */
    printf("CHUNK %lld %lld %lld\n", seed, cx, cz);

    for (int lz = 0; lz < 16; lz++) {
        long long gz = cz * 16LL + lz;
        int mz = mod8(gz);
        long long bz = floordiv8(gz);
        for (int lx = 0; lx < 16; lx++) {
            long long gx = cx * 16LL + lx;
            int mx = mod8(gx);
            long long bx = floordiv8(gx);
            char g;
            if (mx == 0 || mz == 0) {
                g = '=';
            } else if (mx == 1 || mx == 7 || mz == 1 || mz == 7) {
                g = '.';
            } else {
                /* Inside block (bx,bz): hash the ASCII key "<seed>,<bx>,<bz>". */
                char key[96];
                snprintf(key, sizeof key, "%lld,%lld,%lld", seed, bx, bz);
                uint32_t h = fnv1a(key);
                if (h % 5u == 0u) g = 'p';
                else g = (char)('1' + (int)((h / 5u) % 9u));
            }
            putchar(g);
        }
        putchar('\n');
    }
    return 0;
}
