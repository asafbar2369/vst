#!/usr/bin/env python3
"""Finds size and place of each printed letter of the design picture, for the program to draw them with real fonts.

  fit_lettering.py <picture at 2x> <folder of the .ttf files> <output .inc> [<proof .png>]

Coordinates in the output are those of the picture at its own size, 1774 x 887.
"""
import pathlib
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from layout import TEXTS  # noqa: E402

FONTS = {"Label": "barlow-condensed-latin-600-normal", "Small": "barlow-condensed-latin-600-normal", "Button": "sofia-sans-semi-condensed-latin-600-normal",
         "Enter": "sofia-sans-condensed-latin-700-normal", "Key": "sofia-sans-condensed-latin-700-normal", "Tab": "sofia-sans-semi-condensed-latin-500-normal", "Vast": "sofia-sans-condensed-latin-400-normal", "Title": "barlow-latin-600-normal",
         "Logo": "encode-sans-condensed-latin-900-normal", "Thin": "fira-sans-condensed-latin-400-italic", "Heavy": "arimo-latin-600-italic"}
picture = np.asarray(Image.open(sys.argv[1]).convert("RGB")).astype(float)
grey = picture.max(2)
K = 4  # finer than the picture at 2x


def box(a, level):
    r, c = np.where((a > level).any(1))[0], np.where((a > level).any(0))[0]
    return r[0], r[-1] + 1, c[0], c[-1] + 1


proof = Image.new("RGB", (1774 * 4, 887 * 4), (26, 26, 26)) if len(sys.argv) > 4 else None
sizes = {}
found = []
for font, text, (x, y, w, h) in TEXTS:
    a = grey[2 * y:2 * (y + h), 2 * x:2 * (x + w)]
    low = np.median(a)
    a = np.clip((a - low) / (np.percentile(a, 99.4) - low), 0, 1)
    r0, r1, c0, c1 = box(a, .5)
    # rows of the ink with parts of a pixel
    prof = a.max(1)
    top = r0 - np.clip((prof[r0 - 1] if r0 else 0) / .8, 0, .6)
    end = r1 + np.clip((prof[r1] if r1 < len(prof) else 0) / .8, 0, .6)
    path = f"{sys.argv[2]}/{FONTS[font]}.ttf"
    b = ImageFont.truetype(path, 1000).getbbox(text, anchor="ls")
    size = 1000 * (end - top) / (b[3] - b[1])
    found.append([font, text, x, y, a, top, end, c0, c1, size, b])
for group in ("Label", "Small", "Key", "Tab", "Button", "Enter"):  # letters of one kind have one size
    mine = [f for f in found if f[0] == group]
    for f in mine:
        f[9] = float(np.median([m[9] for m in mine]))
tabs = [f for f in found if f[0] == "Tab"]  # and one line: that of the words without a letter that goes below it
for f in tabs:
    f[6] = float(np.median([t[6] for t in tabs if t[1] != "SEQ"]))
    f[5] = f[6] - (f[10][3] - f[10][1]) * f[9] / 1000
    if f[1] == "SEQ":
        down = f[10][3] * f[9] / 1000
        f[5], f[6] = f[5] + down, f[6] + down


EVEN = .002  # how much letters are held to the font's own spacing


