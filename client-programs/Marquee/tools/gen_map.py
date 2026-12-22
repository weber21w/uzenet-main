#!/usr/bin/env python3
"""Builds vm/map_data.c from the test map below.

A map is a list of convex sectors. Each sector is a polygon (any winding) plus
floor/ceiling heights, flats and light. Edges shared by two sectors (same two
vertices) become portals automatically. Wall textures default to the sector's
`wall` texture; `walls` overrides them per edge index (in the order the points
are written), and `mirror` marks mirror edges.

World units: 2 units per texel, the eye is 40 units above the floor.

usage: gen_map.py OUT.c
"""
import math
import sys

# texture ids: index into the wall atlas built by gen_assets.py
T = {n: i for i, n in enumerate(
    ['brick', 'stucco', 'tile', 'wood', 'curtain', 'poster', 'screen', 'door', 'mirror', 'lamp',
     'hedge', 'stone'])}
F = {n: i for i, n in enumerate(['asphalt', 'carpet', 'tilefloor', 'plaster', 'grass', 'water'])}

SKY = 1        # sector flag: sky ceiling
WATER = 2      # sector flag: water floor (scrolls; players wade)

# An original block: a street outside a small cinema. Coordinates have y north.
SECTORS = [
    # 0 street, sky above; the north edge has the cinema's entrance at x 224..288
    dict(pts=[(40, 0), (512, 0), (512, 64), (512, 128), (512, 192), (288, 192), (224, 192),
              (0, 192), (0, 40)],
         floor=0, ceil=240, ftex='asphalt', ctex='plaster', light=1, flags=SKY,
         wall='brick', walls={5: 'stucco'}),
    # 1 entrance step under the marquee
    dict(pts=[(224, 192), (288, 192), (288, 224), (224, 224)],
         floor=8, ceil=104, ftex='tilefloor', ctex='plaster', light=1, wall='stucco'),
    # 2 foyer
    dict(pts=[(160, 224), (224, 224), (288, 224), (384, 224), (384, 304), (384, 336),
              (384, 416), (288, 416), (224, 416), (160, 416), (128, 384), (128, 256)],
         floor=8, ceil=152, ftex='carpet', ctex='plaster', light=1,
         wall='wood', walls={0: 'lamp', 2: 'poster', 3: 'lamp', 6: 'poster', 8: 'lamp', 9: 'poster',
                             10: 'curtain', 11: 'poster'}),
    # 3 corridor to the auditorium
    dict(pts=[(224, 416), (288, 416), (288, 480), (224, 480)],
         floor=8, ceil=120, ftex='carpet', ctex='plaster', light=2, wall='lamp'),
    # 4..6 auditorium rows, stepping down toward the stage
    dict(pts=[(96, 480), (224, 480), (288, 480), (416, 480), (416, 576), (96, 576)],
         floor=8, ceil=224, ftex='carpet', ctex='plaster', light=2, wall='curtain'),
    dict(pts=[(96, 576), (416, 576), (416, 672), (96, 672)],
         floor=-8, ceil=224, ftex='carpet', ctex='plaster', light=3, wall='curtain'),
    dict(pts=[(96, 672), (416, 672), (416, 736), (96, 736)],
         floor=-24, ceil=224, ftex='carpet', ctex='plaster', light=3, wall='curtain'),
    # 7 stage, splayed toward the screen on its north wall
    dict(pts=[(96, 736), (416, 736), (416, 770), (360, 800), (152, 800), (96, 770)],
         floor=16, ceil=224, ftex='plaster', ctex='plaster', light=1,
         wall='curtain', walls={3: 'screen'}),
    # 8 washroom off the foyer; its east wall is a mirror between tiled ends
    dict(pts=[(384, 272), (512, 272), (512, 288), (512, 352), (512, 368), (384, 368),
              (384, 336), (384, 304)],
         floor=8, ceil=120, ftex='tilefloor', ctex='plaster', light=0,
         wall='tile', mirror={2}),
] + [
    # ---- outside: a courtyard east of the street, a sunken canal, a far bank ----
    # 9 courtyard; its east edge is cut into parapet and open segments
    dict(pts=[(512, -64), (692, -64), (692, 0), (692, 40), (692, 80), (692, 112), (692, 152),
              (692, 192), (692, 256), (512, 256), (512, 128), (512, 64)],
         floor=0, ceil=160, ftex='grass', ctex='plaster', light=0, flags=SKY,
         wall='brick', walls={1: 'stone', 2: 'stone', 3: 'stone', 4: 'stone', 5: 'stone',
                              6: 'stone', 7: 'stone'}),
] + [
    # 10..16 the canal edge, 12 units wide: low parapets (floor 20) and open gaps
    dict(pts=[(692, y0), (704, y0), (704, y1), (692, y1)],
         floor=fl, ceil=160, ftex='tilefloor', ctex='plaster', light=0, flags=SKY, wall='stone')
    for y0, y1, fl in ((-64, 0, 20), (0, 40, 0), (40, 80, 20), (80, 112, 4), (112, 152, 20),
                       (152, 192, 0), (192, 256, 20))
] + [
    # 17 canal, south of the bridge; 18 the bridge; 19 canal, north of it
    dict(pts=[(704, -64), (768, -64), (768, 80), (704, 80), (704, 40), (704, 0)],
         floor=-16, ceil=160, ftex='water', ctex='plaster', light=0, flags=SKY | WATER, wall='stone'),
    dict(pts=[(692, 80), (704, 80), (768, 80), (768, 112), (704, 112), (692, 112)][1:5],
         floor=4, ceil=160, ftex='asphalt', ctex='plaster', light=0, flags=SKY, wall='stone'),
    dict(pts=[(704, 112), (768, 112), (768, 256), (704, 256), (704, 192), (704, 152)],
         floor=-16, ceil=160, ftex='water', ctex='plaster', light=0, flags=SKY | WATER, wall='stone'),
    # 20 the far bank, hedged in; its low ceiling keeps the hedges low under the sky
    dict(pts=[(768, -64), (840, -64), (840, 256), (768, 256), (768, 112), (768, 80)],
         floor=0, ceil=44, ftex='grass', ctex='plaster', light=0, flags=SKY, wall='hedge'),
]


