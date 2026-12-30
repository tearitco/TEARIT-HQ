/* dsr_sweep_op - press every desk action in every game state of tests/states.pdl and record it.
 * usage (run from the dsr folder): dsr_sweep_op <scratch dir> <state name|all> <out.pdl>
 * The game it presses is a copy in <scratch dir>; the owner's state/ is never touched. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <dirent.h>
#ifdef _WIN32            /* Windows only: folder calls and how a local program is named. Unix is unchanged below. */
#include <direct.h>
#include <io.h>
#include <fcntl.h>
#include <process.h>
#include <sys/stat.h>
#define MKDIR(p) _mkdir(p)
#define CHDIR(p) _chdir(p)
#define RUN_OP ".\\dsr_op.exe"
#define RUN_MGR ".\\dsr_manager.exe"
#else
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#define MKDIR(p) mkdir(p, 0755)
#define CHDIR(p) chdir(p)
#define RUN_OP "./dsr_op.+x"
#define RUN_MGR "./dsr_manager.+x"
#endif

static char *verbs[1200]; static int nverbs;

static char *slurp(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *s = malloc((size_t)n + 1); if (!s) exit(1);
    n = (long)fread(s, 1, (size_t)n, f); s[n] = 0; fclose(f); return s;
}
static void put(const char *path, const char *s) { FILE *f = fopen(path, "wb"); if (!f) return; fputs(s ? s : "", f); fclose(f); }
static void copy(const char *from, const char *to) {
    FILE *a = fopen(from, "rb"), *b; char buf[8192]; size_t k;
    if (!a) return;
    b = fopen(to, "wb"); if (b) { while ((k = fread(buf, 1, sizeof buf, a)) > 0) fwrite(buf, 1, k, b); fclose(b); }
    fclose(a);
}
static void add(const char *v) {
    for (int i = 0; i < nverbs; i++) if (!strcmp(verbs[i], v)) return;
    if (nverbs < 1200) verbs[nverbs++] = strdup(v);
}
/* every action='... dsr_op.+x' 'verb' in the desk page; a slot button stands for slots 1 and 50 */
static void page_verbs(const char *page) {
    const char *p = page, *key = "dsr_op.+x' '"; char v[80], w[96];
    while ((p = strstr(p, key))) {
        p += strlen(key); size_t n = strcspn(p, "'"); if (n >= sizeof v) continue;
        memcpy(v, p, n); v[n] = 0;
        char *d = strstr(v, "-${");
        if (v[0] == '$' || !strncmp(v, "pick-$", 6) || !strncmp(v, "tname$", 6)) continue;      /* filled in at run time: named in states.pdl EXTRA */
        if (d) { *d = 0; snprintf(w, sizeof w, "%s-1", v); add(w); snprintf(w, sizeof w, "%s-50", v); add(w); }
        else add(v);
    }
}
#ifdef _WIN32            /* Windows only: start the program itself, without a command window for each press (that took most of the time) */
static int start(const char *exe, const char *a, const char *b, const char *c, const char *out) {
    fflush(stdout); fflush(stderr);
    int o = _dup(1), e = _dup(2), f = _open(out, _O_CREAT | _O_TRUNC | _O_WRONLY | _O_BINARY, _S_IREAD | _S_IWRITE);
    if (f < 0) return 99;
    _dup2(f, 1); _dup2(f, 2); _close(f);
    char q[96]; if (strchr(a, ' ')) { snprintf(q, sizeof q, "\"%s\"", a); a = q; }      /* a name with a space is one word */
    int rc = (int)_spawnl(_P_WAIT, exe, exe, a, b, c, (char *)NULL);
    _dup2(o, 1); _dup2(e, 2); _close(o); _close(e); return rc;
}
#endif
static int op(const char *verb) {
#ifdef _WIN32
    return start(RUN_OP, verb, ".", NULL, "out.txt");
#else
    char cmd[256]; snprintf(cmd, sizeof cmd, RUN_OP " %s . > out.txt 2>&1", verb);
    int rc = system(cmd);
    return WIFEXITED(rc) ? WEXITSTATUS(rc) : 99;
#endif
}
static void draw(void) {      /* one pass of the desk's manager */
#ifdef _WIN32
    start(RUN_MGR, "x", ".", "once", "mgr.txt");
#else
    if (system(RUN_MGR " x . once > mgr.txt 2>&1")) {}
#endif
}
static void one_line(char *s) { for (; *s; s++) if (*s == '\n' || *s == '\r' || *s == '|') *s = ' '; }
/* what is wrong with the screen text, or NULL */
static const char *screen_fault(void) {
    static char why[200]; char *u = slurp("state/ui.txt"), *l, *next; why[0] = 0;
    if (!u || !*u) { free(u); return "no screen text"; }
    for (l = u; l && *l && !why[0]; l = next) {
        next = strchr(l, '\n'); if (next) *next++ = 0;
        l[strcspn(l, "\r")] = 0;
        if (!strncmp(l, "canvas_raw=", 11)) continue;
        int digits = 0, bad = strstr(l, "(null)") || strstr(l, "${") || strstr(l, "%s") || strstr(l, "%d") || strstr(l, "%lld") || strstr(l, "=nan") || strstr(l, " nan ") || strstr(l, "=-nan");
        for (char *p = l; *p; p++) {
            digits = isdigit((unsigned char)*p) ? digits + 1 : 0;
            if (digits >= 15) bad = 1;
            if (*p == '.' && p > l && isdigit((unsigned char)p[-1]) && p[1] == '-') bad = 1;
        }
        if (bad) snprintf(why, sizeof why, "junk on screen: %.150s", l);
    }
    {      /* a titled screen with no line and no button is an empty screen */
        char *v = slurp("state/ui.txt");
        if (v) { char *w = v; for (char *r = v; *r; r++) if (*r != '\r') *w++ = *r; *w = 0; }      /* Windows writes CR LF */
        if (v && !why[0] && (strstr(v, "\nnews_title=") && !strstr(v, "\nnews_title=\n") && !strstr(v, "\nnews_title=FINANCIAL")) && strstr(v, "\nn_news=0\n")) {
            int button = 0; for (char *p = v; (p = strstr(p, "\nshow_")); p++) { char *q = strchr(p, '='); if (q && q[1] == '1' && strncmp(p, "\nshow_sa", 8)) button = 1; }
            if (!button) snprintf(why, sizeof why, "empty screen");
        }
        free(v);
    }
    free(u); return why[0] ? why : NULL;
}
static const char *number_fault(const char *show) {
    static const char *const keys[] = {" cash=-", " debt=-", " held=-", " cocash=-", " shares=-", " price=-"};
    for (int i = 0; i < 6; i++) if (strstr(show, keys[i])) return keys[i] + 1;
    return NULL;
}

