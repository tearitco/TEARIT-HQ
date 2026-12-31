/* chain_watch_op - watches chain wallets and writes an alert row when a balance or the ledger history changes
 * (owner 2026-12-31: "watch them" - the public demo wallets house and jb).
 *
 * Read-only on the chain: it never writes data/ and never touches wallets/. It writes only its own
 * runtime files under <PRISC_PROJECT_ROOT>/net/ (gitignored):
 *   net/watch_state.txt        the last seen snapshot, one row per wallet: WALLET|<id>|<balance>|<rows>
 *                              a projection: delete it and the next run takes a new baseline (no alert)
 *   net/watch_alerts.txt       ALERT|<ts>|<wallet>|balance <old> -> <new>|rows <old> -> <new>, CAPPED:
 *                              when it passes 256 KiB the whole file is first appended to
 *                              net/watch_alerts_archive.txt (kept, never deleted), then the live file keeps the last 200 rows
 *   net/watch_last_line.txt    the ONE short line the voice side speaks (overwritten on each alert round)
 * Watch list: <root>/watch.pdl rows   WATCH | <wallet> | <note>
 *
 * Verbs:
 *   once                      one check round; prints one line per alert; exit 0 (1 = no watch list / bad root)
 *   loop <seconds> [<rounds>] check every <seconds>; rounds 0 or absent = forever (SIGTERM stops it). Sleeps
 *                             in nanosleep between rounds, so an idle loop costs no CPU. Start it through the
 *                             process funnel (kh_spawn / proc_reg), never a bare setsid &.
 *   list                      prints the watched wallets
 * Balance comes from ops/+x/chain_balance.+x (the one derivation); rows are counted from data/blockchain.txt and
 * data/pending_tx.txt: a TX / FAUCET / LOCK / PAYOUT / REFUND row counts once when the wallet is a party in fields 1..4.
 * Self-contained, no shared headers. Usage errors exit 2. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/types.h>

#define MAX_PATH 4096
#define PATH_BUF (MAX_PATH + 256)
#define MAX_WATCH 64
#define ALERT_CAP (256L * 1024L)
#define ALERT_KEEP_ROWS 200
#define MAX_ROW 4096

static char root[MAX_PATH] = ".";
static volatile sig_atomic_t g_stop = 0;
static void on_signal(int s) { (void)s; g_stop = 1; }

static int valid_id(const char *s) {
    if (!s || !s[0] || strlen(s) > 48) return 0;
    for (const char *p = s; *p; p++) if (!(isalnum((unsigned char)*p) || *p == '_' || *p == '-')) return 0;
    return 1;
}
static void trim(char *s) {
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    char *b = s;
    while (*b && isspace((unsigned char)*b)) b++;
    if (b != s) memmove(s, b, strlen(b) + 1);
}

/* watch.pdl: WATCH | <wallet> | <note>. Returns the number of wallets read (0..MAX_WATCH). */
static int read_watch(char wallets[][64]) {
    char path[PATH_BUF], line[MAX_ROW];
    snprintf(path, sizeof path, "%s/watch.pdl", root);
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    int n = 0;
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        char *a = strchr(line, '|'); if (!a) continue;
        char *b = strchr(a + 1, '|'); if (!b) continue;
        *a = 0; *b = 0;
        char sec[MAX_ROW], id[64];
        snprintf(sec, sizeof sec, "%s", line); trim(sec);
        snprintf(id, sizeof id, "%s", a + 1); trim(id);
        if (strcmp(sec, "WATCH") || !valid_id(id)) continue;
        if (n < MAX_WATCH) snprintf(wallets[n++], 64, "%s", id);
    }
    fclose(f);
    return n;
}

