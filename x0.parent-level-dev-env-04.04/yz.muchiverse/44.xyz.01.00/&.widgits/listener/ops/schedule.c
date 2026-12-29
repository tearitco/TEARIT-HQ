/* schedule.c - JB's timed events in the voice window (2026-12-29). Included by voice_ear.c.
 * Nothing here keeps time: a row is a `realclock` reminder of the house clock (&.widgits/livedesk-clock, lc_clock), which fires it, shows its popup and runs its event.
 * One typed line: <when> [repeat] <text> | <when> [repeat] run <name> | del <id>
 *   when   HH:MM (the next one) or +N followed by s, m, h or d        repeat  hourly, daily, weekly or every:<n><min|hour|day|week|month|year>
 *   text   a popup reminder                                            run     a script: #.desktop/clocks/<name>/event_pkg/pages/page_1/cmd_1.sh, made on first use, JB edits it
 * A script page has the trigger "on-clock" (the reminder says ::on-clock), so a timed script does not also run the house's on-click common events. */
static int sc_digits(const char **p) { const char *s = *p; int n = 0, k = 0; while (isdigit((unsigned char)*s) && k < 5) { n = n * 10 + (*s++ - '0'); k++; } if (!k) return -1; *p = s; return n; }
static int sc_when_ok(const char *w) {
    const char *p = w; if (*p == '+') { p++; return sc_digits(&p) > 0 && *p && strchr("smhd", *p) && !p[1]; }
    int h = sc_digits(&p); if (h < 0 || h > 23 || *p != ':') return 0;
    p++; if (strlen(p) != 2) return 0;
    int m = sc_digits(&p); return m >= 0 && m < 60 && !*p;
}
static int sc_repeat(const char *w, char *out, size_t cap) {
    static const char *const alias[][2] = { { "hourly", "every:1hour" }, { "daily", "every:1day" }, { "weekly", "every:1week" } };
    for (int i = 0; i < 3; i++) if (!strcmp(w, alias[i][0])) { snprintf(out, cap, "%s", alias[i][1]); return 1; }
    if (strncmp(w, "every:", 6)) return 0;
    const char *p = w + 6; if (sc_digits(&p) < 1) return 0;
    if (strcmp(p, "min") && strcmp(p, "hour") && strcmp(p, "day") && strcmp(p, "week") && strcmp(p, "month") && strcmp(p, "year")) return 0;
    snprintf(out, cap, "%s", w); return 1;
}
static const char *sc_word(const char *s, char *w, size_t cap) { size_t n = 0; while (*s == ' ') s++; while (*s && *s != ' ') { if (n + 1 < cap) w[n++] = *s; s++; } w[n] = 0; while (*s == ' ') s++; return s; }
static void sc_lc(char *out, size_t cap) { snprintf(out, cap, "%.3000s/&.widgits/livedesk-clock/ops/+x/lc_clock.+x", g_house); }
static void sc_state(char *out, size_t cap, const char *name) { snprintf(out, cap, "%.3000s/&.hq-apps/voice-schedule/state/%s", g_house, name); }
/* the list in the schedule window, from `lc_clock reminders`; msg = the answer to the last typed line (NULL keeps none) */
static void sc_publish(const char *msg) {
    char lc[PL], tmp[PL], out[PL], tn[PL + 8], line[1400]; sc_lc(lc, sizeof lc); sc_state(tmp, sizeof tmp, "sched.list"); sc_state(out, sizeof out, "sched.txt"); snprintf(tn, sizeof tn, "%s.t", out);
    { char d[PL]; sc_state(d, sizeof d, ""); mkdir(d, 0755); }
    char *a[] = { lc, g_house, "reminders", NULL }; int rc = run_to(tmp, a), n = 0;
    FILE *w = fopen(tn, "w"); if (!w) return;
    FILE *f = rc == 0 ? fopen(tmp, "r") : NULL;
    while (f && fgets(line, sizeof line, f) && n < 40) {
        char *col[9], *p = line; int k = 0; line[strcspn(line, "\n")] = 0;
        while (k < 9 && p) { col[k++] = p; p = strchr(p, '|'); if (p) *p++ = 0; }
        if (k < 9 || strcmp(col[1], "realclock")) continue;
        time_t at = (time_t)(atoll(col[2]) / 1000); long long fired = atoll(col[7]); char when[32], what[700];
        strftime(when, sizeof when, col[8][0] ? "%H:%M" : "%m-%d %H:%M", localtime(&at));
        if (!strncmp(col[4], "clock:", 6)) { char *t = strstr(col[4] + 6, "::"); if (t) *t = 0; snprintf(what, sizeof what, "run %s", col[4] + 6); } else snprintf(what, sizeof what, "%s", col[5]);
        fprintf(w, "sch_%d_label=%s  %s  %s%s\nsch_%d_id=%s\n", n, when, !col[8][0] ? "once" : !strcmp(col[8], "every:1day") ? "daily" : !strcmp(col[8], "every:1hour") ? "hourly" : !strcmp(col[8], "every:1week") ? "weekly" : col[8], what, !col[8][0] && fired ? "  (done)" : "", n, col[0]);
        n++;
    }
    if (f) fclose(f);
    unlink(tmp);
    fprintf(w, "n_sch=%d\nsch_msg=%s\nsch_none=%s\n", n, rc ? "the house clock is not built (&.widgits/livedesk-clock/ops/build_lc_clock.sh)" : msg ? msg : "", n ? "" : "nothing scheduled yet");
    fclose(w); if (rename(tn, out)) unlink(tn);
}
/* the clock's daemon is what fires; start it when there is something for it to do (it says so itself when one already runs) */
static void sc_daemon(void) { char lc[PL]; sc_lc(lc, sizeof lc); char *a[] = { lc, g_house, "daemon-start", NULL }; run_to(NULL, a); }
/* at window open: a schedule that outlived a reboot needs its daemon again */
static void sc_resume(void) { char p[PL], l[1400]; snprintf(p, sizeof p, "%.3000s/#.desktop/clocks/reminders.pdl", g_house); FILE *f = fopen(p, "r"); int any = 0; while (f && fgets(l, sizeof l, f)) if (strstr(l, "|clock=realclock|")) any = 1; if (f) fclose(f); if (any) sc_daemon(); }
static int sc_put(const char *path, const char *text) { if (access(path, F_OK) == 0) return 0; FILE *f = fopen(path, "w"); if (!f) return -1; fputs(text, f); return fclose(f); }   /* never over a script JB has edited */
static int sc_script(const char *name) {
    char d[PL], p[PL + 64], s[1200];
    snprintf(d, sizeof d, "%.3000s/#.desktop/clocks", g_house); mkdir(d, 0755);
    static const char *const part[] = { "", "/event_pkg", "/pages", "/page_1" };
    size_t n = strlen(d); n += (size_t)snprintf(d + n, sizeof d - n, "/%s", name);
    for (int i = 0; i < 4; i++) { n += (size_t)snprintf(d + n, sizeof d - n, "%s", part[i]); mkdir(d, 0755); }
    snprintf(p, sizeof p, "%s/condition.pdl", d); if (sc_put(p, "COND | trigger | on-clock\n")) return -1;
    snprintf(p, sizeof p, "%s/event.pal", d); if (sc_put(p, "exec cmd_1.sh\nhalt\n")) return -1;
    snprintf(p, sizeof p, "%s/cmd_1.sh", d);
    snprintf(s, sizeof s, "#!/bin/sh\n# the scheduled script \"%s\": put your commands below. It runs at the scheduled time and has 30 seconds.\ncd \"$(dirname \"$0\")\"\ndate >> ran.log\n", name);
    if (sc_put(p, s)) return -1;
    return chmod(p, 0755);
}
static int sc_add(const char *line, char *msg, size_t cap) {
    char when[24], w[64], rep[32] = "", lc[PL], ev[96] = "", name[40] = "", txt[200] = ""; const char *p = sc_word(line, when, sizeof when);
    if (!strcmp(when, "del")) {
        sc_word(p, w, sizeof w); sc_lc(lc, sizeof lc); char *a[] = { lc, g_house, "reminder-del", w, NULL };
        int rc = w[0] ? run_to(NULL, a) : 1; snprintf(msg, cap, rc ? "no row %s" : "deleted %s", w); return rc ? 1 : 0;
    }
    if (!sc_when_ok(when)) { snprintf(msg, cap, "start with a time: 09:30 or +10m"); return 1; }
    const char *q = sc_word(p, w, sizeof w); if (sc_repeat(w, rep, sizeof rep)) p = q;
    q = sc_word(p, w, sizeof w);
    if (!strcmp(w, "run")) {
        const char *rest = sc_word(q, name, sizeof name);
        for (const char *c = name; *c; c++) if (!isalnum((unsigned char)*c) && *c != '-' && *c != '_') name[0] = 0;
        if (!name[0] || *rest) { snprintf(msg, cap, "run needs one name: letters, digits, - or _"); return 1; }
        if (sc_script(name)) { snprintf(msg, cap, "could not write the script %s", name); return 1; }
        snprintf(ev, sizeof ev, "clock:%s::on-clock", name);
    } else {
        snprintf(txt, sizeof txt, "%s", p); for (char *c = txt; *c; c++) if (*c == '|' || (unsigned char)*c < 32) *c = ' ';
        if (!txt[0]) { snprintf(msg, cap, "say what to remind you of, or: run <name>"); return 1; }
    }
    sc_lc(lc, sizeof lc); char *a[] = { lc, g_house, "reminder-add", "realclock", when, ev, txt, rep, NULL };
    if (run_to(NULL, a)) { snprintf(msg, cap, "the clock refused it (is lc_clock built?)"); return 1; }
    sc_daemon();
    if (name[0]) snprintf(msg, cap, "added. Script: #.desktop/clocks/%s/event_pkg/pages/page_1/cmd_1.sh", name); else snprintf(msg, cap, "added");
    return 0;
}
static int sc_open(void) {
    char p[PL], l[64], cmd[2000] = ""; long pid = 0; sc_state(p, sizeof p, "window.pid"); FILE *f = fopen(p, "r"); if (f) { if (fgets(l, sizeof l, f)) pid = atol(l); fclose(f); }
    if (pid > 1) { char q[64]; snprintf(q, sizeof q, "/proc/%ld/cmdline", pid); f = fopen(q, "r"); if (f) { size_t n = fread(cmd, 1, sizeof cmd - 1, f); fclose(f); for (size_t i = 0; i < n; i++) if (!cmd[i]) cmd[i] = 32; cmd[n] = 0; } if (strstr(cmd, "voice-schedule.xhtpm")) return 0; }
    return open_window("voice-schedule", "300 150\n");
}
/* `voice_ear schedule [<package> <house> <line>]`: the input of the schedule window. No line = open the window (the time on the top bar was clicked). */
static int sc_cmd(int c, char **v) {
    if (c < 5) { char d[PL]; snprintf(d, sizeof d, "%.3000s/&.hq-apps/voice-schedule/state", g_house); mkdir(d, 0755); sc_publish(NULL); return sc_open(); }
    char msg[200] = ""; int rc = sc_add(v[4], msg, sizeof msg); sc_publish(msg); return rc;
}
