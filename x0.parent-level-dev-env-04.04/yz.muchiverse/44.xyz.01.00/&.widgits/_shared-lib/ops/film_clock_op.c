/* film_clock_op - set or clear the ENGINE'S FILM CLOCK of one board session (2026-12-22, D267; the engine side is `bv_film_clock_load` in board-viewer/ops/bv_render_3d.c).
 * While <session>/pieces/system/film_clock.txt holds a positive integer, every animation clock of that session's engine reads it (CLOCK_MONOTONIC milliseconds) instead of the real time, so a film tool can
 * render any moment of a stamp-driven animation (kickback, muzzle flash, walk, attack, hurt, death) exactly, in slow motion or at an exact frame rate. Removing the file returns the real clock.
 * Usage: film_clock_op <session_dir> set <ms>     write the clock (atomic: temp file then rename); <ms> a positive integer
 *        film_clock_op <session_dir> clear        remove it (no file = real time); exits 0 even when there was none
 *        film_clock_op <session_dir> show         print `FILM_CLOCK <ms>` or `FILM_CLOCK off`
 * Exit: 0 ok, 2 usage / bad number, 3 the session has no pieces/system folder, 4 write failed.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/film_clock_op.+x ops/film_clock_op.c */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: film_clock_op <session_dir> set <ms> | clear | show\n"); return 2; }
    char dir[PATH_MAX], path[PATH_MAX + 32], tmp[PATH_MAX + 32]; struct stat st;
    if (snprintf(dir, sizeof dir, "%s/pieces/system", argv[1]) >= (int)sizeof dir || stat(dir, &st) != 0 || !S_ISDIR(st.st_mode)) { fprintf(stderr, "ERR no pieces/system in %s\n", argv[1]); return 3; }
    snprintf(path, sizeof path, "%s/film_clock.txt", dir); snprintf(tmp, sizeof tmp, "%s/film_clock.txt.tmp", dir);
    if (!strcmp(argv[2], "set")) {
        if (argc != 4) { fprintf(stderr, "ERR usage: set <ms>\n"); return 2; }
        char *e = NULL; errno = 0; long long v = strtoll(argv[3], &e, 10);
        if (errno || !e || *e || v <= 0) { fprintf(stderr, "ERR bad ms %s\n", argv[3]); return 2; }
        FILE *f = fopen(tmp, "w"); if (!f) return 4;
        if (fprintf(f, "%lld\n", v) < 0 || fclose(f) != 0 || rename(tmp, path) != 0) { remove(tmp); return 4; }
        printf("FILM_CLOCK %lld\n", v); return 0;
    }
    if (!strcmp(argv[2], "clear")) { if (remove(path) != 0 && errno != ENOENT) return 4; printf("FILM_CLOCK off\n"); return 0; }
    if (!strcmp(argv[2], "show")) { FILE *f = fopen(path, "r"); long long v = 0; if (f) { if (fscanf(f, "%lld", &v) != 1) v = 0; fclose(f); } if (v > 0) printf("FILM_CLOCK %lld\n", v); else printf("FILM_CLOCK off\n"); return 0; }
    fprintf(stderr, "ERR unknown verb %s\n", argv[2]); return 2;
}
