/* nb_worker_websocket.c - a real WebSocket (RFC 6455) for the page: ws/wss, text and binary, ping/pong, close (2026-12-30, single-TU include).
 *
 * C owns the socket, TLS and framing; the JS class (NB_WS_SHIM) owns readyState, listeners and binaryType. C never holds a JSValue: it reaches the
 * page through the hidden global __nbws_dispatch(id, type, data, code, reason), so a page teardown only has to call ws_reset().
 * Nothing here spins: the sockets are polled together with stdin (ws_wait), and the worker sleeps until one of them has something.
 *
 * Limits: WS_MAX connections; the connect (TCP + TLS + upgrade) BLOCKS the worker, at most WS_CONNECT_MS in total, kept under the manager's 3 s
 * stall watchdog; no extensions (permessage-deflate is not offered); no proxy. TLS certificates and host names are always verified;
 * $NB_WS_CA_FILE adds one trusted CA file (the harness's local test server). */
#define WS_MAX          8
#define WS_MSG_MAX      (16u << 20)
#define WS_CONNECT_MS   2500
#define WS_WRITE_MS     5000
#define WS_CLOSE_MS     2000

typedef struct {
    int used, fd, gen;
    SSL *ssl;
    int pend_open, pend_fail;       /* to be told to the page from the loop, never from inside the constructor */
    int sent_close;
    uint64_t close_deadline;
    unsigned char *in; size_t in_len, in_cap;
    unsigned char *msg; size_t msg_len, msg_cap; int msg_op;   /* a fragmented message being put together */
    char protocol[128];
} NbWs;

static NbWs g_ws[WS_MAX];
static int g_ws_gen;
static int g_ws_dirty;          /* a message ran page code: the next tick must look for new rows even with no timer due */
static SSL_CTX *g_ws_tls;

static void ws_free(NbWs *w) {
    if (w->ssl) SSL_free(w->ssl);
    if (w->fd >= 0) close(w->fd);
    free(w->in); free(w->msg);
    memset(w, 0, sizeof(*w));
    w->fd = -1;
}

static void ws_reset(void) {
    for (int i = 0; i < WS_MAX; i++) if (g_ws[i].used) ws_free(&g_ws[i]);
}

static int ws_wait_fd(int fd, short ev, uint64_t deadline) {
    struct pollfd p = { fd, ev, 0 };
    for (;;) {
        uint64_t now = now_ms();
        if (now >= deadline) return 0;
        int r = poll(&p, 1, (int)(deadline - now));
        if (r < 0 && errno == EINTR) continue;
        return r > 0;
    }
}

/* >0 bytes read, 0 nothing to read now, -1 the connection is over */
static int ws_read_some(NbWs *w, unsigned char *buf, int cap) {
    if (w->ssl) {
        ERR_clear_error();
        int n = SSL_read(w->ssl, buf, cap);
        if (n > 0) return n;
        int e = SSL_get_error(w->ssl, n);
        return (e == SSL_ERROR_WANT_READ || e == SSL_ERROR_WANT_WRITE) ? 0 : -1;
    }
    ssize_t n = recv(w->fd, buf, (size_t)cap, 0);
    if (n > 0) return (int)n;
    return (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) ? 0 : -1;
}

static int ws_write_all(NbWs *w, const unsigned char *p, size_t n, uint64_t deadline) {
    size_t done = 0;
    while (done < n) {
        if (w->ssl) {
            ERR_clear_error();
            int r = SSL_write(w->ssl, p + done, (int)((n - done) > 16384 ? 16384 : (n - done)));
            if (r > 0) { done += (size_t)r; continue; }
            int e = SSL_get_error(w->ssl, r);
            if (e != SSL_ERROR_WANT_READ && e != SSL_ERROR_WANT_WRITE) return 0;
            if (!ws_wait_fd(w->fd, e == SSL_ERROR_WANT_READ ? POLLIN : POLLOUT, deadline)) return 0;
        } else {
            ssize_t r = send(w->fd, p + done, n - done, MSG_NOSIGNAL);
            if (r > 0) { done += (size_t)r; continue; }
            if (r < 0 && errno == EINTR) continue;
            if (r < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) { if (!ws_wait_fd(w->fd, POLLOUT, deadline)) return 0; continue; }
            return 0;
        }
    }
    return 1;
}

