/* tear_chain_op - the C side of the tearit WEB chain (same rules, same bytes as &.hq-apps/tearit-web/docs/chain.js; graded against it by harness case tear_offline).
 * Block line (the pal-chain format): BLOCK|index|prev_hash|nonce|hash|timestamp|miner|tx_list ; hash = SHA-256("index|prev|nonce|tx_list"), N leading hex zeros.
 * Rows in tx_list: TX|from|to|amount|ts|id (balance checked)  MSG|from|channel|text|ts  FAUCET|wallet|amount|ts (<= faucetMax, faucetGap seconds apart per wallet).
 * Reward halves; supply capped. Fork rule: both copies verified, most work wins, a tie keeps the first.
 * SIGNED ROWS (2026-11-30, design 16.game/TEAR-IT-WEB-WALLETS-KEYS-AND-ONE-SHARED-CHAIN-DESIGN-2026-11-30.md, same bytes as chain.js): a chain whose block 0 starts with SIGNING|1|<world salt> accepts only
 *   SIGNED|<pubkey 64 hex>|<nonce>|<sig 128 hex>|<inner row>   (Ed25519 over "chain:<block 0 hash>" 0x00 "<VERB>|<chain id>|<rest of the inner row>|<nonce>", verified with OpenSSL EVP)
 *   KEY|name|pubkey|ts (inner row: binds a name to the signing key, first claim wins); the signer must hold the row's actor (owner field, or the from wallet of TX/MSG/FAUCET; a pet wallet is held by its owner's key).
 *   Chains without the SIGNING row are LEGACY and behave exactly as before. merge refuses an unsigned or other-world chain against a signed one. Option: `--initial N` (block reward, the web page uses 50).
 *
 * Usage (every command prints ONE result line on stdout, exit 0 ok / 1 refused / 2 usage; add `--zeros N` anywhere, default 2):
 *   tear_chain_op verify   <file>                      OK height=H tip=<hash> work=W   |   BAD at=I why=<text>
 *   tear_chain_op balance  <file> <wallet>             <millicones>                     (exit 1 if the chain does not verify)
 *   tear_chain_op mine     <file> <miner> <ts> [row..] mines ONE block with the rows, verifies the result, appends it   -> MINED index=I tries=N
 *   tear_chain_op apply    <file> <miner> <ts> <rowsfile>  steward rule: each row tried alone, accepted rows in one block -> APPLIED accepted=A rejected=R mined=0|1
 *   tear_chain_op merge    <a> <b> <out>               fork rule, writes the winner to <out>            -> MERGE winner=a|b reason=<text>
 *   tear_chain_op messages <file> <channel|*>          one `from<TAB>text` line per message (verified chains only)
 *   tear_chain_op tail     <file> <n>                  the last n blocks as `#index hash10 miner rows`
  * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/tear_chain_op.+x tear_chain_op.c -lcrypto -lm   (a failed link DELETES the old binary: check that the file exists after building) */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <ctype.h>
#include <openssl/sha.h>
#include <openssl/evp.h>
#ifdef _WIN32   /* WINDOWS (MinGW-w64, 2026-12-08): no strndup, and mkdir takes ONE argument. Linux and macOS build exactly as before. */
#include <direct.h>
#define mkdir(d, m) _mkdir(d)
static char *tc_strndup(const char *s, size_t n) { size_t l = 0; while (l < n && s[l]) l++; char *r = malloc(l + 1); if (r) { memcpy(r, s, l); r[l] = 0; } return r; }
#define strndup tc_strndup
#endif

#define MAXW 512
#define NAMEL 64
typedef struct { int zeros; long initial, halving, supply, fmax, fgap, offer_ttl; } Cfg;
static Cfg C = { 2, 10500, 1000, 21000000, 1000, 3600, 200 };
typedef struct { long index; char prev[72], hash[72], nonce[40], miner[NAMEL]; long ts; char *txl; } Blk;
typedef struct { char name[NAMEL]; long bal, last; int has_last; } W;
typedef struct { W w[MAXW]; int n; } Bal;
typedef struct { char name[NAMEL], owner[NAMEL], seed[48], payee[NAMEL]; int spec, sx, sy, x, y, stats[6], age, life, fat, frozen, retired, gym, barn, wins, cups, best, items[3], buffT, buffF, pvpW, pvpL, arenaW, arenaL, cap, reserve, nosale, inauc, welo, wW, wL, nwd, ww[40]; char wd[40][13]; long price; } Pet;
typedef struct { Pet p[64]; int n; } Pets;
typedef struct { int ok; long height; double work; char tip[72]; char why[160]; long at; Bal bal; Pets pets; void *ar; char **mf, **mc, **mt; long *mts; int nm; int on; char cid[72]; } Ver;

static void sha_hex(const char *s, char out[65]) { unsigned char d[32]; SHA256((const unsigned char *)s, strlen(s), d); for (int i = 0; i < 32; i++) sprintf(out + 2 * i, "%02x", d[i]); out[64] = 0; }
static const char ZERO[] = "0000000000000000000000000000000000000000000000000000000000000000";
static W *wal(Bal *b, const char *n) { for (int i = 0; i < b->n; i++) if (!strcmp(b->w[i].name, n)) return &b->w[i]; if (b->n >= MAXW) return NULL; W *w = &b->w[b->n++]; memset(w, 0, sizeof *w); snprintf(w->name, NAMEL, "%s", n); return w; }
static long reward(long i) { long e = i / C.halving; if (e > 40) return 0; return (long)floor((double)C.initial / pow(2, (double)e)); }
static int meets(const char *h, int z) { for (int i = 0; i < z; i++) if (h[i] != '0') return 0; return 1; }
/* ---- THE RANCH (port of the ranch rules in tearit-web docs/chain.js: same data, same order of checks, same reasons; parity is graded by harness case tear_offline) ---- */
static const char *SPEC[10] __attribute__((unused)) = { "Fire", "Water", "Earth", "Wind", "Light", "Dark", "Lightning", "Ice", "Cosmic", "Celestial" };
static const char *STN[6] __attribute__((unused)) = { "LIF", "POW", "INT", "SKI", "SPD", "DEF" };
typedef struct { const char *n; long cost, fat; int stat; long k; } Food;
static const Food FOODS[4] = { { "bread", 5, 5, -1, 0 }, { "meat", 20, 15, 1, 1 }, { "fruit", 12, 10, 2, 1 }, { "tonic", 50, 30, 0, 2 } };
typedef struct { const char *n; int stat; long cost, gain, fat; } Drill;
static const Drill DRILLS[6] = { { "sprint", 4, 10, 3, 12 }, { "lift", 1, 10, 3, 12 }, { "study", 2, 10, 3, 8 }, { "spar", 3, 15, 3, 15 }, { "guard", 5, 10, 3, 10 }, { "jog", 0, 10, 2, 6 } };
typedef struct { const char *n; long entry, prize, rival; } Rank;
static const Rank RANKS[6] = { { "E", 10, 60, 90 }, { "D", 20, 130, 125 }, { "C", 40, 280, 160 }, { "B", 80, 600, 200 }, { "A", 160, 1300, 245 }, { "S", 320, 3000, 295 } };
typedef struct { const char *n; long cost, n2; } Item;
static const Item ITEMS[3] = { { "dumbbell", 30, 2 }, { "charm", 40, 20 }, { "elixir", 60, 0 } };
#define RESTFAT 40
#define BARNREST 10
#define TIREDHALF 60
#define TIREDMAX 100
#define STATCAP 99
#define COMPFAT 20
#define ROLL 40
#define MAXPETS 16
#define MAXACTIVE 6
#define GCOLS 12
#define GROWS 8
static int roll_of(const char *s) { char h[65]; sha_hex(s, h); char two[3] = { h[0], h[1], 0 }; return (int)(strtol(two, NULL, 16) % ROLL); }
static int ok_pet_id(const char *s) { size_t l = strlen(s); if (!l || l > 24) return 0; for (; *s; s++) if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '_' || *s == '-')) return 0; return 1; }
static Pet *pet_of(Pets *P, const char *n) { for (int i = 0; i < P->n; i++) if (!strcmp(P->p[i].name, n)) return &P->p[i]; return NULL; }
static const char *wallet_rule(Bal *bal, Pets *P, const char *name, long amt, char *why) { Pet *p = pet_of(P, name); if (!p) return NULL; W *w = wal(bal, name); long b = w ? w->bal : 0; if (p->cap > 0 && amt > p->cap) { snprintf(why, 160, "cap: %s may spend at most %d coins at a time", name, p->cap); return why; } if (p->reserve > 0 && b - amt < p->reserve) { snprintf(why, 160, "reserve: %s must keep %d coins", name, p->reserve); return why; } return NULL; }
static int power_of(const Pet *p) { return p->stats[1] + p->stats[2] + p->stats[3] + p->stats[4] + p->stats[5]; }
static int blocked_cell(int x, int y) { return (x == 1 && y == 1) || (x == 10 && y == 1); }
static int cell_free(Pets *P, int x, int y, Pet *self) { if (x < 0 || y < 0 || x >= GCOLS || y >= GROWS || blocked_cell(x, y)) return 0; for (int i = 0; i < P->n; i++) { Pet *q = &P->p[i]; if (q != self && !q->frozen && q->x == x && q->y == y) return 0; } return 1; }
static void place_pet(Pets *P, Pet *p) { for (int i = 0; i < GCOLS * GROWS; i++) { int x = (p->sx + i) % GCOLS, y = (p->sy + (p->sx + i) / GCOLS) % GROWS; if (cell_free(P, x, y, p)) { p->x = x; p->y = y; return; } } p->x = 0; p->y = 0; }
static int active_of(Pets *P, const char *o) { int n = 0; for (int i = 0; i < P->n; i++) if (!strcmp(P->p[i].owner, o) && !P->p[i].frozen) n++; return n; }
static const char *VERBS[48] = { "SIGNED", "KEY", "SIGNING", "TX", "MSG", "FAUCET", "PET", "FEED", "TRAIN", "REST", "COMPETE", "UPGRADE", "FREEZE", "THAW", "TRANSFER", "LIST", "UNLIST", "BUY", "BUYITEM", "USEITEM", "GIVEITEM", "CHALLENGE", "ARENA", "JOIN", "LEAVE", "FIGHT", "FILL", "WOPT", "AUCTION", "BID", "CLAIM", "TEACH", "TOKEN", "MINT", "XFER", "OFFER", "ACCEPT", "CANCEL" };
static int is_verb(const char *v) { for (int i = 0; i < 48 && VERBS[i]; i++) if (!strcmp(VERBS[i], v)) return 1; return !strcmp(v, "MOVE"); }
static int row_len(const char *v) { static const struct { const char *v; int n; } T[] = { { "FEED", 5 }, { "TRAIN", 5 }, { "REST", 4 }, { "COMPETE", 5 }, { "UPGRADE", 5 }, { "FREEZE", 4 }, { "THAW", 4 }, { "TRANSFER", 5 }, { "LIST", 6 }, { "UNLIST", 4 }, { "BUY", 5 }, { "BUYITEM", 5 }, { "USEITEM", 5 }, { "GIVEITEM", 6 }, { "CHALLENGE", 5 }, { "MOVE", 6 }, { "WOPT", 6 }, { "TEACH", 5 } }; for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) if (!strcmp(T[i].v, v)) return T[i].n; return 0; }
/* ---- THE ARENA (port of arenaRow in chain.js: same checks in the same order, same reasons, same arithmetic) ---- */
typedef struct { char name[NAMEL]; int ai, power, snapn, snapv[40]; char snapw[40][13]; } AMem;
typedef struct { char id[NAMEL], mode[8], owner[NAMEL]; AMem m[8]; int nm; long pot; int open, nw; char win[8][NAMEL]; int ns; int sc[8]; long joinBlock; } Arena;
typedef struct { Arena a[16]; int n; } Arenas;
#define ARENA_ENTRY 20
#define ARENA_RAKE 10
#define ARENA_AIBASE 90
#define ARENA_AISPAN 40
static int arena_mode(const char *m, int *mn, int *mx) { if (!strcmp(m, "1v1")) { *mn = 2; *mx = 2; return 1; } if (!strcmp(m, "2v2")) { *mn = 4; *mx = 4; return 1; } if (!strcmp(m, "ffa")) { *mn = 3; *mx = 8; return 1; } if (!strcmp(m, "hang")) { *mn = 2; *mx = 2; return 1; } return 0; }
static int hex2(const char *h) { char two[3] = { h[0], h[1], 0 }; return (int)strtol(two, NULL, 16); }
static int arena_has(Arena *a, const char *n) { for (int j = 0; j < a->nm; j++) if (!strcmp(a->m[j].name, n)) return 1; return 0; }
/* ---- THE WORD DUEL (port of duel / hangFight / eloGain in chain.js: same constants, same order of every choice; graded against it by harness case tear_word_parity) ---- */
#define HW_LIVES 6
#define HW_MAXT 80
#define HW_WAIT 2
#define HW_HIT 2
#define HW_CAP 99
#define HW_K 32
#define HW_TEACH_COST 5
#define HW_MAXWORDS 40
#define HW_BASE 10
#define BANKN 45
static const char HW_FREQ[] = "etaoinshrdlcumwfgypbvkjxqz";
static const int HW_SOLVE[3] = { 40, 55, 70 };
static const int HW_ELO[9] = { 500, 571, 640, 703, 760, 808, 849, 882, 909 };
static long g_blk; static Blk *g_bl; static long g_nbl;
static const char *BANK[BANKN] = { "p01|Lo had obtained Zoar, and the sun had risen.", "p02|So Esau set out that day and returned to Seir.", "p03|O Lord, I have been waiting for your salvation.", "p04|Three times a year, you must keep your loyalty to me.", "p05|The east side of the court was fifty cubits wide.", "p06|If she is a woman, you must estimate her at thirty shekels.", "p07|The Israelites set out and camped in Abor.", "p08|Set out from Magishilu and camped in Tahar.", "p09|The Lord our God made a covenant with us in Mount Horeb.", "p10|One is King Hepher, and the other is King Hepher.", "p11|He was even more afraid of David and was often his enemy.", "p12|During his lifetime, Ravana was always at war with Jaraboam.", "p13|Axian, the sixth son, and David, the seventh son.", "p14|Some of the priests used spices to make anointing oil.", "p15|The king sent for the elders of Judah and Jerusalem.", "p16|What you know, I also know, and it is not inferior to you.", "p17|I now open my mouth and speak with my tongue.", "p18|He will guide the meek with justice and teach them his ways.", "p19|I use linen as clothes, which makes them laugh and talk.", "p20|The young lion roared to catch food and asked God for food.", "p21|I value all your commands, so I will not be ashamed.", "p22|I lived with him for a long time who hated harmony.", "p23|This will heal your navel and nourish your bones.", "p24|Rebuke in person is better than love behind the scenes.", "p25|Make your weak hands strong and your feeble knees firm.", "p26|You have made us filth and dregs among all peoples.", "p27|Therefore a finger appeared from God to write this text.", "p28|So the devil left Jesus, and angels came to wait on Him.", "p29|Therefore, listen to the parable of the sower.", "p30|Five of them are foolish and five are wise.", "p31|The people begged Jesus to leave their country.", "p32|But he threw away the linen and fled naked.", "p33|Judah, son of Jacob, and Judah Iscariot, the traitor.", "p34|When he heard this, he was very sad, for he was very rich.", "p35|This man went to Pilate and asked for the body of Jesus.", "p36|I do not accept the glory from others.", "p37|There, many believed in Jesus.", "p38|Peter did not admit it. Immediately the rooster crows.", "p39|The Lord was with them, and many believed and turned to Him.", "p40|He will repay each one according to his deeds.", "p41|If anyone loves God, this person is known to God.", "p42|But whoever boasts, let him boast in the Lord.", "p43|Whenever I pray for you all, it is always with joy.", "p44|Brothers, please pray for us.", "p45|You do not like burnt offerings and sin offerings." };
typedef struct { int n; char w[16][24]; } PW;
static void words_of(const char *t, PW *o) { o->n = 0; char cur[24]; int cl = 0; for (const char *s = t;; s++) { int c = (unsigned char)*s; if (c >= 'A' && c <= 'Z') c += 32; if (c >= 'a' && c <= 'z') { if (cl < 23) cur[cl++] = (char)c; } else { if (cl && o->n < 16) { cur[cl] = 0; memcpy(o->w[o->n++], cur, (size_t)cl + 1); } cl = 0; if (!*s) break; } } }
static int snap_get(const AMem *m, const char *w) { for (int i = 0; i < m->snapn; i++) if (!strcmp(m->snapw[i], w)) return m->snapv[i]; return 0; }
typedef struct { int winner, pts[2], lives[2], nh[2]; char hits[2][40][13]; } Duel;
static void add_hit(Duel *D, int who, const char *w) { for (int i = 0; i < D->nh[who]; i++) if (!strcmp(D->hits[who][i], w)) return; if (D->nh[who] < 40 && strlen(w) <= 12) { snprintf(D->hits[who][D->nh[who]++], 13, "%s", w); } }
/* does vocabulary word vv fit the pattern of phrase word wd (shown letters equal, hidden letters neither shown nor known wrong)? hl gets its distinct hidden letters */
static int vfit(const char *vv, const char *wd, const int *got, const int *bad, int *hl) {
    size_t L = strlen(wd); if (strlen(vv) != L) return 0; memset(hl, 0, 26 * sizeof(int));
    for (size_t b = 0; b < L; b++) { int x = vv[b] - 'a', pc = got[wd[b] - 'a'] ? wd[b] : '_'; if (pc == '_') { if (got[x] || bad[x]) return 0; hl[x] = 1; } else if (pc != vv[b]) return 0; }
    return 1; }
