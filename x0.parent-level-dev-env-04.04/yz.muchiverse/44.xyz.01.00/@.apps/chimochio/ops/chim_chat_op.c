/*
 * chim_chat_op -- Chimochio entity chat broker (spec:
 * entity_chat_reuse.md section 5, judged 2026-12-15).
 *
 * Reads the ledger (the authority, replayed in file order) and appends
 * "<speaker>: <text>\n" lines to the editor's chat.txt (surface A; the
 * rpg-edit-hq board already renders that file). This op NEVER writes
 * the ledger. Parsing/replay shape copied from chim_trade_feed_op.c
 * (trim/split_fields/parse_int/parse_pair/parse_leg/die2, atomic
 * tmp+rename); needs/crop derivation copied from chim_yield_op.c
 * (hunger/thirst ++ per own-seat TURN, EAT/DRINK reset,
 * sleep patch: fatigue ++ per own-seat TURN, SLEEP reset, crop ready
 * iff turn_counter >= plant_turn + grow_turns); append shape from
 * petslike_core.c say() via ":743" and chim_trade_op.c append_line;
 * voice self-play shape copied from petslike_core.c speak()
 * (:811-829 -- synth.busy try-lock drop-not-queue, double-fork
 * grandchild, nice pet_tts_local.py -> ffmpeg 22050 mono -> play.lock
 * -> paplay --volume=32000, djb hash cache, 2500 ms throttle).
 *
 * Usage:
 *   chim_chat_op <rules.pdl> <ledger.pdl> <chatfile> <preffile>
 *                <audiofile> <voicefile> <editorstatedir> tick|status
 *
 * Exit codes: 0 ok; 3 refusal (REFUSE | CURSOR when the pref cursor
 * points past end of ledger, i.e. the ledger shrank under us -- nothing
 * written); 2 usage / unreadable or malformed rules/ledger/pref-write.
 *
 * PREFERENCE FILE (deletable; decides nothing in the game, re-derives
 * from the ledger; written atomically tmp+rename by tick only):
 *   # chim_chat pref v2 (PREFERENCE, deletable; re-derives from ledger)
 *        sleep patch: v1->v2: BAND gains a 5th field <fband>;
 *        see BACKWARD COMPAT / DOWNGRADE below.
 *   CURSOR|<ledger byte offset processed so far>
 *   LASTSPOKEN|<ms, CLOCK_MONOTONIC, last voice launch>
 *   Q|<pri>|<offset>|<speaker>|<sheet>|<text>     (held queue, stored
 *        order; text is the last field and may contain '|')
 *   BAND|<unit>|<hband>|<tband>|<fband>
 *        hband/tband/fband: 0 none, 1 hungry/thirsty/tired crossed,
 *        2 starving/parched/exhausted crossed (rising edges)
 *   BACKWARD COMPAT (v1 pref under this v2 binary): a legacy 4-field
 *        BAND|<unit>|<hband>|<tband> line loads with fband=0 (the
 *        BAND branch requires nf>=4 and reads fields[4] only when
 *        present). Downgrade (v2 pref under an old v1 binary): its
 *        pref_load BAND branch (nf>=4) reads fields[1..3] and IGNORES
 *        the extra <fband> field entirely, so hband/tband survive,
 *        the fatigue band is invisible and lost; on its next tick
 *        its pref_save rewrites the pref as v1 BAND without fband,
 *        after which this binary starting again with fband=0 may
 *        re-say tired/exhausted lines. No crash either direction.
 *   CROP|<farm ledger offset>|<announced 0/1>  crop-ready said yet?
 * A missing/unreadable pref means cursor 0, empty queue, bands 0,
 * last-spoken 0. Malformed pref lines are ignored (it is a cache).
 *
 * WHAT SPEAKS (candidates generated only from rows at/after the pref
 * cursor; derived state -- units, sheets, seats, farms, hunger/
 * thirst sleep patch: fatigue counters, turn_counter -- is replayed from byte 0 each run,
 * chim_yield_op derivation):
 *   pri 100 capture    CAPTURE row        speaker=attacker
 *        template {target} is mine - taken!
 *   pri  90 captured   CAPTURE row        speaker=target
 *        template Down... {atker} got me.
 *   pri  80 trade_done TRADE row          speaker=from-seat SEAT name
 *        (SEAT row field 5), else give-leg unit, else from-seat token
 *        template Trade {id} done: {from} -> {to}.
 *        (ACCEPT rows alone stay silent: TRADE is the completion row;
 *        speaking on both would double-say one trade. Documented
 *        choice against the spec table's "ACCEPT / TRADE" evidence.)
 *   pri  70 starving   hunger crosses RULE starving_line (rising edge)
 *   pri  40 hungry     hunger crosses RULE hunger_line (rising edge)
 *   pri  70 parched / 40 thirsty: thirst mirrors hunger with the same
 *        two lines (spec: "thirst same lines TO-TEST")
 *   pri  70 exhausted / 40 tired: fatigue crosses RULE exhausted_line /
 *        tired_line (rising edge; sleep patch: same priority band
 *        as starving/parched 70 and hungry/thirsty 40 respectively)
 *   pri  60 crop_ready active FARM reaches plant_turn+grow_turns at a
 *        TURN (rising edge per FARM activation), speaker=planter
 *   pri  60 offer      OFFER row          speaker=unit:-leg unit,
 *        else from-seat SEAT name/token
 *        template I offer {id}: my {give}, for {want}.
 *   pri  50 harvest    HARVEST row        speaker=harvester
 *   pri  30 skill      SKILL row          speaker=caster, {skill}!
 * Priorities overridable by RULE | chat_pri | <kind> | <n> rows;
 * kinds: capture captured trade_done offer hungry starving thirsty
 * parched sleep patch: tired exhausted crop_ready harvest skill.
 * Defaults above (tired 40, exhausted 70: same band as hungry/starving).
 * MOVE/PASS/TURN(candidates only via needs/crop edges)/EAT/DRINK/
 * sleep patch: SLEEP/
 * ACCEPT/SEAT/SPAWN/INCOME never speak directly (EAT/DRINK sleep patch:
 * and SLEEP reset the matching band and counter). Needs/crop edges are checks on the
 * yield derivation as-is: dead units are NOT suppressed (the yield
 * derivation increments them too; documented v1 choice).
 *
 * TEMPLATES: RULE | say | <kind> | <template>; kinds as above.
 * Substitutions available to every template (unset = empty string,
 * unknown {..} left verbatim):
 *   {who} speaker        {what} main noun (skill/item/target...)
 *   {n}   generic number {target} {atker} {id} {from} {to}
 *   {give} {want} (raw leg specs)  {crop} {item} {qty} {x} {y}
 * Defaults (used when no say row for the kind):
 *   capture    {target} is mine - taken!
 *   captured   Down... {atker} got me.
 *   trade_done Trade {id} done: {from} -> {to}.
 *   offer      I offer {id}: my {give}, for {want}.
 *   hungry     I could eat.        starving I am starving.
 *   thirsty    I could drink.      parched  I am parched.
 *   sleep patch: tired      I am tired.     exhausted I need sleep.
 *   crop_ready My {crop} is ready at {x},{y}.
 *   harvest    Harvested {item}x{qty}.
 *   skill      {what}!
 * A speaker longer than 30 chars (the pane parses the first ": "
 * within 30 chars, rpg_edit_hq.c:194), empty, or containing ':' '|' or
 * newline REFUSES that line: the candidate is dropped (counted in
 * DROPPED), never written. Text has newlines flattened to spaces.
 *
 * PACING (RULE rows, TO-TEST until played; defaults in brackets):
 *   RULE | chat_max_per_turn | <n>   [1]  lines emitted per TURN row
 *   RULE | chat_queue_cap    | <n>   [8]  held queue cap; full =>
 *        drop lowest pri (newest on ties), or the new line if it is
 *        itself lowest; counted in DROPPED
 *   RULE | chat_voice_min_ms | <n>   [2500]
 *   RULE | hunger_line       | <n>   [3]
 *   RULE | starving_line     | <n>   [5]
 *   sleep patch: RULE | tired_line | <n> [4]; RULE | exhausted_line | <n> [7]
 * Emission is interleaved with replay: candidates queue in ledger
 * order; after each processed TURN row (needs/crop candidates from
 * that TURN included) up to chat_max_per_turn lines leave the queue,
 * highest pri first, ties by earliest ledger offset. So a catch-up
 * tick emits at most max_per_turn per TURN advance processed, and
 * lines queued after the last TURN of the tick wait for the next
 * TURN. Prints SAID|<speaker>|<text> per emitted line, then
 * HELD|<queued> if any remain and DROPPED|<n> if any were dropped.
 *
 * VOICE (only for emitted lines; text is written regardless):
 *   Speaker->sheet: the speaker unit's SPAWN sheet; a seat speaker
 *   uses its give-leg unit's sheet, else People1. VOICE rows keyed by
 *   sheet come from <voicefile> (VOICE | <sheet> | <edge voice> |
 *   <rate> | <pitch> | <lang>); no row => en-US-AnaNeural +0% +0Hz
 *   (the voice_of default). Cache name in <audiofile>:
 *   say_chim-<sheet>_<djb(text)08x>.wav, with link-reuse across
 *   sheets when voice+rate+pitch match (speak() reuse_line shape).
 *   Gates, all must pass or the line stays text-only: >=
 *   chat_voice_min_ms since LASTSPOKEN in the pref FILE (per-process
 *   statics cannot throttle across verbs); <editorstatedir>/
 *   flag_voice.txt present and =="0" blocks; <editorstatedir>/board/
 *   state/ui.txt with no_session=1 blocks (the page_is_up check).
 *   Synthesis: synth.busy try-flock in <audiofile>, decided BEFORE
 *   the fork -- taken means drop voice, keep text, never queue audio.
 *   Double-fork grandchild (reparented): nice -n 15 <tts script>
 *   --voice <v> --rate=<r> --pitch=<p> --text <text> --write-media
 *   <mp3tmp>, then ffmpeg -ar 22050 -ac 1 to the wav, rm mp3, release
 *   synth.busy, then play.lock try-flock + play.pid +
 *   nice -n 10 paplay --volume=32000 <wav>. One sound at a time.
 *   TTS script path: $CHIM_TTS_SCRIPT if set, else derived from
 *   <voicefile>: <dir of voicefile>/../pet-trainer/ops/pet_tts_local.py
 *   (live layout: @.apps/chimochio/voices.pdl -> ../pet-trainer/...).
 *   If the direct exec fails with 127 the grandchild retries via
 *   python3 <script> (robustness for a non-executable override).
 *   NOT copied from speak(): the /proc viewer-window scan (named
 *   gap vs speak() -- chim has no board of its own to scan; the
 *   flag_voice + no_session gates above are the copy).
 *   All voice failures are silent: the tick still exits 0 and the
 *   text line stands. GENERATED wavs are a PROJECTION (deletable);
 *   locks/pid are transient.
 *
 * status: prints CURSOR| LASTSPOKEN| QUEUE|n, the pref queue as Q|
 * rows, and BAND|<unit>|hunger=<freshly derived>|thirst=<derived>|
 * hband=<pref>|tband=<pref>|fband=<pref> per SPAWNed unit
 * (sleep patch: fband appended last so prefix parsers still parse).
 * Writes nothing.
 *
 * Ledger rows read (pipe-separated, trimmed; malformed => exit 2):
 *   SEAT | <P<n>> | <quadrant> | <kind> | <name>
 *   SPAWN | <unit> | <seat> | <sheet> | <charIndex> | <x> | <y>
 *   TURN | <n> | <seat>            (counter = count of TURN rows)
 *   MOVE | <unit> | <x0>,<y0> | <x1>,<y1> | ...
 *   CAPTURE | <atker> | takes | <target> | <x>,<y>
 *   OFFER | <id> | from <seat> | gives | <give> | wants | <want>
 *   ACCEPT | <id> | <seat>        (silent, see above)
 *   TRADE | <id> | <from> | <to> | gave <give> got <want> | fee | <n>
 *   SKILL | <unit> | <skill> | target | <x>,<y> | mp_after | <n> |
 *           cd_until | <turn>
 *   FARM | <unit> | <x>,<y> | <crop> | plant_turn | <n>
 *   HARVEST | <unit> | <x>,<y> | <item> | <qty>
 *   EAT | <unit> | <item>          DRINK | <unit>
 *   sleep patch: SLEEP | <unit> | ... (chim_life_op spec: fields[0]=="SLEEP",
 *        unit fields[1]; nf<2 malformed => exit 2; resets fatigue counter,
 *        and fband post-cursor only, mirror of EAT/DRINK)
 * All other row kinds are ignored unvalidated. Crop grow times come
 * from RULE | crop | <name> | grow_turns=<n> | yield_item=<item> |
 * yield_qty=<n> rows (chim_yield_op shape, malformed => exit 2); a
 * crop with no such row never becomes ready here (documented).
 *
 * chatback patch (vision 2026-12-16 sections 9-10; MEMORY + CHATBACK):
 *   Ledger rows read in addition (pipe-separated, trimmed):
 *     MEM | <unit> | <kind> | <subject> | <value> | <turn>
 *         counted only here (the chim_memory_op validates it); the last
 *         captured_by subject is kept for the reply template.
 *     CHAT | <unit> | from=<user|agent> | <text...>
 *     CHAT | <unit> | to=<user> | <text...>
 *         nf < 4 or an unknown direction token => exit 2. <text> is the
 *         REMAINDER of the line after the fourth bar: it MAY contain
 *         '|' and is stored verbatim (fields[3..] re-joined with '|').
 *         A to= row marks that unit's latest unanswered from= row answered.
 *   New verb (same 9 arguments plus the unit; read-only, writes nothing):
 *     reply <unit>
 *         NOUNIT when the unit has no SPAWN row: REFUSE | NOUNIT, exit 3.
 *         No unanswered from= row: NOCHATBACK | <unit>, exit 0.
 *         Else a deterministic template reply (no LLM) from derived
 *         needs + memory, printed as CHATBACK | <unit> | <text> and
 *         spoken through say_voice() for the unit's sheet exactly like an
 *         emitted chat line (same gates, no new ones):
 *           1 hungry/thirsty/tired (any need at its line):
 *                                   "I could eat, do you have food?"
 *           2 sad (latest from= text contains sad/lost/miss/sorry,
 *             case-insensitive):    "That sounds hard. I am sorry."
 *           3 captured_by memory:   "<subject> took me once..."
 *           4 otherwise:            "Hi! I am <unit>."
 *         The caller appends the to= row. reply never saves the pref.
 * chatback patch end
 */
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE 1
#define _DARWIN_C_SOURCE 1
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <limits.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/file.h>
#include <time.h>

