/* tutorial_film_op.c - P1 of the tutorial video pipeline (D223, design: TUTORIAL-HARNESS-... section 18). A film is DERIVED from a lesson's own steps and its lines file; this op has
 * one verb per stage so a harness case, an FSM node or an AI tool call can run any stage alone. It reuses the data readers of tutorial_video_op.c (text-included, one authority).
 *
 *   tutorial_film_op <house> frames  <book> <video-id> <outdir> [--shots <dir> [--fallback slides]]   one captioned PNG per STEP + script.tsv + job.json. Slides are drawn from the lesson text;
 *                                                                                 with --shots the real window photos <dir>/<step>.png are used instead. Captions are burned in
 *                                                                                 here (this machine has drawtext), so the render host needs no text filters.
 *   tutorial_film_op <house> narrate <book> <video-id> <outdir> --host <user@host>   English voice (Kokoro, on the render host) -> outdir/parts/NNNN.wav
 *   tutorial_film_op <house> assemble <book> <video-id> <outdir>                  one clip per line (picture held for the audio length + 0.7 s), concat -> film.mp4, film.mp3
 *   tutorial_film_op <house> deliver <book> <video-id> <outdir> [--out <dir>] [--date YYYY-MM-DD]   COPY film.mp4/.mp3 to the folder of `tutorial_video_op dest`; never overwrites
 *   tutorial_film_op <house> make    <book> <video-id> <outdir> --host H [--shots d] [--out d] [--date d]   frames, narrate, assemble, deliver in order
 *
 * Language rule (presentations doc 3b): the voice is English, the Japanese text is the subtitle, never the same language twice. The job name carries a hash of the job file, so a
 * changed word is a NEW remote job (render_lines.py never re-renders an existing part: a stale name would serve old audio).
 * Exit: 0 ok, 2 usage / unsafe word, 3 a needed file or tool is missing, 4 the recipe data is invalid (tutorial_video_op check), 5 would overwrite, 6 a stage failed.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o ops/+x/tutorial_film_op.+x ops/tutorial_film_op.c */
#define TV_NO_MAIN
#include "tutorial_video_op.c"
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct { char n[16], head[256], text[1024], cmd[1024], en[512], ja[512]; } Step;
static Step st[MAXP];
static int nst;

static int run(char *const av[]) {
    pid_t p = fork(); if (p < 0) return 127;
    if (!p) { execvp(av[0], av); _exit(127); }
    int s = 0; if (waitpid(p, &s, 0) < 0) return 127;
    return WIFEXITED(s) ? WEXITSTATUS(s) : 128;
}
static int path_ok(const char *s) {
    if (!*s || strlen(s) > 300 || strstr(s, "..")) return 0;
    for (; *s; s++) if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == '_' || *s == '/' || *s == '.' || *s == '-')) return 0;
    return 1;
}
static int host_ok(const char *s) {
    if (!*s || strlen(s) > 80) return 0;
    for (; *s; s++) if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == '_' || *s == '@' || *s == '.' || *s == '-')) return 0;
    return 1;
}
static int write_text(const char *path, const char *s) { FILE *f = fopen(path, "w"); if (!f) return 0; fputs(s, f); fclose(f); return 1; }

/* wrap at width characters (UTF-8 code points), at a space when there is one in the line, else hard */
static void wrap(const char *in, int width, char *out, size_t cap) {
    size_t o = 0, ls = 0; int col = 0; long lastsp = -1;
    for (const unsigned char *p = (const unsigned char *)in; *p && o + 4 < cap; p++) {
        int cont = (*p & 0xC0) == 0x80;
        if (!cont && col >= width && *p != ' ') {
            if (lastsp >= (long)ls) { out[lastsp] = '\n'; ls = (size_t)lastsp + 1; col = 0; for (size_t k = ls; k < o; k++) if ((out[k] & 0xC0) != 0x80) col++; }
            else { out[o++] = '\n'; ls = o; col = 0; }
        }
        if (*p == ' ') lastsp = (long)o;
        out[o++] = (char)*p; if (!cont) col++;
    }
    out[o] = 0;
}
static void jclean(const char *in, char *out, size_t cap) {
    size_t o = 0; for (; *in && o + 2 < cap; in++) out[o++] = (*in == '"' || *in == '\\' || *in == '\n' || *in == '\r') ? ' ' : *in;
    out[o] = 0;
}

