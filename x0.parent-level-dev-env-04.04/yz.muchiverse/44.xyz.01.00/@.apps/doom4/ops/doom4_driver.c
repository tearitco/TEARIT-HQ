#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

enum {
    MAX_KEYS = 64,
    ACTION_MAX = 24,
    APP_MAX = 3200,
    OPBIN_MAX = 3232,
    KEYPATH_MAX = 3220,
    STATE_MAX = 3264,
    TMPPATH_MAX = 3280,
    KEY_LINE_MAX = 200,
    RELAY_MAX = 1024,
    LEDGER_LINE_MAX = 512,
    HINT_MAX = 4096
};

typedef struct {
    int code;
    char action[ACTION_MAX];
} Key;

static Key K[MAX_KEYS];
static int nk;
static char app[APP_MAX];
static char opbin[OPBIN_MAX];
static char stancebin[OPBIN_MAX];

static void trim(char *s)
{
    size_t len = strlen(s);
    char *p;

    while (len > 0 && isspace((unsigned char)s[len - 1]))
        s[--len] = '\0';
    p = s;
    while (*p == ' ' || *p == '\t')
        p++;
    if (p != s)
        memmove(s, p, strlen(p) + 1);
}

static int run(char *const argv[])
{
    pid_t pid;
    int status;

    pid = fork();
    if (pid < 0)
        return -1;
    if (pid == 0) {
        int fd = open("/dev/null", O_WRONLY);
        if (fd >= 0) {
            (void)dup2(fd, STDOUT_FILENO);
            (void)dup2(fd, STDERR_FILENO);
            if (fd > STDERR_FILENO)
                (void)close(fd);
        }
        execv(argv[0], argv);
        _exit(127);
    }
    if (waitpid(pid, &status, 0) < 0)
        return -1;
    if (!WIFEXITED(status))
        return -1;
    return WEXITSTATUS(status);
}

static int spawn_op(const char *bin, const char *name, char *const args[],
                    int *status)
{
    if (access(bin, X_OK) != 0) {
        fprintf(stderr,
                "doom4_driver: %s is missing under %s/ops/+x\n", name, app);
        return -1;
    }
    if (run(args) != 0)
        *status = 3;
    return 0;
}

static void load_keys(void)
{
    char path[KEYPATH_MAX];
    char line[KEY_LINE_MAX];
    FILE *f;

    snprintf(path, sizeof path, "%s/keys.pdl", app);
    f = fopen(path, "r");
    if (f == NULL)
        return;
    while (fgets(line, sizeof line, f) != NULL) {
        char *field[4];
        int nf = 0;
        char *p = line;

        while (nf < 4) {
            char *bar;

            field[nf++] = p;
            bar = strstr(p, " | ");
            if (bar == NULL)
                break;
            *bar = '\0';
            p = bar + 3;
        }
        for (int i = 0; i < nf; i++)
            trim(field[i]);
        if (strcmp(field[0], "KEY") != 0)
            continue;
        if (nf <= 2)
            continue;
        if (nk > MAX_KEYS - 1)
            continue;
        K[nk].code = (int)strtol(field[1], NULL, 10);
        snprintf(K[nk].action, sizeof K[nk].action, "%s", field[2]);
        nk++;
    }
    fclose(f);
}

static int possessed(void)
{
    char path[OPBIN_MAX];
    char line[LEDGER_LINE_MAX];
    FILE *f;
    int found = 0;

    snprintf(path, sizeof path, "%s/ledger.txt", app);
    f = fopen(path, "r");
    if (f == NULL)
        return 0;
    while (fgets(line, sizeof line, f) != NULL) {
        if (strstr(line, "POSSESS | hero") != NULL) {
            found = 1;
            break;
        }
    }
    fclose(f);
    return found;
}

