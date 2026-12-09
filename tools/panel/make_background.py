#!/usr/bin/env python3
"""DROHNE's panel picture: the painted source (tools/panel/source.png, 1536 x 1024) made into the plugin's background.
    python3 tools/panel/make_background.py   ->  res/panel.jpg, res/tubeglow.png, src/ui/PanelGeo.h
What it does to the picture:
  - takes out what moves or is drawn by the code (inpainted, the metal's grain put back): the faders, the toggles, the
    printed names the code prints again, the knobs' pointers (the caps stay, lit as painted; the code draws the line)
  - wipes the text off the label tapes (the tapes stay; the code prints the right names on them)
  - turns every orange or red light cyan (one colour for all that glows)
  - finds each knob (centre, radius) and writes them to src/ui/PanelGeo.h
  - writes the tubes' light as a mask (res/tubeglow.png), for their pulse and crackle"""
import os, cv2, numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
src = cv2.imread(os.path.join(ROOT, "tools/panel/source.png"))
H, W = src.shape[:2]
gray = cv2.cvtColor(src, cv2.COLOR_BGR2GRAY)

# --- the knobs: where they are, how big (Hough circles around where they were measured) -----------------------------
APPROX = [
    ("CHAIN", [(x, 244) for x in (95, 198, 302, 406, 512, 616, 922, 1025, 1130, 1233, 1338, 1440)], (21, 24)),
    ("VOLUME", [(768, 210)], (21, 25)),
    ("PAN", [(x, 396) for x in (164, 317, 472, 626, 942, 1096, 1249, 1402)], (11, 13)),
    ("VKNOB", [(x, y) for x in (114, 268, 422, 577, 892, 1046, 1200, 1353) for y in (461, 551, 641, 731)], (20, 23)),
    ("ENV", [(x, 804) for x in (181, 335, 490, 645, 961, 1115, 1271, 1422)], (11, 13)),
    ("SEL", [(x, 800) for x in (114, 267, 423, 577, 898, 1052, 1207, 1360)], (9, 12)),
    ("ENC", [(731, 765), (802, 766)], (15, 17)),
]
blur3 = cv2.GaussianBlur(gray, (3, 3), 0)
geo = {}
for name, pts, (r0, r1) in APPROX:
    res = []
    for (x, y) in pts:
        R = 40
        win = blur3[y - R:y + R, x - R:x + R]
        best = None
        for p2 in (30, 24, 18, 14, 10):
            c = cv2.HoughCircles(win, cv2.HOUGH_GRADIENT, dp=1, minDist=5, param1=80, param2=p2, minRadius=r0, maxRadius=r1)
            if c is not None:
                cs = c[0][:5]
                best = cs[int(np.argmin([np.hypot(a - R, b - R) for a, b, _ in cs]))]
                break
        res.append((x - R + float(best[0]), y - R + float(best[1]), float(best[2])))
    geo[name] = res

mask = np.zeros((H, W), np.uint8)       # what gets inpainted
grain = []                              # boxes that get the metal's grain back

def box(x0, y0, x1, y1, tex=True):
    cv2.rectangle(mask, (int(x0), int(y0)), (int(x1), int(y1)), 255, -1)
    if tex:
        grain.append((int(x0), int(y0), int(x1), int(y1)))

FADER = [100, 253, 407, 560, 878, 1031, 1184, 1337]
MODT = [196, 349, 502, 655, 975, 1129, 1282, 1436]
LINKT = [892, 994, 1099, 1202, 1307, 1411]
VLED = [(124, 771), (277, 772), (431, 772), (585, 772), (902, 773), (1056, 773), (1210, 773), (1364, 773)]
NUMT = [(142, 772, 6), (296, 772, 9), (451, 772, 11), (604, 772, 11), (921, 773, 9), (1077, 773, 11), (1232, 773, 12), (1384, 773, 14)]
for x in FADER: box(x - 14, 330, x + 15, 413)                     # the faders: screw, slot and cap
for x in MODT: box(x - 18, 327, x + 20, 374)                      # the MOD toggles
for x in LINKT:                                                   # the LINK toggles: nut, and the lever over the frame's edge
    box(x - 14, 175, x + 17, 208)
    box(x - 3, 157, x + 5, 176, tex=False)
