/* dsr_clock.h - the desk's game time comes from the HOUSE game clock (&.widgits/livedesk-clock, lc_clock): its rate
 * moves time, its calendar writes the date. The desk has its own clock under <toy>/state, so the desktop's clocks are
 * never touched. The market ledger stays the record: one DAY row per game day the clock has passed. */
#ifndef DSR_CLOCK_H
#define DSR_CLOCK_H
#define DSR_EPOCH0 (740347LL * 86400000LL)      /* 2027-01-01 on the house calendar (epoch 0 = year 0) */

/* run one program with up to 6 arguments, keeping what it prints. 0 = it ran and succeeded. */
#ifdef _WIN32   /* Windows only: CreateProcess without a console window; Unix below is separate */
#include <windows.h>
static int dsr_run(const char *exe, const char *const *args, char *out, size_t osz) {
    char cmd[8192]; size_t o = (size_t)snprintf(cmd, sizeof cmd, "\"%s\"", exe);
    for (int i = 0; args[i] && o < sizeof cmd; i++) o += (size_t)snprintf(cmd + o, sizeof cmd - o, " \"%s\"", args[i]);
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE }; HANDLE rd, wr; if (!CreatePipe(&rd, &wr, &sa, 0)) return -1;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOA si; PROCESS_INFORMATION pi; memset(&si, 0, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = wr; si.hStdError = wr;
    BOOL ok = CreateProcessA(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi); CloseHandle(wr);
    if (!ok) { CloseHandle(rd); return -1; }
    size_t n = 0; char b[512]; DWORD got;
    while (ReadFile(rd, b, sizeof b, &got, NULL) && got) if (out && n + got < osz) { memcpy(out + n, b, got); n += got; }
    if (out && osz) out[n] = 0;
    DWORD rc = 1; WaitForSingleObject(pi.hProcess, 30000); GetExitCodeProcess(pi.hProcess, &rc);
    CloseHandle(rd); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); return (int)rc;
}
#else
static int dsr_run(const char *exe, const char *const *args, char *out, size_t osz) {
    char cmd[8192]; size_t o = (size_t)snprintf(cmd, sizeof cmd, "'%s'", exe);
    for (int i = 0; args[i] && o < sizeof cmd; i++) o += (size_t)snprintf(cmd + o, sizeof cmd - o, " '%s'", args[i]);
    FILE *p = popen(cmd, "r"); if (!p) return -1;
    size_t n = out && osz ? fread(out, 1, osz - 1, p) : 0; if (out && osz) out[n] = 0;
    return pclose(p);
}
#endif
#endif
