#include "nb_css.h"

#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static char *strndup_local(const char *s, size_t n) {
    char *d = (char *)malloc(n + 1);
    if (!d) return NULL;
    memcpy(d, s, n);
    d[n] = 0;
    return d;
}

static int is_ws(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
}

static void parse_font_face_block(const char *block, NbCss *css);

/* Strip C-style comments in place (they can hide braces/selectors). */
static void strip_comments(char *s) {
    char *w = s, *r = s;
    while (*r) {
        if (r[0] == '/' && r[1] == '*') {
            r += 2;
            while (*r && !(r[0] == '*' && r[1] == '/')) r++;
            if (*r) r += 2;
            continue;
        }
        *w++ = *r++;
    }
    *w = 0;
}

/* Consume a balanced { ... } block whose `{` is at p; returns the position
 * just past the matching `}` (or end if unterminated). Quotes respected. */
/* Find the matching '}' for a block whose '{' was just consumed.
 *
 * Returns NULL when the block is UNTERMINATED. It used to return `end` for
 * that, which is indistinguishable from the legitimate case where the closing
 * brace is the very last character of the stylesheet - and the rule loop
 * treats "close == end" as unterminated and breaks. Measured: a sheet whose
 * final character is '}' silently loses its LAST rule (a one-rule sheet parses
 * to ZERO rules). Only "ran off the end without closing" may mean unterminated.
 */
static const char *skip_block(const char *p, const char *end) {
    int depth = 1;
    while (p < end) {
        char c = *p;
        if (c == '"' || c == '\'') {
            char q = c;
            p++;
            while (p < end && *p != q) {
                if (*p == '\\' && p + 1 < end) p++;
                p++;
            }
            if (p < end) p++;
            continue;
        }
        if (c == '{') depth++;
        else if (c == '}') {
            depth--;
            if (depth == 0) return p + 1;
        }
        p++;
    }
    return NULL;   /* ran off the end: genuinely unterminated */
}

static int is_token_char(char c) {
    return isalnum((unsigned char)c) || c == '_' || c == '-' || c == '.' || c == '#';
}

static int match_part(const NbNode *el, const char *part, size_t len);
static int match_compound(const NbNode *el, const char *tok);

/* :has(<selector-list>) relative match: any descendant of el matches any
 * comma part (descendant combinator only - child/sibling relative
 * selectors starting with combinators are tolerated as descendants,
 * which is the common ":has(> .x)" shape). The argument may itself
 * contain :where()/:has() (recursion through match_part). */
static int nb_has_descendant(const NbNode *el, const char *arg, size_t len) {
    if (!el || !arg) return 0;
    /* walk descendants (DFS) */
    const NbNode *stack[512];
    int sp = 0;
    for (const NbNode *c = el->first_child; c && sp < 512; c = c->next_sibling) stack[sp++] = c;
    while (sp > 0) {
        const NbNode *n = stack[--sp];
        /* try each comma part of the argument */
        size_t j = 0;
        while (j < len) {
            while (j < len && is_ws(arg[j])) j++;
            if (j >= len) break;
            const char *part = arg + j;
            size_t start = j;
            int depth = 0;
            while (j < len) {
                if (arg[j] == '(') depth++;
                else if (arg[j] == ')') depth--;
                else if (arg[j] == ',' && depth == 0) break;
                j++;
            }
            size_t pl = j - start;
            while (pl && is_ws(part[pl - 1])) pl--;
            if (pl > 0 && match_part(n, part, pl)) return 1;
            if (j < len && arg[j] == ',') j++;
        }
        for (const NbNode *c = n->first_child; c && sp < 512; c = c->next_sibling) stack[sp++] = c;
    }
    return 0;
}

/* Match one sanitized compound (e.g. "span.wide#hero", ".a.b", "#x", "*")
 * against an element. Pseudo-classes/attribute brackets are stripped by
 * the caller; we never see ':'/'['. Returns 1 on match. */
static int match_compound(const NbNode *el, const char *tok) {
    if (!tok || !*tok || !el) return 0;
    /* Functional pseudos first (2026-12-10): :where(<sel>) contributes its
       inner selector as if written inline (zero specificity handled by the
       specificity counter treating ":where" as a pseudo with no weight);
       :has(<sel>) requires a matching descendant. The compound may carry
       other simple selectors around them ("div:where(.x):has(.y)"): strip
       each functional pseudo we understand, check :has, then fall through
       to the plain compound match on what remains. */
    {
        char work[512];
        size_t wl = strlen(tok);
        if (wl >= sizeof(work)) wl = sizeof(work) - 1;
        memcpy(work, tok, wl); work[wl] = 0;
        int changed = 1, guard = 0;
        while (changed && guard++ < 8) {
            changed = 0;
            for (size_t i = 0; work[i]; i++) {
                int is_where = !strncasecmp(work + i, ":where(", 7);
                int is_has = !strncasecmp(work + i, ":has(", 5);
                if (!is_where && !is_has) continue;
                size_t oplen = is_where ? 7 : 5;
                size_t argst = i + oplen;
                int depth = 1; size_t j = argst;
                while (work[j] && depth) {
                    if (work[j] == '(') depth++;
                    else if (work[j] == ')') { depth--; if (!depth) break; }
                    if (depth) j++;
                }
                if (work[j] != ')') break;
                if (is_where) {
                    /* replace ":where(X)" with X */
                    char nb2[512];
                    size_t o = 0;
                    for (size_t k = 0; k < i && o < sizeof(nb2) - 1; k++) nb2[o++] = work[k];
                    for (size_t k = argst; k < j && o < sizeof(nb2) - 1; k++) nb2[o++] = work[k];
                    for (size_t k = j + 1; work[k] && o < sizeof(nb2) - 1; k++) nb2[o++] = work[k];
                    nb2[o] = 0;
                    snprintf(work, sizeof(work), "%s", nb2);
                    changed = 1;
                    break;
                } else {
                    if (!nb_has_descendant(el, work + argst, j - argst)) return 0;
                    /* remove the :has(...) span and continue */
                    char nb2[512];
                    size_t o = 0;
                    for (size_t k = 0; k < i && o < sizeof(nb2) - 1; k++) nb2[o++] = work[k];
                    for (size_t k = j + 1; work[k] && o < sizeof(nb2) - 1; k++) nb2[o++] = work[k];
                    nb2[o] = 0;
                    snprintf(work, sizeof(work), "%s", nb2);
                    changed = 1;
                    break;
                }
            }
        }
        if (strcmp(work, tok) != 0) {
            if (!work[0]) return 1;   /* was only pseudos (e.g. :has alone) */
            return match_compound(el, work);   /* strictly shorter than tok, so this ends */
        }
        /* 2026-12-30: a pseudo we cannot evaluate (":hover" inside :where) does not match. It used to recurse on the same string until the
         * stack was gone (case nb_css_where). */
        if (strchr(tok, ':')) return 0;
    }
    char clean[192];
    size_t cl = 0;
    const char *p = tok;
    for (; *p && cl < sizeof(clean) - 1; p++) {
        char c = *p;
        /* keep only chars we can compare (id/class/tag) */
        if (!is_token_char(c)) continue;
        if (c == ':' || c == '[' || c == ']') continue;
        clean[cl++] = c;
    }
    clean[cl] = 0;
    if (cl == 0) return 1;                       /* pseudo/attr-only selector */
    if (cl == 1 && clean[0] == '*') return 1;    /* universal */

    const char *q = clean;
    int fail = 0;
    while (*q && !fail) {
        if (*q == '#') {
            q++;
            const char *v = q;
            while (*q && *q != '.' && *q != '#') q++;
            size_t n = (size_t)(q - v);
            if (!el->id || strlen(el->id) != n || strncmp(el->id, v, n) != 0)
                fail = 1;
        } else if (*q == '.') {
            q++;
            const char *v = q;
            while (*q && *q != '.' && *q != '#') q++;
            size_t n = (size_t)(q - v);
            const char *w = el->cls;
            int found = 0;
            while (w && *w) {
                while (*w && is_ws(*w)) w++;
                if (!*w) break;
                const char *ww = w;
                while (*w && !is_ws(*w)) w++;
                size_t wn = (size_t)(w - ww);
                if (wn == n && strncmp(ww, v, n) == 0) { found = 1; break; }
            }
            if (!found) fail = 1;
        } else {
            const char *v = q;
            while (*q && *q != '.' && *q != '#') q++;
            size_t n = (size_t)(q - v);
            if (!el->tag || strlen(el->tag) != n ||
                strncasecmp(el->tag, v, n) != 0)
                fail = 1;
        }
    }
    return !fail;
}