/* one client frame: FIN set, payload masked as the RFC requires */
static int ws_send_frame(NbWs *w, int op, const unsigned char *data, size_t n) {
    unsigned char *f = malloc(n + 14);
    if (!f) return 0;
    size_t h = 0;
    f[h++] = (unsigned char)(0x80 | op);
    if (n < 126) f[h++] = (unsigned char)(0x80 | n);
    else if (n < 65536) { f[h++] = 0x80 | 126; f[h++] = (unsigned char)(n >> 8); f[h++] = (unsigned char)n; }
    else { f[h++] = 0x80 | 127; for (int i = 7; i >= 0; i--) f[h++] = (unsigned char)((uint64_t)n >> (8 * i)); }
    unsigned char mask[4];
    if (RAND_bytes(mask, 4) != 1) { free(f); return 0; }
    memcpy(f + h, mask, 4); h += 4;
    for (size_t i = 0; i < n; i++) f[h + i] = data[i] ^ mask[i & 3];
    int ok = ws_write_all(w, f, h + n, now_ms() + WS_WRITE_MS);
    free(f);
    return ok;
}

static void ws_send_close(NbWs *w, int code, const char *reason, size_t rn) {
    unsigned char p[125];
    size_t n = 0;
    if (code > 0) {
        p[0] = (unsigned char)(code >> 8); p[1] = (unsigned char)code; n = 2;
        if (rn > 123) rn = 123;
        if (rn) { memcpy(p + 2, reason, rn); n += rn; }
    }
    ws_send_frame(w, 8, p, n);
    w->sent_close = 1;
}

static int ws_append(unsigned char **b, size_t *len, size_t *cap, const unsigned char *p, size_t n) {
    if (*len + n + 1 > *cap) {
        size_t c = *cap ? *cap : 8192;
        while (c < *len + n + 1) c *= 2;
        unsigned char *q = realloc(*b, c);
        if (!q) return 0;
        *b = q; *cap = c;
    }
    memcpy(*b + *len, p, n);
    *len += n;
    return 1;
}

/* Tell the page. type: 0 open, 1 text, 2 binary, 3 error, 4 close (code, reason; data = wasClean). */
static void ws_dispatch(JSContext *ctx, int id, int type, const unsigned char *data, size_t n, int code, const char *extra) {
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue fn = JS_GetPropertyStr(ctx, g, "__nbws_dispatch");
    if (JS_IsFunction(ctx, fn)) {
        JSValue a[5];
        a[0] = JS_NewInt32(ctx, id);
        a[1] = JS_NewInt32(ctx, type);
        a[2] = type == 2 ? JS_NewArrayBufferCopy(ctx, data ? data : (const uint8_t *)"", n)
             : type == 1 ? JS_NewStringLen(ctx, data ? (const char *)data : "", n)
             : type == 4 ? JS_NewBool(ctx, (int)n) : JS_UNDEFINED;
        a[3] = JS_NewInt32(ctx, code);
        a[4] = JS_NewString(ctx, extra ? extra : "");
        int outer = g_watchdog_deadline != 0;   /* inside the load drain the watchdog is already running: leave it running */
        if (!outer) nb_watchdog_begin();
        JSValue r = JS_Call(ctx, fn, JS_UNDEFINED, 5, (JSValueConst *)a);
        if (!outer) nb_watchdog_pause();
        if (JS_IsException(r)) { JSValue ex = JS_GetException(ctx); JS_FreeValue(ctx, ex); }
        JS_FreeValue(ctx, r);
        for (int i = 0; i < 5; i++) JS_FreeValue(ctx, a[i]);
    }
    JS_FreeValue(ctx, fn);
    JS_FreeValue(ctx, g);
}

