"""Retune the 15 physical DAC colours, keeping the renderer's slot contracts.

Run explicitly after changing ROM colour families; ordinary builds only read
the checked-in result. This prevents accidental palette drift between builds.
"""
import argparse
import json
from pathlib import Path
from joust_color_quantizer import oklab, ramp_cost, quantize_ramp
from mode13_palette import ROLE_NTSC, _NTSC_RGB, rgb332_to_rgb888, BACKGROUND_DAC

ROOT = Path(__file__).resolve().parents[1]
BASELINE = (0x00,0x7B,0x6C,0xFE,0xCA,0xB6,0x4B,0xF2,0x48,0xD9,0xF5,0x60,0xFF,0x9E,0xB4)
# Avoid counting identical frames/families repeatedly. Prioritize recognizable
# players, enemy shading and riders over the area occupied by static scenery.
WEIGHTS = dict(platform=3, lava=1, player0=2, player1=2, bounder=2,
               player_rider=2, enemy_rider=1.5, egg=1.5)
# Preserve every background/lava ink at its independently nearest DAC value.
# Slot 7 supplies the lost near-black shadow; the two actor magentas share 4.
FIXED_DAC = {0:0x00, 2:0x6C, 5:0xB6, 7:0x20, 9:0xD9,
             10:0xF5, 11:0x60, 12:0xFF, 1:0x7B, 3:0xFD}


def optimize():
    candidates = [rgb332_to_rgb888(v) for v in range(256)]
    labs = [oklab(rgb) for rgb in candidates]
    sources = {role: [oklab(_NTSC_RGB[c]) for c in ROLE_NTSC[role]] for role in WEIGHTS}
    def assignments(values):
        fixed = {code:values.index(value) for code,value in BACKGROUND_DAC.items()}
        return {role: quantize_ramp(ROLE_NTSC[role], _NTSC_RGB, [candidates[v] for v in values], fixed)
                for role in WEIGHTS}
    def score(values, ramps):
        from joust_color_quantizer import distance
        # A coordinate update must remain a legal colour assignment. Otherwise
        # an overly dark shared magenta can force the next assignment to pick
        # an unrelated olive/grey just to preserve ordering against blue.
        for role in WEIGHTS:
            source=sources[role];mapped=[labs[values[i]] for i in ramps[role]]
            if any(abs(source[i][0]-source[j][0])>.035 and
                   (source[i][0]-source[j][0])*(mapped[i][0]-mapped[j][0])<=0
                   for i in range(3) for j in range(i)):
                return float('inf')
        cost = sum(weight*ramp_cost(sources[role], [labs[values[i]] for i in ramps[role]],
                       [_NTSC_RGB[c] for c in ROLE_NTSC[role]], [candidates[values[i]] for i in ramps[role]])
                   for role, weight in WEIGHTS.items())
        # These slots are also used by the title outside the semantic ramps.
        cost += sum(.5*distance(oklab(_NTSC_RGB[code]), labs[values[slot]])
                    for slot, code in ((3, 0x1E), (6, 0x84), (11, 0x33)))
        return cost
    values = list(BASELINE)
    for slot,value in FIXED_DAC.items():
        values[slot] = value
    values[4] = 0xAA
    # Begin with the established hue families before relaxing assignments.
    # Otherwise the old, excessively pale magenta can send Player 2's darker
    # magenta to the red slot and trap both colours in a muddy compromise.
    ramps = {role: tuple(min(range(15), key=lambda i: sum((a-b)**2 for a,b in
                  zip(_NTSC_RGB[code], candidates[BASELINE[i]])))
                        for code in ROLE_NTSC[role]) for role in WEIGHTS}
    # Player 2's pale yellow belongs with the pale helmet/title ink. Gold is
    # reserved for scenery; the old nearest-RGB map made the player too dark.
    ramps['player1'] = (12, 3, 4)
    ramps['enemy_rider'] = (4, 5, 6)
    ramps['platform'] = (9, 7, 2)
    for iteration in range(12):
        before = values[:]
        for slot in range(1, 15):
            if slot in FIXED_DAC:
                continue
            best = score(values, ramps)
            winner = values[slot]
            original = winner
            for value in range(1, 255):
                if value in values and value != original:
                    continue
                values[slot] = value
                cost = score(values, ramps)
                if cost < best - 1e-12:
                    best, winner = cost, value
            values[slot] = winner
        new_ramps = assignments(values)
        if values == before and ramps == new_ramps:
            break
        ramps = new_ramps
    return values, assignments(values), score(values, assignments(values))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--write', action='store_true')
    args = parser.parse_args()
    values, ramps, cost = optimize()
    result = dict(format='joust-contrast-palette-v1', rgb332=values,
                  method='Exact nearest-RGB DAC background/lava inks; contrast-aware shared actor inks',
                  weighted_error=cost, representative_ramps=ramps)
    print(json.dumps(result, indent=2))
    if args.write:
        (ROOT/'assets/joust_mode13_palette.json').write_text(json.dumps(result, indent=2)+'\n')


if __name__ == '__main__':
    main()
