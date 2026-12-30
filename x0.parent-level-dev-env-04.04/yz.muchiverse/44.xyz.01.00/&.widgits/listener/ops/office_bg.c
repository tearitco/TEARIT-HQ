/* office_bg.c - the wall of windows behind the desks and the sign over one desk. Included by office.c after of_text.
 * Everything it shows is in @.apps/org-chart/office_bg.pdl; the art is &.widgits/palettes/sprites/office_bg/<name>/sprite.csv ("# size=W H", then r,g,b,a rows), cut from the house's RPG Maker sheets.
 * It owns no timer: ofb_sig() says when the picture would differ (sky phase, fade step, ship move) and office() redraws on that. */
#define OFB_ART 16
#define OFB_ROWS 16
typedef struct { char name[32]; int w, h; unsigned char *p; } ObArt;
typedef struct { int at, ships; char art[32]; long tint, lit; } ObSky;
typedef struct { char art[32]; int y, speed, size; long tint; } ObShip;
typedef struct { char art[32]; int x, h; } ObCity;
static struct {
    time_t mt; off_t sz; int on, roam_s, roam_px, ww, wh, gap, fade, steps, drift, period, at, nsky, nship, ncity; char wall[32], frame[32], sign_style[48], sign_text[24], sign_icon[32];
    ObSky sky[OFB_ROWS]; ObShip ship[OFB_ROWS]; ObCity city[OFB_ROWS];
} ob;
static struct { int cur, prev, k, ships; long move; } obs;      /* what the clock says now */