static void duel_run(const char *phrase, AMem **M, Pet **PP, const char *id, Duel *D) {
    PW ws; words_of(phrase, &ws); int total = 0; for (int i = 0; i < ws.n; i++) total += (int)strlen(ws.w[i]);
    int got[26] = { 0 }, bad[26] = { 0 }, lives[2] = { HW_LIVES, HW_LIVES }, pts[2] = { 0, 0 }, tried[2] = { -100, -100 }, winner = -1; memset(D, 0, sizeof *D);
    for (int t = 0; t < HW_MAXT && winner < 0; t++) { int who = t % 2; AMem *m = M[who]; Pet *pp = PP[who]; char sb[200], h[65]; snprintf(sb, sizeof sb, "%s|%s|voice", pp->seed, pp->name); sha_hex(sb, h); int voice = hex2(h) % 3;
        int rev = 0; for (int i = 0; i < ws.n; i++) for (const char *c = ws.w[i]; *c; c++) if (got[*c - 'a']) rev++; int frac = rev * 100 / total;
        if (frac >= HW_SOLVE[voice] && frac - tried[who] >= 10) { int ok = 1; for (int i = 0; i < ws.n; i++) { int hid = 0; for (const char *c = ws.w[i]; *c; c++) if (!got[*c - 'a']) hid = 1; if (hid && !snap_get(m, ws.w[i])) ok = 0; } tried[who] = frac;
            if (ok) { winner = who; for (int i = 0; i < ws.n; i++) if (snap_get(m, ws.w[i])) add_hit(D, who, ws.w[i]); break; }
            lives[who]--; if (lives[who] <= 0) winner = 1 - who; continue; }
        int s[26] = { 0 }, hl[26]; for (int a = 0; a < ws.n; a++) { int hid = 0; for (const char *c = ws.w[a]; *c; c++) if (!got[*c - 'a']) hid = 1; if (!hid) continue;
            for (int k = 0; k < m->snapn; k++) if (vfit(m->snapw[k], ws.w[a], got, bad, hl)) for (int x = 0; x < 26; x++) if (hl[x]) s[x] += m->snapv[k]; }
        int bl = -1, bs = 0; for (int a = 0; a < 26; a++) { int x = HW_FREQ[a] - 'a'; if (got[x] || bad[x]) continue; if (bl < 0 || s[x] > bs) { bl = x; bs = s[x]; } }
        int cnt = 0; for (int i = 0; i < ws.n; i++) for (const char *c = ws.w[i]; *c; c++) if (*c - 'a' == bl) cnt++;
        if (cnt > 0) { got[bl] = 1; pts[who] += cnt;
            /* the words that helped: every vocabulary word that fit an unfinished phrase word BEFORE this guess and holds the guessed letter in a hidden place */
            got[bl] = 0; for (int a = 0; a < ws.n; a++) { int hid = 0; for (const char *c = ws.w[a]; *c; c++) if (!got[*c - 'a']) hid = 1; if (!hid) continue; for (int k = 0; k < m->snapn; k++) if (vfit(m->snapw[k], ws.w[a], got, bad, hl) && hl[bl]) add_hit(D, who, m->snapw[k]); } got[bl] = 1;
            int rev2 = 0; for (int i = 0; i < ws.n; i++) for (const char *c = ws.w[i]; *c; c++) if (got[*c - 'a']) rev2++; if (rev2 == total) winner = who; }
        else { bad[bl] = 1; lives[who]--; if (lives[who] <= 0) winner = 1 - who; } }
    if (winner < 0) { if (pts[0] != pts[1]) winner = pts[0] > pts[1] ? 0 : 1; else { char tb[400], h[65]; snprintf(tb, sizeof tb, "%s|%s|%s|tie", id, PP[0]->name, PP[1]->name); sha_hex(tb, h); winner = hex2(h) % 2; } }
    D->winner = winner; D->pts[0] = pts[0]; D->pts[1] = pts[1]; D->lives[0] = lives[0]; D->lives[1] = lives[1]; }
static int elo_gain(int ra, int rb) { int d = ra > rb ? ra - rb : rb - ra, i = d / 50 > 7 ? 7 : d / 50, e = d >= 400 ? HW_ELO[8] : HW_ELO[i] + (HW_ELO[i + 1] - HW_ELO[i]) * (d % 50) / 50, ew = ra >= rb ? e : 1000 - e; return (HW_K * (1000 - ew) + 500) / 1000; }
static const char *hang_fight(Pets *P, Arena *a, const char *id, char *why) {
    long sel = a->joinBlock + HW_WAIT; if (g_blk <= sel) { snprintf(why, 160, "the phrase is chosen from block %ld: fight in a later block", sel); return why; }
    char tmp[400], h[65], eight[9]; snprintf(tmp, sizeof tmp, "%s|%s|%s", g_bl[0].hash, id, g_bl[sel].hash); sha_hex(tmp, h); memcpy(eight, h, 8); eight[8] = 0; unsigned long k = strtoul(eight, NULL, 16) % BANKN;
    const char *ph = strchr(BANK[k], '|') + 1; AMem *M[2] = { &a->m[0], &a->m[1] }; Pet *PP[2] = { pet_of(P, M[0]->name), pet_of(P, M[1]->name) }; Duel D; duel_run(ph, M, PP, id, &D);
    Pet *wp = PP[D.winner], *lp = PP[1 - D.winner]; int g = elo_gain(wp->welo, lp->welo); wp->welo += g; lp->welo -= g; wp->wW++; lp->wL++;
    for (int who = 0; who < 2; who++) for (int i = 0; i < D.nh[who]; i++) for (int j = 0; j < PP[who]->nwd; j++) if (!strcmp(PP[who]->wd[j], D.hits[who][i])) { PP[who]->ww[j] += HW_HIT; if (PP[who]->ww[j] > HW_CAP) PP[who]->ww[j] = HW_CAP; }
    a->sc[0] = D.winner == 0; a->sc[1] = D.winner == 1; return NULL; }
