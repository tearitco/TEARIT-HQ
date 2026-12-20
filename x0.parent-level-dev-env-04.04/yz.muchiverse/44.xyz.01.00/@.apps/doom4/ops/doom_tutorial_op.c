/* doom_tutorial_op - lesson progress from the play ledger only.
 *   doom_tutorial_op start  <book> <ledger> [lesson]
 *   doom_tutorial_op stop   <book>
 *   doom_tutorial_op status <book> <ledger>
 *   doom_tutorial_op check  <book>
 *   doom_tutorial_op keys   <book>
 * start writes <book>/play/tutorial.txt (lesson and byte offset). status derives the step.
 * check refuses a goal that needs more than RULE goal_lines lines of RULE bar_width.
 * Exit 0 ok, 1 a line is too long, 2 usage or missing lesson. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#define MAXSTEP 16
typedef struct { char id[24], shortt[48], goal[120], kind[16]; int need; } Step;
static Step ST[MAXSTEP];
static int nst, bar_width = 20, goal_lines = 2;

static int split(char *l, char **x, int max) {
    int n = 0;
    while (n < max) {
        x[n++] = l;
        char *q = strchr(l, '|');
        if (!q) break;
        *q = 0;
        l = q + 1;
    }
    for (int i = 0; i < n; i++) {
        while (*x[i] == ' ' || *x[i] == '\t') x[i]++;
        char *e = x[i] + strlen(x[i]);
        while (e > x[i] && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0;
    }
    return n;
}

static int load(const char *book, const char *lesson) {
    char p[4096];
    snprintf(p, sizeof p, "%s/tutorial.pdl", book);
    FILE *f = fopen(p, "r");
    if (!f) return 2;
    char l[400], *x[8];
    int on = 0;
    nst = 0;
    while (fgets(l, sizeof l, f)) {
        if (l[0] == '#' || l[0] == '\n') continue;
        int n = split(l, x, 8);
        if (n >= 3 && !strcmp(x[0], "RULE") && !strcmp(x[1], "bar_width")) bar_width = atoi(x[2]);
        else if (n >= 3 && !strcmp(x[0], "RULE") && !strcmp(x[1], "goal_lines")) goal_lines = atoi(x[2]);
        else if (n >= 3 && !strcmp(x[0], "LESSON")) on = !strcmp(x[1], lesson);
        else if (on && n >= 6 && !strcmp(x[0], "STEP") && nst < MAXSTEP) {
            Step *s = &ST[nst++];
            snprintf(s->id, sizeof s->id, "%s", x[1]);
            snprintf(s->shortt, sizeof s->shortt, "%s", x[2]);
            snprintf(s->goal, sizeof s->goal, "%s", x[3]);
            snprintf(s->kind, sizeof s->kind, "%s", x[4]);
            s->need = atoi(x[5]);
            if (s->need < 1) s->need = 1;
        }
    }
    fclose(f);
    return nst ? 0 : 2;
}

static int hit(const Step *s, const char *line) {
    if (!strcmp(s->kind, "turn")) return strstr(line, "IN | turn") != NULL;
    if (!strcmp(s->kind, "move")) return strstr(line, "MOVE | player") != NULL;
    if (!strcmp(s->kind, "shot")) return strstr(line, "SHOT |") != NULL;
    if (!strcmp(s->kind, "key")) return strstr(line, "GOT | key | red") != NULL;
    if (!strcmp(s->kind, "door")) return strstr(line, "OPEN | red1") != NULL;
    if (!strcmp(s->kind, "lift")) return strstr(line, "OPEN | lift1") != NULL;
    if (!strcmp(s->kind, "found")) return strstr(line, "FOUND |") != NULL;
    if (!strcmp(s->kind, "boom")) return strstr(line, "BOOM |") != NULL;
    if (!strcmp(s->kind, "save")) return strstr(line, "SAVE | slot") != NULL;
    if (!strcmp(s->kind, "restart")) return strstr(line, "IN | restart") != NULL;
    return 0;
}

static int progress(const char *ledger, long off, int *have) {
    FILE *f = fopen(ledger, "r");
    int cur = 0;
    *have = 0;
    if (!f) return 0;
    char l[400];
    long pos = 0;
    while (cur < nst && fgets(l, sizeof l, f)) {
        long at = pos;
        pos += (long)strlen(l);
        if (at < off) continue;
        if (hit(&ST[cur], l) && ++*have >= ST[cur].need) { cur++; *have = 0; }
    }
    fclose(f);
    return cur;
}

static int wraps(const char *s, int width) {
    int lines = 1, col = 0, i;
    for (i = 0; s[i]; i++) {
        if (s[i] == ' ') {
            int w = 0;
            while (s[i + 1 + w] && s[i + 1 + w] != ' ') w++;
            if (col + 1 + w > width && col > 0) { lines++; col = 0; continue; }
        }
        col++;
        if (col > width) { lines++; col = 1; }
    }
    return lines;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: doom_tutorial_op start|stop|status|check|keys <book> [ledger] [lesson]\n"); return 2; }
    const char *verb = argv[1], *book = argv[2];
    if (!strcmp(verb, "keys")) {
        printf("start: book Doom, page E1M1 Hangar, In on, then Y\n");
        printf("Q or E: turn the view. A button-1 drag does the same look once the board renderer with drag-look is running. Teropoly and rmmc use that same drag.\n");
        printf("Arrows: up and down walk forward and back. Left and right strafe. The camera stays put.\n");
        printf("N: shoot. The bottom bar picks the gun, or Left or Right for a bare fist (2 damage, no ammo).\n");
        printf("space: door or switch\n");
        printf("When you die you stay on the map. A red YOU DIED line and a Reset button appear. Reset, or Z, starts E1M1 again. Do not reset the whole desktop.\n");
        printf("Z: restart. On the hangar, the annex, or the title desk after a death, Z starts E1M1 again.\n");
        return 0;
    }
    if (!strcmp(verb, "check")) {
        if (load(book, "lesson1")) return 2;
        int bad = 0;
        for (int i = 0; i < nst; i++) {
            char step[80];
            snprintf(step, sizeof step, "%d/%d %s", i + 1, nst, ST[i].shortt);
            if ((int)strlen(step) > bar_width || wraps(ST[i].goal, bar_width) > goal_lines) {
                printf("too long: %s\n", ST[i].id);
                bad = 1;
            }
        }
        if (!bad) printf("ok: %d steps fit\n", nst);
        return bad ? 1 : 0;
    }
    char pref[4096];
    snprintf(pref, sizeof pref, "%s/play/tutorial.txt", book);
    if (!strcmp(verb, "stop")) { unlink(pref); printf("stopped\n"); return 0; }
    if (!strcmp(verb, "start")) {
        if (argc < 4) return 2;
        const char *lesson = argc >= 5 ? argv[4] : "lesson1";
        if (load(book, lesson)) return 2;
        FILE *lf = fopen(argv[3], "r");
        long off = 0;
        if (lf) { fseek(lf, 0, SEEK_END); off = ftell(lf); fclose(lf); }
        char dir[4096];
        snprintf(dir, sizeof dir, "%s/play", book);
        mkdir(dir, 0755);
        FILE *o = fopen(pref, "w");
        if (!o) return 2;
        fprintf(o, "lesson=%s\noffset=%ld\n", lesson, off);
        fclose(o);
        printf("started %s\n", lesson);
        return 0;
    }
    if (!strcmp(verb, "status")) {
        if (argc < 4) return 2;
        FILE *pf = fopen(pref, "r");
        if (!pf) { printf("off\n"); return 0; }
        char lesson[64] = "lesson1";
        long off = 0;
        char l[200];
        while (fgets(l, sizeof l, pf)) {
            if (!strncmp(l, "lesson=", 7)) {
                size_t k = 0;
                const char *s = l + 7;
                while (s[k] && s[k] != '\n' && s[k] != '\r' && k + 1 < sizeof lesson) { lesson[k] = s[k]; k++; }
                lesson[k] = 0;
            }
            if (!strncmp(l, "offset=", 7)) off = atol(l + 7);
        }
        fclose(pf);
        lesson[strcspn(lesson, "\r\n")] = 0;
        if (load(book, lesson)) return 2;
        int have = 0, cur = progress(argv[3], off, &have);
        if (cur >= nst) printf("done=%d/%d lesson=%s\n", nst, nst, lesson);
        else printf("step=%d/%d id=%s short=%s have=%d need=%d goal=%s\n",
                    cur + 1, nst, ST[cur].id, ST[cur].shortt, have, ST[cur].need, ST[cur].goal);
        return 0;
    }
    return 2;
}
