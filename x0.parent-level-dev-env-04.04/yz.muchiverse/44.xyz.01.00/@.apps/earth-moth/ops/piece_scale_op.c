/* piece_scale_op.c - the ONE action behind an on-screen scale button (owner 2026-12-21: "add a button to scale it manually ... not guessing").
 *   piece_scale_op <house> <book> <page[,page...]> <piece id> <factor> [raise]   (a comma list runs the op once per page)
 * With the 6th word `raise` the number is an ALTITUDE DELTA in cells (place_piece_op raise: the piece moves up or down); without it the number multiplies the ledger scale (2026-12-21).
 * Page folder: <house>/@.apps/<book>/<book>-pchq/pieces/system/maps/<book>/<page>/ with camera.pdl (rows GLOBE | N | R and PROJECT | k), pieces.pdl (the ledger) and geom3d.txt.
 * Steps: (1) place_piece_op scale: appends GONE + PIECE with scale x factor to the ledger (the ledger is the only authority); (2) piece_project_op: rewrites geom3d.txt from the live pieces
 * (scale printed = ledger scale x k, k from the PROJECT row, default 1); (3) appends ONE byte to geom3d.marker: the engine reloads the geometry when that file grows. Prints
 * `scaled <id> <ledger scale> shapes=<n>`. Any step failing stops the chain with that step's exit code mapped to 4 (unknown piece), 2 (bad input) or 1 (anything else) and leaves the marker untouched.
 * No shell metacharacter is accepted in an argument (the button row is run by a shell): only [A-Za-z0-9_.-] and spaces in a book label are refused too, use the folder id.
 * Tools used (same book): ops/+x/place_piece_op.+x, piece_project_op.+x, latlon_cell_op.+x; models in <house>/@.apps/<book>/models. Judge: jobs/piece_scale_judge.txt.
 * Build: gcc -std=gnu11 -O2 -Wall -Wextra -o ops/+x/piece_scale_op.+x ops/piece_scale_op.c */
