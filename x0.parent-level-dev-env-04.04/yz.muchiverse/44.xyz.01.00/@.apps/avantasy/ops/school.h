/* school.h - army jobs and how they are learned, part of avantasy_op (included, one replay, one authority). Jobs, books, teachers and exams are rows in
 * school.pdl; each book's title and text is an ITEM and each job's description a SKILL in RPG Maker database form (army_books.pdl, army_skills.pdl).
 * A soldier learns a job level by reading that level's book, then taking lessons from a teacher, then sitting an exam. With no rows all of it is off.
 * ARMYJOB: a=id b=name c=effect (ration|heal|gear|ambush|supply|teach) d=percent per level at full cover e=soldiers one holder covers f=words.
 * BOOK: a=id b=job c=level d=days of reading e=days of lessons f=found by (ruin|chest|deed|trade) g=the room, deed or faction h=price i=title.
 * TEACHER: a=id b=name c=room d=jobs, comma separated e=highest level f=gold a day g=skill added to the exam.
 * EXAM: a=grade b=least score c=percent of the job's strength. Rows go from the highest grade down. */
static int school_on(void) { return find("RULE", "exam_base") != NULL; }
static Row *nth_of(const char *k, int n) { for (int i = 0; i < nw; i++) if (is(&W[i], k) && !n--) return &W[i]; return NULL; }
static int number_of(const Row *r, int cap) { int k = 0; for (int i = 0; i < nw && &W[i] != r; i++) k += is(&W[i], r->k); if (k >= cap) { fprintf(stderr, "too many %s rows\n", r->k); exit(2); } return k; }
/* a field of a database block: the KEY row that follows the block's name row */
static const char *db_field(const char *kind, const char *name, const char *key) { int in = 0; for (int i = 0; i < nw; i++) if (is(&W[i], kind)) {
        if (!strcmp(W[i].a, "id")) in = 0;
        else if (!strcmp(W[i].a, "name")) in = !strcmp(W[i].b, name);
        else if (in && !strcmp(W[i].a, key)) return W[i].b; }
    return ""; }
static int file_troops(void) { int v = 0; for (int i = 0; i < nw; i++) if (standing(&W[i]) && atoi(rank_of(&W[i])->c) == 1) v += S.n[i]; return v; }
static int skilled(int j) { int v = 0; for (int l = 0; l < 2; l++) for (int g = 0; g < 3; g++) v += S.jh[j][l][g]; return v; }
static int in_class(void) { int v = 0; for (int c = 0; c < SEATS; c++) v += S.course[c].job && S.course[c].level == 1; return v; }
static int skilled_all(void) { int v = 0; for (int j = 0; j < JOBS; j++) v += skilled(j); return v; }
/* a job's strength now: the best holders cover the army first; percent * covered share * level * exam grade */
static int job_power(const char *effect) { if (!school_on() || !S.race) return 0; int total = 0, need = S.troops;
    for (int n = 0; nth_of("ARMYJOB", n); n++) { const Row *jr = nth_of("ARMYJOB", n); if (strcmp(jr->c, effect)) continue;
        int left = need, sum = 0, serves = atoi(jr->e);
        for (int l = 1; l >= 0; l--) for (int g = 2; g >= 0; g--) { int cover = S.jh[n][l][g] * serves; if (cover > left) cover = left; if (cover <= 0) continue; left -= cover;
            const Row *ex = nth_of("EXAM", 2 - g); sum += cover * (l + 1) * atoi(ex ? ex->c : "100"); }
        if (need > 0) total += atoi(jr->d) * sum / need / 100; }
    int most = opt("job_cap", 60); return total > most ? most : total; }
/* when soldiers fall, the trades fall with them: there can be no more holders than rank and file; the least taught are lost first */
static void school_trim(void) { int over = skilled_all() - file_troops() - away();
    for (int l = 0; l < 2 && over > 0; l++) for (int g = 0; g < 3 && over > 0; g++) for (int j = JOBS - 1; j >= 0 && over > 0; j--) while (S.jh[j][l][g] && over > 0) { S.jh[j][l][g]--; over--; } }
static int book_found(const Row *b) { int k = number_of(b, BOOKS); if (S.book[k]) return 1;
    if (!strcmp(b->f, "chest")) { Row *c = find("CHEST", b->g); return c && S.opened[c - W]; }
    if (!strcmp(b->f, "deed")) { Row *d = find("DEED", b->g); return d && S.done[d - W]; }
    return 0; }
