#!/usr/bin/env python3
"""Makes data/data.inc for RoadDemo: sprites and the scrolling background as
runs of one colour, and the 1/z table used to project the road.

Colours are Uzebox BBGGGRRR. Art is drawn here as text, one character per
pixel; a sprite row is shown on two scanlines like every row of the mode.
Also writes data/preview.png with every sprite, to check the art.
"""
import math, os

OUT = os.path.join(os.path.dirname(__file__), '..', 'data')
TRANSPARENT = 0x01  # never used as a colour: a run of it is not drawn

def rgb(r, g, b):
    """24-bit colour to the nearest BBGGGRRR"""
    return (round(b / 255 * 3) << 6) | (round(g / 255 * 7) << 3) | round(r / 255 * 7)

def to_rgb(c):
    return ((c & 7) * 255 // 7, ((c >> 3) & 7) * 255 // 7, (c >> 6) * 255 // 3)

def runs(row):
    """a list of colours -> [(colour, length)]"""
    out = []
    for c in row:
        if out and out[-1][0] == c:
            out[-1][1] += 1
        else:
            out.append([c, 1])
    return [tuple(r) for r in out]

# ------------------------------------------------------------------ sprites
def art(text, pal):
    rows = [l for l in text.strip('\n').split('\n')]
    w = max(len(r) for r in rows)
    return [[pal[ch] if ch in pal else TRANSPARENT for ch in r.ljust(w)] for r in rows]

TREE = art("""
.........LG.........
........LLGG........
.......LLGGGD.......
......LLLGGGDD......
.....LLLGGGGDDD.....
.......LLGGDD.......
.....LLLGGGGDDD.....
....LLLLGGGGDDDD....
...LLLLGGGGGGDDDD...
.....LLLGGGGDDD.....
...LLLLGGGGGGDDDD...
..LLLLLGGGGGGDDDDD..
.LLLLLGGGGGGGGDDDDD.
dddddddddddddddddddd
........bbBB........
........bbBB........
........bbBB........
""", {'d': rgb(10, 60, 20), 'G': rgb(40, 150, 50), 'L': rgb(90, 200, 80),
      'D': rgb(20, 100, 30), 'b': rgb(110, 60, 20), 'B': rgb(160, 100, 40)})

SIGN = art("""
yyyyyyyyyyyyyyyy
yykkkyyyyykkkyyy
yyykkkyyyyykkkyy
yyyykkkyyyyykkky
yyykkkyyyyykkkyy
yykkkyyyyykkkyyy
yyyyyyyyyyyyyyyy
.......gg.......
.......gg.......
.......gg.......
""", {'y': rgb(250, 210, 20), 'k': rgb(20, 20, 20), 'g': rgb(120, 120, 120)})
SIGN_L = [row[::-1] for row in SIGN]  # points the other way, for the left side

BUSH = art("""
....dGGd....
..dGLLGGGd..
.dGLLGGGGDd.
dGGGGGGGGDDd
dddddddddddd
""", {'d': rgb(10, 70, 20), 'G': rgb(40, 140, 40), 'L': rgb(100, 200, 70), 'D': rgb(20, 90, 30)})

CAR = art("""
..........kkkkkkkkkkkkkkkkkkkk..........
........kkWWWWWWWWWWWWWWWWWWWWkk........
.......kWWwwwwwwwwwwwwwwwwwwwwWWk.......
......kWWwwwwwwwwwwwwwwwwwwwwwwWWk......
.....kRRRRRRRRRRRRRRRRRRRRRRRRRRRRk.....
...kkRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRkk...
..kRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRk..
.kRRLLLLRRRRRRRRRRRRRRRRRRRRRRRRLLLLRRk.
.kRRLLLLRRRRkkkkkkkkkkkkkkkkRRRRLLLLRRk.
.kRRRRRRRRRRkGGGGGGGGGGGGGGkRRRRRRRRRRk.
kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk
TTTTTTTT........................TTTTTTTT
TTTTTTTT........................TTTTTTTT
""", {'k': rgb(20, 20, 20), 'W': rgb(200, 200, 210), 'w': rgb(120, 170, 230),
      'R': rgb(220, 30, 30), 'L': rgb(255, 160, 40), 'G': rgb(160, 160, 160), 'T': rgb(40, 40, 40)})

# --------------------------------------------------------- the race cars
# Every car is drawn from the same art, seen from behind and above at one of
# NROT angles(its heading relative to the road). BODY and BODY_DK are
# placeholders: sprite_row(rows.S) swaps in the car's own two colours.
BODY, BODY_DK = 0x03, 0x04
NROT = 32
CAR_PXU, CAR_ROWU = 28, 14   # art pixels per unit across, rows per unit up(rows are 2 scanlines)
ELEV = math.radians(20)      # how far above the car it is seen from

TYRE, HELMET, RAIN_L = rgb(30, 30, 30), rgb(240, 240, 240), rgb(255, 60, 30)
SHADOW = rgb(40, 40, 90)  # the car's shadow on the ground
# its outline under the car(x, y as car_boxes), turned with the car, and
# where the sun puts it: a little right and nearer the camera
SHADOW_PTS = [(-0.34, -0.84), (0.34, -0.84), (0.46, -0.70), (0.46, 0.60), (0.34, 0.74),
              (-0.34, 0.74), (-0.46, 0.60), (-0.46, -0.70)]
SHADOW_OFF = (0.06, -0.08)

def car_boxes():
    """A simple open-wheel(F1) car as boxes (x0, x1, y0, y1, z0, z1, top,
    side, back, front) in units: x right, y forward, z up. It is 1 wide and
    1.7 long(RCF1's capsule). The suspension arms are thin boxes"""
    B, D, T = BODY, BODY_DK, TYRE
    return [
        (-0.52, -0.32, -0.80, -0.46, 0.0, 0.27, T, T, T, T),   # rear tyres
        ( 0.32,  0.52, -0.80, -0.46, 0.0, 0.27, T, T, T, T),
        (-0.50, -0.34,  0.40,  0.64, 0.0, 0.22, T, T, T, T),   # front tyres
        ( 0.34,  0.50,  0.40,  0.64, 0.0, 0.22, T, T, T, T),
        (-0.32,  0.32, -0.66, -0.62, 0.13, 0.16, T, T, T, T),  # rear arms
        (-0.34,  0.34,  0.50,  0.54, 0.10, 0.13, T, T, T, T),  # front arms
        (-0.17,  0.17, -0.62,  0.44, 0.04, 0.20, B, D, D, D),  # tub
        (-0.08,  0.08,  0.44,  0.80, 0.04, 0.14, B, D, D, D),  # nose
        (-0.30, -0.17, -0.48,  0.02, 0.04, 0.21, B, D, D, D),  # sidepods
        ( 0.17,  0.30, -0.48,  0.02, 0.04, 0.21, B, D, D, D),
        (-0.10,  0.10, -0.66, -0.20, 0.20, 0.33, B, D, D, D),  # engine cover
        (-0.07,  0.07, -0.20, -0.04, 0.20, 0.32, HELMET, HELMET, HELMET, HELMET),
        (-0.11,  0.11, -0.04,  0.04, 0.20, 0.23, T, T, T, T),  # cockpit rim
        (-0.03,  0.03, -0.84, -0.82, 0.09, 0.15, RAIN_L, RAIN_L, RAIN_L, RAIN_L),
        (-0.42,  0.42, -0.88, -0.78, 0.33, 0.40, B, D, B, B),  # rear wing
        (-0.44, -0.40, -0.88, -0.74, 0.16, 0.40, D, D, D, D),  # its endplates
        ( 0.40,  0.44, -0.88, -0.74, 0.16, 0.40, D, D, D, D),
        (-0.46,  0.46,  0.76,  0.86, 0.02, 0.06, B, D, D, B),  # front wing
    ]

def render_car(a):
    """the car turned a radians to its right: (pixels, anchor x, anchor row)
    with the anchor the ground under its centre"""
    ca, sa, ce, se = math.cos(a), math.sin(a), math.cos(ELEV), math.sin(ELEV)
    rot = lambda x, y: (x * ca + y * sa, -x * sa + y * ca)
    proj = lambda x, y, z: (rot(x, y)[0] * CAR_PXU, -(z * ce + rot(x, y)[1] * se) * CAR_ROWU,
                            rot(x, y)[1] * ce - z * se)
    faces = []
    for x0, x1, y0, y1, z0, z1, top, side, back, front in car_boxes():
        q = [((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1), (0, 0, 1), top),
             ((x0, y0, z0), (x0, y1, z0), (x0, y1, z1), (x0, y0, z1), (-1, 0, 0), side),
             ((x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1), (1, 0, 0), side),
             ((x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1), (0, -1, 0), back),
             ((x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1), (0, 1, 0), front)]
        for *pts, n, col in q:
            nx, ny = rot(n[0], n[1])
            if ny * ce - n[2] * se >= 0:  # faces away from the viewer
                continue
            pp = [proj(*v) for v in pts]
            faces.append((sum(v[2] for v in pp) / 4, [(v[0], v[1]) for v in pp], col))
    faces.sort(key=lambda f: -f[0])  # far first
    sh = [rot(x, y) for x, y in SHADOW_PTS]  # the shadow under it all, on the ground
    faces.insert(0, (0, [((X + SHADOW_OFF[0]) * CAR_PXU, -((Y + SHADOW_OFF[1]) * se) * CAR_ROWU) for X, Y in sh], SHADOW))
    xs = [v[0] for f in faces for v in f[1]]; ys = [v[1] for f in faces for v in f[1]]
    x0, y0 = math.floor(min(xs)), math.floor(min(ys))
    w, h = math.ceil(max(xs)) - x0, math.ceil(max(ys)) - y0
    px = [[TRANSPARENT] * w for _ in range(h)]
    def inside(poly, x, y):
        sgn = 0
        for k in range(len(poly)):
            (ax, ay), (bx, by) = poly[k], poly[(k + 1) % len(poly)]
            c = (bx - ax) * (y - ay) - (by - ay) * (x - ax)
            if c:
                if sgn and (c > 0) != (sgn > 0):
                    return False
                sgn = c
        return True
    for _, poly, col in faces:
        for r in range(h):
            for c in range(w):
                if inside(poly, x0 + c + 0.5, y0 + r + 0.5):
                    px[r][c] = col
    while px and all(v == TRANSPARENT for v in px[0]):  # trim empty rows
        px.pop(0); y0 += 1
    while px and all(v == TRANSPARENT for v in px[-1]):
        px.pop()
    for row in px:  # a 1 pixel speck inside the car takes the colour before it: fewer runs
        for x in range(1, w - 1):
            if TRANSPARENT not in (row[x - 1], row[x], row[x + 1]) and row[x - 1] != row[x] != row[x + 1]:
                row[x] = row[x - 1]
    return px, -x0, -y0

CAR_FRAMES = [render_car(2 * math.pi * k / NROT) for k in range(NROT)]

SPRITES = [('tree', TREE), ('sign_r', SIGN), ('sign_l', SIGN_L), ('bush', BUSH)] + \
          [('car%02d' % k, f[0]) for k, f in enumerate(CAR_FRAMES)]

# -------------------------------------------------------------------- track
# A closed circuit: (segments, turn, pitch, left object, right object). turn
# is per segment in 1/128 radians(the game turns tu*2/256 of a unit sideways
# per unit forward), + is right; pitch as in RoadDemo.c. The turns add up to
# one full circle and the straights' lengths were solved so the loop closes
# (tools/ has no solver: change the corners and the minimap shows the gap).
# Signs stand on the outside of a corner. Sized for RCF1's car, which at
# full speed turns no tighter than a 6.7 unit radius(0.41 units and 2.5/256
# of a turn a frame): its own tracks are seen from above, a whole corner at
# once, but here only 28 segments show ahead. So the corners are 8 units in
# radius or more(tu 16 or less) and can be taken flat out, but one: the
# hairpin(tu 20, 6.4 units) wants a lift or a slide. Each is eased in and out
# at half its turn, and the straights between them are 12 segments or more.
# TUNNEL on both sides makes a corner part of a tunnel(RoadDemo.c draws its
# walls, ceiling and portals; the cars' physics do not change).
TRACK = [
    (12,    0,    0, 'TREE', 'TREE'),   # the start
    ( 3,    8,    0, 'SIGN', 'TREE'),   # fast right
    (14,   16,    0, 'SIGN', 'TREE'),
    ( 3,    8,   20, 'SIGN', 'TREE'),
    (20,    0,   40, 'TREE', 'TREE'),   # up a hill
    ( 3,   -6,   24, 'TREE', 'SIGN'),   # a left kink over the top
    ( 7,  -12,   24, 'TREE', 'SIGN'),
    ( 3,   -6,   -8, 'TREE', 'SIGN'),
    (13,    0,  -40, 'BUSH', 'BUSH'),   # and down
    ( 3,    7,    0, 'SIGN', 'BUSH'),   # right, into a tunnel
    ( 7,   14,    0, 'SIGN', 'BUSH'),
    ( 7,   14,    6, 'TUNNEL', 'TUNNEL'),
    ( 3,    7,   12, 'TUNNEL', 'TUNNEL'),
    (12,    0,   24, 'TUNNEL', 'TUNNEL'),   # out onto the back straight, rolling
    (22,    0,   21, 'BUSH', 'BUSH'),
    ( 4,   10,   16, 'SIGN', 'TREE'),   # the hairpin, uphill: lift or slide
    (12,   20,   16, 'SIGN', 'TREE'),
    ( 4,   10,    8, 'SIGN', 'TREE'),
    (19,    0,   32, 'TREE', 'TREE'),
    ( 3,   -7,  -40, 'TREE', 'SIGN'),   # left, falling away
    ( 8,  -14,  -40, 'TREE', 'SIGN'),
    ( 3,   -7,  -20, 'TREE', 'SIGN'),
    (20,    0,    0, 'TREE', 'TREE'),
    ( 3,    6,    0, 'SIGN', 'BUSH'),   # a long sweeper home
    (18,   12,    0, 'SIGN', 'BUSH'),
    ( 3,    6,    0, 'SIGN', 'BUSH'),
    (14,    0,    0, 'TREE', 'TREE'),   # to the line
]

# Wider stretches: (first segment, last segment, half width in units). The
# road is ROAD_W(3) half width elsewhere; it widens over WIDE_TAPER segments
# from the first and narrows over as many up to the last, so the edge never
# jumps. The tunnel keeps the normal width(its walls are drawn from it)
ROAD_W = 3.0
WIDE_TAPER = 8
WIDE = [
    (228,  10, 4.0),   # the start and finish straight, the grid
    (113, 155, 4.5),   # the back straight after the tunnel and the hairpin
]

def road_half():
    """per segment: the road's half width in units"""
    n = sum(c[0] for c in TRACK)
    hw = [ROAD_W] * n
    for a, b, w in WIDE:
        span = (b - a) % n
        for k in range(span + 1):
            t = min(1.0, k / WIDE_TAPER, (span - k) / WIDE_TAPER)
            hw[(a + k) % n] = max(hw[(a + k) % n], ROAD_W + (w - ROAD_W) * t)
    seg = 0
    for ct, _, _, bgl, _ in TRACK:
        for _ in range(ct):
            assert bgl != 'TUNNEL' or hw[seg] == ROAD_W, 'the tunnel is %d wide at %d' % (hw[seg], seg)
            seg += 1
    return hw

def track_points():
    """the start of every segment, seen from above(y down the screen)"""
    h = x = y = 0.0
    pts = []
    for ct, tu, _, _, _ in TRACK:
        for _ in range(ct):
            pts.append((x, y))
            a = h + tu / 256
            x += math.sin(a); y -= math.cos(a); h += tu / 128
    return pts, math.hypot(x, y)

# the minimap, in the sky at the top right, under the text strip: MM_H rows, each about 1.6 pixels
# tall on screen(a row is 2 scanlines)
MM_H, MM_Y, MM_ROW = 18, 8, 1.6

def racing_line():
    """A minimum-curvature line(each point pulled toward the middle of its
    neighbours, kept on the road) and the speed it can be taken at:
    (offset right of the centre in 1/8 units, speed cap) per segment, and the
    road's heading at every segment in 1/256 turns"""
    pts, _ = track_points()
    n = len(pts)
    lim = [w - 0.7 for w in road_half()]  # the car's centre stays 0.7 inside the edge
    head, h = [], 0.0
    for ct, tu, _, _, _ in TRACK:
        for _ in range(ct):
            head.append(h); h += tu / 128
    nrm = [(math.cos(a), math.sin(a)) for a in head]  # to the right
    off = [0.0] * n
    at = lambda i: (pts[i % n][0] + off[i % n] * nrm[i % n][0], pts[i % n][1] + off[i % n] * nrm[i % n][1])
    for _ in range(3000):
        for i in range(n):
            (ax, ay), (bx, by) = at(i - 1), at(i + 1)
            mx, my = (ax + bx) / 2 - pts[i][0], (ay + by) / 2 - pts[i][1]
            off[i] = max(-lim[i], min(lim[i], mx * nrm[i][0] + my * nrm[i][1]))
    def radius(i):
        (ax, ay), (bx, by), (cx, cy) = at(i - 2), at(i), at(i + 2)
        cross = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax)
        if abs(cross) < 1e-6:
            return 1e9
        a2, b2, c2 = (bx - cx) ** 2 + (by - cy) ** 2, (ax - cx) ** 2 + (ay - cy) ** 2, (ax - bx) ** 2 + (ay - by) ** 2
        return math.sqrt(a2 * b2 * c2) / (2 * abs(cross))
    # RCF1's car turns about 2.5/256 of a turn a frame whatever its speed, so
    # the speed a radius allows grows with it: about 10 speed units per unit
    vmax = [min(90, round(radius(i) * 10)) for i in range(n)]
    for _ in range(2):  # time to slow down: about 5 speed units a segment
        for i in range(n - 1, -1, -1):
            vmax[i] = min(vmax[i], vmax[(i + 1) % n] + 5)
    return ([(round(off[i] * 8), vmax[i]) for i in range(n)],
            [round(head[i] * 256 / (2 * math.pi)) & 255 for i in range(n)])

