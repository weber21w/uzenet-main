"""The reaction of an opponent blown away by a Rage Explosion.

The Explosion's clip already holds the arcade's push box: an attack box
without damage that is live for two fields (57 to 59 fields after the
command, by fighter) and reaches 90 to 150 arcade pixels. An opponent it
touches takes action 0x269: a red flash, a shake, then a backward slide that
slows to a stop, about 87 pixels in 40 fields, before standing again.

The captures in build/arcade-captures/explosion-push-close have each fighter
explode at 35 pixels from an idle opponent of the same fighter. The second
fighter's fields of action 0x269 become a clip, with the slide in its frame
offsets; the port starts it when the push box touches.
"""
import shutil

import numpy as np

from samsho4_combat import action, trace, word

BLOWN = 0x269
EXPLOSION = 0x2df
# Palette banks of effect-tinted copies of the second fighter's first costume
# bank; the next bank of each tints the Explosion's sparks around it.
TINTS = (0xa6, 0xaa)


def push_capture(captures, name):
    """Return (directory, start, first, fields, origin): the Explosion's first field, the push's,
    the opponent's 0x269 actor records, and its place before the push."""
    directory = captures/'explosion-push-close'/name
    rows = trace(directory, 1)[1]
    start = next(t for t, _, a, _ in rows if action(a) == EXPLOSION)
    first = next((t for t, _, a, b in rows if t > start and action(b) == BLOWN), None)
    if first is None:
        raise ValueError(f'{name}: the Explosion did not push the opponent')
    run = []
    for t, _, a, b in rows:
        if t == first-1:origin = word(b, 0x2e, True)
        if t < first:continue
        if action(b) != BLOWN:break
        run.append(b)
    return directory, start, first, run, origin


def add_blown(exp, captures, out, name):
    """Append the blown-away clip of the fighter in progress; record it in exp.blown_clips."""
    if not hasattr(exp, 'blown_clips'):
        exp.blown_clips = [];exp.blown_report = {}
    directory, start, first, fields, origin = push_capture(captures, name)
    capture = directory
    # Some fighters' frames are drawn in an effect copy of their palette
    # (bank 0xa6 or 0xaa, tinted after the exploding fighter);
    # those strips are drawn from the costume banks instead, as the port
    # pushes a fighter with any opponent's Explosion. Then the red flash of
    # the first fields keeps the costume too, as in draw_pose.
    frames = out/'explosion-push-frames'/name
    frames.mkdir(parents=True, exist_ok=True)
    for source in sorted(directory.glob('2-*.bin')):
        raw = np.fromfile(source, dtype='<u2')
        sprites = raw[4096:].reshape(382, 67)
        tiles = sprites[:, 4::2]
        banks = tiles >> 8
        remap = np.isin(banks, TINTS)
        tiles[remap] = 0xa000 | (tiles[remap] & 255)
        raw.tofile(frames/source.name)
        shutil.copyfile(source.with_suffix('.actor'), frames/source.with_suffix('.actor').name)
    directory = frames
    saved = exp.directory, getattr(exp, 'stable_body_palette', False)
    # The second fighter's drawings are read from this capture, in the
    # fighter's own costume.
    exp.directory = directory;exp.stable_body_palette = True
    try:
        # The slide's first step is taken on the push's own field.
        clip = exp.add(fields, side=2, motion=True, origin=origin)
    finally:
        exp.directory, exp.stable_body_palette = saved
    exp.blown_clips.append(clip)
    exp.blown_report[name] = dict(capture=str(capture.relative_to(captures)), push=first-start,
                                  fields=len(fields), clip=clip)
