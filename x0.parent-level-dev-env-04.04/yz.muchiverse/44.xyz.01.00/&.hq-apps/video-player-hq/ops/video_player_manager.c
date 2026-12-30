/* video_player_manager.c - backend of video-player-hq: one video, played IN the window, sound and picture on one clock.
 *   run:    video_player_manager <house_root> <package_dir>      publishes video_player_ui.txt, reads video_player_action.txt by cursor
 *   probe:  video_player_manager --probe <file>                  prints the file check (harness hook, no window)
 * PICTURE: the renderer says how big its canvas is (<package_dir>/canvas_view.txt); ffmpeg decodes at exactly that size (aspect kept, black bars),
 *   so the frame is blitted 1:1 and never stretched. Frames go to /dev/shm (memory, not the disk); only the frame being shown is published.
 * SOUND: a forked child reads ffmpeg's PCM and writes it to PulseAudio itself, and reports how many seconds have been HEARD (written minus server latency).
 *   That is the clock the picture follows, so they stay in step. No sound track, or no sound server: a plain timer and a line saying so.
 * PAUSE stops the sound child and leaves the decoder blocked on its full pipe; the manager then sleeps in poll() with no timeout (zero wake-ups).
 * All fork+exec, no shell. Children die with the manager. Linux (inotify, /dev/shm, libpulse-simple). */
#define _GNU_SOURCE
#include <sys/mman.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <math.h>
#include <time.h>
#include <poll.h>
#include <dirent.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <sys/prctl.h>
#include <sys/inotify.h>
#include <pulse/simple.h>
#include <pulse/error.h>

#define RATE 48000
#define MAXFPS 30.0
#define LEAD 0.05      /* seconds a frame is published early: the window needs about this long to put it on screen */

static char pkg[1024], file[1024], shm[96], note[200], info1[200];
static double dur, src_fps = 25, fps = 25; static int vid_w, vid_h, has_audio;
static int box_w, box_h, fw, fh;              /* canvas box reported by the renderer; size of the frame being decoded */
static int playing, finished, need_still;     /* need_still: publish the next decoded frame even though paused */
static double pos;                            /* current position, seconds */
static double v_base; static long v_k;        /* the decoder started at v_base; the next frame is number v_k */
static pid_t vpid, apid; static int vfd = -1, afd = -1; static int v_eof;
#define NF 4         /* frame files <shm>/frame.0..3, a ring: up to 3 decoded ahead (one hand-off per frame was too late on a busy machine), a shown one is swapped with frame.raw */
static size_t fsize, fgot; static int nq, qh, ffd = -1;
static double anchor, a_from; static int anchored, a_tried;   /* pos = now - anchor once anchored */
static double a_started, a_prev; static int a_reports;
static volatile sig_atomic_t quit_flag;
static void on_term(int s) { (void)s; quit_flag = 1; }

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec / 1e9; }

