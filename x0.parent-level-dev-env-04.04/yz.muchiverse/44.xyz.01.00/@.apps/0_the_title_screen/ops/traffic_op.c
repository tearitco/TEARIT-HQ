/* traffic_op (2026-12-14): DERIVED traffic on closed loops (a pure function of (row, time), nothing stored) and a collision check. DRAFTED by a free worker on the MAC (opencode subq-savant-1.4-free), read line by line; ONE change by claude: a hash comment is stripped ANYWHERE on a line like the other ops (the draft only ignored a line that STARTS with it, so a trailing comment would corrupt a row). Judged by case traffic_op (hand values; a catching car is found at 34000 ms). Not built: lights in the movement (see light_op), lanes, junctions. 
 *   traffic_op pos <file.pdl> <t_ms>
 *   traffic_op check <file.pdl> <t0_ms> <t1_ms> <step_ms> <min_gap>
 * FILE (" | " separated, '#' comments, blank lines skipped):
 *      LOOP | id | x,y points separated by single spaces (a CLOSED loop: the last point joins the first)
 *      CAR | id | loop | speed (cells per second) | start_offset (cells along the loop)
 *      Up to 16 loops of up to 16 points and 64 cars.
 * pos: for every CAR in file order s = start_offset + speed*t_ms/1000, taken modulo the loop length
 *      (floor modulo; the length is the sum of the segments including the closing one); the point is
 *      found by walking the segments. Print "CAR | <id> | <x> | <y> | <s>", every number by %.3f
 *      (s is the wrapped distance along the loop).
 * check: for t = t0, t0+step, ... while t <= t1: for every pair of cars on the SAME loop (pairs in
 *      file order i<j) the arc gap = min(d, L-d) with d = |s_i - s_j| (L = loop length). A gap below
 *      min_gap prints "COLLISION | <t> | <id_i> | <id_j> | <gap>" and exits 1 at once; if none,
 *      "OK | samples <count of t values> | min gap <smallest gap seen>" and exits 0.
 * Exit: 0 ok, 1 a collision was found (check only), 2 bad usage, 3 unreadable file or a CAR naming a missing loop.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/traffic_op.+x ops/traffic_op.c -lm
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define LBUF 4096
#define IDLEN 64
#define MAXLOOP 16
#define MAXPTS 16
#define MAXCAR 64
struct pt { double x, y; };
struct loop { char id[IDLEN]; struct pt p[MAXPTS]; double seg[MAXPTS]; int n; double len; };
struct car { char id[IDLEN]; char loopname[IDLEN]; int loop; double speed, off; };
static struct loop lps[MAXLOOP]; static int nloop;
static struct car cars[MAXCAR]; static int ncar;
static void strip_nl(char *s) { s[strcspn(s, "\r\n")] = 0; }
static int split(char *ln, char *fld[], int max) {   /* split on '|' and trim each field, so "a | b" and "a|b" read alike */
    int n = 0; char *p = ln;
    while (n < max) {
        char *bar = strchr(p, '|');
        if (bar) *bar = 0;
        char *b = p;
        while (*b == ' ' || *b == '\t') b++;
        char *e = b + strlen(b);
        while (e > b && (e[-1] == ' ' || e[-1] == '\t')) e--;
        *e = 0;
        fld[n++] = b;
        if (!bar) break;
        p = bar + 1; }
    return n; }
static int parse_double(const char *s, double *v) { char *e; if (!s || !*s) return 0; *v = strtod(s, &e); return e != s && !*e; }
static int parse_ll(const char *s, long long *v) { char *e; if (!s || !*s) return 0; *v = strtoll(s, &e, 10); return e != s && !*e; }
static int load_loop(char *fld[]) {
    struct loop *l;
    if (nloop >= MAXLOOP) return 0;   /* over the stated limit: the rest is ignored, like title_step ignores extra map rows */
    l = &lps[nloop];
    snprintf(l->id, sizeof l->id, "%s", fld[1]);
    l->n = 0; l->len = 0;
    for (char *q = fld[2]; *q; ) {
        double x, y; int k = 0;
        if (sscanf(q, "%lf,%lf%n", &x, &y, &k) != 2 || k <= 0) return -1;
        if (l->n < MAXPTS) { l->p[l->n].x = x; l->p[l->n].y = y; l->n++; }
        q += k;
        while (*q == ' ') q++; }
    if (l->n < 1) return -1;   /* a loop with no points has no geometry to drive on */
    for (int i = 0; i < l->n; i++) {   /* the closing segment (last point back to first) is part of the length */
        const struct pt *a = &l->p[i], *b = &l->p[(i + 1) % l->n];
        l->seg[i] = hypot(b->x - a->x, b->y - a->y);
        l->len += l->seg[i]; }
    nloop++;
    return 0; }
