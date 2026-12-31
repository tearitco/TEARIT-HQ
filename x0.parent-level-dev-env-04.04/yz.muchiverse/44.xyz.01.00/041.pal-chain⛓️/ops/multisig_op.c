/* multisig_op - m-of-n approval for protected chain transfers (owner 2026-12-31: "require multisig
 * for anything serious"). The ONE authority for the rule: chain_send (the send path) and chain_miner
 * (every pending TX / LOCK, whatever wrote it) both call `verify`.
 *
 * Config: <PRISC_PROJECT_ROOT>/multisig.pdl, rows
 *     PROTECT | <wallet> | threshold=<millicones> required=<M> signers=<w1,w2,...>
 * A TX or LOCK FROM a protected wallet whose amount is ABOVE threshold is HELD until at least
 * `required` DISTINCT listed signers have signed it. A wallet with no PROTECT row is free.
 * Fail closed: a PROTECT row with no signers, or required < 1 or required > signers, holds every
 * transfer above threshold. A missing threshold is 0 (everything is held).
 *
 * Signed message (Ed25519 via sig_op, context chain:<chain>, the same key a wallet has in wallet.txt pubkey=):
 *     MSIG|<chain>|<kind>|<from>|<to>|<amount>|<nonce>
 *   kind = TX (to = recipient) or LOCK (to = <escrow>/<agent>). nonce = digits, 1 to 18 chars.
 * Carried on the ledger line as one field  ms=<w1>:<sig1>,<w2>:<sig2>  (no spaces, no ';' or '|').
 * Any signature that does not verify REFUSES the transfer even when enough valid ones are present
 * (a forged approval is an attack, not a missing vote). A signer listed twice is refused too.
 * The nonce is one-use per chain: the callers (chain_send, chain_miner) refuse a replayed nonce.
 *
 * Verbs (PRISC_PROJECT_ROOT = the chain root; SIG_PASSPHRASE only for sign, never in argv):
 *   msg     <chain> <kind> <from> <to> <amount> <nonce>                  prints the signed message
 *   sign    <keyfile> <chain> <signer> <kind> <from> <to> <amount> <nonce>
 *                                                                        prints <signer>:<sig>
 *   verify  <chain> <kind> <from> <to> <amount> <nonce> [<ms>]           see exit codes
 *   rule    <wallet>                                                     prints threshold, required, signers
 * Exit (verify): 0 = free or approved (prints "free" or "approved k of M"); 2 = HELD, not enough valid
 * signatures and nothing forged (prints "held k of M"); 1 = refused (forged or duplicate signature,
 * unknown signer, bad nonce, bad rule, bad input). rule: 0 printed, 1 not protected.
 * Usage errors: 2 for sign/msg/rule input problems, 1 otherwise. Self-contained, no shared headers.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <sys/wait.h>
#include <sys/types.h>

#define MAX_LINE 4096
#define MAX_PATH 4096
#define PATH_BUF (MAX_PATH + 256)
#define MAX_SIGNERS 16
#define SIG_MSG_MAX 640

static char project_root[MAX_PATH] = ".";

static void resolve_root(void) {
    const char *env = getenv("PRISC_PROJECT_ROOT");
    if (env && env[0]) snprintf(project_root, sizeof project_root, "%s", env);
}

static int valid_id(const char *s) {          /* wallet ids and chain ids: letters, digits, _ and - */
    if (!s || !s[0] || strlen(s) > 48) return 0;
    for (const char *p = s; *p; p++) if (!(isalnum((unsigned char)*p) || *p == '_' || *p == '-')) return 0;
    return 1;
}
static int valid_nonce(const char *s) {
    if (!s || !s[0] || strlen(s) > 18) return 0;
    for (const char *p = s; *p; p++) if (!isdigit((unsigned char)*p)) return 0;
    return 1;
}
static int valid_to(const char *s) {          /* a recipient id, or <escrow>/<agent> for LOCK */
    if (!s || !s[0] || strlen(s) > 120) return 0;
    for (const char *p = s; *p; p++) if (!(isalnum((unsigned char)*p) || *p == '_' || *p == '-' || *p == '/')) return 0;
    return 1;
}
static int valid_amount(const char *s) {
    if (!s || !s[0] || strlen(s) > 18) return 0;
    for (const char *p = s; *p; p++) if (!isdigit((unsigned char)*p)) return 0;
    return atoll(s) > 0;
}
static int valid_kind(const char *k) { return k && (!strcmp(k, "TX") || !strcmp(k, "LOCK")); }

