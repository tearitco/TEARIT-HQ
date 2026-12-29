/* dsr_suitop.h - the buttons of dsr_suitmenus.h. Included by dsr_corpop.h, whose macros it uses. */
static int at_verb(Dsr *d, const char *verb, const char *typed, char *row, size_t cap, const char **why) {
    static char no[128]; int i = d->pick; long long v[3];
    if (IS("antitrust")) { IFNO(at_why(d, i)); GO("kat"); }
    if (PRE("katn") || IS("katyes")) { if (!corp_rep(d->report, IS("katyes") ? "katy" : "kat", v)) NO("There is nothing to answer here."); IFNO(at_why(d, i)); long long most = at_claim(d, i, dsr_defendant(d, i));
        if (IS("katyes")) ROW("AT2|%s|%lld", d->co[i].tick, v[0] * 100 > most ? most : v[0] * 100);
        long long a = verb[4] == '-' ? most * atoi(verb + 5) / 100 : dsr_typeddol(typed) * 100; if (a < 0 || (verb[4] != '-' && a <= 0)) NO("Type a sum in whole dollars."); if (a > most) NO("The claim is %lld.%02lld. Ask for no more.", MNY(most)); GO("katyq%lld", a / 100); }
    if (PRE("kadn") || IS("kadyes")) { if (!d->ad_ask || !d->ad_due || !corp_rep(d->report, IS("kadyes") ? "kady" : "kad", v)) NO("There is nothing to answer here.");
        if (IS("kadyes")) ROW("ATA|%lld", v[0] * 100);
        long long a = verb[4] == '-' ? d->ad_sum * atoi(verb + 5) / 100 : dsr_typeddol(typed) * 100; if (a < 0 || (verb[4] != '-' && a <= 0)) NO("Type a sum in whole dollars."); if (a > d->ad_sum) NO("They claim only %lld.%02lld.", MNY(d->ad_sum)); GO("kadyq%lld", a / 100); }
    return 0; }
