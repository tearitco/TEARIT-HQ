/* voice_talk - one round of a spoken three-way conversation: the calling agent, a second Claude running in a cli-hq tab, and the owner at the microphone (2026-12-28).
 *   voice_talk <cli-hq instance folder> --log <that Claude's transcript .jsonl> [--say "text"] [--listen N] [--voice V] [--partner-voice V] [--wait-s N] [--ops DIR] [--mic-level N]
 *   --owner "words" replaces --listen: the words the always-on ear (voice_ear) already wrote down; no microphone is opened.
 * Order: 1. the agent's text is typed into the tab as `CLAUDE says: ...` and, meanwhile, spoken in --voice; 2. the partner's answer is read from its transcript (the screen can be redrawn, the transcript cannot) and spoken in --partner-voice;
 * 3. with --listen N the microphone is open for N seconds (cue sounds mark it), the words go to the partner as `OWNER says: ...`, and its answer is spoken. One voice at a time: a step starts when the sound before it has ended, and the
 * microphone never opens while a voice plays. Without --say only step 3 runs. Everything said is printed as `AGENT|`, `PARTNER|`, `OWNER|` lines, so the agent can answer in its next round.
 * SAFETY: words from a microphone may come from a television. Start the partner with NO tools (`claude --tools ''`). Text is cleaned to one line: control characters become spaces and a backslash is doubled (SEND reads escapes), so speech cannot press keys.
 * Needs jq. Runs voice_say and voice_to_term from its own folder (--ops replaces it in tests). Exit 0 done, 1 a step failed, 2 usage, 3 the partner did not answer in time, 4 nothing was heard. */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#define PL 4096
#define TL 4000
static char g_ops[PL], g_mgr[PL + 64];
static const char *g_folder, *g_log;
static int g_wait = 60;

