/* ledger_slot_op - named save slots for a game whose whole save is one append-only text ledger.
 *
 * Usage:  ledger_slot_op <ledger> <slotdir> save <name>
 *         ledger_slot_op <ledger> <slotdir> load <name>
 *         ledger_slot_op <ledger> <slotdir> list
 *         ledger_slot_op --describe
 *
 *   save  copies <ledger> to <slotdir>/<name>.ledger (creates <slotdir>). Never overwrites: exit 3 if the slot exists.
 *   load  first copies the current <ledger> to <slotdir>/before-load-N.ledger (N = first free number from 1),
 *         then replaces <ledger> with the slot. Nothing is ever trimmed or deleted.
 *   list  one line per slot, "SLOT <name> <lines>", sorted by name. before-load-N copies are listed too.
 *
 * Names: 1 to 24 characters of a-z 0-9 - only, and not starting with "before-load" (exit 2 otherwise).
 * Exit codes: 0 done; 2 bad usage or bad name; 3 missing ledger or slot, slot already exists, or the slot
 * directory already holds 200 .ledger files (save refused); 1 I/O error.
 * Every write goes to a temp file that is fsync'd and then rename()d into place.
 * Pure C, one file, no shared headers. The harness case is harness/cases/ledger_slot.pdl.
 */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define NAME_MAX_CHARS 24
#define SLOT_CAP 200
#define PATH_CAP 4096
#define BEFORE_PREFIX "before-load"
#define LEDGER_EXT ".ledger"
#define LEDGER_EXT_LEN 7

static int usage(void)
{
    fprintf(stderr, "usage: ledger_slot_op <ledger> <slotdir> save <name> | load <name> | list\n"
                    "       ledger_slot_op --describe\n");
    return 2;
}

/* 1-24 characters of a-z 0-9 - (no other rule). */
static int name_chars_ok(const char *s)
{
    size_t n = strlen(s);
    if (n < 1 || n > NAME_MAX_CHARS)
        return 0;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'))
            return 0;
    }
    return 1;
}

/* A name the user may save or load: the characters, and not a reserved before-load name. */
static int slot_name_ok(const char *s)
{
    if (!name_chars_ok(s))
        return 0;
    return strncmp(s, BEFORE_PREFIX, sizeof BEFORE_PREFIX - 1) != 0;
}

/* 1 = exists, 0 = does not exist, -1 = error (errno set). */
static int exists(const char *path)
{
    struct stat st;
    if (stat(path, &st) == 0)
        return 1;
    return errno == ENOENT ? 0 : -1;
}

static int check_present(const char *path, const char *what)
{
    int r = exists(path);
    if (r < 0) {
        fprintf(stderr, "ledger_slot_op: cannot look at %s: %s\n", path, strerror(errno));
        return 1;
    }
    if (r == 0) {
        fprintf(stderr, "ledger_slot_op: no %s at %s\n", what, path);
        return 3;
    }
    return 0;
}

static int join_path(char *out, const char *dir, const char *file)
{
    int n = snprintf(out, PATH_CAP, "%s/%s", dir, file);
    return (n > 0 && n < PATH_CAP) ? 0 : -1;
}

/* A temp file in dir that no slot listing can mistake for a slot (it does not end in .ledger). */
static int temp_in(char *out, const char *dir)
{
    int n = snprintf(out, PATH_CAP, "%s/.ledger_slot-%ld.part", dir, (long)getpid());
    return (n > 0 && n < PATH_CAP) ? 0 : -1;
}

/* mkdir -p */
static int make_dirs(const char *path)
{
    char buf[PATH_CAP];
    size_t n = strlen(path);
    if (n == 0 || n >= sizeof buf)
        return -1;
    memcpy(buf, path, n + 1);
    for (size_t i = 1; i <= n; i++) {
        if (buf[i] == '/' || buf[i] == '\0') {
            char keep = buf[i];
            buf[i] = '\0';
            if (mkdir(buf, 0777) != 0 && errno != EEXIST)
                return -1;
            buf[i] = keep;
        }
    }
    return 0;
}

/* Copy src to dst through tmp: write tmp, fsync it, rename(tmp, dst). On any failure dst is untouched. */
static int copy_atomic(const char *src, const char *tmp, const char *dst)
{
    static char buf[65536];
    FILE *in = fopen(src, "rb");
    if (!in)
        return -1;
    FILE *out = fopen(tmp, "wb");
    if (!out) {
        fclose(in);
        return -1;
    }
    int ok = 1;
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            ok = 0;
            break;
        }
    }
    if (ferror(in))
        ok = 0;
    fclose(in);
    if (fflush(out) != 0 || fsync(fileno(out)) != 0)
        ok = 0;
    if (fclose(out) != 0)
        ok = 0;
    if (!ok || rename(tmp, dst) != 0) {
        unlink(tmp);
        return -1;
    }
    return 0;
}

