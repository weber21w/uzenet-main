"""Validate the original draw transform and task spill; match standing crops."""
import csv
import hashlib
import json
from pathlib import Path
import numpy as np
from PIL import Image
from graphics import sprite_canvas

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/recovered-combat'
folder=ROOT/'build/reference-timing/clock-7'
origins=list(csv.reader((folder/'origins.csv').open()))
for row in origins:
    tick,base,sx,sy,pose,flip,x,y,cx,cy,visible=map(int,row)
    assert visible==1
    # C0:5C5B-5C79: ADC FFD0 retains carry into ADC signed offset (zero
    # for these normal fixtures), then adds camera Y and subtracts 0040.
    assert sx==x-cx and sy==y+cy-111,row
clock=[]
for row in csv.reader((folder/'clock.csv').open()):
    clock.append([int(row[0]),int(row[1],16),*map(int,row[2:])])
iterations=[];current=None
for row in clock:
    tick,pc,scanline,cycle,task,a,ready,passes,nmi,pending,phase,stack=row
    if pc==0xc02a2f:
        current=dict(start_tick=tick,start_nmi=nmi,start_scanline=scanline,dispatches=0)
    elif pc==0xc02b10 and current is not None:current['dispatches']+=1
    elif pc==0xc02a32 and current is not None:
        current.update(end_tick=tick,end_nmi=nmi,end_scanline=scanline)
        iterations.append(current);current=None
spills=[i for i in iterations if i['end_nmi']!=i['start_nmi']]
assert spills and all(i['dispatches']==2 for i in spills)
assert all((i['end_nmi']-i['start_nmi'])%256==1 for i in spills)
# End-of-fight call unconditionally invokes the cooperative one-pass wait.
waits=[r for r in clock if r[1]==0xc00163 and r[4]==32]
assert waits and all(r[5]==0x102 for r in waits)
anchors={}
for name in ('ryu','ken'):
    library=[]
    for path in (ROOT/f'build/extracted/{name}').glob('pose-*.png'):
        library.append((int(path.stem[-3:]),np.array(Image.open(path).convert('RGBA'))))
    for frame,expected in ((2551,1),(2554,2),(2563,3)):
        p=ROOT/f'build/reference-timing/origins-{name}/{frame:06}'
        ram=p.with_suffix('.wram').read_bytes()
        word=lambda n:int.from_bytes(ram[n:n+2],'little')
        assert ram[0x713]==64 and ram[0x789:0x78c]==bytes(3)
        canvas=sprite_canvas(p,{6});bbox=canvas.getbbox();a=np.array(canvas.crop(bbox))
        matches=[pid for pid,b in library if a.shape==b.shape and
                 np.array_equal(a[:,:,3],b[:,:,3]) and
                 np.array_equal(a[a[:,:,3]>0,:3],b[a[:,:,3]>0,:3])]
        assert matches==[expected],(name,frame,matches)
        # Undo the explicit -64 sprite-layout bias to obtain the shared world
        # origin. Its camera translation cancels when comparing collision boxes.
        origin=(word(0x709)-word(0x1589),word(0x70c)+word(0x158c)-47)
        anchors[f'{name}/{expected}']=dict(frame=frame,original_pose=ram[0x721],
            bbox=bbox,origin=origin,dx=bbox[0]-origin[0],dy=bbox[1]-origin[1],
            width=a.shape[1],height=a.shape[0],matched_opaque_pixels=int((a[:,:,3]>0).sum()))
report=dict(passed=True,origin_calls_checked=len(origins),
            completed_iterations=len(iterations),spilled_iterations=len(spills),
            unconditional_waits_checked=len(waits),spill_examples=spills[:4],
            anchors=anchors,port_clock='raw speed 0: one combat update per queued video tick',
            limitations=['Normal fixtures only; other action origins remain provisional.',
                         'Raw speed 7 workload spill measured in this scene, not a universal hardware slowdown model.',
                         'Existing movement is converted from display coordinates with at most one original-pixel quantization.'],
            rom_sha256=hashlib.sha256((ROOT/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()).hexdigest())
(OUT/'origins-clock-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
