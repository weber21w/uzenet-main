"""Decode original DX Link animation states, including each half's OAM flips."""
from room_assets import pixels

def state_pixels(rom,state):
    ids=rom[0x81319+state*2:0x8131b+state*2]
    flags=rom[0x81407+state*2:0x81409+state*2]
    halves=[]
    for tile,attr in zip(ids,flags):
        raw=rom[0xb1800+tile*16:0xb1800+tile*16+32]
        v=list(pixels(raw[:16]))+list(pixels(raw[16:]))
        halves.append([v[(15-y if attr&64 else y)*8+(7-x if attr&32 else x)] for y in range(16) for x in range(8)])
    return [c for y in range(16) for half in halves for c in half[y*8:y*8+8]]

def walking_pixels(rom,table=0x8910):
    return [state_pixels(rom,rom[table+direction*2+frame]) for direction in (3,2,1,0) for frame in range(2)]
