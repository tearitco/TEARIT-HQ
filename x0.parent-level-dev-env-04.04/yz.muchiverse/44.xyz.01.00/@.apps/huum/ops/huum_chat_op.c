/* huum_chat_op - the huum house residents TALK (2026-12-23). The same greet / answer / idle design as the petslike pets, but deterministic: no model, no network, no rand(), no time().
 *
 *   huum_chat_op <desk> tick     one conversation step for the current tick T: neighbours greet and answer, the others sometimes mutter; appends SAY rows to talk.pdl
 *   huum_chat_op <desk> rotate   archive talk.pdl as talk.pdl.arch<T> and start a new one (keeps 3 archives)
 *   huum_chat_op <desk> status   the last 5 SAY rows of talk.pdl, unchanged, then `rows=<total SAY rows>` (writes nothing; a missing talk.pdl prints rows=0)
 *
 * FILES (all in <desk>, a folder like maps/huum/interior; only talk.pdl is ever written):
 *   people.pdl  the movement LEDGER (read only here). `JOIN | id | ... | x | y | yaw` and `SKATE | id | ... | x | y | yaw ...`: field 2 = id, field 4 = x, field 5 = y. A person's place =
 *               the LAST JOIN or SKATE row of that id. The current tick T = the number of `TICK | n` rows. Every other row is ignored.
 *   crowd.pdl   the roster (read only): `PERSON | id | name | sex | slot | skin | top | bottom | voice | spawn` (field 2 id, 3 name, 9 voice key); file order = roster index 0,1,2...
 *               `RULE | talk_range | 3.0`  `RULE | talk_cooldown | 20`  `RULE | idle_every | 15`   (defaults = these numbers; idle_every < 1 switches the idle talk off)
 *   chat.pdl    the lines (read only): `LINE | id | kind | text`, kind hi | re | idle. The lines of one person and kind are numbered 0,1,2.. in file order. Other kinds are ignored.
 *   talk.pdl    the TALK LEDGER, append only, capped at 1 MiB. First line `# talk.pdl: the LEDGER of what the huum people say (append only, 1 MiB cap). Written by huum_chat_op.`
 *               then `SAY | n | tick | speaker id | listener id (or -) | kind | text` with n = 1,2,3.. (one more than the last SAY row). Created on the first tick with T > 0.
 *
 * RULES (a tick with T == 0 writes nothing; a missing line list never errors, the person is skipped):
 *   a) PAIRS: for i < j in roster order, when both are PLACED (have a JOIN/SKATE row), the distance is <= talk_range, neither has spoken in a pair this tick (first come, first served),
 *      and T - (tick of the last SAY row between the two, either direction; never = long ago) >= talk_cooldown: person i is the SPEAKER and says a `hi` line of its own, person j
 *      answers with a `re` line of its own; two rows with the same tick. A speaker without any `hi` line forms no pair (nothing marked, the next pair is tried); a listener without any `re`
 *      line just does not answer (the hi row is written, the pair counts and the cooldown starts).
 *   b) IDLE: every placed person who did not speak in a pair this tick and has `idle` lines says one when (T + 7*roster_index) % idle_every == 0; listener `-`.
 *   LINE CHOICE: index = hash(T, i, j, k) mod (number of lines of that person and kind); k = 1 for the hi row, 2 for the re row (listener's list, same i and j), idle: hash(T, idx, 0, 3).
 *   hash(a,b,c,k) in UNSIGNED 32 bit: h = a*73856093u ^ b*19349663u ^ c*83492791u ^ k*2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return h.
 *
 * STDOUT of tick: for every SAY row written, `SPEAK | <n> | <voice key> | <speaker name> | <text>` (a caller feeds these to a voice synthesiser), then `chat tick=<T> said=<count>`.
 *   Nothing is printed on a refusal. The rows are written FIRST (temp file + rename), then printed.
 * Exit 0 ok, 2 usage, 3 people.pdl / crowd.pdl / chat.pdl missing or without people (nothing written), 9 write failure or talk.pdl would pass 1048576 bytes (nothing written). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <dirent.h>

#define MAXP 64
#define MAXL 4096
#define CAP (1024L * 1024L)
#define PATHL 4096
#define TXTL 512
#define OUTCAP (256 * 1024)
#define HEADER "# talk.pdl: the LEDGER of what the huum people say (append only, 1 MiB cap). Written by huum_chat_op.\n"

enum { HI = 0, RE = 1, IDLE = 2 };
typedef struct { char id[32], name[64], voice[64]; double x, y; int placed; } Person;
typedef struct { char id[32]; int kind; char text[TXTL]; } Line;
static Person P[MAXP]; static int np = 0;
static Line L[MAXL]; static int nl = 0;
static double talk_range = 3.0; static int talk_cooldown = 20, idle_every = 15;
static int ticks = 0;
static int lastt[MAXP][MAXP];       /* tick of the last SAY row between two people, -1000000 = never */
static int lastn = 0;               /* n of the last SAY row of talk.pdl */

