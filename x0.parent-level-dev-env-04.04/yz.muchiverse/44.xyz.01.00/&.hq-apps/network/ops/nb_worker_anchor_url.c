/* nb_worker_anchor_url.c - HTMLHyperlinkElementUtils-style URL properties for
 * <a>/<area> backed by install_location_parts + document-relative resolution.
 * Single-TU include; best-effort (not full WHATWG URL parsing). */

/* WHATWG URL: remove all ASCII tab or newline, and trim leading/trailing C0
 * control or space from input. */
static void nb_url_clean_input(const char *in, size_t inlen, char *out, size_t olen) {
    if (!in || olen == 0) { if (olen) out[0] = 0; return; }
    /* strip all \t \n \r; keep NUL for now */
    char tmp[4096];
    size_t j = 0;
    for (size_t i = 0; i < inlen && j + 1 < sizeof(tmp); i++) {
        unsigned char c = (unsigned char)in[i];
        if (c == '\t' || c == '\n' || c == '\r') continue;
        tmp[j++] = (char)c;
    }
    tmp[j] = 0;
    /* trim leading/trailing C0 control or space (also %00-encoded C0) */
    size_t st = 0, e = j;
    while (st < e) {
        unsigned char c = (unsigned char)tmp[st];
        if (c <= 0x20) { st++; continue; }
        if (c == '%' && st + 2 < e) {
            char h1=tmp[st+1], h2=tmp[st+2];
            int v1=(h1>='0'&&h1<='9')?h1-'0':(h1>='A'&&h1<='F')?h1-'A'+10:(h1>='a'&&h1<='f')?h1-'a'+10:-1;
            int v2=(h2>='0'&&h2<='9')?h2-'0':(h2>='A'&&h2<='F')?h2-'A'+10:(h2>='a'&&h2<='f')?h2-'a'+10:-1;
            if (v1>=0 && v2>=0) { int val=(v1<<4)|v2; if (val > 0 && (val <= 0x20 || val==0x7F)) { st+=3; continue; } }
        }
        break;
    }
    while (e > st) {
        unsigned char c = (unsigned char)tmp[e-1];
        if (c <= 0x20) { e--; continue; }
        if (e >= st+3 && tmp[e-3] == '%') {
            char h1=tmp[e-2], h2=tmp[e-1];
            int v1=(h1>='0'&&h1<='9')?h1-'0':(h1>='A'&&h1<='F')?h1-'A'+10:(h1>='a'&&h1<='f')?h1-'a'+10:-1;
            int v2=(h2>='0'&&h2<='9')?h2-'0':(h2>='A'&&h2<='F')?h2-'A'+10:(h2>='a'&&h2<='f')?h2-'a'+10:-1;
            if (v1>=0 && v2>=0) { int val=(v1<<4)|v2; if (val > 0 && (val <= 0x20 || val==0x7F)) { e-=3; continue; } }
        }
        break;
    }
    /* copy, encoding embedded NUL as %00 */
    size_t n = 0;
    for (size_t i = st; i < e && n + 1 < olen; i++) {
        unsigned char c = (unsigned char)tmp[i];
        if (c == 0x00) {
            if (n + 3 >= olen) break;
            out[n++]='%'; out[n++]='0'; out[n++]='0';
        } else {
            out[n++] = (char)c;
        }
    }
    out[n] = 0;
}

static NbNode *nb_find_base_href_node(void) {
    if (!g_dom_root) return NULL;
    NbNode *stack[512]; int sp = 0;
    stack[sp++] = g_dom_root;
    while (sp > 0) {
        NbNode *n = stack[--sp];
        if (n->tag && !strcmp(n->tag, "base")) {
            const char *h = nb_attr_get(n, "href");
            if (h && h[0]) return n;
        }
        for (NbNode *c = n->first_child; c; c = c->next_sibling) {
            if (sp < 512) stack[sp++] = c;
        }
    }
    return NULL;
}

static int nb_url_is_special_scheme(const char *proto) {
    if (!proto) return 0;
    return !strcmp(proto, "http:") || !strcmp(proto, "https:") || !strcmp(proto, "ws:") ||
           !strcmp(proto, "wss:") || !strcmp(proto, "ftp:") || !strcmp(proto, "file:");
}

static int nb_url_has_special_scheme_prefix(const char *url) {
    if (!url) return 0;
    /* case-insensitive check for known special schemes followed by ':' */
    const char *p = url;
    char tmp[8]; size_t i = 0;
    while (p[i] && p[i] != ':' && i < 7) { char c = p[i]; if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a'); tmp[i] = c; i++; }
    tmp[i] = 0;
    if (p[i] != ':') return 0;
    return !strcmp(tmp, "http") || !strcmp(tmp, "https") || !strcmp(tmp, "ws") || !strcmp(tmp, "wss") || !strcmp(tmp, "ftp") || !strcmp(tmp, "file");
}

static void nb_url_replace_backslashes(char *s) {
    if (!s) return;
    /* do not replace in query or fragment */
    for (; *s && *s != '?' && *s != '#'; s++) if (*s == '\\') *s = '/';
}

static void nb_ascii_lower(char *s) {
    if (!s) return;
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c >= 'A' && c <= 'Z') *s = (char)(c - 'A' + 'a');
    }
}
static int nb_is_hex_digit(char c) {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
}
static int nb_hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return 0;
}
/* Percent-encode URL component.
 * mode: 0=path, 1=query/search, 2=fragment/hash, 3=userinfo. opaque_path: 1 for opaque (no authority) path.
 * Encodes C0 controls, DEL, bytes >= 0x80, space (context-dependent), and
 * component-specific ASCII delimiters per WHATWG URL (best-effort subset).
 * Preserves valid %XX sequences. */
static void nb_percent_encode_min(const char *in, char *out, size_t olen, int mode, int opaque_path, int special_scheme) {
    if (!in || olen == 0) { if (olen) out[0] = 0; return; }
    size_t j = 0;
    for (size_t i = 0; in[i] && j + 1 < olen; i++) {
        unsigned char c = (unsigned char)in[i];
        int encode = 0;
        /* preserve leading delimiter */
        if (i == 0 && ((mode == 1 && c == '?') || (mode == 2 && c == '#'))) {
            out[j++] = (char)c;
            continue;
        }
        /* preserve valid percent-encoded sequences */
        if (c == '%' && nb_is_hex_digit(in[i + 1]) && nb_is_hex_digit(in[i + 2])) {
            if (j + 3 >= olen) break;
            out[j++] = '%'; out[j++] = in[i + 1]; out[j++] = in[i + 2];
            i += 2;
            continue;
        }
        /* C0 controls, DEL, and non-ASCII bytes */
        if (c <= 0x1F || c == 0x7F || c >= 0x80) encode = 1;
        /* space */
        if (c == ' ') {
            if (mode == 0) {
                if (!opaque_path) encode = 1;
                else {
                    /* in opaque path, encode space only when immediately before ? # or end */
                    unsigned char nc = (unsigned char)in[i + 1];
                    if (nc == '?' || nc == '#' || nc == '\0') encode = 1;
                }
            } else encode = 1;
        }
        /* component-specific sets (best-effort WHATWG) */
        if (!encode) {
            if (mode == 2) { /* fragment */
                if (c == '"' || c == '<' || c == '>' || c == '`') encode = 1;
            } else if (mode == 1) { /* query */
                if (c == '"' || c == '#' || c == '<' || c == '>') encode = 1;
                if (special_scheme && c == '\'') encode = 1;
            } else if (mode == 0) { /* path */
                if (!opaque_path) {
                    if (c == '"' || c == '#' || c == '<' || c == '>' || c == '?' || c == '`' || c == '{' || c == '}' || c == '^') encode = 1;
                }
            } else if (mode == 3) { /* userinfo: path set + / : ; = @ [ \ ] ^ | */
                if (c == '"' || c == '#' || c == '<' || c == '>' || c == '?' || c == '`' || c == '{' || c == '}' ||
                    c == '/' || c == ':' || c == ';' || c == '=' || c == '@' ||
                    c == '[' || c == '\\' || c == ']' || c == '^' || c == '|') encode = 1;
            }
        }
        if (encode) {
            /* WHATWG URL: lone surrogates in JS strings are CESU-8 bytes; percent-encode as U+FFFD UTF-8. */
            if (c == 0xED && in[i + 1] && in[i + 2]) {
                unsigned char c2 = (unsigned char)in[i + 1];
                unsigned char c3 = (unsigned char)in[i + 2];
                if (c2 >= 0xA0 && c2 <= 0xBF && c3 >= 0x80 && c3 <= 0xBF) {
                    if (j + 9 >= olen) break;
                    out[j++]='%'; out[j++]='E'; out[j++]='F'; out[j++]='%'; out[j++]='B'; out[j++]='F'; out[j++]='%'; out[j++]='B'; out[j++]='D';
                    i += 2;
                    continue;
                }
            }
            if (j + 3 >= olen) break;
            static const char hex[] = "0123456789ABCDEF";
            out[j++] = '%';
            out[j++] = hex[(c >> 4) & 0xF];
            out[j++] = hex[c & 0xF];
        } else {
            out[j++] = (char)c;
        }
    }
    out[j] = 0;
}



