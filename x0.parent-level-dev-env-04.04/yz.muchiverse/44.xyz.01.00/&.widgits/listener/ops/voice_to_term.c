/* voice_to_term - ONE spoken utterance typed into a cli-hq tab: voice_to_term <cli-hq instance folder> [--enter] [--file in.wav] [--max-s N] [--wait-s N] [--prompt "hot words"] [--consent owner|synthetic] [--data DIR]
 * (BOOK 19.audio/HOTSPRINGS-VOICE-MODE-DESIGN.md, first slice, 2026-12-28.) Glue only, no new audio code: 1. listen_capture (the microphone, or --file for a test) records ONE utterance and stops on a real pause;
 * 2. hear (whisper.cpp tiny.en behind a speech gate) turns it into text; 3. cli_hq_manager ctl <folder> SEND '<text>' types it into the active tab of that window (the manager's own agent channel).
 * The text is typed WITHOUT Enter unless --enter is given, so the owner sees it and decides (a shell prompt must never run a misheard command); with --enter a carriage return is sent after it.
 * Text safety: only printable ASCII is kept (anything else becomes a space), a backslash is doubled (the SEND escape), runs of spaces collapse, and the text goes out in pieces of at most 200 characters because
 * the manager reads one SEND line into a 512 byte buffer. Exit 0 = typed, 3 = no speech heard (nothing typed), 1 = a step failed, 2 = usage. The microphone is opened only by this op's run, which only a person's arm action starts
 * (the listener's privacy rails: indicator file, one ledger row, no audio kept). Siblings are found next to this binary (ops/+x) and the manager in the window's own folder (<folder>/ops/+x/cli_hq_manager.+x). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#define PL 4096
#define CHUNK 200
static char g_self[PL];
static int run_to(const char *capture_path, char *const argv[]) { /* fork+exec, stdout to capture_path (or inherited when NULL); returns the exit code */
    pid_t p = fork();
    if (p < 0) return -1;
    if (p == 0) {
        if (capture_path) { int fd = open(capture_path, O_WRONLY | O_CREAT | O_TRUNC, 0600); if (fd < 0) _exit(126); dup2(fd, 1); close(fd); }
        execv(argv[0], argv); _exit(127);
    }
    int st = 0; if (waitpid(p, &st, 0) < 0) return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static void sibling(const char *name, char *out, size_t cap) { snprintf(out, cap, "%.*s/%s", (int)(strrchr(g_self, '/') - g_self), g_self, name); }