static char *readfile(const char *path, long *len) {
    FILE *f = fopen(path, "rb"); char *b; long n; if (!f) return NULL;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET); if (n < 0) { fclose(f); return NULL; }
    b = malloc((size_t)n + 1); if (!b) { fclose(f); return NULL; }
    if (fread(b, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(b); return NULL; }
    fclose(f); b[n] = 0; if (len) *len = n; return b;
}
static int atomic_write(const char *path, const char *a, size_t na, const char *b, size_t nb) {
    char tmp[PATHL + 8]; FILE *f; snprintf(tmp, sizeof tmp, "%s.new", path); f = fopen(tmp, "wb");
    if (!f) return 0;
    if ((na && fwrite(a, 1, na, f) != na) || (nb && fwrite(b, 1, nb, f) != nb) || fclose(f) != 0) { remove(tmp); return 0; }
    if (rename(tmp, path) != 0) { remove(tmp); return 0; }
    return 1;
}
/* split a line on '|' into trimmed fields (in place); returns the count */
static int split(char *ln, char **fl, int max) {
    int n = 0; char *p = ln;
    ln[strcspn(ln, "\r\n")] = 0;
    for (;;) {
        char *e = strchr(p, '|'), *s = p, *t; if (e) *e = 0;
        while (*s == ' ' || *s == '\t') s++;
        t = s + strlen(s); while (t > s && (t[-1] == ' ' || t[-1] == '\t')) *--t = 0;
        if (n < max) fl[n++] = s;
        if (!e) break;
        p = e + 1;
    }
    return n;
}
static int pindex(const char *id) { for (int i = 0; i < np; i++) if (!strcmp(P[i].id, id)) return i; return -1; }
static unsigned hsh(unsigned a, unsigned b, unsigned c, unsigned k) {
    unsigned h = a * 73856093u ^ b * 19349663u ^ c * 83492791u ^ k * 2654435761u;
    h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return h;
}
static int nlines(int p, int kind) { int n = 0; for (int i = 0; i < nl; i++) if (L[i].kind == kind && !strcmp(L[i].id, P[p].id)) n++; return n; }
static const char *nth_line(int p, int kind, int k) {
    for (int i = 0; i < nl; i++) if (L[i].kind == kind && !strcmp(L[i].id, P[p].id)) { if (k == 0) return L[i].text; k--; }
    return "";
}