static int nb_is_dot_char_seq(const char *s) {
    if (!s) return 0;
    if (s[0] == '.') return 1;
    if (s[0] == '%' && (s[1] == '2') && (s[2] == 'e' || s[2] == 'E')) return 3;
    return 0;
}
static int nb_match_single_dot_seg(const char *s, int *len) {
    /* "." or "%2e"/"%2E" as a segment */
    int n = nb_is_dot_char_seq(s);
    if (!n) return 0;
    if (n == 3) n = 3; else n = 1;
    if (s[n] == '\0' || s[n] == '/') { *len = n; return 1; }
    return 0;
}
static int nb_match_double_dot_seg(const char *s, int *len) {
    int n1 = nb_is_dot_char_seq(s);
    if (!n1) return 0;
    int n2 = nb_is_dot_char_seq(s + n1);
    if (!n2) return 0;
    int n = n1 + n2;
    if (s[n] == '\0' || s[n] == '/') { *len = n; return 1; }
    return 0;
}

/* Remove dot segments from an absolute path (WHATWG/RFC 3986 merge+remove). */

/* Resolve `ref` against `base`. */
static int nb_is_windows_drive_letter(const char *s) {
    if (!s) return 0;
    unsigned char a = (unsigned char)s[0];
    unsigned char b = (unsigned char)s[1];
    if (!((a >= 'A' && a <= 'Z') || (a >= 'a' && a <= 'z'))) return 0;
    if (b != ':' && b != '|') return 0;
    char c = s[2];
    return c == '\0' || c == '/' || c == '\\' || c == '?' || c == '#';
}

static int nb_starts_with_windows_drive(const char *s) {
    /* /c:/... or /c|/... in path context */
    if (!s || s[0] != '/') return 0;
    return nb_is_windows_drive_letter(s + 1);
}
static void nb_remove_dot_segments(const char *in, char *out, size_t olen) {
    if (!in || olen == 0) { if (olen) out[0] = 0; return; }
    /* Standard remove_dot_segments algorithm (RFC 3986 / WHATWG), recognizing
     * percent-encoded dot segments (%2e/%2E). */
    char input[4096];
    snprintf(input, sizeof(input), "%s", in);
    char output[4096]; output[0] = 0;
    char *ip = input;
    while (*ip) {
        int seglen = 0;
        if (nb_match_double_dot_seg(ip, &seglen)) {
            if (ip[seglen] == '/') ip += seglen + 1; else ip += seglen;
            continue;
        }
        if (nb_match_single_dot_seg(ip, &seglen)) {
            if (ip[seglen] == '/') ip += seglen + 1; else ip += seglen;
            continue;
        }
        if (ip[0] == '/') {
            if (nb_match_single_dot_seg(ip + 1, &seglen)) {
                if (ip[1 + seglen] == '/') { memmove(ip, ip + 1 + seglen, strlen(ip + 1 + seglen) + 1); continue; }
                else { strcpy(ip, "/"); continue; }
            }
            if (nb_match_double_dot_seg(ip + 1, &seglen)) {
                if (ip[1 + seglen] == '/') memmove(ip, ip + 1 + seglen, strlen(ip + 1 + seglen) + 1);
                else strcpy(ip, "/");
                char *ls = strrchr(output, '/');
                if (ls) {
                    /* preserve Windows drive letter root (file: /C:/..) */
                    if (ls == output && nb_is_windows_drive_letter(output + 1) && output[3] == '\0')
                        { /* keep /C: */ }
                    else
                        *ls = 0;
                } else output[0] = 0;
                continue;
            }
        }
        /* move first path segment (including initial / if any) to end of output */
        char *seg = ip;
        if (*seg == '/') seg++;
        while (*seg && *seg != '/') seg++;
        size_t n = (size_t)(seg - ip);
        size_t cur = strlen(output);
        if (cur + n + 1 < sizeof(output)) {
            memcpy(output + cur, ip, n);
            output[cur + n] = 0;
        }
        memmove(ip, ip + n, strlen(ip + n) + 1);
    }
    snprintf(out, olen, "%s", output[0] ? output : "/");
}

static int nb_url_has_authority(const char *url) {
    if (!url) return 0;
    const char *p = url;
    if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z'))) return 0;
    p++;
    while (*p && *p != ':' && *p != '/' && *p != '?' && *p != '#') {
        char c = *p;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.')) return 0;
        p++;
    }
    return p[0] == ':' && p[1] == '/' && p[2] == '/';
}
static const char *nb_url_authority_ptr(const char *url) {
    if (!nb_url_has_authority(url)) return NULL;
    const char *c = strchr(url, ':');
    return c; /* points to ':' of '://' */
}

static void nb_normalize_url_path(char *url, size_t olen) {
    /* normalize path component (between authority end and ?/#) */
    char *sc = nb_url_authority_ptr(url);
    char *path_start = NULL;
    const char *scheme_colon = NULL;
    if (sc) {
        char *hp = sc + 3;
        /* file: Windows drive letter host -> path (file://C:/ -> file:///C:/) */
        {
            size_t slen = (size_t)(sc - url);
            char proto[64];
            if (slen < sizeof(proto)-1) {
                memcpy(proto,url,slen); proto[slen]=':'; proto[slen+1]=0;
                for(size_t i=0;proto[i];i++) if(proto[i]>='A'&&proto[i]<='Z') proto[i]=(char)(proto[i]-'A'+'a');
                if (strcmp(proto,"file:")==0 && nb_is_windows_drive_letter(hp)) {
                    char drive_path[4096];
                    snprintf(drive_path, sizeof(drive_path), "/%s", hp);
                    if (drive_path[2] == '|') drive_path[2] = ':';
                    char rebuilt[4096];
                    snprintf(rebuilt, sizeof(rebuilt), "file://%s", drive_path);
                    snprintf(url, olen, "%s", rebuilt);
                    sc = nb_url_authority_ptr(url);
                    hp = sc ? sc + 3 : hp;
                }
            }
        }
        path_start = strchr(hp, '/');
        scheme_colon = sc;
    } else {
        /* non-authority URL: normalize if path starts with '/' (not cannot-be-a-base-URL) */
        const char *c = strchr(url, ':');
        if (c) {
            const char *rest = c + 1;
            if (rest[0] == '/' && rest[1] != '/') {
                path_start = (char *)rest;
                scheme_colon = c;
            }
        }
    }
    if (!path_start) return;
    char *q = strchr(path_start, '?');
    char *h = strchr(path_start, '#');
    char *path_end = path_start + strlen(path_start);
    if (q && q < path_end) path_end = q;
    if (h && h < path_end) path_end = h;
    /* file: normalize Windows drive letter pipe (| -> :) in path /X|/... */
    if (scheme_colon) {
        size_t slen = (size_t)(scheme_colon - url);
        char proto[64];
        if (slen < sizeof(proto) - 1) {
            memcpy(proto, url, slen); proto[slen] = ':'; proto[slen + 1] = 0;
            for (size_t i = 0; proto[i]; i++) if (proto[i] >= 'A' && proto[i] <= 'Z') proto[i] = (char)(proto[i] - 'A' + 'a');
            if (strcmp(proto, "file:") == 0) {
                if (path_start[0] == '/' && nb_is_windows_drive_letter(path_start + 1)) {
                    if (path_start[2] == '|') path_start[2] = ':';
                }
            }
        }
    }
    char path[4096];
    size_t pl = (size_t)(path_end - path_start);
    if (pl >= sizeof(path)) pl = sizeof(path) - 1;
    memcpy(path, path_start, pl); path[pl] = 0;
    char norm[4096];
    nb_remove_dot_segments(path, norm, sizeof(norm));
    /* Non-special, no-authority URLs: path starting with // would be
     * misparsed as authority. Preserve "/." prefix in stored/serialized form;
     * pathname getter strips it. */
    if (!sc && norm[0] == '/' && norm[1] == '/') {
        int special = 0;
        if (scheme_colon) {
            size_t slen = (size_t)(scheme_colon - url);
            char proto[64];
            if (slen < sizeof(proto) - 1) {
                memcpy(proto, url, slen); proto[slen] = ':'; proto[slen + 1] = 0;
                for (size_t i = 0; proto[i]; i++) if (proto[i] >= 'A' && proto[i] <= 'Z') proto[i] = (char)(proto[i] - 'A' + 'a');
                special = nb_url_is_special_scheme(proto);
            }
        }
        if (!special) {
            char pref[4096];
            snprintf(pref, sizeof(pref), "/.%s", norm);
            snprintf(norm, sizeof(norm), "%s", pref);
        }
    }
    if (strcmp(norm, path) == 0) return;
    char suffix[4096];
    snprintf(suffix, sizeof(suffix), "%s", path_end);
    /* rebuild: prefix + norm + suffix */
    size_t prefix_len = (size_t)(path_start - url);
    char rebuilt[4096];
    snprintf(rebuilt, sizeof(rebuilt), "%.*s%s%s", (int)prefix_len, url, norm, suffix);
    snprintf(url, olen, "%s", rebuilt);
}