static int load_steps(const char *bdir, const Vid *v) {
    const char *lf = lesson_file(v->lesson); if (!lf) return 4;
    char p[PATH_MAX * 2]; snprintf(p, sizeof p, "%s/%s", bdir, lf); FILE *fp = fopen(p, "r"); if (!fp) return 3;
    static char ln[LN]; char *f[NF]; nst = 0;
    while (fgets(ln, sizeof ln, fp)) {
        if (ln[0] == 35) continue;
        int n = split(ln, f);
        if (!strcmp(f[0], "STEP") && n >= 4 && nst < MAXP) {
            Step *s = &st[nst++]; memset(s, 0, sizeof *s);
            snprintf(s->n, sizeof s->n, "%s", f[1]); snprintf(s->head, sizeof s->head, "%s", f[2]); snprintf(s->text, sizeof s->text, "%s", f[3]);
            for (int i = 4; i < n; i++) { size_t l = strlen(s->cmd); snprintf(s->cmd + l, sizeof s->cmd - l, "%s%s", i > 4 ? " | " : "", f[i]); }
            if (!strcmp(s->cmd, "-")) s->cmd[0] = 0;   /* a story step has no key: "-" means none, not a command to print */
        }
    }
    fclose(fp);
    snprintf(p, sizeof p, "%s/%s", bdir, v->lines); fp = fopen(p, "r"); if (!fp) return 3;
    while (fgets(ln, sizeof ln, fp)) {
        if (ln[0] == 35) continue;
        int n = split(ln, f);
        if (!strcmp(f[0], "LINE") && n >= 4) for (int i = 0; i < nst; i++) if (!strcmp(st[i].n, f[1])) { snprintf(st[i].en, sizeof st[i].en, "%s", f[2]); snprintf(st[i].ja, sizeof st[i].ja, "%s", f[3]); }
    }
    fclose(fp); return nst ? 0 : 4;
}

/* THE VOICE FOLLOWS THE FACE (owner rule, presentations doc 13e): the voice, language and effect of a face come from the data file _shared-lib/tutorial_faces.pdl; a face with no row is refused */
static const char *g_house;
static int face_voice(const char *sheet, int col, int row, char *voice, char *lang, char *effect, char *kind) {
    char p[PATH_MAX * 2]; snprintf(p, sizeof p, "%s/&.widgits/_shared-lib/tutorial_faces.pdl", g_house);
    FILE *fp = fopen(p, "r"); if (!fp) { fprintf(stderr, "tutorial_film_op: cannot read %s\n", p); return 3; }
    static char ln[LN]; char *f[NF]; int found = 0;
    while (!found && fgets(ln, sizeof ln, fp)) {
        if (ln[0] == 35) continue;
        int n = split(ln, f);
        if (strcmp(f[0], "FACE") || n < 8) continue;
        if (!strcmp(f[1], sheet) && atoi(f[2]) == col && atoi(f[3]) == row) {
            snprintf(kind, 16, "%s", f[4]); snprintf(voice, 32, "%s", f[5]); snprintf(lang, 16, "%s", f[6]); snprintf(effect, 16, "%s", f[7]); found = 1;
        }
    }
    fclose(fp);
    if (!found) { fprintf(stderr, "tutorial_film_op: no voice for face %s %d %d in tutorial_faces.pdl (add a FACE row; no default voice is ever used)\n", sheet, col, row); return 4; }
    if (!word_ok(voice) || !word_ok(lang) || (strcmp(effect, "-") && strcmp(effect, "deep"))) { fprintf(stderr, "tutorial_film_op: bad voice row for %s %d %d\n", sheet, col, row); return 4; }
    return 0;
}

static Vid *find_vid(const char *id) { for (int i = 0; i < nv; i++) if (!strcmp(vid[i].id, id) && vid[i].lesson[0]) return &vid[i]; return NULL; }

static void cjk_font(char *out, size_t n) {
    out[0] = 0; FILE *p = popen("fc-match -f '%{file}' 'Noto Sans CJK JP'", "r");
    if (p) { if (!fgets(out, (int)n, p)) out[0] = 0; pclose(p); }
    if (!path_ok(out)) snprintf(out, n, "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf");
}

