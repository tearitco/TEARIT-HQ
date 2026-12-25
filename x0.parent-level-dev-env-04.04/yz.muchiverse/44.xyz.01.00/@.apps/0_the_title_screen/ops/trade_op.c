#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static int parse_i64(const char *s, int64_t *out) {
    char *end;
    long long v;
    const char *p;

    if (s == NULL || *s == '\0') {
        return 0;
    }
    p = s;
    if (*p == '-') {
        p++;
    }
    if (*p == '\0') {
        return 0;
    }
    while (*p >= '0' && *p <= '9') {
        p++;
    }
    if (*p != '\0') {
        return 0;
    }
    errno = 0;
    v = strtoll(s, &end, 10);
    if (errno != 0 || *end != '\0') {
        return 0;
    }
    *out = (int64_t)v;
    return 1;
}

int main(int argc, char **argv) {
    int64_t price;
    int64_t buyer_coins;
    int64_t seller_coins;
    int64_t rake_pct;
    int64_t seller_count;
    int64_t rake;
    int64_t buyer_after;
    int64_t seller_after;

    if (argc != 6) {
        return 2;
    }
    if (!parse_i64(argv[1], &price) || !parse_i64(argv[2], &buyer_coins) ||
        !parse_i64(argv[3], &seller_coins) || !parse_i64(argv[4], &rake_pct) ||
        !parse_i64(argv[5], &seller_count)) {
        return 2;
    }
    if (price < 0 || buyer_coins < 0 || seller_coins < 0 || rake_pct < 0 || seller_count < 0) {
        return 2;
    }
    if (rake_pct > 100 || price > 1000000000000LL || buyer_coins > 1000000000000LL ||
        seller_coins > 1000000000000LL || seller_count > 1000000000000LL) {
        return 2; /* cap keeps price*rake_pct and the sums far from int64 overflow */
    }
    if (seller_count < 2) {
        return 6;
    }
    if (buyer_coins < price) {
        return 5;
    }
    if (price == 0) {
        rake = 0;
        buyer_after = buyer_coins;
        seller_after = seller_coins;
    } else {
        rake = (price * rake_pct) / 100;
        buyer_after = buyer_coins - price;
        seller_after = seller_coins + (price - rake);
    }
    printf("buyer=%" PRId64 " seller=%" PRId64 " rake=%" PRId64 "\n", buyer_after, seller_after, rake);
    return 0;
}