/* fork + exec with a watchdog (house rule: no popen). Returns the exit code, or -1 on error/timeout. */
static int run_watched(char *const argv[], int timeout_s) {
    pid_t c = fork();
    if (c < 0) return -1;
    if (c == 0) {
        int nul = open("/dev/null", O_WRONLY);
        if (nul >= 0) { dup2(nul, 1); dup2(nul, 2); }
        execv(argv[0], argv);
        _exit(97);
    }
    time_t t0 = time(NULL);
    int st;
    for (;;) {
        pid_t r = waitpid(c, &st, WNOHANG);
        if (r == c) return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
        if (time(NULL) - t0 > timeout_s) { kill(c, SIGKILL); waitpid(c, &st, 0); return -1; }
        usleep(20000);
    }
}

/* 1 = valid, 0 = does not verify, -1 = could not run sig_op */
static int sig_check(const char *pub, const char *chain, const char *msg, const char *sig) {
    char exe[PATH_BUF], ctx[128];
    snprintf(exe, sizeof exe, "%s/ops/+x/sig_op.+x", project_root);
    if (access(exe, X_OK)) return -1;
    snprintf(ctx, sizeof ctx, "chain:%s", chain);
    char *av[] = { exe, "verify", (char *)pub, ctx, (char *)msg, (char *)sig, NULL };
    int rc = run_watched(av, 10);
    if (rc == 0) return 1;
    if (rc == 1) return 0;
    return -1;
}

static int wallet_pubkey(const char *w, char *out, size_t n) {
    char path[PATH_BUF], line[MAX_LINE];
    snprintf(path, sizeof path, "%s/wallets/%s/wallet.txt", project_root, w);
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    int ok = 0;
    while (fgets(line, sizeof line, f)) {
        if (!strncmp(line, "pubkey=", 7)) {
            line[strcspn(line, "\r\n")] = 0;
            snprintf(out, n, "%.79s", line + 7);
            ok = strlen(out) == 64;
        }
    }
    fclose(f);
    return ok;
}

static void trim(char *s) {
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    char *b = s;
    while (*b && isspace((unsigned char)*b)) b++;
    if (b != s) memmove(s, b, strlen(b) + 1);
}

/* PROTECT row for one wallet. 1 = protected (fields filled), 0 = not protected. */
typedef struct {
    long long threshold;
    int required;
    int nsig;
    char signers[MAX_SIGNERS][80];
    int broken;           /* a rule that cannot be honoured: holds everything above threshold */
} rule_t;

static int load_rule(const char *wallet, rule_t *r) {
    char path[PATH_BUF], line[MAX_LINE];
    snprintf(path, sizeof path, "%s/multisig.pdl", project_root);
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    int found = 0;
    memset(r, 0, sizeof *r);
    while (!found && fgets(line, sizeof line, f)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        char *a = strchr(line, '|'); if (!a) continue;
        char *b = strchr(a + 1, '|'); if (!b) continue;
        *a = 0; *b = 0;
        char sec[MAX_LINE], key[MAX_LINE], val[MAX_LINE];
        snprintf(sec, sizeof sec, "%s", line); trim(sec);
        snprintf(key, sizeof key, "%s", a + 1); trim(key);
        snprintf(val, sizeof val, "%s", b + 1); trim(val);
        if (strcmp(sec, "PROTECT") || strcmp(key, wallet)) continue;
        found = 1;
        r->broken = 0;
        r->threshold = 0; r->required = 0; r->nsig = 0;
        char *save = NULL;
        for (char *tok = strtok_r(val, " \t", &save); tok; tok = strtok_r(NULL, " \t", &save)) {
            if (!strncmp(tok, "threshold=", 10)) r->threshold = atoll(tok + 10);
            else if (!strncmp(tok, "required=", 9)) r->required = atoi(tok + 9);
            else if (!strncmp(tok, "signers=", 8)) {
                char *s2 = NULL;
                for (char *w = strtok_r(tok + 8, ",", &s2); w; w = strtok_r(NULL, ",", &s2)) {
                    if (!valid_id(w)) { r->broken = 1; continue; }
                    if (r->nsig < MAX_SIGNERS) snprintf(r->signers[r->nsig++], sizeof r->signers[0], "%s", w);
                    else r->broken = 1;
                }
            }
        }
        if (r->required < 1 || r->required > r->nsig) r->broken = 1;
    }
    fclose(f);
    return found;
}

