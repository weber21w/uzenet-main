#!/usr/bin/env python3
"""Apply only the reviewed ROM profile entry; never build/restart/deploy a server."""
import argparse
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument('source',type=Path)
p.add_argument('--apply',action='store_true')
a=p.parse_args()
data=a.source.read_bytes()
entry=b"\t{ {'R','C','P','R','O','A','M','1'}, ROOM_GAME_PROFILE_PAIR8,\n\t  ROOM_PAIR_FIFO_MAX_FRAMES, 1, 4, UN_FRAME_MODE_FIXED_SLOTS, 1 },"
newline=b'\r\n' if b'\r\n' in data else b'\n'
entry=entry.replace(b'\n',newline)
if b"{'R','C','P','R','O','A','M','1'}" in data:
    with_policy=entry.replace(b'UN_FRAME_MODE_FIXED_SLOTS, 1 },',b'UN_FRAME_MODE_FIXED_SLOTS, 1, 1 },')
    if entry not in data and with_policy not in data: raise SystemExit('Existing RC Pro-Am profile differs; inspect before editing.')
    print('RC Pro-Am profile already installed.')
else:
    anchor=b'static const room_game_profile_t room_game_profiles[] = {'+newline
    if data.count(anchor)!=1: raise SystemExit('Expected exactly one Room profile table.')
    updated=data.replace(anchor,anchor+entry+newline,1)
    if a.apply:
        a.source.write_bytes(updated)
        print('Installed RCPROAM1 profile. Rebuild/deploy Room separately.')
    else: print('Profile insertion verified; use --apply to write the source.')
