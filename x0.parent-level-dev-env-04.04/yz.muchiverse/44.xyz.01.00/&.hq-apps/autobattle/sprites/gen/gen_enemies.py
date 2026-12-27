# gen_enemies.py - usage: python gen_enemies.py <out_sprites_dir> [contact_sheet.png]
# Rasterises colour emoji (Segoe UI Emoji via Qt/PySide6) + small painter overlays into 32x32 'r,g,b,a' sprite CSVs
# (same format as bug.csv: faces LEFT, transparent bg a=0) named e<m><w>_<k>.csv, plus an optional contact sheet PNG.
import sys, os
import numpy as np
from PySide6.QtGui import *
from PySide6.QtCore import *

app = QGuiApplication(sys.argv)
OUT = sys.argv[1]
SHEET = sys.argv[2] if len(sys.argv) > 2 else None
FONT = "Segoe UI Emoji"
C = 256  # work canvas

def new_canvas():
    im = QImage(C, C, QImage.Format_ARGB32_Premultiplied); im.fill(Qt.transparent); return im

def emoji(t, px=200):
    im = QImage(320, 320, QImage.Format_ARGB32_Premultiplied); im.fill(Qt.transparent)
    p = QPainter(im); f = QFont(FONT); f.setPixelSize(px); p.setFont(f)
    p.drawText(QRect(0, 0, 320, 320), Qt.AlignCenter, t); p.end()
    return crop(im)

def to_np(im):
    im = im.convertToFormat(QImage.Format_RGBA8888)
    a = np.frombuffer(im.constBits(), np.uint8).reshape(im.height(), im.width(), 4).copy()
    return a

def from_np(a):
    a = np.ascontiguousarray(a)
    im = QImage(a.data, a.shape[1], a.shape[0], a.shape[1] * 4, QImage.Format_RGBA8888).copy()
    return im.convertToFormat(QImage.Format_ARGB32_Premultiplied)

def crop(im):
    a = to_np(im); ys, xs = np.where(a[..., 3] > 8)
    if len(ys) == 0: return im
    return im.copy(xs.min(), ys.min(), xs.max() - xs.min() + 1, ys.max() - ys.min() + 1)

def flip(im): return im.mirrored(True, False)

def tint(im, rgb, amt=0.7, bright=1.0):
    a = to_np(im).astype(np.float32)
    lum = (0.3 * a[..., 0] + 0.59 * a[..., 1] + 0.11 * a[..., 2]) / 255.0
    col = np.array(rgb, np.float32)
    tinted = np.clip(col[None, None, :] * (0.25 + 1.1 * lum[..., None]) * bright, 0, 255)
    a[..., :3] = a[..., :3] * (1 - amt) + tinted * amt
    return from_np(np.clip(a, 0, 255).astype(np.uint8))

def put(canvas, im, cx, cy, w=None, h=None):
    if w and not h: h = int(im.height() * w / im.width())
    if h and not w: w = int(im.width() * h / im.height())
    if w: im = im.scaled(int(w), int(h), Qt.IgnoreAspectRatio, Qt.SmoothTransformation)
    p = QPainter(canvas); p.drawImage(int(cx - im.width() / 2), int(cy - im.height() / 2), im); p.end()

def eyes(canvas, cx, cy, gap, r, col=QColor(255, 255, 255), pupil=QColor(20, 0, 0), brow=QColor(30, 10, 10), glow=None):
    p = QPainter(canvas); p.setRenderHint(QPainter.Antialiasing)
    for s in (-1, 1):
        x = cx + s * gap
        p.setPen(Qt.NoPen); p.setBrush(glow or col); p.drawEllipse(QPointF(x, cy), r, r)
        p.setBrush(pupil); p.drawEllipse(QPointF(x - 2, cy + 1), r * 0.45, r * 0.45)
        p.setPen(QPen(brow, max(4, r * 0.45), Qt.SolidLine, Qt.RoundCap))
        p.drawLine(QPointF(x - s * r * 1.3, cy - r * 1.7), QPointF(x + s * r * 0.9, cy - r * 0.9))
    p.end()