#define LINE_CAP 8192
#define NAME_CAP 64
#define SPEC_CAP 256
#define TEXT_CAP 1024
#define PATHBUF 4096
#define MAX_FIELDS 24

/* candidate kinds */
/* sleep patch */
enum { K_CAPTURE, K_CAPTURED, K_TRADE, K_OFFER, K_HUNGRY, K_STARVING,
       K_THIRSTY, K_PARCHED, K_TIRED, K_EXHAUSTED, K_CROP, K_HARVEST, K_SKILL, K_COUNT };
static const char *const KIND_NAMES[K_COUNT] = {
    "capture", "captured", "trade_done", "offer", "hungry", "starving",
    "thirsty", "parched", "tired", "exhausted", "crop_ready", "harvest", "skill"
};
static const int KIND_DEF_PRI[K_COUNT] = {
    100, 90, 80, 60, 40, 70, 40, 70, 40, 70, 60, 50, 30
};
static const char *const KIND_DEF_TMPL[K_COUNT] = {
    "{target} is mine - taken!",
    "Down... {atker} got me.",
    "Trade {id} done: {from} -> {to}.",
    "I offer {id}: my {give}, for {want}.",
    "I could eat.",
    "I am starving.",
    "I could drink.",
    "I am parched.",
    /* sleep patch */ "I am tired.",
    /* sleep patch */ "I need sleep.",
    "My {crop} is ready at {x},{y}.",
    "Harvested {item}x{qty}.",
    "{what}!"
};

typedef struct {
    char kind[32];
    char id[NAME_CAP];
    int qty;
    char raw[SPEC_CAP];
} Leg;

typedef struct { char name[NAME_CAP]; char seat[NAME_CAP]; char sheet[NAME_CAP];
                 int x, y, has_spawn, dead, hunger, thirst;
                 /* sleep patch */ int fatigue; } Unit;
typedef struct { char token[NAME_CAP]; char display[NAME_CAP]; } Seat;
typedef struct { char name[NAME_CAP]; int grow_turns; } Crop;
typedef struct { int x, y; char crop[NAME_CAP]; char planter[NAME_CAP];
                 int plant_turn, active, announced; long long offset; } Farm;
typedef struct { int pri; long long offset; char speaker[NAME_CAP];
                 char sheet[NAME_CAP]; char text[TEXT_CAP]; } QEnt;
/* sleep patch */ typedef struct { char name[NAME_CAP]; int hband, tband, fband; } Band;
typedef struct { long long offset; int announced; } CropFlag;
/* chatback patch: replayed CHAT rows and MEM summary */
typedef struct { char unit[NAME_CAP]; int is_from; int answered;
                 char text[TEXT_CAP]; } ChatRow;
