/*
 * chim_platform_op -- Chimochio front-door publisher + history archivist.
 *
 * Usage:
 *   chim_platform_op <appdir> <feedfile> <historyfile> <verb> [args]
 *
 * <appdir> holds modes.pdl, pieces.pdl, rules.pdl and data/classes.pdl.
 * <feedfile> is the gm-style editor feed (like state/game_ui.txt); it is
 * published atomically ("<feedfile>.tmp" + rename). <historyfile> is an
 * append-only HIST-row file; it is the authority for the History menu.
 *
 * Feed shape (mirrors deskopoly_driver.c exactly):
 *   - add_text: "gmt_%d_text=%s\n"              (desk...,/desk.../deskopoly_driver.c:134)
 *   - add_btn:  "gmb_%d_label=%s\ngmb_%d_act='%s' %s '%s'\n"
 *               exe, verb..., quoted dir        (deskopoly_driver.c:154)
 *   - publish header "gm_on=1\n", "gm_title=%s\n", counts at the end
 *     "gm_nt=%d\ngm_nb=%d\n..."                  (deskopoly_driver.c:327,382)
 *   - close publishes exactly "gm_on=\n"         (deskopoly_driver.c:483)
 * For chim the button action carries the full positional args after the exe,
 * mirroring deskopoly's trailing quoted argument (deskopoly_driver.c:154):
 *   gmb_<i>_act='<exe>' '<appdir>' '<feedfile>' '<historyfile>' <verb> [args]
 * so a button runs with no install-location assumption. The exe path is
 * resolved absolute via /proc/self/exe (fallback argv[0]). No gm_pid is
 * published: this is a one-shot publisher, not a resident driver, so a pid
 * would be dead on exit (deskopoly_driver.c:327 pid is for its watchdog).
 *
 * Verbs (stdout, exit 0 unless noted):
 *   menu              title Chimochio; texts "<n> modes", "<n> pieces";
 *                     buttons Play auto match (start auto_blitz_5_3),
 *                     Pieces, History, Close. Prints MENU|<feedfile>.
 *   modes             title Modes; text "<n> modes"; one button per MODE
 *                     row (label=id, act start <id>); Back -> menu.
 *                     Prints MODES|<feedfile>.
 *   start <mode-id>   setup screen: title "Setup <mode>", texts are the
 *                     MODE row fields id/label/bank_s/increment_s/
 *                     players/win_kind, buttons Start match (launch <id>),
 *                     Change mode (modes), Back (menu).
 *                     Unknown mode: REFUSE|NOMODE, exit 3, FEED UNCHANGED.
 *                     Prints SETUP|<feedfile>.
 *   launch <mode-id>  PHASE-2 STUB (documented, v1): prints
 *                     "LAUNCH | <mode-id>" and publishes a feed whose text
 *                     is "Match starting...". It does NOT fork a match and
 *                     does NOT call chim_auto_op/chim_play_op in v1; match
 *                     launch wiring is phase 2. Unknown mode: REFUSE|NOMODE
 *                     exit 3, feed unchanged.
 *   pieces            title Pieces; text "<n> pieces"; buttons for the
 *                     top-of-registry PIECE units (label=unit, act
 *                     piece <unit>); Back -> menu. Prints PIECES|<feedfile>.
 *                     TOP_PIECES=20: the spec fixture unit clone_001_3moves
 *                     is PIECE #14 in the live registry, so 12 would miss
 *                     the fixture; one constant to retune when installed.
 *   piece <unit>      title "Piece <unit>"; texts unit=<unit> plus every
 *                     remaining PIECE-row field verbatim; Back -> pieces.
 *                     Unknown unit: REFUSE|NOUNIT, exit 3, feed unchanged.
 *                     Prints PIECE|<feedfile>.
 *   history           title History; text "<n> archived matches"; one
 *                     button per HIST row, label
 *                     "<turns> <result> MVP <mvp>", act histshow <1-based>;
 *                     Back -> menu. Empty/missing history file: text
 *                     "(no archived matches yet)". Prints HISTORY|<feedfile>.
 *   histshow <idx>    title "History <idx>"; texts are the HIST row fields
 *                     plus the raw row verbatim; buttons Back (history),
 *                     Menu (menu). Out of range: REFUSE|NOHIST, exit 3,
 *                     feed unchanged. Prints HISTSHOW|<feedfile>.
 *   archive <ledger>  runs sibling chim_stats_op.+x (resolved argv[0]-dir,
 *                     like chim_play_op.c siblings) with
 *                       <appdir>/data/classes.pdl <appdir>/rules.pdl <ledger> game
 *                     parses GAME turns=, RESULT, MVP xp= lines and appends
 *                       HIST | turns=<n> | result=<r> | mvp=<unit> | xp=<n> | ledger=<basename>
 *                     Prints ARCHIVED|<appended line>. Malformed/missing
 *                     stats values or nonzero sibling exit: stderr, exit 2,
 *                     NOTHING appended. Archive is the EXPLICIT caller
 *                     action and is never automatic: no verb in this op
 *                     archives implicitly (history is written only here).
 *   close             publishes exactly "gm_on=\n". Prints CLOSE|<feedfile>.
 *
 * Refusals print "REFUSE|<CODE>" on stdout, exit 3, feed byte-unchanged.
 * Usage/file errors: stderr, exit 2. EXIT codes: 0 ok, 2 usage/io/malformed
 * stats output, 3 refusal.
 * Build: gcc -std=c11 -Wall -Wextra -O2 -o chim_platform_op.+x chim_platform_op.c
 */