static Row *book_of(const char *job, int level) { for (int i = 0; i < nw; i++) if (is(&W[i], "BOOK") && !strcmp(W[i].b, job) && atoi(W[i].c) == level) return &W[i]; return NULL; }
static int teaches(const Row *t, const char *job, int level) { char list[220], want[80]; snprintf(list, sizeof list, ",%s,", t->d); snprintf(want, sizeof want, ",%.70s,", job); return atoi(t->e) >= level && strstr(list, want) != NULL; }
/* who can take a new class in this job and level: an engaged master (their row + 1), or one of your own holders who has the Teacher job (-1); 0 none */
static int teacher_for(int j, const char *job, int level) {
    for (int i = 0; i < nw; i++) if (is(&W[i], "TEACHER") && S.engaged[number_of(&W[i], TEACHERS)] && teaches(&W[i], job, level)) { int busy = 0; for (int c = 0; c < SEATS; c++) busy += S.course[c].job && S.course[c].teacher == i + 1; if (!busy) return i + 1; }
    int own = 0; for (int n = 0; nth_of("ARMYJOB", n); n++) if (!strcmp(nth_of("ARMYJOB", n)->c, "teach")) own += skilled(n);
    int knows = 0; for (int l = level - 1; l < 2; l++) for (int g = 0; g < 3; g++) knows += S.jh[j][l][g];
    int busy = 0; for (int c = 0; c < SEATS; c++) busy += S.course[c].job && S.course[c].teacher == -1;
    return own > busy && knows ? -1 : 0; }
static int no_course(int say, const char *why) { return no(say, why); }
/* put one soldier into a class */
static int enrol(const char *job, int level, int say) {
    Row *jr = find("ARMYJOB", job); if (!jr) return no_course(say, "no such army job (type school)"); int j = number_of(jr, JOBS);
    if (level < 1 || level > 2) return no_course(say, "a job has two levels");
    Row *b = book_of(job, level); if (!b) return no_course(say, "no book teaches that level");
    if (!book_found(b)) { if (say) printf("REFUSED you have not found the book for it (type books)\n"); return 3; }
    int seat = -1; for (int c = 0; c < SEATS; c++) { if (!S.course[c].job) { if (seat < 0) seat = c; } else if (S.course[c].book == (int)(b - W) + 1) return no_course(say, "there is one copy of that book and someone is reading it"); }
    if (seat < 0) return no_course(say, "every school seat is taken");
    int from = -1; if (level == 1) { if (file_troops() - skilled_all() - in_class() < 1) return no_course(say, "you have no soldier free to learn"); }
    else { for (int g = 2; g >= 0; g--) if (S.jh[j][0][g]) from = g; if (from < 0) return no_course(say, "first pass the level below"); }
    int t = teacher_for(j, job, level); if (!t) return no_course(say, "no free teacher can teach that: engage a master, or train a Teacher of your own");
    int fee = t > 0 ? atoi(W[t - 1].f) : 0; if (S.gold < fee) return no_course(say, "you cannot pay the teacher's day");
    if (level == 2) S.jh[j][0][from]--;
    S.course[seat].job = j + 1; S.course[seat].level = level; S.course[seat].teacher = t; S.course[seat].book = (int)(b - W) + 1; S.course[seat].read = atoi(b->d); S.course[seat].lesson = atoi(b->e); S.course[seat].from = from;
    if (say) printf("ENROLLED a soldier as %s %d: reads %s for %d days, then %d days of lessons with %s\n", jr->b, level, b->i, atoi(b->d), atoi(b->e), t > 0 ? W[t - 1].b : "your own teacher");
    return 0; }
/* idle soldiers take up a job by rule: the first job that does not yet cover the army and can be taught now, one level at a time */
static int idle_enrol(int say) {
    for (int level = 1; level <= 2; level++) for (int n = 0; nth_of("ARMYJOB", n); n++) { const Row *jr = nth_of("ARMYJOB", n); int have = skilled(n), taking = 0, serves = atoi(jr->e);
        for (int c = 0; c < SEATS; c++) taking += S.course[c].job == n + 1;
        if (taking || (level == 1 && serves * have >= S.troops) || (level == 1 && have >= opt("idle_most", 3))) continue;
        static __typeof__(S) keep; keep = S; if (!enrol(jr->a, level, 0)) { S = keep; if (say) printf("IDLE "); return enrol(jr->a, level, say); } S = keep; }
    return 3; }
static unsigned school_roll(int seat) { char t[120]; snprintf(t, sizeof t, "%d|%s|%d|%d|exam", rule("dice_seed"), G.name[cur], seat, S.t / watches() + 1);
    unsigned h = 2166136261u; for (const char *p = t; *p; p++) { h ^= (unsigned char)*p; h *= 16777619u; } h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return h % 100; }
