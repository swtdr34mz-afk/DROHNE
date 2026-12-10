#!/usr/bin/env python3
"""DROHNE concept: the whole panel as a picture (layout, colours, materials) before the JUCE panel is built.

    python3 tools/concept/panel.py out.png
"""
import math, os, random, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import gaussian_filter

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FB = os.path.join(ROOT, "fonts", "FiraSans-Bold.ttf")
FX = os.path.join(ROOT, "fonts", "FiraSans-ExtraBold.ttf")
FM = os.path.join(ROOT, "fonts", "AnonymousPro-Bold.ttf")
SS = 2
W, H = 1800, 1200
w, h = W * SS, H * SS
R = random.Random(7)
rng = np.random.default_rng(7)
AMBER = np.array([1.0, 0.62, 0.18])

def S(v): return int(round(v * SS))
def col(hx): return np.array([int(hx[i:i + 2], 16) / 255 for i in (0, 2, 4)], np.float32)
def font(p, s): return ImageFont.truetype(p, S(s))
def mask(): im = Image.new("L", (w, h), 0); return im, ImageDraw.Draw(im)
def arr(im): return np.asarray(im, np.float32) / 255.0
def over(c, a): img[:] = img * (1 - a[..., None]) + np.asarray(c, np.float32) * a[..., None]
def add(c, a): img[:] = img + np.asarray(c, np.float32) * a[..., None]
def blur(a, s): return gaussian_filter(a, s * SS)

yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
img = np.zeros((h, w, 3), np.float32)

# ---------------------------------------------------------------------------------------- case and panel
PX0, PX1 = 58, W - 58
bam = col("b9874f")
grain = blur(rng.standard_normal((h, w)), 0.6)[:, :] * 0.04
stripes = 0.05 * np.sin(xx / S(1.3) + np.sin(yy / S(140)) * 1.5) + 0.04 * np.sin(xx / S(6.5) + yy / S(400))
img[:] = bam * (1 + stripes + grain)[..., None]
for x0 in (0, PX1):                      # the bamboo's end grain: darker joints
    for k in range(5):
        y = R.uniform(0, H)
        m, d = mask(); d.rectangle([S(x0), S(y), S(x0 + 58), S(y + 1.5)], fill=255)
        over(col("6e4d28"), blur(arr(m), 0.8) * 0.5)
m, d = mask(); d.rectangle([S(PX0), 0, S(PX1), h], fill=255)
pm = arr(m)
base = col("34383c")
tex = blur(rng.standard_normal((h, w)), 0.7) * 0.035 + blur(rng.standard_normal((h, w)), 6) * 0.03
lamp = np.exp(-(((xx - S(380)) / S(700)) ** 2 + ((yy - S(260)) / S(520)) ** 2)) * 0.22   # a studio lamp, left
pan = base * (1 + tex + lamp)[..., None]
img[:] = img * (1 - pm[..., None]) + pan * pm[..., None]
edge = blur(pm, 3) * (1 - pm)
over((0, 0, 0), edge * 0.8)
# dust between the parts (drawn first: the parts cover it)
for _ in range(900):
    x, y = R.uniform(PX0 + 5, PX1 - 5), R.uniform(5, H - 5)
    m, d = mask(); r = R.uniform(0.3, 1.1); d.ellipse([S(x - r), S(y - r), S(x + r), S(y + r)], fill=255)
    add((0.5, 0.5, 0.48), blur(arr(m), 0.3) * R.uniform(0.04, 0.15))
for _ in range(5):                       # faint finger smudges on the bare panel
    x, y = R.uniform(PX0 + 80, PX1 - 80), R.uniform(250, H - 200)
    a = np.exp(-(((xx - S(x)) / S(R.uniform(25, 50))) ** 2 + ((yy - S(y)) / S(R.uniform(15, 30))) ** 2))
    add((0.06, 0.06, 0.06), a * 0.25 * (blur(rng.standard_normal((h, w)), 1.5) > 0))

