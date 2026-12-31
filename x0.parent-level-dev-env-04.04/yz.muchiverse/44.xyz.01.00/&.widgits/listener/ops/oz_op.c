/* oz_op - OZ, the second Boss: listener, tools and brain (the pal loop &.widgits/listener/oz.pal drives it). Data: <data>/oz/.
 *   oz_op start            remember "from now"                    oz_op tick     hand every new owner line to its own process
 *   oz_op handle "<line>"  tool, else brain, else a slow model    oz_op tool "<line>"   |   oz_op brain "<line>"
 * Never deaf: tick only dispatches; slow work lives in the handle processes. Off: the file <data>/standin/OFF. */
#include "oz_common.c"
static char g_out[PL + 40];
static void say(const char *text) {
    char f[PL], lk[PL + 32], bin[PL + 64]; if (cfg("say", f, sizeof f)) { append(f, text); append(f, "\n"); return; }
    snprintf(lk, sizeof lk, "%s/say.lock", g_oz); int fd = open(lk, O_WRONLY | O_CREAT | O_CLOEXEC, 0600); if (fd >= 0) flock(fd, LOCK_EX);
    snprintf(bin, sizeof bin, "%s/&.widgits/listener/ops/+x/voice_say.+x", g_house);
    char *a[] = { "timeout", "300", bin, "--fast", "--as", "oz", "--voice", "oz-voice", "--max-chars", "600", "--text", (char *)text, NULL }; run_argv(a, NULL, NULL, 0);
    if (fd >= 0) close(fd);
}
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
static int tool(const char *line, char *r, size_t cap) {
    char low[700]; size_t n = 0; for (; line[n] && n < sizeof low - 1; n++) low[n] = (char)tolower((unsigned char)line[n]); low[n] = 0;
    regmatch_t m[8]; char a[120], b[600], p[PL + 120];
    char *s = low; while (rx(s, "^ *(hai|hey|please|pls|oz)[ ,:!]+", m, 1)) s += m[0].rm_eo;
    if (rx(s, "^(set|change) ([a-z0-9_-]+) ([a-z0-9_-]+)( to)? ([a-z0-9._-]+)[.!]?$", m, 6)) { char k[40], v[80]; group(s, m[2], a, sizeof a); group(s, m[3], k, sizeof k); group(s, m[5], v, sizeof v); if (pdl_edit(a, k, v, r, cap)) return 1; }
    if (rx(s, "^(show )?([a-z0-9_-]+) settings", m, 3)) { group(s, m[2], a, sizeof a); if (pdl_edit(a, NULL, NULL, r, cap)) return 1; }
    if (strlen(s) < 80 && rx(s, "\\b(one|1|two|2) notes?\\b", m, 2)) return pdl_edit("hum", "notes", rx(s, "\\b(one|1) notes?\\b", NULL, 0) ? "1" : "2", r, cap);
    if (rx(s, "^(remember|learn|teach yourself) (that )?([a-z0-9 ]+) means (.+)$", m, 5)) { char keys[120], row[900]; group(s, m[3], keys, sizeof keys); group(s, m[4], b, sizeof b); for (char *c = b; *c; c++) if (*c == '|') *c = ' ';
        snprintf(p, sizeof p, "%s/bank.pdl", g_oz); snprintf(row, sizeof row, "CONCEPT | taught%ld | %s | %.380s\n", (long)time(NULL), keys, b); append(p, row); snprintf(r, cap, "Learned it. When you say %s I will use that.", keys); return 1; }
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
/* does the answer just say the owner's words back? more than half of its longer words are in the line */
static int echoes(const char *ans, const char *line) {
    int all = 0, same = 0; char low[900], w[40]; size_t n = 0; for (; line[n] && n < sizeof low - 1; n++) low[n] = (char)tolower((unsigned char)line[n]); low[n] = 0;
    for (const char *c = ans; *c;) { int k = 0; while (*c && !isalpha((unsigned char)*c)) c++; while (isalpha((unsigned char)*c)) { if (k < 39) w[k++] = (char)tolower((unsigned char)*c); c++; } w[k] = 0; if (k > 3) { all++; same += strstr(low, w) != NULL; } }
    return all > 3 && same * 2 > all;
}
static int brain(const char *line, char *r, size_t cap) {
    char p[PL + 32], l[900], ids[3][24] = { "", "", "" }, facts[3][400] = { "", "", "" }, words[64][24]; double score[3] = { 0, 0, 0 }; int nw = 0;
    for (const char *c = line; *c && nw < 64;) { int k = 0; while (*c && !isalpha((unsigned char)*c)) c++; while (isalpha((unsigned char)*c)) { if (k < 23) words[nw][k++] = (char)tolower((unsigned char)*c); c++; } if (k) words[nw++][k] = 0; }
    static char W[BIG]; snprintf(p, sizeof p, "%s/weights.pdl", g_oz); slurp(p, W, sizeof W);
    if (rx(line, "\\b(good|no|bad) oz\\b", NULL, 0)) {
        char last[200], one[24]; int off = 0, k, good = rx(line, "\\bgood oz\\b", NULL, 0); snprintf(l, sizeof l, "%s/last", g_oz); slurp(l, last, sizeof last);
        while (sscanf(last + off, "%23s%n", one, &k) == 1) { off += k; char row[80]; snprintf(row, sizeof row, "W | %s | %d\n", one, good); append(p, row); }
        snprintf(r, cap, "Noted. I will use that idea %s.", good ? "more" : "less"); return 0; }
    snprintf(p, sizeof p, "%s/bank.pdl", g_oz); FILE *f = fopen(p, "r");
    while (f && fgets(l, sizeof l, f)) {
        char id[24], keys[200], fact[400]; if (sscanf(l, "CONCEPT | %23s | %199[^|]| %399[^\n]", id, keys, fact) != 3) continue;
        int hit = 0; for (char *t = strtok(keys, " "); t; t = strtok(NULL, " ")) for (int i = 0; i < nw; i++) if (!strcmp(t, words[i])) { hit++; break; }
        if (!hit) continue; int good = 1, all = 2; char tag[40]; snprintf(tag, sizeof tag, "W | %s | ", id); for (char *q = W; (q = strstr(q, tag)); q += strlen(tag)) { good += q[strlen(tag)] == '1'; all++; }
        double s = (double)hit * good / all; for (int i = 0; i < 3; i++) if (s > score[i]) { for (int j = 2; j > i; j--) { score[j] = score[j - 1]; strcpy(ids[j], ids[j - 1]); strcpy(facts[j], facts[j - 1]); } score[i] = s; strcpy(ids[i], id); strcpy(facts[i], fact); break; }
    }
    if (f) fclose(f);
    char all[1400], last[90]; snprintf(all, sizeof all, "%s %s %s", facts[0], facts[1], facts[2]); snprintf(last, sizeof last, "%s %s %s", ids[0], ids[1], ids[2]);
    snprintf(p, sizeof p, "%s/last", g_oz); FILE *lf = fopen(p, "w"); if (lf) { fputs(last, lf); fclose(lf); }
    int hard = strlen(line) > 160 || rx(line, "\\b(why|how (do|would|should|can)|plan|design|explain|compare)\\b", NULL, 0);
    static char q[BIG], notes[2000], ans[2000];
    if (ids[0][0]) {
        snprintf(q, sizeof q, "FACTS: %s\nMessage from JB: %s\nWrite short notes: which facts answer the message. Do not invent anything.", all, line); ask("gemma3:1b", q, 120, notes, sizeof notes);
        snprintf(q, sizeof q, "You are OZ, a friendly helper, talking to JB. FACTS: %s\nNOTES: %s\nJB: %s\nAnswer JB in two or three natural sentences using only the facts.", all, notes, line);
    } else {
        if (hard) return 1;
        snprintf(q, sizeof q, "You are OZ, a friendly helper. You are talking to JB.\nJB: %s\nReply in one short friendly sentence. Claim no actions and no facts.", line);
    }
    int ok = ask("gemma3:1b", q, 150, ans, sizeof ans);
    int bad = !ok || echoes(ans, line) || rx(ans, "claude,|\\bjeb\\b|escalate|\\bI (have|just) (made|created|fixed|sent|started|done)|as an ai|language model", NULL, 0);
    snprintf(r, cap, "%.500s", !bad ? ans : ids[0][0] ? all : "Got it, JB. Noted.");
    return 0;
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
    char mark[PL + 64], dir[PL + 32], t[PL + 32], b[PL + 32], now[24]; static char r[1400];
    snprintf(dir, sizeof dir, "%s/open", g_oz); mkdir(dir, 0700); snprintf(mark, sizeof mark, "%s/%d", dir, (int)getpid());
    snprintf(t, sizeof t, "%s/thinking", g_data); mkdir(t, 0700); strcat(t, "/oz"); snprintf(b, sizeof b, "%s/busy", g_data); mkdir(b, 0700); strcat(b, "/oz");
    snprintf(now, sizeof now, "%ld\n", (long)time(NULL));
    const char *marks[] = { mark, t, b }; for (int i = 0; i < 3; i++) { FILE *f = fopen(marks[i], "w"); if (f) { fputs(now, f); fclose(f); } }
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
    if (!strcmp(argv[1], "run")) {      /* for a keeper that runs one command with no shell: register, then become the pal loop */
        char dir[PL + 24], pr[PL + 64], reg[PL + 64], me[16]; snprintf(dir, sizeof dir, "%s/&.widgits/listener", g_house); snprintf(pr, sizeof pr, "%s/&.widgits/tile-picker/system/prisc+x", g_house);
        snprintf(reg, sizeof reg, "%s/&.widgits/_shared-lib/ops/+x/proc_reg_op.+x", g_house); snprintf(me, sizeof me, "%d", (int)getpid());
        char lk[PL + 32]; snprintf(lk, sizeof lk, "%s/run.lock", g_oz); int one = open(lk, O_WRONLY | O_CREAT, 0600);   /* kept across exec: one OZ */
        if (one < 0 || flock(one, LOCK_EX | LOCK_NB)) return 0;
        char *a[] = { reg, g_house, "register", me, "keep", "0", "oz", "listener", "oz", "oz.pal", NULL }; run_argv(a, NULL, NULL, 0);
        if (chdir(dir)) return 1; execl(pr, pr, "oz.pal", (char *)NULL); return 1; }
    static char r[1400]; const char *x = argc > 2 ? argv[2] : "";
    if (!strcmp(argv[1], "start")) { sh("cp -rn \"$H/&.widgits/listener/oz-data/.\" \"$D/oz/\"; test -f \"$D/jobs.pdl\" || cp \"$D/oz/jobs.pdl\" \"$D/jobs.pdl\"", NULL, NULL, 0, 30); tick(1); } else if (!strcmp(argv[1], "tick")) tick(0); else if (!strcmp(argv[1], "handle")) handle(x);
    else if (!strcmp(argv[1], "tool")) { if (!tool(x, r, sizeof r)) return 1; puts(r); } else if (!strcmp(argv[1], "brain")) { puts(brain(x, r, sizeof r) ? "ESCALATE" : r); } else return 2;
    return 0;
}
