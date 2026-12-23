/* anatomy_op (2026-12-23, D280): the PURE depth-and-bleed rule for injuries: how deep a body part is wounded and what is exposed. No engine, no stored state.
 *   anatomy_op depth  <anatomy.pdl> <species> <part> <damage> <hp_max>
 *   anatomy_op ledger <play.txt> <actor> <anatomy.pdl> <species> <hp_max>
 * RULE (GAME CONVENTION, hand values; the real process it names: tissue is lost from the OUTSIDE IN, and bleeding grows with the vessel-rich depth reached):
 *   depth = min(1, damage / (hp_max * 0.5))   half of the maximum hit points destroys a part down to its centre line.
 *   A layer row `LAYER | species | part | name | from | to | r | g | b | bleed` (depth is a fraction of the half-thickness, 0 = surface, 1 = centre) is EXPOSED when from < depth, REMOVED when to <= depth.
 *   Rows of the species with the part name apply; rows with part `any` apply to every part, except that a part-specific row hides an `any` row whose name is the same. Species without rows use `default`.
 *   deepest = the exposed layer with the largest `from` (ties: the later row); bleed = the bleed of the deepest exposed layer (blood per second, GAME CONVENTION).
 * `depth` prints:   WOUND <part> damage=<n> depth=<0.000> deepest=<layer|none> bleed=<0.0> removed=<a,b|none>
 * `ledger` sums the damage of the `HURT | <actor> | <hp before> | <hp after> | <by> ...` rows (damage = before - after; a row that heals or does not change is ignored) of the ledger (a missing part column means the TORSO, "centre mass", until the shot row carries the hit height: D279 step 3; a 5th+ column `part=<name>` names it) and prints one WOUND line per wounded part, then `BLEED total=<sum>` and `PARTS n=<count>`.
 * Exit: 0 ok; 2 bad usage or a number out of range (hp_max < 1, damage < 0); 3 a file is unreadable; 4 no layers for the species or `default`.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/anatomy_op.+x ops/anatomy_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXL 128
typedef struct { char sp[24], part[24], name[24]; double from, to, bleed; } Layer;
static Layer L[MAXL];
static int nl;
static int num(const char *s, double *o) { char *e; double v = strtod(s, &e); if (e == s || *e) return 0; *o = v; return 1; }
static char *trim(char *s) { while (*s == ' ' || *s == '\t') s++; char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; return s; }
static int load(const char *path) {
    FILE *f = fopen(path, "r");
    char ln[400];
    if (!f) return 3;
    while (fgets(ln, sizeof ln, f)) {
        char *t = trim(ln), *p[12];
        int k = 0;
        if (!*t || *t == '#') continue;
        for (char *c = t;;) { char *b = strchr(c, '|'); if (b) *b = 0; if (k < 12) p[k] = trim(c); k++; if (!b) break; c = b + 1; }
        if (k != 10 || strcmp(p[0], "LAYER") || nl >= MAXL) continue;
        Layer *l = &L[nl];
        if (!num(p[4], &l->from) || !num(p[5], &l->to) || !num(p[9], &l->bleed)) continue;
        snprintf(l->sp, sizeof l->sp, "%s", p[1]); snprintf(l->part, sizeof l->part, "%s", p[2]); snprintf(l->name, sizeof l->name, "%s", p[3]);
        nl++;
    }
    fclose(f);
    return 0;
}
static int has_species(const char *sp) { for (int i = 0; i < nl; i++) if (!strcmp(L[i].sp, sp)) return 1; return 0; }
/* the layers that apply to (species, part): specific rows first, an `any` row only when no specific row has its name */
static int applicable(const char *sp, const char *part, int *idx) {
    int n = 0;
    for (int i = 0; i < nl; i++) {
        if (strcmp(L[i].sp, sp)) continue;
        if (!strcmp(L[i].part, part)) { idx[n++] = i; continue; }
        if (strcmp(L[i].part, "any")) continue;
        int shadow = 0;
        for (int j = 0; j < nl; j++) if (!strcmp(L[j].sp, sp) && !strcmp(L[j].part, part) && !strcmp(L[j].name, L[i].name)) shadow = 1;
        if (!shadow) idx[n++] = i;
    }
    return n;
}
static double wound(const char *sp, const char *part, double dmg, double hpmax) {
    int idx[MAXL], n = applicable(sp, part, idx), deep = -1;
    double depth = dmg / (hpmax * 0.5), bleed = 0;
    char removed[200] = "";
    if (depth > 1) depth = 1;
    for (int q = 0; q < n; q++) {
        Layer *l = &L[idx[q]];
        if (l->from < depth) { if (deep < 0 || l->from >= L[deep].from) deep = idx[q]; }
        if (l->to <= depth && dmg > 0) { if (removed[0]) strncat(removed, ",", sizeof removed - strlen(removed) - 1); strncat(removed, l->name, sizeof removed - strlen(removed) - 1); }
    }
    if (dmg <= 0) deep = -1;
    if (deep >= 0) bleed = L[deep].bleed;
    printf("WOUND %s damage=%g depth=%.3f deepest=%s bleed=%.1f removed=%s\n", part, dmg, depth, deep >= 0 ? L[deep].name : "none", bleed, removed[0] ? removed : "none");
    return bleed;
}
int main(int argc, char **argv) {
    if (argc >= 7 && !strcmp(argv[1], "depth")) {
        double dmg, hp; int rc = load(argv[2]);
        if (rc) return rc;
        if (!num(argv[5], &dmg) || !num(argv[6], &hp) || dmg < 0 || hp < 1) { fprintf(stderr, "anatomy_op: a number is out of range\n"); return 2; }
        const char *sp = has_species(argv[3]) ? argv[3] : "default";
        if (!has_species(sp)) return 4;
        wound(sp, argv[4], dmg, hp);
        return 0;
    }
    if (argc >= 7 && !strcmp(argv[1], "ledger")) {
        double hp; int rc = load(argv[4]);
        if (rc) return rc;
        if (!num(argv[6], &hp) || hp < 1) { fprintf(stderr, "anatomy_op: hp_max out of range\n"); return 2; }
        const char *sp = has_species(argv[5]) ? argv[5] : "default";
        if (!has_species(sp)) return 4;
        FILE *f = fopen(argv[2], "r");
        char ln[600], parts[16][24];
        double dm[16];
        int np = 0;
        if (!f) return 3;
        while (fgets(ln, sizeof ln, f)) {
            char *t = trim(ln), *p[12];
            int k = 0;
            double d, hb, ha;
            if (strncmp(t, "HURT", 4)) continue;
            for (char *c = t;;) { char *b = strchr(c, '|'); if (b) *b = 0; if (k < 12) p[k] = trim(c); k++; if (!b) break; c = b + 1; }
            if (k < 5 || strcmp(p[0], "HURT") || strcmp(p[1], argv[3]) || !num(p[2], &hb) || !num(p[3], &ha) || (d = hb - ha) <= 0) continue;
            const char *part = "torso";
            for (int i = 5; i < k; i++) if (!strncmp(p[i], "part=", 5)) part = p[i] + 5;
            int q = 0;
            while (q < np && strcmp(parts[q], part)) q++;
            if (q == np) { if (np >= 16) continue; snprintf(parts[np], sizeof parts[0], "%.23s", part); dm[np++] = 0; }
            dm[q] += d;
        }
        fclose(f);
        double total = 0;
        for (int q = 0; q < np; q++) total += wound(sp, parts[q], dm[q], hp);
        printf("BLEED total=%.1f\nPARTS n=%d\n", total, np);
        return 0;
    }
    fprintf(stderr, "usage: anatomy_op depth <anatomy.pdl> <species> <part> <damage> <hp_max> | ledger <play.txt> <actor> <anatomy.pdl> <species> <hp_max>\n");
    return 2;
}