ink = Image.new("L", (w, h), 0); ID = ImageDraw.Draw(ink)    # the panel's print (white), drawn at the end

def label(x, y, t, size=11, box=False, anchor="mm"):
    f = font(FB, size)
    ID.text((S(x), S(y)), t, font=f, fill=235, anchor=anchor)
    if box:
        bb = ID.textbbox((S(x), S(y)), t, font=f, anchor=anchor)
        ID.rectangle([bb[0] - S(4), bb[1] - S(3), bb[2] + S(4), bb[3] + S(3)], outline=200, width=S(1))

def line(pts, wd=1.2):
    ID.line([(S(a), S(b)) for a, b in pts], fill=200, width=max(1, S(wd)))

def dots(x0, y0, x1):
    x = x0
    while x < x1:
        ID.ellipse([S(x - 0.8), S(y0 - 0.8), S(x + 0.8), S(y0 + 0.8)], fill=190); x += 5

def shadow(x, y, r, s=6, k=0.55, dx=4, dy=6):
    a = np.exp(-(((xx - S(x + dx)) ** 2 + (yy - S(y + dy)) ** 2) / (S(r + s) ** 2)))
    over((0, 0, 0), np.clip(a * 1.6, 0, 1) * k)

def disc(x, y, r):
    m, d = mask(); d.ellipse([S(x - r), S(y - r), S(x + r), S(y + r)], fill=255); return blur(arr(m), 0.4)

def knob(x, y, r, val, seed, cap="111214"):
    RR = random.Random(seed)
    shadow(x, y, r, s=r * 0.5, k=0.6)
    a = disc(x, y, r)
    ang = np.arctan2(yy - S(y), xx - S(x))
    ribs = 0.5 + 0.5 * np.cos(ang * 18 + RR.uniform(0, 6))
    dist = np.sqrt((xx - S(x)) ** 2 + (yy - S(y)) ** 2) / S(r)
    c = col(cap) * (1 + RR.uniform(-0.08, 0.08))
    sh = (0.55 + 0.45 * np.clip(-np.cos(ang + 2.3), 0, 1))       # the lamp from the upper left
    body = c[None, None, :] * (0.7 + 0.5 * ribs * (dist > 0.82))[..., None] * sh[..., None]
    img[:] = img * (1 - a[..., None]) + body * a[..., None]
    top = disc(x - r * 0.05, y - r * 0.05, r * 0.8)
    over(c * 1.25, top * 0.85)
    gl = np.exp(-(((xx - S(x - r * 0.3)) ** 2 + (yy - S(y - r * 0.35)) ** 2) / S(r * 0.35) ** 2))
    add((0.18, 0.18, 0.2), gl * top * RR.uniform(0.25, 0.55))      # a thumb's shine, each its own
    t = math.radians(-135 + 270 * val + RR.uniform(-3, 3))
    m, d = mask()
    d.line([(S(x + math.sin(t) * r * 0.15), S(y - math.cos(t) * r * 0.15)),
            (S(x + math.sin(t) * r * 0.95), S(y - math.cos(t) * r * 0.95))], fill=255, width=S(max(2.2, r * 0.16)))
    over((0.93, 0.92, 0.88), blur(arr(m), 0.4) * RR.uniform(0.85, 1.0))

def jack(x, y):
    shadow(x, y, 7, s=2, k=0.35, dx=1, dy=2)
    a = disc(x, y, 7.2)
    ang = np.arctan2(yy - S(y), xx - S(x))
    nut = col("b9b9b4")[None, None, :] * (0.55 + 0.45 * np.clip(-np.cos(ang + 2.3), 0, 1))[..., None]
    img[:] = img * (1 - a[..., None]) + nut * a[..., None]
    over((0.05, 0.05, 0.05), disc(x, y, 3.6))
    over((0.25, 0.25, 0.25), disc(x - 0.8, y - 0.8, 1.2) * 0.4)