static void project_hint(void)
{
    char state[STATE_MAX];
    char hint[STATE_MAX];
    char tmp[TMPPATH_MAX];
    char cur[HINT_MAX];
    FILE *f;
    size_t n;

    snprintf(state, sizeof state, "%s/state", app);
    (void)mkdir(state, 0755);
    snprintf(hint, sizeof hint, "%s/state/hint.txt", app);

    cur[0] = '\0';
    f = fopen(hint, "r");
    if (f != NULL) {
        n = fread(cur, 1, sizeof cur - 1, f);
        cur[n] = '\0';
        fclose(f);
    }
    if (strcmp(cur, "Press ]") == 0)
        return;
    snprintf(tmp, sizeof tmp, "%s.tmp", hint);
    f = fopen(tmp, "w");
    if (f == NULL)
        return;
    (void)fwrite("Press ]", 1, 7, f);
    fclose(f);
    (void)rename(tmp, hint);
}

int main(int argc, char **argv)
{
    char keyspath[KEYPATH_MAX];
    char relay[RELAY_MAX];
    FILE *rf;
    int i;
    int status = 0;

    if (argc <= 2) {
        fputs("usage: doom4_driver <app_dir> <relay_file> --once\n", stderr);
        return 2;
    }
    snprintf(app, sizeof app, "%s", argv[1]);
    for (i = 3; i < argc; i++) {
        if (strcmp(argv[i], "--once") != 0) {
            fprintf(stderr, "doom4_driver: unknown argument %s\n", argv[i]);
            return 2;
        }
    }

    load_keys();
    if (nk == 0) {
        snprintf(keyspath, sizeof keyspath, "%s/keys.pdl", app);
        fprintf(stderr, "doom4_driver: no KEY rows in %s\n", keyspath);
        return 2;
    }
    snprintf(opbin, sizeof opbin, "%s/ops/+x/doom_hangar_op.+x", app);
    snprintf(stancebin, sizeof stancebin, "%s/ops/+x/doom4_stance_op.+x", app);

    rf = fopen(argv[2], "r");
    if (rf == NULL)
        return 0;

    while (fgets(relay, sizeof relay, rf) != NULL) {
        int key = 0;
        long val = 0;
        size_t len = strlen(relay);
        char *action;
        char *args[5];

        if (len == 0 || relay[len - 1] != '\n')
            break;
        (void)sscanf(relay, "%d %ld", &key, &val);
        for (i = 0; i < nk; i++)
            if (K[i].code == key)
                break;
        if (i == nk)
            continue;
        action = K[i].action;

        if (possessed()) {
            if (key == 47 || key == 44 || key == 46) {
                const char *verb = key == 47 ? "jump"
                                 : key == 44 ? "crouch"
                                             : "vault";

                args[0] = stancebin;
                args[1] = app;
                args[2] = (char *)verb;
                args[3] = NULL;
                if (spawn_op(stancebin, "doom4_stance_op.+x", args,
                             &status) != 0) {
                    fclose(rf);
                    return 3;
                }
            } else if (strncmp(action, "move", 4) == 0 &&
                       (action[4] == '\0' || action[4] == ' ')) {
                char *dir = action + 4;

                while (*dir == ' ')
                    dir++;
                args[0] = opbin;
                args[1] = app;
                args[2] = (char *)"move";
                args[3] = dir;
                args[4] = NULL;
                if (spawn_op(opbin, "doom_hangar_op.+x", args, &status) != 0) {
                    fclose(rf);
                    return 3;
                }
            } else if (strcmp(action, "fire") == 0 ||
                       strcmp(action, "use") == 0 ||
                       strcmp(action, "restart") == 0) {
                args[0] = opbin;
                args[1] = app;
                args[2] = action;
                args[3] = NULL;
                if (spawn_op(opbin, "doom_hangar_op.+x", args, &status) != 0) {
                    fclose(rf);
                    return 3;
                }
            }
        } else if (strcmp(action, "possess") == 0) {
            args[0] = opbin;
            args[1] = app;
            args[2] = (char *)"possess";
            args[3] = NULL;
            if (spawn_op(opbin, "doom_hangar_op.+x", args, &status) != 0) {
                fclose(rf);
                return 3;
            }
        } else {
            project_hint();
        }
    }
    fclose(rf);
    return status;
}