static void school_dawn(int say) { if (!school_on()) return;
    /* the doctor's work: the carried come back, the named mend */
    int heal = job_power("heal"), back = 0; for (int i = 0; i < nw; i++) if (S.hurt[i]) { S.n[i] += S.hurt[i]; back += S.hurt[i]; S.hurt[i] = 0; }
    if (back) { count(); if (say) printf("MENDED %d wounded soldiers are back in the ranks\n", back); }
    for (int i = 0; i < nw; i++) if (heal && S.wound[i]) { S.wound[i] -= heal; if (S.wound[i] < 0) S.wound[i] = 0; }
    school_trim();
    for (int c = 0; c < SEATS; c++) { if (!S.course[c].job) continue; int j = S.course[c].job - 1, l = S.course[c].level - 1, t = S.course[c].teacher; const Row *jr = nth_of("ARMYJOB", j);
        if (S.course[c].read > 0) { if (--S.course[c].read == 0 && say) printf("READ the %s student has finished %s\n", jr->b, W[S.course[c].book - 1].i); continue; }
        if (t > 0) { int fee = atoi(W[t - 1].f); if (S.gold < fee) { if (say) printf("NO LESSON %s is not paid\n", W[t - 1].b); continue; } S.gold -= fee; }
        if (--S.course[c].lesson > 0) continue;
        int score = rule("exam_base") + (t > 0 ? atoi(W[t - 1].g) : rule("exam_own_teacher")) - (S.unfed ? rule("exam_hungry") : 0) + (int)(school_roll(c) * (unsigned)rule("exam_luck") / 100), grade = -1; const Row *ex = NULL;
        for (int e = 0; (ex = nth_of("EXAM", e)); e++) if (score >= atoi(ex->b)) { grade = 2 - e; break; }
        if (grade < 0) { if (l == 1) S.jh[j][0][S.course[c].from]++; if (say) printf("EXAM %s %d: score %d, FAILED\n", jr->b, l + 1, score); }
        else { S.jh[j][l][grade]++; if (say) printf("EXAM %s %d: score %d, %s\n", jr->b, l + 1, score, ex->a); }
        memset(&S.course[c], 0, sizeof S.course[c]); }
    /* no soldier stands idle: study if anything can be taught, else drill */
    if (S.idle_mode != 2) { if (S.idle_mode == 0) idle_enrol(say); int xp = opt("idle_drill_xp", 0); for (int i = 0; i < nw; i++) if (standing(&W[i]) && atoi(rank_of(&W[i])->c) == 1) S.xp[i] += xp; }
}
static void books_show(void) { int any = 0;
    for (int i = 0; i < nw; i++) if (is(&W[i], "BOOK")) { const Row *b = &W[i], *jr = find("ARMYJOB", b->b); any = 1;
        printf("BOOK %s: %s (%s %s) ", b->a, b->i, jr ? jr->b : b->b, b->c);
        if (book_found(b)) printf("in your chest. %s\n", db_field("ITEM", b->i, "description"));
        else if (!strcmp(b->f, "ruin")) { Row *r = find("ROOM", b->g); printf("lost; search the ruins of %s\n", r ? r->b : b->g); }
        else if (!strcmp(b->f, "chest")) { Row *r = find("ROOM", b->g); printf("lost; it lies in a chest in %s\n", r ? r->b : b->g); }
        else if (!strcmp(b->f, "deed")) printf("lost; given for the deed '%s'\n", b->g);
        else printf("for sale: %s, %d gold (buybook %s)\n", b->g, atoi(b->h) * (100 - boon("book")) / 100, b->a); }
    if (!any) puts("No books are known to you."); }
static void school_show(void) { if (!school_on()) { puts("There is no school here."); return; }
    for (int n = 0; nth_of("ARMYJOB", n); n++) { const Row *jr = nth_of("ARMYJOB", n); printf("JOB %s: %s, %s. Trained %d", jr->a, jr->b, db_field("SKILL", jr->b, "description"), skilled(n));
        for (int l = 0; l < 2; l++) for (int g = 0; g < 3; g++) if (S.jh[n][l][g]) printf(" (%d at level %d, %s)", S.jh[n][l][g], l + 1, nth_of("EXAM", 2 - g)->a);
        if (strcmp(jr->c, "teach")) printf(". Now %d%%", job_power(jr->c));
        puts(""); }
    for (int i = 0; i < nw; i++) if (is(&W[i], "TEACHER")) { Row *r = find("ROOM", W[i].c); printf("TEACHER %s: %s in %s, teaches %s to level %s, %s gold a day%s\n", W[i].a, W[i].b, r ? r->b : W[i].c, W[i].d, W[i].e, W[i].f, S.engaged[number_of(&W[i], TEACHERS)] ? " [engaged]" : ""); }
    for (int c = 0; c < SEATS; c++) if (S.course[c].job) printf("CLASS %s %d: %d days of reading, %d of lessons left\n", nth_of("ARMYJOB", S.course[c].job - 1)->b, S.course[c].level, S.course[c].read, S.course[c].lesson);
    printf("IDLE soldiers %s\n", S.idle_mode == 0 ? "study, and drill" : S.idle_mode == 1 ? "drill only" : "rest"); }
