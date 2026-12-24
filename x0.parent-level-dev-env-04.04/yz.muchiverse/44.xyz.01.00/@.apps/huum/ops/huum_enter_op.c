/* huum_enter_op - DROP THE PLAYER INTO THE HUUM HOUSE when a window opens it (2026-12-24, owner: "hook huum_enter on window open", "i should be dropped into control ez af").
 *
 *   huum_enter_op <house> <book> <page> [--dry]      the page_change hook row of rpg-edit-hq/board/page_hooks.pdl (args are whole tokens, PCHQ_PKG is in the environment like for hud_op)
 *
 * Does something ONLY when the book is huum and the page is interior, and ONLY ONCE PER ENGINE SESSION of the window: the marker <pkg>/pieces/system/huum_entered.txt holds the bv_session it already entered (a new window or a reset session
 * has a new session, so it enters again; flipping pages inside one session never restarts the game). It then starts, through the process funnel kh_spawn.sh (registered, ends with nobody: owner 0 = keep for the one run), the verb
 *     sh @.apps/piececraft-hq/ops/doom_event.sh huum_enter       (archive the interior play ledger, START row, project, events, bodies, held item = hand, In: ON if off, first person)
 * after a short wait so the engine session is up. Possession itself is the page's `auto_possess=` line (cells.txt), read by the engine.
 * --dry prints the line it would run instead of running it (the harness case). Exit 0 always for a normal skip or a start; 2 usage; 3 no PCHQ_PKG when one is needed; 4 refused unsafe characters.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o +x/huum_enter_op.+x huum_enter_op.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <sys/stat.h>
#define WAIT_S 8   /* RULE guess: seconds the engine needs after the page change before keys and the camera verbs can land */
static int safe(const char *s) { for (; *s; s++) if (*s == '\'' || *s == '\n' || *s == '\r' || *s == '`' || *s == '$') return 0; return 1; }
static void kv(const char *path, const char *key, char *out, size_t n) {
    FILE *f = fopen(path, "r"); char ln[1100]; size_t kl = strlen(key); out[0] = 0; if (!f) return;
    while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, key, kl) && ln[kl] == '=') { snprintf(out, n, "%s", ln + kl + 1); out[strcspn(out, "\r\n")] = 0; break; }
    fclose(f);
}
int main(int argc, char **argv) {
    if (argc < 4) { fputs("usage: huum_enter_op <house> <book> <page> [--dry]\n", stderr); return 2; }
    const char *house = argv[1], *book = argv[2], *page = argv[3]; int dry = argc > 4 && !strcmp(argv[4], "--dry");
    if (strcmp(book, "huum") || strncasecmp(page, "interior", 8)) { puts("SKIP not-huum-interior"); return 0; }   /* the hook passes the page LABEL "Interior" (its text is split at the first space), like huum_life_op */
    const char *pkg = getenv("PCHQ_PKG"); if (!pkg || !*pkg) { puts("SKIP no-window"); return 3; }
    if (!safe(house) || !safe(pkg)) { fputs("ERR unsafe characters\n", stderr); return 4; }
    char ui[1300], ses[1100], mk[1300], old[1100];
    snprintf(ui, sizeof ui, "%s/board/state/ui.txt", pkg); kv(ui, "bv_session", ses, sizeof ses);
    if (!ses[0]) { snprintf(ui, sizeof ui, "%s/../board/state/ui.txt", pkg); kv(ui, "bv_session", ses, sizeof ses); }   /* the DEFAULT editor package keeps its board state beside the package, an instance inside it */
    snprintf(mk, sizeof mk, "%s/pieces/system/huum_entered.txt", pkg); { FILE *f = fopen(mk, "r"); old[0] = 0; if (f) { if (fgets(old, sizeof old, f)) old[strcspn(old, "\r\n")] = 0; fclose(f); } }
    if (!ses[0]) strcpy(ses, "no-session");   /* never an empty marker: an unknown session enters once, then skips */
    char dk[200]; { size_t dn = 0; for (const char *q = page; *q && *q != '(' && dn + 1 < sizeof dk; q++) dk[dn++] = (*q == ' ') ? '_' : (char)((*q >= 'A' && *q <= 'Z') ? *q + 32 : *q); while (dn > 0 && dk[dn - 1] == '_') dn--; dk[dn] = 0;   /* 2026-12-24: the marker is session AND desk, so opening interior_alpha or beta after the first desk of the same window enters again (the menu route skipped them as already entered) */
      size_t sl = strlen(ses); if (sl + 1 + dn + 1 < sizeof ses) { ses[sl] = '|'; memcpy(ses + sl + 1, dk, dn + 1); } }
    if (!strcmp(ses, old)) { puts("SKIP already-entered-this-session"); return 0; }
    { FILE *f = fopen(mk, "w"); if (f) { fprintf(f, "%s\n", ses); fclose(f); } }   /* the marker first, so a second hook in the same second does not start it twice */
    if (strspn(dk, "abcdefghijklmnopqrstuvwxyz0123456789_") != strlen(dk) || !dk[0]) strcpy(dk, "interior");   /* the desk id goes into a shell word: letters, digits, underscore only */
    char cmd[4000];
    snprintf(cmd, sizeof cmd, "sh '%s/&.widgits/_shared-lib/kh_spawn.sh' '%s' 0 huum-enter -- sh -c 'sleep %d; PCHQ_PKG=\"$1\" HUUM_DESK=\"$3\" sh \"$2\" huum_enter' sh '%s' '%s/@.apps/piececraft-hq/ops/doom_event.sh' '%s' >/dev/null 2>&1",
             house, house, WAIT_S, pkg, house, dk);
    if (dry) { printf("ENTER %s\n", cmd); return 0; }
    puts("ENTER start"); int rc = system(cmd); (void)rc; return 0;   /* the funnel detaches: this returns at once */
}
