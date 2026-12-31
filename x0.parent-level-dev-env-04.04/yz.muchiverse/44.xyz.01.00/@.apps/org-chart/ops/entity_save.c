/* entity_save - record one learning for a house entity and version its folder with gitlet
 * (owner 2026-12-31: agents put their learnings from every job into the entity folders; scripts an
 * entity makes are OWNED by it; each entity has its own gitlet account/repo, no network accounts).
 *
 *   entity_save <entity> <message> [file ...]
 *
 *   run from 44.xyz.01.00 (the house folder), or set ENTITIES_DIR to another entities folder.
 *   GITLET_BIN  the compiled gitlet (default ../../#.ref/gitlet.c]j0009/gitlet relative to the house folder).
 *
 *   1. <entity> must be [a-z0-9-] (1 to 40 chars) and a real folder under entities/ (no symlink).
 *   2. APPENDS one dated line to <entity>/learnings.md (the file gets a header the first time). Old lines are never edited.
 *   3. each [file] (a path relative to the entity folder, which must resolve inside it) is OWNED by the entity:
 *      an `OWNER | <file> | <entity> | <date>` row is appended to <entity>/inventory.pdl (once per file).
 *   4. VERSIONS the entity folder with gitlet: <entity>/.gitlet is created on first use, then every file under the
 *      folder is added (not .gitlet, not symlinks, not media or archives, not over 1 MiB, no spaces or newlines in a
 *      name: each is printed as SKIPPED). A commit is made only when the index changed (GITLET_AUTHOR=<entity>, so the
 *      entity is the author of the commit). Plain fork/exec of gitlet, no shell.
 *
 * Exit 0 recorded (prints one RECORDED line), 1 refused or failed (the reason on stderr; a refusal writes nothing),
 * 2 usage. Git is NOT touched here: the caller commits the entity folder with commit_scoped (AGENTS.md).
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>
#include <errno.h>
#include <time.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/wait.h>

#define MAX_MSG 2000
#define MAX_FILE_BYTES (1024L * 1024L)

static char ROOT[PATH_MAX];   /* the entities folder (absolute) */
static char EDIR[PATH_MAX];   /* the entity folder (absolute)   */
static char GBIN[PATH_MAX];   /* the gitlet binary (absolute)   */
static char TODAY[32];

typedef struct { char **v; int n, cap; } List;
static void list_add(List *l, const char *s) {
    if (l->n == l->cap) { l->cap = l->cap ? l->cap * 2 : 64; l->v = realloc(l->v, sizeof(char *) * (size_t)l->cap); if (!l->v) exit(1); }
    l->v[l->n++] = strdup(s);
}

static int media_or_archive(const char *name) {
    static const char *bad[] = {".mp3", ".mp4", ".wav", ".ogg", ".flac", ".m4a", ".webm", ".mkv", ".mov", ".avi",
        ".png", ".jpg", ".jpeg", ".gif", ".webp", ".bmp", ".zip", ".7z", ".tar", ".gz", ".xz", ".bz2", ".bin",
        ".o", ".so", ".exe", ".pdf", ".mid", ".ttf", NULL};
    const char *dot = strrchr(name, '.');
    if (!dot) return 0;
    for (int i = 0; bad[i]; i++) if (!strcasecmp(dot, bad[i])) return 1;
    return 0;
}

/* walk EDIR recursively; rel is the path under EDIR ("" at the top). Collects addable files. */
static void walk(const char *rel, List *files, List *skipped) {
    char dirp[PATH_MAX];
    snprintf(dirp, sizeof(dirp), rel[0] ? "%s/%s" : "%s", EDIR, rel);
    DIR *d = opendir(dirp);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || !strcmp(e->d_name, ".gitlet")) continue;
        char r[PATH_MAX], full[PATH_MAX];
        if (rel[0]) snprintf(r, sizeof(r), "%s/%s", rel, e->d_name);
        else snprintf(r, sizeof(r), "%s", e->d_name);
        snprintf(full, sizeof(full), "%s/%s", EDIR, r);
        struct stat st;
        if (lstat(full, &st) != 0 || S_ISLNK(st.st_mode)) { list_add(skipped, r); continue; }
        if (S_ISDIR(st.st_mode)) { walk(r, files, skipped); continue; }
        if (!S_ISREG(st.st_mode)) continue;
        if (strpbrk(r, " \t\n\r") || media_or_archive(r) || st.st_size > MAX_FILE_BYTES) { list_add(skipped, r); continue; }
        list_add(files, r);
    }
    closedir(d);
}

