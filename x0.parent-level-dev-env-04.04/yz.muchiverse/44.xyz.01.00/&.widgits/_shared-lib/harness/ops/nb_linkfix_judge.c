/* nb_linkfix_judge - feeds hostile page text through the REAL functions cut from the network browser and the renderer (nb_linkfix_cut_op),
 * then runs the resulting command the way the program does. A marker file M<n> in the current directory means page text ran as a command.
 * Build one part at a time: -DPART_CHTPM | -DPART_UI | -DPART_PLAY | -DPART_PLAYER, with -DCUT="..." (and -DRCUT="..." for the renderer).
 * Run from an empty scratch directory. Every payload is only `touch M<n>`.
 * Under the name nb_write_go.sh / yt_resolve.+x / ffmpeg (a symlink) it is a recorder: it appends the URL it was given to got.txt. */
#define _GNU_SOURCE
#define _DARWIN_C_SOURCE
#include <ctype.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int record(int argc, char **argv) {
    const char *base = strrchr(argv[0], '/'), *url = NULL;
    base = base ? base + 1 : argv[0];
    if (!strcmp(base, "nb_write_go.sh") && argc > 2) url = argv[2];
    else if (!strcmp(base, "yt_resolve.+x") && argc > 1) url = argv[1];
    else if (!strcmp(base, "ffmpeg")) { for (int i = 1; i + 1 < argc; i++) if (!strcmp(argv[i], "-i")) url = argv[i + 1]; }
    else return 0;
    char log[PATH_MAX];
    snprintf(log, sizeof log, "%s/got.txt", getenv("NBJ_DIR") ? getenv("NBJ_DIR") : ".");
    FILE *f = fopen(log, "a");
    if (f) { fprintf(f, "%s:%s\n", base, url ? url : ""); fclose(f); }
    if (!strcmp(base, "yt_resolve.+x") && url) puts(url);
    return 1;
}

static void put_file(const char *path, const char *text) {
    FILE *f = fopen(path, "w");
    if (!f) { perror(path); exit(2); }
    fputs(text, f);
    fclose(f);
}

#ifdef PART_CHTPM
#define PATH_BUF 4352
static int g_mode_ui, g_tab_count, g_tab_current;
static struct { char title[256], url[PATH_BUF]; } g_tabs[2];
static char g_package_dir[PATH_BUF], g_current_url[PATH_BUF], g_chtpm_output_path[PATH_BUF];
static char g_bookmark_path[PATH_BUF], g_visit_log_path[PATH_BUF], g_status_path[PATH_BUF], g_page_state_path[PATH_BUF];
static void write_ui_projection(void) {}
static void html_decode_entities(char *s);
static void collapse_ws(char *s);
#include CUT
#define KH_VAR_NAME 64
static const char *kh_get_var(const char *name) { (void)name; return ""; }
#include RCUT

/* what the renderer does with the file: ${var} pass, then per tag read attributes and dispatch action= through sh */
static void click_everything(const char *file, const char *house) {
    static char raw[262144], sub[262144 * 2];
    FILE *f = fopen(file, "r");
    if (!f) { perror(file); exit(2); }
    raw[fread(raw, 1, sizeof raw - 1, f)] = 0;
    fclose(f);
    if (strstr(raw, "${") || strstr(raw, "<repeat")) kh_substitute_vars(raw, sub, sizeof sub);
    else snprintf(sub, sizeof sub, "%s", raw);
    const char *p = sub;
    while ((p = strchr(p, '<'))) {
        if (!strncmp(p, "<!--", 4)) { const char *e = strstr(p, "-->"); if (!e) break; p = e + 3; continue; }
        p++;
        while (*p && !isspace((unsigned char)*p) && *p != '>') p++;
        char onclick[1536] = "";
        for (;;) {
            static char val[16384];
            char name[64]; size_t n = 0;
            while (isspace((unsigned char)*p)) p++;
            if (!*p || *p == '>' || *p == '/') break;
            while (*p && *p != '=' && *p != '>' && !isspace((unsigned char)*p)) { if (n + 1 < sizeof name) name[n++] = *p; p++; }
            name[n] = 0;
            if (*p != '=') continue;
            p++;
            parse_attr_value(&p, val, sizeof val);
            if (!strcmp(name, "action") || !strcmp(name, "onclick") || !strcmp(name, "onClick")) {
                snprintf(onclick, sizeof onclick, "%s", val);
                decode_entities(onclick);
            }
        }
        if (onclick[0]) {
            static char cmd[PATH_BUF * 3];
            snprintf(cmd, sizeof cmd, "%s '%s' '%s' >/dev/null 2>&1", onclick, g_package_dir, house);
            int rc = system(cmd); (void)rc;
        }
    }
}