static const char *arena_row(Bal *bal, Pets *P, Arenas *AR, char **f, int nf, char *why) {
    const char *v = f[0], *id = nf > 1 ? f[1] : ""; Arena *a = NULL; int mn, mx; Pet *p, *q; char tmp[200], h[65];
    if (!strcmp(v, "ARENA")) { if (nf != 5) return "bad ARENA row"; if (!ok_pet_id(id) || id[0] == '_') return "bad arena name";
        for (int i = 0; i < AR->n; i++) if (!strcmp(AR->a[i].id, id)) return "arena name already used";
        if (!arena_mode(f[2], &mn, &mx)) return "unknown mode"; if (!ok_pet_id(f[3])) return "bad owner"; if (AR->n >= 16) return "too many arenas on this chain";
        a = &AR->a[AR->n++]; memset(a, 0, sizeof *a); snprintf(a->id, NAMEL, "%s", id); snprintf(a->mode, 8, "%s", f[2]); snprintf(a->owner, NAMEL, "%s", f[3]); a->open = 1; return NULL; }
    for (int i = 0; i < AR->n; i++) if (!strcmp(AR->a[i].id, id)) a = &AR->a[i];
    if (!a) return "no such arena"; int len = !strcmp(v, "FIGHT") || !strcmp(v, "FILL") ? 4 : 5; if (nf != len) { snprintf(why, 160, "bad %s row", v); return why; } if (!a->open) return "that arena is closed";
    arena_mode(a->mode, &mn, &mx);
    if (!strcmp(v, "JOIN") || !strcmp(v, "LEAVE")) { p = pet_of(P, f[2]); if (!p) return "no such pet"; if (strcmp(f[3], p->owner)) { snprintf(why, 160, "not the owner of %s", p->name); return why; }
        if (!strcmp(v, "LEAVE")) { if (!arena_has(a, p->name)) { snprintf(why, 160, "%s is not in that arena", p->name); return why; } for (int j = 0; j < a->nm; j++) if (!strcmp(a->m[j].name, p->name)) { memmove(&a->m[j], &a->m[j + 1], sizeof(AMem) * (size_t)(a->nm - j - 1)); a->nm--; break; } a->pot -= ARENA_ENTRY; W *w = wal(bal, p->name); if (w) w->bal += ARENA_ENTRY; return NULL; }
        if (p->inauc) { snprintf(why, 160, "%s is up for auction", p->name); return why; }
        if (p->frozen) { snprintf(why, 160, "%s is frozen", p->name); return why; } if (p->retired) { snprintf(why, 160, "%s has retired", p->name); return why; } if (p->fat >= TIREDMAX) { snprintf(why, 160, "%s is too tired", p->name); return why; }
        for (int k = 0; k < AR->n; k++) if (AR->a[k].open && arena_has(&AR->a[k], p->name)) { snprintf(why, 160, "%s is already in an arena", p->name); return why; }
        if (a->nm >= mx) return "the arena is full"; W *w = wal(bal, p->name); if (!w || w->bal < ARENA_ENTRY) { snprintf(why, 160, "not enough coins in %s", p->name); return why; } { const char *wr = wallet_rule(bal, P, p->name, ARENA_ENTRY, why); if (wr) return wr; } w->bal -= ARENA_ENTRY;
        a->pot += ARENA_ENTRY; AMem *m = &a->m[a->nm++]; memset(m, 0, sizeof *m); snprintf(m->name, NAMEL, "%s", p->name); m->snapn = p->nwd; for (int wi = 0; wi < p->nwd; wi++) { memcpy(m->snapw[wi], p->wd[wi], 13); m->snapv[wi] = p->ww[wi]; } a->joinBlock = g_blk; return NULL; }
    if (!strcmp(v, "FILL")) { if (strcmp(f[2], a->owner)) return "only the arena owner can fill it"; if (!strcmp(a->mode, "hang")) return "a word duel needs two real pets"; int want = mn > 2 ? mn : 2; if (a->nm >= want) return "the arena is already full enough"; int n0 = 0; for (int j = 0; j < a->nm; j++) if (a->m[j].ai) n0++;
        while (a->nm < want) { n0++; AMem *m = &a->m[a->nm++]; memset(m, 0, sizeof *m); snprintf(m->name, NAMEL, "ai-%d", n0); m->ai = 1; snprintf(tmp, sizeof tmp, "ai|%s|%s", id, m->name); sha_hex(tmp, h); m->power = ARENA_AIBASE + hex2(h) % ARENA_AISPAN; } return NULL; }
    /* FIGHT */ { int owns = !strcmp(f[2], a->owner), reals = 0; for (int j = 0; j < a->nm; j++) if (!a->m[j].ai) { reals++; Pet *mp = pet_of(P, a->m[j].name); if (mp && !strcmp(mp->owner, f[2])) owns = 1; }
        if (!owns) return "you are not in that arena"; if (!reals) return "no pets in the arena";
        if (!strcmp(a->mode, "ffa") ? a->nm < mn : a->nm != mx) { snprintf(why, 160, "the arena needs %s%d fighters", !strcmp(a->mode, "ffa") ? "at least " : "", !strcmp(a->mode, "ffa") ? mn : mx); return why; } }
    if (!strcmp(a->mode, "hang")) { const char *he = hang_fight(P, a, id, why); if (he) return he; } else for (int j = 0; j < a->nm; j++) { AMem *m = &a->m[j]; if (m->ai) { snprintf(tmp, sizeof tmp, "ai|%s|%s|roll", id, m->name); sha_hex(tmp, h); a->sc[j] = m->power + hex2(h) % ROLL; }
        else { q = pet_of(P, m->name); snprintf(tmp, sizeof tmp, "%s|%s|%s|arena", q->seed, id, m->name); sha_hex(tmp, h); a->sc[j] = power_of(q) - q->fat / 2 + hex2(h) % ROLL; } }
    a->ns = a->nm; long rake = a->pot * ARENA_RAKE / 100, net = a->pot - rake; W *pool = wal(bal, "_ranch"); if (pool) pool->bal += rake; int wins[3], nw = 0; long shares[3];
    if (!strcmp(a->mode, "1v1") || !strcmp(a->mode, "hang")) { int k = a->sc[1] > a->sc[0] ? 1 : 0; wins[0] = k; nw = 1; shares[0] = net; }
    else if (!strcmp(a->mode, "2v2")) { int k = (a->sc[1] + a->sc[3]) > (a->sc[0] + a->sc[2]) ? 1 : 0; wins[0] = k; wins[1] = k + 2; nw = 2; shares[0] = net / 2 + net % 2; shares[1] = net / 2; }
    else { int ord[8]; for (int j = 0; j < a->nm; j++) ord[j] = j; for (int x = 1; x < a->nm; x++) { int t = ord[x], y = x - 1; while (y >= 0 && (a->sc[t] > a->sc[ord[y]] || (a->sc[t] == a->sc[ord[y]] && t < ord[y]))) { ord[y + 1] = ord[y]; y--; } ord[y + 1] = t; }
        nw = 3; for (int j = 0; j < 3; j++) wins[j] = ord[j]; long s1 = net * 50 / 100, s2 = net * 30 / 100, s3 = net * 20 / 100; shares[0] = s1 + (net - s1 - s2 - s3); shares[1] = s2; shares[2] = s3; }
    a->nw = nw; for (int j = 0; j < nw; j++) { AMem *m = &a->m[wins[j]]; snprintf(a->win[j], NAMEL, "%s", m->name); if (m->ai) { if (pool) pool->bal += shares[j]; } else { W *w = wal(bal, m->name); if (w) w->bal += shares[j]; pet_of(P, m->name)->arenaW++; } }
    for (int j = 0; j < a->nm; j++) { AMem *m = &a->m[j]; if (m->ai) continue; q = pet_of(P, m->name); int won = 0; for (int k = 0; k < nw; k++) if (!strcmp(a->win[k], m->name)) won = 1; if (!won) q->arenaL++; q->fat += COMPFAT; if (q->fat > TIREDMAX) q->fat = TIREDMAX; q->age++; if (q->age >= q->life) q->retired = 1; }
    a->pot = 0; a->open = 0; return NULL;
}
/* ---- THE AUCTION (port of auctionRow / settleAuctions in chain.js: same checks in the same order, same reasons, same arithmetic; time is block height) ---- */
typedef struct { char id[NAMEL], pet[NAMEL], seller[NAMEL], payee[NAMEL], hipet[NAMEL], hiowner[NAMEL], result[40]; long start, reserve, opened, end, hi; int open, bids; } Auc;
typedef struct { Auc a[256]; int n; } Aucs;
#define CLAIM_REWARD 100
#define CLAIM_ZEROS 4
#define FAUCET_END 40
typedef struct { char k[72]; long t; } ClaimK; static ClaimK g_claim[4096]; static int g_nclaim;
static int whole_in12(const char *s) { size_t l = strlen(s); if (l < 1 || l > 12) return 0; for (size_t i = 0; i < l; i++) if (s[i] < '0' || s[i] > '9') return 0; return 1; }
static Aucs g_auc; static long g_blk;   /* g_blk = the index of the block being verified (set by the block loop); both reset at the start of verify() */
#define AUC_RAKE 5
#define AUC_MINB 2
#define AUC_MAXB 500
static int whole_in(const char *s, long lo, long hi) { size_t l = strlen(s); if (l < 1 || l > 9) return 0; for (size_t i = 0; i < l; i++) if (s[i] < '0' || s[i] > '9') return 0; long x = atol(s); return x >= lo && x <= hi; }
static const char *auction_row(Bal *bal, Pets *P, Arenas *AR, char **f, int nf, char *why) {
    const char *v = f[0], *id = nf > 1 ? f[1] : ""; Auc *a = NULL; Pet *p, *q, *bd;
    if (!strcmp(v, "AUCTION")) { if (nf != 9) return "bad AUCTION row"; if (!ok_pet_id(id) || id[0] == '_') return "bad auction name";
        for (int i = 0; i < g_auc.n; i++) if (!strcmp(g_auc.a[i].id, id)) return "auction name already used"; if (g_auc.n >= 256) return "too many auctions on this chain";
        p = pet_of(P, f[2]); if (!p) return "no such pet"; if (strcmp(p->owner, f[7])) { snprintf(why, 160, "not the owner of %s", p->name); return why; } if (p->retired) { snprintf(why, 160, "%s has retired", p->name); return why; }
        if (p->nosale) { snprintf(why, 160, "%s is locked from sale", p->name); return why; } if (p->price > 0) { snprintf(why, 160, "%s is on the market: take it off first", p->name); return why; } if (p->inauc) { snprintf(why, 160, "%s is already up for auction", p->name); return why; }
        for (int k = 0; k < AR->n; k++) if (AR->a[k].open) for (int n = 0; n < AR->a[k].nm; n++) if (!strcmp(AR->a[k].m[n].name, p->name)) { snprintf(why, 160, "%s is in an arena", p->name); return why; }
        if (!whole_in(f[3], 1, 1000000)) return "bad start price"; if (!whole_in(f[4], 0, 1000000)) return "bad reserve"; if (!whole_in(f[5], AUC_MINB, AUC_MAXB)) { snprintf(why, 160, "blocks must be %d to %d", AUC_MINB, AUC_MAXB); return why; }
        q = pet_of(P, f[6]); if (!q || strcmp(q->owner, p->owner)) return "the payee must be one of your pets";
        a = &g_auc.a[g_auc.n++]; memset(a, 0, sizeof *a); snprintf(a->id, NAMEL, "%s", id); snprintf(a->pet, NAMEL, "%s", p->name); snprintf(a->seller, NAMEL, "%s", p->owner); snprintf(a->payee, NAMEL, "%s", q->name);
        a->start = atol(f[3]); a->reserve = atol(f[4]); a->opened = g_blk; a->end = g_blk + atol(f[5]); a->open = 1; p->inauc = 1; return NULL; }
    for (int i = 0; i < g_auc.n; i++) if (!strcmp(g_auc.a[i].id, id)) a = &g_auc.a[i];
    if (!a) return "no such auction"; if (nf != 6) return "bad BID row"; if (!a->open) return "that auction is over"; bd = pet_of(P, f[3]); if (!bd) return "no such bidding pet";
    if (strcmp(bd->owner, f[4])) { snprintf(why, 160, "not the owner of %s", bd->name); return why; } if (!strcmp(f[4], a->seller)) return "you cannot bid on your own pet";
    if (!whole_in(f[2], 1, 1000000000)) return "bad bid"; long pr = atol(f[2]); if (pr < a->start) { snprintf(why, 160, "the bid is under the start price %ld", a->start); return why; } if (a->hipet[0] && pr <= a->hi) { snprintf(why, 160, "the bid must beat %ld", a->hi); return why; }
    int cnt = 0; for (int i = 0; i < P->n; i++) if (!strcmp(P->p[i].owner, f[4])) cnt++; if (cnt >= MAXPETS) { snprintf(why, 160, "too many pets for %s", f[4]); return why; }
    long hi = !strcmp(a->hipet, bd->name) ? a->hi : 0; W *bw = wal(bal, bd->name); if ((bw ? bw->bal : 0) + hi < pr) { snprintf(why, 160, "not enough coins in %s", bd->name); return why; }
    { const char *wr = wallet_rule(bal, P, bd->name, pr - hi, why); if (wr) return wr; }
    if (a->hipet[0]) { W *pw = wal(bal, a->hipet); if (pw) pw->bal += a->hi; } bw = wal(bal, bd->name); if (bw) bw->bal -= pr;
    a->hi = pr; snprintf(a->hipet, NAMEL, "%s", bd->name); snprintf(a->hiowner, NAMEL, "%s", f[4]); a->bids++; return NULL;
}
static void settle_auctions(Bal *bal, Pets *P, long h) {
    for (int n = 0; n < g_auc.n; n++) { Auc *a = &g_auc.a[n]; if (!a->open || a->end > h) continue; a->open = 0; Pet *p = pet_of(P, a->pet); p->inauc = 0;
        if (!a->hipet[0]) { snprintf(a->result, sizeof a->result, "no bids"); continue; }
        int cnt = 0; for (int i = 0; i < P->n; i++) if (!strcmp(P->p[i].owner, a->hiowner)) cnt++;
        if (a->hi < a->reserve) { W *w = wal(bal, a->hipet); if (w) w->bal += a->hi; snprintf(a->result, sizeof a->result, "reserve not met"); continue; }
        if (cnt >= MAXPETS) { W *w = wal(bal, a->hipet); if (w) w->bal += a->hi; snprintf(a->result, sizeof a->result, "winner has no room"); continue; }
        long rake = a->hi * AUC_RAKE / 100; W *pool = wal(bal, "_ranch"); if (pool) pool->bal += rake; W *pay = wal(bal, a->payee); if (pay) pay->bal += a->hi - rake;
        snprintf(p->owner, NAMEL, "%s", a->hiowner); p->price = 0; p->payee[0] = 0; if (!p->frozen && active_of(P, a->hiowner) > MAXACTIVE) p->frozen = 1; snprintf(a->result, sizeof a->result, "sold to %s", a->hiowner); } }
