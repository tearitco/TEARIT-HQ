#define _POSIX_C_SOURCE 200809L
/* network_browser_manager.c - real manager for the "network browser"
 * HQ app, CENTROID_GOLD_STD.md's first real proof case (2026-08-31,
 * direct instruction: "i wanna start the centroid browser, all the way
 * to cli mirroring and it should have a manager to make sure all that
 * is cohesive, even if it just parses some simple html from a
 * webpage"). Shape copied directly from khtpm_hq_manager.c's own
 * proven contract (poll loop, atomic tmp+rename publish, one pending
 * action line consumed then cleared) - not invented fresh, per
 * CENTROID_GOLD_STD.md §3 rule 2 ("business logic lives in a real,
 * separate manager process").
 *
 * Real, deliberately scoped-down HTML handling: fetches a URL with
 * `curl` (already on this house's Linux/macOS legs, no new dependency)
 * and does a real, simple, manual (no regex, no libxml) text+link
 * extraction - title, visible text broken into lines at block-tag
 * boundaries, <a href> targets. This is NOT a real HTML/CSS renderer
 * (layout, images, JS - all explicitly out of scope) - just enough
 * real parsing of REAL fetched pages to prove the centroid pattern
 * (one manager, one real published projection, two symmetric
 * renderers) end to end with real content instead of a canned fixture.
 *
 * Publishes, atomically (tmp+rename, matching publish_common_events()'s
 * own convention), every time a fetch completes:
 *   #.desktop/network_browser_page.state.txt
 *     URL|<url actually fetched>
 *     TITLE|<page title, or empty>
 *     TEXT|<one visible text line>        (repeated, document order)
 *     LINK|<resolved href>|<link text>    (repeated, document order)
 *     IMG|<sprite_dir>|<alt>             (page <img>, house sprite.csv dir)
 *     VIDEO|<sprite_dir>|<url>|<alt>     (page <video>, poster sprite + ffplay)
 *   #.desktop/network_browser_status.state.txt
 *     one line: "idle" | "loading" | "ready" | "stopped" | "error: <detail>"
 *
 * Consumes #.desktop/network_browser_request.txt, one pending line at a
 * time, truncated back to empty after handling (same real contract as
 * khtpm_open_hai_manager.c's own request file):
 *   go:<url>   - fetch <url> (resolved against the current page's URL
 *                if it looks relative), publish the state files above;
 *                clears the forward stack
 *   back:      - push current URL onto forward stack, pop back stack, fetch
 *   forward:   - push current URL onto back stack, pop forward stack, fetch
 *   stop:      - if a curl child is running, kill it and publish "stopped"
 *   reload:    - fetch current URL again (no stack change)
 *   bookmark:  - append current URL to bookmarks table
 *   tab:<n>    - switch to tab n (save snapshot, load target, no curl
 *                unless that tab's snapshot is missing)
 *   newtab:    - next index under cap 8, blank page, switch to it
 *   closetab:  - close current tab (keep at least one); compact 0..n-1
 *
 * Tabs (cap 8) live in #.desktop/network_browser_tabs.txt
 *   TAB | <index> | <url> | <title> | current
 * Snapshots: #.desktop/nb_tabs/<index>/page.state.txt and url.txt
 * On manager start, if tabs.txt exists, the CURRENT tab snapshot is loaded
 * into page.state (no fetch). Missing tabs.txt = first-run blank Ready page.
 * Back/Forward/History stacks stay global (shared across tabs).
 *
 * Navigation files under #.desktop:
 *   network_browser_history.log.txt  append-only visit log (sidebar)
 *   network_browser_back.txt         Back stack (one URL per line)
 *   network_browser_forward.txt      Forward stack (one URL per line)
 *
 * REAL, NEW 2026-09-01 (khtpm-generic-dispatch-design.md's own real
 * conversion writeup): generates a real, live .chtpm projection from the
 * manager's own published state (current URL, page title/text/links,
 * status) every main-loop tick, using only generic tags (sidebar/panel/
 * scrolllist/item/text/cli_io) - zero new renderer C specific to this
 * app. The renderer (khtpm_core_render.+x) picks it up via its generic
 * reparse_chtpm_if_changed() capability. Follows the exact pattern
 * khtpm_open_hai_manager.c already proved.
 *
 * Usage: network_browser_manager.+x <house_root> [--data-root <dir>]
 */
#define _BSD_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <time.h>
#include <dirent.h>
#include <unistd.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <signal.h>
#include <errno.h>
#include <poll.h>
#include <fcntl.h>
#include <sys/file.h>

#include "nb_dom.h"

#define PATH_BUF 4352

static char g_chtpm_output_path[PATH_BUF];
/* REAL, NEW 2026-09-03 - static-template port: when launched with argv "ui"
 * (the <module id="ui"> in network-browser-hq.xhtpm), the manager writes a
 * key=value UI file for the static template instead of regenerating the
 * whole .chtpm markup every tick. The old write_chtpm_projection() path
 * stays as rollback (old network-browser-hq.chtpm + button.sh, no "ui" arg). */
static char g_ui_output_path[PATH_BUF];
static int  g_mode_ui = 0;
static char g_package_dir[PATH_BUF];

/* Small local case-insensitive strstr - strcasestr isn't in strict C11
 * everywhere this house builds (macOS leg), so a real local copy avoids
 * a portability landmine rather than assuming glibc's extension. */
static const char *strcasestr_local(const char *hay, const char *needle) {
    size_t nlen = strlen(needle);
    if (!nlen) return hay;
    for (; *hay; hay++) {
        if (strncasecmp(hay, needle, nlen) == 0) return hay;
    }
    return NULL;
}

static void mkdir_p_local(const char *path) {
    char tmp[PATH_BUF];
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') { *p = '\0'; mkdir(tmp, 0755); *p = '/'; }
    }
    mkdir(tmp, 0755);
}
#define PAGE_BUF_MAX (8 * 1024 * 1024) /* real, generous cap - real pages this manager will actually be pointed at are small; a huge page is truncated, not a crash */
#define MAX_LINES 4096

static char g_house[PATH_BUF];
static char g_request_path[PATH_BUF];
static char g_page_state_path[PATH_BUF];
static char g_status_path[PATH_BUF];
static char g_tmp_html_path[PATH_BUF];
static char g_tmp_dom_path[PATH_BUF];
static char g_current_url[PATH_BUF] = "";
/* POST body stashed by the post: request branch for do_fetch's curl
 * config writer (cleared after each fetch). */
static char g_post_body[8192] = "";
/* Multipart upload plan (2026-10-08): "<name>=<path>" entries joined by
 * \x1f, set from an `upload:` request line and consumed by the curl
 * config writer. Empty means "no files, ordinary urlencoded body". */
static char g_multipart[PATH_BUF * 4] = "";

static void path_join(char *out, size_t outsz, const char *a, const char *b) {
    snprintf(out, outsz, "%s/%s", a, b);
}

/* Atomic publish - same real tmp+rename shape as khtpm_hq_manager.c's
 * publish_common_events(), never a direct in-place write a reader
 * could see half-written. */
static FILE *atomic_open(const char *final_path, char *tmp_out, size_t tmp_out_sz) {
    snprintf(tmp_out, tmp_out_sz, "%s.tmp", final_path);
    return fopen(tmp_out, "w");
}
static void atomic_commit(const char *final_path, const char *tmp_path) {
    rename(tmp_path, final_path);
}

static void publish_status(const char *status) {
    char tmp[PATH_BUF];
    FILE *f = atomic_open(g_status_path, tmp, sizeof(tmp));
    if (!f) return;
    fprintf(f, "%s\n", status);
    fclose(f);
    atomic_commit(g_status_path, tmp);
}

/* ---------- real, simple, manual HTML extraction (no regex/libxml) ---------- */

static void html_decode_entities(char *s) {
    /* Real, small, in-place entity decode - the common real-world set,
     * not a full spec implementation (deliberately out of scope).
     * Numeric &#039; / &#39; / &#x27; too - catalog.json comments use them. */
    char *r = s, *w = s;
    while (*r) {
        if (*r == '&') {
            if (strncmp(r, "&amp;", 5) == 0) { *w++ = '&'; r += 5; continue; }
            if (strncmp(r, "&lt;", 4) == 0) { *w++ = '<'; r += 4; continue; }
            if (strncmp(r, "&gt;", 4) == 0) { *w++ = '>'; r += 4; continue; }
            if (strncmp(r, "&quot;", 6) == 0) { *w++ = '"'; r += 6; continue; }
            if (strncmp(r, "&apos;", 6) == 0) { *w++ = '\''; r += 6; continue; }
            if (strncmp(r, "&nbsp;", 6) == 0) { *w++ = ' '; r += 6; continue; }
            if (r[1] == '#') {
                const char *q = r + 2;
                int hex = 0;
                if (*q == 'x' || *q == 'X') { hex = 1; q++; }
                if (*q) {
                    char *end = NULL;
                    unsigned long cp = strtoul(q, &end, hex ? 16 : 10);
                    if (end && end > q && *end == ';') {
                        if (cp == 39 || cp == 8216 || cp == 8217) *w++ = '\'';
                        else if (cp == 34 || cp == 8220 || cp == 8221) *w++ = '"';
                        else if (cp == 160) *w++ = ' ';
                        else if (cp >= 32 && cp < 128) *w++ = (char)cp;
                        r = end + 1;
                        continue;
                    }
                }
            }
        }
        *w++ = *r++;
    }
    *w = '\0';
}

static void collapse_ws(char *s);

/* Percent-decode in place-safe fashion (2026-10-08, multipart upload).
 * The submit script urlencodes the ordinary fields; curl's `form` option
 * does its OWN encoding, so handing it the still-encoded string would
 * double-encode every value. Decode before it reaches the config.
 * '+' means space in an urlencoded string, per application/x-www-form-urlencoded. */
static void url_decode(const char *in, char *out, size_t outsz) {
    size_t o = 0;
    for (const char *p = in; *p && o + 1 < outsz; p++) {
        if (*p == '+') { out[o++] = ' '; continue; }
        if (*p == '%' && isxdigit((unsigned char)p[1]) && isxdigit((unsigned char)p[2])) {
            char hex[3] = { p[1], p[2], 0 };
            out[o++] = (char)strtol(hex, NULL, 16);
            p += 2;
            continue;
        }
        out[o++] = *p;
    }
    out[o] = 0;
}
static void strip_pipes(char *s);

/* Sprite-grid item caption: longer than the old 22-char cut, entities
 * decoded (&gt; &lt; &amp; &#039; &quot; &nbsp; and numeric), raw http(s)
 * URL spam dropped (catalog sticky often concatenates title + URLs). One
 * line. Cap 44 so a 64px blit tile still has a usable word, not "KPO...".
 * page.state stores the decoded caption; xml_escape() still writes
 * well-formed chtpm label= (source keeps &amp;/&gt;). */
#define NB_SPRITE_LAB_MAX 44
static void fill_sprite_shortlab(const char *raw, char *out, size_t outsz) {
    char work[600];
    size_t n, cap;
    char *hp, *hp2;
    if (!out || outsz < 2) return;
    snprintf(work, sizeof(work), "%s", raw ? raw : "");
    html_decode_entities(work);
    collapse_ws(work);
    hp = strstr(work, "https://");
    hp2 = strstr(work, "http://");
    if (hp2 && (!hp || hp2 < hp)) hp = hp2;
    if (hp) {
        while (hp > work && (hp[-1] == ':' || hp[-1] == ' ')) hp--;
        *hp = '\0';
        collapse_ws(work);
    }
    if (!work[0]) {
        snprintf(out, outsz, " ");
        return;
    }
    cap = NB_SPRITE_LAB_MAX;
    if (cap + 1 > outsz) cap = outsz - 1;
    n = strlen(work);
    if (n > cap) {
        memcpy(out, work, cap);
        out[cap] = '\0';
    } else {
        memcpy(out, work, n + 1);
    }
}

static void collapse_ws(char *s) {
    char *r = s, *w = s;
    int last_space = 1; /* trim leading */
    while (*r) {
        unsigned char c = (unsigned char)*r;
        if (isspace(c)) {
            if (!last_space) { *w++ = ' '; last_space = 1; }
        } else {
            *w++ = (char)c;
            last_space = 0;
        }
        r++;
    }
    if (w > s && w[-1] == ' ') w--; /* trim trailing */
    *w = '\0';
}

static int is_block_tag(const char *name) {
    static const char *blocks[] = {
        "p", "div", "br", "li", "h1", "h2", "h3", "h4", "h5", "h6",
        "tr", "section", "article", "header", "footer", "ul", "ol",
        "table", "blockquote", NULL
    };
    for (int i = 0; blocks[i]; i++) if (strcasecmp(name, blocks[i]) == 0) return 1;
    return 0;
}

/* REAL, NEW 2026-09-01 - XML entity escaping for .chtpm projection
 * generation (ported from khtpm_open_hai_manager.c) */
static void xml_escape(const char *in, char *out, size_t outsz) {
    size_t o = 0;
    for (size_t i = 0; in[i] && o + 6 < outsz; i++) {
        switch (in[i]) {
            case '&': o += snprintf(out + o, outsz - o, "&amp;"); break;
            case '<': o += snprintf(out + o, outsz - o, "&lt;"); break;
            case '>': o += snprintf(out + o, outsz - o, "&gt;"); break;
            case '"': o += snprintf(out + o, outsz - o, "&quot;"); break;
            /* the renderer substitutes ${name} over the whole .chtpm text,
             * and a page-made one can swallow the quotes between two
             * attributes: split the pair */
            case '$': o += snprintf(out + o, outsz - o, in[i + 1] == '{' ? "$ " : "$"); break;
            default: if (o + 1 < outsz) out[o++] = in[i]; break;
        }
    }
    out[o] = '\0';
}

/* Shell single-quote escaping for .chtpm projection generation
 * (ported from khtpm_open_hai_manager.c). Control characters are dropped:
 * a newline would start a new key=value row in ui.txt, which is a new
 * action the page chose. */
static void shell_escape_squote(const char *in, char *out, size_t outsz) {
    size_t o = 0;
    for (size_t i = 0; in[i] && o + 4 < outsz; i++) {
        if ((unsigned char)in[i] < 0x20 || in[i] == 0x7f) continue;
        if (in[i] == '\'') {
            o += snprintf(out + o, outsz - o, "'\\''");
        } else {
            if (o + 1 < outsz) out[o++] = in[i];
        }
    }
    out[o] = '\0';
}

/* The whole action="..." value of a .chtpm item: <head> '<page text>',
 * shell-quoted and then XML-escaped as one string, so page text can close
 * neither the shell quote nor the attribute. '$' is written outside the
 * single quotes as \$ so no ${ ever appears in the generated file. */
static void chtpm_action(const char *head, const char *page_text, char *out, size_t outsz) {
    char sq[PATH_BUF * 2], nd[PATH_BUF * 3], raw[PATH_BUF * 4];
    shell_escape_squote(page_text, sq, sizeof(sq));
    size_t o = 0;
    for (size_t i = 0; sq[i] && o + 5 < sizeof(nd); i++) {
        if (sq[i] == '$') { memcpy(nd + o, "'\\$'", 4); o += 4; }
        else nd[o++] = sq[i];
    }
    nd[o] = '\0';
    snprintf(raw, sizeof(raw), "%s '%s'", head, nd);
    xml_escape(raw, out, outsz);
}

/* fork + execv with no shell; stdout to out_path (NULL = /dev/null),
 * stderr to /dev/null. Returns 0 only when the program exits 0. */
static int nb_run_argv(char *const argv[], const char *out_path) {
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        int nul = open("/dev/null", O_WRONLY);
        int out = out_path ? open(out_path, O_WRONLY | O_CREAT | O_TRUNC, 0644) : nul;
        if (nul < 0 || out < 0) _exit(127);
        dup2(out, 1);
        dup2(nul, 2);
        execv(argv[0], argv);
        _exit(127);
    }
    int status = 0;
    while (waitpid(pid, &status, 0) < 0) if (errno != EINTR) return -1;
    return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : -1;
}

/* Real, minimal URL join: absolute (has "://") passes through
 * unchanged; otherwise resolved against base's scheme+host (+ path
 * directory for a relative, non-rooted href). Real, deliberately
 * simplified - no ../ normalization (out of scope for a v1 proof). */
static void resolve_url(const char *base, const char *href, char *out, size_t outsz) {
    if (strstr(href, "://") || strncasecmp(href, "mailto:", 7) == 0 || strncasecmp(href, "tel:", 4) == 0) {
        snprintf(out, outsz, "%s", href);
        return;
    }
    const char *scheme_end = strstr(base, "://");
    if (href[0] == '/' && href[1] == '/' && scheme_end) {
        /* protocol-relative //upload.wikimedia.org/... */
        snprintf(out, outsz, "%.*s%s", (int)(scheme_end + 1 - base), base, href);
        return;
    }
    if (!scheme_end) { snprintf(out, outsz, "%s", href); return; }
    const char *host_start = scheme_end + 3;
    const char *path_start = strchr(host_start, '/');
    size_t host_len = path_start ? (size_t)(path_start - base) : strlen(base);
    if (href[0] == '/') {
        snprintf(out, outsz, "%.*s%s", (int)host_len, base, href);
        return;
    }
    /* relative to the current path's own directory */
    if (path_start) {
        const char *last_slash = strrchr(path_start, '/');
        size_t dir_len = last_slash ? (size_t)(last_slash - base + 1) : host_len;
        snprintf(out, outsz, "%.*s%s", (int)dir_len, base, href);
    } else {
        snprintf(out, outsz, "%.*s/%s", (int)host_len, base, href);
    }
}


/* Address-bar convenience (2026-09-20): free text that is clearly not a
 * URL becomes a YouTube search (the on-page searchbox needs Polymer's
 * custom-element upgrade to exist; the address bar is the immediate path).
 * Bare hostnames (no scheme, no slash, has a dot, no spaces) get https://
 * prepended. Real URLs and path/query strings pass through untouched. */
static int looks_like_bare_host(const char *t) {
    if (!t[0] || strstr(t, "://") || strchr(t, ' ') || strchr(t, '/'))
        return 0;
    if (t[0] == '?' || t[0] == '#') return 0;
    if (strncasecmp(t, "file:", 5) && strncasecmp(t, "mailto:", 7) &&
        strncasecmp(t, "tel:", 4) && strncasecmp(t, "data:", 5) &&
        strncasecmp(t, "blob:", 5) && strncasecmp(t, "javascript:", 11) &&
        strncasecmp(t, "yt:", 3) && strncasecmp(t, "watch?", 6) && strncasecmp(t, "about:", 6)) {
        if (t[0] != '.') return (strchr(t, '.') != NULL);
    }
    return 0;
}
static int is_searchish(const char *t) {
    if (!t[0]) return 0;
    if (strchr(t, ' ')) return 1;                          /* free text -> search */
    if (strstr(t, "://")) return 0;
    if (t[0] == '/' || t[0] == '?' || t[0] == '#') return 0;
    if (strncasecmp(t, "file:", 5) == 0 || strncasecmp(t, "mailto:", 7) == 0 ||
        strncasecmp(t, "tel:", 4) == 0 || strncasecmp(t, "data:", 5) == 0 ||
        strncasecmp(t, "blob:", 5) == 0 || strncasecmp(t, "javascript:", 11) == 0 ||
        strncasecmp(t, "yt:", 3) == 0 || strncasecmp(t, "about:", 6) == 0)
        return 0;
    if (strchr(t, '/') || strchr(t, '=') || strchr(t, '?')) return 0;  /* path/query -> navigate */
    if (strchr(t, '.')) return 0;                          /* bare hostname handled above */
    return 1;
}
static void urlenc_query(char *dst, size_t dstsz, const char *s) {
    size_t i = 0, o = 0;
    static const char hx[] = "0123456789ABCDEF";
    while (s[i] && o + 3 < dstsz - 1) {
        unsigned char c = (unsigned char)s[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || strchr("-_.~", (char)c))
            dst[o++] = (char)c;
        else if (c == ' ') dst[o++] = '+';
        else { dst[o++] = '%'; dst[o++] = hx[c >> 4]; dst[o++] = hx[c & 15]; }
        i++;
    }
    dst[o] = 0;
}
static void go_target_or_search(char *out, size_t outsz, const char *t) {
    /* ytsearch:<query> is our adapter pseudo-scheme, handled in do_fetch;
     * pass it through untouched instead of rewriting it to a YT results URL. */
    if (strncmp(t, "ytsearch:", 9) == 0) { snprintf(out, outsz, "%s", t); return; }
    if (looks_like_bare_host(t)) { snprintf(out, outsz, "https://%s", t); return; }
    if (!is_searchish(t)) { snprintf(out, outsz, "%s", t); return; }
    const char *base = g_current_url[0] ? g_current_url : "https://www.youtube.com/";
    char host[256];
    const char *se = strstr(base, "://");
    if (se) {
        const char *hs = se + 3;
        const char *pe = strchr(hs, '/');
        size_t hl = pe ? (size_t)(pe - hs) : strlen(hs);
        if (hl >= sizeof(host)) hl = sizeof(host) - 1;
        memcpy(host, hs, hl); host[hl] = 0;
    } else snprintf(host, sizeof(host), "www.youtube.com");
    char q[PATH_BUF];
    urlenc_query(q, sizeof(q), t);
    if (strstr(host, "youtube.com") || strstr(host, "youtu.be"))
        snprintf(out, outsz, "https://%s/results?search_query=%s", host, q);
    else
        snprintf(out, outsz, "https://www.youtube.com/results?search_query=%s", q);
}


static const char *skip_named_element(const char *p, const char *name) {
    size_t nlen = strlen(name);
    int depth = 0;
    const char *q = p;
    while (*q) {
        if (*q != '<') { q++; continue; }
        int closing = (q[1] == '/');
        const char *n = q + 1 + (closing ? 1 : 0);
        if (strncasecmp(n, name, nlen) == 0 && !isalnum((unsigned char)n[nlen]) && n[nlen] != '-') {
            const char *gt = strchr(q, '>');
            if (!gt) return q + 1;
            if (closing) {
                if (depth <= 1) return gt + 1;
                depth--;
                q = gt + 1;
                continue;
            }
            if (*(gt - 1) == '/') { q = gt + 1; continue; }
            depth++;
            q = gt + 1;
            continue;
        }
        q++;
    }
    return p + 1;
}

static int tag_is_chrome(const char *name, const char *tag, const char *tag_end) {
    if (!name[0] || !tag_end) return 0;
    if (strcasecmp(name, "nav") == 0 || strcasecmp(name, "footer") == 0 || strcasecmp(name, "aside") == 0)
        return 1;
    char buf[512];
    size_t n = (size_t)(tag_end - tag);
    if (n >= sizeof(buf)) n = sizeof(buf) - 1;
    memcpy(buf, tag, n);
    buf[n] = 0;
    for (char *c = buf; *c; c++) if (*c >= 'A' && *c <= 'Z') *c = (char)(*c - 'A' + 'a');
    if (strstr(buf, "role=\"navigation\"") || strstr(buf, "role='navigation'") ||
        strstr(buf, "role=\"banner\"") || strstr(buf, "role='banner'") ||
        strstr(buf, "role=\"search\"") || strstr(buf, "role='search'") ||
        strstr(buf, "role=\"complementary\"") || strstr(buf, "role='complementary'"))
        return 1;
    if (strstr(buf, "mw-navigation") || strstr(buf, "vector-header") ||
        strstr(buf, "vector-main-menu") || strstr(buf, "vector-sitenotice") ||
        strstr(buf, "mw-jump-link") || strstr(buf, "vector-page-toolbar") ||
        strstr(buf, "noprint") || strstr(buf, "mw-hidden-catlinks") ||
        strstr(buf, "id=\"mw-head\"") || strstr(buf, "id=\"mw-panel\"") ||
        strstr(buf, "id=\"siteNotice\"") || strstr(buf, "class=\"mw-editsection\""))
        return 1;
    if (strstr(buf, "hidden") && (strstr(buf, "aria-hidden=\"true\"") || strstr(buf, " hidden") || strstr(buf, "hidden=")))
        return 1;
    if (strcasecmp(name, "header") == 0 &&
        (strstr(buf, "vector") || strstr(buf, "mw-") || strstr(buf, "site-") || strstr(buf, "page-header")))
        return 1;
    return 0;
}

static const char *page_body_start(const char *html) {
    const char *marks[] = {
        "id=\"mw-content-text\"", "id='mw-content-text'",
        "id=\"bodyContent\"", "id='bodyContent'",
        "role=\"main\"", "role='main'",
        "<main", "<article",
        "id=\"content\"", "id='content'",
        "id=\"main-content\"", "id='main-content'",
        "id=\"main\"", "id='main'",
        NULL
    };
    int i;
    for (i = 0; marks[i]; i++) {
        const char *hit = strcasestr_local(html, marks[i]);
        if (!hit) continue;
        const char *lt = hit;
        while (lt > html && *lt != '<') lt--;
        if (*lt == '<') return lt;
        return hit;
    }
    return html;
}

/* Skin-asset dirs are site furniture, never article content: the header
 * logo, footer badges and skin icons live under them while article
 * images come from the upload/thumb CDN. Shared by the extractor IMG
 * branch (static path) and merge_render_rows (worker rows bypass the
 * extractor entirely). */
static int img_url_is_furniture(const char *u) {
    if (!u) return 0;
    return strstr(u, "/static/images/") != NULL ||
           strstr(u, "/w/resources/assets/") != NULL;
}
static int junk_visible_line(const char *s) {
    if (!s || !s[0]) return 1;
    if (strcasecmp(s, "Main menu") == 0) return 1;
    if (strcasecmp(s, "Navigation") == 0) return 1;
    if (strcasecmp(s, "Contribute") == 0) return 1;
    if (strcasecmp(s, "Tools") == 0) return 1;
    if (strcasecmp(s, "Personal tools") == 0) return 1;
    if (strcasecmp(s, "Appearance") == 0) return 1;
    if (strcasecmp(s, "hide") == 0) return 1;
    if (strcasecmp(s, "show") == 0) return 1;
    if (strcasestr_local(s, "move to sidebar")) return 1;
    if (strcasestr_local(s, "Jump to content")) return 1;
    if (strcasestr_local(s, "Jump to search")) return 1;
    if (strcasestr_local(s, "Toggle the table of contents")) return 1;
    if (strcasestr_local(s, "From Wikipedia, the free encyclopedia")) return 0;
    /* 2026-10-08: machine data is not prose. The worker's RENDER walk emits
     * script payloads and unparsed markup templates as ordinary TEXT rows,
     * so a real article showed a raw {"wt":...} blob and a {{Cite
     * web|url=...}} template in the middle of sentences.
     *
     * These are STRUCTURAL tests, not site strings - the same rule the
     * chrome filter above follows: look at the shape of the text, never at
     * which page it came from.
     *   - a JSON-ish object: braces AND a quoted key:value separator
     *   - a markup template: {{ ... }} carrying key=value pairs
     * Both are also required to be punctuation-dense, so a sentence that
     * merely mentions a brace is not eaten. */
    if (strchr(s, '{') && strchr(s, '}') && strstr(s, "\":\"")) return 1;
    /* {{ is markup, never prose. Matching on the OPEN alone (not
     * "{{...}}" balanced) matters: a template split across source lines
     * leaks as fragments, each carrying "{{" but no "}}", and the
     * balanced test let those through. */
    if (strstr(s, "{{")) return 1;
    return 0;
}

/* Extracts TITLE/TEXT/LINK rows straight into the already-open state
 * file (streaming, so PAGE_BUF_MAX bounds memory, not output size). */
/* attribute value reader for the extractor loop: value of key= within
 * [p, tag_end), unquoted or single/double quoted, entity-decoded. */
static int tag_attrval(const char *p, const char *tag_end, const char *key, char *out, size_t outsz) {
    if (outsz) out[0] = 0;
    if (!p || !tag_end || !key || !out || !outsz) return 0;
    size_t klen = strlen(key);
    const char *k = p;
    while (k && k < tag_end) {
        k = strcasestr_local(k, key);
        if (!k || k >= tag_end) return 0;
        const char *after = k + klen;
        if ((k > p && (isalnum((unsigned char)k[-1]) || k[-1] == '-' || k[-1] == '_')) ||
            (*after != '=' && !isspace((unsigned char)*after) && *after != '>' && *after != '/')) {
            k++;
            continue;
        }
        while (after < tag_end && isspace((unsigned char)*after)) after++;
        /* Bare attribute immediately before '>' (the common
         * `<option value="grn" selected>` spelling): `after` has walked
         * onto the '>' itself, and the old `after >= tag_end -> return 0`
         * reported the attribute as ABSENT. Every valueless boolean in
         * that position - selected, checked, required, disabled - was
         * silently dropped. Presence is the answer here; the value is
         * meaningless for a boolean. */
        if (after >= tag_end || *after == '>') return 1;
        if (*after != '=') return 1;
        const char *v = after + 1;
        while (v < tag_end && isspace((unsigned char)*v)) v++;
        char q = 0;
        if (v < tag_end && (*v == '"' || *v == '\'')) { q = *v; v++; }
        const char *vend = v;
        if (q) { while (vend < tag_end && *vend != q) vend++; }
        else { while (vend < tag_end && !isspace((unsigned char)*vend) && *vend != '>' && *vend != '/') vend++; }
        size_t n = (size_t)(vend - v);
        if (n >= outsz) n = outsz - 1;
        memcpy(out, v, n); out[n] = 0;
        html_decode_entities(out);
        return 1;
    }
    return 0;
}
/* colspan/rowspan integer from a <td>/<th> open tag (2026-10-11,
 * table spans). tag_attrval() above matches substrings, so an
 * attribute VALUE containing the word ("title='a colspan b'") would
 * false-match; this scans quote-aware instead and only accepts a real
 * key (whitespace before, '=' after). Returns the leading integer or
 * 1 when absent/junk - callers clamp to the grid, so junk degrades to
 * a plain cell, never to a wild span. */
static int tag_span_attr(const char *cp, const char *tag_end, const char *key) {
    size_t klen = strlen(key);
    const char *p = cp + 3; /* skip the <td/<th itself */
    int in_q = 0;
    char qc = 0;
    while (p < tag_end) {
        if (in_q) {
            if (*p == qc) in_q = 0;
            p++;
            continue;
        }
        if (*p == '"' || *p == '\'') { in_q = 1; qc = *p; p++; continue; }
        if (isspace((unsigned char)*p) && strncasecmp(p + 1, key, klen) == 0) {
            const char *after = p + 1 + klen;
            while (after < tag_end && isspace((unsigned char)*after)) after++;
            if (after >= tag_end || *after != '=') { p++; continue; }
            const char *v = after + 1;
            int n = 0, nd = 0;
            while (v < tag_end && isspace((unsigned char)*v)) v++;
            if (v < tag_end && (*v == '"' || *v == '\'')) v++;
            while (v < tag_end && *v >= '0' && *v <= '9') {
                n = n * 10 + (*v - '0');
                if (n > 1000000) break;
                v++; nd++;
            }
            if (nd == 0) { p++; continue; }
            return n;
        }
        p++;
    }
    return 1;
}
static void extract_and_publish(const char *html, const char *url, FILE *out) {
    fprintf(out, "URL|%s\n", url);

    const char *tstart = strcasestr_local(html, "<title");
    char title[512] = "";
    if (tstart) {
        const char *gt = strchr(tstart, '>');
        if (gt) {
            const char *tend = strcasestr_local(gt + 1, "</title>");
            if (tend) {
                size_t n = (size_t)(tend - (gt + 1));
                if (n >= sizeof(title)) n = sizeof(title) - 1;
                memcpy(title, gt + 1, n);
                title[n] = '\0';
                html_decode_entities(title);
                collapse_ws(title);
            }
        }
    }
    fprintf(out, "TITLE|%s\n", title);

    char line[2048];
    size_t linelen = 0;
    const char *p = page_body_start(html);
    int line_count = 0;
    /* Milestone 4 slice 1 (2026-10-07): single-form GET support. Current
     * form context while scanning; nested forms overwrite (HTML forbids
     * nesting). <select> subtrees are skipped here - worker SEL rows own
     * them (opencode-fix lane), no duplicate rows. */
    char form_action[PATH_BUF] = "";
    char form_method[16] = "";
    int in_form = 0;
    /* Hidden-container tracking (2026-12-13): fields inside
     * display:none / hidden / aria-hidden subtrees (captcha step on
     * accounts.google.com) must not become editable rows. Small tag
     * stack maintained at the tag-dispatch hook below. */
    char g_hid_stack[32][32];
    int g_hid_flag[32];
    int g_hid_sp = 0;
    int g_in_hidden = 0;
    /* Compound-class hidden rules from <style> blocks (2026-12-13):
     * e.g. ".lbFS4d.bG0xG{display:none}" hides accounts.google.com's
     * captcha container; its input must not become an editable row.
     * Only pure .class(.class)* selectors (comma lists allowed) with
     * display:none / visibility:hidden bodies are collected. */
    static char hid_sel[256][3][64];
    int hid_sel_n[256];
    int hid_sel_count = 0;
    {
        const char *sp = html;
        while ((sp = strcasestr_local(sp, "<style")) != NULL) {
            const char *sgt = strchr(sp, '>');
            if (!sgt) break;
            const char *send2 = strcasestr_local(sgt, "</style>");
            if (!send2) send2 = sgt + strlen(sgt);
            const char *r = sgt + 1;
            while (r < send2) {
                const char *brace = memchr(r, '{', (size_t)(send2 - r));
                if (!brace) break;
                const char *cb = memchr(brace, '}', (size_t)(send2 - brace));
                if (!cb) break;
                char nb2[512]; size_t nbi = 0;
                for (const char *q = brace + 1; q < cb && nbi + 1 < sizeof(nb2); q++) {
                    char ch = (char)tolower((unsigned char)*q);
                    if (ch != ' ' && ch != '\t' && ch != '\n' && ch != '\r') nb2[nbi++] = ch;
                }
                nb2[nbi] = 0;
                if (strstr(nb2, "display:none") || strstr(nb2, "visibility:hidden")) {
                    const char *seg = r;
                    for (;;) {
                        const char *comma = seg;
                        while (comma < brace && *comma != ',') comma++;
                        /* parse one pure .class(.class)* segment [seg,comma) */
                        char tmpc[3][64]; int tn = 0; int ok = 1;
                        const char *q = seg;
                        while (q < comma && (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r')) q++;
                        while (ok) {
                            if (q >= comma || *q != '.') { ok = 0; break; }
                            q++;
                            char *dst = tmpc[tn]; int dn = 0;
                            while (q < comma && (isalnum((unsigned char)*q) || *q == '-' || *q == '_')) {
                                if (dn + 1 < 64) dst[dn++] = *q;
                                q++;
                            }
                            dst[dn] = 0;
                            if (!dn) { ok = 0; break; }
                            tn++;
                            while (q < comma && (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r')) q++;
                            if (q >= comma) break;
                            if (*q != '.' || tn >= 3) { ok = 0; break; }
                        }
                        if (ok && tn > 0 && hid_sel_count < 256) {
                            hid_sel_n[hid_sel_count] = tn;
                            for (int ci = 0; ci < tn; ci++) snprintf(hid_sel[hid_sel_count][ci], 64, "%s", tmpc[ci]);
                            hid_sel_count++;
                        }
                        if (comma >= brace) break;
                        seg = comma + 1;
                    }
                }
                r = cb + 1;
            }
            sp = send2;
        }
    }

    /* List state (2026-10-08). A small explicit stack rather than
     * recursion, because the walker is a linear scan. `g_li_depth` counts
     * open <li>s (nesting depth of the item being built), `g_li_ordered`
     * whether the innermost list numbers its items, and `g_li_marker` the
     * ordinal text for that item. Ordinals restart per list, so the stack
     * keeps a counter per level. */
    int g_para_no = 0;   /* paragraph counter, emits PARA| markers */
    /* INLINE SPANS step 3b (2026-10-09): set by the inline-<a> split
     * below, consumed by the next FLUSH_LINE (any site, even an empty
     * one - otherwise it would leak into the next paragraph). A sentence
     * split mid-stream keeps its boundary spaces; block flushes never
     * set it and trim exactly as before. See FLUSH_LINE's own comment. */
    int g_keep_edge_ws = 0;
    int g_li_depth = 0;
    int g_li_ordered = 0;
    char g_li_marker[16] = "-";
    int g_list_stack[8][2];   /* [level][0]=ordered, [1]=ordinal so far */
    int g_list_sp = 0;

    #define TEXT_WRAP 88
    #define FLUSH_LINE() do { \
        int keep_edges = g_keep_edge_ws; g_keep_edge_ws = 0; \
        if (linelen > 0) { \
            line[linelen] = '\0'; \
            html_decode_entities(line); \
            /* INLINE SPANS step 3b: this flush closes a piece cut by an
             * inline <a> split, so its boundary spaces are CONTENT, not
             * source indent - HTML collapses them to exactly one space,
             * which is what the emit below restores. Block flushes arrive
             * with keep_edges == 0 and trim exactly as before. The
             * title-dup and junk checks run on the trimmed form, so no
             * chrome rule can leak on a trailing space. */ \
            int keep_lead = keep_edges && isspace((unsigned char)line[0]); \
            size_t keeplen = strlen(line); \
            int keep_trail = keep_edges && keeplen > 0 && isspace((unsigned char)line[keeplen-1]); \
            collapse_ws(line); \
            if (line[0] && title[0] && strcmp(line, title) == 0) { linelen = 0; } \
            else if (line[0] && junk_visible_line(line)) { linelen = 0; } \
            else if (line[0] && line_count < MAX_LINES) { \
                /* Milestone 1 (2026-10-05): one TEXT row per paragraph; scroll_row_span wraps. \
                 * Avoid the old fixed-88-col pre-split which ignored pane width. */ \
                /* Lists (2026-10-08): a list item is a LIST row, not a \
                 * paragraph. Without this a <ul> was indistinguishable from \
                 * running prose - no bullet, no ordinal, and a <li> that only \
                 * wraps a nested list leaked its own stray "Nested" row. */ \
                if (g_li_depth > 0) \
                    fprintf(out, "LIST|%d|%s|%s%s%s\n", g_li_depth, \
                            g_li_ordered ? g_li_marker : "-", keep_lead ? " " : "", line, keep_trail ? " " : ""); \
                else \
                    fprintf(out, "TEXT|%s%s%s\n", keep_lead ? " " : "", line, keep_trail ? " " : ""); \
                line_count++; \
                linelen = 0; \
            } else { linelen = 0; } \
        } \
    } while (0)

    while (*p) {
        if (*p == '<') {
            /* skip script/style/title/noscript bodies - title is TITLE| already */
            if (strncasecmp(p, "<script", 7) == 0 || strncasecmp(p, "<style", 6) == 0
                || strncasecmp(p, "<title", 6) == 0 || strncasecmp(p, "<noscript", 9) == 0) {
                const char *close = NULL;
                int adv = 0;
                if (strncasecmp(p, "<script", 7) == 0) { close = strcasestr_local(p, "</script>"); adv = 9; }
                else if (strncasecmp(p, "<style", 6) == 0) { close = strcasestr_local(p, "</style>"); adv = 8; }
                else if (strncasecmp(p, "<title", 6) == 0) { close = strcasestr_local(p, "</title>"); adv = 8; }
                else { close = strcasestr_local(p, "</noscript>"); adv = 11; }
                if (strncasecmp(p, "<style", 6) == 0) {
                    const char *sbody = strchr(p, '>');
                    const char *send = close ? close : p + strlen(p);
                    if (sbody && sbody < send) {
                        sbody++;
                        for (const char *u = sbody; u + 4 < send; u++) {
                            if (strncasecmp(u, "url(", 4) != 0) continue;
                            /* only background-image urls (avoid fonts etc) */
                            {
                                const char *back = u;
                                int found = 0;
                                for (int k = 0; k < 120 && back > sbody; k++, back--) {
                                    if (strncasecmp(back, "background", 10) == 0) { found = 1; break; }
                                    if (*back == ';' || *back == '{' || *back == '}') break;
                                }
                                if (!found) continue;
                            }
                            const char *v = u + 4;
                            while (v < send && (*v == ' ' || *v == '\t')) v++;
                            char qq = 0;
                            if (v < send && (*v == '"' || *v == '\'')) { qq = *v; v++; }
                            char burl[PATH_BUF] = ""; size_t bi = 0;
                            while (v < send && (qq ? *v != qq : (*v != ')' && *v != '"' && *v != '\'')) && bi + 1 < sizeof(burl)) burl[bi++] = *v++;
                            burl[bi] = 0;
                            if (!burl[0]) continue;
                            if (strncasecmp(burl, "javascript:", 11) == 0) continue;
                            if (strncasecmp(burl, "data:", 5) == 0 && strncasecmp(burl, "data:image/", 11) != 0) continue;
                            char resolved[PATH_BUF];
                            if (strncasecmp(burl, "data:", 5) == 0) snprintf(resolved, sizeof(resolved), "%s", burl);
                            else resolve_url(url, burl, resolved, sizeof(resolved));
                            if (!img_url_is_furniture(resolved))
                                fprintf(out, "MEDIA|I|%s|\n", resolved);
                        }
                    }
                }
                p = close ? close + adv : p + strlen(p);
                continue;
            }
            /* skip site chrome (nav/header/footer/aside + wiki vector chrome) */
            {
                const char *nameend = p + 1;
                if (*nameend == '/') nameend++;
                const char *ns = nameend;
                while (isalnum((unsigned char)*nameend) || *nameend == '-') nameend++;
                char tname[32] = "";
                size_t nl = (size_t)(nameend - ns);
                if (nl > 0 && nl < sizeof(tname)) { memcpy(tname, ns, nl); tname[nl] = 0; }
                const char *gt0 = strchr(p, '>');
                int hid_sp_save = g_hid_sp, hid_n_save = g_in_hidden;
                /* hidden-container stack maintenance (see g_hid_stack) */
                if (tname[0] && gt0) {
                    if (p[1] == '/') {
                        for (int hi = g_hid_sp - 1; hi >= 0; hi--) {
                            if (!strcasecmp(g_hid_stack[hi], tname)) {
                                for (int hj = g_hid_sp - 1; hj >= hi; hj--) if (g_hid_flag[hj]) g_in_hidden--;
                                g_hid_sp = hi;
                                break;
                            }
                        }
                    } else {
                        static const char *const nb_voids[] = {"area","base","br","col","embed","hr","img","input","link","meta","param","source","track","wbr",NULL};
                        int is_void = 0;
                        for (int vi = 0; nb_voids[vi]; vi++)
                            if (!strcasecmp(tname, nb_voids[vi])) { is_void = 1; break; }
                        int selfclose = (gt0 > p && gt0[-1] == '/');
                        if (!is_void && !selfclose && g_hid_sp < 32) {
                            char sty[512] = "";
                            int hid = 0;
                            tag_attrval(p, gt0, "style", sty, sizeof(sty));
                            if (sty[0]) {
                                for (char *q = sty; *q; q++) *q = (char)tolower((unsigned char)*q);
                                const char *d = strstr(sty, "display");
                                if (d) { d += 7; while (*d == ' ' || *d == '\t') d++; if (*d == ':') { d++; while (*d == ' ' || *d == '\t') d++; if (!strncmp(d, "none", 4)) hid = 1; } }
                            }
                            if (!hid) { char hv[8] = ""; if (tag_attrval(p, gt0, "hidden", hv, sizeof(hv))) hid = 1; }
                            if (!hid) { char av[16] = ""; if (tag_attrval(p, gt0, "aria-hidden", av, sizeof(av)) && !strcmp(av, "true")) hid = 1; }
                            if (!hid && hid_sel_count) {
                                char cls[512] = "";
                                if (tag_attrval(p, gt0, "class", cls, sizeof(cls)) && cls[0]) {
                                    for (int si = 0; si < hid_sel_count && !hid; si++) {
                                        int all = 1;
                                        for (int ci = 0; ci < hid_sel_n[si] && all; ci++) {
                                            int found = 0;
                                            const char *t = cls;
                                            while (*t && !found) {
                                                while (*t == ' ' || *t == '\t') t++;
                                                const char *te = t;
                                                while (*te && *te != ' ' && *te != '\t') te++;
                                                size_t tl = (size_t)(te - t), wl = strlen(hid_sel[si][ci]);
                                                if (tl == wl && !strncmp(t, hid_sel[si][ci], tl)) found = 1;
                                                t = te;
                                            }
                                            if (!found) all = 0;
                                        }
                                        if (all) hid = 1;
                                    }
                                }
                            }
                            snprintf(g_hid_stack[g_hid_sp], sizeof(g_hid_stack[0]), "%s", tname);
                            g_hid_flag[g_hid_sp] = hid;
                            g_hid_sp++;
                            if (hid) g_in_hidden++;
                        }
                    }
                }
                if (tname[0] && gt0 && tag_is_chrome(tname, p, gt0)) {
                    FLUSH_LINE();
                    p = skip_named_element(p, tname);
                    g_hid_sp = hid_sp_save; g_in_hidden = hid_n_save; /* subtree never entered */
                    continue;
                }
            }
            if (strncasecmp(p, "<form", 5) == 0 && !isalnum((unsigned char)p[5])) {
                FLUSH_LINE();
                const char *tag_end = strchr(p, '>');
                if (!tag_end) { p++; continue; }
                char act[PATH_BUF] = "", meth[16] = "";
                tag_attrval(p, tag_end, "action", act, sizeof(act));
                tag_attrval(p, tag_end, "method", meth, sizeof(meth));
                if (!act[0]) snprintf(act, sizeof(act), "%s", url);
                else { char r[PATH_BUF]; resolve_url(url, act, r, sizeof(r)); snprintf(act, sizeof(act), "%s", r); }
                for (char *c = meth; *c; c++) *c = (char)tolower((unsigned char)*c);
                snprintf(form_action, sizeof(form_action), "%s", act);
                snprintf(form_method, sizeof(form_method), "%s", meth[0] ? meth : "get");
                in_form = 1;
                p = tag_end + 1;
                continue;
            }
            if (strncasecmp(p, "</form", 6) == 0) {
                FLUSH_LINE();
                form_action[0] = 0; form_method[0] = 0; in_form = 0;
                const char *tag_end = strchr(p, '>');
                p = tag_end ? tag_end + 1 : p + 1;
                continue;
            }
            if (strncasecmp(p, "<select", 7) == 0 && !isalnum((unsigned char)p[7])) {
                /* <select> (2026-10-07): the worker SEL rows still own
                 * selects on JS pages (opencode-fix lane, they emit the
                 * live DOM value). But a plain static page had its whole
                 * select subtree skipped, so the control simply did not
                 * exist and the form submitted without it. Emit the
                 * options here as SELECT rows; the projector renders one
                 * clickable item per option and the choice lands in the
                 * same fields file the text inputs use, so submit needs
                 * no new concept. `selected` marks the page default. */
                FLUSH_LINE();
                const char *sel_end = strchr(p, '>');
                if (!sel_end) { p++; continue; }
                char sname[256] = "";
                tag_attrval(p, sel_end, "name", sname, sizeof(sname));
                strip_pipes(sname);
                const char *body = skip_named_element(p, "select");
                if (in_form && sname[0]) {
                    const char *op = sel_end + 1;
                    while (op < body) {
                        if (strncasecmp(op, "<option", 7) == 0 && !isalnum((unsigned char)op[7])) {
                            const char *oend = strchr(op, '>');
                            if (!oend) break;
                            char oval[1024] = "", olab[512] = "";
                            if (tag_attrval(op, oend, "value", oval, sizeof(oval)) == 0) oval[0] = 0;
                            char selchk[8] = "";
                            int selected = tag_attrval(op, oend, "selected", selchk, sizeof(selchk)) > 0;
                            /* Text runs from just after this <option...>
                             * to ITS OWN </option> - not to the end of the
                             * select. Stopping at `body` swallowed every
                             * following option into each label. */
                            const char *oclose = strcasestr_local(oend + 1, "</option>");
                            const char *otext_end = oclose ? oclose : body;
                            const char *otext = oend + 1;
                            size_t ow = 0;
                            while (otext < otext_end && ow < sizeof(olab) - 1) {
                                if (otext[0] == '<') {
                                    if (otext[1] == '/') break;          /* </option> */
                                    const char *g = strchr(otext, '>');  /* inline tag */
                                    if (!g) break;
                                    otext = g + 1;
                                    continue;
                                }
                                olab[ow++] = *otext++;
                            }
                            olab[ow] = 0;
                            html_decode_entities(olab);
                            collapse_ws(olab);
                            strip_pipes(olab);
                            /* An <option> with no value attribute submits
                             * its TEXT, per the HTML spec. */
                            if (!oval[0]) snprintf(oval, sizeof(oval), "%s", olab);
                            strip_pipes(oval);
                            if (oval[0] || olab[0]) {
                                fprintf(out, "SELECT|%s|%s|%s|%d\n", sname,
                                        oval[0] ? oval : olab, olab[0] ? olab : oval,
                                        selected ? 1 : 0);
                            }
                            op = oclose ? oclose + 9 : oend + 1;
                            continue;
                        }
                        op++;
                    }
                    fprintf(out, "SELECTEND|%s\n", sname);
                }
                p = body;
                continue;
            }
            if (strncasecmp(p, "<input", 6) == 0 && !isalnum((unsigned char)p[6])) {
                FLUSH_LINE();
                const char *tag_end = strchr(p, '>');
                if (!tag_end) { p++; continue; }
                char type[32] = "", name[256] = "", val[1024] = "", ph[256] = "";
                tag_attrval(p, tag_end, "type", type, sizeof(type));
                tag_attrval(p, tag_end, "name", name, sizeof(name));
                tag_attrval(p, tag_end, "value", val, sizeof(val));
                tag_attrval(p, tag_end, "placeholder", ph, sizeof(ph));
                if (!ph[0]) {
                    const char *al = strcasestr_local(p, "aria-label=");
                    if (al && al < tag_end) {
                        al += 11;
                        if (al < tag_end && (*al == '"' || *al == '\'')) al++;
                        const char *e2 = al;
                        while (e2 < tag_end && *e2 != '"' && *e2 != '\'') e2++;
                        size_t nl = (size_t)(e2 - al);
                        if (nl >= sizeof(ph)) nl = sizeof(ph) - 1;
                        memcpy(ph, al, nl); ph[nl] = 0;
                    }
                }
                for (char *c = type; *c; c++) *c = (char)tolower((unsigned char)*c);
                strip_pipes(name); strip_pipes(val); strip_pipes(ph);
                if (!type[0]) snprintf(type, sizeof(type), "%s", "text");
                /* Named fields emit even outside a <form> (2026-12-13):
                 * JS-driven pages (accounts.google.com sign-in) have no
                 * form element - without this the field never became an
                 * editable cli_io row and could not be typed into at
                 * all. aria-hidden trick fields (hiddenPassword) skip. */
                char ahv[16] = "";
                int ahid = tag_attrval(p, tag_end, "aria-hidden", ahv, sizeof(ahv)) && !strcmp(ahv, "true");
                if (!ahid && !g_in_hidden && (!strcmp(type, "text") || !strcmp(type, "search")
                                || !strcmp(type, "email") || !strcmp(type, "url")
                                || !strcmp(type, "number") || !strcmp(type, "tel")
                                || !strcmp(type, "password"))) {
                    /* text-ish editable controls: rendered as fields and
                     * validated at submit time (required flag in field 5).
                     * password values are never echoed back into rows that
                     * a projector might render, but they DO reach submit
                     * through fields.txt exactly like any other input. */
                    if (name[0]) {
                        char rq[8] = "";
                        int req = tag_attrval(p, tag_end, "required", rq, sizeof(rq));
                        fprintf(out, "INPUT|%s|%s|%s|%s|%d\n", name, type, val, ph, req ? 1 : 0);
                    }
                } else if (!ahid && !g_in_hidden && (!strcmp(type, "checkbox") || !strcmp(type, "radio"))) {
                    /* Toggle controls ride INPUT rows with the checked
                     * state folded in; the projector renders an item row,
                     * not an editable field. */
                    if (name[0]) {
                        char checked[8] = "";
                        int is_checked = tag_attrval(p, tag_end, "checked", checked, sizeof(checked));
                        fprintf(out, "INPUT|%s|%s|%s|%s\n", name, type,
                                is_checked ? "checked" : "", val[0] ? val : "on");
                    }
                } else if (!ahid && !g_in_hidden && !strcmp(type, "file")) {
                    /* <input type=file> (2026-10-08): the control itself is
                     * a FILE row, not an INPUT row. It has no text value to
                     * type - the path arrives from the house file-explorer
                     * picker (fe-pick.sh), which the row's action opens.
                     * accept/multiple are carried for the picker and for
                     * submit's multipart decision. */
                    if (name[0]) {
                        char acc[256] = "", mul[8] = "";
                        tag_attrval(p, tag_end, "accept", acc, sizeof(acc));
                        int multi = tag_attrval(p, tag_end, "multiple", mul, sizeof(mul)) > 0;
                        strip_pipes(acc);
                        fprintf(out, "FILE|%s|%s|%d\n", name, acc, multi ? 1 : 0);
                    }
                } else if (in_form && !strcmp(type, "hidden")) {
                    /* Hidden defaults ride page.state untouched to submit
                     * time (projector renders nothing for HIDDEN); the
                     * submit script merges them under interactively set
                     * values. This is what makes token-bearing forms work. */
                    if (name[0]) fprintf(out, "HIDDEN|%s|%s\n", name, val);
                } else if (in_form && (!strcmp(type, "submit") || !strcmp(type, "button") || !strcmp(type, "image"))) {
                    char lab[256];
                    snprintf(lab, sizeof(lab), "%s", val[0] ? val : "Submit");
                    fprintf(out, "BUTTON|%s|%s|%s\n", form_action, form_method, lab);
                }
                /* hidden/other types: v1 drops them (noted); checkbox/radio
                 * need checked-state rows (follow-up). */
                p = tag_end + 1;
                continue;
            }
            if (strncasecmp(p, "<button", 7) == 0 && !isalnum((unsigned char)p[7])) {
                FLUSH_LINE();
                const char *tag_end = strchr(p, '>');
                if (!tag_end) { p++; continue; }
                char type[32] = "";
                tag_attrval(p, tag_end, "type", type, sizeof(type));
                for (char *c = type; *c; c++) *c = (char)tolower((unsigned char)*c);
                const char *bend = strcasestr_local(tag_end + 1, "</button>");
                char lab[256] = "";
                if (bend && bend > tag_end + 1) {
                    const char *tp = tag_end + 1;
                    size_t tw = 0;
                    while (tp < bend && tw < sizeof(lab) - 1) {
                        if (*tp == '<') { const char *g = strchr(tp, '>'); tp = g ? g + 1 : tp + 1; continue; }
                        lab[tw++] = *tp++;
                    }
                    lab[tw] = 0;
                    html_decode_entities(lab);
                    collapse_ws(lab);
                }
                if (in_form && strcmp(type, "button") != 0) {
                    strip_pipes(lab);
                    fprintf(out, "BUTTON|%s|%s|%s\n", form_action, form_method, lab[0] ? lab : "Submit");
                } else if (lab[0]) {
                    /* out-of-form button label reads as plain text */
                    size_t L = strlen(lab);
                    if (linelen + L + 1 < sizeof(line)) {
                        if (linelen > 0) line[linelen++] = ' ';
                        memcpy(line + linelen, lab, L + 1);
                        linelen += L;
                    }
                }
                p = bend ? bend + 9 : tag_end + 1;
                continue;
            }
            /* <details> (2026-10-08): a collapsed <details> used to render its
             * hidden body as ordinary visible text. That is not a styling
             * difference, it is a fidelity lie - the page does not show
             * that content until the user opens it, and we were showing it
             * anyway with no sign that it was hidden. Emit the <summary> as
             * a row and SKIP the body, unless the author wrote `open`, in
             * which case the content really is visible on the page. */
            if (strncasecmp(p, "<details", 8) == 0 && !isalnum((unsigned char)p[8])) {
                FLUSH_LINE();
                const char *dopen = strchr(p, '>');
                const char *dend = skip_named_element(p, "details");
                int is_open = 0;
                if (dopen) {
                    char ok[8] = "";
                    is_open = tag_attrval(p, dopen, "open", ok, sizeof(ok)) > 0;
                }
                if (is_open) { p = dopen + 1; continue; }  /* content is visible: keep walking */
                /* <summary> is the always-visible label */
                if (dopen) {
                    const char *so = strcasestr_local(dopen + 1, "<summary");
                    const char *se = so ? strcasestr_local(so, "</summary>") : NULL;
                    if (so && se) {
                        const char *sg = strchr(so, '>');
                        if (sg && sg < se) {
                            char lab[512]; size_t lo = 0;
                            for (const char *r = sg + 1; r < se && lo + 1 < sizeof(lab); ) {
                                if (*r == '<') { const char *g = strchr(r, '>'); if (!g) break; r = g + 1; continue; }
                                lab[lo++] = *r++;
                            }
                            lab[lo] = 0;
                            html_decode_entities(lab); collapse_ws(lab); strip_pipes(lab);
                            if (lab[0] && line_count < MAX_LINES) {
                                fprintf(out, "SUMMARY|%s\n", lab); line_count++;
                            }
                        }
                    }
                }
                p = dend;
                continue;
            }
            /* <dl> (2026-10-08): definition lists welded into prose the way
             * tables did - "TermDefinition text". Emit DROW|term|definition
             * per dt/dd pair so the pairing survives. */
            if (strncasecmp(p, "<dl", 3) == 0 && !isalnum((unsigned char)p[3])) {
                FLUSH_LINE();
                const char *dl_end = skip_named_element(p, "dl");
                char term[512] = "";
                const char *q = p;
                while (q < dl_end && line_count < MAX_LINES) {
                    int is_dt = (strncasecmp(q, "<dt", 3) == 0 && !isalnum((unsigned char)q[3]));
                    int is_dd = (strncasecmp(q, "<dd", 3) == 0 && !isalnum((unsigned char)q[3]));
                    if (!is_dt && !is_dd) { q++; continue; }
                    const char *qopen = strchr(q, '>');
                    const char *tagend = is_dt ? "</dt>" : "</dd>";
                    const char *qclose = qopen ? strcasestr_local(qopen + 1, tagend) : NULL;
                    const char *cell_end = qclose ? qclose : dl_end;
                    if (!qopen) break;
                    char txt[512]; size_t to = 0;
                    for (const char *r = qopen + 1; r < cell_end && to + 1 < sizeof(txt); ) {
                        if (*r == '<') { const char *g = strchr(r, '>'); if (!g) break; r = g + 1; continue; }
                        txt[to++] = *r++;
                    }
                    txt[to] = 0;
                    html_decode_entities(txt); collapse_ws(txt); strip_pipes(txt);
                    if (is_dt) { snprintf(term, sizeof(term), "%s", txt); }
                    else if (txt[0] || term[0]) {
                        fprintf(out, "DROW|%s|%s\n", term, txt);
                        line_count++;
                        term[0] = 0;
                    }
                    q = cell_end + (qclose ? strlen(tagend) : 0);
                    if (!qclose) break;
                }
                /* a <dt> with no following <dd> is malformed but real; drop it
                 * and the term's text vanishes from the page entirely */
                if (term[0] && line_count < MAX_LINES) {
                    fprintf(out, "DROW|%s|\n", term);
                    line_count++;
                }
                p = dl_end;
                continue;
            }
            /* Lists (2026-10-08): <ul>/<ol> open a level, <li> opens an item.
             * FLUSH_LINE turns the item's accumulated text into a LIST row,
             * so the marker and the nesting depth come for free. The stack
             * is bounded at 8 levels and overflow just stops nesting - a
             * page cannot make us loop or overflow. */
            if (strncasecmp(p, "<ul", 3) == 0 && !isalnum((unsigned char)p[3])) {
                FLUSH_LINE();
                if (g_list_sp < 8) { g_list_stack[g_list_sp][0] = 0; g_list_stack[g_list_sp][1] = 0; g_list_sp++; }
                p = strchr(p, '>'); if (!p) break; p++;
                continue;
            }
            if (strncasecmp(p, "<ol", 3) == 0 && !isalnum((unsigned char)p[3])) {
                FLUSH_LINE();
                if (g_list_sp < 8) { g_list_stack[g_list_sp][0] = 1; g_list_stack[g_list_sp][1] = 0; g_list_sp++; }
                p = strchr(p, '>'); if (!p) break; p++;
                continue;
            }
            if (strncasecmp(p, "<li", 3) == 0 && !isalnum((unsigned char)p[3])) {
                FLUSH_LINE();
                g_li_depth++;
                if (g_list_sp > 0) {
                    int lvl = g_list_sp - 1;
                    g_list_stack[lvl][1]++;
                    g_li_ordered = g_list_stack[lvl][0];
                    if (g_li_ordered) snprintf(g_li_marker, sizeof(g_li_marker), "%d.", g_list_stack[lvl][1]);
                    else snprintf(g_li_marker, sizeof(g_li_marker), "-");
                } else {
                    g_li_ordered = 0;
                    snprintf(g_li_marker, sizeof(g_li_marker), "-");
                }
                p = strchr(p, '>'); if (!p) break; p++;
                continue;
            }
            if (strncasecmp(p, "</li", 4) == 0 && (p[4] == '>' || isspace((unsigned char)p[4]))) {
                FLUSH_LINE();
                if (g_li_depth > 0) g_li_depth--;
                p = strchr(p, '>'); if (!p) break; p++;
                continue;
            }
            if (strncasecmp(p, "</ul", 4) == 0 && (p[4] == '>' || isspace((unsigned char)p[4]))) {
                FLUSH_LINE();
                if (g_list_sp > 0) g_list_sp--;
                p = strchr(p, '>'); if (!p) break; p++;
                continue;
            }
            if (strncasecmp(p, "</ol", 4) == 0 && (p[4] == '>' || isspace((unsigned char)p[4]))) {
                FLUSH_LINE();
                if (g_list_sp > 0) g_list_sp--;
                p = strchr(p, '>'); if (!p) break; p++;
                continue;
            }
            /* <table> (2026-10-08): tables used to arrive as one run-on TEXT row per
             * table row with the cells welded together - "PlanPrice",
             * "Free0" - which is unreadable and destroys the one thing a
             * table is for, the correspondence between a cell and its
             * column. Emit one TROW row per <tr>, cells pipe-delimited, and
             * a leading 1 when the row is a header row (<th> anywhere in
             * it). The projector draws a row at a time; a real grid needs
             * renderer column layout, which is a separate slice.
             *
             * TABLE SPANS (2026-10-11): colspan expands in place (text in
             * the first slot, empties after); rowspan repeats its text
             * into the rows below, so every emitted row is already grid-
             * aligned and the projector/renderer need no cross-row state.
             * Genuinely ragged rows (missing cells, no spans) still emit
             * short and grid per-row downstream - honest, not faked. */
            if (strncasecmp(p, "<table", 6) == 0 && !isalnum((unsigned char)p[6])) {
                FLUSH_LINE();
                const char *tbody_end = skip_named_element(p, "table");
                if (line_count < MAX_LINES) {
                    const char *rp = p;
                    /* rowspan state, reset per table: rows remaining
                     * (excluding the current row) and fill text per
                     * column. Same 64-column sizing as the row cells. */
                    int rspan_left[64] = {0};
                    char rspan_text[64][256];
                    /* <caption> is real content and used to vanish with the
                     * rest of the table region - emit it as a TEXT row so
                     * the table keeps its title. */
                    /* Search for the caption INSIDE this table only. An unbounded
                     * strcasestr would run past </table> into the next
                     * table's caption and, because I was moving the row
                     * cursor onto it, silently swallowed every row of the
                     * table being processed. Own pointer, own bound. */
                    const char *cap = NULL;
                    {
                        const char *scan = p;
                        while (scan < tbody_end) {
                            const char *f = strcasestr_local(scan, "<caption");
                            if (!f || f >= tbody_end) break;
                            if (!isalnum((unsigned char)f[8])) { cap = f; break; }
                            scan = f + 8;
                        }
                    }
                    if (cap) {
                        const char *copen = strchr(cap, '>');
                        const char *cclose = copen ? strcasestr_local(copen + 1, "</caption>") : NULL;
                        if (copen && cclose) {
                            char capt[512];
                            size_t co = 0;
                            for (const char *r = copen + 1; r < cclose && co + 1 < sizeof(capt); ) {
                                if (*r == '<') { const char *g = strchr(r, '>'); if (!g) break; r = g + 1; continue; }
                                capt[co++] = *r++;
                            }
                            capt[co] = 0;
                            html_decode_entities(capt);
                            collapse_ws(capt);
                            strip_pipes(capt);
                            if (capt[0]) { fprintf(out, "TEXT|%s\n", capt); line_count++; }
                        }
                    }
                    while (rp < tbody_end) {
                        if (strncasecmp(rp, "<tr", 3) == 0 && !isalnum((unsigned char)rp[3])) {
                            const char *tr_end = rp;
                            /* find this row's own </tr> (rows cannot nest) */
                            { const char *c = strcasestr_local(rp, "</tr>");
                              tr_end = c ? c + 5 : tbody_end; }
                            int header = 0;
                            char cells[64][256];
                            int col = 0;
                            const char *cp = rp;
                            /* pending rowspan fills first, in column
                             * order (a rowspan owns its column in every
                             * row it spans, including otherwise-empty
                             * <tr></tr> rows). */
                            while (col < 64 && rspan_left[col] > 0) {
                                snprintf(cells[col], sizeof(cells[0]), "%s", rspan_text[col]);
                                rspan_left[col]--;
                                col++;
                            }
                            while (cp < tr_end && col < 64) {
                                int is_th = (strncasecmp(cp, "<th", 3) == 0 && !isalnum((unsigned char)cp[3]));
                                int is_td = (strncasecmp(cp, "<td", 3) == 0 && !isalnum((unsigned char)cp[3]));
                                if (!is_th && !is_td) { cp++; continue; }
                                /* filled columns belong to an earlier
                                 * rowspan - consume, never overwrite. */
                                while (col < 64 && rspan_left[col] > 0) {
                                    snprintf(cells[col], sizeof(cells[0]), "%s", rspan_text[col]);
                                    rspan_left[col]--;
                                    col++;
                                }
                                if (col >= 64) break;
                                const char *cell_end = cp;
                                { const char *closer = is_th ? "</th" : "</td";
                                  const char *c = strcasestr_local(cp, closer);
                                  if (c) { const char *g = strchr(c, '>'); cell_end = g ? g + 1 : c; } }
                                char txt[256];
                                size_t to = 0;
                                for (const char *r = cp; r < cell_end && to + 1 < sizeof(txt); ) {
                                    if (*r == '<') { const char *g = strchr(r, '>'); if (!g) break; r = g + 1; continue; }
                                    txt[to++] = *r++;
                                }
                                txt[to] = 0;
                                html_decode_entities(txt);
                                collapse_ws(txt);
                                strip_pipes(txt);
                                if (is_th) header = 1;
                                /* TABLE SPANS (2026-10-11): colspan pads
                                 * with empties (text stays in the first
                                 * slot - repeating it would read twice
                                 * in the label and in copies); rowspan
                                 * registers its text for the rows below
                                 * (each row keeps its context, like the
                                 * merged cell reads). Expansion stops
                                 * before pending columns and at 64. */
                                {
                                    const char *te = cp;
                                    int cs, rs, k, w;
                                    while (te < tr_end && *te != '>') te++;
                                    cs = tag_span_attr(cp, te, "colspan");
                                    rs = tag_span_attr(cp, te, "rowspan");
                                    if (cs < 1) cs = 1;
                                    if (rs < 1) rs = 1;
                                    if (rs > 64) rs = 64;
                                    w = 1;
                                    while (w < cs && col + w < 64 && rspan_left[col + w] == 0) w++;
                                    snprintf(cells[col], sizeof(cells[0]), "%s", txt);
                                    for (k = 1; k < w; k++) cells[col + k][0] = '\0';
                                    if (rs > 1) {
                                        for (k = 0; k < w; k++) {
                                            snprintf(rspan_text[col + k], sizeof(rspan_text[0]),
                                                     "%s", k == 0 ? txt : "");
                                            rspan_left[col + k] = rs - 1;
                                        }
                                    }
                                    col += w;
                                }
                                cp = cell_end;
                            }
                            /* trailing rowspan fills: a row shorter than
                             * the pending width still carries them. */
                            while (col < 64 && rspan_left[col] > 0) {
                                snprintf(cells[col], sizeof(cells[0]), "%s", rspan_text[col]);
                                rspan_left[col]--;
                                col++;
                            }
                            if (col > 0) {
                                int ncells = col;
                                fprintf(out, "TROW|%d", header);
                                for (int ci = 0; ci < ncells; ci++) fprintf(out, "|%s", cells[ci]);
                                fprintf(out, "\n");
                                line_count++;
                            }
                            rp = tr_end;
                            continue;
                        }
                        rp++;
                    }
                }
                p = tbody_end;
                continue;
            }
            /* <pre> / <code> as a block (2026-10-07): preformatted text is
             * the one place where whitespace IS content. collapse_ws()
             * turned every code sample on the web into one run-on line, so
             * indentation and line structure were simply gone. Emit one
             * CODE|<line> row per source line instead - leading spaces kept
             * (capped), pipes escaped to 0x7f like textarea values. */
            if (strncasecmp(p, "<pre", 4) == 0 && !isalnum((unsigned char)p[4])) {
                FLUSH_LINE();
                const char *tag_end = strchr(p, '>');
                if (!tag_end) { p++; continue; }
                const char *pend = strcasestr_local(tag_end + 1, "</pre>");
                const char *body_end = pend ? pend : tag_end + 1 + strlen(tag_end + 1);
                const char *cp = tag_end + 1;
                char codebuf[4096];
                while (cp < body_end && line_count < MAX_LINES) {
                    const char *nl = memchr(cp, '\n', (size_t)(body_end - cp));
                    const char *le = nl ? nl : body_end;
                    size_t n = (size_t)(le - cp);
                    if (n >= sizeof(codebuf)) n = sizeof(codebuf) - 1;
                    memcpy(codebuf, cp, n); codebuf[n] = 0;
                    /* Inline markup inside a code block (<code>, <span>,
                     * <a>) is presentation, not content: drop the tags so
                     * the row reads as the source does. */
                    { char *w2 = codebuf; const char *r2 = codebuf;
                      while (*r2) {
                          if (*r2 == '<') { const char *g = strchr(r2, '>'); if (!g) break; r2 = g + 1; continue; }
                          *w2++ = *r2++;
                      }
                      *w2 = 0; }
                    size_t L = strlen(codebuf);
                    while (L > 0 && (codebuf[L-1] == '\r' || codebuf[L-1] == ' ')) codebuf[--L] = 0;
                    html_decode_entities(codebuf);
                    for (char *c2 = codebuf; *c2; c2++)
                        if (*c2 == '|') *c2 = 0x7f;
                    if (codebuf[0]) { fprintf(out, "CODE|%s\n", codebuf); line_count++; }
                    if (!nl) break;
                    cp = nl + 1;
                }
                p = pend ? pend + 5 : body_end;
                continue;
            }
            if (strncasecmp(p, "<textarea", 9) == 0 && !isalnum((unsigned char)p[9])) {
                FLUSH_LINE();
                const char *tag_end = strchr(p, '>');
                if (!tag_end) { p++; continue; }
                char name[256] = "";
                tag_attrval(p, tag_end, "name", name, sizeof(name));
                strip_pipes(name);
                const char *tend = strcasestr_local(tag_end + 1, "</textarea>");
                char val[1024] = "";
                if (tend && tend > tag_end + 1) {
                    size_t n = (size_t)(tend - (tag_end + 1));
                    if (n >= sizeof(val)) n = sizeof(val) - 1;
                    memcpy(val, tag_end + 1, n); val[n] = 0;
                    html_decode_entities(val);
                    collapse_ws(val);
                    strip_pipes(val);
                }
                /* Newlines are collapsed to spaces (row wire format is
                 * one line per row) and \r / \t / | are escaped so a
                 * pasted multi-line value can never forge a row boundary
                 * or split the fields file at submit time. */
                for (char *c = val; *c; c++) {
                    if (*c == '\r' || *c == '\n' || *c == '\t') *c = ' ';
                    if (*c == '|') *c = 0x7f;
                }
                if (!g_in_hidden && name[0]) {
                    char rq[8] = "";
                    int req = tag_attrval(p, tag_end, "required", rq, sizeof(rq));
                    char pht[256] = "";
                    tag_attrval(p, tag_end, "placeholder", pht, sizeof(pht));
                    strip_pipes(pht);
                    fprintf(out, "INPUT|%s|textarea|%s|%s|%d\n", name, val, pht, req ? 1 : 0);
                }
                p = tend ? tend + 11 : tag_end + 1;
                continue;
            }
            /* inline CSS background-image:url(...) on any element */
            {
                const char *tag_end_bg = strchr(p, '>');
                if (tag_end_bg) {
                    const char *skv = strcasestr_local(p, "style=");
                    if (skv && skv < tag_end_bg) {
                        const char *sv = skv + 6; char sq = 0;
                        if (*sv == '"' || *sv == '\'') { sq = *sv; sv++; }
                        const char *send = sv;
                        if (sq) { while (*send && *send != sq && *send != '>') send++; }
                        else { while (*send && !isspace((unsigned char)*send) && *send != '>') send++; }
                        char stxt[1024] = ""; size_t sn = (size_t)(send - sv); if (sn >= sizeof(stxt)) sn = sizeof(stxt)-1;
                        memcpy(stxt, sv, sn); stxt[sn] = 0;
                        html_decode_entities(stxt);
                        char *u = strcasestr_local(stxt, "background");
                        if (u) u = strcasestr_local(u, "url(");
                        if (u) {
                            u += 4;
                            while (*u == ' ' || *u == '\t') u++;
                            char qq2 = 0;
                            if (*u == '"' || *u == '\'') { qq2 = *u; u++; }
                            char burl[PATH_BUF] = ""; size_t bi = 0;
                            while (*u && (qq2 ? *u != qq2 : (*u != ')' && *u != '"' && *u != '\'')) && bi + 1 < sizeof(burl)) burl[bi++] = *u++;
                            burl[bi] = 0;
                            if (burl[0] && strncasecmp(burl, "javascript:", 11) != 0 &&
                                (strncasecmp(burl, "data:", 5) != 0 || strncasecmp(burl, "data:image/", 11) == 0)) {
                                char resolved[PATH_BUF];
                                if (strncasecmp(burl, "data:", 5) == 0) snprintf(resolved, sizeof(resolved), "%s", burl);
                                else resolve_url(url, burl, resolved, sizeof(resolved));
                                if (!img_url_is_furniture(resolved))
                                    fprintf(out, "MEDIA|I|%s|\n", resolved);
                            }
                        }
                    }
                }
            }
            if (strncasecmp(p, "<img", 4) == 0) {
                FLUSH_LINE();
                const char *tag_end = strchr(p, '>');
                if (!tag_end) { p++; continue; }
                char src[PATH_BUF] = "";
                char alt[256] = "";
                const char *href_kv = strcasestr_local(p, "src=");
                if (href_kv && href_kv < tag_end) {
                    const char *v = href_kv + 4;
                    char q = 0;
                    if (*v == '"' || *v == '\'') { q = *v; v++; }
                    const char *vend = v;
                    if (q) { while (*vend && *vend != q) vend++; }
                    else { while (*vend && !isspace((unsigned char)*vend) && *vend != '>') vend++; }
                    size_t n = (size_t)(vend - v);
                    if (n >= sizeof(src)) n = sizeof(src) - 1;
                    memcpy(src, v, n); src[n] = 0;
                    html_decode_entities(src);
                }
                const char *alt_kv = strcasestr_local(p, "alt=");
                if (alt_kv && alt_kv < tag_end) {
                    const char *v = alt_kv + 4;
                    char q = 0;
                    if (*v == '"' || *v == '\'') { q = *v; v++; }
                    const char *vend = v;
                    if (q) { while (*vend && *vend != q) vend++; }
                    else { while (*vend && !isspace((unsigned char)*vend) && *vend != '>') vend++; }
                    size_t n = (size_t)(vend - v);
                    if (n >= sizeof(alt)) n = sizeof(alt) - 1;
                    memcpy(alt, v, n); alt[n] = 0;
                    html_decode_entities(alt); collapse_ws(alt);
                }
                if (!src[0]) {
                    /* lazy/srcset fallbacks */
                    const char *attrs[] = {"data-src=", "data-lazy-src=", "data-original=", "srcset=", "data-srcset=", NULL};
                    for (int ai = 0; attrs[ai] && !src[0]; ai++) {
                        const char *kv = strcasestr_local(p, attrs[ai]);
                        if (!kv || kv >= tag_end) continue;
                        const char *v = kv + strlen(attrs[ai]);
                        char q = 0; if (*v == '"' || *v == '\'') { q = *v; v++; }
                        const char *vend = v;
                        if (q) { while (*vend && *vend != q) vend++; }
                        else { while (*vend && !isspace((unsigned char)*vend) && *vend != '>') vend++; }
                        char raw[PATH_BUF] = "";
                        size_t n = (size_t)(vend - v); if (n >= sizeof(raw)) n = sizeof(raw) - 1;
                        memcpy(raw, v, n); raw[n] = 0;
                        html_decode_entities(raw);
                        char *pick = raw;
                        if (strstr(attrs[ai], "srcset")) {
                            /* pick last candidate URL */
                            char *last = raw;
                            for (char *c = raw; *c; c++) if (*c == ',') last = c + 1;
                            while (*last == ' ' || *last == '\t') last++;
                            pick = last;
                            char *sp = pick; while (*sp && *sp != ' ' && *sp != '\t') sp++; *sp = 0;
                        }
                        while (*pick == ' ' || *pick == '\t') pick++;
                        if (*pick) snprintf(src, sizeof(src), "%s", pick);
                    }
                }
                if (src[0] && strncasecmp(src, "javascript:", 11) != 0 &&
                    (strncasecmp(src, "data:", 5) != 0 || strncasecmp(src, "data:image/", 11) == 0)) {
                    char resolved[PATH_BUF];
                    if (strncasecmp(src, "data:", 5) == 0)
                        snprintf(resolved, sizeof(resolved), "%s", src);
                    else
                        resolve_url(url, src, resolved, sizeof(resolved));
                    /* Milestone 2 (2026-10-07): see img_url_is_furniture. */
                    if (!img_url_is_furniture(resolved))
                        fprintf(out, "MEDIA|I|%s|%s\n", resolved, alt);
                }
                p = tag_end + 1;
                continue;
            }
            if (strncasecmp(p, "<video", 6) == 0) {
                FLUSH_LINE();
                const char *tag_end = strchr(p, '>');
                if (!tag_end) { p++; continue; }
                char src[PATH_BUF] = "";
                char poster[PATH_BUF] = "";
                const char *href_kv = strcasestr_local(p, "src=");
                if (href_kv && href_kv < tag_end) {
                    const char *v = href_kv + 4;
                    char q = 0;
                    if (*v == '"' || *v == '\'') { q = *v; v++; }
                    const char *vend = v;
                    if (q) { while (*vend && *vend != q) vend++; }
                    else { while (*vend && !isspace((unsigned char)*vend) && *vend != '>') vend++; }
                    size_t n = (size_t)(vend - v);
                    if (n >= sizeof(src)) n = sizeof(src) - 1;
                    memcpy(src, v, n); src[n] = 0;
                    html_decode_entities(src);
                }
                const char *po = NULL;
                for (const char *a = p; a + 7 < tag_end; a++) {
                    if (strncasecmp(a, "poster=", 7) == 0 && (a == p || isspace((unsigned char)a[-1]) || a[-1]=='"' || a[-1]=='\'')) { po = a; break; }
                    if (strncasecmp(a, "data-poster=", 12) == 0) { po = a + 5; break; }
                }
                if (po && po < tag_end) {
                    const char *v = po + 7;
                    char q = 0;
                    if (*v == '"' || *v == '\'') { q = *v; v++; }
                    const char *vend = v;
                    if (q) { while (*vend && *vend != q) vend++; }
                    else { while (*vend && !isspace((unsigned char)*vend) && *vend != '>') vend++; }
                    size_t n = (size_t)(vend - v);
                    if (n >= sizeof(poster)) n = sizeof(poster) - 1;
                    memcpy(poster, v, n); poster[n] = 0;
                    html_decode_entities(poster);
                }
                const char *vendv = strcasestr_local(p, "</video>");
                const char *scan = tag_end + 1;
                const char *scan_end = vendv ? vendv : scan + 800;
                if (!src[0]) {
                    const char *src_tag = strcasestr_local(scan, "<source");
                    if (src_tag && src_tag < scan_end) {
                        const char *se = strchr(src_tag, '>');
                        const char *sv = NULL;
                        if (se) {
                            for (const char *a = src_tag; a + 4 < se; a++) {
                                if (strncasecmp(a, "src=", 4) == 0 && (a == src_tag || isspace((unsigned char)a[-1]) || a[-1] == '"' || a[-1] == '\'' || a[-1] == '<')) { sv = a; break; }
                                if (strncasecmp(a, "data-src=", 9) == 0) { sv = a + 5; break; } /* points to src= within data-src= */
                            }
                        }
                        if (sv && se && sv < se) {
                            const char *v = sv + 4;
                            char q = 0;
                            if (*v == '"' || *v == '\'') { q = *v; v++; }
                            const char *ve = v;
                            if (q) { while (*ve && *ve != q) ve++; }
                            else { while (*ve && !isspace((unsigned char)*ve) && *ve != '>') ve++; }
                            size_t n = (size_t)(ve - v);
                            if (n >= sizeof(src)) n = sizeof(src) - 1;
                            memcpy(src, v, n); src[n] = 0;
                            html_decode_entities(src);
                        }
                    }
                }
                if (src[0] || poster[0]) {
                    char rsrc[PATH_BUF] = "", rpost[PATH_BUF] = "";
                    if (src[0]) resolve_url(url, src, rsrc, sizeof(rsrc));
                    if (poster[0]) resolve_url(url, poster, rpost, sizeof(rpost));
                    fprintf(out, "MEDIA|V|%s|%s\n", rsrc[0] ? rsrc : rpost, rpost);
                }
                p = vendv ? vendv + 8 : tag_end + 1;
                continue;
            }
            if (strncasecmp(p, "<a ", 3) == 0 || strncasecmp(p, "<a\t", 3) == 0 || strncasecmp(p, "<a>", 3) == 0) {
                const char *href_kv = strcasestr_local(p, "href=");
                const char *tag_end = strchr(p, '>');
                char href[PATH_BUF] = "";
                if (href_kv && tag_end && href_kv < tag_end) {
                    const char *v = href_kv + 5;
                    char q = 0;
                    if (*v == '"' || *v == '\'') { q = *v; v++; }
                    const char *vend = q ? strchr(v, q) : v;
                    if (!q) { while (*vend && !isspace((unsigned char)*vend) && *vend != '>') vend++; }
                    if (vend) {
                        size_t n = (size_t)(vend - v);
                        if (n >= sizeof(href)) n = sizeof(href) - 1;
                        memcpy(href, v, n);
                        href[n] = '\0';
                    }
                }
                const char *aend = strcasestr_local(p, "</a>");
                char text[512] = "";
                if (tag_end && aend && aend > tag_end) {
                    const char *tp = tag_end + 1;
                    size_t tw = 0;
                    while (tp < aend && tw < sizeof(text) - 1) {
                        /* Separate text across inner tag boundaries with
                         * a space (TOC "1"+"History" reads "1History"
                         * otherwise); collapse_ws normalizes the runs. */
                        if (*tp == '<') { const char *g = strchr(tp, '>'); tp = g ? g + 1 : tp + 1; if (tw > 0 && text[tw-1] != ' ') text[tw++] = ' '; continue; }
                        text[tw++] = *tp++;
                    }
                    text[tw] = '\0';
                    html_decode_entities(text);
                    collapse_ws(text);
                }
                /* Milestone 2 (2026-10-07): split navigable links out of the
                 * paragraph instead of folding them invisibly (folding
                 * swallowed the href, so no content link was clickable).
                 * Flush pre-link text, emit the LINK row, post-link text
                 * accumulates fresh: every content link becomes a real
                 * navigable row with zero schema/xhtpm change. Junk-href
                 * links (mailto/javascript/#) still fold as plain text so
                 * sentences don't split for zero clickability gain.
                 * Readable-flow spans are the follow-up (segment rows). */
                if (href[0] && href[0] != '#' && strncasecmp(href, "javascript:", 11) != 0 && strncasecmp(href, "mailto:", 7) != 0 && strncasecmp(href, "tel:", 4) != 0) {
                    /* Navigable href: flush pre-link text first so the
                     * LINK becomes its own clickable row (see note).
                     * INLINE SPANS step 3b: the pre-link piece keeps its
                     * trailing boundary space, and the flag set after the
                     * LINK row keeps the post-link piece's leading one -
                     * both are sentence content (see FLUSH_LINE). */
                    if (linelen > 0) { g_keep_edge_ws = 1; FLUSH_LINE(); }
                    char resolved[PATH_BUF];
                    resolve_url(url, href, resolved, sizeof(resolved));
                    fprintf(out, "LINK|%s|%s\n", resolved, text[0] ? text : resolved);
                    g_keep_edge_ws = 1;
                } else if (text[0]) {
                    if (linelen > 0 && linelen < sizeof(line) - 1 && line[linelen - 1] != ' ') line[linelen++] = ' ';
                    size_t ti;
                    for (ti = 0; text[ti] && linelen < sizeof(line) - 1; ti++) line[linelen++] = text[ti];
                }
                p = aend ? aend + 4 : (tag_end ? tag_end + 1 : p + 1);
                continue;
            }
            /* generic tag: flush accumulated text on a block boundary.
             * Headings close as TITLE| rows (page-title class downstream)
             * instead of body TEXT, so article structure survives. */
            const char *nameend = p + 1;
            int closing = (*nameend == '/');
            if (closing) nameend++;
            const char *ns = nameend;
            while (isalnum((unsigned char)*nameend)) nameend++;
            char tagname[32] = "";
            size_t nl = (size_t)(nameend - ns);
            if (nl > 0 && nl < sizeof(tagname)) { memcpy(tagname, ns, nl); tagname[nl] = '\0'; }
            if (closing && tagname[0] == 'h' && tagname[1] >= '1' && tagname[1] <= '6' && tagname[2] == '\0') {
                if (linelen > 0) {
                    line[linelen] = '\0';
                    html_decode_entities(line);
                    collapse_ws(line);
                    /* 2026-10-08: HEAD|<level>|<text>, not TITLE|<text>.
                     * Every heading used to arrive as the same TITLE row, so
                     * h1 and h4 were indistinguishable and an article lost
                     * its outline entirely. TITLE| is kept for the document
                     * title alone (the one at the top of this file). */
                    if (line[0] && !junk_visible_line(line))
                        fprintf(out, "HEAD|%c|%s\n", tagname[1], line);
                    linelen = 0;
                }
                const char *gt = strchr(p, '>');
                p = gt ? gt + 1 : p + 1;
                continue;
            }
            if (tagname[0] && is_block_tag(tagname)) {
                FLUSH_LINE();
                /* 2026-10-08: PARAGRAPH boundary, for inline rich spans.
                 * append_rich_rows() groups a maximal TEXT/LINK run and had
                 * no way to know where one paragraph ended, so consecutive
                 * paragraphs welded into a single span group - the very bug
                 * inline spans exist to remove, just relocated.
                 *
                 * It must fire on a BLOCK boundary only. Emitting it from
                 * FLUSH_LINE itself was worse than nothing: the extractor
                 * also flushes at INLINE boundaries (an <a> mid-sentence), so
                 * a paragraph containing a link was split into three groups
                 * and the text before the link was lost.
                 *
                 * Nothing matches this row kind, so it renders as no element
                 * and costs ZERO pool elements - it only grows page.state. */
                fprintf(out, "PARA|%d\n", ++g_para_no);
            }
            const char *gt = strchr(p, '>');
            p = gt ? gt + 1 : p + 1;
            continue;
        }
        if (linelen < sizeof(line) - 1) line[linelen++] = *p;
        p++;
    }
    FLUSH_LINE();
    #undef FLUSH_LINE
}

static void write_chtpm_projection(void);
static void write_ui_projection(void);
/* Sidebar minimize (2026-12-06): which side columns are open, a PREFERENCE (never game state) in #.desktop/network_browser_sides.txt as left=0|1 and right=0|1.
 * Missing file or key = open. g_side_l / g_side_r are set at the top of every projection; a closed side projects zero rows (the page keeps the column as a narrow strip). */
static int g_side_l = 1, g_side_r = 1;
static void sides_read(int *l, int *r) {
    char path[PATH_BUF], line[128];
    *l = 1; *r = 1;
    snprintf(path, sizeof(path), "%s/#.desktop/network_browser_sides.txt", g_house);
    FILE *f = fopen(path, "r");
    if (!f) return;
    while (fgets(line, sizeof(line), f)) {
        if (!strncmp(line, "left=", 5)) *l = atoi(line + 5) != 0;
        else if (!strncmp(line, "right=", 6)) *r = atoi(line + 6) != 0;
    }
    fclose(f);
}
static void sides_toggle(const char *which) {
    char path[PATH_BUF], tmp[PATH_BUF + 8];
    int l, r;
    sides_read(&l, &r);
    if (!strcmp(which, "left")) l = !l; else if (!strcmp(which, "right")) r = !r; else return;
    snprintf(path, sizeof(path), "%s/#.desktop/network_browser_sides.txt", g_house);
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "left=%d\nright=%d\n", l, r);
    if (fclose(f) == 0) rename(tmp, path);
}

static void load_page_title(char *out, size_t outsz);
static void do_fetch(const char *url_in, int record_history);

static char g_curl_url_path[PATH_BUF];
static char g_curl_cookie_path[PATH_BUF];  /* per-house Netscape jar shared by page/script/worker curls */
static int g_lock_fd = -1;                 /* single-instance flock fd (held for life) */
static char g_js_worker_path[PATH_BUF];
static char g_js_script_path[PATH_BUF];
static char g_js_style_path[PATH_BUF];
static int  g_browser_worker = 0; /* NB_JS_WORKER override: worker owns live nav/fetch */
static int  g_browser_worker_explicit = 0; /* NB_JS_WORKER explicitly set */
static int  g_browser_worker_auto = 0; /* NB_BROWSER_WORKER_AUTO=1: enable for CF-heavy domains */
static char g_browser_worker_domains[1024] = ""; /* comma/space list, empty=all */
static char g_browser_worker_loaded_url[PATH_BUF] = ""; /* last URL loaded in browser-owned worker */
/* The renderer publishes the box of the pane it actually laid the content
 * into (the browser window has a 200px sidebar and a console panel, so the
 * content pane is neither the window nor anything derivable from it - it
 * is whatever the renderer computed, and only the renderer knows).
 *
 * Written by the renderer into the house (same channel as dock_state.pdl
 * and slide_offsets.pdl). Absent or unparsable means "no measurement",
 * NOT "zero": the worker then keeps its documented default rather than
 * being told a pane has no width. */
static char g_pane_geom_path[PATH_BUF];
/* Read one numeric field out of the renderer's published pane box. `key` is
 * the full "content_w=" style prefix. Absent or unparsable means "no
 * measurement", NOT "zero" - see the note above. */
static double read_pane_metric(const char *key) {
    if (!g_pane_geom_path[0] || !key) return 0.0;
    FILE *f = fopen(g_pane_geom_path, "rb");
    if (!f) return 0.0;
    char line[256];
    double v = 0.0;
    size_t klen = strlen(key);
    while (fgets(line, sizeof(line), f)) {
        const char *k = strstr(line, key);
        /* Require the key at a field start, so content_h= can never be matched
         * by content_w='s own line and vice versa. */
        if (k && (k == line || k[-1] == '\n')) { v = atof(k + klen); break; }
    }
    fclose(f);
    return v > 0 ? v : 0.0;
}
static double read_pane_width(void)  { return read_pane_metric("content_w="); }
/* The content HEIGHT, which is what tells the worker whether the column
 * scrolls at all - and a scrollable column is 8px narrower once the renderer
 * reserves GENERIC_SCROLLBAR_W for the track+thumb+arrows. See the G2.2 note
 * on nb_js_worker.c's g_col_px(). */
static double read_pane_height(void) { return read_pane_metric("content_h="); }
static double read_pane_row_h(void) { return read_pane_metric("content_row_h="); }
   /* rung 7: concatenated page CSS */
static char g_media_op_path[PATH_BUF];
static char g_media_root[PATH_BUF];
static char g_video_player_path[PATH_BUF];
static char g_video_pump_path[PATH_BUF];
static char g_video_play_path[PATH_BUF];  /* V3 real-time op (+x/nb_video_play.+x) */
static char g_video_sess[PATH_BUF];   /* "" = no video running */
static int   g_video_pump_pid = -1;
static int   g_video_player_pid = -1;
static int   g_video_v3 = 0;   /* 1 = the running session is the V3 op */

/* One manager per house. flock(2) LOCK_EX|LOCK_NB on a lock file dies with
 * the process (no stale-pid handling needed) and is per-house, so separate
 * houses can still run separate managers. Prevents the racing-manager
 * pileup that corrupted live E2E runs. */
static void acquire_house_lock(const char *lock_path) {
    g_lock_fd = open(lock_path, O_WRONLY | O_CREAT, 0644);
    if (g_lock_fd < 0) return;             /* cannot lock: run anyway, don't wedged die */
    if (flock(g_lock_fd, LOCK_EX | LOCK_NB) != 0) {
        fprintf(stderr,
                "network_browser_manager: another instance already owns %s "
                "(kill it first) - exiting\n", lock_path);
        _exit(2);
    }
    if (ftruncate(g_lock_fd, 0) == 0) {
        char pid[32];
        int pn = snprintf(pid, sizeof(pid), "%ld\n", (long)getpid());
        (void)!write(g_lock_fd, pid, (size_t)pn);
    }
}

/* Browsers execute classic-JS scripts (absent/empty type, or a
 * javascript MIME) and ES modules (type=module). Other types —
 * application/json, application/ld+json, text/template, etc. — are
 * skipped; the DOM parser already drops those nodes. */
static int script_type_skip(const char *tag, const char *tag_end) {
    const char *t = strcasestr_local(tag, "type=");
    if (!t || t >= tag_end) return 0;
    t += 5;
    char q = 0;
    if (*t == '"' || *t == '\'') { q = *t; t++; }
    const char *u = t;
    while (u < tag_end && *u && (q ? (*u != q)
                            : (*u != ' ' && *u != '\t' && *u != '>'))) u++;
    size_t n = (size_t)(u - t);
    if (n == 0) return 0;
    if (n >= 32) n = 32;
    char buf[64];
    memcpy(buf, t, n); buf[n] = 0;
    for (size_t i = 0; i < n; i++) buf[i] = (char)tolower((unsigned char)buf[i]);
    if (strstr(buf, "javascript")) return 0;
    if (strcmp(buf, "module") == 0) return 0;
    return 1;
}

/* Return 1 if the script tag has type=module. */
static int script_is_module(const char *tag, const char *tag_end) {
    const char *t = strcasestr_local(tag, "type=");
    if (!t || t >= tag_end) return 0;
    t += 5;
    char q = 0;
    if (*t == '"' || *t == '\'') { q = *t; t++; }
    const char *u = t;
    while (u < tag_end && *u && (q ? (*u != q)
                            : (*u != ' ' && *u != '\t' && *u != '>'))) u++;
    size_t n = (size_t)(u - t);
    if (n == 0) return 0;
    if (n >= 32) n = 32;
    char buf[64];
    memcpy(buf, t, n); buf[n] = 0;
    for (size_t i = 0; i < n; i++) buf[i] = (char)tolower((unsigned char)buf[i]);
    return strcmp(buf, "module") == 0;
}

/* True if `tag` sits inside an unclosed <noscript> element. With scripting
 * enabled browsers neither render noscript content nor run its `<script>`
 * children; the DOM serializer already drops noscript outright. */
static int in_noscript_block(const char *root, const char *tag) {
    const char *p = root;
    int open = 0;
    while (p && p < tag) {
        const char *o = strcasestr_local(p, "<noscript");
        const char *c = strcasestr_local(p, "</noscript>");
        if (o && o >= tag) o = NULL;
        if (c && c >= tag) c = NULL;
        if (o && (!c || o < c)) { open = 1; p = o + 9; continue; }
        if (c && (!o || c < o)) { open = 0; p = c + 11; continue; }
        break;
    }
    return open;
}

static int curl_url_to_file(const char *url, const char *out_path) {
    FILE *uf = fopen(g_curl_url_path, "w");
    if (!uf) return 0;
    fprintf(uf, "url = \"");
    for (const char *u = url; *u; u++) {
        if ((unsigned char)*u < 0x20) continue;   /* a newline would be a new curl option */
        if (*u == '"' || *u == '\\') fputc('\\', uf);
        fputc(*u, uf);
    }
    fprintf(uf, "\"\n");
    fclose(uf);
    char cmd[PATH_BUF * 2];
    snprintf(cmd, sizeof(cmd),
        "curl -sL --max-time 8 -A 'Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36'"
        " -b '%s' -c '%s' -o '%s' -K '%s'",
        g_curl_cookie_path, g_curl_cookie_path, out_path, g_curl_url_path);
    return system(cmd) == 0;
}

/* Real SPAs ship a module graph of dozens of scripts (youtube home.html:
 * 42 <script> tags incl. the 10.8 MB kevlar_base bundle). The old 8-total /
 * 4-external caps truncated the graph before the app's own bootstrap ran, so
 * the page rendered only the static DOM. Raise them; the worker's page
 * loader (read_file_big) accepts up to 64 MB. */
#define NB_MAX_SCRIPTS     64
#define NB_MAX_EXT_SCRIPTS 48
static void collect_scripts(const char *html, const char *page_url, FILE *js_out, int *n_scripts) {
#define SCRIPT_BOUNDARY "/*nbjs-script-boundary*/"   /* per-script slices for the worker's document-order runner */
    const char *p = html;
    int n = 0, n_ext = 0;
    *n_scripts = 0;
    while (p && *p && n < NB_MAX_SCRIPTS) {
        const char *tag = strcasestr_local(p, "<script");
        if (!tag) break;
        if (tag[7] != '>' && tag[7] != ' ' && tag[7] != '\t' && tag[7] != '\n' && tag[7] != '/') {
            p = tag + 7;
            continue;
        }
        const char *gt = strchr(tag, '>');
        if (!gt) break;
        if (in_noscript_block(html, tag)) { p = tag + 7; continue; }
        const char *close = strcasestr_local(gt, "</script>");
        if (!close) break;
        if (script_type_skip(tag, gt)) {
            p = close + 9;
            continue;
        }
        int is_module = script_is_module(tag, gt);
        const char *src = strcasestr_local(tag, "src=");
        if (src && src < gt) {
            if (n_ext >= NB_MAX_EXT_SCRIPTS) { p = close + 9; continue; }
            const char *v = src + 4;
            char q = 0;
            if (*v == '"' || *v == '\'') { q = *v; v++; }
            const char *vend = v;
            if (q) { while (*vend && *vend != q) vend++; }
            else { while (*vend && !isspace((unsigned char)*vend) && *vend != '>') vend++; }
            char href[PATH_BUF];
            size_t hn = (size_t)(vend - v);
            if (hn >= sizeof(href)) hn = sizeof(href) - 1;
            memcpy(href, v, hn);
            href[hn] = 0;
            html_decode_entities(href);
            if (href[0] && strncasecmp(href, "javascript:", 11) != 0 && strncasecmp(href, "data:", 5) != 0) {
                char resolved[PATH_BUF], extpath[PATH_BUF];
                resolve_url(page_url, href, resolved, sizeof(resolved));
                snprintf(extpath, sizeof(extpath), "%s.ext%d.js", g_js_script_path, n_ext);
                if (curl_url_to_file(resolved, extpath)) {
                    FILE *ef = fopen(extpath, "r");
                    if (ef) {
                        char buf[4096];
                        size_t r;
                        fprintf(js_out, SCRIPT_BOUNDARY "\n");
                        if (is_module) fprintf(js_out, "/*nbjs-module*/\n");
                        while ((r = fread(buf, 1, sizeof(buf), ef)) > 0) fwrite(buf, 1, r, js_out);
                        fprintf(js_out, "\n");
                        fclose(ef);
                        n++;
                        n_ext++;
                    }
                }
            }
            p = close + 9;
            continue;
        }
        const char *body = gt + 1;
        if (close > body) {
            fprintf(js_out, SCRIPT_BOUNDARY "\n");
            if (is_module) fprintf(js_out, "/*nbjs-module*/\n");
            fwrite(body, 1, (size_t)(close - body), js_out);
            fprintf(js_out, "\n");
            n++;
        }
        p = close + 9;
    }
    *n_scripts = n;
}

/* rung 7: concatenate the page's CSS into g_js_style_path — inline
 * <style> bodies in document order, then up to 4 <link rel="stylesheet">
 * resources resolved against the page URL (same cookie jar as page loads).
 * nb_css.c in the worker parses this; an empty file just yields no rules. */
static void collect_styles(const char *html, const char *page_url, FILE *css_out) {
    const char *p = html;
    while (p && *p) {
        const char *tag = strcasestr_local(p, "<style");
        if (!tag) break;
        if (tag[6] != '>' && tag[6] != ' ' && tag[6] != '\t' &&
            tag[6] != '\n' && tag[6] != '/') { p = tag + 6; continue; }
        const char *gt = strchr(tag, '>');
        if (!gt) break;
        if (in_noscript_block(html, tag)) { p = gt + 1; continue; }
        const char *close = strcasestr_local(gt, "</style>");
        if (!close) break;
        const char *body = gt + 1;
        if (close > body) fwrite(body, 1, (size_t)(close - body), css_out);
        fputc('\n', css_out);
        p = close + 8;
    }
    int n_link = 0;
    p = html;
    while (p && *p && n_link < 4) {
        const char *tag = strcasestr_local(p, "<link");
        if (!tag) break;
        if (tag[5] != '>' && tag[5] != ' ' && tag[5] != '\t' &&
            tag[5] != '\n' && tag[5] != '/') { p = tag + 5; continue; }
        const char *gt = strchr(tag, '>');
        if (!gt) break;
        const char *rel = strcasestr_local(tag, "rel=");
        if (!(rel && rel < gt)) { p = gt + 1; continue; }
        {
            const char *v = rel + 4;
            char q = 0;
            if (*v == '"' || *v == '\'') { q = *v; v++; }
            const char *vend = v;
            if (q) { while (*vend && *vend != q) vend++; }
            else { while (*vend && !isspace((unsigned char)*vend) && *vend != '>') vend++; }
            char rv[64];
            size_t rn = (size_t)(vend - v);
            if (rn >= sizeof(rv)) rn = sizeof(rv) - 1;
            memcpy(rv, v, rn);
            rv[rn] = 0;
            int is_sh = 0;
            const char *w = rv;
            while (*w && !is_sh) {
                const char *ww = w;
                while (*w && !isspace((unsigned char)*w)) w++;
                if ((size_t)(w - ww) == 10 && strncasecmp(ww, "stylesheet", 10) == 0)
                    is_sh = 1;
                while (*w && isspace((unsigned char)*w)) w++;
            }
            if (!is_sh) { p = gt + 1; continue; }
        }
        const char *href = strcasestr_local(tag, "href=");
        if (!(href && href < gt)) { p = gt + 1; continue; }
        const char *v = href + 5;
        char q = 0;
        if (*v == '"' || *v == '\'') { q = *v; v++; }
        const char *vend = v;
        if (q) { while (*vend && *vend != q) vend++; }
        else { while (*vend && !isspace((unsigned char)*vend) && *vend != '>') vend++; }
        char hs[PATH_BUF];
        size_t hn = (size_t)(vend - v);
        if (hn >= sizeof(hs)) hn = sizeof(hs) - 1;
        memcpy(hs, v, hn);
        hs[hn] = 0;
        html_decode_entities(hs);
        if (hs[0] && strncasecmp(hs, "data:", 5) != 0) {
            char resolved[PATH_BUF], ext[PATH_BUF];
            resolve_url(page_url, hs, resolved, sizeof(resolved));
            snprintf(ext, sizeof(ext), "%s.ext%d.css", g_js_style_path, n_link);
            if (curl_url_to_file(resolved, ext)) {
                FILE *ef = fopen(ext, "r");
                if (ef) {
                    char buf[4096];
                    size_t r;
                    fputc('\n', css_out);
                    while ((r = fread(buf, 1, sizeof(buf), ef)) > 0)
                        fwrite(buf, 1, r, css_out);
                    fputc('\n', css_out);
                    fclose(ef);
                    n_link++;
                }
            }
        }
        p = gt + 1;
    }
}

/* ---- NB-JS persistent worker lifecycle (worker plan §2B) ----
 * Step 2: the manager can spawn / LOAD / QUIT the resident worker, but
 * the page still renders through the existing one-shot eval + static
 * extractor. Spawn is lazy (only when a <script> exists); the worker is
 * QUIT+reaped on manager shutdown. Effects merge (step 4) later makes the
 * worker authoritative. RPC framing follows plan §4 (length-prefixed). */
static int g_worker_fd = -1;
static pid_t g_worker_pid = -1;
static char g_worker_render[262144];   /* step 4: last RENDER rows, or "" (raised 2026-12-09 with worker RENDER_MAX) */
static char g_worker_err_path[PATH_BUF];  /* hygiene: worker stderr log */
static char g_console_path[PATH_BUF];     /* devtools console capture (NBW_CONSOLE) */
static long g_werr_tail = 0;              /* bytes of that log already surfaced */

/* rung-6 slice 2: the worker's pending NAV request, captured from a NAV
 * frame during worker_load and consumed by the main loop on the next tick
 * (kind: GO/REPLACE/RELOAD/BACK/FORWARD/ADDR; url for the navigations,
 * count is the step count for BACK/FORWARD). */
static char g_pending_nav_kind[16] = "";
static char g_pending_nav_url[PATH_BUF] = "";
static int  g_pending_nav_count = 1;

/* Step 4: overlay the worker's RENDER rows onto page.state.txt. The
 * post-JS DOM is authoritative, so content rows (TITLE/TEXT/LINK/IMG) are
 * replaced wholesale; non-content rows (URL|...) pass through unchanged.
 * A script with no DOM output leaves the static file intact. Returns 1
 * when the RENDER rows were actually merged. */
static int merge_render_rows(void) {
    if (!g_worker_render[0]) return 0;

    char tmp[PATH_BUF];
    FILE *pf = fopen(g_page_state_path, "r");
    FILE *wf = atomic_open(g_page_state_path, tmp, sizeof(tmp));
    if (!wf) {
        if (pf) fclose(pf);
        return 0;
    }
    int wrote_title = 0;
    /* Preserve the browser-render hero row across tick merges: the filter
     * below drops old IMG rows whenever the worker render has images, which
     * silently deleted the hero on the first tick RENDER after load. Keep it
     * only when the page URL is unchanged (same page), so navigating to a
     * new page never inherits the previous page's screenshot row. */
    char hero_row[PATH_BUF + 512] = "";
    if (pf) {
        char scan[PATH_BUF + 512], old_url[PATH_BUF] = "", wk_url[PATH_BUF] = "";
        {
            const char *wu = strstr(g_worker_render, "\nURL|");
            if (!wu) wu = (strncmp(g_worker_render, "URL|", 4) == 0) ? g_worker_render - 1 : NULL;
            if (wu) { wu += 5; size_t wl = strcspn(wu, "\n"); if (wl >= sizeof(wk_url)) wl = sizeof(wk_url) - 1; memcpy(wk_url, wu, wl); wk_url[wl] = 0; }
        }
        long savepos = ftell(pf);
        while (fgets(scan, sizeof(scan), pf)) {
            if (strncmp(scan, "URL|", 4) == 0 && !old_url[0]) snprintf(old_url, sizeof(old_url), "%s", scan + 4);
            if (strncmp(scan, "IMG|", 4) == 0 && strstr(scan, "|browser-render")) snprintf(hero_row, sizeof(hero_row), "%s", scan);
        }
        if (savepos >= 0) fseek(pf, savepos, SEEK_SET);
        if (hero_row[0] && old_url[0] && wk_url[0]) {
            size_t ol = strlen(old_url); while (ol > 0 && (old_url[ol-1] == '\n' || old_url[ol-1] == '\r')) old_url[--ol] = 0;
            if (strcmp(old_url, wk_url) != 0) hero_row[0] = 0;
        } else hero_row[0] = 0;
    }
    if (pf) {
        /* Worker authority is per-domain: when its render carries no
         * image rows at all (file:// pages, image fetch disabled), keep
         * the static IMG/MEDIA rows instead of blanking media. */
        int worker_has_images = 0;
        {
            const char *wr = g_worker_render;
            while (*wr) {
                if (strncmp(wr, "IMG|", 4) == 0 || strncmp(wr, "MEDIA|", 6) == 0) { worker_has_images = 1; break; }
                const char *nl = strchr(wr, '\n');
                wr = nl ? nl + 1 : wr + strlen(wr);
            }
        }
        char row[PATH_BUF];
        while (fgets(row, sizeof(row), pf)) {
            size_t L = strlen(row);
            while (L > 0 && (row[L-1]=='\n' || row[L-1]=='\r')) row[--L] = 0;
            /* Static image rows survive only when the worker brought
             * none (see worker_has_images above); TEXT/LINK/SEL always
             * defer to the worker render. TITLE/INPUT/BUTTON/VIDEO fall
             * through: the worker doesn't model titles, form controls
             * (selects arrive as SEL), or video rows. */
            if (strncmp(row, "TEXT|", 5) == 0 ||
                strncmp(row, "LINK|", 5) == 0 ||
                strncmp(row, "SEL|", 4) == 0 ||
                ((strncmp(row, "IMG|", 4) == 0 || strncmp(row, "MEDIA|", 6) == 0) && worker_has_images) ||
                /* hero rows are re-emitted once by the preservation above;
                 * letting one also pass here duplicates it on every
                 * image-less tick merge (measured: 4 copies accumulated) */
                (strncmp(row, "IMG|", 4) == 0 && strstr(row, "|browser-render")))
                continue;
            /* TITLE| from the manager stays: the worker RENDER usually
             * only covers TEXT/LINK/IMG, not document.title. Keep only
             * the first TITLE to prevent duplicate title rows from
             * accumulating across merge cycles. */
            if (strncmp(row, "TITLE|", 6) == 0) {
                if (wrote_title) continue;
                /* Worker TITLE is authoritative when present (browser-owned nav/clicks). */
                if (strstr(g_worker_render, "\nTITLE|") || strncmp(g_worker_render, "TITLE|", 6) == 0) continue;
                if (strstr(row, "Just a moment") ||
                    strstr(row, "Attention Required! | Cloudflare") ||
                    strcmp(row, "TITLE|Loading...") == 0 ||
                    strcmp(row, "TITLE|Loading") == 0) continue;
                wrote_title = 1;
            }
            if (strncmp(row, "URL|", 4) == 0) {
                /* Worker may report final URL after live nav/redirect. */
                if (strstr(g_worker_render, "\nURL|") || strncmp(g_worker_render, "URL|", 4) == 0) continue;
            }
            fprintf(wf, "%s\n", row);
        }
        fclose(pf);
    }
    if (hero_row[0]) { fprintf(wf, "%s", hero_row); if (hero_row[strlen(hero_row)-1] != '\n') fprintf(wf, "\n"); }
    /* Worker rows bypass the extractor, so its IMG/MEDIA lines need the
     * same furniture filter here (manager side, no worker changes). */
    char worker_url[PATH_BUF]; worker_url[0] = 0;
    {
        const char *wr = g_worker_render;
        char wline[PATH_BUF + 512];
        while (*wr) {
            size_t wi = 0;
            while (*wr && *wr != '\n' && wi + 1 < sizeof(wline)) wline[wi++] = *wr++;
            wline[wi] = 0;
            if (*wr == '\n') wr++;
            if ((strncmp(wline, "IMG|", 4) == 0 || strncmp(wline, "MEDIA|", 6) == 0) &&
                img_url_is_furniture(wline))
                continue;
            /* Worker IMG rows carry remote URLs (or /tmp decode PNGs),
             * never sprite dirs - route them through the MEDIA fetch
             * pipeline so they become real tiles instead of dead sprite
             * paths. Already-sprited rows pass through untouched. */
            if (strncmp(wline, "IMG|", 4) == 0 && strstr(wline, "nb_sprites/") == NULL) {
                char *src = wline + 4;
                char *bar = strchr(src, '|');
                char alt[1024] = "";
                if (bar) {
                    char *last = strrchr(bar + 1, '|');
                    snprintf(alt, sizeof(alt), "%s", last ? last + 1 : bar + 1);
                    *bar = 0;
                }
                if (src[0]) {
                    fprintf(wf, "MEDIA|I|%s|%s\n", src, alt);
                    continue;
                }
            }
            if (strncmp(wline, "TITLE|", 6) == 0) {
                if (wrote_title) continue;
                wrote_title = 1;
            }
            if (strncmp(wline, "URL|", 4) == 0 && wline[4]) {
                snprintf(worker_url, sizeof(worker_url), "%s", wline + 4);
            }
            fprintf(wf, "%s\n", wline);
        }
    }
    fclose(wf);
    atomic_commit(g_page_state_path, tmp);
    /* Adopt worker-reported final URL so click-driven navigation keeps
     * manager state/promotion coherent. History push is caller-owned
     * (do_fetch_publish_done handles do_fetch; click handler handles events). */
    if (worker_url[0] && (strncmp(worker_url, "http://", 7) == 0 || strncmp(worker_url, "https://", 8) == 0)) {
        if (strcmp(worker_url, g_current_url) != 0) {
            snprintf(g_current_url, sizeof(g_current_url), "%s", worker_url);
        }
        snprintf(g_browser_worker_loaded_url, sizeof(g_browser_worker_loaded_url), "%s", worker_url);
    }
    return 1;
}


#define MAX_MEDIA 24

static int html_attr(const char *tag, const char *tag_end, const char *name, char *out, size_t outsz) {
    char key[64];
    snprintf(key, sizeof(key), "%s=", name);
    const char *kv = strcasestr_local(tag, key);
    if (!kv || (tag_end && kv >= tag_end)) return 0;
    const char *v = kv + strlen(key);
    char q = 0;
    if (*v == '"' || *v == '\'') { q = *v; v++; }
    const char *vend = v;
    if (q) {
        while (*vend && *vend != q) vend++;
    } else {
        while (*vend && !isspace((unsigned char)*vend) && *vend != '>') vend++;
    }
    size_t n = (size_t)(vend - v);
    if (n >= outsz) n = outsz - 1;
    memcpy(out, v, n);
    out[n] = 0;
    html_decode_entities(out);
    return out[0] != 0;
}

static int media_skip_url(const char *u) {
    if (!u || !u[0]) return 1;
    if (strncasecmp(u, "data:", 5) == 0) {
        /* allow real inline images; skip other data: payloads */
        if (strncasecmp(u, "data:image/", 11) == 0) return 0;
        return 1;
    }
    if (strncasecmp(u, "javascript:", 11) == 0) return 1;
    if (strncasecmp(u, "blob:", 5) == 0) return 1;
    if (strcasestr_local(u, "1x1") || strcasestr_local(u, "pixel") ||
        strcasestr_local(u, "doubleclick") || strcasestr_local(u, "analytics") ||
        strcasestr_local(u, "facebook.com/tr") || strcasestr_local(u, "/ads/"))
        return 1;
    return 0;
}

static void strip_pipes(char *s) {
    char *w = s, *r = s;
    while (*r) {
        if (*r != '|') *w++ = *r;
        r++;
    }
    *w = 0;
}

static int already_have_media(char got[][PATH_BUF], int n, const char *url) {
    int i;
    for (i = 0; i < n; i++) if (strcmp(got[i], url) == 0) return 1;
    return 0;
}

static int fetch_to_sprite(const char *abs_url, const char *out_dir) {
    mkdir_p_local(out_dir);
    char raw[PATH_BUF];
    snprintf(raw, sizeof(raw), "%s/raw.bin", out_dir);
    struct stat st;
    /* Local file:// (or plain local path) images: copy directly, no curl. */
    const char *local = abs_url;
    if (strncmp(local, "file://", 7) == 0) local += 7;
    if (local[0] == '/' && strcmp(local, raw) != 0) {
        FILE *in = fopen(local, "rb");
        if (!in) return 0;
        FILE *out = fopen(raw, "wb");
        if (!out) { fclose(in); return 0; }
        char buf[8192]; size_t n;
        while ((n = fread(buf, 1, sizeof(buf), in)) > 0) fwrite(buf, 1, n, out);
        fclose(in); fclose(out);
    } else if (local[0] == '/') {
        /* self-copy (slot already holds this file): keep as-is */
        if (stat(raw, &st) != 0 || st.st_size < 32) return 0;
    } else if (strncmp(abs_url, "data:image/", 11) == 0) {
        const char *comma = strchr(abs_url, ',');
        if (!comma) return 0;
        if (strstr(abs_url, ";base64,")) {
            char b64[PATH_BUF];
            snprintf(b64, sizeof(b64), "%s/b64.txt", out_dir);
            FILE *bf = fopen(b64, "wb");
            if (!bf) return 0;
            fputs(comma + 1, bf);
            fclose(bf);
            char cmd[PATH_BUF * 2];
            snprintf(cmd, sizeof(cmd), "base64 -d '%s' > '%s' 2>/dev/null", b64, raw);
            if (system(cmd) != 0) { /* try openssl */
                snprintf(cmd, sizeof(cmd), "openssl base64 -d -in '%s' -out '%s' 2>/dev/null", b64, raw);
                if (system(cmd) != 0) return 0;
            }
            unlink(b64);
        } else {
            /* non-base64 data: URL (URL-encoded) - write as-is, best effort */
            FILE *out = fopen(raw, "wb");
            if (!out) return 0;
            for (const char *p = comma + 1; *p; p++) {
                if (*p == '%' && p[1] && p[2]) {
                    char hex[3] = {p[1], p[2], 0};
                    fputc((int)strtol(hex, NULL, 16), out);
                    p += 2;
                } else fputc(*p, out);
            }
            fclose(out);
        }
    } else {
        char cfg[PATH_BUF];
        snprintf(cfg, sizeof(cfg), "%s/curl.url.cfg", out_dir);
        FILE *uf = fopen(cfg, "w");
        if (!uf) return 0;
        fprintf(uf, "url = \"");
        for (const char *u = abs_url; *u; u++) {
            if ((unsigned char)*u < 0x20) continue;
            if (*u == '"' || *u == '\\') fputc('\\', uf);
            fputc(*u, uf);
        }
        fprintf(uf, "\"\n");
        fclose(uf);
        /* Download to a temp name and rename over raw.bin only on a
         * complete-looking result: a truncated/interrupted curl must
         * never clobber a good cached image with an 11-byte stub
         * (measured on gstatic SVGs: logo raw.bin cut to "<svg xmlns=").
         * One retry; if the slot already holds this same URL's image
         * (cfg match) and the new download failed, keep the old file. */
        char tmpdl[PATH_BUF];
        snprintf(tmpdl, sizeof(tmpdl), "%s/raw.dl", out_dir);
        int have_new = 0;
        for (int attempt = 0; attempt < 2 && !have_new; attempt++) {
            char cmd[PATH_BUF * 2];
            snprintf(cmd, sizeof(cmd),
                "curl -sL --max-time 8 -A 'Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36' -o '%s' -K '%s'",
                tmpdl, cfg);
            if (system(cmd) == 0 && stat(tmpdl, &st) == 0 && st.st_size >= 32) have_new = 1;
        }
        if (have_new) {
            rename(tmpdl, raw);
        } else {
            unlink(tmpdl);
            if (stat(raw, &st) != 0 || st.st_size < 32) return 0;
            /* fall through: sprite the previously cached file */
        }
    }
    if (stat(raw, &st) != 0 || st.st_size < 32) return 0;
    char cmd[PATH_BUF * 2];
    /* the chrome page screenshot (browser-render) gets a hi-res sprite: it is the
     * main page view, and at the default 64 it is upscaled blur in a ~215px tile */
    if (strstr(abs_url, "nb_chrome_shot.png"))
        snprintf(cmd, sizeof(cmd), "'%s' '%s' '%s' 256", g_media_op_path, raw, out_dir);
    else
        snprintf(cmd, sizeof(cmd), "'%s' '%s' '%s'", g_media_op_path, raw, out_dir);
    if (system(cmd) != 0) return 0;
    char csv[PATH_BUF];
    snprintf(csv, sizeof(csv), "%s/sprite.csv", out_dir);
    return stat(csv, &st) == 0 && st.st_size > 20;
}

/* D5 2026-09-11: when a media fetch/decode fails, still emit a tile so
 * the page doesn't silently blank. Writes a 64x64 sprite.csv grey tile
 * with a darker border (a visible "placeholder", never mistaken for the
 * real image). The <item label=> still carries the real alt text. */
static int write_placeholder_sprite(const char *out_dir) {
    mkdir_p_local(out_dir);
    char csv_path[PATH_BUF];
    snprintf(csv_path, sizeof(csv_path), "%s/sprite.csv", out_dir);
    FILE *f = fopen(csv_path, "w");
    if (!f) return 0;
    fprintf(f, "# resolution=64\n");
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 64; x++) {
            int edge = (x < 3 || y < 3 || x >= 61 || y >= 61);
            unsigned char r = edge ? 90 : 150, g = edge ? 90 : 150, b = edge ? 90 : 150, a = 255;
            if (!edge && ((x + y) % 32) < 8) { r = 135; g = 135; b = 135; }  /* subtle diagonal */
            fprintf(f, "%d,%d,%d,%d\n", r, g, b, a);
        }
    }
    fclose(f);
    struct stat st;
    return stat(csv_path, &st) == 0 && st.st_size > 20;
}

static void append_css_bg_media(const char *html, const char *page_url) {
    if (!html || !page_url) return;
    FILE *pf = fopen(g_page_state_path, "a");
    if (!pf) return;
    const char *p = html;
    /* inline <style> blocks */
    while (p && *p) {
        const char *tag = strcasestr_local(p, "<style");
        if (!tag) break;
        if (tag[6] != '>' && tag[6] != ' ' && tag[6] != '\t' && tag[6] != '\n' && tag[6] != '/') { p = tag + 6; continue; }
        const char *gt = strchr(tag, '>'); if (!gt) break;
        const char *close = strcasestr_local(gt, "</style>"); if (!close) break;
        const char *body = gt + 1;
        for (const char *u = body; u + 4 < close; u++) {
            if (strncasecmp(u, "url(", 4) != 0) continue;
            const char *back = u; int found = 0;
            for (int k = 0; k < 120 && back > body; k++, back--) { if (strncasecmp(back, "background", 10) == 0) { found = 1; break; } if (*back == ';' || *back == '{' || *back == '}') break; }
            if (!found) continue;
            const char *v = u + 4; while (v < close && (*v == ' ' || *v == '\t')) v++;
            char qq3 = 0;
            if (v < close && (*v == '"' || *v == '\'')) { qq3 = *v; v++; }
            char burl[PATH_BUF] = ""; size_t bi = 0; while (v < close && (qq3 ? *v != qq3 : (*v != ')' && *v != '"' && *v != '\'')) && bi + 1 < sizeof(burl)) burl[bi++] = *v++; burl[bi] = 0;
            if (!burl[0] || strncasecmp(burl, "javascript:", 11) == 0) continue;
            if (strncasecmp(burl, "data:", 5) == 0 && strncasecmp(burl, "data:image/", 11) != 0) continue;
            char resolved[PATH_BUF]; if (strncasecmp(burl, "data:", 5) == 0) snprintf(resolved, sizeof(resolved), "%s", burl); else resolve_url(page_url, burl, resolved, sizeof(resolved));
            if (!img_url_is_furniture(resolved)) fprintf(pf, "MEDIA|I|%s|\n", resolved);
        }
        p = close + 8;
    }
    /* linked stylesheets */
    p = html;
    int n_link = 0;
    while (p && *p && n_link < 4) {
        const char *tag = strcasestr_local(p, "<link"); if (!tag) break;
        if (tag[5] != '>' && tag[5] != ' ' && tag[5] != '\t' && tag[5] != '\n' && tag[5] != '/') { p = tag + 5; continue; }
        const char *gt = strchr(tag, '>'); if (!gt) break;
        const char *rel = strcasestr_local(tag, "rel="); if (!(rel && rel < gt)) { p = gt + 1; continue; }
        const char *rv = rel + 4; char q = 0; if (*rv == '"' || *rv == '\'') { q = *rv; rv++; }
        const char *rvend = rv; if (q) { while (*rvend && *rvend != q) rvend++; } else { while (*rvend && !isspace((unsigned char)*rvend) && *rvend != '>') rvend++; }
        char relv[64]; size_t rn = (size_t)(rvend-rv); if (rn >= sizeof(relv)) rn = sizeof(relv)-1; memcpy(relv,rv,rn); relv[rn]=0;
        if (!strcasestr_local(relv, "stylesheet")) { p = gt + 1; continue; }
        const char *href = strcasestr_local(tag, "href="); if (!(href && href < gt)) { p = gt + 1; continue; }
        const char *hv = href + 5; q = 0; if (*hv == '"' || *hv == '\'') { q = *hv; hv++; }
        const char *hvend = hv; if (q) { while (*hvend && *hvend != q) hvend++; } else { while (*hvend && !isspace((unsigned char)*hvend) && *hvend != '>') hvend++; }
        char hs[PATH_BUF]; size_t hn = (size_t)(hvend-hv); if (hn >= sizeof(hs)) hn = sizeof(hs)-1; memcpy(hs,hv,hn); hs[hn]=0; html_decode_entities(hs);
        char resolved[PATH_BUF]; resolve_url(page_url, hs, resolved, sizeof(resolved));
        char *css = NULL; size_t cap=0,len=0;
        const char *local = resolved; if (strncmp(local,"file://",7)==0) local += 7;
        if (local[0] == '/') {
            FILE *cf = fopen(local,"rb"); if (cf) { int ch; while ((ch=fgetc(cf))!=EOF){ if(len+2>cap){size_t nc=cap?cap*2:4096; char *nb=(char*)realloc(css,nc); if(!nb) break; css=nb; cap=nc;} css[len++]=(char)ch;} if(css) css[len]=0; fclose(cf);} 
        } else {
            char tmp[PATH_BUF]; snprintf(tmp, sizeof(tmp), "%s/.nb_cssbg_%d.css", g_media_root[0]?g_media_root:"/tmp", n_link);
            mkdir_p_local(g_media_root[0]?g_media_root:"/tmp");
            char cfg[PATH_BUF]; snprintf(cfg,sizeof(cfg),"%s.cfg",tmp); FILE *uf=fopen(cfg,"w");
            if (uf) { fprintf(uf,"url = \""); for(const char *u2=resolved;*u2;u2++){ if((unsigned char)*u2<0x20) continue; if(*u2=='"'||*u2=='\\') fputc('\\',uf); fputc(*u2,uf);} fprintf(uf,"\"\n"); fclose(uf);
                char cmd[PATH_BUF*2]; snprintf(cmd,sizeof(cmd),"curl -sL --max-time 8 -A 'Mozilla/5.0' -o '%s' -K '%s'", tmp, cfg);
                if (system(cmd)==0) { FILE *cf=fopen(tmp,"rb"); if(cf){ int ch; while((ch=fgetc(cf))!=EOF){ if(len+2>cap){size_t nc=cap?cap*2:4096; char *nb=(char*)realloc(css,nc); if(!nb) break; css=nb; cap=nc;} css[len++]=(char)ch;} if(css) css[len]=0; fclose(cf);} }
                unlink(tmp); unlink(cfg);
            }
        }
        if (css) {
            for (const char *u = css; *u; u++) {
                if (strncasecmp(u, "url(", 4) != 0) continue;
                const char *back = u; int found = 0;
                for (int k = 0; k < 120 && back > css; k++, back--) { if (strncasecmp(back, "background", 10) == 0) { found = 1; break; } if (*back == ';' || *back == '{' || *back == '}') break; }
                if (!found) continue;
                const char *v = u + 4; while (*v == ' ' || *v == '\t') v++;
                char qq4 = 0;
                if (*v == '"' || *v == '\'') { qq4 = *v; v++; }
                char burl[PATH_BUF] = ""; size_t bi = 0; while (*v && (qq4 ? *v != qq4 : (*v != ')' && *v != '"' && *v != '\'')) && bi + 1 < sizeof(burl)) burl[bi++] = *v++; burl[bi] = 0;
                if (!burl[0] || strncasecmp(burl, "javascript:", 11) == 0) continue;
                if (strncasecmp(burl, "data:", 5) == 0 && strncasecmp(burl, "data:image/", 11) != 0) continue;
                char r2[PATH_BUF]; if (strncasecmp(burl, "data:", 5) == 0) snprintf(r2, sizeof(r2), "%s", burl); else resolve_url(resolved, burl, r2, sizeof(r2));
                if (!img_url_is_furniture(r2)) fprintf(pf, "MEDIA|I|%s|\n", r2);
            }
            free(css);
        }
        n_link++;
        p = gt + 1;
    }
    fclose(pf);
}

static void collect_page_media(const char *html, const char *page_url) {
    (void)html; (void)page_url;
    if (!g_media_op_path[0]) return;
    {
        FILE *probe = fopen(g_media_op_path, "r");
        if (!probe) return;
        fclose(probe);
    }
    mkdir_p_local(g_media_root);

    int media_i = 0;

    FILE *pf = fopen(g_page_state_path, "r");
    if (!pf) return;
    char tmp[PATH_BUF];
    FILE *wf = atomic_open(g_page_state_path, tmp, sizeof(tmp));
    if (!wf) { fclose(pf); return; }

    char line[PATH_BUF + 512];
    while (fgets(line, sizeof(line), pf)) {
        size_t L = strlen(line);
        while (L > 0 && (line[L-1]=='\n' || line[L-1]=='\r')) line[--L] = 0;
        if (strncmp(line, "MEDIA|", 6) != 0) {
            if (line[0]) fprintf(wf, "%s\n", line);
            continue;
        }
        if (media_i >= MAX_MEDIA) continue;
        char *kind = line + 6;
        char *bar = strchr(kind, '|');
        if (!bar) continue;
        *bar = 0;
        char *rest = bar + 1;
        char *bar2 = strchr(rest, '|');
        char extra[PATH_BUF] = "";
        if (bar2) { *bar2 = 0; snprintf(extra, sizeof(extra), "%s", bar2 + 1); }
        char urlbuf[PATH_BUF];
        snprintf(urlbuf, sizeof(urlbuf), "%s", rest);
        if (media_skip_url(urlbuf) && media_skip_url(extra)) continue;
        char dir[PATH_BUF];
        snprintf(dir, sizeof(dir), "%s/m%d", g_media_root, media_i);
        const char *fetch_url = urlbuf;
        if (kind[0] == 'V' && extra[0] && !media_skip_url(extra)) fetch_url = extra;
        else if (media_skip_url(urlbuf) && extra[0]) fetch_url = extra;
        if (!fetch_to_sprite(fetch_url, dir) && !write_placeholder_sprite(dir)) continue;
        strip_pipes(urlbuf);
        strip_pipes(extra);
        char rel[PATH_BUF];
        snprintf(rel, sizeof(rel), "%s/#.desktop/nb_sprites/m%d", g_house, media_i);
        if (kind[0] == 'V')
            fprintf(wf, "VIDEO|%s|%s|video\n", rel, urlbuf[0] ? urlbuf : extra);
        else
            fprintf(wf, "IMG|%s|%s\n", rel, extra);
        media_i++;
    }
    fclose(pf);
    fclose(wf);
    atomic_commit(g_page_state_path, tmp);
}

/* ---- Task C 2026-09-11: video-in-canvas V2 (wraith player) ----
 * One resident mechanism and no renderer C: nb_video_player (vendored
 * wraith) pre-extracts mp4 frames at 8fps and copies current_frame.png;
 * nb_video_pump converts the newest frame into m<N>/sprite.csv; the
 * renderer's hq_sprite() re-reads sprite.csv on mtime change, so the
 * existing VIDEO tile animates. V1 ffplay action stays as real-playback. */

static void video_reap(void) {
    if (g_video_player_pid > 0) {
        int st = 0;
        if (waitpid(g_video_player_pid, &st, WNOHANG) == g_video_player_pid) g_video_player_pid = -1;
    }
    if (g_video_pump_pid > 0) {
        int st = 0;
        if (waitpid(g_video_pump_pid, &st, WNOHANG) == g_video_pump_pid) g_video_pump_pid = -1;
    }
}

static void video_stop_all(void) {
    if (g_video_pump_pid < 0 && g_video_player_pid < 0 && !g_video_sess[0]) return;
    if (g_video_sess[0]) {
        /* tell the running session to stop. V2 path: player + pump write
         * into sess/session/video.control; V3 op (nb_video_play) reads
         * sess/video.control -- poke both, then reap. */
        {
            FILE *c = fopen(g_video_sess, "a");  /* ensure exists */
            if (c) fclose(c);
        }
        char cpath[PATH_BUF], cmd[PATH_BUF * 2];
        snprintf(cpath, sizeof(cpath), "%s/session/video.control", g_video_sess);
        {
            FILE *f = fopen(cpath, "w");
            if (f) { fprintf(f, "stop\n"); fclose(f); }
        }
        snprintf(cpath, sizeof(cpath), "%s/video.control", g_video_sess);
        {
            FILE *f = fopen(cpath, "w");
            if (f) { fprintf(f, "stop\n"); fclose(f); }
        }
        const char *poke = g_video_v3 && g_video_play_path[0] ? g_video_play_path : g_video_player_path;
        snprintf(cmd, sizeof(cmd), "'%s' --stop '%s' >/dev/null 2>&1", poke, g_video_sess);
        (void)system(cmd);
        snprintf(cmd, sizeof(cmd), "rm -rf '%s'", g_video_sess);
        (void)system(cmd);
    }
    if (g_video_pump_pid > 0) {
        kill(g_video_pump_pid, SIGTERM);
        video_reap();
    }
    if (g_video_player_pid > 0) {
        kill(g_video_player_pid, SIGTERM);
        video_reap();
    }
    g_video_v3 = 0;
}

static void video_start(const char *sprite_dir, const char *url) {
    video_stop_all();
    /* V3: single real-time op (libav decode + ALSA out). It resolves
     * youtube/http(s)/local itself and publishes surface.raw +
     * surface.receipt.txt into its own session dir; no pump, no ffplay
     * V2 pair. */
    if (g_video_play_path[0] && access(g_video_play_path, X_OK) == 0) {
        mkdir_p_local(g_video_sess);
        g_video_v3 = 1;
        g_video_player_pid = fork();
        if (g_video_player_pid == 0) {
            execl(g_video_play_path, g_video_play_path, url, g_video_sess, (char *)NULL);
            _exit(127);
        }
        if (g_video_player_pid < 0) { g_video_v3 = 0; g_video_player_pid = -1; return; }
        return;
    }
    /* V2 fallback: pre-extract + pump (only when the V3 op isn't built),
     * offline-specific sprite.csv 8fps path. */
    if (g_video_player_path[0] && g_video_pump_path[0] &&
        access(g_video_player_path, X_OK) == 0 && access(g_video_pump_path, X_OK) == 0) {
    } else {
        publish_status("error: video ops missing");
        return;
    }
    {
        struct stat st;
        if (stat(url, &st) != 0 || st.st_size < 100) {
            publish_status("error: video file missing");
            return;
        }
    }
    mkdir_p_local(g_video_sess);
    g_video_player_pid = fork();
    if (g_video_player_pid == 0) {
        execl(g_video_player_path, g_video_player_path, url, g_video_sess, (char *)NULL);
        _exit(127);
    }
    if (g_video_player_pid < 0) { g_video_player_pid = -1; return; }
    /* give the player a moment to create session before pump watches it */
    usleep(200000);
    g_video_pump_pid = fork();
    if (g_video_pump_pid == 0) {
        char fps[8];
        snprintf(fps, sizeof(fps), "8");
        execl(g_video_pump_path, g_video_pump_path, g_video_sess, sprite_dir, fps, (char *)NULL);
        _exit(127);
    }
    if (g_video_pump_pid < 0) g_video_pump_pid = -1;
}

static void video_start_if_page_has_video(void) {
    FILE *pf = fopen(g_page_state_path, "r");
    if (!pf) return;
    char sprite_dir[PATH_BUF] = "";
    char vurl[PATH_BUF] = "";
    char line[PATH_BUF + 512];
    while (fgets(line, sizeof(line), pf)) {
        /* VIDEO|<rel>|<url>|video */
        if (strncmp(line, "VIDEO|", 6) != 0) continue;
        char *rel = line + 6;
        char *b1 = strchr(rel, '|');
        if (!b1) continue;
        *b1 = 0;
        char *url = b1 + 1;
        char *b2 = strchr(url, '|');
        if (b2) *b2 = 0;
        if (!rel[0] || !url[0]) continue;
        snprintf(sprite_dir, sizeof(sprite_dir), "%s", rel);
        snprintf(vurl, sizeof(vurl), "%s", url);
        break;
    }
    fclose(pf);
    if (!sprite_dir[0] || !vurl[0]) { video_stop_all(); return; }
    /* V3 resolves local|http(s)|youtube itself; the V2 path stays
     * local-file-only as before. */
    char target[PATH_BUF];
    if (strncmp(vurl, "file://", 7) == 0) {
        snprintf(target, sizeof(target), "%s", vurl + 7);
    } else {
        snprintf(target, sizeof(target), "%s", vurl);
    }
    if (g_video_play_path[0] && access(g_video_play_path, X_OK) == 0) {
        video_start(sprite_dir, target);
        return;
    }
    if (strncmp(vurl, "http://", 7) == 0 || strncmp(vurl, "https://", 8) == 0) {
        video_stop_all();
        return;
    }
    video_start(sprite_dir, target);
}

#define WORKER_RECV_TIMEOUT_MS 3000   /* plan step 5: stall watchdog */

static void worker_err_tail(void);   /* defined below worker_close */
static int worker_send(const char *payload, size_t n) {
    if (g_worker_fd < 0) return 0;
    char lb[16];
    int ln = snprintf(lb, sizeof(lb), "%.6d\n", (int)n);
    if (write(g_worker_fd, lb, (size_t)ln) != ln) return 0;
    if (n && write(g_worker_fd, payload, n) != (ssize_t)n) return 0;
    return write(g_worker_fd, "\n", 1) == 1;
}

/* Commit 8 (Rung 6 slice 1): EVENT RPC — manager -> worker: EVENT\n<selector>\n<type> */
static int worker_send_event(const char *selector, const char *type) {
    if (g_worker_fd < 0) return 0;
    if (!selector || !selector[0]) return 0;
    const char *t = (type && type[0]) ? type : "click";
    char payload[4096];
    int n = snprintf(payload, sizeof(payload), "EVENT\n%s\n%s", selector, t);
    if (n < 0 || (size_t)n >= sizeof(payload)) return 0;
    return worker_send(payload, (size_t)n);
}

/* ---- curl config-file writers (no shell string) -------------------------
 * The old FETCH path built a shell command with the URL interpolated
 * between single quotes. That was already fragile and becomes a command
 * INJECTION hole the moment page-controlled headers or a POST body travel
 * over this RPC: a single quote in either would escape the quoting. curl's
 * -K config file passes every value as data instead. Mirrors cfg_put /
 * cfg_line / cfg_data in ops/nb_js_worker.c. */
static void mcfg_put(FILE *f, const char *val) {
    for (const char *p = val; *p; p++) {
        if ((unsigned char)*p < 0x20 && *p != '\t') continue;
        if (*p == '"' || *p == '\\') fputc('\\', f);
        fputc(*p, f);
    }
}
static void mcfg_line(FILE *f, const char *key, const char *val) {
    fputs(key, f); fputs(" = \"", f); mcfg_put(f, val); fputs("\"\n", f);
}
static void mcfg_data(FILE *f, const char *val) {
    fputs("data = \"", f);
    for (const char *p = val; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (c < 0x20 && c != '\t') { fputc(' ', f); continue; }  /* config is single-line */
        if (c == '"') fputs("\\\"", f);
        else if (c == '\\') fputs("\\\\", f);
        else fputc((int)c, f);
    }
    fputs("\"\n", f);
}

/* Read one newline-terminated line; returns pointer past it (or NULL). */
static const char *fetch_line(const char *p, char *out, size_t cap) {
    if (!p || !*p) return NULL;
    /* Scan to the REAL line end first, then copy at most cap-1. Stopping the
     * scan at cap-1 and returning p+n+1 would advance into the MIDDLE of an
     * over-long line instead of past it - which silently desynchronises
     * every field after it. A URL is routinely longer than a small buffer. */
    size_t n = 0;
    while (p[n] && p[n] != '\n') n++;
    size_t c = (cap > 1) ? ((n < cap - 1) ? n : cap - 1) : 0;
    memcpy(out, p, c); out[c] = '\0';
    return p[n] ? p + n + 1 : p + n;
}

/* Handle FETCH from worker (async per spec 8.2): worker asks manager to fetch.
 *
 * Wire format, extended so the protocol stops losing page-controlled data:
 *
 *   FETCH\n<id>\n<method>\n<url>\n<nreq>\n<h1>\n...\n<hN>\n\n<body>
 *   FETCHED\n<id>\n<status>\n<nresp>\n<r1>\n...\n<rM>\n\n<body>
 *
 * The previous form was FETCH\n<id>\n<method>\n<url> and
 * FETCHED\n<id>\n<status>\n<body>. It silently dropped every request
 * header and the entire request body, and could not return Set-Cookie at
 * all. Not hypothetical: that is precisely why worker_sapisid_test could
 * not deliver its Authorization: SAPISIDHASH header (fixture answered
 * sign-fail) and why worker_fetch_post_test hung with the POST body
 * stranded inside the worker.
 *
 * The manager is a TRANSPARENT PROXY here - it does no cookie handling.
 * The worker attaches jar cookies to the outgoing headers and ingests
 * Set-Cookie from the returned ones, exactly as its direct-curl path
 * already does, and both sides share one NB_COOKIES_FILE (handed over at
 * spawn, see g_curl_cookie_path). Cookie logic in two places is how jars
 * drift apart.
 *
 * Compatibility: an OLD manager trimmed the url at the first newline, so
 * fed this frame it still reads a correct URL and just ignores the tail -
 * it degrades to the old lossy behaviour instead of misparsing. An OLD
 * worker fed a new reply would take <nresp> for the body, so the worker's
 * parser treats a non-numeric field in that position as "old format".
 */
static int handle_worker_fetch(const char *payload) {
    if (!payload || strncmp(payload, "FETCH\n", 6) != 0) return 0;
    const char *p = payload + 6;
    const char *n1 = strchr(p, '\n');
    if (!n1) return 0;
    char idbuf[32]; size_t idlen = (size_t)(n1 - p);
    if (idlen >= sizeof(idbuf)) idlen = sizeof(idbuf)-1;
    memcpy(idbuf, p, idlen); idbuf[idlen] = '\0';
    const char *q = n1 + 1;
    const char *n2 = strchr(q, '\n');
    if (!n2) return 0;
    char method[16]; size_t mlen = (size_t)(n2 - q);
    if (mlen >= sizeof(method)) mlen = sizeof(method)-1;
    memcpy(method, q, mlen); method[mlen] = '\0';

    char urlbuf[2300];
    const char *cur = fetch_line(n2 + 1, urlbuf, sizeof urlbuf);

    char nb[16] = "";
    char reqhdr[16][512];
    int nreq = 0;
    if (cur && *cur) {
        cur = fetch_line(cur, nb, sizeof nb);
        int want = atoi(nb);
        if (want > 0 && want <= 16) nreq = want;
    }
    for (int i = 0; i < nreq; i++) cur = fetch_line(cur, reqhdr[i], sizeof reqhdr[i]);
    /* The frame ALWAYS carries a blank separator line between the header list
     * and the body. This used to run only when nreq > 0, so a header-less
     * request (what plain fetch(url) sends) left the separator in reqbody; it
     * then went out as `data = " "` - a GET with a one-space BODY. Measured
     * 2026-10-26: www.coinmarketcap.com/robots.txt answered 403 through the
     * manager and 200 to the byte-identical curl from a shell; the only
     * difference was that invented body. WAFs reject GET-with-body, so this
     * looked exactly like "Cloudflare blocks the browser". */
    if (cur) cur = fetch_line(cur, nb, sizeof nb);   /* blank separator */
    const char *reqbody = cur ? cur : "";
    while (*reqbody == '\n' || *reqbody == '\r' || *reqbody == ' ') reqbody++;

    char *body = NULL; size_t body_len = 0; int status = 0;
    char err[256] = "";
    /* hoisted: the response-header file is read after the fetch branch */
    char tcfg[64] = "", tbody[64] = "", thdr[64] = "", tcode[64] = "";
    if (strncmp(urlbuf, "file:", 5) == 0) {
        const char *pp = urlbuf + 5; while (*pp == '/') pp++;
        if (strncmp(pp, "localhost", 9) == 0 && pp[9] == '/') pp += 10;
        char abspath[2048]; snprintf(abspath, sizeof(abspath), "/%s", pp);
        FILE *f = fopen(abspath, "rb");
        if (f) {
            fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
            if (sz >= 0 && sz < 60000) {
                body = malloc((size_t)sz + 1);
                if (body) { body_len = fread(body, 1, (size_t)sz, f); body[body_len] = '\0'; status = 200; }
            }
            fclose(f);
        } else snprintf(err, sizeof(err), "cannot read %s", abspath);
    } else if (strncmp(urlbuf, "http:", 5) == 0 || strncmp(urlbuf, "https:", 6) == 0) {
        strcpy(tcfg,  "/tmp/mgrfetchcfg.XXXXXX");
        strcpy(tbody, "/tmp/mgrfetchbody.XXXXXX");
        strcpy(thdr,  "/tmp/mgrfetchhdr.XXXXXX");
        strcpy(tcode, "/tmp/mgrfetchcode.XXXXXX");
        int fdcfg = mkstemp(tcfg), fdb = mkstemp(tbody);
        int fdh = mkstemp(thdr), fdc = mkstemp(tcode);
        if (fdcfg >= 0 && fdb >= 0 && fdh >= 0 && fdc >= 0) {
            close(fdcfg); close(fdb); close(fdh); close(fdc);
            FILE *cf = fopen(tcfg, "w");
            if (!cf) snprintf(err, sizeof(err), "cannot write curl config");
            else {
                mcfg_line(cf, "url", urlbuf);
                /* Match the worker subresource UA (nb_worker_fetch_sync.c):
                   the initial document fetch and page JS must present one
                   coherent browser identity. The former NNEST string was a
                   conspicuous bot signal on the default QuickJS path. */
                mcfg_line(cf, "user-agent", "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36");
                mcfg_line(cf, "max-time", "8");
                mcfg_line(cf, "request", method);
                mcfg_line(cf, "output", tbody);
                mcfg_line(cf, "dump-header", thdr);
                mcfg_line(cf, "write-out", "%{http_code}");
                fputs("silent\nlocation\nfail\n", cf);
                int have_origin=0, have_referer=0, have_accept=0;
                for (int i = 0; i < nreq; i++) {
                    if (strncasecmp(reqhdr[i], "origin:", 7) == 0) have_origin=1;
                    if (strncasecmp(reqhdr[i], "referer:", 8) == 0) have_referer=1;
                    if (strncasecmp(reqhdr[i], "accept:", 7) == 0) have_accept=1;
                    mcfg_line(cf, "header", reqhdr[i]);
                }
                /* Add missing browser-like headers for Google/fetch compat. */
                if (!have_accept) mcfg_line(cf, "header", "Accept: */*");
                {
                    int have_al=0, have_sfs=0, have_sfm=0, have_sfd=0;
                    for (int i = 0; i < nreq; i++) {
                        if (strncasecmp(reqhdr[i], "accept-language:", 16) == 0) have_al=1;
                        if (strncasecmp(reqhdr[i], "sec-fetch-site:", 15) == 0) have_sfs=1;
                        if (strncasecmp(reqhdr[i], "sec-fetch-mode:", 15) == 0) have_sfm=1;
                        if (strncasecmp(reqhdr[i], "sec-fetch-dest:", 15) == 0) have_sfd=1;
                    }
                    if (!have_al) mcfg_line(cf, "header", "Accept-Language: en-US,en;q=0.9");
                    if (!have_sfs) mcfg_line(cf, "header", "Sec-Fetch-Site: same-origin");
                    if (!have_sfm) mcfg_line(cf, "header", "Sec-Fetch-Mode: cors");
                    if (!have_sfd) mcfg_line(cf, "header", "Sec-Fetch-Dest: empty");
                }
                if (!have_origin || !have_referer) {
                    char origin[512] = ""; char refhdr[1024] = ""; char orihdr[600] = "";
                    const char *s = strstr(urlbuf, "://"); s = s ? s + 3 : NULL;
                    if (s) {
                        const char *sl = strchr(s, '/'); size_t hl = sl ? (size_t)(sl - s) : strlen(s);
                        if (hl < 400) {
                            char scheme[16]="https://";
                            if (strncmp(urlbuf,"http://",7)==0) strcpy(scheme,"http://");
                            snprintf(origin,sizeof(origin),"%s%.*s", scheme, (int)hl, s);
                            snprintf(orihdr,sizeof(orihdr),"Origin: %s", origin);
                            /* Referer: use the signin page for accounts.google.com, else origin/ */
                            if (strstr(origin, "accounts.google.com"))
                                snprintf(refhdr,sizeof(refhdr),"Referer: %s/signin", origin);
                            else
                                snprintf(refhdr,sizeof(refhdr),"Referer: %s/", origin);
                            if (!have_origin) mcfg_line(cf, "header", orihdr);
                            if (!have_referer) mcfg_line(cf, "header", refhdr);
                        }
                    }
                }
                /* GET/HEAD never carry a body: a WAF treats one as bot
                 * behaviour even when the method stays GET (see the
                 * separator comment above). */
                if (*reqbody && strcasecmp(method, "GET") != 0 &&
                    strcasecmp(method, "HEAD") != 0) mcfg_data(cf, reqbody);
                fclose(cf);
                /* Only mkstemp paths and literal flags reach this string, never
                 * page data - the point of the config file. */
                char cmd[1024];
                snprintf(cmd, sizeof(cmd), "curl -sS -K '%s' > '%s' 2>/dev/null", tcfg, tcode);
                (void)!system(cmd);
                FILE *cf2 = fopen(tcode, "rb");
                char code[16] = "";
                if (cf2) {
                    size_t got = 0; int ch;
                    while (got + 1 < sizeof(code) && (ch = fgetc(cf2)) != EOF) code[got++] = (char)ch;
                    code[got] = '\0';
                    fclose(cf2);
                }
                status = atoi(code);
                FILE *bf = fopen(tbody, "rb");
                if (bf) {
                    fseek(bf, 0, SEEK_END); long sz = ftell(bf); fseek(bf, 0, SEEK_SET);
                    if (sz >= 0 && sz < 60000) {
                        body = malloc((size_t)sz + 1);
                        if (body) { body_len = fread(body, 1, (size_t)sz, bf); body[body_len] = '\0'; }
                    }
                    fclose(bf);
                }
            }
        }
        if (!body && !status) { status = 0; snprintf(err, sizeof(err), "curl failed"); }
    } else {
        snprintf(err, sizeof(err), "unsupported scheme");
    }

    /* response headers, so the worker can ingest Set-Cookie into its jar */
    char resphdr[32][512];
    int nresp = 0;
    if (thdr[0]) {
        FILE *hf = fopen(thdr, "rb");
        if (hf) {
            char line[512];
            while (nresp < 32 && fgets(line, sizeof line, hf)) {
                size_t n = strlen(line);
                while (n && (line[n-1] == '\n' || line[n-1] == '\r')) line[--n] = '\0';
                if (!n) continue;
                if (n >= sizeof resphdr[0]) n = sizeof resphdr[0] - 1;
                memcpy(resphdr[nresp], line, n + 1);
                nresp++;
            }
            fclose(hf);
        }
    }
    if (tcfg[0]) unlink(tcfg);
    if (tbody[0]) unlink(tbody);
    if (thdr[0]) unlink(thdr);
    if (tcode[0]) unlink(tcode);

    static char out[140000];
    int n = snprintf(out, sizeof out, "FETCHED\n%s\n%d\n%d", idbuf, status, nresp);
    for (int i = 0; i < nresp && n > 0 && (size_t)n < sizeof(out); i++)
        n += snprintf(out + n, sizeof out - n, "\n%s", resphdr[i]);
    if (n > 0 && (size_t)n < sizeof(out))
        n += snprintf(out + n, sizeof out - n, "\n\n%s", body ? body : (err[0] ? err : ""));
    if (n > 0 && (size_t)n < sizeof(out)) worker_send(out, (size_t)n);
    free(body);
    return 1;
}

/* One-byte pushback for the worker frame reader (2026-10-13). */
static int g_worker_pb = -1;
/* A reply pump that timed out quietly (slow drain, worker alive): its
 * STATUS frame is still coming FIFO and must be consumed before the
 * next command's reply is read, or every later reply is off by one.
 * worker_pump_reply sets it; worker_consume_pending() clears it. */
static int g_reply_pending = 0;

static int worker_recv_line_to(char *out, size_t cap, int timeout_ms) {
    if (g_worker_fd < 0) return 0;
    if (g_worker_pb < 0) {
        struct pollfd pfd = { g_worker_fd, POLLIN, 0 };
        int pr;
        for (;;) {
            pr = poll(&pfd, 1, timeout_ms);
            if (pr < 0 && errno == EINTR) continue;
            break;
        }
        if (pr == 0) return -1;  /* quiet timeout: worker may be slow, not dead */
        if (pr < 0) return 0;    /* poll error: hard fail */
    }
    char lb[16]; size_t i = 0; char c;
    for (;;) {
        if (g_worker_pb >= 0) { c = (char)g_worker_pb; g_worker_pb = -1; }
        else {
            ssize_t rr = read(g_worker_fd, &c, 1);
            if (rr < 0 && errno == EINTR) continue;
            if (rr != 1) return 0;   /* 2026-12-30: end of stream = the worker is gone. It used to read as an empty frame, and the caller retried at a full core (case nb_dead_worker). */
        }
        if (c == '\n') break;
        if (i < sizeof(lb) - 1) lb[i++] = c;
    }
    lb[i] = 0;
    long n = strtol(lb, NULL, 10);
    if (n < 0 || (size_t)n >= cap) return 0;
    size_t got = 0;
    while (got < (size_t)n) {
        ssize_t r = read(g_worker_fd, out + got, (size_t)n - got);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) return 0;
        got += (size_t)r;
    }
    out[got] = 0;
    /* Consume optional trailing '\n'. A non-blocking poll(0) can miss it
     * when payload and delimiter arrive in separate reads, leaving '\n' as
     * the next frame's length line and producing a spurious empty frame.
     * Use a short timeout; push back any non-newline byte. */
    {
        struct pollfd q = { g_worker_fd, POLLIN, 0 };
        int qr;
        for (;;) { qr = poll(&q, 1, 100); if (qr < 0 && errno == EINTR) continue; break; }
        if (qr > 0) {
            ssize_t rr2;
            for (;;) { rr2 = read(g_worker_fd, &c, 1); if (rr2 < 0 && errno == EINTR) continue; break; }
            if (rr2 == 1 && c != '\n') g_worker_pb = (unsigned char)c;
        }
    }
    if (getenv("NBW_FRAME_DEBUG")) {
        char kind[24]; size_t k = 0;
        while (out[k] && out[k] != '\n' && k + 1 < sizeof(kind)) { kind[k] = out[k]; k++; }
        kind[k] = 0;
        fprintf(stderr, "[worker] recv len=%ld kind=%.20s\n", (long)got, kind);
    }
    return 1;
}

static int worker_recv_line(char *out, size_t cap) {
    return worker_recv_line_to(out, cap, WORKER_RECV_TIMEOUT_MS);
}

/* A resident LOAD can spend a long quiet stretch evaluating one page slice
 * (the 11.9MB kevlar head alone is seconds) before its first RENDER/LIVE
 * frame; the interactive 3s watchdog would kill a healthy worker mid-LOAD.
 * The per-slice NB_EVAL_BUDGET (60s, set in worker_spawn) still bounds any
 * genuinely stuck slice, and a dead worker EOFs instantly rather than
 * timing out — so a generous LOAD quiet-budget is safe. */
#define WORKER_LOAD_QUIET_MS 90000
static int worker_pump_reply(int quiet_ms);
static void worker_consume_pending(void);

static void worker_close(void) {
    g_reply_pending = 0;
    if (g_worker_fd >= 0) { close(g_worker_fd); g_worker_fd = -1; }
    if (g_worker_pid > 0) {
        kill(g_worker_pid, SIGKILL);          /* plan step 5: no strays */
        int st; waitpid(g_worker_pid, &st, 0);
        g_worker_pid = -1;
        /* hygiene: surface whatever the worker wrote to its stderr since
         * the last close (boot WERR| lines, page errors) on OUR stderr so
         * the module log carries the cause without a post-mortem hunt. */
        worker_err_tail();
    }
}

/* Print the worker's stderr log lines that haven't been surfaced yet,
 * one per [worker]-prefixed manager-stderr line. */
static void worker_err_tail(void) {
    if (!g_worker_err_path[0]) return;
    FILE *f = fopen(g_worker_err_path, "rb");
    if (!f) return;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return; }
    long total = ftell(f);
    if (total <= g_werr_tail) { fclose(f); g_werr_tail = total; return; }
    if (fseek(f, g_werr_tail, SEEK_SET) != 0) { fclose(f); return; }
    static char buf[16384];
    size_t got = fread(buf, 1, sizeof(buf) - 1, f);
    long end = ftell(f);
    fclose(f);
    if (end > g_werr_tail) g_werr_tail = end;
    buf[got] = 0;
    char *line = buf;
    for (char *p = buf; *p; p++) {
        if (*p == '\n') {
            *p = 0;
            if (*line) fprintf(stderr, "[worker] %s\n", line);
            line = p + 1;
        }
    }
}

/* 2026-10-26: report an UNEXPECTED worker death instead of leaving a zombie
 * and a pane that silently stops updating. worker_close() - the normal path -
 * sets g_worker_pid = -1 itself, so a pid still here means the worker died on
 * its own: a hostile/oversized page script taking the process down, a fatal
 * signal, or an abort. Seen while loading Cloudflare's orchestrate/chl_page
 * challenge script on glassdoor (the worker vanished once right after
 * "resolved script URL") and reproduced deterministically with kill -SEGV:
 * the zombie sat in ps for the rest of the session, status still read "ready",
 * and every later eval reported "eval error". The next worker_load()/worker_eval()
 * spawns a fresh process; rows already merged stay on screen. */
static void worker_reap_unexpected(void) {
    if (g_worker_pid <= 0) return;
    int st = 0;
    pid_t r = waitpid(g_worker_pid, &st, WNOHANG);
    if (r != g_worker_pid) return;
    if (g_worker_fd >= 0) { close(g_worker_fd); g_worker_fd = -1; }
    g_worker_pid = -1;
    if (WIFSIGNALED(st))
        fprintf(stderr, "[worker] died unexpectedly (signal %d); respawns on the next request\n",
                WTERMSIG(st));
    else
        fprintf(stderr, "[worker] died unexpectedly (exit %d); respawns on the next request\n",
                WIFEXITED(st) ? WEXITSTATUS(st) : st);
    publish_status("script aborted - partial page");
    worker_err_tail();
}

/* Spawn the worker on first need. Child keeps socketpair end as stdin/stdout. */
static void worker_spawn(void) {
    if (g_worker_fd >= 0) {
        /* Reap any zombie worker process first. */
        if (g_worker_pid > 0) {
            int status;
            pid_t r = waitpid(g_worker_pid, &status, WNOHANG);
            if (r == g_worker_pid) {
                /* Worker exited, clean up */
                if (g_worker_fd >= 0) { close(g_worker_fd); g_worker_fd = -1; }
                g_worker_pid = -1;
            } else if (r == 0) {
                /* Worker still alive */
                return;
            } else if (r < 0 && errno == ECHILD) {
                /* No such child, clean up */
                if (g_worker_fd >= 0) { close(g_worker_fd); g_worker_fd = -1; }
                g_worker_pid = -1;
            } else {
                return;  /* Worker is alive, fd is valid */
            }
        } else {
            return;  /* Worker is alive, fd is valid */
        }
    }
    if (!g_js_worker_path[0]) return;
    FILE *probe = fopen(g_js_worker_path, "r");
    if (!probe) return;
    fclose(probe);

    int sv[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) != 0) return;
    pid_t pid = fork();
    if (pid == 0) {
        dup2(sv[1], STDIN_FILENO);
        dup2(sv[1], STDOUT_FILENO);
        close(sv[0]); close(sv[1]);
        /* hygiene: worker stderr → per-house log (append). The worker's
         * WERR| boot lines / page errors land here and are surfaced on
         * our stderr by worker_err_tail() when the worker closes. */
        int er = open(g_worker_err_path, O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (er >= 0) { dup2(er, STDERR_FILENO); close(er); }
        /* rung-6 slice 2: hand the worker its own cookie jar under this
         * house's #.desktop, so cross-LOAD cookies persist per browser
         * (not the shared ~/.config/nbjs/ fallback). */
        char jar[PATH_BUF];
        snprintf(jar, sizeof(jar), "%s/#.desktop/nb_cookies.txt", g_house);
        setenv("NB_COOKIES_FILE", jar, 1);
        snprintf(jar, sizeof(jar), "%s/#.desktop/nb_localstorage.txt", g_house);
        setenv("NB_LOCALSTORAGE_FILE", jar, 1);
        /* 2026-12-30: localStorage per origin, in a private folder that ignores itself in git (it will hold sign-in tokens) */
        snprintf(jar, sizeof(jar), "%s/#.desktop/nb_private/storage", g_house);
        setenv("NB_STORAGE_DIR", jar, 1);
        snprintf(jar, sizeof(jar), "%s/#.desktop/nb_curl_cookies.txt", g_house);
        setenv("NB_CURL_COOKIES_FILE", jar, 1);
        /* devtools console EVAL: the worker streams console.* lines (and
         * the eval> result lines) into this capture file; the projection
         * renders its tail into the [console] panel. Append-mode on the
         * worker side keeps history across respawns. */
        char con[PATH_BUF];
        snprintf(con, sizeof(con), "%s/#.desktop/network_browser_console.txt", g_house);
        setenv("NBW_CONSOLE", con, 1);
        /* row-31 live incident (2026-09-19): the resident worker's page-slice
         * budget defaults to EVAL_BUDGET_SEC=2s; the real 10.8MB kevlar head
         * occasionally crosses it, sigalrm() _exit()s the whole worker
         * mid-LOAD, and the manager is left with a dead worker — static rows
         * merge, then "eval" reports "no page loaded". The one-shot row-31
         * path already overrides NB_EVAL_BUDGET for the same bundle; give the
         * RESIDENT browser a generous-but-bounded per-slice ceiling too. */
        /* An explicit NB_EVAL_BUDGET from the launcher wins: a test needs to
         * shrink the window to prove the watchdog path in seconds instead of
         * waiting a full minute. The 60s default stands for the reason above. */
        if (!getenv("NB_EVAL_BUDGET")) setenv("NB_EVAL_BUDGET", "60", 1);
        execl(g_js_worker_path, g_js_worker_path, (char *)NULL);
        _exit(127);
    }
    if (pid < 0) { close(sv[0]); close(sv[1]); return; }
    close(sv[1]);
    g_worker_fd = sv[0];
    g_worker_pid = pid;
}

/* ---- push protocol, forward declarations ---------------------------------
 * The full explanation lives with drain_worker_push() below; worker_load()
 * arms the worker's tick loop, so it needs these names first. */
static void worker_tick_arm(int cap_ms);   /* defined below */
static int g_tick_armed;             /* we asked the worker to tick */
static char g_push_buf[262144];

/* How long the manager is willing to wait on the worker fd for a pushed
 * frame. A page ticking faster than this still renders correctly, just no
 * smoother: the drain coalesces to the newest frame it can read. */
#define NB_TICK_CAP_MS 250

/* Ask the worker to run a page. Reads the optional RENDER frame (step 4)
 * into g_worker_render[] then the STATUS frame. Returns 1 on "STATUS ok". */
static int worker_load(const char *js_path, const char *dom_path,
                       const char *href, const char *title,
                       const char *css_path,
                       const char *method, const char *post_body,
                       const char *multipart_spec) {
    fprintf(stderr, "DEBUG MANAGER: worker_load called with href='%s' method='%s'\n", href ? href : "NULL", method ? method : "GET");
    worker_spawn();
    if (g_worker_fd < 0) return 0;
    worker_consume_pending();
    /* Fields: js/dom/href/title/css/viewport_w/viewport_h/gutter/method/post_body.
     * method/post_body are optional (GET when empty) for browser-owned POST. */
    double pane_w = read_pane_width();
    double pane_h = read_pane_height();
    double pane_row_h = read_pane_row_h();
    int pane_g = -1;
    if (g_pane_geom_path[0]) {
        FILE *gf = fopen(g_pane_geom_path, "rb");
        if (gf) {
            char gl[256];
            while (fgets(gl, sizeof(gl), gf)) {
                const char *k = strstr(gl, "content_gutter=");
                if (k && (k == gl || k[-1] == '\n')) { pane_g = atoi(k + strlen("content_gutter=")); break; }
            }
            fclose(gf);
        }
    }
    const char *meth = (method && method[0]) ? method : "GET";
    const char *pbody = post_body ? post_body : "";
    const char *mspec = multipart_spec ? multipart_spec : "";
    size_t pcap = 8192 + strlen(pbody) + strlen(mspec) + 512;
    char *payload = (char *)malloc(pcap);
    if (!payload) { worker_close(); return 0; }
    int n = snprintf(payload, pcap, "LOAD\n%s\n%s\n%s\n%s\n%s\n%d\n%d\n%d\n%s\n%s\n%s\n%d",
                     js_path ? js_path : "", dom_path ? dom_path : "",
                     href ? href : "", title ? title : "",
                     css_path ? css_path : "", (int)(pane_w > 0 ? pane_w : 0),
                     (int)(pane_h > 0 ? pane_h : 0), pane_g,
                     meth, pbody, mspec, (int)(pane_row_h > 0 ? pane_row_h : 0));
    if (n < 0 || (size_t)n >= pcap) { free(payload); worker_close(); return 0; }
    int sent = worker_send(payload, (size_t)n);
    free(payload);
    if (!sent) { worker_close(); return 0; }

    g_worker_render[0] = 0;
    g_pending_nav_kind[0] = 0; g_pending_nav_url[0] = 0; g_pending_nav_count = 1;
    time_t t_load_start = time(NULL);
#define NB_LOAD_WALL_MAX_S 180   /* raised 2026-12-11: Polymer-class apps (youtube.com) need minutes of unoptimized-JS registration on this engine; 45s aborted them mid-boot to a partial page. LIVE beats keep the wait honest. */
    char resp[262144];
    for (;;) {
        if (worker_recv_line_to(resp, sizeof(resp), WORKER_LOAD_QUIET_MS) != 1) { worker_close(); return 0; }
        /* REAL FIX 2026-10-05: YouTube-class pages evaluate dozens of
         * module-graph slices, each under the 60s per-slice budget - so
         * LOAD itself could quietly burn multiple minutes at
         * Status: loading. Give up after a real wall-clock cap and fall
         * back to the static DOM every browser already produced. */
        if ((time_t)time(NULL) - t_load_start > NB_LOAD_WALL_MAX_S) {
            worker_close();
            return 0;
        }
        if (strncmp(resp, "LIVE|", 5) == 0) continue;   /* drain keepalive */
        if (strncmp(resp, "FETCH\n", 6) == 0) {
            handle_worker_fetch(resp);
            continue;
        }
        if (strncmp(resp, "RENDER\n", 7) == 0) {
            size_t rn = strlen(resp + 7);
            if (rn + 1 < sizeof(g_worker_render))
                memcpy(g_worker_render, resp + 7, rn + 1);
            continue;   /* wait for STATUS next */
        }
        if (strncmp(resp, "NAV\n", 4) == 0) {
            /* rung-6 slice 2: NAV\n<kind>\n<url-or-count>\n — the page asked
             * to navigate (history.forward() etc. or location.assign()).
             * Stash it; the main loop runs it through the same do_fetch /
             * back/forward stacks as a go:/back: request. */
            char *f1 = resp + 4;
            char *n1 = strchr(f1, '\n');
            if (n1) {
                size_t l = (size_t)(n1 - f1);
                if (l >= sizeof(g_pending_nav_kind)) l = sizeof(g_pending_nav_kind) - 1;
                memcpy(g_pending_nav_kind, f1, l);
                g_pending_nav_kind[l] = 0;
                if (n1[1]) {
                    char v[PATH_BUF];
                    size_t vl = strlen(n1 + 1);
                    if (vl >= sizeof(v)) vl = sizeof(v) - 1;
                    memcpy(v, n1 + 1, vl);
                    v[vl] = 0;
                    char *nl = strchr(v, '\n');
                    if (nl) *nl = 0;
                    if (strcmp(g_pending_nav_kind, "BACK") == 0 ||
                        strcmp(g_pending_nav_kind, "FORWARD") == 0) {
                        g_pending_nav_count = atoi(v);
                    } else {
                        snprintf(g_pending_nav_url, sizeof(g_pending_nav_url), "%s", v);
                    }
                }
            }
            continue;   /* keep reading until STATUS */
        }
        /* hygiene: worker-side JS/boot diagnostics (ERROR| rows) go to the
         * module log too, and don't abort the STATUS read mid-frame. */
        if (strncmp(resp, "ERROR|", 6) == 0) {
            fprintf(stderr, "[worker] %s\n", resp);
            continue;
        }
        if (resp[0] == '\0') { fprintf(stderr, "[worker] ignored empty frame\n"); continue; } /* ignore empty frame */
        int ok = strncmp(resp, "STATUS ok", 9) == 0;
        if (ok && !g_tick_armed) {
            /* LOAD left the page's timers pending in the resident worker.
             * Arm the tick loop so they KEEP running after this returns -
             * and only now, because drain_worker_push() is already in the
             * main loop. Arming without a drain would leave the worker
             * writing into a socketpair nobody reads, which wedges it
             * mid-tick AND mid-LOAD. */
            worker_tick_arm(NB_TICK_CAP_MS);
        }
        if (!ok && strncmp(resp, "STATUS ", 7) == 0) {
            fprintf(stderr,"[worker-load] status err: %.60s\n", resp);
            return 0;
        }
        if (ok) return 1;
        fprintf(stderr, "[worker] ignored unknown frame: %.40s\n", resp);
        /* Unknown non-status frame: ignore and keep waiting. */
    }
}

/* devtools console EVAL: run <js> against the resident page heap. The
 * worker echoes source/result into the NBW_CONSOLE capture (the manager's
 * write_ui_projection renders its tail into the [console] panel), re-emits
 * RENDER rows (overlaid onto page.state.txt via merge_render_rows) and
 * stashes any NAV the snippet triggered (consumed next main-loop tick,
 * same as a page-triggered NAV). Returns 1 on "STATUS ok". */
static int worker_pump_reply(int quiet_ms);

static int worker_eval(const char *js) {
    worker_spawn();
    if (g_worker_fd < 0) { publish_status("error: no worker"); return 0; }
    worker_consume_pending();
    char payload[8192];
    int n = snprintf(payload, sizeof(payload), "EVAL\n%s", js ? js : "");
    if (!worker_send(payload, (size_t)n)) { worker_close(); return 0; }
    return worker_pump_reply(WORKER_LOAD_QUIET_MS);
}

static int worker_scroll(int dy) {
    worker_spawn();
    if (g_worker_fd < 0) { publish_status("error: no worker"); return 0; }
    worker_consume_pending();
    char payload[64];
    int n = snprintf(payload, sizeof(payload), "SCROLL\n%d", dy);
    if (!worker_send(payload, (size_t)n)) { worker_close(); return 0; }
    return worker_pump_reply(WORKER_LOAD_QUIET_MS);
}

static int worker_key(const char *key) {
    worker_spawn();
    if (g_worker_fd < 0) { publish_status("error: no worker"); return 0; }
    worker_consume_pending();
    char payload[256];
    int n = snprintf(payload, sizeof(payload), "KEY\n%s", key ? key : "");
    if (!worker_send(payload, (size_t)n)) { worker_close(); return 0; }
    return worker_pump_reply(WORKER_LOAD_QUIET_MS);
}

static int worker_type(const char *txt) {
    worker_spawn();
    if (g_worker_fd < 0) { publish_status("error: no worker"); return 0; }
    worker_consume_pending();
    char payload[4096];
    int n = snprintf(payload, sizeof(payload), "TYPE\n%s", txt ? txt : "");
    if (!worker_send(payload, (size_t)n)) { worker_close(); return 0; }
    return worker_pump_reply(WORKER_LOAD_QUIET_MS);
}

/* Field-commit sync (2026-12-13): cli_io commits append name<TAB>value
 * to network_browser_fields.txt (nb_write_field.sh), but JS-driven
 * pages read the DOM input's value, not the file. Watch the file in
 * the idle loop and mirror each new commit into the worker DOM (set
 * value + input/change events), so typed values reach page handlers
 * (accounts.google.com's identifier field was untypable end-to-end
 * before this). */
static void js_escape_sq(const char *in, char *out, size_t cap) {
    size_t o = 0;
    for (const char *p = in; *p && o + 2 < cap; p++) {
        if (*p == '\\' || *p == '\'') out[o++] = '\\';
        else if (*p == '\n') { out[o++] = ' '; continue; }
        else if (*p == '\r') { continue; }
        out[o++] = *p;
    }
    out[o] = 0;
}
static long g_fields_seen = 0;
static void field_sync_poll(void) {
    if (g_worker_fd < 0 || g_worker_pid <= 0) return;
    char path[PATH_BUF];
    snprintf(path, sizeof(path), "%s/#.desktop/network_browser_fields.txt", g_house);
    struct stat st;
    if (stat(path, &st) != 0) { g_fields_seen = 0; return; }
    if ((long)st.st_size < g_fields_seen) g_fields_seen = 0; /* cleared on fetch */
    if ((long)st.st_size == g_fields_seen) return;
    FILE *f = fopen(path, "r");
    if (!f) return;
    fseek(f, g_fields_seen, SEEK_SET);
    char pending[16][2048];
    int np = 0;
    char line[2048];
    while (fgets(line, sizeof(line), f)) {
        size_t L = strlen(line);
        while (L > 0 && (line[L-1] == '\n' || line[L-1] == '\r')) line[--L] = 0;
        if (line[0] && np < 16) snprintf(pending[np++], sizeof(pending[0]), "%s", line);
    }
    g_fields_seen = (long)ftell(f);
    fclose(f);
    for (int i = 0; i < np; i++) {
        char *tab = strchr(pending[i], '\t');
        if (!tab) continue;
        *tab = 0;
        char nesc[600], vesc[1800];
        js_escape_sq(pending[i], nesc, sizeof(nesc));
        js_escape_sq(tab + 1, vesc, sizeof(vesc));
        char js[8192];
        /* The commit arrives here because the user pressed Enter in
         * the cli_io row, so replay the full Enter gesture into the
         * page: value + input/change, THEN keydown/keyup Enter.
         * Without the key events a page that advances on Enter (not
         * just on Next click - accounts.google.com's identifier)
         * never sees the gesture and stays put (owner, 2026-12-13:
         * "should have advanced from input enter being pressed"). */
        snprintf(js, sizeof(js),
            "(function(){var e=document.querySelector('input[name=\"%s\"],textarea[name=\"%s\"]');"
            "if(e){e.focus();var p=e.tagName==='TEXTAREA'?HTMLTextAreaElement.prototype:HTMLInputElement.prototype;"
            "var d=Object.getOwnPropertyDescriptor(p,'value');if(d&&d.set){d.set.call(e,'%s');}else{e.value='%s';}"
            "try{e.dispatchEvent(new InputEvent('input',{bubbles:true,inputType:'insertText',data:'%s'}));}"
            "catch(_e){e.dispatchEvent(new Event('input',{bubbles:true}));}"
            "e.dispatchEvent(new Event('change',{bubbles:true}));"
            "e.dispatchEvent(new KeyboardEvent('keydown',{key:'Enter',code:'Enter',keyCode:13,which:13,bubbles:true,cancelable:true}));"
            "e.dispatchEvent(new KeyboardEvent('keyup',{key:'Enter',code:'Enter',keyCode:13,which:13,bubbles:true,cancelable:true}));}})()",
            nesc, nesc, vesc, vesc, vesc);
        (void)worker_eval(js);
    }
}

/* Dispatch a real DOM event on the worker (EVENT|<selector>|<type>) and wait
 * for its reply, so the RENDER rows captured here are the POST-event ones.
 * worker_send_event() only writes the request; without this pump the caller
 * would merge the previous page's rows and the click would look like a no-op. */
static int worker_event(const char *selector, const char *type, const char *value) {
    worker_spawn();
    if (g_worker_fd < 0) { publish_status("error: no worker"); return 0; }
    worker_consume_pending();
    /* Browser-owned chrome worker: if current page wasn't loaded in this worker,
     * promote by loading it first so EVENT has a live page. */
    if (g_browser_worker && g_current_url[0] &&
        (strncmp(g_current_url, "http://", 7) == 0 || strncmp(g_current_url, "https://", 8) == 0) &&
        strcmp(g_browser_worker_loaded_url, g_current_url) != 0) {
        fprintf(stderr, "[browser-worker] promote for event url=%s\n", g_current_url);
        g_worker_render[0] = 0;
        if (!worker_load(g_js_script_path, g_tmp_dom_path, g_current_url, "Loading...", g_js_style_path, g_post_body[0] ? "POST" : "GET", g_post_body, g_multipart)) {
            publish_status("event: browser-worker promote failed");
            return 0;
        }
        (void)merge_render_rows();
        snprintf(g_browser_worker_loaded_url, sizeof(g_browser_worker_loaded_url), "%s", g_current_url);
    }
    char payload[8192];
    int n;
    if (value && *value)
        n = snprintf(payload, sizeof(payload), "EVENT\n%s\n%s\n%s",
                     selector ? selector : "", type && *type ? type : "click", value);
    else
        n = snprintf(payload, sizeof(payload), "EVENT\n%s\n%s",
                     selector ? selector : "", type && *type ? type : "click");
    if (n < 0 || (size_t)n >= sizeof(payload)) return 0;
    if (!worker_send(payload, (size_t)n)) { worker_close(); return 0; }
    return worker_pump_reply(WORKER_LOAD_QUIET_MS);
}

static int worker_pump_reply(int quiet_ms) {
    char resp[262144];
    for (;;) {
        /* A console command can run the page's own handlers (input/click),
         * which may then drain a long quiet stretch — same generous budget
         * as LOAD. A dead worker still EOFs immediately. */
        /* Quiet timeout is NOT death: a slow post-click drain (sync
         * fetches + module executes inside cmd_eval's job drain) can
         * legitimately exceed the budget. Killing the worker there
         * threw away the live page (measured on accounts.google.com,
         * 2026-12-13). Mark the reply pending (FIFO consume next time)
         * and report slow (2); hard fail (EOF/error) still closes. */
        int rr = worker_recv_line_to(resp, sizeof(resp), WORKER_LOAD_QUIET_MS);
        if (rr < 0) { g_reply_pending = 1; return 2; }
        if (rr == 0) { worker_close(); return 0; }
        if (strncmp(resp, "LIVE|", 5) == 0) continue;   /* drain keepalive */
        if (strncmp(resp, "FETCH\n", 6) == 0) {
            handle_worker_fetch(resp);
            continue;
        }
        if (strncmp(resp, "RENDER\n", 7) == 0) {
            size_t rn = strlen(resp + 7);
            if (rn + 1 < sizeof(g_worker_render))
                memcpy(g_worker_render, resp + 7, rn + 1);
            continue;   /* wait for STATUS next */
        }
        if (strncmp(resp, "NAV\n", 4) == 0) {
            char *f1 = resp + 4;
            char *n1 = strchr(f1, '\n');
            if (n1) {
                size_t l = (size_t)(n1 - f1);
                if (l >= sizeof(g_pending_nav_kind)) l = sizeof(g_pending_nav_kind) - 1;
                memcpy(g_pending_nav_kind, f1, l);
                g_pending_nav_kind[l] = 0;
                if (n1[1]) {
                    char v[PATH_BUF];
                    size_t vl = strlen(n1 + 1);
                    if (vl >= sizeof(v)) vl = sizeof(v) - 1;
                    memcpy(v, n1 + 1, vl);
                    v[vl] = 0;
                    char *nl = strchr(v, '\n');
                    if (nl) *nl = 0;
                    if (strcmp(g_pending_nav_kind, "BACK") == 0 ||
                        strcmp(g_pending_nav_kind, "FORWARD") == 0) {
                        g_pending_nav_count = atoi(v);
                    } else {
                        snprintf(g_pending_nav_url, sizeof(g_pending_nav_url), "%s", v);
                    }
                }
            }
            continue;
        }
        if (strncmp(resp, "ERROR|", 6) == 0) {
            fprintf(stderr, "[worker] %s\n", resp);
            continue;
        }
        return strncmp(resp, "STATUS ok", 9) == 0;
    }
}

/* Consume a slow reply left pending by an earlier pump timeout, so the
 * next command's STATUS is the one read. No-op when nothing is pending. */
static void worker_consume_pending(void) {
    if (!g_reply_pending) return;
    g_reply_pending = 0;
    (void)worker_pump_reply(0);
}

/* ---- push protocol: frames the worker sends with nobody asking -------
 *
 * The worker arms its tick loop only when told (TICK\n<ms>), and once
 * armed it PUSHES a RENDER frame every time the page's own timers change
 * the DOM. Until now this file only ever read that fd while waiting for
 * the answer to a request, so those pushes had nowhere to go.
 *
 * Draining is not optional once TICK is armed: it is a socketpair, and a
 * worker blocked writing into a full one is a worker that stops ticking
 * AND stops answering the next LOAD. Arming and draining therefore land
 * in the same change - there is no window where the worker is told to
 * push and nobody is listening.
 */

static void drain_worker_push(void) {
    if (g_worker_fd < 0 || !g_tick_armed) return;
    struct pollfd p = { g_worker_fd, POLLIN, 0 };
    if (poll(&p, 1, 0) <= 0) return;           /* nothing pushed */
    int merged = 0;
    for (;;) {
        if (worker_recv_line_to(g_push_buf, sizeof(g_push_buf), 0) != 1) break;
        if (strncmp(g_push_buf, "RENDER\n", 7) == 0) {
            size_t rn = strlen(g_push_buf + 7);
            if (rn + 1 < sizeof(g_worker_render)) {
                memcpy(g_worker_render, g_push_buf + 7, rn + 1);
                merged = 1;
            }
            continue;
        }
        if (strncmp(g_push_buf, "NAV|", 4) == 0 ||
            strncmp(g_push_buf, "ERROR|", 6) == 0 ||
            strncmp(g_push_buf, "LIVE|", 5) == 0) {
            if (strncmp(g_push_buf, "ERROR|", 6) != 0)
                fprintf(stderr, "[worker] %s\n", g_push_buf);
            continue;
        }
        /* STATUS or anything unexpected while idle: stop rather than
         * guess, and leave the frame for the next request to read. */
        break;
    }
    if (merged && merge_render_rows()) write_chtpm_projection();
}

static void worker_tick_arm(int cap_ms) {
    char cmd[32];
    if (g_worker_fd < 0) return;
    snprintf(cmd, sizeof(cmd), "TICK\n%d\n", cap_ms);
    if (worker_send(cmd, strlen(cmd))) g_tick_armed = 1;
}

static void worker_quit(void) {
    if (g_worker_fd >= 0) {
        worker_send("QUIT", 4);
        worker_close();
    }
}

static void run_page_scripts(const char *html, const char *url, const char *title) {
    if (!g_js_worker_path[0]) return;
    FILE *probe = fopen(g_js_worker_path, "r");
    if (!probe) return;
    fclose(probe);

    FILE *js = fopen(g_js_script_path, "w");
    if (!js) return;
    int n = 0;
    collect_scripts(html, url, js, &n);
    fclose(js);
    if (n <= 0) return;

    /* rung 7: ship the page's CSS to the worker (empty file = no rules,
     * the worker's nb_css_parse degrades gracefully). */
    FILE *sf = fopen(g_js_style_path, "w");
    if (sf) {
        collect_styles(html, url, sf);
        fclose(sf);
    }
    /* NB-JS worker authoritative: LOAD the page into the resident worker
     * and, when it reports RENDER rows, overlay them onto page.state.txt
     * (document.title=, el.textContent=, appendChild, ...). The legacy
     * one-shot nb_js_eval effects path is gone — the worker is the single
     * DOM writer. A worker that fails leaves the static DOM in place. */
    if (!worker_load(g_js_script_path, g_tmp_dom_path, url, title, g_js_style_path, g_post_body[0] ? "POST" : "GET", g_post_body, g_multipart) &&
        g_worker_pid <= 0) {
        /* The worker is GONE (worker_load closed it), not merely reporting
         * "STATUS err" from a live one. Until 2026-10-26 this failure was
         * discarded: the pane kept saying "loading" forever, evals answered
         * "eval error", and nothing named the cause. The static DOM plus any
         * RENDER rows already received are still merged below; only the
         * status changes, so the user sees an honest partial page. */
        fprintf(stderr, "[worker] LOAD did not finish: page scripts aborted; "
                        "static DOM kept, worker respawns on the next request\n");
        publish_status("script aborted - partial page");
    }
    (void)merge_render_rows();
}


static char g_back_path[PATH_BUF];
static char g_forward_path[PATH_BUF];
static char g_visit_log_path[PATH_BUF];
static char g_fetch_pid_path[PATH_BUF];
static char g_bookmark_path[PATH_BUF];
static char g_tabs_path[PATH_BUF];
static char g_tabs_root[PATH_BUF];
#define MAX_TABS 8
typedef struct {
    char url[PATH_BUF];
    char title[512];
} TabRec;
static TabRec g_tabs[MAX_TABS];
static int g_tab_count = 0;
static int g_tab_current = 0;

static void stack_push(const char *path, const char *url) {
    if (!path || !url || !url[0]) return;
    FILE *f = fopen(path, "a");
    if (!f) return;
    fprintf(f, "%s\n", url);
    fclose(f);
}

static int stack_pop(const char *path, char *out, size_t outsz) {
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char lines[256][PATH_BUF];
    int n = 0;
    while (n < 256 && fgets(lines[n], PATH_BUF, f)) {
        size_t L = strlen(lines[n]);
        while (L > 0 && (lines[n][L-1]=='\n' || lines[n][L-1]=='\r')) lines[n][--L] = 0;
        if (lines[n][0]) n++;
    }
    fclose(f);
    if (n < 1) return 0;
    snprintf(out, outsz, "%s", lines[n-1]);
    FILE *w = fopen(path, "w");
    if (w) {
        for (int i = 0; i < n-1; i++) fprintf(w, "%s\n", lines[i]);
        fclose(w);
    }
    return 1;
}

static void stack_clear(const char *path) {
    FILE *f = fopen(path, "w");
    if (f) fclose(f);
}

/* Sidebar visit log: append-only. Back/Forward never truncate this file. */
static void visit_log_append(const char *url) {
    if (!url || !url[0]) return;
    FILE *f = fopen(g_visit_log_path, "a");
    if (!f) return;
    fprintf(f, "%s\n", url);
    fclose(f);
    /* REAL FIX 2026-10-09 (live root-caused: sidebar frozen on ancient
     * history while new visits vanished): this file grew unboundedly,
     * but both readers take only the FIRST 256 lines - oldest-first -
     * so past 256 entries every new visit was stored yet never shown.
     * Trim to the newest 256 on append (cheap: ~25KB file): the readers
     * then always see everything, and the newest-relative delhist index
     * math is untouched (trimming oldest shifts nothing it addresses).
     * Back/forward stacks live in separate files, unaffected. */
    {
        FILE *rf = fopen(g_visit_log_path, "r");
        long nlines = 0;
        if (rf) {
            int ch;
            int last_nl = 1;
            while ((ch = fgetc(rf)) != EOF) {
                if (ch == '\n') { nlines++; last_nl = 1; }
                else last_nl = 0;
            }
            if (!last_nl) nlines++;
            fclose(rf);
        }
        if (nlines > 256) {
            long skip = nlines - 256;
            rf = fopen(g_visit_log_path, "r");
            if (rf) {
                char tmp[PATH_BUF];
                FILE *wf = NULL;
                snprintf(tmp, sizeof(tmp), "%s.trim", g_visit_log_path);
                wf = fopen(tmp, "w");
                if (wf) {
                    char line[PATH_BUF + 512];
                    while (fgets(line, sizeof(line), rf)) {
                        if (skip > 0) { skip--; continue; }
                        fputs(line, wf);
                    }
                    fclose(wf);
                    rename(tmp, g_visit_log_path);
                }
                fclose(rf);
            }
        }
    }
}

static void copy_file_if_missing(const char *src, const char *dst) {
    struct stat st;
    if (stat(dst, &st) == 0) return;
    FILE *in = fopen(src, "r");
    if (!in) return;
    FILE *out = fopen(dst, "w");
    if (!out) { fclose(in); return; }
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
        fwrite(buf, 1, n, out);
    fclose(in);
    fclose(out);
}


static int copy_file(const char *src, const char *dst) {
    FILE *in = fopen(src, "rb");
    if (!in) return 0;
    char tmp[PATH_BUF];
    FILE *out = atomic_open(dst, tmp, sizeof(tmp));
    if (!out) { fclose(in); return 0; }
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
        fwrite(buf, 1, n, out);
    fclose(in);
    fclose(out);
    atomic_commit(dst, tmp);
    return 1;
}

static void pipe_sanitize(char *s) {
    if (!s) return;
    for (; *s; s++) if (*s == '|') *s = ' ';
}

static void write_blank_page_state(void) {
    char tmp[PATH_BUF];
    FILE *f = atomic_open(g_page_state_path, tmp, sizeof(tmp));
    if (!f) return;
    fprintf(f, "URL|\nTITLE|Network Browser\nTEXT|Ready - enter a URL above\n");
    fclose(f);
    atomic_commit(g_page_state_path, tmp);
}

static void tab_paths(int idx, char *dir, size_t dirsz, char *state, size_t statesz, char *urlp, size_t urlsz) {
    snprintf(dir, dirsz, "%s/%d", g_tabs_root, idx);
    if (state) snprintf(state, statesz, "%s/page.state.txt", dir);
    if (urlp) snprintf(urlp, urlsz, "%s/url.txt", dir);
}
/* Per-tab chrome screenshot path: nb_tabs/<current>/nb_chrome_shot.png.
 * The old single /tmp/nb_chrome_shot.png collided across tabs (two
 * browser-owned tabs overwrote each other's shot). */
static void nb_shot_path(char *out, size_t cap) {
    char dir[PATH_BUF];
    tab_paths(g_tab_current, dir, sizeof(dir), NULL, 0, NULL, 0);
    mkdir_p_local(dir);
    snprintf(out, cap, "%s/nb_chrome_shot.png", dir);
}

static void tab_save_snapshot(int idx) {
    if (idx < 0 || idx >= MAX_TABS) return;
    char dir[PATH_BUF], state[PATH_BUF], urlp[PATH_BUF];
    tab_paths(idx, dir, sizeof(dir), state, sizeof(state), urlp, sizeof(urlp));
    mkdir_p_local(dir);
    copy_file(g_page_state_path, state);
    FILE *uf = fopen(urlp, "w");
    if (uf) {
        const char *u = (idx < g_tab_count && g_tabs[idx].url[0]) ? g_tabs[idx].url : g_current_url;
        fprintf(uf, "%s\n", u);
        fclose(uf);
    }
}

static void tab_snapshot_clear(int idx) {
    char dir[PATH_BUF], state[PATH_BUF], urlp[PATH_BUF];
    tab_paths(idx, dir, sizeof(dir), state, sizeof(state), urlp, sizeof(urlp));
    unlink(state);
    unlink(urlp);
    rmdir(dir);
}

static void tab_copy_snapshot(int src, int dst) {
    if (src == dst) return;
    char sdir[PATH_BUF], sstate[PATH_BUF], surl[PATH_BUF];
    char ddir[PATH_BUF], dstate[PATH_BUF], durl[PATH_BUF];
    tab_paths(src, sdir, sizeof(sdir), sstate, sizeof(sstate), surl, sizeof(surl));
    tab_paths(dst, ddir, sizeof(ddir), dstate, sizeof(dstate), durl, sizeof(durl));
    mkdir_p_local(ddir);
    copy_file(sstate, dstate);
    copy_file(surl, durl);
}

static int tab_load_snapshot(int idx) {
    char dir[PATH_BUF], state[PATH_BUF], urlp[PATH_BUF];
    tab_paths(idx, dir, sizeof(dir), state, sizeof(state), urlp, sizeof(urlp));
    struct stat st;
    int have = (stat(state, &st) == 0);
    if (have) copy_file(state, g_page_state_path);
    g_current_url[0] = 0;
    if (idx >= 0 && idx < g_tab_count && g_tabs[idx].url[0])
        snprintf(g_current_url, sizeof(g_current_url), "%s", g_tabs[idx].url);
    FILE *uf = fopen(urlp, "r");
    if (uf) {
        char line[PATH_BUF];
        if (fgets(line, sizeof(line), uf)) {
            size_t L = strlen(line);
            while (L > 0 && (line[L-1]=='\n' || line[L-1]=='\r')) line[--L] = 0;
            if (line[0]) snprintf(g_current_url, sizeof(g_current_url), "%s", line);
        }
        fclose(uf);
    }
    return have;
}

static void tabs_write(void) {
    char tmp[PATH_BUF];
    FILE *f = atomic_open(g_tabs_path, tmp, sizeof(tmp));
    if (!f) return;
    int i;
    for (i = 0; i < g_tab_count; i++) {
        char url[PATH_BUF], title[512];
        snprintf(url, sizeof(url), "%s", g_tabs[i].url);
        snprintf(title, sizeof(title), "%s", g_tabs[i].title[0] ? g_tabs[i].title : "Network Browser");
        pipe_sanitize(url);
        pipe_sanitize(title);
        fprintf(f, "TAB | %d | %s | %s | %s\n",
                i, url, title, (i == g_tab_current) ? "current" : "");
    }
    fclose(f);
    atomic_commit(g_tabs_path, tmp);
}

static void tabs_default_one(void) {
    memset(g_tabs, 0, sizeof(g_tabs));
    g_tab_count = 1;
    g_tab_current = 0;
    g_tabs[0].url[0] = 0;
    snprintf(g_tabs[0].title, sizeof(g_tabs[0].title), "Network Browser");
    tabs_write();
}

static void tabs_load(void);

/* On start: if tabs.txt exists, show the CURRENT tab snapshot (URL/TITLE/TEXT)
 * without fetching. Never overwrite live page.state / tabs / snapshots with
 * the blank Ready page. First run (no tabs.txt) still opens one blank tab. */
static void session_restore_on_start(void) {
    struct stat st_tabs, st_page, st_snap;
    int have_tabs = (stat(g_tabs_path, &st_tabs) == 0 && st_tabs.st_size > 0);
    int have_page = (stat(g_page_state_path, &st_page) == 0 && st_page.st_size > 0);
    char dir[PATH_BUF], state[PATH_BUF];

    tabs_load();
    tab_paths(g_tab_current, dir, sizeof(dir), state, sizeof(state), NULL, 0);
    int have_snap = (stat(state, &st_snap) == 0 && st_snap.st_size > 0);

    if (have_tabs && have_snap) {
        tab_load_snapshot(g_tab_current);
        publish_status(g_current_url[0] ? "ready" : "idle");
        return;
    }
    if (have_tabs) {
        if (g_tab_current >= 0 && g_tab_current < g_tab_count && g_tabs[g_tab_current].url[0])
            snprintf(g_current_url, sizeof(g_current_url), "%s", g_tabs[g_tab_current].url);
        if (!have_page)
            write_blank_page_state();
        tab_save_snapshot(g_tab_current);
        publish_status(g_current_url[0] ? "ready" : "idle");
        return;
    }
    /* First run: one blank tab. Do not create Ready if a page.state already exists. */
    if (!have_page)
        write_blank_page_state();
    tab_save_snapshot(g_tab_current);
}

static void tabs_load(void) {
    memset(g_tabs, 0, sizeof(g_tabs));
    g_tab_count = 0;
    g_tab_current = 0;
    FILE *f = fopen(g_tabs_path, "r");
    if (!f) { tabs_default_one(); return; }
    char line[PATH_BUF * 2];
    while (fgets(line, sizeof(line), f)) {
        size_t L = strlen(line);
        while (L > 0 && (line[L-1]=='\n' || line[L-1]=='\r')) line[--L] = 0;
        if (!line[0]) continue;
        if (strncmp(line, "CURRENT|", 8) == 0) {
            int c = atoi(line + 8);
            if (c >= 0 && c < MAX_TABS) g_tab_current = c;
            continue;
        }
        char buf[PATH_BUF * 2];
        snprintf(buf, sizeof(buf), "%s", line);
        char *fields[8];
        int nf = 0;
        char *p = buf;
        fields[nf++] = p;
        while (nf < 8) {
            char *sep = strstr(p, " | ");
            if (!sep) break;
            *sep = 0;
            p = sep + 3;
            fields[nf++] = p;
        }
        if (nf < 2 || strcmp(fields[0], "TAB") != 0) continue;
        if (g_tab_count >= MAX_TABS) continue;
        int idx = atoi(fields[1]);
        if (idx < 0 || idx >= MAX_TABS) idx = g_tab_count;
        if (idx != g_tab_count) {
            /* compact on load: store sequentially */
            idx = g_tab_count;
        }
        snprintf(g_tabs[idx].url, sizeof(g_tabs[idx].url), "%s", nf > 2 ? fields[2] : "");
        snprintf(g_tabs[idx].title, sizeof(g_tabs[idx].title), "%s", nf > 3 ? fields[3] : "Network Browser");
        if (nf > 4 && strstr(fields[4], "current"))
            g_tab_current = idx;
        g_tab_count++;
    }
    fclose(f);
    if (g_tab_count < 1) tabs_default_one();
    if (g_tab_current < 0 || g_tab_current >= g_tab_count) g_tab_current = 0;
}

static void tab_after_fetch_ok(const char *url) {
    char title[512];
    load_page_title(title, sizeof(title));
    if (g_tab_current < 0 || g_tab_current >= g_tab_count) {
        if (g_tab_count < 1) tabs_default_one();
    }
    if (g_tab_current >= 0 && g_tab_current < g_tab_count) {
        snprintf(g_tabs[g_tab_current].url, sizeof(g_tabs[g_tab_current].url), "%s", url ? url : "");
        snprintf(g_tabs[g_tab_current].title, sizeof(g_tabs[g_tab_current].title), "%s",
                 title[0] ? title : (url && url[0] ? url : "Network Browser"));
        tabs_write();
        tab_save_snapshot(g_tab_current);
    }
}

static void tab_switch(int n) {
    if (n < 0 || n >= g_tab_count) {
        publish_status("error: no such tab");
        return;
    }
    if (n != g_tab_current)
        tab_save_snapshot(g_tab_current);
    g_tab_current = n;
    tabs_write();
    if (!tab_load_snapshot(n)) {
        if (g_tabs[n].url[0]) {
            do_fetch(g_tabs[n].url, 0);
            return;
        }
        write_blank_page_state();
        g_current_url[0] = 0;
        publish_status("idle");
    } else {
        publish_status("ready");
    }
    write_chtpm_projection();
}

static void tab_new(void) {
    if (g_tab_count >= MAX_TABS) {
        publish_status("error: tab cap");
        write_chtpm_projection();
        return;
    }
    tab_save_snapshot(g_tab_current);
    int n = g_tab_count;
    g_tabs[n].url[0] = 0;
    snprintf(g_tabs[n].title, sizeof(g_tabs[n].title), "Network Browser");
    g_tab_count++;
    g_tab_current = n;
    write_blank_page_state();
    g_current_url[0] = 0;
    tab_save_snapshot(n);
    tabs_write();
    publish_status("idle");
    write_chtpm_projection();
}

static void tab_close_current(void) {
    if (g_tab_count <= 1) {
        publish_status("error: last tab");
        write_chtpm_projection();
        return;
    }
    int closed = g_tab_current;
    int i;
    for (i = closed; i < g_tab_count - 1; i++) {
        g_tabs[i] = g_tabs[i + 1];
        tab_copy_snapshot(i + 1, i);
    }
    tab_snapshot_clear(g_tab_count - 1);
    g_tab_count--;
    if (g_tab_current >= g_tab_count)
        g_tab_current = g_tab_count - 1;
    tabs_write();
    if (!tab_load_snapshot(g_tab_current)) {
        if (g_tabs[g_tab_current].url[0]) {
            do_fetch(g_tabs[g_tab_current].url, 0);
            return;
        }
        write_blank_page_state();
        g_current_url[0] = 0;
        publish_status("idle");
    } else {
        publish_status("ready");
    }
    write_chtpm_projection();
}

static int request_line_is_stop(const char *line) {
    return strcmp(line, "stop:") == 0 || strcmp(line, "stop") == 0;
}

/* Peek+consume only stop requests so Stop can interrupt a live curl.
 * Other pending lines are left for handle_request(). */
static int consume_stop_request(void) {
    FILE *f = fopen(g_request_path, "r");
    if (!f) return 0;
    char line[PATH_BUF];
    int got = (fgets(line, sizeof(line), f) != NULL);
    fclose(f);
    if (!got) return 0;
    size_t n = strlen(line);
    while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = '\0';
    if (!request_line_is_stop(line)) return 0;
    FILE *cf = fopen(g_request_path, "w");
    if (cf) fclose(cf);
    return 1;
}

static void write_fetch_pid(pid_t pid) {
    FILE *f = fopen(g_fetch_pid_path, "w");
    if (!f) return;
    fprintf(f, "%d\n", (int)pid);
    fclose(f);
}

static void unlink_fetch_pid(void) {
    unlink(g_fetch_pid_path);
}

static void reap_or_kill(pid_t pid) {
    int status = 0;
    int i;
    if (pid <= 0) return;
    kill(pid, SIGTERM);
    for (i = 0; i < 20; i++) {
        pid_t w = waitpid(pid, &status, WNOHANG);
        if (w == pid) return;
        usleep(50000);
    }
    kill(pid, SIGKILL);
    waitpid(pid, &status, 0);
}

/* 0 = curl ok, 1 = curl failed, 2 = Stop killed the child */
/* DOWNLOADS (2026-10-13): where the response headers land. -D writes one
 * block PER HOP, so with -L the LAST block is the response that actually
 * mattered - the one whose Content-Disposition a browser is meant to
 * honour. Read it through downloads_last_header() below, never the first
 * block: a redirect chain's first hop routinely carries the disposition
 * of a page the user never saw. */
static char g_curl_hdr_path[PATH_BUF];

/* ================= DOWNLOADS (2026-10-13, G3.3) =================
 *
 * What a browser does, and this is the whole contract:
 *   1. A response that says `Content-Disposition: attachment` is a
 *      DOWNLOAD, not a page. So is one whose media type this window
 *      cannot render. Either way the bytes are saved and the pane
 *      reports what was saved - it never tries to parse a ZIP as HTML.
 *   2. The filename comes from the header first (RFC 5987 filename*=,
 *      then the plain filename=), then from the URL's last path segment,
 *      then "download". Never invented from the page's <title>.
 *   3. A name already on disk becomes "name (1).ext", "name (2).ext" -
 *      never an overwrite, never a silent uniquified suffix the user
 *      cannot predict.
 *   4. The pane shows filename, SIZE and PATH. A save that failed says so
 *      instead of pretending.
 *
 * Where the files go: this app's own downloads/ directory, not a user's
 * home. The house keeps user data under xyzfs/users/ on local data
 * branches that must never be git-added, and a browser writing files
 * there from a test run is exactly the kind of thing that ends up in a
 * commit. App-owned is also where the pane can point at it.
 */

/* Case-insensitive lookup in the LAST response header block.
 *
 * curl -D writes one block PER HOP, blocks separated by a blank line, and
 * a trailing blank line after the final one. With -L, the FIRST block is
 * the redirect the user never saw - honouring its Content-Disposition is
 * the classic download bug.
 *
 * The first version walked the file with ftell() and moved the block
 * start forward on every blank line, which lands PAST the last block on
 * that trailing blank: every lookup returned 0, so every download
 * silently became a page - the fetch worked, the headers were on disk,
 * and the feature did nothing. Caught by the suite's ATTACH case, which
 * is the only one that can tell "saved a file" from "parsed it as text".
 *
 * So: accumulate blocks, keep the last one that had content, and search
 * that. Lines are CRLF from curl, so \r is trimmed with \n. */
static int downloads_last_header(const char *name, char *out, size_t outsz) {
    if (out && outsz) out[0] = '\0';
    if (!g_curl_hdr_path[0]) return 0;
    FILE *f = fopen(g_curl_hdr_path, "r");
    if (!f) return 0;
    char line[4096];
    char keep[8192], cur[8192];
    size_t keeplen = 0, curlen = 0;
    while (fgets(line, sizeof(line), f)) {
        size_t l = strlen(line);
        while (l > 0 && (line[l-1] == '\n' || line[l-1] == '\r')) line[--l] = '\0';
        if (l == 0) {
            if (curlen > 0) { memcpy(keep, cur, curlen); keeplen = curlen; }
            curlen = 0;
            continue;
        }
        if (curlen + l + 2 < sizeof(cur)) {
            memcpy(cur + curlen, line, l);
            curlen += l;
            cur[curlen++] = '\n';
        }
    }
    if (curlen > 0) { memcpy(keep, cur, curlen); keeplen = curlen; }
    fclose(f);
    if (keeplen == 0) return 0;

    size_t nl = strlen(name);
    const char *p = keep;
    const char *endp = keep + keeplen;
    while (p < endp) {
        const char *eol = strchr(p, '\n');
        size_t len = eol ? (size_t)(eol - p) : (size_t)(endp - p);
        if (len > nl && strncasecmp(p, name, nl) == 0) {
            const char *v = p + nl;
            while (v < p + len && (*v == ' ' || *v == '\t')) v++;
            size_t vlen = (size_t)((p + len) - v);
            if (out && outsz) {
                if (vlen >= outsz) vlen = outsz - 1;
                memcpy(out, v, vlen);
                out[vlen] = '\0';
            }
            return 1;
        }
        if (!eol) break;
        p = eol + 1;
    }
    return 0;
}

/* Is this a media type the window renders? Deliberately a short, explicit
 * allowlist rather than a blocklist: a browser that renders "anything not
 * known to be binary" shows users a screenful of base64 as a page, which
 * is the failure mode this is here to prevent. PDF is deliberately NOT in
 * the list - this window has no PDF viewer, so a PDF is a download, which
 * is what Chrome does with a type it cannot display inline too. */
static int downloads_is_renderable_type(const char *ctype) {
    if (!ctype || !ctype[0]) return 1;            /* nothing said: assume page */
    char t[128];
    snprintf(t, sizeof(t), "%s", ctype);
    char *semi = strchr(t, ';');
    if (semi) *semi = '\0';
    /* t is an ARRAY: `while (*t == ' ') t++` does not compile (t++ is not
     * an lvalue). Caught by -fsyntax-only before the first build. */
    size_t lead = 0;
    while (t[lead] == ' ') lead++;
    for (size_t i = 0; t[lead + i]; i++)
        t[lead + i] = (char)tolower((unsigned char)t[lead + i]);
    memmove(t, t + lead, strlen(t + lead) + 1);
    if (!strncmp(t, "text/", 5)) {
        /* text/html and friends render; everything else text/* (css, csv,
         * plain source) is something the user wanted as a file. */
        if (!strcmp(t, "text/html") || !strcmp(t, "text/htm") ||
            !strcmp(t, "text/plain") || !strcmp(t, "text/xml") ||
            !strcmp(t, "text/xml-external-parsed-entity")) return 1;
        return 0;
    }
    if (!strcmp(t, "application/xhtml+xml")) return 1;
    if (!strcmp(t, "application/json")) return 1;
    if (!strcmp(t, "application/xml")) return 1;
    if (!strcmp(t, "application/x-javascript") || !strcmp(t, "application/javascript")) return 1;
    if (!strncmp(t, "image/", 6)) return 1;
    return 0;
}

/* Sanitise a filename the server suggested: no directory part, no control
 * characters, nothing that could escape the downloads dir. A server is
 * not trusted with paths - "../../.bashrc" is a real thing servers send. */
static void downloads_safe_name(const char *in, char *out, size_t outsz) {
    size_t o = 0;
    for (const char *p = in; *p && o + 1 < outsz; p++) {
        unsigned char c = (unsigned char)*p;
        if (c < 0x20 || c == 0x7f) continue;
        if (c == '/' || c == '\\') continue;
        if (c == '.' && o == 0) continue;          /* no leading dot: no hidden files, no "." */
        out[o++] = (char)c;
    }
    out[o] = '\0';
    if (!out[0]) snprintf(out, outsz, "download");
}

/* Pull the filename out of Content-Disposition, RFC 5987 first. Chrome's
 * order exactly: filename*=UTF-8''<pct-encoded> wins over filename=. */
static void downloads_name_from_disposition(const char *cd, char *out, size_t outsz) {
    if (out && outsz) out[0] = '\0';
    if (!cd) return;
    const char *star = strstr(cd, "filename*=");
    if (star) {
        const char *v = star + 10;
        while (*v == ' ' || *v == '\t') v++;
        /* skip charset'language' if present */
        const char *q1 = strchr(v, '\'');
        if (q1 && q1[1] == '\'') { v = strchr(q1 + 2, '\''); if (v) v++; }
        char raw[512]; size_t o = 0;
        while (*v && *v != ';' && *v != '\r' && *v != '\n' && o + 1 < sizeof(raw)) {
            if (*v == '%' && v[1] && v[2]) {
                char hex[3] = { v[1], v[2], 0 };
                char *endp = NULL;
                long d = strtol(hex, &endp, 16);
                if (endp && *endp == '\0') { raw[o++] = (char)d; v += 3; continue; }
            }
            raw[o++] = *v++;
        }
        raw[o] = '\0';
        if (o) { downloads_safe_name(raw, out, outsz); return; }
    }
    const char *plain = strstr(cd, "filename=");
    if (plain) {
        const char *v = plain + 9;
        while (*v == ' ' || *v == '\t') v++;
        char q = (*v == '"' || *v == '\'') ? *v : 0;
        if (q) v++;
        char raw[512]; size_t o = 0;
        while (*v && o + 1 < sizeof(raw)) {
            if (q && *v == q) break;
            if (!q && (*v == ';' || *v == '\r' || *v == '\n')) break;
            raw[o++] = *v++;
        }
        raw[o] = '\0';
        if (o) { downloads_safe_name(raw, out, outsz); return; }
    }
}

/* Last path segment of the URL, minus any query/fragment. */
static void downloads_name_from_url(const char *url, char *out, size_t outsz) {
    if (out && outsz) out[0] = '\0';
    if (!url) return;
    const char *start = strstr(url, "://");
    start = start ? strchr(start + 3, '/') : strchr(url, '/');
    if (!start) return;
    const char *end = start + strlen(start);
    for (const char *p = start; *p; p++) {
        if (*p == '?' || *p == '#') { end = p; break; }
    }
    while (end > start && end[-1] == '/') end--;
    if (end <= start) return;
    char raw[512];
    size_t n = (size_t)(end - start);
    if (n >= sizeof(raw)) n = sizeof(raw) - 1;
    memcpy(raw, start, n);
    raw[n] = '\0';
    downloads_safe_name(raw, out, outsz);
}

/* "name (1).ext" - Chrome's shape, so the user can predict the next one.
 * Splits on the LAST dot so "archive.tar.gz" becomes "archive.tar (1).gz". */
static void downloads_unique_path(const char *dir, const char *name, char *out, size_t outsz) {
    char stem[512], ext[64];
    snprintf(stem, sizeof(stem), "%s", name);
    const char *dot = strrchr(stem, '.');
    if (dot && dot != stem) {
        snprintf(ext, sizeof(ext), "%s", dot);
        stem[dot - stem] = '\0';
    } else {
        ext[0] = '\0';
    }
    char cand[PATH_BUF];
    /* "%s/%s%s" with only two arguments: the third conversion read a
     * garbage vararg and strlen() segfaulted inside snprintf. Found by an
     * -fsanitize=address build after the release build "succeeded" - a
     * missing argument is not a compile error unless -Wformat catches
     * it, and this one walked straight past. */
    snprintf(cand, sizeof(cand), "%s/%s", dir, name);
    struct stat st;
    if (stat(cand, &st) != 0) { snprintf(out, outsz, "%s", cand); return; }
    for (int n = 1; n < 10000; n++) {
        snprintf(cand, sizeof(cand), "%s/%s (%d)%s", dir, stem, n, ext);
        if (stat(cand, &st) != 0) { snprintf(out, outsz, "%s", cand); return; }
    }
    snprintf(out, outsz, "%s/%s", dir, name);
}

/* A download that could not be saved still owes the user a row. Published
 * the same way as a success, so the pane can never be left showing a page
 * that was never rendered. */
static void downloads_publish_error(const char *msg) {
    char tmp[PATH_BUF];
    FILE *out = atomic_open(g_page_state_path, tmp, sizeof(tmp));
    if (!out) return;
    fprintf(out, "URL|%s\nTITLE|Download failed\nTEXT|%s\n", g_current_url, msg);
    fclose(out);
    atomic_commit(g_page_state_path, tmp);
}

/* Save the fetched bytes as a download and publish ONE row saying so.
 * Returns 1 when a download was handled (the pane must then stop parsing).
 *
 * The row carries filename, size and path, because that is what the KPI
 * asks for and what a user needs to find the file afterwards. A failed
 * save is published as an ERROR row instead - never a silent no-op, and
 * never a half-written file left behind pretending to be the download. */
static int downloads_handle(const char *url, const char *ctype, const char *cd,
                            const char *body_path, int record_history) {
    char dir[PATH_BUF];
    snprintf(dir, sizeof(dir), "%s/&.hq-apps/network/downloads", g_house);
    struct stat st;
    if (stat(dir, &st) != 0 || !S_ISDIR(st.st_mode)) {
        if (mkdir(dir, 0777) != 0) {
            /* NEGATIVE PATH (KPI: an unwritable location must say so). The
             * row reports the refusal rather than pretending a save
             * happened, and the pane stays usable. */
            char msg[PATH_BUF + 128];
            snprintf(msg, sizeof(msg),
                     "download failed: cannot create %s (check permissions)", dir);
            downloads_publish_error(msg);
            publish_status("error: download could not be saved");
            write_chtpm_projection();
            if (record_history && g_current_url[0] && strcmp(g_current_url, url) != 0)
                stack_push(g_back_path, g_current_url);
            snprintf(g_current_url, sizeof(g_current_url), "%s", url);
            return 1;
        }
    }

    char name[512];
    downloads_name_from_disposition(cd, name, sizeof(name));
    if (!name[0]) downloads_name_from_url(url, name, sizeof(name));
    if (!name[0]) downloads_safe_name("download", name, sizeof(name));

    char dest[PATH_BUF];
    downloads_unique_path(dir, name, dest, sizeof(dest));

    FILE *in = fopen(body_path, "rb");
    if (!in) {
        downloads_publish_error("download failed: could not read the fetched bytes");
        publish_status("error: download could not be saved");
        write_chtpm_projection();
        return 1;
    }
    FILE *out = fopen(dest, "wb");
    if (!out) {
        fclose(in);
        char msg[PATH_BUF + 160];
        snprintf(msg, sizeof(msg), "download failed: cannot write %s", dest);
        downloads_publish_error(msg);
        publish_status("error: download could not be saved");
        write_chtpm_projection();
        return 1;
    }
    long long total = 0;
    char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) { fclose(in); fclose(out); unlink(dest); return 0; }
        total += (long long)n;
    }
    fclose(in);
    if (fclose(out) != 0) { unlink(dest); return 0; }

    /* One DOWNLOAD row on the state side; the projector turns it into the
     * content row the template paints. Written the same way every other
     * single-row result is (atomic_open/atomic_commit on page.state.txt),
     * so a download cannot half-publish the way a bare UI_PUT could, and
     * so UI_PUT - a macro local to the projector function - is not needed
     * out here at all. */
    char tmp[PATH_BUF];
    FILE *out2 = atomic_open(g_page_state_path, tmp, sizeof(tmp));
    if (!out2) { unlink(dest); return 0; }
    fprintf(out2, "URL|%s\nTITLE|%s\n", url, name);
    fprintf(out2, "DL|%s|%lld|%s\n", name, total, dest);
    fclose(out2);
    atomic_commit(g_page_state_path, tmp);
    publish_status("downloaded");
    write_chtpm_projection();
    if (record_history && g_current_url[0] && strcmp(g_current_url, url) != 0)
        stack_push(g_back_path, g_current_url);
    snprintf(g_current_url, sizeof(g_current_url), "%s", url);
    return 1;
}

static int run_curl_interruptible(const char *out_path, const char *cfg_path) {
    pid_t pid = fork();
    if (pid < 0) return 1;
    snprintf(g_curl_hdr_path, sizeof(g_curl_hdr_path), "%s.hdr", out_path);
    if (pid == 0) {
        execlp("curl", "curl", "-sL", "--max-time", "12",
               "-A", "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36",
               "-b", g_curl_cookie_path, "-c", g_curl_cookie_path,
               "-D", g_curl_hdr_path,
               "-o", out_path, "-K", cfg_path, (char *)NULL);
        _exit(127);
    }
    write_fetch_pid(pid);
    for (;;) {
        int status = 0;
        pid_t w = waitpid(pid, &status, WNOHANG);
        if (w == pid) {
            unlink_fetch_pid();
            if (WIFEXITED(status) && WEXITSTATUS(status) == 0) return 0;
            if (WIFSIGNALED(status)) return 1;
            return 1;
        }
        if (w < 0 && errno != EINTR) {
            unlink_fetch_pid();
            return 1;
        }
        if (consume_stop_request()) {
            reap_or_kill(pid);
            unlink_fetch_pid();
            return 2;
        }
        usleep(80000);
    }
}


static void bookmark_add(const char *url, const char *title) {
    if (!url || !url[0]) return;
    FILE *r = fopen(g_bookmark_path, "r");
    if (r) {
        char line[PATH_BUF];
        while (fgets(line, sizeof(line), r)) {
            size_t L = strlen(line);
            while (L > 0 && (line[L-1]=='\n' || line[L-1]=='\r')) line[--L] = 0;
            if (strncmp(line, "BOOKMARK | ", 11) == 0) {
                const char *rest = line + 11;
                const char *bar = strstr(rest, " | ");
                const char *u = bar ? bar + 3 : rest;
                if (strcmp(u, url) == 0) { fclose(r); return; }
            }
        }
        fclose(r);
    }
    FILE *f = fopen(g_bookmark_path, "a");
    if (!f) { fprintf(stderr, "network_browser_manager: cannot append bookmarks\n"); return; }
    /* pipe-table row: SECTION | KEY | VALUE  — title is KEY, url is VALUE */
    char tbuf[512];
    const char *src = (title && title[0]) ? title : url;
    size_t i, j = 0;
    for (i = 0; src[i] && j + 1 < sizeof(tbuf); i++) {
        if (src[i] != '|') tbuf[j++] = src[i];
    }
    tbuf[j] = 0;
    fprintf(f, "BOOKMARK | %s | %s\n", tbuf[0] ? tbuf : url, url);
    fclose(f);
}

/* REAL, NEW 2026-09-11, direct live report ("history nav buttons were
 * supposed to delete on backspace, and have delete all"). g_visit_log_
 * path is a plain append-only, newest-LAST file; write_ui_projection()'s
 * own history block (real header comment right where h_%d_del_action
 * is published) walks it backwards to show newest-first at display
 * index 0 - `display_idx` here is that SAME index, translated back to
 * the real file line index the same way that loop does
 * (`hi = hn - 1 - display_idx`), so the entry actually removed is
 * exactly the one the user saw and backspaced. Read-all/skip-one/
 * rewrite-all, same real shape every other small state file in this
 * house uses for a delete (no temp-file atomicity here on purpose -
 * this file is already rewritten wholesale on every real edit
 * elsewhere in this codebase, e.g. default_cli_io_save()). */
static void history_delete_at(int display_idx) {
    if (display_idx < 0) return;
    char lines[256][PATH_BUF];
    int hn = 0;
    FILE *f = fopen(g_visit_log_path, "r");
    if (!f) return;
    while (hn < 256 && fgets(lines[hn], PATH_BUF, f)) {
        size_t L = strlen(lines[hn]);
        while (L > 0 && (lines[hn][L-1] == '\n' || lines[hn][L-1] == '\r')) lines[hn][--L] = 0;
        if (lines[hn][0]) hn++;
    }
    fclose(f);
    int hi = hn - 1 - display_idx;
    if (hi < 0 || hi >= hn) return; /* stale index (a concurrent visit shifted it) - safe no-op, not a crash */
    FILE *w = fopen(g_visit_log_path, "w");
    if (!w) return;
    for (int i = 0; i < hn; i++) if (i != hi) fprintf(w, "%s\n", lines[i]);
    fclose(w);
}

/* "delete all" - direct request, same turn as history_delete_at() above. */
static void history_clear_all(void) {
    FILE *w = fopen(g_visit_log_path, "w");
    if (w) fclose(w);
}

/* ---- AUTOFILL (2026-10-12) - remember form values per ORIGIN ----
 *
 * The jar's own format and its two verbs live in ops/nb_write_autofill.sh
 * (one owner per on-disk format, same rule as nb_write_field.sh owning
 * network_browser_fields.txt). This side only derives the origin key and
 * calls that script; it never parses the jar itself.
 *
 * Origin is scheme://host[:port] - deliberately NOT the bare hostname:
 * http://example.com and https://example.com are different jars, and
 * a non-default port is a different site. Everything that is not
 * http/https (file:// pages, bare paths) has no meaningful origin, so
 * autofill simply stays off for it - a local test page must never
 * inherit a value typed on a real site. */
static void autofill_origin(const char *url, char *out, size_t outsz) {
    out[0] = 0;
    if (!url) return;
    const char *se = strstr(url, "://");
    if (!se) return;
    size_t slen = (size_t)(se - url);
    int is_http = (slen == 4 && strncasecmp(url, "http", 4) == 0) ||
                  (slen == 5 && strncasecmp(url, "https", 5) == 0);
    if (!is_http) return;
    const char *host = se + 3;
    /* userinfo is not part of the origin - strip it so
     * http://a@host/ and http://host/ share one jar (RFC 6454). */
    const char *at = memchr(host, '@', strcspn(host, "/?#"));
    if (at) host = at + 1;
    const char *hend = host + strcspn(host, "/?#");
    if (hend <= host) return;
    char hb[512];
    size_t hl = (size_t)(hend - host);
    if (hl >= sizeof(hb)) hl = sizeof(hb) - 1;
    memcpy(hb, host, hl);
    hb[hl] = 0;
    /* A default port is not part of the origin either; a non-default one is. */
    char *colon = strrchr(hb, ':');
    if (colon && strchr(colon, ']') == NULL) {
        int def = (slen == 5) ? 443 : 80;
        if (atoi(colon + 1) == def) *colon = 0;
    }
    /* Lowercase the host: DNS names are case-insensitive, so
     * https://Example.COM and https://example.com are ONE site and must
     * not get two jars - the user would silently lose their saved value
     * by following a link that capitalises the host differently. */
    for (char *p = hb; *p; p++) *p = (char)tolower((unsigned char)*p);
    /* Same for the scheme, so HTTP:// and http:// agree. */
    for (size_t i = 0; i < slen && i < outsz; i++)
        out[i] = (char)tolower((unsigned char)url[i]);
    snprintf(out + slen, outsz - slen, "://%s", hb);
}

/* The jar path, kept beside the fields/checks files it lives with. */
static void autofill_jar_path(char *out, size_t outsz) {
    snprintf(out, outsz, "%s/#.desktop/network_browser_autofill.txt", g_house);
}

/* Look up one remembered value for (origin, name). Returns 1 and fills
 * `out` on a hit, 0 on a miss. Runs the op script rather than reading
 * the file, so the format has exactly one parser. */
static int autofill_lookup(const char *origin, const char *name,
                           char *out, size_t outsz) {
    out[0] = 0;
    if (!origin || !origin[0] || !name || !name[0]) return 0;
    /* Same argv shape the renderer's own dispatch produces for a cli_io
     * action (verb name origin dir house [typed]) - see the script's own
     * header. This read-back passes no typed value, hence no 6th arg. */
    /* name and origin come from the page: argv, never a shell string. */
    char script[PATH_BUF + 64];
    snprintf(script, sizeof(script), "%s/ops/nb_write_autofill.sh", g_package_dir);
    char *av[] = { script, "autofill", (char *)name, (char *)origin, g_package_dir, g_house, NULL };
    int pfd[2];
    if (pipe(pfd) != 0) return 0;
    pid_t pid = fork();
    if (pid == 0) {
        int nul = open("/dev/null", O_WRONLY);
        dup2(pfd[1], 1);
        if (nul >= 0) dup2(nul, 2);
        close(pfd[0]); close(pfd[1]);
        execv(script, av);
        _exit(127);
    }
    close(pfd[1]);
    FILE *p = pid > 0 ? fdopen(pfd[0], "r") : NULL;
    if (!p) { close(pfd[0]); return 0; }
    if (fgets(out, (int)outsz, p)) {
        size_t L = strlen(out);
        while (L > 0 && (out[L-1] == '\n' || out[L-1] == '\r')) out[--L] = 0;
    } else {
        out[0] = 0;
    }
    fclose(p);
    while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {}
    return out[0] ? 1 : 0;
}

/* "delete all" for the autofill jar - same turn and shape as
 * history_clear_all() above. */
static void autofill_clear_all(void) {
    char jar[PATH_BUF];
    autofill_jar_path(jar, sizeof(jar));
    unlink(jar);
}

/* Does the jar hold anything at all? Drives the sidebar row's show=,
 * so the delete affordance only appears when there is something to
 * delete (same convention as n_hist / Clear All History). */
static int autofill_has_entries(void) {
    char jar[PATH_BUF];
    autofill_jar_path(jar, sizeof(jar));
    FILE *f = fopen(jar, "r");
    if (!f) return 0;
    char ln[1024];
    int any = 0;
    while (fgets(ln, sizeof(ln), f)) {
        if (ln[0] && ln[0] != '\n') { any = 1; break; }
    }
    fclose(f);
    return any;
}

static void load_page_title(char *out, size_t outsz) {
    out[0] = 0;
    FILE *pf = fopen(g_page_state_path, "r");
    if (!pf) return;
    char line[PATH_BUF];
    while (fgets(line, sizeof(line), pf)) {
        if (strncmp(line, "TITLE|", 6) == 0) {
            size_t L = strlen(line + 6);
            while (L > 0 && (line[6+L-1]=='\n' || line[6+L-1]=='\r')) L--;
            if (L >= outsz) L = outsz - 1;
            memcpy(out, line + 6, L);
            out[L] = 0;
            break;
        }
    }
    fclose(pf);
}


static int looks_image_bytes(const unsigned char *b, size_t n) {
    if (n >= 3 && b[0] == 0xff && b[1] == 0xd8 && b[2] == 0xff) return 1;
    if (n >= 8 && b[0] == 0x89 && b[1] == 'P' && b[2] == 'N' && b[3] == 'G') return 1;
    if (n >= 6 && ((!memcmp(b, "GIF87a", 6)) || !memcmp(b, "GIF89a", 6))) return 1;
    if (n >= 12 && !memcmp(b, "RIFF", 4) && !memcmp(b + 8, "WEBP", 4)) return 1;
    return 0;
}

static int publish_direct_image(const char *url) {
    mkdir_p_local(g_media_root);
    char dir[PATH_BUF];
    snprintf(dir, sizeof(dir), "%s/m0", g_media_root);
    mkdir_p_local(dir);
    if (!g_media_op_path[0]) return 0;
    char cmd[PATH_BUF * 2];
    snprintf(cmd, sizeof(cmd), "'%s' '%s' '%s'", g_media_op_path, g_tmp_html_path, dir);
    if (system(cmd) != 0) return 0;
    char csv[PATH_BUF];
    snprintf(csv, sizeof(csv), "%s/sprite.csv", dir);
    struct stat st;
    if (stat(csv, &st) != 0) return 0;
    const char *slash = strrchr(url, '/');
    const char *leaf = (slash && slash[1]) ? slash + 1 : "image";
    char tmp[PATH_BUF];
    FILE *out = atomic_open(g_page_state_path, tmp, sizeof(tmp));
    if (!out) return 0;
    fprintf(out, "URL|%s\nTITLE|%s\n", url, leaf);
    fprintf(out, "IMG|%s/#.desktop/nb_sprites/m0|\n", g_house);
    fclose(out);
    atomic_commit(g_page_state_path, tmp);
    return 1;
}

/* Milestone 4 (2026-10-07): JSON responses (API echoes, form results)
 * are data, not markup - the HTML extractor flattens them into one giant
 * unreadable TEXT row. Sniff for JSON and pretty-print one row per line
 * instead, same direct-publish shape as images above. */
static int looks_json_text(const char *html, size_t n) {
    size_t i = 0;
    while (i < n && isspace((unsigned char)html[i])) i++;
    if (n - i >= 3 && !memcmp(html + i, "\xEF\xBB\xBF", 3)) i += 3;
    while (i < n && isspace((unsigned char)html[i])) i++;
    return i < n && (html[i] == '{' || html[i] == '[');
}
static int publish_json_text(const char *url, const char *html, size_t n) {
    size_t i = 0;
    while (i < n && isspace((unsigned char)html[i])) i++;
    if (n - i >= 3 && !memcmp(html + i, "\xEF\xBB\xBF", 3)) i += 3;
    char tmp[PATH_BUF];
    FILE *out = atomic_open(g_page_state_path, tmp, sizeof(tmp));
    if (!out) return 0;
    fprintf(out, "URL|%s\nTITLE|JSON response\n", url);
    int depth = 0, instr = 0, esc = 0, lines = 0;
    char line[2048];
    size_t llen = 0;
    int need_indent = 1;
#define JSON_FLUSH() do { \
        if (llen > 0) { line[llen] = '\0'; fprintf(out, "TEXT|%s\n", line); \
            if (++lines >= MAX_LINES) break; llen = 0; need_indent = 1; } \
    } while (0)
#define JSON_INDENT() do { \
        if (need_indent) { for (int k = 0; k < depth && llen + 2 < sizeof(line); k++) { line[llen++] = ' '; line[llen++] = ' '; } need_indent = 0; } \
    } while (0)
    for (; i < n; i++) {
        char c = html[i];
        if (instr) {
            if (llen + 1 < sizeof(line)) line[llen++] = c;
            if (esc) esc = 0;
            else if (c == '\\') esc = 1;
            else if (c == '"') instr = 0;
            continue;
        }
        if (c == '"') { JSON_INDENT(); if (llen + 1 < sizeof(line)) line[llen++] = c; instr = 1; continue; }
        if (isspace((unsigned char)c)) continue;
        if (c == '{' || c == '[') {
            JSON_INDENT();
            if (llen + 1 < sizeof(line)) line[llen++] = c;
            JSON_FLUSH();
            depth++;
            continue;
        }
        if (c == '}' || c == ']') {
            if (depth > 0) depth--;
            JSON_FLUSH();
            JSON_INDENT();
            if (llen + 1 < sizeof(line)) line[llen++] = c;
            continue;
        }
        if (c == ',') {
            if (llen + 1 < sizeof(line)) line[llen++] = c;
            JSON_FLUSH();
            continue;
        }
        if (c == ':') {
            if (llen + 2 < sizeof(line)) { line[llen++] = c; line[llen++] = ' '; }
            continue;
        }
        JSON_INDENT();
        if (llen + 1 < sizeof(line)) line[llen++] = c;
    }
    JSON_FLUSH();
#undef JSON_FLUSH
#undef JSON_INDENT
    fclose(out);
    atomic_commit(g_page_state_path, tmp);
    return 1;
}
/* REAL, NEW 2026-09-12 (NETWORK-BROWSER-VIDEO-V3-DESIGN.md §3, V3-B
 * "YouTube URL" probe): a bare video URL - youtu.be/..., a /watch?v=,
 * tag in fetched HTML (YouTube's player is JS-driven, and a raw media
 * URL isn't HTML at all), so extract_and_publish() could never emit
 * the VIDEO| row video_start_if_page_has_video() keys on. The has_canvas
 * renderer path needed a real equivalent of the image-classifier ahead
 * of it in do_fetch() (looks_image_bytes()/publish_direct_image()<--the
 * exact pattern this mirrors): classify the URL FIRST, and when it is
 * one, publish a VIDEO|<sprite_dir>|<url>|video page.state row that has
 * no poster sprite (sprite_dir is only the V2 fallback's album art -
 * V3 ignores it, surface.raw is the real frame) and let the shared V3
 * start path run. No per-app hack: it is the same page-state contract
 * every <video> parse already fills. */
static int url_is_video(const char *url) {
    if (!url || !url[0]) return 0;
    if (strstr(url, "youtu.be/") != NULL) return 1;
    if (strstr(url, "youtube.com/watch") != NULL || strstr(url, "youtube.com/shorts") != NULL)
        return 1;
    if (strncmp(url, "yt:", 3) == 0) return 1;
    /* direct media: http(s) URL ending in a video extension (query string
     * allowed). Local file paths reach video_start the same way once the
     * page parser hands them a VIDEO row. */
    const char *q = strchr(url, '?');
    const char *sl = strrchr(url, '/');
    const char *dot = strrchr(url, '.');
    if (!dot || (q && dot > q)) return 0;
    if (sl && dot < sl) return 0;
    const char *ext = dot + 1;
    return strcasecmp(ext, "mp4") == 0 ||
           strcasecmp(ext, "webm") == 0 ||
           strcasecmp(ext, "m4v") == 0 ||
           strcasecmp(ext, "mov") == 0 ||
           strcasecmp(ext, "mkv") == 0;
}

static int publish_direct_video(const char *url) {
    char tmp[PATH_BUF];
    FILE *out = atomic_open(g_page_state_path, tmp, sizeof(tmp));
    if (!out) return 0;
    const char *slash = strrchr(url, '/');
    const char *leaf = (slash && slash[1]) ? slash + 1 : "video";
    fprintf(out, "URL|%s\nTITLE|%s\n", url, leaf);
    fprintf(out, "VIDEO|%s/#.desktop/nb_sprites/video|%s|video\n", g_house, url);
    fclose(out);
    atomic_commit(g_page_state_path, tmp);
    return 1;
}

/* ytsearch: adapter (Claude B1 follow-up, 2026-12-09): run ops/yt_search
 * (ANDROID innertube client) and publish its TSV rows as LINK/TEXT page
 * rows, so results are clickable watch pages in NB. Query comes from the
 * address bar (go:ytsearch:<words>), intercepted at the top of do_fetch
 * before URL resolution/curl. The op is exec'd with an argv-safe escaped
 * query (single-quote escaping); its stdout goes to one capped temp file
 * in #.desktop, overwritten per search. */
static void yt_sanitize_field(char *f) {
    for (char *q = f; *q; q++) if (*q == '|' || *q == '\n' || *q == '\r' || *q == '\t') *q = ' ';
}
static int publish_youtube_search(const char *query, const char *display_url) {
    char urlbuf[PATH_BUF];
    if (display_url && display_url[0]) snprintf(urlbuf, sizeof(urlbuf), "%s", display_url);
    else snprintf(urlbuf, sizeof(urlbuf), "ytsearch:%s", query);
    char tmp[PATH_BUF];
    FILE *out = atomic_open(g_page_state_path, tmp, sizeof(tmp));
    if (!out) return 0;
    if (display_url && display_url[0])
        fprintf(out, "URL|%s\nTITLE|YouTube\n", urlbuf);
    else
        fprintf(out, "URL|%s\nTITLE|YouTube search: %s\n", urlbuf, query);
    int rows = 0;
    if (query[0]) {
        char respath[PATH_BUF];
        snprintf(respath, sizeof(respath), "%s/#.desktop/nb_ytsearch.tsv", g_house);
        char op[PATH_BUF]; snprintf(op, sizeof(op), "%s/ops/+x/yt_search.+x", g_package_dir);
        char *av[] = { op, (char *)query, "20", NULL };   /* no shell: the query is page text */
        int sysrc = nb_run_argv(av, respath);
        fprintf(stderr, "[ytsearch] op rc=%d q=%.40s\n", sysrc, query);
        if (sysrc == 0) {
            FILE *rf = fopen(respath, "r");
            if (rf) {
                char line[4096];
                while (fgets(line, sizeof(line), rf)) {
                    line[strcspn(line, "\r\n")] = 0;
                    char *t1 = strchr(line, '\t'); if (!t1) continue;
                    char *t2 = strchr(t1 + 1, '\t'); if (!t2) continue;
                    char *t3 = strchr(t2 + 1, '\t'); if (!t3) continue;
                    char *t4 = strchr(t3 + 1, '\t');
                    *t1 = 0; *t2 = 0; *t3 = 0; if (t4) *t4 = 0;
                    const char *vid = line, *title = t1 + 1, *chan = t2 + 1, *len = t3 + 1;
                    const char *thumb = t4 ? t4 + 1 : "";
                    size_t vl = strlen(vid);
                    if (vl < 6 || vl > 20) continue;
                    int ok = 1;
                    for (size_t i = 0; i < vl; i++) {
                        char ch = vid[i];
                        if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-' || ch == '_')) { ok = 0; break; }
                    }
                    if (!ok) continue;
                    char ttl[700], chn[300], ln[64];
                    snprintf(ttl, sizeof(ttl), "%s", title[0] ? title : vid); yt_sanitize_field(ttl);
                    snprintf(chn, sizeof(chn), "%s", chan); yt_sanitize_field(chn);
                    snprintf(ln, sizeof(ln), "%s", len); yt_sanitize_field(ln);
                    /* Thumbnail first as a MEDIA row: collect_page_media sprites it
                     * into an IMG row, and the projector pairs IMG+LINK so the
                     * tile click opens the watch page. */
                    if (strncmp(thumb, "https://", 8) == 0) {
                        char thu[700]; snprintf(thu, sizeof(thu), "%s", thumb); yt_sanitize_field(thu);
                        fprintf(out, "MEDIA|I|%s|%s\n", thu, ttl);
                    }
                    fprintf(out, "LINK|https://www.youtube.com/watch?v=%s|%s\n", vid, ttl);
                    if (chn[0] || ln[0])
                        fprintf(out, "TEXT|%s%s%s\n", chn, (chn[0] && ln[0]) ? " \xC2\xB7 " : "", ln);
                    rows++;
                    if (rows >= 20) break;
                }
                fclose(rf);
            }
        }
        unlink(respath);
    }
    fprintf(stderr, "[ytsearch] rows=%d\n", rows);
    if (!rows)
        fprintf(out, "TEXT|No results (type ytsearch:<words> in the address bar, e.g. ytsearch:lofi beats)\n");
    fclose(out);
    atomic_commit(g_page_state_path, tmp);
    return rows;
}


#define CATALOG_MAX 24

static int json_get_str(const char *obj, const char *end, const char *key, char *out, size_t outsz) {
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\":\"", key);
    const char *k = strstr(obj, pat);
    if (!k || (end && k >= end)) {
        snprintf(pat, sizeof(pat), "\"%s\": \"", key);
        k = strstr(obj, pat);
        if (!k || (end && k >= end)) { out[0] = 0; return 0; }
    }
    k = strchr(k + strlen(key) + 2, '"');
    if (!k) { out[0] = 0; return 0; }
    k++;
    size_t o = 0;
    while (*k && *k != '"' && o + 1 < outsz) {
        if (*k == '\\' && k[1]) { k++; }
        out[o++] = *k++;
    }
    out[o] = 0;
    return o > 0;
}

static long long json_get_ll(const char *obj, const char *end, const char *key) {
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\":", key);
    const char *k = strstr(obj, pat);
    if (!k || (end && k >= end)) return 0;
    k += strlen(pat);
    while (*k == ' ') k++;
    return strtoll(k, NULL, 10);
}

static void strip_html_tags(char *s) {
    char *r = s, *w = s;
    int in = 0;
    while (*r) {
        if (*r == '<') { in = 1; r++; continue; }
        if (*r == '>') { in = 0; r++; continue; }
        if (!in) *w++ = *r;
        r++;
    }
    *w = 0;
    html_decode_entities(s);
    collapse_ws(s);
}

static int parse_4chan_board(const char *url, char *board, size_t board_sz) {
    const char *p = strstr(url, "4chan.org/");
    if (!p) return 0;
    if (!strstr(url, "/catalog")) return 0;
    p += 10; /* 4chan.org/ */
    if (!strncmp(p, "www.", 4)) p += 4;
    const char *slash = strchr(p, '/');
    if (!slash || slash == p) return 0;
    size_t n = (size_t)(slash - p);
    if (n >= board_sz) n = board_sz - 1;
    memcpy(board, p, n);
    board[n] = 0;
    int i;
    for (i = 0; board[i]; i++) {
        if (!((board[i] >= 'a' && board[i] <= 'z') || (board[i] >= '0' && board[i] <= '9'))) return 0;
    }
    return board[0] != 0;
}

static int ingest_4chan_catalog(const char *page_url) {
    char board[32];
    if (!parse_4chan_board(page_url, board, sizeof(board))) return 0;
    char api[256];
    snprintf(api, sizeof(api), "https://a.4cdn.org/%s/catalog.json", board);
    char jsonpath[PATH_BUF];
    snprintf(jsonpath, sizeof(jsonpath), "%s/&.hq-apps/network/tmp/catalog.json", g_house);
    {
        FILE *uf = fopen(g_curl_url_path, "w");
        if (!uf) return 0;
        fprintf(uf, "url = \"%s\"\n", api);
        fclose(uf);
    }
    char cmd[PATH_BUF * 2];
    snprintf(cmd, sizeof(cmd),
        "curl -sL --max-time 12 -A 'Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36' -o '%s' -K '%s'",
        jsonpath, g_curl_url_path);
    if (system(cmd) != 0) return 0;
    FILE *jf = fopen(jsonpath, "r");
    if (!jf) return 0;
    static char json[PAGE_BUF_MAX];
    size_t n = fread(json, 1, sizeof(json) - 1, jf);
    json[n] = 0;
    fclose(jf);
    if (n < 8 || json[0] != '[') return 0;

    char tmp[PATH_BUF];
    FILE *out = atomic_open(g_page_state_path, tmp, sizeof(tmp));
    if (!out) return 0;
    fprintf(out, "URL|%s\nTITLE|/%s/ catalog\n", page_url, board);

    mkdir_p_local(g_media_root);
    int count = 0;
    const char *p = json;
    while (count < CATALOG_MAX && (p = strstr(p, "\"tim\":"))) {
        const char *obj = p;
        while (obj > json && *obj != '{') obj--;
        const char *obj_end = strchr(p, '}');
        if (!obj_end) obj_end = p + 400;
        long long tim = json_get_ll(obj, obj_end, "tim");
        long long no = json_get_ll(obj, obj_end, "no");
        if (tim <= 0) { p += 6; continue; }
        char sub[256] = "", com[256] = "";
        json_get_str(obj, obj_end, "sub", sub, sizeof(sub));
        json_get_str(obj, obj_end, "com", com, sizeof(com));
        strip_html_tags(sub);
        strip_html_tags(com);
        strip_pipes(sub);
        strip_pipes(com);
        const char *lab = sub[0] ? sub : (com[0] ? com : "thread");
        char thumb[PATH_BUF];
        snprintf(thumb, sizeof(thumb), "https://i.4cdn.org/%s/%llds.jpg", board, tim);
        char dir[PATH_BUF];
        snprintf(dir, sizeof(dir), "%s/m%d", g_media_root, count);
        if (fetch_to_sprite(thumb, dir)) {
            fprintf(out, "IMG|%s/#.desktop/nb_sprites/m%d|%s\n", g_house, count, lab);
        } else {
            fprintf(out, "TEXT|%s\n", lab);
        }
        if (no > 0) {
            fprintf(out, "LINK|https://boards.4chan.org/%s/thread/%lld|open thread\n", board, no);
        }
        count++;
        p = obj_end;
    }
    fclose(out);
    atomic_commit(g_page_state_path, tmp);
    return count > 0;
}

/* Phase 1 step 1 (NB-JS worker plan §3/§7): parse the fetched HTML into
 * nb_dom.c's tolerant node tree and serialize it out to fetch.dom (the
 * future worker's input). Produced-but-unused this commit: no behavior
 * change, the manager still uses its linear extractor for rendering.
 * Writes atomically like the rest of the manager. Never blocks or fails
 * a fetch on parse trouble - if serialization fails we just leave the
 * previous fetch.dom (or none) in place. */
static void write_fetch_dom(const char *html, size_t n) {
    char tmp[PATH_BUF];
    FILE *out = atomic_open(g_tmp_dom_path, tmp, sizeof(tmp));
    if (!out) return;
    NbNode *root = nb_parse_html(html, n);
    if (root) {
        long nodes = nb_serialize(out, root);
        fclose(out);
        if (nodes > 0) atomic_commit(g_tmp_dom_path, tmp);
        else unlink(tmp);
        nb_node_free(root);
    } else {
        fclose(out);
        unlink(tmp);
    }
}

/* =====================================================================
 * V4 2026-09-12: YouTube watch-page ingest.
 * "Make the watch page work as normal" - instead of the V3-B bare-video
 * fast path, a youtube.com/watch URL now fetches its page HTML and
 * parses the `ytInitialData` JSON the page itself renders from, the
 * same data YouTube uses to draw the watch page: the clean title, a
 * meta line (channel / subscribers / views / date), the real
 * description, and the end-screen related-video grid (the initial
 * HTML carries 12 endScreenVideoRenderer entries with videoId + thumb;
 * the related *sidebar* is NOT in the initial response).
 *
 * All rows ride the SHARED page.state contract the generic projection/
 * collection layers already handle - nothing renderer-specific, nothing
 * per-app:
 *   main video    MEDIA|V  -> collect_page_media -> VIDEO| (drives V3)
 *   related thumb MEDIA|I + following LINK row   (the chhtml + UI
 *   writers both turn an IMG tailed by a LINK into a tile whose action
 *   is the go:<watch url> - click plays the related video)
 * A related click lands back in do_fetch as go:watch?v=<id>, which is a
 * watch page again, so it renders its own metadata + video. Exactly
 * Chrome/Firefox behavior.
 * ===================================================================== */

static int youtube_watch_page(const char *url) {
    return url && strstr(url, "youtube.com/watch") != NULL;
}

/* ---- tiny path-based JSON reader over a span (no alloc, no tree) --
 * js_path_val() walks paths like
 *   contents.twoColumnWatchNextResults.results.results.contents[0]
 *     .videoPrimaryInfoRenderer.title.runs[0].text
 * (array index = suffix bracket on a key component) and returns the
 * START of the value at that path (NULL on miss). Objects/arrays are
 * scanned to the current level by skipping sibling values; quotes and
 * backslash escapes are honored inside strings. Assumes the same brace
 * matched JSON sub-span the walker is handed (the ytInitialData blob). */

static const char *js_ws(const char *p) {
    if (!p) return NULL;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    return p;
}

static const char *js_str_end(const char *p) {
    if (!p || *p != '"') return NULL;
    p++;
    while (*p) {
        if (*p == '\\') { p += 2; continue; }
        if (*p == '"') return p + 1;
        p++;
    }
    return NULL;
}

/* skip one JSON value starting at p (quote/depth aware); return AFTER it */
static const char *js_value_end(const char *p) {
    p = js_ws(p);
    if (!p) return NULL;
    if (*p == '{' || *p == '[') {
        int depth = 0;
        char q = 0;
        const char *s = p;
        while (*s) {
            if (q) {
                if (*s == q) q = 0;
                else if (*s == '\\') s++;
            } else if (*s == '"') {
                q = '"';
            } else if (*s == '{' || *s == '[') {
                depth++;
            } else if (*s == '}' || *s == ']') {
                depth--;
                if (depth <= 0) return s + 1;
            }
            s++;
        }
        return NULL;
    }
    if (*p == '"') return js_str_end(p);
    while (*p && *p != ',' && *p != '}' && *p != ']') p++;
    return p;
}

/* inside object `{"...":val,...}` - value start for `key`, or NULL.
 * A non-matching key is skipped via js_value_end, so a duplicate key
 * at the same level just wins; nested same-named keys never match. */
static const char *js_obj_val(const char *obj, const char *key) {
    if (!obj || *obj != '{') return NULL;
    const char *p = obj + 1;
    for (;;) {
        p = js_ws(p);
        if (!p || !*p || *p == '}') return NULL;
        const char *ke = js_str_end(p);
        if (!ke) return NULL;
        size_t kl = strlen(key);
        if (kl == (size_t)(ke - p - 2) && memcmp(p + 1, key, kl) == 0) {
            const char *c = js_ws(ke);
            return (c && *c == ':') ? js_ws(c + 1) : NULL;
        }
        p = js_ws(ke);
        if (!p || *p != ':') return NULL;
        p = js_value_end(p + 1);
        if (!p) return NULL;
        if (*p == ',') { p++; continue; }
        return NULL;
    }
}

/* array: value start of element (0-based), or NULL when out of range */
static const char *js_arr_val(const char *arr, int idx) {
    if (!arr || *arr != '[') return NULL;
    const char *p = arr + 1;
    for (int n = 0;; n++) {
        p = js_ws(p);
        if (!p || !*p || *p == ']') return NULL;
        if (n == idx) return p;
        p = js_value_end(p);
        if (!p) return NULL;
        p = js_ws(p);
        if (*p == ',') { p++; continue; }
        return NULL;
    }
}

static const char *js_path_val(const char *v, const char *path) {
    const char *p = path;
    while (v && *p) {
        char key[64];
        int k = 0;
        int idx = -1;
        while (*p && *p != '.' && *p != '[') {
            if (k < (int)sizeof(key) - 1) key[k++] = *p;
            p++;
        }
        key[k] = 0;
        if (*p == '[') {
            idx = 0;
            p++;
            while (*p >= '0' && *p <= '9') { idx = idx * 10 + (*p - '0'); p++; }
            if (*p == ']') p++;
        }
        if (*p == '.') p++;
        if (idx >= 0) {
            /* key component with an index suffix: obj[key] THEN [idx] */
            if (key[0]) { v = js_obj_val(v, key); if (!v) return NULL; v = js_ws(v); }
            v = js_arr_val(v, idx);
            if (!v) return NULL;
        } else {
            v = js_obj_val(v, key);
            if (!v) return NULL;
        }
        v = js_ws(v);
    }
    return v;
}

/* fetch a string value at path; unescape JSON escapes incl \uXXXX
 * (nbsp -> space, bullet -> '-'). Returns 1 on found+non-empty. */
static int js_get_str(const char *json, const char *path, char *out, size_t outsz) {
    out[0] = 0;
    const char *v = js_path_val(json, path);
    if (!v || *v != '"') return 0;
    const char *se = js_str_end(v);
    if (!se) return 0;
    const char *q = v + 1;
    size_t o = 0;
    while (q < se - 1 && o + 1 < outsz) {
        if (*q == '\\' && q + 1 < se) {
            q++;
            switch (*q) {
                case 'n': out[o++] = '\n'; break;
                case 't': out[o++] = '\t'; break;
                case 'r': out[o++] = '\r'; break;
                case 'b': out[o++] = '\b'; break;
                case 'f': out[o++] = '\f'; break;
                case '/': out[o++] = '/'; break;
                case '"': out[o++] = '"'; break;
                case '\\': out[o++] = '\\'; break;
                case 'u': {
                    unsigned u = 0;
                    int h;
                    for (h = 0; h < 4 && q + 1 < se - 1; h++) {
                        q++;
                        int d = 0;
                        if (*q >= '0' && *q <= '9') d = *q - '0';
                        else if (*q >= 'a' && *q <= 'f') d = *q - 'a' + 10;
                        else if (*q >= 'A' && *q <= 'F') d = *q - 'A' + 10;
                        else break;
                        u = (u << 4) | (unsigned)d;
                    }
                    if (u == 0xA0) u = 0x20;        /* nbsp -> space */
                    if (u == 0x2022) u = 0x2D;      /* bullet -> '-' */
                    if (u < 0x80) {
                        if (u >= 0x20) out[o++] = (char)u;
                    } else if (u < 0x800) {
                        out[o++] = (char)(0xC0 | (u >> 6));
                        out[o++] = (char)(0x80 | (u & 0x3F));
                    } else {
                        out[o++] = (char)(0xE0 | (u >> 12));
                        out[o++] = (char)(0x80 | ((u >> 6) & 0x3F));
                        out[o++] = (char)(0x80 | (u & 0x3F));
                    }
                    break;
                }
                default: out[o++] = *q; break;
            }
            q++;
        } else {
            out[o++] = *q++;
        }
    }
    out[o] = 0;
    return o > 0;
}

/* pull the `v=` watch id out of a youtube.com/watch URL */
static void yt_vid_from_url(const char *url, char *out, size_t outsz) {
    out[0] = 0;
    const char *q = strchr(url, '?');
    if (!q) return;
    const char *vp = strstr(q, "v=");
    if (!vp) return;
    vp += 2;
    size_t n = 0;
    while (vp[n] && vp[n] != '&') n++;
    if (n >= outsz) n = outsz - 1;
    memcpy(out, vp, n);
    out[n] = 0;
}

/* strip characters hostile to the page.state row format */
static void yt_sanitize(char *s) {
    char *w = s, *r = s;
    while (*r) {
        if (*r == '|') { r++; continue; }
        if (*r == '\n' || *r == '\r' || *r == '\t') *w++ = ' ';
        else *w++ = *r;
        r++;
    }
    *w = 0;
}

#define YT_WRAP 78
/* one paragraph (no stray \n) -> TEXT| rows, wrapped on spaces */
static void yt_emit_para(FILE *out, char *para, int *lines, int maxlines) {
    collapse_ws(para);
    if (!para[0]) return;
    char *s = para;
    while (*s && *lines < maxlines) {
        size_t L = strlen(s);
        if (L <= YT_WRAP) { fprintf(out, "TEXT|%s\n", s); (*lines)++; break; }
        size_t cut = YT_WRAP;
        while (cut > (size_t)YT_WRAP / 2 && s[cut] && s[cut] != ' ') cut--;
        if (s[cut] == ' ') {
            s[cut] = 0;
            fprintf(out, "TEXT|%s\n", s);
            s += cut + 1;
        } else {
            char save = s[YT_WRAP];
            s[YT_WRAP] = 0;
            fprintf(out, "TEXT|%s\n", s);
            s[YT_WRAP] = save;
            s += YT_WRAP;
        }
        (*lines)++;
    }
}

/* break js-decoded description (paragraphs on \n) into TEXT| rows */
static void yt_emit_desc(FILE *out, const char *desc) {
    static char buf[YT_WRAP * 200 + 8];
    size_t dn = strlen(desc);
    if (dn >= sizeof(buf) - 1) dn = sizeof(buf) - 1;
    memcpy(buf, desc, dn);
    buf[dn] = 0;
    int lines = 0;
    char *par = buf;
    char *p = buf;
    while (p && *p && lines < 120) {
        if (*p == '\n') {
            *p = 0;
            yt_emit_para(out, par, &lines, 120);
            par = p + 1;
        }
        p++;
    }
    if (par && *par) yt_emit_para(out, par, &lines, 120);
}

/* write the full watch-page row set; returns 1 when the fetched HTML
 * carried ytInitialData (a real watch page). */
static int ingest_youtube_watch(const char *html, const char *url, FILE *out) {
    const char *mark = strstr(html, "var ytInitialData");
    if (!mark) return 0;
    const char *eq = strchr(mark, '=');
    if (!eq) return 0;
    const char *j0 = eq + 1;
    while (*j0 == ' ' || *j0 == '\t') j0++;
    if (*j0 != '{') return 0;
    int depth = 0;
    char q = 0;
    const char *je = j0;
    for (; *je; je++) {
        if (q) {
            if (*je == q) q = 0;
            else if (*je == '\\') je++;
        } else if (*je == '"') {
            q = '"';
        } else if (*je == '{') {
            depth++;
        } else if (*je == '}') {
            depth--;
            if (depth == 0) { je++; break; }
        }
    }
    if (depth != 0) return 0;       /* malformed blob - fall back to generic */
    (void)je;                        /* the walker self-bounds on object/value closers */

    static const char *P =
        "contents.twoColumnWatchNextResults.results.results.contents";
    char title[600], chan[600], subs[300], views[300], date[300];
    char desc[YT_WRAP * 200];
    char pat[900];

    snprintf(pat, sizeof(pat), "%s[0].videoPrimaryInfoRenderer.title.runs[0].text", P);
    js_get_str(j0, pat, title, sizeof(title));
    snprintf(pat, sizeof(pat), "%s[0].videoPrimaryInfoRenderer.viewCount.videoViewCountRenderer.viewCount.simpleText", P);
    js_get_str(j0, pat, views, sizeof(views));
    snprintf(pat, sizeof(pat), "%s[0].videoPrimaryInfoRenderer.dateText.simpleText", P);
    js_get_str(j0, pat, date, sizeof(date));
    snprintf(pat, sizeof(pat), "%s[1].videoSecondaryInfoRenderer.owner.videoOwnerRenderer.title.runs[0].text", P);
    js_get_str(j0, pat, chan, sizeof(chan));
    snprintf(pat, sizeof(pat), "%s[1].videoSecondaryInfoRenderer.owner.videoOwnerRenderer.subscriberCountText.simpleText", P);
    js_get_str(j0, pat, subs, sizeof(subs));
    snprintf(pat, sizeof(pat), "%s[1].videoSecondaryInfoRenderer.attributedDescription.content", P);
    js_get_str(j0, pat, desc, sizeof(desc));

    char vid[32];
    yt_vid_from_url(url, vid, sizeof(vid));
    if (!vid[0] && !title[0] && !chan[0]) return 0;   /* not a watch page's shape */
    if (!title[0] && chan[0]) snprintf(title, sizeof(title), "%s", chan);

    yt_sanitize(title);
    yt_sanitize(chan);
    yt_sanitize(subs);
    yt_sanitize(views);
    yt_sanitize(date);

    fprintf(out, "URL|%s\n", url);
    if (vid[0]) {
        /* main video first: collect_page_media sprites the poster and
         * emits the VIDEO| row video_start_if_page_has_video() keys on */
        fprintf(out, "MEDIA|V|https://www.youtube.com/watch?v=%s|https://i.ytimg.com/vi/%s/hqdefault.jpg\n", vid, vid);
    }
    fprintf(out, "TITLE|%s\n", title[0] ? title : "YouTube");
    {
        char meta[900];
        size_t mo = 0;
        const char *parts[4] = { chan, subs, views, date };
        for (int pi = 0; pi < 4; pi++) {
            if (!parts[pi][0]) continue;
            if (mo) {
                if (mo < sizeof(meta) - 3) { meta[mo++] = 0xC2; meta[mo++] = 0xB7; meta[mo++] = ' '; }
            }
            size_t pl = strlen(parts[pi]);
            if (pl >= sizeof(meta) - mo) pl = sizeof(meta) - mo - 1;
            memcpy(meta + mo, parts[pi], pl);
            mo += pl;
        }
        meta[mo] = 0;
        if (meta[0]) fprintf(out, "TEXT|%s\n", meta);
    }
    yt_emit_desc(out, desc);

    /* end-screen related videos: 12 thumbnails from the player overlay */
    for (int i = 0; i < 12; i++) {
        char rp[900], rp2[1000];
        snprintf(rp, sizeof(rp),
            "playerOverlays.playerOverlayRenderer.endScreen.watchNextEndScreenRenderer.results[%d].endScreenVideoRenderer", i);
        char rvid[32], rtitle[700];
        snprintf(rp2, sizeof(rp2), "%s.videoId", rp);
        if (!js_get_str(j0, rp2, rvid, sizeof(rvid))) break;
        snprintf(rp2, sizeof(rp2), "%s.title.simpleText", rp);
        if (!js_get_str(j0, rp2, rtitle, sizeof(rtitle))) snprintf(rtitle, sizeof(rtitle), "Video");
        yt_sanitize(rtitle);
        char shortlab[48];
        snprintf(shortlab, sizeof(shortlab), "%s", rtitle);
        shortlab[40] = 0;
        if (shortlab[0]) {
            fprintf(out, "MEDIA|I|https://i.ytimg.com/vi/%s/hqdefault.jpg|%s\n", rvid, shortlab);
            fprintf(out, "LINK|https://www.youtube.com/watch?v=%s|%s\n", rvid, rtitle);
        }
    }

    return 1;
}

/* Spans phase 1 (2026-10-07, design 2026-10-07-INLINE-SPANS-DESIGN.md),
 * encoder wired 2026-10-09: re-derive rich paragraphs from the split rows
 * the extractor already emitted. A maximal TEXT/LINK run containing >=1
 * LINK becomes one RICH group appended at the end (order-irrelevant: the
 * projector matches groups to runs by paragraph number, not position).
 *
 * ALL-OR-NOTHING: a group is emitted only when every pending row became
 * a segment (nseg == npend) and the run holds >= 2 segments. A truncated
 * group (run longer than RICH_MAX_SEG) or a skipped row (malformed LINK
 * URL) would make the projector's concatenated label disagree with the
 * rows it replaces - so those runs get NO group and render exactly as
 * before. A lone LINK (1 segment) gains nothing from a group row, so it
 * gets none either. Segment text is pipe-sanitized for the row wire
 * format. Bare TEXT runs are skipped, as before. */
#define RICH_MAX_SEG 24
#define RICH_RUN_MAX 64
static void flush_rich_run(char (*pending)[PATH_BUF + 512], int npend, int para_no) {
    typedef struct { int is_link; char text[1024]; char url[PATH_BUF]; } Seg;
    static Seg segs[RICH_MAX_SEG + 1];
    int nseg = 0, has_link = 0;

            nseg = 0; has_link = 0;
            for (int i = 0; i < npend && nseg < RICH_MAX_SEG; i++) {
                if (strncmp(pending[i], "TEXT|", 5) == 0) {
                    char t[1024];
                    snprintf(t, sizeof(t), "%s", pending[i] + 5);
                    for (char *c = t; *c; c++) if (*c == '|') *c = ' ';
                    snprintf(segs[nseg].text, sizeof(segs[nseg].text), "%s", t);
                    segs[nseg].is_link = 0; segs[nseg].url[0] = 0;
                    nseg++;
                } else if (strncmp(pending[i], "LINK|", 5) == 0) {
                    char *b2 = strchr(pending[i] + 5, '|');
                    char u[PATH_BUF] = "", lb[1024] = "";
                    if (b2) {
                        *b2 = 0;
                        snprintf(lb, sizeof(lb), "%s", b2 + 1);
                        snprintf(u, sizeof(u), "%s", pending[i] + 5);
                    } else {
                        snprintf(u, sizeof(u), "%s", pending[i] + 5);
                        snprintf(lb, sizeof(lb), "%s", pending[i] + 5);
                    }
                    for (char *c = u; *c; c++) if (*c == '|') *c = ' ';
                    for (char *c = lb; *c; c++) if (*c == '|') *c = ' ';
                    if (strpbrk(u, " \t\r\n") != NULL) continue;
                    snprintf(segs[nseg].text, sizeof(segs[nseg].text), "%s", lb);
                    snprintf(segs[nseg].url, sizeof(segs[nseg].url), "%s", u);
                    segs[nseg].is_link = 1;
                    nseg++;
                    has_link = 1;
                }
            }
            if (has_link && nseg >= 2 && nseg == npend) {
                FILE *af = fopen(g_page_state_path, "a");
                if (af) {
                    fprintf(af, "RICH|%d|%d\n", nseg, para_no);
                    for (int i = 0; i < nseg; i++)
                        fprintf(af, "RICHSEG|%s|%s|%s\n",
                                segs[i].is_link ? "link" : "text",
                                segs[i].text, segs[i].is_link ? segs[i].url : "");
                    fclose(af);
                }
            }
            npend = 0;
        }
static void append_rich_rows(void) {
    FILE *pf = fopen(g_page_state_path, "r");
    if (!pf) return;
    typedef struct { int is_link; char text[1024]; char url[PATH_BUF]; } Seg;
    static Seg segs[RICH_MAX_SEG + 1];
    char (*pending)[PATH_BUF + 512] = malloc(sizeof(*pending) * RICH_RUN_MAX);
    if (!pending) { fclose(pf); return; }
    int npend = 0;
    int cur_para = 0;
    char line[PATH_BUF + 512];
    while (fgets(line, sizeof(line), pf)) {
        size_t L = strlen(line);
        while (L > 0 && (line[L-1] == '\n' || line[L-1] == '\r')) line[--L] = 0;
        if (strncmp(line, "PARA|", 5) == 0) {
            /* Paragraph boundary closes the previous paragraph's run
             * under ITS number (not the new one): the stamp must equal
             * the number the run's own rows carry in the projector's
             * sweep, or the group can never match. Updating cur_para
             * before flushing stamped every group with the FOLLOWING
             * paragraph's number - live proof: RICH|3|7 for a run whose
             * rows sit between PARA|6 and PARA|7. */
            flush_rich_run(pending, npend, cur_para);
            npend = 0;
            cur_para = atoi(line + 5);
            continue;
        }
        int is_t = strncmp(line, "TEXT|", 5) == 0;
        int is_l = strncmp(line, "LINK|", 5) == 0;
        if ((is_t || is_l) && npend < RICH_RUN_MAX) {
            snprintf(pending[npend], sizeof(pending[0]), "%s", line);
            npend++;
            continue;
        }
        flush_rich_run(pending, npend, cur_para);
        npend = 0;

    }
    flush_rich_run(pending, npend, cur_para);
    fclose(pf);
    free(pending);
}

static int browser_worker_url_allowed(const char *url) {
    if (!g_browser_worker) return 0;
    if (g_browser_worker_explicit) return 1; /* explicit NB_JS_WORKER: all http(s) */
    if (!g_browser_worker_domains[0]) return 1;
    const char *h = strstr(url, "://");
    h = h ? h + 3 : url;
    char host[256]; size_t i = 0;
    while (h[i] && h[i] != '/' && h[i] != ':' && h[i] != '?' && h[i] != '#' && i + 1 < sizeof(host)) { host[i] = h[i]; i++; }
    host[i] = 0;
    for (char *p = host; *p; p++) if (*p >= 'A' && *p <= 'Z') *p = (char)(*p - 'A' + 'a');
    const char *dl = g_browser_worker_domains;
    while (*dl) {
        while (*dl == ' ' || *dl == ',' || *dl == ';' || *dl == '\t') dl++;
        if (!*dl) break;
        const char *e = dl;
        while (*e && *e != ' ' && *e != ',' && *e != ';' && *e != '\t') e++;
        char dom[256]; size_t n = (size_t)(e - dl); if (n >= sizeof(dom)) n = sizeof(dom)-1;
        memcpy(dom, dl, n); dom[n] = 0;
        for (char *p = dom; *p; p++) if (*p >= 'A' && *p <= 'Z') *p = (char)(*p - 'A' + 'a');
        size_t hl = strlen(host), dl2 = strlen(dom);
        if (dl2 > 0 && (strcmp(host, dom) == 0 || (hl > dl2 + 1 && host[hl-dl2-1]=='.' && strcmp(host+hl-dl2, dom)==0))) return 1;
        dl = e;
    }
    return 0;
}

static int yt_hexval(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return c - 'A' + 10;
}
static void do_fetch(const char *url_in, int record_history) {
    /* ytsearch:<query> adapter: results page from ops/yt_search, no fetch. */
    if (strncmp(url_in, "ytsearch:", 9) == 0) {
        publish_status("loading");
        write_chtpm_projection();
        char surl[PATH_BUF];
        snprintf(surl, sizeof(surl), "ytsearch:%s", url_in + 9);
        publish_youtube_search(url_in + 9, NULL);
        collect_page_media(NULL, surl); /* sprite the result thumbnails (IMG rows) */
        if (record_history && g_current_url[0] && strcmp(g_current_url, surl) != 0)
            stack_push(g_back_path, g_current_url);
        snprintf(g_current_url, sizeof(g_current_url), "%s", surl);
        visit_log_append(surl);
        tab_after_fetch_ok(surl);
        publish_status("ready");
        write_chtpm_projection();
        return;
    }
    /* youtube.com adapter routing (2026-12-12): the real site is a
     * Polymer app our engine cannot render (measured: boots, never
     * stamps tiles within budget). Serve our own adapter page from the
     * same youtubei search data instead - home gets trending tiles,
     * /results?search_query= goes to the search op. Watch pages keep
     * the existing ytInitialData adapter further down. */
    {
        const char *hp2 = strstr(url_in, "://");
        const char *hostp = hp2 ? hp2 + 3 : url_in;
        const char *slash = strchr(hostp, '/');
        size_t hlen = slash ? (size_t)(slash - hostp) : strlen(hostp);
        char hostb[128];
        if (hlen > sizeof(hostb) - 1) hlen = sizeof(hostb) - 1;
        memcpy(hostb, hostp, hlen); hostb[hlen] = 0;
        int is_yt_host = !strcmp(hostb, "youtube.com") || !strcmp(hostb, "www.youtube.com") ||
                         !strcmp(hostb, "m.youtube.com") || !strcmp(hostb, "music.youtube.com");
        if (is_yt_host) {
            const char *path = slash ? slash : "";
            const char *qm = strchr(path, '?');
            size_t plen = qm ? (size_t)(qm - path) : strlen(path);
            int is_home = (plen == 0 || (plen == 1 && path[0] == '/'));
            int is_results = (plen == 8 && !strncmp(path, "/results", 8));
            if (is_home || is_results) {
                char query[1024] = "";
                char disp[PATH_BUF];
                if (is_home) {
                    snprintf(query, sizeof(query), "trending");
                    snprintf(disp, sizeof(disp), "https://www.youtube.com/");
                } else {
                    const char *sq = qm ? strstr(qm, "search_query=") : NULL;
                    if (sq) {
                        sq += strlen("search_query=");
                        size_t qi = 0;
                        for (const char *s2 = sq; *s2 && *s2 != '&' && qi + 1 < sizeof(query); s2++) {
                            if (*s2 == '+') query[qi++] = ' ';
                            else if (*s2 == '%' && isxdigit((unsigned char)s2[1]) && isxdigit((unsigned char)s2[2])) {
                                query[qi++] = (char)(yt_hexval(s2[1]) * 16 + yt_hexval(s2[2]));
                                s2 += 2;
                            } else query[qi++] = *s2;
                        }
                        query[qi] = 0;
                    }
                    if (!query[0]) snprintf(query, sizeof(query), "trending");
                    snprintf(disp, sizeof(disp), "%s", url_in);
                }
                publish_status("loading");
                write_chtpm_projection();
                publish_youtube_search(query, disp);
                /* media base MUST be the ytsearch: pseudo-URL, not disp:
                 * collect_page_media fetches+parses real http(s) bases and
                 * would overwrite the adapter rows with a static parse
                 * of youtube.com (measured). Absolute thumb URLs in the
                 * MEDIA rows resolve fine regardless of base. */
                {
                    char mbase[PATH_BUF];
                    snprintf(mbase, sizeof(mbase), "ytsearch:%s", query);
                    collect_page_media(NULL, mbase);
                }
                if (record_history && g_current_url[0] && strcmp(g_current_url, disp) != 0)
                    stack_push(g_back_path, g_current_url);
                snprintf(g_current_url, sizeof(g_current_url), "%s", disp);
                visit_log_append(disp);
                tab_after_fetch_ok(disp);
                publish_status("ready");
                write_chtpm_projection();
                return;
            }
        }
    }
    char url[PATH_BUF];
    if (g_current_url[0]) resolve_url(g_current_url, url_in, url, sizeof(url));
    else snprintf(url, sizeof(url), "%s", url_in);

    publish_status("loading");
    write_chtpm_projection(); /* live X11 window must show loading before curl blocks */

    /* Milestone 4 slice 1: fresh page, fresh form state. Field commits
     * append name=value lines; without this reset a same-named field on
     * the next page would inherit stale values. */
    {
        char ff[PATH_BUF];
        snprintf(ff, sizeof(ff), "%s/#.desktop/network_browser_fields.txt", g_house);
        unlink(ff);
        snprintf(ff, sizeof(ff), "%s/#.desktop/network_browser_checks.txt", g_house);
        unlink(ff);
    }

    /* REAL, NEW 2026-09-12 (V3-B probe, NETWORK-BROWSER-VIDEO-V3-DESIGN.md
     * §3): a bare video URL - youtu.be/..., /watch?v=, direct .mp4/.webm,
     * yt: shortcut - never yields a <video> tag in fetched HTML (YouTube's
     * player is JS-driven; a raw media URL isn't HTML at all), so the page
     * parser could never emit the VIDEO| row that starts the V3 op.
     * Classify the URL itself and publish a poster-less VIDEO| row
     * (sprite_dir is only V2 fallback art; V3 ignores it and blits
     * surface.raw). Checked BEFORE curl so a multi-MB JS-heavy page is
     * never downloaded. Mirrors the image classifier's success shape. */
    if (url_is_video(url) && !youtube_watch_page(url)) {
        publish_status("ready");
        write_chtpm_projection();
        if (publish_direct_video(url)) {
            video_start_if_page_has_video();
            if (record_history && g_current_url[0] && strcmp(g_current_url, url) != 0)
                stack_push(g_back_path, g_current_url);
            snprintf(g_current_url, sizeof(g_current_url), "%s", url);
            visit_log_append(url);
            tab_after_fetch_ok(url);
            write_chtpm_projection();
            return;
        }
        publish_status("error: video start failed");
        return;
    }

    /* Browser-owned navigation (NB_JS_WORKER): skip manager curl/fetch for
     * http(s) GET/POST (including simple multipart). Browser worker live-
     * navigates, handles CF/interstitials, exports cookies to
     * NB_CURL_COOKIES_FILE, and emits RENDER. On hard failure, fall back
     * to normal curl/QuickJS path. */
    if (browser_worker_url_allowed(url) &&
        (strncmp(url, "http://", 7) == 0 || strncmp(url, "https://", 8) == 0)) {
        struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0);
        char btmp[PATH_BUF];
        FILE *bout = atomic_open(g_page_state_path, btmp, sizeof(btmp));
        if (bout) {
            fprintf(bout, "URL|%s\nTITLE|Loading...\n", url);
            fclose(bout);
            atomic_commit(g_page_state_path, btmp);
        }
        { FILE *js = fopen(g_js_script_path, "w"); if (js) fclose(js); }
        { FILE *dm = fopen(g_tmp_dom_path, "w"); if (dm) fclose(dm); }
        { FILE *sf = fopen(g_js_style_path, "w"); if (sf) fclose(sf); }
        g_worker_render[0] = 0;
        int bok = worker_load(g_js_script_path, g_tmp_dom_path, url, "Loading...", g_js_style_path, g_post_body[0] ? "POST" : "GET", g_post_body, g_multipart);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        long bw_ms = (t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000;
        if (bok) {
            /* Adopt worker final URL (redirects) so history/current URL match. */
            {
                const char *wu = strstr(g_worker_render, "\nURL|");
                if (!wu) wu = (strncmp(g_worker_render, "URL|", 4) == 0) ? g_worker_render : NULL;
                else wu++;
                if (wu) {
                    wu += 4;
                    size_t wl = strcspn(wu, "\n");
                    if (wl > 0 && wl < sizeof(url)) { memcpy(url, wu, wl); url[wl] = 0; }
                }
            }
            if (g_browser_worker) {
                char shotbuf[PATH_BUF]; nb_shot_path(shotbuf, sizeof(shotbuf));
                const char *shot = shotbuf;
                char shotcmd[512];
                snprintf(shotcmd, sizeof(shotcmd), "SHOT\n%s", shot);
                if (worker_send(shotcmd, strlen(shotcmd))) {
                    char sresp[1024];
                    if (worker_recv_line_to(sresp, sizeof(sresp), 5000) == 1 && strncmp(sresp, "STATUS ok", 9) == 0) {
                        /* Promote chrome screenshot as main page visual (closer to "same as
                         * regular browser") by injecting it as a top IMG row in render rows. */
                        char newrender[262144];
                        char imgrow[600];
                        snprintf(imgrow, sizeof(imgrow), "IMG|file://%s|browser-render\n", shot);
                        const char *body = g_worker_render;
                        if (strncmp(body, "RENDER\n", 7) == 0) body += 7;
                        /* keep URL/TITLE at top, then screenshot, then rest */
                        const char *after = body;
                        int kept = 0;
                        char head[2048]; size_t hlen = 0; head[0]=0;
                        while (*after && kept < 2) {
                            const char *nl = strchr(after, '\n');
                            size_t ll = nl ? (size_t)(nl - after + 1) : strlen(after);
                            if (strncmp(after, "URL|", 4) == 0 || strncmp(after, "TITLE|", 6) == 0) {
                                if (hlen + ll < sizeof(head)-1) { memcpy(head+hlen, after, ll); hlen+=ll; head[hlen]=0; }
                                kept++;
                            } else break;
                            after = nl ? nl + 1 : after + strlen(after);
                        }
                        snprintf(newrender, sizeof(newrender), "RENDER\n%s%s%s", head, imgrow, after);
                        strncpy(g_worker_render, newrender, sizeof(g_worker_render)-1);
                        g_worker_render[sizeof(g_worker_render)-1] = 0;
                    }
                }
            }
            (void)merge_render_rows();
            collect_page_media(NULL, url);
            video_start_if_page_has_video();
            snprintf(g_browser_worker_loaded_url, sizeof(g_browser_worker_loaded_url), "%s", url);
            fprintf(stderr, "[browser-worker] ok ms=%ld url=%s\n", bw_ms, url);
            goto do_fetch_publish_done;
        }
        fprintf(stderr, "[browser-worker] fail ms=%ld url=%s; falling back to curl\n", bw_ms, url);
        publish_status("loading");
    }
    g_browser_worker_loaded_url[0] = 0;

    {
        FILE *uf = fopen(g_curl_url_path, "w");
        if (!uf) { publish_status("error: could not write curl url file"); return; }
        fprintf(uf, "url = \"");
        for (const char *u = url; *u; u++) {
            if (*u == '"' || *u == '\\') fputc('\\', uf);
            fputc(*u, uf);
        }
        fprintf(uf, "\"\n");
        if (g_multipart[0]) {
            /* Multipart (2026-10-08). curl's config syntax takes one
             * `form` / `form-file` per line; both imply POST. The ordinary
             * fields ride as urlencoded text parts so the server sees the
             * same field names it would for a normal form post, and each
             * uploaded file rides as form-file = "<name>=@<path>".
             * Values are written verbatim into the config (paths come
             * from our own picker), but " and \ are still escaped so a
             * path can never break out of the quoted value. */
            /* urlencoded body: split name=value pairs into real parts.
             * A name that is ALSO an uploaded file is SKIPPED here. curl
             * lets the first `form`/`form-file` for a name win, so
             * emitting both made the PATH the surviving value and the
             * server received `"doc": "/tmp/upload-me.txt"` as a text
             * field with an empty "files" - an upload that looked like
             * it worked and stored nothing. */
            if (g_post_body[0]) {
                const char *b = g_post_body;
                while (*b) {
                    const char *amp = strchr(b, '&');
                    size_t seg = amp ? (size_t)(amp - b) : strlen(b);
                    char kv[2048];
                    if (seg >= sizeof(kv)) seg = sizeof(kv) - 1;
                    memcpy(kv, b, seg); kv[seg] = 0;
                    /* kv is urlencoded name=value; hand it to curl as a
                     * text part and let curl do its own encoding. */
                    char *eq = strchr(kv, '=');
                    if (eq) {
                        *eq = 0;
                        /* percent-decode the name (curl re-encodes names) */
                        char nm[512];
                        url_decode(kv, nm, sizeof(nm));
                        /* is this name one of the uploads? */
                        int is_file = 0;
                        {
                            char mwork[PATH_BUF * 4];
                            snprintf(mwork, sizeof(mwork), "%s", g_multipart);
                            for (char *seg2 = mwork; ; ) {
                                char *n2 = strchr(seg2, '\x1f');
                                if (n2) *n2 = 0;
                                char *e2 = strchr(seg2, '=');
                                if (e2) { *e2 = 0; if (!strcmp(seg2, nm)) is_file = 1; }
                                if (!n2) break;
                                seg2 = n2 + 1;
                            }
                        }
                        if (!is_file) {
                            char val[2048];
                            url_decode(eq + 1, val, sizeof(val));
                            fprintf(uf, "form = \"%s=%s\"\n", nm, val);
                        }
                    }
                    if (!amp) break;
                    b = amp + 1;
                }
            }
            /* the files themselves */
            {
                char work[PATH_BUF * 4];
                snprintf(work, sizeof(work), "%s", g_multipart);
                for (char *seg = work; ; ) {
                    char *nxt = strchr(seg, '\x1f');
                    if (nxt) *nxt = 0;
                    char *eq = strchr(seg, '=');
                    if (eq && eq[1]) {
                        *eq = 0;
                        /* `form = "name=@path"`, NOT `form-file`. Measured
                         * on this box's curl 7.88.1: `form-file` in a config
                         * file is accepted and then SILENTLY DROPPED - the
                         * request goes out with no file at all and the
                         * server reports an empty "files". The `@` prefix
                         * on a plain `form` is the spelling that actually
                         * uploads. Same meaning, one fewer way to look
                         * successful while shipping nothing. */
                        fprintf(uf, "form = \"%s=@", seg);
                        for (const char *u = eq + 1; *u; u++) {
                            if (*u == '"' || *u == '\\') fputc('\\', uf);
                            fputc(*u, uf);
                        }
                        fprintf(uf, "\"\n");
                    }
                    if (!nxt) break;
                    seg = nxt + 1;
                }
            }
        } else if (g_post_body[0]) {
            /* data = implies POST in curl config syntax. Same escaping. */
            fprintf(uf, "data = \"");
            for (const char *u = g_post_body; *u; u++) {
                if (*u == '"' || *u == '\\') fputc('\\', uf);
                fputc(*u, uf);
            }
            fprintf(uf, "\"\n");
        }
        fclose(uf);
    }
    int rc = run_curl_interruptible(g_tmp_html_path, g_curl_url_path);
    if (rc == 2) {
        publish_status("stopped");
        write_chtpm_projection();
        return;
    }

    FILE *hf = fopen(g_tmp_html_path, "r");
    if (rc != 0 || !hf) {
        char st[600];
        snprintf(st, sizeof(st), "error: curl failed (rc=%d) for %s", rc, url);
        publish_status(st);
        if (hf) fclose(hf);
        return;
    }

    static char html[PAGE_BUF_MAX];
    size_t n = fread(html, 1, sizeof(html) - 1, hf);
    html[n] = '\0';
    fclose(hf);
    if (n == 0) {
        /* Empty body: some sites (amazon.com measured 2026-12-09: HTTP 202,
         * 0 bytes) serve a JS bot challenge to fetch clients. Say so on a
         * real error page instead of a bare status, and point at the
         * browser-owned path, which is the client class those sites accept. */
        char etmp[PATH_BUF];
        FILE *ef = atomic_open(g_page_state_path, etmp, sizeof(etmp));
        if (ef) {
            fprintf(ef, "URL|%s\nTITLE|Blocked fetch\n", url);
            fprintf(ef, "TEXT|%s returned an empty response (bot challenge).\n", url);
            fprintf(ef, "TEXT|The site refused the request or returned no content. The QuickJS engine cannot complete this site's bot verification; try again later or open it with another browser.\n");
            fclose(ef);
            atomic_commit(g_page_state_path, etmp);
        }
        publish_status("error: empty fetch (bot challenge?)");
        write_chtpm_projection();
        return;
    }

    /* DOWNLOADS (2026-10-13): a response that says it is an attachment,
     * or that is a media type this window cannot render, is a DOWNLOAD -
     * Chrome's rule, and the rule exists so nobody has to read a ZIP as
     * HTML. Checked BEFORE any parsing, on the FINAL response's headers.
     * The image sniff below is the other half of the same idea and stays
     * where it is: a server that sends no type at all is still handled,
     * by looking at the bytes. */
    {
        char ctype[256], cd[512];
        int have_ctype = downloads_last_header("Content-Type:", ctype, sizeof(ctype));
        int have_cd = downloads_last_header("Content-Disposition:", cd, sizeof(cd));
        int is_attachment = have_cd && strstr(cd, "attachment") != NULL;
        int is_inline_dl = have_cd && !strstr(cd, "attachment") &&
                           strstr(cd, "filename=") != NULL;
        int bad_type = have_ctype && !downloads_is_renderable_type(ctype);
        if (is_attachment || bad_type) {
            /* do_fetch's body file is exactly what we saved. */
            downloads_handle(url, have_ctype ? ctype : "", have_cd ? cd : "",
                             g_tmp_html_path, record_history);
            return;
        }
        (void)is_inline_dl;
    }
    if (looks_image_bytes((const unsigned char *)html, n)) {
        if (!publish_direct_image(url)) {
            publish_status("error: image decode failed");
            return;
        }
        if (record_history && g_current_url[0] && strcmp(g_current_url, url) != 0)
            stack_push(g_back_path, g_current_url);
        snprintf(g_current_url, sizeof(g_current_url), "%s", url);
        visit_log_append(url);
        tab_after_fetch_ok(url);
        publish_status("ready");
        write_chtpm_projection();
        return;
    }

    /* Milestone 4 (2026-10-07): JSON bodies are data, not markup. */
    if (looks_json_text(html, n)) {
        if (!publish_json_text(url, html, n)) {
            publish_status("error: json publish failed");
            return;
        }
        if (record_history && g_current_url[0] && strcmp(g_current_url, url) != 0)
            stack_push(g_back_path, g_current_url);
        snprintf(g_current_url, sizeof(g_current_url), "%s", url);
        visit_log_append(url);
        tab_after_fetch_ok(url);
        publish_status("ready");
        write_chtpm_projection();
        return;
    }

    /* REAL, NEW 2026-09-12 (V3-B probe, NETWORK-BROWSER-VIDEO-V3-DESIGN.md
     * §3): a bare video URL - youtu.be/..., /watch?v=, direct .mp4/.webm,
     * yt: shortcut - never yields a <video> tag in fetched HTML, so the
     * generic page parser below could never emit the VIDEO| row that
     * starts the V3 op. Classify the URL itself and publish a poster-less
     * VIDEO| row (sprite_dir is only V2 fallback art; V3 ignores it).
     * Mirror the image path's commit/history/status shape exactly. */
    if (url_is_video(url) && !youtube_watch_page(url)) {
        if (publish_direct_video(url)) {
            video_start_if_page_has_video();
            if (record_history && g_current_url[0] && strcmp(g_current_url, url) != 0)
                stack_push(g_back_path, g_current_url);
            snprintf(g_current_url, sizeof(g_current_url), "%s", url);
            visit_log_append(url);
            tab_after_fetch_ok(url);
            publish_status("ready");
            write_chtpm_projection();
            return;
        }
    }

    /* V4 2026-09-12: youtube.com/watch page - parse ytInitialData into
     * CORE rows (main video + title + meta + desc), then let the shared
     * layers finish: collect_page_media turns the MEDIA rows into
     * sprite VIDEO|/IMG| rows (fetching the poster/related thumbs),
     * video_start_if_page_has_video() starts the V3 op on the main row. */
    if (youtube_watch_page(url)) {
        char tmpy[PATH_BUF];
        FILE *outy = atomic_open(g_page_state_path, tmpy, sizeof(tmpy));
        int yt_ok = 0;
        if (outy) {
            yt_ok = ingest_youtube_watch(html, url, outy);
            fclose(outy);
            if (yt_ok) {
                atomic_commit(g_page_state_path, tmpy);
                append_css_bg_media(html, url);
                collect_page_media(html, url);
                video_start_if_page_has_video();
                goto do_fetch_publish_done;
            } else {
                unlink(tmpy);            /* bad/odd watch shape - generic parse */
            }
        }
    }

    if (ingest_4chan_catalog(url)) {
        if (record_history && g_current_url[0] && strcmp(g_current_url, url) != 0)
            stack_push(g_back_path, g_current_url);
        snprintf(g_current_url, sizeof(g_current_url), "%s", url);
        visit_log_append(url);
        tab_after_fetch_ok(url);
        publish_status("ready");
        write_chtpm_projection();
        return;
    }


    char tmp[PATH_BUF];
    FILE *out = atomic_open(g_page_state_path, tmp, sizeof(tmp));
    if (!out) { publish_status("error: could not write page state"); return; }
    extract_and_publish(html, url, out);
    fclose(out);
    atomic_commit(g_page_state_path, tmp);
    append_rich_rows();

    write_fetch_dom(html, n);

    {
        char title[512] = "";
        FILE *tf = fopen(g_page_state_path, "r");
        if (tf) {
            char line[PATH_BUF];
            while (fgets(line, sizeof(line), tf)) {
                if (strncmp(line, "TITLE|", 6) == 0) {
                    size_t L = strlen(line + 6);
                    while (L > 0 && (line[6+L-1]=='\n' || line[6+L-1]=='\r')) L--;
                    if (L >= sizeof(title)) L = sizeof(title) - 1;
                    memcpy(title, line + 6, L);
                    title[L] = 0;
                    break;
                }
            }
            fclose(tf);
        }
        run_page_scripts(html, url, title);
        append_css_bg_media(html, url);
        collect_page_media(html, url);
        video_start_if_page_has_video();
    }

    /* shared post-content tail (YT branch jumps here past the generic
     * parse; 4chan keeps its own inline copy) */
do_fetch_publish_done:
    if (record_history && g_current_url[0] && strcmp(g_current_url, url) != 0)
        stack_push(g_back_path, g_current_url);
    snprintf(g_current_url, sizeof(g_current_url), "%s", url);
    visit_log_append(url);
    tab_after_fetch_ok(url);
    publish_status("ready");
    write_chtpm_projection();
}

/* PRINT: render the projected page to a PDF in the app's downloads dir.
 * The manager carries no PDF library, so the heavy lifting lives in
 * ops/nb_print_page.sh (page.state.txt -> PostScript -> ps2pdf); this
 * function only invokes it and reports the outcome - a PRINT row on
 * success (mirrors DL|), an error page otherwise. Never a silent
 * no-op, never a fake success - the downloads contract. */
static void do_print_page(void) {
    char cmd[PATH_BUF * 2 + 64];
    snprintf(cmd, sizeof(cmd), "sh '%s/ops/nb_print_page.sh' '%s' 2>&1",
             g_package_dir, g_house);
    FILE *pp = popen(cmd, "r");
    char out[PATH_BUF * 2] = "";
    if (pp) {
        size_t used = 0;
        while (used < sizeof(out) - 1) {
            size_t n = fread(out + used, 1, sizeof(out) - 1 - used, pp);
            if (n == 0) break;
            used += n;
        }
        out[used] = '\0';
        pclose(pp);
    }
    char tmp[PATH_BUF];
    FILE *f2 = NULL;
    const char *ok = strstr(out, "PRINTED ");
    if (ok) {
        ok += 8;
        const char *tail = strstr(ok, " (");
        char path_out[PATH_BUF] = "";
        long long bytes = 0;
        if (tail) {
            size_t pl = (size_t)(tail - ok);
            if (pl >= sizeof(path_out)) pl = sizeof(path_out) - 1;
            memcpy(path_out, ok, pl);
            path_out[pl] = '\0';
            bytes = atoll(tail + 2);
        } else {
            size_t pl = strlen(ok);
            if (pl >= sizeof(path_out)) pl = sizeof(path_out) - 1;
            memcpy(path_out, ok, pl);
            path_out[pl] = '\0';
            char *nl = strchr(path_out, '\n');
            if (nl) *nl = '\0';
        }
        const char *base = strrchr(path_out, '/');
        base = base ? base + 1 : path_out;
        f2 = atomic_open(g_page_state_path, tmp, sizeof(tmp));
        if (f2) {
            fprintf(f2, "URL|%s\nTITLE|Printed\nPRINT|%s|%lld|%s\n",
                    g_current_url, base, bytes, path_out);
            fclose(f2);
            atomic_commit(g_page_state_path, tmp);
        }
        publish_status("printed");
    } else {
        char msg[900] = "unknown print error";
        const char *e = strstr(out, "ERROR: ");
        if (e) {
            e += 7;
            size_t mi = 0;
            while (e[mi] && e[mi] != '\n' && mi < sizeof(msg) - 1) {
                msg[mi] = e[mi];
                mi++;
            }
            msg[mi] = '\0';
        }
        f2 = atomic_open(g_page_state_path, tmp, sizeof(tmp));
        if (f2) {
            fprintf(f2, "URL|%s\nTITLE|Print failed\nTEXT|%s\n", g_current_url, msg);
            fclose(f2);
            atomic_commit(g_page_state_path, tmp);
        }
        publish_status("error: print failed");
    }
    write_chtpm_projection();
}

static int nb_renderer_pid(void) {
    DIR *d = opendir("/proc");
    if (!d) return -1;
    int best = -1;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        char *end = NULL;
        long pid = strtol(e->d_name, &end, 10);
        if (!end || *end || pid <= 0) continue;
        char exep[64], exe[PATH_BUF];
        snprintf(exep, sizeof(exep), "/proc/%ld/exe", pid);
        ssize_t n = readlink(exep, exe, sizeof(exe) - 1);
        if (n <= 0) continue;
        exe[n] = '\0';
        const char *base = strrchr(exe, '/');
        base = base ? base + 1 : exe;
        if (strncmp(base, "khtpm_core_render", 17) != 0) continue;
        char cmdp[64], cmd[4096];
        snprintf(cmdp, sizeof(cmdp), "/proc/%ld/cmdline", pid);
        FILE *cf = fopen(cmdp, "rb");
        if (!cf) continue;
        size_t r = fread(cmd, 1, sizeof(cmd) - 1, cf);
        fclose(cf);
        if (r == 0) continue;
        cmd[r] = '\0';
        int match = 0;
        for (size_t i = 0; i < r; ) {
            const char *arg = cmd + i;
            size_t al = strlen(arg);
            if (al == 0) { i++; continue; }
            if (strstr(arg, "network-browser-hq")) { match = 1; break; }
            i += al + 1;
        }
        if (match && (int)pid > best) best = (int)pid;
    }
    closedir(d);
    return best;
}

static int nb_relay_send_codes(const int *codes, int n) {
    int pid = nb_renderer_pid();
    if (pid <= 0) return 0;
    char rp[PATH_BUF];
    snprintf(rp, sizeof(rp), "%s/#.desktop/entity_menu_history/%d.txt", g_house, pid);
    FILE *rf = fopen(rp, "a");
    if (!rf) return 0;
    for (int i = 0; i < n; i++) fprintf(rf, "%d\n", codes[i]);
    fclose(rf);
    return 1;
}

static void nb_relay_send_text(const char *text) {
    if (!text) return;
    int pid = nb_renderer_pid();
    if (pid <= 0) return;
    char rp[PATH_BUF];
    snprintf(rp, sizeof(rp), "%s/#.desktop/entity_menu_history/%d.txt", g_house, pid);
    FILE *rf = fopen(rp, "a");
    if (!rf) return;
    for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
        if (*p >= 32 && *p < 127) fprintf(rf, "%d\n", (int)*p);
    }
    fclose(rf);
}

/* EVENT-path hero attach: after a click merge, if the browser-owned page
 * has no browser-render row (navigation changed the URL, so the same-URL
 * preservation in merge_render_rows dropped the old page's hero), take a
 * fresh SHOT and insert it as a MEDIA row right after the URL line, then
 * collect_page_media sprites it. Same-URL in-page clicks keep the preserved
 * row and are refreshed by the periodic path, so this is a no-op then. */
static void browser_render_attach(void) {
    if (!g_browser_worker || g_worker_fd < 0 || !g_current_url[0]) return;
    FILE *pf = fopen(g_page_state_path, "r");
    if (!pf) return;
    char line[PATH_BUF + 512];
    int have = 0;
    while (fgets(line, sizeof(line), pf)) if (strstr(line, "|browser-render")) { have = 1; break; }
    fclose(pf);
    if (have) return;
    char shotbuf[PATH_BUF]; nb_shot_path(shotbuf, sizeof(shotbuf));
    char shotcmd[8192];
    snprintf(shotcmd, sizeof(shotcmd), "SHOT\n%s", shotbuf);
    if (!worker_send(shotcmd, strlen(shotcmd))) return;
    char sresp[1024];
    if (worker_recv_line_to(sresp, sizeof(sresp), 5000) != 1 || strncmp(sresp, "STATUS ok", 9) != 0) return;
    pf = fopen(g_page_state_path, "r");
    if (!pf) return;
    char tmp[PATH_BUF];
    FILE *wf = atomic_open(g_page_state_path, tmp, sizeof(tmp));
    if (!wf) { fclose(pf); return; }
    int inserted = 0;
    while (fgets(line, sizeof(line), pf)) {
        fputs(line, wf);
        if (!inserted && strncmp(line, "URL|", 4) == 0) {
            fprintf(wf, "MEDIA|I|file://%s|browser-render\n", shotbuf);
            inserted = 1;
        }
    }
    if (!inserted) fprintf(wf, "MEDIA|I|file://%s|browser-render\n", shotbuf);
    fclose(pf); fclose(wf);
    atomic_commit(g_page_state_path, tmp);
    collect_page_media(NULL, NULL);
    snprintf(g_browser_worker_loaded_url, sizeof(g_browser_worker_loaded_url), "%s", g_current_url);
}

static void handle_request(void) {
    FILE *f = fopen(g_request_path, "r");
    if (!f) return;
    char line[PATH_BUF];
    int got = (fgets(line, sizeof(line), f) != NULL);
    fclose(f);
    if (!got) return;
    size_t n = strlen(line);
    while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = '\0';
    if (!line[0]) return;

    /* clear immediately - same "truncate so it doesn't re-fire" contract
     * as khtpm_open_hai_manager.c's own handle_request(). */
    FILE *cf = fopen(g_request_path, "w");
    if (cf) fclose(cf);

    /* devtools console EVAL: the address bar writes "go:<typed>", so a
     * typed "eval:<js>" arrives as "go:eval:<js>" here (nb_write_go.sh
     * keeps the go: prefix). Must be matched BEFORE the generic go: branch. */
    if (strncmp(line, "go:eval:", 8) == 0) {
        publish_status(worker_eval(line + 8) ? "ready" : "eval error");
        (void)merge_render_rows();
        /* eval-drawn canvases arrive as MEDIA rows - sprite them here;
         * the fetch path collects in do_fetch, eval never goes there. */
        collect_page_media(NULL, NULL);
        write_chtpm_projection();
    } else if (strncmp(line, "eval:", 5) == 0) {
        publish_status(worker_eval(line + 5) ? "ready" : "eval error");
        (void)merge_render_rows();
        collect_page_media(NULL, NULL);
        write_chtpm_projection();
    } else if (strncmp(line, "scroll:", 7) == 0) {
        const char *arg = line + 7;
        int dy = 0;
        if (strcmp(arg, "down") == 0) dy = 600;
        else if (strcmp(arg, "up") == 0) dy = -600;
        else dy = atoi(arg);
        publish_status(worker_scroll(dy) ? "ready" : "scroll error");
        (void)merge_render_rows();
        write_chtpm_projection();
    } else if (strncmp(line, "key:", 4) == 0) {
        publish_status(worker_key(line + 4) ? "ready" : "key error");
        (void)merge_render_rows();
        write_chtpm_projection();
    } else if (strncmp(line, "type:", 5) == 0) {
        publish_status(worker_type(line + 5) ? "ready" : "type error");
        (void)merge_render_rows();
        write_chtpm_projection();
    } else if (strncmp(line, "click:", 6) == 0) {
        /* khtpm click on a rendered content row -> a real DOM event in the
         * worker. Payload: "click:<selector>[:<type>]". The worker resolves the
         * selector with document.querySelector and dispatches a bubbling
         * Event, then re-renders, so whatever the page's handler changed shows
         * up in the projection without a reload. */
        char *sel = line + 6;
        char *colon = strchr(sel, ':');
        char type[32] = "click";
        const char *value = NULL;
        if (colon) {
            *colon = 0;
            char *vcolon = strchr(colon + 1, ':');
            if (vcolon) {
                *vcolon = 0;
                value = vcolon + 1;
            }
            snprintf(type, sizeof(type), "%s", colon + 1);
            if (!type[0]) snprintf(type, sizeof(type), "click");
        }
        {
            char prev_url[PATH_BUF]; snprintf(prev_url, sizeof(prev_url), "%s", g_current_url);
            if (worker_event(sel, type, value)) {
                publish_status("ready");
                (void)merge_render_rows();
                browser_render_attach();
                if (g_current_url[0] && prev_url[0] && strcmp(g_current_url, prev_url) != 0)
                    stack_push(g_back_path, prev_url);
                write_ui_projection();
            } else {
                publish_status("event failed");
            }
        }
    } else if (strncmp(line, "go:", 3) == 0) {
        char target[PATH_BUF];
        go_target_or_search(target, sizeof(target), line + 3);
        stack_clear(g_forward_path);
        g_post_body[0] = 0;
        do_fetch(target, 1);
    } else if (strncmp(line, "upload:", 7) == 0) {
        /* Multipart upload with real files (2026-10-08). Line shape is
         *   upload:<action-url><TAB><url-encoded body><TAB><name>=<path>...
         * written by nb_write_submit.sh when any committed FILE value is
         * an existing regular file. The encoded body carries the ordinary
         * fields; each name=path pair becomes a curl `form` (text) +
         * `form-file` (the bytes), so the server receives the FILE, not
         * the path string. */
        char target[PATH_BUF];
        const char *rest = line + 7;
        const char *tab1 = strchr(rest, '\t');
        if (!tab1) { publish_status("error: malformed upload"); return; }
        size_t ulen = (size_t)(tab1 - rest);
        if (ulen >= sizeof(target)) ulen = sizeof(target) - 1;
        memcpy(target, rest, ulen); target[ulen] = 0;

        /* clear the stash, then fill it with the multipart plan */
        g_post_body[0] = 0;
        /* tab2 = body, then repeated TAB name=path */
        const char *tab2 = strchr(tab1 + 1, '\t');
        if (tab2) {
            size_t blen = (size_t)(tab2 - (tab1 + 1));
            if (blen >= sizeof(g_post_body)) blen = sizeof(g_post_body) - 1;
            memcpy(g_post_body, tab1 + 1, blen); g_post_body[blen] = 0;
            const char *p = tab2 + 1;
            while (*p) {
                const char *nl = strchr(p, '\n');
                size_t l = nl ? (size_t)(nl - p) : strlen(p);
                if (l > 1 && *p != '=') {
                    char pair[PATH_BUF * 2];
                    if (l >= sizeof(pair)) l = sizeof(pair) - 1;
                    memcpy(pair, p, l); pair[l] = 0;
                    char *eq = strchr(pair, '=');
                    if (eq) {
                        *eq = 0;
                        /* files are joined with \x1f so one request can
                         * carry several, and the curl writer below turns
                         * each into a form-file entry. */
                        if (!g_multipart[0]) snprintf(g_multipart, sizeof(g_multipart), "%s=%s", pair, eq + 1);
                        else {
                            size_t ml = strlen(g_multipart);
                            snprintf(g_multipart + ml, sizeof(g_multipart) - ml, "\x1f%s=%s", pair, eq + 1);
                        }
                    }
                }
                if (!nl) break;
                p = nl + 1;
            }
        }
        stack_clear(g_forward_path);
        if (g_current_url[0]) {
            char resolved[PATH_BUF];
            resolve_url(g_current_url, target, resolved, sizeof(resolved));
            snprintf(target, sizeof(target), "%s", resolved);
        }
        do_fetch(target, 1);
        g_post_body[0] = 0;
        g_multipart[0] = 0;
    } else if (strncmp(line, "post:", 5) == 0) {
        /* Milestone 4 slice 2: POST form submission. Line shape is
         * post:<action-url><TAB><url-encoded body> (written by
         * nb_write_submit.sh). Flows through the same do_fetch with a
         * body stashed for the curl config writer. */
        char target[PATH_BUF];
        const char *tab = strchr(line + 5, '\t');
        if (tab) {
            size_t ulen = (size_t)(tab - (line + 5));
            if (ulen >= sizeof(target)) ulen = sizeof(target) - 1;
            memcpy(target, line + 5, ulen); target[ulen] = 0;
            snprintf(g_post_body, sizeof(g_post_body), "%s", tab + 1);
        } else {
            snprintf(target, sizeof(target), "%s", line + 5);
            g_post_body[0] = 0;
        }
        stack_clear(g_forward_path);
        if (g_current_url[0]) {
            char resolved[PATH_BUF];
            resolve_url(g_current_url, target, resolved, sizeof(resolved));
            snprintf(target, sizeof(target), "%s", resolved);
        }
        do_fetch(target, 1);
        g_post_body[0] = 0;
    } else if (strcmp(line, "back:") == 0 || strcmp(line, "back") == 0) {
        char prev[PATH_BUF];
        if (stack_pop(g_back_path, prev, sizeof(prev))) {
            if (g_current_url[0]) stack_push(g_forward_path, g_current_url);
            do_fetch(prev, 0);
        } else publish_status("error: no history");
    } else if (strcmp(line, "forward:") == 0 || strcmp(line, "forward") == 0) {
        char next[PATH_BUF];
        if (stack_pop(g_forward_path, next, sizeof(next))) {
            if (g_current_url[0]) stack_push(g_back_path, g_current_url);
            do_fetch(next, 0);
        } else publish_status("error: no forward");
    } else if (request_line_is_stop(line)) {
        publish_status("stopped");
    } else if (strncmp(line, "sidetoggle:", 11) == 0) {
        sides_toggle(line + 11);
        write_ui_projection();
    } else if (strcmp(line, "reload:") == 0 || strcmp(line, "reload") == 0) {
        if (g_current_url[0]) do_fetch(g_current_url, 0);
        else publish_status("error: nothing to reload");
    } else if (strcmp(line, "print:") == 0 || strcmp(line, "print") == 0) {
        do_print_page();
    } else if (strncmp(line, "find:", 5) == 0) {
        const char *q = line + 5;
        int seq[2] = {27, 6}; /* Esc clear, Ctrl+F arm */
        nb_relay_send_codes(seq, 2);
        nb_relay_send_text(q);
        int enter = 13;
        nb_relay_send_codes(&enter, 1);
    } else if (strcmp(line, "find-next:") == 0 || strcmp(line, "find-next") == 0) {
        int enter = 13;
        nb_relay_send_codes(&enter, 1);
    } else if (strcmp(line, "find-clear:") == 0 || strcmp(line, "find-clear") == 0) {
        int esc = 27;
        nb_relay_send_codes(&esc, 1);
    } else if (strcmp(line, "bookmark:") == 0 || strcmp(line, "bookmark") == 0) {
        char title[512];
        load_page_title(title, sizeof(title));
        if (g_current_url[0]) { bookmark_add(g_current_url, title); publish_status("ready"); }
        else publish_status("error: nothing to bookmark");
    } else if (strncmp(line, "delhist:", 8) == 0) {
        history_delete_at(atoi(line + 8));
    } else if (strcmp(line, "clearhist:") == 0 || strcmp(line, "clearhist") == 0) {
        history_clear_all();
    } else if (strcmp(line, "clearautofill:") == 0 || strcmp(line, "clearautofill") == 0) {
        autofill_clear_all();
    } else if (strncmp(line, "tab:", 4) == 0) {
        tab_switch(atoi(line + 4));
    } else if (strcmp(line, "newtab:") == 0 || strcmp(line, "newtab") == 0) {
        tab_new();
    } else if (strcmp(line, "closetab:") == 0 || strcmp(line, "closetab") == 0) {
        tab_close_current();
    } else if (strcmp(line, "video:stop") == 0) {
        video_stop_all();
        publish_status("video stopped");
    } else if (strcmp(line, "video:pause") == 0 && g_video_sess[0]) {
        char cmd[PATH_BUF * 2];
        const char *poke = g_video_v3 && g_video_play_path[0] ? g_video_play_path : g_video_player_path;
        snprintf(cmd, sizeof(cmd), "'%s' --pause '%s' >/dev/null 2>&1", poke, g_video_sess);
        (void)system(cmd);
        publish_status("video paused");
    } else if (strcmp(line, "video:resume") == 0 && g_video_sess[0]) {
        char cmd[PATH_BUF * 2];
        const char *poke = g_video_v3 && g_video_play_path[0] ? g_video_play_path : g_video_player_path;
        snprintf(cmd, sizeof(cmd), "'%s' --resume '%s' >/dev/null 2>&1", poke, g_video_sess);
        (void)system(cmd);
        publish_status("video playing");
    }
}

/* rung-6 slice 2: run the worker's pending NAV request (set when page JS
 * called location.assign/replace/reload, history.back/forward/go, or
 * pushState/replaceState). Duplicates the request-file contract so JS
 * navigation and toolbar navigation funnel through the SAME do_fetch /
 * back/forward stacks. GO = link-like (pushes current onto Back + clears
 * Forward, visits the log). REPLACE = navigate without a history entry.
 * RELOAD = re-fetch current. BACK/FORWARD walk the file stacks (count>1
 * for history.go(n)). ADDR = address-bar only, no fetch (pushState). */
static void consume_pending_nav(void) {
    if (!g_pending_nav_kind[0]) return;
    char kind[16], url[PATH_BUF];
    int count = g_pending_nav_count;
    snprintf(kind, sizeof(kind), "%s", g_pending_nav_kind);
    snprintf(url, sizeof(url), "%s", g_pending_nav_url);
    g_pending_nav_kind[0] = 0; g_pending_nav_url[0] = 0; g_pending_nav_count = 1;
    if (count < 1) count = 1;
    if (count > 8) count = 8;

    if (strcmp(kind, "GO") == 0) {
        if (!url[0]) return;
        stack_clear(g_forward_path);
        do_fetch(url, 1);
    } else if (strcmp(kind, "REPLACE") == 0) {
        if (!url[0]) return;
        do_fetch(url, 0);
    } else if (strcmp(kind, "RELOAD") == 0) {
        if (g_current_url[0]) do_fetch(g_current_url, 0);
        else publish_status("error: nothing to reload");
    } else if (strcmp(kind, "BACK") == 0) {
        for (int i = 0; i < count; i++) {
            char prev[PATH_BUF];
            if (!stack_pop(g_back_path, prev, sizeof(prev))) break;
            if (g_current_url[0]) stack_push(g_forward_path, g_current_url);
            do_fetch(prev, 0);
        }
    } else if (strcmp(kind, "FORWARD") == 0) {
        for (int i = 0; i < count; i++) {
            char next[PATH_BUF];
            if (!stack_pop(g_forward_path, next, sizeof(next))) break;
            if (g_current_url[0]) stack_push(g_back_path, g_current_url);
            do_fetch(next, 0);
        }
    } else if (strcmp(kind, "ADDR") == 0) {
        /* pushState/replaceState: update what the address bar shows, no
         * fetch and no history-stack change (the projection picks the new
         * URL up on this tick's write_chtpm_projection()). */
        if (!url[0]) return;
        snprintf(g_current_url, sizeof(g_current_url), "%s", url);
        if (g_tab_count > 0 && g_tab_current >= 0 && g_tab_current < g_tab_count)
            snprintf(g_tabs[g_tab_current].url, sizeof(g_tabs[g_tab_current].url), "%s", url);
    }
}

/* REAL, NEW 2026-09-01 - write live .chtpm projection from manager state
 * (ported from khtpm_open_hai_manager.c's own pattern). Regenerates
 * the .chtpm file every main-loop tick from the manager's real published
 * state (current URL, page content, status), using only generic tags
 * (sidebar/panel/scrolllist/item/text) - zero new renderer C. The
 * renderer picks it up via reparse_chtpm_if_changed(). */
static void write_chtpm_projection(void) {
    if (g_mode_ui) { write_ui_projection(); return; }
    char *buf = malloc(262144);
    if (!buf) return;
    size_t cap = 262144, len = 0;
    char go_head[PATH_BUF + 64];
    snprintf(go_head, sizeof(go_head), "'%s/ops/nb_write_go.sh' 'go'", g_package_dir);
#define NB_APPEND(...) do { \
        int _n = snprintf(buf + len, cap - len, __VA_ARGS__); \
        if (_n > 0) len += (size_t)_n < cap - len ? (size_t)_n : cap - len - 1; \
    } while (0)

    NB_APPEND("<!-- network-browser-hq.chtpm - REAL, GENERATED PROJECTION.\n");
    NB_APPEND("     Written by network_browser_manager.c's own write_chtpm_projection()\n");
    NB_APPEND("     every real main-loop tick - DO NOT HAND-EDIT, changes are\n");
    NB_APPEND("     overwritten within ~300ms. See that function's own header\n");
    NB_APPEND("     comment for the real design this answers to. -->\n");
    NB_APPEND("<window label=\"Network Browser\" class=\"network-browser\">\n  <module src=\"&.hq-apps/network/+x/network_browser_manager.+x\"/>\n  <page name=\"main\">\n");

    /* REAL FIX 2026-09-01 (live report: "network browser has no x") -
     * layout_sidebar_panel() (khtpm_core_render.c) only adds the real
     * generic chrome X/! buttons when BOTH <sidebar> AND <panel> exist
     * in the page - a bare <page> with no sidebar (as this projection
     * used to emit) silently falls through to the flat-list layout
     * with zero chrome, by design (see that function's own early
     * `if (!sidebar || !panel) return 0;`). Real fix: give it a real,
     * minimal <sidebar> so it qualifies for the SAME generic mechanism
     * every other sidebar+panel window already gets - zero new C. */
    /* Sidebar: Bookmarks then History (visit log, not the Back stack).
     * Toolbar items live in the panel row so they sit at the top of
     * the content pane, not in the left column. class=quiet is kept
     * for look; nav [ ]N badges stay on the item (house rule). */
    NB_APPEND("    <sidebar>\n      <text label=\"Bookmarks\"/>\n");
    NB_APPEND("      <scrolllist>\n");
    {
        FILE *bf = fopen(g_bookmark_path, "r");
        int bi = 0;
        if (bf) {
            char bline[PATH_BUF];
            while (fgets(bline, sizeof(bline), bf) && bi < 32) {
                size_t L = strlen(bline);
                while (L > 0 && (bline[L-1]=='\n' || bline[L-1]=='\r')) bline[--L] = 0;
                if (strncmp(bline, "BOOKMARK | ", 11) != 0) continue;
                char *rest = bline + 11;
                char *sep = strstr(rest, " | ");
                if (!sep) continue;
                *sep = 0;
                char *burl = sep + 3;
                char lab_esc[600], act_esc[PATH_BUF * 6];
                xml_escape(rest[0] ? rest : burl, lab_esc, sizeof(lab_esc));
                chtpm_action(go_head, burl, act_esc, sizeof(act_esc));
                NB_APPEND("        <item id=\"bm%d\" label=\"%s\" action=\"%s\"/>\n",
                          bi, lab_esc, act_esc);
                bi++;
            }
            fclose(bf);
        }
        if (bi == 0)
            NB_APPEND("        <text label=\"No bookmarks yet\"/>\n");
    }
    NB_APPEND("      </scrolllist>\n");
    NB_APPEND("      <text label=\"History\"/>\n");
    NB_APPEND("      <scrolllist>\n");
    {
        /* File order is oldest-first (append). Show newest first, cap 32. */
        char hlines[256][PATH_BUF];
        int hn = 0;
        FILE *hf = fopen(g_visit_log_path, "r");
        if (hf) {
            while (hn < 256 && fgets(hlines[hn], PATH_BUF, hf)) {
                size_t L = strlen(hlines[hn]);
                while (L > 0 && (hlines[hn][L-1]=='\n' || hlines[hn][L-1]=='\r')) hlines[hn][--L] = 0;
                if (hlines[hn][0]) hn++;
            }
            fclose(hf);
        }
        int shown = 0;
        int hi;
        for (hi = hn - 1; hi >= 0 && shown < 32; hi--) {
            char lab_esc[600], act_esc[PATH_BUF * 6];
            xml_escape(hlines[hi], lab_esc, sizeof(lab_esc));
            chtpm_action(go_head, hlines[hi], act_esc, sizeof(act_esc));
            NB_APPEND("        <item id=\"hist%d\" label=\"%s\" action=\"%s\"/>\n",
                      shown, lab_esc, act_esc);
            shown++;
        }
        if (shown == 0)
            NB_APPEND("        <text label=\"No history yet\"/>\n");
    }
    NB_APPEND("      </scrolllist>\n    </sidebar>\n");
    NB_APPEND("    <panel>\n");
    /* Toolbar then address (cli_io class=top so the generic layout
     * pins it at y_cursor, not the bottom composer). */
    NB_APPEND("      <row class=\"toolbar\">\n");
    NB_APPEND("        <item id=\"nb-back\" class=\"quiet\" label=\"Back\" action=\"'%s/ops/nb_write_back.sh' 'back'\"/>\n", g_package_dir);
    NB_APPEND("        <item id=\"nb-fwd\" class=\"quiet\" label=\"Forward\" action=\"'%s/ops/nb_write_forward.sh' 'forward'\"/>\n", g_package_dir);
    NB_APPEND("        <item id=\"nb-stop\" class=\"quiet\" label=\"Stop\" action=\"'%s/ops/nb_write_stop.sh' 'stop'\"/>\n", g_package_dir);
    NB_APPEND("        <item id=\"nb-reload\" class=\"quiet\" label=\"Reload\" action=\"'%s/ops/nb_write_reload.sh' 'reload'\"/>\n", g_package_dir);
    NB_APPEND("        <item id=\"nb-home\" class=\"quiet\" label=\"Home\" action=\"'%s/ops/nb_write_go.sh' 'go' 'https://example.com'\"/>\n", g_package_dir);
    NB_APPEND("        <item id=\"nb-bm\" class=\"quiet\" label=\"Bookmark\" action=\"'%s/ops/nb_write_bookmark.sh' 'bookmark'\"/>\n", g_package_dir);
    NB_APPEND("        <item id=\"nb-close\" class=\"quiet\" label=\"Close tab\" action=\"'%s/ops/nb_write_closetab.sh' 'closetab'\"/>\n", g_package_dir);
    NB_APPEND("      </row>\n");
    /* Second toolbar row = tab strip. Same generic class=toolbar so the
     * existing renderer lays it as one ROW_H of equal-width items.
     * Numbered [ ]N badges stay visible (house rule). */
    NB_APPEND("      <row class=\"toolbar\">\n");
    {
        int ti;
        for (ti = 0; ti < g_tab_count; ti++) {
            const char *src = g_tabs[ti].title[0] ? g_tabs[ti].title
                : (g_tabs[ti].url[0] ? g_tabs[ti].url : "Network Browser");
            char shortlab[24];
            size_t sl = strlen(src);
            if (sl > 18) {
                memcpy(shortlab, src, 18);
                shortlab[18] = 0;
            } else {
                memcpy(shortlab, src, sl + 1);
            }
            if (ti == g_tab_current && shortlab[0] && strlen(shortlab) < 18) {
                /* mark current without hiding the label */
                char marked[24];
                snprintf(marked, sizeof(marked), "*%s", shortlab);
                snprintf(shortlab, sizeof(shortlab), "%s", marked);
            }
            char lab_esc[64];
            xml_escape(shortlab, lab_esc, sizeof(lab_esc));
            NB_APPEND("        <item id=\"tab%d\" class=\"quiet\" label=\"%s\" action=\"'%s/ops/nb_write_tab.sh' 'tab' '%d'\"/>\n",
                      ti, lab_esc, g_package_dir, ti);
        }
        NB_APPEND("        <item id=\"nb-newtab\" class=\"quiet\" label=\"New tab\" action=\"'%s/ops/nb_write_newtab.sh' 'newtab'\"/>\n", g_package_dir);
    }
    NB_APPEND("      </row>\n");

    /* Address bar input - generic <cli_io> mechanism.
     * REAL FIX 2026-09-01, found while packaging this app for the
     * co-work reference repo: this baked-in action path was missing
     * "ops/" - nb_write_go.sh has always lived at ops/nb_write_go.sh,
     * never directly under &.hq-apps/network/. Since this ran through
     * a real shell command with stderr redirected to /dev/null, the
     * wrong path failed completely silently - the address bar and
     * every content link have been non-functional since this file was
     * written, with zero visible symptom beyond "nothing happens."
     * REAL, NEW 2026-09-02 - class="top nb-address": top pins under
     * the toolbar; nb-address is the existing CSS color rule. */
    {
        const char *shown = g_current_url[0] ? g_current_url : "URL: ";
        char url_esc[PATH_BUF];
        xml_escape(shown, url_esc, sizeof(url_esc));
        NB_APPEND("      <cli_io id=\"address\" class=\"top nb-address\" target_id=\"address\" label=\"%s\" action=\"'%s/ops/nb_write_go.sh' 'go' '%s'\"/>\n",
                  url_esc, g_package_dir, g_chtpm_output_path);
    }

    /* Status line - read from status file */
    char status_line[256] = "idle";
    FILE *sf = fopen(g_status_path, "r");
    if (sf) {
        if (fgets(status_line, sizeof(status_line), sf)) {
            size_t n = strlen(status_line);
            while (n > 0 && (status_line[n-1] == '\n' || status_line[n-1] == '\r')) status_line[--n] = '\0';
        }
        fclose(sf);
    }
    char status_esc[300];
    xml_escape(status_line, status_esc, sizeof(status_esc));
    NB_APPEND("      <text id=\"status\" class=\"nb-status\" label=\"Status: %s\"/>\n", status_esc);

    /* Content area - scrollable list of page content */
    NB_APPEND("      <scrolllist class=\"from-top nb-content\">\n");

    /* Read page state, then project: consecutive IMG/VIDEO runs wrap
     * into ONE generic <row class="sprite-grid-row"> (renderer wraps
     * to fill width). Isolated single images stay a lone <item>.
     * Thread LINK after an IMG becomes that item's action=. */
#define NB_STATE_MAX 400
    {
        FILE *pf = fopen(g_page_state_path, "r");
        static char kinds[NB_STATE_MAX][8];
        static char f1[NB_STATE_MAX][1024];
        static char f2[NB_STATE_MAX][600];
        static char f3[NB_STATE_MAX][1024];
        int nst = 0;
        if (pf) {
            char line[PATH_BUF + 512];
            while (fgets(line, sizeof(line), pf) && nst < NB_STATE_MAX) {
                size_t n = strlen(line);
                while (n > 0 && (line[n-1] == '\n' || line[n-1] == '\r')) line[--n] = '\0';
                char *bar = strchr(line, '|');
                if (!bar) continue;
                *bar = '\0';
                char *rest = bar + 1;
                snprintf(kinds[nst], sizeof(kinds[nst]), "%s", line);
                f1[nst][0] = f2[nst][0] = f3[nst][0] = '\0';
                if (strcmp(line, "TITLE") == 0 || strcmp(line, "TEXT") == 0) {
                    snprintf(f1[nst], sizeof(f1[nst]), "%s", rest);
                } else if (strcmp(line, "LINK") == 0) {
                    char *bar2 = strchr(rest, '|');
                    if (bar2) { *bar2 = '\0'; snprintf(f2[nst], sizeof(f2[nst]), "%s", bar2 + 1); }
                    snprintf(f1[nst], sizeof(f1[nst]), "%s", rest);
                } else if (strcmp(line, "IMG") == 0) {
                    // New wire: IMG|<src>|<w>|<h>|<path>|<alt> (decoded) vs old IMG|<src>|<alt>
                    char *q1 = strchr(rest, '|');
                    if (q1) {
                        *q1 = '\0';
                        snprintf(f1[nst], sizeof(f1[nst]), "%s", rest);
                        char *q2 = q1 + 1;
                        char *q3 = strchr(q2, '|');
                        char *q4 = q3 ? strchr(q3+1, '|') : NULL;
                        char *q5 = q4 ? strchr(q4+1, '|') : NULL;
                        if (q3 && q4 && q5) {
                            *q3 = '\0'; *q4 = '\0'; *q5 = '\0';
                            snprintf(f2[nst], sizeof(f2[nst]), "%s", q4+1);
                            snprintf(f3[nst], sizeof(f3[nst]), "%s", q5+1);
                        } else {
                            snprintf(f2[nst], sizeof(f2[nst]), "%s", q2);
                            f3[nst][0] = '\0';
                        }
                    } else {
                        snprintf(f1[nst], sizeof(f1[nst]), "%s", rest);
                        f2[nst][0] = '\0'; f3[nst][0] = '\0';
                    }
                } else if (strcmp(line, "VIDEO") == 0) {
                    char *bar2 = strchr(rest, '|');
                    snprintf(f1[nst], sizeof(f1[nst]), "%s", rest);
                    if (bar2) {
                        *bar2 = '\0';
                        snprintf(f1[nst], sizeof(f1[nst]), "%s", rest);
                        char *vurl = bar2 + 1;
                        char *bar3 = strchr(vurl, '|');
                        if (bar3) { *bar3 = '\0'; snprintf(f3[nst], sizeof(f3[nst]), "%s", bar3 + 1); }
                        snprintf(f2[nst], sizeof(f2[nst]), "%s", vurl);
                    }
                } else {
                    continue;
                }
                nst++;
            }
            fclose(pf);
        }
        int row_count = 0;
        int i = 0;
        while (i < nst) {
            int is_media = (strcmp(kinds[i], "IMG") == 0 || strcmp(kinds[i], "VIDEO") == 0);
            if (!is_media) {
                char content_esc[600];
                if (strcmp(kinds[i], "TITLE") == 0) {
                    xml_escape(f1[i], content_esc, sizeof(content_esc));
                    NB_APPEND("      <text id=\"title%d\" class=\"page-title\" label=\"%s\"/>\n", row_count, content_esc);
                } else if (strcmp(kinds[i], "TEXT") == 0) {
                    xml_escape(f1[i], content_esc, sizeof(content_esc));
                    NB_APPEND("      <text id=\"text%d\" label=\"%s\"/>\n", row_count, content_esc);
                } else if (strcmp(kinds[i], "LINK") == 0) {
                    char link_text_esc[600], act_esc[PATH_BUF * 6];
                    xml_escape(f2[i][0] ? f2[i] : f1[i], link_text_esc, sizeof(link_text_esc));
                    chtpm_action(go_head, f1[i], act_esc, sizeof(act_esc));
                    NB_APPEND("      <item id=\"link%d\" label=\"%s\" action=\"%s\"/>\n",
                              row_count, link_text_esc, act_esc);
                }
                row_count++;
                i++;
                continue;
            }
            /* Collect a consecutive IMG/VIDEO run; a LINK immediately
             * after an IMG is that tile's action, not its own row. */
            int run_start = i;
            static int run_idx[NB_STATE_MAX];
            static char run_act[NB_STATE_MAX][1024];
            int nrun = 0;
            while (i < nst && (strcmp(kinds[i], "IMG") == 0 || strcmp(kinds[i], "VIDEO") == 0)) {
                run_idx[nrun] = i;
                run_act[nrun][0] = '\0';
                i++;
                if (i < nst && strcmp(kinds[run_idx[nrun]], "IMG") == 0 && strcmp(kinds[i], "LINK") == 0) {
                    snprintf(run_act[nrun], sizeof(run_act[nrun]), "%s", f1[i]);
                    i++;
                }
                nrun++;
            }
            (void)run_start;
            int wrap = (nrun >= 2);
            int t;
            if (wrap) NB_APPEND("      <row class=\"sprite-grid-row\">\n");
            for (t = 0; t < nrun; t++) {
                int ri = run_idx[t];
                char dir_esc[600], lab_esc[600];
                char shortlab[64];
                const char *rawlab;
                if (strcmp(kinds[ri], "VIDEO") == 0)
                    rawlab = f3[ri][0] ? f3[ri] : "play";
                else
                    rawlab = f2[ri][0] ? f2[ri] : " ";
                fill_sprite_shortlab(rawlab, shortlab, sizeof(shortlab));
                xml_escape(f1[ri], dir_esc, sizeof(dir_esc));
                xml_escape(shortlab, lab_esc, sizeof(lab_esc));
                if (strcmp(kinds[ri], "VIDEO") == 0 && f2[ri][0] != '-') {   /* a leading '-' would be an ffplay option */
                    char act_esc[PATH_BUF * 6];
                    chtpm_action("ffplay -autoexit -loglevel error", f2[ri], act_esc, sizeof(act_esc));
                    NB_APPEND("        <item id=\"vid%d\" class=\"quiet\" label=\"%s\" sprite=\"%s\" action=\"%s\"/>\n",
                              row_count, lab_esc, dir_esc, act_esc);
                } else if (run_act[t][0]) {
                    char act_esc[PATH_BUF * 6];
                    chtpm_action(go_head, run_act[t], act_esc, sizeof(act_esc));
                    NB_APPEND("        <item id=\"img%d\" class=\"quiet\" label=\"%s\" sprite=\"%s\" action=\"%s\"/>\n",
                              row_count, lab_esc, dir_esc, act_esc);
                } else {
                    NB_APPEND("        <item id=\"img%d\" class=\"quiet\" label=\"%s\" sprite=\"%s\"/>\n",
                              row_count, lab_esc, dir_esc);
                }
                row_count++;
            }
            if (wrap) NB_APPEND("      </row>\n");
        }
    }
#undef NB_STATE_MAX

    NB_APPEND("    </scrolllist>\n");
    NB_APPEND("  </panel>\n");
    NB_APPEND("  </page>\n</window>\n");
#undef NB_APPEND

    /* Only write when content actually changed - avoid needless reparse */
    static char *g_last_projection = NULL;
    if (g_last_projection && strcmp(g_last_projection, buf) == 0) { free(buf); return; }
    free(g_last_projection);
    g_last_projection = buf;

    char tmp_path[PATH_BUF];
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", g_chtpm_output_path);
    FILE *wf = fopen(tmp_path, "w");
    if (!wf) {
        fprintf(stderr, "network_browser_manager: cannot write projection %s\n", tmp_path);
        return;
    }
    fputs(buf, wf);
    fclose(wf);
    rename(tmp_path, g_chtpm_output_path);
}

/* -------- static-template UI projection (g_mode_ui) ------------------
 * Same data as write_chtpm_projection(), emitted as key=value for
 * network-browser-hq.xhtpm instead of regenerated markup. Only written
 * when the content changes (the renderer also content-hashes it). */
static void uisan(const char *in, char *out, size_t outsz) {
    /* strip CR/LF, turn '|' into '/' (it is the frame-dump field
     * separator - an unescaped '|' in a label/action corrupts the
     * frame round trip) */
    size_t o = 0;
    for (const char *p = in ? in : ""; *p && o + 1 < outsz; p++) {
        char c = *p;
        if (c == '\n' || c == '\r') continue;
        if (c == '|') c = '/';
        out[o++] = c;
    }
    out[o] = '\0';
}

/* INLINE SPANS step 4: per-segment click action, baked here from a
 * verified link URL - never stored in page.state, never compared in
 * the pre-pass (it is DERIVED, by this one template, from data the
 * pre-pass already verified). Identical command shape to the LINK item
 * rows' own action below: a span click IS an item click, same script,
 * same args, so the renderer stays generic (it dispatches a string)
 * and all quoting lives here (shell_escape_squote, like the items).
 * Returns snprintf's length so callers detect truncation. */
static int nb_seg_link_action(const char *url, char *out, size_t outsz) {
    char url_sq[PATH_BUF * 2];
    shell_escape_squote(url ? url : "", url_sq, sizeof(url_sq));
    return snprintf(out, outsz, "'%s/ops/nb_write_go.sh' 'go' '%s'", g_package_dir, url_sq);
}

/* devtools console: keep the NBW_CONSOLE capture file bounded. Trims to the
 * last <maxbytes> at a line boundary; called from write_ui_projection so the
 * projection loop itself enforces the cap without the worker knowing. */
static void trim_tail_file(const char *path, size_t maxbytes) {
    struct stat st;
    if (!path || stat(path, &st) != 0 || (size_t)st.st_size <= maxbytes) return;
    FILE *in = fopen(path, "r+");
    if (!in) return;
    long skip = (long)(st.st_size - (long)maxbytes);
    if (fseek(in, skip, SEEK_SET) != 0) { fclose(in); return; }
    int c;
    while ((c = fgetc(in)) != EOF && c != '\n') {}   /* align to a line start */
    long tail = (long)st.st_size - ftell(in);
    if (tail <= 0 || tail > (long)(maxbytes + 8192)) { fclose(in); return; }
    char *buf = malloc((size_t)tail);
    if (!buf) { fclose(in); return; }
    if (fread(buf, 1, (size_t)tail, in) != (size_t)tail) { free(buf); fclose(in); return; }
    /* Rewrite IN PLACE (same inode): the resident worker holds this file
     * open O_APPEND for the console capture, and a rename-over would orphan
     * its fd onto the unlinked old inode - every later console echo would
     * vanish into a deleted file (measured 2026-12-09: fd pointed at
     * "(deleted)", eval echoes stopped reaching the path). O_APPEND makes
     * concurrent worker writes land at the new EOF either way. */
    fseek(in, 0, SEEK_SET);
    fwrite(buf, 1, (size_t)tail, in);
    fflush(in);
    (void)ftruncate(fileno(in), tail);
    free(buf);
    fclose(in);
}

/* REAL, NEW 2026-09-14 (video V4 "Nav row with play/pause + progress"
 * request) - read the V3 op's live playhead (surface.playhead.txt:
 * pos=<sec>\ndur=<sec>, rewritten by the op on every frame) and state
 * (video.state: playing/paused/stopped) so write_ui_projection() can
 * publish a real progress/play-pause strip that M OVES while the video
 * plays. Both are a plain fopen+scan of byte-small files every manager
 * tick (300ms) - cheap, and reparse-visible to the renderer immediately. */
static int video_read_playhead(const char *sess, double *pos, double *dur) {
    *pos = 0.0; *dur = 0.0;
    if (!sess || !sess[0]) return 0;
    char path[PATH_BUF];
    snprintf(path, sizeof(path), "%s/surface.playhead.txt", sess);
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[128];
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "pos=", 4) == 0) *pos = atof(line + 4);
        else if (strncmp(line, "dur=", 4) == 0) *dur = atof(line + 4);
    }
    fclose(f);
    return 1;
}

static const char *video_read_state(const char *sess) {
    static char st[16];
    st[0] = '\0';
    char path[PATH_BUF];
    snprintf(path, sizeof(path), "%s/video.state", sess);
    FILE *f = fopen(path, "r");
    if (f) {
        if (fgets(st, sizeof(st), f)) {
            size_t L = strlen(st);
            while (L > 0 && (st[L-1] == '\n' || st[L-1] == '\r')) st[--L] = '\0';
        }
        fclose(f);
    }
    return st;
}

/* "0:07" / "0:18" mm:ss readout for the bar's centered time label. */
static void video_format_time(char *out, size_t n, double secs) {
    int s = (int)(secs + 0.5);
    if (s < 0) s = 0;
    snprintf(out, n, "%d:%02d", s / 60, s % 60);
}

static void write_ui_projection(void) {
    char *buf = malloc(262144);
    if (!buf) return;
    size_t cap = 262144, len = 0;
/* REAL FIX 2026-10-08 - UI_PUT underflowed when the buffer filled.
     * `cap - len - 1` with cap == len is (size_t)-1, so `len` jumped to
     * SIZE_MAX and every later write became a wild pointer. The symptom was
     * a ui.txt truncated mid-token with NO content_count at the end, i.e. an
     * EMPTY content pane on a page that had loaded fine (Wikipedia) - a
     * silent failure that looks like a rendering bug and is not one.
     * Clamp properly, and record that we ran out so the next tick can say so
     * out loud instead of quietly showing half a page. */
    int g_ui_truncated = 0;
    #define UI_MAX_CAP (8u * 1024u * 1024u)
    #define UI_PUT(...) do { \
        if (len + 1 >= cap) { \
            if (cap >= UI_MAX_CAP) { g_ui_truncated = 1; break; } \
            size_t _nc = cap * 2; \
            char *_nb = (char *)realloc(buf, _nc); \
            if (!_nb) { g_ui_truncated = 1; break; } \
            buf = _nb; cap = _nc; \
        } \
        int _n = snprintf(buf + len, cap - len, __VA_ARGS__); \
        if (_n < 0) break; \
        if ((size_t)_n >= cap - len) { \
            if (cap < UI_MAX_CAP) { g_ui_truncated = 1; len = cap - 1; break; } \
        } \
        len += (size_t)_n; \
    } while (0)

    /* fixed toolbar action strings (were baked into the markup before) */
    UI_PUT("act_back='%s/ops/nb_write_back.sh' 'back'\n", g_package_dir);
    UI_PUT("act_fwd='%s/ops/nb_write_forward.sh' 'forward'\n", g_package_dir);
    UI_PUT("act_stop='%s/ops/+x/nb_request_op.+x' 'stop:' '%s'\n", g_package_dir, g_house);
    UI_PUT("act_reload='%s/ops/nb_write_reload.sh' 'reload'\n", g_package_dir);
    UI_PUT("act_home='%s/ops/nb_write_go.sh' 'go' 'https://example.com'\n", g_package_dir);
    UI_PUT("act_bm='%s/ops/nb_write_bookmark.sh' 'bookmark'\n", g_package_dir);
    UI_PUT("act_print='%s/ops/nb_write_print.sh' 'print'\n", g_package_dir);
    UI_PUT("act_close='%s/ops/nb_write_closetab.sh' 'closetab'\n", g_package_dir);
    sides_read(&g_side_l, &g_side_r);
    UI_PUT("nb_left_open=%d\nnb_left_closed=%d\nnb_left_cls=%s\n", g_side_l, !g_side_l, g_side_l ? "nb-side-on" : "nb-side-off");
    UI_PUT("nb_right_open=%d\nnb_right_closed=%d\nnb_any_closed=%d\n", g_side_r, !g_side_r, (!g_side_l || !g_side_r) ? 1 : 0);
    UI_PUT("act_side_left='%s/ops/+x/nb_request_op.+x' 'sidetoggle:left' '%s'\n", g_package_dir, g_house);
    UI_PUT("act_side_right='%s/ops/+x/nb_request_op.+x' 'sidetoggle:right' '%s'\n", g_package_dir, g_house);
    UI_PUT("act_newtab='%s/ops/nb_write_newtab.sh' 'newtab'\n", g_package_dir);
    UI_PUT("act_go='%s/ops/nb_write_go.sh' 'go' '%s'\n", g_package_dir, g_ui_output_path);

    /* REVERTED 2026-09-11, direct instruction ("its echoing them twice
     * ... just treat this pipeline same as the other cli-io's clear on
     * new, 1 render only"). The 2026-09-11 fix just above this (now
     * removed) echoed cli_io_state.txt's own live-typed address= back
     * as addr_label, to fight the OLD destroy-and-rebuild reparse
     * wiping input_buffer on every tick. That's now unnecessary AND
     * actively harmful: khtpm_core_render.c's reparse_chtpm_if_changed()
     * (CHTPM-INCREMENTAL-REPARSE-DESIGN.md, live for every window as of
     * this same session) already preserves a cli_io's input_buffer
     * across reparse by never destroying the Elem in the first place -
     * no manager-side echo needed at all. Having BOTH the renderer's
     * own live-typed input_buffer AND the manager re-injecting the same
     * text via label= is two sources of truth for one field - the real
     * cause of the reported double-echo. Every other cli_io in the
     * house (open-hai's composer, chat-hai's, text-edit-hq's editor)
     * has a STATIC label/content, never manager-projected once armed -
     * this now matches that same one-source-of-truth shape: addr_label
     * is purely the loaded page's URL, exactly like it was before any
     * of this session's cli_io investigation started. */
    {
        char shown[PATH_BUF], s[PATH_BUF];
        snprintf(shown, sizeof(shown), "%s", g_current_url[0] ? g_current_url : "URL: ");
        uisan(shown, s, sizeof(s));
        UI_PUT("addr_label=%s\n", s);
    }

    /* status */
    {
        char status_line[256] = "idle", s[300];
        FILE *sf = fopen(g_status_path, "r");
        if (sf) {
            if (fgets(status_line, sizeof(status_line), sf)) {
                size_t n = strlen(status_line);
                while (n > 0 && (status_line[n-1] == '\n' || status_line[n-1] == '\r')) status_line[--n] = 0;
            }
            fclose(sf);
        }
        uisan(status_line, s, sizeof(s));
        UI_PUT("status=Status: %s\n", s);
    }

    /* bookmarks */
    {
        int bi = 0;
        FILE *bf = fopen(g_bookmark_path, "r");
        if (bf) {
            char bline[PATH_BUF];
            while (fgets(bline, sizeof(bline), bf) && bi < 32) {
                size_t L = strlen(bline);
                while (L > 0 && (bline[L-1] == '\n' || bline[L-1] == '\r')) bline[--L] = 0;
                if (strncmp(bline, "BOOKMARK | ", 11) != 0) continue;
                char *rest = bline + 11;
                char *sep = strstr(rest, " | ");
                if (!sep) continue;
                *sep = 0;
                char *burl = sep + 3;
                char lab_s[600], url_sq[PATH_BUF * 2];
                uisan(rest[0] ? rest : burl, lab_s, sizeof(lab_s));
                shell_escape_squote(burl, url_sq, sizeof(url_sq));
                UI_PUT("bm_%d_label=%s\n", bi, lab_s);
                UI_PUT("bm_%d_action='%s/ops/nb_write_go.sh' 'go' '%s'\n", bi, g_package_dir, url_sq);
                bi++;
            }
            fclose(bf);
        }
        UI_PUT("n_bm=%d\n", g_side_l ? bi : 0);
        UI_PUT("no_bm=%d\n", (g_side_l && bi == 0) ? 1 : 0);
    }

    /* history (newest first, cap 32) */
    {
        char hlines[256][PATH_BUF];
        int hn = 0;
        FILE *hf = fopen(g_visit_log_path, "r");
        if (hf) {
            while (hn < 256 && fgets(hlines[hn], PATH_BUF, hf)) {
                size_t L = strlen(hlines[hn]);
                while (L > 0 && (hlines[hn][L-1] == '\n' || hlines[hn][L-1] == '\r')) hlines[hn][--L] = 0;
                if (hlines[hn][0]) hn++;
            }
            fclose(hf);
        }
        int shown = 0;
        for (int hi = hn - 1; hi >= 0 && shown < 32; hi--) {
            char lab_s[600], url_sq[PATH_BUF * 2];
            uisan(hlines[hi], lab_s, sizeof(lab_s));
            shell_escape_squote(hlines[hi], url_sq, sizeof(url_sq));
            UI_PUT("h_%d_label=%s\n", shown, lab_s);
            UI_PUT("h_%d_action='%s/ops/nb_write_go.sh' 'go' '%s'\n", shown, g_package_dir, url_sq);
            /* REAL, NEW 2026-09-11, direct live report ("history nav
             * buttons were supposed to delete on backspace, and have
             * delete all") - same real, generic backspace_action
             * capability every other deletable list row in the house
             * uses (open-hai's own session rows: "id like to add
             * backspace to delete... instead of making all those
             * delete spots"). Indexed by the DISPLAY position (shown,
             * 0=newest) - history_delete_at() below does the newest-
             * first-to-file-line-index translation, matching exactly
             * how this same loop walks hlines[] backwards to build
             * that same display order. */
            UI_PUT("h_%d_del_action='%s/ops/nb_write_delhist.sh' 'delhist' '%d'\n", shown, g_package_dir, shown);
            shown++;
        }
        UI_PUT("n_hist=%d\n", g_side_l ? shown : 0);
        UI_PUT("no_hist=%d\n", (g_side_l && shown == 0) ? 1 : 0);
        /* "delete all" - direct request, same turn as backspace-to-
         * delete above. */
        UI_PUT("clear_hist_action='%s/ops/nb_write_clearhist.sh' 'clearhist'\n", g_package_dir);
    }

    /* AUTOFILL (2026-10-12): the jar's delete affordance, same shape as
     * Clear All History above - a row that only exists when there is
     * something to delete, so an empty browser shows no dead control. */
    {
        int af_any = autofill_has_entries();
        UI_PUT("n_autofill=%d\n", g_side_l ? af_any : 0);
        if (af_any)
            UI_PUT("clear_autofill_action='%s/ops/nb_write_clearautofill.sh' 'clearautofill'\n", g_package_dir);
    }

    /* tab strip */
    {
        int ti;
        for (ti = 0; ti < g_tab_count; ti++) {
            const char *src = g_tabs[ti].title[0] ? g_tabs[ti].title
                : (g_tabs[ti].url[0] ? g_tabs[ti].url : "Network Browser");
            char shortlab[24];
            size_t sl = strlen(src);
            if (sl > 18) { memcpy(shortlab, src, 18); shortlab[18] = 0; }
            else { memcpy(shortlab, src, sl + 1); }
            char marked[26], s[64];
            if (ti == g_tab_current && shortlab[0]) {
                snprintf(marked, sizeof(marked), "*%s", shortlab);
                uisan(marked, s, sizeof(s));
            } else {
                uisan(shortlab, s, sizeof(s));
            }
            UI_PUT("t_%d_label=%s\n", ti, s);
            UI_PUT("t_%d_action='%s/ops/nb_write_tab.sh' 'tab' '%d'\n", ti, g_package_dir, ti);
        }
        UI_PUT("n_tabs=%d\n", g_tab_count);
    }

    /* page content - one <repeat> row per state line; media rows are
     * NOT grouped into a sprite-grid-row here (first-cut limitation). */
    {
        FILE *pf = fopen(g_page_state_path, "r");
        int rc = 0;
        int total_rows = 0, processed = 0, dropped_rows = 0;
        /* INLINE SPANS phase 2 step 3 (2026-10-09): a verified RICH group
         * becomes one c_*_is_rich row. Types + state live here
         * (content-block scope) so both the pre-pass below and the emit
         * walk can see them; everything is heap and freed next to
         * free(rows) - no big stack locals (the 2026-10-08
         * stack-pressure lesson). */
        typedef struct { int is_link; char *text; char *url; } NBRichSeg;
        typedef struct {
            int para, nseg, usable;
            NBRichSeg *segs;
            char *label;    /* concatenated segment texts, uisan'd */
            char *payload;  /* kind \x1F text \x1F url, segs joined \x1E */
        } NBRichGroup;
        NBRichGroup *nb_rg = NULL;
        int nb_nrg = 0;
        int *nb_row_para = NULL, *nb_row_rich = NULL;
        char *nb_row_tl = NULL;
        char *nb_scratch = NULL, *nb_scratch2 = NULL;
        /* TABLE COMPUTED WIDTHS (2026-10-11): per input row, the
         * "n0,n1,..." code-point width maxima of its table's run, or
         * NULL (uneven run, all-empty run, or not a TROW row - the
         * renderer keeps its equal split for those, pixel-identical).
         * Heap strings freed next to free(rows), same as the rich
         * groups above. */
        char **nb_trow_counts = NULL;
        int nb_trow_n = 0;
        if (pf) {
            /* in-memory rows so an IMG depleted by an adjacent LINK (the
             * watch-page related-tile pattern) reads far enough ahead. */
            /* Milestone 2 (2026-10-07): 128 capped the projection to page
             * chrome - article bodies (Blockly: 689 rows) never reached
             * the window. 2048 covers full long-form pages; the buffer
             * is heap and freed per write. Raised again when m23's sprite
             * row (line 405) still fell off the 400-row read. */
            enum { NB_UI_ROWS_MAX = 2048 };
            char (*rows)[PATH_BUF + 512] = malloc(sizeof(*rows) * NB_UI_ROWS_MAX);
            if (!rows) { fclose(pf); pf = 0; }
            if (!pf) { UI_PUT("content_count=0\ncontent_empty=1\nempty_msg=Ready - enter a URL above\n"); }
            else {
            int nrow = 0;
            while (nrow < NB_UI_ROWS_MAX && fgets(rows[nrow], sizeof(rows[0]), pf)) nrow++;
            /* Count the rows we did NOT store, so the "showing N of M"
             * notice states the page's real size instead of the size of
             * our read buffer. (My first cut read past rows[] here and
             * corrupted the heap - free(): invalid size.) */
            total_rows = nrow;
            if (nrow >= NB_UI_ROWS_MAX) {
                char sink[PATH_BUF + 512];
                while (fgets(sink, sizeof(sink), pf)) total_rows++;
            }
            fclose(pf);
            /* INLINE SPANS phase 2 step 3 (2026-10-09): rich-group
             * pre-pass. append_rich_rows() appended RICH|<nseg>|<para> +
             * RICHSEG rows at END of page.state, after the inline rows -
             * so the emit walk below can never see a group before the run
             * it describes. Groups are collected here first (sweep 1);
             * each TEXT/LINK run start is then matched to its paragraph's
             * group and VERIFIED row-by-row (sweep 2) before one
             * c_*_is_rich row is armed for it (nb_row_rich[run_start] =
             * group index). Anything unverified - stale file, old
             * RICH|<n> format with no paragraph, ambiguous paragraph,
             * overlong payload, hostile bytes - stays -1 and renders
             * through the plain TEXT/LINK rows exactly as today.
             * Deliberately NOT in write_chtpm_projection(): that path is
             * the static-markup rollback; the live window uses this UI
             * projection.
             *
             * Read-only over rows[]: the main walk zeroes each line's
             * first bar as it goes, so the raw kind tokens needed below
             * would be gone if this ran second. */
            if (rows && nrow > 0) {
                nb_row_para = malloc(sizeof(int) * (size_t)nrow);
                nb_row_rich = malloc(sizeof(int) * (size_t)nrow);
                nb_row_tl = malloc((size_t)nrow);
                nb_scratch = malloc(PATH_BUF + 512);
                nb_scratch2 = malloc(PATH_BUF + 512);
                nb_trow_counts = calloc((size_t)nrow, sizeof(char *));
            }
            if (nb_row_para && nb_row_rich && nb_row_tl && nb_scratch && nb_scratch2) {
                int i, k;
                for (i = 0; i < nrow; i++) { nb_row_para[i] = 0; nb_row_rich[i] = -1; nb_row_tl[i] = 0; }
                /* sweep 1: paragraph numbers, run membership, groups. */
                {
                    int cur_para = 0;
                    for (i = 0; i < nrow; i++) {
                        char *ln = rows[i];
                        if (strncmp(ln, "PARA|", 5) == 0) {
                            cur_para = atoi(ln + 5);
                            nb_row_para[i] = cur_para;
                        } else if (strncmp(ln, "RICH|", 5) == 0) {
                            nb_row_para[i] = cur_para;
                            /* RICH|<nseg>|<para>. No |para (older
                             * producer) stays unmatchable: para = -1
                             * never equals a real paragraph number. */
                            char *ep = NULL;
                            long nseg = strtol(ln + 5, &ep, 10);
                            int para = -1;
                            if (ep && *ep == '|') para = (int)strtol(ep + 1, NULL, 10);
                            if (nseg < 2 || nseg > RICH_MAX_SEG || para < 0 || nb_nrg >= 512)
                                continue;
                            {
                                NBRichGroup ng;
                                ng.para = para; ng.nseg = (int)nseg; ng.usable = 1;
                                ng.segs = calloc((size_t)nseg, sizeof(NBRichSeg));
                                ng.label = NULL; ng.payload = NULL;
                                if (!ng.segs) continue;
                                for (k = 0; k < ng.nseg; k++) {
                                    ng.segs[k].is_link = 0;
                                    ng.segs[k].text = NULL;
                                    ng.segs[k].url = NULL;
                                }
                                int ok = 1;
                                for (k = 0; ok && k < ng.nseg; k++) {
                                    if (i + 1 + k >= nrow) { ok = 0; break; }
                                    char *sl = rows[i + 1 + k];
                                    if (strncmp(sl, "RICHSEG|", 8) != 0) { ok = 0; break; }
                                    char *q1 = strchr(sl + 8, '|');
                                    char *q2 = q1 ? strchr(q1 + 1, '|') : NULL;
                                    if (!q1 || !q2) { ok = 0; break; }
                                    size_t klen = (size_t)(q1 - (sl + 8));
                                    int is_link;
                                    if (klen == 4 && strncmp(sl + 8, "link", 4) == 0) is_link = 1;
                                    else if (klen == 4 && strncmp(sl + 8, "text", 4) == 0) is_link = 0;
                                    else { ok = 0; break; }
                                    size_t tlen = (size_t)(q2 - (q1 + 1));
                                    size_t slen = strcspn(q2 + 1, "\r\n");
                                    /* producer bounds (Seg.text[1024]);
                                     * the URL bound is tighter than the
                                     * producer's PATH_BUF: a RICHSEG line
                                     * near 5KB would not survive the fgets
                                     * row buffer whole. */
                                    if (tlen > 1023 || slen > 2048) { ok = 0; break; }
                                    char *tx = malloc(tlen + 1);
                                    char *ur = malloc(slen + 1);
                                    if (!tx || !ur) { free(tx); free(ur); ok = 0; break; }
                                    memcpy(tx, q1 + 1, tlen); tx[tlen] = 0;
                                    memcpy(ur, q2 + 1, slen); ur[slen] = 0;
                                    /* structural bytes can never appear in
                                     * real text; a group carrying them is
                                     * corrupt input, not a group. */
                                    if (memchr(tx, 0x1e, tlen) || memchr(tx, 0x1f, tlen) ||
                                        memchr(ur, 0x1e, slen) || memchr(ur, 0x1f, slen)) {
                                        free(tx); free(ur); ok = 0; break;
                                    }
                                    ng.segs[k].is_link = is_link;
                                    ng.segs[k].text = tx;
                                    ng.segs[k].url = ur;
                                }
                                if (!ok) {
                                    for (k = 0; k < ng.nseg; k++) {
                                        free(ng.segs[k].text); free(ng.segs[k].url);
                                    }
                                    free(ng.segs);
                                    continue;
                                }
                                {
                                    NBRichGroup *nn = realloc(nb_rg, sizeof(*nn) * (size_t)(nb_nrg + 1));
                                    if (!nn) {
                                        for (k = 0; k < ng.nseg; k++) {
                                            free(ng.segs[k].text); free(ng.segs[k].url);
                                        }
                                        free(ng.segs);
                                        continue;
                                    }
                                    nb_rg = nn;
                                    nb_rg[nb_nrg++] = ng;
                                }
                            }
                        } else {
                            nb_row_para[i] = cur_para;
                            if (strncmp(ln, "TEXT|", 5) == 0 || strncmp(ln, "LINK|", 5) == 0)
                                nb_row_tl[i] = 1;
                        }
                    }
                }
                /* sweep 2: match each TEXT/LINK run start to its
                 * paragraph's group and verify row-by-row. */
                for (i = 0; i < nrow; i++) {
                    int e, gi, gcount = 0, ok;
                    NBRichGroup *gm = NULL;
                    size_t lab_len, pay_len;
                    char *label, *payload;
                    if (!nb_row_tl[i]) continue;
                    if (i > 0 && nb_row_tl[i-1] && nb_row_para[i-1] == nb_row_para[i])
                        continue; /* mid-run, not a start */
                    e = i;
                    while (e < nrow && nb_row_tl[e] && nb_row_para[e] == nb_row_para[i]) e++;
                    for (gi = 0; gi < nb_nrg; gi++)
                        if (nb_rg[gi].usable && nb_rg[gi].para == nb_row_para[i]) {
                            gcount++; gm = &nb_rg[gi];
                        }
                    /* ambiguous paragraph (two runs, one para) or a group
                     * that does not cover the whole run: plain rows. */
                    if (gcount != 1 || !gm || gm->nseg != e - i) continue;
                    /* verify every row against its segment. Mirror of
                     * flush_rich_run()'s TEXT/LINK -> seg mapping plus the
                     * emit walk's own drop rules below: the rich row must
                     * reproduce EXACTLY what the rows show, tint aside. */
                    lab_len = 0; pay_len = 0; ok = 1;
                    for (k = 0; ok && k < gm->nseg; k++) {
                        char *rl = rows[i + k];
                        size_t rlen = strcspn(rl, "\r\n");
                        if (strncmp(rl, "TEXT|", 5) == 0) {
                            size_t tlen = (rlen > 5) ? rlen - 5 : 0;
                            /* producer truncates seg text to 1023, and a
                             * pipe would display uisan'd (/) in the row
                             * but spaced in the group: either way the
                             * group cannot reproduce this row. */
                            if (tlen > 1023 || gm->segs[k].is_link ||
                                memchr(rl + 5, '|', tlen)) { ok = 0; break; }
                            memcpy(nb_scratch, rl + 5, tlen);
                            nb_scratch[tlen] = 0;
                            if (strcmp(nb_scratch, gm->segs[k].text) != 0) { ok = 0; break; }
                            {
                                char jb[1024];
                                uisan(nb_scratch, jb, sizeof(jb));
                                if (junk_visible_line(jb)) { ok = 0; break; }
                            }
                            lab_len += strlen(gm->segs[k].text);
                            pay_len += 4 + 1 + strlen(gm->segs[k].text) + 1 + 1;
                        } else {
                            /* LINK|url|label, first-bar split exactly like
                             * flush_rich_run() and the emit walk below. */
                            char *rr = rl + 5;
                            size_t rrest = (rlen > 5) ? rlen - 5 : 0;
                            char *b2 = memchr(rr, '|', rrest);
                            const char *up = rr;
                            size_t ulen = b2 ? (size_t)(b2 - rr) : rrest;
                            const char *lp = b2 ? b2 + 1 : rr;
                            size_t llen = b2 ? rrest - ulen - 1 : rrest;
                            /* lab_s[700] below truncates the displayed
                             * label: a longer one would show MORE text in
                             * the tinted span than in its own item row. A
                             * pipe in the label would display uisan'd (/)
                             * in the row but spaced in the group. */
                            if (ulen > 4351 || llen > 699 || !gm->segs[k].is_link) { ok = 0; break; }
                            if (b2 && memchr(lp, '|', llen)) { ok = 0; break; }
                            memcpy(nb_scratch, up, ulen);
                            nb_scratch[ulen] = 0;
                            /* the emit walk renders a whitespace-URL link
                             * as plain text and drops junk, fragment-only
                             * and duplicate links: any of those means the
                             * group cannot reproduce this run. No pipe can
                             * be present (checked above), so the raw bytes
                             * compare exactly as the walk's own collapse
                             * check does. */
                            if (strpbrk(nb_scratch, " \t\r\n")) { ok = 0; break; }
                            memcpy(nb_scratch2, lp, llen);
                            nb_scratch2[llen] = 0;
                            if (strcmp(nb_scratch2, gm->segs[k].text) != 0 ||
                                strcmp(nb_scratch, gm->segs[k].url) != 0) { ok = 0; break; }
                            {
                                char jb[1024];
                                uisan(nb_scratch2, jb, sizeof(jb));
                                if (junk_visible_line(jb)) { ok = 0; break; }
                            }
                            {
                                const char *uu = nb_scratch;
                                while (*uu == ' ') uu++;
                                if (*uu == '#' || *uu == '\0') { ok = 0; break; }
                            }
                            {
                                int k2;
                                for (k2 = 0; k2 < k; k2++) {
                                    char *r2 = rows[i + k2];
                                    size_t r2len, ulen2, llen2;
                                    const char *up2, *lp2;
                                    char *b22;
                                    if (strncmp(r2, "LINK|", 5) != 0) continue;
                                    r2len = strcspn(r2, "\r\n");
                                    if (r2len <= 5) continue;
                                    b22 = memchr(r2 + 5, '|', r2len - 5);
                                    up2 = r2 + 5;
                                    ulen2 = b22 ? (size_t)(b22 - up2) : r2len - 5;
                                    lp2 = b22 ? b22 + 1 : up2;
                                    llen2 = b22 ? r2len - 5 - ulen2 - 1 : r2len - 5;
                                    if (ulen2 == ulen && llen2 == llen &&
                                        memcmp(up2, up, ulen) == 0 &&
                                        memcmp(lp2, lp, llen) == 0) { ok = 0; break; }
                                }
                                if (!ok) break;
                            }
                            lab_len += strlen(gm->segs[k].text);
                            pay_len += 4 + 1 + strlen(gm->segs[k].text) + 1 + strlen(gm->segs[k].url) + 1;
                        }
                    }
                    if (!ok) continue;
                    /* A group arms at most one label/payload pair: two
                     * identical runs in one paragraph share it. */
                    if (!gm->label) {
                        /* step 4: bake each link segment's click action
                         * (see nb_seg_link_action) and charge it to the
                         * payload budget - link-dense paragraphs fall
                         * back to plain rows rather than truncate. */
                        int actok = 1;
                        for (k = 0; k < gm->nseg; k++) {
                            size_t al;
                            int nch;
                            if (!gm->segs[k].is_link) continue;
                            nch = nb_seg_link_action(gm->segs[k].url, nb_scratch, (size_t)(PATH_BUF + 512));
                            if (nch < 0 || (size_t)nch >= (size_t)(PATH_BUF + 512)) { actok = 0; break; }
                            al = strlen(nb_scratch);
                            if (memchr(nb_scratch, 0x1e, al) || memchr(nb_scratch, 0x1f, al)) { actok = 0; break; }
                            pay_len += 1 + al;
                        }
                        if (!actok) continue;
                        /* size caps: the frame round-trip line is 9000
                         * bytes and the var-loader line is 16384 - stay
                         * far under both, or the row truncates mid-payload
                         * and the whole row misparses. Overlong runs
                         * render plain. */
                        if (lab_len > 1500 || pay_len > 3000) continue;
                        label = malloc(lab_len + 1);
                        payload = malloc(pay_len + 1);
                        if (!label || !payload) { free(label); free(payload); continue; }
                        {
                            char *lw = label, *pw = payload;
                            int emitok = 1;
                            for (k = 0; k < gm->nseg; k++) {
                                size_t tl = strlen(gm->segs[k].text);
                                size_t ul = strlen(gm->segs[k].url);
                                memcpy(lw, gm->segs[k].text, tl); lw += tl;
                                if (k) *pw++ = '\x1e';
                                memcpy(pw, gm->segs[k].is_link ? "link" : "text", 4); pw += 4;
                                *pw++ = '\x1f';
                                memcpy(pw, gm->segs[k].text, tl); pw += tl;
                                *pw++ = '\x1f';
                                memcpy(pw, gm->segs[k].url, ul); pw += ul;
                                /* step 4: link segments carry their click
                                 * action as the optional fourth field;
                                 * text segments omit the empty tail.
                                 * Re-baked (deterministic, measured
                                 * identical above) rather than retained. */
                                if (gm->segs[k].is_link) {
                                    int nch = nb_seg_link_action(gm->segs[k].url, nb_scratch,
                                                                 (size_t)(PATH_BUF + 512));
                                    if (nch < 0 || (size_t)nch >= (size_t)(PATH_BUF + 512)) {
                                        emitok = 0; break;
                                    }
                                    *pw++ = '\x1f';
                                    memcpy(pw, nb_scratch, strlen(nb_scratch));
                                    pw += strlen(nb_scratch);
                                }
                            }
                            if (!emitok) { free(label); free(payload); continue; }
                            *lw = 0; *pw = 0;
                        }
                        /* whole-paragraph junk: today's TEXT rows would
                         * each drop, so the rich row must drop too. Label
                         * stored uisan'd, exactly like the TEXT branch
                         * emits. Payload stays RAW: the template splice
                         * escapes it and apply_attr decodes it back. */
                        {
                            char jl[1600];
                            uisan(label, jl, sizeof(jl));
                            if (junk_visible_line(jl)) { free(label); free(payload); continue; }
                            free(label);
                            label = strdup(jl);
                            if (!label) { free(payload); continue; }
                        }
                        gm->label = label; gm->payload = payload;
                    }
                    nb_row_rich[i] = (int)(gm - nb_rg);
                }
            }
            /* TABLE COMPUTED WIDTHS pre-pass (2026-10-11): per TROW
             * run, the code-point width maxima of its columns, stored as
             * one "n0,n1,..." string per member row (nb_trow_counts).
             * Read-only over rows[] like the rich sweeps above (the emit
             * walk zeroes bars as it goes).
             *
             * Why here and not in the renderer: the real draw path paints
             * deserialized tmp Elems with parent == NULL
             * (kh_paint_frame_line), so no sibling scan can ever work at
             * draw time - the group maxima have to ride the row, exactly
             * like segments=/cells= already do. A run is consecutive
             * TROW rows in page.state; SEL rows are transparent (they
             * emit no element); anything else breaks the run, so a
             * caption TEXT row between two tables keeps them separate.
             *
             * Deliberately NOT mirroring the emit walk's drop rules
             * (all-empty rows, junk lines): a dropped row's counts are
             * simply never emitted - the lookup happens past the
             * branch's own `continue`s - and its content still counts
             * toward the maxima, which only ever overstates slightly and
             * stays deterministic. Ragged runs (mixed arity) get NULL:
             * every row keeps the equal split, pixel-identical to today.
             *
             * Metric is code points, not glyph pixels: the manager has
             * no font metrics, and proportions are what the layout
             * needs. Capped per cell so one huge cell cannot starve its
             * siblings out of the grid. */
            if (nb_trow_counts) {
                int ti = 0;
                nb_trow_n = nrow;
                /* run-member indices, heap like everything else here. */
                int *trow_members = malloc(sizeof(int) * (size_t)nrow);
                if (trow_members) {
                while (ti < nrow) {
                    char *ln = rows[ti];
                    size_t ll = strcspn(ln, "\r\n");
                    if (ll < 5 || (strncmp(ln, "TROW|", 5) != 0 && strncmp(ln, "SEL|", 4) != 0)) { ti++; continue; }
                    /* run start (SELs lead transparently): collect member
                     * row indices, skipping SEL. */
                    int nmem = 0, tj;
                    for (tj = ti; tj < nrow && nmem < nrow; tj++) {
                        char *l2 = rows[tj];
                        size_t l2l = strcspn(l2, "\r\n");
                        if (l2l >= 4 && strncmp(l2, "SEL|", 4) == 0) continue;
                        if (l2l < 5 || strncmp(l2, "TROW|", 5) != 0) break;
                        trow_members[nmem++] = tj;
                    }
                    ti = tj;
                    if (nmem < 1) continue;
                    /* uniformity first (arity re-parsed, nothing
                     * stored - no big stack locals, the 2026-10-08
                     * stack-pressure lesson the rich groups above
                     * follow): a mixed run is ragged and every
                     * member keeps the equal split. */
                    {
                        int acells = 0, uniform = 1, m;
                        for (m = 0; m < nmem && uniform; m++) {
                            char *l3 = rows[trow_members[m]];
                            char *p = strchr(l3, '|');
                            int na;
                            char *q;
                            if (!p) { uniform = 0; break; }
                            na = 1;
                            for (q = p + 1; *q && *q != '\r' && *q != '\n'; q++)
                                if (*q == '|') na++;
                            /* na counts the header flag + cells;
                             * cells = na - 1, same as the emit walk's
                             * nparts - 1 below. */
                            if (na - 1 < 1 || na - 1 > 64) { uniform = 0; break; }
                            if (m == 0) acells = na - 1;
                            else if (na - 1 != acells) uniform = 0;
                        }
                        if (!uniform) continue;
                        /* second scan: column maxima in code points
                         * (uisan'd, \x1E/\x1F blanked - the emit
                         * walk's own cell pipeline, mirrored). */
                        {
                            int maxima[64] = {0};
                            int total = 0, c;
                            char counts[512];
                            size_t co = 0;
                            for (m = 0; m < nmem; m++) {
                                char *l3 = rows[trow_members[m]];
                                char *cp = strchr(l3, '|') + 1;
                                char *bar = strchr(cp, '|');
                                int c2;
                                cp = bar + 1; /* skip header flag */
                                for (c2 = 0; c2 < acells; c2++) {
                                    char *ce = strchr(cp, '|');
                                    char *le = cp + strcspn(cp, "\r\n");
                                    char *end = (ce && ce < le) ? ce : le;
                                    char cell[512], cellu[520];
                                    size_t cl = (size_t)(end - cp);
                                    int npt = 0;
                                    char *u;
                                    if (cl >= sizeof(cell)) cl = sizeof(cell) - 1;
                                    memcpy(cell, cp, cl);
                                    cell[cl] = '\0';
                                    uisan(cell, cellu, sizeof(cellu));
                                    for (u = cellu; *u; u++) {
                                        if (*u == '\x1e' || *u == '\x1f') *u = ' ';
                                        if (((unsigned char)*u & 0xC0) != 0x80) npt++;
                                    }
                                    if (npt > 256) npt = 256;
                                    if (npt > maxima[c2]) maxima[c2] = npt;
                                    if (!ce || ce >= le) break;
                                    cp = ce + 1;
                                }
                            }
                            for (c = 0; c < acells; c++) total += maxima[c];
                            if (total <= 0) continue;
                            for (c = 0; c < acells; c++) {
                                int nw = snprintf(counts + co, sizeof(counts) - co,
                                                  "%s%d", c ? "," : "", maxima[c]);
                                if (nw < 0 || co + (size_t)nw >= sizeof(counts)) break;
                                co += (size_t)nw;
                            }
                            if (c < acells) continue;
                            for (m = 0; m < nmem; m++) {
                                nb_trow_counts[trow_members[m]] = strdup(counts);
                                if (!nb_trow_counts[trow_members[m]]) break;
                            }
                            if (m < nmem) {
                                /* OOM mid-run: unwind to all-NULL so
                                 * the run falls back uniformly
                                 * instead of gridding half-computed. */
                                int k;
                                for (k = 0; k < m; k++) {
                                    free(nb_trow_counts[trow_members[k]]);
                                    nb_trow_counts[trow_members[k]] = NULL;
                                }
                            }
                        }
                    }
                } /* while (ti < nrow) */
                free(trow_members);
                } /* if (trow_members) - NULL skips counts, projection continues */
            }
            /* PROJECTION WINDOW (2026-10-08). The renderer turns each
             * content row into one layout element, and its pool is
             * MAX_ELEMS (1024) for the WHOLE window - chrome included.
             * A 1440-row page therefore overflowed it and the renderer
             * dropped the overflow SILENTLY: ui.txt said content_count
             * =1440 while the frame held zero content rows, i.e. a blank
             * pane on a page that reported "ready".
             *
             * Raising the constant is the treadmill the roadmap forbids
             * ("stop raising caps, window the page"), so the windowing
             * happens HERE: emit what fits and say plainly how much did
             * not. A visible partial page beats an invisible whole one -
             * the user can at least see the article exists. */
                        enum { NB_UI_ELEM_BUDGET = 850 };  /* pool headroom for chrome */
            /* SEL rows are emitted by the worker immediately before the row they
             * belong to; the projector carries the selector forward so each
             * rendered row can offer a real DOM click. */
            char pending_sel[96] = "";
            /* INLINE SPANS step 3: end index of the run a rich row just
             * swallowed (TEXT rows below it suppress, LINK rows emit). */
            int rich_until = -1;
            for (int ri = 0; ri < nrow && rc < NB_UI_ELEM_BUDGET; ri++) {
                processed++;
                char *line = rows[ri];
                size_t n = strlen(line);
                while (n > 0 && (line[n-1] == '\n' || line[n-1] == '\r')) line[--n] = 0;
                char *bar = strchr(line, '|');
                if (!bar) continue;
                *bar = 0;
                char *rest = bar + 1;
                const char *kind = line;
                char t[1024], s1[1024], s2[700];

                if (strcmp(kind, "SEL") == 0) {
                    snprintf(pending_sel, sizeof(pending_sel), "%s", rest);
                    continue;
                }
                /* click action for a row that has a selector; links keep their
                 * go: action instead, since a link click navigates. */
                char click_action[PATH_BUF * 2] = "";
                if (pending_sel[0] && strcmp(kind, "LINK") != 0) {
                    char sel_sq[256];
                    shell_escape_squote(pending_sel, sel_sq, sizeof(sel_sq));
                    snprintf(click_action, sizeof(click_action),
                             "'%s/ops/nb_write_click.sh' 'click' '%s' 'click'\n",
                             g_package_dir, sel_sq);
                }

                /* INLINE SPANS step 3: run start verified against its
                 * paragraph's RICH group in the pre-pass above. One
                 * tinted sentence row for the whole run; the run's TEXT
                 * rows suppress below (rich_until) while its LINK rows
                 * still emit as items - their clicks stay live until
                 * per-segment hit-testing lands. SEL breaks runs, so the
                 * click_action here is exactly what the run's first TEXT
                 * row would have carried. */
                if (nb_row_rich && nb_row_rich[ri] >= 0 &&
                    (strcmp(kind, "TEXT") == 0 || strcmp(kind, "LINK") == 0)) {
                    NBRichGroup *gr = &nb_rg[nb_row_rich[ri]];
                    int re = ri;
                    while (re < nrow && nb_row_tl[re] && nb_row_para[re] == nb_row_para[ri]) re++;
                    rich_until = re;
                    UI_PUT("c_%d_kind=rich\nc_%d_is_rich=1\nc_%d_text=%s\n", rc, rc, rc, gr->label);
                    UI_PUT("c_%d_segments=%s\n", rc, gr->payload);
                    if (click_action[0]) UI_PUT("c_%d_sel=%s\nc_%d_click_action=%s", rc, pending_sel, rc, click_action);
                    rc++;
                    continue;
                }

                if (strcmp(kind, "TITLE") == 0) {
                    uisan(rest, t, sizeof(t));
                    UI_PUT("c_%d_kind=title\nc_%d_is_title=1\nc_%d_text=%s\n", rc, rc, rc, t);
                    if (click_action[0]) UI_PUT("c_%d_sel=%s\nc_%d_click_action=%s", rc, pending_sel, rc, click_action);
                } else if (strcmp(kind, "HEAD") == 0) {
                    /* HEAD|<level>|<text> - one row per h1..h6, level kept
                     * so the outline survives. The template carries one
                     * element per level (nb-h1..nb-h6) and each shows only
                     * for its own level: still one element per content row,
                     * which is what the element pool is sized against. */
                    char *hb = strchr(rest, '|');
                    if (!hb) continue;
                    *hb = 0;
                    int lvl = rest[0] - '0';
                    if (lvl < 1 || lvl > 6) lvl = 2;
                    uisan(hb + 1, t, sizeof(t));
                    if (!t[0] || junk_visible_line(t)) continue;
                    UI_PUT("c_%d_kind=head\nc_%d_text=%s\n", rc, rc, t);
                    UI_PUT("c_%d_is_h%d=1\n", rc, lvl);
                } else if (strcmp(kind, "SUMMARY") == 0) {
                    /* The always-visible label of a collapsed <details>.
                     * Drawn with a marker so it reads as "there is more
                     * behind this", not as a heading we invented. */
                    uisan(rest, t, sizeof(t));
                    if (!t[0] || junk_visible_line(t)) continue;
                    UI_PUT("c_%d_kind=summary\nc_%d_is_summary=1\nc_%d_text=%s\n", rc, rc, rc, t);
                } else if (strcmp(kind, "DROW") == 0) {
                    /* DROW|<term>|<definition> - the pairing is the whole
                     * point of a definition list. An empty term (a <dd> with
                     * no <dt>) still shows its definition. */
                    char *eq = strchr(rest, '|');
                    if (!eq) continue;
                    *eq = 0;
                    char tm[512], df[1024], lab_s[1600];
                    uisan(rest, tm, sizeof(tm));
                    uisan(eq + 1, df, sizeof(df));
                    if (!tm[0] && !df[0]) continue;
                    if (tm[0] && df[0]) snprintf(lab_s, sizeof(lab_s), "%s \xc2\xbb %s", tm, df);
                    else if (tm[0]) snprintf(lab_s, sizeof(lab_s), "%s", tm);
                    else snprintf(lab_s, sizeof(lab_s), "%s", df);
                    uisan(lab_s, t, sizeof(t));
                    if (!t[0] || junk_visible_line(t)) continue;
                    UI_PUT("c_%d_kind=drow\nc_%d_is_drow=1\nc_%d_text=%s\n", rc, rc, rc, t);
                } else if (strcmp(kind, "LIST") == 0) {
                    /* LIST|<depth>|<marker>|<text>
                     * Marker and indent are the structure the extractor saw;
                     * the text itself is unindented so copying an item gives
                     * you the item, not the whitespace around it. Indent is
                     * applied as U+00A0-free real spaces (this row kind is
                     * NOT the quoted-literal convention, so plain spaces
                     * would be trimmed by kh_load_vars - which is correct
                     * here, since the marker already carries the meaning). */
                    char *d1 = strchr(rest, '|');
                    if (!d1) continue;
                    *d1 = 0;
                    char *d2 = strchr(d1 + 1, '|');
                    if (!d2) continue;
                    *d2 = 0;
                    int depth = atoi(rest);
                    if (depth < 1) depth = 1;
                    if (depth > 6) depth = 6;
                    char mk[32], tx[1024], lab_s[1200];
                    uisan(d1 + 1, mk, sizeof(mk));
                    uisan(d2 + 1, tx, sizeof(tx));
                    if (!tx[0]) continue;
                    /* indent = 2 spaces per level past the first */
                    char ind[32]; size_t io = 0;
                    for (int li = 1; li < depth && io + 2 < sizeof(ind); li++) { ind[io++] = ' '; ind[io++] = ' '; }
                    ind[io] = 0;
                    snprintf(lab_s, sizeof(lab_s), "%s%s %s", ind, mk, tx);
                    uisan(lab_s, t, sizeof(t));
                    if (!t[0] || junk_visible_line(t)) continue;
                    /* Quoted literal, like CODE rows: the leading indent is
                     * the whole point of a nested list, and an unquoted
                     * value has its leading spaces trimmed by the loader.
                     * Quotes inside are backslash-escaped so an item that is
                     * itself exactly "foo" keeps them. */
                    { char esc[1400]; size_t eo = 0;
                      for (const char *r = t; *r && eo + 2 < sizeof(esc); r++) {
                          if (*r == '"') esc[eo++] = '\\';
                          esc[eo++] = *r;
                      }
                      esc[eo] = 0;
                      UI_PUT("c_%d_kind=list\nc_%d_is_list=1\nc_%d_text=\"%s\"\n", rc, rc, rc, esc);
                    }
                } else if (strcmp(kind, "TROW") == 0) {
                    /* TROW|<header>|<cell>|<cell>...
                     * One row per <tr>, cells joined so the correspondence
                     * between a cell and its column survives. The separator
                     * is U+00B7, NOT '|': a pipe is the frame-dump field
                     * delimiter and uisan() rewrites it to '/'. My first
                     * version used " | " and shipped "Plan / Price".
                     * A leading 1 marks a header row. */
                    char *parts[68];
                    int nparts = 0;
                    char *cur = rest;
                    parts[nparts++] = cur;
                    while (*cur && nparts < 68) {
                        if (*cur == '|') { *cur = 0; parts[nparts++] = cur + 1; }
                        cur++;
                    }
                    if (nparts < 2) continue;
                    int is_hdr = (parts[0][0] == '1');
                    char joined[2048];
                    size_t jo = 0;
                    for (int ci = 1; ci < nparts; ci++) {
                        char cell[512], cellu[520];
                        uisan(parts[ci], cell, sizeof(cell));
                        /* drop empty cells: a trailing <td></td> should not
                         * read as a dangling separator */
                        if (!cell[0]) continue;
                        snprintf(cellu, sizeof(cellu), "%s", cell);
                        size_t need = strlen(cellu);
                        if (jo) need += 4;
                        if (jo + need + 1 >= sizeof(joined)) break;
                        if (jo) { memcpy(joined + jo, " \xc2\xb7 ", 4); jo += 4; }  /* U+00B7 */
                        memcpy(joined + jo, cellu, strlen(cellu));
                        jo += strlen(cellu);
                        joined[jo] = 0;
                    }
                    if (!jo) continue;
                    char rowlab[2100];
                    snprintf(rowlab, sizeof(rowlab), "%s%s", is_hdr ? "" : "", joined);
                    uisan(rowlab, t, sizeof(t));
                    if (!t[0] || junk_visible_line(t)) continue;
                    /* INLINE TABLE COLUMNS (2026-10-09): the positional
                     * cell payload for the renderer's equal-column draw
                     * (see Elem.cells). EMPTY cells are preserved here
                     * (unlike the joined label above, which drops them):
                     * column i of every row must mean the same column.
                     * uisan() leaves \x1E/\x1F alone and they are the
                     * payload's own delimiters, so they are stripped
                     * outright; overlong payloads fall back to the joined
                     * label exactly as today. Raw (no entities): the
                     * template splice escapes and apply_attr decodes,
                     * the same pipeline segments= already uses. */
                    char cellpay[3000];
                    size_t po = 0;
                    int pok = 1;
                    for (int ci = 1; ci < nparts && pok; ci++) {
                        char cell[512];
                        uisan(parts[ci], cell, sizeof(cell));
                        for (char *c = cell; *c; c++)
                            if (*c == '\x1e' || *c == '\x1f') *c = ' ';
                        size_t cl = strlen(cell);
                        /* REAL FIX 2026-10-11 (found proving computed
                         * widths): the delimiter gate was `if (po)` -
                         * position-based, so a LEADING empty cell wrote
                         * no delimiter (po is still 0) and ['','B']
                         * serialized as "B": one column, not two. The
                         * renderer's own contract is "column i of every
                         * row must mean the same column", which that
                         * silently broke for exactly the rows the
                         * computed grid needs it for. Delimit between
                         * cells (ci > 1), not when output exists. */
                        if (po + (ci > 1 ? 1 : 0) + cl + 1 >= sizeof(cellpay)) { pok = 0; break; }
                        if (ci > 1) cellpay[po++] = '\x1f';
                        memcpy(cellpay + po, cell, cl);
                        po += cl;
                    }
                    cellpay[po] = '\0';
                    if (!pok) cellpay[0] = '\0';
                    if (is_hdr)
                        /* is_trow stays 0 on a header row: both flags set
                         * would render the row twice (the template has one
                         * element per flag). */
                        UI_PUT("c_%d_kind=trow\nc_%d_is_thead=1\nc_%d_text=%s\n", rc, rc, rc, t);
                    else
                        UI_PUT("c_%d_kind=trow\nc_%d_is_trow=1\nc_%d_text=%s\n", rc, rc, rc, t);
                    if (cellpay[0]) UI_PUT("c_%d_cells=%s\n", rc, cellpay);
                    /* TABLE COMPUTED WIDTHS (2026-10-11): the run's
                     * column maxima ride the row (same pattern as
                     * cells= just above). Looked up past this
                     * branch's own drops, so a dropped row's counts
                     * are simply never emitted. */
                    if (nb_trow_counts && nb_trow_counts[ri])
                        UI_PUT("c_%d_ccounts=%s\n", rc, nb_trow_counts[ri]);
                } else if (strcmp(kind, "FILE") == 0) {
                    /* FILE|<name>|<accept>|<multiple>
                     * Not an editable field - there is no text to type. The
                     * row opens the house file-explorer and commits the
                     * chosen ABSOLUTE PATH to the fields file; submit then
                     * sees an existing file and sends multipart. Label
                     * shows the live pick so the row is honest about what
                     * will actually be uploaded. */
                    char *q[3] = {"", "", ""};
                    q[0] = rest;
                    for (int qi = 0; qi < 2; qi++) {
                        char *b = strchr(q[qi], '|');
                        if (!b) break;
                        *b = 0; q[qi + 1] = b + 1;
                    }
                    if (!q[0][0]) continue;
                    char nm[256], acc[256], lab_s[900];
                    uisan(q[0], nm, sizeof(nm));
                    uisan(q[1], acc, sizeof(acc));
                    char cur[PATH_BUF] = "";
                    {
                        char cf[PATH_BUF];
                        snprintf(cf, sizeof(cf), "%s/#.desktop/network_browser_fields.txt", g_house);
                        FILE *ff = fopen(cf, "r");
                        if (ff) {
                            char ln[PATH_BUF + 512];
                            while (fgets(ln, sizeof(ln), ff)) {
                                size_t L = strlen(ln);
                                while (L > 0 && (ln[L-1] == '\n' || ln[L-1] == '\r')) ln[--L] = 0;
                                char *t = strchr(ln, '\t');
                                if (!t) continue;
                                *t = 0;
                                if (!strcmp(ln, nm)) snprintf(cur, sizeof(cur), "%s", t + 1);
                            }
                            fclose(ff);
                        }
                    }
                    if (cur[0]) {
                        const char *base = strrchr(cur, '/');
                        snprintf(lab_s, sizeof(lab_s), "%s%s: %s",
                                 acc[0] ? acc : nm, cur[0] ? " (picked)" : "", base ? base + 1 : cur);
                    } else {
                        snprintf(lab_s, sizeof(lab_s), "%s: [choose file]",
                                 acc[0] ? acc : nm);
                    }
                    char nm_sq[PATH_BUF];
                    shell_escape_squote(nm, nm_sq, sizeof(nm_sq));
                    UI_PUT("c_%d_kind=file\nc_%d_is_file=1\nc_%d_text=%s\n", rc, rc, rc, lab_s);
                    UI_PUT("c_%d_action='%s/ops/nb_write_file.sh' 'file' '%s'\n",
                            rc, g_package_dir, nm_sq);
                } else if (strcmp(kind, "SELECT") == 0) {
                    /* SELECT|<name>|<value>|<label>|<selected>
                     * One clickable row per option. Choosing it appends
                     * name=value to the fields file - the same file text
                     * inputs use - so submit and validation need no new
                     * concept. The label shows which option is live: the
                     * projector tracks the choice from the fields file,
                     * falling back to the page default (selected attr). */
                    char *q[4] = {"", "", "", ""};
                    q[0] = rest;
                    for (int qi = 0; qi < 3; qi++) {
                        char *b = strchr(q[qi], '|');
                        if (!b) break;
                        *b = 0; q[qi + 1] = b + 1;
                    }
                    if (!q[0][0]) continue;
                    char nm[256], vv[1024], lb[700], lab_s[700];
                    uisan(q[0], nm, sizeof(nm));
                    uisan(q[1], vv, sizeof(vv));
                    uisan(q[2][0] ? q[2] : q[1], lb, sizeof(lb));
                    int is_def = (q[3] && q[3][0] == '1');
                    /* live choice wins over the page default */
                    int live = 0;
                    {
                        char cf[PATH_BUF];
                        snprintf(cf, sizeof(cf), "%s/#.desktop/network_browser_fields.txt", g_house);
                        FILE *ff = fopen(cf, "r");
                        if (ff) {
                            char ln[2048];
                            while (fgets(ln, sizeof(ln), ff)) {
                                size_t L = strlen(ln);
                                while (L > 0 && (ln[L-1] == '\n' || ln[L-1] == '\r')) ln[--L] = 0;
                                char *t = strchr(ln, '\t');
                                if (!t) continue;
                                *t = 0;
                                if (!strcmp(ln, nm)) live = !strcmp(t + 1, vv);
                            }
                            fclose(ff);
                        }
                    }
                    snprintf(lab_s, sizeof(lab_s), "%s%s%s",
                             live ? "[v] " : (is_def ? "[*] " : "[ ] "), lb[0] ? lb : vv, "");
                    char nm_sq[PATH_BUF], vv_sq[PATH_BUF];
                    shell_escape_squote(nm, nm_sq, sizeof(nm_sq));
                    shell_escape_squote(vv, vv_sq, sizeof(vv_sq));
                    UI_PUT("c_%d_kind=selopt\nc_%d_is_selopt=1\nc_%d_text=%s\n", rc, rc, rc, lab_s);
                    UI_PUT("c_%d_action='%s/ops/nb_write_select.sh' 'select' '%s' '%s'\n",
                            rc, g_package_dir, nm_sq, vv_sq);
                } else if (strcmp(kind, "SELECTEND") == 0) {
                    /* SELECTEND closes a group only so the projector can
                     * tell two selects with the same option text apart in
                     * a frame dump; nothing renders. */
                } else if (strcmp(kind, "CODE") == 0) {
                    /* CODE|<line> - one row per source line of a <pre>.
                     * Pipes come through as 0x7f (extractor escape); uisan
                     * already turns a raw '|' into '/', so restore the
                     * character here or C code would read 'x / y'. */
                    char code_s[2048];
                    snprintf(code_s, sizeof(code_s), "%s", rest);
                    /* Order matters: uisan() rewrites '|' to '/' because a
                     * raw pipe would break the pipe-delimited frame dump.
                     * Run uisan FIRST on the 0x7f-escaped text (uisan does
                     * not touch 0x7f), then restore the pipe afterwards -
                     * doing it the other way round silently rendered C's
                     * `1 | 2` as `1 / 2`, which changes what the code
                     * MEANS, the worst kind of wrong. */
                    uisan(code_s, t, sizeof(t));
                    for (char *c2 = t; *c2; c2++) if (*c2 == 0x7f) *c2 = '|';
                    /* Backslash-escape literal quotes so the renderer's quoted-value
                     * convention does not eat the quotes of a line that is
                     * exactly "foo". Backslashes are LEFT ALONE: the renderer
                     * reads <backslash><backslash>n as a real line break, so
                     * doubling a code line's own `\n` would corrupt the very
                     * string literal we are trying to display. */
                    { char esc[4096]; size_t eo = 0;
                      for (const char *r = t; *r && eo + 2 < sizeof(esc); r++) {
                          if (*r == '"') esc[eo++] = '\\';
                          esc[eo++] = *r;
                      }
                      esc[eo] = 0;
                      snprintf(t, sizeof(t), "%s", esc); }
                    /* Leading indentation is dropped downstream: the
                     * shared var loader (kh_load_vars in
                     * khtpm_core_render.c) trims ' ' and '\t' off the front
                     * of every value in every window, and changing that is
                     * a shared-renderer blast radius well past this lane.
                     * Workaround considered and rejected: re-indent with
                     * U+00A0, which survives the trim - but then Ctrl+C on
                     * a code row hands the user invisible NBSPs and their
                     * code breaks silently. Line STRUCTURE (one row per
                     * source line) is the win that costs nothing; the
                     * indent is a renderer-contract follow-up. */
                    if (!t[0]) continue;
                    /* Quote the value so the renderer's kh_load_vars() treats it as
                     * LITERAL and keeps the leading indentation. That loader
                     * trims a padded `key= value` for every window in the
                     * house, and a value beginning with a double quote is
                     * the opt-out (measured: no existing ui/state file uses
                     * one). Without this a code block's shape is gone by the
                     * time it reaches the row. */
                    UI_PUT("c_%d_kind=code\nc_%d_is_code=1\nc_%d_text=\"%s\"\n", rc, rc, rc, t);
                } else if (strcmp(kind, "DL") == 0) {
                    /* DOWNLOADS (2026-10-13): DL = <name>|<bytes>|<path>.
                     * The kind token is "DL", not "DOWNLOAD": the projector
                     * reads every row kind into a char[8], so an 8-letter
                     * kind arrives as "DOWNLOA" and silently matches
                     * nothing - the file saved and the row never appeared.
                     * The row shows all three because the KPI asks for
                     * size and path, and because a user who cannot see
                     * where a file went assumes the file was lost. */
                    char nm[512] = "", pa[PATH_BUF] = "";
                    long long bytes = 0;
                    const char *p1 = strchr(rest, '|');
                    if (p1) {
                        const char *p2 = strchr(p1 + 1, '|');
                        if (p2) {
                            size_t nl = (size_t)(p1 - rest);
                            if (nl >= sizeof(nm)) nl = sizeof(nm) - 1;
                            memcpy(nm, rest, nl);
                            nm[nl] = '\0';
                            bytes = atoll(p1 + 1);
                            snprintf(pa, sizeof(pa), "%s", p2 + 1);
                        }
                    }
                    if (!nm[0]) snprintf(nm, sizeof(nm), "download");
                    char shown[PATH_BUF + 400];
                    /* " - " not "\n": ui.txt is one key=value per line, so a
                     * real newline would split the row in half, and the
                     * literal backslash-n the first version produced is
                     * what the pane actually showed. */
                    snprintf(shown, sizeof(shown), "Downloaded %s (%lld bytes) - %s",
                             nm, bytes, pa);
                    uisan(shown, t, sizeof(t));
                    UI_PUT("c_%d_kind=download\nc_%d_is_download=1\nc_%d_is_text=1\nc_%d_text=%s\n",
                           rc, rc, rc, rc, t);
                    UI_PUT("c_%d_name=%s\nc_%d_size=%lld\nc_%d_path=%s\n",
                           rc, nm, rc, bytes, rc, pa);
                } else if (strcmp(kind, "PRINT") == 0) {
                    /* PRINT (2026-11-04): mirror DL exactly - the manager
                     * publishes one row after a print job; the pane shows
                     * it like a download row: file, bytes, path. Same
                     * 8-char-kind rule, same pipe format:
                     *   PRINT|<name>|<bytes>|<path>                      */
                    char nm[512] = "", pa[PATH_BUF] = "";
                    long long bytes = 0;
                    const char *p1 = strchr(rest, '|');
                    if (p1) {
                        const char *p2 = strchr(p1 + 1, '|');
                        if (p2) {
                            size_t nl = (size_t)(p1 - rest);
                            if (nl >= sizeof(nm)) nl = sizeof(nm) - 1;
                            memcpy(nm, rest, nl);
                            nm[nl] = '\0';
                            bytes = atoll(p1 + 1);
                            snprintf(pa, sizeof(pa), "%s", p2 + 1);
                        }
                    }
                    if (!nm[0]) snprintf(nm, sizeof(nm), "page");
                    char shown[PATH_BUF + 400];
                    snprintf(shown, sizeof(shown), "Printed %s (%lld bytes) - %s",
                             nm, bytes, pa);
                    uisan(shown, t, sizeof(t));
                    UI_PUT("c_%d_kind=print\nc_%d_is_text=1\nc_%d_text=%s\n",
                           rc, rc, rc, t);
                    UI_PUT("c_%d_name=%s\nc_%d_size=%lld\nc_%d_path=%s\n",
                           rc, nm, rc, bytes, rc, pa);
                } else if (strcmp(kind, "TEXT") == 0) {
                    /* swallowed by a rich-paragraph row above */
                    if (ri < rich_until) continue;
                    uisan(rest, t, sizeof(t));
                    /* Walker pass: drop wiki chrome / jump links even when they arrived via the worker RENDER rows, which bypass junk_visible_line() in the extractor. */
                    if (junk_visible_line(t)) continue;
                    UI_PUT("c_%d_kind=text\nc_%d_is_text=1\nc_%d_text=%s\n", rc, rc, rc, t);
                    if (click_action[0]) UI_PUT("c_%d_sel=%s\nc_%d_click_action=%s", rc, pending_sel, rc, click_action);
                } else if (strcmp(kind, "LINK") == 0) {
                    char *b2 = strchr(rest, '|');
                    if (b2) { *b2 = 0; snprintf(s2, sizeof(s2), "%s", b2 + 1); } else s2[0] = 0;
                    char url_sq[PATH_BUF * 2], lab_s[700];
                    uisan(s2[0] ? s2 : rest, lab_s, sizeof(lab_s));
                    /* Milestone 2 (2026-10-07, live click test): a LINK
                     * whose URL contains whitespace is malformed (emitted
                     * as `LINK|<url> <label>` with a space, not a pipe -
                     * the worker RENDER builder's shape). Clicking it
                     * submitted the whole string as a YouTube search.
                     * Never navigate on it; show the label as plain text
                     * so nothing clickable lies. Emitter-side fix belongs
                     * to the worker RENDER format (opencode-fix lane). */
                    if (strpbrk(rest, " \t\r\n") != NULL) {
                        if (lab_s[0] && strcmp(lab_s, rest) != 0 && !junk_visible_line(lab_s)) {
                            UI_PUT("c_%d_kind=text\nc_%d_is_text=1\nc_%d_text=%s\n", rc, rc, rc, lab_s);
                            rc++;
                        }
                        continue;
                    }
                    /* Drop jump-links / sidebar nav links (worker rows bypass the extractor filter). */
                    if (junk_visible_line(lab_s)) continue;
                    /* Milestone 2 (2026-10-07): fragment-only hrefs (# with
                     * no path) navigate nowhere - render a labeled one
                     * (TOC entries) as plain TEXT, drop unlabeled ones.
                     * Consecutive identical LINK rows (infobox+body+footer
                     * repeats) collapse to one. */
                    { const char *u = rest;
                      while (*u == ' ') u++;
                      if (*u == '#' || *u == '\0') {
                          /* Strip the '#' + anchor run and collapse the
                           * interior tabs: the row showed "#History
                           * <tabs> 1History" otherwise. */
                          char frag[700];
                          snprintf(frag, sizeof(frag), "%s", lab_s);
                          { char *t = frag;
                            while (*t == '#' || *t == ' ' || *t == '\t') t++;
                            if (t != frag) memmove(frag, t, strlen(t) + 1); }
                          collapse_ws(frag);
                          if (frag[0] && !junk_visible_line(frag)) {
                              UI_PUT("c_%d_kind=text\nc_%d_is_text=1\nc_%d_text=%s\n", rc, rc, rc, frag);
                              rc++;
                          }
                          continue;
                      } }
                    { static char last_link_url[PATH_BUF], last_link_lab[700];
                      static int last_link_rc = -1;
                      if (last_link_rc == rc - 1 && strcmp(last_link_url, rest) == 0 &&
                          strcmp(last_link_lab, lab_s) == 0) continue;
                      snprintf(last_link_url, sizeof(last_link_url), "%s", rest);
                      snprintf(last_link_lab, sizeof(last_link_lab), "%s", lab_s);
                      last_link_rc = rc; }
                    shell_escape_squote(rest, url_sq, sizeof(url_sq));
                    UI_PUT("c_%d_kind=link\nc_%d_is_link=1\nc_%d_text=%s\n", rc, rc, rc, lab_s);
                    UI_PUT("c_%d_action='%s/ops/nb_write_go.sh' 'go' '%s'\n", rc, g_package_dir, url_sq);
                } else if (strcmp(kind, "INPUT") == 0) {
                    /* INPUT|name|type|value|placeholder -> editable cli_io.
                     * Committing the field appends name=value to the fields
                     * file (see nb_write_field.sh); submit reads it back. */
                    char *f[5] = {"", "", "", "", ""};
                    f[0] = rest;
                    for (int fi = 0; fi < 4; fi++) {
                        char *b = strchr(f[fi], '|');
                        if (!b) break;
                        *b = 0; f[fi + 1] = b + 1;
                    }
                    char nm[256], vv[1024], ph[256], lab_s[700];
                    uisan(f[0], nm, sizeof(nm));
                    uisan(f[2], vv, sizeof(vv));
                    uisan(f[3], ph, sizeof(ph));
                    uisan(ph[0] ? ph : nm, lab_s, sizeof(lab_s));
                    if (!nm[0]) continue;
                    if (f[4][0] == '1') {
                        size_t ll = strlen(lab_s);
                        if (ll + 3 < sizeof(lab_s)) { lab_s[ll] = ' '; lab_s[ll+1] = '*'; lab_s[ll+2] = 0; }
                    }
                    if (!strcmp(f[1], "checkbox") || !strcmp(f[1], "radio")) {
                        /* Toggle item: [x]/[ ] + name. Live state comes
                         * from the checks file (toggled), falling back to
                         * the page default (f[2]). f[3] is the submit value. */
                        int on = (vv[0] != 0);
                        {
                            char cf[PATH_BUF];
                            snprintf(cf, sizeof(cf), "%s/#.desktop/network_browser_checks.txt", g_house);
                            FILE *ff = fopen(cf, "r");
                            if (ff) {
                                char ln[1024];
                                while (fgets(ln, sizeof(ln), ff)) {
                                    size_t L = strlen(ln);
                                    while (L > 0 && (ln[L-1] == '\n' || ln[L-1] == '\r')) ln[--L] = 0;
                                    char *t = strchr(ln, '\t');
                                    if (!t) continue;
                                    *t = 0;
                                    if (!strcmp(ln, f[0])) on = !strcmp(t + 1, "on");
                                }
                                fclose(ff);
                            }
                        }
                        char nm_sq[PATH_BUF], sv_sq[1024];
                        shell_escape_squote(f[0], nm_sq, sizeof(nm_sq));
                        shell_escape_squote(f[3][0] ? f[3] : "on", sv_sq, sizeof(sv_sq));
                        char tlab[700];
                        snprintf(tlab, sizeof(tlab), "[%s] %s", on ? "x" : " ", nm);
                        UI_PUT("c_%d_kind=check\nc_%d_is_check=1\nc_%d_text=%s\n", rc, rc, rc, tlab);
                        UI_PUT("c_%d_action='%s/ops/nb_write_toggle.sh' 'toggle' '%s' '%s' '%d'\n",
                               rc, g_package_dir, nm_sq, sv_sq, on ? 1 : 0);
                        rc++;
                        continue;
                    }
                    char nm_sq[PATH_BUF];
                    shell_escape_squote(f[0], nm_sq, sizeof(nm_sq));
                    /* AUTOFILL (2026-10-12): a value remembered for this
                     * exact (origin, name) fills the field, so returning
                     * to a form shows what you last typed. Deliberately
                     * does NOT override a value the PAGE itself shipped:
                     * a server-rendered default is the site's own answer
                     * (a CSRF token, a chosen currency), and silently
                     * replacing it would be worse than not filling at
                     * all. type=password is never filled and never
                     * remembered. */
                    char af_origin[512];
                    autofill_origin(g_current_url, af_origin, sizeof(af_origin));
                    char af_val[1024];
                    int is_password = !strcmp(f[1], "password");
                    if (af_origin[0] && vv[0] == '\0' && !is_password &&
                        autofill_lookup(af_origin, f[0], af_val, sizeof(af_val)))
                        snprintf(vv, sizeof(vv), "%s", af_val);
                    UI_PUT("c_%d_kind=input\nc_%d_is_input=1\nc_%d_text=%s\n", rc, rc, rc, lab_s);
                    UI_PUT("c_%d_content=%s\n", rc, vv);
                    /* Two scripts on one Enter, in order: the live field
                     * commit first (submit must see this session's value
                     * even if the jar write is refused), then the remember.
                     * A ';' not '&&' - a jar write that fails must not
                     * swallow the commit that already happened. */
                    if (af_origin[0] && !is_password) {
                        char o_sq[1024];
                        shell_escape_squote(af_origin, o_sq, sizeof(o_sq));
                        /* The renderer appends dir, house_root and the
                         * typed value at the END of the whole action
                         * string (default_cli_io_run_action), so in a
                         * plain "cmd1; cmd2" action only cmd2 ever
                         * receives them - measured 2026-12-13: Enter in
                         * the sign-in identifier field recorded the
                         * autofill line but nb_write_field.sh exited on
                         * its usage check (2 args), so no commit ever
                         * reached fields.txt and JS pages never saw the
                         * typed value. Wrapping both calls in a shell
                         * function makes the appended words the call's
                         * $2/$3/$4, which both scripts then receive in
                         * their documented shapes (field: 5 args,
                         * remember: 6 args). Order and ';' semantics
                         * unchanged: commit first, jar second. */
                        UI_PUT("c_%d_action=commit(){ '%s/ops/nb_write_field.sh' 'field' '%s' \"$2\" \"$3\" \"$4\"; '%s/ops/nb_write_autofill.sh' remember '%s' '%s' \"$2\" \"$3\" \"$4\"; }; commit x\n",
                               rc, g_package_dir, nm_sq, g_package_dir, nm_sq, o_sq);
                    } else {
                        UI_PUT("c_%d_action='%s/ops/nb_write_field.sh' 'field' '%s'\n", rc, g_package_dir, nm_sq);
                    }
                } else if (strcmp(kind, "BUTTON") == 0) {
                    /* BUTTON|action|method|label -> submit item. */
                    char *b2 = strchr(rest, '|');
                    char *b3 = b2 ? strchr(b2 + 1, '|') : NULL;
                    if (!b2 || !b3) continue;
                    *b2 = 0; *b3 = 0;
                    char act_sq[PATH_BUF * 2], meth_sq[64], lab_s[700];
                    shell_escape_squote(rest, act_sq, sizeof(act_sq));
                    shell_escape_squote(b2 + 1, meth_sq, sizeof(meth_sq));
                    uisan(b3 + 1, lab_s, sizeof(lab_s));
                    UI_PUT("c_%d_kind=button\nc_%d_is_button=1\nc_%d_text=%s\n", rc, rc, rc, lab_s[0] ? lab_s : "Submit");
                    UI_PUT("c_%d_action='%s/ops/nb_write_submit.sh' 'submit' '%s' '%s'\n", rc, g_package_dir, act_sq, meth_sq);
                } else if (strcmp(kind, "IMG") == 0) {
                    char *q1 = strchr(rest, '|');
                    char *img_path = NULL; char *img_alt = NULL;
                    if (q1) {
                        *q1 = '\0';
                        char *q2 = q1 + 1;
                        char *q3 = strchr(q2, '|');
                        char *q4 = q3 ? strchr(q3+1, '|') : NULL;
                        char *q5 = q4 ? strchr(q4+1, '|') : NULL;
                        if (q3 && q4 && q5) {
                            *q3 = '\0'; *q4 = '\0'; *q5 = '\0';
                            img_path = q4 + 1; img_alt = q5 + 1;
                            snprintf(s2, sizeof(s2), "%s", img_alt);
                            uisan(img_path, s1, sizeof(s1));
                        } else {
                            snprintf(s2, sizeof(s2), "%s", q2);
                            uisan(rest, s1, sizeof(s1));
                        }
                    } else {
                        uisan(rest, s1, sizeof(s1));
                        s2[0] = '\0';
                    }
                    /* An image with no alt text (or alt="") used to render as a row with an
                     * EMPTY label - a silent blank strip that reads like a
                     * rendering bug rather than like "there is a picture
                     * here". alt="" is the HTML way of saying decorative,
                     * so we keep the row but say so plainly instead of
                     * pretending the page is empty. */
                    char lab_s[700];
                    if (s2[0]) uisan(s2, lab_s, sizeof(lab_s));
                    else snprintf(lab_s, sizeof(lab_s), "[image, no alt text]");
                    if (strcmp(lab_s, "browser-render") == 0)
                        UI_PUT("c_%d_kind=img\nc_%d_is_hero=1\nc_%d_sprite=%s\nc_%d_label=%s\n", rc, rc, rc, s1, rc, lab_s);
                    else
                        UI_PUT("c_%d_kind=img\nc_%d_is_media=1\nc_%d_sprite=%s\nc_%d_label=%s\n", rc, rc, rc, s1, rc, lab_s);
                    if (click_action[0]) UI_PUT("c_%d_sel=%s\nc_%d_click_action=%s", rc, pending_sel, rc, click_action);
                    /* V4 2026-09-12: an IMG immediately tailed by a LINK
                     * row is the tile's action (watch-page related videos
                     * arrive as IMG+LINK pairs) - emit the go: and consume
                     * the LINK, mirroring the chhtml writer's img+link
                     * run pairing so both projections stay clickable. */
                    if (ri + 1 < nrow && strncmp(rows[ri + 1], "LINK|", 5) == 0) {
                        char *lnext = rows[ri + 1] + 5;
                        char *ubar = strchr(lnext, '|');
                        if (ubar) *ubar = 0;
                        char url_sq[PATH_BUF * 2];
                        shell_escape_squote(lnext, url_sq, sizeof(url_sq));
                        UI_PUT("c_%d_action='%s/ops/nb_write_go.sh' 'go' '%s'\n", rc, g_package_dir, url_sq);
                        ri++;
                    }
                } else if (strcmp(kind, "VIDEO") == 0) {
                    /* VIDEO|<sprite_dir>|<url>|<alt> */
                    char *b2 = strchr(rest, '|');
                    char vurl[1024] = "", valt[700] = "";
                    if (b2) {
                        *b2 = 0;
                        char *vu = b2 + 1;
                        char *b3 = strchr(vu, '|');
                        if (b3) { *b3 = 0; snprintf(valt, sizeof(valt), "%s", b3 + 1); }
                        snprintf(vurl, sizeof(vurl), "%s", vu);
                    }
                    uisan(rest, s1, sizeof(s1));
                    char lab_s[700]; uisan(valt[0] ? valt : "play", lab_s, sizeof(lab_s));
                    if (g_video_v3 && g_video_sess[0]) {
                        /* V3: live canvas row. The canvas sprite is the op's
                         * surface.raw path; kh_draw_canvas reads dims from the
                         * sibling surface.receipt.txt (frame_w/h). */
                        char raw_s[PATH_BUF];
                        snprintf(raw_s, sizeof(raw_s), "%s/surface.raw", g_video_sess);
                        UI_PUT("c_%d_kind=video\nc_%d_is_media=1\nc_%d_is_canvas=1\nc_%d_sprite=%s\nc_%d_label=%s\n", rc, rc, rc, rc, raw_s, rc, lab_s);
                        /* V4 (2026-09-14, "Nav row with play/pause +
                         * progress"): TWO extra content rows under the
                         * canvas, both show=-carried by the static xhtpm's
                         * own play/bar drop-in rows:
                         *   rc+1 = play/pause toggle (label = the ACTION
                         *          shown: pause when playing, play when
                         *          paused; nb_video_cmd.sh reads video.state
                         *          to decide which control to write)
                         *   rc+2 = generic <bar> progress strip - value/max
                         *          in centiseconds (player's float seconds
                         *          x100), centered mm:ss label, seek onClick
                         *          with a literal %FRAC the RENDERER replaces
                         *          with the 0.0..1.0 click fraction (generic
                         *          <bar> capability, see Elem's bar_max
                         *          comment in khtpm_render_core.c). */
                        double ph_pos = 0.0, ph_dur = 0.0;
                        video_read_playhead(g_video_sess, &ph_pos, &ph_dur);
                        const char *vst = video_read_state(g_video_sess);
                        int is_playing = (strcmp(vst, "playing") == 0);
                        /* ▌▌ = pause glyph (U+258C x2), ▶ = play (U+25B6):
                         * both in DejaVu Sans, the only text-glyph fallback
                         * the shared draw already uses. Holdings render the
                         * ACTION on the button (standard media convention:
                         * clicking the shown glyph does that thing). */
                        const char *play_label = is_playing
                            ? "\xE2\x96\x8C\xE2\x96\x8C"
                            : "\xE2\x96\xB6";
                        char toc_cmd[PATH_BUF * 2];
                        snprintf(toc_cmd, sizeof(toc_cmd),
                                 "'%s/ops/nb_video_cmd.sh' 'toggle' '%s'",
                                 g_package_dir, g_video_sess);
                        UI_PUT("c_%d_is_play=1\nc_%d_play_label=%s\nc_%d_play_action=%s\n",
                               rc + 1, rc + 1, play_label, rc + 1, toc_cmd);
                        int cs_pos = (int)(ph_pos * 100);
                        int cs_dur = (int)(ph_dur * 100);
                        char t1[16], t2[16], bar_text[48];
                        video_format_time(t1, sizeof(t1), ph_pos);
                        video_format_time(t2, sizeof(t2), ph_dur);
                        snprintf(bar_text, sizeof(bar_text), "%s / %s", t1, t2);
                        char seek_cmd[PATH_BUF * 2];
                        snprintf(seek_cmd, sizeof(seek_cmd),
                                 "'%s/ops/nb_video_cmd.sh' 'seek' '%s' %%FRAC",
                                 g_package_dir, g_video_sess);
                        UI_PUT("c_%d_is_bar=1\nc_%d_bar_value=%d\nc_%d_bar_max=%d\nc_%d_bar_text=%s\nc_%d_bar_action=%s\n",
                               rc + 2, rc + 2, cs_pos, rc + 2, cs_dur,
                               rc + 2, bar_text, rc + 2, seek_cmd);
                        rc += 2; /* consumed indexes rc+1 and rc+2; final
                                  * rc++ below closes at rc+3 (canvas + 2) */
                    } else {
                        char url_sq[PATH_BUF * 2];
                        shell_escape_squote(vurl, url_sq, sizeof(url_sq));
                        UI_PUT("c_%d_kind=video\nc_%d_is_media=1\nc_%d_sprite=%s\nc_%d_label=%s\n", rc, rc, rc, s1, rc, lab_s);
                        if (vurl[0] != '-')   /* a leading '-' would be an ffplay option */
                            UI_PUT("c_%d_action=ffplay -autoexit -loglevel error '%s'\n", rc, url_sq);
                    }
                } else {
                    continue;
                }
                rc++;
            }
            free(rows);
            /* INLINE SPANS step 3: free the pre-pass above (NULL-safe -
             * every path that skips it leaves these NULL). */
            if (nb_rg) {
                int gi, k;
                for (gi = 0; gi < nb_nrg; gi++) {
                    if (nb_rg[gi].segs) {
                        for (k = 0; k < nb_rg[gi].nseg; k++) {
                            free(nb_rg[gi].segs[k].text);
                            free(nb_rg[gi].segs[k].url);
                        }
                        free(nb_rg[gi].segs);
                    }
                    free(nb_rg[gi].label);
                    free(nb_rg[gi].payload);
                }
                free(nb_rg);
            }
            free(nb_row_para);
            free(nb_row_rich);
            free(nb_row_tl);
            free(nb_scratch);
            free(nb_scratch2);
            if (nb_trow_counts) {
                int fi;
                for (fi = 0; fi < nb_trow_n; fi++)
                    free(nb_trow_counts[fi]);
                free(nb_trow_counts);
            }
            }
        }
        if (total_rows > processed) dropped_rows = total_rows - processed;
        UI_PUT("content_count=%d\n", rc);
        UI_PUT("content_empty=%d\n", rc == 0 ? 1 : 0);
        if (g_ui_truncated)
            UI_PUT("empty_msg=Page too large for the projection buffer - showing what fits\n");
        else if (dropped_rows > 0) {
            char note[256];
            snprintf(note, sizeof(note),
                     "[showing %d of %d rows - the rest did not fit this window]", rc, rc + dropped_rows);
            UI_PUT("c_%d_kind=text\nc_%d_is_text=1\nc_%d_text=%s\n", rc, rc, rc, note);
            rc++;
            UI_PUT("content_count=%d\n", rc);
        }
        else
            UI_PUT("empty_msg=Ready - enter a URL above\n");
    }

    /* devtools console - the worker's NBW_CONSOLE capture tail (console.*
     * lines + eval: source/result echoes). Ring of the last 200 lines. */
    {
        if (g_console_path[0]) trim_tail_file(g_console_path, 262144);
        char *clines[200];
        int ci = 0;
        FILE *cf = g_console_path[0] ? fopen(g_console_path, "r") : NULL;
        if (cf) {
            char line[1400];
            while (fgets(line, sizeof(line), cf)) {
                size_t L = strlen(line);
                while (L > 0 && (line[L-1] == '\n' || line[L-1] == '\r')) line[--L] = 0;
                if (!line[0]) continue;
                char *d = strdup(line);
                if (!d) continue;
                if (ci == 200) {           /* drop oldest, keep last 199 */
                    free(clines[0]);
                    memmove(clines, clines + 1, sizeof(char *) * 199);
                    ci = 199;
                }
                clines[ci++] = d;
            }
            fclose(cf);
        }
        for (int i = 0; i < ci; i++) {
            char s[1500];
            uisan(clines[i], s, sizeof(s));
            UI_PUT("con_%d_text=%s\n", i, s);
            free(clines[i]);
        }
        UI_PUT("n_console=%d\n", g_side_r ? ci : 0);
        UI_PUT("no_console=%d\n", (g_side_r && ci == 0) ? 1 : 0);
    }

#undef UI_PUT
    static char *g_last_ui = NULL;
    if (g_last_ui && strcmp(g_last_ui, buf) == 0) { free(buf); return; }
    free(g_last_ui);
    g_last_ui = buf;

    char tmp_path[PATH_BUF];
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", g_ui_output_path);
    FILE *wf = fopen(tmp_path, "w");
    if (!wf) { fprintf(stderr, "network_browser_manager: cannot write %s\n", tmp_path); return; }
    fputs(buf, wf);
    fclose(wf);
    rename(tmp_path, g_ui_output_path);
}

/* REAL, NEW 2026-09-01 (ported from khtpm_open_hai_manager.c) - check
 * if the parent renderer process is still alive. Module processes
 * (launched via the renderer's generic <module> tag) should self-exit
 * when their parent dies. */
static int parent_still_alive(void) {
    if (!g_package_dir[0]) return 1;
    char path[PATH_BUF];
    snprintf(path, sizeof(path), "%s/module_parent.pid", g_package_dir);
    FILE *f = fopen(path, "r");
    if (!f) return 1;
    int pid = 0;
    int got = fscanf(f, "%d", &pid);
    fclose(f);
    if (got != 1 || pid <= 0) return 1;
    if (kill((pid_t)pid, 0) == 0) return 1;
    return errno != ESRCH;
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s <house_root> [pkg_dir] [ui]\n", argv[0]); return 1; }
    signal(SIGPIPE, SIG_IGN);   /* plan step 5: dying worker writes must not kill us */
    { char *rp = realpath(argv[1], NULL);
      if (rp) { snprintf(g_house, sizeof(g_house), "%s", rp); free(rp); }
      else snprintf(g_house, sizeof(g_house), "%s", argv[1]); }
    snprintf(g_package_dir, sizeof(g_package_dir), "%s/&.hq-apps/network", g_house);
    for (int ai = 2; ai < argc; ai++)
        if (strcmp(argv[ai], "ui") == 0) g_mode_ui = 1;

    char desktop[PATH_BUF];
    path_join(desktop, sizeof(desktop), g_house, "#.desktop");
    mkdir_p_local(desktop);
    mkdir_p_local(g_package_dir);
    path_join(g_request_path, sizeof(g_request_path), desktop, "network_browser_request.txt");
    path_join(g_page_state_path, sizeof(g_page_state_path), desktop, "network_browser_page.state.txt");
    path_join(g_status_path, sizeof(g_status_path), desktop, "network_browser_status.state.txt");
    path_join(g_back_path, sizeof(g_back_path), desktop, "network_browser_back.txt");
    path_join(g_forward_path, sizeof(g_forward_path), desktop, "network_browser_forward.txt");
    path_join(g_visit_log_path, sizeof(g_visit_log_path), desktop, "network_browser_history.log.txt");
    path_join(g_bookmark_path, sizeof(g_bookmark_path), desktop, "network_browser_bookmarks.txt");
    path_join(g_worker_err_path, sizeof(g_worker_err_path), desktop, "network_browser_worker.err.log");
    path_join(g_pane_geom_path, sizeof(g_pane_geom_path), desktop, "khtpm_pane_geom.state.txt");
    path_join(g_console_path, sizeof(g_console_path), desktop, "network_browser_console.txt");
    {
        char lockpath[PATH_BUF];
        path_join(lockpath, sizeof(lockpath), desktop, "network_browser_manager.lock");
        acquire_house_lock(lockpath);
    }
    path_join(g_tabs_path, sizeof(g_tabs_path), desktop, "network_browser_tabs.txt");
    path_join(g_tabs_root, sizeof(g_tabs_root), desktop, "nb_tabs");
    mkdir_p_local(g_tabs_root);
    {
        char oldhist[PATH_BUF];
        struct stat st;
        path_join(oldhist, sizeof(oldhist), desktop, "network_browser_history.txt");
        if (stat(g_back_path, &st) != 0 && stat(oldhist, &st) == 0)
            rename(oldhist, g_back_path);
        copy_file_if_missing(g_back_path, g_visit_log_path);
    }

    /* REAL, NEW 2026-09-01 - .chtpm output path, same pattern as
     * khtpm_open_hai_manager.c's own g_chtpm_output_path setup */
    snprintf(g_chtpm_output_path, sizeof(g_chtpm_output_path), "%s/&.hq-apps/network/network-browser-hq.chtpm", g_house);
    snprintf(g_ui_output_path, sizeof(g_ui_output_path), "%s/#.desktop/network-browser-hq_ui.txt", g_house);

    char tmpdir[PATH_BUF];
    snprintf(tmpdir, sizeof(tmpdir), "%s/&.hq-apps/network/tmp", g_house);
    mkdir_p_local(tmpdir);
    path_join(g_tmp_html_path, sizeof(g_tmp_html_path), tmpdir, "fetch.html");
    path_join(g_tmp_dom_path, sizeof(g_tmp_dom_path), tmpdir, "fetch.dom");
    path_join(g_curl_url_path, sizeof(g_curl_url_path), tmpdir, "curl.url.cfg");
    path_join(g_curl_cookie_path, sizeof(g_curl_cookie_path), desktop, "nb_curl_cookies.txt");
    path_join(g_fetch_pid_path, sizeof(g_fetch_pid_path), tmpdir, "fetch.pid");
    path_join(g_js_script_path, sizeof(g_js_script_path), tmpdir, "page.js");
    path_join(g_js_style_path, sizeof(g_js_style_path), tmpdir, "style.css");
    {
        const char *wenv = getenv("NB_JS_WORKER");
        const char *aenv = getenv("NB_BROWSER_WORKER_AUTO");
        const char *denv = getenv("NB_BROWSER_WORKER_DOMAINS");
        g_browser_worker_auto = (aenv && aenv[0] && strcmp(aenv, "0") != 0) ? 1 : 0;
        if (denv && denv[0]) snprintf(g_browser_worker_domains, sizeof(g_browser_worker_domains), "%s", denv);
        if (wenv && wenv[0]) {
            snprintf(g_js_worker_path, sizeof(g_js_worker_path), "%s", wenv);
            g_browser_worker = 1;
            g_browser_worker_explicit = 1;
        } else if (g_browser_worker_auto) {
            char cpath[PATH_BUF];
            snprintf(cpath, sizeof(cpath), "%s/ops/+x/nb_js_worker_chrome.+x", g_package_dir);
            FILE *cp = fopen(cpath, "r");
            if (cp) { fclose(cp); snprintf(g_js_worker_path, sizeof(g_js_worker_path), "%s", cpath); g_browser_worker = 1; }
            else { snprintf(g_js_worker_path, sizeof(g_js_worker_path), "%s/ops/+x/nb_js_worker.+x", g_package_dir); g_browser_worker = 0; }
        } else {
            snprintf(g_js_worker_path, sizeof(g_js_worker_path), "%s/ops/+x/nb_js_worker.+x", g_package_dir);
            g_browser_worker = 0;
        }
    }
    snprintf(g_media_op_path, sizeof(g_media_op_path), "%s/ops/+x/nb_media_to_sprite.+x", g_package_dir);
    path_join(g_media_root, sizeof(g_media_root), desktop, "nb_sprites");
    mkdir_p_local(g_media_root);
    snprintf(g_video_player_path, sizeof(g_video_player_path), "%s/ops/+x/nb_video_player.+x", g_package_dir);
    snprintf(g_video_pump_path, sizeof(g_video_pump_path), "%s/ops/+x/nb_video_pump.+x", g_package_dir);
    snprintf(g_video_play_path, sizeof(g_video_play_path), "%s/ops/+x/nb_video_play.+x", g_package_dir);
    snprintf(g_video_sess, sizeof(g_video_sess), "%s/&.hq-apps/network/tmp/nb_video0", g_house);
    video_stop_all(); /* stale session from a previous run */

    /* ensure the request file exists and is empty on startup - same
     * "never assume, always create" discipline khtpm_open_hai_manager.c uses. */
    { FILE *f = fopen(g_request_path, "a"); if (f) fclose(f); }
    publish_status("idle");

    /* Restore last tabs+snapshots if present. Never wipe live session files
     * (page.state, tabs.txt, nb_tabs/). Request file is only opened append so
     * a leftover go: is not invented; handle_request still consumes one line. */
    session_restore_on_start();

    write_chtpm_projection();

    for (;;) {
        handle_request();
        consume_pending_nav();
        {
            static int last_gutter_sent = -2;
            int pg = -1;
            if (g_pane_geom_path[0]) {
                FILE *gf = fopen(g_pane_geom_path, "rb");
                if (gf) {
                    char gl[256];
                    while (fgets(gl, sizeof(gl), gf)) {
                        const char *k = strstr(gl, "content_gutter=");
                        if (k && (k == gl || k[-1] == '\n')) { pg = atoi(k + strlen("content_gutter=")); break; }
                    }
                    fclose(gf);
                }
            }
            if (pg >= 0 && pg != last_gutter_sent) {
                char gcmd[32];
                int n = snprintf(gcmd, sizeof(gcmd), "GUTTER\n%d\n", pg);
                if (worker_send(gcmd, (size_t)n)) last_gutter_sent = pg;
            }
        }
        /* Pushed RENDER frames from the worker's tick loop. Drained HERE,
         * in the idle path, before the projection is written - otherwise a
         * page that updates itself while idle would only ever be seen on
         * the next navigation. Cheap when idle: one poll that returns
         * immediately, and the common case is "nothing pushed". */
        field_sync_poll();
        drain_worker_push();
        write_chtpm_projection();

        if (!parent_still_alive()) {
            fprintf(stderr, "network_browser_manager: parent renderer is gone - exiting\n");
            video_stop_all();
            worker_quit();
            break;
        }
        /* Browser-owned visual parity: refresh chrome screenshot periodically so
         * the injected page image stays live (static snapshot -> periodic). */
        {
            static time_t last_shot_t = 0;
            time_t now = time(NULL);
            /* Active-tab guard: only refresh while the displayed page IS the
             * browser-owned one. Otherwise we'd SHOT the worker's page into
             * whichever tab is being viewed (wrong sprite, wasted work). */
            if (g_browser_worker && g_browser_worker_loaded_url[0] && g_worker_pid > 0 && g_worker_fd >= 0 && (now - last_shot_t) >= 10 &&
                strcmp(g_current_url, g_browser_worker_loaded_url) == 0) {
                last_shot_t = now;
                char shotbuf[PATH_BUF]; nb_shot_path(shotbuf, sizeof(shotbuf));
                const char *shot = shotbuf;
                char shotcmd[512];
                snprintf(shotcmd, sizeof(shotcmd), "SHOT\n%s", shot);
                if (worker_send(shotcmd, strlen(shotcmd))) {
                    char sresp[1024];
                    if (worker_recv_line_to(sresp, sizeof(sresp), 5000) == 1 && strncmp(sresp, "STATUS ok", 9) == 0) {
                        /* Refresh the sprite copy used by UI (page.state points at sprite). */
                        FILE *pf = fopen(g_page_state_path, "r");
                        if (pf) {
                            char line[4096];
                            while (fgets(line, sizeof(line), pf)) {
                                if (strstr(line, "|browser-render")) {
                                    char sprite[PATH_BUF] = {0};
                                    /* IMG|<sprite>|browser-render */
                                    const char *a = strchr(line, '|');
                                    if (a) {
                                        a++;
                                        const char *b = strchr(a, '|');
                                        if (b) {
                                            size_t n = (size_t)(b - a);
                                            if (n < sizeof(sprite)) { memcpy(sprite, a, n); sprite[n] = 0; }
                                        }
                                    }
                                    if (sprite[0]) {
                                        /* page.state sprite is a DIRECTORY (m<N>/sprite.csv):
                                         * re-convert the fresh shot into it. Copying PNG bytes
                                         * onto the dir path silently failed (EISDIR), leaving the
                                         * first, often not-yet-painted frame frozen forever. */
                                        struct stat sst;
                                        if (stat(sprite, &sst) == 0 && S_ISDIR(sst.st_mode) && g_media_op_path[0]) {
                                            /* sprite is a page.state field: argv, no shell */
                                            char *av[] = { g_media_op_path, (char *)shot, sprite, "256", NULL };
                                            (void)nb_run_argv(av, NULL);
                                        } else {
                                            FILE *in = fopen(shot, "rb");
                                            FILE *out = fopen(sprite, "wb");
                                            if (in && out) {
                                                char buf[8192]; size_t nr;
                                                while ((nr = fread(buf, 1, sizeof(buf), in)) > 0) fwrite(buf, 1, nr, out);
                                            }
                                            if (in) fclose(in);
                                            if (out) fclose(out);
                                        }
                                    }
                                    break;
                                }
                            }
                            fclose(pf);
                        }
                        write_chtpm_projection();
                    }
                }
            }
        }
        video_reap();
        worker_reap_unexpected();
        usleep(300000);
    }
    return 0;
}