static void nb_resolve_against(const char *ref, const char *base, char *out, size_t olen) {
    out[0] = 0;
    if (!ref) return;
    if (!base || !base[0]) base = "about:blank";
    if (ref[0] == '\0') {
        /* cannot-be-a-base: empty relative ref fails */
        const char *bsc = strstr(base, "://");
        if (!bsc) {
            const char *bc = strchr(base, ':');
            if (bc && bc[1] != '/') { snprintf(out, olen, "%s", ref); return; }
        }
        const char *bh = strchr(base, '#');
        size_t bl = bh ? (size_t)(bh - base) : strlen(base);
        if (bl >= olen) bl = olen - 1;
        memcpy(out, base, bl); out[bl] = 0;
        return;
    }
    /* fragment-only: keep base path+query, replace fragment */
    if (ref[0] == '#') {
        const char *bh = strchr(base, '#');
        size_t bl = bh ? (size_t)(bh - base) : strlen(base);
        if (bl >= olen) bl = olen - 1;
        memcpy(out, base, bl);
        out[bl] = 0;
        strncat(out, ref, olen - strlen(out) - 1);
        return;
    }
    /* cannot-be-a-base-URL: non-fragment relative refs fail */
    {
        const char *bsc = strstr(base, "://");
        if (!bsc) {
            const char *bc = strchr(base, ':');
            if (bc) {
                const char *after_bc = bc + 1;
                if (*after_bc != '/') {
                    /* opaque path / cannot-be-a-base */
                    /* allow absolute URL refs */
                    const char *rp_chk = NULL;
                    if (ref[0] && ((ref[0]>='a'&&ref[0]<='z')||(ref[0]>='A'&&ref[0]<='Z'))) {
                        const char *p=ref+1;
                        while(*p && *p!=':' && *p!='/' && *p!='?' && *p!='#'){char c=*p; if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='+'||c=='-'||c=='.')) break; p++;}
                        if(*p==':') rp_chk=p;
                    }
                    if (!rp_chk) {
                        /* relative ref against cannot-be-a-base -> failure */
                        snprintf(out, olen, "%s", ref);
                        return;
                    }
                }
            }
        }
    }
    /* query-only: keep base path, replace query+fragment */
    if (ref[0] == '?') {
        const char *scb = strstr(base, "://");
        const char *hp = scb ? scb + 3 : base;
        const char *path_start = strchr(hp, '/');
        if (!path_start) path_start = base + strlen(base);
        const char *bq = strchr(path_start, '?');
        const char *bf = strchr(path_start, '#');
        const char *end = base + strlen(base);
        if (bq && bq < end) end = bq;
        if (bf && bf < end) end = bf;
        size_t bl = (size_t)(end - base);
        if (bl >= olen) bl = olen - 1;
        memcpy(out, base, bl);
        out[bl] = 0;
        strncat(out, ref, olen - strlen(out) - 1);
        nb_normalize_url_path(out, olen);
        return;
    }
    /* detect valid scheme: ALPHA *( ALPHA / DIGIT / "+" / "-" / "." ) ":" */
    const char *rp = NULL;
    if (ref[0] && ((ref[0] >= 'a' && ref[0] <= 'z') || (ref[0] >= 'A' && ref[0] <= 'Z'))) {
        const char *p = ref + 1;
        while (*p && *p != ':' && *p != '/' && *p != '?' && *p != '#') {
            char c = *p;
            if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                  (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.')) break;
            p++;
        }
        if (*p == ':') rp = p;
    }
    if (rp) {
        const char *scb = strstr(base, "://");
        if (scb) {
            /* same-scheme special URL: "http:foo" relative to http base may be path-relative */
            size_t rsl = (size_t)(rp - ref);
            size_t bsl = (size_t)(scb - base);
            if (rsl == bsl) {
                int same = 1;
                for (size_t i = 0; i < rsl; i++) {
                    unsigned char a = (unsigned char)ref[i], b = (unsigned char)base[i];
                    if (a >= 'A' && a <= 'Z') a = (unsigned char)(a - 'A' + 'a');
                    if (b >= 'A' && b <= 'Z') b = (unsigned char)(b - 'A' + 'a');
                    if (a != b) { same = 0; break; }
                }
                char rproto[64]; char bproto[64];
                size_t rl = rsl < sizeof(rproto)-2 ? rsl : sizeof(rproto)-2;
                size_t bl = bsl < sizeof(bproto)-2 ? bsl : sizeof(bproto)-2;
                memcpy(rproto, ref, rl); rproto[rl] = ':'; rproto[rl+1] = 0;
                memcpy(bproto, base, bl); bproto[bl] = ':'; bproto[bl+1] = 0;
                for (size_t i = 0; rproto[i]; i++) if (rproto[i] >= 'A' && rproto[i] <= 'Z') rproto[i] = (char)(rproto[i]-'A'+'a');
                for (size_t i = 0; bproto[i]; i++) if (bproto[i] >= 'A' && bproto[i] <= 'Z') bproto[i] = (char)(bproto[i]-'A'+'a');
                if (same && nb_url_is_special_scheme(rproto) && nb_url_is_special_scheme(bproto)) {
                    const char *after = rp + 1;
                    if (strncmp(after, "//", 2) != 0) {
                        if (*after == '\0') {
                            /* scheme: with same-scheme special base -> base without fragment */
                            const char *bh = strchr(base, '#');
                            size_t bl = bh ? (size_t)(bh - base) : strlen(base);
                            if (bl >= olen) bl = olen - 1;
                            memcpy(out, base, bl); out[bl] = 0;
                            return;
                        }
                        if (*after == '?') {
                            /* scheme:?query -> base path, replace query, drop fragment */
                            const char *hp = scb + 3;
                            const char *path_start = strchr(hp, '/');
                            if (!path_start) path_start = base + strlen(base);
                            const char *bq = strchr(path_start, '?');
                            const char *bf = strchr(path_start, '#');
                            const char *end = base + strlen(base);
                            if (bq && bq < end) end = bq;
                            if (bf && bf < end) end = bf;
                            size_t bl = (size_t)(end - base);
                            if (bl >= olen) bl = olen - 1;
                            memcpy(out, base, bl); out[bl] = 0;
                            strncat(out, after, olen - strlen(out) - 1);
                            return;
                        }
                        if (*after == '#') {
                            /* scheme:#frag -> base path+query, replace fragment */
                            const char *bh = strchr(base, '#');
                            size_t bl = bh ? (size_t)(bh - base) : strlen(base);
                            if (bl >= olen) bl = olen - 1;
                            memcpy(out, base, bl); out[bl] = 0;
                            strncat(out, after, olen - strlen(out) - 1);
                            return;
                        }
                        /* file: Windows drive letter as absolute path (keep base host) */
                        if (strcmp(rproto, "file:") == 0 && nb_is_windows_drive_letter(after)) {
                            const char *hp = scb + 3;
                            const char *hostslash = strchr(hp, '/');
                            if (hostslash)
                                snprintf(out, olen, "%.*s/%s", (int)(hostslash - base), base, after);
                            else
                                snprintf(out, olen, "%s/%s", base, after);
                            nb_normalize_url_path(out, olen);
                            return;
                        }
                        if (*after == '/') {
                            /* absolute-path: scheme:/path -> scheme://host/path */
                            const char *hp = scb + 3;
                            const char *hostslash = strchr(hp, '/');
                            if (hostslash) {
                                if (strcmp(rproto,"file:")==0 && nb_is_windows_drive_letter(hostslash+1) && !nb_starts_with_windows_drive(after))
                                    snprintf(out, olen, "%.*s/%.2s%s", (int)(hostslash - base), base, hostslash+1, after);
                                else
                                    snprintf(out, olen, "%.*s%s", (int)(hostslash - base), base, after);
                            } else
                                snprintf(out, olen, "%s%s", base, after);
                            nb_normalize_url_path(out, olen);
                            return;
                        }
                        /* path-relative: scheme:path -> merge with base directory */
                        const char *rel = after;
                        const char *sc = scb;
                        const char *hp = sc ? sc + 3 : NULL;
                        const char *hostslash = hp ? strchr(hp, '/') : NULL;
                        if (sc && hp) {
                            const char *path_start = hostslash ? hostslash : (base + strlen(base));
                            const char *base_q = strchr(path_start, '?');
                            const char *base_h = strchr(path_start, '#');
                            const char *path_end = base + strlen(base);
                            if (base_q && base_q < path_end) path_end = base_q;
                            if (base_h && base_h < path_end) path_end = base_h;
                            const char *dlast = NULL;
                            for (const char *p = path_start; p < path_end; p++) if (*p == '/') dlast = p;
                            if (dlast)
                                snprintf(out, olen, "%.*s%s", (int)(dlast - base + 1), base, rel);
                            else if (hostslash)
                                snprintf(out, olen, "%.*s%s", (int)(hostslash - base + 1), base, rel);
                            else
                                snprintf(out, olen, "%s/%s", base, rel);
                        } else {
                            snprintf(out, olen, "%s", ref);
                        }
                        nb_normalize_url_path(out, olen);
                        return;
                    }
                }
            }
        }
        /* special-scheme absolute URL without //: normalize to authority form */
        if (rp) {
            char rproto[64];
            size_t rsl = (size_t)(rp - ref);
            size_t rl = rsl < sizeof(rproto)-2 ? rsl : sizeof(rproto)-2;
            memcpy(rproto, ref, rl); rproto[rl] = ':'; rproto[rl+1] = 0;
            for (size_t i = 0; rproto[i]; i++) if (rproto[i] >= 'A' && rproto[i] <= 'Z') rproto[i] = (char)(rproto[i]-'A'+'a');
            if (nb_url_is_special_scheme(rproto)) {
                const char *after = rp + 1;
                if (strncmp(after, "//", 2) != 0) {
                    /* file: special cases for Windows drive letters */
                    if (strcmp(rproto, "file:") == 0) {
                        if (nb_is_windows_drive_letter(after)) {
                            /* file:c:/foo -> file:///c:/foo */
                            snprintf(out, olen, "%.*s///%s", (int)(rp - ref + 1), ref, after);
                            nb_normalize_url_path(out, olen);
                            return;
                        }
                        if (nb_starts_with_windows_drive(after)) {
                            /* file:/c:/foo -> file:///c:/foo */
                            snprintf(out, olen, "%.*s//%s", (int)(rp - ref + 1), ref, after);
                            nb_normalize_url_path(out, olen);
                            return;
                        }
                        if (*after == '/') {
                            /* file:/path -> file:///path */
                            snprintf(out, olen, "%.*s//%s", (int)(rp - ref + 1), ref, after);
                            nb_normalize_url_path(out, olen);
                            return;
                        }
                        /* file:path relative-like absolute? treat as file:///path (best-effort) */
                        snprintf(out, olen, "%.*s///%s", (int)(rp - ref + 1), ref, after);
                        nb_normalize_url_path(out, olen);
                        return;
                    }
                    /* scheme:example.com or scheme:/example.com -> scheme://example.com */
                    if (*after == '/')
                        snprintf(out, olen, "%.*s//%s", (int)(rp - ref + 1), ref, after + 1);
                    else
                        snprintf(out, olen, "%.*s//%s", (int)(rp - ref + 1), ref, after);
                    nb_normalize_url_path(out, olen);
                    return;
                }
            }
        }
        snprintf(out, olen, "%s", ref);
        nb_normalize_url_path(out, olen);
        return;
    }
    const char *sc = strstr(base, "://");
    if (strncmp(ref, "//", 2) == 0) {
        if (sc) {
            char bproto[64]; size_t bl=(size_t)(sc-base); if(bl>=sizeof(bproto)-1) bl=sizeof(bproto)-2;
            memcpy(bproto,base,bl); bproto[bl]=':'; bproto[bl+1]=0;
            for(size_t i=0;bproto[i];i++) if(bproto[i]>='A'&&bproto[i]<='Z') bproto[i]=(char)(bproto[i]-'A'+'a');
            const char *rp2 = ref + 2;
            if (nb_url_is_special_scheme(bproto) && strcmp(bproto, "file:") != 0) {
                while (*rp2 == '/' || *rp2 == '\\') rp2++;
            }
            snprintf(out, olen, "%.*s//%s", (int)(sc - base + 1), base, rp2);
        } else snprintf(out, olen, "%s", ref);
        nb_normalize_url_path(out, olen);
        return;
    }
    const char *hp = sc ? sc + 3 : NULL;
    const char *hostslash = hp ? strchr(hp, '/') : NULL;
    if (ref[0] == '/') {
        if (sc && hostslash) {
            /* file: if base path has Windows drive, preserve it unless ref is also drive */
            char bproto[64]; size_t bl=(size_t)(sc-base); if(bl>=sizeof(bproto)-1) bl=sizeof(bproto)-2;
            memcpy(bproto,base,bl); bproto[bl]=':'; bproto[bl+1]=0;
            for(size_t i=0;bproto[i];i++) if(bproto[i]>='A'&&bproto[i]<='Z') bproto[i]=(char)(bproto[i]-'A'+'a');
            if (strcmp(bproto,"file:")==0 && nb_is_windows_drive_letter(hostslash+1) && !nb_starts_with_windows_drive(ref)) {
                snprintf(out, olen, "%.*s/%.2s%s", (int)(hostslash - base), base, hostslash+1, ref);
            } else {
                snprintf(out, olen, "%.*s%s", (int)(hostslash - base), base, ref);
            }
        }
        else if (sc) snprintf(out, olen, "%s%s", base, ref);
        else {
            const char *bc = strchr(base, ':');
            if (bc && bc > base) {
                /* non-special scheme:path base, absolute-path ref */
                snprintf(out, olen, "%.*s%s", (int)(bc - base + 1), base, ref);
            } else snprintf(out, olen, "%s", ref);
        }
        nb_normalize_url_path(out, olen);
        return;
    }
    /* relative path: against base's directory (path up to last '/' before ?/#) */
    /* file: Windows drive letter as relative path -> treat as absolute drive */
    {
        char bproto[64]; bproto[0]=0;
        if (sc) { size_t bl=(size_t)(sc-base); if(bl<sizeof(bproto)-1){memcpy(bproto,base,bl);bproto[bl]=0;} }
        for(size_t i=0;bproto[i];i++) if(bproto[i]>='A'&&bproto[i]<='Z') bproto[i]=(char)(bproto[i]-'A'+'a');
        if (strcmp(bproto,"file")==0 && nb_is_windows_drive_letter(ref)) {
            const char *bp = sc ? sc+3 : base;
            const char *bslash = strchr(bp,'/');
            if (bslash) snprintf(out, olen, "%.*s/%s", (int)(bslash-base), base, ref);
            else snprintf(out, olen, "%s/%s", base, ref);
            nb_normalize_url_path(out, olen);
            return;
        }
    }
    if (sc && hp) {
        const char *path_start = hostslash ? hostslash : (base + strlen(base));
        const char *base_q = strchr(path_start, '?');
        const char *base_h = strchr(path_start, '#');
        const char *path_end = base + strlen(base);
        if (base_q && base_q < path_end) path_end = base_q;
        if (base_h && base_h < path_end) path_end = base_h;
        const char *dlast = NULL;
        for (const char *p = path_start; p < path_end; p++) if (*p == '/') dlast = p;
        if (dlast)
            snprintf(out, olen, "%.*s%s", (int)(dlast - base + 1), base, ref);
        else if (hostslash)
            snprintf(out, olen, "%.*s%s", (int)(hostslash - base + 1), base, ref);
        else
            snprintf(out, olen, "%s/%s", base, ref);
    } else {
        const char *lst = strrchr(base, '/');
        if (lst) snprintf(out, olen, "%.*s%s", (int)(lst - base + 1), base, ref);
        else snprintf(out, olen, "%s", ref);
    }
    nb_normalize_url_path(out, olen);
}

