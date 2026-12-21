"""Run original Spark routines with room padding and entity properties initialized.

This is a bounded entity reference, not a PPU or hardware timing model.
"""
import json
from pathlib import Path
from compile_rooms import load
from export_hideout import object_tiles
from export_ladx import dac
from room_assets import rgb555
ROOT=Path(__file__).resolve().parents[1]
def source_room():
    world=json.loads((ROOT/'default/world/manifest.json').read_text())
    rec=world['rooms'][next(s['record'] for s in world['slots'] if s['group']=='indoors_a' and s['index']==0x31)]
    a=load((ROOT/'assets/linksawakening.gbc').read_bytes(),rec,1,0x31,1,0,equipped=True);return a

def trace(frames=1024,closed=True):
    a=source_room();g=a['g']
    if closed:
        for cell,obj in ((39,0x3b),(49,0x3c)):object_tiles(g,cell,obj,list(map(dac,rgb555(a['palettes'][:64]))))
    # Static loading stops at 328E, just before this essential collision border.
    g.call(0x6cce,1)
    for at in range(0xc200,0xc490,16):g.write(at,0)
    for at,value in {0xc200:40,0xc210:32,0xc280:5,0xc3a0:22,0xdb95:11,0xc16b:4,
        0xc19f:0,0xc1a8:0,0xc14f:0,0xc124:0,0xffea:5,0xffeb:22,0xc123:0,
        0xff98:220,0xff99:220,0xffed:0,0xfff5:0,0xc155:0,0xc125:0}.items():g.write(at,value)
    g.setpair(0,0);g.setpair(1,22);g.call(0x4871,3) # Original flags, hitbox, options.
    assert [g.read(at) for at in (0xc340,0xc350,0xc430)]==[2,3,18]
    g.setpair(0,0);g.call(0x4ece,3)
    samples=[]
    for frame in range(frames):
        for at,value in {0xffe7:frame&255,0xffec:g.read(0xc210),0xffee:g.read(0xc200),
            0xffef:g.read(0xc210),0xfff0:g.read(0xc290),0xffea:5,0xc3c0:0,0xc3c1:0,0xdbaf:6,0xffe8:6}.items():g.write(at,value)
        if g.read(0xc2e0):g.write(0xc2e0,g.read(0xc2e0)-1)
        g.setpair(0,0);g.call(0x6635,6)
        samples.append((g.read(0xc200)-8,g.read(0xc210)-16,g.read(0xc2b0),g.read(0xc2e0)))
    return samples
