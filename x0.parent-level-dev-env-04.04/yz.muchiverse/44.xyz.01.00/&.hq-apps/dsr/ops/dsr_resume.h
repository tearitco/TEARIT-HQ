/* dsr_resume.h - for the test players only (2026-12-29). The desk reads its ledger from the first row at every press; a robot presses many thousand times.
 * dsr_keep() puts the game away as it stood after the last row, before the closing steps; dsr_resume() brings it back when the ledger still begins
 * with those rows, so only new rows are read. dsr_resume_off = 1 reads everything again: the players compare the two (rule 70 in dsr_rules_check.h). */
static Dsr dsr_kept; static DsrSeat dsr_keptseat[DSR_SEATS]; static char dsr_keptpkg[1024], dsr_kepttail[256]; static long dsr_keptat; static int dsr_resume_off;
static long dsr_keeptail(FILE *f, long at, char *out) { long n = at < 256 ? at : 256; fseek(f, at - n, SEEK_SET); memset(out, 0, 256); return fread(out, 1, (size_t)n, f) == (size_t)n ? n : -1; }
static long dsr_resume(const char *pkg, Dsr *d, DsrSeat *room) {
    if (dsr_resume_off || !dsr_keptat || strcmp(pkg, dsr_keptpkg)) return 0;
    char path[4096], tail[256]; snprintf(path, sizeof path, "%s/state/ledger.txt", pkg); FILE *f = fopen(path, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long size = ftell(f); int same = size >= dsr_keptat && dsr_keeptail(f, dsr_keptat, tail) > 0 && !memcmp(tail, dsr_kepttail, 256); fclose(f);
    if (!same) return 0;
    memcpy(d, &dsr_kept, sizeof *d); memcpy(room, dsr_keptseat, sizeof dsr_keptseat); d->seats = room; return dsr_keptat;
}
static void dsr_keep(FILE *was, const Dsr *d) {
    (void)was; if (dsr_resume_off) return;
    extern const char *dsr_resume_pkg; char path[4096]; snprintf(path, sizeof path, "%s/state/ledger.txt", dsr_resume_pkg); FILE *f = fopen(path, "rb"); if (!f) return;
    fseek(f, 0, SEEK_END); long size = ftell(f); if (size > 0 && dsr_keeptail(f, size, dsr_kepttail) > 0) { dsr_keptat = size; snprintf(dsr_keptpkg, sizeof dsr_keptpkg, "%s", dsr_resume_pkg); memcpy(&dsr_kept, d, sizeof *d); memcpy(dsr_keptseat, d->seats, sizeof dsr_keptseat); }
    fclose(f);
}
