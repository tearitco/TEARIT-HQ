/* house_posix_more.h - the second layer of the Windows shim (2026-12-24), included after khtpm_win_compat_prelude.h by the harness's gcc front (win_gcc_op.c).
 * The taskbar build does not use it. Implemented in ../../house_posix_more_win.c.
 * fork(): Windows cannot copy a process. Here the CHILD branch runs first, inside the caller, until it reaches exec or _exit; then the program is started, files, folder and
 * environment are put back, and fork() returns a second time with the pid. This is what vfork() allows, and it covers the house pattern "fork, dup2, exec, _exit(127)".
 * It does NOT cover a child that keeps running beside its parent without exec (a daemon made by fork alone), and a variable the child branch changes stays changed. */
#ifndef HOUSE_POSIX_MORE_H
#define HOUSE_POSIX_MORE_H
/* windows.h claims these as macros; Linux C uses them as names */
#undef FAR
#undef NEAR
#undef near
#undef far
#undef small
#undef hyper
#undef IN
#undef OUT
#undef OPTIONAL
#undef ERROR
#undef DELETE
#undef interface
#undef min
#undef max
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <setjmp.h>
#include <fcntl.h>
#include <io.h>
#include <process.h>
#include <unistd.h>
#include <direct.h>
#include <dirent.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <poll.h>
#undef PATH_MAX
#define PATH_MAX 4096
#ifndef NAME_MAX
#define NAME_MAX 255
#endif

/* ---- processes */
struct house_jmp { jmp_buf jb; };
void house_fork_enter(void); struct house_jmp *house_fork_top(void); int house_fork_result(void);
#undef fork
#define fork() (house_fork_enter(), _setjmp(house_fork_top()->jb, NULL) == 0 ? 0 : house_fork_result())
#define vfork() fork()
void house__exit(int code) __attribute__((noreturn)); void house_exit(int code) __attribute__((noreturn));
#define _exit(c) house__exit(c)
#define _Exit(c) house__exit(c)
#define exit(c) house_exit(c)
int house_execv(const char *path, char *const av[]); int house_execvp(const char *path, char *const av[]); int house_execve(const char *path, char *const av[], char *const env[]);
int house_execl(int search, const char *path, const char *a0, ...);
#define execv house_execv
#define execvp house_execvp
#define execve house_execve
#define execvpe house_execve
#define execl(...) house_execl(0, __VA_ARGS__)
#define execlp(...) house_execl(1, __VA_ARGS__)
extern char **house_environ(void);
#undef WIFEXITED
#undef WEXITSTATUS
#undef WIFSIGNALED
#undef WTERMSIG
#undef WIFSTOPPED
#undef WCOREDUMP
#define WIFEXITED(s) (((s) & 0x7f) == 0)
#define WEXITSTATUS(s) (((s) >> 8) & 0xff)
#define WIFSIGNALED(s) (((s) & 0x7f) != 0)
#define WTERMSIG(s) ((s) & 0x7f)
#define WIFSTOPPED(s) 0
#define WCOREDUMP(s) 0
int house_waitpid(int pid, int *status, int options);
#define waitpid house_waitpid
#define wait(st) house_waitpid(-1, (st), 0)
int house_kill(int pid, int sig);
#define kill house_kill
#define killpg(p, s) house_kill(-(p), (s))
int house_setpgid(int pid, int pgid); int house_setsid(void);
#define setpgid house_setpgid
#define setsid house_setsid
#define getpgid(p) (p)
#define getpgrp() getpid()
int house_system(const char *cmd); FILE *house_popen(const char *cmd, const char *mode); int house_pclose(FILE *f);      /* through sh, as on Linux, not cmd.exe */
#define system house_system
#undef popen
#undef pclose
#define popen house_popen
#define pclose house_pclose

/* ---- signals */
#ifndef SIGQUIT
#define SIGQUIT 3
#endif
#ifndef SIGBUS
#define SIGBUS 7
#endif
#ifndef SIGUSR1
#define SIGUSR1 10
#endif
#ifndef SIGUSR2
#define SIGUSR2 12
#endif
#ifndef SIGALRM
#define SIGALRM 14
#endif
#ifndef SIGCHLD
#define SIGCHLD 17
#endif
#ifndef SA_RESTART
#define SA_RESTART 0x10000000
#endif
#define sigemptyset(s) (*(s) = 0, 0)
typedef void (*house_sigfn)(int);
house_sigfn house_signal(int sig, house_sigfn fn);
#define signal house_signal
int house_signal3(int sig, void (*fn)(int, siginfo_t *, void *));      /* a handler with SA_SIGINFO; who sent the signal is not known, si_pid is 0 */
static inline int house_sigaction(int s, const struct sigaction *a, struct sigaction *o) {
    if (o) memset(o, 0, sizeof *o);
    if (!a) return 0;
    if (a->sa_flags & SA_SIGINFO) return house_signal3(s, a->sa_sigaction);
    return house_signal(s, a->sa_handler) == SIG_ERR ? -1 : 0;
}
#define sigaction(s, a, o) house_sigaction((s), (a), (o))
unsigned alarm(unsigned secs);