static int load_crowd(const char *desk) {
    char path[PATHL], *buf, *s; long len; snprintf(path, sizeof path, "%s/crowd.pdl", desk);
    if (!(buf = readfile(path, &len))) { fprintf(stderr, "huum_chat_op: cannot read %s\n", path); return 0; }
    np = 0;
    for (s = buf; *s;) {
        char *e = strchr(s, '\n'), *fl[16]; int n; char save = 0;
        if (e) { save = *e; *e = 0; }
        if (*s != '#') {
            n = split(s, fl, 16);
            if (n >= 9 && !strcmp(fl[0], "PERSON")) {
                if (np >= MAXP) { fprintf(stderr, "huum_chat_op: more than %d PERSON rows\n", MAXP); free(buf); return 0; }
                snprintf(P[np].id, sizeof P[np].id, "%s", fl[1]); snprintf(P[np].name, sizeof P[np].name, "%s", fl[2]);
                snprintf(P[np].voice, sizeof P[np].voice, "%s", fl[8]); P[np].placed = 0; np++;
            } else if (n >= 3 && !strcmp(fl[0], "RULE")) {
                double v = atof(fl[2]);
                if (!strcmp(fl[1], "talk_range")) talk_range = v;
                else if (!strcmp(fl[1], "talk_cooldown")) talk_cooldown = (int)v;
                else if (!strcmp(fl[1], "idle_every")) idle_every = (int)v;
            }
        }
        if (!e) break;
        *e = save; s = e + 1;
    }
    free(buf);
    if (np == 0) { fprintf(stderr, "huum_chat_op: no PERSON rows in crowd.pdl\n"); return 0; }
    return 1;
}
static int load_chat(const char *desk) {
    char path[PATHL], *buf, *s; long len; snprintf(path, sizeof path, "%s/chat.pdl", desk);
    if (!(buf = readfile(path, &len))) { fprintf(stderr, "huum_chat_op: cannot read %s\n", path); return 0; }
    nl = 0;
    for (s = buf; *s;) {
        char *e = strchr(s, '\n'), *fl[8]; int n, kind; char save = 0;
        if (e) { save = *e; *e = 0; }
        if (*s != '#') {
            n = split(s, fl, 8);
            if (n >= 4 && !strcmp(fl[0], "LINE") && nl < MAXL) {
                kind = !strcmp(fl[2], "hi") ? HI : !strcmp(fl[2], "re") ? RE : !strcmp(fl[2], "idle") ? IDLE : -1;
                if (kind >= 0) { snprintf(L[nl].id, sizeof L[nl].id, "%s", fl[1]); L[nl].kind = kind; snprintf(L[nl].text, sizeof L[nl].text, "%s", fl[3]); nl++; }
            }
        }
        if (!e) break;
        *e = save; s = e + 1;
    }
    free(buf);
    return 1;
}
/* people.pdl: tick count and the last place of every roster person; 0 = missing or nobody placed */
static int load_people(const char *desk) {
    char path[PATHL], *buf, *s; long len; int placed = 0; snprintf(path, sizeof path, "%s/people.pdl", desk);
    if (!(buf = readfile(path, &len))) { fprintf(stderr, "huum_chat_op: cannot read %s\n", path); return 0; }
    ticks = 0;
    for (s = buf; *s;) {
        char *e = strchr(s, '\n'), *fl[16]; int n, k; char save = 0;
        if (e) { save = *e; *e = 0; }
        if (*s != '#') {
            n = split(s, fl, 16);
            if (n >= 2 && !strcmp(fl[0], "TICK")) { int tv = atoi(fl[1]); ticks = tv > ticks ? tv : ticks + 1; }      /* the tick number of the LAST TICK row (a rotated people.pdl continues the count: EPOCH | T) */
            else if (n >= 2 && !strcmp(fl[0], "EPOCH")) { int tv = atoi(fl[1]); if (tv > ticks) ticks = tv; }
            else if (n >= 1 && !strcmp(fl[0], "TICK")) ticks++;
            else if (n >= 5 && (!strcmp(fl[0], "JOIN") || !strcmp(fl[0], "SKATE")) && (k = pindex(fl[1])) >= 0) { P[k].x = atof(fl[3]); P[k].y = atof(fl[4]); P[k].placed = 1; placed = 1; }
        }
        if (!e) break;
        *e = save; s = e + 1;
    }
    free(buf);
    if (!placed) { fprintf(stderr, "huum_chat_op: people.pdl has no JOIN or SKATE row of a roster person\n"); return 0; }
    return 1;
}
/* talk.pdl: n of the last SAY row and the last conversation tick of every pair; text = the whole file (or NULL when missing) */
static char *load_talk(const char *path, long *len) {
    char *buf = readfile(path, len), *copy, *s; int a, b;
    for (a = 0; a < MAXP; a++) for (b = 0; b < MAXP; b++) lastt[a][b] = -1000000;
    lastn = 0;
    if (!buf) return NULL;
    copy = malloc((size_t)*len + 1); if (!copy) { free(buf); return NULL; }
    memcpy(copy, buf, (size_t)*len + 1);
    for (s = copy; *s;) {
        char *e = strchr(s, '\n'), *fl[8]; int n; char save = 0;
        if (e) { save = *e; *e = 0; }
        if (*s != '#') {
            n = split(s, fl, 8);
            if (n >= 6 && !strcmp(fl[0], "SAY")) {
                lastn = atoi(fl[1]);
                if ((a = pindex(fl[3])) >= 0 && (b = pindex(fl[4])) >= 0) { int t = atoi(fl[2]); if (t > lastt[a][b]) { lastt[a][b] = t; lastt[b][a] = t; } }
            }
        }
        if (!e) break;
        *e = save; s = e + 1;
    }
    free(copy);
    return buf;
}