/* returns NULL when allowed (and applied), else the reason (static text or the buffer why) */
static const char *ranch_row(Bal *bal, Pets *P, Arenas *AR, char **f, int nf, char *why) {
    const char *v = f[0]; const char *nm = nf > 1 ? f[1] : ""; Pet *p, *q; W *w, *w2;
    if (!strcmp(f[0], "AUCTION") || !strcmp(f[0], "BID")) return auction_row(bal, P, AR, f, nf, why);
    if (!strcmp(f[0], "ARENA") || !strcmp(f[0], "JOIN") || !strcmp(f[0], "LEAVE") || !strcmp(f[0], "FIGHT") || !strcmp(f[0], "FILL")) return arena_row(bal, P, AR, f, nf, why);
    #define SPEND(petn, amt) do { W *sw = wal(bal, (petn)); if (!sw || sw->bal < (amt)) { snprintf(why, 160, "not enough coins in %s", (petn)); return why; } { const char *wr = wallet_rule(bal, P, (petn), (amt), why); if (wr) return wr; } sw->bal -= (amt); W *rp = wal(bal, "_ranch"); if (rp) rp->bal += (amt); } while (0)
    #define WEEK(pp) do { (pp)->age++; if ((pp)->age >= (pp)->life) (pp)->retired = 1; } while (0)
    #define ADDSTAT(pp, s, nn) do { (pp)->stats[s] += (nn); if ((pp)->stats[s] > STATCAP) (pp)->stats[s] = STATCAP; } while (0)
    if (!strcmp(v, "PET")) {
        if (nf != 5) return "bad PET row"; if (!ok_pet_id(nm) || nm[0] == '_') return "bad pet name"; if (pet_of(P, nm)) return "name already used";
        if (!f[2][0] || strlen(f[2]) > 40) return "bad seed words"; if (!ok_pet_id(f[3])) return "bad owner";
        int cnt = 0; for (int i = 0; i < P->n; i++) if (!strcmp(P->p[i].owner, f[3])) cnt++; if (cnt >= MAXPETS) { snprintf(why, 160, "too many pets for %s", f[3]); return why; }
        if (active_of(P, f[3]) >= MAXACTIVE) return "six pets are already out: freeze one first"; if (P->n >= 64) return "too many pets on this chain";
        char seedname[160], h[65]; snprintf(seedname, sizeof seedname, "%s|%s", f[2], nm); sha_hex(seedname, h); int b[32]; for (int i = 0; i < 32; i++) { char two[3] = { h[2 * i], h[2 * i + 1], 0 }; b[i] = (int)strtol(two, NULL, 16); }
        p = &P->p[P->n++]; memset(p, 0, sizeof *p); snprintf(p->name, NAMEL, "%s", nm); snprintf(p->owner, NAMEL, "%s", f[3]); snprintf(p->seed, 48, "%s", f[2]); p->spec = b[6] % 10; for (int i = 0; i < 6; i++) p->stats[i] = 10 + b[i] % 21;
        p->life = 120 + b[7] % 61; p->sx = b[12] % GCOLS; p->sy = b[13] % GROWS; p->best = -1; p->welo = 1000; place_pet(P, p); return NULL; }
    int len = row_len(v); p = pet_of(P, nm); if (!p) return "no such pet"; if (nf != len) { snprintf(why, 160, "bad %s row", v); return why; }
    if (p->inauc && (!strcmp(v, "TRANSFER") || !strcmp(v, "LIST") || !strcmp(v, "BUY"))) { snprintf(why, 160, "%s is up for auction", nm); return why; }
    if (!strcmp(v, "BUY")) { q = pet_of(P, f[2]); if (!(p->price > 0)) { snprintf(why, 160, "%s is not for sale", nm); return why; } if (!q) return "no such paying pet"; if (strcmp(q->owner, f[3])) return "the paying pet is not yours";
        if (!strcmp(p->owner, f[3])) { snprintf(why, 160, "you already own %s", nm); return why; } if (!p->frozen && active_of(P, f[3]) >= MAXACTIVE) return "six pets are already out: freeze one first";
        w = wal(bal, f[2]); if (!w || w->bal < p->price) { snprintf(why, 160, "not enough coins in %s", f[2]); return why; } { const char *wr = wallet_rule(bal, P, f[2], p->price, why); if (wr) return wr; } w->bal -= p->price; w2 = wal(bal, p->payee); if (w2) w2->bal += p->price; snprintf(p->owner, NAMEL, "%s", f[3]); p->price = 0; p->payee[0] = 0; return NULL; }
    if (strcmp(f[len - 2], p->owner)) { snprintf(why, 160, "not the owner of %s", nm); return why; }
    if (!strcmp(v, "TEACH")) { const char *tw = f[2]; size_t tl = strlen(tw); int okw = tl >= 2 && tl <= 12; for (size_t i = 0; okw && i < tl; i++) if (tw[i] < 'a' || tw[i] > 'z') okw = 0; if (!okw) return "a word is 2 to 12 letters, a to z";
        for (int i = 0; i < p->nwd; i++) if (!strcmp(p->wd[i], tw)) { snprintf(why, 160, "%s already knows %s", nm, tw); return why; } if (p->nwd >= HW_MAXWORDS) { snprintf(why, 160, "%s already knows enough words", nm); return why; }
        if (p->frozen || p->retired) { snprintf(why, 160, "%s cannot learn now", nm); return why; } SPEND(nm, HW_TEACH_COST); snprintf(p->wd[p->nwd], 13, "%s", tw); p->ww[p->nwd++] = HW_BASE; return NULL; }
    if (!strcmp(v, "THAW")) { if (!p->frozen) return "not frozen"; if (active_of(P, p->owner) >= MAXACTIVE) return "six pets are already out: freeze one first"; p->frozen = 0; if (!cell_free(P, p->x, p->y, p)) place_pet(P, p); return NULL; }
    if (!strcmp(v, "FREEZE")) { if (p->frozen) return "already frozen"; p->frozen = 1; return NULL; }
    if (!strcmp(v, "TRANSFER")) { if (!ok_pet_id(f[2])) return "bad new owner"; if (!p->frozen && active_of(P, f[2]) >= MAXACTIVE) { snprintf(why, 160, "%s already has six pets out", f[2]); return why; } snprintf(p->owner, NAMEL, "%s", f[2]); p->price = 0; p->payee[0] = 0; return NULL; }
    if (!strcmp(v, "WOPT")) { const char *on = f[2], *ov = f[3]; if (strcmp(on, "cap") && strcmp(on, "reserve") && strcmp(on, "sale")) return "unknown option"; size_t l = strlen(ov); if (!l || l > 6) return "bad option value"; for (size_t i = 0; i < l; i++) if (ov[i] < 48 || ov[i] > 57) return "bad option value"; long nv = atol(ov); if (nv > 100000 || (!strcmp(on, "sale") && nv > 1)) return "bad option value"; if (!strcmp(on, "cap")) p->cap = (int)nv; else if (!strcmp(on, "reserve")) p->reserve = (int)nv; else { p->nosale = nv == 0; if (nv == 0) { p->price = 0; p->payee[0] = 0; } } return NULL; }
    if (!strcmp(v, "LIST")) { if (p->nosale) { snprintf(why, 160, "%s is locked from sale", nm); return why; } char *e; double pr = strtod(f[2], &e); if (!(pr > 0) || floor(pr) != pr || pr > 1000000) return "bad price"; q = pet_of(P, f[3]); if (!q || strcmp(q->owner, p->owner)) return "the payee must be one of your pets"; p->price = (long)pr; snprintf(p->payee, NAMEL, "%s", f[3]); return NULL; }
    if (!strcmp(v, "UNLIST")) { if (!(p->price > 0)) return "not listed"; p->price = 0; p->payee[0] = 0; return NULL; }
    if (!strcmp(v, "GIVEITEM")) { q = pet_of(P, f[3]); if (!q) return "no such pet to give to"; int it = -1; for (int i = 0; i < 3; i++) if (!strcmp(ITEMS[i].n, f[2])) it = i; if (it < 0) return "unknown item"; if (!(p->items[it] > 0)) { snprintf(why, 160, "%s has no %s", nm, f[2]); return why; } p->items[it]--; q->items[it]++; return NULL; }
    if (p->frozen) { snprintf(why, 160, "%s is frozen", nm); return why; } if (p->retired) { snprintf(why, 160, "%s has retired", nm); return why; }
    if (!strcmp(v, "MOVE")) { char *e1, *e2; double mx = strtod(f[2], &e1), my = strtod(f[3], &e2); if (floor(mx) != mx || floor(my) != my) return "bad cell"; if (!cell_free(P, (int)mx, (int)my, p)) return "that cell is not free"; p->x = (int)mx; p->y = (int)my; return NULL; }
    if (!strcmp(v, "FEED")) { int fi = -1; for (int i = 0; i < 4; i++) if (!strcmp(FOODS[i].n, f[2])) fi = i; if (fi < 0) return "unknown food"; SPEND(nm, FOODS[fi].cost); p->fat -= (int)FOODS[fi].fat; if (p->fat < 0) p->fat = 0; if (FOODS[fi].stat >= 0) ADDSTAT(p, FOODS[fi].stat, (int)FOODS[fi].k); WEEK(p); return NULL; }
    if (!strcmp(v, "REST")) { p->fat -= RESTFAT + p->barn * BARNREST; if (p->fat < 0) p->fat = 0; WEEK(p); return NULL; }
    if (!strcmp(v, "TRAIN")) { int di = -1; for (int i = 0; i < 6; i++) if (!strcmp(DRILLS[i].n, f[2])) di = i; if (di < 0) return "unknown drill"; if (p->fat >= TIREDMAX) { snprintf(why, 160, "%s is too tired", nm); return why; } SPEND(nm, DRILLS[di].cost);
        int gain = p->fat >= TIREDHALF ? (int)(DRILLS[di].gain / 2) : (int)DRILLS[di].gain + p->gym + (p->buffT ? (int)ITEMS[0].n2 : 0); p->buffT = 0; ADDSTAT(p, DRILLS[di].stat, gain); p->fat += (int)DRILLS[di].fat; if (p->fat > TIREDMAX) p->fat = TIREDMAX; WEEK(p); return NULL; }
    if (!strcmp(v, "UPGRADE")) { int isg = !strcmp(f[2], "gym"), isb = !strcmp(f[2], "barn"); if (!isg && !isb) return "unknown facility"; int lv = isg ? p->gym : p->barn; if (lv >= 3) return "already at the top level"; long cost = (isg ? 100 : 80) * (lv + 1); SPEND(nm, cost); if (isg) p->gym++; else p->barn++; return NULL; }
    if (!strcmp(v, "BUYITEM")) { int it = -1; for (int i = 0; i < 3; i++) if (!strcmp(ITEMS[i].n, f[2])) it = i; if (it < 0) return "unknown item"; SPEND(nm, ITEMS[it].cost); p->items[it]++; return NULL; }
    if (!strcmp(v, "USEITEM")) { int it = -1; for (int i = 0; i < 3; i++) if (!strcmp(ITEMS[i].n, f[2])) it = i; if (it < 0) return "unknown item"; if (!(p->items[it] > 0)) { snprintf(why, 160, "%s has no %s", nm, f[2]); return why; } p->items[it]--; if (it == 0) p->buffT = 1; else if (it == 1) p->buffF = 1; else p->fat = 0; return NULL; }
    if (!strcmp(v, "COMPETE")) { int ri = -1; for (int i = 0; i < 6; i++) if (!strcmp(RANKS[i].n, f[2])) ri = i; if (ri < 0) return "unknown rank"; if (p->fat >= TIREDMAX) { snprintf(why, 160, "%s is too tired", nm); return why; }
        if (p->best < ri - 1) { snprintf(why, 160, "%s must beat rank %s first", nm, RANKS[ri - 1].n); return why; } SPEND(nm, RANKS[ri].entry);
        char rs[200]; snprintf(rs, sizeof rs, "%s|%s|%s|%d", p->seed, nm, f[2], p->age); int rv = roll_of(rs); int sc = power_of(p) - p->fat / 2 + rv + (p->buffF ? (int)ITEMS[1].n2 : 0); p->buffF = 0; p->cups++;
        if (sc >= RANKS[ri].rival) { W *pool = wal(bal, "_ranch"); long prize = RANKS[ri].prize < pool->bal ? RANKS[ri].prize : pool->bal; pool->bal -= prize; W *me = wal(bal, nm); me->bal += prize; p->wins++; if (ri > p->best) p->best = ri; }
        p->fat += COMPFAT; if (p->fat > TIREDMAX) p->fat = TIREDMAX; WEEK(p); return NULL; }
    if (!strcmp(v, "CHALLENGE")) { q = pet_of(P, f[2]); if (!q) return "no such opponent"; if (q == p) return "a pet cannot challenge itself"; if (q->frozen || q->retired) { snprintf(why, 160, "%s cannot fight now", f[2]); return why; } if (p->fat >= TIREDMAX) { snprintf(why, 160, "%s is too tired", nm); return why; }
        char ra[200], rb[200]; snprintf(ra, sizeof ra, "%s|%s|%s|%d", p->seed, nm, f[2], p->age); snprintf(rb, sizeof rb, "%s|%s|%s|%d", q->seed, f[2], nm, q->age);
        if (power_of(p) - p->fat / 2 + roll_of(ra) >= power_of(q) - q->fat / 2 + roll_of(rb)) { p->pvpW++; q->pvpL++; } else { p->pvpL++; q->pvpW++; } p->fat += COMPFAT; if (p->fat > TIREDMAX) p->fat = TIREDMAX; WEEK(p); return NULL; }
    return "unknown row";
}