/* a button the reference menu has: is it inside our menu block? */
static void menu_check(const char *page, char *menus, FILE *out) {
    for (char *l = menus, *next; l && *l; l = next) {
        next = strchr(l, '\n'); if (next) *next++ = 0;
        char flag[32]; if (sscanf(l, "MENU | %31s", flag) != 1) continue;
        char *list = strchr(l + 7, '|'); if (!list) continue;
        char open[64]; snprintf(open, sizeof open, "count=\"${%s}\"", flag);
        for (char *t = strtok(list + 1, ";\r"); t; t = strtok(NULL, ";\r")) {
            while (*t == ' ') t++;
            char want[96]; snprintf(want, sizeof want, "label=\"%s", t); int found = 0;
            for (const char *b = page; (b = strstr(b, open)); b++) {
                const char *end = strstr(b, "</repeat>"), *hit = strstr(b, want);
                if (hit && end && hit < end) found = 1;
            }
            fprintf(out, "MENU | %s | %s | %s\n", flag, t, found ? "OK" : "MISSING");
        }
    }
}

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: dsr_sweep_op <scratch dir> <state|all> <out.pdl>   (run in the dsr folder)\n"); return 2; }
    char path[2048], to[2048];
    char *desk = slurp("dsr.xhtpm"), *popup = slurp("popup.xhtpm"), *page = desk && popup ? malloc(strlen(desk) + strlen(popup) + 1) : NULL, *states = slurp("tests/states.pdl"), *menus = slurp("tests/menus.pdl");
    if (!page || !states || !menus) { fprintf(stderr, "dsr_sweep_op: need dsr.xhtpm, popup.xhtpm, tests/states.pdl and tests/menus.pdl here\n"); return 1; }
    strcpy(page, desk); strcat(page, popup);      /* the desk and its second window */
    FILE *out = fopen(argv[3], "wb"); if (!out) { perror(argv[3]); return 1; }
    page_verbs(page);
    /* the copy */
    MKDIR(argv[1]); snprintf(to, sizeof to, "%s/state", argv[1]); MKDIR(to); snprintf(to, sizeof to, "%s/companies", argv[1]); MKDIR(to);
    static const char *const files[] = {"companies.pdl", "universe.pdl", "events.pdl", "help.pdl", "dsr.xhtpm", "ops/+x/dsr_op.exe", "ops/+x/dsr_manager.exe", "ops/+x/dsr_op.+x", "ops/+x/dsr_manager.+x"};
    for (int i = 0; i < 8; i++) { const char *base = strrchr(files[i], '/'); snprintf(to, sizeof to, "%s/%s", argv[1], base ? base + 1 : files[i]); copy(files[i], to); }
    DIR *d = opendir("companies"); struct dirent *e;
    while (d && (e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        snprintf(to, sizeof to, "%s/companies/%s", argv[1], e->d_name); MKDIR(to);
        snprintf(path, sizeof path, "companies/%s/state.txt", e->d_name); snprintf(to, sizeof to, "%s/companies/%s/state.txt", argv[1], e->d_name); copy(path, to);
    }
    if (d) closedir(d);
    snprintf(to, sizeof to, "%s/companies.orig", argv[1]); copy("companies.pdl", to);
    if (CHDIR(argv[1])) { perror(argv[1]); return 1; }
    for (char *l = states, *next; l && *l; l = next) {      /* EXTRA | verbs the page builds at run time */
        next = strchr(l, '\n'); if (next) *next++ = 0;
        if (strncmp(l, "EXTRA |", 7)) { if (next) next[-1] = '\n'; continue; }
        for (char *t = strtok(l + 7, " \r"); t; t = strtok(NULL, " \r")) add(t);
    }
    time_t now = time(NULL); char day[32]; strftime(day, sizeof day, "%Y-%m-%d %H:%M", localtime(&now));
    fprintf(out, "RUN | %s | state=%s | actions=%d\n", day, argv[2], nverbs);
    int total = 0, faults = 0;
    for (char *l = states, *next; l && *l; l = next) {
        next = strchr(l, '\n'); if (next) *next++ = 0;
        if (strncmp(l, "STATE |", 7)) continue;
        char name[32] = "", *steps = strchr(l + 7, '|'); if (!steps) continue;
        sscanf(l + 7, " %31s", name); steps++;
        if (strcmp(argv[2], "all") && strcmp(argv[2], name)) continue;
        char *cfg = slurp("companies.orig");      /* @KEY=VALUE adds a setting to the copy, e.g. @CASH */
        if (cfg) { FILE *cf = fopen("companies.pdl", "wb"); if (cf) { fputs(cfg, cf); fputs("\n", cf); for (char *q = steps; (q = strchr(q, '@')); q++) { char k[16]; long long val; if (sscanf(q + 1, "%15[A-Z]=%lld", k, &val) == 2) fprintf(cf, "%s | %lld\n", k, val); } fclose(cf); } free(cfg); }
        put("state/ledger.txt", "");
        for (char *p = steps; *p; ) {      /* a step is verb or verb*times */
            char v[80]; int n = 0, times = 1;
            while (*p == ' ' || *p == '\r') p++;
            if (!*p) break;
            while (*p && *p != ' ' && *p != '\r' && *p != '*' && n < 79) v[n++] = *p++;
            v[n] = 0; if (*p == '*') { times = atoi(p + 1); while (*p && *p != ' ') p++; }
            if (v[0] == '@') continue;
            while (times-- > 0) op(v);
        }
        char *base = slurp("state/ledger.txt"); if (!base) base = strdup("");
        { op("show"); char *s = slurp("out.txt"); if (s) { one_line(s); fprintf(out, "REACHED | %s | %.300s\n", name, s); free(s); } put("state/ledger.txt", base); }
        for (int i = 0; i < nverbs; i++) {
            put("state/ledger.txt", base); remove("state/ui.txt");
            int rc = op(verbs[i]);
            char *msg = slurp("out.txt"), *led = slurp("state/ledger.txt"); if (!msg) msg = strdup(""); if (!led) led = strdup("");
            char note[200]; const char *result = rc == 0 ? "OK" : rc == 3 ? "REFUSED" : "BAD";
            snprintf(note, sizeof note, "%.190s", rc == 0 && strlen(led) >= strlen(base) ? led + strlen(base) : msg);
            const char *fault = NULL;
            if (rc != 0 && rc != 3) fault = "crashed";
            else if (rc == 0 && !strcmp(led, base) && strcmp(verbs[i], "clock") && strcmp(verbs[i], "report-chart"))      /* Chart does nothing while you are the active entity */
                fault = "did nothing";
            if (!fault) { op("show"); char *s = slurp("out.txt"); const char *k = s ? number_fault(s) : NULL; if (k) { static char nb[32]; snprintf(nb, sizeof nb, "negative %s", k); fault = nb; } free(s); }
            if (!fault) { draw(); fault = screen_fault();
                char *u = slurp("state/ui.txt"); for (char *q = u; q && (q = strstr(q, "\nbt_")); q++) { char w[80]; if (sscanf(q, "\nbt_%*d_a=%79[^\r\n]", w) == 1) add(w); } free(u); }      /* the buttons a small window has just shown are pressed too */
            if (fault) { result = "BAD"; snprintf(note, sizeof note, "%s", fault); faults++; }
            one_line(note);
            fprintf(out, "TEST | %s | %s | %s | %s\n", name, verbs[i], result, note); fflush(out); total++;
            free(msg); free(led);
        }
        free(base);
    }
    if (!strcmp(argv[2], "all")) menu_check(page, menus, out);
    fprintf(out, "SUM | tests=%d | bad=%d\n", total, faults);
    fclose(out); printf("tests=%d bad=%d\n", total, faults);
    return faults ? 1 : 0;
}
