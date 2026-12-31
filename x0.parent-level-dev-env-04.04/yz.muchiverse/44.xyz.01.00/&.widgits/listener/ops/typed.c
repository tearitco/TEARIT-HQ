/* typed.c - the typing line under the chat (JB 2026-12-30: "add a cli-io so user can also enter kbd/commands"). Text-included by voice_ear.c. ONLY the window's cli_io runs `voice_ear say`.
 *   plain text  -> a heard.txt row `epoch|who|[typed] text`: the file the Boss already reads for speech. who = the wake name in the line, else claude (a typed line is meant for the Boss). Speech can never carry the mark: piece() drops brackets.
 *   /command    -> a row of &.widgits/listener/commands.pdl; never a shell. The line and its result show in chat as said- rows, which nothing obeys as speech.
 * Every line and its result also go to <data>/typed.txt (`epoch|line|result`, private, 0600); full = the oldest rows move to typed-archive.txt, never dropped. */
static void typed_log(const char *line, const char *result) {
    char p[PL + 24], row[2600]; snprintf(p, sizeof p, "%s/typed.txt", g_data); snprintf(row, sizeof row, "%ld|%.2100s|%.200s\n", (long)time(NULL), line, result);
    rows_append(p, row);
}
static void typed_chat(const char *who, const char *text) { char row[2400]; snprintf(row, sizeof row, "%ld|%s|%.2200s\n", (long)time(NULL), who, text); char p[PL + 16]; snprintf(p, sizeof p, "%s/heard.txt", g_data); rows_append(p, row); }
/* letters apart (JB 2026-12-30: "it should respond even in misspelling"): inserts, drops and swaps of single letters */
static int typed_apart(const char *a, const char *b) {
    int m = (int)strlen(a), n = (int)strlen(b), row[40]; if (m > 31 || n > 31) return 99;
    for (int j = 0; j <= n; j++) row[j] = j;
    for (int i = 1; i <= m; i++) { int diag = row[0]; row[0] = i; for (int j = 1; j <= n; j++) { int up = row[j], v = diag + (a[i - 1] != b[j - 1]); if (row[j - 1] + 1 < v) v = row[j - 1] + 1; if (up + 1 < v) v = up + 1; diag = up; row[j] = v; } }
    return row[n];
}
static const char *typed_run(const char *line, char *res, size_t cap) {
    char name[32] = "", arg[32] = "", p[PL + 80], l[300], does[16] = "", args[64] = ""; int help = 0;
    sscanf(line + 1, "%31s %31s", name, arg);
    snprintf(p, sizeof p, "%.3000s/&.widgits/listener/commands.pdl", g_house); FILE *f = fopen(p, "r");
    if (!f) { snprintf(res, cap, "not run: commands.pdl is missing"); return res; }
    while (fgets(l, sizeof l, f)) { char n[32], d[16], a[64];
        if (sscanf(l, "CMD | %31s | %15s | %63[^|\n]", n, d, a) == 3 && !strcmp(n, name)) { snprintf(does, sizeof does, "%s", d); snprintf(args, sizeof args, "%s", a); break; } }
    if (!does[0]) {      /* no exact name: the one close enough, if only one is */
        int best = 99, ties = 0, lim = strlen(name) >= 4 ? 2 : 1; char bn[32] = ""; rewind(f);
        while (fgets(l, sizeof l, f)) { char n[32], d[16], a[64]; if (sscanf(l, "CMD | %31s | %15s | %63[^|\n]", n, d, a) != 3) continue; int k = typed_apart(name, n); if (k < best) { best = k; ties = 0; snprintf(bn, sizeof bn, "%s", n); snprintf(does, sizeof does, "%s", d); snprintf(args, sizeof args, "%s", a); } else if (k == best) ties = 1; }
        if (best > lim || ties) does[0] = 0; else { char t[120]; snprintf(t, sizeof t, "read /%.31s as /%.31s", name, bn); typed_chat("said-house", t); }
    }
    if (!does[0]) { fclose(f); snprintf(res, cap, "unknown command /%.31s - type /help", name); typed_chat("said-jb", line); typed_chat("said-house", res); return res; }
    char dir[PL + 8]; snprintf(dir, sizeof dir, "%s", g_ui); { char *q = strrchr(dir, '/'); if (q) *q = 0; }
    snprintf(of_terra_flag, sizeof of_terra_flag, "%.4000s/terra_view.on", dir);
    if (!strcmp(does, "help")) help = 1;
    else if (!strcmp(does, "chart")) { if (of_terra_on()) of_terra_toggle(dir); snprintf(res, cap, "showing the office chart"); }
    else if (!strcmp(does, "terra")) { if (!of_terra_on()) of_terra_toggle(dir); snprintf(res, cap, "showing My Terra"); }
    else if (!strcmp(does, "view")) {
        char list[80], want[40]; snprintf(list, sizeof list, " %s ", args); snprintf(want, sizeof want, " %s ", arg);
        if (strlen(arg) != 1 || !strstr(list, want)) snprintf(res, cap, "/%s needs one of: %s", name, args);
        else { of_terra_key(dir, (unsigned char)arg[0]); snprintf(res, cap, "view %s", arg); } }
    else snprintf(res, cap, "not run: commands.pdl names an action '%s' this window does not have", does);
    if (help) { rewind(f); typed_chat("said-jb", line);
        while (fgets(l, sizeof l, f)) { char n[32], d[16], a[64], h[160]; if (sscanf(l, "CMD | %31s | %15s | %63[^|] | %159[^\n]", n, d, a, h) != 4) continue; char t[220]; snprintf(t, sizeof t, "/%s - %s", n, h); typed_chat("said-house", t); }
        snprintf(res, cap, "listed the commands"); }
    fclose(f);
    if (!help) { typed_chat("said-jb", line); typed_chat("said-house", res); }
    return res;
}
static int typed_line(const char *raw) {
    char t[2100], res[200]; size_t n = 0;
    while (*raw == ' ') raw++;
    for (; *raw && n + 1 < sizeof t; raw++) { unsigned char c = (unsigned char)*raw; if (c >= 128 && c < 192) continue; t[n++] = c < 32 || c == '|' ? ' ' : c > 126 ? '?' : (char)c; }
    while (n && t[n - 1] == ' ') n--;
    t[n] = 0; if (!n) return 0;
    mkdir(g_data, 0700); pick(0);      /* the chat shows the newest session, where the line lands */
    if (t[0] == '/') { typed_run(t, res, sizeof res); typed_log(t, res); return 0; }
    char who[40], row[2200]; who_is(t, who, sizeof who); if (who[0] == '-') strcpy(who, "claude");
    snprintf(row, sizeof row, "[typed] %s", t); typed_chat(who, row);
    snprintf(res, sizeof res, "sent to %s", who); typed_log(t, res); return 0;
}