static char *slurp(const char *p, size_t *n) { FILE *f = fopen(p, "rb"); if (!f) { *n = 0; return NULL; } fseek(f, 0, SEEK_END); long l = ftell(f); fseek(f, 0, SEEK_SET); char *b = malloc((size_t)l + 1); size_t r = fread(b, 1, (size_t)l, f); b[r] = 0; fclose(f); *n = r; return b; }

/* parse text into blocks; returns count, or -1 with err set */
static long parse(char *text, Blk **out, char *err, size_t es) {
    long cap = 64, n = 0; Blk *bl = malloc(sizeof(Blk) * (size_t)cap); long ln = 0;
    for (char *p = text; *p;) { char *e = strchr(p, '\n'); if (e) *e = 0; ln++;
        if (*p) { char *f[8]; int k = 0; char *q = p; while (k < 7) { f[k++] = q; char *bar = strchr(q, '|'); if (!bar) break; *bar = 0; q = bar + 1; }
            if (k < 7 || strcmp(f[0], "BLOCK")) { snprintf(err, es, "line %ld is not a BLOCK row", ln); free(bl); return -1; }
            if (n == cap) { cap *= 2; bl = realloc(bl, sizeof(Blk) * (size_t)cap); }
            Blk *b = &bl[n++]; b->index = atol(f[1]); snprintf(b->prev, 72, "%s", f[2]); snprintf(b->nonce, 40, "%s", f[3]); snprintf(b->hash, 72, "%s", f[4]); b->ts = atol(f[5]); snprintf(b->miner, NAMEL, "%s", f[6]); b->txl = q; }
        if (!e) { break; }
        p = e + 1; }
    *out = bl; return n; }

/* split tx_list into rows at ';' (copy into rows[], each malloc'd, trimmed) like the JS splitRows */
static int split_rows(const char *t, char ***rows) {
    int cap = 8, n = 0; char **r = malloc(sizeof(char *) * (size_t)cap); const char *p = t;
    while (*p) { const char *e = strchr(p, ';'); size_t l = e ? (size_t)(e - p) : strlen(p); const char *s0 = p; while (l && isspace((unsigned char)*s0)) { s0++; l--; } while (l && isspace((unsigned char)s0[l - 1])) l--;
        if (l) { if (n == cap) { cap *= 2; r = realloc(r, sizeof(char *) * (size_t)cap); } r[n++] = strndup(s0, l); } if (!e) { break; } p = e + 1; }
    *rows = r; return n; }

static int fields(char *s, char **f, int max) { int k = 0; f[k++] = s; for (char *p = s; *p && k < max; p++) if (*p == '|') { *p = 0; f[k++] = p + 1; } return k; }
static void fail(Ver *v, long at, const char *why) { v->ok = 0; v->at = at; snprintf(v->why, sizeof v->why, "%s", why); }

/* ---- signed rows (see the header) ---- */
typedef struct { int on; char cid[72]; int nk; struct { char name[NAMEL], pub[65]; } k[512]; int nu; char (*used)[100]; } Sig;
static int lowhex(const char *s, size_t n) { if (strlen(s) != n) return 0; for (; *s; s++) if (!((*s >= '0' && *s <= '9') || (*s >= 'a' && *s <= 'f'))) return 0; return 1; }
static void unhex(const char *h, unsigned char *o, size_t n) { for (size_t i = 0; i < n; i++) { char two[3] = { h[2 * i], h[2 * i + 1], 0 }; o[i] = (unsigned char)strtol(two, NULL, 16); } }
static int sign_row_ok(const char *r) { if (strncmp(r, "SIGNING|1|", 10)) return 0; const char *s = r + 10; size_t l = strlen(s); if (l < 4 || l > 40) return 0; for (; *s; s++) if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '_' || *s == '-')) return 0; return 1; }
static int nonce_ok(const char *s) { size_t l = strlen(s); if (l < 1 || l > 16) return 0; for (; *s; s++) if (*s < '0' || *s > '9') return 0; return 1; }
/* Ed25519 over "chain:<cid>" 0x00 "<VERB>|<cid>|<rest>|<nonce>" (the web chain's canonical message; the context and primitive are the house sig_op's) */
static int ed_ok(const char *pubhex, const char *sighex, const char *cid, const char *inner, const char *nonce) {
    const char *bar = strchr(inner, '|'); if (!bar || !lowhex(pubhex, 64) || !lowhex(sighex, 128)) return 0;
    static char msg[8192]; size_t o = 0; int n = snprintf(msg, sizeof msg, "chain:%s", cid); if (n < 0 || (size_t)n >= sizeof msg) return 0; o = (size_t)n + 1;
    n = snprintf(msg + o, sizeof msg - o, "%.*s|%s|%s|%s", (int)(bar - inner), inner, cid, bar + 1, nonce); if (n < 0 || o + (size_t)n >= sizeof msg) return 0; o += (size_t)n;
    unsigned char pub[32], sig[64]; unhex(pubhex, pub, 32); unhex(sighex, sig, 64);
    EVP_PKEY *k = EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, NULL, pub, 32); if (!k) return 0; EVP_MD_CTX *c = EVP_MD_CTX_new(); int ok = 0;
    if (c && EVP_DigestVerifyInit(c, NULL, NULL, NULL, k) == 1 && EVP_DigestVerify(c, sig, 64, (const unsigned char *)msg, o) == 1) ok = 1;
    EVP_MD_CTX_free(c); EVP_PKEY_free(k); return ok; }
static int key_find(Sig *s, const char *name) { for (int i = 0; i < s->nk; i++) if (!strcmp(s->k[i].name, name)) return i; return -1; }
static const char *owner_key(Sig *s, Pets *P, const char *w) { Pet *p = pet_of(P, w); int i = key_find(s, p ? p->owner : w); return i >= 0 ? s->k[i].pub : NULL; }
static int nonce_seen(Sig *s, const char *kn) { for (int i = 0; i < s->nu; i++) if (!strcmp(s->used[i], kn)) return 1; return 0; }