static ChatRow *g_chatrows; static size_t g_nchatrows, g_chatrowcap;
static long g_mem_count;
static char g_mem_captured_by[NAME_CAP];

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_chat_op: %s: %s\n", path, msg);
    exit(2);
}
static void *xrealloc(void *p, size_t n, const char *what)
{
    void *q = realloc(p, n);
    if (!q) die2(what, "out of memory");
    return q;
}
static char *xstrdup(const char *s, const char *what)
{
    char *p = strdup(s);
    if (!p) die2(what, "out of memory");
    return p;
}
static char *trim(char *s)
{
    while (*s && isspace((unsigned char)*s)) s++;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
    return s;
}
static int split_fields(char *line, char *fields[], int maxf)
{
    int n = 0; char *p = line;
    for (;;) {
        char *bar = strchr(p, '|');
        if (bar) *bar = '\0';
        if (n < maxf) fields[n] = trim(p);
        n++;
        if (!bar) break;
        p = bar + 1;
    }
    return n;
}
static int parse_int(const char *s, int *out)
{
    if (!s || !*s) return 0;
    char *end = NULL; long v = strtol(s, &end, 10);
    if (end == s || *end != '\0' || v < INT_MIN || v > INT_MAX) return 0;
    *out = (int)v; return 1;
}
static int parse_pair(const char *s, int *x, int *y)
{
    const char *comma = strchr(s, ',');
    if (!comma) return 0;
    char left[32]; size_t llen = (size_t)(comma - s);
    if (llen == 0 || llen >= sizeof left) return 0;
    memcpy(left, s, llen); left[llen] = '\0';
    return parse_int(trim(left), x) && parse_int(trim((char *)comma + 1), y);
}
static int parse_leg(const char *s, Leg *out)
{
    memset(out, 0, sizeof *out);
    if (!s || !*s || strlen(s) >= SPEC_CAP) return 0;
    for (const char *p = s; *p; p++)
        if (isspace((unsigned char)*p)) return 0;
    const char *c1 = strchr(s, ':');
    if (!c1 || c1 == s) return 0;
    const char *c2 = strchr(c1 + 1, ':');
    if (!c2 || c2 == c1 + 1 || strchr(c2 + 1, ':') != NULL) return 0;
    size_t klen = (size_t)(c1 - s), ilen = (size_t)(c2 - (c1 + 1));
    if (klen >= sizeof out->kind || ilen == 0 || ilen >= sizeof out->id) return 0;
    memcpy(out->kind, s, klen); out->kind[klen] = '\0';
    memcpy(out->id, c1 + 1, ilen); out->id[ilen] = '\0';
    if (strcmp(out->kind, "unit") != 0 && strcmp(out->kind, "item") != 0 &&
        strcmp(out->kind, "pts") != 0) return 0;
    int qty;
    if (!parse_int(c2 + 1, &qty) || qty <= 0) return 0;
    if (strcmp(out->kind, "unit") == 0 && qty != 1) return 0;
    out->qty = qty;
    snprintf(out->raw, sizeof out->raw, "%s", s);
    return 1;
}
static long long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}
static int file_exists(const char *path) { return access(path, F_OK) == 0; }

/* dynamic string buffer (pref build, templates) */
typedef struct { char *buf; size_t len, cap; } StrBuf;
static void sb_putn(StrBuf *b, const char *s, size_t n)
{
    if (b->len + n + 1 > b->cap) {
        size_t nc = b->cap ? b->cap : 4096;
        while (nc < b->len + n + 1) nc *= 2;
        b->buf = xrealloc(b->buf, nc, "pref");
        b->cap = nc;
    }
    memcpy(b->buf + b->len, s, n); b->len += n; b->buf[b->len] = '\0';
}
static void sb_puts(StrBuf *b, const char *s) { sb_putn(b, s, strlen(s)); }

/* --- rules --- */
static int g_max_per_turn = 1, g_queue_cap = 8;
static long long g_voice_min_ms = 2500;
static int g_hunger_line = 3, g_starving_line = 5;
/* sleep patch */ static int g_tired_line = 4, g_exhausted_line = 7;
static int g_pri[K_COUNT];
static char *g_say[K_COUNT];
static Crop *g_crops; static size_t g_ncrops, g_cropcap;

static int kind_index(const char *name)
{
    for (int i = 0; i < K_COUNT; i++)
        if (strcmp(name, KIND_NAMES[i]) == 0) return i;
    return -1;
}
static void bad_rule(const char *path, long lineno, const char *what)
{
    fprintf(stderr, "chim_chat_op: %s:%ld: bad %s RULE row\n", path, lineno, what);
    exit(2);
}
static int parse_kv_int(const char *s, const char *key, int *out)
{
    size_t k = strlen(key);
    if (strncmp(s, key, k) != 0) return 0;
    return parse_int(s + k, out);
}
static void load_rules(const char *path)
{
    for (int i = 0; i < K_COUNT; i++) {
        g_pri[i] = KIND_DEF_PRI[i];
        g_say[i] = NULL;
    }
    FILE *f = fopen(path, "r");
    if (!f) die2(path, "cannot open rules");
    char line[LINE_CAP]; long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#') continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 2 || strcmp(fields[0], "RULE") != 0) continue;
        if (strcmp(fields[1], "chat_max_per_turn") == 0) {
            if (nf != 3 || !parse_int(fields[2], &g_max_per_turn) || g_max_per_turn < 0)
                bad_rule(path, lineno, "chat_max_per_turn");
        } else if (strcmp(fields[1], "chat_queue_cap") == 0) {
            if (nf != 3 || !parse_int(fields[2], &g_queue_cap) || g_queue_cap < 0)
                bad_rule(path, lineno, "chat_queue_cap");
        } else if (strcmp(fields[1], "chat_voice_min_ms") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v) || v < 0)
                bad_rule(path, lineno, "chat_voice_min_ms");
            g_voice_min_ms = v;
        } else if (strcmp(fields[1], "hunger_line") == 0) {
            if (nf != 3 || !parse_int(fields[2], &g_hunger_line))
                bad_rule(path, lineno, "hunger_line");
        } else if (strcmp(fields[1], "starving_line") == 0) {
            if (nf != 3 || !parse_int(fields[2], &g_starving_line))
                bad_rule(path, lineno, "starving_line");
        /* sleep patch */
        } else if (strcmp(fields[1], "tired_line") == 0) {
            if (nf != 3 || !parse_int(fields[2], &g_tired_line))
                bad_rule(path, lineno, "tired_line");
        /* sleep patch */
        } else if (strcmp(fields[1], "exhausted_line") == 0) {
            if (nf != 3 || !parse_int(fields[2], &g_exhausted_line))
                bad_rule(path, lineno, "exhausted_line");
        } else if (strcmp(fields[1], "chat_pri") == 0) {
            int ki = (nf >= 3) ? kind_index(fields[2]) : -1;
            int v;
            if (nf != 4 || ki < 0 || !parse_int(fields[3], &v))
                bad_rule(path, lineno, "chat_pri");
            g_pri[ki] = v;
        } else if (strcmp(fields[1], "say") == 0) {
            int ki = (nf >= 3) ? kind_index(fields[2]) : -1;
            if (nf < 4 || ki < 0) bad_rule(path, lineno, "say");
            StrBuf b; memset(&b, 0, sizeof b);
            for (int i = 3; i < nf && i < MAX_FIELDS; i++) {
                if (i > 3) sb_puts(&b, "|");
                sb_puts(&b, fields[i]);
            }
            free(g_say[ki]);
            g_say[ki] = b.buf ? b.buf : xstrdup("", path);
        } else if (strcmp(fields[1], "crop") == 0) {
            Crop cr; memset(&cr, 0, sizeof cr);
            if (nf != 6 || !parse_kv_int(fields[3], "grow_turns=", &cr.grow_turns) ||
                strncmp(fields[4], "yield_item=", 11) != 0 ||
                strncmp(fields[5], "yield_qty=", 10) != 0 || cr.grow_turns < 0)
                bad_rule(path, lineno, "crop");
            snprintf(cr.name, sizeof cr.name, "%s", fields[2]);
            if (g_ncrops == g_cropcap) {
                g_cropcap = g_cropcap ? g_cropcap * 2 : 8;
                g_crops = xrealloc(g_crops, g_cropcap * sizeof *g_crops, path);
            }
            g_crops[g_ncrops++] = cr;
        }
        /* other RULE kinds ignored */
    }
    fclose(f);
}
static const Crop *crop_find(const char *name)
{
    for (size_t i = 0; i < g_ncrops; i++)
        if (strcmp(g_crops[i].name, name) == 0) return &g_crops[i];
    return NULL;
}

/* --- derived state --- */
static Unit *g_units; static size_t g_nunits, g_unitcap;
static Seat *g_seats; static size_t g_nseats, g_seatcap;
static Farm *g_farms; static size_t g_nfarms, g_farmcap;
static Band *g_bands; static size_t g_nbands, g_bandcap;
static CropFlag *g_flags; static size_t g_nflags, g_flagcap;
static int g_turn_counter;