/* Match one comma-part of a selector against el, honoring combinators
 * (2026-12-10): compounds are parsed left-to-right with the combinator
 * between each pair - whitespace (descendant), '>' (child), '+' (next
 * sibling), '~' (any preceding sibling). Combinator characters inside
 * parentheses belong to the compound (:has(> .x), :where(.a .b)).
 * The last compound must match el; walking right-to-left, '>' requires
 * the immediate parent, ' ' any ancestor, '+'/'~' preceding siblings.
 * Before this, whitespace-only tokenization turned ">" into a token
 * that consumed the parent slot and poisoned the whole match
 * ("#flex > div" never matched - WPT align-content-rounding).
 * A leading combinator (relative selector in :has) is skipped and the
 * first step defaults to descendant, as before. */
static int match_part(const NbNode *el, const char *part, size_t len) {
    const char *comp[16];
    long complen[16];
    char comb[16]; /* comb[k] joins compound k to k+1 */
    int ncomp = 0;
    size_t i = 0;
    char pending = ' ';
    while (i < len) {
        while (i < len && is_ws(part[i])) i++;
        if (i >= len) break;
        if (part[i] == '>' || part[i] == '+' || part[i] == '~') {
            if (ncomp > 0) pending = part[i];
            i++;
            continue;
        }
        size_t start = i;
        int depth = 0;
        while (i < len) {
            char c = part[i];
            if (c == '(') depth++;
            else if (c == ')' && depth > 0) depth--;
            else if (depth == 0 && (is_ws(c) || c == '>' || c == '+' || c == '~')) break;
            i++;
        }
        if (ncomp > 0 && ncomp <= 16) comb[ncomp - 1] = pending;
        if (ncomp < 16) { comp[ncomp] = part + start; complen[ncomp] = (long)(i - start); }
        ncomp++;
        pending = ' ';
    }
    if (ncomp == 0 || ncomp > 16) return 0;

    char tbuf[512];
    const NbNode *node = el;
    for (int k = ncomp - 1; k >= 0; k--) {
        long tn = complen[k] < (long)sizeof(tbuf) - 1 ? complen[k] : (long)sizeof(tbuf) - 1;
        memcpy(tbuf, comp[k], (size_t)tn);
        tbuf[tn] = 0;
        if (k == ncomp - 1) {
            if (!match_compound(node, tbuf)) return 0;
            continue;
        }
        char c = comb[k];
        if (c == '>') {
            node = node ? node->parent : NULL;
            if (!node || !match_compound(node, tbuf)) return 0;
        } else if (c == '+' || c == '~') {
            const NbNode *found = NULL;
            if (node && node->parent) {
                const NbNode *prev = NULL;
                for (const NbNode *s = node->parent->first_child; s && s != node; s = s->next_sibling) {
                    if (!s->tag) continue;
                    if (c == '~' && match_compound(s, tbuf)) found = s;
                    prev = s;
                }
                if (c == '+') found = (prev && match_compound(prev, tbuf)) ? prev : NULL;
            }
            if (!found) return 0;
            node = found;
        } else { /* descendant */
            const NbNode *anc = node ? node->parent : NULL;
            int ok = 0;
            while (anc) {
                if (match_compound(anc, tbuf)) { ok = 1; break; }
                anc = anc->parent;
            }
            if (!ok) return 0;
            node = anc;
        }
    }
    return 1;
}

typedef struct { int n_id, n_cls, n_type; } SelInfo;

/* Specificity: max (id, class, type) triple across the comma parts. */
/* Specificity triple, MAXed over the comma list (CSS takes the max over a
 * selector list, not the sum).
 *
 * The TYPE counter used to count every alphabetic character in the selector,
 * so a class NAME contributed its own length: `.narrow` scored n_type=6 and
 * `.wide` scored 4. Two equally-specific class rules then compared by name
 * LENGTH, and the longer name won wherever it sat in the sheet - so a later,
 * equally-specific override (an @media branch, most visibly) silently lost.
 * Measured before this fix, element carrying both classes:
 *     ".aa { display: block; } .xx { display: none; }"  -> block   (later rule lost)
 *     ".aaaaaa { display: block; } .xx { display: none; }" -> ``   (longer name won)
 *
 * A type selector is now counted only where one can legally begin: the first
 * identifier of a compound (start of a selector, or after a combinator), and
 * not after '.', '#', ':' or '*'. So `.cls` scores (0,1,0) and `p.cls` (0,1,1),
 * which is what CSS says. */
static void specificity(const char *sel, size_t len, SelInfo *out) {
    out->n_id = out->n_cls = out->n_type = 0;
    size_t i = 0;
    while (i < len) {
        size_t j = i;
        while (j < len && sel[j] != ',') j++;
        SelInfo p = {0, 0, 0};
        int type_start = 1;              /* a tag name may begin here */
        for (size_t k = i; k < j; k++) {
            char c = sel[k];
            if (c == '#') { p.n_id++; type_start = 0; }
            else if (c == '.' || c == '[') { p.n_cls++; type_start = 0; }
            else if (c == ':' || c == '*') { type_start = 0; }  /* pseudo/element: not a type */
            else if (is_ws(c) || c == '>' || c == '+' || c == '~') type_start = 1;
            else if (isalpha((unsigned char)c)) {
                if (type_start) { p.n_type++; type_start = 0; }  /* first char only */
            } else {
                type_start = 0;
            }
        }
        if (p.n_id > out->n_id) out->n_id = p.n_id;
        if (p.n_cls > out->n_cls) out->n_cls = p.n_cls;
        if (p.n_type > out->n_type) out->n_type = p.n_type;
        i = (j < len) ? j + 1 : j;
    }
}

/* ---- @media prelude evaluation (G2.5, 2026-11-04) ----
 *
 * WHY THIS EXISTS: nb_css_parse() used to skip every @media block wholesale,
 * on the stated ground that "the engine has no viewport, so a media query can
 * never fire" (nb_css.h). The worker does have one - LOAD carries the pane's
 * content width and window.innerWidth is exported from the same value - so a
 * page whose layout switches at a breakpoint could never switch here.
 *
 * The grammar below is deliberately the subset real pages write, and anything
 * outside it makes the query NOT match. That direction is chosen on purpose:
 * a block we skip is a missing nicety, while a block that fires wrongly
 * changes the layout of a page that expected the other branch. */

/* Length value in CSS px: "767px", "48em", "768" (bare = px). -1 = not
 * understood, which the caller turns into "no match". */
static int media_px(const char *p, size_t n) {
    while (n && is_ws(*p)) { p++; n--; }
    while (n && is_ws(p[n - 1])) n--;
    if (!n || n >= 32) return -1;
    char buf[32];
    memcpy(buf, p, n);
    buf[n] = 0;
    char *end = NULL;
    long v = strtol(buf, &end, 10);
    if (end == buf) return -1;
    while (*end && is_ws(*end)) end++;
    if (*end == 0) return (int)v;                       /* bare number: px */
    if (strcasecmp(end, "px") == 0) return (int)v;
    if (strcasecmp(end, "em") == 0 || strcasecmp(end, "rem") == 0)
        return (int)(v * 16);                           /* 16px root, as everywhere else here */
    return -1;
}

/* One comma-separated query, no top-level commas in `q`. */
static int media_query_matches(const char *q, size_t qlen, int vp) {
    const char *p = q, *end = q + qlen;
    int saw_any = 0;
    while (p < end) {
        while (p < end && is_ws(*p)) p++;
        if (p >= end) break;
        if (*p == '(') {
            const char *cl = p + 1;
            while (cl < end && *cl != ')') cl++;
            if (cl >= end) return 0;                    /* unterminated */
            const char *colon = p + 1;
            while (colon < cl && *colon != ':') colon++;
            if (colon >= cl) return 0;                  /* no value: not understood */
            const char *fn = p + 1;
            size_t fnl = (size_t)(colon - fn);
            while (fnl && is_ws(*fn)) { fn++; fnl--; }
            while (fnl && is_ws(fn[fnl - 1])) fnl--;
            int val = media_px(colon + 1, (size_t)(cl - colon - 1));
            if (val < 0) return 0;
            saw_any = 1;
            if (fnl == 9 && strncasecmp(fn, "min-width", 9) == 0) {
                if (!(vp >= val)) return 0;
            } else if (fnl == 9 && strncasecmp(fn, "max-width", 9) == 0) {
                if (!(vp <= val)) return 0;
            } else if (fnl == 5 && strncasecmp(fn, "width", 5) == 0) {
                if (vp != val) return 0;
            } else {
                return 0;                               /* a feature we cannot answer */
            }
            p = cl + 1;
        } else {
            const char *w = p;
            while (p < end && !is_ws(*p) && *p != '(' && *p != ',') p++;
            size_t wl = (size_t)(p - w);
            if (wl == 3 && strncasecmp(w, "and", 3) == 0) continue;
            if (wl == 4 && strncasecmp(w, "only", 4) == 0) continue;   /* legacy no-op */
            if (wl == 3 && strncasecmp(w, "all", 3) == 0) { saw_any = 1; continue; }
            if (wl == 6 && strncasecmp(w, "screen", 6) == 0) { saw_any = 1; continue; }
            /* print / speech / anything else - and `not`, which we cannot
             * honestly evaluate. */
            return 0;
        }
    }
    /* A prelude that named nothing we understand cannot fire. */
    return saw_any;
}

