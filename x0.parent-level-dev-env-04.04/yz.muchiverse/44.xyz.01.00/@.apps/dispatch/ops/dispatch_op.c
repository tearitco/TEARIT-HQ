/* dispatch_op (2026-12-29, JB: "build the dispatcher, free models only, iterate, scale, self heal, self suggest", "actually useful programs").
 * A queue of bounded jobs; free desks take the next one; oc_job_op runs it and its JUDGE decides. State is DERIVED from an append-only ledger.
 *   dispatch_op <house> <dir> tick            heal, then start as many jobs as the limits allow
 *   dispatch_op <house> <dir> status          one row per task
 *   dispatch_op <house> <dir> run <task>      (the runner; started by tick)
 *   dispatch_op <house> <dir> loop            tick every 60 s until <dir>/STOP exists
 *   dispatch_op <house> <dir> order <from> <to> "text"   |  accept-work <task>  |  reject-work <task>  |  news [n]
 *   dispatch_op <house> <dir> suggestions     tasks proposed and waiting;  accept <task> moves one into the queue
 * <dir>/rules.pdl : MAX | n     CAP | machine | n     DAY_CAP | n     TRIES | n     BENCH | fails-in-a-row
 *                   LOW | queued-count     SUGGEST | task-id (run when the queue is low; writes proposed rows)
 * <dir>/queue.pdl : TASK | id | desk | machine | recipe path | use (who uses the result; REQUIRED)
 * <dir>/proposed.pdl : same rows, never run until accepted. <dir>/ledger.txt : utc|START|id|pid  utc|OK|id|model  utc|FAIL|id|why  utc|REAP|id
 * Free models only: a recipe naming a model without "free" is refused. DATA = ORG_DATA (busy/<desk> markers), default the listener folder.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o @.apps/dispatch/ops/+x/dispatch_op.+x @.apps/dispatch/ops/dispatch_op.c */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define NT 3000
typedef struct { char id[48], desk[48], mach[24], recipe[300], use[300]; int tries, ok, run, rpid, rev; long started, ended; } Task;
static Task T[NT]; static int nt, max_run = 3, day_cap = 40, tries_max = 3, bench = 3, low = 1, ncap, today, again = 1800;
static struct { char m[24]; int n; } cap[16]; static char swarm[200] = " ", suggest_id[48], house[700], dir[900];
typedef struct { char m[120]; int streak; } Model; static Model M[64]; static int nm;

static int cut(char *l, char **f, int n) { int k = 0; l[strcspn(l, "\r\n")] = 0; for (char *c = l; k < n; ) { f[k++] = c; char *b = strchr(c, '|'); if (!b) break; *b = 0; c = b + 1; }
    for (int i = 0; i < k; i++) { while (*f[i] == ' ') f[i]++; char *e = f[i] + strlen(f[i]); while (e > f[i] && e[-1] == ' ') *--e = 0; } return k; }
static FILE *in_dir(const char *name, const char *mode) { char p[1024]; snprintf(p, sizeof p, "%s/%s", dir, name); return fopen(p, mode); }
static Task *find(const char *id) { for (int i = 0; i < nt; i++) if (!strcmp(T[i].id, id)) return &T[i]; return NULL; }
static Model *model(const char *m) { for (int i = 0; i < nm; i++) if (!strcmp(M[i].m, m)) return &M[i]; if (nm >= 64) return NULL; snprintf(M[nm].m, sizeof M[nm].m, "%s", m); return &M[nm++]; }
static void note(const char *fmt, ...) { FILE *f = in_dir("ledger.txt", "a"); if (!f) { perror("ledger"); exit(1); } va_list a; va_start(a, fmt); fprintf(f, "%ld|", (long)time(NULL)); vfprintf(f, fmt, a); fputc('\n', f); va_end(a); fclose(f); }
static int safe_id(const char *s) { if (!*s) return 0; for (; *s; s++) if (!strchr("abcdefghijklmnopqrstuvwxyz0123456789-_", *s)) return 0; return 1; }