/* ---- tokens (PAL-CHAIN-STANDARD sec. 10; same rules as chain.js): holdings are the coin (Bal) or a token; an open offer reserves its remaining give amount until it expires ---- */
#define MAXTOK 16
#define MAXTH 256
#define MAXOFF 256
typedef struct { char name[NAMEL]; long amt; } TH;
typedef struct { char sym[12], issuer[NAMEL]; long cap, minted; int n; TH h[MAXTH]; } Tok;
typedef struct { char id[NAMEL], maker[NAMEL], give[12], get[12]; long orig, left, getamt, expires; int open; } Off;
static Tok g_tok[MAXTOK]; static int g_ntok; static Off g_off[MAXOFF]; static int g_noff;
static Tok *tok_of(const char *sym) { for (int t = 0; t < g_ntok; t++) if (!strcmp(g_tok[t].sym, sym)) return &g_tok[t]; return NULL; }
static Off *off_of(const char *id) { for (int o = 0; o < g_noff; o++) if (!strcmp(g_off[o].id, id)) return &g_off[o]; return NULL; }
static int is_coin_or_tok(const char *sym) { return !strcmp(sym, "COIN") || tok_of(sym) != NULL; }
static int tok_sym_ok(const char *s) { size_t l = strlen(s); if (l < 3 || l > 8 || !strcmp(s, "COIN")) return 0; for (size_t i = 0; i < l; i++) if (s[i] < 'A' || s[i] > 'Z') return 0; return 1; }
static int whole_pos(const char *s, int max) { size_t l = strlen(s); if (l < 1 || (int)l > max) return 0; for (size_t i = 0; i < l; i++) if (s[i] < '0' || s[i] > '9') return 0; return atol(s) > 0; }
static long hold_of(Bal *b, const char *sym, const char *name) { if (!strcmp(sym, "COIN")) { W *w = wal(b, name); return w ? w->bal : 0; } Tok *t = tok_of(sym); if (!t) return 0; for (int h = 0; h < t->n; h++) if (!strcmp(t->h[h].name, name)) return t->h[h].amt; return 0; }
static void move_of(Bal *b, const char *sym, const char *name, long d) { if (!strcmp(sym, "COIN")) { W *w = wal(b, name); if (w) w->bal += d; return; } Tok *t = tok_of(sym); if (!t) return; for (int h = 0; h < t->n; h++) if (!strcmp(t->h[h].name, name)) { t->h[h].amt += d; return; } if (t->n < MAXTH) { snprintf(t->h[t->n].name, NAMEL, "%s", name); t->h[t->n].amt = d; t->n++; } }
static long avail_of(Bal *b, const char *name, const char *sym, long at) { long r = 0; for (int o = 0; o < g_noff; o++) if (g_off[o].open && !strcmp(g_off[o].maker, name) && !strcmp(g_off[o].give, sym) && at <= g_off[o].expires) r += g_off[o].left; return hold_of(b, sym, name) - r; }

static void verify(char *text, Ver *v) {
    memset(v, 0, sizeof *v); v->ok = 1; snprintf(v->tip, 72, "%s", ZERO); v->ar = calloc(1, sizeof(Arenas)); memset(&g_auc, 0, sizeof g_auc); g_blk = 0; g_nclaim = 0; g_ntok = 0; g_noff = 0;
    char err[160]; Blk *bl; long n = parse(text, &bl, err, sizeof err); if (n < 0) { fail(v, 0, err); return; } g_bl = bl; g_nbl = n;
    long minted = 0; char pre[20000]; Sig *S = calloc(1, sizeof(Sig)); S->used = calloc(8192, 100);
    if (n > 0) { char **r0; int n0 = split_rows(bl[0].txl, &r0); S->on = n0 && sign_row_ok(r0[0]); for (int q = 0; q < n0; q++) free(r0[q]); free(r0); if (S->on) snprintf(S->cid, 72, "%s", bl[0].hash); }
    v->on = S->on; snprintf(v->cid, 72, "%s", S->cid); v->mf = calloc(256, sizeof(char *)); v->mc = calloc(256, sizeof(char *)); v->mt = calloc(256, sizeof(char *)); v->mts = calloc(256, sizeof(long));
    for (long i = 0; i < n && v->ok; i++) { Blk *b = &bl[i]; v->height = i;
        if (b->index != i) { snprintf(err, sizeof err, "index %ld expected %ld", b->index, i); fail(v, i, err); break; }
        if (strcmp(b->prev, i ? bl[i - 1].hash : ZERO)) { fail(v, i, "prev_hash does not match the tip"); break; }
        snprintf(pre, sizeof pre, "%ld|%s|%s|%s", i, b->prev, b->nonce, b->txl); char h[65]; sha_hex(pre, h);
        if (strcmp(h, b->hash)) { fail(v, i, "hash does not recompute"); break; }
        if (!meets(b->hash, C.zeros)) { fail(v, i, "difficulty not met"); break; }
        char **rows; int nr = split_rows(b->txl, &rows);
        for (int j = 0; j < nr && v->ok; j++) { char tmp[4096], tmp2[4096]; snprintf(tmp, sizeof tmp, "%s", rows[j]); char *f[12]; int k; const char *sg = "";
            if (!strncmp(rows[j], "SIGNING|", 8)) { if (i != 0 || j != 0 || !sign_row_ok(rows[j])) { fail(v, i, "SIGNING is only the first row of block 0, as SIGNING|1|<world salt>"); break; } continue; }
            if (S->on && i == 0) { fail(v, i, "block 0 of a signed chain holds only the SIGNING row"); break; }
            int is_wrap = !strncmp(rows[j], "SIGNED|", 7), is_key = !strncmp(rows[j], "KEY|", 4);
            if (!S->on && (is_wrap || is_key)) { fail(v, i, "signing is not enabled on this chain"); break; }
            if (S->on) {
                if (!is_wrap) { fail(v, i, "unsigned row on a signed chain"); break; }
                char *w5[5]; int k5 = fields(tmp, w5, 5);
                if (k5 < 5 || !strchr(w5[4], '|') || !nonce_ok(w5[2])) { fail(v, i, "bad SIGNED row"); break; }
                char kn[100]; snprintf(kn, sizeof kn, "%.64s:%.16s", w5[1], w5[2]); if (nonce_seen(S, kn)) { fail(v, i, "nonce already used"); break; }
                if (!ed_ok(w5[1], w5[3], S->cid, w5[4], w5[2])) { fail(v, i, "bad signature"); break; }
                if (S->nu < 8192) snprintf(S->used[S->nu++], 100, "%s", kn);
                sg = w5[1]; snprintf(tmp2, sizeof tmp2, "%s", w5[4]); k = fields(tmp2, f, 12);
                if (!strcmp(f[0], "SIGNED") || !strcmp(f[0], "SIGNING")) { snprintf(err, sizeof err, "a signed row cannot wrap %.20s", f[0]); fail(v, i, err); break; }
                if (!is_verb(f[0])) { snprintf(err, sizeof err, "unknown row %s", f[0]); fail(v, i, err); break; }
                if (strcmp(f[0], "KEY")) { const char *w = (!strcmp(f[0], "TX") || !strcmp(f[0], "MSG") || !strcmp(f[0], "FAUCET") || !strcmp(f[0], "CLAIM")) ? f[1] : ((!strcmp(f[0], "TOKEN") || !strcmp(f[0], "XFER") || !strcmp(f[0], "OFFER") || !strcmp(f[0], "ACCEPT") || !strcmp(f[0], "CANCEL")) && k >= 3) ? f[2] : (!strcmp(f[0], "MINT") ? (tok_of(f[1]) ? tok_of(f[1])->issuer : "") : (k >= 2 ? f[k - 2] : "")); const char *ok = k >= 2 ? owner_key(S, &v->pets, w) : NULL;
                    if (!ok || strcmp(ok, sg)) { snprintf(err, sizeof err, "the signer does not hold %.60s", w); fail(v, i, err); break; } }
            } else k = fields(tmp, f, 12);
            if (!strcmp(f[0], "KEY")) { if (k != 4) { fail(v, i, "bad KEY row"); break; } if (!ok_pet_id(f[1]) || f[1][0] == '_') { fail(v, i, "bad name"); break; } if (strcmp(f[2], sg)) { fail(v, i, "a KEY row must be signed by the key it binds"); break; }
                if (key_find(S, f[1]) >= 0 || pet_of(&v->pets, f[1])) { fail(v, i, "name already taken"); break; } if (S->nk < 512) { snprintf(S->k[S->nk].name, NAMEL, "%s", f[1]); snprintf(S->k[S->nk].pub, 65, "%s", sg); S->nk++; } }
            else if (!strcmp(f[0], "TX")) { char *e; double amt = k > 3 ? strtod(f[3], &e) : 0; if (k < 4 || !(amt > 0) || floor(amt) != amt) { fail(v, i, "bad amount"); break; }
                W *a = wal(&v->bal, f[1]); if (!a || avail_of(&v->bal, f[1], "COIN", i) < (long)amt) { snprintf(err, sizeof err, "insufficient balance for %s", f[1]); fail(v, i, err); break; } a->bal -= (long)amt; W *c = wal(&v->bal, f[2]); if (c) c->bal += (long)amt; }
            else if (!strcmp(f[0], "CLAIM")) { if (k != 4) { fail(v, i, "bad CLAIM row"); break; } if (!ok_pet_id(f[1]) || f[1][0] == '_') { fail(v, i, "bad wallet"); break; } if (!whole_in12(f[2]) || !whole_in12(f[3])) { fail(v, i, "bad CLAIM row"); break; }
                { char pre[200], hh[65]; snprintf(pre, sizeof pre, "claim|%s|%s|%s", f[1], f[2], f[3]); sha_hex(pre, hh); if (!meets(hh, CLAIM_ZEROS)) { fail(v, i, "claim proof of work not met"); break; } }
                { const char *ck = S->on ? sg : f[1]; long ct = atol(f[2]); int fi = -1; for (int q = 0; q < g_nclaim; q++) if (!strcmp(g_claim[q].k, ck)) fi = q; if (fi >= 0 && ct - g_claim[fi].t < C.fgap) { fail(v, i, "claim cooldown"); break; } if (fi < 0 && g_nclaim < 4096) { fi = g_nclaim++; snprintf(g_claim[fi].k, 72, "%s", ck); } if (fi >= 0) g_claim[fi].t = ct; }
                { W *cw = wal(&v->bal, f[1]); if (cw) cw->bal += CLAIM_REWARD; } }
            else if (!strcmp(f[0], "FAUCET")) { if (S->on && i >= FAUCET_END) { fail(v, i, "the faucet is closed: use CLAIM"); break; } double fa = k > 2 ? atof(f[2]) : 0; long ft = k > 3 ? atol(f[3]) : 0; if (!(fa > 0) || fa > (double)C.fmax) { fail(v, i, "faucet amount over the cap"); break; }
                W *w = wal(&v->bal, f[1]); if (!w) break; if (w->has_last && ft - w->last < C.fgap) { fail(v, i, "faucet cooldown"); break; } w->last = ft; w->has_last = 1; w->bal += (long)fa; }
            else if (!strcmp(f[0], "MSG")) { if (k != 5) { fail(v, i, "bad MSG row"); break; } if (v->nm < 256) { v->mf[v->nm] = strdup(f[1]); v->mc[v->nm] = strdup(f[2]); v->mt[v->nm] = strdup(f[3]); v->mts[v->nm] = atol(f[4]); v->nm++; } }
            else if (!strcmp(f[0], "TOKEN")) { if (!S->on) { fail(v, i, "token rows need a signed chain"); break; } if (k != 5 || !tok_sym_ok(f[1]) || !ok_pet_id(f[2]) || !whole_pos(f[3], 15)) { fail(v, i, "bad TOKEN row"); break; } if (tok_of(f[1])) { snprintf(err, sizeof err, "token %s already exists", f[1]); fail(v, i, err); break; } if (g_ntok >= MAXTOK) { fail(v, i, "too many tokens"); break; } Tok *t = &g_tok[g_ntok++]; memset(t, 0, sizeof *t); snprintf(t->sym, sizeof t->sym, "%s", f[1]); snprintf(t->issuer, NAMEL, "%s", f[2]); t->cap = atol(f[3]); }
            else if (!strcmp(f[0], "MINT")) { if (!S->on) { fail(v, i, "token rows need a signed chain"); break; } Tok *t = tok_of(f[1]); if (k != 6 || !t || !ok_pet_id(f[2]) || !whole_pos(f[3], 15)) { fail(v, i, "bad MINT row"); break; } long ma = atol(f[3]); if (t->minted + ma > t->cap) { snprintf(err, sizeof err, "over the cap of %s", f[1]); fail(v, i, err); break; } t->minted += ma; move_of(&v->bal, f[1], f[2], ma); }
            else if (!strcmp(f[0], "XFER")) { if (!S->on) { fail(v, i, "token rows need a signed chain"); break; } if (k != 7 || !tok_of(f[1]) || !ok_pet_id(f[3]) || !whole_pos(f[4], 15)) { fail(v, i, "bad XFER row"); break; } long xa = atol(f[4]); if (avail_of(&v->bal, f[2], f[1], i) < xa) { snprintf(err, sizeof err, "insufficient %s for %s", f[1], f[2]); fail(v, i, err); break; } move_of(&v->bal, f[1], f[2], -xa); move_of(&v->bal, f[1], f[3], xa); }
            else if (!strcmp(f[0], "OFFER")) { if (!S->on) { fail(v, i, "token rows need a signed chain"); break; } if (k != 8 || !ok_pet_id(f[1]) || off_of(f[1])) { fail(v, i, "bad OFFER row or id taken"); break; } if (!whole_pos(f[4], 15) || !whole_pos(f[6], 15)) { fail(v, i, "bad OFFER amount"); break; } if (!strcmp(f[3], f[5]) || !is_coin_or_tok(f[3]) || !is_coin_or_tok(f[5])) { fail(v, i, "bad OFFER tokens"); break; } long og = atol(f[4]); if (avail_of(&v->bal, f[2], f[3], i) < og) { snprintf(err, sizeof err, "%s does not hold %ld %s free to offer", f[2], og, f[3]); fail(v, i, err); break; } if (g_noff >= MAXOFF) { fail(v, i, "too many offers"); break; } Off *o = &g_off[g_noff++]; memset(o, 0, sizeof *o); snprintf(o->id, NAMEL, "%s", f[1]); snprintf(o->maker, NAMEL, "%s", f[2]); snprintf(o->give, sizeof o->give, "%s", f[3]); snprintf(o->get, sizeof o->get, "%s", f[5]); o->orig = og; o->left = og; o->getamt = atol(f[6]); o->expires = (long)i + C.offer_ttl; o->open = 1; }
            else if (!strcmp(f[0], "ACCEPT")) { if (!S->on) { fail(v, i, "token rows need a signed chain"); break; } Off *o = off_of(f[1]); if (k != 6 || !o || !o->open) { snprintf(err, sizeof err, "no open offer %s", f[1]); fail(v, i, err); break; } if (i > o->expires) { snprintf(err, sizeof err, "offer %s has expired", f[1]); fail(v, i, err); break; } if (!whole_pos(f[3], 15) || atol(f[3]) > o->left) { fail(v, i, "bad fill amount"); break; } if (!strcmp(f[2], o->maker)) { fail(v, i, "you cannot fill your own offer"); break; } long fa = atol(f[3]), num = fa * o->getamt; if (num % o->orig != 0) { fail(v, i, "fill does not divide evenly"); break; } long cost = num / o->orig; if (avail_of(&v->bal, f[2], o->get, i) < cost) { snprintf(err, sizeof err, "%s lacks %ld %s", f[2], cost, o->get); fail(v, i, err); break; } move_of(&v->bal, o->get, f[2], -cost); move_of(&v->bal, o->get, o->maker, cost); move_of(&v->bal, o->give, o->maker, -fa); move_of(&v->bal, o->give, f[2], fa); o->left -= fa; if (o->left == 0) o->open = 0; }
            else if (!strcmp(f[0], "CANCEL")) { if (!S->on) { fail(v, i, "token rows need a signed chain"); break; } Off *o = off_of(f[1]); if (k != 4 || !o || !o->open || strcmp(o->maker, f[2])) { snprintf(err, sizeof err, "no open offer of yours with id %s", f[1]); fail(v, i, err); break; } o->open = 0; }
            else if (!is_verb(f[0])) { snprintf(err, sizeof err, "unknown row %s", f[0]); fail(v, i, err); break; }
            else { char wb[160]; if (S->on && !strcmp(f[0], "PET") && k == 5 && ok_pet_id(f[1]) && f[1][0] != '_' && key_find(S, f[1]) >= 0) { fail(v, i, "name already used"); break; }
                g_blk = i; const char *rs = ranch_row(&v->bal, &v->pets, (Arenas *)v->ar, f, k, wb); if (rs) { fail(v, i, rs); break; } } }
        for (int j = 0; j < nr; j++) { free(rows[j]); }
        free(rows); if (!v->ok) break;
        settle_auctions(&v->bal, &v->pets, i);
        long r = reward(i); if (minted + r > C.supply) r = C.supply - minted; minted += r; W *m = wal(&v->bal, b->miner); if (m) m->bal += r; v->work += pow(16, C.zeros); }
    if (v->ok) { v->height = n; if (n) snprintf(v->tip, 72, "%s", bl[n - 1].hash); }
}