static pid_t start(char *const av[], int out) {
    pid_t p = fork();
    if (p == 0) { int n = open("/dev/null", O_RDWR); if (n >= 0) { dup2(n, 0); dup2(out >= 0 ? out : n, 1); } execvp(av[0], av); _exit(127); }
    return p;
}
static int join(pid_t p) { int st; if (p < 0 || waitpid(p, &st, 0) < 0) return -1; return WIFEXITED(st) ? WEXITSTATUS(st) : -1; }
static int capture(char *const av[], char *buf, size_t cap) {
    int fd[2]; size_t n = 0; ssize_t g; char drop[512]; pid_t p;
    if (pipe2(fd, O_CLOEXEC)) return -1;
    p = start(av, fd[1]); close(fd[1]);
    while ((g = read(fd[0], n < cap - 1 ? buf + n : drop, n < cap - 1 ? cap - 1 - n : sizeof drop)) > 0) if (n < cap - 1) n += (size_t)g;
    close(fd[0]); buf[n] = 0;
    while (n && (buf[n - 1] == '\n' || buf[n - 1] == ' ')) buf[--n] = 0;
    return join(p);
}
static pid_t speak(const char *as, const char *voice, const char *vol, const char *text) {
    char op[PL + 32]; snprintf(op, sizeof op, "%s/voice_say.+x", g_ops);
    char *a[] = { op, "--fast", "--as", (char *)as, "--voice", (char *)voice, "--max-chars", "500", "--text", (char *)text, vol ? "--volume" : NULL, (char *)vol, NULL };   /* no vol: voice_say reads voice_volume.txt */
    return start(a, -1);
}
/* type one line into the tab, in pieces that fit the manager's buffer, then Enter */
static int tell(const char *who, const char *text) {
    char line[TL * 2 + 64], piece[160]; size_t n, i, k;
    n = (size_t)snprintf(line, sizeof line, "%s says: ", who);
    for (; *text && n < sizeof line - 3; text++) { if (*text == '\\') line[n++] = '\\'; line[n++] = (unsigned char)*text < 32 || *text == 127 ? ' ' : *text; }
    line[n] = 0;
    for (i = 0; i <= n; i += k) {
        k = n - i < 150 ? n - i : 150;
        if (i + k < n) { size_t b = 0, j; for (j = i + k; j > i && line[j - 1] == '\\'; j--) b++; if (b & 1) k--; while (k > 1 && ((unsigned char)line[i + k] & 0xC0) == 0x80) k--; }
        if (k) memcpy(piece, line + i, k);
        piece[k] = 0;
        if (k == 0) { strcpy(piece, "\\r"); usleep(400000); }     /* a paste and its Enter in one read count as text */
        char *a[] = { g_mgr, "ctl", (char *)g_folder, "SEND", piece, NULL };
        if (join(start(a, -1)) != 0) return 1;
        if (k == 0) break;
    }
    return 0;
}
/* number of finished answers in the transcript; the last one's text in out */
static int answers(char *out, size_t cap) {
    char num[32]; if (access(g_log, R_OK) != 0) { *out = 0; return 0; }
    char *c[] = { "jq", "-rn", "[inputs | select(.type==\"assistant\" and .message.stop_reason==\"end_turn\") | .message.content[]? | select(.type==\"text\")] | length", (char *)g_log, NULL };
    char *t[] = { "jq", "-rn", "[inputs | select(.type==\"assistant\" and .message.stop_reason==\"end_turn\") | .message.content[]? | select(.type==\"text\") | .text] | last // \"\" | gsub(\"\\\\s+\"; \" \")", (char *)g_log, NULL };
    if (capture(c, num, sizeof num) != 0) return -1;      /* a half-written last line: try again later */
    if (capture(t, out, cap) != 0) return -1;
    { char *s = strstr(out, " says: "); if (s && s - out < 24 && !memchr(out, '.', (size_t)(s - out))) memmove(out, s + 7, strlen(s + 7) + 1); }     /* the partner may copy the `NAME says:` tag: do not read it aloud */
    return atoi(num);
}
static int reply(int before, char *out, size_t cap) {
    time_t end = time(NULL) + g_wait;
    while (time(NULL) < end) { if (answers(out, cap) > before) return 0; usleep(500000); }
    return 3;
}
int main(int c, char **v) {
    const char *say = NULL, *heard = NULL, *name = "OPUS", *va = "opus", *vb = "sonnet", *vol = NULL, *mic = "20"; int listen = 0, i, n, rc, told = 0; static char t[TL], own[TL];
    ssize_t l = readlink("/proc/self/exe", g_ops, sizeof g_ops - 1); if (l > 0) { g_ops[l] = 0; *strrchr(g_ops, '/') = 0; }
    for (i = 2; i + 1 < c; i += 2) {
        if (!strcmp(v[i], "--say")) say = v[i + 1]; else if (!strcmp(v[i], "--owner")) heard = v[i + 1]; else if (!strcmp(v[i], "--name")) name = v[i + 1]; else if (!strcmp(v[i], "--partner-volume")) vol = v[i + 1]; else if (!strcmp(v[i], "--log")) g_log = v[i + 1]; else if (!strcmp(v[i], "--listen")) listen = atoi(v[i + 1]);
        else if (!strcmp(v[i], "--voice")) va = v[i + 1]; else if (!strcmp(v[i], "--partner-voice")) vb = v[i + 1]; else if (!strcmp(v[i], "--wait-s")) g_wait = atoi(v[i + 1]);
        else if (!strcmp(v[i], "--mic-level")) mic = v[i + 1]; else if (!strcmp(v[i], "--ops")) snprintf(g_ops, sizeof g_ops, "%s", v[i + 1]); else break;
    }
    if (c < 4 || i != c || !g_log || (!say && !listen && !heard) || (listen && heard) || listen < 0 || listen > 60 || g_wait < 1) { fprintf(stderr, "usage: voice_talk <cli-hq instance> --log <transcript.jsonl> [--say text] [--name MINE] [--listen 1..60 | --owner words] [--voice V] [--partner-voice V] [--wait-s N]\n"); return 2; }
    g_folder = v[1]; snprintf(g_mgr, sizeof g_mgr, "%s/ops/+x/cli_hq_manager.+x", g_folder);
    if (access(g_mgr, X_OK) != 0) { fprintf(stderr, "voice_talk: no cli-hq instance at %s\n", g_folder); return 1; }
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (say) {
        do n = answers(t, sizeof t); while (n < 0);
        pid_t p = speak(name, va, NULL, say); printf("AGENT|%s\n", say);
        told = tell(name, say); rc = told ? 1 : reply(n, t, sizeof t);
        pid_t q = rc ? -1 : speak("Sonnet", vb, vol, t);                         /* gets ready while the first voice still talks; the speaker lock keeps the order */
        if (join(p) != 0) fprintf(stderr, "voice_talk: my own voice failed\n");
        if (rc) { fprintf(stderr, "voice_talk: no answer from the partner\n"); return rc; }
        printf("PARTNER|%s\n", t);
        if (join(q) != 0) { fprintf(stderr, "voice_talk: the partner's voice failed\n"); return 1; }
    }
    if (listen || heard) {
        char op[PL + 32], sec[16]; snprintf(op, sizeof op, "%s/voice_to_term.+x", g_ops); snprintf(sec, sizeof sec, "%d", listen);
        char *a[] = { op, (char *)g_folder, "--no-term", "--seconds", sec, "--mic-level", (char *)mic, NULL };
        if (heard) { snprintf(own, sizeof own, "%s", heard); rc = 0; } else rc = capture(a, own, sizeof own);
        if (rc == 3 || (rc == 0 && !*own)) { printf("OWNER|\n"); return 4; }
        if (rc) { fprintf(stderr, "voice_talk: listening failed (%d)\n", rc); return 1; }
        printf("OWNER|%s\n", own);
        do n = answers(t, sizeof t); while (n < 0);
        if (tell("OWNER", own)) return 1;
        if (reply(n, t, sizeof t)) { fprintf(stderr, "voice_talk: no answer from the partner\n"); return 3; }
        printf("PARTNER|%s\n", t);
        if (join(speak("Sonnet", vb, vol, t)) != 0) { fprintf(stderr, "voice_talk: the partner's voice failed\n"); return 1; }
    }
    return 0;
}