#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define LINE_CAP 8192
#define NAME_CAP 256
#define MAX_MODES 256
#define MAX_PIECES 512
#define MAX_FIELDS 32
#define MAX_HIST 512
#define TOP_PIECES 20
#define FEED_CAP 65536

static const char *g_appdir, *g_feed, *g_histfile;
static char g_exe[PATH_MAX];
static char g_argv0dir[PATH_MAX];

static int die2(const char *msg)
{
    fprintf(stderr, "chim_platform_op: %s\n", msg);
    return 2;
}

/* ---------- small helpers (trim/split style of chim_play_op.c) ---------- */
static char *trim(char *s)
{
    while (*s && isspace((unsigned char)*s))
        s++;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1]))
        s[--len] = '\0';
    return s;
}

static int split_fields(char *line, char *fields[], int maxf)
{
    int n = 0;
    char *p = line;
    if (n < maxf)
        fields[n++] = p;
    for (; *p; p++) {
        if (*p == '|') {
            *p = '\0';
            if (n < maxf)
                fields[n++] = p + 1;
            else
                break;
        }
    }
    for (int i = 0; i < n; i++)
        fields[i] = trim(fields[i]);
    return n;
}

static void join_path(char *out, size_t cap, const char *dir, const char *name)
{
    size_t dl = strlen(dir);
    if (dl > 0 && dir[dl - 1] == '/')
        snprintf(out, cap, "%s%s", dir, name);
    else
        snprintf(out, cap, "%s/%s", dir, name);
}

static const char *base_name(const char *path)
{
    const char *s = strrchr(path, '/');
    return s ? s + 1 : path;
}

/* ---------- feed publishing (atomic tmp+rename, deskopoly shape) ---------- */
static char g_feedbuf[FEED_CAP];
static int g_nt, g_nb;

static void catn(const char *s)
{
    size_t have = strlen(g_feedbuf), want = strlen(s);
    if (have + want + 1 > sizeof g_feedbuf) {
        fprintf(stderr, "chim_platform_op: feed buffer overflow\n");
        exit(2);
    }
    memcpy(g_feedbuf + have, s, want + 1);
}

static void begin_feed(const char *title)
{
    char b[NAME_CAP + 64];
    g_feedbuf[0] = '\0';
    g_nt = g_nb = 0;
    catn("gm_on=1\n");
    snprintf(b, sizeof b, "gm_title=%s\n", title);
    catn(b);
}

/* deskopoly_driver.c:134 add_text */
static void add_text(const char *s)
{
    char b[1024];
    snprintf(b, sizeof b, "gmt_%d_text=%s\n", g_nt++, s[0] ? s : " ");
    catn(b);
}

static void add_kv(const char *key, int value)
{
    char b[64];
    snprintf(b, sizeof b, "%s=%d\n", key, value);
    catn(b);
}