box(740, 134, 797, 148)                                           # two garbled names under FX
for x in (272, 412, 555, 872, 980, 1118, 1358): box(x - 11, 116, x + 11, 132, tex=False)   # garbled marks under the patch field
box(833, 88, 857, 101)                                            # a garbled name (EP -> BP, printed by the code)
for (x, y) in VLED: cv2.circle(mask, (x, y), 13, 255, -1)          # the voices' LEDs (the code lights them)
for (x, y, r) in geo["SEL"]: cv2.circle(mask, (int(x - 19.5), int(y)), 8, 255, -1)   # the LEDs beside SEL

# the knobs' pointers: the bright pixels on the black caps
g = gray.astype(np.float32)
for name in ("CHAIN", "VOLUME", "PAN", "VKNOB", "ENV", "ENC", "SEL"):
    for (x, y, r) in geo[name]:
        R = int(r) + 4; x0, y0 = int(x) - R, int(y) - R
        yy, xx = np.mgrid[y0:y0 + 2 * R, x0:x0 + 2 * R]
        m = ((np.hypot(xx - x, yy - y) < 0.93 * r) & (g[y0:y0 + 2 * R, x0:x0 + 2 * R] > 78)).astype(np.uint8)
        mask[y0:y0 + 2 * R, x0:x0 + 2 * R] |= cv2.dilate(m, np.ones((3, 3), np.uint8)) * 255

# the label tapes' text (the white letters on the black tape)
def wipe(cx, cy, hw, hh):
    x0, y0, x1, y1 = int(cx - hw), int(cy - hh), int(cx + hw), int(cy + hh)
    m = (gray[y0:y1, x0:x1] > 92).astype(np.uint8)
    mask[y0:y1, x0:x1] |= cv2.dilate(m, np.ones((3, 3), np.uint8)) * 255

PATCH_X = [79 + 35.45 * i for i in range(16)] + [922.5 + 35.7 * i for i in range(16)]
for x in PATCH_X:
    wipe(x, 57.5, 14, 7)
    wipe(x, 106, 14, 7)
for (x, y, hw) in NUMT: wipe(x, y, hw, 6)                         # the voices' numerals
for x, hw in ((713, 24), (767, 28), (823, 25)): wipe(x, 842, hw, 6)                     # FX/SEQ, BACK/MULT, OPT/CFG