#define _GNU_SOURCE
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define PB 4352
static int idok(const char *s) {
    if (!*s) {
        return 0;
    }
    for (; *s; s++) {
        if (!isalnum((unsigned char)*s) && *s != '_' && *s != '-' && *s != '.') {
            return 0;
        }
    }
    return 1;
}
static int run(char *const argv[], char *capture, size_t cap) {
    int fd[2];
    if (pipe(fd) != 0) {
        return -1;
    }
    pid_t c = fork();
    if (c == 0) {
        dup2(fd[1], 1);
        close(fd[0]);
        close(fd[1]);
        execv(argv[0], argv);
        _exit(127);
    }
    close(fd[1]);
    size_t n = 0;
    ssize_t r;
    while (capture && n + 1 < cap && (r = read(fd[0], capture + n, cap - 1 - n)) > 0) {
        n += (size_t)r;
    }
    if (capture) {
        capture[n] = 0;
        capture[strcspn(capture, "\r\n")] = 0;
    }
    close(fd[0]);
    int st = 0;
    waitpid(c, &st, 0);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
int main(int argc, char **argv) {
    if (argc != 6 && argc != 7) {
        fprintf(stderr, "usage: piece_scale_op <house> <book> <page> <piece id> <factor> [raise]\n");
        return 2;
    }
    const char *house = argv[1], *book = argv[2], *page = argv[3], *id = argv[4], *factor = argv[5];
    const char *verb = argc == 7 ? argv[6] : "scale";
    if (strcmp(verb, "scale") != 0 && strcmp(verb, "raise") != 0) {
        fprintf(stderr, "piece_scale_op: the 6th word must be raise\n");
        return 2;
    }
    if (strchr(page, ',') != NULL) {   /* several pages at once (2026-12-21): `planet_charlie,planet_delta` runs this op once per page (a child each) so the pages stay identical; the worst exit code wins */
        char list[256];
        int worst = 0;
        snprintf(list, sizeof list, "%s", page);
        for (char *tok = strtok(list, ","); tok != NULL; tok = strtok(NULL, ",")) {
            char out1[256];
            char *cav[8] = { "/proc/self/exe", (char *)house, (char *)book, tok, (char *)id, (char *)factor, (char *)(argc == 7 ? verb : NULL), NULL };
            int crc = run(cav, out1, sizeof out1);
            if (crc != 0 && crc > worst) {
                worst = crc;
            }
            if (crc == 0) {
                printf("%s [%s]\n", out1, tok);
            }
        }
        return worst;
    }
    if (!idok(book) || !idok(page) || !idok(id) || !idok(factor)) {
        fprintf(stderr, "piece_scale_op: refusing an argument with other characters than letters, digits, _ - .\n");
        return 2;
    }
    char dir[PB], cam[PB], ledger[PB], geom[PB], marker[PB], pp[PB], pj[PB], ll[PB], models[PB];
    snprintf(dir, sizeof dir, "%s/@.apps/%s/%s-pchq/pieces/system/maps/%s/%s", house, book, book, book, page);
    snprintf(cam, sizeof cam, "%s/camera.pdl", dir);
    snprintf(ledger, sizeof ledger, "%s/pieces.pdl", dir);
    snprintf(geom, sizeof geom, "%s/geom3d.txt", dir);
    snprintf(marker, sizeof marker, "%s/geom3d.marker", dir);
    snprintf(pp, sizeof pp, "%s/@.apps/%s/ops/+x/place_piece_op.+x", house, book);
    snprintf(pj, sizeof pj, "%s/@.apps/%s/ops/+x/piece_project_op.+x", house, book);
    snprintf(ll, sizeof ll, "%s/@.apps/%s/ops/+x/latlon_cell_op.+x", house, book);
    snprintf(models, sizeof models, "%s/@.apps/%s/models", house, book);
    char n[32] = "200", r[32] = "92", k[32] = "1";
    FILE *f = fopen(cam, "r");
    if (!f) {
        fprintf(stderr, "piece_scale_op: no camera.pdl for %s/%s\n", book, page);
        return 1;
    }
    char ln[512];
    while (fgets(ln, sizeof ln, f)) {
        char a[64] = "", b[64] = "";
        if (!strncmp(ln, "GLOBE", 5) && sscanf(ln, "GLOBE | %63s | %63s", a, b) == 2) {
            snprintf(n, sizeof n, "%s", a);
            snprintf(r, sizeof r, "%s", b);
        } else if (!strncmp(ln, "PROJECT", 7) && sscanf(ln, "PROJECT | %63s", a) == 1) {
            snprintf(k, sizeof k, "%s", a);
        }
    }
    fclose(f);
    char out[256];
    char *scale_argv[] = { pp, (char *)verb, ledger, (char *)id, (char *)factor, NULL };
    int rc = run(scale_argv, out, sizeof out);
    if (rc != 0) {
        fprintf(stderr, "piece_scale_op: place_piece_op scale failed (%d)\n", rc);
        return rc == 4 ? 4 : (rc == 2 ? 2 : 1);
    }
    char sc[64] = "?";
    sscanf(out, "%*s %*s %*s %63s", sc);
    char proj_out[256];
    char *proj_argv[] = { pj, ledger, models, ll, n, r, k, geom, NULL };
    rc = run(proj_argv, proj_out, sizeof proj_out);
    if (rc != 0) {
        fprintf(stderr, "piece_scale_op: piece_project_op failed (%d)\n", rc);
        return 1;
    }
    FILE *m = fopen(marker, "a");
    if (!m) {
        fprintf(stderr, "piece_scale_op: cannot append to %s\n", marker);
        return 1;
    }
    fputc('x', m);
    fclose(m);
    int shapes = 0;
    sscanf(proj_out, "project pieces=%*d shapes=%d", &shapes);
    printf("%s %s %s shapes=%d\n", strcmp(verb, "raise") == 0 ? "raised" : "scaled", id, sc, shapes);
    return 0;
}