/* the connection is finished: free it FIRST (a close handler may open a new one), then tell the page */
static void ws_finish(JSContext *ctx, int id, int error, int code, const char *reason, int clean) {
    char why[126];
    snprintf(why, sizeof(why), "%s", reason ? reason : "");
    ws_free(&g_ws[id]);
    if (error) ws_dispatch(ctx, id, 3, NULL, 0, 0, NULL);
    ws_dispatch(ctx, id, 4, NULL, (size_t)clean, code, why);
}

/* Take every whole frame out of the input buffer. Returns the number of events told to the page. */
static int ws_parse(JSContext *ctx, int id) {
    NbWs *w = &g_ws[id];
    int gen = w->gen, events = 0, bad = 0;
    while (w->used && w->gen == gen && w->in_len >= 2) {
        const unsigned char *p = w->in;
        int fin = p[0] >> 7, op = p[0] & 15;
        uint64_t n = p[1] & 127;
        size_t h = 2;
        if ((p[0] & 0x70) || (p[1] & 0x80)) { bad = 1002; break; }   /* no extensions; a server must not mask */
        if (n == 126) { if (w->in_len < 4) break; n = ((uint64_t)p[2] << 8) | p[3]; h = 4; }
        else if (n == 127) { if (w->in_len < 10) break; n = 0; for (int i = 0; i < 8; i++) n = (n << 8) | p[2 + i]; h = 10; }
        if (n > WS_MSG_MAX) { bad = 1009; break; }
        if (op >= 8 && (!fin || n > 125)) { bad = 1002; break; }
        if (w->in_len < h + n) break;
        unsigned char *pl = malloc((size_t)n + 1);
        if (!pl) { bad = 1009; break; }
        memcpy(pl, w->in + h, (size_t)n);
        pl[n] = 0;
        memmove(w->in, w->in + h + n, w->in_len - h - (size_t)n);
        w->in_len -= h + (size_t)n;
        if (op == 9) { if (!w->sent_close) ws_send_frame(w, 10, pl, (size_t)n); }
        else if (op == 10) { /* unasked pong: ignore */ }
        else if (op == 8) {
            int code = n >= 2 ? (pl[0] << 8) | pl[1] : 1005;
            if (!w->sent_close) ws_send_close(w, n >= 2 ? code : 0, "", 0);
            ws_finish(ctx, id, 0, code, n > 2 ? (const char *)pl + 2 : "", 1);
            free(pl);
            return events + 1;
        } else if (op <= 2) {
            if ((op == 0) != (w->msg_op != 0)) { free(pl); bad = 1002; break; }
            if (op) w->msg_op = op;
            if (w->msg_len + n > WS_MSG_MAX || !ws_append(&w->msg, &w->msg_len, &w->msg_cap, pl, (size_t)n)) { free(pl); bad = 1009; break; }
            if (fin) {
                unsigned char *m = w->msg; size_t mn = w->msg_len; int mop = w->msg_op, closing = w->sent_close;
                w->msg = NULL; w->msg_len = w->msg_cap = 0; w->msg_op = 0;
                if (!closing) { ws_dispatch(ctx, id, mop, m, mn, 0, NULL); events++; }
                free(m);
            }
        } else { free(pl); bad = 1002; break; }
        free(pl);
    }
    if (bad && w->used && w->gen == gen) {
        ws_send_close(w, bad, "", 0);
        ws_finish(ctx, id, 1, 1006, "", 0);
        events++;
    }
    return events;
}

