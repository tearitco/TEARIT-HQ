/* verse_next_op - picks ONE random verse for the book-stack popup (design: 16.game/BOOK-STACK-VERSE-RIGHT-ARROW-DESIGN-2026-12-13.md).
 *   verse_next_op <rand|tao|all> <out.txt> [prev.txt]
 * rand: a random Bible verse from the Bible folder's bible_verses binary (it seeds rand() from the clock, so it is random).
 * tao:  a random chapter of the Tao Te Ching text (the same awk-equivalent scan as branches/tao/run.sh, done in C).
 * all:  rand or tao, one of the two at random.
 * The output is the picked text, word-wrapped at 70 columns, one line per row. When prev.txt is given, the new text is
 * never the same as the old one (up to 6 tries), so a Right press always shows a different verse.
 * Asset folders come from asset_root_op + data/asset_roots.pdl (the book's own resolver, not a copy of the path).
 * The book folder is found from this binary's own path (ops/+x/verse_next_op.+x -> book-stack): nothing is hardcoded.
 * Exit: 0 ok, 1 no verse (a folder or binary is missing: stderr says which), 2 usage.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/verse_next_op.+x verse_next_op.c */
#define _GNU_SOURCE
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>

#define PB 4096
#define BIG 16384
#define WRAP 70

/* run argv with stdout going to outfile; returns the exit status, -1 if it could not run */
static int run_to_file(char *const av[], const char *outfile, const char *cwd) {
    pid_t pid = fork(); if (pid < 0) return -1;
    if (pid == 0) {
        if (cwd && chdir(cwd) != 0) _exit(126);
        int fd = open(outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644); if (fd < 0) _exit(126);
        dup2(fd, 1); close(fd); execv(av[0], av); _exit(127);
    }
    int st = 0; if (waitpid(pid, &st, 0) < 0) return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

/* the first line of a file that the resolver printed (a folder path), without the newline */
static int first_line(const char *path, char *out, size_t n) {
    FILE *f = fopen(path, "r"); if (!f) return 0;
    int ok = fgets(out, (int)n, f) != NULL; fclose(f);
    if (ok) out[strcspn(out, "\r\n")] = 0;
    return ok && out[0];
}

/* read a whole text file into a buffer (capped); returns the length, -1 when missing */
static long slurp(const char *path, char *buf, size_t cap) {
    FILE *f = fopen(path, "rb"); if (!f) return -1;
    size_t n = fread(buf, 1, cap - 1, f); fclose(f); buf[n] = 0; return (long)n;
}

/* word-wrap the text at WRAP columns into out (one row per line); spaces separate words; a long word is cut */
static void wrap_to(FILE *out, const char *text) {
    int col = 0; const char *p = text;
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\r') p++;
        if (*p == '\n') { fputc('\n', out); col = 0; p++; continue; }
        if (!*p) break;
        const char *e = p; while (*e && *e != ' ' && *e != '\t' && *e != '\n' && *e != '\r') e++;
        int wl = 0; for (const char *q = p; q < e; q++) if ((((unsigned char)*q) & 0xC0) != 0x80) wl++;   /* characters, not bytes */
        if (col > 0 && col + 1 + wl > WRAP) { fputc('\n', out); col = 0; }
        if (col > 0) { fputc(' ', out); col++; }
        /* a long run is cut only BETWEEN characters: UTF-8 continuation bytes (10xxxxxx) never start a new column */
        for (const char *q = p; q < e; q++) {
            unsigned char c = (unsigned char)*q;
            int starts_char = (c & 0xC0) != 0x80;
            if (starts_char && col >= WRAP) { fputc('\n', out); col = 0; }
            fputc(*q, out);
            if (starts_char) col++;
        }
        p = e;
    }
    fputc('\n', out);
}

/* the book folder: this binary is <book>/ops/+x/verse_next_op.+x */
/* BOOK_STACK_DIR (tests only): a harness copy of this binary is not under the book, so the folder can be given. */
static int book_dir(char *out, size_t n) {
    const char *env = getenv("BOOK_STACK_DIR");
    if (env && *env) { snprintf(out, n, "%s", env); return 1; }
    char exe[PB]; ssize_t k = readlink("/proc/self/exe", exe, sizeof exe - 1); if (k <= 0) return 0; exe[k] = 0;
    char *s = strrchr(exe, '/'); if (!s) return 0; *s = 0;          /* .../ops/+x */
    s = strrchr(exe, '/'); if (!s) return 0; *s = 0;                /* .../ops    */
    s = strrchr(exe, '/'); if (!s) return 0; *s = 0;                /* .../<book> */
    snprintf(out, n, "%s", exe); return 1;
}

/* the house root: the book folder is <house>/_.monads/_.book-stack */
static int house_dir(const char *book, char *out, size_t n) {
    char tmp[PB]; snprintf(tmp, sizeof tmp, "%s", book);
    for (int up = 0; up < 2; up++) { char *s = strrchr(tmp, '/'); if (!s) return 0; *s = 0; }
    snprintf(out, n, "%s", tmp); return 1;
}

