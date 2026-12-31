/* stub_model - stands in for `claude` and for `hai_chat` in the harness case cursword, so the case calls no real model and can count every call.
 * Appends to $STUB_LOG one "CALL" row, then each argument as "ARG [..]" and everything on stdin as "IN [..]".
 * $STUB_DIR/leak exists: answer with an email address. Also logs the folder it was run in.
 * $STUB_DIR/sleep exists: sleep 5 s (the time limit). $STUB_DIR/fail exists: exit 1. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int main(int argc, char **argv) {
    const char *log = getenv("STUB_LOG"), *dir = getenv("STUB_DIR"); if (!log || !dir) return 2;
    FILE *f = fopen(log, "a"); if (!f) return 2;
    char where[2048]; fputs("CALL\n", f); if (getcwd(where, sizeof where)) fprintf(f, "CWD [%s]\n", where); for (int i = 1; i < argc; i++) fprintf(f, "ARG [%s]\n", argv[i]);
    if (argc > 1 && !strcmp(argv[1], "-p")) { char in[8192]; size_t n = fread(in, 1, sizeof in - 1, stdin); in[n] = 0; fprintf(f, "IN [%s]\n", in); }
    fclose(f);
    char p[2048];
    snprintf(p, sizeof p, "%s/sleep", dir); if (!access(p, F_OK)) sleep(5);
    snprintf(p, sizeof p, "%s/fail", dir); if (!access(p, F_OK)) return 1;
    snprintf(p, sizeof p, "%s/leak", dir); if (!access(p, F_OK)) { puts("Your address is someone@example.edu"); return 0; }
    if (argc > 1 && !strcmp(argv[1], "turn")) puts("The hai stub answers. (confidence 42%)\n       why: stub");
    else puts("The haiku stub\nanswers.");
    return 0;
}
