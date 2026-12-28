/* mic_level.c - text-included by voice_to_term.c and voice_ear.c (needs run_to(out, argv) and PL): lower the default microphone while recording and put it back. While voice_ear runs it owns the level: mic_busy() keeps everyone else off it (2026-12-28). */
static char g_mickeep[PL];
static void mic_set(const char *v) { char *a[] = { "/usr/bin/env", "pactl", "set-source-volume", "@DEFAULT_SOURCE@", (char *)v, NULL }; run_to("/dev/null", a); }
static void mic_restore(void) {
    if (!g_mickeep[0]) return;
    FILE *f = fopen(g_mickeep, "r"); if (!f) return;
    long v = 0; int ok = fscanf(f, "%ld", &v) == 1; fclose(f);
    if (ok && v > 0 && v <= 98304) { char s[24]; snprintf(s, sizeof s, "%ld", v); mic_set(s); }
    unlink(g_mickeep);
}
static void mic_lower(int pct, const char *data) {
    snprintf(g_mickeep, sizeof g_mickeep, "%.4000s/mic_restore.txt", data); mic_restore();
    char out[PL + 8]; snprintf(out, sizeof out, "%s.q", g_mickeep);
    char *a[] = { "/usr/bin/env", "LC_ALL=C", "pactl", "get-source-volume", "@DEFAULT_SOURCE@", NULL }; int rc = run_to(out, a);
    char b[400] = ""; FILE *f = fopen(out, "r"); if (f) { if (!fgets(b, sizeof b, f)) b[0] = 0; fclose(f); }
    unlink(out); char *c = strchr(b, ':'); if (c) c = strchr(c + 1, ':');                 /* Volume: front-left: 46801 /  71% ... */
    long v = c ? atol(c + 1) : 0; if (rc != 0 || v <= 0 || v * 100 <= (long)pct * 65536) return;
    f = fopen(g_mickeep, "w"); if (!f) return;
    fprintf(f, "%ld\n", v); if (fclose(f) != 0) return;
    char s[16]; snprintf(s, sizeof s, "%d%%", pct); mic_set(s);
}
static int mic_busy(const char *data) { char p[PL + 16]; long pid = 0; snprintf(p, sizeof p, "%.4000s/ear.txt", data); FILE *f = fopen(p, "r"); if (!f) return 0; if (fscanf(f, "%ld", &pid) != 1) pid = 0; fclose(f); return pid > 1 && pid != (long)getpid() && kill((pid_t)pid, 0) == 0; }
