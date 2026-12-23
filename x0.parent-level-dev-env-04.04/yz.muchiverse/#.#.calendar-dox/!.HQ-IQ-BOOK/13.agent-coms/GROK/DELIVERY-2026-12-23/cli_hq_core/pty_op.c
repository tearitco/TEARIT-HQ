/* pty_op.c - one shell on a pty (cli-hq layer A, draft, not installed).
 * Usage:
 *   pty_op run <cols> <rows> -- <argv...>     forkpty, copy stdin to the child and the child to stdout.
 *                                            Non-blocking reads. Exits with the child's status.
 *                                            The child gets PR_SET_PDEATHSIG SIGHUP, so it dies if we die.
 *   pty_op resize <cols> <rows>              TIOCSWINSZ on stdout (stdout must be the slave). Exit 0, or 3 if the ioctl fails.
 * Exit: 0 ok (resize, or child status 0), 2 usage, 3 fork/ioctl/exec failed, else the child status.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o pty_op pty_op.c -lutil
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <sys/select.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#include <pty.h>

static int set_nb(int fd) {
    int fl = fcntl(fd, F_GETFL, 0);
    if (fl < 0) return -1;
    return fcntl(fd, F_SETFL, fl | O_NONBLOCK);
}

static int resize_fd(int fd, int cols, int rows) {
    struct winsize w;
    memset(&w, 0, sizeof w);
    w.ws_col = (unsigned short)cols;
    w.ws_row = (unsigned short)rows;
    return ioctl(fd, TIOCSWINSZ, &w);
}

static int cmd_resize(int cols, int rows) {
    if (cols < 1 || rows < 1 || cols > 500 || rows > 200) return 2;
    return resize_fd(1, cols, rows) == 0 ? 0 : 3;
}

static int cmd_run(int cols, int rows, char **argv) {
    int master = -1;
    struct winsize w;
    memset(&w, 0, sizeof w);
    w.ws_col = (unsigned short)cols;
    w.ws_row = (unsigned short)rows;
    pid_t kid = forkpty(&master, NULL, NULL, &w);
    if (kid < 0) { perror("forkpty"); return 3; }
    if (kid == 0) {
        prctl(PR_SET_PDEATHSIG, SIGHUP);
        if (getppid() == 1) raise(SIGHUP);
        execvp(argv[0], argv);
        perror("exec");
        _exit(127);
    }
    if (set_nb(master) || set_nb(0)) { kill(kid, SIGHUP); return 3; }
    int in_open = 1;
    for (;;) {
        fd_set r;
        FD_ZERO(&r);
        if (in_open) FD_SET(0, &r);
        FD_SET(master, &r);
        int mx = master > 0 ? master : 0;
        struct timeval tv; tv.tv_sec = 0; tv.tv_usec = 200000;
        int sel = select(mx + 1, &r, NULL, NULL, &tv);
        if (sel < 0) { if (errno == EINTR) continue; break; }
        if (in_open && FD_ISSET(0, &r)) {
            char b[4096];
            ssize_t n = read(0, b, sizeof b);
            if (n > 0) {
                ssize_t off = 0;
                while (off < n) {
                    ssize_t w = write(master, b + off, (size_t)(n - off));
                    if (w < 0) { if (errno == EAGAIN) break; n = -1; break; }
                    off += w;
                }
            }
            if (n == 0) in_open = 0; /* child keeps the pty until it exits */
            if (n < 0 && errno != EAGAIN) break;
        }
        if (master >= 0 && FD_ISSET(master, &r)) {
            char b[4096];
            ssize_t n = read(master, b, sizeof b);
            if (n > 0) {
                ssize_t off = 0;
                while (off < n) {
                    ssize_t w = write(1, b + off, (size_t)(n - off));
                    if (w < 0) { if (errno == EAGAIN) continue; n = -1; break; }
                    off += w;
                }
            }
            if (n == 0) break;
            if (n < 0 && errno != EAGAIN) break;
        }
        int st = 0;
        pid_t p = waitpid(kid, &st, WNOHANG);
        if (p == kid) {
            /* drain */
            char b[4096];
            ssize_t n;
            if (master >= 0) while ((n = read(master, b, sizeof b)) > 0) { ssize_t w = write(1, b, (size_t)n); if (w < 0) break; }
            if (master >= 0) close(master);
            if (WIFEXITED(st)) return WEXITSTATUS(st);
            return 3;
        }
        if (master < 0) break;
    }
    kill(kid, SIGHUP);
    int st = 0;
    waitpid(kid, &st, 0);
    if (master >= 0) close(master);
    return WIFEXITED(st) ? WEXITSTATUS(st) : 3;
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: pty_op run <cols> <rows> -- <argv...>\n       pty_op resize <cols> <rows>\n"); return 2; }
    if (!strcmp(argv[1], "resize")) {
        if (argc != 4) return 2;
        return cmd_resize(atoi(argv[2]), atoi(argv[3]));
    }
    if (!strcmp(argv[1], "run")) {
        if (argc < 6 || strcmp(argv[4], "--")) { fprintf(stderr, "usage: pty_op run <cols> <rows> -- <argv...>\n"); return 2; }
        int cols = atoi(argv[2]), rows = atoi(argv[3]);
        if (cols < 1 || rows < 1) return 2;
        return cmd_run(cols, rows, argv + 5);
    }
    fprintf(stderr, "usage: pty_op run <cols> <rows> -- <argv...>\n       pty_op resize <cols> <rows>\n");
    return 2;
}