static int v_frames(const char *bdir, Vid *v, const char *od, const char *shots, int fallback) {
    if (!path_ok(od) || (shots && !path_ok(shots))) { fprintf(stderr, "tutorial_film_op: unsafe folder name\n"); return 2; }
    int rc = do_check(bdir); if (rc) return 4;
    rc = load_steps(bdir, v); if (rc) return rc;
    char d[PATH_MAX * 2], cjk[512]; cjk_font(cjk, sizeof cjk);
    char *mk1[] = {"mkdir", "-p", d, NULL};
    snprintf(d, sizeof d, "%s/png", od); if (run(mk1)) return 6;
    snprintf(d, sizeof d, "%s/txt", od); if (run(mk1)) return 6;
    /* THE NARRATOR FACE (owner rule, presentations doc 3c: every voiced film has one, a NEW random Monster or Evil face per film unless the VIDEO row fixes a cell): cropped from the RPG Maker faces
     * sheet (4 x 2 cells of 144 px), MIRRORED so it faces the text, scaled to 112 (it is overlaid at x=1160 of 1280). The pick is printed and written to face.txt, so it can be logged as a FACELOG row. */
    char sheet[64] = "Monster"; int fcol = 0, frow = 0;
    if (!strcmp(v->face, "random")) { srand((unsigned)time(NULL) ^ ((unsigned)getpid() << 8)); snprintf(sheet, sizeof sheet, "%s", (rand() % 2) ? "Evil" : "Monster"); int cell = rand() % 8; fcol = cell % 4; frow = cell / 4; }
    else { char *c1 = strchr(v->face, ':'); size_t sl = (size_t)(c1 - v->face); snprintf(sheet, sizeof sheet, "%.*s", (int)sl, v->face); fcol = c1[1] - '0'; frow = c1[3] - '0'; }
    const char *fdir = getenv("TUTORIAL_FACES_DIR"); if (!fdir || !*fdir) fdir = "/home/no/Desktop/github/work/NNEST-12.00/#.NNEST_ASSETS/rmmv-www-img/faces";
    char fsheet[PATH_MAX * 2], facepng[PATH_MAX * 2], facetxt[PATH_MAX * 2], fvf[160];
    snprintf(fsheet, sizeof fsheet, "%s/%s.png", fdir, sheet); snprintf(facepng, sizeof facepng, "%s/face.png", od); snprintf(facetxt, sizeof facetxt, "%s/face.txt", od);
    if (access(fsheet, R_OK)) { fprintf(stderr, "tutorial_film_op: no faces sheet %s\n", fsheet); return 3; }
    snprintf(fvf, sizeof fvf, "crop=144:144:%d:%d,hflip,scale=112:112:flags=neighbor", 144 * fcol, 144 * frow);
    char *fav[] = {"ffmpeg", "-v", "error", "-y", "-i", fsheet, "-vf", fvf, "-frames:v", "1", facepng, NULL}; if (run(fav)) { fprintf(stderr, "tutorial_film_op: could not cut the face\n"); return 6; }
    { char fl[200]; snprintf(fl, sizeof fl, "face sheet=%s col=%d row=%d", sheet, fcol, frow); write_text(facetxt, fl); printf("%s\n", fl); }
    char vname[32], vlang[16], veff[16], vkind[16];
    if ((rc = face_voice(sheet, fcol, frow, vname, vlang, veff, vkind))) return rc;
    { char vp[PATH_MAX * 2], vl[200]; snprintf(vp, sizeof vp, "%s/voice.txt", od); snprintf(vl, sizeof vl, "kind=%s voice=%s lang=%s effect=%s", vkind, vname, vlang, veff); write_text(vp, vl); printf("%s\n", vl); }
    char sp[PATH_MAX * 2], jp[PATH_MAX * 2]; snprintf(sp, sizeof sp, "%s/script.tsv", od); snprintf(jp, sizeof jp, "%s/job.json", od);
    FILE *sf = fopen(sp, "w"), *jf = fopen(jp, "w"); if (!sf || !jf) return 6;
    fprintf(jf, "{\"pause_ms\":450,\"lines\":[");
    const char *DJ = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", *DB = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", *DM = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf";
    for (int i = 0; i < nst; i++) {
        Step *s = &st[i]; char nn[16]; snprintf(nn, sizeof nn, "%04d", i + 1);
        char tp[PATH_MAX * 2], png[PATH_MAX * 2], buf[2048], w[2400], flt[24000]; flt[0] = 0;
        snprintf(buf, sizeof buf, "step %.15s of %d", s->n, nst);
        snprintf(tp, sizeof tp, "%s/txt/%s_l.txt", od, nn); write_text(tp, buf);
        snprintf(flt + strlen(flt), sizeof flt - strlen(flt), "drawtext=fontfile=%s:textfile=%s:fontsize=24:fontcolor=0x9a9ab8:x=w-text_w-40:y=24", DJ, tp);
        char hp[PATH_MAX * 2], xp[PATH_MAX * 2], cp[PATH_MAX * 2], jpth[PATH_MAX * 2];
        /* a step is a real PHOTO when <shots>/<step>.png exists; with fallback (--fallback slides) a step with no photo becomes a lesson SLIDE, without it the missing photo is an error (exit 3): never silent */
        char shot[PATH_MAX * 2]; int photo = 0;
        if (shots) {
            snprintf(shot, sizeof shot, "%s/%.15s.png", shots, s->n); photo = !access(shot, R_OK);
            if (!photo && !fallback) { fprintf(stderr, "tutorial_film_op: missing photo %s\n", shot); return 3; }
        }
        printf("step %s: %s\n", s->n, photo ? "photo" : "slide");
        if (!photo) {
            snprintf(hp, sizeof hp, "%s/txt/%s_h.txt", od, nn); wrap(s->head, 34, w, sizeof w); write_text(hp, w);
            snprintf(xp, sizeof xp, "%s/txt/%s_t.txt", od, nn); wrap(s->text, 50, w, sizeof w); write_text(xp, w);
            snprintf(flt + strlen(flt), sizeof flt - strlen(flt), ",drawtext=fontfile=%s:textfile=%s:fontsize=46:fontcolor=white:x=60:y=70", DB, hp);
            snprintf(flt + strlen(flt), sizeof flt - strlen(flt), ",drawtext=fontfile=%s:textfile=%s:fontsize=30:fontcolor=0xe8e8f0:line_spacing=10:x=60:y=170", DJ, xp);
            if (s->cmd[0]) {
                snprintf(buf, sizeof buf, "%s %s", v->cmdlabel, s->cmd); wrap(buf, 74, w, sizeof w);
                snprintf(cp, sizeof cp, "%s/txt/%s_c.txt", od, nn); write_text(cp, w);
                snprintf(flt + strlen(flt), sizeof flt - strlen(flt), ",drawtext=fontfile=%s:textfile=%s:fontsize=24:fontcolor=0xffd866:line_spacing=6:x=60:y=430", DM, cp);
            }
        }
        wrap(s->ja, 30, w, sizeof w); snprintf(jpth, sizeof jpth, "%s/txt/%s_j.txt", od, nn); write_text(jpth, w);
        snprintf(flt + strlen(flt), sizeof flt - strlen(flt), ",drawtext=fontfile=%s:textfile=%s:fontsize=34:fontcolor=white:box=1:boxcolor=black@0.65:boxborderw=12:line_spacing=6:x=(w-text_w)/2:y=h-text_h-36", cjk, jpth);
        snprintf(png, sizeof png, "%s/png/%s.png", od, nn);
        int r;
        if (photo) {
            char vf[30000];
            snprintf(vf, sizeof vf, "scale=1280:620:force_original_aspect_ratio=decrease,pad=1280:720:(ow-iw)/2:0:0x101018,%s", flt);
            char fg[30500]; snprintf(fg, sizeof fg, "[0:v]%s[bg];[bg][1:v]overlay=1160:590", vf);
            char *av[] = {"ffmpeg", "-v", "error", "-y", "-i", shot, "-i", facepng, "-filter_complex", fg, "-frames:v", "1", png, NULL}; r = run(av);
        } else {
            char fg[24500]; snprintf(fg, sizeof fg, "[0:v]%s[bg];[bg][1:v]overlay=1160:590", flt);
            char *av[] = {"ffmpeg", "-v", "error", "-y", "-f", "lavfi", "-i", "color=c=0x1b1b2f:s=1280x720:d=1", "-i", facepng, "-filter_complex", fg, "-frames:v", "1", png, NULL}; r = run(av);
        }
        if (r) { fprintf(stderr, "tutorial_film_op: ffmpeg failed on step %s (exit %d)\n", s->n, r); return 6; }
        char en[1024]; jclean(s->en, en, sizeof en);
        fprintf(sf, "%s\t%s\t%s\t%s\n", s->n, png, s->en, s->ja);
        fprintf(jf, "%s{\"voice\":\"%s\",\"lang\":\"%s\",\"pieces\":[\"%s\"]}", i ? "," : "", vname, vlang, en);
    }
    fprintf(jf, "]}\n"); fclose(sf); fclose(jf);
    printf("frames=%d dir=%s\n", nst, od); return 0;
}