def fit(font, text, a, top, end, c0, c1, size, b, wide, fine):
    """The error, the baseline and the x of each letter, when they are this much wider than in the font."""
    face = ImageFont.truetype(f"{sys.argv[2]}/{FONTS[font]}.ttf", size * K)
    base = (end + top) / 2 - (b[3] + b[1]) / 2 * size / 1000  # where the baseline is, in pixels of the 2x picture
    H, W = a.shape

    def ink(ch):
        im = Image.new("L", (int(face.getlength(ch)) + 8 * K * 2, H * K))
        ImageDraw.Draw(im).text((8 * K, base * K), ch, 255, font=face, anchor="ls")
        return np.asarray(im.resize((int(round(im.size[0] * wide)), im.size[1]), Image.BICUBIC)).astype(np.float32) / 255

    glyphs = {c: ink(c) for c in set(text)}

    def off(xs):
        c = np.zeros((H * K, W * K), np.float32)
        for ch, gx in zip(text, xs):
            if ch == " ":
                continue
            g = glyphs[ch]
            o = int(round(gx * K - 8 * K * wide))
            l, r = max(0, o), min(W * K, o + g.shape[1])
            if r > l:
                c[:, l:r] = np.maximum(c[:, l:r], g[:, l - o:r - o])
        c = np.asarray(Image.fromarray(c).resize((W // 2, H // 2), Image.BOX).resize((W, H), Image.BICUBIC))
        return float(((c - a) ** 2).mean()) + EVEN * float(np.mean((np.diff(xs) - natural) ** 2) if len(xs) > 1 else 0)

    fb = [v * wide if i % 2 == 0 else v for i, v in enumerate(face.getbbox(text))]
    n = max(1, len(text) - 1)
    track = ((c1 - c0) * K - (fb[2] - fb[0])) / n if len(text) > 1 else 0
    xs = [(c0 * K - fb[0] + face.getlength(text[:i]) * wide + i * track) / K for i in range(len(text))]
    natural = np.diff(xs)
    if len(text) == 1:
        xs = [(c0 + c1) / 2 - (fb[0] + fb[2]) / 2 / K]
    # Words first, then letters, each as far as it gets nearer to the picture.
    words, i = [], 0
    for word in text.split(" "):
        words.append(range(i, i + len(word)))
        i += len(word) + 1
    letters = [[i] for i in range(len(text)) if text[i] != " "]
    best = off(xs)
    for reach, step, groups in ((4, .5, words), (2, .5, letters)) + (((.5, .25, letters),) if fine else ()):
        for g in groups:
            start = list(xs)
            for d in np.arange(-reach, reach + .01, step):
                t = list(start)
                for i in g:
                    t[i] += d
                if (e := off(t)) < best - 1e-7:
                    best, xs = e, t
    for i, ch in enumerate(text):  # a space stands where nothing depends on it
        if ch == " ":
            xs[i] = xs[i - 1]
    return best, base, xs


widths = {}
for font in FONTS:
    mine = [f for f in found if f[0] == font]
    widths[font] = min(np.arange(.82, 1.19, .03), key=lambda w: sum(fit(f[0], f[1], *f[4:], w, False)[0] for f in mine))
print({k: round(float(v), 2) for k, v in widths.items()})
rows = []
for font, text, x, y, a, *rest in found:
    best, base, xs = fit(font, text, a, *rest, widths[font], True)
    if text in ("MIDI", "Master") and font == "Label":  # in one line with the names below them
        xs = [v - 4 for v in xs]
    size = rest[4]
    H, W = a.shape
    m = a > .7
    colour = np.median(picture[2 * y:2 * y + H, 2 * x:2 * x + W][m], 0).astype(int)
    if font == "Vast" or text == "Edit":  # green, and too thin for a pixel of its own colour
        colour = np.array((178, 242, 136))
    rows.append((font, text, size / 2, y + base / 2, colour, [x + v / 2 for v in xs]))
    print(f"{text:40s} {font:7s} size {size / 2:5.2f}  off {best ** .5:.3f}")
    if proof:
        d = ImageDraw.Draw(proof)
        big = ImageFont.truetype(f"{sys.argv[2]}/{FONTS[font]}.ttf", size * 2)
        for ch, gx in zip(text, rows[-1][5]):
            g = Image.new("L", (300, 300))
            ImageDraw.Draw(g).text((50, 200), ch, 255, font=big, anchor="ls")
            g = g.resize((int(300 * widths[font]), 300), Image.BICUBIC)
            proof.paste(Image.new("RGB", g.size, tuple(int(c) for c in colour)), (int(gx * 4 - 50 * widths[font]), int(rows[-1][3] * 4 - 200)), g)

with open(sys.argv[3], "w") as f:
    f.write("// Made by tools/gui/fit_lettering.py: font, text, size, its width, baseline, colour, the x of each letter.\n")
    for font, text, size, base, colour, xs in rows:
        t = text.replace("\u2013", "\\xe2\\x80\\x93")
        f.write(f'{{Print::{font}, "{t}", {size:.2f}f, {widths[font]:.2f}f, {base:.2f}f, 0xff{colour[0]:02x}{colour[1]:02x}{colour[2]:02x}, {{' + ", ".join(f"{v:.2f}f" for v in xs) + "}},\n")
if proof:
    proof.save(sys.argv[4])