/* The whole prelude: top-level commas are OR. Commas inside parens do not
 * split (no supported condition contains one, but the scan stays honest). */
static int media_prelude_matches(const char *pre, size_t plen, int vp) {
    const char *p = pre, *end = pre + plen;
    const char *part = p;
    int depth = 0;
    for (; p < end; p++) {
        /* Track paren depth so a comma INSIDE a condition cannot split, and
         * -- the mistake this loop was written wrong with first -- never fall
         * through to the split for a paren: splitting on '(' turned
         * "(max-width: 767px)" into " " and "max-width: 767px", neither of
         * which is a query, so every @media block silently declined to match.
         * A matcher that can only say NO looks exactly like a viewport that
         * is never set. */
        if (*p == '(') { depth++; continue; }
        if (*p == ')') { if (depth > 0) depth--; continue; }
        if (*p != ',' || depth > 0) continue;
        if (media_query_matches(part, (size_t)(p - part), vp)) return 1;
        part = p + 1;
    }
    return media_query_matches(part, (size_t)(end - part), vp);
}

/* The parse loop, factored out so a MATCHING @media body can be parsed into
 * the same NbCss recursively (and in place, preserving source order). */
static void css_parse_text(NbCss *css, const char *s, size_t slen) {
    size_t i = 0;
    while (i < slen) {
        const char *head = s + i;
        const char *lb = head;
        while (lb < s + slen && *lb != '{' && *lb != ';') lb++;
        if (lb >= s + slen) break;
        if (*lb == ';') {                          /* @import etc.: skip */
            i = (size_t)(lb - s) + 1;
            continue;
        }
        const char *hstart = head;
        while (hstart < lb && is_ws(*hstart)) hstart++;
        if (hstart < lb && *hstart == '@') {       /* @-rules */
            const char *at_name = hstart + 1;
            while (at_name < lb && is_ws(*at_name)) at_name++;
            if (strncasecmp(at_name, "font-face", 9) == 0) {
                /* @font-face rule: parse descriptors */
                const char *after = skip_block(lb + 1, s + slen);
                if (!after) after = s + slen;
                size_t block_len = (size_t)(after - lb - 2); /* exclude { } */
                if (block_len > 0) {
                    char *block = malloc(block_len + 1);
                    if (block) {
                        memcpy(block, lb + 1, block_len);
                        block[block_len] = 0;
                        parse_font_face_block(block, css);
                        free(block);
                    }
                }
                i = (size_t)(after - s);
                continue;
            }
            if (strncasecmp(at_name, "media", 5) == 0) {
                /* @media prelude (min-width: N) ... { rules }. Evaluate the
                 * query against the viewport this sheet was parsed for; on a
                 * match parse the body as nested CSS so its rules land in
                 * this same list, in source order. viewport_px == 0 means no
                 * viewport is known: skip, exactly as before. */
                const char *after = skip_block(lb + 1, s + slen);
                if (!after) after = s + slen;
                if (css->viewport_px > 0) {
                    const char *pre = at_name + 5;
                    size_t plen = (size_t)(lb - pre);
                    if (media_prelude_matches(pre, plen, css->viewport_px)) {
                        size_t blen = (size_t)(after - lb - 2);
                        if (blen > 0) {
                            char *body = malloc(blen + 1);
                            if (body) {
                                memcpy(body, lb + 1, blen);
                                body[blen] = 0;
                                css_parse_text(css, body, blen);
                                free(body);
                            }
                        }
                    }
                }
                i = (size_t)(after - s);
                continue;
            }
            /* @keyframes/@supports: skip body */
            const char *after = skip_block(lb + 1, s + slen);
            if (!after) after = s + slen;
            i = (size_t)(after - s);
            continue;
        }
        const char *in = lb + 1;
        const char *close = skip_block(in, s + slen);
        /* NULL, not `close == end`: a block whose closing brace is the last
         * character of the sheet ends AT end, which is a complete rule, not
         * an unterminated one. Conflating them silently dropped the final
         * rule of any stylesheet that does not end with whitespace. */
        if (!close) break;                         /* unterminated: stop */
        size_t hl = (size_t)(lb - hstart);         /* selector length */
        size_t dl = (size_t)(close - in - 1);      /* decl block length */
        if (hl == 0 || dl == 0) {
            i = (size_t)(close - s);
            continue;
        }
        if (css->nr == css->cap) {
            size_t nc = css->cap ? css->cap * 2 : 16;
            NbCssRule *rr = (NbCssRule *)realloc(css->r, nc * sizeof(NbCssRule));
            if (!rr) break;
            css->r = rr;
            css->cap = nc;
        }
        NbCssRule *rule = &css->r[css->nr];
        memset(rule, 0, sizeof(*rule));
        rule->selector = strndup_local(hstart, hl);
        rule->decls = strndup_local(in, dl);
        if (rule->decls && strstr(rule->decls, "!important")) rule->imp = 1;
        SelInfo si;
        specificity(hstart, hl, &si);
        rule->n_id = si.n_id; rule->n_cls = si.n_cls; rule->n_type = si.n_type;
        css->nr++;
        i = (size_t)(close - s);
    }
}

/* nb_css_parse() and nb_css_parse_vp() differ ONLY in the viewport the sheet
 * is evaluated for; everything else (comment stripping, the loop, @font-face)
 * is shared so the two can never drift. */
static NbCss *nb_css_parse_common(const char *text, size_t len, int viewport_px) {
    NbCss *css = (NbCss *)calloc(1, sizeof(NbCss));
    if (!css) return NULL;
    css->viewport_px = (viewport_px > 0) ? viewport_px : 0;
    if (!text || len == 0) return css;

    char *s = strndup_local(text, len);
    if (!s) return css;
    strip_comments(s);

    css_parse_text(css, s, strlen(s));
    free(s);
    return css;
}

NbCss *nb_css_parse(const char *text, size_t len) {
    return nb_css_parse_common(text, len, 0);
}

NbCss *nb_css_parse_vp(const char *text, size_t len, int viewport_px) {
    return nb_css_parse_common(text, len, viewport_px);
}


/* Parse @font-face descriptor block and store in css->font_faces */
static void parse_font_face_block(const char *block, NbCss *css) {
    if (css->font_face_count >= 8) return;
    int weight = 0, style = 0;
    char src[256] = {0};
    char family[64] = {0};
    const char *p = block;
    while (*p) {
        while (*p && is_ws(*p)) p++;
        if (!*p) break;
        const char *key = p;
        while (*p && *p != ':') p++;
        if (!*p) break;
        size_t kl = (size_t)(p - key);
        char key_buf[32];
        if (kl >= sizeof(key_buf)) kl = sizeof(key_buf) - 1;
        for (size_t k = 0; k < kl; k++) key_buf[k] = (char)tolower((unsigned char)key[k]);
        key_buf[kl] = 0;
        p++;
        while (*p && is_ws(*p)) p++;
        const char *val = p;
        while (*p && *p != ';') p++;
        size_t vl = (size_t)(p - val);
        char val_buf[256];
        if (vl >= sizeof(val_buf)) vl = sizeof(val_buf) - 1;
        for (size_t v = 0; v < vl; v++) val_buf[v] = val[v];
        val_buf[vl] = 0;
        if (p && *p == ';') p++;
        if (strcasecmp(key_buf, "font-family") == 0) {
            char *q = val_buf;
            if (*q == '"' || *q == '\'') { q++; }
            char *end = val_buf + strlen(val_buf) - 1;
            if (end > val_buf && (*end == '"' || *end == '\'')) *end = 0;
            if (*val_buf == '"' || *val_buf == '\'') memmove(val_buf, val_buf + 1, strlen(val_buf));
            strncpy(family, val_buf, 63);
        } else if (strcasecmp(key_buf, "src") == 0) {
            strncpy(src, val_buf, 255);
        } else if (strcasecmp(key_buf, "font-weight") == 0) {
            if (strcasecmp(val_buf, "bold") == 0) weight = 700;
            else if (strcasecmp(val_buf, "normal") == 0) weight = 400;
            else {
                char *ep = NULL;
                long w = strtol(val_buf, &ep, 10);
                if (ep && ep != val_buf && *ep == 0) weight = (int)w;
            }
        } else if (strcasecmp(key_buf, "font-style") == 0) {
            if (strcasecmp(val_buf, "italic") == 0) style = 1;
            else if (strcasecmp(val_buf, "oblique") == 0) style = 2;
        }
    }
    if (family[0] && src[0] && css->font_face_count < 8) {
        int idx = css->font_face_count;
        strncpy(css->font_faces[idx].font_family, family, 63);
        strncpy(css->font_faces[idx].src, src, 255);
        css->font_faces[idx].font_weight = weight ? weight : 400;
        css->font_faces[idx].font_style = style;
        css->font_face_count++;
    }
}