static char *addbuf, *outbuf; static size_t addn, outn; static int said, nextn;
static int say(int T, int sp, int ls, const char *kind, const char *text) {
    int w;
    if (addn + 1024 > OUTCAP || outn + 1024 > OUTCAP) return 0;
    w = snprintf(addbuf + addn, OUTCAP - addn, "SAY | %d | %d | %s | %s | %s | %s\n", nextn, T, P[sp].id, ls >= 0 ? P[ls].id : "-", kind, text); addn += (size_t)w;
    w = snprintf(outbuf + outn, OUTCAP - outn, "SPEAK | %d | %s | %s | %s\n", nextn, P[sp].voice, P[sp].name, text); outn += (size_t)w;
    nextn++; said++; return 1;
}

static int do_status(const char *desk) {
    char path[PATHL], *buf, *s, *last[5] = { 0, 0, 0, 0, 0 }; long len; int total = 0, i;
    snprintf(path, sizeof path, "%s/talk.pdl", desk);
    if (!(buf = readfile(path, &len))) { printf("rows=0\n"); return 0; }
    for (s = buf; *s;) {
        char *e = strchr(s, '\n');
        if (!strncmp(s, "SAY |", 5)) {
            size_t l = e ? (size_t)(e - s) : strlen(s); char *c = malloc(l + 1);
            if (!c) { free(buf); return 9; }
            memcpy(c, s, l); c[l] = 0; c[strcspn(c, "\r")] = 0;
            free(last[0]); for (i = 0; i < 4; i++) last[i] = last[i + 1]; last[4] = c; total++;
        }
        if (!e) break;
        s = e + 1;
    }
    for (i = 0; i < 5; i++) if (last[i]) { printf("%s\n", last[i]); free(last[i]); }
    printf("rows=%d\n", total); free(buf); return 0;
}

static int do_tick(const char *desk) {
    char path[PATHL], tp[PATHL]; char *old; long olen = 0; int T, i, j, r = 0, spoke[MAXP];
    snprintf(path, sizeof path, "%s/people.pdl", desk); snprintf(tp, sizeof tp, "%s/talk.pdl", desk);
    { FILE *f = fopen(path, "rb"); if (!f) { fprintf(stderr, "huum_chat_op: missing %s\n", path); return 3; } fclose(f); }
    { char p2[PATHL]; FILE *f; snprintf(p2, sizeof p2, "%s/crowd.pdl", desk); f = fopen(p2, "rb"); if (!f) { fprintf(stderr, "huum_chat_op: missing %s\n", p2); return 3; } fclose(f);
      snprintf(p2, sizeof p2, "%s/chat.pdl", desk); f = fopen(p2, "rb"); if (!f) { fprintf(stderr, "huum_chat_op: missing %s\n", p2); return 3; } fclose(f); }
    if (!load_crowd(desk) || !load_chat(desk) || !load_people(desk)) return 3;
    T = ticks;
    if (T <= 0) { printf("chat tick=0 said=0\n"); return 0; }
    old = load_talk(tp, &olen);
    addbuf = malloc(OUTCAP); outbuf = malloc(OUTCAP); if (!addbuf || !outbuf) { free(old); return 9; }
    addn = outn = 0; said = 0; nextn = lastn + 1;
    for (i = 0; i < np; i++) spoke[i] = 0;
    /* a) pairs */
    for (i = 0; i < np; i++) for (j = i + 1; j < np; j++) {
        double d; int last;
        if (!P[i].placed || !P[j].placed || spoke[i] || spoke[j]) continue;
        d = hypot(P[i].x - P[j].x, P[i].y - P[j].y);
        if (d > talk_range) continue;
        last = lastt[i][j];
        if (T - last < talk_cooldown) continue;
        if (nlines(i, HI) == 0) continue;
        if (!say(T, i, j, "hi", nth_line(i, HI, (int)(hsh((unsigned)T, (unsigned)i, (unsigned)j, 1u) % (unsigned)nlines(i, HI))))) { r = 9; break; }
        spoke[i] = spoke[j] = 1;
        if (nlines(j, RE) > 0 && !say(T, j, i, "re", nth_line(j, RE, (int)(hsh((unsigned)T, (unsigned)i, (unsigned)j, 2u) % (unsigned)nlines(j, RE))))) { r = 9; break; }
    }
    /* b) idle */
    for (i = 0; r == 0 && i < np; i++) {
        if (!P[i].placed || spoke[i] || idle_every < 1 || nlines(i, IDLE) == 0) continue;
        if ((T + 7 * i) % idle_every != 0) continue;
        if (!say(T, i, -1, "idle", nth_line(i, IDLE, (int)(hsh((unsigned)T, (unsigned)i, 0u, 3u) % (unsigned)nlines(i, IDLE))))) { r = 9; break; }
    }
    if (r) { fprintf(stderr, "huum_chat_op: too many rows for one tick\n"); free(old); free(addbuf); free(outbuf); return r; }
    if (addn > 0 || !old) {
        size_t hl = old ? 0 : strlen(HEADER), pad = (old && olen > 0 && old[olen - 1] != '\n') ? 1 : 0;
        char *add2 = malloc(hl + pad + addn + 1);
        if (!add2) { free(old); free(addbuf); free(outbuf); return 9; }
        memcpy(add2, HEADER, hl); if (pad) add2[hl] = '\n'; memcpy(add2 + hl + pad, addbuf, addn);
        if (olen + (long)(hl + pad + addn) > CAP) {
            fprintf(stderr, "huum_chat_op: talk.pdl would pass the 1 MiB cap (%ld + %zu bytes); refused, nothing written\n", olen, hl + pad + addn);
            free(add2); free(old); free(addbuf); free(outbuf); return 9;
        }
        if (!atomic_write(tp, old ? old : "", (size_t)olen, add2, hl + pad + addn)) {
            fprintf(stderr, "huum_chat_op: cannot write %s\n", tp); free(add2); free(old); free(addbuf); free(outbuf); return 9;
        }
        free(add2);
    }
    fwrite(outbuf, 1, outn, stdout); printf("chat tick=%d said=%d\n", T, said);
    free(old); free(addbuf); free(outbuf); return 0;
}

