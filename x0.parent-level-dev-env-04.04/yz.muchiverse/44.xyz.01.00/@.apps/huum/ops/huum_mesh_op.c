/* huum_mesh_op - the PROJECTION that makes the MakeHuman body follow the game (2026-12-23, owner: "get human on floor and get it same movement / shooting / jumping, 3rd person doom clone").
 *
 *   huum_mesh_op <desk dir>
 *
 * The huum book plays the Doom hangar rules on its own ledger (DOOM_BOOK=huum: doom_start_op / doom_hangar_op). The engine draws ONE static mesh per page and re-reads the position keys of
 * <desk>/mesh.txt on every redraw (measured 2026-12-23: the engine report mesh_pos= followed an edit of pos_x). So the body is DRAWN by rewriting three keys of mesh.txt from the game's
 * projection <desk>/play_state.txt (pos_x, pos_y, facing, jump):
 *   pos_x, pos_y   the cell + OFFSET (the cell centre; default 0.5)
 *   yaw_deg        from facing N/E/S/W through the table below
 *   pos_z          FLOOR + the jump rise (jump=<n> in play_state.txt, rows JUMP in the table; no jump key = FLOOR)
 * Every other line of mesh.txt (comments, scale, colours, mesh_ver) is copied unchanged. mesh.txt is a PROJECTION: delete the keys and run this op, the same bytes come back. NO GHOST DATA: it never
 * decides anything, it reads the ledger's projection only.
 * The numbers are DATA in <desk>/mesh_map.pdl (rows `YAW | N|E|S|W | degrees`, `OFFSET | 0.5`, `FLOOR | 16`, `JUMP | <n> | <rise>`); missing rows use the defaults below.
 * Exit 0 ok (also when nothing changed), 2 usage, 3 no play_state.txt or no mesh.txt (nothing written), 9 write failure. Prints `mesh x y z yaw` when it wrote, `mesh unchanged` otherwise. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXL 4096
static double yaw_of[4] = { 0, 90, 180, 270 };       /* N E S W */
static double offset = 0.5, floor_z = 16.0;
static double jump_rise[16]; static int njump = 0;

static int dir_index(char c) { return c == 'N' ? 0 : c == 'E' ? 1 : c == 'S' ? 2 : c == 'W' ? 3 : -1; }

static void load_map(const char *desk) {
    char p[MAXL], ln[512]; snprintf(p, sizeof p, "%s/mesh_map.pdl", desk); FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(ln, sizeof ln, f)) {
        char k[32], a[32]; double v;
        if (ln[0] == '#') continue;
        if (sscanf(ln, " YAW | %31[^ |] | %lf", a, &v) == 2) { int d = dir_index(a[0]); if (d >= 0) yaw_of[d] = v; }
        else if (sscanf(ln, " OFFSET | %lf", &v) == 1) offset = v;
        else if (sscanf(ln, " FLOOR | %lf", &v) == 1) floor_z = v;
        else if (sscanf(ln, " JUMP | %31[^ |] | %lf", k, &v) == 2) { int n = atoi(k); if (n >= 0 && n < 16) { jump_rise[n] = v; if (n + 1 > njump) njump = n + 1; } }
    }
    fclose(f);
}

static int kv_get(const char *path, const char *key, char *out, size_t n) {
    FILE *f = fopen(path, "r"); char ln[512]; size_t kl = strlen(key); if (!f) return 0;
    while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, key, kl) && ln[kl] == '=') { snprintf(out, n, "%s", ln + kl + 1); out[strcspn(out, "\r\n")] = 0; fclose(f); return 1; }
    fclose(f); return 0;
}

int main(int argc, char **argv) {
    char ps[MAXL], mt[MAXL], v[64], *body, *out; long len; FILE *f;
    int dir = 2, jump = 0; double px, py, pz, yaw;
    if (argc != 2) { fputs("usage: huum_mesh_op <desk dir>\n", stderr); return 2; }
    snprintf(ps, sizeof ps, "%s/play_state.txt", argv[1]); snprintf(mt, sizeof mt, "%s/mesh.txt", argv[1]);
    if (!kv_get(ps, "pos_x", v, sizeof v)) return 3;
    px = atof(v);
    if (!kv_get(ps, "pos_y", v, sizeof v)) return 3;
    py = atof(v);
    if (kv_get(ps, "facing", v, sizeof v) && dir_index(v[0]) >= 0) dir = dir_index(v[0]);
    if (kv_get(ps, "jump", v, sizeof v)) jump = atoi(v);
    load_map(argv[1]);
    pz = floor_z + ((jump > 0 && jump < njump) ? jump_rise[jump] : 0.0); yaw = yaw_of[dir]; px += offset; py += offset;
    f = fopen(mt, "rb"); if (!f) return 3;
    fseek(f, 0, SEEK_END); len = ftell(f); fseek(f, 0, SEEK_SET);
    body = malloc((size_t)len + 1); if (!body || fread(body, 1, (size_t)len, f) != (size_t)len) { fclose(f); free(body); return 3; }
    fclose(f); body[len] = 0;
    out = malloc((size_t)len + 512); if (!out) { free(body); return 9; }
    {   /* copy every line, replacing the three keys; a key that is missing is appended */
        int hx = 0, hy = 0, hz = 0, hw = 0; size_t o = 0; char *s = body;
        while (*s) {
            char *e = strchr(s, '\n'); size_t ll = e ? (size_t)(e - s) : strlen(s);
            if (!strncmp(s, "pos_x=", 6)) { o += (size_t)sprintf(out + o, "pos_x=%.2f\n", px); hx = 1; }
            else if (!strncmp(s, "pos_y=", 6)) { o += (size_t)sprintf(out + o, "pos_y=%.2f\n", py); hy = 1; }
            else if (!strncmp(s, "pos_z=", 6)) { o += (size_t)sprintf(out + o, "pos_z=%.2f\n", pz); hz = 1; }
            else if (!strncmp(s, "yaw_deg=", 8)) { o += (size_t)sprintf(out + o, "yaw_deg=%.0f\n", yaw); hw = 1; }
            else { memcpy(out + o, s, ll); o += ll; out[o++] = '\n'; }
            s += ll; if (*s == '\n') s++;
        }
        if (!hx) o += (size_t)sprintf(out + o, "pos_x=%.2f\n", px);
        if (!hy) o += (size_t)sprintf(out + o, "pos_y=%.2f\n", py);
        if (!hz) o += (size_t)sprintf(out + o, "pos_z=%.2f\n", pz);
        if (!hw) o += (size_t)sprintf(out + o, "yaw_deg=%.0f\n", yaw);
        out[o] = 0;
        if (o == (size_t)len && !memcmp(out, body, o)) { puts("mesh unchanged"); free(body); free(out); return 0; }
        {   /* atomic: write beside, rename over (the engine never reads a half file) */
            char tmp[MAXL + 8]; snprintf(tmp, sizeof tmp, "%s.tmp", mt); f = fopen(tmp, "wb");
            if (!f || fwrite(out, 1, o, f) != o || fclose(f) != 0 || rename(tmp, mt) != 0) { free(body); free(out); return 9; }
        }
    }
    printf("mesh %.2f %.2f %.2f %.0f\n", px, py, pz, yaw);
    free(body); free(out); return 0;
}