int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: voice_to_term <cli-hq instance folder> [--enter] [--file in.wav] [--max-s N] [--wait-s N] [--prompt \"hot words\"] [--consent owner|synthetic] [--data DIR]\n"); return 2; }
    const char *folder = argv[1], *file = NULL, *maxs = "30", *waits = "15", *prompt = NULL, *consent = "owner", *data = NULL; int enter = 0;
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--enter")) enter = 1;
        else if (!strcmp(argv[i], "--file") && i + 1 < argc) file = argv[++i];
        else if (!strcmp(argv[i], "--max-s") && i + 1 < argc) maxs = argv[++i];
        else if (!strcmp(argv[i], "--wait-s") && i + 1 < argc) waits = argv[++i];
        else if (!strcmp(argv[i], "--prompt") && i + 1 < argc) prompt = argv[++i];
        else if (!strcmp(argv[i], "--consent") && i + 1 < argc) consent = argv[++i];
        else if (!strcmp(argv[i], "--data") && i + 1 < argc) data = argv[++i];
        else { fprintf(stderr, "voice_to_term: unknown argument %s\n", argv[i]); return 2; }
    }
    ssize_t n = readlink("/proc/self/exe", g_self, sizeof g_self - 1);
    if (n <= 0) { fprintf(stderr, "voice_to_term: cannot find myself\n"); return 1; }
    g_self[n] = 0;
    char cap[PL], hear[PL], mgr[PL], wav[PL], txt[PL];
    sibling("listen_capture.+x", cap, sizeof cap); sibling("hear.+x", hear, sizeof hear);
    snprintf(mgr, sizeof mgr, "%.2000s/ops/+x/cli_hq_manager.+x", folder);
    if (access(mgr, X_OK) != 0 || access(cap, X_OK) != 0 || access(hear, X_OK) != 0) { fprintf(stderr, "voice_to_term: missing a program (%s, %s or %s)\n", cap, hear, mgr); return 1; }
    const char *tmp = getenv("TMPDIR"); if (!tmp) tmp = "/tmp";
    snprintf(wav, sizeof wav, "%.1000s/vtt_%d.wav", tmp, (int)getpid()); snprintf(txt, sizeof txt, "%.1000s/vtt_%d.txt", tmp, (int)getpid());
    /* 1. record ONE utterance */
    char *a1[18]; int k = 0; a1[k++] = cap; a1[k++] = wav; a1[k++] = "--max-s"; a1[k++] = (char *)maxs; a1[k++] = "--wait-s"; a1[k++] = (char *)waits; a1[k++] = "--arm"; a1[k++] = (char *)(file ? "file" : "button");
    if (file) { a1[k++] = "--file"; a1[k++] = (char *)file; }
    if (data) { a1[k++] = "--data"; a1[k++] = (char *)data; }
    a1[k] = NULL;
    int rc = run_to("/dev/null", a1);
    if (rc == 3) { fprintf(stderr, "voice_to_term: no speech heard, nothing typed\n"); unlink(wav); return 3; }
    if (rc != 0) { fprintf(stderr, "voice_to_term: listen_capture failed (%d)\n", rc); unlink(wav); return 1; }
    /* 2. transcribe (the speech gate lives in hear; the wav is deleted at once) */
    char *a2[12]; k = 0; a2[k++] = hear; a2[k++] = wav; a2[k++] = "--consent"; a2[k++] = (char *)consent;
    if (prompt) { a2[k++] = "--prompt"; a2[k++] = (char *)prompt; }
    if (data) { a2[k++] = "--data"; a2[k++] = (char *)data; }
    a2[k] = NULL;
    rc = run_to(txt, a2); unlink(wav);
    if (rc == 3) { fprintf(stderr, "voice_to_term: no speech heard, nothing typed\n"); unlink(txt); return 3; }
    if (rc != 0) { fprintf(stderr, "voice_to_term: hear failed (%d)\n", rc); unlink(txt); return 1; }
    FILE *f = fopen(txt, "r"); if (!f) return 1;
    char raw[2048]; size_t got = fread(raw, 1, sizeof raw - 1, f); fclose(f); unlink(txt); raw[got] = 0;
    /* 3. clean: printable ASCII only, one space between words, backslash doubled for the SEND escape */
    char clean[4400]; size_t m = 0; int sp = 1;
    for (size_t i = 0; i < got && m < sizeof clean - 3; i++) {
        unsigned char c = (unsigned char)raw[i];
        if (c < 32 || c > 126) c = ' ';
        if (c == ' ') { if (!sp) clean[m++] = ' '; sp = 1; continue; }
        sp = 0; if (c == '\\') clean[m++] = '\\';
        clean[m++] = (char)c;
    }
    while (m && clean[m - 1] == ' ') m--;
    clean[m] = 0;
    if (!m) { fprintf(stderr, "voice_to_term: empty transcript, nothing typed\n"); return 3; }
    /* 4. type it, in pieces that fit the manager's line buffer; never split a doubled backslash */
    size_t pos = 0;
    while (pos < m) {
        size_t len = m - pos < CHUNK ? m - pos : CHUNK;
        if (len < m - pos) { size_t b = 0; for (size_t i = pos + len; i > pos && clean[i - 1] == '\\'; i--) b++; if (b & 1) len--; }
        char piece[CHUNK + 4]; memcpy(piece, clean + pos, len); piece[len] = 0;
        char *a3[] = { mgr, "ctl", (char *)folder, "SEND", piece, NULL };
        if (run_to(NULL, a3) != 0) { fprintf(stderr, "voice_to_term: the manager refused the text\n"); return 1; }
        pos += len;
    }
    if (enter) { char *a4[] = { mgr, "ctl", (char *)folder, "SEND", "\\r", NULL }; if (run_to(NULL, a4) != 0) return 1; }
    printf("%s\n", clean);
    return 0;
}
