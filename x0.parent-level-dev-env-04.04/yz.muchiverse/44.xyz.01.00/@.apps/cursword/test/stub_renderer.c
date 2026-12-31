/* stub_renderer.c - stands where khtpm_core_render.+x stands in a scratch house (harness cursword_do): no window, it only runs the package's <module>, the real halo_ez.
 * argv as `halo_ez open` passes it: <house> <xhtpm> <pkg>. The module leaves when this parent is gone; alarm() ends a forgotten one. */
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
int main(int argc, char **argv) {
    char bin[4200]; if (argc < 4) return 2;
    snprintf(bin, sizeof bin, "%s/ops/+x/halo_ez.+x", argv[3]);
    alarm(120);
    pid_t pid = fork();
    if (pid == 0) { execl(bin, bin, argv[1], argv[3], (char *)NULL); _exit(127); }
    int st; return pid > 0 && waitpid(pid, &st, 0) == pid ? 0 : 1;
}