static void load(void) {
    char l[1200], *f[8]; FILE *p = in_dir("rules.pdl", "r"); int k;
    while (p && fgets(l, sizeof l, p)) { if (*l == '#' || (k = cut(l, f, 4)) < 2) continue;
        if (!strcmp(f[0], "MAX")) max_run = atoi(f[1]); else if (!strcmp(f[0], "DAY_CAP")) day_cap = atoi(f[1]); else if (!strcmp(f[0], "TRIES")) tries_max = atoi(f[1]);
        else if (!strcmp(f[0], "BENCH")) bench = atoi(f[1]); else if (!strcmp(f[0], "AGAIN")) again = atoi(f[1]); else if (!strcmp(f[0], "SWARM")) snprintf(swarm + strlen(swarm), sizeof swarm - strlen(swarm), "%.40s ", f[1]); else if (!strcmp(f[0], "LOW")) low = atoi(f[1]); else if (!strcmp(f[0], "SUGGEST")) snprintf(suggest_id, sizeof suggest_id, "%.47s", f[1]);
        else if (!strcmp(f[0], "CAP") && k >= 3 && ncap < 16) { snprintf(cap[ncap].m, 24, "%.23s", f[1]); cap[ncap++].n = atoi(f[2]); } }
    if (p) fclose(p);
    p = in_dir("queue.pdl", "r");
    while (p && fgets(l, sizeof l, p)) { if (*l == '#' || cut(l, f, 7) < 6 || strcmp(f[0], "TASK") || !safe_id(f[1]) || !safe_id(f[2]) || nt >= NT || find(f[1])) continue;
        if (!f[5][0]) { fprintf(stderr, "refused %s: no use named\n", f[1]); continue; }
        Task *t = &T[nt++]; snprintf(t->id, 48, "%.47s", f[1]); snprintf(t->desk, 48, "%.47s", f[2]); snprintf(t->mach, 24, "%.23s", f[3]); snprintf(t->recipe, 300, "%.299s", f[4]); snprintf(t->use, 300, "%.299s", f[5]); }
    if (p) fclose(p);
    p = in_dir("ledger.txt", "r"); long day = (long)time(NULL) / 86400;
    while (p && fgets(l, sizeof l, p)) { if ((k = cut(l, f, 5)) < 3) continue; Task *t = find(f[2]); long at = atol(f[0]);
        if (!strcmp(f[1], "MODEL") && k >= 4) { Model *m = model(f[2]); if (m) m->streak = strcmp(f[3], "ok") ? m->streak + 1 : 0; continue; }
        if (!strcmp(f[1], "START")) { if (at / 86400 == day) today++; if (t) { t->run = 1; t->started = at; t->rpid = k >= 4 ? atoi(f[3]) : 0; } }
        else if (t && !strcmp(f[1], "PID") && k >= 4) t->rpid = atoi(f[3]);
        else if (t && !strcmp(f[1], "OK")) { t->ok = 1; t->run = 0; t->ended = at; }
        else if (t && (!strcmp(f[1], "FAIL") || !strcmp(f[1], "REAP"))) { t->tries++; t->run = 0; t->ended = at; }
        else if (t && !strcmp(f[1], "SKIP")) t->run = 0;
        else if (t && !strcmp(f[1], "ACCEPT")) t->rev = 1;
        else if (t && !strcmp(f[1], "REJECT")) { t->rev = -1; t->ok = 0; t->tries++; } }
    if (p) fclose(p);
    /* NEVER STOP (JB 2026-12-29): a task named loop-... comes round again AGAIN seconds after it ended, passed or given up */
    for (int i = 0; i < nt; i++) if (!strncmp(T[i].id, "loop-", 5) && !T[i].run && (T[i].ok || T[i].tries >= tries_max) && (long)time(NULL) - T[i].ended >= again) { T[i].ok = 0; T[i].tries = 0; }
}