static int load_car(char *fld[]) {
    struct car *c;
    if (ncar >= MAXCAR) return 0;
    c = &cars[ncar];
    snprintf(c->id, sizeof c->id, "%s", fld[1]);
    snprintf(c->loopname, sizeof c->loopname, "%s", fld[2]);
    if (!parse_double(fld[3], &c->speed) || !parse_double(fld[4], &c->off)) return -1;
    c->loop = -1;
    ncar++;
    return 0; }
static int load_file(const char *fn) {
    char ln[LBUF]; FILE *f = fopen(fn, "r");
    if (!f) { fprintf(stderr, "traffic_op: cannot read %s\n", fn); return -1; }
    while (fgets(ln, sizeof ln, f)) {
        char *fld[5]; int nf;
        strip_nl(ln);
        { char *hc = strchr(ln, '#'); if (hc) *hc = 0; }   /* a comment may follow the fields */
        if (!ln[0] || ln[0] == '#') continue;
        nf = split(ln, fld, 5);
        if (nf >= 3 && !strcmp(fld[0], "LOOP")) { if (load_loop(fld)) { fclose(f); return -1; } }
        else if (nf >= 5 && !strcmp(fld[0], "CAR")) { if (load_car(fld)) { fclose(f); return -1; } } }
    fclose(f);
    for (int i = 0; i < ncar; i++) {   /* resolve names only after the whole file: a CAR may precede its LOOP */
        for (int j = 0; j < nloop; j++) if (!strcmp(cars[i].loopname, lps[j].id)) { cars[i].loop = j; break; }
        if (cars[i].loop < 0) { fprintf(stderr, "traffic_op: CAR %s names missing loop %s\n", cars[i].id, cars[i].loopname); return -1; } }
    return 0; }
static double wrap(double s, double len) {   /* floor modulo: a negative s still lands on the loop */
    if (len <= 0) return 0;
    s = fmod(s, len);
    return s < 0 ? s + len : s; }
static void point_at(const struct loop *l, double s, double *x, double *y) {
    for (int i = 0; i < l->n; i++) {
        if (s <= l->seg[i] || i == l->n - 1) {
            double t = l->seg[i] > 0 ? s / l->seg[i] : 0;
            const struct pt *a = &l->p[i], *b = &l->p[(i + 1) % l->n];
            *x = a->x + t * (b->x - a->x);
            *y = a->y + t * (b->y - a->y);
            return; }
        s -= l->seg[i]; } }
static double car_s(const struct car *c, long long t_ms) { return wrap(c->off + c->speed * (double)t_ms / 1000.0, lps[c->loop].len); }
static int cmd_pos(long long t) {
    for (int i = 0; i < ncar; i++) {
        double s = car_s(&cars[i], t), x, y;
        point_at(&lps[cars[i].loop], s, &x, &y);
        printf("CAR | %s | %.3f | %.3f | %.3f\n", cars[i].id, x, y, s); }
    return 0; }
static int cmd_check(long long t0, long long t1, long long step, double min_gap) {
    int samples = 0, have = 0; double mingap = 0;
    for (long long t = t0; t <= t1; t += step) {
        double s[MAXCAR];
        samples++;
        for (int i = 0; i < ncar; i++) s[i] = car_s(&cars[i], t);
        for (int i = 0; i < ncar; i++) for (int j = i + 1; j < ncar; j++) {
            double L, d, gap;
            if (cars[i].loop != cars[j].loop) continue;
            L = lps[cars[i].loop].len;
            d = fabs(s[i] - s[j]);
            gap = d < L - d ? d : L - d;
            if (!have || gap < mingap) { mingap = gap; have = 1; }
            if (gap < min_gap) {
                printf("COLLISION | %lld | %s | %s | %.3f\n", t, cars[i].id, cars[j].id, gap);
                return 1; } } }
    printf("OK | samples %d | min gap %.3f\n", samples, have ? mingap : 0.0);
    return 0; }
static int usage(void) { fprintf(stderr, "usage: traffic_op pos <file.pdl> <t_ms> | check <file.pdl> <t0_ms> <t1_ms> <step_ms> <min_gap>\n"); return 2; }
int main(int argc, char **argv) {
    if (argc >= 2 && !strcmp(argv[1], "pos")) {
        long long t;
        if (argc != 4 || !parse_ll(argv[3], &t)) return usage();
        if (load_file(argv[2])) return 3;
        return cmd_pos(t); }
    if (argc >= 2 && !strcmp(argv[1], "check")) {
        long long t0, t1, step; double mg;
        if (argc != 7 || !parse_ll(argv[3], &t0) || !parse_ll(argv[4], &t1) || !parse_ll(argv[5], &step) || !parse_double(argv[6], &mg) || step <= 0) return usage();
        if (load_file(argv[2])) return 3;
        return cmd_check(t0, t1, step, mg); }
    return usage(); }