static int unit_find(const char *name)
{
    for (size_t i = 0; i < g_nunits; i++)
        if (strcmp(g_units[i].name, name) == 0) return (int)i;
    return -1;
}
static int unit_add(const char *name)
{
    int idx = unit_find(name);
    if (idx >= 0) return idx;
    if (g_nunits == g_unitcap) {
        g_unitcap = g_unitcap ? g_unitcap * 2 : 16;
        g_units = xrealloc(g_units, g_unitcap * sizeof *g_units, "ledger");
    }
    memset(&g_units[g_nunits], 0, sizeof g_units[g_nunits]);
    snprintf(g_units[g_nunits].name, NAME_CAP, "%s", name);
    return (int)(g_nunits++);
}
static int seat_add(const char *token)
{
    for (size_t i = 0; i < g_nseats; i++)
        if (strcmp(g_seats[i].token, token) == 0) return (int)i;
    if (g_nseats == g_seatcap) {
        g_seatcap = g_seatcap ? g_seatcap * 2 : 8;
        g_seats = xrealloc(g_seats, g_seatcap * sizeof *g_seats, "ledger");
    }
    memset(&g_seats[g_nseats], 0, sizeof g_seats[g_nseats]);
    snprintf(g_seats[g_nseats].token, NAME_CAP, "%s", token);
    return (int)(g_nseats++);
}
static const char *seat_display(const char *token)
{
    for (size_t i = 0; i < g_nseats; i++)
        if (strcmp(g_seats[i].token, token) == 0 && g_seats[i].display[0])
            return g_seats[i].display;
    return token;
}
static const char *unit_sheet(const char *name)
{
    int i = unit_find(name);
    if (i >= 0 && g_units[i].has_spawn && g_units[i].sheet[0])
        return g_units[i].sheet;
    return "People1";
}
static Band *band_get(const char *name)
{
    for (size_t i = 0; i < g_nbands; i++)
        if (strcmp(g_bands[i].name, name) == 0) return &g_bands[i];
    if (g_nbands == g_bandcap) {
        g_bandcap = g_bandcap ? g_bandcap * 2 : 16;
        g_bands = xrealloc(g_bands, g_bandcap * sizeof *g_bands, "pref");
    }
    memset(&g_bands[g_nbands], 0, sizeof g_bands[g_nbands]);
    snprintf(g_bands[g_nbands].name, NAME_CAP, "%s", name);
    return &g_bands[g_nbands++];
}
static int flag_lookup(long long offset)
{
    for (size_t i = 0; i < g_nflags; i++)
        if (g_flags[i].offset == offset) return g_flags[i].announced;
    return 0;
}
static void flag_set(long long offset, int announced)
{
    for (size_t i = 0; i < g_nflags; i++)
        if (g_flags[i].offset == offset) { g_flags[i].announced = announced; return; }
    if (g_nflags == g_flagcap) {
        g_flagcap = g_flagcap ? g_flagcap * 2 : 16;
        g_flags = xrealloc(g_flags, g_flagcap * sizeof *g_flags, "pref");
    }
    g_flags[g_nflags].offset = offset;
    g_flags[g_nflags].announced = announced;
    g_nflags++;
}

/* --- pref / queue --- */
static long long g_cursor = 0, g_last_spoken = 0;
static QEnt *g_queue; static size_t g_nqueue, g_queuecap;
static long g_dropped = 0;

static void queue_remove(size_t idx)
{
    if (idx + 1 < g_nqueue)
        memmove(&g_queue[idx], &g_queue[idx + 1],
                (g_nqueue - idx - 1) * sizeof *g_queue);
    g_nqueue--;
}
static void queue_push(const QEnt *e)
{
    if (g_nqueue == g_queuecap) {
        g_queuecap = g_queuecap ? g_queuecap * 2 : 16;
        g_queue = xrealloc(g_queue, g_queuecap * sizeof *g_queue, "pref");
    }
    g_queue[g_nqueue++] = *e;
}
static void pref_load(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[LINE_CAP];
    while (fgets(line, sizeof line, f)) {
        char *t = trim(line);
        if (*t == '\0' || *t == '#') continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1) continue;
        if (strcmp(fields[0], "CURSOR") == 0 && nf >= 2) {
            long long v = strtoll(fields[1], NULL, 10);
            if (v > 0) g_cursor = v;
        } else if (strcmp(fields[0], "LASTSPOKEN") == 0 && nf >= 2) {
            g_last_spoken = strtoll(fields[1], NULL, 10);
        } else if (strcmp(fields[0], "Q") == 0 && nf >= 6) {
            QEnt e; memset(&e, 0, sizeof e);
            e.pri = (int)strtol(fields[1], NULL, 10);
            e.offset = strtoll(fields[2], NULL, 10);
            snprintf(e.speaker, sizeof e.speaker, "%s", fields[3]);
            snprintf(e.sheet, sizeof e.sheet, "%s", fields[4]);
            StrBuf b; memset(&b, 0, sizeof b);
            for (int i = 5; i < nf && i < MAX_FIELDS; i++) {
                if (i > 5) sb_puts(&b, "|");
                sb_puts(&b, fields[i]);
            }
            snprintf(e.text, sizeof e.text, "%s", b.buf ? b.buf : "");
            free(b.buf);
            queue_push(&e);
        } else if (strcmp(fields[0], "BAND") == 0 && nf >= 4) {
            Band *bd = band_get(fields[1]);
            bd->hband = (int)strtol(fields[2], NULL, 10);
            bd->tband = (int)strtol(fields[3], NULL, 10);
            /* sleep patch */ bd->fband = (nf >= 5) ? (int)strtol(fields[4], NULL, 10) : 0; /* v1 4-field BAND loads fband=0 */
        } else if (strcmp(fields[0], "CROP") == 0 && nf >= 3) {
            flag_set(strtoll(fields[1], NULL, 10),
                     (int)strtol(fields[2], NULL, 10));
        }
        /* unknown/malformed pref lines ignored: it is a cache */
    }
    fclose(f);
}
static void write_atomic_buf(const char *path, const char *content)
{
    char tmp[PATHBUF];
    snprintf(tmp, sizeof tmp, "%s.tmp.%ld", path, (long)getpid());
    FILE *w = fopen(tmp, "w");
    if (!w) die2(tmp, strerror(errno));
    size_t len = strlen(content);
    if (fwrite(content, 1, len, w) != len || fclose(w) != 0) {
        int e = errno; unlink(tmp); die2(tmp, strerror(e));
    }
    if (rename(tmp, path) != 0) {
        int e = errno; unlink(tmp); die2(path, strerror(e));
    }
}
static void pref_save(const char *path, long long cursor)
{
    StrBuf b; memset(&b, 0, sizeof b);
    char tmp[LINE_CAP];
    /* sleep patch */ sb_puts(&b, "# chim_chat pref v2 (PREFERENCE, deletable; re-derives from ledger)\n");
    snprintf(tmp, sizeof tmp, "CURSOR|%lld\n", cursor); sb_puts(&b, tmp);
    snprintf(tmp, sizeof tmp, "LASTSPOKEN|%lld\n", g_last_spoken); sb_puts(&b, tmp);
    for (size_t i = 0; i < g_nqueue; i++) {
        snprintf(tmp, sizeof tmp, "Q|%d|%lld|%s|%s|%s\n", g_queue[i].pri,
                 g_queue[i].offset, g_queue[i].speaker, g_queue[i].sheet,
                 g_queue[i].text);
        sb_puts(&b, tmp);
    }
    for (size_t i = 0; i < g_nbands; i++) {
        /* sleep patch */ snprintf(tmp, sizeof tmp, "BAND|%s|%d|%d|%d\n", g_bands[i].name,
                 g_bands[i].hband, g_bands[i].tband, g_bands[i].fband);
        sb_puts(&b, tmp);
    }
    for (size_t i = 0; i < g_nflags; i++) {
        snprintf(tmp, sizeof tmp, "CROP|%lld|%d\n", g_flags[i].offset,
                 g_flags[i].announced);
        sb_puts(&b, tmp);
    }
    write_atomic_buf(path, b.buf ? b.buf : "");
    free(b.buf);
}

/* --- templates --- */
typedef struct {
    char who[NAME_CAP], what[SPEC_CAP], target[NAME_CAP], atker[NAME_CAP];
    char id[NAME_CAP], from[NAME_CAP], to[NAME_CAP], give[SPEC_CAP];
    char want[SPEC_CAP], crop[NAME_CAP], item[NAME_CAP];
    int x, y, n, qty;
} Ctx;
static const char *ctx_field(const Ctx *c, const char *name, size_t nlen, char *numbuf)
{
    if (nlen == 3 && strncmp(name, "who", 3) == 0) return c->who;
    if (nlen == 4 && strncmp(name, "what", 4) == 0) return c->what;
    if (nlen == 6 && strncmp(name, "target", 6) == 0) return c->target;
    if (nlen == 5 && strncmp(name, "atker", 5) == 0) return c->atker;
    if (nlen == 2 && strncmp(name, "id", 2) == 0) return c->id;
    if (nlen == 4 && strncmp(name, "from", 4) == 0) return c->from;
    if (nlen == 2 && strncmp(name, "to", 2) == 0) return c->to;
    if (nlen == 4 && strncmp(name, "give", 4) == 0) return c->give;
    if (nlen == 4 && strncmp(name, "want", 4) == 0) return c->want;
    if (nlen == 4 && strncmp(name, "crop", 4) == 0) return c->crop;
    if (nlen == 4 && strncmp(name, "item", 4) == 0) return c->item;
    if (nlen == 1 && strncmp(name, "x", 1) == 0) { snprintf(numbuf, 32, "%d", c->x); return numbuf; }
    if (nlen == 1 && strncmp(name, "y", 1) == 0) { snprintf(numbuf, 32, "%d", c->y); return numbuf; }
    if (nlen == 1 && strncmp(name, "n", 1) == 0) { snprintf(numbuf, 32, "%d", c->n); return numbuf; }
    if (nlen == 3 && strncmp(name, "qty", 3) == 0) { snprintf(numbuf, 32, "%d", c->qty); return numbuf; }
    return NULL;
}
static int ctx_known(const char *name, size_t nlen)
{
    static const char *const names[] = {"who","what","target","atker","id",
        "from","to","give","want","crop","item","x","y","n","qty", NULL};
    for (int i = 0; names[i]; i++)
        if (strlen(names[i]) == nlen && strncmp(name, names[i], nlen) == 0) return 1;
    return 0;
}
static void subst(const char *tmpl, const Ctx *c, char *out, size_t cap)
{
    size_t used = 0;
    const char *p = tmpl;
    while (*p && used + 1 < cap) {
        if (*p == '{') {
            const char *close = strchr(p, '}');
            if (close && close > p + 1 && ctx_known(p + 1, (size_t)(close - (p + 1)))) {
                char numbuf[32];
                const char *v = ctx_field(c, p + 1, (size_t)(close - (p + 1)), numbuf);
                if (v) {
                    size_t vl = strlen(v);
                    if (used + vl >= cap) vl = cap - used - 1;
                    memcpy(out + used, v, vl); used += vl;
                }
                p = close + 1;
                continue;
            }
        }
        out[used++] = *p++;
    }
    out[used] = '\0';
}
static int speaker_ok(const char *who)
{
    size_t n = strlen(who);
    if (n == 0 || n > 30) return 0;
    for (size_t i = 0; i < n; i++)
        if (who[i] == ':' || who[i] == '|' || who[i] == '\n' || who[i] == '\r')
            return 0;
    return 1;
}
static void enqueue(int kind, const Ctx *c, const char *speaker,
                    const char *sheet, long long offset)
{
    if (!speaker_ok(speaker)) { g_dropped++; return; }
    const char *tmpl = g_say[kind] ? g_say[kind] : KIND_DEF_TMPL[kind];
    char text[TEXT_CAP];
    subst(tmpl, c, text, sizeof text);
    for (char *p = text; *p; p++)
        if (*p == '\n' || *p == '\r') *p = ' ';
    char *tr = trim(text);
    if (!*tr) { g_dropped++; return; }
    QEnt e; memset(&e, 0, sizeof e);
    e.pri = g_pri[kind];
    e.offset = offset;
    snprintf(e.speaker, sizeof e.speaker, "%s", speaker);
    snprintf(e.sheet, sizeof e.sheet, "%s", sheet && sheet[0] ? sheet : "People1");
    snprintf(e.text, sizeof e.text, "%s", tr);
    if ((int)g_nqueue >= g_queue_cap) {
        g_dropped++;
        if (g_queue_cap <= 0 || g_nqueue == 0) return;
        size_t worst = 0;
        for (size_t i = 1; i < g_nqueue; i++)
            if (g_queue[i].pri < g_queue[worst].pri ||
                (g_queue[i].pri == g_queue[worst].pri &&
                 g_queue[i].offset > g_queue[worst].offset))
                worst = i;
        if (e.pri <= g_queue[worst].pri) return; /* new line is lowest */
        queue_remove(worst);                     /* drop lowest held */
    }
    queue_push(&e);
}

