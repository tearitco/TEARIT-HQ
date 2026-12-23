/* planet_driver - the HUMAN controller of cdda-planet and df-planet (2026-12-21, owner: "fix controls"; the shape of civ_driver.c, one binary for both books, no rule inside).
 *   planet_driver <house> <book_dir> [--feed F] [--relay F] [--lock F] [--owner-pid N] [--once-key CODE]
 * Started by the editor's Play (GAME | driver row of <book>/game.pdl). DATA it reads: <book>/keys.pdl rows `BUTTON | label | verb` (a game-bar cell) and `KEYVERB | name | verb` (+ GAMEKEY name->code rows
 * of <book>/<book-name>-pchq/pieces/system/keybinds.pdl); a verb = the event page <book>/events/<verb>/event_pkg/pages/page_1/cmd_1.sh (the page runs the rule op and re-renders the projection).
 * It writes the game bar (gmbar_* cells, each act = `sh '<page>'`, so a click needs no key gate) and the status lines (from the op's `status`) into the feed, only when the bytes change, and turns each key
 * line `<code> <ms>` of the relay (appended by the engine while a rig: token is possessed) into the verb page. State = the book ledger only; this process keeps a byte cursor in memory.
 * Build: gcc -std=gnu11 -O2 -o ops/+x/planet_driver.+x ops/planet_driver.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <fcntl.h>
#include <ctype.h>
#include <limits.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#define P 4400
static volatile sig_atomic_t stop_; static void on_term(int s) { (void)s; stop_ = 1; }
static char house[P], book[P], bname[96];
static struct { char label[40], verb[32]; } BT[8]; static int nbt;
static struct { char name[24]; int code; } GK[32]; static int ngk;
static struct { char name[24], verb[32]; } KV[32]; static int nkv;
static int split(char *s, char **f, int max) { int n = 0; while (n < max) { while (*s == ' ') s++; f[n++] = s; char *b = strchr(s, '|'); if (!b) break; *b = 0; s = b + 1; } for (int i = 0; i < n; i++) { char *e = f[i] + strlen(f[i]); while (e > f[i] && isspace((unsigned char)e[-1])) *--e = 0; } return n; }
static int safe_word(const char *s) { if (!*s) return 0; for (; *s; s++) if (!(isalnum((unsigned char)*s) || *s == '_' || *s == '-')) return 0; return 1; }
static int load(void) {
    char p[P], l[400], *x[6]; FILE *f;
    snprintf(p, sizeof p, "%s/keys.pdl", book); f = fopen(p, "r"); if (!f) return 2;
    while (fgets(l, sizeof l, f)) { if (l[0] == '#') continue; int n = split(l, x, 6);
        if (n >= 3 && !strcmp(x[0], "BUTTON") && nbt < 8 && safe_word(x[2])) { snprintf(BT[nbt].label, 40, "%s", x[1]); snprintf(BT[nbt].verb, 32, "%s", x[2]); nbt++; }
        if (n >= 3 && !strcmp(x[0], "KEYVERB") && nkv < 32 && safe_word(x[2])) { snprintf(KV[nkv].name, 24, "%s", x[1]); snprintf(KV[nkv].verb, 32, "%s", x[2]); nkv++; } }
    fclose(f);
    snprintf(p, sizeof p, "%s/%s-pchq/pieces/system/keybinds.pdl", book, bname); f = fopen(p, "r"); if (!f) return 2;
    while (fgets(l, sizeof l, f)) { if (l[0] == '#') continue; char *h = strchr(l, '#'); if (h) *h = 0; int n = split(l, x, 4); if (n >= 3 && !strcmp(x[0], "GAMEKEY") && ngk < 32) { snprintf(GK[ngk].name, 24, "%s", x[1]); GK[ngk].code = atoi(x[2]); ngk++; } }
    fclose(f); return ngk && (nbt || nkv) ? 0 : 2; }
static void page_path(const char *verb, char *out, size_t n) { snprintf(out, n, "%s/events/%s/event_pkg/pages/page_1/cmd_1.sh", book, verb); }
static int run_verb(const char *verb) { char pg[P]; page_path(verb, pg, sizeof pg); if (access(pg, R_OK)) return 3; pid_t c = fork(); if (c < 0) return 99;
    if (c == 0) { alarm(30); int fd = open("/dev/null", O_RDWR); if (fd >= 0) { dup2(fd, 0); dup2(fd, 1); dup2(fd, 2); } execl("/bin/sh", "sh", pg, (char *)NULL); _exit(127); }
    int st = 0; waitpid(c, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : 99; }
static void status_text(char *out, size_t n) { char cmd[P + 100]; snprintf(cmd, sizeof cmd, "'%s/ops/+x/planet_poc_op.+x' '%s' %s status 2>&1", book, house, !strcmp(bname, "cdda-planet") ? "cdda" : "df"); out[0] = 0; FILE *p = popen(cmd, "r"); if (!p) return; size_t k = fread(out, 1, n - 1, p); out[k] = 0; pclose(p); }
static void put_if_changed(const char *path, const char *buf, size_t n) { static char cur[20000]; FILE *f = fopen(path, "r"); if (f) { size_t got = fread(cur, 1, sizeof cur, f); int more = fgetc(f) != EOF; fclose(f); if (!more && got == n && !memcmp(cur, buf, n)) return; }
    char t[P + 8]; snprintf(t, sizeof t, "%s.tmp", path); f = fopen(t, "w"); if (!f) return; fwrite(buf, 1, n, f); fclose(f); rename(t, path); }
static char note[200] = "";
/* PER-WINDOW HUD (owner 2026-12-23; cdda only, df gets its own sidebar controls): runs inside make_feed, which already sits behind the ledger-change gate, so there are no extra idle forks. `planet_poc_op <house> cdda hud` writes play/hud_stats.txt (a PROJECTION of the ledger), then `hud_op page` with PCHQ_PKG = this window's INSTANCE (the folder above state/interact_relay.txt) copies it into that instance. A relay that is not in an /instances/ folder (the shared package) is skipped: a shared write would leak into other windows. */
static const char *g_relay = NULL;
static void run_quiet(char *const av[]) { pid_t c = fork(); if (c < 0) return; if (c == 0) { alarm(20); int fd = open("/dev/null", O_RDWR); if (fd >= 0) { dup2(fd, 0); dup2(fd, 1); dup2(fd, 2); } execv(av[0], av); _exit(127); } int st = 0; waitpid(c, &st, 0); }
static void hud_window(void) {
    if (strcmp(bname, "cdda-planet") || !g_relay) return;
    const char *mark = strstr(g_relay, "/instances/"), *st = mark ? strstr(mark, "/state/interact_relay.txt") : NULL; if (!st) return;
    char inst[P]; size_t il = (size_t)(st - g_relay); if (il >= sizeof inst) return; memcpy(inst, g_relay, il); inst[il] = 0;
    char op[P + 60], hu[P + 60]; snprintf(op, sizeof op, "%s/ops/+x/planet_poc_op.+x", book); snprintf(hu, sizeof hu, "%s/&.widgits/_shared-lib/ops/+x/hud_op.+x", house);
    char *a1[] = { op, (char *)house, (char *)"cdda", (char *)"hud", NULL }; run_quiet(a1);
    setenv("PCHQ_PKG", inst, 1); char *a2[] = { hu, (char *)"page", (char *)house, (char *)"cdda-planet", (char *)"x", NULL }; run_quiet(a2); unsetenv("PCHQ_PKG");
}
static void make_feed(const char *feed) { char st[3000], fb[9000]; size_t n = 0; int nl = 0; hud_window(); status_text(st, sizeof st);
    n += (size_t)snprintf(fb + n, sizeof fb - n, "gm_on=1\ngm_pid=%ld\ngm_pop=\nchat_is_hai=\nchat_is_edit=\nchat_is_net=\nn_chat=0\ngm_chat_title=%s\n", (long)getpid(), bname);
    char body[5000]; size_t bl = 0; for (char *s = st; s && *s && nl < 12; ) { size_t k = strcspn(s, "\n"); if (k && !memchr(s, '\'', k) && !memchr(s, '"', k)) { bl += (size_t)snprintf(body + bl, sizeof body - bl, "gml_%d_text=%.*s\ngml_%d_cls=\n", nl, (int)(k > 140 ? 140 : k), s, nl); nl++; } s += k; if (*s) s++; }
    if (note[0]) { bl += (size_t)snprintf(body + bl, sizeof body - bl, "gml_%d_text=%s\ngml_%d_cls=\n", nl, note, nl); nl++; }
    n += (size_t)snprintf(fb + n, sizeof fb - n, "gm_nl=%d\n%s", nl, body);
    n += (size_t)snprintf(fb + n, sizeof fb - n, "gmbar_on=1\ngmbar_title=%s\ngmbar_n=%d\n", bname, nbt);
    for (int i = 0; i < nbt; i++) { char pg[P]; page_path(BT[i].verb, pg, sizeof pg); n += (size_t)snprintf(fb + n, sizeof fb - n, "gmbar_%d_label=%s\ngmbar_%d_act=sh '%s'\n", i, BT[i].label, i, pg); }
    put_if_changed(feed, fb, n); }