out = cv2.inpaint(src, mask, 4, cv2.INPAINT_TELEA)
# the bigger spots: the steel is brushed across, so each row is filled from its own two ends (the light's gradient),
# and gets the grain of the same rows a little to the side (the calmest stretch found there), edges feathered: they
# read as the same scratched steel, not a smear
o = out.astype(np.float32)
srcf = src.astype(np.float32)
hp = srcf - cv2.GaussianBlur(srcf, (0, 0), 3.0)
energy = cv2.GaussianBlur(np.abs(hp).sum(axis=2), (0, 0), 2.0)
for (x0, y0, x1, y1) in grain:
    w, h = x1 - x0 + 1, y1 - y0 + 1
    L = srcf[y0:y1 + 1, x0 - 4:x0 - 1].mean(axis=1)
    R = srcf[y0:y1 + 1, x1 + 2:x1 + 5].mean(axis=1)
    L = cv2.GaussianBlur(L[None], (0, 0), (2.0, 0.1))[0] if False else L
    sat = lambda a: float((a.max(axis=1) - a.min(axis=1)).mean())
    if sat(L) > 28 and sat(R) <= 28: L = R
    if sat(R) > 28 and sat(L) <= 28: R = L
    t = np.linspace(0, 1, w)[None, :, None]
    low = L[:, None, :] * (1 - t) + R[:, None, :] * t
    low = cv2.GaussianBlur(low, (0, 0), 1.5)
    best = None
    for dx, dy in ((w + 8, 0), (-(w + 8), 0), (2 * (w + 8), 0), (-2 * (w + 8), 0), (0, h + 6), (0, -(h + 6)), (w + 8, h + 6), (-(w + 8), h + 6)):
        sx0, sy0 = x0 + dx, y0 + dy
        if sx0 < 6 or sy0 < 6 or sx0 + w > W - 6 or sy0 + h > H - 6 or mask[sy0:sy0 + h, sx0:sx0 + w].any():
            continue
        d = srcf[sy0:sy0 + h, sx0:sx0 + w]
        if float(np.percentile(d.max(axis=2) - d.min(axis=2), 99)) > 45:   # colourful: wiring, lamps
            continue
        e = float(np.percentile(energy[sy0:sy0 + h, sx0:sx0 + w], 97))   # the calmest: no edge, no wire in it
        if best is None or e < best[0]:
            best = (e, sx0, sy0)
    fill = low + (hp[best[2]:best[2] + h, best[1]:best[1] + w] if best and w * h > 1500 else 0)   # (small spots: no grain borrowed)
    f = np.zeros((h + 8, w + 8), np.float32)
    f[4:4 + h, 4:4 + w] = 1.0
    f = np.clip(cv2.GaussianBlur(f, (0, 0), 1.2)[4:4 + h, 4:4 + w] * 2.0, 0, 1)[..., None]
    o[y0:y1 + 1, x0:x1 + 1] = o[y0:y1 + 1, x0:x1 + 1] * (1 - f) + fill * f
out = np.clip(o, 0, 255).astype(np.uint8)

# --- one colour for all light: orange and red lamps turned cyan ------------------------------------------------------
hsv = cv2.cvtColor(out, cv2.COLOR_BGR2HSV).astype(np.float32)
Hh, S, V = hsv[..., 0], hsv[..., 1], hsv[..., 2]
region = np.zeros((H, W), np.float32)
tapes = np.zeros((H, W), np.float32)
for (tx0, ty0, tx1, ty1) in ((743, 9, 794, 30), (746, 55, 793, 74), (749, 98, 791, 117)): tapes[ty0:ty1, tx0:tx1] = 1.0
def zone(x0, y0, x1, y1): region[y0:y1, x0:x1] = 1.0
zone(30, 18, 1510, 52)          # the patch field's lamps (row one)
zone(640, 20, 900, 150)         # the centre's jacks
zone(690, 800, 848, 830)        # the lamp keys
for (x, y, r) in geo["SEL"]: zone(int(x) - 34, int(y) - 14, int(x) - 6, int(y) + 14)   # beside SEL
orange = ((Hh >= 7) & (Hh <= 30)).astype(np.float32)
red = (((Hh <= 7) | (Hh >= 168)) & (V > 120)).astype(np.float32)
w = np.maximum(orange, red) * region
w *= np.clip((S - 90) / 70, 0, 1) * np.clip((V - 135) / 70, 0, 1)        # lamps and their halo, not the rust
halo = np.zeros((H, W), np.float32); halo[20:150, 700:840] = 1.0      # the centre's lit jacks: their red spill too
w = np.maximum(w, np.maximum(orange, red * 0 + ((Hh <= 8) | (Hh >= 165))) * halo * np.clip((S - 45) / 60, 0, 1) * np.clip((V - 80) / 60, 0, 1) * (1 - tapes))
w = np.clip(cv2.GaussianBlur(w, (0, 0), 1.0) * 1.3, 0, 1)
lit = hsv.copy()
lit[..., 0] = 92
lit[..., 1] = np.clip(S * 0.8, 0, 255)
lit = cv2.cvtColor(np.clip(lit, 0, 255).astype(np.uint8), cv2.COLOR_HSV2BGR).astype(np.float32)
out = (out.astype(np.float32) * (1 - w[..., None]) + lit * w[..., None]).astype(np.uint8)
# the red haze the lit jacks left on the steel round the centre's tapes: back to grey steel (the tapes stay red)
hsv2 = cv2.cvtColor(out, cv2.COLOR_BGR2HSV).astype(np.float32)
haze = (((hsv2[..., 0] <= 12) | (hsv2[..., 0] >= 165)) & (hsv2[..., 1] > 22)).astype(np.float32)
hz = np.zeros((H, W), np.float32); hz[20:150, 696:842] = 1.0
keep = cv2.dilate(tapes, np.ones((3, 3), np.uint8))
k = cv2.GaussianBlur(haze * hz * (1 - keep), (0, 0), 1.0)
hsv2[..., 1] *= 1 - 0.8 * k
out = cv2.cvtColor(np.clip(hsv2, 0, 255).astype(np.uint8), cv2.COLOR_HSV2BGR)
cv2.imwrite(os.path.join(ROOT, "res/panel.jpg"), out, [cv2.IMWRITE_JPEG_QUALITY, 95])