/* --- voice (speak() self-play copy; see header) --- */
static const char *g_audio_dir, *g_voicefile, *g_editorstatedir;

static void resolve_voice(const char *sheet, char *voice, size_t vc,
                          char *rate, size_t rc, char *pitch, size_t pc)
{
    snprintf(voice, vc, "en-US-AnaNeural");
    snprintf(rate, rc, "+0%%");
    snprintf(pitch, pc, "+0Hz");
    FILE *f = fopen(g_voicefile, "r");
    if (!f) return;
    char line[LINE_CAP];
    while (fgets(line, sizeof line, f)) {
        char *t = trim(line);
        if (*t == '\0' || *t == '#') continue;
        char *fields[8];
        int nf = split_fields(t, fields, 8);
        if (nf >= 5 && strcmp(fields[0], "VOICE") == 0 &&
            strcmp(fields[1], sheet) == 0) {
            snprintf(voice, vc, "%s", fields[2]);
            snprintf(rate, rc, "%s", fields[3]);
            snprintf(pitch, pc, "%s", fields[4]);
        }
    }
    fclose(f);
}
static int voice_gates_ok(void)
{
    char p[PATHBUF];
    snprintf(p, sizeof p, "%s/flag_voice.txt", g_editorstatedir);
    FILE *f = fopen(p, "r");
    if (f) {
        char buf[64];
        size_t n = fread(buf, 1, sizeof buf - 1, f);
        buf[n] = '\0'; fclose(f);
        char *t = trim(buf);
        if (strcmp(t, "0") == 0) return 0;
    }
    snprintf(p, sizeof p, "%s/board/state/ui.txt", g_editorstatedir);
    f = fopen(p, "r");
    if (f) {
        char line[256];
        while (fgets(line, sizeof line, f))
            if (strncmp(line, "no_session=", 11) == 0) {
                int up = line[11] != '1';
                fclose(f);
                return up;
            }
        fclose(f);
    }
    return 1;
}
static int run_wait(char *const av[])
{
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        int fd = open("/dev/null", O_RDWR);
        if (fd >= 0) { dup2(fd, 0); dup2(fd, 1); dup2(fd, 2); }
        signal(SIGPIPE, SIG_DFL);
        execvp(av[0], av);
        _exit(127);
    }
    long long deadline = now_ms() + 60000;
    int st = 0;
    for (;;) {
        pid_t r = waitpid(pid, &st, WNOHANG);
        if (r == pid) break;
        if (r < 0 && errno == EINTR) continue;
        if (r < 0) return -1;
        if (now_ms() > deadline) {
            kill(pid, SIGKILL);
            while (waitpid(pid, &st, 0) < 0 && errno == EINTR) { }
            return -1;
        }
        struct timespec ts = {0, 50 * 1000 * 1000};
        nanosleep(&ts, NULL);
    }
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static unsigned long djb(const char *s)
{
    unsigned long h = 5381;
    for (const char *c = s; *c; c++) h = h * 33 + (unsigned char)*c;
    return h & 0xffffffffUL;
}
static void say_voice(const char *sheet, const char *text, int force)
{
    if (!voice_gates_ok()) return;
    long long now = now_ms();
    if (!force && now - g_last_spoken < g_voice_min_ms) return;
    g_last_spoken = now;
    char voice[64], rate[32], pitch[32];
    resolve_voice(sheet, voice, sizeof voice, rate, sizeof rate, pitch, sizeof pitch);
    mkdir(g_audio_dir, 0755);
    unsigned long h = djb(text);
    char wav[PATHBUF], mp3[PATHBUF], playwav[PATHBUF];
    snprintf(wav, sizeof wav, "%s/say_chim-%s_%08lx.wav", g_audio_dir, sheet, h);
    snprintf(mp3, sizeof mp3, "%s/say_chim-%s_%08lx.mp3", g_audio_dir, sheet, h);
    snprintf(playwav, sizeof playwav, "%s", wav);
    if (!file_exists(wav)) {
        /* reuse_line shape: same text hash + voice/rate/pitch under another sheet */
        char suf[32];
        snprintf(suf, sizeof suf, "_%08lx.wav", h);
        DIR *d = opendir(g_audio_dir);
        if (d) {
            struct dirent *de;
            while ((de = readdir(d)) != NULL) {
                size_t n = strlen(de->d_name), sn = strlen(suf);
                if (n < 11 + sn || strncmp(de->d_name, "say_chim-", 9) != 0 ||
                    strcmp(de->d_name + n - sn, suf) != 0) continue;
                char osheet[NAME_CAP];
                size_t snlen = n - 9 - sn;
                if (snlen == 0 || snlen >= sizeof osheet) continue;
                memcpy(osheet, de->d_name + 9, snlen); osheet[snlen] = '\0';
                char v[64], r[32], pt[32];
                resolve_voice(osheet, v, sizeof v, r, sizeof r, pt, sizeof pt);
                if (strcmp(v, voice) || strcmp(r, rate) || strcmp(pt, pitch)) continue;
                char other[PATHBUF];
                snprintf(other, sizeof other, "%s/%s", g_audio_dir, de->d_name);
                if (link(other, wav) == 0) snprintf(playwav, sizeof playwav, "%s", wav);
                else snprintf(playwav, sizeof playwav, "%s", other);
                break;
            }
            closedir(d);
        }
    }
    int sfd = -1;
    if (!file_exists(playwav)) {
        char sp[PATHBUF];
        snprintf(sp, sizeof sp, "%s/synth.busy", g_audio_dir);
        sfd = open(sp, O_CREAT | O_RDWR, 0644);
        if (sfd < 0 || flock(sfd, LOCK_EX | LOCK_NB) != 0) {
            if (sfd >= 0) close(sfd);
            return; /* drop voice, keep text: never queue audio */
        }
    }
    char script[PATHBUF];
    const char *env = getenv("CHIM_TTS_SCRIPT");
    if (env && env[0]) {
        snprintf(script, sizeof script, "%s", env);
    } else {
        const char *slash = strrchr(g_voicefile, '/');
        size_t dlen = !slash ? 1 : (slash == g_voicefile ? 1
                                                   : (size_t)(slash - g_voicefile));
        const char *suf = "/../pet-trainer/ops/pet_tts_local.py";
        size_t slen = strlen(suf);
        if (dlen + slen + 1 > sizeof script) dlen = sizeof script - slen - 1;
        if (!slash) script[0] = '.';
        else if (slash == g_voicefile) script[0] = '/';
        else memcpy(script, g_voicefile, dlen);
        /* root dir already ends in '/': skip the suffix's leading '/' */
        size_t off = (slash && slash == g_voicefile) ? 1 : 0;
        memcpy(script + dlen, suf + ((slash && slash == g_voicefile) ? 1 : 0),
               slen - off);
        script[dlen + slen - off] = '\0';
    }
    pid_t pid = fork();
    if (pid < 0) { if (sfd >= 0) close(sfd); return; }
    if (pid > 0) { /* intermediate child: reap it, grandchild is reparented */
        int st; while (waitpid(pid, &st, 0) < 0 && errno == EINTR) { }
        if (sfd >= 0) close(sfd);
        return;
    }
    if (fork() != 0) _exit(0);
    setsid();
    {
        int fd = open("/dev/null", O_RDWR);
        if (fd >= 0) { dup2(fd, 0); dup2(fd, 1); dup2(fd, 2); }
    }
    if (!file_exists(playwav)) {
        char rateA[48], pitchA[48];
        snprintf(rateA, sizeof rateA, "--rate=%s", rate);
        snprintf(pitchA, sizeof pitchA, "--pitch=%s", pitch);
        char *av[] = {"nice", "-n", "15", script, "--voice", voice, rateA,
                      pitchA, "--text", (char *)text, "--write-media", mp3, NULL};
        int rc = run_wait(av);
        if (rc == 127) {
            char *av2[] = {"nice", "-n", "15", "python3", script, "--voice", voice,
                           rateA, pitchA, "--text", (char *)text,
                           "--write-media", mp3, NULL};
            rc = run_wait(av2);
        }
        if (rc != 0 || !file_exists(mp3)) _exit(0);
        char *cv[] = {"nice", "-n", "15", "ffmpeg", "-loglevel", "quiet", "-y",
                      "-i", mp3, "-ar", "22050", "-ac", "1", wav, NULL};
        run_wait(cv);
        remove(mp3);
        snprintf(playwav, sizeof playwav, "%s", wav);
    }
    if (sfd >= 0) close(sfd); /* synthesis over */
    if (!file_exists(playwav)) _exit(0);
    {
        char lp[PATHBUF], pp[PATHBUF];
        snprintf(lp, sizeof lp, "%s/play.lock", g_audio_dir);
        snprintf(pp, sizeof pp, "%s/play.pid", g_audio_dir);
        FILE *pf = fopen(pp, "w");
        if (pf) { fprintf(pf, "%d\n", (int)getpid()); fclose(pf); }
        int fd = open(lp, O_CREAT | O_RDWR, 0644);
        if (fd < 0 || flock(fd, LOCK_EX | LOCK_NB) != 0) { remove(pp); _exit(0); }
        /* player fallback (2026-12-16): paplay is absent on machines with
         * only PulseAudio + ffmpeg (debil has the ffmpeg pulse output and
         * no paplay), so a failed paplay exec (127) retries through
         * ffmpeg's pulse device. Both run niced; failures stay silent. */
        char *pv[] = {"nice", "-n", "10", "paplay", "--volume=32000", playwav, NULL};
        if (run_wait(pv) == 127) {
            char *fv[] = {"nice", "-n", "10", "ffmpeg", "-nostdin",
                          "-loglevel", "error", "-i", playwav,
                          "-f", "pulse", "default", NULL};
            run_wait(fv);
        }
        remove(pp);
        close(fd);
    }
    _exit(0);
}

