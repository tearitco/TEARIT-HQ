#!/usr/bin/env python3
# widthscan.py - every column start per trow row in a captured frame.
# Test asset for nb_table_width_test.sh: computed-width tables must
# share one column grid across rows; ragged/no-counts rows keep the
# equal split. Stdlib only (struct+zlib), no new dependencies.
# Usage: widthscan.py <png> <frame.txt>
#   -> "label|x|w|nstarts|start,.." per trow row, in frame order.
# A text pixel is near-#cccccc; a column starts after a >=10px ink gap
# (inter-word spaces at this size run ~4px, column gaps >=16px).
# Geometry (x,y,w) comes from the ascii frame's own row boxes, so no
# window size is ever hardcoded here.
import struct
import sys
import zlib


def decode(png):
    d = open(png, 'rb').read()
    assert d[:8] == b'\x89PNG\r\n\x1a\n'
    pos, raw = 8, b''
    while pos < len(d):
        ln = struct.unpack('>I', d[pos:pos + 4])[0]
        typ = d[pos + 4:pos + 8]
        body = d[pos + 8:pos + 8 + ln]
        if typ == b'IHDR':
            w, h, bitd, ctyp = struct.unpack('>IIBB', body[:10])
        elif typ == b'IDAT':
            raw += body
        pos += 12 + ln
    assert bitd == 8 and ctyp == 2, (bitd, ctyp)
    px = zlib.decompress(raw)
    ch, stride = 3, w * 3
    out = bytearray(w * h * 3)
    prev = bytearray(stride)
    i, o = 0, 0
    for _ in range(h):
        f = px[i]
        i += 1
        line = bytearray(px[i:i + stride])
        i += stride
        if f == 1:
            for x in range(ch, stride):
                line[x] = (line[x] + line[x - ch]) & 0xff
        elif f == 2:
            for x in range(stride):
                line[x] = (line[x] + prev[x]) & 0xff
        elif f == 3:
            for x in range(stride):
                a = line[x - ch] if x >= ch else 0
                line[x] = (line[x] + ((a + prev[x]) >> 1)) & 0xff
        elif f == 4:
            for x in range(stride):
                a = line[x - ch] if x >= ch else 0
                b, c = prev[x], prev[x - ch] if x >= ch else 0
                pp = a + b - c
                pa, pb, pc = abs(pp - a), abs(pp - b), abs(pp - c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                line[x] = (line[x] + pr) & 0xff
        out[o:o + stride] = line
        o += stride
        prev = line
    return w, h, out


def main():
    png, frame = sys.argv[1], sys.argv[2]
    w, h, px = decode(png)

    def ink(x, y):
        # Glyph ink is now anti-aliased greys (no solid #cccccc core after the
        # 2026 font changes: measured 113..180). Count any near-neutral pixel
        # brighter than the dark row background; saturated colours (badge
        # yellow, green fill) are not ink.
        i = (y * w + x) * 3
        r, g, b = px[i], px[i + 1], px[i + 2]
        if max(r, g, b) - min(r, g, b) > 24:
            return False
        v = (r + g + b) // 3
        return 100 < v < 225

    for line in open(frame, encoding='utf-8', errors='replace'):
        f = line.rstrip('\n').split('|')
        if len(f) < 12 or f[0] != 'text' or f[2] != 'trow':
            continue
        lab, x, y, ww = f[3], int(f[8]), int(f[9]), int(f[10])
        hh = int(f[11]) if len(f) > 11 and f[11] else 19
        if hh <= 0: hh = 19
        col = [0] * w
        # Band is the row's own box (capped), not a fixed 22px: rows shrank
        # to 19px, and a fixed band bled into the next row's glyph tops,
        # inventing phantom column starts (measured 2026-12-09).
        for yy in range(y + 3, min(y + hh - 1, h)):
            for xx in range(w):
                if ink(xx, yy):
                    col[xx] += 1
        runs = []
        s = None
        for xx in range(w):
            if col[xx] > 0 and s is None:
                s = xx
            elif col[xx] == 0 and s is not None:
                runs.append((s, xx - 1, sum(col[s:xx])))
                s = None
        if s is not None:
            runs.append((s, w - 1, sum(col[s:])))
        # A lone speckle pixel (border/antialias breaching the ink
        # band for one row) is not a column. Keep the threshold low so
        # small glyphs ("a", "1") in a computed-width column are not
        # dropped (dropping them turns the next word into a fake column
        # start). Real column gaps are >= TABLE_COL_GAP (16px).
        runs = [(a, b) for (a, b, m) in runs if m >= 2]
        starts = [runs[0][0]] if runs else []
        for i in range(1, len(runs)):
            if runs[i][0] - runs[i - 1][1] - 1 >= 16:
                starts.append(runs[i][0])
        print('%s|%d|%d|%d|%s' % (lab, x, ww, len(starts), ','.join(map(str, starts))))


main()