/* deskopoly_driver.c:154 add_btn shape; verbargs is e.g. "start auto_blitz_5_3" */
static void add_btn(const char *label, const char *verbargs)
{
    char b[8192];
    snprintf(b, sizeof b,
             "gmb_%d_label=%.200s\n"
             "gmb_%d_act='%.1000s' '%.1000s' '%.1000s' '%.600s' %.400s\n",
             g_nb, label, g_nb, g_exe, g_appdir, g_feed, g_histfile, verbargs);
    g_nb++;
    catn(b);
}

static int write_feed(const char *content)
{
    char tmp[PATH_MAX];
    snprintf(tmp, sizeof tmp, "%s.tmp", g_feed);
    FILE *f = fopen(tmp, "w");
    if (!f) {
        fprintf(stderr, "chim_platform_op: cannot write %s: %s\n", tmp, strerror(errno));
        return 2;
    }
    if (fputs(content, f) == EOF || fclose(f) != 0) {
        fprintf(stderr, "chim_platform_op: cannot write %s: %s\n", tmp, strerror(errno));
        unlink(tmp);
        return 2;
    }
    if (rename(tmp, g_feed) != 0) {
        fprintf(stderr, "chim_platform_op: cannot rename %s -> %s: %s\n",
                tmp, g_feed, strerror(errno));
        unlink(tmp);
        return 2;
    }
    return 0;
}

static int end_feed(void)
{
    char b[64];
    snprintf(b, sizeof b, "gm_nt=%d\ngm_nb=%d\n", g_nt, g_nb);
    catn(b);
    return write_feed(g_feedbuf);
}

/* ---------- modes.pdl / pieces.pdl registries ---------- */
typedef struct {
    char id[NAME_CAP], label[NAME_CAP], bank[64], inc[64], players[64], win[NAME_CAP];
} Mode;

typedef struct {
    char unit[NAME_CAP];
    int nf;                          /* fields after unit */
    char field[MAX_FIELDS][NAME_CAP];
} Piece;

static Mode g_modes[MAX_MODES];
static int g_nmodes;
static Piece g_pieces[MAX_PIECES];
static int g_npieces;

static int load_modes(void)
{
    char path[PATH_MAX], line[LINE_CAP];
    join_path(path, sizeof path, g_appdir, "modes.pdl");
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "chim_platform_op: cannot read %s: %s\n", path, strerror(errno));
        return 2;
    }
    g_nmodes = 0;
    while (fgets(line, sizeof line, f)) {
        char *t = trim(line);
        if (!*t || *t == '#')
            continue;
        char *fld[MAX_FIELDS];
        char buf[LINE_CAP];
        snprintf(buf, sizeof buf, "%s", line);
        int nf = split_fields(buf, fld, MAX_FIELDS);
        if (nf < 7 || strcmp(fld[0], "MODE") != 0)
            continue;
        if (g_nmodes >= MAX_MODES)
            continue;
        Mode *m = &g_modes[g_nmodes];
        snprintf(m->id, sizeof m->id, "%s", fld[1]);
        snprintf(m->label, sizeof m->label, "%s", fld[2]);
        snprintf(m->bank, sizeof m->bank, "%s", fld[3]);
        snprintf(m->inc, sizeof m->inc, "%s", fld[4]);
        snprintf(m->players, sizeof m->players, "%s", fld[5]);
        snprintf(m->win, sizeof m->win, "%s", fld[6]);
        g_nmodes++;
    }
    fclose(f);
    return 0;
}

static int load_pieces(void)
{
    char path[PATH_MAX], line[LINE_CAP];
    join_path(path, sizeof path, g_appdir, "pieces.pdl");
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "chim_platform_op: cannot read %s: %s\n", path, strerror(errno));
        return 2;
    }
    g_npieces = 0;
    while (fgets(line, sizeof line, f)) {
        char *t = trim(line);
        if (!*t || *t == '#')
            continue;
        char *fld[MAX_FIELDS];
        char buf[LINE_CAP];
        snprintf(buf, sizeof buf, "%s", line);
        int nf = split_fields(buf, fld, MAX_FIELDS);
        if (nf < 2 || strcmp(fld[0], "PIECE") != 0)
            continue;
        if (g_npieces >= MAX_PIECES)
            continue;
        Piece *pc = &g_pieces[g_npieces];
        snprintf(pc->unit, sizeof pc->unit, "%s", fld[1]);
        pc->nf = 0;
        for (int i = 2; i < nf && pc->nf < MAX_FIELDS; i++) {
            snprintf(pc->field[pc->nf], sizeof pc->field[pc->nf], "%s", fld[i]);
            pc->nf++;
        }
        g_npieces++;
    }
    fclose(f);
    return 0;
}