/* --- emission --- */
static const char *g_chatfile;
static void append_chat_line(const char *speaker, const char *text)
{
    FILE *f = fopen(g_chatfile, "a");
    if (!f) die2(g_chatfile, strerror(errno));
    if (fprintf(f, "%s: %s\n", speaker, text) < 0 || fclose(f) != 0)
        die2(g_chatfile, strerror(errno));
}
static void emit_best(void)
{
    if (g_nqueue == 0) return;
    size_t best = 0;
    for (size_t i = 1; i < g_nqueue; i++)
        if (g_queue[i].pri > g_queue[best].pri ||
            (g_queue[i].pri == g_queue[best].pri &&
             g_queue[i].offset < g_queue[best].offset))
            best = i;
    QEnt e = g_queue[best];
    queue_remove(best);
    append_chat_line(e.speaker, e.text);
    printf("SAID|%s|%s\n", e.speaker, e.text);
    fflush(stdout);
    say_voice(e.sheet, e.text, 0);
}

/* --- replay --- */
static void bad_row(const char *path, long lineno, const char *what)
{
    fprintf(stderr, "chim_chat_op: %s:%ld: bad %s row\n", path, lineno, what);
    exit(2);
}
static Farm *farm_at(int x, int y)
{
    for (size_t i = 0; i < g_nfarms; i++)
        if (g_farms[i].x == x && g_farms[i].y == y) return &g_farms[i];
    return NULL;
}
static void needs_edges(Unit *u, long long offset)
{
    Band *bd = band_get(u->name);
    if (u->hunger >= g_starving_line && bd->hband < 2) {
        bd->hband = 2;
        Ctx c; memset(&c, 0, sizeof c);
        snprintf(c.who, sizeof c.who, "%s", u->name);
        snprintf(c.what, sizeof c.what, "%s", "hunger");
        c.n = u->hunger;
        enqueue(K_STARVING, &c, u->name, u->sheet, offset);
    } else if (u->hunger >= g_hunger_line && bd->hband < 1) {
        bd->hband = 1;
        Ctx c; memset(&c, 0, sizeof c);
        snprintf(c.who, sizeof c.who, "%s", u->name);
        snprintf(c.what, sizeof c.what, "%s", "hunger");
        c.n = u->hunger;
        enqueue(K_HUNGRY, &c, u->name, u->sheet, offset);
    }
    if (u->thirst >= g_starving_line && bd->tband < 2) {
        bd->tband = 2;
        Ctx c; memset(&c, 0, sizeof c);
        snprintf(c.who, sizeof c.who, "%s", u->name);
        snprintf(c.what, sizeof c.what, "%s", "thirst");
        c.n = u->thirst;
        enqueue(K_PARCHED, &c, u->name, u->sheet, offset);
    } else if (u->thirst >= g_hunger_line && bd->tband < 1) {
        bd->tband = 1;
        Ctx c; memset(&c, 0, sizeof c);
        snprintf(c.who, sizeof c.who, "%s", u->name);
        snprintf(c.what, sizeof c.what, "%s", "thirst");
        c.n = u->thirst;
        enqueue(K_THIRSTY, &c, u->name, u->sheet, offset);
    }
    /* sleep patch */
    if (u->fatigue >= g_exhausted_line && bd->fband < 2) {
        bd->fband = 2;
        Ctx c; memset(&c, 0, sizeof c);
        snprintf(c.who, sizeof c.who, "%s", u->name);
        snprintf(c.what, sizeof c.what, "%s", "fatigue");
        c.n = u->fatigue;
        enqueue(K_EXHAUSTED, &c, u->name, u->sheet, offset);
    } else if (u->fatigue >= g_tired_line && bd->fband < 1) {
        bd->fband = 1;
        Ctx c; memset(&c, 0, sizeof c);
        snprintf(c.who, sizeof c.who, "%s", u->name);
        snprintf(c.what, sizeof c.what, "%s", "fatigue");
        c.n = u->fatigue;
        enqueue(K_TIRED, &c, u->name, u->sheet, offset);
    }
}
static void crop_edges(long long offset)
{
    for (size_t i = 0; i < g_nfarms; i++) {
        Farm *fm = &g_farms[i];
        if (!fm->active || fm->announced) continue;
        const Crop *cr = crop_find(fm->crop);
        if (!cr) continue;
        if (g_turn_counter < fm->plant_turn + cr->grow_turns) continue;
        fm->announced = 1;
        flag_set(fm->offset, 1);
        Ctx c; memset(&c, 0, sizeof c);
        snprintf(c.who, sizeof c.who, "%s", fm->planter);
        snprintf(c.what, sizeof c.what, "%s", fm->crop);
        snprintf(c.crop, sizeof c.crop, "%s", fm->crop);
        c.x = fm->x; c.y = fm->y;
        enqueue(K_CROP, &c, fm->planter, unit_sheet(fm->planter), offset);
    }
}

/* chatback patch: record a CHAT row; a to= row answers that unit's
 * latest unanswered from= row. */
static void chat_row_add(const char *unit, int is_from, const char *text)
{
    if (g_nchatrows == g_chatrowcap) {
        g_chatrowcap = g_chatrowcap ? g_chatrowcap * 2 : 16;
        g_chatrows = xrealloc(g_chatrows, g_chatrowcap * sizeof *g_chatrows,
                              "ledger");
    }
    ChatRow *r = &g_chatrows[g_nchatrows++];
    memset(r, 0, sizeof *r);
    snprintf(r->unit, sizeof r->unit, "%s", unit);
    r->is_from = is_from;
    snprintf(r->text, sizeof r->text, "%s", text);
    if (!is_from) {
        for (size_t i = g_nchatrows - 1; i-- > 0; ) {
            if (g_chatrows[i].is_from && !g_chatrows[i].answered &&
                strcmp(g_chatrows[i].unit, unit) == 0) {
                g_chatrows[i].answered = 1;
                break;
            }
        }
    }
}
static int unit_spawned(const char *name)
{
    int i = unit_find(name);
    return i >= 0 && g_units[i].has_spawn;
}