/* returns -1 when the command is not one of these */
static int school_act(const char *cmd, const char *arg, int say) {
    if (strcmp(cmd, "study") && strcmp(cmd, "enrol") && strcmp(cmd, "search") && strcmp(cmd, "buybook") && strcmp(cmd, "engage") && strcmp(cmd, "part") && strcmp(cmd, "idle")) return -1;
    if (!school_on()) return no(say, "there is no school here");
    char a[64] = "", b[64] = ""; sscanf(arg, "%63s %63s", a, b);
    if (!strcmp(cmd, "study")) return enrol(a, *b ? atoi(b) : 1, say);
    if (!strcmp(cmd, "enrol")) { if (!idle_enrol(say)) return 0; return no(say, "nothing can be taught now: find a book (books), engage a teacher (school)"); }
    if (!strcmp(cmd, "idle")) { int m = !strcmp(a, "study") ? 0 : !strcmp(a, "drill") ? 1 : !strcmp(a, "rest") ? 2 : -1; if (m < 0) return no(say, "idle study, drill or rest"); S.idle_mode = m; if (say) printf("ORDERED idle soldiers %s\n", a); return 0; }
    if (!strcmp(cmd, "search")) { int got = 0, hidden = 0; for (int i = 0; i < nw; i++) if (is(&W[i], "BOOK") && !strcmp(W[i].f, "ruin") && !strcmp(W[i].g, W[S.room].a) && !S.book[number_of(&W[i], BOOKS)]) hidden++;
        if (!hidden) return no(say, "there is nothing more to find in these ruins");
        if (foe_here()) { if (say) printf("REFUSED %s bars the way\n", foe_here()->b); return 3; }
        if (S.troops <= 0) return no(say, "no soldiers stand with you");
        for (int i = 0; i < nw && !got; i++) if (is(&W[i], "BOOK") && !strcmp(W[i].f, "ruin") && !strcmp(W[i].g, W[S.room].a) && !S.book[number_of(&W[i], BOOKS)]) { S.book[number_of(&W[i], BOOKS)] = 1; got = 1; if (say) printf("FOUND %s in the ruins. %s\n", W[i].i, db_field("ITEM", W[i].i, "description")); }
        pass(cmd, say); return 0; }
    if (!strcmp(cmd, "buybook")) { Row *bk = find("BOOK", a); if (!bk || strcmp(bk->f, "trade")) return no(say, "no such book is for sale (type books)");
        if (book_found(bk)) return no(say, "you already have it");
        if (standing_with(bk->g) < 0) return no(say, "they will not sell to one they think ill of");
        int cost = atoi(bk->h) * (100 - boon("book")) / 100; if (S.gold < cost) return no(say, "not enough gold"); S.gold -= cost; S.book[number_of(bk, BOOKS)] = 1; if (say) printf("BOUGHT %s for %d gold\n", bk->i, cost); return 0; }
    Row *t = find("TEACHER", a); if (!t) return no(say, "no such teacher (type school)"); int k = number_of(t, TEACHERS);
    if (!strcmp(cmd, "part")) { if (!S.engaged[k]) return no(say, "they are not in your service"); for (int c = 0; c < SEATS; c++) if (S.course[c].job && S.course[c].teacher == (int)(t - W) + 1) return no(say, "their class is not finished"); S.engaged[k] = 0; if (say) printf("PARTED from %s\n", t->b); return 0; }
    if (S.engaged[k]) return no(say, "they already teach for you");
    if (strcmp(W[S.room].a, t->c)) { if (say) printf("REFUSED %s is to be found in %s\n", t->b, find("ROOM", t->c)->b); return 3; }
    if (foe_here()) { if (say) printf("REFUSED %s bars the way\n", foe_here()->b); return 3; }
    S.engaged[k] = 1; if (say) printf("ENGAGED %s: %s gold for each day of lessons\n", t->b, t->f); return 0;
}
static void school_choices(void) { char t[200], x[120]; if (!school_on()) return;
    offer("search", "", "Search the ruins here for a book");
    for (int i = 0; i < nw; i++) if (is(&W[i], "TEACHER")) { snprintf(t, sizeof t, "Engage %.60s", W[i].b); offer("engage", W[i].a, t); }
    for (int i = 0; i < nw; i++) if (is(&W[i], "BOOK")) { const Row *jr = find("ARMYJOB", W[i].b); snprintf(t, sizeof t, "Buy the book %.80s", W[i].i); offer("buybook", W[i].a, t);
        snprintf(x, sizeof x, "%.40s %.4s", W[i].b, W[i].c); snprintf(t, sizeof t, "Send a soldier to study %.40s %.4s", jr ? jr->b : W[i].b, W[i].c); offer("study", x, t); } }