static void nb_document_base_url(char *out, size_t olen) {
    out[0] = 0;
    NbNode *b = nb_find_base_href_node();
    if (b) {
        const char *bh = nb_attr_get(b, "href");
        if (bh && bh[0]) {
            char cleaned[4096];
            nb_url_clean_input(bh, strlen(bh), cleaned, sizeof(cleaned));
            const char *docbase = g_href[0] ? g_href : "about:blank";
            if (nb_url_has_special_scheme_prefix(cleaned) || nb_url_has_special_scheme_prefix(docbase))
                nb_url_replace_backslashes(cleaned);
            nb_resolve_against(cleaned, docbase, out, olen);
            if (out[0]) return;
        }
    }
    snprintf(out, olen, "%s", g_href[0] ? g_href : "about:blank");
}

static void nb_resolve_href(const char *href, size_t href_len, char *out, size_t olen) {
    char cleaned[4096];
    nb_url_clean_input(href ? href : "", href_len, cleaned, sizeof(cleaned));
    char base[4096];
    nb_document_base_url(base, sizeof(base));
    if (nb_url_has_special_scheme_prefix(cleaned) || nb_url_has_special_scheme_prefix(base)) {
        nb_url_replace_backslashes(cleaned);
    }
    nb_resolve_against(cleaned, base, out, olen);
}

static void nb_node_set_attr_raw(NbNode *n, const char *name, const char *val) {
    if (!n || !name) return;
    if (!val) val = "";
    size_t vlen = strlen(val);
    if (!strcasecmp(name, "id")) { free(n->id); n->id = strdup(val); }
    else if (!strcasecmp(name, "class")) { free(n->cls); n->cls = strdup(val); }
    size_t alen = 0;
    char *na = attrs_set(n, name, val, vlen, &alen);
    free(n->attrs);
    n->attrs = na;
    n->attrs_len = alen;
}

