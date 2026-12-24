/* win-compat/more/sys/syscall.h - raw system calls (2026-12-24). Windows has none of them. The house uses one, the idle disk priority, which is a wish: it is answered with ENOSYS and the
 * job runs at normal disk priority. */
#ifndef HOUSE_MORE_SYSCALL_H
#define HOUSE_MORE_SYSCALL_H
#include <errno.h>
#define SYS_ioprio_set 251
#define syscall(...) (errno = 40, -1L)
#endif
