#!/usr/bin/env python3
"""Draws the walnut of the case: assets/walnut.jpg, 4096 pixels across the 1600 units of the window.

A flat-sawn board is a cut through a trunk, so the growth rings are computed as distances from a
wandering pith, then come fibres, pores and the slow light and dark of the figure. Nothing in it is
taken from a photograph. Needs numpy, scipy and Pillow.
SPDX-License-Identifier: AGPL-3.0-only"""
import sys
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, map_coordinates

rng = np.random.default_rng(1980)


def noise(h, w, sy, sx):
    """Smooth noise of unit variance with feature sizes sy, sx in pixels."""
    gy, gx = max(4, int(h / sy) + 4), max(4, int(w / sx) + 4)
    g = rng.standard_normal((gy, gx))
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    a = map_coordinates(g, [y / sy + 1, x / sx + 1], order=3, mode='reflect')
    return a / a.std()


def board(w, h, pith, depth, spacing, wander, tone):
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    # The trunk bends and swells slowly along the board; that is what draws the arches.
    dy = y - pith * h + wander * noise(h, w, 700, 900) + 0.25 * wander * noise(h, w, 160, 420) + 2.2 * noise(h, w, 22, 130)
    z = depth * (1 + 0.55 * noise(h, w, 2000, 700))
    r = np.sqrt(dy * dy + z * z)
    r += 0.35 * spacing * noise(h, w, 60, 500)
    ring = r / spacing
    k = np.floor(ring).astype(int)
    f = ring - k
    per = rng.random(int(k.max()) + 3)                       # every year its own strength
    late = f ** 3.2 * (1 - np.clip((f - 0.93) / 0.07, 0, 1))  # darkens towards the end, stops abruptly
    late = late * (0.35 + 0.65 * per[k])
    figure = 0.6 * noise(h, w, 260, 620) + 0.4 * noise(h, w, 90, 260)
    chatoy = noise(h, w, 340, 60) * 0.6 + noise(h, w, 150, 34) * 0.4   # faint cross bands that catch the light
    fibre = 0.55 * noise(h, w, 2.0, 120) + 0.45 * noise(h, w, 1.3, 46)
    streak = noise(h, w, 7, 1100)
    line = np.abs(noise(h, w, 4.5, 700)) - 0.8              # thin dark bands between the fibres
    # Pores: short dark scratches along the grain, denser in the early wood.
    p = np.zeros((h, w), np.float32)
    n = int(w * h / 95)
    py, px = rng.integers(0, h, n), rng.integers(0, w, n)
    keep = rng.random(n) < 0.35 + 0.65 * (1 - f[py, px])
    for yy, xx in zip(py[keep], px[keep]):
        ln = int(rng.gamma(3.0, 6.5)) + 4
        s = rng.random() * 0.8 + 0.3
        e = min(w, xx + ln)
        p[yy, xx:e] = np.maximum(p[yy, xx:e], s * np.sin(np.linspace(0.25, np.pi - 0.1, ln))[:e - xx])
    p = gaussian_filter(p, (0.45, 0.8))
    v = tone - 0.17 * late + 0.045 * figure + 0.018 * chatoy + 0.046 * fibre + 0.044 * streak + 0.03 * line - 0.21 * p
    v = np.clip(v, 0, 1)
    stops = [0, 0.25, 0.45, 0.62, 0.80, 1.0]
    cols = np.array([[22, 11, 8], [56, 29, 20], [92, 51, 35], [124, 73, 50], [156, 99, 69], [190, 132, 97]], float)
    rgb = np.stack([np.interp(v, stops, cols[:, c]) for c in range(3)], -1)
    red = np.clip(0.5 + 0.5 * noise(h, w, 400, 1100), 0, 1)[..., None]     # redder heart
    return np.clip(rgb * (1 + red * np.array([0.05, -0.03, -0.06])), 0, 255)


W = 4096
front = board(W, 300, 1.5, 60, 21, 62, 0.47)
rail = board(W, 120, 2.4, 30, 15, 26, 0.48)
side = board(2048, 120, -1.2, 40, 17, 30, 0.45)
sheet = np.zeros((540, W, 3))
sheet[0:300] = front
sheet[300:420] = rail
sheet[420:540, 0:2048] = side
sheet[420:540, 2048:4096] = board(2048, 120, 2.1, 40, 17, 30, 0.45)
Image.fromarray(sheet.astype(np.uint8)).save(sys.argv[1] if len(sys.argv) > 1 else 'assets/walnut.jpg', quality=92, subsampling=0)
