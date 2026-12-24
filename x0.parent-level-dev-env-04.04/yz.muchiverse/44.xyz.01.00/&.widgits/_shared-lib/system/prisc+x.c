/* prisc+x.c - SHARED (yz.muchiverse/2.muchi-verse/shared-ops/, see
 * shared-ops-refactor-plan.txt for the why) - the pal VM itself, moved
 * here after confirming byte-identical copies across all 4 pal
 * projects (mutaclsym/zoo_0000/muchipal-editor-0.0/wsr-pal). Unlike
 * shared-ops/chtpm_parser_pal.c (a tracked FORK of real 1.TPMOS code we
 * deliberately keep minimal-diff against), this file is OUR OWN VM -
 * genuine fixes belong here directly, not worked around elsewhere
 * (direct user framing: "its better to change prisc+x... since prisc
 * is newer").
 *
 * REAL FIX (see chtpm-to-pal-layout-plan.txt §8's own interact+module
 * work): OP_READ_HISTORY's literal-path parsing used to capture ONLY
 * a destination register (rd), silently leaving the position/cursor
 * register (rs1) at its zero-initialized default - register 0, which
 * this VM's own main loop unconditionally resets to 0 every single
 * instruction (`regs[0] = 0`, RISC-V-style hardwired zero - confirmed
 * by reading this file's own main loop). Any literal-path
 * `read_history` call would therefore re-fseek to byte 0 and re-read
 * only the very first entry, forever - permanently broken incremental
 * reads. Fixed by adding a real 3-argument form,
 * `read_history <path> xD, xS` (path, destination register, AND a
 * genuine position register), parsed BEFORE the old 1-register
 * fallback so it only ever activates for scripts that actually use it -
 * every existing pal script's own `read_history xD, xS` (no path) is
 * untouched, byte-for-byte the same parse path as before. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#include <signal.h>
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#include <process.h>
#include <io.h>
#include <fcntl.h>
#include <stdarg.h>
#define usleep(us) Sleep((us)/1000)
#define REALPATH(path, resolved) _fullpath(resolved, path, 4096)
#define SETENV(name, value, overwrite) _putenv_s(name, value)
/* WINDOWS FOLD-IN 2026-09-09 (from 014.wsr-pal + 01.muchi-pals-egg's own
 * long-standing local prisc+x.c — PRISC-X-FORK-CONSOLIDATION.md). MinGW
 * names popen/pclose with a leading underscore, and asprintf is only
 * present with _GNU_SOURCE. These make the custom-op dispatch below
 * COMPILE on Windows (it did not before). NOT Linux-testable here — the
 * whole block is #ifdef _WIN32, verified inert on Linux by re-A/B of
 * every converted project; needs a real MinGW build to confirm the
 * Windows path. */
#define popen  _popen
#define pclose _pclose
#ifndef asprintf
static int kh_prisc_asprintf(char **strp, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (n < 0) return -1;
    *strp = (char *)malloc((size_t)n + 1);
    if (!*strp) return -1;
    va_start(ap, fmt);
    vsnprintf(*strp, (size_t)n + 1, fmt, ap);
    va_end(ap);
    return n;
}
#define asprintf kh_prisc_asprintf
#endif
#else
#include <unistd.h>
#include <dirent.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <time.h>
#define REALPATH(path, resolved) realpath(path, resolved)
#define SETENV(name, value, overwrite) setenv(name, value, overwrite)
#endif
#include <sys/stat.h>

#ifndef _WIN32
/* RE-LANDED 2026-09-09 (was 3eeb5a25, reverted 4370fc13 only because it
 * did not fix a SEPARATE pc-hq focus bug — the hazard below is real and
 * the canonical now serves ~17 projects).
 *
 * exec_custom_op() used to run every `+x/` custom op via
 * popen(cmd,"r") + fgets-to-EOF + pclose(). If the child hangs, or any
 * descendant it spawns keeps the stdout write-end open, fgets() never
 * sees EOF and the ENTIRE single-threaded pal VM blocks forever
 * (observed live: prisc+x stuck in wchan=pipe_read, board frames frozen
 * ~80 s after launch, Interact keys landing in a queue nothing drains).
 * mutaclsym-neo's own game_dispatch.c run_op() avoids this exactly:
 * fork + child stdout/stderr -> /dev/null + execl + waitpid, no pipe.
 * This is that pattern PLUS a hard 4 s watchdog: a genuinely infinite
 * child gets its whole process group SIGKILLed and the pal loop
 * continues on the last good frame. Custom ops in this house all
 * communicate through files/receipts — their stdout is log chatter, so
 * dropping the pipe loses nothing. */
static void run_custom_bin(const char *cmd) {
    pid_t pid = fork();
    if (pid == 0) {
        setsid(); /* own process group so a timeout can kill the whole tree */
        int devnull = open("/dev/null", O_WRONLY);
        if (devnull >= 0) { dup2(devnull, 1); dup2(devnull, 2); if (devnull > 2) close(devnull); }
        execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
        _exit(127);
    }
    if (pid < 0) return;
    const int cap_ms = 4000, step_ms = 20;
    int waited = 0, status = 0;
    for (;;) {
        pid_t r = waitpid(pid, &status, WNOHANG);
        if (r == pid || r < 0) break;
        if (waited >= cap_ms) {
            kill(-pid, SIGKILL);
            waitpid(pid, &status, 0);
            break;
        }
        struct timespec ts = { 0, (long)step_ms * 1000000L };
        nanosleep(&ts, NULL);
        waited += step_ms;
    }
}
#endif

#ifdef _WIN32
/* REAL WIN FIX 2026-12-18: the Windows leg of exec_custom_op() below used
 * to build a POSIX single-quoted shell string ('<path>' <arg>) and hand it
 * to popen() - MinGW's _popen is cmd.exe, which does not parse single
 * quotes, so EVERY pal custom-op exec on Windows silently failed (the
 * board-viewer pal loop never ticked bv_dispatch; the board stayed frozen
 * on its boot frame while manual op runs worked). Same contract as
 * run_custom_bin() above - no pipe, child stdio to NUL, 4 s watchdog,
 * then the VM loop continues - via CreateProcessW. Custom ops in this
 * house communicate through files, so dropping the child's stdout (the
 * old popen leg echoed it to the VM's own stdout) loses nothing. */