/* ROTATE (the clock stage, 2026-12-23): talk.pdl is capped at 1 MiB; a house that talks all day reaches it. `rotate` ARCHIVES talk.pdl unchanged as talk.pdl.arch<T> (T = the current tick) and starts a new one with the header only; the 3 newest archives are kept. The per-pair cooldown memory restarts (a pair may talk at once). Nothing to rotate = exit 0, nothing done. */
static int do_rotate(const char *desk) {
    char tp[PATHL], arch[PATHL + 40]; long nums[64]; int nn = 0, i; DIR *d; struct dirent *de;
    if (!load_crowd(desk) || !load_people(desk)) return 3;
    snprintf(tp, sizeof tp, "%s/talk.pdl", desk); { FILE *f = fopen(tp, "rb"); if (!f) { printf("nothing to rotate\n"); return 0; } fclose(f); }
    snprintf(arch, sizeof arch, "%s/talk.pdl.arch%d", desk, ticks);
    if (rename(tp, arch) != 0) { fprintf(stderr, "huum_chat_op: cannot archive %s\n", tp); return 9; }
    if (!atomic_write(tp, HEADER, strlen(HEADER), "", 0)) { fprintf(stderr, "huum_chat_op: cannot write %s (the old ledger is at %s)\n", tp, arch); return 9; }
    if ((d = opendir(desk))) {
        while ((de = readdir(d)) && nn < 64) if (!strncmp(de->d_name, "talk.pdl.arch", 13)) nums[nn++] = atol(de->d_name + 13);
        closedir(d);
        for (int pass = 0; pass < nn - 3; pass++) {
            long mn = -1; for (i = 0; i < nn; i++) if (nums[i] >= 0 && (mn < 0 || nums[i] < mn)) mn = nums[i];
            if (mn < 0) break;
            for (i = 0; i < nn; i++) if (nums[i] == mn) nums[i] = -1;
            { char old[PATHL + 40]; snprintf(old, sizeof old, "%s/talk.pdl.arch%ld", desk, mn); remove(old); }
        }
    }
    printf("rotated T=%d archive=talk.pdl.arch%d\n", ticks, ticks); return 0;
}

int main(int argc, char **argv) {
    if (argc != 3 || (strcmp(argv[2], "tick") && strcmp(argv[2], "status") && strcmp(argv[2], "rotate"))) { fputs("usage: huum_chat_op <desk> tick|status|rotate\n", stderr); return 2; }
    if (!strcmp(argv[2], "rotate")) return do_rotate(argv[1]);
    return strcmp(argv[2], "tick") ? do_status(argv[1]) : do_tick(argv[1]);
}
