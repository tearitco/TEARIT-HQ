/* doom4_driver (2026-12-15): the HUMAN controller of the E1M1 hangar. Shape of ref_title_driver.c:
 * it tails the key relay, turns each key into the ops a harness calls, and writes NO game fact itself.
 *
 *   doom4_driver <app_dir> <relay_file> --once
 *
 * relay_file = lines `<key> <ms>` (two integers). --once reads the relay from the first byte to EOF and
 * exits; a last line without its newline is ignored, and history is never replayed on a later run
 * (--once always starts at byte 0).
 * keys.pdl (DATA, <app_dir>/keys.pdl):  KEY | <code> | <action>
 *   actions honoured: move N, move S, move E, move W, fire, use, restart, possess
 *
 * POSSESSION IS A LEDGER ROW, never a state file. While <app_dir>/ledger.txt has no `POSSESS | hero`
 * line a key other than possess writes no ledger line, only the projection <app_dir>/state/hint.txt
 * with the exact text "Press ]"; the possess key calls `doom_hangar_op <app_dir> possess` exactly once.
 * Once the ledger holds the row, one key calls the op exactly once:
 *   move N|S|E|W -> doom_hangar_op <app_dir> move <DIR>
 *   fire         -> doom_hangar_op <app_dir> fire
 *   use          -> doom_hangar_op <app_dir> use
 *   restart      -> doom_hangar_op <app_dir> restart
 * The op is <app_dir>/ops/+x/doom_hangar_op.+x: missing, exit 3. The driver itself appends nothing.
 * Exit: 0 every line was handled, 2 bad usage, 3 an op failed.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o doom4_driver.+x doom4_driver.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>

#define PB 3200

static char app[PB], opbin[PB + 32];
static struct { int code; char act[24]; } K[64];
static int nk;

/* run argv[0] with argv, stdout and stderr dropped; returns the exit code or -1 */
static int run(char *const argv[]) {
    int st = 0;
    pid_t p = fork();
    if (p < 0) return -1;
    if (p == 0) {
        int dn = open("/dev/null", O_WRONLY);
        if (dn >= 0) { dup2(dn, 1); dup2(dn, 2); if (dn > 2) close(dn); }
        execv(argv[0], argv);
        _exit(127);
    }
    if (waitpid(p, &st, 0) < 0) return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

static void trim(char *s) {
    char *e = s + strlen(s);
    char *b = s;
    while (e > s && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r' || e[-1] == '\t')) *--e = 0;
    while (*b == ' ' || *b == '\t') b++;
    if (b != s) memmove(s, b, strlen(b) + 1);
}

static void load_keys(const char *path) {
    FILE *f = fopen(path, "r");
    char ln[200];
    if (!f) return;
    while (fgets(ln, sizeof ln, f)) {
        char *g[4];
        int k = 0;
        char *c = ln;
        while (k < 4) {
            char *b = strstr(c, " | ");
            g[k++] = c;
            if (!b) break;
            *b = 0;
            c = b + 3;
        }
        for (int i = 0; i < k; i++) trim(g[i]);
        if (!strcmp(g[0], "KEY") && k >= 3 && nk < 64) {
            K[nk].code = atoi(g[1]);
            snprintf(K[nk].act, sizeof K[nk].act, "%s", g[2]);
            nk++;
        }
    }
    fclose(f);
}

/* write a projection only when its bytes change: temp + rename */
static void project(const char *path, const char *text) {
    char old[4096] = "";
    char tmp[PB + 80];
    FILE *f = fopen(path, "r");
    if (f) { size_t n = fread(old, 1, sizeof old - 1, f); old[n] = 0; fclose(f); }
    if (!strcmp(old, text)) return;
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    f = fopen(tmp, "w");
    if (!f) return;
    fputs(text, f);
    fclose(f);
    rename(tmp, path);
}

/* the ledger is the authority of possession: a line `POSSESS | hero` means the hero is possessed */
static int has_possess(const char *ledger) {
    char ln[512];
    FILE *f = fopen(ledger, "r");
    if (!f) return 0;
    while (fgets(ln, sizeof ln, f)) if (strstr(ln, "POSSESS | hero")) { fclose(f); return 1; }
    fclose(f);
    return 0;
}

/* handle ONE key action; returns 0 ok, 3 an op failed */
static int handle(const char *act) {
    char ledger[PB + 32];
    const char *verb = NULL, *dir = NULL;
    snprintf(ledger, sizeof ledger, "%s/ledger.txt", app);
    if (!has_possess(ledger)) {
        if (!strcmp(act, "possess")) {
            char *av[4];
            av[0] = opbin; av[1] = app; av[2] = (char *)"possess"; av[3] = NULL;
            return run(av) == 0 ? 0 : 3;
        }
        char hp[PB + 64];
        snprintf(hp, sizeof hp, "%s/state", app);
        mkdir(hp, 0755);
        snprintf(hp, sizeof hp, "%s/state/hint.txt", app);
        project(hp, "Press ]");
        return 0;
    }
    if (!strncmp(act, "move", 4) && (act[4] == ' ' || act[4] == 0)) {
        const char *d = act + 4;
        while (*d == ' ') d++;
        verb = "move"; dir = d;
    }
    else if (!strcmp(act, "fire")) verb = "fire";
    else if (!strcmp(act, "use")) verb = "use";
    else if (!strcmp(act, "restart")) verb = "restart";
    else return 0;   /* possess once possessed, or an action the driver does not know */
    {
        char *av[5];
        av[0] = opbin; av[1] = app; av[2] = (char *)verb; av[3] = (char *)dir; av[4] = NULL;
        return run(av) == 0 ? 0 : 3;
    }
}

int main(int argc, char **argv) {
    const char *relay;
    char keys[PB + 20], buf[1024];
    FILE *f;
    int rc = 0;
    if (argc < 3) {
        fprintf(stderr, "usage: doom4_driver <app_dir> <relay_file> --once\n");
        return 2;
    }
    snprintf(app, sizeof app, "%s", argv[1]);
    relay = argv[2];
    for (int i = 3; i < argc; i++) {
        if (!strcmp(argv[i], "--once")) continue;
        fprintf(stderr, "doom4_driver: unknown argument %s\n", argv[i]);
        return 2;
    }
    snprintf(keys, sizeof keys, "%s/keys.pdl", app);
    load_keys(keys);
    if (!nk) { fprintf(stderr, "doom4_driver: no KEY rows in %s\n", keys); return 2; }
    snprintf(opbin, sizeof opbin, "%s/ops/+x/doom_hangar_op.+x", app);
    if (access(opbin, X_OK)) { fprintf(stderr, "doom4_driver: doom_hangar_op.+x is missing under %s/ops/+x\n", app); return 3; }
    f = fopen(relay, "r");
    if (f) {
        while (fgets(buf, sizeof buf, f)) {
            size_t L = strlen(buf);
            int code = 0;
            long ms = 0;
            if (L == 0 || buf[L - 1] != '\n') break;   /* a half-written last line waits for its newline (here: ignored) */
            sscanf(buf, "%d %ld", &code, &ms);
            (void)ms;   /* the relay carries the time; this driver has no step window */
            for (int i = 0; i < nk; i++) if (K[i].code == code) {
                int r = handle(K[i].act);
                if (r) rc = r;
                break;
            }
        }
        fclose(f);
    }
    return rc;
}
