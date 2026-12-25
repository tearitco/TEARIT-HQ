/* mech_chain_op - solve a CHAIN of simple machines from a data file (2026-12-24; the generic piece behind "a gun is a chain of machines", "an engine", "a fuel system": one data file per mechanism, no C per mechanism).
 * Usage: mech_chain_op <opdir> <rules.pdl> <mech.pdl> <input_force_mN>
 *   <opdir>   folder holding lever_op.+x and machine_op.+x (the existing solvers: this op re-derives NO physics, it only chains their answers)
 *   mech.pdl  rows: `STAGE | id | kind | p1 | p2 | label` in order, kind = lever (p1 effort arm mm, p2 load arm mm) | incline (length, rise) | wedge (length, thickness) | wheel (wheel radius, axle radius) | pulley (strands, 0) | screw (radius, pitch), all mm;
 *             `MECH | name | text` (optional, echoed). `#` lines and blanks are skipped.
 *   The load force of stage i is the effort force of stage i+1 (a force-transmitting chain: trigger to sear to hammer, handle to wedge to log).
 * Prints one line per stage:  `STAGE <id> <kind> ma_x1000=<n> in_mN=<n> out_mN=<n> work_pct=<n>`  and a last line
 *   `CHAIN <name> stages=<n> in_mN=<n> out_mN=<n> ma_total_x1000=<n> work_pct=<n>`   ma_total = product of the stage MAs (the effort moves ma_total times as far as the final load); work_pct = product of the stage work efficiencies (what reaches the end, the rest is friction heat).
 * Exit 0 ok | 2 usage, unreadable or empty mech file | 3 unknown kind or a bad number | 4 a solver failed (stage id on stderr). Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/mech_chain_op.+x ops/mech_chain_op.c */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
static int digits(const char *s) { if (!*s || strlen(s) > 12) return 0; for (; *s; s++) if (!isdigit((unsigned char)*s)) return 0; return 1; }
static long long field(const char *out, const char *key) { const char *p = strstr(out, key); return p ? atoll(p + strlen(key)) : -1; }
/* run argv without a shell, capture stdout into out; returns the exit status or -1 */
static int run(char *const argv[], char *out, size_t cap) {
    int fd[2]; if (pipe(fd) != 0) return -1;
    pid_t pid = fork(); if (pid < 0) return -1;
    if (pid == 0) { close(fd[0]); dup2(fd[1], 1); dup2(fd[1], 2); close(fd[1]); execv(argv[0], argv); _exit(127); }
    close(fd[1]); size_t n = 0; ssize_t r;
    while (n + 1 < cap && (r = read(fd[0], out + n, cap - 1 - n)) > 0) n += (size_t)r;
    out[n] = 0; close(fd[0]); int st = 0; waitpid(pid, &st, 0);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
int main(int argc, char **argv) {
    if (argc != 5 || !digits(argv[4])) { fprintf(stderr, "usage: mech_chain_op <opdir> <rules.pdl> <mech.pdl> <input_force_mN>\n"); return 2; }
    char lever[600], machine[600]; snprintf(lever, sizeof lever, "%s/lever_op.+x", argv[1]); snprintf(machine, sizeof machine, "%s/machine_op.+x", argv[1]);
    FILE *f = fopen(argv[3], "r"); if (!f) { fprintf(stderr, "mech_chain_op: cannot read %s\n", argv[3]); return 2; }
    char line[400], name[96] = "mechanism"; long long force = atoll(argv[4]), fin = force; double ma = 1.0, work = 100.0; int n = 0;
    while (fgets(line, sizeof line, f)) {
        char id[48], kind[24], p1[24], p2[24], label[200] = "";
        if (!strncmp(line, "MECH |", 6)) { sscanf(line, "MECH | %95[^|\n]", name); size_t l = strlen(name); while (l && name[l - 1] == ' ') name[--l] = 0; continue; }
        if (strncmp(line, "STAGE |", 7)) continue;
        if (sscanf(line, "STAGE | %47[^ |] | %23[^ |] | %23[^ |] | %23[^ |] | %199[^\n]", id, kind, p1, p2, label) < 4) { fprintf(stderr, "mech_chain_op: bad STAGE row: %s", line); fclose(f); return 3; }
        if (!digits(p1) || !digits(p2) || atoll(p1) == 0 || (atoll(p2) == 0 && strcmp(kind, "pulley"))) { fprintf(stderr, "mech_chain_op: stage %s has a bad number\n", id); fclose(f); return 3; }
        int is_lever = !strcmp(kind, "lever"); static const char *ok[] = { "incline", "wedge", "wheel", "pulley", "screw", NULL }; int known = is_lever;
        for (int i = 0; ok[i]; i++) if (!strcmp(kind, ok[i])) known = 1;
        if (!known) { fprintf(stderr, "mech_chain_op: stage %s has an unknown kind %s\n", id, kind); fclose(f); return 3; }
        char fs[32]; snprintf(fs, sizeof fs, "%lld", force); char out[400];
        char *a1[] = { lever, argv[2], "solve", p1, p2, fs, NULL }, *a2[] = { machine, argv[2], "solve", kind, p1, p2, fs, NULL };
        if (run(is_lever ? a1 : a2, out, sizeof out) != 0) { fprintf(stderr, "mech_chain_op: stage %s: the solver failed: %s\n", id, out); fclose(f); return 4; }
        long long m = field(out, "ma_x1000="), lf = field(out, "load_force_mN="), w = field(out, "work_ratio_pct=");
        if (m < 0 || lf < 0 || w < 0) { fprintf(stderr, "mech_chain_op: stage %s: unreadable solver output: %s\n", id, out); fclose(f); return 4; }
        printf("STAGE %s %s ma_x1000=%lld in_mN=%lld out_mN=%lld work_pct=%lld\n", id, kind, m, force, lf, w);
        ma *= (double)m / 1000.0; work *= (double)w / 100.0; force = lf; n++;
    }
    fclose(f);
    if (n == 0) { fprintf(stderr, "mech_chain_op: no STAGE rows in %s\n", argv[3]); return 2; }
    printf("CHAIN %s stages=%d in_mN=%lld out_mN=%lld ma_total_x1000=%lld work_pct=%lld\n", name, n, fin, force, (long long)(ma * 1000.0 + 0.5), (long long)(work + 0.5));
    return 0;
}
