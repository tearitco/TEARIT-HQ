/* voice_set - change one voice's volume or mute in <data>/voice_volume.txt: voice_set [--data DIR] <opus|sonnet> <+10|-10|mute>
 * Rows: opus=135, sonnet=75, opus_mute=0, sonnet_mute=0; a missing file or row means exactly those. Volume stays inside 10..200; mute flips the mute row.
 * The other rows are kept. Written to voice_volume.txt.tmp, then renamed. Data default ~/.local/share/house-listener. Exit 0 done, 1 a file step failed, 2 usage. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/file.h>
#include <sys/stat.h>
#define PL 4096
static int usage(void) { fprintf(stderr, "usage: voice_set [--data DIR] <opus|sonnet> <+10|-10|mute>\n"); return 2; }
int main(int argc, char **argv) {
    const char *data = NULL; int i = 1;
    if (argc > 2 && !strcmp(argv[1], "--data")) { data = argv[2]; i = 3; }
    if (argc - i < 2) return usage();      /* a window adds two words of its own to every action: ignored */
    const char *who = argv[i], *word = argv[i + 1];
    if (strcmp(who, "opus") && strcmp(who, "sonnet")) return usage();
    int mute = !strcmp(word, "mute"), step = !strcmp(word, "+10") ? 10 : !strcmp(word, "-10") ? -10 : 0;
    if (!mute && !step) return usage();
    char dd[PL], path[PL + 32], tmp[PL + 40], key[32];
    if (data) snprintf(dd, sizeof dd, "%.4000s", data); else { const char *hm = getenv("HOME"); snprintf(dd, sizeof dd, "%.2000s/.local/share/house-listener", hm ? hm : "."); }
    snprintf(path, sizeof path, "%s/voice_volume.txt", dd); snprintf(tmp, sizeof tmp, "%s.tmp", path);
    snprintf(key, sizeof key, "%s%s", who, mute ? "_mute" : "");
    size_t kl = strlen(key);
    mkdir(dd, 0700);                                                  /* there already is fine */
    int lfd = open(dd, O_RDONLY | O_CLOEXEC); if (lfd >= 0) flock(lfd, LOCK_EX);   /* two quick presses take turns; released at exit */
    int val = mute ? 0 : !strcmp(who, "opus") ? 135 : 75;
    FILE *in = fopen(path, "r");
    if (!in && errno != ENOENT) { perror("voice_set: cannot read voice_volume.txt"); return 1; }
    char *line = NULL; size_t cap = 0;
    if (in) { while (getline(&line, &cap, in) > 0) if (!strncmp(line, key, kl) && line[kl] == '=') val = atoi(line + kl + 1); }
    if (mute) val = !val; else { val += step; if (val < 10) val = 10; if (val > 200) val = 200; }
    FILE *out = fopen(tmp, "w");
    if (!out) { perror("voice_set: cannot write voice_volume.txt.tmp"); return 1; }
    int done = 0;
    if (in) {
        rewind(in);
        ssize_t n;
        while ((n = getline(&line, &cap, in)) > 0) {
            if (!strncmp(line, key, kl) && line[kl] == '=') { if (!done) fprintf(out, "%s=%d\n", key, val); done = 1; continue; }
            fputs(line, out); if (line[n - 1] != '\n') fputc('\n', out);
        }
        fclose(in);
    }
    if (!done) fprintf(out, "%s=%d\n", key, val);
    free(line);
    int bad = ferror(out); if (fclose(out) != 0) bad = 1;
    if (bad || rename(tmp, path) != 0) { perror("voice_set: cannot save voice_volume.txt"); unlink(tmp); return 1; }
    return 0;
}