def toggle(x, y, up=True):
    shadow(x, y, 6, s=2, k=0.4, dx=1, dy=2)
    a = disc(x, y, 6.5)
    ang = np.arctan2(yy - S(y), xx - S(x))
    nut = col("c8c8c4")[None, None, :] * (0.5 + 0.5 * np.clip(-np.cos(ang + 2.3), 0, 1))[..., None]
    img[:] = img * (1 - a[..., None]) + nut * a[..., None]
    over((0.15, 0.15, 0.15), disc(x, y, 3))
    ty = y - 15 if up else y + 15
    m, d = mask(); d.line([(S(x), S(y)), (S(x + 1), S(ty))], fill=255, width=S(3.4))
    lev = blur(arr(m), 0.4)
    over((0.0, 0.0, 0.0), blur(lev, 1.2) * 0.4)
    over((0.82, 0.82, 0.8), lev)
    over((0.95, 0.95, 0.93), disc(x + 1, ty, 2.6))

def fader(x, y0, y1, val, seed):
    m, d = mask(); d.rounded_rectangle([S(x - 3), S(y0), S(x + 3), S(y1)], radius=S(3), fill=255)
    over((0.02, 0.02, 0.02), blur(arr(m), 0.3))
    cy = y1 - (y1 - y0) * val
    shadow(x, cy, 6, s=2, k=0.5, dx=2, dy=3)
    m, d = mask(); d.rounded_rectangle([S(x - 8), S(cy - 6), S(x + 8), S(cy + 6)], radius=S(2), fill=255)
    a = blur(arr(m), 0.3)
    over((0.08, 0.08, 0.09), a)
    m, d = mask(); d.line([(S(x - 7), S(cy)), (S(x + 7), S(cy))], fill=255, width=S(1.4))
    over((0.9, 0.9, 0.88), arr(m) * 0.9)

def led(x, y, on):
    over((0.12, 0.08, 0.05), disc(x, y, 3.2))
    if on > 0:
        g = np.exp(-(((xx - S(x)) ** 2 + (yy - S(y)) ** 2) / S(9) ** 2))
        add(AMBER, g * 0.55 * on)
        over(AMBER * 1.2 + 0.15, disc(x, y, 2.2) * on)

def plate(x, y, glow):
    shadow(x, y, 19, s=4, k=0.55)
    a = disc(x, y, 19)
    ang = np.arctan2(yy - S(y), xx - S(x))
    r = np.sqrt((xx - S(x)) ** 2 + (yy - S(y)) ** 2)
    brushed = 0.06 * np.sin(r / S(0.7))
    steel = col("9a9c9e")[None, None, :] * (0.6 + 0.4 * np.clip(-np.cos(ang + 2.3), 0, 1) + brushed)[..., None]
    img[:] = img * (1 - a[..., None]) + steel * a[..., None]
    over((0.85, 0.86, 0.87), (disc(x, y, 19) - disc(x, y, 17.4)).clip(0, 1) * 0.35)

