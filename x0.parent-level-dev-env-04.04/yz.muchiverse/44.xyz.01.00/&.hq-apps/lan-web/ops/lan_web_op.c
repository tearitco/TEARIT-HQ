/* lan_web_op <site dir> [address] [port] [--log FILE] [--port-file FILE] [--for SECONDS]
 * The house's small web server for the HOME NETWORK. It serves one folder of pages, read only, and one WebSocket room at /room.
 * address: an IPv4 number, default 127.0.0.1. Only 127.x, 10.x, 172.16-31.x and 192.168.x are accepted (never 0.0.0.0, never a public one).
 * port: default 8642; 0 = any free port (write it down with --port-file). Ctrl+C or SIGTERM stops it; --for N stops it after N seconds.
 * What is refused: every method but GET/HEAD, any '%', "..", dot files, symlinks, directory listings, types not in the table below,
 * anything whose path names xyzfs, a wallet or keys (also as the site folder itself), a Host header that is not this server, a WebSocket from another site.
 * Room protocol (text frames): client sends "N<name>" once, then "M<text>". Server sends "M<name>\t<text>", "J<name>", "L<name>", "C<count>".
 * The last 20 lines of the room are kept in memory only; nothing a visitor sends is written to disk. The log holds addresses, paths and status codes.
 * One process, one poll() loop, no threads; it sleeps until something happens. Handshake and frame code follow harness/ops/nb_ws_server.c. */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <openssl/evp.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define MAX_CONN 32            /* at once, all visitors */
#define MAX_PER_IP 12          /* at once, one address */
#define MAX_REQ 4096           /* request line + headers */
#define MAX_FILE (2 * 1024 * 1024)
#define MAX_MSG 512            /* one room message, bytes */
#define MAX_NAME 24
#define MAX_OUT (64 * 1024)    /* queued room bytes for a visitor who does not read */
#define HTTP_SECS 10           /* to send the request, and again to take the answer */
#define ROOM_IDLE_SECS 120     /* no byte from a room visitor (we ping every 30) */
#define LOG_CAP (64 * 1024)    /* then the log moves to FILE.1 and starts again */
#define HISTORY 20

typedef struct {
    int fd, room, closing, named; uint32_t ip; time_t born, heard, pinged;
    unsigned char in[MAX_REQ + 1]; size_t nin;
    unsigned char *out; size_t nout, sent;
    char name[MAX_NAME + 1]; double tokens, stamp;
} Conn;

static Conn C[MAX_CONN];
static char hist[HISTORY][MAX_NAME + MAX_MSG + 4]; static int nhist, hnext;
static int rootfd = -1; static const char *logpath; static char hostport[64], althost[64];
static volatile sig_atomic_t stop;

