#!/usr/bin/env python3
"""Cuts the two panel fonts from the variable font Saira (OFL 1.1, github.com/google/fonts, ofl/saira).
The licence reserves the name Saira, so the cuts are called P5 Panel. Needs fontTools.
Usage: make_fonts.py Saira[wdth,wght].ttf assets
SPDX-License-Identifier: AGPL-3.0-only"""
import sys
from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

for style, wdth, wght in (('Wide', 112, 640), ('Narrow', 86, 640)):
    f = instantiateVariableFont(TTFont(sys.argv[1]), {'wdth': wdth, 'wght': wght})
    o = subset.Options(); o.layout_features = ['kern']; o.name_IDs = ['*']; o.notdef_outline = True
    s = subset.Subsetter(o); s.populate(unicodes=list(range(32, 127)) + [0xb7, 0x2013, 0x2026, 0x2190, 0x2191, 0x2192, 0x2193]); s.subset(f)
    for n in list(f['name'].names):
        if n.nameID in (1, 3, 4, 6, 16, 17, 18, 21, 22, 25): f['name'].removeNames(nameID=n.nameID)
    fam = 'P5 Panel ' + style
    for i, v in ((1, fam), (2, 'Regular'), (3, fam + ' 1.0'), (4, fam), (6, fam.replace(' ', ''))):
        f['name'].setName(v, i, 3, 1, 0x409)
    f['OS/2'].usWeightClass = 400; f['OS/2'].fsSelection = 0x40; f['head'].macStyle = 0
    for t in ('STAT', 'DSIG', 'MVAR'):
        if t in f: del f[t]
    f.save(f'{sys.argv[2]}/P5Panel{style}.ttf')
    print(fam, f['head'].unitsPerEm, 'caps', f['OS/2'].sCapHeight)