static int v_narrate(const char *od, const char *host) {
    if (!path_ok(od) || !host_ok(host)) { fprintf(stderr, "tutorial_film_op: unsafe folder or host\n"); return 2; }
    char jp[PATH_MAX * 2]; snprintf(jp, sizeof jp, "%s/job.json", od);
    unsigned long long h = 1469598103934665603ULL; if (!fnv_file(&h, jp)) { fprintf(stderr, "tutorial_film_op: no job.json (run frames first)\n"); return 3; }
    char name[40]; snprintf(name, sizeof name, "tv_%016llx", h);
    char dst[PATH_MAX * 2], cmd[PATH_MAX * 2], src[PATH_MAX * 2], parts[PATH_MAX * 2];
    snprintf(dst, sizeof dst, "%s:house-tts/%s.json", host, name);
    char *scp1[] = {"scp", "-q", "-o", "BatchMode=yes", jp, dst, NULL}; if (run(scp1)) { fprintf(stderr, "tutorial_film_op: could not copy the job to %s\n", host); return 6; }
    snprintf(cmd, sizeof cmd, "cd ~/house-tts && PY=$(ls -d py/cpython-3.11*/bin/python3.11 2>/dev/null | head -1); [ -n \"$PY\" ] || PY=python3; "
             "nice -n 15 env PYTHONPATH=$HOME/house-tts/lib $PY render_lines.py %s.json %s.wav --threads 2 > %s.log 2>&1; tail -1 %s.log", name, name, name, name);
    char *ssh1[] = {"ssh", "-n", "-o", "BatchMode=yes", (char *)host, cmd, NULL}; if (run(ssh1)) { fprintf(stderr, "tutorial_film_op: narration failed on %s\n", host); return 6; }
    snprintf(parts, sizeof parts, "%s/parts", od); char *rm1[] = {"rm", "-rf", parts, NULL}; run(rm1);
    snprintf(src, sizeof src, "%s:house-tts/parts/%s", host, name);
    char *scp2[] = {"scp", "-q", "-r", "-o", "BatchMode=yes", src, parts, NULL}; if (run(scp2)) { fprintf(stderr, "tutorial_film_op: could not fetch the audio\n"); return 6; }
    printf("narrated job=%s host=%s\n", name, host); return 0;
}