def voice(cx, n, k):
    """one voice column: its knobs, fader, toggle, plates, labels; k = its index (for the random look)"""
    lx = cx - 40
    fader(lx - 18, 392, 470, R.uniform(0.4, 0.9), k)
    led(lx + 8, 430, R.choice([0, 0.4, 1.0]))
    toggle(cx + 55, 400, up=k in (2, 6))
    label(cx + 55, 425, "MOD", 10, box=False)
    knob(cx + 30, 455, 9, R.uniform(0.2, 0.8), 900 + k)
    label(lx - 18, 486, "AMP", 10)
    label(cx + 30, 478, "PAN", 10)
    for j, nm in enumerate(("CTL2", "CTL1", "WAV", "TUNE")):
        y = 545 + j * 105
        knob(lx, y, 21, R.uniform(0.1, 0.9), k * 10 + j)
        dots(lx + 26, y, cx + 42)
        label(cx + 55, y, nm, 11, box=True)
    line([(lx, 500), (lx, 860)], 1.0)
    knob(cx + 40, 945, 9, R.uniform(0.2, 0.8), 700 + k)
    m, d = mask(); d.ellipse([S(lx - 9), S(937), S(lx + 9), S(955)], fill=255)   # SEL / DRONE button
    over((0.06, 0.06, 0.07), blur(arr(m), 0.4))
    label(lx + 22, 912, n, 16)
    label(lx, 975, "SEL/DRONE", 9, box=True)
    label(cx + 40, 975, "ENV", 10)
    for dx in (-22, 22):
        plate(cx + dx - 5, 1050, 0)
    glowing = k in (1, 4, 5)
    m, d = mask()                         # the perforation between the plates, lit from inside
    for gy in range(-6, 7, 4):
        for gx in range(-4, 5, 4):
            d.ellipse([S(cx - 5 + gx - 1), S(1050 + gy - 1), S(cx - 5 + gx + 1), S(1050 + gy + 1)], fill=255)
    hole = arr(m)
    over((0.03, 0.02, 0.02), hole)
    if glowing:
        add(AMBER, hole * 1.2)
        add(AMBER, np.exp(-(((xx - S(cx - 5)) ** 2) / S(14) ** 2 + ((yy - S(1050)) ** 2) / S(18) ** 2)) * 0.25)

# ---------------------------------------------------------------------------------------- top: the jacks
LEFT = [175, 355, 535, 715]
RIGHT = [1085, 1265, 1445, 1625]
for xs, roman in ((LEFT, ("I", "II", "III", "IV")), (RIGHT, ("V", "VI", "VII", "VIII"))):
    x0 = 90 if xs is LEFT else 1080
    for r, names in enumerate((("GATE", "PAN", "ENV", "OUT"), ("TUNE", "WAV", "CTL1", "CTL2"))):
        for i in range(16):
            x = x0 + i * 42
            jack(x, 70 + r * 58)
            label(x, 70 + r * 58 + 18, names[i % 4], 8.5, box=True)
    for v in range(4):
        a = x0 + v * 168 - 12
        line([(a, 160), (a + 150, 160)], 0.8)
        label(a + 75, 172, roman[v], 11)
# the centre: BITE, VCF, FX jacks and the card sockets
cx0 = 900
for r, (names, mid) in enumerate(((("IN", "L", "R", "IN"), "BITE"), (("LP", "BP", "HP", "L", "R", "HP", "BP", "LP"), "VCF"), (("IN", "L", "R", "IN"), "FX"))):
    n = len(names)
    for i, nm in enumerate(names):
        x = cx0 + (i - (n - 1) / 2) * 36
        jack(x, 60 + r * 52)
        label(x, 60 + r * 52 + 17, nm, 8)
    label(cx0, 60 + r * 52 + 32, mid, 9)
for sx in (cx0 - 120, cx0 + 120):        # the component card sockets (2x3 pins)
    m, d = mask(); d.rectangle([S(sx - 12), S(50), S(sx + 12), S(70)], fill=255)
    over((0.03, 0.03, 0.03), blur(arr(m), 0.3))
    for i in range(3):
        for j in range(2):
            over((0.5, 0.45, 0.3), disc(sx - 7 + i * 7, 56 + j * 8, 1.5))
    label(sx, 82, "CARD", 8, box=True)
# a diode in the left socket (as on the real thing: a part plugged in)
m, d = mask(); d.line([(S(cx0 - 127), S(56)), (S(cx0 - 127), S(30)), (S(cx0 - 113), S(30)), (S(cx0 - 113), S(56))], fill=255, width=S(1.2))
over((0.75, 0.75, 0.72), arr(m))
m, d = mask(); d.rounded_rectangle([S(cx0 - 124), S(24), S(cx0 - 116), S(36)], radius=S(3), fill=255)
over((0.55, 0.15, 0.08), blur(arr(m), 0.3))