static const Mode *find_mode(const char *id)
{
    for (int i = 0; i < g_nmodes; i++)
        if (!strcmp(g_modes[i].id, id))
            return &g_modes[i];
    return NULL;
}

static const Piece *find_piece(const char *unit)
{
    for (int i = 0; i < g_npieces; i++)
        if (!strcmp(g_pieces[i].unit, unit))
            return &g_pieces[i];
    return NULL;
}

/* ---------- history file ---------- */
typedef struct {
    char raw[1024];
    char turns[128], result[128], mvp[NAME_CAP], xp[64], ledger[NAME_CAP];
} HistRow;

static HistRow g_hist[MAX_HIST];
static int g_nhist;

static int load_history(void)
{
    g_nhist = 0;
    FILE *f = fopen(g_histfile, "r");
    if (!f)
        return 0; /* missing file = empty history (append will create it) */
    char line[LINE_CAP];
    while (fgets(line, sizeof line, f)) {
        char *t = trim(line);
        if (!*t || *t == '#')
            continue;
        char buf[LINE_CAP];
        snprintf(buf, sizeof buf, "%s", line);
        char *fld[MAX_FIELDS];
        int nf = split_fields(buf, fld, MAX_FIELDS);
        if (nf < 6 || strcmp(fld[0], "HIST") != 0)
            continue;
        if (g_nhist >= MAX_HIST)
            continue;
        HistRow *h = &g_hist[g_nhist];
        char *nl = strpbrk(line, "\r\n");
        if (nl)
            *nl = '\0';
        snprintf(h->raw, sizeof h->raw, "%s", trim(line));
        snprintf(h->turns, sizeof h->turns, "%s", fld[1]);
        snprintf(h->result, sizeof h->result, "%s", fld[2]);
        snprintf(h->mvp, sizeof h->mvp, "%s", fld[3]);
        snprintf(h->xp, sizeof h->xp, "%s", fld[4]);
        snprintf(h->ledger, sizeof h->ledger, "%s", fld[5]);
        g_nhist++;
    }
    fclose(f);
    return 0;
}

static void hist_value(const char *field, const char *key, char *out, size_t cap)
{
    /* field is "key=value" (HIST row fields 2..5) or a bare value (turns= too) */
    const char *eq = strchr(field, '=');
    if (eq && !strncmp(field, key, (size_t)(eq - field)))
        snprintf(out, cap, "%s", eq + 1);
    else
        snprintf(out, cap, "%s", field);
}

