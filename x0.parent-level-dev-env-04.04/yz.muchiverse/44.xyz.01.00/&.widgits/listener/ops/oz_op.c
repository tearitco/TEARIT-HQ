/* oz_op - OZ, the second Boss: listener, tools and brain (the pal loop &.widgits/listener/oz.pal drives it). Data: <data>/oz/.
 *   oz_op start            remember "from now"                    oz_op tick     hand every new owner line to its own process
 *   oz_op handle "<line>"  tool, else brain, else a slow model    oz_op tool "<line>"   |   oz_op brain "<line>"
 * Never deaf: tick only dispatches; slow work lives in the handle processes. Off: the file <data>/standin/OFF. */
#include "oz_common.c"
#include <stdint.h>
#include <math.h>
#include "../../../@.apps/cursword/ops/cursword_lstm.c"   /* the house's small LSTM, pure: used here as a second, shadow learner */
static char g_out[PL + 40];
static void review(void);
static void say(const char *text) {
    char f[PL], lk[PL + 32], bin[PL + 64]; if (cfg("say", f, sizeof f)) { append(f, text); append(f, "\n"); return; }
    snprintf(lk, sizeof lk, "%s/say.lock", g_oz); int fd = open(lk, O_WRONLY | O_CREAT | O_CLOEXEC, 0600); if (fd >= 0) flock(fd, LOCK_EX);
    snprintf(bin, sizeof bin, "%s/&.widgits/listener/ops/+x/voice_say.+x", g_house);
    char *a[] = { "timeout", "300", bin, "--fast", "--as", "oz", "--voice", "oz-voice", "--max-chars", "600", "--text", (char *)text, NULL }; run_argv(a, NULL, NULL, 0);
    if (fd >= 0) close(fd);
}
static void state(const char *s, const char *line);
static void state(const char *s, const char *line) {
    char p[PL + 32], r[400], when[16]; time_t t = time(NULL); strftime(when, sizeof when, "%T", localtime(&t));
    snprintf(p, sizeof p, "%s/fsm.log", g_oz); snprintf(r, sizeof r, "%s %s %.200s\n", when, s, line); append(p, r);
}
static int rx(const char *s, const char *re, regmatch_t *m, int n) {
    regex_t r; if (regcomp(&r, re, REG_EXTENDED | REG_ICASE)) return 0; int ok = regexec(&r, s, (size_t)n, m, 0) == 0; regfree(&r); return ok;
}
static void group(const char *s, regmatch_t m, char *d, size_t cap) { if (m.rm_so < 0) d[0] = 0; else snprintf(d, cap, "%.*s", (int)(m.rm_eo - m.rm_so), s + m.rm_so); }
static void safe(char *s) { char *d = s, *p = s; while (*p == '.') p++; for (; *p && d - s < 60; p++) if (isalnum((unsigned char)*p) || strchr("._-", *p)) *d++ = *p; *d = 0; }
static int proof(const char *what, const char *name, char *r, size_t cap) {
    char p[PL + 120], b[100]; struct stat st; snprintf(p, sizeof p, "%s/%s", g_out, name); if (stat(p, &st)) return 0;
    slurp(p, b, 81); for (char *c = b; *c; c++) if (*c == '\n') *c = ' ';
    snprintf(r, cap, "%s %s is on disk, %ld bytes. It says: %s", what, name, (long)st.st_size, b); return 1;
}
/* free workers, in order, until one writes RESULT.md */
static void workers(const char *job, char *r, size_t cap) {
    static const char *W[] = { "opencode/hy4-flash-free", "opencode/iceman-free", "opencode/mimo-v2.6-flash-free", "opencode/nemotron-3.5-lightning-free" };
    char mac[120], cmd[900], p[PL + 120]; static char out[BIG]; if (!cfg("mac", mac, sizeof mac)) { snprintf(r, cap, "I have no worker machine set."); return; }
    for (int i = 0; i < 4; i++) {
        snprintf(cmd, sizeof cmd, "ssh -o BatchMode=yes -o ConnectTimeout=8 %s 'R=$HOME/lyfedesk-workers/standin/job-%ld-%d; mkdir -p $R && cd $R || exit 1; cat > TASK.txt; perl -e \"alarm 300; exec @ARGV\" $HOME/.opencode/bin/opencode run -m %s \"Read TASK.txt and do it. Write your result to RESULT.md in this folder only.\" > w.log 2>&1; cat RESULT.md 2>/dev/null'", mac, (long)time(NULL), i, W[i]);
        if (sh(cmd, job, out, sizeof out, 320) == 0 && out[0]) { char n[64]; snprintf(n, sizeof n, "result-%ld.md", (long)time(NULL)); snprintf(p, sizeof p, "%s/%s", g_out, n); append(p, out);
            snprintf(r, cap, "Worker %s finished, unchecked draft, in %s.", W[i], n); return; }
    }
    snprintf(r, cap, "All four free workers failed on that job.");
}
static void code_op(const char *what, char *r, size_t cap) {
    char bin[PL + 64], lk[PL + 32], out[900] = ""; snprintf(bin, sizeof bin, "%s/&.widgits/listener/ops/+x/oz_code_op.+x", g_house); snprintf(lk, sizeof lk, "%s/code.lock", g_oz);
    char *a[] = { "flock", lk, bin, (char *)what, NULL }; run_argv(a, NULL, out, sizeof out);
    size_t n = strlen(out); while (n && out[n - 1] == '\n') out[--n] = 0; char *last = strrchr(out, '\n'); snprintf(r, cap, "%s", last ? last + 1 : out);
}
/* jobs.pdl: JOB | id | words (regex) | what | shell command  (only the first four " | " split: the command may pipe) */
static int table_job(const char *low, char *r, size_t cap) {
    char p[PL + 32], l[900]; snprintf(p, sizeof p, "%s/jobs.pdl", g_data); FILE *f = fopen(p, "r"); if (!f) return 0;
    while (fgets(l, sizeof l, f)) {
        if (strncmp(l, "JOB | ", 6)) continue; l[strcspn(l, "\n")] = 0; char *id = l + 6, *re = strstr(id, " | "); if (!re) continue; *re = 0; re += 3;
        char *what = strstr(re, " | "); if (!what) continue; *what = 0; what += 3; char *cmd = strstr(what, " | "); if (!cmd) continue; cmd += 3;
        char full[400], run[64]; snprintf(full, sizeof full, "\\b(%s)\\b", re); snprintf(run, sizeof run, "run %s", id);
        if ((strlen(low) < 80 && rx(low, full, NULL, 0)) || !strcmp(low, run)) { sh(cmd, NULL, r, cap, 60); for (char *c = r; *c; c++) if (*c == '\n') *c = ' '; fclose(f); return 1; }
    }
    fclose(f); return 0;
}
/* oz/editable.pdl: EDIT | name | file (under the data folder) | TAG. Change (or show) "TAG | key | value" rows; the old file is kept in <file>.history */
static int pdl_edit(const char *name, const char *key, const char *val, char *r, size_t cap) {
    char p[PL + 32], l[300], n[40], file[200], tag[24]; int found = 0; snprintf(p, sizeof p, "%s/editable.pdl", g_oz); FILE *f = fopen(p, "r"); if (!f) return 0;
    while (!found && fgets(l, sizeof l, f)) if (sscanf(l, "EDIT | %39s | %199s | %23s", n, file, tag) == 3 && !strcmp(n, name) && !strstr(file, "..") && file[0] != '/') found = 1;
    fclose(f); if (!found) return 0;
    static char old[BIG], out[BIG]; char path[PL + 220], hist[PL + 240]; snprintf(path, sizeof path, "%s/%s", g_data, file); slurp(path, old, sizeof old);
    size_t o = 0; int hit = 0; char was[80] = ""; r[0] = 0; snprintf(r, cap, "%s settings:", name);
    for (char *q = old; *q;) { size_t len = strcspn(q, "\n"); char row[300], t[24], k[40], v[80]; snprintf(row, sizeof row, "%.*s", (int)len, q);
        if (sscanf(row, "%23s | %39s | %79s", t, k, v) == 3 && !strcmp(t, tag)) {
            if (!key) { size_t at = strlen(r); snprintf(r + at, cap - at, " %s %s,", k, v); }
            else if (!strcmp(k, key)) { hit = 1; snprintf(was, sizeof was, "%s", v); snprintf(row, sizeof row, "%s | %s | %s", tag, key, val); } }
        o += (size_t)snprintf(out + o, sizeof out - o, "%s\n", row); if (o >= sizeof out - 400) return 0;
        q += len; if (*q) q++; }
    if (!key) return 1;
    if (!hit) { snprintf(r, cap, "%s has no setting called %s.", name, key); return 1; }
    snprintf(hist, sizeof hist, "%s.history", path); append(hist, old);
    FILE *w = fopen(path, "w"); if (!w) return 0; fputs(out, w); fclose(w);
    snprintf(r, cap, "Changed %s %s from %s to %s. The old file is kept.", name, key, was, val); return 1;
}
static void hai(const char *in, int ours, char *out, size_t cap);
static void learn(const char *name, char *r, size_t cap);
static void present(const char *topic, char *r, size_t cap);
/* hierarchy and roles, read from the live org chart (never from a model): who = NULL for the top of the house, else one desk and who is under it */
static int roles(const char *who, char *r, size_t cap) {
    char cmd[PL * 2]; static char t[BIG]; if (!cfg("chart", cmd, sizeof cmd)) snprintf(cmd, sizeof cmd, "\"$H/@.apps/org-chart/ops/+x/org_op.+x\" --house \"$H\" tree 2>/dev/null");
    sh(cmd, NULL, t, sizeof t, 30); struct { char id[40], up[40], name[48], job[120]; } n[80]; int k = 0;
    for (char *l = t; *l && k < 80;) { char *e = strchr(l, '\n'); if (e) *e = 0; char *lb = strstr(l, " label="), *jb = strstr(l, " job="), *st = strstr(l, " style=");
        if (lb && jb && st && sscanf(l, "NODE %39s under=%39s", n[k].id, n[k].up) == 2) { snprintf(n[k].name, 48, "%.*s", (int)(jb - lb - 7), lb + 7); snprintf(n[k].job, 120, "%.*s", (int)(st - jb - 5), jb + 5); k++; }
        if (!e) break; l = e + 1; }
    int me = -1; for (int i = 0; who && i < k; i++) if (!strcasecmp(n[i].id, who) || !strcasecmp(n[i].name, who)) me = i;
    if (!k || (who && me < 0)) return 0;
    const char *top = who ? n[me].id : "boss"; size_t at = 0;
    if (!who) at = (size_t)snprintf(r, cap, "JB owns the house. Under JB is the Boss (SOL), with OZ (mini me) beside. Under the Boss:");
    else { int up = -1; for (int i = 0; i < k; i++) if (!strcmp(n[i].id, n[me].up)) up = i; at = (size_t)snprintf(r, cap, "%s: %s%s%s. Under them:", n[me].name, n[me].job[0] ? n[me].job : "no job written", up >= 0 ? ", reporting to " : "", up >= 0 ? n[up].name : ""); }
    int c = 0; for (int i = 0; i < k && at < cap - 100; i++) if (!strcmp(n[i].up, top) && strcmp(n[i].id, "oz")) at += (size_t)snprintf(r + at, cap - at, "%s %s%s%s%s", c++ ? "," : "", n[i].name, n[i].job[0] ? " (" : "", n[i].job, n[i].job[0] ? ")" : "");
    if (!c && at < cap - 10) snprintf(r + at, cap - at, " nobody"); return 1;
}
static int tool(const char *line, char *r, size_t cap) {
    char low[700]; size_t n = 0; for (; line[n] && n < sizeof low - 1; n++) low[n] = (char)tolower((unsigned char)line[n]); low[n] = 0;
    regmatch_t m[10]; char a[120], b[600], p[PL + 120];
    char *s = low; while (rx(s, "^ *(hai|hey|please|pls|oz)[ ,:!]+", m, 1)) s += m[0].rm_eo;
    if (rx(s, "^(set|change) ([a-z0-9_-]+) ([a-z0-9_-]+)( to)? ([a-z0-9._-]+)[.!]?$", m, 6)) { char k[40], v[80]; group(s, m[2], a, sizeof a); group(s, m[3], k, sizeof k); group(s, m[5], v, sizeof v); if (pdl_edit(a, k, v, r, cap)) return 1; }
    if (rx(s, "^(show )?([a-z0-9_-]+) settings", m, 3)) { group(s, m[2], a, sizeof a); if (pdl_edit(a, NULL, NULL, r, cap)) return 1; }
    if (strlen(s) < 80 && rx(s, "\\b(one|1|two|2) notes?\\b", m, 2)) return pdl_edit("hum", "notes", rx(s, "\\b(one|1) notes?\\b", NULL, 0) ? "1" : "2", r, cap);
    if (rx(s, "^(remember|learn|teach yourself) (that )?([a-z0-9 ]+) means (.+)$", m, 5)) { char keys[120], row[900]; group(s, m[3], keys, sizeof keys); group(s, m[4], b, sizeof b); for (char *c = b; *c; c++) if (*c == '|') *c = ' ';
        snprintf(p, sizeof p, "%s/bank.pdl", g_oz); snprintf(row, sizeof row, "CONCEPT | taught%ld | %s | %.380s\n", (long)time(NULL), keys, b); append(p, row); static char t_[900]; snprintf(t_, sizeof t_, "/teach %s = %s", keys, b); char hr[200]; hai(t_, 1, hr, sizeof hr); snprintf(r, cap, "Learned it. When you say %s I will use that.", keys); return 1; }
    if (rx(s, "^code (job|jobs|next)( +([a-z0-9_-]+))?|^coding jobs|^work the queue", m, 4)) {
        if (rx(s, "^code job +[a-z0-9]", NULL, 0)) group(s, m[3], a, sizeof a); else snprintf(a, sizeof a, "%s", rx(s, "next|queue", NULL, 0) ? "next" : "list");
        code_op(a, r, cap); return 1; }
    if (rx(s, "^(create|make a file|make file) +(a +)?(file +)?(called +|named +)?([^ ]+)", m, 0) && rx(s, "^(create|make a file|make file) +((a|file|called|named) +)*([^ ]+)( +(with|saying|that says) +(.*))?$", m, 5)) {
        group(s, m[4], a, sizeof a); safe(a); if (!a[0]) return 0; b[0] = 0; const char *w = strstr(s, " with "), *y = strstr(s, " saying "), *z = strstr(s, " that says "); const char *t = w ? w + 6 : y ? y + 8 : z ? z + 11 : "";
        snprintf(b, sizeof b, "%s\n", t); snprintf(p, sizeof p, "%s/%s", g_out, a); FILE *f = fopen(p, "w"); if (f) { fputs(b, f); fclose(f); } return proof("Made it.", a, r, cap); }
    if (rx(s, "^add (.+) to ([^ ]+\\.[a-z0-9]+)$", m, 3)) { group(s, m[1], b, sizeof b - 2); group(s, m[2], a, sizeof a); safe(a); snprintf(p, sizeof p, "%s/%s", g_out, a); strcat(b, "\n"); append(p, b); return proof("Added.", a, r, cap); }
    if (rx(s, "^read ([^ ]+)$", m, 2)) { group(s, m[1], a, sizeof a); safe(a); return proof("", a, r, cap); }
    if (rx(s, "(write down|save) (our )?(convo|conversation|chat)", NULL, 0)) {
        static char all[1 << 18]; char h[PL + 16]; snprintf(h, sizeof h, "%s/heard.txt", g_data); slurp(h, all, sizeof all);
        int lines = 0; char *q = all + strlen(all); while (q > all && lines < 41) if (*--q == '\n') lines++; if (*q == '\n') q++;
        time_t t = time(NULL); strftime(a, sizeof a, "convo-%F-%H%M%S.md", localtime(&t)); snprintf(p, sizeof p, "%s/%s", g_out, a); FILE *f = fopen(p, "w"); if (!f) return 0; fputs(q, f); fclose(f);
        snprintf(r, cap, "Saved our chat to %s.", a); return 1; }
    if (rx(s, "^list (my )?files", NULL, 0)) { DIR *d = opendir(g_out); struct dirent *e; snprintf(r, cap, "Files:"); while (d && (e = readdir(d))) if (e->d_name[0] != '.' && strlen(r) + 80 < cap && strlen(r) < 400) { size_t at = strlen(r); snprintf(r + at, cap - at, " %.60s", e->d_name); } if (d) closedir(d); return 1; }
    if (rx(s, "^(groz )?(review|report on) (yourself|oz)$|^groz review$", NULL, 0)) { review(); snprintf(r, cap, "Review done."); return 1; }
    if (rx(s, "^learn (the )?skill ([a-z0-9-]+)", m, 3)) { group(s, m[2], a, sizeof a); learn(a, r, cap); return 1; }
    if (rx(s, "^(present|research and present|make (a )?(presentation|slides) (about|on|of)) +(.+)$", m, 6)) { group(s, m[5], b, sizeof b); present(b, r, cap); return 1; }
    if (rx(s, "(house )?(hierarchy|org ?chart|chain of command)|who (works|reports) (here|to whom)|(the )?roles( in the house)?[?.]*$", NULL, 0) && strlen(s) < 90 && roles(NULL, r, cap)) return 1;
    if (rx(s, "^(who is|who's|what does|who works under|who reports to|who is under) +([a-z0-9 -]+)[?.!]*$", m, 3)) { group(s, m[2], a, sizeof a); char *e = strstr(a, " do"); if (e && !e[3]) *e = 0; if (roles(!strcmp(a, "the boss") ? "boss" : a, r, cap)) return 1; }
    if (rx(s, "what time", NULL, 0)) { time_t t = time(NULL); strftime(r, cap, "It is %H:%M on %A %B %d.", localtime(&t)); return 1; }
    if (rx(s, "^(job:|draft |research |ask a (free )?worker( to)? |have a worker )[ :]*(.+)$", m, 5)) { group(s, m[4], b, sizeof b); workers(b, r, cap); return 1; }
    return table_job(s, r, cap);
}
/* the local tool-calling model picks one tool; OUR code runs it through tool() above */
static int model_tool(const char *line, char *r, size_t cap) {
    char cmd[900], esc[1400], body[3000], raw[BIG], name[40], a[200], t[600], again[900]; jesc(esc, sizeof esc, line);
    snprintf(body, sizeof body, "{\"model\":\"llama3-groq-tool-use:8b\",\"stream\":false,\"messages\":[{\"role\":\"user\",\"content\":\"%s\"}],\"tools\":["
        "{\"type\":\"function\",\"function\":{\"name\":\"create_file\",\"description\":\"Create a text file\",\"parameters\":{\"type\":\"object\",\"properties\":{\"name\":{\"type\":\"string\"},\"text\":{\"type\":\"string\"}},\"required\":[\"name\",\"text\"]}}},"
        "{\"type\":\"function\",\"function\":{\"name\":\"add_to_file\",\"description\":\"Append a line to a file\",\"parameters\":{\"type\":\"object\",\"properties\":{\"name\":{\"type\":\"string\"},\"text\":{\"type\":\"string\"}},\"required\":[\"name\",\"text\"]}}}]}", esc);
    model_cmd(cmd, sizeof cmd, "chat"); sh(cmd, body, raw, sizeof raw, 420);
    if (!jstr(raw, "name", name, sizeof name) || !jstr(raw, "name\":\"%s", a, sizeof a)) { }
    const char *args = strstr(raw, "\"arguments\""); if (!args || !jstr(args, "name", a, sizeof a) || !jstr(args, "text", t, sizeof t)) return 0;
    for (char *c = a; *c; c++) if (*c == ' ') *c = '_';
    if (strstr(raw, "add_to_file")) snprintf(again, sizeof again, "add %s to %s", t, a); else snprintf(again, sizeof again, "create %s with %s", a, t);
    return tool(again, r, cap);
}
/* concept bank -> gemma writes notes -> gemma answers from them -> plain checks. Returns 1 when the line should go to a slow model instead. */
/* OZ's own copy of hai-cli (<data>/oz/hai): instant, private, learns by /teach and /say. Returns hai's first reply line.
 * A heard line never becomes a command: a leading '/' is cut unless OUR code wrote it (the `ours` flag). */