# ---------------------------------------------------------------------------------------- the chain rows
for xs, side in ((LEFT, "L"), (RIGHT, "R")):
    x0 = 90 if side == "L" else 1060
    for i, nm in enumerate(("BITE", "RESO", "CUTOFF", "CTL1", "CTL2", "MIX")):
        x = x0 + 20 + i * 122
        if side == "R":
            toggle(x - 26, 238, up=True)
        jack(x, 238)
        line([(x, 246), (x, 268)])
        knob(x, 295, 24, R.uniform(0.2, 0.85), 500 + i + (6 if side == "R" else 0), cap="141516")
        label(x, 334, nm, 11)
    label(x0 + 20 + 1.5 * 122, 312, "VCF", 10)
    label(x0 + 20 + 3.5 * 122, 312, "FX", 10)
knob(cx0, 250, 22, 0.62, 77)                # VOLUME
label(cx0, 284, "VOLUME", 10)
for dx in (-55, 55):
    jack(cx0 + dx, 240)
    jack(cx0 + dx, 315)
label(cx0 - 55, 333, "L", 9); label(cx0 + 55, 333, "R", 9)

# ---------------------------------------------------------------------------------------- the voices
for k, (x, n) in enumerate(zip(LEFT + RIGHT, ("I", "II", "III", "IV", "V", "VI", "VII", "VIII"))):
    voice(x, n, k)
# the bus line from the voices to the tubes
line([(110, 430), (790, 430)], 1.0); line([(1010, 430), (1700, 430)], 1.0)
line([(790, 430), (812, 455)], 1.0); line([(1010, 430), (988, 455)], 1.0)

# ---------------------------------------------------------------------------------------- the tube window
tx0, ty0, tx1, ty1 = 800, 455, 1000, 650
m, d = mask(); d.rounded_rectangle([S(tx0), S(ty0), S(tx1), S(ty1)], radius=S(22), fill=255)
win = blur(arr(m), 0.5)
over((0.015, 0.012, 0.01), win)
for tx in (865, 935):                    # two tubes, glowing at the heater
    m, d = mask(); d.rounded_rectangle([S(tx - 24), S(478), S(tx + 24), S(625)], radius=S(22), fill=255)
    glass = blur(arr(m), 0.6) * win
    over((0.35, 0.3, 0.26), glass * 0.25)
    for gy in range(500, 600, 9):
        m, d = mask(); d.line([(S(tx - 18), S(gy)), (S(tx + 18), S(gy))], fill=255, width=S(1))
        over((0.45, 0.42, 0.38), arr(m) * glass * 0.5)
    heat = np.exp(-(((xx - S(tx)) / S(14)) ** 2 + ((yy - S(585)) / S(22)) ** 2))
    add(AMBER * 1.1, heat * glass * 1.3)
    add(AMBER, np.exp(-(((xx - S(tx)) / S(40)) ** 2 + ((yy - S(580)) / S(60)) ** 2)) * win * 0.35)
    m, d = mask(); d.rounded_rectangle([S(tx - 26), S(612), S(tx + 26), S(640)], radius=S(4), fill=255)
    over((0.88, 0.86, 0.8), blur(arr(m), 0.4) * win)          # the white sockets
    sh = np.exp(-(((xx - S(tx - 13)) / S(4)) ** 2)) * glass    # a highlight down the glass
    add((0.5, 0.5, 0.5), sh * 0.35)
refl = np.clip(1 - (yy - S(ty0)) / S(120), 0, 1) * win * np.exp(-((xx - S(840)) / S(90)) ** 2)
add((0.2, 0.2, 0.22), refl * 0.25)       # the window glass, soft

