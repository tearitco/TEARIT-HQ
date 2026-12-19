/* win-compat/poll.h - <poll.h> shim for Windows builds (2026-12-19).
 * MinGW-w64 has no poll.h. The house's one poll() call site
 * (petslike_core.c shop-refresh pipe read with timeout) needs POLLIN on
 * a pipe fd; sockets take the WSAPoll path. Implemented in
 * khtpm_win_compat.c. WIN-COMPAT-RULE: platform only, no design logic. */
#ifndef KHTPM_WINCOMPAT_POLL_H
#define KHTPM_WINCOMPAT_POLL_H
struct pollfd { int fd; short events; short revents; };
#define POLLIN  0x001
#define POLLOUT 0x004
#define POLLERR 0x008
#define POLLHUP 0x010
int poll(struct pollfd *fds, unsigned long nfds, int timeout);
#endif
