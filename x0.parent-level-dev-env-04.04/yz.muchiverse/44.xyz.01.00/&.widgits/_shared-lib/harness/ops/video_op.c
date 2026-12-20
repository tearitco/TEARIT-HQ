#define _GNU_SOURCE
/* video_op - slides and narrated videos WITHOUT Python (owner 2026-11-04: no Python; replaces presentation/make_deck.py, remote_tts.py and the PIL part of make_presentation_video.py).
 *   video_op deck   <deck.txt> <outdir>              1280x720 PNG slides -> <outdir>/snapshots/NN_*.png and <outdir>/manifest.txt
 *   video_op plan   <outdir> --faces <tutorial_faces.pdl>  prints ROW|n|file|voice|effect|seconds|face for each row (no TTS, no video; case video_face)
 *   FACE line (2026-12-13): a manifest line `FACE | Sheet:col:row` sets the face of the rows below it; its voice and effect come from that row of tutorial_faces.pdl (render needs --faces). A face with no row, or a mix of face and no-face rows, is refused.
 *   video_op render <outdir> [--captions] [--no-tts] [--faces <tutorial_faces.pdl>]  <outdir>/manifest.txt -> <outdir>/video.mp4 (one frame per row, held while its narration plays)
  * Deck file (BRAND | tearit|tsots|classic recolours the slide rows that follow it: no blue unless classic) (fields split by "|", bullets by ";", "#" = comment):  TITLE | title | subtitle | narration      SLIDE | heading | bullet ; bullet ; ... | narration      SHOT | picture.png | | narration  (a real 1280x720 picture as one frame)
 * Manifest (one row per snapshot, playback order):  file | seconds | caption [| subtitle]   (the caption is the narration text; with --captions the caption is drawn on the frame, or the optional 4th column SUBTITLE instead: spoken language and subtitle language must differ, house rule)
 * Pictures and video are made by ffmpeg (drawtext, concat, apad) and the audio length by ffprobe: external programs run with fork/exec, no shell. Narration: the wav of each caption comes from the Kokoro
 * service on another machine over ssh (the machine is named by PRESENT_TTS_HOST, user@host: never hardcoded here; heavy work goes off the desktop). Kokoro is Python on THAT machine: an outside service, not our code.
 * Without PRESENT_TTS_HOST (or with --no-tts) the video is silent. Every ffmpeg runs under `nice -n 15`; start this op itself behind cpu_gate (harness case does).
 * Exit: 0 ok, 1 a step failed (stderr says which), 2 usage. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <limits.h>
#define P 4096
#define MAXR 64
#define FB "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
#define FR "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
#define FJ "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc"   /* 2026-12-11: Japanese subtitles (CJK font) */

