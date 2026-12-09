/* ui_cue_op - the capped writer of the desktop UI cue file (#.desktop/ui_cue.txt). RUNTIME-FILE-GROWTH-STANDARD: every file a writer appends to is capped by the writer.
 *   ui_cue_op <cue file> <clock ms> <pid> <name>
 * Appends the line `<clock ms> <pid> <name>` and then keeps only the newest UI_CUE_KEEP (200) lines. Past that, the file is rewritten with its last 200 lines
 * through a temp file and rename (the temp name is <file>.captmp.<pid>, removed on failure). A legacy file of any size is read from its last 1 MB only.
 * Fields: clock ms and pid are digits; name is [A-Za-z0-9_-]. Exit 0 written, 2 usage or a bad field (nothing written), 1 I/O failure (the line may be lost).
 * Used by doom_event.sh (the Doom fire writes one `shot` line). The khtpm renderer still appends its own cues (ui_cue_ex in khtpm_core_render.c, stops at 256 KB);
 * the player (ui_sound_player.c) reads by byte offset and treats a shrink as a restart, so a trim can replay at most the 200 kept lines, and each is older than the
 * 150 ms stale window, so it is dropped. Race: a line another process appends between this op's read and its rename is lost (cues are presentation only).
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o ops/+x/ui_cue_op.+x ops/ui_cue_op.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
#define UI_CUE_KEEP 200
#define UI_CUE_LINE 96
#define UI_CUE_TAIL (1024L * 1024L)

static int good_field(const char *s, int digits_only) {
    if (!*s) return 0;
    for (const char *p = s; *p; p++) {
        int digit = *p >= '0' && *p <= '9';
        if (digits_only) {
            if (!digit) return 0;
        } else if (!(digit || (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || *p == '_' || *p == '-')) {
            return 0;
        }
    }
    return 1;
}

/* keep the newest UI_CUE_KEEP lines of path; returns 0 when the file is fine or was rewritten, 1 on I/O failure */
static int trim_to_keep(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 1;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 1; }
    long size = ftell(f);
    if (size < 0) { fclose(f); return 1; }
    long from = size > UI_CUE_TAIL ? size - UI_CUE_TAIL : 0;
    if (fseek(f, from, SEEK_SET) != 0) { fclose(f); return 1; }
    char *buf = malloc((size_t)(size - from) + 1);
    if (!buf) { fclose(f); return 1; }
    size_t got = fread(buf, 1, (size_t)(size - from), f);
    fclose(f);
    size_t off = 0;
    if (from > 0) {                       /* the first line of a tail read may be cut: start after its newline */
        while (off < got && buf[off] != '\n') off++;
        if (off < got) off++;
    }
    long lines = 0;
    for (size_t i = off; i < got; i++) if (buf[i] == '\n') lines++;
    if (lines <= UI_CUE_KEEP) { free(buf); return 0; }
    long skip = lines - UI_CUE_KEEP;
    while (skip > 0 && off < got) if (buf[off++] == '\n') skip--;
    char tmp[4096];
    if (snprintf(tmp, sizeof tmp, "%s.captmp.%ld", path, (long)getpid()) >= (int)sizeof tmp) { free(buf); return 1; }
    FILE *o = fopen(tmp, "wb");
    if (!o) { free(buf); return 1; }
    size_t want = got - off;
    size_t w = fwrite(buf + off, 1, want, o);
    int ok = (fclose(o) == 0) && w == want;
    free(buf);
    if (!ok || rename(tmp, path) != 0) { unlink(tmp); return 1; }
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 5) {
        fprintf(stderr, "usage: ui_cue_op <cue file> <clock ms> <pid> <name>\n");
        return 2;
    }
    if (!good_field(argv[2], 1) || !good_field(argv[3], 1) || !good_field(argv[4], 0)) {
        fprintf(stderr, "ui_cue_op: bad field (clock ms and pid are digits, name is [A-Za-z0-9_-])\n");
        return 2;
    }
    char line[UI_CUE_LINE];
    int n = snprintf(line, sizeof line, "%s %s %s\n", argv[2], argv[3], argv[4]);
    if (n <= 0 || n >= (int)sizeof line) return 2;
    int fd = open(argv[1], O_WRONLY | O_APPEND | O_CREAT, 0644);
    if (fd < 0) return 1;
    ssize_t w = write(fd, line, (size_t)n);
    close(fd);
    if (w != n) return 1;
    return trim_to_keep(argv[1]);
}
