#!/usr/bin/env python3
"""Decode private original Quest captures into portable movement/sign assets.

Requires the user's ROM, TGB Dual core, an idle first-room start.state,
and the read-b.state / upper-sign.state message-board captures.
All movement is driven by controllers, without editing player coordinates.
Only decoded pixels and capture observations are exported; no ROM/state data.
"""
import argparse
import ctypes as C
import json
from pathlib import Path
from tgb_reference import LinkedReference
from capture_quest_reference import player_frame


def capture(start, output, research):
    frames = []
    observations = {}
    with LinkedReference() as game:
        def tap(key, count=8):
            game.run(count, key)
            game.run(80)

        game.restore(start)
        game.run(80)
        tap(64, 32)  # Clear corridor at (3,5).
        surface = game.state()
        tap(256, 5)
        under = game.state()
        for layer, seed in [('surface', surface), ('under', under)]:
            for direction, key in [('up',16), ('down',32), ('left',64), ('right',128)]:
                game.restore(seed)
                game.run(60)
                if direction == 'down':
                    tap(16)  # Reverse a verified clear step, avoiding the stump below.
                poses, trace = [], []
                for tick in range(60):
                    game.run(1, key if tick < (8 if direction == 'down' else 16) else 0)
                    frame = player_frame(game.state())
                    if not frame:
                        continue
                    pixels, _, x, y = frame
                    if pixels not in poses:
                        poses.append(pixels)
                    trace.append([tick, x, y, poses.index(pixels)])
                game.run(80)
                idle = player_frame(game.state())[0]
                axis = 1 if direction in ('left','right') else 2
                sign=-1 if direction in ('up','left') else 1
                origin=trace[0][axis]
                # Discard turns before movement and blocked attempts after arrival.
                moving = [r for a,r in zip(trace,trace[1:]) if r[axis] != a[axis]
                          and 0 < (r[axis]-origin)*sign <= 16
                          and 5 <= r[0] <= (17 if layer == 'surface' or direction == 'down' else 22)]
                assert max(r[axis] for r in trace)-min(r[axis] for r in trace) >= 14
                indices = list(dict.fromkeys(r[3] for r in moving))
                assert len(indices) >= 2, (layer, direction, indices)
                cycle = [poses[i] for i in indices]
                cycle = (cycle * 4)[:4]
                offsets = [1 if layer == 'surface' and direction in ('left','right') and p != idle else 0 for p in cycle]
                frames.append(dict(name=layer+'_'+direction, pixels=[idle]+cycle, y_offsets=[0]+offsets))
                observations[layer+'_'+direction] = dict(trace=trace, moving_poses=indices)

        scenes = []
        for name, state, cell in [
            ('quest_welcome', 'read-b.state', [4,4]),
            ('quest_kangaroon', 'upper-sign.state', [3,2])]:
            # Saved while the original message board is open. The upper sign
            # was reached using a position edit; movement samples above were not.
            game.restore(research/state)
            game.run(160)
            game.image(research/(name+'.png'))
            data,w,h,pitch = game.frame
            raw = C.cast(C.c_char_p(data), C.POINTER(C.c_uint16))
            pixels = []
            for y in range(144):
                for x in range(160):
                    p = raw[y*pitch//2+x]
                    pixels.append(((p>>13)&7)|((p>>5)&0x38)|((p<<3)&0xc0))
            # Both first-room signs are single pages with a white message board.
            assert pixels.count(255)>8000, name
            tiles, tilemap = [], []
            for y in range(18):
                for x in range(20):
                    tile = [pixels[(y*8+dy)*160+x*8+dx] for dy in range(8) for dx in range(8)]
                    if tile not in tiles:
                        tiles.append(tile)
                    tilemap.append(tiles.index(tile))
            assert len(tiles)<220
            scenes.append(dict(name=name, room=0, cell=cell, tiles=tiles, map=tilemap))
            tap(1,8)
            game.run(160)
            data,w,h,pitch = game.frame
            raw=C.cast(C.c_char_p(data),C.POINTER(C.c_uint16))
            assert sum(raw[y*pitch//2+x]==65535 for y in range(144) for x in range(160))<8000, 'unexpected additional sign page'
    output.write_text(json.dumps(dict(source='Original DX Quest movement via controller input; sign pages from saved message boards (upper sign reached with edited positioning); private ROM/core not included',
                                     frames=frames, signs=scenes),separators=(',',':'))+'\n')
    (research/'gameplay-observations.json').write_text(json.dumps(observations,indent=2)+'\n')
    print('Captured eight directional movement sets and two original single-page signs')


if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--start',type=Path,default=Path('build/quest-reference/start.state'))
    p.add_argument('--output',type=Path,default=Path('data/quest_gameplay.json'))
    p.add_argument('--research',type=Path,default=Path('build/quest-reference'))
    a=p.parse_args()
    capture(a.start,a.output,a.research)