/* Deliver everything that is ready, without waiting. */
static int ws_pump(JSContext *ctx) {
    int events = 0;
    if (!ctx) return 0;
    for (int id = 0; id < WS_MAX; id++) {
        NbWs *w = &g_ws[id];
        if (!w->used) continue;
        int gen = w->gen;
        if (w->pend_fail) { ws_finish(ctx, id, 1, 1006, "", 0); events++; continue; }
        if (w->pend_open) { w->pend_open = 0; ws_dispatch(ctx, id, 0, NULL, 0, 0, w->protocol); events++; }
        int eof = 0;
        unsigned char buf[16384];
        /* parse as we go so the buffer never holds more than one message plus one read; 64 reads = 1 MB per turn, so stdin is not starved */
        for (int k = 0; k < 64 && w->used && w->gen == gen; k++) {
            int n = ws_read_some(w, buf, (int)sizeof(buf));
            if (n < 0) { eof = 1; break; }
            if (n == 0) break;
            if (!ws_append(&w->in, &w->in_len, &w->in_cap, buf, (size_t)n)) { eof = 1; break; }
            events += ws_parse(ctx, id);
        }
        if (w->used && w->gen == gen && w->in_len) events += ws_parse(ctx, id);   /* bytes that came with the handshake */
        if (w->used && w->gen == gen && (eof || (w->sent_close && now_ms() > w->close_deadline))) { ws_finish(ctx, id, !w->sent_close, 1006, "", 0); events++; }
    }
    if (events) { drain_jobs(ctx); g_ws_dirty = 1; }
    return events;
}

/* 1 = something is queued that needs no socket activity to be delivered */
static int ws_has_pending(void) {
    for (int i = 0; i < WS_MAX; i++)
        if (g_ws[i].used && (g_ws[i].pend_open || g_ws[i].pend_fail || (g_ws[i].ssl && SSL_pending(g_ws[i].ssl)))) return 1;
    return 0;
}

static int ws_active(void) {
    for (int i = 0; i < WS_MAX; i++) if (g_ws[i].used) return 1;
    return 0;
}

/* Sleep until stdin or a socket has something, or timeout_ms passes (-1 = no limit). Returns 1 when stdin is what woke us. */
static int ws_wait(int timeout_ms) {
    struct pollfd p[WS_MAX + 1];
    int n = 1;
    p[0].fd = STDIN_FILENO; p[0].events = POLLIN; p[0].revents = 0;
    for (int i = 0; i < WS_MAX; i++) {
        if (!g_ws[i].used || g_ws[i].fd < 0) continue;
        p[n].fd = g_ws[i].fd; p[n].events = POLLIN; p[n].revents = 0; n++;
        if (g_ws[i].sent_close && (timeout_ms < 0 || timeout_ms > WS_CLOSE_MS)) timeout_ms = WS_CLOSE_MS;
    }
    if (ws_has_pending()) timeout_ms = 0;
    int r;
    do { r = poll(p, (nfds_t)n, timeout_ms); } while (r < 0 && errno == EINTR);
    return r > 0 && (p[0].revents != 0);
}

/* "scheme://host[:port]" of the page, or "null" */
static void ws_page_origin(char *out, size_t cap) {
    const char *s = strstr(g_href, "://");
    if (!s || (strncmp(g_href, "http://", 7) != 0 && strncmp(g_href, "https://", 8) != 0)) { snprintf(out, cap, "null"); return; }
    size_t n = (size_t)(s + 3 - g_href);
    n += strcspn(g_href + n, "/?#");
    if (n >= cap) n = cap - 1;
    memcpy(out, g_href, n);
    out[n] = 0;
}

