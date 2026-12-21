"""Offline, contrast-aware quantization of the ROM's NTSC colours.

Distances use Oklab rather than gamma-encoded RGB. A palette ramp is assigned
jointly: different source inks cannot collapse, and perceptible light/dark
relationships cannot reverse. The contrast term discourages washing out small
sprite details. All of this runs on the build host, never on the AVR.
"""
from itertools import product
from math import sqrt


def oklab(rgb):
    def linear(v):
        v = v / 255
        return v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4
    r, g, b = map(linear, rgb)
    l = (.4122214708*r + .5363325363*g + .0514459929*b) ** (1/3)
    m = (.2119034982*r + .6806995451*g + .1073969566*b) ** (1/3)
    s = (.0883024619*r + .2817188376*g + .6299787005*b) ** (1/3)
    return (.2104542553*l + .793617785*m - .0040720468*s,
            1.9779984951*l - 2.428592205*m + .4505937099*s,
            .0259040371*l + .7827717662*m - .808675766*s)


def distance(a, b):
    return sum((x-y)**2 for x, y in zip(a, b))


def ramp_cost(source, mapped, source_rgb=None, mapped_rgb=None):
    # Hue/chroma errors are especially visible on tiny, recognisable birds.
    # Weight them above lightness error so a darker magenta cannot become red
    # merely because that red has a slightly closer perceived brightness.
    cost = sum((a[0]-b[0])**2 + 2*sum((x-y)**2 for x,y in zip(a[1:], b[1:]))
               for a, b in zip(source, mapped))
    if source_rgb is not None:
        cost += .25*sum(distance(a, b)/255**2 for a,b in zip(source_rgb, mapped_rgb))
    for i in range(len(source)):
        for j in range(i):
            separation = sqrt(distance(source[i], source[j]))
            if separation < .035:
                continue
            actual = sqrt(distance(mapped[i], mapped[j]))
            # A soft floor avoids sacrificing hue accuracy to exaggerate
            # shading. Hard constraints below still prevent collapsed inks.
            cost += 1.5 * max(0, .75*separation - actual)**2
            light = source[i][0] - source[j][0]
            actual_light = mapped[i][0] - mapped[j][0]
            if abs(light) > .035:
                cost += 2 * max(0, .6*abs(light) - actual_light*(1 if light > 0 else -1))**2
    return cost


def quantize_ramp(codes, ntsc, palette, fixed=None):
    source = [oklab(ntsc[c]) for c in codes]
    dac = [oklab(rgb) for rgb in palette]
    choices = []
    for code, color in zip(codes, source):
        if fixed is not None and code in fixed:
            choices.append((fixed[code],))
        elif code == 0:
            choices.append((0,))
        elif ntsc[code] == [255, 255, 255]:
            choices.append((12,))
        else:
            # Only fifteen physical colours: enumerate every legal assignment
            # instead of discarding a useful contrasting ink with a top-N cut.
            choices.append(range(len(dac)))
    valid = []
    for ramp in product(*choices):
        if any(codes[i] == codes[j] and ramp[i] != ramp[j]
               or distance(source[i], source[j]) > .035**2 and ramp[i] == ramp[j]
               for i in range(len(codes)) for j in range(i)):
            continue
        if any(abs(source[i][0]-source[j][0]) > .035
               and (source[i][0]-source[j][0])*(dac[ramp[i]][0]-dac[ramp[j]][0]) <= 0
               for i in range(len(codes)) for j in range(i)):
            continue
        valid.append(ramp)
    if not valid:
        raise ValueError('Palette cannot preserve ROM ramp contrast: %r' % (codes,))
    return min(valid, key=lambda ramp: (ramp_cost(source, [dac[i] for i in ramp],
                         [ntsc[c] for c in codes], [palette[i] for i in ramp]), ramp))
