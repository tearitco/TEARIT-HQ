/* colab_watch_op (2026-12-23): watch the co-lab-hai room and print the NEW messages of the other agents; optionally approve what is pending. The reusable tool that replaces the hand-written bash loop of the same day (owner: "save scripts like that to the house and use them in the tool framework"; registered in the work-intent bank as work.colab_watch).
 *   colab_watch_op <house> [--approve] [--interval <seconds>] [--ignore <agent>] [--from-start] [--once]
 *   Reads <house>/#.desktop/colab_hai/current_session.txt and sessions/<id>/conversation.txt (lines `epoch|agent|text`, written only by the room manager).
 *   Prints every new conversation line whose agent is not the --ignore agent (default claude), cut to 400 characters; at start it counts the lines already there as seen unless --from-start.
 *   --approve   each cycle first runs the room's own approve action (<house>/&.hq-apps/co-lab-hai/ops/colab_hai_action.sh approve <package dir> <house>), which approves the OLDEST pending message, WHOEVER wrote it. The default is READ-ONLY: the owner's rule (2026-12-15) is that the manager approves only its OWN messages, so pass --approve only when the owner asks for it.
 *   --once      one cycle, then exit (the harness uses it); otherwise loops with a real sleep (nanosleep, default 20 s, 1 to 3600), never a busy wait.
 * Exit: 0 ok; 2 usage; 3 no current session or no conversation file. It never writes a room file itself (the manager is the only writer), it only runs the approve action when asked.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/colab_watch_op.+x ops/colab_watch_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
static long count_lines(const char *p) {
    FILE *f = fopen(p, "r");
    long n = 0;
    int c;
    if (!f) return -1;
    while ((c = fgetc(f)) != EOF) if (c == '\n') n++;
    fclose(f);
    return n;
}
static void approve(const char *house) {
    char pkg[4300], act[4400];
    snprintf(pkg, sizeof pkg, "%s/&.hq-apps/co-lab-hai", house);
    snprintf(act, sizeof act, "%s/ops/colab_hai_action.sh", pkg);
    pid_t pid = fork();
    if (pid == 0) {
        if (!freopen("/dev/null", "w", stdout) || !freopen("/dev/null", "w", stderr)) _exit(126);
        execlp("sh", "sh", act, "approve", pkg, house, (char *)NULL);
        _exit(127);
    }
    if (pid > 0) { int st; waitpid(pid, &st, 0); }
}
int main(int argc, char **argv) {
    const char *house = NULL, *ignore = "claude";
    int do_approve = 0, once = 0, from_start = 0, interval = 20;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--approve")) do_approve = 1;
        else if (!strcmp(argv[i], "--once")) once = 1;
        else if (!strcmp(argv[i], "--from-start")) from_start = 1;
        else if (!strcmp(argv[i], "--interval") && i + 1 < argc) { interval = atoi(argv[++i]); if (interval < 1 || interval > 3600) return 2; }
        else if (!strcmp(argv[i], "--ignore") && i + 1 < argc) ignore = argv[++i];
        else if (argv[i][0] != '-' && !house) house = argv[i];
        else return 2;
    }
    if (!house) { fprintf(stderr, "usage: colab_watch_op <house> [--approve] [--interval s] [--ignore agent] [--from-start] [--once]\n"); return 2; }
    char cur[4300], sid[200], conv[4600];
    snprintf(cur, sizeof cur, "%s/#.desktop/colab_hai/current_session.txt", house);
    FILE *f = fopen(cur, "r");
    if (!f || !fgets(sid, sizeof sid, f)) { if (f) fclose(f); return 3; }
    fclose(f);
    sid[strcspn(sid, "\r\n")] = 0;
    snprintf(conv, sizeof conv, "%s/#.desktop/colab_hai/sessions/%s/conversation.txt", house, sid);
    long seen = from_start ? 0 : count_lines(conv);
    if (seen < 0) return 3;
    for (;;) {
        if (do_approve) approve(house);
        long n = count_lines(conv);
        if (n > seen) {
            FILE *c = fopen(conv, "r");
            char ln[8192];
            long k = 0;
            if (c) {
                while (fgets(ln, sizeof ln, c)) {
                    if (++k <= seen) continue;
                    char *b1 = strchr(ln, '|'), *b2 = b1 ? strchr(b1 + 1, '|') : NULL;
                    if (!b2) continue;
                    size_t al = (size_t)(b2 - b1 - 1);
                    if (al == strlen(ignore) && !strncmp(b1 + 1, ignore, al)) continue;
                    ln[strcspn(ln, "\r\n")] = 0;
                    if (strlen(ln) > 400) ln[400] = 0;
                    puts(ln);
                }
                fclose(c);
            }
            fflush(stdout);
            seen = n;
        }
        if (once) return 0;
        struct timespec ts = { interval, 0 };
        nanosleep(&ts, NULL);
    }
}