/* the recipe's JOB row: models and timeout. 1 = found */
static int job_row(const char *recipe, char *models, size_t n, int *tmo, char *taskf, size_t tn) {
    char p[1100], l[2400]; snprintf(p, sizeof p, "%s/%s", house, recipe); FILE *f = fopen(p, "r"); int got = 0;
    while (f && fgets(l, sizeof l, f)) { char *g[7]; if (strncmp(l, "JOB ", 4) || cut(l, g, 7) < 6) continue;
        snprintf(models, n, "%s", g[2]); *tmo = atoi(g[3]); snprintf(taskf, tn, "%s", g[4]); got = 1; break; }
    if (f) fclose(f);
    return got;
}
static int all_free(const char *models) { char b[900], *s = NULL; snprintf(b, sizeof b, "%s", models); int n = 0; for (char *m = strtok_r(b, ",", &s); m; m = strtok_r(NULL, ",", &s), n++) if (!strstr(m, "free")) return 0; return n > 0; }
static int reachable(const char *mach) { if (!strcmp(mach, "local")) return 1; char p[1100], l[600], *f[4]; snprintf(p, sizeof p, "%s/machines.pdl", dir); FILE *m = fopen(p, "r"); int ok = 0, seen = 0;
    while (m && fgets(l, sizeof l, m)) { if (cut(l, f, 4) < 3 || strcmp(f[0], "MACHINE") || strcmp(f[1], mach)) continue; seen = 1; ok = !system(f[2]); break; }
    if (m) fclose(m);
    return seen && ok; }

static void marker(const char *desk) { const char *d = getenv("ORG_DATA"); char p[1100]; if (d) snprintf(p, sizeof p, "%s/busy", d); else snprintf(p, sizeof p, "%s/.local/share/house-listener/busy", getenv("HOME")); mkdir(p, 0755);
    size_t l = strlen(p); snprintf(p + l, sizeof p - l, "/%s", desk); FILE *f = fopen(p, "w"); if (f) fclose(f); }

/* one attempt: the recipe's copy gets the live models benched to the end and, on a retry, the judge's last words added to the task */
static int run(const char *id) {
    Task *t = find(id); if (!t) return 2; char models[900], taskf[300]; int tmo = 600;
    if (!job_row(t->recipe, models, sizeof models, &tmo, taskf, sizeof taskf) || !all_free(models)) { note("FAIL|%s|recipe missing or names a model that is not free", id); return 1; }
    char sd[1100], p[1300], l[2400], rel[400]; snprintf(sd, sizeof sd, "%s/state", dir); mkdir(sd, 0755);
    char order[900] = "", later[900] = "", b[900], *s = NULL; snprintf(b, sizeof b, "%s", models);
    for (char *m = strtok_r(b, ",", &s); m; m = strtok_r(NULL, ",", &s)) { Model *x = model(m); char *to = x && x->streak >= bench ? later : order; snprintf(to + strlen(to), 900 - strlen(to), "%s%s", to[0] ? "," : "", m); }
    if (later[0]) snprintf(order + strlen(order), sizeof order - strlen(order), "%s%s", order[0] ? "," : "", later);
    size_t hl = strlen(house); snprintf(rel, sizeof rel, "%s", !strncmp(sd, house, hl) && sd[hl] == '/' ? sd + hl + 1 : "");
    if (!rel[0]) { note("FAIL|%s|the dispatch folder must be inside the house", id); return 1; }
    char tp[1300], fb[1300]; snprintf(tp, sizeof tp, "%s/%s.task.txt", sd, id); snprintf(fb, sizeof fb, "%s/%s.feedback.txt", sd, id);
    FILE *out = fopen(tp, "w"); snprintf(p, sizeof p, "%s/%s", house, taskf); FILE *in = fopen(p, "r"); if (!out || !in) { note("FAIL|%s|task file missing", id); if (out) fclose(out); if (in) fclose(in); return 1; }
    while (fgets(l, sizeof l, in)) fputs(l, out);
    fclose(in);
    if ((in = fopen(fb, "r"))) { fputs("\nAN EARLIER ATTEMPT WAS REJECTED BY THE CHECK. Its last words (fix this):\n", out); while (fgets(l, sizeof l, in)) fputs(l, out); fclose(in); }
    fclose(out);
    char rp[1300]; snprintf(rp, sizeof rp, "%s/%s.job.pdl", sd, id); out = fopen(rp, "w"); snprintf(p, sizeof p, "%s/%s", house, t->recipe); in = fopen(p, "r"); if (!out || !in) return 1;
    while (fgets(l, sizeof l, in)) { if (!strncmp(l, "JOB ", 4)) fprintf(out, "JOB | %s | %s | %d | %s/%s.task.txt | ", id, order, tmo, rel, id); else { fputs(l, out); continue; }
        char *g[7]; if (cut(l, g, 7) >= 6) fprintf(out, "%s\n", g[5]); }
    fclose(in); fclose(out);
    char op[900]; snprintf(op, sizeof op, "%s/&.widgits/_shared-lib/ops/+x/oc_job_op.+x", house); const char *alt = getenv("DISPATCH_RUNNER"); if (alt) snprintf(op, sizeof op, "%s", alt);
    char sl[16]; snprintf(sl, sizeof sl, "%d", max_run); setenv("OC_JOB_SLOTS", sl, 1);
    char logp[1300]; snprintf(logp, sizeof logp, "%s/%s.log", sd, id);
    pid_t c = fork(); if (c < 0) return 1;
    if (!c) { int fd = open(logp, O_WRONLY | O_CREAT | O_TRUNC, 0644); if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); } execl(op, op, rp, "run", house, (char *)NULL); _exit(127); }
    int st = 0; for (long i = 0; ; i++) { if (i % 30 == 0) marker(t->desk); pid_t w = waitpid(c, &st, WNOHANG); if (w == c) break; if (w < 0 && errno != EINTR) break; sleep(1); }
    int rc = WIFEXITED(st) ? WEXITSTATUS(st) : -1; char good[120] = "?", accepted[1300] = "", tail[8][200] = {{0}}; int nl = 0;
    if ((in = fopen(logp, "r"))) { while (fgets(l, sizeof l, in)) { char a[120], w[120];
            if (sscanf(l, "MODEL_FAILED %119s %119s", a, w) >= 1 && !strncmp(l, "MODEL_FAILED", 12)) note("MODEL|%s|fail", a);
            if (!strncmp(l, "ACCEPTED ", 9) && sscanf(l, "ACCEPTED %1199s model=%119s", accepted, good) == 2) note("MODEL|%s|ok", good);
            snprintf(tail[nl++ % 8], 200, "%s", l); }
        fclose(in); }
    if (rc == 0 && accepted[0]) { char keep[1100]; snprintf(keep, sizeof keep, "%s/done", dir); mkdir(keep, 0755); const char *base = strrchr(accepted, '/') ? strrchr(accepted, '/') + 1 : "out";
        if (!strncmp(id, "loop-", 5)) snprintf(p, sizeof p, "%s/%s.%ld.%s", keep, id, (long)time(NULL), base); else snprintf(p, sizeof p, "%s/%s.%s", keep, id, base);
        FILE *a = fopen(accepted, "r"), *z = fopen(p, "w"); size_t n; while (a && z && (n = fread(l, 1, sizeof l, a)) > 0) fwrite(l, 1, n, z);
        if (a) fclose(a);
        if (z) fclose(z);
        if (a && z) { unlink(fb); note("OK|%s|%s", id, good); return 0; }
        note("FAIL|%s|accepted output could not be kept", id); return 1; }
    if (rc == 3) { note("SKIP|%s|the runner was busy", id); return 0; }
    if ((out = fopen(fb, "w"))) { for (int i = nl > 8 ? nl - 8 : 0; i < nl; i++) fputs(tail[i % 8], out); fclose(out); }
    note("FAIL|%s|runner exit %d", id, rc); return 1;
}