/* Lines = newline count, plus one for a last line with no newline. -1 on error. */
static long count_lines(const char *path)
{
    static char buf[65536];
    FILE *f = fopen(path, "rb");
    if (!f)
        return -1;
    long lines = 0;
    size_t total = 0, n;
    int last = '\n';
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) {
        for (size_t i = 0; i < n; i++)
            if (buf[i] == '\n')
                lines++;
        total += n;
        last = (unsigned char)buf[n - 1];
    }
    int bad = ferror(f);
    fclose(f);
    if (bad)
        return -1;
    if (total > 0 && last != '\n')
        lines++;
    return lines;
}

/* Number of files in dir whose name ends in .ledger. 0 when the dir does not exist yet. -1 on error. */
static int count_ledgers(const char *dir, int *out)
{
    *out = 0;
    DIR *d = opendir(dir);
    if (!d)
        return errno == ENOENT ? 0 : -1;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        size_t l = strlen(e->d_name);
        if (l > LEDGER_EXT_LEN && strcmp(e->d_name + l - LEDGER_EXT_LEN, LEDGER_EXT) == 0)
            (*out)++;
    }
    closedir(d);
    return 0;
}

static int do_save(const char *ledger, const char *slotdir, const char *name)
{
    char fname[NAME_MAX_CHARS + 16], slot[PATH_CAP], tmp[PATH_CAP];
    snprintf(fname, sizeof fname, "%s%s", name, LEDGER_EXT);

    int rc = check_present(ledger, "ledger");
    if (rc)
        return rc;
    if (make_dirs(slotdir) != 0 || join_path(slot, slotdir, fname) != 0 || temp_in(tmp, slotdir) != 0) {
        fprintf(stderr, "ledger_slot_op: cannot use slot dir %s\n", slotdir);
        return 1;
    }
    int r = exists(slot);
    if (r < 0) {
        fprintf(stderr, "ledger_slot_op: cannot look at %s: %s\n", slot, strerror(errno));
        return 1;
    }
    if (r == 1) {
        fprintf(stderr, "ledger_slot_op: slot %s already exists; not overwritten\n", name);
        return 3;
    }
    int count = 0;
    if (count_ledgers(slotdir, &count) != 0) {
        fprintf(stderr, "ledger_slot_op: cannot read slot dir %s: %s\n", slotdir, strerror(errno));
        return 1;
    }
    if (count >= SLOT_CAP) {
        fprintf(stderr, "ledger_slot_op: slot dir %s already holds %d .ledger files (cap %d); save refused, nothing deleted\n",
                slotdir, count, SLOT_CAP);
        return 3;
    }
    if (copy_atomic(ledger, tmp, slot) != 0) {
        fprintf(stderr, "ledger_slot_op: could not copy %s to %s\n", ledger, slot);
        return 1;
    }
    printf("saved %s (%ld lines) to %s\n", name, count_lines(slot), slot);
    return 0;
}

static int do_load(const char *ledger, const char *slotdir, const char *name)
{
    char fname[NAME_MAX_CHARS + 16], slot[PATH_CAP], backup[PATH_CAP], tmp[PATH_CAP];
    char bname[64], ldir[PATH_CAP];
    snprintf(fname, sizeof fname, "%s%s", name, LEDGER_EXT);

    int rc = check_present(ledger, "ledger");
    if (rc)
        return rc;
    if (join_path(slot, slotdir, fname) != 0)
        return 1;
    rc = check_present(slot, "slot");
    if (rc)
        return rc;

    /* First free before-load-N: the current ledger is kept before anything is replaced. */
    for (int n = 1;; n++) {
        snprintf(bname, sizeof bname, "before-load-%d%s", n, LEDGER_EXT);
        if (join_path(backup, slotdir, bname) != 0)
            return 1;
        int r = exists(backup);
        if (r < 0) {
            fprintf(stderr, "ledger_slot_op: cannot look at %s: %s\n", backup, strerror(errno));
            return 1;
        }
        if (r == 0)
            break;
    }
    if (temp_in(tmp, slotdir) != 0 || copy_atomic(ledger, tmp, backup) != 0) {
        fprintf(stderr, "ledger_slot_op: could not keep the current ledger at %s; load refused, nothing changed\n", backup);
        return 1;
    }

    /* Replace the ledger: the temp file sits beside it so rename() stays on one filesystem. */
    snprintf(ldir, sizeof ldir, "%s", ledger);
    char *slash = strrchr(ldir, '/');
    if (slash == NULL)
        strcpy(ldir, ".");
    else if (slash == ldir)
        ldir[1] = '\0';
    else
        *slash = '\0';
    if (temp_in(tmp, ldir) != 0 || copy_atomic(slot, tmp, ledger) != 0) {
        fprintf(stderr, "ledger_slot_op: load of %s failed; the ledger before it is %s\n", name, backup);
        return 1;
    }
    printf("loaded %s; the ledger before it is kept as %s\n", name, backup);
    return 0;
}

