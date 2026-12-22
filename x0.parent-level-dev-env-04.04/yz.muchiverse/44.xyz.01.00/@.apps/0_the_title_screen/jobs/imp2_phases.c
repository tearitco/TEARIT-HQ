/* doom_hangar_op - the E1M1 hangar play: walk, one pistol, one imp, death, exit.
 *
 *   doom_hangar_op <house> move <N|E|S|W>     a full turn: one cell, then the three monster phases (refused: exit 3, nothing written)
 *   doom_hangar_op <house> shoot <N|E|S|W>    a full turn: one pistol shot along the real map cells, then the three phases
 *   doom_hangar_op <house> fire               a full turn: a shot along the facing (the last move, else RULE start_facing)
 *   doom_hangar_op <house> player move <N|E|S|W> | player shoot <N|E|S|W> | player fire
 *                                             the player's action ALONE (the move and fire pages, D196); no monster phase
 *   doom_hangar_op <house> phase <sight|attack|chase>
 *                                             one monster behaviour for every monster in data order (the mon_* pages, D196)
 *   doom_hangar_op <house> next               the exit led to the NEXT desk (D197): one IN | level row, refused unless status is complete
 *   doom_hangar_op <house> project            replay the play ledger, rebuild play_state.txt
 *   doom_hangar_op <house> status             replay the play ledger, print the state
 *
 * The three phases are the monster behaviours: sight (idle -> chase when the player is in RULE imp_sight with an open line),
 * attack (a chasing monster next to the player hits for its damage), chase (a chasing monster not next to the player steps once).
 * A monster that woke in this action does not attack or step in it. Every phase is one IN | phase row in the ledger (D196).
 *
 * One authority per fact:
 *   start facts  <book>/ledger.txt        START | desk | e1m1_hangar, RESET | hp | n, RESET | ammo | n
 *                                         (written by doom_start_op start; read here, never written here)
 *   spawn        <desk>/START.txt         x=, y= (the spawn event; the player is placed by doom_start's START row)
 *   map          <desk>/map.txt           one char per cell; glyphs in RULE solid block
 *   rules        @.apps/doom/hangar/rules.pdl   RULE | key | value (solid, desk, numbers), MONSTER | id | x | y | hp | state [| damage], EXIT | x | y
 *   play ledger  <desk>/play.txt          LEDGER: IN | move|shoot | dir rows (the inputs) and the rows each input causes
 *   projection   <desk>/play_state.txt    PROJECTION: rebuilt from the play ledger, never read back
 *
 * The replay regenerates the WHOLE play ledger from its IN rows with the same code that plays a turn. The file must equal that text
 * line for line: a hand edit, a forged result, or an illegal input appended by hand is refused (exit 4) and nothing is written.
 * A verb appends only the new suffix. Exit: 0 ok; 2 usage; 3 refused by a rule (nothing written); 4 ledger, rules, map or start
 * refused; 9 IO.
/* 2026-12-01 (D196, roadmap step 4): the monster behaviours are three PHASES, each one ledger input (IN | phase | <name>) and one
 * event page (mon_sight, mon_attack, mon_chase). Each phase runs over the monsters in data order. The old single loop is the same
 * decisions: a monster's sight and its adjacency depend only on its own cell and the player's cell, and the moves of others only
 * block cells, so the order of the three phases gives the same rows, except for one case the split changes on purpose: a monster
 * that WOKE this action does not attack or step in it (w->woke), as before.
 * Every phase is a no-op once the player is dead (no rows, no refusal). */
static void phase_sight(World *w) {
    if (w->status != ST_ALIVE) return;
    for (int i = 0; i < w->nmon; i++) {
        Mon *m = &w->mons[i];
        int seen;
        if (m->state != MS_IDLE) continue;
        seen = cheb(m->x, m->y, w->px, w->py) <= R.rv[R_IMP_SIGHT] && los(m->x, m->y, w->px, w->py);
#ifdef DH_MUT_NO_SIGHT
        seen = 1;
#endif
        if (seen) { m->state = MS_CHASE; w->woke |= 1u << i; emit("MON | %s | chase | %d | %d", m->id, m->x, m->y); }
    }
}

static void phase_attack(World *w) {
    if (w->status != ST_ALIVE) return;
    for (int i = 0; i < w->nmon; i++) {
        Mon *m = &w->mons[i];
        int before;
        if (m->state != MS_CHASE || (w->woke >> i & 1u)) continue;
        {
            int melee = R.rv[R_IMP_ATTACK_RANGE];
            int reach = m->range > 0 ? m->range : melee;
            int dist = abs(w->px - m->x) + abs(w->py - m->y);
            if (dist > reach) continue;
            if (dist > melee) {
                if (!los(m->x, m->y, w->px, w->py)) continue;
                w->bolted |= 1u << i;
                emit("BOLT | %s | %d | %d", m->id, m->x, m->y);
            }
        }
        /* a monster's own damage (MONSTER row field 7); the RULE is the default for a row without it */
        before = w->hp;
        {
            int dmg, absorb = 0;
#ifdef DH_MUT_NO_MON_DAMAGE
            dmg = R.rv[R_IMP_DAMAGE];
#else
            dmg = m->damage ? m->damage : R.rv[R_IMP_DAMAGE];
#endif
            if (w->armor > 0) {
                absorb = dmg / R.armor_div;
                if (absorb > w->armor) absorb = w->armor;
                if (absorb > dmg) absorb = dmg;
                w->armor -= absorb;
            }
            w->hp -= dmg - absorb;
        }
        if (w->hp < 0) w->hp = 0;
        emit("HURT | player | %d | %d | %s", before, w->hp, m->id);
#ifndef DH_MUT_NO_DEATH
        if (w->hp == 0) { w->status = ST_DEAD; emit("DEAD | player | %s", m->id); return; }
#endif
    }
}

static void phase_chase(World *w) {
    if (w->status != ST_ALIVE) return;
    for (int i = 0; i < w->nmon; i++) {
        Mon *m = &w->mons[i];
        int dx, dy, sx, sy, moved = 0;
        if (m->state != MS_CHASE || (w->woke >> i & 1u) || (w->bolted >> i & 1u)) continue;
        if (abs(w->px - m->x) + abs(w->py - m->y) <= R.rv[R_IMP_ATTACK_RANGE]) continue;   /* adjacent: attack phase owns it */
        dx = w->px - m->x; dy = w->py - m->y;
        sx = dx > 0 ? 1 : (dx < 0 ? -1 : 0);
        sy = dy > 0 ? 1 : (dy < 0 ? -1 : 0);
        for (int pass = 0; pass < 2 && !moved; pass++) {
            int stepx = pass == 0 ? sx : 0, stepy = pass == 0 ? 0 : sy;
            int tx, ty;
            if (abs(dx) < abs(dy)) { stepx = pass == 0 ? 0 : sx; stepy = pass == 0 ? sy : 0; }
            tx = m->x + stepx; ty = m->y + stepy;
            if ((stepx || stepy) && !cell_solid(tx, ty) && !(tx == w->px && ty == w->py) && mon_at(w, tx, ty) < 0) {
                m->x = tx; m->y = ty; moved = 1;
            }
        }
        if (moved) emit("MON | %s | chase | %d | %d", m->id, m->x, m->y);
    }
}