static double wav_seconds(const char *p) {
    char cmd[PATH_MAX * 3]; snprintf(cmd, sizeof cmd, "ffprobe -v error -show_entries format=duration -of csv=p=0 '%s'", p);
    FILE *f = popen(cmd, "r"); double d = 0; if (f) { if (fscanf(f, "%lf", &d) != 1) d = 0; pclose(f); } return d;
}

static int v_assemble(const char *od) {
    if (!path_ok(od)) return 2;
    char sp[PATH_MAX * 2]; snprintf(sp, sizeof sp, "%s/script.tsv", od); FILE *f = fopen(sp, "r"); if (!f) { fprintf(stderr, "tutorial_film_op: no script.tsv\n"); return 3; }
    int n = 0; static char ln[LN]; while (fgets(ln, sizeof ln, f)) n++; fclose(f);
    const char *af = "apad";   /* a monster face has the odd (deep) voice: pitch down about a fifth, speed restored (tutorial_faces.pdl, effect deep) */
    { char vp[PATH_MAX * 2], vl[200]; snprintf(vp, sizeof vp, "%s/voice.txt", od); FILE *vf = fopen(vp, "r"); if (vf) { if (fgets(vl, sizeof vl, vf) && strstr(vl, "effect=deep")) af = "asetrate=19200,aresample=24000,atempo=1.25,apad"; fclose(vf); } }
    char d[PATH_MAX * 2], lp[PATH_MAX * 2]; snprintf(d, sizeof d, "%s/clips", od); char *mk[] = {"mkdir", "-p", d, NULL}; if (run(mk)) return 6;
    snprintf(lp, sizeof lp, "%s/list.txt", od); FILE *lf = fopen(lp, "w"); if (!lf) return 6;
    for (int i = 1; i <= n; i++) {
        char png[PATH_MAX * 2], wav[PATH_MAX * 2], clip[PATH_MAX * 2], hold[32];
        snprintf(png, sizeof png, "%s/png/%04d.png", od, i); snprintf(wav, sizeof wav, "%s/parts/%04d.wav", od, i); snprintf(clip, sizeof clip, "%s/clips/%04d.mp4", od, i);
        if (access(wav, R_OK) || access(png, R_OK)) { fprintf(stderr, "tutorial_film_op: missing %s or %s\n", png, wav); fclose(lf); return 3; }
        double sec = wav_seconds(wav); if (sec <= 0) { fprintf(stderr, "tutorial_film_op: unreadable audio %s\n", wav); fclose(lf); return 6; }
        snprintf(hold, sizeof hold, "%.2f", sec + 0.7);
        /* D267 (animation in films): a step may carry an ANIMATED clip, <od>/anim/NNNN.mp4 (frames scrubbed with the engine film clock, see clip_shots_op and ANIMATION-CAPTURE-FILM-CLOCK-AND-CLIP-TOOLS). It plays over the picture
         * area (the top 540 rows of the 1280x720 frame, scaled and padded exactly like the still's photo so the geometry matches, and cropped above the subtitle box, which can start at about y=552) while the still keeps the caption band and the narrator face; the clip's last frame is held (tpad clone) for the narration. The step's
         * still should be the clip's LAST frame, so the hold is seamless. The step is exactly as long as the narration plus 0.7 s: a clip longer than that is CUT there, so keep clips short (an action is 0.3 to 2 s). */
        char anim[PATH_MAX * 2]; snprintf(anim, sizeof anim, "%s/anim/%04d.mp4", od, i);
        if (!access(anim, R_OK)) {
            static const char *fg = "[1:v]fps=30,scale=1280:620:force_original_aspect_ratio=decrease,pad=1280:720:(ow-iw)/2:0:0x101018,crop=1280:540:0:0,tpad=stop_mode=clone:stop_duration=30[a];[0:v][a]overlay=0:0[v]";
            char *avc[] = {"nice", "-n", "15", "ffmpeg", "-v", "error", "-y", "-threads", "2", "-loop", "1", "-framerate", "30", "-t", hold, "-i", png, "-i", anim, "-i", wav, "-filter_complex", (char *)fg, "-map", "[v]", "-map", "2:a", "-af", (char *)af,
                           "-c:v", "libx264", "-preset", "veryfast", "-pix_fmt", "yuv420p", "-c:a", "aac", "-ar", "44100", "-t", hold, clip, NULL};
            if (run(avc)) { fprintf(stderr, "tutorial_film_op: animated clip %d failed\n", i); fclose(lf); return 6; }
            fprintf(lf, "file '%s'\n", clip);
            continue;
        }
        char *av[] = {"nice", "-n", "15", "ffmpeg", "-v", "error", "-y", "-threads", "2", "-loop", "1", "-framerate", "30", "-t", hold, "-i", png, "-i", wav, "-af", (char *)af,
                      "-c:v", "libx264", "-preset", "veryfast", "-pix_fmt", "yuv420p", "-c:a", "aac", "-ar", "44100", "-t", hold, clip, NULL};
        if (run(av)) { fprintf(stderr, "tutorial_film_op: clip %d failed\n", i); fclose(lf); return 6; }
        fprintf(lf, "file '%s'\n", clip);
    }
    fclose(lf);
    char mp4[PATH_MAX * 2], mp3[PATH_MAX * 2]; snprintf(mp4, sizeof mp4, "%s/film.mp4", od); snprintf(mp3, sizeof mp3, "%s/film.mp3", od);
    char *c1[] = {"nice", "-n", "15", "ffmpeg", "-v", "error", "-y", "-f", "concat", "-safe", "0", "-i", lp, "-c", "copy", mp4, NULL};
    char *c2[] = {"nice", "-n", "15", "ffmpeg", "-v", "error", "-y", "-i", mp4, "-vn", "-ar", "44100", "-b:a", "96k", mp3, NULL};
    if (run(c1) || run(c2)) { fprintf(stderr, "tutorial_film_op: concat failed\n"); return 6; }
    printf("film=%s clips=%d\n", mp4, n); return 0;
}