# ---------------------------------------------------------------------------------------- name, display, keys
ID.text((S(985), S(700)), "DROHNE", font=font(FX, 30), fill=240, anchor="rm")
ID.text((S(985), S(675)), "swtd audio", font=font(FB, 11), fill=200, anchor="rm")
hx, hy = 1010, 690                       # the bee-cell logo: a hexagon, two eyes
ID.regular_polygon((S(hx), S(hy), S(17)), 6, rotation=30, outline=235, width=S(2))
ID.ellipse([S(hx - 8), S(hy - 4), S(hx - 2), S(hy + 2)], outline=235, width=S(2))
ID.ellipse([S(hx + 2), S(hy - 4), S(hx + 8), S(hy + 2)], outline=235, width=S(2))
ox0, oy0, ox1, oy1 = 820, 740, 980, 840
m, d = mask(); d.rectangle([S(ox0), S(oy0), S(ox1), S(oy1)], fill=255)
over((0.01, 0.01, 0.012), arr(m))
oled = Image.new("L", (w, h), 0); OD = ImageDraw.Draw(oled)   # the display: the bee in amber pixels
bx, by = 900, 790
OD.regular_polygon((S(bx), S(by), S(30)), 6, rotation=30, outline=255, width=S(4))
OD.ellipse([S(bx - 14), S(by - 8), S(bx - 3), S(by + 3)], outline=255, width=S(3))
OD.ellipse([S(bx + 3), S(by - 8), S(bx + 14), S(by + 3)], outline=255, width=S(3))
OD.line([(S(bx - 10), S(by + 13)), (S(bx + 10), S(by + 13))], fill=255, width=S(3))
pix = arr(oled)
pix = pix * (((xx // S(2)) % 2 < 1.6) & ((yy // S(2)) % 2 < 1.6))
add(AMBER, pix * 1.1)
add(AMBER, blur(pix, 4) * 0.5)
gl = np.clip(1 - (yy - S(oy0)) / S(70), 0, 1) * arr(m) * np.exp(-((xx - S(860)) / S(60)) ** 2)
add((0.25, 0.25, 0.27), gl * 0.18)       # the glass in front, a soft lamp streak
line([(860, 840), (860, 885)]); line([(940, 840), (940, 885)])
knob(860, 905, 16, 0.5, 41, cap="1a1b1c"); knob(940, 905, 16, 0.5, 42, cap="1a1b1c")
for i, nm in enumerate(("FX/SEQ", "BACK/MULT", "OPT/CFG")):
    x = 840 + i * 60
    m, d = mask(); d.ellipse([S(x - 7), S(950), S(x + 7), S(964)], fill=255)
    over((0.05, 0.05, 0.06), blur(arr(m), 0.4))
    label(x, 985, nm, 8.5, box=True)

# the maker tag, bottom right
tag = os.path.join(ROOT, "res", "swtdr34mz-tag.png")
if os.path.exists(tag):
    t = Image.open(tag).convert("RGBA")
    tw = S(110); t = t.resize((tw, int(t.height * tw / t.width)))
    ta = np.zeros((h, w), np.float32); tc = np.zeros((h, w, 3), np.float32)
    px, py = S(1640) - tw // 2, S(1150)
    a = np.asarray(t, np.float32) / 255.0
    ta[py:py + a.shape[0], px:px + a.shape[1]] = a[..., 3]
    tc[py:py + a.shape[0], px:px + a.shape[1]] = a[..., :3]
    img[:] = img * (1 - ta[..., None] * 0.85) + tc * ta[..., None] * 0.85

# the print last (slightly worn)
pk = arr(ink) * (0.88 + 0.12 * (blur(rng.standard_normal((h, w)), 0.8) > -0.4))
over((0.9, 0.9, 0.87), pk * pm)

out = Image.fromarray((np.clip(img, 0, 1) ** (1 / 1.0) * 255).astype(np.uint8)).resize((W, H), Image.LANCZOS)
out.save(sys.argv[1] if len(sys.argv) > 1 else "drohne-concept.png")