/* TCP, TLS (verified) and the HTTP upgrade, all inside one deadline. Returns 1 when the socket is a WebSocket. */
static int ws_connect(NbWs *w, const char *host, int port, const char *path, int tls, const char *protocols) {
    uint64_t deadline = now_ms() + WS_CONNECT_MS;
    char ps[8];
    snprintf(ps, sizeof(ps), "%d", port);
    struct addrinfo hints, *res = NULL, *ai;
    memset(&hints, 0, sizeof(hints));
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, ps, &hints, &res) != 0) return 0;
    for (ai = res; ai; ai = ai->ai_next) {
        int fd = socket(ai->ai_family, ai->ai_socktype | SOCK_NONBLOCK | SOCK_CLOEXEC, ai->ai_protocol);
        if (fd < 0) continue;
        int ok = connect(fd, ai->ai_addr, ai->ai_addrlen) == 0;
        if (!ok && errno == EINPROGRESS && ws_wait_fd(fd, POLLOUT, deadline)) {
            int e = 0; socklen_t el = sizeof(e);
            ok = getsockopt(fd, SOL_SOCKET, SO_ERROR, &e, &el) == 0 && e == 0;
        }
        if (ok) { w->fd = fd; break; }
        close(fd);
    }
    freeaddrinfo(res);
    if (w->fd < 0) return 0;

    if (tls) {
        if (!g_ws_tls) {
            g_ws_tls = SSL_CTX_new(TLS_client_method());
            if (!g_ws_tls) return 0;
            SSL_CTX_set_min_proto_version(g_ws_tls, TLS1_2_VERSION);
            SSL_CTX_set_default_verify_paths(g_ws_tls);
            const char *ca = getenv("NB_WS_CA_FILE");
            if (ca && ca[0]) SSL_CTX_load_verify_locations(g_ws_tls, ca, NULL);
            SSL_CTX_set_verify(g_ws_tls, SSL_VERIFY_PEER, NULL);
        }
        w->ssl = SSL_new(g_ws_tls);
        if (!w->ssl || !SSL_set_fd(w->ssl, w->fd)) return 0;
        unsigned char ip[16];
        if (inet_pton(AF_INET, host, ip) == 1 || inet_pton(AF_INET6, host, ip) == 1) {
            if (!X509_VERIFY_PARAM_set1_ip_asc(SSL_get0_param(w->ssl), host)) return 0;
        } else {
            if (!SSL_set_tlsext_host_name(w->ssl, host) || !SSL_set1_host(w->ssl, host)) return 0;
        }
        for (;;) {
            ERR_clear_error();
            int r = SSL_connect(w->ssl);
            if (r == 1) break;
            int e = SSL_get_error(w->ssl, r);
            if (e != SSL_ERROR_WANT_READ && e != SSL_ERROR_WANT_WRITE) return 0;
            if (!ws_wait_fd(w->fd, e == SSL_ERROR_WANT_READ ? POLLIN : POLLOUT, deadline)) return 0;
        }
    }

    unsigned char rnd[16], key[32], dig[EVP_MAX_MD_SIZE], want[64];
    unsigned int dl = 0;
    if (RAND_bytes(rnd, 16) != 1) return 0;
    EVP_EncodeBlock(key, rnd, 16);
    char src[96];
    snprintf(src, sizeof(src), "%s258EAFA5-E914-47DA-95CA-C5AB0DC85B11", key);
    if (!EVP_Digest(src, strlen(src), dig, &dl, EVP_sha1(), NULL)) return 0;
    EVP_EncodeBlock(want, dig, (int)dl);

    char origin[1024], url[4096], cookie[4096], hostport[320], req[12288];
    ws_page_origin(origin, sizeof(origin));
    int v6 = strchr(host, ':') != NULL;
    if (port == (tls ? 443 : 80)) snprintf(hostport, sizeof(hostport), v6 ? "[%s]" : "%s", host);
    else snprintf(hostport, sizeof(hostport), v6 ? "[%s]:%d" : "%s:%d", host, port);
    snprintf(url, sizeof(url), "%s://%s%s", tls ? "https" : "http", hostport, path);
    cookie[0] = 0;
    cookie_header_for_url(url, cookie, sizeof(cookie));
    cookie[strcspn(cookie, "\r\n")] = 0;
    int n = snprintf(req, sizeof(req),
        "GET %s HTTP/1.1\r\nHost: %s\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: %s\r\nSec-WebSocket-Version: 13\r\n"
        "Origin: %s\r\nUser-Agent: Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36\r\n%s%s%s%s%s\r\n",
        path, hostport, key, origin,
        cookie[0] ? cookie : "", cookie[0] ? "\r\n" : "",
        protocols[0] ? "Sec-WebSocket-Protocol: " : "", protocols, protocols[0] ? "\r\n" : "");
    if (n <= 0 || (size_t)n >= sizeof(req) || !ws_write_all(w, (const unsigned char *)req, (size_t)n, deadline)) return 0;

    /* response head; anything after the blank line is already the first frames */
    char *end = NULL;
    while (!end) {
        unsigned char buf[2048];
        int r = ws_read_some(w, buf, (int)sizeof(buf));
        if (r < 0) return 0;
        if (r == 0) { if (!ws_wait_fd(w->fd, POLLIN, deadline)) return 0; continue; }
        if (!ws_append(&w->in, &w->in_len, &w->in_cap, buf, (size_t)r) || w->in_len > 65536) return 0;
        w->in[w->in_len] = 0;
        end = strstr((char *)w->in, "\r\n\r\n");
    }
    size_t head = (size_t)(end + 4 - (char *)w->in);
    end[2] = 0;
    if (strncmp((char *)w->in, "HTTP/1.1 101", 12) != 0) return 0;
    int accepted = 0;
    for (char *l = strstr((char *)w->in, "\r\n"); l && l[2]; l = strstr(l + 2, "\r\n")) {
        char *h = l + 2;
        int is_acc = strncasecmp(h, "Sec-WebSocket-Accept:", 21) == 0, is_pro = strncasecmp(h, "Sec-WebSocket-Protocol:", 23) == 0;
        if (!is_acc && !is_pro) continue;
        char *v = h + (is_acc ? 21 : 23);
        while (*v == ' ' || *v == '\t') v++;
        size_t vl = strcspn(v, " \t\r\n");
        if (is_acc) accepted = vl == strlen((char *)want) && memcmp(v, want, vl) == 0;
        else snprintf(w->protocol, sizeof(w->protocol), "%.*s", (int)vl, v);
    }
    if (!accepted) return 0;
    memmove(w->in, w->in + head, w->in_len - head);
    w->in_len -= head;
    return 1;
}

