/* dsr_order_op - DSR player orders (2026-12-10): append ONE order row to a scratch game's world ledger, to be applied by the next dsr_day_tick.
 *
 * Usage:  dsr_order_op <game_root> <kind> <entity> <value>
 *   set_price  dsrtest_store_<c><n> <cents>     standing posted price (1..100000)
 *   borrow     dsrtest_store_<c><n> <cents>     take a loan from the store's bank (bank reserves must cover it)
 *   repay      dsrtest_store_<c><n> <cents>     repay part of the loan (bounded by the loan and the store's cash)
 *   buy_food   dsrtest_store_<c><n> <units>     the civ's population buys FOOD units at the store's price
 *   buy_shares dsrtest_store_<c><n> <shares>    the civ's population buys NEW shares the store issues, at share_price (shares outstanding grow; cash goes to the store)
 *   sell_shares dsrtest_store_<c><n> <shares>   the civ sells shares it holds back to the store, at share_price (bounded by held_civ and the store's cash)
 *
 * It writes ONLY `ORDER|<day+1>|<kind>|<entity>|<value>` to <game>/dsr_world/world_ledger.txt (append-only). Nothing else changes: the tick
 * (dsr_day_tick, apply_orders) is the rule and re-checks every order when it applies it. This op checks the same things early so a bad
 * press is refused at once (exit 2, one line `ORDER-REFUSED <why>`); the tick may still skip an order if the world changed (ORDERSKIP row).
 * Exit 0 = `ORDER-OK <kind> <entity> <value> for day <n>`. Build: see build_dsr_sim.sh.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define P 4096

static long kv(const char *path, const char *key) {
    char ln[256];
    size_t kl = strlen(key);
    long v = 0;
    FILE *fp = fopen(path, "r");
    if (!fp) return 0;
    while (fgets(ln, sizeof ln, fp))
        if (!strncmp(ln, key, kl) && ln[kl] == '=') { v = atol(ln + kl + 1); break; }
    fclose(fp);
    return v;
}

static int refuse(const char *why) { printf("ORDER-REFUSED %s\n", why); return 2; }

int main(int argc, char **argv) {
    if (argc != 5) { fprintf(stderr, "usage: dsr_order_op <game_root> <kind> <entity> <value>\n"); return 2; }
    const char *game = argv[1], *kind = argv[2], *ent = argv[3];
    long val = atol(argv[4]);
    char wv[P], pth[P], ledger[P];
    snprintf(wv, sizeof wv, "%s/dsr_world/variables.txt", game);
    snprintf(ledger, sizeof ledger, "%s/dsr_world/world_ledger.txt", game);
    if (access(wv, R_OK) != 0) return refuse("no-game-here");
    long day = kv(wv, "day") + 1;   /* the next tick applies it */

    /* the entity must be a store of the game; its civ letter is the byte after dsrtest_store_ */
    if (strncmp(ent, "dsrtest_store_", 14)) return refuse("not-a-store");
    char civ = ent[14];
    snprintf(pth, sizeof pth, "%s/pals/%s/variables.txt", game, ent);
    if (kv(pth, "cash") == 0 && kv(pth, "stock") == 0 && kv(pth, "price") == 0) return refuse("no-such-store");

    if (!strcmp(kind, "set_price")) {
        if (val < 1 || val > 100000) return refuse("price-out-of-range");
    } else if (!strcmp(kind, "borrow") || !strcmp(kind, "repay")) {
        if (val <= 0) return refuse("amount");
        long bn = kv(pth, "loan_bank"); if (bn <= 0) bn = 1;
        char bank[P];
        snprintf(bank, sizeof bank, "%s/pals/dsrtest_bank_%c%ld/variables.txt", game, civ, bn);
        if (!strcmp(kind, "borrow")) {
            if (val > kv(bank, "reserves")) return refuse("bank-short");
        } else {
            if (val > kv(pth, "loan_balance") || val > kv(pth, "cash")) return refuse("over-loan-or-cash");
        }
    } else if (!strcmp(kind, "buy_food")) {
        long px = kv(pth, "posted"); if (px <= 0) px = kv(pth, "price");
        char pop[P];
        snprintf(pop, sizeof pop, "%s/pals/dsrtest_population_%c/variables.txt", game, civ);
        if (val <= 0 || val > kv(pth, "stock") || px <= 0) return refuse("stock-or-price");
        if (val * px > kv(pop, "cash")) return refuse("population-cash");
    } else if (!strcmp(kind, "buy_shares") || !strcmp(kind, "sell_shares")) {
        long sp = kv(pth, "share_price");
        char pop[P];
        snprintf(pop, sizeof pop, "%s/pals/dsrtest_population_%c/variables.txt", game, civ);
        if (val <= 0 || sp <= 0) return refuse("amount-or-price");
        if (!strcmp(kind, "buy_shares")) {
            if (val * sp > kv(pop, "cash")) return refuse("population-cash");
        } else {
            if (val > kv(pth, "held_civ")) return refuse("not-held");
            if (val * sp > kv(pth, "cash")) return refuse("store-cash");
        }
    } else {
        return refuse("unknown-kind");
    }

    FILE *f = fopen(ledger, "a");
    if (!f) return refuse("cannot-write-ledger");
    fprintf(f, "ORDER|%ld|%s|%s|%ld\n", day, kind, ent, val);
    fclose(f);
    printf("ORDER-OK %s %s %ld for day %ld\n", kind, ent, val, day);
    return 0;
}
