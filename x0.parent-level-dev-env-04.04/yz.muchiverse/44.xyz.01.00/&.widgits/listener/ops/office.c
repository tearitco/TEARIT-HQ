/* office.c - text-included by voice_ear.c (needs PL, g_house, g_ui, g_data, run_to). Draws the office in the middle of the voice window as a picture: an org chart with one box per person, the person's sprite
 * sitting at a desk, name and busy mark, joined by the reporting lines. JB on top, Boss under JB, Luna beside Boss, everybody else (the workers) below Boss.
 * Art: JB, Boss and the workers are private PNGs (see of_own); Luna and the furniture are the house's own RPG Maker tiles under &.widgits/palettes/sprites/rmmv (each a sprite.csv of r,g,b,a rows). A missing picture is simply not drawn.
 * Output, in <data>/sprites (never in the house, the picture holds the private art): office.raw (RGBA) + office.receipt.txt, at exactly the canvas size the renderer reports in pieces/display/board_view.txt (it does that for a window with a bv_session var),
 * so the pixels land 1:1. Rewritten only when agents.txt or the size changes. */
#define OF_ART "&.widgits/palettes/sprites/rmmv"
typedef struct { int n; unsigned char p[48 * 48 * 4]; } Tile;      /* n: 0 not read yet, 1 ok, -1 missing */
static unsigned char *of_px; static int of_w, of_h;
/* One row of agents.txt: name|busy|job (or name|idle|job; the job column is optional). An agent called "Emma ..." is shown as Emma: line 1 the name, line 2 the job, which is the third column or else
 * the words after "Emma". Used by the office and by the bottom bar, so the two agree. 1 = a row, 0 = not one. The line is cut up in place. */
typedef struct { char name[48], job[80]; int busy; } Agent;
static int of_row(char *l, Agent *a) {
    l[strcspn(l, "\r\n")] = 0;
    char *st = strchr(l, '|'); if (!st || st == l) return 0;
    *st++ = 0; char *job = strchr(st, '|'); if (job) *job++ = 0;
    a->busy = !strcmp(st, "busy");
    while (job && *job == ' ') job++;
    snprintf(a->name, sizeof a->name, "%.47s", l);
    snprintf(a->job, sizeof a->job, "%.79s", job ? job : "");
    if (!strncasecmp(l, "Emma", 4) && (!l[4] || l[4] == ' ')) {
        const char *rest = l + 4; while (*rest == ' ') rest++;
        if (!a->job[0]) snprintf(a->job, sizeof a->job, "%.79s", rest);
        a->name[4] = 0;
    }
    for (char *e = a->job + strlen(a->job); e > a->job && e[-1] == ' ';) *--e = 0;
    return 1;
}