def fin(im, box, boss=False, mode="ground"):
    """fit tight-cropped im into box px, bottom aligned (or centered for fliers), outline, return 32x32 RGBA uint8"""
    im = crop(im)
    s = min(box / im.width(), box / im.height())
    w, h = max(1, round(im.width() * s)), max(1, round(im.height() * s))
    im2 = im
    # two-step smooth downscale for quality
    while im2.width() > w * 2 and im2.height() > h * 2:
        im2 = im2.scaled(im2.width() // 2, im2.height() // 2, Qt.IgnoreAspectRatio, Qt.SmoothTransformation)
    im2 = im2.scaled(w, h, Qt.IgnoreAspectRatio, Qt.SmoothTransformation)
    out = np.zeros((32, 32, 4), np.uint8)
    sm = to_np(im2)
    ox = (32 - w) // 2
    oy = (32 - h) // 2 if mode == "fly" else 32 - h - 1
    oy = max(0, min(32 - h, oy))
    out[oy:oy + h, ox:ox + w] = sm
    # un-premultiply is handled by RGBA8888 conversion; now harden alpha a bit and add 1px dark outline
    a = out[..., 3].astype(np.int32)
    solid = a > 90
    dil = solid.copy()
    for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        dil |= np.roll(np.roll(solid, dy, 0), dx, 1)
    edge = dil & ~solid
    res = np.zeros_like(out)
    res[solid] = out[solid]; res[solid, 3] = 255
    res[edge] = (24, 16, 32, 255)
    # fix edges rolled across borders
    res[0, :, :] = np.where(solid[0, :, None], res[0], res[0]); 
    return res

def write_csv(path, px):
    with open(path, "w", newline="\n") as f:
        f.write("# resolution=32\n# scale=1.0\n# transform=0,0,0\nr,g,b,a\n")
        for y in range(32):
            for x in range(32):
                r, g, b, a = px[y, x]
                if a == 0: r = g = b = 0
                f.write("%d,%d,%d,%d\n" % (r, g, b, a))

# ---------------- sprite builders: all return a QImage facing LEFT (the bug.csv convention) ----------------
def E(t, fl=False, tn=None, amt=0.7, px=200):
    def b():
        im = emoji(t, px)
        if fl: im = flip(im)
        if tn: im = tint(im, tn, amt)
        return im
    return b

def eyed(t, fl=False, tn=None, amt=0.7, ey=(0.45, 0.2, 0.1), glow=None):
    def b():
        im = E(t, fl, tn, amt)()
        c = new_canvas(); put(c, im, 128, 128, w=200 if im.width() >= im.height() else None, h=200 if im.height() > im.width() else None)
        cc = crop(c)
        # eye position relative to tight crop: fractions (x-gap, y, radius) of width
        w, h = cc.width(), cc.height()
        c2 = QImage(cc); eyes(c2, w * 0.5, h * ey[1], w * ey[0] * 0.5, w * ey[2] * 1.4, glow=glow)
        return c2
    return b

def hat(base, hw=0.55, dy=-0.12, tn=None):
    def b():
        im = base()
        c = new_canvas()
        bw = 170 if im.width() >= im.height() else int(170 * im.width() / im.height())
        put(c, im, 128, 150, w=bw if im.width() >= im.height() else None, h=170 if im.height() > im.width() else None)
        cc = crop(c)
        hi = emoji("🎩", 200)
        hwid = int(cc.width() * hw)
        out = QImage(max(cc.width(), hwid) + 4, cc.height() + int(hwid * 0.7), QImage.Format_ARGB32_Premultiplied); out.fill(Qt.transparent)
        p = QPainter(out)
        p.drawImage((out.width() - cc.width()) // 2, out.height() - cc.height(), cc); p.end()
        hs = hi.scaled(hwid, int(hi.height() * hwid / hi.width()), Qt.IgnoreAspectRatio, Qt.SmoothTransformation)
        p = QPainter(out); p.drawImage((out.width() - hs.width()) // 2, int(out.height() - cc.height() - hs.height() * (0.85 + dy)), hs); p.end()
        return out
    return b

def stilt():
    def b():
        c = new_canvas(); p = QPainter(c); p.setRenderHint(QPainter.Antialiasing)
        for s in (-1, 1):  # striped stilts
            x = 128 + s * 30
            for i in range(7):
                p.setPen(QPen(QColor(230, 30, 40) if i % 2 == 0 else QColor(250, 250, 250), 16, Qt.SolidLine, Qt.FlatCap))
                p.drawLine(QPointF(x, 130 + i * 18), QPointF(x, 130 + i * 18 + 18))
            p.setPen(Qt.NoPen); p.setBrush(QColor(60, 30, 140)); p.drawEllipse(QPointF(x - 8, 258), 20, 8)
        p.setPen(QPen(QColor(40, 90, 220), 22, Qt.SolidLine, Qt.RoundCap))
        p.drawLine(QPointF(70, 96), QPointF(36, 60)); p.drawLine(QPointF(186, 96), QPointF(220, 60))
        p.setPen(Qt.NoPen); p.setBrush(QColor(40, 90, 220)); p.drawRoundedRect(QRectF(70, 74, 116, 80), 18, 18)
        p.setBrush(QColor(255, 220, 0))
        for (x, y) in ((96, 94), (128, 116), (160, 94), (100, 134), (156, 134)): p.drawEllipse(QPointF(x, y), 8, 8)
        p.setBrush(QColor(255, 255, 255)); p.drawEllipse(QPointF(30, 56), 14, 14); p.drawEllipse(QPointF(226, 56), 14, 14)
        p.end()
        put(c, emoji("🤡", 200), 128, 40, w=104)
        return c
    return b

def robo():
    def b():
        c = new_canvas()
        p = QPainter(c); p.setRenderHint(QPainter.Antialiasing); p.setPen(Qt.NoPen)
        for (x, y, r, col) in ((52, 78, 34, (255, 120, 20)), (204, 78, 34, (255, 120, 20)), (60, 54, 24, (255, 150, 40)), (196, 54, 24, (255, 150, 40))):
            p.setBrush(QColor(*col)); p.drawEllipse(QPointF(x, y), r, r)
        p.end()
        put(c, emoji("🤖", 200), 128, 140, w=170)
        p = QPainter(c); p.setRenderHint(QPainter.Antialiasing); p.setPen(Qt.NoPen)
        p.setBrush(QColor(235, 20, 30)); p.drawEllipse(QPointF(128, 140), 20, 20)
        p.setBrush(QColor(255, 255, 255, 170)); p.drawEllipse(QPointF(122, 133), 6, 6)
        p.end(); return c
    return b

def nose(base, x=0.5, y=0.5, r=0.12):
    def b():
        im = base(); c = QImage(im); w, h = c.width(), c.height()
        p = QPainter(c); p.setRenderHint(QPainter.Antialiasing); p.setPen(Qt.NoPen); p.setBrush(QColor(235, 20, 30))
        p.drawEllipse(QPointF(w * x, h * y), w * r, w * r); p.end(); return c
    return b

def spec():
    S = {}
    # ---- terumon mode m=0 ----
    S["e00"] = [E("🐌"), E("🪲", tn=None), E("🐝", fl=True), E("🐗", px=210)]
    S["e01"] = [E("🦎"), E("🦂"), E("🦅"), E("🧟", tn=(222, 190, 110), amt=0.75)]
    S["e02"] = [E("🐺", fl=False), E("🕷"), E("🦉"), eyed("🌳", ey=(0.34, 0.58, 0.1))]
    S["e03"] = [E("🐧"), eyed("❄", ey=(0.1, 0.5, 0.07), glow=QColor(255, 255, 255)), E("🦢"), E("🦍", tn=(190, 225, 255), amt=0.8)]
    S["e04"] = [E("👿"), eyed("🔥", ey=(0.2, 0.66, 0.08), glow=QColor(255, 240, 120)), E("🦇", tn=(255, 120, 30), amt=0.55), eyed("🗿", tn=(255, 70, 20), amt=0.75, ey=(0.2, 0.55, 0.07), glow=QColor(255, 230, 60))]
    S["e05"] = [E("💀"), eyed("🪨", ey=(0.2, 0.45, 0.08), glow=QColor(255, 220, 60)), E("👻"), E("🧙", tn=(110, 40, 170), amt=0.5)]
    S["e06"] = [eyed("👤", tn=(90, 20, 150), amt=0.55, ey=(0.12, 0.33, 0.07), glow=QColor(255, 255, 255)), E("👁"), E("🧞", tn=(60, 40, 120), amt=0.65), E("🐉", tn=(130, 40, 200), amt=0.6)]
    # ---- clone / Mars clowns m=1 ----
    S["e10"] = [E("🤡"), E("🐘"), E("🎈"), hat(E("🤡"), hw=0.62)]
    S["e11"] = [stilt(), E("🐻"), E("🪁"), E("🤹", tn=None)]
    S["e12"] = [robo(), E("🦠"), E("🚁"), E("🎭")]
    S["e13"] = [E("🐀"), E("🦔"), E("🦟"), E("🐍")]
    S["e14"] = [E("🚗"), E("🚌"), E("🛩"), E("🚒")]
    S["e15"] = [E("👮"), E("💂"), E("🛸"), hat(nose(E("🦹"), 0.5, 0.42, 0.06), hw=0.5)]
    S["e16"] = [E("🐒"), E("🦁"), E("🦜"), hat(E("🤵"), hw=0.55)]
    return S

if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    S = spec(); sprites = {}
    for key, lst in S.items():
        for k, b in enumerate(lst):
            name = "%s_%d" % (key, k)
            mode = "fly" if k == 2 else "ground"
            px = fin(b(), 30, boss=(k == 3), mode=mode)
            sprites[name] = px
            write_csv(os.path.join(OUT, name + ".csv"), px)
    print(len(sprites), "sprites")
    if SHEET:
        Z = 4; cell = 32 * Z + 4
        img = QImage(8 * cell, 7 * (cell + 12), QImage.Format_ARGB32); img.fill(QColor(70, 90, 70)); p = QPainter(img)
        p.setPen(QColor(255, 255, 255)); f = QFont("Segoe UI"); f.setPixelSize(10); p.setFont(f)
        for m in (0, 1):
            for w in range(7):
                for k in range(4):
                    px = sprites["e%d%d_%d" % (m, w, k)]
                    x0 = (m * 4 + k) * cell + 2; y0 = w * (cell + 12) + 12
                    for y in range(32):
                        for x in range(32):
                            r, g, b, a = [int(v) for v in px[y, x]]
                            if a: p.fillRect(x0 + x * Z, y0 + y * Z, Z, Z, QColor(r, g, b, a))
                    p.drawText(x0, y0 - 2, "e%d%d_%d" % (m, w, k))
        p.end(); img.save(SHEET)
