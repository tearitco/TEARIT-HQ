/* office_menu.c - the desks' right click menu: the HOUSE's in-canvas menu (as Tmojio and the editor board use it), inside the window, never a separate one and never drawn by hand.
 * The layout's `ctx` row (canvas-overlay-at ov-focus: nav numbers and keys come with it) shows state/ctx_menu.chtpm at ctx_x,ctx_y while state/ctx.txt says ctx_visible=1; this writes both.
 * DIR's folder is data: <data>/entity-dirs.pdl rows "DIR | id | path or sftp://..." (a path may start with ~); no row = <data>/<id> when that folder exists. Included by office.c. */
static int ofm_dir(const char *id, char *out, size_t cap) {
    char p[PL + 80], l[1200], row[64], val[1000]; const char *hm = getenv("HOME") ? getenv("HOME") : "."; struct stat s;
    snprintf(p, sizeof p, "%.3000s/entity-dirs.pdl", g_data); FILE *f = fopen(p, "r");
    while (f && fgets(l, sizeof l, f)) if (sscanf(l, "DIR | %63s | %999[^\n]", row, val) == 2 && !strcmp(row, id)) { fclose(f); if (val[0] == '~') snprintf(out, cap, "%s%s", hm, val + 1); else snprintf(out, cap, "%s", val); return 1; }
    if (f) fclose(f);
    snprintf(out, cap, "%.3000s/%s", g_data, id); return !strchr(id, '/') && !stat(out, &s) && S_ISDIR(s.st_mode);
}
static void ofm_text(char *out, size_t cap, const char *in) {      /* safe inside a "..." attribute */
    size_t o = 0; for (; *in && o + 7 < cap; in++) if (*in != '"' && *in != '\'' && *in != '&' && *in != '<' && *in != '>' && (unsigned char)*in >= 32) out[o++] = *in;
    out[o] = 0;
}
/* the desk's picture as the menu's sprite.csv: the private png (@name) or the house tile; a mime stays black and white */
static void ofm_sprite(const OrgStyle *st, const char *dir) {
    char out[PL + 200]; snprintf(out, sizeof out, "%s/sprite.csv", dir); if (!st->art[0]) return;
    if (st->art[0] == '@') {
        char bin[PL + 120], png[PL + 80]; snprintf(png, sizeof png, "%.3000s/sprites/%s.png", g_data, st->art + 1);
        snprintf(bin, sizeof bin, "%s/_.monads/_.livedesk-taskbar/ops/+x/tp_asset_to_sprite.+x", g_house);
        struct stat a, b; if (!stat(out, &a) && !stat(png, &b) && a.st_mtime >= b.st_mtime) return;
        if (access(png, R_OK) || access(bin, X_OK) || fork()) return;
        execl(bin, bin, png, "64", out, (char *)NULL); _exit(127);
    }
    char in[PL + 200], l[128]; snprintf(in, sizeof in, "%s/%s/rmmv/%s/sprite.csv", g_house, OF_ART, st->art);
    FILE *f = fopen(in, "r"); if (!f) return; FILE *w = fopen(out, "w"); if (!w) { fclose(f); return; }
    int mono = !strcmp(st->band, "mono"), r, g, b, al;
    while (fgets(l, sizeof l, f)) { if (mono && sscanf(l, "%d,%d,%d,%d", &r, &g, &b, &al) == 4) { int v = (r * 3 + g * 6 + b) / 10 > 128 ? 255 : 0; fprintf(w, "%d,%d,%d,%d\n", v, v, v, al); } else fputs(l, w); }
    fclose(f); fclose(w);
}
static const Org *ofm_org; static const OlRect *ofm_box; static const OrgStyle *ofm_st;      /* what the last picture showed */
static int ofm_open_now;
static void ofm_put(const char *name, const char *text) {
    char p[PL + 80], tmp[PL + 90]; snprintf(p, sizeof p, "%s", g_ui); char *q = strrchr(p, '/'); if (!q) return; snprintf(q + 1, sizeof p - (size_t)(q + 1 - p), "%s", name);
    snprintf(tmp, sizeof tmp, "%s.t", p); FILE *f = fopen(tmp, "w"); if (!f) return; fputs(text, f); fclose(f); rename(tmp, p);
}
static void ofm_close(void) { if (ofm_open_now) { ofm_open_now = 0; ofm_put("ctx.txt", "ctx_visible=0\n"); } }
static void ofm_open(int i, int px, int py) {
    const OrgNode *a = &ofm_org->n[i]; char dir[PL + 100], folder[1100], name[64], job[160], m[9000], v[200]; static unsigned seq;
    if (!a->id[0] || strchr(a->id, '/') || a->id[0] == '.') return;
    snprintf(dir, sizeof dir, "%.3000s/entity-menus", g_data); mkdir(dir, 0700); snprintf(dir, sizeof dir, "%.3000s/entity-menus/%s", g_data, a->id); mkdir(dir, 0700);
    ofm_sprite(&ofm_st[i], dir); ofm_text(name, sizeof name, a->label); ofm_text(job, sizeof job, a->job);
    int n = snprintf(m, sizeof m, "<window class=\"entity-menu\"><page name=\"main\">\n  <text label=\" \"/>\n  <item class=\"tm-row sprite-inline sprite-big\" label=\" \" sprite=\"%s\" action=\"void\"/>\n  <text class=\"ov-line\" label=\"%s\"/>\n  <text class=\"ov-line\" label=\"%s\"/>\n", dir, name, job);
    { char led[PL + 80], op[PL + 120], data[PL + 16], out[3000], *line, *save; snprintf(led, sizeof led, "%.3000s/pets/%s.ledger", g_data, a->id);      /* a pet brings its own rows: care and commands */
      if (!access(led, R_OK)) { snprintf(op, sizeof op, "%s/@.apps/org-chart/ops/+x/pet_menu_op.+x", g_house); snprintf(data, sizeof data, "%.3000s/pets", g_data);
        int fd[2]; out[0] = 0; if (!pipe(fd)) { pid_t k = fork(); if (k == 0) { dup2(fd[1], 1); close(fd[0]); close(fd[1]); execl(op, op, g_house, data, a->id, "rows", (char *)NULL); _exit(127); }
            close(fd[1]); size_t got = 0; ssize_t r; while (got < sizeof out - 1 && (r = read(fd[0], out + got, sizeof out - 1 - got)) > 0) got += (size_t)r; out[got] = 0; close(fd[0]); if (k > 0) waitpid(k, NULL, 0); }
        for (line = strtok_r(out, "\n", &save); line && n < (int)sizeof m - 600; line = strtok_r(NULL, "\n", &save)) {
            char *bar = strchr(line, '|'); if (!bar) continue; *bar++ = 0; char *cmd = strchr(bar, '|'); if (cmd) *cmd++ = 0; char label[120]; ofm_text(label, sizeof label, bar);
            if (!strcmp(line, "TEXT")) n += snprintf(m + n, sizeof m - (size_t)n, "  <text class=\"ov-line\" label=\"%s\"/>\n", label);
            else if (cmd && !strpbrk(cmd, "\"'&<>$`\\;|")) n += snprintf(m + n, sizeof m - (size_t)n, "  <item class=\"tm-row\" label=\"%s\" action=\"'${HOUSE}/@.apps/org-chart/ops/+x/pet_menu_op.+x' '${HOUSE}' '%s' %s %s\"/>\n", label, data, a->id, cmd);
        } } }
    if (!strcmp(a->style, "cat")) n += snprintf(m + n, sizeof m - (size_t)n, "  <item class=\"tm-row\" label=\"Open last file's folder\" action=\"'${HOUSE}/&amp;.widgits/listener/ops/+x/voice_ear.+x' reveal last\"/>\n");
    n += snprintf(m + n, sizeof m - (size_t)n, "  <item class=\"tm-row\" label=\"Message\" action=\"'${HOUSE}/&amp;.widgits/listener/ops/+x/voice_ear.+x' dm open %s\"/>\n", a->id);
    if (of_terra_may(a->id)) n += snprintf(m + n, sizeof m - (size_t)n, "  <item class=\"tm-row\" label=\"Enter My Terra\" action=\"'${HOUSE}/&amp;.widgits/listener/ops/+x/voice_ear.+x' ctx possess %s\"/>\n", a->id);
    if (ofm_dir(a->id, folder, sizeof folder)) n += snprintf(m + n, sizeof m - (size_t)n, "  <item class=\"tm-row\" label=\"Dir\" action=\"'${HOUSE}/&amp;.widgits/listener/ops/+x/voice_ear.+x' ctx dir %s\"/>\n", a->id);
    snprintf(m + n, sizeof m - (size_t)n, "  <item class=\"tm-row\" label=\"Close\" action=\"'${HOUSE}/&amp;.widgits/listener/ops/+x/voice_ear.+x' ctx close\"/>\n</page></window>\n");
    if (px > of_w - 240) px = of_w - 240;
    if (py > of_h / 3) py = 60;
    ofm_put("ctx_menu.chtpm", m); snprintf(v, sizeof v, "ctx_visible=1\nctx_x=%d\nctx_y=%d\nctx_seq=%u\n", px, py, ++seq + (unsigned)time(NULL)); ofm_put("ctx.txt", v); ofm_open_now = 1;
}
/* a pet asked for its menu by voice (pets/menu_request.txt, written by pet_report_op) */
static void ofm_requested(void) {
    char p[PL + 80], id[48] = ""; snprintf(p, sizeof p, "%.3000s/pets/menu_request.txt", g_data); FILE *f = fopen(p, "r"); if (!f) return;
    if (!ofm_org) { fclose(f); return; }
    if (fscanf(f, "%47s", id) != 1) id[0] = 0;
    fclose(f); unlink(p);
    for (int i = 0; i < ofm_org->nn; i++) if (!strcmp(ofm_org->n[i].id, id)) { ofm_close(); ofm_open(i, ofm_box[i].x + ofm_box[i].w, ofm_box[i].y); break; }
}
/* a press on the picture: a right press opens the menu of the desk under it; any other press closes it. 1 = the press was the menu's */
static int of_menu_click(int px, int py, int button) {
    int was = ofm_open_now; ofm_close();
    if (button == 1 && ofm_org && !(of_terra_on() && of_terra_pose(of_terra_flag).pov % 5)) for (int i = 0; i < ofm_org->nn; i++) { const OlRect *r = &ofm_box[i];      /* the one you may be: arrows and camera are yours (JB 2026-12-30) */
        if (px >= r->x && px < r->x + r->w && py >= r->y && py < r->y + r->h && of_terra_may(ofm_org->n[i].id)) { char dir[PL + 8]; snprintf(dir, sizeof dir, "%s", g_ui); char *q = strrchr(dir, '/'); if (q) { *q = 0; of_terra_possess(dir, ofm_org->n[i].id); } return 1; } }
    if (of_terra_on() && of_terra_pose(of_terra_flag).pov % 5) return 1;      /* in 3D the chart's desk boxes are not where the figures are */
    if (button == 1 && ofm_org && !of_terra_on()) for (int i = 0; i < ofm_org->nn; i++) { const OlRect *r = &ofm_box[i];      /* the green one is the door to My Terra */
        if (!strcmp(ofm_org->n[i].id, of_terra_door) && px >= r->x && px < r->x + r->w && py >= r->y && py < r->y + r->h) { char dir[PL + 8]; snprintf(dir, sizeof dir, "%s", g_ui); char *q = strrchr(dir, '/'); if (q) { *q = 0; of_terra_toggle(dir); } return 1; } }
    if (button == 3) { for (int i = 0; ofm_org && i < ofm_org->nn; i++) { const OlRect *r = &ofm_box[i]; if (px >= r->x && px < r->x + r->w && py >= r->y && py < r->y + r->h) { ofm_open(i, px, py); break; } } return 1; }
    return was;
}
/* `voice_ear dm open <id> | close | send <package> <house> <text>`: a private word to one desk (JB 2026-12-29). The field sits under the chat; the message is
 * kept in <data>/dm/<id>.txt and <data>/dm-reply.sh answers it there, with a chat row and a beep. The row is said-dm, so no listener takes it for speech. */
