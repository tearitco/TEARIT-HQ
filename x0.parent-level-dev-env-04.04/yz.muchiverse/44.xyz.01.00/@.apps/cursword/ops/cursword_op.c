/* cursword_op called   (the action of events/called): was Cursword named in what was heard?
 * <data> = $AVANTASY_DATA or ~/.local/share/house-listener (the same folder king-guilt uses).
 * in:  <data>/cursword/heard       what the listener heard; read once, then removed (speech never goes through a shell and is not kept)
 * out: <data>/cursword/say         the reply; absent when not called
 *      <data>/cursword/ledger.txt  one row per call, epoch|called|name|reply; the number of rows picks the next reply
 * Names and replies are the CALL and REPLY rows of @.apps/cursword/cursword.pdl, found from this program's own path.
 * Exit 0 whether called or not; 2 = could not do the job. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define HEARD 65536
/* " lower case words one space apart " so that strstr matches whole words only */
static void words(const char *in, char *out, size_t cap) {
    size_t n = 0; out[n++] = ' ';
    for (; *in && n + 2 < cap; in++) {
        if (isalnum((unsigned char)*in)) out[n++] = (char)tolower((unsigned char)*in);
        else if (out[n - 1] != ' ') out[n++] = ' ';
    }
    if (out[n - 1] != ' ') out[n++] = ' ';
    out[n] = 0;
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    const char *v = argv[1];
    if (strcmp(v, "called")) return 2;

    char data[900], say[1024], in[1024], led[1024], rows[2048];
    const char *e = getenv("AVANTASY_DATA"), *h = getenv("HOME");
    if (e && *e) snprintf(data, sizeof data, "%s", e); else snprintf(data, sizeof data, "%s/.local/share/house-listener", h ? h : ".");
    snprintf(say, sizeof say, "%s/cursword/say", data);
    snprintf(in, sizeof in, "%s/cursword/heard", data);
    snprintf(led, sizeof led, "%s/cursword/ledger.txt", data);
    remove(say);                                           /* never leave an old reply to be spoken twice */

    static char raw[HEARD], heard[HEARD + 4];
    FILE *f = fopen(in, "r"); if (!f) return 0;            /* nothing heard */
    size_t got = fread(raw, 1, sizeof raw - 1, f); raw[got] = 0; fclose(f); remove(in);
    for (size_t i = 0; i < got; i++) if (!raw[i]) raw[i] = ' ';
    words(raw, heard, sizeof heard);

    /* <house>/@.apps/cursword/ops/+x/cursword_op.+x : the data file is two folders above the program's folder */
    snprintf(rows, sizeof rows, "%s", argv[0]);
    char *cut = strrchr(rows, '/'); if (!cut) return 2; *cut = 0;
    strncat(rows, "/../../cursword.pdl", sizeof rows - strlen(rows) - 1);
    if (!(f = fopen(rows, "r"))) { fprintf(stderr, "cursword_op: no %s\n", rows); return 2; }
    static char reply[64][200]; char name[200] = "", line[256], want[260], row[200]; int nr = 0;
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "REPLY | %199[^\r\n]", row) == 1) { if (nr < 64) strcpy(reply[nr++], row); }
        else if (!name[0] && sscanf(line, "CALL | %199[^\r\n]", row) == 1) {
            words(row, want, sizeof want);
            if (strlen(want) > 2 && strstr(heard, want)) { size_t n = strlen(want) - 2; memcpy(name, want + 1, n); name[n] = 0; }
        }
    }
    fclose(f);
    if (!name[0] || !nr) return 0;                         /* not called: silence */

    long calls = 0; int c;
    if ((f = fopen(led, "r"))) { while ((c = fgetc(f)) != EOF) if (c == '\n') calls++; fclose(f); }
    const char *r = reply[calls % nr];
    if (!(f = fopen(led, "a"))) return 2;
    fprintf(f, "%ld|called|%s|%s\n", (long)time(NULL), name, r); if (fclose(f)) return 2;
    if (!(f = fopen(say, "w"))) return 2;
    fputs(r, f); if (fclose(f)) return 2;
    printf("called|%s|%s\n", name, r);
    return 0;
}
