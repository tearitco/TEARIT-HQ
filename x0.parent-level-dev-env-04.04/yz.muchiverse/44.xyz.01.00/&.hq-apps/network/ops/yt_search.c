/* yt_search.c — pure-C YouTube search via youtubei/v1/search (ANDROID client)
 * System curl only, no third-party JSON library.
 *
 * usage: yt_search <query> [max]
 *        yt_search --file <response.json> [max]
 *
 * Network mode: POSTs one search request (body from a temp file, curl run
 * with fork+execvp and an argv array, 30 s limit), writes the response to a
 * temp file, then parses it. Temp files are removed on every exit path.
 *
 * Output: one line per compactVideoRenderer to stdout,
 *   videoId<TAB>title<TAB>channel<TAB>length<TAB>thumburl
 *   (length = "LIVE" if absent; thumburl = last ytimg URL in the
 *   renderer's thumbnail array, empty when the block has none)
 * Default max 20, capped at 50 (max<1 -> default).
 * Exit 0 with rows; exit 1 with one line on stderr on failure/no results.
 * Nothing else is written to stdout.
 */

#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define API_KEY "AIzaSyA8eiZmM1FaDVjRy-df2KTyQ_vz_yYM39w"
#define SEARCH_URL "https://www.youtube.com/youtubei/v1/search?key=" API_KEY
#define CLIENT_VER "20.05.36"
#define USER_AGENT "com.google.android.youtube/20.05.36 (Linux; U; Android 14) gzip"
#define DEFAULT_MAX 20
#define CAP_MAX 50
#define CURL_TIMEOUT "30"

typedef struct {
    char *buf;
    size_t len;
    size_t cap;
} Buf;

static void buf_init(Buf *b) { b->buf = NULL; b->len = 0; b->cap = 0; }

static int buf_grow(Buf *b, size_t need) {
    if (b->len + need + 1 > b->cap) {
        size_t ncap = b->cap ? b->cap : 1024;
        while (ncap < b->len + need + 1) ncap *= 2;
        char *nb = realloc(b->buf, ncap);
        if (!nb) return 0;
        b->buf = nb;
        b->cap = ncap;
    }
    return 1;
}

static int buf_putc(Buf *b, char c) {
    if (!buf_grow(b, 1)) return 0;
    b->buf[b->len++] = c;
    return 1;
}

static int buf_puts(Buf *b, const char *s) {
    size_t n = strlen(s);
    if (!buf_grow(b, n)) return 0;
    memcpy(b->buf + b->len, s, n);
    b->len += n;
    return 1;
}

static const char *cstr(Buf *b) {
    if (!buf_grow(b, 0)) return "";
    b->buf[b->len] = '\0';
    return b->buf;
}

static void buf_free(Buf *b) {
    free(b->buf);
    b->buf = NULL;
    b->len = 0;
    b->cap = 0;
}

/* read whole file into buf (NUL terminated). 1 on success, 0 otherwise. */
static int read_file(const char *path, Buf *out) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    struct stat st;
    if (fstat(fileno(f), &st) == 0 && st.st_size > 0) {
        size_t need = (size_t)st.st_size;
        if (!buf_grow(out, need)) { fclose(f); return 0; }
        size_t n = fread(out->buf, 1, need, f);
        out->len = n;
    } else {
        char tmp[4096];
        size_t n;
        while ((n = fread(tmp, 1, sizeof tmp, f)) > 0) {
            if (!buf_grow(out, n)) { fclose(f); return 0; }
            memcpy(out->buf + out->len, tmp, n);
            out->len += n;
        }
    }
    fclose(f);
    if (!buf_grow(out, 0)) return 0;
    out->buf[out->len] = '\0';
    return 1;
}

/* JSON-escape `src` into `out`: quote, backslash, control chars as \u00XX. */
static int escape_query(Buf *out, const char *src) {
    for (const char *s = src; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"') { if (!buf_puts(out, "\\\"")) return 0; }
        else if (c == '\\') { if (!buf_puts(out, "\\\\")) return 0; }
        else if (c < 0x20) {
            char esc[8];
            snprintf(esc, sizeof esc, "\\u%04X", (unsigned)c);
            if (!buf_puts(out, esc)) return 0;
        }
        else if (!buf_putc(out, (char)c)) return 0;
    }
    return 1;
}

