/* file_wait_op: sleep until a file's SIZE differs from a known one, instead of polling it (2026-12-29, owner: lean CPU; six polling loops cost a third of a core).
 * Usage: file_wait_op <file> <known-size|-1> [max-seconds, default 30]. Prints the size now. Exit 0 = it differs (at once if it already does), 1 = still the same after max-seconds, 2 = usage.
 * Blocks in poll() on inotify of the folder, so an append, a rewrite and a rename-over all wake it; if inotify is not available it looks once a second. No writes.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o +x/file_wait_op.+x file_wait_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <poll.h>
#include <sys/stat.h>
#include <sys/inotify.h>
static long size_of(const char *p) { struct stat s; return stat(p, &s) ? -1 : (long)s.st_size; }
int main(int argc, char **argv) {
    if (argc < 3) { fputs("usage: file_wait_op <file> <known-size|-1> [max-seconds]\n", stderr); return 2; }
    const char *path = argv[1]; long known = atol(argv[2]), max = argc > 3 ? atol(argv[3]) : 30; char dir[4096]; snprintf(dir, sizeof dir, "%s", path);
    char *cut = strrchr(dir, '/'); if (cut) cut[cut == dir] = 0; else strcpy(dir, ".");
    int fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC); if (fd >= 0 && inotify_add_watch(fd, dir, IN_MODIFY | IN_CLOSE_WRITE | IN_MOVED_TO | IN_CREATE | IN_DELETE) < 0) { close(fd); fd = -1; }
    struct timespec t0, t; clock_gettime(CLOCK_MONOTONIC, &t0); long now = size_of(path);
    while (now == known) {
        clock_gettime(CLOCK_MONOTONIC, &t); long left = max * 1000 - ((t.tv_sec - t0.tv_sec) * 1000 + (t.tv_nsec - t0.tv_nsec) / 1000000); if (left <= 0) break;
        if (fd < 0 && left > 1000) left = 1000;
        struct pollfd p = { fd, POLLIN, 0 }; if (poll(&p, fd >= 0, (int)left) > 0) { char b[4096]; while (read(fd, b, sizeof b) > 0) { } }
        now = size_of(path);
    }
    printf("%ld\n", now); return now == known;
}
