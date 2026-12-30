/* film_check_op - the fact check of a film_op film, before rendering.
 *   film_check_op <film.pdl>
 * Checks: every ART sprite is the canonical pairing below and its pixels really have the named colour; every PET row number equals the
 * pet's status file and the count of its ledger rows (XP = 10 train + 25 pass + 60 reuse; level = XP/60 + 1); every number written in a
 * line of a pet's scene is one of that pet's numbers; battle tallies spoken in a battle scene match battles.ledger; the crown scene names
 * the pet with the highest XP - hunger - mess (tie: more passes). Exit 0 all good, 1 at least one FAIL, 2 cannot read.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 film_check_op.c -o film_check_op -lm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
/* JB's fact check 2026-12-30: portraits come ONLY from the office chart's pairing */
static const struct { const char *id, *sprite, *colour; } CANON[8] = {
    {"ignis","teru_01_red","red"},{"lux","teru_03_yellow","yellow"},{"glacine","teru_05_blue","blue"},{"wanderer","dog","brown"},
    {"void","teru_08_black","black"},{"nil","teru_09_white","white"},{"nebuli","teru_06_purple","purple"},{"dubu","teru_10_brown","brown"} };
typedef struct { char id[24], sprite[64], colour[16]; int v[8], has, level, xp, hunger, waste, passes; } Pet;   /* v: train feed clean pass fail reuse */
static Pet P[16]; static int np, fails, checks;
static char base[1024] = ".", inputs[1024];
static void check(int ok, const char *fmt, const char *a, const char *b) { checks++; if (!ok) { fails++; printf("FAIL | "); printf(fmt, a, b); printf("\n"); } }
static char *trim(char *s) { while (*s == ' ' || *s == '\t') s++; char *e = s + strlen(s); while (e > s && isspace((unsigned char)e[-1])) *--e = 0; return s; }
static int split(char *l, char **f, int max) { int n = 0; while (n < max) { f[n++] = l; char *b = strchr(l, '|'); if (!b) break; *b = 0; l = b + 1; } for (int i = 0; i < n; i++) f[i] = trim(f[i]); return n; }
static Pet *pet(const char *id) { for (int i = 0; i < np; i++) if (!strcmp(P[i].id, id)) return &P[i]; return NULL; }
static const char *colour_of(const char *sprite) {
    char p[1200], l[256]; snprintf(p, sizeof p, strstr(sprite, "teru_") ? "%s/sprites/%s/001/sprite.csv" : "%s/sprites/%s/sprite.csv", inputs, sprite);
    FILE *f = fopen(p, "r"); if (!f) return "no-file";
    int cnt[9] = {0}, total = 0;     /* red yellow blue tan black white purple brown green */
    static const char *N[9] = {"red","yellow","blue","tan","black","white","purple","brown","green"};
    while (fgets(l, sizeof l, f)) {
        int r, g, b, a; if (l[0] == '#' || sscanf(l, "%d,%d,%d,%d", &r, &g, &b, &a) != 4 || a < 128) continue;
        int mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b), d = mx - mn;
        double h = 0; if (d) { if (mx == r) h = fmod(60.0 * (g - b) / d + 360, 360); else if (mx == g) h = 60.0 * (b - r) / d + 120; else h = 60.0 * (r - g) / d + 240; }
        double s = mx ? (double)d / mx : 0; int k;
        if (mx < 45) continue;                 /* outlines and eyes */
        if (mx > 200 && s < 0.15) k = 5;
        else if (mx < 100 && s < 0.45) k = 4;
        else if (s < 0.2) continue;
        else if (h < 18 || h >= 340) k = 0;
        else if (h < 48) k = mx < 185 ? 7 : 3;
        else if (h < 70) k = 1;
        else if (h < 170) k = 8;
        else if (h < 250) k = 2;
        else k = 6;
        cnt[k]++; total++;
    }
    fclose(f); if (!total) return "empty";
    int best = 0; for (int i = 1; i < 9; i++) if (cnt[i] > cnt[best]) best = i;
    return N[best];
}
static void ledger(Pet *p) {
    static const char *V[6] = {"train","feed","clean","pass","fail","reuse"};
    char path[1200], l[256], *f[6]; snprintf(path, sizeof path, "%s/%s.ledger", inputs, p->id); FILE *fp = fopen(path, "r");
    check(fp != NULL, "%s has no ledger%s", p->id, ""); if (!fp) return;
    while (fgets(l, sizeof l, fp)) if (split(trim(l), f, 6) >= 3) for (int i = 0; i < 6; i++) if (!strcmp(f[2], V[i])) p->v[i]++;
    fclose(fp);
}
static int status(const char *id, const char *key) {
    char path[1200], l[512]; snprintf(path, sizeof path, "%s/%s.status", inputs, id); FILE *f = fopen(path, "r"); if (!f) return -1;
    if (!fgets(l, sizeof l, f)) l[0] = 0; fclose(f);
    for (char *w = strtok(l, " \n"); w; w = strtok(NULL, " \n")) if (!strncmp(w, key, strlen(key)) && w[strlen(key)] == '=') return atoi(w + strlen(key) + 1);
    return -1;
}
int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: film_check_op film.pdl\n"); return 2; }
    FILE *f = fopen(argv[1], "r"); if (!f) { fprintf(stderr, "film_check_op: cannot read %s\n", argv[1]); return 2; }
    snprintf(base, sizeof base, "%s", argv[1]); char *sl = strrchr(base, '/'); if (sl) *sl = 0; else strcpy(base, ".");
    char l[1024], *x[20], kind[16] = "", arg[64] = ""; int na = 0, nb = 0; char winner_named[1024] = "";
    while (fgets(l, sizeof l, f)) {
        char *s = trim(l); if (*s == '#' || !*s) continue; int n = split(s, x, 20);
        if (!strcmp(x[0], "INPUTS") && n > 1) {
            if (x[1][0] == '/') snprintf(inputs, sizeof inputs, "%s", x[1]); else snprintf(inputs, sizeof inputs, "%s/%s", base, x[1]);
            char bp[1200], b[256], *y[6]; snprintf(bp, sizeof bp, "%s/battles.ledger", inputs); FILE *bf = fopen(bp, "r"); check(bf != NULL, "no battles.ledger%s%s", "", "");
            while (bf && fgets(b, sizeof b, bf)) if (split(trim(b), y, 6) >= 4) { if (!strcmp(y[3], y[1])) na++; else nb++; }
            if (bf) fclose(bf);
        } else if (!strcmp(x[0], "ART") && n > 3 && np < 16) {
            Pet *p = &P[np++]; snprintf(p->id, 24, "%s", x[1]); snprintf(p->sprite, 64, "%s", x[2]); snprintf(p->colour, 16, "%s", x[3]);
            int c = -1; for (int i = 0; i < 8; i++) if (!strcmp(CANON[i].id, p->id)) c = i;
            check(c >= 0, "%s is not one of the eight pets%s", p->id, ""); if (c < 0) continue;
            check(!strcmp(CANON[c].sprite, p->sprite), "%s wears the wrong sprite %s", p->id, p->sprite);
            check(!strcmp(CANON[c].colour, p->colour), "%s is listed with the wrong colour %s", p->id, p->colour);
            check(!strcmp(colour_of(p->sprite), CANON[c].colour), "%s sprite pixels read as %s", p->id, colour_of(p->sprite));
        } else if (!strcmp(x[0], "PET") && n >= 13) {
            Pet *p = pet(x[1]); check(p != NULL, "%s has no ART row%s", x[1], ""); if (!p) continue;
            check(!strcmp(p->sprite, x[2]), "%s PET row uses sprite %s", p->id, x[2]);
            ledger(p); p->has = 1;
            int xp = 10 * p->v[0] + 25 * p->v[3] + 60 * p->v[5];
            p->level = atoi(x[3]); p->xp = atoi(x[4]); p->hunger = atoi(x[5]); p->waste = atoi(x[6]); p->passes = p->v[3];
            check(p->xp == xp, "%s XP %s is not the ledger sum", p->id, x[4]);
            check(p->xp == status(p->id, "xp"), "%s XP %s differs from its status file", p->id, x[4]);
            check(p->level == xp / 60 + 1 && p->level == status(p->id, "level"), "%s level %s is wrong", p->id, x[3]);
            check(p->hunger == status(p->id, "hunger"), "%s hunger %s is wrong", p->id, x[5]);
            check(p->waste == status(p->id, "waste"), "%s mess %s is wrong", p->id, x[6]);
            static const int col[5] = {0, 1, 2, 3, 5};
            for (int i = 0; i < 5; i++) check(atoi(x[8 + i]) == p->v[col[i]], "%s count %s does not match its ledger", p->id, x[8 + i]);
        } else if (!strcmp(x[0], "SCENE") && n > 3) { snprintf(kind, 16, "%s", x[2]); snprintf(arg, 64, "%s", n > 4 ? x[4] : ""); }
        else if (!strcmp(x[0], "SAY") && n > 2) {
            if (!strcmp(kind, "crown")) { size_t u = strlen(winner_named); snprintf(winner_named + u, sizeof winner_named - u, " %s", x[2]); }
            if (!strcmp(kind, "pet")) {
                Pet *p = pet(arg); if (!p || !p->has) { check(0, "%s spoken before its PET row%s", arg, ""); continue; }
                for (const char *c = x[2]; *c;) { if (!isdigit((unsigned char)*c)) { c++; continue; }
                    char *e; long v = strtol(c, &e, 10); char num[16]; snprintf(num, sizeof num, "%ld", v); c = e;
                    int known = v == p->level || v == p->xp || v == p->hunger || v == p->waste || v == 100; for (int i = 0; i < 6; i++) if (v == p->v[i] && v) known = 1;
                    check(known, "%s line says %s, which is none of its numbers", p->id, num); }
            }
            if (!strcmp(kind, "battle")) {
                const char *m = strstr(x[2], " to "); if (m) { const char *a = m; while (a > x[2] && isdigit((unsigned char)a[-1])) a--;
                    if (a != m && isdigit((unsigned char)m[4])) check(atoi(a) == na && atoi(m + 4) == nb, "duel tally in '%s' does not match battles.ledger%s", x[2], ""); }
            }
        }
    }
    fclose(f);
    int with = 0; Pet *best = NULL;
    for (int i = 0; i < np; i++) if (P[i].has) { with++; Pet *p = &P[i]; int sc = p->xp - p->hunger - p->waste, bs = best ? best->xp - best->hunger - best->waste : -1000000; if (!best || sc > bs || (sc == bs && p->passes > best->passes)) best = p; }
    check(np == 8 && with == 8, "a film of the eight pets needs 8 ART and 8 PET rows%s%s", "", "");
    if (best && *winner_named) { char low[1024], id[24]; snprintf(low, sizeof low, "%s", winner_named); for (char *c = low; *c; c++) *c = tolower((unsigned char)*c); snprintf(id, sizeof id, "%s", best->id);
        check(strstr(low, id) != NULL, "the crown scene does not name the computed winner %s%s", id, ""); }
    if (best) printf("winner by XP - hunger - mess: %s %d\n", best->id, best->xp - best->hunger - best->waste);
    printf("%s | checks %d | failed %d\n", fails ? "FAIL" : "PASS", checks, fails);
    return fails ? 1 : 0;
}