int main(int argc, char **argv) {
    if (record(argc, argv)) return 0;
    static char cwd[PATH_MAX], self[PATH_MAX], tmp[PATH_BUF], link[PATH_BUF];
    if (!getcwd(cwd, sizeof cwd) || !realpath(argv[0], self)) return 2;
    setenv("NBJ_DIR", cwd, 1);
    snprintf(g_package_dir, sizeof g_package_dir, "%s/pkg", cwd);
    mkdir(g_package_dir, 0755);
    snprintf(tmp, sizeof tmp, "%s/ops", g_package_dir);
    mkdir(tmp, 0755);
    snprintf(link, sizeof link, "%s/nb_write_go.sh", tmp);
    if (symlink(self, link)) { perror("symlink"); return 2; }
    snprintf(g_chtpm_output_path, PATH_BUF, "%s/out.chtpm", cwd);
    snprintf(g_bookmark_path, PATH_BUF, "%s/bm.txt", cwd);
    snprintf(g_visit_log_path, PATH_BUF, "%s/hist.txt", cwd);
    snprintf(g_status_path, PATH_BUF, "%s/status.txt", cwd);
    snprintf(g_page_state_path, PATH_BUF, "%s/page.txt", cwd);

    /* M1 link (the reported bug), M3 bookmark, M4 history, M5 image link, M6 video url */
    put_file(g_bookmark_path, "BOOKMARK | t | http://x/\" onclick=\"touch M3 #\n");
    put_file(g_visit_log_path, "http://x/\" onclick=\"touch M4 #\n");
    put_file(g_page_state_path,
             "LINK|http://x/\" onclick=\"touch M1 #|one\n"
             "TEXT|gap\n"
             "IMG|m0|pic\n"
             "LINK|http://x/\" onclick=\"touch M5 #\n"
             "TEXT|gap\n"
             "VIDEO|m1|http://x/\" onclick=\"touch M6 #|v\n");
    write_chtpm_projection();
    click_everything(g_chtpm_output_path, cwd);

    /* M2: no double quote at all - ${ in a link swallows the markup up to } in the next line of page text */
    put_file(g_bookmark_path, "");
    put_file(g_visit_log_path, "");
    put_file(g_page_state_path,
             "LINK|http://a/${|one\n"
             "TEXT|}'; touch M2; #\n");
    write_chtpm_projection();
    click_everything(g_chtpm_output_path, cwd);

    /* an honest URL with every awkward character must still arrive byte for byte */
    put_file(g_page_state_path, "LINK|http://ok/it's?a=1&b=$HOME&c=`id`&d=${x}<y>\\z|ok\n");
    unlink("got.txt");
    write_chtpm_projection();
    click_everything(g_chtpm_output_path, cwd);
    return 0;
}
#endif

#ifdef PART_UI
#define KH_VAR_NAME 64
#define KH_VAR_VALUE 16384
#include CUT
static void kh_set_var(const char *name, const char *value) {
    if (!strcmp(name, "act_back")) { int rc = system(value); (void)rc; }   /* a click on Back */
}
#include RCUT
int main(void) {
    static char esc[8704], row[16384];
    shell_escape_squote("http://a/\nact_back=touch M7 #", esc, sizeof esc);
    snprintf(row, sizeof row, "c_0_action='x' 'go' '%s'\n", esc);
    put_file("ui.txt", row);
    kh_load_vars("ui.txt");
    return 0;
}
#endif

#ifdef PART_PLAY
static char g_dir[PATH_MAX];
static void self_dir(char *out, size_t n) { snprintf(out, n, "%s", g_dir); }
#include CUT
int main(int argc, char **argv) {
    if (record(argc, argv)) return 0;
    static char self[PATH_MAX], tool[PATH_MAX + 32], buf[4096];
    if (!getcwd(g_dir, sizeof g_dir) || !realpath(argv[0], self)) return 2;
    setenv("NBJ_DIR", g_dir, 1);
    snprintf(tool, sizeof tool, "%s/yt_resolve.+x", g_dir);
    if (symlink(self, tool)) { perror("symlink"); return 2; }
    printf("resolved=%s\n", resolve_url(buf, sizeof buf, "https://youtube.com/x'; touch M8; #"));
    return 0;
}
#endif

#ifdef PART_PLAYER
#define MAX_PATH_LEN 1024
#define FRAME_RATE 8
static void build_frames_dir(char *out, size_t n, const char *root) { snprintf(out, n, "%s/frames", root); }
static int source_changed(const char *root, const char *v) { (void)root; (void)v; return 0; }
static void clear_cached_frames(const char *root) { (void)root; }
static void write_source_stamp(const char *root, const char *v) { (void)root; (void)v; }
#include CUT
int main(int argc, char **argv) {
    if (record(argc, argv)) return 0;
    static char cwd[PATH_MAX], self[PATH_MAX], tool[PATH_MAX + 32], path[PATH_MAX + 4096];
    if (!getcwd(cwd, sizeof cwd) || !realpath(argv[0], self)) return 2;
    setenv("NBJ_DIR", cwd, 1);
    mkdir("bin", 0755);
    snprintf(tool, sizeof tool, "%s/bin/ffmpeg", cwd);
    if (symlink(self, tool)) { perror("symlink"); return 2; }
    snprintf(path, sizeof path, "%s/bin:%s", cwd, getenv("PATH"));
    setenv("PATH", path, 1);
    ensure_frames(cwd, "x:'; touch M9; #://v.mp4");
    return 0;
}
#endif