static void hai(const char *in, int ours, char *out, size_t cap) {
    char cmd[PL], p[PL + 32]; static char raw[BIG]; out[0] = 0; while (!ours && *in == '/') in++;
    if (!cfg("hai", cmd, sizeof cmd)) { snprintf(p, sizeof p, "%s/hai/bin/hai", g_oz); if (access(p, X_OK)) return; snprintf(cmd, sizeof cmd, "cd \"$D/oz/hai\" && ./bin/hai"); }
    snprintf(p, sizeof p, "%s/hai.lock", g_oz); int fd = open(p, O_WRONLY | O_CREAT | O_CLOEXEC, 0600); if (fd >= 0) flock(fd, LOCK_EX);
    static char line[BIG]; snprintf(line, sizeof line, "%s\n", in); sh(cmd, line, raw, sizeof raw, 30); if (fd >= 0) close(fd);
    const char *q = strstr(raw, "hai> "); if (q) snprintf(out, cap, "%.*s", (int)strcspn(q + 5, "\n"), q + 5);
}
/* the meaning inside "You taught me about "x": meaning (confidence N%)" */
static void hai_fact(const char *line, char *out, size_t cap) {
    char r[700]; out[0] = 0; hai(line, 0, r, sizeof r); char *m = strstr(r, "You taught me about "); if (!m || !(m = strstr(m, "\": "))) return;
    char *end = strstr(m, " (confidence"); if (!end || atoi(end + 13) < 30) return; *end = 0; snprintf(out, cap, "%s", m + 3);
}
/* bank -> hai: each concept's id word is taught its fact (distilled from trusted rows only) */
static void seed(void) {
    char p[PL + 32], l[900]; static char in[BIG]; size_t n = 0; snprintf(p, sizeof p, "%s/bank.pdl", g_oz); FILE *f = fopen(p, "r"); int k = 0;
    while (f && fgets(l, sizeof l, f)) { char id[24], keys[200], fact[400]; if (sscanf(l, "CONCEPT | %23s | %199[^|]| %399[^\n]", id, keys, fact) != 3 || !strncmp(id, "taught", 6) || n > sizeof in - 700) continue;
        n += (size_t)snprintf(in + n, sizeof in - n, "/teach %s = %s\n", id, fact); k++; }
    if (f) fclose(f);
    char r[700]; if (n) { in[n - 1] = 0; hai(in, 1, r, sizeof r); } printf("Taught hai %d concepts.\n", k);
}
/* does the answer just say the owner's words back? more than half of its longer words are in the line */
static int echoes(const char *ans, const char *line) {
    int all = 0, same = 0; char low[900], w[40]; size_t n = 0; for (; line[n] && n < sizeof low - 1; n++) low[n] = (char)tolower((unsigned char)line[n]); low[n] = 0;
    for (const char *c = ans; *c;) { int k = 0; while (*c && !isalpha((unsigned char)*c)) c++; while (isalpha((unsigned char)*c)) { if (k < 39) w[k++] = (char)tolower((unsigned char)*c); c++; } w[k] = 0; if (k > 3) { all++; same += strstr(low, w) != NULL; } }
    return all > 3 && same * 2 > all;
}
/* "owns" finds "owner", "deleting" finds "delete": drop a plural s, then ing / er / e */
static void stem(const char *w, char *out, size_t cap) {
    snprintf(out, cap, "%s", w); size_t n = strlen(out); if (n > 3 && out[n - 1] == 's') out[--n] = 0;
    if (n > 5 && !strcmp(out + n - 3, "ing")) out[n -= 3] = 0; else if (n > 4 && !strcmp(out + n - 2, "er")) out[n -= 2] = 0; if (n > 3 && out[n - 1] == 'e') out[--n] = 0;
}
/* weights.pdl rows "W | key | 0 or 1"; Laplace rate, 0.5 when unseen. A key is a concept id, or id:arm for the way it was answered. */
static double wrate(const char *W, const char *key) {
    int good = 1, all = 2; char tag[64]; snprintf(tag, sizeof tag, "W | %s | ", key); for (const char *q = W; (q = strstr(q, tag)); q += strlen(tag)) { good += q[strlen(tag)] == '1'; all++; }
    return (double)good / all;
}
/* IRL (08-roadmap/design-docs/IRL-BOOTSTRAP-RECURSION-SPEC.md): the owner's NEXT line grades the last answer. A complaint or asking again = rejected;
 * praise or moving on = accepted. A model never grades itself. oz/pending = "time / ids / arm / question" of an ungraded answer. */