static double mono(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static time_t now(void) { return (time_t)mono(); }
static void on_stop(int s) { (void)s; stop = 1; }

static void logline(const char *fmt, ...) {
    char line[512]; va_list ap; va_start(ap, fmt); vsnprintf(line, sizeof(line), fmt, ap); va_end(ap);
    if (!logpath) { fprintf(stderr, "%s\n", line); return; }
    struct stat st; if (!stat(logpath, &st) && st.st_size > LOG_CAP) { char old[PATH_MAX]; snprintf(old, sizeof(old), "%s.1", logpath); rename(logpath, old); }
    FILE *f = fopen(logpath, "a"); if (!f) return;
    time_t t = time(NULL); char ts[32]; strftime(ts, sizeof(ts), "%F %T", localtime(&t));
    fprintf(f, "%s %s\n", ts, line); fclose(f);
}

static int private_ip(uint32_t net) {
    uint32_t a = ntohl(net);
    return (a >> 24) == 127 || (a >> 24) == 10 || (a >> 20) == 0xac1 || (a >> 16) == 0xc0a8;
}
/* A name that must never be served, whatever folder was given. */
static int forbidden_name(const char *s, size_t n) {
    char c[256]; if (n == 0 || n >= sizeof(c)) return 1;
    for (size_t i = 0; i < n; i++) c[i] = (char)tolower((unsigned char)s[i]);
    c[n] = 0;
    if (c[0] == '.') return 1;
    if (strstr(c, "xyzfs") || strstr(c, "wallet") || strstr(c, "nb_private") || strstr(c, "keys")) return 1;
    if (!strcmp(c, "key") || (n > 4 && (!strcmp(c + n - 4, ".key") || !strcmp(c + n - 4, ".pem")))) return 1;
    return 0;
}
static const char *type_of(const char *path) {
    static const char *t[][2] = { { ".html", "text/html; charset=utf-8" }, { ".css", "text/css; charset=utf-8" }, { ".js", "text/javascript; charset=utf-8" },
        { ".txt", "text/plain; charset=utf-8" }, { ".png", "image/png" }, { ".jpg", "image/jpeg" }, { ".gif", "image/gif" }, { ".svg", "image/svg+xml" }, { ".ico", "image/x-icon" } };
    const char *dot = strrchr(path, '.'); if (!dot) return NULL;
    for (size_t i = 0; i < sizeof(t) / sizeof(t[0]); i++) if (!strcmp(dot, t[i][0])) return t[i][1];
    return NULL;
}

/* Open <site>/<path> one component at a time, never through a symlink. Returns the file or -1. */
static int open_in_site(const char *path) {
    int dir = dup(rootfd); const char *p = path;
    while (dir >= 0) {
        const char *slash = strchr(p, '/'); size_t n = slash ? (size_t)(slash - p) : strlen(p);
        if (forbidden_name(p, n)) break;
        char comp[256]; memcpy(comp, p, n); comp[n] = 0;
        int next = openat(dir, comp, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC | (slash ? O_DIRECTORY : 0));
        close(dir); dir = -1;
        if (next < 0) return -1;
        if (!slash) return next;
        dir = next; p = slash + 1;
    }
    if (dir >= 0) close(dir);
    return -1;
}

static void drop(Conn *c);
static void queue(Conn *c, const void *d, size_t n) {
    if (c->fd < 0) return;
    if (c->sent) { memmove(c->out, c->out + c->sent, c->nout - c->sent); c->nout -= c->sent; c->sent = 0; }
    if (c->room && c->nout + n > MAX_OUT) { drop(c); return; }
    unsigned char *o = realloc(c->out, c->nout + n); if (!o) { drop(c); return; }
    memcpy(o + c->nout, d, n); c->out = o; c->nout += n;
}
static void reply(Conn *c, int code, const char *why, const char *type, const void *body, size_t n, int head_only) {
    char h[512];
    int hn = snprintf(h, sizeof(h), "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nConnection: close\r\nCache-Control: no-store\r\n"
                      "X-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nContent-Security-Policy: default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; connect-src 'self' ws://%s ws://%s\r\n\r\n",
                      code, why, type, n, hostport, althost[0] ? althost : hostport);
    queue(c, h, (size_t)hn);
    if (!head_only) queue(c, body, n);
    c->closing = 1; c->born = now();
}
static void refuse(Conn *c, int code, const char *why) { reply(c, code, why, "text/plain; charset=utf-8", why, strlen(why), 0); }

/* ---- the room ---- */
static void frame(Conn *c, int op, const void *d, size_t n) {
    unsigned char h[4]; size_t hn = 0; h[hn++] = (unsigned char)(0x80 | op);
    if (n < 126) h[hn++] = (unsigned char)n; else { h[hn++] = 126; h[hn++] = (unsigned char)(n >> 8); h[hn++] = (unsigned char)n; }
    queue(c, h, hn); if (n) queue(c, d, n);
}
static void say(Conn *c, const char *s) { frame(c, 1, s, strlen(s)); }
static void tell_all(const char *s) { for (int i = 0; i < MAX_CONN; i++) if (C[i].fd >= 0 && C[i].named && !C[i].closing) say(&C[i], s); }
static void tell_count(void) {
    int n = 0; for (int i = 0; i < MAX_CONN; i++) if (C[i].fd >= 0 && C[i].named && !C[i].closing) n++;
    char s[16]; snprintf(s, sizeof(s), "C%d", n); tell_all(s);
}
static void drop(Conn *c) {
    if (c->fd < 0) return;
    close(c->fd); c->fd = -1; free(c->out); c->out = NULL; c->nout = c->sent = 0;
    if (c->named) { c->named = 0; char s[MAX_NAME + 2]; snprintf(s, sizeof(s), "L%s", c->name); tell_all(s); tell_count(); }
}
static int utf8_ok(const unsigned char *s, size_t n) {
    for (size_t i = 0; i < n;) {
        unsigned char b = s[i]; int len; uint32_t cp;
        if (b < 0x80) { i++; continue; }
        if ((b & 0xe0) == 0xc0) { len = 2; cp = b & 0x1f; } else if ((b & 0xf0) == 0xe0) { len = 3; cp = b & 0x0f; } else if ((b & 0xf8) == 0xf0) { len = 4; cp = b & 0x07; } else return 0;
        if (i + len > n) return 0;
        for (int k = 1; k < len; k++) { if ((s[i + k] & 0xc0) != 0x80) return 0; cp = cp << 6 | (s[i + k] & 0x3f); }
        if ((len == 2 && cp < 0x80) || (len == 3 && cp < 0x800) || (len == 4 && cp < 0x10000) || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff)) return 0;
        i += len;
    }
    return 1;
}
/* control characters become spaces so no visitor can forge a second field or line */
static void clean(char *out, size_t max, const unsigned char *in, size_t n) {
    size_t k = n < max ? n : max;
    while (k > 0 && k < n && (in[k] & 0xc0) == 0x80) k--;
    for (size_t i = 0; i < k; i++) out[i] = (in[i] < 32 || in[i] == 127) ? ' ' : (char)in[i];
    out[k] = 0;
}
static void room_message(Conn *c, const unsigned char *p, size_t n) {
    double t = mono(); c->tokens += (t - c->stamp) * 2.0; if (c->tokens > 8) c->tokens = 8; c->stamp = t;
    if (c->tokens < 1) { say(c, "Eslow down"); return; }
    c->tokens -= 1;
    if (n < 2 || !utf8_ok(p, n)) return;
    if (p[0] == 'N' && !c->named) {
        clean(c->name, MAX_NAME, p + 1, n - 1); c->named = 1;
        for (int i = 0; i < nhist; i++) say(c, hist[(hnext + HISTORY - nhist + i) % HISTORY]);
        char s[MAX_NAME + 2]; snprintf(s, sizeof(s), "J%s", c->name); tell_all(s); tell_count();
    } else if (p[0] == 'M' && c->named) {
        char text[MAX_MSG + 1]; clean(text, MAX_MSG, p + 1, n - 1);
        snprintf(hist[hnext], sizeof(hist[0]), "M%s\t%s", c->name, text); tell_all(hist[hnext]);
        hnext = (hnext + 1) % HISTORY; if (nhist < HISTORY) nhist++;
    }
}
/* Every complete frame in c->in. Fragments are refused: a room line is one small frame. */
static void room_read(Conn *c) {
    while (c->fd >= 0 && !c->closing && c->nin >= 2) {
        unsigned char *b = c->in; size_t len = b[1] & 127, h = 2; int op = b[0] & 15, bad = 0;
        if (!(b[0] & 0x80) || (b[0] & 0x70) || !(b[1] & 0x80) || len == 127) bad = 1;
        else if (len == 126) { if (c->nin < 4) return; len = (size_t)b[2] << 8 | b[3]; h = 4; }
        if (bad || len > MAX_MSG + 1 || (op >= 8 && len > 125)) { frame(c, 8, len > MAX_MSG + 1 ? "\x03\xf1" : "\x03\xea", 2); c->closing = 1; c->born = now(); return; }
        if (c->nin < h + 4 + len) return;
        unsigned char *mask = b + h, *p = b + h + 4;
        for (size_t i = 0; i < len; i++) p[i] ^= mask[i & 3];
        if (op == 8) { frame(c, 8, p, len >= 2 ? 2 : 0); c->closing = 1; c->born = now(); return; }
        else if (op == 9) frame(c, 10, p, len);
        else if (op == 1) room_message(c, p, len);
        else if (op != 10) { frame(c, 8, "\x03\xeb", 2); c->closing = 1; c->born = now(); return; }
        if (c->fd < 0) return;
        size_t used = h + 4 + len; memmove(c->in, c->in + used, c->nin - used); c->nin -= used;
    }
}