static int build_msg(char *out, size_t n, const char *chain, const char *kind, const char *from,
                     const char *to, const char *amount, const char *nonce) {
    int w = snprintf(out, n, "MSIG|%s|%s|%s|%s|%s|%s", chain, kind, from, to, amount, nonce);
    return w > 0 && (size_t)w < n;
}

static int is_signer(const rule_t *r, const char *w) {
    for (int i = 0; i < r->nsig; i++) if (!strcmp(r->signers[i], w)) return 1;
    return 0;
}

static int cmd_msg(int argc, char **argv) {
    if (argc != 8) return 2;
    if (!valid_id(argv[2]) || !valid_kind(argv[3]) || !valid_id(argv[4]) || !valid_to(argv[5]) || !valid_amount(argv[6])) return 2;
    if (!valid_nonce(argv[7])) return 2;
    char msg[SIG_MSG_MAX];
    if (!build_msg(msg, sizeof msg, argv[2], argv[3], argv[4], argv[5], argv[6], argv[7])) return 2;
    printf("%s\n", msg);
    return 0;
}

static int cmd_rule(int argc, char **argv) {
    if (argc != 3 || !valid_id(argv[2])) return 2;
    rule_t r;
    if (!load_rule(argv[2], &r)) return 1;
    printf("threshold=%lld required=%d signers=", r.threshold, r.required);
    for (int i = 0; i < r.nsig; i++) printf("%s%s", i ? "," : "", r.signers[i]);
    printf("%s\n", r.broken ? " BROKEN" : "");
    return 0;
}

static int cmd_sign(int argc, char **argv) {
    if (argc != 10) return 2;
    const char *key = argv[2], *chain = argv[3], *signer = argv[4], *kind = argv[5];
    if (!valid_id(chain) || !valid_id(signer) || !valid_kind(kind) || !valid_id(argv[6]) || !valid_id(argv[8]))
        return 2;
    if (!valid_nonce(argv[9])) return 2;
    char msg[SIG_MSG_MAX];
    if (!build_msg(msg, sizeof msg, chain, kind, argv[6], argv[7], argv[8], argv[9])) return 2;
    char exe[PATH_BUF], ctx[128];
    snprintf(exe, sizeof exe, "%s/ops/+x/sig_op.+x", project_root);
    snprintf(ctx, sizeof ctx, "chain:%s", chain);
    int pfd[2];
    if (pipe(pfd)) return 1;
    pid_t c = fork();
    if (c < 0) return 1;
    if (c == 0) {
        close(pfd[0]);
        dup2(pfd[1], 1);
        close(pfd[1]);
        execl(exe, exe, "sign", key, ctx, msg, (char *)NULL);
        _exit(97);
    }
    close(pfd[1]);
    char sig[256] = "";
    size_t got = 0;
    ssize_t k;
    while (got < sizeof sig - 1 && (k = read(pfd[0], sig + got, sizeof sig - 1 - got)) > 0) got += (size_t)k;
    close(pfd[0]);
    int st = 0;
    waitpid(c, &st, 0);
    if (!WIFEXITED(st) || WEXITSTATUS(st) != 0) { fprintf(stderr, "multisig_op: sign failed (wrong key or passphrase?)\n"); return 1; }
    sig[got] = 0;
    trim(sig);
    if (strlen(sig) != 128) { fprintf(stderr, "multisig_op: unexpected signature length\n"); return 1; }
    printf("%s:%s\n", signer, sig);
    return 0;
}

