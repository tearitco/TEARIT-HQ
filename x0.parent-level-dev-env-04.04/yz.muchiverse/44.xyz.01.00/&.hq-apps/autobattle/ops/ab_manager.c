/* ab_manager.c - <module> loop: argv = <house_root> <package_dir>. Every 200 ms it runs `ab_op tick <pkg>` as a child
 * process (exec/CreateProcess, no shared code), which advances the sim and republishes state/ui.txt for the renderer.
 * Quits when the renderer closes (it SIGTERMs/kills the module). Start state: auto-picks terumon red if none exists. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
static int run(const char *exe, const char *verb, const char *x, const char *y, const char *pkg) {
    char cmd[3000]; snprintf(cmd, sizeof cmd, "\"%s\" %s %s %s \"%s\"", exe, verb, x, y, pkg);
    STARTUPINFOA si; PROCESS_INFORMATION pi; ZeroMemory(&si, sizeof si); si.cb = sizeof si;
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) return -1;
    WaitForSingleObject(pi.hProcess, 5000); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); return 0;
}
#define SLEEP_MS(m) Sleep(m)
#else
#include <unistd.h>
#include <sys/wait.h>
static int run(const char *exe, const char *verb, const char *x, const char *y, const char *pkg) {
    pid_t p = fork(); if (p < 0) return -1;
    if (p == 0) { execl(exe, exe, verb, x, y, pkg, (char *)NULL); _exit(127); }
    int st; waitpid(p, &st, 0); return 0;
}
#define SLEEP_MS(m) usleep((m) * 1000)
#endif
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: ab_manager <house_root> <package_dir>\n"); return 2; }
    char exe[1100], game[1100]; const char *pkg = argv[2];
#ifdef _WIN32
    snprintf(exe, sizeof exe, "%s/ops/+x/ab_op.exe", pkg);
#else
    snprintf(exe, sizeof exe, "%s/ops/+x/ab_op.+x", pkg);
#endif
    snprintf(game, sizeof game, "%s/state/game.txt", pkg);
    FILE *f = fopen(game, "r"); if (f) fclose(f); else run(exe, "new", "terumon", "0", pkg);
    for (;;) { run(exe, "tick", "", "", pkg); SLEEP_MS(200); }
}