/* __nbws.open(url, protocols) -> id */
static JSValue nb_ws_open(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    const char *url = argc > 0 ? JS_ToCString(ctx, argv[0]) : NULL;
    const char *pro = argc > 1 ? JS_ToCString(ctx, argv[1]) : NULL;
    int id = -1, tls = 0, port = 0;
    char host[256] = "", path[2048] = "/";
    JSValue ret = JS_UNDEFINED;
    const char *a = NULL;
    if (url && strncasecmp(url, "wss://", 6) == 0) { tls = 1; a = url + 6; }
    else if (url && strncasecmp(url, "ws://", 5) == 0) a = url + 5;
    if (a && !strpbrk(url, "\r\n ") && !(pro && strpbrk(pro, "\r\n"))) {
        size_t an = strcspn(a, "/?#");
        const char *rest = a + an;
        const char *h = a, *he = NULL, *colon = NULL;
        if (an && *a == '[') { h = a + 1; he = memchr(h, ']', an - 1); if (he && he + 1 < a + an && he[1] == ':') colon = he + 1; }
        else { colon = memchr(a, ':', an); he = colon ? colon : a + an; }
        if (he && he > h && (size_t)(he - h) < sizeof(host) && !memchr(a, '@', an)) {
            memcpy(host, h, (size_t)(he - h));
            port = colon ? atoi(colon + 1) : (tls ? 443 : 80);
            snprintf(path, sizeof(path), "%s%.*s", *rest == '/' ? "" : "/", (int)strcspn(rest, "#"), rest);
        }
    }
    if (!host[0] || port <= 0 || port > 65535) ret = JS_ThrowSyntaxError(ctx, "WebSocket: invalid URL");
    else if (!tls && strncmp(g_href, "https://", 8) == 0 && strcmp(host, "localhost") != 0 && strcmp(host, "127.0.0.1") != 0)
        ret = JS_ThrowTypeError(ctx, "SecurityError: an https page may not open an insecure WebSocket");
    else {
        for (int i = 0; i < WS_MAX; i++) if (!g_ws[i].used) { id = i; break; }
        if (id < 0) ret = JS_ThrowInternalError(ctx, "WebSocket: too many connections");
        else {
            NbWs *w = &g_ws[id];
            memset(w, 0, sizeof(*w));
            w->used = 1; w->fd = -1; w->gen = ++g_ws_gen;
            if (ws_connect(w, host, port, path, tls, pro ? pro : "")) w->pend_open = 1;
            else { if (g_out) fprintf(g_out, "ERROR|WebSocket connect failed: %s\n", host); w->pend_fail = 1; }
            ret = JS_NewInt32(ctx, id);
        }
    }
    if (url) JS_FreeCString(ctx, url);
    if (pro) JS_FreeCString(ctx, pro);
    return ret;
}