static long long replay(const char *ledger_path, int generate)
{
    FILE *f = fopen(ledger_path, "r");
    if (!f) die2(ledger_path, "cannot open ledger");
    char line[LINE_CAP];
    long lineno = 0;
    long long offset = 0;
    while (1) {
        offset = (long long)ftell(f);
        if (!fgets(line, sizeof line, f)) break;
        lineno++;
        int gen = generate && offset >= g_cursor;
        char *t = trim(line);
        if (*t == '\0' || *t == '#') continue;
        /* chatback patch: CHAT's text is the REMAINDER of the line, so it
         * is parsed before split_fields (text may contain '|'). */
        if (strncmp(t, "CHAT", 4) == 0 && (t[4] == '\0' || t[4] == '|' ||
                                          isspace((unsigned char)t[4]))) {
            char *p1 = strchr(t, '|');
            char *p2 = p1 ? strchr(p1 + 1, '|') : NULL;
            char *p3 = p2 ? strchr(p2 + 1, '|') : NULL;
            if (!p1 || !p2 || !p3) bad_row(ledger_path, lineno, "CHAT");
            *p2 = *p3 = '\0';
            char *unit = trim(p1 + 1);
            char *dir = trim(p2 + 1);
            int is_from;
            if (strncmp(dir, "from=", 5) == 0) {
                const char *who = dir + 5;
                if (strcmp(who, "user") != 0 && strcmp(who, "agent") != 0)
                    bad_row(ledger_path, lineno, "CHAT");
                is_from = 1;
            } else if (strncmp(dir, "to=", 3) == 0) {
                if (strcmp(dir + 3, "user") != 0)
                    bad_row(ledger_path, lineno, "CHAT");
                is_from = 0;
            } else {
                bad_row(ledger_path, lineno, "CHAT");
            }
            if (!*unit) bad_row(ledger_path, lineno, "CHAT");
            chat_row_add(unit, is_from, trim(p3 + 1));
            continue;
        }
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1) continue;
        if (strcmp(fields[0], "SEAT") == 0) {
            if (nf < 2) bad_row(ledger_path, lineno, "SEAT");
            int idx = seat_add(fields[1]);
            if (nf >= 5) snprintf(g_seats[idx].display, NAME_CAP, "%s", fields[4]);
        } else if (strcmp(fields[0], "SPAWN") == 0) {
            int sx, sy;
            if (nf < 7 || !parse_int(fields[5], &sx) || !parse_int(fields[6], &sy))
                bad_row(ledger_path, lineno, "SPAWN");
            int idx = unit_add(fields[1]);
            Unit *u = &g_units[idx];
            snprintf(u->seat, sizeof u->seat, "%s", fields[2]);
            snprintf(u->sheet, sizeof u->sheet, "%s", fields[3]);
            u->has_spawn = 1; u->hunger = 0; u->thirst = 0;
            /* sleep patch */ u->fatigue = 0;
            if (sx != 0 || sy != 0) { u->x = sx; u->y = sy; }
            seat_add(fields[2]);
            (void)band_get(fields[1]);
        } else if (strcmp(fields[0], "MOVE") == 0) {
            int x1, y1;
            if (nf < 4 || !parse_pair(fields[3], &x1, &y1))
                bad_row(ledger_path, lineno, "MOVE");
            int idx = unit_add(fields[1]);
            g_units[idx].x = x1; g_units[idx].y = y1;
        } else if (strcmp(fields[0], "CAPTURE") == 0) {
            int cx, cy;
            if (nf < 5 || !parse_pair(fields[4], &cx, &cy))
                bad_row(ledger_path, lineno, "CAPTURE");
            int ti = unit_add(fields[3]);
            g_units[ti].dead = 1;
            if (gen) {
                Ctx c; memset(&c, 0, sizeof c);
                snprintf(c.who, sizeof c.who, "%s", fields[1]);
                snprintf(c.atker, sizeof c.atker, "%s", fields[1]);
                snprintf(c.target, sizeof c.target, "%s", fields[3]);
                snprintf(c.what, sizeof c.what, "%s", fields[3]);
                c.x = cx; c.y = cy;
                enqueue(K_CAPTURE, &c, fields[1], unit_sheet(fields[1]), offset);
                Ctx c2; memset(&c2, 0, sizeof c2);
                snprintf(c2.who, sizeof c2.who, "%s", fields[3]);
                snprintf(c2.atker, sizeof c2.atker, "%s", fields[1]);
                snprintf(c2.target, sizeof c2.target, "%s", fields[3]);
                snprintf(c2.what, sizeof c2.what, "%s", fields[1]);
                c2.x = cx; c2.y = cy;
                enqueue(K_CAPTURED, &c2, fields[3], unit_sheet(fields[3]), offset);
            }
        } else if (strcmp(fields[0], "REVIVE") == 0) {
            /* REVIVE | <target> | by | <unit>: un-dead the target (CAPTURE
             * after REVIVE makes it dead again, file order). */
            if (nf != 4 || strcmp(fields[2], "by") != 0 ||
                !*fields[1] || !*fields[3])
                bad_row(ledger_path, lineno, "REVIVE");
            int ti = unit_add(fields[1]);
            g_units[ti].dead = 0;
        } else if (strcmp(fields[0], "TURN") == 0) {
            int turn_no;
            if (nf < 3 || !parse_int(fields[1], &turn_no))
                bad_row(ledger_path, lineno, "TURN");
            (void)turn_no;
            g_turn_counter++;
            for (size_t i = 0; i < g_nunits; i++) {
                Unit *u = &g_units[i];
                if (u->has_spawn && strcmp(u->seat, fields[2]) == 0) {
                    u->hunger++; u->thirst++;
                    /* sleep patch */ u->fatigue++;
                }
            }
            if (gen) {
                for (size_t i = 0; i < g_nunits; i++) {
                    Unit *u = &g_units[i];
                    if (u->has_spawn && strcmp(u->seat, fields[2]) == 0)
                        needs_edges(u, offset);
                }
                crop_edges(offset);
                for (int k = 0; k < g_max_per_turn; k++) emit_best();
            }
        } else if (strcmp(fields[0], "OFFER") == 0) {
            Leg give, want;
            if (nf < 7 || strncmp(fields[2], "from ", 5) != 0 ||
                strcmp(fields[3], "gives") != 0 || strcmp(fields[5], "wants") != 0 ||
                !parse_leg(fields[4], &give) || !parse_leg(fields[6], &want))
                bad_row(ledger_path, lineno, "OFFER");
            if (gen) {
                const char *fromseat = fields[2] + 5;
                Ctx c; memset(&c, 0, sizeof c);
                snprintf(c.id, sizeof c.id, "%s", fields[1]);
                snprintf(c.from, sizeof c.from, "%s", fromseat);
                snprintf(c.give, sizeof c.give, "%s", give.raw);
                snprintf(c.want, sizeof c.want, "%s", want.raw);
                snprintf(c.what, sizeof c.what, "%s", fields[1]);
                if (strcmp(give.kind, "unit") == 0) {
                    snprintf(c.who, sizeof c.who, "%s", give.id);
                    enqueue(K_OFFER, &c, give.id, unit_sheet(give.id), offset);
                } else {
                    const char *sp = seat_display(fromseat);
                    snprintf(c.who, sizeof c.who, "%s", sp);
                    enqueue(K_OFFER, &c, sp, "People1", offset);
                }
            }
        } else if (strcmp(fields[0], "TRADE") == 0) {
            int fee_int;
            if (nf < 7 || strcmp(fields[5], "fee") != 0 ||
                !parse_int(fields[6], &fee_int) || fee_int < 0)
                bad_row(ledger_path, lineno, "TRADE");
            char legs_copy[LINE_CAP];
            snprintf(legs_copy, sizeof legs_copy, "%s", fields[4]);
            char *toks[4]; int ntok = 0; char *save = NULL;
            char *tok = strtok_r(legs_copy, " \t", &save);
            while (tok && ntok < 4) { toks[ntok++] = tok; tok = strtok_r(NULL, " \t", &save); }
            Leg give, want;
            if (ntok != 4 || strcmp(toks[0], "gave") != 0 ||
                strcmp(toks[2], "got") != 0 ||
                !parse_leg(toks[1], &give) || !parse_leg(toks[3], &want))
                bad_row(ledger_path, lineno, "TRADE");
            if (gen) {
                Ctx c; memset(&c, 0, sizeof c);
                snprintf(c.id, sizeof c.id, "%s", fields[1]);
                snprintf(c.from, sizeof c.from, "%s", fields[2]);
                snprintf(c.to, sizeof c.to, "%s", fields[3]);
                snprintf(c.give, sizeof c.give, "%s", give.raw);
                snprintf(c.want, sizeof c.want, "%s", want.raw);
                snprintf(c.what, sizeof c.what, "%s", fields[1]);
                c.n = fee_int;
                const char *disp = seat_display(fields[2]);
                if (strcmp(disp, fields[2]) != 0) {
                    snprintf(c.who, sizeof c.who, "%s", disp);
                    enqueue(K_TRADE, &c, disp,
                            strcmp(give.kind, "unit") == 0 ? unit_sheet(give.id) : "People1",
                            offset);
                } else if (strcmp(give.kind, "unit") == 0) {
                    snprintf(c.who, sizeof c.who, "%s", give.id);
                    enqueue(K_TRADE, &c, give.id, unit_sheet(give.id), offset);
                } else {
                    snprintf(c.who, sizeof c.who, "%s", fields[2]);
                    enqueue(K_TRADE, &c, fields[2], "People1", offset);
                }
            }
        } else if (strcmp(fields[0], "SKILL") == 0) {
            int sx, sy, mp_after, cd_until;
            if (nf < 9 || strcmp(fields[3], "target") != 0 ||
                !parse_pair(fields[4], &sx, &sy) ||
                strcmp(fields[5], "mp_after") != 0 ||
                !parse_int(fields[6], &mp_after) ||
                strcmp(fields[7], "cd_until") != 0 ||
                !parse_int(fields[8], &cd_until))
                bad_row(ledger_path, lineno, "SKILL");
            (void)cd_until;
            if (gen) {
                Ctx c; memset(&c, 0, sizeof c);
                snprintf(c.who, sizeof c.who, "%s", fields[1]);
                snprintf(c.what, sizeof c.what, "%s", fields[2]);
                c.x = sx; c.y = sy; c.n = mp_after;
                enqueue(K_SKILL, &c, fields[1], unit_sheet(fields[1]), offset);
            }
        } else if (strcmp(fields[0], "FARM") == 0) {
            int fx, fy, plant_turn;
            if (nf < 6 || !parse_pair(fields[2], &fx, &fy) ||
                strcmp(fields[4], "plant_turn") != 0 ||
                !parse_int(fields[5], &plant_turn))
                bad_row(ledger_path, lineno, "FARM");
            Farm *fm = farm_at(fx, fy);
            if (!fm) {
                if (g_nfarms == g_farmcap) {
                    g_farmcap = g_farmcap ? g_farmcap * 2 : 8;
                    g_farms = xrealloc(g_farms, g_farmcap * sizeof *g_farms, ledger_path);
                }
                fm = &g_farms[g_nfarms++];
                memset(fm, 0, sizeof *fm);
            }
            fm->x = fx; fm->y = fy;
            snprintf(fm->crop, sizeof fm->crop, "%s", fields[3]);
            snprintf(fm->planter, sizeof fm->planter, "%s", fields[1]);
            fm->plant_turn = plant_turn;
            fm->active = 1;
            fm->offset = offset;
            fm->announced = flag_lookup(offset);
            flag_set(offset, fm->announced);
        } else if (strcmp(fields[0], "HARVEST") == 0) {
            int fx, fy, qty;
            if (nf < 5 || !parse_pair(fields[2], &fx, &fy) ||
                !parse_int(fields[4], &qty))
                bad_row(ledger_path, lineno, "HARVEST");
            Farm *fm = farm_at(fx, fy);
            if (fm) fm->active = 0;
            if (gen) {
                Ctx c; memset(&c, 0, sizeof c);
                snprintf(c.who, sizeof c.who, "%s", fields[1]);
                snprintf(c.item, sizeof c.item, "%s", fields[3]);
                snprintf(c.what, sizeof c.what, "%s", fields[3]);
                c.x = fx; c.y = fy; c.qty = qty; c.n = qty;
                enqueue(K_HARVEST, &c, fields[1], unit_sheet(fields[1]), offset);
            }
        } else if (strcmp(fields[0], "EAT") == 0) {
            if (nf < 3) bad_row(ledger_path, lineno, "EAT");
            int idx = unit_add(fields[1]);
            if (g_units[idx].has_spawn) {
                g_units[idx].hunger = 0;
                /* band reset is chat state, not derivation: only the
                 * post-cursor replay may move it (a pre-cursor EAT
                 * replayed on a later tick must not wipe the pref
                 * band snapshot taken at the cursor) */
                if (gen) band_get(fields[1])->hband = 0;
            }
        } else if (strcmp(fields[0], "DRINK") == 0) {
            if (nf < 2) bad_row(ledger_path, lineno, "DRINK");
            int idx = unit_add(fields[1]);
            if (g_units[idx].has_spawn) {
                g_units[idx].thirst = 0;
                if (gen) band_get(fields[1])->tband = 0;
            }
        /* sleep patch */
        } else if (strcmp(fields[0], "SLEEP") == 0) {
            if (nf < 2) bad_row(ledger_path, lineno, "SLEEP");
            int idx = unit_add(fields[1]);
            if (g_units[idx].has_spawn) {
                g_units[idx].fatigue = 0;
                /* band reset is chat state, not derivation: only the
                 * post-cursor replay may move it (a pre-cursor SLEEP
                 * replayed on a later tick must not wipe the pref
                 * band snapshot taken at the cursor; mirror EAT/DRINK) */
                if (gen) band_get(fields[1])->fband = 0;
            }
        /* chatback patch: MEM rows are counted only (chim_memory_op is
         * the validator); the last captured_by subject feeds the reply. */
        } else if (strcmp(fields[0], "MEM") == 0) {
            g_mem_count++;
            if (nf >= 5 && strcmp(fields[2], "captured_by") == 0 &&
                fields[3][0])
                snprintf(g_mem_captured_by, sizeof g_mem_captured_by, "%s",
                         fields[3]);
        }
        /* ACCEPT/PASS/INCOME/TILE/TEND/PETCARE etc: no chat state */
    }
    long long end = (long long)ftell(f);
    fclose(f);
    return end;
}

