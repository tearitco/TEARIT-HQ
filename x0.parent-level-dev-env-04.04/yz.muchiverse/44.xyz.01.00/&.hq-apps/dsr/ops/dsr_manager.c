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


/* REAL, NEW 2026-09-15, direct instruction ("now lets fill in the op
 * buttons by category") - the flat 33-row list (kept below, unchanged,
 * for any future caller that still wants "every action in one list")
 * is now ALSO split into the 4 real category boxes the WSR 8.12
 * Trading Desk screenshot itself shows (Research Menus and Tools/
 * Transactions/Other/Quick Search Functions) - dsr.xhtpm's own real
 * template renders each as its own `<panel class="dsr-box">` in the
 * wrap-grid now, replacing the old single flat Actions panel (see
 * NOTES.md's own "Grouped-box layout" entry). Categorization is a real
 * semantic grouping by what each action DOES (research/reporting vs.
 * a real money-moving transaction vs. administrative/navigational vs.
 * the one real search action), not derived from any WSR data file -
 * piece.pdl's own METHOD list has no category field, this house's own
 * design-doc plan explicitly left the actual split to be worked out
 * here. File/Game Options/Settings/Help are deliberately left OUT of
 * every category box - dsr.xhtpm's own `<tabbar>` already represents
 * them, so keeping them ALSO in a category box would be a real, visible
 * duplication, not a fresh action. */

static const char *RESEARCH_LABELS[] = {
    "Research Report", "List Portfolio", "Financial Profile",
    "List Options", "Earnings Report", "Shareholder List",
    "My Corporations", "Chart", "Watchlist", "TICKER", "History",
    "Entity Info", "Culture", "General", "Tools"
};
#define N_RESEARCH (int)(sizeof(RESEARCH_LABELS) / sizeof(RESEARCH_LABELS[0]))

static const char *TRANSACTION_LABELS[] = {
    "Financing", "Private", "Other Trans", "List Futures",
    "Management"
};
#define N_TRANSACTIONS (int)(sizeof(TRANSACTION_LABELS) / sizeof(TRANSACTION_LABELS[0]))

/* REAL, NEW 2026-09-15, direct live report ("db search doesn't need
 * its own pane. just put it under other") - "Quick Search Functions"
 * was a real 1-item box (DB Search alone); folded into Other instead
 * of keeping a whole box for one row. */
static const char *OTHER_LABELS[] = {
    "Select Player", "Misc. Menu", "Auto",
    "End Turn", "Back", "DB Search"
};
#define N_OTHER (int)(sizeof(OTHER_LABELS) / sizeof(OTHER_LABELS[0]))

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
    off += (size_t)snprintf(body + off, sizeof(body) - off, "next_n=%d\n", d.next_n);
    off += (size_t)snprintf(body + off, sizeof(body) - off, "lot=%lld\nstep=%s\npick_name=%s\npick_tick=%s\npick_price=%s\npick_book=%s\npick_ratio=%lld\npick_held=%lld\n", d.lot, money(d.step), c->name, c->tick, money(c->price), money(c->book), c->book ? c->price * 100 / c->book : 0, c->held);
    off += (size_t)snprintf(body + off, sizeof(body) - off, "pick_paid=%s\npick_gain=%s\nlast=%s\nn_market=%d\n", money(c->paid), money(c->held ? dsr_proceeds(&d, c->held, c->price) - c->paid : 0), d.last, d.n);
    for (int i = 0; i < d.n && off < sizeof(body) - 256; i++) {
        const DsrCo *m = &d.co[i];
        off += (size_t)snprintf(body + off, sizeof(body) - off, "mkt_%d_row=%s%s %s %s%s", i, i == d.pick ? "> " : "", m->tick, money(m->price), m->price > m->last_price ? "up" : m->price < m->last_price ? "down" : "", dsr_cheap(&d, m) ? " cheap" : "");
        if (m->held) off += (size_t)snprintf(body + off, sizeof(body) - off, " x%lld", m->held);
        off += (size_t)snprintf(body + off, sizeof(body) - off, "\n");
    }
    off += (size_t)snprintf(body + off, sizeof(body) - off, "n_research=%d\nn_transactions=%d\nn_other=%d\n", N_RESEARCH, N_TRANSACTIONS, N_OTHER);
    for (int i = 0; i < N_RESEARCH && off < sizeof(body) - 256; i++) off += (size_t)snprintf(body + off, sizeof(body) - off, "res_%d_label=%s\n", i, RESEARCH_LABELS[i]);
    for (int i = 0; i < N_TRANSACTIONS && off < sizeof(body) - 256; i++) off += (size_t)snprintf(body + off, sizeof(body) - off, "trn_%d_label=%s\n", i, TRANSACTION_LABELS[i]);
    for (int i = 0; i < N_OTHER && off < sizeof(body) - 256; i++) off += (size_t)snprintf(body + off, sizeof(body) - off, "oth_%d_label=%s\n", i, OTHER_LABELS[i]);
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
