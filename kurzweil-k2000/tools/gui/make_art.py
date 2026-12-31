#!/usr/bin/env python3
"""Makes the panel's artwork from the design picture at twice its size.

  make_art.py <picture at 2x> <output folder>

panel: the picture with everything that moves or changes taken out: fader caps, the dimple of the wheel, the display, lit LEDs, texts.
parts: those things, to be drawn where they are now. Where they lie in it is in kParts of app/source/Art.h, which this prints.
Coordinates here are those of the picture at its own size, 1774 x 887.
"""
import pathlib
import sys

import cv2
import numpy as np
from PIL import Image

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from layout import PATCHES  # noqa: E402

src = np.asarray(Image.open(sys.argv[1]).convert("RGB")).astype(np.float32)
panel = src.copy()
rng = np.random.default_rng(1)


def px(*v):
    return [int(round(2 * a)) for a in v]


def cut(x, y, w, h, a=None):
    x, y, w, h = px(x, y, w, h)
    return (src if a is None else a)[y:y + h, x:x + w].copy()


def paste(a, x, y):
    x, y = px(x, y)
    panel[y:y + a.shape[0], x:x + a.shape[1]] = a


def fill(mask, x, y, w, h, grain=1.0):
    """Fills what the mask covers from what is around it, with the grain of the surroundings."""
    x, y, w, h = px(x, y, w, h)
    part = panel[y:y + h, x:x + w]
    around = cv2.dilate(mask.astype(np.uint8), np.ones((13, 13))).astype(bool)
    done = cv2.inpaint(np.clip(part, 0, 255).astype(np.uint8), mask.astype(np.uint8) * 255, 5, cv2.INPAINT_TELEA).astype(np.float32)
    done = np.where(mask[..., None], cv2.GaussianBlur(done, (0, 0), 3), done)
    rough = (part - cv2.GaussianBlur(part, (0, 0), 3))[~around].mean(1)
    rough = np.percentile(np.abs(rough), 60) / .84 if rough.size else 1  # not of the edges in it
    noise = cv2.GaussianBlur(rng.normal(size=mask.shape).astype(np.float32), (0, 0), .9)
    done += (noise / noise.std() * rough * grain)[..., None] * mask[..., None]
    panel[y:y + h, x:x + w] = np.where(mask[..., None], done, part)


# The printing: letters and symbols are drawn with fonts and paths, sharp at any size. The tabs' words come off further down.
def rough(x, y, w, h):  # the texture alone
    a = cut(x, y, w, h)
    return a - cv2.GaussianBlur(a, (0, 0), 5)


TEXTURE = {"panel": rough(442, 396, 256, 42), "bar": rough(384, 14, 215, 30)}


