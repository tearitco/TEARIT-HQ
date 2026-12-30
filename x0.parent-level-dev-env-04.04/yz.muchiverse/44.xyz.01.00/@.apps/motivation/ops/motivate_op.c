/* motivate_op - decides what the duckling does next. No model, no tokens. It only DECIDES; what happens is in the event pages (events/<name>/).
 *   motivate_op <app_dir> <ledger> <tree file = org_op tree> <now epoch> step            print the events, one per line: EVENT|name|desk|team|orders file|argument
 *   motivate_op <app_dir> <ledger> <tree file> <now epoch> tick <house>                  step, then play each event's page (play_event.sh, facts in MOT_* variables)
 *   motivate_op <app_dir> <ledger> <tree file> <now epoch> stats                         each move's record and weight
 * THE CHORE IS THE PENALTY (JB 2026-12-29). step: a nudge gives RULE grace to take initiative. Desk busy by then = win, nothing more owed. Still idle = lose,
 * and the desk owes a chore. A chore stays owed until a "result" row says it ran (no shirking): it is named again after RULE gap, whenever the desk is idle.
 * At most one chore and one new nudge (nudge at most once per RULE gap, same desk not within RULE cooldown) per step. A move's weight is
 * (wins+1)/(wins+losses+2), derived from the ledger every time; the pick is random in
 * proportion to it. Data: rules.pdl moves.pdl teams.pdl chores.pdl in app_dir. Build: scripts/build.sh */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