/* ORDERS (2026-12-29, JB: "favors, kings commands, jobs ... all fake? fix it"): every command becomes a tracked task. A free-text order has no mechanical check, so the judge only
 * proves something was written: it shows DELIVERED until the one who ordered it accepts or rejects. <dir>/worker.pdl holds one WORKER row and MODELS | list | machine | timeout. */
static int private_words(const char *s) { static const char *const w[] = { "password", "passphrase", "wallet", "xyzfs", "recovery code", "api key", "secret" }; for (size_t i = 0; i < sizeof w / sizeof w[0]; i++) if (strcasestr(s, w[i])) return 1; return 0; }
static int order(const char *from, const char *to, const char *text) {
    if (!safe_id(from) || !safe_id(to) || !*text) return 2;
    if (private_words(text)) { note("REFUSED|order from %s to %s|it names something private; free services never get that", from, to); return 3; }
    char p[1300], l[2000], models[900] = "", mach[24] = "local", worker[1400] = ""; int tmo = 600; FILE *f = in_dir("worker.pdl", "r");
    while (f && fgets(l, sizeof l, f)) { if (!strncmp(l, "WORKER |", 8)) snprintf(worker, sizeof worker, "%s", l); else if (!strncmp(l, "MODELS |", 8)) { char *g[5]; if (cut(l, g, 5) >= 4) { snprintf(models, sizeof models, "%s", g[1]); snprintf(mach, sizeof mach, "%s", g[2]); tmo = atoi(g[3]); } } }
    if (f) fclose(f);
    if (!models[0]) { fprintf(stderr, "no MODELS row in worker.pdl\n"); return 2; }
    snprintf(p, sizeof p, "%s/orders", dir); mkdir(p, 0755);
    size_t hl = strlen(house); const char *rel = !strncmp(dir, house, hl) && dir[hl] == '/' ? dir + hl + 1 : NULL; if (!rel) return 2;
    static int seq; char id[48]; snprintf(id, sizeof id, "ord-%ld-%d-%d", (long)time(NULL), (int)getpid() % 1000, seq++);
    snprintf(p, sizeof p, "%s/orders/%s.task.txt", dir, id); if (!(f = fopen(p, "w"))) return 1;
    fprintf(f, "You are %s, working in a small software company. %s ordered you:\n\n%s\n\nDo as much of it as can be done with only this folder, and write the result to delivery.md.\nSay plainly, under a heading NOT DONE, everything you could not do or check. Never claim to have run, tested or seen anything you did not.\n", to, from, text); fclose(f);
    snprintf(p, sizeof p, "%s/orders/%s.job.pdl", dir, id); if (!(f = fopen(p, "w"))) return 1;
    fprintf(f, "JOB | %s | %s | %d | %s/orders/%s.task.txt | delivery.md\nJUDGE | test $(wc -c < delivery.md) -ge 120 && grep -q \"NOT DONE\" delivery.md\n%s", id, models, tmo, rel, id, worker); fclose(f);
    if (!(f = in_dir("queue.pdl", "a"))) return 1;
    fprintf(f, "TASK | %s | %s | %s | %s/orders/%s.job.pdl | %s reviews it\n", id, to, mach, rel, id, from); fclose(f);
    note("ORDER|%s|%s|%s", id, from, to); printf("%s\n", id); return 0;
}
/* CHANNEL | file | from | to | prefix a row must contain (may be empty). Only rows added after the first look are taken (a byte cursor), so old nagging is not replayed. */
static void intake(void) {
    char l[2400], p[1300], *f[6]; FILE *c = in_dir("channels.pdl", "r"); if (!c) return;
    while (fgets(l, sizeof l, c)) { if (*l == '#') continue; int k = cut(l, f, 6); if (k < 4 || strcmp(f[0], "CHANNEL") || !safe_id(f[2]) || !safe_id(f[3])) continue;
        const char *h = getenv("HOME"); if (!strncmp(f[1], "~/", 2) && h) snprintf(p, sizeof p, "%s/%s", h, f[1] + 2); else snprintf(p, sizeof p, "%s", f[1]);
        FILE *in = fopen(p, "r"); if (!in) continue;
        char cp[1300]; unsigned long sum = 5381; for (const char *q = p; *q; q++) sum = sum * 33 + (unsigned char)*q; snprintf(cp, sizeof cp, "%s/cursor.%lx", dir, sum);
        long at = -1; FILE *cu = fopen(cp, "r"); if (cu) { if (fscanf(cu, "%ld", &at) != 1) at = -1; fclose(cu); }
        fseek(in, 0, SEEK_END); long end = ftell(in); if (at > end) at = 0;
        if (at >= 0) { fseek(in, at, SEEK_SET); char r[2000]; while (fgets(r, sizeof r, in)) { if (!strchr(r, '\n')) break; at = ftell(in); r[strcspn(r, "\r\n")] = 0;
                if (k >= 5 && f[4][0] && !strstr(r, f[4])) continue;
                char *body = strchr(r, '|'); body = body ? body + 1 : r; for (char *q = body; *q; q++) if (*q == '|') *q = ' ';
                if (strlen(body) > 12) order(f[2], f[3], body); } }
        else at = end;
        fclose(in); if ((cu = fopen(cp, "w"))) { fprintf(cu, "%ld\n", at); fclose(cu); } }
    fclose(c);
}
/* NEWS: gossip that is true, one line per thing that really happened, newest last */
static void news(int want) {
    char l[1200], *f[6], out[40][200]; int n = 0; FILE *p = in_dir("ledger.txt", "r");
    while (p && fgets(l, sizeof l, p)) { int k = cut(l, f, 6); if (k < 3) continue; char *o = out[n % 40];
        if (!strcmp(f[1], "ORDER") && k >= 5) snprintf(o, 200, "%.30s ordered %.30s to work (%.40s)", f[3], f[4], f[2]);
        else if (!strcmp(f[1], "OK") || !strcmp(f[1], "FAIL") || !strcmp(f[1], "REAP") || !strcmp(f[1], "ACCEPT") || !strcmp(f[1], "REJECT")) { Task *t = find(f[2]);
            snprintf(o, 200, "%.30s: %s %.40s", t ? t->desk : "someone", !strcmp(f[1], "OK") ? "delivered" : !strcmp(f[1], "FAIL") ? "failed at" : !strcmp(f[1], "REAP") ? "vanished on" : !strcmp(f[1], "ACCEPT") ? "had accepted" : "had rejected", f[2]); }
        else continue;
        n++; }
    if (p) fclose(p);
    for (int i = n > want ? n - want : 0; i < n; i++) puts(out[i % 40]);
}
static void tick(const char *self) {
    long now = time(NULL); int running = 0, queued = 0;
    for (int i = 0; i < nt; i++) { Task *t = &T[i]; if (!t->run) continue;                    /* self heal: a runner that died without a word is reaped and the task goes back */
        if ((t->rpid > 0 && kill(t->rpid, 0) && errno == ESRCH && now - t->started > 20) || now - t->started > 7200) { note("REAP|%s", t->id); t->run = 0; t->tries++; } else running++; }
    for (int i = 0; i < nt && running < max_run && today < day_cap; i++) { Task *t = &T[i]; if (t->ok || t->run || t->tries >= tries_max || !strcmp(t->id, suggest_id)) continue;
        int desk_busy = 0, on_mach = 0, lim = max_run; for (int j = 0; j < nt; j++) if (T[j].run) { desk_busy |= !strcmp(T[j].desk, t->desk); on_mach += !strcmp(T[j].mach, t->mach); }
        for (int c = 0; c < ncap; c++) if (!strcmp(cap[c].m, t->mach)) lim = cap[c].n;
        char sw[52]; snprintf(sw, sizeof sw, " %s ", t->desk); if (strstr(swarm, sw)) desk_busy = 0;       /* a swarm desk fills the machine's slots */
        if (desk_busy || on_mach >= lim || !reachable(t->mach)) continue;                      /* an unreachable machine costs the task nothing */
        note("START|%s", t->id); t->run = 1; running++; today++;
        pid_t c = fork(); if (!c) { char sh[900]; snprintf(sh, sizeof sh, "%s/&.widgits/_shared-lib/kh_spawn.sh", house);
            if (getenv("DISPATCH_DIRECT")) execl(self, self, house, dir, "run", t->id, (char *)NULL);
            else execl("/bin/sh", "sh", sh, house, "0", "dispatch-job", "--", self, house, dir, "run", t->id, (char *)NULL);
            _exit(127); }
        if (c > 0 && getenv("DISPATCH_DIRECT")) { waitpid(c, NULL, 0); t->run = 0; running--; } }
    for (int i = 0; i < nt; i++) queued += !T[i].ok && !T[i].run && T[i].tries < tries_max && strcmp(T[i].id, suggest_id);
    Task *s = suggest_id[0] ? find(suggest_id) : NULL;                                         /* self suggest: only into proposed.pdl, never straight into the queue */
    if (s && queued < low && !s->run && today < day_cap) { FILE *p = in_dir("proposed.pdl", "r"); if (p) { fclose(p); return; }
        if (!reachable(s->mach)) return;
        note("START|%s", s->id); pid_t c = fork(); if (!c) { execl(self, self, house, dir, "run", s->id, (char *)NULL); _exit(127); }
        if (c > 0) waitpid(c, NULL, 0);
        char p1[1100], p2[1100]; snprintf(p1, sizeof p1, "%s/done", dir); FILE *a = NULL; snprintf(p2, sizeof p2, "%s/%s.proposed.pdl", p1, s->id); a = fopen(p2, "r");
        if (a) { FILE *z = in_dir("proposed.pdl", "w"); char l[1200]; while (z && fgets(l, sizeof l, a)) if (!strncmp(l, "TASK |", 6)) fputs(l, z); fclose(a); if (z) fclose(z); } }
}

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: dispatch_op <house> <dir> tick|status|run <task>|loop|suggestions|accept <task>\n"); return 2; }
    char rh[PATH_MAX], rd[PATH_MAX], self[PATH_MAX];
    if (!realpath(argv[1], rh) || !realpath(argv[2], rd) || !realpath(argv[0], self)) { perror("path"); return 2; }
    if (strlen(rh) >= sizeof house || strlen(rd) >= sizeof dir) { fprintf(stderr, "path too long\n"); return 2; }
    memcpy(house, rh, strlen(rh) + 1); memcpy(dir, rd, strlen(rd) + 1);
    const char *v = argv[3];
    if (!strcmp(v, "loop")) { for (;;) { char p[1100]; snprintf(p, sizeof p, "%s/STOP", dir); if (!access(p, F_OK)) return 0;
            pid_t c = fork(); if (!c) { execl(self, self, house, dir, "tick", (char *)NULL); _exit(127); } if (c > 0) waitpid(c, NULL, 0);
            while (waitpid(-1, NULL, WNOHANG) > 0) { } sleep(60); } }
    char lk[1100]; snprintf(lk, sizeof lk, "%s/.lock", dir); int fd = -1;
    if (!strcmp(v, "tick")) { fd = open(lk, O_CREAT | O_RDWR, 0600); if (fd < 0 || flock(fd, LOCK_EX | LOCK_NB)) return 3; fcntl(fd, F_SETFD, FD_CLOEXEC); }
    load();
    if (!strcmp(v, "tick")) { intake(); memset(T, 0, sizeof T); memset(M, 0, sizeof M); nt = ncap = nm = today = 0; load(); tick(self); return 0; }
    if (!strcmp(v, "order") && argc > 6) return order(argv[4], argv[5], argv[6]);
    if (!strcmp(v, "news")) { news(argc > 4 ? atoi(argv[4]) : 10); return 0; }
    if ((!strcmp(v, "accept-work") || !strcmp(v, "reject-work")) && argc > 4) { Task *t = find(argv[4]); if (!t || !t->ok) return 1; note("%s|%s", v[0] == 'a' ? "ACCEPT" : "REJECT", t->id); return 0; }
    if (!strcmp(v, "run") && argc > 4) { Task *t = find(argv[4]); if (t) note("PID|%s|%d", t->id, (int)getpid()); return run(argv[4]); }
    if (!strcmp(v, "status")) { for (int i = 0; i < nt; i++) printf("%s|%s|%s|%s|tries=%d|%s\n", T[i].id, T[i].desk, T[i].mach, T[i].rev > 0 ? "ACCEPTED" : T[i].ok ? (strncmp(T[i].id, "ord-", 4) ? "DONE" : "DELIVERED") : T[i].run ? "RUNNING" : T[i].tries >= tries_max ? "GAVE_UP" : "QUEUED", T[i].tries, T[i].use);
        printf("today=%d cap=%d\n", today, day_cap); return 0; }
    if (!strcmp(v, "suggestions") || (!strcmp(v, "accept") && argc > 4)) { FILE *p = in_dir("proposed.pdl", "r"); char l[1200], rest[20000] = "", hit[1200] = "";
        while (p && fgets(l, sizeof l, p)) { char c[1200], *f[7]; snprintf(c, sizeof c, "%s", l); if (cut(c, f, 7) < 6 || strcmp(f[0], "TASK") || !f[5][0]) continue;
            if (!strcmp(v, "suggestions")) fputs(l, stdout); else if (!strcmp(f[1], argv[4])) snprintf(hit, sizeof hit, "%s", l); else snprintf(rest + strlen(rest), sizeof rest - strlen(rest), "%s", l); }
        if (p) fclose(p);
        if (!strcmp(v, "suggestions")) return 0;
        if (!hit[0]) return 1;
        FILE *q = in_dir("queue.pdl", "a"); if (!q) return 1; fputs(hit, q); fclose(q);
        if (rest[0]) { p = in_dir("proposed.pdl", "w"); if (p) { fputs(rest, p); fclose(p); } } else { char pp[1100]; snprintf(pp, sizeof pp, "%s/proposed.pdl", dir); unlink(pp); }
        return 0; }
    return 2;
}
