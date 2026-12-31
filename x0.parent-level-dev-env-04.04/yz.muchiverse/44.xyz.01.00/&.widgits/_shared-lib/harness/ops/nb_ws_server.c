/* nb_ws_server <cert.pem> <key.pem> <port file> <log file>: a LOCAL wss:// test server on 127.0.0.1 (any free port), one thread of control, no third-party code but OpenSSL.
 * For each connection: upgrade, then send text "hello", binary 01 02 03 fa, ping "pp", a two-fragment text "frag"+"mented" and a 70000-byte text (64-bit length form).
 * After that it echoes what it gets and logs it; the text "bye" makes it close with 1000 "done". A connection that sends "stay" is just left open and quiet.
 * Exits by itself after 60 s (alarm), so a broken case leaves nothing behind. */
#include <arpa/inet.h>
#include <openssl/evp.h>
#include <openssl/ssl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
static FILE *lg;
static int readn(SSL *s, unsigned char *p, size_t n) { size_t g = 0; while (g < n) { int r = SSL_read(s, p + g, (int)(n - g)); if (r <= 0) return 0; g += (size_t)r; } return 1; }
static void send_frame(SSL *s, int fin, int op, const void *d, size_t n) {
    unsigned char *f = malloc(n + 10); size_t h = 0; f[h++] = (unsigned char)((fin << 7) | op);
    if (n < 126) f[h++] = (unsigned char)n; else if (n < 65536) { f[h++] = 126; f[h++] = (unsigned char)(n >> 8); f[h++] = (unsigned char)n; }
    else { f[h++] = 127; for (int i = 7; i >= 0; i--) f[h++] = (unsigned char)((unsigned long long)n >> (8 * i)); }
    memcpy(f + h, d, n); SSL_write(s, f, (int)(h + n)); free(f);
}
static void serve(SSL *s) {
    char req[8192]; size_t n = 0;
    while (n < sizeof(req) - 1) { int r = SSL_read(s, req + n, (int)(sizeof(req) - 1 - n)); if (r <= 0) return; n += (size_t)r; req[n] = 0; if (strstr(req, "\r\n\r\n")) break; }
    char *k = strstr(req, "Sec-WebSocket-Key: "), *o = strstr(req, "Origin: ");
    if (!k) return;
    fprintf(lg, "UPGRADE origin=%.*s\n", o ? (int)strcspn(o + 8, "\r\n") : 0, o ? o + 8 : "");
    char src[128], acc[64], resp[256]; unsigned char dig[EVP_MAX_MD_SIZE]; unsigned int dl = 0;
    snprintf(src, sizeof(src), "%.*s258EAFA5-E914-47DA-95CA-C5AB0DC85B11", (int)strcspn(k + 19, "\r\n"), k + 19);
    EVP_Digest(src, strlen(src), dig, &dl, EVP_sha1(), NULL); EVP_EncodeBlock((unsigned char *)acc, dig, (int)dl);
    int rn = snprintf(resp, sizeof(resp), "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n", acc);
    SSL_write(s, resp, rn);
    send_frame(s, 1, 1, "hello", 5); send_frame(s, 1, 2, "\x01\x02\x03\xfa", 4); send_frame(s, 1, 9, "pp", 2);
    send_frame(s, 0, 1, "frag", 4); send_frame(s, 1, 0, "mented", 6);
    { static char big[70000]; memset(big, 'z', sizeof(big)); send_frame(s, 1, 1, big, sizeof(big)); }
    fflush(lg);
    for (;;) {
        unsigned char h[2], ext[8], mask[4];
        if (!readn(s, h, 2)) { fprintf(lg, "EOF\n"); break; }
        unsigned long long len = h[1] & 127;
        if (!(h[1] & 0x80)) { fprintf(lg, "UNMASKED\n"); break; }
        if (len == 126) { if (!readn(s, ext, 2)) break; len = (unsigned long long)ext[0] << 8 | ext[1]; }
        else if (len == 127) { if (!readn(s, ext, 8)) break; len = 0; for (int i = 0; i < 8; i++) len = len << 8 | ext[i]; }
        if (len > 100000 || !readn(s, mask, 4)) break;
        unsigned char *p = malloc(len + 1); if (len && !readn(s, p, len)) { free(p); break; }
        for (unsigned long long i = 0; i < len; i++) p[i] ^= mask[i & 3];
        p[len] = 0; int op = h[0] & 15;
        if (op == 10) fprintf(lg, "PONG %s\n", p);
        else if (op == 8) { fprintf(lg, "CLOSE code=%d\n", len >= 2 ? p[0] << 8 | p[1] : 0); send_frame(s, 1, 8, p, len >= 2 ? 2 : 0); free(p); break; }
        else if (op == 2) { fprintf(lg, "BINARY"); for (unsigned long long i = 0; i < len; i++) fprintf(lg, " %02x", p[i]); fprintf(lg, "\n"); send_frame(s, 1, 2, p, len); }
        else if (op == 1) { fprintf(lg, "TEXT %s\n", p); if (!strcmp((char *)p, "bye")) send_frame(s, 1, 8, "\x03\xe8" "done", 6); else if (strcmp((char *)p, "stay")) send_frame(s, 1, 1, p, len); }
        free(p); fflush(lg);
    }
    fflush(lg);
}
int main(int argc, char **argv) {
    if (argc < 5) return 2;
    signal(SIGPIPE, SIG_IGN); signal(SIGCHLD, SIG_IGN); alarm(60);
    SSL_CTX *c = SSL_CTX_new(TLS_server_method());
    if (SSL_CTX_use_certificate_file(c, argv[1], SSL_FILETYPE_PEM) != 1 || SSL_CTX_use_PrivateKey_file(c, argv[2], SSL_FILETYPE_PEM) != 1) return 1;
    int l = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in a = {0}; socklen_t al = sizeof(a);
    a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(l, (struct sockaddr *)&a, sizeof(a)) || listen(l, 8) || getsockname(l, (struct sockaddr *)&a, &al)) return 1;
    FILE *pf = fopen(argv[3], "w"); fprintf(pf, "%d", ntohs(a.sin_port)); fclose(pf);
    lg = fopen(argv[4], "w"); setvbuf(lg, NULL, _IOLBF, 0);
    for (;;) {
        int fd = accept(l, NULL, NULL); if (fd < 0) continue;
        if (fork() == 0) { alarm(60); SSL *s = SSL_new(c); SSL_set_fd(s, fd); if (SSL_accept(s) == 1) serve(s); else fprintf(lg, "TLSFAIL\n"); _exit(0); }
        close(fd);
    }
}