def minimap():
    pts, gap = track_points()
    assert gap < 0.5, 'the track does not close(%.2f units)' % gap
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    sc = (MM_H - 1) * MM_ROW / (max(ys) - min(ys))
    mw = int((max(xs) - min(xs)) * sc) + 2
    to = lambda x, y: ((x - min(xs)) * sc, (y - min(ys)) * sc / MM_ROW)
    dots = [tuple(round(v) for v in to(*p)) for p in pts]
    lit = [set() for _ in range(MM_H)]
    for i in range(len(pts)):
        (x0, y0), (x1, y1) = to(*pts[i]), to(*pts[(i + 1) % len(pts)])
        for k in range(16):
            t = k / 16
            x, y = round(x0 + (x1 - x0) * t), round(y0 + (y1 - y0) * t)
            lit[y] |= {x, x + 1}  # 2 pixels wide: rows are tall
    spans = []
    for row in lit:
        sp = []
        for x in sorted(row):
            if sp and sp[-1][1] == x:
                sp[-1][1] = x + 1
            else:
                sp.append([x, x + 1])
        spans.append(sp)
    return mw + 1, dots, spans

# ---------------------------------------------------------------- background
BG_W, BG_ROWS = 256, 28  # rows 0..27 are above the road's horizon

def background():
    sky = [rgb(*c) for c in [(40, 80, 230), (60, 110, 240), (90, 140, 250), (120, 170, 250), (160, 200, 255)]]
    far = rgb(80, 100, 160)
    far_top = rgb(140, 150, 200)
    near = rgb(30, 120, 50)
    near_top = rgb(60, 160, 60)
    rows = []
    for y in range(BG_ROWS):
        row = []
        band = sky[min(len(sky) - 1, y * len(sky) // 22)]
        for x in range(BG_W):
            t = x / BG_W * 2 * math.pi
            hf = max(5.5, 9 + 4 * math.sin(t * 3 + 1) + 1.5 * math.sin(t * 7))  # far mountains(down to the near hills' rows: those are drawn from near_hills)
            hn = 3.5 + 2 * math.sin(t * 4 + 2)                              # near hills
            up = BG_ROWS - y  # rows above the horizon
            if up <= hf:  # the near hills are their own layer(near_hills)
                c = far
            else:
                c = band
            row.append(c)
        rows.append(row)
    return rows

NEAR_P = 64  # the near hills repeat every 64 pixels(4 to the 256)

def near_hills():
    """the near hills, scrolled faster than the rest(parallax): for each of
    the bottom rows, where in each 64 pixels they start and how long they
    are(64: all of it). Rows from the bottom up"""
    out = []
    for up in range(1, BG_ROWS):
        xs = [x for x in range(NEAR_P) if up <= 3.5 + 2 * math.sin(x / BG_W * 2 * math.pi * 4 + 2)]
        if not xs:
            break
        if len(xs) == NEAR_P:
            out.append((0, NEAR_P))
            continue
        # one stretch, maybe wrapping round the 64
        a = next(x for x in xs if (x - 1) % NEAR_P not in xs)
        out.append((a, len(xs)))
    return out

# --------------------------------------------------------------- write data
# ------------------------------------------------------- the text strip
# The strip above the picture(videoMode.S): 40 characters of 6 by 7 pixels.
# A glyph is 5 by 7 in its cell, with its own colours: upper case and
# digits in white, lower case the same letters in grey(labels), and the RPM
# bar's segments: '_' off, '=' green, '+' yellow, '*' red
STRIP_W, STRIP_H = 6, 7
STRIP_FG, STRIP_LABEL = rgb(255, 255, 255), rgb(150, 150, 150)
BAR_OFF, BAR_G, BAR_Y, BAR_R = rgb(60, 60, 60), rgb(40, 220, 40), rgb(255, 220, 0), rgb(255, 40, 30)
GLYPHS = {
    ' ': ['     '] * 7,
    '0': [' ### ', '#   #', '#  ##', '# # #', '##  #', '#   #', ' ### '],
    '1': ['  #  ', ' ##  ', '  #  ', '  #  ', '  #  ', '  #  ', ' ### '],
    '2': [' ### ', '#   #', '    #', '   # ', '  #  ', ' #   ', '#####'],
    '3': ['#####', '   # ', '  #  ', '   # ', '    #', '#   #', ' ### '],
    '4': ['   # ', '  ## ', ' # # ', '#  # ', '#####', '   # ', '   # '],
    '5': ['#####', '#    ', '#### ', '    #', '    #', '#   #', ' ### '],
    '6': ['  ## ', ' #   ', '#    ', '#### ', '#   #', '#   #', ' ### '],
    '7': ['#####', '    #', '   # ', '  #  ', ' #   ', ' #   ', ' #   '],
    '8': [' ### ', '#   #', '#   #', ' ### ', '#   #', '#   #', ' ### '],
    '9': [' ### ', '#   #', '#   #', ' ####', '    #', '   # ', ' ##  '],
    '/': ['    #', '    #', '   # ', '  #  ', ' #   ', '#    ', '#    '],
    '-': ['     ', '     ', '     ', ' ### ', '     ', '     ', '     '],
    ':': ['     ', '  #  ', '  #  ', '     ', '  #  ', '  #  ', '     '],
    '.': ['     ', '     ', '     ', '     ', '     ', ' ##  ', ' ##  '],
    'P': ['#### ', '#   #', '#   #', '#### ', '#    ', '#    ', '#    '],
    'L': ['#    ', '#    ', '#    ', '#    ', '#    ', '#    ', '#####'],
    'G': [' ### ', '#   #', '#    ', '# ###', '#   #', '#   #', ' ####'],
    'N': ['#   #', '##  #', '# # #', '#  ##', '#   #', '#   #', '#   #'],
    'K': ['#   #', '#  # ', '# #  ', '##   ', '# #  ', '#  # ', '#   #'],
    'M': ['#   #', '## ##', '# # #', '# # #', '#   #', '#   #', '#   #'],
    'H': ['#   #', '#   #', '#   #', '#####', '#   #', '#   #', '#   #'],
    'R': ['#### ', '#   #', '#   #', '#### ', '# #  ', '#  # ', '#   #'],
    'A': [' ### ', '#   #', '#   #', '#####', '#   #', '#   #', '#   #'],
    'E': ['#####', '#    ', '#    ', '#### ', '#    ', '#    ', '#####'],
    'F': ['#####', '#    ', '#    ', '#### ', '#    ', '#    ', '#    '],
    'C': [' ### ', '#   #', '#    ', '#    ', '#    ', '#   #', ' ### '],
    'T': ['#####', '  #  ', '  #  ', '  #  ', '  #  ', '  #  ', '  #  '],
    'S': [' ####', '#    ', '#    ', ' ### ', '    #', '    #', '#### '],
    'I': [' ### ', '  #  ', '  #  ', '  #  ', '  #  ', '  #  ', ' ### '],
    'U': ['#   #', '#   #', '#   #', '#   #', '#   #', '#   #', ' ### '],
}
for c in 'KMHRPG':  # the grey labels
    GLYPHS[c.lower()] = GLYPHS[c]
BAR = ['     ', '#####', '#####', '#####', '#####', '#####', '     ']
STRIP_CHARS = sorted(GLYPHS) + ['_', '=', '+', '*']

def strip_font():
    """per glyph, STRIP_H rows of STRIP_W colours; and the ASCII(32..127) to
    glyph table"""
    data = []
    for ch in STRIP_CHARS:
        if ch in '_=+*':
            col = {'_': BAR_OFF, '=': BAR_G, '+': BAR_Y, '*': BAR_R}[ch]; rows = BAR
        else:
            col = STRIP_LABEL if ch.islower() else STRIP_FG; rows = GLYPHS[ch]
        assert len(rows) == STRIP_H and all(len(r) == 5 for r in rows), ch
        for r in rows:
            data += [col if v == '#' else 0 for v in r] + [0]
    asc = [STRIP_CHARS.index(chr(c)) if chr(c) in STRIP_CHARS else 0 for c in range(32, 128)]
    assert STRIP_CHARS[0] == ' '
    return data, asc

def c_bytes(vals, per=24):
    s = []
    for i in range(0, len(vals), per):
        s.append('\t' + ','.join('0x%02X' % v for v in vals[i:i + per]) + ',')
    return '\n'.join(s)

def main():
    os.makedirs(OUT, exist_ok=True)
    out = ['/* Made by tools/make_data.py: do not edit */',
           '#define TRANSPARENT 0x%02X' % TRANSPARENT,
           '#define BG_W %d' % BG_W, '#define BG_ROWS %d' % BG_ROWS, '']

    # sprites: w, h, then for each row: run count, (colour, length)...
    names = []
    for name, px in SPRITES:
        w, h = len(px[0]), len(px)
        data, offs = [w, h], []
        for row in px:
            offs.append(len(data))
            r = runs(row)
            data.append(len(r))
            for c, n in r:
                data += [c, n]
        out.append('const u8 spr_%s[] PROGMEM = {\n%s\n};' % (name, c_bytes(data)))
        out.append('const u16 spr_%s_rows[] PROGMEM = {%s};' % (name, ','.join(map(str, offs))))
        names.append(name)
    out.append('typedef struct{ const u8 *data; const u16 *rows; } SpriteArt;')
    out.append('#define NROT %d' % NROT)
    out.append('#define BODY 0x%02X' % BODY)
    out.append('#define BODY_DK 0x%02X' % BODY_DK)
    out.append('#define CAR_PXU %d' % CAR_PXU)
    out.append('#define CAR_ROWU %d' % CAR_ROWU)
    out.append('/* where the ground under the centre of the car is in each frame(pixel, row) */')
    sf, sa = strip_font()
    out.append('/* the text strip(videoMode.S): per glyph %d rows of %d colours */' % (STRIP_H, STRIP_W))
    out.append('const u8 strip_font[] PROGMEM = {\n%s\n};' % c_bytes(sf))
    out.append('const u8 strip_ascii[96] PROGMEM = {%s};  /* glyph of each character 32..127 */' % ','.join(map(str, sa)))
    out.append('const u8 car_anchor[NROT][2] PROGMEM = {%s};' % ','.join('{%d,%d}' % (f[1], f[2]) for f in CAR_FRAMES))
    for name, px in SPRITES[:4]:
        assert not any(c in (BODY, BODY_DK) for row in px for c in row), name
    out.append('const SpriteArt sprite_art[] PROGMEM = {%s};' %
               ','.join('{spr_%s,spr_%s_rows}' % (n, n) for n in names))
    for i, n in enumerate(names):
        out.append('#define SPR_%s %d' % (n.upper(), i))
    out.append('')

    # background rows: run count, (colour, length)... lengths add to 256(a length
    # of 256 is stored as 0)
    bg, offs = [], []
    for row in background():
        offs.append(len(bg))
        r = runs(row)
        bg.append(len(r))
        for c, n in r:
            bg += [c, n & 255]
    out.append('const u8 bg_runs[] PROGMEM = {\n%s\n};' % c_bytes(bg))
    out.append('const u16 bg_rows[] PROGMEM = {%s};' % ','.join(map(str, offs)))
    nh = near_hills()
    out.append('#define NEAR_C 0x%02X' % rgb(30, 120, 50))
    out.append('#define FAR_C 0x%02X  /* the mountains, all across the near hills\' rows */' % rgb(80, 100, 160))
    out.append('#define NEAR_P %d' % NEAR_P)
    out.append('#define NEAR_ROWS %d  /* the bottom rows of the hills */' % len(nh))
    out.append('const u8 near_hills[NEAR_ROWS][2] PROGMEM = {%s};  /* bottom up: start, length in each NEAR_P */' %
               ','.join('{%d,%d}' % h for h in nh))
    out.append('')

    # 1/z: 2^20/i for z = i/64, i.e. 16384/z(z from 1 to 48). Only i from 64
    # to 1023(near) is kept: inv() halves the others into it
    inv = [round((1 << 20) / i) for i in range(64, 1024)]
    out.append('#define INV_MAX %d' % (48 * 64))
    out.append('const u16 inv_z[] PROGMEM = {')
    for i in range(0, len(inv), 16):
        out.append('\t' + ','.join(str(v) for v in inv[i:i + 16]) + ',')
    out.append('};')
    # 1/dy for a strip of road dy/16 rows tall: rcp[dy] = 65535/dy(from 512 on
    # fill_rows halves it)
    out.append('#define RCP_MAX 1024')
    out.append('const u16 rcp_dy[] PROGMEM = {')
    rcp = [65535] + [min(65535, round(65536 / i)) for i in range(1, 512)]
    for i in range(0, len(rcp), 16):
        out.append('\t' + ','.join(str(v) for v in rcp[i:i + 16]) + ',')
    out.append('};')
    # engine sound: one cycle is two cylinder firings, each a damped buzz
    # (2 cycles of a sine with a little 3rd harmonic), the second a bit weaker.
    # The mixer reads it 256 bytes aligned and wraps inside it.
    wave = []
    for i in range(256):
        k = i % 128
        t = k / 128
        amp = 1.0 if i < 128 else 0.8
        env = math.exp(-3.2 * t)
        v = math.sin(2 * math.pi * 2 * t) + 0.35 * math.sin(2 * math.pi * 6 * t)
        wave.append(amp * env * v)
    m = max(abs(v) for v in wave)
    wave = [max(-127, min(127, round(v / m * 120))) for v in wave]
    out.append('const s8 engine_wave[256] __attribute__((aligned(256))) PROGMEM = {')
    for i in range(0, 256, 16):
        out.append('\t' + ','.join(str(v) for v in wave[i:i + 16]) + ',')
    out.append('};')
    # the track and its minimap(track.inc, included after RoadDemo.c's
    # Corner type)
    mw, dots, spans = minimap()
    t = ['/* Made by tools/make_data.py: do not edit */', 'const Corner road[] PROGMEM = {']
    t += ['\t{%2d, %4d, %4d, BG_%s, BG_%s},' % c for c in TRACK]
    t.append('};')
    t.append('#define TRACK_LEN %d' % len(dots))
    # per corner: segments before it and its pitch change per segment(1/4096
    # units, rounded toward zero like C); per segment: its corner
    sumct, dpi, seg_cnr, n = [], [], [], 0
    for k, c in enumerate(TRACK):
        nxt = TRACK[(k + 1) % len(TRACK)]
        sumct.append(n)
        d = nxt[2] * 32 - c[2] * 32
        dpi.append(int(d / c[0]))
        seg_cnr += [k] * c[0]
        n += c[0]
    assert n == len(dots) < 256
    t.append('const u8 sumct[] PROGMEM = {%s};' % ','.join(map(str, sumct)))
    t.append('const s16 dpi[] PROGMEM = {%s};' % ','.join(map(str, dpi)))
    t.append('const u8 seg_cnr[TRACK_LEN] PROGMEM = {%s};' % ','.join(map(str, seg_cnr)))
    t.append('#define MM_W %d' % mw)
    t.append('#define MM_H %d' % MM_H)
    t.append('#define MM_Y %d' % MM_Y)
    t.append('const u8 mm_pts[TRACK_LEN][2] PROGMEM = {%s};' % ','.join('{%d,%d}' % d for d in dots))
    mm, offs = [], []
    for sp in spans:
        offs.append(len(mm))
        mm.append(len(sp))
        for a, b in sp:
            mm += [a, b]
    assert len(mm) < 256
    t.append('const u8 mm_runs[] PROGMEM = {%s};  /* per row: count, then(start, end)... */' % ','.join(map(str, mm)))
    t.append('const u8 mm_rows[MM_H] PROGMEM = {%s};' % ','.join(map(str, offs)))
    line, head = racing_line()
    t.append('/* per segment: the racing line(offset right of the centre, 1/8 units) and its speed cap */')
    t.append('const s8 ai_line[TRACK_LEN][2] PROGMEM = {%s};' % ','.join('{%d,%d}' % v for v in line))
    t.append('/* the half width of the road at each segment, px(8 a unit) */')
    t.append('const u8 road_hw[TRACK_LEN] PROGMEM = {%s};' % ','.join(str(round(w * 8)) for w in road_half()))
    t.append('/* the heading of the road at each segment, 1/256 turns(+ = right) */')
    t.append('const u8 road_head[TRACK_LEN] PROGMEM = {%s};' % ','.join(map(str, head)))
    with open(os.path.join(OUT, 'track.h'), 'w') as f:
        f.write('/* Made by tools/make_data.py: do not edit */\n#define TRACK_LEN %d\n' % len(dots))
    with open(os.path.join(OUT, 'track.inc'), 'w') as f:
        f.write('\n'.join(t) + '\n')
    with open(os.path.join(OUT, 'data.inc'), 'w') as f:
        f.write('\n'.join(out) + '\n')

    try:  # preview of the art(each row 2 pixels tall, as on screen)
        from PIL import Image
        bgr = background()
        sheet = Image.new('RGB', (BG_W * 2, BG_ROWS * 2 + 260), (40, 40, 40))
        for y, row in enumerate(bgr):
            for x, c in enumerate(row):
                sheet.putpixel((x, y * 2), to_rgb(c)); sheet.putpixel((x, y * 2 + 1), to_rgb(c))
        x0, y0, rh = 2, BG_ROWS * 2 + 4, 0
        show = {BODY: rgb(220, 30, 30), BODY_DK: rgb(150, 20, 20)}  # the player's colours
        for name, px in SPRITES:
            if x0 + len(px[0]) > sheet.width:
                x0, y0, rh = 2, y0 + rh + 4, 0
            for y, row in enumerate(px):
                for x, c in enumerate(row):
                    if c != TRANSPARENT:
                        for k in (0, 1):
                            sheet.putpixel((x0 + x, y0 + y * 2 + k), to_rgb(show.get(c, c)))
            x0 += len(px[0]) + 4
            rh = max(rh, len(px) * 2)
        sheet.resize((sheet.width * 3, sheet.height * 3), Image.NEAREST).save(os.path.join(OUT, 'preview.png'))
    except ImportError:
        pass

if __name__ == '__main__':
    main()
