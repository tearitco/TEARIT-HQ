/* win-compat/more/house_hide.h - included before everything else by the harness's gcc front (2026-12-24). MinGW's io.h, which the preludes need, declares dup(), so a program that never asks for
 * <unistd.h> and has its own dup() did not compile. The declaration is kept out of the way here and given back by more/unistd.h. */
#ifndef HOUSE_HIDE_H
#define HOUSE_HIDE_H
#define dup house_hidden_dup
#include <io.h>
#include <process.h>
#include_next <unistd.h>
#undef dup
#endif
