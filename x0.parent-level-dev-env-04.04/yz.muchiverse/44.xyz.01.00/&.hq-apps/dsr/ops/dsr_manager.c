/* dsr_manager.c - real, separate manager process for the DSR (Desk
 * Street Raider) toy. Same house convention every other real HQ app
 * uses (db-hq-pal, chat-hai, network-browser): a real, compiled
 * manager owns state, publishes a plain key=value projection
 * (state/ui.txt) the generic khtpm_core_render.c renders through its
 * already-generic tag vocabulary - zero new per-project C in the
 * renderer itself.
 *
 * Direct instruction, 2026-09-14: "u can make the toy, and even try to
 * make the display. theres no difference between its gui and
 * 014.wsr-pal...+2/ cept it should be in x11-hq format... can we do
 * that first?" - this is the DISPLAY-FIRST pass: real field values
 * (Turn/Active corp/Wallet/Balance Sheet/News/World Status) sourced
 * from a real, editable state file (dsr_state.pdl, NOT hardcoded here)
 * matching the original wsr-pal's own wsr_compose_frame.c field shape
 * exactly (see that file's own "Cash.........." etc. line formats),
 * and the real 34-item action menu (order matches the direct frame
 * dump the user pasted, not piece.pdl's own unordered METHOD list -
 * see this file's own header for the sequence). Every action is a
 * real, honest `action="void"` stub for now (same convention castle's
 * own menu_gameplay.chtpm uses) - the ledger-driven economy mechanic
 * itself (TEST-GAMES-ROADMAP.md §6) is separate, staged, later work.
 * The fold/collapse ("[^] Actions" vs "[>] Actions [+]") interaction
 * the original ASCII UI has is NOT reproduced yet either - this pass
 * is a flat, always-visible action list, a real, deliberate
 * simplification recorded here and in
 * xyzfs/.../home/projects/dsr/NOTES.md, not a bug.
 *
 * Usage: dsr_manager.+x <house_root>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <time.h>
#include "dsr_core.h"

#define PB 4096


/* rename() will not replace an existing file on Windows: without this the window would keep showing the first values forever. */
#ifdef _WIN32
#include <windows.h>
static void replace_file(const char *from, const char *to) { MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING); }
#else
static void replace_file(const char *from, const char *to) { rename(from, to); }
#endif
static void write_small_file(const char *path, const char *content) {
    char tmp[PB];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fputs(content, f);
    fclose(f);
    replace_file(tmp, path);
}

/* "-12.34" from cents. Four slots so one format call can use several. */
static const char *money(long long v) {
    static char b[4][32]; static int k; char *s = b[k = (k + 1) % 4]; long long a = v < 0 ? -v : v;
    snprintf(s, 32, "%s%lld.%02lld", v < 0 ? "-" : "", a / 100, a % 100);
    return s;
}

/* Everything the window shows about money and companies is replayed from state/ledger.txt (dsr_core.h); nothing here is stored. */
static void publish(const char *pkg) {
    Dsr d; char body[PB * 4], path[PB];
    if (!dsr_load(pkg, &d)) return;
    const DsrCo *c = &d.co[d.pick];
    size_t off = (size_t)snprintf(body, sizeof(body), "month=%lld\ncash=%s\ndebt=%s\nworth=%s\nroom=%s\n", d.month, money(d.cash), money(d.debt), money(dsr_worth(&d)), money(dsr_room(&d)));
    {
        long long held = 0, sum = 0; int cheap = 0; char tape[400]; size_t t = 0; tape[0] = 0;
        for (int i = 0; i < d.n; i++) {
            held += d.co[i].held * d.co[i].price; sum += d.co[i].book ? d.co[i].price * 100 / d.co[i].book : 0; cheap += dsr_cheap(&d, &d.co[i]);
            if (t < sizeof(tape) - 40) t += (size_t)snprintf(tape + t, sizeof(tape) - t, "%s %s   ", d.co[i].tick, money(d.co[i].price));
        }
        off += (size_t)snprintf(body + off, sizeof(body) - off, "holdings=%s\nassets=%s\navg_ratio=%lld\nn_cheap=%d\nrate=%s\nfee=%lld.%lld\ntape=%s\n", money(held), money(d.cash + held), d.n ? sum / d.n : 0, cheap, money(d.rate), d.fee / 10, d.fee % 10, tape);
    }
    off += (size_t)snprintf(body + off, sizeof(body) - off, "next_n=%d\n", d.next_n);
    off += (size_t)snprintf(body + off, sizeof(body) - off, "lot=%lld\nstep=%s\npick_name=%s\npick_tick=%s\npick_price=%s\npick_book=%s\npick_ratio=%lld\npick_held=%lld\n", d.lot, money(d.step), c->name, c->tick, money(c->price), money(c->book), c->book ? c->price * 100 / c->book : 0, c->held);
    off += (size_t)snprintf(body + off, sizeof(body) - off, "pick_paid=%s\npick_gain=%s\nlast=%s\nn_market=%d\n", money(c->paid), money(c->held ? dsr_proceeds(&d, c->held, c->price) - c->paid : 0), d.last, d.n);
    int nq = d.n < 6 ? d.n : 6;      /* the quote box shows six: the picked company and the ones after it */
    off += (size_t)snprintf(body + off, sizeof(body) - off, "n_quotes=%d\n", nq);
    for (int i = 0; i < nq && off < sizeof(body) - 256; i++) {
        const DsrCo *m = &d.co[(d.pick + i) % d.n];
        off += (size_t)snprintf(body + off, sizeof(body) - off, "quo_%d_row=%s%s %s %s%s\n", i, i ? "" : "> ", m->tick, money(m->price), m->price > m->last_price ? "up" : m->price < m->last_price ? "down" : "", dsr_cheap(&d, m) ? " cheap" : "");
    }
    for (int i = 0; i < d.n && off < sizeof(body) - 256; i++) {
        const DsrCo *m = &d.co[i];
        off += (size_t)snprintf(body + off, sizeof(body) - off, "mkt_%d_row=%s%s %s %s%s", i, i == d.pick ? "> " : "", m->tick, money(m->price), m->price > m->last_price ? "up" : m->price < m->last_price ? "down" : "", dsr_cheap(&d, m) ? " cheap" : "");
        if (m->held) off += (size_t)snprintf(body + off, sizeof(body) - off, " x%lld", m->held);
        off += (size_t)snprintf(body + off, sizeof(body) - off, "\n");
    }
    off += (size_t)snprintf(body + off, sizeof(body) - off, "n_news=%d\n", d.n_news);
    for (int i = 0; i < d.n_news && off < sizeof(body) - 256; i++) off += (size_t)snprintf(body + off, sizeof(body) - off, "news_%d_row=%s\n", i, d.news[i]);
    snprintf(path, sizeof(path), "%s/state/ui.txt", pkg);
    write_small_file(path, body);
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "Usage: dsr_manager.+x <house_root>\n"); return 1; }
    char pkg[PB], ledger[PB];
    snprintf(pkg, sizeof(pkg), "%s/&.hq-apps/dsr", argv[1]);
    snprintf(ledger, sizeof(ledger), "%s/state/ledger.txt", pkg);
    struct stat st; long long seen = -1;
    for (;;) {      /* the ledger only grows, so its size says whether there is anything new */
        long long size = stat(ledger, &st) == 0 ? (long long)st.st_size : 0;
        if (size != seen) { seen = size; publish(pkg); }
        struct timespec ts = {0, 400 * 1000 * 1000L};
        nanosleep(&ts, NULL);
    }
    return 0;
}