# --- the tubes' light, as a mask over the window ---------------------------------------------------------------------
TX0, TY0, TX1, TY1 = 694, 388, 848, 550
win = out[TY0:TY1, TX0:TX1].astype(np.float32)
b, gg, r = win[..., 0], win[..., 1], win[..., 2]
cyan = np.clip(((b + gg) * 0.5 - r - 10) / 120, 0, 1) * np.clip((b - 40) / 140, 0, 1)
core = np.clip((win.mean(axis=2) - 150) / 90, 0, 1)
glow = np.clip(np.maximum(cyan, core), 0, 1)
glow = cv2.GaussianBlur(glow, (0, 0), 1.2)
cv2.imwrite(os.path.join(ROOT, "res/tubeglow.png"), (glow * 255).astype(np.uint8))

# --- the lamp behind the brass mesh: it keeps its own warm glow (as painted); its light as a mask, for a slow pulse --
MX0, MY0, MX1, MY1 = 690, 866, 850, 1002
mw = out[MY0:MY1, MX0:MX1].astype(np.float32)
mb, mg, mr = mw[..., 0], mw[..., 1], mw[..., 2]
warm = np.clip((mr - mb - 35) / 110, 0, 1) * np.clip((mr - 70) / 140, 0, 1)
warm = cv2.GaussianBlur(warm, (0, 0), 0.7)
cv2.imwrite(os.path.join(ROOT, "res/meshglow.png"), (warm * 255).astype(np.uint8))

# --- the geometry for the code ---------------------------------------------------------------------------------------
with open(os.path.join(ROOT, "src/ui/PanelGeo.h"), "w") as f:
    f.write("/* SPDX-License-Identifier: MPL-2.0\n * Copyright (C) 2026 swtdr34mz (DROHNE) */\n")
    f.write("/* Written by tools/panel/make_background.py: where the knobs sit on res/panel.jpg (x, y, radius; 1536 x 1024). */\n")
    f.write("#pragma once\nnamespace geo\n{\nstruct K { float x, y, r; };\n")
    for name, pts, _ in APPROX:
        f.write("inline constexpr K %s[%d] = {%s};\n" % (name, len(geo[name]), ", ".join("{%.1ff, %.1ff, %.1ff}" % p for p in geo[name])))
    f.write("inline constexpr float TUBES[4] = {%d.0f, %d.0f, %d.0f, %d.0f};   /* res/tubeglow.png's place */\n" % (TX0, TY0, TX1 - TX0, TY1 - TY0))
    f.write("inline constexpr float MESH[4] = {%d.0f, %d.0f, %d.0f, %d.0f};   /* res/meshglow.png's place */\n" % (MX0, MY0, MX1 - MX0, MY1 - MY0))
    f.write("} // namespace geo\n")
print("res/panel.jpg", out.shape, "tubeglow", glow.shape)
