/* pet_battle_op - two pets spar, the winner and loser train, and the keeper's report is written. Rules in pets/battle.pdl; care verbs stay in terumon_care_op.
 *   pet_battle_op <house> <data_dir> <battle.pdl> <now> step     at most one fight per RULE gap; writes <data>/battles.ledger "epoch|a|b|winner" and <data>/mime.say
 * Build: scripts/build.sh */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
static const char *H, *D; static char A[48], B[48], keeper[48], idea[32][200]; static int ni;
static long gap = 1800, lw = 10, drag = 5, luck = 30, tired = 80, wt = 2, lt = 1;
static void care(const char *pet, const char *verb, char *out, size_t cap) {
    char op[4200], pdl[4200], st[4200], led[4200]; int fd[2]; if (out) out[0] = 0;
    snprintf(op, sizeof op, "%s/@.apps/org-chart/ops/+x/terumon_care_op.+x", H); snprintf(pdl, sizeof pdl, "%s/@.apps/org-chart/pets/care.pdl", H);
    snprintf(st, sizeof st, "%s/@.apps/0_the_title_screen/terumon.pdl", H); snprintf(led, sizeof led, "%s/%s.ledger", D, pet);
    if (pipe(fd)) return;
    pid_t k = fork(); if (k == 0) { dup2(fd[1], 1); close(fd[0]); close(fd[1]); execl(op, op, pdl, st, led, verb, keeper, (char *)NULL); _exit(127); }
    close(fd[1]); size_t n = 0; char b[300]; ssize_t r; while ((r = read(fd[0], b, sizeof b)) > 0) if (out) { size_t t = (size_t)r; if (n + t >= cap) t = cap - 1 - n; memcpy(out + n, b, t); n += t; out[n] = 0; }
    close(fd[0]); if (k > 0) waitpid(k, NULL, 0);
}
static long num(const char *s, const char *key) { const char *p = strstr(s, key); return p ? atol(p + strlen(key)) : 0; }
static int conf(const char *path) {
    FILE *f = fopen(path, "r"); char l[300], k[32], v[200]; if (!f) return 0;
    while (fgets(l, sizeof l, f)) {
        if (sscanf(l, "PAIR | %47s | %47s | %47s", A, B, keeper) == 3) continue;
        if (sscanf(l, "RULE | %31s | %199s", k, v) == 2) { long n = atol(v); if (!strcmp(k, "gap")) gap = n; else if (!strcmp(k, "level_weight")) lw = n; else if (!strcmp(k, "care_drag")) drag = n > 0 ? n : 1; else if (!strcmp(k, "luck")) luck = n; else if (!strcmp(k, "tired")) tired = n; else if (!strcmp(k, "winner_train")) wt = n; else if (!strcmp(k, "loser_train")) lt = n; }
        else if (ni < 32 && sscanf(l, "IDEA | %199[^\n]", idea[ni]) == 1) ni++;
    }
    fclose(f); return A[0] && B[0];
}
int main(int argc, char **argv) {
    if (argc != 6 || strcmp(argv[5], "step")) return 2;
    H = argv[1]; D = argv[2]; long now = atol(argv[4]); if (!conf(argv[3])) return 2;
    char led[4200], l[300]; snprintf(led, sizeof led, "%s/battles.ledger", D);
    long last = 0, wins_a = 0, wins_b = 0, fights = 0; FILE *f = fopen(led, "r");
    while (f && fgets(l, sizeof l, f)) { long at; char x[48], y[48], w[48]; if (sscanf(l, "%ld|%47[^|]|%47[^|]|%47[^\n]", &at, x, y, w) != 4) continue; last = at; fights++; if (!strcmp(w, A)) wins_a++; else if (!strcmp(w, B)) wins_b++; }
    if (f) fclose(f);
    if (last && now - last < gap) return 0;
    const char *pet[2] = { A, B }; long power[2], level[2];
    srand((unsigned)now * 2654435761u); rand();
    for (int i = 0; i < 2; i++) {
        char s[300]; care(pet[i], "status", s, sizeof s); if (!s[0]) return 1;
        long hu = num(s, "hunger="), wa = num(s, "waste="); level[i] = num(s, "level=");
        if (hu > tired || wa > tired) { printf("RESTING|%s\n", pet[i]); return 0; }      /* the keeper's care loop looks after it first */
        power[i] = level[i] * lw + num(s, "xp=") / 10 - (hu + wa) / drag + (luck > 0 ? rand() % (luck + 1) : 0);
    }
    int w = power[0] >= power[1] ? 0 : 1;
    for (long i = 0; i < wt; i++) care(pet[w], "train", NULL, 0);
    for (long i = 0; i < lt; i++) care(pet[1 - w], "train", NULL, 0);
    f = fopen(led, "a"); if (!f) return 1; fprintf(f, "%ld|%s|%s|%s\n", now, A, B, pet[w]); fclose(f);
    if (w == 0) wins_a++; else wins_b++;
    char say[4200], an[48], bn[48]; snprintf(say, sizeof say, "%s/mime.say", D); snprintf(an, sizeof an, "%s", A); snprintf(bn, sizeof bn, "%s", B);
    for (char *p = an; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
    for (char *p = bn; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
    f = fopen(say, "w"); if (f) { fprintf(f, "Bonjour, it is Mila, miming out loud just for you. %s is level %ld with %ld wins, %s is level %ld with %ld wins. %s won the last round. Idea: %s.\n", an, level[0], wins_a, bn, level[1], wins_b, w ? bn : an, ni ? idea[fights % ni] : "none yet"); fclose(f); }
    printf("BATTLE|%s|%s|%s\n", A, B, pet[w]); return 0;
}
