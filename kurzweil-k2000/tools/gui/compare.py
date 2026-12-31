"""Compares a picture of the program's panel with the design picture: compare.py <design> <panel> <out.png>

Both are 1774 x 887. Left out is what the machine writes itself: the display, the program's name, the voices and the meter.
"""
import sys

import cv2
import numpy as np
from PIL import Image

a, b = (np.asarray(Image.open(p).convert("RGB")).astype(float) for p in sys.argv[1:3])
assert a.shape == b.shape == (887, 1774, 3), (a.shape, b.shape)
use = np.ones(a.shape[:2], bool)
for x, y, w, h in ((786, 240, 326, 103), (654, 10, 434, 40), (1441, 809, 297, 44), (1756, 869, 18, 18)):
    use[y:y + h, x:x + w] = False
d = np.abs(a - b).mean(2)
soft = np.abs(cv2.GaussianBlur(a, (0, 0), 3) - cv2.GaussianBlur(b, (0, 0), 3)).mean(2)
print(f"of 255: mean difference {d[use].mean():.2f}, over 24 at {100 * (d[use] > 24).mean():.2f} % of the pixels; blurred over 3 pixels {soft[use].mean():.2f}, at most {soft[use].max():.1f}")
Image.fromarray(np.clip(np.where(use, d, 0) * 4, 0, 255).astype(np.uint8)).save(sys.argv[3])
