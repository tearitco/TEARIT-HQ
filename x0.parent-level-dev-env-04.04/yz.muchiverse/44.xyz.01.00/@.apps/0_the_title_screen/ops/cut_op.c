/* cut_op (2026-12-13): play a cutscene as dialogue steps written into the editor's layout feed.
 *   cut_op <app_dir> show <scene> <n> <feed_file>
 * DATA <app_dir>/cutscene.pdl: rows "LINE | scene | n | speaker | text" (" | " separated, '#' comments); only rows of <scene> count; N = highest n; speaker "-" means narration.
 * BEHAVIOUR: for 1 <= n <= N write <feed_file> atomically (write <feed_file>.tmp, rename): lay_on=1, lay_cut=1, lay_title=<speaker or "...">, n_lay=3, lay_0_label=<text>, lay_0_act=void, lay_1_label=Next, lay_1_act='<exe>' '<app_dir>' show <scene> <n+1> '<feed_file>', lay_2_label=Skip cutscene, lay_2_act='<exe>' '<app_dir>' show <scene> <N+1> '<feed_file>'; <exe> is the absolute path of this program (realpath of /proc/self/exe). Print "STEP <n>/<N>". n > N: write exactly "lay_on=" and "n_lay=0", print "END".
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/cut_op.+x ops/cut_op.c */
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE   /* 2026-12-15: realpath() on glibc 2.36 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXR 256
#define MAXTXT 512
#define MAXP 3500
static int nrows;
static int rown[MAXR];
static char rowt[MAXR][MAXTXT];
static char rows[MAXR][128];
static void trim(char *s) { char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; char *b = s; while (*b == ' ' || *b == '\t') b++; if (b != s) memmove(s, b, strlen(b) + 1); }
static int has_quote(const char *s) { return strchr(s, '\'') != NULL; }
static int parse_int(const char *s, int *out) { char *e; long v; if (!s || !*s) return 0; v = strtol(s, &e, 10); if (e == s || *e || v < -2147483648L || v > 2147483647L) return 0; *out = (int)v; return 1; }
static int load_rows(const char *app_dir, const char *scene) { char p[MAXP], ln[2048]; nrows = 0; snprintf(p, sizeof p, "%s/cutscene.pdl", app_dir); FILE *f = fopen(p, "r"); if (!f) return 4;
    while (fgets(ln, sizeof ln, f)) { char *g[5]; int k = 0; char *c = ln; char *b; while (k < 5) { g[k++] = c; b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; } for (int j = 0; j < k; j++) trim(g[j]); if (!g[0][0] || g[0][0] == '#') continue; if (k < 5) continue; if (strcmp(g[0], "LINE") || strcmp(g[1], scene)) continue; int nn; if (!parse_int(g[2], &nn)) continue; if (nrows < MAXR) { rown[nrows] = nn; snprintf(rowt[nrows], MAXTXT, "%s", g[4]); snprintf(rows[nrows], sizeof rows[0], "%s", g[3]); nrows++; } }
    fclose(f); if (!nrows) return 2; return 0; }
int main(int argc, char **argv) { if (argc < 6 || strcmp(argv[2], "show")) { fprintf(stderr, "usage: cut_op <app_dir> show <scene> <n> <feed_file>\n"); return 2; } const char *app_dir = argv[1], *scene = argv[3], *feed = argv[5]; int n; if (has_quote(app_dir) || has_quote(scene) || has_quote(feed) || strchr(app_dir, '\n') || strchr(scene, '\n') || strchr(feed, '\n')) { fprintf(stderr, "cut_op: bad argument\n"); return 3; } if (!parse_int(argv[4], &n) || n < 1) { fprintf(stderr, "cut_op: bad n\n"); return 2; } { int rc = load_rows(app_dir, scene); if (rc) return rc; } int N = 0; for (int i = 0; i < nrows; i++) if (rown[i] > N) N = rown[i]; if (n > N) { char tmp[MAXP]; FILE *o; snprintf(tmp, sizeof tmp, "%s.tmp", feed); o = fopen(tmp, "w"); if (!o) return 4; fprintf(o, "lay_on=\n"); fprintf(o, "n_lay=0\n"); if (ferror(o) || fclose(o)) return 4; if (rename(tmp, feed)) return 4; printf("END\n"); return 0; } char exe[4096], actn[16384], acts[16384], tmp[MAXP]; int found = -1; for (int i = 0; i < nrows; i++) if (rown[i] == n) { found = i; break; } const char *title = "..."; const char *text = ""; if (found >= 0) { if (strcmp(rows[found], "-")) title = rows[found]; text = rowt[found]; } if (!realpath("/proc/self/exe", exe)) return 4; int cn = snprintf(actn, sizeof actn, "'%s' '%s' show %s %d '%s'", exe, app_dir, scene, n + 1, feed); if (cn < 0 || (size_t)cn >= sizeof actn) return 4; cn = snprintf(acts, sizeof acts, "'%s' '%s' show %s %d '%s'", exe, app_dir, scene, N + 1, feed); if (cn < 0 || (size_t)cn >= sizeof acts) return 4; snprintf(tmp, sizeof tmp, "%s.tmp", feed); FILE *o = fopen(tmp, "w"); if (!o) return 4; fprintf(o, "lay_on=1\n"); fprintf(o, "lay_cut=1\n"); fprintf(o, "lay_title=%s\n", title); fprintf(o, "n_lay=3\n"); fprintf(o, "lay_0_label=%s\n", text); fprintf(o, "lay_0_act=void\n"); fprintf(o, "lay_1_label=Next\n"); fprintf(o, "lay_1_act=%s\n", actn); fprintf(o, "lay_2_label=Skip cutscene\n"); fprintf(o, "lay_2_act=%s\n", acts); if (ferror(o) || fclose(o)) return 4; if (rename(tmp, feed)) return 4; printf("STEP %d/%d\n", n, N); return 0; }