static void nb_url_userinfo(const char *url, char *user, size_t ulen, char *pass, size_t plen) {
    user[0] = 0; pass[0] = 0;
    if (!url) return;
    const char *sc = nb_url_authority_ptr(url);
    if (!sc) return;
    const char *auth = sc + 3;
    const char *slash = auth;
    while (*slash && *slash != '/' && *slash != '?' && *slash != '#') slash++;
    const char *at = NULL;
    for (const char *p = auth; p < slash; p++) if (*p == '@') at = p;
    if (!at) return;
    const char *colon = NULL;
    for (const char *p = auth; p < at; p++) if (*p == ':') { colon = p; break; }
    if (colon) {
        size_t un = (size_t)(colon - auth); if (un >= ulen) un = ulen - 1;
        memcpy(user, auth, un); user[un] = 0;
        size_t pn = (size_t)(at - colon - 1); if (pn >= plen) pn = plen - 1;
        memcpy(pass, colon + 1, pn); pass[pn] = 0;
    } else {
        size_t un = (size_t)(at - auth); if (un >= ulen) un = ulen - 1;
        memcpy(user, auth, un); user[un] = 0;
    }
}

static int nb_url_default_port(const char *proto) {
    if (!proto) return -1;
    if (!strcmp(proto, "http:") || !strcmp(proto, "ws:")) return 80;
    if (!strcmp(proto, "https:") || !strcmp(proto, "wss:")) return 443;
    if (!strcmp(proto, "ftp:")) return 21;
    return -1;
}

static void nb_url_normalize_port(const char *proto, char *host, size_t hlen, char *hostname, size_t hnlen, char *port, size_t plen) {
    (void)hlen; (void)hnlen;
    if (!port || !port[0]) return;
    char *end = NULL;
    long pv = strtol(port, &end, 10);
    if (!end || *end != '\0') return;
    /* canonicalize numeric port (strip leading zeros) */
    if (pv >= 0 && pv <= 65535) {
        snprintf(port, plen, "%ld", pv);
    }
    int dp = nb_url_default_port(proto);
    if (dp >= 0 && (int)pv == dp) {
        port[0] = 0;
        if (hostname && hostname[0] && host) snprintf(host, hlen, "%s", hostname);
    }
}

static int nb_url_has_scheme(const char *url) {
    if (!url) return 0;
    const char *p = url;
    if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z'))) return 0;
    p++;
    while (*p && *p != ':' && *p != '/' && *p != '?' && *p != '#') {
        char c = *p;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.')) return 0;
        p++;
    }
    return *p == ':';
}

/* Best-effort parse for scheme:path URLs without authority (mailto:, data:, javascript:, etc.). */
static void nb_parse_opaque_url(const char *url, char *proto, size_t plen,
                                char *path, size_t pathlen,
                                char *search, size_t slen,
                                char *hash, size_t hlen) {
    proto[0]=path[0]=search[0]=hash[0]=0;
    if (!url) return;
    const char *col = strchr(url, ':');
    if (!col) return;
    size_t pn = (size_t)(col - url + 1);
    if (pn >= plen) pn = plen - 1;
    memcpy(proto, url, pn); proto[pn] = 0;
    for (size_t i = 0; i < pn; i++) if (proto[i] >= 'A' && proto[i] <= 'Z') proto[i] = (char)(proto[i] - 'A' + 'a');
    const char *rest = col + 1;
    const char *h = strchr(rest, '#');
    const char *q = strchr(rest, '?');
    if (q && h && h < q) q = NULL; /* '?' inside fragment is not a query delimiter */
    const char *pe = rest + strlen(rest);
    if (q && q < pe) pe = q;
    if (h && h < pe) pe = h;
    size_t rn = (size_t)(pe - rest);
    if (rn >= pathlen) rn = pathlen - 1;
    memcpy(path, rest, rn); path[rn] = 0;
    if (q) {
        const char *se = h ? h : q + strlen(q);
        size_t sn = (size_t)(se - q);
        if (sn >= slen) sn = slen - 1;
        memcpy(search, q, sn); search[sn] = 0;
    }
    if (h) {
        snprintf(hash, hlen, "%s", h);
    }
}

static void nb_serialize_url_href(JSContext *ctx, const char *url, char *out, size_t olen) {
    out[0] = 0;
    if (!url || !url[0]) return;
    char urlbuf[4096];
    snprintf(urlbuf, sizeof(urlbuf), "%s", url);
    if (nb_url_has_special_scheme_prefix(urlbuf)) nb_url_replace_backslashes(urlbuf);
    url = urlbuf;
    if (!nb_url_authority_ptr(url)) {
        /* scheme:path (opaque/non-authority) */
        if (nb_url_has_scheme(url)) {
            char proto[64], path[2048], search[2048], hash[2048];
            nb_parse_opaque_url(url, proto, sizeof(proto), path, sizeof(path), search, sizeof(search), hash, sizeof(hash));
            if (proto[0]) {
                char path_enc[4096], search_enc[4096], hash_enc[4096];
                /* WHATWG URL serializer: prevent // being misparsed as authority */
                char path_ser[4096];
                if (path[0]=='/' && path[1]=='/' && !nb_url_is_special_scheme(proto)) {
                    snprintf(path_ser,sizeof(path_ser),"/.%s",path);
                } else snprintf(path_ser,sizeof(path_ser),"%s",path);
                nb_percent_encode_min(path_ser, path_enc, sizeof(path_enc), 0, 1, 0);
                nb_percent_encode_min(search, search_enc, sizeof(search_enc), 1, 1, 0);
                nb_percent_encode_min(hash, hash_enc, sizeof(hash_enc), 2, 1, 0);
                snprintf(out, olen, "%s%s%s%s", proto, path_enc, search_enc, hash_enc);
                return;
            }
        }
        snprintf(out, olen, "%s", url);
        return;
    }
    JSValue tmp = JS_NewObject(ctx);
    install_location_parts(ctx, tmp, url);
    char *proto = NULL, *host = NULL, *hostname = NULL, *port = NULL, *path = NULL, *search = NULL, *hash = NULL;
    JSValue v;
    v = JS_GetPropertyStr(ctx, tmp, "protocol"); proto = JS_ToCString(ctx, v); JS_FreeValue(ctx, v);
    v = JS_GetPropertyStr(ctx, tmp, "host"); host = JS_ToCString(ctx, v); JS_FreeValue(ctx, v);
    v = JS_GetPropertyStr(ctx, tmp, "hostname"); hostname = JS_ToCString(ctx, v); JS_FreeValue(ctx, v);
    v = JS_GetPropertyStr(ctx, tmp, "port"); port = JS_ToCString(ctx, v); JS_FreeValue(ctx, v);
    v = JS_GetPropertyStr(ctx, tmp, "pathname"); path = JS_ToCString(ctx, v); JS_FreeValue(ctx, v);
    v = JS_GetPropertyStr(ctx, tmp, "search"); search = JS_ToCString(ctx, v); JS_FreeValue(ctx, v);
    v = JS_GetPropertyStr(ctx, tmp, "hash"); hash = JS_ToCString(ctx, v); JS_FreeValue(ctx, v);
    JS_FreeValue(ctx, tmp);
    if (!proto || !host || !hostname || !port) {
        JS_FreeCString(ctx, proto); JS_FreeCString(ctx, host); JS_FreeCString(ctx, hostname);
        JS_FreeCString(ctx, port); JS_FreeCString(ctx, path); JS_FreeCString(ctx, search); JS_FreeCString(ctx, hash);
        snprintf(out, olen, "%s", url);
        return;
    }
    char proto_buf[64];
    snprintf(proto_buf, sizeof(proto_buf), "%s", proto);
    nb_ascii_lower(proto_buf);
    char host_buf[1024], hostname_buf[1024], port_buf[64];
    snprintf(host_buf, sizeof(host_buf), "%s", host);
    snprintf(hostname_buf, sizeof(hostname_buf), "%s", hostname);
    snprintf(port_buf, sizeof(port_buf), "%s", port);
    nb_url_normalize_port(proto_buf, host_buf, sizeof(host_buf), hostname_buf, sizeof(hostname_buf), port_buf, sizeof(port_buf));
    if (nb_url_is_special_scheme(proto_buf)) {
        nb_ascii_lower(hostname_buf);
        if (hostname_buf[0] && hostname_buf[0] != '[') nb_host_strip_soft_hyphens(hostname_buf);
        if (hostname_buf[0] && hostname_buf[0] != '[') {
            char ascii[1024];
            if (nb_host_to_ascii(hostname_buf, ascii, sizeof(ascii)))
                snprintf(hostname_buf, sizeof(hostname_buf), "%s", ascii);
            if (strcmp(proto_buf, "file:") == 0) {
                char hl[1024]; snprintf(hl,sizeof(hl),"%s",hostname_buf);
                for(char *pp=hl;*pp;pp++) if(*pp>='A'&&*pp<='Z') *pp=(char)(*pp-'A'+'a');
                if (strcmp(hl,"localhost")==0) hostname_buf[0]=0;
            }
        }
        /* normalize IPv4 host for special schemes */
        if (hostname_buf[0] && hostname_buf[0] != '[') {
            char ipv4[64];
            int ipv4r = nb_ipv4_parse_host(hostname_buf, ipv4, sizeof(ipv4));
            if (ipv4r == 1) snprintf(hostname_buf, sizeof(hostname_buf), "%s", ipv4);
        } else if (hostname_buf[0] == '[') {
            char ip6[128];
            if (nb_ipv6_canonicalize_host(hostname_buf, ip6, sizeof(ip6)))
                snprintf(hostname_buf, sizeof(hostname_buf), "%s", ip6);
        }
    } else if (hostname_buf[0] && hostname_buf[0] != '[') {
        char enc[1024];
        nb_opaque_host_encode(hostname_buf, enc, sizeof(enc));
        snprintf(hostname_buf, sizeof(hostname_buf), "%s", enc);
    } else if (hostname_buf[0] == '[') {
        char ip6[128];
        if (nb_ipv6_canonicalize_host(hostname_buf, ip6, sizeof(ip6)))
            snprintf(hostname_buf, sizeof(hostname_buf), "%s", ip6);
    }
    /* rebuild host_buf from (possibly lowercased/normalized) hostname and port */
    if (port_buf[0]) snprintf(host_buf, sizeof(host_buf), "%s:%s", hostname_buf, port_buf);
    else snprintf(host_buf, sizeof(host_buf), "%s", hostname_buf);
    /* ensure pathname for special schemes with authority */
    const char *use_path = path ? path : "";
    if (nb_url_is_special_scheme(proto_buf) && host_buf[0] && use_path[0] == '\0') use_path = "/";
    char path_enc[4096], search_enc[4096], hash_enc[4096];
    nb_percent_encode_min(use_path, path_enc, sizeof(path_enc), 0, 0, nb_url_is_special_scheme(proto_buf));
    nb_percent_encode_min(search ? search : "", search_enc, sizeof(search_enc), 1, 0, nb_url_is_special_scheme(proto_buf));
    nb_percent_encode_min(hash ? hash : "", hash_enc, sizeof(hash_enc), 2, 0, nb_url_is_special_scheme(proto_buf));
    char user[512], pass[512];
    nb_url_userinfo(url, user, sizeof(user), pass, sizeof(pass));
    char user_enc[2048], pass_enc[2048];
    nb_percent_encode_min(user, user_enc, sizeof(user_enc), 3, 0, nb_url_is_special_scheme(proto_buf));
    nb_percent_encode_min(pass, pass_enc, sizeof(pass_enc), 3, 0, nb_url_is_special_scheme(proto_buf));
    char userinfo[4200]; userinfo[0] = 0;
    if (user_enc[0] || pass[0]) {
        if (pass[0]) snprintf(userinfo, sizeof(userinfo), "%s:%s@", user_enc, pass_enc);
        else snprintf(userinfo, sizeof(userinfo), "%s@", user_enc);
    }
    snprintf(out, olen, "%s//%s%s%s%s%s", proto_buf, userinfo, host_buf, path_enc, search_enc, hash_enc);
    JS_FreeCString(ctx, proto); JS_FreeCString(ctx, host); JS_FreeCString(ctx, hostname);
    JS_FreeCString(ctx, port); JS_FreeCString(ctx, path); JS_FreeCString(ctx, search); JS_FreeCString(ctx, hash);
}