static void usage(void)
{
    fprintf(stderr,
            "usage: chim_chat_op <rules.pdl> <ledger.pdl> <chatfile> <preffile>\n"
            "                    <audiofile> <voicefile> <editorstatedir> tick|status\n"
            "                    ... reply <unit>\n");
}

/* chatback patch: case-insensitive substring. */
static int str_has_ci(const char *hay, const char *needle)
{
    size_t n = strlen(needle);
    for (const char *p = hay; *p; p++)
        if (strncasecmp(p, needle, n) == 0) return 1;
    return 0;
}

/*
 * chatback patch: reply <unit> -- derive the last unanswered from= CHAT
 * row and build a deterministic template reply (needs > sad > memory >
 * greeting; see the header). Prints CHATBACK | <unit> | <text>, speaks it
 * through say_voice() exactly like an emitted line, and appends nothing
 * (the caller appends the to= row). Never writes the pref.
 */
static int verb_reply(const char *ledger_path, const char *unit)
{
    replay(ledger_path, 0);
    if (!unit_spawned(unit)) { printf("REFUSE | NOUNIT\n"); return 3; }
    const ChatRow *last = NULL;
    for (size_t i = 0; i < g_nchatrows; i++)
        if (g_chatrows[i].is_from && !g_chatrows[i].answered &&
            strcmp(g_chatrows[i].unit, unit) == 0)
            last = &g_chatrows[i];
    if (!last) {
        printf("NOCHATBACK | %s\n", unit);
        return 0;
    }
    Unit *u = &g_units[unit_find(unit)];
    char reply[TEXT_CAP];
    if (u->hunger >= g_hunger_line || u->thirst >= g_hunger_line ||
        u->fatigue >= g_tired_line)
        snprintf(reply, sizeof reply, "I could eat, do you have food?");
    else if (str_has_ci(last->text, "sad") || str_has_ci(last->text, "lost") ||
             str_has_ci(last->text, "miss") || str_has_ci(last->text, "sorry"))
        snprintf(reply, sizeof reply, "That sounds hard. I am sorry.");
    else if (g_mem_captured_by[0])
        snprintf(reply, sizeof reply, "%s took me once...", g_mem_captured_by);
    else
        snprintf(reply, sizeof reply, "Hi! I am %s.", unit);
    printf("CHATBACK | %s | %s\n", unit, reply);
    fflush(stdout);
    say_voice(unit_sheet(unit), reply, 1); /* a direct reply always speaks */
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 9 && !(argc == 10 && strcmp(argv[8], "reply") == 0)) {
        usage();
        return 2;
    }
    const char *rules = argv[1], *ledger = argv[2];
    g_chatfile = argv[3];
    const char *pref = argv[4];
    g_audio_dir = argv[5];
    g_voicefile = argv[6];
    g_editorstatedir = argv[7];
    const char *verb = argv[8];
    if (strcmp(verb, "tick") != 0 && strcmp(verb, "status") != 0 &&
        strcmp(verb, "reply") != 0) {
        fprintf(stderr, "chim_chat_op: unknown verb '%s'\n", verb);
        usage();
        return 2;
    }
    load_rules(rules);
    pref_load(pref);
    if (strcmp(verb, "reply") == 0)
        return verb_reply(ledger, argv[9]);

    struct stat st;
    if (stat(ledger, &st) != 0) die2(ledger, "cannot stat ledger");
    if (g_cursor > (long long)st.st_size) {
        printf("REFUSE | CURSOR\n");
        return 3;
    }
    if (strcmp(verb, "status") == 0) {
        replay(ledger, 0);
        printf("CURSOR|%lld\n", g_cursor);
        printf("LASTSPOKEN|%lld\n", g_last_spoken);
        printf("QUEUE|%zu\n", g_nqueue);
        for (size_t i = 0; i < g_nqueue; i++)
            printf("Q|%d|%lld|%s|%s|%s\n", g_queue[i].pri, g_queue[i].offset,
                   g_queue[i].speaker, g_queue[i].sheet, g_queue[i].text);
        for (size_t i = 0; i < g_nunits; i++) {
            if (!g_units[i].has_spawn) continue;
            Band *bd = band_get(g_units[i].name);
            /* sleep patch */ printf("BAND|%s|hunger=%d|thirst=%d|hband=%d|tband=%d|fband=%d\n",
                   g_units[i].name, g_units[i].hunger, g_units[i].thirst,
                   bd->hband, bd->tband, bd->fband);
        }
        return 0;
    }
    long long new_cursor = replay(ledger, 1);
    if (g_nqueue > 0) printf("HELD|%zu\n", g_nqueue);
    if (g_dropped > 0) printf("DROPPED|%ld\n", g_dropped);
    pref_save(pref, new_cursor);
    return 0;
}
