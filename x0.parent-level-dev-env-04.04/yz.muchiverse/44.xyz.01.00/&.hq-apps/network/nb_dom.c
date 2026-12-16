#include "nb_dom.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <stdio.h>

#define DOM_MAX_NODES 50000   /* roadmap §2 node cap */

int nb_dom_quirks = 0;

static void *xmalloc(size_t n) {
    void *p = malloc(n ? n : 1);
    if (!p) abort();
    return p;
}
static char *str_dup_n(const char *s, size_t n) {
    char *d = xmalloc(n + 1);
    memcpy(d, s, n);
    d[n] = 0;
    return d;
}
static char *str_dup(const char *s) {
    return str_dup_n(s, strlen(s));
}

typedef struct { const char *name; unsigned int cp1; unsigned int cp2; } NbEntity;
static const NbEntity NB_NAMED_ENTITIES[] = {
#include "nb_named_entities.inc"
};

/* NB_NAMED_ENTITIES table is generated in case-insensitive sorted order
 * (Python lower()). HTML5 named entities are case-sensitive (e.g. lt != Lt),
 * so bsearch can land on a case-insensitive equal but wrong-case entry.
 * Find the case-insensitive group, then prefer exact match. */
static int nb_named_entity_cmp_ci(const void *k, const void *e) {
    const char *name = (const char *)k;
    const NbEntity *ent = (const NbEntity *)e;
    return strcasecmp(name, ent->name);
}
static const NbEntity *nb_named_entity_lookup(const char *name) {
    const size_t n = sizeof(NB_NAMED_ENTITIES)/sizeof(NB_NAMED_ENTITIES[0]);
    const NbEntity *hit = (const NbEntity *)bsearch(name, NB_NAMED_ENTITIES,
        n, sizeof(NB_NAMED_ENTITIES[0]), nb_named_entity_cmp_ci);
    if (!hit) return NULL;
    if (strcmp(hit->name, name) == 0) return hit;
    /* Scan case-insensitive-equal neighborhood for exact match. */
    const NbEntity *p = hit;
    while (p > NB_NAMED_ENTITIES && strcasecmp((p - 1)->name, name) == 0) p--;
    for (; p < NB_NAMED_ENTITIES + n && strcasecmp(p->name, name) == 0; p++) {
        if (strcmp(p->name, name) == 0) return p;
    }
    /* No exact case match. Keep legacy case-insensitive match (hit) for
     * compatibility where only one case exists in practice. */
    return hit;
}

/* ---- html entity decode: returns decoded length, writes to out (>= n+1) ---- */
/* Emit one code point as UTF-8. Invalid code points (NUL, surrogates,
 * out-of-range) become U+FFFD, matching the HTML input stream rules. An
 * entity is always at least three source bytes, so the output is never
 * longer than the input; callers' buffers stay safe. */