/* fork + exec, stdout into buf (trimmed). Returns the exit code or -1. */
static int capture(char *const av[], char *buf, size_t n) {
    int pfd[2];
    if (pipe(pfd)) return -1;
    pid_t c = fork();
    if (c < 0) { close(pfd[0]); close(pfd[1]); return -1; }
    if (c == 0) {
        close(pfd[0]);
        dup2(pfd[1], 1);
        int nul = open("/dev/null", O_WRONLY);
        if (nul >= 0) dup2(nul, 2);
        close(pfd[1]);
        execv(av[0], av);
        _exit(97);
    }
    close(pfd[1]);
    size_t got = 0; ssize_t k;
    while (got < n - 1 && (k = read(pfd[0], buf + got, n - 1 - got)) > 0) got += (size_t)k;
    buf[got] = 0;
    close(pfd[0]);
    int st = 0; waitpid(c, &st, 0);
    trim(buf);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

static long long wallet_balance(const char *w, int *ok) {
    char exe[PATH_BUF], out[64];
    snprintf(exe, sizeof exe, "%s/ops/+x/chain_balance.+x", root);
    char *av[] = { exe, (char *)w, NULL };
    int rc = capture(av, out, sizeof out);
    *ok = (rc == 0 && out[0]);
    return *ok ? atoll(out) : 0;
}

/* Rows where the wallet is a party. A row starts at a field boundary ('|' or the start of a ';' token). */
static int row_hits(const char *tok, const char *w) {
    static const char *K[] = { "TX|", "FAUCET|", "LOCK|", "PAYOUT|", "REFUND|" };
    int hits = 0;
    for (const char *p = tok; *p; p++) {
        if (p != tok && p[-1] != '|') continue;
        int k;
        for (k = 0; k < 5; k++) if (!strncmp(p, K[k], strlen(K[k]))) break;
        if (k == 5) continue;
        size_t L = strcspn(p, "\r\n");
        char row[MAX_ROW];
        if (L >= sizeof row) L = sizeof row - 1;
        memcpy(row, p, L); row[L] = 0;
        char *f[8]; int nf = 0; char *c = row;
        while (nf < 8) { f[nf++] = c; char *q = strchr(c, '|'); if (!q) break; *q = 0; c = q + 1; }
        for (int i = 1; i < nf && i <= 4; i++) if (!strcmp(f[i], w)) { hits++; break; }
    }
    return hits;
}

static long wallet_rows(const char *w) {
    const char *files[2] = { "data/blockchain.txt", "data/pending_tx.txt" };
    long total = 0;
    for (int i = 0; i < 2; i++) {
        char path[PATH_BUF];
        snprintf(path, sizeof path, "%s/%s", root, files[i]);
        FILE *f = fopen(path, "r");
        if (!f) continue;
        char *line = NULL; size_t cap = 0; ssize_t len;
        while ((len = getline(&line, &cap, f)) > 0) {
            char *save = NULL;
            for (char *tok = strtok_r(line, ";\n", &save); tok; tok = strtok_r(NULL, ";\n", &save))
                total += row_hits(tok, w);
        }
        free(line);
        fclose(f);
    }
    return total;
}

typedef struct { char id[64]; int have; long long bal; long rows; } snap_t;

static int read_state(snap_t *s, int max) {
    char path[PATH_BUF], line[MAX_ROW];
    snprintf(path, sizeof path, "%s/net/watch_state.txt", root);
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    int n = 0;
    while (fgets(line, sizeof line, f) && n < max) {
        char *p[4]; int k = 0; char *c = line;
        while (k < 4) { p[k++] = c; char *q = strchr(c, '|'); if (!q) break; *q = 0; c = q + 1; }
        if (k != 4 || strcmp(p[0], "WALLET")) continue;
        snprintf(s[n].id, sizeof s[n].id, "%s", p[1]);
        s[n].bal = atoll(p[2]);
        s[n].rows = atol(p[3]);
        s[n].have = 1;
        n++;
    }
    fclose(f);
    return n;
}

static int write_state(const snap_t *s, int n) {
    char path[PATH_BUF], tmp[PATH_BUF + 8];
    snprintf(path, sizeof path, "%s/net/watch_state.txt", root);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return 0;
    for (int i = 0; i < n; i++) fprintf(f, "WALLET|%s|%lld|%ld\n", s[i].id, s[i].bal, s[i].rows);
    fclose(f);
    return rename(tmp, path) == 0;
}

/* Appends one alert row; keeps the file capped with the archive rule (archive first, then shorten the live file). */
static void append_alert(const char *row) {
    char path[PATH_BUF], arch[PATH_BUF];
    snprintf(path, sizeof path, "%s/net/watch_alerts.txt", root);
    snprintf(arch, sizeof arch, "%s/net/watch_alerts_archive.txt", root);
    struct stat st;
    if (stat(path, &st) == 0 && st.st_size > ALERT_CAP) {
        /* keep first: the whole live file goes to the archive before anything is shortened */
        FILE *in = fopen(path, "r"), *out = fopen(arch, "a");
        if (in && out) {
            char buf[8192]; size_t k;
            while ((k = fread(buf, 1, sizeof buf, in)) > 0) fwrite(buf, 1, k, out);
        }
        if (in) fclose(in);
        if (out) fclose(out);
        /* then the live file keeps only its last ALERT_KEEP_ROWS rows */
        FILE *r = fopen(path, "r");
        char **ring = calloc(ALERT_KEEP_ROWS, sizeof *ring);
        int nr = 0;
        if (r && ring) {
            char *line = NULL; size_t cap = 0; ssize_t len;
            while ((len = getline(&line, &cap, r)) > 0) {
                free(ring[nr % ALERT_KEEP_ROWS]);
                ring[nr % ALERT_KEEP_ROWS] = strdup(line);
                nr++;
            }
            free(line);
        }
        if (r) fclose(r);
        char tmp[PATH_BUF + 8];
        snprintf(tmp, sizeof tmp, "%s.tmp", path);
        FILE *w = fopen(tmp, "w");
        if (w && ring) {
            int from = nr > ALERT_KEEP_ROWS ? nr - ALERT_KEEP_ROWS : 0;
            for (int i = from; i < nr; i++) if (ring[i % ALERT_KEEP_ROWS]) fputs(ring[i % ALERT_KEEP_ROWS], w);
            fclose(w);
            rename(tmp, path);
        } else if (w) fclose(w);
        if (ring) { for (int i = 0; i < ALERT_KEEP_ROWS; i++) free(ring[i]); free(ring); }
    }
    FILE *f = fopen(path, "a");
    if (f) { fprintf(f, "%s\n", row); fclose(f); }
}

static int cmd_once(void) {
    char wallets[MAX_WATCH][64];
    int nw = read_watch(wallets);
    if (nw < 0) { fprintf(stderr, "chain_watch_op: no watch.pdl in %s\n", root); return 1; }
    snap_t old[MAX_WATCH], now[MAX_WATCH];
    int no = read_state(old, MAX_WATCH);
    int nn = 0, alerts = 0;
    char last[512] = "";
    time_t ts = time(NULL);
    for (int i = 0; i < nw; i++) {
        int ok = 0;
        long long bal = wallet_balance(wallets[i], &ok);
        long rows = wallet_rows(wallets[i]);
        snprintf(now[nn].id, sizeof now[nn].id, "%s", wallets[i]);
        now[nn].bal = ok ? bal : -1;
        now[nn].rows = rows;
        now[nn].have = 1;
        nn++;
        snap_t *p = NULL;
        for (int j = 0; j < no; j++) if (!strcmp(old[j].id, wallets[i])) p = &old[j];
        if (!p) continue;                       /* first sighting: baseline, no alert */
        if (p->bal == now[nn - 1].bal && p->rows == rows) continue;
        char row[512];
        snprintf(row, sizeof row, "ALERT|%ld|%s|balance %lld -> %lld|rows %ld -> %ld",
                 (long)ts, wallets[i], p->bal, now[nn - 1].bal, p->rows, rows);
        append_alert(row);
        printf("%s\n", row);
        /* one voice line per ROUND: every changed wallet, not only the last one */
        size_t used = strlen(last);
        if (!used) snprintf(last, sizeof last, "Watch:");
        snprintf(last + strlen(last), sizeof last - strlen(last), " %s balance %lld to %lld;",
                 wallets[i], p->bal, now[nn - 1].bal);
        alerts++;
    }
    write_state(now, nn);
    if (alerts) {
        char path[PATH_BUF];
        snprintf(path, sizeof path, "%s/net/watch_last_line.txt", root);
        FILE *f = fopen(path, "w");
        if (f) { fprintf(f, "%s\n", last); fclose(f); }
    }
    return 0;
}

int main(int argc, char **argv) {
    const char *env = getenv("PRISC_PROJECT_ROOT");
    if (env && env[0]) snprintf(root, sizeof root, "%s", env);
    if (argc < 2) { fprintf(stderr, "usage: chain_watch_op once|loop <seconds> [<rounds>]|list\n"); return 2; }
    if (!strcmp(argv[1], "once")) return cmd_once();
    if (!strcmp(argv[1], "list")) {
        char w[MAX_WATCH][64];
        int n = read_watch(w);
        if (n < 0) return 1;
        for (int i = 0; i < n; i++) printf("%s\n", w[i]);
        return 0;
    }
    if (!strcmp(argv[1], "loop") && argc >= 3) {
        long secs = atol(argv[2]);
        long rounds = argc >= 4 ? atol(argv[3]) : 0;
        if (secs < 5 || secs > 86400 || rounds < 0) { fprintf(stderr, "chain_watch_op: loop seconds 5..86400\n"); return 2; }
        signal(SIGTERM, on_signal);
        signal(SIGINT, on_signal);
        for (long r = 0; (rounds == 0 || r < rounds) && !g_stop; r++) {
            cmd_once();
            if (rounds != 0 && r + 1 >= rounds) break;
            struct timespec ts = { secs, 0 };
            while (nanosleep(&ts, &ts) == -1 && errno == EINTR && !g_stop) {}
        }
        return 0;
    }
    fprintf(stderr, "chain_watch_op: unknown verb\n");
    return 2;
}
