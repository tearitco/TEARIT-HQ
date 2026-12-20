/* civ_film_op (2026-12-20): play a civ-planet game ON SCREEN and photograph it, the reusable half of the narrated video.
 * Usage: [FILM_SHOT=city|region|orbit] civ_film_op <house> <window_id> <out_dir> <turns> <x,y> [<x,y> ...]
 * Turn 0, then after each of <turns> End-turn presses, for every cell given: jump the camera there (earth_moth_op goto_cell), wait, nudge the engine, dump the window to out_dir/tTT_cN.png (dump_frame_png_op). The End-turn press is the STORED action of the game bar (gmbar_0_act in <house>/@.apps/rpg-edit-hq/state/game_ui.txt), so the ledger is the only authority and the page is refreshed by the same chain a real click runs.
 * The film is real photos of the real window; open every PNG before it goes into a deck. Exit 0 all shots written; 2 bad usage; 3 a step failed (message says which). Prints "SHOT <file>" per photo. The caller sets the window (the board must be on the civ page, game bar showing End turn). Slow on purpose (about 12 s a shot): the engine redraws on a nudge. Paths must not contain a single quote. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>

static int sh(const char *cmd) { return system(cmd); }
/* run a shell line that may hold single quotes (the stored action does): fork + execl sh -c, no extra quoting layer */
static int run_line(const char *line) {
    pid_t p = fork(); int st = 0;
    if (p < 0) return -1;
    if (p == 0) { { int fd = open("/dev/null", O_WRONLY); if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); } } execl("/bin/sh", "sh", "-c", line, (char *)NULL); _exit(127); }
    if (waitpid(p, &st, 0) < 0) return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

static int act_of(const char *house, char *out, size_t cap) {
    char p[4400], ln[20000]; FILE *f; int got = 0;
    snprintf(p, sizeof p, "%s/@.apps/rpg-edit-hq/state/game_ui.txt", house);
    f = fopen(p, "r");
    if (!f) return 0;
    while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, "gmbar_0_act=", 12)) { ln[strcspn(ln, "\r\n")] = 0; snprintf(out, cap, "%s", ln + 12); got = 1; }
    fclose(f);
    return got;
}
static int session_of(const char *house, char *out, size_t cap) {
    char p[4400], ln[4300]; FILE *f; int got = 0;
    snprintf(p, sizeof p, "%s/@.apps/rpg-edit-hq/board/state/ui.txt", house);
    f = fopen(p, "r");
    if (!f) return 0;
    while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, "bv_session=", 11)) { ln[strcspn(ln, "\r\n")] = 0; snprintf(out, cap, "%s", ln + 11); got = 1; break; }
    fclose(f);
    return got;
}
/* named shots (the FILM STANDARD, measured 2026-12-20 on the Earth civ page; see BOOK !.PRESENTATIONS... "Film standard"): yaw, pitch, pan x/y/z, z_level for camdir_op. city = one city and its units mid-frame; region = a wider view; orbit = the whole ball. */
static const char *shot_args(const char *name) {
    if (!strcmp(name, "region")) return "180 -50 0 0 6 -47";
    if (!strcmp(name, "orbit")) return "180 -60 0 0 6 -20";
    return "180 -75 0 0 0 -49";   /* city (default) */
}
static int shoot(const char *house, const char *win, const char *file, int x, int y, const char *shot) {
    char cmd[9000], sess[4400];
    if (!session_of(house, sess, sizeof sess)) { fprintf(stderr, "no board session\n"); return 3; }
    snprintf(cmd, sizeof cmd, "'%s/&.widgits/board-viewer/tools/+x/camdir_op.+x' shot '%s' %d %d %s >/dev/null", house, sess, x, y, shot_args(shot));
    if (sh(cmd) != 0) { fprintf(stderr, "camdir_op failed\n"); return 3; }
    sleep(3);
    snprintf(cmd, sizeof cmd, "'%s/&.widgits/board-viewer/tools/+x/bv_keys.+x' '%s' '~' >/dev/null", house, sess);
    sh(cmd);
    sleep(6);   /* the engine redraws on the nudge */
    snprintf(cmd, sizeof cmd, "'%s/&.widgits/_shared-lib/ops/+x/dump_frame_png_op.+x' '%s' '%s' >/dev/null 2>&1", house, win, file);
    if (sh(cmd) != 0) { fprintf(stderr, "dump failed\n"); return 3; }
    printf("SHOT %s\n", file);
    fflush(stdout);
    return 0;
}
int main(int argc, char **argv) {
    int turns, t, c;
    if (argc < 6) { fprintf(stderr, "usage: civ_film_op <house> <window_id> <out_dir> <turns> <x,y> [<x,y> ...]\n"); return 2; }
    turns = atoi(argv[4]);
    if (turns < 0 || turns > 60) return 2;
    for (c = 5; c < argc; c++) { int x, y; if (sscanf(argv[c], "%d,%d", &x, &y) != 2 || x < 0 || y < 0 || x > 199 || y > 199) return 2; }
    for (t = 0; t <= turns; t++) {
        if (t > 0) {
            static char act[20000];
            if (!act_of(argv[1], act, sizeof act)) { fprintf(stderr, "no end-turn action in game_ui.txt\n"); return 3; }
            setenv("HOUSE", argv[1], 1);
            { int rc_ = run_line(act); if (rc_ != 0) { fprintf(stderr, "end turn failed at %d (rc %d, act %zu bytes: %.70s)\n", t, rc_, strlen(act), act); return 3; } }
            sleep(4);   /* the feed rebuilds when the ledger grew */
        }
        for (c = 5; c < argc; c++) {
            int x, y; char file[4400];
            sscanf(argv[c], "%d,%d", &x, &y);
            snprintf(file, sizeof file, "%s/t%02d_c%d.png", argv[3], t, c - 4);
            if (shoot(argv[1], argv[2], file, x, y, getenv("FILM_SHOT") ? getenv("FILM_SHOT") : "city") != 0) return 3;
        }
    }
    return 0;
}
