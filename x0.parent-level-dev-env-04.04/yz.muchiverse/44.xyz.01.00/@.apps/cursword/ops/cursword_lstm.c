/* cursword_lstm.c - a very small LSTM (heap memory) that ranks Cursword's replies from the same reward rows. Text-included by cursword_learn.c.
 * words -> 64 hashed buckets -> 8 numbers -> LSTM of 16 -> one score per reply. Trained only when a reward row arrives (LSTM_STEPS steps on it and as many on earlier rewards, niced),
 * never on a timer. The weights file is a cache: weights = f(seeded start, reward rows in order), so deleting it and replaying gives the same bytes. */
#define LV 64
#define LE 8
#define LH 16
#define LSTM_T 16
#define LSTM_STEPS 8
typedef struct { uint32_t magic, cfg, rows; int n, len; } LHead;
typedef struct { int n, len; float *p; float *emb, *W, *b, *Wo, *bo; } Lstm;

static uint32_t fnv(const char *s, uint32_t h) { for (; *s; s++) h = (h ^ (unsigned char)*s) * 16777619u; return h; }
/* offsets into one parameter block, so the cache is one write */
static void lstm_map(Lstm *m, float *p) {
    m->emb = p; p += LV * LE; m->W = p; p += 4 * LH * (LE + LH); m->b = p; p += 4 * LH; m->Wo = p; p += (size_t)m->n * LH; m->bo = p;
}
static int lstm_len(int n) { return LV * LE + 4 * LH * (LE + LH) + 4 * LH + n * LH + n; }
static int lstm_new(Lstm *m, int n) {
    m->n = n; m->len = lstm_len(n); m->p = malloc((size_t)m->len * sizeof(float)); if (!m->p) return 0;
    uint32_t r = 2463534242u;                                                     /* fixed start: the same every time */
    for (int i = 0; i < m->len; i++) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; m->p[i] = ((float)(r % 2001) - 1000.0f) / 5000.0f; }
    lstm_map(m, m->p);
    for (int i = 0; i < LH; i++) m->b[LH + i] = 1.0f;                            /* forget gate starts open */
    return 1;
}
static int lstm_ids(const char *words, int *id) {
    int t = 0; id[t++] = 0;                                                       /* a start mark, so a bare name is a line too */
    char *copy = strdup(words), *keep = NULL; if (!copy) return t;
    for (char *w = strtok_r(copy, " ", &keep); w && t < LSTM_T; w = strtok_r(NULL, " ", &keep)) id[t++] = 1 + (int)(fnv(w, 2166136261u) % (LV - 1));
    free(copy); return t;
}
typedef struct { float x[LE], h0[LH], c0[LH], i[LH], f[LH], o[LH], g[LH], c[LH], h[LH]; } LStep;
static void lstm_forward(const Lstm *m, const int *id, int T, LStep *s, float *prob) {
    float h[LH] = {0}, c[LH] = {0};
    for (int t = 0; t < T; t++) {
        LStep *k = &s[t]; memcpy(k->x, m->emb + id[t] * LE, sizeof k->x); memcpy(k->h0, h, sizeof h); memcpy(k->c0, c, sizeof c);
        for (int u = 0; u < LH; u++) {
            float z[4];
            for (int q = 0; q < 4; q++) {
                const float *w = m->W + (q * LH + u) * (LE + LH); z[q] = m->b[q * LH + u];
                for (int a = 0; a < LE; a++) z[q] += w[a] * k->x[a];
                for (int a = 0; a < LH; a++) z[q] += w[LE + a] * k->h0[a];
            }
            k->i[u] = 1.0f / (1.0f + expf(-z[0])); k->f[u] = 1.0f / (1.0f + expf(-z[1])); k->o[u] = 1.0f / (1.0f + expf(-z[2])); k->g[u] = tanhf(z[3]);
            k->c[u] = k->f[u] * k->c0[u] + k->i[u] * k->g[u]; k->h[u] = k->o[u] * tanhf(k->c[u]);
        }
        memcpy(h, k->h, sizeof h); memcpy(c, k->c, sizeof c);
    }
    float top = -1e30f, sum = 0;
    for (int j = 0; j < m->n; j++) { float v = m->bo[j]; for (int u = 0; u < LH; u++) v += m->Wo[j * LH + u] * h[u]; prob[j] = v; if (v > top) top = v; }
    for (int j = 0; j < m->n; j++) { prob[j] = expf(prob[j] - top); sum += prob[j]; }
    for (int j = 0; j < m->n; j++) prob[j] /= sum;
}
/* one step: sign > 0 pulls the reply `want` up, sign < 0 pushes it down */
static void lstm_step(Lstm *m, const char *words, int want, int sign, float rate) {
    int id[LSTM_T]; int T = lstm_ids(words, id);
    LStep *s = calloc((size_t)T, sizeof *s); float *prob = calloc((size_t)m->n, sizeof *prob), *g = calloc((size_t)m->len, sizeof *g);
    if (!s || !prob || !g) goto out;
    lstm_forward(m, id, T, s, prob);
    Lstm d = { m->n, m->len, g, 0, 0, 0, 0, 0 }; lstm_map(&d, g);
    float dh[LH] = {0}, dc[LH] = {0}, pw = prob[want] > 0.999f ? 0.999f : prob[want];
    for (int j = 0; j < m->n; j++) {
        float dz = prob[j] - (j == want);                                        /* -log p(want) */
        if (sign < 0) dz = -dz * pw / (1.0f - pw);                               /* -log(1 - p(want)) */
        d.bo[j] += dz; for (int u = 0; u < LH; u++) { d.Wo[j * LH + u] += dz * s[T - 1].h[u]; dh[u] += dz * m->Wo[j * LH + u]; }
    }
    for (int t = T - 1; t >= 0; t--) {
        LStep *k = &s[t]; float ph[LH] = {0}, pc[LH], dx[LE] = {0};
        for (int u = 0; u < LH; u++) {
            float tc = tanhf(k->c[u]), c = dc[u] + dh[u] * k->o[u] * (1 - tc * tc), z[4];
            z[0] = c * k->g[u] * k->i[u] * (1 - k->i[u]); z[1] = c * k->c0[u] * k->f[u] * (1 - k->f[u]);
            z[2] = dh[u] * tc * k->o[u] * (1 - k->o[u]); z[3] = c * k->i[u] * (1 - k->g[u] * k->g[u]);
            pc[u] = c * k->f[u];
            for (int q = 0; q < 4; q++) {
                int row = (q * LH + u) * (LE + LH); d.b[q * LH + u] += z[q];
                for (int a = 0; a < LE; a++) { d.W[row + a] += z[q] * k->x[a]; dx[a] += z[q] * m->W[row + a]; }
                for (int a = 0; a < LH; a++) { d.W[row + LE + a] += z[q] * k->h0[a]; ph[a] += z[q] * m->W[row + LE + a]; }
            }
        }
        for (int a = 0; a < LE; a++) d.emb[id[t] * LE + a] += dx[a];
        memcpy(dh, ph, sizeof dh); memcpy(dc, pc, sizeof dc);
    }
    for (int i = 0; i < m->len; i++) { float v = g[i] > 1 ? 1 : g[i] < -1 ? -1 : g[i]; m->p[i] -= rate * v; }
out:
    free(s); free(prob); free(g);
}
