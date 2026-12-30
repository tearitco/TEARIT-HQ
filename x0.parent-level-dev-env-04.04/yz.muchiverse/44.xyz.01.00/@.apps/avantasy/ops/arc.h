/* arc.h - the young King's arc, part of avantasy_op (included, one replay, one authority). One data file (data/arc.pdl) holds every number and name;
 * with no rows the whole arc is off. Each part is its own header; this one only joins them: the dawn, the commands, the facts and the next step.
 * NEXT: a=fact b=lt|gt|eq c=number d=words. Rows go in the order of the story; the first one that is true is the next thing to do. */
static int arc_on(void) { return find("RULE", "arc_on") != NULL; }
static int arc_no(const Row *r, int cap) { int k = 0; for (int i = 0; i < nw && &W[i] != r; i++) k += is(&W[i], r->k); if (k >= cap) { fprintf(stderr, "too many %s rows\n", r->k); exit(2); } return k; }
#include "loyalty.h"
#include "farms.h"
#include "taxes.h"
#include "trades.h"
#include "castle.h"
#include "families.h"
#include "war.h"
static void arc_dawn(int say) { if (!arc_on()) return;
    farms_dawn(say);
    trades_dawn(say);
    castle_dawn(say);
    families_dawn(say);
    war_dawn(say);
    loyalty_dawn(say); }
static void arc_victory(void) { S.arc.won_day = S.t / watches() + 1; }
static int arc_fact(const char *k, int *out) {
    if (loyalty_fact(k, out)) return 1;
    if (farms_fact(k, out)) return 1;
    if (trades_fact(k, out)) return 1;
    if (castle_fact(k, out)) return 1;
    if (families_fact(k, out)) return 1;
    if (levy_fact(k, out)) return 1;
    if (war_fact(k, out)) return 1;
    return 0; }
static void arc_next(void) { if (!arc_on() || !S.race) return;
    if (S.troops + coming() + away() <= 0) { printf("NEXT Your army is gone: type %s to begin again.\n", shared_world ? "rise" : "restart"); return; }
    for (int i = 0; i < nw; i++) if (is(&W[i], "NEXT") && holds(W[i].a, W[i].b, atoi(W[i].c))) { printf("NEXT %s\n", W[i].d); return; } }
/* returns -1 when the command is not one of the arc's */
static int arc_act(const char *cmd, const char *arg, int say) { if (!arc_on()) return -1;
    char a[64] = "", b[64] = ""; sscanf(arg, "%63s %63s", a, b); int rc;
    if ((rc = loyalty_act(cmd, a, say)) >= 0) return rc;
    if ((rc = farms_act(cmd, a, b, say)) >= 0) return rc;
    if ((rc = trades_act(cmd, a, say)) >= 0) return rc;
    if ((rc = castle_act(cmd, a, say)) >= 0) return rc;
    if ((rc = families_act(cmd, a, say)) >= 0) return rc;
    if ((rc = levy_act(cmd, a, b, say)) >= 0) return rc;
    if ((rc = war_act(cmd, a, b, say)) >= 0) return rc;
    return -1; }
static int arc_show(const char *cmd) { if (!arc_on()) return 0;
    if (!strcmp(cmd, "followers")) { followers_show(); return 1; }
    if (!strcmp(cmd, "farms")) { farms_show(); return 1; }
    if (!strcmp(cmd, "shops")) { shops_show(); return 1; }
    if (!strcmp(cmd, "castle")) { castle_show(); return 1; }
    if (!strcmp(cmd, "people")) { people_show(); return 1; }
    if (!strcmp(cmd, "war")) { war_show(); return 1; }
    if (!strcmp(cmd, "next")) { arc_next(); return 1; }
    return 0; }
static void arc_choices(void) { if (!arc_on()) return;
    loyalty_choices(); farms_choices(); trades_choices(); castle_choices(); families_choices(); levy_choices(); war_choices(); }