/* ---------- file check ---------- */
static int capture(char *const argv[], char *out, size_t n) {
    int fd[2]; if (pipe(fd)) return -1; pid_t p = fork();
    if (p == 0) { dup2(fd[1], 1); int nul = open("/dev/null", O_WRONLY); dup2(nul, 2); close(fd[0]); close(fd[1]); execvp(argv[0], argv); _exit(127); }
    close(fd[1]); size_t k = 0; ssize_t r; while (k + 1 < n && (r = read(fd[0], out + k, n - 1 - k)) > 0) k += (size_t)r; out[k] = 0; close(fd[0]);
    int st; waitpid(p, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static const char *kv(const char *blob, const char *key, char *v, size_t n, int nth) {
    size_t kl = strlen(key); const char *p = blob; int seen = 0; v[0] = 0;
    while (*p) { const char *e = strchr(p, '\n'); size_t len = e ? (size_t)(e - p) : strlen(p);
        if (len > kl && !strncmp(p, key, kl) && p[kl] == '=') { if (seen++ == nth) { size_t m = len - kl - 1; if (m >= n) m = n - 1; memcpy(v, p + kl + 1, m); v[m] = 0; return v; } }
        if (!e) break;
        p = e + 1; }
    return NULL;
}
static char info[4][200]; static int ninfo;
static void check(const char *path) {
    ninfo = 0; dur = 0; vid_w = vid_h = 0; has_audio = 0; src_fps = 25;
    char out[4096], w[64], h[64], rate[64], vc[64] = "", ac[64] = "", durs[64], nf[64];
    char *const a[] = { "ffprobe", "-v", "error", "-show_entries", "format=duration:stream=codec_type,codec_name,width,height,avg_frame_rate,nb_frames", "-of", "default=nw=1", (char *)path, NULL };
    if (capture(a, out, sizeof out) != 0 || !out[0]) { snprintf(info[ninfo++], 200, "cannot read this file (ffprobe failed): not a video, or damaged"); return; }
    /* stream blocks come in file order, each as codec_name, codec_type, (width, height,) avg_frame_rate, nb_frames */
    for (int s = 0; s < 8; s++) { char t[32], c[64]; if (!kv(out, "codec_type", t, sizeof t, s)) break; kv(out, "codec_name", c, sizeof c, s);
        if (!strcmp(t, "video") && !vc[0]) { snprintf(vc, sizeof vc, "%s", c); kv(out, "avg_frame_rate", rate, sizeof rate, s); double n = 0, d = 1; if (sscanf(rate, "%lf/%lf", &n, &d) == 2 && n > 0 && d > 0) src_fps = n / d; kv(out, "nb_frames", nf, sizeof nf, s); }
        if (!strcmp(t, "audio") && !ac[0]) { snprintf(ac, sizeof ac, "%s", c); has_audio = 1; } }
    kv(out, "width", w, sizeof w, 0); kv(out, "height", h, sizeof h, 0); kv(out, "duration", durs, sizeof durs, 0);
    dur = atof(durs); vid_w = atoi(w); vid_h = atoi(h); long frames = atol(nf);
    snprintf(info[ninfo++], 200, "video %s %dx%d   audio %s   %.1f s   avg fps %.3g", vc[0] ? vc : "none", vid_w, vid_h, has_audio ? ac : "none", dur, src_fps);
    if (!vc[0]) snprintf(info[ninfo++], 200, "WARNING no video stream");
    else if (frames > 0 && dur > 5 && (double)frames / dur < 1.0) snprintf(info[ninfo++], 200, "WARNING only %ld video frames over %.0f s: sparse variable frame rate, some players stall or show nothing", frames, dur);
    else snprintf(info[ninfo++], 200, "check ok: frame rate looks regular");
}

/* ---------- children ---------- */
static void child_setup(int keep) {      /* own group, die with the parent, no stray descriptors, stdio to null */
    setpgid(0, 0); prctl(PR_SET_PDEATHSIG, SIGKILL); signal(SIGTERM, SIG_DFL); signal(SIGINT, SIG_DFL); signal(SIGPIPE, SIG_DFL);
    int nul = open("/dev/null", O_RDWR); dup2(nul, 0); dup2(nul, 2); if (keep != 1) dup2(nul, 1);
}
static void reap(pid_t *p) { if (*p > 0) { kill(-*p, SIGKILL); kill(*p, SIGKILL); int st; waitpid(*p, &st, 0); *p = 0; } }
static void video_stop(void) { if (ffd >= 0) { close(ffd); ffd = -1; } if (vfd >= 0) { close(vfd); vfd = -1; } reap(&vpid); fgot = 0; nq = qh = 0; v_eof = 0; }
static void audio_stop(void) { if (afd >= 0) { close(afd); afd = -1; } reap(&apid); anchored = 0; }

static void video_start(double at) {
    video_stop();
    if (!file[0] || vid_w <= 0 || vid_h <= 0) return;
    int bw = box_w > 0 ? box_w : 960, bh = box_h > 0 ? box_h : 540;
    fw = bw; fh = bh; fsize = (size_t)fw * fh * 4;
    double k = (double)fw / vid_w, k2 = (double)fh / vid_h; if (k2 < k) k = k2; if (k >= 1.0 && k < 1.1) k = 1.0;      /* a hair larger than the source: keep the video's own pixels */
    int sw = (int)(vid_w * k + 0.5), sh = (int)(vid_h * k + 0.5); if (sw > fw) sw = fw; if (sh > fh) sh = fh; if (sw < 2) sw = 2; if (sh < 2) sh = 2;
    fps = src_fps > MAXFPS ? MAXFPS : src_fps < 1 ? 1 : src_fps;
    if (dur > 0 && at > dur - 1.0 / fps) at = dur - 1.0 / fps;
    if (at < 0) at = 0;
    char ss[32], vf[200]; snprintf(ss, sizeof ss, "%.3f", at);
    snprintf(vf, sizeof vf, "fps=%.4f,scale=%d:%d:flags=lanczos,pad=%d:%d:%d:%d,setsar=1", fps, sw, sh, fw, fh, (fw - sw) / 2, (fh - sh) / 2);
    int fd[2]; if (pipe2(fd, O_CLOEXEC)) return;
    vpid = fork();
    if (vpid == 0) { child_setup(1); dup2(fd[1], 1);
        execlp("ffmpeg", "ffmpeg", "-nostdin", "-v", "error", "-ss", ss, "-i", file, "-map", "0:v:0", "-an", "-vf", vf, "-f", "rawvideo", "-pix_fmt", "rgba", "pipe:1", (char *)NULL); _exit(127); }
    close(fd[1]); vfd = fd[0]; fcntl(vfd, F_SETPIPE_SZ, 1 << 20); fcntl(vfd, F_SETFL, O_NONBLOCK);
    v_base = at; v_k = 0;
}

/* the sound child: ffmpeg -> PulseAudio; status lines on `out`: "t <seconds heard since `at`>", "done", "fail <why>" */
static int *g_vol;      /* 0..100, shared with the sound child so a change is heard at once */
static void audio_child(double at, int out) {
    int fd[2]; if (pipe(fd)) _exit(1);
    pid_t d = fork();
    if (d == 0) { setpgid(0, getppid()); prctl(PR_SET_PDEATHSIG, SIGKILL); dup2(fd[1], 1); close(fd[0]); close(fd[1]); close(out); char ss[32]; snprintf(ss, sizeof ss, "%.3f", at);
        execlp("ffmpeg", "ffmpeg", "-nostdin", "-v", "error", "-ss", ss, "-i", file, "-map", "0:a:0", "-vn", "-ac", "2", "-ar", "48000", "-f", "s16le", "pipe:1", (char *)NULL); _exit(127); }
    close(fd[1]);
    pa_sample_spec spec = { PA_SAMPLE_S16LE, RATE, 2 }; pa_buffer_attr at_ = { (uint32_t)-1, RATE * 4 / 10, (uint32_t)-1, (uint32_t)-1, (uint32_t)-1 };
    int err = 0; pa_simple *s = pa_simple_new(NULL, "lyfedesk video player", PA_STREAM_PLAYBACK, NULL, "video sound", &spec, NULL, &at_, &err);
    if (!s) { dprintf(out, "fail %s\n", pa_strerror(err)); _exit(1); }
    char buf[3840]; size_t have = 0; long long frames = 0; int n = 0; ssize_t r;
    while ((r = read(fd[0], buf + have, sizeof buf - have)) > 0) {
        have += (size_t)r; size_t whole = have - have % 4; if (!whole) continue;
        for (size_t i = 0; *g_vol < 100 && i < whole; i += 2) { short v; memcpy(&v, buf + i, 2); v = (short)(v * *g_vol / 100); memcpy(buf + i, &v, 2); }
        if (pa_simple_write(s, buf, whole, &err) < 0) { dprintf(out, "fail %s\n", pa_strerror(err)); _exit(1); }
        frames += (long long)(whole / 4); memmove(buf, buf + whole, have - whole); have -= whole;
        if (++n % 5 == 0) { pa_usec_t lat = pa_simple_get_latency(s, &err); dprintf(out, "t %.3f\n", (double)frames / RATE - (double)lat / 1e6); }
    }
    pa_simple_drain(s, &err); dprintf(out, "done\n"); pa_simple_free(s); _exit(0);
}
static void audio_start(double at) {
    audio_stop(); a_from = at; a_started = now(); a_prev = 0; a_reports = 0; a_tried = 1;
    if (!has_audio) { anchor = now() - at; anchored = 1; return; }
    int fd[2]; if (pipe2(fd, O_CLOEXEC)) return;
    apid = fork();
    if (apid == 0) { child_setup(0); signal(SIGPIPE, SIG_IGN); close(fd[0]); audio_child(at, fd[1]); _exit(0); }
    close(fd[1]); afd = fd[0]; fcntl(afd, F_SETFL, O_NONBLOCK);
}
static void audio_read(void) {
    char b[512]; ssize_t r;
    while (afd >= 0 && (r = read(afd, b, sizeof b - 1)) != -1) {
        if (r == 0) { close(afd); afd = -1; int st; if (apid > 0) { waitpid(apid, &st, 0); apid = 0; } break; }
        b[r] = 0;
        for (char *l = b; l && *l; ) { char *e = strchr(l, '\n'); if (e) *e = 0;
            if (l[0] == 't') { double a = now() - (a_from + atof(l + 2));     /* the first reports are wrong while a sleeping sound device wakes: trust the clock once two agree (or after 8 on a busy machine) */
                if (anchored) anchor = fabs(a - anchor) < 0.15 ? anchor + (a - anchor) * 0.2 : a;      /* reports jitter tens of ms under load: follow them smoothly */
                else if (++a_reports >= 8 || (a_prev && fabs(a - a_prev) < 0.04)) { anchor = a; anchored = 1; }
                a_prev = a; }
            else if (!strncmp(l, "fail", 4)) { snprintf(note, sizeof note, "NO SOUND: the sound system refused (%.100s)", l + 5); anchor = now() - pos; anchored = 1; }
            l = e ? e + 1 : NULL; }
    }
}

/* ---------- transport ---------- */
static void open_file(const char *path) {
    audio_stop(); video_stop(); playing = finished = 0; pos = 0; note[0] = 0; info1[0] = 0; file[0] = 0;
    struct stat sb; if (stat(path, &sb) || !S_ISREG(sb.st_mode)) { snprintf(note, sizeof note, "not a file: %.160s", path); return; }
    check(path);
    if (vid_w <= 0) { snprintf(note, sizeof note, "%.190s", ninfo ? info[0] : "cannot read this file"); return; }
    snprintf(file, sizeof file, "%s", path);
    if (!has_audio) snprintf(note, sizeof note, "This video has no sound track: it is silent in every player.");
    if (ninfo > 1 && !strncmp(info[1], "WARNING", 7)) snprintf(info1, sizeof info1, "%s", info[1]);
    need_still = 1; video_start(0);
}
static void pause_now(void) { playing = 0; audio_stop(); }
static void play_now(void) {
    if (!file[0]) return;
    if (finished) { finished = 0; pos = 0; need_still = 1; video_start(0); }
    else if (v_eof) video_start(pos);
    playing = 1; a_tried = 0;
}
static void seek_to(double s) {
    if (!file[0]) return;
    if (dur > 0 && s > dur - 0.2) s = dur - 0.2;
    if (s < 0) s = 0;
    audio_stop(); pos = s; finished = 0; a_tried = 0; need_still = 1; video_start(s);
}
static void do_cmd(char *line) {
    char *sp = strchr(line, ' '); char *arg = sp ? sp + 1 : ""; if (sp) *sp = 0;
    if (!strcmp(line, "add") || !strcmp(line, "open")) open_file(arg);
    else if (!strcmp(line, "toggle")) { if (playing) pause_now(); else play_now(); }
    else if (!strcmp(line, "play")) play_now();
    else if (!strcmp(line, "pause")) pause_now();
    else if (!strcmp(line, "restart")) { seek_to(0); play_now(); }
    else if (!strcmp(line, "back")) seek_to(pos - 5);
    else if (!strcmp(line, "fwd")) seek_to(pos + 5);
    else if (!strcmp(line, "seek")) seek_to(atof(arg) * dur);          /* arg = fraction of the bar clicked, 0..1 */
    else if (!strcmp(line, "volup") || !strcmp(line, "voldown")) { int v = *g_vol + (line[3] == 'u' ? 10 : -10); *g_vol = v < 0 ? 0 : v > 100 ? 100 : v; }
    else if (!strcmp(line, "volume")) { int v = (int)(atof(arg) * 100 + 0.5); *g_vol = v < 0 ? 0 : v > 100 ? 100 : v; }
    else if (!strcmp(line, "clear")) { audio_stop(); video_stop(); file[0] = 0; playing = finished = 0; pos = dur = 0; note[0] = info1[0] = 0; }
}

/* ---------- picture ---------- */
/* two files swapped in place: no 4 MB allocation per frame, and the reader never sees a half-written one */
static double shown_at;
static void slot_path(char *out, size_t n, int slot) { snprintf(out, n, "%s/frame.%d", shm, slot); }
static void show_frame(void) {
    shown_at = now();
    char p[160], t[160]; snprintf(p, sizeof p, "%s/frame.raw", shm); slot_path(t, sizeof t, qh);
    if (renameat2(AT_FDCWD, t, AT_FDCWD, p, RENAME_EXCHANGE)) rename(t, p);      /* first frame: there is nothing to swap with */
    static int rw, rh; if (rw != fw || rh != fh) { char r[160]; snprintf(r, sizeof r, "%s/frame.receipt.txt", shm); FILE *q = fopen(r, "w"); if (q) { fprintf(q, "frame_w=%d\nframe_h=%d\n", fw, fh); fclose(q); rw = fw; rh = fh; } }
}
static void read_frame(void) {
    while (vfd >= 0 && nq < NF - 1) {
        if (ffd < 0) { char t[160]; slot_path(t, sizeof t, (qh + nq) % NF); ffd = open(t, O_WRONLY | O_CREAT | O_CLOEXEC, 0600); if (ffd < 0) break; }
        loff_t at = (loff_t)fgot; ssize_t r = splice(vfd, NULL, ffd, &at, fsize - fgot, SPLICE_F_NONBLOCK);      /* decoder -> memory file, no copy through us */
        if (r > 0) { fgot += (size_t)r; if (fgot == fsize) { if (ftruncate(ffd, (off_t)fsize)) {} close(ffd); ffd = -1; nq++; fgot = 0; } }
        else if (r == 0) { close(vfd); vfd = -1; v_eof = 1; int st; if (vpid > 0) { waitpid(vpid, &st, 0); vpid = 0; } }
        else break;
    }
}
/* advance the clock, publish what is due; returns seconds until the next thing to do, or -1 = sleep until an event */
static double step(void) {
    if (playing && anchored) { double p = now() - anchor; if (p > pos) pos = p; if (dur > 0 && pos > dur) pos = dur; }
    if (playing && !anchored && apid > 0 && now() - a_started > 6.0) { snprintf(note, sizeof note, "NO SOUND: the sound system did not start."); anchor = now() - pos; anchored = 1; }
    if (nq) {
        double pts = v_base + v_k / fps;
        if (need_still) { show_frame(); need_still = 0; qh = (qh + 1) % NF; nq--; v_k++; }
        else if (playing && anchored && pts <= pos + LEAD) { if (pts + 1.0 / fps > pos || v_eof || now() - shown_at > 0.1) show_frame(); qh = (qh + 1) % NF; nq--; v_k++; }   /* late frames are dropped, but a busy machine still gets 10 pictures a second */
    }
    if (playing && !need_still && !a_tried) audio_start(pos);            /* sound starts once the picture is on screen */
    if (playing && v_eof && !nq && (dur <= 0 || pos >= dur - 0.05 || (anchored && afd < 0 && has_audio && pos >= v_base + v_k / fps))) { playing = 0; finished = 1; if (dur > 0) pos = dur; audio_stop(); }
    if (!playing) return -1;
    double wait = 0.25;                                                   /* the bar and time readout move at 4 Hz at most */
    if (nq) { double d = v_base + v_k / fps - pos - LEAD; if (!anchored) d = 0.05; if (d < wait) wait = d; }
    return wait < 0.002 ? 0.002 : wait;
}

/* ---------- ui file (rewritten only when something in it changed) ---------- */
static void publish(void) {
    static char last[4096]; char s[4096];
    const char *b = file[0] ? (strrchr(file, '/') ? strrchr(file, '/') + 1 : file) : "";
    char title[300]; if (file[0]) snprintf(title, sizeof title, "%.200s", b); else snprintf(title, sizeof title, "no video open");
    snprintf(s, sizeof s,
        "head=Video Player  -  %s\nfile_line=%s\nstate=%s\nplay_label=%s\nhint=%s\nbar=%d\ntime=%d:%02d / %d:%02d\nnote=%s\nhas_note=%s\ncanvas_raw=%s/frame.raw\nvol=%d\n",
        title, title, playing ? "playing" : finished ? "finished" : "paused",
        playing ? "PAUSE" : finished ? "PLAY AGAIN" : "PLAY",
        !file[0] ? "Drop a video file onto this window." : playing ? "Press Pause (or space) to stop. Click the bar to jump." : "Press Play (or space) to watch.",
        dur > 0 ? (int)(pos / dur * 1000) : 0, (int)pos / 60, (int)pos % 60, (int)(dur + 0.5) / 60, (int)(dur + 0.5) % 60,
        note[0] ? note : info1, note[0] || info1[0] ? "1" : "", shm, *g_vol);
    if (!strcmp(s, last)) return;
    strcpy(last, s);
    char dst[1536], tmp[1600]; snprintf(dst, sizeof dst, "%s/video_player_ui.txt", pkg); snprintf(tmp, sizeof tmp, "%s.tmp", dst);
    FILE *f = fopen(tmp, "w"); if (!f) return; fputs(s, f); fclose(f); rename(tmp, dst);
}

static int read_box(void) {
    char p[1536]; snprintf(p, sizeof p, "%s/canvas_view.txt", pkg); FILE *f = fopen(p, "r"); if (!f) return 0;
    int w = 0, h = 0; int n = fscanf(f, "%d %d", &w, &h); fclose(f);
    if (n != 2 || w < 16 || h < 16 || w > 4096 || h > 2304) return 0;
    w &= ~1; h &= ~1;
    if (w == box_w && h == box_h) return 0;
    box_w = w; box_h = h; return 1;
}
static void drop_frames(const char *dir) {
    const char *n[] = { "frame.raw", "frame.0", "frame.1", "frame.2", "frame.3", "frame.receipt.txt" };
    for (int i = 0; i < 6; i++) { char p[400]; snprintf(p, sizeof p, "%s/%s", dir, n[i]); unlink(p); }
    rmdir(dir);
}
/* the renderer force-kills its helper 1 ms after asking it to stop, so: remove the files FIRST (the children die with us anyway), and sweep folders of dead players at start */
static void cleanup(void) { if (shm[0]) drop_frames(shm); audio_stop(); video_stop(); }
static void sweep_dead(void) {
    DIR *d = opendir("/dev/shm"); if (!d) return; struct dirent *e;
    while ((e = readdir(d))) { int pid = 0; if (sscanf(e->d_name, "kh-video-%d", &pid) != 1 || pid <= 0 || !(kill(pid, 0) && errno == ESRCH)) continue;
        char p[300]; snprintf(p, sizeof p, "/dev/shm/%s", e->d_name); drop_frames(p); }
    closedir(d);
}

int main(int argc, char **argv) {
    g_vol = mmap(NULL, sizeof *g_vol, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0); if (g_vol == MAP_FAILED) return 1; *g_vol = 100;
    if (argc >= 3 && !strcmp(argv[1], "--probe")) { check(argv[2]); for (int i = 0; i < ninfo; i++) puts(info[i]); return 0; }
    if (argc < 3) { fprintf(stderr, "usage: %s <house_root> <package_dir>\n", argv[0]); return 2; }
    snprintf(pkg, sizeof pkg, "%s", argv[2]);
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = on_term; sigaction(SIGTERM, &sa, NULL); sigaction(SIGINT, &sa, NULL); sigaction(SIGHUP, &sa, NULL); signal(SIGPIPE, SIG_IGN);
    prctl(PR_SET_PDEATHSIG, SIGTERM);                       /* a window that is killed hard takes its player with it */
    sweep_dead();
    snprintf(shm, sizeof shm, "/dev/shm/kh-video-%d-XXXXXX", (int)getpid()); if (!mkdtemp(shm)) { perror("mkdtemp"); return 1; }

    char ap[1536]; snprintf(ap, sizeof ap, "%s/video_player_action.txt", pkg); FILE *t = fopen(ap, "w"); if (t) fclose(t); long cursor = 0;
    int in = inotify_init1(IN_NONBLOCK | IN_CLOEXEC); if (in >= 0) inotify_add_watch(in, pkg, IN_CLOSE_WRITE | IN_MOVED_TO);
    read_box();
    { char op[1536], line[1024]; snprintf(op, sizeof op, "%s/open.txt", pkg); FILE *f = fopen(op, "r");      /* left by open_video_player_hq.sh <file> */
      if (f) { if (fgets(line, sizeof line, f)) { line[strcspn(line, "\r\n")] = 0; if (line[0]) open_file(line); } fclose(f); } }

    while (!quit_flag) {
        read_frame();
        double wait = step();
        publish();
        read_frame();
        if (nq && (need_still || (playing && anchored && v_base + v_k / fps <= pos + LEAD))) continue;
        struct pollfd pf[3] = { { in, POLLIN, 0 }, { (vfd >= 0 && nq < NF - 1 && (playing || need_still)) ? vfd : -1, POLLIN, 0 }, { afd, POLLIN, 0 } };
        if (poll(pf, 3, wait < 0 ? -1 : (int)(wait * 1000 + 0.999)) < 0 && errno != EINTR) break;
        if (pf[2].revents) audio_read();
        if (pf[0].revents) {
            char ev[4096] __attribute__((aligned(__alignof__(struct inotify_event)))); ssize_t n; int box = 0, act = 0;
            while ((n = read(in, ev, sizeof ev)) > 0)
                for (char *q = ev; q < ev + n; ) { struct inotify_event *e = (struct inotify_event *)q; if (e->len && !strcmp(e->name, "canvas_view.txt")) box = 1; if (e->len && !strcmp(e->name, "video_player_action.txt")) act = 1; q += sizeof *e + e->len; }
            if (act) { FILE *f = fopen(ap, "r"); if (f) { fseek(f, cursor, SEEK_SET); char ln[1200]; while (fgets(ln, sizeof ln, f)) { if (!strchr(ln, '\n')) break; cursor = ftell(f); ln[strcspn(ln, "\n")] = 0; if (ln[0]) do_cmd(ln); } fclose(f); } }
            if (box && read_box() && file[0]) { need_still = 1; video_start(pos); }          /* window resized: decode at the new size */
        }
    }
    cleanup();
    return 0;
}
