/* taxes.h - what you take from your families and their trades. LEVY: a=id b=gold a day from ten fed families c=discontent added a day
 * d=percent due from a family trade e=words. The first row is the rate until you set another. */
static const Row *levy_row(void) { int n = S.arc.levy; for (int i = 0; i < nw; i++) if (is(&W[i], "LEVY") && !n--) return &W[i]; fprintf(stderr, "no LEVY row\n"); exit(2); }
static int levy_fact(const char *k, int *out) { if (strcmp(k, "tax_anger")) return 0; *out = atoi(levy_row()->c); return 1; }
static int levy_act(const char *cmd, const char *a, const char *b, int say) {
    if (strcmp(cmd, "tax") || strcmp(a, "families")) return -1;
    int k = 0; for (int i = 0; i < nw; i++) if (is(&W[i], "LEVY")) { if (!strcmp(W[i].a, b)) { if (S.arc.levy == k) return no(say, "that is the rate already"); S.arc.levy = k; if (say) printf("TAX on your families is now %s: %s\n", b, W[i].e); return 0; } k++; }
    return no(say, "tax families none, fair, heavy or cruel"); }
static void levy_choices(void) { char x[80], t[200]; if (!S.arc.families) return;
    for (int i = 0; i < nw; i++) if (is(&W[i], "LEVY")) { snprintf(x, sizeof x, "families %.40s", W[i].a); snprintf(t, sizeof t, "Tax your families %.40s: %.80s", W[i].a, W[i].e); offer("tax", x, t); } }