static long fsz(const char *p) { struct stat s; return stat(p, &s) ? -1 : (long)s.st_size; }
static int owner_gone(long pid) { return kill((pid_t)pid, 0) != 0; }
static int key_verb(int code, char *verb, size_t vn) { const char *gk = NULL; for (int i = 0; i < ngk; i++) if (GK[i].code == code) gk = GK[i].name; if (!gk) return 0; for (int i = 0; i < nkv; i++) if (!strcmp(KV[i].name, gk)) { snprintf(verb, vn, "%s", KV[i].verb); return 1; } return 0; }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: planet_driver <house> <book_dir> [--feed F] [--relay F] [--lock F] [--owner-pid N] [--once-key CODE]\n"); return 2; }
    const char *feed = NULL, *relay = NULL, *lockf = NULL; long owner = 0; int once = -1; snprintf(house, sizeof house, "%s", argv[1]); snprintf(book, sizeof book, "%s", argv[2]);
    for (int i = 3; i < argc; i++) { if (!strcmp(argv[i], "--feed") && i + 1 < argc) feed = argv[++i]; else if (!strcmp(argv[i], "--relay") && i + 1 < argc) relay = argv[++i]; else if (!strcmp(argv[i], "--lock") && i + 1 < argc) lockf = argv[++i]; else if (!strcmp(argv[i], "--owner-pid") && i + 1 < argc) owner = atol(argv[++i]); else if (!strcmp(argv[i], "--once-key") && i + 1 < argc) once = atoi(argv[++i]); else { fprintf(stderr, "unknown option %s\n", argv[i]); return 2; } }
    { const char *b = strrchr(book, '/'); snprintf(bname, sizeof bname, "%s", b ? b + 1 : book); }
    if (!owner) { const char *g = getenv("GAME_OWNER_PID"); if (g && *g) owner = atol(g); }
    if (load()) { fprintf(stderr, "planet_driver: bad keys.pdl or keybinds.pdl\n"); return 2; }
    if (once >= 0) { char v[32]; if (!key_verb(once, v, sizeof v)) { printf("no verb for key %d\n", once); return 3; } int rc = run_verb(v); printf("key %d -> %s rc=%d\n", once, v, rc); return rc; }
    if (lockf) { int lfd = open(lockf, O_CREAT | O_RDWR | O_CLOEXEC, 0644); if (lfd < 0 || flock(lfd, LOCK_EX | LOCK_NB)) return 0; }
    signal(SIGTERM, on_term); signal(SIGINT, on_term);
    char led[P]; snprintf(led, sizeof led, "%s/state/ledger.txt", book);
    g_relay = relay;
    long cur = relay ? fsz(relay) : 0; if (cur < 0) cur = 0; long seen = -2, last_feed = 0;
    while (!stop_ && !(owner > 0 && owner_gone(owner))) {
        if (relay) { FILE *f = fopen(relay, "r"); if (f) { if (fsz(relay) < cur) cur = 0; fseek(f, cur, SEEK_SET); char ln[200];
            while (fgets(ln, sizeof ln, f)) { if (!strchr(ln, '\n')) break; cur += (long)strlen(ln); int code = 0; if (sscanf(ln, "%d", &code) < 1) continue; char v[32]; if (key_verb(code, v, sizeof v)) { int rc = run_verb(v); snprintf(note, sizeof note, "key %d: %s %s", code, v, rc ? "refused" : "ok"); seen = -2; } }
            fclose(f); } }
        long ls = fsz(led); if (ls != seen || last_feed == 0) { seen = ls; last_feed = time(NULL); if (feed) make_feed(feed); }
        usleep(150000); }
    return 0; }
