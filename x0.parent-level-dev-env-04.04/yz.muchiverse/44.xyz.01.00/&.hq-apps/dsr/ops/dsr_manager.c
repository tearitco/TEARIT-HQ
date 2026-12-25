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

/* The chart: the picked company's price and book value by month, drawn as raw RGBA pixels for the window's <canvas> (frame size in the sibling receipt).
 * Two file names take turns, so the window always sees a new name and never a half-written picture. */
#define CW 1316
#define CH 68
static void dot(unsigned char *px, int x, int y, int r, int g, int b) {
    if (x < 0 || y < 0 || x >= CW || y >= CH) return;
    unsigned char *p = px + (y * CW + x) * 4; p[0] = (unsigned char)r; p[1] = (unsigned char)g; p[2] = (unsigned char)b; p[3] = 255;
}
static void series(unsigned char *px, const long long *v, int n, long long lo, long long hi, int r, int g, int b) {
    int px0 = 0, py0 = 0;
    for (int i = 0; i < n; i++) {
        int x = 4 + (int)((long long)i * (CW - 9) / (DSR_HIST - 1)), y = CH - 6 - (int)((v[i] - lo) * (CH - 30) / (hi - lo));
        if (i) for (int s = px0; s <= x; s++) { int a = py0 + (y - py0) * (s - px0) / (x > px0 ? x - px0 : 1); dot(px, s, a, r, g, b); dot(px, s, a + 1, r, g, b); }
        for (int dx = -2; dx <= 2; dx++) for (int dy = -2; dy <= 2; dy++) dot(px, x + dx, y + dy, r, g, b);
        px0 = x; py0 = y;
    }
}
static void draw_chart(const char *pkg, const DsrCo *c, char *out, size_t out_sz) {
    static unsigned char px[CW * CH * 4]; static int turn;
    char path[PB], rc[PB]; long long lo = c->hp[0], hi = c->hp[0];
    for (int i = 0; i < c->nh; i++) {
        if (c->hp[i] < lo) lo = c->hp[i];
        if (c->hp[i] > hi) hi = c->hp[i];
        if (c->hb[i] < lo) lo = c->hb[i];
        if (c->hb[i] > hi) hi = c->hb[i];
    }
    lo -= lo / 20; hi += hi / 20; if (hi <= lo) hi = lo + 1;
    for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) dot(px, x, y, 8, 16, (y % 20 == 0 || x % 79 == 0) ? 70 : 34);
    series(px, c->hb, c->nh, lo, hi, 240, 220, 60);
    series(px, c->hp, c->nh, lo, hi, 60, 240, 110);
    turn = !turn;
    snprintf(path, sizeof(path), "%s/state/chart%d.raw", pkg, turn);
    snprintf(rc, sizeof(rc), "%s/state/chart%d.receipt.txt", pkg, turn);
    FILE *f = fopen(rc, "w"); if (f) { fprintf(f, "frame_w=%d\nframe_h=%d\n", CW, CH); fclose(f); }
    f = fopen(path, "wb"); if (f) { fwrite(px, 1, sizeof(px), f); fclose(f); }
    snprintf(out, out_sz, "%s", path);
}

static int clk_on, clk_speed = 50, clk_day; static long long clk_month;