static const Tile *of_tile(const char *rel) {
    static Tile t[20]; static char name[20][64]; static int used; int i;
    for (i = 0; i < used; i++) if (!strcmp(name[i], rel)) return t[i].n > 0 ? &t[i] : NULL;
    if (used == 20) return NULL;
    snprintf(name[used], sizeof name[0], "%s", rel); Tile *e = &t[used++]; e->n = -1;
    char p[PL + 160], l[128]; snprintf(p, sizeof p, "%s/%s/%s/sprite.csv", g_house, OF_ART, rel);
    FILE *f = fopen(p, "r"); if (!f) return NULL;
    int k = 0, r, g, b, a;
    while (k < 48 * 48 && fgets(l, sizeof l, f)) if (sscanf(l, "%d,%d,%d,%d", &r, &g, &b, &a) == 4) { unsigned char *q = e->p + 4 * k++; q[0] = (unsigned char)r; q[1] = (unsigned char)g; q[2] = (unsigned char)b; q[3] = (unsigned char)a; }
    fclose(f); if (k == 48 * 48) e->n = 1;
    return e->n > 0 ? e : NULL;
}
static void of_rect(int x, int y, int w, int h, unsigned rgb) {
    for (int j = y < 0 ? 0 : y; j < y + h && j < of_h; j++) for (int i = x < 0 ? 0 : x; i < x + w && i < of_w; i++) {
        unsigned char *q = of_px + 4 * ((size_t)j * of_w + i); q[0] = (unsigned char)(rgb >> 16); q[1] = (unsigned char)(rgb >> 8); q[2] = (unsigned char)rgb; q[3] = 255; }
}
static void of_blit(const char *rel, int x, int y, int w, int h) {      /* nearest neighbour into a w x h box; transparent pixels stay */
    const Tile *t = of_tile(rel); if (!t || w < 1 || h < 1) return;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        if (x + i < 0 || y + j < 0 || x + i >= of_w || y + j >= of_h) continue;
        const unsigned char *s = t->p + 4 * ((j * 48 / h) * 48 + i * 48 / w); if (s[3] < 128) continue;
        unsigned char *q = of_px + 4 * ((size_t)(y + j) * of_w + x + i); q[0] = s[0]; q[1] = s[1]; q[2] = s[2]; q[3] = 255; }
}
/* 5x7 capitals, one byte per row, bit 4 = left. Lower case is drawn as capitals; anything else unknown as '?'. */
static void of_glyph(int c, int x, int y, int s, unsigned rgb) {
    static const char set[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789*-_.'?()+&";
    static const unsigned char g[][7] = {
        {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},
        {14,4,4,4,4,4,14},{7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},
        {14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
        {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,30,1,1,17,14},{6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,2,12},
        {0,21,14,31,14,21,0},{0,0,0,31,0,0,0},{0,0,0,0,0,0,31},{0,0,0,0,0,12,12},{4,4,8,0,0,0,0},{14,17,1,2,4,0,4},{2,4,8,8,8,4,2},{8,4,2,2,2,4,8},{0,4,4,31,4,4,0},{12,18,20,8,21,18,13} };
    if (c == ' ') return;
    const char *q = strchr(set, c >= 'a' && c <= 'z' ? c - 32 : c); if (!q || !c) q = strchr(set, '?');
    for (int r = 0; r < 7; r++) for (int b = 0; b < 5; b++) if (g[q - set][r] & (16 >> b)) of_rect(x + b * s, y + r * s, s, s, rgb);
}
static void of_text(const char *t, int cx, int y, int maxw, int s, unsigned rgb) {       /* centred on cx, cut to maxw */
    int n = (int)strlen(t), fit = (maxw + s) / (6 * s); if (n > fit) n = fit;
    for (int i = 0, x = cx - (n * 6 - 1) * s / 2; i < n; i++, x += 6 * s) of_glyph((unsigned char)t[i], x, y, s, rgb);
}
/* The sprites of JB, Boss and the Emmas (every agent that is not Boss or Luna, one picture for all) are private art: <data>/sprites/jb.png, boss.png and emma.png, loaded from there at run time and never copied into the house. Converted to what is drawn here: a u x u RGBA picture
 * (transparent margins trimmed, shrunk by averaging, standing on the bottom edge), cached beside the PNG as <name>.<u>.rgba and made again when the PNG is newer. No file = nobody drawn (no stand-in). */
static int of_own_make(const char *png, const char *cache, int u) {
    unsigned char hd[24]; FILE *f = fopen(png, "rb"); if (!f) return -1;
    size_t got = fread(hd, 1, sizeof hd, f); fclose(f);
    if (got != sizeof hd || memcmp(hd, "\x89PNG", 4)) return -1;
    long w = (long)hd[16] << 24 | hd[17] << 16 | hd[18] << 8 | hd[19], h = (long)hd[20] << 24 | hd[21] << 16 | hd[22] << 8 | hd[23];
    if (w < 1 || h < 1 || w > 4096 || h > 4096) return -1;
    char raw[PL + 64], tmp[PL + 64]; snprintf(raw, sizeof raw, "%s.%d.raw", cache, (int)getpid()); snprintf(tmp, sizeof tmp, "%s.%d.t", cache, (int)getpid());
    char *a[] = { "ffmpeg", "-loglevel", "error", "-y", "-i", (char *)png, "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "rgba", raw, NULL };
    size_t need = (size_t)w * h * 4; unsigned char *in = NULL, *out = NULL; int ok = -1;
    if (run_to(NULL, a) == 0 && (f = fopen(raw, "rb"))) { in = (unsigned char *)malloc(need); if (in && fread(in, 1, need, f) != need) { free(in); in = NULL; } fclose(f); }
    unlink(raw);
    long x0 = w, y0 = h, x1 = -1, y1 = -1;
    if (in) for (long y = 0; y < h; y++) for (long x = 0; x < w; x++) if (in[4 * (y * w + x) + 3] >= 128) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    if (x1 >= 0 && (out = (unsigned char *)calloc((size_t)u * u, 4))) {
        long cw = x1 - x0 + 1, ch = y1 - y0 + 1; int dh = u * 15 / 16, dw = (int)(cw * dh / ch);        /* about as tall as the house characters in their tile */
        if (dw > u) { dw = u; dh = (int)(ch * dw / cw); }
        if (dw < 1) dw = 1;
        if (dh < 1) dh = 1;
        for (int j = 0; j < dh; j++) for (int i = 0; i < dw; i++) {
            long ax = x0 + i * cw / dw, bx = x0 + (i + 1) * cw / dw, ay = y0 + j * ch / dh, by = y0 + (j + 1) * ch / dh, r = 0, g = 0, b = 0, n = 0, all = 0;
            if (bx <= ax) bx = ax + 1;
            if (by <= ay) by = ay + 1;
            for (long y = ay; y < by; y++) for (long x = ax; x < bx; x++) { const unsigned char *s = in + 4 * (y * w + x); all++; if (s[3] >= 128) { r += s[0]; g += s[1]; b += s[2]; n++; } }
            if (n * 2 < all || !n) continue;
            unsigned char *q = out + 4 * ((size_t)(u - dh + j) * u + (u - dw) / 2 + i); q[0] = (unsigned char)(r / n); q[1] = (unsigned char)(g / n); q[2] = (unsigned char)(b / n); q[3] = 255;
        }
        if ((f = fopen(tmp, "wb"))) { size_t put = fwrite(out, 4, (size_t)u * u, f); if (!fclose(f) && put == (size_t)u * u && !rename(tmp, cache)) ok = 0; else unlink(tmp); }
    }
    free(in); free(out); return ok;
}
static void of_own(const char *who, int x, int y, int u) {
    char png[PL + 40], cache[PL + 56]; struct stat ps, cs; unsigned char px[96 * 96 * 4];
    snprintf(png, sizeof png, "%s/sprites/%s.png", g_data, who); snprintf(cache, sizeof cache, "%s/sprites/%s.%d.rgba", g_data, who, u);
    if (u > 96 || stat(png, &ps)) return;
    if ((stat(cache, &cs) || cs.st_mtime < ps.st_mtime || cs.st_size != (off_t)u * u * 4) && of_own_make(png, cache, u)) return;
    FILE *f = fopen(cache, "rb"); if (!f) return;
    size_t got = fread(px, 4, (size_t)u * u, f); fclose(f); if (got != (size_t)u * u) return;
    for (int j = 0; j < u; j++) for (int i = 0; i < u; i++) {
        const unsigned char *s = px + 4 * (j * u + i); if (s[3] < 128 || x + i < 0 || y + j < 0 || x + i >= of_w || y + j >= of_h) continue;
        /* TINT GOES HERE (later): an Emma's shirt colour will show how well they do. Recolour the shirt pixels of s for who == "emma" before they are copied; the score then belongs in office()'s signature. */
        unsigned char *q = of_px + 4 * ((size_t)(y + j) * of_w + x + i); q[0] = s[0]; q[1] = s[1]; q[2] = s[2]; q[3] = 255; }
}
/* changes when a private sprite is replaced, added or removed: part of the picture's signature */
static unsigned long of_own_stamp(void) {
    unsigned long v = 0; char p[PL + 40]; struct stat st;
    for (int i = 0; i < 3; i++) { snprintf(p, sizeof p, "%s/sprites/%s.png", g_data, i == 2 ? "emma" : i ? "boss" : "jb"); v = v * 1000003UL + (stat(p, &st) ? 0UL : (unsigned long)st.st_mtime * 31 + (unsigned long)st.st_size + 1); }
    return v;
}
/* Words of t into lines of at most fit characters, broken at spaces (a longer word is split): nothing is ever left out. Returns the new line count. */
static int of_wrap(const char *t, int fit, char out[][32], int n, int max) {
    if (fit > 31) fit = 31;
    if (fit < 1) fit = 1;
    while (*t == ' ') t++;
    while (*t && n < max) {
        int len = (int)strlen(t), c = len;
        if (len > fit) { c = fit; while (c > 0 && t[c] != ' ') c--; if (!c) c = fit; }
        snprintf(out[n++], 32, "%.*s", c, t); t += c; while (*t == ' ') t++;
    }
    return n;
}
/* the lines under a desk: the name (with the busy mark), then the job */
static int of_lines(const Agent *a, int fit, char out[][32]) {
    char nm[56]; snprintf(nm, sizeof nm, "%s%s", a->name, a->busy ? " *" : "");
    int n = of_wrap(nm, fit, out, 0, 12);
    return of_wrap(a->job, fit, out, n, 12);
}
static void of_person(int cx, int y, int bw, int bh, int u, int ts, const Agent *a, const char *art, int boss) {
    int x = cx - bw / 2, lh = 7 * ts + 4;
    of_rect(x, y, bw, bh, a->busy ? 0xffd866 : boss ? 0x7ee787 : 0x8a6d4b);
    of_rect(x + 3, y + 3, bw - 6, bh - 6, boss ? 0x1d4a30 : 0x3b2f22);
    of_blit("SF_Inside_c/037", cx - u / 2, y + 4 - 8 * u / 48, u, u);                /* chair: back, then seat */
    of_blit("SF_Inside_c/053", cx - u / 2, y + 4 + 40 * u / 48, u, u / 2);
    if (art[0] == '@') of_own(art + 1, cx - u / 2, y + 4 + 2 * u / 48, u); else of_blit(art, cx - u / 2, y + 4 + 2 * u / 48, u, u);
    of_blit("Inside_b/197", cx - u * 3 / 4, y + 4 + 36 * u / 48, u * 3 / 2, u * 3 / 4);     /* the desk hides the legs: sitting */
    of_blit(a->busy ? "SF_Inside_c/226" : "SF_Inside_c/225", cx + 14 * u / 48, y + 4 + 29 * u / 48, u * 5 / 8, u * 5 / 8);
    char line[12][32]; int n = of_lines(a, (bw - 6 + ts) / (6 * ts), line);
    int band = y + 64 * u / 48; of_rect(x + 3, band, bw - 6, bh - 3 - (band - y), 0x101010);
    for (int i = 0; i < n; i++) of_text(line[i], cx, band + 4 + i * lh, bw - 6, ts, a->busy ? 0xffd866 : i && strcmp(a->name, "JB") ? 0xc9d6ea : 0xffffff);
}
/* the tallest box among these people: as tall as its lines need */
static int of_tall(const Agent *const *who, int n, int bw, int u, int ts) {
    char line[12][32]; int most = 1;
    for (int i = 0; i < n; i++) { int k = of_lines(who[i], (bw - 6 + ts) / (6 * ts), line); if (k > most) most = k; }
    return 64 * u / 48 + most * (7 * ts + 4) + 6;
}
#define OF_LINE 0xc9b28a
static void office(void) {
    static unsigned long sig; static int ow, oh;
    char p[PL + 80], dir[PL + 8], l[200]; static Agent ag[16]; Agent jb = { "JB", "", 0 }; const Agent *boss = NULL, *luna = NULL, *w[16]; int n = 0, nw = 0, W = 700, H = 760, i, r;
    snprintf(dir, sizeof dir, "%s", g_ui); { char *q = strrchr(dir, '/'); if (!q) return; *q = 0; }
    snprintf(p, sizeof p, "%s/pieces/display/board_view.txt", dir); FILE *f = fopen(p, "r");
    if (f) { int a, b; if (fscanf(f, "%d %d", &a, &b) == 2 && a >= 64 && b >= 64 && a <= 4096 && b <= 4096) { W = a; H = b; } fclose(f); }
    unsigned long h = 5381;
    snprintf(p, sizeof p, "%s/#.desktop/agents.txt", g_house); f = fopen(p, "r");
    while (f && n < 16 && fgets(l, sizeof l, f)) {
        if (!of_row(l, &ag[n])) continue;
        for (const char *c = ag[n].name; *c; c++) h = h * 33 + (unsigned char)*c;
        h = h * 33 + '|';
        for (const char *c = ag[n].job; *c; c++) h = h * 33 + (unsigned char)*c;
        h = h * 33 + (unsigned long)ag[n].busy + 2; n++;
    }
    if (f) fclose(f);
    h = h * 33 + (unsigned long)n + of_own_stamp();
    { char sd[PL + 16]; snprintf(sd, sizeof sd, "%s/sprites", g_data); mkdir(sd, 0700); }      /* the picture holds the private art: it stays out of the house */
    snprintf(p, sizeof p, "%s/sprites/office.raw", g_data);
    if (h == sig && W == ow && H == oh && access(p, R_OK) == 0) return;
    for (i = 0; i < n; i++) {
        if (!boss && !strcasecmp(ag[i].name, "Boss")) boss = &ag[i];
        else if (!luna && !strcasecmp(ag[i].name, "Luna")) luna = &ag[i];
        else w[nw++] = &ag[i];
    }
    unsigned char *np = (unsigned char *)realloc(of_px, (size_t)W * H * 4); if (!np) return;
    of_px = np; of_w = W; of_h = H;
    for (int y = 0; y < H; y += 48) for (int x = 0; x < W; x += 48) of_rect(x, y, 48, 48, ((x + y) / 48) & 1 ? 0x2a2622 : 0x26221f);     /* floor */
    int rows = (nw + 3) / 4, lead = boss || luna;
    int slot = W / 4, bw = slot - 10 > 180 ? 180 : slot - 10;       /* boxes as wide as four in a row allow, for the job lines */
    const Agent *top[1] = { &jb }, *mid[2]; int nm = 0; if (boss) mid[nm++] = boss; if (luna) mid[nm++] = luna;
    /* the biggest that fits the height: sprites at full, three quarter, then half size (u pixels), then small words too; the gap between levels gives way first */
    static const int size[4][2] = { { 96, 2 }, { 72, 2 }, { 48, 2 }, { 48, 1 } };
    int u = 48, ts = 1, gap = 12, h_top = 0, h_mid = 0, h_row[4] = { 0 };
    for (int k = 0; k < 4; k++) {
        u = size[k][0]; ts = size[k][1];
        h_top = of_tall(top, 1, bw, u, ts); h_mid = lead ? of_tall(mid, nm, bw, u, ts) : 0;
        int total = h_top + h_mid;
        for (r = 0; r < rows; r++) { h_row[r] = of_tall(w + r * 4, nw - r * 4 > 4 ? 4 : nw - r * 4, bw, u, ts); total += h_row[r]; }
        int levels = 1 + (lead ? 1 : 0) + rows;
        for (gap = u / 4; gap > 14 && total + levels * gap > H; gap--) ;
        if (total + levels * gap <= H) break;
    }
    int cx = W / 2, y = gap / 2 + 2;
    of_person(cx, y, bw, h_top, u, ts, &jb, "@jb", 1);
    int from = y + h_top; y += h_top + gap;                             /* from: where the line to the next level starts */
    if (lead) {
        int lx = cx + bw + 18;
        if (lx + bw / 2 > W - 2) lx = W - 2 - bw / 2;
        if (boss) {
            of_rect(cx - 1, from, 3, y - from, OF_LINE);
            if (luna) of_rect(cx + bw / 2, y + h_mid / 2 - 1, lx - cx - bw, 3, OF_LINE);        /* Luna: beside Boss */
            of_person(cx, y, bw, h_mid, u, ts, boss, "@boss", 0);
            from = y + h_mid;
        } else of_rect(cx - 1, from, 3, rows ? y + h_mid - from + gap : 0, OF_LINE);
        if (luna) {
            if (!boss) of_rect(cx - 1, y + h_mid / 2 - 1, lx - cx, 3, OF_LINE);
            of_person(lx, y, bw, h_mid, u, ts, luna, "dir_characters/Actor2/106", 0);
        }
        y += h_mid + gap;
    }
    for (r = 0; r < rows; y += h_row[r] + gap, r++) {
        int k = nw - r * 4 > 4 ? 4 : nw - r * 4, x0 = cx - (k - 1) * slot / 2, bus = y - gap / 2;
        of_rect(cx - 1, from, 3, bus - from, OF_LINE);                  /* the trunk runs down the middle, between the desks of full rows */
        int left = x0 < cx ? x0 : cx, right = x0 + (k - 1) * slot > cx ? x0 + (k - 1) * slot : cx;
        of_rect(left - 1, bus - 1, right - left + 3, 3, OF_LINE);
        for (i = 0; i < k; i++) { of_rect(x0 + i * slot - 1, bus, 3, y - bus, OF_LINE); of_person(x0 + i * slot, y, bw, h_row[r], u, ts, w[r * 4 + i], "@emma", 0); }
        from = bus;
    }
    char tmp[PL + 96];
    snprintf(tmp, sizeof tmp, "%s/sprites/office.receipt.t", g_data); f = fopen(tmp, "w"); if (!f) return;
    fprintf(f, "frame_w=%d\nframe_h=%d\n", W, H); fclose(f);
    { char rc[PL + 96]; snprintf(rc, sizeof rc, "%s/sprites/office.receipt.txt", g_data); if (rename(tmp, rc)) { unlink(tmp); return; } }
    snprintf(tmp, sizeof tmp, "%s/sprites/office.raw.t", g_data); f = fopen(tmp, "wb"); if (!f) return;
    size_t need = (size_t)W * H * 4, put = fwrite(of_px, 1, need, f);
    if (fclose(f) || put != need || rename(tmp, p)) { unlink(tmp); return; }
    sig = h; ow = W; oh = H;
}
