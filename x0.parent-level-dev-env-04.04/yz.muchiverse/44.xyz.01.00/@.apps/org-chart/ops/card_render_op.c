/* card_render_op <house> <art rel under &.widgits/palettes/sprites> <mono 0|1> <name> <subtitle> <out.png> [stat=val]...
 * A TEAR-IT co trading card ("QI card") for any desk entity (egg pet or crew): portrait from a real RMMV sprite.csv tile
 * (nearest-neighbour upscaled; mono=1 renders it black and white only, as a mime), a coloured frame, name, subtitle,
 * and up to 6 "label=value" stat lines. Writes a raw RGBA buffer and shells to ffmpeg for the PNG (same technique as
 * office.c's of_own_make). No ledger read here: the caller already knows the pet's level/xp and passes it as a stat. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CW 400
#define CH 560
#define PL 1024
static unsigned char px[CW * CH * 4];

static void rect(int x, int y, int w, int h, int r, int g, int b) {
    for (int j = y < 0 ? 0 : y; j < y + h && j < CH; j++) for (int i = x < 0 ? 0 : x; i < x + w && i < CW; i++) {
        unsigned char *q = px + 4 * ((size_t)j * CW + i); q[0] = (unsigned char)r; q[1] = (unsigned char)g; q[2] = (unsigned char)b; q[3] = 255; }
}
static void glyph(int c, int x, int y, int s, int r, int g, int b) {      /* 5x7 capitals; unknown chars as '?' */
    static const char set[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789*-_.'?()+&/= ";
    static const unsigned char gl[][7] = {
        {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},
        {14,4,4,4,4,4,14},{7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},
        {14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
        {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,30,1,1,17,14},{6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,2,12},
        {0,21,14,31,14,21,0},{0,0,0,31,0,0,0},{0,0,0,0,0,0,31},{0,0,0,0,0,12,12},{4,4,8,0,0,0,0},{14,17,1,2,4,0,4},{2,4,8,8,8,4,2},{8,4,2,2,2,4,8},{0,4,4,31,4,4,0},{12,18,20,8,21,18,13},{1,1,2,4,8,16,16},
        {0,0,0,0,0,0,0} };
    if (c == ' ' || !c) return;
    const char *q = strchr(set, c >= 'a' && c <= 'z' ? c - 32 : c); if (!q) q = strchr(set, '?');
    int idx = (int)(q - set);
    for (int row = 0; row < 7; row++) for (int b2 = 0; b2 < 5; b2++) if (gl[idx][row] & (16 >> b2)) rect(x + b2 * s, y + row * s, s, s, r, g, b);
}
static void text(const char *t, int cx, int y, int s, int r, int g, int b) {
    int n = (int)strlen(t); int x = cx - (n * 6 - 1) * s / 2;
    for (int i = 0; i < n; i++, x += 6 * s) glyph((unsigned char)t[i], x, y, s, r, g, b);
}

int main(int argc, char **argv) {
    if (argc < 7) { fprintf(stderr, "usage: card_render_op <house> <art> <mono 0|1> <name> <subtitle> <out.png> [label=value]...\n"); return 2; }
    const char *house = argv[1], *art = argv[2]; int mono = atoi(argv[3]); const char *name = argv[4], *sub = argv[5], *out = argv[6];
    if (strlen(name) > 24 || strlen(sub) > 40 || strpbrk(art, "\n") || strchr(art, '|')) return 2;
    char csv[PL + 96]; snprintf(csv, sizeof csv, "%s/&.widgits/palettes/sprites/rmmv/%s/sprite.csv", house, art);
    FILE *f = fopen(csv, "r"); if (!f) { fprintf(stderr, "no art: %s\n", csv); return 3; }
    static unsigned char tile[64 * 64 * 4]; int res = 48, k = 0, r, g, b, a; char l[128];
    while (k < 64 * 64 && fgets(l, sizeof l, f)) if (sscanf(l, "# resolution=%d", &r) == 1) res = r > 0 && r <= 64 ? r : 48;
        else if (sscanf(l, "%d,%d,%d,%d", &r, &g, &b, &a) == 4) { tile[4 * k] = (unsigned char)r; tile[4 * k + 1] = (unsigned char)g; tile[4 * k + 2] = (unsigned char)b; tile[4 * k + 3] = (unsigned char)a; k++; }
    fclose(f); if (k != res * res) { fprintf(stderr, "bad sprite.csv rows\n"); return 3; }

    rect(0, 0, CW, CH, 20, 16, 30); rect(12, 12, CW - 24, CH - 24, 235, 225, 200);      /* parchment inside a dark border */
    rect(12, 12, CW - 24, 36, 40, 30, 70); text("TEAR-IT CO", CW / 2, 24, 3, 255, 215, 90);
    int pw = 300, ph = 300, px0 = (CW - pw) / 2, py0 = 60;
    rect(px0 - 4, py0 - 4, pw + 8, ph + 8, 60, 46, 100);
    for (int j = 0; j < ph; j++) for (int i = 0; i < pw; i++) {
        const unsigned char *s = tile + 4 * ((j * res / ph) * res + i * res / pw); if (s[3] < 128) continue;
        int R = s[0], G = s[1], B = s[2];
        if (mono) { int v = (R * 3 + G * 6 + B) / 10; v = v > 128 ? 255 : 0; R = G = B = v; }
        unsigned char *q = px + 4 * ((size_t)(py0 + j) * CW + (px0 + i)); q[0] = (unsigned char)R; q[1] = (unsigned char)G; q[2] = (unsigned char)B; q[3] = 255;
    }
    text(name, CW / 2, py0 + ph + 16, 3, 20, 16, 30);
    text(sub, CW / 2, py0 + ph + 40, 2, 60, 50, 20);
    int sy = py0 + ph + 64;
    for (int i = 7; i < argc && sy < CH - 20; i++, sy += 20) { char line[64]; snprintf(line, sizeof line, "%.62s", argv[i]); text(line, CW / 2, sy, 2, 40, 30, 70); }

    char raw[PL + 32]; snprintf(raw, sizeof raw, "%s.%d.raw", out, (int)getpid());
    FILE *w = fopen(raw, "wb"); if (!w) return 4;
    fwrite(px, 1, sizeof px, w); fclose(w);
    char cmd[PL * 3]; snprintf(cmd, sizeof cmd, "ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgba -s %dx%d -i '%s' '%s'", CW, CH, raw, out);
    int rc = system(cmd); unlink(raw);
    if (rc != 0 || access(out, F_OK) != 0) { fprintf(stderr, "ffmpeg failed\n"); return 5; }
    printf("wrote %s\n", out); return 0;
}