/* ----------------------- cascade ----------------------- */

/* ======================================================================
 * THE RECOGNIZED PROPERTY LIST - and the contract around it.
 *
 * This module is deliberately NOT a full CSS engine. The table below is
 * the COMPLETE set of properties the engine resolves; anything NOT
 * listed is silently dropped, by design. The failing shape to avoid is
 * a rule that is half-applied, and this module refuses to become that.
 *
 * THE RULE (do not break it): every property the page projection reads
 * for layout MUST be resolved here - otherwise a real page changes
 * behaviour the moment one is missing, with no error anywhere. The set
 * below is the one G2.1-G2.5 are built on. Adding a property means
 * touching ALL THREE together:
 *   1. NbCssStyle (nb_css.h) - the resolved-style fields, and
 *   2. apply_decl() below - how the declaration maps onto them, and
 *   3. ops/nb_js_worker.c - ONLY if the projection should act on it.
 * Then extend tests/nb_css_props_test.sh, which asserts every property
 * below end-to-end through nb_css_resolve().
 *
 * RESOLVED AND CONSUMED BY THE LAYOUT / PROJECTION
 *   display               - none/hidden/flex/grid/block/... ; flex =>
 *                          display_flex=1, grid => display_flex=2
 *   visibility            - hidden (self or any ancestor => hidden walk)
 *   opacity               - stored as the normalized string
 *   width, height         - px and bare numbers only
 *   padding, padding-top, padding-bottom
 *                         - shorthand expands 1-4 values (all/tb-lr/t-lr-b/trbl)
 *   margin, margin-top, margin-bottom
 *                         - shorthand expands 1-4 values (all/tb-lr/t-lr-b/trbl)
 *   position              - absolute | fixed (others => 0=static/relative)
 *   top, left             - px, signed
 *   flex-direction        - row | column (CSS default is row)
 *   flex-grow             - number weight for remaining main-axis space
 *   grid-template-columns - tracks in px or fr (repeat(N,1fr) expands)
 *
 * RESOLVED FOR getComputedStyle ONLY (never feeds layout)
 *   font-family           - @font-face resolution + computed style
 *
 * PARSED BUT UNREAD BY THE CURRENT LAYOUT (mirrors khtpm_css_parser.h
 * exactly; carried so the two engines cannot drift apart in shape -
 * CENTROID_GOLD_STD §1a. No consumer yet, do not document as behaviour)
 *   z-index
 *
 * NOT RECOGNIZED AT ALL (silently dropped, deliberately - add one only
 * with the layout-side change that gives it meaning, never "for
 * completeness"):
 *   padding-left, padding-right, margin-left, margin-right
 *                         - the engine's box model is VERTICAL only
 *   gap, justify-content, align-items, align-self,
 *   flex-wrap, flex-basis, flex-shrink, order
 *                         - no flex alignment/wrapping axis exists yet
 *   box-sizing, border*, background*, color
 *   font-size, line-height, text-align, letter-spacing,
 *   src, font-weight, font-style
 *                         - these three are @font-face-only (parsed by
 *                         parse_font_face_block()); as declarations they
 *                         carry no computed meaning and are dropped like
 *                         any other unlisted property, on purpose - no
 *                         half-applied rules.
 *   min-width, min/max-height, overflow
 *   (max-width IS modeled since 2026-12-10: parsed into
 *    NbCssStyle.max_width and clamped in nb_box_w - WPT
 *    align-content-horiz-001b sizes its container by max-width.)
 *
 * @font-face: font-family, src, font-weight, font-style (up to 8 faces;
 * not declarations - parsed by their own block, not the table above).
 *
 * @media prelude grammar (not a property): only | all | screen,
 * optional 'and' clauses, (min-width|max-width|width: N) with
 * N in px/em/rem (1em = 16px), top-level commas act as OR. Anything
 * else (print, orientation, prefers-*, 'not') does NOT match - a rule
 * that never fires is a missing nicety, a rule that fires wrongly
 * changes layout. Nested @media evaluates recursively in source order.
 * A sheet parsed with viewport_px <= 0 skips every @media block.
 *
 * Tests: tests/nb_css_props_test.sh links this file directly and asserts
 * every property above lands in NbCssStyle with the expected value; the
 * G2.x suites (flex/grid/geometry/@media) gate the layout consequences.
 * ====================================================================== */
enum { PD_DISPLAY = 0, PD_VIS, PD_OP, PD_W, PD_H,
       PD_PAD_TOP, PD_PAD_BOTTOM, PD_MAR_TOP, PD_MAR_BOTTOM,
       PD_PAD_LEFT, PD_MAR_LEFT, PD_MAR_RIGHT,
       PD_FLOAT, PD_FLEX_WRAP, PD_ALIGN_CONTENT,
       PD_FLEX_DIR, PD_FLEX_GROW,
       PD_GRID_TEMPLATE_COLUMNS,
       PD_POSITION, PD_TOP, PD_LEFT, PD_Z_INDEX,
       PD_FONT_FAMILY,
       PD_GRID_AREA, PD_GRID_ROW, PD_GRID_COLUMN,
       PD_GRID_ROW_START, PD_GRID_ROW_END, PD_GRID_COLUMN_START, PD_GRID_COLUMN_END,
       PD_GRID_AUTO_FLOW,
       PD_BG_COLOR,
       PD_MAX_W,
       PD_MIN_H,
       PD_MARGIN_SH, PD_PADDING_SH,
       PD_WRITING_MODE,
       PD_FONT_SIZE,
       PD_COUNT };

static int prop_id(const char *key) {
    if (strcmp(key, "display") == 0) return PD_DISPLAY;
    if (strcmp(key, "visibility") == 0) return PD_VIS;
    if (strcmp(key, "opacity") == 0) return PD_OP;
    if (strcmp(key, "width") == 0) return PD_W;
    if (strcmp(key, "max-width") == 0) return PD_MAX_W;
    if (strcmp(key, "min-height") == 0) return PD_MIN_H;
    if (strcmp(key, "height") == 0) return PD_H;
    if (strcmp(key, "padding") == 0) return PD_PADDING_SH;
    if (strcmp(key, "padding-top") == 0) return PD_PAD_TOP;
    if (strcmp(key, "padding-bottom") == 0) return PD_PAD_BOTTOM;
    if (strcmp(key, "margin") == 0) return PD_MARGIN_SH;
    if (strcmp(key, "margin-top") == 0) return PD_MAR_TOP;
    if (strcmp(key, "margin-bottom") == 0) return PD_MAR_BOTTOM;
    if (strcmp(key, "padding-left") == 0) return PD_PAD_LEFT;
    if (strcmp(key, "margin-left") == 0) return PD_MAR_LEFT;
    if (strcmp(key, "margin-right") == 0) return PD_MAR_RIGHT;
    if (strcmp(key, "float") == 0) return PD_FLOAT;
    if (strcmp(key, "flex-wrap") == 0) return PD_FLEX_WRAP;
    if (strcmp(key, "align-content") == 0) return PD_ALIGN_CONTENT;
    if (strcmp(key, "flex-direction") == 0) return PD_FLEX_DIR;
    if (strcmp(key, "writing-mode") == 0) return PD_WRITING_MODE;
    if (strcmp(key, "flex-grow") == 0) return PD_FLEX_GROW;
    if (strcmp(key, "grid-template-columns") == 0) return PD_GRID_TEMPLATE_COLUMNS;
    if (strcmp(key, "grid-area") == 0) return PD_GRID_AREA;
    if (strcmp(key, "grid-row") == 0) return PD_GRID_ROW;
    if (strcmp(key, "grid-column") == 0) return PD_GRID_COLUMN;
    if (strcmp(key, "grid-row-start") == 0) return PD_GRID_ROW_START;
    if (strcmp(key, "grid-row-end") == 0) return PD_GRID_ROW_END;
    if (strcmp(key, "grid-column-start") == 0) return PD_GRID_COLUMN_START;
    if (strcmp(key, "grid-column-end") == 0) return PD_GRID_COLUMN_END;
    if (strcmp(key, "grid-auto-flow") == 0) return PD_GRID_AUTO_FLOW;
    if (strcmp(key, "background-color") == 0) return PD_BG_COLOR;
    if (strcmp(key, "position") == 0) return PD_POSITION;
    if (strcmp(key, "top") == 0) return PD_TOP;
    if (strcmp(key, "left") == 0) return PD_LEFT;
    if (strcmp(key, "z-index") == 0) return PD_Z_INDEX;
    if (strcmp(key, "font-family") == 0) return PD_FONT_FAMILY;
    if (strcmp(key, "font-size") == 0) return PD_FONT_SIZE;
    /* NB: @font-face's src/font-weight/font-style are NOT handled here.
     * They carry no computed meaning in the declaration table (nothing
     * consumed them), so they are deliberately NOT recognized - a page
     * writing 'font-weight: 700' inside a normal rule gets nothing,
     * exactly like any other property not listed here. @font-face is
     * parsed by parse_font_face_block() instead, which reads src,
     * font-weight and font-style directly. */
    return -1;
}