static int nb_url_parse_valid(const char *url) {
    if (!url || !url[0]) return 0;
    const char *sc = nb_url_authority_ptr(url);
    if (sc) {
        /* authority URL: validate host/port (narrow checks to avoid regressions) */
        const char *auth = sc + 3;
        const char *ae = auth;
        while (*ae && *ae != '/' && *ae != '?' && *ae != '#') ae++;
        const char *at = NULL;
        for (const char *p = auth; p < ae; p++) if (*p == '@') at = p;
        const char *hp = at ? at + 1 : auth;
        const char *rb = NULL;
        for (const char *p = hp; p < ae; p++) if (*p == ']') rb = p;
        const char *colon = NULL;
        for (const char *p = hp; p < ae; p++) if (*p == ':') { if (!rb || p > rb) colon = p; }
        const char *host_end = colon ? colon : ae;
        /* empty host with port or userinfo is invalid; special schemes (except file) require non-empty host */
        if (host_end == hp) {
            if (colon || at) return 0;
            size_t slen = (size_t)(sc - url);
            char proto[64];
            if (slen < sizeof(proto) - 1) {
                memcpy(proto, url, slen); proto[slen] = ':'; proto[slen + 1] = 0;
                for (size_t i = 0; proto[i]; i++) if (proto[i] >= 'A' && proto[i] <= 'Z') proto[i] = (char)(proto[i] - 'A' + 'a');
                if (nb_url_is_special_scheme(proto) && strcmp(proto, "file:") != 0) return 0;
            }
        }
        /* file: Windows drive letter in authority (//C|/ or //C:/) */
        {
            size_t slen = (size_t)(sc - url);
            char proto_chk[64]; proto_chk[0]=0;
            if (slen < sizeof(proto_chk)-1) { memcpy(proto_chk,url,slen); proto_chk[slen]=':'; proto_chk[slen+1]=0;
                for(size_t i=0;proto_chk[i];i++) if(proto_chk[i]>='A'&&proto_chk[i]<='Z') proto_chk[i]=(char)(proto_chk[i]-'A'+'a'); }
            if (strcmp(proto_chk,"file:")==0 && host_end == hp+2 && colon==NULL &&
                ((hp[0]>='A'&&hp[0]<='Z')||(hp[0]>='a'&&hp[0]<='z')) && (hp[1]=='|'||hp[1]==':')) {
                /* treat as drive, not host - valid */
                goto nb_url_parse_valid_host_ok;
            }
        }
        /* bracketed host must look like IPv6 (narrow validation) */
        if (host_end > hp && *hp == '[') {
            const char *rb2 = NULL;
            for (const char *p = hp; p < host_end; p++) if (*p == ']') { rb2 = p; break; }
            if (!rb2 || rb2 != host_end - 1) return 0;
            if (rb2 == hp + 1) return 0; /* [] */
            int dc = 0, has_dot = 0, colon_count = 0;
            for (const char *p = hp + 1; p < rb2; p++) {
                unsigned char c = (unsigned char)*p;
                if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f') ||
                      c == ':' || c == '.')) return 0;
                if (c == '.') has_dot = 1;
                if (c == ':') { colon_count++; if (p + 1 < rb2 && p[1] == ':') dc++; }
            }
            if (dc > 1) return 0;
            if (!has_dot) {
                if (dc == 0 && colon_count != 7) return 0;
                if (dc == 1 && colon_count > 8) return 0;
            }
            {
                const char *c0 = hp + 1;
                const char *cl = rb2 - 1;
                if (*c0 == ':' && !(c0 + 1 < rb2 && c0[1] == ':')) return 0;
                if (*cl == ':' && !(cl - 1 >= hp + 1 && cl[-1] == ':')) return 0;
            }
            if (has_dot) {
                /* IPv4-in-IPv6 tail must be exactly 4 decimal octets */
                const char *tail = hp + 1;
                for (const char *p = hp + 1; p < rb2; p++) if (*p == ':') tail = p + 1;
                int parts = 0;
                const char *tp = tail;
                while (tp < rb2) {
                    if (parts >= 4) return 0;
                    const char *ds = tp;
                    int val = 0, digits = 0;
                    while (tp < rb2 && *tp != '.') {
                        if (*tp < '0' || *tp > '9') return 0;
                        val = val * 10 + (*tp - '0');
                        if (val > 255) return 0;
                        digits++; tp++;
                    }
                    if (digits == 0) return 0;
                    if (digits > 1 && *ds == '0') return 0;
                    parts++;
                    if (parts < 4) {
                        if (tp < rb2 && *tp == '.') tp++;
                        else return 0;
                    } else {
                        if (tp < rb2) return 0; /* trailing dot or extra */
                    }
                }
                if (parts != 4) return 0;
            }
        } else {
            /* special-scheme non-bracketed host: IPv4-number parse/validation */
            size_t slen = (size_t)(sc - url);
            char proto[64];
            int special = 0;
            if (slen < sizeof(proto) - 1) {
                memcpy(proto, url, slen); proto[slen] = ':'; proto[slen + 1] = 0;
                for (size_t i = 0; proto[i]; i++) if (proto[i] >= 'A' && proto[i] <= 'Z') proto[i] = (char)(proto[i] - 'A' + 'a');
                special = nb_url_is_special_scheme(proto);
            }
            if (host_end > hp) {
                /* forbidden ASCII in host: space for any scheme; <>^| for non-special and special */
                for (const char *p = hp; p < host_end; p++) {
                    unsigned char c = (unsigned char)*p;
                    if (c == 0x20) return 0;
                    if (c <= 0x1F || c == 0x7F) { if (special) return 0; }
                    else if (c >= 0x80) {
                        if (special && c == 0xC2 && (p + 1) < host_end && (unsigned char)p[1] == 0xAD) { p++; continue; }
                        if (special) continue; /* validated by IDNA below */
                    }
                    else if (c == '<' || c == '>' || c == '|' || c == '\\' || c == '^' ||
                        c == ':' || c == '[' || c == ']') return 0;
                    if (c == '%') {
                        if ((p + 2) < host_end &&
                            nb_is_hex_digit(p[1]) && nb_is_hex_digit(p[2])) {
                            unsigned char decoded = (unsigned char)((nb_hex_val(p[1]) << 4) | nb_hex_val(p[2]));
                            if (special && decoded == 0xC2 && (p + 5) < host_end && p[3] == '%' &&
                                (p[4]=='A'||p[4]=='a') && (p[5]=='D'||p[5]=='d')) { p += 5; continue; }
                            if (decoded <= 0x20 || decoded == 0x7F) return 0;
                            /* allow percent-encoded UTF-8 bytes; IDNA validates.
                             * For special hosts, decoded forbidden host code points are invalid. */
                            if (special && (decoded == '%' || decoded == '<' || decoded == '>' ||
                                decoded == '|' || decoded == '\\' || decoded == '^' ||
                                decoded == '/' || decoded == ':' || decoded == '?' || decoded == '#' ||
                                decoded == '@' || decoded == '[' || decoded == ']'))
                                return 0;
                        } else {
                            if (special) return 0; /* invalid percent-encoding in special host */
                        }
                    }
                }
                if (special) {
                    char host_tmp[512];
                    size_t hlen = (size_t)(host_end - hp);
                    if (hlen < sizeof(host_tmp)) {
                        memcpy(host_tmp, hp, hlen); host_tmp[hlen] = 0;
                        char host_before[512]; snprintf(host_before, sizeof(host_before), "%s", host_tmp);
                        int stripped = nb_host_strip_soft_hyphens(host_tmp);
                        if (stripped && host_tmp[0] == '\0' && host_before[0] != '\0') return 0;
                        char ascii[1024];
                        if (!nb_host_to_ascii(host_tmp, ascii, sizeof(ascii))) return 0;
                        {
                            char hl[1024]; snprintf(hl,sizeof(hl),"%s",ascii);
                            for(char *pp=hl;*pp;pp++) if(*pp>='A'&&*pp<='Z') *pp=(char)(*pp-'A'+'a');
                            /* file localhost handled by serializer/install; accept empty? */
                            (void)hl;
                        }
                        if (ascii[0]) {
                            char ipv4[64];
                            int r = nb_ipv4_parse_host(ascii, ipv4, sizeof(ipv4));
                            if (r < 0) return 0;
                        }
                    }
                }
            }
        }
    nb_url_parse_valid_host_ok:
        if (colon) {
            /* file URLs cannot have a port */
            size_t slen = (size_t)(sc - url);
            char proto[64];
            if (slen < sizeof(proto) - 1) {
                memcpy(proto, url, slen); proto[slen] = ':'; proto[slen + 1] = 0;
                for (size_t i = 0; proto[i]; i++) if (proto[i] >= 'A' && proto[i] <= 'Z') proto[i] = (char)(proto[i] - 'A' + 'a');
                if (strcmp(proto, "file:") == 0) return 0;
            }
            const char *port = colon + 1;
            if (*port != '\0') {
                for (const char *p = port; p < ae; p++) {
                    if (*p < '0' || *p > '9') return 0;
                }
                /* parse value; handle overflow/large values as invalid */
                unsigned long pv = 0;
                for (const char *p = port; p < ae; p++) {
                    pv = pv * 10 + (unsigned long)(*p - '0');
                    if (pv > 65535UL) return 0;
                }
            }
        }
        return 1;
    }
    /* scheme:path (opaque or non-authority) - accept if has valid scheme */
    return nb_url_has_scheme(url);
}