/* __nbws.send(id, string | ArrayBuffer) */
static JSValue nb_ws_send(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    int32_t id = -1;
    if (argc < 2 || JS_ToInt32(ctx, &id, argv[0]) || id < 0 || id >= WS_MAX || !g_ws[id].used || g_ws[id].sent_close) return JS_FALSE;
    size_t n = 0;
    int ok = 0;
    if (JS_IsString(argv[1])) {
        const char *s = JS_ToCStringLen(ctx, &n, argv[1]);
        if (s) { ok = ws_send_frame(&g_ws[id], 1, (const unsigned char *)s, n); JS_FreeCString(ctx, s); }
    } else {
        uint8_t *b = JS_GetArrayBuffer(ctx, &n, argv[1]);
        if (b) ok = ws_send_frame(&g_ws[id], 2, b, n);
        else { JSValue ex = JS_GetException(ctx); JS_FreeValue(ctx, ex); }
    }
    return JS_NewBool(ctx, ok);
}

/* __nbws.close(id, code, reason) */
static JSValue nb_ws_close(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    int32_t id = -1, code = 0;
    if (argc < 1 || JS_ToInt32(ctx, &id, argv[0]) || id < 0 || id >= WS_MAX || !g_ws[id].used || g_ws[id].sent_close) return JS_UNDEFINED;
    if (argc > 1 && !JS_IsUndefined(argv[1])) (void)JS_ToInt32(ctx, &code, argv[1]);
    NbWs *w = &g_ws[id];
    if (w->pend_fail) return JS_UNDEFINED;
    size_t rn = 0;
    const char *r = argc > 2 && !JS_IsUndefined(argv[2]) ? JS_ToCStringLen(ctx, &rn, argv[2]) : NULL;
    ws_send_close(w, code, r ? r : "", rn);
    w->close_deadline = now_ms() + WS_CLOSE_MS;
    w->pend_open = 0;
    if (r) JS_FreeCString(ctx, r);
    return JS_UNDEFINED;
}