/* Trim a value string [v, v+vlen) into buf; returns buf. Strips a trailing
 * `!important` (sets important) exactly once. */
static const char *clean_value(const char *v, size_t vlen, char *buf, size_t cap,
                               int *important) {
    const char *s = v;
    size_t n = vlen;
    while (n && is_ws(s[0])) { s++; n--; }
    while (n && is_ws(s[n - 1])) n--;
    if (n > cap - 1) n = cap - 1;
    if (n >= 10 && strncmp(s + n - 10, "!important", 10) == 0) {
        *important = 1;
        n -= 10;
        while (n && is_ws(s[n - 1])) n--;
    }
    memcpy(buf, s, n);
    buf[n] = 0;
    return buf;
}

static void apply_decl(int pid, const char *val, size_t vlen, int important,
                       long long base, NbCssStyle *out, long long *scores) {
    char buf[64];
    int imp = important;
    const char *cv = clean_value(val, vlen, buf, sizeof(buf), &imp);
    if (!cv || !*cv) return;
    long long score = base + (imp ? 3000000000LL : 0);
    if (scores[pid] > score) return;
    /* Numeric length properties share the width/height cascade rule: a
     * later equal-specificity declaration must not overwrite an earlier
     * one (the width/height invariant the G1 CSS tests rely on). */
    if (scores[pid] == score && (pid == PD_W || pid == PD_H ||
        pid == PD_PAD_TOP || pid == PD_PAD_BOTTOM ||
        pid == PD_MAR_TOP || pid == PD_MAR_BOTTOM ||
        pid == PD_FLEX_GROW)) return;

    switch (pid) {
    case PD_DISPLAY:
        /* "none" hides; any other display keyword at a higher-or-equal
         * cascade score *clears* a previously computed none (a later
         * display:block/flex/inline must un-hide). Non-keyword junk is
         * treated as visible (the engine only models "none"). */
        if (strcasecmp(cv, "none") == 0) {
            if (score >= scores[pid]) {
                snprintf(out->display, sizeof(out->display), "none");
                out->has_display_flex = 0;   /* 6.2: none is not flex */
                out->display_flex = 0;       /* keep the typed pair consistent */
                scores[pid] = score;
            }
        } else if (score >= scores[pid]) {
            /* RETAIN the keyword (2026-10-19, burndown 6.1 - "step 0").
             * This used to clear to "", so display:flex, display:block and
             * display:inline all computed to the SAME value and G2.3 could
             * not even see which one a page asked for.
             *
             * Consumers today, checked before touching this:
             *   nb_css.c:445     strcmp(st.display, "none") -> hidden. Still
             *                    exact; only "none" is special there.
             *   nb_js_worker.c:901  getComputedStyle().display, which now
             *                    reports the real keyword instead of "".
             * No C layout code reads this field, and no .js file reads
             * .display, so THIS ALONE CHANGES NO GEOMETRY - it only makes the
             * request visible. The flex row model is a separate change
             * (burndown 6.2-6.3) and its renderer half is a design decision
             * (6.4, do not ship the worker half alone). */
            snprintf(out->display, sizeof(out->display), "%s", cv);
            /* 6.2/6.3: the typed flag layout reads. Set in the SAME
             * score-gated slot as the keyword so it can never disagree
             * with display[16] - a single property, a single decision. */
            if (strcasecmp(cv, "flex") == 0) { out->has_display_flex = 1; out->display_flex = 1; }
            else if (strcasecmp(cv, "grid") == 0) { out->has_display_flex = 1; out->display_flex = 2; }
            else { out->has_display_flex = 0; out->display_flex = 0; }
            scores[pid] = score;
        }
        break;
    case PD_VIS:
        if (strcasecmp(cv, "hidden") == 0 || strcasecmp(cv, "collapse") == 0) {
            if (score >= scores[pid]) {
                snprintf(out->visibility, sizeof(out->visibility), "%s", cv);
                scores[pid] = score;
            }
        } else if (score >= scores[pid]) {
            out->visibility[0] = 0;
            scores[pid] = score;
        }
        break;
    case PD_OP: {
        char *ep = NULL;
        double dv = strtod(cv, &ep);
        if (ep && ep != cv && *ep == 0 && dv >= 0.0 && dv <= 1.0) {
            if (score >= scores[pid]) {
                snprintf(out->opacity, sizeof(out->opacity), "%g", dv);
                scores[pid] = score;
            }
        }
        break;
    }
    case PD_FLEX_DIR:
        /* 6.2/6.3: only the two real keywords. No keyword stored means
         * flex-direction is UNSET, and CSS's default for it is ROW - so
         * layout treats has_flex_direction==0 as a row, not a column.
         * Getting that backwards kept nb_flex_test.sh red with a bare
         * `display:flex` fixture, whose whole point is the default. */
        if (score >= scores[pid]) {
            if (strcasecmp(cv, "row") == 0) {
                out->has_flex_direction = 1; out->flex_row = 1;
            } else if (strcasecmp(cv, "column") == 0) {
                out->has_flex_direction = 1; out->flex_row = 0;
            } else {
                break;
            }
            scores[pid] = score;
        }
        break;
    case PD_FLEX_GROW: {
        /* 6.2/6.3: non-negative unitless number, per CSS. */
        char tmp[64];
        int i2 = 0;
        const char *v2 = clean_value(val, vlen, tmp, sizeof(tmp), &i2);
        char *ep = NULL;
        double dv = strtod(v2, &ep);
        while (ep && is_ws(*ep)) ep++;
        if (ep && ep != v2 && *ep == 0 && dv >= 0.0) {
            if (score >= scores[pid]) {
                out->flex_grow = dv; out->has_flex_grow = 1;
                scores[pid] = score;
            }
        }
        break;
    }
    case PD_GRID_TEMPLATE_COLUMNS: {
        char tmp[512];
        int i2 = 0;
        const char *v2 = clean_value(val, vlen, tmp, sizeof(tmp), &i2);
        if (score >= scores[pid]) {
            out->has_grid_template_columns = 1;
            char buf[512];
            strncpy(buf, v2, 511); buf[511] = 0;
            char *r = strstr(buf, "repeat(");
            if (r) {
                r += 7;
                int N = atoi(r);
                if (N < 0) N = 0;
                if (N > 8) N = 8;
                out->grid_cols = N;
                for (int i = 0; i < N && i < 8; i++) out->grid_col_w[i] = 0;
            } else {
                char *tok = strtok(buf, " ,");
                int N = 0;
                while (tok && N < 8) {
                    if (strstr(tok, "fr") || strcasecmp(tok, "auto") == 0 || strstr(tok, "minmax")) {
                        out->grid_col_w[N] = 0; N++; tok = strtok(NULL, " ,"); continue;
                    }
                    if (strstr(tok, "px")) { out->grid_col_w[N] = atoi(tok); N++; tok = strtok(NULL, " ,"); continue; }
                    if (isdigit((unsigned char)*tok) || (*tok=='-' && isdigit((unsigned char)tok[1]))) { out->grid_col_w[N] = atoi(tok); N++; tok = strtok(NULL, " ,"); continue; }
                    out->grid_col_w[N] = 0; N++;
                    tok = strtok(NULL, " ,");
                }
                out->grid_cols = N;
            }
            scores[pid] = score;
        }
        break;
    }
    case PD_FLOAT:
        if (score >= scores[pid]) {
            out->has_float_left = !strcasecmp(cv, "left") ? 1 : 0;
            scores[pid] = score;
        }
        break;
    case PD_FLEX_WRAP:
        if (score >= scores[pid]) {
            out->has_flex_wrap = !strcasecmp(cv, "wrap") || !strcasecmp(cv, "wrap-reverse") ? 1 : 0;
            out->flex_wrap_reverse = !strcasecmp(cv, "wrap-reverse") ? 1 : 0;
            scores[pid] = score;
        }
        break;
    case PD_ALIGN_CONTENT:
        if (score >= scores[pid]) {
            if (!strcasecmp(cv, "flex-start")) out->align_content = 1;
            else if (!strcasecmp(cv, "flex-end")) out->align_content = 2;
            else if (!strcasecmp(cv, "start")) out->align_content = 7;  /* logical: NOT flipped by wrap-reverse */
            else if (!strcasecmp(cv, "end")) out->align_content = 8;
            else if (!strcasecmp(cv, "center")) out->align_content = 3;
            else if (!strcasecmp(cv, "space-between")) out->align_content = 4;
            else if (!strcasecmp(cv, "space-around")) out->align_content = 5;
            else if (!strcasecmp(cv, "space-evenly")) out->align_content = 6;
            else out->align_content = 0; /* stretch / normal / unknown */
            scores[pid] = score;
        }
        break;
    case PD_W:
    case PD_MAX_W:
    case PD_MIN_H:
    case PD_H:
    case PD_PAD_TOP:
    case PD_PAD_BOTTOM:
    case PD_MAR_TOP:
    case PD_MAR_BOTTOM:
    case PD_PAD_LEFT:
    case PD_MAR_LEFT:
    case PD_FONT_SIZE:
    case PD_MAR_RIGHT: {
        char tmp[64];
        int i2 = 0;
        const char *v2 = clean_value(val, vlen, tmp, sizeof(tmp), &i2);
        char *ep = NULL;
        double dv = strtod(v2, &ep);
        while (ep && is_ws(*ep)) ep++;
        int ok = 0;
        if (ep && ep != v2) {
            if (*ep == 0) ok = 1;                       /* bare number */
            else if (ep[0] == 'p' && ep[1] == 'x' && ep[2] == 0) ok = 1;
            else if (ep[0] == 'p' && ep[1] == 'x' && (ep[2] == 0)) ok = 1;
        }
        if (ok) {
            if (dv < 0) break;
            if (score >= scores[pid]) {
                if (pid == PD_W) { out->width = dv; out->has_width = 1; }
                else if (pid == PD_MAX_W) { out->max_width = dv; out->has_max_width = 1; }
                else if (pid == PD_MIN_H) { out->min_height = dv; out->has_min_height = 1; }
                else if (pid == PD_H) { out->height = dv; out->has_height = 1; }
                else if (pid == PD_PAD_TOP) { out->pad_top = dv; out->has_pad_top = 1; }
                else if (pid == PD_PAD_BOTTOM) { out->pad_bottom = dv; out->has_pad_bottom = 1; }
                else if (pid == PD_MAR_TOP) { out->mar_top = dv; out->has_mar_top = 1; }
                else if (pid == PD_MAR_BOTTOM) { out->mar_bottom = dv; out->has_mar_bottom = 1; }
                else if (pid == PD_FONT_SIZE) { out->font_size = dv; out->has_font_size = 1; }
                else if (pid == PD_PAD_LEFT) { out->pad_left = dv; out->has_pad_left = 1; }
                else if (pid == PD_MAR_LEFT) { out->mar_left = dv; out->has_mar_left = 1; }
                else { out->mar_right = dv; out->has_mar_right = 1; }
                scores[pid] = score;
            }
        }
        break;
    }
    case PD_MARGIN_SH:
    case PD_PADDING_SH: {
        /* Shorthand expansion (2026-12-10): 1-4 values replicate
           [all | tb/lr | t/lr/b | trbl]. Before, only the first
           component landed (top), so margin:10px left bottom/right
           at zero (WPT wrap-002 stretched height 90 instead of 80).
           Cascade: one score slot per shorthand, like the longhands
           it replaced - a shorthand/longhand mix in one rule resolves
           by declaration order only if scores tie-break the same way;
           documented approximation, same as the old first-only rule. */
        char tmp[128];
        int i2 = 0;
        const char *v2 = clean_value(val, vlen, tmp, sizeof(tmp), &i2);
        double vals[4]; int nv = 0;
        const char *p = v2;
        while (*p && nv < 4) {
            while (*p && is_ws(*p)) p++;
            if (!*p) break;
            if (!strncasecmp(p, "auto", 4) && !isalnum((unsigned char)p[4])) { vals[nv++] = 0; p += 4; continue; }
            char *ep = NULL;
            double dv = strtod(p, &ep);
            if (ep == p) break;
            while (ep && is_ws(*ep)) ep++;
            if (*ep == 'p' && ep[1] == 'x') ep += 2;
            /* any other unit (%/em): value ignored as 0, token consumed */
            vals[nv++] = dv;
            p = ep;
        }
        if (nv > 0 && score >= scores[pid]) {
            double t, r, b, l;
            if (nv == 1) { t = r = b = l = vals[0]; }
            else if (nv == 2) { t = b = vals[0]; r = l = vals[1]; }
            else if (nv == 3) { t = vals[0]; r = l = vals[1]; b = vals[2]; }
            else { t = vals[0]; r = vals[1]; b = vals[2]; l = vals[3]; }
            if (pid == PD_MARGIN_SH) {
                out->mar_top = t; out->has_mar_top = 1;
                out->mar_bottom = b; out->has_mar_bottom = 1;
                out->mar_left = l; out->has_mar_left = 1;
                out->mar_right = r; out->has_mar_right = 1;
            } else {
                out->pad_top = t; out->has_pad_top = 1;
                out->pad_bottom = b; out->has_pad_bottom = 1;
                out->pad_left = l; out->has_pad_left = 1;
                out->pad_right = r; out->has_pad_right = 1;
            }
            scores[pid] = score;
        }
        break;
    }
    case PD_WRITING_MODE:
        /* Only the vertical/horizontal axis choice is modeled (it flips
           flex main axis via nb_flex_is_column). vertical-rl's reversed
           cross direction and rotated glyphs are NOT modeled. */
        if (score >= scores[pid]) {
            out->writing_vertical = (!strncasecmp(cv, "vertical", 8)) ? 1 : 0;
            scores[pid] = score;
        }
        break;
    case PD_POSITION:
        if (score >= scores[pid]) {
            if (strcasecmp(cv, "absolute") == 0) {
                out->has_position = 1; out->position_absolute = 1; out->position_fixed = 0;
            } else if (strcasecmp(cv, "fixed") == 0) {
                out->has_position = 1; out->position_absolute = 1; out->position_fixed = 1;
            } else if (strcasecmp(cv, "relative") == 0) {
                /* relative: creates positioning context but stays in flow.
                 * has_position=1, position_absolute=0 marks it as a
                 * positioned ancestor for absolute children. */
                out->has_position = 1; out->position_absolute = 0; out->position_fixed = 0;
            } else {
                /* static/others: no positioning context */
                out->has_position = 0; out->position_absolute = 0; out->position_fixed = 0;
            }
            scores[pid] = score;
        }
        break;
    case PD_TOP: {
        char tmp[64];
        int i2 = 0;
        const char *v2 = clean_value(val, vlen, tmp, sizeof(tmp), &i2);
        char *ep = NULL;
        double dv = strtod(v2, &ep);
        while (ep && is_ws(*ep)) ep++;
        if (ep && ep != v2 && (*ep == 0 || (ep[0] == 'p' && ep[1] == 'x' && ep[2] == 0))) {
            if (score >= scores[pid]) {
                out->top = dv; out->has_top = 1;
                scores[pid] = score;
            }
        }
        break;
    }
    case PD_LEFT: {
        char tmp[64];
        int i2 = 0;
        const char *v2 = clean_value(val, vlen, tmp, sizeof(tmp), &i2);
        char *ep = NULL;
        double dv = strtod(v2, &ep);
        while (ep && is_ws(*ep)) ep++;
        if (ep && ep != v2 && (*ep == 0 || (ep[0] == 'p' && ep[1] == 'x' && ep[2] == 0))) {
            if (score >= scores[pid]) {
                out->left = dv; out->has_left = 1;
                scores[pid] = score;
            }
        }
        break;
    }
    case PD_Z_INDEX: {
        char tmp[64];
        int i2 = 0;
        const char *v2 = clean_value(val, vlen, tmp, sizeof(tmp), &i2);
        char *ep = NULL;
        long iv = strtol(v2, &ep, 10);
        while (ep && is_ws(*ep)) ep++;
        if (ep && ep != v2 && *ep == 0) {
            if (score >= scores[pid]) {
                out->z_index = (int)iv; out->has_z_index = 1;
                scores[pid] = score;
            }
        }
        break;
    }
    case PD_FONT_FAMILY:
        if (score >= scores[pid]) {
            /* Store font-family for @font-face resolution */
            char *q = cv;
            if (*q == '"' || *q == '\'') { q++; }
            char *end = cv + strlen(cv) - 1;
            if (end > cv && (*end == '"' || *end == '\'')) *end = 0;
            if (*cv == '"' || *cv == '\'') memmove(cv, cv + 1, strlen(cv));
            strncpy(out->font_family, cv, sizeof(out->font_family) - 1);
            out->font_family[sizeof(out->font_family) - 1] = 0;
            scores[pid] = score;
        }
        break;
    case PD_BG_COLOR: {
        if (score >= scores[pid]) {
            snprintf(out->background_color, sizeof(out->background_color), "%s", cv);
            out->has_background_color = 1;
            scores[pid] = score;
        }
        break;
    }
    case PD_GRID_AREA: case PD_GRID_ROW: case PD_GRID_COLUMN:
    case PD_GRID_ROW_START: case PD_GRID_ROW_END:
    case PD_GRID_COLUMN_START: case PD_GRID_COLUMN_END:
    case PD_GRID_AUTO_FLOW: {
        /* Raw trimmed declaration text for computed-style expansion;
           cascade score machinery already guards ordering. Value is
           copied verbatim (case preserved; normalization downstream). */
        char *dst = NULL; size_t cap = 0; int *has = NULL;
        switch (pid) {
        case PD_GRID_AREA: dst = out->grid_area; cap = sizeof(out->grid_area); has = &out->has_grid_area; break;
        case PD_GRID_ROW: dst = out->grid_row; cap = sizeof(out->grid_row); has = &out->has_grid_row; break;
        case PD_GRID_COLUMN: dst = out->grid_column; cap = sizeof(out->grid_column); has = &out->has_grid_column; break;
        case PD_GRID_ROW_START: dst = out->grid_row_start; cap = sizeof(out->grid_row_start); has = &out->has_grid_row_start; break;
        case PD_GRID_ROW_END: dst = out->grid_row_end; cap = sizeof(out->grid_row_end); has = &out->has_grid_row_end; break;
        case PD_GRID_COLUMN_START: dst = out->grid_column_start; cap = sizeof(out->grid_column_start); has = &out->has_grid_column_start; break;
        case PD_GRID_COLUMN_END: dst = out->grid_column_end; cap = sizeof(out->grid_column_end); has = &out->has_grid_column_end; break;
        default: dst = out->grid_auto_flow; cap = sizeof(out->grid_auto_flow); has = &out->has_grid_auto_flow; break;
        }
        if (score >= scores[pid]) {
            /* The shorthand resets its longhands in the same declaration
               block ordering is handled by apply order; here, a winning
               shorthand clears previously-set longhand fields so a later
               longhand (higher score pass) can re-set them. */
            if (pid == PD_GRID_AREA) {
                out->grid_row_start[0] = out->grid_row_end[0] = out->grid_column_start[0] = out->grid_column_end[0] = 0;
                out->grid_row[0] = out->grid_column[0] = 0;
                out->has_grid_row_start = out->has_grid_row_end = out->has_grid_column_start = out->has_grid_column_end = 0;
                out->has_grid_row = out->has_grid_column = 0;
            } else if (pid == PD_GRID_ROW) {
                out->grid_row_start[0] = out->grid_row_end[0] = 0;
                out->has_grid_row_start = out->has_grid_row_end = 0;
            } else if (pid == PD_GRID_COLUMN) {
                out->grid_column_start[0] = out->grid_column_end[0] = 0;
                out->has_grid_column_start = out->has_grid_column_end = 0;
            }
            snprintf(dst, cap, "%s", cv);
            *has = 1;
            scores[pid] = score;
        }
        break;
    }
    }
}