static const ObArt *ofb_art(const char *name) {      /* its own cache: of_tile's 32 places belong to the desks */
    static ObArt a[OFB_ART]; static int used; int i;
    for (i = 0; i < used; i++) if (!strcmp(a[i].name, name)) return a[i].p ? &a[i] : NULL;
    if (used == OFB_ART) return NULL;
    ObArt *e = &a[used++]; snprintf(e->name, sizeof e->name, "%s", name); e->p = NULL;
    char p[PL + 160], l[128]; snprintf(p, sizeof p, "%s/%s/office_bg/%s/sprite.csv", g_house, OF_ART, name);
    FILE *f = fopen(p, "r"); if (!f) return NULL;
    long k = 0, n = 0; int r, g, b, al; unsigned char *d = NULL;
    while (fgets(l, sizeof l, f)) {
        if (!d && sscanf(l, "# size=%d %d", &r, &g) == 2 && r > 0 && g > 0 && r <= 512 && g <= 512) { e->w = r; e->h = g; n = (long)r * g; d = (unsigned char *)malloc((size_t)n * 4); }
        else if (d && k < n && sscanf(l, "%d,%d,%d,%d", &r, &g, &b, &al) == 4) { unsigned char *q = d + 4 * k++; q[0] = (unsigned char)r; q[1] = (unsigned char)g; q[2] = (unsigned char)b; q[3] = (unsigned char)al; }
    }
    fclose(f); if (!d || k != n) { free(d); return NULL; }
    e->p = d; return e;
}
static int ofb_hhmm(const char *s) { int h, m; return sscanf(s, "%d:%d", &h, &m) == 2 && h >= 0 && h < 24 && m >= 0 && m < 60 ? h * 60 + m : -1; }
static void ofb_load(void) {      /* read again only when the file changed */
    char p[PL + 80], l[256]; struct stat s; snprintf(p, sizeof p, "%s/@.apps/org-chart/office_bg.pdl", g_house);
    if (stat(p, &s)) { ob.on = 0; ob.mt = 0; return; }
    if (ob.on && s.st_mtime == ob.mt && s.st_size == ob.sz) return;
    FILE *f = fopen(p, "r"); if (!f) return;
    memset(&ob, 0, sizeof ob); ob.on = 1; ob.mt = s.st_mtime; ob.sz = s.st_size; ob.at = -1; ob.period = 264;
    while (fgets(l, sizeof l, f)) {
        if (l[0] == '#') continue;
        char *c[8]; int n = 0; l[strcspn(l, "\r\n")] = 0;
        for (char *q = l; q && n < 8; n++) { char *e = strchr(q, '|'); if (e) *e++ = 0; while (*q == ' ') q++; char *z = q + strlen(q); while (z > q && z[-1] == ' ') *--z = 0; c[n] = q; q = e; }
        if (n < 2) continue;
        if (!strcmp(c[0], "WALL")) snprintf(ob.wall, 32, "%s", c[1]);
        else if (!strcmp(c[0], "WINDOW") && n >= 5) { ob.ww = atoi(c[1]); ob.wh = atoi(c[2]); ob.gap = atoi(c[3]); snprintf(ob.frame, 32, "%s", c[4]); }
        else if (!strcmp(c[0], "SKY") && n >= 7 && ob.nsky < OFB_ROWS && ofb_hhmm(c[1]) >= 0) { ObSky *k = &ob.sky[ob.nsky++]; k->at = ofb_hhmm(c[1]); snprintf(k->art, 32, "%s", c[3]); k->tint = strtol(c[4], NULL, 16); k->lit = c[5][0] == '-' ? -1 : strtol(c[5], NULL, 16); k->ships = atoi(c[6]); }
        else if (!strcmp(c[0], "FADE") && n >= 3) { ob.fade = atoi(c[1]); ob.steps = atoi(c[2]); }
        else if (!strcmp(c[0], "DRIFT")) ob.drift = atoi(c[1]);
        else if (!strcmp(c[0], "ROAM") && n >= 3) { ob.roam_s = atoi(c[1]); ob.roam_px = atoi(c[2]); }
        else if (!strcmp(c[0], "SHIP") && n >= 6 && ob.nship < OFB_ROWS) { ObShip *h = &ob.ship[ob.nship++]; snprintf(h->art, 32, "%s", c[1]); h->y = atoi(c[2]); h->speed = atoi(c[3]); h->size = atoi(c[4]); h->tint = strtol(c[5], NULL, 16); }
        else if (!strcmp(c[0], "PERIOD") && atoi(c[1]) > 0) ob.period = atoi(c[1]);
        else if (!strcmp(c[0], "CITY") && n >= 4 && ob.ncity < OFB_ROWS) { ObCity *t = &ob.city[ob.ncity++]; snprintf(t->art, 32, "%s", c[1]); t->x = atoi(c[2]); t->h = atoi(c[3]); }
        else if (!strcmp(c[0], "SIGN") && n >= 4) { snprintf(ob.sign_style, sizeof ob.sign_style, "%s", c[1]); snprintf(ob.sign_text, sizeof ob.sign_text, "%s", c[2]); snprintf(ob.sign_icon, 32, "%s", c[3]); }
        else if (!strcmp(c[0], "AT")) ob.at = ofb_hhmm(c[1]);
    }
    fclose(f);
}
/* reads the data and the clock; the number changes exactly when the wall would look different */
static unsigned long ofb_sig(void) {
    ofb_load(); memset(&obs, 0, sizeof obs);
    if (!ob.on) return 0;
    unsigned long h = (unsigned long)ob.mt * 31UL + (unsigned long)ob.sz;
    if (!ob.nsky) return h;
    time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm);
    int now_m = ob.at >= 0 ? ob.at : tm.tm_hour * 60 + tm.tm_min, best = 1 << 30;
    for (int i = 0; i < ob.nsky; i++) { int since = (now_m - ob.sky[i].at + 1440) % 1440; if (since < best) { best = since; obs.cur = i; } }
    obs.prev = obs.cur; obs.k = ob.steps;
    if (ob.fade > 0 && ob.steps > 0 && best < ob.fade) {      /* the one before it is still going out */
        int before = 1 << 30;
        for (int i = 0; i < ob.nsky; i++) { int since = (ob.sky[obs.cur].at - ob.sky[i].at + 1440) % 1440; if (since && since < before) { before = since; obs.prev = i; } }
        obs.k = best * ob.steps / ob.fade;
    }
    obs.ships = ob.sky[obs.cur].ships < ob.nship ? ob.sky[obs.cur].ships : ob.nship;
    if (obs.ships > 0 && ob.drift > 0 && ob.at < 0) obs.move = (long)(t / ob.drift);
    return ((h * 33 + (unsigned long)obs.cur) * 33 + (unsigned long)obs.k) * 1000003UL + (unsigned long)obs.move;
}
static void ofb_put(int x, int y, int r, int g, int b) { if (x < 0 || y < 0 || x >= of_w || y >= of_h) return; unsigned char *q = of_px + 4 * ((size_t)y * of_w + x); q[0] = (unsigned char)r; q[1] = (unsigned char)g; q[2] = (unsigned char)b; q[3] = 255; }
static int ofb_mix(int a, int b) { return ob.steps > 0 ? a + (b - a) * obs.k / ob.steps : b; }      /* from the sky before to the sky now */
static const unsigned char *ofb_at(const ObArt *a, int x, int y) { return a->p + 4 * ((size_t)y * a->w + x); }
/* a picture scaled into dw x dh, clipped to the box c; tint multiplies; pixels of blue glass take the lit colour */
static void ofb_stamp(const ObArt *a, int x, int y, int dw, int dh, const OlRect *c, long tint, long lit) {
    if (!a || dw < 1 || dh < 1) return;
    for (int j = 0; j < dh; j++) for (int i = 0; i < dw; i++) {
        int px = x + i, py = y + j; if (px < c->x || py < c->y || px >= c->x + c->w || py >= c->y + c->h) continue;
        const unsigned char *s = ofb_at(a, i * a->w / dw, j * a->h / dh); if (s[3] < 128) continue;
        if (lit >= 0 && s[2] > s[0] + 20) ofb_put(px, py, lit >> 16 & 255, lit >> 8 & 255, lit & 255);
        else ofb_put(px, py, s[0] * (int)(tint >> 16 & 255) / 255, s[1] * (int)(tint >> 8 & 255) / 255, s[2] * (int)(tint & 255) / 255);
    }
}
static long ofb_blend(long a, long b) { return (long)ofb_mix(a >> 16 & 255, b >> 16 & 255) << 16 | (long)ofb_mix(a >> 8 & 255, b >> 8 & 255) << 8 | ofb_mix(a & 255, b & 255); }
/* the height of wall wanted for windows of height wh */
static int ofb_band(int wh) { return ob.on && ob.wh > 0 && ob.ww > 0 ? wh + 16 : 0; }
static void ofb_wall(int y0, int band) {
    if (!ob.on || band < 24) return;
    int wh = band - 16, ww = ob.ww * wh / ob.wh, gap = ob.gap, n = (of_w - gap) / (ww + gap); if (n < 1) return;
    OlRect all = { 0, y0, of_w, band }; const ObArt *wall = ofb_art(ob.wall), *frame = ofb_art(ob.frame);
    if (wall) for (int y = y0; y < y0 + band; y += wall->h) for (int x = 0; x < of_w; x += wall->w) ofb_stamp(wall, x, y, wall->w, wall->h, &all, 0xffffff, -1);
    of_rect(0, y0 + band - 3, of_w, 3, 0x101010);
    const ObSky *now = ob.nsky ? &ob.sky[obs.cur] : NULL, *was = ob.nsky ? &ob.sky[obs.prev] : NULL;
    const ObArt *s1 = now ? ofb_art(now->art) : NULL, *s0 = was ? ofb_art(was->art) : NULL;
    long tint = now ? ofb_blend(was->tint, now->tint) : 0xffffff, lit = now ? now->lit : -1;
    if (lit >= 0) lit = ofb_blend(was->lit >= 0 ? was->lit : was->tint, lit);
    for (int w = 0, x = (of_w - n * ww - (n - 1) * gap) / 2; w < n; w++, x += ww + gap) {
        OlRect g = { x + 2, y0 + 8 + 2, ww - 4, wh - 4 };
        if (s1 && s0) for (int j = 0; j < g.h; j++) for (int i = 0; i < g.w; i++) {      /* one sky across all the windows; every other copy is mirrored, so there is no seam */
            int px = g.x + i, u = px % (2 * s1->w), v = j * s1->h / g.h; if (u >= s1->w) u = 2 * s1->w - 1 - u;
            const unsigned char *a = ofb_at(s0, u * s0->w / s1->w, v * s0->h / s1->h), *b = ofb_at(s1, u, v);
            ofb_put(px, g.y + j, ofb_mix(a[0], b[0]), ofb_mix(a[1], b[1]), ofb_mix(a[2], b[2]));
        }
        for (int at = 0; at < g.x + g.w; at += ob.period) for (int i = 0; i < ob.ncity; i++) {
            const ObArt *a = ofb_art(ob.city[i].art); if (!a) continue;
            int h = g.h * ob.city[i].h / 100, cw = a->w * h / a->h;
            ofb_stamp(a, at + ob.city[i].x, g.y + g.h - h, cw, h, &g, tint, lit);
        }
        for (int i = 0; i < obs.ships; i++) {
            const ObShip *sh = &ob.ship[i]; const ObArt *a = ofb_art(sh->art); if (!a) continue;
            int sw = a->w * sh->size / 100 * wh / 96, shh = a->h * sh->size / 100 * wh / 96, span = of_w + sw;
            long at = ((i * 263L + obs.move % span * sh->speed) % span + span) % span - sw;
            ofb_stamp(a, (int)at, g.y + g.h * sh->y / 100, sw, shh, &g, sh->tint, -1);
        }
        if (frame) for (int j = 0; j < wh; j++) for (int i = 0; i < ww; i++) {
            const unsigned char *s = ofb_at(frame, i * frame->w / ww, j * frame->h / wh); if (s[3] < 128 || s[2] > s[0] + 8) continue;      /* see through the glass: the frame is warm grey, the glass blue */
            ofb_put(x + i, y0 + 8 + j, s[0], s[1], s[2]);
        }
    }
}
#define OFB_SIGN_H 22
/* centred over the desk r: the icon, then the words, on a dark plate */
static void ofb_sign(const OlRect *r) {
    const ObArt *a = ofb_art(ob.sign_icon); int tw = ((int)strlen(ob.sign_text) * 6 - 1) * 2, iw = a ? 20 : 0, w = iw + tw + 10, x = r->x + r->w / 2 - w / 2, y = r->y - OFB_SIGN_H;
    if (x > of_w - w) x = of_w - w;
    if (x < 0) x = 0;
    of_rect(x, y, w, 20, 0xc9b28a); of_rect(x + 1, y + 1, w - 2, 18, 0x101010);
    OlRect c = { x, y, w, 20 }; if (a) ofb_stamp(a, x + 3, y + 2, 16, 16, &c, 0xffffff, -1);
    of_text(ob.sign_text, x + 3 + iw + tw / 2 + 1, y + 3, tw, 2, 0xffffff);
}