def replace(x, y, w, h, kind):
    """What is in the box makes way for the light around it, and for the texture of that part of the panel."""
    x, y, w, h = px(x, y, w, h)
    part = panel[y:y + h, x:x + w].copy()
    s, t = np.linspace(0, 1, w)[None, :, None], np.linspace(0, 1, h)[:, None, None]
    if kind == "key":  # each row as at its ends
        l, r = part[:, :3].mean(1), part[:, -3:].mean(1)
        new = l[:, None] * (1 - s) + r[:, None] * s + rng.normal(size=(h, w, 1)) * .7
        edge = np.minimum(np.arange(w), np.arange(w)[::-1])[None, :, None] / 4
    else:
        smooth = lambda v: cv2.GaussianBlur(np.pad(v, ((40, 40), (0, 0)), "reflect")[:, None] if len(v) > 41 else np.repeat(v.mean(0)[None, None], len(v) + 80, 0), (0, 0), 14)[40:-40, 0]
        l, r = smooth(part[:, :5].mean(1)), smooth(part[:, -5:].mean(1))
        u, d = smooth(part[:5].mean(0)), smooth(part[-5:].mean(0))
        corner = (l[0] + u[0]) / 2 * (1 - s) * (1 - t) + (r[0] + u[-1]) / 2 * s * (1 - t) + (l[-1] + d[0]) / 2 * (1 - s) * t + (r[-1] + d[-1]) / 2 * s * t
        new = l[:, None] * (1 - s) + r[:, None] * s + u[None] * (1 - t) + d[None] * t - corner
        tile = TEXTURE[kind]
        tile = np.concatenate([tile, tile[:, ::-1]], 1)
        tile = np.concatenate([tile, tile[::-1]], 0)
        new = new + np.tile(tile, (h // tile.shape[0] + 1, w // tile.shape[1] + 1, 1))[:h, :w]
        edge = np.minimum(np.minimum(np.arange(w), np.arange(w)[::-1])[None], np.minimum(np.arange(h), np.arange(h)[::-1])[:, None])[..., None] / 5
    k = np.clip(edge, 0, 1)
    panel[y:y + h, x:x + w] = new * k + part * (1 - k)


for box, kind in PATCHES:
    replace(*box, kind)
panel[666:718, 2836:2894] = panel[666:718, 2915:2973]  # "+/-" fills its key: the face comes from the key beside it
parts = []  # name, image with alpha


def part(name, image, alpha=None):
    a = np.full(image.shape[:2], 255.) if alpha is None else alpha
    parts.append((name, np.dstack([image, a])))


def feather(h, w, edge):
    y = np.minimum(np.arange(h), np.arange(h)[::-1])[:, None] + 1
    x = np.minimum(np.arange(w), np.arange(w)[::-1])[None] + 1
    return np.clip(np.minimum(x * 99, y) / edge, 0, 1) * 255


# The faders. Each slot is free where the other's cap is: above the volume's, below the controller's.
CAP = 54
part("capVolume", cut(319, 312, 37, CAP), feather(2 * CAP, 74, 10))
part("capController", cut(393.5, 232, 37, CAP), feather(2 * CAP, 74, 10))
vol, con = cut(316, 229, 42, 186), cut(390.5, 229, 42, 186)
clean = vol.copy()
a, b = px(306 - 229, 372 - 229)
clean[b:] = vol[b:]
above, below = vol[a - 24:a].mean(0), vol[b:b + 16].mean(0)
for r in range(a, b):  # between the free ends
    t = (r - a) / (b - a)
    clean[r] = above * (1 - t) + below * t + rng.normal(size=(84, 1)) * .8
paste(clean, 316, 229)
c = con.copy()
end = px(300 - 229)[0]
top = clean[:end] + (con[end:end + 60].mean((0, 1)) - clean[end:end + 60].mean((0, 1)))
w = np.linspace(1, 0, 20)[:, None, None]
c[:end] = top
c[end:end + 20] = (clean[end:end + 20] + con[end:end + 60].mean((0, 1)) - clean[end:end + 60].mean((0, 1))) * w + con[end:end + 20] * (1 - w)
paste(c, 390.5, 229)

# The dimple of the wheel, which is at 38, -5.5 from the middle.
D = 16
yy, xx = np.mgrid[0:4 * D, 0:4 * D] - (2 * D - .5)
far = np.hypot(xx, yy)
part("dimple", cut(1367 - D, 281.2 - D, 2 * D, 2 * D), np.clip((2 * 13.2 - far) / 5, 0, 1) * 255)
hole = np.zeros((2 * 60, 2 * 60), bool)
yy, xx = np.mgrid[0:120, 0:120]
hole[np.hypot(xx - 60, yy - 60) < 2 * 12.6] = True
fill(hole, 1367 - 30, 281.2 - 30, 60, 60, grain=.3)

# The lights of the mode buttons.
part("ledOn", cut(478, 231, 31, 20))
paste(cut(478, 278, 31, 20), 478, 231)

# The display: its paper without the writing.
x, y, w, h = px(788, 242, 322, 99)
lcd = src[y:y + h, x:x + w]
light = lcd.sum(2)
paper = cv2.erode((light > .93 * cv2.dilate(light, np.ones((61, 61)))).astype(np.uint8), np.ones((3, 3))).astype(bool)
v, u = np.mgrid[0:h, 0:w].astype(np.float32)
u, v = u / w * 2 - 1, v / h * 2 - 1
terms = np.stack([np.ones_like(u), u, v, u * u, v * v, u * v, u ** 4, v ** 4, v ** 8, u ** 10], -1)
fit = np.stack([terms @ np.linalg.lstsq(terms[paper], lcd[..., k][paper], rcond=None)[0] for k in range(3)], -1)
rim = np.minimum.reduce([np.arange(w)[None] + np.zeros((h, 1)), (w - 1 - np.arange(w))[None] + np.zeros((h, 1)),
                         np.arange(h)[:, None] + np.zeros((1, w)), (h - 1 - np.arange(h))[:, None] + np.zeros((1, w))])
k = np.clip((rim - 4) / 8, 0, 1)[..., None]
panel[y:y + h, x:x + w] = fit * k + np.where(paper[..., None], lcd, np.minimum(lcd, fit) * .5 + fit * .5) * (1 - k)

r0, r1 = px(313 - 242, 322 - 242)  # the ends of its line
for r in range(r0, r1):
    t = (r - r0) / (r1 - r0)
    for c in (slice(x, x + 24), slice(x + w - 24, x + w)):
        panel[y + r, c] = panel[y + r0 - 3, c] * (1 - t) + panel[y + r1 + 3, c] * t

# Texts that change: the program's name, the voices. Each row is as at its ends.
for box in ((656, 13, 430, 32), (1451, 818, 110, 26)):
    x, y, w, h = px(*box)
    left, right = src[y:y + h, x:x + 8].mean(1), src[y:y + h, x + w - 8:x + w].mean(1)
    t = np.linspace(0, 1, w)[None, :, None]
    panel[y:y + h, x:x + w] = left[:, None] * (1 - t) + right[:, None] * t + rng.normal(size=(h, w, 1)) * .8

# The meter, all lit and all dark. In the picture it is lit up to here:
METER = 1626
x, y, w, h = px(1580, 819, 147, 25)
bar = src[y:y + h, x:x + w]
m = px(METER - 1580)[0]
bright, faint = (np.percentile(p.reshape(-1, 3), 88, 0) for p in (bar[14:-14, 6:m - 4], bar[14:-14, m + 30:-10]))
inside = np.zeros((h, w, 1), np.float32)
inside[8:-8, 4:-4] = 1
inside = cv2.GaussianBlur(inside, (0, 0), 2)[..., None]
off, on = bar.copy(), bar.copy()
off[:, :m] = bar[:, :m] * (faint / bright * inside[:, :m] + 1 - inside[:, :m])
on[:, m:] = bar[:, m:] * (bright / faint * inside[:, m:] + 1 - inside[:, m:])
panel[y:y + h, x:x + w] = off
part("meterOn", on)

# The tabs: each one lit, and the first one not.
TABS = [(40, 184.5), (193.5, 331), (341.5, 479.5), (491.5, 629.5), (641.5, 779.5), (792.5, 931), (943.5, 1081.5), (1094.5, 1239)]
TOP, HIGH, M = 802, 57, 4
def blank(a):  # without the word on it: each row is as at its sides
    a = a.copy()
    w = a.shape[1]
    l, r = a[:, 26:34].mean(1), a[:, w - 34:w - 26].mean(1)
    t = np.linspace(0, 1, w - 60)[None, :, None]
    a[16:-16, 30:w - 30] = (l[:, None] * (1 - t) + r[:, None] * t)[16:-16] + rng.normal(size=(a.shape[0] - 32, w - 60, 1)) * .6
    return a
def wide(a, w):  # stretched in its middle
    side = 40
    return np.concatenate([a[:, :side], cv2.resize(a[:, side:-side], (w - 2 * side, a.shape[0])), a[:, -side:]], 1)
images = [cut(a - M, TOP, b - a + 2 * M, HIGH) for a, b in TABS]
bare = [blank(i) for i in images]
for i, image in enumerate(images):
    part(f"tab{i}", wide(bare[0], image.shape[1]))
    paste(wide(bare[7], image.shape[1]) if i == 0 else bare[i], TABS[i][0] - M, TOP)

# Where the keys are: white ones by the gaps near their lower ends, black ones by their dark lower ends.
row = src[2 * 700, 2 * 255:2 * 1748].max(1)
gaps = [r for r in np.split(np.where(row < 120)[0], np.where(np.diff(np.where(row < 120)[0]) > 2)[0] + 1)]
whites = [255 + (g[0] + g[-1] + 1) / 4 for g in gaps]
row = src[2 * 620, 2 * 262:2 * 1738].max(1)
dark = np.where(row < 150)[0]
blacks = [(262 + g[0] / 2, 262 + (g[-1] + 1) / 2) for g in np.split(dark, np.where(np.diff(dark) > 2)[0] + 1) if len(g) > 30]
print(f"// {len(whites) - 1} white keys, {len(blacks)} black ones")
print("constexpr float kWhiteEdges[] = {" + ", ".join(f"{w:.1f}f" for w in whites) + "};")
print("constexpr float kBlackLeft[] = {" + ", ".join(f"{a:.1f}f" for a, _ in blacks) + "};")

out = sys.argv[2]
Image.fromarray(np.clip(panel + .5, 0, 255).astype(np.uint8)).save(f"{out}/panel.jpg", quality=95, subsampling=0, optimize=True)
height = max(p.shape[0] for _, p in parts)
rows, at, line, y = [], 2, 0, 2
W = 1400
places = []
for name, p in parts:
    if at + p.shape[1] + 2 > W:
        y, at, line = y + line + 2, 2, 0
    places.append((name, at, y, p))
    at, line = at + p.shape[1] + 2, max(line, p.shape[0])
sheet = np.zeros((y + line + 2, W, 4), np.float32)
for name, x, y, p in places:
    sheet[y:y + p.shape[0], x:x + p.shape[1]] = p
    print(f'    {{"{name}", {x}, {y}, {p.shape[1]}, {p.shape[0]}}},')
Image.fromarray(np.clip(sheet + .5, 0, 255).astype(np.uint8)).save(f"{out}/parts.png", optimize=True)