static void apply_decls(const char *decls, int important_pass,
                        long long base, NbCssStyle *out, long long *scores) {
    if (!decls || !*decls) return;
    const char *p = decls;
    while (*p) {
        while (*p && (is_ws(*p) || *p == ';')) p++;
        if (!*p) break;
        const char *cs = p;
        while (*p && *p != ';') p++;
        const char *colon = memchr(cs, ':', (size_t)(p - cs));
        if (colon) {
            size_t kl = (size_t)(colon - cs);
            while (kl && is_ws(cs[kl - 1])) kl--;
            if (kl > 0 && kl < 32) {
                char kbuf[32];
                for (size_t k = 0; k < kl; k++)
                    kbuf[k] = (char)tolower((unsigned char)cs[k]);
                kbuf[kl] = 0;
                int pid = prop_id(kbuf);
                if (pid >= 0)
                    apply_decl(pid, colon + 1, (size_t)(p - (colon + 1)),
                               important_pass, base, out, scores);
            }
        }
    }
}

/* Resolve cache (2026-12-11): layout/gbcr resolve every visited element
 * against every rule, per query - on app pages (youtube: ~10^4 rules x
 * 10^3 elements x repeated flushInitial measures) that dominated LOAD.
 * Key = node + FNV hash of tag/id/cls/ns/attrs-blob of the node AND its
 * ancestors (selector matching and inheritance read ancestors), plus the
 * inline_style argument. Any attribute/class/id mutation changes a blob
 * hash and misses naturally; the sheet itself is immutable per parse. */