/* ---- HTTP ---- */
static const char *header(const char *req, const char *name, char *val, size_t n) {
    size_t nl = strlen(name); const char *p = strstr(req, "\r\n");
    while (p) {
        p += 2;
        if (!strncasecmp(p, name, nl) && p[nl] == ':') {
            p += nl + 1; while (*p == ' ' || *p == '\t') p++;
            size_t l = strcspn(p, "\r\n"); if (l >= n) l = n - 1;
            memcpy(val, p, l); val[l] = 0; return val;
        }
        p = strstr(p, "\r\n");
    }
    return NULL;
}
static int our_host(const char *h) {   /* port 80 is left out of Host and Origin by browsers */
    size_t n = strlen(hostport); if (n > 3 && !strcmp(hostport + n - 3, ":80") && strlen(h) == n - 3 && !strncasecmp(h, hostport, n - 3)) return 1;
    return !strcasecmp(h, hostport) || (althost[0] && !strcasecmp(h, althost));
}

static void request(Conn *c) {
    char *req = (char *)c->in, method[8] = "", target[1024] = "", ver[16] = "", v[256], host[256];
    char ip[INET_ADDRSTRLEN]; struct in_addr ia = { c->ip }; inet_ntop(AF_INET, &ia, ip, sizeof(ip));
    size_t ll = strcspn(req, "\r\n");
    int code = 200; const char *why = "OK";
    if (ll >= 1100 || sscanf(req, "%7s %1023s %15s", method, target, ver) != 3 || strncmp(ver, "HTTP/1.", 7)) { code = 400; why = "Bad Request"; }
    else if (strcmp(method, "GET") && strcmp(method, "HEAD")) { code = 405; why = "Method Not Allowed"; }
    else if (!header(req, "Host", host, sizeof(host)) || !our_host(host)) { code = 421; why = "Wrong Host"; }
    else if (header(req, "Transfer-Encoding", v, sizeof(v)) || (header(req, "Content-Length", v, sizeof(v)) && strcmp(v, "0"))) { code = 413; why = "No Body Accepted"; }
    target[strcspn(target, "?#")] = 0;
    for (char *p = target; *p; p++) if (!isalnum((unsigned char)*p) && !strchr("._-/", *p)) { if (code == 200) { code = 400; why = "Bad Path"; } *p = '_'; }

    if (code == 200 && !strcmp(target, "/room")) {
        char key[64], origin[256], up[32];
        if (strcmp(method, "GET") || !header(req, "Upgrade", up, sizeof(up)) || strcasecmp(up, "websocket") || !header(req, "Sec-WebSocket-Key", key, sizeof(key))) { code = 400; why = "WebSocket Only"; }
        else if (header(req, "Origin", origin, sizeof(origin)) && (strncasecmp(origin, "http://", 7) || !our_host(origin + 7))) { code = 403; why = "Other Site"; }
        else {
            char src[128], acc[64], resp[256]; unsigned char dig[EVP_MAX_MD_SIZE]; unsigned int dl = 0;
            snprintf(src, sizeof(src), "%s258EAFA5-E914-47DA-95CA-C5AB0DC85B11", key);
            EVP_Digest(src, strlen(src), dig, &dl, EVP_sha1(), NULL); EVP_EncodeBlock((unsigned char *)acc, dig, (int)dl);
            int rn = snprintf(resp, sizeof(resp), "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n", acc);
            logline("%s GET /room 101", ip);
            c->room = 1; c->tokens = 8; c->stamp = mono(); c->heard = c->pinged = now();
            char *end = strstr(req, "\r\n\r\n") + 4; size_t used = (size_t)(end - req);
            memmove(c->in, c->in + used, c->nin - used); c->nin -= used;
            queue(c, resp, (size_t)rn); room_read(c); return;
        }
    }
    if (code == 200) {
        const char *path = target[0] == '/' ? target + 1 : NULL;
        if (path && !*path) path = "index.html";
        const char *type = path ? type_of(path) : NULL;
        int fd = type ? open_in_site(path) : -1; struct stat st;
        if (fd < 0 || fstat(fd, &st) || !S_ISREG(st.st_mode)) { code = 404; why = "Not Found"; }
        else if (st.st_size > MAX_FILE) { code = 413; why = "File Too Large"; }
        else {
            unsigned char *body = malloc(st.st_size + 1); ssize_t got = body ? read(fd, body, st.st_size) : -1;
            if (got != st.st_size) { code = 500; why = "Read Failed"; }
            else reply(c, 200, "OK", type, body, (size_t)got, !strcmp(method, "HEAD"));
            free(body);
        }
        if (fd >= 0) close(fd);
    }
    logline("%s %.7s %.200s %d", ip, method, target, code);
    if (code != 200) refuse(c, code, why);
}