static int do_mine(const char *file, const char *miner, long ts, char **rows, int nr, long *idx_out, long *tries_out) {
    size_t n; char *t = slurp(file, &n); if (!t) { t = strdup(""); } char *copy = strdup(t); Blk *bl; char err[160]; long nb = parse(copy, &bl, err, sizeof err); if (nb < 0) return 1;
    char prev[72]; snprintf(prev, 72, "%s", nb ? bl[nb - 1].hash : ZERO); char txl[16384] = ""; for (int i = 0; i < nr; i++) { if (i) strcat(txl, ";"); strncat(txl, rows[i], sizeof txl - strlen(txl) - 1); }
    char pre[17000], h[65]; long nonce; for (nonce = 0; nonce < 4000000; nonce++) { snprintf(pre, sizeof pre, "%ld|%s|%ld|%s", nb, prev, nonce, txl); sha_hex(pre, h); if (meets(h, C.zeros)) break; }
    if (nonce >= 4000000) return 1;
    char line[18000]; snprintf(line, sizeof line, "BLOCK|%ld|%s|%ld|%s|%ld|%s|%s\n", nb, prev, nonce, h, ts, miner, txl);
    char *nt = malloc(strlen(t) + strlen(line) + 1); strcpy(nt, t); strcat(nt, line); Ver v; verify(nt, &v); if (!v.ok) { snprintf(err, sizeof err, "%s", v.why); fprintf(stderr, "refused: %s\n", err); return 1; }
    FILE *f = fopen(file, "a"); if (!f) return 1; fputs(line, f); fclose(f); *idx_out = nb; *tries_out = nonce + 1; return 0; }

/* ---- DESK: project the verified chain onto an rpg-edit page (the tear-on book). Same page files as @.apps/hai-pal: map.txt cells.txt events.txt extrusion.pdl skin.txt cells.marker cells.rgba.
 * ranch: 14x10 (12x8 ranch + a rock border), arena: 26x24 (24x22 floor + border). Read-only projection: safe to delete, rewritten byte for byte from the ledger. ---- */
#include <sys/stat.h>
static void spec_rgb(int s, int *r, int *g, int *b) { static const int T[10][3] = { { 230, 80, 40 }, { 60, 130, 230 }, { 150, 110, 60 }, { 150, 220, 200 }, { 250, 230, 120 }, { 110, 70, 150 }, { 240, 220, 50 }, { 170, 220, 250 }, { 120, 90, 220 }, { 250, 200, 230 } }; *r = T[s % 10][0]; *g = T[s % 10][1]; *b = T[s % 10][2]; }
static int put_file(const char *dir, const char *name, const char *text) { char p[4200]; snprintf(p, sizeof p, "%s/%s", dir, name); FILE *f = fopen(p, "w"); if (!f) return 1; fputs(text, f); fclose(f); return 0; }
static int desk_write(Ver *v, const char *page, const char *dir, const char *atlas) {
    int ranch = !strcmp(page, "ranch"), arena = !strcmp(page, "arena"); if (!ranch && !arena) return 2; int W = ranch ? 14 : 26, H = ranch ? 10 : 24; mkdir(dir, 0755);
    static char buf[40000]; size_t n = 0; n += (size_t)snprintf(buf + n, sizeof buf - n, "width=%d\nheight=%d\ntile_px=24\natlas_cols=16\natlas_tiles=43\nrock_slot=36\ncells\n", W, H);
    for (int y = 0; y < H; y++) { for (int x = 0; x < W; x++) { const char *c; int ix = x - 1, iy = y - 1; if (x == 0 || y == 0 || x == W - 1 || y == H - 1) c = "36,0,2"; else if (ranch) c = (ix == 1 && iy == 1) ? "33,0,2" : (ix == 10 && iy == 1) ? "24,0,2" : "1,0,1"; else c = ((x + y) % 2) ? "39,0,1" : "42,0,1"; n += (size_t)snprintf(buf + n, sizeof buf - n, "%s%s", c, x + 1 < W ? " " : "\n"); } }
    if (put_file(dir, "cells.txt", buf)) return 1;
    n = 0; for (int y = 0; y < H; y++) { for (int x = 0; x < W; x++) buf[n++] = '.'; buf[n++] = '\n'; } buf[n] = 0; if (put_file(dir, "map.txt", buf)) return 1;
    n = 0; int ne = 0; int r, g, b;
    if (ranch) { for (int i = 0; i < v->pets.n; i++) { Pet *p = &v->pets.p[i]; if (p->frozen) continue; spec_rgb(p->spec, &r, &g, &b); char L = p->name[0] >= 'a' && p->name[0] <= 'z' ? (char)(p->name[0] - 32) : p->name[0]; n += (size_t)snprintf(buf + n, sizeof buf - n, "%d %d %d %d %d People1 %d 2 1 %c\n", p->x + 1, p->y + 1, r, g, b, p->spec % 8, L); ne++; } }
    else { Arenas *AR = (Arenas *)v->ar; int found = -1, lastopen = -1, lastany = -1; for (int i = 0; i < AR->n; i++) { if (AR->a[i].nm > 0) lastany = i; if (AR->a[i].open && AR->a[i].nm > 0) lastopen = i; } found = lastopen >= 0 ? lastopen : lastany >= 0 ? lastany : AR->n - 1; /* an arena with fighters beats an empty one */
        static const int SP1[2][2] = { { 3, 11 }, { 20, 11 } }, SP2[4][2] = { { 3, 6 }, { 20, 6 }, { 3, 16 }, { 20, 16 } }, SPF[8][2] = { { 3, 3 }, { 12, 2 }, { 20, 3 }, { 21, 11 }, { 20, 19 }, { 12, 20 }, { 3, 19 }, { 2, 11 } };
        if (found >= 0) { Arena *a = &AR->a[found]; for (int j = 0; j < a->nm; j++) { int cx = !strcmp(a->mode, "1v1") ? SP1[j % 2][0] : !strcmp(a->mode, "2v2") ? SP2[j % 4][0] : SPF[j % 8][0], cy = !strcmp(a->mode, "1v1") ? SP1[j % 2][1] : !strcmp(a->mode, "2v2") ? SP2[j % 4][1] : SPF[j % 8][1]; AMem *m = &a->m[j];
                if (m->ai) { r = g = b = 150; n += (size_t)snprintf(buf + n, sizeof buf - n, "%d %d %d %d %d People1 %d 2 1 *\n", cx + 1, cy + 1, r, g, b, (j + 3) % 8); }
                else { Pet *p = pet_of(&v->pets, m->name); int sp = p ? p->spec : 0; spec_rgb(sp, &r, &g, &b); char L = m->name[0] >= 'a' && m->name[0] <= 'z' ? (char)(m->name[0] - 32) : m->name[0]; n += (size_t)snprintf(buf + n, sizeof buf - n, "%d %d %d %d %d People1 %d 2 1 %c\n", cx + 1, cy + 1, r, g, b, sp % 8, L); } ne++; } } }
    buf[n] = 0; if (put_file(dir, "events.txt", buf)) return 1;
    snprintf(buf, sizeof buf, "SECTION      | KEY                | VALUE\n----------------------------------------------------------------------\nMETA         | map_id             | tear-on\nMETA         | desk_id            | %s\nMETA         | note               | a page of tear-on drawn from its chain by tear_chain_op desk\n", page); if (put_file(dir, "extrusion.pdl", buf)) return 1;
    if (put_file(dir, "skin.txt", "rmmv\n")) return 1;
    if (atlas && atlas[0]) { FILE *a = fopen(atlas, "rb"); if (a) { char p[4200]; snprintf(p, sizeof p, "%s/cells.rgba", dir); FILE *o = fopen(p, "wb"); if (o) { char cb[8192]; size_t k; while ((k = fread(cb, 1, sizeof cb, a)) > 0) fwrite(cb, 1, k, o); fclose(o); } fclose(a); } }
    /* RELOAD STAMP. The board engine reloads a page when the SIZE of cells.marker changes (bv_render_3d.c, owner standard 2026-10-25), never for rewritten files: a constant marker was why pets never moved on screen until a page switch (seen live 2026-11-24). The exporter grows it by one byte AFTER cells.rgba is written; capped at 4000 bytes (wraps to 1: any change of size reloads). */
    { char mp[4200]; snprintf(mp, sizeof mp, "%s/cells.marker", dir); struct stat ms; long old = stat(mp, &ms) == 0 ? (long)ms.st_size : 0; long nw = (old % 4000) + 1; char mb[4001]; memset(mb, '1', (size_t)nw); mb[nw] = 0; if (put_file(dir, "cells.marker", mb)) return 1; }
    printf("DESK page=%s w=%d h=%d entities=%d\n", page, W, H, ne); return 0; }