/* one Bible verse: bible_verses --short from the Bible folder's bible.ch2en.ran; raw text in *raw */
static int pick_bible(const char *house, const char *book, const char *raw, const char *rawdir) {
    char roots[2*BIG], mount[2*BIG], asset[2*BIG], dir[2*BIG];
    snprintf(roots, sizeof roots, "%s/pieces/reader/event_pkg/pages/page_1/data/asset_roots.pdl", book);
    snprintf(mount, sizeof mount, "%s/pieces/_shared/ensure_book_mount.sh", book);
    snprintf(asset, sizeof asset, "%s/&.widgits/_shared-lib/ops/+x/asset_root_op.+x", house);

    char rootfile[2*BIG]; snprintf(rootfile, sizeof rootfile, "%s.root", rawdir);
    char *av[] = { asset, roots, "bible", mount, NULL };
    if (run_to_file(av, rootfile, NULL) != 0 || !first_line(rootfile, dir, sizeof dir)) { unlink(rootfile); fprintf(stderr, "verse_next_op: no Bible folder (asset_root_op)\n"); return 0; }
    unlink(rootfile);
    char bdir[8*BIG]; snprintf(bdir, sizeof bdir, "%s/bible.ch2en.ran", dir);
    char bin[16*BIG]; snprintf(bin, sizeof bin, "%s/bible_verses", bdir);
    if (access(bin, X_OK) != 0) { fprintf(stderr, "verse_next_op: bible_verses not found in %s\n", bdir); return 0; }
    char *bv[] = { bin, "--short", "bible.en_translation.txt", "bible]ch.txt", NULL };
    if (run_to_file(bv, raw, bdir) != 0) { fprintf(stderr, "verse_next_op: bible_verses failed\n"); return 0; }
    return 1;
}

/* one Tao chapter, picked at random by counting "Chapter " lines (the same rule as branches/tao/run.sh) */
static int pick_tao(const char *house, const char *book, const char *raw, const char *rawdir) {
    char roots[2*BIG], mount[2*BIG], asset[2*BIG], share[2*BIG], text[4*BIG], shareraw[2*BIG];
    snprintf(roots, sizeof roots, "%s/pieces/reader/event_pkg/pages/page_1/data/asset_roots.pdl", book);
    snprintf(mount, sizeof mount, "%s/pieces/_shared/ensure_book_mount.sh", book);
    snprintf(asset, sizeof asset, "%s/&.widgits/_shared-lib/ops/+x/asset_root_op.+x", house);
    snprintf(shareraw, sizeof shareraw, "%s.share", rawdir);
    char *av[] = { asset, roots, "share", mount, NULL };
    if (run_to_file(av, shareraw, NULL) != 0 || !first_line(shareraw, share, sizeof share)) { fprintf(stderr, "verse_next_op: no share folder (asset_root_op)\n"); return 0; }
    unlink(shareraw);
    snprintf(text, sizeof text, "%s/tao-te-ching-tty/tao-te-ching]a1.txt", share);
    static char all[1 << 20]; long n = slurp(text, all, sizeof all);
    if (n <= 0) { fprintf(stderr, "verse_next_op: tao text not found at %s\n", text); return 0; }
    /* count the chapter heading lines first, then write only the picked chapter's body */
    int count = 0;
    for (char *line = all; *line; ) {
        char *eol = strchr(line, '\n'); size_t len = eol ? (size_t)(eol - line) : strlen(line);
        if (len >= 8 && strncmp(line, "Chapter ", 8) == 0) count++;
        line = eol ? eol + 1 : line + len;
    }
    if (count == 0) { fprintf(stderr, "verse_next_op: no chapters in the Tao text\n"); return 0; }
    srand((unsigned)time(NULL) ^ (unsigned)getpid());
    int pick = rand() % count + 1, seen = 0, on = 0;
    FILE *o = fopen(raw, "w"); if (!o) return 0;
    for (char *line = all; *line; ) {
        char *eol = strchr(line, '\n'); size_t len = eol ? (size_t)(eol - line) : strlen(line);
        if (len >= 8 && strncmp(line, "Chapter ", 8) == 0) { seen++; if (on) break; if (seen == pick) on = 1; }
        else if (on) { fwrite(line, 1, len, o); fputc('\n', o); }
        line = eol ? eol + 1 : line + len;
    }
    fclose(o); return 1;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: verse_next_op <rand|tao|all> <out.txt> [prev.txt]\n"); return 2; }
    const char *mode = argv[1], *out = argv[2], *prev = argc > 3 ? argv[3] : NULL;
    if (strcmp(mode, "rand") && strcmp(mode, "tao") && strcmp(mode, "all")) { fprintf(stderr, "verse_next_op: mode must be rand, tao or all\n"); return 2; }
    char book[PB], house[PB];
    if (argc > 0 && 0) return 0;
    if (!book_dir(book, sizeof book) || !house_dir(book, house, sizeof house)) { fprintf(stderr, "verse_next_op: cannot find the book folder\n"); return 1; }
    char rawdir[BIG], raw[BIG];
    snprintf(rawdir, sizeof rawdir, "%s.work", out);
    snprintf(raw, sizeof raw, "%s.raw", out);
    char prevbuf[PB] = "";
    if (prev) slurp(prev, prevbuf, sizeof prevbuf);
    srand((unsigned)time(NULL) ^ (unsigned)getpid());
    int ok = 0;
    for (int tries = 0; tries < 6 && !ok; tries++) {
        int use_tao = !strcmp(mode, "tao") || (!strcmp(mode, "all") && rand() % 2);
        int got = use_tao ? pick_tao(house, book, raw, rawdir) : pick_bible(house, book, raw, rawdir);
        if (!got) return 1;
        char text[1 << 16]; long n = slurp(raw, text, sizeof text); if (n <= 0) return 1;
        /* no repeat: compare the first 60 bytes with the text that is on screen now */
        if (prev && prevbuf[0] && strncmp(text, prevbuf, 60) == 0 && tries < 5) { sleep(1); continue; }   /* bible_verses seeds from the clock: wait a second so the next try differs */
        FILE *o = fopen(out, "w"); if (!o) return 1;
        wrap_to(o, text); fclose(o); ok = 1;
    }
    unlink(raw); unlink(rawdir);
    return ok ? 0 : 1;
}