static int ofm_dm(int c, char **v) {
    char p[PL + 80], id[64] = "", vars[200]; snprintf(p, sizeof p, "%s/dm-to.txt", g_data);
    if (c > 3 && !strcmp(v[2], "open")) {
        if (strlen(v[3]) >= sizeof id || strspn(v[3], "abcdefghijklmnopqrstuvwxyz0123456789-_") != strlen(v[3])) return 2;
        FILE *f = fopen(p, "w"); if (!f) return 1; fprintf(f, "%s\n", v[3]); fclose(f); ofm_open_now = 0;
        snprintf(vars, sizeof vars, "ctx_visible=0\ndm_visible=1\ndm_label=DM %s: \n", v[3]); ofm_put("ctx.txt", vars); return 0;
    }
    if (c > 2 && !strcmp(v[2], "close")) { ofm_put("ctx.txt", "ctx_visible=0\ndm_visible=0\n"); return 0; }
    if (c > 5 && !strcmp(v[2], "send")) {
        const char *text = v[c - 1]; FILE *f = fopen(p, "r"); if (!f) return 1; if (fscanf(f, "%63s", id) != 1) id[0] = 0; fclose(f); if (!id[0] || !text[0]) return 1;
        char d[PL + 80], h[PL + 80]; snprintf(d, sizeof d, "%s/dm", g_data); mkdir(d, 0700); snprintf(d, sizeof d, "%s/dm/%s.txt", g_data, id);
        if ((f = fopen(d, "a"))) { fprintf(f, "%ld|you|%.600s\n", (long)time(NULL), text); fclose(f); }
        snprintf(h, sizeof h, "%s/heard.txt", g_data); if ((f = fopen(h, "a"))) { fprintf(f, "%ld|said-you|to %s: %.600s\n", (long)time(NULL), id, text); fclose(f); }
        ofm_put("ctx.txt", "ctx_visible=0\ndm_visible=0\n");
        if (!fork()) { char sh[PL + 80], sc[PL + 80]; snprintf(sh, sizeof sh, "%s/&.widgits/_shared-lib/kh_spawn.sh", g_house); snprintf(sc, sizeof sc, "%s/dm-reply.sh", g_data);
            for (int fd = 3; fd < 1024; fd++) close(fd); execlp("sh", "sh", sh, g_house, "0", "dm-reply", "--", "bash", sc, g_house, id, (char *)NULL); _exit(127); }
        return 0;
    }
    return 2;
}
/* `voice_ear ctx dir <id> | ctx close`: the menu's rows */
static int ofm_cmd(int c, char **v) {
    char d[1100]; ofm_put("ctx.txt", "ctx_visible=0\n");
    if (c > 3 && !strcmp(v[2], "possess") && of_terra_may(v[3])) { char dir[PL + 8]; snprintf(dir, sizeof dir, "%s", g_ui); char *q = strrchr(dir, '/'); if (q) { *q = 0; of_terra_possess(dir, v[3]); } ofm_put("ctx.txt", "ctx_visible=0\ndm_visible=0\n"); return 0; }
    if (c > 3 && !strcmp(v[2], "dir") && !strchr(v[3], '/') && ofm_dir(v[3], d, sizeof d)) of_calendar_open(d);
    return 0;
}
