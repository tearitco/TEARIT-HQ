/* avantasy_chain_op - the shared world on a SCRATCH chain with TEST keys. It writes no crypto and no rules of its own:
 * keys and signatures are the house sig_op, the chain and its checks are the house tear_chain_op, the game rules are avantasy_op.
 *   avantasy_chain_op <dir> new <salt>                              a new signed chain (<dir>/chain.txt); refuses if one is there
 *   avantasy_chain_op <dir> join <name>                             a test key in <dir>/keys and a KEY row binding the name to it
 *   avantasy_chain_op <dir> move <name> <world.pdl> <command...>    check the chain, try the command, and if the rules accept it, sign it and mine it
 *   avantasy_chain_op <dir> ledger                                  check the chain and print the moves as "@name command"
 * SIG_PASSPHRASE (test only) comes from the environment. SIG_OP, TEAR_CHAIN_OP and AVANTASY_OP name the three programs (default: beside this one).
 * Exit 0 done, 2 usage, 3 the move is refused (nothing written), 4 the chain does not verify. NEVER a real wallet and never the live chain: this writes only under <dir>. POSIX only. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
static char SIG[4096], CHAIN[4096], GAME[4096];
static void tool(char *out, const char *env, const char *self, const char *name) {
    const char *e = getenv(env); if (e && *e) { snprintf(out, 4096, "%s", e); return; }
    const char *s = strrchr(self, '/'); snprintf(out, 4096, "%.*s%s", s ? (int)(s - self + 1) : 0, self, name); }
/* run a program; its standard output goes to `out` when given, else to ours */
static int run(char **av, char *out, size_t cap) {
    int fd[2] = {-1, -1}; if (out && pipe(fd)) return 127; fflush(stdout);
    pid_t p = fork(); if (p < 0) return 127;
    if (!p) { if (out) { dup2(fd[1], 1); close(fd[0]); close(fd[1]); } execv(av[0], av); _exit(127); }
    if (out) { close(fd[1]); size_t n = 0; ssize_t r; while (n + 1 < cap && (r = read(fd[0], out + n, cap - 1 - n)) > 0) n += (size_t)r; out[n] = 0; while (n && out[n-1] == '\n') out[--n] = 0; close(fd[0]); }
    int st = 0; waitpid(p, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : 127; }
static int name_ok(const char *s) { size_t l = strlen(s); if (!l || l > 16) return 0; for (; *s; s++) if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9'))) return 0; return 1; }
static int verified(const char *chain) { char out[512]; char *av[] = { CHAIN, "verify", (char *)chain, NULL };
    if (run(av, out, sizeof out)) { printf("CHAIN REFUSED %s\n", out); return 0; } return 1; }
/* block 0's hash is the chain's name; also the number of blocks, used as the next nonce */
static int head(const char *chain, char cid[72], long *blocks) {
    FILE *f = fopen(chain, "r"); if (!f) return 0; static char ln[65536]; long n = 0;
    while (fgets(ln, sizeof ln, f)) { if (strncmp(ln, "BLOCK|", 6)) continue; if (!n) { char *p = ln; for (int i = 0; i < 4 && p; i++) { p = strchr(p, '|'); if (p) p++; } if (p) snprintf(cid, 72, "%.64s", p); } n++; }
    fclose(f); *blocks = n; return n > 0; }
/* the moves of a verified chain, one "@name command" a line */
static int project(const char *chain, FILE *out) {
    FILE *f = fopen(chain, "r"); if (!f) return 0; static char ln[65536];
    while (fgets(ln, sizeof ln, f)) { if (strncmp(ln, "BLOCK|", 6)) continue; ln[strcspn(ln, "\n")] = 0;
        char *p = ln; for (int i = 0; i < 7 && p; i++) { p = strchr(p, '|'); if (p) p++; }
        for (char *row = p, *next; row && *row; row = next) { next = strchr(row, ';'); if (next) *next++ = 0;
            if (strncmp(row, "SIGNED|", 7)) continue;
            char *fld[10]; int k = 0; char *s = row; while (s && k < 10) { fld[k++] = s; s = strchr(s, '|'); if (s) *s++ = 0; }
            if (k == 9 && !strcmp(fld[4], "MSG") && !strcmp(fld[6], "avantasy")) fprintf(out, "@%s %s\n", fld[5], fld[7]); } }
    fclose(f); return 1; }
/* sign `verb|rest` as this key and mine it into the chain */
static int sign_and_mine(const char *dir, const char *chain, const char *name, const char *verb, const char *rest) {
    char key[4200], pub[200], sig[300], cid[72] = "", ctx[100], msg[2000], row[2600], ts[24]; long blocks;
    snprintf(key, sizeof key, "%s/keys/%s.key", dir, name);
    if (!head(chain, cid, &blocks)) return 4;
    char *pk[] = { SIG, "pubkey", key, NULL }; if (run(pk, pub, sizeof pub)) { printf("REFUSED no test key for %s\n", name); return 3; }
    snprintf(ctx, sizeof ctx, "chain:%s", cid); snprintf(msg, sizeof msg, "%s|%s|%s|%ld", verb, cid, rest, blocks);
    char *sg[] = { SIG, "sign", key, ctx, msg, NULL }; if (run(sg, sig, sizeof sig)) { puts("REFUSED could not sign"); return 3; }
    snprintf(row, sizeof row, "SIGNED|%s|%ld|%s|%s|%s", pub, blocks, sig, verb, rest); snprintf(ts, sizeof ts, "%ld", (long)time(NULL));
    char out[200]; char *mn[] = { CHAIN, "mine", (char *)chain, "game", ts, row, NULL };
    if (run(mn, out, sizeof out)) { puts("REFUSED the chain will not take that row"); return 3; }
    return 0; }
static long lines(const char *path, char *last, size_t cap) { FILE *f = fopen(path, "r"); if (!f) return 0; char ln[512]; long n = 0; while (fgets(ln, sizeof ln, f)) { n++; if (last) { ln[strcspn(ln, "\n")] = 0; snprintf(last, cap, "%s", ln); } } fclose(f); return n; }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: avantasy_chain_op <dir> new <salt> | join <name> | move <name> <world.pdl> <command...> | ledger\n"); return 2; }
    const char *dir = argv[1], *cmd = argv[2]; char chain[4200], lock[4200], keys[4200];
    tool(SIG, "SIG_OP", argv[0], "sig_op.+x"); tool(CHAIN, "TEAR_CHAIN_OP", argv[0], "tear_chain_op.+x"); tool(GAME, "AVANTASY_OP", argv[0], "avantasy_op.+x");
    mkdir(dir, 0700); snprintf(chain, sizeof chain, "%s/chain.txt", dir); snprintf(keys, sizeof keys, "%s/keys", dir); snprintf(lock, sizeof lock, "%s/.lock", dir);
    int lk = open(lock, O_CREAT | O_RDWR, 0600); if (lk < 0 || flock(lk, LOCK_EX)) { perror(lock); return 2; }   /* one writer at a time: two moves at once lose neither */
    fcntl(lk, F_SETFD, FD_CLOEXEC);
    if (!strcmp(cmd, "new") && argc == 4) {
        if (!access(chain, F_OK)) { puts("REFUSED a chain is already here"); return 3; }
        char row[100], ts[24], out[200]; snprintf(row, sizeof row, "SIGNING|1|%.40s", argv[3]); snprintf(ts, sizeof ts, "%ld", (long)time(NULL));
        char *mn[] = { CHAIN, "mine", chain, "game", ts, row, NULL }; if (run(mn, out, sizeof out)) { puts("REFUSED bad salt: 4 to 40 letters and digits"); return 3; }
        puts("NEW scratch chain"); return 0; }
    if (!verified(chain)) return 4;
    if (!strcmp(cmd, "join") && argc == 4) { const char *name = argv[3]; if (!name_ok(name)) { puts("REFUSED a name is 1 to 16 small letters or digits"); return 3; }
        const char *pw = getenv("SIG_PASSPHRASE"); if (!pw || !*pw) { puts("REFUSED set SIG_PASSPHRASE (a test passphrase)"); return 3; }
        char key[4300], pub[200], rest[400]; mkdir(keys, 0700); snprintf(key, sizeof key, "%s/%s.key", keys, name);
        char *kg[] = { SIG, "keygen", key, NULL }; if (run(kg, pub, sizeof pub)) { puts("REFUSED a key for that name is already here"); return 3; }
        snprintf(rest, sizeof rest, "%s|%s|%ld", name, pub, (long)time(NULL));
        int rc = sign_and_mine(dir, chain, name, "KEY", rest); if (rc) { remove(key); return rc; }
        printf("JOINED %s\n", name); return 0; }
    if (!strcmp(cmd, "ledger")) return project(chain, stdout) ? 0 : 2;
    if (!strcmp(cmd, "move") && argc >= 6) { const char *name = argv[3], *world = argv[4]; if (!name_ok(name)) { puts("REFUSED bad name"); return 3; }
        for (int i = 5; i < argc; i++) if (strpbrk(argv[i], "|;\n\r")) { puts("REFUSED a command holds no | or ;"); return 3; }
        char ledger[4200], last[512] = ""; snprintf(ledger, sizeof ledger, "%s/ledger.txt", dir);
        FILE *o = fopen(ledger, "w"); if (!o) { perror(ledger); return 2; } project(chain, o); fclose(o);
        long before = lines(ledger, NULL, 0);
        setenv("AVANTASY_PLAYER", name, 1);
        char *av[64] = { GAME, (char *)world, ledger }; int n = 3; for (int i = 5; i < argc && n < 62; i++) av[n++] = argv[i]; av[n] = NULL;
        int rc = run(av, NULL, 0); if (rc) return rc == 9 ? 0 : rc;
        if (lines(ledger, last, sizeof last) == before) return 0;   /* a look, not a move */
        char *sp = strchr(last, ' '); if (!sp) return 2;
        char rest[900]; snprintf(rest, sizeof rest, "%s|avantasy|%s|%ld", name, sp + 1, (long)time(NULL));
        rc = sign_and_mine(dir, chain, name, "MSG", rest); if (!rc) printf("SIGNED %s: %s\n", name, sp + 1); return rc; }
    fprintf(stderr, "avantasy_chain_op: unknown command\n"); return 2;
}