static void run_custom_bin_win(const char *path, const char *arg) {
    char exe[4096];
    snprintf(exe, sizeof(exe), "%s", path ? path : "");
    size_t en = strlen(exe);
    if (en > 3 && strcmp(exe + en - 3, ".+x") == 0) {
        char alt[4096];
        snprintf(alt, sizeof(alt), "%.*s.exe", (int)(en - 3), exe);
        if (GetFileAttributesA(alt) != INVALID_FILE_ATTRIBUTES)
            snprintf(exe, sizeof(exe), "%s", alt);
    }
    char cl[8192] = "";
    const char *toks[2] = { exe, arg };
    for (int i = 0; i < 2; i++) {
        if (!toks[i]) continue;
        if (i) strncat(cl, " ", sizeof(cl) - strlen(cl) - 1);
        size_t o = strlen(cl);
        if (o + 2 < sizeof(cl)) cl[o++] = '"';
        for (const char *q = toks[i]; *q && o + 2 < sizeof(cl); q++) {
            if (*q == '"' || *q == '\\') cl[o++] = '\\';
            cl[o++] = *q;
        }
        if (o + 1 < sizeof(cl)) cl[o++] = '"';
        cl[o] = 0;
    }
    wchar_t wexe[4096], wcl[8192];
    MultiByteToWideChar(CP_UTF8, 0, exe, -1, wexe, 4096);
    MultiByteToWideChar(CP_UTF8, 0, cl, -1, wcl, 8192);
    HANDLE hn = CreateFileA("NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    STARTUPINFOW si; PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si)); si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = hn != INVALID_HANDLE_VALUE ? hn : NULL;
    si.hStdOutput = hn != INVALID_HANDLE_VALUE ? hn : NULL;
    si.hStdError = hn != INVALID_HANDLE_VALUE ? hn : NULL;
    ZeroMemory(&pi, sizeof(pi));
    BOOL ok = CreateProcessW(wexe, wcl, NULL, NULL, hn != INVALID_HANDLE_VALUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    if (hn != INVALID_HANDLE_VALUE) CloseHandle(hn);
    if (!ok) return;
    if (WaitForSingleObject(pi.hProcess, 4000) == WAIT_TIMEOUT) {
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 1000);
    }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
}

/* `exec` on Windows (2026-12-24). Two things differed from the fork branch: a target that is a shell script (the cmd_N.sh of every event page) was never run, because CreateProcess
 * only starts programs, and the VM went on without waiting, so two ops of one page ran at the same time. A file that starts with "#!" is now given to sh: the one on PATH, else the one
 * of Git for Windows; without either the script is skipped, as before. The wait ends after 30 s without stopping the child, so a program that stays open cannot hold the VM for ever. */
static int win_find(const char *name, char *out, DWORD n) { DWORD r = SearchPathA(NULL, name, ".exe", n, out, NULL); return r > 0 && r < n; }
static int win_find_sh(char *out, DWORD n) {
    if (win_find("sh", out, n)) return 1;
    if (win_find("git", out, n))
        for (int up = 0; up < 4; up++) {
            char t[4096], *s = strrchr(out, '\\');
            if (!s) break;
            *s = 0; snprintf(t, sizeof t, "%s\\usr\\bin\\sh.exe", out);
            if (GetFileAttributesA(t) != INVALID_FILE_ATTRIBUTES) { snprintf(out, n, "%s", t); return 1; }
        }
    return 0;
}
static size_t win_arg(char *o, size_t n, size_t cap, const char *a) {      /* one argument, quoted for the C runtime */
    size_t bs = 0;
    if (n + 4 >= cap) return n;
    if (n) o[n++] = ' ';
    o[n++] = '"';
    for (; *a && n + bs * 2 + 6 < cap; a++) {
        if (*a == '\\') { bs++; o[n++] = '\\'; continue; }
        if (*a == '"') { while (bs--) o[n++] = '\\'; o[n++] = '\\'; }
        bs = 0; o[n++] = *a;
    }
    while (bs-- && n + 2 < cap) o[n++] = '\\';
    o[n++] = '"'; o[n] = 0;
    return n;
}
static int win_wide(const char *a, wchar_t *w, int n) { return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, a, -1, w, n) || MultiByteToWideChar(CP_ACP, 0, a, -1, w, n); }
static void run_exec_win(const char *target, char *const av[]) {
    static char cl[8192]; static wchar_t wcl[8192]; char exe[4096]; wchar_t wexe[4096]; size_t n = 0; char m[2] = ""; FILE *f; SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    STARTUPINFOW si; PROCESS_INFORMATION pi; HANDLE nul;
    snprintf(exe, sizeof exe, "%s", target);
    if ((f = fopen(target, "rb"))) { if (fread(m, 1, 2, f) != 2) m[0] = 0; fclose(f); }
    if (m[0] == '#' && m[1] == '!') { if (!win_find_sh(exe, sizeof exe)) return; n = win_arg(cl, n, sizeof cl, "sh"); }
    for (int k = 0; av[k]; k++) n = win_arg(cl, n, sizeof cl, av[k]);
    if (!win_wide(exe, wexe, 4096) || !win_wide(cl, wcl, 8192)) return;
    nul = CreateFileA("NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
    if (nul == INVALID_HANDLE_VALUE) return;
    memset(&si, 0, sizeof si); memset(&pi, 0, sizeof pi); si.cb = sizeof si; si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE); si.hStdOutput = si.hStdError = nul;
    if (CreateProcessW(wexe, wcl, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) { WaitForSingleObject(pi.hProcess, 30000); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
    CloseHandle(nul);
}
#endif

#ifndef MAX_PATH
#define MAX_PATH 4096
#endif

/* mutaclsym patch: world/map-aware piece state resolution, per
 * !.world_architecture+1=rusindol.txt sec. 3 resolution order:
 *   1. world_<id>/map_<id>/<piece_id>/state.txt (canonical, scanned)
 *   2. root/global fallback: pieces/<piece_id>/state.txt
 * Upstream prisc+x only ever did (2). Windows build keeps upstream
 * behavior (no dirent.h there) rather than growing a second codepath. */
static int resolve_piece_state_path(const char *proj_root, const char *proj_id,
                                     const char *piece_id, char *out, size_t out_sz) {
#ifndef _WIN32
    /* Headroom beyond MAX_PATH so gcc can prove these concatenations
     * (proj_root/proj_id, then a dirent name, then another dirent name
     * plus piece_id) can't truncate, instead of just happening not to. */
    char pieces_dir[MAX_PATH + 512];
    if (proj_root && proj_id)
        snprintf(pieces_dir, sizeof(pieces_dir), "%s/projects/%s/pieces", proj_root, proj_id);
    else
        snprintf(pieces_dir, sizeof(pieces_dir), "projects/template/pieces");

    DIR *worlds = opendir(pieces_dir);
    if (worlds) {
        struct dirent *w;
        while ((w = readdir(worlds)) != NULL) {
            if (strncmp(w->d_name, "world_", 6) != 0) continue;
            char maps_dir[MAX_PATH + 768];
            snprintf(maps_dir, sizeof(maps_dir), "%s/%s", pieces_dir, w->d_name);
            DIR *maps = opendir(maps_dir);
            if (!maps) continue;
            struct dirent *m;
            while ((m = readdir(maps)) != NULL) {
                if (strncmp(m->d_name, "map_", 4) != 0) continue;
                char candidate[MAX_PATH + 1024];
                /* piece_id/out_sz are caller-supplied and unbounded from
                 * gcc's static view, so -Wformat-truncation can't be
                 * fully satisfied by sizing alone here; snprintf already
                 * truncates safely (null-terminated, no overflow) in the
                 * extreme case, so the warning is suppressed narrowly
                 * rather than restructuring a vendored VM's control flow. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-truncation"
                snprintf(candidate, sizeof(candidate), "%s/%s/%s/state.txt",
                         maps_dir, m->d_name, piece_id);
                struct stat st;
                if (stat(candidate, &st) == 0) {
                    closedir(maps);
                    closedir(worlds);
                    snprintf(out, out_sz, "%s", candidate);
                    return 1;
                }
#pragma GCC diagnostic pop
            }
            closedir(maps);
        }
        closedir(worlds);
    }
#endif
    /* Fallback: flat root pieces dir (matches upstream behavior). */
    if (proj_root && proj_id)
        snprintf(out, out_sz, "%s/projects/%s/pieces/%s/state.txt", proj_root, proj_id, piece_id);
    else
        snprintf(out, out_sz, "projects/template/pieces/%s/state.txt", piece_id);
    return 0;
}

void handle_sigint(int sig) {
    (void)sig;
    _exit(130);  /* Immediate exit, no cleanup */
}

#define MAX_INST 1024
#define MAX_LABELS 128
#define MAX_VARS 256
#define MAX_OPS 64
#define MAX_INCLUDES 16
#ifndef MAX_PATH
#define MAX_PATH 4096
#endif
#define MEM_SIZE 4096
#define STRING_POOL_START 0xF00

/* STRING SUPPORT (2026-09-03, backwards-compatible extension). The VM
 * gains a bank of string registers s0..s15 and a set of s* opcodes so a
 * .pal can read line content, format it, and write a text file - which
 * plain integer ecall could not do. Every addition here is additive:
 * the s* opcodes are new strcmp() branches in parse_line(), new cases
 * in the executor, sregs[] is a separate zero-initialised array no
 * existing op touches, and the OpBase enum values below are APPENDED so
 * every prior value is unchanged. A .pal that never mentions an s*
 * mnemonic runs byte-for-byte as before. See string-ops.md. */
#define NUM_SREGS 32
#define SREG_SZ   4096

typedef enum { OP_ADDI, OP_BEQ, OP_BNE, OP_LW, OP_SW, OP_JALR, OP_J, OP_HALT, OP_CUSTOM, OP_READ_HISTORY, OP_EXEC, OP_HIT_FRAME, OP_READ_STATE, OP_READ_ACTIVE_TARGET, OP_READ_ENV_KEY, OP_SLEEP, OP_READ_LAYOUT, OP_READ_POS, OP_ECALL,
    OP_SLIT, OP_SCPY, OP_SAPPEND, OP_SGETENV, OP_SFMT, OP_SREAD, OP_SSPLIT,
    OP_SFIND, OP_SLEN, OP_SFOPEN, OP_SFAPPEND, OP_SWRITE, OP_SFCLOSE,
    OP_SBEQ, OP_SBNE, OP_STRIM, OP_SATOI } OpBase;

typedef struct {
    OpBase op;
    int rd, rs1, rs2, imm;
    char label_ref[32];
    char custom_name[32];
    char literal_arg[1024];
    char literal_arg2[1024];
    char exec_extra[1024];  /* exec: every literal token after the first two (space-separated, so no token may contain a space); see the exec parser */
    /* string-op operands (dest + up to 3 source string regs). Unused
     * by every non-s* opcode; memset to 0 with the rest of Inst. */
    int sd, ss1, ss2, ss3;
    char sfmt_toks[8][8];   /* sfmt arg list, each "xN" or "sN" */
    int  sfmt_n;
} Inst;

typedef struct {
    char name[32];
    int addr;
} Label;

typedef struct {
    char name[32];
    int addr;
    char type[16];
    int value;
    int size;
} Variable;

typedef struct {
    char name[32];
    char type[16];
    char handler[256];
    char desc[128];
} CustomOp;

int32_t regs[16] = {0};
int32_t mem[MEM_SIZE] = {0};
char sregs[NUM_SREGS][SREG_SZ];   /* string registers s0..s15, zero-init */

/* "s3" -> 3, anything else -> -1. Tolerates a leading space. */
static int sreg_idx(const char *tok) {
    while (*tok == ' ' || *tok == '\t') tok++;
    int n = -1;
    if (sscanf(tok, "s%d", &n) == 1 && n >= 0 && n < NUM_SREGS) return n;
    return -1;
}

Inst program[MAX_INST];
Label labels[MAX_LABELS];
Variable variables[MAX_VARS];
CustomOp custom_ops[MAX_OPS];
int label_count = 0, inst_count = 0, var_count = 0, op_count = 0;
int next_var_addr = 0;
char included_files[MAX_INCLUDES][64];
int include_count = 0;
/* REAL, merged from mutaclysm's own prisc+x.c (2026-08-17, final
 * parser-consolidation pass, legacy-shared-fix.md §3.10) - real
 * enhancement (not a bug fix), deliberately deferred in the first merge
 * pass (§3.8 item 4). Dir of the program file argv[1]; relative exec
 * targets resolve against it. */
char g_pal_dir[MAX_PATH] = "";

int find_custom_op(const char *name);

void trim(char *str) {
    char *start = str, *end;
    while (isspace(*start)) start++;
    end = start + strlen(start) - 1;
    while (end > start && isspace(*end)) end--;
    end[1] = '\0';
    memmove(str, start, strlen(start) + 1);
}

int is_included(const char *path) {
    for (int i = 0; i < include_count; i++)
        if (strcmp(included_files[i], path) == 0) return 1;
    return 0;
}

void add_variable(const char *name, const char *type, const char *value_str) {
    if (var_count >= MAX_VARS) return;
    Variable *v = &variables[var_count++];
    strncpy(v->name, name, 31);
    strncpy(v->type, type, 15);
    v->addr = next_var_addr;
    
    if (strcmp(type, "int") == 0) {
        v->value = atoi(value_str);
        v->size = 1;
        mem[next_var_addr++] = v->value;
    } else if (strcmp(type, "char") == 0 || strcmp(type, "string") == 0) {
        char *p = strchr(value_str, '"');
        if (p) {
            p++;
            char *end = strchr(p, '"');
            if (end) *end = '\0';
            v->value = STRING_POOL_START + var_count;
            v->size = 1;
            mem[STRING_POOL_START + var_count] = (int32_t)(uintptr_t)p;
            next_var_addr = STRING_POOL_START + 1;
        }
    } else if (strcmp(type, "array") == 0) {
        v->size = 0;
        char *copy = strdup(value_str);
        char *tok = strtok(copy, ",");
        while (tok && v->size < 16) {
            mem[next_var_addr + v->size] = atoi(tok);
            v->size++;
            tok = strtok(NULL, ",");
        }
        free(copy);
        next_var_addr += v->size;
    }
}

int find_variable(const char *name) {
    for (int i = 0; i < var_count; i++)
        if (strcmp(variables[i].name, name) == 0) return i;
    return -1;
}

void add_custom_op(const char *name, const char *type, const char *handler, const char *desc) {
    int existing = find_custom_op(name);
    CustomOp *c;
    if (existing >= 0) {
        c = &custom_ops[existing];
    } else {
        if (op_count >= MAX_OPS) return;
        c = &custom_ops[op_count++];
    }
    strncpy(c->name, name, 31);
    strncpy(c->type, type, 15);
    strncpy(c->handler, handler, 255);
    strncpy(c->desc, desc, 127);
}

int find_custom_op(const char *name) {
    for (int i = 0; i < op_count; i++)
        if (strcmp(custom_ops[i].name, name) == 0) return i;
    return -1;
}

void parse_ops_file(const char *path) {
    if (is_included(path)) return;
    strncpy(included_files[include_count++], path, 63);
    
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "[Prisc Error] Could not open ops file: %s\n", path);
        return;
    }
    
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        trim(line);
        if (line[0] == '#' || line[0] == '\0') continue;
        
        if (strncmp(line, "#include", 8) == 0) {
            char inc_path[64];
            if (sscanf(line + 8, " \"%63[^\"]\"", inc_path) == 1) {
                parse_ops_file(inc_path);
            }
            continue;
        }
        
        char name[32], type[16], handler[256], desc[128] = "";
        char *brace = strchr(line, '{');
        if (brace) {
            *brace = '\0';
            strncpy(desc, brace + 1, 126);
            char *end = strchr(desc, '}');
            if (end) *end = '\0';
        }
        
        if (sscanf(line, "%31s %15s %255s", name, type, handler) >= 3) {
            /* If path was truncated by sscanf, try a more robust approach */
            char *h_start = strstr(line, type) + strlen(type);
            while (*h_start == ' ' || *h_start == '\t') h_start++;
            char *h_end = h_start;
            while (*h_end && !isspace((unsigned char)*h_end) && *h_end != '{') h_end++;
            int h_len = h_end - h_start;
            if (h_len > 0 && h_len < 256) {
                strncpy(handler, h_start, h_len);
                handler[h_len] = '\0';
            }
            // fprintf(stderr, "[Prisc Debug] Parsed Op: %s -> %s\n", name, handler);
            add_custom_op(name, type, handler, desc);
        }
    }
    fclose(f);
}

int parse_vars_line(char *line) {
    trim(line);
    if (line[0] == '#' || line[0] == '\0') return 0;
    if (strncmp(line, "#include", 8) == 0) return 0;
    
    char name[32], type[16], value[128];
    if (sscanf(line, "%31s %15s %127[^\n]", name, type, value) == 3) {
        add_variable(name, type, value);
        return 1;
    }
    return 0;
}

int is_variable_line(char *line) {
    char trimmed[128];
    strncpy(trimmed, line, 127);
    trim(trimmed);
    if (trimmed[0] == '#' || trimmed[0] == '\0') return 0;
    if (strncmp(trimmed, "#include", 8) == 0) return 0;
    
    char name[32], type[16], value[128];
    if (sscanf(trimmed, "%31s %15s %127[^\n]", name, type, value) == 3) {
        if (strcmp(type, "int") == 0 || strcmp(type, "char") == 0 || 
            strcmp(type, "string") == 0 || strcmp(type, "array") == 0) {
            return 1;
        }
    }
    return 0;
}

void parse_line(char *line, int pass) {
    /* REAL FIX (merged from mutaclysm's own prisc+x.c, 2026-08-06 origin,
     * "RUN_METHOD:Read never actually reached dispatch.sh, no matter how
     * long I waited"): original[128] silently truncated any "exec <path>"
     * (or any op taking a literal path argument) whose full line exceeded
     * 127 bytes - which is EVERY real absolute path in this house, since
     * directory names here are routinely emoji-heavy (4+ UTF-8 bytes
     * each). 1024 is safe headroom for real paths in this codebase. */
    char original[1024];
    strncpy(original, line, sizeof(original) - 1);
    original[sizeof(original) - 1] = '\0';

    /* Strip a TRAILING `#` comment (assembly convention, so a .pal can
     * be annotated line by line) - quote-aware (a `#` inside a "..."
     * literal survives) and only when real content precedes it, so a
     * full-line `#` comment and `#include` are left for the checks
     * below. Applied to both `line` and `original` so every downstream
     * parse sees clean text. */
    for (int _pass = 0; _pass < 2; _pass++) {
        char *buf = _pass == 0 ? line : original;
        int inq = 0, seen = 0;
        for (char *c = buf; *c; c++) {
            if (*c == '"') { inq = !inq; seen = 1; }
            else if (*c == '#' && !inq && seen) { *c = '\0'; break; }
            else if (!isspace((unsigned char)*c)) seen = 1;
        }
    }

    trim(line);

    if (line[0] == '#' || line[0] == '\0') return;
    if (strncmp(line, "#include", 8) == 0) return;
    if (is_variable_line(line)) return;
    
    char part[32], *p = line;
    if (sscanf(p, "%s", part) != 1) return;
    
    if (part[strlen(part) - 1] == ':') {
        if (pass == 1) {
            part[strlen(part) - 1] = '\0';
            strcpy(labels[label_count].name, part);
            labels[label_count++].addr = inst_count;
        }
        return;
    }
    
    if (pass == 2) {
        Inst *i = &program[inst_count];
        memset(i, 0, sizeof(Inst));
        
        int op_idx = find_custom_op(part);
        if (op_idx >= 0) {
            i->op = OP_CUSTOM;
            strcpy(i->custom_name, part);
            
            /* Parse arguments: layout_op x2, x1 (rd, menu_id) or move_player x1 */
            char *args = strstr(original, part) + strlen(part);
            while (*args == ' ' || *args == '\t') args++;
            
            char arg_copy[64];
            strncpy(arg_copy, args, 63);
            arg_copy[63] = '\0';
            
            /* Check for comma-separated args (rd, rs1) */
            char *comma = strchr(arg_copy, ',');
            if (comma && strcmp(i->custom_name, "layout_op") == 0) {
                /* layout_op rd, menu_id */
                *comma = '\0';
                trim(arg_copy);
                int reg;
                if (sscanf(arg_copy, "x%d", &reg) == 1) {
                    i->rd = reg;
                }
                
                /* Parse second arg (menu_id) */
                char *arg2 = comma + 1;
                while (*arg2 == ' ' || *arg2 == '\t') arg2++;
                char arg2_copy[64];
                strncpy(arg2_copy, arg2, 63);
                char *c = strchr(arg2_copy, ' ');
                if (c) *c = '\0';
                c = strchr(arg2_copy, '\n');
                if (c) *c = '\0';
                trim(arg2_copy);
                
                if (sscanf(arg2_copy, "x%d", &reg) == 1) {
                    i->rs1 = reg;
                }
            } else {
                /* Check for literal (quoted string or single word) */
                char *quote = strchr(args, '"');
                if (quote) {
                    quote++;
                    char *end_q = strchr(quote, '"');
                    if (end_q) {
                        int len = end_q - quote;
                        if (len > 255) len = 255;
                        strncpy(i->literal_arg, quote, len);
                        i->literal_arg[len] = '\0';
                    }
                } else {
                    /* Single arg: move_player x1 or move_player hero */
                    char *c = strchr(arg_copy, ',');
                    if (c) *c = '\0';
                    c = strchr(arg_copy, ' ');
                    if (c) *c = '\0';
                    c = strchr(arg_copy, '\n');
                    if (c) *c = '\0';
                    c = strchr(arg_copy, '\r');
                    if (c) *c = '\0';
                    trim(arg_copy);
                    
                    int reg;
                    if (sscanf(arg_copy, "x%d", &reg) == 1) {
                        i->rs1 = reg;
                    } else {
                        /* Treat as literal piece name/arg */
                        strncpy(i->literal_arg, arg_copy, 1023);
                        i->literal_arg[1023] = '\0';
                    }
                }
            }
        } else if (strcmp(part, "read_history") == 0) {
            i->op = OP_READ_HISTORY;
            char *args = strstr(original, part) + strlen(part);
            while (*args == ' ' || *args == '\t') args++;
            char arg1[256] = "", arg2[256] = "";
            if (sscanf(args, "r%d, r%d", &i->rd, &i->rs1) == 2 || sscanf(args, "x%d, x%d", &i->rd, &i->rs1) == 2) {
                /* read_history rd, rs1 */
            } else if (sscanf(args, "r%d, x%d", &i->rd, &i->rs1) == 2 || sscanf(args, "x%d, r%d", &i->rd, &i->rs1) == 2) {
                /* mixed */
            } else {
                /* PAL-NATIVE FIX (see this file's own top-of-file
                 * comment): a real 3-arg literal-path form, checked
                 * FIRST here so it only ever activates when the plain
                 * register forms above didn't already match - captures
                 * a genuine position register (rs1_lit), unlike the
                 * older 1-register fallback below it, which silently
                 * defaulted the position register to 0 (permanently
                 * broken incremental reads, since register 0 is reset
                 * every instruction). */
                int rd_lit = -1, rs1_lit = -1;
                char path_tok[256] = "";
                if (sscanf(args, "%255s r%d, r%d", path_tok, &rd_lit, &rs1_lit) == 3 ||
                    sscanf(args, "%255s x%d, x%d", path_tok, &rd_lit, &rs1_lit) == 3 ||
                    sscanf(args, "%255s r%d, x%d", path_tok, &rd_lit, &rs1_lit) == 3 ||
                    sscanf(args, "%255s x%d, r%d", path_tok, &rd_lit, &rs1_lit) == 3) {
                    snprintf(i->literal_arg, sizeof(i->literal_arg), "%s", path_tok);
                    i->rd = rd_lit;
                    i->rs1 = rs1_lit;
                }
                /* old style: <path> <single-register> - kept, but note
                 * this form still leaves rs1 at 0 (register 0, reset
                 * every instruction) - only correct for a ONE-SHOT read,
                 * never for incremental tailing. Use the 3-arg form
                 * above for anything that needs to advance a cursor. */
                else if (sscanf(args, "%255s %255s", arg1, arg2) == 2) {
                    snprintf(i->literal_arg, sizeof(i->literal_arg), "%s", arg1);
                    if (sscanf(arg2, "r%d", &i->rd) != 1) sscanf(arg2, "x%d", &i->rd);
                } else if (sscanf(args, "%255s", arg1) == 1) {
                    if (sscanf(arg1, "r%d", &i->rd) != 1 && sscanf(arg1, "x%d", &i->rd) != 1) {
                        snprintf(i->literal_arg, sizeof(i->literal_arg), "%s", arg1);
                    }
                }
            }
        } else if (strcmp(part, "read_pos") == 0) {
            /* read_pos rd, [literal_path] - the literal-path form this
             * op's own runtime handler (OP_READ_POS's own comment: "Get
             * file size: read_pos rd, [literal_path]") has always
             * accepted was never actually parsed here - only rd was
             * ever extracted, so i->literal_arg stayed empty and every
             * call silently fell back to the hardcoded default
             * (pieces/apps/player_app/history.txt), regardless of what
             * a caller wrote. Completing it here, mirroring
             * read_layout's own already-correct optional-literal
             * parsing immediately below - a real gap, not a new
             * feature: any op that needs to cheaply detect "did some
             * OTHER file grow" (a marker file, not history.txt) had no
             * way to express that until now. */
            i->op = OP_READ_POS;
            char *args = strstr(original, part) + strlen(part);
            while (*args == ' ' || *args == '\t') args++;
            char arg2[256] = "";
            if (sscanf(args, "r%d, \"%[^\"]\"", &i->rd, arg2) == 2 || sscanf(args, "x%d, \"%[^\"]\"", &i->rd, arg2) == 2) {
                snprintf(i->literal_arg, sizeof(i->literal_arg), "%s", arg2);
            } else if (sscanf(args, "r%d", &i->rd) != 1) {
                sscanf(args, "x%d", &i->rd);
            }
        } else if (strcmp(part, "read_layout") == 0) {
            i->op = OP_READ_LAYOUT;
            char *args = strstr(original, part) + strlen(part);
            while (*args == ' ' || *args == '\t') args++;
            char arg2[256] = "";
            if (sscanf(args, "r%d, \"%[^\"]\"", &i->rd, arg2) == 2 || sscanf(args, "x%d, \"%[^\"]\"", &i->rd, arg2) == 2) {
                snprintf(i->literal_arg, sizeof(i->literal_arg), "%s", arg2);
            }
        } else if (strcmp(part, "sleep") == 0) {
            i->op = OP_SLEEP;
            char *args = strstr(original, part) + strlen(part);
            while (*args == ' ' || *args == '\t') args++;
            if (sscanf(args, "r%d", &i->rs1) != 1 && sscanf(args, "x%d", &i->rs1) != 1) {
                i->imm = atoi(args);
            }
        } else if (strcmp(part, "exec") == 0) {
            /* REAL FIX (merged from mutaclysm's own prisc+x.c, 2026-07-20
             * origin, same class of bug as OP_READ_HISTORY's own rs1 fix):
             * i->rs1/i->rs2 default to 0 (a real register index, reset
             * every instruction) whenever a shorter exec form leaves the
             * count>=2/count>=3 branches below unreached. The runtime exec
             * handler treats `rs1 >= 0`/`rs2 >= 0` as "a register WAS
             * given" - so a bare `exec <path>` (one token) or `exec <path>
             * <literal>` (two tokens) previously appended spurious "0"/
             * "0 0" trailing arguments to the shell command every time,
             * silently. Explicit -1 sentinels make "no register/arg given"
             * and "register 0" distinguishable. */
            i->op = OP_EXEC;
            i->rs1 = -1;
            i->rs2 = -1;
            char *args = strstr(original, part) + strlen(part);
            while (*args == ' ' || *args == '\t') args++;
            char arg1[256] = "", arg2[256] = "", arg3[256] = "";
            int count = sscanf(args, "%255s %255s %255s", arg1, arg2, arg3);
            if (count >= 1) {
                snprintf(i->literal_arg, sizeof(i->literal_arg), "%s", arg1);
            }
            /* MANY ARGUMENTS (owner 2026-10-07: "should be able to accept many args"; the old comment below said "we don't have literal_arg3 yet"):
             * `exec <path> <a1> <a2> <a3> ...` - a1 stays the literal-or-register first argument and a2 the register-valued second one exactly as before; every
             * remaining token (a3 when it is not a register, and every token after it) is a LITERAL passed through as an extra argument, in order. Additive: no
             * existing .pal has a fourth exec token (183 scanned 2026-10-07) and a third token that is a register behaves as before. Tokens are whitespace-split. */
            {
                char *tp = args; int tn = 0; i->exec_extra[0] = '\0';
                while (*tp) {
                    char tok[256]; int tl = 0;
                    while (*tp == ' ' || *tp == '\t') tp++;
                    if (!*tp || *tp == '\n' || *tp == '\r' || *tp == '#') break;
                    while (*tp && *tp != ' ' && *tp != '\t' && *tp != '\n' && *tp != '\r' && tl < 255) tok[tl++] = *tp++;
                    tok[tl] = '\0'; tn++;
                    if (tn >= 4 || (tn == 3 && sscanf(tok, "r%d", &(int){0}) != 1 && sscanf(tok, "x%d", &(int){0}) != 1)) {
                        size_t el = strlen(i->exec_extra);
                        if (el + tl + 2 < sizeof(i->exec_extra)) snprintf(i->exec_extra + el, sizeof(i->exec_extra) - el, "%s%s", el ? " " : "", tok);
                    }
                }
            }
            if (count >= 2) {
                if (sscanf(arg2, "r%d", &i->rs1) != 1 && sscanf(arg2, "x%d", &i->rs1) != 1) {
                    snprintf(i->literal_arg2, sizeof(i->literal_arg2), "%s", arg2);
                    i->rs1 = -1; // Flag as literal
                }
            }
            if (count >= 3) {
                if (sscanf(arg3, "r%d", &i->rs2) != 1 && sscanf(arg3, "x%d", &i->rs2) != 1) {
                    // We don't have literal_arg3 yet, so just ignore or add more complexity if needed
                    // But usually exec op arg1 arg2 is enough for now.
                }
            }
        } else if (strcmp(part, "hit_frame") == 0) {
            i->op = OP_HIT_FRAME;
        } else if (strcmp(part, "read_state") == 0) {
            i->op = OP_READ_STATE;
            char *args = strstr(original, part) + strlen(part);
            while (*args == ' ' || *args == '\t') args++;
            char arg1[256] = "", arg2[256] = "", arg3[256] = "";
            if (sscanf(args, "%255s %255s %255s", arg1, arg2, arg3) == 3) {
                snprintf(i->literal_arg, sizeof(i->literal_arg), "%s", arg1); // piece_id
                snprintf(i->literal_arg2, sizeof(i->literal_arg2), "%s", arg2); // key
                if (sscanf(arg3, "r%d", &i->rd) != 1) sscanf(arg3, "x%d", &i->rd);
            }
        } else if (strcmp(part, "read_active_target") == 0) {
            i->op = OP_READ_ACTIVE_TARGET;
            char *args = strstr(original, part) + strlen(part);
            while (*args == ' ' || *args == '\t') args++;
            if (sscanf(args, "r%d", &i->rd) != 1) sscanf(args, "x%d", &i->rd);
        } else if (strcmp(part, "read_env_key") == 0) {
            i->op = OP_READ_ENV_KEY;
            char *args = strstr(original, part) + strlen(part);
            while (*args == ' ' || *args == '\t') args++;
            if (sscanf(args, "r%d", &i->rd) != 1) sscanf(args, "x%d", &i->rd);
        } else if (strcmp(part, "addi") == 0) {
            int r_rd, r_rs1;
            if (sscanf(line, "%*s r%d, r%d, %d", &r_rd, &r_rs1, &i->imm) == 3) { i->rd = r_rd; i->rs1 = r_rs1; }
            else if (sscanf(line, "%*s x%d, x%d, %d", &i->rd, &i->rs1, &i->imm) == 3) {}
            i->op = OP_ADDI;
        } else if (strcmp(part, "beq") == 0) {
            int r_rs1, r_rs2;
            if (sscanf(line, "%*s r%d, r%d, %s", &r_rs1, &r_rs2, i->label_ref) == 3) { i->rs1 = r_rs1; i->rs2 = r_rs2; }
            else if (sscanf(line, "%*s x%d, x%d, %s", &i->rs1, &i->rs2, i->label_ref) == 3) {}
            i->op = OP_BEQ;
        } else if (strcmp(part, "bne") == 0) {
            int r_rs1, r_rs2;
            if (sscanf(line, "%*s r%d, r%d, %s", &r_rs1, &r_rs2, i->label_ref) == 3) { i->rs1 = r_rs1; i->rs2 = r_rs2; }
            else if (sscanf(line, "%*s x%d, x%d, %s", &i->rs1, &i->rs2, i->label_ref) == 3) {}
            i->op = OP_BNE;
        } else if (strcmp(part, "li") == 0) {
            /* li rd, imm -> addi rd, x0, imm */
            int r_rd;
            if (sscanf(line, "%*s r%d, %d", &r_rd, &i->imm) == 2) { i->rd = r_rd; }
            else if (sscanf(line, "%*s x%d, %d", &i->rd, &i->imm) == 2) {}
            i->rs1 = 0;
            i->op = OP_ADDI;
        } else if (strcmp(part, "lw") == 0) {
            sscanf(line, "%*s x%d, %d(x%d)", &i->rd, &i->imm, &i->rs1);
            i->op = OP_LW;
        } else if (strcmp(part, "sw") == 0) {
            sscanf(line, "%*s x%d, %d(x%d)", &i->rs2, &i->imm, &i->rs1);
            i->op = OP_SW;
        } else if (strcmp(part, "jalr") == 0) {
            sscanf(line, "%*s x%d, x%d, %d", &i->rd, &i->rs1, &i->imm);
            i->op = OP_JALR;
        } else if (strcmp(part, "j") == 0) {
            sscanf(line, "%*s %s", i->label_ref);
            i->op = OP_J;
        } else if (strcmp(part, "halt") == 0) {
            i->op = OP_HALT;
        } else if (strcmp(part, "ecall") == 0) {
            /* Bare `ecall`, `ecall "text"` (SYS_OPEN's path /
             * SYS_WRITE_LINE's text), or `ecall "path" "key"`
             * (SYS_GET_KV_INT/SYS_SET_KV_INT) - see exec_ecall()'s own
             * header comment for why literal string args, not
             * registers, carry these operations' string data. */
            char *args = strstr(original, part) + strlen(part);
            while (*args == ' ' || *args == '\t') args++;
            if (sscanf(args, "\"%1023[^\"]\" \"%1023[^\"]\"", i->literal_arg, i->literal_arg2) != 2) {
                sscanf(args, "\"%1023[^\"]\"", i->literal_arg);
            }
            i->op = OP_ECALL;
        }
        /* ---- string opcodes (2026-09-03, additive - see the STRING
         * SUPPORT comment near OpBase). All operand parsing reads from
         * `original` so quoted literals keep their spaces. ---- */
        else if (strcmp(part, "slit") == 0) {
            char *a = strstr(original, part) + strlen(part);
            sscanf(a, " s%d , \"%1023[^\"]\"", &i->sd, i->literal_arg);
            i->op = OP_SLIT;
        } else if (strcmp(part, "scpy") == 0) {
            sscanf(line, "%*s s%d, s%d", &i->sd, &i->ss1);
            i->op = OP_SCPY;
        } else if (strcmp(part, "sappend") == 0) {
            sscanf(line, "%*s s%d, s%d", &i->sd, &i->ss1);
            i->op = OP_SAPPEND;
        } else if (strcmp(part, "sgetenv") == 0) {
            char *a = strstr(original, part) + strlen(part);
            sscanf(a, " s%d , \"%1023[^\"]\"", &i->sd, i->literal_arg);
            i->op = OP_SGETENV;
        } else if (strcmp(part, "sfmt") == 0) {
            /* sfmt sD, "fmt", arg, arg, ...   arg = xN (for %d) or sN (for %s) */
            char *a = strstr(original, part) + strlen(part);
            sscanf(a, " s%d , \"%1023[^\"]\"", &i->sd, i->literal_arg);
            char *q = strchr(a, '"');
            if (q) q = strchr(q + 1, '"');        /* past closing quote */
            if (q) {
                char *tok = strtok(q + 1, ", \t\r\n");
                while (tok && i->sfmt_n < 8) {
                    snprintf(i->sfmt_toks[i->sfmt_n++], sizeof(i->sfmt_toks[0]), "%s", tok);
                    tok = strtok(NULL, ", \t\r\n");
                }
            }
            i->op = OP_SFMT;
        } else if (strcmp(part, "sread") == 0) {
            sscanf(line, "%*s s%d, x%d, s%d", &i->sd, &i->rs1, &i->ss1);
            i->op = OP_SREAD;
        } else if (strcmp(part, "ssplit") == 0) {
            /* ssplit sSRC, "sep", sBEFORE, sAFTER */
            char *a = strstr(original, part) + strlen(part);
            sscanf(a, " s%d , \"%1023[^\"]\" , s%d , s%d",
                   &i->ss1, i->literal_arg, &i->sd, &i->ss2);
            i->op = OP_SSPLIT;
        } else if (strcmp(part, "sfind") == 0) {
            char *a = strstr(original, part) + strlen(part);
            sscanf(a, " x%d , s%d , \"%1023[^\"]\"", &i->rd, &i->ss1, i->literal_arg);
            i->op = OP_SFIND;
        } else if (strcmp(part, "slen") == 0) {
            sscanf(line, "%*s x%d, s%d", &i->rd, &i->ss1);
            i->op = OP_SLEN;
        } else if (strcmp(part, "sfopen") == 0) {
            sscanf(line, "%*s x%d, s%d", &i->rd, &i->ss1);
            i->op = OP_SFOPEN;
        } else if (strcmp(part, "sfappend") == 0) {
            sscanf(line, "%*s x%d, s%d", &i->rd, &i->ss1);
            i->op = OP_SFAPPEND;
        } else if (strcmp(part, "swrite") == 0) {
            sscanf(line, "%*s x%d, s%d", &i->rs1, &i->ss1);
            i->op = OP_SWRITE;
        } else if (strcmp(part, "sfclose") == 0) {
            sscanf(line, "%*s x%d", &i->rs1);
            i->op = OP_SFCLOSE;
        } else if (strcmp(part, "sbeq") == 0) {
            sscanf(line, "%*s s%d, s%d, %31s", &i->ss1, &i->ss2, i->label_ref);
            i->op = OP_SBEQ;
        } else if (strcmp(part, "sbne") == 0) {
            sscanf(line, "%*s s%d, s%d, %31s", &i->ss1, &i->ss2, i->label_ref);
            i->op = OP_SBNE;
        } else if (strcmp(part, "strim") == 0) {
            sscanf(line, "%*s s%d", &i->sd);
            i->op = OP_STRIM;
        } else if (strcmp(part, "satoi") == 0) {
            sscanf(line, "%*s x%d, s%d", &i->rd, &i->ss1);
            i->op = OP_SATOI;
        }
    }
    inst_count++;
}

void load_mem(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return;
    int addr, val;
    while (fscanf(f, "%d %d", &addr, &val) == 2)
        if (addr >= 0 && addr < MEM_SIZE) mem[addr] = val;
    fclose(f);
}

void save_mem(const char *path) {
    FILE *f = fopen(path, "w");
    if (!f) return;
    for (int i = 0; i < MEM_SIZE; i++)
        if (mem[i] != 0) fprintf(f, "%d %d\n", i, mem[i]);
    fclose(f);
}

/* ECALL - real syscall-style instruction, direct user instruction
 * ("implement the ecall or w/e riscv uses for syscalls"). This is the
 * foundation the long-term "compile pal+ops directly to real RISC-V"
 * goal needs (see PAL-VS-C-ARCHITECTURE.txt) - file I/O is the one
 * thing every op in this family actually does, and the user confirmed
 * that's fine to keep as a real syscall boundary ("i write and read
 * from file all the time in assembly, just think of that as our file
 * system") rather than something that has to become pure register/
 * memory instructions.
 *
 * Real RISC-V ecall takes NO operands - the syscall number and args
 * are pre-loaded into fixed ABI registers (a7 = number, a0-a6 = args,
 * a0 = return value) before the bare `ecall` executes. Same shape
 * here, adapted to this VM's own 16-register file (x0-x15, no a0-a7
 * aliases): x15 = syscall number, x12 = arg0/return value, x13 = arg1.
 * A script sets these with `li`/`addi` then issues a bare `ecall`.
 *
 * ONE deliberate departure from pure-register ecall: SYS_OPEN's path
 * and SYS_WRITE_LINE's text are fundamentally STRINGS, and this VM's
 * `mem[]` is a flat int32 word array with no safe byte/string
 * addressing mode (the existing string-variable mechanism already
 * truncates real pointers into int32, a pre-existing fragility this
 * doesn't try to fix or build further on). Passing them as a literal
 * argument on the `ecall` instruction line itself (`ecall "text"`) -
 * the SAME mechanism read_history's own literal-path form already
 * uses - keeps this memory-safe without a full byte-addressable-
 * memory VM redesign. SYS_READ_INT deliberately only supports reading
 * back a single INTEGER (not an arbitrary string) for the same reason
 * - a real, named future extension, not silently glossed over: full
 * string read-back needs that memory-model upgrade first.
 *
 * This VM's own syscall table (NOT Linux/RISC-V ABI syscall numbers -
 * there is no real kernel underneath, this VM implements each one
 * directly in C, so reusing Linux's numbering would be a false
 * equivalence, not real compatibility). */
#define SYS_OPEN       1  /* ecall "path", x15=1, x13=mode(0=r,1=w,2=a) -> x12=fd or -1 */
#define SYS_CLOSE      2  /* x15=2, x12=fd -> x12=0 */
#define SYS_WRITE_LINE 3  /* ecall "text", x15=3, x12=fd -> x12=bytes written or -1 */
#define SYS_WRITE_INT  4  /* x15=4, x12=fd, x13=value -> x12=bytes written or -1 (writes "%d\n") */
#define SYS_READ_INT   5  /* x15=5, x12=fd -> x12=parsed int (atoi of next line), or -1 at EOF */
/* SYS_GET_KV_INT/SYS_SET_KV_INT - added while prototyping the first
 * real op conversion (see PAL-VS-C-ARCHITECTURE.txt sec. 4/6): almost
 * every real op in this family (pet_pet.c/feed_pet.c/move_player.c/
 * compose_frame.c/...) duplicates the exact same read_kv_int()/
 * set_kv_int() idiom - read one "key=value" line out of a small
 * multi-key state file, or rewrite ONE key's value while preserving
 * every other line. That "preserve other lines" part needs reading
 * arbitrary line CONTENT, which plain byte-addressable ecall (sec. 3's
 * own SYS_READ_INT limitation) can't do yet without a real memory-
 * model upgrade. Rather than block the whole conversion effort on
 * that, these two syscalls do the read-all/rewrite-one/write-back
 * work INTERNALLY in C (same as set_kv_int() already does) and expose
 * it as ONE syscall - the right abstraction level for what THIS
 * family's own software actually needs, not a slavish imitation of a
 * general-purpose OS's raw byte-buffer syscalls. A script provides
 * path+key as TWO literal strings on the ecall line itself:
 * `ecall "path" "key"` (extends the same literal-arg mechanism sec. 3
 * already uses, now using BOTH literal_arg and literal_arg2). */
#define SYS_GET_KV_INT 6  /* ecall "path" "key", x15=6, x13=default -> x12=int value (or default if key/file missing) */
#define SYS_SET_KV_INT 7  /* ecall "path" "key", x15=7, x12=value -> x12=1 on success, 0 on failure (preserves other lines, appends key if new) */

#define MAX_ECALL_FDS 8
static FILE *ecall_fds[MAX_ECALL_FDS] = {0};

static int ecall_alloc_fd(FILE *f) {
    for (int i = 0; i < MAX_ECALL_FDS; i++) {
        if (!ecall_fds[i]) { ecall_fds[i] = f; return i; }
    }
    return -1;
}

void exec_ecall(Inst *i) {
    int sysnum = regs[15];
    switch (sysnum) {
        case SYS_OPEN: {
            const char *mode = (regs[13] == 1) ? "w" : (regs[13] == 2) ? "a" : "r";
            FILE *f = fopen(i->literal_arg, mode);
            regs[12] = f ? ecall_alloc_fd(f) : -1;
            break;
        }
        case SYS_CLOSE: {
            int fd = regs[12];
            if (fd >= 0 && fd < MAX_ECALL_FDS && ecall_fds[fd]) {
                fclose(ecall_fds[fd]);
                ecall_fds[fd] = NULL;
            }
            regs[12] = 0;
            break;
        }
        case SYS_WRITE_LINE: {
            int fd = regs[12];
            if (fd >= 0 && fd < MAX_ECALL_FDS && ecall_fds[fd]) {
                regs[12] = fprintf(ecall_fds[fd], "%s\n", i->literal_arg);
                fflush(ecall_fds[fd]);
            } else regs[12] = -1;
            break;
        }
        case SYS_WRITE_INT: {
            int fd = regs[12];
            int value = regs[13];
            if (fd >= 0 && fd < MAX_ECALL_FDS && ecall_fds[fd]) {
                regs[12] = fprintf(ecall_fds[fd], "%d\n", value);
                fflush(ecall_fds[fd]);
            } else regs[12] = -1;
            break;
        }
        case SYS_READ_INT: {
            int fd = regs[12];
            if (fd >= 0 && fd < MAX_ECALL_FDS && ecall_fds[fd]) {
                char line[64];
                if (fgets(line, sizeof(line), ecall_fds[fd])) regs[12] = atoi(line);
                else regs[12] = -1;
            } else regs[12] = -1;
            break;
        }
        case SYS_GET_KV_INT: {
            int def = regs[13];
            FILE *f = fopen(i->literal_arg, "r");
            int val = def;
            if (f) {
                char line[512];
                size_t klen = strlen(i->literal_arg2);
                while (fgets(line, sizeof(line), f)) {
                    if (strncmp(line, i->literal_arg2, klen) == 0 && line[klen] == '=') {
                        val = atoi(line + klen + 1);
                        break;
                    }
                }
                fclose(f);
            }
            regs[12] = val;
            break;
        }
        case SYS_SET_KV_INT: {
            int value = regs[12];
            char lines[64][512];
            int nlines = 0;
            FILE *f = fopen(i->literal_arg, "r");
            if (f) {
                while (nlines < 64 && fgets(lines[nlines], sizeof(lines[0]), f)) nlines++;
                fclose(f);
            }
            size_t klen = strlen(i->literal_arg2);
            int found = 0;
            f = fopen(i->literal_arg, "w");
            if (!f) { regs[12] = 0; break; }
            for (int n = 0; n < nlines; n++) {
                if (!found && strncmp(lines[n], i->literal_arg2, klen) == 0 && lines[n][klen] == '=') {
                    fprintf(f, "%s=%d\n", i->literal_arg2, value);
                    found = 1;
                    continue;
                }
                fputs(lines[n], f);
            }
            if (!found) fprintf(f, "%s=%d\n", i->literal_arg2, value);
            fclose(f);
            regs[12] = 1;
            break;
        }
        default: regs[12] = -1; break;
    }
}

void exec_custom_op(Inst *i) {
    int op_idx = find_custom_op(i->custom_name);
    if (op_idx < 0) return;
    
    CustomOp *op = &custom_ops[op_idx];
    
    if (strncmp(op->handler, "+x/", 3) == 0 || strstr(op->handler, "/+x/")) {
        char *cmd = NULL;
        char *ext = strstr(op->handler, ".+x");
        if (ext) {
            char script_path[256];
            strncpy(script_path, op->handler, ext - op->handler + 3);
            script_path[ext - op->handler + 3] = '\0';
            
            const char *clean_script_path = script_path;
            if (strncmp(clean_script_path, "./", 2) == 0) clean_script_path += 2;

            /* Resolve absolute path relative to project root env */
            char *project_root_env = getenv("PRISC_PROJECT_ROOT");
            char *full_script_path = NULL;
            if (project_root_env) {
                char base_abs[MAX_PATH];
                if (REALPATH(project_root_env, base_abs)) {
                    if (asprintf(&full_script_path, "%s/%s", base_abs, clean_script_path) < 0)
                        full_script_path = NULL;
                } else {
                    if (asprintf(&full_script_path, "%s/%s", project_root_env, clean_script_path) < 0)
                        full_script_path = NULL;
                }
            } else {
                full_script_path = strdup(clean_script_path);
            }

            /* REAL FIX (merged from mutaclysm's own prisc+x.c, 2026-08-04
             * origin, "event-editor Enter bug" root cause): full_script_path
             * used to be interpolated BARE into these popen()/system()
             * command strings. This house's own directory tree has a
             * literal "&.widgits" path segment - an unescaped '&' in a
             * shell command backgrounds/truncates it, so every PAL-driven
             * custom-op call living under &.widgits was silently
             * mis-parsed by /bin/sh and never actually ran, while direct
             * manual invocation (no shell reinterpretation) worked fine.
             * Single-quoting the path defuses '&' and any other shell
             * metacharacter in it. */
            /* For layout_op, use system() for interactive stdin */
            if (strcmp(i->custom_name, "layout_op") == 0) {
                /* Pass menu_id from rs1, result goes to shared file */
                if (asprintf(&cmd, "'%s' %d > /tmp/prisc_layout_result.txt",
                         full_script_path, regs[i->rs1]) != -1) {
                    int sys_rc = system(cmd);
                    (void)sys_rc; /* op's own exit status isn't consulted here */
                    free(cmd);
                }
                
                /* Read result from shared file */
                FILE *rf = fopen("/tmp/prisc_layout_result.txt", "r");
                if (rf) {
                    char result[16];
                    if (fgets(result, sizeof(result), rf)) {
                        regs[i->rd] = atoi(result);
                    }
                    fclose(rf);
                }
            } else {
                /* Pass literal arg if present, else pass register value */
                if (strlen(i->literal_arg) > 0) {
                    if (asprintf(&cmd, "'%s' \"%s\"",
                             full_script_path, i->literal_arg) != -1) {
#ifdef _WIN32
                        run_custom_bin_win(full_script_path, i->literal_arg);
#else
                        run_custom_bin(cmd); /* fork+exec+waitpid + 4s watchdog - never blocks the VM */
#endif
                        free(cmd);
                    }
                } else {
                    if (asprintf(&cmd, "'%s' %d",
                             full_script_path, regs[i->rs1]) != -1) {
#ifdef _WIN32
                        { char nb[32]; snprintf(nb, sizeof(nb), "%d", regs[i->rs1]); run_custom_bin_win(full_script_path, nb); }
#else
                        run_custom_bin(cmd);
#endif
                        free(cmd);
                    }
                }
            }
            free(full_script_path);
        }
    } else if (strcmp(op->handler, "builtin_out") == 0) {
        printf("OUT: %d\n", regs[i->rs1]);
    } else if (strcmp(op->handler, "builtin_halt") == 0) {
    }
}

/* STEP / TRACE HOOK (2026-10-15, blueprintz debugger; BOOK BLUEPRINTZ-DESIGN.md
 * sections 12.8 and 12.11). OFF unless the environment names a directory in
 * PRISC_STEP_DIR, so every existing run is byte-for-byte unchanged.
 * When on, BEFORE each instruction the VM appends one row to <dir>/vm.trace
 *     STEP | <n> | <pc> | <OPNAME> | <target or name>
 * and then waits until <dir>/step.marker has grown by one byte (append-only
 * marker, never mtime): the controller appends a byte per instruction it
 * allows. If <dir>/run exists the VM does not wait (free run, still traced).
 * If <dir>/abort exists the VM stops with an ABORT row. A wait longer than
 * PRISC_STEP_TIMEOUT_S (default 600) stops with a TIMEOUT row so a forgotten
 * variable cannot hang an event forever. END | <n> is written when the
 * program ends. Not compiled on Windows (the hook is a no-op there). */
#ifndef _WIN32
#include <stdarg.h>
static const char *g_step_dir = NULL;
static long g_step_seen = 0, g_step_n = 0;
static void step_row(const char *fmt, ...) {
    char path[MAX_PATH]; snprintf(path, sizeof(path), "%s/vm.trace", g_step_dir);
    FILE *f = fopen(path, "a"); if (!f) return;
    va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fclose(f);
}
static int step_exists(const char *name) {
    char path[MAX_PATH]; snprintf(path, sizeof(path), "%s/%s", g_step_dir, name);
    struct stat st; return stat(path, &st) == 0;
}
static long step_marker_size(void) {
    char path[MAX_PATH]; snprintf(path, sizeof(path), "%s/step.marker", g_step_dir);
    struct stat st; return stat(path, &st) == 0 ? (long)st.st_size : 0;
}
static const char *step_opname(OpBase op) {
#define N(x) case x: return #x + 3;
    switch (op) {
        N(OP_ADDI) N(OP_BEQ) N(OP_BNE) N(OP_LW) N(OP_SW) N(OP_JALR) N(OP_J) N(OP_HALT)
        N(OP_CUSTOM) N(OP_READ_HISTORY) N(OP_EXEC) N(OP_HIT_FRAME) N(OP_READ_STATE)
        N(OP_READ_ACTIVE_TARGET) N(OP_READ_ENV_KEY) N(OP_SLEEP) N(OP_READ_LAYOUT)
        N(OP_READ_POS) N(OP_ECALL) N(OP_SLIT) N(OP_SCPY) N(OP_SAPPEND) N(OP_SGETENV)
        N(OP_SFMT) N(OP_SREAD) N(OP_SSPLIT) N(OP_SFIND) N(OP_SLEN) N(OP_SFOPEN)
        N(OP_SFAPPEND) N(OP_SWRITE) N(OP_SFCLOSE) N(OP_SBEQ) N(OP_SBNE) N(OP_STRIM) N(OP_SATOI)
        default: return "?";
    }
#undef N
}
static void step_gate(int pc, const Inst *i) {
    if (!g_step_dir) return;
    const char *what = i->op == OP_CUSTOM ? i->custom_name : i->literal_arg;
    step_row("STEP | %ld | %d | %s | %.200s\n", ++g_step_n, pc, step_opname(i->op), what);
    if (step_exists("run")) return;
    const char *tm = getenv("PRISC_STEP_TIMEOUT_S");
    long cap_ms = (tm && atol(tm) > 0 ? atol(tm) : 600) * 1000L, waited = 0;
    while (step_marker_size() <= g_step_seen) {
        if (step_exists("abort")) { step_row("ABORT | %ld\n", g_step_n); exit(3); }
        if (step_exists("run")) return;
        if (waited >= cap_ms) { step_row("TIMEOUT | %ld\n", g_step_n); exit(4); }
        usleep(10000); waited += 10;
    }
    g_step_seen++;
}
#else
#define step_gate(pc, i) ((void)0)
#endif

int main(int argc, char **argv) {
    if (argc < 2) return printf("Usage: %s <prog> [mem_in] [mem_out] [ops_file]\n", argv[0]), 1;
#ifdef _WIN32
    static char tmp_pal[4096];      /* Git sh can pass its own spelling: /c/dir is c:/dir, /tmp is the Temp folder */
    if (argv[1][0] == '/' && isalpha((unsigned char)argv[1][1]) && argv[1][2] == '/') { argv[1][0] = argv[1][1]; argv[1][1] = ':'; }
    else if (strncmp(argv[1], "/tmp/", 5) == 0) { char td[MAX_PATH]; if (GetTempPathA(sizeof td, td)) { snprintf(tmp_pal, sizeof tmp_pal, "%s%s", td, argv[1] + 5); argv[1] = tmp_pal; } }
#endif
    
    /* Set up Ctrl+C handler */
    signal(SIGINT, handle_sigint);
    
    /* Try local first, then relative to binary */
    FILE *base_check = fopen("default_op.txt", "r");
    if (base_check) {
        fclose(base_check);
        parse_ops_file("default_op.txt");
    } else {
        char binary_path[MAX_PATH];
#ifndef _WIN32
        ssize_t len = readlink("/proc/self/exe", binary_path, sizeof(binary_path)-1);
        if (len != -1) {
            binary_path[len] = '\0';
            char *last_slash = strrchr(binary_path, '/');
#else
        DWORD len = GetModuleFileName(NULL, binary_path, sizeof(binary_path));
        if (len > 0) {
            char *last_slash = strrchr(binary_path, '\\');
#endif
            if (last_slash) {
                *last_slash = '\0';
                char *alt_path = NULL;
                if (asprintf(&alt_path, "%s/default_op.txt", binary_path) >= 0) {
                    /* the fallback default_op.txt next to the binary is OPTIONAL: a project without one is normal (2026-11-05: every event page played through the mutaclsym prisc wrote "Could not open ops file" to its ledger, half of five 13,000-line ledgers). An EXPLICIT ops file (argv[4]) and a bad include stay loud. */
                    { FILE *optf = fopen(alt_path, "r"); if (optf) { fclose(optf); parse_ops_file(alt_path); } }
                    free(alt_path);
                }
            }
        }
    }
    if (argc > 4) parse_ops_file(argv[4]);
    
    FILE *f = fopen(argv[1], "r");
    if (!f) {
        fprintf(stderr, "[Prisc Error] Could not open program file: %s\n", argv[1]);
        return 1;
    }

    /* REAL, merged from mutaclysm's own prisc+x.c (2026-08-17,
     * legacy-shared-fix.md §3.10) - resolves g_pal_dir from argv[1]'s
     * own real absolute path, used below by the exec op to resolve
     * relative exec targets against the pal script's own directory
     * instead of the caller's cwd. */
    {
        char resolved[MAX_PATH];
        char *r = REALPATH(argv[1], resolved);
        if (r) {
            char *last_slash = strrchr(r, '/');
#ifdef _WIN32
            if (!last_slash) last_slash = strrchr(r, '\\');
#endif
            if (last_slash) {
                size_t n = (size_t)(last_slash - r);
                if (n >= sizeof(g_pal_dir)) n = sizeof(g_pal_dir) - 1;
                memcpy(g_pal_dir, r, n);
                g_pal_dir[n] = '\0';
            }
        }
    }

    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char trimmed[256];
        strncpy(trimmed, line, sizeof(trimmed) - 1);
        trimmed[sizeof(trimmed) - 1] = '\0';
        trim(trimmed);
        if (is_variable_line(trimmed)) {
            char name[32], type[16], value[256];
            if (sscanf(trimmed, "%31s %15s %255[^\n]", name, type, value) == 3) {
                add_variable(name, type, value);
            }
        }
    }
    
    rewind(f);
    inst_count = 0;
    
    while (fgets(line, sizeof(line), f)) parse_line(line, 1);
    rewind(f);
    inst_count = 0;
    
    while (fgets(line, sizeof(line), f)) parse_line(line, 2);
    fclose(f);
    
    if (argc > 2) load_mem(argv[2]);
    
    int pc = 0;
#ifndef _WIN32
    /* hook stays OFF unless the variable names an existing directory (a typo must not stall an event) */
    { const char *sd = getenv("PRISC_STEP_DIR"); struct stat sst;
      if (sd && sd[0] && stat(sd, &sst) == 0 && S_ISDIR(sst.st_mode)) g_step_dir = sd; }
#endif
    while (pc < inst_count) {
        Inst i = program[pc];
        regs[0] = 0;
        step_gate(pc, &i);
        int next_pc = pc + 1;
        
        if (i.op == OP_CUSTOM) {
            exec_custom_op(&i);
            if (find_custom_op(i.custom_name) >= 0 &&
                strcmp(custom_ops[find_custom_op(i.custom_name)].handler, "builtin_halt") == 0) {
                break;
            }
        } else if (i.op == OP_READ_HISTORY) {
            /* Incremental Read: read_history rd, rs1 (pos), [literal_path] */
            char *path = NULL;
            if (strlen(i.literal_arg) > 0) path = strdup(i.literal_arg);
            else {
                char *proj_root = getenv("PRISC_PROJECT_ROOT");
                if (proj_root) {
                    if (asprintf(&path, "%s/pieces/apps/player_app/history.txt", proj_root) < 0) path = NULL;
                } else path = strdup("pieces/apps/player_app/history.txt");
            }
            FILE *hf = path ? fopen(path, "r") : NULL;
            if (hf) {
                fseek(hf, regs[i.rs1], SEEK_SET);
                int key;
                if (fscanf(hf, "%d", &key) == 1) {
                    regs[i.rd] = key;
                    regs[i.rs1] = ftell(hf);
                } else {
                    regs[i.rd] = 0;
                }
                fclose(hf);
            } else regs[i.rd] = 0;
            free(path);
        } else if (i.op == OP_READ_POS) {
            /* Get file size: read_pos rd, [literal_path] */
            char *path = NULL;
            if (strlen(i.literal_arg) > 0) path = strdup(i.literal_arg);
            else {
                char *proj_root = getenv("PRISC_PROJECT_ROOT");
                if (proj_root) {
                    if (asprintf(&path, "%s/pieces/apps/player_app/history.txt", proj_root) < 0) path = NULL;
                } else path = strdup("pieces/apps/player_app/history.txt");
            }
            struct stat st;
            if (path && stat(path, &st) == 0) regs[i.rd] = st.st_size;
            else regs[i.rd] = 0;
            free(path);
        } else if (i.op == OP_READ_LAYOUT) {
            /* Check layout: read_layout rd, [literal_pattern] */
            char *proj_root = getenv("PRISC_PROJECT_ROOT");
            char *path = NULL;
            if (proj_root) {
                if (asprintf(&path, "%s/pieces/display/current_layout.txt", proj_root) < 0) path = NULL;
            } else path = strdup("pieces/display/current_layout.txt");

            FILE *f = path ? fopen(path, "r") : NULL;
            if (f) {
                char line[256];
                if (fgets(line, sizeof(line), f)) {
                    if (strstr(line, i.literal_arg)) regs[i.rd] = 1;
                    else regs[i.rd] = 0;
                } else regs[i.rd] = 0;
                fclose(f);
            } else regs[i.rd] = 0;
            free(path);
        } else if (i.op == OP_SLEEP) {
            /* Sleep: sleep rs1 (micros) or imm */
            if (i.imm > 0) usleep(i.imm);
            else if (regs[i.rs1] > 0) usleep(regs[i.rs1]);
        } else if (i.op == OP_EXEC) {
            char cmd[1024];
            char arg1[256] = "", arg2[256] = "";
            if (i.rs1 >= 0) sprintf(arg1, "%d", regs[i.rs1]);
            else strcpy(arg1, i.literal_arg2);
            
            if (i.rs2 >= 0) sprintf(arg2, "%d", regs[i.rs2]);
            
            /* REAL, merged from mutaclysm's own prisc+x.c (2026-08-17,
             * legacy-shared-fix.md §3.10) - resolves a relative exec
             * target against g_pal_dir (the pal script's own real
             * directory) when it exists there, instead of always
             * relying on the caller's own cwd. Real no-op for any
             * project whose exec targets are already absolute or don't
             * happen to exist relative to g_pal_dir - falls through to
             * the original literal_arg unchanged in that case. */
            char *exec_target = i.literal_arg;
            char exec_target_buf[512];
            int is_abs = (exec_target[0] == '/' || exec_target[0] == '\\');
#ifdef _WIN32
            /* On Windows a leading '/' means root-of-the-current-drive, not
             * an absolute path - "C:\ops\foo" is the absolute form. Without
             * this a genuinely absolute Windows target looks relative, gets
             * re-resolved against g_pal_dir, and the path it builds does not
             * exist. Lifted from 014.wsr-pal's own local prisc+x.c. */
            if (!is_abs && exec_target[0] != '\0' && exec_target[1] == ':') is_abs = 1;
#endif
#ifdef _WIN32
            if (!is_abs && exec_target[0] != '\0' && exec_target[1] == ':') is_abs = 1;
#endif
            if (!is_abs && exec_target[0] != '\0' && g_pal_dir[0] != '\0') {
                snprintf(exec_target_buf, sizeof(exec_target_buf), "%s/%s", g_pal_dir, exec_target);
#ifdef _WIN32
                if (_access(exec_target_buf, 0) == 0) exec_target = exec_target_buf;
#else
                if (access(exec_target_buf, F_OK) == 0) exec_target = exec_target_buf;
#endif
            }

            if (strlen(arg2) > 0) sprintf(cmd, "%s %s %s > /dev/null 2>&1", exec_target, arg1, arg2);
            else if (strlen(arg1) > 0) sprintf(cmd, "%s %s > /dev/null 2>&1", exec_target, arg1);
            else sprintf(cmd, "%s > /dev/null 2>&1", exec_target);

            /* Use fork/execvp instead of system() to avoid shell interpretation
             * of special characters (e.g., & in paths). This is critical for
             * projects in directories like &.hq-apps/ where & would be
             * interpreted as a background operator by the shell. */
#ifdef _WIN32
            /* Windows equivalent of the POSIX branch below, and CreateProcess
             * rather than system() for exactly the same reason the POSIX side
             * avoids system(): a shell mangles '&' in a path, and '&' is a
             * command separator in cmd.exe just as it is in sh. This house has
             * projects living under "&.widgits\_shared-lib" and "&.hq-apps",
             * so a system() call against an exec target inside one of those
             * directories would run the wrong command or nothing at all.
             *
             * The program is passed as lpApplicationName rather than as the
             * first token of the command line, which matters twice over:
             * cmd.exe resolves executables through PATHEXT, and this house's
             * op convention is a ".+x" suffix that appears nowhere in it,
             * while CreateProcess with an explicit lpApplicationName loads a
             * PE by content and does not consult PATHEXT at all.
             *
             * Like the fork branch: start the child, wait for it (30 s at
             * most here), do not consult its exit status, stay silent if it
             * cannot be started. See run_exec_win(). The POSIX branch builds `cmd` with a
             * "> /dev/null 2>&1" redirect; the Windows counterpart of
             * /dev/null is the NUL device, handled by the STARTUPINFO
             * handles there. `cmd` itself is deliberately unused here, since
             * it is a shell command line and everything on this path is
             * deliberately not going through a shell. */
            {
                char *av[40], extra[1024]; int ac = 0;
                av[ac++] = exec_target;
                if (strlen(arg2) > 0) { av[ac++] = arg1; av[ac++] = arg2; } else if (strlen(arg1) > 0) av[ac++] = arg1;
                snprintf(extra, sizeof(extra), "%s", i.exec_extra);
                for (char *xs = strtok(extra, " "); xs && ac < 38; xs = strtok(NULL, " ")) av[ac++] = xs;
                av[ac] = NULL;
                run_exec_win(exec_target, av);
            }
#else
            pid_t exec_pid = fork();
            if (exec_pid == 0) {
                /* Child process: prepare args and exec */
                char *argv_arr[40];
                char extra_buf[1024];
                int argc = 1;
                argv_arr[0] = exec_target;
                
                if (strlen(arg2) > 0) {
                    argv_arr[1] = arg1;
                    argv_arr[2] = arg2;
                    argc = 3;
                } else if (strlen(arg1) > 0) {
                    argv_arr[1] = arg1;
                    argc = 2;
                }
                /* extra literal arguments (see the exec parser): appended in order after the first two */
                snprintf(extra_buf, sizeof(extra_buf), "%s", i.exec_extra);
                for (char *xs = strtok(extra_buf, " "); xs && argc < 38; xs = strtok(NULL, " ")) argv_arr[argc++] = xs;
                argv_arr[argc] = NULL;
                
                /* Redirect stdout/stderr to /dev/null */
                int devnull = open("/dev/null", O_WRONLY);
                if (devnull >= 0) {
                    dup2(devnull, STDOUT_FILENO);
                    dup2(devnull, STDERR_FILENO);
                    close(devnull);
                }
                
                execvp(exec_target, argv_arr);
                exit(1);  /* execvp only returns on error */
            } else if (exec_pid > 0) {
                /* Parent process: wait for child */
                int exec_rc;
                waitpid(exec_pid, &exec_rc, 0);
                (void)exec_rc; /* exec op's own exit status isn't consulted here */
            }
#endif

        } else if (i.op == OP_HIT_FRAME) {
            char *proj_root = getenv("PRISC_PROJECT_ROOT");
            char *path = NULL;
            if (proj_root) {
                if (asprintf(&path, "%s/pieces/display/frame_changed.txt", proj_root) < 0) path = NULL;
            } else path = strdup("pieces/display/frame_changed.txt");
            FILE *f = path ? fopen(path, "a") : NULL;
            if (f) { fprintf(f, "X\n"); fclose(f); }
            free(path);
        } else if (i.op == OP_READ_STATE) {
            char *proj_root = getenv("PRISC_PROJECT_ROOT");
            char *proj_id = getenv("PRISC_PROJECT_ID");
            char path[MAX_PATH];
            resolve_piece_state_path(proj_root, proj_id, i.literal_arg, path, sizeof(path));
            FILE *f = fopen(path, "r");
            if (f) {
                char line[256];
                int found = 0;
                while (fgets(line, sizeof(line), f)) {
                    char *eq = strchr(line, '=');
                    if (eq) {
                        *eq = '\0';
                        char *k = line;
                        while(isspace(*k)) k++;
                        if (strcmp(k, i.literal_arg2) == 0) {
                            regs[i.rd] = atoi(eq + 1);
                            found = 1; break;
                        }
                    }
                }
                if (!found) regs[i.rd] = 0;
                fclose(f);
            } else regs[i.rd] = 0;
        } else if (i.op == OP_READ_ACTIVE_TARGET) {
            char *target = getenv("PRISC_ACTIVE_TARGET");
            if (target && (strcmp(target, "selector") == 0 || strcmp(target, "1") == 0)) regs[i.rd] = 1;
            else regs[i.rd] = 0;
        } else if (i.op == OP_READ_ENV_KEY) {
            char *key_env = getenv("PRISC_KEY");
            if (key_env) regs[i.rd] = atoi(key_env);
            else regs[i.rd] = 0;
        } else if (i.op == OP_ECALL) {
            exec_ecall(&i);
        } else if (i.op == OP_SLIT) {
            snprintf(sregs[i.sd], SREG_SZ, "%s", i.literal_arg);
        } else if (i.op == OP_SCPY) {
            snprintf(sregs[i.sd], SREG_SZ, "%s", sregs[i.ss1]);
        } else if (i.op == OP_SAPPEND) {
            size_t l = strlen(sregs[i.sd]);
            if (l < SREG_SZ - 1) snprintf(sregs[i.sd] + l, SREG_SZ - l, "%s", sregs[i.ss1]);
        } else if (i.op == OP_SGETENV) {
            const char *v = getenv(i.literal_arg);
            snprintf(sregs[i.sd], SREG_SZ, "%s", v ? v : "");
        } else if (i.op == OP_SFMT) {
            const char *f = i.literal_arg;
            char *o = sregs[i.sd];
            size_t used = 0; int ai = 0;
            o[0] = '\0';
            while (*f && used < SREG_SZ - 1) {
                if (f[0] == '%' && f[1] == '%') { o[used++] = '%'; f += 2; continue; }
                if (f[0] == '%' && f[1] == 'd' && ai < i.sfmt_n) {
                    int rn = -1; sscanf(i.sfmt_toks[ai++], "x%d", &rn);
                    if (rn >= 0 && rn < 16)
                        used += snprintf(o + used, SREG_SZ - used, "%d", regs[rn]);
                    f += 2; continue;
                }
                if (f[0] == '%' && f[1] == 's' && ai < i.sfmt_n) {
                    int sn = sreg_idx(i.sfmt_toks[ai++]);
                    if (sn >= 0)
                        used += snprintf(o + used, SREG_SZ - used, "%s", sregs[sn]);
                    f += 2; continue;
                }
                o[used++] = *f++;
            }
            o[used < SREG_SZ ? used : SREG_SZ - 1] = '\0';
        } else if (i.op == OP_SREAD) {
            regs[12] = -1;
            sregs[i.sd][0] = '\0';
            FILE *sf = fopen(sregs[i.ss1], "r");
            if (sf) {
                char ln[SREG_SZ];
                int cur = 0, want = regs[i.rs1];
                while (fgets(ln, sizeof(ln), sf)) {
                    if (cur == want) {
                        ln[strcspn(ln, "\r\n")] = '\0';
                        snprintf(sregs[i.sd], SREG_SZ, "%s", ln);
                        regs[12] = (int)strlen(sregs[i.sd]);
                        break;
                    }
                    cur++;
                }
                fclose(sf);
            }
        } else if (i.op == OP_SSPLIT) {
            char src[SREG_SZ];
            snprintf(src, SREG_SZ, "%s", sregs[i.ss1]);
            char *hit = i.literal_arg[0] ? strstr(src, i.literal_arg) : NULL;
            if (hit) {
                size_t blen = (size_t)(hit - src);
                if (blen >= SREG_SZ) blen = SREG_SZ - 1;
                memcpy(sregs[i.sd], src, blen); sregs[i.sd][blen] = '\0';
                snprintf(sregs[i.ss2], SREG_SZ, "%s", hit + strlen(i.literal_arg));
                regs[12] = 1;
            } else {
                snprintf(sregs[i.sd], SREG_SZ, "%s", src);
                sregs[i.ss2][0] = '\0';
                regs[12] = 0;
            }
        } else if (i.op == OP_SFIND) {
            char *h = i.literal_arg[0] ? strstr(sregs[i.ss1], i.literal_arg) : NULL;
            regs[i.rd] = h ? (int)(h - sregs[i.ss1]) : -1;
        } else if (i.op == OP_SLEN) {
            regs[i.rd] = (int)strlen(sregs[i.ss1]);
        } else if (i.op == OP_SFOPEN || i.op == OP_SFAPPEND) {
            FILE *wf = fopen(sregs[i.ss1], i.op == OP_SFOPEN ? "w" : "a");
            regs[i.rd] = wf ? ecall_alloc_fd(wf) : -1;
        } else if (i.op == OP_SWRITE) {
            int fd = regs[i.rs1];
            if (fd >= 0 && fd < MAX_ECALL_FDS && ecall_fds[fd]) {
                fprintf(ecall_fds[fd], "%s\n", sregs[i.ss1]);
                fflush(ecall_fds[fd]);
            }
        } else if (i.op == OP_SFCLOSE) {
            int fd = regs[i.rs1];
            if (fd >= 0 && fd < MAX_ECALL_FDS && ecall_fds[fd]) {
                fclose(ecall_fds[fd]); ecall_fds[fd] = NULL;
            }
        } else if (i.op == OP_SBEQ || i.op == OP_SBNE) {
            int target = -1;
            for (int l = 0; l < label_count; l++)
                if (strcmp(labels[l].name, i.label_ref) == 0) target = labels[l].addr;
            int eq = (strcmp(sregs[i.ss1], sregs[i.ss2]) == 0);
            if ((i.op == OP_SBEQ && eq) || (i.op == OP_SBNE && !eq)) next_pc = target;
        } else if (i.op == OP_SATOI) {
            regs[i.rd] = atoi(sregs[i.ss1]);
        } else if (i.op == OP_STRIM) {
            char *s = sregs[i.sd];
            char *b = s;
            while (*b == ' ' || *b == '\t' || *b == '\r' || *b == '\n') b++;
            size_t n = strlen(b);
            while (n > 0 && (b[n-1] == ' ' || b[n-1] == '\t' || b[n-1] == '\r' || b[n-1] == '\n')) n--;
            memmove(s, b, n); s[n] = '\0';
        } else {
            switch (i.op) {
                case OP_ADDI: regs[i.rd] = regs[i.rs1] + i.imm; break;
                case OP_BEQ: {
                    int target = -1;
                    for (int l = 0; l < label_count; l++)
                        if (strcmp(labels[l].name, i.label_ref) == 0) target = labels[l].addr;
                    if (regs[i.rs1] == regs[i.rs2]) next_pc = target;
                    break;
                }
                case OP_BNE: {
                    int target = -1;
                    for (int l = 0; l < label_count; l++)
                        if (strcmp(labels[l].name, i.label_ref) == 0) target = labels[l].addr;
                    if (regs[i.rs1] != regs[i.rs2]) next_pc = target;
                    break;
                }
                case OP_J: {
                    int target = -1;
                    for (int l = 0; l < label_count; l++)
                        if (strcmp(labels[l].name, i.label_ref) == 0) target = labels[l].addr;
                    next_pc = target;
                    break;
                }
                case OP_LW:  regs[i.rd] = mem[(regs[i.rs1] + i.imm) % MEM_SIZE]; break;
                case OP_SW:  mem[(regs[i.rs1] + i.imm) % MEM_SIZE] = regs[i.rs2]; break;
                case OP_JALR: { int tmp = pc + 1; next_pc = regs[i.rs1] + i.imm; regs[i.rd] = tmp; break; }
                case OP_HALT: pc = inst_count; continue;
                default: break;
            }
        }
        pc = next_pc;
    }
    
#ifndef _WIN32
    if (g_step_dir) step_row("END | %ld\n", g_step_n);
#endif
    if (argc > 3) save_mem(argv[3]);
    exit(0);
}