static char *slurp(const char *path, long *len) {
    FILE *f = fopen(path, "rb");
    if (!f) { if (len) *len = 0; return NULL; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n + 1);
    if (!b) { fclose(f); return NULL; }
    size_t got = fread(b, 1, (size_t)n, f); b[got] = 0; fclose(f);
    if (len) *len = (long)got;
    return b;
}

static int run_gitlet(char *const argv[], const char *author) {
    if (author) setenv("GITLET_AUTHOR", author, 1);
    fflush(stdout);
    pid_t p = fork();
    if (p < 0) return -1;
    if (p == 0) { execv(GBIN, argv); _exit(127); }
    int st = 0; waitpid(p, &st, 0);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

static int fail(const char *why) { fprintf(stderr, "entity_save: REFUSED: %s\n", why); return 1; }

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: entity_save <entity> <message> [file ...]\n");
        return 2;
    }
    const char *ent = argv[1];
    const char *msg = argv[2];

    /* 1. the entity name and folder */
    size_t el = strlen(ent);
    if (el < 1 || el > 40) return fail("entity name must be 1 to 40 characters");
    for (size_t i = 0; i < el; i++) {
        char c = ent[i];
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return fail("entity name must be [a-z0-9-]");
    }
    const char *envroot = getenv("ENTITIES_DIR");
    if (envroot && *envroot) {
        if (!realpath(envroot, ROOT)) return fail("ENTITIES_DIR does not exist");
    } else {
        if (!realpath("@.apps/org-chart/entities", ROOT)) return fail("run from 44.xyz.01.00 (no @.apps/org-chart/entities here)");
    }
    char tmp[PATH_MAX];
    snprintf(tmp, sizeof(tmp), "%s/%s", ROOT, ent);
    if (!realpath(tmp, EDIR)) return fail("no such entity folder");
    struct stat est;
    if (lstat(tmp, &est) != 0 || S_ISLNK(est.st_mode) || !S_ISDIR(est.st_mode)) return fail("entity folder is not a real folder");
    if (strncmp(EDIR, ROOT, strlen(ROOT)) != 0 || EDIR[strlen(ROOT)] != '/') return fail("entity folder is outside entities/");
    if (strstr(EDIR, "xyzfs/users")) return fail("never under xyzfs/users");

    /* the message: one line, bounded */
    size_t ml = strlen(msg);
    if (ml == 0) return fail("empty message");
    if (ml > MAX_MSG) return fail("message longer than 2000 characters");
    char *line = malloc(ml + 1);
    for (size_t i = 0; i <= ml; i++) line[i] = (msg[i] == '\n' || msg[i] == '\r') ? ' ' : msg[i];

    /* the gitlet binary (absolute, before we chdir) */
    const char *gb = getenv("GITLET_BIN");
    if (!gb || !*gb) gb = "../../#.ref/gitlet.c]j0009/gitlet";
    if (!realpath(gb, GBIN) || access(GBIN, X_OK) != 0) {
        return fail("gitlet binary not found: compile it with gcc -O2 -o <bin> \"#.ref/gitlet.c]j0009/gitlet.c\" or set GITLET_BIN");
    }

    time_t now = time(NULL);
    struct tm tmv; localtime_r(&now, &tmv);
    strftime(TODAY, sizeof(TODAY), "%Y-%m-%d %H:%M", &tmv);

    /* the owned files: resolve each inside the entity folder before anything is written */
    List owned = {0}, skipped = {0}, files = {0};
    for (int i = 3; i < argc; i++) {
        char p[PATH_MAX], rp[PATH_MAX];
        snprintf(p, sizeof(p), "%s/%s", EDIR, argv[i]);
        if (!realpath(p, rp)) { fprintf(stderr, "entity_save: REFUSED: no such file in the entity folder: %s\n", argv[i]); return 1; }
        size_t el2 = strlen(EDIR);
        if (strncmp(rp, EDIR, el2) != 0 || rp[el2] != '/') { fprintf(stderr, "entity_save: REFUSED: %s resolves outside the entity folder\n", argv[i]); return 1; }
        struct stat fst;
        if (stat(rp, &fst) != 0 || !S_ISREG(fst.st_mode)) { fprintf(stderr, "entity_save: REFUSED: not a regular file: %s\n", argv[i]); return 1; }
        list_add(&owned, rp + el2 + 1);
    }

    /* 2. learnings.md, appended */
    char lpath[PATH_MAX];
    snprintf(lpath, sizeof(lpath), "%s/learnings.md", EDIR);
    FILE *lf = fopen(lpath, "a");
    if (!lf) { perror("entity_save: learnings.md"); return 1; }
    struct stat lst;
    int fresh = (stat(lpath, &lst) != 0 || lst.st_size == 0);
    if (fresh) fprintf(lf, "# %s: learnings\n\nAppend-only. One dated line per learning from a job, written by entity_save. Old lines are never edited; a correction is a new line.\n\n", ent);
    fprintf(lf, "- %s | %s\n", TODAY, line);
    fclose(lf);

    /* 3. OWNER rows in inventory.pdl (once per file) */
    int owners_new = 0;
    if (owned.n) {
        char ipath[PATH_MAX];
        snprintf(ipath, sizeof(ipath), "%s/inventory.pdl", EDIR);
        long isz = 0; char *inv = slurp(ipath, &isz);
        FILE *inf = NULL;
        for (int i = 0; i < owned.n; i++) {
            char key[PATH_MAX + 128];
            snprintf(key, sizeof(key), "OWNER | %s | %s |", owned.v[i], ent);
            if (inv && strstr(inv, key)) continue;
            if (!inf) inf = fopen(ipath, "a");
            if (!inf) { perror("entity_save: inventory.pdl"); free(inv); return 1; }
            fprintf(inf, "OWNER | %s | %s | %s\n", owned.v[i], ent, TODAY);
            owners_new++;
        }
        if (inf) fclose(inf);
        free(inv);
    }

    /* 4. gitlet: the entity folder is its own repo (the entity is the account) */
    if (chdir(EDIR) != 0) return fail("cannot enter the entity folder");
    struct stat gst;
    if (stat(".gitlet/HEAD", &gst) != 0) {
        char *ia[] = {GBIN, "init", NULL};
        if (run_gitlet(ia, NULL) != 0) return fail("gitlet init failed");
    }
    long before_sz = 0; char *before = slurp(".gitlet/index", &before_sz);

    walk("", &files, &skipped);
    for (int i = 0; i < files.n; i++) {
        char *aa[] = {GBIN, "add", files.v[i], NULL};
        if (run_gitlet(aa, NULL) != 0) { fprintf(stderr, "entity_save: gitlet add failed for %s\n", files.v[i]); }
    }
    for (int i = 0; i < skipped.n; i++) printf("SKIPPED %s\n", skipped.v[i]);

    long after_sz = 0; char *after = slurp(".gitlet/index", &after_sz);
    int changed = !(before && after && before_sz == after_sz && memcmp(before, after, (size_t)after_sz) == 0);
    if (!before && after) changed = 1;
    if (changed) {
        char cmsg[MAX_MSG + 64];
        snprintf(cmsg, sizeof(cmsg), "[%s] %s", ent, line);
        char *ca[] = {GBIN, "commit", cmsg, NULL};
        if (run_gitlet(ca, ent) != 0) return fail("gitlet commit failed");
    }
    free(before); free(after); free(line);

    printf("RECORDED %s learnings=1 owners=%d files=%d skipped=%d commit=%s\n",
           ent, owners_new, files.n, skipped.n, changed ? "yes" : "no");
    return 0;
}
