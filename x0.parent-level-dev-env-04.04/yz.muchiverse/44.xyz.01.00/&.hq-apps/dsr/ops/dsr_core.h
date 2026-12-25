/* dsr_core.h - the one reading of the market game's ledger, shared by dsr_op (which appends rows) and dsr_manager (which shows them).
 * The ledger (state/ledger.txt) is the only authority: cash, holdings, the picked company and the last message are replayed from it.
 * Rows: NEW, PICK|TICKER, BUY|TICKER|qty|cents, SELL|TICKER|qty|cents. A row the rules cannot accept is skipped. Companies and the start cash are companies.pdl. */
#ifndef DSR_CORE_H
#define DSR_CORE_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define DSR_MAX 16
typedef struct { char tick[12], name[48]; long long price, held, paid; } DsrCo;
typedef struct { DsrCo co[DSR_MAX]; int n, pick; long long cash, lot; char last[96]; } Dsr;

static void dsr_trim(char *s) { size_t n = strlen(s); while (n && (s[n - 1] == ' ' || s[n - 1] == '\r' || s[n - 1] == '\n')) s[--n] = 0; }

static int dsr_find(const Dsr *d, const char *tick) { for (int i = 0; i < d->n; i++) if (!strcmp(d->co[i].tick, tick)) return i; return -1; }

static int dsr_load(const char *pkg, Dsr *d) {
    char path[4096], ln[256], verb[8], tick[12]; long long qty, cents, start = 0;
    memset(d, 0, sizeof(*d)); d->lot = 10;
    snprintf(path, sizeof(path), "%s/companies.pdl", pkg);
    FILE *f = fopen(path, "r"); if (!f) return 0;
    while (fgets(ln, sizeof(ln), f)) {
        DsrCo c; memset(&c, 0, sizeof(c));
        if (sscanf(ln, "CASH | %lld", &start) == 1 || sscanf(ln, "LOT | %lld", &d->lot) == 1) continue;
        if (d->n < DSR_MAX && sscanf(ln, "COMPANY | %11s | %47[^|]| %lld", c.tick, c.name, &c.price) == 3) { dsr_trim(c.name); d->co[d->n++] = c; }
    }
    fclose(f);
    d->cash = start; snprintf(d->last, sizeof(d->last), "New game. Pick a company, then buy or sell.");
    snprintf(path, sizeof(path), "%s/state/ledger.txt", pkg);
    f = fopen(path, "r"); if (!f) return d->n > 0;
    while (fgets(ln, sizeof(ln), f)) {
        if (!strncmp(ln, "NEW", 3)) { d->cash = start; d->pick = 0; for (int i = 0; i < d->n; i++) d->co[i].held = d->co[i].paid = 0; snprintf(d->last, sizeof(d->last), "New game started."); continue; }
        if (sscanf(ln, "PICK|%11s", tick) == 1) { int i = dsr_find(d, tick); if (i >= 0) { d->pick = i; snprintf(d->last, sizeof(d->last), "Looking at %s.", d->co[i].name); } continue; }
        if (sscanf(ln, "%7[A-Z]|%11[^|]|%lld|%lld", verb, tick, &qty, &cents) != 4 || qty <= 0 || cents <= 0) continue;
        int i = dsr_find(d, tick); if (i < 0) continue;
        DsrCo *c = &d->co[i];
        if (!strcmp(verb, "BUY") && d->cash >= qty * cents) { d->cash -= qty * cents; c->held += qty; c->paid += qty * cents; snprintf(d->last, sizeof(d->last), "Bought %lld %s.", qty, c->tick); }
        else if (!strcmp(verb, "SELL") && c->held >= qty) { c->paid -= c->paid * qty / c->held; c->held -= qty; d->cash += qty * cents; snprintf(d->last, sizeof(d->last), "Sold %lld %s.", qty, c->tick); }
    }
    fclose(f);
    return d->n > 0;
}
#endif