/* human-readable names and the script beside the film (owner 2026-12-07: "films named more human readable, they can even drop the script in the same dir, artifacts are good") */
static void slugify(const char *in, char *out, size_t cap) {
    size_t o = 0; int dash = 0;
    for (; *in && o + 2 < cap; in++) {
        char c = *in; if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) { out[o++] = c; dash = 0; }
        else if (!dash && o) { out[o++] = '-'; dash = 1; }
    }
    while (o && out[o - 1] == '-') o--;
    out[o] = 0;
}
static int lesson_title(const char *bdir, const Vid *v, char *out, size_t n) {
    out[0] = 0; const char *lf = lesson_file(v->lesson); if (!lf) return 0;
    char p[PATH_MAX * 2]; snprintf(p, sizeof p, "%s/%s", bdir, lf); FILE *fp = fopen(p, "r"); if (!fp) return 0;
    static char ln[LN]; char *f[NF];
    while (!out[0] && fgets(ln, sizeof ln, fp)) { if (ln[0] == 35) continue; int k = split(ln, f); if (!strcmp(f[0], "LESSON") && k >= 3) snprintf(out, n, "%s", f[2]); }
    fclose(fp); return out[0] != 0;
}
static void srt_time(double t, char *b, size_t n) { long ms = (long)(t * 1000.0 + 0.5); snprintf(b, n, "%02ld:%02ld:%02ld,%03ld", ms / 3600000, (ms / 60000) % 60, (ms / 1000) % 60, ms % 1000); }
static void first_line(const char *path, char *out, size_t n) { out[0] = 0; FILE *f = fopen(path, "r"); if (f) { if (!fgets(out, (int)n, f)) out[0] = 0; fclose(f); } size_t l = strlen(out); while (l && (out[l - 1] == 10 || out[l - 1] == 13)) out[--l] = 0; }

