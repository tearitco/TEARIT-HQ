/* doom4_path_op <file-or-dir>
 * Exit 1 when a regular file names the live Doom app, an absolute
 * house path, or a home directory. A symlink is a hit too.
 * Exit 0 prints PASS 0. Exit 2 is usage or an unreadable path.
 */
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static int bad;

static void hit(const char *path, int line, const char *text)
{
    fprintf(stderr, "BAD %s:%d:%s", path, line, text);
    if (text[0] && text[strlen(text) - 1] != '\n')
        fputc('\n', stderr);
    bad++;
}

static int text_has_live(const char *s)
{
    const char *house = "NNEST" "-" "12.00";
    const char *home = "/home/" "no/";
    const char *app = "@.apps" "/doom";
    const char *p;
    if (strstr(s, house) || strstr(s, home))
        return 1;
    p = strstr(s, app);
    while (p) {
        if (p[11] != '4')
            return 1;
        p = strstr(p + 12, app);
    }
    return 0;
}

static int scan_file(const char *path)
{
    FILE *f = fopen(path, "r");
    char buf[4096];
    int n = 0;
    if (!f) {
        fprintf(stderr, "open %s\n", path);
        return 2;
    }
    while (fgets(buf, sizeof buf, f)) {
        n++;
        if (text_has_live(buf))
            hit(path, n, buf);
    }
    fclose(f);
    return 0;
}

static int walk(const char *path)
{
    struct stat st;
    DIR *d;
    struct dirent *e;
    if (lstat(path, &st) != 0) {
        fprintf(stderr, "stat %s\n", path);
        return 2;
    }
    if (S_ISLNK(st.st_mode)) {
        hit(path, 0, "symlink\n");
        return 0;
    }
    if (S_ISREG(st.st_mode))
        return scan_file(path);
    if (!S_ISDIR(st.st_mode))
        return 0;
    d = opendir(path);
    if (!d) {
        fprintf(stderr, "opendir %s\n", path);
        return 2;
    }
    while ((e = readdir(d)) != NULL) {
        char child[4096];
        int rc;
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        if (snprintf(child, sizeof child, "%s/%s", path, e->d_name) >= (int)sizeof child) {
            fprintf(stderr, "path too long\n");
            closedir(d);
            return 2;
        }
        rc = walk(child);
        if (rc == 2) {
            closedir(d);
            return 2;
        }
    }
    closedir(d);
    return 0;
}

int main(int argc, char **argv)
{
    int rc;
    if (argc != 2) {
        fprintf(stderr, "usage: doom4_path_op <file-or-dir>\n");
        return 2;
    }
    rc = walk(argv[1]);
    if (rc)
        return rc;
    if (bad) {
        fprintf(stderr, "FAIL %d\n", bad);
        return 1;
    }
    printf("PASS 0\n");
    return 0;
}