/* The page-facing class. readyState and events live here; C only moves bytes. */
static const char NB_WS_SHIM[] =
"(function(native){"
"var live={},te=['open','message','message','error','close'];"
"function err(name,msg){var e=new Error(msg);e.name=name;return e;}"
"function fire(ws,ev){ev.target=ev.currentTarget=ev.srcElement=ws;"
" var h=ws['on'+ev.type],l=(ws._l[ev.type]||[]).slice();if(typeof h==='function')l.unshift(h);"
" for(var i=0;i<l.length;i++){try{typeof l[i]==='function'?l[i].call(ws,ev):l[i].handleEvent(ev);}catch(x){try{console.error(String(x&&x.stack||x));}catch(_){}}}}"
"function WebSocket(url,protocols){"
" if(!(this instanceof WebSocket))throw new TypeError(\"Failed to construct 'WebSocket': use 'new'\");"
" url=String(url&&url.href||url).replace(/^http(s?):/i,'ws$1:');"
" if(url.indexOf('#')>=0)throw err('SyntaxError','WebSocket URL must not have a fragment');"
" var p=protocols===undefined?'':[].concat(protocols).join(', ');"
" Object.defineProperty(this,'_l',{value:{}});"
" this.url=url;this.readyState=0;this.bufferedAmount=0;this.extensions='';this.protocol='';this.binaryType='blob';"
" this.onopen=this.onmessage=this.onerror=this.onclose=null;"
" var id=native.open(url,p);Object.defineProperty(this,'_id',{value:id});live[id]=this;}"
"var P=WebSocket.prototype;"
"['CONNECTING','OPEN','CLOSING','CLOSED'].forEach(function(n,i){Object.defineProperty(WebSocket,n,{value:i,enumerable:true});Object.defineProperty(P,n,{value:i,enumerable:true});});"
"P.send=function(d){if(this.readyState===0)throw err('InvalidStateError','WebSocket is still connecting');"
" if(this.readyState!==1)return;var self=this,id=this._id;"
" if(d&&typeof d.arrayBuffer==='function'){d.arrayBuffer().then(function(b){if(live[id]===self)native.send(id,b);});return;}"
" if(d instanceof ArrayBuffer)native.send(id,d);"
" else if(ArrayBuffer.isView(d))native.send(id,d.buffer.slice(d.byteOffset,d.byteOffset+d.byteLength));"
" else native.send(id,String(d));};"
"P.close=function(code,reason){"
" if(code!==undefined&&code!==1000&&!(code>=3000&&code<=4999))throw err('InvalidAccessError','WebSocket close code must be 1000 or 3000-4999');"
" if(this.readyState>=2)return;this.readyState=2;native.close(this._id,code===undefined?1000:code,reason);};"
"P.addEventListener=function(t,f){if(!f)return;var l=this._l[t]||(this._l[t]=[]);if(l.indexOf(f)<0)l.push(f);};"
"P.removeEventListener=function(t,f){var l=this._l[t]||[],i=l.indexOf(f);if(i>=0)l.splice(i,1);};"
"P.dispatchEvent=function(ev){fire(this,ev);return true;};"
"Object.defineProperty(globalThis,'__nbws_dispatch',{configurable:true,value:function(id,type,data,code,extra){"
" var ws=live[id];if(!ws)return;var ev={type:te[type],bubbles:false,cancelable:false,defaultPrevented:false,isTrusted:true,timeStamp:Date.now(),preventDefault:function(){},stopPropagation:function(){}};"
" if(type===0){if(ws.readyState!==0)return;ws.readyState=1;ws.protocol=extra;}"
" else if(type===1||type===2){if(ws.readyState!==1)return;ev.data=(type===2&&ws.binaryType==='blob'&&typeof Blob!=='undefined')?new Blob([data]):data;"
"  ev.origin=ws.url.replace(/^(wss?:\\/\\/[^\\/?#]*).*$/,'$1');ev.lastEventId='';ev.source=null;ev.ports=[];}"
" else if(type===4){delete live[id];ws.readyState=3;ev.code=code;ev.reason=extra;ev.wasClean=data;}"
" fire(ws,ev);}});"
"globalThis.WebSocket=WebSocket;"
"})";

static void nb_ws_install(JSContext *ctx) {
    JSValue native = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, native, "open", JS_NewCFunction(ctx, nb_ws_open, "open", 2));
    JS_SetPropertyStr(ctx, native, "send", JS_NewCFunction(ctx, nb_ws_send, "send", 2));
    JS_SetPropertyStr(ctx, native, "close", JS_NewCFunction(ctx, nb_ws_close, "close", 3));
    JSValue fn = JS_Eval(ctx, NB_WS_SHIM, sizeof(NB_WS_SHIM) - 1, "<websocket>", JS_EVAL_TYPE_GLOBAL);
    if (JS_IsFunction(ctx, fn)) {
        JSValue r = JS_Call(ctx, fn, JS_UNDEFINED, 1, (JSValueConst *)&native);
        if (JS_IsException(r)) { JSValue ex = JS_GetException(ctx); JS_FreeValue(ctx, ex); }
        JS_FreeValue(ctx, r);
    } else { JSValue ex = JS_GetException(ctx); JS_FreeValue(ctx, ex); }
    JS_FreeValue(ctx, fn);
    JS_FreeValue(ctx, native);
}
