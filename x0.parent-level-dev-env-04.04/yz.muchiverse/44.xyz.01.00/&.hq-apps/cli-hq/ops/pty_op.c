/* pty_op.c - one program on a pty (cli-hq layer A). Drafted by Grok 2026-12-23, reviewed and fixed by the cli-hq builder (see CHANGES below).
 * Usage:
 *   pty_op run <cols> <rows> [--size-file <path>] -- <argv...>
 *        forkpty, copy stdin to the child and the child to stdout (non-blocking, select).
 *        Exits with the child's status. The child gets PR_SET_PDEATHSIG SIGHUP, and so does pty_op itself
 *        (PR_SET_PDEATHSIG SIGTERM), so the program dies with the window's manager.
 *        stdin EOF stops forwarding input but the child keeps running until it exits (the old draft hung up on it).
 *        --size-file: on SIGUSR1 read "<cols> <rows>" from that file and resize the pty (the child gets SIGWINCH from the kernel).
 *   pty_op resize <cols> <rows>      TIOCSWINSZ on stdout (stdout must be a pty slave). Exit 0, 2 usage, 3 ioctl failed. Kept from the draft (used by tests).
 * Exit: 0 ok, 2 usage, 3 fork/ioctl/exec failed, 127 exec failed in the child, else the child's status (128+signal if signalled).
 * Registered process: the CALLER (the manager) registers pty_op's pid in the proc registry; pty_op exits when its caller dies.
 * CHANGES vs the draft: (1) after stdin EOF the draft set master = -1 and then FD_SET(-1, ...) on the next loop (undefined behaviour): now a stdin_open flag;
 *   (2) the EAGAIN write loops spun a core: they now poll() for POLLOUT; (3) pty_op itself had no parent-death signal and ignored SIGTERM/SIGHUP (the
 *   child was orphaned): SIGTERM/SIGHUP now hang up the child and exit; (4) resize had no usable path from a manager: --size-file + SIGUSR1; (5) a signalled
 *   child returned 3: now 128+signal.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o pty_op pty_op.c -lutil
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#include <pty.h>

static volatile sig_atomic_t g_term = 0, g_winch = 0;
static void on_term(int s) { (void)s; g_term = 1; }
static void on_usr1(int s) { (void)s; g_winch = 1; }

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

/* write all of b[0..n) to fd (non-blocking): poll on EAGAIN. Returns 0, or -1 when the peer is gone. */
static int write_all(int fd, const char *b, ssize_t n) {
    ssize_t off = 0;
    while (off < n) {
        ssize_t w = write(fd, b + off, (size_t)(n - off));
        if (w < 0) {
            if (errno == EINTR) { if (g_term) return -1; continue; }
            if (errno == EAGAIN) { struct pollfd p = { fd, POLLOUT, 0 }; poll(&p, 1, 200); if (g_term) return -1; continue; }
            return -1;
        }
        off += w;
    }
    return 0;
}

static int status_code(int st) {
    if (WIFEXITED(st)) return WEXITSTATUS(st);
    if (WIFSIGNALED(st)) return 128 + WTERMSIG(st);
    return 3;
}

static void read_size(const char *path, int master) {
    FILE *f = fopen(path, "r");
    if (!f) return;
    int c = 0, r = 0;
    if (fscanf(f, "%d %d", &c, &r) == 2 && c >= 1 && r >= 1 && c <= 500 && r <= 200) resize_fd(master, c, r);
    fclose(f);
}

static int cmd_run(int cols, int rows, const char *size_file, char **argv) {
    int master = -1;
    struct winsize w;
    memset(&w, 0, sizeof w);
    w.ws_col = (unsigned short)cols;
    w.ws_row = (unsigned short)rows;
    pid_t kid = forkpty(&master, NULL, NULL, &w);
    if (kid < 0) { perror("forkpty"); return 3; }
    if (kid == 0) {
        prctl(PR_SET_PDEATHSIG, SIGHUP);
        execvp(argv[0], argv);
        perror("exec");
        _exit(127);
    }
    /* parent: die with our caller, hang up the child on SIGTERM/SIGHUP, resize on SIGUSR1 */
    prctl(PR_SET_PDEATHSIG, SIGTERM);
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_term;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);
    sa.sa_handler = on_usr1;
    sigaction(SIGUSR1, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);
    if (set_nb(master) || set_nb(0)) { kill(kid, SIGHUP); return 3; }
    int stdin_open = 1, rc = -1;
    while (!g_term) {
        if (g_winch) { g_winch = 0; if (size_file) read_size(size_file, master); }
        struct pollfd pf[2];
        int n = 0;
        pf[n].fd = master; pf[n].events = POLLIN; n++;
        if (stdin_open) { pf[n].fd = 0; pf[n].events = POLLIN; n++; }
        int pr = poll(pf, (nfds_t)n, 200);
        if (pr < 0 && errno != EINTR) break;
        if (pr > 0) {
            if (stdin_open && (pf[1].revents & (POLLIN | POLLHUP))) {
                char b[4096];
                ssize_t r = read(0, b, sizeof b);
                if (r > 0) { if (write_all(master, b, r)) break; }
                else if (r == 0) stdin_open = 0;
                else if (errno != EAGAIN && errno != EINTR) stdin_open = 0;
            }
            if (pf[0].revents & (POLLIN | POLLHUP | POLLERR)) {
                char b[4096];
                ssize_t r = read(master, b, sizeof b);
                if (r > 0) { if (write_all(1, b, r)) break; }
                else if (r == 0 || (r < 0 && errno == EIO)) { /* slave closed: child is done */
                    int st = 0;
                    waitpid(kid, &st, 0);
                    rc = status_code(st);
                    break;
                }
            }
        }
        int st = 0;
        if (waitpid(kid, &st, WNOHANG) == kid) {
            char b[4096];
            ssize_t r;
            while ((r = read(master, b, sizeof b)) > 0) write_all(1, b, r);
            rc = status_code(st);
            break;
        }
    }
    if (rc < 0) { /* told to stop (or the output side broke): hang the child up and reap it */
        kill(kid, SIGHUP);
        int st = 0;
        waitpid(kid, &st, 0);
        rc = status_code(st);
    }
    close(master);
    return rc;
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: pty_op run <cols> <rows> [--size-file F] -- <argv...>\n       pty_op resize <cols> <rows>\n"); return 2; }
    if (!strcmp(argv[1], "resize")) {
        if (argc != 4) return 2;
        return cmd_resize(atoi(argv[2]), atoi(argv[3]));
    }
    if (!strcmp(argv[1], "run")) {
        if (argc < 6) { fprintf(stderr, "usage: pty_op run <cols> <rows> [--size-file F] -- <argv...>\n"); return 2; }
        int cols = atoi(argv[2]), rows = atoi(argv[3]);
        if (cols < 1 || rows < 1 || cols > 500 || rows > 200) return 2;
        int i = 4;
        const char *sf = NULL;
        if (!strcmp(argv[i], "--size-file")) { if (i + 1 >= argc) return 2; sf = argv[i + 1]; i += 2; }
        if (i >= argc || strcmp(argv[i], "--")) { fprintf(stderr, "usage: pty_op run <cols> <rows> [--size-file F] -- <argv...>\n"); return 2; }
        i++;
        if (i >= argc) return 2;
        return cmd_run(cols, rows, sf, argv + i);
    }
    fprintf(stderr, "usage: pty_op run <cols> <rows> [--size-file F] -- <argv...>\n       pty_op resize <cols> <rows>\n");
    return 2;
}