static size_t utf8_put(long cp, char *out) {
    if (cp == 0 || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) cp = 0xFFFD;
    if (cp < 0x80) { out[0] = (char)cp; return 1; }
    if (cp < 0x800) {
        out[0] = (char)(0xC0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = (char)(0xE0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (char)(0x80 | (cp & 0x3F));
        return 3;
    }
    out[0] = (char)(0xF0 | (cp >> 18));
    out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
    out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
    out[3] = (char)(0x80 | (cp & 0x3F));
    return 4;
}
size_t nb_decode_entities(const char *p, size_t n, char *out, int allow_nul) {
    size_t o = 0, i = 0;
    while (i < n) {
        if (p[i] == '&' && i + 1 < n) {
            const char *semi = memchr(p + i + 1, ';', n - (i + 1));
            if (semi) {
                size_t body = (size_t)(semi - (p + i) - 1);
                size_t off = (size_t)((semi - p) + 1);
                long cp = -1;
                if (body >= 2 && p[i + 1] == '#') {
                    const char *dig = p + i + 2;
                    if (body >= 2 && (dig[0] == 'x' || dig[0] == 'X')) {
                        const char *d = dig + 1; long v = 0;
                        while (d < semi && isxdigit((unsigned char)*d)) {
                            v = v * 16 + (isdigit((unsigned char)*d) ? *d-'0' : (tolower((unsigned char)*d)-'a'+10));
                            if (v > 0x10FFFF) v = 0x110000;   /* keep the clamp */
                            d++;
                        }
                        if (d == semi) cp = v;
                    } else {
                        const char *d = dig; long v = 0;
                        while (d < semi && isdigit((unsigned char)*d)) {
                            v = v*10 + (*d-'0');
                            if (v > 0x10FFFF) v = 0x110000;
                            d++;
                        }
                        if (d == semi) cp = v;
                    }
                } else if (body >= 2) {
                    char name[64];
                    size_t bl = body < sizeof(name)-1 ? body : sizeof(name)-1;
                    memcpy(name, p + i + 1, bl); name[bl] = 0;
                    const NbEntity *ent = nb_named_entity_lookup(name);
                    if (ent) {
                        unsigned int cps[2] = { ent->cp1, ent->cp2 };
                        int ncp = ent->cp2 ? 2 : 1;
                        for (int ci = 0; ci < ncp; ci++) {
                            long cpi = (long)cps[ci];
                            if (cpi == 0 && allow_nul) { out[o++] = '\0'; continue; }
                            o += utf8_put(cpi, out + o);
                        }
                        i = off; continue;
                    }
                }
                if (cp >= 0) {
                    if (cp == 0 && allow_nul) { out[o++] = '\0'; i = off; continue; }
                    /* HTML numeric character reference replacement table (C1 controls). */
                    if (cp >= 0x80 && cp <= 0x9F) {
                        static const unsigned short win1252[32] = {
                            0x20AC,0x0081,0x201A,0x0192,0x201E,0x2026,0x2020,0x2021,
                            0x02C6,0x2030,0x0160,0x2039,0x0152,0x008D,0x017D,0x008F,
                            0x0090,0x2018,0x2019,0x201C,0x201D,0x2022,0x2013,0x2014,
                            0x02DC,0x2122,0x0161,0x203A,0x0153,0x009D,0x017E,0x0178
                        };
                        cp = win1252[cp - 0x80];
                    }
                    o += utf8_put(cp, out + o); i = off; continue;
                }
            }
        }
        out[o++] = p[i];
        i++;
    }
    out[o] = '\0';
    return o;
}

static void my_tolower(char *s) {
    for (; *s; s++) *s = (char)tolower((unsigned char)*s);
}

static const char *VOID_TAGS[] = {
    "area","base","br","col","embed","hr","img","input","link",
    "meta","param","source","track","wbr", NULL
};
static int is_void(const char *tag) {
    for (int i = 0; VOID_TAGS[i]; i++)
        if (!strcmp(tag, VOID_TAGS[i])) return 1;
    return 0;
}
/* Raw-text/RCDATA elements: keep the ELEMENT (its id/src/href attributes are
 * part of the DOM and real scripts query them) AND its source text, but never
 * parse that text as markup. textarea/title are RCDATA (entities decode);
 * script/style/noscript/xmp/iframe/noembed/noframes/plaintext are raw text.
 * `<head>` is deliberately NOT skipped: its children
 * (<script id="base-js" src=…>, <link href=…>) must be reachable through
 * getElementById — the closure module loader resolves the bundle URL from
 * exactly that script element (window._F_jsUrl is unset in our fixtures). */
static int is_rawtext(const char *tag) {
    return !strcmp(tag,"script") || !strcmp(tag,"style")
        || !strcmp(tag,"title") || !strcmp(tag,"noscript")
        || !strcmp(tag,"textarea") || !strcmp(tag,"xmp")
        || !strcmp(tag,"iframe") || !strcmp(tag,"noembed")
        || !strcmp(tag,"noframes") || !strcmp(tag,"plaintext");
}

typedef struct {
    const char *p, *end;
    NbNode *root;
    NbNode *stack[256];
    int depth;
    long count;
    int err;
    int text_nodes;   /* 1: character data becomes child text nodes */
    int saw_doctype;  /* 1: <!DOCTYPE ...> seen (standards/no-quirks) */
} Parser;

static void parser_add_raw_text(Parser *ps, NbNode *n, const char *tag,
                                const char *s, size_t len);

static NbNode *node_new(Parser *ps, const char *tag) {
    if (ps->count >= DOM_MAX_NODES) { ps->err = 1; return NULL; }
    NbNode *n = xmalloc(sizeof(*n));
    memset(n, 0, sizeof(*n));
    n->tag = str_dup(tag);
    ps->count++;
    return n;
}

static void append_child(NbNode *parent, NbNode *child) {
    child->parent = parent;
    if (parent->last_child) parent->last_child->next_sibling = child;
    else parent->first_child = child;
    parent->last_child = child;
}

static int stack_pop_to(Parser *ps, const char *tag) {
    for (int i = ps->depth - 1; i >= 0; i--)
        if (ps->stack[i] && !strcmp(ps->stack[i]->tag, tag)) { ps->depth = i; return 1; }
    return 0;
}

/* skip to "</tag>", return pointer just past it */
static const char *skip_to_close(Parser *ps, const char *tag, const char **content_end) {
    /* Raw-text/RCDATA end tags allow HTML whitespace before '>' (e.g.
     * </script >, </style\t>), case-insensitively. Anything else inside the
     * body is data, so we only stop on a matching close. */
    size_t tl = strlen(tag);
    const char *scan = ps->p;
    while (scan < ps->end) {
        const char *lx = scan;
        while (lx < ps->end && *lx != '<') lx++;
        if (lx >= ps->end) break;
        /* match "</" then tag then optional whitespace then ">" */
        if ((size_t)(ps->end - lx) >= tl + 3 && lx[1] == '/'
            && strncasecmp(lx + 2, tag, tl) == 0) {
            const char *q = lx + tl + 2;
            while (q < ps->end && (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r' || *q == '\f'))
                q++;
            if (q < ps->end && *q == '>') {
                if (content_end) *content_end = lx;
                return q + 1;
            }
        }
        scan = lx + 1;
    }
    if (content_end) *content_end = ps->end;
    return ps->end;
}

static void parse_open(Parser *ps) {
    const char *p = ps->p + 1;
    if (p < ps->end && p[0]=='!' && p+2 < ps->end && p[1]=='-' && p[2]=='-') {
        const char *open_end = p + 3;
        const char *close = strstr(open_end, "-->");
        const char *cend = close ? close : ps->end;
        /* Comments are real nodes in both parse modes (folded fetch trees
           dropped them, losing document.childNodes fidelity for
           pre-doctype comments - WPT Document-doctype). */
        if (ps->count < DOM_MAX_NODES) {
            NbNode *cmt = xmalloc(sizeof(*cmt));
            memset(cmt, 0, sizeof(*cmt));
            cmt->tag = str_dup("#comment");
            size_t clen = (size_t)(cend - open_end);
            cmt->text = xmalloc(clen + 1);
            memcpy(cmt->text, open_end, clen);
            cmt->text[clen] = 0;
            ps->count++;
            NbNode *parent = ps->depth>0 ? ps->stack[ps->depth-1] : ps->root;
            append_child(parent, cmt);
        }
        ps->p = close ? close + 3 : ps->end;
        return;
    }
    if (p < ps->end && (*p=='!' || *p=='?')) {
        if (*p=='!' && (size_t)(ps->end - p) >= 8 && !strncasecmp(p + 1, "DOCTYPE", 7)) {
            ps->saw_doctype = 1;
            /* Materialize a #doctype node (name as text) as a #document
               child so document.childNodes[0] and document.doctype are
               the real node (WPT Document-doctype). Only the first. */
            int have_dt = 0;
            for (NbNode *c = ps->root->first_child; c; c = c->next_sibling)
                if (c->tag && !strcmp(c->tag, "#doctype")) { have_dt = 1; break; }
            if (!have_dt) {
                NbNode *dt = node_new(ps, "#doctype");
                const char *ns = p + 8;
                while (ns < ps->end && isspace((unsigned char)*ns)) ns++;
                const char *ne = ns;
                while (ne < ps->end && *ne && !isspace((unsigned char)*ne) && *ne != '>') ne++;
                size_t nl = (size_t)(ne - ns);
                /* PUBLIC "pub" ["sys"] / SYSTEM "sys": stored as text
                 * segments name\0publicId\0systemId (embedded NULs survive
                 * the length-prefixed fetch.dom wire; C-string readers see
                 * just the name). No keyword -> name only, as before. */
                const char *pub = NULL, *sys = NULL;
                size_t pub_len = 0, sys_len = 0;
                int have_ids = 0;
                const char *q = ne;
                while (q < ps->end && isspace((unsigned char)*q)) q++;
                #define DT_QUOTED(dst, dlen) do { \
                    while (q < ps->end && isspace((unsigned char)*q)) q++; \
                    if (q < ps->end && (*q == '"' || *q == '\'')) { \
                        char qc = *q++; const char *qs = q; \
                        while (q < ps->end && *q != qc) q++; \
                        dst = qs; dlen = (size_t)(q - qs); \
                        if (q < ps->end) q++; \
                    } \
                } while (0)
                if ((size_t)(ps->end - q) >= 6 && !strncasecmp(q, "PUBLIC", 6)) {
                    q += 6; have_ids = 1;
                    DT_QUOTED(pub, pub_len);
                    DT_QUOTED(sys, sys_len);
                } else if ((size_t)(ps->end - q) >= 6 && !strncasecmp(q, "SYSTEM", 6)) {
                    q += 6; have_ids = 1;
                    DT_QUOTED(sys, sys_len);
                }
                #undef DT_QUOTED
                if (have_ids) {
                    if (!pub) { pub_len = 0; }
                    if (!sys) { sys_len = 0; }
                    size_t tl = nl + 1 + pub_len + 1 + sys_len;
                    dt->text = xmalloc(tl + 1);
                    memcpy(dt->text, ns, nl);
                    dt->text[nl] = 0;
                    if (pub_len) memcpy(dt->text + nl + 1, pub, pub_len);
                    dt->text[nl + 1 + pub_len] = 0;
                    if (sys_len) memcpy(dt->text + nl + 1 + pub_len + 1, sys, sys_len);
                    dt->text[tl] = 0;
                    dt->text_len = tl;
                } else {
                    dt->text = xmalloc(nl + 1);
                    memcpy(dt->text, ns, nl);
                    dt->text[nl] = 0;
                    dt->text_len = nl;
                }
                append_child(ps->root, dt);
            }
        }
        const char *gt=strchr(p,'>'); ps->p = gt?gt+1:ps->end; return;
    }
    int closing = 0;
    if (p < ps->end && *p=='/') { closing=1; p++; }
    while (p<ps->end && isspace((unsigned char)*p)) p++;
    const char *tname = p;
    /* HTML tag-name state: everything except whitespace, '/' and '>'
     * appends to the name (so <x<> is an element named "x<"; WPT
     * Document-adoptNode relies on it). */
    while (p<ps->end && !isspace((unsigned char)*p) && *p!='/' && *p!='>') p++;
    size_t tlen = (size_t)(p-tname);
    if (tlen==0) { ps->p = p+1<ps->end?p+1:ps->end; return; }
    const char *gt = p;
    {
        char qc=0; int inq=0;
        while (gt<ps->end) {
            char c=*gt;
            if (inq) { if (c==qc) { inq=0; qc=0; } }
            else if (c=='"'||c=='\'') { inq=1; qc=c; }
            else if (c=='>') break;
            gt++;
        }
    }
    char idbuf[256]="", clsbuf[1024]="";
    char raw[8192]; size_t rn=0;
    {
        size_t blen = (size_t)(gt-tname) < sizeof(raw)-1 ? (size_t)(gt-tname) : sizeof(raw)-1;
        memcpy(raw, tname, blen); raw[blen]=0; rn=blen;
        const char *aw = p;
        while (aw < gt) {
            while (aw<gt && isspace((unsigned char)*aw)) aw++;
            const char *ks=aw;
            while (aw<gt && !isspace((unsigned char)*aw) && *aw!='=' && *aw!='>') aw++;
            size_t kl=(size_t)(aw-ks);
            if (kl==0) { aw++; continue; }
            if (aw<gt && *aw=='=') {
                aw++;
                while (aw<gt && isspace((unsigned char)*aw)) aw++;
                char qc=0;
                if (aw<gt && (*aw=='"'||*aw=='\'')) { qc=*aw; aw++; }
                const char *vs=aw;
                if (qc) { while (aw<gt && *aw!=qc) aw++; }
                else    { while (aw<gt && !isspace((unsigned char)*aw)) aw++; }
                size_t vl=(size_t)(aw-vs);
                if (qc && aw<gt) aw++;
                char key[64]; size_t kc=kl<63?kl:63; memcpy(key,ks,kc); key[kc]=0; my_tolower(key);
                char val[1200]; size_t vc=vl<1199?vl:1199; memcpy(val,vs,vc); val[vc]=0;
                char decv[1200]; nb_decode_entities(val, strlen(val), decv, 0);
                if (!strcmp(key,"id")) { size_t d=strlen(decv)<255?strlen(decv):255; memcpy(idbuf,decv,d); idbuf[d]=0; }
                else if (!strcmp(key,"class")) { size_t d=strlen(decv)<1023?strlen(decv):1023; memcpy(clsbuf,decv,d); clsbuf[d]=0; }
            }
        }
    }
    char tag[64]; size_t tl=tlen<63?tlen:63; memcpy(tag,tname,tl); tag[tl]=0; my_tolower(tag);
    ps->p = gt<ps->end?gt+1:ps->end;

    if (closing) { stack_pop_to(ps, tag); return; }
    NbNode *n = node_new(ps, tag);
    if (!n) return;
    if (idbuf[0]) n->id = str_dup(idbuf);
    if (clsbuf[0]) n->cls = str_dup(clsbuf);
    if (rn) { n->attrs = str_dup_n(raw, rn); n->attrs_len = rn; }
    NbNode *parent = ps->depth>0 ? ps->stack[ps->depth-1] : ps->root;
    append_child(parent, n);
    if (is_rawtext(tag)) {
        const char *content = ps->p;
        const char *cend = ps->end;
        ps->p = skip_to_close(ps, tag, &cend);
        parser_add_raw_text(ps, n, tag, content, (size_t)(cend - content));
        return;
    }
    if (!is_void(tag)) {
        if (ps->depth < (int)(sizeof(ps->stack)/sizeof(ps->stack[0]))-1)
            ps->stack[ps->depth++] = n;
        else ps->err = 1;
    }
}

static void parser_add_text(Parser *ps) {
    const char *lt = ps->p;
    while (lt<ps->end && *lt!='<') lt++;
    if (lt==ps->p) return;
    size_t n = (size_t)(lt-ps->p);
    char *buf = xmalloc(n+1);
    memcpy(buf, ps->p, n); buf[n]=0;
    char *dec = xmalloc(n*4+1);
    size_t d = nb_decode_entities(buf, n, dec, 0);
    /* Keep decoded text verbatim (entities only, no whitespace folding):
     * extra/separator whitespace is a display concern, not data. Folding
     * here would irrecoverably join words across element boundaries. */
    if (ps->text_nodes) {
        /* Browser-shaped tree: the run becomes its own #text child so
         * childNodes / firstChild / *Sibling / Range see it. Text between
         * top-level tags belongs to the parse root (that is the fragment
         * innerHTML/insertAdjacentHTML hand back); depth is 0 after the
         * last close, so it cannot use the stack. The element's own text
         * field stays empty on this path. */
        if (d > 0 && ps->count < DOM_MAX_NODES) {
            NbNode *t = xmalloc(sizeof(*t));
            memset(t, 0, sizeof(*t));
            t->text = dec;      /* transfer: freed below only on the folded path */
            ps->count++;
            append_child(ps->depth>0 ? ps->stack[ps->depth-1] : ps->root, t);
            dec = NULL;
        }
    } else if (ps->depth>0) {
        NbNode *cur=ps->stack[ps->depth-1];
        size_t oldn=cur->text?strlen(cur->text):0;
        char *dst=xmalloc(oldn+d+1);
        if (cur->text) memcpy(dst,cur->text,oldn);
        memcpy(dst+oldn,dec,d);
        dst[oldn+d]=0;
        free(cur->text);
        cur->text=dst;
    }
    free(buf); free(dec);
    ps->p=lt;
}

/* Raw-text/RCDATA elements keep their source text instead of parsing it as
 * markup. The content is stored the same way ordinary character data is -
 * folded into n->text for the fetch path, a real #text child for the
 * script-facing path - so textContent, childNodes, clone and the wire
 * serializer all agree. title/textarea are RCDATA (entities decode);
 * script/style/noscript/xmp/iframe/noembed/noframes/plaintext are raw text
 * (they do not). */
static void parser_add_raw_text(Parser *ps, NbNode *n, const char *tag,
                                const char *s, size_t len) {
    if (!n || len == 0) return;
    char *txt = xmalloc(len + 1);
    memcpy(txt, s, len);
    txt[len] = 0;
    if (!strcasecmp(tag, "title") || !strcasecmp(tag, "textarea")) {
        char *dec = xmalloc(len * 4 + 1);
        nb_decode_entities(txt, len, dec, 0);
        free(txt);
        txt = dec;
    }
    if (ps->text_nodes) {
        if (ps->count >= DOM_MAX_NODES) { free(txt); return; }
        NbNode *t = xmalloc(sizeof(*t));
        memset(t, 0, sizeof(*t));
        t->text = txt;
        t->text_len = strlen(txt);
        ps->count++;
        append_child(n, t);
    } else {
        size_t oldn = n->text ? n->text_len : 0;
        size_t add = strlen(txt);
        char *dst = xmalloc(oldn + add + 1);
        if (oldn) memcpy(dst, n->text, oldn);
        memcpy(dst + oldn, txt, add + 1);
        free(n->text);
        free(txt);
        n->text = dst;
        n->text_len = oldn + add;
    }
}

static NbNode *parse_html_impl(const char *html, size_t len, int text_nodes, int *out_saw_doctype) {
    Parser ps;
    memset(&ps, 0, sizeof(ps));
    ps.p=html; ps.end=html+len;
    ps.text_nodes=text_nodes;
    ps.root=xmalloc(sizeof(NbNode)); memset(ps.root,0,sizeof(*ps.root));
    ps.root->tag=str_dup("#document");
    while (ps.p<ps.end && !ps.err) {
        if (*ps.p=='<') parse_open(&ps);
        else parser_add_text(&ps);
    }
    if (out_saw_doctype) *out_saw_doctype = ps.saw_doctype;
    return ps.root;
}

static int nb_is_head_tag(const char *tag) {
    if (!tag) return 0;
    return !strcmp(tag,"meta")||!strcmp(tag,"title")||!strcmp(tag,"link")||
           !strcmp(tag,"style")||!strcmp(tag,"base")||!strcmp(tag,"noscript")||
           !strcmp(tag,"template")||!strcmp(tag,"script");
}
static NbNode *nb_make_empty_node(const char *tag) {
    NbNode *n = xmalloc(sizeof(*n)); memset(n,0,sizeof(*n));
    n->tag = str_dup(tag); return n;
}
static void nb_ensure_implicit_html(NbNode *root) {
    if (!root) return;
    NbNode *html = NULL;
    for (NbNode *c = root->first_child; c; c = c->next_sibling) {
        if (c->tag && !strcmp(c->tag, "html")) { html = c; break; }
    }
    if (!html) {
        html = nb_make_empty_node("html");
        /* Move all non-doctype children of #document into html. */
        NbNode *prev_doc = NULL, *c = root->first_child;
        root->first_child = root->last_child = NULL;
        NbNode *html_prev = NULL;
        while (c) {
            NbNode *nx = c->next_sibling;
            c->next_sibling = NULL;
            /* Pre-html comments stay Document children (spec "before html"
               insertion mode), like the doctype: <!--c--><!doctype html>
               gives childNodes [comment, doctype, html]. */
            if (c->tag && (!strcmp(c->tag, "#doctype") || !strcmp(c->tag, "#comment"))) {
                c->parent = root;
                if (!root->first_child) root->first_child = c; else prev_doc->next_sibling = c;
                prev_doc = c; root->last_child = c;
            } else {
                c->parent = html;
                if (!html->first_child) html->first_child = c; else html_prev->next_sibling = c;
                html_prev = c; html->last_child = c;
            }
            c = nx;
        }
        html->parent = root;
        if (!root->first_child) root->first_child = html; else root->last_child->next_sibling = html;
        root->last_child = html;
    }
    /* Ensure head/body exist inside html; only redistribute when missing. */
    NbNode *head = NULL, *body = NULL;
    for (NbNode *c = html->first_child; c; c = c->next_sibling) {
        if (!c->tag) continue;
        if (!strcmp(c->tag, "head")) head = c;
        else if (!strcmp(c->tag, "body")) body = c;
    }
    if (head && body) return;
    if (!head) head = nb_make_empty_node("head");
    if (!body) body = nb_make_empty_node("body");
    /* Detach all html children, distribute into head/body, then append head,body. */
    NbNode *cur = html->first_child;
    html->first_child = html->last_child = NULL;
    NbNode *ht = NULL, *bt = NULL;
    /* preserve existing head/body children */
    for (NbNode *hc = head->first_child; hc; hc = hc->next_sibling) { ht = hc; head->last_child = hc; }
    for (NbNode *bc = body->first_child; bc; bc = bc->next_sibling) { bt = bc; body->last_child = bc; }
    int seen_body_context = (body->first_child != NULL);
    while (cur) {
        NbNode *nx = cur->next_sibling;
        cur->next_sibling = NULL;
        if (cur == head || cur == body) { cur = nx; continue; }
        if (!seen_body_context && cur->tag && nb_is_head_tag(cur->tag)) {
            cur->parent = head;
            if (!head->first_child) head->first_child = cur; else ht->next_sibling = cur;
            ht = cur; head->last_child = cur;
        } else {
            seen_body_context = 1;
            cur->parent = body;
            if (!body->first_child) body->first_child = cur; else bt->next_sibling = cur;
            bt = cur; body->last_child = cur;
        }
        cur = nx;
    }
    head->parent = html; body->parent = html;
    html->first_child = head; head->next_sibling = body; body->next_sibling = NULL; html->last_child = body;
}

NbNode *nb_parse_html(const char *html, size_t len) {
    int saw_doctype = 0;
    NbNode *root = parse_html_impl(html, len, 0, &saw_doctype);
    nb_dom_quirks = saw_doctype ? 0 : 1;
    nb_ensure_implicit_html(root);
    return root;
}

/* Browser-shaped variant: character data between tags becomes real #text
 * children instead of being folded into the element's own text field. Used
 * by the script-facing parsing surfaces (innerHTML, insertAdjacentHTML,
 * DOMParser); the fetch.dom extraction path keeps the folded form because
 * the wire format and row projector were built around it. */
NbNode *nb_parse_html_nodes(const char *html, size_t len) {
    return parse_html_impl(html, len, 1, NULL);
}

static long serialize_rec(FILE *out, const NbNode *n, long *cnt) {
    (*cnt)++;
    size_t tlen = n->text ? n->text_len : 0;
    if (n->text && tlen == 0) tlen = strlen(n->text); /* compat for old nodes */
    size_t alen = n->attrs ? n->attrs_len : 0;
    if (n->attrs && alen == 0) alen = strlen(n->attrs); /* compat for old nodes */
    fprintf(out, "N|%s|%s|%s|%zu|",
        n->tag?n->tag:"", n->id?n->id:"", n->cls?n->cls:"", tlen);
    if (tlen && n->text) fwrite(n->text, 1, tlen, out);
    fprintf(out, "|%zu|", alen);
    if (alen && n->attrs) fwrite(n->attrs, 1, alen, out);
    fputc('\n', out);
    if (n->first_child) {
        fprintf(out, "D\n");
        for (const NbNode *c=n->first_child; c; c=c->next_sibling)
            serialize_rec(out, c, cnt);
        fprintf(out, "U\n");
    }
    return *cnt;
}

long nb_serialize(FILE *out, const NbNode *root) {
    long cnt=0;
    if (root) {
        fprintf(out, "Q|%d\n", nb_dom_quirks ? 1 : 0);
        serialize_rec(out, root, &cnt);
    }
    return cnt;
}

/* ---- load: rebuild a tree from nb_serialize's fetch.dom stream ----
 * The stream is character-based: N records are length-prefixed so text
 * and attr blobs may contain '|' and '\n', so D/U markers and field
 * delimiters are read byte-by-byte, never line-by-line. Mirrors
 * serialize_rec() exactly (wire format must read what we write). */

static int load_field_until(FILE *in, char **out, int delim) {
    size_t cap = 64, n = 0;
    char *buf = xmalloc(cap);
    int c;
    while ((c = getc(in)) != EOF && c != delim) {
        if (n + 1 >= cap) { cap *= 2; char *nb = realloc(buf, cap); if (!nb) abort(); buf = nb; }
        buf[n++] = (char)c;
    }
    if (c == EOF) { free(buf); return 0; }
    buf[n] = 0;
    *out = buf;
    return 1;
}

static long load_num_until(FILE *in, int *ok) {
    long v = 0; int c;
    while ((c = getc(in)) != EOF && c != '|') {
        if (c < '0' || c > '9') { *ok = 0; return 0; }
        v = v * 10 + (c - '0');
    }
    if (c == EOF) *ok = 0;
    return v;
}

static char *load_n_bytes(FILE *in, size_t n) {
    char *buf = xmalloc(n + 1);
    size_t got = 0;
    while (got < n) {
        int c = getc(in);
        if (c == EOF) { free(buf); return NULL; }
        buf[got++] = (char)c;
    }
    buf[got] = 0;
    return buf;
}

static NbNode *load_node(FILE *in, long *cnt, int *err) {
    if (*cnt >= DOM_MAX_NODES) { *err = 1; return NULL; }
    int c = getc(in);
    if (c == EOF) return NULL;
    if (c != 'N' || getc(in) != '|') { *err = 1; return NULL; }

    char *tag=NULL, *id=NULL, *cls=NULL, *text=NULL, *attrs=NULL;
    if (!load_field_until(in, &tag, '|')) { *err = 1; goto fail; }
    if (!load_field_until(in, &id,  '|')) { *err = 1; goto fail; }
    if (!load_field_until(in, &cls, '|')) { *err = 1; goto fail; }
    int ok = 1;
    long tlen = load_num_until(in, &ok);
    if (!ok) { *err = 1; goto fail; }
    text = load_n_bytes(in, (size_t)tlen);
    if (!text) { *err = 1; goto fail; }
    if (getc(in) != '|') { *err = 1; goto fail; }
    long alen = load_num_until(in, &ok);
    if (!ok) { *err = 1; goto fail; }
    attrs = load_n_bytes(in, (size_t)alen);
    if (!attrs) { *err = 1; goto fail; }
    if (getc(in) != '\n') { *err = 1; goto fail; }

    NbNode *n = xmalloc(sizeof(*n));
    memset(n, 0, sizeof(*n));
    n->tag = tag;
    if (id[0]) n->id = id; else { free(id); id = NULL; }
    if (cls[0]) n->cls = cls; else { free(cls); cls = NULL; }
    n->text = text;   /* keep even if empty string — null vs empty is
                         intentionally preserved for textContent */
    n->text_len = (size_t)tlen;
    n->attrs = attrs;  /* empty raw blob is fine */
    n->attrs_len = (size_t)alen;
    (*cnt)++;

    /* children: 'D\n' ... 'U\n' */
    c = getc(in);
    if (c == 'D') {
        if (getc(in) != '\n') { *err = 1; goto fail; }
        for (;;) {
            c = getc(in);
            if (c == EOF) { *err = 1; goto fail; }
            if (c == 'U') { getc(in); break; }   /* consume '\n' after U */
            if (c == 'N') { ungetc(c, in); }
            else { *err = 1; goto fail; }
            NbNode *child = load_node(in, cnt, err);
            if (*err) goto fail;
            append_child(n, child);
        }
    } else {
        ungetc(c, in);   /* next sibling 'N', a closing 'U', or EOF */
    }
    return n;

fail:
    free(tag); free(id); free(cls); free(text); free(attrs);
    return NULL;
}

NbNode *nb_dom_load(FILE *in) {
    if (!in) return NULL;
    nb_dom_quirks = 0;
    long cnt = 0;
    int err = 0;
    int c = getc(in);
    if (c == EOF) return NULL;
    if (c == 'Q') {
        int c2 = getc(in);
        if (c2 == '|') {
            int qv = getc(in);
            nb_dom_quirks = (qv == '1') ? 1 : 0;
            int nl = getc(in);
            if (nl != '\n') return NULL;
        } else {
            return NULL;
        }
        c = getc(in);
        if (c == EOF) return NULL;
    }
    if (c != 'N') return NULL;
    ungetc(c, in);
    /* The stream's first record is the root (the #document node the
     * serializer emitted from serialize_rec) — load it as-is; no extra
     * synthetic wrapper (would double the root). */
    NbNode *root = load_node(in, &cnt, &err);
    if (err || !root) { if (root) nb_node_free(root); return NULL; }
    return root;
}

const char *nb_attr_get_len(const NbNode *n, const char *name, size_t *out_len) {
    if (out_len) *out_len = 0;
    if (!n || !n->attrs || !name) return "";
    size_t nlen=strlen(name);
    const char *p=n->attrs;
    const char *end = n->attrs + (n->attrs_len ? n->attrs_len : strlen(n->attrs));
    while (p < end && *p) {
        while (p < end && *p && isspace((unsigned char)*p)) p++;
        if (p >= end) break;
        const char *ks=p;
        while (p < end && *p && !isspace((unsigned char)*p) && *p!='=' && *p!='>') p++;
        size_t kl=(size_t)(p-ks);
        if (kl==0) { if (p < end) p++; continue; }
        if (p < end && *p=='=') {
            p++;
            while (p < end && *p && isspace((unsigned char)*p)) p++;
            char qc=0;
            if (p < end && (*p=='"'||*p=='\'')) { qc=*p; p++; }
            const char *vs=p;
            if (qc) { while (p < end && *p!=qc) p++; }
            else    { while (p < end && *p && !isspace((unsigned char)*p)) p++; }
            size_t vl=(size_t)(p-vs);
            if (qc && p < end && *p) p++;
            if (kl==nlen && !strncasecmp(ks,name,nlen)) {
                static char dec[4096];
                char vbuf[4096]; size_t vc=vl<4095?vl:4095; memcpy(vbuf,vs,vc); vbuf[vc]=0;
                size_t dl = nb_decode_entities(vbuf, vc, dec, 1);
                if (dl >= sizeof(dec)) dl = sizeof(dec)-1;
                dec[dl] = 0;
                if (out_len) *out_len = dl;
                return dec;
            }
        } else {
            /* bare attribute: value is empty */
            if (kl==nlen && !strncasecmp(ks,name,nlen)) {
                static char empty[1] = "";
                if (out_len) *out_len = 0;
                return empty;
            }
        }
    }
    if (out_len) *out_len = 0;
    return "";
}

const char *nb_attr_get(const NbNode *n, const char *name) {
    size_t len = 0;
    const char *v = nb_attr_get_len(n, name, &len);
    /* C-string callers: if embedded NUL present, return a sanitized copy with %00 */
    for (size_t i = 0; i < len; i++) {
        if (v[i] == '\0') {
            static char enc[8192];
            size_t j = 0;
            for (size_t k = 0; k < len && j + 4 < sizeof(enc); k++) {
                unsigned char c = (unsigned char)v[k];
                if (c == 0) { enc[j++]='%'; enc[j++]='0'; enc[j++]='0'; }
                else enc[j++] = (char)c;
            }
            enc[j] = 0;
            return enc;
        }
    }
    return v;
}

/* Presence test for a bare (valueless) attribute. nb_attr_get() cannot answer
 * these: for `<option selected>` the raw blob holds `selected` with no `=`,
 * so the value scan never fires and it returns "". An empty string from
 * nb_attr_get() therefore means "absent OR present-but-empty", and for
 * boolean attributes (`selected`, `checked`, `disabled`, `multiple`, ...)
 * only presence carries the meaning. Walks the same key scan as above and
 * stops at the key, so `value="selected"` is NOT mistaken for the attribute. */
int nb_attr_has(const NbNode *n, const char *name) {
    if (!n || !n->attrs || !name) return 0;
    size_t nlen = strlen(name);
    const char *p = n->attrs;
    const char *end = n->attrs + (n->attrs_len ? n->attrs_len : strlen(n->attrs));
    while (p < end && *p) {
        while (p < end && *p && isspace((unsigned char)*p)) p++;
        if (p >= end) break;
        const char *ks = p;
        while (p < end && *p && !isspace((unsigned char)*p) && *p!='=' && *p!='>') p++;
        size_t kl = (size_t)(p - ks);
        if (kl == 0) { if (p < end) p++; continue; }
        if (kl == nlen && !strncasecmp(ks, name, nlen)) return 1;
        if (p < end && *p == '=') {           /* skip the value so it cannot match a key */
            p++;
            while (p < end && *p && isspace((unsigned char)*p)) p++;
            char qc = 0;
            if (p < end && (*p=='"' || *p=='\'')) { qc = *p; p++; }
            if (qc) { while (p < end && *p != qc) p++; if (p < end && *p) p++; }
            else    { while (p < end && *p && !isspace((unsigned char)*p)) p++; }
        }
    }
    return 0;
}

void nb_node_free(NbNode *root) {
    if (!root) return;
    NbNode *c=root->first_child;
    while (c) {
        NbNode *nx=c->next_sibling;
        nb_node_free(c);
        c=nx;
    }
    free(root->tag); free(root->id); free(root->cls); free(root->attrs); free(root->text);
    free(root->ns); free(root->local_name); free(root->qname); free(root->ns_attrs);
    free(root);
}

static long count_rec(const NbNode *n) {
    long c=1;
    for (const NbNode *x=n->first_child; x; x=x->next_sibling) c+=count_rec(x);
    return c;
}
long nb_count(const NbNode *root) {
    return root ? count_rec(root) : 0;
}