/* ---- files */
#ifndef O_CLOEXEC
#define O_CLOEXEC _O_NOINHERIT
#endif
#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0
#endif
#ifndef O_DIRECTORY
#define O_DIRECTORY 0
#endif
#ifndef F_GETFL
#define F_GETFL 3
#define F_SETFL 4
#endif
#ifndef S_ISLNK
#define S_ISLNK(m) (((m) & 0170000) == 0120000)
#endif
#ifndef O_SYNC
#define O_SYNC 0
#endif
#ifndef O_NONBLOCK
#define O_NONBLOCK 0x8000000
#endif
int house_open(const char *path, int flags, ...); FILE *house_fopen(const char *path, const char *mode); FILE *house_freopen(const char *path, const char *mode, FILE *f);      /* /dev/null, /dev/stdin, /tmp/... */
#define open house_open
#define fopen house_fopen
#define freopen house_freopen
int house_stat(const char *p, struct khtpm_stat *s);      /* with nanoseconds, and x bits on .+x files and scripts */
#define khtpm_stat(p, s) house_stat((p), (s))
int house_lstat(const char *path, struct khtpm_stat *s);
#define lstat(p, s) house_lstat((p), (s))
int house_access(const char *p, int mode);
#define access house_access
int house_fstat(int fd, struct khtpm_stat *s); ssize_t house_readlink(const char *p, char *buf, size_t n);      /* /proc/<pid>/exe and cwd, and symbolic links; EINVAL for anything else */
#define khtpm_fstat(f, s) house_fstat((f), (s))
#define readlink house_readlink
#define fdatasync(fd) fsync(fd)
int house_getppid(void);
#undef getppid
#define getppid() house_getppid()
ssize_t house_pread(int fd, void *b, size_t n, long long off); ssize_t house_pwrite(int fd, const void *b, size_t n, long long off);
#define pread house_pread
#define pwrite house_pwrite
ssize_t house_read(int fd, void *b, size_t n); ssize_t house_write(int fd, const void *b, size_t n); int house_close(int fd); int house_fcntl(int fd, int cmd, ...); int house_poll(struct pollfd *p, unsigned long n, int ms);
#define read house_read
#define write house_write
#define close house_close
#define fcntl house_fcntl
struct flock { short l_type, l_whence; long long l_start, l_len; int l_pid; };
#define F_GETLK 5
#define F_SETLK 6
#define F_SETLKW 7
#define F_RDLCK 0
#define F_WRLCK 1
#define F_UNLCK 2
#define asprintf __mingw_asprintf      /* MinGW shows them only when _GNU_SOURCE is set before the first header */
#define vasprintf __mingw_vasprintf
#define poll house_poll
typedef unsigned long nfds_t;
#define POLLNVAL 0x020
char *house_realpath(const char *path, char *out);      /* with / between folders; fails on a missing file, as on Linux */
#define realpath house_realpath
char *house_getcwd(char *buf, size_t n);
#define getcwd house_getcwd
int house_rename(const char *a, const char *b); int house_mkdir(const char *p); int house_rmdir(const char *p); int house_chdir(const char *p); int house_remove(const char *p); int house_chmod(const char *p, int m);
#undef rename
#define rename house_rename
#undef mkdir
#define mkdir(p, m) ((void)(m), house_mkdir(p))
#define rmdir house_rmdir
#define chdir house_chdir
#define remove house_remove
#define chmod house_chmod
int house_unlink(const char *p);      /* also a read-only file */
#define unlink house_unlink
int symlink(const char *target, const char *linkpath);
char *mkdtemp(char *tmpl);

/* ---- text and time */
ssize_t getline(char **line, size_t *cap, FILE *f); ssize_t getdelim(char **line, size_t *cap, int delim, FILE *f);
char *strcasestr(const char *hay, const char *needle); char *strsep(char **s, const char *delim); char *strndup(const char *s, size_t n); void *memmem(const void *h, size_t hn, const void *n, size_t nn);
char *stpcpy(char *d, const char *s); char *strptime(const char *s, const char *fmt, struct tm *tm);
struct tm *house_gmtime_r(const time_t *t, struct tm *out); time_t house_timegm(struct tm *tm);
#undef gmtime_r
#define gmtime_r house_gmtime_r
#define timegm house_timegm
#ifndef _SC_NPROCESSORS_ONLN
#define _SC_NPROCESSORS_ONLN 84
#define _SC_NPROCESSORS_CONF 83
#define _SC_PAGESIZE 30
#define _SC_CLK_TCK 2
#endif
long sysconf(int name);
#define getuid() 1000
#define geteuid() 1000
#define getgid() 1000
/* glibc lets a program point stdout at another stream; MinGW's stdout is not a variable */
#include <stdio.h>
extern FILE *house_stdout;
#undef stdout
#define stdout house_stdout
#define printf(...) fprintf(house_stdout, __VA_ARGS__)
#define vprintf(f, a) vfprintf(house_stdout, (f), (a))
#define puts(s) (fputs((s), house_stdout) < 0 ? EOF : fputc('\n', house_stdout))
#undef putchar
#define putchar(c) fputc((c), house_stdout)
#define HOUSE_MORE_WANT_DUP 1      /* see house_hide.h */
#endif