static int cmp_names(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static int do_list(const char *slotdir)
{
    DIR *d = opendir(slotdir);
    if (!d) {
        if (errno == ENOENT)
            return 0; /* no slot dir yet: no slots */
        fprintf(stderr, "ledger_slot_op: cannot read slot dir %s: %s\n", slotdir, strerror(errno));
        return 1;
    }
    size_t cap = 16, cnt = 0;
    char **names = malloc(cap * sizeof *names);
    if (!names) {
        closedir(d);
        return 1;
    }
    struct dirent *e;
    errno = 0;
    while ((e = readdir(d)) != NULL) {
        size_t l = strlen(e->d_name);
        if (l <= LEDGER_EXT_LEN || strcmp(e->d_name + l - LEDGER_EXT_LEN, LEDGER_EXT) != 0)
            continue;
        size_t bl = l - LEDGER_EXT_LEN;
        if (bl > NAME_MAX_CHARS)
            continue;
        char base[NAME_MAX_CHARS + 1];
        memcpy(base, e->d_name, bl);
        base[bl] = '\0';
        if (!name_chars_ok(base))
            continue;
        if (cnt == cap) {
            char **grown = realloc(names, cap * 2 * sizeof *names);
            if (!grown) {
                closedir(d);
                return 1;
            }
            names = grown;
            cap *= 2;
        }
        names[cnt] = strdup(base);
        if (!names[cnt]) {
            closedir(d);
            return 1;
        }
        cnt++;
    }
    int read_err = errno;
    closedir(d);
    if (read_err != 0) {
        fprintf(stderr, "ledger_slot_op: cannot read slot dir %s: %s\n", slotdir, strerror(read_err));
        for (size_t i = 0; i < cnt; i++)
            free(names[i]);
        free(names);
        return 1;
    }
    qsort(names, cnt, sizeof *names, cmp_names);

    int rc = 0;
    for (size_t i = 0; i < cnt; i++) {
        char fname[NAME_MAX_CHARS + 16], path[PATH_CAP];
        snprintf(fname, sizeof fname, "%s%s", names[i], LEDGER_EXT);
        if (join_path(path, slotdir, fname) != 0) {
            rc = 1;
            continue;
        }
        long lines = count_lines(path);
        if (lines < 0) {
            fprintf(stderr, "ledger_slot_op: cannot read %s: %s\n", path, strerror(errno));
            rc = 1;
            continue;
        }
        printf("SLOT %s %ld\n", names[i], lines);
    }
    for (size_t i = 0; i < cnt; i++)
        free(names[i]);
    free(names);
    return rc;
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--describe") == 0) {
        printf("ledger_slot_op: named save slots for a one-ledger save (save, load with the old ledger kept as before-load-N, list); nothing is ever lost or trimmed\n");
        return 0;
    }
    if (argc < 4)
        return usage();
    const char *ledger = argv[1];
    const char *slotdir = argv[2];
    const char *verb = argv[3];
    if (ledger[0] == '\0' || slotdir[0] == '\0')
        return usage();
    if (strcmp(verb, "list") == 0)
        return argc == 4 ? do_list(slotdir) : usage();
    if (strcmp(verb, "save") != 0 && strcmp(verb, "load") != 0)
        return usage();
    if (argc != 5)
        return usage();
    const char *name = argv[4];
    if (!slot_name_ok(name)) {
        fprintf(stderr, "ledger_slot_op: bad name '%s': use 1-24 of a-z 0-9 - and not a name starting with before-load\n", name);
        return 2;
    }
    if (strcmp(verb, "save") == 0)
        return do_save(ledger, slotdir, name);
    return do_load(ledger, slotdir, name);
}
