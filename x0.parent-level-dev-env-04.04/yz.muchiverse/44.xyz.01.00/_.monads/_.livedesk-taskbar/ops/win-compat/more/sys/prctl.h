/* win-compat/more/sys/prctl.h - "end me when my parent ends" (2026-12-24); every other option answers EINVAL */
#ifndef HOUSE_MORE_PRCTL_H
#define HOUSE_MORE_PRCTL_H
#define PR_SET_PDEATHSIG 1
#define PR_SET_NAME 15
int house_prctl(int option, unsigned long arg);
#define prctl(o, ...) house_prctl((o), (unsigned long)(uintptr_t)house_first(__VA_ARGS__, 0))
#define house_first(a, ...) (a)
#endif
