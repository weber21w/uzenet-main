"""The loser's collapse after a final-round finish-ready stall.

A final blow that leaves the loser in the arcade's finish-ready stance (action
0x2e1, "Conclusion") holds the loser on its feet so that the winner can enter
the Slash No Contest. Without that input the arcade lets the loser stand for
about 170 fields more and then collapse: in every capture the collapse
begins 237 or 238 fields after the knockout (219 after a kick) and the loser
lies still about 30 to 60 fields later.

The retained export stops these stalls while the loser still stands, so the
port froze the loser upright. This adds, for every fighter with a stall
capture, a clip from field 208 after the knockout, when the port's round
delay runs out, through the collapse to the still body. The port keeps the
loser where it was struck and its stall clips do not carry the arcade's
stagger back, so the collapse is drawn relative to the loser's place at that
field. The clip holds the still body until the arcade winner takes the
victory pose (action 0x90, 357 to 432 fields after the knockout): the port's
winner poses when the loser's clip ends.
"""
from itertools import groupby

import struct

from samsho4_combat import FRAME_BYTES, action, long, trace, word

STALL = 0x2e1
VICTORY = 0x90
# Field after the knockout at which the port starts the collapse clip.
START = 208


def stall_capture(captures, name):
    """Return (directory, death, collapse, lying) of the first stall capture of a fighter."""
    for button in ('C', 'air', 'far', 'D'):
        directory = captures/'finishes'/button/name
        if not (directory/'combat.bin').exists():
            continue
        rows = trace(directory, 1)[1]
        death = next((n[0] for o, n in zip(rows, rows[1:]) if n[0] > 700 and o[1] > 0 and n[1] == 0), None)
        fields = [(t, long(b, 0x4e)) for t, _, a, b in rows if action(b) == STALL]
        if death is None or not fields:
            continue
        runs = [list(g) for _, g in groupby(fields, key=lambda r: r[1])]
        # Wobble, the long stand, then the collapse.
        stand = max(range(len(runs)-1), key=lambda n: len(runs[n]))
        return directory, death, runs[stand+1][0][0], runs[-1][0][0]
    return None


def add_collapse(exp, captures, out, name):
    """Append the collapse clip to the fighter in progress; record it in exp.collapse_clips."""
    from samsho4_visuals import finishing_clip
    clips = getattr(exp, 'collapse_clips', None)
    if clips is None:
        clips = exp.collapse_clips = []
        exp.collapse_report = {}
    found = stall_capture(captures, name)
    if found is None:
        clips.append(65535)
        exp.collapse_report[name] = None
        return
    directory, death, collapse, lying = found
    if collapse-death <= START:
        raise ValueError(f'{name}: the arcade collapse begins before the port\'s round delay ends')
    victory = next(t for t, _, a, b in trace(directory, 1)[1] if t > death and action(a) == VICTORY)
    clip, _ = finishing_clip(exp, directory, out, f'{name}-collapse', start=death+START, end=victory)
    # Remove the stagger back between the knockout and the clip's first field.
    places = {t: word(b, 0x2e, True) for t, _, a, b in trace(directory, 1)[1] if t in (death, death+START)}
    shift = round((places[death+START]-places[death])/2)
    first, count = exp.clips[exp.clip_base+clip]
    for n in range(first, first+count):
        pose = struct.unpack_from('<H', exp.frames, n*FRAME_BYTES+1)[0]
        size, x, y, variants = exp.art[pose]
        art = (size, max(-40, min(40, x+shift)), y, variants)
        key = (size, art[1], y, *(v.tobytes() for v in variants))
        if key not in exp.art_ids:
            exp.art_ids[key] = len(exp.art);exp.art.append(art)
        struct.pack_into('<H', exp.frames, n*FRAME_BYTES+1, exp.art_ids[key])
    clips.append(clip)
    exp.collapse_report[name] = dict(capture=str(directory.relative_to(captures)), death=death,
                                     collapse=collapse-death, lying=lying-death, victory=victory-death,
                                     clip=clip, stagger=shift)
