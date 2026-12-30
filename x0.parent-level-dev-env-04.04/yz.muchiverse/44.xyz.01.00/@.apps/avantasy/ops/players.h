/* players.h - several players in one world, part of avantasy_op. One shared ledger of "@name command" rows; each player keeps their own army, purse, day and favour;
 * what is shared is the foes (one felled is felled for all), the chests, and the contracts between players. Who may write a row is decided outside (avantasy_chain_op signs them). */
static __typeof__(S) PS[MAXP];
static void switch_to(int j) { if (j == cur) return; PS[cur] = S; S = PS[j]; cur = j; }
#define NAME_OK "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-"   /* a name is written into a ledger row: nothing that could end it */
static int player_no(const char *name) { for (int i = 0; i < G.players; i++) if (!strcmp(G.name[i], name)) return i; return -1; }
/* a land title has one holder in the whole world */
static int title_elsewhere(int row) { for (int i = 0; i < G.players; i++) if (i != cur && PS[i].title[row]) return 1; return 0; }
/* the foes and chests are one for all */
static void share_world(void) { for (int i = 0; i < G.players; i++) if (i != cur) { memcpy(PS[i].foe, S.foe, sizeof S.foe); memcpy(PS[i].opened, S.opened, sizeof S.opened); } }
static int join(const char *name) {
    int j = player_no(name); if (j >= 0) return j;
    if (G.players >= MAXP || !*name || strlen(name) >= sizeof G.name[0] || name[strspn(name, NAME_OK)]) return -1;
    static __typeof__(S) world; world = S; int had = G.players;
    if (had) PS[cur] = S;
    j = G.players++; strcpy(G.name[j], name); cur = j; start();
    if (had) { memcpy(S.foe, world.foe, sizeof S.foe); memcpy(S.opened, world.opened, sizeof S.opened); }
    PS[j] = S; return j; }