static void on_read(Conn *c) {
    if (c->closing) { char junk[1024]; ssize_t r = read(c->fd, junk, sizeof(junk)); if (r == 0 || (r < 0 && errno != EAGAIN)) drop(c); return; }
    ssize_t r = read(c->fd, c->in + c->nin, MAX_REQ - c->nin);
    if (r == 0 || (r < 0 && errno != EAGAIN)) { drop(c); return; }
    if (r < 0) return;
    c->nin += (size_t)r; c->in[c->nin] = 0; c->heard = now();
    if (c->room) room_read(c);
    else if (strstr((char *)c->in, "\r\n\r\n")) request(c);
    else if (c->nin >= MAX_REQ) refuse(c, 431, "Request Too Large");
}
static void on_write(Conn *c) {
    ssize_t w = write(c->fd, c->out + c->sent, c->nout - c->sent);
    if (w < 0) { if (errno != EAGAIN) drop(c); return; }
    c->sent += (size_t)w;
    if (c->sent == c->nout) { c->sent = c->nout = 0; if (c->closing) shutdown(c->fd, SHUT_WR); }
}

int main(int argc, char **argv) {
    const char *site = NULL, *addr = "127.0.0.1", *portfile = NULL; long port = 8642, forsecs = 0; int pos = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--log") && i + 1 < argc) logpath = argv[++i];
        else if (!strcmp(argv[i], "--port-file") && i + 1 < argc) portfile = argv[++i];
        else if (!strcmp(argv[i], "--for") && i + 1 < argc) forsecs = atol(argv[++i]);
        else if (pos == 0) { site = argv[i]; pos++; }
        else if (pos == 1) { addr = argv[i]; pos++; }
        else if (pos == 2) { char *e; port = strtol(argv[i], &e, 10); if (*e || port < 0 || port > 65535) { fprintf(stderr, "bad port\n"); return 2; } pos++; }
        else pos = 99;
    }
    if (!site || pos == 99) { fprintf(stderr, "usage: lan_web_op <site dir> [address] [port] [--log FILE] [--port-file FILE] [--for SECONDS]\n"); return 2; }
    struct sockaddr_in a = {0}; a.sin_family = AF_INET; a.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, addr, &a.sin_addr) != 1 || !private_ip(a.sin_addr.s_addr)) { fprintf(stderr, "refused: %s is not a home-network address (127.x 10.x 172.16-31.x 192.168.x)\n", addr); return 2; }
    char real[PATH_MAX];
    if (!realpath(site, real)) { fprintf(stderr, "no such site folder: %s\n", site); return 2; }
    for (char *p = real; *p;) {   /* the folder itself may not sit under xyzfs, wallets or keys (dot folders above it are fine) */
        while (*p == '/') p++;
        size_t n = strcspn(p, "/");
        size_t d = n && p[0] == '.';   /* a dot folder is fine, a .keys or .xyzfs one is not */
        if (n && forbidden_name(p + d, n - d)) { fprintf(stderr, "refused: the site folder is under '%.*s'\n", (int)n, p); return 2; }
        p += n;
    }
    rootfd = open(real, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    struct stat st; if (rootfd < 0 || fstatat(rootfd, "index.html", &st, AT_SYMLINK_NOFOLLOW) || !S_ISREG(st.st_mode)) { fprintf(stderr, "refused: the site folder needs an index.html\n"); return 2; }
    int l = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0), one = 1; socklen_t al = sizeof(a);
    setsockopt(l, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    if (l < 0 || bind(l, (struct sockaddr *)&a, sizeof(a)) || listen(l, 16) || getsockname(l, (struct sockaddr *)&a, &al)) { perror("lan_web_op: cannot listen"); return 1; }
    port = ntohs(a.sin_port);
    snprintf(hostport, sizeof(hostport), "%s:%ld", addr, port);
    if (!strncmp(addr, "127.", 4)) snprintf(althost, sizeof(althost), "localhost:%ld", port);
    signal(SIGPIPE, SIG_IGN); signal(SIGINT, on_stop); signal(SIGTERM, on_stop);
    if (portfile) { FILE *f = fopen(portfile, "w"); if (f) { fprintf(f, "%ld", port); fclose(f); } }
    for (int i = 0; i < MAX_CONN; i++) C[i].fd = -1;
    printf("serving %s at http://%s/  (Ctrl+C stops)\n", real, hostport); fflush(stdout);
    logline("start %s", hostport);
    time_t until = forsecs > 0 ? now() + forsecs : 0;
    while (!stop) {
        struct pollfd p[MAX_CONN + 1]; int who[MAX_CONN + 1], n = 1; time_t t = now(), next = until;
        if (until && t >= until) break;
        p[0].fd = l; p[0].events = POLLIN;
        for (int i = 0; i < MAX_CONN; i++) {
            Conn *c = &C[i]; if (c->fd < 0) continue;
            time_t due = (c->room && !c->closing) ? c->pinged + 30 : c->born + HTTP_SECS;
            if (t >= due) {
                if (c->room && !c->closing && t - c->heard < ROOM_IDLE_SECS) { frame(c, 9, "", 0); c->pinged = t; due = t + 30; } else { drop(c); continue; }
            }
            if (c->fd < 0) continue;
            if (!next || due < next) next = due;
            p[n].fd = c->fd; p[n].events = POLLIN | (c->nout > c->sent ? POLLOUT : 0); who[n] = i; n++;
        }
        int wait = -1; if (next) { wait = (int)(next - t) * 1000; if (wait < 100) wait = 100; }
        if (poll(p, n, wait) <= 0) continue;
        for (int k = 1; k < n; k++) {
            Conn *c = &C[who[k]]; if (c->fd != p[k].fd) continue;
            if (p[k].revents & (POLLIN | POLLHUP | POLLERR)) on_read(c);
            if (c->fd == p[k].fd && (p[k].revents & POLLOUT) && c->nout > c->sent) on_write(c);
        }
        if (p[0].revents & POLLIN) {
            struct sockaddr_in from; socklen_t fl = sizeof(from); int fd = accept4(l, (struct sockaddr *)&from, &fl, SOCK_NONBLOCK | SOCK_CLOEXEC);
            if (fd < 0) continue;
            int slot = -1, same = 0;
            for (int i = 0; i < MAX_CONN; i++) { if (C[i].fd < 0) { if (slot < 0) slot = i; } else if (C[i].ip == from.sin_addr.s_addr) same++; }
            if (slot < 0 || same >= MAX_PER_IP || !private_ip(from.sin_addr.s_addr)) { close(fd); logline("turned away: too many or not a home address"); continue; }
            Conn *c = &C[slot]; memset(c, 0, sizeof(*c)); c->fd = fd; c->ip = from.sin_addr.s_addr; c->born = now();
        }
    }
    logline("stop");
    return 0;
}