static int ok_id(const char *s) { size_t l = strlen(s); if (!l || l >= NAMEL) return 0; for (; *s; s++) if (!(isalnum((unsigned char)*s) || *s == '_' || *s == '-')) return 0; return 1; }

int main(int argc, char **argv) {
    char *av[64]; int ac = 0; for (int i = 1; i < argc && ac < 64; i++) { if (!strcmp(argv[i], "--zeros") && i + 1 < argc) { C.zeros = atoi(argv[++i]); continue; } if (!strcmp(argv[i], "--initial") && i + 1 < argc) { C.initial = atol(argv[++i]); continue; } if (!strcmp(argv[i], "--offer-ttl") && i + 1 < argc) { C.offer_ttl = atol(argv[++i]); continue; } av[ac++] = argv[i]; }
    if (ac < 2) { fprintf(stderr, "usage: tear_chain_op verify|balance|mine|apply|merge|messages|tail <file> ...\n"); return 2; }
    const char *cmd = av[0], *file = av[1]; size_t n; Ver v;
    if (!strcmp(cmd, "verify") || !strcmp(cmd, "tokens") || !strcmp(cmd, "balance") || !strcmp(cmd, "messages") || !strcmp(cmd, "tail") || !strcmp(cmd, "pets") || !strcmp(cmd, "arenas") || !strcmp(cmd, "auctions") || !strcmp(cmd, "desk") || !strcmp(cmd, "wopts") || !strcmp(cmd, "wordstate")) {
        char *t = slurp(file, &n); if (!t) t = strdup(""); char *keep = strdup(t); verify(t, &v);
        if (!strcmp(cmd, "verify")) { if (v.ok) { printf("OK height=%ld tip=%s work=%.0f\n", v.height, v.tip, v.work); return 0; } printf("BAD at=%ld why=%s\n", v.at, v.why); return 1; }
        if (!v.ok) { printf("BAD at=%ld why=%s\n", v.at, v.why); return 1; }
        if (!strcmp(cmd, "pets")) { for (int i = 0; i < v.pets.n; i++) { Pet *q = &v.pets.p[i]; W *pw = wal(&v.bal, q->name); printf("%s|%s|%s|%d/%d|%d|%d,%d|%d %d %d %d %d %d|%d/%d|%d|%ld|%s|%d|%d|%d-%d|%d/%d|%ld|%d %d %d\n", q->name, q->owner, SPEC[q->spec], q->age, q->life, q->fat, q->x, q->y, q->stats[0], q->stats[1], q->stats[2], q->stats[3], q->stats[4], q->stats[5], q->wins, q->cups, q->best, q->price, q->payee, q->frozen, q->retired, q->pvpW, q->pvpL, q->gym, q->barn, pw ? pw->bal : 0, q->items[0], q->items[1], q->items[2]); } return 0; }
        if (!strcmp(cmd, "wopts")) { for (int i = 0; i < v.pets.n; i++) { Pet *q = &v.pets.p[i]; printf("%s|%d|%d|%d\n", q->name, q->cap, q->reserve, q->nosale ? 0 : 1); } return 0; }
        if (!strcmp(cmd, "desk")) { if (ac < 4) { fprintf(stderr, "usage: desk <chain> <ranch|arena> <desk_dir> [atlas.rgba]\n"); return 2; } int rc = desk_write(&v, av[2], av[3], ac > 4 ? av[4] : NULL); if (rc) fprintf(stderr, "desk: could not write %s (does its parent folder exist, is the page ranch or arena?)\n", av[3]); return rc; }
        if (!strcmp(cmd, "arenas")) { Arenas *AR = (Arenas *)v.ar; for (int i = 0; i < AR->n; i++) { Arena *a = &AR->a[i]; printf("%s|%s|%s|%d|%ld|", a->id, a->mode, a->owner, a->open, a->pot); for (int j = 0; j < a->nm; j++) printf("%s%s", j ? "," : "", a->m[j].name); printf("|"); for (int j = 0; j < a->nw; j++) printf("%s%s", j ? "," : "", a->win[j]); printf("|"); for (int j = 0; j < a->ns; j++) printf("%s%d", j ? "," : "", a->sc[j]); printf("|"); int fw = 0; for (int j = 0; j < a->nm; j++) if (!a->m[j].ai) { Pet *pp = pet_of(&v.pets, a->m[j].name); if (pp) { printf("%s%s:%d-%d", fw++ ? "," : "", pp->name, pp->arenaW, pp->arenaL); } } printf("\n"); } return 0; }
        if (!strcmp(cmd, "auctions")) { for (int i = 0; i < g_auc.n; i++) { Auc *a = &g_auc.a[i]; printf("%s|%s|%d|%ld|%s|%d|%s\n", a->id, a->pet, a->open, a->hi, a->hipet, a->bids, a->result); } return 0; }
        if (!strcmp(cmd, "tokens")) { for (int t = 0; t < g_ntok; t++) { Tok *q = &g_tok[t]; printf("TOKEN|%s|%s|%ld|%ld\n", q->sym, q->issuer, q->cap, q->minted); for (int h = 0; h < q->n; h++) printf("HOLD|%s|%s|%ld\n", q->sym, q->h[h].name, q->h[h].amt); } for (int o = 0; o < g_noff; o++) if (g_off[o].open && (long)v.height - 1 <= g_off[o].expires) printf("OFFER|%s|%s|%s|%ld|%s|%ld|%ld\n", g_off[o].id, g_off[o].maker, g_off[o].give, g_off[o].left, g_off[o].get, g_off[o].getamt, g_off[o].orig); return 0; }
        if (!strcmp(cmd, "balance")) { if (ac < 3) return 2; W *w = wal(&v.bal, av[2]); printf("%ld\n", w ? w->bal : 0); return 0; }
        if (!strcmp(cmd, "wordstate")) { for (int i = 0; i < v.pets.n; i++) { Pet *q = &v.pets.p[i]; int ord[40]; for (int j = 0; j < q->nwd; j++) ord[j] = j; for (int x = 1; x < q->nwd; x++) { int tt = ord[x], y = x - 1; while (y >= 0 && strcmp(q->wd[tt], q->wd[ord[y]]) < 0) { ord[y + 1] = ord[y]; y--; } ord[y + 1] = tt; }
            printf("%s|%d|%d-%d|", q->name, q->welo, q->wW, q->wL); for (int j = 0; j < q->nwd; j++) printf("%s%s:%d", j ? "," : "", q->wd[ord[j]], q->ww[ord[j]]); printf("\n"); } return 0; }
        if (!strcmp(cmd, "messages")) { if (ac < 3) return 2; for (int i = 0; i < v.nm; i++) if (!strcmp(av[2], "*") || !strcmp(av[2], v.mc[i])) printf("%s\t%s\n", v.mf[i], v.mt[i]); return 0; }
        long want = ac > 2 ? atol(av[2]) : 10; Blk *bl; char err[160]; long nb = parse(keep, &bl, err, sizeof err); for (long i = nb > want ? nb - want : 0; i < nb; i++) printf("#%ld %.10s %s %.80s\n", bl[i].index, bl[i].hash, bl[i].miner, bl[i].txl); return 0; }
    if (!strcmp(cmd, "mine")) { if (ac < 4 || !ok_id(av[2])) return 2; long idx, tries; if (do_mine(file, av[2], atol(av[3]), av + 4, ac - 4, &idx, &tries)) { printf("REFUSED\n"); return 1; } printf("MINED index=%ld tries=%ld\n", idx, tries); return 0; }
    if (!strcmp(cmd, "apply")) { if (ac < 5 || !ok_id(av[2])) return 2; size_t rn; char *rt = slurp(av[4], &rn); if (!rt) return 2; char *good[20]; int ng = 0, nbad = 0; long ts = atol(av[3]), idx, tries;
        char *tmpf = strdup("/tmp/tear_chain_apply.XXXXXX"); int fd = mkstemp(tmpf); if (fd < 0) return 2; close(fd);
        for (char *p = rt; *p;) { char *e = strchr(p, '\n'); if (e) *e = 0; while (isspace((unsigned char)*p)) p++; size_t l = strlen(p); while (l && isspace((unsigned char)p[l - 1])) p[--l] = 0;
            if (ng + nbad < 20 && l) { int okrow = (!strncmp(p, "TX|", 3) || !strncmp(p, "MSG|", 4) || !strncmp(p, "FAUCET|", 7) || !strncmp(p, "SIGNED|", 7)) && l <= 700 && !strchr(p, ';');
                if (!okrow) nbad++; else { size_t cn; char *cur = slurp(file, &cn); FILE *f = fopen(tmpf, "w"); if (cur) fputs(cur, f); fclose(f); char *rows[21]; for (int i = 0; i < ng; i++) rows[i] = good[i]; rows[ng] = p;
                    if (do_mine(tmpf, av[2], ts, rows, ng + 1, &idx, &tries)) nbad++; else good[ng++] = p; } }
            if (!e) { break; }
        p = e + 1; }
        remove(tmpf); int mined = 0; if (ng) { if (!do_mine(file, av[2], ts, good, ng, &idx, &tries)) mined = 1; }
        printf("APPLIED accepted=%d rejected=%d mined=%d\n", ng, nbad, mined); return 0; }
    if (!strcmp(cmd, "merge")) { if (ac < 4) return 2; size_t na, nb2; char *a = slurp(file, &na); if (!a) a = strdup(""); char *b = slurp(av[2], &nb2); if (!b) b = strdup(""); char *ak = strdup(a), *bk = strdup(b); Ver va, vb; verify(a, &va); verify(b, &vb);
        const char *win, *why; if (!va.ok && !vb.ok) { printf("REFUSED neither copy verifies\n"); return 1; } if (!vb.ok) { win = "a"; why = "b rejected"; } else if (!va.ok) { win = "b"; why = "a rejected"; } else if (va.height > 0 && va.on && !vb.on) { win = "a"; why = "b rejected: an unsigned chain can never replace a signed one"; } else if (va.height > 0 && va.on && vb.height > 0 && strcmp(va.cid, vb.cid)) { win = "a"; why = "b rejected: a different world (other block 0)"; } else if (va.height > 0 && !va.on && vb.on) { win = "b"; why = "a signed chain replaces an unsigned save (keep the old text yourself)"; } else if (vb.work > va.work) { win = "b"; why = "more work"; } else { win = "a"; why = va.work == vb.work ? "tie keeps a" : "more work"; }
        FILE *f = fopen(av[3], "w"); if (!f) return 1; fputs(*win == 'a' ? ak : bk, f); fclose(f); printf("MERGE winner=%s reason=%s\n", win, why); return 0; }
    fprintf(stderr, "unknown command %s\n", cmd); return 2; }
