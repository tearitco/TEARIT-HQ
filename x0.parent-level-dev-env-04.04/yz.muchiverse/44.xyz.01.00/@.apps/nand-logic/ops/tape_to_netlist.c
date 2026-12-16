/* tape_to_netlist - converts an HDL0 NAND tape (0.hdl0+prisc-bootstrap, xo_chips/xor]a0.txt style) to a nand_sim netlist (pure: text in, text out).
 * A tape is 16-bit words, one per line, '#' comments, instructions of FOUR words: opcode (0000...0001 = NAND, 0000...0000 = pass-through to the tape),
 * output address, input A address, input B address. Address n becomes the net "r<n>". An address that is read but never written is an INPUT (value 0:
 * override it on the nand_sim command line as r<n>=1); a pass-through's input A becomes an OUTPUT row named "out_r<n>".
 * Usage: tape_to_netlist <tape.txt>      writes the netlist to out.pdl (or stdout when none is given). Exit 0 ok, 2 usage, 3 cannot read, 4 a bad word or a bad block. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXW 1024
static int W[MAXW][4]; static int nb;
static int written[65536], read_[65536];
int main(int argc, char **argv) {
    if (argc != 2 && argc != 3) { fprintf(stderr, "usage: tape_to_netlist <tape.txt> [out.pdl]\n"); return 2; }
    FILE *f = fopen(argv[1], "r"); if (!f) return 3;
    char l[256]; int words[MAXW * 4], nw = 0;
    while (fgets(l, sizeof l, f)) { char *h = strchr(l, '#'); if (h) *h = 0; char t[32]; if (sscanf(l, "%31s", t) != 1) continue;
        if (strlen(t) != 16) { fclose(f); fprintf(stderr, "bad word: %s\n", t); return 4; }
        int v = 0; for (int i = 0; i < 16; i++) { if (t[i] != '0' && t[i] != '1') { fclose(f); return 4; } v = v * 2 + (t[i] - '0'); }
        if (nw >= MAXW * 4) { fclose(f); return 4; } words[nw++] = v; }
    fclose(f);
    if (nw % 4) { fprintf(stderr, "tape has %d words: not a whole number of 4-word instructions\n", nw); return 4; }
    for (int i = 0; i < nw / 4; i++) { int op = words[4 * i], o = words[4 * i + 1], a = words[4 * i + 2], b = words[4 * i + 3];
        if (op != 0 && op != 1) return 4; if (op == 1) { written[o & 65535] = 1; read_[a & 65535] = 1; read_[b & 65535] = 1; } else read_[a & 65535] = 1;
        W[nb][0] = op; W[nb][1] = o; W[nb][2] = a; W[nb][3] = b; nb++; }
    FILE *o = argc == 3 ? fopen(argv[2], "w") : stdout; if (!o) return 3;
    for (int n = 0; n < 65536; n++) if (read_[n] && !written[n]) fprintf(o, "INPUT | r%d | 0\n", n);
    int g = 0;
    for (int i = 0; i < nb; i++) {
        if (W[i][0] == 1) fprintf(o, "GATE | g%d | r%d | r%d | r%d\n", ++g, W[i][2], W[i][3], W[i][1]);
        else fprintf(o, "OUTPUT | out_r%d | r%d\n", W[i][2], W[i][2]);
    }
    if (o != stdout) fclose(o);
    return 0;
}