/* the LSTM's two replies are the two ways to answer: 0 quote the fact, 1 let gemma phrase it. Weights are a cache in oz/lstm.bin. */
static int lstm_open(Lstm *m) {
    char p[PL + 32]; if (!lstm_new(m, 2)) return 0; snprintf(p, sizeof p, "%s/lstm.bin", g_oz); FILE *f = fopen(p, "rb");
    if (f) { if (fread(m->p, sizeof(float), (size_t)m->len, f) != (size_t)m->len) { } fclose(f); } return 1;
}
static int lstm_guess(const char *line) {
    Lstm m; if (!lstm_open(&m)) return 1; int id[LSTM_T]; int T = lstm_ids(line, id); LStep *st = calloc((size_t)(T > 0 ? T : 1), sizeof *st); float pr[2] = { 0, 1 };
    if (st && T > 0) lstm_forward(&m, id, T, st, pr); free(st); free(m.p); return pr[1] >= pr[0];
}
static void lstm_learn(const char *q, int arm, int good) {
    Lstm m; if (!lstm_open(&m)) return; for (int i = 0; i < LSTM_STEPS; i++) lstm_step(&m, q, arm, good ? 1 : -1, 0.05f);
    char p[PL + 32]; snprintf(p, sizeof p, "%s/lstm.bin", g_oz); FILE *f = fopen(p, "wb"); if (f) { fwrite(m.p, sizeof(float), (size_t)m.len, f); fclose(f); } free(m.p);
}
static void reward(const char *line) {
    char p[PL + 32], buf[900], l[160]; snprintf(p, sizeof p, "%s/pending", g_oz); slurp(p, buf, sizeof buf); if (!buf[0]) return; unlink(p);
    char *t = strtok(buf, "\n"), *ids = strtok(NULL, "\n"), *arm = strtok(NULL, "\n"), *q = strtok(NULL, "\n"); if (!q || time(NULL) - atol(t) > 180 || rx(line, "\\b(good|no|bad) oz\\b", NULL, 0)) return;
    int neg = rx(line, "(^|\\b)(no|nope|wrong|huh|not what|i meant?|you repeat|u repeat|repeats me|doesn'?t|didn'?t|not true|i said|still)\\b|\\?\\?", NULL, 0);
    int pos = !neg && rx(line, "\\b(yes|good|great|thanks|thank you|nice|perfect|love|exactly|correct|better)\\b", NULL, 0);
    int same = 0, all = 0; char copy[700]; snprintf(copy, sizeof copy, "%s", q); for (char *w = strtok(copy, " ,.?!"); w; w = strtok(NULL, " ,.?!")) if (strlen(w) > 3) { all++; same += strcasestr(line, w) != NULL; }
    if (all > 1 && same * 2 > all && !pos) neg = 1;      /* asked again */
    int good = !neg; char one[64]; snprintf(p, sizeof p, "%s/weights.pdl", g_oz);
    int used = !strcmp(arm, "gemma"), guess = lstm_guess(q), right = guess == used ? good : !good;
    snprintf(one, sizeof one, "W | learner:lstm | %d\n", right); append(p, one); snprintf(one, sizeof one, "W | learner:bandit | %d\n", good); append(p, one);
    lstm_learn(q, used, good);
    char list[200]; snprintf(list, sizeof list, "%s", ids); for (char *w = strtok(list, " "); w; w = strtok(NULL, " ")) { snprintf(one, sizeof one, "W | %.23s | %d\n", w, good); append(p, one); snprintf(one, sizeof one, "W | %.23s:%.8s | %d\n", w, arm, good); append(p, one); break; }
    snprintf(p, sizeof p, "%s/irl.tsv", g_oz); snprintf(l, sizeof l, "%ld\t%s\t%s\t%.24s\t%.40s\n", (long)time(NULL), neg ? "rejected" : pos ? "praised" : "moved-on", arm, ids, line); append(p, l);
}
static void pending(const char *ids, const char *arm, const char *line) {
    char p[PL + 32]; snprintf(p, sizeof p, "%s/pending", g_oz); FILE *f = fopen(p, "w"); if (f) { fprintf(f, "%ld\n%s\n%s\n%.300s\n", (long)time(NULL), ids, arm, line); fclose(f); }
}
static int brain(const char *line, char *r, size_t cap) {
    char p[PL + 32], l[900], ids[3][24] = { "", "", "" }, facts[3][400] = { "", "", "" }, words[64][24]; double score[3] = { 0, 0, 0 }; int nw = 0;
    for (const char *c = line; *c && nw < 64;) { int k = 0; while (*c && !isalpha((unsigned char)*c)) c++; while (isalpha((unsigned char)*c)) { if (k < 23) words[nw][k++] = (char)tolower((unsigned char)*c); c++; } if (k) words[nw++][k] = 0; }
    static char W[BIG]; snprintf(p, sizeof p, "%s/weights.pdl", g_oz); slurp(p, W, sizeof W);
    if (rx(line, "\\b(good|no|bad) oz\\b", NULL, 0)) {
        char last[200], one[24]; int off = 0, k, good = rx(line, "\\bgood oz\\b", NULL, 0); snprintf(l, sizeof l, "%s/last", g_oz); slurp(l, last, sizeof last);
        while (sscanf(last + off, "%23s%n", one, &k) == 1) { off += k; char row[80]; snprintf(row, sizeof row, "W | %s | %d\n", one, good); append(p, row); }
        static char qa[2400]; snprintf(l, sizeof l, "%s/last_qa", g_oz); slurp(l, qa, sizeof qa); char *a = strchr(qa, '\n');
        if (good && a) { *a++ = 0; char w[40] = "", *t; for (t = strtok(qa, " ,.?!"); t; t = strtok(NULL, " ,.?!")) if (strlen(t) > strlen(w)) snprintf(w, sizeof w, "%s", t);
            for (char *c = a; *c; c++) if (*c == '\n') *c = ' '; static char say_[2400]; snprintf(say_, sizeof say_, "/say %s = %s", w, a); char hr[200]; if (w[0]) hai(say_, 1, hr, sizeof hr); }
        snprintf(r, cap, "Noted. I will use that idea %s.", good ? "more" : "less"); return 0; }
    snprintf(p, sizeof p, "%s/bank.pdl", g_oz); FILE *f = fopen(p, "r");
    while (f && fgets(l, sizeof l, f)) {
        char id[24], keys[200], fact[400]; if (sscanf(l, "CONCEPT | %23s | %199[^|]| %399[^\n]", id, keys, fact) != 3) continue;
        int hit = 0; for (char *t = strtok(keys, " "); t; t = strtok(NULL, " ")) for (int i = 0; i < nw; i++) { char a_[40], b_[40]; stem(t, a_, sizeof a_); stem(words[i], b_, sizeof b_); if (!strcmp(a_, b_)) { hit++; break; } }
        if (!hit) continue; int good = 1, all = 2; char tag[40]; snprintf(tag, sizeof tag, "W | %s | ", id); for (char *q = W; (q = strstr(q, tag)); q += strlen(tag)) { good += q[strlen(tag)] == '1'; all++; }
        double s = (double)hit * good / all; for (int i = 0; i < 3; i++) if (s > score[i]) { for (int j = 2; j > i; j--) { score[j] = score[j - 1]; strcpy(ids[j], ids[j - 1]); strcpy(facts[j], facts[j - 1]); } score[i] = s; strcpy(ids[i], id); strcpy(facts[i], fact); break; }
    }
    if (f) fclose(f);
    char all[1400], last[90]; snprintf(all, sizeof all, "%s %s %s", facts[0], facts[1], facts[2]); snprintf(last, sizeof last, "%s %s %s", ids[0], ids[1], ids[2]);
    char hf[500]; hai_fact(line, hf, sizeof hf); if (hf[0]) { static char was[1400]; snprintf(was, sizeof was, "%s", all); snprintf(all, sizeof all, "%s. %.800s", hf, was); }
    static char chat[1 << 16]; snprintf(p, sizeof p, "%s/heard.txt", g_data); slurp(p, chat, sizeof chat); char *tail = chat + strlen(chat); int nl = 0; while (tail > chat && nl < 5) if (*--tail == '\n') nl++;
    snprintf(p, sizeof p, "%s/last", g_oz); FILE *lf = fopen(p, "w"); if (lf) { fputs(last, lf); fclose(lf); }
    for (int i = 0; i < 3; i++) if (!strcmp(ids[i], "approve")) { snprintf(r, cap, "%s", facts[i]); state("FACT-ONLY", line); return 0; }
    if (ids[0][0] && !hf[0]) {      /* RL: quote the fact, or let gemma phrase it? keep what gets accepted; try the other now and then */
        char kf[40], kg[40], ex[16]; snprintf(kf, sizeof kf, "%s:fact", ids[0]); snprintf(kg, sizeof kg, "%s:gemma", ids[0]); int every = cfg("explore", ex, sizeof ex) ? atoi(ex) : 8;
        int fact = wrate(W, kf) > wrate(W, kg);
        int graded = 0; for (const char *c = W; (c = strstr(c, "W | learner:lstm")); c += 8) graded++;
        if (graded >= 20 && wrate(W, "learner:lstm") > wrate(W, "learner:bandit")) fact = !lstm_guess(line);      /* a learner takes over only by a better record */
        if (every > 0 && time(NULL) % every == 0) fact = !fact;
        if (fact) { snprintf(r, cap, "%s", facts[0]); pending(last, "fact", line); state("ARM-FACT", line); return 0; }
    }
    int hard = strlen(line) > 160 || rx(line, "\\b(why|how (do|would|should|can)|plan|design|explain|compare)\\b", NULL, 0);
    static char q[BIG], notes[2000], ans[2000];
    if (ids[0][0] || hf[0]) {
        snprintf(q, sizeof q, "FACTS: %s\nMessage from JB: %s\nWrite short notes: which facts answer the message. Do not invent anything.", all, line); ask("gemma3:1b", q, 120, notes, sizeof notes);
        snprintf(q, sizeof q, "You are OZ, a friendly helper, talking to JB. Recent chat: %.700s\nFACTS: %s\nNOTES: %s\nJB: %s\nAnswer JB in one or two plain sentences using only the facts. No greeting, no flattery.", tail, all, notes, line);
    } else {
        if (hard) return 1;
        snprintf(q, sizeof q, "You are OZ, a friendly helper. You are talking to JB. Recent chat: %.700s\nJB: %s\nReply in one short plain sentence. Claim no actions and no facts.", tail, line);
    }
    int ok = ask("gemma3:1b", q, 150, ans, sizeof ans);
    int bad = !ok || echoes(ans, line) || rx(ans, "claude,|\\bjeb\\b|escalate|\\bI (have|just) (made|created|fixed|sent|started|done)|as an ai|language model", NULL, 0);
    if (!bad && (ids[0][0] || hf[0])) { char v[200]; snprintf(q, sizeof q, "FACTS: %s\nQuestion: %s\nDraft answer: %s\nDoes the draft answer the question and agree with the facts? Reply with one word: YES or NO.", all, line, ans);
        if (ask("gemma3:1b", q, 5, v, sizeof v) && rx(v, "^[^a-z]*no\\b", NULL, 0)) { bad = 1; state("JUDGED-NO", ans); } }
    snprintf(r, cap, "%.500s", !bad ? ans : (ids[0][0] || hf[0]) ? all : "Got it, JB. Noted.");
    if (ids[0][0]) pending(last, "gemma", line);
    snprintf(p, sizeof p, "%s/last_qa", g_oz); FILE *qf = fopen(p, "w"); if (qf) { fprintf(qf, "%.300s\n%s\n", line, r); fclose(qf); }
    return 0;
}
/* held-out questions: how many answers contain the word they must */
static void exam(void) {
    char p[PL + 32], l[400], r[1400], row[120]; snprintf(p, sizeof p, "%s/exam.pdl", g_oz); FILE *f = fopen(p, "r"); int n = 0, ok = 0;
    while (f && fgets(l, sizeof l, f)) { char q[200], want[60]; if (sscanf(l, "Q | %199[^|]| %59[^\n]", q, want) != 2) continue; q[strlen(q) - 1] = 0; int deep_ = brain(q, r, sizeof r); int hit = !deep_ && strcasestr(r, want) != NULL; n++; ok += hit; printf("%s | %s | %.120s\n", hit ? "ok  " : "MISS", q, deep_ ? "(would escalate)" : r); }
    if (f) fclose(f);
    snprintf(p, sizeof p, "%s/exam.tsv", g_oz); snprintf(row, sizeof row, "%ld\t%d\t%d\n", (long)time(NULL), ok, n); append(p, row); printf("EXAM %d of %d\n", ok, n);
}
/* every few hours: a compact picture of OZ goes to the bigger llama "groq" model on the Mac, which reports and suggests. Saved for the Boss and JB. */
static void review(void) {
    char p[PL + 40], mark[PL + 32]; static char bank[BIG / 2], fsm[1 << 17], ex[4000], prompt[BIG], ans[BIG / 2];
    snprintf(p, sizeof p, "%s/bank.pdl", g_oz); slurp(p, bank, 5000); snprintf(p, sizeof p, "%s/fsm.log", g_oz); slurp(p, fsm, sizeof fsm); snprintf(p, sizeof p, "%s/exam.tsv", g_oz); slurp(p, ex, sizeof ex);
    const char *ft = strlen(fsm) > 2500 ? fsm + strlen(fsm) - 2500 : fsm, *et = strlen(ex) > 200 ? ex + strlen(ex) - 200 : ex;
    snprintf(mark, sizeof mark, "%s/thinking", g_data); mkdir(mark, 0700); strcat(mark, "/groz"); FILE *m = fopen(mark, "w"); if (m) { fprintf(m, "%ld\n", (long)time(NULL)); fclose(m); }
    say("Groz is thinking. I sent a compact copy of myself for review, so give it a while.");
    snprintf(prompt, sizeof prompt, "You review OZ, a small voice-chat assistant made of a concept bank, a gemma model and simple tools.\nCONCEPT BANK:\n%s\nRECENT ACTIVITY:\n%s\nEXAM SCORES (time, right, total):\n%s\nWrite a short report: 1) what is weak, 2) three concrete improvements, 3) up to five new CONCEPT rows as CONCEPT | id | keywords | fact, using only facts already shown.", bank, ft, et);
    int ok = ask("llama3-groq-tool-use:8b", prompt, 600, ans, sizeof ans); unlink(mark);
    if (!ok) { say("Groz did not answer this time."); return; }
    char n[80]; time_t t = time(NULL); strftime(n, sizeof n, "oz-review-%F-%H%M.md", localtime(&t)); snprintf(p, sizeof p, "%s/%s", g_out, n); append(p, ans);
    char msg[200]; snprintf(msg, sizeof msg, "Groz finished its review. It is in %s, unchecked.", n); say(msg);
}
/* from the pal loop: at most one review per `review` hours (config row, default 3; 0 = never) */
static void routine(void) {
    char h[16], p[PL + 32]; struct stat st; int hours = cfg("review", h, sizeof h) ? atoi(h) : 3; snprintf(p, sizeof p, "%s/reviewed", g_oz);
    if (hours <= 0 || (!stat(p, &st) && time(NULL) - st.st_mtime < hours * 3600L)) return;
    FILE *f = fopen(p, "w"); if (f) { fputs("x\n", f); fclose(f); }
    if (!fork()) { if (!fork()) { review(); } _exit(0); } wait(NULL);
}
/* learn a skill, and keep it only if it teaches something: a model writes "F | question | answer | key word" lines from the SKILL.md;
 * plain code drops any answer not grounded in the text; OZ is quizzed before and after; the rows stay only if the score rises. */