typedef struct NbCssCacheEnt {
    const NbNode *el;
    uint64_t hash;
    NbCssStyle st;
} NbCssCacheEnt;
static uint64_t nb_css_hash_mix(uint64_t h, const char *s, size_t n) {
    for (size_t i = 0; i < n; i++) {
        h ^= (unsigned char)s[i];
        h *= 1099511628211ULL;
    }
    return h;
}
/* ---- generic declared-value lookup (getComputedStyle support) ---- */
/* Longhand -> shorthand + component index (0=t/first, 1=r, 2=b, 3=l for
 * TRBL shorthands; 0=x/row, 1=y/column for overflow/gap). */
typedef struct { const char *prop; const char *shorthand; int idx; } NbShorthandMap;
static const NbShorthandMap nb_shorthand_map[] = {
    {"margin-top","margin",0},{"margin-right","margin",1},{"margin-bottom","margin",2},{"margin-left","margin",3},
    {"padding-top","padding",0},{"padding-right","padding",1},{"padding-bottom","padding",2},{"padding-left","padding",3},
    {"border-top-width","border-width",0},{"border-right-width","border-width",1},{"border-bottom-width","border-width",2},{"border-left-width","border-width",3},
    {"border-top-style","border-style",0},{"border-right-style","border-style",1},{"border-bottom-style","border-style",2},{"border-left-style","border-style",3},
    {"border-top-color","border-color",0},{"border-right-color","border-color",1},{"border-bottom-color","border-color",2},{"border-left-color","border-color",3},
    {"top","inset",0},{"right","inset",1},{"bottom","inset",2},{"left","inset",3},
    {"overflow-x","overflow",0},{"overflow-y","overflow",1},
    {"row-gap","gap",0},{"column-gap","gap",1},
    {NULL,NULL,0}
};
/* Pick component `idx` from a TRBL/xy shorthand value (paren-aware). */
static int nb_shorthand_pick(const char *val, int idx, char *out, size_t cap) {
    char toks[4][160]; int n = 0;
    const char *p = val;
    while (*p && n < 4) {
        while (*p && isspace((unsigned char)*p)) p++;
        if (!*p) break;
        const char *s = p; int depth = 0;
        while (*p && (depth > 0 || !isspace((unsigned char)*p))) {
            if (*p == '(') depth++;
            else if (*p == ')') depth--;
            p++;
        }
        size_t l = (size_t)(p - s); if (l > 159) l = 159;
        memcpy(toks[n], s, l); toks[n][l] = 0; n++;
    }
    if (!n) return 0;
    int pick;
    if (n == 1) pick = 0;
    else if (n == 2) pick = idx & 1;
    else if (n == 3) pick = (idx == 2) ? 2 : (idx & 1);
    else pick = idx;
    snprintf(out, cap, "%s", toks[pick]);
    return 1;
}
static void nb_decl_scan(const char *text, const char *prop, long long base,
                         long long *best_score, char *best, size_t cap) {
    if (!text) return;
    const char *sh = NULL; int sidx = 0;
    for (int i = 0; nb_shorthand_map[i].prop; i++)
        if (!strcasecmp(prop, nb_shorthand_map[i].prop)) { sh = nb_shorthand_map[i].shorthand; sidx = nb_shorthand_map[i].idx; break; }
    const char *p = text;
    while (*p) {
        while (*p == ';' || isspace((unsigned char)*p)) p++;
        if (!*p) break;
        const char *colon = strchr(p, ':');
        const char *semi = strchr(p, ';');
        if (!colon || (semi && semi < colon)) { if (!semi) break; p = semi + 1; continue; }
        size_t kl = (size_t)(colon - p);
        while (kl && isspace((unsigned char)p[kl - 1])) kl--;
        const char *vs = colon + 1;
        const char *ve = semi ? semi : vs + strlen(vs);
        while (vs < ve && isspace((unsigned char)*vs)) vs++;
        while (ve > vs && isspace((unsigned char)ve[-1])) ve--;
        int direct = (kl == strlen(prop) && !strncasecmp(p, prop, kl));
        int viash = (!direct && sh && kl == strlen(sh) && !strncasecmp(p, sh, kl));
        if ((direct || viash) && ve > vs) {
            char vraw[1024]; int imp = 0;
            size_t vl = (size_t)(ve - vs); if (vl > sizeof(vraw) - 1) vl = sizeof(vraw) - 1;
            memcpy(vraw, vs, vl); vraw[vl] = 0;
            char vbuf[1024];
            clean_value(vraw, strlen(vraw), vbuf, sizeof(vbuf), &imp);
            char picked[1024];
            const char *use = vbuf;
            if (viash) { if (!nb_shorthand_pick(vbuf, sidx, picked, sizeof(picked))) { p = semi ? semi + 1 : ve; continue; } use = picked; }
            long long score = base + (imp ? 3000000000LL : 0);
            if (score >= *best_score) { *best_score = score; snprintf(best, cap, "%s", use); }
        }
        p = semi ? semi + 1 : ve;
    }
}
int nb_css_declared(const NbCss *css, const NbNode *el,
                    const char *inline_style, const char *prop,
                    char *out, size_t cap) {
    if (!el || !prop || !out || !cap) return 0;
    long long best_score = -1;
    char best[1024] = "";
    if (css) {
        for (size_t i = 0; i < css->nr; i++) {
            const NbCssRule *rule = &css->r[i];
            if (!rule->selector || !rule->decls) continue;
            size_t sl = strlen(rule->selector);
            size_t j = 0;
            int matched = 0;
            while (j < sl) {
                while (j < sl && is_ws(rule->selector[j])) j++;
                if (j >= sl) break;
                const char *part = rule->selector + j;
                while (j < sl && rule->selector[j] != ',') j++;
                size_t pl = (size_t)((rule->selector + j) - part);
                while (pl && is_ws(part[pl - 1])) pl--;
                if (pl > 0 && match_part(el, part, pl)) { matched = 1; break; }
                if (j < sl && rule->selector[j] == ',') j++;
            }
            if (!matched) continue;
            long long base = (long long)rule->n_id * 1000000LL +
                             (long long)rule->n_cls * 10000LL +
                             (long long)rule->n_type * 100LL +
                             (long long)i;
            nb_decl_scan(rule->decls, prop, base, &best_score, best, sizeof(best));
        }
    }
    if (inline_style && *inline_style)
        nb_decl_scan(inline_style, prop, 4000000000LL, &best_score, best, sizeof(best));
    if (best_score < 0) return 0;
    snprintf(out, cap, "%s", best);
    return 1;
}

