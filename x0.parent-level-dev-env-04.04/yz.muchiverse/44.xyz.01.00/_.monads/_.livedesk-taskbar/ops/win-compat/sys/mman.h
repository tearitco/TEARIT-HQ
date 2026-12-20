/* win-compat/sys/mman.h - <sys/mman.h> stub for Windows builds (2026-12-19).
 * MinGW-w64 ships no sys/mman.h. The house's one consumer,
 * _shared-lib/kh_state_notify.h, uses mmap/shm_open ONLY for its opt-in
 * STATE_BACKEND=shmem demo backend (default is file mode); every stub
 * here fails cleanly (shm_open -1, mmap MAP_FAILED) so that backend
 * simply never engages on Windows and callers fall back to file mode.
 * Implemented in khtpm_win_compat.c. WIN-COMPAT-RULE: platform only. */
#ifndef KHTPM_WINCOMPAT_SYS_MMAN_H
#define KHTPM_WINCOMPAT_SYS_MMAN_H
#include <stddef.h>
#include <sys/types.h>
#define PROT_READ  0x1
#define PROT_WRITE 0x2
#define PROT_EXEC  0x4
#define MAP_SHARED 0x01
#define MAP_PRIVATE 0x02
#define MAP_FAILED ((void *)-1)
int shm_open(const char *name, int oflag, ...);
int shm_unlink(const char *name);
void *mmap(void *addr, size_t length, int prot, int flags, int fd, off_t offset);
int munmap(void *addr, size_t length);
#endif