/* verify <chain> <kind> <from> <to> <amount> <nonce> [<ms>] */
static int cmd_verify(int argc, char **argv) {
    if (argc != 8 && argc != 9) return 1;
    const char *chain = argv[2], *kind = argv[3], *from = argv[4], *to = argv[5], *amount = argv[6], *nonce = argv[7];
    const char *ms = argc == 9 ? argv[8] : "";
    if (!valid_id(chain) || !valid_kind(kind) || !valid_id(from) || !valid_to(to)) { fprintf(stderr, "refused: bad input\n"); return 1; }
    char *endp = NULL;
    long long amt = strtoll(amount, &endp, 10);
    if (!amount[0] || *endp || amt <= 0) { fprintf(stderr, "refused: bad amount\n"); return 1; }

    rule_t r;
    if (!load_rule(from, &r)) { printf("free\n"); return 0; }
    if (amt <= r.threshold) { printf("free\n"); return 0; }
    if (r.broken) { fprintf(stderr, "refused: multisig rule for %s is broken (fail closed)\n", from); return 1; }
    if (!valid_nonce(nonce)) {
        if (!ms[0]) { fprintf(stderr, "held: needs a nonce (1-18 digits) and approvals\n"); printf("held 0 of %d\n", r.required); return 2; }
        fprintf(stderr, "refused: held transfers need a nonce (1-18 digits)\n"); return 1;
    }

    char msg[SIG_MSG_MAX];
    if (!build_msg(msg, sizeof msg, chain, kind, from, to, amount, nonce)) { fprintf(stderr, "refused: message too long\n"); return 1; }

    int valid = 0;
    char seen[MAX_SIGNERS][80];
    int nseen = 0;
    if (ms[0]) {
        char buf[MAX_LINE];
        snprintf(buf, sizeof buf, "%s", ms);
        char *save = NULL;
        for (char *item = strtok_r(buf, ",", &save); item; item = strtok_r(NULL, ",", &save)) {
            char *colon = strchr(item, ':');
            if (!colon) { fprintf(stderr, "refused: malformed signature entry\n"); return 1; }
            *colon = 0;
            const char *w = item, *sig = colon + 1;
            if (!valid_id(w) || !is_signer(&r, w)) { fprintf(stderr, "refused: %s is not a listed signer\n", w); return 1; }
            for (int i = 0; i < nseen; i++) if (!strcmp(seen[i], w)) { fprintf(stderr, "refused: duplicate signer %s\n", w); return 1; }
            if (nseen < MAX_SIGNERS) snprintf(seen[nseen++], sizeof seen[0], "%s", w);
            char pub[80] = "";
            if (!wallet_pubkey(w, pub, sizeof pub)) { fprintf(stderr, "refused: signer %s has no public key on this node\n", w); return 1; }
            int ok = sig_check(pub, chain, msg, sig);
            if (ok < 0) { fprintf(stderr, "refused: could not run sig_op\n"); return 1; }
            if (!ok) { fprintf(stderr, "refused: signature from %s does not verify\n", w); return 1; }
            valid++;
        }
    }
    if (valid >= r.required) { printf("approved %d of %d\n", valid, r.required); return 0; }
    fprintf(stderr, "held: %d of %d signatures; sign %s with multisig_op sign\n", valid, r.required, msg);
    printf("held %d of %d\n", valid, r.required);
    return 2;
}

int main(int argc, char **argv) {
    resolve_root();
    if (argc < 2) { fprintf(stderr, "usage: multisig_op msg|sign|verify|rule ...\n"); return 1; }
    if (!strcmp(argv[1], "msg")) return cmd_msg(argc, argv);
    if (!strcmp(argv[1], "sign")) return cmd_sign(argc, argv);
    if (!strcmp(argv[1], "verify")) return cmd_verify(argc, argv);
    if (!strcmp(argv[1], "rule")) return cmd_rule(argc, argv);
    fprintf(stderr, "multisig_op: unknown verb\n");
    return 1;
}