static uint64_t nb_css_resolve_hash(const NbNode *el, const char *inline_style) {
    uint64_t h = 1469598103934665603ULL;
    int depth = 0;
    for (const NbNode *a = el; a && depth < 64; a = a->parent, depth++) {
        if (a->tag) h = nb_css_hash_mix(h, a->tag, strlen(a->tag));
        if (a->id) h = nb_css_hash_mix(h, a->id, strlen(a->id));
        if (a->cls) h = nb_css_hash_mix(h, a->cls, strlen(a->cls));
        if (a->ns) h = nb_css_hash_mix(h, a->ns, strlen(a->ns));
        if (a->attrs) {
            size_t al = a->attrs_len ? a->attrs_len : strlen(a->attrs);
            h = nb_css_hash_mix(h, a->attrs, al);
        }
        h = nb_css_hash_mix(h, "\x1f", 1);
    }
    if (inline_style) h = nb_css_hash_mix(h, inline_style, strlen(inline_style));
    return h;
}
void nb_css_resolve(const NbCss *css, const NbNode *el,
                    const char *inline_style, NbCssStyle *out) {
    if (css && el) {
        NbCss *mcss = (NbCss *)css;   /* cache is a memo; sheet is immutable */
        uint64_t h = nb_css_resolve_hash(el, inline_style);
        NbCssCacheEnt *cache = (NbCssCacheEnt *)mcss->resolve_cache;
        for (size_t i = 0; i < mcss->resolve_cache_len; i++) {
            if (cache[i].el == el && cache[i].hash == h) {
                *out = cache[i].st;
                return;
            }
        }
        /* miss: compute once via a guarded recursive call (the guard
         * makes the inner call fall through to the full resolve), then
         * memoize the result under this key. */
        static __thread int in_resolve;
        if (!in_resolve) {
            in_resolve = 1;
            nb_css_resolve(css, el, inline_style, out);
            in_resolve = 0;
            cache = (NbCssCacheEnt *)mcss->resolve_cache;
            if (mcss->resolve_cache_len >= mcss->resolve_cache_cap) {
                size_t ncap = mcss->resolve_cache_cap ? mcss->resolve_cache_cap * 2 : 1024;
                if (ncap > 16384) ncap = 16384;
                if (mcss->resolve_cache_len >= ncap) mcss->resolve_cache_len = 0;  /* flush-all eviction */
                else {
                    NbCssCacheEnt *nc = (NbCssCacheEnt *)realloc(cache, ncap * sizeof *nc);
                    if (!nc) return;
                    cache = nc;
                    mcss->resolve_cache = nc;
                    mcss->resolve_cache_cap = ncap;
                }
            }
            cache[mcss->resolve_cache_len].el = el;
            cache[mcss->resolve_cache_len].hash = h;
            cache[mcss->resolve_cache_len].st = *out;
            mcss->resolve_cache_len++;
            return;
        }
    }
    memset(out, 0, sizeof(*out));
    if (!el) return;
    long long scores[PD_COUNT];
    for (int i = 0; i < PD_COUNT; i++) scores[i] = -1;

    if (css) {
        for (size_t i = 0; i < css->nr; i++) {
            const NbCssRule *rule = &css->r[i];
            if (!rule->selector || !rule->decls) continue;
            size_t sl = strlen(rule->selector);
            size_t j = 0;
            int matched = 0;
            while (j < sl) {
                while (j < sl && is_ws(rule->selector[j])) j++;
                if (j >= sl) break;
                const char *part = rule->selector + j;
                while (j < sl && rule->selector[j] != ',') j++;
                size_t pl = (size_t)((rule->selector + j) - part);
                while (pl && is_ws(part[pl - 1])) pl--;
                if (pl > 0 && match_part(el, part, pl)) { matched = 1; break; }
                if (j < sl && rule->selector[j] == ',') j++;
            }
            if (!matched) continue;
            long long base = (long long)rule->n_id * 1000000LL +
                             (long long)rule->n_cls * 10000LL +
                             (long long)rule->n_type * 100LL +
                             (long long)i;
            apply_decls(rule->decls, rule->imp, base, out, scores);
        }
    }
    if (inline_style && *inline_style)
        apply_decls(inline_style, 0, 4000000000LL, out, scores);
}

int nb_css_hidden(const NbCss *css, const NbNode *el) {
    for (const NbNode *n = el; n; n = n->parent) {
        const char *tag = n->tag ? n->tag : "";
        if (strcasecmp(tag, "head") == 0 || strcasecmp(tag, "style") == 0 ||
            strcasecmp(tag, "script") == 0 || strcasecmp(tag, "meta") == 0 ||
            strcasecmp(tag, "link") == 0 || strcasecmp(tag, "title") == 0 ||
            strcasecmp(tag, "noscript") == 0 || strcasecmp(tag, "template") == 0)
            return 1;
        NbCssStyle st;
        nb_css_resolve(css, n, nb_attr_get(n, "style"), &st);
        if (strcmp(st.display, "none") == 0) return 1;
        if (strcmp(st.visibility, "hidden") == 0) return 1;
        if (strcmp(st.visibility, "collapse") == 0) return 1;
    }
    return 0;
}

void nb_css_free(NbCss *css) {
    if (!css) return;
    for (size_t i = 0; i < css->nr; i++) {
        free(css->r[i].selector);
        free(css->r[i].decls);
    }
    free(css->r);
    free(css->resolve_cache);
    free(css);
}