static JSValue nb_anchor_href_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_NewString(ctx, "");
    if (!nb_attr_has(n, "href")) return JS_NewString(ctx, "");
    size_t h0len = 0;
    const char *h0 = nb_attr_get_len(n, "href", &h0len);
    char href_attr[4096];
    size_t hcopy = h0len < sizeof(href_attr)-1 ? h0len : sizeof(href_attr)-1;
    if (h0 && hcopy) memcpy(href_attr, h0, hcopy);
    href_attr[h0 ? hcopy : 0] = '\0';
    /* if attribute value is empty, resolve to base URL without fragment */
    if (hcopy == 0) {
        char base[4096];
        nb_document_base_url(base, sizeof(base));
        /* cannot-be-a-base: empty relative ref fails */
        const char *bsc = strstr(base, "://");
        if (!bsc) { const char *bc=strchr(base,':'); if(bc && bc[1]!='/') return JS_NewString(ctx, ""); }
        char bf[4096]; snprintf(bf, sizeof(bf), "%s", base);
        char *h = strchr(bf, '#'); if (h) *h = 0;
        char serialized[4096];
        nb_serialize_url_href(ctx, bf, serialized, sizeof(serialized));
        return JS_NewString(ctx, serialized[0] ? serialized : bf);
    }
    char resolved[4096];
    nb_resolve_href(href_attr, hcopy, resolved, sizeof(resolved));
    if (resolved[0]) {
        if (!nb_url_parse_valid(resolved)) {
            return JS_NewStringLen(ctx, href_attr, hcopy);
        }
        char serialized[4096];
        nb_serialize_url_href(ctx, resolved, serialized, sizeof(serialized));
        return JS_NewString(ctx, serialized[0] ? serialized : resolved);
    }
    {
        char cleaned[4096];
        nb_url_clean_input(href_attr, hcopy, cleaned, sizeof(cleaned));
        if (cleaned[0] == '\0') {
            char base[4096];
            nb_document_base_url(base, sizeof(base));
            char bf[4096]; snprintf(bf,sizeof(bf),"%s",base);
            char *h=strchr(bf,'#'); if(h)*h=0;
            char serialized[4096]; nb_serialize_url_href(ctx,bf,serialized,sizeof(serialized));
            return JS_NewString(ctx, serialized[0]?serialized:bf);
        }
        return JS_NewString(ctx, cleaned);
    }
}

static JSValue nb_anchor_href_set(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    NbNode *n = get_this(ctx, this_val);
    if (!n) return JS_UNDEFINED;
    char *vl = NULL;
    size_t vlen = 0;
    const char *v = "";
    if (argc > 0) {
        vl = (char *)JS_ToCStringLen(ctx, &vlen, argv[0]);
        v = vl ? vl : "";
    } else { v = ""; vlen = 0; }
    if (argc > 0 && !vl) return JS_EXCEPTION;
    char cleaned[4096];
    nb_url_clean_input(v, vlen, cleaned, sizeof(cleaned));
    nb_node_set_attr_raw(n, "href", cleaned);
    JS_FreeCString(ctx, vl);
    return JS_UNDEFINED;
}