struct fact { char q[160], a[300], k[40]; };
static int quiz(const struct fact *f, int n) { int ok = 0; static char r[1400]; for (int i = 0; i < n; i++) if (!brain(f[i].q, r, sizeof r) && strcasestr(r, f[i].k)) ok++; return ok; }
static int grounded(const char *answer, const char *text) {
    int all = 0, in = 0; char w[40]; for (const char *c = answer; *c;) { int k = 0; while (*c && !isalpha((unsigned char)*c)) c++; while (isalpha((unsigned char)*c)) { if (k < 39) w[k++] = *c; c++; } w[k] = 0; if (k > 4) { all++; in += strcasestr(text, w) != NULL; } }
    return all > 0 && in * 4 >= all * 3;
}
static void learn(const char *name, char *r, size_t cap) {
    char dir[PL], p[PL + 120], n[64]; static char text[6000], prompt[9000], ans[4000], old[BIG * 2]; struct fact f[5]; int nf = 0, seen = 0;
    snprintf(n, sizeof n, "%.60s", name); safe(n); if (!cfg("skills", dir, sizeof dir)) snprintf(dir, sizeof dir, "%s/../../../.claude/skills", g_house);
    snprintf(p, sizeof p, "%s/%s/SKILL.md", dir, n); slurp(p, text, sizeof text); if (!text[0]) { snprintf(r, cap, "I have no skill called %s.", n); return; }
    snprintf(prompt, sizeof prompt, "TEXT:\n%s\n\nWrite up to 5 F lines a helper should remember from the TEXT, exactly in this form, nothing else:\nF | a short question | one plain sentence answer using words from the TEXT | one key word from that answer\nOnly things stated in the TEXT.", text);
    if (!ask("llama3:latest", prompt, 500, ans, sizeof ans)) { snprintf(r, cap, "The model did not answer."); return; }
    for (char *j = ans; (j = strstr(j, "\n|")); ) *j = ' ';      /* a model often breaks one F line in two */
    for (char *l = ans; l && *l && nf < 5;) { char *e = strchr(l, '\n'); if (e) *e++ = 0;
        if (sscanf(l, " F | %159[^|]| %299[^|]| %39[A-Za-z0-9._-]", f[nf].q, f[nf].a, f[nf].k) == 3) { seen++; if (grounded(f[nf].a, text) && strcasestr(f[nf].a, f[nf].k)) nf++; }
        l = e; }
    if (!nf) { snprintf(r, cap, "I learned nothing from %s: none of the %d facts were really in the skill.", n, seen); return; }
    int before = quiz(f, nf);
    snprintf(p, sizeof p, "%s/bank.pdl", g_oz); slurp(p, old, sizeof old);
    for (int i = 0; i < nf; i++) { char keys[200] = "", q[160], row[700]; snprintf(q, sizeof q, "%s", f[i].q); for (char *t = strtok(q, " ,.?!\"'"); t; t = strtok(NULL, " ,.?!\"'")) { for (char *c = t; *c; c++) *c = (char)tolower((unsigned char)*c);
            if (strlen(t) > 3 && !rx(t, "^(what|when|does|should|would|which|with|from|have|that|this|your|about|there|their)$", NULL, 0) && strlen(keys) + strlen(t) < 190) { strcat(keys, t); strcat(keys, " "); } }
        snprintf(row, sizeof row, "CONCEPT | L%ld-%d | %s | %s\n", (long)time(NULL) % 100000000L, i, keys, f[i].a); append(p, row); }
    int after = quiz(f, nf);
    if (after <= before) { FILE *w = fopen(p, "w"); if (w) { fputs(old, w); fclose(w); } }
    char row[200], lp[PL + 32]; snprintf(lp, sizeof lp, "%s/learned.tsv", g_oz); snprintf(row, sizeof row, "%ld\t%s\t%d\t%d\t%d\t%s\n", (long)time(NULL), n, nf, before, after, after > before ? "kept" : "dropped"); append(lp, row);
    snprintf(r, cap, "Skill %s: %d usable facts of %d. I answered %d before and %d after, so I %s them.", n, nf, seen, before, after, after > before ? "kept" : "dropped");
}
/* present <topic>: plain code picks the house documents that mention the topic most; a model summarises each; one HTML slide page with its sources */
static void esc_html(FILE *w, const char *t) { for (; *t; t++) if (*t == '<') fputs("&lt;", w); else if (*t == '&') fputs("&amp;", w); else fputc(*t, w); }
static void present(const char *topic, char *r, size_t cap) {
    char book[PL + 60], cmd[PL * 2], n[64], p[PL + 160], h[16]; static char files[4000], doc[3500], prompt[5000], sum[1600];
    snprintf(n, sizeof n, "%.40s", topic); for (char *c = n; *c; c++) if (!isalnum((unsigned char)*c)) *c = ' ';
    if (!cfg("book", book, sizeof book)) snprintf(book, sizeof book, "%s/../#.#.calendar-dox/!.HQ-IQ-BOOK", g_house);
    setenv("OZ_BOOK", book, 1); setenv("OZ_WORDS", n, 1); snprintf(cmd, sizeof cmd, "w=$(printf '%%s' \"$OZ_WORDS\" | tr -s ' ' '|' | sed 's/^|//; s/|$//'); [ -n \"$w\" ] && grep -rciwE \"$w\" --include=*.md \"$OZ_BOOK\" | sort -t: -k2 -rn | head -4 | sed 's/:[0-9]*$//'");
    sh(cmd, NULL, files, sizeof files, 60); if (!files[0]) { snprintf(r, cap, "I found no documents about %s.", n); return; }
    char name[80]; snprintf(name, sizeof name, "%.40s", n); for (char *c = name; *c; c++) if (*c == ' ') *c = '-';
    snprintf(p, sizeof p, "%s/present-%s-%ld.html", g_out, name, (long)time(NULL)); FILE *w = fopen(p, "w"); if (!w) return;
    fprintf(w, "<!doctype html><meta charset=utf-8><style>body{background:#111;color:#eee;font:22px sans-serif;margin:0}section{min-height:100vh;box-sizing:border-box;padding:8vh 10vw;border-bottom:2px solid #444}h1,h2{color:#7fd}small{color:#999}pre{white-space:pre-wrap;font:inherit}</style><section><h1>OZ researched: "); esc_html(w, n); fprintf(w, "</h1><p>Summaries by a free model, not checked by anyone.</p></section>");
    int k = 0;
    for (char *f = strtok(files, "\n"); f; f = strtok(NULL, "\n")) {
        slurp(f, doc, sizeof doc); snprintf(prompt, sizeof prompt, "DOCUMENT:\n%s\n\nSummarise what it says about %s in three short bullet lines starting with - . Use only the document.", doc, n);
        if (!ask("llama3:latest", prompt, 220, sum, sizeof sum)) snprintf(sum, sizeof sum, "(the model did not answer)");
        const char *base = strrchr(f, '/'); fprintf(w, "<section><h2>"); esc_html(w, base ? base + 1 : f); fprintf(w, "</h2><pre>"); esc_html(w, sum); fprintf(w, "</pre><small>"); esc_html(w, f); fprintf(w, "</small></section>"); k++;
    }
    fclose(w); (void)h;
    snprintf(r, cap, "I made a slide page about %s from %d house documents: %s. It is unchecked. A video is not made yet.", n, k, strrchr(p, '/') + 1);
}
static void deep(const char *line, const char *model) {
    char m[300], p[PL + 120]; static char q[1200], ans[BIG];
    snprintf(m, sizeof m, "Working on that one with the slow model, %s. Keep talking, I am still listening.", model); say(m); state("DEEP", line);
    snprintf(p, sizeof p, "%s/deep.lock", g_oz); int fd = open(p, O_WRONLY | O_CREAT | O_CLOEXEC, 0600); if (fd >= 0) flock(fd, LOCK_EX);
    snprintf(q, sizeof q, "Answer JB briefly and plainly; say so if you do not know. %s", line); int ok = ask(model, q, 400, ans, sizeof ans); if (fd >= 0) close(fd);
    if (ok && strstr(ans, "```")) { char n[64]; snprintf(n, sizeof n, "answer-%ld.md", (long)time(NULL)); snprintf(p, sizeof p, "%s/%s", g_out, n); append(p, ans); snprintf(ans, sizeof ans, "I put the code in %s. It is untested.", n); }
    snprintf(q, sizeof q, "About your question, %.50s: %.500s", line, ok ? ans : "the slow model did not answer."); say(q); state("DONE", model);
}
static void handle(const char *line) {
    if (rx(line, "^ *(\\[typed\\] *)?(hey +)?(cat|lloyd)\\b", NULL, 0)) return;      /* Lloyd the cat answers those (cat.sh), not OZ */
    char mark[PL + 64], dir[PL + 32], t[PL + 32], b[PL + 32], now[24]; static char r[1400];
    snprintf(dir, sizeof dir, "%s/open", g_oz); mkdir(dir, 0700); snprintf(mark, sizeof mark, "%s/%d", dir, (int)getpid());
    snprintf(t, sizeof t, "%s/thinking", g_data); mkdir(t, 0700); strcat(t, "/oz"); snprintf(b, sizeof b, "%s/busy", g_data); mkdir(b, 0700); strcat(b, "/oz");
    snprintf(now, sizeof now, "%ld\n", (long)time(NULL));
    const char *marks[] = { mark, t, b }; for (int i = 0; i < 3; i++) { FILE *f = fopen(marks[i], "w"); if (f) { fputs(now, f); fclose(f); } }
    reward(line);
    if (tool(line, r, sizeof r)) { state("TOOL", line); say(r); }
    else if (rx(line, "\\b(write|fix|make|code)\\b.*\\b(code|function|script|program)\\b", NULL, 0)) deep(line, "qwen2.5-coder:7b");
    else if (rx(line, "\\b(file|note|jot)\\b", NULL, 0) && model_tool(line, r, sizeof r)) { state("MODELTOOL", line); say(r); }
    else if (brain(line, r, sizeof r)) deep(line, "llama3:latest");
    else { state("BRAIN", line); say(r); }
    unlink(mark); DIR *d = opendir(dir); struct dirent *e; int left = 0; while (d && (e = readdir(d))) left += e->d_name[0] != '.'; if (d) closedir(d); if (!left) { unlink(t); unlink(b); }
}
/* cursor: oz/cursor = "since\nhash\n..."; rows at or after `since` that are not yet hashed are new. One tick at a time (flock). */
static void tick(int fresh) {
    char p[PL + 32], lk[PL + 32], l[2400]; static unsigned long seen[64]; int ns = 0; long since = 0;
    snprintf(lk, sizeof lk, "%s/tick.lock", g_oz); int fd = open(lk, O_WRONLY | O_CREAT | O_CLOEXEC, 0600); if (fd < 0 || flock(fd, LOCK_EX | LOCK_NB)) return;
    snprintf(p, sizeof p, "%s/cursor", g_oz); FILE *c = fopen(p, "r"); if (c && !fresh) { if (fscanf(c, "%ld", &since) != 1) since = 0; while (ns < 64 && fscanf(c, "%lu", &seen[ns]) == 1) ns++; } if (c) fclose(c);
    if (!since) since = time(NULL);
    snprintf(lk, sizeof lk, "%s/standin/OFF", g_data); char h[PL + 16]; snprintf(h, sizeof h, "%s/heard.txt", g_data); FILE *f = fresh || !access(lk, F_OK) ? NULL : fopen(h, "r");
    while (f && fgets(l, sizeof l, f)) {
        long at = atol(l); char *who = strchr(l, '|'), *text = who ? strchr(who + 1, '|') : NULL; if (!text || at < since || !strncmp(who + 1, "said", 4)) continue;
        *text++ = 0; text[strcspn(text, "\n")] = 0; if (!strncmp(text, "[typed] ", 8)) text += 8;
        unsigned long hs = 5381; for (const char *q = text; *q; q++) hs = hs * 33 + (unsigned char)*q; hs += (unsigned long)at;
        int old = 0; for (int i = 0; i < ns; i++) old |= seen[i] == hs; if (old) continue;
        if (at > since) since = at; if (ns == 64) { memmove(seen, seen + 1, sizeof seen - sizeof seen[0]); ns--; } seen[ns++] = hs;
        pid_t a = fork(); if (!a) { if (!fork()) { close(fd); int n = open("/dev/null", O_RDWR); dup2(n, 0); dup2(n, 1); dup2(n, 2); char one[700]; snprintf(one, sizeof one, "%s", text); handle(one); } _exit(0); } if (a > 0) waitpid(a, NULL, 0);
    }
    if (f) fclose(f);
    if ((c = fopen(p, "w"))) { fprintf(c, "%ld\n", since); for (int i = 0; i < ns; i++) fprintf(c, "%lu\n", seen[i]); fclose(c); }
    close(fd);
}
int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: oz_op run|start|tick|handle <line>|tool <line>|brain <line>\n"); return 2; }
    paths(); if (!cfg("out", g_out, sizeof g_out)) snprintf(g_out, sizeof g_out, "%s/Documents/temp/standin-files", getenv("HOME") ? getenv("HOME") : ".");
    mkdir(g_out, 0700);
    if (!strcmp(argv[1], "keeper")) {      /* one tick of keeper.pal: start <data>/busy-truth.sh if it is not running */
        char sc[PL + 32], cmd[PL * 2], out[64]; snprintf(sc, sizeof sc, "%s/busy-truth.sh", g_data); if (access(sc, R_OK)) return 0;
        setenv("KEEP_SC", sc, 1); snprintf(cmd, sizeof cmd, "ps -eo args | grep -qxF \"bash $KEEP_SC\" || { setsid -f bash \"$KEEP_SC\" >/dev/null 2>&1 </dev/null; echo started; }");
        sh(cmd, NULL, out, sizeof out, 20); if (out[0]) puts("keeper started"); return 0; }
    if (!strcmp(argv[1], "keeprun")) {     /* register, then become keeper.pal; one copy */
        char dir[PL + 24], pr[PL + 64], reg[PL + 64], me[16], lk[PL + 32]; snprintf(dir, sizeof dir, "%s/&.widgits/listener", g_house); snprintf(pr, sizeof pr, "%s/&.widgits/tile-picker/system/prisc+x", g_house);
        snprintf(reg, sizeof reg, "%s/&.widgits/_shared-lib/ops/+x/proc_reg_op.+x", g_house); snprintf(me, sizeof me, "%d", (int)getpid()); snprintf(lk, sizeof lk, "%s/keeper.lock", g_oz);
        int one = open(lk, O_WRONLY | O_CREAT, 0600); if (one < 0 || flock(one, LOCK_EX | LOCK_NB)) return 0;
        char *a[] = { reg, g_house, "register", me, "keep", "0", "keeper", "listener", "oz", "keeper.pal", NULL }; run_argv(a, NULL, NULL, 0);
        if (chdir(dir)) return 1; execl(pr, pr, "keeper.pal", (char *)NULL); return 1; }
    if (!strcmp(argv[1], "run")) {      /* for a keeper that runs one command with no shell: register, then become the pal loop */
        char dir[PL + 24], pr[PL + 64], reg[PL + 64], me[16]; snprintf(dir, sizeof dir, "%s/&.widgits/listener", g_house); snprintf(pr, sizeof pr, "%s/&.widgits/tile-picker/system/prisc+x", g_house);
        snprintf(reg, sizeof reg, "%s/&.widgits/_shared-lib/ops/+x/proc_reg_op.+x", g_house); snprintf(me, sizeof me, "%d", (int)getpid());
        char lk[PL + 32]; snprintf(lk, sizeof lk, "%s/run.lock", g_oz); int one = open(lk, O_WRONLY | O_CREAT, 0600);   /* kept across exec: one OZ */
        if (one < 0 || flock(one, LOCK_EX | LOCK_NB)) return 0;
        char *a[] = { reg, g_house, "register", me, "keep", "0", "oz", "listener", "oz", "oz.pal", NULL }; run_argv(a, NULL, NULL, 0);
        if (chdir(dir)) return 1; execl(pr, pr, "oz.pal", (char *)NULL); return 1; }
    static char r[1400]; const char *x = argc > 2 ? argv[2] : "";
    if (!strcmp(argv[1], "start")) { sh("cp -rn \"$H/&.widgits/listener/oz-data/.\" \"$D/oz/\"; test -f \"$D/jobs.pdl\" || cp \"$D/oz/jobs.pdl\" \"$D/jobs.pdl\"", NULL, NULL, 0, 30); tick(1); } else if (!strcmp(argv[1], "tick")) { tick(0); routine(); } else if (!strcmp(argv[1], "handle")) handle(x);
    else if (!strcmp(argv[1], "tool")) { if (!tool(x, r, sizeof r)) return 1; puts(r); } else if (!strcmp(argv[1], "brain")) { puts(brain(x, r, sizeof r) ? "ESCALATE" : r); } else if (!strcmp(argv[1], "seed")) seed(); else if (!strcmp(argv[1], "review")) review(); else if (!strcmp(argv[1], "exam")) exam(); else return 2;
    return 0;
}
