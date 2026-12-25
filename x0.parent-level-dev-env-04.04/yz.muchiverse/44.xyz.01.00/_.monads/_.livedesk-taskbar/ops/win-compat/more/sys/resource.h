/* win-compat/more/sys/resource.h (2026-12-24): priorities and process times are real, limits are accepted and do nothing. In house_posix_more_win.c. */
#ifndef HOUSE_MORE_RESOURCE_H
#define HOUSE_MORE_RESOURCE_H
#include <sys/time.h>
#define PRIO_PROCESS 0
#define PRIO_PGRP 1
#define PRIO_USER 2
#define RUSAGE_SELF 0
#define RUSAGE_CHILDREN (-1)
#define RLIMIT_CPU 0
#define RLIMIT_FSIZE 1
#define RLIMIT_DATA 2
#define RLIMIT_STACK 3
#define RLIMIT_CORE 4
#define RLIMIT_NOFILE 7
#define RLIMIT_AS 9
#define RLIM_INFINITY (~0ull)
typedef unsigned long long rlim_t;
struct rlimit { rlim_t rlim_cur, rlim_max; };
struct rusage { struct timeval ru_utime, ru_stime; long ru_maxrss; };
int setpriority(int which, int who, int prio); int getpriority(int which, int who); int getrusage(int who, struct rusage *u);
#define setrlimit(r, l) ((void)(l), 0)
#define getrlimit(r, l) ((l)->rlim_cur = (l)->rlim_max = RLIM_INFINITY, 0)
#endif