#define N 128
typedef struct { char id[48], under[48], job[200]; int busy; } Desk;
typedef struct { char id[24], text[240]; int win, lose; } Move;
typedef struct { long at; char desk[48], move[24]; int open; } Nudge;
static Desk d[N]; static int nd; static Move m[32]; static int nm; static Nudge *q; static int nq, cq;
static char team[16][2][48], orders[16][256], skip[32][48], chore[32][48]; static int nt, ns, nc; static long chore_at[32];
typedef struct { char desk[48], name[48]; long at; } Owed; static Owed owed[N]; static int no_;      /* chores issued and not yet run */
static void owe(const char *who, const char *name, long at) { int i = 0; while (i < no_ && strcmp(owed[i].desk, who)) i++; if (i == no_) { if (no_ == N) return; no_++; } snprintf(owed[i].desk, 48, "%s", who); snprintf(owed[i].name, 48, "%s", name); owed[i].at = at; }
static void paid(const char *who) { for (int i = 0; i < no_; i++) if (!strcmp(owed[i].desk, who)) { owed[i] = owed[--no_]; return; } }
static long r_enabled = 1, r_chores = 1, r_gap = 600, r_cooldown = 7200, r_grace = 900; static char warning[200]; static long r_obey = 0;
static char first_[16][48]; static int nf; static struct { int wins; char title[48]; long gap; } rank_[8]; static int nr;
static char ev[N + 8][6][256]; static int nev;      /* this step's events: name, desk, team, orders file, argument */
static void event(const char *name, const char *who, const char *tm_, const char *file, const char *arg) { if (nev >= N + 8) return; const char *v[5] = { name, who, tm_, file, arg }; for (int i = 0; i < 5; i++) snprintf(ev[nev][i], 256, "%s", v[i]); nev++; }
static void trim(char *s) { char *p = s; while (*p == ' ') p++; memmove(s, p, strlen(p) + 1); size_t n = strlen(s); while (n && (s[n - 1] == ' ' || s[n - 1] == '\n' || s[n - 1] == '\r')) s[--n] = 0; }
static void conf(const char *p) {
    FILE *f = fopen(p, "r"); char l[500]; if (!f) return;
    while (fgets(l, sizeof l, f)) {
        char *c[4] = { "", "", "", "" }, *s = l; int n = 0; if (*l == '#') continue;
        while (n < 4 && s) { c[n++] = s; s = strchr(s, '|'); if (s) *s++ = 0; }
        for (int i = 0; i < n; i++) trim(c[i]);
        if (n >= 3 && !strcmp(c[0], "RULE")) { long v = atol(c[2]); if (!strcmp(c[1], "enabled")) r_enabled = v; else if (!strcmp(c[1], "chores")) r_chores = v; else if (!strcmp(c[1], "gap")) r_gap = v; else if (!strcmp(c[1], "cooldown")) r_cooldown = v; else if (!strcmp(c[1], "grace")) r_grace = v; else if (!strcmp(c[1], "obey_pause")) r_obey = v; }
        else if (n == 4 && !strcmp(c[0], "RANK") && nr < 8) { rank_[nr].wins = atoi(c[1]); snprintf(rank_[nr].title, 48, "%s", c[2]); rank_[nr].gap = atol(c[3]); nr++; }
        else if (n >= 2 && !strcmp(c[0], "FIRST") && nf < 16) snprintf(first_[nf++], 48, "%s", c[1]);
        else if (n >= 3 && !strcmp(c[0], "TEXT") && !strcmp(c[1], "warning")) snprintf(warning, sizeof warning, "%s", c[2]);
        else if (n == 4 && !strcmp(c[0], "MOVE") && nm < 32) { snprintf(m[nm].id, 24, "%s", c[1]); snprintf(m[nm].text, 240, "%s", c[3]); nm++; }
        else if (n >= 3 && !strcmp(c[0], "TEAM") && nt < 16) { snprintf(team[nt][0], 48, "%s", c[1]); snprintf(team[nt][1], 48, "%s", c[2]); snprintf(orders[nt], 256, "%s", c[3]); nt++; }
        else if (n >= 2 && !strcmp(c[0], "CHORE") && nc < 32) snprintf(chore[nc++], 48, "%s", c[1]);
        else if (n >= 2 && !strcmp(c[0], "SKIP") && ns < 32) snprintf(skip[ns++], 48, "%s", c[1]);
    }
    fclose(f);
}
static void tree(const char *p) {      /* NODE id under=X [machine=..] label=.. job=words style=.. busy=0|1 */
    FILE *f = fopen(p, "r"); char l[600]; if (!f) return;
    while (nd < N && fgets(l, sizeof l, f)) {
        Desk *k = &d[nd]; char *u = strstr(l, " under="), *j = strstr(l, " job="), *st = strstr(l, " style="), *b = strstr(l, " busy=");
        if (sscanf(l, "NODE %47s", k->id) != 1 || !u || !b) continue;
        sscanf(u, " under=%47s", k->under); k->busy = atoi(b + 6); k->job[0] = 0; if (j && st && st > j) snprintf(k->job, sizeof k->job, "%.*s", (int)(st - j - 5), j + 5); nd++;
    }
    fclose(f);
}
static Desk *desk(const char *id) { for (int i = 0; i < nd; i++) if (!strcmp(d[i].id, id)) return &d[i]; return NULL; }
static Move *move(const char *id) { for (int i = 0; i < nm; i++) if (!strcmp(m[i].id, id)) return &m[i]; return NULL; }
static void ledger(const char *p) {
    FILE *f = fopen(p, "r"); char l[200]; if (!f) return;
    while (fgets(l, sizeof l, f)) {
        long at; char kind[8], who[48], mv[24]; if (sscanf(l, "%ld|%7[^|]|%47[^|]|%23[^|\n]", &at, kind, who, mv) != 4) continue;
        if (!strcmp(kind, "nudge")) { if (nq == cq) { cq = cq ? cq * 2 : 256; q = realloc(q, (size_t)cq * sizeof *q); if (!q) exit(2); } q[nq].at = at; snprintf(q[nq].desk, 48, "%s", who); snprintf(q[nq].move, 24, "%s", mv); q[nq++].open = 1; continue; }
        if (!strcmp(kind, "chore")) { for (int i = 0; i < nc; i++) if (!strcmp(chore[i], mv)) chore_at[i] = at; owe(who, mv, at); continue; }
        if (!strcmp(kind, "result")) { paid(who); continue; }
        if (strcmp(kind, "win") && strcmp(kind, "lose")) continue;
        for (int i = nq - 1; i >= 0; i--) if (q[i].open && !strcmp(q[i].desk, who)) { q[i].open = 0; break; }
        Move *v = move(mv); if (v) { if (!strcmp(kind, "win")) v->win++; else v->lose++; }
    }
    fclose(f);
}
static int team_of(const Desk *k) {      /* up the chart until a head with an orders file */
    for (int hop = 0; k && hop < 12; hop++) { for (int t = 0; t < nt; t++) if (!strcmp(team[t][0], k->id)) return t; k = desk(k->under); }
    return -1;
}
static int wins(void) { int w = 0; for (int i = 0; i < nm; i++) w += m[i].win; return w; }
static int rank_now(void) { int r = -1, w = wins(); for (int i = 0; i < nr; i++) if (w >= rank_[i].wins && (r < 0 || rank_[i].wins >= rank_[r].wins)) r = i; return r; }
static int favoured(const Desk *k) { for (int hop = 0; k && hop < 12; hop++) { for (int f = 0; f < nf; f++) if (!strcmp(first_[f], k->id)) return 1; k = desk(k->under); } return 0; }
static void step(const char *path, long now) {
    FILE *out = fopen(path, "a"); if (!out) exit(2);
    int given = 0;      /* one chore per step: one heavy job at a time */
    for (int i = 0; i < nq; i++) {
        if (!q[i].open) continue;
        Desk *k = desk(q[i].desk); const char *res = k && k->busy ? "win" : now - q[i].at >= r_grace ? "lose" : NULL;
        if (!res) continue;
        fprintf(out, "%ld|%s|%s|%s\n", now, res, q[i].desk, q[i].move); event(res, q[i].desk, "-", "-", q[i].move);
        if (res[0] != 'l' || !k || !r_chores || !nc) continue;
        int pick = 0; for (int c = 1; c < nc; c++) if (chore_at[c] < chore_at[pick]) pick = c;
        fprintf(out, "%ld|chore|%s|%s\n", now, q[i].desk, chore[pick]); chore_at[pick] = now + i; owe(q[i].desk, chore[pick], now);
        if (!given) { event("chore", q[i].desk, "-", "-", chore[pick]); given = 1; }
    }
    for (int i = 0; i < no_ && !given && r_chores; i++) {      /* still owed from before: the penalty does not lapse */
        Desk *k = desk(owed[i].desk); if (!k || k->busy || now - owed[i].at < r_gap) continue;
        fprintf(out, "%ld|chore|%s|%s\n", now, owed[i].desk, owed[i].name); event("chore", owed[i].desk, "-", "-", owed[i].name); given = 1;
    }
    int rk = rank_now(); long gap = rk >= 0 && rank_[rk].gap > 0 ? rank_[rk].gap : r_gap;
    if (nq && now - q[nq - 1].at < gap) { fclose(out); return; }
    Desk *best = NULL; long best_at = 0;
    for (int i = 0; i < nd; i++) {
        Desk *k = &d[i]; if (k->busy || team_of(k) < 0) continue;
        int no = 0; for (int s = 0; s < ns; s++) if (!strcmp(skip[s], k->id)) no = 1;
        for (int o = 0; o < no_; o++) if (!strcmp(owed[o].desk, k->id)) no = 1;      /* pay first */
        long last = 0; for (int n = 0; n < nq; n++) if (!strcmp(q[n].desk, k->id)) last = q[n].at;
        if (no || (last && now - last < r_cooldown)) continue;
        if (!best || favoured(k) > favoured(best) || (favoured(k) == favoured(best) && last < best_at)) { best = k; best_at = last; }
    }
    if (best && nm) {
        double sum = 0, w[32]; for (int i = 0; i < nm; i++) sum += w[i] = (m[i].win + 1.0) / (m[i].win + m[i].lose + 2.0);
        srand((unsigned)now * 2654435761u); rand(); double r = (double)rand() / RAND_MAX * sum; int c = 0; while (c < nm - 1 && r > w[c]) r -= w[c++];
        char name[48], text[256]; snprintf(name, sizeof name, "%s", best->id); for (char *p = name; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
        const char *at = strstr(m[c].text, "{name}"); if (at) snprintf(text, sizeof text, "%.*s%s%s %s", (int)(at - m[c].text), m[c].text, name, at + 6, warning); else snprintf(text, sizeof text, "%s %s", m[c].text, warning);
        int t = team_of(best);
        fprintf(out, "%ld|nudge|%s|%s\n", now, best->id, m[c].id); event("nudge", best->id, team[t][1], orders[t], text);
    }
    fclose(out);
}
static void trim_ledger(const char *path) {      /* runtime files are capped: past 3000 rows keep the last 2000 */
    FILE *f = fopen(path, "r"); char l[200]; long n = 0, i = 0; if (!f) return;
    while (fgets(l, sizeof l, f)) n++;
    if (n <= 3000) { fclose(f); return; }
    char tmp[4200]; snprintf(tmp, sizeof tmp, "%s.tmp", path); FILE *o = fopen(tmp, "w"); rewind(f);
    while (o && fgets(l, sizeof l, f)) if (i++ >= n - 2000) fputs(l, o);
    fclose(f); if (o && fclose(o) == 0) rename(tmp, path);
}
static void play(const char *house, const char *app, const char *ledger_path) {      /* each event: its page, one at a time */
    static const char *const VAR[5] = { "MOT_EVENT", "MOT_DESK", "MOT_TEAM", "MOT_FILE", "MOT_ARG" };
    char runner[4200], pkg[4200]; snprintf(runner, sizeof runner, "%s/&.widgits/events-hq/ops/play_event.sh", house);
    for (int i = 0; i < nev; i++) {
        snprintf(pkg, sizeof pkg, "%s/events/%s", app, ev[i][0]); if (access(pkg, R_OK)) continue;      /* no page = that event does nothing */
        pid_t k = fork(); if (k == 0) { for (int v = 0; v < 5; v++) setenv(VAR[v], ev[i][v], 1); setenv("MOT_HOUSE", house, 1); if (!r_obey) setenv("BLUEPRINTZ_RELEASE", "1", 1);      /* RULE obey_pause 0: these pages run under the house pause */ setenv("MOT_LEDGER", ledger_path, 1); setenv("MUCHI_TARGET_ENT", house, 1); execlp("bash", "bash", runner, pkg, house, "ui", (char *)NULL); _exit(127); }
        if (k > 0) waitpid(k, NULL, 0);
    }
}
int main(int argc, char **argv) {
    if (argc < 6) return 2;
    const char *app = argv[1], *verb = argv[5]; long now = atol(argv[4]);
    static const char *const DATA[4] = { "rules.pdl", "moves.pdl", "teams.pdl", "chores.pdl" };
    for (int i = 0; i < 4; i++) { char p[4200]; snprintf(p, sizeof p, "%s/%s", app, DATA[i]); conf(p); }
    tree(argv[3]); ledger(argv[2]);
    if (!strcmp(verb, "stats")) { int rk = rank_now(); printf("RANK|%s|wins %d\n", rk >= 0 ? rank_[rk].title : "-", wins()); for (int i = 0; i < nm; i++) printf("MOVE|%s|win %d|lose %d|weight %.2f\n", m[i].id, m[i].win, m[i].lose, (m[i].win + 1.0) / (m[i].win + m[i].lose + 2.0)); return 0; }
    int tick = !strcmp(verb, "tick") && argc == 7;
    if (!tick && strcmp(verb, "step")) return 2;
    if (!r_enabled) return 0;
    if (tick && r_obey) { char p[4200], l[40] = ""; snprintf(p, sizeof p, "%s/#.desktop/blueprintz_debug.txt", argv[6]); FILE *f = fopen(p, "r"); if (f) { if (!fgets(l, sizeof l, f)) l[0] = 0; fclose(f); } if (!strncmp(l, "paused=1", 8)) return 0; }
    if (!nd) return 2;
    trim_ledger(argv[2]); step(argv[2], now);
    for (int i = 0; i < nev; i++) printf("EVENT|%s|%s|%s|%s|%s\n", ev[i][0], ev[i][1], ev[i][2], ev[i][3], ev[i][4]);
    fflush(stdout);
    if (tick) play(argv[6], app, argv[2]);
    return 0;
}