static int v_deliver(const char *bdir, const char *book, Vid *v, const char *od, const char *out, const char *date, const char *name) {
    char dd[PATH_MAX * 2]; int r = dest_for(out ? out : v->out, date, dd, sizeof dd);
    if (r) { fprintf(stderr, "tutorial_film_op: bad out or date\n"); return r; }
    if (!strcmp(dd, "none")) { printf("delivered none\n"); return 0; }
    if (!path_ok(dd) && dd[0] != '/') return 2;
    if ((r = load_steps(bdir, v))) return r;
    char title[256], slug[160], base[200];
    if (name) { if (!word_ok(name) || strlen(name) > 120) { fprintf(stderr, "tutorial_film_op: --name must be a plain word (letters, digits, - and _)\n"); return 2; } snprintf(base, sizeof base, "%s", name); }
    else { lesson_title(bdir, v, title, sizeof title); slugify(title[0] ? title : v->id, slug, sizeof slug); snprintf(base, sizeof base, "%.40s-%.120s", book, slug); }
    char mp4s[PATH_MAX * 2], mp3s[PATH_MAX * 2], mp4d[PATH_MAX * 4], mp3d[PATH_MAX * 4], scd[PATH_MAX * 4], srd[PATH_MAX * 4];
    snprintf(mp4s, sizeof mp4s, "%s/film.mp4", od); snprintf(mp3s, sizeof mp3s, "%s/film.mp3", od);
    snprintf(mp4d, sizeof mp4d, "%s/0.%s.mp4", dd, base); snprintf(mp3d, sizeof mp3d, "%s/0.%s.mp3", dd, base);
    snprintf(scd, sizeof scd, "%s/0.%s.script.md", dd, base); snprintf(srd, sizeof srd, "%s/0.%s.ja.srt", dd, base);
    if (access(mp4s, R_OK) || access(mp3s, R_OK)) { fprintf(stderr, "tutorial_film_op: no film in %s (run assemble first)\n", od); return 3; }
    const char *all[] = {mp4d, mp3d, scd, srd};   /* all or nothing: if ANY of the four exists nothing is written */
    for (int i = 0; i < 4; i++) if (!access(all[i], F_OK)) { fprintf(stderr, "tutorial_film_op: %s exists; never overwritten\n", all[i]); return 5; }
    char *mk[] = {"mkdir", "-p", dd, NULL}; if (run(mk)) return 6;
    char *cp1[] = {"cp", mp4s, mp4d, NULL}, *cp2[] = {"cp", mp3s, mp3d, NULL}; if (run(cp1) || run(cp2)) return 6;
    char *cm1[] = {"cmp", "-s", mp4s, mp4d, NULL}; if (run(cm1)) { fprintf(stderr, "tutorial_film_op: the copy differs\n"); return 6; }
    /* the script: what is said and shown, step by step, for a user to read along or reuse */
    char facel[200], voicel[200], keyhex[40] = "-"; char fp1[PATH_MAX * 2], fp2[PATH_MAX * 2]; snprintf(fp1, sizeof fp1, "%s/face.txt", od); snprintf(fp2, sizeof fp2, "%s/voice.txt", od);
    first_line(fp1, facel, sizeof facel); first_line(fp2, voicel, sizeof voicel);
    { unsigned long long h = 1469598103934665603ULL; char p[PATH_MAX * 2]; const char *lf = lesson_file(v->lesson); int ok = lf != NULL;
      if (ok) { snprintf(p, sizeof p, "%s/%s", bdir, lf); ok = fnv_file(&h, p); }
      if (ok) { snprintf(p, sizeof p, "%s/%s", bdir, v->lines); ok = fnv_file(&h, p); }
      if (ok) { h = fnv(h, v->row, strlen(v->row)); snprintf(keyhex, sizeof keyhex, "%016llx", h); } }
    time_t now = time(NULL); struct tm tmv; localtime_r(&now, &tmv); char ds[32]; strftime(ds, sizeof ds, "%Y-%m-%d", &tmv);
    FILE *sc = fopen(scd, "w"); if (!sc) return 6;
    fprintf(sc, "# %s\n\nBook: %s. Video: %s. Made %s by tutorial_film_op (%d steps, %.1f s).\n\nNarrator: %s. Voice: %s.\nEnglish voice, Japanese subtitles (the voice matches the face, the other language is the subtitle).\nRecipe key: %s (changes when the lesson, the lines or the recipe row change).\n\n",
            title[0] ? title : v->id, book, v->id, ds, nst, wav_seconds(mp4s), facel, voicel, keyhex);
    for (int i = 0; i < nst; i++) {
        fprintf(sc, "## Step %s: %s\n\n", st[i].n, st[i].head);
        if (st[i].text[0]) fprintf(sc, "%s\n\n", st[i].text);
        if (st[i].cmd[0]) fprintf(sc, "%s `%s`\n\n", v->cmdlabel, st[i].cmd);
        fprintf(sc, "- English (spoken): %s\n- Japanese (subtitle): %s\n\n", st[i].en, st[i].ja);
    }
    fclose(sc);
    /* the Japanese subtitles as a timed .srt: each step shows for its audio length plus the 0.7 s hold, the same timing assemble used */
    FILE *sr = fopen(srd, "w"); if (!sr) return 6;
    double t = 0; int cues = 0;
    for (int i = 0; i < nst; i++) {
        char w[PATH_MAX * 2], a[40], b[40]; snprintf(w, sizeof w, "%s/parts/%04d.wav", od, i + 1);
        double d = wav_seconds(w); if (d <= 0) continue;
        srt_time(t, a, sizeof a); srt_time(t + d + 0.7, b, sizeof b);
        fprintf(sr, "%d\n%s --> %s\n%s\n\n", ++cues, a, b, st[i].ja); t += d + 0.7;
    }
    fclose(sr);
    printf("delivered %s\ndelivered %s\ndelivered %s\ndelivered %s\n", mp4d, mp3d, scd, srd);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 6) { fprintf(stderr, "usage: tutorial_film_op <house> frames|narrate|assemble|deliver|make <book> <video-id> <outdir> [--shots d] [--host H] [--out d] [--date d]\n"); return 2; }
    const char *house = argv[1], *verb = argv[2], *book = argv[3], *vidid = argv[4], *od = argv[5];
    const char *shots = NULL, *host = NULL, *out = NULL, *date = NULL, *name = NULL; int fallback = 0;
    for (int i = 6; i < argc; i += 2) {
        if (i + 1 >= argc) { fprintf(stderr, "tutorial_film_op: option %s needs a value\n", argv[i]); return 2; }
        if (!strcmp(argv[i], "--shots")) shots = argv[i + 1]; else if (!strcmp(argv[i], "--fallback")) { if (strcmp(argv[i + 1], "slides")) { fprintf(stderr, "tutorial_film_op: --fallback wants slides\n"); return 2; } fallback = 1; } else if (!strcmp(argv[i], "--host")) host = argv[i + 1];
        else if (!strcmp(argv[i], "--name")) name = argv[i + 1]; else if (!strcmp(argv[i], "--out")) out = argv[i + 1]; else if (!strcmp(argv[i], "--date")) date = argv[i + 1];
        else { fprintf(stderr, "tutorial_film_op: unknown option %s\n", argv[i]); return 2; }
    }
    if (!word_ok(book) || !word_ok(vidid)) { fprintf(stderr, "tutorial_film_op: unsafe name\n"); return 2; }
    g_house = house;
    char bdir[PATH_MAX * 2]; int rc = load_book(house, book, bdir, sizeof bdir); if (rc) return rc;
    Vid *v = find_vid(vidid); if (!v) { fprintf(stderr, "tutorial_film_op: no VIDEO row %s\n", vidid); return 4; }
    if (!strcmp(verb, "frames")) return v_frames(bdir, v, od, shots, fallback);
    if (!strcmp(verb, "narrate")) return host ? v_narrate(od, host) : 2;
    if (!strcmp(verb, "assemble")) return v_assemble(od);
    if (!strcmp(verb, "deliver")) return v_deliver(bdir, book, v, od, out, date, name);
    if (!strcmp(verb, "make")) {
        if (!host) return 2;
        if ((rc = v_frames(bdir, v, od, shots, fallback))) return rc;
        if ((rc = v_narrate(od, host))) return rc;
        if ((rc = v_assemble(od))) return rc;
        return v_deliver(bdir, book, v, od, out, date, name);
    }
    fprintf(stderr, "tutorial_film_op: unknown verb %s\n", verb); return 2;
}