static int run(char *const argv[], const char *outfile) {
    pid_t pid = fork(); if (pid < 0) return -1;
    if (pid == 0) { if (outfile) { int fd = open(outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644); if (fd < 0) _exit(126); dup2(fd, 1); close(fd); } else { int fd = open("/dev/null", O_WRONLY); dup2(fd, 1); close(fd); }
        execvp(argv[0], argv); _exit(127); }
    int st = 0; waitpid(pid, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static void wfile(const char *p, const char *t) { FILE *f = fopen(p, "w"); if (f) { fputs(t, f); fclose(f); } }
static int wrap(const char *s, int width, char lines[][200], int max) {      /* word wrap into lines of at most `width` characters */
    int n = 0; const char *p = s; while (*p && n < max) { while (*p == ' ') p++; int len = (int)strlen(p); int take = len < width ? len : width;
        if (take < len) { int sp = take; while (sp > width / 2 && p[sp] != ' ') sp--; if (sp > width / 2) take = sp; }
        snprintf(lines[n], 200, "%.*s", take, p); n++; p += take; }
    return n;
}
/* 2026-12-20: a subtitle (CJK) wraps by CHARACTERS: after maxcp code points a newline goes in at the next character boundary (a byte wrap would cut a UTF-8 character in half). Returns the line count. */
static int wrap_utf8(const char *s, int maxcp, char *out, size_t n) {
    size_t o = 0; int cp = 0, lines = 1;
    for (const char *p = s; *p && o + 2 < n; p++) {
        if (((unsigned char)*p & 0xC0) != 0x80) {
            if (cp == maxcp) { out[o++] = '\n'; cp = 0; lines++; }
            cp++;
        }
        out[o++] = *p;
    }
    out[o] = 0; return lines;
}
static char *trim(char *s) { while (*s == ' ' || *s == '\t') s++; char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; return s; }
static void mk(const char *d) { mkdir(d, 0755); }

/* The slide footer's status word comes from the deck (`FOOTER | progress cut`), never from this program: until 2026-11-07 it was hard-coded as "proposed plan", which put that label on a progress video
 * that reported built and tested work (seen in a frame of the nov-7 video). No FOOTER row = no status word. */
static char g_foot[80] = "";
static const char *C_BG = "0x121622", *C_ACC = "0x5aa0ff", *C_HEAD = "0xebf0ff", *C_SUB = "0x96beff", *C_BUL = "0xdce2f0", *C_RULE = "0x3c5078", *C_FOOT = "0x788296"; static char g_brand_name[40] = "LyfeDesk";      /* deck row `BRAND | tearit|tsots|classic` (2026-11-15, owner: the video must not be blue: yellow on black for Tear-it co, red on black for TSOTS) */
static int g_nonum = 0;      /* deck row `NUMBERS | off`: the footer carries no "n / total" (a video that mixes deck slides with real screenshots has its own order, so the deck numbers misled; 2026-11-09) */
static int cur_brand = 0, row_brand[MAXR];      /* 0 classic, 1 tearit, 2 tsots: a BRAND row applies to the slide rows that FOLLOW it, so one deck can open in Tear-it yellow and play on in TSOTS red */
static void set_brand(int b) {
    if (b == 1) { C_BG = "0x000000"; C_ACC = "0xf5c400"; C_HEAD = "0xfff2b0"; C_SUB = "0xd9b400"; C_BUL = "0xf0e6b8"; C_RULE = "0x6b5600"; C_FOOT = "0x9a8200"; snprintf(g_brand_name, sizeof g_brand_name, "Tear-it co"); }
    else if (b == 2) { C_BG = "0x000000"; C_ACC = "0xd41f1f"; C_HEAD = "0xf2d6d6"; C_SUB = "0xd05050"; C_BUL = "0xe8caca"; C_RULE = "0x5a1414"; C_FOOT = "0x9a4040"; snprintf(g_brand_name, sizeof g_brand_name, "TSOTS"); }
    else { C_BG = "0x121622"; C_ACC = "0x5aa0ff"; C_HEAD = "0xebf0ff"; C_SUB = "0x96beff"; C_BUL = "0xdce2f0"; C_RULE = "0x3c5078"; C_FOOT = "0x788296"; snprintf(g_brand_name, sizeof g_brand_name, "LyfeDesk"); }
}

/* one slide: drawtext rows (textfile per row, so no escaping of the content) over a dark background */
static int slide(int title, const char *head, const char *sub, char bullets[][200], int nb, int n, int total, const char *tmp, const char *out) {
    char flt[8192] = ""; size_t fl = 0; int k = 0; char tf[P];
#define DT(txt, font, size, col, x, y) do { snprintf(tf, sizeof tf, "%s/t%d.txt", tmp, k++); wfile(tf, txt); fl += (size_t)snprintf(flt + fl, sizeof flt - fl, ",drawtext=fontfile=%s:textfile=%s:fontsize=%d:fontcolor=%s:x=%d:y=%d", font, tf, size, col, x, y); } while (0)
    fl += (size_t)snprintf(flt + fl, sizeof flt - fl, "drawbox=x=0:y=0:w=1280:h=10:color=%s:t=fill", C_ACC);
    char foot[200]; { const char *nm = g_brand_name; if (g_nonum) { if (g_foot[0]) snprintf(foot, sizeof foot, "%s  -  %s", nm, g_foot); else snprintf(foot, sizeof foot, "%s", nm); } else if (g_foot[0]) snprintf(foot, sizeof foot, "%s  -  %s  -  %d / %d", nm, g_foot, n, total); else snprintf(foot, sizeof foot, "%s  -  %d / %d", nm, n, total); } DT(foot, FR, 18, C_FOOT, 48, 680);
    if (title) { char L[6][200]; int nl = wrap(head, 26, L, 6); for (int i = 0; i < nl; i++) DT(L[i], FB, 66, C_HEAD, 70, 210 + i * 78); nl = wrap(sub, 60, L, 4); for (int i = 0; i < nl; i++) DT(L[i], FR, 30, C_SUB, 74, 450 + i * 40); }
    else { DT(head, FB, 46, C_HEAD, 60, 44); fl += (size_t)snprintf(flt + fl, sizeof flt - fl, ",drawbox=x=60:y=112:w=1160:h=3:color=%s:t=fill", C_RULE); int y = 140;
        for (int b = 0; b < nb; b++) { char L[6][200]; int nl = wrap(bullets[b], 66, L, 6); fl += (size_t)snprintf(flt + fl, sizeof flt - fl, ",drawbox=x=66:y=%d:w=14:h=14:color=%s:t=fill", y + 14, C_ACC); for (int i = 0; i < nl; i++) { DT(L[i], FR, 31, C_BUL, 104, y); y += 42; } y += 16; } }
    char bgs[64]; snprintf(bgs, sizeof bgs, "color=c=%s:s=1280x720", C_BG);
    char *av[] = { "nice", "-n", "15", "ffmpeg", "-y", "-loglevel", "error", "-f", "lavfi", "-i", bgs, "-frames:v", "1", "-vf", flt, (char *)out, NULL };
    return run(av, NULL);
}
static int cmd_deck(const char *deck, const char *outdir) {
    char snaps[P], mpath[P], ln[8192]; snprintf(snaps, sizeof snaps, "%s/snapshots", outdir); mk(outdir); mk(snaps); snprintf(mpath, sizeof mpath, "%s/manifest.txt", outdir);
    FILE *f = fopen(deck, "r"); if (!f) { fprintf(stderr, "video_op: cannot read %s\n", deck); return 1; }
    static char rows[MAXR][8192]; int nr = 0; while (fgets(ln, sizeof ln, f) && nr < MAXR) { char *t = trim(ln); if (!*t || *t == '#') continue;
        if (!strncmp(t, "FOOTER", 6)) { char *bar = strchr(t, '|'); if (bar) snprintf(g_foot, sizeof g_foot, "%s", trim(bar + 1)); continue; }      /* FOOTER | text: not a slide */
        if (!strncmp(t, "BRAND", 5)) { char *bar = strchr(t, '|'); const char *b = bar ? trim(bar + 1) : ""; cur_brand = !strcmp(b, "tearit") ? 1 : !strcmp(b, "tsots") ? 2 : 0; continue; }      /* BRAND | tearit (yellow on black) / tsots (red on black) / classic; not a slide */
        if (!strncmp(t, "NUMBERS", 7)) { char *bar = strchr(t, '|'); g_nonum = bar && !strcmp(trim(bar + 1), "off"); continue; }      /* NUMBERS | off: no page numbers in the footer; not a slide */
        row_brand[nr] = cur_brand; snprintf(rows[nr++], sizeof rows[0], "%s", t); } fclose(f);
    FILE *m = fopen(mpath, "w"); if (!m) return 1; char tmp[P]; snprintf(tmp, sizeof tmp, "%s/.t", outdir); mk(tmp);
    for (int i = 0; i < nr; i++) { set_brand(row_brand[i]); char *fld[4] = { 0 }, *p = rows[i]; int nf = 0; while (nf < 4) { fld[nf++] = p; char *b = strchr(p, '|'); if (!b || nf == 4) break; *b = 0; p = b + 1; }
        for (int k = 0; k < nf; k++) { fld[k] = trim(fld[k]); }
        if (nf < 4) { fprintf(stderr, "video_op: row %d needs 4 fields\n", i + 1); fclose(m); return 1; }
        char name[96]; int w = 0; for (const char *c = fld[1]; *c && w < 30; c++) name[w++] = (*c >= '0' && *c <= '9') || (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') ? *c : '_'; name[w] = 0;
        char fn[160], out[P]; snprintf(fn, sizeof fn, "%02d_%s.png", i + 1, name); snprintf(out, sizeof out, "%s/%s", snaps, fn);
        if (!strcmp(fld[0], "SHOT")) {      /* SHOT | <png path, 1280x720> | | narration: a real picture (a window dump) as one frame, copied into snapshots/ (2026-11-14); the file must exist and be a regular file */
            struct stat sb; if (stat(fld[1], &sb) != 0 || !S_ISREG(sb.st_mode)) { fprintf(stderr, "video_op: row %d: SHOT file %s does not exist\n", i + 1, fld[1]); fclose(m); return 1; }
            snprintf(fn, sizeof fn, "%02d_shot.png", i + 1); snprintf(out, sizeof out, "%s/%s", snaps, fn); char *cpv[] = { "cp", "-f", fld[1], out, NULL };
            if (run(cpv, NULL) != 0) { fprintf(stderr, "video_op: row %d: could not copy %s\n", i + 1, fld[1]); fclose(m); return 1; }
            for (char *c = fld[3]; *c; c++) { if (*c == '|') *c = '/'; }
            fprintf(m, "%s | 6 | %s\n", fn, fld[3]); continue; }
        static char B[8][200]; int nb = 0; int title = !strcmp(fld[0], "TITLE");
        if (!title) { char tmpb[4096]; snprintf(tmpb, sizeof tmpb, "%s", fld[2]); for (char *t = strtok(tmpb, ";"); t && nb < 8; t = strtok(NULL, ";")) { t = trim(t); if (*t) snprintf(B[nb++], 200, "%s", t); } }
        if (slide(title, fld[1], title ? fld[2] : "", B, nb, i + 1, nr, tmp, out) != 0) { fprintf(stderr, "video_op: ffmpeg failed on slide %d\n", i + 1); fclose(m); return 1; }
        for (char *c = fld[3]; *c; c++) { if (*c == '|') *c = '/'; }
        fprintf(m, "%s | 6 | %s\n", fn, fld[3]); }
    fclose(m); { char *rm[] = { "rm", "-rf", tmp, NULL }; run(rm, NULL); }      /* the working folder (text files for drawtext) is scratch: never leave it in the output (XO) */
    printf("slides=%d dir=%s\n", nr, outdir); return 0;
}
static void b64(const char *s, char *o) { static const char T[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; size_t n = strlen(s), j = 0;
    for (size_t i = 0; i < n; i += 3) { unsigned v = (unsigned char)s[i] << 16 | (i + 1 < n ? (unsigned char)s[i + 1] << 8 : 0) | (i + 2 < n ? (unsigned char)s[i + 2] : 0); o[j++] = T[v >> 18 & 63]; o[j++] = T[v >> 12 & 63]; o[j++] = i + 1 < n ? T[v >> 6 & 63] : '='; o[j++] = i + 2 < n ? T[v & 63] : '='; } o[j] = 0; }
static double wav_len(const char *wav, const char *tmp) {
    char o[P]; snprintf(o, sizeof o, "%s/dur.txt", tmp); char *av[] = { "ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", (char *)wav, NULL };
    if (run(av, o) != 0) return 0; FILE *f = fopen(o, "r"); double d = 0; if (f) { if (fscanf(f, "%lf", &d) != 1) d = 0; fclose(f); } return d;
}
/* 2026-12-13: a manifest row may carry a FACE (a row of tutorial_faces.pdl). A line `FACE | Sheet:col:row` sets the face for the rows below it.
 * The face's VOICE is the Kokoro voice for that row, and its EFFECT (`deep` = the monster's odd voice, `-` = none) is applied to the row's audio.
 * A face with no table row is REFUSED, and a manifest that mixes face rows with rows that have none is refused: the house never gives a default voice.
 * A manifest with NO FACE line keeps the old voice (af_heart) and says so on stderr: a stopgap for decks made before this, not a face voice.
 * one_line.py on the narration machine takes (text, voice, threads) and always speaks en-us: the table's lang column is not used yet (open). */
#define FACE_MAX 64
typedef struct { char key[48], voice[40], lang[16], effect[16], sheet[40]; int col, row; } face_t;
static face_t g_faces[FACE_MAX]; static int g_nfaces = 0;
static char g_faces_path[P] = ""; static char g_face_dir[P] = ""; static int g_plan = 0;
/* the face PICTURE: the row's cell of its RPG Maker sheet (a 4 x 2 grid: crop = iw/4 x ih/2 at col, row), scaled to FACE_PX, bottom right of the frame (clear of the subtitle) */
#define FACE_PX 160
#define FACE_MARGIN 24
#define FACE_LIFT 80   /* bottom gap: the face sits above the one-line subtitle box, which is about 56 px tall from the bottom edge */
static char rvoice[MAXR][40], reff[MAXR][16], rlang[MAXR][16];
static int load_faces(const char *path) {
    FILE *f = fopen(path, "r"); if (!f) { fprintf(stderr, "video_op: cannot read the face table %s\n", path); return 0; }
    char ln[1024];
    while (fgets(ln, sizeof ln, f) && g_nfaces < FACE_MAX) {
        char *t = trim(ln); if (strncmp(t, "FACE |", 6)) continue;
        char *fld[9]; int nf = 0; char *p = t;
        while (nf < 9) { char *q = strchr(p, '|'); if (q) *q = 0; fld[nf++] = trim(p); if (!q) break; p = q + 1; }
        if (nf < 8) continue;     /* FACE | sheet | col | row | kind | voice | lang | effect | what */
        face_t *fc = &g_faces[g_nfaces];
        snprintf(fc->key, sizeof fc->key, "%s:%s:%s", fld[1], fld[2], fld[3]);
        snprintf(fc->voice, sizeof fc->voice, "%s", fld[5]); snprintf(fc->lang, sizeof fc->lang, "%s", fld[6]); snprintf(fc->effect, sizeof fc->effect, "%s", fld[7]);
        snprintf(fc->sheet, sizeof fc->sheet, "%s", fld[1]); fc->col = atoi(fld[2]); fc->row = atoi(fld[3]);
        g_nfaces++;
    }
    fclose(f); return 1;
}
static const face_t *find_face(const char *key) { for (int i = 0; i < g_nfaces; i++) if (!strcmp(g_faces[i].key, key)) return &g_faces[i]; return NULL; }
static int resolve_voices(int nr, char frow[][48]) {
    int any = 0; for (int i = 0; i < nr; i++) if (frow[i][0]) any = 1;
    if (!any) fprintf(stderr, "video_op: WARNING no FACE line in this manifest: the voice is the old default af_heart, NOT a face voice\n");
    for (int i = 0; i < nr; i++) {
        if (!any) { snprintf(rvoice[i], sizeof rvoice[0], "%s", "af_heart"); snprintf(rlang[i], sizeof rlang[0], "%s", "en-us"); snprintf(reff[i], sizeof reff[0], "%s", "-"); continue; }
        if (!frow[i][0]) { fprintf(stderr, "video_op: row %d has no FACE, but other rows do: every row needs a face (no default voice)\n", i + 1); return 0; }
        if (!g_faces_path[0]) { fprintf(stderr, "video_op: FACE rows need --faces <tutorial_faces.pdl>\n"); return 0; }
        const face_t *fc = find_face(frow[i]);
        if (!fc) { fprintf(stderr, "video_op: row %d: face %s has no row in %s (add a row; a face is never given a default voice)\n", i + 1, frow[i], g_faces_path); return 0; }
        if (strcmp(fc->effect, "-") && strcmp(fc->effect, "deep")) { fprintf(stderr, "video_op: face %s: effect %s is not - or deep\n", frow[i], fc->effect); return 0; }
        if (strcmp(fc->lang, "en-us") && strcmp(fc->lang, "en-gb")) { fprintf(stderr, "video_op: face %s: lang %s is not en-us or en-gb\n", frow[i], fc->lang); return 0; }
        snprintf(rvoice[i], sizeof rvoice[0], "%s", fc->voice); snprintf(rlang[i], sizeof rlang[0], "%s", fc->lang); snprintf(reff[i], sizeof reff[0], "%s", fc->effect);
    }
    return 1;
}
static int cmd_render(const char *outdir, int captions, int notts) {
    char mpath[P], tmp[P], ln[8192]; snprintf(mpath, sizeof mpath, "%s/manifest.txt", outdir); snprintf(tmp, sizeof tmp, "%s/.t", outdir); mk(tmp);
    FILE *f = fopen(mpath, "r"); if (!f) { fprintf(stderr, "video_op: no %s\n", mpath); return 1; }
    static char file[MAXR][160], cap[MAXR][2048], sub[MAXR][2048], frow[MAXR][48]; static double secs[MAXR], hold[MAXR]; int nr = 0; char cur_face[48] = "";
    while (fgets(ln, sizeof ln, f) && nr < MAXR) { char *t = trim(ln); if (!*t || *t == '#') continue;
        if (!strncmp(t, "FACE |", 6)) { snprintf(cur_face, sizeof cur_face, "%s", trim(strchr(t, '|') + 1)); continue; }
        char *a = strchr(t, '|'); if (!a) continue; *a = 0; char *b = strchr(a + 1, '|'); if (!b) continue; *b = 0;
        snprintf(file[nr], sizeof file[0], "%s", trim(t)); secs[nr] = atof(a + 1); if (secs[nr] <= 0) secs[nr] = 6; snprintf(cap[nr], sizeof cap[0], "%s", trim(b + 1));
        snprintf(frow[nr], sizeof frow[0], "%s", cur_face);
        /* 2026-12-11: an optional 4th column is the on-screen SUBTITLE (another language from the spoken caption, house rule); the spoken text stays the caption */
        sub[nr][0] = 0; { char *s2 = strchr(cap[nr], '|'); if (s2) { char keep[2048]; *s2 = 0; snprintf(sub[nr], sizeof sub[0], "%s", trim(s2 + 1)); snprintf(keep, sizeof keep, "%s", trim(cap[nr])); snprintf(cap[nr], sizeof cap[0], "%s", keep); } }
        nr++; }
    fclose(f); if (!nr) { fprintf(stderr, "video_op: manifest has no rows\n"); return 1; }
    if (g_faces_path[0] && !load_faces(g_faces_path)) return 1;
    if (!resolve_voices(nr, frow)) return 1;
    if (g_plan) { for (int i = 0; i < nr; i++) printf("ROW|%d|%s|%s|%s|%.2f|%s|%s\n", i + 1, file[i], rvoice[i], reff[i], secs[i], frow[i][0] ? frow[i] : "-", rlang[i]);
        { char *rm[] = { "rm", "-rf", tmp, NULL }; run(rm, NULL); } return 0; }
    for (int i = 0; i < nr; i++) if (frow[i][0] && !g_face_dir[0]) { fprintf(stderr, "video_op: row %d has a FACE: the picture needs --face-dir <folder of RPG Maker face sheets>\n", i + 1); return 1; }
    const char *host = getenv("PRESENT_TTS_HOST"); int tts = !notts && host && host[0];
    if (!notts && !tts) fprintf(stderr, "video_op: PRESENT_TTS_HOST is not set: making a SILENT video\n");
    for (int i = 0; i < nr; i++) {
        char src[P], dst[P], wav[P], tf[P]; snprintf(src, sizeof src, "%s/snapshots/%s", outdir, file[i]); snprintf(dst, sizeof dst, "%s/f%02d.png", tmp, i); snprintf(wav, sizeof wav, "%s/n%02d.wav", tmp, i);
        if (access(src, R_OK) != 0) { fprintf(stderr, "video_op: manifest names a missing snapshot: %s\n", src); return 1; }
        char flt[2048]; size_t fl = (size_t)snprintf(flt, sizeof flt, "scale=1280:-2");
        int sublines = 1;
        if (captions && sub[i][0]) {   /* a subtitle column: a CJK font, wrapped by characters (wrap_utf8) */
            char wsub[4096]; sublines = wrap_utf8(sub[i], 50, wsub, sizeof wsub);
            snprintf(tf, sizeof tf, "%s/c%02d.txt", tmp, i); wfile(tf, wsub); snprintf(flt + fl, sizeof flt - fl, ",drawtext=fontfile=%s:textfile=%s:fontsize=22:fontcolor=white:box=1:boxcolor=black@0.65:boxborderw=10:x=(w-text_w)/2:y=h-text_h-24", FJ, tf); }
        else if (captions && cap[i][0]) { char L[8][200]; int nl = wrap(cap[i], 78, L, 8); char txt[2048] = ""; for (int k = 0; k < nl; k++) { strncat(txt, L[k], sizeof txt - strlen(txt) - 2); if (k + 1 < nl) strcat(txt, "\n"); }
            snprintf(tf, sizeof tf, "%s/c%02d.txt", tmp, i); wfile(tf, txt); snprintf(flt + fl, sizeof flt - fl, ",drawtext=fontfile=%s:textfile=%s:fontsize=22:fontcolor=white:box=1:boxcolor=black@0.65:boxborderw=10:x=(w-text_w)/2:y=h-text_h-24", FR, tf); }
        /* 2026-12-13: a row with a FACE gets its face picture: the cell of the sheet, overlaid bottom right (clear of the subtitle) */
        char fcf[2 * P] = ""; if (frow[i][0]) { const face_t *fc = find_face(frow[i]); char sheetp[2 * P], cr[200], fcx[4096];
            snprintf(fcf, sizeof fcf, "%s/face%02d.png", tmp, i); snprintf(sheetp, sizeof sheetp, "%s/%s.png", g_face_dir, fc->sheet);
            snprintf(cr, sizeof cr, "crop=iw/4:ih/2:(iw/4)*%d:(ih/2)*%d,scale=%d:%d", fc->col, fc->row, FACE_PX, FACE_PX);
            char *fa[] = { "nice", "-n", "15", "ffmpeg", "-y", "-loglevel", "error", "-i", sheetp, "-vf", cr, "-frames:v", "1", fcf, NULL };
            if (run(fa, NULL) != 0) { fprintf(stderr, "video_op: row %d: could not crop face %s from %s\n", i + 1, frow[i], sheetp); return 1; }
            snprintf(fcx, sizeof fcx, "[0:v]%s[bg];[bg][1:v]overlay=x=main_w-overlay_w-%d:y=main_h-overlay_h-%d[v]", flt, FACE_MARGIN, FACE_LIFT + 34 * (sublines - 1));
            char *av[] = { "nice", "-n", "15", "ffmpeg", "-y", "-loglevel", "error", "-i", src, "-i", fcf, "-filter_complex", fcx, "-map", "[v]", "-frames:v", "1", dst, NULL };
            if (run(av, NULL) != 0) { fprintf(stderr, "video_op: ffmpeg could not prepare frame %d\n", i + 1); return 1; } }
        else {
        char *av[] = { "nice", "-n", "15", "ffmpeg", "-y", "-loglevel", "error", "-i", src, "-vf", flt, "-frames:v", "1", dst, NULL };
        if (run(av, NULL) != 0) { fprintf(stderr, "video_op: ffmpeg could not prepare frame %d\n", i + 1); return 1; } }
        hold[i] = secs[i];
        if (tts && cap[i][0]) { static char e[4096]; b64(cap[i], e); char rc[4400]; fprintf(stderr, "video_op: row %d voice %s lang %s effect %s face %s\n", i + 1, rvoice[i], rlang[i], reff[i], frow[i][0] ? frow[i] : "-"); snprintf(rc, sizeof rc, "cd ~/house-tts && PYTHONPATH=lib nice -n 10 python3 one_line.py %s %s 4 %s", e, rvoice[i], rlang[i]);
            char *tv[] = { "ssh", "-n", "-o", "BatchMode=yes", "-o", "ConnectTimeout=6", (char *)host, rc, NULL };
            if (run(tv, wav) != 0) { fprintf(stderr, "video_op: narration failed for row %d (ssh to %s)\n", i + 1, host); return 1; }
            FILE *w = fopen(wav, "rb"); char h[4] = ""; if (w) { if (fread(h, 1, 4, w) != 4) h[0] = 0; fclose(w); } if (strncmp(h, "RIFF", 4)) { fprintf(stderr, "video_op: row %d: the narration machine returned no wav\n", i + 1); return 1; }
            double d = wav_len(wav, tmp); if (d + 0.6 > hold[i]) hold[i] = d + 0.6; }
        else wav[0] = 0; (void)wav; }
    char lst[P]; snprintf(lst, sizeof lst, "%s/list.txt", tmp); FILE *l = fopen(lst, "w"); if (!l) return 1;
    for (int i = 0; i < nr; i++) fprintf(l, "file '%s/f%02d.png'\nduration %.2f\n", tmp, i, hold[i]); fprintf(l, "file '%s/f%02d.png'\n", tmp, nr - 1); fclose(l);      /* the concat demuxer ignores the last duration: repeat the last file */
    char *av[200]; int ac = 0; char out[P], flc[8192] = ""; snprintf(out, sizeof out, "%s/video.mp4", outdir); size_t fl = 0; int na = 0;
    av[ac++] = "nice"; av[ac++] = "-n"; av[ac++] = "15"; av[ac++] = "ffmpeg"; av[ac++] = "-y"; av[ac++] = "-loglevel"; av[ac++] = "error"; av[ac++] = "-f"; av[ac++] = "concat"; av[ac++] = "-safe"; av[ac++] = "0"; av[ac++] = "-i"; av[ac++] = lst;
    static char wavs[MAXR][P]; char cat[2048] = "";
    if (tts) { for (int i = 0; i < nr; i++) { snprintf(wavs[i], sizeof wavs[0], "%s/n%02d.wav", tmp, i); if (access(wavs[i], R_OK) != 0 || !cap[i][0]) continue; av[ac++] = "-i"; av[ac++] = wavs[i]; na++;
            fl += (size_t)snprintf(flc + fl, sizeof flc - fl, "[%d:a]%sapad=whole_dur=%.2f[a%d];", na, !strcmp(reff[i], "deep") ? "asetrate=19200,aresample=24000,atempo=1.25," : "", hold[i], na - 1); char one[16]; snprintf(one, sizeof one, "[a%d]", na - 1); strncat(cat, one, sizeof cat - strlen(cat) - 1); }
        if (na) { snprintf(flc + fl, sizeof flc - fl, "%sconcat=n=%d:v=0:a=1[aout]", cat, na); av[ac++] = "-filter_complex"; av[ac++] = flc; av[ac++] = "-map"; av[ac++] = "0:v"; av[ac++] = "-map"; av[ac++] = "[aout]"; av[ac++] = "-c:a"; av[ac++] = "aac"; } }
    static char tot[24]; { double sum = 0; for (int i = 0; i < nr; i++) sum += hold[i]; snprintf(tot, sizeof tot, "%.2f", sum); }
    av[ac++] = "-t"; av[ac++] = tot; av[ac++] = "-vf"; av[ac++] = "fps=25";      /* 2026-11-09: NOT `-r 25`: after the concat demuxer an output -r dropped the later pictures' holds (a 9.68 s narration over a 5.72 s picture track, 143 frames instead of 242); the fps filter keeps every hold. Case video_sync. */      /* the concat demuxer gives the repeated last file an unspecified length: cut at the exact sum of the holds */ av[ac++] = "-c:v"; av[ac++] = "libx264"; av[ac++] = "-pix_fmt"; av[ac++] = "yuv420p"; av[ac++] = out; av[ac] = NULL;      /* no -shortest: both streams are exactly the sum of the holds */
    if (run(av, NULL) != 0) { fprintf(stderr, "video_op: the final ffmpeg failed\n"); return 1; }
    { char *rm[] = { "rm", "-rf", tmp, NULL }; run(rm, NULL); }      /* 9 frames and every narration wav were left in <outdir>/.t (8.9 MB in XO): scratch, removed once the video is written */
    printf("video=%s rows=%d narrated=%d\n", out, nr, na); return 0;
}
int main(int argc, char **argv) {
    if (argc >= 4 && !strcmp(argv[1], "deck")) return cmd_deck(argv[2], argv[3]);
    if (argc >= 3 && (!strcmp(argv[1], "render") || !strcmp(argv[1], "plan"))) {
        int c = 0, n = 0; for (int i = 3; i < argc; i++) { if (!strcmp(argv[i], "--captions")) c = 1; else if (!strcmp(argv[i], "--no-tts")) n = 1; else if (!strcmp(argv[i], "--faces") && i + 1 < argc) snprintf(g_faces_path, sizeof g_faces_path, "%s", argv[++i]); else if (!strcmp(argv[i], "--face-dir") && i + 1 < argc) snprintf(g_face_dir, sizeof g_face_dir, "%s", argv[++i]); else { fprintf(stderr, "video_op: unknown option %s\n", argv[i]); return 2; } }
        if (!strcmp(argv[1], "plan")) { g_plan = 1; n = 1; }      /* plan: the voice and effect of each row, no TTS, no video */
        return cmd_render(argv[2], c, n); }
    fprintf(stderr, "usage: video_op deck <deck.txt> <outdir> | render <outdir> [--captions] [--no-tts] [--faces <tutorial_faces.pdl>] [--face-dir <RPG Maker faces folder>] | plan <outdir> --faces <tutorial_faces.pdl>\n"); return 2;
}
