/* lan_ws_client <ip> <port> <command>... : a small test visitor for lan_web_op (harness case lan_web). Prints what the server does.
 *   open:A[:origin]  WebSocket visitor A connects ("A status=101"); origin default http://<ip>:<port>
 *   send:A:<text>    one masked text frame            big:A:<n>   a text frame "M" + n times x
 *   close:A          A leaves                          wait:<ms>   print what arrives ("A< text", tabs shown as ~; "A closed code=N")
 *   flood:A:<n>      n messages "Mf" at once
 *   idle:I           a connection that sends half a request and waits: "I dropped after=<s>s" when the server gives up (waits 20 s)
 *   hold:<n>         n connections that say nothing, kept open until this program ends */
#include <arpa/inet.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static int fd[26]; static unsigned char buf[26][65536]; static size_t len[26];
static struct sockaddr_in to;
static double mono(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static int dial(void) {
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0 || connect(s, (struct sockaddr *)&to, sizeof(to))) { perror("connect"); exit(1); }
    return s;
}
static void frame(int who, int op, const char *d, size_t n) {
    unsigned char *f = malloc(n + 8); size_t h = 0; const unsigned char m[4] = { 1, 2, 3, 4 };
    f[h++] = (unsigned char)(0x80 | op);
    if (n < 126) f[h++] = (unsigned char)(0x80 | n); else { f[h++] = 0x80 | 126; f[h++] = (unsigned char)(n >> 8); f[h++] = (unsigned char)n; }
    memcpy(f + h, m, 4); h += 4;
    for (size_t i = 0; i < n; i++) f[h + i] = (unsigned char)d[i] ^ m[i & 3];
    if (fd[who] >= 0 && write(fd[who], f, h + n) < 0) printf("%c write-failed\n", 'A' + who);
    free(f);
}
static void show(int who) {
    for (;;) {
        unsigned char *b = buf[who]; size_t n, h = 2;
        if (len[who] < 2) return;
        n = b[1] & 127; if (n == 126) { if (len[who] < 4) return; n = (size_t)b[2] << 8 | b[3]; h = 4; }
        if (len[who] < h + n) return;
        int op = b[0] & 15;
        if (op == 9) frame(who, 10, (const char *)b + h, n);
        if (op == 1) { printf("%c< ", 'A' + who); for (size_t i = 0; i < n; i++) putchar(b[h + i] == '\t' ? '~' : b[h + i]); putchar('\n'); }
        else if (op == 8) printf("%c closed code=%d\n", 'A' + who, n >= 2 ? b[h] << 8 | b[h + 1] : 0);
        memmove(b, b + h + n, len[who] - h - n); len[who] -= h + n;
    }
}
static void drain(int ms) {
    double end = mono() + ms / 1000.0;
    for (;;) {
        struct pollfd p[26]; int who[26], n = 0, left = (int)((end - mono()) * 1000);
        if (left <= 0) return;
        for (int i = 0; i < 26; i++) if (fd[i] >= 0) { p[n].fd = fd[i]; p[n].events = POLLIN; who[n++] = i; }
        if (poll(p, (nfds_t)n, left) <= 0) continue;
        for (int k = 0; k < n; k++) if (p[k].revents) {
            int i = who[k]; ssize_t r = read(fd[i], buf[i] + len[i], sizeof(buf[i]) - len[i]);
            if (r <= 0) { close(fd[i]); fd[i] = -1; printf("%c gone\n", 'A' + i); continue; }
            len[i] += (size_t)r; show(i);
        }
    }
}
static void join_room(int who, const char *host, const char *origin) {
    char req[512], resp[2048]; size_t got = 0;
    fd[who] = dial(); len[who] = 0;
    int n = snprintf(req, sizeof(req), "GET /room HTTP/1.1\r\nHost: %s\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
                     "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nOrigin: %s\r\n\r\n", host, origin);
    if (write(fd[who], req, (size_t)n) != n) exit(1);
    while (got < sizeof(resp) - 1) {   /* one byte at a time: nothing after the header block is eaten */
        if (read(fd[who], resp + got, 1) != 1) break;
        resp[++got] = 0; if (got >= 4 && !strcmp(resp + got - 4, "\r\n\r\n")) break;
    }
    int code = 0; sscanf(resp, "HTTP/1.1 %d", &code);
    printf("%c status=%d accept=%s\n", 'A' + who, code, strstr(resp, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=") ? "ok" : "none");
    if (code != 101) { close(fd[who]); fd[who] = -1; }
}
int main(int argc, char **argv) {
    if (argc < 3) return 2;
    signal(SIGPIPE, SIG_IGN); setvbuf(stdout, NULL, _IOLBF, 0);
    for (int i = 0; i < 26; i++) fd[i] = -1;
    to.sin_family = AF_INET; to.sin_port = htons((uint16_t)atoi(argv[2])); if (inet_pton(AF_INET, argv[1], &to.sin_addr) != 1) return 2;
    char host[80], origin[96]; snprintf(host, sizeof(host), "%s:%s", argv[1], argv[2]);
    for (int i = 3; i < argc; i++) {
        char *c = argv[i], *a = strchr(c, ':'); if (!a) return 2; a++;
        int who = (a[0] - 'A') % 26; const char *rest = a[1] == ':' ? a + 2 : "";
        if (!strncmp(c, "open:", 5)) { snprintf(origin, sizeof(origin), "http://%s", host); join_room(who, host, *rest ? rest : origin); }
        else if (!strncmp(c, "send:", 5)) frame(who, 1, rest, strlen(rest));
        else if (!strncmp(c, "big:", 4)) { size_t n = strtoul(rest, NULL, 10); if (n > 60000) n = 60000; char *s = malloc(n + 1); s[0] = 'M'; memset(s + 1, 'x', n); frame(who, 1, s, n + 1); free(s); }
        else if (!strncmp(c, "flood:", 6)) { for (int k = atoi(rest); k > 0; k--) frame(who, 1, "Mf", 2); }
        else if (!strncmp(c, "close:", 6)) { frame(who, 8, "\x03\xe8", 2); drain(200); if (fd[who] >= 0) { close(fd[who]); fd[who] = -1; } }
        else if (!strncmp(c, "wait:", 5)) drain(atoi(a));
        else if (!strncmp(c, "idle:", 5)) {
            int s = dial(); double t = mono(); char x; struct pollfd p = { s, POLLIN, 0 };
            if (write(s, "GET / HT", 8) != 8) return 1;
            if (poll(&p, 1, 20000) > 0 && read(s, &x, 1) <= 0) { double d = mono() - t; printf("%c dropped %s after=%.0fs\n", a[0], d >= 8 && d <= 15 ? "on-time" : "OFF", d); } else printf("%c still-open\n", a[0]);
            close(s);
        } else if (!strncmp(c, "hold:", 5)) { int n = atoi(a); for (int k = 0; k < n; k++) (void)dial(); printf("held %d\n", n); drain(300); }
        else return 2;
    }
    return 0;
}
