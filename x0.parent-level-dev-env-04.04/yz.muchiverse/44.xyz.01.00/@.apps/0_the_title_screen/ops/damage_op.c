/* damage_op (2026-12-14): car DAMAGE for a game, derived from append-only DAMAGE rows (health is never stored), plus impact energy. GENERIC V1: every material acts only through a strength number. DRAFTED by a free worker on the MAC (opencode subq-savant-1.4-free), read line by line; THREE changes by claude: hp printed with %.15g (not %g: 1234567 printed as 1.23457e+06), a negative DAMAGE amount is refused (a repair is its own row, never a negative damage that heals above max), a material strength <= 0 is refused. Judged by case damage_op. No files are written.
 *   damage_op health <rules.pdl> <rows.pdl> <vehicle>
 *   damage_op impact <rules.pdl> <material> <speed> <mass_a> <mass_b>
 * FILES (" | " separated rows, '#' starts a comment, blank lines skipped):
 *   rules: PART | name | max_hp      MATERIAL | name | strength (joules per hp lost)
 *   rows:  DAMAGE | vehicle | part | material | amount_hp | cause | tick
 * RULE health: one "HEALTH | <vehicle> | <part> | <hp> | <max>" line per PART in rules order,
 *      hp = max minus the sum of that vehicle's DAMAGE amounts for the part, never below 0;
 *      then "STATUS | <vehicle> | <s>": WRECK if part body has 0 hp, else damaged if any part
 *      lost hp, else ok. A DAMAGE row naming a part with no PART row is an error (exit 3).
 *      A vehicle with no rows is all full and ok.
 *      impact: reduced mass m = mass_a*mass_b/(mass_a+mass_b), except mass_b 0 means an
 *      immovable wall and m = mass_a; E = 0.5*m*speed*speed joules. Prints
 *      "IMPACT | <material> | <E truncated> | <floor(E / strength)>".
 * Exit: 0 ok, 2 bad usage / a non-number / a mass below 0 / speed below 0, 3 unreadable file / unknown part or material.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/damage_op.+x ops/damage_op.c -lm
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define LBUF 4096
#define MAXNAME 64
#define MAXPARTS 64
#define MAXMATS 64
#define MAXDMG 4096
static struct { char name[MAXNAME]; double max; } part[MAXPARTS]; static int npart;
static struct { char name[MAXNAME]; double strength; } mat[MAXMATS]; static int nmat;
static struct { char vehicle[MAXNAME], part[MAXNAME], material[MAXNAME]; double amount; } dmg[MAXDMG]; static int ndmg;
static int is_ws(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
static char *trim(char *s) {
    while (is_ws(*s)) s++;
    char *e = s + strlen(s);
    while (e > s && is_ws(e[-1])) *--e = 0;
    return s; }
static int split(char *ln, char **fld, int maxf) {
    int n = 0; char *c = ln;
    for (;;) {
        char *t = strchr(c, '|');
        if (t) *t = 0;
        if (n < maxf) fld[n++] = trim(c);
        if (!t) break;
        c = t + 1; }
    return n; }
static int parse_num(const char *s, double *v) {
    if (!s || !*s) return 0;
    char *e; double d = strtod(s, &e);
    if (e == s || *e || !isfinite(d)) return 0;
    *v = d; return 1; }
static int find_part(const char *name) { for (int i = 0; i < npart; i++) if (!strcmp(part[i].name, name)) return i; return -1; }
static int find_mat(const char *name) { for (int i = 0; i < nmat; i++) if (!strcmp(mat[i].name, name)) return i; return -1; }
static int load_rules(const char *path) {
    char ln[LBUF]; FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr, "damage_op: cannot read %s\n", path); return -1; }
    npart = nmat = 0;
    while (fgets(ln, sizeof ln, f)) {
        char *h = strchr(ln, '#'), *fld[8]; int n;
        if (h) *h = 0;
        if (!*trim(ln)) continue;
        n = split(ln, fld, 8);
        if (strcmp(fld[0], "PART") && strcmp(fld[0], "MATERIAL")) continue;
        double v;
        if (n < 3 || !parse_num(fld[2], &v) || (!strcmp(fld[0], "MATERIAL") && v <= 0)) { fprintf(stderr, "damage_op: bad %s row\n", fld[0]); fclose(f); return -1; }
        if (!strcmp(fld[0], "PART")) {
            int i = find_part(fld[1]); if (i < 0 && npart < MAXPARTS) i = npart++;
            if (i >= 0) { snprintf(part[i].name, MAXNAME, "%s", fld[1]); part[i].max = v; }
        } else {
            int i = find_mat(fld[1]); if (i < 0 && nmat < MAXMATS) i = nmat++;
            if (i >= 0) { snprintf(mat[i].name, MAXNAME, "%s", fld[1]); mat[i].strength = v; }
        } }
    fclose(f); return 0; }
static int load_rows(const char *path) {
    char ln[LBUF]; FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr, "damage_op: cannot read %s\n", path); return -1; }
    ndmg = 0;
    while (fgets(ln, sizeof ln, f)) {
        char *h = strchr(ln, '#'), *fld[8]; int n;
        if (h) *h = 0;
        if (!*trim(ln)) continue;
        n = split(ln, fld, 8);
        if (strcmp(fld[0], "DAMAGE")) continue;
        double a;
        if (n < 5 || !parse_num(fld[4], &a) || a < 0) { fprintf(stderr, "damage_op: bad DAMAGE row (a negative amount is a repair, not a damage)\n"); fclose(f); return -1; }
        if (ndmg >= MAXDMG) continue;
        snprintf(dmg[ndmg].vehicle, MAXNAME, "%s", fld[1]);
        snprintf(dmg[ndmg].part, MAXNAME, "%s", fld[2]);
        snprintf(dmg[ndmg].material, MAXNAME, "%s", fld[3]);
        dmg[ndmg].amount = a; ndmg++;
    }
    fclose(f); return 0; }
static int cmd_health(const char *rules, const char *rows, const char *vehicle) {
    double hp[MAXPARTS];
    if (load_rules(rules) || load_rows(rows)) return 3;
    for (int i = 0; i < npart; i++) hp[i] = part[i].max;
    for (int i = 0; i < ndmg; i++) {
        if (strcmp(dmg[i].vehicle, vehicle)) continue;
        int p = find_part(dmg[i].part);
        if (p < 0) { fprintf(stderr, "damage_op: unknown part %s\n", dmg[i].part); return 3; }
        hp[p] -= dmg[i].amount; }
    int lost = 0;
    for (int i = 0; i < npart; i++) { if (hp[i] < 0) hp[i] = 0; if (hp[i] < part[i].max) lost = 1; }
    for (int i = 0; i < npart; i++) printf("HEALTH | %s | %s | %.15g | %.15g\n", vehicle, part[i].name, hp[i], part[i].max);
    int body = find_part("body");
    printf("STATUS | %s | %s\n", vehicle, body >= 0 && hp[body] == 0 ? "WRECK" : lost ? "damaged" : "ok");
    return 0; }
static int cmd_impact(const char *rules, const char *material, const char *speed_s, const char *ma_s, const char *mb_s) {
    double speed, ma, mb;
    if (!parse_num(speed_s, &speed) || !parse_num(ma_s, &ma) || !parse_num(mb_s, &mb)) return 2;
    if (speed < 0 || ma < 0 || mb < 0) return 2;
    if (load_rules(rules)) return 3;
    int mi = find_mat(material);
    if (mi < 0) { fprintf(stderr, "damage_op: unknown material %s\n", material); return 3; }
    double rm = mb == 0 ? ma : ma * mb / (ma + mb);
    double e = 0.5 * rm * speed * speed;
    long long lost = mat[mi].strength > 0 ? (long long)floor(e / mat[mi].strength) : 0;
    printf("IMPACT | %s | %lld | %lld\n", material, (long long)e, lost);
    return 0; }
static int usage(void) {
    fprintf(stderr, "usage: damage_op health <rules.pdl> <rows.pdl> <vehicle>\n"
                    "       damage_op impact <rules.pdl> <material> <speed> <mass_a> <mass_b>\n");
    return 2; }
int main(int argc, char **argv) {
    if (argc == 5 && !strcmp(argv[1], "health")) return cmd_health(argv[2], argv[3], argv[4]);
    if (argc == 7 && !strcmp(argv[1], "impact")) return cmd_impact(argv[2], argv[3], argv[4], argv[5], argv[6]);
    return usage(); }