static JSValue nb_anchor_urlprop_get(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, int magic) {
    /* 0:protocol 1:host 2:hostname 3:port 4:pathname 5:search 6:hash 7:origin 8:username 9:password */
    static const char *props[] = {"protocol","host","hostname","port","pathname","search","hash","origin","username","password"};
    NbNode *n = get_this(ctx, this_val);
    if (!n || magic < 0 || magic > 9) return JS_NewString(ctx, "");
    if (!nb_attr_has(n, "href")) {
        if (magic == 0) return JS_NewString(ctx, ":");
        return JS_NewString(ctx, "");
    }
    size_t h0len = 0;
    const char *h0 = nb_attr_get_len(n, "href", &h0len);
    char href_attr[4096];
    size_t hcopy = h0len < sizeof(href_attr)-1 ? h0len : sizeof(href_attr)-1;
    if (h0 && hcopy) memcpy(href_attr, h0, hcopy);
    href_attr[h0 ? hcopy : 0] = '\0';
    char resolved[4096];
    if (hcopy == 0) {
        nb_document_base_url(resolved, sizeof(resolved));
        /* cannot-be-a-base: empty relative ref fails */
        const char *bsc2 = strstr(resolved, "://");
        if (!bsc2) { const char *bc2=strchr(resolved,':'); if(bc2 && bc2[1]!='/') { if(magic==0) return JS_NewString(ctx,":"); if(magic==7) return JS_NewString(ctx,"null"); return JS_NewString(ctx,""); } }
        char *bh = strchr(resolved, '#'); if (bh) *bh = 0;
    } else {
        nb_resolve_href(href_attr, hcopy, resolved, sizeof(resolved));
    }
    const char *url_raw = resolved[0] ? resolved : href_attr;
    char urlbuf[4096];
    snprintf(urlbuf, sizeof(urlbuf), "%s", url_raw);
    if (nb_url_has_special_scheme_prefix(urlbuf)) nb_url_replace_backslashes(urlbuf);
    const char *url = urlbuf;

    if (resolved[0] && !nb_url_parse_valid(url)) {
        /* parse failure */
        switch (magic) {
            case 0: return JS_NewString(ctx, ":");
            case 7: return JS_NewString(ctx, "null");
            default: return JS_NewString(ctx, "");
        }
    }

    /* opaque/non-authority scheme URLs (mailto:, data:, javascript:, etc.) */
    if (!nb_url_authority_ptr(url) && nb_url_has_scheme(url)) {
        char proto[64], path[2048], search[2048], hash[2048];
        nb_parse_opaque_url(url, proto, sizeof(proto), path, sizeof(path), search, sizeof(search), hash, sizeof(hash));
        switch (magic) {
            case 0: return JS_NewString(ctx, proto[0] ? proto : "");
            case 1: case 2: case 3: case 8: case 9: return JS_NewString(ctx, "");
            case 4: {
                const char *p2 = path;
                if (p2[0]=='/' && p2[1]=='.' && p2[2]=='/' && !nb_url_is_special_scheme(proto)) p2 += 2;
                char enc[4096]; nb_percent_encode_min(p2, enc, sizeof(enc), 0, 1, 0); return JS_NewString(ctx, enc);
            }
            case 5: {
                if (strcmp(search, "?") == 0 || search[0] == '\0') return JS_NewString(ctx, "");
                char enc[4096]; nb_percent_encode_min(search, enc, sizeof(enc), 1, 1, 0); return JS_NewString(ctx, enc);
            }
            case 6: {
                if (strcmp(hash, "#") == 0 || hash[0] == '\0') return JS_NewString(ctx, "");
                char enc[4096]; nb_percent_encode_min(hash, enc, sizeof(enc), 2, 1, 0); return JS_NewString(ctx, enc);
            }
            case 7: /* opaque origin is implementation-defined; "null" is common */ return JS_NewString(ctx, "null");
        }
    }

    if (magic == 8 || magic == 9) {
        char user[512], pass[512];
        nb_url_userinfo(url, user, sizeof(user), pass, sizeof(pass));
        char enc[2048];
        nb_percent_encode_min(magic == 8 ? user : pass, enc, sizeof(enc), 3, 0, nb_url_has_special_scheme_prefix(url));
        return JS_NewString(ctx, enc);
    }

    JSValue tmp = JS_NewObject(ctx);
    install_location_parts(ctx, tmp, url);
    char *proto_s = NULL, *host_s = NULL, *hostname_s = NULL, *port_s = NULL;
    if (magic == 1 || magic == 3) {
        JSValue pv = JS_GetPropertyStr(ctx, tmp, "protocol"); proto_s = JS_ToCString(ctx, pv); JS_FreeValue(ctx, pv);
        JSValue hv = JS_GetPropertyStr(ctx, tmp, "host"); host_s = JS_ToCString(ctx, hv); JS_FreeValue(ctx, hv);
        JSValue nv = JS_GetPropertyStr(ctx, tmp, "hostname"); hostname_s = JS_ToCString(ctx, nv); JS_FreeValue(ctx, nv);
        JSValue rv = JS_GetPropertyStr(ctx, tmp, "port"); port_s = JS_ToCString(ctx, rv); JS_FreeValue(ctx, rv);
        char host_buf[1024], hostname_buf[1024], port_buf[64], proto_buf[64];
        snprintf(host_buf, sizeof(host_buf), "%s", host_s ? host_s : "");
        snprintf(hostname_buf, sizeof(hostname_buf), "%s", hostname_s ? hostname_s : "");
        snprintf(port_buf, sizeof(port_buf), "%s", port_s ? port_s : "");
        snprintf(proto_buf, sizeof(proto_buf), "%s", proto_s ? proto_s : "");
        nb_ascii_lower(proto_buf);
        nb_url_normalize_port(proto_buf, host_buf, sizeof(host_buf), hostname_buf, sizeof(hostname_buf), port_buf, sizeof(port_buf));
        if (nb_url_is_special_scheme(proto_buf)) {
            nb_ascii_lower(hostname_buf);
            if (hostname_buf[0] && hostname_buf[0] != '[') nb_host_strip_soft_hyphens(hostname_buf);
            if (hostname_buf[0] && hostname_buf[0] != '[') {
                char ascii[1024];
                if (nb_host_to_ascii(hostname_buf, ascii, sizeof(ascii)))
                    snprintf(hostname_buf, sizeof(hostname_buf), "%s", ascii);
                if (strcmp(proto_buf, "file:") == 0) {
                    char hl[1024]; snprintf(hl,sizeof(hl),"%s",hostname_buf);
                    for(char *pp=hl;*pp;pp++) if(*pp>='A'&&*pp<='Z') *pp=(char)(*pp-'A'+'a');
                    if (strcmp(hl,"localhost")==0) hostname_buf[0]=0;
                }
                char ipv4[64];
                if (nb_ipv4_parse_host(hostname_buf, ipv4, sizeof(ipv4)) == 1)
                    snprintf(hostname_buf, sizeof(hostname_buf), "%s", ipv4);
            }
        }
        if (port_buf[0]) snprintf(host_buf, sizeof(host_buf), "%s:%s", hostname_buf, port_buf);
        else snprintf(host_buf, sizeof(host_buf), "%s", hostname_buf);
        JS_FreeCString(ctx, proto_s); JS_FreeCString(ctx, host_s); JS_FreeCString(ctx, hostname_s); JS_FreeCString(ctx, port_s);
        JS_FreeValue(ctx, tmp);
        if (magic == 1) return JS_NewString(ctx, host_buf);
        return JS_NewString(ctx, port_buf);
    }
    if (magic == 0) {
        JSValue pv = JS_GetPropertyStr(ctx, tmp, "protocol");
        const char *ps = JS_ToCString(ctx, pv);
        char pbuf[64];
        snprintf(pbuf, sizeof(pbuf), "%s", ps ? ps : "");
        nb_ascii_lower(pbuf);
        JS_FreeCString(ctx, ps);
        JS_FreeValue(ctx, pv);
        JS_FreeValue(ctx, tmp);
        return JS_NewString(ctx, pbuf);
    }
    if (magic == 2) {
        JSValue hv = JS_GetPropertyStr(ctx, tmp, "hostname");
        JSValue pv = JS_GetPropertyStr(ctx, tmp, "protocol");
        const char *hs = JS_ToCString(ctx, hv);
        const char *ps = JS_ToCString(ctx, pv);
        char hbuf[1024], pbuf[64];
        snprintf(hbuf, sizeof(hbuf), "%s", hs ? hs : "");
        snprintf(pbuf, sizeof(pbuf), "%s", ps ? ps : "");
        nb_ascii_lower(pbuf);
        if (nb_url_is_special_scheme(pbuf)) {
            nb_ascii_lower(hbuf);
            if (hbuf[0] && hbuf[0] != '[') {
                char ipv4[64];
                if (nb_ipv4_parse_host(hbuf, ipv4, sizeof(ipv4)) == 1)
                    snprintf(hbuf, sizeof(hbuf), "%s", ipv4);
            }
        }
        JS_FreeCString(ctx, hs);
        JS_FreeCString(ctx, ps);
        JS_FreeValue(ctx, hv);
        JS_FreeValue(ctx, pv);
        JS_FreeValue(ctx, tmp);
        return JS_NewString(ctx, hbuf);
    }
    JSValue v = JS_GetPropertyStr(ctx, tmp, props[magic]);
    if (JS_IsUndefined(v)) {
        JS_FreeValue(ctx, v);
        v = JS_NewString(ctx, "");
    }
    if (magic == 4) {
        const char *vs = JS_ToCString(ctx, v);
        if (vs) {
            char enc[4096];
            nb_percent_encode_min(vs, enc, sizeof(enc), 0, 0, nb_url_has_special_scheme_prefix(url));
            JS_FreeCString(ctx, vs);
            JS_FreeValue(ctx, v);
            v = JS_NewString(ctx, enc);
        }
    } else if (magic == 5) {
        const char *vs = JS_ToCString(ctx, v);
        if (vs) {
            /* empty query: search getter returns "" but serialization keeps "?" */
            if (strcmp(vs, "?") == 0 || vs[0] == '\0') {
                JS_FreeCString(ctx, vs);
                JS_FreeValue(ctx, v);
                v = JS_NewString(ctx, "");
            } else {
                char enc[4096];
                nb_percent_encode_min(vs, enc, sizeof(enc), 1, 0, nb_url_has_special_scheme_prefix(url));
                JS_FreeCString(ctx, vs);
                JS_FreeValue(ctx, v);
                v = JS_NewString(ctx, enc);
            }
        }
    } else if (magic == 6) {
        const char *vs = JS_ToCString(ctx, v);
        if (vs) {
            /* empty fragment: hash getter returns "" but serialization keeps "#" */
            if (strcmp(vs, "#") == 0 || vs[0] == '\0') {
                JS_FreeCString(ctx, vs);
                JS_FreeValue(ctx, v);
                v = JS_NewString(ctx, "");
            } else {
                char enc[4096];
                nb_percent_encode_min(vs, enc, sizeof(enc), 2, 0, nb_url_has_special_scheme_prefix(url));
                JS_FreeCString(ctx, vs);
                JS_FreeValue(ctx, v);
                v = JS_NewString(ctx, enc);
            }
        }
    }
    JS_FreeValue(ctx, tmp);
    return v;
}