/* Everything the window shows about money and companies is replayed from state/ledger.txt (dsr_core.h); nothing here is stored. */
static void publish(const char *pkg) {
    Dsr d; char body[PB * 4], path[PB];
    if (!dsr_load(pkg, &d)) return;
    clk_on = d.on; clk_speed = d.speed; clk_day = d.day; clk_month = d.month;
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
    off += (size_t)snprintf(body + off, sizeof(body) - off, "sz=%s\nzi=%s\ntc=%s\nsize_label=%s\n", d.mid ? "mid" : "", d.mid ? "m" : "", d.mid ? "" : "tall-cells", d.mid ? "Bigger" : "Smaller");
    char chart[PB];
    draw_chart(pkg, c, chart, sizeof(chart));
    off += (size_t)snprintf(body + off, sizeof(body) - off, "canvas_raw=%s\n", chart);
    for (int i = d.n_news; i < 6; i++) off += (size_t)snprintf(body + off, sizeof(body) - off, "news_%d_row= \n", i);
    for (int i = d.n; i < 10; i++) off += (size_t)snprintf(body + off, sizeof(body) - off, "mkt_%d_row= \n", i);
    off += (size_t)snprintf(body + off, sizeof(body) - off, "next_n=%d\nday=%d\nspeed=%d\nticker=%s\n", d.next_n, d.day + 1, d.speed, d.on ? "ON" : "OFF");
    off += (size_t)snprintf(body + off, sizeof(body) - off, "lot=%lld\nstep=%s\npick_name=%s\npick_tick=%s\npick_price=%s\npick_book=%s\npick_ratio=%lld\npick_held=%lld\n", d.lot, money(d.step), c->name, c->tick, money(c->price), money(c->book), c->book ? c->price * 100 / c->book : 0, c->held);
    off += (size_t)snprintf(body + off, sizeof(body) - off, "pick_paid=%s\npick_gain=%s\nlast=%s\nn_market=%d\n", money(c->paid), money(c->held ? dsr_proceeds(&d, c->held, c->price) - c->paid : 0), d.last, d.n);
    int list[16], nq = 0;      /* the quote box: the watch list, or while it is empty the picked company and the five after it */
    for (int i = 0; i < d.n && nq < 16; i++) if (d.co[i].watched) list[nq++] = i;
    if (!nq) for (nq = 0; nq < (d.n < 6 ? d.n : 6); nq++) list[nq] = (d.pick + nq) % d.n;
    off += (size_t)snprintf(body + off, sizeof(body) - off, "n_quotes=%d\n", nq);
    for (int i = 0; i < nq && off < sizeof(body) - 256; i++) {
        const DsrCo *m = &d.co[list[i]];
        off += (size_t)snprintf(body + off, sizeof(body) - off, "quo_%d_row=%s%s %s %s%s\n", i, list[i] == d.pick ? "> " : "", m->tick, money(m->price), m->price > m->last_price ? "up" : m->price < m->last_price ? "down" : "", dsr_cheap(&d, m) ? " cheap" : "");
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

static void append_row(const char *ledger, const char *row) {
    FILE *f = fopen(ledger, "a"); if (!f) return;
    fprintf(f, "%s\n", row); fclose(f);
}
static long long now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000; }

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "Usage: dsr_manager.+x <house_root>\n"); return 1; }
    char pkg[PB], ledger[PB];
    snprintf(pkg, sizeof(pkg), "%s/&.hq-apps/dsr", argv[1]);
    snprintf(ledger, sizeof(ledger), "%s/state/ledger.txt", pkg);
    struct stat st; long long seen = -1, last_day = now_ms();
    publish(pkg);
    if (clk_on) append_row(ledger, "CLOCK|off");      /* a window never opens with time already running */
    for (;;) {      /* the ledger only grows, so its size says whether there is anything new */
        long long size = stat(ledger, &st) == 0 ? (long long)st.st_size : 0;
        if (size != seen) { seen = size; publish(pkg); }
        if (!clk_on) last_day = now_ms();
        else if (now_ms() - last_day >= 4000 - (clk_speed - 1) * 39) {      /* speed 1: a day in 4 s; speed 100: about 7 a second */
            char row[64];
            if (clk_day >= 29) snprintf(row, sizeof(row), "TICK|%lld", clk_month + 1);
            else snprintf(row, sizeof(row), "DAY|%lld|%d", clk_month, clk_day + 1);
            append_row(ledger, row); last_day = now_ms();
        }
        struct timespec ts = {0, 100 * 1000 * 1000L};
        nanosleep(&ts, NULL);
    }
    return 0;
}
