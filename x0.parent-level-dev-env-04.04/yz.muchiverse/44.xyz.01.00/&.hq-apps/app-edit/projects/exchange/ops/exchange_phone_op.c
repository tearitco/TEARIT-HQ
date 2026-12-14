/* exchange_phone_op.c - the +phone Exchange window's module (read-only v1). Design: 16.game/PHONE-TOKEN-EXCHANGE-BETWEEN-TWO-CHAINS-DESIGN-2026-12-11.md (6c-6f).
 * module:  exchange_phone_op <house> <pkg>            (KHTPM_ARG3 = instance). Every 300 s: fetch the live chain, run exchange_op view, publish ui.txt.
 * test:    exchange_phone_op <house> <pkg> --once <instance> <chain.txt>   (no network: uses the given chain file; for the harness)
 * The chain fetch keeps the last good copy when the network fails (the view then says "as of" that copy). The verifier is exchange_op (node + the page's chain.js).
 * Instance files: <instance>/.hq_manager/ui.txt (window), <instance>/exchange/chain.txt (cache), <instance>/exchange/view.txt (verifier output). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <limits.h>
#include <sys/stat.h>
#include <sys/wait.h>

#define CHAIN_URL "https://tearitco.github.io/tearit-web/chain/latest.txt"
#define PERIOD_S 300
#define P PATH_MAX
#define UIMAX 16384

static char PKG[P], INST[P], EXD[P], HQD[P];
static char UI[UIMAX];
static int UN = 0;

static void join(char *out, size_t cap, const char *a, const char *b) { snprintf(out, cap, "%s/%s", a, b); }

static int run_argv(char *const argv[]) {
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) { execvp(argv[0], argv); _exit(127); }
    int st = 0; waitpid(pid, &st, 0);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

/* fetch the live chain into exd/chain.txt; keep the old copy on any failure */
static void fetch_chain(void) {
    char tmp[P], dst[P];
    join(tmp, sizeof tmp, EXD, "chain.new"); join(dst, sizeof dst, EXD, "chain.txt");
    char *av[] = { "curl", "-sfL", "--max-time", "20", "-o", tmp, CHAIN_URL, NULL };
    if (run_argv(av) == 0) rename(tmp, dst);
    else unlink(tmp);
}