def area2(pts):
    return sum(pts[i][0] * pts[(i + 1) % len(pts)][1] - pts[(i + 1) % len(pts)][0] * pts[i][1]
               for i in range(len(pts)))


def build():
    walls = []        # (x, y, point2, next, tex, flags)
    sectors = []
    edges = {}        # (p, q) -> wall index
    for si, s in enumerate(SECTORS):
        pts = list(s['pts'])
        n = len(pts)
        # walls go clockwise (interior on the right) so front faces project left to right
        rev = area2(pts) > 0
        if rev:
            pts.reverse()
        w0 = len(walls)
        for k in range(n):
            # edge k of the reversed list is the original edge n-2-k, walked backwards
            orig_edge = (n - 2 - k) % n if rev else k
            tex = s.get('walls', {}).get(orig_edge, s['wall'])
            flags = 1 if orig_edge in s.get('mirror', ()) else 0
            if flags:
                tex = 'mirror'
            p, q = pts[k], pts[(k + 1) % n]
            edges[(p, q)] = len(walls)
            ang = round(math.atan2(q[1] - p[1], q[0] - p[0]) * 512 / math.pi) & 1023
            ln = round(math.hypot(q[0] - p[0], q[1] - p[1]))
            walls.append([p[0], p[1], w0 + (k + 1) % n, -1, T[tex], flags, ang, ln])
        sectors.append([w0, n, s['floor'], s['ceil'], F[s['ftex']], F[s['ctex']],
                        s['light'], s.get('flags', 0)])
    for (p, q), wi in edges.items():
        twin = edges.get((q, p))
        if twin is not None:
            for si, sec in enumerate(sectors):
                if sec[0] <= twin < sec[0] + sec[1]:
                    walls[wi][3] = si
    return walls, sectors


def main():
    walls, sectors = build()
    assert len(sectors) <= 128, "render.c MAX_SECTORS is 128"
    out = ['/* Generated by tools/gen_map.py. Do not edit. */', '#include "map.h"', '',
           'const int map_nsectors = %d;' % len(sectors),
           'const int map_nwalls = %d;' % len(walls), '',
           'struct wall map_walls[%d] = {' % len(walls)]
    for w in walls:
        out.append('    { %d, %d, %d, %d, %d, %d, %d, %d },' % tuple(w))
    out += ['};', '', 'struct sector map_sectors[%d] = {' % len(sectors)]
    for s in sectors:
        out.append('    { %d, %d, %d, %d, %d, %d, %d, %d },' % tuple(s))
    out += ['};', '']
    with open(sys.argv[1], 'w') as f:
        f.write('\n'.join(out))
    portals = sum(1 for w in walls if w[3] >= 0)
    print('%d sectors, %d walls (%d portal sides)' % (len(sectors), len(walls), portals))


if __name__ == '__main__':
    main()