static int is_hex(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

/* Append code point cp as UTF-8. */
static int put_utf8(Buf *b, uint32_t cp) {
    if (cp < 0x80) return buf_putc(b, (char)cp);
    if (cp < 0x800) return buf_putc(b, (char)(0xC0 | (cp >> 6))) &&
                           buf_putc(b, (char)(0x80 | (cp & 0x3F)));
    if (cp < 0x10000) return buf_putc(b, (char)(0xE0 | (cp >> 12))) &&
                             buf_putc(b, (char)(0x80 | ((cp >> 6) & 0x3F))) &&
                             buf_putc(b, (char)(0x80 | (cp & 0x3F)));
    return buf_putc(b, (char)(0xF0 | (cp >> 18))) &&
           buf_putc(b, (char)(0x80 | ((cp >> 12) & 0x3F))) &&
           buf_putc(b, (char)(0x80 | ((cp >> 6) & 0x3F))) &&
           buf_putc(b, (char)(0x80 | (cp & 0x3F)));
}
/* Decode a JSON string starting at s (s points at the opening quote), bounded
 * by end. Decodes \" \\ \/ \n \t \r \b \f and \uXXXX (surrogate pairs included,
 * emitted as valid UTF-8). Decoded control chars (< 0x20) become spaces so
 * fields stay single-column. Returns 1 on success, 0 on unterminated/invalid.
 */
static int decode_string(const char *s, const char *end, Buf *out) {
    int rc = 0;
    if (s < end && *s == '"') {
        s++;
        rc = 1;
        while (s < end) {
            char c = *s++;
            if (c == '"') break;
            if (c == '\\') {
                if (s >= end) { rc = 0; break; }
                char e = *s++;
                switch (e) {
                case '"': if (!buf_putc(out, '"')) { rc = 0; break; } break;
                case '\\': if (!buf_putc(out, '\\')) { rc = 0; break; } break;
                case '/':  if (!buf_putc(out, '/'))  { rc = 0; break; } break;
                case 'n':  if (!buf_putc(out, '\n')) { rc = 0; break; } break;
                case 't':  if (!buf_putc(out, '\t')) { rc = 0; break; } break;
                case 'r':  if (!buf_putc(out, '\r')) { rc = 0; break; } break;
                case 'b':  if (!buf_putc(out, '\b')) { rc = 0; break; } break;
                case 'f':  if (!buf_putc(out, '\f')) { rc = 0; break; } break;
                case 'u': {
                    if ((size_t)(end - s) < 4) { rc = 0; break; }
                    int ok = 1;
                    for (int i = 0; i < 4; i++) if (!is_hex(s[i])) ok = 0;
                    if (!ok) { rc = 0; break; }
                    uint32_t cp = (uint32_t)strtoul(s, NULL, 16);
                    s += 4;
                    if (cp >= 0xD800 && cp <= 0xDBFF &&
                        (size_t)(end - s) >= 6 && s[0] == '\\' && s[1] == 'u') {
                        int ok2 = 1;
                        for (int i = 0; i < 4; i++) if (!is_hex(s[2 + i])) ok2 = 0;
                        if (ok2) {
                            uint32_t cp2 = (uint32_t)strtoul(s + 2, NULL, 16);
                            if (cp2 >= 0xDC00 && cp2 <= 0xDFFF) {
                                cp = 0x10000 + ((cp - 0xD800) << 10) + (cp2 - 0xDC00);
                                s += 6;
                            }
                        }
                    }
                    if (!put_utf8(out, cp)) { rc = 0; break; }
                    break;
                }
                default: break; /* unknown escape: drop */
                }
                if (!rc) break;
            } else {
                if (!buf_putc(out, c)) { rc = 0; break; }
            }
        }
    }
    if (rc) {
        for (size_t i = 0; i < out->len; i++)
            if ((unsigned char)out->buf[i] < 0x20) out->buf[i] = ' ';
    }
    return rc;
}

static int is_ws(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

/* Find quoted key `key` followed by ':' within [p, end); return pointer to the
 * value start (just after the colon and surrounding whitespace), or NULL.
 * The key is matched as a whole quoted token, so values containing the word
 * cannot confuse it.
 */
static const char *find_key_value(const char *p, const char *end, const char *key) {
    size_t klen = strlen(key);
    while (p + klen + 2 <= end) {
        if (*p == '"' && memcmp(p + 1, key, klen) == 0 && p[klen + 1] == '"') {
            const char *q = p + klen + 2;
            while (q < end && is_ws(*q)) q++;
            if (q < end && *q == ':') {
                q++;
                while (q < end && is_ws(*q)) q++;
                return q;
            }
        }
        p++;
    }
    return NULL;
}

/* Decode the quoted string value of `key` directly. */
static int field_string(const char *blk, const char *end, const char *key, Buf *out) {
    const char *v = find_key_value(blk, end, key);
    if (!v || *v != '"') return 0;
    return decode_string(v, end, out);
}

/* Decode the string found under `key` then `subkey` (subkey NULL means the
 * located `key` position itself holds the string value).
 */
static int field_text(const char *blk, const char *end, const char *key,
                      const char *subkey, Buf *out) {
    const char *v = find_key_value(blk, end, key);
    if (!v) return 0;
    const char *w = subkey ? find_key_value(v, end, subkey) : v;
    if (!w || *w != '"') return 0;
    return decode_string(w, end, out);
}

/* Print at most `max` results from `buf` ([0,len)), return number printed. */
static int print_results(const char *buf, size_t len, int max) {
    const char *end = buf + len;
    const char *p = buf;
    int n = 0;
    while (n < max) {
        const char *m = strstr(p, "\"compactVideoRenderer\"");
        if (!m) break;
        const char *nxt = strstr(m + 22, "\"compactVideoRenderer\"");
        const char *blk_end = nxt ? nxt : end;

        Buf idb, tb, cb, lb, thb;
        buf_init(&idb); buf_init(&tb); buf_init(&cb); buf_init(&lb); buf_init(&thb);

        (void)field_string(m, blk_end, "videoId", &idb);
        (void)field_text(m, blk_end, "title", "text", &tb);
        (void)field_text(m, blk_end, "longBylineText", "text", &cb);
        /* Thumbnail: last ytimg url in the thumbnail array (largest last).
         * Scan scope ends at the title key that follows the array. */
        {
            const char *tv = find_key_value(m, blk_end, "thumbnail");
            if (tv) {
                const char *tk = find_key_value(tv, blk_end, "title");
                const char *send = tk ? tk : blk_end;
                const char *u = tv;
                const char *uv;
                while ((uv = find_key_value(u, send, "url")) != NULL) {
                    Buf cand; buf_init(&cand);
                    if (*uv == '"' && decode_string(uv, send, &cand) && strstr(cstr(&cand), "ytimg.com")) {
                        buf_free(&thb); thb = cand;
                    } else {
                        buf_free(&cand);
                    }
                    u = uv + 1;
                }
            }
        }
        const char *lv = find_key_value(m, blk_end, "lengthText");
        if (!lv) buf_puts(&lb, "LIVE");
        else {
            (void)field_text(m, blk_end, "lengthText", "text", &lb);
            if (!cstr(&lb)[0]) (void)field_text(lv, blk_end, "simpleText", NULL, &lb);
        }

        printf("%s\t%s\t%s\t%s\t%s\n", cstr(&idb), cstr(&tb), cstr(&cb), cstr(&lb), cstr(&thb));
        buf_free(&idb); buf_free(&tb); buf_free(&cb); buf_free(&lb); buf_free(&thb);
        p = blk_end;
        n++;
    }
    return n;
}

static int parse_max(const char *s) {
    if (!s || !*s) return DEFAULT_MAX;
    char *ep = NULL;
    long m = strtol(s, &ep, 10);
    if (ep == s || *ep != '\0') return DEFAULT_MAX;
    if (m < 1) return DEFAULT_MAX;
    if (m > CAP_MAX) return CAP_MAX;
    return (int)m;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <query> [max] | %s --file <response.json> [max]\n",
                argv[0], argv[0]);
        return 1;
    }

    int file_mode = 0;
    const char *path = NULL;
    const char *query = NULL;
    const char *maxarg = NULL;

    if (strcmp(argv[1], "--file") == 0) {
        if (argc < 3) {
            fprintf(stderr, "usage: %s --file <response.json> [max]\n", argv[0]);
            return 1;
        }
        file_mode = 1;
        path = argv[2];
        maxarg = argc > 3 ? argv[3] : NULL;
    } else {
        query = argv[1];
        maxarg = argc > 2 ? argv[2] : NULL;
    }
    int max = parse_max(maxarg);

    Buf resp;
    buf_init(&resp);

    if (file_mode) {
        if (!read_file(path, &resp)) {
            fprintf(stderr, "yt_search: cannot read '%s'\n", path);
            return 1;
        }
    } else {
        /* Build the request body. */
        Buf body;
        buf_init(&body);
        if (!buf_puts(&body, "{\"context\":{\"client\":{\"clientName\":\"ANDROID\",\"clientVersion\":\"") ||
            !buf_puts(&body, CLIENT_VER) ||
            !buf_puts(&body, "\",\"androidSdkVersion\":33,\"hl\":\"en\",\"gl\":\"US\",\"userAgent\":\"") ||
            !buf_puts(&body, USER_AGENT) ||
            !buf_puts(&body, "\"}},\"query\":\"") ||
            !escape_query(&body, query) ||
            !buf_puts(&body, "\"}")) {
            fprintf(stderr, "yt_search: failed to build request body\n");
            buf_free(&body);
            return 1;
        }

        char btmpl[] = "/tmp/yt_search_body.XXXXXX";
        char otmpl[] = "/tmp/yt_search_out.XXXXXX";
        char datap[128];

        int bfd = mkstemp(btmpl);
        snprintf(datap, sizeof datap, "@%s", btmpl);
        if (bfd < 0) {
            fprintf(stderr, "yt_search: mkstemp failed\n");
            buf_free(&body);
            return 1;
        }
        ssize_t w = write(bfd, body.buf, body.len);
        int body_ok = (w >= 0 && (size_t)w == body.len && close(bfd) == 0);
        buf_free(&body);
        if (!body_ok) {
            unlink(btmpl);
            fprintf(stderr, "yt_search: failed to write request body\n");
            return 1;
        }

        int ofd = mkstemp(otmpl);
        if (ofd < 0) {
            unlink(btmpl);
            fprintf(stderr, "yt_search: mkstemp failed\n");
            return 1;
        }
        close(ofd);

        pid_t pid = fork();
        int curl_ok = 0;
        int code = -1;
        if (pid < 0) {
            unlink(btmpl);
            unlink(otmpl);
            fprintf(stderr, "yt_search: fork failed\n");
            return 1;
        }
        if (pid == 0) {
            int dnull = open("/dev/null", O_WRONLY);
            if (dnull >= 0) {
                dup2(dnull, STDERR_FILENO);
                close(dnull);
            }
            char *av[] = { "curl", "-s", "-S", "-f", "-m", CURL_TIMEOUT,
                           "-H", "Content-Type: application/json",
                           "-A", USER_AGENT,
                           "--data-binary", datap,
                           SEARCH_URL, "-o", otmpl, NULL };
            execvp("curl", av);
            _exit(127);
        }
        int status = 0;
        waitpid(pid, &status, 0);
        unlink(btmpl);
        if (WIFEXITED(status)) {
            curl_ok = WEXITSTATUS(status) == 0;
            code = WEXITSTATUS(status);
        }
        if (!curl_ok) {
            unlink(otmpl);
            fprintf(stderr, "yt_search: curl failed (exit %d)\n", code);
            return 1;
        }
        int rok = read_file(otmpl, &resp);
        unlink(otmpl);
        if (!rok) {
            fprintf(stderr, "yt_search: cannot read curl output\n");
            return 1;
        }
    }

    int n = print_results(resp.buf, resp.len, max);
    buf_free(&resp);
    if (n == 0) {
        fprintf(stderr, "yt_search: no results\n");
        return 1;
    }
    return 0;
}