/* ---------- sibling chim_stats_op (argv0-dir, chim_play_op precedent) ---------- */
static int run_stats(const char *ledger, char *out, size_t cap)
{
    char stats[PATH_MAX + 64], classes[PATH_MAX], rules[PATH_MAX];
    snprintf(stats, sizeof stats, "%.4000s/chim_stats_op.+x", g_argv0dir);
    join_path(classes, sizeof classes, g_appdir, "data/classes.pdl");
    join_path(rules, sizeof rules, g_appdir, "rules.pdl");

    int pipefd[2];
    if (pipe(pipefd) != 0)
        return -1;
    pid_t pid = fork();
    if (pid < 0)
        return -1;
    if (pid == 0) {
        close(pipefd[0]);
        if (dup2(pipefd[1], STDOUT_FILENO) < 0)
            _exit(127);
        close(pipefd[1]);
        const char *av[6];
        av[0] = stats;
        av[1] = classes;
        av[2] = rules;
        av[3] = ledger;
        av[4] = "game";
        av[5] = NULL;
        execv(stats, (char *const *)av);
        _exit(127);
    }
    close(pipefd[1]);
    size_t n = 0;
    char chunk[1024];
    ssize_t r;
    while ((r = read(pipefd[0], chunk, sizeof chunk)) > 0) {
        if (n + (size_t)r < cap) {
            memcpy(out + n, chunk, (size_t)r);
            n += (size_t)r;
            out[n] = '\0';
        }
    }
    close(pipefd[0]);
    int st = 0;
    if (waitpid(pid, &st, 0) < 0)
        return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

static int parse_stats_value(const char *line, long long *value)
{
    const char *eq = strchr(line, '=');
    if (!eq)
        return 0;
    char *end = NULL;
    errno = 0;
    long long v = strtoll(eq + 1, &end, 10);
    if (errno || end == eq + 1 || (*end && *end != '|' && !isspace((unsigned char)*end)))
        return 0;
    *value = v;
    return 1;
}

static int verb_archive(const char *ledger)
{
    char out[65536];
    out[0] = '\0';
    int rc = run_stats(ledger, out, sizeof out);
    if (rc != 0) {
        fprintf(stderr, "chim_platform_op: sibling chim_stats_op exited %d for %s\n", rc, ledger);
        return 2;
    }
    long long turns = -1, mvp_xp = -1;
    char result[NAME_CAP] = "", mvp[NAME_CAP] = "";
    int have_game = 0, have_result = 0, have_mvp = 0;
    char *save = NULL;
    for (char *ln = strtok_r(out, "\n", &save); ln; ln = strtok_r(NULL, "\n", &save)) {
        char buf[LINE_CAP];
        snprintf(buf, sizeof buf, "%s", ln);
        char *fld[MAX_FIELDS];
        int nf = split_fields(buf, fld, MAX_FIELDS);
        if (nf < 2)
            continue;
        if (!strcmp(fld[0], "GAME")) {
            /* GAME | turns=<n> | ... (chim_stats_op game verb) */
            for (int i = 1; i < nf; i++) {
                if (!strncmp(fld[i], "turns=", 6)) {
                    long long v;
                    if (!parse_stats_value(fld[i], &v))
                        return die2("malformed GAME turns= in chim_stats_op output");
                    turns = v;
                    have_game = 1;
                }
            }
        } else if (!strcmp(fld[0], "RESULT")) {
            snprintf(result, sizeof result, "%s", fld[1]);
            have_result = result[0] != '\0';
        } else if (!strcmp(fld[0], "MVP")) {
            snprintf(mvp, sizeof mvp, "%s", fld[1]);
            have_mvp = mvp[0] != '\0';
            for (int i = 2; i < nf; i++) {
                if (!strncmp(fld[i], "xp=", 3)) {
                    long long v;
                    if (!parse_stats_value(fld[i], &v))
                        return die2("malformed MVP xp= in chim_stats_op output");
                    mvp_xp = v;
                }
            }
        }
    }
    if (!have_game || !have_result || !have_mvp || turns < 0 || mvp_xp < 0)
        return die2("malformed chim_stats_op output: missing GAME turns=/RESULT/MVP xp=");

    char appended[1200];
    snprintf(appended, sizeof appended,
             "HIST | turns=%lld | result=%s | mvp=%s | xp=%lld | ledger=%s",
             turns, result, mvp, mvp_xp, base_name(ledger));
    FILE *f = fopen(g_histfile, "a");
    if (!f) {
        fprintf(stderr, "chim_platform_op: cannot append %s: %s\n", g_histfile, strerror(errno));
        return 2;
    }
    if (fprintf(f, "%s\n", appended) < 0 || fclose(f) != 0) {
        fprintf(stderr, "chim_platform_op: cannot append %s: %s\n", g_histfile, strerror(errno));
        return 2;
    }
    printf("ARCHIVED|%s\n", appended);
    return 0;
}

/* ---------- verbs ---------- */
static int publish_menu(void)
{
    int rc;
    if ((rc = load_modes()) != 0)
        return rc;
    if ((rc = load_pieces()) != 0)
        return rc;
    char b[128];
    begin_feed("Chimochio");
    snprintf(b, sizeof b, "%d modes", g_nmodes);
    add_text(b);
    snprintf(b, sizeof b, "%d pieces", g_npieces);
    add_text(b);
    add_kv("n_modes", g_nmodes);   /* layout-window count keys (Task B binds n_modes/n_pieces) */
    add_kv("n_pieces", g_npieces);
    add_btn("Play auto match", "start auto_blitz_5_3");
    add_btn("Pieces", "pieces");
    add_btn("History", "history");
    add_btn("Close", "close");
    rc = end_feed();
    if (rc)
        return rc;
    printf("MENU|%s\n", g_feed);
    return 0;
}

static int publish_modes(void)
{
    int rc = load_modes();
    if (rc)
        return rc;
    char b[128], args[NAME_CAP + 8];
    begin_feed("Modes");
    snprintf(b, sizeof b, "%d modes", g_nmodes);
    add_text(b);
    add_kv("n_modes", g_nmodes);
    for (int i = 0; i < g_nmodes; i++) {
        snprintf(args, sizeof args, "start %.250s", g_modes[i].id);
        add_btn(g_modes[i].id, args);
    }
    add_btn("Back", "menu");
    rc = end_feed();
    if (rc)
        return rc;
    printf("MODES|%s\n", g_feed);
    return 0;
}

static int publish_start(const char *mode_id)
{
    int rc = load_modes();
    if (rc)
        return rc;
    const Mode *m = find_mode(mode_id);
    if (!m) {
        printf("REFUSE|NOMODE\n");
        return 3;
    }
    char title[NAME_CAP + 8], b[NAME_CAP + 32], args[NAME_CAP + 16];
    snprintf(title, sizeof title, "Setup %s", m->id);
    begin_feed(title);
    snprintf(b, sizeof b, "id=%s", m->id);
    add_text(b);
    snprintf(b, sizeof b, "label=%s", m->label);
    add_text(b);
    snprintf(b, sizeof b, "bank_s=%s", m->bank);
    add_text(b);
    snprintf(b, sizeof b, "increment_s=%s", m->inc);
    add_text(b);
    snprintf(b, sizeof b, "players=%s", m->players);
    add_text(b);
    snprintf(b, sizeof b, "win_kind=%s", m->win);
    add_text(b);
    snprintf(args, sizeof args, "launch %s", m->id);
    add_btn("Start match", args);
    add_btn("Change mode", "modes");
    add_btn("Back", "menu");
    rc = end_feed();
    if (rc)
        return rc;
    printf("SETUP|%s\n", g_feed);
    return 0;
}

static int publish_launch(const char *mode_id)
{
    int rc = load_modes();
    if (rc)
        return rc;
    if (!find_mode(mode_id)) {
        printf("REFUSE|NOMODE\n");
        return 3;
    }
    begin_feed("Chimochio");
    add_text("Match starting...");
    add_btn("Back", "menu");
    rc = end_feed();
    if (rc)
        return rc;
    printf("LAUNCH | %s\n", mode_id);
    return 0;
}

static int publish_pieces(void)
{
    int rc = load_pieces();
    if (rc)
        return rc;
    char b[128], args[NAME_CAP + 8];
    begin_feed("Pieces");
    snprintf(b, sizeof b, "%d pieces", g_npieces);
    add_text(b);
    add_kv("n_pieces", g_npieces);
    int top = g_npieces < TOP_PIECES ? g_npieces : TOP_PIECES;
    for (int i = 0; i < top; i++) {
        snprintf(args, sizeof args, "piece %.250s", g_pieces[i].unit);
        add_btn(g_pieces[i].unit, args);
    }
    add_btn("Back", "menu");
    rc = end_feed();
    if (rc)
        return rc;
    printf("PIECES|%s\n", g_feed);
    return 0;
}

static int publish_piece(const char *unit)
{
    int rc = load_pieces();
    if (rc)
        return rc;
    const Piece *pc = find_piece(unit);
    if (!pc) {
        printf("REFUSE|NOUNIT\n");
        return 3;
    }
    char title[NAME_CAP + 8], b[NAME_CAP + 16];
    snprintf(title, sizeof title, "Piece %s", pc->unit);
    begin_feed(title);
    snprintf(b, sizeof b, "unit=%s", pc->unit);
    add_text(b);
    for (int i = 0; i < pc->nf; i++)
        add_text(pc->field[i]);
    add_btn("Back", "pieces");
    rc = end_feed();
    if (rc)
        return rc;
    printf("PIECE|%s\n", g_feed);
    return 0;
}

static int publish_history(void)
{
    load_history();
    char b[512], args[64];
    begin_feed("History");
    if (g_nhist == 0) {
        add_text("(no archived matches yet)");
    } else {
        snprintf(b, sizeof b, "%d archived matches", g_nhist);
        add_text(b);
        for (int i = 0; i < g_nhist; i++) {
            HistRow *h = &g_hist[i];
            char turns[128], result[128], mvp[NAME_CAP];
            hist_value(h->turns, "turns", turns, sizeof turns);
            hist_value(h->result, "result", result, sizeof result);
            hist_value(h->mvp, "mvp", mvp, sizeof mvp);
            snprintf(b, sizeof b, "turns=%.60s %.60s MVP %.250s", turns, result, mvp);
            snprintf(args, sizeof args, "histshow %d", i + 1);
            add_btn(b, args);
        }
    }
    add_btn("Back", "menu");
    int rc = end_feed();
    if (rc)
        return rc;
    printf("HISTORY|%s\n", g_feed);
    return 0;
}

static int publish_histshow(const char *arg)
{
    char *end = NULL;
    errno = 0;
    long idx = strtol(arg, &end, 10);
    if (errno || !end || *end || end == arg)
        return die2("histshow needs a numeric row index");
    load_history();
    if (idx < 1 || idx > g_nhist) {
        printf("REFUSE|NOHIST\n");
        return 3;
    }
    HistRow *h = &g_hist[idx - 1];
    char title[64], b[1280];
    snprintf(title, sizeof title, "History %ld", idx);
    begin_feed(title);
    snprintf(b, sizeof b, "row=%ld", idx);
    add_text(b);
    add_text(h->turns);
    add_text(h->result);
    add_text(h->mvp);
    add_text(h->xp);
    add_text(h->ledger);
    add_text(h->raw);
    add_btn("Back", "history");
    add_btn("Menu", "menu");
    int rc = end_feed();
    if (rc)
        return rc;
    printf("HISTSHOW|%s\n", g_feed);
    return 0;
}

static int publish_close(void)
{
    int rc = write_feed("gm_on=\n"); /* deskopoly_driver.c:483 close shape */
    if (rc)
        return rc;
    printf("CLOSE|%s\n", g_feed);
    return 0;
}

/* ---------- main ---------- */
static void resolve_exe(const char *argv0)
{
    ssize_t n = readlink("/proc/self/exe", g_exe, sizeof g_exe - 1);
    if (n > 0)
        g_exe[n] = '\0';
    else
        snprintf(g_exe, sizeof g_exe, "%s", argv0);
}

static void resolve_argv0_dir(const char *argv0)
{
    const char *slash = strrchr(argv0, '/');
    if (!slash)
        snprintf(g_argv0dir, sizeof g_argv0dir, ".");
    else if (slash == argv0)
        snprintf(g_argv0dir, sizeof g_argv0dir, "/");
    else
        snprintf(g_argv0dir, sizeof g_argv0dir, "%.*s", (int)(slash - argv0), argv0);
}

int main(int argc, char **argv)
{
    resolve_exe(argv[0]);
    resolve_argv0_dir(argv[0]);
    if (argc < 5) {
        fprintf(stderr,
                "usage: chim_platform_op <appdir> <feedfile> <historyfile> <verb> [args]\n"
                "verbs: menu | modes | start <mode-id> | launch <mode-id> | pieces | "
                "piece <unit> | history | histshow <idx> | archive <ledger> | close\n");
        return 2;
    }
    g_appdir = argv[1];
    g_feed = argv[2];
    g_histfile = argv[3];
    const char *verb = argv[4];

    if (!strcmp(verb, "menu"))
        return publish_menu();
    if (!strcmp(verb, "modes"))
        return publish_modes();
    if (!strcmp(verb, "start")) {
        if (argc != 6)
            return die2("start needs exactly one <mode-id>");
        return publish_start(argv[5]);
    }
    if (!strcmp(verb, "launch")) {
        if (argc != 6)
            return die2("launch needs exactly one <mode-id>");
        return publish_launch(argv[5]);
    }
    if (!strcmp(verb, "pieces"))
        return publish_pieces();
    if (!strcmp(verb, "piece")) {
        if (argc != 6)
            return die2("piece needs exactly one <unit>");
        return publish_piece(argv[5]);
    }
    if (!strcmp(verb, "history"))
        return publish_history();
    if (!strcmp(verb, "histshow")) {
        if (argc != 6)
            return die2("histshow needs exactly one <rowindex>");
        return publish_histshow(argv[5]);
    }
    if (!strcmp(verb, "archive")) {
        if (argc != 6)
            return die2("archive needs exactly one <ledger>");
        return verb_archive(argv[5]);
    }
    if (!strcmp(verb, "close"))
        return publish_close();
    fprintf(stderr, "chim_platform_op: unknown verb '%s'\n", verb);
    return 2;
}
