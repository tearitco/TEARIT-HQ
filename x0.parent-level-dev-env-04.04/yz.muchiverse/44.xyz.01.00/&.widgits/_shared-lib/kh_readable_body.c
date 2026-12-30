/* kh_readable_body.c - PURE, text-included (no header): the fill behind a window's body text, chosen from the theme so the text can be read (owner 2026-12-28: gold on the light grey menu body was hard to read).
 * The body used to be the theme bg plus 48 per channel, always. On a dark bg that is fine; on a mid grey bg with light text it removes the contrast (#6b7280 with #eab308 gave 1.3 to 1). Rule: keep bg+48 when its contrast with the text is at
 * least KH_BODY_CONTRAST (4.5, the WCAG AA minimum for body text); otherwise start at bg and step away from the text (darker under light text, lighter under dark text) until it is, or until the end of the range. Case: readable_body. */
#include <math.h>
#include <stdio.h>
#define KH_BODY_CONTRAST 4.5
static double kh_rb_lum(int r, int g, int b) {
    double v[3] = { r / 255.0, g / 255.0, b / 255.0 };
    for (int i = 0; i < 3; i++) v[i] = v[i] <= 0.03928 ? v[i] / 12.92 : pow((v[i] + 0.055) / 1.055, 2.4);
    return 0.2126 * v[0] + 0.7152 * v[1] + 0.0722 * v[2];
}
static double kh_rb_contrast(double a, double b) { return a > b ? (a + 0.05) / (b + 0.05) : (b + 0.05) / (a + 0.05); }
static const char *kh_readable_body_hex(const char *bg, const char *fg) {
    static char out[8]; int c[3], f[3], s[3] = { 0, 0, 0 };
    if (!bg || sscanf(bg, "#%2x%2x%2x", (unsigned *)&c[0], (unsigned *)&c[1], (unsigned *)&c[2]) != 3) return bg ? bg : "#4c4c4c";
    int have = fg && sscanf(fg, "#%2x%2x%2x", (unsigned *)&f[0], (unsigned *)&f[1], (unsigned *)&f[2]) == 3;
    double lf = have ? kh_rb_lum(f[0], f[1], f[2]) : 0; int step = have && lf > kh_rb_lum(c[0], c[1], c[2]) ? -8 : 8;
    for (int k = -1; k < 33; k++) {                                  /* k = -1: the usual bg+48; then bg, bg+-8, ... */
        int d = k < 0 ? 48 : k * step;
        for (int i = 0; i < 3; i++) { s[i] = c[i] + d; if (s[i] < 0) s[i] = 0; if (s[i] > 255) s[i] = 255; }
        if (!have || kh_rb_contrast(lf, kh_rb_lum(s[0], s[1], s[2])) >= KH_BODY_CONTRAST) break;
    }
    snprintf(out, sizeof out, "#%02x%02x%02x", s[0] & 255, s[1] & 255, s[2] & 255); return out;
}