/* read exchange_op's view and turn its lines into window rows */
static void publish(const char *chain_path) {
    char view[P + 64], rates[P + 64], op[P + 64];
    join(view, sizeof view, EXD, "view.txt");
    join(rates, sizeof rates, PKG, "data/rates.txt");
    join(op, sizeof op, PKG, "ops/exchange_op.+x");
    char *av[] = { op, "view", (char *)chain_path, rates, view, NULL };
    if (run_argv(av) != 0) { FILE *f = fopen(view, "w"); if (f) { fprintf(f, "status|refused|verifier did not run\n"); fclose(f); } }

    char pf[P + 32], pnum[32] = "?", pport[32] = "?", pl[256];
    join(pf, sizeof pf, INST, "phone.txt");
    FILE *pp = fopen(pf, "r");
    if (pp) {
        while (fgets(pl, sizeof pl, pp)) {
            char *b = strchr(pl, '|'); if (!b) continue;
            char *v = b + 1; while (*v == ' ') v++;
            if (!strncmp(pl, "PHONE", 5)) { snprintf(pnum, sizeof pnum, "%s", v); pnum[strcspn(pnum, "\r\n ")] = 0; }
            if (!strncmp(pl, "PORT", 4))  { snprintf(pport, sizeof pport, "%s", v); pport[strcspn(pport, "\r\n ")] = 0; }
        }
        fclose(pp);
    }

    UN = 0;
    UN += snprintf(UI + UN, UIMAX - UN, "page_title=Exchange\nwindow_title=+%s :%s +exchange\nmenu_on=0\nn_t=0\nn_a=0\n", pnum, pport);
    int rows = 0, ok = 0;
    char buf[P];
    FILE *vf = fopen(view, "r");
    if (vf) {
        while (fgets(buf, sizeof buf, vf)) {
            buf[strcspn(buf, "\r\n")] = 0;
            char *p1 = strchr(buf, '|'); if (!p1) continue;
            *p1++ = 0;
            char text[512] = "";
            if (!strcmp(buf, "status")) {
                if (!strncmp(p1, "ok", 2)) { ok = 1; snprintf(text, sizeof text, "Chain verified."); }
                else snprintf(text, sizeof text, "Chain NOT verified: %s", p1);
            } else if (!strcmp(buf, "height")) snprintf(text, sizeof text, "Height %s blocks.", p1);
            else if (!strcmp(buf, "balance")) {
                char *p2 = strchr(p1, '|'); if (!p2) continue; *p2++ = 0;
                snprintf(text, sizeof text, "Wallet %s: %s", p1, p2);
            } else if (!strcmp(buf, "rate")) {
                char *p2 = strchr(p1, '|'); if (!p2) continue; *p2++ = 0;
                char *p3 = strchr(p2, '|'); if (!p3) continue; *p3++ = 0;
                snprintf(text, sizeof text, "1 %s = %s %s", p1, p3, p2);
            } else if (!strcmp(buf, "offer")) {
                /* offer|id|maker|give|left|get|getAmt|expires: maker offers `left` of give for `getAmt` of get */
                char *f[7]; int nf = 0; char *q = p1;
                while (nf < 7 && q) { f[nf++] = q; q = strchr(q, '|'); if (q) *q++ = 0; }
                if (nf < 7) continue;
                snprintf(text, sizeof text, "Offer %s by %s: %s %s for %s %s (open until block %s)", f[0], f[1], f[3], f[2], f[5], f[4], f[6]);
            } else continue;
            if (text[0]) {
                UN += snprintf(UI + UN, UIMAX - UN, "i_%d_text=%s\n", rows, text);
                rows++;
            }
        }
        fclose(vf);
    }
    if (!rows) { UN += snprintf(UI + UN, UIMAX - UN, "i_0_text=No verified chain yet.\n"); rows = 1; }
    (void)ok;
    UN += snprintf(UI + UN, UIMAX - UN, "n_i=%d\n", rows);

    char tmpf[P], uf[P];
    join(uf, sizeof uf, HQD, "ui.txt");
    snprintf(tmpf, sizeof tmpf, "%s.new", uf);
    FILE *o = fopen(tmpf, "w");
    if (o) { fputs(UI, o); fclose(o); rename(tmpf, uf); }
}

static void derive_pkg(const char *a0, char *out, size_t cap) {
    char tmp[P]; snprintf(tmp, sizeof tmp, "%s", a0);
    char *hit = NULL, *scan = tmp;
    while ((scan = strstr(scan, "/ops/"))) { hit = scan; scan += 1; }
    if (hit) *hit = 0;
    snprintf(out, cap, "%s", tmp[0] ? tmp : ".");
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: exchange_phone_op <house> <pkg> [--once <instance> <chain.txt>]\n"); return 2; }
    snprintf(PKG, sizeof PKG, "%s", argv[2]);
    if (argc >= 6 && !strcmp(argv[3], "--once")) {
        snprintf(INST, sizeof INST, "%s", argv[4]);
        join(EXD, sizeof EXD, INST, "exchange"); join(HQD, sizeof HQD, INST, ".hq_manager");
        mkdir(EXD, 0755);
        publish(argv[5]);
        return 0;
    }
    const char *ki = getenv("KHTPM_ARG3");
    if (!ki || !ki[0]) { fprintf(stderr, "exchange_phone_op: no KHTPM_ARG3\n"); return 2; }
    snprintf(INST, sizeof INST, "%s", ki);
    join(EXD, sizeof EXD, INST, "exchange"); join(HQD, sizeof HQD, INST, ".hq_manager");
    mkdir(EXD, 0755);
    if (argv[2] && !PKG[0]) derive_pkg(argv[0], PKG, sizeof PKG);
    pid_t parent = getppid();
    char cache[P]; join(cache, sizeof cache, EXD, "chain.txt");
    time_t last = 0;
    for (;;) {
        if (getppid() != parent) return 0;
        time_t now = time(NULL);
        if (last == 0 || now - last >= PERIOD_S) {
            fetch_chain();
            publish(cache);
            last = now;
        }
        usleep(500000);
    }
}
